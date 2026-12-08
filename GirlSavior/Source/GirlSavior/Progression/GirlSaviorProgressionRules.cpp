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

bool GirlSavior::Progression::IsSupportPurchase(EGirlSaviorProgressionUpgrade Upgrade)
{
    return Upgrade == EGirlSaviorProgressionUpgrade::LioraChainLightning
        || Upgrade == EGirlSaviorProgressionUpgrade::LioraStaticTrace;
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
    using namespace GirlSavior::Progression;
    const bool bPilot = ExpectedPriorRank == 0 && IsPilotPurchase(Upgrade, WeaponId);
    const bool bSupport = IsSupportPurchase(Upgrade) && WeaponId.IsNone()
        && ExpectedPriorRank >= 0 && ExpectedPriorRank < MaximumSupportRank;
    return CampaignId.IsValid() && OperationId.IsValid() && (bPilot || bSupport) && HasValidPurchaseCost(ShownCost);
}

bool FGirlSaviorProgressionPurchaseRequest::HasSameIntent(const FGirlSaviorProgressionPurchaseRequest& Other) const
{
    return CampaignId == Other.CampaignId && OperationId == Other.OperationId && Upgrade == Other.Upgrade
        && WeaponId == Other.WeaponId && ExpectedPriorRank == Other.ExpectedPriorRank
        && GirlSavior::Progression::ArePurchaseCostsEqual(ShownCost, Other.ShownCost);
}

const FGirlSaviorProgressionOffer* UGirlSaviorProgressionRules::FindPurchaseOffer(
    EGirlSaviorProgressionUpgrade Upgrade, FName WeaponId, int32 PriorRank) const
{
    return PurchaseOffers.FindByPredicate([Upgrade, WeaponId, PriorRank](const FGirlSaviorProgressionOffer& Offer)
    {
        return Offer.Upgrade == Upgrade && Offer.WeaponId == WeaponId && Offer.PriorRank == PriorRank;
    });
}

bool UGirlSaviorProgressionRules::ValidatePurchaseCatalog(FText& OutError) const
{
    using namespace GirlSavior::Progression;
    const bool bHasSupportOffers = PurchaseOffers.Num() == MaximumPurchaseReceipts;
    if (!ExperienceRules.IsValid() || !IsValid(PurchaseMaterialTable)
        || PurchaseMaterialTable->GetRowStruct() != FGirlSaviorMaterialRow::StaticStruct()
        || (!bHasSupportOffers && PurchaseOffers.Num() != MaximumPilotPurchaseReceipts)
        || !FindPurchaseOffer(EGirlSaviorProgressionUpgrade::MaximumHealth, NAME_None)
        || !FindPurchaseOffer(EGirlSaviorProgressionUpgrade::WeaponDamage, GirlSavior::Weapons::GetStarterWeaponId()))
    {
        OutError = LOCTEXT("MissingOffers", "Для покупок нужны правила опыта, таблица материалов и два предложения первого ранга.");
        return false;
    }
    if (bHasSupportOffers)
    {
        for (const auto Track : {EGirlSaviorProgressionUpgrade::LioraChainLightning, EGirlSaviorProgressionUpgrade::LioraStaticTrace})
        {
            for (int32 PriorRank = 0; PriorRank < MaximumSupportRank; ++PriorRank)
            {
                if (!FindPurchaseOffer(Track, NAME_None, PriorRank))
                {
                    OutError = LOCTEXT("MissingSupportOffer", "Для каждой способности Лиоры нужны предложения всех трёх рангов.");
                    return false;
                }
            }
        }
    }
    for (const auto& Offer : PurchaseOffers)
    {
        const bool bSupport = IsSupportPurchase(Offer.Upgrade);
        if (!ExperienceRules.RankUnlockLevels.IsValidIndex(Offer.PriorRank)
            || Offer.RequiredHeroLevel != ExperienceRules.RankUnlockLevels[Offer.PriorRank]
            || !FMath::IsFinite(Offer.EffectMultiplier)
            || (!bSupport && Offer.EffectMultiplier <= 1.f) || !HasValidPurchaseCost(Offer.Cost))
        {
            OutError = LOCTEXT("InvalidOffer", "Проверьте уровень открытия, прибавку и цену улучшения.");
            return false;
        }
        const auto ExpectedGroup = Offer.Upgrade == EGirlSaviorProgressionUpgrade::MaximumHealth
            ? EGirlSaviorMaterialGroup::Training
            : bSupport ? EGirlSaviorMaterialGroup::Support : EGirlSaviorMaterialGroup::Weapon;
        if (bSupport)
        {
            const FName UniqueMaterial = Offer.Upgrade == EGirlSaviorProgressionUpgrade::LioraChainLightning
                ? FName(TEXT("StormVein")) : FName(TEXT("SparkAmber"));
            const int32 PrismCount = Offer.PriorRank * 2;
            if (!Offer.Cost.Contains(FGirlSaviorMaterialAward{TEXT("EchoThread"), 8 + PrismCount})
                || !Offer.Cost.Contains(FGirlSaviorMaterialAward{UniqueMaterial, 1})
                || (PrismCount == 0 ? Offer.Cost.Num() != 2
                    : !Offer.Cost.Contains(FGirlSaviorMaterialAward{TEXT("ResonancePrism"), PrismCount})))
            {
                OutError = LOCTEXT("InvalidSupportCost", "Проверьте нити, призмы и уникальный ресурс способности.");
                return false;
            }
        }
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
