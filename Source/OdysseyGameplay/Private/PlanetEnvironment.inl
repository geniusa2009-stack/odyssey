#include "OdysseyMotionAuthority.h"
#include "OdysseyShapeKit.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/WorldPartitionStreamingSourceComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Sound/SoundWave.h"
#include "WorldPartition/DataLayer/DataLayerManager.h"
#include "WorldPartition/DataLayer/DataLayerAsset.h"
#include "PCGComponent.h"
#include "Data/PCGWorldData.h"
#include "Data/PCGBasePointData.h"
#include "Elements/PCGSurfaceSampler.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace Horizon
{
struct FWeather
{
    const TCHAR* Label;
    float Dust,Attenuation,Dim,Delta;
};
// A cold, dry high plateau with a thin atmosphere. Radio loss includes triboelectric noise.
static constexpr FWeather States[]={
    {TEXT("Clear"),0,.0f,0,0},{TEXT("Drifting dust"),.34f,.19f,.27f,-3},
    {TEXT("Dust storm"),1,.46f,.86f,-11},{TEXT("Interference"),.16f,.65f,.14f,0},
    {TEXT("Low visibility"),.64f,.25f,.48f,-9},{TEXT("Thermal alert"),.13f,.1f,.06f,31}
};
static bool Mobile(){return PLATFORM_ANDROID || PLATFORM_IOS;}
static int Cell(double X){return FMath::FloorToInt(X/5000.);}
static FIntPoint Bin(FVector P){return {Cell(P.X),Cell(P.Y)};}
template<class T> T* Scene(AActor* Parent)
{
    T* Component=NewObject<T>(Parent);
    Component->SetupAttachment(Parent->GetRootComponent());
    Component->SetMobility(EComponentMobility::Movable);
    return Component;
}
}
bool AOdysseySurfaceOperations::Planet(const UWorld* W)
{
    return W && W->GetMapName().EndsWith(TEXT("L_Horizon"));
}
FString AOdysseySurfaceOperations::CheckpointName() const
{
    return Region.Active?TEXT("odyssey.region.01"):TEXT("odyssey.surface.01");
}
FString AOdysseySurfaceOperations::WeatherLabel() const{return Horizon::States[int(Region.Weather)].Label;}
FString AOdysseySurfaceOperations::ThermalLabel() const
{
    float T=Region.Temperature;
    return T>49 || T<-38?TEXT("Critical"):T>34?TEXT("Hot"):T<-13?TEXT("Cold"):TEXT("Normal");
}
void AOdysseySurfaceOperations::InitializeRegion()
{
    Region.Active=true;
    Traverse=32000;
    Camp=Far(Camp);Mouth=Far(Mouth);Vein=Far(Vein);
    auto* W=GetWorld();
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto Park=[&](UClass* Type,FVector Pos)
    {
        Pos.Z+=Type->GetDefaultObject<AOdysseyVehicleBase>()->Definition->RideHeightCm+5;
        W->SpawnActor<AOdysseyVehicleBase>(Type,WorldPoint(Pos),FRotator::ZeroRotator,P);
    };
    Park(AOdysseyNomad::StaticClass(),{1300,0,0});
    Park(AOdysseyMantis::StaticClass(),{350,3230,0});
    Park(AOdysseySpider::StaticClass(),{2500,0,0});
    // Descend on return-leg propellant. Leave altitude for the three-second
    // startup and throttle ramp before the rocket transitions to braking.
    const FVector Approach(-4150,0,48000);
    Region.Ship=W->SpawnActor<AOdysseyExplorer>(AOdysseyExplorer::StaticClass(),WorldPoint(Approach),FRotator(90,0,0),P);
    Region.Ship->PlaceInFlight(WorldPoint(Approach),FRotator(90,0,0),FVector::ZeroVector,.45f);
    // Freeze descent at the approach gate while the pilot chooses the target.
    Region.Ship->Authority->RequestCinematic(this);
}
void AOdysseySurfaceOperations::SetupHorizon()
{
    using namespace Horizon;
    FHorizonRegion& R=Region;
    for(auto& Vehicle:Fleet)
    {
        auto* Source=NewObject<UWorldPartitionStreamingSourceComponent>(Vehicle.Pawn);
        Source->RegisterComponent();
        Source->EnableStreamingSource();
    }
    R.Sun=Scene<UDirectionalLightComponent>(this);
    R.Sun->SetAtmosphereSunLight(true);
    R.Sun->SetDynamicShadowDistanceMovableLight(Mobile()?6500:24500);
    R.Sun->SetDynamicShadowCascades(Mobile()?2:3);
    R.Sun->RegisterComponent();
    auto* Air=Scene<USkyAtmosphereComponent>(this);
    // Coefficients are in inverse kilometres. The hue is normalized by Sky Atmosphere.
    Air->SetRayleighScatteringScale(.0192f);
    Air->SetRayleighExponentialDistribution(6.1f);
    Air->SetMieScatteringScale(.00448f);
    Air->SetMieExponentialDistribution(1.05f);
    Air->RegisterComponent();
    R.Fill=Scene<USkyLightComponent>(this);
    R.Fill->SetRelativeLocation({0,0,2500});
    R.Fill->SetRealTimeCaptureEnabled(!Mobile());
    R.Fill->SetCastShadows(false);
    R.Fill->RegisterComponent();
    if(!Mobile())
    {
        // Broad, cool return from the illuminated rift, with no second shadow pass.
        auto* Bounce=Scene<UDirectionalLightComponent>(this);
        Bounce->SetAtmosphereSunLight(false);
        Bounce->SetCastShadows(false);
        Bounce->SetWorldRotation(FRotator(-47,128,0));
        Bounce->SetLightColor(FLinearColor(.39,.62,1));
        Bounce->SetIntensity(.65f);
        Bounce->RegisterComponent();
    }
    R.Fog=Scene<UExponentialHeightFogComponent>(this);
    R.Fog->SetFogHeightFalloff(.42f);R.Fog->SetFogMaxOpacity(.965f);
    R.Fog->RegisterComponent();
    R.Stars=Scene<UStaticMeshComponent>(this);
    R.Stars->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    R.Stars->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Space/Materials/M_ODY_Starfield.M_ODY_Starfield")));
    R.Stars->SetRelativeScale3D(FVector(-8200));
    R.Stars->SetCastShadow(false);R.Stars->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    R.Stars->RegisterComponent();
    R.Gusts=Scene<UAudioComponent>(this);
    R.Gusts->SetAutoActivate(false);
    R.Gusts->SetSound(LoadObject<USoundWave>(nullptr,TEXT("/Game/Region01/Environment/SW_R01_Wind.SW_R01_Wind")));
    R.Gusts->RegisterComponent();R.Gusts->Play();
    if(!Mobile() && FApp::CanEverRender())
    {
        R.GrainsFX=Scene<UNiagaraComponent>(this);
        R.GrainsFX->SetAutoActivate(false);
        R.GrainsFX->SetAsset(LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/Region01/Environment/NS_Saltation.NS_Saltation")));
        R.GrainsFX->RegisterComponent();
    }
    R.Sampler=NewObject<UPCGComponent>(this);
    R.Sampler->RegisterComponent();
    R.Survey={
        {TEXT("Basin"),{0,0,0},2800,true},{TEXT("Impact ejecta"),{11700,3450,0},2950},
        {TEXT("Relay notch"),Camp,4800},{TEXT("Fissure"),Mouth,1610},
        {TEXT("Cold trap"),Vein,660},{TEXT("Twin spires"),{38900,-14840,0},6200},
        {TEXT("Ice scar"),{4500,49500,0},6700},{TEXT("Inversion"),{8400,23900,0},7100},
        {TEXT("Survey delta"),{17620,3720,0},1960},{TEXT("West rim"),{-43700,8100,0},7400}
    };
    Jobs[0].Title=TEXT("First Horizon");Jobs[0].Objective=TEXT("Return a cryogenic core");
    Jobs[0].Reward=950;Jobs[0].Site=LandingSite();
    Pins.Reset();
    Daylight(0);
    // A fault scarp and bifurcating rift keep the navigation corridor readable from the ground.
    for(int I=0;I<17;++I)
    {
        const double X=14900.+I*1810.,Y=-10900.+2300*FMath::Sin(I*.52);
        const double H=18.+21.*FMath::Abs(FMath::Cos(I*1.7));
        auto* Spire=NewPiece(TEXT("Escarpment"),{X,Y,-1230},FRotator(-3,I*33,4),{56,49,H});
        Spire->SetCullDistance(Mobile()?31500:78000);
    }
    NewPiece(TEXT("Console"),{11860,4110,0},FRotator(0,140,0));
    NewPiece(TEXT("Crate"),{12070,4170,0},FRotator(0,8,0),FVector(.58));
    // Luminous edge insets leave the freight road and the landing ellipses clear.
    int Index=0;
    auto Inset=[&](FVector At,FVector Size,FLinearColor Colour,float Intensity)
    {
        auto* Edge=OdysseyShapeKit::Add(this,RootComponent,*FString::Printf(TEXT("ApronInset%02d"),Index++),
            0,At,FRotator::ZeroRotator,Size,Colour,false,Intensity);
        Edge->SetCastShadow(false);Edge->SetCullDistance(14300);
    };
    for(double Side:{-1.,1.})
    {
        for(double Y:{-1.,1.})for(double X:{-1.,1.})
        {
            const FVector Corner(-4150+X*613,825*Side+Y*613,1.5);
            Inset(Corner-FVector(0,Y*65,0),{.093,1.4,.025},{1,.47,.09},1.7f);
            Inset(Corner-FVector(X*65,0,0),{1.4,.093,.025},{1,.47,.09},1.7f);
        }
        for(int I=0;I<9;++I)
            Inset({-405.+455*I,Side*481,1.7},{1.95,.068,.024},{.56,.83,1},.85f);
        Lamp({0,Side*994,384},{.61,.82,1},32800,1150);
        Lamp({-1100,Side*304,425},{1,.63,.36},18200,804);
        Lamp({443,Side*1072,320},{1,.72,.44},15600,933);
    }
    LavaTube();
}
void AOdysseySurfaceOperations::Forecast(EHorizonWeather State)
{
    if(Region.Weather==State)return;
    Region.Weather=State;Region.WeatherAge=0;
    if(State==EHorizonWeather::Storm || State==EHorizonWeather::Drift)Event(EFieldEvent::Dust,0);
    Notify(WeatherLabel()+TEXT("   /   local forecast"));
}
void AOdysseySurfaceOperations::Daylight(float Dt)
{
    auto& R=Region;
    R.Hours=FMath::Fmod(R.Hours+Dt/66.f,24.f);
    R.WeatherAge+=Dt;
    const auto& Front=Horizon::States[int(R.Weather)];
    R.Dust=FMath::FInterpConstantTo(R.Dust,Front.Dust,Dt,.095f);
    const float Angle=(R.Hours-6)*UE_PI/12.f;
    const float Altitude=FMath::Sin(Angle)*56;
    const float Day=FMath::SmoothStep(-6.f,12.f,Altitude);
    R.Solar=FMath::Max(0.f,FMath::Sin(Angle))*(1-Front.Dim);
    R.Temperature=FMath::Sin(Angle-.48f)*28-1+Front.Delta;
    const float K=FMath::SmoothStep(0.f,32.f,Altitude);
    R.Sun->SetWorldRotation(FRotator(-Altitude,149+R.Hours*8,0));
    R.Sun->SetLightColor(FMath::Lerp(FLinearColor(1,.65,.36),FLinearColor(1,.91,.78),K));
    R.Sun->SetIntensity(FMath::Max(.025f,Day*(5.3f+6*K)*(1-.79f*R.Dust)));
    R.Fill->SetIntensity((.9f+.46f*Day)*(1-.4f*R.Dust));
    R.Stars->SetVisibility(Altitude<-4);
    R.Fog->SetStartDistance(1140-820*R.Dust);
    R.Fog->SetFogDensity(.016f+.225f*R.Dust*R.Dust);
    R.Fog->SetFogInscatteringColor(FMath::Lerp(FLinearColor(.053,.073,.132),FMath::Lerp(FLinearColor(.38,.49,.61),FLinearColor(.65,.39,.21),R.Dust),Day));
    const bool Underground=(bWatching && Selected==2 && Local(Scout()).X>Mouth.X+385);
    R.Gusts->SetVolumeMultiplier((.025f+.43f*R.Dust)*(Underground?.17f:1.f));
    if(R.GrainsFX)
    {
        const bool Active=R.Dust>.26f && !Underground;
        if(Active!=R.GrainsFX->IsActive())R.GrainsFX->SetActive(Active);
        if(Active && Controller() && Controller()->PlayerCameraManager)
        {
            auto* Cam=Controller()->PlayerCameraManager.Get();
            R.GrainsFX->SetWorldLocation(Cam->GetCameraLocation()+Cam->GetCameraRotation().Vector()*625);
        }
    }
}
void AOdysseySurfaceOperations::SwitchLayers()
{
    const int Desired=(Region.HasOutpost?1:0)|(Region.Dust>.63f?2:0)|(Region.Analyzed?4:0);
    if(Desired==Region.LayerMask)return;
    auto* Manager=UDataLayerManager::GetDataLayerManager(GetWorld());
    if(!Manager)return;
    static const TCHAR* Keys[]={TEXT("Forward"),TEXT("Storm"),TEXT("Research")};
    int Effective=0;
    for(int I=0;I<3;++I)
    {
        FString Path=FString::Printf(TEXT("/Game/Region01/Layers/DL_%s.DL_%s"),Keys[I],Keys[I]);
        auto* Asset=LoadObject<UDataLayerAsset>(nullptr,*Path);
        if(!Asset)continue;
        const auto* Instance=Manager->GetDataLayerInstanceFromAsset(Asset);
        if(!Instance)continue;
        Manager->SetDataLayerRuntimeState(Asset,(Desired&(1<<I))?EDataLayerRuntimeState::Activated:EDataLayerRuntimeState::Unloaded);
        if(Manager->GetDataLayerInstanceEffectiveRuntimeState(Instance)==EDataLayerRuntimeState::Activated)
            Effective|=1<<I;
    }
    Region.LayerMask=Effective;
}
void AOdysseySurfaceOperations::Regolith(FVector Focus)
{
    // Sample the currently streamed collision surface with the engine PCG sampler. One patch per update.
    auto& R=Region;
    const FIntPoint Center=Horizon::Bin(Focus);
    const int Radius=Horizon::Mobile()?1:2;
    for(auto It=R.Stones.CreateIterator();It;++It)
    {
        const auto D=It.Key()-Center;
        if(FMath::Max(FMath::Abs(D.X),FMath::Abs(D.Y))>Radius+1)
        {
            R.Grains-=It.Value()->GetInstanceCount();
            It.Value()->DestroyComponent();It.RemoveCurrent();
        }
    }
    for(int Ring=0;Ring<=Radius;++Ring)for(int I=-Ring;I<=Ring;++I)for(int J=-Ring;J<=Ring;++J)
    {
        FIntPoint Key=Center+FIntPoint(I,J);
        if(R.Stones.Contains(Key))continue;
        const FVector Base(Key.X*5000.,Key.Y*5000.,0);
        const FBox Bounds(Base-FVector(0,0,18000),Base+FVector(5000,5000,19000));
        auto* Ground=NewObject<UPCGWorldRayHitData>();
        Ground->Initialize(R.Sampler,FTransform::Identity,Bounds,Bounds);
        Ground->QueryParams.bOverrideDefaultParams=true;
        Ground->QueryParams.RayOrigin=FVector(0,0,20000);
        Ground->QueryParams.RayLength=42000;
        Ground->QueryParams.bTraceComplex=true;
        PCGSurfaceSampler::FSurfaceSamplerParams Params;
        Params.PointExtents=FVector(63);Params.Looseness=.6f;
        Params.PointsPerSquaredMeter=Horizon::Mobile()?.027f:.109f;
        auto* Cloud=PCGSurfaceSampler::SampleSurface(nullptr,Params,Ground,nullptr,Bounds);
        if(!Cloud || Cloud->GetNumPoints()==0)continue;
        auto* Cluster=Horizon::Scene<UInstancedStaticMeshComponent>(this);
        Cluster->SetStaticMesh(AOdysseyMule::Asset(TEXT("LavaFlow")));
        Cluster->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Region01/Environment/MI_R01_Flow.MI_R01_Flow")));
        Cluster->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Cluster->SetCullDistances(4200,Horizon::Mobile()?6400:11700);
        Cluster->SetCastShadow(!Horizon::Mobile());
        Cluster->RegisterComponent();
        TArray<FTransform> Batch;
        FRandomStream Random(GetTypeHash(Key));
        for(int N=0;N<Cloud->GetNumPoints();++N)
        {
            auto P=Cloud->GetTransform(N).GetLocation();
            if((P.X>-6200 && P.X<3300 && FMath::Abs(P.Y)<3800) ||
                (P.X>0 && P.X<47300 && FMath::Abs(P.Y)<(P.X<34400?710:2240)))continue;
            double S=.06+.92*FMath::Pow(Random.FRand(),5.f);
            if(FMath::Abs(P.Y)>3500)S*=2.1;
            P.Z-=10*S;
            Batch.Emplace(FRotator(Random.FRandRange(-21,21),Random.FRandRange(0,360),Random.FRandRange(-18,18)),P,FVector(S,S*.72,S*.65));
        }
        Cluster->AddInstances(Batch,false,true,false);
        R.Stones.Add(Key,Cluster);R.Grains+=Batch.Num();
        return;
    }
}
