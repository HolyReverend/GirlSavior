#include "Encounters/GirlSaviorLootFeedWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Styling/CoreStyle.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Widgets/SWidget.h"

#define LOCTEXT_NAMESPACE "GirlSaviorLootFeed"

namespace
{
constexpr int32 MaxLiveEntries = 5;
constexpr double RowLifetimeGameSeconds = 3.0;
constexpr float DescriptorWidth = 200.f;
const FLinearColor LootFeedPanelColor(0.032f, 0.037f, 0.047f, 0.94f);
const FLinearColor LootFeedTextColor(0.91f, 0.92f, 0.94f);
const FLinearColor QuantityColor(0.96f, 0.78f, 0.51f);

UTextBlock* MakeText(UWidgetTree& Tree, const FText& Value, const FLinearColor& Color, bool bBold = false)
{
    auto* Text = Tree.ConstructWidget<UTextBlock>();
    Text->SetText(Value);
    Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", 14));
    Text->SetColorAndOpacity(Color);
    return Text;
}

UBorder* MakeRow(UWidgetTree& Tree, const FGirlSaviorLootFeedEntry& Entry)
{
    auto* Panel = Tree.ConstructWidget<UBorder>();
    Panel->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
    Panel->SetBrushColor(LootFeedPanelColor);
    Panel->SetPadding(FMargin(10, 5));
    auto* Row = Tree.ConstructWidget<UHorizontalBox>();
    Panel->AddChild(Row);

    auto* IconBox = Tree.ConstructWidget<USizeBox>();
    IconBox->SetWidthOverride(22.f);
    IconBox->SetHeightOverride(22.f);
    if (Entry.Icon)
    {
        auto* Icon = Tree.ConstructWidget<UImage>();
        Icon->SetBrushFromTexture(Entry.Icon.Get());
        IconBox->AddChild(Icon);
    }
    else
    {
        auto* Tile = Tree.ConstructWidget<USizeBox>();
        Tile->SetWidthOverride(8.f);
        Tile->SetHeightOverride(8.f);
        auto* Fill = Tree.ConstructWidget<UBorder>();
        Fill->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
        Fill->SetBrushColor(LootFeedTextColor);
        Tile->AddChild(Fill);
        auto* TileSlot = CastChecked<USizeBoxSlot>(IconBox->AddChild(Tile));
        TileSlot->SetHorizontalAlignment(HAlign_Center);
        TileSlot->SetVerticalAlignment(VAlign_Center);
    }
    auto* IconSlot = Row->AddChildToHorizontalBox(IconBox);
    IconSlot->SetVerticalAlignment(VAlign_Center);
    IconSlot->SetPadding(FMargin(0, 0, 8, 0));

    const FText Caption = Entry.bObjective
        ? FText::Format(LOCTEXT("ObjectiveCaption", "{0} · {1}"),
            Entry.DisplayName, UGirlSaviorLootFeedWidget::GetObjectiveLabel())
        : Entry.DisplayName;
    auto* Description = MakeText(Tree, Caption, LootFeedTextColor);
    Description->SetWrapTextAt(DescriptorWidth);
    auto* DescriptionSlot = Row->AddChildToHorizontalBox(Description);
    DescriptionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    DescriptionSlot->SetVerticalAlignment(VAlign_Center);
    DescriptionSlot->SetPadding(FMargin(0, 0, 8, 0));

    const FText Quantity = UGirlSaviorLootFeedWidget::FormatQuantity(Entry.Quantity);
    auto* QuantitySlot = Row->AddChildToHorizontalBox(MakeText(Tree, Quantity, QuantityColor, true));
    QuantitySlot->SetVerticalAlignment(VAlign_Center);
#if WITH_ACCESSIBILITY
    const auto SlateRow = Panel->TakeWidget();
    SlateRow->SetAccessibleBehavior(EAccessibleBehavior::Custom,
        FText::Format(LOCTEXT("AccessibleRow", "{0}, {1}"), Caption, Quantity));
    SlateRow->SetCanChildrenBeAccessible(false);
#endif
    return Panel;
}
}

FText UGirlSaviorLootFeedWidget::FormatQuantity(int32 Quantity)
{
    return FText::Format(LOCTEXT("Quantity", "+{0}"), FText::AsNumber(Quantity));
}

FText UGirlSaviorLootFeedWidget::GetObjectiveLabel()
{
    return LOCTEXT("Objective", "За цель");
}

