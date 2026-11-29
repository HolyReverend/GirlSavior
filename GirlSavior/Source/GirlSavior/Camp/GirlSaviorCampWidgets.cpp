#include "Camp/GirlSaviorCampWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Texture2D.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampWidgets"

namespace GirlSavior::CampUI
{
const FLinearColor Backdrop(0.010f, 0.012f, 0.009f, 0.69f);
const FLinearColor Panel(0.030f, 0.038f, 0.028f, 0.99f);
const FLinearColor Field(0.061f, 0.080f, 0.058f);
const FLinearColor Ink(0.88f, 0.87f, 0.77f);
const FLinearColor Muted(0.56f, 0.61f, 0.49f);
const FLinearColor Accent(0.96f, 0.66f, 0.30f);
const FLinearColor Selected(0.16f, 0.22f, 0.11f);
const FLinearColor Primary(0.60f, 0.34f, 0.12f);

// Give every dynamic text field the same camp palette and use fixed wrapping for long descriptions.
UTextBlock* Text(UWidgetTree& Tree, const FText& Value, int32 Size, const FLinearColor& Color,
    bool bBold, float WrapWidth, FName Name)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    Widget->SetText(Value);
    Widget->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
    Widget->SetColorAndOpacity(Color);
    if (WrapWidth > 0.f)
    {
        Widget->SetWrapTextAt(WrapWidth);
    }
    return Widget;
}

// All panels use the same plain brush so only color and padding distinguish them.
UBorder* Border(UWidgetTree& Tree, const FMargin& Padding, const FLinearColor& Color)
{
    auto* Widget = Tree.ConstructWidget<UBorder>();
    Widget->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
    Widget->SetBrushColor(Color);
    Widget->SetPadding(Padding);
    return Widget;
}

// Build a centered, scalable panel over an overlay that captures background clicks.
void MountModal(UWidgetTree& Tree, UWidget* Content)
{
    auto* Root = Tree.ConstructWidget<UOverlay>();
    Tree.RootWidget = Root;
    auto* BackdropSlot = Root->AddChildToOverlay(Border(Tree, FMargin(), Backdrop));
    BackdropSlot->SetHorizontalAlignment(HAlign_Fill);
    BackdropSlot->SetVerticalAlignment(VAlign_Fill);

    auto* Scale = Tree.ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFit);
    Scale->SetStretchDirection(EStretchDirection::DownOnly);
    Scale->SetContent(Content);
    auto* ContentSlot = Root->AddChildToOverlay(Scale);
    ContentSlot->SetHorizontalAlignment(HAlign_Fill);
    ContentSlot->SetVerticalAlignment(VAlign_Fill);
    ContentSlot->SetPadding(FMargin(24.f));
}

// Size each page independently so the mission and profile panels stay compact.
UBorder* MakePage(UWidgetTree& Tree, float Width, UVerticalBox*& Column)
{
    auto* Frame = Border(Tree, FMargin(1.f), FLinearColor(0.30f, 0.26f, 0.14f));
    auto* Surface = Border(Tree, FMargin(26.f, 21.f), Panel);
    Frame->SetContent(Surface);
    auto* WidthBox = Tree.ConstructWidget<USizeBox>();
    WidthBox->SetWidthOverride(Width);
    Surface->SetContent(WidthBox);
    Column = Tree.ConstructWidget<UVerticalBox>();
    WidthBox->SetContent(Column);
    return Frame;
}

// Keep primary actions and selectable cards visually distinct using their normal and hover states.
void StyleButton(UButton& Button, const FLinearColor& Color)
{
    FButtonStyle Style;
    Style.SetNormal(FSlateColorBrush(Color));
    Style.SetHovered(FSlateColorBrush(Color * FLinearColor(1.50f, 1.40f, 1.30f, 1.f)));
    Style.SetPressed(FSlateColorBrush(Color * FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));
    Style.SetDisabled(FSlateColorBrush(FLinearColor(0.083f, 0.088f, 0.070f)));
    Button.SetStyle(Style);
}

// Give action buttons stable names for editor inspection and PIE tests.
UButton* ActionButton(UWidgetTree& Tree, FName Name, const FText& Label, bool bPrimary,
    TObjectPtr<UTextBlock>* OutLabel)
{
    auto* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
    StyleButton(*Button, bPrimary ? Primary : Field);
    auto* Inset = Border(Tree, FMargin(14.f, 8.f), FLinearColor::Transparent);
    auto* LabelWidget = Text(Tree, Label, 14, Ink, true);
    Inset->SetContent(LabelWidget);
    if (OutLabel)
    {
        *OutLabel = LabelWidget;
    }
    Button->SetContent(Inset);
    return Button;
}

// Create a square image slot while preserving the card's line heights.
UImage* AddImage(UWidgetTree& Tree, UHorizontalBox& Row, float Size)
{
    auto* Box = Tree.ConstructWidget<USizeBox>();
    Box->SetWidthOverride(Size);
    Box->SetHeightOverride(Size);
    auto* Image = Tree.ConstructWidget<UImage>();
    Box->SetContent(Image);
    auto* Slot = Row.AddChildToHorizontalBox(Box);
    Slot->SetVerticalAlignment(VAlign_Center);
    return Image;
}

