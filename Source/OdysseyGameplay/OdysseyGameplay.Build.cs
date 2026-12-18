// ODYSSEY universal gameplay layer: possession, input routing (desktop / gamepad / touch / gyro /
// camera motion), camera profiles, motion authority (manual / assisted / autopilot / cinematic),
// controllable vehicles (rover, aircraft, rocket, drone), gameplay HUD, mobile control layouts and the
// Earth Command surface complex. Depends only downward (Core, UI, Account, World) — the player and
// space modules depend on it.
using System.IO;
using UnrealBuildTool;

public class OdysseyGameplay : ModuleRules
{
	public OdysseyGameplay(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "DeveloperSettings", "OdysseyCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "ApplicationCore", "OdysseyUI", "OdysseyAccount", "OdysseyWorld", "PCG", "Niagara" });
		if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new string[] { "NiagaraEditor", "AssetRegistry", "UnrealEd" });
		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			// Runtime CAMERA permission (camera-motion control is opt-in) + JNI bridge to the
			// low-resolution front-camera luma sampler added by OdysseyGameplay_UPL.xml.
			PrivateDependencyModuleNames.AddRange(new string[] { "AndroidPermission", "Launch" });
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "OdysseyGameplay_UPL.xml"));
		}
	}
}
