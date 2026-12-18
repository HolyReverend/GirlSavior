#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionAdmission.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"
#include "Expeditions/Rooms/GirlSaviorFloorLayout.h"

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionChallengeRules.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using EFailure = EGirlSaviorRuntimeExpeditionFailure;
using EGatePurpose = EGirlSaviorExpeditionGatePurpose;
using EInsert = EGirlSaviorRoomInsert;
using FRoom = FGirlSaviorResolvedExpeditionRoom;
using FModule = FGirlSaviorRuntimeExpeditionModule;
using FOpening = FGirlSaviorRoomOpening;
using FOpeningRef = FGirlSaviorRoomOpeningRef;
using FConnection = FGirlSaviorResolvedExpeditionConnection;
using FOpeningGeometry = FGirlSaviorRoomOpeningGeometry;
using FNeighbors = TMap<FName, TSet<FName>>;

constexpr int32 MaximumSpurCount = 4;
constexpr int32 MaximumOpeningsPerModule = 4;
constexpr int32 LegacyTableProfileRevision = 4;
constexpr int32 SharedPuzzleProfileRevision = 5;

bool IsOptionalPuzzleRole(FName RoleId)
{
    return RoleId == TEXT("SpurPuzzle")
        || (FGirlSaviorSideChallenge::IsChallenge(RoleId) && !FGirlSaviorSideChallenge::IsBattle(RoleId));
}

struct FResolvedRoom
{
    const FRoom* Room = nullptr;
    FIntPoint WorldFootprint = FIntPoint::ZeroValue;
};

struct FResolvedOpening
{
    const FOpening* Opening = nullptr;
    FOpeningGeometry Geometry;
};

const FOpening* FindOpening(const FModule& Module, FName OpeningId)
{
    return Module.Openings.FindByPredicate([OpeningId](const FOpening& Opening) { return Opening.OpeningId == OpeningId; });
}

bool ContainsFootprint(const FGirlSaviorRuntimeExpeditionContent& Content, FIntPoint Center, FIntPoint Footprint)
{
    return int64(Center.X) - Footprint.X / 2 >= Content.MinimumGridCorner.X
        && int64(Center.Y) - Footprint.Y / 2 >= Content.MinimumGridCorner.Y
        && int64(Center.X) + Footprint.X / 2 <= Content.MaximumGridCorner.X
        && int64(Center.Y) + Footprint.Y / 2 <= Content.MaximumGridCorner.Y;
}

bool MatchesOpeningSet(const FModule& Module, const TSet<FName>& ActiveOpeningIds)
{
    const auto Matches = [&ActiveOpeningIds](const FGirlSaviorRoomOpeningSet& Set)
    {
        return Set.OpeningIds.Num() == ActiveOpeningIds.Num()
            && !Set.OpeningIds.ContainsByPredicate([&ActiveOpeningIds](FName Id) { return !ActiveOpeningIds.Contains(Id); });
    };
    return Module.AllowedActiveOpeningSets.ContainsByPredicate(Matches)
        && (Module.EligibleActiveOpeningSets.IsEmpty() || Module.EligibleActiveOpeningSets.ContainsByPredicate(Matches));
}

template <typename ElementType>
bool ContainsSameValues(const TArray<ElementType>& First, const TArray<ElementType>& Second)
{
    return First.Num() == Second.Num()
        && !First.ContainsByPredicate([&Second](const ElementType& Item) { return !Second.Contains(Item); })
        && !Second.ContainsByPredicate([&First](const ElementType& Item) { return !First.Contains(Item); });
}

bool MatchesTemplateGeometry(const FModule& First, const FModule& Second)
{
    if (First.ModuleClass != Second.ModuleClass || First.FootprintInGridSteps != Second.FootprintInGridSteps
        || !ContainsSameValues(First.AllowedYawQuarterTurns, Second.AllowedYawQuarterTurns)
        || First.Openings.Num() != Second.Openings.Num()
        || First.AllowedActiveOpeningSets.Num() != Second.AllowedActiveOpeningSets.Num())
    {
        return false;
    }
    for (const FOpening& Opening : First.Openings)
    {
        const FOpening* Other = FindOpening(Second, Opening.OpeningId);
        if (!Other || Opening.Side != Other->Side || Opening.FormatId != Other->FormatId
            || Opening.bAllowsEntry != Other->bAllowsEntry || Opening.bAllowsExit != Other->bAllowsExit
            || !ContainsSameValues(Opening.AllowedInserts, Other->AllowedInserts)
            || !Opening.EntryTransformLocal.Equals(Other->EntryTransformLocal))
        {
            return false;
        }
    }
    return !First.AllowedActiveOpeningSets.ContainsByPredicate([&Second](const FGirlSaviorRoomOpeningSet& Set)
    {
        return !Second.AllowedActiveOpeningSets.ContainsByPredicate([&Set](const FGirlSaviorRoomOpeningSet& Other)
        {
            return ContainsSameValues(Set.OpeningIds, Other.OpeningIds);
        });
    });
}

int32 CountSharedPathEnd(TConstArrayView<FName> First, TConstArrayView<FName> Second, bool bFromBack)
{
    int32 SharedCount = 0;
    while (SharedCount < FMath::Min(First.Num(), Second.Num()))
    {
        if (First[bFromBack ? First.Num() - 1 - SharedCount : SharedCount]
            != Second[bFromBack ? Second.Num() - 1 - SharedCount : SharedCount])
        {
            break;
        }
        ++SharedCount;
    }
    return SharedCount;
}

