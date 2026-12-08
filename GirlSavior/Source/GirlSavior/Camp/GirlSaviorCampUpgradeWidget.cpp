#include "Camp/GirlSaviorCampUpgradeWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampUpgrade"

TSharedRef<SWidget> UGirlSaviorCampUpgradeWidget::RebuildWidget()
{
    using namespace GirlSavior::CampUI;
    SetIsFocusable(true);
    if (!WidgetTree || WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }

    auto& Tree = *WidgetTree;
    UVerticalBox* Page = nullptr;
    MountModal(Tree, MakePage(Tree, 540.f, Page));
    StationLabel = Text(Tree, {}, 16, Accent, true, 530.f, TEXT("UpgradeStation"));
    Page->AddChildToVerticalBox(StationLabel);
    Tabs = Tree.ConstructWidget<UHorizontalBox>();
    Page->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0.f, 4.f, 0.f, 10.f));
    UpgradesTab = ActionButton(Tree, TEXT("CampfireUpgradesTab"), LOCTEXT("UpgradesTab", "Улучшения"));
    JournalTab = ActionButton(Tree, TEXT("CampfireStoriesTab"), LOCTEXT("StoriesTab", "Истории"));
    UpgradesTab->OnClicked.AddUniqueDynamic(this, &ThisClass::OpenUpgrades);
    JournalTab->OnClicked.AddUniqueDynamic(this, &ThisClass::OpenJournal);
    Tabs->AddChildToHorizontalBox(UpgradesTab)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
    Tabs->AddChildToHorizontalBox(JournalTab);
    JournalPage = Tree.ConstructWidget<UVerticalBox>();
    Page->AddChildToVerticalBox(JournalPage);
    auto* Heading = Tree.ConstructWidget<UHorizontalBox>();
    JournalPage->AddChildToVerticalBox(Heading);
    JournalPortrait = AddImage(Tree, *Heading, 56.f);
    JournalStage = Text(Tree, {}, 23, Ink, true, 430.f);
    Heading->AddChildToHorizontalBox(JournalStage)->SetVerticalAlignment(VAlign_Center);
    JournalLatest = Text(Tree, {}, 16, Ink, false, 500.f);
    JournalNext = Text(Tree, {}, 18, Accent, true, 500.f);
    JournalPage->AddChildToVerticalBox(JournalNext)->SetPadding(FMargin(0.f, 12.f));
    JournalPage->AddChildToVerticalBox(JournalLatest);
    HistoryButton = ActionButton(Tree, TEXT("CampfireStoryHistory"), {}, false, &HistoryButtonLabel);
    HistoryButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleHistory);
    JournalPage->AddChildToVerticalBox(HistoryButton);
    JournalHistory = Text(Tree, {}, 16, Ink, false, 500.f);
    JournalPage->AddChildToVerticalBox(JournalHistory);
    auto* Leave = ActionButton(Tree, TEXT("JournalBack"), LOCTEXT("Back", "В лагерь"));
    Leave->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    AddActions(Tree, *JournalPage, Leave, nullptr);
    UpgradePage = Tree.ConstructWidget<UVerticalBox>();
    Page->AddChildToVerticalBox(UpgradePage);
    Page = UpgradePage;
    TrackButtons = Tree.ConstructWidget<UHorizontalBox>();
    Page->AddChildToVerticalBox(TrackButtons)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    HealthButton = ActionButton(Tree, TEXT("CampfireHealth"), LOCTEXT("HealthTrack", "Здоровье"));
    LightningButton = ActionButton(Tree, TEXT("CampfireLightning"), LOCTEXT("LightningTrack", "Цепная молния"));
    TraceButton = ActionButton(Tree, TEXT("CampfireTrace"), LOCTEXT("TraceTrack", "Статический след"));
    HealthButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectHealth);
    LightningButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectLightning);
    TraceButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectTrace);
    for (UButton* Button : {HealthButton.Get(), LightningButton.Get(), TraceButton.Get()})
    {
        TrackButtons->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
    }
    AttributeLabel = Text(Tree, {}, 27, Ink, true, 530.f, TEXT("UpgradeAttribute"));
    Page->AddChildToVerticalBox(AttributeLabel);
    ExperienceLabel = Text(Tree, {}, 16, Ink, false, 530.f, TEXT("UpgradeExperience"));
    Page->AddChildToVerticalBox(ExperienceLabel)->SetPadding(FMargin(0.f, 4.f, 0.f, 14.f));

    StoryStatusLabel = Text(Tree, {}, 15, Accent, true, 502.f, TEXT("CampfireStoryStatus"));
    Page->AddChildToVerticalBox(StoryStatusLabel);
    StoryButton = ActionButton(Tree, TEXT("CampfireStory"), {}, true, &StoryLabel);
    StoryRestartButton = ActionButton(Tree, TEXT("CampfireStoryRestart"), {}, false, &StoryRestartLabel);
    StoryDiscardButton = ActionButton(Tree, TEXT("CampfireStoryDiscard"), {}, false, &StoryDiscardLabel);
    StoryButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestStory);
    StoryRestartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestStoryRestart);
    StoryDiscardButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestStoryDiscard);
    for (UButton* StoryAction : {StoryButton.Get(), StoryRestartButton.Get(), StoryDiscardButton.Get()})
    {
        StoryAction->SetPressMethod(EButtonPressMethod::DownAndUp);
        Page->AddChildToVerticalBox(StoryAction)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    }

    auto* Plate = Border(Tree, FMargin(16.f, 12.f), Field);
    Page->AddChildToVerticalBox(Plate);
    auto* Offer = Tree.ConstructWidget<UVerticalBox>();
    Plate->SetContent(Offer);
    EffectLabel = Text(Tree, {}, 20, Ink, true, 502.f, TEXT("UpgradeEffect"));
    Offer->AddChildToVerticalBox(EffectLabel);
    RequirementLabel = Text(Tree, {}, 15, Ink, false, 502.f, TEXT("UpgradeRequirement"));
    Offer->AddChildToVerticalBox(RequirementLabel)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    MaterialList = Tree.ConstructWidget<UVerticalBox>();
    Offer->AddChildToVerticalBox(MaterialList)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
    StatusLabel = Text(Tree, {}, 16, Accent, true, 530.f, TEXT("UpgradeStatus"));
    Page->AddChildToVerticalBox(StatusLabel)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
    BackButton = ActionButton(Tree, TEXT("UpgradeBack"), LOCTEXT("Back", "В лагерь"));
    PurchaseButton = ActionButton(Tree, TEXT("UpgradePurchase"), {}, true, &ActionLabel);
    BackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    PurchaseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestPurchase);
    AddActions(Tree, *Page, BackButton, PurchaseButton);
    return Super::RebuildWidget();
}

