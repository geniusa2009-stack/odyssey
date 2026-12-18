#include "OdysseySortieSubsystem.h"
#include "OdysseySurfaceOperations.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyAircraft.h"
#include "OdysseyControlConsole.h"
#include "OdysseyRocket.h"
#include "OdysseyRover.h"
#include "OdysseySurfaceComplex.h"
#include "OdysseyVehicleDefinition.h"

void UOdysseySortieSubsystem::Tick(float Dt)
{
	if (Operations.IsValid()) return;
	Accum += Dt;
	if (Accum < 0.25f)
	{
		return;
	}
	Accum = 0.f;
	if (!Complex.IsValid())
	{
		TActorIterator<AOdysseySurfaceComplex> It(GetWorld());
		if (It)
		{
			Complex = *It;
		}
		if (!Complex.IsValid())
		{
			return;
		}
	}
	const AOdysseySurfaceComplex* C = Complex.Get();
	const EOdysseySortieStep Before = Step;
	switch (Step)
	{
	case EOdysseySortieStep::OpenGate:
		if (C->Gate && C->Gate->IsOpen()) Step = EOdysseySortieStep::DriveRover;
		break;
	case EOdysseySortieStep::DriveRover:
		if (C->Rover && C->Rover->GetDistanceTravelledM() >= 60.0 && !C->Rover->IsOccupied()) Step = EOdysseySortieStep::FlyAircraft;
		break;
	case EOdysseySortieStep::FlyAircraft:
		if (C->Aircraft)
		{
			bAircraftClimbed |= C->Aircraft->GetAltitudeAGLM() >= 100.0;
			if (bAircraftClimbed && C->Aircraft->GetContact() != EOdysseyContactState::Airborne && C->Aircraft->GetSpeedMs() < 1.0 && !C->Aircraft->IsOccupied())
			{
				Step = EOdysseySortieStep::FlyLander;
			}
		}
		break;
	case EOdysseySortieStep::FlyLander:
		if (C->Rocket)
		{
			bLanderReachedSpace |= C->Rocket->GetMaxAltitudeM() >= C->Rocket->Definition->SpaceAltitudeM;
			if (bLanderReachedSpace && C->Rocket->LandedSafely() && C->Rocket->GetContact() != EOdysseyContactState::Airborne)
			{
				Step = EOdysseySortieStep::ReturnOnFoot;
			}
		}
		break;
	case EOdysseySortieStep::ReturnOnFoot:
	{
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (PC && PC->GetPawn() && !PC->GetPawn()->IsA<AOdysseyVehicleBase>()) Step = EOdysseySortieStep::Complete;
		break;
	}
	default:
		break;
	}
	if (Step != Before)
	{
		UE_LOG(LogOdysseyGameplay, Log, TEXT("sortie: %s"), *GetObjectiveText());
	}
}

FString UOdysseySortieSubsystem::GetObjectiveText() const
{
	if (Operations.IsValid()) return Operations->Objective();
	if (!Complex.IsValid())
	{
		return FString();
	}
	switch (Step)
	{
	case EOdysseySortieStep::OpenGate: return TEXT("SORTIE 1/5 · Hangar: open the gate at the SURFACE OPS console");
	case EOdysseySortieStep::DriveRover: return TEXT("SORTIE 2/5 · Drive the rover 60 m, park it and step out");
	case EOdysseySortieStep::FlyAircraft: return bAircraftClimbed ? TEXT("SORTIE 3/5 · Land the Skylark, stop and step out")
		: TEXT("SORTIE 3/5 · Fly the Skylark: start, take off, climb above 100 m");
	case EOdysseySortieStep::FlyLander: return bLanderReachedSpace ? TEXT("SORTIE 4/5 · Land the lander safely on the pad (L = landing assist)")
		: TEXT("SORTIE 4/5 · Lander: systems, ignition, climb to space (12 km)");
	case EOdysseySortieStep::ReturnOnFoot: return TEXT("SORTIE 5/5 · Step out of the lander");
	default: return TEXT("SORTIE COMPLETE");
	}
}
