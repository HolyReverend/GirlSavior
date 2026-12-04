#include "Progression/GirlSaviorProgressionRules.h"

#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorProgressionRules"

namespace
{
bool HasValidPurchaseCost(TConstArrayView<FGirlSaviorMaterialAward> Cost)
{
    TSet<FName> MaterialIds;
    if (Cost.IsEmpty() || Cost.Num() > 3)
    {
        return false;
    }
    for (const auto& Item : Cost)
    {
        if (Item.MaterialId.IsNone() || Item.Count <= 0 || MaterialIds.Contains(Item.MaterialId))
        {
            return false;
        }
        MaterialIds.Add(Item.MaterialId);
    }
    return true;
}
}

bool GirlSavior::Progression::IsPilotPurchase(EGirlSaviorProgressionUpgrade Upgrade, FName WeaponId)
{
    return (Upgrade == EGirlSaviorProgressionUpgrade::MaximumHealth && WeaponId.IsNone())
        || (Upgrade == EGirlSaviorProgressionUpgrade::WeaponDamage && WeaponId == GirlSavior::Weapons::GetStarterWeaponId());
}

bool GirlSavior::Progression::ArePurchaseCostsEqual(
    TConstArrayView<FGirlSaviorMaterialAward> Left, TConstArrayView<FGirlSaviorMaterialAward> Right)
{
    if (Left.Num() != Right.Num())
    {
        return false;
    }
    for (const auto& Item : Left)
    {
        if (!Right.Contains(Item))
        {
            return false;
        }
    }
    return true;
}

bool FGirlSaviorProgressionPurchaseRequest::IsValid() const
{
    return CampaignId.IsValid() && OperationId.IsValid() && ExpectedPriorRank == 0
        && GirlSavior::Progression::IsPilotPurchase(Upgrade, WeaponId) && HasValidPurchaseCost(ShownCost);
}

bool FGirlSaviorProgressionPurchaseRequest::HasSameIntent(const FGirlSaviorProgressionPurchaseRequest& Other) const
{
    return CampaignId == Other.CampaignId && OperationId == Other.OperationId && Upgrade == Other.Upgrade
        && WeaponId == Other.WeaponId && ExpectedPriorRank == Other.ExpectedPriorRank
        && GirlSavior::Progression::ArePurchaseCostsEqual(ShownCost, Other.ShownCost);
}

const FGirlSaviorProgressionOffer* UGirlSaviorProgressionRules::FindPurchaseOffer(
    EGirlSaviorProgressionUpgrade Upgrade, FName WeaponId) const
{
    return PurchaseOffers.FindByPredicate([Upgrade, WeaponId](const FGirlSaviorProgressionOffer& Offer)
    {
        return Offer.Upgrade == Upgrade && Offer.WeaponId == WeaponId;
    });
}

bool UGirlSaviorProgressionRules::ValidatePurchaseCatalog(FText& OutError) const
{
    if (!ExperienceRules.IsValid() || !IsValid(PurchaseMaterialTable)
        || PurchaseMaterialTable->GetRowStruct() != FGirlSaviorMaterialRow::StaticStruct()
        || PurchaseOffers.Num() != GirlSavior::Progression::MaximumPilotPurchaseReceipts
        || !FindPurchaseOffer(EGirlSaviorProgressionUpgrade::MaximumHealth, NAME_None)
        || !FindPurchaseOffer(EGirlSaviorProgressionUpgrade::WeaponDamage, GirlSavior::Weapons::GetStarterWeaponId()))
    {
        OutError = LOCTEXT("MissingOffers", "Для покупок нужны правила опыта, таблица материалов и два предложения первого ранга.");
        return false;
    }
    for (const auto& Offer : PurchaseOffers)
    {
        if (Offer.RequiredHeroLevel != ExperienceRules.RankUnlockLevels[0] || !FMath::IsFinite(Offer.EffectMultiplier)
            || Offer.EffectMultiplier <= 1.f || !HasValidPurchaseCost(Offer.Cost))
        {
            OutError = LOCTEXT("InvalidOffer", "Проверьте уровень открытия, прибавку и цену улучшения.");
            return false;
        }
        const auto ExpectedGroup = Offer.Upgrade == EGirlSaviorProgressionUpgrade::MaximumHealth
            ? EGirlSaviorMaterialGroup::Training : EGirlSaviorMaterialGroup::Weapon;
        for (const auto& Item : Offer.Cost)
        {
            const auto* Material = PurchaseMaterialTable->FindRow<FGirlSaviorMaterialRow>(Item.MaterialId, TEXT("ProgressionPurchase"), false);
            if (!Material || Material->Group != ExpectedGroup || Material->DisplayName.IsEmptyOrWhitespace() || !IsValid(Material->Icon))
            {
                OutError = LOCTEXT("InvalidMaterial", "Цена улучшения содержит недоступный материал или материал из другой группы.");
                return false;
            }
        }
    }
    OutError = FText::GetEmpty();
    return true;
}

bool FGirlSaviorExperienceRules::IsValid() const
{
    return ExperiencePerLevel > 0 && MaximumLevel >= 4
        && ExperiencePerEnemy > 0 && ExperiencePerObjective > 0
        && RankUnlockLevels.Num() == 3 && RankUnlockLevels[0] > 1
        && RankUnlockLevels[1] > RankUnlockLevels[0] && RankUnlockLevels[2] > RankUnlockLevels[1]
        && RankUnlockLevels[2] <= MaximumLevel;
}

FGirlSaviorHeroLevelView FGirlSaviorExperienceRules::ProjectHeroLevel(int64 TotalExperience) const
{
    check(IsValid() && TotalExperience >= 0);
    const int64 EarnedLevels = TotalExperience / ExperiencePerLevel;
    if (EarnedLevels >= MaximumLevel - 1)
    {
        return {MaximumLevel, 0, 0, true};
    }
    return {static_cast<int32>(EarnedLevels) + 1, TotalExperience % ExperiencePerLevel, ExperiencePerLevel, false};
}

int32 FGirlSaviorExperienceRules::GetLastUnlockedRank(int32 BeforeLevel, int32 AfterLevel) const
{
    for (int32 RankIndex = RankUnlockLevels.Num() - 1; RankIndex >= 0; --RankIndex)
    {
        const int32 UnlockLevel = RankUnlockLevels[RankIndex];
        if (BeforeLevel < UnlockLevel && AfterLevel >= UnlockLevel)
        {
            return RankIndex + 1;
        }
    }
    return 0;
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorProgressionRules::IsDataValid(FDataValidationContext& Context) const
{
    FText Error;
    if (ValidatePurchaseCatalog(Error))
    {
        return EDataValidationResult::Valid;
    }
    Context.AddError(Error);
    return EDataValidationResult::Invalid;
}
#endif

#undef LOCTEXT_NAMESPACE