TSet<FName> FindReachable(const FNeighbors& Neighbors, FName Start, FName BlockedRoom = NAME_None)
{
    TArray<FName, TInlineAllocator<MaximumRuntimeExpeditionRooms>> Pending;
    TSet<FName> Reached;
    Pending.Add(Start);
    Reached.Add(Start);
    for (int32 Index = 0; Index < Pending.Num(); ++Index)
    {
        if (const TSet<FName>* Exits = Neighbors.Find(Pending[Index]))
        {
            for (const FName Exit : *Exits)
            {
                if (Exit != BlockedRoom && !Reached.Contains(Exit))
                {
                    Pending.Add(Exit);
                    Reached.Add(Exit);
                }
            }
        }
    }
    return Reached;
}

bool HasDirectedPath(TConstArrayView<FName> Path, const FNeighbors& Neighbors)
{
    for (int32 Index = 1; Index < Path.Num(); ++Index)
    {
        const TSet<FName>* Exits = Neighbors.Find(Path[Index - 1]);
        if (!Exits || !Exits->Contains(Path[Index]))
        {
            return false;
        }
    }
    return true;
}

bool ValidateTableRooms(const FGirlSaviorRuntimeExpeditionPlan& Plan, const TMap<FName, FResolvedRoom>& Rooms,
    FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics)
{
    const int32 Count = Rooms.Num();
    const auto Range = ResolveScalableExpeditionSpurRoomRange(Count);
    const auto Reject = [&](FName Subject, const TCHAR* Detail)
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Profile, Detail, Subject);
    };
    const int32 ExtraRisk = Plan.AlternatePath.Num() - Plan.PrimaryPath.Num();
    if (Plan.Spurs.Num() != ResolveScalableExpeditionDeadEndCount(Count)
        || (Count >= 44 && !Plan.AlternatePath.IsEmpty() && (ExtraRisk < 2 || ExtraRisk > 4)))
    {
        return Reject(Plan.ProfileId, TEXT("Wrong number of branches for this map size"));
    }
    TSet<FName> Terminals;
    TSet<FName> Hosts;
    for (const auto& Spur : Plan.Spurs)
    {
        if (Spur.RoomIds.Num() < Range.X || Spur.RoomIds.Num() > Range.Y
            || Rooms.FindChecked(Spur.HostRoomId).Room->RoleId != TEXT("SpurHost"))
        {
            return Reject(Spur.HostRoomId, TEXT("Invalid host or detour depth"));
        }
        Hosts.Add(Spur.HostRoomId);
        Terminals.Add(Spur.RoomIds.Last());
    }
    TArray<FName> Ids;
    TArray<FGirlSaviorRuntimeExpeditionContentLink> Links;
    TArray<FGirlSaviorRuntimeExpeditionChallenge> Challenges;
    TSet<FName> Combat;
    TSet<FName> BlockingRooms;
    int32 Hearths = 0;
    int32 Connectors = 0;
    int32 Plates = 0;
    int32 TerminalPuzzles = 0;
    int32 TrapTrials = 0;
    bool bHasSealedElite = false;
    bool bPitReward = false;
    for (const auto& Link : Plan.Layout.Connections)
    {
        const auto From = Link.First.RoomInstanceId;
        const auto To = Link.Second.RoomInstanceId;
        if (Hosts.Contains(From) && Hosts.Contains(To)) { return Reject(From, TEXT("Adjacent spur hosts")); }
        Links.Add({From, To});
        if (Link.GatePurpose == EGatePurpose::Puzzle) { BlockingRooms.Add(From); }
    }
    for (const auto& Room : Plan.Layout.Rooms)
    {
        const FName Id = Room.SlotId;
        Ids.Add(Id);
        const bool bReturn = Room.RoleId == TEXT("EarlyExit") || Room.RoleId == TEXT("FinalExit");
        const bool bSmall = Rooms.FindChecked(Id).WorldFootprint == FIntPoint(12, 12);
        const bool bConnector = Room.RoleId == TEXT("Connector");
        const bool bPlates = Room.RoleId == TEXT("SpurPuzzle");
        const bool bBlocking = BlockingRooms.Contains(Id);
        const bool bOptionalPuzzle = IsOptionalPuzzleRole(Room.RoleId);
        if (bSmall != (bReturn || bConnector) || (bSmall && (!Room.WaveProfile.IsNull() || !Room.FiniteEncounterRoles.IsEmpty()))
            || (bConnector && Room.ActiveOpeningIds.Num() != 2)
            || (bBlocking && (bOptionalPuzzle || Room.ActiveOpeningIds.Num() != 2
                || !Room.WaveProfile.IsNull() || !Room.FiniteEncounterRoles.IsEmpty()))
            || (Terminals.Contains(Id) && !bPlates && !FGirlSaviorSideChallenge::IsChallenge(Room.RoleId))
            || (!Terminals.Contains(Id) && (bPlates || FGirlSaviorSideChallenge::IsBattle(Room.RoleId)))
            || (FGirlSaviorSideChallenge::IsChallenge(Room.RoleId) && !Terminals.Contains(Id)
                && (Room.ActiveOpeningIds.Num() != 2 || !Plan.PrimaryPath.Contains(Id)
                    || !Room.VariantId.ToString().StartsWith(TEXT("Runtime.Transit.")))))
        {
            return Reject(Id, TEXT("Invalid transition, return or side challenge"));
        }
        Connectors += int32(bConnector);
        Plates += int32(bPlates);
        TerminalPuzzles += int32(bOptionalPuzzle && Terminals.Contains(Id));
        if (Room.RoleId == TEXT("QuietPassage"))
        {
            if (!Plan.PrimaryPath.Contains(Id) || (!Plan.AlternatePath.IsEmpty() && !Plan.AlternatePath.Contains(Id)))
            {
                return Reject(Id, TEXT("Hearth must be shared by both itineraries"));
            }
            ++Hearths;
        }
        const bool bTrap = GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Room.RoleId);
        const bool bTrial = bTrap && Room.VariantId.ToString().EndsWith(TEXT(".Trial"));
        TrapTrials += int32(bTrial);
        bPitReward |= bTrial && Room.RoleId == TEXT("BetrayingFloor");
        bHasSealedElite |= Room.RoleId == TEXT("SpurElite");
        if (Room.RoleId == TEXT("BetrayingFloor"))
        {
            FGirlSaviorFloorLayout Frame;
            const auto Size = Rooms.FindChecked(Id).WorldFootprint;
            if (Size.X != Size.Y || !GirlSavior::ExpeditionAssembly::TryResolveFloorLayout(
                Plan.Layout, Room, Size.X * Plan.Layout.GridStepCm, true, Frame))
            {
                return Reject(Id, TEXT("Incompatible trap approach or pursuit roster"));
            }
            Challenges.Add({Id, Room.RoleId, EGirlSaviorRuntimeExpeditionChallengeKind::Trap, false});
        }
        if (Room.RoleId == TEXT("StickySlime") || Room.RoleId == TEXT("SlipperyFloor")
            || Room.RoleId == TEXT("DuckCurse") || Room.RoleId == TEXT("RollingBoulder"))
        {
            FGirlSaviorSlimeLayout Frame;
            const auto Size = Rooms.FindChecked(Id).WorldFootprint;
            const auto ResolveLayout = Room.RoleId == TEXT("StickySlime")
                ? GirlSavior::ExpeditionAssembly::TryResolveSlimeLayout
                : Room.RoleId == TEXT("SlipperyFloor") ? GirlSavior::ExpeditionAssembly::TryResolveSlipperyFloorLayout
                : Room.RoleId == TEXT("DuckCurse") ? GirlSavior::ExpeditionAssembly::TryResolveDuckCurseLayout
                : GirlSavior::ExpeditionAssembly::TryResolveRollingBoulderLayout;
            if (Size.X != Size.Y || !ResolveLayout(Plan.Layout, Room, Size.X * Plan.Layout.GridStepCm, Frame))
            {
                return Reject(Id, TEXT("Incompatible trap approach or pursuit roster"));
            }
            Challenges.Add({Id, Room.RoleId, EGirlSaviorRuntimeExpeditionChallengeKind::Trap, false});
        }
        if (bOptionalPuzzle || bBlocking)
        {
            Challenges.Add({Id, bBlocking ? Room.VariantId : Room.RoleId, EGirlSaviorRuntimeExpeditionChallengeKind::Puzzle,
                bBlocking || Terminals.Contains(Id)});
        }
        if ((!Room.FiniteEncounterRoles.IsEmpty() && !GirlSavior::ExpeditionAssembly::IsRuntimeTrapRole(Room.RoleId)) || Room.RoleId == TEXT("RequiredEncounter")
            || Room.RoleId.ToString().StartsWith(TEXT("Teach"))) { Combat.Add(Id); }
    }
    const bool bHasRequiredPuzzle = Plan.ProfileRevision >= SharedPuzzleProfileRevision
        ? TerminalPuzzles > 0 && BlockingRooms.Num() == GetRequiredRuntimeExpeditionGateCount(Count)
        : BlockingRooms.IsEmpty() ? Plates == 1 : BlockingRooms.Num() == 1 && Plates == 0 && TerminalPuzzles > 0;
    if (Hearths != ResolveScalableExpeditionCampfireCount(Count) || !bHasRequiredPuzzle
        || (Count <= 20 && (Connectors < 1 || Connectors > 2)))
    {
        return Reject(Plan.ProfileId, TEXT("Invalid campfire, puzzle or short transition count"));
    }
    if (TrapTrials > 1 || (TrapTrials && bHasSealedElite && !bPitReward))
    {
        return Reject(Plan.ProfileId, TEXT("Competing trap trial rewards"));
    }
    FString Reason;
    return ValidateRuntimeExpeditionChallengePacing(Ids, Links, Plan.PrimaryPath, Plan.AlternatePath, Challenges, Combat, Reason)
        || Reject(Plan.ProfileId, *Reason);
}

