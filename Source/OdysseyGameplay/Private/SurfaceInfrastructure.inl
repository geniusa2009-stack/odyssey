UStaticMeshComponent* AOdysseySurfaceOperations::NewPiece(FString Model,FVector At,FRotator Rot,FVector Scale)
{
    auto* C=NewObject<UStaticMeshComponent>(this);
    C->SetupAttachment(RootComponent);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCanEverAffectNavigation(false);
    C->SetStaticMesh(AOdysseyMule::Asset(Model));
    if(Region.Active && (Model==TEXT("LavaFlow") || Model==TEXT("Escarpment")))
    {
        const TCHAR* Rock=Model==TEXT("LavaFlow")?TEXT("/Game/Region01/Environment/MI_R01_Flow.MI_R01_Flow")
            :TEXT("/Game/Region01/Environment/MI_R01_Ridge.MI_R01_Ridge");
        C->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Rock));
    }
    C->SetRelativeTransform(FTransform(Rot,At,Scale));
    C->SetCullDistance(23000);
    C->RegisterComponent();
    return C;
}
UBoxComponent* AOdysseySurfaceOperations::Solid(FVector At,FVector Full,float Yaw,float Pitch)
{
    auto* C=NewObject<UBoxComponent>(this);
    C->SetupAttachment(RootComponent);
    C->SetRelativeLocationAndRotation(At,FRotator(Pitch,Yaw,0));
    C->InitBoxExtent(Full*.5);
    C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    C->SetCanEverAffectNavigation(false);
    C->RegisterComponent();
    return C;
}
UPointLightComponent* AOdysseySurfaceOperations::Lamp(FVector At,FLinearColor Tint,float Intensity,float Radius)
{
    auto* L=NewObject<UPointLightComponent>(this);
    L->SetupAttachment(RootComponent);L->SetRelativeLocation(At);
    L->SetLightColor(Tint);L->SetAttenuationRadius(Radius);L->SetIntensity(Intensity);
    L->SetCastShadows(false);L->MaxDrawDistance=4700;L->RegisterComponent();return L;
}
void AOdysseySurfaceOperations::StartDeploy(int K,FVector At,float Yaw,bool Instant)
{
    auto& B=Buildings.AddDefaulted_GetRef();
    B.Kind=K;B.At=At;B.Yaw=Yaw;B.Build=Instant?1.f:0.f;
    const auto& Spec=FieldOps::Units[K];
    FRotator Facing(0,Yaw,0);
    B.Body=NewPiece(Spec.Asset,At,Facing);
    if(!Instant)B.Body->SetRelativeScale3D({1,1,.08});
    const FVector H=Spec.Half;
    B.Light=Lamp(At+FVector(0,0,K==6?480:H.Z*2+36),{.52,.83,1},0,K==6?805:300);
    if(K==6)
    {
        for(float Side:{-1.f,1.f})Solid(At+Facing.RotateVector({0,Side*535.,255}),{1042,63,510},Yaw);
        B.Collider=Solid(At+FVector(0,0,592),{1054,1120,36},Yaw);
    }
    else
    {
        auto Ext=K==2?FVector(96,121,70):H;
        B.Collider=Solid(At+FVector(0,0,Ext.Z),Ext*2,Yaw);
        if(K==2)for(int I=0;I<2;++I)B.Wings[I]=NewPiece(TEXT("Wing"),At+FVector(0,0,140),FRotator(0,Yaw+180*I,0));
    }
    bDirty=true;
}
void AOdysseySurfaceOperations::BuildField()
{
    StartDeploy(6,{0,-1370,0},0,true);
    NewPiece(TEXT("Console"),{0,-1370,0});
    Solid({0,-1370,58},{132,299,116});
    StartDeploy(0,{-1140,-1490,0},0,true);
    StartDeploy(1,{-1210,-680,0},0,true);
    StartDeploy(2,{-1210,70,0},0,true);
    StartDeploy(3,{-1280,784,0},0,true);
    StartDeploy(4,{-1250,1650,0},0,true);
    StartDeploy(5,{1040,-1640,0},180,true);
    StartDeploy(6,{0,1600,0},0,true);
    Lamp({337,1425,416},{.68,.8,1},15800,746);
    Lamp({-170,1880,311},{1,.69,.42},9300,825);
    StartDeploy(7,{1540,1730,0},0,true);
    StartDeploy(1,{-550,2480,0},0,true);
    // The forward shelter has no supply or communications on arrival.
    StartDeploy(6,Camp,0,true);
    StoreKWh=14;
    for(int I=0;I<2;++I)Pallets[I]=NewPiece(TEXT("Crate"),{88,I?414.:-414.,0});
    Status=Lamp({0,-1370,186},{.14,.72,1},480,398);
    Ghost=NewPiece(TEXT("Power"),{});Ghost->SetCastShadow(false);Ghost->SetVisibility(false);
    PrepareCave();Network(0);
}
bool AOdysseySurfaceOperations::Powered(int Kind) const
{
    for(const auto& B:Buildings)if(B.Kind==Kind && B.State==EGridState::Online)return true;
    return false;
}
void AOdysseySurfaceOperations::Network(float Dt)
{
    using namespace FieldOps;
    if(Waiting>=0 && !Carrier()->Busy())
    {
        Carrier()->ClearDelivery(SourceBay);
        StartDeploy(Waiting,Candidate,Orientation);
        Waiting=SourceBay=-1;
        Notify(TEXT("Cargo released   /   deploying"));
    }
    if(!Carrier()->Busy())for(int I=0;I<2;++I)if(Restock[I]<0 && !Carrier()->Load(I).Locked)
    {
        Carrier()->ClearDelivery(I);Supply+=2;Restock[I]=0;Notify(TEXT("Repair stores transferred"));
    }
    // The existing store supplies each berth again once the previous shipment
    // has left the loading apron. Do not replace a crate while it is under the arm.
    if(!Carrier()->Busy() && !Close(Local(Carrier()),Home,1150) && Powered(4))
    {
        for(int I=0;I<2;++I)if(!Pallets[I]->IsVisible() && Restock[I]>=0)
        {
            Restock[I]+=Dt;
            if(Restock[I]>=6.f){Pallets[I]->SetVisibility(true);Restock[I]=0;}
        }
    }
    const int Count=Buildings.Num();
    TArray<int,TInlineAllocator<48>> Islands;
    for(int I=0;I<Count;++I)
    {
        auto& B=Buildings[I];
        Islands.Add(I);
        if(B.Build<1)
        {
            B.Build=FMath::Min(1.f,B.Build+Dt/3.8f);
            B.Body->SetRelativeScale3D({1,1,.08+.92*FMath::SmoothStep(0.f,.86f,B.Build)});
            if(B.Build==1)Notify(FString(Units[B.Kind].Name)+TEXT(" deployed"));
        }
        if(B.Kind==2)for(int S=0;S<2;++S)
        {
            B.Wings[S]->SetRelativeLocationAndRotation(B.At+FVector(0,0,140*FMath::Max(.09f,B.Build)),
                FRotator(0,B.Yaw+180*S,-74*(1-FMath::SmoothStep(.23f,1.f,B.Build))));
        }
        if(B.Fault || B.Build<1)continue;
        for(int J=0;J<I;++J)
        {
            const auto& Other=Buildings[J];
            if(Other.Fault || Other.Build<1 || !Close(Other.At,B.At,2080) || Islands[I]==Islands[J])continue;
            const int Merge=Islands[I];
            for(int& N:Islands)if(N==Merge)N=Islands[J];
        }
    }
    OutputKW=DemandKW=0;
    for(int Root=0;Root<Count;++Root)
    {
        if(Islands[Root]!=Root)continue;
        float LoadKW=0,PowerKW=0;
        bool Bank=false,Uplink=false;
        for(int J=0;J<Count;++J)if(Islands[J]==Root)
        {
            auto& B=Buildings[J];
            if(B.Build<1 || B.Fault)continue;
            const float P=Units[B.Kind].KW*(B.Kind==2?(Region.Active?Region.Solar:(Incident==EFieldEvent::Dust?.2f:1.f)):1.f);
            LoadKW+=FMath::Max(0.f,-P); PowerKW+=FMath::Max(0.f,P);
            Bank|=B.Kind==1; Uplink|=B.Kind==3;
            if(B.Kind==6 && InService>=0 && Close(B.At,Local(Fleet[InService].Pawn),490))LoadKW+=7;
        }
        OutputKW+=PowerKW; DemandKW+=LoadKW;
        const float Balance=PowerKW-LoadKW;
        float& Reserve=(Region.Active && Buildings[Root].At.X>16000)?Region.RemoteKWh:StoreKWh;
        if(Bank)Reserve=FMath::Clamp(Reserve+Balance*Dt/3600,0.f,24.f);
        for(int J=0;J<Count;++J)if(Islands[J]==Root)
        {
            auto& B=Buildings[J];
            auto State=B.Fault?EGridState::Fault:PowerKW<=0 || (B.Kind==6 && !Uplink)?EGridState::Offline:
                Balance<(Bank && Reserve>0?-4:0)?EGridState::Low:EGridState::Online;
            if(B.State!=State)
            {
                B.State=State;
                B.Light->SetLightColor(State==EGridState::Online?FLinearColor(.61,.85,1):FLinearColor(1,.24,.04));
                B.Light->SetIntensity(State==EGridState::Online?(B.Kind==6?15700:670):State==EGridState::Offline?0:210);
                bDirty=true;
            }
        }
    }
}
int AOdysseySurfaceOperations::Slot(int Kind) const
{
    if(Kind<0 || Kind>=8)return -1;
    for(int I=0;I<2;++I)if(Carrier()->Load(I).Locked && int(Carrier()->Load(I).Type)==FieldOps::Units[Kind].Cargo)return I;
    return -1;
}
bool AOdysseySurfaceOperations::Load(int Bay,int Kind)
{
    if(Bay<0 || Bay>1 || Kind<0 || Kind>6 || Waiting>=0 || Carrier()->Busy())return false;
    const auto& Previous=Carrier()->Load(Bay);
    if(Previous.Mesh && Previous.Mesh->IsVisible() && !Previous.Locked && Previous.Mesh->GetAttachParent()==nullptr)
    {
        const auto At=Previous.Mesh->GetComponentLocation();
        if(Kind==int(Previous.Type) && Carrier()->HandleLoad(Bay,true,At,Previous.Type,Previous.Id))
        {Notify(TEXT("Retrieving ground load"));return true;}
        if(!FieldOps::Close(Local(Carrier()),{},155))return false;
        // Keep unloaded equipment at its physical delivery point when the rail is reused.
        NewPiece(TEXT("Crate"),At-GetActorLocation(),Previous.Mesh->GetComponentRotation());
        Carrier()->ClearDelivery(Bay);
    }
    if(!Powered(4) || !FieldOps::Close(Local(Carrier()),{},155))return false;
    auto* Pallet=Pallets[Bay].Get();
    if(!Pallet->IsVisible() || !Carrier()->HandleLoad(Bay,true,Pallet->GetComponentLocation(),ESurfaceCargo(Kind),
        FName(*FString::Printf(TEXT("DEP-%02d-%02d"),Bay+1,Kind))))return false;
    Pallet->SetVisibility(false);PayloadType[Bay]=Kind;Restock[Bay]=0;
    Notify(FString(FieldOps::Cargo[Kind])+TEXT("   /   engaging grapple"));return true;
}
bool AOdysseySurfaceOperations::Preview(int K,FVector P,float Yaw,bool Snap)
{
    using namespace FieldOps;
    if(Waiting>=0 || K<0 || K>=8 || P.ContainsNaN() || Carrier()->Busy())return false;
    bPreview=true;bSnap=Snap;Module=K;Orientation=FMath::GridSnap(Yaw,90.f);
    const FVector E=Footprint(K,Orientation);
    P.Z=0;
    if(Snap)
    {
        double Best=95;
        FVector Snapped=P;
        for(const auto& B:Buildings)
        {
            FVector D=E+Footprint(B.Kind,B.Yaw)+FVector(60,60,0);
            for(auto Delta:{FVector(D.X,0,0),FVector(-D.X,0,0),FVector(0,D.Y,0),FVector(0,-D.Y,0)})
            {
                const double Dst=FVector::Dist2D(P,B.At+Delta);
                if(Dst<Best){Best=Dst;Snapped=B.At+Delta;}
            }
        }
        P=Snapped;
    }
    Candidate=P; bValid=false;
    Ghost->SetStaticMesh(AOdysseyMule::Asset(Units[K].Asset));
    Ghost->SetRelativeLocationAndRotation(P,FRotator(0,Orientation,0));
    auto* Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Earth/EarthCommand/Engineering/Production/Materials/M_ODY_ProductionGlass"));
    for(int I=0;I<Ghost->GetNumMaterials();++I)Ghost->SetMaterial(I,Glass);
    Ghost->SetVisibility(true);
    Status->SetRelativeLocation(P+FVector(0,0,E.Z*2+30));
    Status->SetLightColor({1,.13,.03});Status->SetIntensity(1550);
    auto Reject=[this](const TCHAR* Reason){Placement=Reason;return false;};
    if(Buildings.Num()>=48 || (Region.Active ? (FMath::Abs(P.X)+E.X>95000 || FMath::Abs(P.Y)+E.Y>95000) : (P.X-E.X< -2600 || P.X+E.X>7050 || FMath::Abs(P.Y)+E.Y>3310)))return Reject(TEXT("Outside construction zone"));
    auto Intersects=[&](FVector Point,FVector H)
    {
        return FMath::Abs(P.X-Point.X)<H.X+E.X+18 && FMath::Abs(P.Y-Point.Y)<H.Y+E.Y+18;
    };
    for(const auto& B:Buildings)if(Intersects(B.At,Footprint(B.Kind,B.Yaw)))return Reject(TEXT("Connector clearance"));
    for(auto& F:Fleet)
    {
        const double Width=F.Pawn==Scout()?391:F.Pawn==Carrier()?222:256;
        if(Intersects(Local(F.Pawn),{460,Width,0}))return Reject(TEXT("Vehicle in footprint"));
    }
    for(auto& C:Team)if(Intersects(Local(C.Body),{36,36,0}))return Reject(TEXT("Crew in footprint"));
    if(OnFoot() && Intersects(Local(Controller()->GetPawn()),{36,36,0}))return Reject(TEXT("Stand clear"));
    FCollisionQueryParams Q(SCENE_QUERY_STAT(SurfaceFoundation),false,this);
    for(auto D:{FVector::ZeroVector,FVector(E.X,E.Y,0),FVector(-E.X,E.Y,0),FVector(E.X,-E.Y,0),FVector(-E.X,-E.Y,0)})
    {
        const FVector W=WorldPoint(P+D);
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,W+FVector(0,0,400),W-FVector(0,0,150),ECC_Visibility,Q) ||
            Hit.ImpactNormal.Z<.985 || FMath::Abs(Hit.ImpactPoint.Z-W.Z)>9)return Reject(TEXT("Uneven or obstructed terrain"));
    }
    if(FMath::Abs(P.Y)<E.Y+425 && P.X>3170 && P.X<6700+Traverse && K!=6 && K!=7)return Reject(TEXT("Keep SPIDER corridor clear"));
    if(Slot(K)<0)return Reject(TEXT("Load matching freight"));
    const FVector Goal=Carrier()->GetActorTransform().InverseTransformPosition(WorldPoint(P));
    if(FMath::Abs(Goal.Y)<260 || !Close(Goal,{183.5,0,0},723))
    {
        if(!Close(Goal,{},1170) || E.Y<200)return Reject(TEXT("Move carrier into reach"));
        // Large kits are landed on the near edge before extending on prepared rails.
        const int Side=Goal.Y>0?1:0;
        if(!Close(P,Carrier()->GroundTarget(Side)-GetActorLocation(),FMath::Max(E.X,E.Y)))return Reject(TEXT("Align near edge"));
    }
    bValid=true;Placement=TEXT("Clear to deploy");Status->SetLightColor({.02,.95,.78});return true;
}
void AOdysseySurfaceOperations::Cancel()
{
    bPreview=bValid=false;Ghost->SetVisibility(false);
    Status->SetRelativeLocation({0,-1370,186});Status->SetIntensity(480);Status->SetLightColor({.14,.72,1});
}
bool AOdysseySurfaceOperations::Commit()
{
    if(!bPreview || !Preview(Module,Candidate,Orientation,bSnap))return false;
    const int Bay=Slot(Module);const auto& L=Carrier()->Load(Bay);
    const FVector At=WorldPoint(Candidate);
    if(!Carrier()->HandleLoad(Bay,false,At,L.Type,L.Id) &&
        !Carrier()->HandleLoad(Bay,false,Carrier()->GroundTarget(Carrier()->GetActorTransform().InverseTransformPosition(At).Y>0),L.Type,L.Id))return false;
    Waiting=Module;SourceBay=Bay;Cancel();Notify(TEXT("Grapple moving   /   keep clear"));return true;
}
