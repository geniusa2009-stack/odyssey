#include "OdysseyCameraMotion.h"

#include "HAL/IConsoleManager.h"

#if PLATFORM_ANDROID
#include "AndroidPermissionCallbackProxy.h"
#include "AndroidPermissionFunctionLibrary.h"
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#include "Async/Async.h"
#include "HAL/PlatformTime.h"
#endif

// ------------------------------------------------------------------------------------------------
// Estimator

void FOdysseyMotionEstimator::Downsample(const TArray<uint8>& In, int32 W, int32 H, int32 OW, int32 OH, TArray<uint8>& Out)
{
	Out.SetNumUninitialized(OW * OH);
	for (int32 y = 0; y < OH; ++y)
	{
		const int32 Y0 = y * H / OH, Y1 = FMath::Max(Y0 + 1, (y + 1) * H / OH);
		for (int32 x = 0; x < OW; ++x)
		{
			const int32 X0 = x * W / OW, X1 = FMath::Max(X0 + 1, (x + 1) * W / OW);
			uint32 Sum = 0, N = 0;
			for (int32 yy = Y0; yy < Y1; ++yy)
			{
				for (int32 xx = X0; xx < X1; ++xx)
				{
					Sum += In[yy * W + xx];
					++N;
				}
			}
			Out[y * OW + x] = (uint8)(Sum / FMath::Max(1u, N));
		}
	}
}

FVector2D FOdysseyMotionEstimator::RotateShift(const FVector2D& S, int32 Degrees)
{
	switch (((Degrees % 360) + 360) % 360)
	{
	case 90: return FVector2D(-S.Y, S.X);   // image coordinates: x right, y down
	case 180: return FVector2D(-S.X, -S.Y);
	case 270: return FVector2D(S.Y, -S.X);
	default: return S;
	}
}

bool FOdysseyMotionEstimator::Estimate(const TArray<uint8>& Previous, const TArray<uint8>& Current, int32 W, int32 H, FVector2D& OutShift, float& OutConfidence, float* OutVariance) const
{
	OutShift = FVector2D::ZeroVector;
	OutConfidence = 0.f;
	if (W <= 0 || H <= 0 || Previous.Num() != W * H || Current.Num() != W * H)
	{
		return false;
	}
	TArray<uint8> A, B;
	Downsample(Previous, W, H, WorkW, WorkH, A);
	Downsample(Current, W, H, WorkW, WorkH, B);
	const int32 R = SearchRadius;
	// texture check: a flat image (covered lens, darkness) gives no reliable motion
	double Mean = 0, Var = 0;
	for (uint8 V : A) Mean += V;
	Mean /= A.Num();
	for (uint8 V : A) Var += FMath::Square(V - Mean);
	Var /= A.Num();
	if (OutVariance)
	{
		*OutVariance = (float)Var;
	}
	if (Var < 20.0)
	{
		return false;
	}
	auto Sad = [&](int32 Dx, int32 Dy)
	{
		uint64 S = 0;
		int32 N = 0;
		for (int32 y = R; y < WorkH - R; ++y)
		{
			for (int32 x = R; x < WorkW - R; ++x)
			{
				S += FMath::Abs((int32)A[y * WorkW + x] - (int32)B[(y + Dy) * WorkW + (x + Dx)]);
				++N;
			}
		}
		return (double)S / FMath::Max(1, N);
	};
	double Best = TNumericLimits<double>::Max(), Worst = 0;
	int32 BX = 0, BY = 0;
	TArray<double> Grid;
	Grid.SetNumZeroed((2 * R + 1) * (2 * R + 1));
	for (int32 dy = -R; dy <= R; ++dy)
	{
		for (int32 dx = -R; dx <= R; ++dx)
		{
			const double S = Sad(dx, dy);
			Grid[(dy + R) * (2 * R + 1) + (dx + R)] = S;
			Worst = FMath::Max(Worst, S);
			if (S < Best)
			{
				Best = S;
				BX = dx;
				BY = dy;
			}
		}
	}
	// parabolic sub-pixel refinement around the best match
	auto At = [&](int32 dx, int32 dy) { return Grid[(dy + R) * (2 * R + 1) + (dx + R)]; };
	double Sx = BX, Sy = BY;
	if (BX > -R && BX < R)
	{
		const double L = At(BX - 1, BY), C = At(BX, BY), Rr = At(BX + 1, BY);
		const double Den = L - 2 * C + Rr;
		if (Den > 1e-6) Sx += 0.5 * (L - Rr) / Den;
	}
	if (BY > -R && BY < R)
	{
		const double U = At(BX, BY - 1), C = At(BX, BY), D = At(BX, BY + 1);
		const double Den = U - 2 * C + D;
		if (Den > 1e-6) Sy += 0.5 * (U - D) / Den;
	}
	OutShift = FVector2D(Sx, Sy);
	OutConfidence = Worst > 0 ? (float)FMath::Clamp(1.0 - Best / Worst, 0.0, 1.0) : 0.f;
	return true;
}

