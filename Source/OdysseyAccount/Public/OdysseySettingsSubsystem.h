// Production player settings: persisted locally per owner (guest / account), applied to the engine,
// and (signed in) mirrored into the player profile's `settings` map. Only options with a real effect in
// the current game are exposed (see IsAvailable()).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OdysseyAccountTypes.h"

#include "OdysseySettingsSubsystem.generated.h"

UENUM(BlueprintType)
enum class EOdysseyQualityPreset : uint8
{
	Auto,      // device profile decides (safe default; Android judge-v2 performance tiers)
	Low,
	Balanced,
	High,
	Ultra      // desktop / top-end devices only
};

USTRUCT(BlueprintType)
struct ODYSSEYACCOUNT_API FOdysseyPlayerSettings
{
	GENERATED_BODY()

	// Graphics
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") EOdysseyQualityPreset Preset = EOdysseyQualityPreset::Auto;
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") int32 FrameRate = 30;           // 30 / 45 / 60
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") int32 ResolutionScale = 100;    // 50..100 % of the profile's 3D resolution
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") int32 Shadows = -1;             // -1 = from preset, else 0..3
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") int32 Effects = -1;
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") int32 PostProcessing = -1;
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") int32 Textures = -1;
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") bool bAntiAliasing = true;
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") bool bBloom = true;
	UPROPERTY(BlueprintReadWrite, Category = "Graphics") bool bMotionBlur = false;       // desktop renderer only

	// Controls
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float LookSensitivityX = 1.f;   // 0.25..3
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float LookSensitivityY = 1.f;
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bInvertY = false;
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float JoystickSize = 1.f;       // 0.7..1.4
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float JoystickOpacity = 1.f;    // 0.3..1
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float ButtonScale = 1.f;        // 0.8..1.4
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float CameraDistance = 1.f;     // 0.7..1.3
	// Universal controls (OdysseyGameplay input router / camera / vehicles)
	UPROPERTY(BlueprintReadWrite, Category = "Controls") int32 InputMode = 0;             // EOdysseyInputMode: 0 Auto, 1 Touch, 2 Gyro, 3 Touch+Gyro, 4 Camera Motion, 5 Auto-Assist
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float CameraSensitivity = 1.f;   // 0.25..3
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float VehicleSensitivity = 1.f;  // 0.25..2
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float GyroSensitivity = 1.f;     // 0.25..3
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float DeadZone = 0.12f;          // 0..0.4
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bInvertX = false;
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float MotionSmoothing = 0.5f;    // 0..1 (gyro / camera motion)
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float CameraSmoothing = 1.f;     // 0.25..2 (camera lag)
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bAutoLevel = true;          // aircraft wing leveller
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bSteeringAssist = true;     // rover
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bFlightAssist = true;       // aircraft envelope / stall protection
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bStabilization = true;      // rocket attitude hold / drone hover hold
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float TouchLayoutScale = 1.f;    // 0.8..1.4
	UPROPERTY(BlueprintReadWrite, Category = "Controls") float TouchOpacity = 1.f;        // 0.3..1
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bCameraMotionControl = false; // opt-in; asks for the camera permission
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bGyroControl = false;
	UPROPERTY(BlueprintReadWrite, Category = "Controls") bool bVibration = true;

	// Audio
	UPROPERTY(BlueprintReadWrite, Category = "Audio") float MasterVolume = 1.f;
	UPROPERTY(BlueprintReadWrite, Category = "Audio") bool bMuted = false;

	// Accessibility
	UPROPERTY(BlueprintReadWrite, Category = "Accessibility") bool bReducedMotion = false;
	UPROPERTY(BlueprintReadWrite, Category = "Accessibility") float UIScale = 1.f;       // 0.85..1.3
	UPROPERTY(BlueprintReadWrite, Category = "Accessibility") bool bHighContrast = false;
};

UCLASS()
class ODYSSEYACCOUNT_API UOdysseySettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() FOdysseyPlayerSettings Settings;
	UPROPERTY() bool bFirstLaunchDone = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOdysseySettingsChangedSignature);

UCLASS()
class ODYSSEYACCOUNT_API UOdysseySettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UOdysseySettingsSubsystem* Get(const UObject* WorldContext);

	const FOdysseyPlayerSettings& GetSettings() const { return Settings; }
	// Validate (clamp), apply to the engine, persist locally and (signed in) sync to the profile.
	void SetSettings(const FOdysseyPlayerSettings& NewSettings);
	void ResetToDefaults();
	// Defaults for this platform (frame rate differs between phones and desktop).
	static FOdysseyPlayerSettings PlatformDefaults();

	// Capability queries — the Settings UI only shows options that do something here.
	bool SupportsUltra() const;
	bool SupportsMotionBlur() const;
	TArray<int32> SupportedFrameRates() const;

	UPROPERTY(BlueprintAssignable, Category = "Odyssey|Settings") FOdysseySettingsChangedSignature OnChanged;

private:
	void Apply() const;
	void Load();
	void Persist() const;
	void SyncToProfile() const;
	FString SlotName() const;
	UFUNCTION() void HandleAccountState(EOdysseyAccountState State);

	FOdysseyPlayerSettings Settings;
	FString LoadedOwner;
};
