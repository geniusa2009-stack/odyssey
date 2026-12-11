#include "OdysseyRocket.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "OdysseyMotionAuthority.h"
#include "OdysseyVehicleDefinition.h"

#define LOCTEXT_NAMESPACE "OdysseyRocket"

namespace
{
	constexpr float RocketG0 = 9.81f;
	const FLinearColor RWhite(0.9f, 0.91f, 0.93f);
	const FLinearColor RGraphite(0.04f, 0.045f, 0.055f);
	const FLinearColor RIon(0.12f, 0.45f, 1.f);
	const FLinearColor RPlume(1.f, 0.55f, 0.18f);
}

AOdysseyRocket::AOdysseyRocket()
{
	Definition->ApplyDefaults(EOdysseyControlContext::Rocket);
	Definition->FuelCapacity = 40000.f;
	Hull->SetBoxExtent(FVector(1300, 185, 185));
	SeatOffset = FVector(1000, 0, 0);
	BoardingOffset = FVector(-1200, 0, -320);   // the crew access ladder at the base, on the pad
	ExitOffsets = {FVector(-1300, 0, -480), FVector(-1300, 0, 480), FVector(-1300, -480, 0), FVector(-1300, 480, 0)};
	BoardingRange = 520.f;
	bStabilize = true;
}

void AOdysseyRocket::BeginPlay()
{
	Super::BeginPlay();
	if (LandingTarget.IsZero())
	{
		LandingTarget = FVector(GetActorLocation().X, GetActorLocation().Y, ReferenceGroundZ);
	}
	Authority->OnAuthorityChanged.AddDynamic(this, &AOdysseyRocket::HandleAuthority);
}

void AOdysseyRocket::HandleAuthority(EOdysseyControlAuthority Previous, EOdysseyControlAuthority Current)
{
	if (Current != EOdysseyControlAuthority::Autopilot && Program != EOdysseyRocketProgram::None)
	{
		UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: autopilot program ended (authority %s)"), *GetName(), *OdysseyGameplay::AuthorityName(Current));
		Program = EOdysseyRocketProgram::None;
	}
	if (Current == EOdysseyControlAuthority::Autopilot && Program == EOdysseyRocketProgram::None)
	{
		// Hold (engine off, attitude hold) is only safe in the orbit band. Engaged lower in flight (for
		// example the MODE button cycling ASSISTED -> AUTOPILOT -> MANUAL at 100 m), it cut the engine and
		// the lander fell onto the pad (seen on a Galaxy A55), so below the band it keeps flying the ascent.
		Program = (bGrounded || GetAltitudeM() < Definition->SpaceAltitudeM) ? EOdysseyRocketProgram::Ascent : EOdysseyRocketProgram::Hold;
		HoldAttitude = GetActorQuat();
	}
	bHoldValid = false;
}

FOdysseyControlCapabilities AOdysseyRocket::GetControlCapabilities() const
{
	FOdysseyControlCapabilities C = Super::GetControlCapabilities();
	C.bAttitude = true;
	C.bTranslation = true;
	C.bGear = true;
	C.bAutopilot = true;
	C.bLookControlsAttitude = true;  // mouse / right stick = pitch & yaw (free-look with RMB / hold)
	return C;
}

FVector AOdysseyRocket::MaxRatesRPY() const
{
	const FVector R = Definition->RotationRateDeg;
	return FVector(R.Z, R.X, R.Y);
}

float AOdysseyRocket::TotalMassKg() const
{
	return Definition->MassKg + Definition->FuelCapacity * Fuel;
}

float AOdysseyRocket::MainThrustN() const
{
	if (!bIgnited || Fuel <= 0.f) return 0.f;
	return Throttle * Definition->MaxThrustN * (Power == EOdysseyPowerState::Damaged ? 0.6f : 1.f);
}

float AOdysseyRocket::FuelBurnPerSecond() const
{
	const float MDot = MainThrustN() / (Definition->IspSeconds * RocketG0);           // kg/s
	const float Rcs = RcsActivity * Definition->RCSThrustN / (220.f * RocketG0);       // RCS propellant
	return (MDot + Rcs) / FMath::Max(1.f, Definition->FuelCapacity);
}

double AOdysseyRocket::GravityAtM(double Alt) const
{
	// Gameplay "edge of space": full gravity in the low atmosphere, fading to zero at SpaceAltitudeM
	// so the rocket can coast, manoeuvre and hold attitude in the orbit band above Earth Command.
	// Above the band ceiling it returns, bounding the play space (nothing coasts off forever).
	const double Space = Definition->SpaceAltitudeM;
	if (Alt < Space)
	{
		return 9.81 * (1.0 - FMath::SmoothStep(Space * 0.6, Space, Alt));
	}
	const double Ceiling = GetSpaceCeilingM();
	return 9.81 * FMath::SmoothStep(Ceiling, Ceiling + Space * 0.25, Alt);
}

