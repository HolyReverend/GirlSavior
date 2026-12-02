#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Expeditions/Loot/GirlSaviorExpeditionBagProjection.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Tests/ExpeditionLootTestSaveGame.h"

namespace
{
using ERole = EGirlSaviorEnemyRole;
using ECountingMode = EGirlSaviorCombatLootCountingMode;

const FName FirstRoomId(TEXT("Test.Entry"));
const FName SecondRoomId(TEXT("Test.Hall"));
const FName MaterialId(TEXT("TestMaterial"));

UGirlSaviorCombatLootProfile* MakeLootProfile(ECountingMode CountingMode = ECountingMode::PerRole,
    int32 ShooterCadence = 1, int32 ChargerCadence = 2)
{
    auto* Profile = NewObject<UGirlSaviorCombatLootProfile>();
    auto* Table = NewObject<UDataTable>(Profile);
    Table->RowStruct = FGirlSaviorMaterialRow::StaticStruct();
    FGirlSaviorMaterialRow Row;
    Row.DisplayName = FText::FromString(TEXT("Test material"));
    Row.ShortName = Row.DisplayName;
    Row.Description = FText::FromString(TEXT("Used for automated loot checks."));
    Row.Icon = NewObject<UTexture2D>(Table);
    Row.Group = EGirlSaviorMaterialGroup::Weapon;
    Row.Tier = EGirlSaviorMaterialTier::Ordinary;
    Row.DisplayOrder = 10;
    Table->AddRow(MaterialId, Row);

    Profile->MaterialTable = Table;
    Profile->OrdinaryMaterialId = MaterialId;
    Profile->OrdinaryUnitsPerRoom = 3;
    Profile->CountingMode = CountingMode;
    Profile->TotalKillsPerAward = 2;
    if (CountingMode == ECountingMode::PerRole)
    {
        Profile->KillsPerAwardByRole = {
            {ERole::Pursuer, 2}, {ERole::Shooter, ShooterCadence}, {ERole::Charger, ChargerCadence}
        };
    }
    return Profile;
}

FGirlSaviorRunLootInit MakeLootInit(const UGirlSaviorCombatLootProfile& Profile)
{
    FGirlSaviorRunLootInit Init;
    Init.RunId = FGuid::NewGuid();
    Init.MissionId = TEXT("Test.Loot");
    Init.RoomIds = {FirstRoomId, SecondRoomId};
    Init.CombatLootProfile = &Profile;
    return Init;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHuntLootTest, "GirlSavior.EliteHunt.Loot.AtomicAwards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHuntLootTest::RunTest(const FString& Parameters)
{
    using EResult = EGirlSaviorHuntAwardResult;
    const FName TargetId(TEXT("Hunt.Test.Target"));
    const FName CacheId(TEXT("Hunt.Test.FinalCache"));
    auto Init = MakeLootInit(*MakeLootProfile());
    Init.HuntTargetInstanceId = TargetId;
    Init.HuntEliteAwards = {{MaterialId, 2}};
    Init.HuntObjectiveAwards = {{MaterialId, 2}};
    auto* Cache = NewObject<UGirlSaviorLootCacheDefinition>();
    Cache->DisplayName = FText::FromString(TEXT("Hunt test cache"));
    Cache->FixedAwards = {{MaterialId, 1}};
    Init.CacheDefinitions.Add(CacheId, Cache);
    Init.HuntGatedCacheIds.Add(CacheId);

    FText Error;
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    auto InvalidInit = Init;
    InvalidInit.HuntObjectiveAwards[0].Count = MAX_int32;
    TestFalse(TEXT("Each award fits on its own but their sum does not"), Loot->TryInitializeRun(InvalidInit, Error));
    if (!TestTrue(TEXT("Initialize the Hunt loot"), Loot->TryInitializeRun(Init, Error)))
    {
        AddError(Error.ToString());
        return false;
    }

    TArray<EGirlSaviorLootSourceKind> PublishedSources;
    const FDelegateHandle Feed = Loot->OnLootCommitted.AddLambda([this, &PublishedSources, Loot](const FGirlSaviorLootCommit& Commit)
    {
        PublishedSources.Add(Commit.SourceKind);
        TestTrue(TEXT("The complete stack is visible before a reward event"),
            Loot->GetBagState().MaterialCounts.FindRef(MaterialId) >= 4);
    });
    TestFalse(TEXT("A gated cache rejects access before both awards"), Loot->TryOpenCache(CacheId, Error));
    FGirlSaviorHuntLootCommits Commits;
    TestEqual(TEXT("An unrelated actor stable ID is rejected"),
        Loot->TryCommitHuntAwards(Init.RunId, TEXT("Hunt.Test.Unmarked"), Commits), EResult::Rejected);
    TestEqual(TEXT("A different run ID is rejected"),
        Loot->TryCommitHuntAwards(FGuid::NewGuid(), TargetId, Commits), EResult::Rejected);
    TestTrue(TEXT("Rejected awards leave the bag empty"), Loot->GetBagState().MaterialCounts.IsEmpty());
    TestEqual(TEXT("The target credits both awards in one commit"),
        Loot->TryCommitHuntAwards(Init.RunId, TargetId, Commits), EResult::Applied);
    TestEqual(TEXT("Two same-material awards form one four-unit stack"), Loot->GetBagState().MaterialCounts.FindRef(MaterialId), 4);
    TestTrue(TEXT("Elite credit leaves ordinary cadence intact"), Loot->CaptureRunLoot().CombatByRoom.IsEmpty());
    TestTrue(TEXT("The encounter controls when the notifications publish"), PublishedSources.IsEmpty());
    Loot->PublishHuntAwards(Commits);
    TestTrue(TEXT("The feed retains distinct combat and objective sources"),
        PublishedSources == TArray<EGirlSaviorLootSourceKind>{EGirlSaviorLootSourceKind::Combat, EGirlSaviorLootSourceKind::Objective});
    TestEqual(TEXT("Repeating the exact credit is idempotent"),
        Loot->TryCommitHuntAwards(Init.RunId, TargetId, Commits), EResult::AlreadyApplied);
    Loot->PublishHuntAwards(Commits);
    TestEqual(TEXT("A repeat provides no feed entries"), PublishedSources.Num(), 2);
    TestTrue(TEXT("Committed objective unlocks the gated cache"), Loot->TryOpenCache(CacheId, Error));
    TestFalse(TEXT("The cache can only be opened once"), Loot->TryOpenCache(CacheId, Error));
    Loot->OnLootCommitted.Remove(Feed);

    const auto Snapshot = Loot->CaptureRunLoot();
    auto HalfApplied = Snapshot;
    HalfApplied.AppliedHuntObjectiveId = NAME_None;
    auto* Restored = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestFalse(TEXT("A half-present Hunt ledger cannot be restored"), Restored->TryRestoreRunLoot(Init, HalfApplied, Error));
    auto WrongAggregate = Snapshot;
    WrongAggregate.Bag.MaterialCounts[MaterialId] = 4;
    TestFalse(TEXT("Snapshot cannot omit one of its credits"), Restored->TryRestoreRunLoot(Init, WrongAggregate, Error));
    TestTrue(TEXT("Snapshot reconstructs both keys and the opened cache"), Restored->TryRestoreRunLoot(Init, Snapshot, Error));
    TestEqual(TEXT("Restored ledger does not issue the award again"),
        Restored->TryCommitHuntAwards(Init.RunId, TargetId, Commits), EResult::AlreadyApplied);

    Loot->ResetRun();
    if (TestTrue(TEXT("Initialize a clean run for capacity checks"), Loot->TryInitializeRun(Init, Error)))
    {
        TestFalse(TEXT("A credit cannot spend space reserved for the Hunt"),
            Loot->TryGrantFeedFixtureMaterials({{MaterialId, MAX_int32 - 3}}));
        TestTrue(TEXT("Other sources may use the unreserved space"),
            Loot->TryGrantFeedFixtureMaterials({{MaterialId, MAX_int32 - 4}}));
        TestEqual(TEXT("Both Hunt credits still fit"),
            Loot->TryCommitHuntAwards(Init.RunId, TargetId, Commits), EResult::Applied);
        TestEqual(TEXT("Capacity is reached without overflow"), Loot->GetBagState().MaterialCounts.FindRef(MaterialId), MAX_int32);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCombatLootCadenceTest, "GirlSavior.Expedition.Loot.CombatCadence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCombatLootCadenceTest::RunTest(const FString& Parameters)
{
    const auto CheckCadence = [this](const TCHAR* ProfileName, const UGirlSaviorCombatLootProfile& Profile,
        const TArray<ERole>& KillSequence, const TArray<int32>& ExpectedCounts)
    {
        const FGirlSaviorRunLootInit Init = MakeLootInit(Profile);
        auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
        FText Error;
        if (!TestTrue(ProfileName, Loot->TryInitializeRun(Init, Error)))
        {
            AddError(Error.ToString());
            return;
        }

        int32 AwardEvents = 0;
        Loot->OnLootCommitted.AddLambda([this, &AwardEvents, &Init, Loot](const FGirlSaviorLootCommit& Commit)
        {
            ++AwardEvents;
            TestEqual(TEXT("Award event identifies its run"), Commit.RunId, Init.RunId);
            TestEqual(TEXT("Award event identifies combat"), Commit.SourceKind, EGirlSaviorLootSourceKind::Combat);
            TestEqual(TEXT("One event entry per awarded kill"), Commit.MaterialAwards.Num(), 1);
            if (Commit.MaterialAwards.IsValidIndex(0))
            {
                TestEqual(TEXT("Event identifies the awarded material"), Commit.MaterialAwards[0].MaterialId, MaterialId);
                TestEqual(TEXT("A kill awards one unit"), Commit.MaterialAwards[0].Count, 1);
            }
            TestEqual(TEXT("Listeners see the committed bag"), Loot->GetBagState().MaterialCounts.FindRef(MaterialId), AwardEvents);
        });

        for (int32 KillIndex = 0; KillIndex < KillSequence.Num(); ++KillIndex)
        {
            const FString Label = FString::Printf(TEXT("%s kill %d"), ProfileName, KillIndex + 1);
            TestTrue(*Label, Loot->RecordCreditedOrdinaryKill(FirstRoomId, KillSequence[KillIndex]));
            TestEqual(*Label, Loot->GetBagState().MaterialCounts.FindRef(MaterialId), ExpectedCounts[KillIndex]);
            TestEqual(*Label, AwardEvents, ExpectedCounts[KillIndex]);
        }

        const FGirlSaviorRoomLootState Room = Loot->CaptureRunLoot().CombatByRoom.FindRef(FirstRoomId);
        TestEqual(TEXT("Credit continues after the room stops paying"), Room.CreditedOrdinaryKills, KillSequence.Num());
        TestEqual(TEXT("First room spends only its own cap"), Room.OrdinaryUnitsAwarded, 3);
        TestFalse(TEXT("Duplicate initialization is rejected"), Loot->TryInitializeRun(Init, Error));
        TestEqual(TEXT("Duplicate initialization keeps the bag"), Loot->GetBagState().MaterialCounts.FindRef(MaterialId), 3);
        TestFalse(TEXT("Unknown room is rejected"), Loot->RecordCreditedOrdinaryKill(TEXT("Test.Unknown"), ERole::Shooter));
        TestFalse(TEXT("Unknown role is rejected"), Loot->RecordCreditedOrdinaryKill(FirstRoomId, static_cast<ERole>(255)));
        TestEqual(TEXT("Rejected kills publish no loot"), AwardEvents, 3);
        TestTrue(TEXT("First valid kill in another room"), Loot->RecordCreditedOrdinaryKill(SecondRoomId, ERole::Pursuer));
        TestTrue(TEXT("Second valid kill in another room"), Loot->RecordCreditedOrdinaryKill(SecondRoomId, ERole::Pursuer));
        const FGirlSaviorRunLootSnapshot Snapshot = Loot->CaptureRunLoot();
        TestEqual(TEXT("New room has an independent cap"), Snapshot.CombatByRoom.FindRef(SecondRoomId).OrdinaryUnitsAwarded, 1);
        TestEqual(TEXT("Loot from both rooms sums in one bag"), Snapshot.Bag.MaterialCounts.FindRef(MaterialId), 4);
    };

    CheckCadence(TEXT("Training"), *MakeLootProfile(ECountingMode::TotalKills),
        {ERole::Pursuer, ERole::Shooter, ERole::Charger, ERole::Pursuer, ERole::Shooter, ERole::Charger,
            ERole::Pursuer, ERole::Shooter},
        {0, 1, 1, 2, 2, 3, 3, 3});
    CheckCadence(TEXT("Weapon"), *MakeLootProfile(),
        {ERole::Pursuer, ERole::Shooter, ERole::Pursuer, ERole::Charger, ERole::Charger, ERole::Shooter},
        {0, 1, 2, 2, 3, 3});
    CheckCadence(TEXT("Support"), *MakeLootProfile(ECountingMode::PerRole, 2, 1),
        {ERole::Charger, ERole::Shooter, ERole::Pursuer, ERole::Shooter, ERole::Pursuer, ERole::Charger},
        {1, 1, 1, 2, 3, 3});

    auto* EditableProfile = MakeLootProfile();
    const FGirlSaviorRunLootInit Init = MakeLootInit(*EditableProfile);
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;
    if (TestTrue(TEXT("Editor profile can initialize the run"), Loot->TryInitializeRun(Init, Error)))
    {
        EditableProfile->KillsPerAwardByRole[ERole::Shooter] = 0;
        EditableProfile->OrdinaryMaterialId = TEXT("AChangedMaterialId");
        TestTrue(TEXT("Run still uses the cadence admitted before the edit"),
            Loot->RecordCreditedOrdinaryKill(FirstRoomId, ERole::Shooter));
        TestEqual(TEXT("Run still awards the material admitted before the edit"),
            Loot->GetBagState().MaterialCounts.FindRef(MaterialId), 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCombatLootCatalogTest, "GirlSavior.Expedition.Loot.Catalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCombatLootCatalogTest::RunTest(const FString& Parameters)
{
    const auto* Table = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/DT_UpgradeMaterials.DT_UpgradeMaterials"));
    if (!TestNotNull(TEXT("Upgrade material table is authored"), Table))
    {
        return false;
    }
    const TArray<FName> OrderedIds = {
        TEXT("PracticeStone"), TEXT("EmberCrystal"), TEXT("TwilightAlloyShard"), TEXT("HardenedCore"),
        TEXT("EchoThread"), TEXT("ResonancePrism"), TEXT("WatchmanFiringPin"), TEXT("ThunderIronBolt"),
        TEXT("RunicBurstRegulator"), TEXT("StormVein"), TEXT("SparkAmber"), TEXT("TargetingRune"),
        TEXT("RunicFlywheel"), TEXT("WardWax"), TEXT("BarrierBronzePlate")
    };
    TestEqual(TEXT("Catalog contains the source definitions and both construction materials"),
        Table->GetRowNames().Num(), OrderedIds.Num() + 2);
    for (int32 Index = 0; Index < OrderedIds.Num(); ++Index)
    {
        const FName RowId = OrderedIds[Index];
        const auto* Row = Table->FindRow<FGirlSaviorMaterialRow>(RowId, TEXT("Loot catalog automation"), false);
        const FString Label = RowId.ToString();
        if (!TestNotNull(*Label, Row))
        {
            continue;
        }
        TestEqual(*Label, Row->DisplayOrder, (Index + 1) * 10);
        TestTrue(*Label, !Row->DisplayName.IsEmpty() && !Row->ShortName.IsEmpty() && !Row->Description.IsEmpty());
        if (TestNotNull(*Label, Row->Icon.Get()))
        {
            TestEqual(*Label, Row->Icon->GetName(), FString(TEXT("T_UI_Upgrade_")) + Label);
            TestEqual(*Label, Row->Icon->Source.GetSizeX(), int64{256});
            TestEqual(*Label, Row->Icon->Source.GetSizeY(), int64{256});
            TestTrue(*Label, Row->Icon->SRGB && Row->Icon->CompressionSettings == TC_EditorIcon
                && Row->Icon->LODGroup == TEXTUREGROUP_UI && Row->Icon->MipGenSettings == TMGS_NoMipmaps);
        }
    }

    const auto CheckConstructionRow = [this, Table](FName Id, EGirlSaviorMaterialTier Tier, int32 DisplayOrder)
    {
        const auto* Row = Table->FindRow<FGirlSaviorMaterialRow>(Id, TEXT("Loot catalog automation"), false);
        const FString Label = Id.ToString();
        if (TestNotNull(*Label, Row))
        {
            TestEqual(*Label, Row->Group, EGirlSaviorMaterialGroup::Construction);
            TestEqual(*Label, Row->Tier, Tier);
            TestEqual(*Label, Row->DisplayOrder, DisplayOrder);
            TestNotNull(*Label, Row->Icon.Get());
        }
    };
    CheckConstructionRow(TEXT("BuildingMaterials"), EGirlSaviorMaterialTier::Ordinary, 160);
    CheckConstructionRow(TEXT("MountingAssembly"), EGirlSaviorMaterialTier::Special, 170);

    const auto CheckProfile = [this, Table](const TCHAR* AssetName, FName ExpectedMaterialId,
        ECountingMode ExpectedMode, int32 ExpectedShooterCadence, int32 ExpectedChargerCadence)
        -> const UGirlSaviorCombatLootProfile*
    {
        const FString Path = FString::Printf(TEXT("/Game/Data/DataAssets/Expeditions/Loot/%s.%s"), AssetName, AssetName);
        const auto* Profile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr, *Path);
        if (!TestNotNull(AssetName, Profile))
        {
            return nullptr;
        }
        FText Error;
        TestTrue(AssetName, Profile->ValidateProfile(Error));
        TestTrue(AssetName, Profile->MaterialTable == Table && Profile->CountingMode == ExpectedMode
            && Profile->OrdinaryMaterialId == ExpectedMaterialId && Profile->OrdinaryUnitsPerRoom == 3);
        if (ExpectedMode == ECountingMode::PerRole)
        {
            TestEqual(AssetName, Profile->KillsPerAwardByRole.FindRef(ERole::Pursuer), 2);
            TestEqual(AssetName, Profile->KillsPerAwardByRole.FindRef(ERole::Shooter), ExpectedShooterCadence);
            TestEqual(AssetName, Profile->KillsPerAwardByRole.FindRef(ERole::Charger), ExpectedChargerCadence);
        }
        else
        {
            TestEqual(AssetName, Profile->TotalKillsPerAward, 2);
        }
        return Profile;
    };

    CheckProfile(TEXT("DA_CombatLoot_Training"), TEXT("PracticeStone"), ECountingMode::TotalKills, 0, 0);
    const auto* WeaponProfile = CheckProfile(TEXT("DA_CombatLoot_Weapon"), TEXT("TwilightAlloyShard"),
        ECountingMode::PerRole, 1, 2);
    CheckProfile(TEXT("DA_CombatLoot_Support"), TEXT("EchoThread"), ECountingMode::PerRole, 2, 1);
    const auto* SupplyVault = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_SupplyVault.DA_Expedition_SupplyVault"));
    const auto* Guardroom = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_AbandonedGuardroom.DA_Expedition_AbandonedGuardroom"));
    TestTrue(TEXT("Supply Vault passes the authored weapon profile through its launch spec"),
        SupplyVault && WeaponProfile && SupplyVault->MakeSpec().CombatLootProfile == WeaponProfile);
    TestTrue(TEXT("The rifle search uses the same weapon material profile"),
        Guardroom && WeaponProfile && Guardroom->MakeSpec().CombatLootProfile == WeaponProfile);

    FText Error;
    auto* UnknownRowProfile = MakeLootProfile();
    UnknownRowProfile->OrdinaryMaterialId = TEXT("Missing");
    TestFalse(TEXT("Unknown award row is rejected"), UnknownRowProfile->ValidateProfile(Error));
    auto* InvalidCadenceProfile = MakeLootProfile(ECountingMode::PerRole, 0, 2);
    TestFalse(TEXT("Nonpositive cadence is rejected"), InvalidCadenceProfile->ValidateProfile(Error));
    auto* MissingIconProfile = MakeLootProfile();
    auto* TestTable = MissingIconProfile->MaterialTable.Get();
    auto* TestRow = TestTable->FindRow<FGirlSaviorMaterialRow>(MaterialId, TEXT("Loot catalog test fixture"));
    if (TestNotNull(TEXT("Transient material row"), TestRow))
    {
        TestRow->Icon = nullptr;
        TestFalse(TEXT("Missing icon is rejected"), MissingIconProfile->ValidateProfile(Error));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCombatLootSnapshotTest, "GirlSavior.Expedition.Loot.Snapshot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCombatLootSnapshotTest::RunTest(const FString& Parameters)
{
    const FGirlSaviorRunLootInit Init = MakeLootInit(*MakeLootProfile());
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;
    if (!TestTrue(TEXT("Initialize original run"), Loot->TryInitializeRun(Init, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    Loot->RecordCreditedOrdinaryKill(FirstRoomId, ERole::Pursuer);
    Loot->RecordCreditedOrdinaryKill(FirstRoomId, ERole::Shooter);
    for (int32 Kill = 0; Kill < 4; ++Kill)
    {
        Loot->RecordCreditedOrdinaryKill(SecondRoomId, ERole::Shooter);
    }

    auto* SaveGame = NewObject<UGirlSaviorExpeditionLootTestSaveGame>();
    SaveGame->Loot = Loot->CaptureRunLoot();
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Write reflected state to save bytes"), UGameplayStatics::SaveGameToMemory(SaveGame, Bytes)))
    {
        return false;
    }
    const auto* RestoredSave = Cast<UGirlSaviorExpeditionLootTestSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Read the disposable SaveGame back"), RestoredSave))
    {
        return false;
    }
    TestEqual(TEXT("Saved mission ID"), RestoredSave->Loot.MissionId, Init.MissionId);
    TestEqual(TEXT("Saved run ID"), RestoredSave->Loot.RunId, Init.RunId);
    TestEqual(TEXT("Saved bag count"), RestoredSave->Loot.Bag.MaterialCounts.FindRef(MaterialId), 4);
    const FGirlSaviorRoomLootState FirstRoom = RestoredSave->Loot.CombatByRoom.FindRef(FirstRoomId);
    TestEqual(TEXT("Saved total"), FirstRoom.CreditedOrdinaryKills, 2);
    TestEqual(TEXT("Saved odd pursuer credit"), FirstRoom.KillsByRole.FindRef(ERole::Pursuer), 1);
    TestEqual(TEXT("Saved shooter credit"), FirstRoom.KillsByRole.FindRef(ERole::Shooter), 1);
    TestEqual(TEXT("Saved spent cap"), RestoredSave->Loot.CombatByRoom.FindRef(SecondRoomId).OrdinaryUnitsAwarded, 3);

    auto* RestoredLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    int32 AwardEvents = 0;
    RestoredLoot->OnLootCommitted.AddLambda([&AwardEvents](const FGirlSaviorLootCommit&) { ++AwardEvents; });
    if (!TestTrue(TEXT("Restore under the original mission and run"), RestoredLoot->TryRestoreRunLoot(Init, RestoredSave->Loot, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Restore publishes no historical loot"), AwardEvents, 0);
    RestoredLoot->RecordCreditedOrdinaryKill(FirstRoomId, ERole::Pursuer);
    RestoredLoot->RecordCreditedOrdinaryKill(SecondRoomId, ERole::Shooter);
    TestEqual(TEXT("Odd credit advances and the capped room stays capped"), AwardEvents, 1);
    TestEqual(TEXT("Restored bag grows by precisely one"), RestoredLoot->GetBagState().MaterialCounts.FindRef(MaterialId), 5);
    TestEqual(TEXT("Capped credit still advances after restore"),
        RestoredLoot->CaptureRunLoot().CombatByRoom.FindRef(SecondRoomId).CreditedOrdinaryKills, 5);

    const FGirlSaviorRunLootSnapshot Valid = RestoredLoot->CaptureRunLoot();
    auto* RejectedLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FGirlSaviorRunLootSnapshot Invalid = Valid;
    Invalid.Bag.MaterialCounts[MaterialId] = -1;
    TestFalse(TEXT("Reject an invalid material count"), RejectedLoot->TryRestoreRunLoot(Init, Invalid, Error));
    TestFalse(TEXT("Reject an invalid replacement snapshot"), RestoredLoot->TryRestoreRunLoot(Init, Invalid, Error));
    TestEqual(TEXT("Rejected restore retains the active bag"), RestoredLoot->GetBagState().MaterialCounts.FindRef(MaterialId), 5);
    Invalid = Valid;
    Invalid.CombatByRoom.Add(TEXT("Test.Unknown"), Invalid.CombatByRoom.FindRef(FirstRoomId));
    TestFalse(TEXT("Reject an unknown room"), RejectedLoot->TryRestoreRunLoot(Init, Invalid, Error));
    Invalid = Valid;
    Invalid.Bag.MaterialCounts.Add(TEXT("Missing"), 1);
    TestFalse(TEXT("Reject an unknown material"), RejectedLoot->TryRestoreRunLoot(Init, Invalid, Error));
    Invalid = Valid;
    ++Invalid.CombatByRoom[FirstRoomId].CreditedOrdinaryKills;
    TestFalse(TEXT("Reject a total that disagrees with the role counts"), RejectedLoot->TryRestoreRunLoot(Init, Invalid, Error));
    Invalid = Valid;
    ++Invalid.Bag.MaterialCounts[MaterialId];
    TestFalse(TEXT("Reject a bag count that disagrees with the room awards"), RejectedLoot->TryRestoreRunLoot(Init, Invalid, Error));
    TestTrue(TEXT("Valid snapshot still restores after rejected candidates"), RejectedLoot->TryRestoreRunLoot(Init, Valid, Error));
    TestEqual(TEXT("Rejected restore retains the active room ledger"), RestoredLoot->CaptureRunLoot().CombatByRoom.Num(), 2);
    TestEqual(TEXT("Only the newly earned award was published"), AwardEvents, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRescueObjectiveLootTest, "GirlSavior.Expedition.Loot.RescueObjective",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRescueObjectiveLootTest::RunTest(const FString& Parameters)
{
    auto* Profile = MakeLootProfile();
    const FName ConstructionId(TEXT("BuildingMaterials"));
    const FName AssemblyId(TEXT("MountingAssembly"));
    FGirlSaviorMaterialRow ConstructionRow = *Profile->MaterialTable->FindRow<FGirlSaviorMaterialRow>(
        MaterialId, TEXT("Rescue objective test"));
    ConstructionRow.Group = EGirlSaviorMaterialGroup::Construction;
    ConstructionRow.DisplayOrder = 20;
    Profile->MaterialTable->AddRow(ConstructionId, ConstructionRow);
    ConstructionRow.Tier = EGirlSaviorMaterialTier::Special;
    ConstructionRow.DisplayOrder = 30;
    Profile->MaterialTable->AddRow(AssemblyId, ConstructionRow);

    auto Init = MakeLootInit(*Profile);
    Init.RescueObjectiveId = TEXT("Liora");
    Init.RescueObjectiveAwards = {{ConstructionId, 4}, {AssemblyId, 1}, {MaterialId, 2}};
    const FName CacheId(TEXT("Test.Cache"));
    auto* Cache = NewObject<UGirlSaviorLootCacheDefinition>();
    Cache->DisplayName = FText::FromString(TEXT("Test cache"));
    Cache->FixedAwards = {{MaterialId, 1}};
    Init.CacheDefinitions.Add(CacheId, Cache);
    Init.RescueGatedCacheIds.Add(CacheId);
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>();
    FText Error;
    auto InvalidInit = Init;
    InvalidInit.RescueObjectiveAwards[1].MaterialId = TEXT("Missing");
    TestFalse(TEXT("Launch rejects unknown award rows"), Loot->TryInitializeRun(InvalidInit, Error));
    InvalidInit = Init;
    InvalidInit.RescueObjectiveAwards.Swap(0, 1);
    TestFalse(TEXT("Launch rejects unsorted award rows"), Loot->TryInitializeRun(InvalidInit, Error));
    if (!TestTrue(TEXT("Initialize a run with canonical awards"), Loot->TryInitializeRun(Init, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Combat loot can arrive while rescue awaits save verification"),
        Loot->RecordCreditedOrdinaryKill(FirstRoomId, ERole::Shooter));
    const auto Before = Loot->CaptureRunLoot();
    TestFalse(TEXT("Gated cache rejects a direct command before rescue"), Loot->TryOpenCache(CacheId, Error));
    TestTrue(TEXT("Rejected cache leaves its award and state intact"), !Loot->IsCacheOpened(CacheId)
        && Loot->GetBagState().MaterialCounts.OrderIndependentCompareEqual(Before.Bag.MaterialCounts));
    int32 Events = 0;
    Loot->OnLootCommitted.AddLambda([&Events](const FGirlSaviorLootCommit&) { ++Events; });

    FGirlSaviorRescueObjectiveReceipt Receipt;
    Receipt.RunId = Init.RunId;
    Receipt.MissionId = Init.MissionId;
    Receipt.HeroineId = Init.RescueObjectiveId;
    Receipt.Awards = Init.RescueObjectiveAwards;
    auto Invalid = Receipt;
    ++Invalid.Awards.Last().Count;
    FGirlSaviorLootCommit Commit;
    TestEqual(TEXT("Conflicting batch is rejected"),
        Loot->TryApplyVerifiedRescueAwards(Invalid, Commit), EGirlSaviorRescueAwardResult::Rejected);
    TestTrue(TEXT("Rejected batch leaves the bag intact"),
        Loot->GetBagState().MaterialCounts.OrderIndependentCompareEqual(Before.Bag.MaterialCounts));
    TestTrue(TEXT("Rejected batch leaves the marker empty"), Loot->CaptureRunLoot().AppliedRescueObjectiveId.IsNone());
    Profile->MaterialTable->RemoveRow(AssemblyId);
    TestEqual(TEXT("An admitted award still requires its current material row"),
        Loot->TryApplyVerifiedRescueAwards(Receipt, Commit), EGirlSaviorRescueAwardResult::Rejected);
    TestTrue(TEXT("A missing row leaves the entire award unapplied"),
        Loot->CaptureRunLoot().AppliedRescueObjectiveId.IsNone()
        && Loot->GetBagState().MaterialCounts.OrderIndependentCompareEqual(Before.Bag.MaterialCounts));
    Profile->MaterialTable->AddRow(AssemblyId, ConstructionRow);

    TestEqual(TEXT("Each verified award is applied once"),
        Loot->TryApplyVerifiedRescueAwards(Receipt, Commit), EGirlSaviorRescueAwardResult::Applied);
    TestEqual(TEXT("Application defers the event"), Events, 0);
    TestEqual(TEXT("Applying the award preserves combat materials"), Loot->GetBagState().MaterialCounts.FindRef(MaterialId), 3);
    const auto Applied = Loot->CaptureRunLoot();
    TestEqual(TEXT("Award stores the objective marker"), Applied.AppliedRescueObjectiveId, Init.RescueObjectiveId);
    TestEqual(TEXT("Deferred payload identifies objective loot"), Commit.SourceKind, EGirlSaviorLootSourceKind::Objective);
    TestTrue(TEXT("Deferred payload includes the complete batch"), Commit.MaterialAwards == Receipt.Awards);
    Loot->PublishVerifiedRescueAwards(Commit);
    TestEqual(TEXT("Explicit publication dispatches the award"), Events, 1);
    TestEqual(TEXT("Exact duplicate is harmless"),
        Loot->TryApplyVerifiedRescueAwards(Receipt, Commit), EGirlSaviorRescueAwardResult::AlreadyApplied);
    TestTrue(TEXT("Duplicate exposes no payload"), Commit.MaterialAwards.IsEmpty());
    TestEqual(TEXT("Duplicate dispatches nothing"), Events, 1);

    const auto BagView = GirlSavior::ExpeditionBag::BuildView(Applied.Bag, *Profile->MaterialTable, nullptr, MaterialId);
    TestEqual(TEXT("Bag counter displays the construction materials"), BagView.ConstructionResources.Count, 4);
    TestEqual(TEXT("Bag counter displays the mounting assemblies"), BagView.MountingAssemblies.Count, 1);

    auto* Restored = NewObject<UGirlSaviorExpeditionLootComponent>();
    auto InvalidSnapshot = Applied;
    auto* PreRescue = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestTrue(TEXT("Closed pre-rescue snapshot restores without a receipt"), PreRescue->TryRestoreRunLoot(Init, Before, Error));
    TestFalse(TEXT("Material totals and rescue marker alone cannot prove a durable rescue"),
        Restored->TryRestoreRunLoot(Init, Applied, Error));
    InvalidSnapshot.AppliedRescueObjectiveId = NAME_None;
    TestFalse(TEXT("Awarded materials require their objective marker"), Restored->TryRestoreRunLoot(Init, InvalidSnapshot, Error));
    InvalidSnapshot = Before;
    InvalidSnapshot.AppliedRescueObjectiveId = Init.RescueObjectiveId;
    TestFalse(TEXT("Marker requires the full awarded batch"), Restored->TryRestoreRunLoot(Init, InvalidSnapshot, Error, &Receipt));
    InvalidSnapshot = Before;
    InvalidSnapshot.Caches.FindChecked(CacheId).bOpened = true;
    ++InvalidSnapshot.Bag.MaterialCounts.FindOrAdd(MaterialId);
    TestFalse(TEXT("Balanced opened cache before rescue is invalid even with durable evidence"),
        Restored->TryRestoreRunLoot(Init, InvalidSnapshot, Error, &Receipt));
    for (int32 Field = 0; Field < 4; ++Field)
    {
        auto WrongReceipt = Receipt;
        switch (Field)
        {
        case 0: WrongReceipt.RunId = FGuid::NewGuid(); break;
        case 1: WrongReceipt.MissionId = TEXT("OtherMission"); break;
        case 2: WrongReceipt.HeroineId = TEXT("OtherHeroine"); break;
        case 3: WrongReceipt.Awards.Swap(0, 1); break;
        }
        TestFalse(TEXT("Reject a mismatch in durable rescue identity or canonical award order"),
            Restored->TryRestoreRunLoot(Init, Applied, Error, &WrongReceipt));
    }
    TestFalse(TEXT("Rejected restores publish no active run"), Restored->HasActiveRun());
    TestTrue(TEXT("Closed post-rescue cache restores with matching verified receipt"),
        Restored->TryRestoreRunLoot(Init, Applied, Error, &Receipt));
    TestEqual(TEXT("Restore also preserves award idempotency"),
        Restored->TryApplyVerifiedRescueAwards(Receipt, Commit), EGirlSaviorRescueAwardResult::AlreadyApplied);
    TestTrue(TEXT("Verified rescue enables direct cache opening"), Restored->TryOpenCache(CacheId, Error));
    auto* Opened = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestTrue(TEXT("Opened post-rescue cache restores with matching verified receipt"),
        Opened->TryRestoreRunLoot(Init, Restored->CaptureRunLoot(), Error, &Receipt));
    TestFalse(TEXT("Restored opened cache cannot credit again"), Opened->TryOpenCache(CacheId, Error));

    auto HeadroomInit = Init;
    HeadroomInit.RescueGatedCacheIds.Reset();
    HeadroomInit.RescueObjectiveAwards.Last().Count = MAX_int32;
    auto* HeadroomLoot = NewObject<UGirlSaviorExpeditionLootComponent>();
    TestFalse(TEXT("Restore rejects unapplied bag with insufficient headroom"),
        HeadroomLoot->TryRestoreRunLoot(HeadroomInit, Before, Error));
    TestTrue(TEXT("A maximum award fits an empty bag"), HeadroomLoot->TryInitializeRun(HeadroomInit, Error));
    TestFalse(TEXT("Combat cannot consume pending award headroom"),
        HeadroomLoot->RecordCreditedOrdinaryKill(FirstRoomId, ERole::Shooter));
    TestTrue(TEXT("Rejected gain leaves the combat ledger intact"), HeadroomLoot->CaptureRunLoot().CombatByRoom.IsEmpty());
    TestFalse(TEXT("Cache cannot consume pending award headroom"), HeadroomLoot->TryOpenCache(CacheId, Error));
    TestFalse(TEXT("Rejected cache gain leaves the cache unopened"), HeadroomLoot->IsCacheOpened(CacheId));
    return true;
}

#endif
