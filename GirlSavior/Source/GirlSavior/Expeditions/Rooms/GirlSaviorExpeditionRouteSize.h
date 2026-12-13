#pragma once

#include "CoreMinimal.h"

enum class EGirlSaviorExpeditionMode : uint8;

namespace GirlSavior::ExpeditionAssembly
{
inline constexpr int32 MaximumRuntimeExpeditionRooms = 50;
}

struct FGirlSaviorExpeditionRouteSizePolicy
{
    int32 StartingRoomCount = 16;
    int32 SharedRoomLimit = GirlSavior::ExpeditionAssembly::MaximumRuntimeExpeditionRooms;
    int32 CardRoomLimit = GirlSavior::ExpeditionAssembly::MaximumRuntimeExpeditionRooms;
    int32 LengthRatioNumerator = 3;
    int32 LengthRatioDenominator = 2;
    bool bScalable = false;
    TArray<int32> CompatibleRoomCounts;
};

struct FGirlSaviorScalableExpeditionSections
{
    int32 QuietLegRoomCount = 0;
    int32 RiskLegRoomCount = 0;
    TArray<int32> SpurRoomCounts;
};

namespace GirlSavior::ExpeditionAssembly
{
int32 ResolveRuntimeExpeditionRoomCount(const FGirlSaviorExpeditionRouteSizePolicy& Policy,
    EGirlSaviorExpeditionMode Mode, int32 FirstHeroLevel, int32 HeroLevel, int32 MaxHeroLevel);

int32 ResolveScalableExpeditionDeadEndCount(int32 PhysicalRoomCount);
int32 ResolveScalableExpeditionCampfireCount(int32 PhysicalRoomCount);
FIntPoint ResolveScalableExpeditionSpurRoomRange(int32 PhysicalRoomCount);
bool TryAllocateScalableExpeditionSections(int32 PhysicalRoomCount, int32 SharedRoomCount,
    FIntPoint QuietLegRoomRange, int32 Seed, FGirlSaviorScalableExpeditionSections& OutSections);
}
