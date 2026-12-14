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
    if (Args.Num()!=2 || (Args[0]!=TEXT("G1") && Args[0]!=TEXT("G2") && Args[0]!=TEXT("G3") && Args[0]!=TEXT("G4")) ||
        !Args[1].StartsWith(TEXT("SM_NM")) || !FChar::IsAlpha(Args[1][0])) return;
    for (TCHAR C:Args[1]) if (!FChar::IsAlnum(C) && C!='_') return;
    const FString Folder=Args[0]==TEXT("G1") ? FString() : Args[0]+TEXT("/");
    const FString Package=TEXT("/Game/Vehicles/Nomad/")+Folder+TEXT("Modules/")+Args[1];
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+Args[1]));
    if (!Mesh || !Mesh->GetAssetImportData() || Mesh->GetNumSourceModels()!=4) return;
    const FString Source=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir())/TEXT("ArtSource/Nomad")/Folder/TEXT("Interchange");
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
    UE_LOG(LogTemp,Display,TEXT("NOMAD_LINKED %s"),*Args[1]);
}
FAutoConsoleCommand RelinkNomad(TEXT("Odyssey.Nomad.LinkSources"),TEXT("Generation and mesh name. Run through the Nomad import script."),
    FConsoleCommandWithArgsDelegate::CreateStatic(&LinkNomadSources));
}
#endif
