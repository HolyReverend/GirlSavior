#include "Camp/GirlSaviorCampWidgets.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Algo/Count.h"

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
#include "Components/ScaleBoxSlot.h"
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

void RenderRescueSummary(UWidgetTree& Tree, UVerticalBox& SummaryPanel, const FGirlSaviorRescueCardView& Rescue, float WrapWidth)
{
    SummaryPanel.ClearChildren();
    SummaryPanel.SetVisibility(Rescue.HeroineName.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    if (Rescue.HeroineName.IsEmpty())
    {
        return;
    }

    auto* Heading = Tree.ConstructWidget<UHorizontalBox>();
    SummaryPanel.AddChildToVerticalBox(Heading);
    if (Rescue.HeroinePortrait)
    {
        auto* Portrait = AddImage(Tree, *Heading, 42.f);
        Portrait->SetBrushFromTexture(Rescue.HeroinePortrait);
    }
    auto* Name = Text(Tree, Rescue.HeroineName, 17, Accent, true,
        WrapWidth - (Rescue.HeroinePortrait ? 50.f : 0.f));
    auto* NameSlot = Heading->AddChildToHorizontalBox(Name);
    NameSlot->SetVerticalAlignment(VAlign_Center);
    if (Rescue.HeroinePortrait)
    {
        NameSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
    }

    SummaryPanel.AddChildToVerticalBox(Text(Tree, LOCTEXT("FixedRescueAwards", "За эвакуацию"), 14, Accent, true))
        ->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    const auto AddAwardGroup = [&Tree, &SummaryPanel, WrapWidth](const FText& Label, const TArray<FText>& Awards)
    {
        if (!Awards.IsEmpty())
        {
            const FText List = FText::Join(LOCTEXT("RescueMaterialsSeparator", ", "), Awards);
            SummaryPanel.AddChildToVerticalBox(Text(Tree,
                FText::Format(LOCTEXT("RescueAwardGroup", "{0} · {1}"), Label, List), 14, Ink, false, WrapWidth));
        }
    };
    AddAwardGroup(LOCTEXT("RescueUpgradeAwards", "Улучшения"), Rescue.UpgradeAwards);
    AddAwardGroup(LOCTEXT("RescueConstructionAwards", "Строительство"), Rescue.ConstructionAwards);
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
    auto AddAbility = [&](TObjectPtr<UImage>& Icon, TObjectPtr<UTextBlock>& Title)
    {
        auto* AbilityRow = Tree.ConstructWidget<UHorizontalBox>();
        Column->AddChildToVerticalBox(AbilityRow)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
        Icon = AddImage(Tree, *AbilityRow, 23.f);
        Title = Text(Tree, FText::GetEmpty(), 14, Ink, true, 184.f);
        auto* TitleSlot = AbilityRow->AddChildToHorizontalBox(Title);
        TitleSlot->SetPadding(FMargin(7.f, 0.f, 0.f, 0.f));
        TitleSlot->SetVerticalAlignment(VAlign_Center);
    };
    AddAbility(Card.ActiveIcon, Card.Title);
    AddAbility(Card.PassiveIcon, Card.PassiveTitle);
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
    Card.Title->SetText(Offer->ActiveTitle);
    Card.PassiveTitle->SetText(Offer->PassiveTitle);
    Card.ActiveIcon->SetBrushFromTexture(Offer->ActiveIcon);
    Card.PassiveIcon->SetBrushFromTexture(Offer->PassiveIcon);
    Card.Details->SetText(Offer->Details);
    Card.Description->SetText(Offer->Description);
    Card.Icon->SetBrushFromTexture(Offer->Icon);
    Card.Action->SetText(Offer->bSelected ? LOCTEXT("SelectedSupportCard", "В составе") : LOCTEXT("InspectSupportCard", "Выбрать слот"));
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
        PromptText = Text(*WidgetTree, CurrentPrompt, 18, Accent, true, 960.f, TEXT("CampPromptText"));
        PromptText->SetJustification(ETextJustify::Center);
        PromptText->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
        Plate->SetContent(PromptText);
        auto* Fit = WidgetTree->ConstructWidget<UScaleBox>();
        Fit->SetStretch(EStretch::ScaleToFit);
        Fit->SetStretchDirection(EStretchDirection::DownOnly);
        auto* PlateSlot = CastChecked<UScaleBoxSlot>(Fit->AddChild(Plate));
        PlateSlot->SetHorizontalAlignment(HAlign_Center);
        PlateSlot->SetVerticalAlignment(VAlign_Bottom);
        auto* PromptSlot = Root->AddChildToCanvas(Fit);
        PromptSlot->SetAnchors(FAnchors(0.03f, 0.65f, 0.97f, 0.96f));
        PromptSlot->SetOffsets(FMargin(0.f));
        SetVisibility(CurrentPrompt.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
    return Super::RebuildWidget();
}

// Update the prompt text and ensure it never intercepts gameplay clicks.
void UGirlSaviorCampPromptWidget::SetPrompt(const FText& Prompt)
{
    if (CurrentPrompt.EqualTo(Prompt)) return;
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
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>(); Controller && Controller->GetModalWidget() == this)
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
    RescueSummary = Tree.ConstructWidget<UVerticalBox>();
    CardColumn->AddChildToVerticalBox(RescueSummary)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
    CardStatus = Text(Tree, FText::GetEmpty(), 13, Accent, true);
    CardColumn->AddChildToVerticalBox(CardStatus)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

    RefreshCardWrapping();
    RefreshCardContent();
    return Super::RebuildWidget();
}

void UGirlSaviorExpeditionCardWidget::SetCardLayoutWidth(float Width)
{
    if (!FMath::IsNearlyEqual(CardLayoutWidth, Width, 0.5f))
    {
        CardLayoutWidth = Width;
        RefreshCardWrapping();
        if (RescueSummary)
        {
            GirlSavior::CampUI::RenderRescueSummary(*WidgetTree, *RescueSummary, CardView.Rescue,
                FMath::Max(140.f, CardLayoutWidth - 48.f));
        }
    }
}

void UGirlSaviorExpeditionCardWidget::RefreshCardWrapping()
{
    if (!CardTitle)
    {
        return;
    }
    const float ContentWidth = FMath::Max(140.f, CardLayoutWidth - 48.f);
    CardTitle->SetWrapTextAt(ContentWidth - 96.f);
    CardDescription->SetWrapTextAt(ContentWidth - 96.f);
    CardEnemies->SetWrapTextAt(ContentWidth);
    CardReward->SetWrapTextAt(ContentWidth - 28.f);
    CardStatus->SetWrapTextAt(ContentWidth);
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
    GirlSavior::CampUI::RenderRescueSummary(*WidgetTree, *RescueSummary, CardView.Rescue,
        FMath::Max(140.f, CardLayoutWidth - 48.f));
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
    AddTableTabs(Tree, *MissionColumn, false);
    RegionButton = ActionButton(Tree, TEXT("MissionRegionButton"), FText::GetEmpty(), false, &RegionButtonLabel);
    RegionButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectNextRegion);
    MissionColumn->AddChildToVerticalBox(RegionButton)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    LegacyMissionPlate = Border(Tree, FMargin(15.f, 12.f), Field);
    MissionColumn->AddChildToVerticalBox(LegacyMissionPlate)->SetPadding(FMargin(0.f, 13.f, 0.f, 0.f));
    auto* MissionBody = Tree.ConstructWidget<UVerticalBox>();
    LegacyMissionPlate->SetContent(MissionBody);
    MissionName = Text(Tree, FText::GetEmpty(), 19, Accent, true, 390.f, TEXT("CampMissionName"));
    MissionDescription = Text(Tree, FText::GetEmpty(), 14, Ink, false, 390.f);
    MissionBody->AddChildToVerticalBox(MissionName);
    MissionBody->AddChildToVerticalBox(MissionDescription)->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));
    auto* ScrollHeight = Tree.ConstructWidget<USizeBox>();
    ScrollHeight->SetMaxDesiredHeight(392.f);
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
    FinalRewardButton = ActionButton(Tree, TEXT("CampFinalReward"), {}, false, &FinalRewardLabel);
    FinalRewardButton->OnClicked.AddUniqueDynamic(this, &ThisClass::CycleHuntTarget);
    FinalRewardButton->SetVisibility(ESlateVisibility::Collapsed);
    PreparationColumn->AddChildToVerticalBox(FinalRewardButton);
    RingSearchButton = ActionButton(Tree, TEXT("CampRingSearch"), {}, false, &RingSearchLabel);
    RingSearchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleRingSearch);
    PreparationColumn->AddChildToVerticalBox(RingSearchButton);
    PreparationMissionName = Text(Tree, FText::GetEmpty(), 17, Accent, true);
    PreparationColumn->AddChildToVerticalBox(PreparationMissionName)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    PreparationRescueSummary = Tree.ConstructWidget<UVerticalBox>();
    PreparationColumn->AddChildToVerticalBox(PreparationRescueSummary)->SetPadding(FMargin(0.f, 7.f, 0.f, 0.f));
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
    SupportSlotButtons.SetNum(2);
    for (int32 Index = 0; Index < SelectionSlots.Num(); ++Index)
    {
        auto* SlotPlate = Border(Tree, FMargin(12.f, 7.f), Field);
        const FName SlotName(*FString::Printf(TEXT("CampSlot%d"), Index));
        SelectionSlots[Index] = Text(Tree, FText::GetEmpty(), 13, Ink, true, 248.f, SlotName);
        SlotPlate->SetContent(SelectionSlots[Index]);
        SupportSlotButtons[Index] = Tree.ConstructWidget<UButton>(UButton::StaticClass(),
            FName(*FString::Printf(TEXT("CampSupportSlot%d"), Index)));
        StyleButton(*SupportSlotButtons[Index], Field);
        SupportSlotButtons[Index]->SetContent(SlotPlate);
        auto* SelectionPlateSlot = SlotsRow->AddChildToHorizontalBox(SupportSlotButtons[Index]);
        SelectionPlateSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
        SelectionPlateSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
    SupportSlotButtons[0]->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFirstSupportSlot);
    SupportSlotButtons[1]->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSecondSupportSlot);
    SelectionCount = Text(Tree, FText::GetEmpty(), 14, Accent, true, 0.f, TEXT("CampSelectionCount"));
    SlotsRow->AddChildToHorizontalBox(SelectionCount)->SetVerticalAlignment(VAlign_Center);
    SelectionStatus = Text(Tree, FText::GetEmpty(), 13, Accent, false, 790.f, TEXT("CampSelectionStatus"));
    auto* StatusBox = Tree.ConstructWidget<USizeBox>();
    StatusBox->SetMinDesiredHeight(17.f);
    StatusBox->SetContent(SelectionStatus);
    PreparationColumn->AddChildToVerticalBox(StatusBox)->SetPadding(FMargin(0.f, 7.f, 0.f, 0.f));
    auto* PreparationBack = ActionButton(Tree, TEXT("PreparationBackButton"), LOCTEXT("BackToMissions", "К выбору вылазки"));
    const auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>();
    const FText PrimaryAction = Controller && Controller->IsSeamlessWorld()
        ? LOCTEXT("SavePreparation", "Сохранить подготовку")
        : LOCTEXT("Launch", "Отправиться");
    LaunchButton = ActionButton(Tree, TEXT("LaunchButton"), PrimaryAction, true);
    PreparationBack->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    LaunchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestLaunch);
    LaunchButton->SetIsEnabled(false);
    AddActions(Tree, *PreparationColumn, PreparationBack, LaunchButton);

    UVerticalBox* ResumeColumn = nullptr;
    PageSwitcher->AddChild(MakePage(Tree, 470.f, ResumeColumn));
    ResumeColumn->AddChildToVerticalBox(Text(Tree, LOCTEXT("ActiveRun", "Незавершённая вылазка"), 29, Ink, true));
    CheckpointLabel = Text(Tree, FText::GetEmpty(), 19, Ink, false, 425.f);
    ResumeColumn->AddChildToVerticalBox(CheckpointLabel)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    ResumeStatus = Text(Tree, FText::GetEmpty(), 16, Accent, false, 425.f);
    ResumeColumn->AddChildToVerticalBox(ResumeStatus)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
    auto* ResumeBack = ActionButton(Tree, TEXT("ResumeBack"), LOCTEXT("Back", "Назад"));
    ResumeButton = ActionButton(Tree, TEXT("ResumeCheckpoint"), LOCTEXT("Resume", "Продолжить"), true);
    ResumeBack->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    ResumeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestResume);
    AddActions(Tree, *ResumeColumn, ResumeBack, ResumeButton);
    BuildConstructionPage(Tree);
    ReconcileExpeditionCards();
    return Super::RebuildWidget();
}

