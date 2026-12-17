#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"

#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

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
        Awards.Sort([](const auto& First, const auto& Second)
        {
            return First.MaterialId.LexicalLess(Second.MaterialId);
        });
    }
    OutAwards = MoveTemp(Awards);
    return true;
}

TArray<FGirlSaviorMaterialAward> GirlSavior::Puzzles::TieredSideAwards(
    const TArray<FGirlSaviorMaterialAward>& Primary, bool bBlocking, int32 Tier)
{
    if (Tier < 1 || Tier > 3) { return {}; }
    const auto* Ordinary = Primary.FindByPredicate([](const auto& Entry)
    {
        return Entry.MaterialId == TEXT("EchoThread") || Entry.MaterialId == TEXT("TwilightAlloyShard")
            || Entry.MaterialId == TEXT("PracticeStone");
    });
    if (!Ordinary) { return {}; }
    const FName SpecialId = Ordinary->MaterialId == TEXT("EchoThread") ? FName(TEXT("ResonancePrism"))
        : Ordinary->MaterialId == TEXT("PracticeStone") ? FName(TEXT("EmberCrystal")) : FName(TEXT("HardenedCore"));
    const auto* Special = Primary.FindByPredicate([SpecialId](const auto& Entry) { return Entry.MaterialId == SpecialId; });
    const int32 PrimaryBonus = bBlocking ? 0 : Special ? Special->Count + 1 : 1;
    if (Ordinary->Count <= PrimaryBonus || Ordinary->Count > 3 + PrimaryBonus) { return {}; }
    TArray<FGirlSaviorMaterialAward> Awards{{Ordinary->MaterialId, Ordinary->Count - PrimaryBonus + Tier}};
    if (Tier > 1)
    {
        Awards.Add({SpecialId, Tier - 1});
        Awards.Sort([](const auto& A, const auto& B) { return A.MaterialId.LexicalLess(B.MaterialId); });
    }
    return Awards;
}

void GirlSavior::Puzzles::PreserveLegacyMirrorAward(const FGirlSaviorExpeditionCheckpointRoute& Saved,
    FGirlSaviorExpeditionCheckpointRoute& Binding)
{
    // Earlier Table runs copied the primary side reward, including special materials, into tier I mirrors.
    const auto& Puzzles = Binding.Runtime.Puzzles;
    if (Puzzles.IsEmpty() || Puzzles[0].Role != EGirlSaviorExpeditionPuzzleRole::Side) { return; }
    for (auto& Row : Binding.Runtime.Puzzles)
    {
        if (Row.FamilyId != TEXT("MagicMirrors") || Row.Tier != 1) { continue; }
        const auto* Original = Saved.Runtime.Puzzles.FindByPredicate([&Row](const auto& Old)
        {
            return Old.RoomId == Row.RoomId && Old.CacheId == Row.CacheId && Old.FamilyId == Row.FamilyId
                && Old.VariantId == Row.VariantId && Old.Tier == 1;
        });
        if (Original && Original->Awards == Puzzles[0].Awards) { Row.Awards = Original->Awards; }
    }
}
