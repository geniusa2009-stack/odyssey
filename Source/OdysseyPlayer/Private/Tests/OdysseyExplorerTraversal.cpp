// Run on L_EarthCommand_Slice in a game world. Only the initial pad-side fixture is placed by transform.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Materials/MaterialInterface.h"
#include "OdysseyAvatarComponent.h"
#include "OdysseyCrewAnimInstance.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyRover.h"
#include "Animation/MorphTarget.h"
#include "OdysseyAircraft.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "OdysseyExplorer.h"
#include "OdysseyGameMode.h"
#include "OdysseyInputRouter.h"
#include "OdysseyInteractorComponent.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyPlayerCharacter.h"
#include "Tests/AutomationCommon.h"

namespace ExplorerTraversal
{
enum class EStep { Walk, Panel, WaitLift, WaitOuter, WaitInner, Seat, Control, PowerReady, Fly, Land, Exit, Done };
struct FStep { EStep Kind; const TCHAR* Label; double X=0,Y=0; };
// XY are metres on the Blender plan, independent of the pad's world orientation.
static const FStep Steps[]={
    {EStep::Walk,TEXT("Walk across pad onto lift"),-.39,-4.99},
    {EStep::Panel,TEXT("LiftPanel")},{EStep::WaitLift,TEXT("Ride lift to hatch"),1},
    {EStep::Panel,TEXT("OuterPanelUpper")},{EStep::WaitOuter,TEXT("Hatch clear"),1},
    {EStep::Walk,TEXT("Enter airlock"),-.12,-2.42},
    {EStep::Panel,TEXT("OuterPanelInside")},{EStep::WaitOuter,TEXT("Hatch latched"),0},
    {EStep::Panel,TEXT("InnerPanelAft")},{EStep::WaitInner,TEXT("Inner door clear"),1},
    {EStep::Walk,TEXT("Pass inner seal"),0,-1.05},
    {EStep::Walk,TEXT("Walk past systems lockers"),0,-.47},
    {EStep::Walk,TEXT("Approach flight deck"),-.21,-.14},
    {EStep::Walk,TEXT("Reach pilot seat"),-.59,.08},
    {EStep::Seat,TEXT("Possess from pilot seat")},
    {EStep::Control,TEXT("ControlPower")},{EStep::PowerReady,TEXT("Systems self-test")},
    {EStep::Control,TEXT("ControlMode")},{EStep::Control,TEXT("ControlIgnition")},
    {EStep::Fly,TEXT("Manual liftoff and control response")},{EStep::Land,TEXT("Landing assist and touchdown")},
    {EStep::Exit,TEXT("Stand beside pilot seat")},
    {EStep::Walk,TEXT("Leave flight deck"),-.21,-.14},{EStep::Walk,TEXT("Return through systems"),0,-1.05},
    {EStep::Panel,TEXT("InnerPanelFore")},{EStep::WaitInner,TEXT("Inner door open for egress"),1},
    {EStep::Walk,TEXT("Return to airlock"),-.12,-2.42},{EStep::Panel,TEXT("InnerPanelAft")},
    {EStep::WaitInner,TEXT("Latch inner door"),0},{EStep::Panel,TEXT("OuterPanelInside")},
    {EStep::WaitOuter,TEXT("Exterior hatch open"),1},{EStep::Walk,TEXT("Board lift for descent"),-.39,-4.99},
    {EStep::Panel,TEXT("OuterPanelUpper")},{EStep::WaitOuter,TEXT("Latch hatch for descent"),0},
    {EStep::Panel,TEXT("LiftPanel")},{EStep::WaitLift,TEXT("Ride lift down"),0},
    {EStep::Walk,TEXT("Walk back onto pad"),-.39,-6.41},{EStep::Done,TEXT("Exterior on foot")}
};
struct FRun
{
    FAutomationTestBase* Test=nullptr;
    TWeakObjectPtr<AOdysseyExplorer> Ship;
    TWeakObjectPtr<AOdysseyPlayerController> PC;
    TWeakObjectPtr<AOdysseyPlayerCharacter> Hero;
    double Start=0, Boot=FPlatformTime::Seconds(), AltitudeAtLaunch=0;
    int32 Index=0, ExpectedCrew=0;
    bool bCompact=false;
    bool bIssued=false;
    bool bWalkingShot=false;
    double WorstGripError=0;
    TArray<double> TickIntervalsMs;
    double LastTickWall=0;
    FString ScreenshotDir, PoseDir;
    bool bRecordedPress=false, bEntering=false, bLandingShot=false;
    // Capture actual component transforms even on the headless test runner.
    // These are numerical pose samples, never labelled as rendered game frames.
    void RecordPose(const TCHAR* Name) const
    {
        if (PoseDir.IsEmpty()) return;
        const FTransform Vessel=Ship->GetActorTransform();
        auto* Mesh=Hero->GetMesh();
        const auto& Skeleton=Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
        FString Csv(TEXT("type,name,x,y,z,qx,qy,qz,qw,scaleX,scaleY,scaleZ\n"));
        auto Emit=[&](const TCHAR* Kind,const FString& Label,const FTransform& Value)
        {
            const auto L=Value.GetLocation(), S=Value.GetScale3D();
            const auto Q=Value.GetRotation();
            Csv+=FString::Printf(TEXT("%s,%s,%.6f,%.6f,%.6f,%.8f,%.8f,%.8f,%.8f,%.5f,%.5f,%.5f\n"),
                Kind,*Label,L.X,L.Y,L.Z,Q.X,Q.Y,Q.Z,Q.W,S.X,S.Y,S.Z);
        };
        const FTransform Eye(Camera()->GetCameraRotation(),Camera()->GetCameraLocation());
        Emit(TEXT("camera"),FString::SanitizeFloat(Camera()->GetFOVAngle()),Eye.GetRelativeTransform(Vessel));
        Emit(TEXT("actor"),Hero->Avatar->GetHead() && PC->HiddenPrimitiveComponents.Contains(Hero->Avatar->GetHead()) ?
            TEXT("local-head-hidden") : TEXT("all-visible"),Hero->GetActorTransform().GetRelativeTransform(Vessel));
        for (int32 I=0;I<Skeleton.GetNum();++I)
        {
            FTransform Ref=FTransform::Identity;
            for (int32 J=I;J!=INDEX_NONE;J=Skeleton.GetParentIndex(J)) Ref*=Skeleton.GetRefBonePose()[J];
            const FString Key=Skeleton.GetBoneName(I).ToString();
            Emit(TEXT("reference"),Key,Ref);
            Emit(TEXT("pose"),Key,Mesh->GetBoneTransform(I).GetRelativeTransform(Vessel));
        }
        TInlineComponentArray<UStaticMeshComponent*> Modules(Ship.Get());
        for (const auto* Item:Modules)
            if (Item->GetStaticMesh() && Item->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/Vehicles/Explorer")))
                Emit(TEXT("module"),Item->GetName(),Item->GetComponentTransform().GetRelativeTransform(Vessel));
        IFileManager::Get().MakeDirectory(*PoseDir,true);
        if (!FFileHelper::SaveStringToFile(Csv,*FPaths::Combine(PoseDir,FString(Name)+TEXT(".csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            Test->AddError(TEXT("Could not store pose trace"));
    }
    void Photograph(const TCHAR* Name) const
    {
        RecordPose(Name);
        if (!ScreenshotDir.IsEmpty())
        {
            IFileManager::Get().MakeDirectory(*ScreenshotDir,true);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(ScreenshotDir,FString(Name)+TEXT(".png")),true,false);
        }
    }
    double Time() const {return Ship->GetWorld()->GetTimeSeconds();}
    AOdysseyPlayerCameraManager* Camera() const {return Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager);}
    bool Fail(const FString& Why)
    {
        if (PC.IsValid()) PC->InputRouter->TestInput().Reset();
        const FVector P=Hero.IsValid() && Ship.IsValid()?Ship->GetActorTransform().InverseTransformPosition(Hero->GetActorLocation()):FVector::ZeroVector;
        Test->AddError(FString::Printf(TEXT("Step %d %s: %s. Character body cm %s"),Index,Steps[Index].Label,*Why,*P.ToCompactString()));
        return true;
    }
    bool Next()
    {
        if (Steps[Index].Kind==EStep::Seat) Photograph(TEXT("Cockpit"));
        if (Steps[Index].Kind==EStep::WaitOuter && Steps[Index].X==1 && Index<10) Photograph(TEXT("Boarding"));
        if (Steps[Index].Kind==EStep::Exit) Photograph(TEXT("CabinEgress"));
        Test->AddInfo(FString::Printf(TEXT("%02d %s (%.2f s)"),Index,Steps[Index].Label,Time()-Start));
        UE_LOG(LogTemp,Display,TEXT("[ExplorerTraversal] %02d %s"),Index,Steps[Index].Label);
        if (bCompact && Steps[Index].Kind==EStep::Seat)
        {
            do { ++Index; } while (Steps[Index].Kind!=EStep::Exit);
        }
        else ++Index;
        Start=Time(); bIssued=false;
        return false;
    }
    bool Tick()
    {
        if (!Ship.IsValid() || !Hero.IsValid())
        {
            for (const FWorldContext& C:GEngine->GetWorldContexts())
            {
                auto* W=C.World();
                if (!W || (C.WorldType!=EWorldType::Game && C.WorldType!=EWorldType::PIE) || W->GetTimeSeconds()<3) continue;
                PC=Cast<AOdysseyPlayerController>(W->GetFirstPlayerController());
                Hero=PC.IsValid()?Cast<AOdysseyPlayerCharacter>(PC->GetPawn()):nullptr;
                for (TActorIterator<AOdysseyExplorer> It(W);It;++It) Ship=*It;
            }
            if (!Ship.IsValid() || !Hero.IsValid()) return FPlatformTime::Seconds()-Boot>160?Fail(TEXT("Earth Command game world did not start")):false;
            const FString AssetRoot=Ship->Generation==1 ? TEXT("/Game/Vehicles/Explorer/Modules/") :
                FString::Printf(TEXT("/Game/Vehicles/ExplorerFamily/G%d/Modules/"),Ship->Generation);
            TInlineComponentArray<UStaticMeshComponent*> Meshes(Ship.Get());
            int32 Count=0;
            uint64 Bytes=0;
            for (const auto* Component:Meshes)
            {
                UStaticMesh* Model=Component->GetStaticMesh();
                if (Model && Model->GetPathName().StartsWith(AssetRoot))
                {
                    ++Count;
                    Bytes+=Model->GetResourceSizeBytes(EResourceSizeMode::Exclusive);
                }
            }
            if (Count!=47) return Fail(TEXT("Generation did not load its 47 native meshes"));
            Test->AddInfo(FString::Printf(TEXT("Explorer G%d native mesh resources: %llu bytes across %d unique parts"),
                Ship->Generation,static_cast<unsigned long long>(Bytes),Count));
            Hero->EnableInput(PC.Get());
            Hero->SetActorLocation(Ship->GetActorTransform().TransformPosition(FVector(-510,39,-661)),false,nullptr,ETeleportType::TeleportPhysics);
            Camera()->SetProfile(TEXT("char_third"));
            PC->SetControlRotation(Ship->GetActorTransform().TransformVector(FVector::UpVector).Rotation());
            Start=Time();
            return false;
        }
        if (ExpectedCrew && Hero->Avatar->GetCrewNumber()!=ExpectedCrew) return Fail(TEXT("lost selected crew identity"));
        const FStep& S=Steps[Index];
        const double Wall=FPlatformTime::Seconds();
        if (LastTickWall>0) TickIntervalsMs.Add((Wall-LastTickWall)*1000.);
        LastTickWall=Wall;
        const double Elapsed=Time()-Start;
        if (Index==0 && Elapsed<.8) return false;
        if (Index==0 && !bWalkingShot && Elapsed>1.12)
        {
            if (!Hero->Avatar->HasCrewBody() || Hero->Avatar->IsUsingPlaceholder() ||
                !Cast<UOdysseyCrewAnimInstance>(Hero->GetMesh()->GetAnimInstance())) return Fail(TEXT("Master body or animation unavailable"));
            if (Hero->IsHidden() || Hero->GetMesh()->bOwnerNoSee || PC->HiddenPrimitiveComponents.Contains(Hero->Avatar->GetHead()))
                return Fail(TEXT("third person hides body or head"));
            Photograph(TEXT("WalkingThirdPerson"));
            bWalkingShot=true;
        }
        if (Index==1 && Camera()->GetActiveKind()!=EOdysseyCameraKind::CharacterFirstPerson)
        {
            Camera()->SetProfile(TEXT("char_first"));
            return false;
        }
        if (Index==1 && Camera()->IsBlending()) return false;
        if (Index==1 && (!PC->HiddenPrimitiveComponents.Contains(Hero->Avatar->GetHead()) || Hero->GetMesh()->bOwnerNoSee))
            return Fail(TEXT("first person head/body isolation failed"));
        if (Elapsed>(S.Kind==EStep::Land?145:20)) return Fail(TEXT("timed out"));
        switch (S.Kind)
        {
        case EStep::Walk:
        {
            const FVector Target=Ship->GetActorTransform().TransformPosition(FVector(0,-100*S.X,100*S.Y));
            FVector Delta=Target-Hero->GetActorLocation();
            Delta.Z=0;
            if (Delta.Size()<8)
            {
                Hero->GetCharacterMovement()->StopMovementImmediately();
                return Next();
            }
            Hero->AddMovementInput(Delta.GetSafeNormal(),FMath::Clamp(Delta.Size()/80,.24,1.),true);
            return false;
        }
        case EStep::Panel:
        {
            const FName Key(S.Label);
            FVector Eye; FRotator Rot;
            PC->GetPlayerViewPoint(Eye,Rot);
            PC->SetControlRotation((Ship->SocketWorld(Key)-Eye).Rotation());
            Hero->Interactor->RescanNow();
            auto* Focus=Cast<AOdysseyExplorerStation>(Hero->Interactor->GetFocusedLocal());
            if (!Focus || Focus->Station!=Key)
            {
                if (Elapsed>6) return Fail(FString::Printf(TEXT("focus is %s (%s)"),*GetNameSafe(Focus),Focus?*Focus->Station.ToString():TEXT("none")));
                return false;
            }
            FText Reason;
            if (!Focus->CanInteract(Hero.Get(),Reason)) return Fail(Reason.ToString());
            const int32 Before=Hero->Interactor->GetLocalInteractions();
            PC->InputRouter->DispatchAction(EOdysseyControlAction::Interact);
            if (Hero->Interactor->GetLocalInteractions()==Before) return Fail(TEXT("interaction router did not operate focused station"));
            return Next();
        }
        case EStep::WaitLift:
            if (!bRecordedPress && Elapsed>.27)
            {
                bRecordedPress=true;
                Photograph(TEXT("FirstPersonLift"));
            }
            if (FMath::Abs(Ship->LiftPosition()-S.X)>.001) return false;
            if (FMath::Abs(Ship->GetActorTransform().InverseTransformPosition(Hero->GetActorLocation()).X-(-510+630*S.X))>13)
                return Fail(TEXT("character was not carried by the lift"));
            return Next();
        case EStep::WaitInner:return FMath::Abs(Ship->InnerPosition()-S.X)<.001?Next():false;
        case EStep::WaitOuter:return FMath::Abs(Ship->HatchPosition()-S.X)<.001?Next():false;
        case EStep::Seat:
        {
            if (!bIssued)
            {
                bIssued=true;
                if (!PC->InputRouter->DispatchAction(EOdysseyControlAction::EnterExit)) return Fail(TEXT("seat refused boarding"));
                if (PC->GetPawn()!=Hero.Get()) return Fail(TEXT("authority moved before boarding"));
            }
            if (!bEntering && Elapsed>1.36)
            {
                bEntering=true;
                RecordPose(TEXT("SeatApproach"));
            }
            if (Elapsed<2.28 && PC->GetPawn()!=Hero.Get()) return Fail(TEXT("authority moved before hands settled"));
            if (PC->GetPawn()!=Ship.Get() || Camera()->GetActiveKind()!=EOdysseyCameraKind::RocketCockpit || Camera()->IsBlending()) return false;
            if (Elapsed<.85) return false;
            if (Hero->IsHidden() || Hero->GetAttachParentActor()!=Ship.Get() || Ship->GetOccupant()!=Hero.Get())
                return Fail(TEXT("pilot is not physically present"));
            if (!PC->HiddenPrimitiveComponents.Contains(Hero->Avatar->GetHead()) || Hero->GetMesh()->bOwnerNoSee)
                return Fail(TEXT("cockpit camera is missing head isolation or body"));
            for (int32 Hand=0; Hand<2; ++Hand)
            {
                const FVector Palm=Hero->GetMesh()->GetSocketLocation(Hand?TEXT("middle_01_r"):TEXT("middle_01_l"));
                const FVector Grip=Ship->PilotGripWorld(Hand==1);
                const double Error=FVector::Dist(Grip,Palm);
                Test->AddInfo(FString::Printf(TEXT("Pilot %s contact %.2f cm, local palm %s vs control %s"),
                    Hand?TEXT("stick"):TEXT("throttle"),Error,*Hero->GetActorTransform().InverseTransformPosition(Palm).ToString(),
                    *Hero->GetActorTransform().InverseTransformPosition(Grip).ToString()));
                WorstGripError=FMath::Max(Error,WorstGripError);
            }
            if (WorstGripError>3.) return Fail(TEXT("seated hand contact exceeds 3 cm"));
            const FVector Eyes=(Hero->GetMesh()->GetSocketLocation(TEXT("eye_l"))+
                Hero->GetMesh()->GetSocketLocation(TEXT("eye_r")))*.5;
            const FVector Elbow=Hero->GetActorTransform().InverseTransformPosition(Hero->GetMesh()->GetSocketLocation(TEXT("lowerarm_l")));
            const double CameraError=FVector::Distance(Eyes,Camera()->GetCameraLocation());
            Test->AddInfo(FString::Printf(TEXT("Pilot camera to eyes %.2f cm, left elbow local %s"),CameraError,*Elbow.ToString()));
            if (CameraError>5.) return Fail(TEXT("camera behind crew eye line"));
            if (Elbow.X< -12. && FMath::Abs(Elbow.Y)<33.) return Fail(TEXT("elbow overlaps seat back"));
            if (FVector::Dist(Camera()->GetCameraLocation(),Ship->SocketWorld(TEXT("PilotEye")))>5) return Fail(TEXT("cockpit eye differs from authored socket"));
            return Next();
        }
        case EStep::Control:
        {
            UStaticMeshComponent* Lever=nullptr;
            TInlineComponentArray<UStaticMeshComponent*> Meshes(Ship.Get());
            for (auto* M:Meshes) if (M->GetFName()==S.Label) Lever=M;
            if (!Lever || !Lever->GetStaticMesh()) return Fail(TEXT("physical control mesh missing"));
            FQuat Frame; Ship->GetPilotFrame(Frame);
            FRotator Aim=Frame.UnrotateVector(Lever->Bounds.Origin-Ship->SocketWorld(TEXT("PilotEye"))).Rotation();
            Camera()->Recenter(); Camera()->AddLookInput(FVector2D(Aim.Yaw,Aim.Pitch));
            if (Elapsed<.22) return false;
            if (Index==15) Photograph(TEXT("HandsOnControls"));
            if (!PC->InputRouter->DispatchAction(EOdysseyControlAction::Interact)) return Fail(TEXT("gaze action did not reach control"));
            return Next();
        }
        case EStep::PowerReady:return Ship->AreSystemsOnline()?Next():false;
        case EStep::Fly:
        {
            if (!Ship->IsIgnited() || Ship->GetControlAuthority()!=EOdysseyControlAuthority::Manual) return Fail(TEXT("physical power, mode or ignition selection failed"));
            if (!bIssued) { bIssued=true; AltitudeAtLaunch=Ship->GetAltitudeM(); }
            auto& Input=PC->InputRouter->TestInput();
            Input.Axes[(int32)EOdysseyVehicleAxis::Throttle]=1;
            const double Rise=Ship->GetAltitudeM()-AltitudeAtLaunch;
            for (int32 Hand=0; Hand<2; ++Hand)
            {
                const FVector Palm=Hero->GetMesh()->GetSocketLocation(Hand?TEXT("middle_01_r"):TEXT("middle_01_l"));
                WorstGripError=FMath::Max(WorstGripError,FVector::Dist(Palm,Ship->PilotGripWorld(Hand==1)));
            }
            Input.Axes[(int32)EOdysseyVehicleAxis::Yaw]=Rise>3?.12f:0;
            if (Rise<24) return false;
            Input.Reset();
            Test->AddInfo(FString::Printf(TEXT("Master peak moving-control error %.2f cm"),WorstGripError));
            if (!bLandingShot)
            {
                bLandingShot=true;
                RecordPose(TEXT("Flight"));
            }
            if (WorstGripError>4.) return Fail(TEXT("moving grip contact lost"));
            if (Ship->GetSpeedMs()<1 || Ship->GetContact()!=EOdysseyContactState::Airborne) return Fail(TEXT("manual flight dynamics failed"));
            if (!PC->InputRouter->DispatchAction(EOdysseyControlAction::CycleCamera) || Camera()->GetActiveKind()==EOdysseyCameraKind::RocketCockpit) return Fail(TEXT("external camera unavailable"));
            Camera()->SetProfile(TEXT("cockpit"));
            PC->InputRouter->DispatchAction(EOdysseyControlAction::LandingAssist);
            return Next();
        }
        case EStep::Land:
            if (Ship->GetContact()==EOdysseyContactState::Airborne || Ship->GetSpeedMs()>.3 || Elapsed<1) return false;
            if (!Ship->LandedSafely()) return Fail(TEXT("unsafe touchdown"));
            if (Ship->IsIgnited()) PC->InputRouter->DispatchAction(EOdysseyControlAction::EngineToggle);
            return Next();
        case EStep::Exit:
            if (!bIssued)
            {
                bIssued=true;
                if (!PC->InputRouter->DispatchAction(EOdysseyControlAction::EnterExit) || PC->GetPawn()!=Hero.Get()) return Fail(TEXT("seat exit refused"));
            }
            if (Hero->GetAttachParentActor() || !Hero->GetActorEnableCollision()) return false;
            if (FVector::Dist(Hero->GetActorLocation(),Ship->SocketWorld(TEXT("StandFromSeat")))>12) return Fail(TEXT("exit missed cabin socket"));
            return Next();
        case EStep::Done:
            if (TickIntervalsMs.Num()>0)
            {
                TickIntervalsMs.Sort();
                Test->AddInfo(FString::Printf(TEXT("Explorer G%d traversal tick intervals: samples=%d p50=%.3fms p95=%.3fms"),
                    Ship->Generation,TickIntervalsMs.Num(),TickIntervalsMs[TickIntervalsMs.Num()/2],
                    TickIntervalsMs[(TickIntervalsMs.Num()-1)*95/100]));
            }
            return PC->GetPawn()==Hero.Get() && Hero->GetCharacterMovement()->IsMovingOnGround()?true:Fail(TEXT("crew did not return to ground on foot"));
        }
        return false;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyExplorerTraversal,"Odyssey.Gameplay.ExplorerTraversal",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseyExplorerTraversal::RunTest(const FString&)
{
    auto Run=MakeShared<ExplorerTraversal::FRun>();
    Run->Test=this;
    FParse::Value(FCommandLine::Get(),TEXT("ExplorerEvidenceDir="),Run->ScreenshotDir);
    FParse::Value(FCommandLine::Get(),TEXT("CrewPoseDir="),Run->PoseDir);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Run](){return Run->Tick();}));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyMasterCharacter,"Odyssey.Character.MasterCharacter",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

static bool QueueOutfitAndSeatChecks(FAutomationTestBase* Test, int32 Number)
{
    struct FCheck
    {
        int32 Stage=0;
        double Started=FPlatformTime::Seconds(), Changed=0;
        TWeakObjectPtr<AOdysseyPlayerCharacter> Player;
        TWeakObjectPtr<APlayerController> Controller;
        TWeakObjectPtr<AOdysseyVehicleBase> Vehicles[2];
        FTransform Start;
    };
    auto Check=MakeShared<FCheck>();
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Test,Check,Number]()
    {
        if (FPlatformTime::Seconds()-Check->Started>60)
        {
            Test->AddError(FString::Printf(TEXT("Crew fixture stalled at stage %d"),Check->Stage));
            return true;
        }
        if (Check->Stage==0)
        {
            for (const auto& Context:GEngine->GetWorldContexts())
            {
                auto* W=Context.World();
                if (!W || !W->IsGameWorld() || W->GetTimeSeconds()<3) continue;
                auto* PC=W->GetFirstPlayerController();
                auto* Player=PC?Cast<AOdysseyPlayerCharacter>(PC->GetPawn()):nullptr;
                if (!Player || !Player->Avatar->HasCrewBody()) continue;
                if (Number && Player->Avatar->GetCrewNumber()!=Number) return false;
                Check->Controller=PC;
                Check->Player=Player;
                Check->Start=Player->GetActorTransform();
                for (TActorIterator<AOdysseyRover> It(W);It;++It)
                    if (It->GetClass()==AOdysseyRover::StaticClass()) Check->Vehicles[0]=*It;
                for (TActorIterator<AOdysseyAircraft> It(W);It;++It) Check->Vehicles[1]=*It;
                auto* Body=Player->GetMesh();
                auto* Head=Player->Avatar->GetHead();
                Test->TestNotNull(TEXT("native crew animation"),Cast<UOdysseyCrewAnimInstance>(Body->GetAnimInstance()));
                Test->TestTrue(TEXT("authored animation blueprint loaded"),Body->GetAnimInstance() &&
                    Body->GetAnimInstance()->GetClass()->GetName()==TEXT("ABP_M01_C"));
                Test->TestEqual(TEXT("shared rig"),Body->GetSkeletalMeshAsset()->GetSkeleton(),Head->GetSkeletalMeshAsset()->GetSkeleton());
                Test->TestEqual(TEXT("55 joints"),Body->GetNumBones(),55);
                for (const FName Key : {FName("Blink_L"),FName("Blink_R"),FName("Smile"),FName("Concern"),FName("JawOpen"),FName("Rounded")})
                    Test->TestNotNull(*Key.ToString(),Head->GetSkeletalMeshAsset()->FindMorphTarget(Key));
                Player->Avatar->SetExpression(.4f,.1f,.17f,.04f);
                Test->TestTrue(TEXT("speech control"),FMath::IsNearlyEqual(Head->GetMorphTarget(TEXT("JawOpen")),.17f));
                Player->Avatar->SetExpression(0,0,0,0);
                Check->Stage=1;
                Check->Changed=W->GetTimeSeconds();
                return false;
            }
            return false;
        }
        auto* Hero=Check->Player.Get();
        auto* PC=Check->Controller.Get();
        if (!Hero || !PC) { Test->AddError(TEXT("lost test character")); return true; }
        const double Now=Hero->GetWorld()->GetTimeSeconds();
        if (Now-Check->Changed<.6) return false;
        auto* Avatar=Hero->Avatar.Get();
        auto* Body=Hero->GetMesh();
        FText Reason;
        auto* Possession=UOdysseyPossessionManager::FindFor(PC);
        if (Check->Stage<=5)
        {
            const EOdysseyOutfit Suits[]={EOdysseyOutfit::Flight,EOdysseyOutfit::EVA,EOdysseyOutfit::EVA,EOdysseyOutfit::Field,EOdysseyOutfit::Base,EOdysseyOutfit::Flight};
            const EOdysseyHelmet Shells[]={EOdysseyHelmet::Off,EOdysseyHelmet::Sealed,EOdysseyHelmet::Open,EOdysseyHelmet::Off,EOdysseyHelmet::Off,EOdysseyHelmet::Off};
            const int32 Idx=Check->Stage-1;
            if (Avatar->GetOutfit()!=Suits[Idx] || Avatar->GetHelmet()!=Shells[Idx]) return false;
            Test->TestFalse(TEXT("native tailored body active"),Avatar->IsUsingPlaceholder());
            Test->TestTrue(TEXT("outfit retained anim graph"),Body->GetAnimInstance()!=nullptr);
            TInlineComponentArray<USkeletalMeshComponent*> Parts(Hero);
            int32 Triangles[4]={},Sections[4]={};
            int32 VisibleParts=0;
            for (auto* Part:Parts)
            {
                const auto* Mesh=Part->GetSkeletalMeshAsset();
                if (!Mesh || !Part->IsVisible()) continue;
                ++VisibleParts;
                const auto* Data=Mesh->GetResourceForRendering();
                Test->TestTrue(TEXT("same skeleton after switching"),Body->GetSkeletalMeshAsset()->GetSkeleton()==Mesh->GetSkeleton());
                if (!Data || Data->LODRenderData.Num()!=4) { Test->AddError(TEXT("Missing runtime LODs")); return true; }
                for (int32 Lod=0;Lod<4;++Lod)
                    for (const auto& S:Data->LODRenderData[Lod].RenderSections)
                    {
                        Triangles[Lod]+=S.NumTriangles;
                        ++Sections[Lod];
                    }
            }
            Test->TestEqual(TEXT("complete outfit with helmet/hair policy"),VisibleParts,Idx==1?4:3);
            if (Number && Idx==0)
            {
                Test->TestTrue(TEXT("Flight LOD2 within crew budget"),Triangles[2]>=4400 && Triangles[2]<=6500);
            }
            Test->AddInfo(FString::Printf(TEXT("Crew %02d %s helmet %d triangles %d/%d/%d/%d sections %d/%d/%d/%d"),
                Avatar->GetCrewNumber(),*Body->GetSkeletalMeshAsset()->GetName(),int32(Avatar->GetHelmet()),Triangles[0],Triangles[1],Triangles[2],Triangles[3],
                Sections[0],Sections[1],Sections[2],Sections[3]));
            Avatar->Wear(Suits[Idx+1],Shells[Idx+1]);
        }
        else if (Check->Stage<=9)
        {
            const int32 Idx=(Check->Stage-6)/2;
            auto* Vehicle=Check->Vehicles[Idx].Get();
            if (!Vehicle || !Possession) { Test->AddError(TEXT("missing Earth vehicle or possession system")); return true; }
            if (Check->Stage%2==0)
            {
                if (Avatar->GetOutfit()!=EOdysseyOutfit::Flight) return false;
                if (!Possession->EnterVehicle(Vehicle,Reason)) { Test->AddError(Reason.ToString()); return true; }
            }
            else
            {
                Test->TestTrue(TEXT("seated and visible"),PC->GetPawn()==Vehicle && Hero->GetAttachParentActor()==Vehicle && !Hero->IsHidden());
                const FVector Cushion=Vehicle->GetSeatTransform().GetLocation();
                const FVector Hip=Body->GetSocketLocation(TEXT("pelvis"));
                const double Gap=FVector::Distance(Cushion,Hip);
                Test->TestTrue(TEXT("seated pelvis within 14 cm of cushion"),Gap<14.);
                Test->AddInfo(FString::Printf(TEXT("Crew %s pelvis to cushion %.2f cm"),*Vehicle->GetName(),Gap));
                if (!Possession->ExitToCharacter(Reason,true)) { Test->AddError(Reason.ToString()); return true; }
                Test->TestTrue(TEXT("control and capsule returned"),PC->GetPawn()==Hero && Hero->GetActorEnableCollision() && !Hero->GetAttachParentActor());
            }
        }
        else
        {
            Hero->SetActorTransform(Check->Start,false,nullptr,ETeleportType::TeleportPhysics);
            return true;
        }
        Check->Stage++;
        Check->Changed=Now;
        return false;
    }));
    return true;
}

bool FOdysseyMasterCharacter::RunTest(const FString&)
{
    return QueueOutfitAndSeatChecks(this,0);
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyCrewCompatibility,"Odyssey.Character.Crew",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
void FOdysseyCrewCompatibility::GetTests(TArray<FString>& Names,TArray<FString>& Commands) const
{
    for (int32 I=1;I<=6;++I)
    {
        Names.Add(FString::Printf(TEXT("Compatibility.ODYSSEY_CREW_%02d"),I));
        Commands.Add(FString::FromInt(I));
    }
    Names.Add(TEXT("Flight.ODYSSEY_CREW_06"));
    Commands.Add(TEXT("Flight"));
}

bool FOdysseyCrewCompatibility::RunTest(const FString& Parameters)
{
    const bool bFlight = Parameters==TEXT("Flight");
    const int32 Number = bFlight ? 6 : FCString::Atoi(*Parameters);
    if (Number<1 || Number>6) return false;
    struct FSpawn
    {
        double Began=FPlatformTime::Seconds();
        bool bRequested=false;
        TWeakObjectPtr<AOdysseyPlayerCharacter> Probe;
    };
    auto Spawn=MakeShared<FSpawn>();
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Spawn,Number,bFlight]()
    {
        if (FPlatformTime::Seconds()-Spawn->Began>45)
        {
            if (Spawn->Probe.IsValid()) Spawn->Probe->Destroy();
            AddError(TEXT("Crew selection or spawn timed out"));
            return true;
        }
        for (const auto& Context:GEngine->GetWorldContexts())
        {
            auto* World=Context.World();
            if (!World || !World->IsGameWorld() || World->GetTimeSeconds()<3) continue;
            auto* PC=World->GetFirstPlayerController();
            auto* Hero=PC?Cast<AOdysseyPlayerCharacter>(PC->GetPawn()):nullptr;
            if (!Hero || !Hero->Avatar->HasCrewBody()) continue;
            if (!Spawn->bRequested)
            {
                Spawn->bRequested=true;
                Hero->Avatar->SelectCrew(Number);
                if (!bFlight)
                {
                    FActorSpawnParameters Params;
                    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                    Params.ObjectFlags|=RF_Transient;
                    Spawn->Probe=World->SpawnActor<AOdysseyPlayerCharacter>(Hero->GetClass(),Hero->GetActorTransform(),Params);
                    if (!Spawn->Probe.IsValid()) { AddError(TEXT("Crew spawn failed")); return true; }
                    Spawn->Probe->SetActorEnableCollision(false);
                    Spawn->Probe->GetCharacterMovement()->DisableMovement();
                    Spawn->Probe->Avatar->SelectCrew(Number);
                }
                return false;
            }
            if (Hero->Avatar->GetCrewNumber()!=Number) return false;
            if (!bFlight)
            {
                auto* Probe=Spawn->Probe.Get();
                if (!Probe || !Probe->Avatar->HasCrewBody() || Probe->Avatar->GetCrewNumber()!=Number) return false;
                auto* Head=Hero->Avatar->GetHead();
                const FString Prefix=Number==1?TEXT("M01"):FString::Printf(TEXT("C%02d"),Number);
                TestEqual(TEXT("Correct identity mesh"),Head->GetSkeletalMeshAsset()->GetName(),TEXT("SK_")+Prefix+TEXT("_Head"));
                TestEqual(TEXT("Spawned the selected head"),Probe->Avatar->GetHead()->GetSkeletalMeshAsset(),Head->GetSkeletalMeshAsset());
                auto* Hair=Hero->Avatar->GetHair();
                for (FName Slot : {FName("Skin"),FName("Eyes"),FName("Hair")})
                {
                    auto* Part=Slot==TEXT("Hair")?Hair:Head;
                    auto* Mat=Part->GetMaterial(Part->GetMaterialIndex(Slot));
                    TestTrue(TEXT("Correct material instance"),Mat && Mat->GetName()==TEXT("MI_")+Prefix+TEXT("_")+Slot.ToString());
                }
                Probe->Destroy();
            }
            AddInfo(FString::Printf(TEXT("ODYSSEY_CREW_%02d ready, leg offset %.1f cm, shoulder factor %.3f"),
                Number,Hero->Avatar->LegOffsetCm(),Hero->Avatar->ShoulderScale()));
            return true;
        }
        return false;
    }));
    if (!bFlight) QueueOutfitAndSeatChecks(this,Number);
    auto Run=MakeShared<ExplorerTraversal::FRun>();
    Run->Test=this;
    Run->ExpectedCrew=Number;
    Run->bCompact=!bFlight;
    if (bFlight) FParse::Value(FCommandLine::Get(),TEXT("CrewPoseDir="),Run->PoseDir);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Run](){return Run->Test->HasAnyErrors() || Run->Tick();}));
    return true;
}
#endif
