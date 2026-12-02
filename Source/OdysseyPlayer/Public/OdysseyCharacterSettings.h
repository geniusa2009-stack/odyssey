// Player character content configuration (Project Settings > Game > ODYSSEY Character).
// Until the VRoid character is imported, PlayerMesh stays empty and the avatar component
// shows the engine-shape astronaut placeholder. See Docs/GooglePlay/CHARACTER_PIPELINE.md.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "OdysseyCharacterSettings.generated.h"

class UAnimInstance;
class USkeletalMesh;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "ODYSSEY Character"))
class ODYSSEYPLAYER_API UOdysseyCharacterSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UOdysseyCharacterSettings();
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Imported player body (VRM -> UE5 skeleton). Loaded asynchronously; never a hard reference,
	// so the character can live in its own Play Asset Delivery chunk.
	UPROPERTY(Config, EditAnywhere, Category = "Mesh") TSoftObjectPtr<USkeletalMesh> PlayerMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Mesh") TSoftClassPtr<UAnimInstance> PlayerAnimClass;
	// Mesh placement inside the 90 cm half-height capsule (UE mannequin convention).
	UPROPERTY(Config, EditAnywhere, Category = "Mesh") FVector MeshOffset = FVector(0.f, 0.f, -90.f);
	UPROPERTY(Config, EditAnywhere, Category = "Mesh") FRotator MeshRotation = FRotator(0.f, -90.f, 0.f);

	// Material slot name -> avatar colour key (FOdysseyAvatarSpec::Keys()). The slot's material
	// must expose a vector parameter named ColorParameter (the ODYSSEY character master material).
	UPROPERTY(Config, EditAnywhere, Category = "Customisation") TMap<FName, FString> SlotColorKeys;
	UPROPERTY(Config, EditAnywhere, Category = "Customisation") FName ColorParameter = TEXT("Tint");

	// Show the engine-shape astronaut when PlayerMesh is unset or fails to load.
	UPROPERTY(Config, EditAnywhere, Category = "Placeholder") bool bPlaceholderWhenNoMesh = true;
};
