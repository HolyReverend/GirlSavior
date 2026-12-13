#pragma once

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"

#if !UE_BUILD_SHIPPING
namespace GirlSavior::ExpeditionAssembly
{
enum class ERuntimeExpeditionLongProfileStatus : uint8
{
    UnsupportedRoomCount,
    CatalogUnavailable,
    GeometryRejected,
    GeometryFitPayloadsUnqualified,
};

// The returned plan is evidence of module fit. It has no qualified world or gameplay bindings.
ERuntimeExpeditionLongProfileStatus BuildRuntimeExpeditionLongGeometryWitness(int32 Seed,
    FGirlSaviorRuntimeExpeditionPlan& OutPlan, FString& OutFailureReason, int32 PhysicalRoomCount = 50);
}
#endif
