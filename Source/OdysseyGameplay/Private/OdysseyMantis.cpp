#include "OdysseyMantis.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyVehicleDefinition.h"
#include "OdysseyPossessionManager.h"

namespace Mantis
{
struct FScoutPiece {const TCHAR* Name; const TCHAR* Asset; bool Shared; FVector Location; int32 Yaw;};
struct FScoutBox {const TCHAR* Name; FVector Center; FVector Size;};
#include "MantisLayout.inl"
static FName Key(const TCHAR* Stem,int I){return FName(*FString::Printf(TEXT("%s%d"),Stem,I));}
static bool Deny(FText& R,const TCHAR* S){R=FText::FromString(S);return false;}
}

AOdysseyMantis::AOdysseyMantis()
{
    Definition->DisplayName=FText::FromString(TEXT("ODYSSEY MANTIS  /  01"));
    Definition->MassKg=1370;
    Definition->MaxThrustN=20400;
    Definition->AccelerationMs2=4.65f;
    Definition->BrakeDecelMs2=6.75f;
    Definition->MaxSpeedMs=22.5f;
    Definition->MaxExitSpeedMs=.22f;
    Definition->RideHeightCm=51;
    Definition->WheelBaseM=3.18f;
    Definition->MaxSteerDeg=27;
    Definition->LateralGrip=7.9f;
    Definition->MaxClimbMs=4.5f;
    Hull->SetBoxExtent(FVector(228,168,26));
    Hull->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    SeatOffset=FVector(19,0,39);
    BoardingOffset=FVector(17,-54,79);
    BoardingRange=91;
    auto& Profiles=Definition->CameraProfiles;
    Profiles=UOdysseyVehicleDefinition::DefaultCameraProfiles(EOdysseyControlContext::Rover);
    Profiles.RemoveAll([](const FOdysseyCameraProfile& P){return P.Id==TEXT("free");});
    for(auto& P:Profiles)
    {
        if(P.Id==TEXT("cockpit")){P.PivotOffset=FVector(21,0,118);P.FOV=88;P.PitchMin=-68;}
        if(P.Id==TEXT("chase") || P.Kind==EOdysseyCameraKind::MobileMotion){P.ArmLength=803;P.PivotOffset=FVector(0,0,132);}
        if(P.Id==TEXT("orbit")){P.ArmLength=842;P.PivotOffset=FVector(0,0,64);P.FOV=64;}
        if(P.Kind==EOdysseyCameraKind::Cinematic){P.ArmLength=1035;P.PivotOffset=FVector(0,0,53);P.FOV=49;}
    }
    Profiles.Swap(0,1);
    auto Wide=Profiles[0];
    Wide.Id=TEXT("wide");Wide.FOV=110;
    Wide.DisplayName=FText::FromString(TEXT("PANORAMA"));
    Profiles.Insert(Wide,1);
    auto Inspect=Wide;
    Inspect.Id=TEXT("wheel");Inspect.Kind=EOdysseyCameraKind::RocketExternal;
    Inspect.DisplayName=FText::FromString(TEXT("SUSPENSION"));
    Inspect.PivotOffset=FVector(244,-221,1);Inspect.FOV=74;
    Profiles.Add(Inspect);
}

