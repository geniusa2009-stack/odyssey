#include "OdysseyMotionInputProvider.h"

#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "OdysseyInputBindings.h"
#include "OdysseyTouchControls.h"

namespace
{
	bool ContextMatches(EOdysseyControlContext Binding, EOdysseyControlContext Current)
	{
		return Binding == EOdysseyControlContext::None || Binding == Current;
	}

	float KeyValue(const APlayerController* PC, const FKey& Key)
	{
		if (Key.IsAxis1D())
		{
			return PC->GetInputAnalogKeyState(Key);
		}
		return PC->IsInputKeyDown(Key) ? 1.f : 0.f;
	}
}

// ------------------------------------------------------------------------------------------------
// Keyboard + mouse

bool FOdysseyKeyboardMouseProvider::IsAvailable() const
{
#if PLATFORM_DESKTOP
	return PC.IsValid();
#else
	return PC.IsValid();  // hardware keyboards on tablets / Chromebooks work the same way
#endif
}

bool FOdysseyKeyboardMouseProvider::Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw)
{
	const APlayerController* P = PC.Get();
	if (!P || !P->PlayerInput)
	{
		return false;
	}
	const UOdysseyInputBindings* B = UOdysseyInputBindings::Get();
	bool bActive = false;
	for (const FOdysseyAxisKey& K : B->GetAxisKeys())
	{
		if (K.Key.IsGamepadKey() || !ContextMatches(K.Context, Context))
		{
			continue;
		}
		const float V = KeyValue(P, K.Key);
		if (V != 0.f)
		{
			Raw.AddAxis(K.Axis, V * K.Scale);
			bActive = true;
		}
	}
	for (const FOdysseyActionKey& K : B->GetActionKeys())
	{
		if (!K.Key.IsGamepadKey() && ContextMatches(K.Context, Context) && P->WasInputKeyJustPressed(K.Key))
		{
			Raw.Pressed.AddUnique(K.Action);
			bActive = true;
		}
	}
	if (P->IsInputKeyDown(B->RunKey))
	{
		Raw.bRun = true;
	}
	if (P->IsInputKeyDown(B->FreeLookKey))
	{
		Raw.bFreeLook = true;
	}
	float MX = 0.f, MY = 0.f;
	P->GetInputMouseDelta(MX, MY);
	if (MX != 0.f || MY != 0.f)
	{
		Raw.PointerLookDeg += FVector2D(MX, MY) * B->MouseDegreesPerUnit;  // mouse up = pitch up
		bActive = true;
	}
	return bActive;
}

// ------------------------------------------------------------------------------------------------
// Gamepad

bool FOdysseyGamepadProvider::Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw)
{
	const APlayerController* P = PC.Get();
	if (!P || !P->PlayerInput)
	{
		return false;
	}
	const UOdysseyInputBindings* B = UOdysseyInputBindings::Get();
	const float DZ = FMath::Max(B->GamepadDeadZone, T.DeadZone);
	const FVector2D L = OdysseyGameplay::ApplyDeadZone(FVector2D(P->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), P->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)), DZ);
	const FVector2D R = OdysseyGameplay::ApplyDeadZone(FVector2D(P->GetInputAnalogKeyState(EKeys::Gamepad_RightX), P->GetInputAnalogKeyState(EKeys::Gamepad_RightY)), DZ);
	bool bActive = !L.IsNearlyZero() || !R.IsNearlyZero();
	Raw.Move += L;
	Raw.Stick2 += R;
	for (const FOdysseyAxisKey& K : B->GetAxisKeys())
	{
		if (!K.Key.IsGamepadKey() || !ContextMatches(K.Context, Context))
		{
			continue;
		}
		float V = KeyValue(P, K.Key);
		if (K.Key.IsAxis1D())
		{
			V = OdysseyGameplay::ApplyDeadZone(V, 0.08f);  // triggers rest slightly above zero
		}
		if (V != 0.f)
		{
			Raw.AddAxis(K.Axis, V * K.Scale);
			bActive = true;
		}
	}
	for (const FOdysseyActionKey& K : B->GetActionKeys())
	{
		if (K.Key.IsGamepadKey() && ContextMatches(K.Context, Context) && P->WasInputKeyJustPressed(K.Key))
		{
			Raw.Pressed.AddUnique(K.Action);
			bActive = true;
		}
	}
	if (P->IsInputKeyDown(B->GamepadRunKey))
	{
		Raw.bRun = true;
	}
	if (Context == EOdysseyControlContext::Rocket && P->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick))
	{
		Raw.bFreeLook = true;
	}
	if (bActive)
	{
		bConnected = true;  // input proves a controller is present even without a connection event
	}
	return bActive;
}

void FOdysseyGamepadProvider::Vibrate(float Intensity, float Seconds)
{
	if (APlayerController* P = PC.Get(); P && bConnected && Intensity > 0.f)
	{
		P->PlayDynamicForceFeedback(FMath::Clamp(Intensity, 0.f, 1.f), Seconds, true, true, true, true);
	}
}

// ------------------------------------------------------------------------------------------------
// Touch

