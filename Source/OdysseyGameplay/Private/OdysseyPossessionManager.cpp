#include "OdysseyPossessionManager.h"
#include "OdysseyExplorer.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyControllable.h"
#include "OdysseyDrone.h"
#include "OdysseyInputRouter.h"
#include "OdysseyVehicleBase.h"

#define LOCTEXT_NAMESPACE "OdysseyPossession"

namespace
{
	bool IsVehicle(const APawn* P) { return P && P->IsA<AOdysseyVehicleBase>(); }

	// Capsule of the character that steps out (falls back to the default astronaut size).
	void CapsuleOf(const APawn* Home, float& R, float& H)
	{
		R = 34.f;
		H = 90.f;
		if (const ACharacter* C = Cast<ACharacter>(Home))
		{
			C->GetCapsuleComponent()->GetScaledCapsuleSize(R, H);
		}
	}
}

UOdysseyPossessionManager::UOdysseyPossessionManager()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UOdysseyPossessionManager* UOdysseyPossessionManager::FindFor(const AActor* Actor)
{
	if (!Actor)
	{
		return nullptr;
	}
	if (const AController* C = Cast<AController>(Actor))
	{
		return C->FindComponentByClass<UOdysseyPossessionManager>();
	}
	if (const APawn* P = Cast<APawn>(Actor); P && P->GetController())
	{
		return P->GetController()->FindComponentByClass<UOdysseyPossessionManager>();
	}
	// An unpossessed actor (a seated character, a remote operator): the local player's manager.
	if (const UWorld* W = Actor->GetWorld())
	{
		if (const APlayerController* PC = W->GetFirstPlayerController())
		{
			return PC->FindComponentByClass<UOdysseyPossessionManager>();
		}
	}
	return nullptr;
}

APlayerController* UOdysseyPossessionManager::PC() const
{
	return Cast<APlayerController>(GetOwner());
}

APawn* UOdysseyPossessionManager::GetCurrent() const
{
	const APlayerController* P = PC();
	return P ? P->GetPawn() : nullptr;
}

bool UOdysseyPossessionManager::IsInVehicle() const
{
	return Vehicle.IsValid() && GetCurrent() == Vehicle.Get();
}

IOdysseyControllable* UOdysseyPossessionManager::GetControllable() const
{
	return Cast<IOdysseyControllable>(GetCurrent());
}

EOdysseyControlContext UOdysseyPossessionManager::GetContext() const
{
	const IOdysseyControllable* C = GetControllable();
	return C ? C->GetControlContext() : EOdysseyControlContext::None;
}

void UOdysseyPossessionManager::BeginPlay()
{
	Super::BeginPlay();
	if (APawn* P = GetCurrent(); P && !IsVehicle(P))
	{
		Home = P;
	}
}

void UOdysseyPossessionManager::Refuse(const FText& Reason)
{
	LastRefusal = Reason;
	UE_LOG(LogOdysseyGameplay, Log, TEXT("possession refused: %s"), *Reason.ToString());
	if (UOdysseyInputRouter* R = GetOwner() ? GetOwner()->FindComponentByClass<UOdysseyInputRouter>() : nullptr)
	{
		R->PushNotice(Reason.ToString(), 3.f);  // the player always sees why
	}
	FOdysseyGameplayFeedback::Fire(GetOwner(), EOdysseyFeedback::Warning, 0.5f);
}

void UOdysseyPossessionManager::Broadcast(APawn* Previous, APawn* Current)
{
	++Transitions;
	LastRefusal = FText::GetEmpty();
	UE_LOG(LogOdysseyGameplay, Log, TEXT("possession: %s -> %s (%s)"), Previous ? *Previous->GetName() : TEXT("none"),
		Current ? *Current->GetName() : TEXT("none"), *OdysseyGameplay::ContextName(GetContext()));
	OnPossessionChanged.Broadcast(Previous, Current);
}

bool UOdysseyPossessionManager::PossessChecked(APawn* Target, FText& OutReason)
{
	APlayerController* P = PC();
	if (!P || !Target)
	{
		OutReason = LOCTEXT("NoController", "No player controller.");
		return false;
	}
	P->Possess(Target);
	if (P->GetPawn() != Target)
	{
		OutReason = LOCTEXT("PossessFailed", "Control could not be taken.");
		return false;
	}
	return true;
}

bool UOdysseyPossessionManager::RequestPossess(APawn* Target, FText& OutReason)
{
	const AOdysseyVehicleBase* V = Cast<AOdysseyVehicleBase>(Target);
	return V && !V->bHasSeat ? PossessRemote(Target, OutReason) : EnterVehicle(Target, OutReason);
}

