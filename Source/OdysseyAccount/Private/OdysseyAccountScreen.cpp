#include "OdysseyAccountScreen.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "OdysseyAccountSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "OdysseyAccountScreen"

namespace OdysseyUI
{
	const FLinearColor Navy(0.010f, 0.018f, 0.038f, 0.90f);
	const FLinearColor Graphite(0.035f, 0.045f, 0.060f, 0.97f);
	const FLinearColor FieldFill(0.020f, 0.028f, 0.040f, 1.f);
	const FLinearColor White(0.93f, 0.95f, 0.97f, 1.f);
	const FLinearColor Silver(0.72f, 0.76f, 0.81f, 1.f);
	const FLinearColor Muted(0.56f, 0.62f, 0.69f, 1.f);
	const FLinearColor Ion(0.29f, 0.72f, 1.00f, 1.f);
	const FLinearColor Danger(1.00f, 0.43f, 0.37f, 1.f);

	FSlateFontInfo Font(const char* Style, int32 Size) { return FCoreStyle::GetDefaultFontStyle(Style, Size); }

	const FSlateBrush* Brush(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f)
	{
		// Brushes must outlive the widgets: interned for the process lifetime.
		static TArray<TUniquePtr<FSlateRoundedBoxBrush>> Store;
		Store.Add(MakeUnique<FSlateRoundedBoxBrush>(Fill, Radius, Outline, OutlineWidth));
		return Store.Last().Get();
	}

	const FButtonStyle& ButtonStyle(int32 Kind)  // 0 primary, 1 secondary, 2 danger, 3 tab/ghost
	{
		static FButtonStyle Styles[4];
		static bool bInit = false;
		if (!bInit)
		{
			bInit = true;
			const FLinearColor Fill[4] = {Ion, FLinearColor(0.07f, 0.09f, 0.12f, 1.f), FLinearColor(0.30f, 0.07f, 0.06f, 1.f), FLinearColor(0.f, 0.f, 0.f, 0.f)};
			const FLinearColor Edge[4] = {White, Silver, Danger, FLinearColor(1.f, 1.f, 1.f, 0.25f)};
			for (int32 i = 0; i < 4; ++i)
			{
				FButtonStyle S = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
				S.SetNormal(*Brush(Fill[i], 10.f, Edge[i] * FLinearColor(1, 1, 1, 0.55f), 1.f));
				S.SetHovered(*Brush(Fill[i] * FLinearColor(1.12f, 1.12f, 1.12f, 1.f), 10.f, Edge[i], 1.5f));
				S.SetPressed(*Brush(Fill[i] * FLinearColor(0.85f, 0.85f, 0.85f, 1.f), 10.f, Ion, 2.f));
				S.SetDisabled(*Brush(Fill[i] * FLinearColor(1, 1, 1, 0.35f), 10.f, Edge[i] * FLinearColor(1, 1, 1, 0.2f), 1.f));
				S.SetNormalPadding(FMargin(16, 10)).SetPressedPadding(FMargin(16, 11, 16, 9));
				Styles[i] = S;
			}
		}
		return Styles[Kind];
	}

	const FEditableTextBoxStyle& TextBoxStyle()
	{
		static FEditableTextBoxStyle S = []()
		{
			FEditableTextBoxStyle T = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
			T.SetBackgroundImageNormal(*Brush(FieldFill, 8.f, Silver * FLinearColor(1, 1, 1, 0.35f), 1.f));
			T.SetBackgroundImageHovered(*Brush(FieldFill, 8.f, Silver * FLinearColor(1, 1, 1, 0.6f), 1.f));
			T.SetBackgroundImageFocused(*Brush(FieldFill, 8.f, Ion, 2.f));
			T.SetBackgroundImageReadOnly(*Brush(FieldFill, 8.f, Muted, 1.f));
			T.SetForegroundColor(FSlateColor(White));
			T.SetFocusedForegroundColor(FSlateColor(White));
			T.SetPadding(FMargin(14, 12));
			return T;
		}();
		return S;
	}

	TSharedRef<SWidget> Title(const FText& Text, int32 Size = 30)
	{
		return SNew(STextBlock).Text(Text).Font(Font("Bold", Size)).ColorAndOpacity(White);
	}

	TSharedRef<SWidget> Body(const FText& Text, const FLinearColor& Color = Muted, int32 Size = 15)
	{
		return SNew(STextBlock).Text(Text).Font(Font("Regular", Size)).ColorAndOpacity(Color).AutoWrapText(true);
	}

	TSharedRef<SWidget> Button(const FText& Text, TFunction<void()> OnClick, int32 Kind = 1, TAttribute<bool> Enabled = true)
	{
		return SNew(SBox).MinDesiredHeight(56.f)
			[
				SNew(SButton)
				.ButtonStyle(&ButtonStyle(Kind))
				.HAlign(HAlign_Center).VAlign(VAlign_Center)
				.IsEnabled(Enabled)
				.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
				[
					SNew(STextBlock).Text(Text).Font(Font("Bold", 17))
					.ColorAndOpacity(Kind == 0 ? FLinearColor(0.02f, 0.03f, 0.05f, 1.f) : White)
				]
			];
	}

