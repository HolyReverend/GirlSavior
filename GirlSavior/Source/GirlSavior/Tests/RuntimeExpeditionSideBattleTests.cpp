#if WITH_DEV_AUTOMATION_TESTS

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSideBattle.h"
#include "Misc/AutomationTest.h"

namespace
{
using namespace GirlSavior::ExpeditionAssembly;
using EKind = EGirlSaviorRuntimeCheckpointSideContentKind;
using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
using EChest = EGirlSaviorRuntimeExpeditionSideChestState;

const FName CoreId(TEXT("Core"));
const FName CacheId(TEXT("SpurVictoryChest"));
const FName HuntId(TEXT("HuntTarget"));

struct FSideBattleFixture
{
    FGirlSaviorRuntimeExpeditionSideBattleBinding Binding;
    FGirlSaviorExpeditionCheckpoint Checkpoint;

    explicit FSideBattleFixture(EKind Kind)
    {
        Binding.SideContentIndex = 1;
        Binding.RoomId = TEXT("SpurArena");
        Binding.SourceId = TEXT("SpurEncounter");
        Binding.TargetEnemyId = TEXT("SpurTarget");
        Binding.Kind = Kind;
        Binding.TargetEnemyDefinition = FSoftObjectPath(TEXT("/Game/Test/DA_Stonebreaker.DA_Stonebreaker"));
        Checkpoint.RecordVersion = FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion;
        Checkpoint.Route.Runtime.ObjectiveSourceId = HuntId;

        auto& Side = Checkpoint.Route.Runtime.SideContent.AddDefaulted_GetRef();
        Side.RoomId = TEXT("OtherRoom");
        Side.SourceId = TEXT("OtherSide");
        auto& Battle = Checkpoint.Route.Runtime.SideContent.AddDefaulted_GetRef();
        Battle.RoomId = Binding.RoomId;
        Battle.SourceId = Binding.SourceId;
        Battle.Kind = Kind;
        Battle.FamilyId = TEXT("OptionalCombat");
        Battle.VariantId = TEXT("StonebreakerWitness");
        Battle.Definition = FSoftObjectPath(TEXT("/Game/Test/DA_SideBattle.DA_SideBattle"));
        Checkpoint.Route.Sources.Add({Binding.RoomId, TEXT("OptionalEncounter"), Binding.SourceId});
        Checkpoint.Route.Sources.Add({Binding.RoomId, TEXT("AuthoredEnemy"), Binding.TargetEnemyId});
        if (Kind == EKind::Elite)
        {
            Binding.EliteAwards.Add({CoreId, 2});
        }
        else
        {
            Battle.RewardCacheId = CacheId;
            Checkpoint.Route.Sources.Add({Binding.RoomId, TEXT("Cache"), CacheId});
            Checkpoint.Loot.Caches.Add(CacheId).ResolvedAwards = {{CoreId, 4}};
        }
    }

    FGirlSaviorRuntimeCheckpointSideContent& Battle()
    {
        return Checkpoint.Route.Runtime.SideContent[Binding.SideContentIndex];
    }

    void CaptureLivingTarget()
    {
        auto& Enemy = Checkpoint.Combat.Enemies.AddDefaulted_GetRef();
        Enemy.EnemyId = Binding.TargetEnemyId;
        Enemy.AuthoredSourceId = Binding.TargetEnemyId;
        Enemy.RoomId = Binding.RoomId;
        Enemy.OccupiedRoomId = Binding.RoomId;
        Enemy.Definition = Binding.TargetEnemyDefinition;
        Enemy.MaximumHealth = 200.0;
        Enemy.Health = 200.0;
    }

    void CaptureDefeatedTarget()
    {
        Checkpoint.Combat.Enemies.Reset();
        Checkpoint.Combat.DefeatedAuthoredSources.Add({Binding.RoomId, TEXT("AuthoredEnemy"), Binding.TargetEnemyId});
    }

