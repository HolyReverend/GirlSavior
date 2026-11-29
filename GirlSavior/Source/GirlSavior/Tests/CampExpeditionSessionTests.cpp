#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampPreparation.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Weapons/GirlSaviorWeaponProfileSubsystem.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionSessionTest, "GirlSavior.Camp.ExpeditionSession",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace GirlSavior::ExpeditionSessionTests
{
// Reuse the real catalog paths with isolated PIE package names. These worlds are never placed in an engine context.
UWorld* MakeSessionWorld(UGameInstance& Instance, const TSoftObjectPtr<UWorld>& Map)
{
    static int32 NextInstanceId = 30000;
    const FString PackageName = UWorld::ConvertToPIEPackageName(Map.ToSoftObjectPath().GetLongPackageName(), NextInstanceId++);
    UWorld* World = UWorld::CreateWorld(EWorldType::PIE, false, TEXT("ExpeditionSessionFixture"), CreatePackage(*PackageName));
    if (World)
    {
        World->SetGameInstance(&Instance);
    }
    return World;
}

UGirlSaviorExpeditionDefinition* MakeWeaponSearch(UGirlSaviorExpeditionCatalog& Catalog, FName MissionId,
    FName RewardWeaponId, const TSoftObjectPtr<UWorld>& Map)
{
    auto* Expedition = NewObject<UGirlSaviorExpeditionDefinition>(&Catalog);
    Expedition->MissionId = MissionId;
    Expedition->DisplayName = FText::FromName(MissionId);
    Expedition->Description = FText::FromString(TEXT("Reach the weapon cache."));
    Expedition->LocationIcon = NewObject<UTexture2D>(Expedition);
    Expedition->DestinationMap = Map;
    Expedition->RewardWeaponId = RewardWeaponId;
    Expedition->EnemyRoles = { EGirlSaviorEnemyRole::Pursuer };
    Expedition->Rooms = {
        { TEXT("Hall"), EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies },
        { TEXT("Cache"), EGirlSaviorExpeditionRoomRule::RewardRoom }
    };
    Catalog.Expeditions.Add(Expedition);
    return Expedition;
}
}

