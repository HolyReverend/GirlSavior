#pragma once

#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRouteSize.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSpur.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"

struct FGirlSaviorRuntimeExpeditionSlotRule
{
    FName RoleId;
    FName SourceId;
    FName RoomId;
    FName ObjectiveId;
};

struct FGirlSaviorRuntimeExpeditionMilestones
{
    TArray<FName> OrderedMilestoneSourceIds;
    FName StartSourceId;
    FName EarlyExitSourceId;
    FName ObjectiveSourceId;
    FName FinalExitSourceId;
    FName FinalGateId;
    bool operator==(const FGirlSaviorRuntimeExpeditionMilestones&) const = default;
};

struct FGirlSaviorRuntimeExpeditionSpurRule
{
    FName HostSourceId;
    TArray<FGirlSaviorRuntimeExpeditionSlotRule> Rooms;
};

struct FGirlSaviorRuntimeExpeditionProfile
{
    FName ProfileId;
    int32 Revision = 0;
    EGirlSaviorExpeditionMode Mode = EGirlSaviorExpeditionMode::LegacyCombat;
    FGirlSaviorExpeditionRouteSizePolicy Size;
    int32 PrimaryPathRoomCount = 0;
    int32 AlternatePathRoomCount = 0;
    TArray<FGirlSaviorRuntimeExpeditionSlotRule> Prefix;
    TArray<FGirlSaviorRuntimeExpeditionSlotRule> QuietLeg;
    TArray<FGirlSaviorRuntimeExpeditionSlotRule> RiskLeg;
    TArray<FGirlSaviorRuntimeExpeditionSlotRule> Suffix;
    FGirlSaviorRuntimeExpeditionMilestones Milestones;
    FGirlSaviorRuntimeExpeditionSlotRule Pocket;
    FName PocketHostSourceId;
    TArray<FGirlSaviorRuntimeExpeditionSpurRule> Spurs;
    FName PuzzleGateRoomSourceId;
    FName PuzzleGateId;
};

struct FGirlSaviorRuntimeExpeditionRequest
{
    FName RegionId;
    FGirlSaviorExpeditionAssemblyRequest Assembly;
    int32 FirstHeroLevel = 1;
    int32 MaxHeroLevel = 1;
    FGirlSaviorRuntimeExpeditionProfile Profile;
    FGirlSaviorExpeditionRouteGeometry PreviousGeometry;
    int32 MaximumAttempts = 8;
    int32 MaximumPlacementsPerAttempt = 256;
};

struct FGirlSaviorRuntimeExpeditionModule
{
    FSoftClassPath ModuleClass;
    FName SourceId;
    FGirlSaviorResolvedExpeditionRoom Payload;
    FIntPoint FootprintInGridSteps = FIntPoint::ZeroValue;
    TArray<int32> AllowedYawQuarterTurns;
    TArray<FGirlSaviorRoomOpening> Openings;
    TArray<FGirlSaviorRoomOpeningSet> AllowedActiveOpeningSets;
    FName RequiredPuzzleGateOpeningId;
    TArray<int32> EligibleYawQuarterTurns;
    TArray<FGirlSaviorRoomOpeningSet> EligibleActiveOpeningSets;
};

struct FGirlSaviorRuntimeExpeditionPayloadBinding
{
    FName RoomId;
    FName SourceId;
    FName FamilyId;
    FName VariantId;
    FSoftObjectPath Definition;
    bool operator==(const FGirlSaviorRuntimeExpeditionPayloadBinding&) const = default;
};

struct FGirlSaviorRuntimeExpeditionContent
{
    FName MissionId;
    FName RegionId;
    FName ObjectiveId;
    EGirlSaviorExpeditionMode Mode = EGirlSaviorExpeditionMode::LegacyCombat;
    FGirlSaviorRuntimeExpeditionMilestones Milestones;
    FSoftObjectPath Catalog;
    int32 Revision = 0;
    FGirlSaviorRoomConnectionRules ConnectionRules;
    FIntPoint MinimumGridCorner = FIntPoint(-200, -200);
    FIntPoint MaximumGridCorner = FIntPoint(200, 200);
    FIntPoint EntryCenterInGridSteps = FIntPoint::ZeroValue;
    bool bRequireEastEntryPassage = false;
    // Occupied rectangles relative to the generated entry socket. Empty for frozen routes.
    TArray<FBox2D> CampReservationsCm;
    TMap<FName, TMap<FName, FIntPoint>> ReservedPassageDirections;
    FSoftClassPath ArchClass;
    FSoftClassPath GateClass;
    FSoftClassPath WallCapClass;
    TArray<FGirlSaviorRuntimeExpeditionModule> Modules;
    TArray<FGirlSaviorRuntimeExpeditionPayloadBinding> CompatiblePayloads;
};

struct FGirlSaviorRuntimeExpeditionRoomBinding
{
    FName RoomId;
    FName SourceId;
    FSoftClassPath ModuleClass;
    bool operator==(const FGirlSaviorRuntimeExpeditionRoomBinding&) const = default;
};

struct FGirlSaviorPathLoad
{
    int32 Mandatory = 0;
    int32 Optional = 0;
    int32 Detours = 0;
};

struct FGirlSaviorRouteLoad
{
    FGirlSaviorPathLoad Early;
    FGirlSaviorPathLoad Primary;
    FGirlSaviorPathLoad Alternate;
    int32 WholeMap = 0;
};

struct FGirlSaviorRuntimeExpeditionPlan
{
    FGirlSaviorRouteLoad Load;
    bool bUsedPlacementReserve = false;
    static constexpr int32 CurrentAlgorithmRevision = 1;

    FName ProfileId;
    int32 ProfileRevision = 0;
    int32 SelectedPhysicalRoomCount = 0;
    int32 AlternatePathRoomCount = 0;
    FName RegionId;
    EGirlSaviorExpeditionMode Mode = EGirlSaviorExpeditionMode::LegacyCombat;
    FSoftObjectPath Catalog;
    FSoftClassPath ArchClass;
    FSoftClassPath GateClass;
    FSoftClassPath WallCapClass;
    FGirlSaviorResolvedExpeditionLayout Layout;
    TArray<FName> PrimaryPath;
    TArray<FName> AlternatePath;
    TArray<FGirlSaviorRuntimeExpeditionSpur> Spurs;
    TSet<FName> PuzzleGateIds;
    TArray<FGirlSaviorRuntimeExpeditionRoomBinding> RoomBindings;
    FGirlSaviorRuntimeExpeditionMilestones Milestones;
};

enum class EGirlSaviorRuntimeExpeditionFailure : uint8
{
    None,
    Profile,
    Graph,
    Dependency,
    Placement,
    PlacementLimit,
    Progression,
};

struct FGirlSaviorRuntimeExpeditionDiagnostics
{
    EGirlSaviorRuntimeExpeditionFailure Failure = EGirlSaviorRuntimeExpeditionFailure::None;
    FName SubjectId;
    FString Reason;
    int32 Attempts = 0;
    int32 ExaminedPlacements = 0;
    FGirlSaviorExpeditionRouteGeometry Geometry;
    bool bLimitedVariety = false;
};

namespace GirlSavior::ExpeditionAssembly
{
GIRLSAVIOR_API bool TryBuildRuntimeExpeditionPlan(const FGirlSaviorRuntimeExpeditionRequest& Request,
    const FGirlSaviorRuntimeExpeditionContent& Content, FGirlSaviorRuntimeExpeditionPlan& OutPlan,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
GIRLSAVIOR_API bool ValidateRuntimeExpeditionPlan(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const FGirlSaviorRuntimeExpeditionContent& Content, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics);
}
