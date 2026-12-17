#include "Encounters/GirlSaviorCombatWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Encounters/GirlSaviorExpeditionExperienceWidget.h"
#include "Encounters/GirlSaviorExpeditionBagWidget.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Encounters/GirlSaviorLootFeedWidget.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCombatWidgets"

namespace
{
const FLinearColor PanelColor(0.026f, 0.034f, 0.043f, 0.95f);
const FLinearColor TextColor(0.89f, 0.92f, 0.94f);
const FLinearColor MutedColor(0.55f, 0.61f, 0.65f);
const FLinearColor WarmColor(0.95f, 0.59f, 0.30f);

class SGirlSaviorSupportCooldownRing : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SGirlSaviorSupportCooldownRing) {}
        SLATE_ARGUMENT(TWeakObjectPtr<UGirlSaviorSupportCooldownRing>, Ring)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args) { Ring = Args._Ring; }

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(22); }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& DrawElements, int32 Layer, const FWidgetStyle&, bool) const override
    {
        const auto* Widget = Ring.Get();
        if (!Widget || Widget->GetRemainingFraction() <= 0.f)
        {
            return Layer;
        }
        const FVector2D Center = Geometry.GetLocalSize() * 0.5;
        const double Radius = FMath::Min(Center.X, Center.Y) - 1.5;
        const int32 Segments = FMath::Max(2, FMath::CeilToInt(Widget->GetRemainingFraction() * 24.f));
        TArray<FVector2D> Points;
        Points.Reserve(Segments + 1);
        for (int32 Index = 0; Index <= Segments; ++Index)
        {
            const double Angle = -UE_HALF_PI + UE_TWO_PI * Widget->GetRemainingFraction() * Index / Segments;
            Points.Add(Center + Radius * FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)));
        }
        FSlateDrawElement::MakeLines(DrawElements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points),
            ESlateDrawEffect::None, WarmColor, true, 1.6f);
        return Layer;
    }

private:
    TWeakObjectPtr<UGirlSaviorSupportCooldownRing> Ring;
};

UTextBlock* MakeText(UWidgetTree& Tree, const FText& Text, int32 Size,
    const FLinearColor& Color = TextColor, bool bBold = false, FName WidgetName = NAME_None)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), WidgetName);
    Widget->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
    Widget->SetColorAndOpacity(Color);
    Widget->SetText(Text);
    return Widget;
}

UBorder* MakePanel(UWidgetTree& Tree, const FMargin& Padding, const FLinearColor& Color = PanelColor)
{
    auto* Widget = Tree.ConstructWidget<UBorder>();
    Widget->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
    Widget->SetBrushColor(Color);
    Widget->SetPadding(Padding);
    return Widget;
}

// Meter values and their fill come from the same snapshot.
void AddMeter(UWidgetTree& Tree, UVerticalBox& Column, const FText& Label, const FLinearColor& Color,
    TObjectPtr<UTextBlock>& Value, TObjectPtr<UProgressBar>& Bar)
{
    auto* Row = Tree.ConstructWidget<UHorizontalBox>();
    auto* LabelSlot = Row->AddChildToHorizontalBox(MakeText(Tree, Label, 13, MutedColor, true));
    LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Value = MakeText(Tree, FText::GetEmpty(), 15, TextColor, true);
    Row->AddChildToHorizontalBox(Value.Get());
    Column.AddChildToVerticalBox(Row);

    auto* Track = Tree.ConstructWidget<USizeBox>();
    Track->SetHeightOverride(5.f);
    Bar = Tree.ConstructWidget<UProgressBar>();
    FProgressBarStyle Style;
    Style.SetBackgroundImage(FSlateColorBrush(FLinearColor(0.09f, 0.11f, 0.14f)));
    Style.SetFillImage(FSlateColorBrush(FLinearColor::White));
    Bar->SetWidgetStyle(Style);
    Bar->SetFillColorAndOpacity(Color);
    Track->AddChild(Bar.Get());
    Column.AddChildToVerticalBox(Track)->SetPadding(FMargin(0, 5, 0, 0));
}

void UpdateMeter(UTextBlock& Text, UProgressBar& Bar, double Value, double Maximum)
{
    FNumberFormattingOptions Format;
    Format.SetMaximumFractionalDigits(2);
    Text.SetText(FText::Format(LOCTEXT("MeterValue", "{0} / {1}"),
        FText::AsNumber(Value, &Format), FText::AsNumber(Maximum, &Format)));
    Bar.SetPercent(Maximum > 0.0 ? static_cast<float>(FMath::Clamp(Value / Maximum, 0.0, 1.0)) : 0.f);
}

UCanvasPanelSlot* PlacePanel(UCanvasPanel& Canvas, UWidget* Panel, FVector2D Anchor, FVector2D Alignment)
{
    auto* Slot = Canvas.AddChildToCanvas(Panel);
    Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
    Slot->SetAlignment(Alignment);
    Slot->SetAutoSize(true);
    return Slot;
}

void ShowTextWhenPresent(UTextBlock& Widget, const FText& Text)
{
    if (!Widget.GetText().EqualTo(Text))
    {
        Widget.SetText(Text);
    }
    const ESlateVisibility Visibility = Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible;
    if (Widget.GetVisibility() != Visibility)
    {
        Widget.SetVisibility(Visibility);
    }
}
}