FVector AOdysseyRocket::GetGravityCms2() const
{
	return FVector(0, 0, -100.0 * GravityAtM(GetAltitudeM()));
}

float AOdysseyRocket::AirDensityAt(double Alt) const
{
	const UOdysseyVehicleDefinition* D = Definition;
	if (Alt >= D->SpaceAltitudeM) return 0.f;
	return 1.225f * FMath::Exp(-FMath::Max(0.0, Alt) / D->AtmosphereScaleHeightM) * (1.f - FMath::SmoothStep(D->SpaceAltitudeM * 0.8f, (float)D->SpaceAltitudeM, (float)Alt));
}

// Unpowered vertical coast on the gameplay gravity profile with the same drag as ComputeForces.
// Calls Visit(AltM, VzMs) each 0.1 s step; stops when Visit returns false, the craft starts falling
// or after 10 minutes. Returns the last altitude.
template <typename F>
static double SimulateCoast(const AOdysseyRocket& R, double Alt, double Vz, double Vh, F&& Visit)
{
	const double M = R.TotalMassKg();
	const double Cd = R.Definition->DragCoefficient;
	constexpr double Dt = 0.1;
	for (int i = 0; i < 6000 && Vz > 0.0; ++i)
	{
		const double Speed = FMath::Sqrt(Vz * Vz + Vh * Vh);
		const double DragA = 0.5 * R.AirDensityAt(Alt) * Cd * Speed / M;   // per unit velocity
		Vz += (-R.GravityAtM(Alt) - DragA * Vz) * Dt;
		Vh -= DragA * Vh * Dt;
		Alt += Vz * Dt;
		if (!Visit(Alt, Vz)) break;
	}
	return Alt;
}

double AOdysseyRocket::PredictCoastVzAtM(double TargetAltM) const
{
	const double Alt = GetAltitudeM();
	const double Vz = Velocity.Z / 100.0;
	if (Alt >= TargetAltM) return Vz;
	double Arrive = -1.0;
	SimulateCoast(*this, Alt, Vz, FVector2D(Velocity.X, Velocity.Y).Size() / 100.0, [&](double A, double V)
	{
		if (A >= TargetAltM) { Arrive = V; return false; }
		return true;
	});
	return Arrive;
}

double AOdysseyRocket::PredictCoastApexM() const
{
	double Apex = GetAltitudeM();
	SimulateCoast(*this, Apex, Velocity.Z / 100.0, FVector2D(Velocity.X, Velocity.Y).Size() / 100.0, [&](double A, double) { Apex = FMath::Max(Apex, A); return true; });
	return Apex;
}

float AOdysseyRocket::GetTiltFromVerticalDeg() const
{
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(GetActorForwardVector(), FVector::UpVector), -1.0, 1.0)));
}

// ------------------------------------------------------------------------------------------------
// systems

bool AOdysseyRocket::CanStartEngine(FText& OutReason) const
{
	return Super::CanStartEngine(OutReason);
}

bool AOdysseyRocket::PowerUpSystems(FText& OutReason)
{
	return StartEngine(OutReason);  // base: Off -> Starting (self-test) -> Idle = systems online
}

void AOdysseyRocket::PowerDownSystems()
{
	if (bIgnited)
	{
		return;  // never cut power with the main engine burning
	}
	StopEngine();
}

bool AOdysseyRocket::Ignite(FText& OutReason)
{
	if (bIgnited)
	{
		return true;
	}
	if (!AreSystemsOnline())
	{
		OutReason = Power == EOdysseyPowerState::Starting ? LOCTEXT("IgnSelfTest", "Systems self-test in progress") : LOCTEXT("IgnSystems", "Vehicle systems offline — power up first");
	}
	else if (Fuel <= 0.f)
	{
		OutReason = LOCTEXT("IgnFuel", "No propellant");
	}
	else if (Power == EOdysseyPowerState::Disabled)
	{
		OutReason = LOCTEXT("IgnDisabled", "Vehicle disabled");
	}
	else if (Authority->IsCinematic())
	{
		OutReason = LOCTEXT("IgnCine", "Sequence in progress");
	}
	else
	{
		bIgnited = true;
		bLandedSafely = false;
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::EngineStart, 1.f);
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::CameraShake, 0.5f);
		UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: main engine ignition (mass %.0f kg)"), *GetName(), TotalMassKg());
		return true;
	}
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: ignition refused: %s"), *GetName(), *OutReason.ToString());
	FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::Warning, 0.6f);
	return false;
}

