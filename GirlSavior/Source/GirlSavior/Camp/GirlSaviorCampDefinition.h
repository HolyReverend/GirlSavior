#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GirlSaviorCampDefinition.generated.h"

class UGirlSaviorExpeditionCatalog;
class UGirlSaviorHeroineDefinition;
class UGirlSaviorProgressionRules;
class UGirlSaviorCampUpgradeWidget;
class UGirlSaviorSupportAbilityDefinition;
class UGirlSaviorVisualNovelCatalog;
class UDataTable;
class UWorld;
struct FGirlSaviorExpeditionSpec;

// A catalog match carries the owner and the card data together.
struct FGirlSaviorSupportOffer
{
    const UGirlSaviorHeroineDefinition* Heroine = nullptr;
    const UGirlSaviorSupportAbilityDefinition* Ability = nullptr;
};

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorCampDefinition : public UDataAsset
{
    GENERATED_BODY()

public:
    // Героини лагеря. Через их профили каталог находит владельца каждого умения.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camp")
    TArray<TObjectPtr<UGirlSaviorHeroineDefinition>> Roster;

    // Идентификаторы доступных умений в порядке карточек на экране подготовки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camp")
    TArray<FName> AvailableAbilityIds;

    // Список вылазок для Стола. Пустая ссылка оставляет прежний боевой маршрут.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission")
    TObjectPtr<UGirlSaviorExpeditionCatalog> ExpeditionCatalog;

    // Условия начисления опыта и открытия рангов для вылазок с сохранением итогов.
    UPROPERTY(EditAnywhere, Category="Progression")
    TObjectPtr<UGirlSaviorProgressionRules> ProgressionRules;

    // Экран покупки ранга у костра и в мастерской.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Progression")
    TSubclassOf<UGirlSaviorCampUpgradeWidget> ProgressionWidgetClass;

    // Постоянный идентификатор тестовой вылазки для проверки выбора и передачи в боевой маршрут.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission")
    FName MissionId;

    // Название вылазки в списке миссий.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission")
    FText MissionName;

    // Краткая цель вылазки для списка миссий.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission", meta=(MultiLine))
    FText MissionDescription;

    // Общая таблица оружия для карточек Лагеря и запуска вылазки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapons")
    TObjectPtr<UDataTable> WeaponTable;

    // Названия и значки строительных ресурсов для вкладки построек.
    UPROPERTY(EditAnywhere, Category="Construction")
    TObjectPtr<UDataTable> ConstructionMaterialTable;

    // Карта, которую игра открывает после подтверждения вылазки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission")
    TSoftObjectPtr<UWorld> ExpeditionMap;

    // Карта лагеря, куда герой возвращается после исхода вылазки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission")
    TSoftObjectPtr<UWorld> CampMap;

    // Сцены визуальной новеллы и связанные с ними таблицы для встреч в Лагере.
    UPROPERTY(EditAnywhere, Category="Story")
    TObjectPtr<UGirlSaviorVisualNovelCatalog> VisualNovelCatalog;

    // The existing table can open before checking a selected map or reward.
    bool ValidateTablePrerequisites(FText& OutError) const;
    bool ValidateConstructionMaterialTable(FText& OutError) const;
    bool ValidateLaunchSettings(FText& OutError) const;
    bool Validate(FText& OutError) const;
    TArray<FName> GetListedMissionIds() const;
    bool ResolveExpedition(FName RequestedMissionId, FGirlSaviorExpeditionSpec& OutSpec, FText& OutError) const;
    const UGirlSaviorHeroineDefinition* FindUniqueRosterHeroine(FName HeroineId) const;

    // Read an offered card after validating the catalog.
    FGirlSaviorSupportOffer FindOffer(FName AbilityId) const;

    // Output only a complete support pair, in the order requested by the player.
    bool ResolveLaunchPair(FName FirstId, FName SecondId,
        FGirlSaviorSupportOffer& OutFirst, FGirlSaviorSupportOffer& OutSecond, FText& OutError) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    bool ValidateSupportRoster(FText& OutError) const;
    bool ValidateLegacyMissionText(FText& OutError) const;
    TArray<FText> GatherExpeditionValidationErrors() const;
};
