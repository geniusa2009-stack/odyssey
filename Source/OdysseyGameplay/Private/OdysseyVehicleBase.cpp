#include "OdysseyVehicleBase.h"
#include "OdysseySurfaceOperations.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OdysseyMotionAuthority.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyVehicleDefinition.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "OdysseyVehicle"

namespace
{
	constexpr float SimStep = 1.f / 120.f;
	constexpr int32 MaxStepsPerFrame = 24;
	const FName ColorParam(TEXT("Color"));
}

AOdysseyVehicleBase::AOdysseyVehicleBase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;
	bUseControllerRotationPitch = bUseControllerRotationYaw = bUseControllerRotationRoll = false;

	Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
	RootComponent = Hull;
	Hull->SetBoxExtent(FVector(200, 100, 60));
	Hull->SetCollisionProfileName(TEXT("Pawn"));
	Hull->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // interaction line of sight lands on the vehicle
	Hull->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);      // the camera manager handles its own target
	Hull->SetSimulatePhysics(false);
	Hull->SetCanEverAffectNavigation(false);
	Hull->SetMobility(EComponentMobility::Movable);

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Hull);

	Authority = CreateDefaultSubobject<UOdysseyMotionAuthorityComponent>(TEXT("Authority"));
	Definition = CreateDefaultSubobject<UOdysseyVehicleDefinition>(TEXT("Definition"));

	// Engine basic shapes for the placeholder bodies; hard references so they are always cooked.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	SphereMesh = Sphere.Object;
	ConeMesh = Cone.Object;
	ShapeMaterial = Material.Object;
}

void AOdysseyVehicleBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
}

void AOdysseyVehicleBase::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OdysseyVehicleRef), false, this);
	ReferenceGroundZ = GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0, 0, 100), GetActorLocation() - FVector(0, 0, 100000), ECC_Visibility, Params)
		? Hit.ImpactPoint.Z : GetActorLocation().Z - (Definition ? Definition->RideHeightCm : 0.f);
	Fuel = 1.f;
	bStabilize = Definition ? Definition->AssistSettings.bStabilize : true;
	if (Definition && !Definition->BodyMesh.IsNull())
	{
		if (UStaticMesh* Mesh = Definition->BodyMesh.LoadSynchronous())
		{
			UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(this, TEXT("BodyMesh"));
			Body->SetupAttachment(Visual);
			Body->SetStaticMesh(Mesh);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->RegisterComponent();
			AddInstanceComponent(Body);
		}
	}
	else
	{
		BuildPlaceholder();
	}
	ResolveGround(SimStep);
	SetContact(bGrounded ? EOdysseyContactState::Parked : EOdysseyContactState::Airborne);
	UE_LOG(LogOdysseyGameplay, Log, TEXT("vehicle %s ready (%s, %.0f kg)"), *GetName(), *OdysseyGameplay::ContextName(GetControlContext()), TotalMassKg());
}

float AOdysseyVehicleBase::TotalMassKg() const
{
	return Definition ? FMath::Max(1.f, Definition->MassKg) : 1000.f;
}

UStaticMeshComponent* AOdysseyVehicleBase::AddPart(FName Name, int32 Shape, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Color, USceneComponent* Parent)
{
	UStaticMesh* Mesh = Shape == 0 ? CubeMesh.Get() : Shape == 1 ? CylinderMesh.Get() : Shape == 2 ? SphereMesh.Get() : ConeMesh.Get();
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, Name);
	C->SetupAttachment(Parent ? Parent : Visual.Get());
	C->SetStaticMesh(Mesh);
	C->SetRelativeLocationAndRotation(Loc, Rot);
	C->SetRelativeScale3D(Scale);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCanEverAffectNavigation(false);
	C->RegisterComponent();
	AddInstanceComponent(C);
	SetPartColor(C, Color);
	return C;
}

void AOdysseyVehicleBase::SetPartColor(UStaticMeshComponent* Part, const FLinearColor& Color, float Emissive)
{
	if (!Part || !ShapeMaterial)
	{
		return;
	}
	UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
	if (!Mid)
	{
		Mid = Part->CreateDynamicMaterialInstance(0, ShapeMaterial);
	}
	if (Mid)
	{
		Mid->SetVectorParameterValue(ColorParam, Color * (1.f + Emissive));
	}
}

// ------------------------------------------------------------------------------------------------
// simulation

void AOdysseyVehicleBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Authority->SimulationOwnsMotion())
	{
		// Cinematic authority: an external sequence moves us. Track the velocity it produces so the
		// hand-back to manual control is continuous.
		const FVector Loc = GetActorLocation();
		if (DeltaSeconds > KINDA_SMALL_NUMBER && bHasCinematicLocation)
		{
			Velocity = (Loc - LastCinematicLocation) / DeltaSeconds;
		}
		LastCinematicLocation = Loc;
		bHasCinematicLocation = true;
		UpdateVisuals(DeltaSeconds);
		return;
	}
	bHasCinematicLocation = false;
	StepAccumulator += FMath::Min(DeltaSeconds, 0.25f);
	int32 Steps = 0;
	while (StepAccumulator >= SimStep && Steps < MaxStepsPerFrame)
	{
		SimulateStep(SimStep);
		StepAccumulator -= SimStep;
		++Steps;
	}
	if (Steps == MaxStepsPerFrame)
	{
		StepAccumulator = 0.f;  // bounded: never spiral on a slow frame
	}
	UpdateVisuals(DeltaSeconds);
	if (GetActorLocation().Z < ReferenceGroundZ - 50000.0)
	{
		// lost: fell off the world. Disabled + destroyed; the possession manager returns the player.
		UE_LOG(LogOdysseyGameplay, Warning, TEXT("%s fell out of the world — removed"), *GetName());
		DisableVehicle(TEXT("lost"));
		Destroy();
	}
}

void AOdysseyVehicleBase::SimulateFor(float Seconds, float Step)
{
	const int32 N = FMath::CeilToInt(Seconds / Step);
	for (int32 i = 0; i < N && !IsActorBeingDestroyed(); ++i)
	{
		if (Authority->SimulationOwnsMotion())
		{
			SimulateStep(Step);
		}
	}
	UpdateVisuals(Seconds);
}

void AOdysseyVehicleBase::SimulateStep(float H)
{
	const UOdysseyVehicleDefinition* D = Definition;
	if (!D)
	{
		return;
	}
	switch (Authority->Get())
	{
	case EOdysseyControlAuthority::Manual:
		Applied = PlayerControls;
		break;
	case EOdysseyControlAuthority::Assisted:
		Applied = PlayerControls;
		ApplyAssist(H, Applied);
		break;
	case EOdysseyControlAuthority::Autopilot:
		Applied.Clear();
		ComputeAutopilot(H, Applied);
		break;
	default:
		Applied.Clear();
		Applied.Brake = 1.f;
		break;
	}
	if (auto* Ops = AOdysseySurfaceOperations::Get(this))
	{
		Ops->Auto(this, Applied);
		Ops->Filter(this, Applied);
	}
	if (Power == EOdysseyPowerState::Disabled)
	{
		Applied.Clear();
		Applied.Brake = 1.f;
	}

	if (Applied.bThrottleAbsolute)
	{
		Throttle = FMath::FInterpConstantTo(Throttle, FMath::Clamp(Applied.ThrottleAbsolute, 0.f, 1.f), H, D->ThrottleRate * 2.f);
	}
	else
	{
		Throttle = FMath::Clamp(Throttle + Applied.ThrottleRate * D->ThrottleRate * H, 0.f, 1.f);
	}
	UpdatePower(H);

	FOdysseyVehicleForces F;
	F.AngularResponse = D->AngularResponse;
	ComputeForces(H, Applied, F);

	const FVector Accel = F.ForceN / TotalMassKg() * 100.0 + GetGravityCms2();
	Velocity += Accel * H;
	if (!F.bOverrideRates)
	{
		const float A = 1.f - FMath::Exp(-F.AngularResponse * H);
		AngularVelocity += (F.DesiredRatesDeg - AngularVelocity) * A;
	}
	const FVector W(-FMath::DegreesToRadians(AngularVelocity.X), -FMath::DegreesToRadians(AngularVelocity.Y), FMath::DegreesToRadians(AngularVelocity.Z));
	const double Angle = W.Size() * H;
	if (Angle > 1e-7)
	{
		FQuat Q = GetActorQuat() * FQuat(W.GetSafeNormal(), Angle);
		Q.Normalize();
		SetActorRotation(Q, ETeleportType::TeleportPhysics);
	}

	const FVector Before = GetActorLocation();
	MoveWithSweep(Velocity * H);
	ResolveGround(H);
	PostIntegrate(H);
	if (bGrounded)
	{
		OdometerM += FVector::Dist2D(Before, GetActorLocation()) / 100.0;
	}

	SinceGroundSample += H;
	if (SinceGroundSample >= 0.2f)
	{
		SampleAltitudeAGL();
	}
	if (bGrounded && GroundGapCm < 5.0)
	{
		AltitudeAGLm = 0.0;
	}
}

