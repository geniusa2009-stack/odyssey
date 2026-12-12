#include "OdysseyPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "OdysseyAvatarComponent.h"
#include "OdysseyInteractableComponent.h"
#include "OdysseyInteractorComponent.h"
#include "OdysseyPowerConsole.h"
#include "EngineUtils.h"
#include "OdysseyBackendSubsystem.h"
#include "OdysseyInteractable.h"
#include "OdysseySettingsSubsystem.h"
#include "OdysseyVehicleBase.h"

#define LOCTEXT_NAMESPACE "OdysseyPlayerCharacter"

AOdysseyPlayerCharacter::AOdysseyPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 420.f, 0.f);
	Movement->MaxWalkSpeed = WalkSpeed;
	Movement->MinAnalogWalkSpeed = 40.f;
	Movement->BrakingDecelerationWalking = 1400.f;
	Movement->GroundFriction = 6.f;
	Movement->bUseSeparateBrakingFriction = false;

	// Calm, readable framing: slight over-the-shoulder offset, positional lag, no rotation lag, no shake.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 340.f;
	CameraBoom->SocketOffset = FVector(0.f, 45.f, 55.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 9.f;
	CameraBoom->bEnableCameraRotationLag = false;
	CameraBoom->ProbeSize = 14.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(72.f);

	Interactor = CreateDefaultSubobject<UOdysseyInteractorComponent>(TEXT("Interactor"));
	Avatar = CreateDefaultSubobject<UOdysseyAvatarComponent>(TEXT("Avatar"));
	Movement->JumpZVelocity = 420.f;
	Movement->AirControl = 0.3f;
	Movement->GetNavAgentPropertiesRef().bCanJump = true;

	// Camera profiles, same framing as the spring arm above (it stays for non-managed views).
	FOdysseyCameraProfile Third = FOdysseyCameraProfile::Make(TEXT("char_third"), EOdysseyCameraKind::CharacterThirdPerson, 72.f, 340.f, FVector::ZeroVector);
	Third.DisplayName = LOCTEXT("CamThird", "THIRD PERSON");
	Third.SocketOffset = FVector(0.f, 45.f, 55.f);
	Third.PositionLag = 9.f;
	Third.PitchMin = -70.f;
	Third.PitchMax = 60.f;
	Third.ShakeScale = 0.f;
	FOdysseyCameraProfile First = FOdysseyCameraProfile::Make(TEXT("char_first"), EOdysseyCameraKind::CharacterFirstPerson, 82.f, 0.f, FVector(15.f, 0.f, 72.f));
	First.DisplayName = LOCTEXT("CamFirst", "FIRST PERSON");
	First.PositionLag = 0.f;
	First.PitchMin = -80.f;
	First.PitchMax = 80.f;
	First.bCollision = false;
	First.ShakeScale = 0.f;
	FOdysseyCameraProfile Orbit = FOdysseyCameraProfile::Make(TEXT("char_orbit"), EOdysseyCameraKind::CharacterOrbit, 70.f, 520.f, FVector(0.f, 0.f, 40.f));
	Orbit.DisplayName = LOCTEXT("CamOrbit", "ORBIT");
	Orbit.PositionLag = 6.f;
	Orbit.PitchMin = -80.f;
	Orbit.PitchMax = 70.f;
	Orbit.ShakeScale = 0.f;
	CameraProfiles = {Third, First, Orbit};
}

// --- IOdysseyControllable ------------------------------------------------------------------------

bool AOdysseyPlayerCharacter::CanPossess(const AController* By, FText& OutReason) const
{
	if (!IsValid(this) || IsActorBeingDestroyed())
	{
		OutReason = LOCTEXT("Gone", "Character unavailable");
		return false;
	}
	return true;
}

void AOdysseyPlayerCharacter::OnPossessedByPlayer(AController* By)
{
	JumpRelease = -1.f;
	StopJumping();
	if (Interactor)
	{
		Interactor->RescanNow();
	}
}

void AOdysseyPlayerCharacter::HandleControlFrame(const FOdysseyControlFrame& Frame, float DeltaSeconds)
{
	if (!InputEnabled())
	{
		return;  // held by the game mode ("connecting to ODYSSEY") or a cutscene
	}
	const bool bRun = Frame.bRun && !bInInteractionStance;
	if (bRun != bIsRunning)
	{
		bIsRunning = bRun;
		GetCharacterMovement()->MaxWalkSpeed = bRun ? RunSpeed : WalkSpeed;
	}
	HandleMove(Frame.Move);
	HandleLook(Frame.Look);
}

