#pragma once

#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"

class AGirlSaviorCombatDoor;

struct GIRLSAVIOR_API FGirlSaviorRoomConnectionRules
{
    FName FormatId = TEXT("Connections.Standard");
    double GridStepCm = 200.0;
    double ClearWidthCm = 340.0;
    double ClearHeightCm = 300.0;
    double LandingDepthCm = 400.0;
    double InsertDepthPerSideCm = 60.0;
    double InsertJambReserveCm = 30.0;
    double InsertLintelReserveCm = 30.0;

    static FGirlSaviorRoomConnectionRules FromStandard(const UGirlSaviorRoomConnectionStandard& Standard);
    bool IsConfigurationValid() const;
};

struct FGirlSaviorRoomOpeningGeometry
{
    FIntPoint Threshold = FIntPoint::ZeroValue;
    FIntPoint Normal = FIntPoint::ZeroValue;
};

namespace GirlSavior::RoomConnection
{
bool IsSupportedInsert(EGirlSaviorRoomInsert Kind);
bool AllowsTwoWayPassage(const FGirlSaviorRoomOpening& Opening, EGirlSaviorRoomInsert Kind);
GIRLSAVIOR_API bool TryResolveClosedRoomConnectionGate(const AGirlSaviorRoomConnectionLayout& Layout,
    const TMap<FName, const AGirlSaviorExpeditionRoomModule*>& ModulesById, FName GateId, FName FromId, FName ToId,
    FName OtherAllowedGateId, AGirlSaviorCombatDoor*& OutGate, FText& OutError);
GIRLSAVIOR_API bool TryResolveOpeningGeometry(FIntPoint Footprint, FIntPoint GridCenter, int32 YawQuarterTurns,
    const FGirlSaviorRoomOpening& Opening, const UGirlSaviorRoomConnectionStandard& Standard,
    FGirlSaviorRoomOpeningGeometry& OutGeometry);
GIRLSAVIOR_API bool IsEntryMarkerValid(const FGirlSaviorRoomOpening& Opening, FIntPoint Footprint,
    const UGirlSaviorRoomConnectionStandard& Standard);
GIRLSAVIOR_API bool TryResolveOpeningGeometry(FIntPoint Footprint, FIntPoint GridCenter, int32 YawQuarterTurns,
    const FGirlSaviorRoomOpening& Opening, const FGirlSaviorRoomConnectionRules& Rules,
    FGirlSaviorRoomOpeningGeometry& OutGeometry);
GIRLSAVIOR_API bool IsEntryMarkerValid(const FGirlSaviorRoomOpening& Opening, FIntPoint Footprint,
    const FGirlSaviorRoomConnectionRules& Rules);
GIRLSAVIOR_API bool IsGridCenterSupported(FIntPoint GridCenter);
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
