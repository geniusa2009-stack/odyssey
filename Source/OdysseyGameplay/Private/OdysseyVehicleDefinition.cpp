#include "OdysseyVehicleDefinition.h"

#define LOCTEXT_NAMESPACE "OdysseyVehicleDefinition"

namespace
{
	FOdysseyCameraProfile Profile(const TCHAR* Id, const FText& Name, EOdysseyCameraKind Kind, float FOV, float Arm, const FVector& Pivot,
		float PosLag, float RotLag, float PitchMin, float PitchMax, bool bFollow, bool bRecenter, float Shake = 1.f)
	{
		FOdysseyCameraProfile P = FOdysseyCameraProfile::Make(FName(Id), Kind, FOV, Arm, Pivot);
		P.DisplayName = Name;
		P.PositionLag = PosLag;
		P.RotationLag = RotLag;
		P.PitchMin = PitchMin;
		P.PitchMax = PitchMax;
		P.bFollowTargetRotation = bFollow;
		P.bRecenter = bRecenter;
		P.ShakeScale = Shake;
		return P;
	}
}

TArray<FOdysseyCameraProfile> UOdysseyVehicleDefinition::DefaultCameraProfiles(EOdysseyControlContext Type)
{
	TArray<FOdysseyCameraProfile> Out;
	FOdysseyCameraProfile Free = Profile(TEXT("free"), LOCTEXT("Free", "FREE CAMERA"), EOdysseyCameraKind::Free, 75.f, 0.f, FVector::ZeroVector, 0.f, 0.f, -85.f, 85.f, false, false, 0.f);
	Free.bCollision = false;
	FOdysseyCameraProfile Cine = Profile(TEXT("cinematic"), LOCTEXT("Cine", "CINEMATIC"), EOdysseyCameraKind::Cinematic, 50.f, 0.f, FVector::ZeroVector, 0.f, 0.f, -60.f, 60.f, false, false, 0.f);
	Cine.BlendSeconds = 1.2f;
	switch (Type)
	{
	case EOdysseyControlContext::Rover:
		Out.Add(Profile(TEXT("chase"), LOCTEXT("RoverChase", "ROVER CHASE"), EOdysseyCameraKind::VehicleChase, 78.f, 720.f, FVector(0, 0, 170), 7.f, 5.f, -45.f, 35.f, false, true));
		Out.Add(Profile(TEXT("cockpit"), LOCTEXT("RoverCockpit", "ROVER COCKPIT"), EOdysseyCameraKind::VehicleCockpit, 86.f, 0.f, FVector(40, -45, 150), 0.f, 0.f, -50.f, 40.f, true, true, 0.6f));
		Out.Add(Profile(TEXT("orbit"), LOCTEXT("RoverOrbit", "ROVER ORBIT"), EOdysseyCameraKind::VehicleOrbit, 75.f, 900.f, FVector(0, 0, 120), 6.f, 0.f, -70.f, 60.f, false, false));
		break;
	case EOdysseyControlContext::Aircraft:
		Out.Add(Profile(TEXT("chase"), LOCTEXT("AirChase", "AIRCRAFT CHASE"), EOdysseyCameraKind::VehicleChase, 80.f, 1500.f, FVector(0, 0, 260), 10.f, 6.f, -60.f, 50.f, true, true));
		Out.Add(Profile(TEXT("cockpit"), LOCTEXT("AirCockpit", "AIRCRAFT COCKPIT"), EOdysseyCameraKind::VehicleCockpit, 88.f, 0.f, FVector(120, 0, 120), 0.f, 0.f, -60.f, 50.f, true, true, 0.5f));
		Out.Add(Profile(TEXT("wing"), LOCTEXT("AirWing", "WING VIEW"), EOdysseyCameraKind::RocketExternal, 70.f, 0.f, FVector(-180, 560, 140), 0.f, 0.f, -60.f, 60.f, true, true, 0.4f));
		Out.Add(Profile(TEXT("orbit"), LOCTEXT("AirOrbit", "AIRCRAFT ORBIT"), EOdysseyCameraKind::VehicleOrbit, 75.f, 1800.f, FVector(0, 0, 150), 8.f, 0.f, -80.f, 70.f, false, false));
		break;
	case EOdysseyControlContext::Rocket:
		// local +X = nose (the rocket stands on its legs with +X up)
		Out.Add(Profile(TEXT("external"), LOCTEXT("RocketExt", "ROCKET EXTERNAL"), EOdysseyCameraKind::RocketExternal, 60.f, 0.f, FVector(-300, -4300, 900), 0.f, 0.f, -70.f, 70.f, true, true, 0.7f));
		Out.Add(Profile(TEXT("cockpit"), LOCTEXT("RocketCockpit", "ROCKET COCKPIT"), EOdysseyCameraKind::RocketCockpit, 85.f, 0.f, FVector(1000, 0, 195), 0.f, 0.f, -70.f, 70.f, true, true, 0.8f));
		Out.Add(Profile(TEXT("chase"), LOCTEXT("RocketChase", "ROCKET CHASE"), EOdysseyCameraKind::VehicleChase, 70.f, 5200.f, FVector(300, 0, 0), 9.f, 4.f, -80.f, 80.f, true, true));
		Out.Add(Profile(TEXT("orbit"), LOCTEXT("RocketOrbit", "ROCKET ORBIT"), EOdysseyCameraKind::VehicleOrbit, 65.f, 6500.f, FVector(300, 0, 0), 6.f, 0.f, -85.f, 85.f, false, false));
		break;
	case EOdysseyControlContext::Drone:
		Out.Add(Profile(TEXT("chase"), LOCTEXT("DroneChase", "DRONE CHASE"), EOdysseyCameraKind::VehicleChase, 80.f, 320.f, FVector(0, 0, 40), 10.f, 8.f, -60.f, 50.f, false, true));
		Out.Add(Profile(TEXT("cockpit"), LOCTEXT("DroneCam", "DRONE CAMERA"), EOdysseyCameraKind::VehicleCockpit, 90.f, 0.f, FVector(30, 0, -10), 0.f, 0.f, -80.f, 30.f, false, true, 0.3f));
		Out.Add(Profile(TEXT("orbit"), LOCTEXT("DroneOrbit", "DRONE ORBIT"), EOdysseyCameraKind::VehicleOrbit, 75.f, 420.f, FVector::ZeroVector, 8.f, 0.f, -80.f, 70.f, false, false));
		break;
	default:
		break;
	}
	if (Out.Num() > 0)
	{
		// phones: a chase camera aimed with the gyroscope / camera motion (skipped without a sensor)
		FOdysseyCameraProfile Motion = Out[0];
		Motion.Id = TEXT("motion");
		Motion.DisplayName = LOCTEXT("Motion", "MOBILE MOTION CAMERA");
		Motion.Kind = EOdysseyCameraKind::MobileMotion;
		Motion.bRecenter = false;
		Motion.YawLimit = 120.f;
		Motion.bRequiresMotionSensor = true;
		Out.Add(Motion);
	}
	Out.Add(Free);
	Out.Add(Cine);
	return Out;
}

