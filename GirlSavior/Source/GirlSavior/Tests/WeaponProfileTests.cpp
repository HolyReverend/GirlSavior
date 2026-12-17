#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Sound/SoundWave.h"
#include "Weapons/GirlSaviorPistol.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Save/GirlSaviorWeaponSaveGame.h"
#include "Combat/GirlSaviorTestProjectile.h"

namespace
{
// Each test uses actual SaveGame serialization with its own disposable slot pair.
struct FWeaponProfileFixture
{
    FGuid Namespace = FGuid::NewGuid();
    FString Prefix = FString(TEXT("E1_CampaignTest_")) + Namespace.ToString(EGuidFormats::Digits);
    FString LegacyPrefix = FString(TEXT("WeaponProfileTest_")) + Namespace.ToString(EGuidFormats::Digits);
    UDataTable* Table = NewObject<UDataTable>();
    UGirlSaviorWeaponProfileSubsystem* OpenProfile = nullptr;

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
        CloseProfile();
        IFileManager::Get().Delete(*(FPaths::ProjectSavedDir() / TEXT("SaveGames")
            / (TEXT("GirlSaviorEpoch1_") + Prefix.Mid(3) + TEXT(".state"))));
        UGameplayStatics::DeleteGameInSlot(Prefix + TEXT("_A"), 0);
        UGameplayStatics::DeleteGameInSlot(Prefix + TEXT("_B"), 0);
        UGameplayStatics::DeleteGameInSlot(LegacyPrefix + TEXT("_A"), 0);
        UGameplayStatics::DeleteGameInSlot(LegacyPrefix + TEXT("_B"), 0);
    }

    void CloseProfile()
    {
        if (OpenProfile)
        {
            OpenProfile->Deinitialize();
            OpenProfile = nullptr;
        }
    }

