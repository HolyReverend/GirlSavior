#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"

#include "Engine/Texture2D.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionUpgradeCatalog"

bool GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(FName Id)
{
    if (Id.IsNone())
    {
        return false;
    }
    for (const TCHAR Character : Id.ToString())
    {
        const bool bLetter = (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z');
        const bool bDigit = Character >= '0' && Character <= '9';
        if (!bLetter && !bDigit && Character != '.' && Character != '_' && Character != '-')
        {
            return false;
        }
    }
    return true;
}

int32 FGirlSaviorUpgradeRarityWeights::GetWeight(EGirlSaviorUpgradeRarity Rarity) const
{
    switch (Rarity)
    {
    case EGirlSaviorUpgradeRarity::Bronze: return Bronze;
    case EGirlSaviorUpgradeRarity::Silver: return Silver;
    case EGirlSaviorUpgradeRarity::Gold: return Gold;
    }
    return 0;
}

namespace
{
bool HasValidRarityWeights(const FGirlSaviorUpgradeRarityWeights& Weights)
{
    const int64 TotalWeight = static_cast<int64>(Weights.Bronze) + Weights.Silver + Weights.Gold;
    return Weights.Bronze >= 0 && Weights.Silver >= 0 && Weights.Gold >= 0
        && TotalWeight > 0 && TotalWeight <= MAX_int32;
}

bool HasValidUpgradeEffect(const FGirlSaviorExpeditionUpgradeCardDefinition& Card)
{
    const bool bGeneralCard = Card.RequiredHeroineId.IsNone() && Card.RequiredAbilityEffectKey.IsNone();
    if (!FMath::IsFinite(Card.Magnitude))
    {
        return false;
    }
    switch (Card.Effect)
    {
    case EGirlSaviorUpgradeEffect::WalkSpeedBonus:
    case EGirlSaviorUpgradeEffect::MaxHealthBonus:
        return bGeneralCard && Card.Magnitude > 0.0;
    case EGirlSaviorUpgradeEffect::PhysicalResistanceBonus:
        return bGeneralCard && Card.Magnitude > 0.0 && Card.Magnitude <= 1.0;
    case EGirlSaviorUpgradeEffect::TorchRadiusMultiplier:
        return bGeneralCard && Card.Magnitude > 1.0;
    case EGirlSaviorUpgradeEffect::ChainLightningDamageMultiplier:
        return Card.RequiredHeroineId == FName(TEXT("Liora"))
            && Card.RequiredAbilityEffectKey == FName(TEXT("ChainLightning")) && Card.Magnitude > 1.0;
    }
    return false;
}
}

bool UGirlSaviorExpeditionUpgradeCatalog::ValidateCatalog(FText& OutError) const
{
    if (Revision < 1 || !HasValidRarityWeights(CampfireWeights))
    {
        OutError = LOCTEXT("InvalidWeightsOrRevision", "Проверьте редакцию каталога и веса редкостей костра.");
        return false;
    }
    if (EliteDropChanceBasisPoints < 0 || EliteDropChanceBasisPoints > MaxEliteDropChanceBasisPoints
        || !HasValidRarityWeights(EliteWeights))
    {
        OutError = LOCTEXT("InvalidEliteTuning", "Проверьте шанс и веса редкостей награды за элитного врага.");
        return false;
    }

    TSet<FName> CardIds;
    int32 CampfireGeneralCardCount = 0;
    int32 EliteGeneralCardCount = 0;
    for (const auto& Card : Cards)
    {
        if (!GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(Card.CardId) || CardIds.Contains(Card.CardId)
            || Card.Rarity > EGirlSaviorUpgradeRarity::Gold || !HasValidUpgradeEffect(Card)
            || Card.Title.IsEmptyOrWhitespace() || Card.Condition.IsEmptyOrWhitespace() || !IsValid(Card.Icon))
        {
            OutError = FText::Format(LOCTEXT("InvalidCard", "Проверьте ID, эффект и оформление карты «{0}»."),
                FText::FromName(Card.CardId));
            return false;
        }
        CardIds.Add(Card.CardId);
        if (Card.RequiredHeroineId.IsNone())
        {
            CampfireGeneralCardCount += CampfireWeights.GetWeight(Card.Rarity) > 0 ? 1 : 0;
            EliteGeneralCardCount += EliteWeights.GetWeight(Card.Rarity) > 0 ? 1 : 0;
        }
    }
    if (CampfireGeneralCardCount < 3)
    {
        OutError = LOCTEXT("TooFewGeneralCards", "Костру нужны минимум три карты, доступные без поддержки.");
        return false;
    }
    if (EliteDropChanceBasisPoints > 0 && EliteGeneralCardCount < 3)
    {
        OutError = LOCTEXT("TooFewEliteGeneralCards",
            "Награде за элитного врага нужны минимум три карты, доступные без поддержки.");
        return false;
    }

    OutError = FText::GetEmpty();
    return true;
}

#if WITH_EDITOR
EDataValidationResult UGirlSaviorExpeditionUpgradeCatalog::IsDataValid(FDataValidationContext& Context) const
{
    FText Error;
    if (!ValidateCatalog(Error))
    {
        Context.AddError(Error);
        return EDataValidationResult::Invalid;
    }
    return EDataValidationResult::Valid;
}
#endif

#undef LOCTEXT_NAMESPACE
