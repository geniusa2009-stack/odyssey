#include "OdysseyCameraMotion.h"

#if PLATFORM_ANDROID
#include "AndroidPermissionCallbackProxy.h"
#include "AndroidPermissionFunctionLibrary.h"
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#include "Async/Async.h"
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

bool FOdysseyMotionEstimator::Estimate(const TArray<uint8>& Previous, const TArray<uint8>& Current, int32 W, int32 H, FVector2D& OutShift, float& OutConfidence) const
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
		virtual EOdysseyCameraPermission GetStatus() const override
		{
			if (bRequesting) return EOdysseyCameraPermission::Requesting;
			if (UAndroidPermissionFunctionLibrary::CheckPermission(CameraPermission)) return EOdysseyCameraPermission::Granted;
			return bAsked ? EOdysseyCameraPermission::Denied : EOdysseyCameraPermission::Unknown;
		}
		virtual void Request(TFunction<void(bool)> OnDone) override
		{
			if (UAndroidPermissionFunctionLibrary::CheckPermission(CameraPermission))
			{
				if (OnDone) OnDone(true);
				return;
			}
			bRequesting = true;
			UAndroidPermissionCallbackProxy* Proxy = UAndroidPermissionFunctionLibrary::AcquirePermissions({CameraPermission});
			if (!Proxy)
			{
				bRequesting = false;
				bAsked = true;
				if (OnDone) OnDone(false);
				return;
			}
			Proxy->OnPermissionsGrantedDelegate.BindLambda([this, OnDone](const TArray<FString>& Perms, const TArray<bool>& Granted)
			{
				bRequesting = false;
				bAsked = true;
				const bool bOk = Granted.Num() > 0 && Granted[0];
				AsyncTask(ENamedThreads::GameThread, [OnDone, bOk]() { if (OnDone) OnDone(bOk); });
			});
		}
	private:
		bool bRequesting = false;
		bool bAsked = false;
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
			return true;
		}
	private:
		bool bRunning = false;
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
	return bActive ? TEXT("active (on-device)") : TEXT("starting");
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
			if (Estimator.Estimate(Prev, Cur, W, H, Shift, Conf) && Conf > 0.15f)
			{
				// the scene moves opposite to the device / head: turn toward the motion
				FVector2D Look(-Shift.X, Shift.Y);
				Look = OdysseyGameplay::ApplyDeadZone(Look / Estimator.SearchRadius, T.DeadZone) * Estimator.SearchRadius;
				const float A = FMath::Clamp(1.f - T.MotionSmoothing * 0.85f, 0.1f, 1.f);
				Velocity = FMath::Lerp(Velocity, Look * DegreesPerPixel, A);
			}
			else
			{
				Velocity *= 0.5f;
			}
		}
		Swap(Prev, Cur);
	}
	// Velocity is degrees per camera frame (~30 Hz); scale to this game frame
	Raw.SensorLookDeg += Velocity * (Dt * 30.f) * T.GyroSensitivity * (T.bInvertX ? -1.f : 1.f);
	return Velocity.Size() > 0.2f;
}
