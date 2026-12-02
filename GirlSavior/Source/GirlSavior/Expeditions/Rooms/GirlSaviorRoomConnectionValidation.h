#pragma once

#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"

GIRLSAVIOR_API bool TryCalculateJoinedRoomTransform(
    const AGirlSaviorExpeditionRoomModule& FixedRoom, FName FixedOpeningId,
    const AGirlSaviorExpeditionRoomModule& CandidateRoom, FName CandidateOpeningId,
    int32 CandidateYawQuarterTurns, const UGirlSaviorRoomConnectionStandard& Standard,
    FTransform& OutCandidateTransform);

GIRLSAVIOR_API bool ValidateRoomConnectionLayout(const AGirlSaviorRoomConnectionLayout& Layout, TArray<FString>& OutErrors);
