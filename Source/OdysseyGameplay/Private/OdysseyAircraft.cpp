#include "OdysseyAircraft.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "OdysseyMotionAuthority.h"
#include "OdysseyVehicleDefinition.h"

#define LOCTEXT_NAMESPACE "OdysseyAircraft"

namespace
{
	const FLinearColor AirWhite(0.86f, 0.88f, 0.9f);
	const FLinearColor AirGraphite(0.045f, 0.05f, 0.06f);
	const FLinearColor AirIon(0.12f, 0.42f, 0.95f);
	const FLinearColor AirRed(0.8f, 0.05f, 0.04f);
	const FLinearColor AirGreen(0.05f, 0.7f, 0.2f);
	constexpr float G0 = 9.81f;
	constexpr float SeaLevelRho = 1.225f;
}

AOdysseyAircraft::AOdysseyAircraft()
{
	Definition->ApplyDefaults(EOdysseyControlContext::Aircraft);
	Hull->SetBoxExtent(FVector(390, 75, 70));
	SeatOffset = FVector(90, 0, 30);
	BoardingOffset = FVector(60, -180, -40);
	ExitOffsets = {FVector(60, -260, 0), FVector(60, 260, 0), FVector(-520, 0, 0)};
	BoardingRange = 420.f;
}

void AOdysseyAircraft::BeginPlay()
{
	Super::BeginPlay();
	Authority->OnAuthorityChanged.AddDynamic(this, &AOdysseyAircraft::HandleAuthority);
}

void AOdysseyAircraft::HandleAuthority(EOdysseyControlAuthority Previous, EOdysseyControlAuthority Current)
{
	if (Current == EOdysseyControlAuthority::Autopilot)
	{
		HoldAltitudeZ = GetActorLocation().Z;
		HoldHeading = GetActorRotation().Yaw;
		AutopilotSpeedMs = FMath::Max(40.f, GetAirspeedMs());
	}
}

FOdysseyControlCapabilities AOdysseyAircraft::GetControlCapabilities() const
{
	FOdysseyControlCapabilities C = Super::GetControlCapabilities();
	C.bAttitude = true;
	C.bGear = true;
	C.bFlaps = true;
	C.bLights = true;
	C.bAutopilot = true;
	C.bLookControlsAttitude = false;  // mouse = look / camera by default; Settings > Controls can map it to flight
	return C;
}

bool AOdysseyAircraft::CanRelease(FText& OutReason) const
{
	if (!Super::CanRelease(OutReason))
	{
		return false;
	}
	if (IsEngineRunning() && GetAirspeedMs() > 0.5f)
	{
		OutReason = LOCTEXT("ExitRolling", "Stop and shut down the engine before exiting");
		return false;
	}
	return true;
}

FVector AOdysseyAircraft::MaxRatesRPY() const
{
	const FVector R = Definition->RotationRateDeg;
	return FVector(R.Z, R.X, R.Y);
}

