#include "OdysseyExplorer.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyInputRouter.h"
#include "OdysseyPlayerCameraManager.h"
#include "HAL/PlatformTime.h"

namespace
{
struct FExplorerPart
{
    const TCHAR* Name;
    FVector Pivot, Axis;
    double Travel;
    bool bSlide, bCollision;
};
#include "ExplorerLayout.inl"

// The shell datum is unchanged. With M01 seated, the recorded pupil midpoint sits
// 10 cm above and 10.6 cm forward of the old view. Leave 1.4 cm for the visor.
FVector CrewEyeOffset(const APawn* Occupant)
{
    const auto* Pilot=Cast<ACharacter>(Occupant);
    return Pilot && Pilot->GetMesh()->ComponentHasTag(TEXT("Odyssey.Seated")) ?
        FVector(10,0,12) : FVector::ZeroVector;
}

using Action=EOdysseyControlAction;
const TMap<FName,Action> Switches={
    {TEXT("ControlPower"),Action::SystemsToggle},{TEXT("ControlIgnition"),Action::EngineToggle},
    {TEXT("ControlRCS"),Action::RCSToggle},{TEXT("ControlGear"),Action::GearToggle},
    {TEXT("ControlMode"),Action::StabilizeToggle},{TEXT("ControlAutopilot"),Action::AutopilotToggle},
    {TEXT("ControlLights"),Action::LightsToggle}};
bool Outer(FName Key) { return Key==TEXT("OuterPanelInside") || Key==TEXT("OuterPanelUpper"); }
bool InnerDoor(FName Key) { return Key==TEXT("InnerPanelAft") || Key==TEXT("InnerPanelFore"); }
bool Refuse(FText& Out,const TCHAR* Message) { Out=FText::FromString(Message); return false; }
}

AOdysseyExplorer::AOdysseyExplorer()
{
    Definition->DisplayName=FText::FromString(TEXT("ODYSSEY Explorer"));
    Definition->LengthCm=1228;
    Definition->RideHeightCm=610;
    Hull->SetBoxExtent(FVector(594,277,277));
    Hull->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Hull->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    SeatOffset=SocketOffsets.FindChecked(TEXT("PilotSeat"));
    BoardingOffset=SocketOffsets.FindChecked(TEXT("SeatApproach"));
    BoardingRange=72;
    bLights=true;
    CabinLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("CabinIllumination"));
    CabinLight->SetupAttachment(Visual);
    CabinLight->SetRelativeLocation(FVector(232,0,-35));
    CabinLight->SetIntensity(420);
    CabinLight->SetAttenuationRadius(510);
    CabinLight->SetLightColor(FLinearColor(.86,.94,1));
    CabinLight->SetCastShadows(false);
    EngineLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("EngineExhaustIllumination"));
    EngineLight->SetupAttachment(Visual);
    EngineLight->SetRelativeLocation(FVector(-571,0,0));
    EngineLight->SetLightColor(FLinearColor(1,.43,.15));
    EngineLight->SetAttenuationRadius(650);
    EngineLight->SetCastShadows(false);
    EngineLight->SetIntensity(0);
    auto& Profiles=Definition->CameraProfiles;
    for (int32 i=0;i<Profiles.Num();i++)
    {
        if (Profiles[i].Kind==EOdysseyCameraKind::RocketCockpit)
        {
            Profiles[i].PivotOffset=SocketOffsets.FindChecked(TEXT("PilotEye"));
            Profiles[i].PitchMin=-85;
            Profiles[i].YawLimit=150;
            Profiles[i].bRecenter=false;
            Profiles.Swap(0,i);
            break;
        }
    }
    for (const FExplorerPart& P:Parts)
    {
        auto* Mesh=CreateDefaultSubobject<UStaticMeshComponent>(FName(P.Name));
        Mesh->SetupAttachment(Visual);
        Mesh->SetRelativeLocation(P.Pivot);
        Mesh->SetCollisionObjectType(ECC_WorldDynamic);
        Mesh->SetCollisionEnabled(P.bCollision?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
        Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
        Mesh->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        Mesh->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->CanCharacterStepUpOn=ECB_Yes;
        Modules.Add(P.Name,Mesh);
    }
    // The three text faces lie just above the lower bezel, in the same tilted plane as the glass.
    for (int32 i=0;i<3;i++)
    {
        auto* Text=CreateDefaultSubobject<UTextRenderComponent>(*FString::Printf(TEXT("InstrumentReadout%d"),i));
        Text->SetupAttachment(Visual);
        Text->SetRelativeLocation(FVector(117.4,(1-i)*71,155.2));
        Text->SetRelativeRotation(FRotationMatrix::MakeFromXZ(FVector(.39,0,-.921),FVector(.921,0,.39)).Rotator());
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetWorldSize(2.15f);
        Text->SetTextRenderColor(FColor(167,229,233));
        Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Text->SetCastShadow(false);
        Instruments.Add(Text);
    }
}

