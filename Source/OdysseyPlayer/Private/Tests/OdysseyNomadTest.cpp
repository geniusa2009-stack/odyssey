// Single Earth Command fixture. Only the start position is set by transform.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "OdysseyNomad.h"
#include "OdysseyDrone.h"
#include "OdysseyPlayerCharacter.h"
#include "OdysseyGameMode.h"
#include "OdysseyInputRouter.h"
#include "OdysseyInteractorComponent.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyAvatarComponent.h"
#include "Components/StaticMeshComponent.h"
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

namespace NomadTest
{
using Act=EOdysseyControlAction;
using Axis=EOdysseyVehicleAxis;
enum class E {Approach,Open,Clear,Select,Stair,Inside,Seat,Mission,Sit,Inspect,Cameras,Power,ModeCheck,CrabCheck,Settle,Assist,Drive,Brake,Reverse,Stop,Leave,Stand,Reopen,Return,Outside,Done,RoundRear,AtBay,Extend,Deploy,Recover,Retract,Stowed};

struct FTrip
{
    FAutomationTestBase* Test=nullptr;
    TWeakObjectPtr<AOdysseyNomad> N;
    TWeakObjectPtr<AOdysseyPlayerController> PC;
    TWeakObjectPtr<AOdysseyPlayerCharacter> Hero;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Course;
    E Stage=E::Approach;
    int32 Number=1;
    int32 Changes=0,FitIndex=0;
    bool bSecond=false,bRiding=false,bAdvanced=false,bModesChecked=false;
    bool bFlagship=false;
    double MinLimit=100.,TrimPeak=0.,AutoLiftPeak=0.;
    double PeakLift=0.,CrabYaw=0.;
    FTransform CrabOrigin;
    double WheelSteer(int32 I) const
    {
        const auto AxisY=N->GetPiecePose(FName(*FString::Printf(TEXT("Wheel%d"),I))).GetRotation().GetRightVector();
        return FMath::RadiansToDegrees(FMath::Atan2(-AxisY.X,AxisY.Y));
    }
    void AimAtKey(double X,double Y,double Z)
    {
        Cam()->Recenter();
        const auto Aim=FVector(X-126.,Y+76.,Z-156.).Rotation();
        Cam()->AddLookInput(FVector2D(Aim.Yaw,Aim.Pitch));
    }
    TWeakObjectPtr<UStaticMesh> SampleTray;
    TSet<FName> Views;
    double RockStroke=0,LipStroke=0;
    double Boot=FPlatformTime::Seconds(),Since=0,Start=0,Heading=0,Peak=0,Pitch=0,Stroke=0;
    bool bIssued=false,bCaptured=false;
    FString PoseDir;
    AOdysseyPlayerCameraManager* Cam()const{return CastChecked<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager);}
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
        Test->AddError(FString::Printf(TEXT("Nomad step %d crew %02d: %s. Local %s speed %.2f hatch %.2f camera %s"),
            int32(Stage),Number,*Reason,*Local().ToString(),N->GetSpeedMs(),N->HatchFraction(),*Cam()->GetActiveProfileId().ToString()));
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
    bool Station(FName Key,E To)
    {
        if (!bIssued)
        {
            if (Cam()->GetActiveProfileId()!=TEXT("char_first")) {Cam()->SetProfile(TEXT("char_first"));return false;}
            if (Cam()->IsBlending()) return false;
            FVector Eye;FRotator R;PC->GetPlayerViewPoint(Eye,R);
            for (TActorIterator<AOdysseyNomadPanel> It(N->GetWorld());It;++It)
                if (It->GetOwner()==N.Get() && It->Station==Key) PC->SetControlRotation((It->GetActorLocation()-Eye).Rotation());
            Hero->Interactor->RescanNow();
            auto* Panel=Cast<AOdysseyNomadPanel>(Hero->Interactor->GetFocusedLocal());
            if (!Panel || Panel->Station!=Key) return false;
            FText Why;
            if (!Panel->CanInteract(Hero.Get(),Why)) return Fail(Why.ToString());
            const int32 Before=Hero->Interactor->GetLocalInteractions();
            PC->InputRouter->DispatchAction(Act::Interact);
            if (Before==Hero->Interactor->GetLocalInteractions()) return Fail(TEXT("No physical panel interaction"));
            bIssued=true;
        }
        if (Key==TEXT("Survey") || Key==TEXT("Passenger")) return Next(To);
        return N->HatchFraction()>.999f?Next(To):false;
    }
    void Obstacle(const TCHAR* Name,bool Rock,FVector Pos,FVector Size,double Grade)
    {
        auto* Ground=NewObject<UStaticMeshComponent>(N->GetWorld()->GetWorldSettings(),FName(Name));
        Ground->SetMobility(EComponentMobility::Movable);
        Ground->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Rock?TEXT("/Engine/BasicShapes/Sphere.Sphere"):TEXT("/Engine/BasicShapes/Cube.Cube")));
        Ground->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Ground->SetCollisionResponseToAllChannels(ECR_Block);
        Ground->SetWorldTransform(FTransform(FRotator(Grade,0,0),N->GetActorLocation()+Pos-FVector(0,0,79),Size/100));
        Ground->RegisterComponent();
        Course.Add(Ground);
    }
    bool Tick()
    {
        if (!N.IsValid())
        {
            if (FPlatformTime::Seconds()-Boot>100) {Test->AddError(TEXT("Nomad or Earth Command unavailable"));return true;}
            for (const auto& C:GEngine->GetWorldContexts())
            {
                auto* W=C.World();
                if (!W || !W->IsGameWorld() || W->GetTimeSeconds()<3) continue;
                PC=Cast<AOdysseyPlayerController>(W->GetFirstPlayerController());
                Hero=PC.IsValid()?Cast<AOdysseyPlayerCharacter>(PC->GetPawn()):nullptr;
                if (!Hero.IsValid() || !Hero->Avatar->HasCrewBody()) continue;
                for (TActorIterator<AOdysseyNomad> It(W);It;++It) N=*It;
            }
            if (!N.IsValid()) return false;
            if (N->IsFlagship()!=bFlagship || N->IsThirdGeneration()!=(bAdvanced && !bFlagship) || N->HasMissionStation()!=bSecond ||
                N->PieceCount()!=(bFlagship?30:bAdvanced?32:bSecond?36:44)) return Fail(TEXT("Missing modules or incorrect generation"));
            if (bSecond)
            {
                if (!N->WheelsSupported()) return Fail(TEXT("Initial wheel contact"));
                Test->AddInfo(bFlagship ? TEXT("NM_SPAWN G4 30 modules, 4 of 4 wheels supported") :
                    bAdvanced ? TEXT("NM_SPAWN G3 32 modules, 4 of 4 wheels supported") :
                    TEXT("NM_SPAWN G2 36 modules, 4 of 4 wheels supported"));
                if (bAdvanced)
                {
                    FCollisionQueryParams Q(SCENE_QUERY_STAT(NomadG3Body),false,Hero.Get());
                    auto Blocked=[&](FVector Point)
                    {
                        return N->GetWorld()->OverlapBlockingTestByChannel(N->GetActorTransform().TransformPosition(Point),
                            FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(3),Q);
                    };
                    if (!Blocked({0,0,19}) || !Blocked({-43,-151,110}) || !Blocked({124,-76,97}) ||
                        !Blocked({124,76,97}) || !Blocked({286,0,61}) || !Blocked({-302,0,95}) ||
                        !Blocked({210,173,0}) || Blocked({41,0,115})) return Fail(TEXT("Cabin collision proxies"));
                    Test->AddInfo(TEXT("NM_HULL floor door seats body payload wheel and free aisle"));
                }
                UStaticMeshComponent* Pod=nullptr;
                TInlineComponentArray<UStaticMeshComponent*> Parts(N.Get());
                for (auto* Item:Parts)
                {
                    if (Item->GetFName()==TEXT("Science")) Pod=Item;
                    if (Item->GetFName()==TEXT("Tray")) SampleTray=Item->GetStaticMesh();
                }
                if (!Pod || !SampleTray.IsValid() || Pod->GetAttachParent()!=N->PayloadInterface.Get()) return Fail(TEXT("Science rails"));
                UStaticMesh* Original=Pod->GetStaticMesh();
                if ((bAdvanced && !N->HasLatchedPayload()) || !Original || !N->SetMissionPayload(SampleTray.Get()) || Pod->GetStaticMesh()!=SampleTray.Get() ||
                    !N->SetMissionPayload(nullptr) || Pod->GetStaticMesh()!=Original) return Fail(TEXT("Payload swap"));
                Test->AddInfo(TEXT("NM_SCIENCE dock, exchange and restore"));
            }
            FParse::Value(FCommandLine::Get(),TEXT("NomadOutput="),PoseDir);
            // Optional short render pass after the six-character validation.
            if (FParse::Param(FCommandLine::Get(),TEXT("NomadPhotoRun"))) Number=6;
            Hero->EnableInput(PC.Get());
            Hero->SetActorLocation(N->GetActorTransform().TransformPosition(FVector(79,-485,24)),false,nullptr,ETeleportType::TeleportPhysics);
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
        switch(Stage)
        {
        case E::Approach:return Walk(69,-269,E::Open);
        case E::Open:return Station(TEXT("Port"),E::Clear);
        case E::Clear:return Walk(-43,-320,E::Select);
        case E::Select:
            if (!bIssued)
            {
                bRiding=bSecond;
                FitIndex=0;
                Avatar->SelectCrew(Number);
                Avatar->Wear(EOdysseyOutfit::EVA,EOdysseyHelmet::Sealed);
                bIssued=true;
            }
            if (T<.32 || Avatar->GetCrewNumber()!=Number || Avatar->GetHelmet()!=EOdysseyHelmet::Sealed) return false;
            PC->SetControlRotation(FRotator(0,90,0));
            return Next(E::Stair);
        case E::Stair:
            if (bAdvanced && !bIssued)
            {
                if (N->HatchFraction()<.999 || N->GetPiecePose(TEXT("PortHatch")).GetRotation().GetAngle()<1.5)
                    return Fail(TEXT("Hatch travel"));
                for (int32 I=0;I<4;++I)
                {
                    const auto Step=N->GetPiecePose(FName(*FString::Printf(TEXT("Tread%d"),I)));
                    if (FVector::Dist(Step.GetLocation(),FVector(-43,-171.-30.5*I,1.-20.*I))>1)
                        return Fail(TEXT("Stair extension"));
                }
                Test->AddInfo(FString::Printf(TEXT("NM_ENTRY %02d hatch open four treads deployed"),Number));
                bIssued=true;
            }
            return Walk(-43,-114,E::Inside);
        case E::Inside:
            if (Local().Z<103 || Local().Z>127) return Fail(TEXT("step or floor height"));
            return Walk(-43,0,E::Seat);
        case E::Seat:return Walk(45,0,bRiding?E::Mission:E::Sit);
        case E::Mission:return Station(TEXT("Passenger"),E::Sit);
        case E::Sit:
            if (!bIssued && !bRiding)
            {
                PC->SetControlRotation(FRotator(0,0,0));
                if (!Router->DispatchAction(Act::EnterExit)) return Fail(TEXT("possession denied"));
                bIssued=true;
            }
            if (PC->GetPawn()!=N.Get()) return false;
            if (T<2.27 || N->GetOccupant()!=Hero.Get() || Hero->GetAttachParentActor()!=N.Get()) return Fail(TEXT("seat transit"));
            if (N->InMissionSeat()!=bRiding) return Fail(TEXT("Incorrect occupied seat"));
            if (bAdvanced && bRiding && (N->HandleAction(Act::EngineToggle) || N->HandleAction(Act::ModeCycle) ||
                N->HandleAction(Act::ReverseToggle) || N->SetCrab(true) || N->IsEngineRunning()))
                return Fail(TEXT("Mission drive command accepted"));
            if (bRiding && (N->HandleAction(Act::ParkingBrakeToggle) || !N->IsParkingBrakeOn())) return Fail(TEXT("Passenger drive lock"));
            Cam()->SetProfile(TEXT("cockpit"));
            return Next(E::Inspect);
        case E::Inspect:
        {
            const EOdysseyOutfit Wear[]={EOdysseyOutfit::EVA,EOdysseyOutfit::Base,EOdysseyOutfit::Flight};
            if (T<(FitIndex?.60:2.1) || Cam()->IsBlending()) return false;
            if (bSecond && (Avatar->GetOutfit()!=Wear[FitIndex] ||
                Avatar->GetHelmet()!=(FitIndex==0?EOdysseyHelmet::Sealed:EOdysseyHelmet::Off))) return false;
            if (N->HatchFraction()>.01f || Hero->IsHidden() || !PC->HiddenPrimitiveComponents.Contains(Avatar->GetHead())) return Fail(TEXT("seat isolation"));
            auto Joint=[&](FName K){return N->GetActorTransform().InverseTransformPosition(Body->GetSocketLocation(K));};
            const FVector Eye=(Joint(TEXT("eye_l"))+Joint(TEXT("eye_r")))*.5;
            const double CameraError=FVector::Dist(N->GetActorTransform().TransformPosition(Eye),Cam()->GetCameraLocation());
            const double Hip=FVector::Dist(Body->GetSocketLocation(TEXT("pelvis")),N->GetSeatTransform().GetLocation());
            double Reach=0,FootError=0;
            for (int32 I=0;I<2;++I)
            {
                Reach=FMath::Max(Reach,FVector::Dist(Body->GetSocketLocation(I?TEXT("middle_01_r"):TEXT("middle_01_l")),N->PilotGripWorld(I==1)));
                const FVector Foot=Joint(I?TEXT("foot_r"):TEXT("foot_l"));
                FootError=FMath::Max(FootError,FVector::Dist(Foot,FVector(171,(bRiding?76:-76)+(I?14:-14),32)));
            }
            if (bAdvanced)
            {
                double Knee=100.,Shoulder=100.;
                for (int32 Side=0;Side<2;++Side)
                {
                    // Measured in the vehicle frame from animated joints. Allow for boots, knee pad and sleeve.
                    Knee=FMath::Min(Knee,178.5-Joint(Side?TEXT("calf_r"):TEXT("calf_l")).X-9.);
                    Shoulder=FMath::Min(Shoulder,144.-FMath::Abs(Joint(Side?TEXT("upperarm_r"):TEXT("upperarm_l")).Y)-11.);
                }
                if (Knee<=0 || Shoulder<=0 || Eye.Z<146. || Eye.Z+18.>221. ||
                    FMath::Abs(Eye.Y-(bRiding?76.:-76.))>6.) return Fail(TEXT("Seat envelope"));
                Test->AddInfo(FString::Printf(TEXT("NM_CLEAR %02d %s %d knee %.2f shoulder %.2f roof %.2f cm"),
                    Number,bRiding?TEXT("MISSION"):TEXT("DRIVER"),FitIndex,Knee,Shoulder,221.-Eye.Z-18.));
            }
            if (bSecond)
            {
                const TCHAR* Uniform=FitIndex==0?TEXT("EVA"):FitIndex==1?TEXT("BASE"):TEXT("FLIGHT");
                Test->AddInfo(FString::Printf(TEXT("NM_OUTFIT %02d %s %s hand %.2f foot %.2f hip %.2f camera %.2f helmet_margin %.2f cm"),
                    Number,bRiding?TEXT("MISSION"):TEXT("DRIVER"),Uniform,Reach,FootError,Hip,CameraError,223-Eye.Z-18));
            }
            if (!bRiding && FitIndex==0) Test->AddInfo(FString::Printf(TEXT("NM_FIT %02d hand %.2f foot %.2f hip %.2f camera %.2f helmet_margin %.2f cm"),Number,Reach,FootError,Hip,CameraError,223-Eye.Z-18));
            if (Reach>3 || FootError>6 || Hip>14 || CameraError>5 || Eye.Z+18>223) return Fail(TEXT("crew fit"));
            if (bSecond && FitIndex<2)
            {
                Avatar->Wear(Wear[++FitIndex],EOdysseyHelmet::Off);
                return Next(E::Inspect);
            }
            if (bRiding || Number!=6) return Next(E::Leave);
            if (!bSecond) Avatar->Wear(EOdysseyOutfit::Flight,EOdysseyHelmet::Off);
            return Next(E::Cameras);
        }
        case E::Cameras:
            if (Cam()->IsBlending() || T<.68*(Changes+1)) return false;
            Views.Add(Cam()->GetActiveProfileId());
            if (Cam()->GetActiveProfileId()==TEXT("passenger") &&
                (PC->HiddenPrimitiveComponents.Contains(Avatar->GetHead()) ||
                FVector::Dist(N->GetActorTransform().TransformPosition(FVector(126,76,156)),Cam()->GetCameraLocation())>5))
                return Fail(TEXT("passenger sightline"));
            if (Changes++<8 && (Views.Num()<6 || Cam()->GetActiveProfileId()!=TEXT("cockpit")))
            {
                if (!Router->DispatchAction(Act::CycleCamera)) return Fail(TEXT("camera switch"));
                return false;
            }
            for (const FName Required : {FName("cockpit"), FName("chase"), FName("orbit"), FName("cinematic"), FName("passenger"), FName("wheel")})
                if (!Views.Contains(Required)) return Fail(TEXT("missing cameras"));
            if (Cam()->GetActiveProfileId()!=TEXT("cockpit")) return Fail(TEXT("camera cycle"));
            // Frame the port side while the vehicle crosses the arc in the existing orbit view.
            Cam()->SetProfile(TEXT("orbit"));
            Cam()->Recenter();
            Cam()->AddLookInput(FVector2D(133,2));
            if (!Router->DispatchAction(Act::LightsToggle) || !N->AreLightsOn()) return Fail(TEXT("terrain lamps"));
            if (!Router->DispatchAction(Act::EngineToggle)) return Fail(TEXT("power"));
            return Next(E::Power);
        case E::Power:
            if (!N->IsEngineRunning()) return false;
            if (N->IsParkingBrakeOn()) Router->DispatchAction(Act::ParkingBrakeToggle);
            if (bAdvanced && !bModesChecked)
            {
                Cam()->SetProfile(TEXT("cockpit"));
                return Next(E::ModeCheck);
            }
            // A temporary local proving strip on the existing apron, removed with this test.
            Obstacle(TEXT("NomadGradeUp"),false,{1010,0,-14},{400,690,52},3.5);
            Obstacle(TEXT("NomadGradeDown"),false,{1410,0,-14},{400,690,52},-3.5);
            Obstacle(TEXT("NomadRock"),true,{1890,-173,0},{122,117,28},0);
            Obstacle(TEXT("NomadLip"),false,{2200,180,2},{82,147,12},0);
            Start=N->GetDistanceTravelledM();Heading=N->GetActorRotation().Yaw;
            return Next(E::Drive);
        case E::ModeCheck:
            if (Cam()->IsBlending() || T<1.) return false;
            if (!bIssued)
            {
                AimAtKey(178.65,-7.7,91.7);
                bIssued=true;
                return false;
            }
            if (T<1.25) return false;
            if (N->HasFourWheelSteering())
            {
                Router->DispatchAction(Act::Interact);
                if (N->HasFourWheelSteering()) return Fail(TEXT("Cockpit steering override"));
            }
            Input.Axes[int32(Axis::Steer)]=.24f;
            if (T<1.89) return false;
            if (FMath::Abs(WheelSteer(1))<1. || FMath::Abs(WheelSteer(3))>.35)
                return Fail(TEXT("Front axle isolation"));
            AimAtKey(178.65,-7.7,91.7);
            return Next(E::CrabCheck);
        case E::CrabCheck:
            if (T<.15) return false;
            if (!bIssued)
            {
                Router->DispatchAction(Act::Interact);
                if (!N->HasFourWheelSteering()) return Fail(TEXT("Unable to restore 4WS"));
                bIssued=true;
            }
            if (T<.56) return false;
            if (!N->IsCrabbing())
            {
                if (WheelSteer(1)*WheelSteer(3)>=-.2) return Fail(TEXT("Rear axle counter-steer"));
                Cam()->Recenter();
                CrabYaw=N->GetActorRotation().Yaw;
                CrabOrigin=N->GetActorTransform();
                Router->DispatchAction(Act::ModeCycle);
                Router->DispatchAction(Act::StabilizeToggle);
                if (!N->IsCrawling() || !N->IsCrabbing()) return Fail(TEXT("Crab and crawl selection"));
            }
            // Use a deliberate pedal input above the low-range rolling-resistance threshold.
            Input.Axes[int32(Axis::Forward)]=.86f;
            PeakLift=FMath::Max(PeakLift,double(N->ActiveRideHeight()-79.f));
            if (T<1.37) return false;
            if (FMath::Abs(CrabOrigin.InverseTransformPosition(N->GetActorLocation()).Y)<.3 || PeakLift<2.8 || N->WheelOffset(1)>-1.8 || FMath::Abs(WheelSteer(1))<1. ||
                FMath::Abs(WheelSteer(1)-WheelSteer(3))>.5 || N->GetSpeedMs()<.06 ||
                FMath::Abs(FRotator::NormalizeAxis(N->GetActorRotation().Yaw-CrabYaw))>.5)
                return Fail(FString::Printf(TEXT("Crab travel lift %.2f offset %.2f steer %.2f %.2f"),PeakLift,
                    N->WheelOffset(1),WheelSteer(1),WheelSteer(3)));
            Test->AddInfo(FString::Printf(TEXT("NM_MODES front, 4WS, crab %.2f %.2f deg, crawl lift %.2f cm lateral %.2f cm"),
                WheelSteer(1),WheelSteer(3),PeakLift,CrabOrigin.InverseTransformPosition(N->GetActorLocation()).Y));
            Input.Reset();
            Router->DispatchAction(Act::StabilizeToggle);
            Router->DispatchAction(Act::ModeCycle);
            return Next(E::Settle);
        case E::Settle:
            Input.Axes[int32(Axis::Brake)]=1;
            if (T<1.45 || N->GetSpeedMs()>.03) return false;
            if (N->IsCrabbing() || !N->HasFourWheelSteering() || N->IsCrawling() || N->ActiveRideHeight()>79.1)
                return Fail(TEXT("Road mode restore"));
            Input.Reset();
            if (bFlagship)
            {
                if (N->HasExpeditionAssist()) return Fail(TEXT("Assist must be optional"));
                AimAtKey(178.65,-27.3,102.3);
                return Next(E::Assist);
            }
            Cam()->SetProfile(TEXT("orbit"));
            Cam()->Recenter();
            Cam()->AddLookInput(FVector2D(133,2));
            bModesChecked=true;
            return Next(E::Power);
        case E::Assist:
        {
            if (T<.3) return false;
            if (!bIssued)
            {
                if (!Router->DispatchAction(Act::Interact) || !N->HasExpeditionAssist()) return Fail(TEXT("Physical assist key"));
                bIssued=true;
            }
            if (T<.55) return false;
            FOdysseyHUDData Data;
            N->GetHUDData(Data);
            if (Data.Lines.Num()!=4 || !Data.Lines[0].Contains(TEXT("HDG")) || !Data.Lines[1].Contains(TEXT("AID")) ||
                !Data.Lines[2].Contains(TEXT("GROUND")) || !Data.Lines[3].Contains(TEXT("HOME")) || N->ExpeditionLimitMs()<6.)
                return Fail(TEXT("Assist governor or drive HUD"));
            Cam()->SetProfile(TEXT("orbit"));
            Cam()->Recenter();
            Cam()->AddLookInput(FVector2D(133,2));
            bModesChecked=true;
            return Next(E::Power);
        }
        case E::Drive:
        {
            const double Dist=N->GetDistanceTravelledM()-Start;
            Input.Axes[int32(Axis::Forward)]=Dist<24?.61f:.86f;
            Input.Axes[int32(Axis::Steer)]=Dist>26 && Dist<34?.35f:0;
            Peak=FMath::Max(Peak,N->GetSpeedMs());
            if (bFlagship)
            {
                if (!N->HasExpeditionAssist() || N->ExpeditionLimitMs()<=0) return Fail(TEXT("Assist disengaged"));
                MinLimit=FMath::Min(MinLimit,double(N->ExpeditionLimitMs()));
                TrimPeak=FMath::Max(TrimPeak,double(N->LevelTrimDeg()));
                AutoLiftPeak=FMath::Max(AutoLiftPeak,double(N->ActiveRideHeight()-79.f));
            }
            Pitch=FMath::Max(Pitch,FMath::Abs(N->GetActorRotation().Pitch));
            for(int32 I=0;I<4;++I) Stroke=FMath::Max(Stroke,double(FMath::Abs(N->WheelOffset(I))));
            if (Dist>16.35 && Dist<17.65) RockStroke=FMath::Max(RockStroke,double(N->WheelOffset(0)));
            if (Dist>19.45 && Dist<20.85) LipStroke=FMath::Max(LipStroke,double(N->WheelOffset(1)));
            if (Dist>30 && !bCaptured)
            {
                if (bSecond && N->SetMissionPayload(SampleTray.Get())) return Fail(TEXT("Unlatched while rolling"));
                if (bSecond) Test->AddInfo(TEXT("NM_LOAD_LOCK payload secured in motion"));
                Capture();bCaptured=true;
            }
            if (Dist<57) return false;
            Input.Reset();
            const double Yaw=FMath::Abs(FRotator::NormalizeAxis(N->GetActorRotation().Yaw-Heading));
            Test->AddInfo(FString::Printf(TEXT("NM_DRIVE %.2f m peak %.2f m/s incline %.2f deg steer %.2f deg travel %.2f cm cameras %d"),Dist,Peak,Pitch,Yaw,Stroke,Views.Num()));
            Test->AddInfo(FString::Printf(TEXT("NM_CONTACT rock_left %.2f cm lip_right %.2f cm"),RockStroke,LipStroke));
            if (bSecond && (RockStroke<4 || LipStroke<2)) return Fail(TEXT("insufficient independent wheel response"));
            if (Peak<5 || Yaw<3 || Pitch<.75 || Stroke<5) return Fail(TEXT("terrain or steering response"));
            if (bFlagship)
            {
                Test->AddInfo(FString::Printf(TEXT("NM_ASSIST floor %.2f m/s peak %.2f m/s lift %.2f cm trim %.3f deg"),
                    MinLimit,Peak,AutoLiftPeak,TrimPeak));
                if (MinLimit>5. || Peak>6.85 || AutoLiftPeak<1. || TrimPeak<.12 || TrimPeak>.43 || Pitch<2.)
                    return Fail(TEXT("Terrain governor, ride height or grade trim"));
            }
            return Next(E::Brake);
        }
        case E::Brake:
            Input.Axes[int32(Axis::Brake)]=1;
            if (N->GetSpeedMs()>.12) return false;
            Input.Reset();
            if (!Router->DispatchAction(Act::ReverseToggle) || !N->IsReversing()) return Fail(TEXT("reverse switch"));
            return Next(E::Reverse);
        case E::Reverse:
            Input.Axes[int32(Axis::Forward)]=.82;
            if (N->GetForwardSpeedMs()>-.65) return false;
            if (bAdvanced) Test->AddInfo(TEXT("NM_REVERSE braked and exceeded 0.65 m/s in reverse"));
            Input.Reset();
            return Next(E::Stop);
        case E::Stop:
            Input.Axes[int32(Axis::Brake)]=1;
            if (N->GetSpeedMs()>.08) return false;
            Input.Reset();
            Router->DispatchAction(Act::ReverseToggle);
            if (!N->IsParkingBrakeOn()) Router->DispatchAction(Act::ParkingBrakeToggle);
            if (!N->IsParkingBrakeOn()) return Fail(TEXT("parking brake"));
            Test->AddInfo(FString::Printf(TEXT("NM_EXPEDITION %.2f m, service stop, reverse and park"),N->GetDistanceTravelledM()-Start));
            return Next(E::Leave);
        case E::Leave:
            if (!Router->DispatchAction(Act::EnterExit)) return Fail(TEXT("cannot leave seat"));
            return Next(E::Stand);
        case E::Stand:
            if (PC->GetPawn()!=Hero.Get() || Hero->GetAttachParentActor() || !Hero->GetActorEnableCollision()) return false;
            if (FVector::Dist(Local(),FVector(41,0,115))>12) return Fail(TEXT("missed aisle"));
            if (bRiding)
            {
                if (N->InMissionSeat()) return Fail(TEXT("Mission seat latch"));
                Test->AddInfo(FString::Printf(TEXT("NM_PASSENGER %02d mission seat and aisle"),Number));
                FitIndex=0;bRiding=false;
                Avatar->Wear(EOdysseyOutfit::EVA,EOdysseyHelmet::Sealed);
                return Next(E::Seat);
            }
            return Next(E::Reopen);
        case E::Reopen:return Station(TEXT("Inside"),E::Return);
        case E::Return:return Walk(-43,0,E::Outside);
        case E::Outside:return Walk(-43,-320,E::Done);
        case E::Done:
            if (Local().Z>28 || !Hero->GetCharacterMovement()->IsMovingOnGround()) return false;
            Test->AddInfo(FString::Printf(TEXT("NM_EGRESS %02d returned to apron"),Number));
            if (Number<6) {++Number;return Next(E::Select);}
            return Next(E::RoundRear);
        case E::RoundRear:return Walk(-429,-308,E::AtBay);
        case E::AtBay:return Walk(-419,-169,E::Extend);
        case E::Extend:return Station(TEXT("Survey"),E::Deploy);
        case E::Deploy:
            if (N->BayFraction()<1) return false;
            if (FMath::Abs(N->GetPiecePose(TEXT("Tray")).GetLocation().X+418)>1)
                return Fail(TEXT("pallet travel"));
            return Station(TEXT("Survey"),E::Recover);
        case E::Recover:
        {
            auto* Scout=Cast<AOdysseyDrone>(PC->GetPawn());
            if (!Scout || !Scout->IsEngineRunning() || T<1.7) return false;
            const FVector Pad=N->GetActorTransform().TransformPosition(FVector(-418,0,186.6));
            if (FVector::Dist(Pad,Scout->GetActorLocation())>6 || Hero->GetAttachParentActor())
                return Fail(TEXT("drone pad support or operator"));
            if (!Router->DispatchAction(Act::EnterExit)) return Fail(TEXT("drone release"));
            return Next(E::Retract);
        }
        case E::Retract:
            if (PC->GetPawn()!=Hero.Get() || T<.9) return false;
            return Station(TEXT("Survey"),E::Stowed);
        case E::Stowed:
            if (N->BayFraction()>.001) return false;
            Test->AddInfo(TEXT("NM_BAY extended, remote control, pad support, release, stowed"));
            Cleanup();return true;
        default:return Fail(TEXT("unknown test stage"));
        }
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyNomadTrip,"Odyssey.Nomad.G1",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseyNomadTrip::RunTest(const FString&)
{
    auto Trip=MakeShared<NomadTest::FTrip>();
    Trip->Test=this;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Trip](){return Trip->Tick();}));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyNomadSecond,"Odyssey.Nomad.G2",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseyNomadSecond::RunTest(const FString&)
{
    auto Trip=MakeShared<NomadTest::FTrip>();
    Trip->Test=this;
    Trip->bSecond=true;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Trip](){return Trip->Tick();}));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyNomadThird,"Odyssey.Nomad.G3",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseyNomadThird::RunTest(const FString&)
{
    auto Trip=MakeShared<NomadTest::FTrip>();
    Trip->Test=this;
    Trip->bSecond=true;
    Trip->bAdvanced=true;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Trip](){return Trip->Tick();}));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyNomadFlagship,"Odyssey.Nomad.G4",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseyNomadFlagship::RunTest(const FString&)
{
    auto Trip=MakeShared<NomadTest::FTrip>();
    Trip->Test=this;
    Trip->bSecond=true;
    Trip->bAdvanced=true;
    Trip->bFlagship=true;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Trip](){return Trip->Tick();}));
    return true;
}
#endif
