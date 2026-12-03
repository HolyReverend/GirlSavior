#pragma once

#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"

struct FGirlSaviorRoomOpeningGeometry
{
    FIntPoint Threshold = FIntPoint::ZeroValue;
    FIntPoint Normal = FIntPoint::ZeroValue;
};

namespace GirlSavior::RoomConnection
{
GIRLSAVIOR_API bool TryResolveOpeningGeometry(FIntPoint Footprint, FIntPoint GridCenter, int32 YawQuarterTurns,
    const FGirlSaviorRoomOpening& Opening, const UGirlSaviorRoomConnectionStandard& Standard,
    FGirlSaviorRoomOpeningGeometry& OutGeometry);
GIRLSAVIOR_API bool IsEntryMarkerValid(const FGirlSaviorRoomOpening& Opening, FIntPoint Footprint,
    const UGirlSaviorRoomConnectionStandard& Standard);
GIRLSAVIOR_API FIntPoint RotateFootprint(FIntPoint Footprint, int32 YawQuarterTurns);
GIRLSAVIOR_API bool FootprintsOverlap(FIntPoint FirstCenter, FIntPoint FirstWorldFootprint,
    FIntPoint SecondCenter, FIntPoint SecondWorldFootprint);
}

GIRLSAVIOR_API bool TryCalculateJoinedRoomTransform(
    const AGirlSaviorExpeditionRoomModule& FixedRoom, FName FixedOpeningId,
    const AGirlSaviorExpeditionRoomModule& CandidateRoom, FName CandidateOpeningId,
    int32 CandidateYawQuarterTurns, const UGirlSaviorRoomConnectionStandard& Standard,
    FTransform& OutCandidateTransform);

GIRLSAVIOR_API bool ValidateRoomConnectionLayout(const AGirlSaviorRoomConnectionLayout& Layout, TArray<FString>& OutErrors);
