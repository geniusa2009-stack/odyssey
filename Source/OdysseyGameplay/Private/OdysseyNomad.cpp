#include "OdysseyNomad.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyVehicleDefinition.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyDrone.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
struct FNomadPiece { const TCHAR* Key; const TCHAR* Asset; bool bExplorer; FVector Position; int32 Yaw; };
struct FNomadBox { const TCHAR* Key; FVector Center; FVector Size; };
#include "NomadLayout.inl"
#include "NomadG2Layout.inl"
#include "NomadG3Layout.inl"
#include "NomadG4Layout.inl"
FName Indexed(const TCHAR* Stem,int32 I) {return FName(*FString::Printf(TEXT("%s%d"),Stem,I));}
bool Block(FText& Reason,const TCHAR* What) {Reason=FText::FromString(What);return false;}
}

AOdysseyNomad::AOdysseyNomad()
{
    Definition->DisplayName=FText::FromString(TEXT("ODYSSEY NOMAD  /  G1"));
    Definition->MassKg=5250;
    Definition->MaxThrustN=12200;
    Definition->AccelerationMs2=2.18f;
    Definition->BrakeDecelMs2=4.75f;
    Definition->MaxSpeedMs=12.5f;
    Definition->MaxExitSpeedMs=.25f;
    Definition->RideHeightCm=79;
    Definition->WheelBaseM=4.2f;
    Definition->MaxSteerDeg=28;
    Definition->LateralGrip=6.7f;
    RouteSpeedMs=4;
    Hull->SetBoxExtent(FVector(302,144,34));
    // Only the lower hull sweeps against terrain. The crew walk on separate pressure-deck proxies.
    Hull->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    SeatOffset=FVector(124,-76,77);
    BoardingOffset=FVector(70,-35,119);
    BoardingRange=112;
    PayloadInterface=CreateDefaultSubobject<USceneComponent>(TEXT("MissionRails"));
    PayloadInterface->SetupAttachment(Visual);
    PayloadInterface->SetRelativeLocation(FVector(-284.8,0,76.1));
    auto& Cameras=Definition->CameraProfiles;
    Cameras=UOdysseyVehicleDefinition::DefaultCameraProfiles(EOdysseyControlContext::Rover);
    Cameras[0].ArmLength=1060; Cameras[0].PivotOffset=FVector(0,0,186);
    Cameras[1].PivotOffset=FVector(126,-76,156); Cameras[1].FOV=94;
    Cameras[1].PitchMin=-64;
    Cameras[2].ArmLength=1090; Cameras[2].PivotOffset.Z=94;
    auto Passenger=Cameras[1];
    Passenger.Id=TEXT("passenger"); Passenger.DisplayName=FText::FromString(TEXT("MISSION SEAT"));
    Passenger.PivotOffset.Y=76;
    Cameras.Add(Passenger);
    auto Inspection=Passenger;
    Inspection.Id=TEXT("wheel"); Inspection.Kind=EOdysseyCameraKind::RocketExternal;
    Inspection.DisplayName=FText::FromString(TEXT("SUSPENSION"));
    Inspection.PivotOffset=FVector(315,-284,21); Inspection.FOV=81;
    Cameras.Add(Inspection);
    // The rover defaults already provide the cinematic orbit and the sensor-only motion view.
    Cameras.RemoveAll([](const FOdysseyCameraProfile& P){return P.Id==TEXT("free");});
    for (auto& Cam:Cameras)
        if (Cam.Kind==EOdysseyCameraKind::MobileMotion)
        {
            Cam.ArmLength=Cameras[0].ArmLength;
            Cam.PivotOffset=Cameras[0].PivotOffset;
        }
    Cameras.Swap(0,1);
}

int32 AOdysseyNomad::GenerationFor(const UWorld* World)
{
    int32 Generation=4;
    if (World)
        if (const TCHAR* Value=World->URL.GetOption(TEXT("NomadGeneration="),nullptr))
            Generation=FCString::Atoi(Value);
    FParse::Value(FCommandLine::Get(),TEXT("NomadGeneration="),Generation);
    return FMath::Clamp(Generation,1,4);
}

int32 AOdysseyNomad::ExpectedModules() const
{
    if (bFlagship) return UE_ARRAY_COUNT(NomadG4Pieces);
    if (bAdvanced) return UE_ARRAY_COUNT(NomadG3Pieces);
    return bSecond ? UE_ARRAY_COUNT(NomadG2Pieces) : UE_ARRAY_COUNT(NomadPieces);
}