FOdysseyTouchProvider::FOdysseyTouchProvider(UOdysseyTouchControls* InTouch) : Touch(InTouch) {}
bool FOdysseyTouchProvider::IsAvailable() const { return Touch.IsValid(); }
UOdysseyTouchControls* FOdysseyTouchProvider::GetWidget() const { return Touch.Get(); }

bool FOdysseyTouchProvider::Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw)
{
	UOdysseyTouchControls* W = Touch.Get();
	if (!W)
	{
		Pending.Reset();
		return false;
	}
	bool bActive = false;
	const FVector2D L = OdysseyGameplay::ApplyDeadZone(W->GetMove(), T.DeadZone * 0.5f);
	const FVector2D R = OdysseyGameplay::ApplyDeadZone(W->GetRightStick(), T.DeadZone * 0.5f);
	const FVector2D Look = W->ConsumeLook();
	if (!L.IsNearlyZero() || !R.IsNearlyZero() || !Look.IsNearlyZero())
	{
		bActive = true;
	}
	Raw.Move += L;
	Raw.Stick2 += R;
	// the widget reports controller units with y = pitch down (invert / scale applied by the router)
	Raw.PointerLookDeg += FVector2D(Look.X, -Look.Y);
	if (Context == EOdysseyControlContext::Rocket && !Look.IsNearlyZero())
	{
		Raw.bFreeLook = true;
	}
	auto Held = [W](const TCHAR* Id) { return W->IsButtonHeld(FName(Id)) ? 1.f : 0.f; };
	const float ThrUp = Held(TEXT("thr_up")), ThrDown = Held(TEXT("thr_down"));
	Raw.AddAxis(EOdysseyVehicleAxis::Throttle, ThrUp - ThrDown);
	Raw.AddAxis(EOdysseyVehicleAxis::Brake, Held(TEXT("brake")));
	Raw.AddAxis(EOdysseyVehicleAxis::Yaw, Held(TEXT("yaw_r")) - Held(TEXT("yaw_l")));
	Raw.AddAxis(EOdysseyVehicleAxis::Roll, Held(TEXT("roll_r")) - Held(TEXT("roll_l")));
	Raw.AddAxis(EOdysseyVehicleAxis::Lift, Held(TEXT("lift_up")) - Held(TEXT("lift_down")));
	if (W->IsButtonHeld(TEXT("run")))
	{
		Raw.bRun = true;
	}
	if (ThrUp + ThrDown > 0.f || W->IsButtonHeld(TEXT("brake")))
	{
		bActive = true;
	}
	for (EOdysseyControlAction A : Pending)
	{
		Raw.Pressed.AddUnique(A);
		bActive = true;
	}
	Pending.Reset();
	return bActive;
}

// ------------------------------------------------------------------------------------------------
// Gyroscope

FString FOdysseyGyroProvider::GetStatus() const
{
	if (bSeenData) return TEXT("ready");
	return HasTimedOut() ? TEXT("no gyroscope on this device") : TEXT("waiting for motion data");
}

void FOdysseyGyroProvider::InjectSample(const FVector& Gravity, const FVector& RotationRate)
{
	bInjected = true;
	InjectedGravity = Gravity;
	InjectedRate = RotationRate;
}

namespace
{
	TAutoConsoleVariable<int32> CVarGyroDebug(TEXT("odyssey.gyro.debug"), 0,
		TEXT("1: log the gyro sample, neutral frame, tilt and look rate four times a second (device testing)"));
}

void FOdysseyGyroProvider::SetNeutral(const FVector& Up)
{
	Neutral = Up.GetSafeNormal();
	// screen-right projected into the plane normal to "up"; if the phone is held on its side, fall back
	// to screen-top so the frame stays defined
	FVector Right = FVector(0, 1, 0) - Neutral * FVector::DotProduct(FVector(0, 1, 0), Neutral);
	if (Right.SizeSquared() < 0.05)
	{
		Right = FVector(0, 0, 1) - Neutral * FVector::DotProduct(FVector(0, 0, 1), Neutral);
	}
	NeutralRight = Right.GetSafeNormal();
	// upright phone (Up = +Z): Up x Right = Z x Y = -X, i.e. out of the screen. A top-away tilt moves
	// "up" toward the viewer side of the screen, so G . NeutralAway grows.
	NeutralAway = FVector::CrossProduct(Neutral, NeutralRight).GetSafeNormal();
}

FString FOdysseyGyroProvider::DescribeSample() const
{
	return FString::Printf(TEXT("up %s  rate %s rad/s  neutral %s  tilt %s  look rate %s deg/s"), *LastGravity.ToCompactString(),
		*LastRate.ToCompactString(), *Neutral.ToCompactString(), *SmoothedTilt.ToString(), *SmoothedRate.ToString());
}

