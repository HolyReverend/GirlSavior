#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionAdmission.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"
#include "Expeditions/Puzzles/MagicMirrors.h"
#include "Expeditions/Puzzles/MagicShootingGallery.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Misc/PackageName.h"
#include "Misc/SecureHash.h"
#include "Serialization/MemoryWriter.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using EFailure = EGirlSaviorRuntimeExpeditionFailure;
using EGatePurpose = EGirlSaviorExpeditionGatePurpose;
using ESideKind = EGirlSaviorRuntimeCheckpointSideContentKind;
using ESidePhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
using EMode = EGirlSaviorExpeditionMode;
using ERun = EGirlSaviorExpeditionResultRunType;
using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;
using FBinding = FGirlSaviorRuntimeCheckpointRoomBinding;
using FPuzzle = FGirlSaviorExpeditionCheckpointPuzzle;
using FSideContent = FGirlSaviorRuntimeCheckpointSideContent;
using FRuntimeRoute = FGirlSaviorRuntimeCheckpointRoute;

bool IsPackageAsset(const FSoftObjectPath& Path)
{
    return Path.IsAsset() && FPackageName::IsValidLongPackageName(Path.GetLongPackageName(), true)
        && !Path.GetAssetFName().IsNone();
}

bool MatchesRunType(EMode Mode, ERun RunType)
{
    switch (Mode)
    {
    case EMode::WeaponSearch: return RunType == ERun::Weapon || RunType == ERun::ResourceReplay;
    case EMode::ResourceGathering: return RunType == ERun::ResourceGathering;
    case EMode::HeroineRescue: return RunType == ERun::HeroineRescue;
    case EMode::Hunt: return RunType == ERun::Hunt;
    case EMode::Reconnaissance: return RunType == ERun::Reconnaissance;
    default: return false;
    }
}

FName GetRuntimeRouteObjectiveId(EMode Mode, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    return Mode == EMode::WeaponSearch ? Checkpoint.Launch.RewardWeaponId : Checkpoint.Objective.ObjectiveId;
}

const FGirlSaviorRuntimeExpeditionModule* FindModule(const FGirlSaviorRuntimeExpeditionContent& Content,
    const FGirlSaviorResolvedExpeditionRoom& Room, FName SourceId, const FSoftObjectPath& ModuleClass)
{
    const FGirlSaviorRuntimeExpeditionModule* Match = nullptr;
    for (const auto& Entry : Content.Modules)
    {
        if (Entry.SourceId == SourceId && Entry.ModuleClass == ModuleClass && Entry.Payload.RoleId == Room.RoleId
            && Entry.Payload.TemplateId == Room.TemplateId && Entry.Payload.VariantId == Room.VariantId)
        {
            if (Match)
            {
                return nullptr;
            }
            Match = &Entry;
        }
    }
    return Match;
}

uint64 DescribeModuleGeometry(const FGirlSaviorRuntimeExpeditionModule& Module, FGirlSaviorRoomConnectionRules Rules)
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    FString Format = Rules.FormatId.ToString();
    FIntPoint Footprint = Module.FootprintInGridSteps;
    Writer << Format << Rules.GridStepCm << Rules.ClearWidthCm << Rules.ClearHeightCm << Rules.LandingDepthCm
        << Rules.InsertDepthPerSideCm << Rules.InsertJambReserveCm << Rules.InsertLintelReserveCm << Footprint;
    TArray<FGirlSaviorRoomOpening> Openings = Module.Openings;
    Openings.Sort([](const auto& First, const auto& Second) { return First.OpeningId.LexicalLess(Second.OpeningId); });
    int32 OpeningCount = Openings.Num();
    Writer << OpeningCount;
    for (auto& Opening : Openings)
    {
        FString Id = Opening.OpeningId.ToString();
        uint8 Side = static_cast<uint8>(Opening.Side);
        Opening.AllowedInserts.Sort();
        Writer << Id << Side << Opening.AllowedInserts << Opening.bAllowsEntry << Opening.bAllowsExit << Opening.EntryTransformLocal;
    }
    // Frozen room geometry is independent of name-table indices and candidate order.
    uint8 Digest[FSHA1::DigestSize];
    FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num(), Digest);
    uint64 Signature = 0;
    for (int32 Index = 0; Index < sizeof(Signature); ++Index)
    {
        Signature = (Signature << 8) | Digest[Index];
    }
    return Signature;
}

}

FGirlSaviorResolvedExpeditionRoom RestoreRoomPlacement(const FGirlSaviorExpeditionCheckpointRoom& Row)
{
    FGirlSaviorResolvedExpeditionRoom Room;
    Room.SlotId = Row.RoomId;
    Room.TemplateId = Row.TemplateId;
    Room.VariantId = Row.VariantId;
    Room.RoleId = Row.RoleId;
    Room.ObjectiveId = Row.ObjectiveId;
    Room.GridCenter = Row.GridCenter;
    Room.YawQuarterTurns = Row.YawQuarterTurns;
    Room.bRiskBranch = Row.bRiskBranch;
    Room.ActiveOpeningIds = Row.ActiveOpeningIds;
    Room.WaveProfile = Row.WaveProfile;
    Room.ActiveRescueWaveProfile = Row.ActiveRescueWaveProfile;
    Room.FiniteEncounterRoles = Row.FiniteEncounterRoles;
    const auto& Wave = Row.WaveSettings;
    Room.ClosedGateApproaches = Wave.ClosedGateApproaches;
    Room.WaveSettings = {Wave.TargetCount, Wave.RefillThreshold, Wave.IntervalSeconds, Wave.MaximumGroupSize,
        Wave.ContentTier, Wave.EnemyHealthScale, Wave.EnemyDamageScale};
    return Room;
}