void AOdysseyNomad::BeginPlay()
{
    const int32 Generation=GenerationFor(GetWorld());
    bSecond=Generation>=2; // Mission-seat capability shared by G2 and its derivative.
    bAdvanced=Generation>=3;
    bFlagship=Generation==4;
    if (bSecond)
    {
        Definition->DisplayName=FText::FromString(FString::Printf(TEXT("ODYSSEY NOMAD  /  G%d"),Generation));
        for (auto& Camera:Definition->CameraProfiles)
        {
            if (Camera.Id==TEXT("wheel")) Camera.PivotOffset=bAdvanced?FVector(315,-273,11):FVector(321,-265,17);
            if (Camera.Id==TEXT("chase")) Camera.PivotOffset.Z=bAdvanced?170:176;
            if (Camera.Kind==EOdysseyCameraKind::VehicleCockpit) Camera.FOV=bFlagship?94:97;
            if (bFlagship)
            {
                if (Camera.Id==TEXT("wheel")) Camera.PivotOffset=FVector(325,-281,6);
                if (Camera.Id==TEXT("chase")) Camera.PivotOffset.Z=183;
                if (Camera.Kind==EOdysseyCameraKind::Cinematic)
                {
                    Camera.ArmLength=1215;
                    Camera.PivotOffset=FVector(0,0,91);
                    Camera.FOV=49;
                }
            }
        }
    }
    Super::BeginPlay();
    const FNomadPiece* Layout=bFlagship ? NomadG4Pieces : bAdvanced ? NomadG3Pieces : bSecond ? NomadG2Pieces : NomadPieces;
    for (int32 I=0;I<ExpectedModules();++I)
    {
        const auto& P=Layout[I];
        FString Asset=P.Asset;
        const bool bOriginal=!bSecond || Asset.RemoveFromStart(TEXT("G1_"));
        const bool bG3Part=bFlagship && Asset.RemoveFromStart(TEXT("G3_"));
        const TCHAR* Prefix=P.bExplorer ? TEXT("/Game/Vehicles/Explorer/Modules/SM_") :
            bOriginal ? TEXT("/Game/Vehicles/Nomad/Modules/SM_NM_") :
            bFlagship && !bG3Part ? TEXT("/Game/Vehicles/Nomad/G4/Modules/SM_NM4_") :
            bAdvanced ? TEXT("/Game/Vehicles/Nomad/G3/Modules/SM_NM3_") : TEXT("/Game/Vehicles/Nomad/G2/Modules/SM_NM2_");
        const FString Path=FString(Prefix)+Asset;
        UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if (!ensureMsgf(Mesh,TEXT("Missing %s"),*Path)) continue;
        const FName Key(P.Key);
        auto* M=NewObject<UStaticMeshComponent>(this,Key);
        const bool bPayload=Key==TEXT("Science");
        M->SetupAttachment(bPayload?PayloadInterface.Get():Visual.Get());
        M->SetStaticMesh(Mesh);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCanEverAffectNavigation(false);
        // Explorer loads in the launch frame. Rotate its local X to vertical and Z to forward.
        M->SetRelativeLocationAndRotation(bPayload?FVector::ZeroVector:P.Position,
            P.bExplorer ? FQuat(FVector(1,0,1).GetSafeNormal(),UE_DOUBLE_PI) : FRotator(0,P.Yaw,0).Quaternion());
        if (Key==TEXT("Lab") || Key==TEXT("FlightDeck") || Key==TEXT("PassengerDisplay") ||
            Key==TEXT("NavigationDisplay") || Key==TEXT("SystemsDisplay")) M->SetCullDistance(bAdvanced?1450.f:2100.f);
        M->RegisterComponent();
        Parts.Add(Key,M);
    }
    if (Parts.Num()!=ExpectedModules()) {DisableVehicle(TEXT("Missing NOMAD modules"));return;}
    ScienceModule=Parts.FindChecked(TEXT("Science"))->GetStaticMesh();
    MakeCabin();
    auto Lamp=[this](FVector Loc,FRotator Aim,float Intensity,float Distance,float Cone,FLinearColor Color)
    {
        ULocalLightComponent* Light;
        if (Cone>0)
        {
            auto* Spot=NewObject<USpotLightComponent>(this);
            Spot->SetOuterConeAngle(Cone); Spot->SetInnerConeAngle(Cone*.48f);
            Light=Spot;
        }
        else Light=NewObject<UPointLightComponent>(this);
        Light->SetupAttachment(Visual);
        Light->SetRelativeLocationAndRotation(Loc,Aim);
        Light->SetCastShadows(false);Light->SetAttenuationRadius(Distance);
        Light->SetIntensity(Intensity);Light->SetLightColor(Color);
        Light->SetVisibility(false);Light->RegisterComponent();Lamps.Add(Light);
    };
    for (int32 Side:{-1,1})
    {
        Lamp({bFlagship?327.:bAdvanced?316.:317.,Side*(bFlagship?183.:bAdvanced?158.:168.),bFlagship?50.:bAdvanced?45.:46.},{-9.,Side*5.,0},47000,3270,29,{.8f,.93f,1.f});
        Lamp({-46.,Side*158.,233.},{-54.,Side*90.,0},3800,710,51,{1.f,.89f,.74f});
        Lamp({bFlagship?-327.:-309.,Side*(bFlagship?183.:173.),bFlagship?50.:45.},{-14.,180.+Side*15.,0},5800,1010,44,{.89f,.94f,1.f});
        Lamp({bFlagship?-215.:bAdvanced?-211.: -221.,Side*(bFlagship?117.:bAdvanced?104.:109.),bFlagship?262.:bAdvanced?252.:(bSecond?258.:268.)},{0,0,0},680,225,0,{1.f,.20f,.022f});
    }
    Lamp({26.,0,216.},{0,0,0},790,242,0,{.83f,.93f,1.f});
    if (bSecond) Lamp({-43.,-162.,6.},{-34.,-90.,0},960,207,43,{1.f,.90f,.76f});
    if (bAdvanced) Lamp({-321.,0,216.},{-29.,180.,0},1500,265,44,{.85f,.97f,1.f});
    UpdateVisuals(0);
}