void AOdysseyRocket::ShutdownMainEngine()
{
	if (!bIgnited)
	{
		return;
	}
	bIgnited = false;
	FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::EngineStop, 1.f);
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: main engine shutdown at %.0f m, fuel %.0f%%"), *GetName(), GetAltitudeM(), Fuel * 100.f);
}

bool AOdysseyRocket::StartProgram(EOdysseyRocketProgram NewProgram)
{
	if (!SetControlMode(EOdysseyControlAuthority::Autopilot))
	{
		return false;
	}
	Program = NewProgram;
	HoldAttitude = GetActorQuat();
	if (NewProgram == EOdysseyRocketProgram::Landing)
	{
		LandingPhase = GetAltitudeM() > Definition->SpaceAltitudeM * 0.9 ? EOdysseyLandingPhase::Deorbit : EOdysseyLandingPhase::Descent;
	}
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: autopilot program %d at %.0f m"), *GetName(), (int32)NewProgram, GetAltitudeM());
	return true;
}

bool AOdysseyRocket::HandleAction(EOdysseyControlAction Action)
{
	FText Reason;
	switch (Action)
	{
	case EOdysseyControlAction::SystemsToggle:
		if (AreSystemsOnline() || Power == EOdysseyPowerState::Starting) PowerDownSystems();
		else PowerUpSystems(Reason);
		return true;
	case EOdysseyControlAction::EngineToggle:
		if (bIgnited) ShutdownMainEngine();
		else if (!AreSystemsOnline() && Power != EOdysseyPowerState::Starting) PowerUpSystems(Reason);
		else Ignite(Reason);
		return true;
	case EOdysseyControlAction::LandingAssist:
		if (Program == EOdysseyRocketProgram::Landing) return SetControlMode(EOdysseyControlAuthority::Assisted);
		return StartProgram(EOdysseyRocketProgram::Landing);
	case EOdysseyControlAction::AutopilotToggle:
		if (Authority->Get() == EOdysseyControlAuthority::Autopilot) return SetControlMode(EOdysseyControlAuthority::Assisted);
		return StartProgram(bGrounded ? EOdysseyRocketProgram::Ascent : EOdysseyRocketProgram::Hold);
	case EOdysseyControlAction::RCSToggle:
		bRCS = !bRCS;
		FOdysseyGameplayFeedback::Fire(this, EOdysseyFeedback::RCS, bRCS ? 1.f : 0.f);
		return true;
	default:
		return Super::HandleAction(Action);
	}
}

bool AOdysseyRocket::CanRelease(FText& OutReason) const
{
	if (Power == EOdysseyPowerState::Disabled)
	{
		return true;
	}
	if (bIgnited)
	{
		OutReason = LOCTEXT("ExitIgnited", "Shut down the main engine before exiting");
		return false;
	}
	if (!bGrounded || GetSpeedMs() > Definition->MaxExitSpeedMs)
	{
		OutReason = LOCTEXT("ExitFlight", "Cannot exit in flight — land first");
		return false;
	}
	return true;
}

// ------------------------------------------------------------------------------------------------
// dynamics

