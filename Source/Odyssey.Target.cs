// UNREAL_EDITOR_VERIFICATION_REQUIRED: not yet compiled with UnrealBuildTool 5.8.
using UnrealBuildTool;

public class OdysseyTarget : TargetRules
{
	public OdysseyTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] {
			"OdysseyCore", "OdysseyBackend", "OdysseyRealtime", "OdysseyWorld",
			"OdysseyInteraction", "OdysseyPlayer", "OdysseyUI", "OdysseyDebug", "OdysseySpace", "OdysseyAccount", "OdysseyGameplay" });
	}
}