void AOdysseyNomad::MakeCabin()
{
    auto Collider=[this](FVector Center,FVector Full)
    {
        auto* C=NewObject<UBoxComponent>(this);
        C->SetupAttachment(Visual);
        C->SetBoxExtent(Full*.5);
        C->SetRelativeLocation(Center);
        C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        C->SetCollisionObjectType(ECC_WorldDynamic);
        C->SetCollisionResponseToAllChannels(ECR_Ignore);
        C->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        C->SetCanEverAffectNavigation(false);
        C->CanCharacterStepUpOn=ECB_Yes;
        C->RegisterComponent();
        return C;
    };
    for (const auto& B:NomadBoxes)
    {
        auto* C=Collider(B.Center,B.Size);
        if (FName(B.Key)==TEXT("PortHatch")) Leaf=C;
        if (FString(B.Key).StartsWith(TEXT("Tread"))) Steps.Add(C);
    }
    for (int32 I=0;I<4;++I)
        TyreContact.Add(Collider(FVector(I<2?210:-210,I%2?173:-173,0),FVector(139,55,144)));
    if (bAdvanced)
    {
        // Front pressure bulkhead and dock. Preserve the cross-aisle and moving pad.
        Collider(FVector(bFlagship?292.:286.,0,54),FVector(bFlagship?49.:40.,218,105));
        Collider(FVector(-302,0,79),FVector(48,214,136));
    }
    // The existing drone samples ECC_Visibility for both home height and ground contact.
    // Register a single pad face on the moving pallet for its motor startup and return.
    auto* Pad=NewObject<UBoxComponent>(this,TEXT("SurveyPad"));
    Pad->SetupAttachment(Parts.FindChecked(TEXT("Tray")).Get());
    Pad->SetBoxExtent(FVector(27.2,86.75,2.4));
    Pad->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Pad->SetCollisionResponseToAllChannels(ECR_Ignore);
    Pad->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Pad->SetCanEverAffectNavigation(false);
    Pad->RegisterComponent();
    auto Panel=[this](FName Id,FVector Center)
    {
        FActorSpawnParameters P;P.Owner=this;
        P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* A=GetWorld()->SpawnActor<AOdysseyNomadPanel>(GetActorTransform().TransformPosition(Center),GetActorRotation(),P);
        if (!A) return;
        A->Station=Id;
        A->AttachToComponent(Hull,FAttachmentTransformRules::KeepWorldTransform);
    };
    if (bSecond) Panel(TEXT("Passenger"),FVector(82,73,103));
    Panel(TEXT("Port"),FVector(32,-171,80));
    Panel(TEXT("Inside"),FVector(32,-112,94));
    Panel(TEXT("Lights"),FVector(-54,122,155));
    Panel(TEXT("Survey"),FVector(-335,-83,116));
}

bool AOdysseyNomad::InSweep(const AActor* User) const
{
    if (!User) return false;
    const FVector Pos=GetActorTransform().InverseTransformPosition(User->GetActorLocation());
    return FMath::Abs(Pos.X+43)<93 && Pos.Y< -106 && Pos.Y> -386 && Pos.Z<258;
}
bool AOdysseyNomad::AccessAllowed(FName Key,const AActor* User,FText& Reason) const
{
    if (!User || IsOccupied() || GetSpeedMs()>.15 || !bParkingBrake) return Block(Reason,TEXT("Park first"));
    if (Key==TEXT("Survey"))
    {
        if (Bay>0 && Bay<1) return Block(Reason,TEXT("Survey pallet moving"));
        if (bBay && SurveyDrone.IsValid())
        {
            const FVector Position=GetActorTransform().InverseTransformPosition(SurveyDrone->GetActorLocation());
            if (FMath::Abs(Position.X+418)<86 && FMath::Abs(Position.Y)<145 && FMath::Abs(Position.Z-186.6)<43 &&
                (SurveyDrone->GetController() || SurveyDrone->GetSpeedMs()>.1 || SurveyDrone->GetContact()==EOdysseyContactState::Airborne))
                return Block(Reason,TEXT("Clear drone from pallet"));
        }
        return true;
    }
    if (Key==TEXT("Lights")) return true;
    if (Key==TEXT("Passenger"))
    {
        const FVector Position=GetActorTransform().InverseTransformPosition(User->GetActorLocation());
        return (bSecond && Position.X>=-13 && Position.X<=170 && FMath::Abs(Position.Y)<=48 &&
            FMath::Abs(Position.Z-113)<=24) || Block(Reason,TEXT("Approach mission seat from aisle"));
    }
    if (Hatch>0 && Hatch<1) return Block(Reason,TEXT("Hatch moving"));
    if (InSweep(User)) return Block(Reason,TEXT("Stand clear of steps"));
    return true;
}
bool AOdysseyNomad::UsePanel(FName Key,AActor* User)
{
    FText Reason;
    if (!AccessAllowed(Key,User,Reason)) return false;
    if (Key==TEXT("Passenger"))
    {
        auto* Manager=UOdysseyPossessionManager::FindFor(User);
        if (!Manager || bPassenger) return false;
        SelectStation(true);
        if (Manager->EnterVehicle(this,Reason)) return true;
        ResetStation();
        return false;
    }
    if (Key==TEXT("Lights")) bCabin=!bCabin;
    else if (Key==TEXT("Survey"))
    {
        if (!bBay) bBay=true;
        else if (SurveyDrone.IsValid())
        {
            // A returned unit is packed away. A remote unit away from the pad stays in the world.
            const FVector Local=GetActorTransform().InverseTransformPosition(SurveyDrone->GetActorLocation());
            if (FMath::Abs(Local.X+418)<30 && FMath::Abs(Local.Y)<87 && FMath::Abs(Local.Z-186.6)<6)
            {
                SurveyDrone->Destroy();
                SurveyDrone.Reset();
            }
            bBay=false;
        }
        else
        {
            // Deploy the existing inspection drone from the extended pallet.
            auto* Manager=UOdysseyPossessionManager::FindFor(User);
            if (!Manager) return false;
            const FVector Pad=GetActorTransform().TransformPosition(FVector(-418,0,186.6));
            auto* Drone=GetWorld()->SpawnActor<AOdysseyDrone>(Pad,GetActorRotation());
            if (!Drone) return false;
            SurveyDrone=Drone;
            if (!Manager->PossessRemote(Drone,Reason)) { Drone->Destroy();return false; }
            if (!Drone->IsEngineRunning()) Drone->StartEngine(Reason);
        }
    }
    else bHatch=!bHatch;
    FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Door,1.f);
    return true;
}
FText AOdysseyNomad::PanelLabel(FName Key) const
{
    if (Key==TEXT("Survey")) return FText::FromString(!bBay?TEXT("Extend drone bay"):SurveyDrone.IsValid()?TEXT("Retract tray"):TEXT("Deploy survey drone"));
    if (Key==TEXT("Passenger")) return FText::FromString(TEXT("Sit in mission seat"));
    if (Key==TEXT("Lights")) return FText::FromString(TEXT("Cabin lighting"));
    return FText::FromString(bHatch?TEXT("Seal NOMAD"):TEXT("Open NOMAD"));
}
bool AOdysseyNomadPanel::CanInteract(const AActor* User,FText& Reason) const
{
    auto* N=Cast<AOdysseyNomad>(GetOwner());
    return N && N->AccessAllowed(Station,User,Reason);
}
bool AOdysseyNomadPanel::BeginInteract(AActor* User)
{
    auto* N=Cast<AOdysseyNomad>(GetOwner());
    return N && N->UsePanel(Station,User);
}
FText AOdysseyNomadPanel::GetInteractionName() const
{
    auto* N=Cast<AOdysseyNomad>(GetOwner());
    return N?N->PanelLabel(Station):FText::GetEmpty();
}
FText AOdysseyNomadPanel::GetInteractionPrompt(const AActor* User) const
{
    FText Why;
    return CanInteract(User,Why)?GetInteractionName():Why;
}

