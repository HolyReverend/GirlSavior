#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionAdmission.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionFit.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using EFailure = EGirlSaviorRuntimeExpeditionFailure;
using EGatePurpose = EGirlSaviorExpeditionGatePurpose;
using EInsert = EGirlSaviorRoomInsert;

TArray<FName> AddRouteSection(FGirlSaviorRuntimeExpeditionPlan& Plan,
    TConstArrayView<FGirlSaviorRuntimeExpeditionSlotRule> Rules, const TCHAR* Section, bool bRisk)
{
    TArray<FName> RoomIds;
    RoomIds.Reserve(Rules.Num());
    for (const FGirlSaviorRuntimeExpeditionSlotRule& Rule : Rules)
    {
        const FName RoomId = Rule.RoomId.IsNone()
            ? FName(*FString::Printf(TEXT("Route.%s.%02d"), Section, RoomIds.Num() + 1)) : Rule.RoomId;
        RoomIds.Add(RoomId);
        FGirlSaviorResolvedExpeditionRoom& Room = Plan.Layout.Rooms.AddDefaulted_GetRef();
        Room.SlotId = RoomId;
        Room.RoleId = Rule.RoleId;
        Room.bRiskBranch = bRisk;
        Room.ObjectiveId = Rule.ObjectiveId.IsNone() && Rule.SourceId == Plan.Milestones.ObjectiveSourceId
            ? Plan.Layout.Request.ObjectiveId : Rule.ObjectiveId;
        Plan.RoomBindings.Add({RoomId, Rule.SourceId, {}});
    }
    return RoomIds;
}

void AddRouteConnections(FGirlSaviorRuntimeExpeditionPlan& Plan, TConstArrayView<FName> Path, bool bEndsAtFinalExit = true)
{
    for (int32 Index = 1; Index < Path.Num(); ++Index)
    {
        const FName From = Path[Index - 1];
        const FName To = Path[Index];
        if (Plan.Layout.Connections.ContainsByPredicate([From, To](const FGirlSaviorResolvedExpeditionConnection& Connection)
        {
            return Connection.First.RoomInstanceId == From && Connection.Second.RoomInstanceId == To;
        }))
        {
            continue;
        }
        FGirlSaviorResolvedExpeditionConnection& Connection = Plan.Layout.Connections.AddDefaulted_GetRef();
        const bool bWeaponSearch = Plan.Mode == EGirlSaviorExpeditionMode::WeaponSearch;
        const bool bFinalGate = bEndsAtFinalExit && (bWeaponSearch
            ? Plan.RoomBindings.ContainsByPredicate([&Plan, To](const auto& Binding)
                { return Binding.RoomId == To && Binding.SourceId == Plan.Milestones.ObjectiveSourceId; })
            : Index == Path.Num() - 1);
        Connection.ConnectionId = bFinalGate ? Plan.Milestones.FinalGateId :
            FName(*FString::Printf(TEXT("Route.Link.%02d"), Plan.Layout.Connections.Num()));
        Connection.First.RoomInstanceId = From;
        Connection.Second.RoomInstanceId = To;
        Connection.InsertKind = bFinalGate ? EInsert::Gate : EInsert::Arch;
        Connection.GatePurpose = bFinalGate ? EGatePurpose::Objective : EGatePurpose::None;
    }
}

bool TryAddSpur(FGirlSaviorRuntimeExpeditionPlan& Plan, FName HostSourceId,
    TConstArrayView<FGirlSaviorRuntimeExpeditionSlotRule> Rules, const TCHAR* Section,
    FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics, bool bCompactPocket = false)
{
    const auto* Host = Plan.RoomBindings.FindByPredicate([HostSourceId](const auto& Binding)
        { return Binding.SourceId == HostSourceId; });
    if (HostSourceId.IsNone() || !Host || Rules.IsEmpty())
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Profile, TEXT("Optional branch host or chain is unavailable"), HostSourceId);
    }
    const FName HostRoomId = Host->RoomId;
    auto RoomIds = AddRouteSection(Plan, Rules, Section, false);
    TArray<FName> ConnectionsFromHost = {HostRoomId};
    ConnectionsFromHost.Append(RoomIds);
    const int32 FirstSpurConnection = Plan.Layout.Connections.Num();
    AddRouteConnections(Plan, ConnectionsFromHost, false);
    if (bCompactPocket)
    {
        if (!Plan.Layout.Connections.IsValidIndex(FirstSpurConnection))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Graph,
                TEXT("Compact pocket overlaps an existing itinerary link"), HostRoomId);
        }
        Plan.Layout.Connections[FirstSpurConnection].ConnectionId = TEXT("Route.Pocket");
    }
    Plan.Spurs.Add({HostRoomId, MoveTemp(RoomIds)});
    return true;
}