void AOdysseyRocket::ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out)
{
	const UOdysseyVehicleDefinition* D = Definition;
	const FVector X = GetActorForwardVector();
	const FVector Y = GetActorRightVector();
	const FVector Z = GetActorUpVector();
	FVector Force = X * MainThrustN();

	// RCS translation (screen right / screen up from the cockpit)
	RcsActivity = 0.f;
	if (bRCS && AreSystemsOnline())
	{
		Force += (Y * C.Strafe + Z * C.Lift) * D->RCSThrustN;
		RcsActivity = FMath::Clamp(FMath::Abs(C.Strafe) + FMath::Abs(C.Lift), 0.f, 1.f);
	}

	// station keeping (ASSISTED / AUTOPILOT): in space with the main engine off and no translation
	// input, the flight computer fires RCS along the vertical to settle the craft in the orbit band.
	bStationKeeping = false;
	if (bRCS && AreSystemsOnline() && !bGrounded && IsInSpace() && MainThrustN() <= 0.f && Authority->Get() != EOdysseyControlAuthority::Manual
		&& FMath::Abs(C.Strafe) < 0.05f && FMath::Abs(C.Lift) < 0.05f)
	{
		const double Vz = Velocity.Z / 100.0;
		const double Fz = FMath::Clamp(-Vz * TotalMassKg() * 0.5, -(double)D->RCSThrustN, (double)D->RCSThrustN);
		Force.Z += Fz;
		RcsActivity = FMath::Max(RcsActivity, (float)(FMath::Abs(Fz) / D->RCSThrustN));
		bStationKeeping = FMath::Abs(Vz) > 0.2;
	}

	// atmosphere
	const double Alt = GetAltitudeM();
	if (Alt < D->SpaceAltitudeM)
	{
		const FVector V = Velocity / 100.f;
		Force -= V * V.Size() * 0.5f * AirDensityAt(Alt) * D->DragCoefficient;
	}

	// on the pad / ground: friction holds it in place unless thrust lifts it
	if (bGrounded)
	{
		const FVector V = Velocity / 100.f;
		const FVector Lateral = V - GroundNormal * FVector::DotProduct(V, GroundNormal);
		Force -= Lateral * TotalMassKg() * FMath::Min(10.f, 1.f / H);
	}

	// attitude: RCS (+ main engine gimbal while burning)
	const FVector Max = MaxRatesRPY();
	const bool bAttitude = (bRCS && AreSystemsOnline()) || MainThrustN() > 0.f;
	const float Auth = bRCS && AreSystemsOnline() ? 1.f : 0.3f;
	const FVector Cmd(C.Roll, C.Pitch, C.Yaw);
	RcsActivity = FMath::Clamp(RcsActivity + Cmd.GetAbsMax(), 0.f, 1.f);
	if (!bAttitude || bGrounded)
	{
		Out.DesiredRatesDeg = FVector::ZeroVector;
		Out.AngularResponse = 8.f;
	}
	else if (Authority->Get() == EOdysseyControlAuthority::Manual)
	{
		// true manual: RCS torques accelerate the rotation; it keeps turning until countered
		Out.bOverrideRates = true;
		AngularVelocity += FVector(Cmd.X * Max.X, Cmd.Y * Max.Y, Cmd.Z * Max.Z) * (0.9f * Auth * H);
		AngularVelocity = AngularVelocity.BoundToBox(-Max * 1.5f, Max * 1.5f);
	}
	else
	{
		// rate command (assisted / autopilot): released stick = rates to zero
		Out.DesiredRatesDeg = FVector(Cmd.X * Max.X, Cmd.Y * Max.Y, Cmd.Z * Max.Z) * Auth;
		Out.AngularResponse = D->AngularResponse * Auth;
	}
	Out.ForceN = Force;
}

void AOdysseyRocket::ApplyAssist(float H, FOdysseyVehicleControls& InOut)
{
	// Orientation correction: hands-off for 0.4 s -> hold the attitude captured at release.
	const bool bHandsOff = FMath::Abs(InOut.Pitch) < 0.05f && FMath::Abs(InOut.Yaw) < 0.05f && FMath::Abs(InOut.Roll) < 0.05f;
	HandsOffSeconds = bHandsOff ? HandsOffSeconds + H : 0.f;
	if (!bHandsOff)
	{
		bHoldValid = false;
		return;
	}
	if (HandsOffSeconds > 0.4f && !bGrounded)
	{
		if (!bHoldValid)
		{
			HoldAttitude = GetActorQuat();
			bHoldValid = true;
		}
		SteerToward(HoldAttitude, InOut, 0.9f);
	}
}

FQuat AOdysseyRocket::UprightTilted(const FVector& TiltDir, float TiltDeg) const
{
	const FVector Dir2D = TiltDir.GetSafeNormal2D();
	FVector Nose = FVector::UpVector;
	if (!Dir2D.IsNearlyZero() && TiltDeg > 0.01f)
	{
		Nose = (FVector::UpVector * FMath::Cos(FMath::DegreesToRadians(TiltDeg)) + Dir2D * FMath::Sin(FMath::DegreesToRadians(TiltDeg))).GetSafeNormal();
	}
	// keep the current roll reference (dorsal axis) as far as possible
	FVector Dorsal = GetActorUpVector();
	Dorsal = (Dorsal - Nose * FVector::DotProduct(Dorsal, Nose)).GetSafeNormal();
	if (Dorsal.IsNearlyZero()) Dorsal = FVector::ForwardVector;
	return FRotationMatrix::MakeFromXZ(Nose, Dorsal).ToQuat();
}

void AOdysseyRocket::SteerToward(const FQuat& Target, FOdysseyVehicleControls& Out, float Gain) const
{
	const FVector Max = MaxRatesRPY();
	const FVector Rates = RatesToward(Target, Gain, Max);
	Out.Roll = FMath::Clamp(Rates.X / Max.X, -1.f, 1.f);
	Out.Pitch = FMath::Clamp(Rates.Y / Max.Y, -1.f, 1.f);
	Out.Yaw = FMath::Clamp(Rates.Z / Max.Z, -1.f, 1.f);
}