void AOdysseyMantis::BeginPlay()
{
    Super::BeginPlay();
    for(const auto& Item:Mantis::MantisPieces)
    {
        FString Path=Item.Shared?TEXT("/Game/Vehicles/Explorer/Modules/SM_"):TEXT("/Game/Vehicles/Mantis/G1/Modules/SM_MT1_");
        Path+=Item.Asset;
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!ensureMsgf(Mesh,TEXT("Missing MANTIS module %s"),*Path))continue;
        const FName Id(Item.Name);
        auto* M=NewObject<UStaticMeshComponent>(this,Id);
        M->SetupAttachment(Visual);
        M->SetStaticMesh(Mesh);
        M->SetCanEverAffectNavigation(false);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetRelativeLocationAndRotation(Item.Location,Item.Shared?
            FQuat(FVector(1,0,1).GetSafeNormal(),UE_DOUBLE_PI):FRotator(0,Item.Yaw,0).Quaternion());
        if(Id==TEXT("Console"))M->SetCullDistance(1500);
        M->RegisterComponent();
        Parts.Add(Id,M);
    }
    if(Parts.Num()!=UE_ARRAY_COUNT(Mantis::MantisPieces)){DisableVehicle(TEXT("Missing scout module"));return;}
    ConfigureAccess();
    BuildReadouts();
    auto Light=[&](FVector At,FRotator Look,float PowerIn,float Range,float Cone,FLinearColor Color)
    {
        ULocalLightComponent* L;
        if(Cone>0)
        {
            auto* Spot=NewObject<USpotLightComponent>(this);
            Spot->SetOuterConeAngle(Cone);Spot->SetInnerConeAngle(Cone*.55);L=Spot;
        }
        else L=NewObject<UPointLightComponent>(this);
        L->SetupAttachment(Visual);
        L->SetRelativeLocationAndRotation(At,Look);
        L->SetAttenuationRadius(Range);L->SetIntensity(PowerIn);
        L->SetCastShadows(false);L->SetLightColor(Color);
        L->SetVisibility(false);L->RegisterComponent();Lamps.Add(L);
    };
    for(int S:{-1,1})
    {
        Light({241.,135.*S,41.},{-8.,5.*S,0},40500,3230,26,{.79f,.93f,1.f});
        Light({55.,76.*S,-9.},{-77.,10.*S,0},13500,1450,43,{.73f,.91f,1.f});
        Light({-225.,84.*S,52.},{-20.,178.,0},3700,520,40,{1.f,.34f,.08f});
    }
    Light({-12.,0,142.},{0,0,0},148,134,0,{.77f,.94f,1.f});
    Light({-47.,-89.,56.},{-52.,-90.,0},1200,230,46,{1.f,.84f,.66f});
    UpdateVisuals(0);
}
void AOdysseyMantis::ConfigureAccess()
{
    auto Make=[&](FVector Center,FVector Full)
    {
        auto* Box=NewObject<UBoxComponent>(this);
        Box->SetupAttachment(Visual);
        Box->SetRelativeLocation(Center);Box->SetBoxExtent(Full*.5);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        Box->CanCharacterStepUpOn=ECB_Yes;
        Box->SetCanEverAffectNavigation(false);Box->RegisterComponent();
        return Box;
    };
    for(const auto& B:Mantis::MantisBoxes)
    {
        auto* Box=Make(B.Center,B.Size);
        if(FName(B.Name)==TEXT("Gullwing"))Leaf=Box;
        if(FName(B.Name)==TEXT("Step"))Tread=Box;
    }
    for(int I=0;I<4;++I)
    {
        const double Fore=I<2?159.:-159., Side=I%2?1.:-1.;
        WheelsProxy.Add(Make({Fore,131.4*Side,0},{96,43,98}));
        Make({Fore,135.*Side,82},{140,128,34});
    }
    FActorSpawnParameters P;P.Owner=this;
    P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if(auto* Panel=GetWorld()->SpawnActor<AOdysseyMantisAccess>(GetActorTransform().TransformPosition(FVector(-68,-89,58)),GetActorRotation(),P))
        Panel->AttachToComponent(Hull,FAttachmentTransformRules::KeepWorldTransform);
}
bool AOdysseyMantisAccess::CanInteract(const AActor* User,FText& Reason) const
{
    const auto* Vehicle=Cast<AOdysseyMantis>(GetOwner());
    return User && Vehicle && Vehicle->CanUseDoor();
}
bool AOdysseyMantisAccess::BeginInteract(AActor* User)
{
    auto* Vehicle=Cast<AOdysseyMantis>(GetOwner());
    return Vehicle && Vehicle->ToggleDoor();
}
FText AOdysseyMantisAccess::GetInteractionName() const
{
    const auto* Vehicle=Cast<AOdysseyMantis>(GetOwner());
    return FText::FromString(Vehicle && Vehicle->DoorOpening()?TEXT("Close MANTIS canopy"):TEXT("Open MANTIS canopy"));
}
bool AOdysseyMantis::CanUseDoor() const
{
    return Mode==Phase::Ground && bGrounded && bParkingBrake && GetSpeedMs()<.15 && Rail<.001;
}
bool AOdysseyMantis::ToggleDoor()
{
    if(!CanUseDoor())return false;
    if(bDoor && !IsOccupied())
    {
        const auto* PC=GetWorld()->GetFirstPlayerController();
        if(PC && PC->GetPawn())
        {
            const FVector Local=GetActorTransform().InverseTransformPosition(PC->GetPawn()->GetActorLocation());
            if(FMath::Abs(Local.X)<105 && Local.Y>-196 && Local.Y<-8)return false;
        }
    }
    bDoor=!bDoor;
    FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Door,bDoor?1.f:0.f);
    return true;
}
bool AOdysseyMantis::CanPossess(const AController* By,FText& Rsn) const
{
    if(!Super::CanPossess(By,Rsn) || !By || !By->GetPawn())return false;
    if(Door<.999f || !bDoor || !CanUseDoor())return Mantis::Deny(Rsn,TEXT("Park and open the port canopy"));
    const FVector Local=GetActorTransform().InverseTransformPosition(By->GetPawn()->GetActorLocation());
    if(FMath::Abs(Local.X-15)>40 || Local.Y<-90 || Local.Y>-28 || FMath::Abs(Local.Z-74)>15)
        return Mantis::Deny(Rsn,TEXT("Step onto the port sill beside the pilot seat"));
    return true;
}
void AOdysseyMantis::OnPossessedByPlayer(AController* By)
{
    bDoor=false;
    Super::OnPossessedByPlayer(By);
}
bool AOdysseyMantis::CanRelease(FText& Why) const
{
    if(!Super::CanRelease(Why))return false;
    if(!CanUseDoor())return Mantis::Deny(Why,TEXT("Land and park before exit"));
    return (bDoor && Door>.999f) || Mantis::Deny(Why,TEXT("Open the canopy to exit"));
}
bool AOdysseyMantis::FindCabinExit(const APawn* Hero,FTransform& Out) const
{
    Out=FTransform(FRotator(0,GetActorRotation().Yaw-90,0),GetActorTransform().TransformPosition(FVector(15,-73,78)));
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ScoutExit),false,Hero);
    return !GetWorld()->OverlapBlockingTestByChannel(Out.GetLocation(),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(33,90),Q);
}
FVector AOdysseyMantis::PilotGripWorld(bool Right) const
{
    const auto* Arm=Parts.FindChecked(Right?TEXT("RotationStick"):TEXT("Throttle")).Get();
    return Arm->GetComponentTransform().TransformPosition(Right?FVector(17.4,0,0):FVector(12.8,0,2.8));
}
FTransform AOdysseyMantis::PartPose(FName Id) const
{
    const auto* Item=Parts.FindRef(Id).Get();
    return Item?Item->GetComponentTransform().GetRelativeTransform(GetActorTransform()):FTransform::Identity;
}

