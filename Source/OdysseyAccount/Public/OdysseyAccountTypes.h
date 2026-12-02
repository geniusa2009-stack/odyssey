// Shared types of the ODYSSEY account client (Services/identity contract).
#pragma once

#include "CoreMinimal.h"

#include "OdysseyAccountTypes.generated.h"

// Where the player is in the account flow.
UENUM(BlueprintType)
enum class EOdysseyAccountState : uint8
{
	Unknown,     // startup, nothing decided yet
	Restoring,   // a stored session is being refreshed
	SignedOut,   // show Welcome (Guest / Sign In / Create Account)
	Guest,       // playing locally, no server account
	SignedIn     // authenticated session
};

// Network phase shown to the player while a request is in flight.
UENUM(BlueprintType)
enum class EOdysseyLinkPhase : uint8
{
	Idle,
	Connecting,   // first attempt
	WakingServer, // slow / retrying: the free-tier server may be cold ("Establishing secure link...")
	Offline       // no connection after bounded retries
};

// Why a request failed, as the UI needs it (never raw transport text).
UENUM(BlueprintType)
enum class EOdysseyAccountError : uint8
{
	None,
	InvalidCredentials, // 401 on sign-in / wrong password
	EmailUnavailable,   // 409 on registration (shown neutrally)
	Validation,         // 400: input rejected
	RateLimited,        // 429
	SessionExpired,     // refresh failed: back to sign-in, local data kept
	Conflict,           // 409 SAVE_CONFLICT
	NotFound,           // 404
	Offline,            // no connection / DNS / timeout after retries
	Server              // 5xx after retries
};

USTRUCT(BlueprintType)
struct ODYSSEYACCOUNT_API FOdysseyAccountUser
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") FString UserId;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") FString Email;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") FString DisplayName;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") FString Role;
};

// Metadata of one cloud save slot (no payload).
USTRUCT(BlueprintType)
struct ODYSSEYACCOUNT_API FOdysseyCloudSaveMeta
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") int32 Revision = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") int32 SizeBytes = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FString Sha256;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FDateTime ClientSavedAt;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FString DeviceLabel;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FString GameVersion;
};

// Result of a request (success or a classified error plus a short, player-safe message).
USTRUCT(BlueprintType)
struct ODYSSEYACCOUNT_API FOdysseyAccountResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") bool bOk = false;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") EOdysseyAccountError Error = EOdysseyAccountError::None;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") int32 HttpStatus = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") FString ServerCode;  // e.g. SAVE_CONFLICT
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Account") FText Message;      // player-safe
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOdysseyAccountStateSignature, EOdysseyAccountState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOdysseyLinkPhaseSignature, EOdysseyLinkPhase, Phase);
