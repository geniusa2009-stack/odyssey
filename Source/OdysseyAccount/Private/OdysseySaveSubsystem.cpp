#include "OdysseySaveSubsystem.h"

#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "OdysseyAccountSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// ================================================================ save data <-> JSON
FString FOdysseySaveData::ToJson() const
{
	TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("schemaVersion"), SchemaVersion);
	O->SetStringField(TEXT("currentMission"), CurrentMission);
	O->SetStringField(TEXT("missionStage"), MissionStage);
	O->SetStringField(TEXT("currentLocation"), CurrentLocation);
	auto Arr = [](const TArray<FString>& In)
	{
		TArray<TSharedPtr<FJsonValue>> A;
		for (const FString& S : In) A.Add(MakeShared<FJsonValueString>(S));
		return A;
	};
	O->SetArrayField(TEXT("completedMissions"), Arr(CompletedMissions));
	O->SetArrayField(TEXT("discoveries"), Arr(Discoveries));
	O->SetArrayField(TEXT("unlocks"), Arr(Unlocks));
	TSharedRef<FJsonObject> Av = MakeShared<FJsonObject>();
	for (const TPair<FString, FString>& P : Avatar) Av->SetStringField(P.Key, P.Value);
	O->SetObjectField(TEXT("avatar"), Av);
	O->SetNumberField(TEXT("level"), Level);
	O->SetNumberField(TEXT("experience"), Experience);
	O->SetStringField(TEXT("savedAt"), SavedAt.ToIso8601());
	FString Out;
	TSharedRef<TJsonWriter<>> W = TJsonWriterFactory<>::Create(&Out);
	FJsonSerializer::Serialize(O, W);
	return Out;
}

bool FOdysseySaveData::FromJson(const FString& Json, FOdysseySaveData& Out)
{
	TSharedPtr<FJsonObject> O;
	TSharedRef<TJsonReader<>> R = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(R, O) || !O.IsValid()) return false;
	FOdysseySaveData D;
	D.SchemaVersion = static_cast<int32>(O->GetNumberField(TEXT("schemaVersion")));
	if (D.SchemaVersion < 1 || D.SchemaVersion > CurrentSchema) return false;  // unknown future format: never load it
	O->TryGetStringField(TEXT("currentMission"), D.CurrentMission);
	O->TryGetStringField(TEXT("missionStage"), D.MissionStage);
	O->TryGetStringField(TEXT("currentLocation"), D.CurrentLocation);
	O->TryGetStringArrayField(TEXT("completedMissions"), D.CompletedMissions);
	O->TryGetStringArrayField(TEXT("discoveries"), D.Discoveries);
	O->TryGetStringArrayField(TEXT("unlocks"), D.Unlocks);
	const TSharedPtr<FJsonObject>* Av = nullptr;
	if (O->TryGetObjectField(TEXT("avatar"), Av))
	{
		for (const auto& P : (*Av)->Values) D.Avatar.Add(FString(*P.Key), P.Value->AsString());
	}
	double Num = 0;
	if (O->TryGetNumberField(TEXT("level"), Num)) D.Level = static_cast<int32>(Num);
	if (O->TryGetNumberField(TEXT("experience"), Num)) D.Experience = static_cast<int32>(Num);
	FString When;
	if (O->TryGetStringField(TEXT("savedAt"), When)) FDateTime::ParseIso8601(*When, D.SavedAt);
	Out = MoveTemp(D);
	return true;
}

FText FOdysseySaveData::Summary() const
{
	const FString Where = CurrentLocation.IsEmpty() ? FString(TEXT("Earth orbit")) : CurrentLocation.Replace(TEXT("_"), TEXT(" "));
	return FText::Format(NSLOCTEXT("OdysseySave", "Summary", "{0} · {1} discoveries · {2} missions completed"),
		FText::FromString(Where.ToUpper()), FText::AsNumber(Discoveries.Num()), FText::AsNumber(CompletedMissions.Num()));
}

// ================================================================ subsystem
void UOdysseySaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UOdysseyAccountSubsystem>();
	Super::Initialize(Collection);
	if (UOdysseyAccountSubsystem* A = GetGameInstance()->GetSubsystem<UOdysseyAccountSubsystem>())
	{
		A->OnStateChanged.AddDynamic(this, &UOdysseySaveSubsystem::HandleAccountState);
	}
	LoadActiveSlot(0);
}

UOdysseySaveSubsystem* UOdysseySaveSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOdysseySaveSubsystem>() : nullptr;
}

void UOdysseySaveSubsystem::HandleAccountState(EOdysseyAccountState State)
{
	// Switching between guest / account / signed-out swaps the local namespace; nothing is deleted here.
	const UOdysseyAccountSubsystem* A = GetGameInstance()->GetSubsystem<UOdysseyAccountSubsystem>();
	if (A && A->GetSaveOwner() != LoadedOwner)
	{
		LoadActiveSlot(ActiveSlot);
	}
	if (State == EOdysseyAccountState::SignedIn)
	{
		SyncActiveSlot();
	}
}

