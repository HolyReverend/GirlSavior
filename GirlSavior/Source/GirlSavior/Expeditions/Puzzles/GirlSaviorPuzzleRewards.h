#pragma once

#include "Progression/GirlSaviorProgressionItems.h"

class UGirlSaviorCombatLootProfile;

namespace GirlSavior::Puzzles
{
GIRLSAVIOR_API bool TryResolveGateReward(double DifficultyBudget, const UGirlSaviorCombatLootProfile& MissionProfile,
    TArray<FGirlSaviorMaterialAward>& OutAwards);
GIRLSAVIOR_API bool TryResolveSidePuzzleReward(double DifficultyBudget, int32 Tier,
    const UGirlSaviorCombatLootProfile& MissionProfile, TArray<FGirlSaviorMaterialAward>& OutAwards);
}