static void WriteRoomPlacement(const FGirlSaviorResolvedExpeditionRoom& Room, FGirlSaviorExpeditionCheckpointRoom& Row)
{
    Row.RoomId = Room.SlotId;
    Row.TemplateId = Room.TemplateId;
    Row.VariantId = Room.VariantId;
    Row.RoleId = Room.RoleId;
    Row.ObjectiveId = Room.ObjectiveId;
    Row.GridCenter = Room.GridCenter;
    Row.YawQuarterTurns = Room.YawQuarterTurns;
    Row.bRiskBranch = Room.bRiskBranch;
    Row.ActiveOpeningIds = Room.ActiveOpeningIds;
    Row.WaveProfile = Room.WaveProfile;
    Row.ActiveRescueWaveProfile = Room.ActiveRescueWaveProfile;
    Row.FiniteEncounterRoles = Room.FiniteEncounterRoles;
    const auto& Wave = Room.WaveSettings;
    Row.WaveSettings = {Wave.TargetCount, Wave.RefillThreshold, Wave.IntervalSeconds, Wave.MaximumGroupSize,
        Wave.ContentTier, Wave.EnemyHealthScale, Wave.EnemyDamageScale, Room.ClosedGateApproaches};
}

void WriteCheckpointPlacements(const FGirlSaviorResolvedExpeditionLayout& Layout, FGirlSaviorExpeditionCheckpointRoute& Route)
{
    const auto PreviousRooms = MoveTemp(Route.Rooms);
    Route.Rooms.Reserve(Layout.Rooms.Num());
    for (const auto& Room : Layout.Rooms)
    {
        auto& Row = Route.Rooms.AddDefaulted_GetRef();
        WriteRoomPlacement(Room, Row);
        if (const auto* Old = PreviousRooms.FindByPredicate([&Room](const auto& R) { return R.RoomId == Room.SlotId; }))
        {
            Row.bVisited = Old->bVisited;
            Row.bEntryCheckpointHandled = Old->bEntryCheckpointHandled;
            Row.bEntryCheckpointSuppressed = Old->bEntryCheckpointSuppressed;
        }
    }
    const auto PreviousLinks = MoveTemp(Route.Connections);
    Route.Connections.Reserve(Layout.Connections.Num());
    for (const auto& Link : Layout.Connections)
    {
        const auto* Old = PreviousLinks.FindByPredicate([&Link](const auto& L) { return L.ConnectionId == Link.ConnectionId; });
        Route.Connections.Add({Link.ConnectionId, Link.First, Link.Second, Link.InsertKind, Link.GatePurpose, Old && Old->bGateOpen});
    }
}

FGirlSaviorResolvedExpeditionLayout RestoreRoomLayout(const FGirlSaviorExpeditionCheckpoint& Checkpoint, FName ObjectiveId)
{
    const auto& Route = Checkpoint.Route;
    const auto& Assembly = Route.Assembly;
    FGirlSaviorResolvedExpeditionLayout Layout;
    Layout.ShapeId = Assembly.ShapeId;
    Layout.bHasPocket = Assembly.bHasPocket;
    Layout.bPocketRequested = Assembly.bPocketRequested;
    Layout.CatalogRevision = Assembly.CatalogRevision;
    Layout.AlgorithmRevision = Assembly.AlgorithmRevision;
    Layout.GridStepCm = Assembly.GridStepCm;
    Layout.PathLength = Assembly.PathLength;
    Layout.SecondBranchRoomCount = Assembly.SecondBranchRoomCount;
    Layout.WallCaps = Assembly.WallCaps;
    auto& Request = Layout.Request;
    Request.MissionId = Checkpoint.MissionId;
    Request.ObjectiveId = ObjectiveId;
    Request.Seed = Assembly.Seed;
    Request.Eligibility = {Assembly.UnlockIds, Assembly.KnownThreatIds};
    auto& Budget = Request.Budget;
    Budget.Profile = Assembly.Profile;
    Budget.Progress = {Assembly.HeroLevel, Assembly.UnlockedWeaponCount, Assembly.RescuedHeroineCount,
        Assembly.WeaponRankSum, Assembly.SupportRankSum, Assembly.PassiveRankSum};
    Budget.MissionMultiplier = Assembly.MissionMultiplier;
    Budget.ProgressFraction = Assembly.ProgressFraction;
    Budget.DifficultyBudget = Assembly.DifficultyBudget;
    Budget.NormalizedDifficulty = Assembly.NormalizedDifficulty;
    Budget.BasePathLength = Assembly.BasePathLength;
    Budget.TypeSnapshot = Checkpoint.TypeSnapshot;
    Layout.Rooms.Reserve(Route.Rooms.Num());
    for (const auto& Room : Route.Rooms)
    {
        Layout.Rooms.Add(RestoreRoomPlacement(Room));
    }
    Layout.Connections.Reserve(Route.Connections.Num());
    for (const auto& Link : Route.Connections)
    {
        Layout.Connections.Add({Link.ConnectionId, Link.First, Link.Second, Link.InsertKind, Link.GatePurpose});
    }
    return Layout;
}

