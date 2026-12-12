// End-to-end playable flow on the Earth Command station map (Unreal automation, no backend needed):
//
//   UnrealEditor-Cmd Odyssey.uproject /Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice -game -nullrhi
//       -unattended -nosound -benchmark -fps=60 -ini:Game:[/Script/OdysseyBackend.OdysseyBackendSettings]:bOfflineDemo=True
//       -ExecCmds="Automation RunTests Odyssey.Gameplay.Flow" -TestExit="Automation Test Queue Empty"
//
// Every step is played through the same path as a player: the test only writes to the input router's
// test provider (stick, look, vehicle axes, button presses) — the router builds control frames, the
// possession manager boards and leaves vehicles, the vehicles fly their own physics. The test acts as
// the player's hands and eyes (it reads positions / telemetry like the HUD shows them); it never moves
// an actor, sets a vehicle state or calls gameplay functions directly.
//
//   character: move, run, jump, camera profiles, open a station door, walk to the hangar, use the
//   SURFACE OPS console (gate opens) -> rover: enter, power, drive 60+ m, reverse, brake, park, camera,
//   exit -> aircraft: enter, engine, taxi, take off, climb, turn back, approach, land, stop, exit ->
//   lander: enter, cockpit camera, systems, autopilot launch, manual control, external camera and
//   back, cut-off and coast into space, RCS in space, landing assist to the pad, exit -> sortie done.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "OdysseyAircraft.h"
#include "OdysseyControlConsole.h"
#include "OdysseyGameMode.h"
#include "OdysseyGameplayHUD.h"
#include "OdysseyInputRouter.h"
#include "OdysseyInteractorComponent.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyPlayerCharacter.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyRocket.h"
#include "OdysseyRover.h"
#include "OdysseySlidingDoor.h"
#include "OdysseySortieSubsystem.h"
#include "OdysseySurfaceComplex.h"
#include "OdysseyVehicleDefinition.h"
#include "Tests/AutomationCommon.h"

namespace OdysseyGameplayFlow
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

enum class EResult { Running, Done, Failed };

struct FStep
{
	FString Name;
	double TimeoutSeconds = 60.0;   // simulated seconds
	TFunction<void()> Enter;
	TFunction<EResult()> Tick;
};

struct FRun : public TSharedFromThis<FRun>
{
	FAutomationTestBase* Test = nullptr;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<AOdysseyPlayerController> PC;
	TWeakObjectPtr<AOdysseyPlayerCharacter> Hero;
	TWeakObjectPtr<AOdysseySurfaceComplex> Complex;
	TWeakObjectPtr<AOdysseySlidingDoor> Door;
	TArray<FStep> Steps;
	int32 Index = -1;
	double StepStart = 0.0;
	double BootWall = 0.0;
	bool bDone = false;
	FString Why;

	// scratch state shared by steps
	FVector Mark = FVector::ZeroVector;
	double MarkTime = 0.0;
	double Value = 0.0;
	int32 Count = 0;
	bool bFlag = false;
	FVector StuckAt = FVector::ZeroVector;
	double StuckSince = 0.0;
	double SideStepUntil = -1.0;
	int32 ContextSwitchesAtStart = 0;
	FVector2D AircraftAim = FVector2D::ZeroVector;
	double LastTelemetry = -100.0;

	double Now() const { return World.IsValid() ? World->GetTimeSeconds() : 0.0; }
	double InStep() const { return Now() - StepStart; }
	void Info(const FString& M) { Test->AddInfo(M); UE_LOG(LogTemp, Display, TEXT("[OdysseyFlow] %s"), *M); }
	EResult Fail(const FString& M) { Why = M; return EResult::Failed; }

