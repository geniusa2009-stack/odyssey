#include "OdysseyInteractable.h"

#include "GameFramework/Actor.h"

#define LOCTEXT_NAMESPACE "OdysseyInteractable"

FText IOdysseyInteractable::GetInteractionPrompt(const AActor* Instigator) const
{
	FText Reason;
	if (!CanInteract(Instigator, Reason))
	{
		return Reason.IsEmpty() ? FText::Format(LOCTEXT("Unavailable", "{0} unavailable"), GetInteractionName()) : Reason;
	}
	FText Verb;
	switch (GetInteractionType())
	{
	case EOdysseyInteractionType::Door:
	case EOdysseyInteractionType::Airlock:
	case EOdysseyInteractionType::VehicleDoor:
		Verb = GetInteractionState() == EOdysseyInteractionState::Active ? LOCTEXT("Close", "Close") : LOCTEXT("Open", "Open");
		break;
	case EOdysseyInteractionType::VehicleSeat: Verb = LOCTEXT("Enter", "Enter"); break;
	case EOdysseyInteractionType::Light:
	case EOdysseyInteractionType::Switch:
	case EOdysseyInteractionType::Generator:
		Verb = GetInteractionState() == EOdysseyInteractionState::Active ? LOCTEXT("TurnOff", "Turn off") : LOCTEXT("TurnOn", "Turn on");
		break;
	default: Verb = LOCTEXT("Use", "Use"); break;
	}
	return FText::Format(LOCTEXT("Prompt", "{0} {1}"), Verb, GetInteractionName());
}

FVector IOdysseyInteractable::GetInteractionLocation() const
{
	const AActor* Actor = Cast<AActor>(const_cast<IOdysseyInteractable*>(this)->_getUObject());
	return Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
}

#undef LOCTEXT_NAMESPACE
