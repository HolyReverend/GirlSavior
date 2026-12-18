#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/AllOf.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorTorchSettings.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Encounters/GirlSaviorWaveSpatial.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/CollisionProfile.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Expeditions/GirlSaviorExpeditionAccess.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorRescuePortal.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorFixedRescueRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Misc/ScopeExit.h"
#include "UObject/LinkerInstancingContext.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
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

UWorld* LoadIsolatedRescueWorld(const TSoftObjectPtr<UWorld>& DestinationMap)
{
    // Load the bytes on disk even when the map is open with unsaved edits.
    const FName MapPackage = DestinationMap.ToSoftObjectPath().GetLongPackageFName();
    const FName InstanceName = MakeUniqueObjectName(nullptr, UPackage::StaticClass(), TEXT("/Temp/RescueCatalogAutomation"));
    UPackage* InstancePackage = CreatePackage(*InstanceName.ToString());
    InstancePackage->SetFlags(RF_Transient);
    FLinkerInstancingContext InstancingContext;
    InstancingContext.AddPackageMapping(MapPackage, InstanceName);

    UWorld::WorldTypePreLoadMap.Add(InstanceName, EWorldType::EditorPreview);
    ON_SCOPE_EXIT { UWorld::WorldTypePreLoadMap.Remove(InstanceName); };
    UPackage* LoadedPackage = LoadPackage(InstancePackage, *MapPackage.ToString(), LOAD_None, nullptr, &InstancingContext);
    return LoadedPackage ? UWorld::FindWorldInPackage(LoadedPackage) : nullptr;
}