bool ValidateProgression(const FGirlSaviorRuntimeExpeditionPlan& Plan, const FNeighbors& Closed,
    const FNeighbors& Open, FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics)
{
    TMap<FName, FName> RoomForSource;
    for (const FGirlSaviorRuntimeExpeditionRoomBinding& Binding : Plan.RoomBindings)
    {
        if (!Binding.SourceId.IsNone())
        {
            RoomForSource.Add(Binding.SourceId, Binding.RoomId);
        }
    }
    const FName Start = Plan.PrimaryPath[0];
    const FName Final = Plan.PrimaryPath.Last();
    const FName Early = RoomForSource.FindChecked(Plan.Milestones.EarlyExitSourceId);
    const FName FirstGatedRoom = Plan.Mode == EGirlSaviorExpeditionMode::WeaponSearch
        ? RoomForSource.FindChecked(Plan.Milestones.ObjectiveSourceId) : Final;
    const int32 FirstGatedPathIndex = Plan.PrimaryPath.Find(FirstGatedRoom);
    const TSet<FName> ReachableWithGateClosed = FindReachable(Closed, Start);
    if (FirstGatedPathIndex <= 0 || !FindReachable(Open, Start).Contains(Final))
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
            TEXT("The marked objective gate does not exclusively control final extraction"), Plan.Milestones.FinalGateId);
    }
    for (const FRoom& Room : Plan.Layout.Rooms)
    {
        const int32 PathIndex = Plan.PrimaryPath.Find(Room.SlotId);
        const bool bBehindGate = PathIndex >= FirstGatedPathIndex;
        if (bBehindGate == ReachableWithGateClosed.Contains(Room.SlotId)
            || (!bBehindGate && !FindReachable(Closed, Room.SlotId).Contains(Early)))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
                TEXT("The room is inaccessible or cannot retreat to early extraction with the final gate closed"), Room.SlotId);
        }
    }
    if (!HasDirectedPath(Plan.PrimaryPath, Open)
        || (!Plan.AlternatePath.IsEmpty() && !HasDirectedPath(Plan.AlternatePath, Open)))
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
            TEXT("A full itinerary cannot be followed in its declared forward direction"), Final);
    }
    FName NextStage = Final;
    for (int32 Index = Plan.Milestones.OrderedMilestoneSourceIds.Num() - 1; Index >= 0; --Index)
    {
        const FName Milestone = RoomForSource.FindChecked(Plan.Milestones.OrderedMilestoneSourceIds[Index]);
        if (FindReachable(Open, Start, Milestone).Contains(NextStage))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
                TEXT("A required milestone can be bypassed"), Milestone);
        }
        NextStage = Milestone;
    }
    return true;
}
}

