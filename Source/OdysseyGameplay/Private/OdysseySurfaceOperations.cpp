#include "OdysseySurfaceOperations.h"
#include "OdysseyNomad.h"
#include "OdysseyExplorer.h"
#include "OdysseyInputRouter.h"
#include "OdysseyTouchControls.h"
#include "OdysseyMantis.h"
#include "OdysseySpider.h"
#include "OdysseySortieSubsystem.h"
#include "OdysseySaveSubsystem.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#endif
#include "OdysseyPossessionManager.h"
#include "OdysseyVehicleDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"

namespace FieldOps
{
struct FUnitSpec
{
    const TCHAR* Asset;
    const TCHAR* Name;
    FVector Half;
    int Cargo;
    float KW;
};
static const FUnitSpec Units[]={
    {TEXT("Habitat"),TEXT("Habitat"),{292,215,168},4,-6},
    {TEXT("Power"),TEXT("Power pack"),{133,156,110},1,25},
    {TEXT("Array"),TEXT("Solar array"),{136,315,84},3,11},
    {TEXT("Relay"),TEXT("Uplink"),{133,142,215},6,-3},
    {TEXT("Store"),TEXT("Supply rack"),{147,204,130},0,-1},
    {TEXT("Laboratory"),TEXT("Geology lab"),{292,215,168},2,-7},
    {TEXT("Garage"),TEXT("Service hangar"),{528,568,309},3,-12},
    {TEXT("Pad"),TEXT("Landing pad"),{523,523,4},3,-2}
};
static const TCHAR* Roles[]={TEXT("Pilot"),TEXT("Engineer"),TEXT("Scientist"),TEXT("Medic"),TEXT("Specialist")};
static const TCHAR* Tasks[]={TEXT("Stand by"),TEXT("Following"),TEXT("On station"),TEXT("Boarding"),TEXT("Seated"),TEXT("Leaving"),TEXT("Working"),TEXT("Recovery"),TEXT("Returning")};
static const TCHAR* Cargo[]={TEXT("Stores"),TEXT("Battery"),TEXT("Science"),TEXT("Structure"),TEXT("Habitat"),TEXT("Repair"),TEXT("Radio"),TEXT("Core")};
static const TCHAR* Damage[]={TEXT("Healthy"),TEXT("Degraded"),TEXT("Damaged"),TEXT("Failed")};
static const TCHAR* Parts[]={TEXT("Wheel"),TEXT("Strut"),TEXT("Sensor"),TEXT("Battery"),TEXT("Door"),TEXT("Lift pod"),TEXT("Joint"),TEXT("Latch")};
static const TCHAR* Incidents[]={TEXT("Clear"),TEXT("Sensor offline"),TEXT("Wheel fault"),TEXT("Grid loss"),TEXT("Loose load"),TEXT("Radio shadow"),TEXT("Road closed"),TEXT("Dust front")};
static const FVector Home(0,0,0);

static FVector Footprint(int K,float Yaw)
{
    FVector E=Units[K].Half;
    if(FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Yaw)))>.5) Swap(E.X,E.Y);
    return E;
}
static bool Close(FVector A,FVector B,double R){return FVector::DistSquared2D(A,B)<=R*R;}
template<class T> T* One(UWorld* W){for(TActorIterator<T> It(W);It;++It)return *It;return nullptr;}
}

