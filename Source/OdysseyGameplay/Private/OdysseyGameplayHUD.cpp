#include "OdysseyGameplayHUD.h"
#include "OdysseySurfaceOperations.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "OdysseySpider.h"
#include "GameFramework/Character.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "OdysseyControllable.h"
#include "OdysseyInputRouter.h"
#include "OdysseyPlayerCameraManager.h"
#include "OdysseyPossessionManager.h"
#include "OdysseySortieSubsystem.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<int32> CVarGameplayDebug(TEXT("Odyssey.Gameplay.Debug"), 0,
		TEXT("1 = gameplay debug overlay (input router, providers, possession, camera). Developer builds only."));
#endif

	const FLinearColor Ion(0.29f, 0.72f, 1.f);
	const FLinearColor White(0.93f, 0.95f, 0.97f);
	const FLinearColor Graphite(0.035f, 0.045f, 0.06f);
	const FLinearColor Amber(1.f, 0.66f, 0.12f);
	const FLinearColor Red(1.f, 0.28f, 0.22f);
	const FLinearColor Green(0.35f, 0.95f, 0.55f);

	FLinearColor Al(FLinearColor C, float A) { C.A = A; return C; }

	FVector2f Measure(const FString& T, const FSlateFontInfo& F)
	{
		return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(T, F));
	}

	void Text(FSlateWindowElementList& Out, int32 L, const FGeometry& G, FVector2f Pos, const FString& T, const FSlateFontInfo& F, FLinearColor C)
	{
		FSlateDrawElement::MakeText(Out, L, G.ToPaintGeometry(Measure(T, F), FSlateLayoutTransform(Pos)), T, F, ESlateDrawEffect::None, C);
	}

	void Centred(FSlateWindowElementList& Out, int32 L, const FGeometry& G, FVector2f Centre, const FString& T, const FSlateFontInfo& F, FLinearColor C)
	{
		const FVector2f S = Measure(T, F);
		FSlateDrawElement::MakeText(Out, L, G.ToPaintGeometry(S, FSlateLayoutTransform(Centre - S * 0.5f)), T, F, ESlateDrawEffect::None, C);
	}

	void Panel(FSlateWindowElementList& Out, int32 L, const FGeometry& G, FVector2f Pos, FVector2f Size, float Alpha = 0.55f, FLinearColor Edge = Ion)
	{
		const FSlateRoundedBoxBrush B(Al(Graphite, Alpha), 6.f, Al(Edge, 0.45f), 1.f);
		FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), &B, ESlateDrawEffect::None, B.TintColor.GetSpecifiedColor());
	}

	void Bar(FSlateWindowElementList& Out, int32 L, const FGeometry& G, FVector2f Pos, FVector2f Size, float Fill, FLinearColor C)
	{
		const FSlateRoundedBoxBrush Back(Al(White, 0.12f), 2.f);
		const FSlateRoundedBoxBrush Front(C, 2.f);
		FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), &Back, ESlateDrawEffect::None, Back.TintColor.GetSpecifiedColor());
		FSlateDrawElement::MakeBox(Out, L + 1, G.ToPaintGeometry(FVector2f(Size.X * FMath::Clamp(Fill, 0.f, 1.f), Size.Y), FSlateLayoutTransform(Pos)), &Front, ESlateDrawEffect::None, Front.TintColor.GetSpecifiedColor());
	}

	FLinearColor AuthorityColor(EOdysseyControlAuthority A)
	{
		switch (A)
		{
		case EOdysseyControlAuthority::Autopilot: return Green;
		case EOdysseyControlAuthority::Cinematic: return Amber;
		case EOdysseyControlAuthority::Assisted: return Ion;
		case EOdysseyControlAuthority::Manual: return White;
		default: return Al(White, 0.6f);
		}
	}
}

bool UOdysseyGameplayHUD::IsDebugOverlayEnabled()
{
#if !UE_BUILD_SHIPPING
	return CVarGameplayDebug.GetValueOnGameThread() != 0;
#else
	return false;
#endif
}

void UOdysseyGameplayHUD::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);  // never steals touches / clicks
}