	TSharedRef<SWidget> Field(const FText& Label, TSharedPtr<SEditableTextBox>& Out, bool bPassword, const FText& Hint)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 6)
			[
				SNew(STextBlock).Text(Label).Font(Font("Bold", 13)).ColorAndOpacity(Silver)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SAssignNew(Out, SEditableTextBox)
				.Style(&TextBoxStyle())
				.Font(Font("Regular", 17))
				.IsPassword(bPassword)
				.HintText(Hint)
				.SelectAllTextWhenFocused(false)
			];
	}

	// A centred panel that scrolls on small screens / with the on-screen keyboard up.
	TSharedRef<SWidget> Panel(TSharedRef<SWidget> Content, float MaxWidth = 560.f)
	{
		return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(16)
			[
				SNew(SBox).MaxDesiredWidth(MaxWidth)
				[
					SNew(SBorder)
					.BorderImage(Brush(Graphite, 16.f, Ion * FLinearColor(1, 1, 1, 0.35f), 1.f))
					.Padding(FMargin(32, 28))
					[
						SNew(SScrollBox) + SScrollBox::Slot()[Content]
					]
				]
			];
	}

	FText When(const FDateTime& T)
	{
		return T.GetTicks() == 0 ? LOCTEXT("Never", "unknown time") : FText::AsDateTime(T, EDateTimeStyle::Medium, EDateTimeStyle::Short);
	}
}

using namespace OdysseyUI;

// ================================================================ lifecycle
void UOdysseyAccountScreen::NativeConstruct()
{
	Super::NativeConstruct();
	if (UOdysseySaveSubsystem* Saves = UOdysseySaveSubsystem::Get(this))
	{
		Saves->OnConflict.AddDynamic(this, &UOdysseyAccountScreen::HandleConflict);
	}
}

void UOdysseyAccountScreen::NativeDestruct()
{
	if (UOdysseySaveSubsystem* Saves = UOdysseySaveSubsystem::Get(this))
	{
		Saves->OnConflict.RemoveDynamic(this, &UOdysseyAccountScreen::HandleConflict);
	}
	Super::NativeDestruct();
}

void UOdysseyAccountScreen::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Switcher.Reset();
	SettingsTabs.Reset();
	SignInEmail.Reset(); SignInPassword.Reset();
	CreateName.Reset(); CreateEmail.Reset(); CreatePassword.Reset(); CreateConfirm.Reset();
	DeletePassword.Reset(); DeleteConfirmWord.Reset();
}

TSharedRef<SWidget> UOdysseyAccountScreen::RebuildWidget()
{
	return SNew(SBorder)
		.BorderImage(Brush(Navy, 0.f))
		.Padding(0)
		[
			SAssignNew(Switcher, SWidgetSwitcher)
			.WidgetIndex(static_cast<int32>(Page))
			+ SWidgetSwitcher::Slot()[BuildWelcome()]
			+ SWidgetSwitcher::Slot()[BuildSignIn()]
			+ SWidgetSwitcher::Slot()[BuildCreate()]
			+ SWidgetSwitcher::Slot()[BuildLink()]
			+ SWidgetSwitcher::Slot()[BuildAccount()]
			+ SWidgetSwitcher::Slot()[BuildDelete()]
			+ SWidgetSwitcher::Slot()[BuildConflict()]
			+ SWidgetSwitcher::Slot()[BuildSettings()]
		];
}

void UOdysseyAccountScreen::ShowPage(EOdysseyAccountPage InPage)
{
	Page = InPage;
	ErrorText = FText::GetEmpty();
	if (Switcher.IsValid()) Switcher->SetActiveWidgetIndex(static_cast<int32>(Page));
}

void UOdysseyAccountScreen::Close()
{
	ErrorText = FText::GetEmpty();
	OnClosed.Broadcast();
}

void UOdysseyAccountScreen::HandleConflict(const FOdysseySaveConflict& InConflict)
{
	ShowConflict(InConflict);
}

void UOdysseyAccountScreen::ShowConflict(const FOdysseySaveConflict& InConflict)
{
	Conflict = InConflict;
	ShowPage(EOdysseyAccountPage::Conflict);
}

// ================================================================ pages
TSharedRef<SWidget> UOdysseyAccountScreen::BuildWelcome()
{
	return Panel(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(LOCTEXT("Brand", "O D Y S S E Y")).Font(Font("Bold", 14)).ColorAndOpacity(Ion)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 6)[Title(LOCTEXT("Welcome", "Welcome, Commander"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 22)[Body(LOCTEXT("WelcomeBody", "Play straight away as a guest, or sign in to keep your character and progress safe across devices."))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("Guest", "CONTINUE AS GUEST"), [this]()
			{
				if (UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this)) A->ContinueAsGuest();
				Close();
			}, 0)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("SignIn", "SIGN IN"), [this]() { ShowPage(EOdysseyAccountPage::SignIn); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("Create", "CREATE ACCOUNT"), [this]() { ShowPage(EOdysseyAccountPage::CreateAccount); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)[SNew(STextBlock)
			.Text_Lambda([this]() { return InfoText.IsEmpty() ? LOCTEXT("GuestNote", "Guest progress stays on this device. You can create an account later.") : FText::Format(LOCTEXT("InfoFmt", "ℹ  {0}"), InfoText); })
			.Font(Font("Regular", 13)).ColorAndOpacity(Muted).AutoWrapText(true)]);
}

TSharedRef<SWidget> UOdysseyAccountScreen::BuildSignIn()
{
	return Panel(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Title(LOCTEXT("SignInTitle", "Sign in"))]
		+ SVerticalBox::Slot().AutoHeight()[Field(LOCTEXT("Email", "E-MAIL"), SignInEmail, false, LOCTEXT("EmailHint", "you@example.com"))]
		+ SVerticalBox::Slot().AutoHeight()[Field(LOCTEXT("Password", "PASSWORD"), SignInPassword, true, FText::GetEmpty())]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10)[SNew(STextBlock)
			.Text_Lambda([this]() { return ErrorText.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("ErrFmt", "⚠  {0}"), ErrorText); })
			.Font(Font("Bold", 14)).ColorAndOpacity(Danger).AutoWrapText(true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("SignInGo", "SIGN IN"), [this]() { DoSignIn(); }, 0)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("Back", "BACK"), [this]() { ShowPage(EOdysseyAccountPage::Welcome); }, 3)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[Button(LOCTEXT("Forgot", "FORGOT PASSWORD?"), [this]()
			{
				// Architecture placeholder: reset needs an e-mail delivery service (see Docs/GooglePlay/PRODUCTION_FOUNDATION.md).
				SetError(LOCTEXT("ForgotInfo", "Password reset is not available yet. You can still play as a guest, or delete the account from the web page and create a new one."));
			}, 3)]);
}

