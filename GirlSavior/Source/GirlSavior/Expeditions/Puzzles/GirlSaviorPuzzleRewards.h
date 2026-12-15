#pragma once

#include "Progression/GirlSaviorProgressionItems.h"

class UGirlSaviorCombatLootProfile;
struct FGirlSaviorExpeditionCheckpointRoute;

namespace GirlSavior::Puzzles
{
void PreserveLegacyMirrorAward(const FGirlSaviorExpeditionCheckpointRoute& Saved, FGirlSaviorExpeditionCheckpointRoute& Binding);

// The primary award freezes the difficulty bracket and material family for the run.
TArray<FGirlSaviorMaterialAward> TieredSideAwards(const TArray<FGirlSaviorMaterialAward>& Primary, bool bBlocking, int32 Tier);

inline TArray<FGirlSaviorMaterialAward> GetTableSideAwards(const TArray<FGirlSaviorMaterialAward>& PrimaryAwards, bool bBlocking)
{
    auto Awards = PrimaryAwards;
    if (bBlocking && Awards.Num() == 1 && Awards[0].Count < MAX_int32) { ++Awards[0].Count; }
    return Awards;
}

GIRLSAVIOR_API bool TryResolveGateReward(double DifficultyBudget, const UGirlSaviorCombatLootProfile& MissionProfile,
    TArray<FGirlSaviorMaterialAward>& OutAwards);
GIRLSAVIOR_API bool TryResolveSidePuzzleReward(double DifficultyBudget, int32 Tier,
    const UGirlSaviorCombatLootProfile& MissionProfile, TArray<FGirlSaviorMaterialAward>& OutAwards);
}
