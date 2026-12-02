#include "OdysseyAccountSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "OdysseyAccountCache.h"
#include "OdysseyAccountSettings.h"
#include "OdysseySecureStore.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyAccount, Log, All);

namespace
{
	const TCHAR* RefreshKey = TEXT("odyssey.refresh");
	constexpr double AccessRefreshAfterSeconds = 13.0 * 60.0;  // access tokens live 15 min

	FString ToJsonString(TSharedPtr<FJsonObject> Obj)
	{
		FString Out;
		if (Obj.IsValid())
		{
			TSharedRef<TJsonWriter<>> W = TJsonWriterFactory<>::Create(&Out);
			FJsonSerializer::Serialize(Obj.ToSharedRef(), W);
		}
		return Out;
	}

	TSharedPtr<FJsonObject> ParseJson(const FString& Text)
	{
		TSharedPtr<FJsonObject> Obj;
		TSharedRef<TJsonReader<>> R = TJsonReaderFactory<>::Create(Text);
		FJsonSerializer::Deserialize(R, Obj);
		return Obj;
	}

	FText Msg(EOdysseyAccountError E)
	{
		switch (E)
		{
		case EOdysseyAccountError::InvalidCredentials: return NSLOCTEXT("OdysseyAccount", "ErrCreds", "The e-mail or password is not correct.");
		case EOdysseyAccountError::EmailUnavailable: return NSLOCTEXT("OdysseyAccount", "ErrEmail", "An account cannot be created with this e-mail. Try signing in instead.");
		case EOdysseyAccountError::Validation: return NSLOCTEXT("OdysseyAccount", "ErrInput", "Please check the highlighted fields.");
		case EOdysseyAccountError::RateLimited: return NSLOCTEXT("OdysseyAccount", "ErrRate", "Too many attempts. Please wait a moment and try again.");
		case EOdysseyAccountError::SessionExpired: return NSLOCTEXT("OdysseyAccount", "ErrSession", "Your session has ended. Please sign in again; your local progress is safe.");
		case EOdysseyAccountError::Conflict: return NSLOCTEXT("OdysseyAccount", "ErrConflict", "A newer version exists on the server.");
		case EOdysseyAccountError::NotFound: return NSLOCTEXT("OdysseyAccount", "ErrNotFound", "Nothing saved there yet.");
		case EOdysseyAccountError::Offline: return NSLOCTEXT("OdysseyAccount", "ErrOffline", "Secure link unavailable. You can keep playing offline; we will sync later.");
		case EOdysseyAccountError::Server: return NSLOCTEXT("OdysseyAccount", "ErrServer", "Mission Control is not responding right now. Please try again shortly.");
		default: return FText::GetEmpty();
		}
	}

	FDateTime ParseIso(const FString& S)
	{
		FDateTime T;
		FDateTime::ParseIso8601(*S, T);
		return T;
	}
}

// ================================================================ lifecycle
void UOdysseyAccountSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadAccountCache();
	RefreshToken = FOdysseySecureStore::Get(RefreshKey);

	if (!RefreshToken.IsEmpty())
	{
		// Returning signed-in player: restore the session in the background; local play is not blocked.
		SetState(EOdysseyAccountState::Restoring);
		RefreshSession([this](bool bOk)
		{
			if (bOk)
			{
				FetchProfile(FOdysseyAccountJsonDone());
			}
			else if (State == EOdysseyAccountState::Restoring)
			{
				// Offline: keep the cached identity so local play continues; refresh is retried on next request.
				SetState(User.UserId.IsEmpty() ? EOdysseyAccountState::SignedOut : EOdysseyAccountState::SignedIn);
			}
		});
	}
	else
	{
		UOdysseyAccountCache* Cache = Cast<UOdysseyAccountCache>(UGameplayStatics::LoadGameFromSlot(UOdysseyAccountCache::SlotName, 0));
		SetState(Cache && Cache->bGuest ? EOdysseyAccountState::Guest : EOdysseyAccountState::SignedOut);
	}
}

void UOdysseyAccountSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(PhaseTicker);
	Super::Deinitialize();
}

UOdysseyAccountSubsystem* UOdysseyAccountSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOdysseyAccountSubsystem>() : nullptr;
}