// ------------------------------------------------------------------------------------------------
// Platform backends

namespace
{
	class FUnsupportedPermission final : public IOdysseyCameraPermissionBackend
	{
	public:
		virtual EOdysseyCameraPermission GetStatus() const override { return EOdysseyCameraPermission::Unsupported; }
		virtual void Request(TFunction<void(bool)> OnDone) override { if (OnDone) OnDone(false); }
	};

#if PLATFORM_ANDROID
	const FString CameraPermission = TEXT("android.permission.CAMERA");

	class FAndroidCameraPermission final : public IOdysseyCameraPermissionBackend
	{
	public:
		virtual ~FAndroidCameraPermission() override { *State->bAlive = false; }
		virtual EOdysseyCameraPermission GetStatus() const override
		{
			if (State->bRequesting) return EOdysseyCameraPermission::Requesting;
			if (IsGranted()) return EOdysseyCameraPermission::Granted;
			return State->bAsked ? EOdysseyCameraPermission::Denied : EOdysseyCameraPermission::Unknown;
		}
		virtual void Request(TFunction<void(bool)> OnDone) override
		{
			if (IsGranted(true))
			{
				if (OnDone) OnDone(true);
				return;
			}
			UAndroidPermissionCallbackProxy* Proxy = UAndroidPermissionFunctionLibrary::AcquirePermissions({CameraPermission});
			if (!Proxy)
			{
				State->bAsked = true;
				if (OnDone) OnDone(false);
				return;
			}
			State->bRequesting = true;
			// The proxy is one engine-wide object that outlives this backend (map changes recreate the
			// router). The handler therefore holds only shared state, answers only for CAMERA, and is
			// unbound after the first answer, so no stale handler survives into a later request.
			// It must never unbind itself inside the broadcast: Remove() destroys the running lambda and
			// its captures, and touching them afterwards crashed a Galaxy A55 (SIGBUS on freed memory)
			// right after the player denied the permission. The removal runs in the game-thread task.
			TSharedRef<FState> S = State;
			TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
			TSharedRef<bool> bAnswered = MakeShared<bool>(false);
			TWeakObjectPtr<UAndroidPermissionCallbackProxy> WeakProxy(Proxy);
			*Handle = Proxy->OnPermissionsGrantedDelegate.AddLambda([S, Handle, bAnswered, WeakProxy, OnDone](const TArray<FString>& Perms, const TArray<bool>& Granted)
			{
				const int32 Index = Perms.IndexOfByKey(CameraPermission);
				if (Index == INDEX_NONE || *bAnswered)
				{
					return;  // someone else's permission request, or already answered
				}
				*bAnswered = true;
				const bool bOk = Granted.IsValidIndex(Index) && Granted[Index];
				AsyncTask(ENamedThreads::GameThread, [S, Handle, WeakProxy, OnDone, bOk]()
				{
					if (UAndroidPermissionCallbackProxy* P = WeakProxy.Get())
					{
						P->OnPermissionsGrantedDelegate.Remove(*Handle);
					}
					S->bRequesting = false;
					S->bAsked = true;
					S->bGranted = bOk;
					if (*S->bAlive && OnDone) OnDone(bOk);
				});
			});
		}
	private:
		// The permission is polled every frame. CheckPermission is a JNI call that also writes a log line,
		// about 100 a second on a Galaxy A55 in CAMERA MOTION mode. So the answer is cached: once granted it
		// stays granted (Android kills the app when the player revokes it), and a missing grant is
		// re-checked at most once a second (the player may grant it in system settings meanwhile).
		bool IsGranted(bool bForce = false) const
		{
			if (State->bGranted) return true;
			const double Now = FPlatformTime::Seconds();
			if (bForce || Now - State->LastCheckSeconds >= 1.0)
			{
				State->LastCheckSeconds = Now;
				State->bGranted = UAndroidPermissionFunctionLibrary::CheckPermission(CameraPermission);
			}
			return State->bGranted;
		}
		struct FState
		{
			bool bRequesting = false;
			bool bAsked = false;
			bool bGranted = false;
			double LastCheckSeconds = -1000.0;
			TSharedRef<bool> bAlive = MakeShared<bool>(true);
		};
		TSharedRef<FState> State = MakeShared<FState>();
	};

