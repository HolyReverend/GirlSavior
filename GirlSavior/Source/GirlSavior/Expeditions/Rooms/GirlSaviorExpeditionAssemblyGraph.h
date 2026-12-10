#pragma once

#include "Expeditions/Rooms/GirlSaviorExpeditionSelectionTypes.h"

struct FGirlSaviorExpeditionAssemblyShape;

namespace GirlSavior::ExpeditionAssembly
{
bool ValidateAssemblyGraph(const FGirlSaviorExpeditionAssemblyShape& Shape, EGirlSaviorExpeditionSelectionProfile Profile,
    FName ObjectiveId, FName& OutInvalidSlotId, FString& OutReason, TConstArrayView<FName> RequiredWeaponEncounters = {});
bool HasGatheringRouteBindings(const FGirlSaviorExpeditionAssemblyShape& Shape, FName EarlyCacheId, FName SharedCacheId);
bool CanOpenAssemblyFinalGate(const FGirlSaviorExpeditionAssemblyShape& Shape, EGirlSaviorExpeditionSelectionProfile Profile,
    FName ObjectiveId, const TSet<FName>& CompletedObjectiveIds, TConstArrayView<FName> RequiredWeaponEncounters = {});
}