bool HasScalableSectionCounts(const FGirlSaviorRuntimeExpeditionProfile& Profile, int32 PhysicalRoomCount)
{
    const auto DepthRange = ResolveScalableExpeditionSpurRoomRange(PhysicalRoomCount);
    if (Profile.Spurs.Num() != ResolveScalableExpeditionDeadEndCount(PhysicalRoomCount)
        || Profile.Spurs.ContainsByPredicate([DepthRange](const auto& Spur)
            { return Spur.Rooms.Num() < DepthRange.X || Spur.Rooms.Num() > DepthRange.Y; }))
    {
        return false;
    }
    const int32 RiskExtra = Profile.RiskLeg.Num() - Profile.QuietLeg.Num();
    return PhysicalRoomCount < 44 || Profile.QuietLeg.IsEmpty() || (RiskExtra >= 2 && RiskExtra <= 4);
}

bool HasSeparatedSpurHosts(const FGirlSaviorRuntimeExpeditionPlan& Plan)
{
    TSet<FName> Hosts;
    for (const auto& Spur : Plan.Spurs)
    {
        Hosts.Add(Spur.HostRoomId);
    }
    return Hosts.Num() == Plan.Spurs.Num()
        && !Plan.Layout.Connections.ContainsByPredicate([&Hosts](const auto& Link)
        { return Hosts.Contains(Link.First.RoomInstanceId) && Hosts.Contains(Link.Second.RoomInstanceId); });
}

