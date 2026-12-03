// UNREAL_EDITOR_VERIFICATION_REQUIRED: not yet compiled with UnrealBuildTool 5.8.
// Third-person character, camera, controller, game mode (spawn at the backend's semantic location).
using UnrealBuildTool;

public class OdysseyPlayer : ModuleRules
{
	public OdysseyPlayer(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "OdysseyCore", "OdysseyBackend", "OdysseyWorld", "OdysseyInteraction", "OdysseyUI", "OdysseyAccount", "OdysseyGameplay" });  // OdysseyGameplay: the character is an IOdysseyControllable; OdysseyAccount: avatar spec + settings preset in the public avatar component
		PrivateDependencyModuleNames.AddRange(new string[] { "UMG", "Json", "DeveloperSettings" });  // UMG: OdysseyGameMode creates the HUD widget; Json: Engineering slice automation test reads the map definition
	}
}