FText UOdysseyAccountScreen::CreateRequirements() const
{
	const FString Pw = CreatePassword.IsValid() ? CreatePassword->GetText().ToString() : FString();
	const FString Confirm = CreateConfirm.IsValid() ? CreateConfirm->GetText().ToString() : FString();
	const FString Name = CreateName.IsValid() ? CreateName->GetText().ToString().TrimStartAndEnd() : FString();
	auto Mark = [](bool bOk) { return bOk ? TEXT("✓") : TEXT("○"); };
	return FText::FromString(FString::Printf(TEXT("%s  Callsign: 2-32 characters\n%s  Password: at least 8 characters\n%s  Passwords match"),
		Mark(Name.Len() >= 2 && Name.Len() <= 32), Mark(Pw.Len() >= 8 && Pw.Len() <= 128), Mark(!Pw.IsEmpty() && Pw == Confirm)));
}

bool UOdysseyAccountScreen::CreateInputValid() const
{
	if (!CreatePassword.IsValid()) return false;
	const FString Pw = CreatePassword->GetText().ToString();
	const FString Name = CreateName->GetText().ToString().TrimStartAndEnd();
	const FString Email = CreateEmail->GetText().ToString().TrimStartAndEnd();
	return Name.Len() >= 2 && Name.Len() <= 32 && Email.Contains(TEXT("@")) && Email.Contains(TEXT("."))
		&& Pw.Len() >= 8 && Pw.Len() <= 128 && Pw == CreateConfirm->GetText().ToString();
}

TSharedRef<SWidget> UOdysseyAccountScreen::BuildCreate()
{
	return Panel(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Title(LOCTEXT("CreateTitle", "Create account"))]
		+ SVerticalBox::Slot().AutoHeight()[Field(LOCTEXT("Callsign", "CALLSIGN (DISPLAY NAME)"), CreateName, false, LOCTEXT("CallsignHint", "e.g. Vega"))]
		+ SVerticalBox::Slot().AutoHeight()[Field(LOCTEXT("Email2", "E-MAIL"), CreateEmail, false, LOCTEXT("EmailHint2", "you@example.com"))]
		+ SVerticalBox::Slot().AutoHeight()[Field(LOCTEXT("Password2", "PASSWORD"), CreatePassword, true, FText::GetEmpty())]
		+ SVerticalBox::Slot().AutoHeight()[Field(LOCTEXT("Confirm", "CONFIRM PASSWORD"), CreateConfirm, true, FText::GetEmpty())]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 4)[SNew(STextBlock).Text_Lambda([this]() { return CreateRequirements(); }).Font(Font("Regular", 14)).ColorAndOpacity(Silver)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(STextBlock)
			.Text_Lambda([this]() { return ErrorText.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("ErrFmt2", "⚠  {0}"), ErrorText); })
			.Font(Font("Bold", 14)).ColorAndOpacity(Danger).AutoWrapText(true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("CreateGo", "CREATE ACCOUNT"), [this]() { DoCreate(); }, 0,
			TAttribute<bool>::CreateLambda([this]() { return CreateInputValid(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("Back2", "BACK"), [this]() { ShowPage(EOdysseyAccountPage::Welcome); }, 3)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[Body(LOCTEXT("CreateNote", "We store your e-mail, callsign and a secure hash of your password, plus your game progress. Delete it anytime in Settings → Account."), Muted, 13)]);
}

FText UOdysseyAccountScreen::LinkText() const
{
	const UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this);
	switch (A ? A->GetLinkPhase() : EOdysseyLinkPhase::Idle)
	{
	case EOdysseyLinkPhase::WakingServer: return LOCTEXT("Waking", "Establishing secure link…\nMission Control is waking up; this can take up to a minute.");
	case EOdysseyLinkPhase::Offline: return ErrorText.IsEmpty() ? LOCTEXT("Offline", "Secure link unavailable.") : ErrorText;
	default: return bBusy ? LOCTEXT("Connecting", "Connecting to Mission Control…") : ErrorText;
	}
}

