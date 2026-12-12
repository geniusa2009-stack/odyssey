// Landing assist of the LV-2 lander on the Earth Command surface complex, from two starts:
//
//   A. holding in the orbit band (13 km) 60 m off the pad, drifting 1 m/s  -> deorbit, flip, descent;
//   B. mid-descent at 3 km, 80 m/s down, 120 m off the pad, drifting 6 m/s away from it;
//   C. in the orbit band straight above the pad: the deorbit points the nose exactly down, so the flip
//      back upright is an exact half turn (regression: the attitude controller used to dither there).
//
// Each must end in a safe touchdown (legs down, within the speed / tilt limits) on the pad, with the
// player still in the cockpit and the landing driven by the LANDING action only.
//
//   UnrealEditor-Cmd Odyssey.uproject /Game/Earth/EarthCommand/Maps/L_EarthCommand_Slice -game -nullrhi
//       -unattended -nosound -benchmark -fps=60 -ini:Game:[/Script/OdysseyBackend.OdysseyBackendSettings]:bOfflineDemo=True
//       -ExecCmds="Automation RunTests Odyssey.Gameplay.LanderLanding" -TestExit="Automation Test Queue Empty"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "OdysseyGameMode.h"
#include "OdysseyInputRouter.h"
#include "OdysseyPlayerCharacter.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyRocket.h"
#include "OdysseySurfaceComplex.h"
#include "OdysseyVehicleDefinition.h"
#include "Tests/AutomationCommon.h"

namespace OdysseyLanderLanding
{
static UWorld* GameWorld()
{
	for (const FWorldContext& C : GEngine->GetWorldContexts())
	{
		if ((C.WorldType == EWorldType::Game || C.WorldType == EWorldType::PIE) && C.World()) return C.World();
	}
	return nullptr;
}

struct FCase
{
	const TCHAR* Name;
	FVector OffsetM;      // from the pad
	FVector VelocityMs;
	float Fuel;
};

enum class EPhase { Boot, Board, AwaitSeat, PowerUp, Place, Landing, Done };

struct FRun
{
	FAutomationTestBase* Test = nullptr;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<AOdysseyPlayerController> PC;
	TWeakObjectPtr<AOdysseyPlayerCharacter> Hero;
	TWeakObjectPtr<AOdysseySurfaceComplex> Complex;
	EPhase Phase = EPhase::Boot;
	double PhaseStart = 0.0;
	double BootWall = 0.0;
	double NextLog = 0.0;
	int32 CaseIndex = 0;
	TArray<FCase> Cases = {
		{TEXT("A: from the orbit band"), FVector(60, -20, 13000), FVector(1, 0, 0), 0.45f},
		{TEXT("B: mid-descent, drifting away"), FVector(120, -90, 3000), FVector(4, -4.5, -80), 0.40f},
		{TEXT("C: from the orbit band straight overhead (half-turn flip)"), FVector(0, 0, 13000), FVector(0, 0, 0), 0.45f},
	};

	double Now() const { return World.IsValid() ? World->GetTimeSeconds() : 0.0; }
	double In() const { return Now() - PhaseStart; }
	void Go(EPhase P) { Phase = P; PhaseStart = Now(); }
	bool Fail(const FString& M) { Test->AddError(M); Phase = EPhase::Done; return true; }
	void Info(const FString& M) { Test->AddInfo(M); UE_LOG(LogTemp, Display, TEXT("[OdysseyLanding] %s"), *M); }
	AOdysseyRocket* Lander() const { return Complex->Rocket; }

	void Telemetry()
	{
		AOdysseyRocket* R = Lander();
		const FVector V = R->GetVelocityCms() / 100.0;
		const FVector To = (Complex->GetPadLocation() - R->GetActorLocation()) / 100.0;
		UE_LOG(LogTemp, Display, TEXT("[OdysseyLanding]   t=%.0f alt %.0f AGL %.1f vz %.1f hs %.1f off %.0f m (%.0f, %.0f) tilt %.1f thr %.2f prog %d phase %d fuel %.0f%%"),
			Now(), R->GetAltitudeM(), R->GetAltitudeAGLM(), V.Z, FVector2D(V.X, V.Y).Size(), FVector2D(To.X, To.Y).Size(), -To.X, -To.Y,
			R->GetTiltFromVerticalDeg(), R->GetThrottle(), (int32)R->GetProgram(), (int32)R->GetLandingPhase(), R->GetFuelFraction() * 100.f);
	}