FString UOdysseySaveSubsystem::SlotFile(int32 Slot) const
{
	const UOdysseyAccountSubsystem* A = GetGameInstance()->GetSubsystem<UOdysseyAccountSubsystem>();
	return FString::Printf(TEXT("Odyssey_%s_slot%d"), A ? *A->GetSaveOwner() : TEXT("guest"), Slot);
}

UOdysseyPlayerSave* UOdysseySaveSubsystem::LoadFile(int32 Slot) const
{
	return Cast<UOdysseyPlayerSave>(UGameplayStatics::LoadGameFromSlot(SlotFile(Slot), 0));
}

void UOdysseySaveSubsystem::LoadActiveSlot(int32 Slot)
{
	ActiveSlot = Slot;
	const UOdysseyAccountSubsystem* A = GetGameInstance()->GetSubsystem<UOdysseyAccountSubsystem>();
	LoadedOwner = A ? A->GetSaveOwner() : FString(TEXT("guest"));
	PendingConflict.Reset();
	Data = FOdysseySaveData();
	BaseCloudRevision = 0;
	bDirty = false;
	if (const UOdysseyPlayerSave* F = LoadFile(Slot))
	{
		FOdysseySaveData Loaded;
		if (FOdysseySaveData::FromJson(F->PayloadJson, Loaded))
		{
			Data = MoveTemp(Loaded);
			BaseCloudRevision = F->BaseCloudRevision;
			bDirty = F->bDirty;
		}
	}
	OnLoaded.Broadcast(ActiveSlot);
}

void UOdysseySaveSubsystem::WriteFile(bool bInDirty, int32 BaseRevision)
{
	bDirty = bInDirty;
	BaseCloudRevision = BaseRevision;
	if (UOdysseyPlayerSave* F = Cast<UOdysseyPlayerSave>(UGameplayStatics::CreateSaveGameObject(UOdysseyPlayerSave::StaticClass())))
	{
		F->PayloadJson = Data.ToJson();
		F->SavedAt = Data.SavedAt;
		F->BaseCloudRevision = BaseRevision;
		F->bDirty = bInDirty;
		UGameplayStatics::AsyncSaveGameToSlot(F, SlotFile(ActiveSlot), 0);  // async: never stalls a frame
	}
}

void UOdysseySaveSubsystem::SaveLocal()
{
	Data.SavedAt = FDateTime::UtcNow();
	WriteFile(true, BaseCloudRevision);
}

void UOdysseySaveSubsystem::Mutated()
{
	SaveLocal();
}

void UOdysseySaveSubsystem::SetMission(const FString& MissionId, const FString& Stage)
{
	if (Data.CurrentMission == MissionId && Data.MissionStage == Stage) return;
	Data.CurrentMission = MissionId;
	Data.MissionStage = Stage;
	Mutated();
}

void UOdysseySaveSubsystem::CompleteMission(const FString& MissionId)
{
	if (Data.CompletedMissions.Contains(MissionId)) return;
	Data.CompletedMissions.Add(MissionId);
	Mutated();
}

void UOdysseySaveSubsystem::SetLocation(const FString& LocationId)
{
	if (Data.CurrentLocation == LocationId) return;
	Data.CurrentLocation = LocationId;
	Mutated();
}

void UOdysseySaveSubsystem::RecordDiscovery(const FString& DiscoveryId)
{
	if (Data.Discoveries.Contains(DiscoveryId)) return;
	Data.Discoveries.Add(DiscoveryId);
	Mutated();
}

void UOdysseySaveSubsystem::AddUnlock(const FString& UnlockId)
{
	if (Data.Unlocks.Contains(UnlockId)) return;
	Data.Unlocks.Add(UnlockId);
	Mutated();
}

void UOdysseySaveSubsystem::SetAvatar(const TMap<FString, FString>& Avatar)
{
	if (Data.Avatar.OrderIndependentCompareEqual(Avatar)) return;
	Data.Avatar = Avatar;
	Mutated();
}

void UOdysseySaveSubsystem::DeleteGuestSaves()
{
	for (int32 i = 0; i < 16; ++i) UGameplayStatics::DeleteGameInSlot(FString::Printf(TEXT("Odyssey_guest_slot%d"), i), 0);
	if (LoadedOwner == TEXT("guest")) LoadActiveSlot(ActiveSlot);
}