TSharedRef<SWidget> UOdysseyAccountScreen::BuildLink()
{
	auto IsOffline = [this]()
	{
		const UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this);
		return !bBusy && A && A->GetLinkPhase() == EOdysseyLinkPhase::Offline;
	};
	return Panel(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(LOCTEXT("Link", "SECURE LINK")).Font(Font("Bold", 14)).ColorAndOpacity(Ion)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 18)[SNew(SBox).HAlign(HAlign_Left)
			[SNew(SCircularThrobber).Radius(18.f).Visibility_Lambda([this]() { return bBusy ? EVisibility::Visible : EVisibility::Collapsed; })]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 18)[SNew(STextBlock).Text_Lambda([this]() { return LinkText(); }).Font(Font("Regular", 17)).ColorAndOpacity(White).AutoWrapText(true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(SBox).Visibility_Lambda([IsOffline]() { return IsOffline() ? EVisibility::Visible : EVisibility::Collapsed; })
			[Button(LOCTEXT("Retry", "RETRY"), [this]() { if (RetryAction) RetryAction(); }, 0)]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(SBox).Visibility_Lambda([IsOffline]() { return IsOffline() ? EVisibility::Visible : EVisibility::Collapsed; })
			[Button(LOCTEXT("PlayGuest", "PLAY AS GUEST FOR NOW"), [this]()
			{
				if (UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this)) A->ContinueAsGuest();
				Close();
			})]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(SBox).Visibility_Lambda([this]() { return bBusy ? EVisibility::Collapsed : EVisibility::Visible; })
			[Button(LOCTEXT("Back3", "BACK"), [this]() { ShowPage(ReturnPage); }, 3)]]);
}

void UOdysseyAccountScreen::DoSignIn()
{
	UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this);
	const FString Email = SignInEmail->GetText().ToString().TrimStartAndEnd();
	const FString Pw = SignInPassword->GetText().ToString();
	if (!A || Email.IsEmpty() || Pw.IsEmpty())
	{
		SetError(LOCTEXT("NeedBoth", "Enter your e-mail and password."));
		return;
	}
	bBusy = true;
	ReturnPage = EOdysseyAccountPage::SignIn;
	RetryAction = [this]() { DoSignIn(); };
	ShowPage(EOdysseyAccountPage::Link);
	A->SignIn(Email, Pw, FOdysseyAccountDone::CreateWeakLambda(this, [this](const FOdysseyAccountResult& R)
	{
		bBusy = false;
		if (R.bOk)
		{
			SignInPassword->SetText(FText::GetEmpty());
			Close();
		}
		else if (R.Error == EOdysseyAccountError::Offline || R.Error == EOdysseyAccountError::Server)
		{
			SetError(R.Message);  // stays on the link page with Retry / Play as guest
		}
		else
		{
			ShowPage(EOdysseyAccountPage::SignIn);
			SetError(R.Message);
		}
	}));
}

void UOdysseyAccountScreen::DoCreate()
{
	UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this);
	if (!A || !CreateInputValid()) return;
	bBusy = true;
	ReturnPage = EOdysseyAccountPage::CreateAccount;
	RetryAction = [this]() { DoCreate(); };
	ShowPage(EOdysseyAccountPage::Link);
	A->Register(CreateEmail->GetText().ToString(), CreatePassword->GetText().ToString(), CreateName->GetText().ToString(),
		FOdysseyAccountDone::CreateWeakLambda(this, [this](const FOdysseyAccountResult& R)
		{
			bBusy = false;
			if (R.bOk)
			{
				CreatePassword->SetText(FText::GetEmpty());
				CreateConfirm->SetText(FText::GetEmpty());
				Close();
			}
			else if (R.Error == EOdysseyAccountError::Offline || R.Error == EOdysseyAccountError::Server)
			{
				SetError(R.Message);
			}
			else
			{
				ShowPage(EOdysseyAccountPage::CreateAccount);
				SetError(R.Message);
			}
		}));
}

TSharedRef<SWidget> UOdysseyAccountScreen::BuildAccount()
{
	auto Signed = [this]() { const UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this); return A && A->IsSignedIn(); };
	auto Vis = [](bool b) { return b ? EVisibility::Visible : EVisibility::Collapsed; };
	auto Row = [](const FText& Label, TAttribute<FText> Value)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.42f)[SNew(STextBlock).Text(Label).Font(Font("Bold", 13)).ColorAndOpacity(Silver)]
			+ SHorizontalBox::Slot().FillWidth(0.58f)[SNew(STextBlock).Text(Value).Font(Font("Regular", 16)).ColorAndOpacity(White)];
	};
	return Panel(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Title(LOCTEXT("AccountTitle", "Account"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 4)[Row(LOCTEXT("AccEmail", "E-MAIL"), TAttribute<FText>::CreateLambda([this]()
			{ const UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this); return A && A->IsSignedIn() ? FText::FromString(A->GetUser().Email) : LOCTEXT("GuestDash", "—"); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)[Row(LOCTEXT("AccName", "CALLSIGN"), TAttribute<FText>::CreateLambda([this]()
			{ const UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this); return A && A->IsSignedIn() ? FText::FromString(A->GetUser().DisplayName) : LOCTEXT("GuestName", "Guest"); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 16)[Row(LOCTEXT("AccSession", "SESSION"), TAttribute<FText>::CreateLambda([this]()
			{
				const UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this);
				if (!A || !A->IsSignedIn()) return LOCTEXT("SessGuest", "Guest · progress saved on this device only");
				return A->GetLinkPhase() == EOdysseyLinkPhase::Offline ? LOCTEXT("SessOffline", "Signed in · offline (will sync later)") : LOCTEXT("SessOn", "Signed in · cloud save active");
			}))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(STextBlock)
			.Text_Lambda([this]() { return ErrorText.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("ErrFmt3", "⚠  {0}"), ErrorText); })
			.Font(Font("Bold", 14)).ColorAndOpacity(Danger).AutoWrapText(true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(SBox).Visibility_Lambda([Signed, Vis]() { return Vis(Signed()); })
			[Button(LOCTEXT("SignOut", "SIGN OUT"), [this]()
			{
				if (UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this)) A->SignOut(FOdysseyAccountDone());
				InfoText = LOCTEXT("SignedOutInfo", "Signed out. Your progress on this device is kept.");
				ShowPage(EOdysseyAccountPage::Welcome);
			})]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(SBox).Visibility_Lambda([Signed, Vis]() { return Vis(Signed()); })
			[Button(LOCTEXT("SignOutAll", "SIGN OUT ALL DEVICES"), [this]()
			{
				if (UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this))
				{
					A->SignOutAllDevices(FOdysseyAccountDone::CreateWeakLambda(this, [this](const FOdysseyAccountResult& R)
					{
						if (R.bOk) { InfoText = LOCTEXT("AllOut", "Signed out on every device."); ShowPage(EOdysseyAccountPage::Welcome); }
						else SetError(R.Message);
					}));
				}
			})]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(SBox).Visibility_Lambda([Signed, Vis]() { return Vis(Signed()); })
			[Button(LOCTEXT("Delete", "DELETE ACCOUNT"), [this]() { ShowPage(EOdysseyAccountPage::DeleteConfirm); }, 2)]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(SBox).Visibility_Lambda([Signed, Vis]() { return Vis(!Signed()); })
			[Button(LOCTEXT("GuestToAccount", "SIGN IN OR CREATE ACCOUNT"), [this]()
			{
				if (UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this)) A->LeaveGuest();
				ShowPage(EOdysseyAccountPage::Welcome);
			}, 0)]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("Close", "CLOSE"), [this]() { Close(); }, 3)]);
}