static int32 GetCheckpointRoomNumber(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Route = Checkpoint.Route;
    const auto& Assembly = Route.Assembly;
    if (!Assembly.Catalog.IsNull() && !Assembly.bAuthoredFallback
        && Assembly.Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch)
    {
        FName PreviousRoom;
        FName CurrentRoom = Assembly.EntryOpening.RoomInstanceId;
        for (int32 Number = 1; Number <= Route.Rooms.Num() && !CurrentRoom.IsNone(); ++Number)
        {
            if (CurrentRoom == Checkpoint.Marker.RoomId) return Number;
            FName NextRoom;
            for (const auto& Link : Route.Connections)
            {
                if (Link.InsertKind == EGirlSaviorRoomInsert::Wall) continue;
                const FName First = Link.First.RoomInstanceId;
                const FName Second = Link.Second.RoomInstanceId;
                if (First == CurrentRoom && Second != PreviousRoom) NextRoom = Second;
                else if (Second == CurrentRoom && First != PreviousRoom) NextRoom = First;
            }
            PreviousRoom = CurrentRoom;
            CurrentRoom = NextRoom;
        }
    }
    return Route.Rooms.IndexOfByPredicate([&](const auto& Room)
    { return Room.RoomId == Checkpoint.Marker.RoomId; }) + 1;
}

