#pragma once

#include "Expeditions/Rooms/GirlSaviorExpeditionRouteSize.h"
#include "GirlSaviorRuntimeExpeditionCardSettings.generated.h"

USTRUCT(BlueprintType)
struct FGirlSaviorTableCardSettings
{
    GENERATED_BODY()

    // Lower bound for all physical rooms including optional branches and both exits.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 MinimumRooms = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 MaximumRooms = 0;

    // Lower bound on either complete path from start to final exit, excluding detours.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 MinimumPath = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 MaximumPath = 0;

    // Additional rooms per leg of a split route, paid from surplus after mandatory rooms.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 ExtraLegPairs = 0;

    // Chance to move one detour onto the risk leg when the geometry and budget allow it.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 RiskSpurPercent = 0;

    // Maximum number of extra resource rooms. Mission caches are counted separately.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    int32 SupplyLimit = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    bool bAllowFloor = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    bool bAllowTransitPuzzle = false;

    // Physical room totals excluded before level scaling. Continue keeps the saved layout.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    TArray<int32> ExcludedSizes;

    // Comparison points per authored package, independent of combat tuning.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 IntroductionPoints = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 ElitePoints = 5;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 MiniBossPoints = 8;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation|Load", meta=(ClampMin="0", ClampMax="10000"))
    int32 DefensePoints = 8;

    bool IsValid() const;
    bool AllowsPaths(int32 Primary, int32 Alternate) const;
};
