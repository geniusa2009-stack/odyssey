#include "OdysseySettingsSubsystem.h"

#include "AudioDevice.h"
#include "Dom/JsonObject.h"
#include "DeviceProfiles/DeviceProfile.h"
#include "DeviceProfiles/DeviceProfileManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "OdysseyAccountSubsystem.h"

namespace
{
	void SetCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			V->Set(Value, ECVF_SetByGameSetting);
		}
	}
	void SetCVarF(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			V->Set(Value, ECVF_SetByGameSetting);
		}
	}
	bool IsHighTierDevice()
	{
#if PLATFORM_ANDROID
		const UDeviceProfile* P = UDeviceProfileManager::Get().GetActiveProfile();
		const FString Name = P ? P->GetName() : FString();
		return Name.Contains(TEXT("High")) || Name.Contains(TEXT("Epic"));
#else
		return true;
#endif
	}
}

void UOdysseySettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UOdysseyAccountSubsystem>();
	Super::Initialize(Collection);
	if (UOdysseyAccountSubsystem* A = GetGameInstance()->GetSubsystem<UOdysseyAccountSubsystem>())
	{
		A->OnStateChanged.AddDynamic(this, &UOdysseySettingsSubsystem::HandleAccountState);
	}
	Load();
	Apply();
}

UOdysseySettingsSubsystem* UOdysseySettingsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOdysseySettingsSubsystem>() : nullptr;
}

bool UOdysseySettingsSubsystem::SupportsUltra() const
{
	return !PLATFORM_ANDROID || IsHighTierDevice();
}

bool UOdysseySettingsSubsystem::SupportsMotionBlur() const
{
	return !PLATFORM_ANDROID;  // the mobile renderer does not do motion blur
}

TArray<int32> UOdysseySettingsSubsystem::SupportedFrameRates() const
{
	// Android tiers are tuned for a stable 30; higher rates only where the device class can hold them.
	return IsHighTierDevice() ? TArray<int32>{30, 45, 60} : TArray<int32>{30};
}

FString UOdysseySettingsSubsystem::SlotName() const
{
	const UOdysseyAccountSubsystem* A = GetGameInstance()->GetSubsystem<UOdysseyAccountSubsystem>();
	return FString::Printf(TEXT("Odyssey_%s_settings"), A ? *A->GetSaveOwner() : TEXT("guest"));
}

void UOdysseySettingsSubsystem::HandleAccountState(EOdysseyAccountState)
{
	if (SlotName() != LoadedOwner)
	{
		Load();
		Apply();
		OnChanged.Broadcast();
	}
}

void UOdysseySettingsSubsystem::Load()
{
	LoadedOwner = SlotName();
	Settings = PlatformDefaults();
	if (const UOdysseySettingsSave* S = Cast<UOdysseySettingsSave>(UGameplayStatics::LoadGameFromSlot(LoadedOwner, 0)))
	{
		Settings = S->Settings;
	}
	else if (const UOdysseySettingsSave* G = Cast<UOdysseySettingsSave>(UGameplayStatics::LoadGameFromSlot(TEXT("Odyssey_guest_settings"), 0)))
	{
		Settings = G->Settings;  // a new account starts from this device's current settings
	}
}

void UOdysseySettingsSubsystem::Persist() const
{
	if (UOdysseySettingsSave* S = Cast<UOdysseySettingsSave>(UGameplayStatics::CreateSaveGameObject(UOdysseySettingsSave::StaticClass())))
	{
		S->Settings = Settings;
		S->bFirstLaunchDone = true;
		UGameplayStatics::AsyncSaveGameToSlot(S, SlotName(), 0);
	}
}