FString UOdysseyAccountSubsystem::BaseUrl() const
{
	FString Url = GetDefault<UOdysseyAccountSettings>()->IdentityBaseUrl;
	Url.RemoveFromEnd(TEXT("/"));
	return Url;
}

FString UOdysseyAccountSubsystem::GetSaveOwner() const
{
	return (State == EOdysseyAccountState::SignedIn || State == EOdysseyAccountState::Restoring) && !User.UserId.IsEmpty()
		? FString::Printf(TEXT("u_%s"), *User.UserId)
		: FString(TEXT("guest"));
}

// ================================================================ account flow
void UOdysseyAccountSubsystem::Register(const FString& Email, const FString& Password, const FString& DisplayName, FOdysseyAccountDone Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("POST");
	Req->Path = TEXT("/api/v1/auth/register");
	Req->Body = MakeShared<FJsonObject>();
	Req->Body->SetStringField(TEXT("email"), Email.TrimStartAndEnd());
	Req->Body->SetStringField(TEXT("password"), Password);
	Req->Body->SetStringField(TEXT("displayName"), DisplayName.TrimStartAndEnd());
	Req->Done.BindWeakLambda(this, [this, Done](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> Data)
	{
		FOdysseyAccountResult Out = R;
		if (R.bOk) AcceptSession(Data);
		else if (R.HttpStatus == 409) { Out.Error = EOdysseyAccountError::EmailUnavailable; Out.Message = Msg(Out.Error); }
		Done.ExecuteIfBound(Out);
	});
	Send(Req);
}

void UOdysseyAccountSubsystem::SignIn(const FString& Email, const FString& Password, FOdysseyAccountDone Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("POST");
	Req->Path = TEXT("/api/v1/auth/login");
	Req->Body = MakeShared<FJsonObject>();
	Req->Body->SetStringField(TEXT("email"), Email.TrimStartAndEnd());
	Req->Body->SetStringField(TEXT("password"), Password);
	Req->Done.BindWeakLambda(this, [this, Done](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> Data)
	{
		if (R.bOk) AcceptSession(Data);
		Done.ExecuteIfBound(R);
	});
	Send(Req);
}

void UOdysseyAccountSubsystem::ContinueAsGuest()
{
	ClearSession(false);
	if (UOdysseyAccountCache* Cache = Cast<UOdysseyAccountCache>(UGameplayStatics::CreateSaveGameObject(UOdysseyAccountCache::StaticClass())))
	{
		Cache->bGuest = true;
		UGameplayStatics::SaveGameToSlot(Cache, UOdysseyAccountCache::SlotName, 0);
	}
	SetState(EOdysseyAccountState::Guest);
}

void UOdysseyAccountSubsystem::LeaveGuest()
{
	UGameplayStatics::DeleteGameInSlot(UOdysseyAccountCache::SlotName, 0);  // guest SAVES are untouched
	SetState(EOdysseyAccountState::SignedOut);
}

void UOdysseyAccountSubsystem::SignOut(FOdysseyAccountDone Done)
{
	const FString Token = RefreshToken;
	ClearSession(false);  // local sign-out is immediate and unconditional
	SetState(EOdysseyAccountState::SignedOut);
	if (Token.IsEmpty())
	{
		FOdysseyAccountResult R;
		R.bOk = true;
		Done.ExecuteIfBound(R);
		return;
	}
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("POST");
	Req->Path = TEXT("/api/v1/auth/logout");
	Req->Body = MakeShared<FJsonObject>();
	Req->Body->SetStringField(TEXT("refreshToken"), Token);
	Req->Done.BindLambda([Done](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject>)
	{
		// Signed out locally either way; the server revoke is best effort (the token also expires).
		FOdysseyAccountResult Out = R;
		Out.bOk = true;
		Done.ExecuteIfBound(Out);
	});
	Send(Req);
}

void UOdysseyAccountSubsystem::SignOutAllDevices(FOdysseyAccountDone Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("POST");
	Req->Path = TEXT("/api/v1/auth/logout-all");
	Req->bAuth = true;
	Req->Done.BindWeakLambda(this, [this, Done](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject>)
	{
		if (R.bOk)
		{
			ClearSession(false);
			SetState(EOdysseyAccountState::SignedOut);
		}
		Done.ExecuteIfBound(R);
	});
	Send(Req);
}