// Lay out a button row with a spacer between the left and right actions.
void AddActions(UWidgetTree& Tree, UVerticalBox& Column, UButton* Back, UButton* Forward)
{
    auto* Row = Tree.ConstructWidget<UHorizontalBox>();
    Row->AddChildToHorizontalBox(Back);
    if (Forward)
    {
        auto* Space = Tree.ConstructWidget<USizeBox>();
        Row->AddChildToHorizontalBox(Space)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Row->AddChildToHorizontalBox(Forward);
    }
    Column.AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
}

// Instantiate the fixed cards once. Refresh only changes their contents and selected styling.
void BuildCard(UWidgetTree& Tree, UHorizontalBox& Row, FGirlSaviorCampCardWidgets& Card, int32 Index)
{
    const FName ButtonName(*FString::Printf(TEXT("CampAbilityButton%d"), Index));
    Card.Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
    StyleButton(*Card.Button, Field);
    auto* CardSlot = Row.AddChildToHorizontalBox(Card.Button);
    CardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    CardSlot->SetPadding(FMargin(Index == 0 ? 0.f : 8.f, 0.f, 0.f, 0.f));
    auto* Inset = Border(Tree, FMargin(12.f), FLinearColor::Transparent);
    auto* ButtonSlot = CastChecked<UButtonSlot>(Card.Button->SetContent(Inset));
    ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
    ButtonSlot->SetVerticalAlignment(VAlign_Fill);
    auto* Column = Tree.ConstructWidget<UVerticalBox>();
    Inset->SetContent(Column);

    auto* Heading = Tree.ConstructWidget<UHorizontalBox>();
    Column->AddChildToVerticalBox(Heading);
    Card.Icon = AddImage(Tree, *Heading, 36.f);
    Card.Heroine = Text(Tree, FText::GetEmpty(), 14, Muted, true);
    auto* HeroineSlot = Heading->AddChildToHorizontalBox(Card.Heroine);
    HeroineSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
    HeroineSlot->SetVerticalAlignment(VAlign_Center);
    Card.Title = Text(Tree, FText::GetEmpty(), 17, Ink, true, 224.f);
    Column->AddChildToVerticalBox(Card.Title)->SetPadding(FMargin(0.f, 9.f, 0.f, 0.f));
    Card.Details = Text(Tree, FText::GetEmpty(), 13, Accent, true, 224.f);
    Column->AddChildToVerticalBox(Card.Details)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
    Card.Description = Text(Tree, FText::GetEmpty(), 12, Ink, false, 224.f);
    Column->AddChildToVerticalBox(Card.Description)->SetPadding(FMargin(0.f, 7.f, 0.f, 0.f));
    Column->AddChildToVerticalBox(Tree.ConstructWidget<USizeBox>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Card.Action = Text(Tree, FText::GetEmpty(), 13, Muted, true);
    Column->AddChildToVerticalBox(Card.Action)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
}

// Render a card directly from its owner and skill definitions.
void RenderCard(FGirlSaviorCampCardWidgets& Card, const FGirlSaviorCampCardView* Offer)
{
    Card.Button->SetVisibility(Offer ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Card.AbilityId = Offer ? Offer->AbilityId : NAME_None;
    if (!Offer)
    {
        return;
    }
    Card.Heroine->SetText(Offer->HeroineName);
    Card.Title->SetText(Offer->Title);
    Card.Details->SetText(Offer->Details);
    Card.Description->SetText(Offer->Description);
    Card.Icon->SetBrushFromTexture(Offer->Icon);
    Card.Action->SetText(Offer->bSelected ? LOCTEXT("RemoveCard", "Убрать") : LOCTEXT("ChooseCard", "Выбрать"));
    Card.Action->SetColorAndOpacity(Offer->bSelected ? Accent : Muted);
    StyleButton(*Card.Button, Offer->bSelected ? Selected : Field);
}
}

// Position the non-interactive prompt near the lower edge without covering the hero.
TSharedRef<SWidget> UGirlSaviorCampPromptWidget::RebuildWidget()
{
    using namespace GirlSavior::CampUI;
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
        WidgetTree->RootWidget = Root;
        auto* Plate = Border(*WidgetTree, FMargin(16.f, 8.f), Panel);
        PromptText = Text(*WidgetTree, CurrentPrompt, 15, Accent, true, 0.f, TEXT("CampPromptText"));
        Plate->SetContent(PromptText);
        auto* PromptSlot = Root->AddChildToCanvas(Plate);
        PromptSlot->SetAnchors(FAnchors(0.5f, 0.89f));
        PromptSlot->SetAlignment(FVector2D(0.5, 0.5));
        PromptSlot->SetAutoSize(true);
        SetVisibility(CurrentPrompt.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
    return Super::RebuildWidget();
}

// Update the prompt text and ensure it never intercepts gameplay clicks.
void UGirlSaviorCampPromptWidget::SetPrompt(const FText& Prompt)
{
    CurrentPrompt = Prompt;
    if (PromptText)
    {
        PromptText->SetText(CurrentPrompt);
    }
    SetVisibility(CurrentPrompt.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    OnPromptChanged(CurrentPrompt);
}

// Handle Esc before a focused child button can consume it.
FReply UGirlSaviorCampModalWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
    if (KeyEvent.GetKey() == EKeys::Escape)
    {
        if (!KeyEvent.IsRepeat())
        {
            RequestBack();
        }
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, KeyEvent);
}

// Use the same back operation for a button or a key.
void UGirlSaviorCampModalWidget::RequestBack()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestBack();
    }
}

