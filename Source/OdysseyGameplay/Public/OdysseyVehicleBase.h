// Base of every controllable ODYSSEY vehicle (rover, aircraft, rocket, drone, future vehicles).
//
// Motion is a real simulation, never a scripted transform: each fixed sub-step the vehicle builds its
// control set (player / assisted / autopilot), the subclass model turns it into forces and commanded
// body rates, and the base integrates velocity, gravity, drag, angular velocity and orientation, then
// moves the collision hull with a sweep (slides along walls, lands on the ground, records impacts).
// Only the owner recorded in UOdysseyMotionAuthorityComponent moves the vehicle; under Cinematic
// authority the simulation and player input are suspended and an external sequence writes the
// transform.
//
// Frames: +X nose, +Y right, +Z up (dorsal). Rates are pilot convention: pitch up, roll right, yaw right.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "OdysseyControllable.h"
#include "OdysseyGameplayTypes.h"
#include "OdysseyInteractable.h"
#include "OdysseyVehicleDefinition.h"

#include "OdysseyVehicleBase.generated.h"

class UBoxComponent;
class UMaterialInterface;
class UOdysseyMotionAuthorityComponent;
class UOdysseyVehicleDefinition;
class UStaticMesh;
class UStaticMeshComponent;

// The vehicle's control set after authority / assists — what the model actually flies.
struct ODYSSEYGAMEPLAY_API FOdysseyVehicleControls
{
	float Forward = 0.f;     // -1..1
	float Steer = 0.f;       // -1..1
	float Brake = 0.f;       // 0..1
	float ThrottleRate = 0.f;// -1..1 lever motion
	bool bThrottleAbsolute = false;
	float ThrottleAbsolute = 0.f;
	float Pitch = 0.f;       // -1..1
	float Roll = 0.f;
	float Yaw = 0.f;
	float Strafe = 0.f;
	float Lift = 0.f;
	void Clear() { *this = FOdysseyVehicleControls(); }
};

// Output of a model step.
struct ODYSSEYGAMEPLAY_API FOdysseyVehicleForces
{
	FVector ForceN = FVector::ZeroVector;            // world, excluding gravity
	FVector DesiredRatesDeg = FVector::ZeroVector;   // body (roll, pitch, yaw), deg/s
	float AngularResponse = 4.f;                     // 1/s
	bool bOverrideRates = false;                     // the model set AngularVelocity itself
};