void UOdysseySettingsSubsystem::SetSettings(const FOdysseyPlayerSettings& In)
{
	FOdysseyPlayerSettings S = In;
	if (S.Preset == EOdysseyQualityPreset::Ultra && !SupportsUltra()) S.Preset = EOdysseyQualityPreset::High;
	if (!SupportedFrameRates().Contains(S.FrameRate)) S.FrameRate = 30;
	S.ResolutionScale = FMath::Clamp(S.ResolutionScale, 50, 100);
	for (int32* Q : {&S.Shadows, &S.Effects, &S.PostProcessing, &S.Textures}) *Q = FMath::Clamp(*Q, -1, 3);
	S.LookSensitivityX = FMath::Clamp(S.LookSensitivityX, 0.25f, 3.f);
	S.LookSensitivityY = FMath::Clamp(S.LookSensitivityY, 0.25f, 3.f);
	S.JoystickSize = FMath::Clamp(S.JoystickSize, 0.7f, 1.4f);
	S.JoystickOpacity = FMath::Clamp(S.JoystickOpacity, 0.3f, 1.f);
	S.ButtonScale = FMath::Clamp(S.ButtonScale, 0.8f, 1.4f);
	S.CameraDistance = FMath::Clamp(S.CameraDistance, 0.7f, 1.3f);
	S.InputMode = FMath::Clamp(S.InputMode, 0, 5);
	S.CameraSensitivity = FMath::Clamp(S.CameraSensitivity, 0.25f, 3.f);
	S.VehicleSensitivity = FMath::Clamp(S.VehicleSensitivity, 0.25f, 2.f);
	S.GyroSensitivity = FMath::Clamp(S.GyroSensitivity, 0.25f, 3.f);
	S.DeadZone = FMath::Clamp(S.DeadZone, 0.f, 0.4f);
	S.MotionSmoothing = FMath::Clamp(S.MotionSmoothing, 0.f, 1.f);
	S.CameraSmoothing = FMath::Clamp(S.CameraSmoothing, 0.25f, 2.f);
	S.TouchLayoutScale = FMath::Clamp(S.TouchLayoutScale, 0.8f, 1.4f);
	S.TouchOpacity = FMath::Clamp(S.TouchOpacity, 0.3f, 1.f);
	S.MasterVolume = FMath::Clamp(S.MasterVolume, 0.f, 1.f);
	S.UIScale = FMath::Clamp(S.UIScale, 0.85f, 1.3f);
	if (!SupportsMotionBlur()) S.bMotionBlur = false;
	Settings = S;
	Apply();
	Persist();
	SyncToProfile();
	OnChanged.Broadcast();
}

FOdysseyPlayerSettings UOdysseySettingsSubsystem::PlatformDefaults()
{
	FOdysseyPlayerSettings D;
	// Phones start at 30 fps (thermals/battery); desktop starts at 60.
	D.FrameRate = (PLATFORM_ANDROID || PLATFORM_IOS) ? 30 : 60;
	return D;
}

void UOdysseySettingsSubsystem::ResetToDefaults()
{
	SetSettings(PlatformDefaults());
}

void UOdysseySettingsSubsystem::Apply() const
{
	// Graphics: Auto leaves the device profile in charge (performance-safe Android tiers).
	if (UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		if (Settings.Preset != EOdysseyQualityPreset::Auto)
		{
			const int32 Level = Settings.Preset == EOdysseyQualityPreset::Low ? 0
				: Settings.Preset == EOdysseyQualityPreset::Balanced ? 1
				: Settings.Preset == EOdysseyQualityPreset::High ? 2 : 3;
			GUS->SetOverallScalabilityLevel(Level);
		}
		if (Settings.Shadows >= 0) GUS->SetShadowQuality(Settings.Shadows);
		if (Settings.Effects >= 0) GUS->SetVisualEffectQuality(Settings.Effects);
		if (Settings.PostProcessing >= 0) GUS->SetPostProcessingQuality(Settings.PostProcessing);
		if (Settings.Textures >= 0) GUS->SetTextureQuality(Settings.Textures);
		GUS->ApplyNonResolutionSettings();
	}
	SetCVar(TEXT("t.MaxFPS"), Settings.FrameRate);
	SetCVarF(TEXT("r.ScreenPercentage"), static_cast<float>(Settings.ResolutionScale));
#if PLATFORM_ANDROID
	SetCVar(TEXT("r.Mobile.AntiAliasing"), Settings.bAntiAliasing ? 1 : 0);  // FXAA under mobile deferred
	SetCVar(TEXT("r.BloomQuality"), Settings.bBloom ? 2 : 0);
#else
	SetCVar(TEXT("r.AntiAliasingMethod"), Settings.bAntiAliasing ? 4 : 0);   // TSR / none
	SetCVar(TEXT("r.BloomQuality"), Settings.bBloom ? 5 : 0);
	SetCVar(TEXT("r.MotionBlurQuality"), Settings.bMotionBlur ? 4 : 0);
#endif

	// Audio
	if (GEngine)
	{
		if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
		{
			Device->SetTransientPrimaryVolume(Settings.bMuted ? 0.f : Settings.MasterVolume);
		}
	}

	// Accessibility: UI scale multiplies the DPI curve for every Slate/UMG widget.
	GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = Settings.UIScale;
	// Controls / reduced motion / high contrast are read by the touch controls, camera and HUD.
}