namespace
{
FGirlSaviorRuntimeExpeditionPlan ReadPlan(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Route = Checkpoint.Route;
    const auto& Assembly = Route.Assembly;
    const auto& Runtime = Route.Runtime;
    FGirlSaviorRuntimeExpeditionPlan Plan;
    Plan.ProfileId = Runtime.ProfileId;
    Plan.ProfileRevision = Runtime.ProfileRevision;
    Plan.SelectedPhysicalRoomCount = Route.Rooms.Num();
    Plan.AlternatePathRoomCount = Runtime.AlternatePath.Num();
    Plan.RegionId = Runtime.RegionId;
    Plan.Mode = Runtime.Mode;
    Plan.Catalog = Assembly.Catalog;
    Plan.ArchClass = FSoftClassPath(Runtime.ArchClass.ToString());
    Plan.GateClass = FSoftClassPath(Runtime.GateClass.ToString());
    Plan.WallCapClass = FSoftClassPath(Runtime.WallCapClass.ToString());
    Plan.PrimaryPath = Runtime.PrimaryPath;
    Plan.AlternatePath = Runtime.AlternatePath;
    Plan.Spurs = Runtime.Spurs;
    Plan.Milestones = {Runtime.OrderedMilestoneSourceIds, Runtime.StartSourceId, Runtime.EarlyExitSourceId,
        Runtime.ObjectiveSourceId, Runtime.FinalExitSourceId, Runtime.FinalGateId};
    for (const FBinding& Binding : Runtime.RoomBindings)
    {
        Plan.RoomBindings.Add({Binding.RoomId, Binding.SourceId, FSoftClassPath(Binding.ModuleClass.ToString())});
    }
    for (const FPuzzle& Puzzle : Runtime.Puzzles)
    {
        if (!Puzzle.GateConnectionId.IsNone())
        {
            Plan.PuzzleGateIds.Add(Puzzle.GateConnectionId);
        }
    }
    Plan.Layout = RestoreRoomLayout(Checkpoint, GetRuntimeRouteObjectiveId(Runtime.Mode, Checkpoint));
    return Plan;
}

}

FGirlSaviorExpeditionCheckpointAssembly CaptureAssembly(const FGirlSaviorResolvedExpeditionLayout& Layout, const FSoftObjectPath& Catalog,
    const FGirlSaviorExpeditionCheckpointMarker& EntryMarker)
{
    const auto& Budget = Layout.Request.Budget;
    FGirlSaviorExpeditionCheckpointAssembly Assembly;
    Assembly.Catalog = Catalog;
    Assembly.ShapeId = Layout.ShapeId;
    Assembly.bHasPocket = Layout.bHasPocket;
    Assembly.bPocketRequested = Layout.bPocketRequested;
    Assembly.CatalogRevision = Layout.CatalogRevision;
    Assembly.AlgorithmRevision = Layout.AlgorithmRevision;
    Assembly.Seed = Layout.Request.Seed;
    Assembly.GridStepCm = Layout.GridStepCm;
    Assembly.RequestedPathLength = Layout.PathLength;
    Assembly.PathLength = Layout.PathLength;
    Assembly.SecondBranchRoomCount = Layout.SecondBranchRoomCount;
    Assembly.WallCaps = Layout.WallCaps;
    Assembly.EntryMarkerId = EntryMarker.MarkerId;
    Assembly.EntryConnectionId = EntryMarker.ConnectionId;
    Assembly.EntryOpening = {EntryMarker.RoomId, EntryMarker.OpeningId};
    Assembly.Profile = Budget.Profile;
    Assembly.HeroLevel = Budget.Progress.HeroLevel;
    Assembly.UnlockedWeaponCount = Budget.Progress.UnlockedWeaponCount;
    Assembly.RescuedHeroineCount = Budget.Progress.RescuedHeroineCount;
    Assembly.WeaponRankSum = Budget.Progress.WeaponRankSum;
    Assembly.SupportRankSum = Budget.Progress.SupportRankSum;
    Assembly.PassiveRankSum = Budget.Progress.PassiveRankSum;
    Assembly.MissionMultiplier = Budget.MissionMultiplier;
    Assembly.ProgressFraction = Budget.ProgressFraction;
    Assembly.DifficultyBudget = Budget.DifficultyBudget;
    Assembly.NormalizedDifficulty = Budget.NormalizedDifficulty;
    Assembly.BasePathLength = Budget.BasePathLength;
    Assembly.UnlockIds = Layout.Request.Eligibility.UnlockIds;
    Assembly.KnownThreatIds = Layout.Request.Eligibility.KnownThreatIds;
    return Assembly;
}

namespace
{
bool HasSource(TConstArrayView<FGirlSaviorExpeditionCheckpointRoomSource> Sources, FName Room, FName Kind, FName Source)
{
    return Sources.ContainsByPredicate([Room, Kind, Source](const auto& Entry)
    {
        return Entry.RoomId == Room && Entry.Kind == Kind && Entry.SourceId == Source;
    });
}

template <typename ContentType>
bool HasCompatiblePayload(const FGirlSaviorRuntimeExpeditionContent& Content, const ContentType& Payload, FName SourceId)
{
    const FGirlSaviorRuntimeExpeditionPayloadBinding Binding{Payload.RoomId, SourceId,
        Payload.FamilyId, Payload.VariantId, Payload.Definition};
    return Content.CompatiblePayloads.Contains(Binding);
}

bool ValidateCheckpointPayloadDependencies(const FRuntimeRoute& Runtime, const FGirlSaviorRuntimeExpeditionContent& Content,
    FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics)
{
    for (const auto& Puzzle : Runtime.Puzzles)
    {
        if (!HasCompatiblePayload(Content, Puzzle, Puzzle.PuzzleId))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("The saved puzzle variant is unavailable"), Puzzle.PuzzleId);
        }
    }
    for (const auto& Side : Runtime.SideContent)
    {
        if (!HasCompatiblePayload(Content, Side, Side.SourceId))
        {
            return RejectRuntimeExpedition(Diagnostics, EFailure::Dependency, TEXT("The saved side content variant is unavailable"), Side.SourceId);
        }
    }
    return true;
}

