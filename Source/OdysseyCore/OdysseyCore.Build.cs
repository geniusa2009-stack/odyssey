// UNREAL_EDITOR_VERIFICATION_REQUIRED: not yet compiled with UnrealBuildTool 5.8.
// Settings (per-environment backend config), semantic id types and registry, string conversion, logging.
using System.IO;
using UnrealBuildTool;

public class OdysseyCore : ModuleRules
{
	public OdysseyCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "DeveloperSettings", "OdysseyAPI" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Json", "JsonUtilities" });
		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			// Play release bundles come out of UE unsigned; the upload key signs a copy afterwards
			// (no keystore password in any ini or generated Gradle file).
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "OdysseyPlaySigning_UPL.xml"));
			// Drops BILLING / CHECK_LICENSE (no purchases, no Play licensing) and keeps the game full screen
			// after the notification shade (see the file).
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "OdysseyAndroid_UPL.xml"));
		}
	}
}
