// Non-secret account state kept on the device so returning players skip onboarding. Never holds a
// password or token (the refresh token lives only in FOdysseySecureStore).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"

#include "OdysseyAccountCache.generated.h"

UCLASS()
class ODYSSEYACCOUNT_API UOdysseyAccountCache : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* SlotName = TEXT("Odyssey_AccountCache");

	UPROPERTY() bool bGuest = false;      // player chose "Continue as Guest"
	UPROPERTY() bool bSignedIn = false;   // a session existed at last exit
	UPROPERTY() FString UserId;
	UPROPERTY() FString Email;
	UPROPERTY() FString DisplayName;
};
