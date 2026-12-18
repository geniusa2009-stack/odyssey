#include "OdysseyInputRouter.h"
#include "OdysseySurfaceOperations.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "OdysseyControllable.h"
#include "OdysseyInputBindings.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyPossessionManager.h"
#include "OdysseySettingsSubsystem.h"
#include "OdysseyTouchControls.h"
#include "OdysseyVehicleBase.h"
#include "OdysseyNomad.h"
#include "OdysseyMantis.h"
#include "OdysseySpider.h"

#define LOCTEXT_NAMESPACE "OdysseyInputRouter"

namespace
{
	using RouterAction = EOdysseyControlAction;
	using X = EOdysseyVehicleAxis;
	using Ctx = EOdysseyControlContext;

	float Clamp1(float V) { return FMath::Clamp(V, -1.f, 1.f); }

	// Touch button ids owned by the router -> actions.
	bool TouchAction(FName Id, RouterAction& Out)
	{
		static const TMap<FName, RouterAction> Map = {
			{TEXT("use"), RouterAction::Interact}, {TEXT("enter"), RouterAction::EnterExit}, {TEXT("exit"), RouterAction::EnterExit}, {TEXT("jump"), RouterAction::Jump},
			{TEXT("next"), RouterAction::CycleCamera}, {TEXT("back"), RouterAction::Back}, {TEXT("cam"), RouterAction::CycleCamera}, {TEXT("engine"), RouterAction::EngineToggle},
			{TEXT("systems"), RouterAction::SystemsToggle}, {TEXT("gear"), RouterAction::GearToggle}, {TEXT("flaps"), RouterAction::FlapsDown}, {TEXT("flapsup"), RouterAction::FlapsUp},
			{TEXT("lights"), RouterAction::LightsToggle}, {TEXT("park"), RouterAction::ParkingBrakeToggle}, {TEXT("rev"), RouterAction::ReverseToggle},
			{TEXT("stab"), RouterAction::StabilizeToggle}, {TEXT("auto"), RouterAction::AutopilotToggle}, {TEXT("mode"), RouterAction::ModeCycle},
			{TEXT("land"), RouterAction::LandingAssist}, {TEXT("rcs"), RouterAction::RCSToggle}, {TEXT("cut"), RouterAction::ThrottleCut}, {TEXT("home"), RouterAction::ReturnToOrigin},
			{TEXT("recenter"), RouterAction::RecenterMotion},
		};
		if (const RouterAction* Found = Map.Find(Id))
		{
			Out = *Found;
			return true;
		}
		return false;
	}

	FOdysseyTouchButton Btn(const TCHAR* Id, const TCHAR* Label, FVector2f Anchor, FVector2f Offset, float R, bool bPrimary = false, bool bHold = false)
	{
		FOdysseyTouchButton B;
		B.Id = Id;
		B.Label = Label;
		B.Anchor = Anchor;
		B.Offset = Offset;
		B.Radius = R;
		B.bPrimary = bPrimary;
		B.bHold = bHold;
		return B;
	}

	const FVector2f BR(1.f, 1.f);  // bottom right
	const FVector2f TR(1.f, 0.f);  // top right
	const FVector2f TL(0.f, 0.f);  // top left

	FString KeyName(Ctx C, RouterAction Action)
	{
		for (const FKey& K : UOdysseyInputBindings::Get()->KeysFor(C, Action))
		{
			if (!K.IsGamepadKey()) return K.GetDisplayName().ToString();
		}
		return TEXT("-");
	}
}

UOdysseyInputRouter::UOdysseyInputRouter()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

UOdysseyInputRouter* UOdysseyInputRouter::FindFor(const AActor* Actor)
{
	if (const AController* C = Cast<AController>(Actor))
	{
		return C->FindComponentByClass<UOdysseyInputRouter>();
	}
	if (const APawn* P = Cast<APawn>(Actor); P && P->GetController())
	{
		return P->GetController()->FindComponentByClass<UOdysseyInputRouter>();
	}
	return nullptr;
}

APlayerController* UOdysseyInputRouter::PC() const { return Cast<APlayerController>(GetOwner()); }
UOdysseyPossessionManager* UOdysseyInputRouter::Possession() const { return GetOwner() ? GetOwner()->FindComponentByClass<UOdysseyPossessionManager>() : nullptr; }
AOdysseyPlayerCameraManager* UOdysseyInputRouter::Camera() const { return PC() ? Cast<AOdysseyPlayerCameraManager>(PC()->PlayerCameraManager) : nullptr; }
IOdysseyControllable* UOdysseyInputRouter::Controllable() const { return PC() ? Cast<IOdysseyControllable>(PC()->GetPawn()) : nullptr; }
UOdysseyTouchControls* UOdysseyInputRouter::GetTouchControls() const { return TouchWidget; }