FOdysseyControlCapabilities AOdysseyMantis::GetControlCapabilities() const
{
    auto C=Super::GetControlCapabilities();
    C.bTranslation=true;
    C.bAutopilot=false;
    return C;
}

bool AOdysseyMantis::Flying() const
{
    return Mode==Phase::Hover || Mode==Phase::VTOL || Mode==Phase::Land;
}

void AOdysseyMantis::Select(Phase Next)
{
    Mode=Next;
    PhaseTime=0;
    bParkingBrake=!Flying();
    bCrab=bReverse=false;
    if(Next==Phase::Hover)
    {
        Origin=GetActorLocation();
        ReserveTime=55;
        FlightPath=0;
        LiftTarget=2.2f;
        bCleared=false;
        SinkAtContact=-1;
    }
    if(Next==Phase::VTOL)LiftTarget=8;
    if(Next==Phase::Land)LiftTarget=0;
}

bool AOdysseyMantis::ClearToExtend() const
{
    FCollisionQueryParams Q(SCENE_QUERY_STAT(MantisOutrigger),false,this);
    if(GetOccupant())Q.AddIgnoredActor(GetOccupant());
    const FQuat R=GetActorQuat();
    for(int I=0;I<4;++I)
    {
        const FVector At(I<2?159.:-159.,I%2?242.:-242.,80.);
        if(GetWorld()->OverlapBlockingTestByChannel(GetActorTransform().TransformPosition(At),R,
            ECC_Visibility,FCollisionShape::MakeBox(FVector(64,81,17)),Q))return false;
    }
    return true;
}

