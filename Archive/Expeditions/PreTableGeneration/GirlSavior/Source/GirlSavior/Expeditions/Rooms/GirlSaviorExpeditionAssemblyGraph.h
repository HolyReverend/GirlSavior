#pragma once

#include "Expeditions/Rooms/GirlSaviorExpeditionSelectionTypes.h"

struct FGirlSaviorExpeditionAssemblyShape;
class UGirlSaviorExpeditionAssemblyCatalog;

namespace GirlSavior::ExpeditionAssembly
{
bool ValidateAssemblyGraph(const FGirlSaviorExpeditionAssemblyShape& Shape, EGirlSaviorExpeditionSelectionProfile Profile,
    FName ObjectiveId, FName& OutInvalidSlotId, FString& OutReason, TConstArrayView<FName> RequiredWeaponEncounters = {});
bool ValidateExpandedAssemblyGraph(const FGirlSaviorExpeditionAssemblyShape& Shape,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FName& OutInvalidSlotId, FString& OutReason);
bool HasValidExpandedRoomCounts(const FGirlSaviorExpeditionAssemblyShape& Shape, bool bHasPocket);
bool IsSmallTransitionRole(FName RoleId);
bool HasGatheringRouteBindings(const FGirlSaviorExpeditionAssemblyShape& Shape, FName EarlyCacheId, FName SharedCacheId);
bool CanOpenAssemblyFinalGate(const FGirlSaviorExpeditionAssemblyShape& Shape, EGirlSaviorExpeditionSelectionProfile Profile,
    FName ObjectiveId, const TSet<FName>& CompletedObjectiveIds, TConstArrayView<FName> RequiredWeaponEncounters = {});
}