void UOdysseyAccountSubsystem::DeleteAccount(const FString& Password, FOdysseyAccountDone Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("DELETE");
	Req->Path = TEXT("/api/v1/users/me");
	Req->bAuth = true;
	Req->Body = MakeShared<FJsonObject>();
	Req->Body->SetStringField(TEXT("password"), Password);
	Req->Body->SetStringField(TEXT("confirmation"), TEXT("DELETE"));
	Req->Done.BindWeakLambda(this, [this, Done](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject>)
	{
		if (R.bOk)
		{
			// The server deleted everything; erase the account's local data too (guest saves untouched).
			ClearSession(true);
			SetState(EOdysseyAccountState::SignedOut);
		}
		Done.ExecuteIfBound(R);
	});
	Send(Req);
}

// ================================================================ profile / saves
void UOdysseyAccountSubsystem::FetchProfile(FOdysseyAccountJsonDone Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("GET");
	Req->Path = TEXT("/api/v1/players/me/profile");
	Req->bAuth = true;
	Req->Done.BindWeakLambda(this, [this, Done](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> Data)
	{
		if (R.bOk && Data.IsValid())
		{
			CachedProfile = Data;
			ProfileRevision = static_cast<int32>(Data->GetNumberField(TEXT("revision")));
		}
		Done.ExecuteIfBound(R, Data);
	});
	Send(Req);
}

void UOdysseyAccountSubsystem::UpdateProfile(TSharedRef<FJsonObject> Fields, FOdysseyAccountJsonDone Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("PUT");
	Req->Path = TEXT("/api/v1/players/me/profile");
	Req->bAuth = true;
	Req->Body = MakeShared<FJsonObject>(*Fields);
	Req->Body->SetNumberField(TEXT("baseRevision"), FMath::Max(1, ProfileRevision));
	Req->Done.BindWeakLambda(this, [this, Done, Fields](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> Data)
	{
		if (R.bOk && Data.IsValid())
		{
			CachedProfile = Data;
			ProfileRevision = static_cast<int32>(Data->GetNumberField(TEXT("revision")));
			Done.ExecuteIfBound(R, Data);
			return;
		}
		if (R.Error == EOdysseyAccountError::Conflict && Data.IsValid())
		{
			// Another device updated the profile: adopt its revision and re-apply only these fields, once.
			const TSharedPtr<FJsonObject>* Server = nullptr;
			if (Data->TryGetObjectField(TEXT("server"), Server) && (*Server)->HasField(TEXT("revision")))
			{
				const int32 ServerRevision = static_cast<int32>((*Server)->GetNumberField(TEXT("revision")));
				if (ServerRevision > ProfileRevision)
				{
					ProfileRevision = ServerRevision;
					UpdateProfile(Fields, Done);
					return;
				}
			}
		}
		Done.ExecuteIfBound(R, Data);
	});
	Send(Req);
}

void UOdysseyAccountSubsystem::ListCloudSaves(TFunction<void(const FOdysseyAccountResult&, const TArray<FOdysseyCloudSaveMeta>&)> Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("GET");
	Req->Path = TEXT("/api/v1/players/me/saves");
	Req->bAuth = true;
	Req->Done.BindLambda([Done](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> Data)
	{
		TArray<FOdysseyCloudSaveMeta> Out;
		const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
		if (R.bOk && Data.IsValid() && Data->TryGetArrayField(TEXT("items"), Items))
		{
			for (const TSharedPtr<FJsonValue>& V : *Items)
			{
				const TSharedPtr<FJsonObject> O = V->AsObject();
				if (!O.IsValid()) continue;
				FOdysseyCloudSaveMeta M;
				M.Slot = static_cast<int32>(O->GetNumberField(TEXT("slot")));
				M.Revision = static_cast<int32>(O->GetNumberField(TEXT("revision")));
				M.SizeBytes = static_cast<int32>(O->GetNumberField(TEXT("sizeBytes")));
				M.Sha256 = O->GetStringField(TEXT("sha256"));
				M.ClientSavedAt = ParseIso(O->GetStringField(TEXT("clientSavedAt")));
				O->TryGetStringField(TEXT("deviceLabel"), M.DeviceLabel);
				O->TryGetStringField(TEXT("gameVersion"), M.GameVersion);
				Out.Add(M);
			}
		}
		if (Done) Done(R, Out);
	});
	Send(Req);
}