TSharedRef<SWidget> UOdysseyAccountScreen::BuildDelete()
{
	return Panel(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(LOCTEXT("DelTitle", "⚠  Delete account permanently")).Font(Font("Bold", 26)).ColorAndOpacity(Danger)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12)[Body(LOCTEXT("DelBody",
			"This deletes your account, character, settings, progress, discoveries, unlocks, every cloud save and all sign-ins on every device. It cannot be undone."), White, 15)]
		+ SVerticalBox::Slot().AutoHeight()[Field(LOCTEXT("DelPassword", "PASSWORD"), DeletePassword, true, FText::GetEmpty())]
		+ SVerticalBox::Slot().AutoHeight()[Field(LOCTEXT("DelWord", "TYPE DELETE TO CONFIRM"), DeleteConfirmWord, false, LOCTEXT("DelHint", "DELETE"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10)[SNew(STextBlock)
			.Text_Lambda([this]() { return ErrorText.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("ErrFmt4", "⚠  {0}"), ErrorText); })
			.Font(Font("Bold", 14)).ColorAndOpacity(Danger).AutoWrapText(true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("DelGo", "DELETE PERMANENTLY"), [this]() { DoDelete(); }, 2,
			TAttribute<bool>::CreateLambda([this]()
			{
				return !bBusy && DeleteConfirmWord.IsValid() && DeleteConfirmWord->GetText().ToString().TrimStartAndEnd() == TEXT("DELETE")
					&& DeletePassword.IsValid() && !DeletePassword->GetText().IsEmpty();
			}))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("Cancel", "CANCEL"), [this]() { ShowPage(EOdysseyAccountPage::Account); }, 3)]);
}

void UOdysseyAccountScreen::DoDelete()
{
	UOdysseyAccountSubsystem* A = UOdysseyAccountSubsystem::Get(this);
	if (!A) return;
	bBusy = true;
	A->DeleteAccount(DeletePassword->GetText().ToString(), FOdysseyAccountDone::CreateWeakLambda(this, [this](const FOdysseyAccountResult& R)
	{
		bBusy = false;
		DeletePassword->SetText(FText::GetEmpty());
		if (R.bOk)
		{
			DeleteConfirmWord->SetText(FText::GetEmpty());
			if (UOdysseySaveSubsystem* S = UOdysseySaveSubsystem::Get(this)) S->LoadActiveSlot(0);
			InfoText = LOCTEXT("Deleted", "Your account and all of its data have been deleted.");
			ShowPage(EOdysseyAccountPage::Welcome);
		}
		else
		{
			SetError(R.Message);
		}
	}));
}

TSharedRef<SWidget> UOdysseyAccountScreen::BuildConflict()
{
	auto Card = [this](const FText& Heading, bool bLocal)
	{
		return SNew(SBorder).BorderImage(Brush(FieldFill, 12.f, bLocal ? Silver * FLinearColor(1, 1, 1, 0.5f) : Ion, 1.5f)).Padding(16)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Heading).Font(Font("Bold", 14)).ColorAndOpacity(bLocal ? Silver : Ion)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 4)[SNew(STextBlock).Font(Font("Bold", 16)).ColorAndOpacity(White)
					.Text_Lambda([this, bLocal]() { return When(bLocal ? Conflict.LocalSavedAt : Conflict.CloudSavedAt); })]
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font("Regular", 14)).ColorAndOpacity(Muted).AutoWrapText(true)
					.Text_Lambda([this, bLocal]()
					{
						return bLocal ? Conflict.LocalSummary
							: FText::Format(LOCTEXT("CloudSum", "{0}\nSaved on: {1}"), Conflict.CloudSummary, FText::FromString(Conflict.CloudDevice.IsEmpty() ? TEXT("another device") : Conflict.CloudDevice));
					})]
			];
	};
	auto Resolve = [this](bool bUseLocal)
	{
		if (UOdysseySaveSubsystem* S = UOdysseySaveSubsystem::Get(this)) S->ResolveConflict(bUseLocal);
		Close();
	};
	return Panel(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Title(LOCTEXT("ConflictTitle", "Two versions of your progress"), 26)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 16)[Body(LOCTEXT("ConflictBody", "This device and the cloud both changed since they last synced. Choose which one to keep; the other will be replaced."))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Card(LOCTEXT("ThisDevice", "THIS DEVICE"), true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)[Card(LOCTEXT("Cloud", "CLOUD"), false)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("UseLocal", "USE LOCAL SAVE"), [Resolve]() { Resolve(true); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[Button(LOCTEXT("UseCloud", "USE CLOUD SAVE"), [Resolve]() { Resolve(false); }, 0)], 620.f);
}

// ================================================================ settings
void UOdysseyAccountScreen::ApplySettings(TFunctionRef<void(FOdysseyPlayerSettings&)> Edit)
{
	if (UOdysseySettingsSubsystem* S = UOdysseySettingsSubsystem::Get(this))
	{
		FOdysseyPlayerSettings Copy = S->GetSettings();
		Edit(Copy);
		S->SetSettings(Copy);
	}
}

namespace
{
	TSharedRef<SWidget> SettingRow(const FText& Label, TSharedRef<SWidget> Control)
	{
		return SNew(SBox).MinDesiredHeight(60.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)[SNew(STextBlock).Text(Label).Font(Font("Bold", 15)).ColorAndOpacity(White)]
				+ SHorizontalBox::Slot().FillWidth(0.55f).VAlign(VAlign_Center)[Control]
			];
	}
}

