// Unit tests of the universal gameplay layer that need no world (run in any map):
//
//   UnrealEditor-Cmd Odyssey.uproject -nullrhi -unattended -nosound
//       -ExecCmds="Automation RunTests Odyssey.Gameplay.Unit; Quit" -TestExit="Automation Test Queue Empty"
//
// Dead zones, control-frame idling, gyro calibration / dead zone / inversion / timeout (gyro
// unavailable), camera-motion permission denied / unsupported / granted, the block-matching motion
// estimator on a synthetic shifted image, and that every control context has default bindings.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "OdysseyCameraMotion.h"
#include "OdysseyGameplayTypes.h"
#include "OdysseyInputBindings.h"
#include "OdysseyMotionInputProvider.h"

namespace OdysseyGameplayUnit
{
	struct FFakePermission : IOdysseyCameraPermissionBackend
	{
		EOdysseyCameraPermission Status = EOdysseyCameraPermission::Unknown;
		bool bGrantOnRequest = false;
		int32 Requests = 0;
		virtual EOdysseyCameraPermission GetStatus() const override { return Status; }
		virtual void Request(TFunction<void(bool)> OnDone) override
		{
			++Requests;
			Status = bGrantOnRequest ? EOdysseyCameraPermission::Granted : EOdysseyCameraPermission::Denied;
			OnDone(bGrantOnRequest);
		}
	};