void UOdysseyAccountSubsystem::GetCloudSave(int32 Slot, FOdysseyAccountJsonDone Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("GET");
	Req->Path = FString::Printf(TEXT("/api/v1/players/me/saves/%d"), Slot);
	Req->bAuth = true;
	Req->Done = Done;
	Send(Req);
}

void UOdysseyAccountSubsystem::PutCloudSave(int32 Slot, int32 BaseRevision, const FString& PayloadJson, const FDateTime& ClientSavedAt, FOdysseyAccountJsonDone Done)
{
	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("PUT");
	Req->Path = FString::Printf(TEXT("/api/v1/players/me/saves/%d"), Slot);
	Req->bAuth = true;
	Req->Body = MakeShared<FJsonObject>();
	Req->Body->SetNumberField(TEXT("baseRevision"), BaseRevision);
	Req->Body->SetStringField(TEXT("payload"), PayloadJson);
	Req->Body->SetStringField(TEXT("clientSavedAt"), ClientSavedAt.ToIso8601());
	Req->Body->SetStringField(TEXT("deviceLabel"), FString(FPlatformProperties::IniPlatformName()));
	Req->Body->SetStringField(TEXT("gameVersion"), FString(FApp::GetBuildVersion()).Left(32));
	Req->Done = Done;
	Send(Req);
}

// ================================================================ transport
void UOdysseyAccountSubsystem::Send(TSharedRef<FRequest> Req)
{
	if (Req->StartedAt == 0.0)
	{
		Req->StartedAt = FPlatformTime::Seconds();
		BeginActivity();
	}
	// Proactive refresh shortly before the 15-minute access token expires.
	if (Req->bAuth && !RefreshToken.IsEmpty() && (AccessToken.IsEmpty() || FPlatformTime::Seconds() - AccessIssuedAt > AccessRefreshAfterSeconds))
	{
		RefreshSession([this, Req](bool bOk)
		{
			if (!bOk && AccessToken.IsEmpty())
			{
				FOdysseyAccountResult R;
				R.Error = LinkPhase == EOdysseyLinkPhase::Offline ? EOdysseyAccountError::Offline : EOdysseyAccountError::SessionExpired;
				R.Message = Msg(R.Error);
				Finish(Req, R, nullptr);
				return;
			}
			Req->bRetriedAfterRefresh = true;
			Send(Req);
		});
		return;
	}

	const UOdysseyAccountSettings* S = GetDefault<UOdysseyAccountSettings>();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Http = FHttpModule::Get().CreateRequest();
	Http->SetURL(BaseUrl() + Req->Path);
	Http->SetVerb(Req->Verb);
	Http->SetTimeout(S->RequestTimeoutSeconds);
	Http->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Http->SetHeader(TEXT("User-Agent"), FString::Printf(TEXT("ODYSSEY/%s (%s)"), FApp::GetBuildVersion(), ANSI_TO_TCHAR(FPlatformProperties::IniPlatformName())));
	if (Req->Body.IsValid())
	{
		Http->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Http->SetContentAsString(ToJsonString(Req->Body));
	}
	if (Req->bAuth && !AccessToken.IsEmpty())
	{
		Http->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AccessToken));
	}
	Http->OnProcessRequestComplete().BindWeakLambda(this, [this, Req](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		const int32 Status = Response.IsValid() ? Response->GetResponseCode() : 0;
		HandleResponse(Req, Status, Response.IsValid() ? Response->GetContentAsString() : FString(), bConnected && Response.IsValid());
	});
	Http->ProcessRequest();
}

