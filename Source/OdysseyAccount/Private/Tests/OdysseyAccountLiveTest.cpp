// Odyssey.Account.LiveFlow — drives the real Unreal account/save subsystems against the configured
// identity service (default: the live Render deployment) with a throwaway account that the test deletes.
//   register -> profile -> avatar update -> discovery + cloud push -> forced token refresh -> sign out
//   -> sign in -> cloud save loads back -> stale write = conflict -> delete account -> sign-in refused
// No password or token is logged. Run: Automation RunTests Odyssey.Account.LiveFlow

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "OdysseyAccountSubsystem.h"
#include "OdysseySaveSubsystem.h"

namespace
{
	struct FFlow
	{
		TWeakObjectPtr<UGameInstance> GI;
		FString Email;
		FString Password;
		int32 Step = 0;
		bool bWaiting = false;
		double StepStarted = 0.0;
		FString OldRefresh;
		FAutomationTestBase* Test = nullptr;
		bool bFailed = false;
		bool bCleaning = false;
		bool bCleanupDone = false;
		double CleanupStarted = 0.0;
	};

	class FOdysseyAccountFlowCommand : public IAutomationLatentCommand
	{
	public:
		explicit FOdysseyAccountFlowCommand(TSharedRef<FFlow> InFlow) : Flow(InFlow) {}

		virtual bool Update() override
		{
			FFlow& F = *Flow;
			UOdysseyAccountSubsystem* A = F.GI.IsValid() ? F.GI->GetSubsystem<UOdysseyAccountSubsystem>() : nullptr;
			UOdysseySaveSubsystem* S = F.GI.IsValid() ? F.GI->GetSubsystem<UOdysseySaveSubsystem>() : nullptr;
			if (!A || !S)
			{
				F.Test->AddError(TEXT("subsystems not available"));
				return true;
			}
			if (F.bCleaning)
			{
				// Wait for the best-effort delete so the throwaway account never outlives the test.
				if (!F.bCleanupDone && FPlatformTime::Seconds() - F.CleanupStarted < 90.0) return false;
				if (!F.bCleanupDone) F.Test->AddError(FString::Printf(TEXT("cleanup: could not delete %s (run accounts:purge-test)"), *F.Email));
				if (F.GI.IsValid()) F.GI->Shutdown();
				return true;
			}
			if (F.bWaiting)
			{
				if (FPlatformTime::Seconds() - F.StepStarted > 150.0)
				{
					F.Test->AddError(FString::Printf(TEXT("step %d timed out"), F.Step));
					return Cleanup(A);
				}
				return false;
			}
			if (F.bFailed) return Cleanup(A);

			auto Wait = [&F]() { F.bWaiting = true; F.StepStarted = FPlatformTime::Seconds(); };
			auto Next = [Flow = Flow](bool bOk, const TCHAR* What)
			{
				Flow->Test->TestTrue(What, bOk);
				if (!bOk) Flow->bFailed = true;
				Flow->Step += 1;
				Flow->bWaiting = false;
			};

			switch (F.Step)
			{
			case 0:
				A->ResetLocalSessionForTests();
				A->Register(F.Email, F.Password, TEXT("Unreal Test"), FOdysseyAccountDone::CreateLambda([Next, A](const FOdysseyAccountResult& R)
				{
					Next(R.bOk && A->IsSignedIn() && A->GetUser().Role == TEXT("player"), TEXT("register signs in as player"));
				}));
				Wait();
				return false;
			case 1:
				A->FetchProfile(FOdysseyAccountJsonDone::CreateLambda([Next](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> D)
				{
					Next(R.bOk && D.IsValid() && D->GetNumberField(TEXT("revision")) >= 1, TEXT("profile loads"));
				}));
				Wait();
				return false;
			case 2:
			{
				TSharedRef<FJsonObject> Fields = MakeShared<FJsonObject>();
				TSharedRef<FJsonObject> Avatar = MakeShared<FJsonObject>();
				Avatar->SetStringField(TEXT("facePreset"), TEXT("face_02"));
				Avatar->SetStringField(TEXT("suitColor"), TEXT("#e8edf2"));
				Fields->SetObjectField(TEXT("avatar"), Avatar);
				A->UpdateProfile(Fields, FOdysseyAccountJsonDone::CreateLambda([Next](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> D)
				{
					const TSharedPtr<FJsonObject>* Av = nullptr;
					Next(R.bOk && D.IsValid() && D->TryGetObjectField(TEXT("avatar"), Av) && (*Av)->GetStringField(TEXT("facePreset")) == TEXT("face_02"), TEXT("avatar update persists"));
				}));
				Wait();
				return false;
			}
			case 3:
				S->LoadActiveSlot(0);
				S->RecordDiscovery(TEXT("test.unreal_discovery"));
				S->SyncActiveSlot([Next](EOdysseySyncResult R) { Next(R == EOdysseySyncResult::Pushed, TEXT("local progress pushed to cloud")); });
				Wait();
				return false;
			case 4:
				F.OldRefresh = A->GetRefreshTokenForTests();
				A->ExpireAccessTokenForTests();
				A->FetchProfile(FOdysseyAccountJsonDone::CreateLambda([Next, A, &F](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject>)
				{
					Next(R.bOk && A->GetRefreshTokenForTests() != F.OldRefresh, TEXT("expired access token refreshed automatically (rotated)"));
				}));
				Wait();
				return false;
			case 5:
				A->SignOut(FOdysseyAccountDone::CreateLambda([Next, A](const FOdysseyAccountResult& R)
				{
					Next(R.bOk && A->GetState() == EOdysseyAccountState::SignedOut, TEXT("sign out"));
				}));
				Wait();
				return false;
			case 6:
				A->SignIn(F.Email, F.Password, FOdysseyAccountDone::CreateLambda([Next, A](const FOdysseyAccountResult& R)
				{
					Next(R.bOk && A->IsSignedIn(), TEXT("sign in again"));
				}));
				Wait();
				return false;
			case 7:
				A->GetCloudSave(0, FOdysseyAccountJsonDone::CreateLambda([Next](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> D)
				{
					FOdysseySaveData Data;
					const bool bLoaded = R.bOk && D.IsValid() && FOdysseySaveData::FromJson(D->GetStringField(TEXT("payload")), Data);
					Next(bLoaded && Data.Discoveries.Contains(TEXT("test.unreal_discovery")) && Data.SchemaVersion == 1, TEXT("cloud save loads back with schema + progress"));
				}));
				Wait();
				return false;
			case 8:
				A->PutCloudSave(0, 0, TEXT("{\"schemaVersion\":1}"), FDateTime::UtcNow(), FOdysseyAccountJsonDone::CreateLambda([Next](const FOdysseyAccountResult& R, TSharedPtr<FJsonObject> D)
				{
					const TSharedPtr<FJsonObject>* Server = nullptr;
					Next(!R.bOk && R.Error == EOdysseyAccountError::Conflict && D.IsValid() && D->TryGetObjectField(TEXT("server"), Server), TEXT("stale write is a conflict (newer save kept)"));
				}));
				Wait();
				return false;
			case 9:
				A->DeleteAccount(F.Password, FOdysseyAccountDone::CreateLambda([Next, A](const FOdysseyAccountResult& R)
				{
					Next(R.bOk && A->GetState() == EOdysseyAccountState::SignedOut, TEXT("delete account"));
				}));
				Wait();
				return false;
			case 10:
				A->SignIn(F.Email, F.Password, FOdysseyAccountDone::CreateLambda([Next](const FOdysseyAccountResult& R)
				{
					Next(!R.bOk && R.Error == EOdysseyAccountError::InvalidCredentials, TEXT("deleted account cannot sign in"));
				}));
				Wait();
				return false;
			default:
				if (F.GI.IsValid()) F.GI->Shutdown();
				return true;
			}
		}

