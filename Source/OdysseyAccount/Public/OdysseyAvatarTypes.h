// Character Creator choices, mirroring the identity service's avatar schema
// (Services/identity/src/modules/players/players.validators.js: avatarSchema).
// Stored in the local save (FOdysseySaveData::Avatar) and, signed in, in the cloud profile.
#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

#include "OdysseyAvatarTypes.generated.h"

USTRUCT(BlueprintType)
struct ODYSSEYACCOUNT_API FOdysseyAvatarSpec
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString FacePreset = TEXT("face_01");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString HairStyle = TEXT("hair_01");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString HairColor = TEXT("#3b2a20");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString EyeColor = TEXT("#4a6378");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString SkinTone = TEXT("#c99a7a");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString SuitColor = TEXT("#e8edf2");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString SuitAccentColor = TEXT("#2f6fde");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString VisorStyle = TEXT("visor_clear");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString Gloves = TEXT("gloves_standard");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString Boots = TEXT("boots_standard");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString MissionPatch = TEXT("patch_odyssey");
	UPROPERTY(BlueprintReadWrite, Category = "Odyssey|Avatar") FString BackpackModule = TEXT("pack_standard");

	// Server keys (camelCase), in schema order.
	static const TArray<FString>& Keys();
	FString* Find(const FString& Key);
	const FString* Find(const FString& Key) const;

	// Unknown keys and values the server would reject are ignored (defaults kept).
	static FOdysseyAvatarSpec FromMap(const TMap<FString, FString>& Map);
	static FOdysseyAvatarSpec FromJson(const TSharedPtr<FJsonObject>& Object);
	TMap<FString, FString> ToMap() const;
	TSharedRef<FJsonObject> ToJson() const;

	// Same rule as the server: ^[A-Za-z0-9_.:#-]{1,48}$
	static bool IsValidId(const FString& Value);
	// "#rrggbb" / "#rrggbbaa" (sRGB) -> linear colour; anything else -> Fallback.
	static FLinearColor ParseColor(const FString& Hex, const FLinearColor& Fallback);
};