void AOdysseyRocket::ComputeAutopilot(float H, FOdysseyVehicleControls& Out)
{
	FText Reason;
	const UOdysseyVehicleDefinition* D = Definition;
	Out.bThrottleAbsolute = true;
	switch (Program)
	{
	case EOdysseyRocketProgram::Ascent:
	{
		if (!AreSystemsOnline())
		{
			if (Power == EOdysseyPowerState::Off) PowerUpSystems(Reason);
			Out.ThrottleAbsolute = 0.f;
			return;
		}
		if (!bIgnited && !Ignite(Reason))
		{
			return;
		}
		SteerToward(UprightTilted(FVector::ZeroVector, 0.f), Out);
		// cut-off once the coast reaches the orbit band with a little vertical speed to spare
		// (drag still takes some on the way); station keeping nulls the rest up there
		const double Vz = Velocity.Z / 100.0;
		const bool bEnough = PredictCoastVzAtM(D->SpaceAltitudeM) >= 40.0 || GetAltitudeM() > D->SpaceAltitudeM;
		Out.ThrottleAbsolute = bEnough ? 0.f : 1.f;
		if (bEnough)
		{
			ShutdownMainEngine();
			SetGear(false);
			if (GetAltitudeM() > D->SpaceAltitudeM && Vz < 5.0)
			{
				Program = EOdysseyRocketProgram::Hold;
				HoldAttitude = GetActorQuat();
				UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: ascent complete — in space at %.0f m, holding attitude"), *GetName(), GetAltitudeM());
			}
		}
		return;
	}
	case EOdysseyRocketProgram::Hold:
		Out.ThrottleAbsolute = 0.f;
		SteerToward(HoldAttitude, Out, 1.f);
		return;
	case EOdysseyRocketProgram::Landing:
		TickLanding(H, Out);
		return;
	default:
		return;
	}
}

void AOdysseyRocket::TickLanding(float H, FOdysseyVehicleControls& Out)
{
	FText Reason;
	const UOdysseyVehicleDefinition* D = Definition;
	const double Alt = FMath::Max(0.0, (double)AltitudeAGLm);
	const FVector V = Velocity / 100.f;
	const FVector ToTarget = (LandingTarget - GetActorLocation()) / 100.f;
	const FVector2D ToTarget2D(ToTarget.X, ToTarget.Y);
	if (!AreSystemsOnline())
	{
		PowerUpSystems(Reason);
	}
	// RCS translation trims the horizontal velocity toward WantVH in every phase (the main engine only
	// helps while it burns); body Y / Z are horizontal while the lander is upright
	auto RcsTrim = [this, &Out, &V](const FVector2D& WantVH)
	{
		if (!bRCS) return;
		const FVector2D Err = WantVH - FVector2D(V.X, V.Y);
		const FVector Dir(Err.X, Err.Y, 0.0);
		const float K = FMath::Clamp((float)Err.Size() * 0.5f, 0.f, 1.f) / FMath::Max(1e-3f, (float)Err.Size());
		Out.Strafe = FMath::Clamp((float)FVector::DotProduct(Dir, GetActorRightVector()) * K, -1.f, 1.f);
		Out.Lift = FMath::Clamp((float)FVector::DotProduct(Dir, GetActorUpVector()) * K, -1.f, 1.f);
	};
	switch (LandingPhase)
	{
	case EOdysseyLandingPhase::Deorbit:
	{
		// nose down (toward the target only when it is far off), burn until descending at 120 m/s
		const double Lean = FMath::Clamp(ToTarget2D.Size() / 4000.0, 0.0, 0.15);
		const FVector Down = (FVector(0, 0, -1) + FVector(ToTarget2D.GetSafeNormal() * Lean, 0)).GetSafeNormal();
		const FQuat Want = FRotationMatrix::MakeFromXZ(Down, GetActorUpVector()).ToQuat();
		SteerToward(Want, Out);
		const bool bAligned = FVector::DotProduct(GetActorForwardVector(), Down) > 0.985f;
		if (bAligned && V.Z > -120.f)
		{
			if (!bIgnited) Ignite(Reason);
			Out.ThrottleAbsolute = 0.6f;
		}
		else
		{
			Out.ThrottleAbsolute = 0.f;
		}
		if (V.Z <= -120.f || GetAltitudeM() < D->SpaceAltitudeM * 0.85)
		{
			ShutdownMainEngine();
			LandingPhase = EOdysseyLandingPhase::Flip;
			UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: deorbit burn complete (%.0f m/s), flip"), *GetName(), V.Z);
		}
		return;
	}
	case EOdysseyLandingPhase::Flip:
	{
		Out.ThrottleAbsolute = 0.f;
		RcsTrim((ToTarget2D * 0.06).ClampAxes(-40.0, 40.0));
		SteerToward(UprightTilted(FVector::ZeroVector, 0.f), Out, 1.4f);
		if (GetTiltFromVerticalDeg() < 8.f)
		{
			LandingPhase = EOdysseyLandingPhase::Descent;
			UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: flip complete at %.0f m"), *GetName(), GetAltitudeM());
		}
		return;
	}
	case EOdysseyLandingPhase::Descent:
	case EOdysseyLandingPhase::Terminal:
	{
		if (Alt < 1500.0) SetGear(true);
		const bool bTerminal = Alt < 40.0;
		if (bTerminal && LandingPhase != EOdysseyLandingPhase::Terminal)
		{
			LandingPhase = EOdysseyLandingPhase::Terminal;
			UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: terminal descent, %.1f m/s, %.0f m from target"), *GetName(), V.Z, ToTarget2D.Size());
		}
		// horizontal guidance: tilt the thrust toward the velocity we want (toward the target,
		// slowing to a stop over it); only a small trim in the terminal phase
		const FVector2D VH(V.X, V.Y);
		const FVector2D WantVH = bTerminal ? (ToTarget2D * Definition->LandingPositionGain).ClampAxes(-2.0, 2.0) : (ToTarget2D * (Alt < 500.0 ? 0.1 : 0.06)).ClampAxes(-40.0, 40.0);
		const FVector2D Err = WantVH - VH;
		RcsTrim(WantVH);
		const float MaxTilt = bTerminal ? 6.f : 20.f;
		const float Tilt = FMath::Clamp((float)Err.Size() * 1.5f, 0.f, MaxTilt);
		SteerToward(UprightTilted(FVector(Err.X, Err.Y, 0.0), Tilt), Out, 1.4f);
		// vertical: stopping profile on half the available deceleration (the throttle lever needs time
		// to travel), arriving at the terminal gate slowly; then a gentle final descent
		const float G = -GetGravityCms2().Z / 100.f;
		const float Cos = FMath::Max(0.5f, (float)FVector::DotProduct(GetActorForwardVector(), FVector::UpVector));
		const float Thrust = Definition->MaxThrustN * (Power == EOdysseyPowerState::Damaged ? 0.6f : 1.f);
		const float AMax = FMath::Max(0.5f, Thrust * Cos / TotalMassKg() - G);
		const float Sink = Definition->TerminalSinkSpeedMs;
		const float WantVz = bTerminal ? -FMath::Clamp(Sink + (float)Alt * 0.1f, Sink, 5.0f)
			: -FMath::Clamp(FMath::Sqrt(2.f * 0.5f * AMax * FMath::Max(0.f, (float)Alt - 25.f)), 3.f, 260.f);
		const float NeedA = G + (WantVz - (float)V.Z) * 2.0f;
		const float Thr = FMath::Clamp(NeedA * TotalMassKg() / (Thrust * Cos), 0.f, 1.f);
		if (Thr > 0.05f && !bIgnited) Ignite(Reason);
		Out.ThrottleAbsolute = Thr;
		return;
	}
	default:
		Out.ThrottleAbsolute = 0.f;
		return;
	}
}

