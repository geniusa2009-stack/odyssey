#include "OdysseyRover.h"

#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "OdysseyMotionAuthority.h"
#include "OdysseyVehicleDefinition.h"

namespace
{
	const FLinearColor RoverWhite(0.82f, 0.84f, 0.86f);
	const FLinearColor RoverGraphite(0.05f, 0.055f, 0.065f);
	const FLinearColor RoverIon(0.15f, 0.45f, 0.95f);
	const FLinearColor Tyre(0.02f, 0.02f, 0.022f);
}

AOdysseyRover::AOdysseyRover()
{
	Definition->ApplyDefaults(EOdysseyControlContext::Rover);
	Hull->SetBoxExtent(FVector(215, 115, 42));
	SeatOffset = FVector(25, -45, 40);
	BoardingOffset = FVector(10, -150, 0);
	ExitOffsets = {FVector(10, -260, 20), FVector(10, 260, 20), FVector(-340, 0, 20)};
}

FOdysseyControlCapabilities AOdysseyRover::GetControlCapabilities() const
{
	FOdysseyControlCapabilities C = Super::GetControlCapabilities();
	C.bMove = true;
	C.bLights = true;
	C.bAutopilot = true;
	return C;
}

float AOdysseyRover::GetForwardSpeedMs() const
{
	return FVector::DotProduct(Velocity, GetActorForwardVector()) / 100.f;
}

void AOdysseyRover::ApplyAssist(float H, FOdysseyVehicleControls& InOut)
{
	// Speed-sensitive steering: full lock at walking pace, about half at top speed.
	const float Speed = FMath::Abs(GetForwardSpeedMs());
	InOut.Steer *= 1.f / (1.f + 0.06f * Speed);
}

void AOdysseyRover::ComputeAutopilot(float H, FOdysseyVehicleControls& Out)
{
	if (!Route.IsValidIndex(RouteIndex) || !IsEngineRunning())
	{
		Out.Brake = 1.f;
		return;
	}
	const FVector To = Route[RouteIndex] - GetActorLocation();
	if (To.Size2D() < 400.f)
	{
		++RouteIndex;
		return;
	}
	const FVector Local = WorldToBody(To.GetSafeNormal2D());
	const float Bearing = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	Out.Steer = FMath::Clamp(Bearing / 25.f, -1.f, 1.f);
	const bool bLast = RouteIndex == Route.Num() - 1;
	const float Target = bLast ? FMath::Min(RouteSpeedMs, To.Size2D() / 100.f * 0.4f) : RouteSpeedMs;
	const float V = GetForwardSpeedMs();
	Out.Forward = FMath::Clamp((Target - V) * 0.6f, -1.f, 1.f);
	if (V > Target + 1.f) Out.Brake = 0.6f;
}