void UOdysseyGameplayHUD::NativeTick(const FGeometry& MyGeometry, float Dt)
{
	Super::NativeTick(MyGeometry, Dt);
	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}
	const IOdysseyControllable* C = Cast<IOdysseyControllable>(PC->GetPawn());
	Data = FOdysseyHUDData();
	if (C)
	{
		C->GetHUDData(Data);
		Data.Context = C->GetControlContext();
	}
	ShownContext = Data.Context;
	const AOdysseyPlayerCameraManager* Cam = Cast<AOdysseyPlayerCameraManager>(PC->PlayerCameraManager);
	CameraName = Cam && Cam->IsDriving() && Cam->GetActiveProfile() ? Cam->GetActiveProfile()->DisplayName.ToString() : FString();
	const UOdysseyInputRouter* R = PC->FindComponentByClass<UOdysseyInputRouter>();
	if (R && R->GetNoticeSecondsLeft() > 0.f)
	{
		Notice = R->GetNotice();
		NoticeAlpha = FMath::Clamp(R->GetNoticeSecondsLeft() * 2.f, 0.f, 1.f);
	}
	else
	{
		NoticeAlpha = 0.f;
	}
	Hint = R ? R->GetControlHint() : FString();
	const UOdysseySortieSubsystem* Sortie = GetWorld() ? GetWorld()->GetSubsystem<UOdysseySortieSubsystem>() : nullptr;
	Objective = Sortie ? Sortie->GetObjectiveText() : FString();

	Refresh -= Dt;
	if (IsDebugOverlayEnabled() && Refresh <= 0.f)
	{
		Refresh = 0.2f;  // the overlay text is rebuilt 5x per second, not every frame
		Debug.Reset();
		Debug.Add(FString::Printf(TEXT("ODYSSEY GAMEPLAY DEBUG   %.0f fps"), Dt > 0.f ? 1.f / Dt : 0.f));
		if (R)
		{
			const FOdysseyControlFrame& F = R->GetLastFrame();
			Debug.Add(FString::Printf(TEXT("context %s   mode %d -> %d   source %s   switches %d   actions %d"), *OdysseyGameplay::ContextName(R->GetContext()),
				(int32)R->GetRequestedMode(), (int32)R->GetEffectiveMode(), *OdysseyGameplay::SourceName(R->GetActiveSource()), R->GetContextSwitches(), R->GetDispatchedActions()));
			Debug.Add(FString::Printf(TEXT("move %.2f %.2f  look %.2f %.2f  fwd %.2f str %.2f thr %.2f p %.2f r %.2f y %.2f lift %.2f brk %.2f"),
				F.Move.X, F.Move.Y, F.Look.X, F.Look.Y, F.Axis(EOdysseyVehicleAxis::Forward), F.Axis(EOdysseyVehicleAxis::Steer), F.Axis(EOdysseyVehicleAxis::Throttle),
				F.Axis(EOdysseyVehicleAxis::Pitch), F.Axis(EOdysseyVehicleAxis::Roll), F.Axis(EOdysseyVehicleAxis::Yaw), F.Axis(EOdysseyVehicleAxis::Lift), F.Axis(EOdysseyVehicleAxis::Brake)));
			Debug.Append(R->DescribeProviders());
		}
		if (const UOdysseyPossessionManager* M = PC->FindComponentByClass<UOdysseyPossessionManager>())
		{
			Debug.Add(FString::Printf(TEXT("pawn %s  home %s  vehicle %d remote %d  transitions %d  recoveries %d"), *GetNameSafe(PC->GetPawn()),
				*GetNameSafe(M->GetHomeCharacter()), M->IsInVehicle() ? 1 : 0, M->IsRemote() ? 1 : 0, M->GetTransitionCount(), M->GetRecoveryCount()));
		}
		if (Cam)
		{
			Debug.Add(FString::Printf(TEXT("camera %s  driving %d  blending %d  failures %d"), *Cam->GetActiveProfileId().ToString(), Cam->IsDriving() ? 1 : 0, Cam->IsBlending() ? 1 : 0, Cam->GetFailureCount()));
		}
		Debug.Add(FString::Printf(TEXT("authority %s  power %s  contact %s"), *OdysseyGameplay::AuthorityName(Data.Authority), *OdysseyGameplay::PowerName(Data.Power), *OdysseyGameplay::ContactName(Data.Contact)));
	}
	else if (!IsDebugOverlayEnabled())
	{
		Debug.Reset();
	}
}