TSharedRef<SWidget> UGirlSaviorExpeditionCardWidget::RebuildWidget()
{
    using namespace GirlSavior::CampUI;
    if (!WidgetTree || WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }

    UWidgetTree& Tree = *WidgetTree;
    FocusOutline = Border(Tree, FMargin(2.f), FLinearColor::Transparent);
    Tree.RootWidget = FocusOutline;
    SelectionOutline = Border(Tree, FMargin(2.f), Muted);
    FocusOutline->SetContent(SelectionOutline);
    ActivationButton = Tree.ConstructWidget<UButton>();
    StyleButton(*ActivationButton, Field);
    ActivationButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ActivateCard);
    SelectionOutline->SetContent(ActivationButton);
    auto* Inset = Border(Tree, FMargin(12.f), FLinearColor::Transparent);
    ActivationButton->SetContent(Inset);

    auto* CardColumn = Tree.ConstructWidget<UVerticalBox>();
    Inset->SetContent(CardColumn);
    auto* Summary = Tree.ConstructWidget<UHorizontalBox>();
    CardColumn->AddChildToVerticalBox(Summary);
    LocationImage = AddImage(Tree, *Summary, 84.f);
    auto* TitleColumn = Tree.ConstructWidget<UVerticalBox>();
    auto* TitleSlot = Summary->AddChildToHorizontalBox(TitleColumn);
    TitleSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
    TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    CardTitle = Text(Tree, FText::GetEmpty(), 19, Ink, true);
    TitleColumn->AddChildToVerticalBox(CardTitle);
    CardDescription = Text(Tree, FText::GetEmpty(), 14, Ink);
    TitleColumn->AddChildToVerticalBox(CardDescription)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

    CardEnemies = Text(Tree, FText::GetEmpty(), 13, Muted);
    CardColumn->AddChildToVerticalBox(CardEnemies)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
    auto* RewardRow = Tree.ConstructWidget<UHorizontalBox>();
    CardColumn->AddChildToVerticalBox(RewardRow)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
    RewardImage = AddImage(Tree, *RewardRow, 22.f);
    CardReward = Text(Tree, FText::GetEmpty(), 14, Accent, true);
    auto* RewardTextSlot = RewardRow->AddChildToHorizontalBox(CardReward);
    RewardTextSlot->SetVerticalAlignment(VAlign_Center);
    RewardTextSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
    RewardTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    CardStatus = Text(Tree, FText::GetEmpty(), 13, Accent, true);
    CardColumn->AddChildToVerticalBox(CardStatus)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

    for (UTextBlock* Label : {CardTitle.Get(), CardDescription.Get(), CardEnemies.Get(), CardReward.Get(), CardStatus.Get()})
    {
        Label->SetAutoWrapText(true);
    }
    RefreshCardContent();
    return Super::RebuildWidget();
}

void UGirlSaviorExpeditionCardWidget::SetCardView(const FGirlSaviorExpeditionCardView& View, bool bSelected)
{
    CardView = View;
    bIsSelected = bSelected;
    RefreshCardContent();
}

