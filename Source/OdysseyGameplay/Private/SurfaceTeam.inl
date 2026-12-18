void AOdysseySurfaceOperations::Assign(int I,int Duty,EFieldTask Task,FVector Site,int Target)
{
    if(!Team.IsValidIndex(I) || Duty<0 || Duty>=5 || Site.ContainsNaN())return;
    auto& C=Team[I];
    if((C.Seated && Task!=EFieldTask::Exit) || C.Task==EFieldTask::Exit || (I==Seat && C.Task==EFieldTask::Board))return;
    if(Task==EFieldTask::Board)
    {
        if(Seat>=0 || Lead()->InMissionSeat() || !Lead()->IsParkingBrakeOn() || Lead()->IsOccupied() || Fleet[0].Wear[4]>1)return;
        Seat=I;Target=0;
    }
    if(Task==EFieldTask::Exit && (!C.Seated || !Lead()->IsParkingBrakeOn() || Lead()->IsOccupied()))return;
    C.Role=EFieldRole(Duty); C.Task=Task; C.Job=Target;
    C.Target=Site;C.Leg=0;C.Elapsed=0;C.Think=0;
    bDirty=true;
}
void AOdysseySurfaceOperations::CrewTick(float Dt)
{
    using namespace FieldOps;
    for(int I=0;I<Team.Num();++I)
    {
        auto& C=Team[I];auto* B=C.Body;
        if(!IsValid(B) || C.Task==EFieldTask::Hold || C.Task==EFieldTask::Riding)continue;
        auto* Move=B->GetCharacterMovement();
        C.Think-=Dt;
        const FVector Here=Local(B);
        auto Walk=[&](FVector Point,float Radius)
        {
            const FVector Delta=Point-Here;
            if(Delta.Size2D()<Radius){Move->StopMovementImmediately();return true;}
            if(C.Think<=0)
            {
                C.Think=Nearby(Here,4200)?.12f:.28f;
                C.Start=Delta.GetSafeNormal2D();
                // Test left and right when a bulkhead or a vehicle cuts the direct path.
                FCollisionQueryParams Q(SCENE_QUERY_STAT(CrewPath),false,B);
                const FVector Start=B->GetActorLocation();
                for(double Turn:{0.,48.,-48.,86.,-86.})
                {
                    FHitResult Hit;
                    const FVector Dir=FRotator(0,Turn,0).RotateVector(C.Start);
                    if(!GetWorld()->SweepSingleByChannel(Hit,Start,Start+Dir*FMath::Min(125.,Delta.Size2D()),FQuat::Identity,
                        ECC_Visibility,FCollisionShape::MakeSphere(38),Q)){C.Start=Dir;break;}
                }
            }
            Move->MaxWalkSpeed=FMath::Clamp(float(Delta.Size2D())*3.2f,67.f,C.Task==EFieldTask::Recover?270.f:357.f);
            B->AddMovementInput(C.Start,1,true);return false;
        };
        if(C.Task==EFieldTask::Follow)
        {
            if(Controller() && Controller()->GetPawn())C.Target=Local(Controller()->GetPawn())+FVector(-168-I*49,(I%2?1.:-1.)*114,0);
            Walk(C.Target,72);continue;
        }
        if(C.Task==EFieldTask::Board || C.Task==EFieldTask::Exit)
        {
            const auto T=Lead()->GetActorTransform();
            const bool Exit=C.Task==EFieldTask::Exit;
            const FVector Steps=T.TransformPosition({-43,-413,20})-GetActorLocation();
            if(C.Leg==0)
            {
                if(!Exit && !Walk(Steps,23))continue;
                if(Lead()->HatchFraction()<.001f){Lead()->UsePanel(TEXT("Port"),B);continue;}
                if(Lead()->HatchFraction()<.999f)continue;
                B->Tags.AddUnique(TEXT("Odyssey.Aisle"));
                Move->DisableMovement();B->SetActorEnableCollision(false);
                if(!Exit)B->AttachToActor(Lead(),FAttachmentTransformRules::KeepWorldTransform);
                C.Start=T.InverseTransformPosition(B->GetActorLocation());C.Leg=1;
            }
            const FVector Path[]={{-43,-413,20},{-43,-275,57},{-43,-161,112},{-43,0,113},{105,0,113},{142,76,113},{124,76,111}};
            const int J=Exit?6-C.Leg:C.Leg;
            const auto Goal=Path[J];
            C.Elapsed+=Dt*FMath::Min(2.9f,154.f/float(FMath::Max(1.,(Goal-C.Start).Size())));
            const float Blend=FMath::SmoothStep(0.f,1.f,C.Elapsed);
            const auto P=FMath::Lerp(C.Start,Goal,Blend);
            const float Yaw=P.Y< -64?90:0;
            B->GetRootComponent()->SetRelativeLocationAndRotation(P,FMath::RInterpTo(B->GetRootComponent()->GetRelativeRotation(),FRotator(0,Yaw,0),Dt,8));
            if(C.Elapsed<1)continue;
            C.Elapsed=0;C.Start=Goal;
            if(++C.Leg<=6)continue;
            B->Tags.Remove(TEXT("Odyssey.Aisle"));
            C.Seated=!Exit;
            if(Exit)
            {
                B->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                B->SetActorEnableCollision(true);Move->SetMovementMode(MOVE_Walking);
                C.Task=EFieldTask::Hold; Seat=-1;
            }
            else C.Task=EFieldTask::Riding;
            Lead()->UsePanel(TEXT("Port"),B);
            bDirty=true;continue;
        }
        if(C.Task==EFieldTask::Return)
        {
            // Egress around the outside of the shelter and its two power connectors.
            const FVector Lane[]={Far({6770,-217,0}),Far({6480,-1060,0}),Far({3500,-1060,0})};
            if(C.Leg<3)
            {
                if(Walk(Lane[C.Leg],62)){++C.Leg;C.Think=0;}
            }
            else if(Walk(C.Target,42))C.Task=EFieldTask::Hold;
            continue;
        }
        if(!Walk(C.Target,42))continue;
        if(C.Think>0)continue;
        C.Think=.29f;
        const FVector WorkPoint=Fleet.IsValidIndex(C.Job)?Local(Fleet[C.Job].Pawn):C.Target+FVector(60,0,100);
        B->SetActorRotation(FRotator(0,(WorkPoint-Here).Rotation().Yaw,0));
        if(Reach)Reach(B,B->GetActorLocation()+B->GetActorForwardVector()*59+FVector(0,0,25+11*FMath::Sin(Clock*4)));
    }
}
