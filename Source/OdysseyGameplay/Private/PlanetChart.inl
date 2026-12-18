// Survey tiles and links share the exact world-to-map projection used for touch plotting.
const auto& R=Ops->Region;
const double Span=R.Forecast?204800.:55000.,Depth=R.Forecast?204800.:27700.;
const double West=R.Forecast?-102400.:-8800.;
auto Project=[&](FVector P)
{
    return Point(.048+.613*FMath::Clamp((P.X-West)/Span,0.,1.),.32+.445*FMath::Clamp(.5+P.Y/Depth,0.,1.));
};
auto Inside=[&](FVector P){return P.X>West && P.X<West+Span && FMath::Abs(P.Y)<Depth*.5;};
// One atlas sample in terrain UVs. Batch each contiguous strip of unexplored cells as one mask.
static TStrongObjectPtr<UTexture2D> Relief(LoadObject<UTexture2D>(nullptr,TEXT("/Game/Region01/Environment/T_R01_Survey.T_R01_Survey")));
if(Relief.IsValid())
{
    FSlateImageBrush SurveyTile(Relief.Get(),FVector2f(1024,1024));
    SurveyTile.SetUVRegion(FBox2d(FVector2d(.5+West/204800.,.5-Depth/409600.),
                                 FVector2d(.5+(West+Span)/204800.,.5+Depth/409600.)));
    FSlateDrawElement::MakeBox(Out,L+1,G.ToPaintGeometry(Point(.613,.445),FSlateLayoutTransform(Point(.048,.32))),
        &SurveyTile,ESlateDrawEffect::None,FLinearColor(1.08f,1.25f,1.21f,1));
}
const int EastCell=FMath::CeilToInt((West+Span)/5000.);
const int SouthCell=FMath::CeilToInt(Depth/10000.);
const auto* MaskBrush=FCoreStyle::Get().GetBrush("WhiteBrush");
for(int Y=-SouthCell;Y<SouthCell;++Y)
{
    for(int X=FMath::FloorToInt(West/5000.);X<EastCell;)
    {
        if(R.Known.Contains(FIntPoint(X,Y))){++X;continue;}
        const int Begin=X++;
        while(X<EastCell && !R.Known.Contains(FIntPoint(X,Y)))++X;
        const auto A=Project({Begin*5000.,Y*5000.,0}),B=Project({X*5000.,Y*5000.+5000,0});
        FSlateDrawElement::MakeBox(Out,L+2,G.ToPaintGeometry(B-A,FSlateLayoutTransform(A)),MaskBrush,
            ESlateDrawEffect::None,FLinearColor(.005f,.015f,.024f,1));
    }
}
const int Spacing=R.Forecast?20000:5000;
for(int I=-5;I<=10;++I)
{
    if(Inside({I*double(Spacing),0,0}))PathLine(Project({I*double(Spacing),-Depth,0}),Project({I*double(Spacing),Depth,0}),Al(Muted,.17));
    if(FMath::Abs(I*Spacing)<Depth*.5)PathLine(Project({West,I*double(Spacing),0}),Project({West+Span,I*double(Spacing),0}),Al(Muted,.17));
}
// Draw chain of discovered sites and the projected path independently.
for(int I=1;I<=4;++I)if(Ops->SurveyVisible(I))
    PathLine(Project(R.Survey[I-1].Location),Project(R.Survey[I].Location),Al(Leaf,.41f),1.3);
