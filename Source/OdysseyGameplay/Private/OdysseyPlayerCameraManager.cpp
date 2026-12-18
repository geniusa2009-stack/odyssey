#include "OdysseyPlayerCameraManager.h"
#include "OdysseySurfaceOperations.h"
#include "OdysseyExplorer.h"
#include "OdysseyNomad.h"
#include "OdysseyMantis.h"
#include "OdysseySpider.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "OdysseyControllable.h"
#include "OdysseyVehicleBase.h"

namespace
{
	bool IsCharacterKind(EOdysseyCameraKind K)
	{
		return K == EOdysseyCameraKind::CharacterThirdPerson || K == EOdysseyCameraKind::CharacterFirstPerson || K == EOdysseyCameraKind::CharacterOrbit;
	}
	bool IsWorldOrbitKind(EOdysseyCameraKind K)
	{
		return K == EOdysseyCameraKind::VehicleOrbit || K == EOdysseyCameraKind::Free || K == EOdysseyCameraKind::Cinematic;
	}
	float Smooth01(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
	bool IsFiniteView(const FMinimalViewInfo& V) { return !V.Location.ContainsNaN() && !V.Rotation.ContainsNaN() && FMath::IsFinite(V.FOV); }
}

AOdysseyPlayerCameraManager::AOdysseyPlayerCameraManager()
{
	ViewPitchMin = -80.f;
	ViewPitchMax = 70.f;
	Fallback = FOdysseyCameraProfile::Make(TEXT("fallback_chase"), EOdysseyCameraKind::VehicleChase, 75.f, 0.f, FVector::ZeroVector);
	Fallback.DisplayName = NSLOCTEXT("OdysseyCamera", "Fallback", "CHASE");
}

void AOdysseyPlayerCameraManager::BeginPlay()
{
	Super::BeginPlay();
	FeedbackHandle = FOdysseyGameplayFeedback::Bus().AddUObject(this, &AOdysseyPlayerCameraManager::HandleFeedback);
}

void AOdysseyPlayerCameraManager::EndPlay(const EEndPlayReason::Type Reason)
{
	FOdysseyGameplayFeedback::Bus().Remove(FeedbackHandle);
	Super::EndPlay(Reason);
}

void AOdysseyPlayerCameraManager::ApplyTuning(bool bInReducedMotion, float InSmoothing, bool bInMotionSensor)
{
	bReducedMotion = bInReducedMotion;
	Smoothing = FMath::Clamp(InSmoothing, 0.25f, 2.f);
	bMotionSensor = bInMotionSensor;
}

const TArray<FOdysseyCameraProfile>& AOdysseyPlayerCameraManager::ProfilesOf(const IOdysseyControllable* C) const
{
	static const TArray<FOdysseyCameraProfile> None;
	return C ? C->GetCameraProfiles() : None;
}

bool AOdysseyPlayerCameraManager::IsUsable(const FOdysseyCameraProfile& P) const
{
	return !P.bRequiresMotionSensor || bMotionSensor;
}

const FOdysseyCameraProfile* AOdysseyPlayerCameraManager::GetActiveProfile() const
{
	if (bUsingFallback)
	{
		return &Fallback;
	}
	const IOdysseyControllable* C = Cast<IOdysseyControllable>(CurrentTarget.Get());
	const TArray<FOdysseyCameraProfile>& L = ProfilesOf(C);
	return L.IsValidIndex(ActiveIndex) ? &L[ActiveIndex] : nullptr;
}

FName AOdysseyPlayerCameraManager::GetActiveProfileId() const
{
	const FOdysseyCameraProfile* P = GetActiveProfile();
	return P ? P->Id : NAME_None;
}

EOdysseyCameraKind AOdysseyPlayerCameraManager::GetActiveKind() const
{
	const FOdysseyCameraProfile* P = GetActiveProfile();
	return P ? P->Kind : EOdysseyCameraKind::CharacterThirdPerson;
}

void AOdysseyPlayerCameraManager::StartBlend(float Seconds)
{
	if (!IsFiniteView(LastView) || LastView.Location.IsZero())
	{
		BlendT = BlendDuration = 0.f;
		return;
	}
	BlendFrom = LastView;
	BlendT = 0.f;
	BlendDuration = bReducedMotion ? FMath::Min(Seconds, 0.3f) : Seconds;
}

void AOdysseyPlayerCameraManager::SelectFor(APawn* Target, const IOdysseyControllable* C)
{
	CurrentTarget = Target;
	const TArray<FOdysseyCameraProfile>& L = ProfilesOf(C);
	bUsingFallback = L.Num() == 0;
	if (bUsingFallback)
	{
		++Failures;
		UE_LOG(LogOdysseyGameplay, Warning, TEXT("camera: %s publishes no profiles — using the fallback chase camera"), *GetNameSafe(Target));
	}
	ActiveIndex = 0;
	const auto* Nomad = Cast<AOdysseyNomad>(Target);
	if (const FName* Chosen = ChosenByContext.Find(C ? C->GetControlContext() : EOdysseyControlContext::None);
		Chosen && !Cast<AOdysseySpider>(Target) && !Cast<AOdysseyMantis>(Target) && !Cast<AOdysseyExplorer>(Target) && !(Nomad && Nomad->HasMissionStation()))
	{
		for (int32 i = 0; i < L.Num(); ++i)
		{
			if (L[i].Id == *Chosen && IsUsable(L[i])) ActiveIndex = i;
		}
	}
	ActiveId = L.IsValidIndex(ActiveIndex) ? L[ActiveIndex].Id : Fallback.Id;
	LookYaw = LookPitch = 0.f;
	OrbitYaw = Target ? Target->GetActorRotation().Yaw : 0.f;
	OrbitPitch = -15.f;
	bHaveSmoothed = false;
	StartBlend(0.8f);
	if (IOdysseyControllable* MC = const_cast<IOdysseyControllable*>(C); MC && GetActiveProfile())
	{
		MC->OnCameraProfileChanged(*GetActiveProfile());
	}
}

bool AOdysseyPlayerCameraManager::SetProfile(FName Id)
{
	IOdysseyControllable* C = Cast<IOdysseyControllable>(CurrentTarget.Get());
	const TArray<FOdysseyCameraProfile>& L = ProfilesOf(C);
	for (int32 i = 0; i < L.Num(); ++i)
	{
		if (L[i].Id == Id && IsUsable(L[i]))
		{
			const FOdysseyCameraProfile& Old = L.IsValidIndex(ActiveIndex) ? L[ActiveIndex] : Fallback;
			const bool bChanged = i != ActiveIndex;
			ActiveIndex = i;
			ActiveId = Id;
			ChosenByContext.Add(C->GetControlContext(), Id);
			if (bChanged)
			{
				StartBlend(L[i].BlendSeconds);
				// orbit-type cameras start from where the previous camera looked
				OrbitYaw = LastView.Rotation.Yaw;
				OrbitPitch = FMath::Clamp((float)LastView.Rotation.Pitch, L[i].PitchMin, L[i].PitchMax);
				if (!IsWorldOrbitKind(Old.Kind)) { LookYaw = LookPitch = 0.f; }
				bHaveSmoothed = false;
				C->OnCameraProfileChanged(L[i]);
				FOdysseyGameplayFeedback::Fire(CurrentTarget.Get(), EOdysseyFeedback::UI, 1.f);
				UE_LOG(LogOdysseyGameplay, Log, TEXT("camera -> %s"), *Id.ToString());
			}
			return bChanged;
		}
	}
	return false;
}

bool AOdysseyPlayerCameraManager::CycleProfile()
{
	IOdysseyControllable* C = Cast<IOdysseyControllable>(CurrentTarget.Get());
	const TArray<FOdysseyCameraProfile>& L = ProfilesOf(C);
	for (int32 Step = 1; Step < L.Num(); ++Step)
	{
		const int32 i = (ActiveIndex + Step) % L.Num();
		if (IsUsable(L[i]))
		{
			return SetProfile(L[i].Id);
		}
	}
	return false;
}

void AOdysseyPlayerCameraManager::AddLookInput(const FVector2D& Degrees)
{
	const FOdysseyCameraProfile* P = GetActiveProfile();
	if (!P || IsCharacterKind(P->Kind))
	{
		return;  // the character's look is its control rotation
	}
	SinceLook = 0.f;
	if (IsWorldOrbitKind(P->Kind))
	{
		OrbitYaw += Degrees.X;
		OrbitPitch = FMath::Clamp(OrbitPitch + (float)Degrees.Y, P->PitchMin, P->PitchMax);
	}
	else
	{
		LookYaw = FMath::Clamp(LookYaw + (float)Degrees.X, -P->YawLimit, P->YawLimit);
		LookPitch = FMath::Clamp(LookPitch + (float)Degrees.Y, P->PitchMin, P->PitchMax);
	}
}

void AOdysseyPlayerCameraManager::Recenter()
{
	LookYaw = LookPitch = 0.f;
	if (const APawn* T = CurrentTarget.Get())
	{
		OrbitYaw = T->GetActorRotation().Yaw;
	}
	OrbitPitch = -15.f;
}

void AOdysseyPlayerCameraManager::AddTrauma(float Amount)
{
	Trauma = FMath::Clamp(Trauma + Amount, 0.f, 1.f);
}

void AOdysseyPlayerCameraManager::HandleFeedback(AActor* Source, EOdysseyFeedback Kind, float Value)
{
	if (!Source || Source != CurrentTarget.Get())
	{
		return;
	}
	switch (Kind)
	{
	case EOdysseyFeedback::CameraShake: AddTrauma(Value); break;
	case EOdysseyFeedback::Impact: AddTrauma(FMath::Clamp(Value / 12.f, 0.2f, 0.9f)); break;
	case EOdysseyFeedback::Touchdown: AddTrauma(0.25f); break;
	case EOdysseyFeedback::EngineStart: AddTrauma(0.2f); break;
	default: break;
	}
}

bool AOdysseyPlayerCameraManager::ComputeView(APawn* Target, const IOdysseyControllable* C, const FOdysseyCameraProfile& P, float Dt, FMinimalViewInfo& Out)
{
	const FTransform TT = Target->GetActorTransform();
	const float Radius = Target->GetRootComponent() ? FMath::Max(100.f, Target->GetRootComponent()->Bounds.SphereRadius) : 200.f;
	const float Lag = P.PositionLag > 0.f ? P.PositionLag / Smoothing : 0.f;
	SinceLook += Dt;

	FQuat Frame = TT.GetRotation();
	FQuat PilotFrame;
	if (C->GetPilotFrame(PilotFrame))
	{
		Frame = PilotFrame;
	}
	FRotator Rot;
	FVector Pivot = TT.TransformPosition(P.PivotOffset);
	float Arm = P.ArmLength;
	bool bArm = true;

	if (IsCharacterKind(P.Kind))
	{
		Rot = PCOwner->GetControlRotation();
		Pivot = TT.GetLocation() + FRotator(0, Rot.Yaw, 0).RotateVector(P.PivotOffset);
		ViewPitchMin = P.PitchMin;
		ViewPitchMax = P.PitchMax;
		bArm = P.Kind != EOdysseyCameraKind::CharacterFirstPerson;
	}
	else
	{
		ViewPitchMin = -89.f;
		ViewPitchMax = 89.f;
		// recentre look offsets when the player lets go
		if (P.bRecenter && SinceLook > 1.5f)
		{
			const float K = 1.f - FMath::Exp(-2.5f * Dt);
			LookYaw = FMath::Lerp(LookYaw, 0.f, K);
			LookPitch = FMath::Lerp(LookPitch, 0.f, K);
		}
		FQuat Follow = P.bFollowTargetRotation ? Frame : FQuat(FRotator(0, Frame.Rotator().Yaw, 0));
		if (P.RotationLag > 0.f && bHaveSmoothed)
		{
			Follow = FQuat::Slerp(SmoothedFollow, Follow, 1.f - FMath::Exp(-P.RotationLag / Smoothing * Dt));
		}
		SmoothedFollow = Follow;

		switch (P.Kind)
		{
		case EOdysseyCameraKind::Cinematic:
			if (Cast<AOdysseySpider>(Target))
			{
				CineAngle += (bReducedMotion ? 1.8f : 6.f) * Dt;
				Rot = FRotator(-17.f - 5.f * FMath::Sin(FMath::DegreesToRadians(CineAngle * 2.f)), OrbitYaw + CineAngle + 115.f, 0.f);
				Arm = P.ArmLength;
				break;
			}
			if (const auto* Scout = Cast<AOdysseyMantis>(Target))
			{
				CineAngle += (bReducedMotion ? 1.6f : 5.f) * Dt;
				Rot = FRotator(-14.f - 11.f * Scout->Extension(), OrbitYaw + CineAngle + 142.f, 0.f);
				Arm = P.ArmLength;
				break;
			}
			if (const auto* Rover = Cast<AOdysseyNomad>(Target); Rover && Rover->IsFlagship())
			{
				CineAngle += (bReducedMotion ? 2.f : 4.5f) * Dt;
				const float Sweep = FMath::Sin(FMath::DegreesToRadians(CineAngle * 2.f));
				Rot = FRotator(-8.f - 3.f * Sweep, OrbitYaw + CineAngle + 142.f, 0.f);
				Arm = P.ArmLength + 34.f * Sweep;
				break;
			}
			CineAngle += (bReducedMotion ? 3.f : 7.f) * Dt;
			Rot = FRotator(-10.f, OrbitYaw + CineAngle, 0.f);
			Arm = Radius * 3.2f;
			Pivot = TT.GetLocation();
			break;
		case EOdysseyCameraKind::Free:
			Rot = FRotator(OrbitPitch, OrbitYaw, 0.f);
			Arm = Arm > 0.f ? Arm : Radius * 2.6f;
			Pivot = TT.GetLocation();
			break;
		case EOdysseyCameraKind::VehicleOrbit:
			Rot = FRotator(OrbitPitch, OrbitYaw, 0.f);
			break;
		case EOdysseyCameraKind::RocketExternal:
		{
			if (const auto* Walker = Cast<AOdysseySpider>(Target))
			{
				const auto& Limb = Walker->Limb(0);
				Pivot = TT.TransformPosition(Limb.Hub + FVector(98,-178,57));
				const FVector Aim = TT.TransformPosition(FMath::Lerp(Limb.Hub,Limb.Knee,.31));
				Rot = ((Aim - Pivot).Rotation().Quaternion() * FRotator(LookPitch, LookYaw, 0).Quaternion()).Rotator();
				bArm = false;
				break;
			}
			// a mounted external camera: fixed on the body, looking at the vehicle (+ look offsets)
			const FVector Up = Follow.GetUpVector();
			const FQuat Base = FRotationMatrix::MakeFromXZ(TT.GetLocation() - Pivot, Up).ToQuat();
			Rot = (Base * FRotator(LookPitch, LookYaw, 0).Quaternion()).Rotator();
			bArm = false;
			break;
		}
		case EOdysseyCameraKind::VehicleCockpit:
		case EOdysseyCameraKind::RocketCockpit:
			Rot = (Follow * FRotator(LookPitch, LookYaw, 0).Quaternion()).Rotator();
			bArm = false;
			break;
		default:  // chase, mobile motion
			Rot = (Follow * FRotator(LookPitch, LookYaw, 0).Quaternion()).Rotator();
			Arm = Arm > 0.f ? Arm : Radius * 2.2f;
			break;
		}
	}

	FVector Loc = Pivot;
	if (bArm && Arm > 0.f)
	{
		const FQuat Q = Rot.Quaternion();
		FVector Desired = Pivot - Q.GetForwardVector() * Arm + Q.RotateVector(P.SocketOffset);
		if (P.bCollision)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(OdysseyCameraProbe), false, Target);
			TArray<AActor*> Attached;
			Target->GetAttachedActors(Attached);
			Params.AddIgnoredActors(Attached);
			FHitResult Hit;
			if (GetWorld()->SweepSingleByChannel(Hit, Pivot, Desired, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14.f), Params))
			{
				Desired = Hit.Location;
			}
		}
		// lag on the offset from the target, so fast vehicles never outrun their camera
		const FVector Offset = Desired - TT.GetLocation();
		if (Lag > 0.f && bHaveSmoothed)
		{
			SmoothedOffset = FMath::Lerp(SmoothedOffset, Offset, 1.f - FMath::Exp(-Lag * Dt));
			// never let the lag pull the camera back through a wall the probe just found
			if ((SmoothedOffset - Offset).Size() > Arm * 0.5f) SmoothedOffset = Offset;
		}
		else
		{
			SmoothedOffset = Offset;
		}
		Loc = TT.GetLocation() + SmoothedOffset;
	}
	bHaveSmoothed = true;

	// shake: impacts / touchdowns / engine thrust (none under reduced motion)
	if (!bReducedMotion && P.ShakeScale > 0.f)
	{
		float Base = 0.f;
		if (const AOdysseyVehicleBase* V = Cast<AOdysseyVehicleBase>(Target); V && V->IsEngineRunning())
		{
			Base = V->GetControlContext() == EOdysseyControlContext::Rocket ? 0.22f * V->GetThrottle() : 0.03f * V->GetThrottle();
		}
		const float T = FMath::Max(Trauma, Base);
		if (T > 0.001f)
		{
			ShakeClock += Dt;
			const float Amp = T * T * 2.2f * P.ShakeScale;
			Rot.Pitch += Amp * FMath::PerlinNoise1D(ShakeClock * 13.f + 1.7f);
			Rot.Yaw += Amp * FMath::PerlinNoise1D(ShakeClock * 13.f + 41.3f);
			Rot.Roll += Amp * 0.6f * FMath::PerlinNoise1D(ShakeClock * 11.f + 7.1f);
		}
	}
	Trauma = FMath::Max(0.f, Trauma - Dt * 1.4f);

	Out.Location = Loc;
	Out.Rotation = Rot;
	Out.FOV = P.FOV;
	return IsFiniteView(Out);
}

void AOdysseyPlayerCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	APawn* Pawn = PCOwner ? PCOwner->GetPawn() : nullptr;
	const IOdysseyControllable* C = Cast<IOdysseyControllable>(Pawn);
	if (!C || OutVT.Target != Pawn)
	{
		// not ours: station tour cameras, the space director, spectating
		if (bDriving)
		{
			bDriving = false;
			CurrentTarget = nullptr;
		}
		Super::UpdateViewTarget(OutVT, DeltaTime);
		LastView = OutVT.POV;
		return;
	}
	bDriving = true;
	// The Earth Command station has a manual interior exposure. Keep the scout's
	// daylight exposure confined to its own view. Mobile uses the surface volumes.
	if ((Cast<AOdysseyMantis>(CurrentTarget.Get()) || Cast<AOdysseySpider>(CurrentTarget.Get())) && Pawn != CurrentTarget.Get())
	{
		OutVT.POV.PostProcessSettings.bOverride_AutoExposureBias = false;
		OutVT.POV.PostProcessBlendWeight = 0.f;
	}
	if (Pawn != CurrentTarget.Get())
	{
		SelectFor(Pawn, C);
	}
	const FOdysseyCameraProfile* P = GetActiveProfile();
	if (!P)
	{
		P = &Fallback;
	}
	FMinimalViewInfo View = OutVT.POV;
	if (!ComputeView(Pawn, C, *P, DeltaTime, View))
	{
		// camera failure: hold the last good view, report it, and rebuild next frame
		++Failures;
		bHaveSmoothed = false;
		View = LastView;
		UE_LOG(LogOdysseyGameplay, Warning, TEXT("camera: invalid view for %s (%s) — holding the last good view"), *Pawn->GetName(), *P->Id.ToString());
	}
	if (BlendT < BlendDuration)
	{
		BlendT += DeltaTime;
		const float A = Smooth01(BlendT / FMath::Max(0.01f, BlendDuration));
		View.Location = FMath::Lerp(BlendFrom.Location, View.Location, A);
		View.Rotation = FQuat::Slerp(BlendFrom.Rotation.Quaternion(), View.Rotation.Quaternion(), A).Rotator();
		View.FOV = FMath::Lerp(BlendFrom.FOV, View.FOV, A);
	}
	if ((Cast<AOdysseyMantis>(Pawn) || Cast<AOdysseySpider>(Pawn)) && GetWorld()->GetFeatureLevel() > ERHIFeatureLevel::ES3_1 &&
		GetWorld()->GetMapName().Contains(TEXT("EarthCommand")))
	{
		View.PostProcessSettings.bOverride_AutoExposureBias = true;
		View.PostProcessSettings.AutoExposureBias = 0.f;
		View.PostProcessBlendWeight = 1.f;
	}
	if(auto* Ops=AOdysseySurfaceOperations::Get(this);Ops && Ops->bStarted)
	{
		if(GetWorld()->GetFeatureLevel()>ERHIFeatureLevel::ES3_1)
		{
			View.PostProcessSettings.bOverride_AutoExposureBias=true;
			View.PostProcessSettings.AutoExposureBias=0;
			View.PostProcessBlendWeight=1;
		}
		if(Ops->bQA && Ops->CaptureView)
		{
			View.Location=Ops->WorldPoint(Ops->Eye);
			View.Rotation=(Ops->Look-Ops->Eye).Rotation();
			View.FOV=Ops->Lens;
			View.PostProcessSettings.bOverride_AutoExposureBias=true;
			View.PostProcessSettings.AutoExposureBias=0;
			View.PostProcessBlendWeight=1;
		}
		else if(Ops->bWatching && Ops->Fleet.IsValidIndex(Ops->Selected))
		{
			auto* Target=Ops->Fleet[Ops->Selected].Pawn;
			const bool Tunnel=Ops->Selected==2 && Ops->Local(Target).X>Ops->Traverse+6900;
			const FVector Aim=Target->GetActorLocation()+FVector(0,0,96);
			FVector From=Aim+Target->GetActorRotation().RotateVector(Tunnel?FVector(-938,0,145):FVector(970,-1220,615));
			FCollisionQueryParams Query(SCENE_QUERY_STAT(OpsMonitor),false,Target);
			FHitResult Block;
			if(GetWorld()->SweepSingleByChannel(Block,Aim,From,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(18),Query))
				From=Block.Location;
			View.Location=From;
			View.Rotation=(Aim-From).Rotation();
			View.FOV=65;
		}
		else if(Ops->bPanel && Ops->bPreview)
		{
			View.Location=Ops->WorldPoint(Ops->Candidate+FVector(-840,-925,836));
			View.Rotation=(Ops->WorldPoint(Ops->Candidate+FVector(180,-196,132))-View.Location).Rotation();
			View.FOV=60;
		}
	}
	OutVT.POV = View;
	LastView = View;
}
