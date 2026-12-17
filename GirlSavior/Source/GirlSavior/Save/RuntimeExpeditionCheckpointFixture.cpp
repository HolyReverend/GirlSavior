#include "Save/RuntimeExpeditionCheckpointFixture.h"

#if WITH_DEV_AUTOMATION_TESTS || (UE_BUILD_DEVELOPMENT && !WITH_EDITOR)
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionAdmission.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"

namespace GirlSavior::ExpeditionAssembly::Tests
{
namespace
{
using ESide = EGirlSaviorRoomSide;
using EInsert = EGirlSaviorRoomInsert;
using EGatePurpose = EGirlSaviorExpeditionGatePurpose;
using EPuzzleRole = EGirlSaviorExpeditionPuzzleRole;
using ESideKind = EGirlSaviorRuntimeCheckpointSideContentKind;

const FIntPoint SideDirections[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
const FName OpeningIds[] = {TEXT("East"), TEXT("North"), TEXT("West"), TEXT("South")};
constexpr int32 RoomWidthInGridSteps = 12;

FString FixtureAssetPath(const FString& Name, bool bClass = false)
{
    return FString::Printf(TEXT("/Game/TestFixtures/Step39/%s.%s%s"), *Name, *Name, bClass ? TEXT("_C") : TEXT(""));
}

FName AddRoom(FRuntimeCheckpointFixture& Fixture, FIntPoint Center, bool bRiskBranch = false)
{
    auto& Layout = Fixture.Plan.Layout;
    auto& Room = Layout.Rooms.AddDefaulted_GetRef();
    const FString Name = FString::Printf(TEXT("Room_%02d"), Layout.Rooms.Num());
    Room.SlotId = FName(*Name);
    Room.RoleId = TEXT("Passage");
    Room.TemplateId = FName(*Name);
    Room.VariantId = TEXT("Standard");
    Room.GridCenter = Center;
    Room.bRiskBranch = bRiskBranch;
    const auto ModuleClass = FSoftClassPath(FixtureAssetPath(Name, true));
    Fixture.Plan.RoomBindings.Add({Room.SlotId, Room.SlotId, ModuleClass});
    return Room.SlotId;
}

FGirlSaviorResolvedExpeditionRoom& FindRoom(FRuntimeCheckpointFixture& Fixture, FName RoomId)
{
    return *Fixture.Plan.Layout.Rooms.FindByPredicate([RoomId](const auto& Room) { return Room.SlotId == RoomId; });
}

void AddPathConnections(FRuntimeCheckpointFixture& Fixture, TConstArrayView<FName> RoomIds)
{
    auto& Layout = Fixture.Plan.Layout;
    for (int32 Index = 1; Index < RoomIds.Num(); ++Index)
    {
        const FName FromId = RoomIds[Index - 1];
        const FName ToId = RoomIds[Index];
        if (Layout.Connections.ContainsByPredicate([FromId, ToId](const auto& Entry)
            { return Entry.First.RoomInstanceId == FromId && Entry.Second.RoomInstanceId == ToId; }))
        {
            continue;
        }
        auto& From = FindRoom(Fixture, FromId);
        auto& To = FindRoom(Fixture, ToId);
        const FIntPoint Direction = (To.GridCenter - From.GridCenter) / RoomWidthInGridSteps;
        const int32 Side = Direction.X > 0 ? 0 : Direction.Y > 0 ? 1 : Direction.X < 0 ? 2 : 3;
        const FName FromOpening = OpeningIds[Side];
        const FName ToOpening = OpeningIds[(Side + 2) % 4];
        From.ActiveOpeningIds.Add(FromOpening);
        To.ActiveOpeningIds.Add(ToOpening);
        const bool bFinalGate = ToId == (Fixture.Plan.Mode == EGirlSaviorExpeditionMode::WeaponSearch
            ? Fixture.Plan.Milestones.ObjectiveSourceId : Fixture.Plan.PrimaryPath.Last());
        const FName LinkId = bFinalGate ? Fixture.Plan.Milestones.FinalGateId
            : FName(*FString::Printf(TEXT("Link_%s_%s"), *FromId.ToString(), *ToId.ToString()));
        Layout.Connections.Add({LinkId, {FromId, FromOpening}, {ToId, ToOpening},
            bFinalGate ? EInsert::Gate : EInsert::Arch, bFinalGate ? EGatePurpose::Objective : EGatePurpose::None});
    }
}

void AddModules(FRuntimeCheckpointFixture& Fixture)
{
    auto& Content = Fixture.Content;
    for (int32 Index = 0; Index < Fixture.Plan.Layout.Rooms.Num(); ++Index)
    {
        const auto& Room = Fixture.Plan.Layout.Rooms[Index];
        const auto& Binding = Fixture.Plan.RoomBindings[Index];
        auto& Module = Content.Modules.AddDefaulted_GetRef();
        Module.Payload = Room;
        Module.SourceId = Binding.SourceId;
        Module.ModuleClass = Binding.ModuleClass;
        Module.FootprintInGridSteps = {RoomWidthInGridSteps, RoomWidthInGridSteps};
        Module.AllowedYawQuarterTurns = {0};
        Module.AllowedActiveOpeningSets.AddDefaulted_GetRef().OpeningIds = Room.ActiveOpeningIds;
        for (int32 Side = 0; Side < UE_ARRAY_COUNT(OpeningIds); ++Side)
        {
            auto& Opening = Module.Openings.AddDefaulted_GetRef();
            Opening.OpeningId = OpeningIds[Side];
            Opening.Side = static_cast<ESide>(Side);
            Opening.FormatId = Content.ConnectionRules.FormatId;
            Opening.AllowedInserts = {EInsert::Arch, EInsert::Gate, EInsert::Wall};
            const FIntPoint Normal = SideDirections[Side];
            const double LandingOffsetCm = RoomWidthInGridSteps * Content.ConnectionRules.GridStepCm / 2.0 - 150.0;
            Opening.EntryTransformLocal = FTransform(FRotator(0.0, ((Side + 2) % 4) * 90.0, 0.0),
                FVector(Normal.X * LandingOffsetCm, Normal.Y * LandingOffsetCm, 100.0));
            if (!Room.ActiveOpeningIds.Contains(Opening.OpeningId))
            {
                Fixture.Plan.Layout.WallCaps.Add({Room.SlotId, Opening.OpeningId});
            }
        }
    }
}

void AddPuzzle(FRuntimeCheckpointFixture& Fixture, FName RoomId, const FString& Name, bool bBlocking = false)
{
    auto& Checkpoint = Fixture.Checkpoint;
    auto& Puzzle = Checkpoint.Route.Runtime.Puzzles.AddDefaulted_GetRef();
    Puzzle.RoomId = RoomId;
    Puzzle.PuzzleId = FName(*Name);
    Puzzle.FamilyId = FName(*FString::Printf(TEXT("%sFamily"), *Name));
    Puzzle.VariantId = TEXT("Standard");
    Puzzle.Definition = FSoftObjectPath(FixtureAssetPath(Name));
    Puzzle.CacheId = FName(*FString::Printf(TEXT("%sCache"), *Name));
    Puzzle.Role = bBlocking ? EPuzzleRole::Blocking : EPuzzleRole::Side;
    Puzzle.Tier = 1;
    Puzzle.InputOrder = {TEXT("First"), TEXT("Second")};
    Checkpoint.Loot.Caches.Add(Puzzle.CacheId);
    Checkpoint.Route.Sources.Add({RoomId, TEXT("Puzzle"), Puzzle.PuzzleId});
    Checkpoint.Route.Sources.Add({RoomId, TEXT("Cache"), Puzzle.CacheId});
    Fixture.Content.CompatiblePayloads.Add({RoomId, Puzzle.PuzzleId, Puzzle.FamilyId, Puzzle.VariantId, Puzzle.Definition});
    if (bBlocking)
    {
        auto* Gate = Fixture.Plan.Layout.Connections.FindByPredicate([RoomId](const auto& Link)
            { return Link.First.RoomInstanceId == RoomId; });
        Gate->InsertKind = EInsert::Gate;
        Gate->GatePurpose = EGatePurpose::Puzzle;
        Puzzle.GateConnectionId = Gate->ConnectionId;
        Fixture.Plan.PuzzleGateIds.Add(Gate->ConnectionId);
    }
}

void AddSideContent(FRuntimeCheckpointFixture& Fixture, FName RoomId, const FString& Name, ESideKind Kind)
{
    auto& Checkpoint = Fixture.Checkpoint;
    auto& Side = Checkpoint.Route.Runtime.SideContent.AddDefaulted_GetRef();
    Side.RoomId = RoomId;
    Side.SourceId = FName(*Name);
    Side.FamilyId = FName(*FString::Printf(TEXT("%sFamily"), *Name));
    Side.VariantId = TEXT("Standard");
    Side.Definition = FSoftObjectPath(FixtureAssetPath(Name));
    Side.Kind = Kind;
    const FName SourceKind = Kind == ESideKind::Trap ? FName(TEXT("Trap")) : FName(TEXT("OptionalEncounter"));
    Checkpoint.Route.Sources.Add({RoomId, SourceKind, Side.SourceId});
    if (Kind == ESideKind::MiniBoss)
    {
        Side.RewardCacheId = FName(*FString::Printf(TEXT("%sCache"), *Name));
        Checkpoint.Loot.Caches.Add(Side.RewardCacheId);
        Checkpoint.Route.Sources.Add({RoomId, TEXT("Cache"), Side.RewardCacheId});
    }
    Fixture.Content.CompatiblePayloads.Add({RoomId, Side.SourceId, Side.FamilyId, Side.VariantId, Side.Definition});
}


void FillCombatCapacity(FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    // Match the checkpoint codec's top-level combat row limits.
    constexpr int32 EnemyCapacity = 512;
    constexpr int32 ProjectileCapacity = 512;
    auto& Combat = Checkpoint.Combat;
    Combat.Enemies.Reserve(EnemyCapacity);
    Combat.Projectiles.Reserve(ProjectileCapacity);
    const FSoftObjectPath EnemyDefinition(FixtureAssetPath(TEXT("Enemy")));
    const FSoftClassPath ProjectileClass(FixtureAssetPath(TEXT("Projectile"), true));
    for (int32 Index = 0; Index < EnemyCapacity; ++Index)
    {
        auto& Enemy = Combat.Enemies.AddDefaulted_GetRef();
        Enemy.EnemyId = FName(*FString::Printf(TEXT("VisitFixture.Enemy.%03d"), Index));
        Enemy.RoomId = Checkpoint.Route.Rooms[Index % Checkpoint.Route.Rooms.Num()].RoomId;
        Enemy.OccupiedRoomId = Enemy.RoomId;
        Enemy.RegistrationOrder = Index;
        Enemy.WaveGroupId = Index + 1;
        Enemy.WaveMemberIndex = 0;
        Enemy.Definition = EnemyDefinition;
        Enemy.Location = FVector(Index % 8 * 80.0, Index % 7 * 80.0, 100.0);
    }
    Combat.NextEnemyRegistrationOrder = EnemyCapacity;
    Combat.Wave.NextGroupId = EnemyCapacity + 1;
    Combat.Wave.GroupsCommitted = EnemyCapacity;
    for (int32 Index = 0; Index < ProjectileCapacity; ++Index)
    {
        auto& Projectile = Combat.Projectiles.AddDefaulted_GetRef();
        Projectile.ProjectileId = Index + 1;
        Projectile.ProjectileClass = ProjectileClass;
        Projectile.RadiusCm = 4.0;
        Projectile.SpeedCmPerSecond = 900.0;
        Projectile.MaxDistanceCm = 1800.0;
        Projectile.RemainingLifetimeSeconds = 1.0;
    }
}

bool TryMakeFixture(int32 PhysicalRoomCount, const FGirlSaviorExpeditionSpec& Spec, bool bVisitFixture,
    bool bIncludeTransferableCargo, bool bCapacityStress, FRuntimeCheckpointFixture& OutFixture,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    OutFixture = {};
    OutDiagnostics = {};
    if (PhysicalRoomCount < 28 || PhysicalRoomCount > 51)
    {
        return false;
    }

    FRuntimeCheckpointFixture Fixture;
    auto& Content = Fixture.Content;
    auto& Plan = Fixture.Plan;
    auto& Layout = Plan.Layout;
    auto& Checkpoint = Fixture.Checkpoint;
    using EMode = EGirlSaviorExpeditionMode;
    using ERun = EGirlSaviorExpeditionResultRunType;
    using EKind = EGirlSaviorExpeditionObjectiveKind;
    using EProfile = EGirlSaviorExpeditionSelectionProfile;
    auto& Budget = Layout.Request.Budget;
    Content.MissionId = Spec.MissionId;
    Content.RegionId = Spec.RegionId;
    Content.Mode = Spec.Mode;
    auto& Objective = Checkpoint.Objective;
    switch (Spec.Mode)
    {
    case EMode::HeroineRescue:
        Checkpoint.RunType = ERun::HeroineRescue;
        Objective.Kind = EKind::HeroineRescue;
        Objective.ObjectiveId = Spec.RescuedHeroineId;
        Budget.Profile = EProfile::Rescue;
        break;
    case EMode::Hunt:
        Checkpoint.RunType = ERun::Hunt;
        Objective.Kind = EKind::MarkedEliteDefeat;
        Objective.ObjectiveId = Spec.Hunt.TargetInstanceId;
        Objective.CurrentCount = 0;
        Objective.TargetCount = 1;
        Budget.Profile = EProfile::Hunt;
        break;
    case EMode::WeaponSearch:
        Checkpoint.RunType = ERun::Weapon;
        Checkpoint.Launch.RewardWeaponId = Spec.RewardWeaponId;
        Objective.Kind = EKind::WeaponPickup;
        Objective.ObjectiveId = TEXT("FindWeapon");
        Budget.Profile = EProfile::WeaponSearch;
        break;
    case EMode::ResourceGathering:
        Checkpoint.RunType = ERun::ResourceGathering;
        Objective.Kind = EKind::OpenMarkedCaches;
        Objective.ObjectiveId = Spec.ResourceGathering.ObjectiveId;
        Objective.CurrentCount = 0;
        Objective.TargetCount = 2;
        Budget.Profile = EProfile::ResourceGathering;
        break;
    case EMode::Reconnaissance:
        Checkpoint.RunType = ERun::Reconnaissance;
        Checkpoint.Reconnaissance = Spec.Reconnaissance;
        Objective.Kind = EKind::SurveyLandmarks;
        Objective.ObjectiveId = Spec.Reconnaissance.ObjectiveId;
        Objective.CurrentCount = 0;
        Objective.TargetCount = 2;
        Budget.Profile = EProfile::Reconnaissance;
        break;
    default:
        return false;
    }
    const bool bWeaponSearch = Spec.Mode == EMode::WeaponSearch;
    const bool bGathering = Spec.Mode == EMode::ResourceGathering;
    Content.ObjectiveId = bWeaponSearch ? Spec.RewardWeaponId : Objective.ObjectiveId;
    Content.Revision = 3;
    Content.Catalog = Spec.LaunchPolicy.AssemblyCatalog.IsNull()
        ? FSoftObjectPath(FixtureAssetPath(TEXT("Catalog"))) : Spec.LaunchPolicy.AssemblyCatalog.ToSoftObjectPath();
    Content.ArchClass = FSoftClassPath(FixtureAssetPath(TEXT("Arch"), true));
    Content.GateClass = FSoftClassPath(FixtureAssetPath(TEXT("Gate"), true));
    Content.WallCapClass = FSoftClassPath(FixtureAssetPath(TEXT("WallCap"), true));
    Content.ConnectionRules.GridStepCm = 100.0;
    Plan.ProfileId = TEXT("Rescue.RuntimeFixture");
    Plan.ProfileRevision = 2;
    Plan.RegionId = Content.RegionId;
    Plan.Mode = Content.Mode;
    Plan.Catalog = Content.Catalog;
    Plan.ArchClass = Content.ArchClass;
    Plan.GateClass = Content.GateClass;
    Plan.WallCapClass = Content.WallCapClass;
    Plan.SelectedPhysicalRoomCount = PhysicalRoomCount;
    Layout.CatalogRevision = Content.Revision;
    Layout.GridStepCm = Content.ConnectionRules.GridStepCm;
    Layout.Request.MissionId = Content.MissionId;
    Layout.Request.ObjectiveId = Content.ObjectiveId;
    Layout.Request.Seed = 39;
    Layout.Request.Budget.Progress.HeroLevel = 1;
    Layout.Request.Budget.Progress.UnlockedWeaponCount = 1;
    Layout.Request.Budget.MissionMultiplier = 1.0;
    Layout.Request.Budget.DifficultyBudget = 2.75;
    Layout.Request.Budget.BasePathLength = 19;

    TArray<FName> Prefix;
    for (int32 RoomIndex = -8; RoomIndex <= 0; ++RoomIndex)
    {
        Prefix.Add(AddRoom(Fixture, {RoomIndex * RoomWidthInGridSteps, 0}));
    }
    Plan.PrimaryPath = Prefix;
    TArray<FName> Suffix;
    if (bWeaponSearch)
    {
        // The linear 50-room control is 600 cells long. Leave one room of margin at its far end.
        Content.MaximumGridCorner.X = (PhysicalRoomCount + 1) * RoomWidthInGridSteps;
        for (int32 Index = 1; Index <= PhysicalRoomCount - Prefix.Num(); ++Index)
        {
            Suffix.Add(AddRoom(Fixture, {Index * RoomWidthInGridSteps, 0}));
        }
        Plan.PrimaryPath.Append(Suffix);
    }
    else
    {
        Plan.AlternatePath = Prefix;
        for (const FIntPoint Center : {FIntPoint(0, 12), FIntPoint(12, 12), FIntPoint(24, 12), FIntPoint(36, 12), FIntPoint(48, 12)})
        {
            Plan.PrimaryPath.Add(AddRoom(Fixture, Center));
        }
        for (const FIntPoint Center : {FIntPoint(0, -12), FIntPoint(0, -24), FIntPoint(0, -36), FIntPoint(12, -36), FIntPoint(24, -36),
            FIntPoint(36, -36), FIntPoint(48, -36), FIntPoint(48, -24), FIntPoint(48, -12)})
        {
            Plan.AlternatePath.Add(AddRoom(Fixture, Center, true));
        }
        for (int32 RoomIndex = 4; RoomIndex <= 8; ++RoomIndex)
        {
            Suffix.Add(AddRoom(Fixture, {RoomIndex * RoomWidthInGridSteps, 0}));
        }
        Plan.PrimaryPath.Append(Suffix);
        Plan.AlternatePath.Append(Suffix);
    }
    Plan.AlternatePathRoomCount = Plan.AlternatePath.Num();
    Layout.PathLength = Plan.PrimaryPath.Num();
    Layout.SecondBranchRoomCount = bWeaponSearch ? 0 : 9;
    auto& Milestones = Plan.Milestones;
    Milestones.StartSourceId = Prefix[0];
    Milestones.EarlyExitSourceId = Prefix[4];
    Milestones.ObjectiveSourceId = Suffix[2];
    Milestones.FinalExitSourceId = Suffix.Last();
    Milestones.FinalGateId = FName(*(Spec.MissionId.ToString() + TEXT(".Gate.Final")));
    Milestones.OrderedMilestoneSourceIds = {Prefix[4], Prefix.Last(), Suffix[0], Suffix[2]};
    Content.Milestones = Milestones;
    FindRoom(Fixture, Prefix[0]).RoleId = TEXT("Start");
    FindRoom(Fixture, Prefix[4]).RoleId = TEXT("EarlyExit");
    FindRoom(Fixture, Suffix[2]).RoleId = bWeaponSearch ? TEXT("WeaponFind") : TEXT("RescueArena");
    if (bWeaponSearch)
    {
        auto& RequiredRoom = FindRoom(Fixture, Suffix[1]);
        RequiredRoom.RoleId = TEXT("RequiredEncounter");
        RequiredRoom.ObjectiveId = Spec.MissionId == TEXT("WeaponSearch.Shotgun")
            ? TEXT("SupplyVault.RequiredEncounter") : TEXT("AbandonedGuardroom.RequiredEncounter");
        Plan.RoomBindings.FindByPredicate([&RequiredRoom](const auto& Binding)
            { return Binding.RoomId == RequiredRoom.SlotId; })->SourceId = RequiredRoom.ObjectiveId;
    }
    FindRoom(Fixture, Suffix[2]).ObjectiveId = Content.ObjectiveId;
    FindRoom(Fixture, Suffix.Last()).RoleId = TEXT("FinalExit");
    AddPathConnections(Fixture, Plan.PrimaryPath);
    AddPathConnections(Fixture, Plan.AlternatePath);

    const FName SpurHosts[] = {Prefix[7], Plan.PrimaryPath[11], bWeaponSearch ? NAME_None : Plan.AlternatePath[12],
        bWeaponSearch ? NAME_None : Plan.AlternatePath[15]};
    const int32 SpurDepths[] = {5, 6, 5, 7};
    int32 Remaining = PhysicalRoomCount - Layout.Rooms.Num();
    for (int32 SpurIndex = 0; SpurIndex < UE_ARRAY_COUNT(SpurHosts) && Remaining > 0; ++SpurIndex)
    {
        auto& Spur = Plan.Spurs.AddDefaulted_GetRef();
        Spur.HostRoomId = SpurHosts[SpurIndex];
        const FIntPoint HostCenter = FindRoom(Fixture, Spur.HostRoomId).GridCenter;
        const int32 Depth = FMath::Min(SpurDepths[SpurIndex], Remaining);
        const int32 Direction = SpurIndex < 2 ? 1 : -1;
        TArray<FName> HostAndRooms = {Spur.HostRoomId};
        for (int32 Step = 1; Step <= Depth; ++Step)
        {
            Spur.RoomIds.Add(AddRoom(Fixture, HostCenter + FIntPoint(0, Direction * Step * RoomWidthInGridSteps)));
        }
        HostAndRooms.Append(Spur.RoomIds);
        AddPathConnections(Fixture, HostAndRooms);
        Remaining -= Depth;
    }
    AddModules(Fixture);

    Checkpoint.RunId = FGuid::NewGuid();
    Checkpoint.OperationId = FGuid::NewGuid();
    Checkpoint.MissionId = Content.MissionId;
    Checkpoint.DestinationMap = Spec.DestinationMap.ToSoftObjectPath();
    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch;
    Checkpoint.Experience.bHasExperience = true;
    Checkpoint.Loot.RunId = Checkpoint.RunId;
    Checkpoint.Loot.MissionId = Checkpoint.MissionId;
    Fixture.EntryMarker.RoomId = Prefix[0];
    Fixture.EntryMarker.MarkerId = TEXT("Rescue.Entry.Shelter");
    Fixture.EntryMarker.DisplayLabelKey = TEXT("EntryShelter");
    Checkpoint.Marker = Fixture.EntryMarker;
    auto& EntryRoom = Checkpoint.Route.Rooms.AddDefaulted_GetRef();
    EntryRoom.RoomId = Prefix[0];
    EntryRoom.bVisited = true;
    EntryRoom.bEntryCheckpointHandled = true;
    if (PhysicalRoomCount == 50 && !bWeaponSearch)
    {
        AddPuzzle(Fixture, bVisitFixture ? Prefix[5] : Prefix[2], TEXT("BlockingPuzzle"), true);
        AddPuzzle(Fixture, Plan.Spurs[0].RoomIds.Last(), TEXT("SpurPuzzleOne"));
        AddPuzzle(Fixture, Plan.Spurs[1].RoomIds.Last(), TEXT("SpurPuzzleTwo"));
        AddSideContent(Fixture, Plan.AlternatePath[10], TEXT("TurnTrap"), ESideKind::Trap);
        AddSideContent(Fixture, Plan.Spurs[2].RoomIds.Last(), TEXT("SpurElite"), ESideKind::Elite);
        AddSideContent(Fixture, Plan.Spurs[3].RoomIds.Last(), TEXT("SpurMiniBoss"), ESideKind::MiniBoss);
        Checkpoint.Campfires.Add({TEXT("EarlyCampfire"), Prefix[4]});
        Checkpoint.Campfires.Add({TEXT("LateCampfire"), Suffix[1]});
        Checkpoint.Route.Sources.Add({Prefix[4], TEXT("Campfire"), TEXT("EarlyCampfire")});
        Checkpoint.Route.Sources.Add({Suffix[1], TEXT("Campfire"), TEXT("LateCampfire")});
    }
    if (bVisitFixture)
    {
        Fixture.ClaimedCacheId = bGathering ? Spec.ResourceGathering.EarlyTargetCacheId : FName(TEXT("VisitFixture.Cache.Early"));
        Fixture.UnopenedCacheId = bGathering ? Spec.ResourceGathering.SharedTargetCacheId : FName(TEXT("VisitFixture.Cache.Shared"));
        const auto AddCache = [&Checkpoint](FName RoomId, FName CacheId)
        {
            Checkpoint.Route.Sources.Add({RoomId, TEXT("Cache"), CacheId});
            return &Checkpoint.Loot.Caches.Add(CacheId);
        };
        auto* EarlyCache = AddCache(Prefix[4], Fixture.ClaimedCacheId);
        if (bIncludeTransferableCargo)
        {
            EarlyCache->ResolvedAwards = {{TEXT("EchoThread"), 2}, {TEXT("PracticeStone"), 3}};
        }
        AddCache(Suffix[0], Fixture.UnopenedCacheId)->ResolvedAwards = {{TEXT("PracticeStone"), 1}};
        if (bGathering)
        {
            Checkpoint.ResourceGatheringEarlyTargetCacheId = Fixture.ClaimedCacheId;
            Checkpoint.ResourceGatheringSharedTargetCacheId = Fixture.UnopenedCacheId;
            Checkpoint.ResourceGatheringFinalCacheId = TEXT("ResourceGathering.Cache.Final");
            Checkpoint.ResourceGatheringFinalGateId = Milestones.FinalGateId;
            AddCache(Suffix.Last(), Checkpoint.ResourceGatheringFinalCacheId);
        }
        if (Spec.Mode == EMode::Reconnaissance)
        {
            Checkpoint.ReconnaissanceFinalGateId = Milestones.FinalGateId;
        }
    }
    if (!TryCaptureRuntimeExpeditionRoute(Plan, Content, Fixture.EntryMarker, Checkpoint, OutDiagnostics))
    {
        return false;
    }
    if (bVisitFixture)
    {
        auto& Early = Fixture.EarlyCheckpoint;
        Early = Checkpoint;
        Early.OperationId = FGuid::NewGuid();
        Early.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
        const auto* Incoming = Early.Route.Connections.FindByPredicate([&Prefix](const auto& Link)
            { return Link.First.RoomInstanceId == Prefix[3] && Link.Second.RoomInstanceId == Prefix[4]; });
        if (!Incoming)
        {
            return false;
        }
        const FName MarkerId(*FString::Printf(TEXT("%s.Entry.%s"),
            *Prefix[4].ToString(), *Incoming->Second.OpeningId.ToString()));
        Early.Marker = {Prefix[4], MarkerId, MarkerId, Incoming->ConnectionId, Incoming->Second.OpeningId};
        for (auto& Room : Early.Route.Rooms)
        {
            const int32 PrefixIndex = Prefix.IndexOfByKey(Room.RoomId);
            if (PrefixIndex != INDEX_NONE && PrefixIndex <= 4)
            {
                Room.bVisited = true;
                Room.bEntryCheckpointHandled = true;
            }
        }
        auto& EarlyCache = Early.Loot.Caches.FindChecked(Fixture.ClaimedCacheId);
        EarlyCache.bOpened = true;
        Early.Route.ConsumedSources.Add({Prefix[4], TEXT("Cache"), Fixture.ClaimedCacheId});
        for (const auto& Award : EarlyCache.ResolvedAwards)
        {
            Early.Loot.Bag.MaterialCounts.Add(Award.MaterialId, Award.Count);
        }
        if (bGathering)
        {
            Early.Objective.CurrentCount = 1;
        }
        if (bCapacityStress)
        {
            FillCombatCapacity(Early);
        }
        if (!Checkpoint.IsStructurallyValid() || !Early.IsStructurallyValid())
        {
            return RejectRuntimeExpedition(OutDiagnostics, EGirlSaviorRuntimeExpeditionFailure::Graph,
                TEXT("The synthetic visit checkpoint pair is structurally invalid"));
        }
    }
    OutFixture = MoveTemp(Fixture);
    return true;
}
}

bool TryMakeRuntimeCheckpointFixture(int32 PhysicalRoomCount, FRuntimeCheckpointFixture& OutFixture,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    FGirlSaviorExpeditionSpec Spec;
    Spec.MissionId = TEXT("Rescue.Liora");
    Spec.RegionId = TEXT("Abyss.Borderland");
    Spec.RescuedHeroineId = TEXT("Liora");
    Spec.Mode = EGirlSaviorExpeditionMode::HeroineRescue;
    Spec.DestinationMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/TestMaps/RescueLiora.RescueLiora")));
    return TryMakeFixture(PhysicalRoomCount, Spec, false, false, false, OutFixture, OutDiagnostics);
}

bool TryMakeRuntimeVisitFixture(int32 PhysicalRoomCount, const FGirlSaviorExpeditionSpec& Spec,
    bool bIncludeTransferableCargo, bool bCapacityStress, FRuntimeCheckpointFixture& OutFixture,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    return TryMakeFixture(PhysicalRoomCount, Spec, true, bIncludeTransferableCargo, bCapacityStress, OutFixture, OutDiagnostics);
}
}
#endif
