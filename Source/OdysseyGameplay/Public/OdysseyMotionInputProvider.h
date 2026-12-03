// Input providers: every device the player can control ODYSSEY with sits behind one interface
// (IOdysseyMotionInputProvider). Each provider adds its contribution to a device-neutral
// FOdysseyRawInput every frame; UOdysseyInputRouter turns that into the FOdysseyControlFrame of the
// possessed entity for the active context. Providers never touch gameplay objects.
//
//   KeyboardMouse  remappable keys (UOdysseyInputBindings) + mouse look, free-look on RMB
//   Gamepad        sticks (radial dead zone), triggers, buttons, vibration
//   Touch          UOdysseyTouchControls: sticks, drag-look, context buttons (tap + hold)
//   Gyro           device motion: tilt (calibrated, dead-zoned, smoothed) and rotation rate
//   CameraMotion   opt-in front-camera motion (UOdysseyCameraMotion.h), on-device only
//   Test           automation injection through the same path
#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "OdysseyGameplayTypes.h"

class APlayerController;
class UOdysseyTouchControls;

// Device-neutral input for one frame, before context mapping.
struct ODYSSEYGAMEPLAY_API FOdysseyRawInput
{
	FVector2D Move = FVector2D::ZeroVector;            // left stick / touch stick, x right y forward
	FVector2D Stick2 = FVector2D::ZeroVector;          // right stick / touch right stick, x right y up
	FVector2D PointerLookDeg = FVector2D::ZeroVector;  // mouse / touch drag, degrees this frame (x yaw right, y pitch up)
	FVector2D SensorLookDeg = FVector2D::ZeroVector;   // gyro rate / camera motion, degrees this frame
	FVector2D Tilt = FVector2D::ZeroVector;            // calibrated device tilt, -1..1 (x right, y toward the player = pull)
	bool bTiltValid = false;
	float Axes[(int32)EOdysseyVehicleAxis::Count] = {};
	bool bRun = false;
	bool bFreeLook = false;
	TArray<EOdysseyControlAction, TInlineAllocator<4>> Pressed;
	EOdysseyInputSource Source = EOdysseyInputSource::None;  // the device the player used last

	void AddAxis(EOdysseyVehicleAxis A, float V) { Axes[(int32)A] += V; }
	void Reset() { *this = FOdysseyRawInput(); }
};

// The player's control settings, resolved once per frame by the router.
struct ODYSSEYGAMEPLAY_API FOdysseyInputTuning
{
	EOdysseyInputMode Mode = EOdysseyInputMode::Auto;
	float LookX = 1.f;
	float LookY = 1.f;
	float CameraSensitivity = 1.f;
	float VehicleSensitivity = 1.f;
	float GyroSensitivity = 1.f;
	float DeadZone = 0.12f;
	float MotionSmoothing = 0.5f;   // 0 = raw, 1 = heavy
	float CameraSmoothing = 1.f;    // camera lag multiplier
	bool bInvertX = false;
	bool bInvertY = false;
	bool bGyroEnabled = false;
	bool bCameraMotionEnabled = false;
	bool bReducedMotion = false;
	bool bAutoLevel = true;
	bool bSteeringAssist = true;
	bool bFlightAssist = true;
	bool bStabilization = true;
	float TouchScale = 1.f;
	float TouchOpacity = 1.f;
};

class ODYSSEYGAMEPLAY_API IOdysseyMotionInputProvider
{
public:
	virtual ~IOdysseyMotionInputProvider() = default;
	virtual EOdysseyInputSource GetSource() const = 0;
	// Usable right now (a device exists, a permission is granted, a sensor reports data).
	virtual bool IsAvailable() const = 0;
	// Short human-readable state for Settings / debug ("ready", "no gyroscope", "permission denied").
	virtual FString GetStatus() const { return IsAvailable() ? TEXT("ready") : TEXT("unavailable"); }
	// Add this frame's input for Context. Returns true if the player used this device this frame.
	virtual bool Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw) = 0;
	// Drop any held state (context switch, focus loss, device disconnect).
	virtual void Reset() {}
};

class ODYSSEYGAMEPLAY_API FOdysseyKeyboardMouseProvider : public IOdysseyMotionInputProvider
{
public:
	explicit FOdysseyKeyboardMouseProvider(APlayerController* InPC) : PC(InPC) {}
	virtual EOdysseyInputSource GetSource() const override { return EOdysseyInputSource::KeyboardMouse; }
	virtual bool IsAvailable() const override;
	virtual bool Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw) override;

private:
	TWeakObjectPtr<APlayerController> PC;
};

class ODYSSEYGAMEPLAY_API FOdysseyGamepadProvider : public IOdysseyMotionInputProvider
{
public:
	explicit FOdysseyGamepadProvider(APlayerController* InPC) : PC(InPC) {}
	virtual EOdysseyInputSource GetSource() const override { return EOdysseyInputSource::Gamepad; }
	virtual bool IsAvailable() const override { return bConnected; }
	virtual FString GetStatus() const override { return bConnected ? TEXT("connected") : TEXT("no controller"); }
	virtual bool Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw) override;
	virtual void Reset() override {}
	void SetConnected(bool b) { bConnected = b; }
	// Vibration hook (force feedback); respects the reduced-motion / vibration setting upstream.
	void Vibrate(float Intensity, float Seconds);

