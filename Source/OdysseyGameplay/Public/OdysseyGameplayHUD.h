// Gameplay HUD: adapts to whatever the player controls. It reads only live state — the possessed
// controllable's FOdysseyHUDData (simulation values), the input router (notices, control hints,
// active device), the camera manager (profile) and the sortie objective — and paints it natively
// (no UMG asset needed, safe on phones). Character: interaction prompt + objective. Vehicles:
// speed / altitude / vertical + horizontal speed / heading / attitude / throttle / fuel / power /
// authority, vehicle rows and warnings. A developer debug overlay (Odyssey.Gameplay.Debug 1, F3; not
// in Shipping) shows the router, provider and possession internals.
#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "OdysseyGameplayTypes.h"

#include "OdysseyGameplayHUD.generated.h"

UCLASS()
class ODYSSEYGAMEPLAY_API UOdysseyGameplayHUD : public UUserWidget
{
	GENERATED_BODY()

public:
	static bool IsDebugOverlayEnabled();

	// What was drawn last frame (tests check the HUD follows possession).
	EOdysseyControlContext GetShownContext() const { return ShownContext; }
	const FOdysseyHUDData& GetShownData() const { return Data; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FOdysseyHUDData Data;
	EOdysseyControlContext ShownContext = EOdysseyControlContext::None;
	FString CameraName;
	FString Notice;
	float NoticeAlpha = 0.f;
	FString Hint;
	FString Objective;
	TArray<FString> Debug;
	float Refresh = 0.f;
};
