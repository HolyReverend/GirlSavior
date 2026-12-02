#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorTorchSettings.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/Level.h"
#include "Engine/Texture2D.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorRescuePortal.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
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
    FDataValidationContext MissingReceiver;
    TestTrue(TEXT("A real map without the mission receiver fails authored expedition validation"),
        Rifle->IsDataValid(MissingReceiver) == EDataValidationResult::Invalid);
    auto* WrongCamp = DuplicateObject(SavedCamp, GetTransientPackage());
    WrongCamp->CampMap = Rifle->DestinationMap;
    FDataValidationContext MissingCampController;
    TestTrue(TEXT("An authored Camp return map requires the Camp possession receiver"),
        WrongCamp->IsDataValid(MissingCampController) == EDataValidationResult::Invalid);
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
    const FName HuntMission(TEXT("Hunt.Stonebreaker"));
    const TArray<FName> ExpectedOrder = {ShotgunMission, RifleMission, RescueMission, HuntMission};
    TestTrue(TEXT("Camp retains its saved missions in order and lists the Hunt last"), SavedCamp->GetListedMissionIds() == ExpectedOrder);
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
    const auto* SavedUpgradeCatalog = LoadObject<UGirlSaviorExpeditionUpgradeCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Upgrades/DA_ExpeditionUpgradeCatalog.DA_ExpeditionUpgradeCatalog"));
    if (TestNotNull(TEXT("Load the saved expedition upgrade catalog"), SavedUpgradeCatalog))
    {
        TestTrue(TEXT("The five saved cards pass gameplay validation"),
            SavedUpgradeCatalog->Cards.Num() == 5 && SavedUpgradeCatalog->ValidateCatalog(Error));
        TestEqual(TEXT("The published elite chance is 35 percent"), SavedUpgradeCatalog->EliteDropChanceBasisPoints, 3500);
        TestTrue(TEXT("The published elite weights are 45, 40 and 15"),
            SavedUpgradeCatalog->EliteWeights.GetWeight(EGirlSaviorUpgradeRarity::Bronze) == 45
            && SavedUpgradeCatalog->EliteWeights.GetWeight(EGirlSaviorUpgradeRarity::Silver) == 40
            && SavedUpgradeCatalog->EliteWeights.GetWeight(EGirlSaviorUpgradeRarity::Gold) == 15);
        const auto* StrongDischarge = SavedUpgradeCatalog->Cards.FindByPredicate([](const auto& Card)
        {
            return Card.CardId == FName(TEXT("StrongDischarge"));
        });
        TestTrue(TEXT("Strong Discharge is saved as a Liora silver card"), StrongDischarge
            && StrongDischarge->Rarity == EGirlSaviorUpgradeRarity::Silver
            && StrongDischarge->RequiredHeroineId == FName(TEXT("Liora"))
            && StrongDischarge->Magnitude == 1.20);
    }
    const auto CheckSavedUpgradePresenter = [this](const ULevel& Level)
    {
        const FString Map = Level.GetOutermost()->GetName();
        const AGirlSaviorCombatFeedbackPresenter* Presenter = nullptr;
        int32 PresenterCount = 0;
        for (const AActor* Actor : Level.Actors)
        {
            if (const auto* Candidate = Cast<AGirlSaviorCombatFeedbackPresenter>(Actor))
            {
                Presenter = Candidate;
                ++PresenterCount;
            }
        }
        if (TestEqual(Map + TEXT(" has one saved combat presenter"), PresenterCount, 1))
        {
            TestEqual(Map + TEXT(" presenter instance resolves the saved choice widget"),
                GetPathNameSafe(Presenter->ExpeditionUpgradeChoiceWidgetClass.Get()),
                FString(TEXT("/Game/Blueprints/Combat/UI/WBP_ExpeditionUpgradeChoice.WBP_ExpeditionUpgradeChoice_C")));
            TestEqual(Map + TEXT(" presenter instance resolves the saved active upgrades widget"),
                GetPathNameSafe(Presenter->ExpeditionActiveUpgradesWidgetClass.Get()),
                FString(TEXT("/Game/Blueprints/Combat/UI/WBP_ExpeditionActiveUpgrades.WBP_ExpeditionActiveUpgrades_C")));
        }
    };
    for (const auto* Search : {&Shotgun, &Rifle})
    {
        const auto* SearchWorld = Search->DestinationMap.LoadSynchronous();
        if (!TestNotNull(TEXT("Load the saved weapon route"), SearchWorld) || !SearchWorld->PersistentLevel)
        {
            continue;
        }
        const AGirlSaviorExpeditionRoute* SearchRoute = nullptr;
        const AGirlSaviorCombatEncounter* SearchEncounter = nullptr;
        int32 HearthCount = 0;
        for (const AActor* Actor : SearchWorld->PersistentLevel->Actors)
        {
            if (const auto* RouteActor = Cast<AGirlSaviorExpeditionRoute>(Actor))
            {
                SearchRoute = RouteActor;
            }
            if (const auto* EncounterActor = Cast<AGirlSaviorCombatEncounter>(Actor))
            {
                SearchEncounter = EncounterActor;
            }
            HearthCount += Actor && Actor->IsA<AGirlSaviorExpeditionCampfire>();
        }
        if (!TestNotNull(TEXT("The weapon world has its route"), SearchRoute))
        {
            continue;
        }
        if (Search == &Shotgun)
        {
            CheckSavedUpgradePresenter(*SearchWorld->PersistentLevel);
            const auto* Hearth = SearchRoute->Campfire.Get();
            TestEqual(TEXT("Supply Vault has exactly one optional hearth"), HearthCount, 1);
            TestTrue(TEXT("Supply Vault opts into the shared upgrade catalog"), SearchRoute->UpgradeCatalog == SavedUpgradeCatalog);
            TestTrue(TEXT("Supply Vault has a valid separately bound reward source"), Hearth && SearchEncounter
                && Hearth->SourceId == FName(TEXT("SupplyVault.Campfire"))
                && Hearth->GetCampfirePhase() == EGirlSaviorCampfirePhase::Unlit
                && Hearth->HasValidAuthoredSetup(*SearchEncounter));
        }
        else
        {
            TestTrue(TEXT("Abandoned Guardroom keeps the optional hearth and catalog empty"),
                HearthCount == 0 && !SearchRoute->Campfire && !SearchRoute->UpgradeCatalog);
        }
    }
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
    TestTrue(TEXT("Liora launches with the authored support loot profile and fixed award batch"),
        Rescue.CombatLootProfile && Rescue.CombatLootProfile->OrdinaryMaterialId == FName(TEXT("EchoThread"))
        && Rescue.RescueObjectiveAwards == TArray<FGirlSaviorMaterialAward>({{TEXT("BuildingMaterials"), 4},
            {TEXT("EchoThread"), 4}, {TEXT("MountingAssembly"), 1}, {TEXT("ResonancePrism"), 1}}));
    auto* RescueWorld = Rescue.DestinationMap.LoadSynchronous();
    if (!TestNotNull(TEXT("Load the saved Liora world"), RescueWorld)
        || !TestNotNull(TEXT("Liora world has a persistent level"), RescueWorld->PersistentLevel.Get()))
    {
        return false;
    }
    CheckSavedUpgradePresenter(*RescueWorld->PersistentLevel);
    const auto* TorchSettings = LoadObject<UGirlSaviorTorchSettings>(nullptr,
        TEXT("/Game/Data/DataAssets/Combat/DA_ExpeditionTorchSettings.DA_ExpeditionTorchSettings"));
    const AWorldSettings* RescueWorldSettings = RescueWorld->GetWorldSettings();
    const UClass* RescueModeClass = RescueWorldSettings ? RescueWorldSettings->DefaultGameMode.Get() : nullptr;
    const auto* RescueMode = RescueModeClass ? GetDefault<AGameModeBase>(RescueModeClass) : nullptr;
    const UClass* CombatPawnClass = RescueMode ? RescueMode->DefaultPawnClass.Get() : nullptr;
    const auto* CombatPawn = CombatPawnClass ? Cast<AGirlSaviorCharacter>(CombatPawnClass->GetDefaultObject()) : nullptr;
    if (TestNotNull(TEXT("Saved expedition Torch profile"), TorchSettings)
        && TestNotNull(TEXT("Saved Liora combat pawn defaults"), CombatPawn))
    {
        TestEqual(TEXT("Liora uses the shared combat pawn Blueprint"), CombatPawnClass->GetPathName(),
            FString(TEXT("/Game/Blueprints/Combat/BP_CombatCharacter.BP_CombatCharacter_C")));
        TestTrue(TEXT("Shared combat pawn assigns the saved Torch profile"), CombatPawn->TorchSettings == TorchSettings);
        TestTrue(TEXT("Saved Torch settings are valid"), TorchSettings->IsValidForUse());
        TestEqual(TEXT("Saved Base Torch radius"), TorchSettings->BaseRadiusCm, 950.f);
        TestEqual(TEXT("Saved Extended Torch radius"), TorchSettings->ExtendedRadiusCm, 1250.f);
        TestEqual(TEXT("Saved Torch intensity in lumens"), TorchSettings->IntensityLumens, 3600.f);
        TestEqual(TEXT("Saved Torch source radius"), TorchSettings->SourceRadiusCm, 22.f);
        TestTrue(TEXT("Saved Torch color"), TorchSettings->LightColor.Equals(FLinearColor(1.f, 0.72f, 0.43f)));
        TestEqual(TEXT("Saved Torch local offset"), TorchSettings->LocalOffsetCm, FVector(0, 0, 110));
    }
    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    int32 PlacedCombatantCount = 0;
    int32 CampfireCount = 0;
    for (const AActor* Actor : RescueWorld->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            Encounter = Candidate;
        }
        if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor))
        {
            Route = Candidate;
        }
        PlacedCombatantCount += Actor && Actor->IsA<AGirlSaviorEnemyCharacter>();
        CampfireCount += Actor && Actor->IsA<AGirlSaviorExpeditionCampfire>();
    }
    if (!TestNotNull(TEXT("Saved rescue encounter"), Encounter) || !TestNotNull(TEXT("Saved rescue route"), Route)
        || !TestNotNull(TEXT("Saved early extraction point"), Route->EarlyExtraction.Get())
        || !TestNotNull(TEXT("Saved final extraction point"), Route->FinalExtraction.Get())
        || !TestNotNull(TEXT("Saved portal presentation actor"), Cast<AGirlSaviorRescuePortal>(Route->RescuePortal)))
    {
        return false;
    }
    TestEqual(TEXT("Exactly one hearth is saved on the Liora route"), CampfireCount, 1);
    TestTrue(TEXT("Liora's rescue opts into the shared upgrade catalog"), Route->UpgradeCatalog == SavedUpgradeCatalog);
    if (TestNotNull(TEXT("Saved route references the authored hearth"), Route->Campfire.Get()))
    {
        const auto& Campfire = *Route->Campfire;
        TestEqual(TEXT("Saved hearth identity"), Campfire.SourceId, FName(TEXT("Rescue.Liora.Campfire")));
        TestEqual(TEXT("Saved hearth class"), Campfire.GetClass()->GetPathName(),
            FString(TEXT("/Game/Blueprints/Expeditions/BP_ExpeditionCampfire.BP_ExpeditionCampfire_C")));
        TestEqual(TEXT("Saved hearth starts unlit"), Campfire.GetCampfirePhase(), EGirlSaviorCampfirePhase::Unlit);
        TestEqual(TEXT("Saved burn duration"), Campfire.BurnDurationSeconds, 30.f);
        TestEqual(TEXT("Saved fade warning"), Campfire.FadeWarningSeconds, 8.f);
        TestTrue(TEXT("Saved hearth validates its geometry and egress anchors"), Campfire.HasValidAuthoredSetup(*Encounter));
        TestTrue(TEXT("Saved ward starts inactive and remains separate from the protected pocket"),
            Campfire.Boundary && !Campfire.Boundary->bStartsActive && Campfire.Boundary != Encounter->SafeArea);
    }
    TestTrue(TEXT("Saved encounter binds the Liora route and its protected pocket"),
        Encounter->ExpeditionRoute == Route && Route->MissionId == RescueMission
        && Encounter->SafeArea && Encounter->SafeArea->GetWorld() == RescueWorld);
    TestEqual(TEXT("Saved portal source identity"), Route->RescuePortal->SourceId, FName(TEXT("Rescue.Liora.Portal")));
    TestEqual(TEXT("Saved portal uses 30 seconds"), Rescue.RescueChargeDurationSeconds, 30.f);
    const auto FindRoom = [Encounter](FName Id) -> const AGirlSaviorCombatRoom*
    {
        for (const AGirlSaviorCombatRoom* Room : Encounter->Rooms)
        {
            if (Room && Room->RoomId == Id)
            {
                return Room;
            }
        }
        return nullptr;
    };
    if (!TestEqual(TEXT("Saved rescue has the three expected route steps"), Rescue.Rooms.Num(), 3))
    {
        return false;
    }
    const auto* Approach = FindRoom(Rescue.Rooms[0].RoomId);
    const auto* Arena = FindRoom(Rescue.Rooms[1].RoomId);
    const auto* ExitRoom = FindRoom(Rescue.Rooms[2].RoomId);
    if (!TestNotNull(TEXT("Saved approach"), Approach) || !TestNotNull(TEXT("Saved portal arena"), Arena)
        || !TestNotNull(TEXT("Saved final room"), ExitRoom))
    {
        return false;
    }
    TestTrue(TEXT("The saved rescue keeps its ordered room identities and rules"),
        Approach->RoomId == FName(TEXT("Supply.Entry")) && Arena->RoomId == FName(TEXT("Supply.Storage"))
        && ExitRoom->RoomId == FName(TEXT("Supply.Cache"))
        && Rescue.Rooms[0].Rule == EGirlSaviorExpeditionRoomRule::PassThrough
        && Rescue.Rooms[2].Rule == EGirlSaviorExpeditionRoomRule::PassThrough);
    TestTrue(TEXT("The saved rescue uses wave-only opposition"),
        Encounter->bWavesEnabled && Encounter->PlacedEnemies.IsEmpty() && PlacedCombatantCount == 0);

    const UGirlSaviorWaveSettings* Settings = Encounter->WaveSettings.Get();
    TestTrue(TEXT("The rescue uses the shared combat wave settings asset"),
        Settings && Settings->GetPathName() ==
            TEXT("/Game/Data/DataAssets/Combat/DA_CombatWaveSettings.DA_CombatWaveSettings"));
    TestTrue(TEXT("Shared wave settings keep the approved pressure and spatial limits"),
        Settings && Settings->GlobalCap == 8 && Settings->MaxGroupSize == 4 && Settings->ShooterCap == 2
        && Settings->ChargerCap == 1 && FMath::IsNearlyEqual(Settings->MinimumGroupGap, 3.f)
        && FMath::IsNearlyEqual(Settings->ReservationDelay, 0.20f) && Settings->ScreenMargin == 32
        && FMath::IsNearlyEqual(Settings->MinimumApproachDistance, 300.f)
        && FMath::IsNearlyEqual(Settings->ImminentApproachTime, 1.f));

    using ERole = EGirlSaviorEnemyRole;
    const TPair<ERole, const TCHAR*> ExpectedClasses[] = {
        {ERole::Pursuer, TEXT("/Game/Blueprints/Combat/BP_EnemyPursuer.BP_EnemyPursuer_C")},
        {ERole::Shooter, TEXT("/Game/Blueprints/Combat/BP_EnemyShooter.BP_EnemyShooter_C")},
        {ERole::Charger, TEXT("/Game/Blueprints/Combat/BP_EnemyCharger.BP_EnemyCharger_C")}
    };
    TestEqual(TEXT("The rescue binds all three shared spawn classes"), Encounter->EnemyClasses.Num(), 3);
    for (const auto& ExpectedClass : ExpectedClasses)
    {
        const auto* BoundClass = Encounter->EnemyClasses.Find(ExpectedClass.Key);
        TestTrue(FString::Printf(TEXT("Saved spawn class for role %d"), int32(ExpectedClass.Key)),
            BoundClass && BoundClass->Get() && BoundClass->Get()->GetPathName() == ExpectedClass.Value);
    }

    const UGirlSaviorWaveProfile* Quiet = Approach->Profile.Get();
    const FString QuietPath = GetPathNameSafe(Quiet);
    TestTrue(TEXT("All three rooms use the same approved quiet profile as their default"),
        (QuietPath == TEXT("/Game/Data/DataAssets/Combat/DA_WaveProfile_Quiet.DA_WaveProfile_Quiet")
         || QuietPath == TEXT("/Game/Data/DataAssets/Combat/DA_WaveProfile_RescueQuiet.DA_WaveProfile_RescueQuiet"))
        && Arena->Profile == Quiet && ExitRoom->Profile == Quiet);
    TestTrue(TEXT("Quiet defaults refill two Pursuers at one or fewer every ten seconds"),
        Quiet && Quiet->TargetCount == 2 && Quiet->RefillThreshold == 1 && FMath::IsNearlyEqual(Quiet->Interval, 10.f)
        && !Quiet->bHasIntroduction && !Quiet->bAccelerateEmptyFrame && Quiet->Recipes.Num() == 1
        && Quiet->Recipes[0].Roles == TArray<ERole>({ERole::Pursuer, ERole::Pursuer}));

    const UGirlSaviorWaveProfile* Active = Route->ActiveRescueWaveProfile.Get();
    TestTrue(TEXT("The rescue route binds the dedicated active pressure asset"),
        Active && Active->GetPathName() ==
            TEXT("/Game/Data/DataAssets/Combat/DA_WaveProfile_RescueActive.DA_WaveProfile_RescueActive"));
    TestTrue(TEXT("Active pressure starts with a Shooter and has the approved ordered refill recipes"),
        Active && Active->TargetCount == 6 && Active->RefillThreshold == 4 && FMath::IsNearlyEqual(Active->Interval, 4.f)
        && Active->bHasIntroduction && Active->IntroductionRole == ERole::Shooter
        && Active->bAccelerateEmptyFrame && Active->Recipes.Num() == 2
        && Active->Recipes[0].Roles == TArray<ERole>({ERole::Pursuer, ERole::Shooter, ERole::Pursuer, ERole::Pursuer})
        && Active->Recipes[1].Roles == TArray<ERole>({ERole::Pursuer, ERole::Pursuer, ERole::Pursuer, ERole::Pursuer}));

    double MinimumSlotSeparationCm = 0.0;
    for (const ERole SpawnRole : {ERole::Pursuer, ERole::Shooter})
    {
        const auto SpawnClass = Encounter->EnemyClasses.FindRef(SpawnRole);
        if (const auto* Defaults = SpawnClass.GetDefaultObject())
        {
            MinimumSlotSeparationCm = FMath::Max(MinimumSlotSeparationCm,
                2.0 * Defaults->GetCapsuleComponent()->GetScaledCapsuleRadius());
        }
    }
    for (const AGirlSaviorCombatRoom* Room : {Approach, Arena, ExitRoom})
    {
        TestFalse(FString::Printf(TEXT("%s has a saved entrance"), *Room->RoomId.ToString()), Room->Entrances.IsEmpty());
        for (const FGirlSaviorWaveEntrance& Entrance : Room->Entrances)
        {
            TestEqual(FString::Printf(TEXT("%s/%s has four exact authored slots"),
                *Room->RoomId.ToString(), *Entrance.EntranceId.ToString()), Entrance.Slots.Num(), 4);
            TArray<FVector> SlotCenters;
            bool bAllSlotsSeparated = true;
            for (const FTransform& Slot : Entrance.Slots)
            {
                const FVector Center = Room->GetActorTransform().TransformPosition(Slot.GetLocation());
                bAllSlotsSeparated &= !SlotCenters.ContainsByPredicate([&](const FVector& OtherCenter)
                {
                    return FVector::DistSquared2D(Center, OtherCenter) < FMath::Square(MinimumSlotSeparationCm);
                });
                SlotCenters.Add(Center);
            }
            TestTrue(FString::Printf(TEXT("%s/%s has enough separation for simultaneous wave capsules"),
                *Room->RoomId.ToString(), *Entrance.EntranceId.ToString()), bAllSlotsSeparated);
        }
    }

    TSet<ERole> AuthoredWaveRoles;
    TestTrue(TEXT("The saved route passes rescue wave admission with valid rooms, entrances and classes"),
        Route->TryGetAuthoredRescueWaveRoles(*Encounter, *Arena, AuthoredWaveRoles));
    TestTrue(TEXT("The Table roster lists exactly the two roles discovered in the saved rescue wave profiles"),
        Rescue.EnemyRoles.Num() == 2 && AuthoredWaveRoles.Num() == Rescue.EnemyRoles.Num()
        && Rescue.EnemyRoles.Contains(ERole::Pursuer) && AuthoredWaveRoles.Contains(ERole::Pursuer)
        && Rescue.EnemyRoles.Contains(ERole::Shooter) && AuthoredWaveRoles.Contains(ERole::Shooter));

    const auto* Retreat = Arena->Neighbors.FindByPredicate([Approach](const auto& Link) { return Link.Room == Approach; });
    const auto* Return = Approach->Neighbors.FindByPredicate([Arena](const auto& Link) { return Link.Room == Arena; });
    TestTrue(TEXT("The saved retreat connection is reciprocal and initially open"),
        Retreat && Return && Retreat->Door == Return->Door && (!Retreat->Door || Retreat->Door->bStartsOpen));
    const auto* Forward = Arena->Neighbors.FindByPredicate([ExitRoom](const auto& Link) { return Link.Room == ExitRoom; });
    const auto* Back = ExitRoom->Neighbors.FindByPredicate([Arena](const auto& Link) { return Link.Room == Arena; });
    TestTrue(TEXT("The saved forward evacuation door is reciprocal and initially shut"),
        Rescue.Rooms[1].Rule == EGirlSaviorExpeditionRoomRule::EvacuateHeroine
        && Forward && Back && Forward->Door && Forward->Door == Back->Door && !Forward->Door->bStartsOpen
        && (Forward->Door->GetFName() == FName(TEXT("SupplyVault_ArmoryGate"))
            || Forward->Door->GetActorLabel() == TEXT("SupplyVault_ArmoryGate")));
    TestTrue(TEXT("The saved interaction points belong to their route rooms"),
        Approach->ContainsPoint(Route->EarlyExtraction->GetActorLocation())
        && Arena->ContainsPoint(Route->RescuePortal->GetActorLocation())
        && ExitRoom->ContainsPoint(Route->FinalExtraction->GetActorLocation()));
    TestEqual(TEXT("Two saved cache sources"), Route->LootCaches.Num(), 2);
    int32 MatchingCaches = 0;
    for (const AGirlSaviorLootCache* Cache : Route->LootCaches)
    {
        if (!Cache || !Cache->CacheDefinition || Cache->CacheId != Cache->SourceId)
        {
            continue;
        }
        if (Cache->CacheId == FName(TEXT("Rescue.Liora.ConstructionCache")))
        {
            MatchingCaches += !Cache->bRequiresObjective && Cache->RequiredRoomId == Approach->RoomId
                && Approach->ContainsPoint(Cache->GetActorLocation()) && Cache->CacheDefinition->RandomMaterialPool.IsEmpty()
                && Cache->CacheDefinition->FixedAwards == TArray<FGirlSaviorMaterialAward>({{TEXT("BuildingMaterials"), 4}});
        }
        if (Cache->CacheId == FName(TEXT("Rescue.Liora.FinalCache")))
        {
            MatchingCaches += Cache->bRequiresObjective && Cache->RequiredRoomId == ExitRoom->RoomId
                && ExitRoom->ContainsPoint(Cache->GetActorLocation()) && Cache->CacheDefinition->RandomMaterialPool.Num() == 9;
        }
    }
    TestEqual(TEXT("Saved caches use the authored rewards and only the final cache is gated"), MatchingCaches, 2);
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
    Expedition->Mode = EGirlSaviorExpeditionMode::HeroineRescue;
    Expedition->RewardWeaponId = NAME_None;
    Expedition->RescuedHeroineId = TEXT("Liora");
    Expedition->Rooms.Last().Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
    TestFalse(TEXT("A rescue cannot use a kill gate in place of an explicit evacuation step"), CanResolve());
    Expedition->Rooms[1].Rule = EGirlSaviorExpeditionRoomRule::EvacuateHeroine;
    TestFalse(TEXT("A rescue requires a material profile and award batch"), CanResolve());
    Expedition->CombatLootProfile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Support.DA_CombatLoot_Support"));
    Expedition->RescueObjectiveAwards = {{TEXT("EchoThread"), 4}};
    TestTrue(TEXT("A rescue with an approach and one evacuation gate resolves"), CanResolve());
    Expedition->RescueObjectiveAwards.Add({TEXT("EchoThread"), 1});
    TestFalse(TEXT("A rescue rejects duplicate award IDs"), CanResolve());
    Expedition->RescueObjectiveAwards = {{TEXT("UnknownMaterial"), 1}};
    TestFalse(TEXT("A rescue rejects awards outside its material table"), CanResolve());
    Expedition->RescueObjectiveAwards = {{TEXT("EchoThread"), 4}};
    Expedition->Rooms.RemoveAt(0);
    TestFalse(TEXT("A rescue requires a room before the evacuation gate"), CanResolve());
    Expedition->Rooms.Insert(SavedRooms[0], 0);
    Expedition->RescueChargeDurationSeconds = 0.f;
    TestFalse(TEXT("A rescue requires a positive charge duration"), CanResolve());
    Expedition->RescueChargeDurationSeconds = 30.f;
    Expedition->RescuedHeroineId = TEXT("MissingHeroine");
    TestFalse(TEXT("A rescue target must exist in the Camp roster"), CanResolve());
    Expedition->Mode = EGirlSaviorExpeditionMode::WeaponSearch;
    Expedition->RewardWeaponId = TEXT("Shotgun");
    Expedition->RescuedHeroineId = NAME_None;
    Expedition->Rooms = SavedRooms;
    TestFalse(TEXT("Weapon searches cannot grant a rescue award"), CanResolve());
    Expedition->RescueObjectiveAwards.Reset();
    Expedition->CombatLootProfile = nullptr;
    Expedition->Description = FText::FromString(TEXT("  "));
    TestFalse(TEXT("Reject a blank card summary"), CanResolve());
    Expedition->Description = FText::FromString(TEXT("Recover the shotgun."));
    Expedition->LocationIcon = nullptr;
    TestFalse(TEXT("Reject a missing location icon"), CanResolve());
    return true;
}

#endif
