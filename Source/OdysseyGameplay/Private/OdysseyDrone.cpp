#include "OdysseyDrone.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "OdysseyMotionAuthority.h"
#include "OdysseyVehicleDefinition.h"

namespace
{
	const FLinearColor DWhite(0.85f, 0.86f, 0.88f);
	const FLinearColor DGraphite(0.04f, 0.045f, 0.05f);
	const FLinearColor DAmber(1.f, 0.55f, 0.05f);
}

AOdysseyDrone::AOdysseyDrone()
{
	Definition->ApplyDefaults(EOdysseyControlContext::Drone);
	Hull->SetBoxExtent(FVector(40, 40, 12));
	bHasSeat = false;
	bStabilize = true;
}

FOdysseyControlCapabilities AOdysseyDrone::GetControlCapabilities() const
{
	FOdysseyControlCapabilities C = Super::GetControlCapabilities();
	C.bMove = true;
	C.bTranslation = true;
	C.bAutopilot = true;
	C.bCanExit = true;
	return C;
}

bool AOdysseyDrone::ReturnToOrigin()
{
	bReturning = true;
	FText Reason;
	if (!IsEngineRunning()) StartEngine(Reason);
	return SetControlMode(EOdysseyControlAuthority::Autopilot);
}

bool AOdysseyDrone::HandleAction(EOdysseyControlAction Action)
{
	if (Action == EOdysseyControlAction::ReturnToOrigin)
	{
		return ReturnToOrigin();
	}
	return Super::HandleAction(Action);
}

void AOdysseyDrone::OnReleasedByPlayer(AController* By)
{
	Super::OnReleasedByPlayer(By);
	// a drone left in the air comes home by itself
	if (!bGrounded)
	{
		ReturnToOrigin();
	}
}

FVector AOdysseyDrone::DesiredVelocityMs(const FOdysseyVehicleControls& C) const
{
	const UOdysseyVehicleDefinition* D = Definition;
	const FRotator Yaw(0, GetActorRotation().Yaw, 0);
	const FVector Horizontal = Yaw.RotateVector(FVector(C.Forward, C.Strafe, 0)).GetClampedToMaxSize(1.f) * D->MaxSpeedMs;
	return Horizontal + FVector(0, 0, C.Lift * D->MaxClimbMs);
}

void AOdysseyDrone::ComputeAutopilot(float H, FOdysseyVehicleControls& Out)
{
	if (!bReturning)
	{
		return;  // autopilot without a task = hover hold
	}
	const FVector To = (GetHomeLocation() - GetActorLocation()) / 100.f;
	const double Cruise = (GetHomeLocation().Z - GetActorLocation().Z) / 100.0 + 6.0;   // fly home 6 m above home height
	const double Dist = FVector2D(To.X, To.Y).Size();
	const FVector Local = FRotator(0, GetActorRotation().Yaw, 0).UnrotateVector(FVector(To.X, To.Y, 0)).GetSafeNormal();
	const float Speed = FMath::Clamp((float)Dist * 0.25f, 0.f, 1.f);
	if (Dist > 1.0)
	{
		Out.Forward = Local.X * Speed;
		Out.Strafe = Local.Y * Speed;
		Out.Lift = FMath::Clamp((float)Cruise * 0.5f, -1.f, 1.f);
	}
	else
	{
		Out.Lift = -0.6f;  // over home: descend and land
		if (bGrounded)
		{
			bReturning = false;
			StopEngine();
			SetControlMode(EOdysseyControlAuthority::None);
			UE_LOG(LogOdysseyGameplay, Log, TEXT("%s returned home and landed"), *GetName());
		}
	}
}

