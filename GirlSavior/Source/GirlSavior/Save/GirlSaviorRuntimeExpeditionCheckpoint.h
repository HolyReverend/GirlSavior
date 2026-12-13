#pragma once

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace GirlSavior::ExpeditionAssembly
{
// Builds the frozen binding before the destination has staged live loot and gate state.
bool TryBindRuntimeExpeditionCheckpointRoute(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const FGirlSaviorRuntimeExpeditionContent& Content, const FGirlSaviorExpeditionCheckpointMarker& EntryMarker,
    FGirlSaviorExpeditionCheckpoint& InOutCheckpoint, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);

// Copies immutable layout fields into a checkpoint staged by the gameplay owners.
bool TryCaptureRuntimeExpeditionRoute(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const FGirlSaviorRuntimeExpeditionContent& Content, const FGirlSaviorExpeditionCheckpointMarker& EntryMarker,
    FGirlSaviorExpeditionCheckpoint& InOutCheckpoint, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);

bool HasValidRuntimeExpeditionCheckpointRoute(const FGirlSaviorExpeditionCheckpoint& Checkpoint);

// Resolves the frozen route against the caller's trusted compatible content snapshot.
bool TryRestoreRuntimeExpeditionRoute(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    const FSoftObjectPath& ExpectedDestinationMap, const FGirlSaviorRuntimeExpeditionContent& Content,
    FGirlSaviorRuntimeExpeditionPlan& OutPlan, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
}