void UOdysseyAccountSubsystem::HandleResponse(TSharedRef<FRequest> Req, int32 Status, const FString& Body, bool bConnected)
{
	const UOdysseyAccountSettings* S = GetDefault<UOdysseyAccountSettings>();
	const double Elapsed = FPlatformTime::Seconds() - Req->StartedAt;
	const double Remaining = S->MaxRetryWindowSeconds - Elapsed;
	TSharedPtr<FJsonObject> Envelope = ParseJson(Body);

	// Transient: no connection / DNS / timeout / 5xx (incl. Render cold start 502/503) -> bounded backoff.
	if (!bConnected || Status == 0 || Status >= 500)
	{
		const float Delay = FMath::Min(15.f, 2.f * FMath::Pow(2.f, static_cast<float>(Req->Attempt)));
		if (Remaining > Delay)
		{
			ScheduleRetry(Req, Delay);
			return;
		}
		Finish(Req, Classify(Status, Envelope, bConnected), nullptr);
		return;
	}
	if (Status == 429)
	{
		double RetryAfter = 30.0;
		const TSharedPtr<FJsonObject>* Err = nullptr;
		const TSharedPtr<FJsonObject>* Details = nullptr;
		if (Envelope.IsValid() && Envelope->TryGetObjectField(TEXT("error"), Err) && (*Err)->TryGetObjectField(TEXT("details"), Details))
		{
			(*Details)->TryGetNumberField(TEXT("retryAfterSeconds"), RetryAfter);
		}
		if (Remaining > RetryAfter && RetryAfter <= 20.0)
		{
			ScheduleRetry(Req, static_cast<float>(RetryAfter));
			return;
		}
		Finish(Req, Classify(Status, Envelope, true), nullptr);
		return;
	}
	if (Status == 401 && Req->bAuth && !Req->bRetriedAfterRefresh && !RefreshToken.IsEmpty())
	{
		RefreshSession([this, Req](bool bOk)
		{
			if (!bOk)
			{
				FOdysseyAccountResult R;
				R.Error = LinkPhase == EOdysseyLinkPhase::Offline ? EOdysseyAccountError::Offline : EOdysseyAccountError::SessionExpired;
				R.HttpStatus = 401;
				R.Message = Msg(R.Error);
				Finish(Req, R, nullptr);
				return;
			}
			Req->bRetriedAfterRefresh = true;
			Send(Req);
		});
		return;
	}

	FOdysseyAccountResult R = Classify(Status, Envelope, true);
	TSharedPtr<FJsonObject> Data;
	if (Envelope.IsValid())
	{
		if (R.bOk)
		{
			const TSharedPtr<FJsonObject>* DataObj = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* DataArr = nullptr;
			if (Envelope->TryGetObjectField(TEXT("data"), DataObj)) Data = *DataObj;
			else if (Envelope->TryGetArrayField(TEXT("data"), DataArr))
			{
				Data = MakeShared<FJsonObject>();
				Data->SetArrayField(TEXT("items"), *DataArr);
			}
		}
		else
		{
			const TSharedPtr<FJsonObject>* Err = nullptr;
			const TSharedPtr<FJsonObject>* Details = nullptr;
			if (Envelope->TryGetObjectField(TEXT("error"), Err) && (*Err)->TryGetObjectField(TEXT("details"), Details))
			{
				Data = *Details;  // e.g. { server: {...} } for SAVE_CONFLICT
			}
		}
	}
	if (R.Error == EOdysseyAccountError::SessionExpired && Req->bAuth)
	{
		ClearSession(false);
		SetState(EOdysseyAccountState::SignedOut);
	}
	Finish(Req, R, Data);
}

void UOdysseyAccountSubsystem::ScheduleRetry(TSharedRef<FRequest> Req, float DelaySeconds)
{
	Req->Attempt += 1;
	SetLinkPhase(EOdysseyLinkPhase::WakingServer);
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Req](float)
	{
		Send(Req);
		return false;
	}), DelaySeconds);
}

void UOdysseyAccountSubsystem::Finish(TSharedRef<FRequest> Req, const FOdysseyAccountResult& Result, TSharedPtr<FJsonObject> Data)
{
	if (Result.Error == EOdysseyAccountError::Offline || Result.Error == EOdysseyAccountError::Server)
	{
		SetLinkPhase(EOdysseyLinkPhase::Offline);
	}
	EndActivity();
	if (!Result.bOk)
	{
		// Status + code only: request bodies (passwords, tokens) are never logged.
		UE_LOG(LogOdysseyAccount, Log, TEXT("%s %s -> %d %s"), *Req->Verb, *Req->Path, Result.HttpStatus, *Result.ServerCode);
	}
	Req->Done.ExecuteIfBound(Result, Data);
}

