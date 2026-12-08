#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "GirlSaviorProgressionRules.generated.h"

class UDataTable;

UENUM(BlueprintType)
enum class EGirlSaviorProgressionUpgrade : uint8
{
    MaximumHealth,
    WeaponDamage,
    LioraChainLightning,
    LioraStaticTrace
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorProgressionOffer
{
    GENERATED_BODY()

    // Указывает, какую характеристику повышает покупка.
    UPROPERTY(EditAnywhere, Category = "Purchase")
    EGirlSaviorProgressionUpgrade Upgrade = EGirlSaviorProgressionUpgrade::MaximumHealth;

    // Ключ строки оружия для оружейного ранга. У пассивки героя оставьте поле пустым.
    UPROPERTY(EditAnywhere, Category = "Purchase")
    FName WeaponId;

    // Минимальный уровень героя для покупки. Должен совпадать с порогом открытия ранга I.
    UPROPERTY(EditAnywhere, Category = "Purchase", meta = (ClampMin = "2"))
    int32 RequiredHeroLevel = 2;

    // Множитель характеристики в вылазке после покупки. Значение 1,05 даёт прибавку 5%.
    UPROPERTY(EditAnywhere, Category = "Purchase", meta = (ClampMin = "1.01"))
    float EffectMultiplier = 1.05f;

    // Материалы и количества, которые списываются со склада за следующий ранг.
    UPROPERTY(EditAnywhere, Category = "Purchase")
    TArray<FGirlSaviorMaterialAward> Cost;

    // Уже купленный ранг. Предложение повышает его на одну ступень.
    UPROPERTY(EditAnywhere, Category = "Purchase", meta = (ClampMin = "0", ClampMax = "2"))
    int32 PriorRank = 0;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorProgressionPurchaseRequest
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid CampaignId;

    UPROPERTY()
    FGuid OperationId;

    UPROPERTY()
    EGirlSaviorProgressionUpgrade Upgrade = EGirlSaviorProgressionUpgrade::MaximumHealth;

    UPROPERTY()
    FName WeaponId;

    UPROPERTY()
    int32 ExpectedPriorRank = 0;

    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> ShownCost;

    bool IsValid() const;
    bool HasSameIntent(const FGirlSaviorProgressionPurchaseRequest& Other) const;
};

namespace GirlSavior::Progression
{
    inline constexpr int32 MaximumPilotPurchaseReceipts = 2;
    inline constexpr int32 MaximumSupportRank = 3;
    inline constexpr int32 MaximumPurchaseReceipts = MaximumPilotPurchaseReceipts + 2 * MaximumSupportRank;
    bool IsPilotPurchase(EGirlSaviorProgressionUpgrade Upgrade, FName WeaponId);
    bool IsSupportPurchase(EGirlSaviorProgressionUpgrade Upgrade);
    bool ArePurchaseCostsEqual(TConstArrayView<FGirlSaviorMaterialAward> Left, TConstArrayView<FGirlSaviorMaterialAward> Right);
}

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExperienceTotals
{
    GENERATED_BODY()

    UPROPERTY()
    int64 EnemyExperience = 0;

    UPROPERTY()
    int64 ObjectiveExperience = 0;

    bool operator==(const FGirlSaviorExperienceTotals&) const = default;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorHeroLevelView
{
    GENERATED_BODY()

    UPROPERTY()
    int32 Level = 1;

    UPROPERTY()
    int64 ExperienceIntoLevel = 0;

    UPROPERTY()
    int64 ExperienceForNextLevel = 0;

    UPROPERTY()
    bool bIsMaxLevel = false;

    bool operator==(const FGirlSaviorHeroLevelView&) const = default;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExperienceRules
{
    GENERATED_BODY()

    // Опыт, необходимый для перехода на каждый следующий уровень.
    UPROPERTY(EditAnywhere, Category = "Experience", meta = (ClampMin = "1"))
    int32 ExperiencePerLevel = 60;

    // Последний уровень героя. После него опыт продолжает начисляться.
    UPROPERTY(EditAnywhere, Category = "Experience", meta = (ClampMin = "2"))
    int32 MaximumLevel = 10;

    // Опыт за каждую засчитанную гибель врага, включая добивание поддержкой.
    UPROPERTY(EditAnywhere, Category = "Experience", meta = (ClampMin = "1"))
    int32 ExperiencePerEnemy = 1;

    // Однократная награда за завершение основной цели вылазки.
    UPROPERTY(EditAnywhere, Category = "Experience", meta = (ClampMin = "1"))
    int32 ExperiencePerObjective = 30;

    // Уровни, на которых открываются покупки рангов I, II и III по порядку.
    UPROPERTY(EditAnywhere, Category = "Experience")
    TArray<int32> RankUnlockLevels = {2, 5, 10};

    bool operator==(const FGirlSaviorExperienceRules&) const = default;
    bool IsValid() const;
    FGirlSaviorHeroLevelView ProjectHeroLevel(int64 TotalExperience) const;
    int32 GetLastUnlockedRank(int32 BeforeLevel, int32 AfterLevel) const;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorProgressionRules : public UDataAsset
{
    GENERATED_BODY()

public:
    // Награды за опыт, пороги уровней и условия открытия рангов для новых вылазок.
    UPROPERTY(EditAnywhere, Category = "Progression")
    FGirlSaviorExperienceRules ExperienceRules;

    // Строки склада с названиями и значками материалов, указанными в ценах улучшений.
    UPROPERTY(EditAnywhere, Category = "Progression|Purchases")
    TObjectPtr<UDataTable> PurchaseMaterialTable;

    // Предложения у Костра и в Мастерской. Каждое предложение можно купить один раз.
    UPROPERTY(EditAnywhere, Category = "Progression|Purchases")
    TArray<FGirlSaviorProgressionOffer> PurchaseOffers;

    bool ValidatePurchaseCatalog(FText& OutError) const;
    const FGirlSaviorProgressionOffer* FindPurchaseOffer(
        EGirlSaviorProgressionUpgrade Upgrade, FName WeaponId, int32 PriorRank = 0) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