bool AOdysseyMantis::Cycle()
{
    switch(Mode)
    {
    case Phase::Ground:
        if(!bGrounded || !Supported() || Door>0 || bDoor || GetSpeedMs()>.26 || !IsEngineRunning() || Fuel<.15f || !ClearToExtend())return false;
        Select(Phase::Deploy);
        return true;
    case Phase::Hover:
        if(!bCleared)return false;
        Select(Phase::VTOL);
        return true;
    case Phase::VTOL:return RequestLanding();
    default:return false;
    }
}
bool AOdysseyMantis::RequestLanding()
{
    if(Mode!=Phase::Hover && Mode!=Phase::VTOL)return false;
    Select(Phase::Land);
    return true;
}

bool AOdysseyMantis::CockpitKey()
{
    using A=EOdysseyControlAction;
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC)return false;
    FVector Eye;FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    const FVector From=GetActorTransform().InverseTransformPosition(Eye);
    const FVector D=GetActorTransform().InverseTransformVectorNoScale(View.Vector());
    if(From.X>48 || From.X<-5 || FMath::Abs(From.Y)>29 || D.X<.2)return false;
    const FVector At=From+D*((75.-From.X)/D.X);
    const int Index=FMath::RoundToInt(At.Y/11.4)+3;
    if(FMath::Abs(At.Z-47.1)>6 || Index<0 || Index>6)return false;
    switch(Index)
    {
    case 0:HandleAction(A::EngineToggle);break;
    case 1:HandleAction(A::ParkingBrakeToggle);break;
    case 2:HandleAction(A::LightsToggle);break;
    case 3:HandleAction(A::StabilizeToggle);break;
    case 4:if(Mode==Phase::Ground)Cycle();break;
    case 5:if(Mode==Phase::Hover)Cycle();break;
    case 6:RequestLanding();break;
    }
    return true;
}

bool AOdysseyMantis::HandleAction(EOdysseyControlAction Action)
{
    using A=EOdysseyControlAction;
    switch(Action)
    {
    case A::Interact:return CockpitKey() || ToggleDoor();
    case A::ModeCycle:return Cycle();
    case A::SystemsToggle:return RequestLanding();
    case A::StabilizeToggle:
        if(Mode!=Phase::Ground || GetSpeedMs()>4)return false;
        bCrab=!bCrab;return true;
    case A::ParkingBrakeToggle:case A::ReverseToggle:
        if(bDoor || Door>0)return false;
        return Mode==Phase::Ground && Super::HandleAction(Action);
    case A::EngineToggle:return Mode==Phase::Ground && Super::HandleAction(Action);
    case A::AutopilotToggle:return false;
    default:return Super::HandleAction(Action);
    }
}

float AOdysseyMantis::FuelBurnPerSecond() const
{
    return Flying() ? .004f+.0005f*FMath::Max(0.f,float(Velocity.Z*.01)) : Super::FuelBurnPerSecond()+.0015f*Spool;
}