UCLASS(Abstract)
class ODYSSEYGAMEPLAY_API AOdysseyVehicleBase : public APawn, public IOdysseyControllable, public IOdysseyInteractable
{
	GENERATED_BODY()
	friend class AOdysseySurfaceOperations;

public:
	AOdysseyVehicleBase();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Vehicle") TObjectPtr<UBoxComponent> Hull;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Vehicle") TObjectPtr<USceneComponent> Visual;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Vehicle") TObjectPtr<UOdysseyMotionAuthorityComponent> Authority;
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Odyssey|Vehicle") TObjectPtr<UOdysseyVehicleDefinition> Definition;

	// Where the pilot sits / boards / steps out (local space).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odyssey|Vehicle") FVector SeatOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odyssey|Vehicle") FVector BoardingOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odyssey|Vehicle") TArray<FVector> ExitOffsets;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odyssey|Vehicle") bool bHasSeat = true;   // false: remote-controlled (drone)

	// --- state (read by HUD, tests, presentation) ---------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") EOdysseyPowerState GetPower() const { return Power; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") EOdysseyContactState GetContact() const { return Contact; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") float GetThrottle() const { return Throttle; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") float GetFuelFraction() const { return Fuel; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") FVector GetVelocityCms() const { return Velocity; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") double GetSpeedMs() const { return Velocity.Size() / 100.0; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") double GetAltitudeAGLM() const { return AltitudeAGLm; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") double GetAltitudeM() const { return (GetActorLocation().Z - ReferenceGroundZ) / 100.0; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") bool IsGearDown() const { return bGearDown; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") bool IsEngineRunning() const { return Power == EOdysseyPowerState::Active || Power == EOdysseyPowerState::Idle; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") bool IsOccupied() const { return Occupant.IsValid() || IsPlayerControlled(); }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") bool IsStabilizing() const { return bStabilize; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") bool IsParkingBrakeOn() const { return bParkingBrake; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Vehicle") FVector GetAngularVelocityDeg() const { return AngularVelocity; }
	int32 GetDamageEvents() const { return DamageEvents; }
	float GetLastImpactSpeedMs() const { return LastImpactMs; }
	double GetDistanceTravelledM() const { return OdometerM; }
	FVector GetHomeLocation() const { return HomeLocation; }

	// --- commands (gameplay, console, autopilot, tests) ---------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") bool StartEngine(FText& OutReason);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") void StopEngine();
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") void SetGear(bool bDown);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") bool SetControlMode(EOdysseyControlAuthority Mode);
	// Developer / test: put the vehicle in flight at a location, attitude and velocity (contact becomes
	// airborne; FuelFraction < 0 keeps the current fuel).
	void PlaceInFlight(const FVector& Location, const FRotator& Rotation, const FVector& VelocityCms, float FuelFraction = -1.f);
	// Stabilisation / assists on or off (player settings); re-applies Manual vs Assisted if flying by hand.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") void SetStabilize(bool bOn);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") void SetThrottleLever(float Value) { Throttle = FMath::Clamp(Value, 0.f, 1.f); }
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") void ApplyDamage(float Severity, const FString& Why);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") void DisableVehicle(const FString& Why);
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Vehicle") void RepairForTests();
	virtual bool CanStartEngine(FText& OutReason) const;

	// Seat occupant (the character while it is inside).
	void SetOccupant(APawn* InPilot) { Occupant = InPilot; }
	APawn* GetOccupant() const { return Occupant.Get(); }
	FTransform GetSeatTransform() const;
	// Character origin is 90 cm above the sole plane, seat anchor is the cushion surface.
	FTransform GetSeatedCharacterTransform() const;

	// Run N fixed sub-steps immediately (tests use this to simulate without wall-clock time).
	void SimulateFor(float Seconds, float Step = 1.f / 60.f);

	// IOdysseyControllable
	virtual bool CanPossess(const AController* By, FText& OutReason) const override;
	virtual void OnPossessedByPlayer(AController* By) override;
	virtual void OnReleasedByPlayer(AController* By) override;
	virtual bool CanRelease(FText& OutReason) const override;
	virtual void GetExitCandidates(TArray<FTransform>& Out) const override;
	virtual bool IsControllable() const override { return !IsActorBeingDestroyed() && Power != EOdysseyPowerState::Disabled; }
	virtual void HandleControlFrame(const FOdysseyControlFrame& Frame, float DeltaSeconds) override;
	virtual bool HandleAction(EOdysseyControlAction Action) override;
	virtual EOdysseyControlContext GetControlContext() const override { return EOdysseyControlContext::None; }  // each vehicle class names its own
	virtual const TArray<FOdysseyCameraProfile>& GetCameraProfiles() const override;
	virtual FOdysseyControlCapabilities GetControlCapabilities() const override;
	virtual void GetHUDData(FOdysseyHUDData& Out) const override;
	virtual EOdysseyControlAuthority GetControlAuthority() const override;
	virtual FVector GetControlVelocity() const override { return Velocity; }

	// IOdysseyInteractable (boarding)
	virtual bool CanInteract(const AActor* Instigator, FText& OutReason) const override;
	virtual FText GetInteractionName() const override;
	virtual EOdysseyInteractionType GetInteractionType() const override { return EOdysseyInteractionType::VehicleSeat; }
	virtual bool BeginInteract(AActor* Instigator) override;
	virtual EOdysseyInteractionState GetInteractionState() const override;
	virtual float GetInteractionRange() const override { return BoardingRange; }
	virtual FVector GetInteractionLocation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odyssey|Vehicle") float BoardingRange = 380.f;

	// Presentation hooks (Blueprint children: sounds, VFX, entry animations).
	UFUNCTION(BlueprintImplementableEvent, Category = "Odyssey|Vehicle") void OnEngineStateChanged(EOdysseyPowerState NewState);
	UFUNCTION(BlueprintImplementableEvent, Category = "Odyssey|Vehicle") void OnPilotEntered(APawn* InPilot);
	UFUNCTION(BlueprintImplementableEvent, Category = "Odyssey|Vehicle") void OnPilotExited(APawn* InPilot);
	UFUNCTION(BlueprintImplementableEvent, Category = "Odyssey|Vehicle") void OnImpact(float SpeedMs);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	// --- subclass model -----------------------------------------------------------------------------
	virtual void ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out) {}
	virtual void ApplyAssist(float H, FOdysseyVehicleControls& InOut) {}
	virtual void ComputeAutopilot(float H, FOdysseyVehicleControls& Out) {}
	// After integration (ground alignment, gear constraints, visual animation state).
	virtual void PostIntegrate(float H) {}
	// First ground contact after flight / a jump (ImpactMs = speed into the ground).
	virtual void OnTouchdown(float ImpactMs) {}
	// Desired body rates (roll, pitch, yaw deg/s) that rotate the vehicle toward Target.
	FVector RatesToward(const FQuat& Target, float Gain, const FVector& MaxRatesRPY) const;
	virtual FVector GetGravityCms2() const { return FVector(0, 0, -981.0); }
	// Body direction of "down" (toward the wheels / legs): -Z for most, -X for the rocket.
	virtual FVector LocalDown() const { return FVector(0, 0, -1); }
	virtual void UpdateVisuals(float Dt) {}
	virtual void BuildPlaceholder() {}
	virtual void AddHUDLines(FOdysseyHUDData& Out) const {}
	virtual float FuelBurnPerSecond() const;  // fraction of capacity per second at the current power

	// Helpers for placeholder bodies (engine basic shapes, tinted).
	UStaticMeshComponent* AddPart(FName Name, int32 Shape, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Color, USceneComponent* Parent = nullptr);
	void SetPartColor(UStaticMeshComponent* Part, const FLinearColor& Color, float Emissive = 0.f);
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> ShapeMaterial;

	// Fixed-step simulation.
	void SimulateStep(float H);
	void UpdatePower(float H);
	void ResolveGround(float H);
	void MoveWithSweep(const FVector& Delta);
	virtual bool SampleGround(FHitResult& Out, double& OutGapCm) const;
	void AlignToGround(float H, const FVector& Normal, float Rate);
	void SetPower(EOdysseyPowerState NewPower);
	void SetContact(EOdysseyContactState NewContact);
	void SampleAltitudeAGL();
	void AddWarning(TArray<FString>& W, const TCHAR* Text) const { W.Add(Text); }
	FVector BodyToWorld(const FVector& V) const { return GetActorQuat().RotateVector(V); }
	FVector WorldToBody(const FVector& V) const { return GetActorQuat().UnrotateVector(V); }
	virtual float TotalMassKg() const;
	// True while the propulsion is producing thrust (drives the Idle / Active power state).
	virtual bool IsProducingThrust() const { return Throttle > 0.02f; }

	EOdysseyPowerState Power = EOdysseyPowerState::Off;
	EOdysseyContactState Contact = EOdysseyContactState::Parked;
	FOdysseyVehicleControls PlayerControls;
	FOdysseyVehicleControls Applied;
	FVector Velocity = FVector::ZeroVector;           // cm/s world
	FVector AngularVelocity = FVector::ZeroVector;    // deg/s body (roll, pitch, yaw)
	float Throttle = 0.f;
	float Fuel = 1.f;
	float PowerTimer = 0.f;
	float StepAccumulator = 0.f;
	bool bGearDown = true;
	bool bLights = false;
	bool bParkingBrake = true;
	bool bReverse = false;
	bool bStabilize = true;
	int32 Flaps = 0;
	bool bGrounded = true;
	// the collision sweep of this step landed on a walkable surface (banked touchdown: a wheel or wing
	// tip touches while the centre-line ground probe still sees a gap)
	bool bSweptOntoGround = false;
	FVector SweptGroundNormal = FVector::UpVector;
	float SweptImpactMs = 0.f;   // normal speed into walkable ground stopped by the sweep this step (reported by ResolveGround)
	FVector GroundNormal = FVector::UpVector;
	double GroundGapCm = 0.0;
	double AltitudeAGLm = 0.0;
	double ReferenceGroundZ = 0.0;
	FVector HomeLocation = FVector::ZeroVector;
	int32 DamageEvents = 0;
	float LastImpactMs = 0.f;
	double OdometerM = 0.0;
	float AirborneSeconds = 0.f;
	float SinceGroundSample = 1.f;
	TWeakObjectPtr<APawn> Occupant;
	TWeakObjectPtr<AController> Pilot;
	FString LastDamageReason;
	FVector LastCinematicLocation = FVector::ZeroVector;
	bool bHasCinematicLocation = false;
};