TSharedRef<SWidget> UOdysseyAccountScreen::BuildSettingsTab(int32 Tab)
{
	UOdysseySettingsSubsystem* SS = UOdysseySettingsSubsystem::Get(this);
	auto Get = [this]() { const UOdysseySettingsSubsystem* S = UOdysseySettingsSubsystem::Get(this); return S ? S->GetSettings() : FOdysseyPlayerSettings(); };

	// "<  value  >" selector: big touch targets, value always spelled out (not colour).
	auto Choice = [this](TArray<FText> Options, TFunction<int32()> GetIndex, TFunction<void(int32)> SetIndex) -> TSharedRef<SWidget>
	{
		const int32 N = Options.Num();
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(56)[Button(FText::FromString(TEXT("‹")), [GetIndex, SetIndex, N]() { SetIndex((GetIndex() + N - 1) % N); }, 1)]]
			+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[SNew(STextBlock).Font(Font("Bold", 16)).ColorAndOpacity(Ion).Text_Lambda([Options, GetIndex]() { return Options.IsValidIndex(GetIndex()) ? Options[GetIndex()] : FText::GetEmpty(); })]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(56)[Button(FText::FromString(TEXT("›")), [GetIndex, SetIndex, N]() { SetIndex((GetIndex() + 1) % N); }, 1)]];
	};
	auto Slider = [](float Min, float Max, TFunction<float()> GetV, TFunction<void(float)> SetV, TFunction<FText(float)> Fmt) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SSlider).MinValue(Min).MaxValue(Max).SliderBarColor(Silver).SliderHandleColor(Ion)
				.Value_Lambda([GetV]() { return GetV(); })
				.OnValueChanged_Lambda([SetV](float V) { SetV(V); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(12, 0, 0, 0).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(64)[SNew(STextBlock).Font(Font("Bold", 15)).ColorAndOpacity(White).Text_Lambda([GetV, Fmt]() { return Fmt(GetV()); })]];
	};
	auto Toggle = [Choice](TFunction<bool()> GetB, TFunction<void(bool)> SetB) -> TSharedRef<SWidget>
	{
		return Choice({LOCTEXT("Off", "OFF"), LOCTEXT("On", "ON")}, [GetB]() { return GetB() ? 1 : 0; }, [SetB](int32 I) { SetB(I == 1); });
	};
	auto Pct = [](float V) { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.f))); };
	auto X = [](float V) { return FText::FromString(FString::Printf(TEXT("%.2fx"), V)); };
	TArray<FText> Quality = {LOCTEXT("QPreset", "FROM PRESET"), LOCTEXT("QLow", "LOW"), LOCTEXT("QMed", "MEDIUM"), LOCTEXT("QHigh", "HIGH"), LOCTEXT("QEpic", "EPIC")};

	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	auto Add = [&Box](const FText& Label, TSharedRef<SWidget> Control) { Box->AddSlot().AutoHeight()[SettingRow(Label, Control)]; };

	if (Tab == 0)  // graphics
	{
		TArray<FText> Presets = {LOCTEXT("PAuto", "AUTO (RECOMMENDED)"), LOCTEXT("PLow", "LOW"), LOCTEXT("PBal", "BALANCED"), LOCTEXT("PHigh", "HIGH")};
		if (SS && SS->SupportsUltra()) Presets.Add(LOCTEXT("PUltra", "ULTRA"));
		Add(LOCTEXT("GPreset", "Quality preset"), Choice(Presets, [Get]() { return static_cast<int32>(Get().Preset); },
			[this, Presets](int32 I) { ApplySettings([I](FOdysseyPlayerSettings& S) { S.Preset = static_cast<EOdysseyQualityPreset>(I); }); }));
		const TArray<int32> Rates = SS ? SS->SupportedFrameRates() : TArray<int32>{30};
		if (Rates.Num() > 1)
		{
			TArray<FText> RateText;
			for (int32 R : Rates) RateText.Add(FText::Format(LOCTEXT("Fps", "{0} FPS"), FText::AsNumber(R)));
			Add(LOCTEXT("GFps", "Frame rate"), Choice(RateText, [Get, Rates]() { return FMath::Max(0, Rates.IndexOfByKey(Get().FrameRate)); },
				[this, Rates](int32 I) { ApplySettings([&](FOdysseyPlayerSettings& S) { S.FrameRate = Rates[I]; }); }));
		}
		Add(LOCTEXT("GRes", "Resolution scale"), Slider(0.5f, 1.f, [Get]() { return Get().ResolutionScale / 100.f; },
			[this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.ResolutionScale = FMath::RoundToInt(V * 20.f) * 5; }); }, Pct));
		auto QRow = [&](const FText& L, int32 FOdysseyPlayerSettings::* Member)
		{
			Add(L, Choice(Quality, [Get, Member]() { return Get().*Member + 1; },
				[this, Member](int32 I) { ApplySettings([&](FOdysseyPlayerSettings& S) { S.*Member = I - 1; }); }));
		};
		QRow(LOCTEXT("GShadows", "Shadows"), &FOdysseyPlayerSettings::Shadows);
		QRow(LOCTEXT("GEffects", "Effects"), &FOdysseyPlayerSettings::Effects);
		QRow(LOCTEXT("GPost", "Post processing"), &FOdysseyPlayerSettings::PostProcessing);
		QRow(LOCTEXT("GTex", "Texture quality"), &FOdysseyPlayerSettings::Textures);
		Add(LOCTEXT("GAA", "Anti-aliasing"), Toggle([Get]() { return Get().bAntiAliasing; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bAntiAliasing = B; }); }));
		Add(LOCTEXT("GBloom", "Bloom"), Toggle([Get]() { return Get().bBloom; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bBloom = B; }); }));
		if (SS && SS->SupportsMotionBlur())
		{
			Add(LOCTEXT("GBlur", "Motion blur"), Toggle([Get]() { return Get().bMotionBlur; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bMotionBlur = B; }); }));
		}
	}
	else if (Tab == 1)  // controls
	{
		Add(LOCTEXT("CLookX", "Look sensitivity (horizontal)"), Slider(0.25f, 3.f, [Get]() { return Get().LookSensitivityX; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.LookSensitivityX = V; }); }, X));
		Add(LOCTEXT("CLookY", "Look sensitivity (vertical)"), Slider(0.25f, 3.f, [Get]() { return Get().LookSensitivityY; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.LookSensitivityY = V; }); }, X));
		Add(LOCTEXT("CInvert", "Invert vertical look"), Toggle([Get]() { return Get().bInvertY; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bInvertY = B; }); }));
		Add(LOCTEXT("CStick", "Joystick size"), Slider(0.7f, 1.4f, [Get]() { return Get().JoystickSize; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.JoystickSize = V; }); }, X));
		Add(LOCTEXT("COpacity", "Joystick opacity"), Slider(0.3f, 1.f, [Get]() { return Get().JoystickOpacity; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.JoystickOpacity = V; }); }, Pct));
		Add(LOCTEXT("CButtons", "Action button size"), Slider(0.8f, 1.4f, [Get]() { return Get().ButtonScale; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.ButtonScale = V; }); }, X));
		Add(LOCTEXT("CCam", "Camera distance"), Slider(0.7f, 1.3f, [Get]() { return Get().CameraDistance; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.CameraDistance = V; }); }, X));
		// universal controls (characters and vehicles)
		const TArray<FText> Modes = {LOCTEXT("MAuto", "AUTO"), LOCTEXT("MTouch", "TOUCH"), LOCTEXT("MGyro", "GYROSCOPE"), LOCTEXT("MTouchGyro", "TOUCH + GYRO"),
			LOCTEXT("MCam", "CAMERA MOTION"), LOCTEXT("MAssist", "AUTO-ASSIST")};
		Add(LOCTEXT("CMode", "Control mode"), Choice(Modes, [Get]() { return Get().InputMode; }, [this](int32 I) { ApplySettings([I](FOdysseyPlayerSettings& S) { S.InputMode = I; }); }));
		Add(LOCTEXT("CCamSens", "Camera sensitivity"), Slider(0.25f, 3.f, [Get]() { return Get().CameraSensitivity; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.CameraSensitivity = V; }); }, X));
		Add(LOCTEXT("CVehSens", "Vehicle sensitivity"), Slider(0.25f, 2.f, [Get]() { return Get().VehicleSensitivity; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.VehicleSensitivity = V; }); }, X));
		Add(LOCTEXT("CDead", "Stick dead zone"), Slider(0.f, 0.4f, [Get]() { return Get().DeadZone; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.DeadZone = V; }); }, Pct));
		Add(LOCTEXT("CInvertX", "Invert horizontal look"), Toggle([Get]() { return Get().bInvertX; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bInvertX = B; }); }));
		Add(LOCTEXT("CCamSmooth", "Camera smoothing"), Slider(0.25f, 2.f, [Get]() { return Get().CameraSmoothing; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.CameraSmoothing = V; }); }, X));
		Add(LOCTEXT("CGyro", "Gyroscope control"), Toggle([Get]() { return Get().bGyroControl; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bGyroControl = B; }); }));
		Add(LOCTEXT("CGyroSens", "Gyroscope sensitivity"), Slider(0.25f, 3.f, [Get]() { return Get().GyroSensitivity; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.GyroSensitivity = V; }); }, X));
		Add(LOCTEXT("CMotionSmooth", "Motion smoothing (gyro / camera)"), Slider(0.f, 1.f, [Get]() { return Get().MotionSmoothing; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.MotionSmoothing = V; }); }, Pct));
		Add(LOCTEXT("CCamMotion", "Camera gesture control"), Toggle([Get]() { return Get().bCameraMotionControl; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bCameraMotionControl = B; }); }));
		Box->AddSlot().AutoHeight().Padding(0, 4, 0, 8)[Body(LOCTEXT("CamPrivacy", "Camera gesture control is off by default. When you turn it on and pick CAMERA MOTION, ODYSSEY asks for camera permission once. Frames are reduced to a tiny greyscale image on this device, used only to estimate how the view moves, and never recorded, stored, uploaded or used to recognise anyone. Turn it off here at any time; the camera stops immediately."), Muted, 13)];
		Add(LOCTEXT("CStab", "Stabilization (rocket / drone)"), Toggle([Get]() { return Get().bStabilization; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bStabilization = B; }); }));
		Add(LOCTEXT("CFlight", "Flight assist (aircraft)"), Toggle([Get]() { return Get().bFlightAssist; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bFlightAssist = B; }); }));
		Add(LOCTEXT("CLevel", "Auto-level wings"), Toggle([Get]() { return Get().bAutoLevel; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bAutoLevel = B; }); }));
		Add(LOCTEXT("CSteer", "Steering assist (rover)"), Toggle([Get]() { return Get().bSteeringAssist; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bSteeringAssist = B; }); }));
		Add(LOCTEXT("CTouchScale", "Touch layout size"), Slider(0.8f, 1.4f, [Get]() { return Get().TouchLayoutScale; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.TouchLayoutScale = V; }); }, X));
		Add(LOCTEXT("CTouchOpacity", "Touch controls opacity"), Slider(0.3f, 1.f, [Get]() { return Get().TouchOpacity; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.TouchOpacity = V; }); }, Pct));
		Add(LOCTEXT("CVibe", "Vibration"), Toggle([Get]() { return Get().bVibration; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bVibration = B; }); }));
	}
	else if (Tab == 2)  // audio
	{
		Add(LOCTEXT("AMaster", "Master volume"), Slider(0.f, 1.f, [Get]() { return Get().MasterVolume; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.MasterVolume = V; }); }, Pct));
		Add(LOCTEXT("AMute", "Mute all sound"), Toggle([Get]() { return Get().bMuted; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bMuted = B; }); }));
		Box->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[Body(LOCTEXT("AudioNote", "Separate music, effects, voice and interface volumes will appear here when those sound categories ship."), Muted, 13)];
	}
	else  // accessibility
	{
		Add(LOCTEXT("XScale", "Interface size"), Slider(0.85f, 1.3f, [Get]() { return Get().UIScale; }, [this](float V) { ApplySettings([V](FOdysseyPlayerSettings& S) { S.UIScale = V; }); }, Pct));
		Add(LOCTEXT("XMotion", "Reduced motion"), Toggle([Get]() { return Get().bReducedMotion; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bReducedMotion = B; }); }));
		Add(LOCTEXT("XContrast", "High-contrast controls"), Toggle([Get]() { return Get().bHighContrast; }, [this](bool B) { ApplySettings([B](FOdysseyPlayerSettings& S) { S.bHighContrast = B; }); }));
		Box->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[Body(LOCTEXT("AccessNote", "Interaction prompts and buttons always use text labels, never colour alone."), Muted, 13)];
	}
	return Box;
}

