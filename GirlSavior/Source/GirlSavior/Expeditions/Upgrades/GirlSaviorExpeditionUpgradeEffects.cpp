#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeEffects.h"

#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"

#include <limits>

namespace
{
TOptional<double> PositiveUpgradeIncrease(double Current, double Improved)
{
    if (!FMath::IsFinite(Current) || Current < 0.0 || !FMath::IsFinite(Improved) || Improved <= Current)
    {
        return {};
    }
    return Improved;
}

TOptional<double> PositiveFloatUpgradeIncrease(double Current, double Improved)
{
    constexpr double MaxFloat = std::numeric_limits<float>::max();
    if (!FMath::IsFinite(Current) || Current < 0.0 || Current > MaxFloat
        || !FMath::IsFinite(Improved) || Improved < 0.0 || Improved > MaxFloat)
    {
        return {};
    }
    return PositiveUpgradeIncrease(static_cast<float>(Current), static_cast<float>(Improved));
}
}

TOptional<double> GirlSavior::ExpeditionUpgrades::ProjectImprovedValue(const FGirlSaviorUpgradeBuildSnapshot& Build,
    const FGirlSaviorExpeditionUpgradeCardDefinition& Card)
{
    switch (Card.Effect)
    {
    case EGirlSaviorUpgradeEffect::WalkSpeedBonus:
        return PositiveFloatUpgradeIncrease(Build.ResolvedWalkSpeedCmPerSecond,
            Build.ResolvedWalkSpeedCmPerSecond + Build.BaseWalkSpeedCmPerSecond * Card.Magnitude);
    case EGirlSaviorUpgradeEffect::MaxHealthBonus:
        return PositiveUpgradeIncrease(Build.ResolvedMaxHealth,
            Build.ResolvedMaxHealth + Build.BaseMaxHealth * Card.Magnitude);
    case EGirlSaviorUpgradeEffect::TorchRadiusMultiplier:
        return PositiveFloatUpgradeIncrease(Build.ResolvedTorchRadiusCm, Build.ResolvedTorchRadiusCm * Card.Magnitude);
    case EGirlSaviorUpgradeEffect::PhysicalResistanceBonus:
        if (FMath::IsFinite(Build.ResolvedPhysicalResistance))
        {
            return PositiveUpgradeIncrease(Build.ResolvedPhysicalResistance,
                FMath::Min(1.0, Build.ResolvedPhysicalResistance + Card.Magnitude));
        }
        return {};
    case EGirlSaviorUpgradeEffect::ChainLightningDamageMultiplier:
        for (const auto& Slot : Build.ConfirmedSupportSlots)
        {
            if (Slot.HeroineId == Card.RequiredHeroineId && Slot.ActiveAbilityEffectKey == Card.RequiredAbilityEffectKey)
            {
                return PositiveFloatUpgradeIncrease(Slot.ResolvedDamage, Slot.ResolvedDamage * Card.Magnitude);
            }
        }
        return {};
    }
    return {};
}

TOptional<FGirlSaviorUpgradePreview> GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(
    const FGirlSaviorUpgradeBuildSnapshot& Before, const FGirlSaviorExpeditionUpgradeCardDefinition& Card)
{
    auto ProjectedBuild = Before;
    return TryProjectUpgradeOntoBuild(ProjectedBuild, Card);
}

TOptional<FGirlSaviorUpgradePreview> GirlSavior::ExpeditionUpgrades::TryProjectUpgradeOntoBuild(
    FGirlSaviorUpgradeBuildSnapshot& Build, const FGirlSaviorExpeditionUpgradeCardDefinition& Card)
{
    const auto Improved = ProjectImprovedValue(Build, Card);
    if (!Improved.IsSet())
    {
        return {};
    }

    double* AffectedValue = nullptr;
    int32 AffectedSupportSlotIndex = INDEX_NONE;
    switch (Card.Effect)
    {
    case EGirlSaviorUpgradeEffect::WalkSpeedBonus: AffectedValue = &Build.ResolvedWalkSpeedCmPerSecond; break;
    case EGirlSaviorUpgradeEffect::MaxHealthBonus: AffectedValue = &Build.ResolvedMaxHealth; break;
    case EGirlSaviorUpgradeEffect::TorchRadiusMultiplier: AffectedValue = &Build.ResolvedTorchRadiusCm; break;
    case EGirlSaviorUpgradeEffect::PhysicalResistanceBonus: AffectedValue = &Build.ResolvedPhysicalResistance; break;
    case EGirlSaviorUpgradeEffect::ChainLightningDamageMultiplier:
        for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(Build.ConfirmedSupportSlots); ++SlotIndex)
        {
            auto& Slot = Build.ConfirmedSupportSlots[SlotIndex];
            if (Slot.HeroineId == Card.RequiredHeroineId && Slot.ActiveAbilityEffectKey == Card.RequiredAbilityEffectKey)
            {
                AffectedSupportSlotIndex = SlotIndex;
                AffectedValue = &Slot.ResolvedDamage;
                break;
            }
        }
        break;
    }
    check(AffectedValue);
    FGirlSaviorUpgradePreview Preview{Card.Effect, AffectedSupportSlotIndex, *AffectedValue,
        Improved.GetValue(), Improved.GetValue() - *AffectedValue, Build.CurrentHealth};
    *AffectedValue = Preview.ProjectedValue;
    if (Card.Effect == EGirlSaviorUpgradeEffect::MaxHealthBonus)
    {
        Build.CurrentHealth = Preview.ProjectedHealth = FMath::Min(Preview.ProjectedValue,
            Build.CurrentHealth + Preview.EffectiveIncrease);
    }
    return Preview;
}