void AOdysseyVehicleBase::SampleAltitudeAGL()
{
	SinceGroundSample = 0.f;
	const float Ride = Definition ? Definition->RideHeightCm : 0.f;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OdysseyVehicleAGL), false, this);
	if (Occupant.IsValid()) Params.AddIgnoredActor(Occupant.Get());
	const FVector Loc = GetActorLocation();
	AltitudeAGLm = GetWorld()->LineTraceSingleByChannel(Hit, Loc, Loc - FVector(0, 0, 3.0e6), ECC_Visibility, Params)
		? FMath::Max(0.0, (Loc.Z - Hit.ImpactPoint.Z - Ride) / 100.0) : (Loc.Z - ReferenceGroundZ - Ride) / 100.0;
}

void AOdysseyVehicleBase::UpdatePower(float H)
{
	if (Power == EOdysseyPowerState::Starting)
	{
		PowerTimer -= H;
		if (PowerTimer <= 0.f)
		{
			SetPower(EOdysseyPowerState::Idle);
			FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::EngineStart, 1.f);
		}
	}
	if (IsEngineRunning() || Power == EOdysseyPowerState::Damaged)
	{
		Fuel = FMath::Max(0.f, Fuel - FuelBurnPerSecond() * H);
		if (Fuel <= 0.f)
		{
			UE_LOG(LogOdysseyGameplay, Warning, TEXT("%s: out of fuel / energy — engine stops"), *GetName());
			FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Warning, 1.f);
			StopEngine();
			return;
		}
		if (Power != EOdysseyPowerState::Damaged)
		{
			SetPower(IsProducingThrust() ? EOdysseyPowerState::Active : EOdysseyPowerState::Idle);
		}
	}
}

float AOdysseyVehicleBase::FuelBurnPerSecond() const
{
	return Definition ? Definition->FuelPerSecondAtFull * (0.15f + 0.85f * Throttle) : 0.f;
}

bool AOdysseyVehicleBase::SampleGround(FHitResult& Out, double& OutGapCm) const
{
	const float Ride = Definition ? Definition->RideHeightCm : 0.f;
	const FVector Bottom = GetActorLocation() + BodyToWorld(LocalDown()) * Ride;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OdysseyVehicleGround), false, this);
	if (Occupant.IsValid()) Params.AddIgnoredActor(Occupant.Get());
	const FVector Start = Bottom + FVector(0, 0, Ride + 60.0);
	const FVector End = Bottom - FVector(0, 0, 400.0);
	if (!GetWorld()->LineTraceSingleByChannel(Out, Start, End, ECC_Visibility, Params))
	{
		OutGapCm = 1e9;
		return false;
	}
	OutGapCm = Bottom.Z - Out.ImpactPoint.Z;
	return true;
}