void AOdysseyExplorer::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyGeneration();
}

void AOdysseyExplorer::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    ApplyGeneration();
}

void AOdysseyExplorer::ApplyGeneration()
{
    Generation=FMath::Clamp(Generation,1,4);
    if (LoadedGeneration==Generation) return;
    struct FFit { float Length,Response,Rcs,TerminalGain,Touchdown; };
    // Common deck, hardpoints, socket positions, rate limits and control code.
    static constexpr FFit Fits[]={
        {1228,2.50f,45000,.15f,1.f}, {1258,2.72f,46200,.16f,.98f},
        {1308,2.95f,47500,.18f,.94f}, {1376,3.22f,48900,.20f,.91f}
    };
    const FFit& Fit=Fits[Generation-1];
    Definition->LengthCm=Fit.Length;
    Definition->AngularResponse=Fit.Response;
    Definition->RCSThrustN=Fit.Rcs;
    Definition->LandingPositionGain=Fit.TerminalGain;
    Definition->TerminalSinkSpeedMs=Fit.Touchdown;
    Definition->DisplayName=FText::FromString(FString::Printf(TEXT("ODYSSEY Explorer G%d"),Generation));
    const FString Root=Generation==1 ? TEXT("/Game/Vehicles/Explorer") :
        FString::Printf(TEXT("/Game/Vehicles/ExplorerFamily/G%d"),Generation);
    const double Start=FPlatformTime::Seconds();
    int32 Count=0;
    for (const FExplorerPart& P:Parts)
    {
        const FString Path=FString::Printf(TEXT("%s/Modules/SM_%s.SM_%s"),*Root,P.Name,P.Name);
        UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if (Mesh) { ++Count; }
        else { UE_LOG(LogOdysseyGameplay,Error,TEXT("Explorer G%d missing %s"),Generation,*Path); }
        Modules.FindChecked(P.Name)->SetStaticMesh(Mesh);
    }
    if (Count==UE_ARRAY_COUNT(Parts)) LoadedGeneration=Generation;
    UE_LOG(LogOdysseyGameplay,Display,TEXT("Explorer G%d loaded %d modules in %.2f ms; response %.2f, terminal gain %.2f"),
        Generation,Count,(FPlatformTime::Seconds()-Start)*1000.0,Fit.Response,Fit.TerminalGain);
}

FVector AOdysseyExplorer::PilotGripWorld(bool bRight) const
{
    // Grip centres in the moving modules' local coordinates, matching flightdeck.py.
    const auto* Lever=Modules.FindChecked(bRight ? TEXT("RotationStick") : TEXT("Throttle")).Get();
    const FVector Grip=bRight ? FVector(17.4,0,0) : FVector(12.8,0,2.8);
    return Lever->GetComponentTransform().TransformPosition(Grip);
}

