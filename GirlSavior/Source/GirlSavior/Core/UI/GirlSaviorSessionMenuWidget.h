#pragma once

#include "Blueprint/UserWidget.h"
#include "GirlSaviorSessionMenuWidget.generated.h"

class SBox;
class UGirlSaviorUserSettingsWidget;

UCLASS()
class GIRLSAVIOR_API UGirlSaviorSessionMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetMainMenuState(const FText& Status, bool bCanContinue, bool bCanNewGame,
        bool bRequiresNewGameConfirmation, bool bCanRecover);
    void SetBusy(bool bInBusy);
    TSharedPtr<SWidget> GetPrimaryFocusTarget() const;
    void FocusPrimary();
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    bool IsContinueEnabledForTest() const { return bContinue && !bBusy; }
#endif
    FSimpleDelegate OnContinue;
    FSimpleDelegate OnNewGame;
    FSimpleDelegate OnRecover;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    enum class EAction { Continue, NewGame, Settings, Recover, Quit, Cancel };
    EAction GetPrimaryAction() const;
    void ShowActions();
    void Activate(EAction Action);
    void CloseSettings();
    void Focus(EAction Action);

    UPROPERTY(Transient)
    TObjectPtr<class UTexture2D> CampfireIllustration;
    FSlateBrush CampfireBrush;
    FText Destination;
    bool bContinue = false;
    bool bNewGame = false;
    bool bConfirmNewGame = false;
    bool bRecovery = false;
    bool bBusy = false;
    bool bConfirming = false;
    TSharedPtr<SBox> Host;
    TMap<EAction, TSharedPtr<SWidget>> Buttons;
    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorUserSettingsWidget> Settings;
};