void AOdysseyNomad::SelectStation(bool bMission)
{
    bPassenger=bMission;
    if (bFlagship)
    {
        bExpedition=bAutoLift=false;
        SpeedLimitMs=LevelTrim=0;
    }
    SeatOffset.Y=bMission?76.:-76.;
    BoardingOffset.Y=bMission?35.:-35.;
    // The occupied camera always owns first-person head hiding. The auxiliary view looks across.
    for (auto& Camera:Definition->CameraProfiles)
    {
        if (Camera.Id==TEXT("cockpit")) Camera.PivotOffset.Y=SeatOffset.Y;
        if (Camera.Id==TEXT("passenger")) Camera.PivotOffset.Y=-SeatOffset.Y;
    }
}

void AOdysseyNomad::ResetStation()
{
    if (bPassenger)
    {
        bInspectPayload=false;
        SelectStation(false);
    }
}

void AOdysseyNomad::HandleControlFrame(const FOdysseyControlFrame& Frame,float Dt)
{
    if (!bPassenger) Super::HandleControlFrame(Frame,Dt);
}

bool AOdysseyNomad::CanPossess(const AController* By,FText& Why) const
{
    if (!Super::CanPossess(By,Why)) return false;
    if ((bBay || Bay>0) && SurveyDrone.IsValid()) return Block(Why,TEXT("Stow survey pallet before driving"));
    if (!By || !By->GetPawn()) return false;
    const FVector A=GetActorTransform().InverseTransformPosition(By->GetPawn()->GetActorLocation());
    if (A.X< -13 || A.X>170 || FMath::Abs(A.Y)>48 || FMath::Abs(A.Z-113)>24 ||
        FVector::Dist(A,BoardingOffset)>BoardingRange) return Block(Why,TEXT("Enter the cabin and approach the driver's seat"));
    return true;
}
void AOdysseyNomad::OnPossessedByPlayer(AController* By)
{
    bHatch=false;bBay=false;
    Super::OnPossessedByPlayer(By);
}
bool AOdysseyNomad::CanRelease(FText& Out) const
{
    if (!Super::CanRelease(Out)) return false;
    return bParkingBrake || Power==EOdysseyPowerState::Disabled || Block(Out,TEXT("Apply the parking brake"));
}
bool AOdysseyNomad::FindCabinExit(const APawn* HomePawn,FTransform& Out) const
{
    Out=FTransform(FRotator(0,GetActorRotation().Yaw-122,0),GetActorTransform().TransformPosition(FVector(41,0,115)));
    FCollisionQueryParams Q(SCENE_QUERY_STAT(NomadStand),false,HomePawn);
    return !GetWorld()->OverlapBlockingTestByChannel(Out.GetLocation(),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(33,90),Q);
}
FTransform AOdysseyNomad::GetPiecePose(FName Key) const
{
    auto* M=Parts.FindRef(Key).Get();
    return M?M->GetComponentTransform().GetRelativeTransform(GetActorTransform()):FTransform::Identity;
}
FVector AOdysseyNomad::PilotGripWorld(bool bRight) const
{
    if (bPassenger)
        return Visual->GetComponentTransform().TransformPosition(FVector(146.,76.+(bRight?31.5:-31.5),94.5));
    const auto* M=Parts.FindChecked(bRight?TEXT("RotationStick"):TEXT("Throttle")).Get();
    return M->GetComponentTransform().TransformPosition(bRight?FVector(17.4,0,0):FVector(12.8,0,2.8));
}

