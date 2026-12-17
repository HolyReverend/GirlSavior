#pragma once

#include "CoreMinimal.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "GirlSaviorCampaignVisits.generated.h"

class UDataTable;
class UGirlSaviorCampDefinition;
struct FGirlSaviorCampaignState;
struct FGirlSaviorRuntimeExpeditionContent;
struct FGirlSaviorExpeditionRouteGeometry;

enum class EGirlSaviorVisitEvent : uint8 { Begin, Suspend, Resume, Abandon, Settle };

struct FGirlSaviorVisitDoor
{
    FName DoorId;
    FName MissionId;
    FName RegionId;
    FName LocationId;
    EGirlSaviorExpeditionResultRunType Mode = EGirlSaviorExpeditionResultRunType::Weapon;

    bool operator==(const FGirlSaviorVisitDoor&) const = default;
    bool Matches(const FGirlSaviorExpeditionCheckpoint& Point) const;
};

struct FGirlSaviorVisitKey
{
    FGirlSaviorVisitDoor Door;
    FGuid RunId;
    int32 Number = 0;
    bool operator==(const FGirlSaviorVisitKey&) const = default;
};

struct FGirlSaviorVisitIntent
{
    FGuid CampaignId;
    int64 ExpectedGeneration = 0;
    FGirlSaviorVisitKey Visit;
    FGuid OperationId;
};

struct FGirlSaviorVisitTerminalSnapshot
{
    FGirlSaviorRunLootSnapshot Loot;
    FGirlSaviorExpeditionObjectiveSnapshot Objective;
    FGirlSaviorExpeditionExperienceReceipt Experience;
    double Health = 0.;
    double MaximumHealth = 0.;
    const UDataTable* MaterialTable = nullptr;
};

enum class EGirlSaviorVisitAvailability : uint8 { Locked, Available, Active, Suspended, Completed, Unavailable };

struct FGirlSaviorDoorProjection
{
    EGirlSaviorVisitAvailability Availability = EGirlSaviorVisitAvailability::Unavailable;
    FGirlSaviorVisitDoor Door;
    FGuid CampaignId;
    int64 Generation = 0;
    FGuid RunId;
    int32 VisitNumber = 0;
    FGirlSaviorExpeditionObjectiveSnapshot Objective;
    FGirlSaviorExpeditionCheckpointMarker Marker;
    bool bPendingTransfer = false;
};

struct FGirlSaviorVisitCredit
{
    FName SourceId;
    FName MaterialId;
    int32 Units = 0;
    int64 Experience = 0;
};

struct FGirlSaviorVisitReceipt
{
    FGirlSaviorVisitKey Visit;
    FGuid OperationId;
    EGirlSaviorVisitEvent Event = EGirlSaviorVisitEvent::Begin;
    FString Digest;
    FString RouteDigest;
    FString MissionLabel;
    int64 Generation = 0;
    int64 EnemyExperience = 0;
    TMap<FName, int32> Materials;
    TArray<FName> PaidCaches;
    TArray<FGirlSaviorVisitCredit> Credits;
    FName DeliveredRequest;
    bool bAcknowledged = false;
};

struct FGirlSaviorSuspendedVisit
{
    FGirlSaviorVisitKey Visit;
    FGirlSaviorExpeditionCheckpoint Checkpoint;
    FString PayloadHash;
    int32 PayloadSize = 0;
};

struct FGirlSaviorVisitLoadout
{
    double MaximumHealth = 0.;
    double MaximumHealthMultiplier = 1.;
    TArray<FGirlSaviorExpeditionCheckpointWeapon> WeaponSlots;
    int32 ActiveWeaponSlot = INDEX_NONE;
    TArray<FGirlSaviorExpeditionCheckpointSupportSlot> SupportSlots;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorCampaignVisits
{
    GENERATED_BODY()

    // All fields are value records. The custom serializer bounds every collection before allocation.
    static constexpr int32 MaxDoors = 64;
    static constexpr int32 MaxReceipts = 262144;
    TArray<FString> ReceiptPageHashes;
    FGirlSaviorVisitKey Active;
    FName CampApproach;
    double CurrentHealth = 0.;
    TArray<FGirlSaviorSuspendedVisit> Suspended;
    TArray<FGirlSaviorVisitReceipt> Receipts;

    bool Serialize(FArchive& Ar);
    bool Identical(const FGirlSaviorCampaignVisits* Other, uint32 PortFlags) const;
    const FGirlSaviorSuspendedVisit* FindDoor(FName DoorId) const;
    const FGirlSaviorVisitReceipt* FindReceipt(FGuid RunId, int32 Number, EGirlSaviorVisitEvent Event) const;
    const FGirlSaviorVisitReceipt* PendingTransfer() const;
    bool HasRun(FGuid RunId) const;
    bool HasDeliveredRequest(FGuid RunId) const;
    FGuid FindRequestReservation(FName RequestId, const FGirlSaviorExpeditionCheckpoint* ActiveCheckpoint) const;
    bool DescribeDeposit(const FGirlSaviorExpeditionCheckpoint& Point, FName OrdinaryMaterial,
        FGirlSaviorVisitReceipt& Out) const;
    bool IsValid(const FGirlSaviorCampaignState& State) const;
};

template<> struct TStructOpsTypeTraits<FGirlSaviorCampaignVisits> : TStructOpsTypeTraitsBase2<FGirlSaviorCampaignVisits>
{
    enum { WithSerializer = true, WithIdentical = true, WithCopy = true };
};

namespace GirlSavior::Visits
{
void SerializeReceipt(FArchive& Ar, FGirlSaviorVisitReceipt& Row);
bool ResolveDoor(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampaignState& State, FName MissionId,
    FGirlSaviorVisitDoor& OutDoor, FText& Error);
bool RestoreAgainstContent(const FGirlSaviorExpeditionCheckpoint& Point,
    const FGirlSaviorRuntimeExpeditionContent& Content, FText& Error);
FString CheckpointDigest(const FGirlSaviorExpeditionCheckpoint& Point);
#if WITH_DEV_AUTOMATION_TESTS || (UE_BUILD_DEVELOPMENT && !WITH_EDITOR)
bool AppendCapacityRecord(FGirlSaviorCampaignState& State, FGuid CampaignId, const FGirlSaviorVisitDoor& Door,
    const FGirlSaviorExpeditionCheckpoint& Early, const FGirlSaviorExpeditionRouteGeometry& Geometry, const FString& Label);
#endif
}
