#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/Texture2D.h"
#include "Input/Events.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionUpgrades"

namespace
{
using FCard = FGirlSaviorExpeditionUpgradeCardDefinition;
using FBuild = FGirlSaviorUpgradeBuildSnapshot;
using EEffect = EGirlSaviorUpgradeEffect;
using ERarity = EGirlSaviorUpgradeRarity;

constexpr int32 HeroTab = 0;
constexpr int32 WeaponTab = 1;
constexpr int32 AbilitiesTab = 2;
constexpr float NarrowViewportWidth = 1120.f;
const FLinearColor UpgradePanelSurface(0.026f, 0.034f, 0.043f, 0.99f);
const FLinearColor CardSurface(0.045f, 0.052f, 0.062f);
const FLinearColor Frame(0.15f, 0.13f, 0.12f);
const FLinearColor PrimaryText(0.89f, 0.92f, 0.94f);
const FLinearColor SecondaryText(0.65f, 0.70f, 0.73f);
const FLinearColor Accent(0.95f, 0.65f, 0.38f);
const FLinearColor FocusColor(0.58f, 0.82f, 0.97f);

FSlateChildSize Fill(float Value = 1.f)
{
    FSlateChildSize Size(ESlateSizeRule::Fill);
    Size.Value = Value;
    return Size;
}

UTextBlock* MakeUpgradeText(UWidgetTree& Tree, const FText& Text, int32 Size,
    const FLinearColor& Color = PrimaryText, bool bBold = false)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>();
    Widget->SetText(Text);
    Widget->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
    Widget->SetColorAndOpacity(Color);
    Widget->SetAutoWrapText(true);
    Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Widget;
}

UBorder* MakeBorder(UWidgetTree& Tree, const FLinearColor& Color, const FMargin& Padding)
{
    auto* Border = Tree.ConstructWidget<UBorder>();
    Border->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
    Border->SetBrushColor(Color);
    Border->SetPadding(Padding);
    return Border;
}

void StyleButton(UButton& Button, bool bPrimary = false)
{
    FButtonStyle Style = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
    Style.SetNormal(FSlateColorBrush(bPrimary ? FLinearColor(0.30f, 0.16f, 0.08f) : CardSurface));
    Style.SetHovered(FSlateColorBrush(bPrimary ? FLinearColor(0.41f, 0.23f, 0.12f) : FLinearColor(0.075f, 0.087f, 0.10f)));
    Style.SetPressed(FSlateColorBrush(FLinearColor(0.125f, 0.11f, 0.09f)));
    Style.SetDisabled(FSlateColorBrush(CardSurface));
    Style.SetNormalPadding(FMargin(0));
    Style.SetPressedPadding(FMargin(0));
    Button.SetStyle(Style);
}

UVerticalBox* BuildModalFrame(UWidgetTree& Tree, const FAnchors& PanelAnchors)
{
    auto* Root = Tree.ConstructWidget<UCanvasPanel>();
    Tree.RootWidget = Root;
    auto* Dim = MakeBorder(Tree, FLinearColor(0.008f, 0.012f, 0.018f, 0.73f), FMargin(0));
    auto* DimSlot = Root->AddChildToCanvas(Dim);
    DimSlot->SetAnchors(FAnchors(0, 0, 1, 1));
    DimSlot->SetOffsets(FMargin(0));

    auto* Outline = MakeBorder(Tree, Frame, FMargin(1));
    auto* ModalSlot = Root->AddChildToCanvas(Outline);
    ModalSlot->SetAnchors(PanelAnchors);
    ModalSlot->SetOffsets(FMargin(0));
    auto* Panel = MakeBorder(Tree, UpgradePanelSurface, FMargin(26, 19, 26, 20));
    Outline->SetContent(Panel);
    auto* Layout = Tree.ConstructWidget<UVerticalBox>();
    Panel->SetContent(Layout);
    return Layout;
}

FText Number(double Value)
{
    FNumberFormattingOptions Format;
    Format.MaximumFractionalDigits = 2;
    return FText::AsNumber(Value, &Format);
}

FText Ratio(double Current, double Limit)
{
    return FText::Format(LOCTEXT("Ratio", "{0} / {1}"), Number(Current), Number(Limit));
}

FText WithUnit(double Value, const FText& Unit)
{
    return Unit.IsEmpty() ? Number(Value) : FText::Format(LOCTEXT("NumberWithUnit", "{0} {1}"), Number(Value), Unit);
}

FText ProjectedValue(const FText& Current, const FText& Projected, double Change, const FText& DeltaUnit)
{
    return FText::Format(LOCTEXT("PreviewNumbers", "{0} → {1}  (+{2})"), Current, Projected, WithUnit(Change, DeltaUnit));
}

FText RarityName(ERarity Rarity)
{
    switch (Rarity)
    {
    case ERarity::Bronze: return LOCTEXT("Bronze", "Бронза");
    case ERarity::Silver: return LOCTEXT("Silver", "Серебро");
    case ERarity::Gold: return LOCTEXT("Gold", "Золото");
    }
    return FText::GetEmpty();
}

FText RarityMark(ERarity Rarity)
{
    switch (Rarity)
    {
    case ERarity::Bronze: return LOCTEXT("BronzeMark", "●");
    case ERarity::Silver: return LOCTEXT("SilverMark", "◆");
    case ERarity::Gold: return LOCTEXT("GoldMark", "✦");
    }
    return FText::GetEmpty();
}

FLinearColor RarityColor(ERarity Rarity)
{
    switch (Rarity)
    {
    case ERarity::Bronze: return FLinearColor(0.86f, 0.55f, 0.35f);
    case ERarity::Silver: return FLinearColor(0.66f, 0.82f, 0.90f);
    case ERarity::Gold: return FLinearColor(0.95f, 0.76f, 0.33f);
    }
    return SecondaryText;
}

FText RarityLabel(ERarity Rarity)
{
    return FText::Format(LOCTEXT("RarityWithMark", "{0}  {1}"), RarityMark(Rarity), RarityName(Rarity));
}