void UGirlSaviorExpeditionCardWidget::RefreshCardContent()
{
    if (!CardTitle)
    {
        return;
    }
    const auto SetOptionalLabel = [](UTextBlock& Label, const FText& Value)
    {
        Label.SetText(Value);
        Label.SetVisibility(Value.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    };
    CardTitle->SetText(CardView.DisplayName);
    SetOptionalLabel(*CardDescription, CardView.Description);
    SetOptionalLabel(*CardEnemies, CardView.EnemyLabels.IsEmpty() ? FText::GetEmpty()
        : FText::Format(LOCTEXT("ExpeditionEnemies", "Враги · {0}"), FText::Join(LOCTEXT("EnemySeparator", ", "), CardView.EnemyLabels)));
    SetOptionalLabel(*CardReward, CardView.RewardName.IsEmpty() ? FText::GetEmpty()
        : FText::Format(CardView.Status == EGirlSaviorExpeditionCardStatus::Completed
            ? LOCTEXT("ExpeditionRewardOwned", "Получено · {0}") : LOCTEXT("ExpeditionReward", "Награда · {0}"),
            CardView.RewardName));
    SetOptionalLabel(*CardStatus, CardView.StatusText);
    LocationImage->SetBrushFromTexture(CardView.LocationIcon);
    RewardImage->SetBrushFromTexture(CardView.RewardIcon);
    LocationImage->GetParent()->SetVisibility(CardView.LocationIcon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    RewardImage->GetParent()->SetVisibility(CardView.RewardIcon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    RefreshOutline();
}

void UGirlSaviorExpeditionCardWidget::RefreshOutline()
{
    using namespace GirlSavior::CampUI;
    if (FocusOutline && SelectionOutline)
    {
        SelectionOutline->SetBrushColor(bIsSelected ? Accent : Field);
        FocusOutline->SetBrushColor(bHasKeyboardFocus ? Ink : FLinearColor::Transparent);
    }
}

void UGirlSaviorExpeditionCardWidget::NativeOnAddedToFocusPath(const FFocusEvent& FocusEvent)
{
    Super::NativeOnAddedToFocusPath(FocusEvent);
    bHasKeyboardFocus = true;
    RefreshOutline();
}

void UGirlSaviorExpeditionCardWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& FocusEvent)
{
    Super::NativeOnRemovedFromFocusPath(FocusEvent);
    bHasKeyboardFocus = false;
    RefreshOutline();
}

void UGirlSaviorExpeditionCardWidget::ActivateCard()
{
    if (!CardView.MissionId.IsNone())
    {
        OnActivated.Broadcast(CardView.MissionId);
    }
}

// Build both table pages and bind their commands once for this widget instance.
TSharedRef<SWidget> UGirlSaviorCampPreparationWidget::RebuildWidget()
{
    using namespace GirlSavior::CampUI;
    SetIsFocusable(true);
    if (!WidgetTree || WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }

    UWidgetTree& Tree = *WidgetTree;
    PageSwitcher = Tree.ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("CampPageSwitcher"));
    MountModal(Tree, PageSwitcher);

    UVerticalBox* MissionColumn = nullptr;
    PageSwitcher->AddChild(MakePage(Tree, MissionCardAreaWidth, MissionColumn));
    MissionPageWidth = CastChecked<USizeBox>(MissionColumn->GetParent());
    MissionColumn->AddChildToVerticalBox(Text(Tree, LOCTEXT("TableTitle", "Стол экспедиций"), 29, Ink, true));
    LegacyMissionPlate = Border(Tree, FMargin(15.f, 12.f), Field);
    MissionColumn->AddChildToVerticalBox(LegacyMissionPlate)->SetPadding(FMargin(0.f, 13.f, 0.f, 0.f));
    auto* MissionBody = Tree.ConstructWidget<UVerticalBox>();
    LegacyMissionPlate->SetContent(MissionBody);
    MissionName = Text(Tree, FText::GetEmpty(), 19, Accent, true, 390.f, TEXT("CampMissionName"));
    MissionDescription = Text(Tree, FText::GetEmpty(), 14, Ink, false, 390.f);
    MissionBody->AddChildToVerticalBox(MissionName);
    MissionBody->AddChildToVerticalBox(MissionDescription)->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));
    auto* ScrollHeight = Tree.ConstructWidget<USizeBox>();
    ScrollHeight->SetMaxDesiredHeight(345.f);
    MissionColumn->AddChildToVerticalBox(ScrollHeight)->SetPadding(FMargin(0.f, 13.f, 0.f, 0.f));
    MissionScroll = Tree.ConstructWidget<UScrollBox>();
    MissionScroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll);
    MissionScroll->SetNavigationDestination(EDescendantScrollDestination::IntoView);
    ScrollHeight->SetContent(MissionScroll);
    MissionGrid = Tree.ConstructWidget<UUniformGridPanel>();
    MissionGrid->SetSlotPadding(FMargin(4.f));
    MissionScroll->AddChild(MissionGrid);
    MissionScroll->SetVisibility(ESlateVisibility::Collapsed);
    MissionStatus = Text(Tree, FText::GetEmpty(), 13, Accent, false, 430.f, TEXT("CampMissionStatus"));
    MissionColumn->AddChildToVerticalBox(MissionStatus)->SetPadding(FMargin(0.f, 7.f, 0.f, 0.f));
    MissionStatus->SetVisibility(ESlateVisibility::Collapsed);
    MissionWeaponsButton = ActionButton(Tree, TEXT("MissionWeaponsButton"), FText::GetEmpty(), false, &MissionWeaponActionLabel);
    MissionWeaponsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestWeaponLoadout);
    ConfigureButton = ActionButton(Tree, TEXT("MissionConfigureButton"), LOCTEXT("Configure", "Настроить вылазку"), true);
    MissionBackButton = ActionButton(Tree, TEXT("MissionBackButton"), LOCTEXT("Back", "Назад"));
    ConfigureButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestPreparationPage);
    MissionBackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    auto* MissionActions = Tree.ConstructWidget<UHorizontalBox>();
    MissionActions->AddChildToHorizontalBox(MissionBackButton);
    for (UButton* Action : {MissionWeaponsButton.Get(), ConfigureButton.Get()})
    {
        MissionActions->AddChildToHorizontalBox(Tree.ConstructWidget<USizeBox>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        MissionActions->AddChildToHorizontalBox(Action);
    }
    MissionColumn->AddChildToVerticalBox(MissionActions)->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));

    UVerticalBox* PreparationColumn = nullptr;
    PageSwitcher->AddChild(MakePage(Tree, 810.f, PreparationColumn));
    PreparationColumn->AddChildToVerticalBox(Text(Tree, LOCTEXT("PreparationTitle", "Подготовка вылазки"), 29, Ink, true));
    PreparationMissionName = Text(Tree, FText::GetEmpty(), 17, Accent, true);
    PreparationColumn->AddChildToVerticalBox(PreparationMissionName)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    auto* WeaponsRow = Tree.ConstructWidget<UHorizontalBox>();
    PreparationColumn->AddChildToVerticalBox(WeaponsRow)->SetPadding(FMargin(0.f, 11.f, 0.f, 0.f));
    PreparationWeaponsButton = ActionButton(Tree, TEXT("PreparationWeaponsButton"), FText::GetEmpty(), false,
        &PreparationWeaponActionLabel);
    PreparationWeaponsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestWeaponLoadout);
    WeaponsRow->AddChildToHorizontalBox(PreparationWeaponsButton)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
    WeaponSlotPreviews.SetNum(3);
    for (int32 Index = 0; Index < WeaponSlotPreviews.Num(); ++Index)
    {
        auto* Plate = Border(Tree, FMargin(8.f, 6.f), Field);
        WeaponSlotPreviews[Index] = Text(Tree, FText::GetEmpty(), 13, Ink, true, 130.f);
        Plate->SetContent(WeaponSlotPreviews[Index]);
        auto* PreviewCell = WeaponsRow->AddChildToHorizontalBox(Plate);
        PreviewCell->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        PreviewCell->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
    }

    auto* CardsRow = Tree.ConstructWidget<UHorizontalBox>();
    PreparationColumn->AddChildToVerticalBox(CardsRow)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    CardWidgets.SetNum(3);
    for (int32 Index = 0; Index < CardWidgets.Num(); ++Index)
    {
        BuildCard(Tree, *CardsRow, CardWidgets[Index], Index);
    }
    CardWidgets[0].Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFirstCard);
    CardWidgets[1].Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSecondCard);
    CardWidgets[2].Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleThirdCard);

    auto* SlotsRow = Tree.ConstructWidget<UHorizontalBox>();
    PreparationColumn->AddChildToVerticalBox(SlotsRow)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    SelectionSlots.SetNum(2);
    for (int32 Index = 0; Index < SelectionSlots.Num(); ++Index)
    {
        auto* SlotPlate = Border(Tree, FMargin(12.f, 7.f), Field);
        const FName SlotName(*FString::Printf(TEXT("CampSlot%d"), Index));
        SelectionSlots[Index] = Text(Tree, FText::GetEmpty(), 13, Ink, true, 248.f, SlotName);
        SlotPlate->SetContent(SelectionSlots[Index]);
        auto* SelectionPlateSlot = SlotsRow->AddChildToHorizontalBox(SlotPlate);
        SelectionPlateSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
        SelectionPlateSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
    SelectionCount = Text(Tree, FText::GetEmpty(), 14, Accent, true, 0.f, TEXT("CampSelectionCount"));
    SlotsRow->AddChildToHorizontalBox(SelectionCount)->SetVerticalAlignment(VAlign_Center);
    SelectionStatus = Text(Tree, FText::GetEmpty(), 13, Accent, false, 790.f, TEXT("CampSelectionStatus"));
    auto* StatusBox = Tree.ConstructWidget<USizeBox>();
    StatusBox->SetMinDesiredHeight(17.f);
    StatusBox->SetContent(SelectionStatus);
    PreparationColumn->AddChildToVerticalBox(StatusBox)->SetPadding(FMargin(0.f, 7.f, 0.f, 0.f));
    auto* PreparationBack = ActionButton(Tree, TEXT("PreparationBackButton"), LOCTEXT("BackToMissions", "К выбору вылазки"));
    LaunchButton = ActionButton(Tree, TEXT("LaunchButton"), LOCTEXT("Launch", "Отправиться"), true);
    PreparationBack->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    LaunchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestLaunch);
    LaunchButton->SetIsEnabled(false);
    AddActions(Tree, *PreparationColumn, PreparationBack, LaunchButton);
    ReconcileExpeditionCards();
    return Super::RebuildWidget();
}