bool HasValidRuntimeContentState(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    const FGirlSaviorRuntimeExpeditionPlan& Plan)
{
    const auto& Route = Checkpoint.Route;
    const auto& Runtime = Route.Runtime;
    const auto& Loot = Checkpoint.Loot;
    if (Runtime.Puzzles.Num() > FRuntimeRoute::MaxPuzzles || Runtime.SideContent.Num() > FRuntimeRoute::MaxSideContent
        || !Loot.UnlockedPuzzleCacheId.IsNone())
    {
        return false;
    }
    TMap<FName, int32> SourceCounts;
    for (const auto& Source : Route.Sources)
    {
        if (++SourceCounts.FindOrAdd(Source.RoomId) > FRuntimeRoute::MaxSourcesPerRoom)
        {
            return false;
        }
    }
    for (const auto& Source : Route.ConsumedSources)
    {
        if (!HasSource(Route.Sources, Source.RoomId, Source.Kind, Source.SourceId))
        {
            return false;
        }
    }
    TSet<FName> CampfireRooms;
    bool bHasBurningCampfire = false;
    for (const auto& Campfire : Checkpoint.Campfires)
    {
        const bool bBurning = Campfire.Phase == EGirlSaviorCampfirePhase::Burning;
        if (CampfireRooms.Contains(Campfire.RoomId) || (bHasBurningCampfire && bBurning)
            || !HasSource(Route.Sources, Campfire.RoomId, TEXT("Campfire"), Campfire.SourceId))
        {
            return false;
        }
        CampfireRooms.Add(Campfire.RoomId);
        bHasBurningCampfire |= bBurning;
    }

    TSet<FName> ChallengeRooms;
    TSet<FName> PuzzleFamilies;
    TSet<FName> ChallengeSources;
    TSet<FName> RewardCaches;
    TSet<FName> PuzzleGateIds;
    for (const auto& Puzzle : Runtime.Puzzles)
    {
        const auto* Cache = Loot.Caches.Find(Puzzle.CacheId);
        const bool bBlocking = Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking;
        if (Puzzle.PuzzleId.IsNone() || Puzzle.FamilyId.IsNone() || Puzzle.VariantId.IsNone() || !IsPackageAsset(Puzzle.Definition)
            || PuzzleFamilies.Contains(Puzzle.FamilyId) || ChallengeRooms.Contains(Puzzle.RoomId)
            || ChallengeSources.Contains(Puzzle.PuzzleId) || RewardCaches.Contains(Puzzle.CacheId)
            || !HasSource(Route.Sources, Puzzle.RoomId, TEXT("Puzzle"), Puzzle.PuzzleId)
            || !HasSource(Route.Sources, Puzzle.RoomId, TEXT("Cache"), Puzzle.CacheId)
            || (!bBlocking && Puzzle.Role != EGirlSaviorExpeditionPuzzleRole::Side) || Puzzle.Tier <= 0
            || Puzzle.ErrorCount < 0 || Puzzle.bHintUnlocked != (Puzzle.ErrorCount >= 2)
            || (Puzzle.bHintRevealed && !Puzzle.bHintUnlocked) || Puzzle.InputOrder.Num() > 32 || Puzzle.InputOrder.Contains(NAME_None)
            || !Cache || Cache->ResolvedAwards != Puzzle.Awards || (Cache->bOpened && !Puzzle.bSolved))
        {
            return false;
        }
        if (Puzzle.FamilyId == TEXT("MagicShootingGallery") && (bBlocking || Puzzle.ErrorCount || Puzzle.SwitchMask
            || !Puzzle.InputOrder.IsEmpty() || Puzzle.Tier != GirlSavior::Gallery::TierForVariant(Puzzle.VariantId)))
        {
            return false;
        }
        if (Puzzle.FamilyId == TEXT("MagicMirrors") && (bBlocking || Puzzle.ErrorCount != 0
            || Puzzle.Tier != GirlSavior::Mirrors::TierForVariant(Puzzle.VariantId)
            || !GirlSavior::Mirrors::IsValidPose(Puzzle.Tier, Puzzle.SwitchMask)
            || GirlSavior::Mirrors::Trace(Puzzle.Tier, Puzzle.SwitchMask).IsSolved(Puzzle.Tier) != Puzzle.bSolved))
        {
            return false;
        }
        if (Puzzle.FamilyId == TEXT("RunawayKey") && (!bBlocking || Puzzle.Tier != 1
            || Puzzle.SwitchMask > 1 || (Puzzle.bSolved && Puzzle.SwitchMask != 1))) { return false; }
        if (bBlocking)
        {
            const auto* Gate = Route.Connections.FindByPredicate([&Puzzle](const auto& Link)
            {
                return Link.ConnectionId == Puzzle.GateConnectionId;
            });
            if (!Gate || Gate->GatePurpose != EGatePurpose::Puzzle || PuzzleGateIds.Contains(Gate->ConnectionId)
                || Gate->bGateOpen != Puzzle.bSolved || Gate->First.RoomInstanceId != Puzzle.RoomId)
            {
                return false;
            }
            PuzzleGateIds.Add(Gate->ConnectionId);
        }
        else if (!Puzzle.GateConnectionId.IsNone())
        {
            return false;
        }
        ChallengeRooms.Add(Puzzle.RoomId);
        PuzzleFamilies.Add(Puzzle.FamilyId);
        ChallengeSources.Add(Puzzle.PuzzleId);
        RewardCaches.Add(Puzzle.CacheId);
    }

    TSet<FName> TrapFamilies;
    bool bHasTrapTrial = false;
    TSet<FName> EncounterRooms;
    for (const auto& Side : Runtime.SideContent)
    {
        const bool bTrap = Side.Kind == ESideKind::Trap;
        if (Side.SourceId.IsNone() || Side.FamilyId.IsNone() || Side.VariantId.IsNone() || !IsPackageAsset(Side.Definition)
            || ChallengeSources.Contains(Side.SourceId) || Side.Kind > ESideKind::MiniBoss || Side.Phase > ESidePhase::Resolved
            || !FMath::IsFinite(Side.PhaseRemainingSeconds) || Side.PhaseRemainingSeconds < 0.0
            || (Side.bRewardClaimed && Side.Phase != ESidePhase::Resolved
                && !AGirlSaviorRollingBoulder::HasEarnedMovingReward(Side))
            || !HasSource(Route.Sources, Side.RoomId, bTrap ? FName(TEXT("Trap")) : FName(TEXT("OptionalEncounter")), Side.SourceId)
            || (!bTrap && (Side.SourceId == Runtime.ObjectiveSourceId || Side.SourceId == Checkpoint.Objective.ObjectiveId)))
        {
            return false;
        }
        if (bTrap)
        {
            if (ChallengeRooms.Contains(Side.RoomId) || EncounterRooms.Contains(Side.RoomId) || TrapFamilies.Contains(Side.FamilyId)
                || (Side.FamilyId == TEXT("BetrayingFloor") && !AGirlSaviorBetrayingFloor::IsValidRecordedState(Side))
                || (Side.FamilyId == TEXT("StickySlime") && !AGirlSaviorStickySlime::IsValidRecordedState(Side))
                || (Side.FamilyId == TEXT("RollingBoulder") && !AGirlSaviorRollingBoulder::IsValidRecordedState(Side))
                || (Side.FamilyId == TEXT("DuckCurse") && !AGirlSaviorDuckCurse::IsValidRecordedState(Side))
                || (Side.FamilyId == TEXT("SlipperyFloor") && !AGirlSaviorSlipperyFloor::IsValidRecordedState(Side))
                || (bHasTrapTrial && !Side.RewardCacheId.IsNone()))
            {
                return false;
            }
            ChallengeRooms.Add(Side.RoomId);
            TrapFamilies.Add(Side.FamilyId);
            bHasTrapTrial |= !Side.RewardCacheId.IsNone();
        }
        else
        {
            if (EncounterRooms.Contains(Side.RoomId) || ChallengeRooms.Contains(Side.RoomId)
                || !Side.MechanismStateId.IsNone() || Side.PhaseRemainingSeconds != 0.0
                || !Plan.Spurs.ContainsByPredicate([&Side](const auto& Spur)
                    { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Side.RoomId; }))
            {
                return false;
            }
            EncounterRooms.Add(Side.RoomId);
        }
        if (!Side.RewardCacheId.IsNone())
        {
            const auto* Cache = Loot.Caches.Find(Side.RewardCacheId);
            if (!Cache || RewardCaches.Contains(Side.RewardCacheId) || Side.bRewardClaimed != Cache->bOpened
                || !HasSource(Route.Sources, Side.RoomId, TEXT("Cache"), Side.RewardCacheId))
            {
                return false;
            }
            RewardCaches.Add(Side.RewardCacheId);
        }
        else if (Side.Kind == ESideKind::MiniBoss || (Side.bRewardClaimed && !HasSource(Route.ConsumedSources,
            Side.RoomId, bTrap ? FName(TEXT("Trap")) : FName(TEXT("OptionalEncounter")), Side.SourceId)))
        {
            return false;
        }
        ChallengeSources.Add(Side.SourceId);
    }
    return PuzzleGateIds.Num() == Plan.PuzzleGateIds.Num();
}

