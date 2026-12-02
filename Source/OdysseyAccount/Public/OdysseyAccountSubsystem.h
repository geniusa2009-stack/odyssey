// ODYSSEY account client (game-instance lifetime). All requests are asynchronous (HTTP module
// callbacks + FTSTicker); nothing ever blocks the game thread.
//
//   Session: access token in memory only; refresh token persisted only through FOdysseySecureStore
//   (Android Keystore). Expired access -> one single-flight refresh -> retry; refresh failure ->
//   SignedOut (SessionExpired) with all local saves kept.
//   Resilience: transient failures (no connection, DNS, timeout, 5xx) are retried with bounded
//   exponential backoff inside MaxRetryWindowSeconds (Render free cold start); 429 honours the
//   server's retry-after. The link phase (Connecting / WakingServer / Offline) drives calm UI states.
//   Guest: no server account; local saves only. Sign-out always succeeds locally.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OdysseyAccountTypes.h"

#include "OdysseyAccountSubsystem.generated.h"

DECLARE_DELEGATE_OneParam(FOdysseyAccountDone, const FOdysseyAccountResult& /*Result*/);
DECLARE_DELEGATE_TwoParams(FOdysseyAccountJsonDone, const FOdysseyAccountResult& /*Result*/, TSharedPtr<FJsonObject> /*Data*/);

UCLASS()
class ODYSSEYACCOUNT_API UOdysseyAccountSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UOdysseyAccountSubsystem* Get(const UObject* WorldContext);

	// ------------------------------------------------------------ account flow
	void Register(const FString& Email, const FString& Password, const FString& DisplayName, FOdysseyAccountDone Done);
	void SignIn(const FString& Email, const FString& Password, FOdysseyAccountDone Done);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Account") void ContinueAsGuest();
	// Ends this device's session (server revoke best-effort; local state always cleared).
	void SignOut(FOdysseyAccountDone Done);
	// Ends every session of the account (needs the server).
	void SignOutAllDevices(FOdysseyAccountDone Done);
	// Permanently deletes the account and all its server data (password + explicit confirmation).
	void DeleteAccount(const FString& Password, FOdysseyAccountDone Done);
	// Back to Welcome from Guest (guest saves are kept on the device).
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Account") void LeaveGuest();

	// ------------------------------------------------------------ profile / saves (signed in)
	void FetchProfile(FOdysseyAccountJsonDone Done);
	// Fields: avatar / settings / progression / missions / discoveries / unlocks (any subset).
	void UpdateProfile(TSharedRef<FJsonObject> Fields, FOdysseyAccountJsonDone Done);
	void ListCloudSaves(TFunction<void(const FOdysseyAccountResult&, const TArray<FOdysseyCloudSaveMeta>&)> Done);
	void GetCloudSave(int32 Slot, FOdysseyAccountJsonDone Done);
	// BaseRevision 0 = slot was empty when this save started. 409 -> Result.Error == Conflict and
	// Data["server"] = the newer server copy's metadata (nothing was overwritten).
	void PutCloudSave(int32 Slot, int32 BaseRevision, const FString& PayloadJson, const FDateTime& ClientSavedAt, FOdysseyAccountJsonDone Done);

	// ------------------------------------------------------------ state
	UFUNCTION(BlueprintPure, Category = "Odyssey|Account") EOdysseyAccountState GetState() const { return State; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Account") EOdysseyLinkPhase GetLinkPhase() const { return LinkPhase; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Account") bool IsSignedIn() const { return State == EOdysseyAccountState::SignedIn; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Account") const FOdysseyAccountUser& GetUser() const { return User; }
	// Local save namespace: "guest" or "u_<userId>" (account data is erased with the account).
	FString GetSaveOwner() const;
	TSharedPtr<FJsonObject> GetCachedProfile() const { return CachedProfile; }
	int32 GetProfileRevision() const { return ProfileRevision; }

	UPROPERTY(BlueprintAssignable, Category = "Odyssey|Account") FOdysseyAccountStateSignature OnStateChanged;
	UPROPERTY(BlueprintAssignable, Category = "Odyssey|Account") FOdysseyLinkPhaseSignature OnLinkPhaseChanged;

	// Test hook: forget everything stored locally for the session (never touches saves).
	void ResetLocalSessionForTests();
#if WITH_DEV_AUTOMATION_TESTS
	// Test hook: make the in-memory access token look expired so the next request must refresh.
	void ExpireAccessTokenForTests() { AccessIssuedAt = 0.0; }
	const FString& GetRefreshTokenForTests() const { return RefreshToken; }
#endif

private:
	struct FRequest
	{
		FString Verb;
		FString Path;
		TSharedPtr<FJsonObject> Body;
		bool bAuth = false;
		bool bRetriedAfterRefresh = false;
		int32 Attempt = 0;
		double StartedAt = 0.0;
		FOdysseyAccountJsonDone Done;
	};

	void Send(TSharedRef<FRequest> Req);
	void HandleResponse(TSharedRef<FRequest> Req, int32 Status, const FString& Body, bool bConnected);
	void ScheduleRetry(TSharedRef<FRequest> Req, float DelaySeconds);
	void Finish(TSharedRef<FRequest> Req, const FOdysseyAccountResult& Result, TSharedPtr<FJsonObject> Data);

	void RefreshSession(TFunction<void(bool /*bOk*/)> Then);
	void AcceptSession(TSharedPtr<FJsonObject> Data);
	void ClearSession(bool bEraseAccountLocalData);
	void SetState(EOdysseyAccountState NewState);
	void BeginActivity();
	void EndActivity();
	void SetLinkPhase(EOdysseyLinkPhase Phase);
	void SaveAccountCache() const;
	void LoadAccountCache();

	static FOdysseyAccountResult Classify(int32 Status, TSharedPtr<FJsonObject> Envelope, bool bConnected);
	FString BaseUrl() const;

	EOdysseyAccountState State = EOdysseyAccountState::Unknown;
	EOdysseyLinkPhase LinkPhase = EOdysseyLinkPhase::Idle;
	FOdysseyAccountUser User;
	FString AccessToken;   // memory only
	FString RefreshToken;  // memory + FOdysseySecureStore
	double AccessIssuedAt = 0.0;
	TSharedPtr<FJsonObject> CachedProfile;
	int32 ProfileRevision = 0;

	bool bRefreshing = false;
	TArray<TFunction<void(bool)>> RefreshWaiters;
	int32 ActiveRequests = 0;
	double ActivitySince = 0.0;
	FTSTicker::FDelegateHandle PhaseTicker;
};