auto Start=Project(Ops->Fleet[Ops->Selected].LastFix);
for(auto Site:Ops->Pins)
{
    if(!Inside(Site))continue;
    const auto End=Project(Site);
    PathLine(Start,End,Sky,1.2);Halo(End,.007*S,Sky);Start=End;
}
for(int I=0;I<R.Survey.Num();++I)
{
    const auto& Site=R.Survey[I];
    if(!Inside(Site.Location) || !Site.Found)continue;
    auto P=Project(Site.Location);
    Halo(P,.008*S,I==7?Amber:Leaf,1.5f);
    if(!R.Forecast && I==1)Draw(P.X/W-.032,P.Y/S+.038,Site.Name,Small,Leaf,.109);
    if(!R.Forecast && (I==0 || I==2))Draw(P.X/W-.034,P.Y/S+.066,I==0?TEXT("Base basin"):TEXT("Relay notch"),Small,Muted,.108);
    if(R.Forecast && I>=5)Draw(FMath::Min(.52f,P.X/W+.008f),P.Y/S-.015,Site.Name,Small,I==7?Amber:Muted,.108);
}
for(const auto& B:Ops->Buildings)if(Inside(B.At) && (B.At.X<20000 || Ops->SurveyVisible(2)))
{
    const auto P=Project(B.At);const bool Online=B.State==EGridState::Online;
    Tile(P.X/W-.0017,P.Y/S-.003,.0034,.006,Online?Leaf:Muted,3);
    if(B.Kind!=3 || !Online)continue;
    const double Range=R.Forecast?59800.:8600.;
    // A local quality ring in sector view, the nominal radio horizon in the wide view.
    for(int I=0;I<80;++I)
    {
        const double A=I*UE_PI/40;
        auto U=B.At+FVector(FMath::Cos(A),FMath::Sin(A),0)*Range;
        auto V=B.At+FVector(FMath::Cos(A+.05),FMath::Sin(A+.05),0)*Range;
        if(Inside(U)&&Inside(V))PathLine(Project(U),Project(V),Al(Sky,.36f));
    }
}
for(auto& C:Ops->Team)
{
    const auto H=Ops->Local(C.Body);
    if(Inside(H) && !C.Seated)Halo(Project(H),.0036*S,White,1);
}
for(int I=0;I<4;++I)
{
    auto& V=Ops->Fleet[I];if(!Inside(V.LastFix))continue;
    const auto P=Project(V.LastFix);
    auto Tone=R.Links[I]<.3f || V.Damaged()?Amber:Sky;
    auto Heading=V.Pawn->GetActorForwardVector();
    FVector2f Tip(Heading.X*S*.011f,Heading.Y*S*.011f),Side(-Tip.Y*.72f,Tip.X*.72f);
    if(Ops->Selected!=I && (P-Project(Ops->Fleet[Ops->Selected].LastFix)).Size()<S*.035)
    {
        Halo(P,.004*S,Tone,1.2f);continue;
    }
    PathLine(P+Tip,P-Tip+Side,Tone,2);PathLine(P+Tip,P-Tip-Side,Tone,2);
    if(Ops->Selected==I)
    {
        Halo(P,.021*S,Tone,1.5f);
        Draw(FMath::Clamp(P.X/W-.036f,.055f,.53f),FMath::Clamp(P.Y/S-.085f,.388f,.644f),
            FString::Printf(TEXT("%s  %.0f%%"),*V.Label,R.Links[I]*100),Small,Tone,.123);
    }
}
auto Target=Project(Ops->LandingSite());
Halo(Target,S*.013,Amber,1.5f);
auto User=Project(Ops->Local(GetOwningPlayerPawn()));
Halo(User,S*.006,White,2);
Draw(.058,.338,R.Forecast?TEXT("REGION   /   01"):TEXT("BASIN   /   01"),Small,Muted);
Draw(.264,.338,FString::Printf(TEXT("%02d   /   %02d sites"),R.Survey.FilterByPredicate([](const auto& Site){return Site.Found;}).Num(),R.Survey.Num()),Small,Muted);
Draw(.453,.338,R.HasOutpost?TEXT("OUTPOST   /   ONLINE"):TEXT("UPLINK   /   PENDING"),Small,R.HasOutpost?Leaf:Amber,.193);
Draw(.058,.712,R.Forecast?TEXT("200 m    /    radio horizon"):TEXT("50 m    /    select to route"),Small,Muted);
Draw(.409,.712,FString::Printf(TEXT("GRID     %.0f kW     /     %.1f kWh"),Ops->OutputKW-Ops->DemandKW,Ops->StoreKWh),Small,Muted,.237);
