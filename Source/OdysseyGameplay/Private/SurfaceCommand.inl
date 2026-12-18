void AOdysseySurfaceOperations::Toggle(bool Show)
{
    bPanel=Show;bWatching=false;
    if(!Show && bPreview)Cancel();
    auto* PC=Controller();
    if(!PC)return;
    if(!bQA)
    {
        PC->bShowMouseCursor=Show;
        if(Show)PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        else PC->SetInputMode(FInputModeGameOnly());
    }
    if(auto* Router=UOdysseyInputRouter::FindFor(PC))
        if(auto* Touch=Router->GetTouchControls())Touch->SetVisibility(Show?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
}
bool AOdysseySurfaceOperations::Handle(EOdysseyControlAction Action)
{
    if(bPanel || bWatching)return true;
    if(Action==EOdysseyControlAction::Interact && OnFoot())
    {
        if(Nearby({0,-1370,0},322)){Tab=0;Toggle(true);return true;}
        for(int I=0;I<4;++I)if(Nearby(Local(Fleet[I].Pawn),454) && (Fleet[I].Damaged() || InBay(I) || I==1))
        {Selected=I;Tab=I==1 && !InBay(I)?3:4;Toggle(true);return true;}
    }
    return false;
}
TArray<FString> AOdysseySurfaceOperations::Menu() const
{
    using namespace FieldOps;
    TArray<FString> Items;
    if(bPreview)return {TEXT("Confirm deployment"),TEXT("Rotate 90°"),bSnap?TEXT("Disconnect snap"):TEXT("Snap connectors"),TEXT("Shift west"),TEXT("Shift east"),TEXT("Shift north"),TEXT("Shift south"),TEXT("Cancel placement")};
    if(Tab==0)
    {
        if(Region.Active && Step<13 && ActiveJob<=0)
        {
            return {HorizonAction(),!Region.Flight?FString(Region.Site?TEXT("LZ 02   /   south"):TEXT("LZ 01   /   north")):(bPaused?FString(TEXT("Resume convoy")):FString(TEXT("Hold convoy"))),
                TEXT("Regroup followers"),TEXT("Fleet telemetry"),TEXT("Crew assignments"),TEXT("Logistics"),TEXT("Service"),
                Region.Forecast?TEXT("Sector map"):TEXT("Regional map"),TEXT("Track operation")};
        }
        if(ActiveJob<0)
        {
            for(const auto& J:Jobs)Items.Add(J.Title+(J.Status==EJobStatus::Complete?TEXT("   /   filed"):J.Status==EJobStatus::Failed?TEXT("   /   retry"):TEXT("")));
        }
        else
        {
            static const TCHAR* Actions[]={TEXT("Accept"),TEXT("Assign expedition"),TEXT("Load next rail"),TEXT("Launch convoy"),TEXT("Track fleet"),TEXT("Place next module"),TEXT("Scout cave"),TEXT("Drop repeater"),TEXT("Scan mineral seam"),TEXT("Send engineer"),TEXT("Retrieve core"),TEXT("Bring team home"),TEXT("Track fleet"),TEXT("Report")};
            Items.Add(ActiveJob==0?FString(Actions[Step]):TEXT("Mark objective"));
            Items.Add(bPaused?TEXT("Resume convoy"):TEXT("Hold convoy"));
            Items.Add(TEXT("Regroup followers"));
            Items.Add(TEXT("Fleet command"));
            Items.Add(TEXT("Crew assignments"));
            Items.Add(TEXT("Cargo and modules"));
            Items.Add(TEXT("Service diagnostics"));
            Items.Add(TEXT("Recall mission"));
            Items.Add(TEXT("Watch operation"));
        }
    }
    if(Tab==1)
    {
        const auto Head=LeaderIndex<0?FString(TEXT("Player")):Fleet[LeaderIndex].Label;
        Items={TEXT("Vehicle   /   ")+Fleet[Selected].Label,TEXT("Drive plotted route"),TEXT("Clear waypoints"),TEXT("Leader   /   ")+Head,
            Pattern==0?TEXT("Formation   /   Line"):Pattern==1?TEXT("Formation   /   Offset"):TEXT("Formation   /   All"),
            TEXT("Join convoy"),TEXT("Park vehicle"),TEXT("Remote MULE"),TEXT("Release repeater")};
    }
    if(Tab==2)
    {
        const auto& C=Team[Member];
        Items={FString::Printf(TEXT("Crew  %02d   /   %s"),Member+1,Roles[int(C.Role)]),FString(TEXT("New duty   /   "))+Roles[Role],
            TEXT("Assign and follow"),TEXT("Work at waypoint"),C.Seated?TEXT("Leave NOMAD"):TEXT("Board NOMAD"),TEXT("Report to lab"),TEXT("Hold station"),TEXT("Restore power")};
    }
    if(Tab==3)
    {
        Items={FString(TEXT("Cargo   /   "))+Cargo[LoadType],TEXT("Load rail 01"),TEXT("Load rail 02"),
            FString(TEXT("Kit   /   "))+Units[Module].Name,TEXT("Preview port"),TEXT("Preview starboard"),TEXT("Build at waypoint"),
            TEXT("Unload freight"),TEXT("Scan science point")};
    }
    if(Tab==4)
        Items={TEXT("Vehicle   /   ")+Fleet[Selected].Label,TEXT("Top up battery"),TEXT("Garage overhaul"),TEXT("Swap payload"),
            TEXT("Work lights"),FString::Printf(TEXT("Field repair   /   %d kits"),Supply),TEXT("Replenish supplies")};
    return Items;
}
void AOdysseySurfaceOperations::Choose(int Row)
{
    if(!Menu().IsValidIndex(Row))return;
    const FVector At=Pins.Num()?Pins.Last():Local(Controller()->GetPawn());
    RowIndex=Row;
    auto Page=[this](int To){Tab=To;RowIndex=0;};
    bool Ok=true;
    if(bPreview)
    {
        if(Row==0)Ok=Commit();
        else if(Row==7)Cancel();
        else
        {
            static const FVector Shift[]={{},{},{},{-25,0,0},{25,0,0},{0,-25,0},{0,25,0}};
            Preview(Module,Candidate+Shift[Row],Orientation+(Row==1?90:0),Row==2?!bSnap:bSnap);
        }
    }
    else if(Tab==0)
    {
        if(Region.Active && ActiveJob<=0 && Step<13)
        {
            if(Row==0)
            {
                const FString Previous=Report;
                Ok=HorizonOrder();
                if(!Ok)
                {
                    if(Previous==Report)Notify(bPreview?Placement:HorizonAction()+TEXT("   /   pending"));
                    return;
                }
            }
            else if(Row==1 && !Region.Flight){Region.Site=1-Region.Site;Jobs[0].Site=LandingSite();}
            else if(Row==1)Convoy(!bPaused);
            else if(Row==2)Convoy(false,true);
            else if(Row<7)Page(Row-2);
            else if(Row==7)Region.Forecast=1-Region.Forecast;
            else
            {
                Selected=Region.ScoutSortie?3:Step>=6 && Step<11?2:Step==5 || Step==2?1:0;
                Toggle(false);bWatching=true;
            }
        }
        else if(ActiveJob<0){Ok=StartJob(Row);RowIndex=0;}
        else if(Row==0)
        {
            if(ActiveJob!=0){Pins={Jobs[ActiveJob].Site};Page(1);}
            else if(Step==4 || Step==12)Page(1);
            else Ok=Dispatch();
        }
        else if(Row==1)Convoy(!bPaused);
        else if(Row==2)Convoy(false,true);
        else if(Row<7)Page(Row-2);
        else if(Row==8)
        {
            Selected=Step>=6 && Step<=9?2:Step==4 || Step==12?0:1;
            if(OnFoot()){Toggle(false);bWatching=true;}else Ok=false;
        }
        else
        {
            auto& J=Jobs[ActiveJob];J.Status=EJobStatus::Failed;
            Notify(J.Failure+TEXT("   /   reselect to resume"));ActiveJob=-1;RowIndex=0;
        }
    }
    else if(Tab==1)
    {
        if(Row==0)Selected=(Selected+1)%4;
        if(Row==1)
        {
            Ok=Pins.Num() && Route(Selected,Pins[0],4.2);
            if(Ok)Fleet[Selected].Route=Pins;
        }
        if(Row==2)Pins.Reset();
        if(Row==3)LeaderIndex=LeaderIndex==3?-1:LeaderIndex+1;
        if(Row==4)Pattern=(Pattern+1)%3;
        if(Row==5)Formation(LeaderIndex,1200,Pattern);
        if(Row==6)Stop(Selected);
        if(Row==7)
        {
            Stop(1);FText Why;
            auto* M=UOdysseyPossessionManager::FindFor(Controller());
            Ok=M && OnFoot() && !Carrier()->Busy() && M->PossessRemote(Carrier(),Why);
            if(Ok)Toggle(false);
        }
        if(Row==8)Ok=DeployRepeater();
    }
    else if(Tab==2)
    {
        auto& C=Team[Member];
        if(Row==0){Member=(Member+1)%6;Role=int(Team[Member].Role);}
        if(Row==1)Role=(Role+1)%5;
        if(Row==2)Assign(Member,Role,EFieldTask::Follow,{});
        if(Row==3)Assign(Member,Role,EFieldTask::Work,At);
        if(Row==4)Assign(Member,Role,C.Seated?EFieldTask::Exit:EFieldTask::Board,{},0);
        if(Row==5)Assign(Member,Role,EFieldTask::Station,{720,-1620,0});
        if(Row==6)Assign(Member,Role,EFieldTask::Hold,Local(C.Body));
        if(Row==7)
        {
            Ok=Role==1 && Buildings[2].Fault && Supply>0;
            if(Ok)Assign(Member,Role,EFieldTask::Work,Buildings[2].At+FVector(215,0,0),-2);
        }
    }
    else if(Tab==3)
    {
        if(Row==0)LoadType=(LoadType+1)%7;
        if(Row==1 || Row==2)Ok=Load(Row-1,LoadType);
        if(Row==3)Module=(Module+1)%8;
        if(Row==4 || Row==5)Preview(Module,Carrier()->GroundTarget(Row-4)-GetActorLocation(),0,true);
        if(Row==6)Preview(Module,At,0,true);
        if(Row==7)
        {
            Ok=false;
            for(int I=0;I<2 && !Ok;++I)
            {
                auto& L=Carrier()->Load(I);
                if(!L.Locked)continue;
                const auto UnloadAt=Carrier()->GroundTarget(I);
                if(Pallets[I]->IsVisible() && FieldOps::Close(UnloadAt,Pallets[I]->GetComponentLocation(),242))
                {
                    if(!FieldOps::Close(Local(Carrier()),{},155))continue;
                    Pallets[I]->SetVisibility(false);
                }
                Ok=Carrier()->HandleLoad(I,false,UnloadAt,L.Type,L.Id);
                if(Ok && L.Type==ESurfaceCargo::Repair)Restock[I]=-1;
            }
        }
        if(Row==8)Ok=Scan();
    }
    else
    {
        if(Row==0)Selected=(Selected+1)%4;
        if(Row>=1 && Row<=4)Ok=Service(Selected,Row-1);
        if(Row==5)Ok=Repair(Selected,false);
        if(Row==6){Ok=InBay(Selected) && Spare>0 && Supply<6;if(Ok){++Supply;--Spare;}}
    }
    if(!Ok)Notify(bPreview?Placement:TEXT("Check location, equipment and park brake"));
    else {bDirty=true;FOdysseyGameplayFeedback::Fire(this,EOdysseyFeedback::Button,.65);}
}
void AOdysseySurfaceOperations::Click(float X,float Y)
{
    if(Y<.128f && X>.886f){Toggle(false);return;}
    if(Y>=.135 && Y<.22 && X>.035 && X<.965)
    {
        if(bPreview)Cancel();
        Tab=FMath::Clamp(int((X-.035)/.186),0,4);RowIndex=0;return;
    }
    if(X>=.696 && X<=.975 && Y>=.299 && Y<.885)Choose(int((Y-.299)/.065));
    if(!bPreview && X>.048 && X<.661 && Y>.32 && Y<.765)
    {
        const double Width=Region.Active?(Region.Forecast?204800.:55000.):13300.;
        const double Height=Region.Active?(Region.Forecast?204800.:27700.):7600.;
        const FVector Point(((X-.048)/.613-.5)*Width+(Region.Active?(Region.Forecast?0:18700):4550),((Y-.32)/.445-.5)*Height,0);
        if(Pins.Num()>=8 || (Pins.Num()==3 && Pins[0]==Camp))Pins.Reset();
        Pins.Add(Point);Notify(FString::Printf(TEXT("Waypoint  %02d    /    %.1f m, %.1f m"),Pins.Num(),Point.X/100,Point.Y/100));
    }
}
void AOdysseySurfaceOperations::Input()
{
    auto* PC=Controller();if(!PC || bQA)return;
    auto Key=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
    if(Key(EKeys::Tab) || Key(EKeys::Gamepad_Special_Right)){Toggle(!bPanel);return;}
    if(!bPanel)return;
    if(Key(EKeys::Left) || Key(EKeys::Right)){Cancel();Tab=(Tab+(Key(EKeys::Left)?4:1))%5;RowIndex=0;}
    if(Key(EKeys::Down) || Key(EKeys::Up))RowIndex=FMath::Clamp(RowIndex+(Key(EKeys::Down)?1:-1),0,Menu().Num()-1);
    if(Key(EKeys::Enter) || Key(EKeys::Gamepad_FaceButton_Bottom))Choose(RowIndex);
    int W=0,H=0;PC->GetViewportSize(W,H);if(W==0 || !H)return;
    float X=0,Y=0;bool Held=false;
    PC->GetInputTouchState(ETouchIndex::Touch1,X,Y,Held);
    if(Held && !bPointer)Click(X/W,Y/H);
    else if(!Held && Key(EKeys::LeftMouseButton) && PC->GetMousePosition(X,Y))Click(X/W,Y/H);
    bPointer=Held;
}