void UOdysseyInputRouter::BeginPlay()
{
	Super::BeginPlay();
	APlayerController* P = PC();
	Keyboard = MakeUnique<FOdysseyKeyboardMouseProvider>(P);
	Gamepad = MakeUnique<FOdysseyGamepadProvider>(P);
	Touch = MakeUnique<FOdysseyTouchProvider>(TouchWidget);
	Gyro = MakeUnique<FOdysseyGyroProvider>(P);
	CameraMotion = MakeUnique<FOdysseyCameraMotionProvider>(FOdysseyCameraMotionProvider::MakePlatformPermission(), FOdysseyCameraMotionProvider::MakePlatformSource());
	Test = MakeUnique<FOdysseyTestProvider>();
	if (P)
	{
		AddTickPrerequisiteActor(P);  // after the controller processed this frame's raw input
	}
	FeedbackHandle = FOdysseyGameplayFeedback::Bus().AddUObject(this, &UOdysseyInputRouter::HandleFeedback);
	DeviceHandle = IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(this, &UOdysseyInputRouter::HandleDeviceConnection);
	if (UOdysseyPossessionManager* M = Possession())
	{
		PossessionHandle = M->OnPossessionChanged.AddUObject(this, &UOdysseyInputRouter::HandlePossessionChanged);
	}
	ResolveTuning();
}

void UOdysseyInputRouter::EndPlay(const EEndPlayReason::Type Reason)
{
	FOdysseyGameplayFeedback::Bus().Remove(FeedbackHandle);
	IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(DeviceHandle);
	if (UOdysseyPossessionManager* M = Possession())
	{
		M->OnPossessionChanged.Remove(PossessionHandle);
	}
	if (CameraMotion)
	{
		CameraMotion->SetEnabled(false);  // the camera is always released with the session
	}
	Super::EndPlay(Reason);
}

void UOdysseyInputRouter::SetTouchControls(UOdysseyTouchControls* InTouch)
{
	TouchWidget = InTouch;
	Touch = MakeUnique<FOdysseyTouchProvider>(InTouch);
	if (InTouch)
	{
		InTouch->OnPressed.BindUObject(this, &UOdysseyInputRouter::HandleTouchButton);
	}
	bTouchLayoutDirty = true;
}

void UOdysseyInputRouter::SetCameraMotionBackends(TSharedPtr<IOdysseyCameraPermissionBackend> Permission, TSharedPtr<IOdysseyCameraFrameSource> Source)
{
	CameraMotion = MakeUnique<FOdysseyCameraMotionProvider>(Permission, Source);
	bCameraFallbackNoticed = false;
}

void UOdysseyInputRouter::PushNotice(const FString& Text, float Seconds)
{
	Notice = Text;
	NoticeLeft = Seconds;
	UE_LOG(LogOdysseyGameplay, Log, TEXT("notice: %s"), *Text);
}

void UOdysseyInputRouter::SetInputEnabled(bool bEnabled)
{
	bInputEnabled = bEnabled;
	if (!bEnabled)
	{
		if (Test) Test->Reset();
		if (Touch) Touch->Reset();
		if (IOdysseyControllable* C = Controllable())
		{
			C->HandleControlFrame(FOdysseyControlFrame(), 0.f);  // release everything held
		}
	}
}

void UOdysseyInputRouter::RecenterMotion()
{
	if (Gyro) Gyro->Recenter();
	if (AOdysseyPlayerCameraManager* Cam = Camera()) Cam->Recenter();
	MouseStick = FVector2D::ZeroVector;
	PushNotice(TEXT("Motion controls recentred"), 1.5f);
}

void UOdysseyInputRouter::ResolveTuning()
{
	FOdysseyInputTuning T;
	if (bHasOverride)
	{
		T = TuningOverride;
	}
	else if (const UOdysseySettingsSubsystem* SS = UOdysseySettingsSubsystem::Get(this))
	{
		const FOdysseyPlayerSettings& S = SS->GetSettings();
		T.Mode = (EOdysseyInputMode)FMath::Clamp(S.InputMode, 0, 5);
		T.LookX = S.LookSensitivityX;
		T.LookY = S.LookSensitivityY;
		T.CameraSensitivity = S.CameraSensitivity;
		T.VehicleSensitivity = S.VehicleSensitivity;
		T.GyroSensitivity = S.GyroSensitivity;
		T.DeadZone = S.DeadZone;
		T.MotionSmoothing = S.MotionSmoothing;
		T.CameraSmoothing = S.CameraSmoothing;
		T.bInvertX = S.bInvertX;
		T.bInvertY = S.bInvertY;
		T.bGyroEnabled = S.bGyroControl;
		T.bCameraMotionEnabled = S.bCameraMotionControl;
		T.bReducedMotion = S.bReducedMotion;
		T.bAutoLevel = S.bAutoLevel;
		T.bSteeringAssist = S.bSteeringAssist;
		T.bFlightAssist = S.bFlightAssist;
		T.bStabilization = S.bStabilization;
		T.TouchScale = S.TouchLayoutScale * S.ButtonScale;
		T.TouchOpacity = S.TouchOpacity;
	}
	Tuning = T;
}