	UOdysseyInputRouter* Router() const { return PC.IsValid() ? PC->InputRouter.Get() : nullptr; }
	UOdysseyPossessionManager* Mgr() const { return PC.IsValid() ? PC->Possession.Get() : nullptr; }
	AOdysseyPlayerCameraManager* Cam() const { return PC.IsValid() ? Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager) : nullptr; }
	FOdysseyTestProvider& In() const { return Router()->TestInput(); }
	APawn* Pawn() const { return PC.IsValid() ? PC->GetPawn() : nullptr; }
	void Press(A Action) { In().Pending.Add(Action); }
	void ClearInput()
	{
		FOdysseyTestProvider& T = In();
		T.Move = T.Stick2 = T.LookDeg = FVector2D::ZeroVector;
		T.bRun = T.bFreeLook = false;
		for (float& V : T.Axes) V = 0.f;
	}
	void Axis(Ax Which, float V) { In().Axes[(int32)Which] = FMath::Clamp(V, -1.f, 1.f); }
	AOdysseyRover* Rover() const { return Complex.IsValid() ? Complex->Rover.Get() : nullptr; }
	AOdysseyAircraft* Plane() const { return Complex.IsValid() ? Complex->Aircraft.Get() : nullptr; }
	AOdysseyRocket* Lander() const { return Complex.IsValid() ? Complex->Rocket.Get() : nullptr; }

	// --- the player's hands -------------------------------------------------------------------------

	// Turn the view (mouse / right stick) toward a yaw / pitch. True when aligned.
	bool Face(double WantYaw, double WantPitch = -8.0, double Tolerance = 3.0)
	{
		const FRotator R = PC->GetControlRotation();
		const double DY = FRotator::NormalizeAxis(WantYaw - R.Yaw);
		const double DP = WantPitch - FRotator::NormalizeAxis(R.Pitch);
		In().LookDeg = FVector2D(FMath::Clamp(DY * 0.5, -5.0, 5.0), FMath::Clamp(DP * 0.5, -4.0, 4.0));
		return FMath::Abs(DY) < Tolerance && FMath::Abs(DP) < Tolerance * 2.0;
	}
	bool FacePoint(const FVector& P, double Tolerance = 3.0)
	{
		const FVector D = P - Hero->GetActorLocation();
		return Face(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), -8.0, Tolerance);
	}

	// Walk (or run) toward a ground point with the stick, steering with the view. True on arrival.
	bool WalkTo(const FVector2D& Target, double Tolerance = 60.0, bool bRun = true)
	{
		const FVector L = Hero->GetActorLocation();
		const FVector2D D = Target - FVector2D(L);
		if (D.Size() <= Tolerance) return true;
		const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
		const double Err = FRotator::NormalizeAxis(Yaw - PC->GetControlRotation().Yaw);
		Face(Yaw, -8.0);
		In().bRun = bRun;
		FVector2D Stick(0.0, FMath::Abs(Err) < 50.0 ? 1.0 : 0.25);
		// a player who walks into something sidesteps
		if (FVector::Dist2D(L, StuckAt) > 40.0)
		{
			StuckAt = L;
			StuckSince = Now();
		}
		else if (Now() - StuckSince > 1.5 && SideStepUntil < Now())
		{
			SideStepUntil = Now() + 1.0;
			StuckSince = Now();
		}
		if (SideStepUntil > Now()) Stick = FVector2D(0.9, 0.3);
		In().Move = Stick;
		return false;
	}
	// Walk a list of waypoints (Count tracks progress).
	bool WalkPath(const TArray<FVector2D>& Points, double LastTolerance = 60.0)
	{
		while (Count < Points.Num())
		{
			const bool bLast = Count == Points.Num() - 1;
			if (!WalkTo(Points[Count], bLast ? LastTolerance : 120.0)) return false;
			++Count;
		}
		return true;
	}

	// The aircraft pilot: holds a heading, vertical speed and airspeed with stick, rudder and throttle.
	void FlyPlane(double WantHeading, double WantVs, double WantSpeed, double ThrottleOverride = -1.0, double MaxBank = 25.0)
	{
		AOdysseyAircraft* P = Plane();
		const FRotator R = P->GetActorRotation();
		double HeadErr = FRotator::NormalizeAxis(WantHeading - R.Yaw);
		if (FMath::Abs(HeadErr) > 160.0) HeadErr = -FMath::Abs(HeadErr);  // reversing course: always turn left (away from the pad)
		const bool bAir = P->GetContact() == EOdysseyContactState::Airborne;
		if (bAir)
		{
			const double Bank = FMath::Clamp(HeadErr * 0.8, -MaxBank, MaxBank);
			Axis(Ax::Roll, (float)((Bank - R.Roll) / 20.0));
			const double Vs = P->GetVelocityCms().Z / 100.0;
			const double WantPitch = FMath::Clamp(2.0 + (WantVs - Vs) * 2.5, -10.0, 12.0);
			Axis(Ax::Pitch, (float)((WantPitch - R.Pitch) / 10.0));
		}
		else
		{
			Axis(Ax::Yaw, (float)(HeadErr / 10.0));  // rudder / nose wheel on the ground
		}
		// power for speed, and less power when the descent is too shallow (energy management)
		const double VsNow = P->GetVelocityCms().Z / 100.0;
		const double Want = ThrottleOverride >= 0.0 ? ThrottleOverride
			: FMath::Clamp(0.45 + (WantSpeed - P->GetAirspeedMs()) * 0.08 + (bAir ? (WantVs - VsNow) * 0.06 : 0.0), 0.0, 1.0);
		Axis(Ax::Throttle, (float)((Want - P->GetThrottle()) * 4.0));
	}

	// Heading toward a point on the runway centre-line (y = 0, landing west) LeadM metres ahead.
	double CentreLineHeading(double LeadM = 1200.0) const
	{
		const FVector L = Plane()->GetActorLocation();
		const FVector2D Lead(FMath::Min(L.X, AircraftAim.X + 300000.0) - LeadM * 100.0, 0.0);
		const FVector2D To = Lead - FVector2D(L);
		return FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
	}

	// Vertical speed for a 4 degree glide to the aim point once below the glide path, else hold 125 m.
	double ApproachVs(double Agl, double Along) const
	{
		const double Glide = FMath::Tan(FMath::DegreesToRadians(4.0)) * FMath::Max(Along, 1.0);
		const double Vs = Agl > Glide ? -Plane()->GetAirspeedMs() * Agl / FMath::Max(Along, 60.0) : FMath::Clamp((125.0 - Agl) * 0.15, -3.0, 3.0);
		return FMath::Clamp(Vs, -5.0, 3.0);
	}

	// Press a camera cycle until a profile kind is active (one press per 0.3 s, like a player).
	EResult CycleCameraTo(EOdysseyCameraKind Kind, int32 MaxPresses = 8)
	{
		if (Cam()->GetActiveKind() == Kind) return EResult::Done;
		if (Count >= MaxPresses) return Fail(FString::Printf(TEXT("camera never reached kind %d"), (int32)Kind));
		if (Now() - MarkTime > 0.3)
		{
			Press(A::CycleCamera);
			MarkTime = Now();
			++Count;
		}
		return EResult::Running;
	}

	// --- steps --------------------------------------------------------------------------------------

	void Add(const TCHAR* Name, double Timeout, TFunction<void()> Enter, TFunction<EResult()> Tick)
	{
		FStep S;
		S.Name = Name;
		S.TimeoutSeconds = Timeout;
		S.Enter = MoveTemp(Enter);
		S.Tick = MoveTemp(Tick);
		Steps.Add(MoveTemp(S));
	}

	void Build();
	bool Tick();
};