void UGirlSaviorSupportCooldownRing::SetRemainingFraction(float InFraction)
{
    if (!FMath::IsNearlyEqual(RemainingFraction, InFraction))
    {
        RemainingFraction = InFraction;
        if (const auto Widget = GetCachedWidget())
        {
            Widget->Invalidate(EInvalidateWidgetReason::Paint);
        }
    }
}

TSharedRef<SWidget> UGirlSaviorSupportCooldownRing::RebuildWidget()
{
    return SNew(SGirlSaviorSupportCooldownRing).Ring(TWeakObjectPtr<UGirlSaviorSupportCooldownRing>(this));
}

TSharedRef<SWidget> UGirlSaviorCombatVitalsWidget::RebuildWidget()
{
    if (WidgetTree && !HealthText)
    {
        auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
        WidgetTree->RootWidget = Root;
        auto* Panel = MakePanel(*WidgetTree, FMargin(14, 11));
        PlacePanel(*Root, Panel, FVector2D::ZeroVector, FVector2D::ZeroVector)->SetPosition(FVector2D(18, 16));
        auto* Width = WidgetTree->ConstructWidget<USizeBox>();
        Width->SetWidthOverride(214.f);
        Panel->AddChild(Width);
        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        Width->AddChild(Column);

        AddMeter(*WidgetTree, *Column, LOCTEXT("Health", "Здоровье"), HealthColor, HealthText, HealthBar);
        BarrierGroup = WidgetTree->ConstructWidget<UVerticalBox>();
        Column->AddChildToVerticalBox(BarrierGroup.Get())->SetPadding(FMargin(0, 9, 0, 0));
        AddMeter(*WidgetTree, *BarrierGroup, LOCTEXT("Barrier", "Барьер"), BarrierColor, BarrierText, BarrierBar);
        BarrierRechargeText = MakeText(*WidgetTree, FText::GetEmpty(), 12, TextColor, false, TEXT("BarrierRechargeText"));
        BarrierGroup->AddChildToVerticalBox(BarrierRechargeText.Get())->SetPadding(FMargin(0, 5, 0, 0));
        RefreshBarrierRecharge();
        DashText = MakeText(*WidgetTree, DashStatus, 12, DashColor);
        Column->AddChildToVerticalBox(DashText.Get())->SetPadding(FMargin(0, 10, 0, 0));
        ExperienceWidget = CreateWidget<UGirlSaviorExpeditionExperienceWidget>(this, UGirlSaviorExpeditionExperienceWidget::StaticClass());
        if (ExperienceWidget)
        {
            Column->AddChildToVerticalBox(ExperienceWidget)->SetPadding(FMargin(0, 7, 0, 0));
        }
        ExpeditionUpgradeStrip = WidgetTree->ConstructWidget<UHorizontalBox>();
        ExpeditionUpgradeStrip->SetVisibility(ESlateVisibility::Collapsed);
        Column->AddChildToVerticalBox(ExpeditionUpgradeStrip)->SetPadding(FMargin(0, 9, 0, 0));
        RefreshVitals();
        BuildWeaponStrip(*Root);
        BuildExpeditionReadout(*Root);
        BuildSupportCards(*Root);
    }
    return Super::RebuildWidget();
}