void UOdysseyInputRouter::ResolveMode(float Dt)
{
	EOdysseyInputMode M = Tuning.Mode;
	const bool bWantsGyro = M == EOdysseyInputMode::Gyro || M == EOdysseyInputMode::TouchGyro || (M == EOdysseyInputMode::Auto && Tuning.bGyroEnabled);
	const bool bWantsCamera = M == EOdysseyInputMode::CameraMotion;
	Tuning.bGyroEnabled = bWantsGyro;

	// Camera motion: only with the explicit opt-in toggle and the Camera Motion mode.
	if (CameraMotion)
	{
		CameraMotion->SetEnabled(bWantsCamera && Tuning.bCameraMotionEnabled);
	}
	if (bWantsCamera)
	{
		if (!Tuning.bCameraMotionEnabled || CameraMotion->IsUnsupported() || CameraMotion->WasDenied() || CameraMotion->HasFailed())
		{
			M = EOdysseyInputMode::Touch;
			if (!bCameraFallbackNoticed)
			{
				bCameraFallbackNoticed = true;
				PushNotice(!Tuning.bCameraMotionEnabled ? TEXT("Camera motion is off in Settings — touch controls active")
					: CameraMotion->WasDenied() ? TEXT("Camera permission denied — touch controls active")
					: FString::Printf(TEXT("Camera motion unavailable (%s) — touch controls active"), *CameraMotion->GetStatus()), 5.f);
			}
		}
	}
	else
	{
		bCameraFallbackNoticed = false;
	}
	if (bWantsGyro && Gyro && Gyro->HasTimedOut())
	{
		M = M == EOdysseyInputMode::Auto ? M : EOdysseyInputMode::Touch;
		Tuning.bGyroEnabled = true;  // keep listening: a sensor that wakes up late is picked up
		if (!bGyroFallbackNoticed)
		{
			bGyroFallbackNoticed = true;
			PushNotice(TEXT("Gyroscope unavailable — touch controls active"), 5.f);
		}
	}
	else if (Gyro && Gyro->IsAvailable())
	{
		bGyroFallbackNoticed = false;
	}
	if (M == EOdysseyInputMode::AutoAssist)
	{
		Tuning.bFlightAssist = Tuning.bSteeringAssist = Tuning.bStabilization = Tuning.bAutoLevel = true;
	}
	EffectiveMode = M;
}

void UOdysseyInputRouter::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	RouteFrame(DeltaTime);
}

void UOdysseyInputRouter::RouteFrame(float Dt)
{
	if (!Keyboard)
	{
		return;  // not begun
	}
	NoticeLeft = FMath::Max(0.f, NoticeLeft - Dt);
	ResolveTuning();
	ResolveMode(Dt);

	IOdysseyControllable* C = Controllable();
	const EOdysseyControlContext NewContext = C ? C->GetControlContext() : Ctx::None;
	if (NewContext != Context)
	{
		const EOdysseyControlContext Previous = Context;
		Context = NewContext;
		OnContextChanged(Previous);
	}
	if (AOdysseyPlayerCameraManager* Cam = Camera())
	{
		Cam->ApplyTuning(Tuning.bReducedMotion, Tuning.CameraSmoothing, Gyro && Gyro->IsAvailable());
	}
	// The gyro reports available only after its first sample, which arrives after the layout for the
	// first context was built; rebuild when that changes so the CENTER (recentre) button appears.
	const bool bGyroNow = Gyro && Gyro->IsAvailable();
	if (bGyroNow != bLayoutHadGyro)
	{
		bLayoutHadGyro = bGyroNow;
		bTouchLayoutDirty = true;
	}
	if (bTouchLayoutDirty)
	{
		BuildTouchLayout();
	}
	UpdateTouchState();

	FOdysseyRawInput Raw;
	auto PollOne = [&](IOdysseyMotionInputProvider* P)
	{
		if (P && P->Poll(Dt, Tuning, Context, Raw))
		{
			ActiveSource = P->GetSource();
		}
	};
	PollOne(Keyboard.Get());
	PollOne(Gamepad.Get());
	PollOne(Touch.Get());
	if (Tuning.bGyroEnabled) PollOne(Gyro.Get());
	PollOne(CameraMotion.Get());
	PollOne(Test.Get());
	if (!bInputEnabled || !C)
	{
		LastFrame.Reset();
		return;
	}
	FOdysseyControlFrame Frame;
	FVector2D CameraLook = FVector2D::ZeroVector;
	BuildFrame(Raw, Dt, Frame, CameraLook);
	Frame.Source = ActiveSource;
	if(auto* Ops=AOdysseySurfaceOperations::Get(this);Ops && (Ops->bPanel || Ops->bWatching))
	{
		C->HandleControlFrame(FOdysseyControlFrame(),Dt);
		return;
	}
	C->HandleControlFrame(Frame, Dt);
	if (!CameraLook.IsNearlyZero())
	{
		C->HandleCameraInput(CameraLook);
		if (AOdysseyPlayerCameraManager* Cam = Camera())
		{
			Cam->AddLookInput(CameraLook);
		}
	}
	LastFrame = Frame;
	for (RouterAction Action : Raw.Pressed)
	{
		DispatchAction(Action);
	}
}

