#pragma once

#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"

struct FGirlSaviorExpeditionLayoutSource
{
    FName RoomId;
    FName Kind;
    FName SourceId;
    bool operator==(const FGirlSaviorExpeditionLayoutSource&) const = default;
};

struct FGirlSaviorExpeditionLayoutRecord
{
    static constexpr int32 CurrentSchemaVersion = 2;

    // Wire version observed when decoding. New exports always use CurrentSchemaVersion.
    int32 SchemaVersion = CurrentSchemaVersion;
    FGuid RunId;
    FSoftObjectPath Destination;
    FSoftObjectPath Catalog;
    bool bAuthoredFallback = false;
    FString FallbackReason;
    int32 RequestedPathLength = 0;
    FName EntryRoomId;
    FName EntryMarkerId;
    FName EntryConnectionId;
    FGirlSaviorRoomOpeningRef EntryOpening;
    TArray<FGirlSaviorExpeditionLayoutSource> Sources;
    FGirlSaviorResolvedExpeditionLayout Layout;
};

namespace GirlSavior::ExpeditionAssembly
{
GIRLSAVIOR_API bool TrySerializeLayoutRecord(const FGirlSaviorExpeditionLayoutRecord& Record, FString& OutJson, FString& OutError);
GIRLSAVIOR_API bool TryDeserializeLayoutRecord(const FString& Json, FGirlSaviorExpeditionLayoutRecord& OutRecord, FString& OutError);
GIRLSAVIOR_API void ExportDevelopmentLayoutRecord(const FGirlSaviorExpeditionLayoutRecord& Record);

#if !UE_BUILD_SHIPPING
GIRLSAVIOR_API FString GetDevelopmentLayoutRecordPath(FGuid RunId);
#endif
}
