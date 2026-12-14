#pragma once

#include "Progression/GirlSaviorProgressionItems.h"

class UGirlSaviorCombatLootProfile;

namespace GirlSavior::Puzzles
{
// A revision 4 blocker freezes the ordinary gate award. Its separate side rooms are tier I.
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
