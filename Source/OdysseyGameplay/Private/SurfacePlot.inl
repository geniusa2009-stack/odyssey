// Slate overlay within the existing gameplay HUD. Touch and mouse use the same normalized plot.
const float W=Size.X;
const FLinearColor Ink(.006,.016,.025,.96),Muted(.42,.58,.66),Sky(.25,.83,.92),Leaf(.48,.91,.72);
auto Point=[&](float X,float Y){return FVector2f(W*X,S*Y);};
auto Tile=[&](float X,float Y,float DX,float DY,FLinearColor Tint,int Layer=0)
{
    const FSlateRoundedBoxBrush Brush(Tint,3.f);
    FSlateDrawElement::MakeBox(Out,L+Layer,G.ToPaintGeometry(Point(DX,DY),FSlateLayoutTransform(Point(X,Y))),&Brush,ESlateDrawEffect::None,Tint);
};
auto Draw=[&](float X,float Y,const FString& Word,const FSlateFontInfo& Face,FLinearColor Tint,float Width=.62f)
{
    FString Label=Word;
    if(Measure(Word,Face).X>Width*W)Label=Word.Left(FMath::Max(1,int(Word.Len()*Width*W/Measure(Word,Face).X)-2))+TEXT("…");
    Text(Out,L+7,G,Point(X,Y),Label,Face,Tint);
};
auto PathLine=[&](FVector2f A,FVector2f B,FLinearColor Tint,float Weight=1.f)
{
    TArray<FVector2f> Pts{A,B};
    FSlateDrawElement::MakeLines(Out,L+(Ops->Region.Active?3:2),G.ToPaintGeometry(),Pts,ESlateDrawEffect::None,Tint,true,Weight);
};
auto Halo=[&](FVector2f A,float R,FLinearColor Tint,float Weight=1.f)
{
    TArray<FVector2f> Pts;
    for(int I=0;I<=36;++I){float Phi=I*UE_PI/18;Pts.Add(A+FVector2f(FMath::Cos(Phi),FMath::Sin(Phi))*R);}
    FSlateDrawElement::MakeLines(Out,L+3,G.ToPaintGeometry(),Pts,ESlateDrawEffect::None,Tint,true,Weight);
};
const TCHAR* Sections[]={TEXT("01   Mission"),TEXT("02   Fleet"),TEXT("03   Crew"),TEXT("04   Logistics"),TEXT("05   Service")};
const TCHAR* Grid[]={TEXT("OFFLINE"),TEXT("LOW"),TEXT("ONLINE"),TEXT("FAULT")};
const TCHAR* Roles[]={TEXT("Pilot"),TEXT("Engineer"),TEXT("Science"),TEXT("Medic"),TEXT("Specialist")};
const TCHAR* Tasks[]={TEXT("Standby"),TEXT("Follow"),TEXT("Station"),TEXT("Board"),TEXT("Seated"),TEXT("Exit"),TEXT("Work"),TEXT("Recover"),TEXT("Return")};
const TCHAR* Alerts[]={TEXT("Clear"),TEXT("Sensor fault"),TEXT("Wheel fault"),TEXT("Blackout"),TEXT("Loose rail"),TEXT("Link lost"),TEXT("Blocked"),TEXT("Dust")};
const int Page=Ops->Tab;
const bool Building=Ops->bPreview;
Tile(.019,.035,.962,Building?.185f:.935f,Ink);
Tile(.69,.224,.291,.684,Ink);
Tile(.032,.065,.003,.045,Sky,1);
Draw(.046,.058,TEXT("ODYSSEY"),Big,White);
Draw(.195,.076,Ops->Region.Active?TEXT("P L A N E T A R Y    /    0 1"):TEXT("S U R F A C E    /    C O M M A N D"),Small,Sky,.33);
Draw(.535,.071,Ops->Region.Active?FString::Printf(TEXT("%02d:%02d    /    %s    %.0f°C"),int(Ops->Region.Hours),int(Ops->Region.Hours*60)%60,*Ops->WeatherLabel(),Ops->Region.Temperature):FString::Printf(TEXT("%s    /    %.0f kW reserve"),Alerts[int(Ops->Incident)],Ops->OutputKW-Ops->DemandKW),Small,Ops->Incident==EFieldEvent::None?Muted:Amber,.22);
Draw(.769,.071,FString::Printf(TEXT("LINK  %.0f%%"),Ops->Signal*100),Small,Ops->Signal>.5?Sky:Amber);
Draw(.898,.07,TEXT("EXIT    ×"),Small,White);
for(int I=0;I<5;++I)
{
    const float X=.035f+I*.186f;
    if(I==Page){Tile(X,.135,.178,.079,Al(Sky,.095),1);Tile(X,.211,.178,.0035,Sky,1);}
    Draw(X+.011,.157,Sections[I],Body,Page==I?White:Muted,.162);
}
if(!Building)
{
    Draw(.046,.248,Ops->bCrewReady?Ops->Objective():TEXT("Waiting for crew check-in"),Body,White,.61);
    if(Ops->Region.Active)Tile(.048,.32,.613,.445,{.024,.072,.085,1},0);
    else Tile(.048,.32,.613,.445,{.012,.037,.052,1},1);
    if(Ops->Region.Active)
    {
#include "PlanetChart.inl"
    }
    else
    {
    auto MapPoint=[&](FVector V)
    {
        return Point(.048+.613*FMath::Clamp((V.X+2100.)/13300.,0.,1.),.32+.445*FMath::Clamp((V.Y+3800.)/7600.,0.,1.));
    };
    for(int I=-2;I<=11;++I)PathLine(MapPoint({I*1000.,-3800,0}),MapPoint({I*1000.,3800,0}),Al(Muted,.15));
    for(int I=-3;I<=3;++I)PathLine(MapPoint({-2100,I*1000.,0}),MapPoint({11200,I*1000.,0}),Al(Muted,.15));
    // Echo envelopes and tunnel boundary. Grid interval is ten metres.
    const FVector2f Echo=MapPoint(Ops->Jobs[0].Site);
    for(int I=1;I<=4;++I)Halo(Echo,I*.023f*S,Al(Amber,.65f-I*.12f));
    for(float Sign:{-1.f,1.f})
    {
        FVector2f Previous=MapPoint({7280,Sign*510,0});
        for(int K=0;K<12;++K)
        {
            auto Q=MapPoint({7490.+301*K,Sign*((K==0 || K==5)?483:529),0});
            PathLine(Previous,Q,Al(Amber,.66),2);Previous=Q;
        }
    }
    FVector2f Prev=MapPoint(Ops->Fleet[Ops->Selected].LastFix);
    for(const auto& Pin:Ops->Pins)
    {
        auto Q=MapPoint(Pin);
        PathLine(Prev,Q,Al(Sky,.66),1.5);Halo(Q,.008*S,Sky);Prev=Q;
    }
    for(const auto& Known:Ops->Discoveries)Halo(MapPoint(Known),.017*S,Leaf,2);
    for(const auto& ModuleRef:Ops->Buildings)
    {
        auto P=MapPoint(ModuleRef.At);
        float R=ModuleRef.Kind==6?S*.016:S*.008;
        auto Tint=ModuleRef.State==EGridState::Online?Leaf:ModuleRef.State==EGridState::Offline?Muted:Amber;
        for(int J=0;J<4;++J)
        {
            float Theta=UE_PI*.5f*J;
            FVector2f A(FMath::Cos(Theta)*R,FMath::Sin(Theta)*R),B(-A.Y,A.X);
            PathLine(P+A,P+B,Tint,1.5);
        }
    }
    for(int I=0;I<6;++I)
    {
        auto& C=Ops->Team[I];auto P=MapPoint(Ops->Local(C.Body));
        Halo(P,.0045f*S,White,1.6f);
        if(Page==2 && Ops->Member==I)Halo(P,.017*S,Amber,2);
    }
    for(int I=0;I<4;++I)
    {
        const auto& V=Ops->Fleet[I];auto P=MapPoint(V.LastFix);
        const auto Tone=V.Damaged()?Amber:Sky;
        const auto A=V.Pawn->GetActorForwardVector();FVector2f Tip(A.X*S*.013,A.Y*S*.013),Side(-Tip.Y*.67,Tip.X*.67);
        PathLine(P+Tip,P-Tip+Side,Tone,2.6);
        PathLine(P+Tip,P-Tip-Side,Tone,2.6);
        if(I==Ops->Selected)Halo(P,.022*S,Sky,1.45);
        const float Offset=I%2?.042f:-.071f;
        Draw(FMath::Min(P.X/W-.019f,.599f),P.Y/S+Offset,V.Label,Small,Tone,.08);
    }
    auto Me=MapPoint(Ops->Local(GetOwningPlayerPawn()));
    Halo(Me,.011*S,White,2);Halo(Me,.017*S,Al(White,.5));
    if(Ops->Jobs.IsValidIndex(Ops->ActiveJob))Halo(MapPoint(Ops->Jobs[Ops->ActiveJob].Site),.026*S,Amber,1.8);
    Draw(.058,.342,TEXT("BASE   /   01"),Small,Muted);
    Draw(.352,.342,TEXT("FOB   /   ")+FString(Grid[int(Ops->Buildings[10].State)]),Small,Muted);
    Draw(.526,.342,Ops->bSample?TEXT("SEAM   /   LOGGED"):TEXT("UNKNOWN ECHO"),Small,Amber,.13);
    Draw(.058,.719,TEXT("10 m    +    Select map to plot"),Small,Muted);
    Draw(.466,.719,FString::Printf(TEXT("%02d modules   ·   %02d crew"),Ops->Buildings.Num(),Ops->Team.Num()),Small,Muted,.19);
    }
    if(Page==4 || Page==3)
    {
        auto List=Ops->Diagnostics(Page==3?1:Ops->Selected);
        for(int I=0;I<List.Num();++I)Draw(.048+.314*(I%2),.78+.034*(I/2),List[I],Small,I==0?Sky:White,.303);
    }
    else if(Page==2)
    {
        for(int I=0;I<6;++I)
        {
            const auto& C=Ops->Team[I];
            Draw(.048+.209*(I%3),.798+.055*(I/3),FString::Printf(TEXT("%02d  %s   /   %s"),I+1,Roles[int(C.Role)],Tasks[int(C.Task)]),Small,I==Ops->Member?Sky:White,.2);
        }
    }
    else
    {
        for(int I=0;I<4;++I)
        {
            const auto& V=Ops->Fleet[I];float X=.048+I*.156;
            const auto Mode=V.Blocked?TEXT("Blocked"):V.Hold?TEXT("Hold"):V.Order==EFieldOrder::Route?TEXT("Transit"):V.Order==EFieldOrder::Follow?TEXT("Follow"):V.Pawn->IsOccupied()?TEXT("Manual"):TEXT("Park");
            Draw(X,.795,V.Label+TEXT("   /   ")+Mode,Small,V.Damaged()?Amber:White,.153);
            Bar(Out,L+2,G,Point(X,.845),Point(.098,.005),V.Pawn->GetFuelFraction(),Sky);
            Draw(X,.861,FString::Printf(TEXT("%.1f m/s    %.0f%%"),V.Pawn->GetSpeedMs(),100*V.Pawn->GetFuelFraction()),Small,Muted,.15);
        }
    }
    if(Ops->Region.Active && Page==0 && Ops->Step<13)
        Draw(.047,.917,FString::Printf(TEXT("FIRST HORIZON     /     %s    ·    PV %.1f kW    ·    %.1f kWh remote"),*Ops->ThermalLabel(),11*Ops->Region.Solar,Ops->Region.RemoteKWh),Small,Muted,.62);
    else if(Page==0 && Ops->ActiveJob<0 && Ops->Jobs.IsValidIndex(Ops->RowIndex))
    {
        const auto& Brief=Ops->Jobs[Ops->RowIndex];
        Draw(.047,.917,FString::Printf(TEXT("%s    /    %s    /    %s    ·    +%d XP"),*Brief.Required,Roles[Brief.Crew],*Brief.Environment,Brief.Reward),Small,Muted,.62);
    }
    else Draw(.047,.917,Ops->Report,Small,Muted,.62);
}
else
{
    Tile(.035,.803,.586,.124,Ink);
    Draw(.053,.822,Ops->Placement,Body,Ops->bValid?Leaf:Amber);
    Draw(.053,.869,FString::Printf(TEXT("%.1f m   /   %.1f m    ·    %.0f°"),Ops->Candidate.X/100,Ops->Candidate.Y/100,Ops->Orientation),Small,White);
}
Draw(.71,.25,Building?TEXT("PLACEMENT"):Ops->Region.Active && Page==0 && Ops->Step<13?TEXT("FLIGHT PLAN"):Page==0 && Ops->ActiveJob<0?TEXT("MISSION QUEUE"):Page==4?TEXT("SERVICE BAY"):TEXT("ACTIONS"),Small,Sky);
auto Options=Ops->Menu();
for(int I=0;I<Options.Num();++I)
{
    const float Y=.299f+.065f*I;
    if(I==Ops->RowIndex)
    {
        Tile(.699,Y,.263,.061,Al(Sky,.145),2);
        Tile(.699,Y,.0025,.061,Sky,3);
    }
    Draw(.711,Y+.016,Options[I],Body,I==Ops->RowIndex?Sky:White,.228);
    Draw(.944,Y+.016,TEXT("›"),Body,Muted);
}
if(!Building)
{
    const bool Working=Ops->InService>=0 || Ops->FieldTarget>=0 || Ops->Carrier()->Busy();
    Draw(.709,.918,Working?TEXT("IN PROGRESS"):TEXT("TAB   Close     ↵   Select"),Small,Working?Sky:Muted,.25);
    if(Working)Bar(Out,L+3,G,Point(.709,.902),Point(.24,.005),Ops->FieldTarget>=0?Ops->FieldTime/8:Ops->InService>=0?1-Ops->ServiceTime/7:Ops->Carrier()->Progress(),Sky);
}
