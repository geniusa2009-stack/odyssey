// ODYSSEY account client: sign-in / guest, session refresh, secure token storage, player profile,
// local + cloud saves (conflict-safe) and the native account UI. Talks to Services/identity.
using System.IO;
using UnrealBuildTool;

public class OdysseyAccount : ModuleRules
{
	public OdysseyAccount(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "DeveloperSettings", "UMG" });
		PrivateDependencyModuleNames.AddRange(new string[] { "HTTP", "Json", "Slate", "SlateCore", "InputCore" });

		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			// JNI bridge to the Android Keystore-backed token store added by OdysseyAccount_UPL.xml
			PrivateDependencyModuleNames.Add("Launch");
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "OdysseyAccount_UPL.xml"));
		}
	}
}