// ================================================================ cloud sync
void UOdysseySaveSubsystem::SyncActiveSlot(TFunction<void(EOdysseySyncResult)> Done)
{
	UOdysseyAccountSubsystem* A = GetGameInstance()->GetSubsystem<UOdysseyAccountSubsystem>();
	if (!A || !A->IsSignedIn())
	{
		if (Done) Done(EOdysseySyncResult::LocalOnly);
		return;
	}
	if (bSyncing || PendingConflict.IsSet())
	{
		if (Done) Done(PendingConflict.IsSet() ? EOdysseySyncResult::Conflict : EOdysseySyncResult::Failed);
		return;
	}
	bSyncing = true;
	const int32 Slot = ActiveSlot;
	A->ListCloudSaves([this, A, Slot, Done](const FOdysseyAccountResult& R, const TArray<FOdysseyCloudSaveMeta>& Metas)
	{
		if (!R.bOk || Slot != ActiveSlot)
		{
			bSyncing = false;
			if (Done) Done(EOdysseySyncResult::Failed);
			return;
		}
		const FOdysseyCloudSaveMeta* Cloud = Metas.FindByPredicate([Slot](const FOdysseyCloudSaveMeta& M) { return M.Slot == Slot; });
		const bool bHaveLocal = Data.SavedAt.GetTicks() != 0 || bDirty || !Data.CurrentMission.IsEmpty() || Data.Discoveries.Num() > 0;

		auto Push = [this, A, Slot, Done](int32 Base)
		{
			const FString Payload = Data.ToJson();
			A->PutCloudSave(Slot, Base, Payload, Data.SavedAt, FOdysseyAccountJsonDone::CreateWeakLambda(this,
				[this, Slot, Done](const FOdysseyAccountResult& PR, TSharedPtr<FJsonObject> PData)
				{
					bSyncing = false;
					if (PR.bOk && PData.IsValid() && Slot == ActiveSlot)
					{
						WriteFile(false, static_cast<int32>(PData->GetNumberField(TEXT("revision"))));
						if (Done) Done(EOdysseySyncResult::Pushed);
						return;
					}
					if (PR.Error == EOdysseyAccountError::Conflict)
					{
						// Raced with another device between list and put: re-run to surface the conflict.
						SyncActiveSlot(Done);
						return;
					}
					if (Done) Done(EOdysseySyncResult::Failed);
				}));
		};

		if (!Cloud)
		{
			if (bHaveLocal) { Push(0); return; }
			bSyncing = false;
			if (Done) Done(EOdysseySyncResult::UpToDate);
			return;
		}
		if (Cloud->Revision == BaseCloudRevision)
		{
			if (bDirty) { Push(BaseCloudRevision); return; }
			bSyncing = false;
			if (Done) Done(EOdysseySyncResult::UpToDate);
			return;
		}
		// The cloud moved on (another device). Fetch it to pull or to show the conflict.
		const int32 CloudRevision = Cloud->Revision;
		const FString CloudDevice = Cloud->DeviceLabel;
		A->GetCloudSave(Slot, FOdysseyAccountJsonDone::CreateWeakLambda(this,
			[this, Slot, CloudRevision, CloudDevice, Done](const FOdysseyAccountResult& GR, TSharedPtr<FJsonObject> GData)
			{
				bSyncing = false;
				FOdysseySaveData CloudData;
				const FString Payload = GData.IsValid() ? GData->GetStringField(TEXT("payload")) : FString();
				if (!GR.bOk || Slot != ActiveSlot || !FOdysseySaveData::FromJson(Payload, CloudData))
				{
					if (Done) Done(EOdysseySyncResult::Failed);
					return;
				}
				const bool bLocalHasProgress = bDirty && (!Data.CurrentMission.IsEmpty() || Data.Discoveries.Num() > 0 || Data.CompletedMissions.Num() > 0 || Data.Avatar.Num() > 0);
				if (!bLocalHasProgress)
				{
					Data = MoveTemp(CloudData);
					WriteFile(false, CloudRevision);
					OnLoaded.Broadcast(ActiveSlot);
					if (Done) Done(EOdysseySyncResult::Pulled);
					return;
				}
				FOdysseySaveConflict C;
				C.Slot = Slot;
				C.LocalSavedAt = Data.SavedAt;
				C.LocalSummary = Data.Summary();
				C.CloudSavedAt = CloudData.SavedAt;
				C.CloudSummary = CloudData.Summary();
				C.CloudDevice = CloudDevice;
				C.CloudRevision = CloudRevision;
				C.CloudPayload = Payload;
				PendingConflict = C;
				OnConflict.Broadcast(C);
				if (Done) Done(EOdysseySyncResult::Conflict);
			}));
	});
}

void UOdysseySaveSubsystem::ResolveConflict(bool bUseLocal, TFunction<void(EOdysseySyncResult)> Done)
{
	if (!PendingConflict.IsSet())
	{
		if (Done) Done(EOdysseySyncResult::UpToDate);
		return;
	}
	const FOdysseySaveConflict C = PendingConflict.GetValue();
	PendingConflict.Reset();
	if (bUseLocal)
	{
		// Explicit choice: overwrite the cloud copy, basing the write on the revision the player saw.
		WriteFile(true, C.CloudRevision);
		SyncActiveSlot(Done);
		return;
	}
	FOdysseySaveData CloudData;
	if (FOdysseySaveData::FromJson(C.CloudPayload, CloudData))
	{
		Data = MoveTemp(CloudData);
		WriteFile(false, C.CloudRevision);
		OnLoaded.Broadcast(ActiveSlot);
	}
	if (Done) Done(EOdysseySyncResult::Pulled);
}
