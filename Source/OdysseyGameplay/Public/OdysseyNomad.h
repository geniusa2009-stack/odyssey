#pragma once
#include "CoreMinimal.h"
#include "OdysseyRover.h"
#include "OdysseyExplorer.h"
#include "OdysseyNomad.generated.h"

class ULocalLightComponent;
class AOdysseyDrone;

// The expedition variant retains the shared bicycle model, control authority and battery.
UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyNomad : public AOdysseyRover
{
    GENERATED_BODY()
public:
    AOdysseyNomad();
    virtual void BeginPlay() override;
    static int32 GenerationFor(const UWorld* World);
    bool IsSecondGeneration() const { return bSecond && !bAdvanced; }
    bool HasMissionStation() const { return bSecond; }
    bool IsThirdGeneration() const { return bAdvanced && !bFlagship; }
    bool IsFlagship() const { return bFlagship; }
    bool HasExpeditionAssist() const { return bExpedition; }
    float ExpeditionLimitMs() const { return SpeedLimitMs; }
    float LevelTrimDeg() const { return LevelTrim; }
    bool IsCrabbing() const {return bCrab;}
    bool HasFourWheelSteering() const {return !bFrontOnly && !bCrab;}
    bool IsCrawling() const {return bCrawl;}
    float ActiveRideHeight() const;
    bool HasLatchedPayload() const;
    bool InMissionSeat() const { return bPassenger; }
    void ResetStation();
    bool WheelsSupported() const;
    virtual void HandleControlFrame(const FOdysseyControlFrame& Frame,float DeltaSeconds) override;
    virtual bool CanPossess(const AController* By, FText& Out) const override;
    virtual void OnPossessedByPlayer(AController* By) override;
    virtual bool HandleAction(EOdysseyControlAction Action) override;
    virtual bool CanRelease(FText& Out) const override;
    bool FindCabinExit(const APawn* Home, FTransform& Out) const;
    bool AccessAllowed(FName Station, const AActor* User, FText& Reason) const;
    bool UsePanel(FName Station,AActor* User);
    FText PanelLabel(FName Station) const;
    FVector PilotGripWorld(bool bRight) const;
    float HatchFraction() const { return Hatch; }
    float BayFraction() const { return Bay; }
    float WheelOffset(int32 I) const { return Stroke[FMath::Clamp(I,0,3)]; }
    FTransform GetPiecePose(FName Key) const;
    int32 PieceCount() const {return Parts.Num();}
    UFUNCTION(BlueprintCallable,Category="Nomad") void CabinLights(bool bEnabled) { bCabin=bEnabled; }
    UFUNCTION(BlueprintCallable,Category="Nomad") void HazardLights(bool bEnabled) { bHazards=bEnabled; }
    UFUNCTION(BlueprintCallable,Category="Nomad") bool SetCrab(bool bEnabled);
    UFUNCTION(BlueprintCallable,Category="Nomad") bool NavigateTo(FVector Destination);
    UFUNCTION(BlueprintCallable,Category="Nomad") bool ReturnToBase();
    UFUNCTION(BlueprintCallable,Category="Nomad") bool SetMissionPayload(UStaticMesh* Cargo);
    UFUNCTION(BlueprintCallable,Category="Nomad") void SetWheelFault(int32 Index);
    UPROPERTY(BlueprintReadOnly,Category="Nomad") TObjectPtr<USceneComponent> PayloadInterface;
protected:
    virtual void BuildPlaceholder() override {}
    virtual void ComputeForces(float H,const FOdysseyVehicleControls& C,FOdysseyVehicleForces& Out) override;
    virtual void PostIntegrate(float H) override;
    virtual void UpdateVisuals(float Dt) override;
    virtual void AddHUDLines(FOdysseyHUDData& Out) const override;
private:
    void MakeCabin();
    void UpdateSuspension(float Dt);
    void UpdateAccess(float Dt);
    void UpdateLights();
    bool InSweep(const AActor* User) const;
    UPROPERTY(Transient) TMap<FName,TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TArray<TObjectPtr<ULocalLightComponent>> Lamps;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> Steps;
    UPROPERTY(Transient) TObjectPtr<UBoxComponent> Leaf;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> ScienceModule;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> TyreContact;
    TWeakObjectPtr<AOdysseyDrone> SurveyDrone;
    float Stroke[4]={},Travel[4]={},SpinRad[4]={};
    float Hatch=0, Bay=0, RollLoad=0, SampleTimer=0;
    bool bHatch=false,bBay=false,bCabin=true,bHazards=false,bCrab=false,bCrawl=false;
    int32 Fault=INDEX_NONE;
    bool bSecond=false,bPassenger=false;
    bool bFlagship=false,bExpedition=false,bAutoLift=false;
    bool bHasSurveyPoint=false,bHomeRoute=false;
    FVector SurveyPoint=FVector::ZeroVector;
    float SpeedLimitMs=0,LevelTrim=0;
    bool bAdvanced=false,bFrontOnly=false,bServiceStop=false;
    bool bMonitorLink=false,bInspectPayload=false;
    bool UseAdvancedKey(const FVector& Hit);
    bool Supported[4]={};
    int32 ExpectedModules() const;
    void SelectStation(bool bMission);
};

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyNomadPanel : public AOdysseyExplorerStation
{
    GENERATED_BODY()
public:
    virtual bool CanInteract(const AActor* User,FText& Reason) const override;
    virtual bool BeginInteract(AActor* User) override;
    virtual FText GetInteractionName() const override;
    virtual FText GetInteractionPrompt(const AActor* User) const override;
    virtual float GetInteractionRange() const override {return 193.f;}
};