bool RejectRuntimeExpedition(FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics,
    EGirlSaviorRuntimeExpeditionFailure Failure, const TCHAR* Reason, FName SubjectId)
{
    Diagnostics.Failure = Failure;
    Diagnostics.Reason = Reason;
    Diagnostics.SubjectId = SubjectId;
    return false;
}

bool ValidateRuntimeExpeditionTopology(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics)
{
    const auto& Layout = Plan.Layout;
    const auto& Milestones = Plan.Milestones;
    if (Layout.Rooms.Num() != Plan.SelectedPhysicalRoomCount || Layout.Rooms.Num() > MaximumRuntimeExpeditionRooms
        || Layout.Rooms.Num() < 3 || Layout.Rooms.Num() != Plan.RoomBindings.Num()
        || Plan.PrimaryPath.Num() < 3 || Plan.PrimaryPath.Num() > Layout.Rooms.Num()
        || Plan.PrimaryPath.Num() != Layout.PathLength || Plan.AlternatePath.Num() > Layout.Rooms.Num()
        || Plan.AlternatePath.Num() != Plan.AlternatePathRoomCount
        || Plan.Spurs.Num() > MaximumSpurCount
        || Milestones.OrderedMilestoneSourceIds.IsEmpty() || Milestones.OrderedMilestoneSourceIds.Num() > Layout.Rooms.Num()
        || Milestones.OrderedMilestoneSourceIds.Last() != Milestones.ObjectiveSourceId
        || Milestones.FinalGateId.IsNone() || !Layout.ShapeId.IsNone() || Layout.bHasPocket || Layout.bPocketRequested
        || !Layout.Puzzles.IsEmpty())
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("Room, itinerary, or milestone totals are invalid"));
    }
    TMap<FName, const FRoom*> Rooms;
    for (const FRoom& Room : Layout.Rooms)
    {
        if (Room.SlotId.IsNone() || Room.RoleId.IsNone() || Rooms.Contains(Room.SlotId))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("Missing or duplicate room identity"), Room.SlotId);
        }
        Rooms.Add(Room.SlotId, &Room);
    }
    TSet<FName> BoundRooms;
    TMap<FName, FName> RoomForSource;
    for (const FGirlSaviorRuntimeExpeditionRoomBinding& Binding : Plan.RoomBindings)
    {
        if (!Rooms.Contains(Binding.RoomId) || BoundRooms.Contains(Binding.RoomId)
            || (!Binding.SourceId.IsNone() && RoomForSource.Contains(Binding.SourceId)))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("Unknown or duplicate room/source binding"), Binding.RoomId);
        }
        BoundRooms.Add(Binding.RoomId);
        if (!Binding.SourceId.IsNone())
        {
            RoomForSource.Add(Binding.SourceId, Binding.RoomId);
        }
        const bool bBorderlandSurvey = (Plan.ProfileId == TEXT("Runtime.Compact.BorderlandReconnaissance") || Plan.ProfileId == TEXT("Runtime.Table.Reconnaissance.Borderland"))
            && Layout.Request.MissionId == TEXT("Reconnaissance.Borderland");
        const bool bLandmark = bBorderlandSurvey
            && (Binding.SourceId == TEXT("Reconnaissance.Borderland.Marker.First")
                || Binding.SourceId == TEXT("Reconnaissance.Borderland.Marker.Second"));
        const bool bGatheringCache = Plan.Mode == EGirlSaviorExpeditionMode::ResourceGathering
            && (Binding.SourceId == TEXT("ResourceGathering.Cache.Early")
                || Binding.SourceId == TEXT("ResourceGathering.Cache.Shared"));
        const bool bRequiredWeaponEncounter = Plan.Mode == EGirlSaviorExpeditionMode::WeaponSearch
            && Rooms.FindChecked(Binding.RoomId)->RoleId == TEXT("RequiredEncounter")
            && Binding.SourceId == (Layout.Request.MissionId == TEXT("WeaponSearch.Shotgun")
                ? TEXT("SupplyVault.RequiredEncounter") : TEXT("AbandonedGuardroom.RequiredEncounter"));
        const FName ExpectedObjective = bLandmark || bGatheringCache || bRequiredWeaponEncounter ? Binding.SourceId :
            Binding.SourceId == Milestones.ObjectiveSourceId ? Layout.Request.ObjectiveId : NAME_None;
        if (Rooms.FindChecked(Binding.RoomId)->ObjectiveId != ExpectedObjective)
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Progression, TEXT("Unexpected mission target"), Binding.RoomId);
        }
    }

    const FName StartRoom = RoomForSource.FindRef(Milestones.StartSourceId);
    const FName EarlyRoom = RoomForSource.FindRef(Milestones.EarlyExitSourceId);
    const FName GoalRoom = RoomForSource.FindRef(Milestones.ObjectiveSourceId);
    const FName FinalRoom = RoomForSource.FindRef(Milestones.FinalExitSourceId);
    if (StartRoom.IsNone() || StartRoom != Plan.PrimaryPath[0] || EarlyRoom.IsNone() || GoalRoom.IsNone()
        || FinalRoom.IsNone() || EarlyRoom == GoalRoom || EarlyRoom == FinalRoom)
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("The entry, exit or goal has an invalid source binding"));
    }

    TSet<FName> RiskRooms;
    if (!Plan.AlternatePath.IsEmpty())
    {
        const int32 PrefixCount = CountSharedPathEnd(Plan.PrimaryPath, Plan.AlternatePath, false);
        const int32 SuffixCount = CountSharedPathEnd(Plan.PrimaryPath, Plan.AlternatePath, true);
        const int32 SharedCount = PrefixCount + SuffixCount;
        if (PrefixCount == 0 || SuffixCount == 0 || SharedCount >= FMath::Min(Plan.PrimaryPath.Num(), Plan.AlternatePath.Num())
            || Plan.PrimaryPath.Find(EarlyRoom) >= PrefixCount - 1)
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("The split needs distinct legs after the shared early exit"));
        }
        for (int32 Index = PrefixCount; Index < Plan.AlternatePath.Num() - SuffixCount; ++Index)
        {
            const FName RoomId = Plan.AlternatePath[Index];
            if (Plan.PrimaryPath.Contains(RoomId))
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("The legs intersect outside the fork and merge"), RoomId);
            }
            RiskRooms.Add(RoomId);
        }
    }
    if (RiskRooms.Num() != Layout.SecondBranchRoomCount)
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("Alternate leg count does not match the layout"));
    }

    FNeighbors ExpectedLinks;
    TSet<FName> Visited;
    TSet<FName> EligibleSpurHosts;
    const FName FinalApproachRoom = Plan.PrimaryPath[Plan.PrimaryPath.Num() - 2];
    const bool bWeaponSearch = Plan.Mode == EGirlSaviorExpeditionMode::WeaponSearch;
    const int32 WeaponFindIndex = Plan.PrimaryPath.Find(GoalRoom);
    const FRoom* RequiredWeaponRoom = WeaponFindIndex > 0 ? Rooms.FindRef(Plan.PrimaryPath[WeaponFindIndex - 1]) : nullptr;
    if (bWeaponSearch && (!Plan.AlternatePath.IsEmpty() || !RequiredWeaponRoom
        || Rooms.FindChecked(GoalRoom)->RoleId != TEXT("WeaponFind")
        || RequiredWeaponRoom->RoleId != TEXT("RequiredEncounter") || RequiredWeaponRoom->ObjectiveId.IsNone()))
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
            TEXT("The required weapon encounter must lead directly to the weapon room"), GoalRoom);
    }
    const FName GateFromRoom = bWeaponSearch ? RequiredWeaponRoom->SlotId : FinalApproachRoom;
    const FName GateToRoom = bWeaponSearch ? GoalRoom : FinalRoom;
    for (const TArray<FName>* Path : {&Plan.PrimaryPath, &Plan.AlternatePath})
    {
        if (Path->IsEmpty())
        {
            continue;
        }
        const int32 EarlyIndex = Path->Find(EarlyRoom);
        const int32 GoalIndex = Path->Find(GoalRoom);
        if (EarlyIndex <= 0 || GoalIndex <= EarlyIndex || GoalIndex >= Path->Num() - 1
            || (*Path)[Path->Num() - 2] != FinalApproachRoom || Path->Last() != FinalRoom)
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
                TEXT("The itinerary must reach early extraction before the marked goal and final exit"), EarlyRoom);
        }
        TSet<FName> PathRooms;
        for (int32 Index = 0; Index < Path->Num(); ++Index)
        {
            const FName RoomId = (*Path)[Index];
            const FRoom* const* Room = Rooms.Find(RoomId);
            if (!Room || PathRooms.Contains(RoomId) || (*Room)->bRiskBranch != RiskRooms.Contains(RoomId))
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("The itinerary has an invalid or repeated room"), RoomId);
            }
            PathRooms.Add(RoomId);
            Visited.Add(RoomId);
            if (Index > EarlyIndex && Index < GoalIndex)
            {
                EligibleSpurHosts.Add(RoomId);
            }
            if (Index > 0)
            {
                ExpectedLinks.FindOrAdd((*Path)[Index - 1]).Add(RoomId);
            }
        }
        int32 LastIndex = 0;
        for (const FName SourceId : Milestones.OrderedMilestoneSourceIds)
        {
            const int32 Index = Path->Find(RoomForSource.FindRef(SourceId));
            if (Index <= LastIndex || Index >= Path->Num() - 1)
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
                    TEXT("A required shared milestone is missing or out of order"), SourceId);
            }
            LastIndex = Index;
        }
    }
    for (const FConnection& Link : Layout.Connections)
    {
        if (Link.InsertKind == EInsert::Gate)
        {
            EligibleSpurHosts.Remove(Link.First.RoomInstanceId);
            EligibleSpurHosts.Remove(Link.Second.RoomInstanceId);
        }
    }

    TSet<FName> SpurRooms;
    bool bHasTerminalPuzzle = false;
    for (const FGirlSaviorRuntimeExpeditionSpur& Spur : Plan.Spurs)
    {
        if (Spur.RoomIds.IsEmpty() || Spur.RoomIds.Num() > Layout.Rooms.Num()
            || EligibleSpurHosts.Remove(Spur.HostRoomId) != 1)
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("A spur needs a distinct eligible main route host"), Spur.HostRoomId);
        }
        FName PreviousRoom = Spur.HostRoomId;
        for (const FName RoomId : Spur.RoomIds)
        {
            const FRoom* const* Room = Rooms.Find(RoomId);
            if (!Room || Visited.Contains(RoomId) || (*Room)->bRiskBranch)
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("A spur has an invalid or repeated room"), RoomId);
            }
            Visited.Add(RoomId);
            SpurRooms.Add(RoomId);
            ExpectedLinks.FindOrAdd(PreviousRoom).Add(RoomId);
            PreviousRoom = RoomId;
        }
        bHasTerminalPuzzle |= IsOptionalPuzzleRole(Rooms.FindChecked(Spur.RoomIds.Last())->RoleId);
    }
    if (Visited.Num() != Rooms.Num())
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("A physical room lies outside the declared itineraries and spurs"));
    }

    const bool bSharedPuzzleRules = Plan.ProfileRevision >= SharedPuzzleProfileRevision;
    if (bSharedPuzzleRules
        && (!bHasTerminalPuzzle || Plan.PuzzleGateIds.Num() != GetRequiredRuntimeExpeditionGateCount(Rooms.Num())))
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
            TEXT("The route lacks its terminal puzzle or has the wrong number of puzzle gates"), Plan.ProfileId);
    }

    TSet<FName> LinkIds;
    TSet<FName> SeenPuzzleGateIds;
    const FName ProtectedRoom = bSharedPuzzleRules && bWeaponSearch ? GateFromRoom : GoalRoom;
    const auto HasSharedOutboundGate = [&Plan, EarlyRoom, ProtectedRoom](FName From, FName To)
    {
        const auto NeedsGate = [EarlyRoom, ProtectedRoom, From, To](const TArray<FName>& Path)
        {
            const int32 GateFrom = Path.Find(From);
            return GateFrom > Path.Find(EarlyRoom) && GateFrom + 1 <= Path.Find(ProtectedRoom) && Path[GateFrom + 1] == To;
        };
        return NeedsGate(Plan.PrimaryPath) && (Plan.AlternatePath.IsEmpty() || NeedsGate(Plan.AlternatePath));
    };
    for (const FConnection& Link : Layout.Connections)
    {
        const FName From = Link.First.RoomInstanceId;
        const FName To = Link.Second.RoomInstanceId;
        TSet<FName>* Expected = ExpectedLinks.Find(From);
        if (Link.ConnectionId.IsNone() || LinkIds.Contains(Link.ConnectionId) || !Expected || Expected->Remove(To) != 1)
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("Unexpected or duplicate itinerary link"), Link.ConnectionId);
        }
        LinkIds.Add(Link.ConnectionId);
        const bool bFinalLink = From == GateFromRoom && To == GateToRoom;
        const bool bPuzzleGate = Plan.PuzzleGateIds.Contains(Link.ConnectionId);
        const EGatePurpose ExpectedGatePurpose = bFinalLink ? EGatePurpose::Objective
            : bPuzzleGate ? EGatePurpose::Puzzle : EGatePurpose::None;
        const EInsert ExpectedInsert = ExpectedGatePurpose == EGatePurpose::None ? EInsert::Arch : EInsert::Gate;
        if (bFinalLink != (Link.ConnectionId == Milestones.FinalGateId)
            || Link.GatePurpose != ExpectedGatePurpose || Link.InsertKind != ExpectedInsert
            || (bPuzzleGate && (bFinalLink || SpurRooms.Contains(From) || SpurRooms.Contains(To)
                || (Plan.ProfileRevision >= LegacyTableProfileRevision
                    && (Plan.PuzzleGateIds.Num() != 1 || !HasSharedOutboundGate(From, To))))))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Progression, TEXT("Incorrect objective or puzzle gate assignment"), Link.ConnectionId);
        }
        if (bPuzzleGate)
        {
            SeenPuzzleGateIds.Add(Link.ConnectionId);
        }
    }
    if (SeenPuzzleGateIds.Num() != Plan.PuzzleGateIds.Num())
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Progression, TEXT("A declared puzzle gate is missing from the route"));
    }
    for (const auto& Expected : ExpectedLinks)
    {
        if (!Expected.Value.IsEmpty())
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Graph, TEXT("A required itinerary link is missing"), Expected.Key);
        }
    }
    if (bSharedPuzzleRules && !SeenPuzzleGateIds.IsEmpty())
    {
        FNeighbors PuzzleOpen;
        FName ActionRoom;
        FName FarRoom;
        for (const FConnection& Link : Layout.Connections)
        {
            const FName From = Link.First.RoomInstanceId;
            const FName To = Link.Second.RoomInstanceId;
            if (Link.GatePurpose == EGatePurpose::Objective || SpurRooms.Contains(From) || SpurRooms.Contains(To))
            {
                continue;
            }
            PuzzleOpen.FindOrAdd(From).Add(To);
            PuzzleOpen.FindOrAdd(To).Add(From);
            if (Link.GatePurpose == EGatePurpose::Puzzle)
            {
                ActionRoom = From;
                FarRoom = To;
            }
        }
        const auto OpenReachable = FindReachable(PuzzleOpen, StartRoom);
        PuzzleOpen.FindChecked(ActionRoom).Remove(FarRoom);
        PuzzleOpen.FindChecked(FarRoom).Remove(ActionRoom);
        const auto ClosedReachable = FindReachable(PuzzleOpen, StartRoom);
        if (!ClosedReachable.Contains(ActionRoom) || !FindReachable(PuzzleOpen, ActionRoom).Contains(EarlyRoom)
            || ClosedReachable.Contains(ProtectedRoom) || !OpenReachable.Contains(ProtectedRoom)
            || OpenReachable.Contains(bWeaponSearch ? GoalRoom : FinalRoom))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Progression,
                TEXT("Puzzle gate must control the shared approach and allow early retreat independently of the objective lock"),
                ActionRoom);
        }
    }
    return true;
}

