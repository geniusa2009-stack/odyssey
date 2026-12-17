#pragma once
#include "CoreMinimal.h"
#include "OdysseyRover.h"
#include "OdysseyMule.generated.h"

enum class ESurfaceCargo : uint8 { Container,Battery,Science,Structure,Habitat,Repair,Relay,Core };
struct FSurfaceLoad
{
    FName Id;
    ESurfaceCargo Type=ESurfaceCargo::Container;
    float Mass=0;
    bool Locked=false;
    FVector Mount=FVector::ZeroVector;
    UStaticMeshComponent* Mesh=nullptr;
};
UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyMule : public AOdysseyRover
{
    GENERATED_BODY()
public:
    AOdysseyMule();
    virtual void BeginPlay() override;
    virtual bool CanInteract(const AActor*,FText&) const override {return false;}
    virtual bool BeginInteract(AActor*) override {return false;}
    virtual bool CanRelease(FText&) const override;
    bool HandleLoad(int Bay,bool Pickup,FVector WorldPoint,ESurfaceCargo Type,FName Id);
    void RestoreLoad(int Bay,ESurfaceCargo Type,FName Id);
    bool Busy() const {return Working>=0;}
    float Progress() const {return Clock;}
    float FreightKg() const;
    const FSurfaceLoad& Load(int I) const {return Loads[I];}
    static UStaticMesh* Asset(const FString& Name);
    FVector GroundTarget(int Bay) const;
    void ClearDelivery(int Bay);
    bool bLockFault=false;
    UStaticMeshComponent* Hardware(const FString& Key) const;
protected:
    virtual void BuildPlaceholder() override {}
    virtual void UpdateVisuals(float Dt) override;
    virtual void ComputeForces(float H,const FOdysseyVehicleControls& Input,FOdysseyVehicleForces& Out) override;
    virtual void AddHUDLines(FOdysseyHUDData& Out) const override;
    virtual float TotalMassKg() const override;
private:
    UPROPERTY(Transient) TMap<FName,TObjectPtr<UStaticMeshComponent>> Gear;
    FSurfaceLoad Loads[2];
    int Working=-1;
    bool bCollect=false;
    float Clock=0,Spin=0;
    FVector EndSite=FVector::ZeroVector;
    void Rig(const FVector& Tip);
    void Prepare(int Bay,ESurfaceCargo Type,FName Id);
};
