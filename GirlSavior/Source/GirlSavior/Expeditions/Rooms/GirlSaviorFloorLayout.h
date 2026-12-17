#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorResolvedExpeditionLayout;
struct FGirlSaviorResolvedExpeditionRoom;

struct FGirlSaviorFloorLayout
{
    // Relative to the room grid center before applying route-to-world yaw.
    FTransform FloorToRoom = FTransform::Identity;
    FName IncomingOpeningId;
    FName OutgoingOpeningId;
    int32 Tier = 0;
};

namespace GirlSavior::ExpeditionAssembly
{
bool TryResolveFloorLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm, bool bQualifiedPursuerRamp,
    FGirlSaviorFloorLayout& OutLayout);
}
