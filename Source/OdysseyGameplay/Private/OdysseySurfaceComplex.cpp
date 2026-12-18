#include "OdysseySurfaceComplex.h"
#include "OdysseySurfaceOperations.h"
#include "OdysseyExplorer.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OdysseyAircraft.h"
#include "OdysseyControlConsole.h"
#include "OdysseyDrone.h"
#include "OdysseyRocket.h"
#include "OdysseyRover.h"
#include "OdysseyNomad.h"
#include "OdysseyMantis.h"
#include "OdysseySpider.h"
#include "OdysseyShapeKit.h"
#include "OdysseyVehicleDefinition.h"

#define LOCTEXT_NAMESPACE "OdysseySurface"

namespace
{
	const FLinearColor Regolith(0.20f, 0.19f, 0.18f);
	const FLinearColor Concrete(0.42f, 0.42f, 0.41f);
	const FLinearColor Asphalt(0.08f, 0.085f, 0.09f);
	const FLinearColor PadGrey(0.30f, 0.30f, 0.31f);
	const FLinearColor Marking(0.95f, 0.95f, 0.92f);
	const FLinearColor SurfaceAmber(1.f, 0.62f, 0.1f);
	const FLinearColor SurfaceIon(0.29f, 0.72f, 1.f);
}

AOdysseySurfaceComplex::AOdysseySurfaceComplex()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

AOdysseySurfaceComplex* AOdysseySurfaceComplex::SpawnIfWanted(UWorld* World)
{
	const UOdysseyGameplaySettings* S = UOdysseyGameplaySettings::Get();
	if (!World || !S->bSpawnSurfaceComplex)
	{
		return nullptr;
	}
	FString Map = FPackageName::GetShortName(World->GetOutermost()->GetName());
	Map.RemoveFromStart(World->StreamingLevelsPrefix);
	if (!S->SurfaceComplexMaps.Contains(Map))
	{
		return nullptr;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA<AOdysseySurfaceComplex>() || It->IsA<AOdysseyVehicleBase>())
		{
			UE_LOG(LogOdysseyGameplay, Log, TEXT("surface complex: %s already present in %s — not spawning"), *It->GetName(), *Map);
			return nullptr;  // placed in the level by a designer
		}
	}
	FActorSpawnParameters P;
	P.Name = TEXT("SurfaceComplex");
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOdysseySurfaceComplex* C = World->SpawnActor<AOdysseySurfaceComplex>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	if (C)
	{
		C->Build();
	}
	return C;
}

void AOdysseySurfaceComplex::Slab(FName Name, const FVector& Centre, const FVector& SizeCm, const FLinearColor& Color)
{
	OdysseyShapeKit::Add(this, RootComponent, Name, 0, Centre, FRotator::ZeroRotator, SizeCm / 100.f, Color, true);
}