void UOdysseyVehicleDefinition::ApplyDefaults(EOdysseyControlContext Type)
{
	VehicleType = Type;
	CameraProfiles = DefaultCameraProfiles(Type);
	switch (Type)
	{
	case EOdysseyControlContext::Rover:
		DisplayName = LOCTEXT("Rover", "PATHFINDER ROVER");
		MassKg = 2200.f; MaxThrustN = 9500.f; AccelerationMs2 = 3.5f; BrakeDecelMs2 = 7.f; MaxSpeedMs = 16.f;
		DragCoefficient = 1.4f; RotationRateDeg = FVector(0, 70, 0); EngineStartSeconds = 0.8f;
		WheelBaseM = 3.0f; MaxSteerDeg = 30.f; LateralGrip = 7.f; RollingResistance = 0.4f; RideHeightCm = 70.f;
		CrashSpeedMs = 14.f; MaxExitSpeedMs = 1.5f; FuelCapacity = 60.f; FuelPerSecondAtFull = 0.0008f;
		InputProfile = TEXT("Rover"); HUDProfile = TEXT("Rover"); MobileProfile = TEXT("Rover");
		AssistSettings.bStabilize = false; AssistSettings.bSteeringAssist = true;
		break;
	case EOdysseyControlContext::Aircraft:
		DisplayName = LOCTEXT("Aircraft", "SKYLARK UTILITY AIRCRAFT");
		MassKg = 1100.f; MaxThrustN = 4200.f; BrakeDecelMs2 = 4.f; MaxSpeedMs = 75.f;
		RotationRateDeg = FVector(45.f, 22.f, 85.f); AngularResponse = 3.5f; EngineStartSeconds = 2.0f; ThrottleRate = 0.5f;
		WingAreaM2 = 16.2f; LiftSlope = 5.0f; ZeroLiftCL = 0.28f; StallAoADeg = 15.f; ParasiteDragCD = 0.03f; InducedDragK = 0.055f;
		FlapSteps = 2; FlapCLPerStep = 0.28f; FlapCDPerStep = 0.022f; GearDragCD = 0.012f;
		ControlRefSpeedMs = 38.f; RotateSpeedMs = 27.f; StabilityPerSecond = 1.4f;
		WheelBaseM = 2.4f; MaxSteerDeg = 25.f; LateralGrip = 6.f; RollingResistance = 0.25f; RideHeightCm = 95.f;
		CrashSpeedMs = 8.f; MaxExitSpeedMs = 1.f; FuelCapacity = 150.f; FuelPerSecondAtFull = 0.0015f;
		InputProfile = TEXT("Aircraft"); HUDProfile = TEXT("Aircraft"); MobileProfile = TEXT("Aircraft");
		AssistSettings.MaxBankDeg = 45.f; AssistSettings.MaxPitchDeg = 25.f;
		break;
	case EOdysseyControlContext::Rocket:
		DisplayName = LOCTEXT("Rocket", "ODYSSEY LANDER LV-2");
		MassKg = 26000.f; MaxThrustN = 900000.f; MaxSpeedMs = 2500.f; DragCoefficient = 4.f;
		RotationRateDeg = FVector(18.f, 18.f, 30.f); AngularResponse = 2.5f; EngineStartSeconds = 3.f; ThrottleRate = 0.45f;
		IspSeconds = 320.f; RCSThrustN = 45000.f; SafeLandingSpeedMs = 4.5f; SafeLandingTiltDeg = 12.f; SpaceAltitudeM = 12000.f;
		AtmosphereScaleHeightM = 5000.f; LengthCm = 2600.f; FuelCapacity = 34000.f; CrashSpeedMs = 12.f; MaxExitSpeedMs = 0.5f;
		RideHeightCm = 1380.f;  // hull centre above the leg feet
		InputProfile = TEXT("Rocket"); HUDProfile = TEXT("Rocket"); MobileProfile = TEXT("Rocket");
		AssistSettings.MaxPitchDeg = 45.f;
		break;
	case EOdysseyControlContext::Drone:
		DisplayName = LOCTEXT("Drone", "INSPECTION DRONE AID-03");
		MassKg = 6.f; MaxThrustN = 160.f; AccelerationMs2 = 5.f; BrakeDecelMs2 = 6.f; MaxSpeedMs = 12.f; DragCoefficient = 0.05f;
		RotationRateDeg = FVector(0, 120.f, 0); AngularResponse = 6.f; EngineStartSeconds = 0.6f;
		MaxClimbMs = 4.f; MaxTiltDeg = 25.f; RemoteRangeM = 400.f; RideHeightCm = 20.f; CrashSpeedMs = 7.f; MaxExitSpeedMs = 100.f;
		FuelCapacity = 0.1f; FuelPerSecondAtFull = 0.0015f;
		InputProfile = TEXT("Drone"); HUDProfile = TEXT("Drone"); MobileProfile = TEXT("Drone");
		break;
	default:
		break;
	}
}

#undef LOCTEXT_NAMESPACE
