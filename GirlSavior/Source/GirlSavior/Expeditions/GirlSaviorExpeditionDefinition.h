#pragma once

#include "CoreMinimal.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/DataAsset.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "GirlSaviorExpeditionDefinition.generated.h"

class UTexture2D;
class UWorld;
class UGirlSaviorCombatLootProfile;
class UGirlSaviorExpeditionAssemblyCatalog;
class UGirlSaviorMusicalPlatesDefinition;

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionRoomRule : uint8
{
    PassThrough,
    DefeatPlacedEnemies,
    RewardRoom,
    EvacuateHeroine,
    DefeatMarkedElite
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorExpeditionRoomStep
{
    GENERATED_BODY()

    // Идентификатор комнаты на карте. По нему вылазка связывает шаг с размещённой комнатой.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FName RoomId;

    // Правило шага определяет проход, обязательный бой или размещение находки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    EGirlSaviorExpeditionRoomRule Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionMode : uint8
{
    LegacyCombat,
    WeaponSearch,
    CombatClear,
    HeroineRescue,
    Hunt,
    ResourceGathering,
    Reconnaissance
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionRouteTopology : uint8
{
    Linear,
    FixedTwoBranchRescue,
    FixedTwoBranchResourceGathering
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionLaunchPolicy : uint8
{
    Authored,
    Generated,
    AuthoredTeachingThenGenerated
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorExpeditionLaunchPolicySpec
{
    GENERATED_BODY()

    // Определяет способ запуска. Оба режима генерации собирают маршрут при отправлении, включая первый урок Лиоры.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Launch")
    EGirlSaviorExpeditionLaunchPolicy Policy = EGirlSaviorExpeditionLaunchPolicy::Authored;

    // Параметры подбора комнат и вариантов хранятся внутри этой миссии.
    UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category="Expedition|Launch")
    TObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> Generation;

    FSoftObjectPath GetCatalogSaveKey() const;

    // Комнаты вводного урока в порядке прохождения. В каждой должна появиться вводная волна.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Launch")
    TArray<FName> TeachingRoomIds;
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorHuntSpec
{
    GENERATED_BODY()

    // Ключ героини из состава Лагеря. Подтверждённое спасение открывает эту Охоту.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Hunt")
    FName RequiredRescuedHeroineId;

    // Постоянный ключ актёра и его наград. Допустимы латинские буквы, цифры, точка, дефис и подчёркивание.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Hunt")
    FName TargetInstanceId;

    // Роль отмеченного противника. Охота на Камнелома требует роль Stonebreaker.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Hunt")
    EGirlSaviorEnemyRole TargetRole = EGirlSaviorEnemyRole::Pursuer;

    // Имя отмеченной цели на карточке и в списке задач вылазки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Hunt")
    FText TargetDisplayName;

    // Материалы за подтверждённое уничтожение отмеченного противника.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Hunt", meta=(TitleProperty="MaterialId"))
    TArray<FGirlSaviorMaterialAward> EliteKillAwards;

    // Дополнительные материалы за выполнение цели Охоты.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Hunt", meta=(TitleProperty="MaterialId"))
    TArray<FGirlSaviorMaterialAward> ObjectiveAwards;
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorResourceGatheringSpec
{
    GENERATED_BODY()

    // Постоянный ключ цели. По нему вылазка связывает открытие двух сундуков с наградой.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Resource Gathering")
    FName ObjectiveId;

    // Ключ первого отмеченного сундука у раннего выхода. Его открытие даёт первый шаг цели.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Resource Gathering")
    FName EarlyTargetCacheId;

    // Ключ второго отмеченного сундука после слияния веток. После первого сундука он завершает цель.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Resource Gathering")
    FName SharedTargetCacheId;

    // Материалы, которые добавляются в сумку один раз при подтверждённом завершении цели.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Resource Gathering", meta=(TitleProperty="MaterialId"))
    TArray<FGirlSaviorMaterialAward> ObjectiveAwards;

    bool IsEmpty() const;
    bool Validate(const UGirlSaviorCombatLootProfile* CombatLootProfile, FText& OutError) const;
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorReconnaissanceSpec
{
    GENERATED_BODY()

    // Регион из прежней схемы. Для разведки без награды оставляем пустым.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Reconnaissance")
    FName TargetRegionId;

    // Ключ общей цели, которая засчитывается после активации обоих ориентиров.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Reconnaissance")
    FName ObjectiveId;

    // Ключ первого ориентира. Его активация позволяет отметить второй.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Reconnaissance")
    FName FirstLandmarkId;

    // Ключ второго ориентира. Его активация завершает осмотр.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Reconnaissance")
    FName SecondLandmarkId;

    // Ключ карты из прежней схемы. Для разведки без награды оставляем пустым.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Reconnaissance")
    FName MapFindInstanceId;

    FGirlSaviorRunFind MakeRegionMapFind(FGuid RunId) const;
    bool operator==(const FGirlSaviorReconnaissanceSpec&) const = default;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionSpec
{
    GENERATED_BODY()

    UPROPERTY()
    EGirlSaviorExpeditionMode Mode = EGirlSaviorExpeditionMode::LegacyCombat;

    UPROPERTY()
    EGirlSaviorExpeditionRouteTopology RouteTopology = EGirlSaviorExpeditionRouteTopology::Linear;

    UPROPERTY()
    FName MissionId;

    UPROPERTY()
    FName RegionId;

    UPROPERTY()
    FText DisplayName;

    UPROPERTY()
    FText Description;

    UPROPERTY()
    TObjectPtr<UTexture2D> LocationIcon = nullptr;

    UPROPERTY()
    TArray<EGirlSaviorEnemyRole> EnemyRoles;

    UPROPERTY()
    TSoftObjectPtr<UWorld> DestinationMap;

    UPROPERTY()
    FGirlSaviorExpeditionLaunchPolicySpec LaunchPolicy;

    UPROPERTY()
    FName RewardWeaponId;

    // Ключ героини, открываемой при успешной эвакуации.
    UPROPERTY()
    FName RescuedHeroineId;

    UPROPERTY()
    FText RescueHeroineDisplayName;

    UPROPERTY()
    float RescueChargeDurationSeconds = 30.f;

    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> RescueObjectiveAwards;

    UPROPERTY()
    TArray<FGirlSaviorExpeditionRoomStep> Rooms;

    UPROPERTY()
    TObjectPtr<const UGirlSaviorCombatLootProfile> CombatLootProfile;

    UPROPERTY()
    FName FixedPuzzleId;

    UPROPERTY()
    TObjectPtr<const UGirlSaviorMusicalPlatesDefinition> FixedPlatesDefinition;

    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> FixedPuzzleAwards;

    // Tier I reward for standard detours when neither Plates nor a gate supplies the material bracket.
    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> TableSideRewardBasis;

    UPROPERTY()
    bool bHasGeneratedPuzzleGate = false;

    UPROPERTY()
    FGirlSaviorHuntSpec Hunt;

    UPROPERTY()
    FGirlSaviorResourceGatheringSpec ResourceGathering;

    UPROPERTY()
    FGirlSaviorReconnaissanceSpec Reconnaissance;

    bool ValidateRescueObjectiveAwards(FText& OutError) const;
    bool ValidateLaunchPolicy(FText& OutError) const;
    bool ValidateHunt(FText& OutError) const;
    bool ValidateResourceGathering(FText& OutError) const;
    bool ValidateReconnaissance(FText& OutError) const;

    bool CanReplayForResources() const
    {
        return Mode == EGirlSaviorExpeditionMode::WeaponSearch && CombatLootProfile != nullptr;
    }
};

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorExpeditionDefinition : public UDataAsset
{
    GENERATED_BODY()

public:
    // Режим определяет цель и условия открытия финального выхода.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    EGirlSaviorExpeditionMode Mode = EGirlSaviorExpeditionMode::WeaponSearch;

    // Задаёт форму маршрута. Линейная проверка следует порядку комнат, спасение с развилкой читает связи с карты.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    EGirlSaviorExpeditionRouteTopology RouteTopology = EGirlSaviorExpeditionRouteTopology::Linear;

    // Постоянный ключ вылазки. Оставьте его прежним при переименовании карточки или ассета.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FName MissionId;

    // Регион, в котором Стол показывает карточку. Пустое значение означает стартовый район.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FName RegionId;

    // Название локации на карточке и экране подготовки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FText DisplayName;

    // Краткое описание цели вылазки на карточке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition", meta=(MultiLine))
    FText Description;

    // Значок локации, по которому игрок узнаёт карточку.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    TObjectPtr<UTexture2D> LocationIcon;

    // Известные типы противников в порядке показа на карточке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    TArray<EGirlSaviorEnemyRole> EnemyRoles;

    // Карта авторской версии для проверок. Физический вход использует оболочку своей миссии.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    TSoftObjectPtr<UWorld> DestinationMap;

    // Правила выбора маршрута для нового выхода из Лагеря.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition|Launch")
    FGirlSaviorExpeditionLaunchPolicySpec LaunchPolicy;

    // Ключ строки в общей таблице оружия. Определяет находку и награду на карточке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FName RewardWeaponId;

    // Ключ героини, открываемой при успешной эвакуации.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FName RescuedHeroineId;

    // Суммарное время в зоне портала в игровых секундах. Используется в миссиях спасения.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition", meta=(ClampMin="0.01", Units="s", EditCondition="Mode == EGirlSaviorExpeditionMode::HeroineRescue"))
    float RescueChargeDurationSeconds = 30.f;

    // Материалы, которые один раз добавляются в сумку после подтверждения эвакуации.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition", meta=(TitleProperty="MaterialId", EditCondition="Mode == EGirlSaviorExpeditionMode::HeroineRescue"))
    TArray<FGirlSaviorMaterialAward> RescueObjectiveAwards;

    // Правила комнат. На линейном маршруте порядок определяет проход вперёд. На развилке связи заданы на карте.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition", meta=(TitleProperty="RoomId"))
    TArray<FGirlSaviorExpeditionRoomStep> Rooms;

    // Правила боевой добычи и каталог её материалов. Пустая ссылка отключает добычу с врагов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    TObjectPtr<UGirlSaviorCombatLootProfile> CombatLootProfile;

    // Условие доступа, сведения об отмеченной цели и материалы Охоты. Используется в режиме Hunt.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition", meta=(EditCondition="Mode == EGirlSaviorExpeditionMode::Hunt"))
    FGirlSaviorHuntSpec Hunt;

    // Отмеченные сундуки и награда за их открытие в вылазке за ресурсами.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition", meta=(EditCondition="Mode == EGirlSaviorExpeditionMode::ResourceGathering"))
    FGirlSaviorResourceGatheringSpec ResourceGathering;

    // Целевой регион, порядок ориентиров и ключ карты. Используется в режиме Reconnaissance.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition", meta=(EditCondition="Mode == EGirlSaviorExpeditionMode::Reconnaissance"))
    FGirlSaviorReconnaissanceSpec Reconnaissance;

    bool ValidateDefinition(FText& OutError) const;
    FGirlSaviorExpeditionSpec MakeSpec() const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

namespace GirlSavior::ExpeditionValidation
{
bool ValidateRoomRules(EGirlSaviorExpeditionMode Mode, EGirlSaviorExpeditionRouteTopology Topology,
    TConstArrayView<FGirlSaviorExpeditionRoomStep> Rooms, FText& OutError);
bool ValidateSavedWorldReference(const UObject& Owner, const FString& Field,
    const TSoftObjectPtr<UWorld>& Map, FText& OutError);
}
