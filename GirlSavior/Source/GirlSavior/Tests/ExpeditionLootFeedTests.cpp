#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorLootFeedWidget.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLootFeedTest, "GirlSavior.Expedition.Loot.Feed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionLootFeedTest::RunTest(const FString& Parameters)
{
    const auto* MaterialTable = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/DT_UpgradeMaterials.DT_UpgradeMaterials"));
    const auto* WeaponTable = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    const auto* CombatLootProfile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    if (!TestNotNull(TEXT("Authored material table"), MaterialTable)
        || !TestNotNull(TEXT("Authored weapon table"), WeaponTable)
        || !TestNotNull(TEXT("Authored weapon loot profile"), CombatLootProfile))
    {
        return false;
    }

    const FName ShardId(TEXT("TwilightAlloyShard"));
    const FName CoreId(TEXT("HardenedCore"));
    const FName LootFeedShotgunId(TEXT("Shotgun"));
    const auto* Shard = MaterialTable->FindRow<FGirlSaviorMaterialRow>(ShardId, TEXT("Feed test"));
    const auto* Core = MaterialTable->FindRow<FGirlSaviorMaterialRow>(CoreId, TEXT("Feed test"));
    const auto* Shotgun = WeaponTable->FindRow<FGirlSaviorWeaponRow>(LootFeedShotgunId, TEXT("Feed test"));
    if (!TestNotNull(TEXT("Authored shard row"), Shard) || !TestNotNull(TEXT("Authored core row"), Core)
        || !TestNotNull(TEXT("Authored shotgun row"), Shotgun))
    {
        return false;
    }

    const FGuid RunId = FGuid::NewGuid();
    auto* Feed = NewObject<UGirlSaviorLootFeedWidget>();
    TestTrue(TEXT("New presentation starts empty"), Feed->GetEntries().IsEmpty());
    const double ArrivalGameSeconds[] = {0.0, 0.2, 0.4, 0.6, 0.8, 1.0};
    for (int32 ArrivalIndex = 0; ArrivalIndex < UE_ARRAY_COUNT(ArrivalGameSeconds); ++ArrivalIndex)
    {
        FGirlSaviorLootCommit Commit;
        Commit.RunId = RunId;
        Commit.GameTimeSeconds = ArrivalGameSeconds[ArrivalIndex];
        Commit.MaterialAwards.Add({ShardId, ArrivalIndex + 1});
        Feed->AddCommit(Commit, *MaterialTable, WeaponTable);
    }
    if (!TestEqual(TEXT("Six arrivals evict the oldest immediately"), Feed->GetEntries().Num(), 5))
    {
        return false;
    }
    for (int32 EntryIndex = 0; EntryIndex < Feed->GetEntries().Num(); ++EntryIndex)
    {
        const auto& Entry = Feed->GetEntries()[EntryIndex];
        const int32 ArrivalIndex = 5 - EntryIndex;
        TestEqual(TEXT("Separate receipts of one ID stay newest first"), Entry.Quantity, ArrivalIndex + 1);
        TestTrue(TEXT("Each row expires three seconds after its own commit"),
            FMath::IsNearlyEqual(Entry.ExpiresAtGameSeconds, ArrivalGameSeconds[ArrivalIndex] + 3.0));
        TestTrue(TEXT("Material uses the short catalog name and icon"),
            Entry.DisplayName.EqualTo(Shard->ShortName) && Entry.Icon == Shard->Icon);
        TestFalse(TEXT("Combat material is not an objective row"), Entry.bObjective);
    }
    Feed->RemoveExpired(3.19);
    TestEqual(TEXT("The second arrival remains visible immediately before its deadline"), Feed->GetEntries().Num(), 5);
    Feed->RemoveExpired(3.2);
    if (!TestEqual(TEXT("At 3.2 only the second arrival expires"), Feed->GetEntries().Num(), 4))
    {
        return false;
    }
    TestEqual(TEXT("Third arrival is now oldest"), Feed->GetEntries().Last().Quantity, 3);
    Feed->RemoveExpired(4.0);
    TestTrue(TEXT("At 4.0 every row has expired"), Feed->GetEntries().IsEmpty());

    const FName RoomId(TEXT("Test.Storage"));
    const FName CacheId(TEXT("Test.Cache"));
    const FName PickupId(TEXT("Test.Shotgun"));
    auto* Cache = NewObject<UGirlSaviorLootCacheDefinition>();
    Cache->DisplayName = FText::FromString(TEXT("Feed test cache"));
    Cache->FixedAwards = {{ShardId, 1}, {CoreId, 2}, {ShardId, 2}};
    FGirlSaviorRunLootInit Init{RunId, TEXT("Test.Feed"), {RoomId}, CombatLootProfile};
    Init.CacheDefinitions.Add(CacheId, Cache);
    Init.WeaponPickupSourceId = PickupId;
    Init.RewardWeaponId = LootFeedShotgunId;

    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    const auto ForwardCommit = [&](const FGirlSaviorLootCommit& Commit)
    {
        Feed->AddCommit(Commit, *MaterialTable, WeaponTable);
    };
    Loot->OnLootCommitted.AddLambda(ForwardCommit);
    FText Error;
    if (!TestTrue(TEXT("Initialize the authoritative loot fixture"), Loot->TryInitializeRun(Init, Error))
        || !TestTrue(TEXT("Open a cache that awards two material kinds"), Loot->TryOpenCache(CacheId, Error))
        || !TestEqual(TEXT("A real batch combines both shard grants into one row"), Feed->GetEntries().Num(), 2))
    {
        AddError(Error.ToString());
        return false;
    }
    const auto& CacheEntries = Feed->GetEntries();
    TestTrue(TEXT("The last applied material appears on top"), CacheEntries[0].DisplayName.EqualTo(Core->ShortName));
    TestEqual(TEXT("The core row shows the delta"), CacheEntries[0].Quantity, 2);
    TestTrue(TEXT("Combining shards preserves their first applied position"), CacheEntries[1].DisplayName.EqualTo(Shard->ShortName));
    TestEqual(TEXT("The shard row shows three from one receipt"), CacheEntries[1].Quantity, 3);
    TestEqual(TEXT("The displayed increase has a plus sign"),
        UGirlSaviorLootFeedWidget::FormatQuantity(CacheEntries[1].Quantity).ToString(), FString(TEXT("+3")));
    TestFalse(TEXT("A repeated cache interaction publishes no new rows"), Loot->TryOpenCache(CacheId, Error));
    TestEqual(TEXT("Feed stays at two rows after repeated interaction"), Feed->GetEntries().Num(), 2);
    Feed->RemoveExpired(3.0);
    TestTrue(TEXT("Same-time cache rows expire together"), Feed->GetEntries().IsEmpty());
    TestEqual(TEXT("Expiry leaves the authoritative shard count intact"), Loot->GetBagState().MaterialCounts.FindRef(ShardId), 3);
    TestEqual(TEXT("Expiry leaves the authoritative core count intact"), Loot->GetBagState().MaterialCounts.FindRef(CoreId), 2);

    FGirlSaviorLootCommit StaleCommit;
    StaleCommit.RunId = RunId;
    StaleCommit.MaterialAwards.Add({CoreId, 2});
    Feed->AddCommit(StaleCommit, *MaterialTable, WeaponTable);
    TestEqual(TEXT("The restore fixture starts with a live HUD row"), Feed->GetEntries().Num(), 1);
    auto* RestoredLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    RestoredLoot->OnLootCommitted.AddLambda(ForwardCommit);
    RestoredLoot->OnRunLootStateReplaced.AddLambda([&]()
    {
        Feed->ResetFeed();
    });
    if (!TestTrue(TEXT("Restore the captured run bag"), RestoredLoot->TryRestoreRunLoot(Init, Loot->CaptureRunLoot(), Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Restore publishes no historical feed entries"), Feed->GetEntries().IsEmpty());
    TestEqual(TEXT("Restore keeps the bag contents"), RestoredLoot->GetBagState().MaterialCounts.FindRef(ShardId), 3);
    if (!TestTrue(TEXT("Collect the first new find after restore"), RestoredLoot->TryCollectWeapon(PickupId, LootFeedShotgunId, Error))
        || !TestEqual(TEXT("Only the new pickup appears"), Feed->GetEntries().Num(), 1))
    {
        AddError(Error.ToString());
        return false;
    }
    const auto& WeaponEntry = Feed->GetEntries()[0];
    TestTrue(TEXT("The pickup resolves its weapon table name and icon"),
        WeaponEntry.DisplayName.EqualTo(Shotgun->DisplayName) && WeaponEntry.Icon == Shotgun->Icon);
    TestEqual(TEXT("A weapon find adds one"), WeaponEntry.Quantity, 1);

    FGirlSaviorLootCommit Objective;
    Objective.RunId = RunId;
    Objective.SourceKind = EGirlSaviorLootSourceKind::Objective;
    Objective.MaterialAwards.Add({CoreId, 1});
    Feed->AddCommit(Objective, *MaterialTable, WeaponTable);
    if (!TestEqual(TEXT("Objective award enters above the pickup"), Feed->GetEntries().Num(), 2))
    {
        return false;
    }
    TestTrue(TEXT("Only the objective row is tagged"), Feed->GetEntries()[0].bObjective && !Feed->GetEntries()[1].bObjective);
    TestEqual(TEXT("Objective rows use the requested label"),
        UGirlSaviorLootFeedWidget::GetObjectiveLabel().ToString(), FString(TEXT("За цель")));
    Feed->ResetFeed();
    TestTrue(TEXT("Run teardown clears all presentation rows"), Feed->GetEntries().IsEmpty());
    TestEqual(TEXT("Presentation teardown leaves the weapon find in the bag"), RestoredLoot->GetBagState().IndividualFinds.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLootFeedAssetsTest, "GirlSavior.Expedition.Loot.FeedAssets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionLootFeedAssetsTest::RunTest(const FString& Parameters)
{
    const auto* WidgetClass = LoadClass<UGirlSaviorLootFeedWidget>(nullptr,
        TEXT("/Game/Blueprints/Combat/UI/WBP_LootFeed.WBP_LootFeed_C"));
    const auto* HudClass = LoadClass<UGirlSaviorCombatVitalsWidget>(nullptr,
        TEXT("/Game/Blueprints/Combat/UI/WBP_CombatHUD.WBP_CombatHUD_C"));
    if (!TestNotNull(TEXT("Authored feed widget derives from the native feed"), WidgetClass)
        || !TestNotNull(TEXT("Authored combat HUD"), HudClass))
    {
        return false;
    }
    const auto* FeedClassProperty = FindFProperty<FClassProperty>(HudClass, TEXT("LootFeedWidgetClass"));
    return TestTrue(TEXT("The authored combat HUD uses the feed Blueprint class"),
        FeedClassProperty && FeedClassProperty->GetObjectPropertyValue_InContainer(HudClass->GetDefaultObject()) == WidgetClass);
}

#endif