FOdysseyAccountResult UOdysseyAccountSubsystem::Classify(int32 Status, TSharedPtr<FJsonObject> Envelope, bool bConnected)
{
	FOdysseyAccountResult R;
	R.HttpStatus = Status;
	const TSharedPtr<FJsonObject>* Err = nullptr;
	if (Envelope.IsValid() && Envelope->TryGetObjectField(TEXT("error"), Err))
	{
		(*Err)->TryGetStringField(TEXT("code"), R.ServerCode);
	}
	if (!bConnected || Status == 0) R.Error = EOdysseyAccountError::Offline;
	else if (Status >= 200 && Status < 300) R.bOk = true;
	else if (Status >= 500) R.Error = EOdysseyAccountError::Server;
	else if (Status == 429) R.Error = EOdysseyAccountError::RateLimited;
	else if (Status == 409 && R.ServerCode == TEXT("SAVE_CONFLICT")) R.Error = EOdysseyAccountError::Conflict;
	else if (Status == 409) R.Error = EOdysseyAccountError::EmailUnavailable;
	else if (Status == 404) R.Error = EOdysseyAccountError::NotFound;
	else if (Status == 401 && (R.ServerCode == TEXT("AUTH_TOKEN_EXPIRED") || R.ServerCode == TEXT("AUTH_TOKEN_INVALID") || R.ServerCode == TEXT("AUTH_REFRESH_REUSE_DETECTED")))
		R.Error = EOdysseyAccountError::SessionExpired;
	else if (Status == 401) R.Error = EOdysseyAccountError::InvalidCredentials;
	else R.Error = EOdysseyAccountError::Validation;
	R.Message = Msg(R.Error);
	return R;
}

// ================================================================ session
void UOdysseyAccountSubsystem::RefreshSession(TFunction<void(bool)> Then)
{
	RefreshWaiters.Add(MoveTemp(Then));
	if (bRefreshing) return;  // single flight: one rotation for every waiter
	bRefreshing = true;

	TSharedRef<FRequest> Req = MakeShared<FRequest>();
	Req->Verb = TEXT("POST");
	Req->Path = TEXT("/api/v1/auth/refresh");
	Req->Body = MakeShared<FJsonObject>();
	Req->Body->SetStringField(TEXT("refreshToken"), RefreshToken);
	Req->Done.BindWeakLambda(this, [this](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> Data)
	{
		bRefreshing = false;
		if (R.bOk)
		{
			AcceptSession(Data);
		}
		else if (R.Error != EOdysseyAccountError::Offline && R.Error != EOdysseyAccountError::Server && R.Error != EOdysseyAccountError::RateLimited)
		{
			// The server rejected the session (expired, revoked, reused): sign in again. Local saves stay.
			ClearSession(false);
			SetState(EOdysseyAccountState::SignedOut);
		}
		TArray<TFunction<void(bool)>> Waiters = MoveTemp(RefreshWaiters);
		for (TFunction<void(bool)>& W : Waiters) W(R.bOk);
	});
	Send(Req);
}

void UOdysseyAccountSubsystem::AcceptSession(TSharedPtr<FJsonObject> Data)
{
	if (!Data.IsValid()) return;
	AccessToken = Data->GetStringField(TEXT("accessToken"));
	AccessIssuedAt = FPlatformTime::Seconds();
	const FString NewRefresh = Data->GetStringField(TEXT("refreshToken"));
	if (!NewRefresh.IsEmpty())
	{
		RefreshToken = NewRefresh;
		FOdysseySecureStore::Put(RefreshKey, RefreshToken);
	}
	const TSharedPtr<FJsonObject>* U = nullptr;
	if (Data->TryGetObjectField(TEXT("user"), U))
	{
		User.UserId = (*U)->GetStringField(TEXT("id"));
		User.Email = (*U)->GetStringField(TEXT("email"));
		User.DisplayName = (*U)->GetStringField(TEXT("displayName"));
		User.Role = (*U)->GetStringField(TEXT("role"));
	}
	SaveAccountCache();
	SetState(EOdysseyAccountState::SignedIn);
}

