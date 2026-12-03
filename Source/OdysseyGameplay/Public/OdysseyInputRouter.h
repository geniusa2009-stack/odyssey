// UOdysseyInputRouter (on the player controller): the single place where device input becomes
// gameplay input.  PlayerController -> PossessionManager -> InputRouter -> IOdysseyControllable.
//
// Every frame it polls the providers allowed by the player's input mode, maps the device-neutral
// sample onto the context of whatever is possessed (character / rover / aircraft / rocket / drone),
// applies sensitivity, dead zone and inversion, sends one FOdysseyControlFrame to the controllable
// and routes camera look to AOdysseyPlayerCameraManager. Discrete actions are dispatched once.
// The context follows possession automatically, so the camera and the vehicle never both receive the
// same stick. Input modes that need a sensor fall back to touch (with a notice) when the sensor is
// missing, the permission is denied or the device disconnects; the player never loses control.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "OdysseyCameraMotion.h"
#include "OdysseyGameplayTypes.h"
#include "OdysseyMotionInputProvider.h"

#include "OdysseyInputRouter.generated.h"

class AOdysseyPlayerCameraManager;
class APlayerController;
class IOdysseyControllable;
class UOdysseyPossessionManager;
class UOdysseyTouchControls;

DECLARE_DELEGATE_OneParam(FOdysseyUnhandledTouchButton, FName /*Id*/);

UCLASS(ClassGroup = (Odyssey), meta = (BlueprintSpawnableComponent))
class ODYSSEYGAMEPLAY_API UOdysseyInputRouter : public UActorComponent
{
	GENERATED_BODY()

public:
	UOdysseyInputRouter();

	static UOdysseyInputRouter* FindFor(const AActor* PawnOrController);

	// The on-screen touch layer (phones, or -OdysseyTouch). The router owns its layout per context.
	void SetTouchControls(UOdysseyTouchControls* InTouch);
	UOdysseyTouchControls* GetTouchControls() const;
	// Touch buttons the router does not own ("orbit" in the station) are forwarded here.
	FOdysseyUnhandledTouchButton OnUnhandledTouchButton;

	// --- state ------------------------------------------------------------------------------------
	EOdysseyControlContext GetContext() const { return Context; }
	EOdysseyInputMode GetRequestedMode() const { return Tuning.Mode; }
	EOdysseyInputMode GetEffectiveMode() const { return EffectiveMode; }
	EOdysseyInputSource GetActiveSource() const { return ActiveSource; }
	const FOdysseyControlFrame& GetLastFrame() const { return LastFrame; }
	const FOdysseyInputTuning& GetTuning() const { return Tuning; }
	const FString& GetNotice() const { return Notice; }
	float GetNoticeSecondsLeft() const { return NoticeLeft; }
	int32 GetContextSwitches() const { return ContextSwitches; }
	int32 GetDispatchedActions() const { return DispatchedActions; }
	TArray<FString> DescribeProviders() const;
	// Short control hints for the HUD, built from the live (remappable) bindings.
	FString GetControlHint() const;

	void PushNotice(const FString& Text, float Seconds = 4.f);
	// Run one discrete action exactly as if the player pressed its key / button.
	bool DispatchAction(EOdysseyControlAction Action);
	// Input on/off (menus, account screens); held state is released.
	void SetInputEnabled(bool bEnabled);
	bool IsInputEnabled() const { return bInputEnabled; }

	// --- sensors ----------------------------------------------------------------------------------
	FOdysseyGyroProvider* GetGyro() const { return Gyro.Get(); }
	FOdysseyCameraMotionProvider* GetCameraMotion() const { return CameraMotion.Get(); }
	void RecenterMotion();

	// --- tests / automation -----------------------------------------------------------------------
	FOdysseyTestProvider& TestInput() { return *Test; }
	// Overrides the player's settings for this router (tests, console). Reset with ClearTuningOverride.
	void SetTuningOverride(const FOdysseyInputTuning& T) { TuningOverride = T; bHasOverride = true; }
	void ClearTuningOverride() { bHasOverride = false; }
	void SetCameraMotionBackends(TSharedPtr<IOdysseyCameraPermissionBackend> Permission, TSharedPtr<IOdysseyCameraFrameSource> Source);
	// Run the router for one frame now (tests drive it without the engine tick).
	void StepForTests(float Dt) { RouteFrame(Dt); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	APlayerController* PC() const;
	UOdysseyPossessionManager* Possession() const;
	AOdysseyPlayerCameraManager* Camera() const;
	IOdysseyControllable* Controllable() const;
	void RouteFrame(float Dt);
	void ResolveTuning();
	void ResolveMode(float Dt);
	void OnContextChanged(EOdysseyControlContext Previous);
	void BuildFrame(const FOdysseyRawInput& Raw, float Dt, FOdysseyControlFrame& Out, FVector2D& OutCameraLook);
	void ApplyAssistSettings();
	void BuildTouchLayout();
	void UpdateTouchState();
	void HandleTouchButton(FName Id);
	bool EnterOrExit();
	void HandlePossessionChanged(APawn* Previous, APawn* Current);
	void HandleFeedback(AActor* Source, EOdysseyFeedback Kind, float Value);
	void HandleDeviceConnection(EInputDeviceConnectionState NewState, FPlatformUserId User, FInputDeviceId Device);

	TUniquePtr<FOdysseyKeyboardMouseProvider> Keyboard;
	TUniquePtr<FOdysseyGamepadProvider> Gamepad;
	TUniquePtr<FOdysseyTouchProvider> Touch;
	TUniquePtr<FOdysseyGyroProvider> Gyro;
	TUniquePtr<FOdysseyCameraMotionProvider> CameraMotion;
	TUniquePtr<FOdysseyTestProvider> Test;

	FOdysseyInputTuning Tuning;
	FOdysseyInputTuning TuningOverride;
	bool bHasOverride = false;
	EOdysseyInputMode EffectiveMode = EOdysseyInputMode::Auto;
	EOdysseyControlContext Context = EOdysseyControlContext::None;
	EOdysseyInputSource ActiveSource = EOdysseyInputSource::None;
	FOdysseyControlFrame LastFrame;
	FVector2D MouseStick = FVector2D::ZeroVector;   // mouse as a self-centring attitude stick (rocket)
	FString Notice;
	float NoticeLeft = 0.f;
	bool bGyroFallbackNoticed = false;
	bool bCameraFallbackNoticed = false;
	bool bInputEnabled = true;
	bool bTouchLayoutDirty = true;
	bool bLayoutHadGyro = false;  // gyro availability the touch layout was last built with
	int32 ContextSwitches = 0;
	int32 DispatchedActions = 0;
	FDelegateHandle FeedbackHandle;
	FDelegateHandle DeviceHandle;
	FDelegateHandle PossessionHandle;
	UPROPERTY(Transient) TObjectPtr<UOdysseyTouchControls> TouchWidget;
};
