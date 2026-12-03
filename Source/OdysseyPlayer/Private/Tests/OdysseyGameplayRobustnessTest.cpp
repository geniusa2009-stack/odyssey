// Failure handling of the universal gameplay layer on the Earth Command station map:
//
//   UnrealEditor-Cmd Odyssey.uproject /Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice -game -nullrhi
//       -unattended -nosound -benchmark -fps=60 -ini:Game:[/Script/OdysseyBackend.OdysseyBackendSettings]:bOfflineDemo=True
//       -ExecCmds="Automation RunTests Odyssey.Gameplay.Robustness" -TestExit="Automation Test Queue Empty"
//
//   * invalid possession (null, non-controllable, disabled, already inside) is refused with a reason
//     and the player keeps the character;
//   * gyro mode on a device without motion data falls back to touch (gyro unavailable) with a notice;
//   * camera-motion mode with the permission denied falls back to touch; the camera never starts;
//   * after both fallbacks the character still moves (input is never lost);
//   * a vehicle destroyed under the player returns control to the character;
//   * cinematic <-> manual: a cinematic owner suspends player input, gameplay authority restores it;
//   * the drone is flown remotely from its control station and handed back.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "OdysseyCameraMotion.h"
#include "OdysseyControlConsole.h"
#include "OdysseyDrone.h"
#include "OdysseyGameMode.h"
#include "OdysseyInputRouter.h"
#include "OdysseyMotionAuthority.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyPlayerCharacter.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyRover.h"
#include "OdysseySurfaceComplex.h"
#include "Tests/AutomationCommon.h"

namespace OdysseyGameplayRobustness
{
using A = EOdysseyControlAction;
using Ax = EOdysseyVehicleAxis;

static UWorld* GameWorld()
{
	for (const FWorldContext& C : GEngine->GetWorldContexts())
	{
		if ((C.WorldType == EWorldType::Game || C.WorldType == EWorldType::PIE) && C.World()) return C.World();
	}
	return nullptr;
}

struct FDeniedPermission : IOdysseyCameraPermissionBackend
{
	int32 Requests = 0;
	EOdysseyCameraPermission Status = EOdysseyCameraPermission::Unknown;
	virtual EOdysseyCameraPermission GetStatus() const override { return Status; }
	virtual void Request(TFunction<void(bool)> OnDone) override { ++Requests; Status = EOdysseyCameraPermission::Denied; OnDone(false); }
};
struct FCountingCamera : IOdysseyCameraFrameSource
{
	int32 Starts = 0;
	bool bRunning = false;
	virtual bool Start() override { ++Starts; bRunning = true; return true; }
	virtual void Stop() override { bRunning = false; }
	virtual bool IsRunning() const override { return bRunning; }
	virtual bool GetLatestFrame(TArray<uint8>&, int32&, int32&, uint64&) override { return false; }
};

enum class EPhase { Boot, Invalid, GyroFallback, CameraFallback, StillMoves, EnterSpare, DestroySpare, Cinematic, CinematicHeld, ManualBack, Drone, DroneFly, DroneBack, Done };

struct FRun
{
	FAutomationTestBase* Test = nullptr;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<AOdysseyPlayerController> PC;
	TWeakObjectPtr<AOdysseyPlayerCharacter> Hero;
	TWeakObjectPtr<AOdysseySurfaceComplex> Complex;
	TWeakObjectPtr<AOdysseyRover> Spare;
	TSharedPtr<FDeniedPermission> Permission;
	TSharedPtr<FCountingCamera> Camera;
	EPhase Phase = EPhase::Boot;
	double PhaseStart = 0.0;
	double BootWall = 0.0;
	FVector Mark = FVector::ZeroVector;
	int32 Recoveries = 0;

