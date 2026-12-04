#pragma once

#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace GirlSavior::ExpeditionCheckpoint
{
inline TOptional<EGirlSaviorExpeditionCheckpointTrigger> SelectUpdateCheckpoint(
    bool bRunActive, bool bObjectiveReady, bool bPortalRequested, bool bHasEligibleEntry)
{
    using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;
    if (!bRunActive) { return {}; }
    if (bObjectiveReady) { return ETrigger::ObjectiveCompleted; }
    if (bPortalRequested) { return ETrigger::BeforeRescueActivation; }
    if (bHasEligibleEntry) { return ETrigger::FirstRoomEntry; }
    return {};
}
}