void UOdysseyInputRouter::BuildFrame(const FOdysseyRawInput& Raw, float Dt, FOdysseyControlFrame& F, FVector2D& CamLook)
{
	const UOdysseyInputBindings* B = UOdysseyInputBindings::Get();
	const FOdysseyCameraProfile* Profile = Camera() ? Camera()->GetActiveProfile() : nullptr;
	const float ProfileSens = Profile ? Profile->Sensitivity : 1.f;
	const float IX = Tuning.bInvertX ? -1.f : 1.f;
	const float IY = Tuning.bInvertY ? -1.f : 1.f;
	const float VS = Tuning.VehicleSensitivity;

	// pointer (mouse / touch drag) look, scaled and inverted per the player's settings
	const FVector2D Pointer(Raw.PointerLookDeg.X * Tuning.LookX * IX, Raw.PointerLookDeg.Y * Tuning.LookY * IY);
	const FVector2D Sensor(Raw.SensorLookDeg.X * IX, Raw.SensorLookDeg.Y * IY);
	const FVector2D PadLook = FVector2D(Raw.Stick2.X * IX, Raw.Stick2.Y * IY) * B->GamepadLookRate * Dt;
	const float CamSens = Tuning.CameraSensitivity * ProfileSens;
	auto Ax = [&Raw](X Axis) { return Raw.Axes[(int32)Axis]; };

	F.bRun = Raw.bRun;
	F.bFreeLook = Raw.bFreeLook;
	switch (Context)
	{
	case Ctx::Character:
		F.Move = FVector2D(Clamp1(Raw.Move.X + Ax(X::Strafe)), Clamp1(Raw.Move.Y + Ax(X::Forward))).GetClampedToMaxSize(1.0);
		F.Look = (Pointer + Sensor + PadLook) * CamSens;
		break;
	case Ctx::Rover:
		F.SetAxis(X::Forward, Clamp1(Ax(X::Forward) + Raw.Move.Y));
		F.SetAxis(X::Steer, Clamp1((Ax(X::Steer) + Raw.Move.X) * VS + (Raw.bTiltValid ? Raw.Tilt.X : 0.f)));
		F.SetAxis(X::Brake, FMath::Clamp(Ax(X::Brake), 0.f, 1.f));
		F.SetAxis(X::Lift, Clamp1(Ax(X::Lift)));
		CamLook = (Pointer + Sensor + PadLook) * CamSens;
		break;
	case Ctx::Aircraft:
		// tilt is a virtual stick (top edge away = stick forward), so like the stick it pushes the nose down
		F.SetAxis(X::Pitch, Clamp1((Ax(X::Pitch) - Raw.Move.Y) * VS - (Raw.bTiltValid ? Raw.Tilt.Y : 0.f)));
		F.SetAxis(X::Roll, Clamp1((Ax(X::Roll) + Raw.Move.X) * VS + (Raw.bTiltValid ? Raw.Tilt.X : 0.f)));
		F.SetAxis(X::Yaw, Clamp1(Ax(X::Yaw) * VS));
		F.SetAxis(X::Throttle, Clamp1(Ax(X::Throttle)));
		F.SetAxis(X::Brake, FMath::Clamp(Ax(X::Brake), 0.f, 1.f));
		CamLook = (Pointer + Sensor + PadLook) * CamSens;
		break;
	case Ctx::Rocket:
	{
		// mouse = self-centring attitude stick unless free-look (RMB) sends it to the camera
		if (Raw.bFreeLook)
		{
			CamLook = (Pointer + Sensor + PadLook) * CamSens;
		}
		else
		{
			MouseStick += Pointer * 0.035f;
			CamLook = Sensor * CamSens;
		}
		MouseStick = FVector2D(Clamp1(MouseStick.X), Clamp1(MouseStick.Y)) * FMath::Exp(-3.f * Dt);
		const FVector2D Tilt = Raw.bTiltValid ? Raw.Tilt : FVector2D::ZeroVector;
		const FVector2D AttitudeStick = Raw.bFreeLook ? FVector2D::ZeroVector : Raw.Stick2;
		F.SetAxis(X::Pitch, Clamp1((Ax(X::Pitch) + AttitudeStick.Y * IY + MouseStick.Y) * VS + Tilt.Y));
		F.SetAxis(X::Yaw, Clamp1((Ax(X::Yaw) + AttitudeStick.X * IX + MouseStick.X) * VS + Tilt.X));
		F.SetAxis(X::Roll, Clamp1(Ax(X::Roll) * VS));
		F.SetAxis(X::Throttle, Clamp1(Ax(X::Throttle)));
		F.SetAxis(X::Strafe, Clamp1(Ax(X::Strafe) + Raw.Move.X));
		F.SetAxis(X::Lift, Clamp1(Ax(X::Lift) + Raw.Move.Y));
		break;
	}
	case Ctx::Drone:
		F.SetAxis(X::Forward, Clamp1(Ax(X::Forward) + Raw.Move.Y + (Raw.bTiltValid ? Raw.Tilt.Y : 0.f)));
		F.SetAxis(X::Strafe, Clamp1(Ax(X::Strafe) + Raw.Move.X + (Raw.bTiltValid ? Raw.Tilt.X : 0.f)));
		F.SetAxis(X::Lift, Clamp1(Ax(X::Lift) + Raw.Stick2.Y));
		F.SetAxis(X::Yaw, Clamp1((Ax(X::Yaw) + Raw.Stick2.X) * VS));
		CamLook = (Pointer + Sensor) * CamSens;
		break;
	default:
		break;
	}
}

void UOdysseyInputRouter::OnContextChanged(EOdysseyControlContext Previous)
{
	++ContextSwitches;
	MouseStick = FVector2D::ZeroVector;
	if (Touch) Touch->Reset();
	bTouchLayoutDirty = true;
	ApplyAssistSettings();
	UE_LOG(LogOdysseyGameplay, Log, TEXT("input context %s -> %s"), *OdysseyGameplay::ContextName(Previous), *OdysseyGameplay::ContextName(Context));
}

