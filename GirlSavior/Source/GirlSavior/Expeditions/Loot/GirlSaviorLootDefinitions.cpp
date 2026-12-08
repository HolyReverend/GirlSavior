#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"

#include "Engine/Texture2D.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorLootDefinitions"

bool UGirlSaviorCombatLootProfile::ValidateProfile(FText& OutError) const
{
    const auto Reject = [this, &OutError](const FText& Reason)
    {
        OutError = FText::Format(LOCTEXT("InvalidProfile", "Профиль боевой добычи {0}: {1}"),
            FText::FromString(GetName()), Reason);
        return false;
    };

    if (!IsValid(MaterialTable) || MaterialTable->GetRowStruct() != FGirlSaviorMaterialRow::StaticStruct())
    {
        return Reject(LOCTEXT("InvalidTable", "нужна таблица материалов вылазки."));
    }
    TSet<int32> DisplayOrders;
    for (const auto& Entry : MaterialTable->GetRowMap())
    {
        const auto* Row = reinterpret_cast<const FGirlSaviorMaterialRow*>(Entry.Value);
        if (Entry.Key.IsNone() || !Row || Row->DisplayName.IsEmptyOrWhitespace() || Row->ShortName.IsEmptyOrWhitespace()
            || Row->Description.IsEmptyOrWhitespace() || !IsValid(Row->Icon) || Row->DisplayOrder < 1
            || DisplayOrders.Contains(Row->DisplayOrder) || Row->Group > EGirlSaviorMaterialGroup::Construction
            || Row->Tier > EGirlSaviorMaterialTier::Unique)
        {
            return Reject(FText::Format(LOCTEXT("InvalidRow", "проверьте данные и порядок показа материала {0}."),
                FText::FromName(Entry.Key)));
        }
        DisplayOrders.Add(Row->DisplayOrder);
    }

    const auto* Material = OrdinaryMaterialId.IsNone() ? nullptr : MaterialTable->FindRow<FGirlSaviorMaterialRow>(
        OrdinaryMaterialId, TEXT("CombatLootProfile"), false);
    if (!Material || Material->Tier != EGirlSaviorMaterialTier::Ordinary || OrdinaryUnitsPerRoom < 1)
    {
        return Reject(LOCTEXT("InvalidAward", "выберите обычный материал и положительный лимит на комнату."));
    }

    switch (CountingMode)
    {
    case EGirlSaviorCombatLootCountingMode::TotalKills:
        if (TotalKillsPerAward < 1)
        {
            return Reject(LOCTEXT("InvalidTotalCadence", "задайте положительное число убийств на награду."));
        }
        break;
    case EGirlSaviorCombatLootCountingMode::PerRole:
        if (KillsPerAwardByRole.Num() != 3 || KillsPerAwardByRole.FindRef(EGirlSaviorEnemyRole::Pursuer) < 1
            || KillsPerAwardByRole.FindRef(EGirlSaviorEnemyRole::Shooter) < 1
            || KillsPerAwardByRole.FindRef(EGirlSaviorEnemyRole::Charger) < 1)
        {
            return Reject(LOCTEXT("InvalidRoleCadence", "задайте положительное число убийств для каждой рядовой роли."));
        }
        break;
    default:
        return Reject(LOCTEXT("InvalidCountingMode", "выберите поддерживаемый способ подсчёта убийств."));
    }

    OutError = FText::GetEmpty();
    return true;
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorCombatLootProfile::IsDataValid(FDataValidationContext& Context) const
{
    FText Error;
    if (!ValidateProfile(Error))
    {
        Context.AddError(Error);
        return EDataValidationResult::Invalid;
    }
    return EDataValidationResult::Valid;
}
#endif

bool GirlSavior::Loot::TryAccumulateMaterialAward(TArray<FGirlSaviorMaterialAward>& Awards, FGirlSaviorMaterialAward Award)
{
    if (Award.MaterialId.IsNone() || Award.Count < 1)
    {
        return false;
    }
    auto* Existing = Awards.FindByPredicate([Award](const auto& Entry) { return Entry.MaterialId == Award.MaterialId; });
    if (!Existing)
    {
        Awards.Add(Award);
        return true;
    }
    if (Existing->Count > MAX_int32 - Award.Count)
    {
        return false;
    }
    Existing->Count += Award.Count;
    return true;
}

bool UGirlSaviorLootCacheDefinition::TryValidateAwards(const UDataTable& MaterialTable,
    TArray<FGirlSaviorMaterialAward>& OutFixedAwards, FText& OutError, bool bIncludeSupplementalAwards) const
{
    const auto Reject = [this, &OutError](const FText& Reason)
    {
        OutError = FText::Format(LOCTEXT("InvalidCache", "Сундук {0}: {1}"), FText::FromString(GetName()), Reason);
        return false;
    };
    if (DisplayName.IsEmptyOrWhitespace() || (FixedAwards.IsEmpty() && RandomMaterialPool.IsEmpty()))
    {
        return Reject(LOCTEXT("MissingCacheContent", "задайте название и содержимое."));
    }

    TArray<FGirlSaviorMaterialAward> Normalized;
    for (const auto& Award : FixedAwards)
    {
        if (!MaterialTable.FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("LootCache"), false)
            || !GirlSavior::Loot::TryAccumulateMaterialAward(Normalized, Award))
        {
            return Reject(LOCTEXT("InvalidFixedAwards", "проверьте ключи и количество постоянных материалов."));
        }
    }
    if (bIncludeSupplementalAwards)
    {
        for (const auto& Award : SupplementalAwards)
        {
            if (!MaterialTable.FindRow<FGirlSaviorMaterialRow>(Award.MaterialId, TEXT("LootCache"), false)
                || !GirlSavior::Loot::TryAccumulateMaterialAward(Normalized, Award))
            {
                return Reject(LOCTEXT("InvalidSupplementalAwards", "проверьте ключи и количество дополнительных материалов."));
            }
        }
    }

    TSet<FName> SeenPoolIds;
    for (const FName MaterialId : RandomMaterialPool)
    {
        const auto* Material = MaterialTable.FindRow<FGirlSaviorMaterialRow>(MaterialId, TEXT("LootCache"), false);
        TArray<FGirlSaviorMaterialAward> Candidate = Normalized;
        if (!Material || Material->Tier != EGirlSaviorMaterialTier::Unique || SeenPoolIds.Contains(MaterialId)
            || !GirlSavior::Loot::TryAccumulateMaterialAward(Candidate, {MaterialId, 1}))
        {
            return Reject(LOCTEXT("InvalidRandomPool", "случайный набор должен содержать разные уникальные материалы."));
        }
        SeenPoolIds.Add(MaterialId);
    }

    OutFixedAwards = MoveTemp(Normalized);
    OutError = FText::GetEmpty();
    return true;
}

#undef LOCTEXT_NAMESPACE
