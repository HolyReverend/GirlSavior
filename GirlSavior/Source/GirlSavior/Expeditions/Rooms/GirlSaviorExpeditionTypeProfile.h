#pragma once

#include "CoreMinimal.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/DataAsset.h"
#include "GirlSaviorExpeditionTypeProfile.generated.h"

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionSelectionProfile : uint8
{
    ResourceGathering,
    Reconnaissance,
    Hunt,
    WeaponSearch,
    Rescue,
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionRoomContentType : uint8
{
    Quiet,
    Ordinary,
    Elite,
    Puzzle,
    Trap,
    Mixed,
    ResourceEvent,
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorExpeditionRoomWeightRule
{
    GENERATED_BODY()

    // Тип необязательного содержимого, к которому применяется вес.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selection")
    EGirlSaviorExpeditionRoomContentType RoomType = EGirlSaviorExpeditionRoomContentType::Quiet;

    // Вес допустимого типа при нулевом постоянном прогрессе.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selection")
    double BaseWeight = 0.0;

    // Изменение веса этого типа при полном постоянном прогрессе.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selection")
    double ProgressWeightGain = 0.0;

    bool operator==(const FGirlSaviorExpeditionRoomWeightRule&) const = default;
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorExpeditionTypeTuning
{
    GENERATED_BODY()

    // Тип карточек, к которым относится этот баланс.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    EGirlSaviorExpeditionSelectionProfile Type = EGirlSaviorExpeditionSelectionProfile::ResourceGathering;

    // Базовая длина основного пути в половинах комнаты до прогресса и случайного сдвига.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 BasePathHalfRooms = 18;

    // Множитель сложности в четвертях единицы. Восемь четвертей удваивают базовую сложность.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 MissionMultiplierQuarters = 4;

    // На сколько процентов бюджет сложности растёт при полном постоянном прогрессе.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 ProgressDifficultyPercent = 35;

    // Сколько комнат полный постоянный прогресс добавляет к базовой длине.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 ProgressLengthRooms = 1;

    // Минимум комнат от входа до финального выхода по одной ветке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 MinimumPathLength = 9;

    // Максимум комнат от входа до финального выхода по одной ветке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 MaximumPathLength = 12;

    // Вероятность уменьшить рассчитанную длину на одну комнату.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    double ShortLengthChance = 0.20;

    // При таком или большем случайном числе путь удлиняется на одну комнату.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    double LongLengthThreshold = 0.80;

    // Начальная вероятность добавить боковую комнату в подходящей схеме.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    double PocketBaseChance = 0.20;

    // Прибавка к вероятности боковой комнаты при полном постоянном прогрессе.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    double PocketProgressGain = 0.30;

    // Во сколько раз уменьшается вес уже использованного шаблона.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    double RepeatTemplateWeight = 0.25;

    // Сколько дополнительных элитных встреч допустимо на всём маршруте.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 ExtraEliteCap = 1;

    // Сколько головоломок допустимо на маршруте с учётом обязательных.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 PuzzleCap = 1;

    // Сколько помещений с ловушкой допустимо с учётом смешанных комнат.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 TrapCap = 1;

    // Сколько помещений со смешанной нагрузкой допустимо на маршруте.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation")
    int32 MixedCap = 1;

    // Поправка нормализованной сложности отмеченной рискованной ветки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tier")
    double RiskBranchDifficultyBonus = 0.10;

    // Минимальная ступень обычных врагов. Порядок знакомства с ролями остаётся в схеме.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tier")
    int32 BaselineEnemyTier = 1;

    // С какой нормализованной сложности открывается вторая ступень.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tier")
    double TierTwoThreshold = 1.0 / 3.0;

    // С какой нормализованной сложности открывается третья ступень.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tier")
    double TierThreeThreshold = 2.0 / 3.0;

    // Множители здоровья врагов для ступеней I, II и III по порядку.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tier")
    TArray<double> EnemyHealthScales = {1.0, 1.10, 1.20};

    // Множители физического урона врагов для ступеней I, II и III по порядку.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tier")
    TArray<double> EnemyDamageScales = {1.0, 1.05, 1.10};

    // Базовая численность обычной волны в начале маршрута.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    int32 EarlyWaveTargetCount = 5;

    // Базовая пауза до проверки обычного пополнения в начале маршрута.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves", meta=(Units="s"))
    double EarlyWaveIntervalSeconds = 6.0;

    // Базовая численность обычной волны на позднем участке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    int32 LateWaveTargetCount = 6;

    // Базовая пауза до проверки обычного пополнения на позднем участке.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves", meta=(Units="s"))
    double LateWaveIntervalSeconds = 5.0;

    // Сколько мест добавляется к цели волны при максимальной сложности.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    int32 WaveTargetDifficultyGain = 2;

    // Сколько мест должно освободиться до обычного пополнения.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    int32 WaveRefillVacancies = 2;

    // На сколько секунд максимальная сложность сокращает проверку пополнения.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves", meta=(Units="s"))
    double WaveIntervalDifficultyReductionSeconds = 1.5;

    // Нижняя граница паузы обычного пополнения после поправки на сложность.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves", meta=(Units="s"))
    double MinimumWaveIntervalSeconds = 3.0;

    // Порог сложности, после которого разрешён полный максимальный размер группы.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    double LargeGroupDifficultyThreshold = 0.5;

    // Верхняя граница обычной группы ниже порога сложности.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    int32 SmallGroupMaximumSize = 3;

    // Минимум повторной группы при наличии достаточного числа свободных мест.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    int32 MinimumGroupSize = 1;

    // Верхняя граница группы с учётом меньших ограничений комнаты и подхода.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    int32 MaximumGroupSize = 4;

    // Общая минимальная пауза между фактически выпущенными группами.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves", meta=(Units="s"))
    double MinimumGroupGapSeconds = 3.0;

    // Как часто встреча проверяет готовность волны и ожидающее появление.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves", meta=(Units="s"))
    double WavePollIntervalSeconds = 0.25;

    // Разрешённые роли пополнений. Отмеченные и заранее выставленные враги задаются картой.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    TArray<EGirlSaviorEnemyRole> AllowedWaveRoles = {EGirlSaviorEnemyRole::Pursuer, EGirlSaviorEnemyRole::Shooter, EGirlSaviorEnemyRole::Charger};

    // Разрешает группы из нескольких разных ролей в повторном пополнении.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Waves")
    bool bAllowMixedWaveRecipes = true;

    // Веса типов содержимого при подборе обычного места. Обязательные места берутся из схемы.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generation", meta=(TitleProperty="RoomType"))
    TArray<FGirlSaviorExpeditionRoomWeightRule> RoomWeights;

    bool IsValid() const;
    bool AllowsWaveRecipe(TConstArrayView<EGirlSaviorEnemyRole> Roles) const;
    bool operator==(const FGirlSaviorExpeditionTypeTuning&) const = default;
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorExpeditionTypeSnapshot
{
    GENERATED_BODY()

    // Постоянный ключ профиля. Остаётся тем же после перенастройки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FName ProfileId;

    // Номер набора настроек. Увеличивается после изменения баланса.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    int32 Revision = 0;

    // Полный набор правил, который новая вылазка фиксирует при выходе из Лагеря.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FGirlSaviorExpeditionTypeTuning Tuning;

    bool IsSet() const { return !ProfileId.IsNone() || Revision != 0; }
    bool IsValid() const;
    bool operator==(const FGirlSaviorExpeditionTypeSnapshot&) const = default;
};

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorExpeditionTypeProfile : public UDataAsset
{
    GENERATED_BODY()

public:
    // Настройки типа и номер их редакции. Уже начатый поход хранит собственную копию.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expedition")
    FGirlSaviorExpeditionTypeSnapshot Settings;

    // Заполняет новый профиль исходными значениями выбранного типа.
    UFUNCTION(BlueprintCallable, Category="Expedition")
    void InitializeBaseline(EGirlSaviorExpeditionSelectionProfile Type);

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

namespace GirlSavior::ExpeditionSelection
{
FGirlSaviorExpeditionTypeTuning MakeLegacyExpeditionTypeTuning(EGirlSaviorExpeditionSelectionProfile Type);
FName GetExpeditionTypeProfileId(EGirlSaviorExpeditionSelectionProfile Type);
bool TrySerializeExpeditionTypeSnapshot(const FGirlSaviorExpeditionTypeSnapshot& Snapshot, FString& OutJson);
bool TryDeserializeExpeditionTypeSnapshot(const FString& Json, FGirlSaviorExpeditionTypeSnapshot& OutSnapshot);
}