// Render ordered offers and selected slots from the controller's validated draft view.
void UGirlSaviorCampPreparationWidget::Refresh(const UGirlSaviorCampDefinition& Catalog,
    const FText& SelectedMissionName, const FText& SelectedMissionDescription,
    TConstArrayView<FName> SelectedIds, bool bShowPreparation, bool bValidSelection, const FText& Status,
    TConstArrayView<FText> WeaponSlotLabels, const FText& WeaponActionLabel, bool bEnableWeaponAction, bool bCanPrepare)
{
    using namespace GirlSavior::CampUI;
    CurrentMissionName = SelectedMissionName;
    CurrentMissionDescription = SelectedMissionDescription;
    CurrentSelection.Reset(SelectedIds.Num());
    CurrentSelection.Append(SelectedIds.GetData(), SelectedIds.Num());
    CurrentWeaponSlots.Reset(WeaponSlotLabels.Num());
    CurrentWeaponSlots.Append(WeaponSlotLabels.GetData(), WeaponSlotLabels.Num());
    CurrentOffers.Reset(Catalog.AvailableAbilityIds.Num());
    for (const FName AbilityId : Catalog.AvailableAbilityIds)
    {
        const FGirlSaviorSupportOffer Offer = Catalog.FindOffer(AbilityId);
        if (Offer.Ability && Offer.Heroine)
        {
            CurrentOffers.Add({AbilityId, Offer.Heroine->DisplayName, Offer.Ability->DisplayName,
                Offer.Ability->BuildDetailsText(), Offer.Ability->Description, Offer.Ability->Icon, SelectedIds.Contains(AbilityId)});
        }
    }
    if (!PageSwitcher)
    {
        OnPreparationRefreshed(bShowPreparation, bValidSelection, Status);
        return;
    }

    PageSwitcher->SetActiveWidgetIndex(bShowPreparation ? 1 : 0);
    MissionName->SetText(CurrentMissionName);
    MissionDescription->SetText(CurrentMissionDescription);
    PreparationMissionName->SetText(CurrentMissionName);
    LegacyMissionPlate->SetVisibility(!Catalog.ExpeditionCatalog && !CurrentMissionName.IsEmpty()
        ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    const bool bMissionError = !bShowPreparation && !Status.IsEmpty();
    MissionStatus->SetText(Status);
    MissionStatus->SetVisibility(bMissionError ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    ConfigureButton->SetIsEnabled(bCanPrepare);
    MissionWeaponActionLabel->SetText(WeaponActionLabel);
    PreparationWeaponActionLabel->SetText(WeaponActionLabel);
    MissionWeaponsButton->SetIsEnabled(bEnableWeaponAction);
    PreparationWeaponsButton->SetIsEnabled(bEnableWeaponAction);
    for (int32 Index = 0; Index < WeaponSlotPreviews.Num(); ++Index)
    {
        WeaponSlotPreviews[Index]->SetText(WeaponSlotLabels.IsValidIndex(Index) ? WeaponSlotLabels[Index] : FText::GetEmpty());
    }
    for (int32 Index = 0; Index < CardWidgets.Num(); ++Index)
    {
        RenderCard(CardWidgets[Index], CurrentOffers.IsValidIndex(Index) ? &CurrentOffers[Index] : nullptr);
    }

    for (int32 Index = 0; Index < SelectionSlots.Num(); ++Index)
    {
        const auto Offer = SelectedIds.IsValidIndex(Index) ? Catalog.FindOffer(SelectedIds[Index]) : FGirlSaviorSupportOffer{};
        const FText SlotName = Offer.Ability ? Offer.Ability->DisplayName : LOCTEXT("EmptySlot", "Пусто");
        SelectionSlots[Index]->SetText(FText::Format(LOCTEXT("SlotText", "Слот {0} · {1}"), FText::AsNumber(Index + 1), SlotName));
    }
    SelectionCount->SetText(FText::Format(LOCTEXT("SelectedCount", "Выбрано {0} из 2"), FText::AsNumber(SelectedIds.Num())));
    SelectionStatus->SetText(Status);
    LaunchButton->SetIsEnabled(bValidSelection);
    OnPreparationRefreshed(bShowPreparation, bValidSelection, Status);
}

void UGirlSaviorCampPreparationWidget::RefreshExpeditionCards(TConstArrayView<FGirlSaviorExpeditionCardView> Views,
    FName SelectedMissionId)
{
    ExpeditionCardViews.Reset(Views.Num());
    ExpeditionCardViews.Append(Views.GetData(), Views.Num());
    SelectedExpeditionMissionId = SelectedMissionId;
    ReconcileExpeditionCards();
}

void UGirlSaviorCampPreparationWidget::ReconcileExpeditionCards()
{
    if (!MissionGrid)
    {
        return;
    }
    bool bSameCardOrder = ExpeditionCards.Num() == ExpeditionCardViews.Num();
    for (int32 Index = 0; bSameCardOrder && Index < ExpeditionCards.Num(); ++Index)
    {
        bSameCardOrder = ExpeditionCards[Index]->GetCardView().MissionId == ExpeditionCardViews[Index].MissionId;
    }
    if (!bSameCardOrder)
    {
        MissionGrid->ClearChildren();
        ExpeditionCards.Reset(ExpeditionCardViews.Num());
        UClass* CardClass = ExpeditionCardClass.Get();
        if (!CardClass)
        {
            CardClass = UGirlSaviorExpeditionCardWidget::StaticClass();
        }
        for (int32 Index = 0; Index < ExpeditionCardViews.Num(); ++Index)
        {
            auto* Card = CreateWidget<UGirlSaviorExpeditionCardWidget>(this, CardClass);
            if (!ensure(Card))
            {
                break;
            }
            Card->OnActivated.AddUObject(this, &ThisClass::HandleExpeditionCardActivated);
            ExpeditionCards.Add(Card);
            auto* CardSlot = MissionGrid->AddChildToUniformGrid(Card, Index / MissionColumns, Index % MissionColumns);
            CardSlot->SetHorizontalAlignment(HAlign_Fill);
            CardSlot->SetVerticalAlignment(VAlign_Fill);
        }
    }
    for (int32 Index = 0; Index < ExpeditionCards.Num(); ++Index)
    {
        const auto& View = ExpeditionCardViews[Index];
        ExpeditionCards[Index]->SetCardView(View, View.MissionId == SelectedExpeditionMissionId);
    }
    MissionScroll->SetVisibility(ExpeditionCards.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
}

void UGirlSaviorCampPreparationWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    if (!MissionPageWidth || !PageSwitcher || PageSwitcher->GetActiveWidgetIndex() != 0)
    {
        return;
    }
    const float CardAreaWidth = ExpeditionCards.IsEmpty() ? 450.f
        : FMath::Clamp(static_cast<float>(Geometry.GetLocalSize().X) - 104.f, 300.f, 860.f);
    if (!FMath::IsNearlyEqual(MissionCardAreaWidth, CardAreaWidth, 0.5f))
    {
        MissionCardAreaWidth = CardAreaWidth;
        MissionPageWidth->SetWidthOverride(MissionCardAreaWidth);
        UpdateExpeditionCardColumns();
    }
}

void UGirlSaviorCampPreparationWidget::UpdateExpeditionCardColumns()
{
    const int32 Columns = MissionCardAreaWidth >= 720.f ? 2 : 1;
    if (Columns == MissionColumns)
    {
        return;
    }
    MissionColumns = Columns;
    for (int32 Index = 0; Index < ExpeditionCards.Num(); ++Index)
    {
        auto* CardSlot = CastChecked<UUniformGridSlot>(ExpeditionCards[Index]->Slot);
        CardSlot->SetRow(Index / MissionColumns);
        CardSlot->SetColumn(Index % MissionColumns);
    }
}

UGirlSaviorExpeditionCardWidget* UGirlSaviorCampPreparationWidget::GetExpeditionCard(FName MissionId) const
{
    const auto* Card = ExpeditionCards.FindByPredicate([MissionId](const UGirlSaviorExpeditionCardWidget* Candidate)
    {
        return Candidate && Candidate->GetCardView().MissionId == MissionId;
    });
    return Card ? Card->Get() : nullptr;
}

void UGirlSaviorCampPreparationWidget::FocusMissionSelection()
{
    auto* Card = GetExpeditionCard(SelectedExpeditionMissionId);
    if (!Card && !ExpeditionCards.IsEmpty())
    {
        Card = ExpeditionCards[0];
    }
    if (auto* Owner = GetOwningPlayer())
    {
        auto* CardButton = Card ? Card->GetActivationButton() : nullptr;
        UWidget* FocusTarget = CardButton ? CardButton : MissionBackButton.Get();
        (FocusTarget ? FocusTarget : this)->SetUserFocus(Owner);
        if (Card && MissionScroll)
        {
            MissionScroll->ScrollWidgetIntoView(Card, false, EDescendantScrollDestination::IntoView);
        }
    }
}

void UGirlSaviorCampPreparationWidget::HandleExpeditionCardActivated(FName MissionId)
{
    if (auto* Controller = Cast<AGirlSaviorCampPlayerController>(GetOwningPlayer()))
    {
        FText Error;
        Controller->TrySelectExpeditionMission(MissionId, Error);
    }
}

UButton* UGirlSaviorCampPreparationWidget::GetWeaponEntryButton(bool bShowPreparation) const
{
    return bShowPreparation ? PreparationWeaponsButton.Get() : MissionWeaponsButton.Get();
}

// Return keyboard focus to the action that opened the weapon page.
void UGirlSaviorCampPreparationWidget::FocusWeaponEntry(bool bShowPreparation)
{
    auto* Entry = GetWeaponEntryButton(bShowPreparation);
    if (auto* Controller = GetOwningPlayer())
    {
        (Entry && Entry->GetIsEnabled() ? static_cast<UWidget*>(Entry) : this)->SetUserFocus(Controller);
    }
}

void UGirlSaviorCampPreparationWidget::RequestWeaponLoadout()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->OpenWeaponLoadout();
    }
}

