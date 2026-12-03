// Explicit ownership of a vehicle's motion. Exactly one writer at a time:
//   None / Manual / Assisted / Autopilot -> the vehicle's own simulation integrates the motion
//   Cinematic                            -> an external sequence (the transit director) writes the
//                                           transform; the simulation and manual input are suspended
// Cinematic sequences request authority with RequestCinematic(); gameplay takes it back with
// RequestGameplay(). Changes are logged and broadcast so presentation can react.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "OdysseyGameplayTypes.h"

#include "OdysseyMotionAuthority.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOdysseyAuthorityChanged, EOdysseyControlAuthority, Previous, EOdysseyControlAuthority, Current);

UCLASS(ClassGroup = (Odyssey), meta = (BlueprintSpawnableComponent))
class ODYSSEYGAMEPLAY_API UOdysseyMotionAuthorityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOdysseyMotionAuthorityComponent();

	UFUNCTION(BlueprintPure, Category = "Odyssey|Authority") EOdysseyControlAuthority Get() const { return Authority; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Authority") bool IsCinematic() const { return Authority == EOdysseyControlAuthority::Cinematic; }
	// True when the vehicle's own simulation may move it.
	UFUNCTION(BlueprintPure, Category = "Odyssey|Authority") bool SimulationOwnsMotion() const { return Authority != EOdysseyControlAuthority::Cinematic; }
	// True when player input may reach the vehicle model.
	UFUNCTION(BlueprintPure, Category = "Odyssey|Authority") bool AcceptsPlayerInput() const
	{
		return Authority == EOdysseyControlAuthority::Manual || Authority == EOdysseyControlAuthority::Assisted;
	}

	// A cinematic sequence takes the vehicle (suspends input + simulation). Owner = who asked.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Authority") void RequestCinematic(UObject* Owner);
	// Gameplay takes the vehicle back (Manual / Assisted / Autopilot / None). Refused while a
	// cinematic owner has locked it (bCinematicLocked), e.g. during an unskippable sequence.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Authority") bool RequestGameplay(EOdysseyControlAuthority NewAuthority);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Authority") void SetCinematicLocked(bool bLocked) { bCinematicLocked = bLocked; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Authority") bool IsCinematicLocked() const { return bCinematicLocked; }
	UObject* GetCinematicOwner() const { return CinematicOwner.Get(); }

	UPROPERTY(BlueprintAssignable, Category = "Odyssey|Authority") FOdysseyAuthorityChanged OnAuthorityChanged;

	// Number of transitions (tests use it to prove a single writer at a time).
	int32 GetTransitionCount() const { return Transitions; }

private:
	void Set(EOdysseyControlAuthority New);

	EOdysseyControlAuthority Authority = EOdysseyControlAuthority::None;
	TWeakObjectPtr<UObject> CinematicOwner;
	bool bCinematicLocked = false;
	int32 Transitions = 0;
};
