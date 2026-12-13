// Pathfinder surface rover: drive force, braking, rolling resistance, lateral grip, kinematic
// bicycle steering (yaw rate = v / wheelbase * tan(steer)), slope following, gravity on slopes,
// reverse, parking brake, headlights, battery. Autopilot = route following (gameplay hook).
#pragma once

#include "CoreMinimal.h"
#include "OdysseyVehicleBase.h"

#include "OdysseyRover.generated.h"

class USpotLightComponent;

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyRover : public AOdysseyVehicleBase
{
	GENERATED_BODY()

public:
	AOdysseyRover();

	// Autopilot route (world points). The rover drives through them at RouteSpeedMs and stops.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Rover") void SetAutopilotRoute(const TArray<FVector>& Points) { Route = Points; RouteIndex = 0; }
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Rover") float RouteSpeedMs = 6.f;
	UFUNCTION(BlueprintPure, Category = "Odyssey|Rover") float GetForwardSpeedMs() const;
	bool IsReversing() const { return bReverse; }
	bool AreLightsOn() const { return bLights; }

	virtual EOdysseyControlContext GetControlContext() const override { return EOdysseyControlContext::Rover; }
	virtual FOdysseyControlCapabilities GetControlCapabilities() const override;

protected:
	virtual void ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out) override;
	virtual void ApplyAssist(float H, FOdysseyVehicleControls& InOut) override;
	virtual void ComputeAutopilot(float H, FOdysseyVehicleControls& Out) override;
	virtual void PostIntegrate(float H) override;
	virtual void BuildPlaceholder() override;
	virtual void UpdateVisuals(float Dt) override;
	virtual void AddHUDLines(FOdysseyHUDData& Out) const override;

	float SteeringAngleDeg() const { return SteerAngle; }

private:
	TArray<FVector> Route;
	int32 RouteIndex = 0;
	float SteerAngle = 0.f;
	float WheelSpin = 0.f;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Wheels;   // FL, FR, RL, RR
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BrakeLight;
	UPROPERTY(Transient) TArray<TObjectPtr<USpotLightComponent>> Headlights;
};