AOdysseySurfaceOperations::AOdysseySurfaceOperations()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Expedition")));
}
bool AOdysseySurfaceOperations::Enabled(UWorld* W)
{
    return W && (Planet(W) || FParse::Param(FCommandLine::Get(),TEXT("SurfaceOps")) || W->URL.HasOption(TEXT("SurfaceOps")) ||
        FCString::Atoi(W->URL.GetOption(TEXT("SurfaceOps="),TEXT("0")))==1);
}
FVector AOdysseySurfaceOperations::Datum(){return {28100,-12000,30};}
AOdysseySurfaceOperations* AOdysseySurfaceOperations::Get(const UObject* C)
{
    UWorld* W=C?C->GetWorld():nullptr;
    auto* S=W?W->GetSubsystem<UOdysseySortieSubsystem>():nullptr;
    return S?S->Operations.Get():nullptr;
}
APlayerController* AOdysseySurfaceOperations::Controller() const{return GetWorld()->GetFirstPlayerController();}
AOdysseyMule* AOdysseySurfaceOperations::Carrier() const{return CastChecked<AOdysseyMule>(Fleet[1].Pawn);}
AOdysseySpider* AOdysseySurfaceOperations::Scout() const{return CastChecked<AOdysseySpider>(Fleet[2].Pawn);}
AOdysseyNomad* AOdysseySurfaceOperations::Lead() const{return CastChecked<AOdysseyNomad>(Fleet[0].Pawn);}
FFieldVehicle* AOdysseySurfaceOperations::Find(const AOdysseyVehicleBase* P)
{
    return Fleet.FindByPredicate([P](const FFieldVehicle& F){return F.Pawn==P;});
}
bool AOdysseySurfaceOperations::OnFoot() const{return Controller() && Cast<ACharacter>(Controller()->GetPawn());}
bool AOdysseySurfaceOperations::Nearby(FVector P,float R) const{return Controller() && FieldOps::Close(Local(Controller()->GetPawn()),P,R);}
void AOdysseySurfaceOperations::Notify(FString Message)
{
    Report=MoveTemp(Message);bDirty=true;
    FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::UI,.65f);
}
void AOdysseySurfaceOperations::BeginPlay()
{
    Super::BeginPlay();
    bQA=FParse::Param(FCommandLine::Get(),TEXT("OpsQA"));
    auto* W=GetWorld();
    if(Planet(W))InitializeRegion();
    auto* N=FieldOps::One<AOdysseyNomad>(W);
    auto* S=FieldOps::One<AOdysseySpider>(W);
    auto* M=FieldOps::One<AOdysseyMantis>(W);
    if(!N || !M || !S){SetActorTickEnabled(false);return;}
    auto* U=W->SpawnActor<AOdysseyMule>(WorldPoint({0,0,95}),FRotator::ZeroRotator);
    if(!U){SetActorTickEnabled(false);return;}
    auto Add=[this](AOdysseyRover* Pawn,FString Label)
    {
        auto& V=Fleet.AddDefaulted_GetRef();
        V.Pawn=Pawn;V.Label=Label;V.LastFix=Local(Pawn);
        V.Warning=Lamp(V.LastFix,{1,.13,.025},0,245);
        V.Warning->AttachToComponent(Pawn->GetRootComponent(),FAttachmentTransformRules::KeepRelativeTransform);
        V.Warning->SetRelativeLocation(Pawn->IsA<AOdysseySpider>()?FVector(-65,-271,135):FVector(54,-155,120));
    };
    Add(N,TEXT("NOMAD"));Add(U,TEXT("MULE"));Add(S,TEXT("SPIDER"));Add(M,TEXT("MANTIS"));
    W->GetSubsystem<UOdysseySortieSubsystem>()->Operations=this;
    BuildField();DefineJobs();
    if(Region.Active)SetupHorizon();
}
void AOdysseySurfaceOperations::EndPlay(const EEndPlayReason::Type Why)
{
    if(bStarted && Why!=EEndPlayReason::EndPlayInEditor && !bQA)Save();
    Super::EndPlay(Why);
}
void AOdysseySurfaceOperations::Tick(float Dt)
{
    Super::Tick(Dt);
    Clock+=Dt;
    if(!bStarted)
    {
        if(!Staff || !OnFoot() || Clock<.75)return;
        auto* PC=Controller();
        PC->SetControlRotation({-8,0,0});
        for(int I=0;I<6;++I)
        {
            auto& C=Team.AddDefaulted_GetRef();
            C.Body=Staff(I,WorldPoint({750.+(I%3)*265.,I<3?-710.:730.,103}));
            C.Role=EFieldRole(I%5);
        }
        bStarted=true;
        auto Apply=[this](const FOdysseySaveData& Data)
        {
            if(Data.CurrentMission==CheckpointName() && !Restore(Data.MissionStage))
                Notify(TEXT("Unreadable checkpoint   /   starting at approach"));
        };
        if(!bQA)
        {
            if(auto* SaveGame=UOdysseySaveSubsystem::Get(this))Apply(SaveGame->GetData());
        }
#if WITH_DEV_AUTOMATION_TESTS
        // World-travel automation reads only its own isolated fixture, never the player's slot.
        else if(Region.Active)
        {
            FGuid Guid;
            if(FGuid::ParseExact(GetWorld()->URL.GetOption(TEXT("OpsResume="),TEXT("")),EGuidFormats::Digits,Guid))
            {
                const FString Slot=TEXT("OdysseyHorizonTest_")+Guid.ToString();
                auto* Checkpoint=Cast<UOdysseyPlayerSave>(UGameplayStatics::LoadGameFromSlot(Slot,0));
                FOdysseySaveData Loaded;
                if(Checkpoint && FOdysseySaveData::FromJson(Checkpoint->PayloadJson,Loaded))Apply(Loaded);
            }
        }
#endif
        // Restore may move the ship from its approach hold to either landing ellipse.
        PC->GetPawn()->SetActorLocationAndRotation(Region.Active?Region.Ship->GetInteractionLocation():WorldPoint({-218,-1370,111}),FRotator::ZeroRotator);
        if(Region.Active)
        {
            FText Reason;
            auto* CrewControl=UOdysseyPossessionManager::FindFor(PC);
            if(CrewControl && !CrewControl->EnterVehicle(Region.Ship,Reason))
                UE_LOG(LogTemp,Warning,TEXT("HORIZON flight seat %s"),*Reason.ToString());
        }
        Toggle(true);
    }
    Input();CrewTick(Dt);ConvoyTick(Dt);
    Slow+=Dt;
    if(Slow<.1f)return;
    const float Period=Slow;Slow=0;
    if(!bCrewReady && Ready)
    {
        bCrewReady=Team.Num()==6;
        for(int I=0;I<Team.Num();++I)bCrewReady&=Ready(Team[I].Body,I);
    }
    if(Region.Active)PlanetTick(Period);
    Network(Period);ServiceTick(Period);MissionTick(Period);
    if(!bQA && Clock-LastSave>=8 && (bDirty || ActiveJob>=0))Save();
}
#include "SurfaceInfrastructure.inl"
#include "SurfaceFleet.inl"
#include "SurfaceTeam.inl"
#include "SurfaceJobs.inl"
#include "SurfaceRecords.inl"
#include "SurfaceCommand.inl"
#include "PlanetBake.inl"
#include "PlanetEnvironment.inl"
#include "PlanetExpedition.inl"
