// AOdysseyPlayerCameraManager: one camera system for everything the player controls. The possessed
// IOdysseyControllable publishes camera profiles (character third person / first person / orbit,
// vehicle cockpit / chase / orbit, rocket external / cockpit, free, cinematic, mobile motion); the
// manager runs the active profile — pivot, arm, look offsets with per-profile pitch / yaw limits and
// sensitivity, position lag relative to the target (no lag-behind at rocket speeds), rotation lag,
// collision sweep, procedural shake hooks (disabled under reduced motion) — and blends smoothly
// between profiles and between possessed entities. C cycles profiles; the choice is remembered per
// control context. When the view target is not the possessed controllable (the station photo tour,
// the space director's cinematic) the engine's default camera logic runs untouched.
#pragma once

#include "Camera/PlayerCameraManager.h"
#include "CoreMinimal.h"
#include "OdysseyGameplayTypes.h"

#include "OdysseyPlayerCameraManager.generated.h"

class IOdysseyControllable;

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyPlayerCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	AOdysseyPlayerCameraManager();

	// Next usable profile of the possessed entity. False if there is only one.
	bool CycleProfile();
	bool SetProfile(FName Id);
	const FOdysseyCameraProfile* GetActiveProfile() const;
	FName GetActiveProfileId() const;
	EOdysseyCameraKind GetActiveKind() const;
	bool IsBlending() const { return BlendT < BlendDuration; }
	bool IsDriving() const { return bDriving; }   // false = engine default camera (tour / director)
	int32 GetFailureCount() const { return Failures; }

	// Look offsets for vehicle profiles (degrees). The character's look goes to its control rotation.
	void AddLookInput(const FVector2D& Degrees);
	void Recenter();
	void AddTrauma(float Amount);
	void ApplyTuning(bool bInReducedMotion, float InSmoothing, bool bInMotionSensor);

	// The view of the last frame (tests / debug overlay).
	const FMinimalViewInfo& GetLastView() const { return LastView; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;

private:
	const TArray<FOdysseyCameraProfile>& ProfilesOf(const IOdysseyControllable* C) const;
	bool IsUsable(const FOdysseyCameraProfile& P) const;
	void SelectFor(APawn* Target, const IOdysseyControllable* C);
	bool ComputeView(APawn* Target, const IOdysseyControllable* C, const FOdysseyCameraProfile& P, float Dt, FMinimalViewInfo& Out);
	void StartBlend(float Seconds);
	void HandleFeedback(AActor* Source, EOdysseyFeedback Kind, float Value);

	TWeakObjectPtr<APawn> CurrentTarget;
	TMap<EOdysseyControlContext, FName> ChosenByContext;
	int32 ActiveIndex = 0;
	FName ActiveId;
	FOdysseyCameraProfile Fallback;
	bool bUsingFallback = false;
	bool bDriving = false;

	float LookYaw = 0.f;
	float LookPitch = 0.f;
	float SinceLook = 10.f;
	float OrbitYaw = 0.f;
	float OrbitPitch = -15.f;
	float CineAngle = 0.f;

	FVector SmoothedOffset = FVector::ZeroVector;
	FQuat SmoothedFollow = FQuat::Identity;
	bool bHaveSmoothed = false;

	FMinimalViewInfo LastView;
	FMinimalViewInfo BlendFrom;
	float BlendT = 1.f;
	float BlendDuration = 0.f;

	float Trauma = 0.f;
	float ShakeClock = 0.f;
	bool bReducedMotion = false;
	float Smoothing = 1.f;
	bool bMotionSensor = false;
	int32 Failures = 0;
	FDelegateHandle FeedbackHandle;
};
