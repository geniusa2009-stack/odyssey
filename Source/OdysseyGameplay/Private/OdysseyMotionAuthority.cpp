#include "OdysseyMotionAuthority.h"

UOdysseyMotionAuthorityComponent::UOdysseyMotionAuthorityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UOdysseyMotionAuthorityComponent::Set(EOdysseyControlAuthority New)
{
	if (New == Authority)
	{
		return;
	}
	const EOdysseyControlAuthority Previous = Authority;
	Authority = New;
	++Transitions;
	UE_LOG(LogOdysseyGameplay, Log, TEXT("%s motion authority: %s -> %s"), *GetNameSafe(GetOwner()),
		*OdysseyGameplay::AuthorityName(Previous), *OdysseyGameplay::AuthorityName(New));
	OnAuthorityChanged.Broadcast(Previous, New);
}

void UOdysseyMotionAuthorityComponent::RequestCinematic(UObject* Owner)
{
	CinematicOwner = Owner;
	Set(EOdysseyControlAuthority::Cinematic);
}

bool UOdysseyMotionAuthorityComponent::RequestGameplay(EOdysseyControlAuthority NewAuthority)
{
	if (NewAuthority == EOdysseyControlAuthority::Cinematic)
	{
		return false;  // use RequestCinematic
	}
	if (Authority == EOdysseyControlAuthority::Cinematic && bCinematicLocked)
	{
		UE_LOG(LogOdysseyGameplay, Log, TEXT("%s: gameplay authority refused (cinematic locked)"), *GetNameSafe(GetOwner()));
		return false;
	}
	CinematicOwner.Reset();
	Set(NewAuthority);
	return true;
}
