// Earth Command surface complex: the outdoor part of the station map where the vehicles live. It is
// built at runtime east of the hangar (the station .umap cannot be edited in the GUI on this machine),
// from UOdysseyGameplaySettings, and is skipped when vehicles are already placed in the level.
//
//   hangar floor (existing) -> outer gate (locked; SURFACE OPS console) -> apron with the rover, the
//   drone and its control station, the aircraft at the runway threshold, floodlights + switch ->
//   1.4 km runway along +X -> launch pad (north) with the lander and its launch-control console.
// Everything is real collision geometry; vehicles drive / roll / land on it.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameFramework/Actor.h"

#include "OdysseySurfaceComplex.generated.h"

class AOdysseyAircraft;
class AOdysseyControlConsole;
class AOdysseyDrone;
class AOdysseyHangarGate;
class AOdysseyRocket;
class AOdysseyRover;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Odyssey Gameplay"))
class ODYSSEYGAMEPLAY_API UOdysseyGameplaySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	// Maps (short names) that get the surface complex.
	UPROPERTY(EditAnywhere, Config, Category = "Surface") TArray<FString> SurfaceComplexMaps = {TEXT("L_EarthCommand_Slice")};
	UPROPERTY(EditAnywhere, Config, Category = "Surface") bool bSpawnSurfaceComplex = true;
	// Gate centre (the east edge of the hangar floor) and the complex's frame (+X outward).
	UPROPERTY(EditAnywhere, Config, Category = "Surface") FVector GateLocation = FVector(7600, 0, 0);
	UPROPERTY(EditAnywhere, Config, Category = "Surface") bool bSpawnSun = true;
	// Outdoor exposure on the mobile renderer. The map's unbound post-process volume sets a fixed
	// exposure tuned for the lit station interior; with no Lumen bounce or built sky light on mobile,
	// the surface rendered nearly black on a phone. Outside the gate, on mobile only, this ABSOLUTE
	// AutoExposureBias replaces the map's value. -2.5 was tuned on a Galaxy A55 (+4.5 blew the
	// surface out to white; the map value left it black).
	UPROPERTY(EditAnywhere, Config, Category = "Surface") bool bMobileOutdoorExposure = true;
	UPROPERTY(EditAnywhere, Config, Category = "Surface") float MobileOutdoorExposureBias = -2.5f;
	UPROPERTY(EditAnywhere, Config, Category = "Surface") float RunwayLengthM = 1400.f;
	UPROPERTY(EditAnywhere, Config, Category = "Surface", meta = (ClampMin="1", ClampMax="4")) int32 ExplorerGeneration = 1;

	static const UOdysseyGameplaySettings* Get() { return GetDefault<UOdysseyGameplaySettings>(); }
	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseySurfaceComplex : public AActor
{
	GENERATED_BODY()

public:
	AOdysseySurfaceComplex();

	// Spawns the complex into World if the settings ask for it and no vehicles are placed yet.
	static AOdysseySurfaceComplex* SpawnIfWanted(UWorld* World);

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyHangarGate> Gate;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyControlConsole> GateConsole;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyControlConsole> LightSwitch;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyControlConsole> DroneStation;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyControlConsole> LaunchControl;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyRover> Rover;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyAircraft> Aircraft;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyRocket> Rocket;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Odyssey|Surface") TObjectPtr<AOdysseyDrone> Drone;

	// World positions of the named places (tests / objectives).
	FVector GetPadLocation() const { return PadLocation; }
	FVector GetRunwayStart() const { return RunwayStart; }
	FVector GetRunwayEnd() const { return RunwayEnd; }

	void Build();

private:
	void Slab(FName Name, const FVector& Centre, const FVector& SizeCm, const FLinearColor& Color);
	FVector PadLocation = FVector::ZeroVector;
	FVector RunwayStart = FVector::ZeroVector;
	FVector RunwayEnd = FVector::ZeroVector;
	bool bBuilt = false;
};