void AOdysseyVehicleBase::ResolveGround(float H)
{
	FHitResult Hit;
	double Gap = 0.0;
	const bool bHit = SampleGround(Hit, Gap);
	const bool bSwept = bSweptOntoGround;
	const float SweptImpact = SweptImpactMs;
	bSweptOntoGround = false;
	SweptImpactMs = 0.f;
	GroundGapCm = Gap;
	const FVector N = bHit ? FVector(Hit.ImpactNormal) : (bSwept ? SweptGroundNormal : FVector::UpVector);
	const double Vn = FVector::DotProduct(Velocity, N);
	const bool bWasGrounded = bGrounded;
	// on the ground: the probe under the body touches, or the body's own collision came to rest on a
	// walkable surface this step (a banked or nose-low touchdown)
	if ((bHit && (Gap <= 0.0 || (Gap < 4.0 && Vn <= 60.0))) || (bSwept && Vn <= 60.0))
	{
		if (bHit && Gap < 0.0)
		{
			AddActorWorldOffset(FVector(0, 0, -Gap), false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (Vn < 0.0 || SweptImpact > 0.f)
		{
			// the sweep may already have stopped the body: its impact speed counts as the touchdown
			const float Impact = FMath::Max((float)(-Vn / 100.0), SweptImpact);
			if (!bWasGrounded)
			{
				LastImpactMs = Impact;
				FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Touchdown, Impact);
				OnTouchdown(Impact);
				if (Definition && Impact > Definition->CrashSpeedMs)
				{
					ApplyDamage(Impact / Definition->CrashSpeedMs, FString::Printf(TEXT("hard touchdown %.1f m/s"), Impact));
				}
			}
			if (Vn < 0.0) Velocity -= N * Vn;
		}
		bGrounded = true;
		GroundNormal = N;
	}
	else
	{
		bGrounded = false;
	}

	if (bGrounded)
	{
		const bool bWasFlying = AirborneSeconds > 1.0f;
		AirborneSeconds = 0.f;
		const double Speed = Velocity.Size() / 100.0;
		if (bWasFlying)
		{
			SetContact(EOdysseyContactState::Landed);
		}
		else if (Contact == EOdysseyContactState::Landed && Speed < 0.5)
		{
			// stays "landed" until it moves off
		}
		else if (bParkingBrake && Speed < 0.3)
		{
			SetContact(EOdysseyContactState::Parked);
		}
		else if (Contact != EOdysseyContactState::Landed || Speed > 2.0)
		{
			SetContact(EOdysseyContactState::Grounded);
		}
	}
	else
	{
		AirborneSeconds += H;
		if (AirborneSeconds > 0.15f)
		{
			SetContact(EOdysseyContactState::Airborne);
		}
	}
}

void AOdysseyVehicleBase::MoveWithSweep(const FVector& Delta)
{
	if (Delta.IsNearlyZero(1e-4))
	{
		return;
	}
	FHitResult Hit;
	AddActorWorldOffset(Delta, true, &Hit, ETeleportType::None);
	if (!Hit.bBlockingHit)
	{
		return;
	}
	const FVector N = Hit.Normal;
	if (Hit.bStartPenetrating)
	{
		AddActorWorldOffset(N * (Hit.PenetrationDepth + 0.5), false, nullptr, ETeleportType::TeleportPhysics);
	}
	const double Vn = FVector::DotProduct(Velocity, N);
	if (Vn < 0.0)
	{
		const float Impact = -Vn / 100.0;
		Velocity -= N * Vn;
		if (N.Z < 0.7)
		{
			LastImpactMs = Impact;
			FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Impact, Impact);
			OnImpact(Impact);
			if (Definition && Impact > Definition->CrashSpeedMs)
			{
				ApplyDamage(Impact / Definition->CrashSpeedMs, FString::Printf(TEXT("collision with %s at %.1f m/s"), *GetNameSafe(Hit.GetActor()), Impact));
			}
		}
	}
	if (N.Z >= 0.7)
	{
		// ResolveGround decides contact and reports the touchdown with this impact speed
		bSweptOntoGround = true;
		SweptGroundNormal = N;
		if (Vn < 0.0) SweptImpactMs = FMath::Max(SweptImpactMs, (float)(-Vn / 100.0));
	}
	// slide along the surface with the rest of the move (one iteration)
	const FVector Remaining = Delta * (1.f - Hit.Time);
	const FVector Slide = Remaining - N * FVector::DotProduct(Remaining, N);
	if (!Slide.IsNearlyZero(1e-3))
	{
		AddActorWorldOffset(Slide, true, nullptr, ETeleportType::None);
	}
}

void AOdysseyVehicleBase::AlignToGround(float H, const FVector& Normal, float Rate)
{
	const FQuat Q = GetActorQuat();
	FVector Fwd = Q.GetForwardVector();
	Fwd = (Fwd - Normal * FVector::DotProduct(Fwd, Normal)).GetSafeNormal();
	if (Fwd.IsNearlyZero())
	{
		return;
	}
	const FQuat Target = FRotationMatrix::MakeFromXZ(Fwd, Normal).ToQuat();
	SetActorRotation(FQuat::Slerp(Q, Target, 1.f - FMath::Exp(-Rate * H)), ETeleportType::TeleportPhysics);
}

FVector AOdysseyVehicleBase::RatesToward(const FQuat& Target, float Gain, const FVector& MaxRatesRPY) const
{
	FQuat Err = GetActorQuat().Inverse() * Target;  // body-frame rotation still to go
	Err.Normalize();
	// shortest way round; near a half turn (W ~ 0) both signs are equally short, so keep a stable
	// choice (largest axis component positive) instead of flipping direction every frame
	const float Largest = FMath::Abs(Err.X) >= FMath::Max(FMath::Abs(Err.Y), FMath::Abs(Err.Z)) ? Err.X : FMath::Abs(Err.Y) >= FMath::Abs(Err.Z) ? Err.Y : Err.Z;
	if (FMath::Abs(Err.W) < 0.02f ? Largest < 0.f : Err.W < 0.f) Err = FQuat(-Err.X, -Err.Y, -Err.Z, -Err.W);
	FVector Axis;
	float Angle;
	Err.ToAxisAndAngle(Axis, Angle);
	const FVector V = Axis * FMath::RadiansToDegrees(Angle);
	return FVector(
		FMath::Clamp(-V.X * Gain, -MaxRatesRPY.X, MaxRatesRPY.X),
		FMath::Clamp(-V.Y * Gain, -MaxRatesRPY.Y, MaxRatesRPY.Y),
		FMath::Clamp(V.Z * Gain, -MaxRatesRPY.Z, MaxRatesRPY.Z));
}