void AOdysseyAircraft::ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out)
{
	const UOdysseyVehicleDefinition* D = Definition;
	const float M = TotalMassKg();
	const FVector V = Velocity / 100.f;          // m/s
	const float Speed = V.Size();
	const FVector X = GetActorForwardVector();
	const FVector Y = GetActorRightVector();
	const FVector Z = GetActorUpVector();
	const float Alt = FMath::Max(0.f, (GetActorLocation().Z - ReferenceGroundZ) / 100.f);
	const float Rho = SeaLevelRho * FMath::Exp(-Alt / 8500.f);
	const float Q = 0.5f * Rho * Speed * Speed;
	const float QRef = 0.5f * SeaLevelRho * D->ControlRefSpeedMs * D->ControlRefSpeedMs;
	const float Authority01 = FMath::Clamp(Q / QRef, 0.f, 1.f);

	FVector Force = FVector::ZeroVector;
	AoADeg = 0.f;
	SideslipDeg = 0.f;
	bStalled = false;
	if (Speed > 1.f)
	{
		const FVector Vb = WorldToBody(V);
		const float Alpha = FMath::Atan2(-Vb.Z, Vb.X);
		const float Beta = FMath::Atan2(Vb.Y, FMath::Max(0.1f, (float)Vb.X));
		AoADeg = FMath::RadiansToDegrees(Alpha);
		SideslipDeg = FMath::RadiansToDegrees(Beta);
		const float Stall = FMath::DegreesToRadians(D->StallAoADeg);
		const float FlapCL = Flaps * D->FlapCLPerStep;
		float CL = D->ZeroLiftCL + D->LiftSlope * Alpha + FlapCL;
		if (Alpha > Stall)
		{
			const float CLMax = D->ZeroLiftCL + D->LiftSlope * Stall + FlapCL;
			CL = CLMax * FMath::Max(0.35f, 1.f - (Alpha - Stall) / FMath::DegreesToRadians(15.f));
			bStalled = !bGrounded;
		}
		else if (Alpha < -Stall * 0.8f)
		{
			const float CLMin = D->ZeroLiftCL - D->LiftSlope * Stall * 0.8f;
			CL = CLMin * FMath::Max(0.35f, 1.f - (-Stall * 0.8f - Alpha) / FMath::DegreesToRadians(15.f));
		}
		const FVector VHat = V / Speed;
		const FVector LiftDir = FVector::CrossProduct(VHat, Y).GetSafeNormal();
		const float CD = D->ParasiteDragCD + D->InducedDragK * CL * CL + Flaps * D->FlapCDPerStep + (bGearDown ? D->GearDragCD : 0.f) + (bStalled ? 0.08f : 0.f);
		Force += LiftDir * (Q * D->WingAreaM2 * CL);
		Force -= VHat * (Q * D->WingAreaM2 * CD);
		Force -= Y * (Q * D->WingAreaM2 * 0.9f * Beta);   // fuselage side force (sideslip damping)
	}

	// propeller
	const bool bRunning = IsEngineRunning() || Power == EOdysseyPowerState::Damaged;
	if (bRunning)
	{
		const float Perf = Power == EOdysseyPowerState::Damaged ? 0.5f : 1.f;
		const float Fade = FMath::Clamp(1.f - Speed / (D->MaxSpeedMs * 1.15f), 0.f, 1.f);
		Force += X * (Throttle * D->MaxThrustN * Perf * (0.35f + 0.65f * Fade));
	}

	// rotation: commanded rates scale with control authority (dynamic pressure)
	const FVector Max = MaxRatesRPY();
	const float Ctl = FMath::Max(0.12f, Authority01);
	FVector Rates(C.Roll * Max.X * Ctl, C.Pitch * Max.Y * Ctl, C.Yaw * Max.Z * Ctl);
	if (!bGrounded && Speed > 5.f)
	{
		// weathervane: the nose follows the flight path; stalled -> nose drops
		Rates.Y -= AoADeg * D->StabilityPerSecond * Authority01 * (bStalled ? 2.f : 1.f);
		Rates.Z += SideslipDeg * D->StabilityPerSecond * Authority01;
		// coordinated-turn yaw so banked flight turns smoothly
		const float Bank = FMath::DegreesToRadians(GetActorRotation().Roll);
		Rates.Z += FMath::RadiansToDegrees(G0 * FMath::Tan(FMath::Clamp(Bank, -1.2f, 1.2f)) / FMath::Max(15.f, Speed)) * 0.5f;
	}

	if (bGrounded)
	{
		// ground roll: wheel brakes, rolling resistance, no sideways slip, nosewheel steering
		const float VLong = FVector::DotProduct(V, X);
		const float VLat = FVector::DotProduct(V, Y);
		float ALong = -FMath::Sign(VLong) * FMath::Min(D->RollingResistance, FMath::Abs(VLong) / H);
		const float Brake = FMath::Max(C.Brake, bParkingBrake ? 1.f : 0.f);
		if (Brake > 0.f) ALong -= FMath::Sign(VLong) * FMath::Min(D->BrakeDecelMs2 * Brake, FMath::Abs(VLong) / H);
		const float ALat = -VLat * FMath::Min(D->LateralGrip, 1.f / H);
		Force += (X * ALong + Y * ALat) * M;
		SteerAngle = FMath::FInterpTo(SteerAngle, FMath::Clamp(C.Yaw + C.Steer, -1.f, 1.f) * D->MaxSteerDeg * FMath::Clamp(1.f - Speed / 40.f, 0.2f, 1.f), H, 5.f);
		Rates.Z = FMath::RadiansToDegrees(VLong / D->WheelBaseM * FMath::Tan(FMath::DegreesToRadians(SteerAngle)));
		Rates.X = 0.f;
		// rotation (nose-up) only with enough elevator authority
		Rates.Y = FMath::Max(0.f, C.Pitch) * Max.Y * Authority01;
	}
	Out.ForceN = Force;
	Out.DesiredRatesDeg = Rates;
	Out.AngularResponse = D->AngularResponse;
}

