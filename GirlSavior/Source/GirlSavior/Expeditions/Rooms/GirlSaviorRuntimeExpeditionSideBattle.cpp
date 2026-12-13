#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSideBattle.h"

#include "Progression/GirlSaviorRescueObjectiveReceipt.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using FBinding = FGirlSaviorRuntimeExpeditionSideBattleBinding;
using FState = FGirlSaviorRuntimeExpeditionSideBattleState;
using FSide = FGirlSaviorRuntimeCheckpointSideContent;
using EKind = EGirlSaviorRuntimeCheckpointSideContentKind;
using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
using EChest = EGirlSaviorRuntimeExpeditionSideChestState;

const FName OptionalEncounterKind(TEXT("OptionalEncounter"));
const FName AuthoredEnemyKind(TEXT("AuthoredEnemy"));
const FName CacheKind(TEXT("Cache"));

int32 CountExactSources(TConstArrayView<FGirlSaviorExpeditionCheckpointRoomSource> Entries,
    FName RoomId, FName Kind, FName SourceId)
{
    int32 Count = 0;
    for (const auto& Entry : Entries)
    {
        if (Entry.SourceId == SourceId && Entry.Kind == Kind && Entry.RoomId == RoomId)
        {
            ++Count;
        }
    }
    return Count;
}

bool IsObjectiveIdentity(const FGirlSaviorExpeditionCheckpoint& Checkpoint, FName Id)
{
    return Id == Checkpoint.Route.Runtime.ObjectiveSourceId || Id == Checkpoint.Objective.ObjectiveId
        || Id == Checkpoint.Loot.AppliedHuntEliteId || Id == Checkpoint.Loot.AppliedHuntObjectiveId;
}

const FSide* FindBoundSide(const FBinding& Binding, const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Route = Checkpoint.Route;
    if (Checkpoint.RecordVersion != FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion
        || !Route.Runtime.SideContent.IsValidIndex(Binding.SideContentIndex)
        || Binding.RoomId.IsNone() || Binding.SourceId.IsNone() || Binding.TargetEnemyId.IsNone()
        || Binding.TargetEnemyId == Binding.SourceId || Binding.TargetEnemyDefinition.IsNull()
        || IsObjectiveIdentity(Checkpoint, Binding.SourceId) || IsObjectiveIdentity(Checkpoint, Binding.TargetEnemyId)
        || CountExactSources(Route.Sources, Binding.RoomId, OptionalEncounterKind, Binding.SourceId) != 1
        || CountExactSources(Route.Sources, Binding.RoomId, AuthoredEnemyKind, Binding.TargetEnemyId) != 1)
    {
        return nullptr;
    }

    const FSide& Side = Route.Runtime.SideContent[Binding.SideContentIndex];
    if (Side.RoomId != Binding.RoomId || Side.SourceId != Binding.SourceId || Side.Kind != Binding.Kind
        || Side.Definition.IsNull() || Side.FamilyId.IsNone() || Side.VariantId.IsNone()
        || !Side.MechanismStateId.IsNone() || Side.PhaseRemainingSeconds != 0.0)
    {
        return nullptr;
    }
    if (Binding.Kind == EKind::Elite)
    {
        return Side.RewardCacheId.IsNone() && GirlSavior::Rescue::AreCanonicalAwards(Binding.EliteAwards) ? &Side : nullptr;
    }
    if (Binding.Kind != EKind::MiniBoss || Side.RewardCacheId.IsNone() || !Binding.EliteAwards.IsEmpty()
        || Side.RewardCacheId == Side.SourceId || Side.RewardCacheId == Binding.TargetEnemyId
        || IsObjectiveIdentity(Checkpoint, Side.RewardCacheId)
        || CountExactSources(Route.Sources, Binding.RoomId, CacheKind, Side.RewardCacheId) != 1)
    {
        return nullptr;
    }
    return &Side;
}

bool TryReadCombatState(const FBinding& Binding, const FGirlSaviorExpeditionCheckpointCombat& Combat,
    EPhase Phase, TOptional<FGirlSaviorExpeditionCheckpointEnemy>& OutLivingTarget)
{
    TOptional<FGirlSaviorExpeditionCheckpointEnemy> LivingTarget;
    for (const auto& Enemy : Combat.Enemies)
    {
        if (Enemy.EnemyId != Binding.TargetEnemyId && Enemy.AuthoredSourceId != Binding.TargetEnemyId)
        {
            continue;
        }
        if (LivingTarget.IsSet() || Enemy.EnemyId != Binding.TargetEnemyId || Enemy.AuthoredSourceId != Binding.TargetEnemyId
            || Enemy.RoomId != Binding.RoomId || Enemy.Definition != Binding.TargetEnemyDefinition
            || !FMath::IsFinite(Enemy.Health) || !FMath::IsFinite(Enemy.MaximumHealth)
            || Enemy.Health <= 0.0 || Enemy.Health > Enemy.MaximumHealth)
        {
            return false;
        }
        LivingTarget = Enemy;
    }

    int32 DefeatCount = 0;
    for (const auto& Defeated : Combat.DefeatedAuthoredSources)
    {
        if (Defeated.SourceId == Binding.TargetEnemyId)
        {
            if (Defeated.RoomId != Binding.RoomId || Defeated.Kind != AuthoredEnemyKind)
            {
                return false;
            }
            ++DefeatCount;
        }
    }

    if (LivingTarget.IsSet() != (Phase == EPhase::Active) || DefeatCount != (Phase == EPhase::Resolved ? 1 : 0))
    {
        return false;
    }

    OutLivingTarget = MoveTemp(LivingTarget);
    return true;
}