void AOdysseyMantis::ComputeForces(float H,const FOdysseyVehicleControls& C,FOdysseyVehicleForces& Out)
{
    PhaseTime+=H;
    if(!Flying())
    {
        const bool Locked=bDoor || Door>0 || Mode!=Phase::Ground;
        FOdysseyVehicleControls Ground=C;
        if(Locked)
        {
            Ground.Clear();
            Ground.Brake=1;
            bParkingBrake=true;
        }
        if(bCrab && FMath::Abs(GetForwardSpeedMs())>4)bCrab=false;
        if(Mode==Phase::Deploy || Mode==Phase::Retract)
        {
            const bool Opening=Mode==Phase::Deploy;
            const float T=Opening?PhaseTime:FMath::Max(0.f,2.25f-PhaseTime);
            const float OldHeight=Definition->RideHeightCm;
            Definition->RideHeightCm=51+4*FMath::SmoothStep(0.f,.33f,T);
            if(OldHeight>Definition->RideHeightCm && bGrounded)
                AddActorWorldOffset(FVector(0,0,Definition->RideHeightCm-OldHeight),false);
            const float OldRail=Rail;
            Rail=FMath::SmoothStep(.33f,1.49f,T);
            if(OldRail!=Rail)Hull->SetBoxExtent(FVector(228,168+155*Rail,26),false);
            Spool=FMath::SmoothStep(1.49f,2.25f,T);
            if(PhaseTime>=2.25f)Select(Opening?Phase::Hover:Phase::Ground);
        }
        // Keep full lock available at low speed. Limit sustained cornering on the fast traverse.
        const float V=FMath::Abs(GetForwardSpeedMs());
        const float RearGain=bCrab?1.f:1.f+.36f*FMath::Clamp(1.f-V*.08f,0.f,1.f);
        const float Angle=FMath::RadiansToDegrees(FMath::Atan(8.1f*Definition->WheelBaseM/(RearGain*FMath::Max(V*V,1.f))));
        Ground.Steer=FMath::Clamp(Ground.Steer,-Angle/Definition->MaxSteerDeg,Angle/Definition->MaxSteerDeg);
        Throttle=IsEngineRunning()?FMath::Max(Spool*.45f,FMath::Abs(Ground.Forward)):0.f;
        Super::ComputeForces(H,Ground,Out);
        if(bGrounded && bCrab)
        {
            AngularVelocity.Z=0;
            Out.ForceN+=GetActorRightVector()*GetForwardSpeedMs()*FMath::Tan(FMath::DegreesToRadians(SteeringAngleDeg()))*Definition->LateralGrip*TotalMassKg();
        }
        else AngularVelocity.Z*=RearGain;
        return;
    }

    // Bounded velocity and terrain clearance assist on the common fixed-step integrator.
    ReserveTime-=H;
    if(ReserveTime<=0 || FVector::Dist2D(Origin,GetActorLocation())>18000 || Fuel<.085f || !IsEngineRunning())RequestLanding();
    const float Gap=float(GroundGapCm<400?FMath::Max(0.,GroundGapCm*.01):AltitudeAGLm);
    const bool Landing=Mode==Phase::Land;
    if(Mode==Phase::VTOL)LiftTarget=FMath::Clamp(LiftTarget+C.Lift*H*3.4f,2.f,20.f);
    // Do not chase the bottom of a ravine while crossing its lip in hover mode.
    float Rise=Landing?-FMath::Clamp(Gap*.93f,.46f,2.5f):FMath::Clamp((LiftTarget-Gap)*1.52f,-2.6f,4.1f);
    if(Mode==Phase::Hover && Gap>3.6f && GetActorLocation().Z<=Origin.Z+LiftTarget*100.f)
        Rise=FMath::Max(0.f,Rise);
    const float Speed=Landing?0.f:C.Forward*(Mode==Phase::Hover?5.f:13.f)*(1.f-C.Brake);
    const FRotator Heading(0,GetActorRotation().Yaw,0);
    const FVector Demand=Heading.Vector()*Speed+FVector(0,0,Rise);
    FVector Accel=(Demand-Velocity*.01)*2.65;
    Accel=Accel.GetClampedToMaxSize2D(4.5);
    Accel.Z=FMath::Clamp(Accel.Z,-4.,4.25);
    Out.ForceN=((Accel-GetGravityCms2()*.01)*TotalMassKg()).GetClampedToMaxSize(Definition->MaxThrustN);
    const FVector Local=Heading.UnrotateVector(Accel);
    const float Bank=FMath::Clamp(Gap*.84f,0.f,1.f);
    const FRotator Pose(-Local.X*2.8*Bank,Heading.Yaw,Local.Y*2.6*Bank);
    Out.DesiredRatesDeg=RatesToward(Pose.Quaternion(),4.f,FVector(36,32,58));
    Out.DesiredRatesDeg.Z=Landing?0.f:C.Steer*55.f;
    Out.AngularResponse=7;
    Throttle=FMath::Clamp(float(Out.ForceN.Size()/Definition->MaxThrustN),0.f,1.f);
}

void AOdysseyMantis::PostIntegrate(float H)
{
    if(!Flying()){Super::PostIntegrate(H);return;}
    FlightPath+=Velocity.Size2D()*H*.01;
    if(!bGrounded && GroundGapCm>60)bCleared=true;
    if(Mode==Phase::Land && bGrounded && Velocity.Size2D()<32)
    {
        Select(Phase::Retract);
        Throttle=0;
        AngularVelocity=FVector::ZeroVector;
    }
}
void AOdysseyMantis::OnTouchdown(float Sink)
{
    Super::OnTouchdown(Sink);
    if(Mode==Phase::Land)SinkAtContact=Sink;
    LandingStroke=FMath::Clamp(Sink*8.f,0.f,8.f);
}