bool TryComposeRoute(const FGirlSaviorRuntimeExpeditionRequest& Request, const FGirlSaviorRuntimeExpeditionContent& Content,
    FGirlSaviorRuntimeExpeditionPlan& Plan, FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics)
{
    const FGirlSaviorRuntimeExpeditionProfile& Profile = Request.Profile;
    const int32 PhysicalRoomCount = ResolveRuntimeExpeditionRoomCount(Profile.Size, Profile.Mode,
        Request.FirstHeroLevel, Request.Assembly.Budget.Progress.HeroLevel, Request.MaxHeroLevel);
    const int64 SharedRoomCount = int64(Profile.Prefix.Num()) + Profile.Suffix.Num();
    const int64 PrimaryRoomCount = SharedRoomCount + Profile.QuietLeg.Num();
    const bool bSplit = !Profile.RiskLeg.IsEmpty();
    const int64 AlternateRoomCount = bSplit ? SharedRoomCount + Profile.RiskLeg.Num() : 0;
    const bool bHasPocket = !Profile.Pocket.RoleId.IsNone();
    int64 SpurRoomCount = int32(bHasPocket);
    for (const auto& Spur : Profile.Spurs)
    {
        SpurRoomCount += Spur.Rooms.Num();
    }
    if (Profile.ProfileId.IsNone() || Profile.Revision <= 0 || Request.RegionId.IsNone()
        || Request.Assembly.MissionId.IsNone() || Request.Assembly.ObjectiveId.IsNone()
        || Profile.Milestones.StartSourceId.IsNone() || Profile.Milestones.EarlyExitSourceId.IsNone()
        || Profile.Milestones.ObjectiveSourceId.IsNone()
        || Profile.Milestones.FinalExitSourceId.IsNone() || Profile.Milestones.FinalGateId.IsNone()
        || PhysicalRoomCount < 3 || PrimaryRoomCount + Profile.RiskLeg.Num() + SpurRoomCount != PhysicalRoomCount
        || bHasPocket == Profile.PocketHostSourceId.IsNone()
        || (Profile.Size.bScalable ? bHasPocket || !HasScalableSectionCounts(Profile, PhysicalRoomCount) : !Profile.Spurs.IsEmpty())
        || Profile.PuzzleGateRoomSourceId.IsNone() != Profile.PuzzleGateId.IsNone()
        || PrimaryRoomCount != Profile.PrimaryPathRoomCount || AlternateRoomCount != Profile.AlternatePathRoomCount
        || bSplit != !Profile.QuietLeg.IsEmpty() || Profile.Prefix.IsEmpty() || Profile.Suffix.IsEmpty()
        || Request.MaximumAttempts < 1 || Request.MaximumAttempts > 8
        || Request.MaximumPlacementsPerAttempt < 1 || Request.MaximumPlacementsPerAttempt > 256)
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Profile,
            TEXT("Profile identity, section lengths, size policy, or search limits are invalid"), Profile.ProfileId);
    }

    Plan.ProfileId = Profile.ProfileId;
    Plan.ProfileRevision = Profile.Revision;
    Plan.SelectedPhysicalRoomCount = PhysicalRoomCount;
    Plan.AlternatePathRoomCount = Profile.AlternatePathRoomCount;
    Plan.RegionId = Request.RegionId;
    Plan.Mode = Profile.Mode;
    Plan.Catalog = Content.Catalog;
    Plan.ArchClass = Content.ArchClass;
    Plan.GateClass = Content.GateClass;
    Plan.WallCapClass = Content.WallCapClass;
    Plan.Milestones = Profile.Milestones;
    Plan.Layout.CatalogRevision = Content.Revision;
    Plan.Layout.AlgorithmRevision = FGirlSaviorRuntimeExpeditionPlan::CurrentAlgorithmRevision;
    Plan.Layout.Request = Request.Assembly;
    Plan.Layout.GridStepCm = Content.ConnectionRules.GridStepCm;
    Plan.Layout.PathLength = Profile.PrimaryPathRoomCount;
    Plan.Layout.SecondBranchRoomCount = Profile.RiskLeg.Num();

    const TArray<FName> Prefix = AddRouteSection(Plan, Profile.Prefix, TEXT("Prefix"), false);
    const TArray<FName> Quiet = AddRouteSection(Plan, Profile.QuietLeg, TEXT("Quiet"), false);
    const TArray<FName> Risk = AddRouteSection(Plan, Profile.RiskLeg, TEXT("Risk"), true);
    const TArray<FName> Suffix = AddRouteSection(Plan, Profile.Suffix, TEXT("Suffix"), false);
    Plan.PrimaryPath = Prefix;
    Plan.PrimaryPath.Append(Quiet);
    Plan.PrimaryPath.Append(Suffix);
    if (bSplit)
    {
        Plan.AlternatePath = Prefix;
        Plan.AlternatePath.Append(Risk);
        Plan.AlternatePath.Append(Suffix);
    }
    AddRouteConnections(Plan, Plan.PrimaryPath);
    AddRouteConnections(Plan, Plan.AlternatePath);
    if (bHasPocket)
    {
        if (!TryAddSpur(Plan, Profile.PocketHostSourceId, MakeArrayView(&Profile.Pocket, 1), TEXT("Pocket"), Diagnostics, true))
        {
            return false;
        }
    }
    for (int32 Index = 0; Index < Profile.Spurs.Num(); ++Index)
    {
        const auto& Spur = Profile.Spurs[Index];
        const FString Section = FString::Printf(TEXT("Spur.%02d"), Index + 1);
        if (!TryAddSpur(Plan, Spur.HostSourceId, Spur.Rooms, *Section, Diagnostics))
        {
            return false;
        }
    }
    if (Profile.Size.bScalable && !HasSeparatedSpurHosts(Plan))
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Graph,
            TEXT("Scalable optional branch hosts need an intervening room"), Profile.ProfileId);
    }
    if (!Profile.PuzzleGateId.IsNone())
    {
        const auto* Room = Plan.RoomBindings.FindByPredicate([&Profile](const auto& Binding)
        {
            return Binding.SourceId == Profile.PuzzleGateRoomSourceId;
        });
        auto* Link = Room ? Plan.Layout.Connections.FindByPredicate([Room](const auto& Connection)
        {
            return Connection.First.RoomInstanceId == Room->RoomId;
        }) : nullptr;
        if (!Link || Link->InsertKind != EInsert::Arch)
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Profile, TEXT("Puzzle gate passage is unavailable"), Profile.PuzzleGateId);
        }
        Link->ConnectionId = Profile.PuzzleGateId;
        Link->InsertKind = EInsert::Gate;
        Link->GatePurpose = EGatePurpose::Puzzle;
        Plan.PuzzleGateIds.Add(Link->ConnectionId);
    }
    return ValidateRuntimeExpeditionTopology(Plan, Diagnostics);
}

