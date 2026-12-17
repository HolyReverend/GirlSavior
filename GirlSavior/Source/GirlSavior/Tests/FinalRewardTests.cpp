#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorFinalReward.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFinalRewardTest, "GirlSavior.Expedition.Loot.FinalReward",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFinalRewardTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionRewards;
    const FName CacheId(TEXT("Fixture.FinalCache"));
    const FName Pin(TEXT("WatchmanFiringPin"));
    const auto* Profile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    if (!TestNotNull(TEXT("Weapon combat loot profile"), Profile))
    {
        return false;
    }

    auto* Definition = NewObject<UGirlSaviorLootCacheDefinition>();
    Definition->DisplayName = FText::FromString(TEXT("Fixture final cache"));
    Definition->FixedAwards = {{Pin, 1}};
    FGirlSaviorRunLootInit Init;
    Init.RunId = FGuid::NewGuid();
    Init.MissionId = TEXT("Fixture.Gathering");
    Init.RoomIds.Add(TEXT("Fixture.FinalRoom"));
    Init.CombatLootProfile = Profile;
    Init.CacheDefinitions.Add(CacheId, Definition);
    Init.FinalRewardCacheId = CacheId;

    FText Error;
    FRandomStream Stream(60);
    TSet<FName> Draws;
    for (int32 RunIndex = 0; RunIndex < 90; ++RunIndex)
    {
        auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
        if (!TestTrue(TEXT("General reward initializes"), Loot->TryInitializeRun(Init, Error, &Stream)))
        {
            AddError(Error.ToString());
            return false;
        }
        const auto Snapshot = Loot->CaptureRunLoot();
        const FName Material = GetFrozenMaterial(Snapshot);
        TestTrue(TEXT("General draw belongs to the pool"), GetGeneralPool().Contains(Material));
        TestEqual(TEXT("Exactly one unique award"), Snapshot.Caches.FindChecked(CacheId).ResolvedAwards.Num(), 1);
        Draws.Add(Material);
    }
    TestEqual(TEXT("All nine materials are reachable"), Draws.Num(), 9);

    Init.MissionId = TEXT("Hunt.Stonebreaker");
    Init.HuntTargetInstanceId = TEXT("Fixture.MarkedElite");
    Init.HuntEliteAwards = {{Profile->OrdinaryMaterialId, 2}};
    Init.HuntObjectiveAwards = {{Profile->OrdinaryMaterialId, 2}};
    Init.HuntRewardTargetId = TEXT("Shotgun");
    auto* Hunt = NewObject<UGirlSaviorExpeditionLootComponent>();
    if (!TestTrue(TEXT("Weapon Hunt initializes"), Hunt->TryInitializeRun(Init, Error, &Stream)))
    {
        AddError(Error.ToString());
        return false;
    }
    const FName Bolt(TEXT("ThunderIronBolt"));
    auto Closed = Hunt->CaptureRunLoot();
    Closed.FinalRewardCacheId = NAME_None;
    TestEqual(TEXT("Hunt freezes the shotgun reward"), GetFrozenMaterial(Closed), Bolt);
    Init.HuntRewardTargetId = TEXT("Pistol");
    auto* Resumed = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestTrue(TEXT("Closed cache resumes after Camp target change"), Resumed->TryRestoreRunLoot(Init, Closed, Error));
    TestTrue(TEXT("Opening grants the original reward"), Resumed->TryOpenCache(CacheId, Error));
    TestEqual(TEXT("The bag receives one frozen bolt"), Resumed->GetBagState().MaterialCounts.FindRef(Bolt), 1);
    auto* Opened = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestTrue(TEXT("Opened cache resumes"), Opened->TryRestoreRunLoot(Init, Resumed->CaptureRunLoot(), Error));
    TestFalse(TEXT("Opened cache cannot grant a second reward"), Opened->TryOpenCache(CacheId, Error));

    Init.HuntRewardTargetId = TEXT("ChainLightning");
    auto* SupportFixture = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestTrue(TEXT("Synthetic skill Hunt initializes"), SupportFixture->TryInitializeRun(Init, Error, &Stream));
    TestEqual(TEXT("Chain Lightning guarantees its own resource"), GetFrozenMaterial(SupportFixture->CaptureRunLoot()),
        FName(TEXT("StormVein")));

    Closed.Caches.FindChecked(CacheId).ResolvedAwards = {{Pin, 1}};
    Init.HuntRewardTargetId = NAME_None;
    auto* Legacy = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestTrue(TEXT("E1 authored Hunt reward resumes without a target"), Legacy->TryRestoreRunLoot(Init, Closed, Error));
    TestEqual(TEXT("E1 reward remains frozen"), GetFrozenMaterial(Legacy->CaptureRunLoot()), Pin);
    return true;
}

#endif