	// JNI bridge to OdysseyCameraMotion.java (OdysseyGameplay_UPL.xml): 160x120 front-camera luma.
	class FAndroidCameraSource final : public IOdysseyCameraFrameSource
	{
	public:
		virtual bool Start() override
		{
			if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
			{
				static jmethodID M = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_OdysseyCamMotionStart", "()Z", false);
				bRunning = M && FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, M);
			}
			return bRunning;
		}
		virtual void Stop() override
		{
			if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
			{
				static jmethodID M = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_OdysseyCamMotionStop", "()V", false);
				if (M) FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, M);
			}
			bRunning = false;
		}
		virtual bool IsRunning() const override { return bRunning; }
		virtual bool GetLatestFrame(TArray<uint8>& Out, int32& W, int32& H, uint64& InOutIndex) override
		{
			JNIEnv* Env = FAndroidApplication::GetJavaEnv();
			if (!Env || !bRunning) return false;
			static jmethodID IndexM = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_OdysseyCamMotionFrameIndex", "()J", false);
			static jmethodID FrameM = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_OdysseyCamMotionFrame", "()[B", false);
			if (!IndexM || !FrameM) return false;
			const uint64 Index = (uint64)FJavaWrapper::CallLongMethod(Env, FJavaWrapper::GameActivityThis, IndexM);
			if (Index == InOutIndex) return false;
			jbyteArray Arr = (jbyteArray)FJavaWrapper::CallObjectMethod(Env, FJavaWrapper::GameActivityThis, FrameM);
			if (!Arr) return false;
			const jsize N = Env->GetArrayLength(Arr);
			if (N != 160 * 120) { Env->DeleteLocalRef(Arr); return false; }
			Out.SetNumUninitialized(N);
			Env->GetByteArrayRegion(Arr, 0, N, reinterpret_cast<jbyte*>(Out.GetData()));
			Env->DeleteLocalRef(Arr);
			W = 160;
			H = 120;
			InOutIndex = Index;
			static jmethodID RotM = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_OdysseyCamMotionRotation", "()I", false);
			if (RotM)
			{
				Rotation = (int32)FJavaWrapper::CallIntMethod(Env, FJavaWrapper::GameActivityThis, RotM);
			}
			return true;
		}
		virtual int32 GetRotationDegrees() const override { return Rotation; }
	private:
		bool bRunning = false;
		int32 Rotation = 0;
	};
#endif
}

TSharedPtr<IOdysseyCameraPermissionBackend> FOdysseyCameraMotionProvider::MakePlatformPermission()
{
#if PLATFORM_ANDROID
	return MakeShared<FAndroidCameraPermission>();
#else
	return MakeShared<FUnsupportedPermission>();
#endif
}

TSharedPtr<IOdysseyCameraFrameSource> FOdysseyCameraMotionProvider::MakePlatformSource()
{
#if PLATFORM_ANDROID
	return MakeShared<FAndroidCameraSource>();
#else
	return nullptr;
#endif
}

// ------------------------------------------------------------------------------------------------
// Provider

FOdysseyCameraMotionProvider::FOdysseyCameraMotionProvider(TSharedPtr<IOdysseyCameraPermissionBackend> InPermission, TSharedPtr<IOdysseyCameraFrameSource> InSource)
	: Permission(InPermission), Source(InSource), AliveToken(MakeShared<bool>(true))
{
}

FOdysseyCameraMotionProvider::~FOdysseyCameraMotionProvider()
{
	*AliveToken = false;
	StopCamera();
}

namespace
{
	TAutoConsoleVariable<int32> CVarCamMotionDebug(TEXT("odyssey.cammotion.debug"), 0,
		TEXT("1: log camera-motion frames, shift, confidence, texture and look velocity four times a second (device testing)"));
	TAutoConsoleVariable<int32> CVarCamMotionRotation(TEXT("odyssey.cammotion.rotation"), -1,
		TEXT("-1: frame rotation from the device (default); 0/90/180/270: override (device testing)"));
}

FString FOdysseyCameraMotionProvider::DescribeLastFrame() const
{
	return FString::Printf(TEXT("%d frames, rotation %d, shift %s px, confidence %.2f, texture %.0f, look %s deg/frame"), FramesProcessed, LastRotation,
		*LastShift.ToString(), LastConfidence, LastVariance, *Velocity.ToString());
}

FString FOdysseyCameraMotionProvider::GetStatus() const
{
	if (IsUnsupported()) return TEXT("camera motion not supported on this device");
	if (!bEnabled) return TEXT("off");
	switch (Permission->GetStatus())
	{
	case EOdysseyCameraPermission::Requesting: return TEXT("waiting for camera permission");
	case EOdysseyCameraPermission::Denied: return TEXT("camera permission denied");
	default: break;
	}
	return bActive ? FString::Printf(TEXT("active (on-device), %d frames"), FramesProcessed) : TEXT("starting");
}