FText CardBonus(const FCard& Card)
{
    const FText Magnitude = Number(Card.Magnitude * 100.0);
    switch (Card.Effect)
    {
    case EEffect::WalkSpeedBonus:
        return FText::Format(LOCTEXT("WalkSpeedBonus", "+{0}% от базовой скорости"), Magnitude);
    case EEffect::MaxHealthBonus:
        return FText::Format(LOCTEXT("HealthBonus", "+{0}% от базового здоровья"), Magnitude);
    case EEffect::TorchRadiusMultiplier:
        return FText::Format(LOCTEXT("TorchBonus", "+{0}% к радиусу света"), Number((Card.Magnitude - 1.0) * 100.0));
    case EEffect::PhysicalResistanceBonus:
        return FText::Format(LOCTEXT("PhysicalBonus", "+{0} п. п. физ. сопротивления"), Magnitude);
    case EEffect::ChainLightningDamageMultiplier:
        return FText::Format(LOCTEXT("LightningBonus", "+{0}% к урону цепной молнии"), Number((Card.Magnitude - 1.0) * 100.0));
    }
    return FText::GetEmpty();
}

FText EffectiveCardValue(const FCard& Card, const FBuild& Build)
{
    switch (Card.Effect)
    {
    case EEffect::WalkSpeedBonus:
        return FText::Format(LOCTEXT("EffectiveSpeed", "Скорость сейчас — {0} м/с"), Number(Build.ResolvedWalkSpeedCmPerSecond / 100.0));
    case EEffect::MaxHealthBonus:
        return FText::Format(LOCTEXT("EffectiveHealth", "Здоровье сейчас — {0}"), Ratio(Build.CurrentHealth, Build.ResolvedMaxHealth));
    case EEffect::TorchRadiusMultiplier:
        return FText::Format(LOCTEXT("EffectiveTorch", "Радиус света сейчас — {0} м"), Number(Build.ResolvedTorchRadiusCm / 100.0));
    case EEffect::PhysicalResistanceBonus:
        return FText::Format(LOCTEXT("EffectivePhysical", "Физ. сопротивление сейчас — {0}%"), Number(Build.ResolvedPhysicalResistance * 100.0));
    case EEffect::ChainLightningDamageMultiplier:
        for (const auto& Slot : Build.ConfirmedSupportSlots)
        {
            if (Slot.HeroineId == Card.RequiredHeroineId && Slot.ActiveAbilityEffectKey == Card.RequiredAbilityEffectKey)
            {
                return FText::Format(LOCTEXT("EffectiveLightning", "Урон цепной молнии сейчас — {0}"), Number(Slot.ResolvedDamage));
            }
        }
        return LOCTEXT("SupportUnavailable", "Способность недоступна");
    }
    return FText::GetEmpty();
}

void AddLine(UWidgetTree& Tree, UVerticalBox& Column, const FText& Label, const FText& Value, bool bPreview = false)
{
    const FText Line = Label.IsEmpty() ? Value : FText::Format(LOCTEXT("BuildLine", "{0}   {1}"), Label, Value);
    auto* Text = MakeUpgradeText(Tree, Line, 16, bPreview ? Accent : PrimaryText, bPreview);
    Column.AddChildToVerticalBox(Text)->SetPadding(FMargin(0, 0, 0, 8));
}

void AddAcquiredCardDetails(UWidgetTree& Tree, UVerticalBox& Column, const FCard& Card, const FBuild& Build)
{
    AddLine(Tree, Column, FText::GetEmpty(), CardBonus(Card), true);
    AddLine(Tree, Column, FText::GetEmpty(), EffectiveCardValue(Card, Build));
    if (!Card.Condition.IsEmpty())
    {
        AddLine(Tree, Column, FText::GetEmpty(), Card.Condition);
    }
}

FText Cooldown(double Seconds)
{
    return Seconds > 0.0 ? FText::Format(LOCTEXT("CooldownTime", "{0} с до готовности"), Number(FMath::CeilToDouble(Seconds * 10.0) / 10.0))
        : LOCTEXT("Ready", "Готово");
}

int32 GetAffectedTab(EEffect Effect)
{
    return Effect == EEffect::ChainLightningDamageMultiplier ? AbilitiesTab : HeroTab;
}

bool IsKeyboardActivation(const FKey& Key)
{
    return Key == EKeys::Enter || Key == EKeys::SpaceBar;
}
}

UWidget* GirlSavior::ExpeditionUpgrades::MakeUpgradeIcon(UWidgetTree& Tree, const FCard& Card, float Size)
{
    auto* Box = Tree.ConstructWidget<USizeBox>();
    Box->SetWidthOverride(Size);
    Box->SetHeightOverride(Size);
    Box->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (Card.Icon)
    {
        auto* Icon = Tree.ConstructWidget<UImage>();
        Icon->SetBrushFromTexture(Card.Icon);
        Box->SetContent(Icon);
    }
    else
    {
        FText IconText;
        switch (Card.Effect)
        {
        case EEffect::WalkSpeedBonus: IconText = LOCTEXT("SpeedIcon", "↗"); break;
        case EEffect::MaxHealthBonus: IconText = LOCTEXT("HealthIcon", "+"); break;
        case EEffect::TorchRadiusMultiplier: IconText = LOCTEXT("TorchIcon", "☼"); break;
        case EEffect::PhysicalResistanceBonus: IconText = LOCTEXT("ResistanceIcon", "▣"); break;
        case EEffect::ChainLightningDamageMultiplier: IconText = LOCTEXT("LightningIcon", "ϟ"); break;
        }
        auto* Icon = MakeUpgradeText(Tree, IconText, FMath::RoundToInt(Size * 0.7f), RarityColor(Card.Rarity), true);
        Icon->SetJustification(ETextJustify::Center);
        Box->SetContent(Icon);
    }
    return Box;
}

