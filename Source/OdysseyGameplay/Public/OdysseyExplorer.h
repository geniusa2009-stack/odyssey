#pragma once

#include "OdysseyRocket.h"
#include "OdysseyExplorer.generated.h"

class UTextRenderComponent;
class UPointLightComponent;

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyExplorer : public AOdysseyRocket
{
    GENERATED_BODY()
public:
    AOdysseyExplorer();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Explorer", meta=(ClampMin="1", ClampMax="4", ExposeOnSpawn="true"))
    int32 Generation=1;
    FVector SocketWorld(FName Key) const;
    FVector PilotGripWorld(bool bRight) const;
    bool OperateAccess(FName Station, const AActor* User, FText& Reason);
    bool CanOperateAccess(FName Station, const AActor* User, FText& Reason) const;
    bool FindCabinExit(const APawn* Home, FTransform& Out) const;
    bool UseFlightControl(FName Control);
    float LiftPosition() const { return Lift; }
    float HatchPosition() const { return Hatch; }
    float InnerPosition() const { return Inner; }
    virtual bool HandleAction(EOdysseyControlAction Action) override;
    virtual bool CanPossess(const AController* By, FText& Reason) const override;
    virtual void OnPossessedByPlayer(AController* By) override;
    virtual bool Ignite(FText& Reason) override;
protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostInitializeComponents() override;
    virtual void BeginPlay() override;
    virtual void BuildPlaceholder() override {}
    virtual void UpdateVisuals(float DeltaSeconds) override;
    virtual void AddHUDLines(FOdysseyHUDData& Data) const override;
private:
    void ApplyGeneration();
    int32 LoadedGeneration=0;
    bool DoorwayOccupied(bool Outer) const;
    bool SelectControlFromView();
    void UpdateInstruments();
    UPROPERTY() TMap<FName,TObjectPtr<UStaticMeshComponent>> Modules;
    UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> Instruments;
    UPROPERTY() TObjectPtr<UPointLightComponent> CabinLight;
    UPROPERTY() TObjectPtr<UPointLightComponent> EngineLight;
    float Hatch=0, Inner=0, Lift=0, GearStow=0, InstrumentTimer=0;
    float EmergencyPress=0, CameraPress=0;
    bool bHatchOpen=false, bInnerOpen=false, bLiftUp=false, bCommunications=true;
};

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyExplorerStation : public AActor, public IOdysseyInteractable
{
    GENERATED_BODY()
public:
    AOdysseyExplorerStation();
    FName Station;
    virtual bool CanInteract(const AActor* User,FText& Reason) const override;
    virtual bool BeginInteract(AActor* User) override;
    virtual FText GetInteractionName() const override;
    virtual FText GetInteractionPrompt(const AActor* User) const override;
    virtual EOdysseyInteractionType GetInteractionType() const override { return EOdysseyInteractionType::Airlock; }
    virtual EOdysseyInteractionState GetInteractionState() const override { return EOdysseyInteractionState::Ready; }
    virtual float GetInteractionRange() const override { return 145.f; }
    virtual FVector GetInteractionLocation() const override { return GetActorLocation(); }
};
