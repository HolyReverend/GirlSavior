#pragma once

#include "CoreMinimal.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Expeditions/Loot/GirlSaviorChestStyle.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "GirlSaviorLootDefinitions.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class EGirlSaviorMaterialGroup : uint8
{
    Training,
    Weapon,
    Support,
    Construction
};

UENUM(BlueprintType)
enum class EGirlSaviorMaterialTier : uint8
{
    Ordinary,
    Special,
    Unique
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorMaterialRow : public FTableRowBase
{
    GENERATED_BODY()

    // Полное название материала в сумке и на складе.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material")
    FText DisplayName;

    // Короткое название в ленте поступлений.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material")
    FText ShortName;

    // Описание материала и способа его применения для подсказки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material", meta = (MultiLine))
    FText Description;

    // Значок материала для сумки, счётчиков и ленты.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material")
    TObjectPtr<UTexture2D> Icon;

    // Группа улучшений, в которой используется материал.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material")
    EGirlSaviorMaterialGroup Group = EGirlSaviorMaterialGroup::Training;

    // Категория редкости, определяющая место материала в списке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material")
    EGirlSaviorMaterialTier Tier = EGirlSaviorMaterialTier::Ordinary;

    // Уникальный положительный номер для порядка показа материалов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material", meta = (ClampMin = "1"))
    int32 DisplayOrder = 1;
};

UENUM(BlueprintType)
enum class EGirlSaviorCombatLootCountingMode : uint8
{
    TotalKills,
    PerRole
};

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorCombatLootProfile : public UDataAsset
{
    GENERATED_BODY()

public:
    // Таблица с определениями материалов, которые может выдать вылазка.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat Loot")
    TObjectPtr<UDataTable> MaterialTable;

    // Ключ строки обычного материала, выдаваемого за рядовых врагов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat Loot")
    FName OrdinaryMaterialId;

    // Максимум единиц за рядовых врагов в одной комнате за вылазку.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat Loot", meta = (ClampMin = "1"))
    int32 OrdinaryUnitsPerRoom = 3;

    // Считать убийства всех рядовых врагов вместе или отдельно для каждой роли.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat Loot")
    EGirlSaviorCombatLootCountingMode CountingMode = EGirlSaviorCombatLootCountingMode::TotalKills;

    // Сколько общих убийств нужно на одну единицу в режиме общего счётчика.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat Loot", meta = (ClampMin = "1"))
    int32 TotalKillsPerAward = 2;

    // Сколько убийств каждой роли нужно на единицу в режиме отдельных счётчиков.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat Loot")
    TMap<EGirlSaviorEnemyRole, int32> KillsPerAwardByRole;

    bool ValidateProfile(FText& OutError) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorLootCacheDefinition : public UDataAsset
{
    GENERATED_BODY()

public:
    // Определяет силуэт, фурнитуру и знак на крышке. Состав награды и условия открытия задаются отдельно.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot Cache")
    EGirlSaviorChestStyle ChestStyle = EGirlSaviorChestStyle::Supply;

    // Название сундука в подсказке взаимодействия.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot Cache")
    FText DisplayName;

    // Материалы, которые сундук выдаёт при каждом успешном открытии в новой вылазке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot Cache", meta = (TitleProperty = "MaterialId"))
    TArray<FGirlSaviorMaterialAward> FixedAwards;

    // Дополнительные материалы для новых вылазок. При возобновлении сохраняется прежний состав сундука.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot Cache", meta = (TitleProperty = "MaterialId"))
    TArray<FGirlSaviorMaterialAward> SupplementalAwards;

    // Равновероятные ключи уникальных материалов. При непустом списке добавляется одна единица выбранного материала.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot Cache")
    TArray<FName> RandomMaterialPool;

    bool TryValidateAwards(const UDataTable& MaterialTable, TArray<FGirlSaviorMaterialAward>& OutFixedAwards,
        FText& OutError, bool bIncludeSupplementalAwards = true) const;
};

namespace GirlSavior::Loot
{
// Preserve the first position when several authored lines award the same material.
bool TryAccumulateMaterialAward(TArray<FGirlSaviorMaterialAward>& Awards, FGirlSaviorMaterialAward Award);
}
