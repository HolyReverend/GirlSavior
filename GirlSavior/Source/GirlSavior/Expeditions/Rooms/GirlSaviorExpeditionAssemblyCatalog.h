#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelectionTypes.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionCardSettings.h"
#include "GirlSaviorExpeditionAssemblyCatalog.generated.h"

class UGirlSaviorRoomConnectionStandard;
class UGirlSaviorWaveProfile;

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionGatePurpose : uint8
{
    None,
    Objective,
    Puzzle,
};

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionPuzzleAnchors
{
    GENERATED_BODY()

    // Локальное положение просьбы у ворот или точки запуска резонатора.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Puzzle")
    FTransform PrimaryAction;

    // Локальное положение опрокидываемой вазы или точки подсказки.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Puzzle")
    FTransform SecondaryAction;

    // Локальное положение отдельного сундука загадки.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Puzzle")
    FTransform Cache;

    // Локальное положение табло резонатора для боковой загадки.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Puzzle")
    FTransform Display;

    // Положения плит относительно модуля в порядке: круг, треугольник, квадрат, звезда.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Puzzle")
    TArray<FTransform> Plates;

    // Для боковой загадки отсчитывать смещения от центра комнаты по осям мира.
    // При повороте входа табло остаётся с той же стороны экрана.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Puzzle")
    bool bKeepWorldOrientation = false;

    FQuat ResolveAnchorRotation(const FQuat& RoomRotation) const
    {
        return bKeepWorldOrientation ? FQuat::Identity : RoomRotation;
    }

    bool IsValidFor(EGirlSaviorExpeditionPuzzleRole Role) const;
};

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionAssemblySlot
{
    GENERATED_BODY()

    // Постоянный ID места, который становится ID поставленной комнаты.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName SlotId;

    // Роль места в маршруте и ограничение допустимых вариантов.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName RoleId;

    // Постоянный ID обязательной цели в этом месте.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName ObjectiveId;

    // Вариант, обязательный для этого места. Пустое значение разрешает выбор по роли.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName RequiredVariantId;

    // Угроза, урок которой становится доступен для следующих мест маршрута.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName TeachingThreatId;

    // Рискованная ветка получает прибавку к параметру давления.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bRiskBranch = false;

    // Поздний обычный бой начинает с большего числа врагов и меньшей паузы.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bLateStage = false;

    // Зал получает один выбранный при сборке отряд, если здесь нет допущенного испытания.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    bool bFiniteEncounter = false;

    // После безопасного подхода зал принимает один отряд из пяти или шести врагов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    bool bReinforcedEncounter = false;

    // Тяжёлая встреча разрешена, если рядом есть достаточно места для передышки.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bAllowsHeavyContent = false;

    // Боковая загадка оставляет проход и путь отхода свободными.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bAllowsSidePuzzle = false;

    // Этот общий участок поддерживает ворота блокирующей загадки.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bAllowsBlockingPuzzle = false;

    // Обязательная блокировка резервирует единственное место для загадки на маршруте.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bRequiresBlockingPuzzle = false;

    // ID выходного проёма: обычная арка становится запертыми воротами при выборе блокировки.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName PuzzleGateConnectionId;
};

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionAssemblyTemplate
{
    GENERATED_BODY()

    // Должен совпадать с постоянным ID модуля в Blueprint.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName TemplateId;

    // Модуль подходит только к каталогу своего региона.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName RegionId;

    // Сохранённый класс физического модуля.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TSoftClassPtr<AGirlSaviorExpeditionRoomModule> ModuleClass;

    // Снимок размера модуля в шагах сетки для проверки без мира.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FIntPoint FootprintInGridSteps = FIntPoint::ZeroValue;

    // Допустимые углы как число четвертей оборота.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<int32> AllowedYawQuarterTurns;

    // Подготовленные проёмы с локальными ID и маркерами.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FGirlSaviorRoomOpening> Openings;

    // Проверенные наборы одновременно открытых проёмов.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FGirlSaviorRoomOpeningSet> AllowedActiveOpeningSets;
};

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionAssemblyVariant
{
    GENERATED_BODY()

    // Стабильный ID готового варианта наполнения.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName VariantId;

    // Семейство, внутри которого сравниваются совместимые ступени.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName FamilyId;

    // Основной тип комнаты для взвешенного выбора.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    EGirlSaviorExpeditionRoomContentType Type = EGirlSaviorExpeditionRoomContentType::Quiet;

    // Ступень варианта от I до III.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    int32 Tier = 1;

    // Модули, где наполнение проверено.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FName> TemplateIds;

    // Допустимые роли места. Пустой список разрешает любую роль.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FName> AllowedSlotRoles;

    // Допустимые наборы активных проёмов. Без списка подходят все наборы модуля.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FGirlSaviorRoomOpeningSet> ActiveOpeningSets;

    // Проверенные повороты наполнения. Пустой список использует все повороты модуля.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<int32> AllowedYawQuarterTurns;

    // Требуемые флаги открытия и знакомые угрозы.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FName> RequiredUnlockIds;

    // Угрозы, с которыми игрок должен быть знаком до входа.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FName> RequiredKnownThreatIds;

    // Враги варианта, способные преследовать героя в соседнюю комнату.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FName> PursuingThreatIds;

    // Если установлено, принимаем только перечисленные виды преследующих врагов.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bLimitsIncomingPursuit = false;

    // Виды преследующих врагов, допустимые в этой комнате.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FName> AllowedIncomingPursuitIds;

    // Число проверенных подходов, пригодных с выбранными проёмами.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    int32 UsableApproaches = 0;

    // Минимум подходов, нужный для работы наполнения.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    int32 MinimumUsableApproaches = 0;

    // Проверенные подходы, доступные в арене при закрытых воротах цели.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    int32 ClosedGateApproaches = 0;

    // Вместимость комнаты для численности обычных волн.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    int32 RoomCapacity = 8;

    // Вместимость одного разрешённого подхода.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    int32 ApproachCapacity = 4;

    // Сохранённый источник состава и исходных настроек подкреплений.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TSoftObjectPtr<UGirlSaviorWaveProfile> WaveProfile;

    // Отдельный профиль подкреплений при зарядке портала и ожидании подтверждения.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TSoftObjectPtr<UGirlSaviorWaveProfile> ActiveRescueWaveProfile;

    // Правило давления для обычной, тихой или авторской комнаты.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    EGirlSaviorExpeditionWaveMode WaveMode = EGirlSaviorExpeditionWaveMode::Authored;

    // Профиль хранит полные составы для единственной группы свободного боевого зала.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    bool bFiniteEncounter = false;

    // Тяжёлая встреча требует предусмотренной схемой передышки.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bHeavy = false;

    // Целевой противник выбирается только в назначенном месте.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bMissionTarget = false;

    // Босс допустим только в обязательной авторской цели.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bBoss = false;

    // Вариант расходует лимит дополнительной элиты.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bContainsExtraElite = false;

    // Роль загадки определяет допуск и расход общего лимита.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    EGirlSaviorExpeditionPuzzleRole PuzzleRole = EGirlSaviorExpeditionPuzzleRole::None;

    // Готовая раскладка загадки для выбранного семейства и ступени.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TSoftObjectPtr<UDataAsset> PuzzleDefinition;

    // Постоянный ID загадки в маршруте и записи запуска.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName PuzzleId;

    // Постоянный ID награды загадки в сумке и при открытии сундука.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName PuzzleCacheId;

    // Проверенное размещение предметов относительно начала модуля.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FGirlSaviorExpeditionPuzzleAnchors PuzzleAnchors;

    // Вариант содержит ловушку и расходует её лимит.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bContainsTrap = false;

    // Оставлен проверенный безопасный обход при активной ловушке.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bHasSafeTrapBypass = false;

    // Число одновременно активных опасных областей.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    int32 ActiveTrapAreaCount = 1;

    bool HasValidPuzzleDefinition() const;
};