UWidget* GirlSavior::ExpeditionUpgrades::MakeUpgradeStripIcon(UWidgetTree& Tree, const FCard& Card)
{
    auto* Tile = MakeBorder(Tree, CardSurface, FMargin(4, 3));
    auto* Layers = Tree.ConstructWidget<UOverlay>();
    Tile->SetContent(Layers);
    auto* IconSlot = Layers->AddChildToOverlay(MakeUpgradeIcon(Tree, Card, 25.f));
    IconSlot->SetPadding(FMargin(0, 0, 6, 0));
    auto* MarkSlot = Layers->AddChildToOverlay(MakeUpgradeText(Tree, RarityMark(Card.Rarity), 9, RarityColor(Card.Rarity), true));
    MarkSlot->SetHorizontalAlignment(HAlign_Right);
    MarkSlot->SetVerticalAlignment(VAlign_Bottom);
    return Tile;
}

void UGirlSaviorExpeditionUpgradeEntryButton::SetEntry(int32 InIndex, FOnEntryActivated InOnActivated)
{
    EntryIndex = InIndex;
    OnActivated = MoveTemp(InOnActivated);
    OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
}

void UGirlSaviorExpeditionUpgradeEntryButton::HandleClicked()
{
    OnActivated.ExecuteIfBound(EntryIndex);
}

TSharedRef<SWidget> UGirlSaviorExpeditionUpgradeChoiceWidget::RebuildWidget()
{
    if (WidgetTree && !ApplyButton)
    {
        BuildChoiceLayout();
    }
    return Super::RebuildWidget();
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::BuildChoiceLayout()
{
    auto& Tree = *WidgetTree;
    auto* Layout = BuildModalFrame(Tree, FAnchors(0.045f, 0.045f, 0.955f, 0.955f));
    Layout->AddChildToVerticalBox(MakeUpgradeText(Tree, LOCTEXT("ChoiceTitle", "Выбор усиления"), 31, PrimaryText, true));
    SourceHeading = MakeUpgradeText(Tree, FText::GetEmpty(), 17, Accent);
    SourceHeading->SetAutoWrapText(true);
    Layout->AddChildToVerticalBox(SourceHeading)->SetPadding(FMargin(0, 3, 0, 16));

    BodyScroll = Tree.ConstructWidget<UScrollBox>();
    Layout->AddChildToVerticalBox(BodyScroll)->SetSize(Fill());
    BodyGrid = Tree.ConstructWidget<UGridPanel>();
    BodyScroll->AddChild(BodyGrid);
    auto* Cards = Tree.ConstructWidget<UHorizontalBox>();
    BodyGrid->AddChildToGrid(Cards, 0, 0)->SetPadding(FMargin(0, 0, 12, 12));
    for (int32 Index = 0; Index < FGirlSaviorUpgradeOffer::CardCount; ++Index)
    {
        auto* FocusFrame = MakeBorder(Tree, UpgradePanelSurface, FMargin(2));
        auto* SelectionFrame = MakeBorder(Tree, Frame, FMargin(1));
        FocusFrame->SetContent(SelectionFrame);
        auto* Button = Tree.ConstructWidget<UGirlSaviorExpeditionUpgradeEntryButton>();
        StyleButton(*Button);
        Button->SetTouchMethod(EButtonTouchMethod::DownAndUp);
        Button->SetEntry(Index, UGirlSaviorExpeditionUpgradeEntryButton::FOnEntryActivated::CreateUObject(this, &ThisClass::SelectCard));
        SelectionFrame->SetContent(Button);
        UHorizontalBoxSlot* CardSlot = Cards->AddChildToHorizontalBox(FocusFrame);
        CardSlot->SetSize(Fill());
        CardSlot->SetPadding(FMargin(Index == 0 ? 0 : 7, 0, 0, 0));
        CardButtons.Add(Button);
        CardFocusFrames.Add(FocusFrame);
        CardSelectionFrames.Add(SelectionFrame);
        CardSelectionLabels.Add(nullptr);
    }

    auto* BuildFrame = MakeBorder(Tree, Frame, FMargin(1));
    auto* BuildPanel = MakeBorder(Tree, CardSurface, FMargin(14));
    auto* BuildColumn = Tree.ConstructWidget<UVerticalBox>();
    BuildFrame->SetContent(BuildPanel);
    BuildPanel->SetContent(BuildColumn);
    BuildPanelSlot = BodyGrid->AddChildToGrid(BuildFrame, 0, 1);
    BodyGrid->SetColumnFill(0, 1.6f);
    BodyGrid->SetColumnFill(1, 1.f);
    BuildColumn->AddChildToVerticalBox(MakeUpgradeText(Tree, LOCTEXT("BuildTitle", "Текущая сборка"), 22, PrimaryText, true))
        ->SetPadding(FMargin(0, 0, 0, 10));
    auto* Tabs = Tree.ConstructWidget<UHorizontalBox>();
    BuildColumn->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0, 0, 0, 15));
    const FText TabNames[] = { LOCTEXT("HeroTab", "Герой"), LOCTEXT("WeaponTab", "Оружие"), LOCTEXT("AbilitiesTab", "Способности") };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(TabNames); ++Index)
    {
        auto* Tab = Tree.ConstructWidget<UGirlSaviorExpeditionUpgradeEntryButton>();
        StyleButton(*Tab);
        Tab->SetEntry(Index, UGirlSaviorExpeditionUpgradeEntryButton::FOnEntryActivated::CreateUObject(this, &ThisClass::SelectBuildTab));
        auto* Text = MakeUpgradeText(Tree, TabNames[Index], 16, PrimaryText, true);
        Text->SetJustification(ETextJustify::Center);
        Tab->SetContent(Text);
        auto* TabSlot = Tabs->AddChildToHorizontalBox(Tab);
        TabSlot->SetSize(Fill());
        TabSlot->SetPadding(FMargin(Index == 0 ? 0 : 6, 0, 0, 0));
        TabButtons.Add(Tab);
        TabLabels.Add(Text);
    }
    BuildDetails = Tree.ConstructWidget<UVerticalBox>();
    BuildColumn->AddChildToVerticalBox(BuildDetails);

    auto* FooterFrame = MakeBorder(Tree, Frame, FMargin(0, 1, 0, 0));
    auto* FooterSurface = MakeBorder(Tree, UpgradePanelSurface, FMargin(0, 13, 0, 0));
    auto* Footer = Tree.ConstructWidget<UHorizontalBox>();
    Layout->AddChildToVerticalBox(FooterFrame);
    FooterFrame->SetContent(FooterSurface);
    FooterSurface->SetContent(Footer);
    auto* FooterLabels = Tree.ConstructWidget<UVerticalBox>();
    auto* LabelSlot = Footer->AddChildToHorizontalBox(FooterLabels);
    LabelSlot->SetSize(Fill());
    LabelSlot->SetVerticalAlignment(VAlign_Center);
    LabelSlot->SetPadding(FMargin(0, 0, 12, 0));
    SelectionLabel = MakeUpgradeText(Tree, FText::GetEmpty(), 17, PrimaryText, true);
    ErrorLabel = MakeUpgradeText(Tree, FText::GetEmpty(), 15, FLinearColor(1.f, 0.54f, 0.42f));
    ErrorLabel->SetVisibility(ESlateVisibility::Collapsed);
    FooterLabels->AddChildToVerticalBox(SelectionLabel);
    FooterLabels->AddChildToVerticalBox(ErrorLabel);
    auto* ApplySize = Tree.ConstructWidget<USizeBox>();
    ApplySize->SetWidthOverride(175.f);
    ApplySize->SetHeightOverride(48.f);
    Footer->AddChildToHorizontalBox(ApplySize);
    ApplyButton = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ApplyUpgrade"));
    StyleButton(*ApplyButton, true);
    auto* ApplyLabel = MakeUpgradeText(Tree, LOCTEXT("Apply", "Применить"), 18, PrimaryText, true);
    ApplyLabel->SetJustification(ETextJustify::Center);
    ApplyButton->SetContent(ApplyLabel);
    ApplyButton->SetIsEnabled(false);
    ApplyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleApply);
    ApplySize->SetContent(ApplyButton);
}

