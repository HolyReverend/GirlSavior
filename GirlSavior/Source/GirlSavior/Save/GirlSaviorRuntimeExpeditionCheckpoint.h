#pragma once

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace GirlSavior::ExpeditionAssembly
{
// Shared projection for Table routes and isolated fixed puzzle fixtures. Preserve visits and open gates by ID.
FGirlSaviorResolvedExpeditionRoom RestoreRoomPlacement(const FGirlSaviorExpeditionCheckpointRoom& Row);
void WriteCheckpointPlacements(const FGirlSaviorResolvedExpeditionLayout& Layout, FGirlSaviorExpeditionCheckpointRoute& Route);
FGirlSaviorResolvedExpeditionLayout RestoreRoomLayout(const FGirlSaviorExpeditionCheckpoint& Checkpoint, FName ObjectiveId);
FGirlSaviorExpeditionCheckpointAssembly CaptureAssembly(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FSoftObjectPath& Catalog, const FGirlSaviorExpeditionCheckpointMarker& EntryMarker);

// Builds the frozen binding before the destination has staged live loot and gate state.
bool TryBindRuntimeExpeditionCheckpointRoute(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const FGirlSaviorRuntimeExpeditionContent& Content, const FGirlSaviorExpeditionCheckpointMarker& EntryMarker,
    FGirlSaviorExpeditionCheckpoint& InOutCheckpoint, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics,
    const TArray<FGirlSaviorMaterialAward>& SideRewardBasis = {});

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
