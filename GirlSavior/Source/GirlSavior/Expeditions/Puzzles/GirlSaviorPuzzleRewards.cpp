#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"

#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"

bool GirlSavior::Puzzles::TryResolveGateReward(double DifficultyBudget, const UGirlSaviorCombatLootProfile& MissionProfile,
    TArray<FGirlSaviorMaterialAward>& OutAwards)
{
    OutAwards.Reset();
    FText ProfileError;
    if (!FMath::IsFinite(DifficultyBudget) || DifficultyBudget <= 0.0 || !MissionProfile.ValidateProfile(ProfileError))
    {
        return false;
    }

    static const FName EchoThread(TEXT("EchoThread"));
    static const FName TwilightAlloyShard(TEXT("TwilightAlloyShard"));
    static const FName PracticeStone(TEXT("PracticeStone"));
    const FName MaterialId = MissionProfile.OrdinaryMaterialId;
    const auto* Material = MissionProfile.MaterialTable->FindRow<FGirlSaviorMaterialRow>(MaterialId, TEXT("PuzzleGateReward"), false);
    if (!Material || !((MaterialId == EchoThread && Material->Group == EGirlSaviorMaterialGroup::Support)
        || (MaterialId == TwilightAlloyShard && Material->Group == EGirlSaviorMaterialGroup::Weapon)
        || (MaterialId == PracticeStone && Material->Group == EGirlSaviorMaterialGroup::Training)))
    {
        return false;
    }

    const int32 Count = 1 + (DifficultyBudget >= 1.50 ? 1 : 0) + (DifficultyBudget >= 2.00 ? 1 : 0);
    OutAwards.Add({MaterialId, Count});
    return true;
}

bool GirlSavior::Puzzles::TryResolveSidePuzzleReward(double DifficultyBudget, int32 Tier,
    const UGirlSaviorCombatLootProfile& MissionProfile, TArray<FGirlSaviorMaterialAward>& OutAwards)
{
    OutAwards.Reset();
    TArray<FGirlSaviorMaterialAward> Awards;
    if (Tier < 1 || Tier > 3 || !TryResolveGateReward(DifficultyBudget, MissionProfile, Awards))
    {
        return false;
    }
    Awards[0].Count += Tier;
    if (Tier > 1)
    {
        const FName Ordinary = MissionProfile.OrdinaryMaterialId;
        const auto* OrdinaryRow = MissionProfile.MaterialTable->FindRow<FGirlSaviorMaterialRow>(Ordinary, TEXT("SidePuzzleReward"), false);
        const FName Special = OrdinaryRow->Group == EGirlSaviorMaterialGroup::Support ? FName(TEXT("ResonancePrism"))
            : OrdinaryRow->Group == EGirlSaviorMaterialGroup::Weapon ? FName(TEXT("HardenedCore")) : FName(TEXT("EmberCrystal"));
        const auto* SpecialRow = MissionProfile.MaterialTable->FindRow<FGirlSaviorMaterialRow>(Special, TEXT("SidePuzzleReward"), false);
        if (!SpecialRow || SpecialRow->Group != OrdinaryRow->Group || SpecialRow->Tier != EGirlSaviorMaterialTier::Special)
        {
            return false;
        }
        Awards.Add({Special, Tier - 1});
    }
    OutAwards = MoveTemp(Awards);
    return true;
}
