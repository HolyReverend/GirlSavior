#include "Encounters/GirlSaviorExpeditionBagWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Styling/CoreStyle.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Widgets/SWidget.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionBag"

namespace
{
constexpr float BagWidth = 360.f;
const FLinearColor BagFill(0.022f, 0.018f, 0.026f, 0.94f);
const FLinearColor BagOutline(0.30f, 0.18f, 0.08f, 1.f);
const FLinearColor BagInk(0.96f, 0.88f, 0.77f, 1.f);
const FLinearColor BagMutedInk(0.71f, 0.61f, 0.48f, 1.f);

UTextBlock* MakeBagText(UWidgetTree& Tree, const FText& Text, int32 Size, bool bBold = false,
    const FLinearColor& Color = BagInk)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>();
    Widget->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
    Widget->SetColorAndOpacity(Color);
    Widget->SetText(Text);
    return Widget;
}

UBorder* MakeBagPanel(UWidgetTree& Tree, FMargin Padding)
{
    auto* Panel = Tree.ConstructWidget<UBorder>();
    Panel->SetBrush(FSlateRoundedBoxBrush(BagFill, 3.f, BagOutline, 1.f));
    Panel->SetPadding(Padding);
    return Panel;
}

USizeBox* MakeSquare(UWidgetTree& Tree, float Size)
{
    auto* Box = Tree.ConstructWidget<USizeBox>();
    Box->SetWidthOverride(Size);
    Box->SetHeightOverride(Size);
    return Box;
}

void SetAccessibleLabel(UWidget& Widget, const FText& Label)
{
#if WITH_ACCESSIBILITY
    const TSharedRef<SWidget> SlateWidget = Widget.TakeWidget();
    SlateWidget->SetAccessibleBehavior(EAccessibleBehavior::Custom, Label);
    SlateWidget->SetCanChildrenBeAccessible(false);
#endif
}

void AddBagRow(UWidgetTree& Tree, UVerticalBox& Column, const FGirlSaviorExpeditionBagRow& Data, bool bCompact)
{
    auto* Height = Tree.ConstructWidget<USizeBox>();
    Height->SetMinDesiredHeight(bCompact ? 24.f : 28.f);
    Column.AddChildToVerticalBox(Height);
    auto* Row = Tree.ConstructWidget<UHorizontalBox>();
    Height->AddChild(Row);
    auto* IconBox = MakeSquare(Tree, bCompact ? 20.f : 24.f);
    auto* IconSlot = Row->AddChildToHorizontalBox(IconBox);
    IconSlot->SetVerticalAlignment(VAlign_Center);
    IconSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
    if (Data.Icon)
    {
        auto* Icon = Tree.ConstructWidget<UImage>();
        Icon->SetBrushFromTexture(Data.Icon);
        IconBox->AddChild(Icon);
    }
    else
    {
        auto* Glyph = MakeBagText(Tree, Data.bIndividualFind ? LOCTEXT("FindGlyph", "✦") : LOCTEXT("MaterialGlyph", "◇"),
            bCompact ? 13 : 16, false, BagMutedInk);
        Glyph->SetJustification(ETextJustify::Center);
        IconBox->AddChild(Glyph);
    }

    const int32 TextSize = bCompact ? 14 : 16;
    auto* Name = MakeBagText(Tree, Data.DisplayName, TextSize);
    Name->SetAutoWrapText(true);
    auto* NameSlot = Row->AddChildToHorizontalBox(Name);
    NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    NameSlot->SetVerticalAlignment(VAlign_Center);

    const FText CountText = FText::AsNumber(Data.Count);
    auto* Quantity = MakeBagText(Tree, CountText, TextSize, true);
    Quantity->SetJustification(ETextJustify::Right);
    auto* QuantitySlot = Row->AddChildToHorizontalBox(Quantity);
    QuantitySlot->SetVerticalAlignment(VAlign_Center);
    QuantitySlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));

    const FText AccessibleLabel = Data.Description.IsEmpty()
        ? FText::Format(LOCTEXT("AccessibleRow", "{0}, {1}"), Data.DisplayName, CountText)
        : FText::Format(LOCTEXT("AccessibleRowDescription", "{0}, {1}. {2}"), Data.DisplayName, CountText, Data.Description);
    SetAccessibleLabel(*Row, AccessibleLabel);
}
}