FText GirlSavior::CampUI::GetCheckpointLabel(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    FText Name;
    switch (Checkpoint.Trigger)
    {
    case EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch:
        Name = LOCTEXT("CheckpointStart", "Начало маршрута");
        break;
    case EGirlSaviorExpeditionCheckpointTrigger::BeforeRescueActivation:
        Name = LOCTEXT("CheckpointPortal", "Портал спасения");
        break;
    case EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted:
        Name = LOCTEXT("CheckpointGoal", "Основная цель выполнена");
        break;
    case EGirlSaviorExpeditionCheckpointTrigger::PersonalRequestItemCollected:
        Name = LOCTEXT("CheckpointRing", "Медное кольцо в сумке");
        break;
    case EGirlSaviorExpeditionCheckpointTrigger::SideChallengeUpdated:
        Name = LOCTEXT("SideCheckpoint", "Испытание в тупике");
        break;
    case EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry:
        Name = FText::Format(LOCTEXT("CheckpointRoom", "Вход в комнату {0}"), GetCheckpointRoomNumber(Checkpoint));
        break;
    }
    return FText::Format(LOCTEXT("SavedPoint", "Контрольная точка: {0}"), Name);
}

void UGirlSaviorCampPreparationWidget::ShowCheckpoint(const FText& Marker, const FText& Status, bool bCanResume)
{
    if (!PageSwitcher || !ResumeButton) return;
    PageSwitcher->SetActiveWidgetIndex(2);
    CheckpointLabel->SetText(Marker);
    ResumeStatus->SetText(Status);
    ResumeStatus->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    ResumeButton->SetIsEnabled(bCanResume);
    if (bCanResume) ResumeButton->SetUserFocus(GetOwningPlayer());
}