bool UOdysseyPossessionManager::EnterVehicle(APawn* Target, FText& OutReason)
{
	APlayerController* P = PC();
	IOdysseyControllable* C = Cast<IOdysseyControllable>(Target);
	if (!P || !C || !IsValid(Target))
	{
		OutReason = LOCTEXT("NotControllable", "That cannot be controlled.");
		Refuse(OutReason);
		return false;
	}
	if (const AOdysseyVehicleBase* V = Cast<AOdysseyVehicleBase>(Target); V && !V->bHasSeat)
	{
		return PossessRemote(Target, OutReason);
	}
	if (Vehicle.IsValid())
	{
		OutReason = LOCTEXT("AlreadyInside", "Leave the current vehicle first.");
		Refuse(OutReason);
		return false;
	}
	if (!C->CanPossess(P, OutReason))
	{
		Refuse(OutReason);
		return false;
	}
	APawn* Previous = P->GetPawn();
	if (Previous && !IsVehicle(Previous))
	{
		Home = Previous;
		LastSafeHome = Previous->GetActorTransform();
	}
	if (Home.IsValid())
	{
		Board(Target);
	}
	if (!PossessChecked(Target, OutReason))
	{
		// roll back: the character stays the player's
		if (Home.IsValid())
		{
			Unboard(Target, LastSafeHome);
			P->Possess(Home.Get());
		}
		Refuse(OutReason);
		return false;
	}
	Vehicle = Target;
	bRemote = false;
	Target->OnDestroyed.AddUniqueDynamic(this, &UOdysseyPossessionManager::HandleTargetDestroyed);
	if (IOdysseyControllable* HC = Cast<IOdysseyControllable>(Home.Get()))
	{
		HC->OnReleasedByPlayer(P);
	}
	C->OnPossessedByPlayer(P);
	Broadcast(Previous, Target);
	return true;
}

bool UOdysseyPossessionManager::PossessRemote(APawn* Target, FText& OutReason)
{
	APlayerController* P = PC();
	IOdysseyControllable* C = Cast<IOdysseyControllable>(Target);
	if (!P || !C || !IsValid(Target))
	{
		OutReason = LOCTEXT("NotControllable", "That cannot be controlled.");
		Refuse(OutReason);
		return false;
	}
	if (Vehicle.IsValid())
	{
		OutReason = LOCTEXT("AlreadyInside", "Leave the current vehicle first.");
		Refuse(OutReason);
		return false;
	}
	if (!C->CanPossess(P, OutReason))
	{
		Refuse(OutReason);
		return false;
	}
	APawn* Previous = P->GetPawn();
	if (Previous && !IsVehicle(Previous))
	{
		Home = Previous;
		LastSafeHome = Previous->GetActorTransform();
		if (ACharacter* Ch = Cast<ACharacter>(Previous))
		{
			Ch->GetCharacterMovement()->StopMovementImmediately();  // the operator stands still
		}
	}
	if (!PossessChecked(Target, OutReason))
	{
		if (Home.IsValid()) P->Possess(Home.Get());
		Refuse(OutReason);
		return false;
	}
	Vehicle = Target;
	bRemote = true;
	if (AOdysseyDrone* D = Cast<AOdysseyDrone>(Target))
	{
		D->SetOperator(Home.Get());
	}
	Target->OnDestroyed.AddUniqueDynamic(this, &UOdysseyPossessionManager::HandleTargetDestroyed);
	if (IOdysseyControllable* HC = Cast<IOdysseyControllable>(Home.Get()))
	{
		HC->OnReleasedByPlayer(P);
	}
	C->OnPossessedByPlayer(P);
	Broadcast(Previous, Target);
	return true;
}

