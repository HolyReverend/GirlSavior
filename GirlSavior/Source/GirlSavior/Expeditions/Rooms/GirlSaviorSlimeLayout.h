#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorResolvedExpeditionLayout;
struct FGirlSaviorResolvedExpeditionRoom;

struct FGirlSaviorSlimeLayout
{
    // Relative to the room grid center before applying route-to-world yaw.
    FTransform SlimeToRoom = FTransform::Identity;
    FName IncomingOpeningId;
    FName OutgoingOpeningId;
    int32 Tier = 0;
};

namespace GirlSavior::ExpeditionAssembly
{
inline bool IsRuntimeTrapRole(FName Role)
{
    return Role == TEXT("BetrayingFloor") || Role == TEXT("StickySlime") || Role == TEXT("SlipperyFloor") || Role == TEXT("DuckCurse")
        || Role == TEXT("RollingBoulder");
}

bool TryResolveSlimeLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm,
    FGirlSaviorSlimeLayout& OutLayout);

bool TryResolveSlipperyFloorLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm,
    FGirlSaviorSlimeLayout& OutLayout);
bool TryResolveRollingBoulderLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm,
    FGirlSaviorSlimeLayout& OutLayout);
bool TryResolveDuckCurseLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm,
    FGirlSaviorSlimeLayout& OutLayout);
}
