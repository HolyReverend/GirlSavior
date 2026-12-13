#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedExpeditionLaunchTest, "GirlSavior.ExpeditionRoomSelection.Launch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGatheringLaunchPolicyTest, "GirlSavior.ExpeditionRoomSelection.GatheringLaunchPolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponLaunchPolicyTest, "GirlSavior.ExpeditionRoomSelection.WeaponLaunchPolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponAuthoredFallbackTest, "GirlSavior.ExpeditionRoomSelection.WeaponAuthoredFallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponLaunchPolicyTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    const FSoftObjectPath Supply(TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_SupplyVault.DA_ExpeditionAssembly_SupplyVault"));
    const FSoftObjectPath Guard(TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_AbandonedGuardroom.DA_ExpeditionAssembly_AbandonedGuardroom"));
    FGirlSaviorExpeditionSpec Spec;
    Spec.Mode = EGirlSaviorExpeditionMode::WeaponSearch;
    Spec.RegionId = TEXT("Abyss.Start");
    Spec.MissionId = TEXT("WeaponSearch.Shotgun");
    Spec.RewardWeaponId = TEXT("Shotgun");
    TestTrue(TEXT("Shotgun admits its own catalog"), IsSupportedGeneratedCatalogPath(Spec, Supply));
    TestFalse(TEXT("Shotgun cannot use the rifle catalog"), IsSupportedGeneratedCatalogPath(Spec, Guard));
    TestEqual(TEXT("The layout objective is the exact weapon ID"), GetGeneratedExpeditionObjectiveId(Spec), Spec.RewardWeaponId);

    Spec.RewardWeaponId = TEXT("AssaultRifle");
    TestFalse(TEXT("A swapped weapon reward cannot use the shotgun catalog"), IsSupportedGeneratedCatalogPath(Spec, Supply));
    Spec.MissionId = TEXT("WeaponSearch.AssaultRifle");
    TestTrue(TEXT("Rifle admits its own catalog"), IsSupportedGeneratedCatalogPath(Spec, Guard));
    TestFalse(TEXT("Rifle cannot use the shotgun catalog"), IsSupportedGeneratedCatalogPath(Spec, Supply));
    Spec.RegionId = TEXT("Abyss.Borderland");
    TestFalse(TEXT("The rifle catalog rejects a swapped region"), IsSupportedGeneratedCatalogPath(Spec, Guard));
    return true;
}