bool ContainsReceivingOpening(const FGirlSaviorExpeditionCheckpointRoute& Route, FName ConnectionId,
    const FGirlSaviorRoomOpeningRef& ReceivingOpening, bool bRequireOpen = false)
{
    return Route.Connections.ContainsByPredicate([&](const auto& Link)
    {
        return Link.ConnectionId == ConnectionId && (Link.First == ReceivingOpening || Link.Second == ReceivingOpening)
            && (!bRequireOpen || Link.GatePurpose == EGatePurpose::None || Link.bGateOpen);
    });
}

bool IsCheckpointMarkerReachable(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Route = Checkpoint.Route;
    const auto& Marker = Checkpoint.Marker;
    if (!Marker.ConnectionId.IsNone() && !ContainsReceivingOpening(Route,
        Marker.ConnectionId, {Marker.RoomId, Marker.OpeningId}, true))
    {
        return false;
    }
    TArray<FName, TInlineAllocator<MaximumRuntimeExpeditionRooms>> Reached;
    Reached.Add(Route.Runtime.PrimaryPath[0]);
    for (int32 Index = 0; Index < Reached.Num(); ++Index)
    {
        const FName Room = Reached[Index];
        if (Room == Marker.RoomId)
        {
            return true;
        }
        for (const auto& Link : Route.Connections)
        {
            if (Link.GatePurpose != EGatePurpose::None && !Link.bGateOpen)
            {
                continue;
            }
            const FName Neighbor = Link.First.RoomInstanceId == Room ? Link.Second.RoomInstanceId
                : Link.Second.RoomInstanceId == Room ? Link.First.RoomInstanceId : NAME_None;
            if (!Neighbor.IsNone())
            {
                Reached.AddUnique(Neighbor);
            }
        }
    }
    return false;
}
}