void AOdysseyNomad::UpdateAccess(float Dt)
{
    const float LastHatch=Hatch,LastBay=Bay;
    if (Hatch>0 && !bHatch)
    {
        auto* PC=GetWorld()->GetFirstPlayerController();
        if (PC && InSweep(PC->GetPawn()) && PC->GetPawn()!=this) bHatch=true;
    }
    Hatch=FMath::FInterpConstantTo(Hatch,bHatch?1.f:0.f,Dt,.59f);
    Bay=FMath::FInterpConstantTo(Bay,bBay?1.f:0.f,Dt,.51f);
    if (LastHatch!=Hatch || Dt==0)
    {
        const FQuat Open(FVector::ForwardVector,-FMath::DegreesToRadians(94.)*FMath::SmoothStep(0.f,.88f,Hatch));
        for (FName Key:{FName("PortHatch"),FName("HatchPane")})
            Parts.FindChecked(Key)->SetRelativeRotation(Open);
        Leaf->SetRelativeLocationAndRotation(FVector(-43,-158.8,228.1)+Open.RotateVector(FVector(0,7.1,-103.8)),Open);
        for (int32 I=0;I<4;++I)
        {
            auto* M=Parts.FindChecked(Indexed(TEXT("Tread"),I)).Get();
            const float Alpha=FMath::SmoothStep(.12f+.07f*I,1.f,Hatch);
            const FVector Top=FVector(-43,-171.-30.5*I,1.-20.*I)+FVector(0,44.+30.5*I,11.+10.8*I)*(1.f-Alpha);
            M->SetRelativeLocation(Top);
            M->SetRelativeScale3D(FVector(1,1,.32+.68*Alpha));
            Steps[I]->SetRelativeLocation(Top-FVector(0,0,4));
            Steps[I]->SetCollisionEnabled(Hatch>=.999f?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
        }
    }
    if (LastBay!=Bay || Dt==0)
    {
        // Roll the cover up beyond the rotor disc before the nested slides extend.
        Parts.FindChecked(TEXT("BayLid"))->SetRelativeRotation(FQuat(FVector::RightVector,FMath::DegreesToRadians(168.)*FMath::SmoothStep(0.f,.5f,Bay)));
        const double Extension=124.*FMath::SmoothStep(.5f,1.f,Bay);
        for (int32 I=0;I<2;++I)
        {
            auto* Stage=Parts.FindChecked(Indexed(TEXT("Slide"),I)).Get();
            Stage->SetRelativeLocation(FVector(-294.-Extension*(I+1)/3.,0,159.3+1.4*I));
            Stage->SetRelativeScale3D(FVector(1,I?.89:.79,.18));
            Stage->SetVisibility(Extension>.01);
        }
        Parts.FindChecked(TEXT("Tray"))->SetRelativeLocation(FVector(-294.-Extension,0,164.2));
    }
}

bool AOdysseyNomad::WheelsSupported() const
{
    return Supported[0] && Supported[1] && Supported[2] && Supported[3];
}

void AOdysseyNomad::UpdateSuspension(float Dt)
{
    const FVector Up=GetActorUpVector();
    const float Speed=GetForwardSpeedMs();
    const float Steering=SteeringAngleDeg();
    SampleTimer-=Dt;
    const bool bTrace=SampleTimer<=0 || Dt==0;
    if (bTrace) SampleTimer=IsOccupied() || FMath::Abs(Speed)>.1f?.033f:.25f;
    RollLoad=FMath::FInterpTo(RollLoad,FMath::Clamp(float(AngularVelocity.Z)*Speed*.015f,-4.5f,4.5f),Dt,4.2f);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(NomadWheel),false,this);
    if (GetOccupant()) Q.AddIgnoredActor(GetOccupant());
    for (int32 I=0;I<4;++I)
    {
        const float S=I%2?1.f:-1.f;
        const float F=I<2?1.f:-1.f;
        const FVector Center(210*F,173*S,0);
        if (bTrace)
        {
            const FVector Hub=GetActorTransform().TransformPosition(Center);
            FHitResult Hit;
            const bool bHit=GetWorld()->LineTraceSingleByChannel(Hit,Hub+Up*42,Hub-Up*116,ECC_Visibility,Q);
            Supported[I]=bHit && Hit.Distance>=105.f && Hit.Distance<=139.5f;
            Travel[I]=bHit?FMath::Clamp(float(121-Hit.Distance),-18.f,15.f):-18.f;
        }
        Stroke[I]=FMath::FInterpTo(Stroke[I],FMath::Clamp(Travel[I]-S*RollLoad,-18.f,15.f),Dt,14.f);
        const float Rise=Stroke[I];
        const float Yaw=bCrab?Steering:F>0?Steering:bFrontOnly?0.f:-Steering*.45f*FMath::Clamp(1.f-FMath::Abs(Speed)*.10f,0.f,1.f);
        const float Azimuth=(S<0?180:0)+Yaw;
        const FVector Actual=Center+FVector(0,0,Rise);
        auto* Rim=Parts.FindChecked(Indexed(TEXT("Wheel"),I)).Get();
        const double VelocityAtWheel=Speed-AngularVelocity.Z*UE_DOUBLE_PI/180*1.73*S;
        SpinRad[I]=FMath::Fmod(SpinRad[I]+S*VelocityAtWheel*Dt/.79,2.*UE_DOUBLE_PI);
        Rim->SetRelativeLocationAndRotation(Actual,FRotator(0,Azimuth,0).Quaternion()*FQuat(FVector::RightVector,SpinRad[I]));
        TyreContact[I]->SetRelativeLocationAndRotation(Actual,FRotator(0,Yaw,0));
        auto* Link=Parts.FindChecked(Indexed(TEXT("Wishbone"),I)).Get();
        Link->SetRelativeRotation(FRotator(0,S<0?180:0,-FMath::RadiansToDegrees(FMath::Atan2(Rise,55.f))));
        auto* Damper=Parts.FindChecked(Indexed(TEXT("Strut"),I)).Get();
        const FVector ToHub(0,S*39.6,Rise-45.);
        Damper->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::RightVector,ToHub.GetSafeNormal()));
        Damper->SetRelativeScale3D(FVector(1,ToHub.Size()/50,1));
    }
}

void AOdysseyNomad::UpdateLights()
{
    if (Lamps.Num()!=(bAdvanced?11:bSecond?10:9)) return;
    const bool bFlash=(bHazards || Fault>=0 || Power==EOdysseyPowerState::Damaged) &&
        FMath::Fmod(GetWorld()->GetTimeSeconds(),1.)<.44;
    for (int32 K:{0,4})
    {
        Lamps[K]->SetVisibility(bLights);
        Lamps[K+1]->SetVisibility(Hatch>.1f || (bLights && bParkingBrake));
        Lamps[K+2]->SetVisibility(bReverse || Bay>.1f);
        Lamps[K+3]->SetVisibility(bFlash);
    }
    if (bSecond) Lamps[9]->SetVisibility(Hatch>(bAdvanced?.57f:.12f));
    if (bAdvanced) Lamps[10]->SetVisibility(Bay>.44f || bInspectPayload);
    Lamps[8]->SetVisibility(bCabin || Hatch>.1f);
}

