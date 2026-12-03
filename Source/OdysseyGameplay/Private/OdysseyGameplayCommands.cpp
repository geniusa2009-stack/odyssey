// Console commands for the universal gameplay layer (developer + QA). All go through the same
// possession / router / vehicle paths as player input.
#include "CoreMinimal.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "OdysseyControllable.h"
#include "OdysseyInputBindings.h"
#include "OdysseyInputRouter.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyVehicleBase.h"
#include "UObject/UObjectIterator.h"

namespace
{
	APlayerController* FirstPC(UWorld* W) { return W ? W->GetFirstPlayerController() : nullptr; }

	template <typename TEnum>
	bool ParseEnum(const FString& Name, TEnum& Out)
	{
		const UEnum* E = StaticEnum<TEnum>();
		const int64 V = E ? E->GetValueByNameString(Name, EGetByNameFlags::None) : INDEX_NONE;
		if (V == INDEX_NONE) return false;
		Out = (TEnum)V;
		return true;
	}

	FAutoConsoleCommandWithWorldAndArgs CmdPossess(TEXT("Odyssey.Possess"), TEXT("Odyssey.Possess <ActorName> — board / remote-control a vehicle"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			APlayerController* PC = FirstPC(W);
			UOdysseyPossessionManager* M = PC ? PC->FindComponentByClass<UOdysseyPossessionManager>() : nullptr;
			if (!M || Args.Num() < 1) return;
			for (TActorIterator<APawn> It(W); It; ++It)
			{
				if (It->GetName().Contains(Args[0]) && Cast<IOdysseyControllable>(*It))
				{
					FText Reason;
					const bool bOk = M->RequestPossess(*It, Reason);
					UE_LOG(LogOdysseyGameplay, Display, TEXT("Odyssey.Possess %s: %s %s"), *It->GetName(), bOk ? TEXT("ok") : TEXT("refused"), *Reason.ToString());
					return;
				}
			}
			UE_LOG(LogOdysseyGameplay, Display, TEXT("Odyssey.Possess: no controllable named like '%s'"), *Args[0]);
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdExit(TEXT("Odyssey.Exit"), TEXT("Odyssey.Exit [force] — leave the vehicle"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			APlayerController* PC = FirstPC(W);
			if (UOdysseyPossessionManager* M = PC ? PC->FindComponentByClass<UOdysseyPossessionManager>() : nullptr)
			{
				FText Reason;
				const bool bOk = M->ExitToCharacter(Reason, Args.Num() > 0 && Args[0] == TEXT("force"));
				UE_LOG(LogOdysseyGameplay, Display, TEXT("Odyssey.Exit: %s %s"), bOk ? TEXT("ok") : TEXT("refused"), *Reason.ToString());
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdAction(TEXT("Odyssey.Action"), TEXT("Odyssey.Action <EOdysseyControlAction name> — e.g. EngineToggle, AutopilotToggle, LandingAssist"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			APlayerController* PC = FirstPC(W);
			UOdysseyInputRouter* R = PC ? PC->FindComponentByClass<UOdysseyInputRouter>() : nullptr;
			EOdysseyControlAction A;
			if (R && Args.Num() > 0 && ParseEnum(Args[0], A))
			{
				UE_LOG(LogOdysseyGameplay, Display, TEXT("Odyssey.Action %s: %s"), *Args[0], R->DispatchAction(A) ? TEXT("done") : TEXT("not available"));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdMode(TEXT("Odyssey.Vehicle.Mode"), TEXT("Odyssey.Vehicle.Mode <Manual|Assisted|Autopilot|None>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			APlayerController* PC = FirstPC(W);
			AOdysseyVehicleBase* V = PC ? Cast<AOdysseyVehicleBase>(PC->GetPawn()) : nullptr;
			EOdysseyControlAuthority A;
			if (V && Args.Num() > 0 && ParseEnum(Args[0], A))
			{
				UE_LOG(LogOdysseyGameplay, Display, TEXT("Odyssey.Vehicle.Mode %s: %s"), *Args[0], V->SetControlMode(A) ? TEXT("ok") : TEXT("refused"));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdCamera(TEXT("Odyssey.Camera"), TEXT("Odyssey.Camera [next|<profile id>]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			APlayerController* PC = FirstPC(W);
			AOdysseyPlayerCameraManager* C = PC ? Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager) : nullptr;
			if (!C) return;
			const bool bOk = Args.Num() == 0 || Args[0] == TEXT("next") ? C->CycleProfile() : C->SetProfile(FName(*Args[0]));
			UE_LOG(LogOdysseyGameplay, Display, TEXT("Odyssey.Camera -> %s (%s)"), *C->GetActiveProfileId().ToString(), bOk ? TEXT("changed") : TEXT("unchanged"));
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdRebind(TEXT("Odyssey.Input.Rebind"), TEXT("Odyssey.Input.Rebind <Context> <Action> <Key> — e.g. Rocket AutopilotToggle P"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			EOdysseyControlContext C;
			EOdysseyControlAction A;
			if (Args.Num() >= 3 && ParseEnum(Args[0], C) && ParseEnum(Args[1], A))
			{
				const bool bOk = UOdysseyInputBindings::GetMutable()->RebindAction(C, A, FKey(*Args[2]));
				UE_LOG(LogOdysseyGameplay, Display, TEXT("Odyssey.Input.Rebind: %s"), bOk ? TEXT("saved") : TEXT("invalid key"));
			}
		}));

	FAutoConsoleCommandWithWorld CmdRecenter(TEXT("Odyssey.Input.Recenter"), TEXT("Recentre gyro / camera motion and the camera"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
		{
			APlayerController* PC = FirstPC(W);
			if (UOdysseyInputRouter* R = PC ? PC->FindComponentByClass<UOdysseyInputRouter>() : nullptr) R->RecenterMotion();
		}));

	FAutoConsoleCommandWithWorld CmdStatus(TEXT("Odyssey.Gameplay.Status"), TEXT("Log possession, input context, providers, camera and vehicle state"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
		{
			APlayerController* PC = FirstPC(W);
			if (!PC) return;
			const UOdysseyPossessionManager* M = PC->FindComponentByClass<UOdysseyPossessionManager>();
			const UOdysseyInputRouter* R = PC->FindComponentByClass<UOdysseyInputRouter>();
			const AOdysseyPlayerCameraManager* C = Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager);
			UE_LOG(LogOdysseyGameplay, Display, TEXT("pawn %s, home %s, in vehicle %d, context %s, camera %s"), *GetNameSafe(PC->GetPawn()),
				M ? *GetNameSafe(M->GetHomeCharacter()) : TEXT("-"), M && M->IsInVehicle() ? 1 : 0, R ? *OdysseyGameplay::ContextName(R->GetContext()) : TEXT("-"),
				C ? *C->GetActiveProfileId().ToString() : TEXT("-"));
			if (R)
			{
				for (const FString& L : R->DescribeProviders()) UE_LOG(LogOdysseyGameplay, Display, TEXT("  %s"), *L);
			}
			if (const IOdysseyControllable* Ctl = Cast<IOdysseyControllable>(PC->GetPawn()))
			{
				FOdysseyHUDData H;
				Ctl->GetHUDData(H);
				UE_LOG(LogOdysseyGameplay, Display, TEXT("  %s  %s  speed %.1f m/s  alt %.1f m  vs %.1f  thr %.2f  fuel %.2f"), *H.Title.ToString(),
					*OdysseyGameplay::AuthorityName(H.Authority), H.SpeedMs, H.AltitudeM, H.VerticalSpeedMs, H.Throttle, H.Fuel);
				for (const FString& L : H.Lines) UE_LOG(LogOdysseyGameplay, Display, TEXT("    %s"), *L);
				for (const FString& L : H.Warnings) UE_LOG(LogOdysseyGameplay, Display, TEXT("    ! %s"), *L);
			}
		}));
}
