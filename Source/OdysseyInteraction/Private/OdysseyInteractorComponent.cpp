// UNREAL_EDITOR_VERIFICATION_REQUIRED
#include "OdysseyInteractorComponent.h"

#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyInteractableComponent.h"
#include "OdysseyInteractable.h"

UOdysseyInteractorComponent::UOdysseyInteractorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

FName UOdysseyInteractorComponent::GetFocusedSemanticId() const
{
	return Focused.IsValid() ? Focused->GetTargetId() : NAME_None;
}

void UOdysseyInteractorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	SinceScan += DeltaTime;
	if (SinceScan < ScanIntervalSeconds)
	{
		return;
	}
	RescanNow();
}

IOdysseyInteractable* UOdysseyInteractorComponent::GetFocusedLocalInterface() const
{
	return Cast<IOdysseyInteractable>(FocusedLocal.Get());
}

FText UOdysseyInteractorComponent::GetFocusedPrompt() const
{
	if (const IOdysseyInteractable* L = GetFocusedLocalInterface())
	{
		return L->GetInteractionPrompt(GetOwner());
	}
	return Focused.IsValid() ? Focused->PromptText : FText::GetEmpty();
}

void UOdysseyInteractorComponent::RescanNow()
{
	SinceScan = 0.f;
	UOdysseyInteractableComponent* Best = nullptr;
	AActor* BestLocal = nullptr;
	FindBest(Best, BestLocal);
	FocusedLocal = BestLocal;
	if (Best != Focused.Get())
	{
		if (Focused.IsValid()) Focused->SetFocused(false);
		Focused = Best;
		if (Best) Best->SetFocused(true);
		OnFocusTargetChanged.Broadcast(Best);
	}
}

void UOdysseyInteractorComponent::FindBest(UOdysseyInteractableComponent*& OutComponent, AActor*& OutLocal) const
{
	OutComponent = nullptr;
	OutLocal = nullptr;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || Pawn->IsHidden())
	{
		return;  // not player-controlled, or boarded (the pilot is hidden inside a vehicle)
	}
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector Forward = ViewRot.Vector();
	const FVector PawnLoc = Pawn->GetActorLocation();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OdysseyInteractScan), false, Pawn);
	GetWorld()->OverlapMultiByObjectType(Overlaps, PawnLoc, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(600.f), Params);

	UOdysseyInteractableComponent* Best = nullptr;
	float BestScore = -1.f;
	AActor* BestLocal = nullptr;
	float BestLocalScore = -1.f;
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(MaxViewAngleDegrees));
	TSet<const AActor*> Seen;
	for (const FOverlapResult& O : Overlaps)
	{
		const AActor* A = O.GetActor();
		if (!A || Seen.Contains(A)) continue;
		Seen.Add(A);
		if (const IOdysseyInteractable* L = Cast<IOdysseyInteractable>(A); L && A != Pawn)
		{
			// local interactables: distance to their interaction point, a wider cone for big things
			// (vehicles), line of sight to that point (ignoring the target itself)
			const FVector P = L->GetInteractionLocation();
			const float Dist = FVector::Dist(P, PawnLoc);
			const float Range = L->GetInteractionRange();
			if (Dist <= Range)
			{
				const FVector Dir = (P - ViewLoc).GetSafeNormal();
				const float Dot = FVector::DotProduct(Forward, Dir);
				const bool bClose = Dist < Range * 0.45f;   // right next to it: facing barely matters
				if (Dot >= MinDot || (bClose && Dot > 0.f))
				{
					FCollisionQueryParams LP(SCENE_QUERY_STAT(OdysseyInteractLos), false, Pawn);
					LP.AddIgnoredActor(A);
					FHitResult Hit;
					const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc, P, ECC_Visibility, LP)
						&& Hit.GetActor() != nullptr && !Hit.GetActor()->IsAttachedTo(A);
					if (!bBlocked)
					{
						const float Score = Dot * 2.f - Dist / Range;
						if (Score > BestLocalScore)
						{
							BestLocalScore = Score;
							BestLocal = const_cast<AActor*>(A);
						}
					}
				}
			}
		}
		UOdysseyInteractableComponent* I = A->FindComponentByClass<UOdysseyInteractableComponent>();
		if (!I) continue;
		const FVector To = A->GetActorLocation() - PawnLoc;
		const float Dist = To.Size();
		if (Dist > I->InteractionRange) continue;
		const float Dot = FVector::DotProduct(Forward, (A->GetActorLocation() - ViewLoc).GetSafeNormal());
		if (Dot < MinDot) continue;
		if (I->bRequireLineOfSight)
		{
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc, A->GetActorLocation(), ECC_Visibility, Params) && Hit.GetActor() != A)
			{
				continue;
			}
		}
		const float Score = Dot * 2.f - Dist / I->InteractionRange;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = I;
		}
	}
	// one focus: the better-scoring of the two kinds (backend-bound panels win near-ties, so a door
	// beside a console never steals the station interaction)
	if (BestLocal && (!Best || BestLocalScore > BestScore + 0.25f))
	{
		OutLocal = BestLocal;
	}
	else
	{
		OutComponent = Best;
	}
}

void UOdysseyInteractorComponent::Interact()
{
	if (IOdysseyInteractable* L = GetFocusedLocalInterface())
	{
		FText Reason;
		if (L->CanInteract(GetOwner(), Reason) && L->BeginInteract(GetOwner()))
		{
			++LocalInteractions;
		}
		return;
	}
	if (Focused.IsValid())
	{
		Focused->ActivateInteraction();
	}
}

int64 UOdysseyInteractorComponent::PerformOfferedAction(int32 Index)
{
	if (!Focused.IsValid())
	{
		return 0;
	}
	const TArray<FOdysseyInteractionView> Offered = Focused->GetOfferedActions();
	if (!Offered.IsValidIndex(Index))
	{
		return 0;
	}
	return Focused->RequestAction(Offered[Index].Action, {});
}
