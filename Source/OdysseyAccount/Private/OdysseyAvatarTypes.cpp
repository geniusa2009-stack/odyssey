#include "OdysseyAvatarTypes.h"

namespace
{
	struct FKeyField { const TCHAR* Key; FString FOdysseyAvatarSpec::* Member; };
	const FKeyField GFields[] = {
		{ TEXT("facePreset"), &FOdysseyAvatarSpec::FacePreset },
		{ TEXT("hairStyle"), &FOdysseyAvatarSpec::HairStyle },
		{ TEXT("hairColor"), &FOdysseyAvatarSpec::HairColor },
		{ TEXT("eyeColor"), &FOdysseyAvatarSpec::EyeColor },
		{ TEXT("skinTone"), &FOdysseyAvatarSpec::SkinTone },
		{ TEXT("suitColor"), &FOdysseyAvatarSpec::SuitColor },
		{ TEXT("suitAccentColor"), &FOdysseyAvatarSpec::SuitAccentColor },
		{ TEXT("visorStyle"), &FOdysseyAvatarSpec::VisorStyle },
		{ TEXT("gloves"), &FOdysseyAvatarSpec::Gloves },
		{ TEXT("boots"), &FOdysseyAvatarSpec::Boots },
		{ TEXT("missionPatch"), &FOdysseyAvatarSpec::MissionPatch },
		{ TEXT("backpackModule"), &FOdysseyAvatarSpec::BackpackModule },
	};
}

const TArray<FString>& FOdysseyAvatarSpec::Keys()
{
	static const TArray<FString> K = []
	{
		TArray<FString> Out;
		for (const FKeyField& F : GFields) Out.Add(F.Key);
		return Out;
	}();
	return K;
}

FString* FOdysseyAvatarSpec::Find(const FString& Key)
{
	for (const FKeyField& F : GFields)
	{
		if (Key.Equals(F.Key, ESearchCase::CaseSensitive)) return &(this->*F.Member);
	}
	return nullptr;
}

const FString* FOdysseyAvatarSpec::Find(const FString& Key) const
{
	return const_cast<FOdysseyAvatarSpec*>(this)->Find(Key);
}

bool FOdysseyAvatarSpec::IsValidId(const FString& Value)
{
	const FString V = Value.TrimStartAndEnd();
	if (V.IsEmpty() || V.Len() > 48) return false;
	for (const TCHAR C : V)
	{
		const bool bOk = (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9')
			|| C == '_' || C == '.' || C == ':' || C == '#' || C == '-';
		if (!bOk) return false;
	}
	return true;
}

FOdysseyAvatarSpec FOdysseyAvatarSpec::FromMap(const TMap<FString, FString>& Map)
{
	FOdysseyAvatarSpec S;
	for (const TPair<FString, FString>& P : Map)
	{
		if (FString* Field = S.Find(P.Key))
		{
			if (IsValidId(P.Value)) *Field = P.Value.TrimStartAndEnd();
		}
	}
	return S;
}

FOdysseyAvatarSpec FOdysseyAvatarSpec::FromJson(const TSharedPtr<FJsonObject>& Object)
{
	TMap<FString, FString> Map;
	if (Object.IsValid())
	{
		for (const FKeyField& F : GFields)
		{
			FString V;
			if (Object->TryGetStringField(F.Key, V)) Map.Add(F.Key, V);
		}
	}
	return FromMap(Map);
}

TMap<FString, FString> FOdysseyAvatarSpec::ToMap() const
{
	TMap<FString, FString> Out;
	for (const FKeyField& F : GFields) Out.Add(F.Key, this->*F.Member);
	return Out;
}

TSharedRef<FJsonObject> FOdysseyAvatarSpec::ToJson() const
{
	TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	for (const FKeyField& F : GFields) O->SetStringField(F.Key, this->*F.Member);
	return O;
}

FLinearColor FOdysseyAvatarSpec::ParseColor(const FString& Hex, const FLinearColor& Fallback)
{
	FString H = Hex.TrimStartAndEnd();
	if (!H.StartsWith(TEXT("#"))) return Fallback;
	H.RightChopInline(1);
	if (H.Len() != 6 && H.Len() != 8) return Fallback;
	for (const TCHAR C : H)
	{
		if (!FChar::IsHexDigit(C)) return Fallback;
	}
	return FLinearColor(FColor::FromHex(H));
}