bool HasValidRuntimeExpeditionCheckpointRoute(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Route = Checkpoint.Route;
    const auto& Assembly = Route.Assembly;
    const auto& Runtime = Route.Runtime;
    if (!Route.IsRuntimeGenerated() || Checkpoint.RecordVersion < FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion
        || Checkpoint.RecordVersion > FGirlSaviorExpeditionCheckpoint::LatestSupportedRecordVersion
        || Runtime.ProfileId.IsNone() || Runtime.ProfileRevision <= 0 || Runtime.RegionId.IsNone()
        || !MatchesRunType(Runtime.Mode, Checkpoint.RunType) || Runtime.PrimaryPath.IsEmpty()
        || Runtime.PrimaryPath.Num() > MaximumRuntimeExpeditionRooms || Runtime.AlternatePath.Num() > MaximumRuntimeExpeditionRooms
        || Runtime.OrderedMilestoneSourceIds.Num() > MaximumRuntimeExpeditionRooms || Runtime.Spurs.Num() > FRuntimeRoute::MaxSpurs
        || Runtime.Puzzles.Num() > FRuntimeRoute::MaxPuzzles || Runtime.SideContent.Num() > FRuntimeRoute::MaxSideContent
        || Runtime.RoomBindings.Num() != Route.Rooms.Num() || Route.Rooms.Num() > MaximumRuntimeExpeditionRooms
        || Route.Connections.Num() > MaximumRuntimeExpeditionRooms || Assembly.WallCaps.Num() > FRuntimeRoute::MaxWallCaps
        || !IsPackageAsset(Runtime.ArchClass) || !IsPackageAsset(Runtime.GateClass) || !IsPackageAsset(Runtime.WallCapClass)
        || Assembly.EntryMarkerId.IsNone() || Assembly.RequestedPathLength != Assembly.PathLength
        || Assembly.EntryOpening.RoomInstanceId != Runtime.PrimaryPath[0]
        || Assembly.EntryOpening.OpeningId.IsNone() != Assembly.EntryConnectionId.IsNone()
        || (!Assembly.EntryConnectionId.IsNone() && !ContainsReceivingOpening(Route, Assembly.EntryConnectionId, Assembly.EntryOpening)))
    {
        return false;
    }
    if (Checkpoint.Trigger == ETrigger::InitialLaunch && (Checkpoint.Marker.RoomId != Runtime.PrimaryPath[0]
        || Checkpoint.Marker.MarkerId != Assembly.EntryMarkerId))
    {
        return false;
    }
    TSet<FGirlSaviorRoomOpeningRef> WallCaps;
    for (const auto& Cap : Assembly.WallCaps)
    {
        const auto* Room = Route.Rooms.FindByPredicate([&Cap](const auto& Row) { return Row.RoomId == Cap.RoomInstanceId; });
        if (!Room || Cap.OpeningId.IsNone() || WallCaps.Contains(Cap) || Room->ActiveOpeningIds.Contains(Cap.OpeningId))
        {
            return false;
        }
        WallCaps.Add(Cap);
    }
    for (const FBinding& Binding : Runtime.RoomBindings)
    {
        if (!IsPackageAsset(Binding.ModuleClass) || Binding.ModuleGeometrySignature == 0)
        {
            return false;
        }
    }
    bool bObjectiveGateShouldBeOpen = Checkpoint.Objective.bCompleted;
    if (Runtime.Mode == EMode::WeaponSearch)
    {
        int32 RequiredDefenders = 0;
        int32 DefeatedDefenders = 0;
        for (const auto& Source : Route.Sources)
        {
            if (Source.Kind == TEXT("RequiredEnemy"))
            {
                ++RequiredDefenders;
                DefeatedDefenders += HasSource(Route.ConsumedSources, Source.RoomId, Source.Kind, Source.SourceId) ? 1 : 0;
            }
        }
        bObjectiveGateShouldBeOpen = RequiredDefenders > 0 && DefeatedDefenders == RequiredDefenders;
        if (Checkpoint.Launch.RewardWeaponId.IsNone() || (Checkpoint.Objective.bCompleted && !bObjectiveGateShouldBeOpen))
        {
            return false;
        }
    }
    for (const auto& Link : Route.Connections)
    {
        if (Link.GatePurpose == EGatePurpose::Objective && Link.bGateOpen != bObjectiveGateShouldBeOpen)
        {
            return false;
        }
    }
    const auto Plan = ReadPlan(Checkpoint);
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    return ValidateRuntimeExpeditionTopology(Plan, Diagnostics) && HasValidRuntimeContentState(Checkpoint, Plan)
        && IsCheckpointMarkerReachable(Checkpoint);
}

