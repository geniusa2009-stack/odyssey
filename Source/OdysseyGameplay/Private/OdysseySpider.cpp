#include "OdysseySpider.h"
#include "OdysseySurfaceOperations.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyVehicleDefinition.h"
#include "OdysseyPossessionManager.h"

namespace Spider
{
struct FSpiderPiece {const TCHAR* Name; const TCHAR* Asset; bool Shared; FVector Location; int32 Yaw;};
struct FSpiderBox {const TCHAR* Name; FVector Center; FVector Size;};
#include "SpiderLayout.inl"
static FName Key(const TCHAR* Stem,int I){return FName(*FString::Printf(TEXT("%s%d"),Stem,I));}
static bool Deny(FText& R,const TCHAR* S){R=FText::FromString(S);return false;}
}

AOdysseySpider::AOdysseySpider()
{
    Definition->DisplayName=FText::FromString(TEXT("ODYSSEY SPIDER  /  01"));
    Definition->MassKg=2670;
    Definition->MaxThrustN=20400;
    Definition->AccelerationMs2=3.15f;
    Definition->BrakeDecelMs2=6.75f;
    Definition->MaxSpeedMs=14.f;
    Definition->MaxExitSpeedMs=.22f;
    Definition->RideHeightCm=114;
    Definition->WheelBaseM=4.74f;
    Definition->MaxSteerDeg=23;
    Definition->LateralGrip=7.9f;
    Definition->MaxClimbMs=4.5f;
    Hull->SetBoxExtent(FVector(144,133,43));
    Hull->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    SeatOffset=FVector(21,-53,49.5);
    BoardingOffset=FVector(9,-109,85);
    BoardingRange=82;
    PayloadInterface=CreateDefaultSubobject<USceneComponent>(TEXT("MissionRails"));
    PayloadInterface->SetupAttachment(Visual);
    PayloadInterface->SetRelativeLocation(FVector(-160,0,60));
    auto& Profiles=Definition->CameraProfiles;
    Profiles=UOdysseyVehicleDefinition::DefaultCameraProfiles(EOdysseyControlContext::Rover);
    Profiles.RemoveAll([](const FOdysseyCameraProfile& P){return P.Id==TEXT("free");});
    for(auto& P:Profiles)
    {
        if(P.Id==TEXT("cockpit")){P.PivotOffset=FVector(23,-53,128.5);P.FOV=88;P.PitchMin=-68;}
        if(P.Id==TEXT("chase") || P.Kind==EOdysseyCameraKind::MobileMotion){P.ArmLength=1012;P.PivotOffset=FVector(0,0,132);}
        if(P.Id==TEXT("orbit")){P.ArmLength=1178;P.PivotOffset=FVector(0,0,64);P.FOV=64;}
        if(P.Kind==EOdysseyCameraKind::Cinematic){P.ArmLength=1340;P.PivotOffset=FVector(0,0,38);P.FOV=49;}
    }
    Profiles.Swap(0,1);
    auto Wide=Profiles[0];
    Wide.Id=TEXT("wide");Wide.FOV=110;
    Wide.DisplayName=FText::FromString(TEXT("PANORAMA"));
    Profiles.Insert(Wide,1);
    auto Inspect=Wide;
    Inspect.Id=TEXT("wheel");Inspect.Kind=EOdysseyCameraKind::RocketExternal;
    Inspect.DisplayName=FText::FromString(TEXT("LIMB  /  FL"));
    Inspect.PivotOffset=FVector(302,-444,36);Inspect.FOV=79;
    Profiles.Add(Inspect);
}

