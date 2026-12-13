// UOdysseyPossessionManager (on the player controller): decides whether the player may take a
// controllable, performs it with the engine's APlayerController::Possess, boards / unboards the
// character (attached to the seat while inside, placed at a validated exit point when
// leaving) and guarantees the player never loses control:
//   * possession refused / failed        -> stays on the current pawn, reason kept for the HUD
//   * vehicle destroyed while possessed  -> back to the character at a safe point (emergency exit)
//   * controller left without a pawn     -> repossess the character, or respawn one via the game mode
//   * remote control (drone)             -> the character stays where it stands; exit returns to it
// Every transition is logged and broadcast (OnPossessionChanged) for the input router, camera and HUD.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "OdysseyGameplayTypes.h"

#include "OdysseyPossessionManager.generated.h"

class APlayerController;
class IOdysseyControllable;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOdysseyPossessionChanged, APawn* /*Previous*/, APawn* /*Current*/);
DECLARE_MULTICAST_DELEGATE(FOdysseyReleasedWithoutHome);

UCLASS(ClassGroup = (Odyssey), meta = (BlueprintSpawnableComponent))
class ODYSSEYGAMEPLAY_API UOdysseyPossessionManager : public UActorComponent
{
	GENERATED_BODY()

public:
	UOdysseyPossessionManager();

	// The manager of the player controlling (or owning) this pawn / controller.
	static UOdysseyPossessionManager* FindFor(const AActor* PawnOrController);

	// True accepts a boarding request. Explorer transfers control after the seated pose settles.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Possession") bool EnterVehicle(APawn* Vehicle, FText& OutReason);
	// Fly a remote vehicle (drone) while the character stays where it is.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Possession") bool PossessRemote(APawn* Target, FText& OutReason);
	// Leave the current vehicle and return to the character. bForce skips CanRelease (emergencies).
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Possession") bool ExitToCharacter(FText& OutReason, bool bForce = false);
	// Generic entry (debug / console): boards seated vehicles, remote-controls seatless ones.
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Possession") bool RequestPossess(APawn* Target, FText& OutReason);

	UFUNCTION(BlueprintPure, Category = "Odyssey|Possession") APawn* GetHomeCharacter() const { return Home.Get(); }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Possession") APawn* GetCurrent() const;
	UFUNCTION(BlueprintPure, Category = "Odyssey|Possession") bool IsInVehicle() const;
	UFUNCTION(BlueprintPure, Category = "Odyssey|Possession") bool IsRemote() const { return bRemote; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Possession") EOdysseyControlContext GetContext() const;
	IOdysseyControllable* GetControllable() const;
	const FText& GetLastRefusal() const { return LastRefusal; }
	int32 GetTransitionCount() const { return Transitions; }
	int32 GetRecoveryCount() const { return Recoveries; }

	void SetHomeCharacter(APawn* InHome) { Home = InHome; }

	FOdysseyPossessionChanged OnPossessionChanged;
	// Released with no character to return to (the space map: back to the cinematic view).
	FOdysseyReleasedWithoutHome OnReleasedWithoutHome;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	APlayerController* PC() const;
	bool PossessChecked(APawn* Target, FText& OutReason);
	void Board(APawn* Vehicle);
	bool CompleteBoarding(APawn* Target, FText& OutReason);
	void AdvanceSeatTransition(float Dt);
	void Unboard(APawn* Vehicle, const FTransform& At);
	bool FindExit(APawn* Vehicle, FTransform& Out) const;
	bool IsSpotFree(const FVector& Loc, const AActor* Ignore) const;
	void Refuse(const FText& Reason);
	void Recover(const TCHAR* Why);
	void Broadcast(APawn* Previous, APawn* Current);
	UFUNCTION() void HandleTargetDestroyed(AActor* Destroyed);

	TWeakObjectPtr<APawn> Home;
	TWeakObjectPtr<APawn> Vehicle;
	bool bRemote = false;
	FText LastRefusal;
	FTransform LastSafeHome = FTransform::Identity;
	int32 Transitions = 0;
	int32 Recoveries = 0;
	float SinceCheck = 0.f;
	TWeakObjectPtr<class AOdysseyVehicleBase> TransitShip;
	float TransitTime = -1.f;
	bool bLeavingSeat = false;
};