void AOdysseyMantis::MoveRunningGear(float Dt)
{
    FCollisionQueryParams Q(SCENE_QUERY_STAT(MantisWheel),false,this);
    if(GetOccupant())Q.AddIgnoredActor(GetOccupant());
    Contacts=0;
    const FVector Up=GetActorUpVector();
    const float Speed=GetForwardSpeedMs();
    const float Rear=bCrab?1.f:-.36f*FMath::Clamp(1.f-FMath::Abs(Speed)*.08f,0.f,1.f);
    LandingStroke=FMath::FInterpTo(LandingStroke,0.f,Dt,6.f);
    for(int I=0;I<4;++I)
    {
        const double S=I%2?1.:-1., X=I<2?159.:-159.;
        FVector Hub(X,131.4*S,0);
        const FVector At=GetActorTransform().TransformPosition(Hub);
        FHitResult Hit;
        const bool Touch=GetWorld()->LineTraceSingleByChannel(Hit,At+Up*38,At-Up*79,ECC_Visibility,Q);
        const float Demand=Touch?float(89-Hit.Distance):-12.7f;
        if(Touch && Demand>=-13.f && Demand<=11.f)++Contacts;
        Travel[I]=FMath::FInterpTo(Travel[I],FMath::Clamp(Demand+LandingStroke,-12.7f,10.8f),Dt,20.f);
        Hub.Z=Travel[I];
        if(Touch && Demand>-13.f)Roll[I]=FMath::Fmod(Roll[I]+Speed*Dt/.51f,2*UE_PI);
        const FQuat Spin(FVector::RightVector,Roll[I]);
        const FQuat Steer=FRotator(0,SteeringAngleDeg()*(I<2?1.f:Rear),0).Quaternion();
        const FQuat Mirror=FRotator(0,S<0?180:0,0).Quaternion();
        Parts.FindChecked(Mantis::Key(TEXT("Wheel"),I))->SetRelativeLocationAndRotation(Hub,Steer*Spin*Mirror);
        WheelsProxy[I]->SetRelativeLocationAndRotation(Hub,Steer);
        const FQuat Lift(FVector::ForwardVector,S*FMath::Atan2(Hub.Z,65.8));
        Parts.FindChecked(Mantis::Key(TEXT("Arm"),I))->SetRelativeRotation(Lift*Mirror);
        const FVector Rod(0,S*41.,Hub.Z-35);
        auto* Strut=Parts.FindChecked(Mantis::Key(TEXT("Damper"),I)).Get();
        Strut->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::RightVector,Rod.GetSafeNormal()));
        Strut->SetRelativeScale3D(FVector(1,Rod.Size()/47.9,1));
    }
}

void AOdysseyMantis::MoveCarriages(float Dt)
{
    Rotation=FMath::Fmod(Rotation+Spool*Dt*2860.f,360.f);
    for(int I=0;I<4;++I)
    {
        const double S=I%2?1.:-1., F=I<2?1.:-1.;
        const FVector Start(F*159,140.7*S,78.4);
        const FVector Stroke(0,S*119.5*Rail,0);
        Parts.FindChecked(Mantis::Key(TEXT("Slide"),I))->SetRelativeLocation(Start+.5*Stroke);
        Parts.FindChecked(Mantis::Key(TEXT("Duct"),I))->SetRelativeLocation(Start+Stroke);
        Parts.FindChecked(Mantis::Key(TEXT("Impeller"),I))->SetRelativeLocationAndRotation(
            Start+Stroke,FRotator(0,(S<0?180.:0.)+S*F*Rotation,0));
    }
}
// Fit the live faces below the three engraved headers in scout.py. The
// console is in centimetres here, with Blender +Y mapped to forward +X.
void AOdysseyMantis::BuildReadouts()
{
    auto* Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Vehicles/Explorer/Finishes/MI_EX_Screen.MI_EX_Screen"));
    auto* Blank=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!ensure(Glass && Blank))return;
    auto* Console=Parts.FindChecked(TEXT("Console")).Get();
    for(int I=0;I<3;++I)
    {
        const int Side=I-1;
        const FVector Center=Side?FVector(97.6,41.1*Side,114.8):FVector(106.7,0,116.3);
        const FQuat Turn(FVector::UpVector,FMath::DegreesToRadians(25.*Side));
        const FVector Normal=Turn.RotateVector(FVector(-.924,0,.383).GetSafeNormal());
        const FVector Up=Turn.RotateVector(FVector(.383,0,.924).GetSafeNormal());
        const FQuat Face=FRotationMatrix::MakeFromXZ(Normal,Up).ToQuat();
        const FVector At=Center-Up*2.1+Normal*6.8;
        auto* Back=NewObject<UStaticMeshComponent>(this,Mantis::Key(TEXT("DisplayFace"),I));
        Back->SetupAttachment(Console);
        Back->SetStaticMesh(Blank);
        Back->SetMaterial(0,Glass);
        Back->SetRelativeLocationAndRotation(At,Face);
        Back->SetRelativeScale3D(FVector(.003,Side?.239:.44,.184));
        Back->SetCastShadow(false);
        Back->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Back->SetCanEverAffectNavigation(false);
        Back->SetCullDistance(210);
        Back->SetVisibility(false);
        Back->RegisterComponent();
        DisplayFaces.Add(Back);

        auto* Text=NewObject<UTextRenderComponent>(this,Mantis::Key(TEXT("ScoutReadout"),I));
        Text->SetupAttachment(Console);
        Text->SetRelativeLocationAndRotation(At+Normal*.26,Face);
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetTextRenderColor(FColor(170,233,238));
        Text->SetWorldSize(Side?2.55f:3.05f);
        Text->SetCastShadow(false);
        Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Text->SetCullDistance(210);
        Text->SetVisibility(false);
        Text->RegisterComponent();
        Readouts.Add(Text);
    }
}

