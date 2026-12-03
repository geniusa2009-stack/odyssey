// Local (Unreal-only) interactive devices on the universal interaction contract: consoles, switches,
// launch control, the drone control station, and the hangar's outer gate (an airlock-style door that
// stays locked until the surface operations console releases it). They are spatial — the character
// must stand within range and face them — and every use changes real world state.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OdysseyInteractable.h"

#include "OdysseyControlConsole.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EOdysseyConsoleFunction : uint8
{
	Generic,
	OpenGate,       // unlocks + opens / closes the Target AOdysseyHangarGate
	FloodLights,    // switch: toggles the lights listed in Lights
	DroneStation,   // remote-control the Target drone (character stays at the station)
	LaunchControl   // pre-flight: brings the Target rocket's systems online
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOdysseyConsoleUsed, class AOdysseyControlConsole* /*Console*/, AActor* /*By*/);

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyControlConsole : public AActor, public IOdysseyInteractable
{
	GENERATED_BODY()

public:
	AOdysseyControlConsole();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Console") TObjectPtr<UBoxComponent> Body;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Console") EOdysseyConsoleFunction Function = EOdysseyConsoleFunction::Generic;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Console") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Console") TObjectPtr<AActor> Target;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Console") TArray<TObjectPtr<AActor>> Lights;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Console") bool bLocked = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Console") FText LockedReason;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Console") float Range = 230.f;

	UFUNCTION(BlueprintPure, Category = "Odyssey|Console") bool IsOn() const { return bOn; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Console") int32 GetUseCount() const { return UseCount; }

	FOdysseyConsoleUsed OnUsed;

	// IOdysseyInteractable
	virtual bool CanInteract(const AActor* Instigator, FText& OutReason) const override;
	virtual FText GetInteractionName() const override { return DisplayName; }
	virtual EOdysseyInteractionType GetInteractionType() const override;
	virtual bool BeginInteract(AActor* Instigator) override;
	virtual EOdysseyInteractionState GetInteractionState() const override;
	virtual FText GetInteractionPrompt(const AActor* Instigator) const override;
	virtual float GetInteractionRange() const override { return Range; }
	virtual FVector GetInteractionLocation() const override;

protected:
	virtual void BeginPlay() override;

private:
	void Refresh();
	bool bOn = false;
	int32 UseCount = 0;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Screen;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Lamp;
};

UCLASS()
class ODYSSEYGAMEPLAY_API AOdysseyHangarGate : public AActor, public IOdysseyInteractable
{
	GENERATED_BODY()

public:
	AOdysseyHangarGate();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Odyssey|Gate") TObjectPtr<USceneComponent> Root;
	// Local frame: X through the gate (outward), Y along the wall, Z up; pivot at the opening centre, floor.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Gate") float OpeningWidth = 1400.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Gate") float Height = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Gate") float WallHalfSpan = 1200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Gate") float StrokeSeconds = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Odyssey|Gate") bool bLocked = true;

	UFUNCTION(BlueprintCallable, Category = "Odyssey|Gate") void Unlock() { bLocked = false; }
	UFUNCTION(BlueprintCallable, Category = "Odyssey|Gate") bool SetOpen(bool bOpen);
	UFUNCTION(BlueprintPure, Category = "Odyssey|Gate") bool IsOpen() const { return Alpha >= 0.999f; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Gate") bool IsClosed() const { return Alpha <= 0.001f; }
	UFUNCTION(BlueprintPure, Category = "Odyssey|Gate") float GetOpenAlpha() const { return Alpha; }
	bool WantsOpen() const { return bWantOpen; }

	// IOdysseyInteractable
	virtual bool CanInteract(const AActor* Instigator, FText& OutReason) const override;
	virtual FText GetInteractionName() const override;
	virtual EOdysseyInteractionType GetInteractionType() const override { return EOdysseyInteractionType::Airlock; }
	virtual bool BeginInteract(AActor* Instigator) override;
	virtual EOdysseyInteractionState GetInteractionState() const override;
	virtual float GetInteractionRange() const override { return 450.f; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void ApplyPanels();
	float Alpha = 0.f;
	bool bWantOpen = false;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PanelL;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PanelR;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Beacon;
};