TSharedRef<SWidget> UGirlSaviorLootFeedWidget::RebuildWidget()
{
    if (WidgetTree && !RowColumn)
    {
        SetIsFocusable(false);
        RowColumn = WidgetTree->ConstructWidget<UVerticalBox>();
        WidgetTree->RootWidget = RowColumn;
        RefreshRows();
    }
    return Super::RebuildWidget();
}

void UGirlSaviorLootFeedWidget::AddCommit(const FGirlSaviorLootCommit& Commit,
    const UDataTable& MaterialTable, const UDataTable* WeaponTable)
{
    const int32 NumExpired = Entries.RemoveAll([&](const FGirlSaviorLootFeedEntry& Entry)
    {
        return Entry.ExpiresAtGameSeconds <= Commit.GameTimeSeconds;
    });
    const double ExpiresAt = Commit.GameTimeSeconds + RowLifetimeGameSeconds;
    const bool bObjective = Commit.SourceKind == EGirlSaviorLootSourceKind::Objective;
    bool bRowsChanged = NumExpired > 0;
    const auto InsertEntry = [&](const FText& DisplayName, UTexture2D* Icon, int32 Quantity)
    {
        if (Entries.Num() == MaxLiveEntries)
        {
            Entries.Pop(EAllowShrinking::No);
        }
        // Array position preserves insertion order when several entries have the same timestamp.
        Entries.Insert({DisplayName, Icon, Quantity, ExpiresAt, bObjective}, 0);
        bRowsChanged = true;
    };

    if (MaterialTable.GetRowStruct() == FGirlSaviorMaterialRow::StaticStruct())
    {
        for (const auto& Award : Commit.MaterialAwards)
        {
            const auto* Material = MaterialTable.FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("LootFeed"), false);
            if (Material && Award.Count > 0)
            {
                InsertEntry(Material->ShortName, Material->Icon.Get(), Award.Count);
            }
        }
    }
    const bool bHasWeaponTable = WeaponTable && WeaponTable->GetRowStruct() == FGirlSaviorWeaponRow::StaticStruct();
    for (const auto& Find : Commit.IndividualFinds)
    {
        if (Find.FindKind == EGirlSaviorRunFindKind::RegionMap && !Find.DefinitionId.IsNone())
        {
            InsertEntry(NSLOCTEXT("GirlSaviorExpeditionBag", "RegionMap", "Карта региона"), nullptr, 1);
        }
        else if (Find.FindKind == EGirlSaviorRunFindKind::RequestItem && Find.DefinitionId == GirlSavior::ExpeditionRequests::LioraCopperRingId)
        {
            InsertEntry(NSLOCTEXT("GirlSaviorExpeditionBag", "LioraCopperRing", "Медное кольцо Лиоры"), nullptr, 1);
        }
        else if (Find.FindKind == EGirlSaviorRunFindKind::Weapon && !Find.DefinitionId.IsNone())
        {
            const auto* Weapon = bHasWeaponTable
                ? WeaponTable->FindRow<FGirlSaviorWeaponRow>(Find.DefinitionId, TEXT("LootFeed"), false) : nullptr;
            InsertEntry(Weapon ? Weapon->DisplayName : FText::FromName(Find.DefinitionId),
                Weapon ? Weapon->Icon.Get() : nullptr, 1);
        }
    }
    if (bRowsChanged)
    {
        RefreshRows();
    }
}

void UGirlSaviorLootFeedWidget::RemoveExpired(double NowGameSeconds)
{
    if (Entries.RemoveAll([NowGameSeconds](const FGirlSaviorLootFeedEntry& Entry)
    {
        return Entry.ExpiresAtGameSeconds <= NowGameSeconds;
    }) > 0)
    {
        RefreshRows();
    }
}

void UGirlSaviorLootFeedWidget::ResetFeed()
{
    Entries.Reset();
    RefreshRows();
}

void UGirlSaviorLootFeedWidget::RefreshRows()
{
    if (RowColumn)
    {
        RowColumn->ClearChildren();
        for (const auto& Entry : Entries)
        {
            RowColumn->AddChildToVerticalBox(MakeRow(*WidgetTree, Entry))->SetPadding(FMargin(0, 5, 0, 0));
        }
    }
    SetVisibility(Entries.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

#undef LOCTEXT_NAMESPACE