FVector AOdysseyExplorer::SocketWorld(FName Key) const
{
    FVector Local=SocketOffsets.FindChecked(Key);
    if (Key==TEXT("PilotEye")) Local+=CrewEyeOffset(GetOccupant());
    if (Key==TEXT("LiftPanel")) Local.X+=630*Lift;
    if (Key==TEXT("OuterPanelUpper")) Local.X-=630*(1-Lift);
    return GetActorTransform().TransformPosition(Local);
}

void AOdysseyExplorer::BeginPlay()
{
    Super::BeginPlay();
    for (const auto& Entry:SocketOffsets)
    {
        const FName Key=Entry.Key;
        if (!(Outer(Key)||InnerDoor(Key)||Key==TEXT("LiftPanel")||Key==TEXT("LiftCall")||Key==TEXT("UpperLiftCall"))) continue;
        FActorSpawnParameters Params;
        Params.Owner=this;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Station=GetWorld()->SpawnActor<AOdysseyExplorerStation>(SocketWorld(Key),GetActorRotation(),Params);
        if (Station)
        {
            Station->Station=Key;
            const bool bTravels=Key==TEXT("LiftPanel") || Key==TEXT("OuterPanelUpper");
            Station->AttachToComponent(bTravels?Modules.FindChecked(TEXT("BoardingLift")).Get():GetRootComponent(),FAttachmentTransformRules::KeepWorldTransform);
        }
    }
    UpdateInstruments();
}

bool AOdysseyExplorer::DoorwayOccupied(bool bOuter) const
{
    for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)
    {
        const APawn* Pawn=It->Get()?It->Get()->GetPawn():nullptr;
        if (!Pawn || Pawn==this) continue;
        const FVector P=GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
        if (P.X<20 || P.X>250) continue;
        if (bOuter && P.Z>-483 && P.Z<-276 && P.Y<103 && P.Y>-115) return true;
        if (!bOuter && FMath::Abs(P.Z+174)<44 && FMath::Abs(P.Y)<110) return true;
    }
    return false;
}

bool AOdysseyExplorer::CanOperateAccess(FName Key,const AActor* User,FText& Reason) const
{
    if (!SocketOffsets.Contains(Key) || !User || FVector::DistSquared(User->GetActorLocation(),SocketWorld(Key))>FMath::Square(150.0))
        return Refuse(Reason,TEXT("Move within reach of the panel"));
    if (!bGrounded || IsIgnited()) return Refuse(Reason,TEXT("Access locked during flight"));
    if (Outer(Key))
    {
        if (Lift<.999f) return Refuse(Reason,TEXT("Dock the boarding lift"));
        if (Inner>.001f || bInnerOpen) return Refuse(Reason,TEXT("Close the inner door"));
        if (DoorwayOccupied(true)) return Refuse(Reason,TEXT("Stand clear of the outward hatch swing"));
    }
    else if (InnerDoor(Key))
    {
        if (Hatch>.001f || bHatchOpen) return Refuse(Reason,TEXT("Latch the outer hatch"));
        if (DoorwayOccupied(false) && bInnerOpen) return Refuse(Reason,TEXT("Clear the inner doorway"));
    }
    else if (Hatch>.001f || bHatchOpen) return Refuse(Reason,TEXT("Latch the hatch before moving the lift"));
    return true;
}

bool AOdysseyExplorer::OperateAccess(FName Key,const AActor* User,FText& Reason)
{
    if (!CanOperateAccess(Key,User,Reason)) return false;
    if (Outer(Key)) bHatchOpen=!bHatchOpen;
    else if (InnerDoor(Key)) bInnerOpen=!bInnerOpen;
    else if (Key==TEXT("LiftCall")) bLiftUp=false;
    else if (Key==TEXT("UpperLiftCall")) bLiftUp=true;
    else if (Key==TEXT("LiftPanel")) bLiftUp=!bLiftUp;
    else return false;
    return true;
}