void FOdysseyCameraMotionProvider::SetEnabled(bool bEnable)
{
	if (bEnable == bEnabled)
	{
		return;
	}
	bEnabled = bEnable;
	if (!bEnable)
	{
		StopCamera();
		bRequested = false;
		UE_LOG(LogOdysseyGameplay, Log, TEXT("camera motion: off (camera released)"));
		return;
	}
	if (IsUnsupported())
	{
		UE_LOG(LogOdysseyGameplay, Log, TEXT("camera motion: unsupported here"));
		return;
	}
	if (Permission->GetStatus() == EOdysseyCameraPermission::Granted)
	{
		StartCamera();
		return;
	}
	if (!bRequested)
	{
		bRequested = true;  // one explicit request per opt-in; never re-prompts in a loop
		TWeakPtr<bool> Alive = AliveToken;
		UE_LOG(LogOdysseyGameplay, Log, TEXT("camera motion: requesting camera permission (player opted in)"));
		Permission->Request([this, Alive](bool bGranted)
		{
			if (!Alive.IsValid() || !*Alive.Pin())
			{
				return;
			}
			UE_LOG(LogOdysseyGameplay, Log, TEXT("camera motion: permission %s"), bGranted ? TEXT("granted") : TEXT("denied"));
			if (bGranted && bEnabled)
			{
				StartCamera();
			}
		});
	}
}

void FOdysseyCameraMotionProvider::StartCamera()
{
	if (Source.IsValid() && !Source->IsRunning())
	{
		bActive = Source->Start();
		Prev.Reset();
		FrameIndex = 0;
		UE_LOG(LogOdysseyGameplay, Log, TEXT("camera motion: camera %s"), bActive ? TEXT("started (luma only, on-device)") : TEXT("failed to start"));
	}
}

void FOdysseyCameraMotionProvider::StopCamera()
{
	if (Source.IsValid() && Source->IsRunning())
	{
		Source->Stop();
	}
	bActive = false;
	Prev.Reset();
	Cur.Reset();  // nothing of the image survives the session
}

bool FOdysseyCameraMotionProvider::Poll(float Dt, const FOdysseyInputTuning& T, EOdysseyControlContext Context, FOdysseyRawInput& Raw)
{
	if (!bEnabled || !bActive || !Source.IsValid())
	{
		return false;
	}
	if (!Source->IsRunning())
	{
		bActive = false;  // camera taken by another app / error: the router falls back
		return false;
	}
	int32 W = 0, H = 0;
	if (Source->GetLatestFrame(Cur, W, H, FrameIndex))
	{
		++FramesProcessed;
		if (Prev.Num() == Cur.Num())
		{
			FVector2D Shift;
			float Conf = 0.f;
			if (Estimator.Estimate(Prev, Cur, W, H, Shift, Conf, &LastVariance) && Conf > 0.15f)
			{
				// image axes -> screen axes (the sensor is mounted rotated, and landscape left / right differ)
				const int32 Override = CVarCamMotionRotation.GetValueOnGameThread();
				LastRotation = Override >= 0 ? Override : Source->GetRotationDegrees();
				LastShift = FOdysseyMotionEstimator::RotateShift(Shift, LastRotation);
				LastConfidence = Conf;
				// Window model, like the gyro: the front camera faces the player, so when the phone turns
				// right the camera's own view pans to its right and the image content moves left; tilting the
				// top edge away points the front camera up and the content moves down (look down).
				FVector2D Look(-LastShift.X, LastShift.Y);
				// small dead zone: a slow, deliberate pan moves well under a pixel per frame at 40x30
				Look = OdysseyGameplay::ApplyDeadZone(Look / Estimator.SearchRadius, T.DeadZone * 0.4f) * Estimator.SearchRadius;
				const float A = FMath::Clamp(1.f - T.MotionSmoothing * 0.85f, 0.1f, 1.f);
				Velocity = FMath::Lerp(Velocity, Look * DegreesPerPixel, A);
			}
			else
			{
				LastConfidence = Conf;
				Velocity *= 0.5f;
			}
		}
		Swap(Prev, Cur);
	}
	// Velocity is degrees per camera frame (~30 Hz); scale to this game frame
	Raw.SensorLookDeg += Velocity * (Dt * 30.f) * T.GyroSensitivity * (T.bInvertX ? -1.f : 1.f);
	if (CVarCamMotionDebug.GetValueOnGameThread() != 0 && (DebugClock += Dt) >= 0.25f)
	{
		DebugClock = 0.f;
		UE_LOG(LogOdysseyGameplay, Display, TEXT("camera motion: %s"), *DescribeLastFrame());
	}
	return Velocity.Size() > 0.2f;
}