void AOdysseyAircraft::ApplyAssist(float H, FOdysseyVehicleControls& InOut)
{
	if (bGrounded)
	{
		return;
	}
	const FOdysseyAssistSettings& A = Definition->AssistSettings;
	const FRotator R = GetActorRotation();
	// bank envelope + wing leveller when the stick is released
	if (FMath::Abs(R.Roll) > A.MaxBankDeg && FMath::Sign(InOut.Roll) == FMath::Sign(R.Roll))
	{
		InOut.Roll = 0.f;
	}
	if (FMath::Abs(InOut.Roll) < 0.1f && A.bAutoLevel)
	{
		InOut.Roll = FMath::Clamp(-R.Roll / 25.f, -0.8f, 0.8f) * A.Strength * 1.6f;
	}
	if (FMath::Abs(R.Pitch) > A.MaxPitchDeg && FMath::Sign(InOut.Pitch) == FMath::Sign(R.Pitch))
	{
		InOut.Pitch = 0.f;
	}
	// stall protection: push the nose down near the critical AoA
	if (AoADeg > Definition->StallAoADeg - 2.f)
	{
		InOut.Pitch = FMath::Min(InOut.Pitch, -0.4f);
	}
}

void AOdysseyAircraft::ComputeAutopilot(float H, FOdysseyVehicleControls& Out)
{
	if (bGrounded)
	{
		Out.Brake = 1.f;
		return;
	}
	const FRotator R = GetActorRotation();
	// heading hold -> bank (max 25 deg) -> roll
	const float HeadingErr = FRotator::NormalizeAxis(HoldHeading - R.Yaw);
	const float WantBank = FMath::Clamp(HeadingErr * 0.8f, -25.f, 25.f);
	Out.Roll = FMath::Clamp((WantBank - R.Roll) / 20.f, -1.f, 1.f);
	// altitude hold -> vertical speed -> pitch
	const float WantVs = FMath::Clamp((HoldAltitudeZ - GetActorLocation().Z) / 100.f * 0.15f, -6.f, 6.f);
	const float Vs = Velocity.Z / 100.f;
	const float WantPitch = FMath::Clamp(2.f + (WantVs - Vs) * 1.5f, -10.f, 12.f);
	Out.Pitch = FMath::Clamp((WantPitch - R.Pitch) / 10.f, -1.f, 1.f);
	// speed hold -> throttle
	Out.bThrottleAbsolute = true;
	Out.ThrottleAbsolute = FMath::Clamp(0.55f + (AutopilotSpeedMs - GetAirspeedMs()) * 0.05f, 0.f, 1.f);
}

void AOdysseyAircraft::PostIntegrate(float H)
{
	if (!bGrounded)
	{
		return;
	}
	// on the gear: roll follows the runway; pitch never below the ground attitude (nose gear),
	// at most 14 deg above it (tail strike)
	const FVector N = GroundNormal;
	FVector Fwd = GetActorForwardVector();
	Fwd = (Fwd - N * FVector::DotProduct(Fwd, N)).GetSafeNormal();
	const FRotator Ground = FRotationMatrix::MakeFromXZ(Fwd, N).Rotator();
	FRotator R = GetActorRotation();
	R.Roll = FMath::FInterpTo(R.Roll, Ground.Roll, H, 12.f);
	if (R.Pitch < Ground.Pitch)
	{
		R.Pitch = Ground.Pitch;
		AngularVelocity.Y = FMath::Max(0.f, AngularVelocity.Y);
	}
	R.Pitch = FMath::Min(R.Pitch, Ground.Pitch + 14.f);
	SetActorRotation(R, ETeleportType::TeleportPhysics);
}

