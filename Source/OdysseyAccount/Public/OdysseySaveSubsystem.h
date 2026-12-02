// Game progress: local saves always, cloud sync when signed in. Never silently overwrites a newer save.
//
//   Local files are namespaced by owner: Odyssey_guest_slotN / Odyssey_u_<userId>_slotN, so deleting an
//   account erases only that account's local copy and never a guest's progress.
//   Sync (per slot) uses the server revision the local copy was based on:
//     local unchanged + cloud newer            -> pull
//     local changed  + cloud == base revision  -> push (base = that revision)
//     local changed  + cloud moved on          -> CONFLICT: player picks "Use Local Save" / "Use Cloud Save"
//   "Use Local" re-pushes based on the cloud's revision (explicit, informed overwrite).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OdysseyAccountTypes.h"

#include "OdysseySaveSubsystem.generated.h"

class FJsonObject;

// The game state stored in a save (JSON payload, schema-versioned).
USTRUCT(BlueprintType)
struct ODYSSEYACCOUNT_API FOdysseySaveData
{
	GENERATED_BODY()

	static constexpr int32 CurrentSchema = 1;

	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") int32 SchemaVersion = CurrentSchema;
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") FString CurrentMission;   // e.g. earth_command_power
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") FString MissionStage;
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") FString CurrentLocation;  // earth / moon / mars / earth_command
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") TArray<FString> CompletedMissions;
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") TArray<FString> Discoveries;
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") TArray<FString> Unlocks;
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") TMap<FString, FString> Avatar;  // character creator choices
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") int32 Level = 1;
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") int32 Experience = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Save") FDateTime SavedAt;

	FString ToJson() const;
	static bool FromJson(const FString& Json, FOdysseySaveData& Out);
	// Short, player-facing progress line for the conflict dialog, e.g. "Earth Command · 3 discoveries".
	FText Summary() const;
};

UCLASS()
class ODYSSEYACCOUNT_API UOdysseyPlayerSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() FString PayloadJson;
	UPROPERTY() FDateTime SavedAt;
	UPROPERTY() int32 BaseCloudRevision = 0;  // server revision this copy is based on (0 = never synced)
	UPROPERTY() bool bDirty = false;          // changed since the last successful sync
};

USTRUCT(BlueprintType)
struct ODYSSEYACCOUNT_API FOdysseySaveConflict
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FDateTime LocalSavedAt;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FText LocalSummary;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FDateTime CloudSavedAt;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FText CloudSummary;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Save") FString CloudDevice;
	int32 CloudRevision = 0;
	FString CloudPayload;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOdysseySaveConflictSignature, const FOdysseySaveConflict&, Conflict);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOdysseySaveLoadedSignature, int32, Slot);

UENUM(BlueprintType)
enum class EOdysseySyncResult : uint8
{
	UpToDate, Pushed, Pulled, Conflict, LocalOnly, Failed
};

UCLASS()
class ODYSSEYACCOUNT_API UOdysseySaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UOdysseySaveSubsystem* Get(const UObject* WorldContext);

	// The active slot's data (loaded from disk for the current owner on demand).
	const FOdysseySaveData& GetData() const { return Data; }
	int32 GetActiveSlot() const { return ActiveSlot; }

	// Mutations mark the save dirty and write it locally right away (autosave).
	void SetMission(const FString& MissionId, const FString& Stage);
	void CompleteMission(const FString& MissionId);
	void SetLocation(const FString& LocationId);
	void RecordDiscovery(const FString& DiscoveryId);
	void AddUnlock(const FString& UnlockId);
	void SetAvatar(const TMap<FString, FString>& Avatar);

	// Load the active slot for whoever is signed in (guest or account); call on account changes.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Save") void LoadActiveSlot(int32 Slot = 0);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Save") void SaveLocal();
	// Sync the active slot with the cloud (no-op for guests). Done(result) on completion.
	void SyncActiveSlot(TFunction<void(EOdysseySyncResult)> Done = nullptr);
	// Resolve a conflict raised by SyncActiveSlot.
	void ResolveConflict(bool bUseLocal, TFunction<void(EOdysseySyncResult)> Done = nullptr);
	bool HasPendingConflict() const { return PendingConflict.IsSet(); }
	const FOdysseySaveConflict* GetPendingConflict() const { return PendingConflict.GetPtrOrNull(); }

	// Erase every local save of a guest (only on explicit player request; never automatic).
	void DeleteGuestSaves();

	UPROPERTY(BlueprintAssignable, Category = "Odyssey|Save") FOdysseySaveConflictSignature OnConflict;
	UPROPERTY(BlueprintAssignable, Category = "Odyssey|Save") FOdysseySaveLoadedSignature OnLoaded;

private:
	FString SlotFile(int32 Slot) const;
	UOdysseyPlayerSave* LoadFile(int32 Slot) const;
	void WriteFile(bool bDirty, int32 BaseRevision);
	void Mutated();
	UFUNCTION() void HandleAccountState(EOdysseyAccountState State);

	FOdysseySaveData Data;
	int32 ActiveSlot = 0;
	int32 BaseCloudRevision = 0;
	bool bDirty = false;
	FString LoadedOwner;
	TOptional<FOdysseySaveConflict> PendingConflict;
	bool bSyncing = false;
};
