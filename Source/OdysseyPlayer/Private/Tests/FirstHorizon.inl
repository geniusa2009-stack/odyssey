#include "WorldPartition/WorldPartition.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/WorldPartitionStreamingSourceComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "OdysseyExplorer.h"
#include "Kismet/GameplayStatics.h"

namespace ExpeditionTest
{
struct FHorizonJourney : FJourney
{
    float ClockStart=0,NextAction=0,FirstPower=0,LowSolar=0,ClearLink=0,Bank=0;
    int Visible=0,PeakCells=0;
    FString ResumeSlot;
    float LastShelf=0,MaxAltitude=0,Elapsed=0;
    int Scatter=0;
    TWeakObjectPtr<AActor> RemoteProbe;
    static int Loaded(UWorld* W)
    {
        int Count=0;
        for(TActorIterator<AStaticMeshActor> It(W);It;++It)
        {
            UStaticMesh* Mesh=It->GetStaticMeshComponent()->GetStaticMesh();
            if(Mesh && Mesh->GetName().StartsWith(TEXT("SM_R01_")))++Count;
        }
        return Count;
    }
    bool Night=false,TestedWeather=false;
    bool TickHorizon()
    {
        if(Stage==16)
        {
            if(FPlatformTime::Seconds()-Boot>145)return Fail(TEXT("Reopening Horizon timed out"));
            if(Ops.IsValid())return false;
            for(const auto& Context:GEngine->GetWorldContexts())
            {
                auto* World=Context.World();
                if(!World || !World->IsGameWorld() || World->GetTimeSeconds()<4)continue;
                auto* Reopened=AOdysseySurfaceOperations::Get(World);
                if(!Reopened || !Reopened->bStarted || !Reopened->bQA || !Reopened->Region.Active)continue;
                const auto& LoadedRegion=Reopened->Region;
                if((!Reopened->bCrewReady || !LoadedRegion.HasOutpost) && World->GetTimeSeconds()<18)continue;
                Check(LoadedRegion.Landing && LoadedRegion.Site==1 && Reopened->Controller()->GetPawn()==LoadedRegion.Ship &&
                    FVector::Dist2D(Reopened->Local(LoadedRegion.Ship),Reopened->LandingSite())<180,TEXT("persistence.pilot"));
                Check(Reopened->bCrewReady && Reopened->Team.Num()==6 && Reopened->Step==13 && Reopened->XP==950 &&
                    Reopened->bRepeater && Reopened->Buildings.Num()>=13 && LoadedRegion.HasOutpost && LoadedRegion.Known.Num()>10 &&
                    Reopened->SurveyVisible(8) && Reopened->Carrier()->Load(0).Locked && Reopened->Carrier()->Load(0).Type==ESurfaceCargo::Core &&
                    Reopened->Fleet[2].Wear[2]==1 && LoadedRegion.Science==63,TEXT("persistence.reopened"));
                const float Clear=Reopened->Coverage({14600,0,0});
                Reopened->Forecast(EHorizonWeather::Static);
                Check(Reopened->Coverage({14600,0,0})<Clear*.5f,TEXT("weather.interference"));
                Reopened->Region.Hours=13.8f;
                Reopened->Forecast(EHorizonWeather::Thermal);
                Reopened->Daylight(0);
                Check(Reopened->ThermalLabel()==TEXT("Critical"),TEXT("weather.thermal"));
                if(!UGameplayStatics::DeleteGameInSlot(ResumeSlot,0))return Fail(TEXT("Temporary checkpoint cleanup"));
                Test->AddInfo(FString::Printf(TEXT("HORIZON_RESULT %d checks / %d tiles rising to %d / %d scatter / altitude %.1f m / shelf %.1f cm / %.1f s"),Checks.Num(),Visible,PeakCells,Scatter,MaxAltitude,LastShelf,Elapsed));
                return true;
            }
            return false;
        }
        if(!Ops.IsValid())
        {
            if(FPlatformTime::Seconds()-Boot>175)return Fail(TEXT("Horizon did not start"));
            for(const auto& Context:GEngine->GetWorldContexts())
            {
                auto* W=Context.World();if(!W || !W->IsGameWorld() || W->GetTimeSeconds()<4)continue;
                auto* O=AOdysseySurfaceOperations::Get(W);
                if(!O || !O->bStarted || !O->Region.Active || !O->bQA)continue;
                Ops=O;ClockStart=Since=W->GetTimeSeconds();
                Shots=FParse::Param(FCommandLine::Get(),TEXT("OpsShots"));
                FParse::Value(FCommandLine::Get(),TEXT("OpsOutput="),Out);
            }
            return false;
        }
        auto* O=Ops.Get();
        auto* W=O->GetWorld();
        auto& R=O->Region;
        auto* L=R.Ship;
        if(Shots && !FScreenshotRequest::IsScreenshotRequested() && Wait==0)
            if(auto* Port=W->GetGameViewport())Port->bDisableWorldRendering=true;
        auto* M=O->Carrier();auto* S=O->Scout();auto* N=O->Lead();auto* Air=CastChecked<AOdysseyMantis>(O->Fleet[3].Pawn);
        const auto Now=W->GetTimeSeconds();
        const FVector U=O->Local(M),P=O->Local(S),A=O->Local(N),B=O->Local(Air),Ship=O->Local(L);
        auto& Tech=O->Team[1];auto& Geo=O->Team[2];
        auto Go=[&](int To){Stage=To;Since=Now;NextLog=0;return false;};
        auto Order=[&](){O->Tab=0;O->Choose(0);};
        if(Now>NextLog || LastStep!=O->Step)
        {
            UE_LOG(LogTemp,Display,TEXT("HORIZON %.1f phase=%d step=%d N %.0f M %.0f S %.0f %.0f sig %.2f A %.0f %.0f %d L %.0f landed %d pc %s | crew %s %s | %.0f/%.0f wear %d blocked %d%d%d | pcg %d | %s %s"),
                Now,Stage,O->Step,A.X,U.X,P.X,P.Y,O->Signal,B.X,B.Z,int(Air->GetPhase()),Ship.Z,L->LandedSafely(),*GetNameSafe(O->Controller()->GetPawn()),
                *O->Local(Tech.Body).ToCompactString(),*O->Local(Geo.Body).ToCompactString(),O->OutputKW,O->DemandKW,O->Fleet[2].Wear[2],
                O->Fleet[0].Blocked,O->Fleet[1].Blocked,O->Fleet[2].Blocked,R.Grains,*O->Report,*O->Placement);
            LastStep=O->Step;NextLog=Now+14;
        }
        if(Now-Since>(Stage==12?285:Stage==4?211:Stage==10?200:115))return Fail(FString::Printf(TEXT("Timeout %d %s"),Stage,*O->HorizonAction()));
        if(Stage==0)
        {
            if(!O->bCrewReady || O->Controller()->GetPawn()!=L || Now-ClockStart<2)return false;
            Check(O->Team.Num()==6 && O->Team.FilterByPredicate([](auto& C){auto* V=C.Body->template FindComponentByClass<UOdysseyAvatarComponent>();return V && V->HasCrewBody();}).Num()==6,TEXT("crew.six"));
            Check(L->IsOccupied() && Ship.Z>8000,TEXT("explorer.aboard"));
            Check(W->GetWorldPartition() && W->GetWorldPartition()->IsStreamingEnabled(),TEXT("partition.enabled"));
            if(!Night)
            {
                Visible=Loaded(W);
                UE_LOG(LogTemp,Display,TEXT("REGION_CELLS active tiles %d / 64, visible levels %d"),Visible,W->GetStreamingLevels().Num());
                RemoteProbe=W->SpawnActor<AActor>();
                auto* Base=NewObject<USceneComponent>(RemoteProbe.Get());
                RemoteProbe->SetRootComponent(Base);Base->RegisterComponent();
                RemoteProbe->SetActorLocation(FVector(88900,88900,12500));
                auto* Source=NewObject<UWorldPartitionStreamingSourceComponent>(RemoteProbe.Get());
                Source->RegisterComponent();Source->EnableStreamingSource();
            }
            if(Night && RemoteProbe.IsValid())
            {
                PeakCells=Loaded(W);
                if(PeakCells<=Visible && Now-ClockStart<13)return false;
                UE_LOG(LogTemp,Display,TEXT("REGION_CELLS additional source %d / 64"),PeakCells);
                Check(Visible>0 && Visible<64 && PeakCells>Visible,TEXT("partition.cells"));
                RemoteProbe->Destroy();
            }
            Check(R.Grains>0,TEXT("pcg.surface"));
            if(!Night)
            {
                R.Hours=23.3f;O->Daylight(0);
                Check(R.Solar==0 && R.Sun->Intensity<.1,TEXT("time.night"));
                Night=true;NextAction=Now+1.2f;return false;
            }
            if(Now<NextAction)return false;
            if(Photo(TEXT("02_Night"),{3120,-2870,1250},{-100,65,150},62))return false;
            if(!TestedWeather)
            {
                R.Hours=6.65f;O->Daylight(0);TestedWeather=true;NextAction=Now+1.1f;return false;
            }
            if(Photo(TEXT("01_Sunrise"),{3430,3040,695},{-100,204,222},58))return false;
            Check(R.Sun->Intensity>.2 && R.Solar>0,TEXT("time.sunrise"));
            O->Choose(1);Check(R.Site==1,TEXT("explorer.select_site"));
            Order();Check(R.Flight && L->GetProgram()==EOdysseyRocketProgram::Landing,TEXT("explorer.landing_program"));
            return Go(1);
        }
        if(Stage==1)
        {
            if(Ship.Z<2180 && Photo(TEXT("12_Approach"),Ship+FVector(2170,-3570,840),Ship+FVector(655,0,202),56))return false;
            if(!R.Landing)return false;
            Check(Loaded(W)<PeakCells,TEXT("partition.release"));
            Check(L->LandedSafely() && FVector::Dist2D(Ship,O->LandingSite())<1100,TEXT("explorer.touchdown"));
            Check(O->Powered(2) && O->Powered(3) && O->Powered(5),TEXT("base.solar_comms_lab"));
            Order();if(O->Step!=1)return Fail(TEXT("Contract rejected"));
            Order();if(O->Step!=2)return Fail(TEXT("Assignment rejected"));
            return Go(2);
        }
        if(Stage==2)
        {
            if(M->Busy())return false;
            if(O->Step==2){if(!M->Load(0).Locked || !M->Load(1).Locked)Order();return false;}
            Check(O->Step==3 && M->Load(0).Locked && M->Load(1).Locked && Tech.Seated,TEXT("cargo.expedition"));
            LastEnergy=N->GetFuelFraction();Order();
            Check(O->Step==4,TEXT("vehicles.lead"));
            return Go(4);
        }
        if(Stage==4)
        {
            if(A.X>3400 && !R.ScoutSortie && !O->SurveyVisible(1))Order();
            if(A.X>4150 && Photo(TEXT("03_Nomad"),A+FVector(1130,-991,293),A+FVector(75,0,154),46))return false;
            if(U.X>5450 && Photo(TEXT("06_Mule"),U+FVector(105,-2160,600),U+FVector(326,0,157),54))return false;
            if(B.Z>1050 && Photo(TEXT("04_Mantis"),B+FVector(778,-1050,215),B+FVector(76,0,109),50))return false;
            if(!O->SurveyVisible(1))
            {
                FirstPower=R.Solar;ClearLink=O->Coverage({20500,0,0});
            }
            if(U.X>16000 && Photo(TEXT("13_Horizon"),U+FVector(2280,1395,264),U+FVector(995,0,185),56))return false;
            if(U.X>18500 && A.X-U.X>880 && A.X-U.X<1680)Follow=true;
            if(O->Step!=5)return false;
            Check(Follow && U.X>36000,TEXT("vehicles.convoy"));
            Check(R.PeakAGL>5 && O->SurveyVisible(1) && (R.Science&1) && !R.ScoutSortie,TEXT("discovery.aerial"));
            Check(R.Known.Num()>10 && R.Known.Num()<1200 && O->SurveyVisible(2),TEXT("map.survey"));
            Check(A.X>37100 && N->GetFuelFraction()<LastEnergy,TEXT("energy.range"));
            Check(FirstPower>0 && R.Weather==EHorizonWeather::Drift && R.Solar<FMath::Sin((R.Hours-6)*UE_PI/12.f)*.8f && O->Coverage({20500,0,0})<ClearLink,TEXT("weather.attenuation"));
            LowSolar=O->Signal;
            return Go(5);
        }
        if(Stage==5)
        {
            // The crane drops its lock before the infrastructure tick registers the kit.
            if(M->Busy() || (!M->Load(0).Locked && O->Buildings.Num()<12))return false;
            if(M->Load(0).Locked || M->Load(1).Locked)
            {
                Order();if(!O->bPreview || !O->bValid)return Fail(FString::Printf(TEXT("Foundation: %d kits, rails %d %d | %s %s"),O->Buildings.Num(),M->Load(0).Locked,M->Load(1).Locked,*O->Report,*O->Placement));
                Order();return false;
            }
            if(O->Step!=6 || !(R.LayerMask&1))return false;
            Check(O->InBay(0) && R.HasOutpost && (R.LayerMask&1),TEXT("outpost.online"));
            Check(O->Signal>LowSolar && O->Signal>.66f,TEXT("comms.forward"));
            Check(!O->Route(0,O->Vein,1),TEXT("cave.clearance"));
            if(Photo(TEXT("08_Outpost"),O->Far({3600,2730,997}),O->Far({5420,115,200}),54))return false;
            O->Tab=0;O->Selected=2;
            if(Photo(TEXT("09_Map"),O->Far({2970,-2600,665}),O->Camp,55,true))return false;
            Order();if(O->Step!=7)return Fail(TEXT("Cave route rejected"));
            return Go(7);
        }
        if(Stage==7)
        {
            if(P.X>O->Mouth.X+643 && Photo(TEXT("10_Cave"),O->Far({6430,126,297}),O->Far({8020,0,142}),69))return false;
            if(O->Fleet[2].Order!=EFieldOrder::Park || S->GetSpeedMs()>.09)return false;
            Check(O->Signal<.53f && O->SurveyVisible(3),TEXT("cave.shadow"));
            Order();Check(O->bRepeater && O->Signal>.8f,TEXT("comms.repeater"));
            return Go(8);
        }
        if(Stage==8)
        {
            for(int I=0;I<4;++I)Stroke=FMath::Max(Stroke,float(S->Limb(I).Ground-O->GetActorLocation().Z));
            if(P.X>O->Traverse+8550 && Photo(TEXT("05_Spider"),O->Far({9380,-332,182}),O->Far({8660,-97,148}),74))return false;
            if(O->Fleet[2].Order!=EFieldOrder::Park || S->GetSpeedMs()>.07)return false;
            Check(Stroke>28 && S->Supported(),TEXT("cave.articulation"));
            if(Photo(TEXT("11_Science"),O->Far({10793,-262,241}),O->Far({10176,60,145}),68))return false;
            Order();Check(O->bSample && O->SurveyVisible(4) && (R.Science&2),TEXT("science.assay_site"));
            Check(O->Incident==EFieldEvent::Sensor && O->Fleet[2].Wear[2]==2,TEXT("event.sensor"));
            Order();return Go(9);
        }
        if(Stage==9)
        {
            if(O->Step!=10)return false;
            Check(O->Fleet[2].Wear[2]==1 && O->Supply==3,TEXT("crew.repair"));
            Order();return Go(10);
        }
        if(Stage==10)
        {
            if(O->Step!=11)return false;
            Check(M->Load(0).Locked && M->Load(0).Type==ESurfaceCargo::Core,TEXT("science.recovered"));
            Bank=R.RemoteKWh;LastEnergy=N->GetFuelFraction();
            Order();return Go(11);
        }
        if(Stage==11)
        {
            if(R.Dust>.77f && Photo(TEXT("07_Storm"),O->Far({2510,-2810,435}),O->Far({4620,-144,162}),55))return false;
            if(!R.Charged || R.Dust<.95 || Now-Since<14)return false;
            Check(N->GetFuelFraction()>LastEnergy && R.RemoteKWh<Bank,TEXT("energy.charging"));
            Check((R.LayerMask&2) && R.Solar<.18f,TEXT("weather.storm"));
            Order();if(O->Step!=12)return Fail(TEXT("Return refused"));
            return Go(12);
        }
        if(Stage==12)
        {
            if(!R.Recovered)return false;
            Check(U.X<110 && A.X<1415 && P.X<2630 && M->Load(0).Locked,TEXT("return.convoy"));
            Order();return Go(14);
        }
        if(Stage==14)
        {
            if(!R.Analyzed || O->Team.ContainsByPredicate([&](const auto& C)
            {return FVector::Dist2D(O->Local(C.Body),O->LandingSite())>2080;}))return false;
            Check(O->SurveyVisible(8) && O->Jobs[5].Title==TEXT("Delta transect"),TEXT("science.unlock"));
            Order();
            if(O->Step!=13)return false;
            Check(O->Controller()->GetPawn()==L && R.Science==63 && O->XP==950,TEXT("explorer.reconnect"));
            return Go(15);
        }
        if(!(R.LayerMask&4))return false;
        Check((R.LayerMask&7)==5,TEXT("partition.research"));
        FOdysseySaveData Data,Copy;Data.MissionStage=O->Snapshot();
        const int Cells=R.Known.Num();const float Hour=R.Hours,Energy=N->GetFuelFraction();
        O->XP=0;R.Analyzed=false;R.Hours=0;R.Known.Reset();R.RemoteKWh=0;O->bRepeater=false;O->Fleet[2].Wear[2]=0;
        Check(!O->Restore(TEXT("bad")) && FOdysseySaveData::FromJson(Data.ToJson(),Copy) && O->Restore(Copy.MissionStage)
            && O->XP==950 && O->bRepeater && R.Analyzed && R.RemoteKWh>0 && R.Hours==Hour && R.Known.Num()==Cells &&
            N->GetFuelFraction()==Energy && O->Fleet[2].Wear[2]==1,TEXT("persistence.horizon"));
        Check(O->Jobs[0].Status==EJobStatus::Complete && O->Step==13,TEXT("campaign.first_horizon"));
        if(auto* Port=W->GetGameViewport())Port->bDisableWorldRendering=false;
        if(Shots && Images.Num()!=13)return Fail(TEXT("Missing capture"));
        LastShelf=Stroke;MaxAltitude=R.PeakAGL;Elapsed=Now;Scatter=R.Grains;
        Data.CurrentMission=O->CheckpointName();
        auto* Temporary=CastChecked<UOdysseyPlayerSave>(UGameplayStatics::CreateSaveGameObject(UOdysseyPlayerSave::StaticClass()));
        Temporary->PayloadJson=Data.ToJson();
        const FString Key=FGuid::NewGuid().ToString();
        ResumeSlot=TEXT("OdysseyHorizonTest_")+Key;
        if(UGameplayStatics::DoesSaveGameExist(ResumeSlot,0) || !UGameplayStatics::SaveGameToSlot(Temporary,ResumeSlot,0))
            return Fail(TEXT("Cannot stage the isolated player checkpoint"));
        Stage=16;Boot=FPlatformTime::Seconds();
        UGameplayStatics::OpenLevel(W,TEXT("/Game/Region01/L_Horizon"),true,TEXT("ExplorerGeneration=1?NomadGeneration=4?OpsResume=")+Key);
        return false;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyFirstHorizon,"Odyssey.Planet.FirstHorizon",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FOdysseyFirstHorizon::RunTest(const FString&)
{
    auto Run=MakeShared<ExpeditionTest::FHorizonJourney>();Run->Test=this;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Run](){return Run->TickHorizon();}));
    return true;
}