bool ValidateRuntimeExpeditionContent(const FGirlSaviorRuntimeExpeditionContent& Content,
    FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics)
{
    if (Content.MissionId.IsNone() || Content.RegionId.IsNone() || Content.ObjectiveId.IsNone()
        || Content.Revision <= 0 || Content.Catalog.IsNull() || Content.ArchClass.IsNull() || Content.GateClass.IsNull()
        || Content.WallCapClass.IsNull() || !Content.ConnectionRules.IsConfigurationValid() || Content.Modules.IsEmpty()
        || Content.MinimumGridCorner.X >= Content.MaximumGridCorner.X || Content.MinimumGridCorner.Y >= Content.MaximumGridCorner.Y)
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("Missing catalog, connection inserts, room modules or valid grid limits"));
    }
    TMap<FName, const FModule*> TemplateGeometry;
    TMap<FSoftClassPath, FName> TemplateForClass;
    TSet<TTuple<FName, FName, FName, FName>> ModuleBindings;
    for (const FModule& Module : Content.Modules)
    {
        const FRoom& Payload = Module.Payload;
        const auto Identity = MakeTuple(Payload.RoleId, Module.SourceId, Payload.TemplateId, Payload.VariantId);
        const FModule* ExistingTemplate = TemplateGeometry.FindOrAdd(Payload.TemplateId, &Module);
        const FName ClassTemplateId = TemplateForClass.FindOrAdd(Module.ModuleClass, Payload.TemplateId);
        if (Payload.TemplateId.IsNone() || Payload.VariantId.IsNone() || Payload.RoleId.IsNone() || Module.ModuleClass.IsNull()
            || ClassTemplateId != Payload.TemplateId || ModuleBindings.Contains(Identity)
            || Module.AllowedYawQuarterTurns.IsEmpty() || Module.Openings.IsEmpty()
            || Module.Openings.Num() > MaximumOpeningsPerModule || Module.AllowedActiveOpeningSets.IsEmpty())
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("Invalid or duplicated frozen module binding"), Payload.TemplateId);
        }
        ModuleBindings.Add(Identity);

        TSet<FName> OpeningIds;
        TSet<EGirlSaviorRoomSide> Sides;
        for (const FOpening& Opening : Module.Openings)
        {
            FOpeningGeometry Geometry;
            if (Opening.OpeningId.IsNone() || OpeningIds.Contains(Opening.OpeningId) || Sides.Contains(Opening.Side)
                || Opening.AllowedInserts.IsEmpty() || Opening.AllowedInserts.ContainsByPredicate([](EInsert Insert)
                    { return !RoomConnection::IsSupportedInsert(Insert); })
                || !RoomConnection::TryResolveOpeningGeometry(Module.FootprintInGridSteps,
                    FIntPoint::ZeroValue, 0, Opening, Content.ConnectionRules, Geometry)
                || (Opening.bAllowsEntry && !RoomConnection::IsEntryMarkerValid(Opening, Module.FootprintInGridSteps, Content.ConnectionRules)))
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("Invalid opening format, side, ID, or arrival marker"), Payload.TemplateId);
            }
            OpeningIds.Add(Opening.OpeningId);
            Sides.Add(Opening.Side);
        }
        for (const int32 Turn : Module.AllowedYawQuarterTurns)
        {
            if (Turn < 0 || Turn > 3)
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("Invalid allowed module rotation"), Payload.TemplateId);
            }
        }
        for (const FGirlSaviorRoomOpeningSet& Set : Module.AllowedActiveOpeningSets)
        {
            TSet<FName> SetIds;
            for (const FName OpeningId : Set.OpeningIds)
            {
                if (!OpeningIds.Contains(OpeningId) || SetIds.Contains(OpeningId))
                {
                    return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("Unknown or repeated opening in active set"), Payload.TemplateId);
                }
                SetIds.Add(OpeningId);
            }
        }
        if (ExistingTemplate != &Module && !MatchesTemplateGeometry(*ExistingTemplate, Module))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("One module template declares conflicting geometry"), Payload.TemplateId);
        }
    }
    return true;
}

