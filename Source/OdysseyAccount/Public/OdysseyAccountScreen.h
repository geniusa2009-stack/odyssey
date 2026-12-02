// Native ODYSSEY account + settings screen (Slate inside a UUserWidget; no widget assets needed).
//   Welcome (Guest / Sign In / Create Account) -> Sign In | Create Account -> link states
//   Account (email, callsign, session, Sign Out, Sign Out All Devices, Delete Account) -> Delete confirm
//   Save conflict (Use Local Save / Use Cloud Save) and production Settings.
// Visual direction: deep navy, graphite panels, aerospace white type, ion-blue accents; every state is
// conveyed with text/symbols as well as colour.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "OdysseyAccountTypes.h"
#include "OdysseySaveSubsystem.h"
#include "OdysseySettingsSubsystem.h"

#include "OdysseyAccountScreen.generated.h"

class SWidgetSwitcher;
class SEditableTextBox;
class STextBlock;

UENUM()
enum class EOdysseyAccountPage : uint8
{
	Welcome, SignIn, CreateAccount, Link, Account, DeleteConfirm, Conflict, Settings
};

DECLARE_MULTICAST_DELEGATE(FOdysseyAccountScreenClosed);

UCLASS()
class ODYSSEYACCOUNT_API UOdysseyAccountScreen : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowPage(EOdysseyAccountPage Page);
	void ShowConflict(const FOdysseySaveConflict& Conflict);
	EOdysseyAccountPage GetPage() const { return Page; }

	// Fired when the player is through onboarding (guest or signed in) or closes Account/Settings.
	FOdysseyAccountScreenClosed OnClosed;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TSharedRef<SWidget> BuildWelcome();
	TSharedRef<SWidget> BuildSignIn();
	TSharedRef<SWidget> BuildCreate();
	TSharedRef<SWidget> BuildLink();
	TSharedRef<SWidget> BuildAccount();
	TSharedRef<SWidget> BuildDelete();
	TSharedRef<SWidget> BuildConflict();
	TSharedRef<SWidget> BuildSettings();
	TSharedRef<SWidget> BuildSettingsTab(int32 Tab);

	void DoSignIn();
	void DoCreate();
	void DoDelete();
	void Close();
	FText LinkText() const;
	FText CreateRequirements() const;
	bool CreateInputValid() const;
	void SetError(const FText& Message) { ErrorText = Message; }
	void ApplySettings(TFunctionRef<void(FOdysseyPlayerSettings&)> Edit);

	UFUNCTION() void HandleConflict(const FOdysseySaveConflict& Conflict);

	TSharedPtr<SWidgetSwitcher> Switcher;
	TSharedPtr<SWidgetSwitcher> SettingsTabs;
	TSharedPtr<SEditableTextBox> SignInEmail, SignInPassword;
	TSharedPtr<SEditableTextBox> CreateName, CreateEmail, CreatePassword, CreateConfirm;
	TSharedPtr<SEditableTextBox> DeletePassword, DeleteConfirmWord;
	EOdysseyAccountPage Page = EOdysseyAccountPage::Welcome;
	EOdysseyAccountPage ReturnPage = EOdysseyAccountPage::Welcome;  // where Back / Retry from Link go
	FText ErrorText;
	FText InfoText;
	bool bBusy = false;
	TFunction<void()> RetryAction;
	FOdysseySaveConflict Conflict;
};