void AOdysseyDrone::ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out)
{
	const UOdysseyVehicleDefinition* D = Definition;
	const float M = TotalMassKg();
	const bool bRunning = IsEngineRunning() || Power == EOdysseyPowerState::Damaged;
	Out.bOverrideRates = true;
	AngularVelocity = FVector(0, 0, C.Yaw * D->RotationRateDeg.Y);
	if (!bRunning)
	{
		LastAccelMs2 = FVector::ZeroVector;
		if (bGrounded) AngularVelocity = FVector::ZeroVector;
		return;  // rotors stopped: it falls (gravity) or sits
	}
	// rotors keep it airborne: cancel gravity, then accelerate toward the commanded velocity
	Throttle = FMath::Clamp(0.5f + C.Lift * 0.4f, 0.f, 1.f);
	const FVector V = Velocity / 100.f;
	FVector Want = DesiredVelocityMs(C);
	if (Operator.IsValid() && FVector::Dist(Operator->GetActorLocation(), GetActorLocation()) / 100.f > D->RemoteRangeM)
	{
		Want = (Operator->GetActorLocation() - GetActorLocation()).GetSafeNormal() * D->MaxSpeedMs * 0.5f;  // range limit: drift back
	}
	FVector A = (Want - V) * 2.5f;
	A = A.GetClampedToMaxSize(D->AccelerationMs2);
	if (bGrounded && Want.Z <= 0.1f && Want.Size2D() < 0.1f)
	{
		A = FVector::ZeroVector;
	}
	LastAccelMs2 = A;
	const FVector Hover = -GetGravityCms2() / 100.f;
	Out.ForceN = (A + Hover) * M;
}

void AOdysseyDrone::BuildPlaceholder()
{
	AddPart(TEXT("Core"), 0, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.5f, 0.5f, 0.16f), DWhite);
	AddPart(TEXT("Sensor"), 2, FVector(28, 0, -8), FRotator::ZeroRotator, FVector(0.16f), DGraphite);
	AddPart(TEXT("Beacon"), 2, FVector(0, 0, 10), FRotator::ZeroRotator, FVector(0.07f), DAmber);
	for (int32 i = 0; i < 4; ++i)
	{
		const float A = 45.f + 90.f * i;
		const FVector Dir = FRotator(0, A, 0).Vector();
		AddPart(*FString::Printf(TEXT("Arm%d"), i), 0, Dir * 30.f, FRotator(0, A, 0), FVector(0.6f, 0.05f, 0.04f), DGraphite);
		Rotors.Add(AddPart(*FString::Printf(TEXT("Rotor%d"), i), 1, Dir * 55.f + FVector(0, 0, 6), FRotator::ZeroRotator, FVector(0.42f, 0.42f, 0.01f), FLinearColor(0.3f, 0.32f, 0.35f)));
	}
}

void AOdysseyDrone::UpdateVisuals(float Dt)
{
	RotorAngle += (IsEngineRunning() ? 3000.f : 0.f) * Dt;
	for (UStaticMeshComponent* R : Rotors)
	{
		if (R) R->SetRelativeRotation(FRotator(0, RotorAngle, 0));
	}
	// body tilts into the acceleration (visual only; the simulation is velocity-commanded)
	const FVector LocalA = FRotator(0, GetActorRotation().Yaw, 0).UnrotateVector(LastAccelMs2);
	const float MaxTilt = Definition->MaxTiltDeg;
	Visual->SetRelativeRotation(FRotator(FMath::Clamp(-LocalA.X * 4.f, -MaxTilt, MaxTilt), 0, FMath::Clamp(LocalA.Y * 4.f, -MaxTilt, MaxTilt)));
}

void AOdysseyDrone::AddHUDLines(FOdysseyHUDData& Out) const
{
	Out.Lines.Add(FString::Printf(TEXT("SPEED %.1f m/s   ALT %.1f m"), Out.SpeedMs, Out.AltitudeM));
	Out.Lines.Add(FString::Printf(TEXT("BATTERY %d%%   %s"), FMath::RoundToInt(Fuel * 100.f), bReturning ? TEXT("RETURNING HOME") : bStabilize ? TEXT("HOVER HOLD") : TEXT("MANUAL")));
	if (Operator.IsValid())
	{
		const float Range = FVector::Dist(Operator->GetActorLocation(), GetActorLocation()) / 100.f;
		Out.Lines.Add(FString::Printf(TEXT("LINK %.0f / %.0f m"), Range, Definition->RemoteRangeM));
		if (Range > Definition->RemoteRangeM * 0.85f) Out.Warnings.Add(TEXT("SIGNAL WEAK — RANGE LIMIT"));
	}
	if (!IsEngineRunning() && Power != EOdysseyPowerState::Starting) Out.Warnings.Add(TEXT("MOTORS OFF — press I / MOTORS"));
}