void FRun::Build()
{
	auto Reset = [this]() { Count = 0; bFlag = false; Value = 0.0; MarkTime = Now(); Mark = Pawn() ? Pawn()->GetActorLocation() : FVector::ZeroVector; };
	const FVector G = Complex->Gate ? Complex->Gate->GetActorLocation() : FVector(7600, 0, 0);

	// 1
	Add(TEXT("character possessed on foot"), 5, Reset, [this]()
	{
		if (Pawn() != Hero.Get()) return Fail(TEXT("the player does not control the character"));
		if (Router()->GetContext() != EOdysseyControlContext::Character) return Fail(TEXT("input context is not Character"));
		if (Cam()->GetActiveKind() != EOdysseyCameraKind::CharacterThirdPerson) return InStep() > 2.0 ? Fail(TEXT("third-person camera not active")) : EResult::Running;
		Test->TestTrue(TEXT("camera manager drives the character view"), Cam()->IsDriving());
		return EResult::Done;
	});
	// 2
	Add(TEXT("walk and run"), 10, Reset, [this]()
	{
		In().Move = FVector2D(0.0, 1.0);
		In().bRun = InStep() > 1.5;
		if (InStep() < 1.4) { Value = FMath::Max(Value, Hero->GetVelocity().Size2D()); return EResult::Running; }
		if (InStep() < 3.0) return EResult::Running;
		const double Walk = Value;
		const double Run = Hero->GetVelocity().Size2D();
		Info(FString::Printf(TEXT("walk speed %.0f cm/s, run speed %.0f cm/s, moved %.0f cm"), Walk, Run, FVector::Dist2D(Mark, Hero->GetActorLocation())));
		if (Walk < 120.0) return Fail(TEXT("character did not walk"));
		if (Run < Walk * 1.5) return Fail(TEXT("run is not faster than walk"));
		return EResult::Done;
	});
	// 3
	Add(TEXT("jump"), 5, Reset, [this]()
	{
		if (!bFlag) { Press(A::Jump); bFlag = true; return EResult::Running; }
		Value = FMath::Max(Value, Hero->GetActorLocation().Z - Mark.Z);
		if (Hero->bIsInAir) Count = 1;
		if (Count == 1 && !Hero->bIsInAir && InStep() > 0.5)
		{
			Info(FString::Printf(TEXT("jump apex +%.0f cm"), Value));
			return Value > 20.0 ? EResult::Done : Fail(TEXT("jump too low"));
		}
		return EResult::Running;
	});
	// 4
	Add(TEXT("character cameras: first person, orbit, third person"), 10, Reset, [this]()
	{
		const EOdysseyCameraKind Want[] = {EOdysseyCameraKind::CharacterFirstPerson, EOdysseyCameraKind::CharacterOrbit, EOdysseyCameraKind::CharacterThirdPerson};
		if (Count >= 3) return EResult::Done;
		if (Now() - MarkTime < 0.6) return EResult::Running;
		if (bFlag)
		{
			if (Cam()->GetActiveKind() != Want[Count]) return Fail(FString::Printf(TEXT("C press %d gave camera kind %d"), Count + 1, (int32)Cam()->GetActiveKind()));
			if (Count == 0) Test->TestTrue(TEXT("first person hides the body from the player"), Hero->bFirstPersonView);
			++Count;
			bFlag = false;
		}
		else
		{
			Press(A::CycleCamera);
			bFlag = true;
		}
		MarkTime = Now();
		return EResult::Running;
	});
	// 5
	Add(TEXT("walk to a station door and hold it open"), 60, [this, Reset]()
	{
		Reset();
		double Best = TNumericLimits<double>::Max();
		for (TActorIterator<AOdysseySlidingDoor> It(World.Get()); It; ++It)
		{
			const double D = FVector::Dist2D(It->GetActorLocation(), Hero->GetActorLocation());
			if (!It->bLocked && D < Best) { Best = D; Door = *It; }
		}
	}, [this]()
	{
		AOdysseySlidingDoor* D = Door.Get();
		if (!D) return Fail(TEXT("no unlocked sliding door in the station"));
		// stand 1.7 m in front of the door on the player's side and face it
		const FVector Through = D->GetActorRightVector();
		const double Side = FVector::DotProduct(Hero->GetActorLocation() - D->GetActorLocation(), Through) >= 0.0 ? 1.0 : -1.0;
		const FVector Spot = D->GetActorLocation() + Through * Side * 170.0;
		if (!bFlag)
		{
			if (!WalkTo(FVector2D(Spot), 35.0, false)) return EResult::Running;
			bFlag = true;
		}
		if (!FacePoint(D->GetActorLocation() + FVector(0, 0, 120), 4.0)) return EResult::Running;
		if (Hero->Interactor->GetFocusedLocal() != D)
		{
			return InStep() > 50.0 ? Fail(FString::Printf(TEXT("door not focused (focused: %s)"), *GetNameSafe(Hero->Interactor->GetFocusedLocal()))) : EResult::Running;
		}
		if (Count == 0)
		{
			Info(FString::Printf(TEXT("door %s focused, prompt \"%s\""), *D->GetName(), *Hero->Interactor->GetFocusedPrompt().ToString()));
			Press(A::Interact);
			Count = 1;
			MarkTime = Now();
			return EResult::Running;
		}
		if (Now() - MarkTime < 1.5) return EResult::Running;
		if (!D->IsHeldOpen() || D->GetDoorState() != EOdysseyDoorState::Open) return Fail(TEXT("E did not hold the door open"));
		return EResult::Done;
	});
	// 6
	Add(TEXT("release the door"), 5, [this]() { Press(A::Interact); MarkTime = Now(); }, [this]()
	{
		if (Now() - MarkTime < 0.3) return EResult::Running;
		return Door->IsHeldOpen() ? Fail(TEXT("second E did not release the door")) : EResult::Done;
	});
	// 7
	Add(TEXT("walk through the station to the hangar SURFACE OPS console"), 120, Reset, [this, G]()
	{
		const TArray<FVector2D> Path = {FVector2D(Hero->GetActorLocation().X, 0.0), FVector2D(3900, 0), FVector2D(4400, 0), FVector2D(5000, 0), FVector2D(5300, 1000), FVector2D(G.X - 700.0, 900.0)};
		if (!bFlag)
		{
			if (Count == 0) { Value = Hero->GetActorLocation().X; }
			TArray<FVector2D> P = Path;
			P[0].X = Value;
			if (!WalkPath(P, 40.0)) return EResult::Running;
			bFlag = true;
		}
		AOdysseyControlConsole* C = Complex->GateConsole;
		if (!FacePoint(C->GetActorLocation(), 4.0)) return EResult::Running;
		if (Hero->Interactor->GetFocusedLocal() != C) return InStep() > 110.0 ? Fail(TEXT("SURFACE OPS console not focused")) : EResult::Running;
		Info(FString::Printf(TEXT("console prompt \"%s\""), *Hero->Interactor->GetFocusedPrompt().ToString()));
		return EResult::Done;
	});
	// 8
	Add(TEXT("use the console: hangar gate opens"), 12, [this]() { Press(A::Interact); }, [this]()
	{
		return Complex->Gate->IsOpen() ? EResult::Done : EResult::Running;
	});
	// 9
	Add(TEXT("walk out to the rover"), 90, Reset, [this, G]()
	{
		AOdysseyRover* R = Rover();
		const TArray<FVector2D> Path = {FVector2D(G.X - 300.0, 300.0), FVector2D(G.X + 600.0, 0.0), FVector2D(R->GetInteractionLocation())};
		if (Hero->GetVehicleInReach() == R && Count >= 2)
		{
			Test->TestTrue(TEXT("HUD says VEHICLE IN REACH"), [&]() { FOdysseyHUDData H; Hero->GetHUDData(H); return H.Lines.Contains(TEXT("VEHICLE IN REACH")); }());
			return EResult::Done;
		}
		WalkPath(Path, 80.0);
		return EResult::Running;
	});
	// 10
	Add(TEXT("enter the rover"), 5, [this]() { ContextSwitchesAtStart = Router()->GetContextSwitches(); Press(A::EnterExit); }, [this]()
	{
		if (Pawn() != Rover()) return EResult::Running;
		if (Router()->GetContext() != EOdysseyControlContext::Rover) return EResult::Running;
		Test->TestTrue(TEXT("pilot attached to the occupied rover"), Hero->GetAttachParentActor() == Rover());
		Test->TestTrue(TEXT("rover occupied"), Rover()->IsOccupied());
		Test->TestTrue(TEXT("input context switched"), Router()->GetContextSwitches() > ContextSwitchesAtStart);
		const EOdysseyCameraKind K = Cam()->GetActiveKind();
		Test->TestTrue(TEXT("vehicle camera active"), K == EOdysseyCameraKind::VehicleChase || K == EOdysseyCameraKind::VehicleCockpit);
		return EResult::Done;
	});
	// 11
	Add(TEXT("rover power on"), 10, [this]() { Press(A::EngineToggle); }, [this]()
	{
		return Rover()->IsEngineRunning() ? EResult::Done : EResult::Running;
	});
	// 12
	Add(TEXT("drive the rover 60+ m"), 90, [this, Reset]() { Reset(); Value = Rover()->GetDistanceTravelledM(); }, [this]()
	{
		AOdysseyRover* R = Rover();
		if (Count == 0 && R->IsParkingBrakeOn()) { Press(A::ParkingBrakeToggle); Count = 1; return EResult::Running; }
		Count = 1;
		// drive east along y = -3500, steering to hold the line
		const double WantYaw = FMath::Clamp((-3500.0 - R->GetActorLocation().Y) * 0.01, -20.0, 20.0);
		Axis(Ax::Forward, 1.f);
		Axis(Ax::Steer, (float)(FRotator::NormalizeAxis(WantYaw - R->GetActorRotation().Yaw) / 25.0));
		const double Dist = R->GetDistanceTravelledM() - Value;
		if (Dist >= 62.0)
		{
			Info(FString::Printf(TEXT("rover drove %.1f m, top speed now %.1f m/s"), Dist, R->GetSpeedMs()));
			return EResult::Done;
		}
		return EResult::Running;
	});
	// 13
	Add(TEXT("rover brake, reverse 3 m, stop, park"), 40, Reset, [this]()
	{
		AOdysseyRover* R = Rover();
		switch (Count)
		{
		case 0: Axis(Ax::Brake, 1.f); if (R->GetSpeedMs() < 0.2) { Count = 1; Press(A::ReverseToggle); Mark = R->GetActorLocation(); } break;
		case 1:
			Axis(Ax::Forward, 0.6f);
			if (R->IsReversing() && FVector::Dist2D(Mark, R->GetActorLocation()) > 300.0)
			{
				Test->TestTrue(TEXT("reverse drives the rover backwards"), FVector::DotProduct(R->GetActorLocation() - Mark, R->GetActorForwardVector()) < 0.0);
				Count = 2;
			}
			break;
		case 2: Axis(Ax::Brake, 1.f); if (R->GetSpeedMs() < 0.2) { Count = 3; Press(A::ReverseToggle); Press(A::ParkingBrakeToggle); MarkTime = Now(); } break;
		default:
			if (Now() - MarkTime < 0.5) break;
			if (R->IsReversing()) return Fail(TEXT("reverse not cleared"));
			if (!R->IsParkingBrakeOn()) return Fail(TEXT("parking brake not set"));
			return EResult::Done;
		}
		return EResult::Running;
	});
	// 14
	Add(TEXT("rover camera cycles"), 5, [this, Reset]() { Reset(); Mark = FVector((double)Cam()->GetActiveKind(), 0, 0); Press(A::CycleCamera); }, [this]()
	{
		if (InStep() < 0.4) return EResult::Running;
		const bool bChanged = (double)Cam()->GetActiveKind() != Mark.X;
		Press(A::CycleCamera);  // and one more for good measure (orbit / back)
		return bChanged ? EResult::Done : Fail(TEXT("C did not change the rover camera"));
	});
	// 15
	Add(TEXT("exit the rover"), 5, [this]() { Press(A::EnterExit); }, [this]()
	{
		if (Pawn() != Hero.Get()) return EResult::Running;
		if (Router()->GetContext() != EOdysseyControlContext::Character) return EResult::Running;  // the router switches on its next frame
		Test->TestFalse(TEXT("character visible again"), Hero->IsHidden());
		Test->TestFalse(TEXT("rover unoccupied"), Rover()->IsOccupied());
		const double D = FVector::Dist2D(Hero->GetActorLocation(), Rover()->GetActorLocation());
		Info(FString::Printf(TEXT("stepped out %.0f cm from the rover"), D));
		Test->TestTrue(TEXT("exit spot beside the rover"), D > 100.0 && D < 900.0);
		return EResult::Done;
	});
	// 16
	Add(TEXT("walk to the aircraft and enter"), 120, Reset, [this]()
	{
		AOdysseyAircraft* P = Plane();
		if (Pawn() == P) return Router()->GetContext() == EOdysseyControlContext::Aircraft ? EResult::Done : EResult::Running;
		if (Hero->GetVehicleInReach() == P)
		{
			if (Now() - MarkTime > 1.0) { Press(A::EnterExit); MarkTime = Now(); }
			return EResult::Running;
		}
		WalkTo(FVector2D(P->GetInteractionLocation()), 60.0);
		return EResult::Running;
	});
	// 17
	Add(TEXT("aircraft engine start"), 15, [this]() { Press(A::EngineToggle); }, [this]()
	{
		return Plane()->IsEngineRunning() ? EResult::Done : EResult::Running;
	});
	// 18
	Add(TEXT("aircraft taxi to the runway"), 90, Reset, [this]()
	{
		AOdysseyAircraft* P = Plane();
		if (Count == 0) { if (P->IsParkingBrakeOn()) Press(A::ParkingBrakeToggle); Count = 1; return EResult::Running; }
		FlyPlane(0.0, 0.0, 6.0, P->GetSpeedMs() < 6.0 ? 0.35 : 0.1);
		if (P->GetActorLocation().X >= Complex->GetRunwayStart().X + 500.0)
		{
			Info(FString::Printf(TEXT("on the runway at %.1f m/s"), P->GetSpeedMs()));
			return EResult::Done;
		}
		return EResult::Running;
	});
	// 19
	Add(TEXT("aircraft take-off"), 60, Reset, [this]()
	{
		AOdysseyAircraft* P = Plane();
		FlyPlane(0.0, 4.0, 45.0, 1.0);
		if (P->GetContact() != EOdysseyContactState::Airborne)
		{
			// rotate at Vr: nose up with the stick
			Axis(Ax::Pitch, P->GetAirspeedMs() >= P->Definition->RotateSpeedMs ? 0.6f : 0.f);
			Value = P->GetAirspeedMs();
			return EResult::Running;
		}
		if (P->GetAltitudeAGLM() > 15.0)
		{
			Info(FString::Printf(TEXT("airborne, lift-off at %.1f m/s, gear %s"), Value, P->IsGearDown() ? TEXT("down") : TEXT("up")));
			Press(A::GearToggle);
			return EResult::Done;
		}
		return EResult::Running;
	});
	// 20
	Add(TEXT("aircraft climb above 100 m, turn back and line up"), 240, [this, Reset]()
	{
		Reset();
		AircraftAim = FVector2D(Complex->GetRunwayEnd().X - 40000.0, 0.0);  // touchdown aim 400 m in from the east end, landing west: 1 km of roll-out
	}, [this]()
	{
		AOdysseyAircraft* P = Plane();
		const double Agl = P->GetAltitudeAGLM();
		Value = FMath::Max(Value, Agl);
		if (P->IsStalled()) ++Count;
		// climb out east; 2.5 km past the aim point, a left turn back onto the centre-line (downwind room)
		bFlag = bFlag || (Value > 60.0 && P->GetActorLocation().X > AircraftAim.X + 250000.0);
		const double Heading = bFlag ? CentreLineHeading(800.0) : 0.0;
		const bool bInbound = bFlag && FMath::Abs(FRotator::NormalizeAxis(180.0 - P->GetActorRotation().Yaw)) < 90.0;
		const double WantVs = bInbound ? ApproachVs(Agl, (P->GetActorLocation().X - AircraftAim.X) / 100.0)
			: Value >= 110.0 ? FMath::Clamp((125.0 - Agl) * 0.15, -3.0, 3.0) : 6.0;
		FlyPlane(Heading, WantVs, bInbound ? 35.0 : Value >= 100.0 ? 39.0 : 42.0);
		const FVector L = P->GetActorLocation();
		const double HeadingErr = FMath::Abs(FRotator::NormalizeAxis(180.0 - P->GetActorRotation().Yaw));
		if (Value >= 105.0 && FMath::Abs(L.Y) < 8000.0 && HeadingErr < 10.0 && FMath::Abs(P->GetActorRotation().Roll) < 10.0)
		{
			Info(FString::Printf(TEXT("max AGL %.0f m, on the centre-line %.0f m from the aim point, stall warnings %d"), Value, (L.X - AircraftAim.X) / 100.0, Count));
			return EResult::Done;
		}
		return EResult::Running;
	});
	// 21
	Add(TEXT("aircraft approach and landing"), 240, [this, Reset]() { Reset(); Press(A::GearToggle); Press(A::FlapsDown); Press(A::FlapsDown); }, [this]()
	{
		AOdysseyAircraft* P = Plane();
		const FVector L = P->GetActorLocation();
		const double Along = (L.X - AircraftAim.X) / 100.0;  // metres before the aim point (landing west)
		const double Agl = P->GetAltitudeAGLM();
		if (P->GetContact() != EOdysseyContactState::Airborne && Count > 0)
		{
			bFlag = true;
			FlyPlane(180.0, 0.0, 0.0, 0.0);
			Axis(Ax::Brake, 1.f);
			if (P->GetSpeedMs() < 0.5)
			{
				Info(FString::Printf(TEXT("landed and stopped %.0f m past the aim point, %.0f m off the centre-line, impact %.1f m/s, gear %s, contact %s"), -Along,
					L.Y / 100.0, P->GetLastImpactSpeedMs(), P->IsGearDown() ? TEXT("down") : TEXT("UP"), *OdysseyGameplay::ContactName(P->GetContact())));
				return EResult::Done;
			}
			return EResult::Running;
		}
		if (P->GetContact() == EOdysseyContactState::Airborne) Count = 1;
		if (Along < -300.0 && Agl > 3.0) return Fail(FString::Printf(TEXT("overshot the aim point by %.0f m at %.0f m AGL (no go-around in the test pilot)"), -Along, Agl));
		const double Heading = CentreLineHeading(Agl < 30.0 ? 500.0 : 800.0);
		if (Agl < 5.0)
		{
			FlyPlane(Heading, -0.5, 0.0, 0.0, 3.0);  // flare: power off, wings level, settle
		}
		else
		{
			FlyPlane(Heading, ApproachVs(Agl, Along), 33.0, -1.0, Agl < 20.0 ? 5.0 : 25.0);
		}
		return EResult::Running;
	});
	// 22
	Add(TEXT("exit the aircraft"), 10, [this]() { Press(A::ParkingBrakeToggle); Press(A::EngineToggle); Press(A::EnterExit); }, [this]()
	{
		if (Pawn() != Hero.Get())
		{
			if (InStep() > 3.0 && Count == 0) { Press(A::EnterExit); Count = 1; }  // a second press if the first came before the engine spooled down
			return EResult::Running;
		}
		Test->TestFalse(TEXT("aircraft unoccupied"), Plane()->IsOccupied());
		return EResult::Done;
	});
	// 23
	Add(TEXT("walk to the lander and enter"), 240, Reset, [this]()
	{
		AOdysseyRocket* R = Lander();
		if (Pawn() == R) return Router()->GetContext() == EOdysseyControlContext::Rocket ? EResult::Done : EResult::Running;
		if (Hero->GetVehicleInReach() == R)
		{
			if (Now() - MarkTime > 1.0) { Press(A::EnterExit); MarkTime = Now(); }
			return EResult::Running;
		}
		WalkTo(FVector2D(R->GetInteractionLocation()), 60.0);
		return EResult::Running;
	});
	// 24
	Add(TEXT("lander cockpit camera"), 10, Reset, [this]() { return CycleCameraTo(EOdysseyCameraKind::RocketCockpit); });
	// 25
	Add(TEXT("lander systems power-up (self-test)"), 30, [this]() { Press(A::SystemsToggle); }, [this]()
	{
		return Lander()->AreSystemsOnline() ? EResult::Done : EResult::Running;
	});
	// 26
	Add(TEXT("autopilot launch"), 60, [this]() { Press(A::AutopilotToggle); }, [this]()
	{
		AOdysseyRocket* R = Lander();
		if (R->GetControlAuthority() != EOdysseyControlAuthority::Autopilot) return InStep() > 2.0 ? Fail(TEXT("autopilot did not engage")) : EResult::Running;
		if (R->GetAltitudeM() > 4000.0)
		{
			Info(FString::Printf(TEXT("autopilot ascent: %.0f m, %.0f m/s, fuel %.0f%%"), R->GetAltitudeM(), R->GetVelocityCms().Z / 100.0, R->GetFuelFraction() * 100.0));
			return EResult::Done;
		}
		return EResult::Running;
	});
	// 27
	Add(TEXT("manual control during ascent"), 20, [this, Reset]() { Reset(); Press(A::AutopilotToggle); }, [this]()
	{
		AOdysseyRocket* R = Lander();
		Axis(Ax::Throttle, 1.f);  // keep the lever up
		if (InStep() < 0.5) return EResult::Running;
		const EOdysseyControlAuthority Au = R->GetControlAuthority();
		if (Au == EOdysseyControlAuthority::Autopilot) return Fail(TEXT("autopilot still engaged"));
		// roll about the long axis with the stick: a real manual command, harmless to the climb
		if (InStep() < 1.5) { Axis(Ax::Roll, 1.f); Value = FMath::Max(Value, R->GetAngularVelocityDeg().Size()); return EResult::Running; }
		if (InStep() < 4.0) return EResult::Running;  // hands off: assisted mode damps the rate
		Info(FString::Printf(TEXT("manual (%s): peak rate %.1f deg/s, now %.1f deg/s"), *OdysseyGameplay::AuthorityName(Au), Value, R->GetAngularVelocityDeg().Size()));
		return Value > 2.0 ? EResult::Done : Fail(TEXT("manual roll command had no effect"));
	});
	// 28
	Add(TEXT("external camera and back to the cockpit"), 10, Reset, [this]()
	{
		Axis(Ax::Throttle, 1.f);
		if (!bFlag)
		{
			if (CycleCameraTo(EOdysseyCameraKind::RocketExternal) == EResult::Done) { bFlag = true; Count = 0; }
			return EResult::Running;
		}
		return CycleCameraTo(EOdysseyCameraKind::RocketCockpit);
	});
	// 29
	Add(TEXT("manual cut-off and coast into space"), 240, Reset, [this]()
	{
		AOdysseyRocket* R = Lander();
		const double Vz = R->GetVelocityCms().Z / 100.0;
		if (!bFlag)
		{
			// the pilot reads the HUD coast line ("COAST -> SPACE AT n m/s") and cuts when it shows ~40
			const double Arrive = R->PredictCoastVzAtM(R->Definition->SpaceAltitudeM);
			Axis(Ax::Throttle, 1.f);
			if (Arrive >= 40.0) { Press(A::ThrottleCut); bFlag = true; Info(FString::Printf(TEXT("cut-off at %.0f m, %.0f m/s up, coast reaches space at %.0f m/s"), R->GetAltitudeM(), Vz, Arrive)); }
			if (R->GetFuelFraction() <= 0.0) return Fail(TEXT("out of fuel before reaching space"));
			return EResult::Running;
		}
		Axis(Ax::Throttle, -1.f);
		if (R->GetAltitudeM() > R->GetSpaceCeilingM() + 500.0) return Fail(TEXT("coasted out of the orbit band"));
		if (R->IsInSpace() && FMath::Abs(Vz) < 2.0)
		{
			Info(FString::Printf(TEXT("in space: %.0f m, vertical %.1f m/s, station keeping %d"), R->GetAltitudeM(), Vz, R->IsStationKeeping() ? 1 : 0));
			return EResult::Done;
		}
		return EResult::Running;
	});
	// 30
	Add(TEXT("RCS translation in space"), 20, [this, Reset]() { Reset(); Mark = Lander()->GetVelocityCms(); }, [this]()
	{
		AOdysseyRocket* R = Lander();
		if (InStep() < 1.5) { Axis(Ax::Strafe, 1.f); return EResult::Running; }
		const FVector DV = (R->GetVelocityCms() - Mark) / 100.0;
		const double Lateral = FVector::VectorPlaneProject(DV, R->GetActorForwardVector()).Size();
		Info(FString::Printf(TEXT("RCS strafe delta-v %.2f m/s (RCS %s)"), Lateral, R->IsRCSEnabled() ? TEXT("on") : TEXT("off")));
		return Lateral > 0.5 ? EResult::Done : Fail(TEXT("RCS strafe produced no delta-v"));
	});
	// 31
	Add(TEXT("landing assist to the pad"), 600, [this]() { Press(A::LandingAssist); }, [this]()
	{
		AOdysseyRocket* R = Lander();
		if (InStep() > 1.0 && R->GetProgram() != EOdysseyRocketProgram::Landing && !R->LandedSafely()) return Fail(TEXT("landing program not running"));
		if (R->GetContact() != EOdysseyContactState::Airborne && R->GetSpeedMs() < 0.3)
		{
			const double Off = FVector::Dist2D(R->GetActorLocation(), Complex->GetPadLocation()) / 100.0;
			Info(FString::Printf(TEXT("touchdown: safe %d, %.1f m from the pad centre, tilt %.1f deg, impact %.1f m/s, fuel %.0f%%"), R->LandedSafely() ? 1 : 0, Off,
				R->GetTiltFromVerticalDeg(), R->GetLastImpactSpeedMs(), R->GetFuelFraction() * 100.0));
			return R->LandedSafely() ? EResult::Done : Fail(TEXT("lander touched down outside the safe limits"));
		}
		return EResult::Running;
	});
	// 32
	Add(TEXT("exit the lander, back on foot"), 10, [this]() { Press(A::EnterExit); MarkTime = Now(); }, [this]()
	{
		if (Pawn() != Hero.Get())
		{
			if (Now() - MarkTime > 2.0) { Press(A::EnterExit); MarkTime = Now(); }
			return EResult::Running;
		}
		if (Router()->GetContext() != EOdysseyControlContext::Character) return EResult::Running;
		Test->TestTrue(TEXT("character on the ground beside the lander"), FVector::Dist2D(Hero->GetActorLocation(), Lander()->GetActorLocation()) < 1500.0);
		return EResult::Done;
	});
	// 33
	Add(TEXT("sortie complete"), 5, nullptr, [this]()
	{
		const UOdysseySortieSubsystem* S = World->GetSubsystem<UOdysseySortieSubsystem>();
		if (S && S->GetStep() == EOdysseySortieStep::Complete) return EResult::Done;
		return InStep() > 4.0 ? Fail(FString::Printf(TEXT("sortie not complete: %s"), S ? *S->GetObjectiveText() : TEXT("-"))) : EResult::Running;
	});
}