UCLASS(BlueprintType, EditInlineNew)
class GIRLSAVIOR_API UGirlSaviorExpeditionAssemblyCatalog : public UDataAsset
{
    GENERATED_BODY()

public:
    // Размеры и состав нового маршрута при первом прохождении миссии.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation", meta=(DisplayName="Mission settings"))
    FGirlSaviorTableCardSettings TableSettings;

    // Отдельный бюджет повторного сбора после получения оружия.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    FGirlSaviorTableCardSettings ReplaySettings;

    // ID карточки миссии, которой разрешена сборка.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    FName MissionId;

    // ID основной цели, например спасаемой героини.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    FName ObjectiveId;

    // Профиль задаёт множитель и обязательные роли.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    EGirlSaviorExpeditionSelectionProfile Profile = EGirlSaviorExpeditionSelectionProfile::Rescue;

    // Регион, в котором разрешено применять перечисленные модули.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    FName RegionId;

    // ID обязательного боя на маршруте поиска оружия и при повторном посещении. Для остальных карточек список пуст.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TArray<FName> RequiredWeaponEncounterIds;

    // Увеличивается при несовместимой правке модулей или вариантов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    int32 Revision = 1;

    // Включает выбор конечных отрядов только для подготовленной ревизии каталога.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    bool bUseFiniteEncounters = false;

    // Общий формат проёмов и шаг сетки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TObjectPtr<UGirlSaviorRoomConnectionStandard> Standard;

    // Идентификатор мира в сохранениях E1 и карта автономных проверок. В игре загружается оболочка входа.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TSoftObjectPtr<UWorld> DestinationMap;

    // Геометрия и классы модулей для подбора.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TArray<FGirlSaviorExpeditionAssemblyTemplate> Templates;

    // Подготовленные варианты наполнения, допустимые для этой миссии.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TArray<FGirlSaviorExpeditionAssemblyVariant> Variants;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

    UFUNCTION(BlueprintCallable, Category="Assembly")
    TArray<FString> GetAssemblyValidationErrors() const;

    TArray<FString> GetAssemblyMetadataErrors() const;
};

namespace GirlSavior::ExpeditionAssembly
{
// E1 stores a stable catalog key in checkpoints, receipts and route digests.
// Resolve it at the asset boundary without changing serialized history.
FSoftObjectPath GetCatalogSaveKey(const UGirlSaviorExpeditionAssemblyCatalog* Generation);
FSoftObjectPath GetMissionGenerationPath(const FSoftObjectPath& SaveKey);
UGirlSaviorExpeditionAssemblyCatalog* LoadSavedGeneration(const FSoftObjectPath& SaveKey);
}