bool AOdysseyExplorer::CanPossess(const AController* By,FText& Reason) const
{
    if (!Super::CanPossess(By,Reason)) return false;
    if (!By || !By->GetPawn() || FVector::Dist(By->GetPawn()->GetActorLocation(),GetInteractionLocation())>BoardingRange)
        return Refuse(Reason,TEXT("Board through the airlock and approach the pilot seat"));
    return true;
}

void AOdysseyExplorer::OnPossessedByPlayer(AController* By)
{
    for (auto& Profile:Definition->CameraProfiles)
        if (Profile.Kind==EOdysseyCameraKind::RocketCockpit)
            Profile.PivotOffset=SocketOffsets.FindChecked(TEXT("PilotEye"))+CrewEyeOffset(GetOccupant());
    Super::OnPossessedByPlayer(By);
    if (!DoorwayOccupied(false)) bInnerOpen=false;
    if (!bHatchOpen) bLiftUp=true;
}

bool AOdysseyExplorer::Ignite(FText& Reason)
{
    if (bHatchOpen || bInnerOpen || Hatch>.001f || Inner>.001f || !bLiftUp || Lift<.999f)
        return Refuse(Reason,TEXT("Latch both doors and dock the boarding lift"));
    return Super::Ignite(Reason);
}

bool AOdysseyExplorer::FindCabinExit(const APawn* Home,FTransform& Out) const
{
    const auto* Char=Cast<ACharacter>(Home);
    if (!Char) return false;
    const UCapsuleComponent* Capsule=Char->GetCapsuleComponent();
    const FVector Position=SocketWorld(TEXT("StandFromSeat"));
    FCollisionQueryParams Q(SCENE_QUERY_STAT(ExplorerStand),false,Home);
    const FCollisionShape Body=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
    if (GetWorld()->OverlapBlockingTestByChannel(Position,FQuat::Identity,ECC_Pawn,Body,Q)) return false;
    FHitResult Deck;
    if (!GetWorld()->LineTraceSingleByChannel(Deck,Position,Position-FVector::UpVector*110,ECC_Visibility,Q) || Deck.GetActor()!=this) return false;
    FQuat Frame;
    GetPilotFrame(Frame);
    Out=FTransform(FRotator(0,Frame.Rotator().Yaw,0),Position);
    return true;
}

bool AOdysseyExplorer::UseFlightControl(FName Key)
{
    if (!GetController() || !GetOccupant()) return false;
    if (const Action* Cmd=Switches.Find(Key)) return Super::HandleAction(*Cmd);
    if (Key==TEXT("ControlEmergency"))
    {
        EmergencyPress=1;
        SetControlMode(EOdysseyControlAuthority::Manual);
        ShutdownMainEngine();
        SetThrottleLever(0);
        return true;
    }
    if (Key==TEXT("ControlCamera"))
    {
        CameraPress=1;
        auto* PC=Cast<APlayerController>(GetController());
        auto* Cam=PC?Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager):nullptr;
        return Cam && Cam->CycleProfile();
    }
    if (Key==TEXT("ControlCommunications")) { bCommunications=!bCommunications; return true; }
    if (Key==TEXT("Throttle")) { SetThrottleLever(Throttle>=.99f?0:Throttle+.10f); return true; }
    return false;
}

bool AOdysseyExplorer::SelectControlFromView()
{
    auto* PC=Cast<APlayerController>(GetController());
    auto* Cam=PC?Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager):nullptr;
    if (!Cam || Cam->GetActiveKind()!=EOdysseyCameraKind::RocketCockpit) return false;
    const FVector Eye=Cam->GetCameraLocation(), Dir=Cam->GetCameraRotation().Vector();
    double Best=FMath::Square(0.075);
    FName Pick;
    for (const auto& Item:Modules)
    {
        if (!Item.Key.ToString().StartsWith(TEXT("Control")) && Item.Key!=TEXT("Throttle")) continue;
        const auto* Mesh=Item.Value.Get();
        const FVector Pos=Mesh->Bounds.Origin;
        const FVector V=Pos-Eye;
        const double Along=FVector::DotProduct(V,Dir);
        if (Along<=0 || Along>130) continue;
        const double Miss=(V-Along*Dir).SizeSquared()/(Along*Along);
        if (Miss<Best) { Best=Miss; Pick=Item.Key; }
    }
    return !Pick.IsNone() && UseFlightControl(Pick);
}

