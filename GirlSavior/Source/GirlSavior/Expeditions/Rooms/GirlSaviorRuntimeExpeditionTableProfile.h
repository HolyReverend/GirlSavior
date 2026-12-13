#pragma once

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"

struct FGirlSaviorExpeditionCheckpoint;

namespace GirlSavior::ExpeditionAssembly
{
struct FTableRouteTurns
{
    int32 Main = 0;
    int32 Alternate = 0;
    int32 BentSpurs = 0;
    int32 Junctions = 0;
    int32 LongestStraight = 0;
    int32 LongestRepeat = 0;

    bool SupportsRoute(const FGirlSaviorRuntimeExpeditionPlan& Plan) const
    {
        const int32 Branches = Plan.Spurs.Num();
        return Main > 0 && (Plan.AlternatePath.IsEmpty() || Alternate > 0)
            && (Branches < 2 || (Junctions > 0 && BentSpurs >= (Branches + 1) / 2));
    }
};

struct FTableCombatDensity
{
    int32 LargeRooms = 0;
    int32 CombatRooms = 0;
    int32 OrdinaryRooms = 0;
    int32 Challenges = 0;
    bool HasMajority() const { return 2 * CombatRooms > LargeRooms; }
};

FTableCombatDensity MeasureTableCombatDensity(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, TConstArrayView<FName> Path = {});

FGirlSaviorRouteLoad MeasureTableRouteLoad(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorTableCardSettings& Settings);

FTableRouteTurns MeasureTableRouteTurns(const FGirlSaviorRuntimeExpeditionPlan& Plan);

bool IsSupportedRuntimeTableCatalog(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, EGirlSaviorExpeditionMode Mode);

bool TryBuildTableExpedition(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request, int32 MaximumLevel, bool bReplayForResources,
    const FGirlSaviorExpeditionRouteGeometry* PreviousGeometry, FGirlSaviorRuntimeExpeditionPlan& OutPlan,
    FGirlSaviorRuntimeExpeditionContent& OutContent, TOptional<FGirlSaviorResolvedExpeditionPuzzle>& OutPuzzle,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
bool TryBuildCompactRuntimeExpedition(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request, int32 RequestedPathLength,
    const FGirlSaviorExpeditionRouteGeometry* PreviousGeometry, FGirlSaviorRuntimeExpeditionPlan& OutPlan,
    FGirlSaviorRuntimeExpeditionContent& OutContent, TOptional<FGirlSaviorResolvedExpeditionPuzzle>& OutPuzzle,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);

#endif

bool TryReadRuntimeExpeditionContent(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionCheckpoint& Checkpoint, FGirlSaviorRuntimeExpeditionContent& OutContent,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
}