void AOdysseyNomad::UpdateVisuals(float Dt)
{
    if (Parts.Num()!=ExpectedModules() || !Leaf) return;
    UpdateAccess(Dt);
    UpdateSuspension(Dt);
    UpdateLights();
    const FQuat Basis(FVector(1,0,1).GetSafeNormal(),UE_DOUBLE_PI);
    Parts.FindChecked(TEXT("RotationStick"))->SetRelativeRotation(
        FQuat(FVector::ForwardVector,-SteeringAngleDeg()*.006)*Basis);
    Parts.FindChecked(TEXT("Throttle"))->SetRelativeRotation(
        FQuat(FVector::RightVector,FMath::Clamp(double(Applied.Forward)*.30,-.30,.30))*Basis);
}

void AOdysseyNomad::ComputeForces(float H,const FOdysseyVehicleControls& C,FOdysseyVehicleForces& Out)
{
    FOdysseyVehicleControls Demand=C;
    if (bAdvanced)
    {
        // The existing ground probe and independently animated struts absorb a 30 mm crawl lift.
        if (bFlagship)
        {
            // Feed existing wheel probes into a governor, never add throttle.
            float StrokeMax=0.f;
            for (float Z:Travel) StrokeMax=FMath::Max(StrokeMax,FMath::Abs(Z));
            const float Slope=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(GroundNormal.Z),0.f,1.f)));
            const bool bAssist=bExpedition && !bPassenger && !bParkingBrake && IsEngineRunning() && IsOccupied();
            bAutoLift=bAssist && (Slope>(bAutoLift?1.5f:2.6f) || StrokeMax>(bAutoLift?6.f:9.f));
            if (bAssist)
            {
                const float Severity=FMath::Clamp(FMath::Max(Slope/5.f,StrokeMax/14.f),0.f,1.f);
                SpeedLimitMs=FMath::Lerp(6.6f,3.2f,Severity);
                const float Excess=FMath::Abs(GetForwardSpeedMs())-SpeedLimitMs;
                const bool bOpposing=(bReverse?-FMath::Abs(Demand.Forward):Demand.Forward)*GetForwardSpeedMs()<0;
                if (!bOpposing) Demand.Forward*=FMath::Clamp(-2.f*Excess,0.f,1.f);
                Demand.Brake=FMath::Max(Demand.Brake,FMath::Clamp(Excess*.66f,0.f,.72f));
            }
            else SpeedLimitMs=0;
        }
        const bool bLift=(bCrawl || bAutoLift) && !bPassenger && !bParkingBrake && IsEngineRunning() && IsOccupied();
        const float Prior=Definition->RideHeightCm;
        const float Height=FMath::FInterpConstantTo(Prior,bLift?82.f:79.f,H,6.f);
        Definition->RideHeightCm=Height;
        if (bGrounded && Height<Prior) AddActorWorldOffset(FVector(0,0,Height-Prior),false);
        if (bServiceStop) { Demand.Forward=0; Demand.Brake=1; bParkingBrake=true; }
    }
    if (bPassenger || Hatch>0 || Bay>0 || bHatch || bBay)
    {
        Demand.Forward=0; Demand.Brake=1; bParkingBrake=true;
    }
    if (bCrawl)
    {
        const float Speed=FMath::Abs(GetForwardSpeedMs());
        Demand.Forward*=.55f*FMath::Clamp((2.2f-Speed)*3.f,0.f,1.f);
        Demand.Brake=FMath::Max(Demand.Brake,FMath::Clamp((Speed-2.2f)*.8f,0.f,1.f));
    }
    if (Fault>=0) Demand.Forward*=.46f;
    Super::ComputeForces(H,Demand,Out);
    if (!bGrounded) return;
    const double V=GetForwardSpeedMs();
    if (bCrab)
    {
        AngularVelocity.Z=0;
        const double Lateral=V*FMath::Tan(FMath::DegreesToRadians(SteeringAngleDeg()));
        Out.ForceN+=GetActorRightVector()*Lateral*Definition->LateralGrip*TotalMassKg();
    }
    else
    {
        const float Coupling=.45f*FMath::Clamp(1.f-float(FMath::Abs(V))*.10f,0.f,1.f);
        if (!bFrontOnly) AngularVelocity.Z*=1.f+Coupling;
    }
}
void AOdysseyNomad::PostIntegrate(float H)
{
    if (!bFlagship || !bAutoLift || !bGrounded)
    {
        LevelTrim=0;
        Super::PostIntegrate(H);
        return;
    }
    // Limit compensation to less than 16 mm at either axle. The hull still tracks grade.
    const double Grade=FMath::Acos(FMath::Clamp(GroundNormal.Z,0.,1.));
    const double Weight=FMath::Min(.14,FMath::DegreesToRadians(.42)/FMath::Max(Grade,.0001));
    const FVector Target=FMath::Lerp(GroundNormal,FVector::UpVector,Weight).GetSafeNormal();
    LevelTrim=FMath::RadiansToDegrees(Grade-FMath::Acos(FMath::Clamp(Target.Z,0.,1.)));
    AlignToGround(H,Target,10.f);
}

bool AOdysseyNomad::SetCrab(bool bEnabled)
{
    if (bPassenger || GetSpeedMs()>2.5) return false;
    bCrab=bEnabled;
    return true;
}
void AOdysseyNomad::SetWheelFault(int32 Index)
{
    Fault=(Index>=0 && Index<4)?Index:INDEX_NONE;
    if (Fault>=0) FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Warning);
}
float AOdysseyNomad::ActiveRideHeight() const
{
    return Definition->RideHeightCm;
}

bool AOdysseyNomad::HasLatchedPayload() const
{
    const auto* Module=Parts.FindRef(TEXT("Science")).Get();
    return Module && Module->GetStaticMesh()!=nullptr && Module->GetAttachParent()==PayloadInterface.Get() &&
        Module->GetRelativeLocation().IsNearlyZero(.01f);
}

