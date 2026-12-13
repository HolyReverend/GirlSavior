#pragma once

#include "Expeditions/Rooms/GirlSaviorExpeditionRouteSize.h"
#include "GirlSaviorRuntimeExpeditionCardSettings.generated.h"

USTRUCT(BlueprintType)
struct FGirlSaviorTableCardSettings
{
    GENERATED_BODY()

    // Минимум комнат на всей карте, включая оба выхода и тупики.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 MinimumRooms = 0;

    // Максимум комнат всей карты для этой карточки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 MaximumRooms = 0;

    // Минимум комнат от старта до финала по каждому пути без тупиков.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 MinimumPath = 0;

    // Максимум комнат от старта до финала по каждому пути без тупиков.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 MaximumPath = 0;

    // Сколько дополнительных пар комнат разрешено добавить по одной на каждую ветку.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 ExtraLegPairs = 0;

    // Вероятность в процентах перенести один тупик на рискованную ветку, если хватает места.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 RiskSpurPercent = 0;

    // Предел дополнительных комнат снабжения без учёта обязательных тайников.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 SupplyLimit = 0;

    // Разрешает испытание с проваливающимся полом.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    bool bAllowFloor = false;

    // Разрешает дополнительную загадку в проходной комнате.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    bool bAllowTransitPuzzle = false;

    // Размеры карт, исключённые до расчёта роста по уровню героя.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    TArray<int32> ExcludedSizes;

    // Очки нагрузки за одно знакомство с врагом.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 IntroductionPoints = 1;

    // Очки нагрузки за встречу с элитным врагом.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 ElitePoints = 5;

    // Очки нагрузки за мини-босса.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 MiniBossPoints = 8;

    // Очки нагрузки за оборону цели.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 DefensePoints = 8;

    // Очки нагрузки за обязательный отряд перед оружейной находкой. Не меняет число врагов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 RequiredEncounterPoints = 3;

    // Доля мини-боссов среди боевых тупиков в процентах. Остальные получают элитного врага.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation", meta=(ClampMin="0", ClampMax="100"))
    int32 MiniBossPercent = 25;

    bool IsValid() const;
    int32 ResolveRoomCount(const FGirlSaviorExpeditionSizeSettings& Scale, EGirlSaviorExpeditionMode Mode,
        bool bResourceReplay, int32 HeroLevel, int32 MaximumLevel) const;
    bool AllowsPaths(int32 Primary, int32 Alternate) const;
};
