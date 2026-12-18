#pragma once
#include "CoreMinimal.h"
#include "OdysseyMule.h"
#include "OdysseySurfaceOperations.generated.h"

class ACharacter;
class UPointLightComponent;
class AOdysseyExplorer;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UAudioComponent;
class UNiagaraComponent;
class UPCGComponent;
class UInstancedStaticMeshComponent;

enum class EHorizonWeather : uint8 { Clear, Drift, Storm, Static, Haze, Thermal };
struct FHorizonSurvey
{
    FString Name;
    FVector Location;
    float Range;
    bool Found=false;
};
struct FHorizonRegion
{
    bool Active=false,Flight=false,Landing=false,Recovered=false,Analyzed=false,Charged=false;
    bool ScoutSortie=false,ScoutHome=false,LowPower=false,HasOutpost=false,Sheltering=false;
    int Site=0,Forecast=0,Science=0,Grains=0,LayerMask=-1;
    float Hours=5.95f,Dust=0,Temperature=1,Solar=0,WeatherAge=0,RemoteKWh=10,Exposure=0;
    float Analysis=0,Update=0,FlightTime=0,PeakAGL=0,ChargeStart=0;
    float Links[4]={1,1,1,1};
    EHorizonWeather Weather=EHorizonWeather::Clear;
    TArray<FHorizonSurvey> Survey;
    TSet<FIntPoint> Known;
    TSet<FIntPoint> Scatter;
    AOdysseyExplorer* Ship=nullptr;
    UDirectionalLightComponent* Sun=nullptr;
    USkyLightComponent* Fill=nullptr;
    UExponentialHeightFogComponent* Fog=nullptr;
    UAudioComponent* Gusts=nullptr;
    UNiagaraComponent* GrainsFX=nullptr;
    UStaticMeshComponent* Stars=nullptr;
    UPCGComponent* Sampler=nullptr;
    TMap<FIntPoint,UInstancedStaticMeshComponent*> Stones;
};
class UBoxComponent;
class AOdysseyNomad;
class AOdysseySpider;
class AOdysseyMantis;
class UOdysseyPossessionManager;

enum class EFieldUnit : uint8 { Habitat,Power,Array,Relay,Storage,Lab,Garage,Pad };
enum class EFieldTask : uint8 { Hold,Follow,Station,Board,Riding,Exit,Work,Recover,Return };
enum class EFieldRole : uint8 { Pilot,Engineer,Scientist,Medic,Specialist };
enum class EFieldPart : uint8 { Wheels,Suspension,Sensors,Battery,Door,Pod,Actuator,Lock,Count };
enum class EFieldEvent : uint8 { None,Sensor,Wheel,Brownout,Lock,Radio,Route,Dust };
enum class EGridState : uint8 { Offline,Low,Online,Fault };
enum class EJobStatus : uint8 { Queued,Active,Failed,Complete };
enum class EFieldOrder : uint8 { Park,Route,Follow };

struct FFieldBuilding
{
    int Kind=0;
    FVector At=FVector::ZeroVector;
    float Yaw=0,Build=0;
    EGridState State=EGridState::Offline;
    bool Fault=false;
    UStaticMeshComponent* Body=nullptr;
    UStaticMeshComponent* Wings[2]={};
    UPointLightComponent* Light=nullptr;
    UBoxComponent* Collider=nullptr;
};
struct FFieldVehicle
{
    AOdysseyRover* Pawn=nullptr;
    FString Label;
    int Wear[8]={};
    EFieldOrder Order=EFieldOrder::Park;
    TWeakObjectPtr<AActor> Leader;
    TArray<FVector> Route;
    FVector Aim=FVector::ZeroVector;
    FVector LastFix=FVector::ZeroVector;
    float Cruise=0,Gap=1150,Side=0,Think=0,Speed=0,Steer=0;
    bool Reverse=false,Blocked=false,Hold=false,Alternate=false;
    UPointLightComponent* Warning=nullptr;
    int Damaged() const;
};
struct FFieldCrew
{
    ACharacter* Body=nullptr;
    EFieldRole Role=EFieldRole::Specialist;
    EFieldTask Task=EFieldTask::Hold;
    FVector Target=FVector::ZeroVector,Start=FVector::ZeroVector;
    int Job=-1,Leg=0;
    float Elapsed=0,Think=0;
    bool Seated=false;
};
struct FFieldMission
{
    FString Title,Objective,Required,Recommended,Environment,Success,Failure;
    FVector Site;
    int Crew=0,Cargo=-1,Reward=0;
    EJobStatus Status=EJobStatus::Queued;
};