void AOdysseySpider::BeginPlay()
{
    Super::BeginPlay();
    for(const auto& Item:Spider::SpiderPieces)
    {
        FString Path=Item.Shared?TEXT("/Game/Vehicles/Explorer/Modules/SM_"):TEXT("/Game/Vehicles/Spider/G1/Modules/SM_SP1_");
        Path+=Item.Asset;
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!ensureMsgf(Mesh,TEXT("Missing SPIDER module %s"),*Path))continue;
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
    if(Parts.Num()!=UE_ARRAY_COUNT(Spider::SpiderPieces)){DisableVehicle(TEXT("Missing scout module"));return;}
    Cassette=Parts.FindChecked(TEXT("Cassette"))->GetStaticMesh();
    Parts.FindChecked(TEXT("Cassette"))->AttachToComponent(PayloadInterface,FAttachmentTransformRules::KeepWorldTransform);
    ConfigureAccess();
    double Base=GetActorLocation().Z-114.;
    TraceAt(GetActorLocation(),Base);
    SupportZ=Base+114;
    BodyFloor=Base;
    for(auto& Leg:Legs)Leg.Ground=Base;
    Scan(0);
    bPrimed=true;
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
        Light({186.,71.*S,25.},{-8.,5.*S,0},40500,3230,26,{.79f,.93f,1.f});
        Light({-9.,92.*S,-52.},{-77.,10.*S,0},13500,1450,43,{.73f,.91f,1.f});
        Light({-193.,93.*S,41.},{-20.,178.,0},3700,520,40,{1.f,.34f,.08f});
    }
    Light({-12.,0,160.},{0,0,0},148,134,0,{.77f,.94f,1.f});
    Light({-68.,-155.,72.},{-52.,-90.,0},1200,230,46,{1.f,.84f,.66f});
    for(int I=0;I<4;++I)
        Light({I<2?161.:-161.,I%2?185.:-185.,42.},{-48.,I%2?90.:-90.,0},14000,395,43,{.84f,.91f,1.f});
    UpdateVisuals(0);
}
void AOdysseySpider::ConfigureAccess()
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
    for(const auto& B:Spider::SpiderBoxes)
    {
        auto* Box=Make(B.Center,B.Size);
        if(FName(B.Name)==TEXT("Port"))Leaf=Box;
        if(FName(B.Name)==TEXT("Board"))Tread=Box;
    }
    for(int I=0;I<4;++I)
    {
        const FVector Hub(I<2?237.:-237.,I%2?303.:-303.,-37.);
        WheelsProxy.Add(Make(Hub,{144,54,147}));
        for(int J=0;J<2;++J)LinkBoxes.Add(Make(Hub,{J?137.:130.,37,34}));
    }
    FActorSpawnParameters P;P.Owner=this;
    P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if(auto* Panel=GetWorld()->SpawnActor<AOdysseySpiderAccess>(GetActorTransform().TransformPosition(FVector(-101,-150,77)),GetActorRotation(),P))
        Panel->AttachToComponent(Hull,FAttachmentTransformRules::KeepWorldTransform);
}
bool AOdysseySpiderAccess::CanInteract(const AActor* User,FText& Reason) const
{
    const auto* Vehicle=Cast<AOdysseySpider>(GetOwner());
    return User && Vehicle && Vehicle->CanUseDoor();
}
bool AOdysseySpiderAccess::BeginInteract(AActor* User)
{
    auto* Vehicle=Cast<AOdysseySpider>(GetOwner());
    return Vehicle && Vehicle->ToggleDoor();
}
FText AOdysseySpiderAccess::GetInteractionName() const
{
    const auto* Vehicle=Cast<AOdysseySpider>(GetOwner());
    return FText::FromString(Vehicle && Vehicle->DoorOpening()?TEXT("Close SPIDER hatch"):TEXT("Open SPIDER hatch"));
}
bool AOdysseySpider::CanUseDoor() const
{
    if(bDoor && (Ride>70.5f || FMath::Abs(VerticalRate)>4))return false;
    return Moving<0 && !bTipped && bGrounded && bParkingBrake && GetSpeedMs()<.15 && Contacts==4;
}
bool AOdysseySpider::ToggleDoor()
{
    if(!CanUseDoor())return false;
    if(bDoor && !IsOccupied())
    {
        const auto* PC=GetWorld()->GetFirstPlayerController();
        if(PC && PC->GetPawn())
        {
            const FVector Local=GetActorTransform().InverseTransformPosition(PC->GetPawn()->GetActorLocation());
            if(FMath::Abs(Local.X)<105 && Local.Y>-252 && Local.Y<-70)return false;
        }
    }
    bDoor=!bDoor;
    FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Door,bDoor?1.f:0.f);
    return true;
}
bool AOdysseySpider::CanPossess(const AController* By,FText& Rsn) const
{
    if(!Super::CanPossess(By,Rsn) || !By || !By->GetPawn())return false;
    if(Door<.999f || !bDoor || !CanUseDoor())return Spider::Deny(Rsn,TEXT("Park and open the port hatch"));
    const FVector Local=GetActorTransform().InverseTransformPosition(By->GetPawn()->GetActorLocation());
    if(FMath::Abs(Local.X-7)>34 || Local.Y<-139 || Local.Y>-108 || FMath::Abs(Local.Z-85)>13)
        return Spider::Deny(Rsn,TEXT("Step onto the port sill beside the pilot seat"));
    return true;
}
void AOdysseySpider::OnPossessedByPlayer(AController* By)
{
    bDoor=false;
    Super::OnPossessedByPlayer(By);
}
bool AOdysseySpider::CanRelease(FText& Why) const
{
    if(!Super::CanRelease(Why))return false;
    if(!CanUseDoor())return Spider::Deny(Why,TEXT("Park before exit"));
    return (bDoor && Door>.999f) || Spider::Deny(Why,TEXT("Open the hatch to exit"));
}
bool AOdysseySpider::FindCabinExit(const APawn* Hero,FTransform& Out) const
{
    Out=FTransform(FRotator(0,GetActorRotation().Yaw-90,0),GetActorTransform().TransformPosition(FVector(7,-121,88)));
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ScoutExit),false,Hero);
    return !GetWorld()->OverlapBlockingTestByChannel(Out.GetLocation(),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(33,90),Q);
}
FVector AOdysseySpider::PilotGripWorld(bool Right) const
{
    const auto* Arm=Parts.FindChecked(Right?TEXT("RotationStick"):TEXT("Throttle")).Get();
    return Arm->GetComponentTransform().TransformPosition(Right?FVector(17.4,0,0):FVector(12.8,0,2.8));
}
FTransform AOdysseySpider::PartPose(FName Id) const
{
    const auto* Item=Parts.FindRef(Id).Get();
    return Item?Item->GetComponentTransform().GetRelativeTransform(GetActorTransform()):FTransform::Identity;
}