void AOdysseyVehicleBase::SetPower(EOdysseyPowerState NewPower)
{
	if (NewPower == Power)
	{
		return;
	}
	Power = NewPower;
	OnEngineStateChanged(NewPower);
}

void AOdysseyVehicleBase::SetContact(EOdysseyContactState NewContact)
{
	if (NewContact == Contact)
	{
		return;
	}
	UE_LOG(LogOdysseyGameplay, Verbose, TEXT("%s contact %s -> %s"), *GetName(), *OdysseyGameplay::ContactName(Contact), *OdysseyGameplay::ContactName(NewContact));
	Contact = NewContact;
}

// ------------------------------------------------------------------------------------------------
// commands

bool AOdysseyVehicleBase::CanStartEngine(FText& OutReason) const
{
	if (Power == EOdysseyPowerState::Disabled)
	{
		OutReason = LOCTEXT("StartDisabled", "Vehicle disabled");
		return false;
	}
	if (Fuel <= 0.f)
	{
		OutReason = LOCTEXT("StartFuel", "No fuel / charge");
		return false;
	}
	if (Authority->IsCinematic())
	{
		OutReason = LOCTEXT("StartCine", "Sequence in progress");
		return false;
	}
	return true;
}

bool AOdysseyVehicleBase::StartEngine(FText& OutReason)
{
	if (IsEngineRunning() || Power == EOdysseyPowerState::Starting)
	{
		return true;
	}
	if (!CanStartEngine(OutReason))
	{
		UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: engine start refused: %s"), *GetName(), *OutReason.ToString());
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Warning, 0.5f);
		return false;
	}
	PowerTimer = Definition ? Definition->EngineStartSeconds : 1.f;
	SetPower(EOdysseyPowerState::Starting);
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: engine starting"), *GetName());
	return true;
}

void AOdysseyVehicleBase::StopEngine()
{
	if (Power == EOdysseyPowerState::Off || Power == EOdysseyPowerState::Disabled)
	{
		return;
	}
	SetPower(EOdysseyPowerState::Off);
	Throttle = 0.f;
	FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::EngineStop, 1.f);
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: engine stopped"), *GetName());
}

void AOdysseyVehicleBase::SetGear(bool bDown)
{
	if (bDown == bGearDown)
	{
		return;
	}
	bGearDown = bDown;
	FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Gear, bDown ? 1.f : 0.f);
}

bool AOdysseyVehicleBase::SetControlMode(EOdysseyControlAuthority Mode)
{
	const bool bOk = Authority->RequestGameplay(Mode);
	if (bOk)
	{
		bStabilize = Mode == EOdysseyControlAuthority::Assisted || (Mode == EOdysseyControlAuthority::Autopilot && bStabilize);
	}
	return bOk;
}

void AOdysseyVehicleBase::ApplyDamage(float Severity, const FString& Why)
{
	if (auto* Ops = AOdysseySurfaceOperations::Get(this)) Ops->Impact(this, Severity);
	++DamageEvents;
	LastDamageReason = Why;
	FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Warning, 1.f);
	FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::CameraShake, FMath::Clamp(Severity, 0.2f, 1.f));
	if (Severity >= 3.f)
	{
		DisableVehicle(Why);
		return;
	}
	UE_LOG(LogOdysseyGameplay, Warning, TEXT("%s damaged: %s"), *GetName(), *Why);
	if (IsEngineRunning())
	{
		SetPower(EOdysseyPowerState::Damaged);
	}
}

void AOdysseyVehicleBase::PlaceInFlight(const FVector& Location, const FRotator& Rotation, const FVector& VelocityCms, float FuelFraction)
{
	SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
	Velocity = VelocityCms;
	AngularVelocity = FVector::ZeroVector;
	bGrounded = false;
	bSweptOntoGround = false;
	SweptImpactMs = 0.f;
	AirborneSeconds = 1.f;
	if (FuelFraction >= 0.f) Fuel = FMath::Clamp(FuelFraction, 0.f, 1.f);
	SetContact(EOdysseyContactState::Airborne);
	SampleAltitudeAGL();
}

