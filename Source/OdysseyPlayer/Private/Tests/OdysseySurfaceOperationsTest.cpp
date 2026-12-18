#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "OdysseySurfaceOperations.h"
#include "OdysseyNomad.h"
#include "OdysseySpider.h"
#include "OdysseyMantis.h"
#include "OdysseyPossessionManager.h"
#include "OdysseyAvatarComponent.h"
#include "OdysseySaveSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Tests/AutomationCommon.h"

namespace ExpeditionTest
{
struct FJourney
{
    FAutomationTestBase* Test=nullptr;
    TWeakObjectPtr<AOdysseySurfaceOperations> Ops;
    TSet<FString> Checks,Images;
    FVector Start=FVector::ZeroVector;
    float Since=0,NextLog=0,LastEnergy=0,Stroke=0,Wait=0;
    bool Shots=false,InDoor=false,Follow=false,SeenConvoy=false,Paused=false;
    int Stage=0,LastStep=-1;
    double Boot=FPlatformTime::Seconds();
    FString Out;
    bool Fail(FString Why){Test->AddError(Why);return true;}
    void Check(bool Ok,const TCHAR* Key)
    {
        if(Checks.Contains(Key))return;
        if(!Ok){Test->AddError(FString(TEXT("OPS FAIL "))+Key);return;}
        Checks.Add(Key);Test->AddInfo(FString(TEXT("OPS PASS "))+Key);
    }
    bool Photo(FString Name,FVector Eye,FVector Aim,float Fov=52,bool UI=false)
    {
        if(!Shots || Images.Contains(Name))return false;
        auto* O=Ops.Get();
        if(auto* Port=O->GetWorld()->GetGameViewport())Port->bDisableWorldRendering=false;
        O->CaptureView=true;O->Eye=Eye;O->Look=Aim;O->Lens=Fov;O->HideInstruments=!UI;
        O->Toggle(UI);
        if(Wait==0){Wait=O->GetWorld()->GetTimeSeconds()+.32f;return true;}
        if(O->GetWorld()->GetTimeSeconds()<Wait)return true;
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(Out,Name+TEXT(".png")),true,false);
        Images.Add(Name);Wait=0;return true;
    }
    bool Tick()
    {
        if(!Ops.IsValid())
        {
            if(FPlatformTime::Seconds()-Boot>100)return Fail(TEXT("No SurfaceOps in Earth Command"));
            for(const auto& Context:GEngine->GetWorldContexts())
            {
                auto* W=Context.World();if(!W || !W->IsGameWorld() || W->GetTimeSeconds()<4)continue;
                auto* O=AOdysseySurfaceOperations::Get(W);
                if(!O || !O->bStarted || !O->bQA)continue;
                Ops=O;Since=W->GetTimeSeconds();Shots=FParse::Param(FCommandLine::Get(),TEXT("OpsShots"));
                FParse::Value(FCommandLine::Get(),TEXT("OpsOutput="),Out);
            }
            return false;
        }
        auto* O=Ops.Get();
        if(Shots && !FScreenshotRequest::IsScreenshotRequested() && Wait==0)
            if(auto* Port=O->GetWorld()->GetGameViewport())Port->bDisableWorldRendering=true;
        auto* M=O->Carrier();auto* S=O->Scout();auto* N=O->Lead();
        const auto Now=O->GetWorld()->GetTimeSeconds();
        const FVector U=O->Local(M),P=O->Local(S),A=O->Local(N);
        auto& Tech=O->Team[1];auto& Geo=O->Team[2];
        auto Go=[&](int To){Stage=To;Since=Now;return false;};
        if(Now>NextLog || LastStep!=O->Step)
        {
            UE_LOG(LogTemp,Display,TEXT("SURFACE %.1f phase=%d step=%d N %.0f M %.0f S %.0f / %.1f y %.1f° motion %.2f %.2f %.2f hold %d%d%d eng %d %s geo %d %s hatch %.2f grid %.0f/%.0f cargo %.0f | %s"),
                Now,Stage,O->Step,A.X,U.X,P.X,P.Y,S->GetActorRotation().Yaw,N->GetForwardSpeedMs(),M->GetForwardSpeedMs(),S->GetForwardSpeedMs(),
                O->Fleet[0].Blocked,O->Fleet[1].Blocked,O->Fleet[2].Blocked,int(Tech.Task),*O->Local(Tech.Body).ToCompactString(),
                int(Geo.Task),*O->Local(Geo.Body).ToCompactString(),N->HatchFraction(),O->OutputKW,O->DemandKW,M->FreightKg(),*O->Report);
            NextLog=Now+5;
            if(O->Step!=LastStep){LastStep=O->Step;Since=Now;}
        }
        if(Now-Since>95 || Now>440)return Fail(FString::Printf(TEXT("Stalled stage=%d step=%d %s"),Stage,O->Step,*O->Objective()));
        if(Stage==0)
        {
            if(!O->bCrewReady)
            {
                if(Now-Since>38)return Fail(TEXT("Six crew identities did not finish loading"));
                return false;
            }
            if(Photo(TEXT("01_Mule"),{882,-675,244},{0,0,181},53))return false;
            Check(M->Hardware(TEXT("Keel")) && M->Hardware(TEXT("Drive5")) && M->Hardware(TEXT("Boom")),TEXT("MULE.spawn"));
            Check(O->OnFoot() && O->Team.Num()==6 && O->Fleet.Num()==4 && O->Buildings.Num()>=11,TEXT("command.live_map"));
            Check(O->Diagnostics(1).Num()>=6 && O->Diagnostics(2).Num()>=6 && O->Diagnostics(3).Num()>=6,TEXT("command.vehicle_data"));
            Check(O->Team.FilterByPredicate([](const auto& C){auto* V=C.Body->template FindComponentByClass<UOdysseyAvatarComponent>();return V && V->HasCrewBody() && V->GetCrewNumber()>0;}).Num()==6,TEXT("command.crew_data"));
            Check(O->InBay(3) && !O->InBay(0),TEXT("garage.detect"));
            Check(O->Diagnostics(3)[4].Contains(TEXT("VTOL")),TEXT("garage.diagnostics"));
            Check(O->StartJob(5) && O->Jobs.Num()==9,TEXT("missions.create"));
            O->Choose(7);
            Check(O->Jobs[5].Status==EJobStatus::Failed && O->StartJob(5),TEXT("missions.fail_recover"));
            O->Choose(7);
            O->Assign(5,4,EFieldTask::Follow,{});
            Start=O->Local(O->Team[5].Body);
            auto* V=O->Fleet[3].Pawn;
            V->ApplyDamage(.28f,TEXT("maintenance inspection"));
            Check(O->Fleet[3].Wear[5]>0,TEXT("damage.apply"));
            FOdysseyVehicleControls C;C.Lift=1;O->Filter(V,C);
            Check(C.Lift<1,TEXT("damage.degraded"));
            if(!O->Repair(3,true))return Fail(TEXT("garage start"));
            return Go(1);
        }
        if(Stage==1)
        {
            if(Photo(TEXT("06_Garage"),{842,1390,207},{-25,1600,163},64))return false;
            if(O->InService>=0)return false;
            Check(O->Fleet[3].Wear[5]==0,TEXT("damage.garage_repair"));
            Check(!O->Fleet[3].Pawn->GetDamageEvents(),TEXT("garage.repair"));
            Check(FVector::Dist2D(Start,O->Local(O->Team[5].Body))>150,TEXT("crew.follow"));
            O->Assign(5,4,EFieldTask::Hold,{});
            auto* Possession=UOdysseyPossessionManager::FindFor(O->Controller());
            FText Why;
            Check(Possession && Possession->PossessRemote(M,Why) && Possession->IsRemote() && Possession->ExitToCharacter(Why),TEXT("MULE.remote"));
            O->Choose(0);
            Check(O->ActiveJob==0 && O->Step==1 && O->Objective().Contains(TEXT("crew")),TEXT("command.mission_state"));
            return Go(2);
        }
        if(Stage==2)
        {
            if(Photo(TEXT("07_Command"),{-325,-1480,210},{240,-1310,130},62,true))return false;
            O->Choose(0);
            Check(Tech.Task==EFieldTask::Board && Geo.Role==EFieldRole::Scientist,TEXT("crew.assign"));
            O->Choose(0);
            if(!M->Busy())return Fail(TEXT("no crane"));
            return Go(3);
        }
        if(Stage==3)
        {
            if(N->HatchFraction()>.95 && Tech.Body->ActorHasTag(TEXT("Odyssey.Aisle")))InDoor=true;
            if(M->Busy() && M->Progress()>.33 && Photo(TEXT("02_Load"),{864,-689,532},{-35,-134,217},57))return false;
            if(M->Busy())return false;
            if(!M->Load(1).Locked){O->Choose(0);return false;}
            if(O->Step<3)return false;
            Check(M->Load(0).Locked && M->FreightKg()>1500 && M->Load(1).Type==ESurfaceCargo::Relay,TEXT("MULE.cargo"));
            Check(InDoor,TEXT("crew.enter"));
            Check(Tech.Seated && Tech.Body->GetAttachParentActor()==N,TEXT("crew.seat"));
            O->Choose(0);
            if(O->Step!=4)return Fail(TEXT("dispatch failed"));
            return Go(4);
        }
        if(Stage==4)
        {
            if(U.X>730 && !Paused){O->Convoy(true);Paused=true;Since=Now;}
            if(Paused && O->bPaused && Now-Since>1.7)
            {
                Check(M->GetSpeedMs()<.25 && N->GetSpeedMs()<.25 && O->Fleet[1].Leader.Get()==N,TEXT("MULE.convoy"));
                O->Convoy(false,true);
            }
            if(U.X>1200 && A.X-U.X>940 && A.X-U.X<1670)Follow=true;
            if(U.X>1540 && Photo(TEXT("03_Convoy"),U+FVector(1920,-3380,1190),U+FVector(1530,0,132),61))return false;
            if(U.X>2170 && Photo(TEXT("12_Deep_Signal"),U+FVector(2410,-1690,318),U+FVector(1180,0,145),59))return false;
            if(O->Step!=5)return false;
            Check(Follow && U.X>4300,TEXT("MULE.follow"));
            Check(!O->InBay(0) && P.X>6600,TEXT("missions.progress"));
            Check(!O->Preview(1,{5800,0,0},0,true) && O->bPreview && !O->Commit(),TEXT("base.invalid"));
            O->Preview(1,{5800,756,0},90,true);
            Check(FMath::Abs(O->Candidate.Y-761)<1 && O->Orientation==90,TEXT("base.snap"));
            O->Cancel();
            if(!O->Dispatch())return Fail(TEXT("placement rejected ")+O->Placement);
            Check(O->bPreview && O->bValid,TEXT("base.preview"));
            Check(O->Commit(),TEXT("base.valid"));
            return Go(5);
        }
        if(Stage==5)
        {
            if(O->Buildings.Num()>11 && O->Buildings[11].Build>.43 && Photo(TEXT("04_Deployment"),{3940,-1355,498},{4700,-391,169},59))return false;
            if(M->Busy() || O->Buildings.Num()<12)return false;
            if(M->Load(1).Locked){if(!O->Dispatch() || !O->Commit())return Fail(TEXT("uplink ")+O->Placement);return false;}
            if(O->Step!=6)return false;
            Check(!Tech.Seated && Tech.Body->GetAttachParentActor()==nullptr,TEXT("crew.exit"));
            Check(!M->Busy() && M->FreightKg()==0 && O->Buildings.Num()==13,TEXT("MULE.unload"));
            Check(O->InBay(0) && O->Buildings.Last().State==EGridState::Online,TEXT("base.power"));
            if(Photo(TEXT("05_Forward"),{3300,2120,1427},{5550,0,128},55))return false;
            Check(O->Service(0,2) && O->Fleet[0].Alternate && N->HasLatchedPayload() && O->Service(0,2),TEXT("garage.payload"));
            LastEnergy=N->GetFuelFraction();
            if(!O->Service(0,0))return Fail(TEXT("charge refused"));
            return Go(6);
        }
        if(Stage==6)
        {
            if(O->InService>=0)return false;
            Check(N->GetFuelFraction()>LastEnergy,TEXT("garage.charge"));
            if(!O->Dispatch())return Fail(TEXT("cave dispatch"));
            return Go(7);
        }
        if(Stage==7)
        {
            if(P.X>7570 && Photo(TEXT("10_Cave"),{6730,116,270},{7920,0,172},68))return false;
            if(O->Fleet[2].Order!=EFieldOrder::Park || S->GetSpeedMs()>.09)return false;
            Check(O->Signal<.53f,TEXT("cave.shadow"));
            Check(O->Dispatch() && O->bRepeater && O->Signal>.8f,TEXT("cave.relay"));
            return Go(8);
        }
        if(Stage==8)
        {
            for(int I=0;I<4;++I)Stroke=FMath::Max(Stroke,float(S->Limb(I).Ground-O->GetActorLocation().Z));
            if(P.X>8550 && Photo(TEXT("11_Shelf"),{9320,-421,157},{8700,-147,139},77))return false;
            if(O->Fleet[2].Order!=EFieldOrder::Park || S->GetSpeedMs()>.07)return false;
            Check(P.X>9600 && Stroke>28 && S->Supported(),TEXT("cave.traversal"));
            Check(O->Dispatch() && O->bSample && O->Discoveries.Num()>=2,TEXT("cave.science"));
            Check(O->Incident==EFieldEvent::Sensor && O->Fleet[2].Wear[2]==2,TEXT("missions.event"));
            if(!O->Dispatch())return Fail(TEXT("field repair refused"));
            return Go(9);
        }
        if(Stage==9)
        {
            auto Here=O->Local(Tech.Body);
            if(Here.X>7080 && Photo(TEXT("08_Crew"),Here+FVector(334,244,36),Here+FVector(0,0,22),50))return false;
            if(O->FieldTime>1 && Photo(TEXT("09_Field_repair"),P+FVector(-171,-432,41),Here+FVector(0,41,11),62))return false;
            if(O->Step!=10)return false;
            Check(O->Supply==3 && O->Fleet[2].Wear[2]==1,TEXT("damage.field_repair"));
            Check(O->FieldTime>=8 && Here.X>9400,TEXT("crew.task"));
            if(!O->Dispatch())return Fail(TEXT("sample collection refused"));
            return Go(10);
        }
        if(Stage==10)
        {
            if(O->Step!=11)return false;
            if(!O->Dispatch())return Fail(TEXT("return refused"));
            return Go(11);
        }
        if(O->Step!=13)return false;
        Check(O->ActiveJob<0 && O->Jobs[0].Status==EJobStatus::Complete && O->XP==450,TEXT("missions.complete"));
        Check(U.X<100 && M->Load(0).Locked && M->Load(0).Id==TEXT("DS-C01") && S->IsParkingBrakeOn(),TEXT("integrated.deep_signal"));
        FOdysseySaveData Data,Copy;Data.MissionStage=O->Snapshot();
        O->Supply=0;O->XP=0;O->Fleet[2].Wear[2]=0;
        Check(!O->Restore(TEXT("truncated")) && FOdysseySaveData::FromJson(Data.ToJson(),Copy) && O->Restore(Copy.MissionStage)
            && O->Supply==3 && O->XP==450 && O->Fleet[2].Wear[2]==1,TEXT("persistence.roundtrip"));
        if(auto* Port=O->GetWorld()->GetGameViewport())Port->bDisableWorldRendering=false;
        if(Shots && Images.Num()!=12)return Fail(TEXT("missing frame"));
        Test->AddInfo(FString::Printf(TEXT("SURFACE_RESULT %d checks / %.1f cm shelf / %.1f s"),Checks.Num(),Stroke,Now));
        return true;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseySurfaceJourney,"Odyssey.Surface.DeepSignal",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseySurfaceJourney::RunTest(const FString&)
{
    auto Trip=MakeShared<ExpeditionTest::FJourney>();Trip->Test=this;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Trip](){return Trip->Tick();}));
    return true;
}
#include "FirstHorizon.inl"
#endif
