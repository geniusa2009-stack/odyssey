// Single Earth Command fixture. Only the start position is set by transform.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "OdysseyMantis.h"
#include "OdysseyPlayerCharacter.h"
#include "OdysseyGameMode.h"
#include "OdysseyInputRouter.h"
#include "OdysseyInteractorComponent.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyAvatarComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "Tests/AutomationCommon.h"

namespace MantisTest
{
using Act=EOdysseyControlAction;
using Axis=EOdysseyVehicleAxis;
using Mode=AOdysseyMantis::Phase;
enum class E {Approach,Open,Clear,Select,Stair,Inside,Sit,Inspect,Cameras,Power,Drive,Brake,Hover,Climb,Cruise,Land,Stow,Leave,Stand,Outside,Done};

struct FTrip
{
    FAutomationTestBase* Test=nullptr;
    TWeakObjectPtr<AOdysseyMantis> N;
    TWeakObjectPtr<AOdysseyPlayerController> PC;
    TWeakObjectPtr<AOdysseyPlayerCharacter> Hero;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Course;
    E Stage=E::Approach;
    int32 Number=1;
    bool bScout=false;
    int32 Changes=0;
    FVector Origin;
    double Peak=0,Stroke=0,Yaw=0,Range=0,InitialYaw=0,Height=0;
    double Since=0,Boot=FPlatformTime::Seconds();
    bool bIntermediate=false,bFourWheel=false,bRideLift=false;
    TSet<FName> Views;
    bool bIssued=false,bCaptured=false;
    FString PoseDir;
    AOdysseyPlayerCameraManager* Cam()const{return CastChecked<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager);}
    bool LivePanels(const TCHAR* Expected) const
    {
        TInlineComponentArray<UTextRenderComponent*> Displays(N.Get());
        int Found=0;
        for(auto* D:Displays)
        {
            if(!D->IsVisible())continue;
            const FString Line=D->Text.ToString();
            if(D->GetName()==TEXT("ScoutReadout0") && Line.Contains(TEXT("BAT ")) && Line.Contains(TEXT("FAN ")))++Found;
            if(D->GetName()==TEXT("ScoutReadout1") && Line.StartsWith(Expected) && Line.Contains(TEXT("AGL ")))++Found;
            if(D->GetName()==TEXT("ScoutReadout2") && Line.Contains(TEXT("GRADE ")))++Found;
        }
        return Found==3;
    }
    void Capture()
    {
        if (PoseDir.IsEmpty()) return;
        const FTransform Vessel=N->GetActorTransform();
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
        const FTransform Eye(Cam()->GetCameraRotation(),Cam()->GetCameraLocation());
        Emit(TEXT("camera"),FString::SanitizeFloat(Cam()->GetFOVAngle()),Eye.GetRelativeTransform(Vessel));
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
        TInlineComponentArray<UStaticMeshComponent*> Modules(N.Get());
        for (const auto* Item:Modules)
            if (Item->GetStaticMesh() && Item->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/Vehicles/")))
                Emit(TEXT("module"),Item->GetName(),Item->GetComponentTransform().GetRelativeTransform(Vessel));
        Emit(TEXT("rover"),TEXT("odometry"),Vessel);
        for (const auto& C:Course) if (C.IsValid()) Emit(TEXT("terrain"),C->GetName(),C->GetComponentTransform().GetRelativeTransform(Vessel));
        if (!FFileHelper::SaveStringToFile(Csv,*FPaths::Combine(PoseDir,TEXT("Drive.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            Test->AddError(TEXT("Could not store pose trace"));

        if (!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(PoseDir,TEXT("Gameplay.png")),true,false);
    }
    void Cleanup()
    {
        if (PC.IsValid()) PC->InputRouter->TestInput().Reset();
        for (auto& Item:Course) if(Item.IsValid()) Item->DestroyComponent();
    }
    bool Fail(FString Reason)
    {
        Test->AddError(FString::Printf(TEXT("Mantis step %d crew %02d: %s. Local %s speed %.2f hatch %.2f camera %s"),
            int32(Stage),Number,*Reason,*Local().ToString(),N->GetSpeedMs(),N->DoorFraction(),*Cam()->GetActiveProfileId().ToString()));
        Cleanup();return true;
    }
    FVector Local()const{return N->GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());}
    bool Next(E To)
    {
        Stage=To;Since=N->GetWorld()->GetTimeSeconds();bIssued=false;
        return false;
    }
    bool Walk(double X,double Y,E To)
    {
        FVector Delta=N->GetActorTransform().TransformPosition(FVector(X,Y,0))-Hero->GetActorLocation();
        Delta.Z=0;
        if (Delta.Size()<6)
        {
            Hero->GetCharacterMovement()->StopMovementImmediately();
            return Next(To);
        }
        Hero->AddMovementInput(Delta.GetSafeNormal(),FMath::Clamp(Delta.Size()/81,.19,.88),true);
        return false;
    }
    bool Station(E To)
    {
        if (!bIssued)
        {
            if (Cam()->GetActiveProfileId()!=TEXT("char_first")) {Cam()->SetProfile(TEXT("char_first"));return false;}
            if (Cam()->IsBlending()) return false;
            FVector Eye;FRotator R;PC->GetPlayerViewPoint(Eye,R);
            for (TActorIterator<AOdysseyMantisAccess> It(N->GetWorld());It;++It)
                if (It->GetOwner()==N.Get()) PC->SetControlRotation((It->GetActorLocation()-Eye).Rotation());
            Hero->Interactor->RescanNow();
            auto* Panel=Cast<AOdysseyMantisAccess>(Hero->Interactor->GetFocusedLocal());
            if (!Panel || Panel->GetOwner()!=N.Get()) return false;
            FText Why;
            if (!Panel->CanInteract(Hero.Get(),Why)) return Fail(Why.ToString());
            const int32 Before=Hero->Interactor->GetLocalInteractions();
            PC->InputRouter->DispatchAction(Act::Interact);
            if (Before==Hero->Interactor->GetLocalInteractions()) return Fail(TEXT("No physical panel interaction"));
            bIssued=true;
        }
        return N->DoorFraction()>.999f?Next(To):false;
    }
    void Obstacle(const TCHAR* Name,bool Rock,FVector Pos,FVector Size,double Grade)
    {
        auto* Ground=NewObject<UStaticMeshComponent>(N->GetWorld()->GetWorldSettings(),FName(Name));
        Ground->SetMobility(EComponentMobility::Movable);
        Ground->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Rock?TEXT("/Engine/BasicShapes/Sphere.Sphere"):TEXT("/Engine/BasicShapes/Cube.Cube")));
        Ground->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Ground->SetCollisionResponseToAllChannels(ECR_Block);
        Ground->SetWorldTransform(FTransform(FRotator(Grade,0,0),N->GetActorLocation()+Pos-FVector(0,0,51),Size/100));
        Ground->RegisterComponent();
        Course.Add(Ground);
    }
    bool Tick()
    {
        if (!N.IsValid())
        {
            if (FPlatformTime::Seconds()-Boot>100) {Test->AddError(TEXT("Mantis or Earth Command unavailable"));return true;}
            for (const auto& C:GEngine->GetWorldContexts())
            {
                auto* W=C.World();
                if (!W || !W->IsGameWorld() || W->GetTimeSeconds()<3) continue;
                PC=Cast<AOdysseyPlayerController>(W->GetFirstPlayerController());
                Hero=PC.IsValid()?Cast<AOdysseyPlayerCharacter>(PC->GetPawn()):nullptr;
                if (!Hero.IsValid() || !Hero->Avatar->HasCrewBody()) continue;
                for (TActorIterator<AOdysseyMantis> It(W);It;++It) N=*It;
            }
            if (!N.IsValid()) return false;
            if(N->ModuleCount()!=35 || !N->Supported())return Fail(TEXT("assembly / four contacts"));
            Test->AddInfo(TEXT("MT_SPAWN 35 modules, 4 contacts"));
            FParse::Value(FCommandLine::Get(),TEXT("MantisOutput="),PoseDir);
            if(FParse::Param(FCommandLine::Get(),TEXT("MTShot")))Number=6;
            Hero->EnableInput(PC.Get());
            Hero->SetActorLocation(N->GetActorTransform().TransformPosition(FVector(-68,-365,51)),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(0,90,0));
            Cam()->SetProfile(TEXT("char_first"));
            return Next(E::Approach);
        }
        const double T=N->GetWorld()->GetTimeSeconds()-Since;
        if (T>22) return Fail(TEXT("timeout"));
        auto* Avatar=Hero->Avatar.Get();
        auto* Body=Hero->GetMesh();
        auto* Router=PC->InputRouter.Get();
        auto& Input=Router->TestInput();
        const double Dist=FVector::Dist2D(Origin,N->GetActorLocation())*.01;
        const auto Phase=N->GetPhase();
        switch(Stage)
        {
        case E::Approach:return Walk(-68,-229,E::Open);
        case E::Open:return Station(E::Clear);
        case E::Clear:
            if(N->PartPose(TEXT("Gullwing")).GetRotation().GetAngle()<1.51 ||
                N->PartPose(TEXT("Step")).GetLocation().Y>-110)return Fail(TEXT("canopy / board"));
            Test->AddInfo(TEXT("MT_OPEN port panel, hinge and tread"));
            return Next(E::Select);
        case E::Select:
            if(!bIssued)
            {
                Avatar->SelectCrew(Number);
                Avatar->Wear(EOdysseyOutfit::EVA,EOdysseyHelmet::Sealed);
                bIssued=true;
            }
            if(T<.38 || Avatar->GetCrewNumber()!=Number || Avatar->GetHelmet()!=EOdysseyHelmet::Sealed)return false;
            PC->SetControlRotation(FRotator(0,N->GetActorRotation().Yaw+90,0));
            return Walk(15,-210,E::Stair);
        case E::Stair:return Walk(15,-108,E::Inside);
        case E::Inside:return Walk(15,-72,E::Sit);
        case E::Sit:
            if(!bIssued)
            {
                if(Local().Z<68 || Local().Z>84)return Fail(TEXT("sill height"));
                PC->SetControlRotation(FRotator(0,N->GetActorRotation().Yaw,0));
                if(!Router->DispatchAction(Act::EnterExit))return Fail(TEXT("entry denied"));
                bIssued=true;
            }
            if(PC->GetPawn()!=N.Get())return false;
            if(T<2.27 || N->GetOccupant()!=Hero.Get() || Hero->GetAttachParentActor()!=N.Get())return Fail(TEXT("seat transit"));
            Test->AddInfo(FString::Printf(TEXT("MT_SEAT %02d %.2f seconds"),Number,T));
            Cam()->SetProfile(TEXT("cockpit"));
            return Next(E::Inspect);
        case E::Inspect:
        {
            if(T<1.68 || Cam()->IsBlending())return false;
            if(Avatar->GetHelmet()!=EOdysseyHelmet::Sealed || Avatar->GetOutfit()!=EOdysseyOutfit::EVA)return Fail(TEXT("EVA kit"));
            if (N->DoorFraction()>.01f || Hero->IsHidden() || !PC->HiddenPrimitiveComponents.Contains(Avatar->GetHead())) return Fail(TEXT("seat isolation"));
            auto Joint=[&](FName K){return N->GetActorTransform().InverseTransformPosition(Body->GetSocketLocation(K));};
            const FVector Eye=(Joint(TEXT("eye_l"))+Joint(TEXT("eye_r")))*.5;
            const double CameraError=FVector::Dist(N->GetActorTransform().TransformPosition(Eye),Cam()->GetCameraLocation());
            const double Hip=FVector::Dist(Body->GetSocketLocation(TEXT("pelvis")),N->GetSeatTransform().GetLocation());
            double Reach=0,FootError=0;
            for (int32 I=0;I<2;++I)
            {
                Reach=FMath::Max(Reach,FVector::Dist(Body->GetSocketLocation(I?TEXT("middle_01_r"):TEXT("middle_01_l")),N->PilotGripWorld(I==1)));
                const FVector Foot=Joint(I?TEXT("foot_r"):TEXT("foot_l"));
                FootError=FMath::Max(FootError,FVector::Dist(Foot,FVector(66,I?14:-14,-2)));
            }
            const double Shoulder=62.-FMath::Max(FMath::Abs(Joint(TEXT("upperarm_r")).Y),FMath::Abs(Joint(TEXT("upperarm_l")).Y))-11.;
            const double Roof=147.-Eye.Z-18.;
            Test->AddInfo(FString::Printf(TEXT("MT_FIT %02d hand %.2f foot %.2f hip %.2f camera %.2f shoulder %.2f helmet %.2f cm"),
                Number,Reach,FootError,Hip,CameraError,Shoulder,Roof));
            if(Reach>3 || FootError>6 || Hip>14 || CameraError>5 || Roof<=0 || Shoulder<=0 || Eye.Z<112 || FMath::Abs(Eye.Y)>6)
                return Fail(FString::Printf(TEXT("seat and sightline %s"),*Eye.ToString()));
            if(!LivePanels(TEXT("GROUND")))return Fail(TEXT("ground console telemetry"));
            if(Number<6)return Next(E::Leave);
            if(bScout)
            {
                Cam()->SetProfile(TEXT("chase"));
                if(!N->IsEngineRunning())Router->DispatchAction(Act::EngineToggle);
                return Next(E::Power);
            }
            return Next(E::Cameras);
        }
        case E::Cameras:
            if(Cam()->IsBlending() || T<.66*(Changes+1))return false;
            Views.Add(Cam()->GetActiveProfileId());
            if(Changes++<8 && (Views.Num()<6 || Cam()->GetActiveProfileId()!=TEXT("cockpit")))
            {
                if(!Router->DispatchAction(Act::CycleCamera))return Fail(TEXT("camera switch"));
                return false;
            }
            for(const FName Id:{FName("cockpit"), FName("chase"), FName("orbit"), FName("cinematic"), FName("wide"), FName("wheel")})
                if(!Views.Contains(Id))return Fail(TEXT("camera profile"));
            if(Cam()->GetActiveProfileId()!=TEXT("cockpit"))return Fail(TEXT("camera cycle"));
            Test->AddInfo(TEXT("MT_CAMERAS cockpit wide chase orbit cinematic wheel"));
            Cam()->Recenter();
            {
                const auto Aim=FVector(54,-34.2,-70.9).Rotation();
                Cam()->AddLookInput(FVector2D(Aim.Yaw,Aim.Pitch));
            }
            return Next(E::Power);
        case E::Power:
            if(!bScout && !bIssued && T>.28)
            {
                if(!Router->DispatchAction(Act::Interact))return Fail(TEXT("power key"));
                bIssued=true;
            }
            if(!N->IsEngineRunning())return false;
            if(!bScout)
            {
                Cam()->Recenter();
                if(!Router->DispatchAction(Act::LightsToggle))return Fail(TEXT("lamps"));
                Obstacle(TEXT("MantisRock"),true,{900,-131.4,0},{96,85,19},0);
            }
            if(N->IsParkingBrakeOn())Router->DispatchAction(Act::ParkingBrakeToggle);
            if(N->SurveyRangeM()<.2 || N->SurveyRangeM()>125)return Fail(TEXT("terrain return at rest"));
            InitialYaw=N->GetActorRotation().Yaw;
            Origin=N->GetActorLocation();
            return Next(E::Drive);
        case E::Drive:
            Input.Axes[int32(Axis::Forward)]=.82f;
            Input.Axes[int32(Axis::Steer)]=Dist>10 && Dist<15?.29f:0;
            if(Dist>10 && Dist<16)
            {
                const auto Front=N->PartPose(TEXT("Wheel1")).GetRotation().GetRightVector();
                const auto Rear=N->PartPose(TEXT("Wheel3")).GetRotation().GetRightVector();
                if(Front.X*Rear.X<-.0001)bFourWheel=true;
            }
            Peak=FMath::Max(Peak,N->GetSpeedMs());
            Yaw=FMath::Max(Yaw,FMath::Abs(N->GetActorRotation().Yaw-InitialYaw));
            Stroke=FMath::Max(Stroke,double(N->WheelTravel(0)-N->WheelTravel(1)));
            if(Dist<(bScout?12:16))return false;
            if(!bScout && (!bFourWheel || Peak<4 || Stroke<2 || Yaw<2))return Fail(FString::Printf(TEXT("drive %.2f stroke %.2f yaw %.2f"),Peak,Stroke,Yaw));
            Input.Reset();
            return Next(E::Brake);
        case E::Brake:
            Input.Axes[int32(Axis::Brake)]=1;
            if(N->GetSpeedMs()>.09)return false;
            Range=Dist;
            Test->AddInfo(FString::Printf(TEXT("MT_DRIVE %.2f m peak %.2f m/s steering %.2f deg travel %.2f cm brake %.2f m/s"),Dist,Peak,Yaw,Stroke,N->GetSpeedMs()));
            Input.Reset();
            if(!bScout)
            {
                const FVector Beam=N->GetActorQuat().RotateVector(FVector(159,-271,80));
                Obstacle(TEXT("MantisBlockedRail"),false,Beam+FVector(0,0,51),{16,24,18},0);
                if(N->HandleAction(Act::ModeCycle) || N->GetPhase()!=Mode::Ground)return Fail(TEXT("blocked rail accepted"));
                Course.Last()->DestroyComponent();
                Course.Pop();
            }
            if(!Router->DispatchAction(Act::ModeCycle))return Fail(TEXT("deploy denied"));
            bIntermediate=bRideLift=false;
            return Next(E::Hover);
        case E::Hover:
            if(N->Extension()<.02 && N->GetActorLocation().Z-Origin.Z>2.4)bRideLift=true;
            if(N->Extension()>.21 && N->Extension()<.92 && N->FanPower()<.01)bIntermediate=true;
            if(Phase!=Mode::Hover || N->HeightAGL()<1.8)return false;
            if(!bRideLift || !bIntermediate || N->Extension()<.999 || N->FanPower()<.999 ||
               N->PartPose(TEXT("Duct0")).GetLocation().Y>-259 || N->ToggleDoor())return Fail(TEXT("deployment or airborne interlock"));
            if(!LivePanels(TEXT("HOVER")))return Fail(TEXT("hover console telemetry"));
            Test->AddInfo(FString::Printf(TEXT("MT_HOVER %.2f m"),N->HeightAGL()));
            if(bScout)return Next(E::Cruise);
            if(!Router->DispatchAction(Act::ModeCycle))return Fail(TEXT("VTOL switch"));
            Cam()->SetProfile(TEXT("cinematic"));
            return Next(E::Climb);
        case E::Climb:
            if(Phase!=Mode::VTOL || N->HeightAGL()<7.4)return false;
            if(!LivePanels(TEXT("VTOL")))return Fail(TEXT("VTOL console telemetry"));
            Test->AddInfo(FString::Printf(TEXT("MT_TAKEOFF %.2f m"),N->HeightAGL()));
            return Next(E::Cruise);
        case E::Cruise:
            Input.Axes[int32(Axis::Forward)]=.76f;
            Input.Axes[int32(Axis::Steer)]=bScout?-.14f:.115f;
            Input.Axes[int32(Axis::Lift)]=T<.85 && !bScout?.45f:0.f;
            Height=FMath::Max(Height,N->HeightAGL());
            if(!bScout && !bCaptured && T>1.48 && !Cam()->IsBlending())
            {
                if(Cam()->GetActiveProfileId()!=TEXT("cinematic"))return Fail(TEXT("flight framing"));
                Capture();bCaptured=true;
            }
            if(T<(bScout?2.95:4.1))return false;
            if(N->FlightDistance()<(bScout?6:18) || (!bScout && (!bCaptured || Height<8.3)))return Fail(TEXT("reconnaissance leg"));
            Input.Reset();
            Test->AddInfo(FString::Printf(TEXT("MT_FLIGHT %.2f m peak %.2f m"),N->FlightDistance(),Height));
            if(!Router->DispatchAction(Act::SystemsToggle))return Fail(TEXT("landing request"));
            return Next(E::Land);
        case E::Land:
            if(Phase!=Mode::Retract)return false;
            if(N->TouchdownSpeed()<0 || N->TouchdownSpeed()>1.5 || !N->IsParkingBrakeOn())return Fail(TEXT("landing speed or park"));
            Test->AddInfo(FString::Printf(TEXT("MT_LAND %.2f m/s"),N->TouchdownSpeed()));
            return Next(E::Stow);
        case E::Stow:
            if(Phase!=Mode::Ground || !N->Supported() || N->GetSpeedMs()>.15)return false;
            if(N->Extension()>.001 || N->FanPower()>.001 || N->PartPose(TEXT("Duct0")).GetLocation().Y<-141)
                return Fail(TEXT("carriage stow"));
            Test->AddInfo(TEXT("MT_STOW four contacts, zero fan speed, parked"));
            return Next(E::Leave);
        case E::Leave:
            if(!bIssued)
            {
                Cam()->Recenter();
                if(!Router->DispatchAction(Act::Interact) || !N->DoorOpening())return Fail(TEXT("open from pilot seat"));
                bIssued=true;
            }
            if(N->DoorFraction()<.999)return false;
            if(!Router->DispatchAction(Act::EnterExit))return Fail(TEXT("seat release"));
            return Next(E::Stand);
        case E::Stand:
            if(PC->GetPawn()!=Hero.Get() || Hero->GetAttachParentActor() || !Hero->GetActorEnableCollision())return false;
            if(FVector::Dist(Local(),FVector(15,-73,78))>12)return Fail(TEXT("missed sill"));
            return Next(E::Outside);
        case E::Outside:return Walk(15,-212,E::Done);
        case E::Done:
            if(T<.36)return false;
            if(Local().Z>49 || N->IsOccupied())return Fail(TEXT("egress"));
            Test->AddInfo(FString::Printf(TEXT("MT_EXIT %02d"),Number));
            if(Number<6){++Number;return Next(E::Select);}
            if(!bScout && !FParse::Param(FCommandLine::Get(),TEXT("MTShot")))
            {
                Peak=Stroke=Yaw=Height=0;
                bScout=true;
                return Next(E::Select);
            }
            if(bScout)Test->AddInfo(FString::Printf(TEXT("MT_SCOUT ground %.2f m hop %.2f m height %.2f m landed and exited"),Range,N->FlightDistance(),Height));
            Cleanup();return true;
        }
        return Fail(TEXT("unknown state"));
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyMantisTrip,"Odyssey.Mantis.G1",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseyMantisTrip::RunTest(const FString&)
{
    auto Trip=MakeShared<MantisTest::FTrip>();
    Trip->Test=this;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Trip](){return Trip->Tick();}));
    return true;
}
#endif