void AOdysseyVehicleBase::DisableVehicle(const FString& Why)
{
	UE_LOG(LogOdysseyGameplay, Warning, TEXT("%s disabled: %s"), *GetName(), *Why);
	LastDamageReason = Why;
	Throttle = 0.f;
	SetPower(EOdysseyPowerState::Disabled);
}

void AOdysseyVehicleBase::RepairForTests()
{
	DamageEvents = 0;
	LastDamageReason.Reset();
	Fuel = 1.f;
	SetPower(EOdysseyPowerState::Off);
}

FTransform AOdysseyVehicleBase::GetSeatedCharacterTransform() const
{
	FQuat Frame = GetActorQuat();
	GetPilotFrame(Frame);
	return FTransform(Frame, GetSeatTransform().GetLocation() + Frame.GetUpVector() * 34.);
}

FTransform AOdysseyVehicleBase::GetSeatTransform() const
{
	return FTransform(SeatOffset) * GetActorTransform();
}

void AOdysseyVehicleBase::SetStabilize(bool bOn)
{
	bStabilize = bOn;
	if (Authority->AcceptsPlayerInput())
	{
		Authority->RequestGameplay(bOn ? EOdysseyControlAuthority::Assisted : EOdysseyControlAuthority::Manual);
	}
}

// ------------------------------------------------------------------------------------------------
// IOdysseyControllable

bool AOdysseyVehicleBase::CanPossess(const AController* By, FText& OutReason) const
{
	if (IsActorBeingDestroyed() || Power == EOdysseyPowerState::Disabled)
	{
		OutReason = FText::Format(LOCTEXT("PossessDisabled", "{0} is disabled"), GetInteractionName());
		return false;
	}
	if (Authority->IsCinematic() && Authority->IsCinematicLocked())
	{
		OutReason = LOCTEXT("PossessCine", "Sequence in progress");
		return false;
	}
	if (GetController() && GetController() != By)
	{
		OutReason = LOCTEXT("PossessTaken", "Occupied");
		return false;
	}
	return true;
}

void AOdysseyVehicleBase::OnPossessedByPlayer(AController* By)
{
	Pilot = By;
	PlayerControls.Clear();
	if (Authority->Get() == EOdysseyControlAuthority::None)
	{
		SetControlMode(bStabilize ? EOdysseyControlAuthority::Assisted : EOdysseyControlAuthority::Manual);
	}
	FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Door, 1.f);
	OnPilotEntered(Occupant.Get());
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: pilot aboard (%s)"), *GetName(), *OdysseyGameplay::AuthorityName(Authority->Get()));
}

void AOdysseyVehicleBase::OnReleasedByPlayer(AController* By)
{
	Pilot.Reset();
	PlayerControls.Clear();
	if (Authority->AcceptsPlayerInput())
	{
		Authority->RequestGameplay(EOdysseyControlAuthority::None);
	}
	bParkingBrake = true;
	FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Door, 0.f);
	OnPilotExited(Occupant.Get());
}

bool AOdysseyVehicleBase::CanRelease(FText& OutReason) const
{
	const float MaxExit = Definition ? Definition->MaxExitSpeedMs : 2.f;
	if (Power == EOdysseyPowerState::Disabled)
	{
		return true;  // never trap the player in a dead vehicle
	}
	if (Contact == EOdysseyContactState::Airborne)
	{
		OutReason = LOCTEXT("ExitAirborne", "Cannot exit in flight — land first");
		return false;
	}
	if (GetSpeedMs() > MaxExit)
	{
		OutReason = FText::Format(LOCTEXT("ExitFast", "Too fast to exit ({0} m/s) — stop first"), FText::AsNumber(FMath::RoundToInt(GetSpeedMs())));
		return false;
	}
	return true;
}

void AOdysseyVehicleBase::GetExitCandidates(TArray<FTransform>& Out) const
{
	const FTransform T = GetActorTransform();
	const float Yaw = GetActorRotation().Yaw;
	for (const FVector& L : ExitOffsets)
	{
		FVector P = T.TransformPosition(L);
		Out.Add(FTransform(FRotator(0, Yaw, 0), P));
	}
	// generic ring around the hull as a fallback
	const FVector Ext = Hull->GetScaledBoxExtent();
	const float R = FMath::Max(Ext.X, Ext.Y) + 120.f;
	for (int32 i = 0; i < 8; ++i)
	{
		const float A = i * 45.f;
		const FVector Dir = FRotator(0, Yaw + 90.f + A, 0).Vector();
		Out.Add(FTransform(FRotator(0, Yaw, 0), FVector(GetActorLocation().X, GetActorLocation().Y, ReferenceGroundZ + 100.0) + Dir * R));
	}
}