void UGirlSaviorCombatVitalsWidget::SetExpeditionUpgradeStrip(const UGirlSaviorExpeditionUpgradeRun* Run, const FKey& InspectorKey)
{
    DisplayedUpgradeIconCount = 0;
    DisplayedUpgradeOverflowCount = 0;
    if (!ExpeditionUpgradeStrip)
    {
        return;
    }
    auto& Strip = *ExpeditionUpgradeStrip;
    Strip.ClearChildren();
    Strip.SetVisibility(ESlateVisibility::Collapsed);
    if (!Run || Run->GetAcquiredCardIds().IsEmpty())
    {
        return;
    }
    auto& Tree = *WidgetTree;
    constexpr int32 MaxUpgradeIcons = 3;
    for (const FName CardId : Run->GetAcquiredCardIds())
    {
        if (const auto* Card = Run->FindCard(CardId))
        {
            if (DisplayedUpgradeIconCount < MaxUpgradeIcons)
            {
                auto* Icon = GirlSavior::ExpeditionUpgrades::MakeUpgradeStripIcon(Tree, *Card);
                Strip.AddChildToHorizontalBox(Icon)->SetPadding(FMargin(0, 0, 4, 0));
                ++DisplayedUpgradeIconCount;
            }
            else
            {
                ++DisplayedUpgradeOverflowCount;
            }
        }
    }
    if (DisplayedUpgradeIconCount == 0)
    {
        return;
    }
    if (DisplayedUpgradeOverflowCount > 0)
    {
        const FText Overflow = FText::Format(LOCTEXT("UpgradeOverflow", "+{0}"), FText::AsNumber(DisplayedUpgradeOverflowCount));
        auto* OverflowSlot = Strip.AddChildToHorizontalBox(MakeText(Tree, Overflow, 12, WarmColor, true));
        OverflowSlot->SetPadding(FMargin(2, 0, 5, 0));
        OverflowSlot->SetVerticalAlignment(VAlign_Center);
    }
    if (InspectorKey.IsValid())
    {
        const FText Prompt = FText::Format(LOCTEXT("UpgradeInspectorKey", "[{0}] Усиления"), InspectorKey.GetDisplayName(false));
        auto* PromptSlot = Strip.AddChildToHorizontalBox(MakeText(Tree, Prompt, 10, TextColor));
        PromptSlot->SetVerticalAlignment(VAlign_Center);
    }
    Strip.SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UGirlSaviorCombatVitalsWidget::BuildSupportCards(UCanvasPanel& Root)
{
    auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
    PlacePanel(Root, Stack, FVector2D(1, 1), FVector2D(1, 1))->SetPosition(FVector2D(-18, -18));
    for (int32 SlotIndex = 0; SlotIndex < 2; ++SlotIndex)
    {
        auto* Card = MakePanel(*WidgetTree, FMargin(9, 6));
        Stack->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 4, 0, 0));
        Card->SetVisibility(ESlateVisibility::Collapsed);
        SupportCards.Add(Card);
        auto* Width = WidgetTree->ConstructWidget<USizeBox>();
        Width->SetWidthOverride(290.f);
        Card->AddChild(Width);
        auto* HeaderAndAbilities = WidgetTree->ConstructWidget<UHorizontalBox>();
        Width->AddChild(HeaderAndAbilities);
        auto* PortraitBox = WidgetTree->ConstructWidget<USizeBox>();
        PortraitBox->SetWidthOverride(42.f);
        PortraitBox->SetHeightOverride(42.f);
        auto* PortraitSlot = HeaderAndAbilities->AddChildToHorizontalBox(PortraitBox);
        PortraitSlot->SetPadding(FMargin(0, 0, 8, 0));
        PortraitSlot->SetVerticalAlignment(VAlign_Center);
        auto* Portrait = WidgetTree->ConstructWidget<UImage>();
        PortraitBox->AddChild(Portrait);
        SupportPortraits.Add(Portrait);

        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        HeaderAndAbilities->AddChildToHorizontalBox(Column)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* Name = MakeText(*WidgetTree, FText::GetEmpty(), 14, TextColor, true);
        Column->AddChildToVerticalBox(Name);
        SupportNames.Add(Name);
        for (int32 AbilityIndex = 0; AbilityIndex < 2; ++AbilityIndex)
        {
            auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
            Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 2, 0, 0));
            auto* IconBox = WidgetTree->ConstructWidget<USizeBox>();
            IconBox->SetWidthOverride(22.f);
            IconBox->SetHeightOverride(22.f);
            Row->AddChildToHorizontalBox(IconBox)->SetPadding(FMargin(0, 0, 4, 0));
            auto* Icon = WidgetTree->ConstructWidget<UImage>();
            if (AbilityIndex == 0)
            {
                auto* Overlay = WidgetTree->ConstructWidget<UOverlay>();
                IconBox->AddChild(Overlay);
                Overlay->AddChildToOverlay(Icon);
                auto* Ring = WidgetTree->ConstructWidget<UGirlSaviorSupportCooldownRing>();
                Overlay->AddChildToOverlay(Ring);
                SupportCooldowns.Add(Ring);
            }
            else
            {
                IconBox->AddChild(Icon);
            }
            SupportAbilityIcons.Add(Icon);
            auto* Label = MakeText(*WidgetTree, FText::GetEmpty(), 12, AbilityIndex == 0 ? TextColor : MutedColor);
            Label->SetAutoWrapText(true);
            Row->AddChildToHorizontalBox(Label)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            SupportAbilityNames.Add(Label);
        }
        auto* Readiness = MakeText(*WidgetTree, FText::GetEmpty(), 12, WarmColor);
        Column->AddChildToVerticalBox(Readiness);
        SupportReadiness.Add(Readiness);
    }
}

