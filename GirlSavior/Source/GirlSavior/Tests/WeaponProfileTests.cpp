#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundWave.h"
#include "Weapons/GirlSaviorPistol.h"
#include "Weapons/GirlSaviorWeaponProfileSubsystem.h"
#include "Weapons/GirlSaviorWeaponSaveGame.h"
#include "Combat/GirlSaviorTestProjectile.h"

namespace
{
// Each test uses actual SaveGame serialization with its own disposable slot pair.
struct FWeaponProfileFixture
{
    FGuid Namespace = FGuid::NewGuid();
    FString Prefix = FString(TEXT("WeaponProfileTest_")) + Namespace.ToString(EGuidFormats::Digits);
    UDataTable* Table = NewObject<UDataTable>();

    FWeaponProfileFixture()
    {
        FGirlSaviorWeaponRow Row;
        Row.DisplayName = FText::FromString(TEXT("Weapon"));
        Row.Description = FText::FromString(TEXT("Test row"));
        Row.DamageCause = FText::FromString(TEXT("Shot"));
        Row.Icon = NewObject<UTexture2D>();
        Row.FirearmClass = UGirlSaviorPistol::StaticClass();
        Row.ProjectileClass = AGirlSaviorTestProjectile::StaticClass();
        Row.Presentation.HeldMesh = NewObject<UStaticMesh>();
        Row.Presentation.ShotSound = NewObject<USoundWave>();
        Row.DamagePerProjectile = 10.f;
        Row.ShotsPerSecond = 4.f;
        Row.ProjectileRadius = 6.f;
        Row.ProjectileSpeed = 2000.f;
        Row.FullDamageDistance = Row.MaxDistance = 1400.f;
        Table->RowStruct = FGirlSaviorWeaponRow::StaticStruct();
        Table->AddRow(TEXT("Pistol"), Row);
        Table->AddRow(TEXT("Shotgun"), Row);
        Table->AddRow(TEXT("AssaultRifle"), Row);
    }

    ~FWeaponProfileFixture()
    {
        UGameplayStatics::DeleteGameInSlot(Prefix + TEXT("_A"), 0);
        UGameplayStatics::DeleteGameInSlot(Prefix + TEXT("_B"), 0);
    }