// A recoverable request can be retried with the keyboard without navigating again.
void UGirlSaviorCampPreparationWidget::FocusAfterLaunchFailure()
{
    if (auto* Controller = GetOwningPlayer())
    {
        if (LaunchButton && LaunchButton->GetIsEnabled())
        {
            LaunchButton->SetUserFocus(Controller);
        }
        else if (!HasFocusedDescendants())
        {
            SetUserFocus(Controller);
        }
    }
}

// Request a page transition without mutating the draft from the widget.
void UGirlSaviorCampPreparationWidget::RequestPreparationPage()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->OpenPreparationPage();
    }
}

// Pass the stable ability ID back to the controller for admission.
void UGirlSaviorCampPreparationWidget::RequestAbility(FName AbilityId)
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->ToggleAbility(AbilityId);
    }
}

// Let the controller run its final validation and report the result.
void UGirlSaviorCampPreparationWidget::RequestLaunch()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestLaunch();
    }
}

// A card's fixed position is mapped to the current authored offer at click time.
void UGirlSaviorCampPreparationWidget::RequestCard(int32 Index)
{
    if (CardWidgets.IsValidIndex(Index) && !CardWidgets[Index].AbilityId.IsNone())
    {
        RequestAbility(CardWidgets[Index].AbilityId);
    }
}