bool AOdysseyNomad::SetMissionPayload(UStaticMesh* Payload)
{
    if (!bParkingBrake || GetSpeedMs()>.1 || !ScienceModule) return false;
    if (bAdvanced && (bPassenger || Bay>.001f || bBay)) return false;
    auto* Module=Parts.FindChecked(TEXT("Science")).Get();
    UStaticMesh* Previous=Module->GetStaticMesh();
    if (!Module->SetStaticMesh(Payload?Payload:ScienceModule.Get())) return false;
    if (!bAdvanced || HasLatchedPayload()) return true;
    Module->SetStaticMesh(Previous);
    return false;
}
bool AOdysseyNomad::NavigateTo(FVector Destination)
{
    if (bPassenger || Hatch>0 || Bay>0 || !IsEngineRunning()) return false;
    if (bFlagship && (bHatch || bBay || bServiceStop || !IsOccupied() || Destination.ContainsNaN())) return false;
    bCrab=bReverse=false;
    SetAutopilotRoute({Destination});
    if (!SetControlMode(EOdysseyControlAuthority::Autopilot)) return false;
    if (bFlagship)
    {
        bHomeRoute=Destination.Equals(HomeLocation,1.);
        if (!bHomeRoute) {SurveyPoint=Destination;bHasSurveyPoint=true;}
    }
    bParkingBrake=false;
    return true;
}
bool AOdysseyNomad::ReturnToBase(){return NavigateTo(HomeLocation);}
bool AOdysseyNomad::UseAdvancedKey(const FVector& Hit)
{
    const bool bRouteKeys=bFlagship && !bPassenger && FMath::Abs(Hit.Z-102.3)<3.6;
    if (!bRouteKeys && FMath::Abs(Hit.Z-91.7)>4.) return false;
    const double X0=bPassenger?56.5:-27.3;
    const int32 Slot=FMath::RoundToInt((Hit.Y-X0)/9.8);
    if (Slot<0 || Slot>2 || FMath::Abs(Hit.Y-X0-9.8*Slot)>4.2) return false;
    if (bRouteKeys)
    {
        if (!IsEngineRunning() || bServiceStop) return false;
        if (Slot==0) {bExpedition=!bExpedition;return true;}
        if (Slot==1) return ReturnToBase();
        return bHasSurveyPoint && NavigateTo(SurveyPoint);
    }
    if (bPassenger)
    {
        // Only prepare the landing deck. Remote possession still requires the rear station.
        if (Slot==0 && bParkingBrake && GetSpeedMs()<.1 && !SurveyDrone.IsValid())
        {
            bBay=!bBay;
            FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Door,1.f);
        }
        if (Slot==1) bInspectPayload=!bInspectPayload;
        if (Slot==2) CabinLights(!bCabin);
        return true;
    }
    if (Slot==0) bMonitorLink=!bMonitorLink;
    if (Slot==1)
    {
        bExpedition=false;
        SetControlMode(EOdysseyControlAuthority::Manual);
    }
    if (Slot==2 && GetSpeedMs()<2.5f) {bCrab=false;bFrontOnly=!bFrontOnly;}
    return true;
}