	// Synthetic camera: a textured 160x120 luma image that moves ShiftX pixels per frame.
	struct FFakeCamera : IOdysseyCameraFrameSource
	{
		bool bRunning = false;
		int32 Starts = 0;
		int32 Stops = 0;
		uint64 Index = 0;
		int32 ShiftX = 0;
		int32 Offset = 0;
		virtual bool Start() override { bRunning = true; ++Starts; return true; }
		virtual void Stop() override { bRunning = false; ++Stops; }
		virtual bool IsRunning() const override { return bRunning; }
		virtual bool GetLatestFrame(TArray<uint8>& Out, int32& W, int32& H, uint64& InOut) override
		{
			if (!bRunning) return false;
			++Index;
			Offset += ShiftX;
			W = 160;
			H = 120;
			Out.SetNumUninitialized(W * H);
			for (int32 y = 0; y < H; ++y)
			{
				for (int32 x = 0; x < W; ++x)
				{
					const int32 X = x + Offset;
					Out[y * W + x] = (uint8)(128 + 60 * FMath::Sin(X * 0.21f) * FMath::Cos(y * 0.17f) + 40 * FMath::Sin((X + y) * 0.05f));
				}
			}
			InOut = Index;
			return true;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGameplayUnitTest, "Odyssey.Gameplay.Unit",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOdysseyGameplayUnitTest::RunTest(const FString& Parameters)
{
	using namespace OdysseyGameplayUnit;

	// --- dead zone ------------------------------------------------------------------------------
	TestEqual(TEXT("dead zone swallows small input"), OdysseyGameplay::ApplyDeadZone(0.1f, 0.18f), 0.f);
	TestTrue(TEXT("dead zone rescales to full range"), FMath::IsNearlyEqual(OdysseyGameplay::ApplyDeadZone(1.f, 0.18f), 1.f, 1e-4f));
	TestTrue(TEXT("dead zone keeps sign"), OdysseyGameplay::ApplyDeadZone(-0.6f, 0.18f) < 0.f);
	TestTrue(TEXT("radial dead zone"), OdysseyGameplay::ApplyDeadZone(FVector2D(0.1, 0.1), 0.18f).IsZero());
	FOdysseyControlFrame F;
	TestTrue(TEXT("empty frame is idle"), F.IsIdle());
	F.SetAxis(EOdysseyVehicleAxis::Throttle, 0.5f);
	TestFalse(TEXT("frame with throttle is not idle"), F.IsIdle());
	F.AddAxis(EOdysseyVehicleAxis::Throttle, 0.9f);
	TestEqual(TEXT("AddAxis clamps"), F.Axis(EOdysseyVehicleAxis::Throttle), 1.f);

	// --- gyro -----------------------------------------------------------------------------------
	FOdysseyInputTuning T;
	T.bGyroEnabled = true;
	T.GyroSensitivity = 1.f;
	T.DeadZone = 0.1f;
	T.MotionSmoothing = 0.f;
	{
		FOdysseyGyroProvider G(nullptr);
		FOdysseyRawInput Raw;
		for (int32 i = 0; i < 150; ++i) G.Poll(1.f / 60.f, T, EOdysseyControlContext::Aircraft, Raw);
		TestTrue(TEXT("gyro without data times out (gyro unavailable)"), G.HasTimedOut());
		TestFalse(TEXT("gyro without data is unavailable"), G.IsAvailable());
	}
	{
		FOdysseyGyroProvider G(nullptr);
		FOdysseyRawInput Raw;
		// device held at a natural angle -> calibrated as neutral
		const FVector Held = FVector(0.0, -0.5, -0.866).GetSafeNormal();
		for (int32 i = 0; i < 60; ++i)
		{
			G.InjectSample(Held, FVector::ZeroVector);
			Raw = FOdysseyRawInput();
			G.Poll(1.f / 60.f, T, EOdysseyControlContext::Aircraft, Raw);
		}
		TestTrue(TEXT("gyro with data is available"), G.IsAvailable());
		TestTrue(TEXT("gyro calibrated: neutral hold gives no tilt"), G.GetSmoothedTilt().Size() < 0.05);
		// tilt 20 degrees about the device's long axis
		const FVector Tilted = FQuat(FVector(0, 1, 0), FMath::DegreesToRadians(20.f)).RotateVector(Held);
		for (int32 i = 0; i < 120; ++i)
		{
			G.InjectSample(Tilted, FVector::ZeroVector);
			Raw = FOdysseyRawInput();
			G.Poll(1.f / 60.f, T, EOdysseyControlContext::Aircraft, Raw);
		}
		const FVector2D Tilt = G.GetSmoothedTilt();
		AddInfo(FString::Printf(TEXT("gyro tilt after 20 deg: %s"), *Tilt.ToString()));
		TestTrue(TEXT("gyro tilt produces control"), Tilt.Size() > 0.3);
		TestTrue(TEXT("gyro reports tilt as valid"), Raw.bTiltValid);
		// inversion flips the sign
		FOdysseyInputTuning TI = T;
		TI.bInvertX = true;
		TI.bInvertY = true;
		FOdysseyGyroProvider G2(nullptr);
		for (int32 i = 0; i < 60; ++i) { G2.InjectSample(Held, FVector::ZeroVector); FOdysseyRawInput R2; G2.Poll(1.f / 60.f, TI, EOdysseyControlContext::Aircraft, R2); }
		for (int32 i = 0; i < 120; ++i) { G2.InjectSample(Tilted, FVector::ZeroVector); FOdysseyRawInput R2; G2.Poll(1.f / 60.f, TI, EOdysseyControlContext::Aircraft, R2); }
		TestTrue(TEXT("gyro inversion flips the dominant axis"), FVector2D::DotProduct(G2.GetSmoothedTilt(), Tilt) < 0.0);
		// recentre: the tilted pose becomes neutral
		G.Recenter();
		for (int32 i = 0; i < 120; ++i) { G.InjectSample(Tilted, FVector::ZeroVector); Raw = FOdysseyRawInput(); G.Poll(1.f / 60.f, T, EOdysseyControlContext::Aircraft, Raw); }
		TestTrue(TEXT("gyro recenter zeroes the current pose"), G.GetSmoothedTilt().Size() < 0.05);
		// small wobble inside the dead zone gives nothing
		const FVector Wobble = FQuat(FVector(0, 1, 0), FMath::DegreesToRadians(1.5f)).RotateVector(Tilted);
		for (int32 i = 0; i < 120; ++i) { G.InjectSample(Wobble, FVector::ZeroVector); Raw = FOdysseyRawInput(); G.Poll(1.f / 60.f, T, EOdysseyControlContext::Aircraft, Raw); }
		TestTrue(TEXT("gyro dead zone filters hand tremor"), G.GetSmoothedTilt().Size() < 0.02);
		// disabled gyro produces no input
		FOdysseyInputTuning TOff = T;
		TOff.bGyroEnabled = false;
		Raw = FOdysseyRawInput();
		G.InjectSample(Tilted, FVector(0, 0, 3));
		G.Poll(1.f / 60.f, TOff, EOdysseyControlContext::Aircraft, Raw);
		TestTrue(TEXT("disabled gyro gives no tilt"), Raw.Tilt.IsZero() && Raw.SensorLookDeg.IsZero());
	}

	// --- camera motion: privacy + permission ------------------------------------------------------
	{
		TSharedPtr<FFakePermission> P = MakeShared<FFakePermission>();
		TSharedPtr<FFakeCamera> Cam = MakeShared<FFakeCamera>();
		FOdysseyCameraMotionProvider M(P, Cam);
		FOdysseyInputTuning TC = T;
		TC.bCameraMotionEnabled = true;
		FOdysseyRawInput Raw;
		M.Poll(1.f / 60.f, TC, EOdysseyControlContext::Character, Raw);
		TestEqual(TEXT("camera never starts before the player opts in"), Cam->Starts, 0);
		TestEqual(TEXT("no permission request before opt-in"), P->Requests, 0);
		M.SetEnabled(true);  // player opts in; the OS dialog is denied
		TestEqual(TEXT("one explicit permission request on opt-in"), P->Requests, 1);
		TestTrue(TEXT("camera permission denied is reported"), M.WasDenied());
		TestFalse(TEXT("camera motion unavailable when denied"), M.IsAvailable());
		TestEqual(TEXT("camera not started when denied"), Cam->Starts, 0);
		for (int32 i = 0; i < 30; ++i) M.Poll(1.f / 60.f, TC, EOdysseyControlContext::Character, Raw);
		TestEqual(TEXT("denied permission is not re-requested silently"), P->Requests, 1);
	}
	{
		TSharedPtr<FFakePermission> P = MakeShared<FFakePermission>();
		P->bGrantOnRequest = true;
		TSharedPtr<FFakeCamera> Cam = MakeShared<FFakeCamera>();
		Cam->ShiftX = 2;  // the scene moves 2 px/frame at 160x120 (0.5 px at the working size)
		FOdysseyCameraMotionProvider M(P, Cam);
		FOdysseyInputTuning TC = T;
		TC.bCameraMotionEnabled = true;
		M.SetEnabled(true);
		TestTrue(TEXT("granted: camera running"), M.IsCameraRunning());
		FVector2D Sum = FVector2D::ZeroVector;
		for (int32 i = 0; i < 40; ++i)
		{
			FOdysseyRawInput Raw;
			M.Poll(1.f / 30.f, TC, EOdysseyControlContext::Character, Raw);
			Sum += Raw.SensorLookDeg;
		}
		AddInfo(FString::Printf(TEXT("camera motion: %d frames, look sum %s"), M.GetFramesProcessed(), *Sum.ToString()));
		TestTrue(TEXT("camera motion processes frames"), M.GetFramesProcessed() > 10);
		TestTrue(TEXT("camera motion turns image motion into look"), FMath::Abs(Sum.X) > 1.0);
		M.SetEnabled(false);
		TestFalse(TEXT("disabling stops the camera immediately"), Cam->IsRunning());
		TestTrue(TEXT("camera stopped once"), Cam->Stops >= 1);
	}
	{
		FOdysseyCameraMotionProvider M(nullptr, nullptr);
		M.SetEnabled(true);
		TestTrue(TEXT("no camera backend = unsupported"), M.IsUnsupported());
		TestFalse(TEXT("unsupported camera motion is unavailable"), M.IsAvailable());
	}
	{
		// estimator: a known horizontal shift is found, a flat image has no confidence
		FOdysseyMotionEstimator E;
		FFakeCamera Cam;
		Cam.bRunning = true;
		TArray<uint8> A, B;
		int32 W, H;
		uint64 Idx = 0;
		Cam.GetLatestFrame(A, W, H, Idx);
		Cam.Offset += 8;  // 8 px at 160 wide = 2 px at 40 wide
		Cam.GetLatestFrame(B, W, H, Idx);
		FVector2D Shift;
		float Conf = 0.f;
		const bool bOk = E.Estimate(A, B, W, H, Shift, Conf);
		AddInfo(FString::Printf(TEXT("estimator shift %s confidence %.2f"), *Shift.ToString(), Conf));
		TestTrue(TEXT("estimator finds a shift on a textured image"), bOk && FMath::Abs(FMath::Abs(Shift.X) - 2.0) < 0.6 && FMath::Abs(Shift.Y) < 0.6);
		TArray<uint8> Flat;
		Flat.Init(120, W * H);
		TestFalse(TEXT("estimator refuses a textureless image"), E.Estimate(Flat, Flat, W, H, Shift, Conf));
		// sensor mounting: a shift to the right in the frame is down on screen after a 90 deg clockwise turn
		TestTrue(TEXT("frame rotation 90 maps +x to +y"), FOdysseyMotionEstimator::RotateShift(FVector2D(2, 0), 90).Equals(FVector2D(0, 2)));
		TestTrue(TEXT("frame rotation 270 maps +x to -y"), FOdysseyMotionEstimator::RotateShift(FVector2D(2, 0), 270).Equals(FVector2D(0, -2)));
		TestTrue(TEXT("frame rotation 180 reverses"), FOdysseyMotionEstimator::RotateShift(FVector2D(1, -3), 180).Equals(FVector2D(-1, 3)));
	}

	// --- bindings ---------------------------------------------------------------------------------
	const UOdysseyInputBindings* Bind = GetDefault<UOdysseyInputBindings>();
	const EOdysseyControlContext Contexts[] = {EOdysseyControlContext::Character, EOdysseyControlContext::Rover, EOdysseyControlContext::Aircraft, EOdysseyControlContext::Rocket, EOdysseyControlContext::Drone};
	for (const EOdysseyControlContext C : Contexts)
	{
		const TArray<FKey> Keys = Bind->KeysFor(C, EOdysseyControlAction::EnterExit);
		TestTrue(FString::Printf(TEXT("%s has an enter/exit binding"), *OdysseyGameplay::ContextName(C)), Keys.Num() > 0);
		TestTrue(FString::Printf(TEXT("%s has a camera binding"), *OdysseyGameplay::ContextName(C)), Bind->KeysFor(C, EOdysseyControlAction::CycleCamera).Num() > 0);
	}
	TestTrue(TEXT("rocket autopilot is bound"), Bind->KeysFor(EOdysseyControlContext::Rocket, EOdysseyControlAction::AutopilotToggle).Num() > 0);
	TestTrue(TEXT("aircraft gear is bound"), Bind->KeysFor(EOdysseyControlContext::Aircraft, EOdysseyControlAction::GearToggle).Num() > 0);
	return true;
}

#endif