void UOdysseySettingsSubsystem::SyncToProfile() const
{
	UOdysseyAccountSubsystem* A = GetGameInstance()->GetSubsystem<UOdysseyAccountSubsystem>();
	if (!A || !A->IsSignedIn()) return;
	// Flat map of short keys (profile `settings` schema: string -> string | number | bool).
	TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetNumberField(TEXT("graphics.preset"), static_cast<int32>(Settings.Preset));
	M->SetNumberField(TEXT("graphics.fps"), Settings.FrameRate);
	M->SetNumberField(TEXT("graphics.resolutionScale"), Settings.ResolutionScale);
	M->SetBoolField(TEXT("graphics.antiAliasing"), Settings.bAntiAliasing);
	M->SetBoolField(TEXT("graphics.bloom"), Settings.bBloom);
	M->SetNumberField(TEXT("controls.lookX"), Settings.LookSensitivityX);
	M->SetNumberField(TEXT("controls.lookY"), Settings.LookSensitivityY);
	M->SetBoolField(TEXT("controls.invertY"), Settings.bInvertY);
	M->SetNumberField(TEXT("controls.joystickSize"), Settings.JoystickSize);
	M->SetNumberField(TEXT("controls.joystickOpacity"), Settings.JoystickOpacity);
	M->SetNumberField(TEXT("controls.buttonScale"), Settings.ButtonScale);
	M->SetNumberField(TEXT("controls.cameraDistance"), Settings.CameraDistance);
	M->SetNumberField(TEXT("controls.inputMode"), Settings.InputMode);
	M->SetNumberField(TEXT("controls.cameraSens"), Settings.CameraSensitivity);
	M->SetNumberField(TEXT("controls.vehicleSens"), Settings.VehicleSensitivity);
	M->SetNumberField(TEXT("controls.gyroSens"), Settings.GyroSensitivity);
	M->SetNumberField(TEXT("controls.deadZone"), Settings.DeadZone);
	M->SetBoolField(TEXT("controls.invertX"), Settings.bInvertX);
	M->SetNumberField(TEXT("controls.motionSmoothing"), Settings.MotionSmoothing);
	M->SetNumberField(TEXT("controls.cameraSmoothing"), Settings.CameraSmoothing);
	M->SetBoolField(TEXT("controls.autoLevel"), Settings.bAutoLevel);
	M->SetBoolField(TEXT("controls.steeringAssist"), Settings.bSteeringAssist);
	M->SetBoolField(TEXT("controls.flightAssist"), Settings.bFlightAssist);
	M->SetBoolField(TEXT("controls.stabilization"), Settings.bStabilization);
	M->SetNumberField(TEXT("controls.touchScale"), Settings.TouchLayoutScale);
	M->SetNumberField(TEXT("controls.touchOpacity"), Settings.TouchOpacity);
	M->SetBoolField(TEXT("controls.gyro"), Settings.bGyroControl);
	// camera-motion opt-in is a device permission decision: kept local, never synced
	M->SetBoolField(TEXT("controls.vibration"), Settings.bVibration);
	M->SetNumberField(TEXT("audio.master"), Settings.MasterVolume);
	M->SetBoolField(TEXT("audio.muted"), Settings.bMuted);
	M->SetBoolField(TEXT("access.reducedMotion"), Settings.bReducedMotion);
	M->SetNumberField(TEXT("access.uiScale"), Settings.UIScale);
	M->SetBoolField(TEXT("access.highContrast"), Settings.bHighContrast);
	TSharedRef<FJsonObject> Fields = MakeShared<FJsonObject>();
	Fields->SetObjectField(TEXT("settings"), M);
	A->UpdateProfile(Fields, FOdysseyAccountJsonDone());  // best effort; local copy is authoritative for the device
}
