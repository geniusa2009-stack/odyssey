#pragma once
#include "CoreMinimal.h"
#include "OdysseyRover.h"
#include "OdysseyExplorer.h"
#include "OdysseySpider.generated.h"

class ULocalLightComponent;

// Wheel targets and bearings stay in the same rigid chassis frame as the two seats.
UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseySpider : public AOdysseyRover
{
    GENERATED_BODY()
public:
    enum class Terrain : uint8 { Drive, Active, Crawl, Step, Bridge };
    enum class Steering : uint8 { Normal, Four, Crab };
    struct FLimb
    {
        FVector Hub=FVector::ZeroVector, Knee=FVector::ZeroVector;
        float Extension=0, Bend=0, Sweep=0, Stroke=0, Load=.25f, Spin=0, Yaw=0;
        double Ground=0, Offset=0, Radius=77;
        bool bContact=false,bLimited=false;
    };
    const FLimb& Limb(int I) const {return Legs[FMath::Clamp(I,0,3)];}
    UFUNCTION(BlueprintCallable,Category="Spider") bool SetMissionPayload(UStaticMesh* Cargo);
    UPROPERTY(BlueprintReadOnly,Category="Spider") TObjectPtr<USceneComponent> PayloadInterface;
    AOdysseySpider();
    virtual void BeginPlay() override;
    virtual bool CanPossess(const AController*, FText&) const override;
    virtual void OnPossessedByPlayer(AController*) override;
    virtual bool CanRelease(FText&) const override;
    virtual bool HandleAction(EOdysseyControlAction) override;
    virtual FOdysseyControlCapabilities GetControlCapabilities() const override;
    bool FindCabinExit(const APawn*,FTransform&) const;
    FVector PilotGripWorld(bool bRight) const;
    bool ToggleDoor();
    bool CanUseDoor() const;
    bool DoorOpening() const { return bDoor; }
    float DoorFraction() const { return Door; }
    Terrain Mode() const{return Profile;}
    Steering SteerMode() const{return SteeringMode;}
    float RideCm() const{return Ride;}
    bool IsLeveling() const{return bLevel;}
    int32 SupportCount() const{return Contacts;}
    bool Supported() const{return Contacts==4;}
    int32 FootInMotion() const{return Moving;}
    int32 Planted() const{return StepCount;}
    float GradeDeg() const{return RollSlope;}
    float LongSlopeDeg() const{return PitchSlope;}
    float Swing() const{return Progress;}
    bool RailLocked() const{return bBlocked;}
    bool Overturned() const{return bTipped;}
    float Clearance() const{return ClearanceCm;}
    float Sounding(int Range,int TrackIndex) const {return Elevations[FMath::Clamp(Range,0,5)][FMath::Clamp(TrackIndex,0,4)];}
    int32 ModuleCount() const {return Parts.Num();}
    FTransform PartPose(FName Id) const;
protected:
    virtual void BuildPlaceholder() override {}
    virtual void ComputeForces(float,const FOdysseyVehicleControls&,FOdysseyVehicleForces&) override;
    virtual bool SampleGround(FHitResult&,double&) const override;
    virtual void PostIntegrate(float) override;
    virtual void UpdateVisuals(float) override;
    virtual void AddHUDLines(FOdysseyHUDData&) const override;
    virtual float FuelBurnPerSecond() const override;
private:
    UPROPERTY(Transient) TMap<FName,TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TArray<TObjectPtr<ULocalLightComponent>> Lamps;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> WheelsProxy;
    UPROPERTY(Transient) TObjectPtr<UBoxComponent> Leaf;
    UPROPERTY(Transient) TObjectPtr<UBoxComponent> Tread;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> LinkBoxes;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> Cassette;
    FLimb Legs[4];
    Terrain Profile=Terrain::Drive;
    Steering SteeringMode=Steering::Normal;
    bool bDoor=false,bLevel=false,bBlocked=false,bTipped=false,bPrimed=false;
    int32 Moving=-1,Steps[4]={},Contacts=0,StepCount=0,Height=1;
    float Door=0,Progress=0,Ride=114,ClearanceCm=65,Track=303,Axle=237,NextProbe=0;
    float RollSlope=0,PitchSlope=0,AttitudePitch=0,AttitudeRoll=0,TimeAtLimit=0;
    float Elevations[6][5]={};
    double NextSurvey=0;
    double SupportZ=0,VerticalRate=0,FromZ=0,ToZ=0,Stride=0,BodyFloor=0;
    void ConfigureAccess();
    void Scan(float Demand);
    void Reposition(float H);
    void Support(float H);
    void Pose(int I,float Dt);
    void SelectTerrain();
    bool CockpitKey();
    FVector AtWheel(int I,double Forward=0) const;
    bool TraceAt(const FVector& P,double& Surface,FVector* Normal=nullptr) const;
};

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseySpiderAccess : public AOdysseyExplorerStation
{
    GENERATED_BODY()
public:
    virtual bool CanInteract(const AActor*,FText&) const override;
    virtual bool BeginInteract(AActor*) override;
    virtual FText GetInteractionName() const override;
    virtual FText GetInteractionPrompt(const AActor*) const override {return GetInteractionName();}
    virtual float GetInteractionRange() const override {return 198.f;}
};