// Lives alongside the existing Earth Command sortie. Coordinates are cm relative to dispatch.
UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseySurfaceOperations : public AActor
{
    GENERATED_BODY()
public:
    AOdysseySurfaceOperations();
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Odyssey|Region")
    static FString ConfigureRegion(UWorld* World);
#endif
    static bool Enabled(UWorld* World);
    static AOdysseySurfaceOperations* Get(const UObject* Context);
    static FVector Datum();
    static bool Planet(const UWorld* W);
    FHorizonRegion Region;
    double Traverse=0;
    FVector Camp{5800,0,0},Mouth{6850,0,0},Vein{9940,0,0};
    FVector Far(FVector Point) const {Point.X+=Traverse;return Point;}
    FString WeatherLabel() const;
    FString ThermalLabel() const;
    FString HorizonAction() const;
    void Forecast(EHorizonWeather State);
    float Coverage(FVector Where) const;
    bool HorizonOrder();
    bool SurveyVisible(int Id) const;
    void Daylight(float Dt);
    FVector LandingSite() const;
    FString CheckpointName() const;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float Dt) override;
    FVector WorldPoint(FVector P) const {return GetActorLocation()+P;}
    FVector Local(const AActor* Who) const {return Who?Who->GetActorLocation()-GetActorLocation():FVector::ZeroVector;}
    FFieldVehicle* Find(const AOdysseyVehicleBase* Pawn);
    AOdysseyMule* Carrier() const;
    AOdysseySpider* Scout() const;
    AOdysseyNomad* Lead() const;
    APlayerController* Controller() const;
    TFunction<ACharacter*(int,FVector)> Staff;
    TFunction<void(ACharacter*,FVector)> Reach;
    TFunction<bool(ACharacter*,int)> Ready;
    TArray<FFieldVehicle> Fleet;
    TArray<FFieldBuilding> Buildings;
    TArray<FFieldCrew> Team;
    TArray<FFieldMission> Jobs;
    TArray<FVector> Discoveries;
    TArray<FVector> Pins;
    TArray<FString> Diagnostics(int Index) const;
    TArray<FString> Menu() const;
    FString Objective() const;
    FString Report,Placement;
    bool Handle(EOdysseyControlAction Action);
    void Input();
    void Choose(int Row);
    void Toggle(bool bShow);
    void Click(float X,float Y);
    bool CaptureView=false,HideInstruments=false;
    FVector Eye=FVector::ZeroVector,Look=FVector::ZeroVector;
    float Lens=50;
    int LeaderIndex=0,Pattern=0,LoadType=1;
    bool bWatching=false;
    bool bPanel=false,bPreview=false,bValid=false,bSnap=true,bStarted=false,bQA=false,bDirty=false;
    int Tab=0,RowIndex=0,Selected=0,Member=0,Module=1,Step=0,XP=0,ActiveJob=-1,Role=1;
    float Signal=1,OutputKW=0,DemandKW=0,StoreKWh=0,Orientation=0;
    FVector Candidate=FVector::ZeroVector;
    bool Route(int Index,const FVector& Destination,float Speed);
    void Stop(int Index);
    void Formation(int LeadIndex,float Spacing,int Pattern);
    void Convoy(bool Halt,bool Regroup=false);
    bool Auto(const AOdysseyVehicleBase* Pawn,FOdysseyVehicleControls& Cmd) const;
    void Filter(AOdysseyVehicleBase* Pawn,FOdysseyVehicleControls& Cmd);
    void Impact(AOdysseyVehicleBase* Pawn,float Severity);
    bool Load(int Bay,int Kind);
    bool Preview(int Kind,FVector At,float Angle,bool Snap);
    bool Commit();
    void Cancel();
    void Assign(int Index,int Duty,EFieldTask Task,FVector Site,int Target=-1);
    bool Event(EFieldEvent Kind,int Index);
    bool StartJob(int Id);
    bool Repair(int Index,bool Garage);
    bool Service(int Index,int Action);
    bool InBay(int Index) const;
    bool Scan();
    bool DeployRepeater();
    bool Dispatch();
    bool BeginReturn();
    bool OnFoot() const;
    FString Snapshot() const;
    bool Restore(const FString& Record);
    void Save();
    bool Powered(int Kind) const;
    int InService=-1,FieldTarget=-1,Supply=4,Spare=8,Completed=0;
    float ServiceTime=0,FieldTime=0,EventTime=0;
    EFieldEvent Incident=EFieldEvent::None;
    bool bPaused=false,bRepeater=false,bSample=false,bReturning=false,bCrewReady=false;
    UStaticMeshComponent* NewPiece(FString Model,FVector At,FRotator Rot=FRotator::ZeroRotator,FVector Scale=FVector::OneVector);
private:
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Ghost;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> CoreBox;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pallets[2];
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Beacon;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Status;
    TArray<UStaticMeshComponent*> Guide;
    double Clock=0,LastSave=0,LastEvent=-100;
    float Slow=0,Charge=0,Work=0;
    int Waiting=-1,SourceBay=-1,PayloadType[2]={1,6},Worker=-1,Seat=-1,SiteJob=-1;
    FVector PickupPoint=FVector::ZeroVector;
    float Restock[2]={0,0};
    int Slot(int Kind) const;
    void PrepareCave();
    void UpdateWork(float Dt);
    bool bPointer=false;
    void BuildField();
    void CrewTick(float Dt);
    void ConvoyTick(float Dt);
    void MissionTick(float Dt);
    void Network(float Dt);
    void ServiceTick(float Dt);
    void StartDeploy(int Kind,FVector At,float Yaw,bool Instant=false);
    UBoxComponent* Solid(FVector At,FVector Full,float Yaw=0,float Pitch=0);
    UPointLightComponent* Lamp(FVector At,FLinearColor Tint,float Intensity,float Radius);
    void DefineJobs();
    bool Nearby(FVector Point,float Range) const;
    bool Access(int Index) const;
    void Notify(FString Message);
    void Advance(int Job);
    void UpdateSurvey();
    void InitializeRegion();
    void SetupHorizon();
    void PlanetTick(float Dt);
    void Regolith(FVector Focus);
    void SwitchLayers();
    void LavaTube();
    bool FlyAhead();
    void Prospect(FVector Here,float Radius);
    bool Chart(int Id);
    bool LaunchDescent();
    void RestoreShip();
};
