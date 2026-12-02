// ODYSSEY account service configuration (public, non-secret). Project Settings > Game > ODYSSEY Account.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "OdysseyAccountSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "ODYSSEY Account"))
class ODYSSEYACCOUNT_API UOdysseyAccountSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	// Public base URL of Services/identity (HTTPS only; no credentials ever live in config).
	UPROPERTY(EditAnywhere, Config, Category = "Service")
	FString IdentityBaseUrl = TEXT("https://odyssey-identity.onrender.com");

	// Per-attempt timeout. The first request after the free-tier server sleeps can take ~30-60 s.
	UPROPERTY(EditAnywhere, Config, Category = "Service", meta = (ClampMin = "5.0"))
	float RequestTimeoutSeconds = 20.f;

	// Total time spent retrying transient failures (network, timeout, 5xx) before going "offline".
	UPROPERTY(EditAnywhere, Config, Category = "Service", meta = (ClampMin = "10.0"))
	float MaxRetryWindowSeconds = 75.f;

	// After this long without an answer the UI says "Establishing secure link..." instead of "Connecting".
	UPROPERTY(EditAnywhere, Config, Category = "Service", meta = (ClampMin = "1.0"))
	float WakingServerAfterSeconds = 4.f;

	// Number of cloud save slots the server allows (Services/identity SAVE_MAX_SLOTS).
	UPROPERTY(EditAnywhere, Config, Category = "Saves", meta = (ClampMin = "1", ClampMax = "16"))
	int32 SaveSlots = 3;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
