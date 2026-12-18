// Use the same dispatch steps, work parties, crane and diagnostics as the short expedition.
FVector AOdysseySurfaceOperations::LandingSite() const
{
    return FVector(-4150,Region.Site?825:-825,0);
}
bool AOdysseySurfaceOperations::LaunchDescent()
{
    auto* Ship=Region.Ship;
    if(Controller()->GetPawn()!=Ship || !bCrewReady)return false;
    Ship->LandingTarget=WorldPoint(LandingSite());
    FText Why;
    // Release the approach hold first. The rocket intentionally inhibits power-up under cinematic authority.
    if(Ship->LiftPosition()<.999f || !Ship->StartProgram(EOdysseyRocketProgram::Landing))return false;
    if(!Ship->PowerUpSystems(Why))
    {
        Ship->Authority->RequestCinematic(this);
        Notify(Why.ToString());return false;
    }
    Region.Flight=true;
    Toggle(false);
    return true;
}
void AOdysseySurfaceOperations::RestoreShip()
{
    auto* Ship=Region.Ship;
    Ship->LandingTarget=WorldPoint(LandingSite());
    Ship->SetActorLocationAndRotation(Ship->LandingTarget+FVector(0,0,Ship->Definition->RideHeightCm+1),FRotator(90,0,0));
    Ship->Velocity=FVector::ZeroVector;
    Ship->SetControlMode(EOdysseyControlAuthority::Assisted);
    Region.Flight=true;Region.Landing=true;
}
bool AOdysseySurfaceOperations::FlyAhead()
{
    auto* Air=CastChecked<AOdysseyMantis>(Fleet[3].Pawn);
    if(Air->IsOccupied() || Region.Dust>.66 || Region.ScoutSortie || Fleet[3].Wear[5]>=2)return false;
    FText Reason;
    if(!Air->StartEngine(Reason) || !Air->SetControlMode(EOdysseyControlAuthority::Autopilot) ||
       !Air->HandleAction(EOdysseyControlAction::ModeCycle))return false;
    Region.ScoutSortie=true;Region.ScoutHome=false;
    Notify(TEXT("MANTIS   /   ascending to survey height"));
    return true;
}
float AOdysseySurfaceOperations::Coverage(FVector P) const
{
    float Link=.08f;
    auto PowerAt=[&](FVector At,float Range)
    {
        float Value=FMath::Clamp(1.f-float(FVector::Dist2D(P,At))/Range,0.f,1.f);
        if(Value>Link && FVector::DistSquared2D(P,At)>9000.*9000.)
        {
            FCollisionQueryParams Q(SCENE_QUERY_STAT(HorizonRadio),false,this);
            FHitResult H;
            if(GetWorld()->LineTraceSingleByChannel(H,WorldPoint(At+FVector(0,0,1540)),WorldPoint(P+FVector(0,0,390)),ECC_WorldStatic,Q))
                Value*=.59f;
        }
        Link=FMath::Max(Link,Value);
    };
    if(Region.Landing)PowerAt(LandingSite(),71400);
    for(const auto& B:Buildings)if(B.Kind==3 && B.State==EGridState::Online)PowerAt(B.At,59800);
    return Link*(1-Horizon::States[int(Region.Weather)].Attenuation);
}
bool AOdysseySurfaceOperations::SurveyVisible(int Id) const
{
    return Region.Survey.IsValidIndex(Id) && Region.Survey[Id].Found;
}
bool AOdysseySurfaceOperations::Chart(int Id)
{
    if(!Region.Survey.IsValidIndex(Id) || SurveyVisible(Id))return false;
    auto& D=Region.Survey[Id];
    D.Found=true;
    Discoveries.AddUnique(D.Location);
    Notify(D.Name+TEXT("   /   terrain fix"));
    return true;
}
void AOdysseySurfaceOperations::Prospect(FVector Here,float Radius)
{
    const auto Cell=Horizon::Bin(Here);
    const int N=FMath::CeilToInt(Radius/5000);
    for(int X=-N;X<=N;++X)for(int Y=-N;Y<=N;++Y)
        if(X*X+Y*Y<=N*N && FMath::Abs(Cell.X+X)<=21 && FMath::Abs(Cell.Y+Y)<=21)Region.Known.Add(Cell+FIntPoint(X,Y));
    for(int I=2;I<Region.Survey.Num();++I)
    {
        auto& D=Region.Survey[I];
        if(I==8 && !Region.Analyzed)continue;
        if(I==4 && !bRepeater)continue;
        if(FieldOps::Close(Here,D.Location,FMath::Min(Radius,D.Range)))Chart(I);
    }
}
FString AOdysseySurfaceOperations::HorizonAction() const
{
    if(!Region.Flight)return Region.Ship->LiftPosition()<.999f?TEXT("Retracting lift"):TEXT("Commit landing");
    if(!Region.Landing)return TEXT("Terminal approach");
    if(Step==4 && !SurveyVisible(1))return Region.ScoutSortie?TEXT("Follow aerial survey"):TEXT("Launch MANTIS");
    if(Step==5 && (Carrier()->Busy() || Waiting>=0))return TEXT("Unloading module");
    if(Step==5 && Buildings.Num()>=13)return !SurveyVisible(1)?TEXT("Launch MANTIS"):TEXT("Linking outpost");
    if(Step==11 && !Region.Charged)return InService==0?TEXT("Charging NOMAD"):TEXT("Charge at outpost");
    if(Step==12 && Region.Recovered)
    {
        if(Region.Analyzed)
        {
            for(const auto& C:Team)if(!FieldOps::Close(Local(C.Body),LandingSite(),2080))return TEXT("Rally at Explorer");
            return Controller()->GetPawn()==Region.Ship?TEXT("Reconnect Explorer"):TEXT("Board Explorer");
        }
        return Region.Analysis>0?TEXT("Processing core"):TEXT("Analyze sample");
    }
    static const TCHAR* Names[]={TEXT("Accept First Horizon"),TEXT("Assign expedition"),TEXT("Load next rail"),TEXT("Launch convoy"),
        TEXT("Follow convoy"),TEXT("Place next module"),TEXT("Enter fissure"),TEXT("Deploy repeater"),TEXT("Sample cold trap"),TEXT("Send engineer"),
        TEXT("Recover core"),TEXT("Return to basin"),TEXT("Follow return"),TEXT("First Horizon filed")};
    return Names[FMath::Clamp(Step,0,13)];
}
bool AOdysseySurfaceOperations::HorizonOrder()
{
    if(!Region.Flight)return LaunchDescent();
    if(!Region.Landing)return false;
    if(ActiveJob<0 && Step==0)return StartJob(0);
    if(Step==4 || (Step==5 && !SurveyVisible(1)))
    {
        if(!Region.ScoutSortie && !SurveyVisible(1))return FlyAhead();
        Selected=Region.ScoutSortie?3:0;Toggle(false);bWatching=true;return true;
    }
    if(Step==11 && !Region.Charged)
    {
        if(InService>=0 || !Region.HasOutpost)return false;
        Region.ChargeStart=Lead()->GetFuelFraction();
        return Service(0,0);
    }
    if(Step==12 && Region.Recovered)
    {
        if(!Region.Analyzed && Region.Analysis<=0 && Powered(5))
        {
            const int Id=Team.IndexOfByPredicate([](const auto& C){return C.Role==EFieldRole::Scientist;});
            if(Id<0)return false;
            Assign(Id,2,EFieldTask::Work,{1040,-1320,0},-3);
            Region.Analysis=.01f;
            Notify(TEXT("Science team   /   assay requested"));return true;
        }
        if(!Region.Analyzed || Controller()->GetPawn()!=Region.Ship || !Region.Ship->bGrounded)return false;
        for(auto& C:Team)if(!FieldOps::Close(Local(C.Body),LandingSite(),2080))return false;
        Region.Science|=32;
        Advance(0);Notify(TEXT("First Horizon filed   /   Delta survey open"));
        return true;
    }
    if(Step==12){Selected=1;Toggle(false);bWatching=true;return true;}
    return Dispatch();
}
void AOdysseySurfaceOperations::PlanetTick(float Dt)
{
    auto& R=Region;
    Daylight(Dt);
    auto* Air=CastChecked<AOdysseyMantis>(Fleet[3].Pawn);
    if(R.Flight && !R.Landing && R.Ship->bGrounded && R.Ship->LandedSafely())
    {
        R.Ship->ShutdownMainEngine();
        R.Landing=true;
        Jobs[0].Site=Camp;
        Notify(TEXT("Landing confirmed   /   dispatch link open"));
        Toggle(true);
    }
    if(R.ScoutSortie)
    {
        R.FlightTime+=Dt;
        const auto Phase=Air->GetPhase();
        const FVector Here=Local(Air);
        R.PeakAGL=FMath::Max(R.PeakAGL,float(Air->HeightAGL()));
        if(Phase==AOdysseyMantis::Phase::Hover)Air->HandleAction(EOdysseyControlAction::ModeCycle);
        if(!R.ScoutHome && Air->HeightAGL()>5 && FieldOps::Close(Here,R.Survey[1].Location,2640))
        {
            R.ScoutHome=true;
            Chart(1);R.Science|=1;
            Forecast(EHorizonWeather::Drift);
            Pins={Camp};
        }
        if(Phase==AOdysseyMantis::Phase::VTOL && (R.Dust>.68f || (R.ScoutHome && Here.X<750)))
            Air->HandleAction(EOdysseyControlAction::SystemsToggle);
        if(Phase==AOdysseyMantis::Phase::Ground){R.ScoutSortie=false;Stop(3);}
    }
    static constexpr float RangeM[]={52000,42400,19500,26000};
    for(int I=0;I<4;++I)
    {
        auto* V=Fleet[I].Pawn;
        const float Articulation=I==2 && Scout()->Mode()==AOdysseySpider::Terrain::Crawl?2.8f:1.f;
        const float Load=I==1?1+.08f*(int(Carrier()->Load(0).Locked)+int(Carrier()->Load(1).Locked)):1;
        const float Cost=(V->GetSpeedMs()/RangeM[I]*Articulation*Load+(I==3?Air->FanPower()*.0017f:0));
        V->Fuel=FMath::Max(0.f,V->Fuel-Dt*Cost*(1+FMath::Max(0.f,FMath::Abs(R.Temperature)-15)*.013f));
        if(V->Fuel<.12f && !R.LowPower){R.LowPower=true;Notify(Fleet[I].Label+TEXT("   /   reserve power"));}
    }
    R.HasOutpost=Buildings[10].State==EGridState::Online && Buildings.ContainsByPredicate([this](const auto& B)
        {return B.Kind==3 && B.State==EGridState::Online && FieldOps::Close(B.At,Camp,2100);});
    if(R.ChargeStart>0 && InService<0 && Lead()->GetFuelFraction()>R.ChargeStart)
    {R.Charged=true;R.ChargeStart=0;Notify(TEXT("Reserve replenished"));}
    if(Step==11 && !R.Sheltering)
    {
        R.Sheltering=true;
        for(int I=0;I<Team.Num();++I)if(Team[I].Role==EFieldRole::Engineer || Team[I].Role==EFieldRole::Scientist)
            Assign(I,int(Team[I].Role),EFieldTask::Station,Far({6570.,-710.-105*I,0}));
    }
    if(Step==12 && R.Weather==EHorizonWeather::Storm && R.WeatherAge>31)Forecast(EHorizonWeather::Haze);
    if(R.Recovered && !R.Analyzed && R.Weather==EHorizonWeather::Haze)Forecast(EHorizonWeather::Clear);
    if(R.Analysis>0 && !R.Analyzed && Powered(5))
    {
        for(auto& C:Team)if(C.Job==-3 && FieldOps::Close(Local(C.Body),C.Target,88))R.Analysis+=Dt;
        if(R.Analysis>6)
        {
            R.Analyzed=true;R.Science|=16;Chart(8);Jobs[5].Site=R.Survey[8].Location;
            Jobs[5].Title=TEXT("Delta transect");Jobs[5].Objective=TEXT("Survey the eastern outcrop");
            for(int I=0;I<6;++I)
                Assign(I,int(Team[I].Role),EFieldTask::Station,LandingSite()+FVector(1240+(I%2)*178.,(I/2-1)*235.,0));
            Notify(TEXT("Ice-bearing glass   /   Delta transect unlocked"));
        }
    }
    if((Step==0 || Step==13) && R.WeatherAge>120)
    {
        constexpr EHorizonWeather Fronts[]={EHorizonWeather::Clear,EHorizonWeather::Static,EHorizonWeather::Haze,EHorizonWeather::Thermal,EHorizonWeather::Drift};
        Forecast(Fronts[(int(R.Hours*1.7f)+1)%5]);
        R.WeatherAge=0;
    }
    int Exposed=0;
    for(const auto& C:Team)if(!C.Seated && !Buildings.ContainsByPredicate([&](const auto& B)
        {return (B.Kind==0 || B.Kind==6) && FieldOps::Close(B.At,Local(C.Body),1090);}))++Exposed;
    R.Exposure=FMath::Clamp(R.Exposure+Dt*((FMath::Abs(R.Temperature)>33 || R.Dust>.73f)?Exposed*.007f:-.03f),0.f,1.f);
    R.Update+=Dt;
    if(R.Update>.34f)
    {
        R.Update=0;
        for(int I=0;I<4;++I)if(R.Links[I]>.18f)
            Prospect(Local(Fleet[I].Pawn),I==3 && Air->HeightAGL()>5?13700.f:2750.f);
        if(OnFoot())Prospect(Local(Controller()->GetPawn()),1750);
        Regolith(bWatching?Local(Fleet[Selected].Pawn):CaptureView?Eye:Local(Controller()->GetPawn()));
        SwitchLayers();
    }
}
void AOdysseySurfaceOperations::LavaTube()
{
    // East exit opens into a second, lower vaulted tube, accessible from both sides.
    for(int I=0;I<19;++I)
    {
        const double X=10900+I*349.,Y=I<4?0:852*(1-FMath::Cos((I-4)*UE_PI/14.));
        const double Roof=710+77*FMath::Sin(I*.8);
        for(int Side:{-1,1})
        {
            const double Gap=I==9?425:550;
            NewPiece(TEXT("LavaFlow"),Far({X,Y+Side*(Gap+317),248}),FRotator(6,I*27,Side*9),{8.8,7.2,9.1});
            Solid(Far({X,Y+Side*(Gap+242),251}),{372,483,638});
        }
        NewPiece(TEXT("LavaFlow"),Far({X,Y,Roof}),FRotator(0,I*4,3),{13,23,4.6});
        Solid(Far({X,Y,Roof}),{365,1470,305});
        if(I==14)
        {
            NewPiece(TEXT("Console"),Far({X,Y-358,0}),FRotator(0,90,0));
            Lamp(Far({X,Y-305,192}),{.37,.71,.98},780,410);
            Region.Survey.Add({TEXT("Return vent"),Far({X,Y,0}),720});
        }
    }
    // Wide backing ridge hides the far portal from the basin.
    for(int I=0;I<15;++I)
        NewPiece(TEXT("Escarpment"),Far({8950.+I*454.,-1950.,-140}),FRotator(0,I*67,0),{22,19,12+7.*FMath::Sin(.46*I)});
}