void UGirlSaviorCombatVitalsWidget::SetSupportAbilityViews(TConstArrayView<FGirlSaviorSupportAbilityState> Slots,
    double Now, bool bCombatActive)
{
    for (int32 Index = 0; Index < SupportCards.Num(); ++Index)
    {
        const auto* SupportSlot = Slots.FindByPredicate([Index](const FGirlSaviorSupportAbilityState& Entry)
        {
            return Entry.SlotIndex == Index;
        });
        const bool bPresent = SupportSlot && SupportSlot->Heroine && SupportSlot->Active && SupportSlot->Passive;
        SupportCards[Index]->SetVisibility(bPresent ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (!bPresent)
        {
            continue;
        }
        const double Remaining = FMath::Max(0., SupportSlot->CooldownEndsAt - Now);
        const bool bEffectRunning = SupportSlot->ActiveEndsAt > Now;
        SupportNames[Index]->SetText(SupportSlot->Heroine->DisplayName);
        SupportPortraits[Index]->SetBrushFromTexture(SupportSlot->Heroine->Portrait.Get());
        SupportAbilityNames[Index * 2]->SetText(FText::Format(LOCTEXT("ActiveSupport", "Активная · {0}"), SupportSlot->Active->DisplayName));
        SupportAbilityNames[Index * 2 + 1]->SetText(FText::Format(LOCTEXT("PassiveSupport", "Пассивная · {0}"), SupportSlot->Passive->DisplayName));
        SupportAbilityIcons[Index * 2]->SetBrushFromTexture(SupportSlot->Active->Icon.Get());
        SupportAbilityIcons[Index * 2]->SetOpacity(Remaining > 0. ? 0.48f : 1.f);
        SupportAbilityIcons[Index * 2 + 1]->SetBrushFromTexture(SupportSlot->Passive->Icon.Get());
        FText Status;
        if (!bCombatActive)
        {
            Status = LOCTEXT("SupportBeforeBattle", "До начала боя");
        }
        else if (Remaining > 0.)
        {
            Status = FText::Format(bEffectRunning ? LOCTEXT("SupportActiveCooldown", "{0} с · Действует")
                : LOCTEXT("SupportCooldown", "{0} с"), FText::AsNumber(FMath::CeilToInt(Remaining)));
        }
        else
        {
            Status = SupportSlot->bWaitsForDamage
                ? LOCTEXT("SupportWaitingForDamage", "Ждёт ранения") : LOCTEXT("SupportWaitingForTarget", "Ждёт цели");
        }
        if (!SupportReadiness[Index]->GetText().EqualTo(Status))
        {
            SupportReadiness[Index]->SetText(Status);
        }
        SupportCooldowns[Index]->SetRemainingFraction(SupportSlot->CooldownSeconds > 0.
            ? static_cast<float>(FMath::Clamp(Remaining / SupportSlot->CooldownSeconds, 0., 1.)) : 0.f);
        const bool bJustActivated = SupportSlot->ActivationSequence > 0 && Now < SupportSlot->LastActivatedAt + 0.24;
        SupportCards[Index]->SetBrushColor(bJustActivated ? FLinearColor(0.16f, 0.11f, 0.06f, 0.98f) : PanelColor);
    }
}

void UGirlSaviorCombatVitalsWidget::BuildExpeditionReadout(UCanvasPanel& Root)
{
    auto* ExpeditionColumn = WidgetTree->ConstructWidget<UVerticalBox>();
    PlacePanel(Root, ExpeditionColumn, FVector2D(1, 0), FVector2D(1, 0))->SetPosition(FVector2D(-18, 16));
    ExpeditionPanel = MakePanel(*WidgetTree, FMargin(14, 10));
    ExpeditionColumn->AddChildToVerticalBox(ExpeditionPanel.Get());
    auto* Width = WidgetTree->ConstructWidget<USizeBox>();
    // Measure wrapped rows before the first paint, including after a prompt changes.
    constexpr float ReadoutWidth = 282.f;
    Width->SetWidthOverride(ReadoutWidth);
    ExpeditionPanel->AddChild(Width);
    auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
    Width->AddChild(Column);
    ExpeditionObjective = MakeText(*WidgetTree, FText::GetEmpty(), 15, TextColor, true);
    ExpeditionObjective->SetWrapTextAt(ReadoutWidth);
    Column->AddChildToVerticalBox(ExpeditionObjective.Get())->SetPadding(FMargin(0, 2));
    RescueChargeTrack = WidgetTree->ConstructWidget<USizeBox>();
    RescueChargeTrack->SetHeightOverride(5.f);
    RescueChargeBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("RescueChargeBar"));
    FProgressBarStyle ChargeStyle;
    ChargeStyle.SetBackgroundImage(FSlateColorBrush(FLinearColor(0.09f, 0.11f, 0.14f)));
    ChargeStyle.SetFillImage(FSlateColorBrush(FLinearColor::White));
    RescueChargeBar->SetWidgetStyle(ChargeStyle);
    RescueChargeBar->SetFillColorAndOpacity(TextColor);
    RescueChargeTrack->AddChild(RescueChargeBar.Get());
    Column->AddChildToVerticalBox(RescueChargeTrack.Get())->SetPadding(FMargin(0, 5, 0, 0));
    RescueChargeTime = MakeText(*WidgetTree, FText::GetEmpty(), 13, TextColor, false, TEXT("RescueChargeTime"));
    Column->AddChildToVerticalBox(RescueChargeTime.Get())->SetPadding(FMargin(0, 2));

    ExpeditionNextStep = MakeText(*WidgetTree, FText::GetEmpty(), 14, TextColor);
    ExpeditionPersonalRequestStatus = MakeText(*WidgetTree, FText::GetEmpty(), 14, WarmColor, true,
        TEXT("ExpeditionPersonalRequestStatus"));
    ExpeditionPrompt = MakeText(*WidgetTree, FText::GetEmpty(), 14, TextColor);
    ExpeditionStatus = MakeText(*WidgetTree, FText::GetEmpty(), 13, WarmColor);
    CampfireReadout = MakeText(*WidgetTree, FText::GetEmpty(), 13, WarmColor, false, TEXT("CampfireReadout"));
    CampfireReadout->SetVisibility(ESlateVisibility::Collapsed);
    DisplayedCampfireFadeSeconds.Reset();
    bDisplayedCampfireSpent = false;
    for (UTextBlock* Line : {CampfireReadout.Get(), ExpeditionNextStep.Get(), ExpeditionPersonalRequestStatus.Get(),
        ExpeditionPrompt.Get(), ExpeditionStatus.Get()})
    {
        Line->SetWrapTextAt(ReadoutWidth);
        Line->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
        Column->AddChildToVerticalBox(Line)->SetPadding(FMargin(0, 2));
    }
    SetExpeditionReadout({});

    LootFeedWidget = CreateWidget<UGirlSaviorLootFeedWidget>(this,
        LootFeedWidgetClass ? LootFeedWidgetClass.Get() : UGirlSaviorLootFeedWidget::StaticClass());
    if (LootFeedWidget)
    {
        LootFeedWidget->SetVisibility(ESlateVisibility::Collapsed);
        ExpeditionColumn->AddChildToVerticalBox(LootFeedWidget.Get())->SetPadding(FMargin(0, 3, 0, 0));
    }
}

