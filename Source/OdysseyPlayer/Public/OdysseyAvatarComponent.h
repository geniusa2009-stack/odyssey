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

class USkeletalMeshComponent;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EOdysseyOutfit : uint8 { Flight, EVA, Field, Base };

UENUM(BlueprintType)
enum class EOdysseyHelmet : uint8 { Off, Open, Sealed };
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
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Avatar") void Wear(EOdysseyOutfit Outfit, EOdysseyHelmet Helmet);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Avatar") void SetExpression(float Smile, float Concern, float JawOpen, float Rounded);
	UFUNCTION(BlueprintPure, Category = "Odyssey|Avatar") EOdysseyOutfit GetOutfit() const { return CurrentOutfit; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Avatar") EOdysseyHelmet GetHelmet() const { return CurrentHelmet; }
	// Apply a complete identity through the same facePreset used by the saved avatar.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Avatar") bool SelectCrew(int32 Number);
	UFUNCTION(BlueprintPure, Category = "Odyssey|Avatar") int32 GetCrewNumber() const { return CrewNumber; }
	float LegOffsetCm() const;
	float ShoulderScale() const;
	USkeletalMeshComponent* GetHair() const { return Hair; }
	bool HasCrewBody() const { return Head != nullptr; }
	USkeletalMeshComponent* GetHead() const { return Head; }
	void UpdateLocalView(bool bFirstPerson);
	void ReachFor(const FVector& WorldTarget);
	bool GetReach(FVector& Target, float& Alpha) const;
	void UpdateCrew(float DeltaTime, bool bFirstPerson);
	bool HasPlaceholderAssets() const { return CylinderMesh && SphereMesh && CubeMesh && ShapeMaterial; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FOdysseyAvatarSpec ResolveSpec() const;
	void RequestMesh();
	void OnMeshLoaded();
	void AttachCrewParts();
	void RequestIdentity();
	void IdentityReady();
	void OutfitReady();
	void BuildPlaceholder();
	void ClearPlaceholder();
	void ApplyColors();
	void ApplyLod();
	UFUNCTION() void HandleSettingsChanged();

	FOdysseyAvatarSpec Spec;
	int32 CrewNumber = 1;
	TSharedPtr<FStreamableHandle> IdentityHandle;
	TSharedPtr<FStreamableHandle> LoadHandle;
	TSharedPtr<FStreamableHandle> WardrobeHandle;
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Head;
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Hair;
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> HelmetShell;
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Visor;
	EOdysseyOutfit CurrentOutfit = EOdysseyOutfit::Flight;
	EOdysseyHelmet CurrentHelmet = EOdysseyHelmet::Off;
	EOdysseyOutfit RequestedOutfit = EOdysseyOutfit::Flight;
	EOdysseyHelmet RequestedHelmet = EOdysseyHelmet::Off;
	TWeakObjectPtr<APlayerController> HiddenFor;
	bool bLocalHeadHidden = false;
	float NextBlink = 2.65f;
	float ReachTime = 0.f;
	FVector ReachPoint = FVector::ZeroVector;
	bool bPlaceholder = false;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PlaceholderParts;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> ShapeMaterial;
};
