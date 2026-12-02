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
    const int64 TotalWeight = static_cast<int64>(CampfireWeights.Bronze) + CampfireWeights.Silver + CampfireWeights.Gold;
    if (Revision < 1 || CampfireWeights.Bronze < 0 || CampfireWeights.Silver < 0 || CampfireWeights.Gold < 0
        || TotalWeight <= 0 || TotalWeight > MAX_int32)
    {
        OutError = LOCTEXT("InvalidWeightsOrRevision", "Проверьте редакцию каталога и веса редкостей костра.");
        return false;
    }

    TSet<FName> CardIds;
    int32 WeightedGeneralCardCount = 0;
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
        if (Card.RequiredHeroineId.IsNone() && CampfireWeights.GetWeight(Card.Rarity) > 0)
        {
            ++WeightedGeneralCardCount;
        }
    }
    if (WeightedGeneralCardCount < 3)
    {
        OutError = LOCTEXT("TooFewGeneralCards", "Костру нужны минимум три карты, доступные без поддержки.");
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