void AOdysseyAircraft::OnTouchdown(float ImpactMs)
{
	if (!bGearDown)
	{
		ApplyDamage(2.f, TEXT("landed with the gear up"));
	}
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s touchdown %.2f m/s (airspeed %.1f m/s)"), *GetName(), ImpactMs, GetAirspeedMs());
}

void AOdysseyAircraft::BuildPlaceholder()
{
	AddPart(TEXT("Fuselage"), 1, FVector(0, 0, 0), FRotator(90, 0, 0), FVector(1.25f, 1.25f, 7.4f), AirWhite);
	AddPart(TEXT("Nose"), 3, FVector(405, 0, 0), FRotator(-90, 0, 0), FVector(1.2f, 1.2f, 0.9f), AirWhite);
	AddPart(TEXT("Tailcone"), 3, FVector(-430, 0, 20), FRotator(90, 0, 0), FVector(0.9f, 0.9f, 1.4f), AirWhite);
	AddPart(TEXT("Canopy"), 2, FVector(110, 0, 55), FRotator::ZeroRotator, FVector(2.2f, 1.05f, 0.9f), AirGraphite);
	AddPart(TEXT("Wing"), 0, FVector(40, 0, 55), FRotator::ZeroRotator, FVector(1.6f, 11.2f, 0.16f), AirWhite);
	AddPart(TEXT("WingStripe"), 0, FVector(-10, 0, 64), FRotator::ZeroRotator, FVector(0.3f, 11.2f, 0.02f), AirIon);
	AileronL = AddPart(TEXT("AileronL"), 0, FVector(-55, -440, 55), FRotator::ZeroRotator, FVector(0.35f, 2.4f, 0.08f), AirIon);
	AileronR = AddPart(TEXT("AileronR"), 0, FVector(-55, 440, 55), FRotator::ZeroRotator, FVector(0.35f, 2.4f, 0.08f), AirIon);
	FlapParts.Add(AddPart(TEXT("FlapL"), 0, FVector(-55, -170, 50), FRotator::ZeroRotator, FVector(0.35f, 2.6f, 0.08f), AirGraphite));
	FlapParts.Add(AddPart(TEXT("FlapR"), 0, FVector(-55, 170, 50), FRotator::ZeroRotator, FVector(0.35f, 2.6f, 0.08f), AirGraphite));
	AddPart(TEXT("Stab"), 0, FVector(-470, 0, 40), FRotator::ZeroRotator, FVector(0.9f, 3.8f, 0.1f), AirWhite);
	Elevator = AddPart(TEXT("Elevator"), 0, FVector(-530, 0, 40), FRotator::ZeroRotator, FVector(0.3f, 3.6f, 0.07f), AirIon);
	AddPart(TEXT("Fin"), 0, FVector(-470, 0, 140), FRotator::ZeroRotator, FVector(1.0f, 0.1f, 1.8f), AirWhite);
	Rudder = AddPart(TEXT("Rudder"), 0, FVector(-535, 0, 140), FRotator::ZeroRotator, FVector(0.3f, 0.08f, 1.7f), AirIon);
	Prop = AddPart(TEXT("Prop"), 0, FVector(455, 0, 0), FRotator::ZeroRotator, FVector(0.08f, 2.1f, 0.18f), AirGraphite);
	AddPart(TEXT("NavL"), 2, FVector(40, -562, 55), FRotator::ZeroRotator, FVector(0.12f), AirRed);
	AddPart(TEXT("NavR"), 2, FVector(40, 562, 55), FRotator::ZeroRotator, FVector(0.12f), AirGreen);
	// tricycle gear: nose + two mains (struts + wheels)
	const FVector Gear[3] = {FVector(300, 0, -50), FVector(-20, -150, -50), FVector(-20, 150, -50)};
	for (int32 i = 0; i < 3; ++i)
	{
		GearParts.Add(AddPart(*FString::Printf(TEXT("Strut%d"), i), 1, Gear[i] + FVector(0, 0, 20), FRotator::ZeroRotator, FVector(0.1f, 0.1f, 0.6f), AirGraphite));
		GearParts.Add(AddPart(*FString::Printf(TEXT("Tyre%d"), i), 1, Gear[i] - FVector(0, 0, 18), FRotator(0, 0, 90), FVector(0.55f, 0.55f, 0.22f), FLinearColor(0.02f, 0.02f, 0.02f)));
	}
}