FOdysseyControlCapabilities AOdysseySpider::GetControlCapabilities() const
{
    auto C=Super::GetControlCapabilities();
    C.bAutopilot=false;
    return C;
}

bool AOdysseySpider::CockpitKey()
{
    using KeyAction=EOdysseyControlAction;
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC)return false;
    FVector Eye;FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    const FVector From=GetActorTransform().InverseTransformPosition(Eye);
    const FVector D=GetActorTransform().InverseTransformVectorNoScale(View.Vector());
    if(From.X>48 || From.X<-5 || FMath::Abs(From.Y+53)>29 || D.X<.2)return false;
    const FVector At=From+D*((70.8-From.X)/D.X);
    const int Index=FMath::RoundToInt((At.Y+53.)/10.8+3.5);
    if(FMath::Abs(At.Z-53)>6 || Index<0 || Index>7)return false;
    switch(Index)
    {
    case 0:HandleAction(KeyAction::EngineToggle);break;
    case 1:HandleAction(KeyAction::ParkingBrakeToggle);break;
    case 2:HandleAction(KeyAction::AutopilotToggle);break;
    case 3:HandleAction(KeyAction::ModeCycle);break;
    case 4:HandleAction(KeyAction::SystemsToggle);break;
    case 5:HandleAction(KeyAction::StabilizeToggle);break;
    case 6:HandleAction(KeyAction::LightsToggle);break;
    case 7:bParkingBrake=true;if(IsEngineRunning())HandleAction(KeyAction::EngineToggle);break;
    }
    return true;
}

bool AOdysseySpider::SetMissionPayload(UStaticMesh* Payload)
{
    if(!CanUseDoor() || !Cassette)return false;
    return Parts.FindChecked(TEXT("Cassette"))->SetStaticMesh(Payload?Payload:Cassette.Get());
}

void AOdysseySpider::SelectTerrain()
{
    Profile=Terrain((int(Profile)+1)%5);
    NextProbe=0;
}

