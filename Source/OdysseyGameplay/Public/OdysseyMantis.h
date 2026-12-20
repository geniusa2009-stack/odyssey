#pragma once
#include "CoreMinimal.h"
#include "OdysseyRover.h"
#include "OdysseyExplorer.h"
#include "OdysseyMantis.generated.h"

class ULocalLightComponent;

// Follows the rover simulation until the four lift carriages have cleared the arches.
UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyMantis : public AOdysseyRover
{
    GENERATED_BODY()
public:
    enum class Phase : uint8 { Ground, Deploy, Hover, VTOL, Land, Retract };
    AOdysseyMantis();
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
    Phase GetPhase() const { return Mode; }
    float Extension() const { return Rail; }
    float FanPower() const { return Spool; }
    float WheelTravel(int I) const { return Travel[FMath::Clamp(I,0,3)]; }
    bool Supported() const {return Contacts==4;}
    double HeightAGL() const {return AltitudeAGLm;}
    float TouchdownSpeed() const {return SinkAtContact;}
    double FlightDistance() const {return FlightPath;}
    float SurveyRangeM() const {return SurveyRange;}
    int32 ModuleCount() const {return Parts.Num();}
    FTransform PartPose(FName Id) const;
protected:
    virtual void BuildPlaceholder() override {}
    virtual void ComputeForces(float,const FOdysseyVehicleControls&,FOdysseyVehicleForces&) override;
    virtual void PostIntegrate(float) override;
    virtual void OnTouchdown(float) override;
    virtual void UpdateVisuals(float) override;
    virtual void AddHUDLines(FOdysseyHUDData&) const override;
    virtual float FuelBurnPerSecond() const override;
private:
    UPROPERTY(Transient) TMap<FName,TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TArray<TObjectPtr<ULocalLightComponent>> Lamps;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> WheelsProxy;
    UPROPERTY(Transient) TObjectPtr<UBoxComponent> Leaf;
    UPROPERTY(Transient) TObjectPtr<UBoxComponent> Tread;
    UPROPERTY(Transient) TArray<TObjectPtr<class UTextRenderComponent>> Readouts;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> DisplayFaces;
    void BuildReadouts();
    void RefreshReadouts();
    Phase Mode=Phase::Ground;
    bool bDoor=false,bCrab=false,bCleared=false;
    float Door=0,Rail=0,Spool=0,PhaseTime=0,LiftTarget=0,ReserveTime=0;
    float NextSurvey=0,SurveyRange=-1,Grade=0;
    float Travel[4]={},Roll[4]={},Rotation=0,LandingStroke=0,SinkAtContact=0;
    int32 Contacts=0;
    double FlightPath=0;
    FVector Origin=FVector::ZeroVector;
    void ConfigureAccess();
    void ScanTerrain(float Dt);
    bool ClearToExtend() const;
    void MoveCarriages(float Dt);
    void MoveRunningGear(float Dt);
    void Select(Phase Next);
    bool Cycle();
    bool RequestLanding();
    bool CockpitKey();
    bool Flying() const;
};

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyMantisAccess : public AOdysseyExplorerStation
{
    GENERATED_BODY()
public:
    virtual bool CanInteract(const AActor*,FText&) const override;
    virtual bool BeginInteract(AActor*) override;
    virtual FText GetInteractionName() const override;
    virtual FText GetInteractionPrompt(const AActor*) const override {return GetInteractionName();}
    virtual float GetInteractionRange() const override {return 198.f;}
};
