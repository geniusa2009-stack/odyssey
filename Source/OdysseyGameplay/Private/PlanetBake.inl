// Offline authoring hooks for the single partitioned region. No editor modules in packaged builds.
#if WITH_EDITOR
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/HLOD/HLODLayer.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraSystemFactoryNew.h"
#include "NiagaraEditorUtilities.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/UObjectHash.h"

FString AOdysseySurfaceOperations::ConfigureRegion(UWorld* World)
{
    if(!World || !World->GetOutermost()->GetName().Equals(TEXT("/Game/Region01/L_Horizon")))return TEXT("Wrong map");
    UWorldPartition* Partition=World->GetWorldPartition();
    if(!Partition)return TEXT("Unpartitioned");
    Partition->Modify();
    Partition->SetEnableStreaming(true);
    // A 256 m cell with two neighbouring rings. Do not change the distances on HLOD grids.
    FString Grid;
    ForEachObjectWithOuter(Partition,[&](UObject* Settings)
    {
        const auto* Type=Settings->GetClass();
        auto* Distance=FindFProperty<FIntProperty>(Type,TEXT("LoadingRange"));
        auto* Size=FindFProperty<FUInt32Property>(Type,TEXT("CellSize"));
        auto* Index=FindFProperty<FIntProperty>(Type,TEXT("HLODIndex"));
        if(!Distance || !Size || (Index && Index->GetPropertyValue_InContainer(Settings)!=INDEX_NONE))return;
        Settings->Modify();
        Size->SetPropertyValue_InContainer(Settings,25600);
        Distance->SetPropertyValue_InContainer(Settings,52000);
        Grid=Settings->GetName();
    },EGetObjectsFlags::IncludeNestedObjects);
    if(!Partition->GetDefaultHLODLayer())
        Partition->SetDefaultHLODLayer(LoadObject<UHLODLayer>(nullptr,TEXT("/Engine/Maps/Templates/HLODs/HLODLayer_Instanced.HLODLayer_Instanced")));
    const TCHAR* PackageName=TEXT("/Game/Region01/Environment/NS_Saltation");
    if(!FPackageName::DoesPackageExist(PackageName))
    {
        UNiagaraEmitter* Source=LoadObject<UNiagaraEmitter>(nullptr,TEXT("/Niagara/DefaultAssets/Templates/Emitters/BlowingParticles.BlowingParticles"));
        if(!Source)return TEXT("Missing emitter");
        auto* P=CreatePackage(PackageName);
        auto* System=NewObject<UNiagaraSystem>(P,TEXT("NS_Saltation"),RF_Public|RF_Standalone|RF_Transactional);
        UNiagaraSystemFactoryNew::InitializeSystem(System,true);
        FNiagaraEditorUtilities::AddEmitterToSystem(*System,*Source,Source->GetExposedVersion().VersionGuid,true);
        System->RequestCompile(false);
        FAssetRegistryModule::AssetCreated(System);
        System->MarkPackageDirty();
    }
    World->MarkPackageDirty();
    return FString::Printf(TEXT("Streaming=%d Grid=%s HLOD=%s"),Partition->IsStreamingEnabled(),*Grid,*GetNameSafe(Partition->GetDefaultHLODLayer()));
}
#endif
