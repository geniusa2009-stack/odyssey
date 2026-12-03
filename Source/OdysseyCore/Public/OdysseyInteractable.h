// IOdysseyInteractable: the one contract for spatial, local interactions (doors, consoles, switches,
// lights, airlocks, vehicle seats, launch controls...). The player's UOdysseyInteractorComponent finds
// these by range + view cone + line of sight, exactly like backend-bound UOdysseyInteractableComponents.
// Backend-semantic actions keep using UOdysseyInteractableComponent; this interface is for things whose
// outcome Unreal owns (a door opening, entering a rover). Lives in OdysseyCore so world, interaction and
// gameplay modules can all implement it without depending on each other.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"

#include "OdysseyInteractable.generated.h"

UENUM(BlueprintType)
enum class EOdysseyInteractionType : uint8
{
	Generic,
	Door,
	Console,
	Switch,
	Terminal,
	Light,
	Generator,
	Airlock,
	VehicleSeat,
	VehicleDoor,
	LaunchControl,
	Equipment
};

UENUM(BlueprintType)
enum class EOdysseyInteractionState : uint8
{
	Ready,        // can be used now
	Busy,         // animating / transitioning
	Active,       // on / open / occupied by this player
	Locked,       // needs something first (the reason says what)
	Unavailable   // cannot be used here (destroyed, powered down...)
};

UINTERFACE(MinimalAPI, BlueprintType, meta = (CannotImplementInterfaceInBlueprint))
class UOdysseyInteractable : public UInterface
{
	GENERATED_BODY()
};

class ODYSSEYCORE_API IOdysseyInteractable
{
	GENERATED_BODY()

public:
	// True if Instigator may interact now; otherwise OutReason says why (shown in the prompt).
	virtual bool CanInteract(const AActor* Instigator, FText& OutReason) const = 0;
	virtual FText GetInteractionName() const = 0;
	virtual EOdysseyInteractionType GetInteractionType() const = 0;
	// Start the interaction. Returns false if it was refused (CanInteract false or the target failed).
	virtual bool BeginInteract(AActor* Instigator) = 0;
	virtual void EndInteract(AActor* Instigator) {}
	virtual EOdysseyInteractionState GetInteractionState() const = 0;
	// "Open door", "Enter rover"... or the refusal reason. Default: verb by type + name.
	virtual FText GetInteractionPrompt(const AActor* Instigator) const;
	// How close the player must be (cm) and where the interaction point is.
	virtual float GetInteractionRange() const { return 260.f; }
	virtual FVector GetInteractionLocation() const;
};