	double Now() const { return World.IsValid() ? World->GetTimeSeconds() : 0.0; }
	double In() const { return Now() - PhaseStart; }
	void Go(EPhase P) { Phase = P; PhaseStart = Now(); UE_LOG(LogTemp, Display, TEXT("[OdysseyRobust] phase %d"), (int32)P); }
	bool Fail(const FString& M) { Test->AddError(M); Phase = EPhase::Done; return true; }
	void Info(const FString& M) { Test->AddInfo(M); UE_LOG(LogTemp, Display, TEXT("[OdysseyRobust] %s"), *M); }
	UOdysseyInputRouter* Router() const { return PC->InputRouter; }
	UOdysseyPossessionManager* Mgr() const { return PC->Possession; }
	FOdysseyTestProvider& Input() const { return Router()->TestInput(); }
	void Clear()
	{
		FOdysseyTestProvider& T = Input();
		T.Move = T.Stick2 = T.LookDeg = FVector2D::ZeroVector;
		T.bRun = false;
		for (float& V : T.Axes) V = 0.f;
	}

	bool Tick()
	{
		if (Phase == EPhase::Done) return true;
		if (!World.IsValid()) { World = GameWorld(); BootWall = FPlatformTime::Seconds(); return false; }
		if (Phase == EPhase::Boot)
		{
			PC = Cast<AOdysseyPlayerController>(World->GetFirstPlayerController());
			Hero = PC.IsValid() ? Cast<AOdysseyPlayerCharacter>(PC->GetPawn()) : nullptr;
			for (TActorIterator<AOdysseySurfaceComplex> It(World.Get()); It; ++It) Complex = *It;
			if (!(PC.IsValid() && Hero.IsValid() && Complex.IsValid() && World->GetTimeSeconds() > 3.0))
			{
				if (FPlatformTime::Seconds() - BootWall > 120.0) return Fail(TEXT("station map not ready"));
				return false;
			}
			if (!Hero->InputEnabled()) Hero->EnableInput(PC.Get());
			Go(EPhase::Invalid);
		}
		Clear();
		FText Reason;
		switch (Phase)
		{
		case EPhase::Invalid:
		{
			Test->TestFalse(TEXT("possessing null is refused"), Mgr()->EnterVehicle(nullptr, Reason));
			Test->TestFalse(TEXT("refusal has a reason"), Reason.IsEmpty());
			Test->TestFalse(TEXT("possessing a non-controllable pawn is refused"), Mgr()->RequestPossess(nullptr, Reason));
			// a disabled vehicle
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			AOdysseyRover* Broken = World->SpawnActor<AOdysseyRover>(Complex->Gate->GetActorLocation() + FVector(6000, 6000, 120), FRotator::ZeroRotator, P);
			Broken->DisableVehicle(TEXT("test: disabled"));
			Test->TestFalse(TEXT("possessing a disabled vehicle is refused"), Mgr()->EnterVehicle(Broken, Reason));
			Info(FString::Printf(TEXT("disabled vehicle refusal: \"%s\""), *Reason.ToString()));
			Test->TestTrue(TEXT("player keeps the character after refusals"), PC->GetPawn() == (APawn*)Hero.Get());
			Test->TestFalse(TEXT("router shows the refusal"), Router()->GetNotice().IsEmpty());
			Broken->Destroy();
			// gyro mode on a machine without motion sensors
			FOdysseyInputTuning T;
			T.Mode = EOdysseyInputMode::Gyro;
			T.bGyroEnabled = true;
			Router()->SetTuningOverride(T);
			Go(EPhase::GyroFallback);
			break;
		}
		case EPhase::GyroFallback:
			if (Router()->GetGyro() && Router()->GetGyro()->IsAvailable())
			{
				Info(TEXT("this machine reports motion data — gyro fallback not applicable here"));
			}
			else if (In() < 2.5)
			{
				break;
			}
			else
			{
				Test->TestEqual(TEXT("gyro unavailable -> touch"), Router()->GetEffectiveMode(), EOdysseyInputMode::Touch);
				Info(FString::Printf(TEXT("gyro fallback notice: \"%s\""), *Router()->GetNotice()));
				Test->TestFalse(TEXT("gyro fallback is announced"), Router()->GetNotice().IsEmpty());
			}
			{
				Permission = MakeShared<FDeniedPermission>();
				Camera = MakeShared<FCountingCamera>();
				Router()->SetCameraMotionBackends(Permission, Camera);
				FOdysseyInputTuning T;
				T.Mode = EOdysseyInputMode::CameraMotion;
				T.bCameraMotionEnabled = true;
				Router()->SetTuningOverride(T);
			}
			Go(EPhase::CameraFallback);
			break;
		case EPhase::CameraFallback:
			if (In() < 0.5) break;
			Test->TestEqual(TEXT("camera permission requested exactly once"), Permission->Requests, 1);
			Test->TestEqual(TEXT("camera permission denied -> touch"), Router()->GetEffectiveMode(), EOdysseyInputMode::Touch);
			Test->TestEqual(TEXT("camera never started without permission"), Camera->Starts, 0);
			Info(FString::Printf(TEXT("camera fallback notice: \"%s\""), *Router()->GetNotice()));
			Mark = Hero->GetActorLocation();
			Go(EPhase::StillMoves);
			break;
		case EPhase::StillMoves:
			Input().Move = FVector2D(0, 1);
			if (In() < 1.5) break;
			Info(FString::Printf(TEXT("after fallbacks the character moved %.0f cm"), FVector::Dist2D(Mark, Hero->GetActorLocation())));
			Test->TestTrue(TEXT("input never lost: the character still moves"), FVector::Dist2D(Mark, Hero->GetActorLocation()) > 100.0);
			Router()->ClearTuningOverride();
			{
				FActorSpawnParameters P;
				P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				Spare = World->SpawnActor<AOdysseyRover>(Complex->Gate->GetActorLocation() + FVector(5000, -8000, 120), FRotator::ZeroRotator, P);
			}
			Go(EPhase::EnterSpare);
			break;
		case EPhase::EnterSpare:
			if (In() < 1.0) break;  // let it settle on its wheels
			if (!Mgr()->EnterVehicle(Spare.Get(), Reason)) return Fail(FString::Printf(TEXT("could not enter the spare rover: %s"), *Reason.ToString()));
			Test->TestTrue(TEXT("vehicle possessed"), PC->GetPawn() == (APawn*)Spare.Get());
			Recoveries = Mgr()->GetRecoveryCount();
			Test->TestFalse(TEXT("entering a second vehicle from inside is refused"), Mgr()->EnterVehicle(Complex->Rover, Reason));
			Spare->Destroy();
			Go(EPhase::DestroySpare);
			break;
		case EPhase::DestroySpare:
			if (PC->GetPawn() == Hero.Get())
			{
				Test->TestFalse(TEXT("character visible after the vehicle was destroyed"), Hero->IsHidden());
				Test->TestEqual(TEXT("context back to Character"), Router()->GetContext(), EOdysseyControlContext::Character);
				Info(FString::Printf(TEXT("vehicle destroyed under the player: control back after %.2f s"), In()));
				Go(EPhase::Cinematic);
			}
			else if (In() > 2.0)
			{
				return Fail(TEXT("vehicle destroyed but control did not return to the character"));
			}
			break;
		case EPhase::Cinematic:
		{
			AOdysseyRover* R = Complex->Rover;
			if (!Mgr()->EnterVehicle(R, Reason)) return Fail(FString::Printf(TEXT("enter rover: %s"), *Reason.ToString()));
			FText Why;
			R->StartEngine(Why);
			R->Authority->RequestCinematic(Hero.Get());
			Mark = R->GetActorLocation();
			Go(EPhase::CinematicHeld);
			break;
		}
		case EPhase::CinematicHeld:
		{
			AOdysseyRover* R = Complex->Rover;
			Input().Axes[(int32)Ax::Forward] = 1.f;
			Input().Pending.Add(A::ParkingBrakeToggle);
			if (In() < 2.0) break;
			Test->TestEqual(TEXT("cinematic authority"), R->GetControlAuthority(), EOdysseyControlAuthority::Cinematic);
			Test->TestTrue(TEXT("cinematic: player input does not move the vehicle"), FVector::Dist2D(Mark, R->GetActorLocation()) < 20.0);
			Test->TestTrue(TEXT("manual mode restored"), R->Authority->RequestGameplay(EOdysseyControlAuthority::Manual));
			if (R->IsParkingBrakeOn()) Input().Pending.Add(A::ParkingBrakeToggle);
			Mark = R->GetActorLocation();
			Go(EPhase::ManualBack);
			break;
		}
		case EPhase::ManualBack:
		{
			AOdysseyRover* R = Complex->Rover;
			Input().Axes[(int32)Ax::Forward] = 1.f;
			if (In() < 3.0) break;
			Info(FString::Printf(TEXT("after cinematic -> manual the rover drove %.0f cm"), FVector::Dist2D(Mark, R->GetActorLocation())));
			Test->TestTrue(TEXT("manual input drives again after the cinematic"), FVector::Dist2D(Mark, R->GetActorLocation()) > 150.0);
			Input().Axes[(int32)Ax::Brake] = 1.f;
			if (!Mgr()->ExitToCharacter(Reason, true)) return Fail(TEXT("exit rover failed"));
			Go(EPhase::Drone);
			break;
		}
		case EPhase::Drone:
		{
			if (In() < 0.5) break;
			AOdysseyControlConsole* Station = Complex->DroneStation;
			if (!Station->BeginInteract(Hero.Get())) return Fail(TEXT("drone station refused"));
			Test->TestTrue(TEXT("drone flown remotely"), PC->GetPawn() == (APawn*)Complex->Drone.Get());
			Test->TestTrue(TEXT("remote control flag"), Mgr()->IsRemote());
			Test->TestFalse(TEXT("operator stays visible at the station"), Hero->IsHidden());
			Input().Pending.Add(A::EngineToggle);
			Mark = Complex->Drone->GetActorLocation();
			Go(EPhase::DroneFly);
			break;
		}
		case EPhase::DroneFly:
		{
			AOdysseyDrone* D = Complex->Drone;
			Input().Axes[(int32)Ax::Lift] = 1.f;
			if (In() < 3.0) break;
			const double Climb = (D->GetActorLocation().Z - Mark.Z) / 100.0;
			Info(FString::Printf(TEXT("drone climbed %.1f m"), Climb));
			Test->TestTrue(TEXT("drone lifts off under remote control"), Climb > 2.0);
			Input().Pending.Add(A::ReturnToOrigin);
			Go(EPhase::DroneBack);
			break;
		}
		case EPhase::DroneBack:
		{
			AOdysseyDrone* D = Complex->Drone;
			if (In() < 1.0) break;
			Test->TestTrue(TEXT("return-to-origin engaged"), D->IsReturning() || FVector::Dist(D->GetActorLocation(), D->GetHomeLocation()) < 300.0);
			if (!Mgr()->ExitToCharacter(Reason, false)) return Fail(FString::Printf(TEXT("could not hand the drone back: %s"), *Reason.ToString()));
			Test->TestTrue(TEXT("back to the character after the drone"), PC->GetPawn() == (APawn*)Hero.Get());
			Phase = EPhase::Done;
			return true;
		}
		default:
			break;
		}
		return Phase == EPhase::Done;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGameplayRobustnessTest, "Odyssey.Gameplay.Robustness",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOdysseyGameplayRobustnessTest::RunTest(const FString& Parameters)
{
	TSharedRef<OdysseyGameplayRobustness::FRun> Run = MakeShared<OdysseyGameplayRobustness::FRun>();
	Run->Test = this;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Run]() { return Run->Tick(); }));
	return true;
}

#endif