bool FGirlSaviorWeaponAuthoredFallbackTest::RunTest(const FString& Parameters)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestTrue(TEXT("The saved Camp supplies the catalog and build rules"),
        Camp && Camp->ExpeditionCatalog && Camp->ProgressionRules))
    {
        return false;
    }

    FGirlSaviorCampaignState Campaign;
    Campaign.UnlockedWeaponIds.Add(GirlSavior::Weapons::GetStarterWeaponId());
    for (const FName MissionId : {FName(TEXT("WeaponSearch.Shotgun")), FName(TEXT("WeaponSearch.AssaultRifle"))})
    {
        FText Error;
        const auto* Definition = Camp->ExpeditionCatalog->FindUniqueExpedition(MissionId, Error);
        auto* Catalog = Definition ? Definition->LaunchPolicy.AssemblyCatalog.LoadSynchronous() : nullptr;
        if (!TestNotNull(TEXT("Load the card's generated catalog"), Catalog))
        {
            return false;
        }

        FGirlSaviorExpeditionLaunch CardLaunch;
        CardLaunch.RunId = FGuid::NewGuid();
        CardLaunch.MissionId = MissionId;
        CardLaunch.MissionDefinition = FSoftObjectPath(Definition);
        CardLaunch.MissionSpec = Definition->MakeSpec();
        CardLaunch.ExpeditionMap = Definition->DestinationMap;
        CardLaunch.CampMap = Camp->CampMap;
        CardLaunch.WeaponTable = Camp->WeaponTable;
        CardLaunch.PermanentBuild.ExperienceRules = Camp->ProgressionRules->ExperienceRules;
        if (!TestTrue(TEXT("Load the saved weapon type"), Camp->ExpeditionCatalog->TryResolveDepartureType(
                CardLaunch.MissionSpec.Mode, CardLaunch.TypeSnapshot, Error)))
        {
            return false;
        }

        auto SavedShapes = MoveTemp(Catalog->Shapes);
        ON_SCOPE_EXIT { Catalog->Shapes = MoveTemp(SavedShapes); };
        auto FallbackLaunch = CardLaunch;
        TestTrue(FString::Printf(TEXT("%s falls back to its own fixed map"), *MissionId.ToString()),
            GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Definition->LaunchPolicy.AssemblyCatalog,
                Campaign, 0, FallbackLaunch, Error) && !FallbackLaunch.IsGeneratedLayout()
            && FallbackLaunch.ExpeditionMap == Definition->DestinationMap && FallbackLaunch.ValidateMission(Error));

        const auto* Fallback = Definition->DestinationMap.LoadSynchronous();
        AGirlSaviorExpeditionRoute* Route = nullptr;
        if (Fallback && Fallback->PersistentLevel)
        {
            for (AActor* Actor : Fallback->PersistentLevel->Actors)
            {
                if ((Route = Cast<AGirlSaviorExpeditionRoute>(Actor)) != nullptr)
                {
                    break;
                }
            }
        }
        if (!TestTrue(TEXT("The fixed map has the early extraction volume"), Route && Route->EarlyExtraction
            && Route->EarlyExtraction->InteractionVolume))
        {
            return false;
        }
        auto& Zone = *Route->EarlyExtraction->InteractionVolume;
        const FVector OriginalLocation = Zone.GetRelativeLocation();
        ON_SCOPE_EXIT { Zone.SetRelativeLocation(OriginalLocation); };
        Zone.SetRelativeLocation(OriginalLocation + FVector(100000.0));
        auto BrokenFallbackLaunch = CardLaunch;
        TestFalse(TEXT("Preflight rejects fallback when its retreat is unreachable"),
            GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Definition->LaunchPolicy.AssemblyCatalog,
                Campaign, 0, BrokenFallbackLaunch, Error));
    }
    return true;
}