bool AOdysseyExplorer::HandleAction(Action Cmd)
{
    if (Cmd==Action::Interact) return SelectControlFromView();
    return Super::HandleAction(Cmd);
}

void AOdysseyExplorer::UpdateInstruments()
{
    if (Instruments.Num()!=3) return;
    Instruments[0]->SetText(FText::FromString(FString::Printf(TEXT("AGL %05.0f M    V %04.1f M/S"),GetAltitudeAGLM(),GetSpeedMs())));
    Instruments[1]->SetText(FText::FromString(FString::Printf(TEXT("TILT %04.1f    V/S %+.1f"),GetTiltFromVerticalDeg(),Velocity.Z/100)));
    Instruments[2]->SetText(FText::FromString(FString::Printf(TEXT("%s   THR %02.0f   FUEL %02.0f"),IsIgnited()?TEXT("RUN"):AreSystemsOnline()?TEXT("IDLE"):TEXT("STBY"),Throttle*100,Fuel*100)));
}

void AOdysseyExplorer::UpdateVisuals(float Dt)
{
    const float OldLift=Lift,OldInner=Inner,OldHatch=Hatch,OldGear=GearStow;
    // Stop a closing door when a character enters the threshold mid-travel.
    if (Hatch>.001f && !bHatchOpen && DoorwayOccupied(true)) bHatchOpen=true;
    if (Inner>.001f && !bInnerOpen && DoorwayOccupied(false)) bInnerOpen=true;
    Hatch=FMath::FInterpConstantTo(Hatch,bHatchOpen?1.f:0.f,Dt,.64f);
    Inner=FMath::FInterpConstantTo(Inner,bInnerOpen?1.f:0.f,Dt,1.15f);
    Lift=FMath::FInterpConstantTo(Lift,bLiftUp?1.f:0.f,Dt,.22f);
    GearStow=FMath::FInterpConstantTo(GearStow,bGearDown?0.f:1.f,Dt,.39f);
    EmergencyPress=FMath::Max(0.f,EmergencyPress-Dt*3);
    CameraPress=FMath::Max(0.f,CameraPress-Dt*3);
    CabinLight->SetVisibility(bLights);
    EngineLight->SetIntensity(IsIgnited()?Throttle*5200.f:0.f);
    for (const FExplorerPart& P:Parts)
    {
        if (P.Travel==0) continue;
        FName Key(P.Name);
        float T=0;
        if (Key==TEXT("BoardingLift")) { if (OldLift==Lift) continue; T=Lift; }
        else if (Key==TEXT("EntryHatch")) { if (OldHatch==Hatch) continue; T=Hatch; }
        else if (Key==TEXT("InnerDoorPort") || Key==TEXT("InnerDoorStarboard")) { if (OldInner==Inner) continue; T=Inner; }
        else if (FCString::Strncmp(P.Name,TEXT("LandingLeg"),10)==0) { if (OldGear==GearStow) continue; T=GearStow; }
        else if (Key==TEXT("Throttle")) T=Throttle;
        else if (Key==TEXT("RotationStick")) T=Applied.Pitch;
        else if (Key==TEXT("TranslationStick")) T=Applied.Lift;
        else if (Key==TEXT("ControlPower")) T=AreSystemsOnline();
        else if (Key==TEXT("ControlIgnition")) T=IsIgnited();
        else if (Key==TEXT("ControlRCS")) T=IsRCSEnabled();
        else if (Key==TEXT("ControlGear")) T=bGearDown;
        else if (Key==TEXT("ControlMode")) T=bStabilize;
        else if (Key==TEXT("ControlLights")) T=bLights;
        else if (Key==TEXT("ControlCommunications")) T=bCommunications;
        else if (Key==TEXT("ControlEmergency")) T=EmergencyPress;
        else if (Key==TEXT("ControlCamera")) T=CameraPress;
        else if (Key==TEXT("ControlAutopilot")) T=GetControlAuthority()==EOdysseyControlAuthority::Autopilot;
        auto* C=Modules.FindChecked(Key).Get();
        if (P.bSlide) C->SetRelativeLocation(P.Pivot+P.Axis*(P.Travel*T));
        else
        {
            FQuat Rotation(P.Axis,FMath::DegreesToRadians(P.Travel*T));
            if (Key==TEXT("RotationStick")) Rotation=FQuat(FVector::ZAxisVector,FMath::DegreesToRadians(14.f*Applied.Roll))*Rotation;
            if (Key==TEXT("TranslationStick")) Rotation=FQuat(FVector::ZAxisVector,FMath::DegreesToRadians(12.f*Applied.Strafe))*Rotation;
            if (!C->GetRelativeRotation().Quaternion().Equals(Rotation,.0001f)) C->SetRelativeRotation(Rotation);
        }
    }
    InstrumentTimer+=Dt;
    if (InstrumentTimer>=.16f) { InstrumentTimer=0; UpdateInstruments(); }
}