	bool Tick()
	{
		if (Phase == EPhase::Done) return true;
		if (!World.IsValid()) { World = GameWorld(); BootWall = FPlatformTime::Seconds(); return false; }
		FText Reason;
		switch (Phase)
		{
		case EPhase::Boot:
		{
			PC = Cast<AOdysseyPlayerController>(World->GetFirstPlayerController());
			Hero = PC.IsValid() ? Cast<AOdysseyPlayerCharacter>(PC->GetPawn()) : nullptr;
			for (TActorIterator<AOdysseySurfaceComplex> It(World.Get()); It; ++It) Complex = *It;
			if (!(PC.IsValid() && Hero.IsValid() && Complex.IsValid() && Complex->Rocket && World->GetTimeSeconds() > 3.0))
			{
				if (FPlatformTime::Seconds() - BootWall > 120.0) return Fail(TEXT("station map / surface complex not ready"));
				return false;
			}
			if (!Hero->InputEnabled()) Hero->EnableInput(PC.Get());
			Go(EPhase::Board);
			return false;
		}
		case EPhase::Board:
			// This regression starts aboard. ExplorerTraversal covers the ground-to-seat route.
			Hero->SetActorLocation(Lander()->GetInteractionLocation());
			if (!PC->Possession->EnterVehicle(Lander(), Reason)) return Fail(FString::Printf(TEXT("could not board the lander: %s"), *Reason.ToString()));
			Go(EPhase::AwaitSeat);
			return false;
		case EPhase::AwaitSeat:
			if (PC->GetPawn() != Lander()) return In() > 6.0 ? Fail(TEXT("pilot did not take control")) : false;
			Go(EPhase::PowerUp);
			return false;
		case EPhase::PowerUp:
			if (!Lander()->AreSystemsOnline())
			{
				if (In() < 0.1) Lander()->PowerUpSystems(Reason);
				if (In() > 15.0) return Fail(TEXT("lander systems did not come online"));
				return false;
			}
			Go(EPhase::Place);
			return false;
		case EPhase::Place:
		{
			const FCase& C = Cases[CaseIndex];
			const FVector Pad = Complex->GetPadLocation();
			Lander()->SetControlMode(EOdysseyControlAuthority::Assisted);
			Lander()->PlaceInFlight(Pad + C.OffsetM * 100.0, FRotator(90, 0, 0), C.VelocityMs * 100.0, C.Fuel);
			Info(FString::Printf(TEXT("case %s: %.0f m up, %.0f m off the pad"), C.Name, C.OffsetM.Z, FVector2D(C.OffsetM.X, C.OffsetM.Y).Size()));
			PC->InputRouter->TestInput().Pending.Add(EOdysseyControlAction::LandingAssist);
			NextLog = Now() + 1.0;
			Go(EPhase::Landing);
			return false;
		}
		case EPhase::Landing:
		{
			AOdysseyRocket* R = Lander();
			if (Now() >= NextLog) { Telemetry(); NextLog = Now() + 4.0; }
			if (In() > 1.0 && R->GetProgram() != EOdysseyRocketProgram::Landing && R->GetContact() == EOdysseyContactState::Airborne)
			{
				return Fail(TEXT("landing program not running while airborne"));
			}
			if (In() > 400.0) return Fail(TEXT("no touchdown within 400 s"));
			if (R->GetContact() == EOdysseyContactState::Airborne || R->GetSpeedMs() > 0.3) return false;
			Telemetry();
			const double Off = FVector::Dist2D(R->GetActorLocation(), Complex->GetPadLocation()) / 100.0;
			Info(FString::Printf(TEXT("%s: touchdown safe %d, %.1f m from the pad, impact %.2f m/s, tilt %.1f deg, fuel %.0f%%, %.0f s"), Cases[CaseIndex].Name,
				R->LandedSafely() ? 1 : 0, Off, R->GetLastImpactSpeedMs(), R->GetTiltFromVerticalDeg(), R->GetFuelFraction() * 100.0, In()));
			Test->TestTrue(FString::Printf(TEXT("%s: safe touchdown"), Cases[CaseIndex].Name), R->LandedSafely());
			Test->TestTrue(FString::Printf(TEXT("%s: on the pad (inside its 50 m slab)"), Cases[CaseIndex].Name), Off < 25.0);
			Test->TestTrue(FString::Printf(TEXT("%s: pilot still aboard"), Cases[CaseIndex].Name), PC->GetPawn() == (APawn*)R);
			if (++CaseIndex >= Cases.Num()) { Phase = EPhase::Done; return true; }
			Go(EPhase::Place);
			return false;
		}
		default:
			return true;
		}
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLanderLandingTest, "Odyssey.Gameplay.LanderLanding",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOdysseyLanderLandingTest::RunTest(const FString& Parameters)
{
	TSharedRef<OdysseyLanderLanding::FRun> Run = MakeShared<OdysseyLanderLanding::FRun>();
	Run->Test = this;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Run]() { return Run->Tick(); }));
	return true;
}

#endif
