// Third-person foundation (§17/§18): walk/run/stop/turn/jump with CharacterMovement and the interactor.
// The character is an IOdysseyControllable like every vehicle: UOdysseyInputRouter feeds it control
// frames (keyboard/mouse, gamepad, touch, gyro, camera motion), AOdysseyPlayerCameraManager renders its
// third-person / first-person / orbit camera profiles, and UOdysseyPossessionManager boards it into
// vehicles and brings it back out. The spring arm + camera remain for views the camera manager does not
// drive (station tour, Blueprint children). The Game Animation Sample /
// Motion Matching character is wired in a Blueprint child (BP_OdysseyPlayer) in the editor; this
// class exposes the state the animation layer needs (speed, interaction stance).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OdysseyControllable.h"

#include "OdysseyPlayerCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UOdysseyAvatarComponent;
class UOdysseyInteractorComponent;
class USpringArmComponent;
struct FInputActionValue;

UCLASS(Blueprintable)
class ODYSSEYPLAYER_API AOdysseyPlayerCharacter : public ACharacter, public IOdysseyControllable
{
	GENERATED_BODY()

public:
	AOdysseyPlayerCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Camera") TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Camera") TObjectPtr<UCameraComponent> FollowCamera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Interaction") TObjectPtr<UOdysseyInteractorComponent> Interactor;
	// Appearance: imported player mesh + Character Creator colours, or the placeholder astronaut.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Avatar") TObjectPtr<UOdysseyAvatarComponent> Avatar;

	// Enhanced Input assets (created in the editor under /Game/Systems/Input/).
	UPROPERTY(EditDefaultsOnly, Category = "Odyssey|Input") TObjectPtr<UInputMappingContext> DefaultMapping;
	UPROPERTY(EditDefaultsOnly, Category = "Odyssey|Input") TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(EditDefaultsOnly, Category = "Odyssey|Input") TObjectPtr<UInputAction> LookAction;
	UPROPERTY(EditDefaultsOnly, Category = "Odyssey|Input") TObjectPtr<UInputAction> RunAction;
	UPROPERTY(EditDefaultsOnly, Category = "Odyssey|Input") TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(EditDefaultsOnly, Category = "Odyssey|Input") TObjectPtr<UInputAction> CycleAction;
	UPROPERTY(EditDefaultsOnly, Category = "Odyssey|Input") TObjectPtr<UInputAction> BackAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Movement") float WalkSpeed = 190.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Movement") float RunSpeed = 430.f;

	// True while a physical panel is engaged (animation: interaction stance; movement is held).
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Interaction") bool bInInteractionStance = false;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Interaction") int32 SelectedControl = 0;

	// Animation layer state (read by the AnimBP / motion matching): all from the live movement.
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Animation") float GroundSpeed = 0.f;      // cm/s
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Animation") bool bIsRunning = false;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Animation") bool bIsInAir = false;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Animation") bool bFirstPersonView = false;
	UPROPERTY(BlueprintReadOnly, Category = "Odyssey|Animation") float AimPitch = 0.f;

	// Camera profiles (CHARACTER THIRD PERSON / FIRST PERSON / ORBIT).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Odyssey|Camera") TArray<FOdysseyCameraProfile> CameraProfiles;

	// --- IOdysseyControllable ----------------------------------------------------------------------
	virtual bool CanPossess(const AController* By, FText& OutReason) const override;
	virtual void HandleControlFrame(const FOdysseyControlFrame& Frame, float DeltaSeconds) override;
	virtual void HandleMove(const FVector2D& Move) override;
	virtual void HandleLook(const FVector2D& LookDegrees) override;
	virtual bool HandleAction(EOdysseyControlAction Action) override;
	virtual void HandlePrimaryAction(bool bPressed) override;
	virtual EOdysseyControlContext GetControlContext() const override { return EOdysseyControlContext::Character; }
	virtual const TArray<FOdysseyCameraProfile>& GetCameraProfiles() const override { return CameraProfiles; }
	virtual FOdysseyControlCapabilities GetControlCapabilities() const override;
	virtual void GetHUDData(FOdysseyHUDData& Out) const override;
	virtual FVector GetControlVelocity() const override { return GetVelocity(); }
	virtual void OnCameraProfileChanged(const FOdysseyCameraProfile& Profile) override;
	virtual void OnPossessedByPlayer(AController* By) override;

	// The boardable vehicle the player is facing / standing next to (null if none).
	AActor* GetVehicleInReach() const { return VehicleInReach.Get(); }

	// Direct entry points for on-screen touch controls: identical behaviour to the input-action
	// handlers, usable without the Enhanced Input assets.
	void TouchMove(const FVector2D& Axis);
	void TouchLook(const FVector2D& Axis);
	void TouchInteract();
	void TouchCycle();
	void TouchBack();

	// Place the pawn at a semantic anchor (used by the game mode; no backend traffic).
	void PlaceAt(const FTransform& Anchor);

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartRun(const FInputActionValue& Value);
	void StopRun(const FInputActionValue& Value);
	void Interact(const FInputActionValue& Value);
	void Cycle(const FInputActionValue& Value);
	void Back(const FInputActionValue& Value);
	class AOdysseyPowerConsole* ActiveConsole() const;
	void ApplyFirstPersonVisibility();
	void RefreshSettings();
	void ScanVehicleInReach();

	float PitchMin = -70.f;
	float PitchMax = 60.f;
	float JumpRelease = -1.f;
	float SlowAccum = 0.f;
	float BaseThirdArm = 340.f;
	float BaseOrbitArm = 520.f;
	TWeakObjectPtr<AActor> VehicleInReach;
};