bool TryBindRuntimeExpeditionCheckpointRoute(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const FGirlSaviorRuntimeExpeditionContent& Content, const FGirlSaviorExpeditionCheckpointMarker& EntryMarker,
    FGirlSaviorExpeditionCheckpoint& InOutCheckpoint, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics,
    const TArray<FGirlSaviorMaterialAward>& SideRewardBasis)
{
    if (!ValidateRuntimeExpeditionPlan(Plan, Content, OutDiagnostics))
    {
        return false;
    }
    if (InOutCheckpoint.MissionId != Plan.Layout.Request.MissionId
        || GetRuntimeRouteObjectiveId(Plan.Mode, InOutCheckpoint) != Plan.Layout.Request.ObjectiveId
        || !MatchesRunType(Plan.Mode, InOutCheckpoint.RunType) || EntryMarker.RoomId != Plan.PrimaryPath[0]
        || EntryMarker.MarkerId.IsNone())
    {
        return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency, TEXT("The staged run or departure marker does not match the admitted route"));
    }

    FGirlSaviorExpeditionCheckpoint Candidate = InOutCheckpoint;
    Candidate.RecordVersion = FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion;
    Candidate.TypeSnapshot = Plan.Layout.Request.Budget.TypeSnapshot;
    auto& Route = Candidate.Route;
    Route.Format = EGirlSaviorExpeditionCheckpointRouteFormat::RuntimeGenerated;
    Route.Assembly = CaptureAssembly(Plan.Layout, Plan.Catalog, EntryMarker);
    auto& Runtime = Route.Runtime;
    if (!Route.Puzzle.PuzzleId.IsNone())
    {
        Runtime.Puzzles = {MoveTemp(Route.Puzzle)};
    }
    Route.Puzzle = {};
    Runtime.ProfileId = Plan.ProfileId;
    Runtime.ProfileRevision = Plan.ProfileRevision;
    Runtime.RegionId = Plan.RegionId;
    Runtime.Mode = Plan.Mode;
    Runtime.ArchClass = Plan.ArchClass;
    Runtime.GateClass = Plan.GateClass;
    Runtime.WallCapClass = Plan.WallCapClass;
    Runtime.PrimaryPath = Plan.PrimaryPath;
    Runtime.AlternatePath = Plan.AlternatePath;
    Runtime.Spurs = Plan.Spurs;
    Runtime.OrderedMilestoneSourceIds = Plan.Milestones.OrderedMilestoneSourceIds;
    Runtime.StartSourceId = Plan.Milestones.StartSourceId;
    Runtime.EarlyExitSourceId = Plan.Milestones.EarlyExitSourceId;
    Runtime.ObjectiveSourceId = Plan.Milestones.ObjectiveSourceId;
    Runtime.FinalExitSourceId = Plan.Milestones.FinalExitSourceId;
    Runtime.FinalGateId = Plan.Milestones.FinalGateId;

    if (Plan.ProfileRevision >= 4)
    {
        const auto* Gate = Runtime.Puzzles.FindByPredicate([](const auto& Puzzle)
            { return Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking; });
        const auto PrimaryAwards = Gate ? Gate->Awards : Runtime.Puzzles.IsEmpty() ? SideRewardBasis : Runtime.Puzzles[0].Awards;
        const bool bBlocking = Gate != nullptr;
        const auto Awards = GirlSavior::Puzzles::GetTableSideAwards(PrimaryAwards, bBlocking);
        Runtime.SideContent.Reset();
        for (const auto& Room : Plan.Layout.Rooms)
        {
            const bool bTrap = IsRuntimeTrapRole(Room.RoleId);
            if (!bTrap && !FGirlSaviorSideChallenge::IsChallenge(Room.RoleId)) { continue; }
            const auto SetIdentity = [&](auto& Row)
            {
                Row.RoomId = Room.SlotId;
                Row.FamilyId = Room.RoleId;
                Row.VariantId = Room.VariantId;
                Row.Definition = FGirlSaviorSideChallenge::Definition(Room.RoleId);
            };
            if (bTrap || FGirlSaviorSideChallenge::IsBattle(Room.RoleId))
            {
                auto& Side = Runtime.SideContent.AddDefaulted_GetRef();
                SetIdentity(Side);
                Side.SourceId = FGirlSaviorSideChallenge::Source(Room.SlotId);
                if (bTrap)
                {
                    if (Room.VariantId.ToString().EndsWith(TEXT(".Trial")))
                    {
                        Side.RewardCacheId = FGirlSaviorSideChallenge::Cache(Room.SlotId);
                    }
                    continue;
                }
                Side.Kind = Room.RoleId == TEXT("SpurElite") ? ESideKind::Elite : ESideKind::MiniBoss;
                Side.RewardCacheId = FGirlSaviorSideChallenge::Cache(Room.SlotId);
            }
            else
            {
                auto& Puzzle = Runtime.Puzzles.AddDefaulted_GetRef();
                SetIdentity(Puzzle);
                Puzzle.PuzzleId = FGirlSaviorSideChallenge::Source(Room.SlotId);
                Puzzle.CacheId = FGirlSaviorSideChallenge::Cache(Room.SlotId);
                Puzzle.Role = EGirlSaviorExpeditionPuzzleRole::Side;
                const bool bMirrors = Room.RoleId == TEXT("MagicMirrors");
                const bool bGallery = Room.RoleId == TEXT("MagicShootingGallery");
                Puzzle.Tier = bMirrors ? GirlSavior::Mirrors::TierForVariant(Room.VariantId)
                    : bGallery ? GirlSavior::Gallery::TierForVariant(Room.VariantId) : 1;
                Puzzle.Awards = (bMirrors || bGallery) ? GirlSavior::Puzzles::TieredSideAwards(PrimaryAwards, bBlocking, Puzzle.Tier) : Awards;
            }
        }
    }
    Runtime.RoomBindings.Reset(Plan.RoomBindings.Num());
    WriteCheckpointPlacements(Plan.Layout, Route);
    for (const auto& Room : Plan.Layout.Rooms)
    {
        const auto& Binding = *Plan.RoomBindings.FindByPredicate([&Room](const auto& Entry) { return Entry.RoomId == Room.SlotId; });
        const auto* Module = FindModule(Content, Room, Binding.SourceId, Binding.ModuleClass);
        Runtime.RoomBindings.Add({Binding.RoomId, Binding.SourceId, Binding.ModuleClass,
            DescribeModuleGeometry(*Module, Content.ConnectionRules)});
    }
    if (!ValidateCheckpointPayloadDependencies(Runtime, Content, OutDiagnostics))
    {
        return false;
    }
    InOutCheckpoint = MoveTemp(Candidate);
    return true;
}

bool TryCaptureRuntimeExpeditionRoute(const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const FGirlSaviorRuntimeExpeditionContent& Content, const FGirlSaviorExpeditionCheckpointMarker& EntryMarker,
    FGirlSaviorExpeditionCheckpoint& InOutCheckpoint, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    FGirlSaviorExpeditionCheckpoint Candidate = InOutCheckpoint;
    if (!TryBindRuntimeExpeditionCheckpointRoute(Plan, Content, EntryMarker, Candidate, OutDiagnostics))
    {
        return false;
    }
    if (!HasValidRuntimeExpeditionCheckpointRoute(Candidate))
    {
        return RejectRuntimeExpedition(OutDiagnostics, EFailure::Graph, TEXT("Staged runtime route state does not match the admitted layout"));
    }
    InOutCheckpoint = MoveTemp(Candidate);
    return true;
}