    int32 CoreCount() const { return Checkpoint.Loot.Bag.MaterialCounts.FindRef(CoreId); }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeExpeditionSideBattleEliteTest,
    "GirlSavior.Expedition.Runtime.SideBattle.Elite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeExpeditionSideBattleEliteTest::RunTest(const FString& Parameters)
{
    FSideBattleFixture Fixture(EKind::Elite);
    auto& Checkpoint = Fixture.Checkpoint;
    const auto& Binding = Fixture.Binding;
    FGirlSaviorRuntimeExpeditionSideBattleState State;

    TestTrue(TEXT("A fresh elite is ready"), TryReadRuntimeExpeditionSideBattle(Binding, Checkpoint, State));
    TestTrue(TEXT("Ready has no living target or chest"), State.Phase == EPhase::Ready
        && !State.LivingTarget.IsSet() && State.Chest == EChest::Absent);
    TestFalse(TEXT("Activation needs the target in combat capture"),
        TryStageRuntimeExpeditionSideBattleActivation(Binding, Checkpoint));
    Fixture.CaptureLivingTarget();
    Checkpoint.Combat.Enemies[0].RoomId = TEXT("WrongArena");
    TestFalse(TEXT("A matching target from a different arena cannot activate"),
        TryStageRuntimeExpeditionSideBattleActivation(Binding, Checkpoint));
    Checkpoint.Combat.Enemies[0].RoomId = Binding.RoomId;
    TestTrue(TEXT("The exact target activates the indexed battle"),
        TryStageRuntimeExpeditionSideBattleActivation(Binding, Checkpoint));
    TestTrue(TEXT("Another side record remains ready"), Checkpoint.Route.Runtime.SideContent[0].Phase == EPhase::Ready);

    Checkpoint.Combat.Enemies[0].Health = 73.0;
    Checkpoint.Combat.Enemies[0].OccupiedRoomId = NAME_None;
    if (TestTrue(TEXT("Withdrawal retains the active target on restore"),
        TryReadRuntimeExpeditionSideBattle(Binding, Checkpoint, State) && State.LivingTarget.IsSet()))
    {
        TestEqual(TEXT("Restored health is the captured value"), State.LivingTarget->Health, 73.0);
    }
    TestFalse(TEXT("Victory requires authored defeat capture"),
        TryStageRuntimeExpeditionSideBattleVictory(Binding, Binding.TargetEnemyId, Checkpoint));

    Fixture.CaptureDefeatedTarget();
    TestFalse(TEXT("Hunt notification cannot resolve this battle"),
        TryStageRuntimeExpeditionSideBattleVictory(Binding, HuntId, Checkpoint));
    Checkpoint.Loot.Bag.MaterialCounts.Add(CoreId, MAX_int32);
    TestFalse(TEXT("Overflow rejects victory staging"),
        TryStageRuntimeExpeditionSideBattleVictory(Binding, Binding.TargetEnemyId, Checkpoint));
    TestTrue(TEXT("Rejected stage preserves phase, receipt and bag"), Fixture.Battle().Phase == EPhase::Active
        && !Fixture.Battle().bRewardClaimed && Checkpoint.Route.ConsumedSources.IsEmpty() && Fixture.CoreCount() == MAX_int32);
    Checkpoint.Loot.Bag.MaterialCounts[CoreId] = 3;

    auto Candidate = Checkpoint;
    TestTrue(TEXT("Victory projects elite loot and source receipt together"),
        TryStageRuntimeExpeditionSideBattleVictory(Binding, Binding.TargetEnemyId, Candidate));
    TestTrue(TEXT("Discarding an uncommitted candidate permits retry"), Fixture.Battle().Phase == EPhase::Active
        && Fixture.CoreCount() == 3 && Checkpoint.Route.ConsumedSources.IsEmpty());
    TestTrue(TEXT("Retry stages the same reward"),
        TryStageRuntimeExpeditionSideBattleVictory(Binding, Binding.TargetEnemyId, Checkpoint));
    TestEqual(TEXT("Direct loot arrives once"), Fixture.CoreCount(), 5);
    TestFalse(TEXT("Duplicate defeat cannot award again"),
        TryStageRuntimeExpeditionSideBattleVictory(Binding, Binding.TargetEnemyId, Checkpoint));
    TestTrue(TEXT("Resolved elite restores without a target or chest"),
        TryReadRuntimeExpeditionSideBattle(Binding, Checkpoint, State) && State.Phase == EPhase::Resolved
        && State.Chest == EChest::Absent && !State.LivingTarget.IsSet());
    TestTrue(TEXT("Hunt receipts remain unused"),
        Checkpoint.Loot.AppliedHuntEliteId.IsNone() && Checkpoint.Loot.AppliedHuntObjectiveId.IsNone());
    Checkpoint.Route.ConsumedSources.Reset();
    TestFalse(TEXT("Resolved elite requires the optional source receipt"),
        TryReadRuntimeExpeditionSideBattle(Binding, Checkpoint, State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeExpeditionSideBattleMiniBossTest,
    "GirlSavior.Expedition.Runtime.SideBattle.MiniBoss",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeExpeditionSideBattleMiniBossTest::RunTest(const FString& Parameters)
{
    FSideBattleFixture Fixture(EKind::MiniBoss);
    auto& Checkpoint = Fixture.Checkpoint;
    const auto& Binding = Fixture.Binding;
    FGirlSaviorRuntimeExpeditionSideBattleState State;

    TestTrue(TEXT("Fresh chest restores locked"),
        TryReadRuntimeExpeditionSideBattle(Binding, Checkpoint, State) && State.Chest == EChest::Locked);
    TestFalse(TEXT("Chest rejects interaction before combat"),
        TryStageRuntimeExpeditionSideBattleChestClaim(Binding, CacheId, Checkpoint));

    Fixture.CaptureLivingTarget();
    TestTrue(TEXT("Mini-boss activates with its exact authored target"),
        TryStageRuntimeExpeditionSideBattleActivation(Binding, Checkpoint));
    TestFalse(TEXT("An active encounter still has a locked chest"),
        TryStageRuntimeExpeditionSideBattleChestClaim(Binding, CacheId, Checkpoint));
    Fixture.CaptureDefeatedTarget();
    TestTrue(TEXT("Mini-boss victory stages a chest unlock"),
        TryStageRuntimeExpeditionSideBattleVictory(Binding, Binding.TargetEnemyId, Checkpoint));
    TestEqual(TEXT("Victory itself transfers no materials"), Fixture.CoreCount(), 0);
    TestTrue(TEXT("Unlocked chest restores unopened"),
        TryReadRuntimeExpeditionSideBattle(Binding, Checkpoint, State) && State.Chest == EChest::Unlocked);
    TestFalse(TEXT("A different chest cannot claim the reward"),
        TryStageRuntimeExpeditionSideBattleChestClaim(Binding, TEXT("WrongChest"), Checkpoint));

    Checkpoint.Loot.Bag.MaterialCounts.Add(CoreId, MAX_int32 - 3);
    TestFalse(TEXT("Overflow leaves the cache unopened"),
        TryStageRuntimeExpeditionSideBattleChestClaim(Binding, CacheId, Checkpoint));
    TestTrue(TEXT("Unsuccessful claim preserves side state, cache state and bag"), !Fixture.Battle().bRewardClaimed
        && !Checkpoint.Loot.Caches.FindChecked(CacheId).bOpened && Fixture.CoreCount() == MAX_int32 - 3);
    Checkpoint.Loot.Bag.MaterialCounts[CoreId] = 0;
    TestTrue(TEXT("Claim projects the chest award and matching receipt"),
        TryStageRuntimeExpeditionSideBattleChestClaim(Binding, CacheId, Checkpoint));
    TestTrue(TEXT("Claimed chest restores as claimed"), TryReadRuntimeExpeditionSideBattle(Binding, Checkpoint, State)
        && State.Chest == EChest::Claimed && Checkpoint.Loot.Caches.FindChecked(CacheId).bOpened);
    TestFalse(TEXT("Another interaction cannot claim again"),
        TryStageRuntimeExpeditionSideBattleChestClaim(Binding, CacheId, Checkpoint));
    TestEqual(TEXT("Only one chest award enters the bag"), Fixture.CoreCount(), 4);
    Checkpoint.Route.Runtime.ObjectiveSourceId = Binding.TargetEnemyId;
    TestFalse(TEXT("Restore rejects a target reused as the main objective"),
        TryReadRuntimeExpeditionSideBattle(Binding, Checkpoint, State));
    return true;
}

#endif
