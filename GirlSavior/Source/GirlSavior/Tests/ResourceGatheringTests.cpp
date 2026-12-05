#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Misc/AutomationTest.h"

namespace GirlSavior::ResourceGatheringTests
{
const FName EarlyCache(TEXT("Gathering.Cache.Early"));
const FName SharedCache(TEXT("Gathering.Cache.Shared"));
const FName FinalCache(TEXT("Gathering.Cache.Final"));
const FName OtherCache(TEXT("Gathering.Cache.Other"));
const FName BuildingMaterials(TEXT("BuildingMaterials"));
const FName MountingAssembly(TEXT("MountingAssembly"));

UGirlSaviorLootCacheDefinition* MakeCache(TArray<FGirlSaviorMaterialAward> Awards)
{
    auto* Cache = NewObject<UGirlSaviorLootCacheDefinition>();
    Cache->DisplayName = FText::FromString(TEXT("Resource Gathering test cache"));
    Cache->FixedAwards = MoveTemp(Awards);
    return Cache;
}

FGirlSaviorRunLootInit MakeRun(bool bSupportProfile)
{
    auto* Profile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr, bSupportProfile
        ? TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Support.DA_CombatLoot_Support")
        : TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    const auto* ExistingFinal = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_Final.DA_LootCache_Final"));
    const FName Ordinary(bSupportProfile ? TEXT("EchoThread") : TEXT("TwilightAlloyShard"));
    const FName Special(bSupportProfile ? TEXT("ResonancePrism") : TEXT("HardenedCore"));
    FGirlSaviorRunLootInit Init;
    Init.RunId = FGuid::NewGuid();
    Init.MissionId = TEXT("Gathering.Test");
    Init.RoomIds.Add(TEXT("Gathering.SharedRoom"));
    Init.CombatLootProfile = Profile;
    Init.ResourceGathering.ObjectiveId = TEXT("Gathering.TwoCaches");
    Init.ResourceGathering.EarlyTargetCacheId = EarlyCache;
    Init.ResourceGathering.SharedTargetCacheId = SharedCache;
    Init.ResourceGathering.ObjectiveAwards = {{BuildingMaterials, 6}, {Special, 1}, {MountingAssembly, 1}};
    Init.ResourceGathering.ObjectiveAwards.Sort([](const auto& A, const auto& B)
    {
        return A.MaterialId.LexicalLess(B.MaterialId);
    });
    Init.ResourceGatheringFinalCacheId = FinalCache;
    Init.CacheDefinitions.Add(EarlyCache, MakeCache({{Ordinary, 2}, {BuildingMaterials, 4}}));
    Init.CacheDefinitions.Add(SharedCache, MakeCache({{Ordinary, 4}, {Special, 1}}));
    auto* Final = MakeCache({{Ordinary, 4}, {Special, 1}});
    if (ExistingFinal)
    {
        Final->RandomMaterialPool = ExistingFinal->RandomMaterialPool;
    }
    Init.CacheDefinitions.Add(FinalCache, Final);
    return Init;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringClaimsTest, "GirlSavior.Expeditions.ResourceGathering.Claims",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringClaimsTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ResourceGatheringTests;
    for (const bool bSupport : {false, true})
    {
        auto Init = MakeRun(bSupport);
        const FName Ordinary(bSupport ? TEXT("EchoThread") : TEXT("TwilightAlloyShard"));
        const FName Special(bSupport ? TEXT("ResonancePrism") : TEXT("HardenedCore"));
        FText Error;
        auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
        if (!TestTrue(TEXT("Admit the gathering sources"), Loot->TryInitializeRun(Init, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        const auto Started = Loot->CaptureRunLoot();
        const auto& FinalAwards = Started.Caches.FindChecked(FinalCache).ResolvedAwards;
        const auto* FinalDefinition = Init.CacheDefinitions.FindChecked(FinalCache);
        TestEqual(TEXT("Use the nine-item pool"), FinalDefinition->RandomMaterialPool.Num(), 9);
        if (!TestEqual(TEXT("Final chest resolves two fixed rows and one unique"), FinalAwards.Num(), 3))
        {
            return false;
        }
        const FName Unique = FinalAwards.Last().MaterialId;
        TestTrue(TEXT("Use an eligible unique row"), FinalDefinition->RandomMaterialPool.Contains(Unique));

        FGirlSaviorRunLootSnapshot Candidate;
        TestEqual(TEXT("Begin with zero target claims"), Loot->GetResourceGatheringTargetCount(), 0);
        TestFalse(TEXT("Cannot stage the shared target first"), Loot->TryStageResourceGatheringCompletion(SharedCache, Candidate, Error));
        TestFalse(TEXT("Cannot open the shared target through the ordinary cache path"), Loot->TryOpenCache(SharedCache, Error));
        TestFalse(TEXT("Cannot open the final reward before the goal"), Loot->TryOpenCache(FinalCache, Error));
        if (!TestTrue(TEXT("Open the early target"), Loot->TryOpenCache(EarlyCache, Error)))
        {
            return false;
        }
        TestFalse(TEXT("Repeat claim yields nothing"), Loot->TryOpenCache(EarlyCache, Error));
        TestEqual(TEXT("One distinct target claimed"), Loot->GetResourceGatheringTargetCount(), 1);
        TestFalse(TEXT("Wrong source cannot complete the goal"), Loot->TryStageResourceGatheringCompletion(FinalCache, Candidate, Error));
        TestEqual(TEXT("Early cache materials"), Loot->GetBagState().MaterialCounts.FindRef(Ordinary), 2);
        TestEqual(TEXT("Early construction stock"), Loot->GetBagState().MaterialCounts.FindRef(BuildingMaterials), 4);
        int32 StagingFeedbackCount = 0;
        const auto StagingFeedbackHandle = Loot->OnLootCommitted.AddLambda(
            [&StagingFeedbackCount](const FGirlSaviorLootCommit&) { ++StagingFeedbackCount; });
        const bool bStaged = Loot->TryStageResourceGatheringCompletion(SharedCache, Candidate, Error);
        Loot->OnLootCommitted.Remove(StagingFeedbackHandle);
        if (!TestTrue(TEXT("Stage the shared cache and posted award"), bStaged))
        {
            AddError(Error.ToString());
            return false;
        }
        TestEqual(TEXT("Prepared candidate belongs to the same run"), Candidate.RunId, Init.RunId);
        TestEqual(TEXT("Staging leaves the live objective at one target"), Loot->GetResourceGatheringTargetCount(), 1);
        TestEqual(TEXT("Staging emits no loot feedback"), StagingFeedbackCount, 0);
        TestTrue(TEXT("Candidate marks the second cache opened"), Candidate.Caches.FindChecked(SharedCache).bOpened);
        TestEqual(TEXT("Candidate includes both cache awards"), Candidate.Bag.MaterialCounts.FindRef(Ordinary), 6);
        TestEqual(TEXT("Candidate includes the shared rare and posted rare"), Candidate.Bag.MaterialCounts.FindRef(Special), 2);
        TestEqual(TEXT("Candidate includes the construction objective award"), Candidate.Bag.MaterialCounts.FindRef(BuildingMaterials), 10);
        TestEqual(TEXT("Candidate includes one mounting assembly"), Candidate.Bag.MaterialCounts.FindRef(MountingAssembly), 1);

        auto Tampered = Candidate;
        Tampered.AppliedResourceGatheringObjectiveId = NAME_None;
        auto* InvalidLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
        TestFalse(TEXT("Reject a shared claim with no applied objective"), InvalidLoot->TryRestoreRunLoot(Init, Tampered, Error));
        Tampered = Candidate;
        --Tampered.Bag.MaterialCounts.FindChecked(Special);
        TestFalse(TEXT("Reject a snapshot missing the posted rare"), InvalidLoot->TryRestoreRunLoot(Init, Tampered, Error));

        auto* RestoredLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
        if (!TestTrue(TEXT("Verified loot snapshot can project both claims"), RestoredLoot->TryRestoreRunLoot(Init, Candidate, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        TestEqual(TEXT("Both target caches claimed"), RestoredLoot->GetResourceGatheringTargetCount(), 2);
        TestFalse(TEXT("Completed objective rejects another staged reward"), RestoredLoot->TryStageResourceGatheringCompletion(SharedCache, Candidate, Error));
        TestTrue(TEXT("Optional final chest unlocks"), RestoredLoot->TryOpenCache(FinalCache, Error));
        TestFalse(TEXT("Optional final chest pays only once"), RestoredLoot->TryOpenCache(FinalCache, Error));
        TestEqual(TEXT("Full fixed ordinary payout"), RestoredLoot->GetBagState().MaterialCounts.FindRef(Ordinary), 10);
        TestEqual(TEXT("Full fixed special payout"), RestoredLoot->GetBagState().MaterialCounts.FindRef(Special), 3);
        TestEqual(TEXT("Final chest grants the original draw"), RestoredLoot->GetBagState().MaterialCounts.FindRef(Unique), 1);

        RestoredLoot->ResetRun();
        Init.RunId = FGuid::NewGuid();
        TestTrue(TEXT("Another run can start after reset"), RestoredLoot->TryInitializeRun(Init, Error));
        TestEqual(TEXT("No claimed targets carry into another run"), RestoredLoot->GetResourceGatheringTargetCount(), 0);
        TestTrue(TEXT("The next run starts with an empty bag"), RestoredLoot->GetBagState().MaterialCounts.IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringOverflowTest, "GirlSavior.Expeditions.ResourceGathering.Overflow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringOverflowTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ResourceGatheringTests;
    FText Error;
    auto Init = MakeRun(false);
    Init.CacheDefinitions.Add(OtherCache, MakeCache({{TEXT("HardenedCore"), MAX_int32 - 1}}));
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    if (!TestTrue(TEXT("Admit a valid overflow fixture"), Loot->TryInitializeRun(Init, Error))
        || !TestTrue(TEXT("Claim the early target"), Loot->TryOpenCache(EarlyCache, Error))
        || !TestTrue(TEXT("Open unrelated cache"), Loot->TryOpenCache(OtherCache, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Unrelated cache cannot advance the objective"), Loot->GetResourceGatheringTargetCount(), 1);
    const auto Before = Loot->CaptureRunLoot();
    FGirlSaviorRunLootSnapshot Candidate;
    TestFalse(TEXT("Reject combined shared claim and bonus overflow"), Loot->TryStageResourceGatheringCompletion(SharedCache, Candidate, Error));
    TestFalse(TEXT("Rejected completion does not assign a candidate"), Candidate.RunId.IsValid());
    TestFalse(TEXT("Rejected completion keeps the shared cache closed"), Loot->IsCacheOpened(SharedCache));
    TestTrue(TEXT("Rejected completion preserves the whole bag"), Before.Bag.MaterialCounts.OrderIndependentCompareEqual(Loot->GetBagState().MaterialCounts));
    return true;
}

#endif