void AOdysseyPlayerCharacter::HandleMove(const FVector2D& Axis)
{
	if (bInInteractionStance || !Controller || Axis.IsNearlyZero(0.01))
	{
		return;
	}
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), (float)Axis.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), (float)Axis.X);
}

void AOdysseyPlayerCharacter::HandleLook(const FVector2D& Deg)
{
	if (!Controller || Deg.IsNearlyZero(1e-4))
	{
		return;
	}
	// set the control rotation directly (degrees this frame, already scaled by the router): no
	// dependence on when the PlayerController consumes RotationInput, and the pitch limit is the
	// active camera profile's
	FRotator R = Controller->GetControlRotation();
	R.Yaw = FRotator::NormalizeAxis(R.Yaw + (float)Deg.X);
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + (float)Deg.Y, PitchMin, PitchMax);
	R.Roll = 0.f;
	Controller->SetControlRotation(R);
}

bool AOdysseyPlayerCharacter::HandleAction(EOdysseyControlAction Action)
{
	if (!InputEnabled() && Action != EOdysseyControlAction::CycleCamera)
	{
		return true;  // swallowed: nothing may act while the game mode holds the pawn
	}
	switch (Action)
	{
	case EOdysseyControlAction::Interact:
		Interact(FInputActionValue(true));
		return true;
	case EOdysseyControlAction::Jump:
		if (bInInteractionStance) return false;
		Jump();
		JumpRelease = 0.25f;
		return true;
	case EOdysseyControlAction::Back:
		if (bInInteractionStance)
		{
			Back(FInputActionValue(true));
			return true;
		}
		return false;
	case EOdysseyControlAction::CycleCamera:
		if (bInInteractionStance)
		{
			Cycle(FInputActionValue(true));  // on a panel, the camera button cycles the panel's controls
			return true;
		}
		return false;
	case EOdysseyControlAction::EnterExit:
		if (IOdysseyInteractable* V = Cast<IOdysseyInteractable>(VehicleInReach.Get()))
		{
			FText Reason;
			if (V->CanInteract(this, Reason))
			{
				V->BeginInteract(this);
				return true;  // the possession manager reports a refusal itself
			}
		}
		return false;  // the router tries the nearest boardable vehicle
	default:
		return false;
	}
}

void AOdysseyPlayerCharacter::HandlePrimaryAction(bool bPressed)
{
	if (bPressed)
	{
		Interact(FInputActionValue(true));
	}
}

FOdysseyControlCapabilities AOdysseyPlayerCharacter::GetControlCapabilities() const
{
	FOdysseyControlCapabilities C;
	C.bMove = true;
	C.bCanExit = false;
	return C;
}

void AOdysseyPlayerCharacter::GetHUDData(FOdysseyHUDData& Out) const
{
	Out.Context = EOdysseyControlContext::Character;
	Out.Title = LOCTEXT("OnFoot", "ON FOOT");
	const FVector V = GetVelocity();
	Out.SpeedMs = V.Size2D() / 100.0;
	Out.VerticalSpeedMs = V.Z / 100.0;
	Out.HorizontalSpeedMs = Out.SpeedMs;
	Out.HeadingDeg = FRotator::ClampAxis(GetActorRotation().Yaw);
	Out.Authority = EOdysseyControlAuthority::Manual;
	Out.Power = EOdysseyPowerState::Active;
	Out.Contact = bIsInAir ? EOdysseyContactState::Airborne : EOdysseyContactState::Grounded;
	Out.Fuel = 1.f;
	if (const AOdysseyPowerConsole* Console = ActiveConsole(); Console && Console->IsPanelActive())
	{
		Out.Lines.Add(TEXT("PANEL ENGAGED"));
		if (Console->Controls.IsValidIndex(SelectedControl))
		{
			Out.Lines.Add(FString::Printf(TEXT("CONTROL %d/%d  %s"), SelectedControl + 1, Console->Controls.Num(), *Console->Controls[SelectedControl].Label.ToString()));
		}
	}
	if (VehicleInReach.IsValid())
	{
		Out.Lines.Add(TEXT("VEHICLE IN REACH"));
	}
	if (Interactor)
	{
		if (const UOdysseyInteractableComponent* F = Interactor->GetFocused())
		{
			Out.Prompt = F->GetPromptState() == EOdysseyPromptState::Offline && UOdysseyBackendSubsystem::IsOfflineDemo()
				? FString(TEXT("Live station link required — offline simulation")) : F->PromptText.ToString();
		}
		else if (const IOdysseyInteractable* L = Interactor->GetFocusedLocalInterface())
		{
			Out.Prompt = L->GetInteractionPrompt(this).ToString();
		}
	}
	if (Out.Prompt.IsEmpty() && VehicleInReach.IsValid())
	{
		if (const IOdysseyInteractable* L = Cast<IOdysseyInteractable>(VehicleInReach.Get()))
		{
			Out.Prompt = L->GetInteractionPrompt(this).ToString();
		}
	}
}