void AOdysseyMantis::RefreshReadouts()
{
    if(Readouts.Num()!=3)return;
    const TCHAR* State=Mode==Phase::Ground?(bCrab?TEXT("CRAB"):TEXT("GROUND")):
        Mode==Phase::Deploy?TEXT("DEPLOY"):Mode==Phase::Hover?TEXT("HOVER"):
        Mode==Phase::VTOL?TEXT("VTOL"):Mode==Phase::Land?TEXT("LAND"):TEXT("STOW");
    const int Bearing=FMath::RoundToInt(FRotator::ClampAxis(GetActorRotation().Yaw))%360;
    const FString Values[]={
        FString::Printf(TEXT("%s<br>BAT %03d%%<br>FAN %03d%%<br>RAIL %03d%%"),
            IsEngineRunning()?TEXT("ONLINE"):TEXT("STANDBY"),FMath::RoundToInt(100*Fuel),
            FMath::RoundToInt(100*Spool),FMath::RoundToInt(100*Rail)),
        FString::Printf(TEXT("%s   %03d DEG<br>%04.1f M/S<br>AGL %04.1f M<br>V/S %+.1f M/S"),
            State,Bearing,GetSpeedMs(),AltitudeAGLm,Velocity.Z*.01),
        (SurveyRange<0?FString(TEXT("NO RETURN<br>GRADE --")):
            FString::Printf(TEXT("%04.1f M<br>GRADE %.0f"),SurveyRange,Grade))+
            (Flying()?FString::Printf(TEXT("<br>%.0f S LEFT<br>%.0f M OUT"),FMath::Max(0.f,ReserveTime),
                FVector::Dist2D(Origin,GetActorLocation())*.01):
                FString::Printf(TEXT("<br>%d/4 GEAR<br>%s"),Contacts,bParkingBrake?TEXT("PARK"):bReverse?TEXT("REVERSE"):TEXT("DRIVE")))
    };
    for(int I=0;I<3;++I)
    {
        auto* Text=Readouts[I].Get();
        if(Text->Text.ToString()!=Values[I])Text->SetText(FText::FromString(Values[I]));
    }
}

// Low-rate terrain survey through the central nose aperture. Inert while unoccupied.
void AOdysseyMantis::ScanTerrain(float Dt)
{
    NextSurvey-=Dt;
    if(NextSurvey>0)return;
    NextSurvey=.18f;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(MantisSurvey),false,this);
    if(GetOccupant())Q.AddIgnoredActor(GetOccupant());
    const FVector From=GetActorTransform().TransformPosition(FVector(243,0,18));
    const FVector Beam=GetActorQuat().RotateVector(FRotator(-9,0,0).Vector());
    FHitResult Hit;
    SurveyRange=-1;
    if(GetWorld()->LineTraceSingleByChannel(Hit,From,From+Beam*12500.,ECC_Visibility,Q))
    {
        SurveyRange=Hit.Distance*.01f;
        Grade=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(Hit.ImpactNormal.Z),0.f,1.f)));
    }
    RefreshReadouts();
}