    UGirlSaviorWeaponProfileSubsystem* NewProfile(bool bPlaytest = false)
    {
        CloseProfile();
        OpenProfile = NewObject<UGirlSaviorWeaponProfileSubsystem>(NewObject<UGameInstance>());
        OpenProfile->SetTestStorage(Namespace, bPlaytest);
        return OpenProfile;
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
    TestTrue(TEXT("Reconfirming the starter slots succeeds"),
        Profile->TryConfirmLoadout(*Fixture.Table, FGirlSaviorWeaponLoadout{}, Error));
    TestFalse(TEXT("Reconfirming unchanged slots does not create any record"),
        UGameplayStatics::DoesSaveGameExist(Fixture.Prefix + TEXT("_A"), 0));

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
    TestTrue(TEXT("Retry writes the new slot order"), Reloaded->TryConfirmLoadout(*Fixture.Table, Draft, Error));
    auto* Latest = Fixture.NewProfile();
    TestTrue(TEXT("Both saved generations can be loaded"), Latest->EnsureLoaded(*Fixture.Table, Error));
    TestEqual(TEXT("The higher generation wins"), Latest->GetConfirmedLoadout().Slot3, FName(TEXT("Pistol")));
    Latest->SetTestReadbackUnavailable(true);
    TestFalse(TEXT("Lost read-back leaves the new draft uncertain"),
        Latest->TryConfirmLoadout(*Fixture.Table, FGirlSaviorWeaponLoadout{}, Error));
    TestTrue(TEXT("The profile exposes the uncertainty to a replacement view"), Latest->HasUncertainWrite());
    TestFalse(TEXT("Verification cannot finish without access to the new record"), Latest->VerifyPendingWrite(Error));
    Latest->SetTestReadbackUnavailable(false);
    Latest->SetTestWriteFailure(true);
    TestTrue(TEXT("Verification without a draft adopts matching bytes without a new write"), Latest->VerifyPendingWrite(Error));
    TestFalse(TEXT("Verification releases the write gate"), Latest->HasUncertainWrite());
    TestEqual(TEXT("Verified disk record becomes the new confirmed loadout"), Latest->GetConfirmedLoadout().Slot1, FName(TEXT("Pistol")));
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

    using FCommit = EGirlSaviorCampaignCommitResult;
    const FGuid ProfileId = Profile->GetCampaignId();
    const FGuid ShotgunRunId = FGuid::NewGuid();
    const FGuid RifleRunId = FGuid::NewGuid();
    const auto Commit = [Profile, ProfileId, &Error](const UDataTable& Table, FGuid RunId, FName WeaponId)
    {
        return Profile->TryCommitExtractedWeapon(Table, ProfileId, RunId, TEXT("Search"), WeaponId, Error);
    };
    const auto* WrongTable = NewObject<UDataTable>();
    TestEqual(TEXT("Wrong table type cannot grant ownership"), Commit(*WrongTable, ShotgunRunId, Shotgun), FCommit::Rejected);
    TestEqual(TEXT("Missing row cannot grant ownership"), Commit(*Fixture.Table, ShotgunRunId, TEXT("Missing")), FCommit::Rejected);
    const FName InvalidReward(TEXT("InvalidReward"));
    Fixture.Table->AddRow(InvalidReward, FGirlSaviorWeaponRow{});
    TestEqual(TEXT("Invalid row cannot grant ownership"), Commit(*Fixture.Table, ShotgunRunId, InvalidReward), FCommit::Rejected);
    TestTrue(TEXT("Invalid requests leave ownership unchanged"), Profile->GetUnlockedWeaponIds() == TArray<FName>{Pistol});
    TestFalse(TEXT("Invalid requests write no record"), UGameplayStatics::DoesSaveGameExist(Fixture.Prefix + TEXT("_A"), 0));

    if (!TestEqual(TEXT("First reward unlocks"), Commit(*Fixture.Table, ShotgunRunId, Shotgun), FCommit::Applied))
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

    const FString SlotA = Fixture.Prefix + TEXT("_A");
    const FString SlotB = Fixture.Prefix + TEXT("_B");
    TArray<uint8> FirstRecord;
    TArray<uint8> ConfirmedRecord;
    if (!TestTrue(TEXT("Read older campaign slot"), UGameplayStatics::LoadDataFromSlot(FirstRecord, SlotA, 0))
        || !TestTrue(TEXT("Read confirmed campaign slot"), UGameplayStatics::LoadDataFromSlot(ConfirmedRecord, SlotB, 0)))
    {
        return false;
    }
    Profile->SetTestWriteFailure(true);
    TestEqual(TEXT("A failed unlock write is reported"), Commit(*Fixture.Table, RifleRunId, Rifle), FCommit::FailedUnchanged);
    TestFalse(TEXT("A failed write does not grant ownership in memory"), Profile->GetUnlockedWeaponIds().Contains(Rifle));
    TArray<uint8> Readback;
    TestTrue(TEXT("Failed write preserves inactive record"),
        UGameplayStatics::LoadDataFromSlot(Readback, SlotA, 0) && Readback == FirstRecord);
    TestTrue(TEXT("Failed write preserves active record"),
        UGameplayStatics::LoadDataFromSlot(Readback, SlotB, 0) && Readback == ConfirmedRecord);

    Profile->SetTestWriteFailure(false);
    if (!TestEqual(TEXT("Retry durably grants rifle"), Commit(*Fixture.Table, RifleRunId, Rifle), FCommit::Applied))
    {
        return false;
    }
    TArray<uint8> LatestRecord;
    TestTrue(TEXT("Successful unlock writes the previously inactive record"),
        UGameplayStatics::LoadDataFromSlot(LatestRecord, SlotA, 0) && LatestRecord != FirstRecord);
    Profile->SetTestWriteFailure(true);
    TestEqual(TEXT("A repeated unlock succeeds even if writes are unavailable"),
        Commit(*Fixture.Table, RifleRunId, Rifle), FCommit::AlreadyApplied);
    TestTrue(TEXT("Repeat unlock keeps the new record"),
        UGameplayStatics::LoadDataFromSlot(Readback, SlotA, 0) && Readback == LatestRecord);
    TestTrue(TEXT("Repeat unlock keeps the other record"),
        UGameplayStatics::LoadDataFromSlot(Readback, SlotB, 0) && Readback == ConfirmedRecord);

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
    Old->UnlockedWeaponIds = {TEXT("Removed"), TEXT("Shotgun")};
    const FString Legacy = Fixture.LegacyPrefix + TEXT("_A");
    if (!TestTrue(TEXT("Seed a recognized retired profile"), UGameplayStatics::SaveGameToSlot(Old, Legacy, 0))) { return false; }
    FText Error;
    auto* Profile = Fixture.NewProfile();
    if (!TestTrue(TEXT("Fresh campaign after retirement"), Profile->EnsureLoaded(*Fixture.Table, Error))) { return false; }
    TestFalse(TEXT("The retired test namespace was cleared"), UGameplayStatics::DoesSaveGameExist(Legacy, 0));
    TestTrue(TEXT("No ownership leaks"), Profile->GetUnlockedWeaponIds() == TArray<FName>{FName(TEXT("Pistol"))});
    TestNull(TEXT("Old profile cannot be offered for recovery"), Profile->GetRecoveryOffer());
    FGirlSaviorWeaponLoadout Loadout;
    Loadout.Slot1 = NAME_None;
    Loadout.Slot2 = TEXT("Pistol");
    if (!TestTrue(TEXT("Store a current generation"), Profile->TryConfirmLoadout(*Fixture.Table, Loadout, Error))) { return false; }
    Fixture.CloseProfile();
    const FString SlotA = Fixture.Prefix + TEXT("_A");
    const FString SlotB = Fixture.Prefix + TEXT("_B");
    TArray<uint8> Future;
    if (!TestTrue(TEXT("Read a real epoch record"), UGameplayStatics::LoadDataFromSlot(Future, SlotA, 0)
        && Future.Num() > 8 && FMemory::Memcmp(Future.GetData(), "GSE1", 4) == 0)) { return false; }
    const TArray<uint8> CorruptBytes = {0, 0, 0, 0, 0, 0, 0, 0};
    TestTrue(TEXT("Damage the peer"), UGameplayStatics::SaveDataToSlot(CorruptBytes, SlotB, 0));
    Profile = Fixture.NewProfile();
    TestFalse(TEXT("A damaged companion requires explicit acceptance"), Profile->EnsureLoaded(*Fixture.Table, Error));
    const auto* Offer = Profile->GetRecoveryOffer();
    if (!TestNotNull(TEXT("Campaign recovery offer"), Offer)
        || !TestTrue(TEXT("Recover the current verified loadout"), Profile->ConfirmRecovery(*Fixture.Table, *Offer, Error))) { return false; }
    TestEqual(TEXT("Recovered selection keeps its position"), Profile->GetConfirmedLoadout().Slot2, FName(TEXT("Pistol")));
    Fixture.CloseProfile();
    Future[4] = 2;
    TestTrue(TEXT("Seed future epoch"), UGameplayStatics::SaveDataToSlot(Future, SlotB, 0));
    auto* Blocked = Fixture.NewProfile();
    TestFalse(TEXT("Future epoch blocks confirmation"),
        Blocked->TryConfirmLoadout(*Fixture.Table, FGirlSaviorWeaponLoadout{}, Error));
    TestEqual(TEXT("Future epoch blocks a new unlock"), Blocked->TryCommitExtractedWeapon(*Fixture.Table,
        FGuid::NewGuid(), FGuid::NewGuid(), TEXT("Search"), TEXT("AssaultRifle"), Error),
        EGirlSaviorCampaignCommitResult::Rejected);
    TArray<uint8> Preserved;
    TestTrue(TEXT("Preserve the future record"), UGameplayStatics::LoadDataFromSlot(Preserved, SlotB, 0) && Future == Preserved);
    Fixture.CloseProfile();
    TestTrue(TEXT("Replace A with unreadable bytes"), UGameplayStatics::SaveDataToSlot(CorruptBytes, SlotA, 0));
    TestTrue(TEXT("Replace B with unreadable bytes"), UGameplayStatics::SaveDataToSlot(CorruptBytes, SlotB, 0));
    auto* Damaged = Fixture.NewProfile();
    TestFalse(TEXT("Two unreadable saves require recovery"), Damaged->EnsureLoaded(*Fixture.Table, Error));
    TestEqual(TEXT("Unreadable storage cannot be replaced by an unlock"), Damaged->TryCommitExtractedWeapon(*Fixture.Table,
        FGuid::NewGuid(), FGuid::NewGuid(), TEXT("Search"), TEXT("AssaultRifle"), Error), EGirlSaviorCampaignCommitResult::Rejected);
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
