#include "OdysseyMule.h"
#include "OdysseyVehicleDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

AOdysseyMule::AOdysseyMule()
{
    Definition->DisplayName=FText::FromString(TEXT("ODYSSEY   /   MULE 01"));
    Definition->MassKg=3200; Definition->MaxSpeedMs=9; Definition->MaxThrustN=21900;
    Definition->WheelBaseM=5.02; Definition->BrakeDecelMs2=5.5;
    Definition->MaxSteerDeg=32; Definition->RideHeightCm=90;
    Hull->SetBoxExtent({350,219,44});
    auto& Profiles=Definition->CameraProfiles;
    Profiles=UOdysseyVehicleDefinition::DefaultCameraProfiles(EOdysseyControlContext::Rover);
    for(auto& Cam:Profiles)
    {
        if(Cam.Id==TEXT("cockpit")){Cam.PivotOffset={323,0,155}; Cam.DisplayName=FText::FromString(TEXT("STEREO"));}
        else {Cam.ArmLength=1190;Cam.PivotOffset={0,0,145};}
    }
    Loads[0].Mount={-72,-82.4,69.3}; Loads[1].Mount={-72,82.4,69.3};
}
UStaticMesh* AOdysseyMule::Asset(const FString& Name)
{
    return LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/Vehicles/Mule/G1/Modules/SM_MU1_")+Name));
}
UStaticMeshComponent* AOdysseyMule::Hardware(const FString& Key) const
{
    return Gear.FindRef(FName(*Key)).Get();
}
void AOdysseyMule::BeginPlay()
{
    Super::BeginPlay();
    auto Add=[&](FString Name,FString Model,FVector At)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(this,FName(*Name));
        Piece->SetupAttachment(Visual);Piece->SetRelativeLocation(At);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetCanEverAffectNavigation(false);Piece->SetStaticMesh(Asset(Model));
        ensure(Piece->GetStaticMesh());Piece->RegisterComponent();Gear.Add(FName(*Name),Piece);
        return Piece;
    };
    Add(TEXT("Keel"),TEXT("Keel"),{0,0,0});
    for(const TCHAR* Key:{TEXT("Turntable"),TEXT("Boom"),TEXT("Reach"),TEXT("Grapple")})Add(Key,Key,{183.5,0,63.6});
    // Sliding inner beam stays captive in the elbow section throughout deployment.
    Add(TEXT("Slide"),TEXT("Reach"),{183.5,0,63.6})->SetRelativeScale3D({1,.52,.54});
    for(int I=0;I<6;++I)
    {
        const FString S=FString::FromInt(I);
        for(const TCHAR* Key:{TEXT("Bogie"),TEXT("Drive")})Add(FString(Key)+S,Key,{(1-I/2)*251.,I%2?196.8:-196.8,-13.});
    }
    for(int I=0;I<2;++I)
    {
        Loads[I].Mesh=Add(TEXT("Freight")+FString::FromInt(I),TEXT("Crate"),Loads[I].Mount);
        Loads[I].Mesh->SetVisibility(false);
        Add(TEXT("Lock")+FString::FromInt(I),TEXT("Lock"),{-72,I?164.2:-164.2,76.});
    }
    UpdateVisuals(0);
}
float AOdysseyMule::FreightKg() const
{
    float Kg=0;
    for(const auto& Bay:Loads)if(Bay.Locked)Kg+=Bay.Mass;
    return Kg;
}
float AOdysseyMule::TotalMassKg() const {return Super::TotalMassKg()+FreightKg();}
FVector AOdysseyMule::GroundTarget(int Bay) const
{
    return GetActorTransform().TransformPosition({88.,Bay?414.:-414.,-90.});
}
void AOdysseyMule::Prepare(int I,ESurfaceCargo Type,FName Id)
{
    static const float Masses[]={340,1100,325,1030,1200,295,590,230};
    auto& L=Loads[I]; L.Type=Type; L.Id=Id;L.Mass=Masses[int(Type)];
    L.Mesh->AttachToComponent(Visual,FAttachmentTransformRules::KeepWorldTransform);L.Mesh->SetVisibility(true);
}
void AOdysseyMule::RestoreLoad(int I,ESurfaceCargo Type,FName Id)
{
    Prepare(I,Type,Id);Loads[I].Locked=true;Loads[I].Mesh->SetRelativeLocation(Loads[I].Mount);
}
bool AOdysseyMule::HandleLoad(int I,bool Pickup,FVector WorldPoint,ESurfaceCargo Type,FName Id)
{
    if(I<0 || I>1 || Busy() || bLockFault || !bParkingBrake || GetSpeedMs()>.07 || Pickup==Loads[I].Locked || Id.IsNone())return false;
    const FVector Goal=GetActorTransform().InverseTransformPosition(WorldPoint);
    if((Goal-FVector(183.5,0,134.5)).Size2D()>723 || Goal.Z<-120 || Goal.Z>20 || FMath::Abs(Goal.Y)<260)return false;
    EndSite=Goal; Working=I;Clock=0;bCollect=Pickup;
    if(Pickup)Prepare(I,Type,Id);
    else Loads[I].Locked=false;
    Loads[I].Mesh->SetRelativeLocation(Pickup?EndSite:Loads[I].Mount);
    FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Door,1);
    return true;
}
void AOdysseyMule::ClearDelivery(int I)
{
    if(I>=0 && I<2 && !Loads[I].Locked)Loads[I].Mesh->SetVisibility(false);
}
void AOdysseyMule::Rig(const FVector& Tip)
{
    const FVector Root(183.5,0,134.5),Delta=Tip-Root,Across=Delta.GetSafeNormal2D();
    const double R=FMath::Clamp(Delta.Size(),16.,792.);
    const double Slide=FMath::Clamp(R-536.,0.,243.);
    const double ReachLength=270.+Slide;
    const double Beta=FMath::Atan2(Delta.Z,Delta.Size2D())+FMath::Acos((R*R+285.*285-ReachLength*ReachLength)/(570.*R));
    const FVector Elbow=Root+285.*(Across*FMath::Cos(Beta)+FVector::UpVector*FMath::Sin(Beta));
    auto Q=[&](FVector Vector){return FRotationMatrix::MakeFromXY(Vector,FVector::CrossProduct(FVector::UpVector,Across)).ToQuat();};
    Hardware(TEXT("Turntable"))->SetRelativeRotation(Across.Rotation());
    Hardware(TEXT("Boom"))->SetRelativeLocationAndRotation(Root,Q(Elbow-Root));
    Hardware(TEXT("Reach"))->SetRelativeLocationAndRotation(Elbow,Q(Tip-Elbow));
    auto* Extension=Hardware(TEXT("Slide"));
    Extension->SetVisibility(Slide>1.);
    Extension->SetRelativeLocationAndRotation(Elbow+(Tip-Elbow).GetSafeNormal()*Slide,Q(Tip-Elbow));
    Hardware(TEXT("Grapple"))->SetRelativeLocation(Tip-FVector(0,0,29.6));
}
void AOdysseyMule::UpdateVisuals(float Dt)
{
    if(Gear.Num()!=22)return;
    Spin=FMath::Fmod(Spin+Dt*float(FVector::DotProduct(Velocity,GetActorForwardVector())*.01)/.77f,2*UE_PI);
    for(int I=0;I<6;++I)
    {
        const FString S=FString::FromInt(I);
        const auto Mirror=FRotator(0,I%2?0:180,0).Quaternion();
        auto* Tire=Hardware(TEXT("Drive")+S);
        auto* Knuckle=Hardware(TEXT("Bogie")+S);
        Knuckle->SetRelativeRotation(Mirror);
        Tire->SetRelativeRotation(FRotator(0,SteeringAngleDeg()*(I<2?1:I>=4?-.36:0),0).Quaternion()*FQuat(FVector::RightVector,Spin)*Mirror);
    }
    for(int I=0;I<2;++I)
        Hardware(TEXT("Lock")+FString::FromInt(I))->SetRelativeLocation({-72.,(I?1.:-1.)*(Loads[I].Locked && !bLockFault?154.:173.),76.});
    const FVector Home(-201.87,0,300.87);
    if(!Busy()){Rig(Home);return;}
    Clock=FMath::Min(1.f,Clock+Dt/5.3f);
    auto& LoadRef=Loads[Working];
    const FVector Start=bCollect?EndSite:LoadRef.Mount, Finish=bCollect?LoadRef.Mount:EndSite;
    const FVector Grip(0,0,172.);
    auto Lift=[](FVector V){V.Z=252;return V;};
    auto Ease=[this](float Low,float High){return double(FMath::SmoothStep(Low,High,Clock));};
    FVector Freight=FMath::Lerp(Start,Lift(Start),Ease(.24,.41));
    Freight=FMath::Lerp(Freight,Lift(Finish),Ease(.41,.60));
    Freight=FMath::Lerp(Freight,Finish,Ease(.60,.78));
    LoadRef.Mesh->SetRelativeLocation(Freight);
    FVector Tip=Freight+Grip;
    if(Clock<.24f)Tip=FMath::Lerp(FMath::Lerp(Home,Lift(Start)+Grip,Ease(0,.12)),Start+Grip,Ease(.12,.24));
    if(Clock>.78f)Tip=FMath::Lerp(FMath::Lerp(Finish+Grip,Lift(Finish)+Grip,Ease(.78,.9)),Home,Ease(.9,1));
    Rig(Tip);
    if(Clock>=1)
    {
        LoadRef.Locked=bCollect;
        if(!bCollect)LoadRef.Mesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        Working=-1;
        FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Door,0);
    }
}
void AOdysseyMule::ComputeForces(float H,const FOdysseyVehicleControls& Input,FOdysseyVehicleForces& Out)
{
    if(Busy() || bLockFault)bParkingBrake=true;
    auto Cmd=Input;
    Cmd.Forward*=Definition->MassKg/TotalMassKg();
    Super::ComputeForces(H,Cmd,Out);
    AngularVelocity.Z*=1.36;
}
bool AOdysseyMule::CanRelease(FText& Reason) const {return !Busy() && Super::CanRelease(Reason);}
void AOdysseyMule::AddHUDLines(FOdysseyHUDData& Out) const
{
    Super::AddHUDLines(Out);
    Out.Lines.Add(FString::Printf(TEXT("MASS  %.0f kg   /   %.0f kg"),FreightKg(),TotalMassKg()));
    for(const auto& L:Loads)Out.Lines.Add(L.Locked?L.Id.ToString()+TEXT("    SECURED"):TEXT("RAIL    OPEN"));
}