FGirlSaviorExpeditionBagView UGirlSaviorExpeditionBagWidget::BuildView(const FGirlSaviorRunBagState& Bag,
    const UDataTable& MaterialTable, const UDataTable* WeaponTable, FName OrdinaryMaterialId)
{
    return GirlSavior::ExpeditionBag::BuildView(Bag, MaterialTable, WeaponTable, OrdinaryMaterialId);
}

TSharedRef<SWidget> UGirlSaviorExpeditionBagWidget::RebuildWidget()
{
    if (WidgetTree && !BagPanel)
    {
        SetIsFocusable(false);
        auto* Width = WidgetTree->ConstructWidget<USizeBox>();
        Width->SetWidthOverride(BagWidth);
        Width->SetVisibility(ESlateVisibility::HitTestInvisible);
        WidgetTree->RootWidget = Width;

        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        Width->AddChild(Column);
        BagPanel = MakeBagPanel(*WidgetTree, FMargin(12.f, 9.f));
        Column->AddChildToVerticalBox(BagPanel)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

        auto* Contents = WidgetTree->ConstructWidget<UVerticalBox>();
        BagPanel->AddChild(Contents);
        Contents->AddChildToVerticalBox(MakeBagText(*WidgetTree, LOCTEXT("BagTitle", "Сумка"), 18, true))
            ->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
        RowColumn = WidgetTree->ConstructWidget<UVerticalBox>();
        Contents->AddChildToVerticalBox(RowColumn);
        BuildCounterStrip(*Column);
        RefreshRows();
        RefreshCounters();
        SetBagHeld(bBagHeld);
    }
    return Super::RebuildWidget();
}

void UGirlSaviorExpeditionBagWidget::BuildCounterStrip(UVerticalBox& Column)
{
    auto* Panel = MakeBagPanel(*WidgetTree, FMargin(8.f, 5.f));
    Column.AddChildToVerticalBox(Panel);
    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFitX);
    Scale->SetStretchDirection(EStretchDirection::DownOnly);
    Panel->AddChild(Scale);
    auto* Strip = WidgetTree->ConstructWidget<UHorizontalBox>();
    Scale->AddChild(Strip);

    KeyLabel = MakeBagText(*WidgetTree, BagKeyText, 13, true, BagMutedInk);
    auto* KeySlot = Strip->AddChildToHorizontalBox(KeyLabel);
    KeySlot->SetVerticalAlignment(VAlign_Center);
    KeySlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
    Strip->AddChildToHorizontalBox(MakeBagText(*WidgetTree, LOCTEXT("BagLabel", "Сумка"), 13, true))
        ->SetVerticalAlignment(VAlign_Center);

    const FText Glyphs[] = {
        LOCTEXT("OrdinaryGlyph", "◇"), LOCTEXT("SpecialGlyph", "◆"), LOCTEXT("ConstructionGlyph", "▤"),
        LOCTEXT("AssemblyGlyph", "#"), LOCTEXT("FindGlyph", "✦")
    };
    for (const FText& Glyph : Glyphs)
    {
        auto& Widgets = CounterWidgets.AddDefaulted_GetRef();
        Widgets.Cell = WidgetTree->ConstructWidget<UHorizontalBox>();
        Strip->AddChildToHorizontalBox(Widgets.Cell)->SetPadding(FMargin(9.f, 0.f, 0.f, 0.f));
        auto* IconBox = MakeSquare(*WidgetTree, 18.f);
        auto* IconSlot = Widgets.Cell->AddChildToHorizontalBox(IconBox);
        IconSlot->SetVerticalAlignment(VAlign_Center);
        IconSlot->SetPadding(FMargin(0.f, 0.f, 3.f, 0.f));

        auto* IconStack = WidgetTree->ConstructWidget<UOverlay>();
        IconBox->AddChild(IconStack);
        Widgets.Icon = WidgetTree->ConstructWidget<UImage>();
        IconStack->AddChildToOverlay(Widgets.Icon);
        Widgets.Glyph = MakeBagText(*WidgetTree, Glyph, 13, false, BagMutedInk);
        auto* GlyphSlot = IconStack->AddChildToOverlay(Widgets.Glyph);
        GlyphSlot->SetHorizontalAlignment(HAlign_Center);
        GlyphSlot->SetVerticalAlignment(VAlign_Center);
        Widgets.Quantity = MakeBagText(*WidgetTree, FText::GetEmpty(), 13, true);
        Widgets.Cell->AddChildToHorizontalBox(Widgets.Quantity)->SetVerticalAlignment(VAlign_Center);
    }
}