void UGirlSaviorCampPreparationWidget::FocusPreparationAction()
{
    if (auto* Controller = GetOwningPlayer())
    {
        if (FinalRewardButton && FinalRewardButton->IsVisible() && FinalRewardButton->GetIsEnabled())
            FinalRewardButton->SetUserFocus(Controller);
        else if (PreparationWeaponsButton && PreparationWeaponsButton->GetIsEnabled())
            PreparationWeaponsButton->SetUserFocus(Controller);
        else
            SetUserFocus(Controller);
    }
}

void UGirlSaviorCampPreparationWidget::ShowFinalReward(const FText& Label, bool bCanChange)
{
    if (!FinalRewardButton || !FinalRewardLabel) return;
    FinalRewardLabel->SetText(Label);
    FinalRewardButton->SetVisibility(Label.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    FinalRewardButton->SetIsEnabled(bCanChange);
}

void UGirlSaviorCampPreparationWidget::CycleHuntTarget()
{
    if (auto* Camp = GetOwningPlayer<AGirlSaviorCampPlayerController>()) Camp->CycleHuntTarget();
}

void UGirlSaviorCampPreparationWidget::ToggleRingSearch()
{
    if (auto* Camp = GetOwningPlayer<AGirlSaviorCampPlayerController>()) Camp->ToggleRingSearch();
}

void UGirlSaviorCampPreparationWidget::RequestResume()
{
    if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(GetOwningPlayer())) Camp->RequestResume();
}

