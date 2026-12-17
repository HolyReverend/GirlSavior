#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampConstruction.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Camp/GirlSaviorCampDefinition.h"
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
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"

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
    TestFalse(TEXT("A rejected dispatch can be retried from the origin"), Draft.RequestExpeditionLaunch(*Camp, *Catalog, *Session, Error));
    TestFalse(TEXT("A failed dispatch unlocks the Camp origin"), Session->IsLaunchPendingFrom(*Camp));

    const FString RejectedOptions[] = {
        FString(), TEXT("?CampRunId=bad"), TEXT("?CampRunId=7E02574F-25ED-4854-86AF-066DAEBCB29B")
    };
    for (const FString& RejectedOption : RejectedOptions)
    {
        Session->SetNextDispatchForTest(CaptureDispatch);
        if (!TestTrue(TEXT("Next request is possible after failure"), Draft.RequestExpeditionLaunch(*Camp, *Catalog, *Session, Error)))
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
    if (!TestTrue(TEXT("A valid pair begins one pending request"), Draft.RequestExpeditionLaunch(*Camp, *Catalog, *Session, Error)))
    {
        return false;
    }
    TestTrue(TEXT("A later profile write succeeds independently of the pending launch"),
        Profile->TryConfirmLoadout(*Catalog->WeaponTable, FGirlSaviorWeaponLoadout{}, Error));
    TestTrue(TEXT("The pending URL carries only the run token"),
        Options.StartsWith(TEXT("?CampRunId=")) && !Options.Contains(TEXT("AssaultRifle")));
    TestFalse(TEXT("A pending request rejects duplicate dispatch"), Draft.RequestExpeditionLaunch(*Camp, *Catalog, *Session, Error));
    TestTrue(TEXT("A matching route from another game instance cannot claim the request"),
        Session->ClaimLaunch(*ForeignRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Rejected);
    if (!TestTrue(TEXT("The matching route claims the pending pair"),
        Session->ClaimLaunch(*Route, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Claimed))
    {
        return false;
    }

    const FGuid AcceptedId = Claim.RunId;
    Session->HandlePostLoadMap(Route);
    TestTrue(TEXT("A claimed destination can finish setup after post-load"),
        Session->AcknowledgementTicker.IsValid() && Session->IsLaunchPendingFrom(*Camp));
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
    TestFalse(TEXT("Successful late setup cancels the acknowledgement deadline"), Session->AcknowledgementTicker.IsValid());
    using FPhase = UGirlSaviorExpeditionSessionSubsystem::EPhase;
    Session->ExpireLoadedWorldAcknowledgement(Route, AcceptedId, FPhase::LaunchPending);
    TestTrue(TEXT("An expired launch callback cannot disturb the committed run"), Session->IsExpeditionActive(*Route, AcceptedId));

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
    Session->HandlePostLoadMap(Camp);
    TestFalse(TEXT("Camp possession before post-load leaves no timeout"), Session->AcknowledgementTicker.IsValid());
    TestTrue(TEXT("Ready Camp retires the run and retains its selection"),
        !Session->GetActiveRunId(*Route).IsValid() && Session->GetLastConfirmedAbilityIds().Num() == 2);
    for (const bool bClaimBeforePostLoad : {false, true})
    {
        Session->SetNextDispatchForTest(CaptureDispatch);
        if (!TestTrue(TEXT("Launch the next receiver fixture"), Draft.RequestExpeditionLaunch(*Camp, *Catalog, *Session, Error)))
        {
            return false;
        }
        if (bClaimBeforePostLoad)
        {
            TestEqual(TEXT("Reserve the route without finishing setup"), Session->ClaimLaunch(*Route, Options, Claim, Error),
                EGirlSaviorExpeditionClaim::Claimed);
        }
        const FGuid MissingReceiverRunId = Session->Launch.RunId;
        Session->HandlePostLoadMap(ForeignRoute);
        TestFalse(TEXT("Another game instance cannot start a deadline"), Session->AcknowledgementTicker.IsValid());
        Session->HandlePostLoadMap(Route);
        TestTrue(TEXT("A loaded route without completed setup gets a deadline"), Session->AcknowledgementTicker.IsValid());
        Session->ExpireLoadedWorldAcknowledgement(Route, AcceptedId, FPhase::LaunchPending);
        TestTrue(TEXT("An earlier run cannot recover a newer launch"), Session->IsLaunchPendingFrom(*Camp));
        Session->SetNextDispatchForTest(CaptureDispatch);
        Session->ExpireLoadedWorldAcknowledgement(Route, MissingReceiverRunId, FPhase::LaunchPending);
        TestTrue(TEXT("Missing receiver triggers one recovery return with no launch token"),
            Session->IsReturnPendingFrom(*Route) && Options == TEXT("?"));
        Session->HandlePostLoadMap(Camp);
        Session->ExpireLoadedWorldAcknowledgement(Route, MissingReceiverRunId, FPhase::LaunchPending);
        TestTrue(TEXT("Late expedition callback cannot disturb the Camp acknowledgement"),
            Session->AcknowledgementTicker.IsValid() && Session->IsReturnPendingFrom(*Route));
        Session->NotifyCampReady(*Camp);
        TestFalse(TEXT("Returning to a working Camp cancels its deadline"), Session->AcknowledgementTicker.IsValid());
    }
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
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));
    Catalog->Expeditions = OriginalEntries;

    {
        TGuardValue MissingRules(CampDefinition->ProgressionRules, decltype(CampDefinition->ProgressionRules){});
        TestFalse(TEXT("Managed launch requires the authored progression rules"),
            Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));
    }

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
    if (!TestTrue(TEXT("Launch a selected weapon search"), Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error)))
    {
        return false;
    }
    TestTrue(TEXT("Shotgun selection dispatches the shotgun destination"),
        DispatchedMap == ShotgunSearch->DestinationMap && Options.StartsWith(TEXT("?CampRunId=")));
    TestFalse(TEXT("One launch at a time"), Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));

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
    FGirlSaviorExpeditionSettlementRequest WeaponRequest;
    WeaponRequest.RunId = Claim.RunId;
    WeaponRequest.MissionId = Claim.MissionId;
    WeaponRequest.MissionName = Claim.MissionSpec.DisplayName;
    WeaponRequest.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    WeaponRequest.Objective = {TEXT("FindWeapon"), EGirlSaviorExpeditionObjectiveKind::WeaponPickup, true};
    WeaponRequest.Experience = {true, Claim.PermanentBuild.StartingExperience,
        {0, Claim.PermanentBuild.ExperienceRules.ExperiencePerObjective}, Claim.PermanentBuild.ExperienceRules};
    auto& WeaponRow = WeaponRequest.BagRows.AddDefaulted_GetRef();
    WeaponRow.Find = {FGuid::NewGuid(), EGirlSaviorRunFindKind::Weapon, ShotgunId, TEXT("Supply.Pickup")};
    WeaponRow.DisplayName = FText::FromName(ShotgunId);
    auto WrongRun = WeaponRequest;
    WrongRun.RunId = FGuid::NewGuid();
    auto WrongWeapon = WeaponRequest;
    WrongWeapon.BagRows[0].Find.DefinitionId = RifleId;
    TestEqual(TEXT("Claim alone does not admit extraction"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, WeaponRequest, Error), FCommit::Rejected);
    if (!TestTrue(TEXT("Claiming world commits setup"), Session->CommitLaunch(*ShotgunRoute, Claim.RunId, Error)))
    {
        return false;
    }
    TestEqual(TEXT("The wrong world cannot commit the reward"),
        Session->TryCommitExpeditionResult(*RifleRoute, WeaponRequest, Error), FCommit::Rejected);
    TestEqual(TEXT("The wrong run ID cannot commit the reward"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, WrongRun, Error), FCommit::Rejected);
    TestEqual(TEXT("A different weapon cannot be substituted for the mission reward"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, WrongWeapon, Error), FCommit::Rejected);
    Profile->SetTestWriteFailure(true);
    TestEqual(TEXT("An unsuccessful profile write leaves the reward pending"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, WeaponRequest, Error), FCommit::FailedUnchanged);
    TestFalse(TEXT("Failed extraction does not grant in-memory ownership"), Profile->GetUnlockedWeaponIds().Contains(ShotgunId));
    Profile->SetTestWriteFailure(false);
    Profile->SetTestReadbackUnavailable(true);
    TestEqual(TEXT("Unavailable read-back keeps extraction uncertain"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, WeaponRequest, Error), FCommit::Uncertain);
    TestFalse(TEXT("Uncertain extraction cannot return to Camp"), Session->CanReturn(*ShotgunRoute));
    TestFalse(TEXT("Uncertain extraction does not publish ownership"), Profile->GetUnlockedWeaponIds().Contains(ShotgunId));
    Profile->SetTestReadbackUnavailable(false);
    Profile->SetTestWriteFailure(true);
    TestEqual(TEXT("Retry adopts the already-written reward even when another write cannot run"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, WeaponRequest, Error), FCommit::Applied);
    TestTrue(TEXT("Only the committed reward becomes owned"),
        Profile->GetUnlockedWeaponIds().Contains(ShotgunId) && !Profile->GetUnlockedWeaponIds().Contains(RifleId));
    TestNotNull(TEXT("A managed return requires a full result for the Camp screen"),
        Session->GetVerifiedExpeditionReceipt(*ShotgunRoute, Claim.RunId));
    TestTrue(TEXT("Extraction preserves the confirmed pistol slot"),
        Profile->GetConfirmedLoadout().Slot1 == TEXT("Pistol") && Profile->GetConfirmedLoadout().Slot2.IsNone());
    TestEqual(TEXT("Repeated commit acknowledges the same unlock without writing again"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, WeaponRequest, Error), FCommit::AlreadyApplied);
    Profile->SetTestWriteFailure(false);

    Session->SetNextDispatchForTest([](UWorld&, const TSoftObjectPtr<UWorld>&, const FString&) { return false; });
    TestFalse(TEXT("Return dispatch can fail after the extraction commit"), Session->RequestReturn(*ShotgunRoute, Error));
    TestTrue(TEXT("A failed Camp return retains ownership and permits retry"),
        Profile->GetUnlockedWeaponIds().Contains(ShotgunId) && Session->CanReturn(*ShotgunRoute));
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestTrue(TEXT("Retry return to the original Camp"), Session->RequestReturn(*ShotgunRoute, Error));
    Session->HandlePostLoadMap(Camp);
    TestTrue(TEXT("A loaded Camp without possession has a deadline"), Session->AcknowledgementTicker.IsValid());
    Session->ExpireLoadedWorldAcknowledgement(Camp, Claim.RunId, UGirlSaviorExpeditionSessionSubsystem::EPhase::ReturnPending);
    TestFalse(TEXT("Missing Camp receiver retires travel ownership"), Session->IsReturnPendingFrom(*ShotgunRoute));
    TestTrue(TEXT("An unacknowledged return preserves the durable result for a later Camp opening"),
        Profile->GetCampaignSave()->GetPendingExpeditionResult()
        && Profile->GetCampaignSave()->GetPendingExpeditionResult()->RunId == Claim.RunId);
    Session->NotifyCampReady(*Camp);
    auto* Campaign = Profile->GetCampaignSave();
    TestEqual(TEXT("Camp acknowledges the displayed full result"),
        Campaign->TryAcknowledgeExpeditionResult(*Claim.WeaponTable, Profile->GetCampaignId(), Claim.RunId, Error), FCommit::Applied);
    TestFalse(TEXT("An already-owned route without resource loot stays unavailable"),
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));

    ShotgunSearch->CombatLootProfile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    const FGuid FirstRunId = Claim.RunId;
    Session->SetNextDispatchForTest(CaptureDispatch);
    if (!TestNotNull(TEXT("The replay fixture uses the valid material catalog"), ShotgunSearch->CombatLootProfile.Get())
        || !TestTrue(TEXT("An owned route with resource loot can be launched"),
            Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error))
        || !TestTrue(TEXT("The same route admits a new resources-only run"),
            Session->ClaimLaunch(*ShotgunRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Claimed
            && Claim.RunId != FirstRunId && Claim.bReplayForResources)
        || !TestTrue(TEXT("Commit replay admission"), Session->CommitLaunch(*ShotgunRoute, Claim.RunId, Error)))
    {
        return false;
    }
    WeaponRequest.RunId = Claim.RunId;
    TestEqual(TEXT("A replay cannot submit a duplicate weapon"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, WeaponRequest, Error), FCommit::Rejected);
    FGirlSaviorExpeditionSettlementRequest ReplayRequest;
    ReplayRequest.RunId = Claim.RunId;
    ReplayRequest.MissionId = Claim.MissionId;
    ReplayRequest.MissionName = Claim.MissionSpec.DisplayName;
    ReplayRequest.RunType = EGirlSaviorExpeditionResultRunType::ResourceReplay;
    ReplayRequest.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    ReplayRequest.Objective = {TEXT("ClearRequiredEnemies"), EGirlSaviorExpeditionObjectiveKind::CombatClear, true, 1, 1};
    ReplayRequest.Experience = {true, Claim.PermanentBuild.StartingExperience,
        {1, Claim.PermanentBuild.ExperienceRules.ExperiencePerObjective}, Claim.PermanentBuild.ExperienceRules};
    auto& MaterialRow = ReplayRequest.BagRows.AddDefaulted_GetRef();
    MaterialRow.MaterialId = ShotgunSearch->CombatLootProfile->OrdinaryMaterialId;
    MaterialRow.OriginalCount = 2;
    MaterialRow.DisplayName = FText::FromName(MaterialRow.MaterialId);
    TestEqual(TEXT("A resources-only settlement commits"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, ReplayRequest, Error), FCommit::Applied);
    TestEqual(TEXT("Retrying that settlement does not add the materials again"),
        Session->TryCommitExpeditionResult(*ShotgunRoute, ReplayRequest, Error), FCommit::AlreadyApplied);
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestTrue(TEXT("Return from the resource replay"), Session->RequestReturn(*ShotgunRoute, Error));
    Session->NotifyCampReady(*Camp);

    TestEqual(TEXT("Acknowledge the replay report"),
        Campaign->TryAcknowledgeExpeditionResult(*Claim.WeaponTable, Profile->GetCampaignId(), Claim.RunId, Error), FCommit::Applied);
    if (!TestTrue(TEXT("Select the other search"), Draft.SelectMission(RifleSearch->MissionId, *CampDefinition, Error)))
    {
        return false;
    }
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestTrue(TEXT("The unowned rifle search can be launched"), Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));
    TestTrue(TEXT("Rifle selection dispatches the rifle destination"), DispatchedMap == OtherMap);
    TestTrue(TEXT("Expected rifle world can claim its different launch"),
        Session->ClaimLaunch(*RifleRoute, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Claimed
        && Claim.MissionSpec.RewardWeaponId == RifleId);
    TestTrue(TEXT("Commit the final mission setup"), Session->CommitLaunch(*RifleRoute, Claim.RunId, Error));
    TestEqual(TEXT("Legacy storage fixture records a historical credit-only receipt"),
        Campaign->TryCommitLegacyExtractedWeapon(*Claim.WeaponTable, Profile->GetCampaignId(), Claim.RunId,
            Claim.MissionId, RifleId, Error), FCommit::Applied);
    TestEqual(TEXT("Identical historical credit replays exactly once"),
        Campaign->TryCommitLegacyExtractedWeapon(*Claim.WeaponTable, Profile->GetCampaignId(), Claim.RunId,
            Claim.MissionId, RifleId, Error), FCommit::AlreadyApplied);
    TestFalse(TEXT("A historical credit-only receipt cannot authorize a managed return"), Session->CanReturn(*RifleRoute));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHuntSessionTest, "GirlSavior.Expeditions.Session.Hunt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHuntSessionTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSessionTests;
    using FCommit = EGirlSaviorCampaignCommitResult;
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Saved Camp definition"), SavedCamp))
    {
        return false;
    }

    auto* CampDefinition = DuplicateObject(SavedCamp, GetTransientPackage());
    auto* Catalog = NewObject<UGirlSaviorExpeditionCatalog>(CampDefinition);
    CampDefinition->ExpeditionCatalog = Catalog;
    auto* Hunt = NewObject<UGirlSaviorExpeditionDefinition>(Catalog);
    Hunt->Mode = EGirlSaviorExpeditionMode::Hunt;
    Hunt->MissionId = TEXT("Hunt.Stonebreaker");
    Hunt->DisplayName = FText::FromString(TEXT("Stonebreaker Hunt"));
    Hunt->Description = FText::FromString(TEXT("Defeat the marked Stonebreaker."));
    Hunt->LocationIcon = NewObject<UTexture2D>(Hunt);
    Hunt->DestinationMap = SavedCamp->ExpeditionMap;
    Hunt->CombatLootProfile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    Hunt->EnemyRoles = { EGirlSaviorEnemyRole::Pursuer, EGirlSaviorEnemyRole::Stonebreaker };
    Hunt->Rooms = {
        { TEXT("Hunt.Entry"), EGirlSaviorExpeditionRoomRule::PassThrough },
        { TEXT("Hunt.Arena"), EGirlSaviorExpeditionRoomRule::DefeatMarkedElite },
        { TEXT("Hunt.Exit"), EGirlSaviorExpeditionRoomRule::PassThrough }
    };
    const FName Liora(TEXT("Liora"));
    const FName TargetId(TEXT("Hunt.Stonebreaker.Target"));
    Hunt->Hunt.RequiredRescuedHeroineId = Liora;
    Hunt->Hunt.TargetInstanceId = TargetId;
    Hunt->Hunt.TargetRole = EGirlSaviorEnemyRole::Stonebreaker;
    Hunt->Hunt.TargetDisplayName = FText::FromString(TEXT("Stonebreaker"));
    Hunt->Hunt.EliteKillAwards = {{TEXT("HardenedCore"), 2}};
    Hunt->Hunt.ObjectiveAwards = {{TEXT("HardenedCore"), 2}};
    Catalog->Expeditions.Add(Hunt);

    FText Error;
    FGirlSaviorExpeditionSpec Spec;
    if (!TestTrue(TEXT("A test catalog resolves an authored Hunt"), CampDefinition->ResolveExpedition(Hunt->MissionId, Spec, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    Hunt->Hunt.RequiredRescuedHeroineId = TEXT("UnknownHeroine");
    TestFalse(TEXT("The prerequisite must resolve to the Camp roster"),
        CampDefinition->ResolveExpedition(Hunt->MissionId, Spec, Error));
    Hunt->Hunt.RequiredRescuedHeroineId = Liora;
    auto InvalidSpec = Spec;
    InvalidSpec.Rooms[0].Rule = EGirlSaviorExpeditionRoomRule::DefeatMarkedElite;
    TestFalse(TEXT("A second target gate invalidates the Hunt"), InvalidSpec.ValidateHunt(Error));
    InvalidSpec = Spec;
    InvalidSpec.Hunt.TargetInstanceId = InvalidSpec.Rooms[1].RoomId;
    TestFalse(TEXT("The target cannot reuse the room ID"), InvalidSpec.ValidateHunt(Error));
    InvalidSpec = Spec;
    InvalidSpec.Hunt.TargetInstanceId = TEXT("Hunt Stonebreaker");
    TestFalse(TEXT("The target ID must be admissible as an elite reward source"), InvalidSpec.ValidateHunt(Error));
    InvalidSpec = Spec;
    InvalidSpec.Hunt.EliteKillAwards[0].MaterialId = TEXT("MissingMaterial");
    TestFalse(TEXT("The target award needs a known material row"), InvalidSpec.ValidateHunt(Error));
    InvalidSpec = Spec;
    InvalidSpec.Mode = EGirlSaviorExpeditionMode::CombatClear;
    TestFalse(TEXT("Hunt data is exclusive to Hunts"), InvalidSpec.ValidateHunt(Error));

    auto* Instance = NewObject<UGameInstance>();
    auto* Session = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), false, true);
    Session->SetWeaponProfileForTest(Profile);
    UWorld* Camp = MakeSessionWorld(*Instance, CampDefinition->CampMap);
    UWorld* Route = MakeSessionWorld(*Instance, Hunt->DestinationMap);
    ON_SCOPE_EXIT
    {
        for (UWorld* World : { Camp, Route })
        {
            if (World)
            {
                World->DestroyWorld(false);
            }
        }
    };
    FGirlSaviorCampPreparation Draft;
    Draft.Begin(*CampDefinition);
    if (!TestNotNull(TEXT("Camp world"), Camp) || !TestNotNull(TEXT("Hunt world"), Route)
        || !TestTrue(TEXT("The locked Hunt can be selected for inspection"), Draft.SelectMission(Hunt->MissionId, *CampDefinition, Error)))
    {
        return false;
    }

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
    TestFalse(TEXT("A fresh campaign cannot launch Hunt"),
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));
    auto* Campaign = Profile->GetCampaignSave();
    const FGuid CampaignId = Profile->GetCampaignId();
    if (!TestNotNull(TEXT("Campaign save"), Campaign)
        || !TestTrue(TEXT("Use isolated support override"), Campaign->SetRescuedHeroineIdsForTests(CampaignId, {Liora})))
    {
        return false;
    }
    TestFalse(TEXT("Support-only availability cannot launch Hunt"),
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));
    TestTrue(TEXT("Locked Hunts never dispatch"), DispatchedMap.IsNull());

    FGirlSaviorRescueObjectiveReceipt Rescue;
    Rescue.RunId = FGuid::NewGuid();
    Rescue.MissionId = TEXT("Rescue.Liora");
    Rescue.HeroineId = Liora;
    Rescue.Awards = {{TEXT("HardenedCore"), 1}};
    FGirlSaviorRescueObjectiveReceipt VerifiedRescue;
    Profile->SetTestReadbackUnavailable(true);
    TestEqual(TEXT("An unverified rescue stays uncertain"), Campaign->TryCommitRescueObjective(
        *CampDefinition->WeaponTable, CampaignId, Rescue, VerifiedRescue, Error), FCommit::Uncertain);
    TestFalse(TEXT("An uncertain rescue is not published"), Campaign->HasCommittedHeroineRescue(CampaignId, Liora));
    TestFalse(TEXT("An unverified rescue cannot launch Hunt"),
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));
    Profile->SetTestReadbackUnavailable(false);
    if (!TestEqual(TEXT("Verify the committed rescue"), Campaign->TryCommitRescueObjective(
        *CampDefinition->WeaponTable, CampaignId, Rescue, VerifiedRescue, Error), FCommit::Applied))
    {
        return false;
    }
    TestTrue(TEXT("A rescue receipt grants access before any ending"), Campaign->HasCommittedHeroineRescue(CampaignId, Liora));
    TestFalse(TEXT("The same receipt gives no access under a foreign campaign identity"),
        Campaign->HasCommittedHeroineRescue(FGuid::NewGuid(), Liora));
    TestFalse(TEXT("The same receipt does not verify a different heroine"),
        Campaign->HasCommittedHeroineRescue(CampaignId, TEXT("Ida")));

    if (!TestTrue(TEXT("A verified rescue admits the Hunt"),
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error)))
    {
        return false;
    }
    TestTrue(TEXT("Launch dispatches the authored map"), DispatchedMap == Hunt->DestinationMap);
    Hunt->Hunt.TargetInstanceId = TEXT("Changed.After.Dispatch");
    FGirlSaviorExpeditionLaunch Claim;
    if (!TestEqual(TEXT("Authored destination claims the Hunt"), Session->ClaimLaunch(*Route, Options, Claim, Error),
        EGirlSaviorExpeditionClaim::Claimed)
        || !TestTrue(TEXT("Claim retains the requested target and prerequisite"),
            Claim.MissionSpec.Hunt.TargetInstanceId == TargetId && Claim.MissionSpec.Hunt.RequiredRescuedHeroineId == Liora)
        || !TestTrue(TEXT("Commit Hunt setup"), Session->CommitLaunch(*Route, Claim.RunId, Error)))
    {
        return false;
    }
    Hunt->Hunt.TargetInstanceId = TargetId;

    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = Claim.RunId;
    Request.MissionId = Claim.MissionId;
    Request.MissionName = Claim.MissionSpec.DisplayName;
    Request.RunType = EGirlSaviorExpeditionResultRunType::Hunt;
    Request.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    Request.Objective = {TargetId, EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat, false, 0, 1};
    Request.Experience = {true, Claim.PermanentBuild.StartingExperience, {}, Claim.PermanentBuild.ExperienceRules};
    auto InvalidRequest = Request;
    InvalidRequest.Objective.ObjectiveId = TEXT("ClearRequiredEnemies");
    TestEqual(TEXT("A different objective cannot settle a Hunt"),
        Session->TryCommitExpeditionResult(*Route, InvalidRequest, Error), FCommit::Rejected);
    InvalidRequest = Request;
    InvalidRequest.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    TestEqual(TEXT("An incomplete Hunt cannot use the final exit"),
        Session->TryCommitExpeditionResult(*Route, InvalidRequest, Error), FCommit::Rejected);
    if (!TestEqual(TEXT("Early exit settles the incomplete target"),
        Session->TryCommitExpeditionResult(*Route, Request, Error), FCommit::Applied))
    {
        return false;
    }
    Session->SetNextDispatchForTest(CaptureDispatch);
    if (!TestTrue(TEXT("Return to Camp"), Session->RequestReturn(*Route, Error)))
    {
        return false;
    }
    Session->NotifyCampReady(*Camp);
    if (!TestEqual(TEXT("Acknowledge the Hunt report"), Campaign->TryAcknowledgeExpeditionResult(
        *Claim.WeaponTable, CampaignId, Claim.RunId, Error), FCommit::Applied))
    {
        return false;
    }
    const FGuid OriginalRunId = Claim.RunId;
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestTrue(TEXT("A prior Hunt receipt does not consume access"),
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));
    if (!TestTrue(TEXT("A repeat Hunt has its own run and the same target"),
        Session->ClaimLaunch(*Route, Options, Claim, Error) == EGirlSaviorExpeditionClaim::Claimed
        && Claim.RunId != OriginalRunId && Claim.MissionSpec.Hunt.TargetInstanceId == TargetId)
        || !TestTrue(TEXT("The repeated Hunt activates"), Session->CommitLaunch(*Route, Claim.RunId, Error)))
    {
        return false;
    }

    Request.RunId = Claim.RunId;
    Request.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    Request.Objective.bCompleted = true;
    Request.Objective.CurrentCount = 1;
    Request.Experience = {true, Claim.PermanentBuild.StartingExperience,
        {1, Claim.PermanentBuild.ExperienceRules.ExperiencePerObjective}, Claim.PermanentBuild.ExperienceRules};
    const FName CoreId(TEXT("HardenedCore"));
    Request.BagRows.Add({CoreId, 4, {}, FText::FromString(TEXT("Hardened Core"))});
    Profile->SetTestWriteFailure(true);
    TestEqual(TEXT("A failed write leaves a completed Hunt available to retry"),
        Session->TryCommitExpeditionResult(*Route, Request, Error), FCommit::FailedUnchanged);
    TestNull(TEXT("A failed write publishes no receipt"), Session->GetVerifiedExpeditionReceipt(*Route, Claim.RunId));
    Profile->SetTestWriteFailure(false);
    TestEqual(TEXT("A completed Hunt settles at the final exit on retry"),
        Session->TryCommitExpeditionResult(*Route, Request, Error), FCommit::Applied);
    TestEqual(TEXT("An exact Hunt settlement retry cannot credit twice"),
        Session->TryCommitExpeditionResult(*Route, Request, Error), FCommit::AlreadyApplied);
    if (const auto* Receipt = Session->GetVerifiedExpeditionReceipt(*Route, Claim.RunId))
    {
        TestEqual(TEXT("One receipt credits all four carried cores"), Receipt->ResourceCredits.FindRef(CoreId), 4);
    }
    else
    {
        AddError(TEXT("The successful Hunt settlement must have a verified receipt."));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPermanentBuildLaunchTest, "GirlSavior.Progression.Combat.LaunchSnapshot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorPermanentBuildLaunchTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSessionTests;
    using FCommit = EGirlSaviorCampaignCommitResult;
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestTrue(TEXT("The saved Camp supplies weapons and progression offers"),
        SavedCamp && SavedCamp->WeaponTable && SavedCamp->ProgressionRules && SavedCamp->ExpeditionCatalog))
    {
        return false;
    }

    auto* Catalog = DuplicateObject(SavedCamp, GetTransientPackage());
    Catalog->ExpeditionCatalog = DuplicateObject(SavedCamp->ExpeditionCatalog.Get(), Catalog);
    auto* WeaponCard = Catalog->ExpeditionCatalog->Expeditions.FindByPredicate([](const auto& Definition)
        { return Definition && Definition->MissionId == TEXT("WeaponSearch.Shotgun"); });
    if (!TestTrue(TEXT("The saved Camp catalog supplies the shotgun card"), WeaponCard != nullptr))
    {
        return false;
    }
    // This worldless progression test uses the authored policy so committing travel needs no live nav admission.
    *WeaponCard = DuplicateObject(WeaponCard->Get(), Catalog->ExpeditionCatalog.Get());
    (*WeaponCard)->LaunchPolicy = {};

    const auto& Weapons = *Catalog->WeaponTable;
    const auto& Rules = *Catalog->ProgressionRules;
    const FName Pistol = GirlSavior::Weapons::GetStarterWeaponId();
    const FName Shotgun(TEXT("Shotgun"));
    const auto* PistolRow = Weapons.FindRow<FGirlSaviorWeaponRow>(Pistol, TEXT("PermanentBuildLaunchTest"));
    const auto* ShotgunRow = Weapons.FindRow<FGirlSaviorWeaponRow>(Shotgun, TEXT("PermanentBuildLaunchTest"));
    if (!TestTrue(TEXT("Both authored weapon rows exist"), PistolRow && ShotgunRow))
    {
        return false;
    }
    const float AuthoredPistolDamage = PistolRow->DamagePerProjectile;
    const float AuthoredShotgunDamage = ShotgunRow->DamagePerProjectile;
    auto* Instance = NewObject<UGameInstance>();
    auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), true, true);
    FText Error;
    FGirlSaviorWeaponLoadout Loadout;
    Loadout.Slot1 = NAME_None;
    Loadout.Slot2 = Pistol;
    Loadout.Slot3 = Shotgun;
    if (!TestTrue(TEXT("Confirm Pistol in slot two with an empty first slot"), Profile->TryConfirmLoadout(Weapons, Loadout, Error)))
    {
        return false;
    }

    auto* Save = Profile->GetCampaignSave();
    const FGuid CampaignId = Profile->GetCampaignId();
    FGirlSaviorExpeditionSettlementRequest Supply;
    Supply.RunId = FGuid::NewGuid();
    Supply.MissionId = TEXT("WeaponSearch.Shotgun");
    Supply.MissionName = FText::FromString(TEXT("Permanent build fixture"));
    Supply.Objective.ObjectiveId = Shotgun;
    Supply.Experience = {true, 0, {60, 0}, Rules.ExperienceRules};
    TSet<FName> MaterialIds;
    for (const auto& Offer : Rules.PurchaseOffers)
    {
        if (!GirlSavior::Progression::IsPilotPurchase(Offer.Upgrade, Offer.WeaponId))
        {
            continue;
        }
        for (const auto& Material : Offer.Cost)
        {
            MaterialIds.Add(Material.MaterialId);
            auto& BagRow = Supply.BagRows.AddDefaulted_GetRef();
            BagRow.MaterialId = Material.MaterialId;
            BagRow.OriginalCount = Material.Count;
            BagRow.DisplayName = FText::FromName(Material.MaterialId);
        }
    }
    if (!TestEqual(TEXT("Bank level two and stock in the isolated profile"),
            Save->TryCommitExpeditionResult(Weapons, CampaignId, Supply, MaterialIds, Error), FCommit::Applied)
        || !TestEqual(TEXT("Close the funding report"),
            Save->TryAcknowledgeExpeditionResult(Weapons, CampaignId, Supply.RunId, Error), FCommit::Applied))
    {
        return false;
    }

    UWorld* Camp = MakeSessionWorld(*Instance, Catalog->CampMap);
    FGirlSaviorCampPreparation Draft;
    Draft.Begin(*Catalog);
    FGirlSaviorExpeditionSpec Spec;
    if (!TestTrue(TEXT("The ordinary Camp Table resolves its weapon search"), Camp
        && Catalog->ResolveExpedition(Supply.MissionId, Spec, Error)))
    {
        if (Camp) { Camp->DestroyWorld(false); }
        return false;
    }
    UWorld* Route = MakeSessionWorld(*Instance, Spec.DestinationMap);
    ON_SCOPE_EXIT
    {
        if (Route) { Route->DestroyWorld(false); }
        Camp->DestroyWorld(false);
    };
    if (!TestNotNull(TEXT("The synthetic destination can claim Camp travel"), Route)
        || !TestTrue(TEXT("Select the saved search through the Camp draft"), Draft.SelectMission(Supply.MissionId, *Catalog, Error)))
    {
        return false;
    }

    FString Options;
    const auto Queue = [&](UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        Session.SetWeaponProfileForTest(Profile);
        Session.SetNextDispatchForTest([&Options](UWorld&, const TSoftObjectPtr<UWorld>&, const FString& LaunchOptions)
        {
            Options = TEXT("?") + LaunchOptions;
            return true;
        });
        return Draft.RequestExpeditionLaunch(*Camp, *Catalog, Session, Error);
    };
    auto* BeforePurchase = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    if (!TestTrue(TEXT("Queue a level-two launch before purchasing"), Queue(*BeforePurchase)))
    {
        return false;
    }
    for (const auto& Offer : Rules.PurchaseOffers)
    {
        if (!GirlSavior::Progression::IsPilotPurchase(Offer.Upgrade, Offer.WeaponId))
        {
            continue;
        }
        const FGirlSaviorProgressionPurchaseRequest Purchase{
            CampaignId, FGuid::NewGuid(), Offer.Upgrade, Offer.WeaponId, 0, Offer.Cost
        };
        if (!TestEqual(TEXT("Buy the authored rank through the verified campaign"),
            Save->TryCommitProgressionPurchase(Weapons, Rules, Purchase, Error), FCommit::Applied))
        {
            return false;
        }
    }
    FGirlSaviorExpeditionLaunch Before;
    if (!TestEqual(TEXT("Claim the launch queued before purchase"),
        BeforePurchase->ClaimLaunch(*Route, Options, Before, Error), EGirlSaviorExpeditionClaim::Claimed))
    {
        return false;
    }
    TestEqual(TEXT("Buying after dispatch leaves the older frozen shot unchanged"),
        Before.WeaponSlots[1].Row.DamagePerProjectile, AuthoredPistolDamage);
    TestEqual(TEXT("Level two without a purchased rank leaves maximum health at the authored value"),
        Before.PermanentBuild.MaximumHealthMultiplier, 1.0);

    auto* AfterPurchase = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    FGirlSaviorExpeditionLaunch After;
    if (!TestTrue(TEXT("Queue a launch from the same campaign after purchasing"), Queue(*AfterPurchase))
        || !TestEqual(TEXT("Claim the new launch"),
            AfterPurchase->ClaimLaunch(*Route, Options, After, Error), EGirlSaviorExpeditionClaim::Claimed))
    {
        return false;
    }
    TestTrue(TEXT("Pistol damage increases by five percent in slot two"),
        FMath::IsNearlyEqual(After.WeaponSlots[1].Row.DamagePerProjectile, AuthoredPistolDamage * 1.05f));
    TestTrue(TEXT("The new launch freezes the verified health bonus and the same banked XP"),
        FMath::IsNearlyEqual(After.PermanentBuild.MaximumHealthMultiplier, 1.05, 0.0001)
        && After.PermanentBuild.StartingExperience == 60
        && After.PermanentBuild.StartingExperience == Before.PermanentBuild.StartingExperience);
    TestTrue(TEXT("The copied loadout keeps the hole and the shotgun damage"),
        After.WeaponSlots[0].WeaponId.IsNone() && After.WeaponSlots[2].Row.DamagePerProjectile == AuthoredShotgunDamage);
    TestEqual(TEXT("The weapon table remains authored"), PistolRow->DamagePerProjectile, AuthoredPistolDamage);

    FGirlSaviorExpeditionSettlementRequest Return;
    Return.RunId = After.RunId;
    Return.MissionId = After.MissionId;
    Return.MissionName = After.MissionSpec.DisplayName;
    Return.RunType = EGirlSaviorExpeditionResultRunType::ResourceReplay;
    Return.Objective = {TEXT("ClearRequiredEnemies"), EGirlSaviorExpeditionObjectiveKind::CombatClear, false, 0, 1};
    Return.Experience = {true, After.PermanentBuild.StartingExperience, {}, After.PermanentBuild.ExperienceRules};
    AfterPurchase->SetNextDispatchForTest([](UWorld&, const TSoftObjectPtr<UWorld>&, const FString&) { return true; });
    if (!TestTrue(TEXT("Admit the purchased run"), AfterPurchase->CommitLaunch(*Route, After.RunId, Error))
        || !TestEqual(TEXT("Settle its early exit"), AfterPurchase->TryCommitExpeditionResult(*Route, Return, Error), FCommit::Applied)
        || !TestTrue(TEXT("Return to the same Camp session"), AfterPurchase->RequestReturn(*Route, Error)))
    {
        return false;
    }
    AfterPurchase->NotifyCampReady(*Camp);

    Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), true, true);
    FGirlSaviorExpeditionLaunch RankZero;
    if (!TestTrue(TEXT("Confirm the same loadout and depart on a fresh isolated campaign"),
            Profile->TryConfirmLoadout(Weapons, Loadout, Error) && Profile->GetCampaignId() != CampaignId && Queue(*AfterPurchase))
        || !TestEqual(TEXT("Claim the next launch using the same session owner"),
            AfterPurchase->ClaimLaunch(*Route, Options, RankZero, Error), EGirlSaviorExpeditionClaim::Claimed))
    {
        return false;
    }
    TestTrue(TEXT("The next campaign receives only its own XP and unmodified stats"),
        RankZero.PermanentBuild.StartingExperience == 0 && RankZero.PermanentBuild.MaximumHealthMultiplier == 1.0
        && RankZero.WeaponSlots[1].Row.DamagePerProjectile == AuthoredPistolDamage);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorReconnaissanceLaunchAccessTest, "GirlSavior.Expeditions.Reconnaissance.LaunchAccess",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorReconnaissanceLaunchAccessTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSessionTests;
    using ECommit = EGirlSaviorCampaignCommitResult;
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestTrue(TEXT("Saved Camp supplies the weapon table and progression rules"),
        SavedCamp && SavedCamp->WeaponTable && SavedCamp->ProgressionRules && SavedCamp->ExpeditionCatalog))
    {
        return false;
    }

    auto* CampDefinition = DuplicateObject(SavedCamp, GetTransientPackage());
    auto* Catalog = NewObject<UGirlSaviorExpeditionCatalog>(CampDefinition);
    CampDefinition->ExpeditionCatalog = Catalog;
    const FName Start = Catalog->GetStartingRegionId();
    const FName Borderland(TEXT("Abyss.Borderland"));
    const FName Other(TEXT("Abyss.Other"));
    const FName ShotgunMission(TEXT("WeaponSearch.Shotgun"));
    FGirlSaviorExpeditionRegionDefinition StartRegion;
    StartRegion.RegionId = Start;
    StartRegion.DisplayName = FText::FromName(Start);
    StartRegion.NeighborRegionIds = {Borderland, Other};
    FGirlSaviorExpeditionRegionDefinition BorderlandRegion;
    BorderlandRegion.RegionId = Borderland;
    BorderlandRegion.DisplayName = FText::FromName(Borderland);
    BorderlandRegion.NeighborRegionIds = {Start};
    FGirlSaviorExpeditionRegionDefinition OtherRegion = BorderlandRegion;
    OtherRegion.RegionId = Other;
    OtherRegion.DisplayName = FText::FromName(Other);
    Catalog->Regions = {StartRegion, BorderlandRegion, OtherRegion};

    FText Error;
    FGirlSaviorExpeditionSpec SavedSearch;
    if (!TestTrue(TEXT("The saved search supplies an existing destination package"),
        SavedCamp->ResolveExpedition(ShotgunMission, SavedSearch, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    auto* ClosedSearch = MakeWeaponSearch(*Catalog, ShotgunMission, SavedSearch.RewardWeaponId, SavedSearch.DestinationMap);
    ClosedSearch->RegionId = Borderland;

    auto* Survey = NewObject<UGirlSaviorExpeditionDefinition>(Catalog);
    Survey->MissionId = TEXT("Reconnaissance.LaunchFixture");
    Survey->DisplayName = FText::FromName(Survey->MissionId);
    Survey->Description = FText::FromString(TEXT("Visit both landmarks and extract the map."));
    Survey->LocationIcon = ClosedSearch->LocationIcon;
    Survey->EnemyRoles = {EGirlSaviorEnemyRole::Pursuer};
    Survey->DestinationMap = SavedSearch.DestinationMap;
    Survey->Mode = EGirlSaviorExpeditionMode::Reconnaissance;
    Survey->RegionId = Start;
    Survey->Rooms = {
        {TEXT("Entry"), EGirlSaviorExpeditionRoomRule::PassThrough},
        {TEXT("Hall"), EGirlSaviorExpeditionRoomRule::PassThrough},
        {TEXT("Survey"), EGirlSaviorExpeditionRoomRule::PassThrough}
    };
    Survey->Reconnaissance.TargetRegionId = Borderland;
    Survey->Reconnaissance.ObjectiveId = TEXT("Survey.Objective");
    Survey->Reconnaissance.FirstLandmarkId = TEXT("Survey.First");
    Survey->Reconnaissance.SecondLandmarkId = TEXT("Survey.Second");
    Survey->Reconnaissance.MapFindInstanceId = TEXT("Survey.Map");
    Catalog->Expeditions.Add(Survey);

    FGirlSaviorExpeditionSelection ClosedSelection;
    FGirlSaviorExpeditionSelection SurveySelection;
    const auto ResolveSelection = [&](const UGirlSaviorExpeditionDefinition& Definition, FGirlSaviorExpeditionSelection& Selection)
    {
        Selection.MissionDefinition = FSoftObjectPath(&Definition);
        Selection.ProgressionRules = CampDefinition->ProgressionRules;
        return CampDefinition->ResolveExpedition(Definition.MissionId, Selection.Mission, Error);
    };
    if (!TestTrue(TEXT("The closed destination and survey resolve statically"),
        ResolveSelection(*ClosedSearch, ClosedSelection) && ResolveSelection(*Survey, SurveySelection)))
    {
        AddError(Error.ToString());
        return false;
    }

    auto* Instance = NewObject<UGameInstance>();
    auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), false, true);
    auto* Session = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    Session->SetWeaponProfileForTest(Profile);
    UWorld* Camp = MakeSessionWorld(*Instance, CampDefinition->CampMap);
    if (!TestNotNull(TEXT("The isolated Camp has the saved Camp package identity"), Camp))
    {
        return false;
    }
    ON_SCOPE_EXIT { Camp->DestroyWorld(false); };

    int32 DispatchCount = 0;
    TSoftObjectPtr<UWorld> DispatchedMap;
    FString DispatchedOptions;
    const auto CaptureDispatch = [&](UWorld&, const TSoftObjectPtr<UWorld>& Destination, const FString& Options)
    {
        ++DispatchCount;
        DispatchedMap = Destination;
        DispatchedOptions = TEXT("?") + Options;
        return true;
    };
    const auto Request = [&](UGirlSaviorExpeditionSessionSubsystem& Receiver, const FGirlSaviorExpeditionSelection& Offered)
    {
        Receiver.SetNextDispatchForTest(CaptureDispatch);
        Error = FText::GetEmpty();
        return Receiver.RequestIsolatedMapLaunch(*Camp, *CampDefinition, [&](FGirlSaviorExpeditionSelection& Selected, FText&)
        {
            Selected = Offered;
            return true;
        }, Error);
    };

    FGirlSaviorCampPreparation Draft;
    Draft.Begin(*CampDefinition);
    if (!TestTrue(TEXT("Select the closed destination for inspection"),
        Draft.SelectMission(ClosedSearch->MissionId, *CampDefinition, Error)))
    {
        return false;
    }
    Session->SetNextDispatchForTest(CaptureDispatch);
    TestFalse(TEXT("The preparation draft cannot launch a closed-region card"),
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *Session, Error));
    TestFalse(TEXT("A direct request cannot launch the same closed-region card"), Request(*Session, ClosedSelection));
    auto ForgedSource = ClosedSelection;
    ForgedSource.Mission.RegionId = Start;
    TestFalse(TEXT("A caller cannot make a closed mission appear to originate in Start"), Request(*Session, ForgedSource));
    TestFalse(TEXT("A direct request cannot launch the survey at Table I"), Request(*Session, SurveySelection));
    TestEqual(TEXT("No locked or forged request reaches dispatch"), DispatchCount, 0);

    auto* Campaign = Profile->GetCampaignSave();
    const FGuid CampaignId = Profile->GetCampaignId();
    const auto* TableOffer = GirlSavior::CampConstruction::FindCampConstructionOffer(EGirlSaviorCampBuilding::ExpeditionTable);
    if (!TestTrue(TEXT("The isolated campaign loaded and the Table upgrade has an authored offer"),
        Campaign && CampaignId.IsValid() && TableOffer))
    {
        return false;
    }
    FGirlSaviorRescueObjectiveReceipt Rescue;
    Rescue.RunId = FGuid::NewGuid();
    Rescue.MissionId = TEXT("Rescue.Liora");
    Rescue.HeroineId = TEXT("Liora");
    Rescue.Awards = {{TEXT("HardenedCore"), 1}};
    FGirlSaviorRescueObjectiveReceipt VerifiedRescue;
    FGirlSaviorExpeditionReceipt Supply;
    Supply.RunId = FGuid::NewGuid();
    Supply.MissionId = TEXT("ResourceGathering.Weapon");
    Supply.Outcome = EGirlSaviorExpeditionOutcome::Extracted;
    TSet<FName> MaterialIds;
    for (const auto& Cost : TableOffer->Cost)
    {
        Supply.ResourceCredits.Add(Cost.MaterialId, Cost.Count);
        MaterialIds.Add(Cost.MaterialId);
    }
    const FGirlSaviorCampConstructionPurchaseRequest BuyTable{
        CampaignId, FGuid::NewGuid(), TableOffer->Building, TableOffer->RequiredCurrentLevel, TableOffer->TargetLevel, TableOffer->Cost
    };
    if (!TestEqual(TEXT("Record the prerequisite rescue"),
            Campaign->TryCommitRescueObjective(*CampDefinition->WeaponTable, CampaignId, Rescue, VerifiedRescue, Error), ECommit::Applied)
        || !TestEqual(TEXT("Fund the upgrade through a verified receipt"),
            Campaign->TryCommitLegacyExpeditionCredits(*CampDefinition->WeaponTable, CampaignId, Supply, MaterialIds, Error), ECommit::Applied)
        || !TestEqual(TEXT("Buy Table II on the same campaign"), Campaign->TryCommitCampConstructionPurchase(*CampDefinition, BuyTable, Error),
            ECommit::Applied))
    {
        AddError(Error.ToString());
        return false;
    }

    FGirlSaviorExpeditionSpec SavedRifle;
    if (!TestTrue(TEXT("A second saved expedition supplies a distinct existing map"),
        SavedCamp->ResolveExpedition(TEXT("WeaponSearch.AssaultRifle"), SavedRifle, Error)
        && SavedRifle.DestinationMap != Survey->DestinationMap))
    {
        AddError(Error.ToString());
        return false;
    }
    auto* OpenSearch = MakeWeaponSearch(*Catalog, SavedRifle.MissionId, SavedRifle.RewardWeaponId, SavedRifle.DestinationMap);
    FGirlSaviorExpeditionSelection OpenSelection;
    if (!TestTrue(TEXT("The starting-region search resolves for either campaign"), ResolveSelection(*OpenSearch, OpenSelection)))
    {
        AddError(Error.ToString());
        return false;
    }

    auto SwappedTarget = SurveySelection;
    SwappedTarget.Mission.Reconnaissance.TargetRegionId = Other;
    TestFalse(TEXT("A different closed neighbor cannot replace the authored survey target"), Request(*Session, SwappedTarget));
    auto SwappedDestination = SurveySelection;
    SwappedDestination.Mission.DestinationMap = SavedRifle.DestinationMap;
    TestFalse(TEXT("A different existing map cannot replace the authored survey destination"), Request(*Session, SwappedDestination));
    TestEqual(TEXT("Neither mutated survey reaches dispatch at Table II"), DispatchCount, 0);

    auto* StaleSession = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    StaleSession->SetWeaponProfileForTest(Profile);
    const auto RotateCampaign = [&](FGirlSaviorExpeditionSelection& Selection, FText& SelectionError)
    {
        Selection = OpenSelection;
        Campaign->Deinitialize();
        Campaign->SetStorageForTests(MakeGirlSaviorMemoryCampaignSlotStorage(), FGuid::NewGuid(), false);
        return Campaign->EnsureCampaignLoaded(*CampDefinition->WeaponTable, SelectionError) == EGirlSaviorCampaignLoadStatus::Ready;
    };
    if (!TestTrue(TEXT("The unchanged survey dispatches at Table II"), Request(*Session, SurveySelection)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Only the untampered survey dispatches to the authored map"),
        DispatchCount == 1 && DispatchedMap == Survey->DestinationMap);

    UWorld* Destination = MakeSessionWorld(*Instance, DispatchedMap);
    if (!TestNotNull(TEXT("The isolated destination has the dispatched map identity"), Destination))
    {
        return false;
    }
    ON_SCOPE_EXIT { Destination->DestroyWorld(false); };
    Supply.RunId = FGuid::NewGuid();
    if (!TestEqual(TEXT("A verified write advances the generation during travel"),
        Campaign->TryCommitLegacyExpeditionCredits(*CampDefinition->WeaponTable, CampaignId, Supply, MaterialIds, Error), ECommit::Applied))
    {
        return false;
    }
    FGirlSaviorExpeditionLaunch ClaimedLaunch;
    if (!TestEqual(TEXT("The destination still claims the frozen launch after an unrelated verified write"),
        Session->ClaimLaunch(*Destination, DispatchedOptions, ClaimedLaunch, Error), EGirlSaviorExpeditionClaim::Claimed))
    {
        return false;
    }
    Supply.RunId = FGuid::NewGuid();
    Profile->SetTestReadbackUnavailable(true);
    const auto UnverifiedWrite = Campaign->TryCommitLegacyExpeditionCredits(
        *CampDefinition->WeaponTable, CampaignId, Supply, MaterialIds, Error);
    TestEqual(TEXT("The later write stays uncertain before destination commit"), UnverifiedWrite, ECommit::Uncertain);
    TestFalse(TEXT("The claiming world cannot commit while the save outcome is uncertain"),
        Session->CommitLaunch(*Destination, ClaimedLaunch.RunId, Error));
    Profile->SetTestReadbackUnavailable(false);
    TestEqual(TEXT("Reconcile the same write before retrying destination admission"),
        Campaign->TryCommitLegacyExpeditionCredits(*CampDefinition->WeaponTable, CampaignId, Supply, MaterialIds, Error), ECommit::Applied);
    TestTrue(TEXT("The claiming world commits after the unrelated write is verified"),
        Session->CommitLaunch(*Destination, ClaimedLaunch.RunId, Error));

    TestTrue(TEXT("Prepare the starting-region card during the original Table visit"),
        Draft.SelectMission(OpenSearch->MissionId, *CampDefinition, Error));
    StaleSession->SetNextDispatchForTest(CaptureDispatch);
    TestFalse(TEXT("A campaign replaced during selection cannot launch the stale starting-region card"),
        StaleSession->RequestIsolatedMapLaunch(*Camp, *CampDefinition, RotateCampaign, Error));
    TestTrue(TEXT("The callback verified a different campaign and did not dispatch"),
        Profile->GetCampaignId().IsValid() && Profile->GetCampaignId() != CampaignId && DispatchCount == 1);
    StaleSession->SetNextDispatchForTest(CaptureDispatch);
    TestFalse(TEXT("An old Table visit cannot launch a card available on the replacement campaign"),
        Draft.RequestExpeditionLaunch(*Camp, *CampDefinition, *StaleSession, Error, CampaignId));
    TestEqual(TEXT("The stale visit did not dispatch"), DispatchCount, 1);
    return true;
}
#endif
