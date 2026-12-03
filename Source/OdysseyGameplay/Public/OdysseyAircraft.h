// Skylark utility aircraft: propeller thrust that fades with airspeed, lift from angle of attack
// (cambered wing, flaps, stall above the critical AoA with a nose drop), parasite + induced + flap +
// gear drag, sideslip damping, control authority that scales with dynamic pressure, weathervane
// stability, ground roll with nosewheel steering and brakes, rotation limit (tail strike), gear and
// flaps. Assisted = wing leveller + bank/pitch envelope; Autopilot = altitude / heading / speed hold.
#pragma once

#include "CoreMinimal.h"
#include "OdysseyVehicleBase.h"

#include "OdysseyAircraft.generated.h"

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyAircraft : public AOdysseyVehicleBase
{
	GENERATED_BODY()

public:
	AOdysseyAircraft();

	UFUNCTION(BlueprintPure, Category = "Odyssey|Aircraft") float GetAirspeedMs() const { return Velocity.Size() / 100.f; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Aircraft") float GetAngleOfAttackDeg() const { return AoADeg; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Aircraft") bool IsStalled() const { return bStalled; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Aircraft") int32 GetFlaps() const { return Flaps; }
	// Autopilot targets (captured when the autopilot engages).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Aircraft") float AutopilotSpeedMs = 50.f;

	virtual EOdysseyControlContext GetControlContext() const override { return EOdysseyControlContext::Aircraft; }
	virtual FOdysseyControlCapabilities GetControlCapabilities() const override;
	virtual bool CanRelease(FText& OutReason) const override;

protected:
	virtual void BeginPlay() override;
	virtual void ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out) override;
	virtual void ApplyAssist(float H, FOdysseyVehicleControls& InOut) override;
	virtual void ComputeAutopilot(float H, FOdysseyVehicleControls& Out) override;
	virtual void PostIntegrate(float H) override;
	virtual void OnTouchdown(float ImpactMs) override;
	virtual void BuildPlaceholder() override;
	virtual void UpdateVisuals(float Dt) override;
	virtual void AddHUDLines(FOdysseyHUDData& Out) const override;

private:
	UFUNCTION() void HandleAuthority(EOdysseyControlAuthority Previous, EOdysseyControlAuthority Current);
	FVector MaxRatesRPY() const;

	float AoADeg = 0.f;
	float SideslipDeg = 0.f;
	bool bStalled = false;
	float PropAngle = 0.f;
	float SteerAngle = 0.f;
	double HoldAltitudeZ = 0.0;
	float HoldHeading = 0.f;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Prop;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> GearParts;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> AileronL;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> AileronR;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Elevator;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Rudder;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FlapParts;
};
