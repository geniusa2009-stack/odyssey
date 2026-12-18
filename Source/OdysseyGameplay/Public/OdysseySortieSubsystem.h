// Surface sortie objectives (HUD top right): open the hangar gate, drive the rover, fly the aircraft
// (take off, climb, land), fly the lander to space and land it on the pad, return on foot. Progress
// is read from the live vehicles 4x per second — nothing is scripted or faked.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "OdysseySortieSubsystem.generated.h"

class AOdysseySurfaceComplex;

UENUM(BlueprintType)
enum class EOdysseySortieStep : uint8
{
	OpenGate,
	DriveRover,
	FlyAircraft,
	FlyLander,
	ReturnOnFoot,
	Complete
};

UCLASS()
class ODYSSEYGAMEPLAY_API UOdysseySortieSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<class AOdysseySurfaceOperations> Operations;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UOdysseySortieSubsystem, STATGROUP_Tickables); }
	virtual bool IsTickable() const override { return !IsTemplate(); }

	EOdysseySortieStep GetStep() const { return Step; }
	FString GetObjectiveText() const;
	AOdysseySurfaceComplex* GetComplex() const { return Complex.Get(); }

private:
	EOdysseySortieStep Step = EOdysseySortieStep::OpenGate;
	TWeakObjectPtr<AOdysseySurfaceComplex> Complex;
	bool bAircraftClimbed = false;
	bool bLanderReachedSpace = false;
	float Accum = 0.f;
};