bool AOdysseySpider::HandleAction(EOdysseyControlAction Action)
{
    using KeyAction=EOdysseyControlAction;
    if(Action==KeyAction::Interact)return CockpitKey() || ToggleDoor();
    if(bDoor || Door>0 || bTipped || Moving>=0)return Action==KeyAction::LightsToggle && Super::HandleAction(Action);
    switch(Action)
    {
    case KeyAction::ModeCycle:SelectTerrain();return true;
    case KeyAction::SystemsToggle:Height=(Height+1)%3;return true;
    case KeyAction::StabilizeToggle:bLevel=!bLevel;return true;
    case KeyAction::AutopilotToggle:
        if(GetSpeedMs()>4.f)return false;
        SteeringMode=Steering((int(SteeringMode)+1)%3);
        return true;
    default:return Super::HandleAction(Action);
    }
}

FVector AOdysseySpider::AtWheel(int I,double Ahead) const
{
    return GetActorLocation()+FRotator(0,GetActorRotation().Yaw,0).RotateVector(
        FVector((I<2?Axle:-Axle)+Legs[I].Offset+Ahead,I%2?Track:-Track,0));
}

bool AOdysseySpider::TraceAt(const FVector& P,double& Surface,FVector* Normal) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SpiderPad),false,this);
    if(GetOccupant())Query.AddIgnoredActor(GetOccupant());
    FHitResult Hit;
    if(!GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,158),P-FVector(0,0,425),ECC_Visibility,Query))return false;
    if(Normal)*Normal=Hit.ImpactNormal;
    Surface=Hit.ImpactPoint.Z;
    return Hit.ImpactNormal.Z>.47f;
}

// Roll on the swept tread envelope. KeyAction ledge or a void also needs discrete
// center-line soundings: a round tire can overlap both edges of a short gap.
void AOdysseySpider::Scan(float Demand)
{
    const bool Step=Profile==Terrain::Step,Bridge=Profile==Terrain::Bridge;
    const bool Forward=Demand>.01 && !bReverse;
    bBlocked=false;
    TraceAt(GetActorLocation(),BodyFloor);
    // Low-rate forward depth map, independent of the contact loop.
    auto* OpsState=AOdysseySurfaceOperations::Get(this);
    const auto* Condition=OpsState?OpsState->Find(this):nullptr;
    if((IsOccupied() || GetControlAuthority()==EOdysseyControlAuthority::Autopilot) &&
       (!Condition || Condition->Wear[2]<2) && GetWorld()->GetTimeSeconds()>=NextSurvey)
    {
        NextSurvey=GetWorld()->GetTimeSeconds()+.20;
        const FRotator Bearing(0,GetActorRotation().Yaw,0);
        for(int R=0;R<6;++R)
            for(int J=0;J<5;++J)
            {
                double Level;
                const FVector Local((R+1)*100.,(J-2)*Track*.5,0.);
                Elevations[R][J]=TraceAt(GetActorLocation()+Bearing.RotateVector(Local),Level)?float(Level-BodyFloor):-999.f;
            }
    }
    int Candidate=-1;
    double Landing=0,Reach=0;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SpiderTread),false,this);
    if(GetOccupant())Query.AddIgnoredActor(GetOccupant());
    for(int I=0;I<4;++I)
    {
        if(I==Moving)continue;
        auto& L=Legs[I];
        const FVector P=AtWheel(I);
        FHitResult Touch;
        if(!GetWorld()->SweepSingleByChannel(Touch,P+FVector(0,0,200),P-FVector(0,0,370),
            FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(77),Query) || Touch.bStartPenetrating)
        {
            L.bContact=false;
            L.Ground=FMath::Max(P.Z-360.,L.Ground-8.);
            bBlocked=true;
            continue;
        }
        L.Ground=Touch.Location.Z-77.;
        if(Moving>=0 || (!Forward && Demand>=-.01) || L.Offset>4)continue;
        const int Dir=Forward?1:-1;
        double Here,Near,Edge,Far;
        if(!TraceAt(P,Here)){bBlocked=true;continue;}
        const bool Gap=!TraceAt(AtWheel(I,Dir*22),Near) || Near<Here-32;
        // A gradual ascent can gain more than one step over a wheelbase.
        // Measure the discontinuity across the lip before declaring a wall.
        double Lip;
        const bool Wall=TraceAt(AtWheel(I,Dir*91),Edge) && Edge>Here+33 &&
            (!TraceAt(AtWheel(I,Dir*69),Lip) || Edge-Lip>21);
        if(!Wall && !Gap)continue;
        // Wait for a stable tripod and a measured landing zone wider than one tread.
        const double Travel=Gap?94.:101.;
        FVector N;
        if(!TraceAt(AtWheel(I,Dir*Travel),Far,&N) || N.Z<.82 || Far-Here>86 || Far<Here-26 ||
            !Forward || (Gap && (!Bridge || FMath::Abs(Far-Here)>17)) ||
            (Wall && !Step && (Profile!=Terrain::Crawl || Edge-Here>56)))
        {
            bBlocked=true;
            continue;
        }
        if(!Gap && !Step)continue;
        if(Candidate<0)
        {
            Candidate=I;
            Landing=Far;
            Reach=Travel;
        }
    }
    if(Candidate>=0 && !bBlocked)
    {
        bBlocked=true;
        if(Contacts==4 && Velocity.Size2D()<4 && IsEngineRunning() && Ride>121 && !bParkingBrake)
        {
            Moving=Candidate;
            FromZ=Legs[Moving].Ground;
            ToZ=Landing;
            Stride=Reach;
            Progress=0;
            bBlocked=false;
        }
    }
}

