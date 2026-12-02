// Player appearance: resolves the Character Creator choices (cloud profile when signed in,
// otherwise the active local save), loads the configured player mesh asynchronously, tints its
// material slots, picks a LOD floor from the graphics preset, and falls back to an engine-shape
// astronaut placeholder while no character has been imported.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OdysseyAvatarTypes.h"
#include "OdysseySettingsSubsystem.h"

#include "OdysseyAvatarComponent.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
struct FStreamableHandle;

UCLASS(ClassGroup = (Odyssey), meta = (BlueprintSpawnableComponent))
class ODYSSEYPLAYER_API UOdysseyAvatarComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOdysseyAvatarComponent();

	// Re-read the avatar choices and rebuild the look (e.g. after the Character Creator saves).
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Avatar") void Refresh();
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Avatar") void ApplySpec(const FOdysseyAvatarSpec& NewSpec);
	UFUNCTION(BlueprintPure, Category = "Odyssey|Avatar") const FOdysseyAvatarSpec& GetSpec() const { return Spec; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Avatar") bool IsUsingPlaceholder() const { return bPlaceholder; }

	// Lowest LOD index the player mesh may use: phones keep LOD0 (~30k tris) for High/Ultra only.
	static int32 MinLodForPreset(EOdysseyQualityPreset Preset, bool bMobile);
	bool HasPlaceholderAssets() const { return CylinderMesh && SphereMesh && CubeMesh && ShapeMaterial; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FOdysseyAvatarSpec ResolveSpec() const;
	void RequestMesh();
	void OnMeshLoaded();
	void BuildPlaceholder();
	void ClearPlaceholder();
	void ApplyColors();
	void ApplyLod();
	UFUNCTION() void HandleSettingsChanged();

	FOdysseyAvatarSpec Spec;
	TSharedPtr<FStreamableHandle> LoadHandle;
	bool bPlaceholder = false;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PlaceholderParts;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> ShapeMaterial;
};
