#include "OdysseyGameplayTypes.h"

#include "Modules/ModuleManager.h"
#include "Misc/CommandLine.h"
#include "OdysseyControllable.h"

DEFINE_LOG_CATEGORY(LogOdysseyGameplay);

class FOdysseyGameplayModule final : public FDefaultModuleImpl
{
public:
    virtual void StartupModule() override
    {
#if WITH_EDITOR
        // Uncooked -game loads layer settings before the editor normally opens HLOD tools.
        if(IsRunningGame() && FParse::Param(FCommandLine::Get(), TEXT("game")) &&
            FString(FCommandLine::Get()).Contains(TEXT("/Game/Region01/")))
            FModuleManager::Get().LoadModule(TEXT("WorldPartitionHLODUtilities"));
#endif
    }
};
IMPLEMENT_MODULE(FOdysseyGameplayModule, OdysseyGameplay);

bool FOdysseyControlFrame::IsIdle() const
{
	if (!Move.IsNearlyZero(0.01) || !Look.IsNearlyZero(0.001) || bRun)
	{
		return false;
	}
	for (float V : Axes)
	{
		if (FMath::Abs(V) > 0.01f) return false;
	}
	return true;
}

FOdysseyCameraProfile FOdysseyCameraProfile::Make(FName InId, EOdysseyCameraKind InKind, float InFOV, float Arm, const FVector& Pivot)
{
	FOdysseyCameraProfile P;
	P.Id = InId;
	P.DisplayName = FText::FromName(InId);
	P.Kind = InKind;
	P.FOV = InFOV;
	P.ArmLength = Arm;
	P.PivotOffset = Pivot;
	return P;
}

FOdysseyFeedbackEvent& FOdysseyGameplayFeedback::Bus()
{
	static FOdysseyFeedbackEvent Event;
	return Event;
}

void FOdysseyGameplayFeedback::Fire(AActor* Source, EOdysseyFeedback Kind, float Value)
{
	Bus().Broadcast(Source, Kind, Value);
}

void IOdysseyControllable::HandleControlFrame(const FOdysseyControlFrame& Frame, float DeltaSeconds)
{
	HandleMove(Frame.Move);
	HandleLook(Frame.Look);
	for (int32 i = 0; i < (int32)EOdysseyVehicleAxis::Count; ++i)
	{
		HandleVehicleAxis((EOdysseyVehicleAxis)i, Frame.Axes[i]);
	}
}

namespace OdysseyGameplay
{
	FString ContextName(EOdysseyControlContext C)
	{
		switch (C)
		{
		case EOdysseyControlContext::Character: return TEXT("Character");
		case EOdysseyControlContext::Rover: return TEXT("Rover");
		case EOdysseyControlContext::Aircraft: return TEXT("Aircraft");
		case EOdysseyControlContext::Rocket: return TEXT("Rocket");
		case EOdysseyControlContext::Drone: return TEXT("Drone");
		default: return TEXT("None");
		}
	}

	FString AuthorityName(EOdysseyControlAuthority A)
	{
		switch (A)
		{
		case EOdysseyControlAuthority::Manual: return TEXT("MANUAL");
		case EOdysseyControlAuthority::Assisted: return TEXT("ASSISTED");
		case EOdysseyControlAuthority::Autopilot: return TEXT("AUTOPILOT");
		case EOdysseyControlAuthority::Cinematic: return TEXT("CINEMATIC");
		default: return TEXT("PARKED");
		}
	}

	FString PowerName(EOdysseyPowerState P)
	{
		switch (P)
		{
		case EOdysseyPowerState::Starting: return TEXT("STARTING");
		case EOdysseyPowerState::Idle: return TEXT("IDLE");
		case EOdysseyPowerState::Active: return TEXT("ACTIVE");
		case EOdysseyPowerState::Damaged: return TEXT("DAMAGED");
		case EOdysseyPowerState::Disabled: return TEXT("DISABLED");
		default: return TEXT("OFF");
		}
	}

	FString ContactName(EOdysseyContactState C)
	{
		switch (C)
		{
		case EOdysseyContactState::Parked: return TEXT("PARKED");
		case EOdysseyContactState::Landed: return TEXT("LANDED");
		case EOdysseyContactState::Airborne: return TEXT("AIRBORNE");
		default: return TEXT("GROUNDED");
		}
	}

	FString SourceName(EOdysseyInputSource S)
	{
		switch (S)
		{
		case EOdysseyInputSource::KeyboardMouse: return TEXT("Keyboard/Mouse");
		case EOdysseyInputSource::Gamepad: return TEXT("Gamepad");
		case EOdysseyInputSource::Touch: return TEXT("Touch");
		case EOdysseyInputSource::Gyro: return TEXT("Gyro");
		case EOdysseyInputSource::CameraMotion: return TEXT("Camera motion");
		case EOdysseyInputSource::Test: return TEXT("Test");
		default: return TEXT("None");
		}
	}

	float ApplyDeadZone(float V, float DeadZone)
	{
		const float A = FMath::Abs(V);
		if (A <= DeadZone) return 0.f;
		return FMath::Sign(V) * FMath::Clamp((A - DeadZone) / FMath::Max(0.001f, 1.f - DeadZone), 0.f, 1.f);
	}

	FVector2D ApplyDeadZone(const FVector2D& V, float DeadZone)
	{
		const double L = V.Size();
		if (L <= DeadZone) return FVector2D::ZeroVector;
		const double Scaled = FMath::Clamp((L - DeadZone) / FMath::Max(0.001, 1.0 - DeadZone), 0.0, 1.0);
		return V / L * Scaled;
	}
}