void AOdysseyRocket::PostIntegrate(float H)
{
	MaxAltitudeM = FMath::Max(MaxAltitudeM, GetAltitudeM());
	if (bGrounded && MainThrustN() < TotalMassKg() * RocketG0 * 0.98f)
	{
		// standing on its legs: settle upright onto the pad
		const FVector N = GroundNormal;
		FVector Dorsal = GetActorUpVector();
		Dorsal = (Dorsal - N * FVector::DotProduct(Dorsal, N)).GetSafeNormal();
		if (!Dorsal.IsNearlyZero())
		{
			const FQuat Target = FRotationMatrix::MakeFromXZ(N, Dorsal).ToQuat();
			SetActorRotation(FQuat::Slerp(GetActorQuat(), Target, 1.f - FMath::Exp(-6.f * H)), ETeleportType::TeleportPhysics);
		}
		AngularVelocity = FVector::ZeroVector;
	}
}

void AOdysseyRocket::OnTouchdown(float ImpactMs)
{
	const float Tilt = GetTiltFromVerticalDeg();
	const UOdysseyVehicleDefinition* D = Definition;
	bLandedSafely = bGearDown && ImpactMs <= D->SafeLandingSpeedMs && Tilt <= D->SafeLandingTiltDeg;
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s touchdown: %.2f m/s, tilt %.1f deg, legs %s, %.0f m from target -> %s"), *GetName(), ImpactMs, Tilt,
		bGearDown ? TEXT("down") : TEXT("UP"), FVector::Dist2D(GetActorLocation(), LandingTarget) / 100.f, bLandedSafely ? TEXT("safe") : TEXT("HARD"));
	if (!bLandedSafely)
	{
		const float Severity = FMath::Max(ImpactMs / D->SafeLandingSpeedMs, Tilt / D->SafeLandingTiltDeg) * (bGearDown ? 1.f : 2.f);
		ApplyDamage(Severity, FString::Printf(TEXT("hard landing (%.1f m/s, tilt %.0f deg)"), ImpactMs, Tilt));
	}
	if (Program == EOdysseyRocketProgram::Landing)
	{
		ShutdownMainEngine();
		Throttle = 0.f;
		LandingPhase = EOdysseyLandingPhase::Down;
		SetControlMode(EOdysseyControlAuthority::Assisted);
	}
}