// Wiring the individual buttons once avoids rebinding on every refresh.
void UGirlSaviorCampPreparationWidget::HandleFirstCard()
{
    RequestCard(0);
}

void UGirlSaviorCampPreparationWidget::HandleSecondCard()
{
    RequestCard(1);
}

void UGirlSaviorCampPreparationWidget::HandleThirdCard()
{
    RequestCard(2);
}

TSharedRef<SWidget> UGirlSaviorCampRecoveryWidget::RebuildWidget()
{
    using namespace GirlSavior::CampUI;
    SetIsFocusable(true);
    if (!WidgetTree || WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }

    UWidgetTree& Tree = *WidgetTree;
    UVerticalBox* Column = nullptr;
    MountModal(Tree, MakePage(Tree, 455.f, Column));
    Column->AddChildToVerticalBox(Text(Tree, LOCTEXT("RecoveryTitle", "Восстановление сохранения"), 25, Ink, true));
    OfferStatus = Text(Tree, FText::GetEmpty(), 16, Ink, false, 455.f, TEXT("CampRecoveryStatus"));
    Column->AddChildToVerticalBox(OfferStatus)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
    CancelButton = ActionButton(Tree, TEXT("CampCancelRecoveryButton"), LOCTEXT("CancelRecovery", "Отмена"));
    CancelButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    auto* RecoverButton = ActionButton(Tree, TEXT("CampConfirmRecoveryButton"), LOCTEXT("ConfirmRecovery", "Восстановить"), true);
    RecoverButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestRecovery);
    AddActions(Tree, *Column, CancelButton, RecoverButton);
    return Super::RebuildWidget();
}