	private:
		bool Cleanup(UOdysseyAccountSubsystem* A)
		{
			// Never leave the throwaway account behind: delete it and keep the latent command
			// alive until the server answers (the editor exits as soon as this returns true).
			FFlow& F = *Flow;
			F.bCleaning = true;
			F.bWaiting = false;
			F.CleanupStarted = FPlatformTime::Seconds();
			if (A && A->IsSignedIn())
			{
				A->DeleteAccount(F.Password, FOdysseyAccountDone::CreateLambda([Flow = Flow](const FOdysseyAccountResult& R)
				{
					Flow->bCleanupDone = true;
					UE_LOG(LogTemp, Display, TEXT("Odyssey.Account.LiveFlow cleanup: delete %s -> %s"), *Flow->Email, R.bOk ? TEXT("ok") : TEXT("failed"));
				}));
				return false;
			}
			// Not signed in. Step > 1 means registration succeeded, so the account still exists
			// and only the operator purge (npm run accounts:purge-test) can remove it.
			if (F.Step > 1) F.Test->AddWarning(FString::Printf(TEXT("cleanup: %s left behind (run accounts:purge-test)"), *F.Email));
			F.bCleanupDone = true;
			return false;
		}

		TSharedRef<FFlow> Flow;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAccountLiveFlowTest, "Odyssey.Account.LiveFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FOdysseyAccountLiveFlowTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->InitializeStandalone();
	TSharedRef<FFlow> Flow = MakeShared<FFlow>();
	Flow->GI = GI;
	Flow->Test = this;
	Flow->Email = FString::Printf(TEXT("unreal-%s@example.com"), *FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(12).ToLower());
	Flow->Password = FString::Printf(TEXT("Ue-%s"), *FGuid::NewGuid().ToString(EGuidFormats::Base36Encoded));
	// Synthetic @example.com address (never a secret): logged so a leftover can be traced.
	UE_LOG(LogTemp, Display, TEXT("Odyssey.Account.LiveFlow throwaway account: %s"), *Flow->Email);
	ADD_LATENT_AUTOMATION_COMMAND(FOdysseyAccountFlowCommand(Flow));
	return true;
}

#endif