bool UOdysseyPossessionManager::ExitToCharacter(FText& OutReason, bool bForce)
{
	APlayerController* P = PC();
	APawn* V = Vehicle.Get();
	if (!P || !V)
	{
		OutReason = LOCTEXT("NotInVehicle", "Not controlling a vehicle.");
		return false;
	}
	IOdysseyControllable* C = Cast<IOdysseyControllable>(V);
	if (!bForce && C && !C->CanRelease(OutReason))
	{
		Refuse(OutReason);
		return false;
	}
	FTransform At = LastSafeHome;
	if (!bRemote && Home.IsValid())
	{
		if (!FindExit(V, At))
		{
			if (!bForce)
			{
				OutReason = LOCTEXT("NoExit", "No safe place to step out here.");
				Refuse(OutReason);
				return false;
			}
			// emergency: straight above the vehicle's hull, the capsule clear of it
			At = FTransform(FRotator(0, V->GetActorRotation().Yaw, 0), V->GetActorLocation() + FVector(0, 0, V->GetComponentsBoundingBox().GetExtent().Z + 120.f));
		}
	}
	V->OnDestroyed.RemoveDynamic(this, &UOdysseyPossessionManager::HandleTargetDestroyed);
	if (AOdysseyVehicleBase* VB = Cast<AOdysseyVehicleBase>(V))
	{
		VB->SetOccupant(nullptr);
	}
	if (APawn* H = Home.Get())
	{
		if (!bRemote)
		{
			Unboard(V, At);
		}
		P->Possess(H);
	}
	else
	{
		P->UnPossess();
	}
	if (C)
	{
		C->OnReleasedByPlayer(P);
	}
	if (IOdysseyControllable* HC = Cast<IOdysseyControllable>(Home.Get()))
	{
		HC->OnPossessedByPlayer(P);
	}
	Vehicle = nullptr;
	bRemote = false;
	if (!Home.IsValid())
	{
		OnReleasedWithoutHome.Broadcast();
	}
	Broadcast(V, P->GetPawn());
	return true;
}

void UOdysseyPossessionManager::Board(APawn* InVehicle)
{
	APawn* H = Home.Get();
	if (!H)
	{
		return;
	}
	if (ACharacter* Ch = Cast<ACharacter>(H))
	{
		Ch->GetCharacterMovement()->StopMovementImmediately();
		Ch->GetCharacterMovement()->DisableMovement();
	}
	H->SetActorEnableCollision(false);
	H->SetActorHiddenInGame(true);
	FTransform Seat = InVehicle->GetActorTransform();
	if (AOdysseyVehicleBase* VB = Cast<AOdysseyVehicleBase>(InVehicle))
	{
		Seat = VB->GetSeatTransform();
		VB->SetOccupant(H);
	}
	H->SetActorTransform(Seat, false, nullptr, ETeleportType::TeleportPhysics);
	H->AttachToActor(InVehicle, FAttachmentTransformRules::KeepWorldTransform);
}

void UOdysseyPossessionManager::Unboard(APawn* InVehicle, const FTransform& At)
{
	APawn* H = Home.Get();
	if (!H)
	{
		return;
	}
	H->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	H->SetActorLocationAndRotation(At.GetLocation(), FRotator(0, At.Rotator().Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	H->SetActorHiddenInGame(false);
	H->SetActorEnableCollision(true);
	if (ACharacter* Ch = Cast<ACharacter>(H))
	{
		Ch->GetCharacterMovement()->StopMovementImmediately();
		Ch->GetCharacterMovement()->SetMovementMode(MOVE_Falling);  // settles onto the ground the same frame
	}
	if (AOdysseyVehicleBase* VB = Cast<AOdysseyVehicleBase>(InVehicle))
	{
		VB->SetOccupant(nullptr);
	}
	LastSafeHome = FTransform(FRotator(0, At.Rotator().Yaw, 0), At.GetLocation());
}

bool UOdysseyPossessionManager::IsSpotFree(const FVector& Loc, const AActor* Ignore) const
{
	float R, H;
	CapsuleOf(Home.Get(), R, H);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OdysseyExitSpot), false, Ignore);
	Params.AddIgnoredActor(Home.Get());
	return !GetWorld()->OverlapBlockingTestByChannel(Loc, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(R, H), Params);
}

bool UOdysseyPossessionManager::FindExit(APawn* InVehicle, FTransform& Out) const
{
	if (const AOdysseyExplorer* Explorer = Cast<AOdysseyExplorer>(InVehicle))
	{
		return Explorer->FindCabinExit(Home.Get(), Out);
	}
	const IOdysseyControllable* C = Cast<IOdysseyControllable>(InVehicle);
	TArray<FTransform> Candidates;
	if (C)
	{
		C->GetExitCandidates(Candidates);
	}
	Candidates.Add(FTransform(InVehicle->GetActorRotation(), InVehicle->GetActorLocation() + InVehicle->GetActorRightVector() * -350.f));
	float R, H;
	CapsuleOf(Home.Get(), R, H);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OdysseyExitGround), false, InVehicle);
	Params.AddIgnoredActor(Home.Get());
	for (const FTransform& T : Candidates)
	{
		// stand on the ground below the candidate (steps out of a cockpit, down a ladder)
		const FVector Top = T.GetLocation() + FVector(0, 0, 150.f);
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Top, Top - FVector(0, 0, 2500.f), ECC_Visibility, Params))
		{
			continue;  // nothing to stand on (in flight / over the void)
		}
		const FVector Stand = Hit.ImpactPoint + FVector(0, 0, H + 4.f);
		if (Hit.ImpactNormal.Z < 0.7f || !IsSpotFree(Stand, InVehicle))
		{
			continue;
		}
		// a clear line from the seat to the exit point (no stepping through walls)
		FHitResult Wall;
		const FVector From = InVehicle->GetActorLocation() + FVector(0, 0, 50.f);
		if (GetWorld()->LineTraceSingleByChannel(Wall, From, Stand, ECC_Visibility, Params) && Wall.GetActor() != Home.Get())
		{
			// the hull often blocks the line from its own centre; accept when the hit is the vehicle itself
			if (Wall.GetActor() && Wall.GetActor() != InVehicle)
			{
				continue;
			}
		}
		Out = FTransform(FRotator(0, T.Rotator().Yaw, 0), Stand);
		return true;
	}
	return false;
}

