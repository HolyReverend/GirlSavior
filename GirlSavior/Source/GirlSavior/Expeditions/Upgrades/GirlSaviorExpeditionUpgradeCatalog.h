#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GirlSaviorExpeditionUpgradeCatalog.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class EGirlSaviorUpgradeRarity : uint8
{
    Bronze,
    Silver,
    Gold
};

UENUM(BlueprintType)
enum class EGirlSaviorUpgradeEffect : uint8
{
    WalkSpeedBonus,
    MaxHealthBonus,
    TorchRadiusMultiplier,
    PhysicalResistanceBonus,
    ChainLightningDamageMultiplier
};

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionUpgradeCardDefinition
{
    GENERATED_BODY()

    // Устойчивый английский идентификатор карты. Смена ID меняет её личность в выдаче.
    UPROPERTY(EditAnywhere, Category="Card")
    FName CardId;

    // Редкость определяет вес выпадения и внешний знак карты.
    UPROPERTY(EditAnywhere, Category="Card")
    EGirlSaviorUpgradeRarity Rarity = EGirlSaviorUpgradeRarity::Bronze;

    // Выбирает характеристику или умение, которое усиливает карта.
    UPROPERTY(EditAnywhere, Category="Card")
    EGirlSaviorUpgradeEffect Effect = EGirlSaviorUpgradeEffect::WalkSpeedBonus;

    // Сила эффекта. Для прибавок 0,03 означает 3 процентных пункта, для множителей 1,20 означает +20%.
    UPROPERTY(EditAnywhere, Category="Card")
    double Magnitude = 0.0;

    // Для карты поддержки эта героиня должна быть в подтверждённом слоте вылазки.
    UPROPERTY(EditAnywhere, Category="Support")
    FName RequiredHeroineId;

    // Для карты поддержки эффект активного умения в том же слоте должен иметь этот ключ.
    UPROPERTY(EditAnywhere, Category="Support")
    FName RequiredAbilityEffectKey;

    // Локализованное название карты в предложении и списке действующих эффектов.
    UPROPERTY(EditAnywhere, Category="Presentation")
    FText Title;

    // Локализованная строка с условием применения эффекта.
    UPROPERTY(EditAnywhere, Category="Presentation")
    FText Condition;

    // Значок карты в предложении и после получения.
    UPROPERTY(EditAnywhere, Category="Presentation")
    TObjectPtr<UTexture2D> Icon;
};

USTRUCT()
struct FGirlSaviorUpgradeRarityWeights
{
    GENERATED_BODY()

    // Относительный шанс бронзовой карты на слот. Ноль полностью исключает редкость.
    UPROPERTY(EditAnywhere, Category="Weights", meta=(ClampMin="0"))
    int32 Bronze = 65;

    // Относительный шанс серебряной карты на слот. Ноль полностью исключает редкость.
    UPROPERTY(EditAnywhere, Category="Weights", meta=(ClampMin="0"))
    int32 Silver = 30;

    // Относительный шанс золотой карты на слот. Ноль полностью исключает редкость.
    UPROPERTY(EditAnywhere, Category="Weights", meta=(ClampMin="0"))
    int32 Gold = 5;

    int32 GetWeight(EGirlSaviorUpgradeRarity Rarity) const;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorExpeditionUpgradeCatalog : public UDataAsset
{
    GENERATED_BODY()

public:
    static constexpr int32 MaxEliteDropChanceBasisPoints = 10000;

    // Версия правил выбора входит в зерно. Повышайте её при изменении смысла выдачи.
    UPROPERTY(EditAnywhere, Category="Upgrades", meta=(ClampMin="1"))
    int32 Revision = 1;

    // Карты, доступные в этой вылазке. Порядок в массиве не влияет на выдачу.
    UPROPERTY(EditAnywhere, Category="Upgrades")
    TArray<FGirlSaviorExpeditionUpgradeCardDefinition> Cards;

    // Веса редкостей на один слот награды за первый розжиг. Пустые редкости не участвуют.
    UPROPERTY(EditAnywhere, Category="Upgrades")
    FGirlSaviorUpgradeRarityWeights CampfireWeights;

    // Шанс получить выбор карт после убийства отмеченного элитного врага. 3500 означает 35%, 10000 — гарантированную выдачу.
    UPROPERTY(EditAnywhere, Category="Upgrades", meta=(ClampMin="0", ClampMax="10000"))
    int32 EliteDropChanceBasisPoints = 3500;

    // Веса редкостей на один слот награды за элитного врага. Пустые редкости не участвуют.
    UPROPERTY(EditAnywhere, Category="Upgrades")
    FGirlSaviorUpgradeRarityWeights EliteWeights{45, 40, 15};

    bool ValidateCatalog(FText& OutError) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

namespace GirlSavior::ExpeditionUpgrades
{
    bool IsStableUpgradeId(FName Id);
}
