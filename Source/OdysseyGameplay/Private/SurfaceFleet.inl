int FFieldVehicle::Damaged() const
{
    int Sum=0;for(int N:Wear)Sum+=N;return Sum;
}
bool AOdysseySurfaceOperations::Access(int I) const
{
    return Fleet.IsValidIndex(I) && Fleet[I].Pawn->IsControllable() && (!Region.Active || Region.Links[I]>.18f || Nearby(Local(Fleet[I].Pawn),550)) && (I!=2 || Signal>.18f || Nearby(Local(Scout()),550));
}
bool AOdysseySurfaceOperations::Route(int I,const FVector& Dest,float Speed)
{
    if(!Access(I) || Dest.ContainsNaN() || (Region.Active ? (FMath::Abs(Dest.X)>96000 || FMath::Abs(Dest.Y)>96000) : (Dest.X< -1920 || Dest.X>10400 || FMath::Abs(Dest.Y)>2860)) ||
        (I!=2 && Dest.X>7050+Traverse && Dest.X<16500+Traverse && FMath::Abs(Dest.Y)<1230) || InService==I || FieldTarget==I)return false;
    auto& F=Fleet[I];
    if(F.Pawn->IsOccupied() || (I==1 && (Carrier()->Busy() || Carrier()->bLockFault)) ||
        (I==0 && Lead()->HatchFraction()>.001f) || (I==3 && CastChecked<AOdysseyMantis>(F.Pawn)->GetPhase()!=AOdysseyMantis::Phase::Ground))return false;
    FText Why;
    if(!F.Pawn->StartEngine(Why) || !F.Pawn->SetControlMode(EOdysseyControlAuthority::Autopilot))return false;
    F.Order=EFieldOrder::Route;F.Route={Dest};F.Leader.Reset();
    F.Cruise=FMath::Clamp(Speed,.4f,7.f);F.Blocked=F.Hold=false;F.Think=0;F.Speed=0;
    F.Pawn->bReverse=false;F.Pawn->bParkingBrake=false;
    bDirty=true;return true;
}
void AOdysseySurfaceOperations::Stop(int I)
{
    if(!Fleet.IsValidIndex(I))return;
    auto& V=Fleet[I];
    V.Order=EFieldOrder::Park; V.Route.Reset(); V.Leader.Reset(); V.Speed=0;V.Blocked=false;
    if(!V.Pawn->IsOccupied())
    {
        V.Pawn->bParkingBrake=true;
        V.Pawn->SetControlMode(EOdysseyControlAuthority::None);
    }
    bDirty=true;
}
void AOdysseySurfaceOperations::Formation(int L,float Spacing,int Shape)
{
    AActor* Head=Fleet.IsValidIndex(L)?static_cast<AActor*>(Fleet[L].Pawn):Controller()->GetPawn();
    if(!Head || (L<0 && !OnFoot()))return;
    LeaderIndex=L;Pattern=Shape;
    int Rank=0;
    for(int I=0;I<Fleet.Num();++I)
    {
        if(L==I || (Shape!=2 && I!=Selected))continue;
        auto& V=Fleet[I];
        if(!Route(I,Local(V.Pawn),5.3f))continue;
        V.Order=EFieldOrder::Follow;V.Leader=Head;V.Gap=FMath::Clamp(Spacing,1080.f,2800.f)*(++Rank);
        V.Side=Shape==1?850:0;
    }
}
void AOdysseySurfaceOperations::Convoy(bool Halt,bool Regroup)
{
    bPaused=Halt;
    for(auto& V:Fleet)
    {
        V.Hold=Halt;
        if(Regroup && V.Order==EFieldOrder::Follow){V.Gap=1200;V.Side=0;V.Think=0;}
    }
    Notify(Halt?TEXT("Convoy holding"):Regroup?TEXT("Regroup   /   single file"):TEXT("Route released"));
}
void AOdysseySurfaceOperations::ConvoyTick(float Dt)
{
    for(int I=0;I<Fleet.Num();++I)
    {
        auto& V=Fleet[I];auto* P=V.Pawn;
        if(V.Order==EFieldOrder::Park)continue;
        if(P->IsOccupied()){Stop(I);continue;}
        V.Think-=Dt;
        if(V.Think>0)continue;
        const FVector Pos=Local(P);
        V.Think=Nearby(Pos,5500)?.095f:.18f;
        const bool Follow=V.Order==EFieldOrder::Follow;
        if(Follow && !V.Leader.IsValid()){Stop(I);continue;}
        V.Aim=Follow? Local(V.Leader.Get())-V.Leader->GetActorForwardVector()*V.Gap+V.Leader->GetActorRightVector()*V.Side:V.Route[0];
        const FVector Delta=V.Aim-Pos;
        const FVector D=P->GetActorRotation().UnrotateVector(Delta);
        const double Distance=Delta.Size2D();
        const float Forward=P->GetForwardSpeedMs();
        const float Tolerance=Follow?36:28;
        V.Blocked=false;
        if(Distance<Tolerance)
        {
            V.Speed=0;V.Steer=0;
            if(!Follow && FMath::Abs(Forward)<.07)
            {
                V.Route.RemoveAt(0);
                if(!V.Route.Num())Stop(I);
            }
            continue;
        }
        V.Reverse=D.X<0;
        const float Dir=V.Reverse?-1.f:1.f;
        V.Steer=FMath::Clamp(float(FMath::Atan2(D.Y,FMath::Max(62.,FMath::Abs(D.X)))*2.12),-1.f,1.f);
        float Cruise=V.Cruise;
        if(Region.Active)Cruise*=1-.32f*Region.Dust;
        else if(Incident==EFieldEvent::Dust)Cruise*=.46f;
        if(FMath::Abs(V.Steer)>.57)Cruise=FMath::Min(Cruise,1.9f);
        if(Follow)
        {
            const auto* Head=Cast<AOdysseyRover>(V.Leader.Get());
            const float Feed=Head?Head->GetForwardSpeedMs():0;
            V.Speed=FMath::Clamp(float(D.X*.011)+Feed,-Cruise,Cruise);
            if(FMath::Abs(D.Y)>110 && FMath::Abs(V.Speed)<1)V.Speed=Dir;
        }
        else V.Speed=Dir*FMath::Min(Cruise,FMath::Max(.35f,float((Distance-16)*.012)));
        const FVector Front=P->GetActorLocation()+P->GetActorForwardVector()*Dir*(I==2?250:395);
        const FVector Ahead=Front+P->GetActorForwardVector()*Dir*(120+FMath::Square(Forward)*15);
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ConvoySafety),false,P);
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,Ahead+FVector(0,0,118),Ahead-FVector(0,0,355),ECC_Visibility,Q) ||
            Hit.ImpactNormal.Z<(I==2?.45:.83) || Hit.ImpactPoint.Z-Front.Z>12)V.Blocked=true;
        if(GetWorld()->SweepSingleByChannel(Hit,Front,Ahead,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(63),Q))
        {
            const FVector Lateral=P->GetActorRightVector()*245;
            FHitResult Side;
            const int Turn=FVector::DotProduct(Hit.ImpactNormal,Lateral)<0?-1:1;
            if(Hit.Distance<132 || Cast<APawn>(Hit.GetActor()) ||
               GetWorld()->LineTraceSingleByChannel(Side,Front,Ahead+Lateral*Turn,ECC_Visibility,Q))V.Blocked=true;
            else {V.Steer=Turn;V.Speed=Dir*.8f;}
        }
        for(const auto& Other:Fleet)if(Other.Pawn!=P)
        {
            const FVector Rel=P->GetActorRotation().UnrotateVector(Local(Other.Pawn)-Pos);
            if(FMath::Abs(Rel.Y)<560 && Rel.X*Dir>0 && Rel.X*Dir<910+FMath::Max(0.f,Forward*Dir)*32)V.Blocked=true;
        }
        if(I!=2 && Pos.X>6840+Traverse && Pos.X<16500+Traverse && V.Speed>0 && FMath::Abs(Pos.Y)<1200)V.Blocked=true;
        if(Incident==EFieldEvent::Route && Pos.X>2950 && V.Speed>0)V.Blocked=true;
    }
}
bool AOdysseySurfaceOperations::Auto(const AOdysseyVehicleBase* Pawn,FOdysseyVehicleControls& C) const
{
    if(Region.Active && Region.ScoutSortie && Pawn==Fleet[3].Pawn && !Pawn->IsOccupied())
    {
        const auto* Air=CastChecked<AOdysseyMantis>(Pawn);
        C.Clear();
        if(Air->GetPhase()==AOdysseyMantis::Phase::VTOL)
        {
            C.Lift=Air->HeightAGL()<13?.88f:0;
            const float X=Local(Air).X;
            const float Error=(Region.ScoutHome?350.f:12100.f)-X;
            C.Forward=FMath::Clamp(Error*.0012f,-.8f,.88f);
        }
        return true;
    }
    for(const auto& V:Fleet)if(V.Pawn==Pawn && V.Order!=EFieldOrder::Park && !Pawn->IsOccupied())
    {
        C.Clear();
        if(V.Hold || bPaused || V.Blocked || !Pawn->IsEngineRunning() || FMath::Abs(V.Speed)<.04f ||
            (Pawn==Scout() && Signal<.18f)){C.Brake=1;return true;}
        const float Current=V.Pawn->GetForwardSpeedMs(),Sign=FMath::Sign(V.Speed);
        const float Error=(V.Speed-Current)*Sign;
        C.Steer=V.Steer;
        if(Current*Sign<-.1 || Error<-.12)C.Brake=FMath::Clamp(.16f-Error*.47f,.16f,1.f);
        else C.Forward=Sign*FMath::Clamp(Error*.77f+.08f,0.f,1.f);
        return true;
    }
    return false;
}
void AOdysseySurfaceOperations::Filter(AOdysseyVehicleBase* P,FOdysseyVehicleControls& C)
{
    auto* V=Find(P);if(!V)return;
    if((P==Carrier() && (Carrier()->Busy() || Carrier()->bLockFault)) || V->Wear[0]==3 || V->Wear[3]==3 ||
        (P==Scout() && (V->Wear[6]==3 || (Signal<.18f && !Nearby(Local(P),550)))) ||
        (InService>=0 && Fleet[InService].Pawn==P) || (FieldTarget>=0 && Fleet[FieldTarget].Pawn==P))
    {C.Clear();C.Brake=1;return;}
    C.Forward*=FMath::Max(.16f,1-.24f*V->Wear[0]-.13f*V->Wear[1]-.17f*V->Wear[3]-.17f*V->Wear[6]);
    if(P->Fuel<.15)C.Forward*=.44f;
    C.Steer*=1-.19f*V->Wear[1];
    if(P==Scout() && V->Wear[2]>1 && V->Order!=EFieldOrder::Park)C.Forward*=.38f;
    if(V->Wear[5]>0){C.Lift=FMath::Min(C.Lift,1.f-.31f*V->Wear[5]);C.Roll+=V->Wear[5]*.035f;}
}
void AOdysseySurfaceOperations::Impact(AOdysseyVehicleBase* P,float Severity)
{
    if(auto* V=Find(P))
    {
        const int I=P==Scout()?6:P==Fleet[3].Pawn?5:P->GetDamageEvents()%2;
        V->Wear[I]=FMath::Min(3,V->Wear[I]+(Severity>.6f?2:1));
        Notify(V->Label+TEXT("   /   ")+FieldOps::Parts[I]+TEXT(" fault"));
    }
}
bool AOdysseySurfaceOperations::InBay(int I) const
{
    if(!Fleet.IsValidIndex(I))return false;
    const auto* P=Fleet[I].Pawn;
    if(!P->IsParkingBrakeOn() || P->GetSpeedMs()>.085 || Local(P).Z>260)return false;
    for(const auto& B:Buildings)if((B.Kind==6 || B.Kind==7) && B.State==EGridState::Online && FieldOps::Close(B.At,Local(P),325))return true;
    return false;
}
TArray<FString> AOdysseySurfaceOperations::Diagnostics(int I) const
{
    using namespace FieldOps;
    if(!Fleet.IsValidIndex(I))return {};
    const auto& V=Fleet[I];const auto* P=V.Pawn;
    TArray<FString> Lines;
    Lines.Add(FString::Printf(TEXT("%s   /   %.0f%%   /   %.1f m/s"),*V.Label,P->GetFuelFraction()*100,P->GetSpeedMs()));
    Lines.Add(FString::Printf(TEXT("%s    %s   /   %s"),P->IsEngineRunning()?TEXT("DRIVE"):TEXT("IDLE"),InBay(I)?TEXT("DOCKED"):TEXT("FIELD"),P->AreLightsOn()?TEXT("Light on"):TEXT("Light off")));
    auto Part=[&](int K){return FString(Parts[K])+TEXT(" ")+Damage[V.Wear[K]];};
    Lines.Add(Part(0)+TEXT("    /    ")+Part(2));
    if(I==0)
    {
        Lines.Add(FString::Printf(TEXT("Strut %.1f cm   /   %s"),Lead()->WheelOffset(0),Lead()->WheelsSupported()?TEXT("Supported"):TEXT("Lifted")));
        Lines.Add(FString::Printf(TEXT("Cabin %s   /   drone %.0f%%"),Lead()->HatchFraction()>.002?TEXT("open"):TEXT("sealed"),Lead()->BayFraction()*100));
        Lines.Add(Lead()->HasLatchedPayload()?(V.Alternate?TEXT("Field kit secured"):TEXT("Science kit secured")):TEXT("Rack unlatched"));
    }
    if(I==1)
    {
        for(int J=0;J<2;++J)
        {
            const auto& L=Carrier()->Load(J);
            Lines.Add(FString::Printf(TEXT("Rail %d   /   %s    %.0f kg"),J+1,L.Locked?Cargo[int(L.Type)]:TEXT("Open"),L.Locked?L.Mass:0));
        }
        Lines.Add(Part(7));
    }
    if(I==2)
    {
        auto& L=Scout()->Limb(0);
        Lines.Add(FString::Printf(TEXT("Hubs %d/4    /    %.0f cm ram"),Scout()->SupportCount(),L.Stroke));
        Lines.Add(FString::Printf(TEXT("Joint %.0f°   /   %s"),L.Bend,Damage[V.Wear[6]]));
        Lines.Add(V.Wear[2]>1?TEXT("Terrain scan isolated"):FString::Printf(TEXT("Sounding %.1f cm"),Scout()->Sounding(0,2)));
    }
    if(I==3)
    {
        const auto* M=CastChecked<AOdysseyMantis>(P);
        Lines.Add(Part(5)+FString::Printf(TEXT("   /   %.0f%% rail"),100*M->Extension()));
        Lines.Add(FString::Printf(TEXT("VTOL %.0f%%    /   %.1f m AGL"),100*M->FanPower(),M->HeightAGL()));
        Lines.Add(FString::Printf(TEXT("Landing %s   /   %.1f cm"),M->Supported()?TEXT("set"):TEXT("free"),M->WheelTravel(0)));
    }
    Lines.Add(Part(1)+TEXT("    /    ")+Part(3));
    return Lines;
}
bool AOdysseySurfaceOperations::Service(int I,int Action)
{
    if(!InBay(I) || InService>=0 || FieldTarget==I || (I==1 && Carrier()->Busy()))return false;
    auto& V=Fleet[I];
    if(Action==2)
    {
        if(I==2 && bSample && Step<11)return false;
        if(I==0 && Lead()->SetMissionPayload(V.Alternate?nullptr:AOdysseyMule::Asset(TEXT("NomadFieldKit"))))V.Alternate=!V.Alternate;
        else if(I==2 && Scout()->SetMissionPayload(V.Alternate?nullptr:AOdysseyMule::Asset(TEXT("SpiderFieldKit"))))V.Alternate=!V.Alternate;
        else return false;
        Notify(TEXT("Payload rail   /   verified"));return true;
    }
    if(Action==3)return V.Pawn->HandleAction(EOdysseyControlAction::LightsToggle);
    if(Action==1 && !V.Damaged() && V.Pawn->GetDamageEvents()==0)return false;
    InService=I;ServiceTime=Action==1?4.f:7.f;Charge=Action==0?1:0;
    Notify(Charge?TEXT("Connected   /   charging"):TEXT("Service gantry engaged"));return true;
}
bool AOdysseySurfaceOperations::Repair(int I,bool Garage)
{
    if(Garage)return Service(I,1);
    if(!Fleet.IsValidIndex(I) || Fleet[I].Damaged()==0 || FieldTarget>=0 || Supply<1 || InService==I ||
        Fleet[I].Pawn->GetSpeedMs()>.1)return false;
    const int Tech=Team.IndexOfByPredicate([](const FFieldCrew& C){return C.Role==EFieldRole::Engineer && !C.Seated && C.Task!=EFieldTask::Board && C.Task!=EFieldTask::Exit;});
    if(Tech<0)return false;
    FieldTarget=I;Worker=Tech;FieldTime=0;
    auto* P=Fleet[I].Pawn;
    const FVector Point=Local(P)+P->GetActorRightVector()*(I==2?-212:-324);
    Assign(Tech,1,EFieldTask::Work,Point,I);
    Notify(TEXT("Engineer en route   /   hold position"));return true;
}
void AOdysseySurfaceOperations::ServiceTick(float Dt)
{
    for(int I=0;I<Fleet.Num();++I)
    {
        auto& V=Fleet[I];
        const bool Busy=InService==I || (FieldTarget==I && FieldTime>0);
        V.Warning->SetLightColor(Busy?FLinearColor(.13,.84,1):FLinearColor(1,.14,.01));
        V.Warning->SetIntensity(Busy?6400+710*FMath::Sin(Clock*4):V.Damaged()?650+440*FMath::Sin(Clock*6):0);
    }
    auto Fix=[this](int I,bool Full)
    {
        auto& V=Fleet[I];
        for(int& Level:V.Wear)Level=Full?0:FMath::Max(0,Level-1);
        if(I==1)Carrier()->bLockFault=V.Wear[7]>1;
        if(Full || !V.Damaged()){V.Pawn->DamageEvents=0;V.Pawn->LastDamageReason.Reset();}
        if(Full && V.Pawn->Power==EOdysseyPowerState::Disabled)V.Pawn->SetPower(EOdysseyPowerState::Off);
        if(V.Pawn->Power==EOdysseyPowerState::Damaged)V.Pawn->StopEngine();
        if(Incident==EFieldEvent::Sensor || Incident==EFieldEvent::Lock || Incident==EFieldEvent::Wheel)Incident=EFieldEvent::None;
        Notify(Full?TEXT("Service complete   /   all systems nominal"):TEXT("Bypass installed   /   return for overhaul"));
    };
    if(InService>=0)
    {
        if(!InBay(InService)){InService=-1;Notify(TEXT("Service interrupted"));return;}
        auto* P=Fleet[InService].Pawn;
        if(Charge)
        {
            if(Region.Active)
            {
                float& Reserve=Local(P).X>16000?Region.RemoteKWh:StoreKWh;
                const float Cost[]={96.f,115.f,54.f,66.f};
                const float Gain=FMath::Min3(.016f*Dt,1.f-P->Fuel,FMath::Max(0.f,Reserve-.5f)/Cost[InService]);
                P->Fuel+=Gain;Reserve-=Gain*Cost[InService];
            }
            else P->Fuel=FMath::Min(1.f,P->Fuel+.17f*Dt);
        }
        ServiceTime-=Dt;
        if(ServiceTime<=0)
        {
            if(!Charge)Fix(InService,true);
            else Notify(TEXT("Charging complete"));
            InService=-1;
        }
    }
    if(FieldTarget>=0)
    {
        auto& C=Team[Worker];
        if(C.Task!=EFieldTask::Work || C.Job!=FieldTarget){FieldTarget=-1;return;}
        if(!FieldOps::Close(Local(C.Body),C.Target,64) || !FieldOps::Close(Local(C.Body),Local(Fleet[FieldTarget].Pawn),390))return;
        FieldTime+=Dt;
        if(FieldTime>=(Fleet[0].Alternate?6.5f:8.f))
        {
            --Supply;Fix(FieldTarget,false);FieldTarget=-1;C.Task=EFieldTask::Hold;Worker=-1;
        }
    }
}