void UOdysseyPossessionManager::HandleTargetDestroyed(AActor* Destroyed)
{
	if (Destroyed != Vehicle.Get())
	{
		return;
	}
	UE_LOG(LogOdysseyGameplay, Warning, TEXT("controlled vehicle %s destroyed: emergency exit"), *Destroyed->GetName());
	FText Reason;
	if (!ExitToCharacter(Reason, true))
	{
		Recover(TEXT("vehicle destroyed"));
	}
	++Recoveries;
}

void UOdysseyPossessionManager::Recover(const TCHAR* Why)
{
	APlayerController* P = PC();
	if (!P)
	{
		return;
	}
	++Recoveries;
	UE_LOG(LogOdysseyGameplay, Warning, TEXT("possession recovery (%s)"), Why);
	if (APawn* V = Vehicle.Get())
	{
		V->OnDestroyed.RemoveDynamic(this, &UOdysseyPossessionManager::HandleTargetDestroyed);
	}
	Vehicle = nullptr;
	bRemote = false;
	if (APawn* H = Home.Get())
	{
		if (H->GetAttachParentActor())
		{
			Unboard(nullptr, LastSafeHome);
		}
		H->SetActorHiddenInGame(false);
		H->SetActorEnableCollision(true);
		if (ACharacter* Ch = Cast<ACharacter>(H); Ch && Ch->GetCharacterMovement()->MovementMode == MOVE_None)
		{
			Ch->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
		P->Possess(H);
	}
	else if (AGameModeBase* GM = GetWorld()->GetAuthGameMode(); GM && P->GetPawn() == nullptr && !OnReleasedWithoutHome.IsBound())
	{
		GM->RestartPlayer(P);  // no character left: spawn a fresh one at a player start
		if (APawn* NewPawn = P->GetPawn(); NewPawn && !IsVehicle(NewPawn))
		{
			Home = NewPawn;
		}
	}
	else
	{
		OnReleasedWithoutHome.Broadcast();
	}
	Broadcast(nullptr, P->GetPawn());
}

void UOdysseyPossessionManager::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	APlayerController* P = PC();
	if (!P)
	{
		return;
	}
	APawn* Current = P->GetPawn();
	if (!Home.IsValid() && Current && !IsVehicle(Current) && Cast<IOdysseyControllable>(Current))
	{
		Home = Current;  // the game mode possessed the character after BeginPlay
	}
	SinceCheck += DeltaTime;
	if (SinceCheck < 0.25f)
	{
		return;  // the fail-safe is cheap but needn't run every frame
	}
	SinceCheck = 0.f;

	if (Vehicle.IsValid() || bRemote)
	{
		// the controlled vehicle vanished or someone else took the controller away
		if (!Vehicle.IsValid() || Vehicle->IsActorBeingDestroyed())
		{
			Recover(TEXT("vehicle lost"));
			return;
		}
		if (Current != Vehicle.Get())
		{
			Recover(TEXT("controller no longer on the vehicle"));
			return;
		}
	}
	else if (Current == Home.Get() && Current)
	{
		if (const ACharacter* Ch = Cast<ACharacter>(Current); Ch && Ch->GetCharacterMovement()->IsMovingOnGround())
		{
			LastSafeHome = FTransform(FRotator(0, Ch->GetActorRotation().Yaw, 0), Ch->GetActorLocation());
		}
		if (Current->GetActorLocation().Z < -100000.0)
		{
			// fell out of the world: back to the last safe ground
			Current->SetActorLocation(LastSafeHome.GetLocation(), false, nullptr, ETeleportType::ResetPhysics);
			++Recoveries;
			UE_LOG(LogOdysseyGameplay, Warning, TEXT("character fell out of the world: restored to last safe ground"));
		}
	}
	else if (!Current && Home.IsValid())
	{
		Recover(TEXT("controller left without a pawn"));
	}
}

#undef LOCTEXT_NAMESPACE