TSharedRef<SWidget> UOdysseyAccountScreen::BuildSettings()
{
	const FText Tabs[] = {LOCTEXT("TGraphics", "GRAPHICS"), LOCTEXT("TControls", "CONTROLS"), LOCTEXT("TAudio", "AUDIO"), LOCTEXT("TAccess", "ACCESSIBILITY")};
	TSharedRef<SHorizontalBox> TabRow = SNew(SHorizontalBox);
	for (int32 i = 0; i < 4; ++i)
	{
		TabRow->AddSlot().FillWidth(1.f).Padding(3, 0)
		[
			SNew(SBox).MinDesiredHeight(52.f)
			[
				SNew(SButton).ButtonStyle(&ButtonStyle(3)).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.OnClicked_Lambda([this, i]() { if (SettingsTabs.IsValid()) SettingsTabs->SetActiveWidgetIndex(i); return FReply::Handled(); })
				[
					SNew(STextBlock).Text(Tabs[i]).Font(Font("Bold", 13))
					.ColorAndOpacity_Lambda([this, i]() { return FSlateColor(SettingsTabs.IsValid() && SettingsTabs->GetActiveWidgetIndex() == i ? Ion : Silver); })
				]
			]
		];
	}
	TabRow->AddSlot().FillWidth(1.f).Padding(3, 0)[Button(LOCTEXT("TAccount", "ACCOUNT"), [this]() { ShowPage(EOdysseyAccountPage::Account); }, 3)];

	return Panel(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Title(LOCTEXT("SettingsTitle", "Settings"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14)[TabRow]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SAssignNew(SettingsTabs, SWidgetSwitcher)
			+ SWidgetSwitcher::Slot()[BuildSettingsTab(0)]
			+ SWidgetSwitcher::Slot()[BuildSettingsTab(1)]
			+ SWidgetSwitcher::Slot()[BuildSettingsTab(2)]
			+ SWidgetSwitcher::Slot()[BuildSettingsTab(3)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)[Button(LOCTEXT("Defaults", "RESET TO DEFAULTS"), [this]()
				{ if (UOdysseySettingsSubsystem* S = UOdysseySettingsSubsystem::Get(this)) S->ResetToDefaults(); }, 3)]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6, 0, 0, 0)[Button(LOCTEXT("Done", "DONE"), [this]() { Close(); }, 0)]
		], 760.f);
}

#undef LOCTEXT_NAMESPACE