bool ValidateRuntimeExpeditionPlan(const FGirlSaviorRuntimeExpeditionPlan& Plan, const FGirlSaviorRuntimeExpeditionContent& Content,
    FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics)
{
    Diagnostics = {};
    const auto& Layout = Plan.Layout;
    if (Plan.ProfileId.IsNone() || Plan.ProfileRevision <= 0
        || Layout.AlgorithmRevision <= 0)
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Profile, TEXT("Missing plan identity or recorded algorithm revision"));
    }
    if (!ValidateRuntimeExpeditionTopology(Plan, Diagnostics) || !ValidateRuntimeExpeditionContent(Content, Diagnostics))
    {
        return false;
    }
    if (Plan.RegionId != Content.RegionId || Plan.Mode != Content.Mode || Plan.Catalog != Content.Catalog
        || Layout.Request.MissionId != Content.MissionId || Layout.Request.ObjectiveId != Content.ObjectiveId
        || Layout.CatalogRevision != Content.Revision || Layout.GridStepCm != Content.ConnectionRules.GridStepCm
        || Plan.Milestones != Content.Milestones || Plan.ArchClass != Content.ArchClass
        || Plan.GateClass != Content.GateClass || Plan.WallCapClass != Content.WallCapClass)
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("The resolved plan and frozen content identities differ"));
    }

    TMap<FName, FResolvedRoom> Rooms;
    TMap<FOpeningRef, FResolvedOpening> Openings;
    TMap<FName, TSet<FName>> ActiveOpenings;
    for (const FRoom& Room : Layout.Rooms)
    {
        const auto* Binding = Plan.RoomBindings.FindByPredicate([&Room](const auto& Entry) { return Entry.RoomId == Room.SlotId; });
        const FModule* Module = Content.Modules.FindByPredicate([&Room, Binding](const FModule& Entry)
        {
            return Entry.SourceId == Binding->SourceId && Entry.Payload.RoleId == Room.RoleId
                && Entry.Payload.TemplateId == Room.TemplateId && Entry.Payload.VariantId == Room.VariantId;
        });
        if (!Module || Module->ModuleClass != Binding->ModuleClass || Module->Payload.ObjectiveId != Room.ObjectiveId)
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("The resolved room payload or module class is unavailable"), Room.SlotId);
        }
        FRoom Expected = Module->Payload;
        Expected.SlotId = Room.SlotId;
        Expected.GridCenter = Room.GridCenter;
        Expected.YawQuarterTurns = Room.YawQuarterTurns;
        Expected.bRiskBranch = Room.bRiskBranch;
        Expected.ActiveOpeningIds = Room.ActiveOpeningIds;
        if (Expected != Room || !Module->AllowedYawQuarterTurns.Contains(Room.YawQuarterTurns)
            || (!Module->EligibleYawQuarterTurns.IsEmpty() && !Module->EligibleYawQuarterTurns.Contains(Room.YawQuarterTurns)))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("The resolved payload or rotation does not match its module"), Room.SlotId);
        }
        const FIntPoint Footprint = RoomConnection::RotateFootprint(Module->FootprintInGridSteps, Room.YawQuarterTurns);
        if (!ContainsFootprint(Content, Room.GridCenter, Footprint))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("The room extends outside the shell footprint"), Room.SlotId);
        }
        for (const auto& Placed : Rooms)
        {
            if (RoomConnection::FootprintsOverlap(Room.GridCenter, Footprint, Placed.Value.Room->GridCenter, Placed.Value.WorldFootprint))
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("Resolved room footprints overlap"), Room.SlotId);
            }
        }
        Rooms.Add(Room.SlotId, {&Room, Footprint});

        TSet<FName>& Active = ActiveOpenings.Add(Room.SlotId);
        for (const FName OpeningId : Room.ActiveOpeningIds)
        {
            if (Active.Contains(OpeningId) || !FindOpening(*Module, OpeningId))
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("Unknown or duplicate active opening"), Room.SlotId);
            }
            Active.Add(OpeningId);
        }
        if (!MatchesOpeningSet(*Module, Active))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("Active openings are not an allowed set"), Room.SlotId);
        }
        for (const FOpening& Opening : Module->Openings)
        {
            FOpeningGeometry Geometry;
            if (!RoomConnection::TryResolveOpeningGeometry(Module->FootprintInGridSteps, Room.GridCenter, Room.YawQuarterTurns,
                Opening, Content.ConnectionRules, Geometry))
            {
                return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("Invalid placed opening"), Room.SlotId);
            }
            Openings.Add({Room.SlotId, Opening.OpeningId}, {&Opening, Geometry});
        }
    }

    TSet<FOpeningRef> Used;
    FNeighbors Closed;
    FNeighbors Open;
    for (const FConnection& Connection : Layout.Connections)
    {
        const FResolvedOpening* First = Openings.Find(Connection.First);
        const FResolvedOpening* Second = Openings.Find(Connection.Second);
        if (!First || !Second || Used.Contains(Connection.First) || Used.Contains(Connection.Second)
            || !ActiveOpenings.FindChecked(Connection.First.RoomInstanceId).Contains(Connection.First.OpeningId)
            || !ActiveOpenings.FindChecked(Connection.Second.RoomInstanceId).Contains(Connection.Second.OpeningId)
            || First->Geometry.Threshold != Second->Geometry.Threshold || First->Geometry.Normal != Second->Geometry.Normal * -1
            || !RoomConnection::AllowsTwoWayPassage(*First->Opening, Connection.InsertKind)
            || !RoomConnection::AllowsTwoWayPassage(*Second->Opening, Connection.InsertKind))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("Connection does not pair two compatible active thresholds"), Connection.ConnectionId);
        }
        Used.Add(Connection.First);
        Used.Add(Connection.Second);
        const auto AddDirection = [&](const FOpeningRef& From, const FOpeningRef& To)
        {
            Open.FindOrAdd(From.RoomInstanceId).Add(To.RoomInstanceId);
            // Puzzle state has its own checkpoint owner. This proof isolates the final objective gate.
            if (Connection.GatePurpose != EGatePurpose::Objective)
            {
                Closed.FindOrAdd(From.RoomInstanceId).Add(To.RoomInstanceId);
            }
        };
        AddDirection(Connection.First, Connection.Second);
        AddDirection(Connection.Second, Connection.First);
    }
    for (const FOpeningRef& Cap : Layout.WallCaps)
    {
        const FResolvedOpening* Opening = Openings.Find(Cap);
        if (!Opening || Used.Contains(Cap) || ActiveOpenings.FindChecked(Cap.RoomInstanceId).Contains(Cap.OpeningId)
            || !Opening->Opening->AllowedInserts.Contains(EInsert::Wall))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("Invalid or redundant wall cap"), Cap.RoomInstanceId);
        }
        Used.Add(Cap);
    }
    if (Used.Num() != Openings.Num())
    {
        return RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("Every declared opening requires a connection or wall cap"));
    }
    if ((Plan.ProfileRevision >= LegacyTableProfileRevision && !ValidateTableRooms(Plan, Rooms, Diagnostics))
        || !ValidateProgression(Plan, Closed, Open, Diagnostics))
    {
        return false;
    }

    const bool bDescribed = TryDescribeExpeditionItineraryGeometry(Layout, Plan.PrimaryPath, Plan.AlternatePath, Layout.GridStepCm,
        [&Layout, &Openings](const FRoom& From, FName To, FOpeningGeometry& OutOpening)
        {
            const FConnection* Link = Layout.Connections.FindByPredicate([&From, To](const FConnection& Entry)
            {
                return Entry.First.RoomInstanceId == From.SlotId && Entry.Second.RoomInstanceId == To;
            });
            if (!Link)
            {
                return false;
            }
            OutOpening = Openings.FindChecked(Link->First).Geometry;
            return true;
        }, Diagnostics.Geometry);
    return bDescribed || RejectRuntimeExpedition(Diagnostics, EFailure::Placement, TEXT("Cannot describe the resolved physical course"));
}
}