void AOdysseySpider::Reposition(float H)
{
    if(Moving<0)return;
    FLimb& L=Legs[Moving];
    Progress=FMath::Min(1.f,Progress+H/(Profile==Terrain::Bridge?1.66f:2.04f));
    const double Peak=FMath::Max(FromZ,ToZ)+15;
    L.Offset=Stride*FMath::SmoothStep(.30f,.74f,Progress);
    L.Ground=FMath::Lerp(FromZ,Peak,double(FMath::SmoothStep(.04f,.33f,Progress)))
        +(ToZ-Peak)*FMath::SmoothStep(.74f,.96f,Progress);
    if(Progress<1)return;
    double Ground;
    if(TraceAt(AtWheel(Moving),Ground) && FMath::Abs(Ground-ToZ)<5 && !L.bLimited)
    {
        L.Ground=Ground;
        ++Steps[Moving];
        ++StepCount;
    }
    else bBlocked=true;
    Moving=-1;
    NextProbe=0;
}

// The mass rides a damped support plane. KeyAction swinging foot cannot lift the body.
void AOdysseySpider::Support(float H)
{
    const bool Access=bDoor || Door>0;
    const float Request=Access?70.f:Profile==Terrain::Crawl?151.f:Profile==Terrain::Step?139.f:
        Profile==Terrain::Bridge?123.f:Height==0?70.f:Height==2?151.f:114.f;
    auto* Field=AOdysseySurfaceOperations::Get(this);
    const auto* Condition=Field?Field->Find(this):nullptr;
    const float LimitCm=Condition?151.f-23.f*Condition->Wear[6]:151.f;
    Ride=FMath::FInterpConstantTo(Ride,FMath::Min(LimitCm,Request),H,52.f);
    Track=FMath::FInterpConstantTo(Track,Profile==Terrain::Drive?303.f:Profile==Terrain::Crawl?322.f:Profile==Terrain::Bridge?305.f:308.f,H,22.f);
    Axle=FMath::FInterpConstantTo(Axle,Profile==Terrain::Bridge?239.f:237.f,H,16.f);
    double G[4],Mean=0;
    for(int I=0;I<4;++I)
    {
        G[I]=I==Moving?FMath::Lerp(FromZ,ToZ,double(FMath::SmoothStep(.82f,1.f,Progress))):Legs[I].Ground;
        Mean+=G[I]*.25;
    }
    RollSlope=FMath::RadiansToDegrees(FMath::Atan2(G[1]+G[3]-G[0]-G[2],4.*Track));
    PitchSlope=FMath::RadiansToDegrees(FMath::Atan2(G[0]+G[1]-G[2]-G[3],4.*Axle));
    const double Desired=FMath::Max(Mean+Ride,BodyFloor+58.);
    VerticalRate=FMath::Clamp(VerticalRate+H*(42.*(Desired-SupportZ)-12.*VerticalRate),-65.,65.);
    SupportZ+=VerticalRate*H;
    ClearanceCm=GetActorLocation().Z-BodyFloor-48.;
    // Slew limits and the pendular residual prevent perfect horizon lock.
    const float Coupling=bLevel?.17f:Profile==Terrain::Drive?.85f:Profile==Terrain::Active?.53f:.35f;
    const float Shift=Moving<0?0.f:1.9f*FMath::Sin(Progress*UE_PI);
    const float Bias=Moving%2?-Shift:Shift;
    TimeAtLimit=FMath::Max(0.f,TimeAtLimit+H*((FMath::Abs(RollSlope)>36 || FMath::Abs(PitchSlope)>39 || Contacts<2)?1:-2));
    if(TimeAtLimit>.65f && !bTipped){bTipped=true;DisableVehicle(TEXT("Lost lateral support"));}
    const float Bank=bTipped?(RollSlope>0?-84.f:84.f):Bias-FMath::Clamp(RollSlope*Coupling,-27.f,27.f);
    const float Grade=FMath::Clamp(PitchSlope*Coupling,-27.f,27.f)+(Moving<2?-Shift:Shift);
    AttitudeRoll+=FMath::Clamp(4.f*(Bank-AttitudeRoll),bTipped?-52.f:-13.f,bTipped?52.f:13.f)*H;
    AttitudePitch+=FMath::Clamp(4.f*(Grade-AttitudePitch),-13.f,13.f)*H;
}