// ------------------------------------------------------------------------------------------------
// presentation

void AOdysseyRocket::BuildPlaceholder()
{
	AddPart(TEXT("Body"), 1, FVector(-100, 0, 0), FRotator(90, 0, 0), FVector(3.6f, 3.6f, 20.f), RWhite);
	AddPart(TEXT("Interstage"), 1, FVector(250, 0, 0), FRotator(90, 0, 0), FVector(3.65f, 3.65f, 0.6f), RGraphite);
	AddPart(TEXT("Nose"), 3, FVector(1100, 0, 0), FRotator(-90, 0, 0), FVector(3.6f, 3.6f, 4.f), RWhite);
	AddPart(TEXT("Windows"), 0, FVector(1000, 0, 172), FRotator::ZeroRotator, FVector(1.4f, 1.6f, 0.15f), RGraphite);
	AddPart(TEXT("Band"), 1, FVector(-500, 0, 0), FRotator(90, 0, 0), FVector(3.62f, 3.62f, 0.5f), RIon);
	AddPart(TEXT("Bell"), 3, FVector(-1220, 0, 0), FRotator(-90, 0, 0), FVector(2.3f, 2.3f, 1.8f), RGraphite);
	Plume = AddPart(TEXT("Plume"), 3, FVector(-1550, 0, 0), FRotator(90, 0, 0), FVector(2.0f, 2.0f, 6.f), RPlume);
	Plume->SetCastShadow(false);
	for (int32 i = 0; i < 4; ++i)
	{
		const float A = 45.f + 90.f * i;
		const FVector Dir(0, FMath::Cos(FMath::DegreesToRadians(A)), FMath::Sin(FMath::DegreesToRadians(A)));
		Legs.Add(AddPart(*FString::Printf(TEXT("Leg%d"), i), 0, FVector(-1150, 0, 0) + Dir * 300.f, FRotator::ZeroRotator, FVector(4.6f, 0.25f, 0.25f), RGraphite));
		RcsPuffs.Add(AddPart(*FString::Printf(TEXT("Rcs%d"), i), 2, FVector(820, 0, 0) + Dir * 200.f, FRotator::ZeroRotator, FVector(0.5f), FLinearColor(0.9f, 0.95f, 1.f)));
	}
}

void AOdysseyRocket::UpdateVisuals(float Dt)
{
	const float T = MainThrustN() / FMath::Max(1.f, Definition->MaxThrustN);
	if (Plume)
	{
		Plume->SetVisibility(T > 0.01f);
		const float Flicker = 1.f + 0.05f * FMath::Sin(GetWorld()->GetTimeSeconds() * 41.f);
		Plume->SetRelativeScale3D(FVector(1.4f + 0.6f * T, 1.4f + 0.6f * T, (2.f + 8.f * T) * Flicker));
		Plume->SetRelativeLocation(FVector(-1300.f - (100.f + 400.f * T), 0, 0));
	}
	for (int32 i = 0; i < Legs.Num(); ++i)
	{
		if (!Legs[i]) continue;
		const float A = 45.f + 90.f * i;
		// deployed: splayed out 30 deg; stowed: folded along the body
		const float Splay = bGearDown ? 30.f : 4.f;
		Legs[i]->SetRelativeRotation(FRotator(0, 0, A));
		Legs[i]->AddLocalRotation(FRotator(0, -Splay, 0));
	}
	const bool bPuff = RcsActivity > 0.05f && bRCS && AreSystemsOnline();
	for (UStaticMeshComponent* P : RcsPuffs)
	{
		if (P) P->SetVisibility(bPuff && FMath::Frac(GetWorld()->GetTimeSeconds() * 9.f) > 0.4f);
	}
}

