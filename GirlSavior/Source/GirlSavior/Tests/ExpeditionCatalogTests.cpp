#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

namespace
{
UGirlSaviorExpeditionDefinition* MakeWeaponSearch(FName MissionId, FName RewardWeaponId, const TCHAR* MapPath)
{
    auto* Expedition = NewObject<UGirlSaviorExpeditionDefinition>();
    Expedition->MissionId = MissionId;
    Expedition->DisplayName = FText::FromName(MissionId);
    Expedition->Description = FText::FromString(TEXT("Pick up the weapon and extract."));
    Expedition->LocationIcon = NewObject<UTexture2D>(Expedition);
    Expedition->EnemyRoles = {EGirlSaviorEnemyRole::Pursuer, EGirlSaviorEnemyRole::Shooter};
    Expedition->DestinationMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(MapPath));
    Expedition->RewardWeaponId = RewardWeaponId;
    Expedition->Rooms = {
        {TEXT("Entry"), EGirlSaviorExpeditionRoomRule::PassThrough},
        {TEXT("Hall"), EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies},
        {TEXT("Cache"), EGirlSaviorExpeditionRoomRule::RewardRoom}
    };
    return Expedition;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionCatalogTest, "GirlSavior.Expeditions.Catalog.Selection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionCatalogTest::RunTest(const FString& Parameters)
{
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Saved Camp asset loads"), SavedCamp))
    {
        return false;
    }

    auto* Camp = DuplicateObject(SavedCamp, GetTransientPackage());
    Camp->ExpeditionCatalog = nullptr;
    FText Error;
    FGirlSaviorExpeditionSpec Spec;
    TestTrue(TEXT("The saved legacy map still validates"), Camp->Validate(Error));
    TestTrue(TEXT("A null list resolves the saved legacy mission"), Camp->ResolveExpedition(Camp->MissionId, Spec, Error));
    TestTrue(TEXT("Legacy keeps its map and has no weapon search reward"),
        Spec.Mode == EGirlSaviorExpeditionMode::LegacyCombat && Spec.DestinationMap == Camp->ExpeditionMap
        && Spec.RewardWeaponId.IsNone());

    Camp->ExpeditionCatalog = NewObject<UGirlSaviorExpeditionCatalog>(Camp);
    TestTrue(TEXT("An assigned empty list exposes no IDs"), Camp->GetListedMissionIds().IsEmpty());
    TestFalse(TEXT("An assigned empty list cannot resolve the legacy mission"),
        Camp->ResolveExpedition(Camp->MissionId, Spec, Error));
    TestFalse(TEXT("An empty authored list fails strict validation"), Camp->Validate(Error));

    auto* Shotgun = MakeWeaponSearch(TEXT("WeaponSearch.Shotgun"), TEXT("Shotgun"),
        TEXT("/Game/Maps/TestMaps/CombatPrototypeRoute.CombatPrototypeRoute"));
    auto* Rifle = MakeWeaponSearch(TEXT("WeaponSearch.AssaultRifle"), TEXT("AssaultRifle"),
        TEXT("/Game/Maps/Demo.Demo"));
    auto* MissingId = DuplicateObject(Shotgun, GetTransientPackage());
    MissingId->MissionId = NAME_None;
    Camp->ExpeditionCatalog->Expeditions = {Rifle, nullptr, Shotgun, MissingId};

    const TArray<FName> OrderedIds = {Rifle->MissionId, Shotgun->MissionId};
    TestTrue(TEXT("Listing preserves asset order and skips null and missing identities"),
        Camp->GetListedMissionIds() == OrderedIds);
    TestFalse(TEXT("An empty ID cannot resolve"), Camp->ResolveExpedition(NAME_None, Spec, Error));
    TestFalse(TEXT("An absent ID cannot resolve"), Camp->ResolveExpedition(TEXT("Unlisted"), Spec, Error));
    TestFalse(TEXT("An authored list cannot resolve the legacy mission"),
        Camp->ResolveExpedition(Camp->MissionId, Spec, Error));
    TestTrue(TEXT("A valid entry beside bad siblings resolves"),
        Camp->ResolveExpedition(Rifle->MissionId, Spec, Error));
    TestTrue(TEXT("The snapshot copies the selected definition"),
        Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch && Spec.RewardWeaponId == FName(TEXT("AssaultRifle"))
        && Spec.DestinationMap == Rifle->DestinationMap && Spec.Rooms.Num() == 3);

    auto* Duplicate = DuplicateObject(Rifle, GetTransientPackage());
    Camp->ExpeditionCatalog->Expeditions.Add(Duplicate);
    TestTrue(TEXT("Both copies of a duplicate key are excluded from listing"),
        Camp->GetListedMissionIds() == TArray<FName>{Shotgun->MissionId});
    TestFalse(TEXT("A duplicate ID cannot resolve"), Camp->ResolveExpedition(Rifle->MissionId, Spec, Error));
    TestTrue(TEXT("A bad mission does not prevent the existing table from opening"), Camp->ValidateTablePrerequisites(Error));
    TestTrue(TEXT("A duplicate ID leaves the unrelated entry usable"), Camp->ResolveExpedition(Shotgun->MissionId, Spec, Error));
    FDataValidationContext Context;
    TestTrue(TEXT("Editor validation reports bad entries"), Camp->IsDataValid(Context) == EDataValidationResult::Invalid);

    Camp->ExpeditionCatalog->Expeditions = {Rifle, Shotgun};
    TestTrue(TEXT("A complete authored list validates with the existing Camp"),
        Camp->Validate(Error));
    FGirlSaviorCampPreparation Draft;
    const FName RememberedPair[] = {TEXT("MechanismOverdrive"), TEXT("StaticTrace")};
    Draft.Begin(*Camp, RememberedPair);
    TestTrue(TEXT("An authored list leaves initial selection to the controller"), Draft.GetMissionId().IsNone());
    TestTrue(TEXT("Select the rifle search"), Draft.SelectMission(Rifle->MissionId, *Camp, Error));
    TestTrue(TEXT("Switch to the shotgun search"), Draft.SelectMission(Shotgun->MissionId, *Camp, Error));
    TestFalse(TEXT("An invalid selection is rejected"), Draft.SelectMission(TEXT("Unlisted"), *Camp, Error));
    TestEqual(TEXT("A rejected selection leaves the last mission selected"), Draft.GetMissionId(), Shotgun->MissionId);
    TestTrue(TEXT("Changing missions keeps both support picks in the same order"),
        Draft.GetAbilityIds().Num() == 2 && Draft.GetAbilityIds()[0] == RememberedPair[0]
        && Draft.GetAbilityIds()[1] == RememberedPair[1]);

    Rifle->RewardWeaponId = TEXT("UnavailableWeapon");
    FGirlSaviorSupportOffer First;
    FGirlSaviorSupportOffer Second;
    TestTrue(TEXT("Launch preparation resolves the chosen mission beside a bad reward row"),
        Draft.ResolveForLaunch(*Camp, First, Second, Error, &Spec));
    TestEqual(TEXT("Launch preparation returns the chosen snapshot"), Spec.MissionId, Shotgun->MissionId);
    TestFalse(TEXT("The missing weapon row prevents selection of that mission"), Draft.SelectMission(Rifle->MissionId, *Camp, Error));
    TestFalse(TEXT("Strict Camp validation checks the list against the shared table"), Camp->Validate(Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAuthoredWeaponSearchesTest, "GirlSavior.Expeditions.Catalog.AuthoredMaps",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorAuthoredWeaponSearchesTest::RunTest(const FString& Parameters)
{
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Saved Camp asset loads"), SavedCamp))
    {
        return false;
    }
    const FName ShotgunMission(TEXT("WeaponSearch.Shotgun"));
    const FName RifleMission(TEXT("WeaponSearch.AssaultRifle"));
    const FName RescueMission(TEXT("Rescue.Liora"));
    const TArray<FName> ExpectedOrder = {ShotgunMission, RifleMission, RescueMission};
    TestTrue(TEXT("Camp lists both saved weapon searches and the rescue in order"), SavedCamp->GetListedMissionIds() == ExpectedOrder);
    FText Error;
    FDataValidationContext Validation;
    if (!TestTrue(TEXT("Camp and referenced expedition definitions pass Editor validation"),
        SavedCamp->IsDataValid(Validation) == EDataValidationResult::Valid))
    {
        return false;
    }
    FGirlSaviorExpeditionSpec Shotgun;
    FGirlSaviorExpeditionSpec Rifle;
    if (!TestTrue(TEXT("Resolve both saved expeditions"), SavedCamp->ResolveExpedition(ShotgunMission, Shotgun, Error)
        && SavedCamp->ResolveExpedition(RifleMission, Rifle, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Shotgun map"), Shotgun.DestinationMap.ToSoftObjectPath().GetLongPackageFName(),
        FName(TEXT("/Game/Maps/TestMaps/SupplyVault")));
    TestEqual(TEXT("Rifle map"), Rifle.DestinationMap.ToSoftObjectPath().GetLongPackageFName(),
        FName(TEXT("/Game/Maps/TestMaps/AbandonedGuardroom")));
    TestEqual(TEXT("Shotgun search awards the shotgun row"), Shotgun.RewardWeaponId, FName(TEXT("Shotgun")));
    TestEqual(TEXT("Rifle search awards the rifle row"), Rifle.RewardWeaponId, FName(TEXT("AssaultRifle")));
    TestTrue(TEXT("Both saved routes use the shared combat-loot profile"),
        Shotgun.CombatLootProfile && Rifle.CombatLootProfile == Shotgun.CombatLootProfile);
    TestTrue(TEXT("Each saved search has three ordered rooms and unique location art"),
        Shotgun.Rooms.Num() == 3 && Rifle.Rooms.Num() == 3 && Shotgun.LocationIcon != Rifle.LocationIcon);
    FGirlSaviorExpeditionSpec Rescue;
    TestTrue(TEXT("Camp resolves a heroine rescue with a dedicated map and no weapon reward"),
        SavedCamp->ResolveExpedition(RescueMission, Rescue, Error)
        && Rescue.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && Rescue.RescuedHeroineId == FName(TEXT("Liora")) && Rescue.RewardWeaponId.IsNone()
        && Rescue.DestinationMap.ToSoftObjectPath().GetLongPackageFName() == FName(TEXT("/Game/Maps/TestMaps/RescueLiora")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSettlementTrialAssetTest, "GirlSavior.Expeditions.Catalog.SettlementTrial",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSettlementTrialAssetTest::RunTest(const FString& Parameters)
{
    const auto* Definition = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_SettlementTrial.DA_Expedition_SettlementTrial"));
    if (!TestNotNull(TEXT("The Combat Clear trial is authored"), Definition))
    {
        return false;
    }
    FText Error;
    if (!TestTrue(TEXT("The Combat Clear trial passes data validation"), Definition->ValidateDefinition(Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    const auto Spec = Definition->MakeSpec();
    TestTrue(TEXT("Trial uses the general layout, loot profile and no reward weapon"),
        Spec.Mode == EGirlSaviorExpeditionMode::CombatClear && Spec.Rooms.Num() == 3
        && Spec.Rooms.Last().Rule == EGirlSaviorExpeditionRoomRule::PassThrough && Spec.RewardWeaponId.IsNone()
        && Spec.CombatLootProfile && !Spec.CanReplayForResources());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionDefinitionTest, "GirlSavior.Expeditions.Catalog.DefinitionValidation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionDefinitionTest::RunTest(const FString& Parameters)
{
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!SavedCamp || !SavedCamp->WeaponTable)
    {
        AddError(TEXT("The saved Camp and weapon table are required."));
        return false;
    }

    auto* Camp = DuplicateObject(SavedCamp, GetTransientPackage());
    Camp->ExpeditionCatalog = NewObject<UGirlSaviorExpeditionCatalog>(Camp);
    auto* Expedition = MakeWeaponSearch(TEXT("WeaponSearch.Shotgun"), TEXT("Shotgun"),
        TEXT("/Game/Maps/Demo.Demo"));
    Camp->ExpeditionCatalog->Expeditions = {Expedition};
    FGirlSaviorExpeditionSpec Spec;
    FText Error;
    const auto CanResolve = [&]()
    {
        return Camp->ResolveExpedition(Expedition->MissionId, Spec, Error);
    };
    if (!TestTrue(TEXT("The baseline definition resolves"), CanResolve()))
    {
        AddError(Error.ToString());
        return false;
    }

    const auto SavedMap = Expedition->DestinationMap;
    Expedition->DestinationMap.Reset();
    TestFalse(TEXT("Reject a null map"), CanResolve());
    Expedition->DestinationMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/DoesNotExist.DoesNotExist")));
    TestFalse(TEXT("Reject a missing world package"), CanResolve());
    Expedition->DestinationMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(SavedCamp));
    TestFalse(TEXT("Reject a Data Asset used as a map"), CanResolve());
    Expedition->DestinationMap = Camp->CampMap;
    TestFalse(TEXT("Reject the Camp world as a destination"), CanResolve());
    Expedition->DestinationMap = SavedMap;

    auto* BrokenWeapons = DuplicateObject(SavedCamp->WeaponTable.Get(), GetTransientPackage());
    FGirlSaviorWeaponRow BrokenRow;
    BrokenWeapons->AddRow(TEXT("Shotgun"), BrokenRow);
    Camp->WeaponTable = BrokenWeapons;
    TestFalse(TEXT("Reject an invalid existing reward row"), CanResolve());
    Camp->WeaponTable = NewObject<UDataTable>(Camp);
    TestFalse(TEXT("Reject an incompatible weapon table"), CanResolve());
    Camp->WeaponTable = SavedCamp->WeaponTable;
    Expedition->RewardWeaponId = TEXT("Pistol");
    TestFalse(TEXT("Reject the starter pistol as a search reward"), CanResolve());
    Expedition->RewardWeaponId = TEXT("Shotgun");

    const auto SavedRoles = Expedition->EnemyRoles;
    Expedition->EnemyRoles.Add(EGirlSaviorEnemyRole::Pursuer);
    TestFalse(TEXT("Reject repeated enemy roles"), CanResolve());
    Expedition->EnemyRoles = {static_cast<EGirlSaviorEnemyRole>(255)};
    TestFalse(TEXT("Reject unknown enemy roles"), CanResolve());
    Expedition->EnemyRoles = SavedRoles;
    const auto SavedRooms = Expedition->Rooms;
    Expedition->Rooms[1].RoomId = Expedition->Rooms[0].RoomId;
    TestFalse(TEXT("Reject repeated room IDs"), CanResolve());
    Expedition->Rooms = SavedRooms;
    Expedition->Rooms[1].Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
    TestFalse(TEXT("Reject a route with no mandatory combat"), CanResolve());
    Expedition->Rooms = SavedRooms;
    Expedition->Rooms[0].Rule = EGirlSaviorExpeditionRoomRule::RewardRoom;
    TestFalse(TEXT("Reject a reward room before the final step"), CanResolve());
    Expedition->Rooms = SavedRooms;
    Expedition->Rooms.Last().Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
    TestFalse(TEXT("Reject a route whose final step is not a reward room"), CanResolve());
    Expedition->Rooms = SavedRooms;
    Expedition->Description = FText::FromString(TEXT("  "));
    TestFalse(TEXT("Reject a blank card summary"), CanResolve());
    Expedition->Description = FText::FromString(TEXT("Recover the shotgun."));
    Expedition->LocationIcon = nullptr;
    TestFalse(TEXT("Reject a missing location icon"), CanResolve());
    return true;
}

#endif