bool AOdysseySpider::SampleGround(FHitResult& Hit,double& Gap) const
{
    if(!bPrimed)return Super::SampleGround(Hit,Gap);
    Hit.ImpactNormal=FVector::UpVector;
    Gap=GetActorLocation().Z-SupportZ;
    return Contacts>=2 || bTipped;
}
void AOdysseySpider::ComputeForces(float H,const FOdysseyVehicleControls& C,FOdysseyVehicleForces& Out)
{
    if(!bPrimed){Super::ComputeForces(H,C,Out);return;}
    const float Speed=Velocity.Size2D()*.01;
    NextProbe-=H;
    if(NextProbe<=0)
    {
        Scan(C.Forward);
        NextProbe=(IsOccupied() || GetControlAuthority()==EOdysseyControlAuthority::Autopilot)?(Speed>.25f?.012f:.032f):.23f;
    }
    if(Moving<0)
        for(auto& L:Legs)L.Offset=FMath::Max(0.,L.Offset-85.*Speed*H);
    Reposition(H);
    Support(H);
    auto Input=C;
    const bool Lock=bDoor || Door>0 || bTipped;
    if(Lock)bParkingBrake=true;
    const float Limit=Profile==Terrain::Drive?14.f:Profile==Terrain::Active?5.f:
        Profile==Terrain::Crawl?1.15f:.69f;
    Definition->MaxSpeedMs=SteeringMode==Steering::Crab?FMath::Min(3.f,Limit):Limit;
    Definition->LateralGrip=Profile==Terrain::Drive?7.9f:11.2f;
    if(Lock || Moving>=0 || bBlocked || Speed>Definition->MaxSpeedMs+.13f)
    {
        Input.Forward=0;
        Input.Brake=1;
        Input.Steer=0;
    }
    if(Profile==Terrain::Step || Profile==Terrain::Bridge)Input.Steer*=.42f;
    Super::ComputeForces(H,Input,Out);
    if(SteeringMode==Steering::Crab)
    {
        AngularVelocity.Z=0;
        const float Along=FVector::DotProduct(Velocity,GetActorForwardVector())*.01;
        Out.ForceN+=GetActorRightVector()*Along*FMath::Tan(FMath::DegreesToRadians(SteeringAngleDeg()))*Definition->LateralGrip*TotalMassKg();
    }
    else if(SteeringMode==Steering::Four)AngularVelocity.Z*=1.48;
    Throttle=FMath::Abs(Input.Forward);
}
void AOdysseySpider::PostIntegrate(float H)
{
    if(bPrimed)SetActorRotation(FRotator(AttitudePitch,GetActorRotation().Yaw,AttitudeRoll));
}
float AOdysseySpider::FuelBurnPerSecond() const
{
    return Super::FuelBurnPerSecond()*(Moving>=0?2.7f:Profile==Terrain::Drive?1.f:Profile==Terrain::Active?1.24f:1.62f);
}