// Render ordered offers and selected slots from the controller's validated draft view.
void UGirlSaviorCampPreparationWidget::Refresh(const UGirlSaviorCampDefinition& Catalog,
    const FText& SelectedMissionName, const FText& SelectedMissionDescription, const FGirlSaviorRescueCardView& Rescue,
    TConstArrayView<FName> SelectedIds, bool bShowPreparation, bool bValidSelection, const FText& Status,
    TConstArrayView<FText> WeaponSlotLabels, const FText& WeaponActionLabel, bool bEnableWeaponAction, bool bCanPrepare,
    bool bCanSearch, bool bSearchSelected, int32 LioraActiveRank, int32 LioraPassiveRank, bool bAllowSupportSelection)
{
    using namespace GirlSavior::CampUI;
    CurrentMissionName = SelectedMissionName;
    CurrentMissionDescription = SelectedMissionDescription;
    CurrentSelection.Reset(SelectedIds.Num());
    CurrentSelection.Append(SelectedIds.GetData(), SelectedIds.Num());
    CurrentWeaponSlots.Reset(WeaponSlotLabels.Num());
    CurrentWeaponSlots.Append(WeaponSlotLabels.GetData(), WeaponSlotLabels.Num());
    const auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>();
    const auto RescuedHeroineIds = bAllowSupportSelection && Controller ? Controller->GetRescuedHeroineIds() : TSet<FName>();
    CurrentOffers.Reset(Catalog.AvailableAbilityIds.Num());
    for (const FName AbilityId : Catalog.AvailableAbilityIds)
    {
        const FGirlSaviorSupportOffer Offer = Catalog.FindOffer(AbilityId);
        if (Offer.Ability && Offer.Heroine && IsValid(Offer.Heroine->ActiveAbility)
            && IsValid(Offer.Heroine->PassiveAbility) && RescuedHeroineIds.Contains(Offer.Heroine->HeroineId))
        {
            const auto& Active = *Offer.Heroine->ActiveAbility;
            const auto& Passive = *Offer.Heroine->PassiveAbility;
            const bool bLiora = Offer.Heroine->HeroineId == GirlSavior::Story::LioraHeroineId;
            const int32 ActiveRank = bLiora ? LioraActiveRank : 0;
            const int32 PassiveRank = bLiora ? LioraPassiveRank : 0;
            const FText ActiveTitle = FText::Format(LOCTEXT("ActiveSupportName", "Активная · {0} · {1}"), Active.DisplayName, ActiveRank);
            const FText PassiveTitle = FText::Format(LOCTEXT("PassiveSupportName", "Пассивная · {0} · {1}"), Passive.DisplayName, PassiveRank);
            const FText Title = FText::Format(LOCTEXT("SupportAbilities", "{0}\n{1}"), ActiveTitle, PassiveTitle);
            const FText Details = FText::Format(LOCTEXT("SupportParameters", "{0}\n{1}"),
                Active.BuildRankedDetailsText(ActiveRank), Passive.BuildRankedDetailsText(PassiveRank));
            const FText Description = FText::Format(LOCTEXT("SupportDescriptions", "Автоматически · {0}\n{1}"),
                Active.Description, Passive.Description);
            CurrentOffers.Add({AbilityId, Offer.Heroine->DisplayName, Title, Details,
                Description, Offer.Heroine->Portrait ? Offer.Heroine->Portrait.Get() : Offer.Ability->Icon.Get(),
                SelectedIds.Contains(AbilityId) || InspectedSupportAbilityId == AbilityId,
                ActiveTitle, PassiveTitle, Active.Icon, Passive.Icon});
        }
    }
    if (!PageSwitcher)
    {
        OnPreparationRefreshed(bShowPreparation, bValidSelection, Status);
        return;
    }

    if (!bShowPreparation || !bAllowSupportSelection)
    {
        InspectedSupportAbilityId = NAME_None;
    }
    PageSwitcher->SetActiveWidgetIndex(bShowPreparation ? 1 : 0);
    MissionName->SetText(CurrentMissionName);
    MissionDescription->SetText(CurrentMissionDescription);
    RingSearchButton->SetVisibility(bCanSearch ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    RingSearchLabel->SetText(bSearchSelected ? LOCTEXT("RingSelected", "Поиск медного кольца включён · отменить поиск")
        : LOCTEXT("RingAvailable", "Поиск медного кольца выключен · добавить к вылазке"));
    StyleButton(*RingSearchButton, bSearchSelected ? Selected : Field);
    PreparationMissionName->SetText(CurrentMissionName);
    RenderRescueSummary(*WidgetTree, *PreparationRescueSummary, Rescue, 810.f);
    LegacyMissionPlate->SetVisibility(!Catalog.ExpeditionCatalog && !CurrentMissionName.IsEmpty()
        ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    FText BoardStatus = Status;
    if (BoardStatus.IsEmpty() && Controller && Controller->IsSeamlessWorld())
    {
        BoardStatus = LOCTEXT("PreparationHint", "Сохраните подготовку и пройдите через дверь нужной вылазки.");
    }
    MissionStatus->SetText(BoardStatus);
    MissionStatus->SetVisibility(!bShowPreparation && !BoardStatus.IsEmpty()
        ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    ConfigureButton->SetIsEnabled(bCanPrepare);
    const auto* InspectedCard = GetExpeditionCard(SelectedExpeditionMissionId);
    const bool bHidePrepare = !bCanPrepare && Catalog.ExpeditionCatalog
        && (ExpeditionCardViews.IsEmpty() || (InspectedCard && InspectedCard->GetCardView().bReconnaissance));
    ConfigureButton->SetVisibility(bHidePrepare ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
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
        const float CardContentWidth = CurrentOffers.Num() == 1 ? 680.f : CurrentOffers.Num() == 2 ? 350.f : 224.f;
        CardWidgets[Index].Details->SetWrapTextAt(CardContentWidth);
        CardWidgets[Index].Description->SetWrapTextAt(CardContentWidth);
        CardWidgets[Index].Title->SetWrapTextAt(CardContentWidth - 40.f);
        CardWidgets[Index].PassiveTitle->SetWrapTextAt(CardContentWidth - 40.f);
        RenderCard(CardWidgets[Index], CurrentOffers.IsValidIndex(Index) ? &CurrentOffers[Index] : nullptr);
    }

    for (int32 Index = 0; Index < SelectionSlots.Num(); ++Index)
    {
        const auto Offer = SelectedIds.IsValidIndex(Index) ? Catalog.FindOffer(SelectedIds[Index]) : FGirlSaviorSupportOffer{};
        const auto* Active = Offer.Heroine ? Offer.Heroine->ActiveAbility.Get() : nullptr;
        const auto* Passive = Offer.Heroine ? Offer.Heroine->PassiveAbility.Get() : nullptr;
        const bool bHasInspectedHeroine = !InspectedSupportAbilityId.IsNone();
        const FText SlotName = (Active && Passive)
            ? FText::Format(LOCTEXT("FilledSupportSlot", "{0}\n{1} · {2}\n{3}"), Offer.Heroine->DisplayName,
                Active->DisplayName, Passive->DisplayName, bHasInspectedHeroine
                    ? LOCTEXT("ReplaceSupportSlot", "Заменить") : LOCTEXT("RemoveSupportSlot", "Убрать"))
            : LOCTEXT("EmptySlot", "Свободно");
        SelectionSlots[Index]->SetText(FText::Format(LOCTEXT("SlotText", "Слот {0} · {1}"), FText::AsNumber(Index + 1), SlotName));
        SupportSlotButtons[Index]->SetIsEnabled((Offer.Heroine && !bHasInspectedHeroine)
            || (bHasInspectedHeroine && !SelectedIds.Contains(InspectedSupportAbilityId)));
        SupportSlotButtons[Index]->SetToolTipText(bHasInspectedHeroine
            ? LOCTEXT("AssignSupport", "Поставить выбранную героиню в этот слот")
            : LOCTEXT("ClearSupport", "Убрать героиню из этого слота"));
    }
    SelectionCount->SetText(FText::Format(LOCTEXT("SelectedCount", "Выбрано {0} из 2"), FText::AsNumber(
        Algo::CountIf(SelectedIds, [](FName Id) { return !Id.IsNone(); }))));
    SelectionStatus->SetText(CurrentOffers.IsEmpty() && BoardStatus.IsEmpty()
        ? LOCTEXT("NoRescuedSupport", "Спасите героиню, чтобы открыть поддержку. Сейчас можно отправиться без поддержки.")
        : BoardStatus);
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
        ExpeditionCards[Index]->SetCardLayoutWidth(MissionCardAreaWidth / MissionColumns);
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
    for (auto& Card : ExpeditionCards)
    {
        Card->SetCardLayoutWidth(MissionCardAreaWidth / Columns);
    }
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

void UGirlSaviorCampPreparationWidget::RefreshRegionSelector(const FText& RegionName, FName NextOpenRegionId)
{
    NextRegionId = NextOpenRegionId;
    if (!RegionButton || !RegionButtonLabel) return;
    RegionButtonLabel->SetText(FText::Format(NextRegionId.IsNone()
        ? LOCTEXT("OnlyOpenRegion", "Регион: {0}") : LOCTEXT("SwitchOpenRegion", "Регион: {0} · Сменить"), RegionName));
    RegionButton->SetIsEnabled(!NextRegionId.IsNone());
    RegionButton->SetVisibility(RegionName.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
}

void UGirlSaviorCampPreparationWidget::SelectNextRegion()
{
    if (auto* Controller = Cast<AGirlSaviorCampPlayerController>(GetOwningPlayer()))
    {
        Controller->TrySelectExpeditionRegion(NextRegionId);
    }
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
        UWidget* FocusTarget = CardButton ? CardButton : (NextRegionId.IsNone() ? MissionBackButton.Get() : RegionButton.Get());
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
        const FName AbilityId = CardWidgets[Index].AbilityId;
        const int32 SelectedIndex = CurrentSelection.IndexOfByKey(AbilityId);
        InspectedSupportAbilityId = SelectedIndex == INDEX_NONE ? AbilityId : NAME_None;
        if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
        {
            // A rejected no-op assignment refreshes through the same controller, so the displayed draft stays authoritative.
            Controller->RefreshSupportPresentation();
            const int32 FocusIndex = SelectedIndex == INDEX_NONE ? 0 : SelectedIndex;
            if (SupportSlotButtons.IsValidIndex(FocusIndex))
            {
                SupportSlotButtons[FocusIndex]->SetUserFocus(Controller);
            }
        }
    }
}

void UGirlSaviorCampPreparationWidget::HandleSupportSlot(int32 Index)
{
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        const FName AbilityId = InspectedSupportAbilityId;
        InspectedSupportAbilityId = NAME_None;
        Controller->AssignSupportSlot(Index, AbilityId);
    }
}

void UGirlSaviorCampPreparationWidget::HandleFirstSupportSlot()
{
    HandleSupportSlot(0);
}

void UGirlSaviorCampPreparationWidget::HandleSecondSupportSlot()
{
    HandleSupportSlot(1);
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
    StoryStatus = Text(Tree, {}, 15, Accent, true, 430.f);
    Column->AddChildToVerticalBox(StoryStatus);
    PersonalButton = ActionButton(Tree, TEXT("LioraPersonal"), {}, true, &PersonalLabel);
    AdditionalButton = ActionButton(Tree, TEXT("LioraAdditionalTopic"), {}, false, &AdditionalLabel);
    AdditionalButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectAdditional);
    OrdinaryButton = ActionButton(Tree, TEXT("LioraOrdinary"), {}, false, &OrdinaryLabel);
    RestartButton = ActionButton(Tree, TEXT("LioraRestart"), {}, false, &RestartLabel);
    DiscardButton = ActionButton(Tree, TEXT("LioraDiscard"), {}, false, &DiscardLabel);
    PersonalButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectPersonal);
    OrdinaryButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectOrdinary);
    RestartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RestartPoint);
    DiscardButton->OnClicked.AddUniqueDynamic(this, &ThisClass::DiscardPoint);
    for (UButton* Button : {PersonalButton.Get(), AdditionalButton.Get(), OrdinaryButton.Get(), RestartButton.Get(), DiscardButton.Get()})
    {
        Column->AddChildToVerticalBox(Button);
        Button->SetPressMethod(EButtonPressMethod::DownAndUp);
        Button->SetVisibility(ESlateVisibility::Collapsed);
    }
    BackButton = ActionButton(Tree, TEXT("HeroineBackButton"), LOCTEXT("Back", "Назад"));
    BackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestBack);
    AddActions(Tree, *Column, BackButton, nullptr);
    return Super::RebuildWidget();
}

