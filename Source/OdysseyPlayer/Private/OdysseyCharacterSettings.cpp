#include "OdysseyCharacterSettings.h"

UOdysseyCharacterSettings::UOdysseyCharacterSettings()
{
	SlotColorKeys.Add(TEXT("Suit"), TEXT("suitColor"));
	SlotColorKeys.Add(TEXT("SuitAccent"), TEXT("suitAccentColor"));
	SlotColorKeys.Add(TEXT("Skin"), TEXT("skinTone"));
	SlotColorKeys.Add(TEXT("Hair"), TEXT("hairColor"));
	SlotColorKeys.Add(TEXT("Eyes"), TEXT("eyeColor"));
}