void UGirlSaviorCampRecoveryWidget::ShowOffer(const FText& Status)
{
    OfferStatus->SetText(Status);
    FocusCancelAction();
}

void UGirlSaviorCampRecoveryWidget::FocusCancelAction()
{
    if (CancelButton)
    {
        CancelButton->SetUserFocus(GetOwningPlayer());
    }
}

void UGirlSaviorCampRecoveryWidget::RequestRecovery()
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->ConfirmCampaignRecovery();
    }
}

// The profile keeps the same focus and back behavior as the table without any loadout actions.
TSharedRef<SWidget> UGirlSaviorCampHeroineInfoWidget::RebuildWidget()
{
    using namespace GirlSavior::CampUI;
    SetIsFocusable(true);
    if (!WidgetTree || WidgetTree->RootWidget)
    {
        return Super::RebuildWidget();
    }

    UWidgetTree& Tree = *WidgetTree;
    UVerticalBox* Column = nullptr;
    MountModal(Tree, MakePage(Tree, 455.f, Column));
    auto* Heading = Tree.ConstructWidget<UHorizontalBox>();
    Column->AddChildToVerticalBox(Heading);
    Portrait = AddImage(Tree, *Heading, 54.f);
    auto* Headline = Tree.ConstructWidget<UVerticalBox>();
    auto* HeadingSlot = Heading->AddChildToHorizontalBox(Headline);
    HeadingSlot->SetVerticalAlignment(VAlign_Center);
    Name = Text(Tree, FText::GetEmpty(), 27, Ink, true, 0.f, TEXT("CampHeroineName"));
    Role = Text(Tree, FText::GetEmpty(), 14, Accent, true);
    Headline->AddChildToVerticalBox(Name);
    Headline->AddChildToVerticalBox(Role)->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
    Description = Text(Tree, FText::GetEmpty(), 16, Ink, false, 450.f);
    Column->AddChildToVerticalBox(Description)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
    auto* SkillPlate = Border(Tree, FMargin(12.f, 9.f), Field);
    Skill = Text(Tree, FText::GetEmpty(), 14, Accent, true, 420.f);
    SkillPlate->SetContent(Skill);
    Column->AddChildToVerticalBox(SkillPlate)->SetPadding(FMargin(0.f, 13.f, 0.f, 0.f));
    auto* Back = ActionButton(Tree, TEXT("HeroineBackButton"), LOCTEXT("Back", "Назад"));
    Back->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    AddActions(Tree, *Column, Back, nullptr);
    return Super::RebuildWidget();
}

// Show the authored portrait when provided and use the active skill icon for placeholder profiles.
void UGirlSaviorCampHeroineInfoWidget::SetHeroine(const UGirlSaviorHeroineDefinition& Heroine,
    const UGirlSaviorSupportAbilityDefinition* Ability)
{
    if (!Name)
    {
        OnHeroineShown(&Heroine, Ability);
        return;
    }
    Name->SetText(Heroine.DisplayName);
    Role->SetText(Heroine.SupportRole);
    Description->SetText(Heroine.Description);
    UTexture2D* Icon = Heroine.Portrait ? Heroine.Portrait.Get() : (Ability ? Ability->Icon.Get() : nullptr);
    Portrait->SetBrushFromTexture(Icon);
    Portrait->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    Skill->SetText(Ability
        ? FText::Format(LOCTEXT("HeroineSkill", "{0}\n{1}"), Ability->DisplayName, Ability->BuildDetailsText())
        : LOCTEXT("NoHeroineSkill", "Нет доступного умения"));
    OnHeroineShown(&Heroine, Ability);
}

#undef LOCTEXT_NAMESPACE