void UOdysseyInputRouter::ApplyAssistSettings()
{
	AOdysseyVehicleBase* V = PC() ? Cast<AOdysseyVehicleBase>(PC()->GetPawn()) : nullptr;
	if (!V || V->GetControlAuthority() == EOdysseyControlAuthority::Autopilot || V->GetControlAuthority() == EOdysseyControlAuthority::Cinematic)
	{
		return;
	}
	bool bAssist = Tuning.bStabilization;
	switch (Context)
	{
	case Ctx::Rover: bAssist = Tuning.bSteeringAssist; break;
	case Ctx::Aircraft: bAssist = Tuning.bFlightAssist && Tuning.bAutoLevel; break;
	default: break;
	}
	V->SetStabilize(bAssist);
}

void UOdysseyInputRouter::HandlePossessionChanged(APawn* Previous, APawn* Current)
{
	bTouchLayoutDirty = true;
	if (Test) Test->Reset();
}

bool UOdysseyInputRouter::EnterOrExit()
{
	UOdysseyPossessionManager* M = Possession();
	if (!M)
	{
		return false;
	}
	FText Reason;
	if (M->IsInVehicle())
	{
		if (!M->ExitToCharacter(Reason))
		{
			PushNotice(Reason.ToString(), 3.f);
			return false;
		}
		return true;
	}
	// the character's own focus first (it knows what the player is looking at)
	if (IOdysseyControllable* C = Controllable(); C && C->HandleAction(RouterAction::EnterExit))
	{
		return true;
	}
	// otherwise the nearest boardable vehicle within its boarding range
	const APawn* Me = PC() ? PC()->GetPawn() : nullptr;
	if (!Me)
	{
		return false;
	}
	AOdysseyVehicleBase* Best = nullptr;
	double BestD = TNumericLimits<double>::Max();
	for (TActorIterator<AOdysseyVehicleBase> It(GetWorld()); It; ++It)
	{
		if (!It->bHasSeat) continue;
		const double D = FVector::Dist(It->GetInteractionLocation(), Me->GetActorLocation());
		if (D <= It->GetInteractionRange() && D < BestD)
		{
			BestD = D;
			Best = *It;
		}
	}
	if (!Best)
	{
		PushNotice(TEXT("No vehicle within reach"), 2.f);
		return false;
	}
	if (!M->EnterVehicle(Best, Reason))
	{
		PushNotice(Reason.ToString(), 3.f);
		return false;
	}
	return true;
}

bool UOdysseyInputRouter::DispatchAction(EOdysseyControlAction Action)
{
	if(auto* Ops=AOdysseySurfaceOperations::Get(this);Ops && Ops->Handle(Action))return true;
	++DispatchedActions;
	IOdysseyControllable* C = Controllable();
	switch (Action)
	{
	case RouterAction::EnterExit:
		return EnterOrExit();
	case RouterAction::RecenterMotion:
		RecenterMotion();
		return true;
	case RouterAction::DebugOverlay:
#if !UE_BUILD_SHIPPING
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("Odyssey.Gameplay.Debug")))
		{
			V->Set(V->GetInt() ? 0 : 1, ECVF_SetByConsole);
		}
		return true;
#else
		return false;
#endif
	case RouterAction::CycleCamera:
		if (C && C->HandleAction(Action))
		{
			return true;  // e.g. the character cycles a console panel's controls while engaged
		}
		if (AOdysseyPlayerCameraManager* Cam = Camera())
		{
			const bool bChanged = Cam->CycleProfile();
			if (bChanged && Cam->GetActiveProfile())
			{
				PushNotice(Cam->GetActiveProfile()->DisplayName.ToString(), 1.5f);
			}
			return bChanged;
		}
		return false;
	default:
		break;
	}
	if (!C)
	{
		return false;
	}
	const bool bDone = C->HandleAction(Action);
	if (bDone)
	{
		FOdysseyGameplayFeedback::Fire(PC() ? PC()->GetPawn() : nullptr, EOdysseyFeedback::Button, 1.f);
	}
	return bDone;
}

void UOdysseyInputRouter::HandleFeedback(AActor* Source, EOdysseyFeedback Kind, float Value)
{
	const APawn* Me = PC() ? PC()->GetPawn() : nullptr;
	if (!Gamepad || (Source != Me && Source != GetOwner()))
	{
		return;
	}
	const UOdysseySettingsSubsystem* SS = UOdysseySettingsSubsystem::Get(this);
	if (SS && !SS->GetSettings().bVibration)
	{
		return;
	}
	switch (Kind)
	{
	case EOdysseyFeedback::Impact: Gamepad->Vibrate(FMath::Clamp(Value / 10.f, 0.3f, 1.f), 0.35f); break;
	case EOdysseyFeedback::Touchdown: Gamepad->Vibrate(0.35f, 0.2f); break;
	case EOdysseyFeedback::Vibration: Gamepad->Vibrate(Value, 0.25f); break;
	case EOdysseyFeedback::Warning: Gamepad->Vibrate(0.15f, 0.1f); break;
	default: break;
	}
}