void UGirlSaviorCampUpgradeWidget::Refresh(const FGirlSaviorCampUpgradeView& View)
{
    using namespace GirlSavior::CampUI;
    if (!PurchaseButton)
    {
        return;
    }
    TrackButtons->SetVisibility(View.bShowSupportTracks ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    TrackButtons->SetIsEnabled(View.bCanSwitchTrack);
    StyleButton(*HealthButton, !View.bLightningSelected && !View.bTraceSelected ? Selected : Field);
    StyleButton(*LightningButton, View.bLightningSelected ? Selected : Field);
    StyleButton(*TraceButton, View.bTraceSelected ? Selected : Field);
    Tabs->SetVisibility(View.bShowJournal ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Tabs->SetIsEnabled(View.bCanBack);
    JournalStage->SetText(View.JournalStage);
    JournalLatest->SetText(View.JournalLatest);
    JournalNext->SetText(View.JournalNext);
    JournalHistory->SetText(View.JournalHistory);
    HistoryButton->SetVisibility(View.JournalHistory.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    JournalPortrait->SetBrushFromTexture(View.JournalPortrait);
    JournalPortrait->SetVisibility(View.JournalPortrait ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    RefreshJournalTab();
    StationLabel->SetText(View.Station);
    AttributeLabel->SetText(View.Attribute);
    ExperienceLabel->SetText(View.Experience);
    StoryStatusLabel->SetText(View.StoryStatus);
    StoryStatusLabel->SetVisibility(View.StoryStatus.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    const auto ShowStoryAction = [](UButton* Button, UTextBlock* Label, const FText& Text)
    {
        Label->SetText(Text);
        Button->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    };
    ShowStoryAction(StoryButton, StoryLabel, View.StoryAction);
    ShowStoryAction(StoryRestartButton, StoryRestartLabel, View.StoryRestartAction);
    ShowStoryAction(StoryDiscardButton, StoryDiscardLabel, View.StoryDiscardAction);
    EffectLabel->SetText(View.Effect);
    RequirementLabel->SetText(View.Requirement);
    StatusLabel->SetText(View.Status);
    StatusLabel->SetVisibility(View.Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ActionLabel->SetText(View.Action);
    PurchaseButton->SetIsEnabled(View.bCanPurchase);
    BackButton->SetIsEnabled(View.bCanBack);
    MaterialList->ClearChildren();
    for (const auto& Material : View.Materials)
    {
        auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        MaterialList->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f));
        AddImage(*WidgetTree, *Row, 32.f)->SetBrushFromTexture(Material.Icon);
        auto* NameSlot = Row->AddChildToHorizontalBox(Text(*WidgetTree, Material.Name, 15, Ink, false, 260.f));
        NameSlot->SetPadding(FMargin(8.f, 0.f));
        NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        NameSlot->SetVerticalAlignment(VAlign_Center);
        const FText Counts = FText::Format(LOCTEXT("MaterialCounts", "Нужно {0} · есть {1}"),
            FText::AsNumber(Material.Required), FText::AsNumber(Material.Stock));
        Row->AddChildToHorizontalBox(Text(*WidgetTree, Counts, 15, Ink, true, 185.f))->SetVerticalAlignment(VAlign_Center);
    }
}

void UGirlSaviorCampUpgradeWidget::FocusAvailableAction()
{
    if (GetOwningPlayer() && PurchaseButton && BackButton)
    {
        for (UButton* StoryAction : {StoryButton.Get(), StoryRestartButton.Get(), StoryDiscardButton.Get()})
        {
            if (StoryAction && StoryAction->GetVisibility() == ESlateVisibility::Visible)
            {
                StoryAction->SetUserFocus(GetOwningPlayer());
                return;
            }
        }
        (PurchaseButton->GetIsEnabled() ? PurchaseButton : BackButton)->SetUserFocus(GetOwningPlayer());
    }
}

FReply UGirlSaviorCampUpgradeWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
    auto* Player = GetOwningPlayer();
    if (KeyEvent.GetKey() != EKeys::Tab || !Player || !Tabs || !Tabs->IsVisible() || !Tabs->GetIsEnabled())
    {
        return Super::NativeOnPreviewKeyDown(Geometry, KeyEvent);
    }

    TArray<UButton*, TInlineAllocator<7>> Buttons{UpgradesTab.Get(), JournalTab.Get()};
    if (bJournalOpen)
    {
        Buttons.Add(HistoryButton.Get());
        Buttons.Add(Cast<UButton>(WidgetTree->FindWidget(TEXT("JournalBack"))));
    }
    else
    {
        if (TrackButtons->IsVisible() && TrackButtons->GetIsEnabled())
        {
            Buttons.Append({HealthButton.Get(), LightningButton.Get(), TraceButton.Get()});
        }
        Buttons.Append({StoryButton.Get(), StoryRestartButton.Get(), StoryDiscardButton.Get(),
            BackButton.Get(), PurchaseButton.Get()});
    }
    Buttons.RemoveAll([](const UButton* Button)
    {
        return !Button || !Button->IsVisible() || !Button->GetIsEnabled();
    });
    if (Buttons.IsEmpty())
    {
        return FReply::Handled();
    }

    const int32 CurrentIndex = Buttons.IndexOfByPredicate([Player](const UButton* Button)
    {
        return Button->HasUserFocus(Player);
    });
    const bool bBackward = KeyEvent.IsShiftDown();
    const int32 NextIndex = CurrentIndex == INDEX_NONE ? (bBackward ? Buttons.Num() - 1 : 0)
        : (CurrentIndex + Buttons.Num() + (bBackward ? -1 : 1)) % Buttons.Num();
    return FReply::Handled().SetUserFocus(Buttons[NextIndex]->TakeWidget(), EFocusCause::Navigation);
}

void UGirlSaviorCampUpgradeWidget::RequestStory()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestCampfireStory();
    }
}

void UGirlSaviorCampUpgradeWidget::RequestStoryRestart()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestStoryRecovery(true);
    }
}