void AOdysseyRover::ComputeForces(float H, const FOdysseyVehicleControls& C, FOdysseyVehicleForces& Out)
{
	const UOdysseyVehicleDefinition* D = Definition;
	const float M = TotalMassKg();
	const FVector Fwd = GetActorForwardVector();
	const FVector Right = GetActorRightVector();
	const float VLong = FVector::DotProduct(Velocity, Fwd) / 100.f;
	const float VLat = FVector::DotProduct(Velocity, Right) / 100.f;
	Out.bOverrideRates = true;
	FVector AccelMs2 = FVector::ZeroVector;
	if (bGrounded)
	{
		float Drive = C.Forward;
		if (bReverse && Drive > 0.f) Drive = -Drive;
		const bool bCanDrive = IsEngineRunning() || Power == EOdysseyPowerState::Damaged;
		float ALong = 0.f;
		if (bCanDrive && !bParkingBrake && FMath::Abs(Drive) > 0.01f)
		{
			const float Max = Drive > 0.f ? D->MaxSpeedMs : D->MaxSpeedMs * 0.4f;
			const float Perf = Power == EOdysseyPowerState::Damaged ? 0.5f : 1.f;
			// pressing against the motion brakes first (W while rolling back, S while rolling forward)
			if (FMath::Sign(Drive) != FMath::Sign(VLong) && FMath::Abs(VLong) > 0.3f)
			{
				ALong -= FMath::Sign(VLong) * FMath::Min(D->BrakeDecelMs2 * FMath::Abs(Drive), FMath::Abs(VLong) / H);
			}
			else if (FMath::Abs(VLong) < Max)
			{
				ALong += Drive * FMath::Min(D->AccelerationMs2 * Perf, D->MaxThrustN * Perf / M);
			}
		}
		const float BrakeInput = FMath::Max(C.Brake, bParkingBrake || !bCanDrive ? 1.f : 0.f);
		if (BrakeInput > 0.f)
		{
			ALong -= FMath::Sign(VLong) * FMath::Min(D->BrakeDecelMs2 * BrakeInput, FMath::Abs(VLong) / H);
		}
		ALong -= FMath::Sign(VLong) * FMath::Min(D->RollingResistance, FMath::Abs(VLong) / H);
		const float ALat = -VLat * FMath::Min(D->LateralGrip, 1.f / H);
		AccelMs2 = Fwd * ALong + Right * ALat;
		// a parked rover holds on slopes: cancel the along-slope component of gravity
		if (BrakeInput >= 0.99f && FMath::Abs(VLong) < 0.5f)
		{
			const FVector G = GetGravityCms2() / 100.f;
			AccelMs2 -= (G - GroundNormal * FVector::DotProduct(G, GroundNormal));
		}
		// kinematic steering
		SteerAngle = FMath::FInterpTo(SteerAngle, C.Steer * D->MaxSteerDeg, H, 6.f);
		const float YawRate = FMath::RadiansToDegrees(VLong / D->WheelBaseM * FMath::Tan(FMath::DegreesToRadians(SteerAngle)));
		AngularVelocity = FVector(0.f, 0.f, YawRate);
	}
	else
	{
		AngularVelocity *= FMath::Exp(-0.5f * H);
	}
	const FVector VMs = Velocity / 100.f;
	Out.ForceN = AccelMs2 * M - VMs * VMs.Size() * D->DragCoefficient;
	WheelSpin += VLong / 0.55f * H;
}

void AOdysseyRover::PostIntegrate(float H)
{
	if (bGrounded)
	{
		AlignToGround(H, GroundNormal, 10.f);
	}
}

