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

UTextBlock* MakeText(UWidgetTree& Tree, const FText& Text, int32 Size, bool bBold = false,
    const FLinearColor& Color = BagInk)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>();
    Widget->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
    Widget->SetColorAndOpacity(Color);
    Widget->SetText(Text);
    return Widget;
}

UBorder* MakePanel(UWidgetTree& Tree, FMargin Padding)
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

const FGirlSaviorMaterialRow* FindMaterial(const UDataTable& Table, FName Id)
{
    return !Id.IsNone() && Table.GetRowStruct() == FGirlSaviorMaterialRow::StaticStruct()
        ? Table.FindRow<FGirlSaviorMaterialRow>(Id, TEXT("ExpeditionBag"), false) : nullptr;
}

FName FindSpecialMaterialId(const UDataTable& Table, const FGirlSaviorMaterialRow& OrdinaryMaterial)
{
    FName SpecialId;
    int32 SpecialOrder = MAX_int32;
    for (const FName Id : Table.GetRowNames())
    {
        const auto* Row = FindMaterial(Table, Id);
        if (Row && Row->Group == OrdinaryMaterial.Group && Row->Tier == EGirlSaviorMaterialTier::Special
            && (SpecialId.IsNone() || Row->DisplayOrder < SpecialOrder
                || (Row->DisplayOrder == SpecialOrder && Id.LexicalLess(SpecialId))))
        {
            SpecialId = Id;
            SpecialOrder = Row->DisplayOrder;
        }
    }
    return SpecialId;
}

FGirlSaviorExpeditionBagCounter MakeMaterialCounter(const UDataTable& Table, FName Id,
    const FGirlSaviorRunBagState& Bag, const FText& FallbackLabel)
{
    if (const auto* Material = FindMaterial(Table, Id))
    {
        return {Material->DisplayName, Material->Icon, FMath::Max(0, Bag.MaterialCounts.FindRef(Id))};
    }
    return {FallbackLabel, nullptr, 0};
}

enum class EBagRowCategory : uint8
{
    Ordinary,
    Special,
    Construction,
    OtherMaterials,
    Unique,
    Find
};

struct FSortableBagRow
{
    FGirlSaviorExpeditionBagRow Display;
    EBagRowCategory Category;
    int32 DisplayOrder;
    FName SourceId;
};

EBagRowCategory GetMaterialCategory(FName Id, const FGirlSaviorMaterialRow& Material, FName OrdinaryId, FName SpecialId)
{
    if (Material.Tier == EGirlSaviorMaterialTier::Unique)
    {
        return EBagRowCategory::Unique;
    }
    if (Id == OrdinaryId)
    {
        return EBagRowCategory::Ordinary;
    }
    if (Id == SpecialId)
    {
        return EBagRowCategory::Special;
    }
    return Material.Group == EGirlSaviorMaterialGroup::Construction
        ? EBagRowCategory::Construction : EBagRowCategory::OtherMaterials;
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
        auto* Glyph = MakeText(Tree, Data.bIndividualFind ? LOCTEXT("FindGlyph", "✦") : LOCTEXT("MaterialGlyph", "◇"),
            bCompact ? 13 : 16, false, BagMutedInk);
        Glyph->SetJustification(ETextJustify::Center);
        IconBox->AddChild(Glyph);
    }

    const int32 TextSize = bCompact ? 14 : 16;
    auto* Name = MakeText(Tree, Data.DisplayName, TextSize);
    Name->SetAutoWrapText(true);
    auto* NameSlot = Row->AddChildToHorizontalBox(Name);
    NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    NameSlot->SetVerticalAlignment(VAlign_Center);

    const FText CountText = FText::AsNumber(Data.Count);
    auto* Quantity = MakeText(Tree, CountText, TextSize, true);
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

bool FGirlSaviorExpeditionBagRow::operator==(const FGirlSaviorExpeditionBagRow& Other) const
{
    return DefinitionId == Other.DefinitionId && Count == Other.Count && Icon == Other.Icon
        && bIndividualFind == Other.bIndividualFind && DisplayName.EqualTo(Other.DisplayName)
        && Description.EqualTo(Other.Description);
}

bool FGirlSaviorExpeditionBagCounter::operator==(const FGirlSaviorExpeditionBagCounter& Other) const
{
    return Count == Other.Count && Icon == Other.Icon && Label.EqualTo(Other.Label);
}