void AOdysseySurfaceComplex::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;
	UWorld* W = GetWorld();
	const UOdysseyGameplaySettings* S = UOdysseyGameplaySettings::Get();
	const FVector G = S->GateLocation;
	const double RunwayLen = FMath::Max(400.0, (double)S->RunwayLengthM) * 100.0;

	// --- ground: regolith plain east of the hangar (top 25 cm below the station floors) -------------
	// 40 km out and 40 km wide, from 100 m behind the gate (under the station floor). It was 4.1 x 4 km:
	// on a Galaxy A55 an aircraft flown straight out for two minutes left the plain and fell into the
	// void, and a rover could drive off the sides.
	Slab(TEXT("Ground"), FVector(G.X - 10000.0 + 2005000.0, 0, -75), FVector(4010000, 4000000, 100), Regolith);
	// --- apron, taxiway to the pad, runway (tops at z = 0, flush with the hangar floor) -------------
	Slab(TEXT("Apron"), FVector(G.X + 6000.0, 0, -12.5), FVector(12000, 12000, 25), Concrete);
	const bool bField=AOdysseySurfaceOperations::Enabled(W);
	const FVector Field=AOdysseySurfaceOperations::Datum();
	if (bField)
	{
		Slab(TEXT("OperationsApron"),Field+FVector(4900,0,-30),FVector(15000,6700,60),FLinearColor(.125,.142,.151));
		int PaintIndex=0;
		auto Paint=[&](FVector Offset,FVector Scale,FLinearColor Dye)
		{
			OdysseyShapeKit::Add(this,RootComponent,*FString::Printf(TEXT("DispatchPaint%d"),PaintIndex++),
				0,Field+Offset,FRotator::ZeroRotator,Scale,Dye);
		};
		for(double Side:{-1.,1.})
		{
			Paint({2300,Side*476,.35},{93,.074,.006},Marking);
			for(int I=0;I<9;++I)Paint({I*950.-1370,Side*453,.35},{1.88,.093,.006},SurfaceAmber);
			for(int I=0;I<4;++I)Paint({I*1200.-555,Side*335,.36},{.107,2.35,.006},Marking);
			for(int I=0;I<10;++I)Paint({I*974.-2210,Side*1770,.13},{.035,26,.002},Asphalt);
			for(double X:{0.,5800.})Paint({X+Side*485,0,.37},{.091,4.47,.006},SurfaceAmber);
		}
		if(W->GetFeatureLevel()>ERHIFeatureLevel::ES3_1 && !IsRunningCommandlet())
		{
			auto* Sky=NewObject<USkyAtmosphereComponent>(this);
			Sky->SetMobility(EComponentMobility::Movable);
			Sky->RegisterComponent();
			auto* Fill=NewObject<USkyLightComponent>(this);
			Fill->SetMobility(EComponentMobility::Movable);
			Fill->SetWorldLocation(Field+FVector(0,0,3000));
			Fill->SetLightColor(FLinearColor(.64,.8,1));Fill->SetIntensity(1.26f);
			Fill->SetCastShadows(false);
			Fill->RegisterComponent();
			auto* Haze=NewObject<UExponentialHeightFogComponent>(this);
			Haze->SetFogDensity(.074f);
			Haze->SetFogHeightFalloff(.26f);
			Haze->SetStartDistance(2200);
			Haze->SetFogInscatteringColor(FLinearColor(.32,.42,.52));
			Haze->SetFogMaxOpacity(.72);
			Haze->RegisterComponent();
			// Broad reflected sky on the opposite side of the gully. No extra shadow pass.
			auto* Bounce=NewObject<UDirectionalLightComponent>(this);
			Bounce->SetMobility(EComponentMobility::Movable);
			Bounce->SetCastShadows(false);
			Bounce->SetWorldRotation(FRotator(-38,-20,0));
			Bounce->SetLightColor(FLinearColor(.53,.75,1));
			Bounce->SetAtmosphereSunLight(false);
			Bounce->SetIntensity(.85f);
			Bounce->RegisterComponent();
		}
	}
	RunwayStart = FVector(G.X + 12000.0, 0, 0);
	RunwayEnd = RunwayStart + FVector(RunwayLen, 0, 0);
	Slab(TEXT("Runway"), FVector(RunwayStart.X + RunwayLen * 0.5, 0, -12.5), FVector(RunwayLen, 3000, 25), Asphalt);
	PadLocation = FVector(G.X + 8000.0, 15000, 0);
	Slab(TEXT("PadRoad"), FVector(G.X + 8000.0, 9500, -12.5), FVector(1600, 7000, 25), Concrete);
	Slab(TEXT("Pad"), FVector(PadLocation.X, PadLocation.Y, -12.5), FVector(5000, 5000, 25), PadGrey);

	// markings (visual only): runway centreline, thresholds, pad ring, apron lead-in line
	for (double X = RunwayStart.X + 3000.0; X < RunwayEnd.X - 3000.0; X += 6000.0)
	{
		OdysseyShapeKit::Add(this, RootComponent, *FString::Printf(TEXT("CL_%d"), (int32)(X / 100)), 0, FVector(X, 0, 1), FRotator::ZeroRotator, FVector(30.f, 0.9f, 0.02f), Marking);
	}
	for (int32 i = -5; i <= 5; ++i)
	{
		if (i == 0) continue;
		OdysseyShapeKit::Add(this, RootComponent, *FString::Printf(TEXT("ThrA%d"), i + 5), 0, FVector(RunwayStart.X + 1200, i * 250.0, 1), FRotator::ZeroRotator, FVector(15.f, 1.2f, 0.02f), Marking);
		OdysseyShapeKit::Add(this, RootComponent, *FString::Printf(TEXT("ThrB%d"), i + 5), 0, FVector(RunwayEnd.X - 1200, i * 250.0, 1), FRotator::ZeroRotator, FVector(15.f, 1.2f, 0.02f), Marking);
	}
	for (double X = RunwayStart.X; X <= RunwayEnd.X; X += 10000.0)
	{
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			OdysseyShapeKit::Add(this, RootComponent, *FString::Printf(TEXT("Edge_%d_%d"), (int32)(X / 100), Side + 1), 2, FVector(X, Side * 1550.0, 15), FRotator::ZeroRotator, FVector(0.25f), SurfaceAmber, false, 6.f);
		}
	}
	OdysseyShapeKit::Add(this, RootComponent, TEXT("LeadIn"), 0, FVector(G.X + 9000.0, 0, 1), FRotator::ZeroRotator, FVector(60.f, 0.3f, 0.02f), SurfaceAmber, false, 1.f);
	OdysseyShapeKit::Add(this, RootComponent, TEXT("PadRing"), 1, FVector(PadLocation.X, PadLocation.Y, 1), FRotator::ZeroRotator, FVector(36.f, 36.f, 0.02f), SurfaceIon, false, 0.6f);
	OdysseyShapeKit::Add(this, RootComponent, TEXT("PadCore"), 1, FVector(PadLocation.X, PadLocation.Y, 2), FRotator::ZeroRotator, FVector(32.f, 32.f, 0.02f), PadGrey);
	OdysseyShapeKit::Add(this, RootComponent, TEXT("PadH1"), 0, FVector(PadLocation.X, PadLocation.Y - 700, 3), FRotator::ZeroRotator, FVector(12.f, 1.5f, 0.02f), Marking);
	OdysseyShapeKit::Add(this, RootComponent, TEXT("PadH2"), 0, FVector(PadLocation.X, PadLocation.Y + 700, 3), FRotator::ZeroRotator, FVector(12.f, 1.5f, 0.02f), Marking);
	OdysseyShapeKit::Add(this, RootComponent, TEXT("PadH3"), 0, FVector(PadLocation.X, PadLocation.Y, 3), FRotator::ZeroRotator, FVector(1.5f, 14.f, 0.02f), Marking);

	// floodlight masts on the apron (switchable)
	const FVector Masts[] = {FVector(G.X + 1500.0, -5200, 0), FVector(G.X + 1500.0, 5200, 0), FVector(G.X + 10500.0, -5200, 0), FVector(G.X + 10500.0, 5200, 0), FVector(PadLocation.X - 2300, PadLocation.Y - 2300, 0)};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Masts); ++i)
	{
		OdysseyShapeKit::Add(this, RootComponent, *FString::Printf(TEXT("Mast%d"), i), 1, Masts[i] + FVector(0, 0, 900), FRotator::ZeroRotator, FVector(0.35f, 0.35f, 18.f), Concrete, true);
		OdysseyShapeKit::Add(this, RootComponent, *FString::Printf(TEXT("Lamp%d"), i), 0, Masts[i] + FVector(0, 0, 1820), FRotator::ZeroRotator, FVector(1.2f, 1.2f, 0.4f), FLinearColor(1.f, 0.95f, 0.85f), false, 5.f);
		UPointLightComponent* L = NewObject<UPointLightComponent>(this, *FString::Printf(TEXT("Flood%d"), i));
		L->SetupAttachment(RootComponent);
		L->SetMobility(EComponentMobility::Movable);
		L->SetRelativeLocation(Masts[i] + FVector(0, 0, 1700));
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(9000.f);
		L->SetAttenuationRadius(6500.f);
		L->SetCastShadows(false);  // cheap: no shadow maps for the floods
		L->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
		L->RegisterComponent();
		AddInstanceComponent(L);
	}
	if (S->bSpawnSun)
	{
		FActorSpawnParameters SP;
		SP.Name = TEXT("SurfaceSun");
		if (ADirectionalLight* Sun = W->SpawnActor<ADirectionalLight>(FVector(G.X, 0, 5000), FRotator(-38.f, 205.f, 0.f), SP))
		{
			Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			if (UDirectionalLightComponent* D = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				if(bField)
				{
					Sun->SetActorRotation(FRotator(-43,138,0));
					D->SetForwardShadingPriority(3);
					D->SetAtmosphereSunLight(true);
				}
				D->SetIntensity(bField?5.2f:4.f);
				D->SetLightColor(bField?FLinearColor(1,.96,.89):FLinearColor(1.f, 0.96f, 0.9f));
				D->SetDynamicShadowDistanceMovableLight(12000.f);
			}
		}
	}

	// Outdoor exposure on phones: bounded post-process regions covering everything outside the station
	// interior. One covers the ground and sky in front of the gate (apron, runway, pad, flight space);
	// the other covers the sky above and behind the station, above 30 m (no interior is that tall), so
	// aircraft circuits and lander flights stay lit. Each is 80 km across and 20 km high (the orbit
	// band ceiling). The station interior keeps the map's exposure.
	if (W->GetFeatureLevel() <= ERHIFeatureLevel::ES3_1 && S->bMobileOutdoorExposure)
	{
		const double Half = 4000000.0, Top = 2000000.0, Front = G.X + 200.0, InteriorTop = G.Z + 3000.0;
		auto AddRegion = [this, S](const TCHAR* Name, const FVector& Min, const FVector& Max)
		{
			UBoxComponent* Box = NewObject<UBoxComponent>(this, FName(FString(Name) + TEXT("Volume")));
			Box->SetupAttachment(RootComponent);
			Box->SetMobility(EComponentMobility::Movable);
			Box->SetBoxExtent((Max - Min) * 0.5, false);
			Box->SetRelativeLocation((Max + Min) * 0.5);
			Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);  // the PP region needs a physics body to measure distance
			Box->SetCollisionResponseToAllChannels(ECR_Ignore);       // ... but it never blocks or overlaps anything
			Box->SetGenerateOverlapEvents(false);
			Box->SetHiddenInGame(true);
			Box->RegisterComponent();
			AddInstanceComponent(Box);
			UPostProcessComponent* PP = NewObject<UPostProcessComponent>(this, Name);
			PP->SetupAttachment(Box);
			PP->bUnbound = false;
			PP->BlendRadius = 400.f;
			PP->Priority = 20.f;  // above the map's unbound volume (10), so the outdoor value always wins
			PP->Settings.bOverride_AutoExposureBias = true;
			PP->Settings.AutoExposureBias = S->MobileOutdoorExposureBias;
			PP->RegisterComponent();
			AddInstanceComponent(PP);
		};
		AddRegion(TEXT("OutdoorExposure"), FVector(Front, -Half, G.Z - 2000.0), FVector(Front + 2.0 * Half, Half, Top));
		AddRegion(TEXT("OutdoorExposureAbove"), FVector(Front - 2.0 * Half, -Half, InteriorTop), FVector(Front, Half, Top));
		UE_LOG(LogOdysseyGameplay, Log, TEXT("surface: mobile outdoor exposure bias %.1f (absolute)"), S->MobileOutdoorExposureBias);
	}

	// --- gate + consoles -------------------------------------------------------------------------
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.Name = TEXT("HangarGate");
	Gate = W->SpawnActor<AOdysseyHangarGate>(G, FRotator::ZeroRotator, P);

	P.Name = TEXT("Console_SurfaceOps");
	GateConsole = W->SpawnActor<AOdysseyControlConsole>(G + FVector(-500, 900, 60), FRotator::ZeroRotator, P);
	if (GateConsole)
	{
		GateConsole->Function = EOdysseyConsoleFunction::OpenGate;
		GateConsole->DisplayName = LOCTEXT("SurfaceOps", "SURFACE OPS console");
		GateConsole->Target = Gate;
	}
	P.Name = TEXT("Switch_Floodlights");
	LightSwitch = W->SpawnActor<AOdysseyControlConsole>(G + FVector(500, -1700, 60), FRotator::ZeroRotator, P);
	if (LightSwitch)
	{
		LightSwitch->Function = EOdysseyConsoleFunction::FloodLights;
		LightSwitch->DisplayName = LOCTEXT("Floods", "apron floodlights");
		LightSwitch->Lights.Add(this);
	}

	// --- vehicles (spawned on the ground at ride height; physics settles them) ---------------------
	auto Ride = [](const UClass* C) { return C->GetDefaultObject<AOdysseyVehicleBase>()->Definition->RideHeightCm + 5.f; };
	P.Name = FName(*FString::Printf(TEXT("ODYSSEY_Nomad_G%d"), AOdysseyNomad::GenerationFor(W)));
	W->SpawnActor<AOdysseyNomad>((bField ? Field+FVector(1300,0,0) : G+FVector(3000, -5150,0))+FVector(0,0,Ride(AOdysseyNomad::StaticClass())), FRotator::ZeroRotator, P);
	P.Name = TEXT("ODYSSEY_Mantis_G1");
	W->SpawnActor<AOdysseyMantis>((bField ? Field+FVector(0,1600,0) : G+FVector(3000, -6650,0))+FVector(0,0,Ride(AOdysseyMantis::StaticClass())), FRotator::ZeroRotator, P);
	P.Name = TEXT("ODYSSEY_Spider_G1");
	W->SpawnActor<AOdysseySpider>((bField ? Field+FVector(2500,0,0) : G+FVector(4650, -3800,0))+FVector(0,0,Ride(AOdysseySpider::StaticClass())), FRotator::ZeroRotator, P);
	P.Name = TEXT("Rover_Pathfinder");
	Rover = W->SpawnActor<AOdysseyRover>(G + FVector(3000, -3500, Ride(AOdysseyRover::StaticClass())), FRotator(0, 0, 0), P);
	P.Name = TEXT("Aircraft_Skylark");
	Aircraft = W->SpawnActor<AOdysseyAircraft>(G + FVector(9000, 0, Ride(AOdysseyAircraft::StaticClass())), FRotator(0, 0, 0), P);
	P.Name = TEXT("Odyssey_Explorer");
	const FTransform ShipPose(FRotator(90.f,0.f,0.f),PadLocation+FVector(0,0,Ride(AOdysseyExplorer::StaticClass())));
	FActorSpawnParameters CrewShipParams=P;
	CrewShipParams.bDeferConstruction=true;
	if (AOdysseyExplorer* Ship=W->SpawnActor<AOdysseyExplorer>(AOdysseyExplorer::StaticClass(),ShipPose,CrewShipParams))
	{
		int32 Generation=UOdysseyGameplaySettings::Get()->ExplorerGeneration;
		if (const TCHAR* Option=W->URL.GetOption(TEXT("ExplorerGeneration="),nullptr))
			Generation=FCString::Atoi(Option);
		else
			FParse::Value(FCommandLine::Get(),TEXT("ExplorerGeneration="),Generation);
		Ship->Generation=FMath::Clamp(Generation,1,4);
		Ship->FinishSpawning(ShipPose);
		Ship->LandingTarget=PadLocation;
		Rocket=Ship;
	}
	P.Name = TEXT("Drone_AID03");
	Drone = W->SpawnActor<AOdysseyDrone>(G + FVector(2500, 3000, Ride(AOdysseyDrone::StaticClass())), FRotator::ZeroRotator, P);

	P.Name = TEXT("Console_DroneStation");
	DroneStation = W->SpawnActor<AOdysseyControlConsole>(G + FVector(1800, 3000, 60), FRotator::ZeroRotator, P);
	if (DroneStation)
	{
		DroneStation->Function = EOdysseyConsoleFunction::DroneStation;
		DroneStation->DisplayName = LOCTEXT("DroneStation", "drone control station");
		DroneStation->Target = Drone;
	}
	P.Name = TEXT("Console_LaunchControl");
	LaunchControl = W->SpawnActor<AOdysseyControlConsole>(PadLocation + FVector(-3200, 0, 60), FRotator::ZeroRotator, P);
	if (LaunchControl)
	{
		LaunchControl->Function = EOdysseyConsoleFunction::LaunchControl;
		LaunchControl->DisplayName = LOCTEXT("LaunchControl", "LAUNCH CONTROL");
		LaunchControl->Target = Rocket;
	}
	UE_LOG(LogOdysseyGameplay, Log, TEXT("surface complex built: gate %s, rover %s, aircraft %s, lander %s, drone %s, runway %.0f m"),
		*G.ToString(), *GetNameSafe(Rover), *GetNameSafe(Aircraft), *GetNameSafe(Rocket), *GetNameSafe(Drone), RunwayLen / 100.0);
}

#undef LOCTEXT_NAMESPACE
