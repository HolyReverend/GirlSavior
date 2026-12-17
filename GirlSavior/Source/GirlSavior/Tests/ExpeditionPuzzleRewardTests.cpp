#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/Texture2D.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"
#include "Misc/AutomationTest.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"

#include <limits>

namespace
{
const FName SupportMaterialId(TEXT("EchoThread"));
const FName WeaponMaterialId(TEXT("TwilightAlloyShard"));
const FName TrainingMaterialId(TEXT("PracticeStone"));
const FName SupportSpecialMaterialId(TEXT("ResonancePrism"));
const FName WeaponSpecialMaterialId(TEXT("HardenedCore"));
const FName TrainingSpecialMaterialId(TEXT("EmberCrystal"));
const FName UniqueMaterialId(TEXT("TestUnique"));
const FName PuzzleRewardRoomId(TEXT("Test.PuzzleRoom"));
const FName PuzzleCacheId(TEXT("Test.PuzzleCache"));
const FName OrdinaryCacheId(TEXT("Test.OrdinaryCache"));

UGirlSaviorCombatLootProfile* MakeRewardProfile()
{
    auto* Profile = NewObject<UGirlSaviorCombatLootProfile>();
    auto* Table = NewObject<UDataTable>(Profile);
    Table->RowStruct = FGirlSaviorMaterialRow::StaticStruct();
    FGirlSaviorMaterialRow Row;
    Row.DisplayName = Row.ShortName = Row.Description = FText::FromString(TEXT("Test puzzle material"));
    Row.Icon = NewObject<UTexture2D>(Table);
    Row.Group = EGirlSaviorMaterialGroup::Support;
    Table->AddRow(SupportMaterialId, Row);
    Row.Group = EGirlSaviorMaterialGroup::Weapon;
    Row.DisplayOrder = 2;
    Table->AddRow(WeaponMaterialId, Row);
    Row.Group = EGirlSaviorMaterialGroup::Training;
    Row.DisplayOrder = 3;
    Table->AddRow(TrainingMaterialId, Row);
    Row.Group = EGirlSaviorMaterialGroup::Support;
    Row.Tier = EGirlSaviorMaterialTier::Unique;
    Row.DisplayOrder = 4;
    Table->AddRow(UniqueMaterialId, Row);
    Row.Tier = EGirlSaviorMaterialTier::Special;
    Row.DisplayOrder = 5;
    Table->AddRow(SupportSpecialMaterialId, Row);
    Row.Group = EGirlSaviorMaterialGroup::Weapon;
    Row.DisplayOrder = 6;
    Table->AddRow(WeaponSpecialMaterialId, Row);
    Row.Group = EGirlSaviorMaterialGroup::Training;
    Row.DisplayOrder = 7;
    Table->AddRow(TrainingSpecialMaterialId, Row);
    Profile->MaterialTable = Table;
    Profile->OrdinaryMaterialId = SupportMaterialId;
    return Profile;
}

FGirlSaviorRunLootInit MakePuzzleLootRun(int32 OrdinaryCacheAwardCount = 1)
{
    FGirlSaviorRunLootInit Init;
    Init.RunId = FGuid::NewGuid();
    Init.MissionId = TEXT("Test.Puzzle");
    Init.RoomIds.Add(PuzzleRewardRoomId);
    Init.CombatLootProfile = MakeRewardProfile();
    Init.PuzzleCacheId = PuzzleCacheId;
    Init.PuzzleCacheAwards = {{SupportMaterialId, 3}};
    auto* DisplayDefinition = NewObject<UGirlSaviorLootCacheDefinition>();
    DisplayDefinition->DisplayName = FText::FromString(TEXT("Puzzle cache"));
    Init.CacheDefinitions.Add(PuzzleCacheId, DisplayDefinition);
    auto* OrdinaryDefinition = NewObject<UGirlSaviorLootCacheDefinition>();
    OrdinaryDefinition->DisplayName = FText::FromString(TEXT("Ordinary cache"));
    OrdinaryDefinition->FixedAwards = {{SupportMaterialId, OrdinaryCacheAwardCount}};
    Init.CacheDefinitions.Add(OrdinaryCacheId, OrdinaryDefinition);
    return Init;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPuzzleRewardBoundaryTest, "GirlSavior.Expeditions.Puzzles.Rewards.GateBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorPuzzleRewardBoundaryTest::RunTest(const FString& Parameters)
{
    auto* Profile = MakeRewardProfile();
    TArray<FGirlSaviorMaterialAward> Awards;
    const struct { double Budget; int32 Quantity; } Cases[] = {
        {1.499999, 1}, {1.50, 2}, {1.500001, 2}, {1.7625, 2}, {1.999999, 2}, {2.00, 3}, {2.000001, 3}
    };
    for (const auto& Case : Cases)
    {
        TestTrue(FString::Printf(TEXT("Resolve gate I at %.6f"), Case.Budget),
            GirlSavior::Puzzles::TryResolveGateReward(Case.Budget, *Profile, Awards)
            && Awards == TArray<FGirlSaviorMaterialAward>{{SupportMaterialId, Case.Quantity}});
    }

    for (const FName OrdinaryId : {WeaponMaterialId, TrainingMaterialId})
    {
        Profile->OrdinaryMaterialId = OrdinaryId;
        TestTrue(FString::Printf(TEXT("Use the mission's ordinary %s"), *OrdinaryId.ToString()),
            GirlSavior::Puzzles::TryResolveGateReward(1.50, *Profile, Awards)
            && Awards == TArray<FGirlSaviorMaterialAward>{{OrdinaryId, 2}});
    }

    for (const double Budget : {-1.0, 0.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
    {
        Awards = {{SupportMaterialId, 1}};
        TestFalse(TEXT("Reject a nonpositive or nonfinite budget"),
            GirlSavior::Puzzles::TryResolveGateReward(Budget, *Profile, Awards));
        TestTrue(TEXT("A failed lookup clears previous awards"), Awards.IsEmpty());
    }

    for (const FName InvalidId : {UniqueMaterialId, FName(TEXT("MissingMaterial"))})
    {
        Profile->OrdinaryMaterialId = InvalidId;
        TestFalse(TEXT("Reject missing or unique material"),
            GirlSavior::Puzzles::TryResolveGateReward(2.00, *Profile, Awards));
    }
    Profile->OrdinaryMaterialId = SupportMaterialId;
    auto* MisclassifiedMaterial = Profile->MaterialTable->FindRow<FGirlSaviorMaterialRow>(
        SupportMaterialId, TEXT("Puzzle fixture"), false);
    if (TestNotNull(TEXT("Fixture has the canonical support material"), MisclassifiedMaterial))
    {
        MisclassifiedMaterial->Group = EGirlSaviorMaterialGroup::Weapon;
        TestFalse(TEXT("Reject a canonical ID classified under the wrong group"),
            GirlSavior::Puzzles::TryResolveGateReward(2.00, *Profile, Awards));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSidePuzzleRewardTest, "GirlSavior.Expeditions.Puzzles.Rewards.SidePuzzleBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimePuzzleCachesTest, "GirlSavior.Expeditions.Puzzles.Rewards.RuntimeCaches",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimePuzzleCachesTest::RunTest(const FString& Parameters)
{
    auto Init = MakePuzzleLootRun();
    Init.RuntimePuzzleCacheAwards.Add(PuzzleCacheId, MoveTemp(Init.PuzzleCacheAwards));
    Init.PuzzleCacheId = NAME_None;
    Init.RuntimePuzzleCacheAwards.Add(OrdinaryCacheId, {{WeaponMaterialId, 2}});
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;
    if (!TestTrue(TEXT("A fresh run binds two independent puzzle caches"), Loot->TryInitializeRun(Init, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("The first puzzle opens eligibility for its exact cache"), Loot->TryUnlockPuzzleCache(PuzzleCacheId));
    TestFalse(TEXT("The second puzzle remains locked"), Loot->TryOpenCache(OrdinaryCacheId, Error));
    TestTrue(TEXT("Claim the first reward"), Loot->TryOpenCache(PuzzleCacheId, Error));
    const auto Snapshot = Loot->CaptureRunLoot();
    TestTrue(TEXT("The legacy singleton is absent from an indexed snapshot"), Snapshot.UnlockedPuzzleCacheId.IsNone());

    auto* RestoredLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestFalse(TEXT("An opened cache requires the matching solved puzzle"), RestoredLoot->TryRestoreRunLoot(Init, Snapshot, Error));
    Init.RestoredUnlockedPuzzleCacheIds.Add(PuzzleCacheId);
    TestFalse(TEXT("Fresh runs refuse a supplied saved unlock"), RestoredLoot->TryInitializeRun(Init, Error));
    if (!TestTrue(TEXT("The matching solved puzzle restores the previously claimed cache"),
        RestoredLoot->TryRestoreRunLoot(Init, Snapshot, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestFalse(TEXT("Restored rewards cannot be collected again"), RestoredLoot->TryOpenCache(PuzzleCacheId, Error));
    TestTrue(TEXT("The other instance can still be solved and claimed"),
        RestoredLoot->TryUnlockPuzzleCache(OrdinaryCacheId) && RestoredLoot->TryOpenCache(OrdinaryCacheId, Error));
    auto SideVictory = Snapshot;
    SideVictory.Bag.MaterialCounts.Add(WeaponSpecialMaterialId, 1);
    auto* RestoredSideLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestFalse(TEXT("A bag delta requires a verified encounter award"), RestoredSideLoot->TryRestoreRunLoot(Init, SideVictory, Error));
    Init.RestoredRuntimeEncounterAwards.Add(TEXT("SideArena.Elite"), {{WeaponSpecialMaterialId, 1}});
    TestTrue(TEXT("A verified elite award can be reconstructed alongside puzzle claims"),
        RestoredSideLoot->TryRestoreRunLoot(Init, SideVictory, Error));
    return true;
}

bool FGirlSaviorSidePuzzleRewardTest::RunTest(const FString& Parameters)
{
    auto* Profile = MakeRewardProfile();
    TArray<FGirlSaviorMaterialAward> Awards;
    const struct { FName Ordinary; FName Special; } Materials[] = {
        {SupportMaterialId, SupportSpecialMaterialId},
        {WeaponMaterialId, WeaponSpecialMaterialId},
        {TrainingMaterialId, TrainingSpecialMaterialId}
    };
    const struct { double Budget; int32 BaseCount; } Budgets[] = {
        {1.499999, 1}, {1.50, 2}, {1.500001, 2}, {1.7625, 2}, {1.999999, 2}, {2.00, 3}, {2.000001, 3}
    };
    for (const auto& Pair : Materials)
    {
        Profile->OrdinaryMaterialId = Pair.Ordinary;
        for (const auto& Case : Budgets)
        {
            for (int32 Tier = 1; Tier <= 3; ++Tier)
            {
                TArray<FGirlSaviorMaterialAward> Expected{{Pair.Ordinary, Case.BaseCount + Tier}};
                if (Tier > 1)
                {
                    Expected.Add({Pair.Special, Tier - 1});
                    Expected.Sort([](const auto& First, const auto& Second)
                    {
                        return First.MaterialId.LexicalLess(Second.MaterialId);
                    });
                }
                TestTrue(FString::Printf(TEXT("Side tier %d at %.6f uses the exact %s award"),
                    Tier, Case.Budget, *Pair.Ordinary.ToString()),
                    GirlSavior::Puzzles::TryResolveSidePuzzleReward(Case.Budget, Tier, *Profile, Awards) && Awards == Expected);
            }
        }
    }

    TestFalse(TEXT("Reject a tier outside I through III"),
        GirlSavior::Puzzles::TryResolveSidePuzzleReward(2.14, 4, *Profile, Awards));
    TestTrue(TEXT("The rejected reward clears the output"), Awards.IsEmpty());
    Profile->OrdinaryMaterialId = SupportMaterialId;
    Profile->MaterialTable->RemoveRow(SupportSpecialMaterialId);
    TestFalse(TEXT("Tier III requires its special material"),
        GirlSavior::Puzzles::TryResolveSidePuzzleReward(2.14, 3, *Profile, Awards));
    TestTrue(TEXT("A missing special row never awards partial loot"), Awards.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPuzzleRewardClaimTest, "GirlSavior.Expeditions.Puzzles.Rewards.CacheClaim",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorPuzzleRewardClaimTest::RunTest(const FString& Parameters)
{
    FGirlSaviorRunLootInit Init = MakePuzzleLootRun();
    FText Error;
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    if (!TestTrue(TEXT("Initialize a puzzle cache alongside an ordinary cache"), Loot->TryInitializeRun(Init, Error)))
    {
        AddError(Error.ToString());
        return false;
    }

    int32 CommitCount = 0;
    TArray<FGirlSaviorMaterialAward> LastAwards;
    Loot->OnLootCommitted.AddLambda([&](const FGirlSaviorLootCommit& Commit)
    {
        ++CommitCount;
        LastAwards = Commit.MaterialAwards;
    });

    const auto Unsolved = Loot->CaptureRunLoot();
    TestTrue(TEXT("The closed puzzle cache has the exact resolved awards"),
        Unsolved.Caches.FindChecked(PuzzleCacheId).ResolvedAwards == Init.PuzzleCacheAwards);
    TestTrue(TEXT("Unsolved snapshot has no unlock"), Unsolved.UnlockedPuzzleCacheId.IsNone());
    TestFalse(TEXT("Direct pre-solve claim is refused"), Loot->TryOpenCache(PuzzleCacheId, Error));
    TestTrue(TEXT("Pre-solve claim leaves the bag empty"), Loot->GetBagState().MaterialCounts.IsEmpty());
    TestFalse(TEXT("Pre-solve claim keeps the cache closed"), Loot->IsCacheOpened(PuzzleCacheId));
    TestFalse(TEXT("Cannot unlock an ordinary cache as a puzzle reward"), Loot->TryUnlockPuzzleCache(OrdinaryCacheId));
    TestTrue(TEXT("The ordinary cache remains available"), Loot->TryOpenCache(OrdinaryCacheId, Error));
    TestEqual(TEXT("Only the ordinary claim published"), CommitCount, 1);
    TestTrue(TEXT("The admitted solve unlocks the puzzle cache"), Loot->TryUnlockPuzzleCache(PuzzleCacheId));
    TestFalse(TEXT("A second unlock is refused"), Loot->TryUnlockPuzzleCache(PuzzleCacheId));
    TestFalse(TEXT("Unlock keeps the chest closed"), Loot->IsCacheOpened(PuzzleCacheId));
    TestEqual(TEXT("Unlock leaves the bag unchanged"), Loot->GetBagState().MaterialCounts.FindRef(SupportMaterialId), 1);
    TestEqual(TEXT("Unlock emits no loot commit"), CommitCount, 1);
    const auto Solved = Loot->CaptureRunLoot();
    TestEqual(TEXT("Snapshot records the unlocked cache"), Solved.UnlockedPuzzleCacheId, PuzzleCacheId);

    TestTrue(TEXT("The solved cache pays once"), Loot->TryOpenCache(PuzzleCacheId, Error));
    TestFalse(TEXT("The solved cache refuses a second claim"), Loot->TryOpenCache(PuzzleCacheId, Error));
    TestEqual(TEXT("Claim publishes exactly once"), CommitCount, 2);
    TestTrue(TEXT("Claim publishes the exact resolved awards"), LastAwards == Init.PuzzleCacheAwards);
    TestEqual(TEXT("Bag includes both awards"), Loot->GetBagState().MaterialCounts.FindRef(SupportMaterialId), 4);
    const auto Claimed = Loot->CaptureRunLoot();
    Loot->OnLootCommitted.Clear();

    for (const auto* Snapshot : {&Unsolved, &Solved, &Claimed})
    {
        auto* RestoredLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
        TestTrue(TEXT("Restore a consistent puzzle snapshot"), RestoredLoot->TryRestoreRunLoot(Init, *Snapshot, Error));
        TestEqual(TEXT("Restore preserves the unlock"), RestoredLoot->CaptureRunLoot().UnlockedPuzzleCacheId,
            Snapshot->UnlockedPuzzleCacheId);
        TestEqual(TEXT("Restore preserves the claim"), RestoredLoot->IsCacheOpened(PuzzleCacheId),
            Snapshot->Caches.FindChecked(PuzzleCacheId).bOpened);
        TestTrue(TEXT("Restore preserves the saved bag"),
            RestoredLoot->GetBagState().MaterialCounts.OrderIndependentCompareEqual(Snapshot->Bag.MaterialCounts));
        if (Snapshot == &Claimed)
        {
            TestFalse(TEXT("Reusing a restored claimed chest awards nothing"), RestoredLoot->TryOpenCache(PuzzleCacheId, Error));
            TestTrue(TEXT("Reusing the chest leaves the saved bag intact"),
                RestoredLoot->GetBagState().MaterialCounts.OrderIndependentCompareEqual(Snapshot->Bag.MaterialCounts));
        }
    }

    auto InvalidSnapshot = Claimed;
    InvalidSnapshot.UnlockedPuzzleCacheId = NAME_None;
    auto* RestoreTarget = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestFalse(TEXT("Reject a claimed puzzle cache without unlock"), RestoreTarget->TryRestoreRunLoot(Init, InvalidSnapshot, Error));
    InvalidSnapshot.UnlockedPuzzleCacheId = OrdinaryCacheId;
    TestFalse(TEXT("Reject an unlock for the wrong cache"), RestoreTarget->TryRestoreRunLoot(Init, InvalidSnapshot, Error));
    InvalidSnapshot = Claimed;
    ++InvalidSnapshot.Caches.FindChecked(PuzzleCacheId).ResolvedAwards[0].Count;
    ++InvalidSnapshot.Bag.MaterialCounts.FindChecked(SupportMaterialId);
    TestFalse(TEXT("Reject any change to the launch award"), RestoreTarget->TryRestoreRunLoot(Init, InvalidSnapshot, Error));
    InvalidSnapshot = Claimed;
    InvalidSnapshot.Bag.MaterialCounts.Reset();
    TestFalse(TEXT("Reject a claimed cache with a missing bag award"), RestoreTarget->TryRestoreRunLoot(Init, InvalidSnapshot, Error));

    Loot->ResetRun();
    Init.RunId = FGuid::NewGuid();
    TestTrue(TEXT("Start a fresh run"), Loot->TryInitializeRun(Init, Error));
    TestFalse(TEXT("The puzzle cache starts locked again"), Loot->TryOpenCache(PuzzleCacheId, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPuzzleRewardRejectedClaimTest,
    "GirlSavior.Expeditions.Puzzles.Rewards.RejectedCacheClaim",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorPuzzleRewardRejectedClaimTest::RunTest(const FString& Parameters)
{
    const FGirlSaviorRunLootInit Init = MakePuzzleLootRun(MAX_int32 - 1);
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;

    auto InvalidInit = Init;
    InvalidInit.PuzzleCacheAwards.Reset();
    TestFalse(TEXT("A registered puzzle cache requires its exact batch"), Loot->TryInitializeRun(InvalidInit, Error));
    InvalidInit = Init;
    InvalidInit.PuzzleCacheId = NAME_None;
    TestFalse(TEXT("Puzzle awards require a puzzle cache ID"), Loot->TryInitializeRun(InvalidInit, Error));
    InvalidInit = Init;
    InvalidInit.CacheDefinitions.Remove(PuzzleCacheId);
    TestFalse(TEXT("A puzzle cache requires a display definition"), Loot->TryInitializeRun(InvalidInit, Error));
    InvalidInit = Init;
    InvalidInit.PuzzleCacheAwards[0].MaterialId = TEXT("MissingMaterial");
    TestFalse(TEXT("A puzzle cache requires an available material row"), Loot->TryInitializeRun(InvalidInit, Error));

    if (!TestTrue(TEXT("Initialize a valid run after rejected candidates"), Loot->TryInitializeRun(Init, Error))
        || !TestTrue(TEXT("Fill the bag with an ordinary cache"), Loot->TryOpenCache(OrdinaryCacheId, Error))
        || !TestTrue(TEXT("Unlock the puzzle cache"), Loot->TryUnlockPuzzleCache(PuzzleCacheId)))
    {
        return false;
    }
    int32 CommitCount = 0;
    Loot->OnLootCommitted.AddLambda([&](const FGirlSaviorLootCommit&) { ++CommitCount; });
    TestFalse(TEXT("Reject a claim that would overflow the bag"), Loot->TryOpenCache(PuzzleCacheId, Error));
    TestEqual(TEXT("Rejected claim leaves the bag unchanged"), Loot->GetBagState().MaterialCounts.FindRef(SupportMaterialId),
        MAX_int32 - 1);
    TestFalse(TEXT("Rejected claim leaves the chest closed"), Loot->IsCacheOpened(PuzzleCacheId));
    TestEqual(TEXT("Rejected claim emits no loot commit"), CommitCount, 0);
    TestEqual(TEXT("Rejected claim preserves the solve"), Loot->CaptureRunLoot().UnlockedPuzzleCacheId, PuzzleCacheId);
    Loot->OnLootCommitted.Clear();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStagedRescueLootTest, "GirlSavior.Expeditions.Loot.StagedRescueAward",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStagedRescueLootTest::RunTest(const FString& Parameters)
{
    auto Init = MakePuzzleLootRun();
    Init.RescueObjectiveId = TEXT("Liora");
    Init.RescueObjectiveAwards = {{SupportMaterialId, 2}};
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;
    if (!TestTrue(TEXT("Admit a new rescue with a puzzle reward"), Loot->TryInitializeRun(Init, Error))
        || !TestTrue(TEXT("Add material already in the rescue batch"), Loot->TryOpenCache(OrdinaryCacheId, Error)))
    {
        return false;
    }

    FGirlSaviorRescueObjectiveReceipt Receipt;
    Receipt.RunId = Init.RunId;
    Receipt.MissionId = Init.MissionId;
    Receipt.HeroineId = Init.RescueObjectiveId;
    Receipt.Awards = Init.RescueObjectiveAwards;
    const auto Before = Loot->CaptureRunLoot();
    int32 LootEvents = 0;
    const FDelegateHandle Subscription = Loot->OnLootCommitted.AddLambda([&LootEvents](const FGirlSaviorLootCommit&) { ++LootEvents; });
    FGirlSaviorRunLootSnapshot Projection;
    TestEqual(TEXT("The exact new receipt projects a staged award"), Loot->TryProjectRescueAwards(Receipt, Projection),
        EGirlSaviorRescueAwardResult::Applied);
    TestEqual(TEXT("Projection adds the award to the existing stack"), Projection.Bag.MaterialCounts.FindRef(SupportMaterialId), 3);
    TestEqual(TEXT("Projection records the rescue marker"), Projection.AppliedRescueObjectiveId, Init.RescueObjectiveId);
    TestTrue(TEXT("Projection preserves earlier cache history"), Loot->IsCacheOpened(OrdinaryCacheId)
        && Projection.Caches.FindRef(OrdinaryCacheId).bOpened);
    TestTrue(TEXT("Before commit the live bag and rescue marker still match the old snapshot"),
        Loot->GetBagState().MaterialCounts.OrderIndependentCompareEqual(Before.Bag.MaterialCounts)
        && Loot->CaptureRunLoot().AppliedRescueObjectiveId.IsNone());
    TestEqual(TEXT("Staging never broadcasts an award"), LootEvents, 0);

    auto* Restored = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestTrue(TEXT("The staged projection is a valid checkpoint with its exact receipt"),
        Restored->TryRestoreRunLoot(Init, Projection, Error, &Receipt));
    auto ChangedReceipt = Receipt;
    ++ChangedReceipt.Awards[0].Count;
    auto RejectedProjection = Projection;
    TestEqual(TEXT("A conflicting receipt is rejected"), Loot->TryProjectRescueAwards(ChangedReceipt, RejectedProjection),
        EGirlSaviorRescueAwardResult::Rejected);
    TestFalse(TEXT("Rejected staging clears the output"), RejectedProjection.RunId.IsValid());

    FGirlSaviorLootCommit Commit;
    TestEqual(TEXT("After verification the live bag can adopt the exact award"), Loot->TryApplyVerifiedRescueAwards(Receipt, Commit),
        EGirlSaviorRescueAwardResult::Applied);
    TestTrue(TEXT("The resulting live bag matches the projection"),
        Loot->GetBagState().MaterialCounts.OrderIndependentCompareEqual(Projection.Bag.MaterialCounts));
    TestEqual(TEXT("The exact duplicate yields no second projection"), Loot->TryProjectRescueAwards(Receipt, Projection),
        EGirlSaviorRescueAwardResult::AlreadyApplied);
    TestFalse(TEXT("A duplicate clears the staged output"), Projection.RunId.IsValid());
    TestEqual(TEXT("No award is emitted without explicit publication"), LootEvents, 0);
    Loot->OnLootCommitted.Remove(Subscription);
    return true;
}

#endif
