#pragma once

#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace GirlSavior::Puzzles
{
inline bool MatchesCheckpointAssignment(const FGirlSaviorExpeditionCheckpointPuzzle& Saved,
    const FGirlSaviorExpeditionCheckpointPuzzle& Admitted)
{
    return Saved.RoomId == Admitted.RoomId && Saved.PuzzleId == Admitted.PuzzleId
        && Saved.FamilyId == Admitted.FamilyId && Saved.VariantId == Admitted.VariantId
        && Saved.GateConnectionId == Admitted.GateConnectionId && Saved.CacheId == Admitted.CacheId
        && Saved.Role == Admitted.Role && Saved.Tier == Admitted.Tier && Saved.Definition == Admitted.Definition
        && Saved.InputOrder == Admitted.InputOrder && Saved.Awards == Admitted.Awards;
}

inline bool MatchesCheckpointLoot(const FGirlSaviorExpeditionCheckpointPuzzle& Puzzle,
    const FGirlSaviorRunLootSnapshot& Loot)
{
    const auto* Cache = Loot.Caches.Find(Puzzle.CacheId);
    return Cache && Cache->ResolvedAwards == Puzzle.Awards
        && Loot.UnlockedPuzzleCacheId == (Puzzle.bSolved ? Puzzle.CacheId : NAME_None)
        && (!Cache->bOpened || Puzzle.bSolved);
}
}
