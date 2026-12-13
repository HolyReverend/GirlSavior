#pragma once

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"

struct FGirlSaviorRuntimeExpeditionContent;
struct FGirlSaviorRuntimeExpeditionPlan;

struct FGirlSaviorExpeditionLayoutSource
{
    FName RoomId;
    FName Kind;
    FName SourceId;
    bool operator==(const FGirlSaviorExpeditionLayoutSource&) const = default;
};

struct FGirlSaviorExpeditionLayoutRecord
{
    FGuid RunId;
    FSoftObjectPath Destination;
    FSoftObjectPath Catalog;
    bool bFixedPuzzleFixture = false;
    FString FixtureReason;
    int32 RequestedPathLength = 0;
    FName EntryRoomId;
    FName EntryMarkerId;
    FName EntryConnectionId;
    FGirlSaviorRoomOpeningRef EntryOpening;
    TArray<FGirlSaviorExpeditionLayoutSource> Sources;
    FGirlSaviorResolvedExpeditionLayout Layout;
    TSharedPtr<const FGirlSaviorRuntimeExpeditionPlan> RuntimePlan;
    TSharedPtr<const FGirlSaviorRuntimeExpeditionContent> RuntimeContent;
};
