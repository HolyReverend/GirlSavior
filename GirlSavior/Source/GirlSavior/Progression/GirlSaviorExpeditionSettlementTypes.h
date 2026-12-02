#pragma once

#include "CoreMinimal.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "GirlSaviorExpeditionSettlementTypes.generated.h"

UENUM()
enum class EGirlSaviorExpeditionEnding : uint8
{
    EarlyExit,
    FinalExit,
    Defeated
};

UENUM()
enum class EGirlSaviorExpeditionResultRunType : uint8
{
    Weapon,
    ResourceReplay,
    CombatClear,
    HeroineRescue,
    Hunt
};

UENUM()
enum class EGirlSaviorExpeditionObjectiveKind : uint8
{
    WeaponPickup,
    CombatClear,
    HeroineRescue,
    MarkedEliteDefeat
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionObjectiveSnapshot
{
    GENERATED_BODY()

    UPROPERTY()
    FName ObjectiveId;

    UPROPERTY()
    EGirlSaviorExpeditionObjectiveKind Kind = EGirlSaviorExpeditionObjectiveKind::WeaponPickup;

    UPROPERTY()
    bool bCompleted = false;

    UPROPERTY()
    int32 CurrentCount = INDEX_NONE;

    UPROPERTY()
    int32 TargetCount = INDEX_NONE;

    bool operator==(const FGirlSaviorExpeditionObjectiveSnapshot&) const = default;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionSettlementBagRow
{
    GENERATED_BODY()

    UPROPERTY()
    FName MaterialId;

    UPROPERTY()
    int32 OriginalCount = 0;

    UPROPERTY()
    FGirlSaviorRunFind Find;

    UPROPERTY()
    FText DisplayName;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionSettlementRequest
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid RunId;

    UPROPERTY()
    FName MissionId;

    UPROPERTY()
    FText MissionName;

    UPROPERTY()
    EGirlSaviorExpeditionResultRunType RunType = EGirlSaviorExpeditionResultRunType::Weapon;

    UPROPERTY()
    EGirlSaviorExpeditionEnding Ending = EGirlSaviorExpeditionEnding::EarlyExit;

    UPROPERTY()
    FGirlSaviorExpeditionObjectiveSnapshot Objective;

    UPROPERTY()
    FText DeathCause;

    UPROPERTY()
    TArray<FGirlSaviorExpeditionSettlementBagRow> BagRows;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionSettlementRowResult
{
    GENERATED_BODY()

    UPROPERTY()
    int32 AwardedCount = 0;

    UPROPERTY()
    int32 LostCount = 0;

    UPROPERTY()
    bool bFindDelivered = false;

    UPROPERTY()
    bool bFindLost = false;

    bool operator==(const FGirlSaviorExpeditionSettlementRowResult&) const = default;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionResultReport
{
    GENERATED_BODY()

    UPROPERTY()
    FGirlSaviorExpeditionSettlementRequest Request;

    UPROPERTY()
    TArray<FGirlSaviorExpeditionSettlementRowResult> RowResults;

    UPROPERTY()
    FName NewlyUnlockedWeaponId;
};

inline FGirlSaviorExpeditionSettlementRowResult CalculateExpeditionSettlementRow(
    const FGirlSaviorExpeditionSettlementBagRow& Row, EGirlSaviorExpeditionEnding Ending)
{
    FGirlSaviorExpeditionSettlementRowResult Result;
    const bool bDefeated = Ending == EGirlSaviorExpeditionEnding::Defeated;
    if (Row.MaterialId.IsNone())
    {
        Result.bFindDelivered = !bDefeated;
        Result.bFindLost = bDefeated;
    }
    else
    {
        Result.AwardedCount = bDefeated ? Row.OriginalCount / 2 : Row.OriginalCount;
        Result.LostCount = Row.OriginalCount - Result.AwardedCount;
    }
    return Result;
}