bool TryRestoreRuntimeExpeditionRoute(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    const FSoftObjectPath& ExpectedDestinationMap, const FGirlSaviorRuntimeExpeditionContent& Content,
    FGirlSaviorRuntimeExpeditionPlan& OutPlan, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    OutPlan = {};
    OutDiagnostics = {};
    if (ExpectedDestinationMap != Checkpoint.DestinationMap || !Checkpoint.IsStructurallyValid() || !Checkpoint.Route.IsRuntimeGenerated())
    {
        return RejectRuntimeExpedition(OutDiagnostics, EFailure::Graph, TEXT("The checkpoint route, arrival, or destination is invalid"));
    }
    auto Plan = ReadPlan(Checkpoint);
    const auto& Runtime = Checkpoint.Route.Runtime;
    auto SelectedContent = Content;
    SelectedContent.Modules.Reset(Runtime.RoomBindings.Num());
    TSet<const FGirlSaviorRuntimeExpeditionModule*> SelectedModules;
    for (const auto& Binding : Runtime.RoomBindings)
    {
        const auto& Room = *Plan.Layout.Rooms.FindByPredicate([&Binding](const auto& Entry) { return Entry.SlotId == Binding.RoomId; });
        const auto* Module = FindModule(Content, Room, Binding.SourceId, Binding.ModuleClass);
        if (!Module || Module->Openings.Num() > FRuntimeRoute::MaxDeclaredOpeningsPerRoom
            || DescribeModuleGeometry(*Module, Content.ConnectionRules) != Binding.ModuleGeometrySignature)
        {
            return RejectRuntimeExpedition(OutDiagnostics, EFailure::Dependency,
                TEXT("Saved room dependency is missing, ambiguous or has different geometry"), Binding.RoomId);
        }
        if (!SelectedModules.Contains(Module))
        {
            SelectedModules.Add(Module);
            SelectedContent.Modules.Add(*Module);
        }
    }
    if (!ValidateRuntimeExpeditionPlan(Plan, SelectedContent, OutDiagnostics)
        || !ValidateCheckpointPayloadDependencies(Runtime, Content, OutDiagnostics))
    {
        return false;
    }
    OutPlan = MoveTemp(Plan);
    return true;
}
}

bool FGirlSaviorExpeditionCheckpointRoute::MatchesFrozenRuntimeRoute(const FGirlSaviorExpeditionCheckpointRoute& Other) const
{
    if (!IsRuntimeGenerated() && !Other.IsRuntimeGenerated())
    {
        return true;
    }
    if (Format != Other.Format)
    {
        return false;
    }
    const auto WithoutRunState = [](const FGirlSaviorExpeditionCheckpointRoute& Route)
    {
        auto Frozen = Route;
        Frozen.RescuePhase = EGirlSaviorExpeditionCheckpointRescuePhase::Inactive;
        Frozen.ConsumedSources.Reset();
        for (auto& Room : Frozen.Rooms)
        {
            Room.bVisited = Room.bEntryCheckpointHandled = Room.bEntryCheckpointSuppressed = false;
        }
        for (auto& Link : Frozen.Connections)
        {
            Link.bGateOpen = false;
        }
        for (auto& Puzzle : Frozen.Runtime.Puzzles)
        {
            Puzzle.ErrorCount = 0;
            Puzzle.SwitchMask = 0;
            Puzzle.bHintUnlocked = Puzzle.bHintRevealed = Puzzle.bRequestRead = Puzzle.bSolved = false;
        }
        for (auto& Side : Frozen.Runtime.SideContent)
        {
            Side.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Ready;
            Side.bRewardClaimed = false;
            Side.MechanismStateId = NAME_None;
            Side.PhaseRemainingSeconds = 0.0;
            Side.BoulderContacts.Reset();
        }
        return Frozen;
    };
    const auto Left = WithoutRunState(*this);
    const auto Right = WithoutRunState(Other);
    return StaticStruct()->CompareScriptStruct(&Left, &Right, 0);
}

bool FGirlSaviorExpeditionCheckpointRoute::PreservesRuntimeRouteProgressFrom(const FGirlSaviorExpeditionCheckpointRoute& Previous) const
{
    if (!IsRuntimeGenerated())
    {
        return !Previous.IsRuntimeGenerated();
    }
    if (!Previous.IsRuntimeGenerated() || Rooms.Num() != Previous.Rooms.Num()
        || Runtime.Puzzles.Num() != Previous.Runtime.Puzzles.Num() || Runtime.SideContent.Num() != Previous.Runtime.SideContent.Num())
    {
        return false;
    }
    for (int32 Index = 0; Index < Rooms.Num(); ++Index)
    {
        if (Previous.Rooms[Index].bVisited && !Rooms[Index].bVisited)
        {
            return false;
        }
    }
    for (const auto& Source : Previous.ConsumedSources)
    {
        if (!GirlSavior::ExpeditionAssembly::HasSource(ConsumedSources, Source.RoomId, Source.Kind, Source.SourceId))
        {
            return false;
        }
    }
    for (int32 Index = 0; Index < Runtime.Puzzles.Num(); ++Index)
    {
        const auto& Old = Previous.Runtime.Puzzles[Index];
        const auto& New = Runtime.Puzzles[Index];
        if ((Old.FamilyId == TEXT("RunawayKey") && New.SwitchMask < Old.SwitchMask)
            || (Old.bSolved && !New.bSolved) || (Old.bHintRevealed && !New.bHintRevealed) || New.ErrorCount < Old.ErrorCount)
        {
            return false;
        }
    }
    for (int32 Index = 0; Index < Runtime.SideContent.Num(); ++Index)
    {
        const auto& Old = Previous.Runtime.SideContent[Index];
        const auto& New = Runtime.SideContent[Index];
        if ((Old.bRewardClaimed && !New.bRewardClaimed) || New.Phase < Old.Phase
            || Old.BoulderContacts.ContainsByPredicate([&New](FName Id) { return !New.BoulderContacts.Contains(Id); })
            || (Old.Kind == EGirlSaviorRuntimeCheckpointSideContentKind::Trap
                && ((Old.Phase == EGirlSaviorRuntimeCheckpointSideContentPhase::Active && New.Phase == Old.Phase
                        && New.PhaseRemainingSeconds > Old.PhaseRemainingSeconds)
                    || (Old.MechanismStateId.ToString().EndsWith(TEXT(".TrialComplete"))
                        && !New.MechanismStateId.ToString().EndsWith(TEXT(".TrialComplete"))))))
        {
            return false;
        }
    }
    return true;
}