void UGirlSaviorCampHeroineInfoWidget::SetStoryTopics(const FText& Personal, const FText& Ordinary,
    const FText& Restart, const FText& Discard, const FText& Status, bool bCanBack, const FText& Additional)
{
    if (!BackButton)
    {
        return;
    }
    UButton* Focus = nullptr;
    auto Show = [&Focus](UButton* Button, UTextBlock* Label, const FText& Value)
    {
        Label->SetText(Value);
        Button->SetVisibility(Value.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        if (!Focus && !Value.IsEmpty())
        {
            Focus = Button;
        }
    };
    Show(PersonalButton, PersonalLabel, Personal);
    Show(AdditionalButton, AdditionalLabel, Additional);
    Show(OrdinaryButton, OrdinaryLabel, Ordinary);
    Show(RestartButton, RestartLabel, Restart);
    Show(DiscardButton, DiscardLabel, Discard);
    StoryStatus->SetText(Status);
    StoryStatus->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    BackButton->SetIsEnabled(bCanBack);
    if (LastTopicButton.IsValid() && LastTopicButton->GetVisibility() == ESlateVisibility::Visible)
    {
        Focus = LastTopicButton.Get();
    }
    (Focus ? Focus : BackButton.Get())->SetUserFocus(GetOwningPlayer());
}

void UGirlSaviorCampHeroineInfoWidget::SelectPersonal()
{
    LastTopicButton = PersonalButton.Get();
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestLioraTopic(false);
    }
}