// Drive failure and retry branches with synthetic worlds and the same dispatch gate the actual game uses.
bool FGirlSaviorExpeditionSessionTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSessionTests;

    const auto* SavedCatalog = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Saved Camp catalog"), SavedCatalog))
    {
        return false;
    }
    auto* Catalog = DuplicateObject(SavedCatalog, GetTransientPackage());
    Catalog->ExpeditionCatalog = nullptr;

    auto* Instance = NewObject<UGameInstance>();
    auto* Session = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), true, true);
    Session->SetWeaponProfileForTest(Profile);
    UWorld* Camp = MakeSessionWorld(*Instance, Catalog->CampMap);
    UWorld* Route = MakeSessionWorld(*Instance, Catalog->ExpeditionMap);
    UWorld* ForeignRoute = MakeSessionWorld(*NewObject<UGameInstance>(), Catalog->ExpeditionMap);
    ON_SCOPE_EXIT
    {
        for (UWorld* World : {Camp, Route, ForeignRoute})
        {
            if (World)
            {
                World->DestroyWorld(false);
            }
        }
    };
    if (!TestNotNull(TEXT("Camp test world"), Camp) || !TestNotNull(TEXT("Route test world"), Route)
        || !TestNotNull(TEXT("Foreign route test world"), ForeignRoute))
    {
        return false;
    }

    const FName Slow(TEXT("StaticTrace"));
    const FName Rate(TEXT("MechanismOverdrive"));
    FGirlSaviorCampPreparation Draft;
    Draft.Begin(*Catalog);
    Draft.ToggleAbility(*Catalog, Rate);
    Draft.ToggleAbility(*Catalog, Slow);

    FText Error;
    FGirlSaviorExpeditionLaunch Claim;
    FGirlSaviorWeaponLoadout Loadout;
    Loadout.Slot1 = NAME_None;
    Loadout.Slot2 = TEXT("AssaultRifle");
    Loadout.Slot3 = TEXT("Shotgun");
    if (!TestNotNull(TEXT("Camp weapon table"), Catalog->WeaponTable.Get())
        || !TestTrue(TEXT("Confirm a playtest set with slot one empty"),
            Profile->TryConfirmLoadout(*Catalog->WeaponTable, Loadout, Error)))
    {
        return false;
    }
    if (!TestTrue(TEXT("Provision rescued heroines only for the ready isolated campaign"),
        Profile->GetCampaignSave()->SetRescuedHeroineIdsForTests(Profile->GetCampaignId(), {TEXT("Liora"), TEXT("Ida")})))
    {
        return false;
    }
    FString Options;
    auto CaptureDispatch = [&Options](UWorld&, const TSoftObjectPtr<UWorld>&, const FString& LaunchOptions)
    {
        Options = TEXT("?") + LaunchOptions;
        return true;
    };
    const auto RejectDispatch = [](UWorld&, const TSoftObjectPtr<UWorld>&, const FString&) { return false; };

    TestTrue(TEXT("A direct route without a token uses standalone setup"),
        Session->ClaimLaunch(*Route, FString(), Claim, Error) == EGirlSaviorExpeditionClaim::Standalone);
    TestTrue(TEXT("An untrusted token cannot grant a Camp return"),
        Session->ClaimLaunch(*Route, TEXT("?CampRunId=bad"), Claim, Error) == EGirlSaviorExpeditionClaim::Rejected
            && !Session->CanReturn(*Route) && Claim.Abilities.IsEmpty());

    Session->SetNextDispatchForTest(RejectDispatch);
    TestFalse(TEXT("A rejected dispatch can be retried from the origin"), Session->RequestLaunch(*Camp, *Catalog, Draft, Error));
    TestFalse(TEXT("A failed dispatch unlocks the Camp origin"), Session->IsLaunchPendingFrom(*Camp));

    const FString RejectedOptions[] = {
        FString(), TEXT("?CampRunId=bad"), TEXT("?CampRunId=7E02574F-25ED-4854-86AF-066DAEBCB29B")
    };
    for (const FString& RejectedOption : RejectedOptions)
    {
        Session->SetNextDispatchForTest(CaptureDispatch);
        if (!TestTrue(TEXT("Next request is possible after failure"), Session->RequestLaunch(*Camp, *Catalog, Draft, Error)))
        {
            return false;
        }
        TestTrue(TEXT("A missing, malformed or stale token enters recovery without granting effects"),
            Session->ClaimLaunch(*Route, RejectedOption, Claim, Error) == EGirlSaviorExpeditionClaim::Rejected
                && Claim.Abilities.IsEmpty() && Session->CanReturn(*Route));
        TestEqual(TEXT("Recovery does not remember the rejected pair"), Session->GetLastConfirmedAbilityIds().Num(), 0);
        Session->SetNextDispatchForTest(CaptureDispatch);
        TestTrue(TEXT("Trusted recovery can return to Camp"), Session->RequestReturn(*Route, Error));
        Session->NotifyCampReady(*Camp);
    }

    Session->SetNextDispatchForTest(CaptureDispatch);
    if (!TestTrue(TEXT("A valid pair begins one pending request"), Session->RequestLaunch(*Camp, *Catalog, Draft, Error)))
    {
        return false;
    }
    TestTrue(TEXT("A later profile write succeeds independently of the pending launch"),
        Profile->TryConfirmLoadout(*Catalog->WeaponTable, FGirlSaviorWeaponLoadout{}, Error));
    TestTrue(TEXT("The pending URL carries only the run token"),
        Options.StartsWith(TEXT("?CampRunId=")) && !Options.Contains(TEXT("AssaultRifle")));
    TestFalse(TEXT("A pending request rejects duplicate dispatch"), Session->RequestLaunch(*Camp, *Catalog, Draft, Error));
    TestTrue(TEXT("A matching route from another game instance cannot claim the request"),
        Session->ClaimLaunch(*ForeignRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Rejected);
    if (!TestTrue(TEXT("The matching route claims the pending pair"),
        Session->ClaimLaunch(*Route, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Claimed))
    {
        return false;
    }

    const FGuid AcceptedId = Claim.RunId;
    TestTrue(TEXT("The claim retains the original gap and weapon row copies"),
        Claim.ValidateWeapons(Error) && Claim.WeaponLoadout.Slot1.IsNone()
            && Claim.WeaponSlots[1].WeaponId == TEXT("AssaultRifle")
            && Claim.WeaponSlots[2].WeaponId == TEXT("Shotgun")
            && Claim.WeaponSlots[1].Row.DamagePerProjectile == 5.5f);
    if (!TestTrue(TEXT("Claim preserves the selected order"), Claim.SupportSlots.Num() == 2
        && Claim.SupportSlots[0].HeroineId == TEXT("Ida") && Claim.SupportSlots[0].PassiveAbilityId == Rate
        && Claim.SupportSlots[1].HeroineId == TEXT("Liora") && Claim.SupportSlots[1].PassiveAbilityId == Slow))
    {
        return false;
    }
    FGirlSaviorExpeditionLaunch Tampered = Claim;
    Swap(Tampered.SupportSlots[0].PassiveAbilityId, Tampered.SupportSlots[1].PassiveAbilityId);
    TestFalse(TEXT("Payload validation detects mismatched stable IDs and assets"), Tampered.ValidateAbilities(Error));
    Tampered.WeaponSlots.Swap(1, 2);
    TestFalse(TEXT("Payload validation rejects out-of-order weapon rows"), Tampered.ValidateWeapons(Error));
    TestFalse(TEXT("A claim alone does not permit returning"), Session->CanReturn(*Route));
    TestTrue(TEXT("A duplicate claimant leaves the reserved pair intact"),
        Session->ClaimLaunch(*Route, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Duplicate && Claim.Abilities.IsEmpty());
    TestFalse(TEXT("Only the claiming run ID can commit"), Session->CommitLaunch(*Route, FGuid::NewGuid(), Error));
    TestTrue(TEXT("The claiming world commits the selected pair"), Session->CommitLaunch(*Route, AcceptedId, Error));

    const TConstArrayView<FName> Remembered = Session->GetLastConfirmedAbilityIds();
    TestTrue(TEXT("Only the committed pair is remembered in order"),
        Remembered.Num() == 2 && Remembered[0] == Rate && Remembered[1] == Slow);
    Session->SetNextDispatchForTest(RejectDispatch);
    TestFalse(TEXT("Failed return dispatch leaves the expedition open"), Session->RequestReturn(*Route, Error));
    TestTrue(TEXT("Failed return restores retry eligibility"), Session->CanReturn(*Route));
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestTrue(TEXT("Return can be retried"), Session->RequestReturn(*Route, Error));
    TestTrue(TEXT("Return travel carries no token"), Options == TEXT("?"));
    Session->NotifyCampReady(*Camp);
    TestTrue(TEXT("Ready Camp retires the run and retains its selection"),
        !Session->GetActiveRunId(*Route).IsValid() && Session->GetLastConfirmedAbilityIds().Num() == 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponSearchSessionTest, "GirlSavior.Expeditions.Session.WeaponSearch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponSearchSessionTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSessionTests;

    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Saved Camp definition"), SavedCamp))
    {
        return false;
    }
    auto* CampDefinition = DuplicateObject(SavedCamp, GetTransientPackage());
    auto* Catalog = NewObject<UGirlSaviorExpeditionCatalog>(CampDefinition);
    CampDefinition->ExpeditionCatalog = Catalog;

    const FName ShotgunId(TEXT("Shotgun"));
    const FName RifleId(TEXT("AssaultRifle"));
    const TSoftObjectPtr<UWorld> OtherMap(FSoftObjectPath(TEXT("/Game/Maps/Demo.Demo")));
    auto* ShotgunSearch = MakeWeaponSearch(*Catalog, TEXT("WeaponSearch.Shotgun"), ShotgunId, SavedCamp->ExpeditionMap);
    const auto* RifleSearch = MakeWeaponSearch(*Catalog, TEXT("WeaponSearch.Rifle"), RifleId, OtherMap);

    auto* Instance = NewObject<UGameInstance>();
    auto* Session = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), false, true);
    Session->SetWeaponProfileForTest(Profile);
    UWorld* Camp = MakeSessionWorld(*Instance, CampDefinition->CampMap);
    UWorld* ShotgunRoute = MakeSessionWorld(*Instance, ShotgunSearch->DestinationMap);
    UWorld* RifleRoute = MakeSessionWorld(*Instance, RifleSearch->DestinationMap);
    UWorld* ForeignRoute = MakeSessionWorld(*NewObject<UGameInstance>(), ShotgunSearch->DestinationMap);
    ON_SCOPE_EXIT
    {
        for (UWorld* World : { Camp, ShotgunRoute, RifleRoute, ForeignRoute })
        {
            if (World)
            {
                World->DestroyWorld(false);
            }
        }
    };
    if (!TestNotNull(TEXT("Camp world"), Camp) || !TestNotNull(TEXT("Shotgun route world"), ShotgunRoute)
        || !TestNotNull(TEXT("Rifle route world"), RifleRoute) || !TestNotNull(TEXT("Foreign route world"), ForeignRoute))
    {
        return false;
    }

    FText Error;
    FGirlSaviorCampPreparation Draft;
    Draft.Begin(*CampDefinition);

    if (!TestTrue(TEXT("Select shotgun search"), Draft.SelectMission(ShotgunSearch->MissionId, *CampDefinition, Error)))
    {
        return false;
    }
    const auto OriginalEntries = Catalog->Expeditions;
    Catalog->Expeditions.Remove(ShotgunSearch);
    TestFalse(TEXT("Removing a selected entry before launch rejects the stale selection"),
        Session->RequestLaunch(*Camp, *CampDefinition, Draft, Error));
    Catalog->Expeditions = OriginalEntries;

    FString Options;
    TSoftObjectPtr<UWorld> DispatchedMap;
    const auto CaptureDispatch = [&Options, &DispatchedMap](
        UWorld&, const TSoftObjectPtr<UWorld>& Map, const FString& TravelOptions)
    {
        Options = TEXT("?") + TravelOptions;
        DispatchedMap = Map;
        return true;
    };
    Session->SetNextDispatchForTest(CaptureDispatch);
    if (!TestTrue(TEXT("Launch a selected weapon search"), Session->RequestLaunch(*Camp, *CampDefinition, Draft, Error)))
    {
        return false;
    }
    TestTrue(TEXT("Shotgun selection dispatches the shotgun destination"),
        DispatchedMap == ShotgunSearch->DestinationMap && Options.StartsWith(TEXT("?CampRunId=")));
    TestFalse(TEXT("One launch at a time"), Session->RequestLaunch(*Camp, *CampDefinition, Draft, Error));

    FGirlSaviorExpeditionLaunch Claim;
    TestTrue(TEXT("A different authored route cannot claim the current request"),
        Session->ClaimLaunch(*RifleRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Rejected);
    TestTrue(TEXT("A world in another game instance cannot claim the request"),
        Session->ClaimLaunch(*ForeignRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Rejected);
    const FName OriginalRewardId = ShotgunSearch->RewardWeaponId;
    ShotgunSearch->RewardWeaponId = RifleId;
    if (!TestTrue(TEXT("Expected shotgun world claims the request"),
        Session->ClaimLaunch(*ShotgunRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Claimed))
    {
        return false;
    }
    TestTrue(TEXT("Claim preserves the original weapon reward and room rules"),
        Claim.MissionSpec.RewardWeaponId == OriginalRewardId && Claim.MissionSpec.Rooms.Num() == 2
        && Claim.WeaponTable == CampDefinition->WeaponTable);
    ShotgunSearch->RewardWeaponId = OriginalRewardId;

    using FCommit = EGirlSaviorCampaignCommitResult;
    TestEqual(TEXT("Claim alone does not admit extraction"),
        Session->TryCommitExtractedWeapon(*ShotgunRoute, Claim.RunId, ShotgunId, Error), FCommit::Rejected);
    if (!TestTrue(TEXT("Claiming world commits setup"), Session->CommitLaunch(*ShotgunRoute, Claim.RunId, Error)))
    {
        return false;
    }
    TestEqual(TEXT("The wrong world cannot commit the reward"),
        Session->TryCommitExtractedWeapon(*RifleRoute, Claim.RunId, ShotgunId, Error), FCommit::Rejected);
    TestEqual(TEXT("The wrong run ID cannot commit the reward"),
        Session->TryCommitExtractedWeapon(*ShotgunRoute, FGuid::NewGuid(), ShotgunId, Error), FCommit::Rejected);
    TestEqual(TEXT("A different weapon cannot be substituted for the mission reward"),
        Session->TryCommitExtractedWeapon(*ShotgunRoute, Claim.RunId, RifleId, Error), FCommit::Rejected);
    Profile->SetTestWriteFailure(true);
    TestEqual(TEXT("An unsuccessful profile write leaves the reward pending"),
        Session->TryCommitExtractedWeapon(*ShotgunRoute, Claim.RunId, ShotgunId, Error), FCommit::FailedUnchanged);
    TestFalse(TEXT("Failed extraction does not grant in-memory ownership"), Profile->GetUnlockedWeaponIds().Contains(ShotgunId));
    Profile->SetTestWriteFailure(false);
    Profile->SetTestReadbackUnavailable(true);
    TestEqual(TEXT("Unavailable read-back keeps extraction uncertain"),
        Session->TryCommitExtractedWeapon(*ShotgunRoute, Claim.RunId, ShotgunId, Error), FCommit::Uncertain);
    TestFalse(TEXT("Uncertain extraction cannot return to Camp"), Session->CanReturn(*ShotgunRoute));
    TestFalse(TEXT("Uncertain extraction does not publish ownership"), Profile->GetUnlockedWeaponIds().Contains(ShotgunId));
    Profile->SetTestReadbackUnavailable(false);
    Profile->SetTestWriteFailure(true);
    TestEqual(TEXT("Retry adopts the already-written reward even when another write cannot run"),
        Session->TryCommitExtractedWeapon(*ShotgunRoute, Claim.RunId, ShotgunId, Error), FCommit::Applied);
    TestTrue(TEXT("Only the committed reward becomes owned"),
        Profile->GetUnlockedWeaponIds().Contains(ShotgunId) && !Profile->GetUnlockedWeaponIds().Contains(RifleId));
    TestTrue(TEXT("Extraction preserves the confirmed pistol slot"),
        Profile->GetConfirmedLoadout().Slot1 == TEXT("Pistol") && Profile->GetConfirmedLoadout().Slot2.IsNone());
    TestEqual(TEXT("Repeated commit acknowledges the same unlock without writing again"),
        Session->TryCommitExtractedWeapon(*ShotgunRoute, Claim.RunId, ShotgunId, Error), FCommit::AlreadyApplied);
    Profile->SetTestWriteFailure(false);

    Session->SetNextDispatchForTest([](UWorld&, const TSoftObjectPtr<UWorld>&, const FString&) { return false; });
    TestFalse(TEXT("Return dispatch can fail after the extraction commit"), Session->RequestReturn(*ShotgunRoute, Error));
    TestTrue(TEXT("A failed Camp return retains ownership and permits retry"),
        Profile->GetUnlockedWeaponIds().Contains(ShotgunId) && Session->CanReturn(*ShotgunRoute));
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestTrue(TEXT("Retry return to the original Camp"), Session->RequestReturn(*ShotgunRoute, Error));
    Session->NotifyCampReady(*Camp);
    TestFalse(TEXT("An already-owned route without resource loot stays unavailable"),
        Session->RequestLaunch(*Camp, *CampDefinition, Draft, Error));

    ShotgunSearch->CombatLootProfile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    const FGuid FirstRunId = Claim.RunId;
    Session->SetNextDispatchForTest(CaptureDispatch);
    if (!TestNotNull(TEXT("The replay fixture uses the valid material catalog"), ShotgunSearch->CombatLootProfile.Get())
        || !TestTrue(TEXT("An owned route with resource loot can be launched"),
            Session->RequestLaunch(*Camp, *CampDefinition, Draft, Error))
        || !TestTrue(TEXT("The same route admits a new resources-only run"),
            Session->ClaimLaunch(*ShotgunRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Claimed
            && Claim.RunId != FirstRunId && Claim.bReplayForResources)
        || !TestTrue(TEXT("Commit replay admission"), Session->CommitLaunch(*ShotgunRoute, Claim.RunId, Error)))
    {
        return false;
    }
    TestEqual(TEXT("A replay cannot submit a duplicate weapon"), Session->TryCommitExtractedWeapon(
        *ShotgunRoute, Claim.RunId, ShotgunId, Error), FCommit::Rejected);
    const TMap<FName, int32> Materials{{ShotgunSearch->CombatLootProfile->OrdinaryMaterialId, 2}};
    TestEqual(TEXT("A resources-only settlement commits"),
        Session->TryCommitWeaponSearchResult(*ShotgunRoute, Claim.RunId,
            EGirlSaviorExpeditionOutcome::Extracted, NAME_None, Materials, Error), FCommit::Applied);
    TestEqual(TEXT("Retrying that settlement does not add the materials again"),
        Session->TryCommitWeaponSearchResult(*ShotgunRoute, Claim.RunId,
            EGirlSaviorExpeditionOutcome::Extracted, NAME_None, Materials, Error), FCommit::AlreadyApplied);
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestTrue(TEXT("Return from the resource replay"), Session->RequestReturn(*ShotgunRoute, Error));
    Session->NotifyCampReady(*Camp);

    if (!TestTrue(TEXT("Select the other search"), Draft.SelectMission(RifleSearch->MissionId, *CampDefinition, Error)))
    {
        return false;
    }
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestTrue(TEXT("The unowned rifle search can be launched"), Session->RequestLaunch(*Camp, *CampDefinition, Draft, Error));
    TestTrue(TEXT("Rifle selection dispatches the rifle destination"), DispatchedMap == OtherMap);
    TestTrue(TEXT("Expected rifle world can claim its different launch"),
        Session->ClaimLaunch(*RifleRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Claimed
        && Claim.MissionSpec.RewardWeaponId == RifleId);
    return true;
}

#endif
