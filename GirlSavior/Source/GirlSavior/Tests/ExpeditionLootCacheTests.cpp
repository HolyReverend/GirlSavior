#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"
#include "Tests/ExpeditionLootTestSaveGame.h"

namespace
{
const FName CacheRoomId(TEXT("Test.Vault"));
const FName FinalCacheId(TEXT("Test.FinalCache"));
const FName AdditionalCacheId(TEXT("Test.AdditionalCache"));
const FName ShotgunPickupId(TEXT("Test.ShotgunPickup"));
const FName ShotgunId(TEXT("Shotgun"));
const FName RifleId(TEXT("AssaultRifle"));
const FName OrdinaryMaterialId(TEXT("TestShard"));
const FName FirstUniqueMaterialId(TEXT("TestUniqueFirst"));
const FName SecondUniqueMaterialId(TEXT("TestUniqueSecond"));

FGirlSaviorRunLootInit MakeCacheLootRun()
{
    auto* Profile = NewObject<UGirlSaviorCombatLootProfile>();
    auto* Table = NewObject<UDataTable>(Profile);
    Table->RowStruct = FGirlSaviorMaterialRow::StaticStruct();
    FGirlSaviorMaterialRow Row;
    Row.DisplayName = Row.ShortName = Row.Description = FText::FromString(TEXT("Test cache material"));
    Row.Icon = NewObject<UTexture2D>(Table);
    Row.Group = EGirlSaviorMaterialGroup::Weapon;
    Row.Tier = EGirlSaviorMaterialTier::Ordinary;
    Row.DisplayOrder = 10;
    Table->AddRow(OrdinaryMaterialId, Row);
    Row.Tier = EGirlSaviorMaterialTier::Unique;
    Row.DisplayOrder = 20;
    Table->AddRow(FirstUniqueMaterialId, Row);
    Row.DisplayOrder = 30;
    Table->AddRow(SecondUniqueMaterialId, Row);

    Profile->MaterialTable = Table;
    Profile->OrdinaryMaterialId = OrdinaryMaterialId;
    Profile->OrdinaryUnitsPerRoom = 3;
    Profile->CountingMode = EGirlSaviorCombatLootCountingMode::TotalKills;
    Profile->TotalKillsPerAward = 2;

    FGirlSaviorRunLootInit Init;
    Init.RunId = FGuid::NewGuid();
    Init.MissionId = TEXT("Test.CacheAndFind");
    Init.RoomIds.Add(CacheRoomId);
    Init.CombatLootProfile = Profile;
    Init.WeaponPickupSourceId = ShotgunPickupId;
    Init.RewardWeaponId = ShotgunId;
    return Init;
}

UGirlSaviorLootCacheDefinition* MakeCacheDefinition()
{
    auto* Definition = NewObject<UGirlSaviorLootCacheDefinition>();
    Definition->DisplayName = FText::FromString(TEXT("Test cache"));
    return Definition;
}

const UGirlSaviorExpeditionLootTestSaveGame* RoundTripLoot(const FGirlSaviorRunLootSnapshot& Snapshot)
{
    auto* Fixture = NewObject<UGirlSaviorExpeditionLootTestSaveGame>();
    Fixture->Loot = Snapshot;
    TArray<uint8> Bytes;
    return UGameplayStatics::SaveGameToMemory(Fixture, Bytes)
        ? Cast<UGirlSaviorExpeditionLootTestSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes)) : nullptr;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorLootCacheAndFindTest, "GirlSavior.Expedition.Loot.CacheAndFind",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorLootCacheAndFindTest::RunTest(const FString& Parameters)
{
    FGirlSaviorRunLootInit Init = MakeCacheLootRun();
    auto* Cache = MakeCacheDefinition();
    Cache->RandomMaterialPool = {FirstUniqueMaterialId, SecondUniqueMaterialId};
    Init.CacheDefinitions.Add(FinalCacheId, Cache);

    FText Error;
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FRandomStream Random(5150);
    if (!TestTrue(TEXT("Initialize a run with a random cache and an authored pickup"), Loot->TryInitializeRun(Init, Error, &Random)))
    {
        AddError(Error.ToString());
        return false;
    }
    const FGirlSaviorRunLootSnapshot Closed = Loot->CaptureRunLoot();
    const auto* ClosedCache = Closed.Caches.Find(FinalCacheId);
    if (!TestNotNull(TEXT("Cache was resolved at admission"), ClosedCache)
        || !TestEqual(TEXT("Cache resolved one material entry"), ClosedCache->ResolvedAwards.Num(), 1))
    {
        return false;
    }
    const FName ChosenId = ClosedCache->ResolvedAwards[0].MaterialId;
    TestTrue(TEXT("Resolved material belongs to the authored unique pool"), Cache->RandomMaterialPool.Contains(ChosenId));
    TestEqual(TEXT("A random cache resolves one unit"), ClosedCache->ResolvedAwards[0].Count, 1);
    TestFalse(TEXT("Admission keeps the cache closed"), Loot->IsCacheOpened(FinalCacheId));
    TestTrue(TEXT("Admission does not grant the resolved material"), Loot->GetBagState().MaterialCounts.IsEmpty());

    auto* SameSeedLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FRandomStream SameSeed(5150);
    if (TestTrue(TEXT("Initialize with the same deterministic stream"), SameSeedLoot->TryInitializeRun(Init, Error, &SameSeed)))
    {
        const auto SameSeedState = SameSeedLoot->CaptureRunLoot();
        const auto* SameSeedCache = SameSeedState.Caches.Find(FinalCacheId);
        if (TestTrue(TEXT("Same seed has one resolved result"), SameSeedCache && SameSeedCache->ResolvedAwards.Num() == 1))
        {
            TestEqual(TEXT("Same seed selects the same material"), SameSeedCache->ResolvedAwards[0].MaterialId, ChosenId);
        }
    }

    TArray<FGirlSaviorLootCommit> Commits;
    Loot->OnLootCommitted.AddLambda([&Commits](const FGirlSaviorLootCommit& Commit) { Commits.Add(Commit); });
    TestFalse(TEXT("Reject an unknown cache id"), Loot->TryOpenCache(AdditionalCacheId, Error));
    TestFalse(TEXT("Reject an unknown pickup id"), Loot->TryCollectWeapon(FinalCacheId, ShotgunId, Error));
    TestFalse(TEXT("Reject the wrong weapon from the trusted pickup"), Loot->TryCollectWeapon(ShotgunPickupId, RifleId, Error));
    TestTrue(TEXT("The cache grants its selected material"), Loot->TryOpenCache(FinalCacheId, Error));
    TestTrue(TEXT("The cache is marked opened"), Loot->IsCacheOpened(FinalCacheId));
    TestFalse(TEXT("An opened cache cannot grant again"), Loot->TryOpenCache(FinalCacheId, Error));
    TestTrue(TEXT("The weapon enters as an individual find"), Loot->TryCollectWeapon(ShotgunPickupId, ShotgunId, Error));
    TestFalse(TEXT("A pickup source cannot award a second time"), Loot->TryCollectWeapon(ShotgunPickupId, ShotgunId, Error));
    TestEqual(TEXT("Pending weapon comes from the bag"), Loot->GetCollectedWeaponId(ShotgunPickupId), ShotgunId);
    const FGirlSaviorRunLootSnapshot Opened = Loot->CaptureRunLoot();
    TestEqual(TEXT("Only one unit reached the material stack"), Opened.Bag.MaterialCounts.FindRef(ChosenId), 1);
    TestEqual(TEXT("Only the cache contributes a material stack"), Opened.Bag.MaterialCounts.Num(), 1);
    if (!TestEqual(TEXT("The bag has one unique find"), Opened.Bag.IndividualFinds.Num(), 1)
        || !TestEqual(TEXT("Only newly granted sources published events"), Commits.Num(), 2))
    {
        return false;
    }
    const auto& Find = Opened.Bag.IndividualFinds[0];
    TestTrue(TEXT("A collection allocates a valid instance ID"), Find.FindInstanceId.IsValid());
    TestEqual(TEXT("The individual find is a weapon"), Find.FindKind, EGirlSaviorRunFindKind::Weapon);
    TestEqual(TEXT("The individual find keeps the authored source"), Find.SourceId, ShotgunPickupId);
    TestEqual(TEXT("The individual find keeps the trusted weapon id"), Find.DefinitionId, ShotgunId);
    TestEqual(TEXT("The cache publishes a cache commit"), Commits[0].SourceKind, EGirlSaviorLootSourceKind::Cache);
    TestEqual(TEXT("The cache commit belongs to the admitted run"), Commits[0].RunId, Init.RunId);
    TestEqual(TEXT("The pickup publishes a pickup commit"), Commits[1].SourceKind, EGirlSaviorLootSourceKind::Pickup);
    if (TestEqual(TEXT("The pickup commit carries one find"), Commits[1].IndividualFinds.Num(), 1))
    {
        TestEqual(TEXT("The pickup commit carries the committed instance id"),
            Commits[1].IndividualFinds[0].FindInstanceId, Find.FindInstanceId);
    }

    const auto* ClosedSave = RoundTripLoot(Closed);
    const auto* OpenedSave = RoundTripLoot(Opened);
    if (!TestNotNull(TEXT("Closed cache round-trips through SaveGame"), ClosedSave)
        || !TestNotNull(TEXT("Opened cache and weapon round-trip through SaveGame"), OpenedSave))
    {
        return false;
    }
    const auto CheckRestored = [&](const UGirlSaviorExpeditionLootTestSaveGame& Save, bool bAlreadyOpened)
    {
        auto* Restored = NewObject<UGirlSaviorExpeditionLootComponent>();
        int32 RestoredCommits = 0;
        Restored->OnLootCommitted.AddLambda([&RestoredCommits](const FGirlSaviorLootCommit&) { ++RestoredCommits; });
        if (!TestTrue(TEXT("Restore saved cache values"), Restored->TryRestoreRunLoot(Init, Save.Loot, Error)))
        {
            AddError(Error.ToString());
            return;
        }
        TestEqual(TEXT("Restore retains cache opened state"), Restored->IsCacheOpened(FinalCacheId), bAlreadyOpened);
        TestEqual(TEXT("Restore publishes no historical events"), RestoredCommits, 0);
        TestEqual(TEXT("Only a restored closed cache opens"), Restored->TryOpenCache(FinalCacheId, Error), !bAlreadyOpened);
        TestEqual(TEXT("The saved material is still the only award"), Restored->GetBagState().MaterialCounts.FindRef(ChosenId), 1);
        TestEqual(TEXT("Only the new opening emits an award"), RestoredCommits, bAlreadyOpened ? 0 : 1);
        if (bAlreadyOpened && TestEqual(TEXT("Restore retains the unique find"), Restored->GetBagState().IndividualFinds.Num(), 1))
        {
            TestEqual(TEXT("Restore retains the original find instance id"),
                Restored->GetBagState().IndividualFinds[0].FindInstanceId, Find.FindInstanceId);
            TestFalse(TEXT("Restored weapon cannot be collected again"), Restored->TryCollectWeapon(ShotgunPickupId, ShotgunId, Error));
        }
    };
    CheckRestored(*ClosedSave, false);
    CheckRestored(*OpenedSave, true);

    auto* ExpandedDefinition = DuplicateObject(Cache, GetTransientPackage());
    ExpandedDefinition->SupplementalAwards = {{OrdinaryMaterialId, 4}};
    auto ExpandedInit = Init;
    ExpandedInit.CacheDefinitions[FinalCacheId] = ExpandedDefinition;
    auto* LegacyLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestTrue(TEXT("A checkpoint with the earlier chest composition still restores"),
        LegacyLoot->TryRestoreRunLoot(ExpandedInit, Closed, Error));
    TestTrue(TEXT("A restored chest keeps its original award when opened"), LegacyLoot->TryOpenCache(FinalCacheId, Error));
    TestFalse(TEXT("Resume never adds a new bonus to an old draw"),
        LegacyLoot->GetBagState().MaterialCounts.Contains(OrdinaryMaterialId));
    auto* ExpandedLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FRandomStream ExpandedRandom(5150);
    if (TestTrue(TEXT("New runs use the supplemental awards"), ExpandedLoot->TryInitializeRun(ExpandedInit, Error, &ExpandedRandom)))
    {
        TestTrue(TEXT("Open the expanded chest"), ExpandedLoot->TryOpenCache(FinalCacheId, Error));
        TestEqual(TEXT("New chest gives its support material"), ExpandedLoot->GetBagState().MaterialCounts.FindRef(OrdinaryMaterialId), 4);
        TestEqual(TEXT("New chest still gives the original random draw"), ExpandedLoot->GetBagState().MaterialCounts.FindRef(ChosenId), 1);
    }

    auto* Rejected = NewObject<UGirlSaviorExpeditionLootComponent>();
    auto Invalid = Opened;
    Invalid.Caches.Remove(FinalCacheId);
    TestFalse(TEXT("Reject a missing authored cache"), Rejected->TryRestoreRunLoot(Init, Invalid, Error));
    Invalid = Opened;
    Invalid.Caches.Add(AdditionalCacheId, *ClosedCache);
    TestFalse(TEXT("Reject an unexpected saved cache"), Rejected->TryRestoreRunLoot(Init, Invalid, Error));
    Invalid = Opened;
    Invalid.Caches.FindChecked(FinalCacheId).ResolvedAwards[0].MaterialId = OrdinaryMaterialId;
    TestFalse(TEXT("Reject a saved cache reward outside its authored pool"), Rejected->TryRestoreRunLoot(Init, Invalid, Error));
    Invalid = Opened;
    Invalid.Bag.IndividualFinds[0].DefinitionId = RifleId;
    TestFalse(TEXT("Reject a different weapon restored at the shotgun source"), Rejected->TryRestoreRunLoot(Init, Invalid, Error));
    Invalid = Opened;
    Invalid.Bag.IndividualFinds.Add(Find);
    TestFalse(TEXT("Reject duplicate restored source and instance identities"), Rejected->TryRestoreRunLoot(Init, Invalid, Error));
    TestTrue(TEXT("Rejected snapshots leave the owner available for a valid restore"), Rejected->TryRestoreRunLoot(Init, Opened, Error));

    auto GatedInit = Init;
    GatedInit.WeaponGatedCacheIds.Add(FinalCacheId);
    Invalid = Opened;
    Invalid.Bag.IndividualFinds.Reset();
    auto* Gated = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestFalse(TEXT("An opened weapon-gated cache must restore with its weapon find"),
        Gated->TryRestoreRunLoot(GatedInit, Invalid, Error));
    TestTrue(TEXT("Restore the genuinely closed weapon-gated cache"), Gated->TryRestoreRunLoot(GatedInit, Closed, Error));
    TestFalse(TEXT("A weapon-gated cache rejects opening before the weapon pickup"), Gated->TryOpenCache(FinalCacheId, Error));
    TestTrue(TEXT("Collect the trusted weapon in the gated run"), Gated->TryCollectWeapon(ShotgunPickupId, ShotgunId, Error));
    TestTrue(TEXT("The weapon unlocks the gated cache"), Gated->TryOpenCache(FinalCacheId, Error));

    FGirlSaviorRunLootInit ConflictingSources = Init;
    ConflictingSources.WeaponPickupSourceId = FinalCacheId;
    auto* InvalidRun = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestFalse(TEXT("Cache and pickup cannot share a source id"), InvalidRun->TryInitializeRun(ConflictingSources, Error));
    Cache->RandomMaterialPool.Add(FirstUniqueMaterialId);
    TestFalse(TEXT("Duplicate random pool ids are rejected"), InvalidRun->TryInitializeRun(Init, Error));
    Cache->RandomMaterialPool = {OrdinaryMaterialId};
    TestFalse(TEXT("Random pool rejects an ordinary material"), InvalidRun->TryInitializeRun(Init, Error));
    Cache->RandomMaterialPool.Reset();
    TestFalse(TEXT("An empty cache definition is rejected"), InvalidRun->TryInitializeRun(Init, Error));
    Cache->FixedAwards = {{FirstUniqueMaterialId, 0}};
    TestFalse(TEXT("A nonpositive fixed award is rejected"), InvalidRun->TryInitializeRun(Init, Error));
    Cache->FixedAwards = {{TEXT("UnregisteredMaterial"), 1}};
    TestFalse(TEXT("An unknown fixed material is rejected"), InvalidRun->TryInitializeRun(Init, Error));
    Cache->FixedAwards = {{FirstUniqueMaterialId, MAX_int32}, {FirstUniqueMaterialId, 1}};
    TestFalse(TEXT("An overflowing definition is rejected before admission"), InvalidRun->TryInitializeRun(Init, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorLootCacheBatchTest, "GirlSavior.Expedition.Loot.CacheBatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorLootCacheBatchTest::RunTest(const FString& Parameters)
{
    FGirlSaviorRunLootInit Init = MakeCacheLootRun();
    auto* FinalCache = MakeCacheDefinition();
    FinalCache->FixedAwards = {{FirstUniqueMaterialId, MAX_int32 - 1}, {SecondUniqueMaterialId, 3}, {FirstUniqueMaterialId, 1}};
    auto* AdditionalCache = MakeCacheDefinition();
    AdditionalCache->FixedAwards = {{OrdinaryMaterialId, 1}, {FirstUniqueMaterialId, 1}};
    Init.CacheDefinitions = {{FinalCacheId, FinalCache}, {AdditionalCacheId, AdditionalCache}};
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;
    if (!TestTrue(TEXT("Each valid cache batch admits independently"), Loot->TryInitializeRun(Init, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TArray<FGirlSaviorLootCommit> Commits;
    Loot->OnLootCommitted.AddLambda([&Commits](const FGirlSaviorLootCommit& Commit) { Commits.Add(Commit); });
    TestTrue(TEXT("Open the cache with duplicate fixed entries"), Loot->TryOpenCache(FinalCacheId, Error));
    if (TestEqual(TEXT("One cache produces one commit"), Commits.Num(), 1)
        && TestEqual(TEXT("Duplicate entries normalize into one material"), Commits[0].MaterialAwards.Num(), 2))
    {
        TestEqual(TEXT("Normalized batch retains first occurrence order"), Commits[0].MaterialAwards[0].MaterialId, FirstUniqueMaterialId);
        TestEqual(TEXT("Normalized batch combines quantities"), Commits[0].MaterialAwards[0].Count, MAX_int32);
        TestEqual(TEXT("Normalized batch retains the second id"), Commits[0].MaterialAwards[1].MaterialId, SecondUniqueMaterialId);
    }
    TestFalse(TEXT("An opening that would overflow the bag is rejected"), Loot->TryOpenCache(AdditionalCacheId, Error));
    TestFalse(TEXT("A rejected opening leaves the cache closed"), Loot->IsCacheOpened(AdditionalCacheId));
    TestFalse(TEXT("Earlier entries in a rejected batch leave no partial award"),
        Loot->GetBagState().MaterialCounts.Contains(OrdinaryMaterialId));
    TestEqual(TEXT("An overflowing opening leaves prior counts intact"), Loot->GetBagState().MaterialCounts.FindRef(FirstUniqueMaterialId), MAX_int32);
    TestEqual(TEXT("An overflowing opening publishes no additional commit"), Commits.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAuthoredLootCacheTest, "GirlSavior.Expedition.Loot.AuthoredCache",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorAuthoredLootCacheTest::RunTest(const FString& Parameters)
{
    const auto* FinalCache = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_Final.DA_LootCache_Final"));
    const auto* Profile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    if (!TestNotNull(TEXT("The final cache has an authored asset"), FinalCache)
        || !TestNotNull(TEXT("The Supply Vault loot profile is available"), Profile))
    {
        return false;
    }
    const TArray<FName> ExpectedPool = {
        TEXT("WatchmanFiringPin"), TEXT("ThunderIronBolt"), TEXT("RunicBurstRegulator"),
        TEXT("StormVein"), TEXT("SparkAmber"), TEXT("TargetingRune"),
        TEXT("RunicFlywheel"), TEXT("WardWax"), TEXT("BarrierBronzePlate")
    };
    TestTrue(TEXT("The final cache has a display name"), !FinalCache->DisplayName.IsEmpty());
    TestTrue(TEXT("The final cache grants only the selected unique reward"), FinalCache->FixedAwards.IsEmpty());
    TestEqual(TEXT("The final cache has nine pool entries"), FinalCache->RandomMaterialPool.Num(), ExpectedPool.Num());
    for (const FName MaterialId : ExpectedPool)
    {
        TestTrue(*FString::Printf(TEXT("The final cache pool contains %s"), *MaterialId.ToString()),
            FinalCache->RandomMaterialPool.Contains(MaterialId));
    }

    FGirlSaviorRunLootInit Init = MakeCacheLootRun();
    Init.CombatLootProfile = Profile;
    Init.CacheDefinitions.Add(FinalCacheId, FinalCache);
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;
    if (!TestTrue(TEXT("The final cache validates against the weapon profile catalog"), Loot->TryInitializeRun(Init, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("The authored cache opens"), Loot->TryOpenCache(FinalCacheId, Error));
    const auto& Counts = Loot->GetBagState().MaterialCounts;
    TestEqual(TEXT("One material was granted"), Counts.Num(), 1);
    for (const auto& Award : Counts)
    {
        TestTrue(TEXT("The granted material is in the authored pool"), ExpectedPool.Contains(Award.Key));
        TestEqual(TEXT("The authored cache grants one unit"), Award.Value, 1);
    }
    return true;
}

#endif
