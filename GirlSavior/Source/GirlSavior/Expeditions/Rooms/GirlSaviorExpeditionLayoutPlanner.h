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
    static constexpr int32 FiniteEncounterAlgorithmRevision = 3;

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

enum class EGirlSaviorExpeditionAssemblyFailure : uint8
{
    None,
    Catalog,
    NoShapeForLength,
    NoCompatiblePlacement,
    AttemptLimit,
    ResolvedRecord,
};

struct FGirlSaviorExpeditionAssemblyDiagnostics
{
    EGirlSaviorExpeditionAssemblyFailure Failure = EGirlSaviorExpeditionAssemblyFailure::None;
    FName ShapeId;
    FName SlotId;
    FString Reason;
    int32 RequestedPathLength = 0;
    int32 Attempts = 0;
    int32 ExaminedPlacements = 0;
    int32 Backtracks = 0;
    FGirlSaviorExpeditionRouteGeometry Geometry;
    bool bLimitedVariety = false;
};

namespace GirlSavior::ExpeditionAssembly
{
bool ValidateExpeditionTypeForAssembly(const FGirlSaviorExpeditionTypeSnapshot& TypeSnapshot,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FString& OutReason);
int32 ResolveRequestedExpeditionPathLength(const UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    const FGirlSaviorExpeditionAssemblyRequest& Request);
bool TryResolveRuntimeSlotPayload(const FGirlSaviorExpeditionAssemblyRequest& Request,
    const FGirlSaviorExpeditionAssemblySlot& Slot, const FGirlSaviorExpeditionAssemblyVariant& Variant,
    const FGirlSaviorExpeditionAssemblyTemplate& Module, FGirlSaviorResolvedExpeditionRoom& OutRoom);
bool TryResolveRuntimeSlotPuzzle(const UGirlSaviorRoomConnectionStandard& Standard,
    const FGirlSaviorExpeditionAssemblySlot& Slot, const FGirlSaviorExpeditionAssemblyVariant& Variant,
    const FGirlSaviorExpeditionAssemblyTemplate& Module, const FGirlSaviorResolvedExpeditionRoom& Room,
    TConstArrayView<FGirlSaviorResolvedExpeditionConnection> Links, FGirlSaviorResolvedExpeditionPuzzle& OutPuzzle);
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
GIRLSAVIOR_API bool TryBuildExpeditionLayout(const FGirlSaviorExpeditionAssemblyRequest& Request,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FGirlSaviorResolvedExpeditionLayout& OutLayout,
    FGirlSaviorExpeditionAssemblyDiagnostics& OutDiagnostics);
GIRLSAVIOR_API bool TryBuildExpeditionLayout(const FGirlSaviorExpeditionAssemblyRequest& Request,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FGirlSaviorResolvedExpeditionLayout& OutLayout,
    FGirlSaviorExpeditionAssemblyDiagnostics& OutDiagnostics, const FGirlSaviorExpeditionRouteGeometry* PreviousGeometry,
    TFunctionRef<bool(const FGirlSaviorResolvedExpeditionLayout&)> IsAdmissible);
#endif
GIRLSAVIOR_API bool ValidateResolvedExpeditionLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FGirlSaviorExpeditionAssemblyDiagnostics& OutDiagnostics);
}