void UGirlSaviorCampHeroineInfoWidget::SelectAdditional()
{
    LastTopicButton = AdditionalButton.Get();
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>()) Controller->RequestLioraAdditionalTopic();
}

void UGirlSaviorCampHeroineInfoWidget::SelectOrdinary()
{
    LastTopicButton = OrdinaryButton.Get();
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestLioraTopic(true);
    }
}

void UGirlSaviorCampHeroineInfoWidget::RestartPoint()
{
    LastTopicButton = RestartButton.Get();
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestStoryRecovery(true);
    }
}

void UGirlSaviorCampHeroineInfoWidget::DiscardPoint()
{
    LastTopicButton = DiscardButton.Get();
    if (auto* Controller = GetOwningPlayer<AGirlSaviorCampPlayerController>())
    {
        Controller->RequestStoryRecovery(false);
    }
}

// Show the authored portrait when provided and use the active skill icon for placeholder profiles.
void UGirlSaviorCampHeroineInfoWidget::SetHeroine(const UGirlSaviorHeroineDefinition& Heroine,
    const UGirlSaviorSupportAbilityDefinition* Ability, int32 ActiveRank, int32 PassiveRank)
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
    if (Heroine.ActiveAbility && Heroine.PassiveAbility)
    {
        Skill->SetText(FText::Format(LOCTEXT("HeroineProfileSkills", "Активная · {0}\n{1}\nПассивная · {2}\n{3}"),
            Heroine.ActiveAbility->DisplayName, Heroine.ActiveAbility->BuildRankedDetailsText(ActiveRank),
            Heroine.PassiveAbility->DisplayName, Heroine.PassiveAbility->BuildRankedDetailsText(PassiveRank)));
        OnHeroineShown(&Heroine, Ability);
        return;
    }
    Skill->SetText(Ability
        ? FText::Format(LOCTEXT("HeroineSkill", "{0}\n{1}"), Ability->DisplayName, Ability->BuildDetailsText())
        : LOCTEXT("NoHeroineSkill", "Нет доступного умения"));
    OnHeroineShown(&Heroine, Ability);
}

#undef LOCTEXT_NAMESPACE