void AOdysseyPlayerCharacter::OnCameraProfileChanged(const FOdysseyCameraProfile& Profile)
{
	PitchMin = Profile.PitchMin;
	PitchMax = Profile.PitchMax;
	bFirstPersonView = Profile.Kind == EOdysseyCameraKind::CharacterFirstPerson;
	bUseControllerRotationYaw = bFirstPersonView;  // first person: the body turns with the view
	GetCharacterMovement()->bOrientRotationToMovement = !bFirstPersonView;
	if (Controller)
	{
		FRotator R = Controller->GetControlRotation();
		R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch), PitchMin, PitchMax);
		Controller->SetControlRotation(R);
	}
	ApplyFirstPersonVisibility();
}

void AOdysseyPlayerCharacter::ApplyFirstPersonVisibility()
{
	if (Avatar && Avatar->HasCrewBody())
	{
		Avatar->UpdateLocalView(bFirstPersonView);
		return;
	}
	// Legacy avatars have no separable head.
	TInlineComponentArray<UPrimitiveComponent*> Prims(this);
	for (UPrimitiveComponent* P : Prims)
	{
		if (P && P != GetCapsuleComponent() && P->bOwnerNoSee != bFirstPersonView)
		{
			P->SetOwnerNoSee(bFirstPersonView);
		}
	}
}

void AOdysseyPlayerCharacter::RefreshSettings()
{
	if (const UOdysseySettingsSubsystem* SS = UOdysseySettingsSubsystem::Get(this))
	{
		const float D = FMath::Clamp(SS->GetSettings().CameraDistance, 0.5f, 1.6f);
		for (FOdysseyCameraProfile& P : CameraProfiles)
		{
			if (P.Kind == EOdysseyCameraKind::CharacterThirdPerson) P.ArmLength = BaseThirdArm * D;
			else if (P.Kind == EOdysseyCameraKind::CharacterOrbit) P.ArmLength = BaseOrbitArm * D;
		}
	}
}

void AOdysseyPlayerCharacter::ScanVehicleInReach()
{
	AActor* Best = nullptr;
	double BestD = TNumericLimits<double>::Max();
	if (!IsHidden() && IsPlayerControlled())
	{
		// the focused vehicle first (what the player looks at), else the nearest within its range
		if (Interactor)
		{
			if (AOdysseyVehicleBase* F = Cast<AOdysseyVehicleBase>(Interactor->GetFocusedLocal()); F && F->bHasSeat && !F->IsOccupied())
			{
				Best = F;
			}
		}
		if (!Best)
		{
			for (TActorIterator<AOdysseyVehicleBase> It(GetWorld()); It; ++It)
			{
				if (!It->bHasSeat || It->IsOccupied()) continue;
				const double D = FVector::Dist(It->GetInteractionLocation(), GetActorLocation());
				if (D <= It->GetInteractionRange() && D < BestD)
				{
					BestD = D;
					Best = *It;
				}
			}
		}
	}
	VehicleInReach = Best;
}

void AOdysseyPlayerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* EI = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (DefaultMapping)
			{
				EI->AddMappingContext(DefaultMapping, 0);
			}
		}
	}
}

void AOdysseyPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC)
	{
		return;
	}
	if (MoveAction) EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AOdysseyPlayerCharacter::Move);
	if (LookAction) EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &AOdysseyPlayerCharacter::Look);
	if (RunAction)
	{
		EIC->BindAction(RunAction, ETriggerEvent::Started, this, &AOdysseyPlayerCharacter::StartRun);
		EIC->BindAction(RunAction, ETriggerEvent::Completed, this, &AOdysseyPlayerCharacter::StopRun);
	}
	if (InteractAction) EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &AOdysseyPlayerCharacter::Interact);
	if (CycleAction) EIC->BindAction(CycleAction, ETriggerEvent::Started, this, &AOdysseyPlayerCharacter::Cycle);
	if (BackAction) EIC->BindAction(BackAction, ETriggerEvent::Started, this, &AOdysseyPlayerCharacter::Back);
}

void AOdysseyPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Avatar->UpdateCrew(DeltaSeconds, bFirstPersonView);
	const AOdysseyPowerConsole* Console = ActiveConsole();
	bInInteractionStance = Console && Console->IsPanelActive();

	const UCharacterMovementComponent* M = GetCharacterMovement();
	GroundSpeed = GetVelocity().Size2D();
	bIsInAir = M && M->IsFalling();
	AimPitch = Controller ? FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch) : 0.f;
	if (JumpRelease >= 0.f)
	{
		JumpRelease -= DeltaSeconds;
		if (JumpRelease < 0.f)
		{
			StopJumping();
		}
	}
	SlowAccum += DeltaSeconds;
	if (SlowAccum >= 0.25f)
	{
		SlowAccum = 0.f;
		ScanVehicleInReach();
		RefreshSettings();
		if (bFirstPersonView)
		{
			ApplyFirstPersonVisibility();  // the avatar may attach new parts after loading
		}
	}
}

AOdysseyPowerConsole* AOdysseyPlayerCharacter::ActiveConsole() const
{
	const UOdysseyInteractableComponent* F = Interactor ? Interactor->GetFocused() : nullptr;
	return F ? Cast<AOdysseyPowerConsole>(F->GetOwner()) : nullptr;
}

void AOdysseyPlayerCharacter::TouchMove(const FVector2D& Axis) { Move(FInputActionValue(Axis)); }
void AOdysseyPlayerCharacter::TouchLook(const FVector2D& Axis) { Look(FInputActionValue(Axis)); }
void AOdysseyPlayerCharacter::TouchInteract() { Interact(FInputActionValue(true)); }
void AOdysseyPlayerCharacter::TouchCycle() { Cycle(FInputActionValue(true)); }
void AOdysseyPlayerCharacter::TouchBack() { Back(FInputActionValue(true)); }

void AOdysseyPlayerCharacter::Move(const FInputActionValue& Value)
{
	if (bInInteractionStance || !Controller)
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
}

void AOdysseyPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AOdysseyPlayerCharacter::StartRun(const FInputActionValue&)
{
	GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
}

void AOdysseyPlayerCharacter::StopRun(const FInputActionValue&)
{
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void AOdysseyPlayerCharacter::Interact(const FInputActionValue&)
{
	if (const auto* Focus = Interactor->GetFocusedLocalInterface())
	{
		Avatar->ReachFor(Focus->GetInteractionLocation());
	}
	else if (const auto* Panel = ActiveConsole())
	{
		Avatar->ReachFor(Panel->GetActorLocation());
	}
	if (AOdysseyPowerConsole* Console = ActiveConsole())
	{
		if (Console->IsPanelActive())
		{
			Console->PressControl(SelectedControl);
			return;
		}
	}
	SelectedControl = 0;
	Interactor->Interact();
}

void AOdysseyPlayerCharacter::Cycle(const FInputActionValue&)
{
	if (const AOdysseyPowerConsole* Console = ActiveConsole())
	{
		const int32 Count = FMath::Max(1, Console->Controls.Num());
		SelectedControl = (SelectedControl + 1) % Count;
	}
}

void AOdysseyPlayerCharacter::Back(const FInputActionValue&)
{
	if (AOdysseyPowerConsole* Console = ActiveConsole())
	{
		Console->SetPanelActive(false);
	}
}

void AOdysseyPlayerCharacter::PlaceAt(const FTransform& Anchor)
{
	const FVector Location = Anchor.GetLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	SetActorLocationAndRotation(Location, FRotator(0.f, Anchor.Rotator().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (Controller)
	{
		Controller->SetControlRotation(FRotator(-10.f, Anchor.Rotator().Yaw, 0.f));
	}
}

#undef LOCTEXT_NAMESPACE
