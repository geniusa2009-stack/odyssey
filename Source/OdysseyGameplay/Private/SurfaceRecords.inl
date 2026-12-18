// Store one versioned payload inside the account subsystem's mission checkpoint.
// Capture stable task boundaries. A disconnect during a lift returns to the last locked load.
namespace FieldOps
{
struct FCheckpoint
{
    int Version=3,Stage=0,Job=-1,Score=0,Kits=0,Count=0,Fault=0;
    float Reserve=0;
    bool Sample=false,Relay=false;
    FVector BeaconAt=FVector::ZeroVector;
    struct FPad {int Kind=0;FVector At;float Yaw=0;bool Fault=false;};
    struct FCar {FVector At;float Heading=0,Energy=0;int Damage[8]={};bool Alternate=false;};
    struct FPerson {FVector At,Dest;int Role=0,Duty=0,Assignment=-1;};
    FCar Cars[4];FPerson Crew[6];int Consignment[2]={-1,-1},Status[9]={};
    FString Labels[2];TArray<FPad> Pads;TArray<FVector> Known;
    bool Transfer(FArchive& A)
    {
        A<<Version<<Stage<<Job<<Score<<Kits<<Count<<Fault<<Reserve<<Sample<<Relay<<BeaconAt;
        if(A.IsError() || Version!=3 || Stage<0 || Stage>13 || Job< -1 || Job>8 || Fault<0 || Fault>7)return false;
        for(auto& C:Cars)
        {
            A<<C.At<<C.Heading<<C.Energy<<C.Alternate;
            if(C.At.ContainsNaN() || !FMath::IsFinite(C.Heading) || !(C.Energy>=0 && C.Energy<=1))return false;
            for(int& D:C.Damage){A<<D;if(D<0 || D>3)return false;}
        }
        for(auto& C:Crew)
        {
            A<<C.At<<C.Dest<<C.Role<<C.Duty<<C.Assignment;
            if(C.At.ContainsNaN() || C.Dest.ContainsNaN() || C.Role<0 || C.Role>4 || C.Duty<0 || C.Duty>8)return false;
        }
        for(int J=0;J<2;++J)
        {
            A<<Consignment[J];
            int Len=Labels[J].Len();A<<Len;
            if(Len<0 || Len>63)return false;
            for(int I=0;I<Len;++I)
            {
                uint8 Ch=A.IsSaving()?uint8(Labels[J][I]):0;
                A<<Ch;
                if(Ch<32 || Ch>126)return false;
                if(A.IsLoading())Labels[J].AppendChar(TCHAR(Ch));
            }
            if(Consignment[J]<-1 || Consignment[J]>7 || Labels[J].Len()>63)return false;
        }
        for(int& Id:Status){A<<Id;if(Id<0 || Id>3)return false;}
        int N=Pads.Num();A<<N;if(N<11 || N>48)return false;
        if(A.IsLoading())Pads.SetNum(N);
        for(auto& B:Pads)
        {
            A<<B.Kind<<B.At<<B.Yaw<<B.Fault;
            if(B.Kind<0 || B.Kind>7 || B.At.ContainsNaN() || !FMath::IsFinite(B.Yaw))return false;
        }
        N=Known.Num();A<<N;if(N<0 || N>48)return false;
        if(A.IsLoading())Known.SetNum(N);
        for(auto& V:Known){A<<V;if(V.ContainsNaN())return false;}
        return !A.IsError();
    }
};
}
FString AOdysseySurfaceOperations::Snapshot() const
{
    FieldOps::FCheckpoint S;
    S.Stage=Step;S.Job=ActiveJob;S.Score=XP;S.Kits=Supply;S.Count=Completed;S.Fault=int(Incident);S.Reserve=StoreKWh;
    S.Sample=bSample;S.Relay=bRepeater;S.Known=Discoveries;
    if(Beacon)S.BeaconAt=Beacon->GetRelativeLocation();
    for(int I=0;I<4;++I)
    {
        const auto& V=Fleet[I];auto& D=S.Cars[I];
        D.At=Local(V.Pawn);D.Heading=V.Pawn->GetActorRotation().Yaw;D.Energy=V.Pawn->GetFuelFraction();D.Alternate=V.Alternate;
        for(int J=0;J<8;++J)D.Damage[J]=V.Wear[J];
    }
    for(int I=0;I<6;++I)
    {
        const auto& C=Team[I];auto& D=S.Crew[I];D.At=Local(C.Body);
        D.Dest=C.Target;D.Role=int(C.Role);D.Duty=int(C.Task);D.Assignment=C.Job;
    }
    for(int I=0;I<2;++I)
    {
        auto& L=Carrier()->Load(I);if(L.Locked){S.Consignment[I]=int(L.Type);S.Labels[I]=L.Id.ToString();}
    }
    for(const auto& B:Buildings)S.Pads.Add({B.Kind,B.At,B.Yaw,B.Fault});
    for(int I=0;I<9;++I)S.Status[I]=int(Jobs[I].Status);
    TArray<uint8> Bytes;FMemoryWriter Writer(Bytes);
    return S.Transfer(Writer)?FBase64::Encode(Bytes):FString();
}
bool AOdysseySurfaceOperations::Restore(const FString& Record)
{
    TArray<uint8> Bytes;
    if(Record.Len()>24576 || !FBase64::Decode(Record,Bytes) || Bytes.Num()<256)return false;
    FMemoryReader Reader(Bytes);
    FieldOps::FCheckpoint S;
    if(!S.Transfer(Reader) || !Reader.AtEnd() || S.Pads.Num()<Buildings.Num())return false;
    for(int I=0;I<Buildings.Num();++I)if(Buildings[I].Kind!=S.Pads[I].Kind || !Buildings[I].At.Equals(S.Pads[I].At))return false;
    Step=S.Stage;ActiveJob=S.Job;XP=S.Score;Supply=S.Kits;Completed=S.Count;Incident=EFieldEvent(S.Fault);
    StoreKWh=S.Reserve;Discoveries=S.Known;bSample=S.Sample;bRepeater=S.Relay;
    for(int I=0;I<S.Pads.Num();++I)
    {
        const auto& D=S.Pads[I];
        if(!Buildings.IsValidIndex(I))StartDeploy(D.Kind,D.At,D.Yaw,true);
        Buildings[I].Fault=D.Fault;
    }
    for(int I=0;I<4;++I)
    {
        const auto& D=S.Cars[I];auto& V=Fleet[I];auto* P=V.Pawn;
        Stop(I);P->SetActorLocationAndRotation(WorldPoint(D.At),FRotator(0,D.Heading,0));
        P->Fuel=D.Energy;P->Velocity=FVector::ZeroVector;
        for(int J=0;J<8;++J)V.Wear[J]=D.Damage[J];
        if(D.Alternate!=V.Alternate)
        {
            auto* Payload=D.Alternate?AOdysseyMule::Asset(I==0?TEXT("NomadFieldKit"):TEXT("SpiderFieldKit")):nullptr;
            if((I==0 && Lead()->SetMissionPayload(Payload)) || (I==2 && Scout()->SetMissionPayload(Payload)))V.Alternate=D.Alternate;
        }
    }
    Seat=-1;
    for(int I=0;I<6;++I)
    {
        auto& C=Team[I];const auto& D=S.Crew[I];
        C.Role=EFieldRole(D.Role);C.Task=EFieldTask(D.Duty);C.Job=D.Assignment;C.Target=D.Dest;
        C.Body->SetActorLocation(WorldPoint(D.At));
        if(C.Task==EFieldTask::Riding)
        {
            C.Seated=true;Seat=I;C.Body->GetCharacterMovement()->DisableMovement();C.Body->SetActorEnableCollision(false);
            C.Body->AttachToActor(Lead(),FAttachmentTransformRules::KeepWorldTransform);
        }
    }
    for(int I=0;I<2;++I)if(S.Consignment[I]>=0)
    {
        Carrier()->RestoreLoad(I,ESurfaceCargo(S.Consignment[I]),FName(*S.Labels[I]));
        Pallets[I]->SetVisibility(false);
    }
    Carrier()->bLockFault=Fleet[1].Wear[7]>1;
    for(int I=0;I<9;++I)Jobs[I].Status=EJobStatus(S.Status[I]);
    if(bRepeater && !Beacon)Beacon=NewPiece(TEXT("Relay"),S.BeaconAt,FRotator::ZeroRotator,FVector(.32));
    CoreBox->SetVisibility(bSample && Step<11);
    Network(0);UpdateSurvey();
    if(Step>=7 && Step<=11)
    {
        for(int K=0;K<2 && Scout()->Mode()!=AOdysseySpider::Terrain::Crawl;++K)Scout()->HandleAction(EOdysseyControlAction::ModeCycle);
        if(!Scout()->AreLightsOn())Scout()->HandleAction(EOdysseyControlAction::LightsToggle);
    }
    return true;
}
void AOdysseySurfaceOperations::Save()
{
    LastSave=Clock;
    if(bQA || !bStarted || !IsValid(Carrier()) || Carrier()->Busy() || Waiting>=0 || InService>=0 || SiteJob>=0 || FieldTarget>=0 ||
       Team.ContainsByPredicate([](const auto& C){return !IsValid(C.Body) || C.Task==EFieldTask::Board || C.Task==EFieldTask::Exit;}) ||
       Fleet.ContainsByPredicate([](const auto& V){return !IsValid(V.Pawn) || V.Order!=EFieldOrder::Park || V.Pawn->GetSpeedMs()>.16;}) ||
       Buildings.ContainsByPredicate([](const auto& B){return B.Build<1;}))return;
    const FString Data=Snapshot();
    if(!Data.IsEmpty())if(auto* SaveGame=UOdysseySaveSubsystem::Get(this))
    {
        SaveGame->SetMission(FieldOps::MissionKey,Data);
        bDirty=false;
    }
}
