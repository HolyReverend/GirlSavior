#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelectionTypes.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionCardSettings.h"
#include "GirlSaviorExpeditionAssemblyCatalog.generated.h"

class UGirlSaviorExpeditionDefinition;
class UGirlSaviorRoomConnectionStandard;
class UGirlSaviorWaveProfile;

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionGatePurpose : uint8
{
    None,
    Objective,
    Puzzle,
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionSmallRoomExpansion : uint8
{
    None,
    TwoTransitionPilot,
    Full,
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

    // Центр комнаты в шагах общей сетки относительно начала карты.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FIntPoint GridCenter = FIntPoint::ZeroValue;

    // Максимальные габариты места с учётом уже применённого поворота.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FIntPoint MaximumFootprint = FIntPoint(12, 12);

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

    // Вход отмечает посещение комнаты без записи отдельной контрольной точки.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bSkipEntryCheckpoint = false;
};

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionAssemblyLink
{
    GENERATED_BODY()

    // Постоянный ID общего прохода или ворот.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName ConnectionId;

    // Первый конец связи ссылается на ID места.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName FirstSlotId;

    // Второй конец связи ссылается на другое место.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName SecondSlotId;

    // Вставка обычного прохода или общих ворот цели.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    EGirlSaviorRoomInsert InsertKind = EGirlSaviorRoomInsert::Arch;

    // Назначение ворот. У старых схем сохранённые ворота с пустым полем ведут к финалу.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    EGirlSaviorExpeditionGatePurpose GatePurpose = EGirlSaviorExpeditionGatePurpose::None;

    EGirlSaviorExpeditionGatePurpose GetGatePurpose() const
    {
        return InsertKind == EGirlSaviorRoomInsert::Gate && GatePurpose == EGirlSaviorExpeditionGatePurpose::None
            ? EGirlSaviorExpeditionGatePurpose::Objective : GatePurpose;
    }
};

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionAssemblyShape
{
    GENERATED_BODY()

    // Стабильный ID авторской схемы.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName ShapeId;

    // Число комнат на одном пути, включая старт и финал.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    int32 PathLength = 9;

    // Все места схемы, включая обе ветки и возможный карман.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FGirlSaviorExpeditionAssemblySlot> Slots;

    // Допустимые связи между местами. Проходы вне списка запрещены.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FGirlSaviorExpeditionAssemblyLink> Links;

    // Порядок мест на первом полном пути от старта до финала.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FName> PrimaryPath;

    // Порядок мест на втором пути. Пустой список означает линейную схему.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    TArray<FName> AlternatePath;

    // ID необязательного тупика с одним входом.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName PocketSlotId;

    // Участвует ли схема в новых отправлениях. Сохранённые вылазки всё равно читают её по ID.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    bool bAllowNewDepartures = true;

    // Тихий проход поиска оружия с дополнительным тайником. Пустое значение убирает тайник.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName OptionalSupplyRoomId;

    // Исходная схема, чьи роли, порядок и ворота проверяются отдельно от вставок.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName CoreShapeId;

    // Правило числа вставок относительно исходной схемы.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    EGirlSaviorExpeditionSmallRoomExpansion SmallRoomExpansion = EGirlSaviorExpeditionSmallRoomExpansion::None;

    // Малый проход перед необязательным тупиком. Оба места исключаются вместе.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName PocketApproachSlotId;

    // ID малого прохода на общем пути, где первый допустимый вход сохраняет маркер порога.
    // У прежних схем спасения маркер определяется по проходу перед Жертвенником.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assembly")
    FName SmallTransitionCheckpointSlotId;

    int32 GetPhysicalPathLength() const { return CoreShapeId.IsNone() ? PathLength : PrimaryPath.Num(); }

    bool IsPocketSlot(FName SlotId) const
    {
        return !SlotId.IsNone() && (SlotId == PocketSlotId || SlotId == PocketApproachSlotId);
    }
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

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorExpeditionAssemblyCatalog : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    FGirlSaviorTableCardSettings TableSettings;

    // Weapon cards retain their own required milestones on resource replays.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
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

    // Упорядоченные ID обязательных боёв оружейной карточки для всех её схем.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TArray<FName> RequiredWeaponEncounterIds;

    // Увеличивается при несовместимой правке схемы, модулей или вариантов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    int32 Revision = 1;

    // Включает выбор конечных отрядов только для подготовленной ревизии каталога.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    bool bUseFiniteEncounters = false;

    // Общий формат проёмов и шаг сетки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TObjectPtr<UGirlSaviorRoomConnectionStandard> Standard;

    // Карта, которая принимает выбранную сборку.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TSoftObjectPtr<UWorld> DestinationMap;

    // Проверенная авторская карточка той же миссии для резерва.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TSoftObjectPtr<UGirlSaviorExpeditionDefinition> FallbackDefinition;

    // Разрешённый авторский маршрут, который сохраняет обязательные ворота загадки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TSoftObjectPtr<UGirlSaviorExpeditionDefinition> BlockingPuzzleFallbackDefinition;

    // Вариант загадки, которому должна соответствовать раскладка резервного маршрута.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    FName BlockingPuzzleFallbackVariantId;

    // Авторские схемы по длинам, допустимым при запуске.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assembly")
    TArray<FGirlSaviorExpeditionAssemblyShape> Shapes;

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
