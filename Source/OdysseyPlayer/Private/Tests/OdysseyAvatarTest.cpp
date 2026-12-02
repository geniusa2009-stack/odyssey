// Odyssey.Character.AvatarSpec — avatar choices round-trip with the identity schema, invalid
// values never reach the character, colours parse safely, the LOD policy, placeholder assets.
// Headless: UnrealEditor-Cmd ... -nullrhi -ExecCmds="Automation RunTests Odyssey.Character; Quit"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "OdysseyAvatarComponent.h"
#include "OdysseyAvatarTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAvatarSpecTest, "Odyssey.Character.AvatarSpec",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FOdysseyAvatarSpecTest::RunTest(const FString& Parameters)
{
	// Same 12 keys as the server's avatarSchema, in order.
	const TArray<FString> Expected = { TEXT("facePreset"), TEXT("hairStyle"), TEXT("hairColor"), TEXT("eyeColor"), TEXT("skinTone"),
		TEXT("suitColor"), TEXT("suitAccentColor"), TEXT("visorStyle"), TEXT("gloves"), TEXT("boots"), TEXT("missionPatch"), TEXT("backpackModule") };
	TestEqual(TEXT("avatar keys match the identity schema"), FOdysseyAvatarSpec::Keys(), Expected);

	TMap<FString, FString> In;
	In.Add(TEXT("suitColor"), TEXT("#112233"));
	In.Add(TEXT("facePreset"), TEXT("face 02 <script>"));  // rejected by the server rule -> default kept
	In.Add(TEXT("unknownKey"), TEXT("x"));
	In.Add(TEXT("hairStyle"), FString::ChrN(49, 'a'));     // too long -> default kept
	const FOdysseyAvatarSpec S = FOdysseyAvatarSpec::FromMap(In);
	TestEqual(TEXT("valid value applied"), S.SuitColor, FString(TEXT("#112233")));
	TestEqual(TEXT("invalid id ignored"), S.FacePreset, FOdysseyAvatarSpec().FacePreset);
	TestEqual(TEXT("over-long id ignored"), S.HairStyle, FOdysseyAvatarSpec().HairStyle);
	TestFalse(TEXT("unknown key not stored"), S.ToMap().Contains(TEXT("unknownKey")));

	const FOdysseyAvatarSpec Round = FOdysseyAvatarSpec::FromJson(S.ToJson());
	TestTrue(TEXT("json round trip"), Round.ToMap().OrderIndependentCompareEqual(S.ToMap()));

	const FLinearColor Fallback = FLinearColor::Red;
	const FLinearColor White = FOdysseyAvatarSpec::ParseColor(TEXT("#ffffff"), Fallback);
	TestTrue(TEXT("#ffffff -> white"), White.Equals(FLinearColor::White, 0.001f));
	TestTrue(TEXT("sRGB mid grey -> linear ~0.216"), FMath::IsNearlyEqual(FOdysseyAvatarSpec::ParseColor(TEXT("#808080"), Fallback).R, 0.2158f, 0.01f));
	TestEqual(TEXT("no # -> fallback"), FOdysseyAvatarSpec::ParseColor(TEXT("ffffff"), Fallback), Fallback);
	TestEqual(TEXT("short hex -> fallback"), FOdysseyAvatarSpec::ParseColor(TEXT("#fff"), Fallback), Fallback);
	TestEqual(TEXT("non-hex -> fallback"), FOdysseyAvatarSpec::ParseColor(TEXT("#gg0000"), Fallback), Fallback);
	TestEqual(TEXT("preset id -> fallback"), FOdysseyAvatarSpec::ParseColor(TEXT("face_01"), Fallback), Fallback);

	TestEqual(TEXT("Low -> LOD2 floor"), UOdysseyAvatarComponent::MinLodForPreset(EOdysseyQualityPreset::Low, true), 2);
	TestEqual(TEXT("Balanced -> LOD1 floor"), UOdysseyAvatarComponent::MinLodForPreset(EOdysseyQualityPreset::Balanced, true), 1);
	TestEqual(TEXT("High -> LOD0"), UOdysseyAvatarComponent::MinLodForPreset(EOdysseyQualityPreset::High, true), 0);
	TestEqual(TEXT("Auto on phone -> LOD1 floor"), UOdysseyAvatarComponent::MinLodForPreset(EOdysseyQualityPreset::Auto, true), 1);
	TestEqual(TEXT("Auto on desktop -> LOD0"), UOdysseyAvatarComponent::MinLodForPreset(EOdysseyQualityPreset::Auto, false), 0);

	TestTrue(TEXT("placeholder engine shapes + material resolved (cooked via CDO)"), GetDefault<UOdysseyAvatarComponent>()->HasPlaceholderAssets());
	return true;
}

#endif
