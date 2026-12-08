#include "Core/UI/GirlSaviorSessionMenuWidget.h"
#include "Core/UI/GirlSaviorMenuSlate.h"
#include "Core/UI/GirlSaviorUserSettingsWidget.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Texture2D.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "GirlSaviorSessionMenu"
namespace MenuUI = GirlSavior::MenuUI;

void UGirlSaviorSessionMenuWidget::SetMainMenuState(const FText& Status, bool bCanContinue, bool bCanNewGame,
    bool bRequiresNewGameConfirmation, bool bCanRecover)
{
    Destination = Status;
    bContinue = bCanContinue;
    bNewGame = bCanNewGame;
    bConfirmNewGame = bRequiresNewGameConfirmation;
    bRecovery = bCanRecover;
    if (Host && !Settings) ShowActions();
}

void UGirlSaviorSessionMenuWidget::SetBusy(bool bInBusy)
{
    bBusy = bInBusy;
    if (Host) Host->SetEnabled(!bBusy);
}

TSharedRef<SWidget> UGirlSaviorSessionMenuWidget::RebuildWidget()
{
    CampfireIllustration = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Art/Textures/Story/T_VN_Campfire_Background.T_VN_Campfire_Background"));
    if (CampfireIllustration)
    {
        CampfireBrush.SetResourceObject(CampfireIllustration);
        CampfireBrush.SetImageSize(FVector2D(CampfireIllustration->GetSizeX(), CampfireIllustration->GetSizeY()));
        CampfireBrush.DrawAs = ESlateBrushDrawType::Image;
    }
    SAssignNew(Host, SBox);
    ShowActions();
    SetBusy(bBusy);
    return Host.ToSharedRef();
}

void UGirlSaviorSessionMenuWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Buttons.Reset();
    Host.Reset();
}

void UGirlSaviorSessionMenuWidget::ShowActions()
{
    Buttons.Reset();
    auto List = SNew(SVerticalBox);
    auto Footer = SNew(SVerticalBox);
    auto Add = [&](SVerticalBox& Stack, EAction Id, FText Label, bool bEnabled = true)
    {
        auto Button = MenuUI::Action(Label, [this, Id] { Activate(Id); }, bEnabled);
        Buttons.Add(Id, Button);
        Stack.AddSlot().AutoHeight().Padding(0,3)[Button];
    };
    if (bConfirming)
    {
        List->AddSlot().AutoHeight()[MenuUI::Text(LOCTEXT("ReplaceDetail",
            "Прогресс кампании, активная вылазка и сохранённая сцена будут заменены. Настройки сохранятся."))];
        Add(*Footer, EAction::Cancel, LOCTEXT("Cancel", "Отмена"));
        Add(*Footer, EAction::NewGame, LOCTEXT("Restart", "Начать заново"));
    }
    else
    {
        Add(*List, EAction::Continue, LOCTEXT("Continue", "Продолжить"), bContinue);
        List->AddSlot().AutoHeight().Padding(12,2,6,9)[MenuUI::Text(Destination, 16, MenuUI::Accent)];
        if (bRecovery) Add(*List, EAction::Recover, LOCTEXT("Recover", "Восстановить сохранение"));
        Add(*List, EAction::NewGame, LOCTEXT("New", "Новая игра"), bNewGame);
        Add(*List, EAction::Settings, LOCTEXT("Settings", "Настройки"));
        Add(*List, EAction::Quit, LOCTEXT("Quit", "Выйти из игры"));
    }
    auto Body = SNew(SVerticalBox);
    Body->AddSlot().AutoHeight().Padding(0,8,0,14)[MenuUI::Text(bConfirming ? LOCTEXT("Replace", "Начать заново?") :
        LOCTEXT("Game", "GirlSavior"), 34, MenuUI::Accent)];
    Body->AddSlot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
    Body->AddSlot().AutoHeight()[Footer];
    auto Screen = SNew(SOverlay);
    if (CampfireIllustration)
    {
        Screen->AddSlot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
            [SNew(SImage).Image(&CampfireBrush)]];
    }
    Screen->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Fill)[MenuUI::Panel(Body)];
    Host->SetContent(Screen);
}

void UGirlSaviorSessionMenuWidget::Activate(EAction Action)
{
    if (bBusy) return;
    switch (Action)
    {
    case EAction::Continue: if (bContinue) OnContinue.ExecuteIfBound(); break;
    case EAction::Recover: if (bRecovery) OnRecover.ExecuteIfBound(); break;
    case EAction::NewGame:
        if (!bNewGame) return;
        if (bConfirmNewGame && !bConfirming)
        {
            bConfirming = true;
            ShowActions();
            Focus(EAction::Cancel);
            return;
        }
        bConfirming = false;
        ShowActions();
        OnNewGame.ExecuteIfBound();
        break;
    case EAction::Settings:
        Settings = CreateWidget<UGirlSaviorUserSettingsWidget>(GetOwningPlayer());
        if (Settings)
        {
            Settings->OnBack.BindUObject(this, &ThisClass::CloseSettings);
            Host->SetContent(Settings->TakeWidget());
            Settings->FocusPrimary();
        }
        break;
    case EAction::Cancel:
        bConfirming = false;
        ShowActions();
        Focus(EAction::NewGame);
        break;
    case EAction::Quit:
        UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
        break;
    }
}

void UGirlSaviorSessionMenuWidget::CloseSettings()
{
    ShowActions();
    Settings = nullptr;
    Focus(EAction::Settings);
}

void UGirlSaviorSessionMenuWidget::Focus(EAction Action)
{
    MenuUI::Focus(GetOwningPlayer(), Buttons.FindRef(Action));
}

UGirlSaviorSessionMenuWidget::EAction UGirlSaviorSessionMenuWidget::GetPrimaryAction() const
{
    if (bConfirming) return EAction::Cancel;
    if (bContinue) return EAction::Continue;
    if (bRecovery) return EAction::Recover;
    if (bNewGame) return EAction::NewGame;
    return EAction::Settings;
}

TSharedPtr<SWidget> UGirlSaviorSessionMenuWidget::GetPrimaryFocusTarget() const
{
    return Buttons.FindRef(GetPrimaryAction());
}

void UGirlSaviorSessionMenuWidget::FocusPrimary()
{
    if (Settings) Settings->FocusPrimary();
    else Focus(GetPrimaryAction());
}

FReply UGirlSaviorSessionMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (!Settings && bConfirming && Event.GetKey() == EKeys::Escape)
    {
        if (!Event.IsRepeat()) Activate(EAction::Cancel);
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply UGirlSaviorSessionMenuWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (!Settings && !bBusy && GetOwningPlayer() && HasUserFocus(GetOwningPlayer())
        && (Key == EKeys::Enter || Key == EKeys::SpaceBar))
    {
        if (!Event.IsRepeat())
        {
            Activate(GetPrimaryAction());
        }
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}
#undef LOCTEXT_NAMESPACE