void UOdysseyInputRouter::HandleDeviceConnection(EInputDeviceConnectionState NewState, FPlatformUserId User, FInputDeviceId Device)
{
	if (!Gamepad)
	{
		return;
	}
	const bool bConnected = NewState == EInputDeviceConnectionState::Connected;
	Gamepad->SetConnected(bConnected);
	if (IOdysseyControllable* C = Controllable())
	{
		C->HandleControlFrame(FOdysseyControlFrame(), 0.f);  // nothing stays held from the lost device
	}
	PushNotice(bConnected ? TEXT("Controller connected") : (TouchWidget ? TEXT("Controller disconnected — touch controls active") : TEXT("Controller disconnected — keyboard and mouse active")), 3.f);
}

// ------------------------------------------------------------------------------------------------
// Touch layouts (context-aware)

void UOdysseyInputRouter::BuildTouchLayout()
{
	bTouchLayoutDirty = false;
	UOdysseyTouchControls* W = TouchWidget;
	if (!W)
	{
		return;
	}
	TArray<FOdysseyTouchButton> Bs;
	Bs.Add(Btn(TEXT("cam"), TEXT("CAM"), TR, FVector2f(-0.16f, 0.07f), 0.045f));
	if (Gyro && Gyro->IsAvailable())
	{
		Bs.Add(Btn(TEXT("recenter"), TEXT("CENTER"), TR, FVector2f(-0.26f, 0.07f), 0.045f));
	}
	bool bLeft = true, bRight = false, bLook = true;
	FString LeftLabel = TEXT("MOVE"), RightLabel;
	switch (Context)
	{
	case Ctx::Character:
		Bs.Add(Btn(TEXT("use"), TEXT("USE"), BR, FVector2f(-0.10f, -0.13f), 0.085f, true));
		Bs.Add(Btn(TEXT("enter"), TEXT("ENTER"), BR, FVector2f(-0.10f, -0.33f), 0.058f));
		Bs.Add(Btn(TEXT("jump"), TEXT("JUMP"), BR, FVector2f(-0.29f, -0.08f), 0.058f));
		Bs.Add(Btn(TEXT("run"), TEXT("RUN"), BR, FVector2f(-0.29f, -0.24f), 0.05f, false, true));
		Bs.Add(Btn(TEXT("next"), TEXT("NEXT"), BR, FVector2f(-0.29f, -0.08f), 0.058f));
		Bs.Add(Btn(TEXT("back"), TEXT("BACK"), BR, FVector2f(-0.27f, -0.25f), 0.058f));
		break;
	case Ctx::Rover:
		LeftLabel = TEXT("DRIVE");
		Bs.Add(Btn(TEXT("brake"), TEXT("BRAKE"), BR, FVector2f(-0.10f, -0.13f), 0.08f, true, true));
		Bs.Add(Btn(TEXT("exit"), TEXT("EXIT"), BR, FVector2f(-0.10f, -0.34f), 0.055f));
		Bs.Add(Btn(TEXT("engine"), TEXT("POWER"), BR, FVector2f(-0.28f, -0.08f), 0.055f));
		Bs.Add(Btn(TEXT("lights"), TEXT("LIGHTS"), BR, FVector2f(-0.28f, -0.24f), 0.05f));
		Bs.Add(Btn(TEXT("park"), TEXT("PARK"), BR, FVector2f(-0.43f, -0.08f), 0.05f));
		Bs.Add(Btn(TEXT("rev"), TEXT("REV"), BR, FVector2f(-0.43f, -0.24f), 0.05f));
		if (PC() && Cast<AOdysseySpider>(PC()->GetPawn()))
		{
			Bs.Add(Btn(TEXT("use"), TEXT("USE"), TR, FVector2f(-0.37f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("systems"), TEXT("HEIGHT"), TR, FVector2f(-0.48f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("stab"), TEXT("LEVEL"), TR, FVector2f(-0.59f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("mode"), TEXT("MODE"), TR, FVector2f(-0.70f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("auto"), TEXT("STEER"), TR, FVector2f(-0.81f, 0.07f), 0.045f));
		}
		else if (PC() && Cast<AOdysseyMantis>(PC()->GetPawn()))
		{
			Bs.Add(Btn(TEXT("use"), TEXT("USE"), TR, FVector2f(-0.37f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("systems"), TEXT("LAND"), TR, FVector2f(-0.48f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("stab"), TEXT("CRAB"), TR, FVector2f(-0.59f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("mode"), TEXT("MODE"), TR, FVector2f(-0.70f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("lift_up"), TEXT("UP"), BR, FVector2f(-0.28f, -0.40f), 0.05f, false, true));
			Bs.Add(Btn(TEXT("lift_down"), TEXT("DOWN"), BR, FVector2f(-0.43f, -0.40f), 0.05f, false, true));
		}
		else if (PC() && Cast<AOdysseyNomad>(PC()->GetPawn()))
		{
			Bs.Add(Btn(TEXT("use"), TEXT("CABIN"), TR, FVector2f(-0.37f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("systems"), TEXT("SOS"), TR, FVector2f(-0.48f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("stab"), TEXT("CRAB"), TR, FVector2f(-0.59f, 0.07f), 0.045f));
			Bs.Add(Btn(TEXT("mode"), TEXT("CRAWL"), TR, FVector2f(-0.70f, 0.07f), 0.045f));
		}
		break;
	case Ctx::Aircraft:
		LeftLabel = TEXT("PITCH / ROLL");
		Bs.Add(Btn(TEXT("thr_up"), TEXT("THR +"), BR, FVector2f(-0.08f, -0.31f), 0.055f, true, true));
		Bs.Add(Btn(TEXT("thr_down"), TEXT("THR -"), BR, FVector2f(-0.08f, -0.13f), 0.055f, false, true));
		Bs.Add(Btn(TEXT("yaw_l"), TEXT("< YAW"), BR, FVector2f(-0.36f, -0.07f), 0.045f, false, true));
		Bs.Add(Btn(TEXT("yaw_r"), TEXT("YAW >"), BR, FVector2f(-0.22f, -0.07f), 0.045f, false, true));
		Bs.Add(Btn(TEXT("brake"), TEXT("BRAKE"), BR, FVector2f(-0.22f, -0.21f), 0.045f, false, true));
		Bs.Add(Btn(TEXT("engine"), TEXT("ENGINE"), TR, FVector2f(-0.36f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("gear"), TEXT("GEAR"), TR, FVector2f(-0.46f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("flaps"), TEXT("FLAP+"), TR, FVector2f(-0.56f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("flapsup"), TEXT("FLAP-"), TR, FVector2f(-0.66f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("auto"), TEXT("AUTO"), BR, FVector2f(-0.36f, -0.21f), 0.045f));
		Bs.Add(Btn(TEXT("exit"), TEXT("EXIT"), TR, FVector2f(-0.06f, 0.19f), 0.045f));
		break;
	case Ctx::Rocket:
		LeftLabel = TEXT("RCS TRANSLATE");
		RightLabel = TEXT("PITCH / YAW");
		bRight = true;
		bLook = true;
		Bs.Add(Btn(TEXT("use"), TEXT("USE"), TR, FVector2f(-0.26f, 0.19f), 0.045f));
		Bs.Add(Btn(TEXT("thr_up"), TEXT("THR +"), BR, FVector2f(-0.07f, -0.31f), 0.052f, true, true));
		Bs.Add(Btn(TEXT("thr_down"), TEXT("THR -"), BR, FVector2f(-0.07f, -0.13f), 0.052f, false, true));
		// roll pair in a row beside THR +, below the vehicle panel (which grows to 8 lines in flight)
		Bs.Add(Btn(TEXT("roll_l"), TEXT("< ROLL"), BR, FVector2f(-0.30f, -0.31f), 0.042f, false, true));
		Bs.Add(Btn(TEXT("roll_r"), TEXT("ROLL >"), BR, FVector2f(-0.19f, -0.31f), 0.042f, false, true));
		Bs.Add(Btn(TEXT("systems"), TEXT("SYS"), TR, FVector2f(-0.36f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("engine"), TEXT("IGN"), TR, FVector2f(-0.46f, 0.07f), 0.045f, true));
		Bs.Add(Btn(TEXT("auto"), TEXT("AUTO"), TR, FVector2f(-0.56f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("land"), TEXT("LAND"), TR, FVector2f(-0.66f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("gear"), TEXT("LEGS"), TR, FVector2f(-0.76f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("mode"), TEXT("MODE"), TR, FVector2f(-0.06f, 0.19f), 0.045f));
		Bs.Add(Btn(TEXT("exit"), TEXT("EXIT"), TR, FVector2f(-0.16f, 0.19f), 0.045f));
		break;
	case Ctx::Drone:
		RightLabel = TEXT("YAW / CLIMB");
		bRight = true;
		bLook = false;
		Bs.Add(Btn(TEXT("engine"), TEXT("MOTORS"), TR, FVector2f(-0.36f, 0.07f), 0.045f));
		Bs.Add(Btn(TEXT("home"), TEXT("HOME"), TR, FVector2f(-0.46f, 0.07f), 0.045f, true));
		Bs.Add(Btn(TEXT("exit"), TEXT("EXIT"), TR, FVector2f(-0.06f, 0.19f), 0.045f));
		break;
	default:
		bLeft = false;
		break;
	}
	// keep owner buttons (the station's ORBIT) that the router does not manage
	Bs.Add(Btn(TEXT("orbit"), TEXT("ORBIT"), TR, FVector2f(-0.06f, 0.07f), 0.045f));
	if(AOdysseySurfaceOperations::Get(this))
		Bs.Add(Btn(TEXT("ops"),TEXT("OPS"),TR,FVector2f(-.39f,.07f),.052f));
	W->SetButtons(Bs);
	W->SetStickEnabled(bLeft);
	W->SetRightStickEnabled(bRight);
	W->SetLookEnabled(bLook);
	W->SetStickLabels(LeftLabel, RightLabel);
}

void UOdysseyInputRouter::UpdateTouchState()
{
	UOdysseyTouchControls* W = TouchWidget;
	if (!W)
	{
		return;
	}
	W->ButtonScale = Tuning.TouchScale;
	W->LayoutOpacity = Tuning.TouchOpacity;
	W->LookScale = FVector2f(1.f, 1.f);  // sensitivity / inversion are applied by the router
	W->bInvertY = false;
	if (Context == Ctx::Character)
	{
		// the HUD data of the character says what is in front of the player
		FOdysseyHUDData H;
		if (IOdysseyControllable* C = Controllable())
		{
			C->GetHUDData(H);
		}
		const bool bStance = H.Lines.Contains(TEXT("PANEL ENGAGED"));
		const bool bVehicleNear = H.Lines.Contains(TEXT("VEHICLE IN REACH"));
		W->SetButtonVisible(TEXT("use"), bStance || !H.Prompt.IsEmpty());
		W->SetButtonVisible(TEXT("enter"), bVehicleNear && !bStance);
		W->SetButtonVisible(TEXT("next"), bStance);
		W->SetButtonVisible(TEXT("back"), bStance);
		W->SetButtonVisible(TEXT("jump"), !bStance);
		W->SetButtonVisible(TEXT("run"), !bStance);
		W->SetStickEnabled(!bStance);
	}
}

void UOdysseyInputRouter::HandleTouchButton(FName Id)
{
	if(Id==TEXT("ops"))if(auto* Ops=AOdysseySurfaceOperations::Get(this)){Ops->Toggle(true);return;}
	RouterAction Action;
	if (TouchAction(Id, Action))
	{
		if (Touch)
		{
			Touch->QueueAction(Action);
		}
		return;
	}
	OnUnhandledTouchButton.ExecuteIfBound(Id);
}

// ------------------------------------------------------------------------------------------------
// Presentation helpers

TArray<FString> UOdysseyInputRouter::DescribeProviders() const
{
	TArray<FString> Out;
	auto Line = [&Out](const TCHAR* Name, const IOdysseyMotionInputProvider* P)
	{
		Out.Add(FString::Printf(TEXT("%s: %s"), Name, P ? *P->GetStatus() : TEXT("none")));
	};
	Line(TEXT("Keyboard/Mouse"), Keyboard.Get());
	Line(TEXT("Gamepad"), Gamepad.Get());
	Line(TEXT("Touch"), TouchWidget ? Touch.Get() : nullptr);
	Line(TEXT("Gyroscope"), Gyro.Get());
	Line(TEXT("Camera motion"), CameraMotion.Get());
	return Out;
}

FString UOdysseyInputRouter::GetControlHint() const
{
	// On a touch screen the buttons are their own labels. Keyboard hints appear only once a keyboard or
	// gamepad is actually used (on a phone the source is None until the first touch).
	if (TouchWidget && ActiveSource != EOdysseyInputSource::KeyboardMouse && ActiveSource != EOdysseyInputSource::Gamepad)
	{
		return FString();
	}
	const Ctx C = Context;
	switch (C)
	{
	case Ctx::Character:
		return FString::Printf(TEXT("WASD move · Shift run · %s interact · %s enter vehicle · %s camera"), *KeyName(C, RouterAction::Interact), *KeyName(C, RouterAction::EnterExit), *KeyName(C, RouterAction::CycleCamera));
	case Ctx::Rover:
		if (PC() && Cast<AOdysseySpider>(PC()->GetPawn()))
			return FString::Printf(TEXT("WASD drive · Space brake · %s power · %s mode · %s steer · %s height · %s level · %s camera · %s park · %s hatch · %s exit"),
				*KeyName(C,RouterAction::EngineToggle), *KeyName(C,RouterAction::ModeCycle), *KeyName(C,RouterAction::AutopilotToggle), *KeyName(C,RouterAction::SystemsToggle),
				*KeyName(C,RouterAction::StabilizeToggle), *KeyName(C,RouterAction::CycleCamera), *KeyName(C,RouterAction::ParkingBrakeToggle), *KeyName(C,RouterAction::Interact), *KeyName(C,RouterAction::EnterExit));
		return FString::Printf(TEXT("W/S drive · A/D steer · Space brake · %s power · %s lights · %s camera · %s exit"), *KeyName(C, RouterAction::EngineToggle), *KeyName(C, RouterAction::LightsToggle), *KeyName(C, RouterAction::CycleCamera), *KeyName(C, RouterAction::EnterExit));
	case Ctx::Aircraft:
		return FString::Printf(TEXT("W/S pitch · A/D roll · Q/E yaw · Shift/Ctrl throttle · %s engine · %s gear · %s/%s flaps · %s autopilot · %s camera · %s exit"),
			*KeyName(C, RouterAction::EngineToggle), *KeyName(C, RouterAction::GearToggle), *KeyName(C, RouterAction::FlapsDown), *KeyName(C, RouterAction::FlapsUp), *KeyName(C, RouterAction::AutopilotToggle), *KeyName(C, RouterAction::CycleCamera), *KeyName(C, RouterAction::EnterExit));
	case Ctx::Rocket:
		return FString::Printf(TEXT("Mouse pitch/yaw · Q/E roll · W/S throttle · A/D lateral · Shift/Ctrl vertical · %s systems · %s ignition · %s autopilot · %s landing · %s camera · %s exit"),
			*KeyName(C, RouterAction::SystemsToggle), *KeyName(C, RouterAction::EngineToggle), *KeyName(C, RouterAction::AutopilotToggle), *KeyName(C, RouterAction::LandingAssist), *KeyName(C, RouterAction::CycleCamera), *KeyName(C, RouterAction::EnterExit));
	case Ctx::Drone:
		return FString::Printf(TEXT("W/S/A/D fly · Space/Ctrl climb · Q/E yaw · %s motors · %s return home · %s camera · %s exit"), *KeyName(C, RouterAction::EngineToggle), *KeyName(C, RouterAction::ReturnToOrigin), *KeyName(C, RouterAction::CycleCamera), *KeyName(C, RouterAction::EnterExit));
	default:
		return FString();
	}
}

#undef LOCTEXT_NAMESPACE