void AOdysseyVehicleBase::HandleControlFrame(const FOdysseyControlFrame& Frame, float DeltaSeconds)
{
	PlayerControls.Forward = Frame.Axis(EOdysseyVehicleAxis::Forward);
	PlayerControls.Steer = Frame.Axis(EOdysseyVehicleAxis::Steer);
	PlayerControls.Brake = FMath::Clamp(Frame.Axis(EOdysseyVehicleAxis::Brake), 0.f, 1.f);
	PlayerControls.bThrottleAbsolute = Frame.bThrottleAbsolute;
	PlayerControls.ThrottleAbsolute = Frame.bThrottleAbsolute ? Frame.Axis(EOdysseyVehicleAxis::Throttle) : 0.f;
	PlayerControls.ThrottleRate = Frame.bThrottleAbsolute ? 0.f : Frame.Axis(EOdysseyVehicleAxis::Throttle);
	PlayerControls.Pitch = Frame.Axis(EOdysseyVehicleAxis::Pitch);
	PlayerControls.Roll = Frame.Axis(EOdysseyVehicleAxis::Roll);
	PlayerControls.Yaw = Frame.Axis(EOdysseyVehicleAxis::Yaw);
	PlayerControls.Strafe = Frame.Axis(EOdysseyVehicleAxis::Strafe);
	PlayerControls.Lift = Frame.Axis(EOdysseyVehicleAxis::Lift);
	// Pilot override: a firm attitude input takes the vehicle back from the autopilot.
	if (Authority->Get() == EOdysseyControlAuthority::Autopilot && GetControlCapabilities().bAttitude &&
		(FMath::Abs(PlayerControls.Pitch) > 0.8f || FMath::Abs(PlayerControls.Roll) > 0.8f || FMath::Abs(PlayerControls.Yaw) > 0.8f))
	{
		UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: pilot override — autopilot disengaged"), *GetName());
		SetControlMode(EOdysseyControlAuthority::Assisted);
	}
	if (PlayerControls.Forward != 0.f || PlayerControls.ThrottleRate > 0.f || PlayerControls.ThrottleAbsolute > 0.05f)
	{
		bParkingBrake = false;
	}
}

bool AOdysseyVehicleBase::HandleAction(EOdysseyControlAction Action)
{
	FText Reason;
	switch (Action)
	{
	case EOdysseyControlAction::EngineToggle:
		if (IsEngineRunning() || Power == EOdysseyPowerState::Starting || Power == EOdysseyPowerState::Damaged) StopEngine();
		else StartEngine(Reason);
		return true;
	case EOdysseyControlAction::GearToggle:
		if (!GetControlCapabilities().bGear) return false;
		if (bGearDown && bGrounded)
		{
			FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Warning, 0.3f);  // weight on wheels: gear stays down
			return true;
		}
		SetGear(!bGearDown);
		return true;
	case EOdysseyControlAction::LightsToggle:
		bLights = !bLights;
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Button, bLights ? 1.f : 0.f);
		return true;
	case EOdysseyControlAction::ParkingBrakeToggle:
		bParkingBrake = !bParkingBrake;
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Button, 1.f);
		return true;
	case EOdysseyControlAction::ReverseToggle:
		bReverse = !bReverse;
		return true;
	case EOdysseyControlAction::FlapsUp:
		if (!GetControlCapabilities().bFlaps) return false;
		Flaps = FMath::Max(0, Flaps - 1);
		return true;
	case EOdysseyControlAction::FlapsDown:
		if (!GetControlCapabilities().bFlaps) return false;
		Flaps = FMath::Min(Definition ? Definition->FlapSteps : 2, Flaps + 1);
		return true;
	case EOdysseyControlAction::StabilizeToggle:
		bStabilize = !bStabilize;
		if (Authority->AcceptsPlayerInput())
		{
			Authority->RequestGameplay(bStabilize ? EOdysseyControlAuthority::Assisted : EOdysseyControlAuthority::Manual);
		}
		return true;
	case EOdysseyControlAction::AutopilotToggle:
		if (!GetControlCapabilities().bAutopilot) return false;
		return SetControlMode(Authority->Get() == EOdysseyControlAuthority::Autopilot
			? (bStabilize ? EOdysseyControlAuthority::Assisted : EOdysseyControlAuthority::Manual) : EOdysseyControlAuthority::Autopilot);
	case EOdysseyControlAction::ModeCycle:
	{
		const EOdysseyControlAuthority Cur = Authority->Get();
		EOdysseyControlAuthority Next = Cur == EOdysseyControlAuthority::Manual ? EOdysseyControlAuthority::Assisted
			: Cur == EOdysseyControlAuthority::Assisted && GetControlCapabilities().bAutopilot ? EOdysseyControlAuthority::Autopilot
			: EOdysseyControlAuthority::Manual;
		bStabilize = Next != EOdysseyControlAuthority::Manual;
		return SetControlMode(Next);
	}
	case EOdysseyControlAction::ThrottleCut:
		Throttle = 0.f;
		return true;
	default:
		return false;
	}
}