bool FOdysseyGyroProvider::Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw)
{
	if (!T.bGyroEnabled)
	{
		EnabledSeconds = 0.f;
		SmoothedTilt = FVector2D::ZeroVector;
		SmoothedRate = FVector2D::ZeroVector;
		return false;  // disabled: never contributes
	}
	EnabledSeconds += Dt;
	FVector Tilt, Rate, Gravity, Accel;
	if (bInjected)
	{
		Gravity = InjectedGravity;
		Rate = InjectedRate;
	}
	else if (const APlayerController* P = PC.Get())
	{
		P->GetInputMotionState(Tilt, Rate, Gravity, Accel);
	}
	else
	{
		return false;
	}
	if (Gravity.SizeSquared() < 0.01 && Rate.SizeSquared() < 1e-8)
	{
		return false;  // no sensor data (desktop, or a device without motion sensors)
	}
	bSeenData = true;
	LastGravity = Gravity;
	LastRate = Rate;

	// low-pass the gravity vector (filtering), then optional exponential smoothing on the output
	const float Lp = FMath::Clamp(Dt * 18.f, 0.f, 1.f);
	FilteredGravity = FMath::Lerp(FilteredGravity, Gravity.GetSafeNormal(), Lp);
	if (bRecenterPending)
	{
		// calibrate on the current pose: snap the filter to it, otherwise the neutral would be a
		// half-converged average and a steady hold would read as a slow drift
		FilteredGravity = Gravity.GetSafeNormal();
		SetNeutral(FilteredGravity);
		SmoothedTilt = FVector2D::ZeroVector;
		SmoothedRate = FVector2D::ZeroVector;
		bRecenterPending = false;
		UE_LOG(LogOdysseyGameplay, Log, TEXT("gyro calibrated: neutral %s"), *Neutral.ToString());
	}
	// tilt in the neutral frame (0 at the calibrated pose)
	const FVector G = FilteredGravity.GetSafeNormal();
	const float Full = FMath::Sin(FMath::DegreesToRadians(MaxTiltDeg));
	FVector2D Raw2(-FVector::DotProduct(G, NeutralRight) / Full, FVector::DotProduct(G, NeutralAway) / Full);
	Raw2 = OdysseyGameplay::ApplyDeadZone(Raw2, T.DeadZone);
	Raw2 *= T.GyroSensitivity;
	Raw2.X = FMath::Clamp(Raw2.X * (T.bInvertX ? -1.f : 1.f), -1.f, 1.f);
	Raw2.Y = FMath::Clamp(Raw2.Y * (T.bInvertY ? -1.f : 1.f), -1.f, 1.f);
	const float Alpha = FMath::Clamp(1.f - T.MotionSmoothing * 0.9f, 0.08f, 1.f);
	const float K = 1.f - FMath::Pow(1.f - Alpha, Dt * 60.f);  // frame-rate independent EMA
	SmoothedTilt = FMath::Lerp(SmoothedTilt, Raw2, K);
	Raw.Tilt += SmoothedTilt;
	Raw.bTiltValid = true;

	// rotation rate -> look. Yaw is the rotation about the neutral "up" axis (turning the body), pitch
	// the rotation about screen-right; both in deg this frame. In Unreal's left-handed motion space a
	// turn to the right is a positive rate about "up", and the back of the phone rising (top edge toward
	// the player) a positive rate about screen-right, which must look up (negative look Y).
	FVector2D RateDeg(FMath::RadiansToDegrees(FVector::DotProduct(Rate, Neutral)), -FMath::RadiansToDegrees(FVector::DotProduct(Rate, NeutralRight)));
	RateDeg = OdysseyGameplay::ApplyDeadZone(RateDeg / 180.f, T.DeadZone * 0.3f) * 180.f;
	SmoothedRate = FMath::Lerp(SmoothedRate, RateDeg, K);
	Raw.SensorLookDeg += SmoothedRate * Dt * T.GyroSensitivity;

	if (CVarGyroDebug.GetValueOnGameThread() != 0 && (DebugClock += Dt) >= 0.25f)
	{
		DebugClock = 0.f;
		UE_LOG(LogOdysseyGameplay, Display, TEXT("gyro %s"), *DescribeSample());
	}
	return SmoothedTilt.Size() > 0.05f || SmoothedRate.Size() > 5.f;
}

// ------------------------------------------------------------------------------------------------
// Test

bool FOdysseyTestProvider::Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw)
{
	bool bActive = !Move.IsNearlyZero() || !Stick2.IsNearlyZero() || !LookDeg.IsNearlyZero() || Pending.Num() > 0;
	Raw.Move += Move;
	Raw.Stick2 += Stick2;
	Raw.PointerLookDeg += LookDeg;
	for (int32 i = 0; i < (int32)EOdysseyVehicleAxis::Count; ++i)
	{
		Raw.Axes[i] += Axes[i];
		bActive |= Axes[i] != 0.f;
	}
	Raw.bRun |= bRun;
	Raw.bFreeLook |= bFreeLook;
	for (EOdysseyControlAction A : Pending)
	{
		Raw.Pressed.AddUnique(A);
	}
	Pending.Reset();
	return bActive;
}

void FOdysseyTestProvider::Reset()
{
	Move = Stick2 = LookDeg = FVector2D::ZeroVector;
	for (float& A : Axes) A = 0.f;
	bRun = bFreeLook = false;
	Pending.Reset();
}
