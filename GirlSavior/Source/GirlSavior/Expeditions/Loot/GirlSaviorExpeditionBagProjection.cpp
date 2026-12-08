#include "Expeditions/Loot/GirlSaviorExpeditionBagProjection.h"

#include "Engine/DataTable.h"
#include "Progression/GirlSaviorExpeditionSettlementTypes.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionBag"

namespace
{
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
    const FGirlSaviorRunFind* Find = nullptr;
    bool bVisibleInBag = true;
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

TArray<FSortableBagRow> BuildOrderedRows(const FGirlSaviorRunBagState& Bag, const UDataTable* MaterialTable,
    const UDataTable* WeaponTable, FName OrdinaryMaterialId, FName SpecialMaterialId)
{
    TArray<FSortableBagRow> SortedRows;
    SortedRows.Reserve(Bag.MaterialCounts.Num() + Bag.IndividualFinds.Num());
    for (const auto& [Id, Count] : Bag.MaterialCounts)
    {
        const auto* Material = MaterialTable ? FindMaterial(*MaterialTable, Id) : nullptr;
        if (Material)
        {
            SortedRows.Add({{Id, Material->DisplayName, Material->Description, Material->Icon, Count, false},
                GetMaterialCategory(Id, *Material, OrdinaryMaterialId, SpecialMaterialId),
                Material->DisplayOrder, nullptr, Count > 0});
        }
        else
        {
            SortedRows.Add({{Id, FText::FromName(Id), {}, nullptr, Count, false},
                EBagRowCategory::OtherMaterials, MAX_int32, nullptr, false});
        }
    }
    const bool bHasWeaponTable = WeaponTable && WeaponTable->GetRowStruct() == FGirlSaviorWeaponRow::StaticStruct();
    for (const auto& Find : Bag.IndividualFinds)
    {
        if (Find.FindKind == EGirlSaviorRunFindKind::RegionMap && !Find.DefinitionId.IsNone())
        {
            SortedRows.Add({{Find.DefinitionId, NSLOCTEXT("GirlSaviorExpeditionBag", "RegionMap", "Карта региона"),
                {}, nullptr, 1, true, Find.FindInstanceId}, EBagRowCategory::Find, MAX_int32, &Find, true});
            continue;
        }
        if (Find.FindKind == EGirlSaviorRunFindKind::RequestItem && Find.DefinitionId == GirlSavior::ExpeditionRequests::LioraCopperRingId)
        {
            SortedRows.Add({{Find.DefinitionId, NSLOCTEXT("GirlSaviorExpeditionBag", "LioraCopperRing", "Медное кольцо Лиоры"),
                {}, nullptr, 1, true, Find.FindInstanceId}, EBagRowCategory::Find, MAX_int32, &Find, true});
            continue;
        }
        const bool bWeaponFind = Find.FindKind == EGirlSaviorRunFindKind::Weapon && !Find.DefinitionId.IsNone();
        const auto* Weapon = bWeaponFind && bHasWeaponTable
            ? WeaponTable->FindRow<FGirlSaviorWeaponRow>(Find.DefinitionId, TEXT("ExpeditionBag"), false) : nullptr;
        SortedRows.Add({{Find.DefinitionId, Weapon ? Weapon->DisplayName : FText::FromName(Find.DefinitionId),
            Weapon ? Weapon->Description : FText::GetEmpty(), Weapon ? Weapon->Icon.Get() : nullptr, 1, true, Find.FindInstanceId},
            EBagRowCategory::Find, Weapon ? Weapon->DisplayOrder : MAX_int32, &Find, bWeaponFind});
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
        if (A.Display.DefinitionId != B.Display.DefinitionId)
        {
            return A.Display.DefinitionId.LexicalLess(B.Display.DefinitionId);
        }
        return A.Find && B.Find && A.Find->SourceId.LexicalLess(B.Find->SourceId);
    });
    return SortedRows;
}

}

bool FGirlSaviorExpeditionBagRow::operator==(const FGirlSaviorExpeditionBagRow& Other) const
{
    return DefinitionId == Other.DefinitionId && Count == Other.Count && Icon == Other.Icon
        && FindInstanceId == Other.FindInstanceId && bIndividualFind == Other.bIndividualFind && DisplayName.EqualTo(Other.DisplayName)
        && Description.EqualTo(Other.Description);
}

bool FGirlSaviorExpeditionBagCounter::operator==(const FGirlSaviorExpeditionBagCounter& Other) const
{
    return Count == Other.Count && Icon == Other.Icon && Label.EqualTo(Other.Label);
}

TArray<FGirlSaviorExpeditionSettlementBagRow> GirlSavior::ExpeditionBag::CaptureSettlementRows(
    const FGirlSaviorRunBagState& Bag, const UDataTable* MaterialTable, const UDataTable* WeaponTable, FName OrdinaryMaterialId)
{
    const auto* OrdinaryMaterial = MaterialTable ? FindMaterial(*MaterialTable, OrdinaryMaterialId) : nullptr;
    const FName SpecialMaterialId = OrdinaryMaterial ? FindSpecialMaterialId(*MaterialTable, *OrdinaryMaterial) : NAME_None;
    const auto OrderedRows = BuildOrderedRows(Bag, MaterialTable, WeaponTable, OrdinaryMaterialId, SpecialMaterialId);
    TArray<FGirlSaviorExpeditionSettlementBagRow> SettlementRows;
    SettlementRows.Reserve(OrderedRows.Num());
    for (const auto& Entry : OrderedRows)
    {
        auto& Row = SettlementRows.AddDefaulted_GetRef();
        Row.DisplayName = Entry.Display.DisplayName;
        if (Entry.Find)
        {
            Row.Find = *Entry.Find;
        }
        else
        {
            Row.MaterialId = Entry.Display.DefinitionId;
            Row.OriginalCount = Entry.Display.Count;
        }
    }
    return SettlementRows;
}

FGirlSaviorExpeditionBagView GirlSavior::ExpeditionBag::BuildView(const FGirlSaviorRunBagState& Bag,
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
    View.ConstructionResources = MakeMaterialCounter(MaterialTable, TEXT("BuildingMaterials"), Bag,
        LOCTEXT("ConstructionResources", "Стройматериалы"));
    View.MountingAssemblies = MakeMaterialCounter(MaterialTable, TEXT("MountingAssembly"), Bag,
        LOCTEXT("MountingAssemblies", "Монтажные узлы"));

    auto SortedRows = BuildOrderedRows(Bag, &MaterialTable, WeaponTable, OrdinaryMaterialId, SpecialMaterialId);
    View.Rows.Reserve(SortedRows.Num());
    for (auto& Row : SortedRows)
    {
        if (Row.bVisibleInBag)
        {
            View.IndividualFindCount += Row.Find ? 1 : 0;
            View.Rows.Add(MoveTemp(Row.Display));
        }
    }
    return View;
}

#undef LOCTEXT_NAMESPACE
