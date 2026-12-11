// Data-driven vehicle tuning. Every controllable vehicle reads its mass, forces, rates, limits,
// camera profiles and assist defaults from a UOdysseyVehicleDefinition. Vehicles ship with a built-in
// instanced definition (CreateDefaults) so they work without editor assets; designers can replace it
// with a data asset (Content Browser > Miscellaneous > Data Asset > OdysseyVehicleDefinition) and
// assign it on the placed vehicle. Physical units: kg, N, m, m/s, degrees.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "OdysseyGameplayTypes.h"

#include "OdysseyVehicleDefinition.generated.h"

class UStaticMesh;

USTRUCT(BlueprintType)
struct ODYSSEYGAMEPLAY_API FOdysseyAssistSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bStabilize = true;        // wing leveller / attitude hold / hover hold when hands-off
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAutoLevel = true;        // roll back to level
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bSteeringAssist = true;   // speed-sensitive steering, anti-slide
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Strength = 0.6f;         // 0..1
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxBankDeg = 45.f;       // assisted envelope
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxPitchDeg = 30.f;
};

UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class ODYSSEYGAMEPLAY_API UOdysseyVehicleDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle") EOdysseyControlContext VehicleType = EOdysseyControlContext::Rover;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle") FText DisplayName;

	// --- mass and propulsion ----------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float MassKg = 1000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float MaxThrustN = 5000.f;      // drive force / prop thrust / main engine / lift
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float AccelerationMs2 = 3.f;    // rover / drone response target
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float BrakeDecelMs2 = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float MaxSpeedMs = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float DragCoefficient = 0.4f;  // F = -k * v * |v| (N per (m/s)^2)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") FVector RotationRateDeg = FVector(60.f, 60.f, 90.f);  // pitch, yaw, roll max rate
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float AngularResponse = 4.f;   // 1/s, how fast rates follow commands
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float EngineStartSeconds = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float ThrottleRate = 0.6f;     // lever travel per second at full input
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float CrashSpeedMs = 9.f;      // impact speed that damages the vehicle
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float MaxExitSpeedMs = 2.f;    // the pilot may leave only below this
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float FuelCapacity = 1.f;      // kg (rocket) or kWh (electric)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics") float FuelPerSecondAtFull = 0.002f;  // capacity fraction per second at full power (non-rocket)

	// --- ground vehicle ----------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground") float WheelBaseM = 2.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground") float MaxSteerDeg = 32.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground") float LateralGrip = 8.f;        // 1/s, how fast sideways slip is removed
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground") float RollingResistance = 0.35f; // m/s^2
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground") float RideHeightCm = 45.f;      // body origin above the ground

	// --- aircraft ----------------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float WingAreaM2 = 16.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float LiftSlope = 5.2f;       // dCL/dalpha per radian
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float ZeroLiftCL = 0.25f;     // cambered wing at 0 AoA
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float StallAoADeg = 15.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float ParasiteDragCD = 0.032f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float InducedDragK = 0.05f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") int32 FlapSteps = 2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float FlapCLPerStep = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float FlapCDPerStep = 0.02f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float GearDragCD = 0.015f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float ControlRefSpeedMs = 40.f; // full control authority above this airspeed
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float RotateSpeedMs = 28.f;     // take-off rotation speed (HUD cue)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft") float StabilityPerSecond = 1.2f; // weathervane toward the flight path

	// --- rocket ------------------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float IspSeconds = 310.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float RCSThrustN = 20000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float SafeLandingSpeedMs = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float LandingPositionGain = .15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float TerminalSinkSpeedMs = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float SafeLandingTiltDeg = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float SpaceAltitudeM = 12000.f;   // gameplay "edge of space": gravity and drag fade out above
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float AtmosphereScaleHeightM = 6000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rocket") float LengthCm = 2600.f;

	// --- drone -------------------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone") float MaxClimbMs = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone") float MaxTiltDeg = 25.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone") float RemoteRangeM = 400.f;

	// --- presentation / profiles ------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profiles") TArray<FOdysseyCameraProfile> CameraProfiles;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profiles") FName InputProfile;     // input context name (Rover / Aircraft / Rocket / Drone)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profiles") FName HUDProfile;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profiles") FName MobileProfile;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profiles") FOdysseyAssistSettings AssistSettings;
	// Optional final mesh; the engine-shape placeholder body is used while this is unset.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profiles") TSoftObjectPtr<UStaticMesh> BodyMesh;

	// Fill this definition with ODYSSEY's tuned defaults for a vehicle type.
	void ApplyDefaults(EOdysseyControlContext Type);
	static TArray<FOdysseyCameraProfile> DefaultCameraProfiles(EOdysseyControlContext Type);
};
