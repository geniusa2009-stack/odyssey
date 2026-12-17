// Editor-only maintenance. Change FBX source links without reimporting a locked mesh.
#if WITH_EDITOR
#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSourceData.h"
#include "EditorFramework/AssetImportData.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
namespace
{
void LinkNomadSources(const TArray<FString>& Args)
{
    if (Args.Num()!=2) return;
    const bool Freight=Args[0]==TEXT("MuleG1");
    const bool Walker=Args[0]==TEXT("SpiderG1");
    const bool Scout=Args[0]==TEXT("MantisG1");
    if ((!Freight && !Walker && !Scout && Args[0]!=TEXT("G1") && Args[0]!=TEXT("G2") && Args[0]!=TEXT("G3") && Args[0]!=TEXT("G4")) ||
        !Args[1].StartsWith(Freight?TEXT("SM_MU1_"):Walker?TEXT("SM_SP1_"):Scout?TEXT("SM_MT1_"):TEXT("SM_NM")) || !FChar::IsAlpha(Args[1][0])) return;
    for (TCHAR C:Args[1]) if (!FChar::IsAlnum(C) && C!='_') return;
    const FString Folder=(Freight || Scout || Walker) ? FString(TEXT("G1/")) : Args[0]==TEXT("G1") ? FString() : Args[0]+TEXT("/");
    const FString Package=FString(Freight?TEXT("/Game/Vehicles/Mule/"):Walker?TEXT("/Game/Vehicles/Spider/"):Scout?TEXT("/Game/Vehicles/Mantis/"):TEXT("/Game/Vehicles/Nomad/"))+Folder+TEXT("Modules/")+Args[1];
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+Args[1]));
    if (!Mesh || !Mesh->GetAssetImportData() || Mesh->GetNumSourceModels()!=4) return;
    const FString Source=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir())/(Freight?TEXT("ArtSource/Mule"):Walker?TEXT("ArtSource/Spider"):Scout?TEXT("ArtSource/Mantis"):TEXT("ArtSource/Nomad"))/Folder/TEXT("Interchange");
    FString Files[4];
    for (int32 L=0;L<4;++L)
    {
        Files[L]=Source/FString::Printf(TEXT("LOD%d/%s.fbx"),L,*Args[1]);
        if (!FPaths::FileExists(Files[L])) return;
    }
    Mesh->GetAssetImportData()->Update(Files[0]);
    for (int32 L=1;L<4;++L)
    {
        auto& Model=Mesh->GetSourceModel(L);
        Model.SourceImportFilename=UAssetImportData::SanitizeImportFilename(Files[L],Mesh->GetOutermost());
        if (!FPaths::FileExists(UAssetImportData::ResolveImportFilename(Model.SourceImportFilename,Mesh->GetOutermost()))) return;
    }
    Mesh->MarkPackageDirty();
    UE_LOG(LogTemp,Display,TEXT("%s_LINKED %s"),Freight?TEXT("MULE"):Walker?TEXT("SPIDER"):Scout?TEXT("MANTIS"):TEXT("NOMAD"),*Args[1]);
}
FAutoConsoleCommand RelinkNomad(TEXT("Odyssey.Nomad.LinkSources"),TEXT("Generation and mesh name. Run through the Nomad import script."),
    FConsoleCommandWithArgsDelegate::CreateStatic(&LinkNomadSources));
}
#endif