int32 RankGeometry(const FGirlSaviorExpeditionRouteGeometry& Geometry, const FGirlSaviorExpeditionRouteGeometry& Previous)
{
    if (!Previous.IsValid() || (Geometry.Course != Previous.Course && Geometry.Opening != Previous.Opening))
    {
        return 2;
    }
    return Geometry.Course != Previous.Course ? 1 : 0;
}
}

bool TryBuildRuntimeExpeditionPlan(const FGirlSaviorRuntimeExpeditionRequest& Request,
    const FGirlSaviorRuntimeExpeditionContent& Content, FGirlSaviorRuntimeExpeditionPlan& OutPlan,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    OutPlan = {};
    OutDiagnostics = {};
    FGirlSaviorRuntimeExpeditionPlan Skeleton;
    if (!TryComposeRoute(Request, Content, Skeleton, OutDiagnostics)
        || !ValidateRuntimeExpeditionContent(Content, OutDiagnostics))
    {
        return false;
    }
    if (Content.MissionId != Request.Assembly.MissionId || Content.RegionId != Request.RegionId
        || Content.ObjectiveId != Request.Assembly.ObjectiveId || Content.Mode != Request.Profile.Mode
        || Content.Milestones != Request.Profile.Milestones)
    {
        return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency,
            TEXT("Content does not match the frozen mission, region, mode, or required sources"), Request.Assembly.MissionId);
    }

    int32 BestGeometryRank = INDEX_NONE;
    FGirlSaviorRuntimeExpeditionDiagnostics LastRejection;
    for (int32 Attempt = 0; Attempt < Request.MaximumAttempts; ++Attempt)
    {
        FGirlSaviorRuntimeExpeditionPlan Candidate = Skeleton;
        FGirlSaviorRuntimeExpeditionRequest AttemptRequest = Request;
        // The fit stream can change while the accepted record still identifies the original departure seed.
        AttemptRequest.Assembly.Seed = int32(uint32(Request.Assembly.Seed) + uint32(Attempt) * 0x9E3779B9u);
        FGirlSaviorRuntimeExpeditionDiagnostics AttemptDiagnostics;
        const bool bFitted = TryFitRuntimeExpeditionPlan(AttemptRequest, Content, Candidate, AttemptDiagnostics);
        ++OutDiagnostics.Attempts;
        OutDiagnostics.ExaminedPlacements += AttemptDiagnostics.ExaminedPlacements;
        if (!bFitted)
        {
            LastRejection = MoveTemp(AttemptDiagnostics);
            if (LastRejection.Failure == EFailure::Dependency)
            {
                break;
            }
            continue;
        }
        if (!ValidateRuntimeExpeditionPlan(Candidate, Content, AttemptDiagnostics))
        {
            LastRejection = MoveTemp(AttemptDiagnostics);
            continue;
        }
        const int32 GeometryRank = RankGeometry(AttemptDiagnostics.Geometry, Request.PreviousGeometry);
        if (GeometryRank > BestGeometryRank)
        {
            BestGeometryRank = GeometryRank;
            OutPlan = MoveTemp(Candidate);
            OutDiagnostics.Geometry = MoveTemp(AttemptDiagnostics.Geometry);
        }
        if (BestGeometryRank == 2)
        {
            return true;
        }
    }
    if (BestGeometryRank != INDEX_NONE)
    {
        OutDiagnostics.bLimitedVariety = true;
        return true;
    }
    return RejectRuntimeExpedition(OutDiagnostics, LastRejection.Failure, *LastRejection.Reason, LastRejection.SubjectId);
}
}
