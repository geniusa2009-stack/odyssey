void AOdysseySurfaceOperations::PrepareCave()
{
    FRandomStream Stream(173);
    // Basalt horizon follows the same unit rock as the cavern. Keep the runway side open.
    for(int I=0;I<(Region.Active?0:28);++I)
    {
        const double A=(I*11.+61.)*UE_PI/180.;
        const bool RunwaySide=FMath::Sin(A)>0;
        const double R=23800.+1680.*FMath::Sin(1.9*I);
        const FVector Center(4200+R*FMath::Cos(A),RunwaySide?7480:R*FMath::Sin(A),-110);
        const FVector Size=RunwaySide?FVector(109,47,8.+3.*FMath::Cos(3.4*I)):
            FVector(165,134,22.+8.*FMath::Cos(3.4*I));
        auto* Ridge=NewPiece(TEXT("Escarpment"),Center,FRotator(0,RunwaySide?0:I*47,0),Size);
        Ridge->SetCullDistance(40800);
    }
    auto RockMesh=[&](FString Asset,FVector At,FRotator Rot=FRotator::ZeroRotator,FVector Scale=FVector::OneVector)
    {
        return NewPiece(Asset,Far(At),Rot,Scale);
    };
    auto Bulkhead=[&](FVector At,FVector Size){Solid(Far(At),Size);};
    auto Light=[&](FVector At,FLinearColor Tint,float Power,float Radius){Lamp(Far(At),Tint,Power,Radius);};
    for(int I=0;I<12;++I)
    {
        const double X=7490+I*301, Half=(I==0 || I==5)?483:529;
        for(double Side:{-1.,1.})
        {
            const double Y=Side*(Half+279);
            RockMesh(TEXT("LavaFlow"),{X,Y,262},FRotator(Stream.FRandRange(-9,9),Stream.FRandRange(-16,16),0),
                     {7.8,6.4,Stream.FRandRange(8.75f,11.4f)});
            Bulkhead({X,Side*(Half+249),284},{339,498,684});
            RockMesh(TEXT("LavaFlow"),{X+62,Y*1.57,204},FRotator(21,47,2),{10,8,8});
            RockMesh(TEXT("LavaFlow"),{X,Side*(Half+52),40},FRotator(0,X,0),{2.8,1.7,2.5});
        }
        RockMesh(TEXT("LavaFlow"),{X,0,748+Stream.FRandRange(-25,25)},FRotator(0,Stream.FRandRange(-5,5),2),{9,22,5.2});
    }
    Bulkhead({9170,0,711},{3770,1490,231});
    if(!Region.Active)Bulkhead({10900,0,302},{250,1320,711});
    if(!Region.Active)RockMesh(TEXT("LavaFlow"),{11142,0,305},FRotator(0,30,0),{10,19,11});
    for(auto Rock:{FVector(8380,-313,-51),FVector(8455,307,-65),FVector(8829,-319,-69),FVector(9220,319,-75)})
    {
        const double Radius=Rock.X<8400?71:Rock.X<8500?84:120;
        auto* Sphere=NewObject<USphereComponent>(this);
        Sphere->SetupAttachment(RootComponent);Sphere->SetRelativeLocation(Far(Rock));Sphere->InitSphereRadius(Radius);
        Sphere->SetCollisionProfileName(TEXT("BlockAllDynamic"));Sphere->RegisterComponent();
        RockMesh(TEXT("LavaFlow"),Rock,FRotator(0,37,0),FVector(Radius*.0205));
    }
    for(int I=0;I<19;++I)
        RockMesh(TEXT("LavaFlow"),{10354.+Stream.RandRange(-90,90),136.+Stream.RandRange(-87,87),48.},FRotator(8,I*24,38),{.79,1.21,Stream.FRandRange(1.1f,3.8f)});
    Light({10254,144,139},{.1,.56,.84},Region.Active?6700:460,465);
    if(Region.Active)
    {
        // A local assay fixture on the footwall, clear of the walking route.
        RockMesh(TEXT("Console"),{10300,319,0},FRotator(0,-125,0),{.82,.82,.82});
        RockMesh(TEXT("Crate"),{10220,362,0},FRotator(0,16,0),{.48,.48,.48});
        Light({10215,263,279},{.5,.8,1},7200,409);
    }
    Light({7690,274,370},{.42,.68,1},14300,850);
    Light({8820,-287,334},{1,.61,.31},15800,796);
    Light({9810,-354,318},{.52,.72,1},11500,680);
    Light({7280,-314,279},{.64,.8,1},9100,623);
    CoreBox=RockMesh(TEXT("Crate"),{10112,168,0},FRotator::ZeroRotator,{.19,.19,.19});
    CoreBox->SetVisibility(false);
}
void AOdysseySurfaceOperations::DefineJobs()
{
    using namespace FieldOps;
    auto Add=[this](FString Title,FString Goal,FVector At,FString Need,FString Suggested,int RoleId,int LoadId,FString Zone,int Reward)
    {
        auto& D=Jobs.AddDefaulted_GetRef();
        D.Title=Title;D.Objective=Goal;D.Site=At;D.Required=Need;D.Recommended=Suggested;D.Crew=RoleId;
        D.Cargo=LoadId;D.Environment=Zone;D.Success=TEXT("Filed");D.Failure=TEXT("Recall");D.Reward=Reward;
    };
    Add(TEXT("Deep Signal"),TEXT("Resolve the unknown echo"),Vein,TEXT("NOMAD + MULE"),TEXT("SPIDER"),1,6,TEXT("Basalt tube"),450);
    Add(TEXT("Delivery"),TEXT("Bring a battery to the staging mark"),{3480,0,0},TEXT("MULE"),TEXT("NOMAD"),4,1,TEXT("Apron"),60);
    Add(TEXT("Science"),TEXT("Scan the mineral seam"),Vein,TEXT("SPIDER"),TEXT("NOMAD"),2,-1,TEXT("Basalt tube"),110);
    Add(TEXT("Rescue"),TEXT("Reach the stranded operator with a medic"),{3200,1130,0},TEXT("NOMAD"),TEXT("MANTIS"),3,-1,TEXT("Ridge"),90);
    Add(TEXT("Recovery"),TEXT("Grapple the stranded instrument"),{3680,-1290,0},TEXT("MULE"),TEXT("SPIDER"),4,-1,TEXT("Bench"),95);
    Add(TEXT("Exploration"),TEXT("Map the cave entrance"),Mouth,TEXT("SPIDER"),TEXT("MANTIS"),0,-1,TEXT("Tight access"),75);
    Add(TEXT("Repair"),TEXT("Restore the local power pack"),{-1210,-680,0},TEXT("Foot"),TEXT("MULE"),1,5,TEXT("Base"),80);
    Add(TEXT("Convoy"),TEXT("Escort stores to the forward shelter"),Camp,TEXT("NOMAD"),TEXT("MULE"),0,0,TEXT("Traverse"),125);
    Add(TEXT("Hazard"),TEXT("Cross the rock shelf in crawl"),{9410,0,0},TEXT("SPIDER"),TEXT("NOMAD"),0,-1,TEXT("Rock shelf"),135);
    Pins={Camp,Mouth,Vein};
}
bool AOdysseySurfaceOperations::StartJob(int Id)
{
    if(!Jobs.IsValidIndex(Id) || ActiveJob>=0 || Jobs[Id].Status==EJobStatus::Complete)return false;
    auto& J=Jobs[Id];
    J.Status=EJobStatus::Active;ActiveJob=Id;
    if(Id==0)Step=FMath::Max(1,Step);
    if(Id==3)Assign(5,4,EFieldTask::Station,J.Site);
    if(Id==4)
    {
        CoreBox->SetRelativeLocation(J.Site+FVector(88,-414,0));CoreBox->SetRelativeScale3D(FVector(1));CoreBox->SetVisibility(true);
    }
    if(Id==6)Event(EFieldEvent::Brownout,0);
    Notify(J.Title+TEXT("   /   ")+J.Objective);return true;
}
void AOdysseySurfaceOperations::Advance(int Id)
{
    if(ActiveJob!=Id)return;
    auto& J=Jobs[Id];J.Status=EJobStatus::Complete;ActiveJob=-1;XP+=J.Reward;++Completed;
    if(Id==0)Step=13;
    Notify(FString::Printf(TEXT("%s   /   %s    +%d XP"),*J.Title,*J.Success,J.Reward));
}
FString AOdysseySurfaceOperations::Objective() const
{
    if(Region.Active && ActiveJob<=0)return HorizonAction();
    if(ActiveJob>0)return Jobs[ActiveJob].Objective;
    static const TCHAR* GuideText[]={
        TEXT("Unknown signal   /   accept Deep Signal"),TEXT("Assign expedition crew"),TEXT("Load both MULE rails"),
        TEXT("Launch convoy"),TEXT("Transit to forward shelter"),TEXT("Deploy power and uplink"),TEXT("Send SPIDER into the cave"),
        TEXT("Uplink fading   /   release repeater"),TEXT("Cross the shelf and scan the seam"),TEXT("Sensor fault   /   dispatch engineer"),
        TEXT("Retrieve the sample"),TEXT("Return to command"),TEXT("Inbound   /   recover the convoy"),TEXT("Deep Signal   /   complete")};
    return GuideText[FMath::Clamp(Step,0,13)];
}
bool AOdysseySurfaceOperations::Event(EFieldEvent Kind,int I)
{
    if(!Fleet.IsValidIndex(I) || Kind==EFieldEvent::None || Incident!=EFieldEvent::None || Clock-LastEvent<6)return false;
    auto& V=Fleet[I];Incident=Kind;EventTime=0;LastEvent=Clock;
    switch(Kind)
    {
    case EFieldEvent::Sensor:V.Wear[2]=2;break;
    case EFieldEvent::Wheel:V.Wear[0]=2;break;
    case EFieldEvent::Brownout:Buildings[2].Fault=true;break;
    case EFieldEvent::Lock:Carrier()->bLockFault=true;Fleet[1].Wear[7]=2;Stop(1);break;
    default:break;
    }
    FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Warning,.9f);
    Notify(FieldOps::Incidents[int(Kind)]);return true;
}
void AOdysseySurfaceOperations::UpdateSurvey()
{
    const auto P=Local(Scout());
    const float Shadow=FMath::Clamp(float((P.X-Traverse-7160.)/1050.),0.f,1.f);
    Signal=FMath::Abs(P.Y)>1400?1.f:1-.94f*Shadow;
    if(Region.Active)
    {
        for(int I=0;I<4;++I)Region.Links[I]=Coverage(Local(Fleet[I].Pawn));
        Signal*=Region.Links[2];
    }
    if(bRepeater && Beacon && FieldOps::Close(Beacon->GetRelativeLocation(),P,3050))Signal=FMath::Max(Signal,.88f);
    if(Incident==EFieldEvent::Radio)Signal*=.13f;
    if(Region.Active)Region.Links[2]=Signal;
    for(int I=0;I<4;++I)if(Region.Active?Region.Links[I]>.18f:(I!=2 || Signal>.18f)) Fleet[I].LastFix=Local(Fleet[I].Pawn);
    if(FieldOps::Close(P,Mouth,560))Discoveries.AddUnique(Mouth);
}
bool AOdysseySurfaceOperations::DeployRepeater()
{
    const FVector Pos=Local(Scout());
    if(bRepeater || Signal>.65f || Pos.X<Traverse+7560 || !Scout()->IsParkingBrakeOn() || Scout()->GetSpeedMs()>.12)return false;
    if(!Buildings.ContainsByPredicate([](const auto& B){return B.Kind==3 && B.State==EGridState::Online;}))return false;
    FVector At(Pos.X,-423,0);
    Beacon=NewPiece(TEXT("Relay"),At,FRotator::ZeroRotator,FVector(.32));
    Lamp(At+FVector(0,0,144),{.1,.63,.93},390,354);
    bRepeater=true;UpdateSurvey();Notify(TEXT("Repeater linked"));return true;
}
bool AOdysseySurfaceOperations::Scan()
{
    if(Fleet[2].Alternate || !FieldOps::Close(Local(Scout()),Vein,310) || Signal<.25 || Fleet[2].Wear[2]>=2 ||
        Scout()->SupportCount()<3 || Scout()->GetSpeedMs()>.14 || Scout()->Sounding(0,2)<-400)return false;
    Discoveries.AddUnique(Vein);bSample=true;
    CoreBox->SetVisibility(true);
    Notify(FString::Printf(TEXT("Geology logged   /   %.1f cm sounding"),Scout()->Sounding(0,2)));
    return true;
}
bool AOdysseySurfaceOperations::Dispatch()
{
    using namespace FieldOps;
    if(!bCrewReady){Notify(TEXT("Waiting for crew check-in"));return false;}
    if(ActiveJob!=0)return false;
    switch(Step)
    {
    case 1:
    {
        const int Tech=Team.IndexOfByPredicate([](const auto& C){return C.Role==EFieldRole::Engineer;});
        if(Tech<0 || !Team.ContainsByPredicate([](const auto& C){return C.Role==EFieldRole::Scientist;}))return false;
        if(Seat<0)Assign(Tech,1,EFieldTask::Board,{},0);
        if(Seat<0 || Team[Seat].Role!=EFieldRole::Engineer)return false;
        for(int I=0;I<6;++I)if(I!=Seat)
        {
            auto& C=Team[I];
            Assign(I,int(C.Role),EFieldTask::Station,{730.+I*244.,I==2?-790.:863.,0});
        }
        Step=2;break;
    }
    case 2:
        if(!Carrier()->Load(0).Locked)return Load(0,1);
        if(!Carrier()->Load(1).Locked)return Load(1,6);
        return false;
    case 3:
        if(!Team.IsValidIndex(Seat) || !Team[Seat].Seated || Lead()->HatchFraction()>.001f || !Route(2,Mouth,5.6) || !Route(0,Camp,4.2))return false;
        Selected=1;Formation(0,1200,0);
        if(Fleet[1].Order!=EFieldOrder::Follow){Stop(0);Stop(2);return false;}
        for(auto& C:Team)if(C.Role==EFieldRole::Scientist){C.Task=EFieldTask::Station;C.Target=Far({6550,670,0});}
        if(Region.Active){Fleet[2].Cruise=7;Fleet[0].Cruise=5.1f;Fleet[1].Cruise=6.8f;}
        Step=4;break;
    case 5:
    {
        const int K=Carrier()->Load(0).Locked?1:3;
        const int Bay=Slot(K);
        if(Bay<0)return false;
        return Preview(K,Carrier()->GroundTarget(Bay)-GetActorLocation()+Carrier()->GetActorRightVector()*(Bay?242.:-242.),0,true);
    }
    case 6:
        if(Scout()->Mode()==AOdysseySpider::Terrain::Drive)Scout()->HandleAction(EOdysseyControlAction::ModeCycle);
        if(Scout()->Mode()==AOdysseySpider::Terrain::Active)Scout()->HandleAction(EOdysseyControlAction::ModeCycle);
        if(!Scout()->AreLightsOn())Scout()->HandleAction(EOdysseyControlAction::LightsToggle);
        if(!Route(2,Far({7980,0,0}),1.1))return false;
        Step=7;break;
    case 7:
        if(!bRepeater && !DeployRepeater())return false;
        if(!Route(2,Vein,1.14))return false;
        Step=8;break;
    case 8:
        if(!Scan())return false;
        if(Region.Active)Region.Science|=2;
        if(!Event(EFieldEvent::Sensor,2))return false;
        Step=9;break;
    case 9:return Repair(2,false);
    case 10:
    {
        if(SiteJob>=0)return false;
        const int Id=Team.IndexOfByPredicate([](const auto& C){return C.Role==EFieldRole::Scientist && !C.Seated;});
        if(Id<0 || !Route(1,Far({3890,0,0}),2))return false;
        SiteJob=Id;Assign(Id,2,EFieldTask::Recover,Far({10010,183,0}),2);Work=0;
        break;
    }
    case 11:return BeginReturn();
    default:return false;
    }
    Notify(Objective());return true;
}
bool AOdysseySurfaceOperations::BeginReturn()
{
    if(!bSample || !Carrier()->Load(0).Locked || Carrier()->Load(0).Type!=ESurfaceCargo::Core)return false;
    if(!Route(1,{0,0,0},4.4) || !Route(0,{1300,0,0},3.8) || !Route(2,{2500,0,0},1.14))return false;
    for(int I=0;I<Team.Num();++I)if(Team[I].Role==EFieldRole::Scientist || Team[I].Role==EFieldRole::Engineer)
    {
        Assign(I,int(Team[I].Role),EFieldTask::Return,{820.+I*261.,-761.,0});
        if(Local(Team[I].Body).X<Traverse+5200)Team[I].Leg=2;
    }
    bReturning=true;Step=12;Notify(Objective());return true;
}
void AOdysseySurfaceOperations::UpdateWork(float Dt)
{
    if(!Team.IsValidIndex(SiteJob))return;
    auto& C=Team[SiteJob];const FVector Here=Local(C.Body);
    if(C.Leg==0 && FieldOps::Close(Here,C.Target,65))
    {
        Work+=Dt;
        if(Work<1.75)return;
        PickupPoint=Carrier()->GroundTarget(0)-GetActorLocation();
        C.Target=Far({6490,-286,0});C.Leg=1;
    }
    if(C.Leg==1 || C.Leg==2)
    {
        CoreBox->SetRelativeLocation(Here+C.Body->GetActorForwardVector()*48+FVector(0,0,12));
        if(Reach)Reach(C.Body,CoreBox->GetComponentLocation());
        if(!FieldOps::Close(Here,C.Target,68))return;
        if(C.Leg==1){C.Leg=2;C.Target=PickupPoint+FVector(0,-138,0);return;}
        C.Leg=3;C.Task=EFieldTask::Hold;
        CoreBox->SetRelativeLocation(PickupPoint);
    }
    if(C.Leg==3 && Carrier()->HandleLoad(0,true,WorldPoint(PickupPoint),ESurfaceCargo::Core,TEXT("DS-C01")))
    {
        CoreBox->SetVisibility(false);C.Leg=4;
    }
    if(C.Leg==4 && Carrier()->Load(0).Locked)
    {
        SiteJob=-1;if(Region.Active){Region.Science|=4;Forecast(EHorizonWeather::Storm);}Step=11;Notify(Objective());
    }
}
void AOdysseySurfaceOperations::MissionTick(float Dt)
{
    using namespace FieldOps;
    UpdateSurvey();
    for(auto& C:Team)if(C.Task==EFieldTask::Work && C.Job==-2 && Buildings[2].Fault && Supply>0 && Close(Local(C.Body),C.Target,56))
    {
        C.Elapsed+=Dt;
        if(C.Elapsed>6){C.Task=EFieldTask::Hold;Buildings[2].Fault=false;--Supply;Incident=EFieldEvent::None;Notify(TEXT("Supply restored"));}
    }
    EventTime+=Dt;
    if(EventTime>16 && (Incident==EFieldEvent::Dust || Incident==EFieldEvent::Radio || Incident==EFieldEvent::Route))Incident=EFieldEvent::None;
    if(ActiveJob<0)return;
    if(ActiveJob>0)
    {
        auto& D=Jobs[ActiveJob];
        if(!Team.ContainsByPredicate([&](const auto& C){return int(C.Role)==D.Crew;}))return;
        if(ActiveJob==1 && Close(Local(Carrier()),D.Site,320) && Carrier()->Load(0).Locked && Carrier()->Load(0).Type==ESurfaceCargo::Battery)Advance(1);
        if(ActiveJob==2 && bSample)Advance(2);
        if(ActiveJob==3 && Close(Local(Lead()),D.Site,520) && Close(Local(Team[5].Body),D.Site,115) &&
            Team.ContainsByPredicate([&](const auto& C){return C.Role==EFieldRole::Medic && Close(Local(C.Body),D.Site,260);}))Advance(3);
        if(ActiveJob==4)
        {
            if(Carrier()->Load(0).Locked && Carrier()->Load(0).Id==TEXT("REC-04"))Advance(4);
            else if(Close(Local(Carrier()),D.Site,76) && Carrier()->HandleLoad(0,true,CoreBox->GetComponentLocation(),ESurfaceCargo::Science,TEXT("REC-04")))CoreBox->SetVisibility(false);
        }
        if(ActiveJob==5 && (Region.Active && Region.Analyzed?Close(Local(Scout()),Jobs[5].Site,450):Discoveries.Contains(Mouth)))Advance(5);
        if(ActiveJob==6 && !Buildings[2].Fault)Advance(6);
        if(ActiveJob==7 && Close(Local(Lead()),D.Site,285) && Close(Local(Carrier()),D.Site,1560) &&
            Carrier()->Load(0).Locked && Carrier()->Load(0).Type==ESurfaceCargo::Container && Fleet[1].Order==EFieldOrder::Follow)Advance(7);
        if(ActiveJob==8 && Close(Local(Scout()),D.Site,320) && Scout()->Mode()==AOdysseySpider::Terrain::Crawl)Advance(8);
        if(ActiveJob>0 && Incident==EFieldEvent::None && Clock-LastEvent>85 && Fleet[2].Order!=EFieldOrder::Park)Event(EFieldEvent::Dust,2);
        return;
    }
    if(Step==2 && Carrier()->Load(0).Locked && Carrier()->Load(0).Type==ESurfaceCargo::Battery && Carrier()->Load(1).Locked && Carrier()->Load(1).Type==ESurfaceCargo::Relay && Seat>=0 && Team[Seat].Seated && Lead()->HatchFraction()<.001f)
    {Step=3;Notify(Objective());}
    if(Step==4 && Close(Local(Lead()),Camp,115) && Close(Local(Scout()),Mouth,125) &&
        Close(Local(Carrier()),Far({4600,0,0}),108) && Fleet[0].Order==EFieldOrder::Park && Fleet[2].Order==EFieldOrder::Park && Carrier()->GetSpeedMs()<.09)
    {
        Stop(1);Step=5;if(Seat>=0)Assign(Seat,1,EFieldTask::Exit,{},0);Notify(Objective());
    }
    if(Step==5 && (!Region.Active || (SurveyVisible(1) && Region.HasOutpost)) && InBay(0) && Seat<0 && Lead()->HatchFraction()<.001){Step=6;Notify(Objective());}
    if(Step==9 && Fleet[2].Wear[2]<2 && FieldTarget<0){Step=10;Notify(Objective());}
    if(Step==10)UpdateWork(Dt);
    if(Step==12)
    {
        if(Local(Scout()).X<Traverse+7170 && Scout()->Mode()==AOdysseySpider::Terrain::Crawl)
        {
            for(int I=0;I<3;++I)Scout()->HandleAction(EOdysseyControlAction::ModeCycle);
            Fleet[2].Cruise=4;
        }
        if(Close(Local(Carrier()),Home,108) && Close(Local(Lead()),{1300,0,0},108) && Close(Local(Scout()),{2500,0,0},108) &&
            Fleet[0].Order==EFieldOrder::Park && Fleet[1].Order==EFieldOrder::Park && Fleet[2].Order==EFieldOrder::Park &&
            Carrier()->Load(0).Locked && !Team.ContainsByPredicate([](const auto& C){return C.Task==EFieldTask::Return;}))
        {
            if(Region.Active)
            {
                if(!Region.Recovered)
                {
                    Region.Recovered=true;Region.Science|=8;
                    Notify(TEXT("Core at basin   /   send to the geology lab"));
                }
            }
            else Advance(0);
        }
    }
}
