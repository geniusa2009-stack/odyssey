// Optional camera-motion control (Settings > Controls > Camera Motion Control).
//
// Privacy contract (enforced here, documented in Docs/GAMEPLAY_CONTROLS.md):
//   * never active unless the player turned it on AND chose the Camera Motion input mode;
//   * the OS camera permission is requested only after that explicit choice, never at start-up;
//   * frames are tiny luma-only images (<= 160x120) processed in memory on the device; only the most
//     recent frame is kept; nothing is recorded, stored, uploaded or sent to the backend;
//   * the estimator measures global image motion (block matching) — there is no face detection,
//     no identity or face recognition, no landmarks, no person data of any kind;
//   * permission denied / no camera / camera error -> the provider reports unavailable and the router
//     falls back to touch, with a notice.
#pragma once

#include "CoreMinimal.h"
#include "OdysseyMotionInputProvider.h"

enum class EOdysseyCameraPermission : uint8
{
	Unknown,      // not asked yet
	Requesting,   // OS dialog showing
	Granted,
	Denied,
	Unsupported   // no camera / platform without camera motion
};

class ODYSSEYGAMEPLAY_API IOdysseyCameraPermissionBackend
{
public:
	virtual ~IOdysseyCameraPermissionBackend() = default;
	virtual EOdysseyCameraPermission GetStatus() const = 0;
	// Shows the OS permission dialog; OnDone(bGranted) may arrive on a later frame.
	virtual void Request(TFunction<void(bool)> OnDone) = 0;
};

class ODYSSEYGAMEPLAY_API IOdysseyCameraFrameSource
{
public:
	virtual ~IOdysseyCameraFrameSource() = default;
	virtual bool Start() = 0;
	virtual void Stop() = 0;
	virtual bool IsRunning() const = 0;
	// Latest luma frame (row-major, W*H bytes). Returns false if no new frame since FrameIndex.
	virtual bool GetLatestFrame(TArray<uint8>& OutLuma, int32& OutW, int32& OutH, uint64& InOutFrameIndex) = 0;
	// Clockwise rotation (0/90/180/270) that turns the frame into the camera's own upright view on the
	// current screen orientation (camera sensors are mounted rotated; landscape left/right differ).
	virtual int32 GetRotationDegrees() const { return 0; }
};

// Global translation between two luma frames by coarse block matching (SAD) with sub-pixel refinement.
struct ODYSSEYGAMEPLAY_API FOdysseyMotionEstimator
{
	int32 SearchRadius = 4;     // pixels at the working resolution
	int32 WorkW = 40;
	int32 WorkH = 30;
	// Estimated shift of Current relative to Previous (pixels at the working resolution) and a 0..1
	// confidence (texture / match quality). Returns false if the frames are unusable.
	bool Estimate(const TArray<uint8>& Previous, const TArray<uint8>& Current, int32 W, int32 H, FVector2D& OutShift, float& OutConfidence, float* OutVariance = nullptr) const;
	// A shift measured in frame pixels (x right, y down) expressed on the screen after the frame is
	// rotated clockwise by Degrees (0/90/180/270).
	static FVector2D RotateShift(const FVector2D& Shift, int32 Degrees);
	static void Downsample(const TArray<uint8>& In, int32 W, int32 H, int32 OW, int32 OH, TArray<uint8>& Out);
};

class ODYSSEYGAMEPLAY_API FOdysseyCameraMotionProvider : public IOdysseyMotionInputProvider
{
public:
	FOdysseyCameraMotionProvider(TSharedPtr<IOdysseyCameraPermissionBackend> InPermission, TSharedPtr<IOdysseyCameraFrameSource> InSource);
	virtual ~FOdysseyCameraMotionProvider() override;

	virtual EOdysseyInputSource GetSource() const override { return EOdysseyInputSource::CameraMotion; }
	virtual bool IsAvailable() const override { return bActive; }
	virtual FString GetStatus() const override;
	virtual bool Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw) override;
	virtual void Reset() override { Velocity = FVector2D::ZeroVector; }

	// The player's explicit choice (settings + Camera Motion mode). Turning it on may show the OS
	// permission dialog; turning it off stops the camera immediately.
	void SetEnabled(bool bEnable);
	bool IsEnabled() const { return bEnabled; }
	bool WasDenied() const { return Permission.IsValid() && Permission->GetStatus() == EOdysseyCameraPermission::Denied; }
	bool IsUnsupported() const { return !Source.IsValid() || !Permission.IsValid() || Permission->GetStatus() == EOdysseyCameraPermission::Unsupported; }
	bool IsCameraRunning() const { return Source.IsValid() && Source->IsRunning(); }
	// Opted in and permitted, but the camera does not deliver (in use by another app, hardware error).
	bool HasFailed() const { return bEnabled && Permission.IsValid() && Permission->GetStatus() == EOdysseyCameraPermission::Granted && !bActive; }
	int32 GetFramesProcessed() const { return FramesProcessed; }
	// Diagnostics (status line, odyssey.cammotion.debug): last measured shift on screen, confidence,
	// image variance (texture), frame rotation and the current look velocity.
	FString DescribeLastFrame() const;
	float DegreesPerPixel = 1.6f;   // working-resolution pixel -> look degrees

	// Platform defaults: Android front camera (JNI) or unsupported elsewhere.
	static TSharedPtr<IOdysseyCameraPermissionBackend> MakePlatformPermission();
	static TSharedPtr<IOdysseyCameraFrameSource> MakePlatformSource();

private:
	void StartCamera();
	void StopCamera();
	TSharedPtr<IOdysseyCameraPermissionBackend> Permission;
	TSharedPtr<IOdysseyCameraFrameSource> Source;
	FOdysseyMotionEstimator Estimator;
	TArray<uint8> Prev;
	TArray<uint8> Cur;
	uint64 FrameIndex = 0;
	int32 FramesProcessed = 0;
	bool bEnabled = false;
	bool bActive = false;
	bool bRequested = false;
	FVector2D Velocity = FVector2D::ZeroVector;
	FVector2D LastShift = FVector2D::ZeroVector;
	float LastConfidence = 0.f;
	float LastVariance = 0.f;
	int32 LastRotation = 0;
	float DebugClock = 0.f;
	TSharedPtr<bool> AliveToken;
};