bool AOdysseyNomad::HandleAction(EOdysseyControlAction Action)
{
    if (bPassenger && Action!=EOdysseyControlAction::LightsToggle && Action!=EOdysseyControlAction::Interact &&
        Action!=EOdysseyControlAction::SystemsToggle) return false;
    if (bAdvanced && bServiceStop && Action==EOdysseyControlAction::ParkingBrakeToggle)
    {
        if (GetSpeedMs()>.12f) return false;
        bServiceStop=false;
    }
    switch(Action)
    {
    case EOdysseyControlAction::Interact:
    {
        // Match the six physical key centres in FlightDeck. The shared input router also
        // offers direct bindings so a driver needn't take their eyes off the path.
        if (const APlayerController* PC=Cast<APlayerController>(GetController()))
        {
            FVector View;FRotator Look;
            PC->GetPlayerViewPoint(View,Look);
            const FVector Eye=GetActorTransform().InverseTransformPosition(View);
            const FVector Dir=GetActorTransform().InverseTransformVectorNoScale(Look.Vector());
            if (bAdvanced && FVector::DistSquared(Eye,FVector(126,bPassenger?76:-76,156))<400 && Dir.X>.3)
            {
                const FVector Hit=Eye+Dir*((178.65-Eye.X)/Dir.X);
                if (UseAdvancedKey(Hit)) return true;
                if (bFlagship && !bPassenger && FMath::Abs(Hit.Z-102.3)<3.6 && Hit.Y>-32. && Hit.Y<-3.) return false;
            }
            if (!bPassenger && FVector::DistSquared(Eye,FVector(126,-76,156))<400 && Dir.X>.3)
            {
                const FVector Hit=Eye+Dir*((178.65-Eye.X)/Dir.X);
                const int32 Key=FMath::RoundToInt((Hit.Y+97.4)/11.1);
                using ActionType=EOdysseyControlAction;
                constexpr ActionType Keys[]={ActionType::EngineToggle,ActionType::ParkingBrakeToggle,
                    ActionType::ReverseToggle,ActionType::ModeCycle,ActionType::LightsToggle,ActionType::SystemsToggle};
                if (Key>=0 && Key<UE_ARRAY_COUNT(Keys) && FMath::Abs(Hit.Z-92.1)<4.0 && FMath::Abs(Hit.Y+97.4-11.1*Key)<4.6)
                {
                    if (bAdvanced && Key==5)
                    {
                        SetControlMode(EOdysseyControlAuthority::Manual);
                        bExpedition=false;
                        bServiceStop=bParkingBrake=bHazards=true;
                        return true;
                    }
                    return HandleAction(Keys[Key]);
                }
            }
        }
        CabinLights(!bCabin);
        return true;
    }
    case EOdysseyControlAction::ModeCycle: bCrawl=!bCrawl;return true;
    case EOdysseyControlAction::StabilizeToggle: return SetCrab(!bCrab);
    case EOdysseyControlAction::ReturnToOrigin: return ReturnToBase();
    case EOdysseyControlAction::SystemsToggle: HazardLights(!bHazards);return true;
    case EOdysseyControlAction::ReverseToggle: if (GetSpeedMs()>.35) return false; break;
    default:break;
    }
    return Super::HandleAction(Action);
}
void AOdysseyNomad::AddHUDLines(FOdysseyHUDData& Out) const
{
    Super::AddHUDLines(Out);
    if (!bFlagship && bPassenger) Out.Lines.Add(TEXT("MISSION SEAT  /  PARKED"));
    if (bFlagship)
    {
        // Preserve rover warnings and structured telemetry. Keep this bank to four
        // lines on the driver display, leaving mission details on the other station.
        Out.Lines.Reset();
        if (bPassenger)
        {
            Out.Lines.Add(TEXT("MISSION SEAT  /  PARKED"));
            Out.Lines.Add(HasLatchedPayload()?TEXT("PAYLOAD LOCKED"):TEXT("CHECK PAYLOAD"));
            Out.Lines.Add(SurveyDrone.IsValid()?TEXT("DRONE ONLINE"):Bay>.01f?TEXT("BAY EXTENDED"):TEXT("BAY STOWED"));
            Out.Lines.Add(bCabin?TEXT("CABIN ON"):TEXT("CABIN OFF"));
        }
        else
        {
            const TCHAR* Direction=bParkingBrake?TEXT("P"):bReverse || GetForwardSpeedMs()<-.3f?TEXT("R"):TEXT("D");
            const TCHAR* Axles=bCrab?TEXT("CRAB"):bFrontOnly?TEXT("FRONT"):TEXT("4WS");
            const TCHAR* Mode=bCrawl?TEXT("CRAWL"):bExpedition?TEXT("AID"):TEXT("ROAD");
            Out.Lines.Add(FString::Printf(TEXT("%s  %02d km/h   HDG %03d   %d%%"),Direction,
                FMath::RoundToInt(FMath::Abs(GetForwardSpeedMs())*3.6f),FMath::RoundToInt(Out.HeadingDeg)%360,FMath::RoundToInt(Fuel*100.f)));
            FString State=FString::Printf(TEXT("%s / %s"),Mode,Axles);
            if (bExpedition && SpeedLimitMs>0) State+=FString::Printf(TEXT("  MAX %.1f m/s"),bCrawl?2.2f:SpeedLimitMs);
            Out.Lines.Add(State);
            int32 Contacts=0;
            for (bool Contacted:Supported) Contacts+=Contacted?1:0;
            Out.Lines.Add(FString::Printf(TEXT("%d/4 GROUND  %+.1f deg  +%d mm"),Contacts,GetActorRotation().Pitch,
                FMath::RoundToInt((ActiveRideHeight()-79.f)*10.f)));
            if (GetControlAuthority()==EOdysseyControlAuthority::Autopilot)
            {
                const double Metres=FVector::Dist2D(GetActorLocation(),bHomeRoute?HomeLocation:SurveyPoint)*.01;
                Out.Lines.Add(FString::Printf(TEXT("%s  %.0f m"),bHomeRoute?TEXT("BASE"):TEXT("WAYPOINT"),Metres));
            }
            else Out.Lines.Add(bHasSurveyPoint?TEXT("MANUAL  /  NAV RESUME"):TEXT("MANUAL  /  HOME"));
            if (bMonitorLink) Out.Lines.Add(SurveyDrone.IsValid()?TEXT("COM / DRONE ONLINE"):TEXT("COM / DRONE STOWED"));
        }
        if (bServiceStop) Out.Warnings.Add(TEXT("STOP / PARK TO RELEASE"));
    }
    else if (bAdvanced)
    {
        Out.Lines.Add(bCrab?TEXT("CRAB"):bFrontOnly?TEXT("ROAD / FRONT"):TEXT("ROAD / 4WS"));
        if (bCrawl) Out.Lines.Add(FString::Printf(TEXT("RIDE +%.0f mm"),(ActiveRideHeight()-79.f)*10.f));
        if (bMonitorLink) Out.Lines.Add(SurveyDrone.IsValid()?TEXT("COM / DRONE ONLINE"):TEXT("COM / DRONE STOWED"));
        if (bInspectPayload || bPassenger) Out.Lines.Add(HasLatchedPayload()?TEXT("PAYLOAD LOCKED"):TEXT("CHECK PAYLOAD"));
        if (bServiceStop) Out.Warnings.Add(TEXT("STOP / PARK TO RELEASE"));
    }
    else Out.Lines.Add(bCrab?TEXT("CRAB"):TEXT("4WS"));
    if (!bFlagship)
    {
        Out.Lines.Add(bCabin?TEXT("CABIN ON"):TEXT("CABIN OFF"));
        if (bCrawl) Out.Lines.Add(TEXT("CRAWL"));
    }
    if (bHazards) Out.Warnings.Add(TEXT("HAZARDS"));
    if (Hatch>0 || bHatch) Out.Warnings.Add(TEXT("HATCH OPEN"));
    if (Bay>0 || bBay) Out.Warnings.Add(TEXT("BAY OPEN"));
    if (Fault>=0) Out.Warnings.Add(FString::Printf(TEXT("WHEEL %d LIMITED"),Fault+1));
    if (Power==EOdysseyPowerState::Damaged || Power==EOdysseyPowerState::Disabled) Out.Warnings.Add(TEXT("POWER FAULT"));
    if (Fuel<.15f) Out.Warnings.Add(TEXT("LOW BATTERY"));
}