FText UGirlSaviorCombatVitalsWidget::GetDisplayedCampfireReadout() const
{
    return CampfireReadout ? CampfireReadout->GetText() : FText::GetEmpty();
}

FText UGirlSaviorCombatVitalsWidget::GetDisplayedExpeditionPrompt() const
{
    return ExpeditionPrompt ? ExpeditionPrompt->GetText() : FText::GetEmpty();
}

void UGirlSaviorCombatVitalsWidget::SetExpeditionReadout(const FGirlSaviorExpeditionInteractionView& View)
{
    if (!ExpeditionPanel)
    {
        return;
    }
    ShowTextWhenPresent(*ExpeditionObjective, View.Objective);
    ShowTextWhenPresent(*ExpeditionNextStep, View.NextStep);
    ShowTextWhenPresent(*ExpeditionPersonalRequestStatus, View.PersonalRequestStatus);
    ShowTextWhenPresent(*ExpeditionPrompt, View.Prompt);
    ShowTextWhenPresent(*ExpeditionStatus, View.Status);

    if (DisplayedCampfireFadeSeconds != View.CampfireFadeSeconds || bDisplayedCampfireSpent != View.bCampfireSpentNearby)
    {
        DisplayedCampfireFadeSeconds = View.CampfireFadeSeconds;
        bDisplayedCampfireSpent = View.bCampfireSpentNearby;
        FText CampfireText;
        if (DisplayedCampfireFadeSeconds.IsSet())
        {
            CampfireText = FText::Format(LOCTEXT("CampfireFadeSeconds", "Костёр гаснет · {0} с"),
                FText::AsNumber(DisplayedCampfireFadeSeconds.GetValue()));
        }
        else if (bDisplayedCampfireSpent)
        {
            CampfireText = LOCTEXT("CampfireSpent", "Костёр погас");
        }
        ShowTextWhenPresent(*CampfireReadout, CampfireText);
    }

    const bool bHasCharge = View.RescueCharge.IsSet();
    const auto ChargeVisibility = bHasCharge ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
    if (RescueChargeTrack->GetVisibility() != ChargeVisibility)
    {
        RescueChargeTrack->SetVisibility(ChargeVisibility);
    }
    if (bHasCharge)
    {
        const auto& Charge = View.RescueCharge.GetValue();
        if (RescueChargeBar->GetPercent() != Charge.ChargeFraction)
        {
            RescueChargeBar->SetPercent(Charge.ChargeFraction);
        }
        const double ElapsedWholeSeconds = FMath::FloorToDouble(Charge.ElapsedSeconds);
        if (DisplayedRescueElapsedSeconds != ElapsedWholeSeconds || DisplayedRescueTargetSeconds != Charge.TargetSeconds)
        {
            DisplayedRescueElapsedSeconds = ElapsedWholeSeconds;
            DisplayedRescueTargetSeconds = Charge.TargetSeconds;
            ShowTextWhenPresent(*RescueChargeTime, FText::Format(LOCTEXT("RescueChargeSeconds", "{0} / {1} с"),
                FText::AsNumber(ElapsedWholeSeconds), FText::AsNumber(Charge.TargetSeconds)));
        }
    }
    else
    {
        DisplayedRescueElapsedSeconds = -1.0;
        DisplayedRescueTargetSeconds = 0.f;
        ShowTextWhenPresent(*RescueChargeTime, FText::GetEmpty());
    }

    const bool bHasReadout = !View.Objective.IsEmpty() || !View.NextStep.IsEmpty() || !View.PersonalRequestStatus.IsEmpty()
        || !View.Prompt.IsEmpty() || !View.Status.IsEmpty() || bHasCharge
        || View.CampfireFadeSeconds.IsSet() || View.bCampfireSpentNearby;
    const auto PanelVisibility = bHasReadout ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
    if (ExpeditionPanel->GetVisibility() != PanelVisibility)
    {
        ExpeditionPanel->SetVisibility(PanelVisibility);
    }
}

