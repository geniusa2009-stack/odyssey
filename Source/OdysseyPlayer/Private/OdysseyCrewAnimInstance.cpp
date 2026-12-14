#include "OdysseyCrewAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyAvatarComponent.h"
#include "OdysseyExplorer.h"
#include "OdysseyNomad.h"
#include "OdysseyMantis.h"
#include "OdysseySpider.h"
#include "OdysseyPlayerCharacter.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyVehicleBase.h"

namespace
{
using FIndex = FCompactPoseBoneIndex;

struct FLimb
{
	FIndex Thigh, Calf, Foot, Upper, Elbow, Wrist, Palm, Eye;
	TArray<FIndex> Fingers;

	void Resolve(const FBoneContainer& Bones, const TCHAR* Suffix)
	{
		auto Find = [&](const TCHAR* Name)
		{
			const FName FullName(*(FString(Name) + Suffix));
			return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(FullName)));
		};
		Thigh = Find(TEXT("thigh"));
		Calf = Find(TEXT("calf"));
		Foot = Find(TEXT("foot"));
		Upper = Find(TEXT("upperarm"));
		Elbow = Find(TEXT("lowerarm"));
		Wrist = Find(TEXT("hand"));
		Palm = Find(TEXT("middle_01"));
		Eye = Find(TEXT("eye"));
		Fingers.Reset();
		for (const TCHAR* Digit : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
		{
			for (int32 Joint = 1; Joint <= 3; ++Joint)
				Fingers.Add(Find(*FString::Printf(TEXT("%s_0%d"), Digit, Joint)));
		}
	}
};

// All constraints use the character's forward/right/up axes and centimetres from the soles.
// Component rotations are resolved against the current parent, preserving local bone lengths.
struct FBodyPose
{
	FCompactPose& Pose;
	FQuat MeshToBody;

	FTransform At(FIndex Bone) const
	{
		FTransform Result = FTransform::Identity;
		for (FIndex I = Bone; I.IsValid(); I = Pose.GetParentBoneIndex(I)) Result *= Pose[I];
		return Result * FTransform(MeshToBody);
	}

	void Rotate(FIndex Bone, FQuat Orientation)
	{
		if (!Bone.IsValid()) return;
		const FQuat Parent = At(Pose.GetParentBoneIndex(Bone)).GetRotation();
		Pose[Bone].SetRotation((Parent.Inverse() * Orientation).GetNormalized());
	}

	void Aim(FIndex Bone, FIndex Child, const FVector& Direction)
	{
		const FTransform Start = At(Bone);
		const FVector Axis = At(Child).GetTranslation() - Start.GetTranslation();
		Rotate(Bone, FQuat::FindBetweenNormals(Axis.GetSafeNormal(), Direction.GetSafeNormal()) * Start.GetRotation());
	}

	void Solve(FIndex Start, FIndex Joint, FIndex End, const FVector& Goal, const FVector& Pole)
	{
		const FVector Origin = At(Start).GetTranslation();
		const double A = Pose[Joint].GetTranslation().Size();
		const double B = Pose[End].GetTranslation().Size();
		const FVector Direction = (Goal - Origin).GetSafeNormal();
		if (Direction.IsNearlyZero() || A < .1 || B < .1) return;
		const double Distance = FMath::Clamp((Goal - Origin).Size(), FMath::Abs(A-B)+.01, A+B-.01);
		const double Along = (A*A - B*B + Distance*Distance) / (2.*Distance);
		const double Height = FMath::Sqrt(FMath::Max(0., A*A - Along*Along));
		FVector Bend = FVector::VectorPlaneProject(Pole, Direction).GetSafeNormal();
		if (Bend.IsNearlyZero()) Bend = Direction.Cross(FVector::RightVector).GetSafeNormal();
		const FVector Middle = Direction*Along + Bend*Height;
		Aim(Start, Joint, Middle);
		Aim(Joint, End, Direction*Distance - Middle);
	}
};

