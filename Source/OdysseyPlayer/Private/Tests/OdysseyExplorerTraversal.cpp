// Run on L_EarthCommand_Slice in a game world. Only the initial pad-side fixture is placed by transform.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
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
    int32 Index=0;
    bool bIssued=false;
    TArray<double> TickIntervalsMs;
    double LastTickWall=0;
    FString ScreenshotDir;
    void Photograph(const TCHAR* Name) const
    {
        if (!ScreenshotDir.IsEmpty())
        {
            IFileManager::Get().MakeDirectory(*ScreenshotDir,true);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(ScreenshotDir,FString(Name)+TEXT(".png")),true,false);
        }
    }
    double Time() const {return Ship->GetWorld()->GetTimeSeconds();}
    auto* Camera() const {return Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager);}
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
        ++Index; Start=Time(); bIssued=false;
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
            Camera()->SetProfile(TEXT("char_first"));
            Start=Time();
            return false;
        }
        const FStep& S=Steps[Index];
        const double Wall=FPlatformTime::Seconds();
        if (LastTickWall>0) TickIntervalsMs.Add((Wall-LastTickWall)*1000.);
        LastTickWall=Wall;
        const double Elapsed=Time()-Start;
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
            if (FMath::Abs(Ship->LiftPosition()-S.X)>.001) return false;
            if (FMath::Abs(Ship->GetActorTransform().InverseTransformPosition(Hero->GetActorLocation()).X-(-510+630*S.X))>13)
                return Fail(TEXT("character was not carried by the lift"));
            return Next();
        case EStep::WaitInner:return FMath::Abs(Ship->InnerPosition()-S.X)<.001?Next():false;
        case EStep::WaitOuter:return FMath::Abs(Ship->HatchPosition()-S.X)<.001?Next():false;
        case EStep::Seat:
            if (!bIssued) { bIssued=true; if (!PC->InputRouter->DispatchAction(EOdysseyControlAction::EnterExit)) return Fail(TEXT("seat refused boarding")); }
            if (PC->GetPawn()!=Ship.Get() || Camera()->GetActiveKind()!=EOdysseyCameraKind::RocketCockpit || Camera()->IsBlending()) return false;
            if (FVector::Dist(Camera()->GetCameraLocation(),Ship->SocketWorld(TEXT("PilotEye")))>5) return Fail(TEXT("cockpit eye differs from authored socket"));
            return Next();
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
            Input.Axes[(int32)EOdysseyVehicleAxis::Yaw]=Rise>3?.12f:0;
            if (Rise<24) return false;
            Input.Reset();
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
            if (!PC->InputRouter->DispatchAction(EOdysseyControlAction::EnterExit) || PC->GetPawn()!=Hero.Get()) return Fail(TEXT("seat exit refused"));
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
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Run](){return Run->Tick();}));
    return true;
}
#endif