private:
	TWeakObjectPtr<APlayerController> PC;
	bool bConnected = false;
};

class ODYSSEYGAMEPLAY_API FOdysseyTouchProvider : public IOdysseyMotionInputProvider
{
public:
	explicit FOdysseyTouchProvider(UOdysseyTouchControls* InTouch);  // out of line: the widget type is only forward-declared here
	virtual EOdysseyInputSource GetSource() const override { return EOdysseyInputSource::Touch; }
	virtual bool IsAvailable() const override;
	virtual bool Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw) override;
	virtual void Reset() override { Pending.Reset(); }
	// Touch button press (from UOdysseyTouchControls::OnPressed), mapped to an action by the router.
	void QueueAction(EOdysseyControlAction A) { Pending.Add(A); }
	UOdysseyTouchControls* GetWidget() const;

private:
	TWeakObjectPtr<UOdysseyTouchControls> Touch;
	TArray<EOdysseyControlAction> Pending;
};

// Gyroscope / accelerometer. Reads APlayerController::GetInputMotionState (or injected samples).
// Motion space (UE 5.5+ Android.UnifyMotionSpace=1): X into the screen, Y to the screen's right,
// Z to the screen's top; gravity is the "up" direction in g, rotation rate in rad/s.
// Tilt and look are measured in a frame built from the calibrated (neutral) pose, so the phone can
// be held upright, at an angle or flat. Output conventions match the touch stick and touch look:
//   tilt X  > 0 : rolled clockwise (right side down)      tilt Y > 0 : top edge tilted away (stick forward)
//   look X  > 0 : turned right (yaw)                       look Y > 0 : look down
// Look follows the "window" model: the view turns where the back of the phone points, so turning the
// phone right looks right and tilting the top edge away (back of the phone toward the floor) looks down.
class ODYSSEYGAMEPLAY_API FOdysseyGyroProvider : public IOdysseyMotionInputProvider
{
public:
	explicit FOdysseyGyroProvider(APlayerController* InPC) : PC(InPC) {}
	virtual EOdysseyInputSource GetSource() const override { return EOdysseyInputSource::Gyro; }
	virtual bool IsAvailable() const override { return bSeenData; }
	virtual FString GetStatus() const override;
	virtual bool Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw) override;
	virtual void Reset() override { SmoothedTilt = FVector2D::ZeroVector; }

	// The current attitude becomes neutral (Settings > Recenter, or the RECENTER button).
	void Recenter() { bRecenterPending = true; }
	// Time with the gyro enabled and no data before it is declared unavailable.
	bool HasTimedOut() const { return !bSeenData && EnabledSeconds > TimeoutSeconds; }
	float TimeoutSeconds = 2.0f;
	float MaxTiltDeg = 28.f;   // tilt for full deflection

	// Tests / devices without engine motion events: feed a sample (gravity in g, rate in rad/s).
	void InjectSample(const FVector& Gravity, const FVector& RotationRate);
	FVector2D GetSmoothedTilt() const { return SmoothedTilt; }
	FVector2D GetSmoothedRate() const { return SmoothedRate; }
	// Last raw sample and the neutral frame (diagnostics: Odyssey.Gameplay.Status, odyssey.gyro.debug).
	FString DescribeSample() const;

private:
	TWeakObjectPtr<APlayerController> PC;
	bool bSeenData = false;
	bool bRecenterPending = true;
	bool bInjected = false;
	float EnabledSeconds = 0.f;
	FVector Neutral = FVector(0, 0, 1);
	FVector NeutralRight = FVector(0, 1, 0);   // screen-right, orthogonal to Neutral
	FVector NeutralAway = FVector(-1, 0, 0);   // in the neutral plane; +: top edge tilted away
	FVector FilteredGravity = FVector(0, 0, 1);
	FVector LastGravity = FVector::ZeroVector;
	FVector LastRate = FVector::ZeroVector;
	float DebugClock = 0.f;
	void SetNeutral(const FVector& Up);
	FVector InjectedGravity = FVector::ZeroVector;
	FVector InjectedRate = FVector::ZeroVector;
	FVector2D SmoothedTilt = FVector2D::ZeroVector;
	FVector2D SmoothedRate = FVector2D::ZeroVector;
};

// Automation: the same router path as a real device.
class ODYSSEYGAMEPLAY_API FOdysseyTestProvider : public IOdysseyMotionInputProvider
{
public:
	virtual EOdysseyInputSource GetSource() const override { return EOdysseyInputSource::Test; }
	virtual bool IsAvailable() const override { return true; }
	virtual bool Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw) override;
	virtual void Reset() override;

	FVector2D Move = FVector2D::ZeroVector;
	FVector2D Stick2 = FVector2D::ZeroVector;
	FVector2D LookDeg = FVector2D::ZeroVector;     // per frame
	float Axes[(int32)EOdysseyVehicleAxis::Count] = {};
	bool bRun = false;
	bool bFreeLook = false;
	TArray<EOdysseyControlAction> Pending;
};