bool UGirlSaviorExpeditionUpgradeChoiceWidget::SetOffer(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorUpgradeOffer& InOffer)
{
    const auto* Run = InEncounter.GetExpeditionUpgradeRun();
    if (!ApplyButton || !Run || InOffer.CardIds.Num() != FGirlSaviorUpgradeOffer::CardCount)
    {
        return false;
    }
    for (const FName CardId : InOffer.CardIds)
    {
        if (!Run->FindCard(CardId))
        {
            return false;
        }
    }
    const bool bNewOffer = Encounter.Get() != &InEncounter || Offer.RunId != InOffer.RunId
        || Offer.Source != InOffer.Source || Offer.CardIds != InOffer.CardIds;
    Encounter = &InEncounter;
    Build = InEncounter.CaptureExpeditionUpgradeBuild();
    if (bNewOffer)
    {
        Offer = InOffer;
        if (Offer.Source.Kind == EGirlSaviorUpgradeSourceKind::Elite)
        {
            const FText& TargetName = Offer.SourceDisplayName;
            SourceHeading->SetText(TargetName.IsEmptyOrWhitespace()
                ? LOCTEXT("EliteSource", "Отмеченный элитный враг")
                : FText::Format(LOCTEXT("NamedEliteSource", "Награда за цель «{0}»"), TargetName));
        }
        else
        {
            SourceHeading->SetText(LOCTEXT("CampfireSource", "Малый костёр"));
        }
        SelectedCardIndex = INDEX_NONE;
        SelectedBuildTab = HeroTab;
        Preview.Reset();
        ErrorLabel->SetVisibility(ESlateVisibility::Collapsed);
        RefreshOfferCards();
    }
    else if (const FCard* Card = Run->FindCard(GetSelectedCardId()))
    {
        Preview = GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(Build, *Card);
    }
    RefreshSelection();
    RefreshBuildDetails();
    return true;
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::RefreshOfferCards()
{
    auto& Tree = *WidgetTree;
    const auto& Run = *Encounter->GetExpeditionUpgradeRun();
    for (int32 Index = 0; Index < CardButtons.Num(); ++Index)
    {
        const auto& Card = *Run.FindCard(Offer.CardIds[Index]);
        auto* Contents = Tree.ConstructWidget<UVerticalBox>();
        auto* CardPadding = MakeBorder(Tree, FLinearColor::Transparent, FMargin(15));
        CardPadding->SetContent(Contents);
        auto* ContentSlot = CastChecked<UButtonSlot>(CardButtons[Index]->SetContent(CardPadding));
        ContentSlot->SetHorizontalAlignment(HAlign_Fill);
        ContentSlot->SetVerticalAlignment(VAlign_Fill);
        Contents->AddChildToVerticalBox(MakeUpgradeText(Tree, RarityLabel(Card.Rarity), 15, RarityColor(Card.Rarity), true));
        auto* IconSlot = Contents->AddChildToVerticalBox(GirlSavior::ExpeditionUpgrades::MakeUpgradeIcon(Tree, Card, 60.f));
        IconSlot->SetHorizontalAlignment(HAlign_Center);
        IconSlot->SetPadding(FMargin(0, 14, 0, 16));
        Contents->AddChildToVerticalBox(MakeUpgradeText(Tree, Card.Title, 23, PrimaryText, true));
        Contents->AddChildToVerticalBox(MakeUpgradeText(Tree, CardBonus(Card), 17, Accent, true))->SetPadding(FMargin(0, 8, 0, 0));
        Contents->AddChildToVerticalBox(MakeUpgradeText(Tree, Card.Condition, 15, SecondaryText))->SetPadding(FMargin(0, 7, 0, 12));
        auto* Label = MakeUpgradeText(Tree, LOCTEXT("Selected", "✓  Выбрано"), 15, PrimaryText, true);
        Contents->AddChildToVerticalBox(Label)->SetVerticalAlignment(VAlign_Bottom);
        CardSelectionLabels[Index] = Label;
    }
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::RefreshSelection()
{
    const auto* Current = Encounter.Get();
    const auto* CurrentRun = Current ? Current->GetExpeditionUpgradeRun() : nullptr;
    const auto* Selected = CurrentRun ? CurrentRun->FindCard(GetSelectedCardId()) : nullptr;
    for (int32 Index = 0; Index < CardButtons.Num(); ++Index)
    {
        const bool bSelected = Index == SelectedCardIndex;
        CardSelectionFrames[Index]->SetBrushColor(bSelected ? PrimaryText : Frame);
        CardSelectionLabels[Index]->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
    SelectionLabel->SetText(Selected ? Selected->Title : LOCTEXT("SelectOne", "Выберите одну карту"));
    ApplyButton->SetIsEnabled(Selected && Preview.IsSet());
    RefreshCardFocus();
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::RefreshCardFocus()
{
    auto* Controller = GetOwningPlayer();
    const int32 NewFocus = Controller ? CardButtons.IndexOfByPredicate([Controller](const auto& Card)
    {
        return Card->HasUserFocus(Controller);
    }) : INDEX_NONE;
    if (NewFocus != FocusedCardIndex)
    {
        if (CardFocusFrames.IsValidIndex(FocusedCardIndex))
        {
            CardFocusFrames[FocusedCardIndex]->SetBrushColor(UpgradePanelSurface);
        }
        FocusedCardIndex = NewFocus;
        if (CardFocusFrames.IsValidIndex(NewFocus))
        {
            CardFocusFrames[NewFocus]->SetBrushColor(FocusColor);
        }
    }
}

FName UGirlSaviorExpeditionUpgradeChoiceWidget::GetSelectedCardId() const
{
    return GetOfferCardId(SelectedCardIndex);
}

FName UGirlSaviorExpeditionUpgradeChoiceWidget::GetOfferCardId(int32 Index) const
{
    return Offer.CardIds.IsValidIndex(Index) ? Offer.CardIds[Index] : NAME_None;
}

UButton* UGirlSaviorExpeditionUpgradeChoiceWidget::GetOfferCardButton(int32 Index) const
{
    return CardButtons.IsValidIndex(Index) ? CardButtons[Index].Get() : nullptr;
}

UWidget* UGirlSaviorExpeditionUpgradeChoiceWidget::GetModalFocusTarget() const
{
    return GetOfferCardButton(SelectedCardIndex == INDEX_NONE ? 0 : SelectedCardIndex);
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::FocusControl(UWidget& Control)
{
    if (auto* Player = GetOwningPlayer())
    {
        Control.SetUserFocus(Player);
        if (&Control != ApplyButton.Get())
        {
            BodyScroll->ScrollWidgetIntoView(&Control, false);
        }
        RefreshCardFocus();
    }
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::SelectCard(int32 Index)
{
    const auto* Current = Encounter.Get();
    const auto* Run = Current ? Current->GetExpeditionUpgradeRun() : nullptr;
    const FCard* Card = Run ? Run->FindCard(GetOfferCardId(Index)) : nullptr;
    if (!Card)
    {
        return;
    }
    SelectedCardIndex = Index;
    SelectedBuildTab = GetAffectedTab(Card->Effect);
    Preview = GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(Build, *Card);
    ErrorLabel->SetVisibility(ESlateVisibility::Collapsed);
    RefreshSelection();
    RefreshBuildDetails();
    FocusControl(*CardButtons[Index]);
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::SelectBuildTab(int32 Index)
{
    if (TabButtons.IsValidIndex(Index))
    {
        SelectedBuildTab = Index;
        RefreshBuildDetails();
        FocusControl(*TabButtons[Index]);
    }
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::HandleApply()
{
    auto* Current = Encounter.Get();
    auto* Controller = GetOwningPlayer<AGirlSaviorPlayerController>();
    if (!Current || !Controller || !ApplyButton->GetIsEnabled())
    {
        return;
    }

    const FGuid RunId = Offer.RunId;
    const FGirlSaviorUpgradeSourceKey Source = Offer.Source;
    FText Error;
    if (!Current->TryConfirmExpeditionUpgrade(*Controller, RunId, Source, GetSelectedCardId(), Error))
    {
        ErrorLabel->SetText(Error);
        ErrorLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::SetNarrowLayout(bool bNarrow)
{
    if (BuildPanelSlot && bNarrow != bNarrowLayout)
    {
        bNarrowLayout = bNarrow;
        BuildPanelSlot->SetRow(bNarrow ? 1 : 0);
        BuildPanelSlot->SetColumn(bNarrow ? 0 : 1);
        BodyGrid->SetColumnFill(1, bNarrow ? 0.f : 1.f);
    }
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    const double Width = Geometry.GetAbsoluteSize().X;
    if (Width > 0.0)
    {
        SetNarrowLayout(Width <= NarrowViewportWidth);
    }
    RefreshCardFocus();
}

FReply UGirlSaviorExpeditionUpgradeChoiceWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
    auto* Controller = GetOwningPlayer();
    if (!Controller || CardButtons.IsEmpty())
    {
        return Super::NativeOnPreviewKeyDown(Geometry, KeyEvent);
    }
    RefreshCardFocus();
    const FKey Key = KeyEvent.GetKey();
    if (Key == EKeys::Escape)
    {
        if (FocusedCardIndex == INDEX_NONE)
        {
            FocusControl(*GetModalFocusTarget());
        }
        return FReply::Handled();
    }
    if (Key == EKeys::Tab)
    {
        TArray<UWidget*, TInlineAllocator<7>> Controls;
        for (const auto& Card : CardButtons) { Controls.Add(Card.Get()); }
        for (const auto& Tab : TabButtons) { Controls.Add(Tab.Get()); }
        if (ApplyButton->GetIsEnabled()) { Controls.Add(ApplyButton.Get()); }
        const int32 CurrentIndex = Controls.IndexOfByPredicate([Controller](const UWidget* Control) { return Control->HasUserFocus(Controller); });
        const int32 Direction = KeyEvent.IsShiftDown() ? -1 : 1;
        const int32 NextIndex = CurrentIndex == INDEX_NONE ? 0 : (CurrentIndex + Direction + Controls.Num()) % Controls.Num();
        FocusControl(*Controls[NextIndex]);
        return FReply::Handled();
    }
    if (IsKeyboardActivation(Key))
    {
        if (!KeyEvent.IsRepeat())
        {
            if (FocusedCardIndex != INDEX_NONE)
            {
                SelectCard(FocusedCardIndex);
            }
            else if (ApplyButton->HasUserFocus(Controller))
            {
                HandleApply();
            }
            else
            {
                const int32 TabIndex = TabButtons.IndexOfByPredicate([Controller](const auto& Tab) { return Tab->HasUserFocus(Controller); });
                SelectBuildTab(TabIndex);
            }
        }
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, KeyEvent);
}

void UGirlSaviorExpeditionUpgradeChoiceWidget::RefreshBuildDetails()
{
    auto& Tree = *WidgetTree;
    auto& Details = *BuildDetails;
    Details.ClearChildren();
    for (int32 Index = 0; Index < TabLabels.Num(); ++Index)
    {
        const bool bActiveTab = Index == SelectedBuildTab;
        TabLabels[Index]->SetColorAndOpacity(bActiveTab ? Accent : PrimaryText);
        TabButtons[Index]->SetBackgroundColor(bActiveTab ? FLinearColor(1.7f, 1.55f, 1.35f) : FLinearColor::White);
    }

    const auto* Current = Encounter.Get();
    const auto* Run = Current ? Current->GetExpeditionUpgradeRun() : nullptr;
    const auto* Selected = Run ? Run->FindCard(GetSelectedCardId()) : nullptr;
    if (Selected && Preview.IsSet() && SelectedBuildTab == GetAffectedTab(Selected->Effect))
    {
        const FText Heading = FText::Format(LOCTEXT("PreviewHeading", "{0} · Сейчас → После"), Selected->Title);
        Details.AddChildToVerticalBox(MakeUpgradeText(Tree, Heading, 17, Accent, true))->SetPadding(FMargin(0, 0, 0, 9));
    }

    const FText Meters = LOCTEXT("Meters", "м");
    const FText Speed = LOCTEXT("MetersPerSecond", "м/с");
    const FText Percent = LOCTEXT("Percent", "%");
    const auto AddStat = [&](const FText& Label, double CurrentValue, const FText& Unit, EEffect Effect, double Scale,
        const FText& DeltaUnit)
    {
        const bool bChanged = Preview.IsSet() && Preview->AffectedEffect == Effect;
        const FText Before = WithUnit(CurrentValue * Scale, Unit);
        AddLine(Tree, Details, Label,
            bChanged ? ProjectedValue(Before, WithUnit(Preview->ProjectedValue * Scale, Unit), Preview->EffectiveIncrease * Scale, DeltaUnit)
                : Before,
            bChanged);
    };

    switch (SelectedBuildTab)
    {
    case HeroTab:
    {
        const bool bHealthChanged = Preview.IsSet() && Preview->AffectedEffect == EEffect::MaxHealthBonus;
        const FText Health = Ratio(Build.CurrentHealth, Build.ResolvedMaxHealth);
        AddLine(Tree, Details, LOCTEXT("Health", "Здоровье"), bHealthChanged
            ? ProjectedValue(Health, Ratio(Preview->ProjectedHealth, Preview->ProjectedValue), Preview->EffectiveIncrease, LOCTEXT("MaxHealthPoints", "ед. к максимуму"))
            : Health, bHealthChanged);
        if (Build.MaxBarrier > 0.0)
        {
            AddLine(Tree, Details, LOCTEXT("Barrier", "Барьер"), Ratio(Build.CurrentBarrier, Build.MaxBarrier));
        }
        AddStat(LOCTEXT("WalkSpeed", "Скорость ходьбы"), Build.ResolvedWalkSpeedCmPerSecond, Speed, EEffect::WalkSpeedBonus, 0.01, Speed);
        AddStat(LOCTEXT("TorchRadius", "Радиус Факела"), Build.ResolvedTorchRadiusCm, Meters, EEffect::TorchRadiusMultiplier, 0.01, Meters);
        AddStat(LOCTEXT("PhysicalResistance", "Физ. сопротивление"), Build.ResolvedPhysicalResistance, Percent,
            EEffect::PhysicalResistanceBonus, 100.0, LOCTEXT("PercentagePoints", "п. п."));
        AddLine(Tree, Details, LOCTEXT("MagicalResistance", "Маг. сопротивление"), WithUnit(Build.MagicalResistance * 100.0, Percent));
        break;
    }
    case WeaponTab:
    {
        const auto& Weapon = Build.Weapon;
        if (Weapon.WeaponId.IsNone())
        {
            AddLine(Tree, Details, FText::GetEmpty(), LOCTEXT("NoWeapon", "Оружие не выбрано"));
            break;
        }
        Details.AddChildToVerticalBox(MakeUpgradeText(Tree, Weapon.DisplayName, 19, PrimaryText, true))->SetPadding(FMargin(0, 0, 0, 10));
        const FText Damage = Weapon.ProjectileCount > 1
            ? FText::Format(LOCTEXT("VolleyDamage", "{0} ({1} × {2})"), Number(Weapon.DamagePerProjectile * Weapon.ProjectileCount),
                Number(Weapon.ProjectileCount), Number(Weapon.DamagePerProjectile)) : Number(Weapon.DamagePerProjectile);
        AddLine(Tree, Details, Weapon.ProjectileCount > 1 ? LOCTEXT("Volley", "Урон за залп") : LOCTEXT("Shot", "Урон за выстрел"), Damage);
        AddLine(Tree, Details, LOCTEXT("FireRate", "Частота атак"), WithUnit(Weapon.ShotsPerSecond, LOCTEXT("ShotsPerSecond", "выстр./с")));
        AddLine(Tree, Details, LOCTEXT("FullDamageDistance", "Дальность полного урона"), WithUnit(Weapon.FullDamageDistanceCm / 100.0, Meters));
        AddLine(Tree, Details, LOCTEXT("MaxRange", "Макс. дальность"), WithUnit(Weapon.MaxDistanceCm / 100.0, Meters));
        if (Weapon.PelletStepDegrees > 0.0 || Weapon.SustainedSpreadDegrees > 0.0 || Weapon.TightSpreadDegrees > 0.0)
        {
            const FText Degree = LOCTEXT("Degrees", "°");
            if (Weapon.PelletStepDegrees > 0.0)
            {
                AddLine(Tree, Details, LOCTEXT("PelletStep", "Шаг дробин"), WithUnit(Weapon.PelletStepDegrees, Degree));
            }
            if (Weapon.TightSpreadDegrees > 0.0 || Weapon.SustainedSpreadDegrees > 0.0)
            {
                AddLine(Tree, Details, LOCTEXT("ShotSpread", "Разброс"), FText::Format(LOCTEXT("SpreadInterval", "{0}–{1}°"),
                    Number(Weapon.TightSpreadDegrees), Number(Weapon.SustainedSpreadDegrees)));
            }
        }
        break;
    }
    case AbilitiesTab:
    {
        AddLine(Tree, Details, LOCTEXT("Dash", "Рывок"), Cooldown(Build.DashCooldownRemainingSeconds));
        for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(Build.ConfirmedSupportSlots); ++SlotIndex)
        {
            const auto& SupportSlot = Build.ConfirmedSupportSlots[SlotIndex];
            if (SupportSlot.HeroineId.IsNone())
            {
                continue;
            }
            AddLine(Tree, Details, SupportSlot.ActiveAbilityName, Cooldown(SupportSlot.CooldownRemainingSeconds));
            if (!SupportSlot.ActiveAbilityEffectKey.IsNone())
            {
                const bool bLightningChanged = Preview.IsSet() && Preview->AffectedSupportSlotIndex == SlotIndex;
                const FText Damage = Number(SupportSlot.ResolvedDamage);
                AddLine(Tree, Details, LOCTEXT("LightningDamage", "Урон цепной молнии"), bLightningChanged
                    ? ProjectedValue(Damage, Number(Preview->ProjectedValue), Preview->EffectiveIncrease, LOCTEXT("DamagePoints", "ед."))
                    : Damage, bLightningChanged);
            }
            if (!SupportSlot.PassiveAbilityName.IsEmpty())
            {
                AddLine(Tree, Details, LOCTEXT("Passive", "Пассивная"), SupportSlot.PassiveAbilityName);
            }
        }
        break;
    }
    }

    if (Selected && Preview.IsSet() && SelectedBuildTab == GetAffectedTab(Selected->Effect) && !Selected->Condition.IsEmpty())
    {
        Details.AddChildToVerticalBox(MakeUpgradeText(Tree, Selected->Condition, 15, SecondaryText))->SetPadding(FMargin(0, 7, 0, 5));
    }
    if (SelectedBuildTab == AbilitiesTab && Run && !Run->GetAcquiredCardIds().IsEmpty())
    {
        Details.AddChildToVerticalBox(MakeUpgradeText(Tree, LOCTEXT("ActiveUpgradesTitle", "Действующие усиления"), 19, PrimaryText, true))
            ->SetPadding(FMargin(0, 12, 0, 8));
        for (const FName CardId : Run->GetAcquiredCardIds())
        {
            if (const auto* Card = Run->FindCard(CardId))
            {
                const FText Heading = FText::Format(LOCTEXT("ActiveCardWithRarity", "{0} · {1}"), Card->Title, RarityLabel(Card->Rarity));
                Details.AddChildToVerticalBox(MakeUpgradeText(Tree, Heading, 16, RarityColor(Card->Rarity), true))->SetPadding(FMargin(0, 6, 0, 6));
                AddAcquiredCardDetails(Tree, Details, *Card, Build);
            }
        }
    }
}

TSharedRef<SWidget> UGirlSaviorExpeditionActiveUpgradesWidget::RebuildWidget()
{
    if (WidgetTree && !CloseButton)
    {
        BuildInspectorLayout();
    }
    return Super::RebuildWidget();
}

void UGirlSaviorExpeditionActiveUpgradesWidget::BuildInspectorLayout()
{
    auto& Tree = *WidgetTree;
    auto* Layout = BuildModalFrame(Tree, FAnchors(0.13f, 0.13f, 0.87f, 0.87f));
    Layout->AddChildToVerticalBox(MakeUpgradeText(Tree, LOCTEXT("ActiveUpgradesTitle", "Действующие усиления"), 29, PrimaryText, true))
        ->SetPadding(FMargin(0, 0, 0, 19));
    auto* Columns = Tree.ConstructWidget<UHorizontalBox>();
    Layout->AddChildToVerticalBox(Columns)->SetSize(Fill());

    auto* ListScroll = Tree.ConstructWidget<UScrollBox>();
    auto* ListSlot = Columns->AddChildToHorizontalBox(ListScroll);
    ListSlot->SetSize(Fill(0.85f));
    ListSlot->SetPadding(FMargin(0, 0, 16, 0));
    AcquiredCards = Tree.ConstructWidget<UVerticalBox>();
    ListScroll->AddChild(AcquiredCards);

    auto* DetailsFrame = MakeBorder(Tree, Frame, FMargin(1));
    Columns->AddChildToHorizontalBox(DetailsFrame)->SetSize(Fill());
    auto* DetailsPanel = MakeBorder(Tree, CardSurface, FMargin(16));
    DetailsFrame->SetContent(DetailsPanel);
    auto* DetailScroll = Tree.ConstructWidget<UScrollBox>();
    DetailsPanel->SetContent(DetailScroll);
    CardDetails = Tree.ConstructWidget<UVerticalBox>();
    DetailScroll->AddChild(CardDetails);

    auto* CloseSize = Tree.ConstructWidget<USizeBox>();
    CloseSize->SetWidthOverride(150.f);
    CloseSize->SetHeightOverride(42.f);
    auto* FooterSlot = Layout->AddChildToVerticalBox(CloseSize);
    FooterSlot->SetHorizontalAlignment(HAlign_Right);
    FooterSlot->SetPadding(FMargin(0, 14, 0, 0));
    CloseButton = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CloseExpeditionUpgrades"));
    StyleButton(*CloseButton, true);
    auto* Label = MakeUpgradeText(Tree, LOCTEXT("Close", "Закрыть"), 17, PrimaryText, true);
    Label->SetJustification(ETextJustify::Center);
    CloseButton->SetContent(Label);
    CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClose);
    CloseSize->SetContent(CloseButton);
}

void UGirlSaviorExpeditionActiveUpgradesWidget::SetBuild(AGirlSaviorCombatEncounter& InEncounter, const FKey& InCloseKey)
{
    Encounter = &InEncounter;
    Build = InEncounter.CaptureExpeditionUpgradeBuild();
    CloseKey = InCloseKey;
    if (CloseButton)
    {
        RefreshAcquiredCards();
    }
}

void UGirlSaviorExpeditionActiveUpgradesWidget::RefreshAcquiredCards()
{
    auto& Tree = *WidgetTree;
    AcquiredCards->ClearChildren();
    EntryButtons.Reset();
    EntrySelectionLabels.Reset();
    AcquiredCardIds.Reset();
    const auto* Run = Encounter.IsValid() ? Encounter->GetExpeditionUpgradeRun() : nullptr;
    if (Run)
    {
        for (const FName CardId : Run->GetAcquiredCardIds())
        {
            const auto* Card = Run->FindCard(CardId);
            if (!Card)
            {
                continue;
            }
            const int32 Index = AcquiredCardIds.Add(CardId);
            auto* Entry = Tree.ConstructWidget<UGirlSaviorExpeditionUpgradeEntryButton>();
            StyleButton(*Entry);
            Entry->SetEntry(Index, UGirlSaviorExpeditionUpgradeEntryButton::FOnEntryActivated::CreateUObject(this, &ThisClass::SelectCard));
            auto* EntryPadding = MakeBorder(Tree, FLinearColor::Transparent, FMargin(9));
            auto* Row = Tree.ConstructWidget<UHorizontalBox>();
            CastChecked<UButtonSlot>(Entry->SetContent(EntryPadding))->SetHorizontalAlignment(HAlign_Fill);
            EntryPadding->SetContent(Row);
            auto* IconSlot = Row->AddChildToHorizontalBox(GirlSavior::ExpeditionUpgrades::MakeUpgradeIcon(Tree, *Card, 36.f));
            IconSlot->SetPadding(FMargin(0, 0, 10, 0));
            IconSlot->SetVerticalAlignment(VAlign_Center);
            auto* Labels = Tree.ConstructWidget<UVerticalBox>();
            Row->AddChildToHorizontalBox(Labels)->SetSize(Fill());
            Labels->AddChildToVerticalBox(MakeUpgradeText(Tree, Card->Title, 17, PrimaryText, true));
            const FText Metadata = FText::Format(LOCTEXT("PassiveCardWithRarity", "{0} · Пассивное"), RarityLabel(Card->Rarity));
            Labels->AddChildToVerticalBox(MakeUpgradeText(Tree, Metadata, 14, RarityColor(Card->Rarity)));
            auto* Selection = MakeUpgradeText(Tree, LOCTEXT("SelectedMark", "✓"), 17, Accent, true);
            Row->AddChildToHorizontalBox(Selection)->SetVerticalAlignment(VAlign_Center);
            AcquiredCards->AddChildToVerticalBox(Entry)->SetPadding(FMargin(0, 0, 0, 7));
            EntryButtons.Add(Entry);
            EntrySelectionLabels.Add(Selection);
        }
    }
    if (AcquiredCardIds.IsEmpty())
    {
        AcquiredCards->AddChildToVerticalBox(MakeUpgradeText(Tree, LOCTEXT("NoAcquiredCards", "Усилений пока нет"), 17, SecondaryText));
    }
    SelectCard(AcquiredCardIds.IsEmpty() ? INDEX_NONE : 0);
}

void UGirlSaviorExpeditionActiveUpgradesWidget::SelectCard(int32 Index)
{
    SelectedCardIndex = Index;
    CardDetails->ClearChildren();
    auto& Tree = *WidgetTree;
    const auto* Run = Encounter.IsValid() ? Encounter->GetExpeditionUpgradeRun() : nullptr;
    const auto* Card = Run ? Run->FindCard(GetSelectedCardId()) : nullptr;
    if (Card)
    {
        CardDetails->AddChildToVerticalBox(MakeUpgradeText(Tree, Card->Title, 24, PrimaryText, true))->SetPadding(FMargin(0, 0, 0, 7));
        CardDetails->AddChildToVerticalBox(MakeUpgradeText(Tree, RarityLabel(Card->Rarity), 16, RarityColor(Card->Rarity), true))
            ->SetPadding(FMargin(0, 0, 0, 17));
        AddAcquiredCardDetails(Tree, *CardDetails, *Card, Build);
    }
    for (int32 EntryIndex = 0; EntryIndex < EntryButtons.Num(); ++EntryIndex)
    {
        const bool bSelected = EntryIndex == Index;
        EntryButtons[EntryIndex]->SetBackgroundColor(bSelected ? FLinearColor(1.7f, 1.55f, 1.35f) : FLinearColor::White);
        EntrySelectionLabels[EntryIndex]->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
}

FName UGirlSaviorExpeditionActiveUpgradesWidget::GetSelectedCardId() const
{
    return AcquiredCardIds.IsValidIndex(SelectedCardIndex) ? AcquiredCardIds[SelectedCardIndex] : NAME_None;
}

UWidget* UGirlSaviorExpeditionActiveUpgradesWidget::GetModalFocusTarget() const
{
    return EntryButtons.IsValidIndex(SelectedCardIndex) ? EntryButtons[SelectedCardIndex].Get() : CloseButton.Get();
}

void UGirlSaviorExpeditionActiveUpgradesWidget::HandleClose()
{
    if (auto* Current = Encounter.Get())
    {
        Current->CloseExpeditionUpgradeInspector();
    }
}

FReply UGirlSaviorExpeditionActiveUpgradesWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
    const FKey Key = KeyEvent.GetKey();
    if (Key == EKeys::Escape || (CloseKey.IsValid() && Key == CloseKey))
    {
        if (!KeyEvent.IsRepeat())
        {
            HandleClose();
        }
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, KeyEvent);
}

#undef LOCTEXT_NAMESPACE