int32 UOdysseyGameplayHUD::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull,
	FSlateWindowElementList& Out, int32 L, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FVector2f Size = FVector2f(G.GetLocalSize());
	const float S = Size.Y;
	const float M = S * 0.035f;  // safe margin
	const FSlateFontInfo Small = FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(9.f, S * 0.017f));
	const FSlateFontInfo Body = FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(10.f, S * 0.021f));
	const FSlateFontInfo Big = FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(14.f, S * 0.036f));
	const FSlateFontInfo Mono = FCoreStyle::GetDefaultFontStyle("Mono", FMath::Max(9.f, S * 0.015f));
	const bool bVehicle = Data.Context != EOdysseyControlContext::None && Data.Context != EOdysseyControlContext::Character;

	if (auto* Ops=AOdysseySurfaceOperations::Get(this); Ops && Ops->bStarted)
	{
		if (Ops->HideInstruments) return L;
		if (Ops->bPanel)
		{
#include "SurfacePlot.inl"
			return L+10;
		}
		Text(Out,L+1,G,{M,S*.15f},Ops->bWatching?TEXT("TAB    /    RETURN TO COMMAND"):TEXT("TAB    /    SURFACE OPS"),Small,Ion);
		if(Ops->bWatching)
		{
			const auto& Subject=Ops->Fleet[Ops->Selected];
			const FString Caption=FString::Printf(TEXT("%s   ·   %.1f m/s     /     %s"),*Subject.Label,Subject.Pawn->GetSpeedMs(),*Ops->Objective());
			Panel(Out,L,G,{M,S*.852f},Measure(Caption,Body)+FVector2f(.045f,.037f)*S,.82f);
			Text(Out,L+2,G,{M+.02f*S,.867f*S},Caption,Body,White);
			return L+3;
		}
	}
	// objective (top right)
	if (!Objective.IsEmpty())
	{
		const FVector2f TS = Measure(Objective, Small);
		const FVector2f P(Size.X - M - TS.X - S * 0.02f, M + S * 0.13f);
		Panel(Out, L, G, P - FVector2f(S * 0.01f, S * 0.006f), TS + FVector2f(S * 0.02f, S * 0.012f), 0.5f);
		Text(Out, L + 1, G, P, Objective, Small, White);
	}
	// camera profile (top centre)
	if (!CameraName.IsEmpty() && bVehicle)
	{
		Centred(Out, L + 1, G, FVector2f(Size.X * 0.5f, M + S * 0.07f), FString::Printf(TEXT("CAM  %s"), *CameraName), Small, Al(White, 0.55f));
	}

	// The touchdown plot follows the four actual knuckles in chassis space.
	const auto* WalkerPawn = Cast<AOdysseySpider>(GetOwningPlayerPawn());
	if (const auto* Spider = WalkerPawn)
	{
		const auto* ViewManager = Cast<AOdysseyPlayerCameraManager>(GetOwningPlayer()->PlayerCameraManager);
		const FName Profile = ViewManager ? ViewManager->GetActiveProfileId() : NAME_None;
		const bool bCabin = Profile==TEXT("cockpit") || Profile==TEXT("wide");
		const FVector2f Origin = bCabin ? FVector2f(Size.X*.5f,S*.804f) : FVector2f(Size.X-M-.15f*S,.60f*S);
		Panel(Out,L,G,Origin-FVector2f(.125f,.085f)*S,FVector2f(.25f,.17f)*S,.78f);
		auto Plot=[&](const FVector& V){return Origin+FVector2f(V.Y,-V.X)*(S*.000157f);};
		auto Segment=[&](FVector2f StartPoint,FVector2f EndPoint,FLinearColor Color,float Weight)
		{
			TArray<FVector2f> Points{StartPoint,EndPoint};
			FSlateDrawElement::MakeLines(Out,L+2,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color,true,Weight*S);
		};
		Panel(Out,L+1,G,Origin-FVector2f(.019f,.027f)*S,FVector2f(.038f,.054f)*S,.8f);
		Segment(Origin,Origin-FVector2f(0,.021f)*S,Amber,.004f);
		for(int32 I=0;I<4;++I)
		{
			const auto& Leg=Spider->Limb(I);
			const FLinearColor Tint=Leg.bLimited?Red:Leg.bContact?Ion:Amber;
			const FVector2f Hub=Plot(Leg.Hub);
			const float Yaw=FMath::DegreesToRadians(Leg.Yaw);
			const FVector2f Tread=FVector2f(FMath::Sin(Yaw),-FMath::Cos(Yaw))*(.011f*S);
			Segment(Plot(FVector(I<2?119:-119,I%2?146:-146,45)),Plot(Leg.Knee),Tint,.003f);
			Segment(Plot(Leg.Knee),Hub,Tint,.003f);
			Segment(Hub-Tread,Hub+Tread,Tint,.009f);
			const FVector2f Position(Origin.X+(I%2?.070f:-.111f)*S,Hub.Y-.012f*S);
			Text(Out,L+3,G,Position,FString::Printf(TEXT("%.0f%%"),Leg.Load*100),Small,Tint);
			Segment(Position+FVector2f(0,.024f)*S,Position+FVector2f(.038f*Leg.Extension/252.f,.024f)*S,Tint,.002f);
		}
	}
	if (bVehicle)
	{
		// title + authority + power (top left)
		FVector2f P(M, M);
		Text(Out, L + 1, G, P, Data.Title.ToString(), Body, White);
		P.Y += S * 0.035f;
		const FString Mode = OdysseyGameplay::AuthorityName(Data.Authority);
		Text(Out, L + 1, G, P, Mode, Body, AuthorityColor(Data.Authority));
		Text(Out, L + 1, G, P + FVector2f(Measure(Mode, Body).X + S * 0.02f, 0.f),
			FString::Printf(TEXT("%s · %s"), *OdysseyGameplay::PowerName(Data.Power), *OdysseyGameplay::ContactName(Data.Contact)), Small, Al(White, 0.75f));

		// primary telemetry block (left)
		const FVector2f B(M, S * 0.30f);
		const FVector2f BS(S * 0.36f, S * (WalkerPawn ? .448f : .30f));
		Panel(Out, L, G, B, BS, WalkerPawn ? .77f : .55f);
		const bool bMetricSpeed = Data.Context == EOdysseyControlContext::Rover;
		const FString Spd = bMetricSpeed ? FString::Printf(TEXT("%.0f km/h"), Data.SpeedMs * 3.6) : FString::Printf(TEXT("%.1f m/s"), Data.SpeedMs);
		Text(Out, L + 1, G, B + FVector2f(S * 0.015f, S * 0.01f), Spd, Big, White);
		const FString Row1 = WalkerPawn ? FString::Printf(TEXT("BATT %.0f%%     BEARING %03.0f°"),Data.Fuel*100,Data.HeadingDeg) : FString::Printf(TEXT("ALT %.1f m   V/S %+.1f"), Data.AltitudeM, Data.VerticalSpeedMs);
		const FString Row2 = WalkerPawn ? FString::Printf(TEXT("SPEED %.2f m/s"),Data.HorizontalSpeedMs) : FString::Printf(TEXT("H/S %.1f   HDG %03.0f°"), Data.HorizontalSpeedMs, Data.HeadingDeg);
		Text(Out, L + 1, G, B + FVector2f(S * 0.015f, S * 0.07f), Row1, Small, White);
		Text(Out, L + 1, G, B + FVector2f(S * 0.015f, S * 0.10f), Row2, Small, White);
		Text(Out, L + 1, G, B + FVector2f(S * 0.015f, S * 0.14f), TEXT("THR"), Small, Al(White, 0.7f));
		Bar(Out, L + 1, G, B + FVector2f(S * 0.07f, S * 0.148f), FVector2f(BS.X - S * 0.09f, S * 0.012f), Data.Throttle, Ion);
		Text(Out, L + 1, G, B + FVector2f(S * 0.015f, S * 0.18f), Data.Context == EOdysseyControlContext::Rocket || Data.Context == EOdysseyControlContext::Aircraft ? TEXT("FUEL") : TEXT("BATT"), Small, Al(White, 0.7f));
		Bar(Out, L + 1, G, B + FVector2f(S * 0.07f, S * 0.188f), FVector2f(BS.X - S * 0.09f, S * 0.012f), Data.Fuel, Data.Fuel < 0.15f ? Amber : Green);

		if (WalkerPawn)
		{
			// Cross-track soundings relative to the floor under the cabin.
			const FVector2f Map = B + FVector2f(.034f,.404f)*S;
			const float Tangent = FMath::Tan(FMath::DegreesToRadians(WalkerPawn->Limb(0).Yaw));
			TArray<FVector2f> Path;
			for (int Row=0; Row<6; ++Row)
			{
				const float Distance = float(Row+1);
				const float Lateral = WalkerPawn->SteerMode()==AOdysseySpider::Steering::Crab
					? Distance*Tangent : .5f*Distance*Distance*Tangent/4.74f;
				Path.Add(Map + FVector2f(.116f+Lateral*.038f,-.030f*Row)*S);
				for (int J=0; J<5; ++J)
				{
					const float Rise = WalkerPawn->Sounding(Row,J);
					const FLinearColor Tile = Rise < -30 ? Red : Rise > 30 ? Amber : Ion;
					const float Intensity = FMath::Clamp(.23f + FMath::Abs(Rise)*.008f,.23f,.88f);
					const FVector2f Mid = Map + FVector2f(J*.058f,-Row*.030f)*S;
					TArray<FVector2f> Ends{Mid-FVector2f(.022f*S,0),Mid+FVector2f(.022f*S,0)};
					FSlateDrawElement::MakeLines(Out,L+1,G.ToPaintGeometry(),Ends,ESlateDrawEffect::None,Al(Tile,Intensity),false,S*.021f);
				}
			}
			FSlateDrawElement::MakeLines(Out,L+2,G.ToPaintGeometry(),Path,ESlateDrawEffect::None,White,true,S*.003f);
			Text(Out,L+2,G,B+FVector2f(.015f,.211f)*S,TEXT("TERRAIN    /    PROJECTED PATH"),Small,White);
			Text(Out,L+2,G,B+FVector2f(.293f,.24f)*S,TEXT("6 m"),Mono,White);
			Text(Out,L+2,G,B+FVector2f(.293f,.392f)*S,TEXT("1 m"),Mono,White);
		}

		// attitude indicator (aircraft / rocket / drone)
		if (Data.Context != EOdysseyControlContext::Rover)
		{
			const FVector2f C(B.X + BS.X * 0.5f, B.Y + BS.Y + S * 0.10f);
			const float R = S * 0.075f;
			const FSlateRoundedBoxBrush Ring(Al(Graphite, 0.45f), R, Al(White, 0.5f), 1.f);
			FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(FVector2f(R * 2.f, R * 2.f), FSlateLayoutTransform(C - FVector2f(R, R))), &Ring, ESlateDrawEffect::None, Ring.TintColor.GetSpecifiedColor());
			const float Roll = FMath::DegreesToRadians(Data.Attitude.Roll);
			const float PitchOff = FMath::Clamp((float)Data.Attitude.Pitch / 45.f, -1.f, 1.f) * R * 0.8f;
			const FVector2f Dir(FMath::Cos(Roll), FMath::Sin(Roll));
			const FVector2f Mid = C + FVector2f(-Dir.Y, Dir.X) * PitchOff;
			TArray<FVector2f> Horizon = {Mid - Dir * R * 0.9f, Mid + Dir * R * 0.9f};
			FSlateDrawElement::MakeLines(Out, L + 1, G.ToPaintGeometry(), Horizon, ESlateDrawEffect::None, Ion, true, 2.f);
			TArray<FVector2f> Wings = {C - FVector2f(R * 0.4f, 0), C - FVector2f(R * 0.12f, 0), C + FVector2f(0, R * 0.08f), C + FVector2f(R * 0.12f, 0), C + FVector2f(R * 0.4f, 0)};
			FSlateDrawElement::MakeLines(Out, L + 2, G.ToPaintGeometry(), Wings, ESlateDrawEffect::None, Amber, true, 2.f);
		}

		// vehicle rows (right)
		// The panel is as wide as its longest line (rocket rows such as "MAIN ENGINE BURNING" ran past a
		// fixed width on a phone), at least 0.42 S.
		float RW = S * 0.42f;
		for (const FString& Line : Data.Lines)
		{
			RW = FMath::Max(RW, Measure(Line, Small).X + S * 0.02f);
		}
		FVector2f RP(Size.X - M - RW, S * 0.30f);
		if (Data.Lines.Num() > 0)
		{
			Panel(Out, L, G, RP - FVector2f(S * 0.01f, S * 0.01f), FVector2f(RW, S * 0.028f * Data.Lines.Num() + S * 0.02f), WalkerPawn ? .77f : .55f);
			for (const FString& Line : Data.Lines)
			{
				Text(Out, L + 1, G, RP, Line, Small, White);
				RP.Y += S * 0.028f;
			}
		}
	}

	// warnings (top centre, under the camera line)
	float WY = M + S * 0.11f;
	for (const FString& W : Data.Warnings)
	{
		const bool bRed = W.Contains(TEXT("STALL")) || W.Contains(TEXT("DISABLED")) || W.Contains(TEXT("PULL UP")) || W.Contains(TEXT("SINK"));
		const FVector2f TS = Measure(W, Body);
		Panel(Out, L, G, FVector2f(Size.X * 0.5f - TS.X * 0.5f - S * 0.015f, WY - S * 0.006f), TS + FVector2f(S * 0.03f, S * 0.012f), 0.7f, bRed ? Red : Amber);
		Centred(Out, L + 1, G, FVector2f(Size.X * 0.5f, WY + TS.Y * 0.5f), W, Body, bRed ? Red : Amber);
		WY += TS.Y + S * 0.02f;
	}

	// interaction prompt / notice / hint (bottom centre)
	if (!Data.Prompt.IsEmpty())
	{
		Centred(Out, L + 1, G, FVector2f(Size.X * 0.5f, Size.Y * 0.70f), Data.Prompt, Body, White);
	}
	if (NoticeAlpha > 0.f && !Notice.IsEmpty())
	{
		const FVector2f TS = Measure(Notice, Body);
		const FVector2f C(Size.X * 0.5f, Size.Y * 0.62f);
		Panel(Out, L, G, C - TS * 0.5f - FVector2f(S * 0.015f, S * 0.008f), TS + FVector2f(S * 0.03f, S * 0.016f), 0.7f * NoticeAlpha);
		Centred(Out, L + 1, G, C, Notice, Body, Al(White, NoticeAlpha));
	}
	if (!Hint.IsEmpty())
	{
		Centred(Out, L + 1, G, FVector2f(Size.X * 0.5f, Size.Y - M - S * 0.01f), Hint, Small, Al(White, 0.5f));
	}

	// developer overlay
	if (Debug.Num() > 0)
	{
		const float LH = S * 0.022f;
		const FVector2f P(M, Size.Y - M - LH * (Debug.Num() + 1) - S * 0.03f);
		Panel(Out, L + 2, G, P - FVector2f(S * 0.01f, S * 0.01f), FVector2f(Size.X * 0.62f, LH * Debug.Num() + S * 0.02f), 0.75f, Amber);
		for (int32 i = 0; i < Debug.Num(); ++i)
		{
			Text(Out, L + 3, G, P + FVector2f(0.f, LH * i), Debug[i], Mono, i == 0 ? Amber : White);
		}
	}
	return Super::NativePaint(Args, G, Cull, Out, L + 4, Style, bParentEnabled);
}
