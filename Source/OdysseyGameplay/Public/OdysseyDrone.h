// AID-03 inspection drone: remote-controlled quadcopter on the same control stack. Velocity-command
// flight (forward / strafe / climb / yaw) produced by rotor thrust against gravity and drag, hover
// hold when hands-off (stabilise), a remote-range limit and return-to-origin (autopilot: climb, fly
// home, descend, land, motors off). It has no seat: the player flies it from where they stand
// (UOdysseyPossessionManager::PossessRemote) and returns to the character on exit.
#pragma once

#include "CoreMinimal.h"
#include "OdysseyVehicleBase.h"

#include "OdysseyDrone.generated.h"

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyDrone : public AOdysseyVehicleBase
{
	GENERATED_BODY()

public:
	AOdysseyDrone();

	UFUNCTION(BlueprintCallable, Category = "Odyssey|Drone") bool ReturnToOrigin();
	UFUNCTION(BlueprintPure, Category = "Odyssey|Drone") bool IsReturning() const { return bReturning; }
	// The operator (remote pilot) whose distance limits the range.
	void SetOperator(AActor* InOperator) { Operator = InOperator; }

	virtual EOdysseyControlContext GetControlContext() const override { return EOdysseyControlContext::Drone; }
	virtual FOdysseyControlCapabilities GetControlCapabilities() const override;
	virtual bool HandleAction(EOdysseyControlAction Action) override;
	virtual bool CanRelease(FText& OutReason) const override { return true; }
	virtual void OnReleasedByPlayer(AController* By) override;

protected:
	virtual void ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out) override;
	virtual void ComputeAutopilot(float H, FOdysseyVehicleControls& Out) override;
	virtual void ApplyAssist(float H, FOdysseyVehicleControls& InOut) override {}
	virtual void BuildPlaceholder() override;
	virtual void UpdateVisuals(float Dt) override;
	virtual void AddHUDLines(FOdysseyHUDData& Out) const override;

private:
	FVector DesiredVelocityMs(const FOdysseyVehicleControls& C) const;
	bool bReturning = false;
	FVector LastAccelMs2 = FVector::ZeroVector;
	float RotorAngle = 0.f;
	TWeakObjectPtr<AActor> Operator;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rotors;
};
