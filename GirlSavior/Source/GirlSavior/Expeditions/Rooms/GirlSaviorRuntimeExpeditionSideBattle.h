#pragma once

#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace GirlSavior::ExpeditionAssembly
{
struct FGirlSaviorRuntimeExpeditionSideBattleBinding
{
    int32 SideContentIndex = INDEX_NONE;
    FName RoomId;
    FName SourceId;
    FName TargetEnemyId;
    EGirlSaviorRuntimeCheckpointSideContentKind Kind = EGirlSaviorRuntimeCheckpointSideContentKind::Elite;
    FSoftObjectPath TargetEnemyDefinition;
    TArray<FGirlSaviorMaterialAward> EliteAwards;
};

enum class EGirlSaviorRuntimeExpeditionSideChestState : uint8
{
    Absent,
    Locked,
    Unlocked,
    Claimed
};

struct FGirlSaviorRuntimeExpeditionSideBattleState
{
    EGirlSaviorRuntimeCheckpointSideContentPhase Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Ready;
    EGirlSaviorRuntimeExpeditionSideChestState Chest = EGirlSaviorRuntimeExpeditionSideChestState::Absent;
    TOptional<FGirlSaviorExpeditionCheckpointEnemy> LivingTarget;
};

bool TryReadRuntimeExpeditionSideBattle(const FGirlSaviorRuntimeExpeditionSideBattleBinding& Binding,
    const FGirlSaviorExpeditionCheckpoint& Checkpoint, FGirlSaviorRuntimeExpeditionSideBattleState& OutState);

// The caller supplies fresh combat capture in Candidate and publishes it through the checkpoint bank before updating live state.
bool TryStageRuntimeExpeditionSideBattleActivation(const FGirlSaviorRuntimeExpeditionSideBattleBinding& Binding,
    FGirlSaviorExpeditionCheckpoint& Candidate);
bool TryStageRuntimeExpeditionSideBattleVictory(const FGirlSaviorRuntimeExpeditionSideBattleBinding& Binding,
    FName DefeatedEnemyId, FGirlSaviorExpeditionCheckpoint& Candidate);
bool TryStageRuntimeExpeditionSideBattleChestClaim(const FGirlSaviorRuntimeExpeditionSideBattleBinding& Binding,
    FName InteractedCacheId, FGirlSaviorExpeditionCheckpoint& Candidate);
}