void AOdysseyRocket::AddHUDLines(FOdysseyHUDData& Out) const
{
	const UOdysseyVehicleDefinition* D = Definition;
	// heading from the dorsal axis (the nose points at the sky while upright)
	const FVector Dorsal = GetActorUpVector();
	const FVector Ref = FMath::Abs(GetActorForwardVector().Z) > 0.7f ? Dorsal : GetActorForwardVector();
	float Hdg = FMath::RadiansToDegrees(FMath::Atan2(Ref.Y, Ref.X));
	if (Hdg < 0.f) Hdg += 360.f;
	Out.HeadingDeg = Hdg;
	Out.AltitudeM = GetAltitudeM();
	const float Tilt = GetTiltFromVerticalDeg();
	const FString ProgramName = Authority->Get() != EOdysseyControlAuthority::Autopilot ? TEXT("—")
		: Program == EOdysseyRocketProgram::Ascent ? TEXT("ASCENT")
		: Program == EOdysseyRocketProgram::Hold ? TEXT("HOLD")
		: Program == EOdysseyRocketProgram::Landing ? (LandingPhase == EOdysseyLandingPhase::Deorbit ? TEXT("LANDING · DEORBIT")
			: LandingPhase == EOdysseyLandingPhase::Flip ? TEXT("LANDING · FLIP") : LandingPhase == EOdysseyLandingPhase::Terminal ? TEXT("LANDING · TERMINAL") : TEXT("LANDING · DESCENT"))
		: TEXT("—");
	Out.Lines.Add(FString::Printf(TEXT("VEL %.0f m/s   VS %+.0f   HS %.0f"), Out.SpeedMs, Out.VerticalSpeedMs, Out.HorizontalSpeedMs));
	Out.Lines.Add(FString::Printf(TEXT("ALT %.0f m%s   TILT %.0f°   HDG %03d"), Out.AltitudeM, IsInSpace() ? TEXT("  · SPACE") : TEXT(""), Tilt, FMath::RoundToInt(Hdg) % 360));
	Out.Lines.Add(FString::Printf(TEXT("THR %d%%   PROPELLANT %d%%   MASS %.1f t"), FMath::RoundToInt(Throttle * 100.f), FMath::RoundToInt(Fuel * 100.f), TotalMassKg() / 1000.f));
	Out.Lines.Add(FString::Printf(TEXT("SYSTEMS %s   MAIN ENGINE %s   RCS %s   LEGS %s"), AreSystemsOnline() ? TEXT("ONLINE") : Power == EOdysseyPowerState::Starting ? TEXT("SELF-TEST") : TEXT("OFF"),
		bIgnited ? TEXT("BURNING") : TEXT("SAFE"), bRCS ? TEXT("ON") : TEXT("OFF"), bGearDown ? TEXT("DOWN") : TEXT("UP")));
	Out.Lines.Add(FString::Printf(TEXT("AUTOPILOT %s"), *ProgramName));
	if (!bGrounded && !IsInSpace() && Velocity.Z > 0.f)
	{
		const double Arrive = PredictCoastVzAtM(D->SpaceAltitudeM);
		Out.Lines.Add(Arrive > 0.0 ? FString::Printf(TEXT("COAST → SPACE AT %.0f m/s"), Arrive) : FString::Printf(TEXT("COAST APEX %.0f m"), PredictCoastApexM()));
	}
	else if (IsInSpace())
	{
		Out.Lines.Add(FString::Printf(TEXT("ORBIT BAND %.0f–%.0f km%s"), D->SpaceAltitudeM / 1000.0, GetSpaceCeilingM() / 1000.0, bStationKeeping ? TEXT("   STATION KEEPING") : TEXT("")));
	}
	const FVector To = LandingTarget - GetActorLocation();
	float Bearing = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
	if (Bearing < 0.f) Bearing += 360.f;
	Out.Lines.Add(FString::Printf(TEXT("TARGET %03d° %.1f km   ALIGN %s"), FMath::RoundToInt(Bearing) % 360, To.Size2D() / 100000.f,
		Tilt <= D->SafeLandingTiltDeg && FMath::Abs(Out.VerticalSpeedMs) <= D->SafeLandingSpeedMs * 2.0 ? TEXT("GOOD") : TEXT("CORRECT")));
	if (!bGrounded && Out.AltitudeM < 2000.0 && Out.VerticalSpeedMs < -80.0) Out.Warnings.Add(TEXT("HIGH DESCENT RATE"));
	if (!bGrounded && Out.AltitudeM < 300.0 && !bGearDown) Out.Warnings.Add(TEXT("LEGS UP"));
	if (!bGrounded && Out.AltitudeM < 500.0 && Tilt > D->SafeLandingTiltDeg * 1.5f && Out.VerticalSpeedMs < 0.0) Out.Warnings.Add(TEXT("TILT"));
	if (bGrounded && !AreSystemsOnline() && Power != EOdysseyPowerState::Starting) Out.Warnings.Add(TEXT("SYSTEMS OFF — switch on SYS"));
}

#undef LOCTEXT_NAMESPACE

bool AOdysseyRocket::GetPilotFrame(FQuat& OutFrame) const
{
	// pilot looks along the dorsal axis (+Z) with the nose (+X) overhead
	OutFrame = GetActorQuat() * FRotationMatrix::MakeFromXZ(FVector(0, 0, 1), FVector(1, 0, 0)).ToQuat();
	return true;
}