bool TryProjectBattleAwards(const TMap<FName, int32>& Counts,
    TConstArrayView<FGirlSaviorMaterialAward> Awards, TMap<FName, int32>& OutCounts)
{
    TMap<FName, int32> Projected = Counts;
    for (const auto& Award : Awards)
    {
        int32& Count = Projected.FindOrAdd(Award.MaterialId);
        if (Count < 0 || Count > MAX_int32 - Award.Count)
        {
            return false;
        }
        Count += Award.Count;
    }
    OutCounts = MoveTemp(Projected);
    return true;
}

bool TryReadRewardState(const FBinding& Binding, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    const FSide& Side, EChest& OutChest)
{
    const int32 Consumed = CountExactSources(Checkpoint.Route.ConsumedSources, Binding.RoomId,
        OptionalEncounterKind, Binding.SourceId);
    if (Binding.Kind == EKind::Elite)
    {
        const bool bResolved = Side.Phase == EPhase::Resolved;
        return Side.bRewardClaimed == bResolved && Consumed == (bResolved ? 1 : 0);
    }

    const auto* Cache = Checkpoint.Loot.Caches.Find(Side.RewardCacheId);
    if (Consumed != 0 || !Cache || !GirlSavior::Rescue::AreCanonicalAwards(Cache->ResolvedAwards)
        || Cache->bOpened != Side.bRewardClaimed || (Cache->bOpened && Side.Phase != EPhase::Resolved))
    {
        return false;
    }
    OutChest = EChest::Locked;
    if (Side.Phase == EPhase::Resolved)
    {
        OutChest = Cache->bOpened ? EChest::Claimed : EChest::Unlocked;
    }
    return true;
}
}

bool TryReadRuntimeExpeditionSideBattle(const FBinding& Binding, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    FState& OutState)
{
    const FSide* Side = FindBoundSide(Binding, Checkpoint);
    FState State;
    if (!Side || Side->Phase > EPhase::Resolved
        || !TryReadCombatState(Binding, Checkpoint.Combat, Side->Phase, State.LivingTarget)
        || !TryReadRewardState(Binding, Checkpoint, *Side, State.Chest))
    {
        return false;
    }
    State.Phase = Side->Phase;
    OutState = MoveTemp(State);
    return true;
}

bool TryStageRuntimeExpeditionSideBattleActivation(const FBinding& Binding, FGirlSaviorExpeditionCheckpoint& Candidate)
{
    const FSide* Side = FindBoundSide(Binding, Candidate);
    FState State;
    if (!Side || Side->Phase != EPhase::Ready
        || !TryReadRewardState(Binding, Candidate, *Side, State.Chest)
        || !TryReadCombatState(Binding, Candidate.Combat, EPhase::Active, State.LivingTarget))
    {
        return false;
    }
    Candidate.Route.Runtime.SideContent[Binding.SideContentIndex].Phase = EPhase::Active;
    return true;
}

bool TryStageRuntimeExpeditionSideBattleVictory(const FBinding& Binding, FName DefeatedEnemyId,
    FGirlSaviorExpeditionCheckpoint& Candidate)
{
    const FSide* Side = FindBoundSide(Binding, Candidate);
    FState State;
    if (!Side || DefeatedEnemyId != Binding.TargetEnemyId || Side->Phase != EPhase::Active
        || !TryReadRewardState(Binding, Candidate, *Side, State.Chest)
        || !TryReadCombatState(Binding, Candidate.Combat, EPhase::Resolved, State.LivingTarget))
    {
        return false;
    }

    FSide& StagedSide = Candidate.Route.Runtime.SideContent[Binding.SideContentIndex];
    if (Binding.Kind == EKind::Elite)
    {
        TMap<FName, int32> Projected;
        if (!TryProjectBattleAwards(Candidate.Loot.Bag.MaterialCounts, Binding.EliteAwards, Projected))
        {
            return false;
        }
        Candidate.Loot.Bag.MaterialCounts = MoveTemp(Projected);
        Candidate.Route.ConsumedSources.Add({Binding.RoomId, OptionalEncounterKind, Binding.SourceId});
        StagedSide.bRewardClaimed = true;
    }
    StagedSide.Phase = EPhase::Resolved;
    return true;
}

bool TryStageRuntimeExpeditionSideBattleChestClaim(const FBinding& Binding, FName InteractedCacheId,
    FGirlSaviorExpeditionCheckpoint& Candidate)
{
    FState State;
    if (Binding.Kind != EKind::MiniBoss || !TryReadRuntimeExpeditionSideBattle(Binding, Candidate, State)
        || State.Chest != EChest::Unlocked)
    {
        return false;
    }

    FSide& Side = Candidate.Route.Runtime.SideContent[Binding.SideContentIndex];
    if (InteractedCacheId != Side.RewardCacheId)
    {
        return false;
    }
    auto& Cache = Candidate.Loot.Caches.FindChecked(InteractedCacheId);
    TMap<FName, int32> Projected;
    if (!TryProjectBattleAwards(Candidate.Loot.Bag.MaterialCounts, Cache.ResolvedAwards, Projected))
    {
        return false;
    }

    Candidate.Loot.Bag.MaterialCounts = MoveTemp(Projected);
    Side.bRewardClaimed = true;
    Cache.bOpened = true;
    return true;
}
}