void UGirlSaviorCampUpgradeWidget::RequestStoryDiscard()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestStoryRecovery(false);
    }
}

void UGirlSaviorCampUpgradeWidget::OpenUpgrades()
{
    bJournalOpen = false;
    RefreshJournalTab();
    FocusAvailableAction();
}

void UGirlSaviorCampUpgradeWidget::OpenJournal()
{
    bJournalOpen = true;
    RefreshJournalTab();
    JournalTab->SetUserFocus(GetOwningPlayer());
}

void UGirlSaviorCampUpgradeWidget::ToggleHistory()
{
    bHistoryOpen = !bHistoryOpen;
    RefreshJournalTab();
}

void UGirlSaviorCampUpgradeWidget::RefreshJournalTab()
{
    using namespace GirlSavior::CampUI;
    StyleButton(*UpgradesTab, bJournalOpen ? Field : Selected);
    StyleButton(*JournalTab, bJournalOpen ? Selected : Field);
    JournalPage->SetVisibility(bJournalOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    UpgradePage->SetVisibility(bJournalOpen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    HistoryButtonLabel->SetText(bHistoryOpen ? LOCTEXT("HideHistory", "Свернуть историю") : LOCTEXT("ShowHistory", "Завершённые эпизоды"));
    JournalHistory->SetVisibility(bHistoryOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UGirlSaviorCampUpgradeWidget::SelectHealth()
{
    if (auto* Camp = GetOwningPlayer<AGirlSaviorCampPlayerController>()) Camp->SelectCampfireUpgrade(EGirlSaviorProgressionUpgrade::MaximumHealth);
}

void UGirlSaviorCampUpgradeWidget::SelectLightning()
{
    if (auto* Camp = GetOwningPlayer<AGirlSaviorCampPlayerController>()) Camp->SelectCampfireUpgrade(EGirlSaviorProgressionUpgrade::LioraChainLightning);
}

void UGirlSaviorCampUpgradeWidget::SelectTrace()
{
    if (auto* Camp = GetOwningPlayer<AGirlSaviorCampPlayerController>()) Camp->SelectCampfireUpgrade(EGirlSaviorProgressionUpgrade::LioraStaticTrace);
}

void UGirlSaviorCampUpgradeWidget::RequestPurchase()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->ConfirmProgressionPurchase();
    }
}

#undef LOCTEXT_NAMESPACE
