#pragma once

#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRouteGeometry.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Progression/GirlSaviorProgressionItems.h"

struct FGirlSaviorExpeditionAssemblyRequest
{
    FName MissionId;
    FName ObjectiveId;
    int32 Seed = 0;
    FGirlSaviorExpeditionLaunchBudget Budget;
    FGirlSaviorExpeditionEligibilityFacts Eligibility;
};

struct FGirlSaviorResolvedExpeditionRoom
{
    FName SlotId;
    FName TemplateId;
    FName VariantId;
    FName RoleId;
    FName ObjectiveId;
    FIntPoint GridCenter = FIntPoint::ZeroValue;
    int32 YawQuarterTurns = 0;
    bool bRiskBranch = false;
    TArray<FName> ActiveOpeningIds;
    FSoftObjectPath WaveProfile;
    FSoftObjectPath ActiveRescueWaveProfile;
    int32 ClosedGateApproaches = 0;
    FGirlSaviorResolvedWaveSettings WaveSettings;
    TArray<EGirlSaviorEnemyRole> FiniteEncounterRoles;
    bool operator==(const FGirlSaviorResolvedExpeditionRoom&) const = default;
};

struct FGirlSaviorResolvedExpeditionConnection
{
    FName ConnectionId;
    FGirlSaviorRoomOpeningRef First;
    FGirlSaviorRoomOpeningRef Second;
    EGirlSaviorRoomInsert InsertKind = EGirlSaviorRoomInsert::Arch;
    EGirlSaviorExpeditionGatePurpose GatePurpose = EGirlSaviorExpeditionGatePurpose::None;
    bool operator==(const FGirlSaviorResolvedExpeditionConnection&) const = default;
};

struct FGirlSaviorResolvedExpeditionPuzzle
{
    FName RoomId;
    FName PuzzleId;
    FName FamilyId;
    FName VariantId;
    FName GateConnectionId;
    FName CacheId;
    EGirlSaviorExpeditionPuzzleRole Role = EGirlSaviorExpeditionPuzzleRole::None;
    int32 Tier = 0;
    FSoftObjectPath Definition;
    TArray<FName> InputOrder;
    TArray<FGirlSaviorMaterialAward> Awards;
    bool operator==(const FGirlSaviorResolvedExpeditionPuzzle&) const = default;
};

struct FGirlSaviorResolvedExpeditionLayout
{
    int32 CatalogRevision = 0;
    int32 AlgorithmRevision = 1;
    FGirlSaviorExpeditionAssemblyRequest Request;
    FName ShapeId;
    double GridStepCm = 0.0;
    int32 PathLength = 0;
    int32 SecondBranchRoomCount = 0;
    bool bPocketRequested = false;
    bool bHasPocket = false;
    TArray<FGirlSaviorResolvedExpeditionRoom> Rooms;
    TArray<FGirlSaviorResolvedExpeditionConnection> Connections;
    TArray<FGirlSaviorRoomOpeningRef> WallCaps;
    TOptional<FGirlSaviorResolvedExpeditionPuzzle> Puzzle;
};

namespace GirlSavior::ExpeditionAssembly
{
bool TryResolveRuntimeSlotPayload(const FGirlSaviorExpeditionAssemblyRequest& Request,
    const FGirlSaviorExpeditionAssemblySlot& Slot, const FGirlSaviorExpeditionAssemblyVariant& Variant,
    const FGirlSaviorExpeditionAssemblyTemplate& Module, FGirlSaviorResolvedExpeditionRoom& OutRoom);
bool TryResolveRuntimeSlotPuzzle(const UGirlSaviorRoomConnectionStandard& Standard,
    const FGirlSaviorExpeditionAssemblySlot& Slot, const FGirlSaviorExpeditionAssemblyVariant& Variant,
    const FGirlSaviorExpeditionAssemblyTemplate& Module, const FGirlSaviorResolvedExpeditionRoom& Room,
    TConstArrayView<FGirlSaviorResolvedExpeditionConnection> Links, FGirlSaviorResolvedExpeditionPuzzle& OutPuzzle);
}