bool FGirlSaviorGatheringLaunchPolicyTest::RunTest(const FString& Parameters)
{
    const auto* Definition = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_ResourceGathering.DA_Expedition_ResourceGathering"));
    if (!TestNotNull(TEXT("Saved Gathering card"), Definition))
    {
        return false;
    }

    const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> StartingCatalog(FSoftObjectPath(
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_ResourceGathering.DA_ExpeditionAssembly_ResourceGathering")));
    const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> BorderlandCatalog(FSoftObjectPath(
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_ResourceGatheringBorderland.DA_ExpeditionAssembly_ResourceGatheringBorderland")));
    auto Spec = Definition->MakeSpec();
    Spec.LaunchPolicy.Policy = EGirlSaviorExpeditionLaunchPolicy::Generated;
    Spec.LaunchPolicy.AssemblyCatalog = StartingCatalog;
    FText Error;
    TestTrue(TEXT("Starting Gathering accepts its own generation catalog"), Spec.ValidateLaunchPolicy(Error));
    Spec.LaunchPolicy.AssemblyCatalog = BorderlandCatalog;
    TestFalse(TEXT("The starting card cannot use the Borderland catalog"), Spec.ValidateLaunchPolicy(Error));
    Spec.MissionId = TEXT("ResourceGathering.Borderland");
    Spec.RegionId = TEXT("Abyss.Borderland");
    TestTrue(TEXT("The Borderland card accepts its own catalog"), Spec.ValidateLaunchPolicy(Error));
    Spec.LaunchPolicy.Policy = EGirlSaviorExpeditionLaunchPolicy::AuthoredTeachingThenGenerated;
    TestFalse(TEXT("Gathering cannot enroll in a rescue teaching lesson"), Spec.ValidateLaunchPolicy(Error));
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FGirlSaviorGatheringSavedCatalogTest, "GirlSavior.ExpeditionRoomSelection.GatheringSavedCatalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FGirlSaviorGatheringSavedCatalogTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    OutBeautifiedNames = {TEXT("Starting"), TEXT("Borderland")};
    OutTestCommands = {TEXT("ResourceGathering.Weapon"), TEXT("ResourceGathering.Borderland")};
}

bool FGirlSaviorGatheringSavedCatalogTest::RunTest(const FString& Parameters)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    FText Error;
    const auto* Definition = Camp && Camp->ExpeditionCatalog
        ? Camp->ExpeditionCatalog->FindUniqueExpedition(FName(*Parameters), Error) : nullptr;
    auto* Catalog = Definition ? Definition->LaunchPolicy.AssemblyCatalog.LoadSynchronous() : nullptr;
    if (!TestNotNull(TEXT("Saved normal Table Gathering catalog"), Catalog)
        || !TestTrue(TEXT("Normal departure policy is Generated"), Definition->LaunchPolicy.Policy == EGirlSaviorExpeditionLaunchPolicy::Generated))
    {
        return false;
    }
    if (!TestEqual(TEXT("The regional catalog keeps the selected region"), Catalog->RegionId, Definition->MakeSpec().RegionId)
        || !TestTrue(TEXT("The authored fallback is the same regional card"), Catalog->FallbackDefinition.LoadSynchronous() == Definition))
    {
        return false;
    }

    const auto* Shell = Catalog->DestinationMap.LoadSynchronous();
    const AGirlSaviorCombatEncounter* ShellEncounter = nullptr;
    if (Shell && Shell->PersistentLevel)
    {
        for (const AActor* Actor : Shell->PersistentLevel->Actors)
        {
            if (const auto* Encounter = Cast<AGirlSaviorCombatEncounter>(Actor))
            {
                ShellEncounter = Encounter;
                break;
            }
        }
    }
    if (!TestTrue(TEXT("The saved shell can apply departure wave tuning before placing rooms"),
        ShellEncounter && ShellEncounter->WaveSettings && ShellEncounter->WaveSettings->IsConfigurationValid()))
    {
        return false;
    }

    FGirlSaviorCampaignState Campaign;
    Campaign.UnlockedWeaponIds.Add(GirlSavior::Weapons::GetStarterWeaponId());
    FGirlSaviorExpeditionLaunch CardLaunch;
    CardLaunch.MissionId = Definition->MissionId;
    CardLaunch.MissionDefinition = FSoftObjectPath(Definition);
    CardLaunch.MissionSpec = Definition->MakeSpec();
    CardLaunch.ExpeditionMap = CardLaunch.MissionSpec.DestinationMap;
    CardLaunch.CampMap = Camp->CampMap;
    CardLaunch.WeaponTable = Camp->WeaponTable;
    CardLaunch.PermanentBuild.ExperienceRules = Camp->ProgressionRules->ExperienceRules;
    if (!TestTrue(TEXT("The departure uses the saved Gathering type"), Camp->ExpeditionCatalog->TryResolveDepartureType(
            CardLaunch.MissionSpec.Mode, CardLaunch.TypeSnapshot, Error)))
    {
        return false;
    }

    TSet<FIntPoint> MergeCenters;
    for (int32 Seed = 0; Seed < 16; ++Seed)
    {
        auto Launch = CardLaunch;
        Launch.RunId = FGuid::NewGuid();
        if (!TestTrue(FString::Printf(TEXT("Starter seed %d fits the generated shell"), Seed),
                GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Definition->LaunchPolicy.AssemblyCatalog,
                    Campaign, Seed, Launch, Error) && Launch.IsGeneratedLayout() && Launch.ValidateMission(Error)))
        {
            AddInfo(Error.ToString());
            return false;
        }
        const auto& Layout = Launch.AssemblyRecord->Layout;
        const auto* Merge = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == TEXT("Merge"); });
        if (!TestNotNull(TEXT("The merge has a separate room role"), Merge))
        {
            return false;
        }
        MergeCenters.Add(Merge->GridCenter);
    }
    TestTrue(TEXT("Same-progress seeds produce physically different merge positions"), MergeCenters.Num() > 1);

    const auto* ApproachVariant = Catalog->Variants.FindByPredicate([](const auto& Variant)
        { return Variant.AllowedSlotRoles.Contains(TEXT("Approach")); });
    if (!TestNotNull(TEXT("The approach supplies an ordinary wave fixture"), ApproachVariant))
    {
        return false;
    }
    {
        auto SavedVariants = Catalog->Variants;
        ON_SCOPE_EXIT { Catalog->Variants = MoveTemp(SavedVariants); };
        for (auto& Variant : Catalog->Variants)
        {
            if (Variant.AllowedSlotRoles.Contains(TEXT("Merge")))
            {
                Variant.WaveProfile = ApproachVariant->WaveProfile;
                Variant.WaveMode = ApproachVariant->WaveMode;
                Variant.Type = ApproachVariant->Type;
                Variant.UsableApproaches = ApproachVariant->UsableApproaches;
                Variant.MinimumUsableApproaches = ApproachVariant->MinimumUsableApproaches;
                Variant.RoomCapacity = ApproachVariant->RoomCapacity;
                Variant.ApproachCapacity = ApproachVariant->ApproachCapacity;
            }
        }
        auto UnsafeMerge = CardLaunch;
        UnsafeMerge.RunId = FGuid::NewGuid();
        TestTrue(TEXT("A wave in the reserved quiet merge uses the authored fallback"),
            GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Definition->LaunchPolicy.AssemblyCatalog,
                Campaign, 0, UnsafeMerge, Error) && UnsafeMerge.ExpeditionMap == Definition->DestinationMap);
    }

    auto SavedShapes = MoveTemp(Catalog->Shapes);
    const auto SavedFallback = Catalog->FallbackDefinition;
    ON_SCOPE_EXIT
    {
        Catalog->Shapes = MoveTemp(SavedShapes);
        Catalog->FallbackDefinition = SavedFallback;
    };
    auto FallbackLaunch = CardLaunch;
    FallbackLaunch.RunId = FGuid::NewGuid();
    TestTrue(TEXT("Unavailable generation selects the validated authored map of the same card"),
        GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Definition->LaunchPolicy.AssemblyCatalog,
            Campaign, 0, FallbackLaunch, Error) && !FallbackLaunch.IsGeneratedLayout()
        && FallbackLaunch.ExpeditionMap == Definition->DestinationMap && FallbackLaunch.ValidateMission(Error));
    const auto* FallbackWorld = Definition->DestinationMap.LoadSynchronous();
    AGirlSaviorLootCache* EarlyCache = nullptr;
    if (FallbackWorld && FallbackWorld->PersistentLevel)
    {
        for (AActor* Actor : FallbackWorld->PersistentLevel->Actors)
        {
            auto* Cache = Cast<AGirlSaviorLootCache>(Actor);
            if (Cache && Cache->CacheId == CardLaunch.MissionSpec.ResourceGathering.EarlyTargetCacheId)
            {
                EarlyCache = Cache;
                break;
            }
        }
    }
    if (TestNotNull(TEXT("The authored fallback has the expected first cache"), EarlyCache))
    {
        const auto SavedCacheDefinition = EarlyCache->CacheDefinition;
        ON_SCOPE_EXIT { EarlyCache->CacheDefinition = SavedCacheDefinition; };
        EarlyCache->CacheDefinition = nullptr;
        TestFalse(TEXT("Preflight rejects an authored cache lacking its loot definition"),
            GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Definition->LaunchPolicy.AssemblyCatalog,
                Campaign, 0, FallbackLaunch, Error));
    }
    Catalog->FallbackDefinition.Reset();
    TestFalse(TEXT("Generation failure without an authored fallback rejects the departure"),
        GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Definition->LaunchPolicy.AssemblyCatalog,
            Campaign, 0, FallbackLaunch, Error));
    return true;
}