void AOdysseyExplorer::AddHUDLines(FOdysseyHUDData& Data) const
{
    Super::AddHUDLines(Data);
    Data.Lines.Add(bCommunications?TEXT("COMMS  A/G"):TEXT("COMMS  MUTED"));
    if (Hatch>.001f || Inner>.001f) Data.Warnings.Add(TEXT("AIRLOCK OPEN"));
}

AOdysseyExplorerStation::AOdysseyExplorerStation()
{
    auto* Sensor=CreateDefaultSubobject<USphereComponent>(TEXT("Panel"));
    SetRootComponent(Sensor);
    Sensor->SetSphereRadius(8);
    Sensor->SetCollisionObjectType(ECC_WorldDynamic);
    Sensor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Sensor->SetCollisionResponseToAllChannels(ECR_Ignore);
    Sensor->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);
    Sensor->SetCanEverAffectNavigation(false);
}
bool AOdysseyExplorerStation::CanInteract(const AActor* User,FText& Reason) const
{
    auto* Ship=Cast<AOdysseyExplorer>(GetOwner());
    return Ship && Ship->CanOperateAccess(Station,User,Reason);
}
bool AOdysseyExplorerStation::BeginInteract(AActor* User)
{
    auto* Ship=Cast<AOdysseyExplorer>(GetOwner());
    FText Reason;
    return Ship && Ship->OperateAccess(Station,User,Reason);
}
FText AOdysseyExplorerStation::GetInteractionName() const
{
    return FText::FromString(Outer(Station)?TEXT("Pressure hatch"):InnerDoor(Station)?TEXT("Inner pressure door"):TEXT("Boarding lift"));
}
FText AOdysseyExplorerStation::GetInteractionPrompt(const AActor* User) const
{
    FText Reason;
    if (!CanInteract(User,Reason)) return Reason;
    auto* Ship=CastChecked<AOdysseyExplorer>(GetOwner());
    if (Outer(Station)) return FText::FromString(Ship->HatchPosition()>.5f?TEXT("Latch outer hatch"):TEXT("Open outer hatch"));
    if (InnerDoor(Station)) return FText::FromString(Ship->InnerPosition()>.5f?TEXT("Latch inner door"):TEXT("Open inner door"));
    return FText::FromString(Station==TEXT("LiftPanel")?(Ship->LiftPosition()>.5f?TEXT("Lower lift"):TEXT("Raise lift")):TEXT("Call lift to this level"));
}
