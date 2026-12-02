#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorExpeditionUpgradeCardDefinition;
enum class EGirlSaviorUpgradeEffect : uint8;

struct FGirlSaviorUpgradeSupportSlotSnapshot
{
    FName HeroineId;
    FName ActiveAbilityEffectKey;
    double ResolvedDamage = 0.0;
    FText ActiveAbilityName;
    FText PassiveAbilityName;
    double CooldownRemainingSeconds = 0.0;
};

struct FGirlSaviorUpgradeWeaponSnapshot
{
    FName WeaponId;
    FText DisplayName;
    double DamagePerProjectile = 0.0;
    int32 ProjectileCount = 0;
    double ShotsPerSecond = 0.0;
    double FullDamageDistanceCm = 0.0;
    double MaxDistanceCm = 0.0;
    double PelletStepDegrees = 0.0;
    double TightSpreadDegrees = 0.0;
    double SustainedSpreadDegrees = 0.0;
};

struct FGirlSaviorUpgradeBuildSnapshot
{
    double BaseWalkSpeedCmPerSecond = 0.0;
    double ResolvedWalkSpeedCmPerSecond = 0.0;
    double BaseMaxHealth = 0.0;
    double ResolvedMaxHealth = 0.0;
    double CurrentHealth = 0.0;
    double CurrentBarrier = 0.0;
    double MaxBarrier = 0.0;
    double ResolvedTorchRadiusCm = 0.0;
    double ResolvedPhysicalResistance = 0.0;
    double MagicalResistance = 0.0;
    double DashCooldownRemainingSeconds = 0.0;
    FGirlSaviorUpgradeWeaponSnapshot Weapon;
    FGirlSaviorUpgradeSupportSlotSnapshot ConfirmedSupportSlots[2];
};

struct FGirlSaviorUpgradePreview
{
    EGirlSaviorUpgradeEffect AffectedEffect{};
    int32 AffectedSupportSlotIndex = INDEX_NONE;
    double CurrentValue = 0.0;
    double ProjectedValue = 0.0;
    double EffectiveIncrease = 0.0;
    double ProjectedHealth = 0.0;
};

namespace GirlSavior::ExpeditionUpgrades
{
    // Both eligibility and later application use the same projection of the affected value.
    TOptional<double> ProjectImprovedValue(const FGirlSaviorUpgradeBuildSnapshot& Build,
        const FGirlSaviorExpeditionUpgradeCardDefinition& Card);

    TOptional<FGirlSaviorUpgradePreview> BuildExpeditionUpgradePreview(const FGirlSaviorUpgradeBuildSnapshot& Before,
        const FGirlSaviorExpeditionUpgradeCardDefinition& Card);

    // Projects a card onto caller-owned values without touching gameplay objects.
    TOptional<FGirlSaviorUpgradePreview> TryProjectUpgradeOntoBuild(FGirlSaviorUpgradeBuildSnapshot& Build,
        const FGirlSaviorExpeditionUpgradeCardDefinition& Card);
}