void AOdysseyMantis::UpdateVisuals(float Dt)
{
    if(!Leaf || !Tread || Lamps.Num()!=8)return;
    const bool Occupied=IsOccupied();
    if(Readouts.Num()==3 && Readouts[0]->IsVisible()!=Occupied)
    {
        for(int I=0;I<3;++I)
        {
            Readouts[I]->SetVisibility(Occupied);
            DisplayFaces[I]->SetVisibility(Occupied);
        }
        NextSurvey=0;
    }
    if(Occupied)ScanTerrain(Dt);
    if(Door!=(bDoor?1.f:0.f))
    {
        Door=FMath::FInterpConstantTo(Door,bDoor?1.f:0.f,Dt,.83f);
        const FQuat Swing(FVector::ForwardVector,FMath::DegreesToRadians(-88.f)*FMath::SmoothStep(0.f,1.f,Door));
        for(FName Part:{FName(TEXT("Gullwing")),FName(TEXT("CanopyGlass"))})Parts.FindChecked(Part)->SetRelativeRotation(Swing);
        Leaf->SetCollisionEnabled(Door>=.999f?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryOnly);
        const FVector Board(3.5,-50.-61.*FMath::SmoothStep(.18f,.91f,Door),-35.3);
        Parts.FindChecked(TEXT("Step"))->SetRelativeLocation(Board);
        Tread->SetRelativeLocation(Board-FVector(0,0,2.1));
    }
    const FQuat Grip(FVector(1,0,1).GetSafeNormal(),UE_DOUBLE_PI);
    Parts.FindChecked(TEXT("RotationStick"))->SetRelativeRotation(FRotator(-8.f*Applied.Lift,0,11.f*Applied.Steer).Quaternion()*Grip);
    Parts.FindChecked(TEXT("Throttle"))->SetRelativeRotation(FRotator(-13.f*Applied.Forward,0,0).Quaternion()*Grip);
    for(int I:{0,3})
    {
        Lamps[I]->SetVisibility(bLights);
        Lamps[I+1]->SetVisibility(Mode!=Phase::Ground && AltitudeAGLm<12);
        Lamps[I+2]->SetVisibility(bReverse || Applied.Brake>.1f || Rail>.1f);
    }
    Lamps[6]->SetVisibility(bDoor || bLights);
    Lamps[7]->SetVisibility(Door>.02f);
    if(Dt==0 || IsOccupied() || Flying() || bDoor || Door>0 || Contacts!=4)
        MoveRunningGear(Dt);
    if(Mode!=Phase::Ground || Spool>0 || PhaseTime<.2f)MoveCarriages(Dt);
}
void AOdysseyMantis::AddHUDLines(FOdysseyHUDData& Out) const
{
    if(Mode==Phase::Ground)
    {
        Super::AddHUDLines(Out);
        Out.Lines.Add(bDoor?TEXT("CANOPY OPEN  /  EXIT"):Door>0?TEXT("SECURING CANOPY"):
            bCrab?TEXT("CRAB  /  4 M/S"):TEXT("4WS  /  STOP FOR HOP"));
        if(!bDoor && CanUseDoor())Out.Lines.Add(TEXT("USE  /  OPEN CANOPY"));
    }
    else if(Flying())
    {
        const TCHAR* State=Mode==Phase::Land?TEXT("LAND"):Mode==Phase::Hover?TEXT("HOVER"):TEXT("VTOL");
        Out.Lines.Add(FString::Printf(TEXT("%s  AGL %.1f / %.1f m"),State,AltitudeAGLm,LiftTarget));
        Out.Lines.Add(FString::Printf(TEXT("SCOUT  %.0f s  /  %.0f m"),FMath::Max(0.f,ReserveTime),FVector::Dist2D(Origin,GetActorLocation())*.01));
    }
    else Out.Lines.Add(FString::Printf(TEXT("%s  %.0f%%   FAN  %.0f%%"),
        Mode==Phase::Deploy?TEXT("DEPLOY"):TEXT("STOW"),100*Rail,100*Spool));
    if(SurveyRange>=0)Out.Lines.Add(FString::Printf(TEXT("SURVEY  %.1f m  /  %.0f deg"),SurveyRange,Grade));
    else Out.Lines.Add(TEXT("SURVEY  --"));
}