bool FGirlSaviorGeneratedExpeditionLaunchTest::RunTest(const FString& Parameters)
{
    const auto* CampDefinition = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    const auto* Rescue = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora.DA_Expedition_RescueLiora"));
    if (!TestNotNull(TEXT("Saved Camp"), CampDefinition) || !TestNotNull(TEXT("Authored Liora card"), Rescue))
    {
        return false;
    }

    auto* Instance = NewObject<UGameInstance>();
    auto* Session = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(Instance);
    Profile->SetTestStorage(FGuid::NewGuid(), false, true);
    Session->SetWeaponProfileForTest(Profile);

    const TSoftObjectPtr<UWorld> Shell(FSoftObjectPath(TEXT("/Game/Maps/TestMaps/RescueLioraGenerated.RescueLioraGenerated")));
    const auto MakeWorld = [Instance](const TSoftObjectPtr<UWorld>& Map, int32 Prefix)
    {
        const FString Name = UWorld::ConvertToPIEPackageName(Map.ToSoftObjectPath().GetLongPackageName(), Prefix);
        auto* World = UWorld::CreateWorld(EWorldType::PIE, false, TEXT("GeneratedLaunchFixture"), CreatePackage(*Name));
        if (World)
        {
            World->SetGameInstance(Instance);
        }
        return World;
    };
    UWorld* Camp = MakeWorld(CampDefinition->CampMap, 64001);
    UWorld* Generated = MakeWorld(Shell, 64002);
    UWorld* Fixed = MakeWorld(Rescue->DestinationMap, 64003);
    ON_SCOPE_EXIT
    {
        for (auto* World : { Camp, Generated, Fixed })
        {
            if (World) { World->DestroyWorld(false); }
        }
    };
    if (!Camp || !Generated || !Fixed)
    {
        AddError(TEXT("Unable to create isolated launch worlds."));
        return false;
    }

    FText Error;
    int32 DispatchCount = 0;
    FString Options;
    TSoftObjectPtr<UWorld> Destination;
    const auto Capture = [&DispatchCount, &Options, &Destination](UWorld&, const TSoftObjectPtr<UWorld>& Map, const FString& Token)
    {
        ++DispatchCount;
        Options = TEXT("?") + Token;
        Destination = Map;
        return true;
    };
    const auto ResolveRescue = [Rescue, CampDefinition](FGirlSaviorExpeditionSelection& Selection, FText&)
    {
        Selection.Mission = Rescue->MakeSpec();
        Selection.ProgressionRules = CampDefinition->ProgressionRules;
        return true;
    };
    const auto Launch = [&]()
    {
        return Session->RequestLaunch(*Camp, *CampDefinition, ResolveRescue, Error);
    };
    auto* FreshSession = NewObject<UGirlSaviorExpeditionSessionSubsystem>(Instance);
    FreshSession->SetWeaponProfileForTest(Profile);
    FreshSession->SetNextDispatchForTest(Capture);
    if (!TestTrue(TEXT("The first Liora departure uses the generated shell without route flags"),
            FreshSession->RequestLaunch(*Camp, *CampDefinition, ResolveRescue, Error) && Destination == Shell))
    {
        AddInfo(Error.ToString());
        return false;
    }
    FGirlSaviorExpeditionLaunch Lesson;
    if (!TestTrue(TEXT("The first lesson claims a runtime route without fallback"),
        FreshSession->ClaimLaunch(*Generated, Options, Lesson, Error) == EGirlSaviorExpeditionClaim::Claimed
        && Lesson.AssemblyRecord && Lesson.AssemblyRecord->RuntimePlan && !Lesson.AssemblyRecord->bAuthoredFallback))
    {
        return false;
    }
    const auto& Layout = Lesson.AssemblyRecord->Layout;
    const auto& LessonPlan = *Lesson.AssemblyRecord->RuntimePlan;
    const auto& Teaching = Lesson.MissionSpec.LaunchPolicy.TeachingRoomIds;
    TestEqual(TEXT("All three introductions are mandatory"), Teaching.Num(), 3);
    for (int32 Index = 0; Index < Teaching.Num(); ++Index)
    {
        const FName Id = Teaching[Index];
        TestTrue(TEXT("Introductory waves precede the hearth on both paths"),
            LessonPlan.PrimaryPath.IsValidIndex(Index + 1) && LessonPlan.PrimaryPath[Index + 1] == Id
            && LessonPlan.AlternatePath.IsValidIndex(Index + 1) && LessonPlan.AlternatePath[Index + 1] == Id
            && Layout.Rooms.ContainsByPredicate([Id](const auto& Row) { return Row.SlotId == Id && !Row.WaveProfile.IsNull(); }));
    }
    DispatchCount = 0;

    Session->SetNextDispatchForTest(Capture);
    Session->SetGeneratedLaunchForTest(17, EGirlSaviorGeneratedLaunchFault::RejectPreflight);
    TestFalse(TEXT("Failure of generation and its fallback returns an error before travel"), Launch());
    TestTrue(TEXT("Camp stays idle with a diagnostic"), !Error.IsEmpty() && !Session->IsLaunchPendingFrom(*Camp) && DispatchCount == 0);

    Session->SetGeneratedLaunchForTest(17, EGirlSaviorGeneratedLaunchFault::None);
    if (!TestTrue(TEXT("The same confirmed Table selection can retry"), Launch()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Prepared launch targets the generated shell and holds input"), Destination == Shell
        && Session->ShouldHoldGeneratedInput(*Generated));
    TestFalse(TEXT("A second launch cannot replace the admitted record"), Launch());
    FGirlSaviorExpeditionLaunch Claimed;
    TestTrue(TEXT("An authored world cannot claim the generated token"),
        Session->ClaimLaunch(*Fixed, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Rejected);
    TestTrue(TEXT("Expected world claims exactly once"),
        Session->ClaimLaunch(*Generated, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Claimed);
    if (!TestTrue(TEXT("Trusted snapshot contains one generated record"), Claimed.AssemblyRecord.IsValid()
        && !Claimed.AssemblyRecord->bAuthoredFallback))
    {
        return false;
    }
    const FGuid GeneratedRun = Claimed.RunId;
    TestFalse(TEXT("Claim alone cannot start gameplay"), Session->CommitLaunch(*Generated, GeneratedRun, Error));
    TestFalse(TEXT("Wrong world cannot release the hold"), Session->AcknowledgeGeneratedLayout(*Fixed, GeneratedRun));
    TestFalse(TEXT("Stale run cannot release the hold"), Session->AcknowledgeGeneratedLayout(*Generated, FGuid::NewGuid()));
    TestTrue(TEXT("A duplicate claim leaves the original intact"),
        Session->ClaimLaunch(*Generated, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Duplicate);
    TestTrue(TEXT("Generated setup may enter safe recovery before admission"), Session->EnterRecovery(*Generated, GeneratedRun, Error));
    TestFalse(TEXT("Late readiness cannot commit a failed run"), Session->AcknowledgeGeneratedLayout(*Generated, GeneratedRun));
    TestTrue(TEXT("Recovery preserves the input hold and authorizes safe return"), Session->ShouldHoldGeneratedInput(*Generated)
        && Session->CanReturn(*Generated) && Profile->GetCampaignSave()->GetPendingExpeditionResult() == nullptr);
    Session->SetNextDispatchForTest(Capture);
    TestTrue(TEXT("Failed setup can return to Camp"), Session->RequestReturn(*Generated, Error));
    Session->NotifyCampReady(*Camp);

    Session->SetNextDispatchForTest(Capture);
    Session->SetGeneratedLaunchForTest(17, EGirlSaviorGeneratedLaunchFault::UseFallback);
    const auto MismatchedRescue = [Rescue, CampDefinition](FGirlSaviorExpeditionSelection& Selection, FText&)
    {
        Selection.Mission = Rescue->MakeSpec();
        Selection.ProgressionRules = CampDefinition->ProgressionRules;
        Selection.Mission.RescueChargeDurationSeconds += 1.f;
        return true;
    };
    const int32 DispatchesBeforeFallback = DispatchCount;
    TestFalse(TEXT("A selection that changes the authored objective timing stays at the Table"),
        Session->RequestLaunch(*Camp, *CampDefinition, MismatchedRescue, Error));
    TestEqual(TEXT("The stale selection did not dispatch"), DispatchCount, DispatchesBeforeFallback);

    const auto* VerifiedState = Profile->GetCampaignSave()->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("The generated launch fixture has a committed campaign"), VerifiedState))
    {
        return false;
    }
    FGirlSaviorExpeditionLaunch FallbackCandidate;
    FallbackCandidate.RunId = FGuid::NewGuid();
    FallbackCandidate.MissionId = Rescue->MissionId;
    FallbackCandidate.MissionSpec = Rescue->MakeSpec();
    FallbackCandidate.ExpeditionMap = FallbackCandidate.MissionSpec.DestinationMap;
    FallbackCandidate.PermanentBuild.ExperienceRules = CampDefinition->ProgressionRules->ExperienceRules;
    if (!TestTrue(TEXT("Resolve the departure type snapshot used by the Table"),
        CampDefinition->ExpeditionCatalog->TryResolveDepartureType(FallbackCandidate.MissionSpec.Mode,
            FallbackCandidate.TypeSnapshot, Error)))
    {
        return false;
    }
    auto StandardCandidate = FallbackCandidate;
    TestTrue(TEXT("The saved policy can prepare a finite encounter catalog through the runtime planner without test overrides"),
        GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(Rescue->LaunchPolicy.AssemblyCatalog,
            *VerifiedState, 17, StandardCandidate, Error) && StandardCandidate.ExpeditionMap == Shell
        && StandardCandidate.AssemblyRecord.IsValid() && !StandardCandidate.AssemblyRecord->bAuthoredFallback
        && StandardCandidate.AssemblyRecord->Catalog == Rescue->LaunchPolicy.AssemblyCatalog.ToSoftObjectPath());
    auto MatchingFallback = FallbackCandidate;
    TestTrue(TEXT("The fallback owner accepts the same fixture with the authored objective timing"),
        GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(*VerifiedState, 17, {},
            EGirlSaviorGeneratedLaunchFault::UseFallback, MatchingFallback, Error));
    FallbackCandidate.MissionSpec.RescueChargeDurationSeconds += 1.f;
    TestFalse(TEXT("The fallback owner rejects different objective timing independently of Table admission"),
        GirlSavior::ExpeditionAssembly::TryPrepareGeneratedExpeditionLaunch(*VerifiedState, 17, {},
            EGirlSaviorGeneratedLaunchFault::UseFallback, FallbackCandidate, Error));
    Session->SetGeneratedLaunchForTest(17, EGirlSaviorGeneratedLaunchFault::UseFallback);
    if (!TestTrue(TEXT("Verified same-mission fallback can depart"), Launch()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Fallback retains the authored destination"), Destination == Rescue->DestinationMap);
    TestTrue(TEXT("Authored destination receives its fixed route and fallback record"),
        Session->ClaimLaunch(*Fixed, Options, Claimed, Error) == EGirlSaviorExpeditionClaim::Claimed
        && Claimed.AssemblyRecord.IsValid() && Claimed.AssemblyRecord->bAuthoredFallback
        && Claimed.AssemblyRecord->Layout.Rooms.Num() == 13 && !Session->ShouldHoldGeneratedInput(*Fixed));
    return true;
}

#endif