void AOdysseyRover::BuildPlaceholder()
{
	AddPart(TEXT("Chassis"), 0, FVector(0, 0, 0), FRotator::ZeroRotator, FVector(4.3f, 2.1f, 0.55f), RoverWhite);
	AddPart(TEXT("Skid"), 0, FVector(0, 0, -32), FRotator::ZeroRotator, FVector(3.6f, 1.6f, 0.15f), RoverGraphite);
	AddPart(TEXT("Cabin"), 0, FVector(40, 0, 70), FRotator::ZeroRotator, FVector(2.0f, 1.9f, 0.95f), RoverWhite);
	AddPart(TEXT("Glass"), 0, FVector(142, 0, 78), FRotator(0, 0, 0), FVector(0.05f, 1.7f, 0.6f), RoverGraphite);
	AddPart(TEXT("Stripe"), 0, FVector(40, 0, 122), FRotator::ZeroRotator, FVector(2.02f, 1.92f, 0.08f), RoverIon);
	AddPart(TEXT("Mast"), 1, FVector(-120, 60, 120), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 1.4f), RoverGraphite);
	AddPart(TEXT("Dish"), 1, FVector(-120, 60, 195), FRotator(0, 0, 0), FVector(0.6f, 0.6f, 0.06f), RoverWhite);
	AddPart(TEXT("Bed"), 0, FVector(-150, 0, 40), FRotator::ZeroRotator, FVector(1.1f, 1.9f, 0.3f), RoverGraphite);
	BrakeLight = AddPart(TEXT("BrakeLight"), 0, FVector(-216, 0, 10), FRotator::ZeroRotator, FVector(0.04f, 1.6f, 0.08f), FLinearColor(0.25f, 0.02f, 0.02f));
	const FVector WheelPos[4] = {FVector(140, -118, -15), FVector(140, 118, -15), FVector(-140, -118, -15), FVector(-140, 118, -15)};
	for (int32 i = 0; i < 4; ++i)
	{
		Wheels.Add(AddPart(*FString::Printf(TEXT("Wheel%d"), i), 1, WheelPos[i], FRotator(0, 0, 90), FVector(1.1f, 1.1f, 0.45f), Tyre));
	}
	for (int32 i = 0; i < 2; ++i)
	{
		USpotLightComponent* L = NewObject<USpotLightComponent>(this, *FString::Printf(TEXT("Headlight%d"), i));
		L->SetupAttachment(Visual);
		L->SetRelativeLocation(FVector(218, i == 0 ? -70 : 70, 15));
		L->SetIntensity(0.f);
		L->SetAttenuationRadius(4000.f);
		L->SetOuterConeAngle(34.f);
		L->SetLightColor(FLinearColor(0.9f, 0.95f, 1.f));
		L->SetCastShadows(false);
		L->RegisterComponent();
		AddInstanceComponent(L);
		Headlights.Add(L);
		AddPart(*FString::Printf(TEXT("Lamp%d"), i), 0, FVector(216, i == 0 ? -70 : 70, 15), FRotator::ZeroRotator, FVector(0.06f, 0.35f, 0.15f), FLinearColor(0.9f, 0.9f, 0.8f));
	}
}

void AOdysseyRover::UpdateVisuals(float Dt)
{
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		if (!Wheels[i]) continue;
		const float Steer = i < 2 ? SteerAngle : 0.f;
		// cylinder axis is Z; roll 90 lays it along Y, then spin about that axle
		Wheels[i]->SetRelativeRotation(FRotator(0, Steer, 90));
		Wheels[i]->AddLocalRotation(FRotator(0, FMath::RadiansToDegrees(-WheelSpin), 0));
	}
	const bool bBraking = Applied.Brake > 0.1f || bParkingBrake;
	SetPartColor(BrakeLight, bBraking ? FLinearColor(1.f, 0.05f, 0.04f) : FLinearColor(0.25f, 0.02f, 0.02f), bBraking ? 2.f : 0.f);
	for (USpotLightComponent* L : Headlights)
	{
		if (L) L->SetIntensity(bLights ? 60000.f : 0.f);
	}
}

void AOdysseyRover::AddHUDLines(FOdysseyHUDData& Out) const
{
	const float V = GetForwardSpeedMs();
	Out.Lines.Add(FString::Printf(TEXT("SPEED %d km/h"), FMath::RoundToInt(FMath::Abs(V) * 3.6f)));
	Out.Lines.Add(FString::Printf(TEXT("GEAR %s"), bParkingBrake ? TEXT("P") : (bReverse || V < -0.3f) ? TEXT("R") : TEXT("D")));
	Out.Lines.Add(FString::Printf(TEXT("BATTERY %d%%"), FMath::RoundToInt(Fuel * 100.f)));
	Out.Lines.Add(bLights ? TEXT("LIGHTS ON") : TEXT("LIGHTS OFF"));
	if (bParkingBrake) Out.Lines.Add(TEXT("PARKING BRAKE"));
	if (!IsEngineRunning() && Power != EOdysseyPowerState::Starting) Out.Warnings.Add(TEXT("DRIVE OFF — switch on POWER"));
	if (GroundNormal.Z < 0.85f && bGrounded) Out.Warnings.Add(TEXT("STEEP SLOPE"));
}