void UOdysseyAccountSubsystem::ClearSession(bool bEraseAccountLocalData)
{
	const FString Owner = FString::Printf(TEXT("u_%s"), *User.UserId);
	AccessToken.Reset();
	RefreshToken.Reset();
	FOdysseySecureStore::Remove(RefreshKey);
	CachedProfile.Reset();
	ProfileRevision = 0;
	if (bEraseAccountLocalData && !User.UserId.IsEmpty())
	{
		// Account-scoped local data (saves/settings snapshots of this account) — never the guest's.
		const int32 Slots = GetDefault<UOdysseyAccountSettings>()->SaveSlots;
		for (int32 i = 0; i < Slots; ++i)
		{
			UGameplayStatics::DeleteGameInSlot(FString::Printf(TEXT("Odyssey_%s_slot%d"), *Owner, i), 0);
		}
		UGameplayStatics::DeleteGameInSlot(FString::Printf(TEXT("Odyssey_%s_settings"), *Owner), 0);
	}
	User = FOdysseyAccountUser();
	UGameplayStatics::DeleteGameInSlot(UOdysseyAccountCache::SlotName, 0);
}

void UOdysseyAccountSubsystem::ResetLocalSessionForTests()
{
	ClearSession(false);
	SetState(EOdysseyAccountState::SignedOut);
}

void UOdysseyAccountSubsystem::SaveAccountCache() const
{
	if (UOdysseyAccountCache* Cache = Cast<UOdysseyAccountCache>(UGameplayStatics::CreateSaveGameObject(UOdysseyAccountCache::StaticClass())))
	{
		Cache->bSignedIn = true;
		Cache->UserId = User.UserId;
		Cache->Email = User.Email;
		Cache->DisplayName = User.DisplayName;
		UGameplayStatics::SaveGameToSlot(Cache, UOdysseyAccountCache::SlotName, 0);
	}
}

void UOdysseyAccountSubsystem::LoadAccountCache()
{
	if (const UOdysseyAccountCache* Cache = Cast<UOdysseyAccountCache>(UGameplayStatics::LoadGameFromSlot(UOdysseyAccountCache::SlotName, 0)))
	{
		if (Cache->bSignedIn)
		{
			User.UserId = Cache->UserId;
			User.Email = Cache->Email;
			User.DisplayName = Cache->DisplayName;
		}
	}
}

void UOdysseyAccountSubsystem::SetState(EOdysseyAccountState NewState)
{
	if (State == NewState) return;
	State = NewState;
	OnStateChanged.Broadcast(State);
}

// ================================================================ link phase (UI)
void UOdysseyAccountSubsystem::BeginActivity()
{
	if (ActiveRequests++ == 0)
	{
		ActivitySince = FPlatformTime::Seconds();
		SetLinkPhase(EOdysseyLinkPhase::Connecting);
		PhaseTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
		{
			if (ActiveRequests > 0 && LinkPhase == EOdysseyLinkPhase::Connecting
				&& FPlatformTime::Seconds() - ActivitySince > GetDefault<UOdysseyAccountSettings>()->WakingServerAfterSeconds)
			{
				SetLinkPhase(EOdysseyLinkPhase::WakingServer);
			}
			return ActiveRequests > 0;
		}), 0.5f);
	}
}

void UOdysseyAccountSubsystem::EndActivity()
{
	ActiveRequests = FMath::Max(0, ActiveRequests - 1);
	if (ActiveRequests == 0)
	{
		FTSTicker::GetCoreTicker().RemoveTicker(PhaseTicker);
		if (LinkPhase != EOdysseyLinkPhase::Offline) SetLinkPhase(EOdysseyLinkPhase::Idle);
	}
}

void UOdysseyAccountSubsystem::SetLinkPhase(EOdysseyLinkPhase Phase)
{
	if (LinkPhase == Phase) return;
	LinkPhase = Phase;
	OnLinkPhaseChanged.Broadcast(LinkPhase);
}
