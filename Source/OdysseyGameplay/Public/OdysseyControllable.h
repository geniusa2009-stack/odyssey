// IOdysseyControllable: the common contract of everything the player can drive — the character,
// rover, aircraft, rocket, drone and future vehicles. Implemented by APawns, so possession itself is
// the engine's (APlayerController::Possess); UOdysseyPossessionManager decides *whether* and handles
// failure, UOdysseyInputRouter feeds the input, AOdysseyPlayerCameraManager reads the camera profiles.
#pragma once

#include "CoreMinimal.h"
#include "OdysseyGameplayTypes.h"
#include "UObject/Interface.h"

#include "OdysseyControllable.generated.h"

class AController;

UINTERFACE(MinimalAPI, BlueprintType, meta = (CannotImplementInterfaceInBlueprint))
class UOdysseyControllable : public UInterface
{
	GENERATED_BODY()
};

class ODYSSEYGAMEPLAY_API IOdysseyControllable
{
	GENERATED_BODY()

public:
	// --- possession -------------------------------------------------------------------------------
	virtual bool CanPossess(const AController* By, FText& OutReason) const = 0;
	virtual void OnPossessedByPlayer(AController* By) {}
	virtual void OnReleasedByPlayer(AController* By) {}
	// Leaving is refused while unsafe (fast aircraft, rocket in flight). OutReason is shown.
	virtual bool CanRelease(FText& OutReason) const { return true; }
	// Where the pilot steps out (world space), best first; the manager validates each with a sweep.
	virtual void GetExitCandidates(TArray<FTransform>& Out) const {}
	// False once destroyed / disabled — the manager returns control to the character.
	virtual bool IsControllable() const { return true; }

	// --- input (already filtered by the router) ----------------------------------------------------
	virtual void HandleControlFrame(const FOdysseyControlFrame& Frame, float DeltaSeconds);
	virtual void HandleMove(const FVector2D& Move) {}
	virtual void HandleLook(const FVector2D& LookDegrees) {}
	virtual void HandleVehicleAxis(EOdysseyVehicleAxis Axis, float Value) {}
	// Returns true if the action was consumed.
	virtual bool HandleAction(EOdysseyControlAction Action) { return false; }
	virtual void HandlePrimaryAction(bool bPressed) {}
	virtual void HandleSecondaryAction(bool bPressed) {}
	// Camera-relative input while a free / orbit camera is active (defaults to nothing).
	virtual void HandleCameraInput(const FVector2D& LookDegrees) {}

	// --- presentation ------------------------------------------------------------------------------
	virtual EOdysseyControlContext GetControlContext() const = 0;
	virtual const TArray<FOdysseyCameraProfile>& GetCameraProfiles() const = 0;
	virtual FOdysseyControlCapabilities GetControlCapabilities() const = 0;
	virtual void GetHUDData(FOdysseyHUDData& Out) const = 0;
	virtual EOdysseyControlAuthority GetControlAuthority() const { return EOdysseyControlAuthority::Manual; }
	// Linear velocity of the controlled body (cm/s) for the debug overlay and the camera.
	virtual FVector GetControlVelocity() const { return FVector::ZeroVector; }
	// The pilot's eye frame (forward / up) when it differs from the actor rotation (the rocket stands
	// nose-up, so its pilot looks along the body's dorsal axis). False = use the actor rotation.
	virtual bool GetPilotFrame(FQuat& OutFrame) const { return false; }
	// The camera manager switched profile (first person hides the body, cockpit shows the panel...).
	virtual void OnCameraProfileChanged(const FOdysseyCameraProfile& Profile) {}
};
