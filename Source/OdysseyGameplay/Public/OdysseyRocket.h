// ODYSSEY Lander LV-2: a vertical-launch, vertical-landing rocket flown through real dynamics —
// main engine thrust along the body axis with propellant mass flow (Isp), mass that falls as fuel
// burns, RCS attitude control and RCS translation, gravity that fades out above the gameplay "edge of
// space", atmospheric drag with an exponential density profile, landing legs and touchdown limits.
//
// Control modes:
//   MANUAL    RCS commands angular acceleration (rates persist, as in real spaceflight)
//   ASSISTED  rate command + attitude hold when hands-off (stabilisation / orientation correction)
//   AUTOPILOT programs: ASCENT (systems, ignition, vertical climb to space, engine cut, hold),
//             HOLD (attitude hold in space) and LANDING (deorbit burn, flip, guided descent toward
//             the landing target with a suicide-burn profile, terminal 1.5 m/s, legs, touchdown).
// Systems must be online (self-test) before ignition. Local +X is the nose; the rocket stands +X up.
#pragma once

#include "CoreMinimal.h"
#include "OdysseyVehicleBase.h"

#include "OdysseyRocket.generated.h"

UENUM(BlueprintType)
enum class EOdysseyRocketProgram : uint8
{
	None,
	Ascent,
	Hold,
	Landing
};

UENUM(BlueprintType)
enum class EOdysseyLandingPhase : uint8
{
	Deorbit,
	Flip,
	Descent,
	Terminal,
	Down
};

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyRocket : public AOdysseyVehicleBase
{
	GENERATED_BODY()

public:
	AOdysseyRocket();

	UFUNCTION(BlueprintPure, Category = "Odyssey|Rocket") bool AreSystemsOnline() const { return Power == EOdysseyPowerState::Idle || Power == EOdysseyPowerState::Active || Power == EOdysseyPowerState::Damaged; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Rocket") bool IsIgnited() const { return bIgnited; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Rocket") bool IsInSpace() const { return GetAltitudeM() >= Definition->SpaceAltitudeM; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Rocket") EOdysseyRocketProgram GetProgram() const { return Program; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Rocket") EOdysseyLandingPhase GetLandingPhase() const { return LandingPhase; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Rocket") float GetTiltFromVerticalDeg() const;
	UFUNCTION(BlueprintPure, Category = "Odyssey|Rocket") bool IsRCSEnabled() const { return bRCS; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Rocket") double GetMaxAltitudeM() const { return MaxAltitudeM; }
	bool LandedSafely() const { return bLandedSafely; }
	// Gameplay space model: gravity fades out toward SpaceAltitudeM, is zero in the orbit band
	// [SpaceAltitudeM, GetSpaceCeilingM()] and ramps back to full above it, so a craft that coasts
	// through the band falls back instead of climbing forever.
	double GetSpaceCeilingM() const { return Definition->SpaceAltitudeM * 1.5; }
	double GravityAtM(double AltM) const;
	float AirDensityAt(double AltM) const;
	virtual float TotalMassKg() const override;
	// Coast prediction on that gravity profile with drag (engine off): vertical speed on reaching
	// TargetAltM, or a negative value if the coast never gets there; and the coast apex.
	double PredictCoastVzAtM(double TargetAltM) const;
	double PredictCoastApexM() const;
	// ASSISTED / AUTOPILOT in space with the engine off and no translation input: RCS nulls vertical drift.
	bool IsStationKeeping() const { return bStationKeeping; }

	UFUNCTION(BlueprintCallable, Category = "Odyssey|Rocket") bool PowerUpSystems(FText& OutReason);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Rocket") void PowerDownSystems();
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Rocket") virtual bool Ignite(FText& OutReason);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Rocket") void ShutdownMainEngine();
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Rocket") bool StartProgram(EOdysseyRocketProgram NewProgram);
	// Where LANDING guides to (defaults to the launch pad).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Rocket") FVector LandingTarget = FVector::ZeroVector;

	virtual EOdysseyControlContext GetControlContext() const override { return EOdysseyControlContext::Rocket; }
	virtual FOdysseyControlCapabilities GetControlCapabilities() const override;
	virtual bool HandleAction(EOdysseyControlAction Action) override;
	virtual bool CanRelease(FText& OutReason) const override;
	virtual bool CanStartEngine(FText& OutReason) const override;
	virtual bool GetPilotFrame(FQuat& OutFrame) const override;

protected:
	virtual void BeginPlay() override;
	virtual void ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out) override;
	virtual void ApplyAssist(float H, FOdysseyVehicleControls& InOut) override;
	virtual void ComputeAutopilot(float H, FOdysseyVehicleControls& Out) override;
	virtual void PostIntegrate(float H) override;
	virtual void OnTouchdown(float ImpactMs) override;
	virtual FVector GetGravityCms2() const override;
	virtual FVector LocalDown() const override { return FVector(-1, 0, 0); }
	virtual float FuelBurnPerSecond() const override;
	virtual bool IsProducingThrust() const override { return bIgnited && Throttle > 0.02f; }
	virtual void BuildPlaceholder() override;
	virtual void UpdateVisuals(float Dt) override;
	virtual void AddHUDLines(FOdysseyHUDData& Out) const override;

private:
	UFUNCTION() void HandleAuthority(EOdysseyControlAuthority Previous, EOdysseyControlAuthority Current);
	FVector MaxRatesRPY() const;
	float MainThrustN() const;
	// Control inputs (normalised) that fly the attitude toward Target.
	void SteerToward(const FQuat& Target, FOdysseyVehicleControls& Out, float Gain = 1.2f) const;
	FQuat UprightTilted(const FVector& TiltDir, float TiltDeg) const;
	void TickLanding(float H, FOdysseyVehicleControls& Out);

	bool bIgnited = false;
	bool bRCS = true;
	bool bLandedSafely = false;
	bool bHoldValid = false;
	FQuat HoldAttitude = FQuat::Identity;
	float HandsOffSeconds = 0.f;
	EOdysseyRocketProgram Program = EOdysseyRocketProgram::None;
	EOdysseyLandingPhase LandingPhase = EOdysseyLandingPhase::Down;
	double MaxAltitudeM = 0.0;
	float RcsActivity = 0.f;
	bool bStationKeeping = false;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Plume;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Legs;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> RcsPuffs;
};