void AOdysseyAircraft::UpdateVisuals(float Dt)
{
	const bool bRunning = IsEngineRunning() || Power == EOdysseyPowerState::Damaged || Power == EOdysseyPowerState::Starting;
	PropAngle += (bRunning ? (Power == EOdysseyPowerState::Starting ? 300.f : 900.f + 2400.f * Throttle) : 0.f) * Dt;
	if (Prop) Prop->SetRelativeRotation(FRotator(0, 0, PropAngle));
	for (UStaticMeshComponent* P : GearParts)
	{
		if (P) P->SetVisibility(bGearDown);
	}
	if (AileronL) AileronL->SetRelativeRotation(FRotator(Applied.Roll * 18.f, 0, 0));
	if (AileronR) AileronR->SetRelativeRotation(FRotator(-Applied.Roll * 18.f, 0, 0));
	if (Elevator) Elevator->SetRelativeRotation(FRotator(Applied.Pitch * 20.f, 0, 0));
	if (Rudder) Rudder->SetRelativeRotation(FRotator(0, -Applied.Yaw * 22.f, 0));
	for (UStaticMeshComponent* F : FlapParts)
	{
		if (F) F->SetRelativeRotation(FRotator(-12.f * Flaps, 0, 0));
	}
}

void AOdysseyAircraft::AddHUDLines(FOdysseyHUDData& Out) const
{
	Out.Lines.Add(FString::Printf(TEXT("AIRSPEED %d kt"), FMath::RoundToInt(GetAirspeedMs() * 1.944f)));
	Out.Lines.Add(FString::Printf(TEXT("ALT %d m   VS %+.1f m/s"), FMath::RoundToInt(Out.AltitudeM), Out.VerticalSpeedMs));
	Out.Lines.Add(FString::Printf(TEXT("HDG %03d   AOA %.0f°"), FMath::RoundToInt(Out.HeadingDeg) % 360, AoADeg));
	Out.Lines.Add(FString::Printf(TEXT("THR %d%%   GEAR %s   FLAPS %d"), FMath::RoundToInt(Throttle * 100.f), bGearDown ? TEXT("DOWN") : TEXT("UP"), Flaps));
	if (bGrounded && GetAirspeedMs() >= Definition->RotateSpeedMs) Out.Lines.Add(TEXT("ROTATE"));
	if (bStalled) Out.Warnings.Add(TEXT("STALL — NOSE DOWN, ADD POWER"));
	else if (!bGrounded && GetAirspeedMs() < Definition->RotateSpeedMs) Out.Warnings.Add(TEXT("LOW AIRSPEED"));
	if (!bGrounded && !bGearDown && AltitudeAGLm < 60.0 && Velocity.Z < 0.f) Out.Warnings.Add(TEXT("GEAR UP — TOO LOW"));
	if (!bGrounded && AltitudeAGLm < 30.0 && Velocity.Z < -600.f) Out.Warnings.Add(TEXT("SINK RATE"));
	if (!IsEngineRunning() && Power != EOdysseyPowerState::Starting && Power != EOdysseyPowerState::Damaged) Out.Warnings.Add(TEXT("ENGINE OFF — press I / ENGINE"));
}

#undef LOCTEXT_NAMESPACE