void UGirlSaviorExpeditionBagWidget::SetBagView(const FGirlSaviorExpeditionBagView& InView)
{
    const bool bRowsChanged = DisplayedBagView.Rows != InView.Rows;
    const bool bCountersChanged = !(DisplayedBagView.OrdinaryMaterial == InView.OrdinaryMaterial)
        || !(DisplayedBagView.SpecialMaterial == InView.SpecialMaterial)
        || !(DisplayedBagView.ConstructionResources == InView.ConstructionResources)
        || !(DisplayedBagView.MountingAssemblies == InView.MountingAssemblies)
        || DisplayedBagView.IndividualFindCount != InView.IndividualFindCount;
    if (bRowsChanged || bCountersChanged)
    {
        DisplayedBagView = InView;
    }
    if (bRowsChanged)
    {
        RefreshRows();
    }
    if (bCountersChanged)
    {
        RefreshCounters();
    }
}

void UGirlSaviorExpeditionBagWidget::SetBagKeyText(const FText& InBagKeyText)
{
    if (!BagKeyText.EqualTo(InBagKeyText))
    {
        BagKeyText = InBagKeyText;
        if (KeyLabel)
        {
            KeyLabel->SetText(BagKeyText);
        }
    }
}

void UGirlSaviorExpeditionBagWidget::SetBagHeld(bool bHeld)
{
    bBagHeld = bHeld;
    if (BagPanel)
    {
        const auto PanelVisibility = bHeld ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
        if (BagPanel->GetVisibility() != PanelVisibility)
        {
            BagPanel->SetVisibility(PanelVisibility);
        }
    }
}

bool UGirlSaviorExpeditionBagWidget::IsBagPanelVisible() const
{
    return BagPanel && BagPanel->IsVisible() && IsVisible();
}

void UGirlSaviorExpeditionBagWidget::SetCompactLayout(bool bCompact)
{
    if (bCompactLayout != bCompact)
    {
        bCompactLayout = bCompact;
        RefreshRows();
    }
}

void UGirlSaviorExpeditionBagWidget::RefreshRows()
{
    if (!RowColumn)
    {
        return;
    }
    RowColumn->ClearChildren();
    if (DisplayedBagView.Rows.IsEmpty())
    {
        RowColumn->AddChildToVerticalBox(MakeBagText(*WidgetTree, LOCTEXT("EmptyBag", "Сумка пуста"),
            bCompactLayout ? 14 : 16, false, BagMutedInk));
        return;
    }
    for (const auto& Row : DisplayedBagView.Rows)
    {
        AddBagRow(*WidgetTree, *RowColumn, Row, bCompactLayout);
    }
}

void UGirlSaviorExpeditionBagWidget::RefreshCounters()
{
    if (CounterWidgets.IsEmpty())
    {
        return;
    }
    const FGirlSaviorExpeditionBagCounter Finds{
        LOCTEXT("IndividualFinds", "Штучные находки"), nullptr, DisplayedBagView.IndividualFindCount};
    const FGirlSaviorExpeditionBagCounter* Counters[] = {
        &DisplayedBagView.OrdinaryMaterial, &DisplayedBagView.SpecialMaterial,
        &DisplayedBagView.ConstructionResources, &DisplayedBagView.MountingAssemblies, &Finds
    };
    for (int32 Index = 0; Index < CounterWidgets.Num(); ++Index)
    {
        auto& Widgets = CounterWidgets[Index];
        const auto& Counter = *Counters[Index];
        const bool bShow = &Counter != &Finds || Counter.Count > 0;
        Widgets.Cell->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        Widgets.Icon->SetBrushFromTexture(Counter.Icon);
        Widgets.Icon->SetVisibility(Counter.Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        Widgets.Glyph->SetVisibility(Counter.Icon ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
        const FText CountText = FText::AsNumber(Counter.Count);
        Widgets.Quantity->SetText(CountText);
        SetAccessibleLabel(*Widgets.Cell, FText::Format(LOCTEXT("AccessibleCounter", "{0}, {1}"), Counter.Label, CountText));
    }
}

#undef LOCTEXT_NAMESPACE