void UGirlSaviorCombatVitalsWidget::BuildWeaponStrip(UCanvasPanel& Root)
{
    auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
    PlacePanel(Root, Stack, FVector2D(0, 1), FVector2D(0, 1))->SetPosition(FVector2D(18, -16));
    const auto* ConfiguredBagClass = ExpeditionBagWidgetClass.Get();
    ExpeditionBagWidget = CreateWidget<UGirlSaviorExpeditionBagWidget>(this,
        ConfiguredBagClass ? ExpeditionBagWidgetClass.Get() : UGirlSaviorExpeditionBagWidget::StaticClass());
    if (ExpeditionBagWidget)
    {
        ExpeditionBagWidget->SetVisibility(ESlateVisibility::Collapsed);
        Stack->AddChildToVerticalBox(ExpeditionBagWidget)->SetPadding(FMargin(0, 0, 0, 8));
    }
    WeaponStrip = WidgetTree->ConstructWidget<UHorizontalBox>();
    Stack->AddChildToVerticalBox(WeaponStrip.Get());
    for (int32 Index = 0; Index < FGirlSaviorWeaponLoadout::SlotCount; ++Index)
    {
        auto* Frame = MakePanel(*WidgetTree, FMargin(2));
        auto* Card = MakePanel(*WidgetTree, FMargin(7, 4), FLinearColor(0.026f, 0.034f, 0.043f, 1.f));
        auto* Width = WidgetTree->ConstructWidget<USizeBox>();
        Width->SetWidthOverride(110.f);
        Width->SetHeightOverride(48.f);
        Card->AddChild(Width);
        Frame->AddChild(Card);
        WeaponStrip->AddChildToHorizontalBox(Frame)->SetPadding(FMargin(Index == 0 ? 0 : 6, 0, 0, 0));
        WeaponSlotFrames.Add(Frame);

        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        Width->AddChild(Column);
        auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        Column->AddChildToVerticalBox(Row);
        auto* Number = Row->AddChildToHorizontalBox(MakeText(*WidgetTree, FText::AsNumber(Index + 1), 13, TextColor, true));
        Number->SetVerticalAlignment(VAlign_Center);
        Number->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* Marker = MakeText(*WidgetTree, LOCTEXT("WeaponActiveMarker", "◆"), 10, WarmColor);
        Row->AddChildToHorizontalBox(Marker)->SetVerticalAlignment(VAlign_Center);
        WeaponActiveMarkers.Add(Marker);

        auto* IconBox = WidgetTree->ConstructWidget<USizeBox>();
        IconBox->SetWidthOverride(20.f);
        IconBox->SetHeightOverride(20.f);
        auto* Icon = WidgetTree->ConstructWidget<UImage>();
        IconBox->AddChild(Icon);
        auto* IconSlot = Row->AddChildToHorizontalBox(IconBox);
        IconSlot->SetVerticalAlignment(VAlign_Center);
        WeaponSlotIcons.Add(Icon);

        auto* Name = MakeText(*WidgetTree, FText::GetEmpty(), 11);
        Name->SetAutoWrapText(true);
        Column->AddChildToVerticalBox(Name)->SetPadding(FMargin(0, 2, 0, 0));
        WeaponSlotNames.Add(Name);
    }
    RefreshWeaponStrip();
}

// The same snapshot prepares the initial HUD and every subsequent switch.
void UGirlSaviorCombatVitalsWidget::SetWeaponView(const FGirlSaviorWeaponView& InView)
{
    DisplayedWeaponView = InView;
    RefreshWeaponStrip();
}

