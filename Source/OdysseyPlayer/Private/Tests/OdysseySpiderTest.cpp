// Single Earth Command fixture. Only the start position is set by transform.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "OdysseySpider.h"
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
#include "Materials/MaterialInterface.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "Tests/AutomationCommon.h"

namespace SpiderTest
{
using Act=EOdysseyControlAction;
using Axis=EOdysseyVehicleAxis;
using Mode=AOdysseySpider::Terrain;
enum class E {Approach,Open,Clear,Select,Stair,Inside,Sit,Inspect,Cameras,Power,Drive,Brake,Active,Crawl,Step,Bridge,Slope,Halt,Leave,Stand,Outside,Done,Photo};

struct FTrip
{
    FAutomationTestBase* Test=nullptr;
    TWeakObjectPtr<AOdysseySpider> N;
    TWeakObjectPtr<AOdysseyPlayerController> PC;
    TWeakObjectPtr<AOdysseyPlayerCharacter> Hero;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Course;
    E Stage=E::Approach;
    int32 Number=1;
    bool bMission=false;
    int32 Changes=0;
    FVector Origin=FVector::ZeroVector,LastPosition=FVector::ZeroVector;
    FRotator Heading=FRotator::ZeroRotator;
    double Since=0,Boot=FPlatformTime::Seconds(),InitialYaw=0,CrabYaw=0;
    double Peak=0,Stroke=0,MaxSlope=0,MaxBank=0,MinArm=1e3,MaxArm=0,MinStroke=1e3,MaxStroke=0,MaxMotion=0,MinClear=1e3;
    double MaxContactError=0,MaxWheelMotion=0;
    FVector LastHubs[4]={};
    bool bIssued=false,bPhoto=false,bNormal=false,bFour=false,bCrab=false,bCrawl=false,bStep=false,bBridge=false;
    int32 Kit=0,Planted=0,SupportFrames=0;
    TSet<FName> Views;
    FString PoseDir;
    AOdysseyPlayerCameraManager* Cam()const{return CastChecked<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager);}
    void Capture(const TCHAR* Frame)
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
        if (!FFileHelper::SaveStringToFile(Csv,*FPaths::Combine(PoseDir,FString(Frame)+TEXT(".csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            Test->AddError(TEXT("Could not store pose trace"));

        if (bPhoto)
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(PoseDir,TEXT("Gameplay.png")),true,false);
    }
    void Cleanup()
    {
        if (PC.IsValid()) PC->InputRouter->TestInput().Reset();
        for (auto& Item:Course) if(Item.IsValid()) Item->DestroyComponent();
    }
    bool Fail(FString Reason)
    {
        Test->AddError(FString::Printf(TEXT("Spider step %d crew %02d: %s. Local %s speed %.2f hatch %.2f camera %s"),
            int32(Stage),Number,*Reason,*Local().ToString(),N->GetSpeedMs(),N->DoorFraction(),*Cam()->GetActiveProfileId().ToString()));
        Test->AddError(FString::Printf(TEXT("progress %.3f world %s support %d moving %d placements %d lock %d, ride %.2f, grade %.2f cross %.2f"),Distance(),*N->GetActorLocation().ToString(),N->SupportCount(),N->FootInMotion(),N->Planted(),int(N->RailLocked()),N->RideCm(),N->LongSlopeDeg(),N->GradeDeg()));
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
            for (TActorIterator<AOdysseySpiderAccess> It(N->GetWorld());It;++It)
                if (It->GetOwner()==N.Get()) PC->SetControlRotation((It->GetActorLocation()-Eye).Rotation());
            Hero->Interactor->RescanNow();
            auto* Panel=Cast<AOdysseySpiderAccess>(Hero->Interactor->GetFocusedLocal());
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
        auto* Ground=NewObject<UStaticMeshComponent>(N->GetWorld()->GetWorldSettings(),FName(*(FString(Name)+(bMission?TEXT("_B"):TEXT("_A")))));
        Ground->SetMobility(EComponentMobility::Movable);
        Ground->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Rock?TEXT("/Engine/BasicShapes/Sphere.Sphere"):TEXT("/Engine/BasicShapes/Cube.Cube")));
        if(auto* Finish=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Vehicles/Spider/G1/Finishes/MI_SP1_Graphite")))
            Ground->SetMaterial(0,Finish);
        Ground->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Ground->SetCollisionResponseToAllChannels(ECR_Block);
        Ground->SetWorldTransform(FTransform(Heading.Quaternion()*FRotator(0,0,-Grade).Quaternion(),Origin+Heading.RotateVector(Pos),Size/100));
        Ground->RegisterComponent();
        Course.Add(Ground);
    }
    double Distance()const{return Heading.UnrotateVector(N->GetActorLocation()-Origin).X*.01;}
    void CourseAtRest()
    {
        Heading=FRotator(0,N->GetActorRotation().Yaw,0);
        Origin=N->GetActorLocation()-FVector(0,0,N->RideCm());
        LastPosition=N->GetActorLocation();
        Planted=N->Planted();
        bCrawl=bStep=bBridge=false;
        Stroke=MaxSlope=MaxBank=0;
        if(bPhoto)
        {
            Obstacle(TEXT("Ledge"),false,{712,0,29},{590,1024,98},0);
            return;
        }
        if(bMission)Obstacle(TEXT("Floor"),false,{635,0,-20},{2070,1120,40},0);
        Obstacle(TEXT("RockA"),true,{452,-313,-51},{142,142,142},0);
        Obstacle(TEXT("RockB"),true,{527,307,-65},{168,168,168},0);
        Obstacle(TEXT("RockC"),true,{901,-319,-69},{240,240,240},0);
        Obstacle(TEXT("Ledge"),false,{2310,0,28},{1280,1150,100},0);
        // A 65 cm void between independent collision solids. No bridge collider.
        Obstacle(TEXT("FarBank"),false,{3347.5,0,28},{665,1150,100},0);
        // Ease into and out of a banked qualification bed over eight metres.
        for(int I=0;I<70;++I)
        {
            const double K=FMath::Min(1.,FMath::Min((I+1)/20.,(70-I)/20.));
            Obstacle(*FString::Printf(TEXT("Camber%02d"),I),false,{3690.+20*I,0.,54.+87*K},{20,1080,48},10*K);
        }
        Obstacle(TEXT("Crown"),false,{5490,0,28},{820,1150,100},0);
    }
    FString CheckTravel()
    {
        const int Swing=N->FootInMotion();
        const double Motion=FVector::Distance(N->GetActorLocation(),LastPosition);
        LastPosition=N->GetActorLocation();
        MaxMotion=FMath::Max(MaxMotion,Motion);
        MinClear=FMath::Min(MinClear,double(N->Clearance()));
        if(Motion>FMath::Max(5.,650.*N->GetWorld()->GetDeltaSeconds()) || N->Overturned() || MinClear<3)
            return FString::Printf(TEXT("stability %.2f cm, clearance %.2f"),Motion,MinClear);
        float Total=0;
        for(int I=0;I<4;++I)
        {
            const auto& L=N->Limb(I);
            MinArm=FMath::Min(MinArm,double(L.Bend));MaxArm=FMath::Max(MaxArm,double(L.Bend));
            MinStroke=FMath::Min(MinStroke,double(L.Stroke));MaxStroke=FMath::Max(MaxStroke,double(L.Stroke));
            if(L.bLimited || L.Bend<40 || L.Bend>135 || L.Stroke<=0 || L.Stroke>68.7 || FMath::Abs(L.Yaw)>23.01 ||
                (I!=Swing && !L.bContact) || L.Hub.ContainsNaN() || L.Knee.ContainsNaN())
                return FString::Printf(TEXT("limb %d bend %.2f span %.2f stroke %.2f offset %.2f contact %d"),I,L.Bend,L.Extension,L.Stroke,L.Offset,int(L.bContact));
            const auto Wheel=N->PartPose(FName(*FString::Printf(TEXT("Wheel%d"),I)));
            const FVector Center=N->GetActorTransform().TransformPosition(Wheel.GetLocation());
            if(!LastHubs[I].IsNearlyZero())
            {
                const double Step=FVector::Distance(Center,LastHubs[I]);
                MaxWheelMotion=FMath::Max(MaxWheelMotion,Step);
                if(Step>FMath::Max(8.,450.*N->GetWorld()->GetDeltaSeconds()))return TEXT("wheel discontinuity");
            }
            LastHubs[I]=Center;
            if(I!=Swing)
            {
                FCollisionQueryParams Params(SCENE_QUERY_STAT(SpiderConfirm),false,N.Get());
                Params.AddIgnoredActor(Hero.Get());
                FHitResult Hit;
                if(!N->GetWorld()->SweepSingleByChannel(Hit,Center+FVector(0,0,108),Center-FVector(0,0,32),
                    FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(77),Params) || Hit.bStartPenetrating)
                    return TEXT("missing wheel support");
                MaxContactError=FMath::Max(MaxContactError,FMath::Abs(Hit.Location.Z-Center.Z));
                if(MaxContactError>3.5)return FString::Printf(TEXT("contact residual %.2f cm"),MaxContactError);
            }
            Total+=L.Load;
        }
        if(FMath::Abs(Total-1)>.005 || N->SupportCount()!=(Swing<0?4:3))return TEXT("weight transfer");
        ++SupportFrames;
        return FString();
    }
    bool Tick()
    {
        if (!N.IsValid())
        {
            if (FPlatformTime::Seconds()-Boot>100) {Test->AddError(TEXT("Spider or Earth Command unavailable"));return true;}
            for (const auto& C:GEngine->GetWorldContexts())
            {
                auto* W=C.World();
                if (!W || !W->IsGameWorld() || W->GetTimeSeconds()<3) continue;
                PC=Cast<AOdysseyPlayerController>(W->GetFirstPlayerController());
                Hero=PC.IsValid()?Cast<AOdysseyPlayerCharacter>(PC->GetPawn()):nullptr;
                if (!Hero.IsValid() || !Hero->Avatar->HasCrewBody()) continue;
                for (TActorIterator<AOdysseySpider> It(W);It;++It) N=*It;
            }
            if (!N.IsValid()) return false;
            if(N->ModuleCount()!=36 || !N->Supported())return Fail(TEXT("assembly / four contacts"));
            Test->AddInfo(TEXT("SP_SPAWN 36 modules, 4 contacts"));
            FParse::Value(FCommandLine::Get(),TEXT("SpiderOutput="),PoseDir);
            bPhoto=FParse::Param(FCommandLine::Get(),TEXT("SPShot"));
            if(bPhoto)Number=6;
            Hero->EnableInput(PC.Get());
            Hero->SetActorLocation(N->GetActorTransform().TransformPosition(FVector(-101,-393,49)),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(0,90,0));
            Cam()->SetProfile(TEXT("char_first"));
            return Next(E::Approach);
        }
        const double T=N->GetWorld()->GetTimeSeconds()-Since;
        if (T>41) return Fail(TEXT("timeout"));
        auto* Avatar=Hero->Avatar.Get();
        auto* Body=Hero->GetMesh();
        auto* Router=PC->InputRouter.Get();
        auto& Input=Router->TestInput();
        const double Dist=Distance();
        auto ToMode=[&](Mode Desired)
        {
            for(int J=0;J<5 && N->Mode()!=Desired;++J)
                if(!Router->DispatchAction(Act::ModeCycle))return false;
            return N->Mode()==Desired;
        };
        if(Stage>=E::Active && Stage<=E::Halt)
        {
            const FString Fault=CheckTravel();
            if(!Fault.IsEmpty())return Fail(Fault);
        }
        switch(Stage)
        {
        case E::Approach:return Walk(-101,-295,E::Open);
        case E::Open:return Station(E::Clear);
        case E::Clear:
            if(N->PartPose(TEXT("Port")).GetRotation().GetAngle()<1.51 ||
                N->PartPose(TEXT("Board")).GetLocation().Y>-169)return Fail(TEXT("canopy / board"));
            Test->AddInfo(TEXT("SP_OPEN port panel, hinge and tread"));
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
            return Walk(7,-258,E::Stair);
        case E::Stair:return Walk(7,-175,E::Inside);
        case E::Inside:return Walk(7,-121,E::Sit);
        case E::Sit:
            if(!bIssued)
            {
                if(Local().Z<77 || Local().Z>91)return Fail(TEXT("sill height"));
                PC->SetControlRotation(FRotator(0,N->GetActorRotation().Yaw,0));
                if(!Router->DispatchAction(Act::EnterExit))return Fail(TEXT("entry denied"));
                bIssued=true;
            }
            if(PC->GetPawn()!=N.Get())return false;
            if(T<2.27 || N->GetOccupant()!=Hero.Get() || Hero->GetAttachParentActor()!=N.Get())return Fail(TEXT("seat transit"));
            Test->AddInfo(FString::Printf(TEXT("SP_SEAT %02d %.2f seconds"),Number,T));
            Cam()->SetProfile(TEXT("cockpit"));
            return Next(E::Inspect);
        case E::Inspect:
        {
            if(T<(Kit?.51:1.68) || Cam()->IsBlending())return false;
            const EOdysseyOutfit Wear[]={EOdysseyOutfit::EVA,EOdysseyOutfit::Base,EOdysseyOutfit::Flight};
            if(Avatar->GetOutfit()!=Wear[Kit] || Avatar->GetHelmet()!=(Kit?EOdysseyHelmet::Off:EOdysseyHelmet::Sealed))return Fail(TEXT("outfit change"));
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
                FootError=FMath::Max(FootError,FVector::Dist(Foot,FVector(68,-53+(I?14:-14),8.5)));
            }
            const double Shoulder=48.-FMath::Max(FMath::Abs(Joint(TEXT("upperarm_r")).Y+53),FMath::Abs(Joint(TEXT("upperarm_l")).Y+53))-11.;
            const double Roof=171.-Eye.Z-18.;
            Test->AddInfo(FString::Printf(TEXT("SP_FIT %02d kit %d hand %.2f foot %.2f hip %.2f camera %.2f shoulder %.2f helmet %.2f cm"),
                Number,Kit,Reach,FootError,Hip,CameraError,Shoulder,Roof));
            if(Reach>3 || FootError>6 || Hip>14 || CameraError>5 || Roof<=0 || Shoulder<=0 || Eye.Z<119 || FMath::Abs(Eye.Y+53)>6)
                return Fail(FString::Printf(TEXT("seat and sightline %s"),*Eye.ToString()));
            if(Kit<2 && !bPhoto && !bMission)
            {
                Avatar->Wear(Wear[++Kit],EOdysseyHelmet::Off);
                return Next(E::Inspect);
            }
            Kit=0;
            if(Number<6)return Next(E::Leave);
            if(bMission || bPhoto)
            {
                Cam()->SetProfile(bPhoto?TEXT("cinematic"):TEXT("chase"));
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
            Test->AddInfo(TEXT("SP_CAMERAS cockpit wide chase orbit cinematic wheel"));
            Cam()->Recenter();
            {
                const auto Aim=FVector(47.8,-37.8,-75.5).Rotation();
                Cam()->AddLookInput(FVector2D(Aim.Yaw,Aim.Pitch));
            }
            return Next(E::Power);
        case E::Power:
            if(!bMission && !bPhoto && !bIssued && T>.28)
            {
                if(!Router->DispatchAction(Act::Interact))return Fail(TEXT("power key"));
                bIssued=true;
            }
            if(!N->IsEngineRunning() || T<.8)return false;
            if(N->IsParkingBrakeOn())Router->DispatchAction(Act::ParkingBrakeToggle);
            if(bPhoto)
            {
                Router->DispatchAction(Act::LightsToggle);
                CourseAtRest();
                if(!ToMode(Mode::Step))return Fail(TEXT("STEP select"));
                return Next(E::Step);
            }
            if(bMission)
            {
                if(!ToMode(Mode::Drive))return Fail(TEXT("departure"));
                if(N->IsLeveling())Router->DispatchAction(Act::StabilizeToggle);
                Router->DispatchAction(Act::SystemsToggle);
                Router->DispatchAction(Act::SystemsToggle);
                return Next(E::Brake);
            }
            Cam()->Recenter();
            if(!Router->DispatchAction(Act::LightsToggle))return Fail(TEXT("lamps"));
            Origin=N->GetActorLocation();
            InitialYaw=N->GetActorRotation().Yaw;
            return Next(E::Drive);
        case E::Drive:
        {
            using Steering=AOdysseySpider::Steering;
            Input.Axes[int32(Axis::Forward)]=.26f;
            Input.Axes[int32(Axis::Steer)]=.44f;
            Peak=FMath::Max(Peak,N->GetSpeedMs());
            const double Yaw=N->GetActorRotation().Yaw;
            const auto Front=N->Limb(1).Yaw,Rear=N->Limb(3).Yaw;
            if(T>1.35 && N->SteerMode()==Steering::Normal)
            {
                bNormal=Front>5 && FMath::Abs(Rear)<.1 && FMath::Abs(Yaw-InitialYaw)>.3;
                if(!Router->DispatchAction(Act::AutopilotToggle))return Fail(TEXT("4ws select"));
            }
            if(T>2.37 && N->SteerMode()==Steering::Four)
            {
                bFour=Front*Rear<-8;
                CrabYaw=Yaw;
                if(!Router->DispatchAction(Act::AutopilotToggle))return Fail(TEXT("crab select"));
            }
            if(T<3.8)return false;
            bCrab=Front*Rear>35 && FMath::Abs(Yaw-CrabYaw)<.2 && N->SteerMode()==Steering::Crab;
            if(!bNormal || !bFour || !bCrab || Peak<1.5)return Fail(FString::Printf(TEXT("drive %.2f steer %d %d %d"),Peak,bNormal,bFour,bCrab));
            Router->DispatchAction(Act::AutopilotToggle);
            Test->AddInfo(FString::Printf(TEXT("SP_DRIVE %.2f m/s front 4WS crab"),Peak));
            Input.Reset();
            return Next(E::Brake);
        }
        case E::Brake:
            Input.Axes[int32(Axis::Brake)]=1;
            if(N->GetSpeedMs()>.03 || T<1.65)return false;
            if(FMath::Abs(N->RideCm()-114)>1)return Fail(TEXT("reset nominal"));
            Test->AddInfo(TEXT("SP_BRAKE speed below .03 m/s"));
            CourseAtRest();
            if(!ToMode(Mode::Active) || !Router->DispatchAction(Act::SystemsToggle) || !Router->DispatchAction(Act::StabilizeToggle))return Fail(TEXT("active profile"));
            Input.Reset();
            return Next(E::Active);
        case E::Active:
            Input.Axes[int32(Axis::Forward)]=.32f;
            Stroke=FMath::Max(Stroke,FMath::Abs(N->Limb(0).Ground-N->Limb(1).Ground));
            if(Dist<3.36)return false;
            if(Stroke<9 || !N->IsLeveling() || N->RideCm()<149)return Fail(FString::Printf(TEXT("active height %.2f"),Stroke));
            Test->AddInfo(FString::Printf(TEXT("SP_ACTIVE %.2f cm differential, level, high %.1f"),Stroke,N->RideCm()));
            Stroke=0;
            if(!ToMode(Mode::Crawl))return Fail(TEXT("crawl select"));
            return Next(E::Crawl);
        case E::Crawl:
            Input.Axes[int32(Axis::Forward)]=.68f;
            Stroke=FMath::Max(Stroke,FMath::Abs(N->Limb(0).Ground-N->Limb(1).Ground));
            if(!bCrawl && Dist>6.55 && Stroke>44)
            {
                bCrawl=true;
                if(!bMission)Capture(TEXT("Crawl"));
            }
            if(Dist<11.48)return false;
            if(!bCrawl || N->GetSpeedMs()>1.25)return Fail(FString::Printf(TEXT("rock %.2f"),Stroke));
            Test->AddInfo(FString::Printf(TEXT("SP_CRAWL %.2f cm rock, speed %.2f"),Stroke,N->GetSpeedMs()));
            if(!ToMode(Mode::Step))return Fail(TEXT("step select"));
            return Next(E::Step);
        case E::Step:
            Input.Axes[int32(Axis::Forward)]=.77f;
            if(!bStep && N->FootInMotion()==0 && N->Swing()>.54 && N->Swing()<.85)
            {
                if(N->Sounding(4,2)<70 || N->Sounding(1,2)>10)return Fail(TEXT("depth plot"));
                bStep=true;
                if(!bMission)Capture(TEXT("Step"));
                if(bPhoto){Input.Reset();return Next(E::Photo);}
            }
            if(Dist<23.7)return false;
            if(!bStep || N->Planted()!=Planted+4 || N->GetActorLocation().Z-Origin.Z<205)return Fail(TEXT("ledge placement"));
            Test->AddInfo(TEXT("SP_STEP 78 cm ledge, four loaded placements"));
            if(!ToMode(Mode::Bridge))return Fail(TEXT("bridge select"));
            return Next(E::Bridge);
        case E::Bridge:
            if(!bBridge && N->FootInMotion()==0 && N->Swing()>.53 && N->Swing()<.86)
            {
                bBridge=true;
                if(!bMission)Capture(TEXT("Trench"));
            }
            if(Dist<33.56)return false;
            if(!bBridge || N->Planted()!=Planted+8)return Fail(TEXT("gap support"));
            Test->AddInfo(TEXT("SP_BRIDGE 65 cm gap, four loaded placements"));
            if(!ToMode(Mode::Active))return Fail(TEXT("bank profile"));
            return Next(E::Slope);
        case E::Slope:
            Input.Axes[int32(Axis::Forward)]=N->GetSpeedMs()<1.91?.33f:0;
            MaxSlope=FMath::Max(MaxSlope,FMath::Abs(double(N->GradeDeg())));
            MaxBank=FMath::Max(MaxBank,FMath::Abs(N->GetActorRotation().Roll));
            if(Dist<55.55)return false;
            if(MaxSlope<8.5 || MaxBank>MaxSlope*.5 || MaxBank<.65)return Fail(FString::Printf(TEXT("side slope %.2f roll %.2f"),MaxSlope,MaxBank));
            Test->AddInfo(FString::Printf(TEXT("SP_SLOPE %.2f deg roll %.2f deg"),MaxSlope,MaxBank));
            Input.Reset();
            return Next(E::Halt);
        case E::Halt:
            Input.Axes[int32(Axis::Brake)]=1;
            if(N->GetSpeedMs()>.05 || T<1.25)return false;
            Input.Reset();
            if(!N->IsParkingBrakeOn())Router->DispatchAction(Act::ParkingBrakeToggle);
            Test->AddInfo(FString::Printf(TEXT("SP_LIMITS bend %.2f %.2f stroke %.2f %.2f min_clear %.2f frame %.2f samples %d"),
                MinArm,MaxArm,MinStroke,MaxStroke,MinClear,MaxMotion,SupportFrames));
            Test->AddInfo(FString::Printf(TEXT("SP_CONTACT max error %.2f cm max wheel travel %.2f cm/frame"),MaxContactError,MaxWheelMotion));
            return Next(E::Leave);
        case E::Photo:
            if(T<.54 || FScreenshotRequest::IsScreenshotRequested())return false;
            Cleanup();return true;
        case E::Leave:
            if(!bIssued)
            {
                Cam()->Recenter();
                if(!Router->DispatchAction(Act::Interact) || !N->DoorOpening())return Fail(TEXT("open from pilot seat"));
                bIssued=true;
            }
            if(N->DoorFraction()<.999 || !N->CanUseDoor() || N->GetSpeedMs()>.1 || N->RideCm()>70.5)return false;
            if(!Router->DispatchAction(Act::EnterExit))return Fail(TEXT("seat release"));
            return Next(E::Stand);
        case E::Stand:
            if(PC->GetPawn()!=Hero.Get() || Hero->GetAttachParentActor() || !Hero->GetActorEnableCollision())return false;
            if(FVector::Dist(Local(),FVector(7,-121,88))>12)return Fail(TEXT("missed sill"));
            return Next(E::Outside);
        case E::Outside:return Walk(7,-276,E::Done);
        case E::Done:
            if(T<.36)return false;
            if(Local().Z>49 || N->IsOccupied())return Fail(TEXT("egress"));
            Test->AddInfo(FString::Printf(TEXT("SP_EXIT %02d"),Number));
            if(Number<6){++Number;return Next(E::Select);}
            if(!bMission)
            {
                Test->AddInfo(TEXT("SP_GATES 19/19"));
                bMission=true;
                return Next(E::Select);
            }
            Test->AddInfo(FString::Printf(TEXT("SP_EXTREME %.2f m %d placements reboard to exit"),Dist,N->Planted()-Planted));
            Cleanup();return true;
        }
        return Fail(TEXT("unknown state"));
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseySpiderTrip,"Odyssey.Spider.G1",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseySpiderTrip::RunTest(const FString&)
{
    auto Trip=MakeShared<SpiderTest::FTrip>();
    Trip->Test=this;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Trip](){return Trip->Tick();}));
    return true;
}
#endif