    UGirlSaviorWeaponProfileSubsystem* NewProfile(bool bPlaytest = false) const
    {
        auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(NewObject<UGameInstance>());
        Profile->SetTestStorage(Namespace, bPlaytest);
        return Profile;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponProfileConfirmationTest, "GirlSavior.Weapons.Profile.Confirmation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponProfileConfirmationTest::RunTest(const FString& Parameters)
{
    FWeaponProfileFixture Fixture;
    FText Error;
    auto* Profile = Fixture.NewProfile();
    if (!TestTrue(TEXT("Missing pair starts a profile"), Profile->EnsureLoaded(*Fixture.Table, Error)))
    {
        return false;
    }
    TestEqual(TEXT("Normal profile owns only pistol"), Profile->GetUnlockedWeaponIds().Num(), 1);
    TestEqual(TEXT("Fresh slot one is pistol"), Profile->GetConfirmedLoadout().Slot1, FName(TEXT("Pistol")));

    FGirlSaviorWeaponLoadout Draft;
    Draft.Slot1 = NAME_None;
    Draft.Slot2 = TEXT("Shotgun");
    TestFalse(TEXT("Known but locked weapon is rejected"), Profile->TryConfirmLoadout(*Fixture.Table, Draft, Error));

    Draft.Slot2 = TEXT("Pistol");
    if (!TestTrue(TEXT("A deliberate gap can be saved"), Profile->TryConfirmLoadout(*Fixture.Table, Draft, Error)))
    {
        return false;
    }
    Draft.Slot2 = NAME_None;
    Draft.Slot3 = TEXT("Pistol");
    Profile->SetTestWriteFailure(true);
    TestFalse(TEXT("Failed write is reported"), Profile->TryConfirmLoadout(*Fixture.Table, Draft, Error));
    TestEqual(TEXT("Failed write keeps previous in-memory slot"), Profile->GetConfirmedLoadout().Slot2, FName(TEXT("Pistol")));

    auto* Reloaded = Fixture.NewProfile();
    TestTrue(TEXT("New subsystem reloads the prior saved record"), Reloaded->EnsureLoaded(*Fixture.Table, Error));
    TestEqual(TEXT("Prior gap survives failed confirmation"), Reloaded->GetConfirmedLoadout().Slot1, NAME_None);
    TestEqual(TEXT("Prior saved slot survives failure"), Reloaded->GetConfirmedLoadout().Slot2, FName(TEXT("Pistol")));
    Profile->SetTestWriteFailure(false);
    TestTrue(TEXT("Retry writes the new slot order"), Profile->TryConfirmLoadout(*Fixture.Table, Draft, Error));
    auto* Latest = Fixture.NewProfile();
    TestTrue(TEXT("Both saved generations can be loaded"), Latest->EnsureLoaded(*Fixture.Table, Error));
    TestEqual(TEXT("The higher generation wins"), Latest->GetConfirmedLoadout().Slot3, FName(TEXT("Pistol")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponProfileUnlockTest, "GirlSavior.Weapons.Profile.Unlock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponProfileUnlockTest::RunTest(const FString& Parameters)
{
    const FName Pistol(TEXT("Pistol"));
    const FName Shotgun(TEXT("Shotgun"));
    const FName Rifle(TEXT("AssaultRifle"));
    FWeaponProfileFixture Fixture;
    FText Error;
    auto* Profile = Fixture.NewProfile();
    if (!TestTrue(TEXT("Fresh profile loads"), Profile->EnsureLoaded(*Fixture.Table, Error)))
    {
        return false;
    }
    TestTrue(TEXT("Fresh profile owns only pistol"), Profile->GetUnlockedWeaponIds() == TArray<FName>{Pistol});

    const auto* WrongTable = NewObject<UDataTable>();
    TestFalse(TEXT("Wrong table type cannot grant ownership"), Profile->TryUnlockWeapon(*WrongTable, Shotgun, Error));
    TestFalse(TEXT("Missing row cannot grant ownership"), Profile->TryUnlockWeapon(*Fixture.Table, TEXT("Missing"), Error));
    const FName InvalidReward(TEXT("InvalidReward"));
    Fixture.Table->AddRow(InvalidReward, FGirlSaviorWeaponRow{});
    TestFalse(TEXT("Invalid row cannot grant ownership"), Profile->TryUnlockWeapon(*Fixture.Table, InvalidReward, Error));
    TestTrue(TEXT("Invalid requests leave ownership unchanged"), Profile->GetUnlockedWeaponIds() == TArray<FName>{Pistol});
    TestFalse(TEXT("Invalid requests write no record"), UGameplayStatics::DoesSaveGameExist(Fixture.Prefix + TEXT("_A"), 0));

    if (!TestTrue(TEXT("First reward unlocks"), Profile->TryUnlockWeapon(*Fixture.Table, Shotgun, Error)))
    {
        return false;
    }
    TestEqual(TEXT("Unlock does not equip the reward"), Profile->GetConfirmedLoadout().Slot2, NAME_None);
    FGirlSaviorWeaponLoadout Equipped;
    Equipped.Slot1 = NAME_None;
    Equipped.Slot2 = Pistol;
    Equipped.Slot3 = Shotgun;
    if (!TestTrue(TEXT("Unlocked weapon can be selected in Camp"), Profile->TryConfirmLoadout(*Fixture.Table, Equipped, Error)))
    {
        return false;
    }

    Profile->SetTestWriteFailure(true);
    TestFalse(TEXT("A failed unlock write is reported"), Profile->TryUnlockWeapon(*Fixture.Table, Rifle, Error));
    TestFalse(TEXT("A failed write does not grant ownership in memory"), Profile->GetUnlockedWeaponIds().Contains(Rifle));
    const FString SlotA = Fixture.Prefix + TEXT("_A");
    const FString SlotB = Fixture.Prefix + TEXT("_B");
    const auto* FirstRecord = Cast<UGirlSaviorWeaponSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotA, 0));
    const auto* ConfirmedRecord = Cast<UGirlSaviorWeaponSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotB, 0));
    if (!TestNotNull(TEXT("Older record survives failed write"), FirstRecord)
        || !TestNotNull(TEXT("Previously active record survives failed write"), ConfirmedRecord))
    {
        return false;
    }
    TestEqual(TEXT("Failed unlock did not advance the inactive record"), FirstRecord->Generation, int64{1});
    TestEqual(TEXT("Failed unlock did not overwrite active generation"), ConfirmedRecord->Generation, int64{2});
    TestFalse(TEXT("Failed unlock does not grant ownership on disk"), ConfirmedRecord->UnlockedWeaponIds.Contains(Rifle));

    Profile->SetTestWriteFailure(false);
    if (!TestTrue(TEXT("Retry durably grants rifle"), Profile->TryUnlockWeapon(*Fixture.Table, Rifle, Error)))
    {
        return false;
    }
    Profile->SetTestWriteFailure(true);
    TestTrue(TEXT("A repeated unlock succeeds even if writes are unavailable"), Profile->TryUnlockWeapon(*Fixture.Table, Rifle, Error));
    const auto* LatestRecord = Cast<UGirlSaviorWeaponSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotA, 0));
    if (!TestNotNull(TEXT("Successful unlock writes the previously inactive record"), LatestRecord))
    {
        return false;
    }
    TestEqual(TEXT("A successful retry uses exactly the next generation"), LatestRecord->Generation, int64{3});
    TestEqual(TEXT("Unlock keeps the same schema"), LatestRecord->SchemaVersion, UGirlSaviorWeaponSaveGame::CurrentSchemaVersion);
    const auto* OtherRecord = Cast<UGirlSaviorWeaponSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotB, 0));
    if (TestNotNull(TEXT("Confirmed record still exists"), OtherRecord))
    {
        TestEqual(TEXT("Repeat unlock does not advance the other record"), OtherRecord->Generation, int64{2});
    }

    auto* Reloaded = Fixture.NewProfile();
    TestTrue(TEXT("A new profile subsystem reloads the reward"), Reloaded->EnsureLoaded(*Fixture.Table, Error));
    TestEqual(TEXT("Reload restores all three unique owned IDs"), Reloaded->GetUnlockedWeaponIds().Num(), 3);
    TestTrue(TEXT("Rifle is owned after reload"), Reloaded->GetUnlockedWeaponIds().Contains(Rifle));
    TestEqual(TEXT("Slot one remains empty"), Reloaded->GetConfirmedLoadout().Slot1, NAME_None);
    TestEqual(TEXT("Slot two remains pistol"), Reloaded->GetConfirmedLoadout().Slot2, Pistol);
    TestEqual(TEXT("Slot three remains shotgun"), Reloaded->GetConfirmedLoadout().Slot3, Shotgun);

    FWeaponProfileFixture IndependentFixture;
    auto* IndependentProfile = IndependentFixture.NewProfile();
    TestTrue(TEXT("An unrelated namespace loads separately"), IndependentProfile->EnsureLoaded(*IndependentFixture.Table, Error));
    TestTrue(TEXT("Extracted weapons do not leak to another namespace"),
        IndependentProfile->GetUnlockedWeaponIds() == TArray<FName>{Pistol});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponProfileRecoveryTest, "GirlSavior.Weapons.Profile.Recovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponProfileRecoveryTest::RunTest(const FString& Parameters)
{
    FWeaponProfileFixture Fixture;
    auto* Old = NewObject<UGirlSaviorWeaponSaveGame>();
    Old->Generation = 3;
    Old->UnlockedWeaponIds = {TEXT("Removed"), TEXT("Shotgun"), TEXT("Shotgun")};
    Old->ConfirmedLoadout.Slot1 = TEXT("Removed");
    Old->ConfirmedLoadout.Slot2 = TEXT("Shotgun");
    Old->ConfirmedLoadout.Slot3 = TEXT("Shotgun");
    const FString SlotA = Fixture.Prefix + TEXT("_A");
    const FString SlotB = Fixture.Prefix + TEXT("_B");
    TestTrue(TEXT("Seed old supported record"), UGameplayStatics::SaveGameToSlot(Old, SlotA, 0));
    const TArray<uint8> CorruptBytes = {0, 0, 0, 0, 0, 0, 0, 0};
    TestTrue(TEXT("Seed unreadable slot"), UGameplayStatics::SaveDataToSlot(CorruptBytes, SlotB, 0));

    FText Error;
    auto* Profile = Fixture.NewProfile();
    if (!TestTrue(TEXT("One readable record is sufficient"), Profile->EnsureLoaded(*Fixture.Table, Error)))
    {
        return false;
    }
    TestEqual(TEXT("Unknown slot is cleared"), Profile->GetConfirmedLoadout().Slot1, NAME_None);
    TestEqual(TEXT("First valid occurrence keeps its position"), Profile->GetConfirmedLoadout().Slot2, FName(TEXT("Shotgun")));
    TestEqual(TEXT("Duplicate slot is cleared"), Profile->GetConfirmedLoadout().Slot3, NAME_None);
    TestTrue(TEXT("Pistol ownership is restored"), Profile->GetUnlockedWeaponIds().Contains(TEXT("Pistol")));
    TestTrue(TEXT("Removed weapon stays owned"), Profile->GetUnlockedWeaponIds().Contains(TEXT("Removed")));
    TestEqual(TEXT("Duplicate ownership is removed"), Profile->GetUnlockedWeaponIds().Num(), 3);

    auto* Future = NewObject<UGirlSaviorWeaponSaveGame>();
    Future->SchemaVersion = Old->SchemaVersion + 1;
    Future->Generation = 4;
    TestTrue(TEXT("Seed future record"), UGameplayStatics::SaveGameToSlot(Future, SlotB, 0));
    auto* Blocked = Fixture.NewProfile();
    TestFalse(TEXT("Future schema blocks confirmation"),
        Blocked->TryConfirmLoadout(*Fixture.Table, FGirlSaviorWeaponLoadout{}, Error));
    TestFalse(TEXT("Future schema blocks a new unlock"),
        Blocked->TryUnlockWeapon(*Fixture.Table, TEXT("AssaultRifle"), Error));
    const auto* PreservedFuture = Cast<UGirlSaviorWeaponSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotB, 0));
    if (TestNotNull(TEXT("Future record is preserved"), PreservedFuture))
    {
        TestEqual(TEXT("New unlock does not overwrite its schema"), PreservedFuture->SchemaVersion, Future->SchemaVersion);
        TestEqual(TEXT("New unlock does not overwrite its generation"), PreservedFuture->Generation, Future->Generation);
    }

    TestTrue(TEXT("Replace old record with unreadable bytes"), UGameplayStatics::SaveDataToSlot(CorruptBytes, SlotA, 0));
    TestTrue(TEXT("Replace future test record with unreadable bytes"), UGameplayStatics::SaveDataToSlot(CorruptBytes, SlotB, 0));
    TestFalse(TEXT("Two unreadable saves require recovery"), Fixture.NewProfile()->EnsureLoaded(*Fixture.Table, Error));
    TestFalse(TEXT("Unreadable storage cannot be replaced by an unlock"),
        Fixture.NewProfile()->TryUnlockWeapon(*Fixture.Table, TEXT("AssaultRifle"), Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponPlaytestProfileTest, "GirlSavior.Weapons.Profile.Playtest",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponPlaytestProfileTest::RunTest(const FString& Parameters)
{
    FWeaponProfileFixture Fixture;
    FText Error;
    auto* Playtest = Fixture.NewProfile(true);
    TestTrue(TEXT("Fresh playtest profile starts successfully"), Playtest->EnsureLoaded(*Fixture.Table, Error));
    TestEqual(TEXT("Playtest grants all three owned IDs"), Playtest->GetUnlockedWeaponIds().Num(), 3);
    TestEqual(TEXT("Playtest starts with only pistol equipped"), Playtest->GetConfirmedLoadout().Slot2, NAME_None);
    TestFalse(TEXT("Loading never writes the first record"), UGameplayStatics::DoesSaveGameExist(Fixture.Prefix + TEXT("_A"), 0));
    Fixture.Table->RemoveRow(TEXT("Pistol"));
    TestFalse(TEXT("Invalid pistol catalog closes profile access"), Fixture.NewProfile()->EnsureLoaded(*Fixture.Table, Error));
    return true;
}

#endif