bool FRun::Tick()
{
	if (bDone) return true;
	if (!World.IsValid())
	{
		World = GameWorld();
		BootWall = FPlatformTime::Seconds();
		return false;
	}
	if (Index < 0)
	{
		PC = Cast<AOdysseyPlayerController>(World->GetFirstPlayerController());
		Hero = PC.IsValid() ? Cast<AOdysseyPlayerCharacter>(PC->GetPawn()) : nullptr;
		for (TActorIterator<AOdysseySurfaceComplex> It(World.Get()); It; ++It) { Complex = *It; }
		const bool bReady = PC.IsValid() && Hero.IsValid() && Complex.IsValid() && Router() && Mgr() && Cam() && World->GetTimeSeconds() > 3.0;
		if (!bReady)
		{
			if (FPlatformTime::Seconds() - BootWall > 120.0)
			{
				Test->AddError(TEXT("station map / player / surface complex never became ready (run on L_EarthCommand_Slice with -game)"));
				bDone = true;
			}
			return false;
		}
		if (!Hero->InputEnabled())
		{
			Info(TEXT("pawn input held by the game mode (no backend session) — enabling it, as the offline demo does"));
			Hero->EnableInput(PC.Get());
		}
		Build();
		Index = 0;
		StepStart = Now();
		Info(FString::Printf(TEXT("flow start: %d steps"), Steps.Num()));
		if (Steps[0].Enter) Steps[0].Enter();
		return false;
	}
	ClearInput();
	FStep& S = Steps[Index];
	if (const AOdysseyVehicleBase* V = Cast<AOdysseyVehicleBase>(Pawn()); V && Now() - LastTelemetry > 8.0)
	{
		LastTelemetry = Now();
		const FRotator R = V->GetActorRotation();
		Info(FString::Printf(TEXT("  t=%.0f %s pos (%.0f, %.0f) m AGL %.1f alt %.0f spd %.1f vs %.1f P/R/Y %.1f/%.1f/%.1f thr %.2f %s %s %s"), Now(), *V->GetName(),
			V->GetActorLocation().X / 100.0, V->GetActorLocation().Y / 100.0, V->GetAltitudeAGLM(), V->GetAltitudeM(), V->GetSpeedMs(), V->GetVelocityCms().Z / 100.0,
			R.Pitch, R.Roll, R.Yaw, V->GetThrottle(), *OdysseyGameplay::ContactName(V->GetContact()), *OdysseyGameplay::AuthorityName(V->GetControlAuthority()),
			*OdysseyGameplay::PowerName(V->GetPower())));
	}
	EResult R = S.Tick();
	if (R == EResult::Running && InStep() > S.TimeoutSeconds)
	{
		R = EResult::Failed;
		Why = FString::Printf(TEXT("timed out after %.0f s"), S.TimeoutSeconds);
	}
	if (R == EResult::Failed)
	{
		Test->AddError(FString::Printf(TEXT("step %d \"%s\" failed: %s"), Index + 1, *S.Name, *Why));
		ClearInput();
		bDone = true;
		return true;
	}
	if (R == EResult::Done)
	{
		Info(FString::Printf(TEXT("step %d/%d PASS  %s  (%.1f s)"), Index + 1, Steps.Num(), *S.Name, InStep()));
		ClearInput();
		if (++Index >= Steps.Num())
		{
			Info(FString::Printf(TEXT("flow complete in %.0f simulated seconds"), Now()));
			bDone = true;
			return true;
		}
		StepStart = Now();
		StuckSince = Now();
		if (Steps[Index].Enter) Steps[Index].Enter();
	}
	return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGameplayFlowTest, "Odyssey.Gameplay.Flow",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOdysseyGameplayFlowTest::RunTest(const FString& Parameters)
{
	TSharedRef<OdysseyGameplayFlow::FRun> Run = MakeShared<OdysseyGameplayFlow::FRun>();
	Run->Test = this;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Run]() { return Run->Tick(); }));
	return true;
}

#endif
