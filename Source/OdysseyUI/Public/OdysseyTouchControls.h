// On-screen touch controls for phones/tablets (shown only on touch platforms, or with -OdysseyTouch on
// desktop for testing). Painted natively in the ODYSSEY aerospace style: a floating movement stick on
// the left, drag-to-look on the right, and labelled context buttons. Owners (the space and station
// player controllers) configure the buttons and read the stick / look values; button presses and free
// taps are delivered through native delegates. Layout unit = screen height, so it is resolution- and
// DPI-independent; everything stays inside the safe area.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "OdysseyTouchControls.generated.h"

struct FOdysseyTouchButton
{
	FName Id;
	FString Label;
	FVector2f Anchor = FVector2f(1.f, 1.f);  // 0..1 of the safe area (1,1 = bottom right)
	FVector2f Offset = FVector2f::ZeroVector;  // button centre from the anchor, in screen heights
	float Radius = 0.07f;                      // in screen heights
	bool bPrimary = false;                     // ion-filled (main action)
	bool bVisible = true;
	bool bHold = false;                        // held control (throttle, brake): read IsButtonHeld, no OnPressed
};

DECLARE_DELEGATE_OneParam(FOdysseyTouchPressed, FName /*ButtonId*/);
// Free tap (not on a button / stick / look area). Position in local slate units; returns true if used.
DECLARE_DELEGATE_RetVal_TwoParams(bool, FOdysseyTouchTap, FVector2f /*Pos*/, FVector2f /*ScreenSize*/);

UCLASS()
class ODYSSEYUI_API UOdysseyTouchControls : public UUserWidget
{
	GENERATED_BODY()

public:
	// True on touch platforms (Android / iOS) or when -OdysseyTouch is on the command line.
	static bool ShouldUseTouch();

	void SetButtons(const TArray<FOdysseyTouchButton>& InButtons);
	void SetButtonVisible(FName Id, bool bVisible);
	void SetButtonLabel(FName Id, const FString& Label);
	void SetStickEnabled(bool bEnabled);
	void SetLookEnabled(bool bEnabled) { bLook = bEnabled; }
	// Right-hand floating stick (vehicle attitude) instead of drag-to-look on the right half.
	void SetRightStickEnabled(bool bEnabled);
	void SetStickLabels(const FString& Left, const FString& Right) { LeftLabel = Left; RightLabel = Right; }
	// Optional status chip (top centre) and context prompt (above the action buttons).
	void SetStatus(const FString& InStatus, const FString& InPrompt) { Status = InStatus; Prompt = InPrompt; }

	// Movement stick, x right / y forward, length 0..1.
	FVector2D GetMove() const { return Move; }
	// Right stick, x right / y up, length 0..1.
	FVector2D GetRightStick() const { return RightStick; }
	// Look delta accumulated since the last call (x yaw right, y pitch down), in controller input units.
	FVector2D ConsumeLook();
	// True while a finger rests on the button (hold buttons and ordinary ones).
	bool IsButtonHeld(FName Id) const;
	bool HasButton(FName Id) const;
	// Layout opacity / scale multipliers (Settings > Controls: touch opacity, layout scale).
	float LayoutOpacity = 1.f;

	// Test / automation injection (identical code path for the consumers).
	void InjectMove(const FVector2D& V) { Move = V.GetClampedToMaxSize(1.0); }
	void InjectRightStick(const FVector2D& V) { RightStick = V.GetClampedToMaxSize(1.0); }
	void InjectLook(const FVector2D& V) { LookAccum += V; }
	void InjectHeld(FName Id, bool bHeld);
	void InjectPress(FName Id) { OnPressed.ExecuteIfBound(Id); }

	FOdysseyTouchPressed OnPressed;
	FOdysseyTouchTap OnTap;

	float LookSensitivity = 0.11f;

	// Player settings (Settings > Controls / Accessibility), pushed by the owning controller.
	FVector2f LookScale = FVector2f(1.f, 1.f);
	bool bInvertY = false;
	float StickScale = 1.f;
	float StickOpacity = 1.f;
	float ButtonScale = 1.f;
	bool bHighContrast = false;

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnTouchStarted(const FGeometry& Geo, const FPointerEvent& Event) override;
	virtual FReply NativeOnTouchMoved(const FGeometry& Geo, const FPointerEvent& Event) override;
	virtual FReply NativeOnTouchEnded(const FGeometry& Geo, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geo, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geo, const FPointerEvent& Event) override;

private:
	enum class EKind : uint8 { Stick, Look, Button, Tap, RightStick };
	struct FFinger
	{
		EKind Kind = EKind::Tap;
		FVector2f Start = FVector2f::ZeroVector;
		FVector2f Last = FVector2f::ZeroVector;
		FName Button;
	};

	FReply Begin(uint32 Pointer, const FGeometry& Geo, const FPointerEvent& Event);
	FReply Update(uint32 Pointer, const FGeometry& Geo, const FPointerEvent& Event);
	FReply End(uint32 Pointer, const FGeometry& Geo, const FPointerEvent& Event);

	// Safe-area rectangle (local units) and layout unit.
	void Layout(const FVector2f& Size, FVector2f& OutMin, FVector2f& OutMax, float& OutS) const;
	FVector2f ButtonCentre(const FOdysseyTouchButton& B, const FVector2f& Min, const FVector2f& Max, float S) const;
	const FOdysseyTouchButton* HitButton(const FVector2f& P, const FVector2f& Size) const;
	bool InStickZone(const FVector2f& P, const FVector2f& Size) const;

	TArray<FOdysseyTouchButton> Buttons;
	TMap<uint32, FFinger> Fingers;
	FVector2D Move = FVector2D::ZeroVector;
	FVector2D LookAccum = FVector2D::ZeroVector;
	FVector2f StickCentre = FVector2f::ZeroVector;
	FVector2f StickKnob = FVector2f::ZeroVector;
	bool bStickActive = false;
	FVector2D RightStick = FVector2D::ZeroVector;
	FVector2f RightCentre = FVector2f::ZeroVector;
	FVector2f RightKnob = FVector2f::ZeroVector;
	bool bRightActive = false;
	bool bRightStick = false;
	TSet<FName> InjectedHeld;
	FString LeftLabel = TEXT("MOVE");
	FString RightLabel;
	FString Status;
	FString Prompt;
	bool bStick = false;
	bool bLook = false;
	mutable FVector2f LastSize = FVector2f(1920.f, 1080.f);
};