FGirlSaviorExpeditionBagView UGirlSaviorExpeditionBagWidget::BuildView(const FGirlSaviorRunBagState& Bag,
    const UDataTable& MaterialTable, const UDataTable* WeaponTable, FName OrdinaryMaterialId)
{
    FGirlSaviorExpeditionBagView View;
    const auto* OrdinaryMaterial = FindMaterial(MaterialTable, OrdinaryMaterialId);
    const FName SpecialMaterialId = OrdinaryMaterial
        ? FindSpecialMaterialId(MaterialTable, *OrdinaryMaterial) : NAME_None;
    View.OrdinaryMaterial = MakeMaterialCounter(MaterialTable, OrdinaryMaterialId, Bag,
        LOCTEXT("OrdinaryMaterials", "Обычные материалы"));
    View.SpecialMaterial = MakeMaterialCounter(MaterialTable, SpecialMaterialId, Bag,
        LOCTEXT("SpecialMaterials", "Особые материалы"));
    View.ConstructionResources.Label = LOCTEXT("ConstructionResources", "Стройматериалы");
    View.MountingAssemblies.Label = LOCTEXT("MountingAssemblies", "Монтажные узлы");

    TArray<FSortableBagRow> SortedRows;
    SortedRows.Reserve(Bag.MaterialCounts.Num() + Bag.IndividualFinds.Num());
    for (const auto& [Id, Count] : Bag.MaterialCounts)
    {
        if (const auto* Material = FindMaterial(MaterialTable, Id); Material && Count > 0)
        {
            SortedRows.Add({{Id, Material->DisplayName, Material->Description, Material->Icon, Count, false},
                GetMaterialCategory(Id, *Material, OrdinaryMaterialId, SpecialMaterialId),
                Material->DisplayOrder, NAME_None});
        }
    }
    const bool bHasWeaponTable = WeaponTable && WeaponTable->GetRowStruct() == FGirlSaviorWeaponRow::StaticStruct();
    for (const auto& Find : Bag.IndividualFinds)
    {
        if (Find.FindKind != EGirlSaviorRunFindKind::Weapon || Find.DefinitionId.IsNone())
        {
            continue;
        }
        const auto* Weapon = bHasWeaponTable
            ? WeaponTable->FindRow<FGirlSaviorWeaponRow>(Find.DefinitionId, TEXT("ExpeditionBag"), false) : nullptr;
        SortedRows.Add({{Find.DefinitionId, Weapon ? Weapon->DisplayName : FText::FromName(Find.DefinitionId),
            Weapon ? Weapon->Description : FText::GetEmpty(), Weapon ? Weapon->Icon.Get() : nullptr, 1, true},
            EBagRowCategory::Find, Weapon ? Weapon->DisplayOrder : MAX_int32, Find.SourceId});
        ++View.IndividualFindCount;
    }
    SortedRows.Sort([](const FSortableBagRow& A, const FSortableBagRow& B)
    {
        if (A.Category != B.Category)
        {
            return A.Category < B.Category;
        }
        if (A.DisplayOrder != B.DisplayOrder)
        {
            return A.DisplayOrder < B.DisplayOrder;
        }
        return A.Display.DefinitionId != B.Display.DefinitionId
            ? A.Display.DefinitionId.LexicalLess(B.Display.DefinitionId) : A.SourceId.LexicalLess(B.SourceId);
    });
    View.Rows.Reserve(SortedRows.Num());
    for (auto& Row : SortedRows)
    {
        View.Rows.Add(MoveTemp(Row.Display));
    }
    return View;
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
        BagPanel = MakePanel(*WidgetTree, FMargin(12.f, 9.f));
        Column->AddChildToVerticalBox(BagPanel)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

        auto* Contents = WidgetTree->ConstructWidget<UVerticalBox>();
        BagPanel->AddChild(Contents);
        Contents->AddChildToVerticalBox(MakeText(*WidgetTree, LOCTEXT("BagTitle", "Сумка"), 18, true))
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
    auto* Panel = MakePanel(*WidgetTree, FMargin(8.f, 5.f));
    Column.AddChildToVerticalBox(Panel);
    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFitX);
    Scale->SetStretchDirection(EStretchDirection::DownOnly);
    Panel->AddChild(Scale);
    auto* Strip = WidgetTree->ConstructWidget<UHorizontalBox>();
    Scale->AddChild(Strip);

    KeyLabel = MakeText(*WidgetTree, BagKeyText, 13, true, BagMutedInk);
    auto* KeySlot = Strip->AddChildToHorizontalBox(KeyLabel);
    KeySlot->SetVerticalAlignment(VAlign_Center);
    KeySlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
    Strip->AddChildToHorizontalBox(MakeText(*WidgetTree, LOCTEXT("BagLabel", "Сумка"), 13, true))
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
        Widgets.Glyph = MakeText(*WidgetTree, Glyph, 13, false, BagMutedInk);
        auto* GlyphSlot = IconStack->AddChildToOverlay(Widgets.Glyph);
        GlyphSlot->SetHorizontalAlignment(HAlign_Center);
        GlyphSlot->SetVerticalAlignment(VAlign_Center);
        Widgets.Quantity = MakeText(*WidgetTree, FText::GetEmpty(), 13, true);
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
        RowColumn->AddChildToVerticalBox(MakeText(*WidgetTree, LOCTEXT("EmptyBag", "Сумка пуста"),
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
