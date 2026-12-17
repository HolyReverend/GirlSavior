#pragma once

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

#if WITH_DEV_AUTOMATION_TESTS || (UE_BUILD_DEVELOPMENT && !WITH_EDITOR)
namespace GirlSavior::ExpeditionAssembly::Tests
{
struct FRuntimeCheckpointFixture
{
    FGirlSaviorRuntimeExpeditionContent Content;
    FGirlSaviorRuntimeExpeditionPlan Plan;
    FGirlSaviorExpeditionCheckpoint Checkpoint;
    FGirlSaviorExpeditionCheckpointMarker EntryMarker;
    FGirlSaviorExpeditionCheckpoint EarlyCheckpoint;
    FName ClaimedCacheId;
    FName UnopenedCacheId;
};

bool TryMakeRuntimeCheckpointFixture(int32 PhysicalRoomCount, FRuntimeCheckpointFixture& OutFixture,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
bool TryMakeRuntimeVisitFixture(int32 PhysicalRoomCount, const FGirlSaviorExpeditionSpec& Spec,
    bool bIncludeTransferableCargo, bool bCapacityStress, FRuntimeCheckpointFixture& OutFixture,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
}
#endif