struct FCrewProxy final : FAnimInstanceProxy
{
	explicit FCrewProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	FLimb Limbs[2];
	FIndex Pelvis, Spine, Head;
	FQuat MeshToBody = FQuat::Identity;
	FVector Hands[2] = {FVector(41,-24,91), FVector(41,24,91)};
	FVector Feet[2] = {FVector::ZeroVector, FVector::ZeroVector};
	FVector GroundNormal[2] = {FVector::UpVector, FVector::UpVector};
	FVector Reach = FVector::ZeroVector;
	FVector Travel = FVector::ForwardVector;
	FVector LastLocation = FVector::ZeroVector;
	float ReachWeight = 0, Seat = 0, Air = 0, Phase = 0, Pace = 0, Run = 0, Clock = 0;
	float LookYaw = 0, LookPitch = 0, Bank = 0, LastYaw = 0, Turn = 0;
	float LegOffset = 0.f, ShoulderScale = 1.f;
	bool bReady = false;

	virtual void CacheBones() override
	{
		FAnimInstanceProxy::CacheBones();
		const FBoneContainer& Bones = GetRequiredBones();
		auto Find = [&](FName Name)
		{
			return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Name)));
		};
		Pelvis = Find(TEXT("pelvis"));
		Spine = Find(TEXT("spine_01"));
		Head = Find(TEXT("head"));
		Limbs[0].Resolve(Bones, TEXT("_l"));
		Limbs[1].Resolve(Bones, TEXT("_r"));
		bReady = Pelvis.IsValid() && Spine.IsValid() && Head.IsValid();
		for (const auto& L : Limbs)
			bReady &= L.Thigh.IsValid() && L.Calf.IsValid() && L.Foot.IsValid() && L.Upper.IsValid() && L.Elbow.IsValid() && L.Wrist.IsValid();
	}

	virtual void PreUpdate(UAnimInstance* Instance, float Dt) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, Dt);
		const auto* Hero = Cast<AOdysseyPlayerCharacter>(Instance->TryGetPawnOwner());
		if (!Hero) return;
		LegOffset = Hero->Avatar->LegOffsetCm();
		ShoulderScale = Hero->Avatar->ShoulderScale();
		const bool bAisle = Hero->ActorHasTag(TEXT("Odyssey.Aisle"));
		const auto* Vehicle = bAisle ? nullptr : Cast<AOdysseyVehicleBase>(Hero->GetAttachParentActor());
		const auto* Explorer = Cast<AOdysseyExplorer>(Vehicle);
		const auto* Nomad = Cast<AOdysseyNomad>(Vehicle);
		const auto* Walker = Cast<AOdysseySpider>(Vehicle);
		const auto* Scout = Cast<AOdysseyMantis>(Vehicle);
		const auto* Controller = Vehicle ? Vehicle->GetController() : Hero->GetController();
		const FTransform World = Hero->GetActorTransform();
		MeshToBody = Hero->GetMesh()->GetRelativeRotation().Quaternion();
		const FVector Velocity = bAisle && Clock > 0 && Dt > SMALL_NUMBER ?
			((World.GetLocation()-LastLocation)/Dt).GetClampedToMaxSize(240.) : Hero->GetVelocity();
		LastLocation = World.GetLocation();
		const FVector LocalVelocity = World.InverseTransformVectorNoScale(Velocity);
		const float Speed = Vehicle ? 0.f : LocalVelocity.Size2D();
		if (Speed > 4.f) Travel = LocalVelocity.GetSafeNormal2D();
		auto Ease = [Dt](float& Value, float Target, float Rate)
		{
			Value = FMath::FInterpTo(Value, Target, Dt, Rate);
		};
		Clock += Dt;
		const float Yaw = World.Rotator().Yaw;
		const float Change = FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
		LastYaw = Yaw;
		Ease(Turn, Clock > .1f && !Vehicle ? FMath::Clamp(Change / FMath::Max(.1f, Dt*165.f), -1.f, 1.f) : 0.f, 9);
		Ease(Run, FMath::Clamp((Speed - 180.f) / 240.f, 0.f, 1.f), 7);
		Ease(Pace, FMath::Clamp(Speed / 90.f + FMath::Abs(Turn)*.45f, 0.f, 1.f), 11);
		Ease(Air, !Vehicle && Hero->GetCharacterMovement()->IsFalling() ? 1.f : 0.f, 12);
		Seat = FMath::FInterpConstantTo(Seat, Vehicle ? 1.f : 0.f, Dt, 2.45f);
		Phase = FMath::Fmod(Phase + Dt*(Speed / FMath::Lerp(150.f, 222.f, Run) + .62f*FMath::Abs(Turn)), 1.f);
		FRotator Look = FRotator::ZeroRotator;
		if (Vehicle)
		{
			const auto* PC = Cast<APlayerController>(Controller);
			const auto* View = PC ? Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager) : nullptr;
			if (View && (View->GetActiveKind() == EOdysseyCameraKind::RocketCockpit ||
				View->GetActiveKind() == EOdysseyCameraKind::VehicleCockpit))
				Look = (World.GetRotation().Inverse() * View->GetCameraRotation().Quaternion()).Rotator();
		}
		else if (Controller)
			Look = (World.GetRotation().Inverse() * Controller->GetControlRotation().Quaternion()).Rotator();
		Ease(LookYaw, FMath::Clamp(float(Look.Yaw), -48.f, 48.f), 8);
		Ease(LookPitch, FMath::Clamp(float(Look.Pitch), -29.f, 28.f), 9);
		Ease(Bank, Vehicle ? FMath::Clamp(float(Vehicle->GetActorRotation().Roll)*.045f,-3.f,3.f) : 0.f, 4);
		FVector ReachWorld;
		Hero->Avatar->GetReach(ReachWorld, ReachWeight);
		Reach = World.InverseTransformPosition(ReachWorld) + FVector(0,0,90);
		for (int32 I=0; I<2; ++I)
		{
			const float Side = I ? 1.f : -1.f;
			if (Vehicle)
			{
				Hands[I] = Explorer ? World.InverseTransformPosition(Explorer->PilotGripWorld(I==1)) + FVector(0,0,90) :
					Walker ? World.InverseTransformPosition(Walker->PilotGripWorld(I==1)) + FVector(0,0,90) :
					Scout ? World.InverseTransformPosition(Scout->PilotGripWorld(I==1)) + FVector(0,0,90) :
					Nomad ? World.InverseTransformPosition(Nomad->PilotGripWorld(I==1)) + FVector(0,0,90) :
					FVector(43,Side*23,93);
				continue;
			}
			const float Cycle = FMath::Fmod(Phase + I*.5f, 1.f);
			const float Contact = FMath::Lerp(.59f, .36f, Run);
			const float Swing = FMath::Clamp((Cycle - Contact) / (1 - Contact), 0.f, 1.f);
			const float Step = Cycle < Contact ? .5f - Cycle / Contact : FMath::SmoothStep(0.f,1.f,Swing) - .5f;
			const float Excursion = Step * Contact * FMath::Lerp(150.f,222.f,Run) * Pace;
			const float Lift = FMath::Sin(PI*Swing) * Pace * (13.f + 17.f*Run);
			const FVector Stride = Travel*Excursion + FVector(-Side*Turn*9.f,Side*12.f,0);
			const FVector Sole = World.TransformPosition(Stride - FVector(0,0,90));
			FHitResult Hit;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(CrewSole), false, Hero);
			const bool bGround = Air < .85f && Hero->GetWorld()->LineTraceSingleByChannel(Hit,
				Sole + FVector(0,0,34), Sole - FVector(0,0,36), ECC_Visibility, Query) && Hit.ImpactNormal.Z>.6;
			const double Level = bGround ? FMath::Clamp(Hit.ImpactPoint.Z - Sole.Z,-16.,16.) : 0.;
			GroundNormal[I] = bGround ? World.InverseTransformVectorNoScale(Hit.ImpactNormal) : FVector::UpVector;
			Feet[I] = Stride + FVector(0,0,9.5 + Level + Lift);
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		Output.ResetToRefPose();
		if (!bReady) return true;
		// Fit all leader-pose garments together. The existing solve still receives
		// unmodified pad, pedal and grip targets in the same component space.
		if (LegOffset!=0.f || ShoulderScale!=1.f)
		{
			for (const FLimb& L : Limbs)
			{
				for (FIndex Bone : {L.Calf,L.Foot})
				{
					const FVector D = Output.Pose[Bone].GetTranslation();
					Output.Pose[Bone].SetTranslation(D + D.GetSafeNormal()*(.5*LegOffset));
				}
				Output.Pose[L.Upper].SetTranslation(Output.Pose[L.Upper].GetTranslation()*ShoulderScale);
			}
		}
		FBodyPose Body{Output.Pose, MeshToBody};
		const double Sitting = FMath::SmoothStep(0.f, 1.f, Seat);
		const double Breath = FMath::Sin(Clock * 1.85f);
		const double Sway = FMath::Sin(Phase*2.*PI)*Pace;
		const double Bob = (.9 + 1.4*Run) * FMath::Cos(Phase*4.*PI)*Pace;
		const double Height = 94.5 + LegOffset - 5.3*Pace - 3.*Run + Bob + .32*Breath - 7.*Air;
		const FVector Hips = FMath::Lerp(FVector(.7,Sway*2.,Height),FVector(.5,0,65.),Sitting);
		Output.Pose[Pelvis].SetTranslation(Body.At(Output.Pose.GetParentBoneIndex(Pelvis)).InverseTransformPosition(Hips));
		const FRotator Torso(FMath::Lerp(-5.*Run + .5*Breath, 11.5 + .4*Breath,Sitting),Sway*4.,Bank+Turn*3.);
		Body.Rotate(Spine, Torso.Quaternion() * Body.At(Spine).GetRotation());
		const FRotator HeadLook(.66*LookPitch - Torso.Pitch*.73, .7*LookYaw, -Bank*.4);
		Body.Rotate(Head, HeadLook.Quaternion() * Body.At(Head).GetRotation());
		for (int32 I=0; I<2; ++I)
		{
			const FLimb& L = Limbs[I];
			const double Side = I ? 1. : -1.;
			const double ArmSwing = Side*FMath::Cos(2.*PI*Phase)*Pace;
			const FQuat SoleRotation = Body.At(L.Foot).GetRotation();
			const FVector AirFoot(-11.+Side*14., Side*14., 24.+Side*7.);
			const FVector Foot = FMath::Lerp(FMath::Lerp(Feet[I], AirFoot, double(Air)), FVector(47.,Side*14.,11.),Sitting);
			Body.Solve(L.Thigh,L.Calf,L.Foot,Foot,FVector(1,Side*.12,.38));
			const FQuat Ground = FQuat::FindBetweenNormals(FVector::UpVector,GroundNormal[I]);
			Body.Rotate(L.Foot, FQuat::Slerp(Ground, FRotator(9,0,0).Quaternion(), Sitting)*SoleRotation);
			const double ReachAlpha = I ? ReachWeight*(1.-Sitting) : 0.;
			const FVector Swing(6. + ArmSwing*(19. + 11.*Run) + 8.*Run, Side*(25.+Air*9.),
				95. + LegOffset + 12.*Run + 6.*FMath::Abs(ArmSwing) + 14.*Air + .42*Breath);
			const FVector Direction = FMath::Lerp(FVector(.17,-Side*.10,-.98),FVector(1.,0,-.15),FMath::Max(Sitting,ReachAlpha)).GetSafeNormal();
			const double PalmLength = L.Palm.IsValid() ? FVector::Distance(Body.At(L.Palm).GetLocation(),Body.At(L.Wrist).GetLocation()) : 8.;
			const FVector Wrist = FMath::Lerp(FMath::Lerp(Swing,Reach-Direction*PalmLength,ReachAlpha), Hands[I]-Direction*PalmLength,Sitting);
			// The near throttle requires an outboard bend to clear the seat back.
			const FVector Pole = FMath::Lerp(FVector(-.78,Side*.42,-.96),FVector(-.43,-1.,-.45),I ? 0. : Sitting);
			Body.Solve(L.Upper,L.Elbow,L.Wrist,Wrist,Pole);
			if (L.Palm.IsValid()) Body.Aim(L.Wrist,L.Palm,Direction);
			for (FIndex Finger : L.Fingers)
			{
				if (Finger.IsValid())
				{
					const FQuat Curl(FVector(0,1,0), FMath::DegreesToRadians(6. + Sitting*44. + 7.*Run));
					Body.Rotate(Finger,Curl * Body.At(Finger).GetRotation());
				}
			}
			if (L.Eye.IsValid())
			{
				const FRotator Gaze(LookPitch*.23, LookYaw*.22 + FMath::Sin(Clock*.8)*1.4, 0);
				Body.Rotate(L.Eye,Gaze.Quaternion()*Body.At(L.Eye).GetRotation());
			}
		}
		return true;
	}
};
}

FAnimInstanceProxy* UOdysseyCrewAnimInstance::CreateAnimInstanceProxy()
{
	return new FCrewProxy(this);
}

void UOdysseyCrewAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
