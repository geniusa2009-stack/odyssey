// Remappable desktop / gamepad bindings per control context (Project Settings > Odyssey Controls,
// [/Script/OdysseyGameplay.OdysseyInputBindings] in DefaultInput.ini). Empty lists mean "use the
// built-in defaults" (DefaultBindings()). Player remaps are saved to the user's Input.ini, so they
// survive restarts and never touch the shipped defaults.
//
// Context = None applies in every context (e.g. C = camera, F = enter / exit).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "OdysseyGameplayTypes.h"

#include "OdysseyInputBindings.generated.h"

USTRUCT(BlueprintType)
struct ODYSSEYGAMEPLAY_API FOdysseyActionKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite) EOdysseyControlContext Context = EOdysseyControlContext::None;
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite) EOdysseyControlAction Action = EOdysseyControlAction::Interact;
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite) FKey Key;
};

// A key or analog axis feeding one vehicle axis (value = key state x Scale, summed and clamped).
// For the character, Forward / Strafe are the movement axes.
USTRUCT(BlueprintType)
struct ODYSSEYGAMEPLAY_API FOdysseyAxisKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite) EOdysseyControlContext Context = EOdysseyControlContext::None;
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite) EOdysseyVehicleAxis Axis = EOdysseyVehicleAxis::Forward;
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite) FKey Key;
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite) float Scale = 1.f;
};

UCLASS(Config = Input, DefaultConfig, meta = (DisplayName = "Odyssey Controls"))
class ODYSSEYGAMEPLAY_API UOdysseyInputBindings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Config, Category = "Bindings") TArray<FOdysseyActionKey> ActionKeys;
	UPROPERTY(EditAnywhere, Config, Category = "Bindings") TArray<FOdysseyAxisKey> AxisKeys;

	// Held modifiers (any context).
	UPROPERTY(EditAnywhere, Config, Category = "Bindings") FKey RunKey = EKeys::LeftShift;
	UPROPERTY(EditAnywhere, Config, Category = "Bindings") FKey FreeLookKey = EKeys::RightMouseButton;
	UPROPERTY(EditAnywhere, Config, Category = "Bindings") FKey GamepadRunKey = EKeys::Gamepad_LeftThumbstick;

	// Degrees per unit of the engine's MouseX / MouseY axis value (BaseInput.ini scales pixels by 0.07,
	// so 1.75 is ~0.12 deg per pixel) and the gamepad right-stick look rate (deg/s at full deflection).
	UPROPERTY(EditAnywhere, Config, Category = "Tuning") float MouseDegreesPerUnit = 1.75f;
	UPROPERTY(EditAnywhere, Config, Category = "Tuning") float GamepadLookRate = 150.f;
	UPROPERTY(EditAnywhere, Config, Category = "Tuning") float GamepadDeadZone = 0.18f;

	static const UOdysseyInputBindings* Get() { return GetDefault<UOdysseyInputBindings>(); }
	static UOdysseyInputBindings* GetMutable() { return GetMutableDefault<UOdysseyInputBindings>(); }

	// The bindings in effect (config lists, or the defaults when they are empty).
	const TArray<FOdysseyActionKey>& GetActionKeys() const;
	const TArray<FOdysseyAxisKey>& GetAxisKeys() const;

	// Remap: replaces the keyboard (or gamepad, by key type) binding of Action in Context, saves to the
	// user's Input.ini. Returns false for an invalid key.
	bool RebindAction(EOdysseyControlContext Context, EOdysseyControlAction Action, const FKey& NewKey);
	bool RebindAxis(EOdysseyControlContext Context, EOdysseyVehicleAxis Axis, float Scale, const FKey& NewKey);
	void ResetToDefaults();

	// Keys bound to Action in Context (context-specific bindings plus the global ones).
	TArray<FKey> KeysFor(EOdysseyControlContext Context, EOdysseyControlAction Action) const;

	static void DefaultBindings(TArray<FOdysseyActionKey>& OutActions, TArray<FOdysseyAxisKey>& OutAxes);

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
	virtual void PostInitProperties() override;

private:
	void EnsureMaterialised();
	mutable TArray<FOdysseyActionKey> DefaultActions;
	mutable TArray<FOdysseyAxisKey> DefaultAxes;
};