void UGirlSaviorCombatVitalsWidget::RefreshWeaponStrip()
{
    if (!WeaponStrip)
    {
        return;
    }
    const bool bConfigured = DisplayedWeaponView.Slots.Num() == FGirlSaviorWeaponLoadout::SlotCount
        && DisplayedWeaponView.Slots.IsValidIndex(DisplayedWeaponView.ActiveIndex);
    WeaponStrip->SetVisibility(bConfigured ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    for (int32 Index = 0; Index < WeaponSlotFrames.Num(); ++Index)
    {
        const auto* WeaponSlot = bConfigured ? &DisplayedWeaponView.Slots[Index] : nullptr;
        const bool bFilled = WeaponSlot && !WeaponSlot->WeaponId.IsNone();
        const bool bActive = bFilled && Index == DisplayedWeaponView.ActiveIndex;
        WeaponSlotFrames[Index]->SetBrushColor(bActive ? WarmColor : FLinearColor(0.12f, 0.16f, 0.20f));
        WeaponActiveMarkers[Index]->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        WeaponSlotNames[Index]->SetText(bFilled ? WeaponSlot->DisplayName : LOCTEXT("WeaponSlotEmpty", "Пусто"));
        WeaponSlotNames[Index]->SetColorAndOpacity(bFilled ? TextColor : MutedColor);
        UTexture2D* Icon = bFilled ? WeaponSlot->Icon.Get() : nullptr;
        WeaponSlotIcons[Index]->SetBrushFromTexture(Icon);
        WeaponSlotIcons[Index]->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UGirlSaviorCombatVitalsWidget::SetVitals(double Health, double HealthLimit, double Barrier, double InitialBarrier)
{
    DisplayedHealth = Health;
    DisplayedMaxHealth = HealthLimit;
    DisplayedBarrier = Barrier;
    DisplayedMaxBarrier = InitialBarrier;
    RefreshVitals();
}

void UGirlSaviorCombatVitalsWidget::RefreshVitals()
{
    if (HealthText)
    {
        UpdateMeter(*HealthText, *HealthBar, DisplayedHealth, DisplayedMaxHealth);
        UpdateMeter(*BarrierText, *BarrierBar, DisplayedBarrier, DisplayedMaxBarrier);
        BarrierGroup->SetVisibility(IsBarrierVisible() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UGirlSaviorCombatVitalsWidget::SetBarrierRechargeSeconds(TOptional<int64> InSeconds)
{
    if (DisplayedBarrierRechargeSeconds != InSeconds)
    {
        DisplayedBarrierRechargeSeconds = InSeconds;
        RefreshBarrierRecharge();
    }
}

void UGirlSaviorCombatVitalsWidget::RefreshBarrierRecharge()
{
    if (BarrierRechargeText)
    {
        ShowTextWhenPresent(*BarrierRechargeText, DisplayedBarrierRechargeSeconds.IsSet()
            ? FText::Format(LOCTEXT("BarrierRecharge", "Восстановление через {0} с"),
                FText::AsNumber(DisplayedBarrierRechargeSeconds.GetValue()))
            : FText::GetEmpty());
    }
}

bool UGirlSaviorCombatVitalsWidget::IsBarrierRechargeVisible() const
{
    return IsVisible() && BarrierGroup && BarrierGroup->IsVisible() && BarrierRechargeText && BarrierRechargeText->IsVisible();
}

FText UGirlSaviorCombatVitalsWidget::GetDisplayedBarrierRechargeText() const
{
    return IsBarrierRechargeVisible() ? BarrierRechargeText->GetText() : FText::GetEmpty();
}

FText UGirlSaviorCombatVitalsWidget::GetDisplayedSupportReadiness(int32 SlotIndex) const
{
    return IsVisible() && SupportCards.IsValidIndex(SlotIndex) && SupportCards[SlotIndex]->IsVisible()
        && SupportReadiness.IsValidIndex(SlotIndex) ? SupportReadiness[SlotIndex]->GetText() : FText::GetEmpty();
}

void UGirlSaviorCombatVitalsWidget::SetDash(const FText& Status, const FLinearColor& Color)
{
    DashStatus = Status;
    DashColor = Color;
    if (DashText)
    {
        DashText->SetText(Status);
        DashText->SetColorAndOpacity(Color);
    }
}

FText UGirlSaviorCombatVitalsWidget::GetDisplayedDashText() const
{
    return DashStatus;
}

TSharedRef<SWidget> UGirlSaviorCombatOutcomeWidget::RebuildWidget()
{
    if (WidgetTree && !DeathNotice)
    {
        auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
        WidgetTree->RootWidget = Root;

        // The early, noninteractive notice leaves the fall and the center of the playfield visible.
        DeathNotice = MakePanel(*WidgetTree, FMargin(22, 13));
        PlacePanel(*Root, DeathNotice.Get(), FVector2D(0.5, 0.18), FVector2D(0.5, 0.0));
        auto* NoticeColumn = WidgetTree->ConstructWidget<UVerticalBox>();
        DeathNotice->AddChild(NoticeColumn);
        auto* NoticeTitle = MakeText(*WidgetTree, LOCTEXT("Defeat", "Герой погиб"), 24, TextColor, true);
        NoticeTitle->SetJustification(ETextJustify::Center);
        NoticeColumn->AddChildToVerticalBox(NoticeTitle);
        NoticeCause = MakeText(*WidgetTree, FText::GetEmpty(), 14, WarmColor);
        NoticeCause->SetJustification(ETextJustify::Center);
        NoticeColumn->AddChildToVerticalBox(NoticeCause.Get())->SetPadding(FMargin(0, 4, 0, 0));

        ResultBackdrop = MakePanel(*WidgetTree, FMargin(), FLinearColor(0, 0, 0, 0.54f));
        auto* BackdropSlot = Root->AddChildToCanvas(ResultBackdrop.Get());
        BackdropSlot->SetAnchors(FAnchors(0, 0, 1, 1));
        BackdropSlot->SetOffsets(FMargin());

        ResultPanel = MakePanel(*WidgetTree, FMargin(26, 22));
        PlacePanel(*Root, ResultPanel.Get(), FVector2D(0.5, 0.5), FVector2D(0.5, 0.5));
        auto* Width = WidgetTree->ConstructWidget<USizeBox>();
        Width->SetWidthOverride(308.f);
        ResultPanel->AddChild(Width);
        auto* ResultColumn = WidgetTree->ConstructWidget<UVerticalBox>();
        Width->AddChild(ResultColumn);

        ResultTitle = MakeText(*WidgetTree, FText::GetEmpty(), 26, TextColor, true);
        ResultColumn->AddChildToVerticalBox(ResultTitle.Get());
        ResultCause = MakeText(*WidgetTree, FText::GetEmpty(), 15, WarmColor);
        ResultCause->SetAutoWrapText(true);
        ResultColumn->AddChildToVerticalBox(ResultCause.Get())->SetPadding(FMargin(0, 6, 0, 0));
        ResultExpeditionDetail = MakeText(*WidgetTree, FText::GetEmpty(), 15);
        ResultExpeditionDetail->SetAutoWrapText(true);
        ResultColumn->AddChildToVerticalBox(ResultExpeditionDetail.Get())->SetPadding(FMargin(0, 6, 0, 0));
        ResultActionStatus = MakeText(*WidgetTree, FText::GetEmpty(), 14, WarmColor);
        ResultActionStatus->SetAutoWrapText(true);
        ResultColumn->AddChildToVerticalBox(ResultActionStatus.Get())->SetPadding(FMargin(0, 6, 0, 0));

        RetryButton = WidgetTree->ConstructWidget<UButton>();
        FButtonStyle ButtonStyle;
        ButtonStyle.SetNormal(FSlateColorBrush(FLinearColor(0.80f, 0.48f, 0.22f)));
        ButtonStyle.SetHovered(FSlateColorBrush(FLinearColor(0.95f, 0.63f, 0.30f)));
        ButtonStyle.SetPressed(FSlateColorBrush(FLinearColor(0.69f, 0.37f, 0.16f)));
        RetryButton->SetStyle(ButtonStyle);
        auto* ButtonLabel = MakePanel(*WidgetTree, FMargin(14, 6), FLinearColor::Transparent);
        ResultActionLabel = MakeText(*WidgetTree, FText::GetEmpty(), 15, PanelColor, true);
        ButtonLabel->AddChild(ResultActionLabel.Get());
        RetryButton->AddChild(ButtonLabel);
        RetryButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRetryClicked);
        auto* RetrySlot = ResultColumn->AddChildToVerticalBox(RetryButton.Get());
        RetrySlot->SetPadding(FMargin(0, 17, 0, 0));
        RetrySlot->SetHorizontalAlignment(HAlign_Left);
        ClearResult();
    }
    return Super::RebuildWidget();
}

void UGirlSaviorCombatOutcomeWidget::ClearResult()
{
    if (DeathNotice)
    {
        DeathNotice->SetVisibility(ESlateVisibility::Collapsed);
        ResultBackdrop->SetVisibility(ESlateVisibility::Collapsed);
        ResultPanel->SetVisibility(ESlateVisibility::Collapsed);
        ResultActionStatus->SetVisibility(ESlateVisibility::Collapsed);
        ResultExpeditionDetail->SetVisibility(ESlateVisibility::Collapsed);
        RetryButton->SetIsEnabled(true);
    }
}

void UGirlSaviorCombatOutcomeWidget::ShowDeathNotice(const FText& Cause)
{
    ClearResult();
    NoticeCause->SetText(Cause);
    DeathNotice->SetVisibility(ESlateVisibility::HitTestInvisible);
}

// The same panel presents victories, defeats and interrupted Camp launches.
void UGirlSaviorCombatOutcomeWidget::PresentResult(const FText& Title, const FText& Detail, const FText& Action)
{
    ClearResult();
    ResultTitle->SetText(Title);
    ResultCause->SetText(Detail);
    ResultCause->SetVisibility(Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    ResultActionLabel->SetText(Action);
    RetryButton->SetVisibility(Action.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ResultBackdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
    ResultPanel->SetVisibility(ESlateVisibility::Visible);
}

void UGirlSaviorCombatOutcomeWidget::ShowResult(bool bDefeated, const FText& Cause, const FText& Action,
    const FText& ExpeditionResult)
{
    PresentResult(bDefeated ? LOCTEXT("Defeat", "Герой погиб") : LOCTEXT("Success", "Выход достигнут"), Cause, Action);
    ShowTextWhenPresent(*ResultExpeditionDetail, ExpeditionResult);
}

void UGirlSaviorCombatOutcomeWidget::ShowRecovery(const FText& Message, const FText& Action)
{
    PresentResult(LOCTEXT("RecoveryTitle", "Вылазка прервана"), Message, Action);
}

void UGirlSaviorCombatOutcomeWidget::ShowExtractionSavePending(const FText& Message)
{
    PresentResult(LOCTEXT("ExtractionSaveTitle", "Сохранение итога вылазки"), Message,
        LOCTEXT("RetryExtractionSave", "Проверить запись"));
}

// Keep the result and its cause visible when an action can be retried from the origin.
void UGirlSaviorCombatOutcomeWidget::SetActionFailure(const FText& Message)
{
    ResultActionStatus->SetText(Message);
    ResultActionStatus->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    RetryButton->SetIsEnabled(true);
}

void UGirlSaviorCombatOutcomeWidget::HandleRetryClicked()
{
    if (IsOutcomePanelVisible() && RetryButton->GetVisibility() == ESlateVisibility::Visible && RetryButton->GetIsEnabled())
    {
        RetryButton->SetIsEnabled(false);
        OnRetryRequested.Broadcast();
    }
}

bool UGirlSaviorCombatOutcomeWidget::IsDeathNoticeVisible() const
{
    return DeathNotice && DeathNotice->GetVisibility() != ESlateVisibility::Collapsed;
}

bool UGirlSaviorCombatOutcomeWidget::IsOutcomePanelVisible() const
{
    return ResultPanel && ResultPanel->GetVisibility() == ESlateVisibility::Visible;
}

FText UGirlSaviorCombatOutcomeWidget::GetDisplayedTitle() const
{
    if (IsDeathNoticeVisible())
    {
        return LOCTEXT("Defeat", "Герой погиб");
    }
    return IsOutcomePanelVisible() ? ResultTitle->GetText() : FText::GetEmpty();
}

FText UGirlSaviorCombatOutcomeWidget::GetDisplayedCause() const
{
    if (IsDeathNoticeVisible())
    {
        return NoticeCause->GetText();
    }
    return IsOutcomePanelVisible() ? ResultCause->GetText() : FText::GetEmpty();
}

FText UGirlSaviorCombatOutcomeWidget::GetDisplayedActionLabel() const
{
    return IsOutcomePanelVisible() ? ResultActionLabel->GetText() : FText::GetEmpty();
}

FText UGirlSaviorCombatOutcomeWidget::GetActionStatus() const
{
    return IsOutcomePanelVisible() && ResultActionStatus->GetVisibility() != ESlateVisibility::Collapsed
        ? ResultActionStatus->GetText() : FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