void CheckSavedRescueProfile(FAutomationTestBase& Test, const FString& Binding, const UGirlSaviorWaveProfile* Profile,
    const TCHAR* AssetName, int32 TargetCount, int32 RefillThreshold, float Interval,
    TOptional<EGirlSaviorEnemyRole> Introduction, bool bAccelerateEmptyFrame,
    const TArray<TArray<EGirlSaviorEnemyRole>>& Recipes)
{
    if (!Test.TestNotNull(Binding + TEXT(" has a saved wave profile"), Profile))
    {
        return;
    }
    Test.TestEqual(Binding + TEXT(" profile asset"), Profile->GetPathName(),
        FString::Printf(TEXT("/Game/Data/DataAssets/Combat/%s.%s"), AssetName, AssetName));
    Test.TestEqual(Binding + TEXT(" target count"), Profile->TargetCount, TargetCount);
    Test.TestEqual(Binding + TEXT(" refill threshold"), Profile->RefillThreshold, RefillThreshold);
    Test.TestEqual(Binding + TEXT(" interval in seconds"), Profile->Interval, Interval);
    Test.TestTrue(Binding + TEXT(" introductory role"), Profile->bHasIntroduction == Introduction.IsSet()
        && (!Introduction.IsSet() || Profile->IntroductionRole == Introduction.GetValue()));
    Test.TestTrue(Binding + TEXT(" empty-frame acceleration"), Profile->bAccelerateEmptyFrame == bAccelerateEmptyFrame);
    if (Test.TestEqual(Binding + TEXT(" recipe count"), Profile->Recipes.Num(), Recipes.Num()))
    {
        for (int32 Index = 0; Index < Recipes.Num(); ++Index)
        {
            Test.TestTrue(FString::Printf(TEXT("%s has the authored role order for recipe %d"), *Binding, Index + 1),
                Profile->Recipes[Index].Roles == Recipes[Index]);
        }
    }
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
    const FName GatheringMission(TEXT("ResourceGathering.Weapon"));
    const FName BorderlandGatheringMission(TEXT("ResourceGathering.Borderland"));
    const TArray<FName> ExpectedOrder = {ShotgunMission, RifleMission, RescueMission, HuntMission, GatheringMission,
        TEXT("Reconnaissance.Borderland"), BorderlandGatheringMission};
    auto FullOrder = ExpectedOrder;
    FullOrder.Add(TEXT("Rescue.Ida"));
    FullOrder.Add(TEXT("Rescue.Saira"));
    TestTrue(TEXT("Saved Camp retains the legacy mission identities and appends the rescue objectives"),
        SavedCamp->GetListedMissionIds() == FullOrder);
    FText Error;
    using EPolicy = EGirlSaviorExpeditionLaunchPolicy;
    for (const FName MissionId : ExpectedOrder)
    {
        FGirlSaviorExpeditionSpec Spec;
        if (TestTrue(TEXT("Saved card resolves its launch policy"), SavedCamp->ResolveExpedition(MissionId, Spec, Error)))
        {
            const auto* Modules = Spec.LaunchPolicy.Generation.Get();
            if (!TestNotNull(TEXT("Load the card's Table catalog"), Modules)) { continue; }
            TestTrue(MissionId.ToString(), Modules->MissionId == MissionId && Modules->GetAssemblyValidationErrors().IsEmpty());
            // These names come from the E1 assets shipped before the inline migration.
            // Do not generate the expected keys with the production resolver.
            static const TMap<FName, FString> OriginalNames = {
                {TEXT("WeaponSearch.Shotgun"), TEXT("SupplyVaultEncounterRebalance")},
                {TEXT("WeaponSearch.AssaultRifle"), TEXT("AbandonedGuardroomEncounterRebalance")},
                {TEXT("Rescue.Liora"), TEXT("RescueLioraEncounterRebalancePacing")},
                {TEXT("Hunt.Stonebreaker"), TEXT("HuntStonebreakerEncounterRebalance")},
                {TEXT("ResourceGathering.Weapon"), TEXT("ResourceGatheringEncounterRebalancePacing")},
                {TEXT("Reconnaissance.Borderland"), TEXT("ReconnaissanceBorderlandEncounterRebalance")},
                {TEXT("ResourceGathering.Borderland"), TEXT("ResourceGatheringBorderlandEncounterRebalance")}
            };
            const FString Asset = TEXT("DA_ExpeditionAssembly_") + OriginalNames.FindChecked(MissionId);
            const FSoftObjectPath OriginalKey(FString::Printf(TEXT("/Game/Data/DataAssets/Expeditions/%s.%s"), *Asset, *Asset));
            TestEqual(TEXT("Full E1 identity remains stable"), Spec.LaunchPolicy.GetCatalogSaveKey(), OriginalKey);
            TestTrue(TEXT("Archived catalog key resolves the owned generation recipe"),
                GirlSavior::ExpeditionAssembly::LoadSavedGeneration(OriginalKey) == Modules
                && Modules->GetOuter()->IsA<UGirlSaviorExpeditionDefinition>());
            const UWorld* Shell = Modules->DestinationMap.LoadSynchronous();
            if (!TestTrue(TEXT("Load the card's destination shell"), Shell && Shell->PersistentLevel)) { continue; }
            int32 MatchingRoutes = 0;
            for (const AActor* Actor : Shell->PersistentLevel->Actors)
            {
                const auto* Route = Cast<AGirlSaviorExpeditionRoute>(Actor);
                if (Route && Route->MissionId == MissionId && Route->SupportsGeneratedCatalog(Modules)) { ++MatchingRoutes; }
            }
            TestEqual(TEXT("Exactly one shell route binds this card's catalog"), MatchingRoutes, 1);
            const bool bTeaching = MissionId == RescueMission;
            const auto ExpectedPolicy = bTeaching ? EPolicy::AuthoredTeachingThenGenerated : EPolicy::Generated;
            TestEqual(FString::Printf(TEXT("Saved rollout policy for %s"), *MissionId.ToString()), Spec.LaunchPolicy.Policy, ExpectedPolicy);
            if (bTeaching)
            {
                TestTrue(TEXT("The saved teaching policy follows the three single-role introductions"),
                    Spec.LaunchPolicy.TeachingRoomIds == TArray<FName>{TEXT("Rescue.Liora.IntroPursuer"),
                        TEXT("Rescue.Liora.IntroShooter"), TEXT("Rescue.Liora.IntroCharger")});
                Spec.LaunchPolicy.TeachingRoomIds.Add(TEXT("Rescue.Liora.IntroPursuer"));
                TestFalse(TEXT("Duplicate teaching rooms cannot admit a new departure"), Spec.ValidateLaunchPolicy(Error));
                Spec.LaunchPolicy.TeachingRoomIds.Pop();
                Spec.LaunchPolicy.Generation = DuplicateObject(Modules, GetTransientPackage());
                TestFalse(TEXT("The shell and checkpoint reader must both support the catalog path"), Spec.ValidateLaunchPolicy(Error));
            }
        }
    }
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
        const auto* Catalog = Search->LaunchPolicy.Generation.Get();
        if (TestNotNull(TEXT("Load the card's saved weapon assembly catalog"), Catalog))
        {
            TestEqual(TEXT("The saved catalog belongs to the exact card"), Catalog->MissionId, Search->MissionId);
            TestEqual(TEXT("The saved catalog targets the card's weapon row"), Catalog->ObjectiveId, Search->RewardWeaponId);
            TestTrue(TEXT("Weapon searches have valid first and replay settings"),
                Catalog->TableSettings.IsValid() && Catalog->ReplaySettings.IsValid());
            TestTrue(TEXT("Saved weapon catalog passes assembly validation"), Catalog->GetAssemblyValidationErrors().IsEmpty());
            const auto* Shell = Catalog->DestinationMap.LoadSynchronous();
            if (TestNotNull(TEXT("Load the generated weapon shell"), Shell) && Shell->PersistentLevel)
            {
                const AGirlSaviorExpeditionRoute* ShellRoute = nullptr;
                const AGirlSaviorCombatEncounter* ShellEncounter = nullptr;
                for (const AActor* Actor : Shell->PersistentLevel->Actors)
                {
                    if (const auto* RouteActor = Cast<AGirlSaviorExpeditionRoute>(Actor))
                    {
                        ShellRoute = RouteActor;
                    }
                    if (const auto* EncounterActor = Cast<AGirlSaviorCombatEncounter>(Actor))
                    {
                        ShellEncounter = EncounterActor;
                    }
                }
                TestTrue(TEXT("The weapon shell references its exact catalog and the saved placed payload"),
                    ShellRoute && ShellRoute->SupportsGeneratedCatalog(Catalog) && ShellRoute->WeaponPickup
                    && ShellRoute->EarlyExtraction && ShellRoute->FinalExtraction && ShellEncounter
                    && ShellEncounter->ExpeditionRoute == ShellRoute && ShellEncounter->Rooms.IsEmpty()
                    && ShellEncounter->PlacedEnemies.Num() == 4 && !ShellEncounter->bWavesEnabled);
            }
        }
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
    if (!TestTrue(TEXT("Camp resolves the saved Rescue Liora mission"), SavedCamp->ResolveExpedition(RescueMission, Rescue, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    if (!TestTrue(TEXT("Liora uses the fixed rescue topology, canonical map and no weapon reward"),
        Rescue.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && Rescue.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue
        && Rescue.RescuedHeroineId == FName(TEXT("Liora")) && Rescue.RewardWeaponId.IsNone()
        && Rescue.DestinationMap.ToSoftObjectPath().GetLongPackageFName() == FName(TEXT("/Game/Maps/TestMaps/RescueLiora"))))
    {
        return false;
    }
    TestTrue(TEXT("Liora launches with the authored support loot profile and fixed award batch"),
        Rescue.CombatLootProfile && Rescue.CombatLootProfile->GetPathName() ==
            TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Support.DA_CombatLoot_Support")
        && Rescue.CombatLootProfile->OrdinaryMaterialId == FName(TEXT("EchoThread"))
        && Rescue.RescueObjectiveAwards == TArray<FGirlSaviorMaterialAward>({{TEXT("BuildingMaterials"), 4},
            {TEXT("EchoThread"), 4}, {TEXT("MountingAssembly"), 1}, {TEXT("ResonancePrism"), 1}}));
    UWorld* RescueWorld = LoadIsolatedRescueWorld(Rescue.DestinationMap);
    if (!TestNotNull(TEXT("Load an isolated copy of the saved Liora world"), RescueWorld))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::EditorPreview).SetCurrentWorld(RescueWorld);
    ON_SCOPE_EXIT
    {
        RescueWorld->DestroyWorld(false);
        GEngine->DestroyWorldContext(RescueWorld);
    };
    if (!TestNotNull(TEXT("Liora world has a persistent level"), RescueWorld->PersistentLevel.Get()))
    {
        return false;
    }
    RescueWorld->InitWorld(UWorld::InitializationValues()
        .AllowAudioPlayback(false).RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).EnableTraceCollision(true).SetTransactional(false).CreateFXSystem(false));
    RescueWorld->UpdateWorldComponents(false, false);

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
    AGirlSaviorCombatEncounter* Encounter = nullptr;
    AGirlSaviorExpeditionRoute* Route = nullptr;
    const APlayerStart* PlayerStart = nullptr;
    int32 PlayerStartCount = 0;
    int32 LayoutCount = 0;
    int32 PlacedCombatantCount = 0;
    int32 CampfireCount = 0;
    int32 BranchCueCount = 0;
    for (AActor* Actor : RescueWorld->PersistentLevel->Actors)
    {
        if (auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            Encounter = Candidate;
        }
        if (auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor))
        {
            Route = Candidate;
        }
        if (const auto* Candidate = Cast<APlayerStart>(Actor))
        {
            PlayerStart = Candidate;
            ++PlayerStartCount;
        }
        if (auto* Door = Cast<AGirlSaviorCombatDoor>(Actor))
        {
            // The preview world skips BeginPlay, which applies the authored initial door state.
            Door->SetOpen(Door->bStartsOpen);
        }
        LayoutCount += Actor && Actor->IsA<AGirlSaviorRoomConnectionLayout>();
        PlacedCombatantCount += Actor && Actor->IsA<AGirlSaviorEnemyCharacter>();
        CampfireCount += Actor && Actor->IsA<AGirlSaviorExpeditionCampfire>();
        if (Actor && Actor->ActorHasTag(TEXT("RescueLiora13C_Cue")))
        {
            ++BranchCueCount;
            const auto* Cue = Cast<AStaticMeshActor>(Actor);
            const auto* Mesh = Cue ? Cue->GetStaticMeshComponent() : nullptr;
            TestTrue(Actor->GetName() + TEXT(" branch cue remains visual-only after saved map load"),
                Mesh && Mesh->GetCollisionProfileName() == UCollisionProfile::NoCollision_ProfileName
                && Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Mesh->CanEverAffectNavigation());
        }
    }
    TestTrue(TEXT("The saved route contains branch cues"), BranchCueCount > 0);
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
    const FName StartId(TEXT("Supply.Entry"));
    const FName IntroPursuerId(TEXT("Rescue.Liora.IntroPursuer"));
    const FName IntroShooterId(TEXT("Rescue.Liora.IntroShooter"));
    const FName IntroChargerId(TEXT("Rescue.Liora.IntroCharger"));
    const FName EarlyExitId(TEXT("Rescue.Liora.EarlyExit"));
    const FName RepeatShooterId(TEXT("Rescue.Liora.RepeatShooter"));
    const FName RepeatChargerId(TEXT("Rescue.Liora.RepeatCharger"));
    const FName ForkId(TEXT("Rescue.Liora.Fork"));
    const FName QuietBranchId(TEXT("Rescue.Liora.QuietBranch"));
    const FName RiskBranchId(TEXT("Rescue.Liora.RiskBranch"));
    const FName ApproachId(TEXT("Rescue.Liora.Approach"));
    const FName ArenaId(TEXT("Supply.Storage"));
    const FName FinalRoomId(TEXT("Supply.Cache"));
    const auto& Bindings = Route->FixedRescueRoute;
    if (!TestEqual(TEXT("The rescue world has one saved connection manifest"), LayoutCount, 1)
        || !TestNotNull(TEXT("The rescue route references its saved connection manifest"), Bindings.Layout.Get()))
    {
        return false;
    }
    const auto& Layout = *Bindings.Layout;
    TestEqual(TEXT("The mission has 13 room rules"), Rescue.Rooms.Num(), 13);
    TestEqual(TEXT("The encounter has 13 combat rooms"), Encounter->Rooms.Num(), 13);
    TestEqual(TEXT("The manifest has 13 room instances"), Layout.Rooms.Num(), 13);
    TestEqual(TEXT("The manifest has 13 physical joins"), Layout.Connections.Num(), 13);
    TestEqual(TEXT("The manifest uses the shared expedition opening standard"), GetPathNameSafe(Layout.Standard.Get()),
        FString(TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionRoomConnectionStandard.DA_ExpeditionRoomConnectionStandard")));
    TestTrue(TEXT("Saved fixed room roles use their stable route IDs"),
        Bindings.EntryRoomId == StartId && Bindings.EarlyExitRoomId == EarlyExitId && Bindings.ForkRoomId == ForkId
        && Bindings.QuietBranchRoomId == QuietBranchId && Bindings.RiskBranchRoomId == RiskBranchId
        && Bindings.ApproachRoomId == ApproachId);
    TestEqual(TEXT("Saved final gate connection identity"), Bindings.FinalGateConnectionId,
        FName(TEXT("Rescue.Liora.Connection.FinalGate")));

    const auto CheckSavedPath = [this, &Layout](const TArray<FName>& Path)
    {
        for (int32 Index = 1; Index < Path.Num(); ++Index)
        {
            const FName From = Path[Index - 1];
            const FName To = Path[Index];
            TestTrue(FString::Printf(TEXT("The saved route joins %s and %s"), *From.ToString(), *To.ToString()),
                Layout.Connections.ContainsByPredicate([From, To](const FGirlSaviorRoomConnection& Join)
                {
                    return (Join.First.RoomInstanceId == From && Join.Second.RoomInstanceId == To)
                        || (Join.First.RoomInstanceId == To && Join.Second.RoomInstanceId == From);
                }));
        }
    };
    CheckSavedPath({StartId, IntroPursuerId, IntroShooterId, IntroChargerId, EarlyExitId,
        RepeatShooterId, RepeatChargerId, ForkId, QuietBranchId, ApproachId, ArenaId, FinalRoomId});
    CheckSavedPath({ForkId, RiskBranchId, ApproachId});

    FGirlSaviorResolvedFixedRescueRoute Resolved;
    if (!TryResolveFixedRescueRoute(Rescue, Bindings, *Encounter, Resolved, Error))
    {
        AddError(FString::Printf(TEXT("Saved Rescue Liora manifest failed native validation: %s"), *Error.ToString()));
        return false;
    }
    TestTrue(TEXT("Native admission resolves the saved start, hub, arena and final room"),
        Resolved.EntryRoom->RoomId == StartId && Resolved.EarlyExitRoom->RoomId == EarlyExitId
        && Resolved.RescueRoom->RoomId == ArenaId && Resolved.FinalRoom->RoomId == FinalRoomId);
    TestFalse(TEXT("Native admission finds the initially shut final gate"), Resolved.FinalGate->IsOpen());
    TestTrue(TEXT("The saved interaction points belong to the hub, arena and final room"),
        Resolved.EarlyExitRoom->ContainsPoint(Route->EarlyExtraction->GetActorLocation())
        && Resolved.RescueRoom->ContainsPoint(Route->RescuePortal->GetActorLocation())
        && Resolved.FinalRoom->ContainsPoint(Route->FinalExtraction->GetActorLocation()));
    TestTrue(TEXT("The optional hearth is in the early-exit hub"), Route->Campfire
        && Resolved.EarlyExitRoom->ContainsPoint(Route->Campfire->GetActorLocation()));

    TestEqual(TEXT("The rescue has exactly one authored PlayerStart"), PlayerStartCount, 1);
    const auto* PlayerCapsule = CombatPawn ? CombatPawn->GetCapsuleComponent() : nullptr;
    TestTrue(TEXT("The PlayerStart is inside the start room and protected by its permanent pocket"),
        PlayerStart && PlayerCapsule && Encounter->SafeArea && Encounter->SafeArea->SafeVolume
        && Encounter->SafeArea->bStartsActive && Encounter->SafeArea->IsProtectionActive()
        && Resolved.EntryRoom->ContainsPoint(Encounter->SafeArea->SafeVolume->GetComponentLocation())
        && Resolved.EntryRoom->ContainsPoint(PlayerStart->GetActorLocation())
        && Encounter->SafeArea->IntersectsCapsuleAt(PlayerStart->GetActorLocation(),
            PlayerCapsule->GetScaledCapsuleRadius(), PlayerCapsule->GetScaledCapsuleHalfHeight()));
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

    const auto FindRoom = [Encounter](FName Id)
    {
        const auto* FoundRoom = Encounter->Rooms.FindByPredicate([Id](const auto& Room) { return Room && Room->RoomId == Id; });
        return FoundRoom ? FoundRoom->Get() : nullptr;
    };
    const auto CheckRoomProfile = [this, &FindRoom](FName RoomId, const TCHAR* AssetName, int32 TargetCount, int32 RefillThreshold,
        float Interval, TOptional<ERole> Introduction, const TArray<TArray<ERole>>& Recipes)
    {
        const AGirlSaviorCombatRoom* Room = FindRoom(RoomId);
        CheckSavedRescueProfile(*this, RoomId.ToString(), Room ? Room->Profile.Get() : nullptr,
            AssetName, TargetCount, RefillThreshold, Interval, Introduction, false, Recipes);
    };
    constexpr ERole Pursuer = ERole::Pursuer;
    constexpr ERole Shooter = ERole::Shooter;
    constexpr ERole Charger = ERole::Charger;
    for (const FName RoomId : {EarlyExitId, ForkId, QuietBranchId, ApproachId, ArenaId, FinalRoomId})
    {
        CheckRoomProfile(RoomId, TEXT("DA_WaveProfile_RescueQuiet"), 2, 1, 10.f, {}, {{Pursuer, Pursuer}});
    }
    CheckRoomProfile(IntroPursuerId, TEXT("DA_WaveProfile_RescueIntroPursuer"), 3, 1, 7.f, Pursuer, {{Pursuer, Pursuer}});
    CheckRoomProfile(IntroShooterId, TEXT("DA_WaveProfile_RescueIntroShooter"), 3, 1, 7.f, Shooter, {{Pursuer, Shooter}});
    CheckRoomProfile(IntroChargerId, TEXT("DA_WaveProfile_RescueIntroCharger"), 3, 1, 7.f, Charger, {{Pursuer, Charger}});
    CheckRoomProfile(RepeatShooterId, TEXT("DA_WaveProfile_RescueRepeatShooter"), 5, 3, 6.f, {}, {{Pursuer, Shooter, Pursuer}});
    CheckRoomProfile(RepeatChargerId, TEXT("DA_WaveProfile_RescueRepeatCharger"), 5, 3, 6.f, {}, {{Pursuer, Charger, Pursuer}});
    CheckRoomProfile(RiskBranchId, TEXT("DA_WaveProfile_RescueRiskBranch"), 6, 4, 5.f, {},
        {{Pursuer, Shooter, Charger}, {Pursuer, Shooter}, {Pursuer, Charger}, {Pursuer, Pursuer}});
    CheckSavedRescueProfile(*this, TEXT("Charging or verifying rescue in the arena"), Route->ActiveRescueWaveProfile.Get(),
        TEXT("DA_WaveProfile_RescueFixedActive"), 6, 4, 4.f, {}, true,
        {{Pursuer, Shooter, Pursuer, Pursuer}, {Pursuer, Pursuer, Pursuer, Pursuer}});

    double MinimumSlotSeparationCm = 0.0;
    TArray<const AGirlSaviorEnemyCharacter*> EnemyDefaults;
    for (const ERole SpawnRole : {Pursuer, Shooter, Charger})
    {
        const auto SpawnClass = Encounter->EnemyClasses.FindRef(SpawnRole);
        if (const auto* Defaults = SpawnClass.GetDefaultObject())
        {
            EnemyDefaults.Add(Defaults);
            MinimumSlotSeparationCm = FMath::Max(MinimumSlotSeparationCm,
                2.0 * Defaults->GetCapsuleComponent()->GetScaledCapsuleRadius());
        }
    }
    TestTrue(TEXT("The protected start disables reinforcements and has neither profile nor entrances"),
        !Resolved.EntryRoom->bAllowsReinforcements && !Resolved.EntryRoom->Profile && Resolved.EntryRoom->Entrances.IsEmpty());
    for (const AGirlSaviorCombatRoom* Room : Encounter->Rooms)
    {
        if (Room == Resolved.EntryRoom)
        {
            continue;
        }
        const FString RoomName = Room->RoomId.ToString();
        TestTrue(RoomName + TEXT(" enables reinforcements"), Room->bAllowsReinforcements);
        TestEqual(RoomName + TEXT(" has exactly two approach banks"), Room->Entrances.Num(), 2);
        for (const FGirlSaviorWaveEntrance& Entrance : Room->Entrances)
        {
            const FString Bank = RoomName + TEXT("/") + Entrance.EntranceId.ToString();
            TestEqual(Bank + TEXT(" has four authored slots"), Entrance.Slots.Num(), 4);
            TArray<FVector> SlotCenters;
            bool bAllSlotsSeparated = true;
            for (const FTransform& Slot : Entrance.Slots)
            {
                const FTransform WorldSlot = Slot * Room->GetActorTransform();
                const FVector Center = WorldSlot.GetLocation();
                bAllSlotsSeparated &= !SlotCenters.ContainsByPredicate([&](const FVector& OtherCenter)
                {
                    return FVector::DistSquared2D(Center, OtherCenter) < FMath::Square(MinimumSlotSeparationCm);
                });
                SlotCenters.Add(Center);
                TestTrue(FString::Printf(TEXT("%s slot %d clears all three enemy capsules and has walkable support"),
                        *Bank, SlotCenters.Num()),
                    EnemyDefaults.Num() == 3 && Algo::AllOf(EnemyDefaults, [Encounter, &WorldSlot](const auto* Defaults)
                    {
                        return GirlSaviorWaveSpatial::IsSlotClear(*Encounter, *Defaults, WorldSlot);
                    }));
            }
            TestTrue(Bank + TEXT(" has enough separation for the largest admitted capsule"), bAllSlotsSeparated);
        }
    }

    TSet<ERole> AuthoredWaveRoles;
    TestTrue(TEXT("The saved route passes wave admission with valid rooms, entrances and classes"),
        Route->TryGetAuthoredRescueWaveRoles(*Encounter, *Resolved.RescueRoom, AuthoredWaveRoles));
    TestTrue(TEXT("The Table and saved wave profiles agree on exactly Pursuer, Shooter and Charger"),
        Rescue.EnemyRoles.Num() == 3 && AuthoredWaveRoles.Num() == 3
        && Rescue.EnemyRoles.Contains(Pursuer) && AuthoredWaveRoles.Contains(Pursuer)
        && Rescue.EnemyRoles.Contains(Shooter) && AuthoredWaveRoles.Contains(Shooter)
        && Rescue.EnemyRoles.Contains(Charger) && AuthoredWaveRoles.Contains(Charger));

    TestEqual(TEXT("The rescue route binds exactly three saved cache sources"), Route->LootCaches.Num(), 3);
    const auto FindCache = [Route](FName Id)
    {
        const auto* FoundCache = Route->LootCaches.FindByPredicate([Id](const auto& Cache) { return Cache && Cache->CacheId == Id; });
        return FoundCache ? FoundCache->Get() : nullptr;
    };
    const auto* ConstructionCache = FindCache(TEXT("Rescue.Liora.ConstructionCache"));
    TestTrue(TEXT("The hub construction cache is immediately available and awards four building materials"),
        ConstructionCache && ConstructionCache->SourceId == ConstructionCache->CacheId
        && !ConstructionCache->bRequiresObjective && ConstructionCache->RequiredRoomId == EarlyExitId
        && Resolved.EarlyExitRoom->ContainsPoint(ConstructionCache->GetActorLocation()) && ConstructionCache->CacheDefinition
        && ConstructionCache->CacheDefinition->RandomMaterialPool.IsEmpty()
        && ConstructionCache->CacheDefinition->FixedAwards == TArray<FGirlSaviorMaterialAward>({{TEXT("BuildingMaterials"), 4}}));
    const auto* RiskCache = FindCache(TEXT("Rescue.Liora.RiskCache"));
    const auto* RiskRoom = FindRoom(RiskBranchId);
    TestTrue(TEXT("The risky branch cache is ungated and uses the dedicated fixed award of two building materials"),
        RiskCache && RiskCache->SourceId == RiskCache->CacheId
        && !RiskCache->bRequiresObjective && RiskCache->RequiredRoomId == RiskBranchId
        && RiskCache->GetClass()->GetPathName() ==
            TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C")
        && RiskRoom && RiskRoom->ContainsPoint(RiskCache->GetActorLocation()) && RiskCache->CacheDefinition
        && RiskCache->CacheDefinition->GetPathName() ==
            TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_RescueRiskBranch.DA_LootCache_RescueRiskBranch")
        && RiskCache->CacheDefinition->RandomMaterialPool.IsEmpty()
        && RiskCache->CacheDefinition->FixedAwards == TArray<FGirlSaviorMaterialAward>({{TEXT("BuildingMaterials"), 2}}));
    const auto* FinalCache = FindCache(TEXT("Rescue.Liora.FinalCache"));
    TestTrue(TEXT("The final cache keeps its nine-material pool and requires verified evacuation"),
        FinalCache && FinalCache->SourceId == FinalCache->CacheId
        && FinalCache->bRequiresObjective && FinalCache->RequiredRoomId == FinalRoomId
        && Resolved.FinalRoom->ContainsPoint(FinalCache->GetActorLocation()) && FinalCache->CacheDefinition
        && FinalCache->CacheDefinition->RandomMaterialPool.Num() == 9);

    if (!Route->BindRoute(*Encounter, Rescue, nullptr, false, Error))
    {
        AddError(FString::Printf(TEXT("Saved Rescue Liora world failed native route binding: %s"), *Error.ToString()));
        return false;
    }
    TestTrue(TEXT("The bound route starts awaiting Liora's activation with its final gate shut"),
        Route->GetBoundEncounter() == Encounter && Route->GetEntryRoom() == Resolved.EntryRoom
        && Route->GetRescueRoom() == Resolved.RescueRoom && Route->HasValidRescueActors()
        && Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingActivation && !Resolved.FinalGate->IsOpen());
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


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorReconnaissanceAccessTest, "GirlSavior.Expeditions.Reconnaissance.Access",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorReconnaissanceAccessTest::RunTest(const FString& Parameters)
{
    using EAccess = EGirlSaviorExpeditionCampaignAccess;
    using GirlSavior::ExpeditionAccess::GetExpeditionCampaignAccess;
    const FName Start = UGirlSaviorExpeditionCatalog::GetStartingRegionId();
    const FName Borderland(TEXT("Abyss.Borderland"));

    FGirlSaviorExpeditionSpec Survey;
    Survey.Mode = EGirlSaviorExpeditionMode::Reconnaissance;
    Survey.RegionId = Start;
    Survey.Reconnaissance.TargetRegionId = Borderland;

    FGirlSaviorCampaignState TableOne;
    FGirlSaviorCampaignState ShelterOnly = TableOne;
    ShelterOnly.CampBuildings.LivingShelterLevel = 1;
    FGirlSaviorCampaignState TableTwo = TableOne;
    TableTwo.CampBuildings.ExpeditionTableLevel = 2;
    FGirlSaviorCampaignState BorderlandOpen = TableTwo;
    BorderlandOpen.UnlockedRegionIds.Add(Borderland);

    TestEqual(TEXT("Table I cannot prepare a survey"), GetExpeditionCampaignAccess(Survey, TableOne), EAccess::RequiresTableTwo);
    TestEqual(TEXT("Shelter I alone cannot prepare a survey"),
        GetExpeditionCampaignAccess(Survey, ShelterOnly), EAccess::RequiresTableTwo);
    TestEqual(TEXT("Table II can prepare the survey to a closed neighbor"),
        GetExpeditionCampaignAccess(Survey, TableTwo), EAccess::Available);
    TestEqual(TEXT("Opening the target completes its survey"),
        GetExpeditionCampaignAccess(Survey, BorderlandOpen), EAccess::ReconnaissanceCompleted);
    BorderlandOpen.CampBuildings.ExpeditionTableLevel = 1;
    TestEqual(TEXT("A completed survey stays complete at Table I"),
        GetExpeditionCampaignAccess(Survey, BorderlandOpen), EAccess::ReconnaissanceCompleted);

    FGirlSaviorExpeditionSpec Gathering;
    Gathering.Mode = EGirlSaviorExpeditionMode::ResourceGathering;
    Gathering.RegionId = Borderland;
    TestEqual(TEXT("Table II alone cannot open a destination card"),
        GetExpeditionCampaignAccess(Gathering, TableTwo), EAccess::RegionLocked);
    TestEqual(TEXT("The committed destination unlock allows its card"),
        GetExpeditionCampaignAccess(Gathering, BorderlandOpen), EAccess::Available);
    TestEqual(TEXT("The unlock in one campaign never applies to another"),
        GetExpeditionCampaignAccess(Gathering, TableOne), EAccess::RegionLocked);

    Gathering.RegionId = Start;
    TestEqual(TEXT("Start is always open without a persisted unlock"),
        GetExpeditionCampaignAccess(Gathering, TableOne), EAccess::Available);

    Survey.RegionId = TEXT("Abyss.Other");
    TestEqual(TEXT("A closed source takes precedence over an open target"),
        GetExpeditionCampaignAccess(Survey, BorderlandOpen), EAccess::RegionLocked);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorReconnaissanceCatalogTest, "GirlSavior.Expeditions.Reconnaissance.Catalog.Validation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorReconnaissanceCatalogTest::RunTest(const FString& Parameters)
{
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Saved Camp asset loads"), SavedCamp))
    {
        return false;
    }

    auto* Camp = DuplicateObject(SavedCamp, GetTransientPackage());
    auto* Catalog = NewObject<UGirlSaviorExpeditionCatalog>(Camp);
    Camp->ExpeditionCatalog = Catalog;
    const FName Start(TEXT("Abyss.Start"));
    const FName Borderland(TEXT("Abyss.Borderland"));
    TestEqual(TEXT("Starting region identity is stable"), Catalog->GetStartingRegionId(), Start);
    auto* Shotgun = MakeWeaponSearch(TEXT("WeaponSearch.Shotgun"), TEXT("Shotgun"),
        TEXT("/Game/Maps/TestMaps/CombatPrototypeRoute.CombatPrototypeRoute"));
    auto* Rifle = MakeWeaponSearch(TEXT("WeaponSearch.AssaultRifle"), TEXT("AssaultRifle"),
        TEXT("/Game/Maps/Demo.Demo"));
    Catalog->Expeditions = {Shotgun, Rifle};
    FText Error;
    FGirlSaviorExpeditionSpec Spec;
    TestTrue(TEXT("A region-less old mission resolves with a region-less catalog"),
        Camp->ResolveExpedition(Shotgun->MissionId, Spec, Error));
    TestEqual(TEXT("An older definition belongs to Start"), Spec.RegionId, Start);
    Camp->ExpeditionCatalog = nullptr;
    TestTrue(TEXT("The legacy single-map Camp resolves"), Camp->ResolveExpedition(Camp->MissionId, Spec, Error));
    TestEqual(TEXT("The legacy single-map Camp belongs to Start"), Spec.RegionId, Start);
    Camp->ExpeditionCatalog = Catalog;

    FGirlSaviorExpeditionRegionDefinition StartRegion;
    StartRegion.RegionId = Start;
    StartRegion.DisplayName = FText::FromString(TEXT("Starting District"));
    StartRegion.NeighborRegionIds.Add(Borderland);
    FGirlSaviorExpeditionRegionDefinition BorderlandRegion;
    BorderlandRegion.RegionId = Borderland;
    BorderlandRegion.DisplayName = FText::FromName(Borderland);
    BorderlandRegion.NeighborRegionIds.Add(Start);
    const TArray<FGirlSaviorExpeditionRegionDefinition> Regions = {StartRegion, BorderlandRegion};
    Catalog->Regions = Regions;

    auto* Survey = DuplicateObject(Shotgun, GetTransientPackage());
    Survey->MissionId = TEXT("Reconnaissance.Fixture");
    Survey->Mode = EGirlSaviorExpeditionMode::Reconnaissance;
    Survey->RegionId = Start;
    Survey->RewardWeaponId = NAME_None;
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
    const auto AuthoredSurvey = Survey->Reconnaissance;

    if (!TestTrue(TEXT("The survey resolves against reciprocal regions"),
        Camp->ResolveExpedition(Survey->MissionId, Spec, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("The resolved survey preserves all identities and the landmark order"),
        Spec.RegionId == Start && Spec.Reconnaissance.TargetRegionId == Borderland
        && Spec.Reconnaissance.ObjectiveId == AuthoredSurvey.ObjectiveId
        && Spec.Reconnaissance.FirstLandmarkId == AuthoredSurvey.FirstLandmarkId
        && Spec.Reconnaissance.SecondLandmarkId == AuthoredSurvey.SecondLandmarkId
        && Spec.Reconnaissance.MapFindInstanceId == AuthoredSurvey.MapFindInstanceId);
    TestTrue(TEXT("Adding the survey preserves the older mission order"),
        Camp->GetListedMissionIds() == TArray<FName>{Shotgun->MissionId, Rifle->MissionId, Survey->MissionId});

    const auto RejectResolvedSurvey = [&](const TCHAR* Label)
    {
        FText ValidationError;
        TestFalse(Label, Camp->ResolveExpedition(Survey->MissionId, Spec, ValidationError));
        TestFalse(TEXT("The invalid content returns a diagnostic"), ValidationError.IsEmpty());
        Catalog->Regions = Regions;
        Survey->Reconnaissance = AuthoredSurvey;
    };
    Catalog->Regions.Add(StartRegion);
    RejectResolvedSurvey(TEXT("Duplicate region IDs are rejected"));
    Catalog->Regions[1].RegionId = NAME_None;
    RejectResolvedSurvey(TEXT("Missing region IDs are rejected"));
    Catalog->Regions[1].DisplayName = FText::GetEmpty();
    RejectResolvedSurvey(TEXT("Missing region display names are rejected"));
    Catalog->Regions[1].NeighborRegionIds.Reset();
    RejectResolvedSurvey(TEXT("One-way adjacency is rejected"));
    Catalog->Regions[0].NeighborRegionIds.Add(Start);
    RejectResolvedSurvey(TEXT("Self-links are rejected"));
    Catalog->Regions[0].NeighborRegionIds.Add(TEXT("Abyss.Unknown"));
    RejectResolvedSurvey(TEXT("Unknown neighbors are rejected"));
    Catalog->Regions[0].NeighborRegionIds.Reset();
    Catalog->Regions[1].NeighborRegionIds.Reset();
    RejectResolvedSurvey(TEXT("A known but non-adjacent target is rejected"));
    Survey->Reconnaissance.TargetRegionId = Start;
    RejectResolvedSurvey(TEXT("A survey cannot target its own region"));
    Survey->Reconnaissance.TargetRegionId = TEXT("Abyss.Unknown");
    RejectResolvedSurvey(TEXT("A survey target must be known"));
    Survey->RegionId = Borderland;
    Survey->Reconnaissance.TargetRegionId = Start;
    RejectResolvedSurvey(TEXT("A survey cannot target the region open by default"));
    Survey->RegionId = Start;

    Survey->Reconnaissance.FirstLandmarkId = NAME_None;
    RejectResolvedSurvey(TEXT("The first landmark must have an identity"));
    Survey->Reconnaissance.SecondLandmarkId = Survey->Reconnaissance.FirstLandmarkId;
    RejectResolvedSurvey(TEXT("The ordered landmarks must have distinct identities"));
    Survey->Reconnaissance.ObjectiveId = NAME_None;
    RejectResolvedSurvey(TEXT("A survey needs an objective identity"));
    Survey->Reconnaissance.MapFindInstanceId = NAME_None;
    RejectResolvedSurvey(TEXT("A survey needs a map find identity"));

    auto* DuplicatePair = DuplicateObject(Survey, GetTransientPackage());
    DuplicatePair->MissionId = TEXT("Reconnaissance.SamePair");
    DuplicatePair->Reconnaissance.ObjectiveId = TEXT("Survey.OtherObjective");
    DuplicatePair->Reconnaissance.MapFindInstanceId = TEXT("Survey.OtherMap");
    Catalog->Expeditions.Add(DuplicatePair);
    RejectResolvedSurvey(TEXT("A second mission cannot survey the same ordered pair"));
    Catalog->Expeditions.Pop();

    const FName Farland(TEXT("Abyss.Farland"));
    FGirlSaviorExpeditionRegionDefinition FarlandRegion;
    FarlandRegion.RegionId = Farland;
    FarlandRegion.DisplayName = FText::FromName(Farland);
    FarlandRegion.NeighborRegionIds.Add(Start);
    Catalog->Regions[0].NeighborRegionIds.Add(Farland);
    Catalog->Regions.Add(FarlandRegion);
    DuplicatePair->Reconnaissance.TargetRegionId = Farland;
    DuplicatePair->Reconnaissance.ObjectiveId = AuthoredSurvey.ObjectiveId;
    Catalog->Expeditions.Add(DuplicatePair);
    RejectResolvedSurvey(TEXT("Two surveys to distinct regions cannot reuse the objective identity"));
    Catalog->Regions[0].NeighborRegionIds.Add(Farland);
    Catalog->Regions.Add(FarlandRegion);
    DuplicatePair->Reconnaissance.ObjectiveId = TEXT("Survey.OtherObjective");
    DuplicatePair->Reconnaissance.MapFindInstanceId = AuthoredSurvey.MapFindInstanceId;
    RejectResolvedSurvey(TEXT("Two surveys to distinct regions cannot reuse the map find identity"));
    Catalog->Expeditions.Pop();

    Shotgun->Reconnaissance = AuthoredSurvey;
    TestFalse(TEXT("Another mode cannot carry a survey payload"),
        Camp->ResolveExpedition(Shotgun->MissionId, Spec, Error));
    FDataValidationContext WrongReceiver;
    TestEqual(TEXT("A real saved map with a different receiver cannot validate as a survey map"),
        Survey->IsDataValid(WrongReceiver), EDataValidationResult::Invalid);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSavedReconnaissanceRegionsTest, "GirlSavior.Expeditions.Reconnaissance.Catalog.SavedRegions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSavedReconnaissanceRegionsTest::RunTest(const FString& Parameters)
{
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestTrue(TEXT("The saved Camp references its published catalog"), SavedCamp && SavedCamp->ExpeditionCatalog))
    {
        return false;
    }
    const FName Start(TEXT("Abyss.Start"));
    const FName Borderland(TEXT("Abyss.Borderland"));
    const auto& Regions = SavedCamp->ExpeditionCatalog->Regions;
    TestEqual(TEXT("The published catalog has two explicitly authored region rows"), Regions.Num(), 2);
    const auto* StartRow = Regions.FindByPredicate([Start](const auto& Row) { return Row.RegionId == Start; });
    const auto* BorderlandRow = Regions.FindByPredicate([Borderland](const auto& Row) { return Row.RegionId == Borderland; });
    TestTrue(TEXT("The published catalog names both regions and connects them in both directions"),
        StartRow && BorderlandRow && !StartRow->DisplayName.IsEmptyOrWhitespace() && !BorderlandRow->DisplayName.IsEmptyOrWhitespace()
        && StartRow->NeighborRegionIds == TArray<FName>{Borderland} && BorderlandRow->NeighborRegionIds == TArray<FName>{Start});

    const TArray<FName> BaselineOrder = {TEXT("WeaponSearch.Shotgun"), TEXT("WeaponSearch.AssaultRifle"),
        TEXT("Rescue.Liora"), TEXT("Hunt.Stonebreaker"), TEXT("ResourceGathering.Weapon")};
    const TArray<FName> ListedIds = SavedCamp->GetListedMissionIds();
    TArray<FName> ListedBaselineOrder;
    for (const FName MissionId : ListedIds)
    {
        if (BaselineOrder.Contains(MissionId))
        {
            FGirlSaviorExpeditionSpec Spec;
            FText Error;
            if (TestTrue(FString::Printf(TEXT("The published mission %s resolves"), *MissionId.ToString()),
                SavedCamp->ResolveExpedition(MissionId, Spec, Error)))
            {
                TestEqual(TEXT("The baseline mission still belongs to Start"), Spec.RegionId, Start);
            }
            ListedBaselineOrder.Add(MissionId);
        }
    }
    TestTrue(TEXT("All baseline missions retain their published order"), ListedBaselineOrder == BaselineOrder);
    FDataValidationContext Validation;
    TestEqual(TEXT("The published Camp and its mission receivers validate"),
        SavedCamp->IsDataValid(Validation), EDataValidationResult::Valid);
    return true;
}
#endif