const TArray<FOdysseyCameraProfile>& AOdysseyVehicleBase::GetCameraProfiles() const
{
	static const TArray<FOdysseyCameraProfile> Empty;
	return Definition ? Definition->CameraProfiles : Empty;
}

FOdysseyControlCapabilities AOdysseyVehicleBase::GetControlCapabilities() const
{
	FOdysseyControlCapabilities C;
	C.bThrottle = true;
	C.bCanExit = bHasSeat;
	return C;
}

EOdysseyControlAuthority AOdysseyVehicleBase::GetControlAuthority() const
{
	return Authority->Get();
}

void AOdysseyVehicleBase::GetHUDData(FOdysseyHUDData& Out) const
{
	Out.Context = GetControlContext();
	Out.Title = GetInteractionName();
	Out.SpeedMs = Velocity.Size() / 100.0;
	Out.VerticalSpeedMs = Velocity.Z / 100.0;
	Out.HorizontalSpeedMs = Velocity.Size2D() / 100.0;
	Out.AltitudeM = AltitudeAGLm;
	Out.HeadingDeg = FRotator::NormalizeAxis(GetActorRotation().Yaw);
	if (Out.HeadingDeg < 0.f) Out.HeadingDeg += 360.f;
	Out.Attitude = GetActorRotation();
	Out.Throttle = Throttle;
	Out.Fuel = Fuel;
	Out.Power = GetPower();
	if (DamageEvents > 0 && Power != EOdysseyPowerState::Disabled && IsEngineRunning()) Out.Power = EOdysseyPowerState::Damaged;
	Out.Contact = Contact;
	Out.Authority = Authority->Get();
	if (Fuel < 0.15f) Out.Warnings.Add(Fuel <= 0.f ? TEXT("NO FUEL / CHARGE") : TEXT("LOW FUEL / CHARGE"));
	if (Power == EOdysseyPowerState::Disabled) Out.Warnings.Add(TEXT("VEHICLE DISABLED"));
	else if (DamageEvents > 0) Out.Warnings.Add(TEXT("DAMAGE — REDUCED PERFORMANCE"));
	AddHUDLines(Out);
}

// ------------------------------------------------------------------------------------------------
// IOdysseyInteractable

FText AOdysseyVehicleBase::GetInteractionName() const
{
	return Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName : FText::FromString(GetName());
}

bool AOdysseyVehicleBase::CanInteract(const AActor* Instigator, FText& OutReason) const
{
	if (!bHasSeat)
	{
		OutReason = LOCTEXT("NoSeat", "Remote-controlled — use its control station");
		return false;
	}
	if (GetController())
	{
		OutReason = LOCTEXT("Occupied", "Occupied");
		return false;
	}
	const AController* By = Instigator ? Cast<APawn>(Instigator) ? Cast<APawn>(Instigator)->GetController() : nullptr : nullptr;
	return CanPossess(By, OutReason);
}

bool AOdysseyVehicleBase::BeginInteract(AActor* Instigator)
{
	UOdysseyPossessionManager* M = UOdysseyPossessionManager::FindFor(Instigator);
	if (!M)
	{
		return false;
	}
	FText Reason;
	return M->EnterVehicle(this, Reason);
}

EOdysseyInteractionState AOdysseyVehicleBase::GetInteractionState() const
{
	if (Power == EOdysseyPowerState::Disabled) return EOdysseyInteractionState::Unavailable;
	if (GetController()) return EOdysseyInteractionState::Active;
	return EOdysseyInteractionState::Ready;
}

FVector AOdysseyVehicleBase::GetInteractionLocation() const
{
	return GetActorTransform().TransformPosition(BoardingOffset.IsZero() ? SeatOffset : BoardingOffset);
}

#undef LOCTEXT_NAMESPACE