// Inverse kinematics in the shoulder's vertical plane. Retain the plane's
// transverse axis through vertical, including when a link folds over center.
void AOdysseySpider::Pose(int I,float Dt)
{
    auto& L=Legs[I];
    const double S=I%2?1.:-1.;
    const FVector Shoulder(I<2?119.:-119.,146*S,45);
    FVector W=AtWheel(I);
    W.Z=L.Ground+L.Radius;
    const FVector Fork(0,-64.2*S,21.6);
    const FVector Ray=GetActorTransform().InverseTransformPosition(W)+Fork-Shoulder;
    const double D=FMath::Clamp(Ray.Size(),96.,252.);
    const FVector Tip=Shoulder+Ray.GetSafeNormal()*D;
    L.bLimited=FMath::Abs(Ray.Size()-D)>.1;
    L.Hub=Tip-Fork;
    L.Extension=D;
    L.Bend=FMath::RadiansToDegrees(FMath::Acos((132.*132+142.*142-D*D)/(2.*132*142)));
    const FVector Plane=Ray.GetSafeNormal2D();
    const double Angle=FMath::Acos((D*D+132.*132-142.*142)/(2.*132*D))+FMath::Atan2(Ray.Z,Ray.Size2D());
    L.Sweep=FMath::RadiansToDegrees(Angle);
    L.Knee=Shoulder+132.*(Plane*FMath::Cos(Angle)+FVector::UpVector*FMath::Sin(Angle));
    const FVector Axis=FVector::CrossProduct(FVector::UpVector,Plane);
    auto Basis=[Axis](const FVector& V){return FRotationMatrix::MakeFromXY(V,Axis).ToQuat();};
    const FQuat U=Basis(L.Knee-Shoulder),V=Basis(Tip-L.Knee);
    const FVector Ram=Shoulder+U.RotateVector(FVector(11.5,0,-22.8));
    const FVector End=L.Knee+V.RotateVector(FVector(39.7,0,-22.8));
    L.Stroke=FVector::Dist(Ram,End)-68.9;
    const float Rear=SteeringMode==Steering::Normal?0.f:SteeringMode==Steering::Four?-.48f:1.f;
    L.Yaw=FMath::FInterpConstantTo(L.Yaw,(I<2?1.f:Rear)*SteeringAngleDeg(),Dt,98.f);
    const FQuat Yaw=FRotator(0,L.Yaw,0).Quaternion();
    const FQuat Mirror=FRotator(0,S<0?180:0,0).Quaternion();
    L.bContact=Moving!=I && !L.bLimited && !bTipped;
    if(L.bContact)
    {
        const double Along=FVector::DotProduct(Velocity,GetActorQuat().RotateVector(Yaw.GetForwardVector()));
        const double Speed=Along-FMath::Min(L.Offset*60.,FMath::Abs(Along)*.85);
        L.Spin=FMath::Fmod(L.Spin+Speed*Dt/77.,UE_TWO_PI);
    }
    L.Load=L.bContact?FMath::Clamp(.25f+.0013f*float(L.Hub.Z+Ride-77.)-.002f*float(S)*RollSlope,.06f,.48f):0.f;
    auto Place=[this,I](const TCHAR* Name,const FVector& At,const FQuat& Q)
    {
        Parts.FindChecked(Spider::Key(Name,I))->SetRelativeLocationAndRotation(At,Q);
    };
    Place(TEXT("Upper"),Shoulder,U);
    Place(TEXT("Lower"),L.Knee,V);
    Place(TEXT("Barrel"),Ram,Basis(End-Ram));
    Place(TEXT("Rod"),End,Basis(Ram-End));
    Place(TEXT("Knuckle"),L.Hub,Mirror);
    Place(TEXT("Wheel"),L.Hub,Yaw*FQuat(FVector::RightVector,L.Spin)*Mirror);
    WheelsProxy[I]->SetRelativeLocationAndRotation(L.Hub,Yaw);
    LinkBoxes[2*I]->SetRelativeLocationAndRotation((Shoulder+L.Knee)*.5,U);
    LinkBoxes[2*I+1]->SetRelativeLocationAndRotation((L.Knee+Tip)*.5,V);
}
void AOdysseySpider::UpdateVisuals(float Dt)
{
    if(!Leaf || !Tread || Lamps.Num()!=12)return;
    if(Door!=(bDoor?1.f:0.f))
    {
        Door=FMath::FInterpConstantTo(Door,bDoor?1.f:0.f,Dt,.83f);
        const FQuat Hinge(FVector::ForwardVector,FMath::DegreesToRadians(-88.f)*FMath::SmoothStep(0.f,1.f,Door));
        for(FName Part:{FName(TEXT("Port")),FName(TEXT("PortGlass"))})Parts.FindChecked(Part)->SetRelativeRotation(Hinge);
        Leaf->SetCollisionEnabled(Door>=.999f?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryOnly);
        const FVector Board(-1.4,-96.-78.*FMath::SmoothStep(.18f,.91f,Door),-40.7);
        Parts.FindChecked(TEXT("Board"))->SetRelativeLocation(Board);
        Tread->SetRelativeLocation(Board+FVector(0,0,2.1));
    }
    const FQuat Grip(FVector(1,0,1).GetSafeNormal(),UE_DOUBLE_PI);
    Parts.FindChecked(TEXT("RotationStick"))->SetRelativeRotation(FRotator(-8.f*Applied.Brake,0,11.f*Applied.Steer).Quaternion()*Grip);
    Parts.FindChecked(TEXT("Throttle"))->SetRelativeRotation(FRotator(-13.f*Applied.Forward,0,0).Quaternion()*Grip);
    for(int I=0;I<Lamps.Num();++I)
        Lamps[I]->SetVisibility(I==7?Door>.01f:I==6?(bLights || bDoor):bLights || (I>=8 && IsOccupied() && Profile>=Terrain::Crawl));
    if(!IsOccupied() && GetControlAuthority()!=EOdysseyControlAuthority::Autopilot && !bDoor && Door==0 && Dt>0 && Contacts==4 && FMath::Abs(GetActorLocation().Z-SupportZ)<.1 &&
       FMath::Abs(VerticalRate)<.1 && !bTipped)return;
    int Count=0;
    float Sum=0;
    for(int I=0;I<4;++I)
    {
        Pose(I,Dt);
        if(Legs[I].bContact)++Count;
        Sum+=Legs[I].Load;
    }
    Contacts=Count;
    if(Sum>0)for(auto& Leg:Legs)Leg.Load/=Sum;
}
void AOdysseySpider::AddHUDLines(FOdysseyHUDData& Out) const
{
    Out.Lines.Add(FString::Printf(TEXT("%s    %s    %s"),bParkingBrake?TEXT("PARK"):bReverse?TEXT("REV"):TEXT("FWD"),
        GetDamageEvents()?TEXT("CHECK SYSTEMS"):TEXT("SYS OK"),bLights?TEXT("LIGHTS"):TEXT("AUTO LIGHT")));
    const TCHAR* Names[]={TEXT("DRIVE"),TEXT("ACTIVE"),TEXT("CRAWL"),TEXT("STEP"),TEXT("BRIDGE")};
    const TCHAR* Steer[]={TEXT("FRONT"),TEXT("4WS"),TEXT("CRAB")};
    Out.Lines.Add(FString::Printf(TEXT("%s   %s   %s"),Names[int(Profile)],Steer[int(SteeringMode)],bLevel?TEXT("LEVEL"):TEXT("FREE")));
    Out.Lines.Add(FString::Printf(TEXT("CLEAR %.2f m   GRADE %+.1f   BANK %+.1f"),ClearanceCm*.01,PitchSlope,RollSlope));
    Out.Lines.Add(FString::Printf(TEXT("CABIN   P %+.1f   R %+.1f    %d / 4"),AttitudePitch,AttitudeRoll,Contacts));
    if(Moving>=0)
    {
        const TCHAR* Corner[]={TEXT("FL"),TEXT("FR"),TEXT("RL"),TEXT("RR")};
        Out.Lines.Add(FString::Printf(TEXT("%s    %s    %02d%%"),Corner[Moving],Progress<.3?TEXT("LIFT"):Progress<.74?TEXT("REACH"):TEXT("LOAD"),FMath::RoundToInt(Progress*100)));
    }
    else if(bBlocked)Out.Lines.Add(TEXT("HOLD   /   CHECK LANDING"));
    else if(bDoor && !CanUseDoor())Out.Lines.Add(TEXT("KNEELING   /   WAIT"));
    else if(bDoor || Door>0)Out.Lines.Add(bDoor?TEXT("PORT OPEN   /   EXIT"):TEXT("SECURING PORT"));
    else if(CanUseDoor())Out.Lines.Add(TEXT("USE   /   OPEN PORT"));
}
