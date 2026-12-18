#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/AllOf.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionNavigationCue.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Rooms/GirlSaviorFixedResourceGatheringRouteValidation.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "GameFramework/PlayerStart.h"
#include "UObject/LinkerInstancingContext.h"

namespace
{
UWorld* LoadSavedWorld(const TSoftObjectPtr<UWorld>& Map)
{
    const FName SourcePackage = Map.ToSoftObjectPath().GetLongPackageFName();
    const FName InstanceName = MakeUniqueObjectName(nullptr, UPackage::StaticClass(), TEXT("/Temp/ResourceGatheringAutomation"));
    UPackage* InstancePackage = CreatePackage(*InstanceName.ToString());
    InstancePackage->SetFlags(RF_Transient);
    FLinkerInstancingContext InstancingContext;
    InstancingContext.AddPackageMapping(SourcePackage, InstanceName);

    UWorld::WorldTypePreLoadMap.Add(InstanceName, EWorldType::EditorPreview);
    ON_SCOPE_EXIT { UWorld::WorldTypePreLoadMap.Remove(InstanceName); };
    UPackage* LoadedPackage = LoadPackage(InstancePackage, *SourcePackage.ToString(), LOAD_None, nullptr, &InstancingContext);
    return LoadedPackage ? UWorld::FindWorldInPackage(LoadedPackage) : nullptr;
}

FAutoConsoleCommandWithWorld TestResourceGatheringLethalClaim(
    TEXT("GirlSavior.TestGatheringLethalClaim"),
    TEXT("In isolated PIE at the available shared cache, queue the actual claim and defeat the hero before checkpoint arbitration."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        FString Profile;
        if (!World || World->WorldType != EWorldType::PIE
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile))
        {
            return;
        }

        TActorIterator<AGirlSaviorCombatEncounter> Encounter(World);
        auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
        auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
        auto* Campaign = UGameInstance::GetSubsystem<UGirlSaviorCampaignSaveSubsystem>(World->GetGameInstance());
        const auto* SharedCache = Route ? Route->LootCaches.FindByPredicate([](const auto& Cache)
            { return IsValid(Cache) && Cache->CacheId == FName(TEXT("ResourceGathering.Cache.Shared")); }) : nullptr;
        FText Error;
        if (!Hero || !Route || !Campaign || Campaign->GetPendingExpeditionResult()
            || Route->DescribeObjective().Kind != EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches
            || Route->DescribeObjective().CurrentCount != 1
            || !SharedCache || !(*SharedCache)->IsPawnInReach(*Hero)
            || !Route->TryInteract(*Hero, Error) || Route->DescribeObjective().CurrentCount != 1)
        {
            UE_LOG(LogTemp, Error, TEXT("Gathering lethal claim fixture cannot queue the shared cache: %s"), *Error.ToString());
            return;
        }
        const int64 BeforeDeathGeneration = Campaign->GetGeneration();
        FGirlSaviorDamageSpec Damage;
        Damage.Magical = 5000.f;
        Damage.SourceFaction = EGirlSaviorFaction::Enemy;
        Damage.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
        Damage.SourceId = TEXT("ResourceGathering.Test.LethalClaim");
        Damage.Cause = FText::AsCultureInvariant(TEXT("Gathering lethal claim fixture"));
        const auto DamageResult = Hero->GetDamageReceiver()->ResolveDamage(Damage);
        const auto* Receipt = Campaign->GetPendingExpeditionResult();
        if (!DamageResult.bKilled || !Receipt || Receipt->RunId != Encounter->GetCampRunId()
            || Receipt->Report.Request.Ending != EGirlSaviorExpeditionEnding::Defeated
            || Receipt->Report.Request.Objective.CurrentCount != 1 || Receipt->Report.Request.Objective.bCompleted
            || Receipt->Report.Request.Experience.EarnedExperience.ObjectiveExperience != 0
            || Campaign->GetGeneration() != BeforeDeathGeneration + 1
            || Receipt->ResourceCredits.FindRef(TEXT("BuildingMaterials")) != 2
            || Receipt->ResourceCredits.Contains(TEXT("HardenedCore"))
            || Receipt->ResourceCredits.Contains(TEXT("MountingAssembly")))
        {
            UE_LOG(LogTemp, Error, TEXT("Gathering lethal claim fixture did not settle the earlier claim alone."));
            return;
        }
        UE_LOG(LogTemp, Display, TEXT("Gathering lethal claim PASS run=%s generation=%lld targets=1 objectiveXp=0"),
            *Receipt->RunId.ToString(), Campaign->GetGeneration());
    }));

template <typename ActorType>
ActorType* FindSingleSavedActor(FAutomationTestBase& Test, const ULevel& Level, const TCHAR* Description)
{
    ActorType* Found = nullptr;
    int32 Count = 0;
    for (AActor* Actor : Level.Actors)
    {
        if (auto* Candidate = Cast<ActorType>(Actor))
        {
            Found = Candidate;
            ++Count;
        }
    }
    return Test.TestEqual(Description, Count, 1) ? Found : nullptr;
}

void CheckSavedCache(FAutomationTestBase& Test, const AGirlSaviorLootCache& Cache, const TCHAR* CacheId,
    const AGirlSaviorCombatRoom& Room, const TCHAR* DefinitionName, bool bRequiresObjective,
    const TArray<FGirlSaviorMaterialAward>& ExpectedAwards, const TArray<FName>& ExpectedPool)
{
    const FString Label(CacheId);
    Test.TestEqual(Label + TEXT(" has the planned cache ID"), Cache.CacheId, FName(CacheId));
    Test.TestEqual(Label + TEXT(" uses that ID as the interaction source"), Cache.SourceId, FName(CacheId));
    Test.TestTrue(Label + TEXT(" is configured as a loot cache with the expected objective requirement"),
        Cache.InteractionKind == EGirlSaviorExpeditionInteractionKind::LootCache
        && Cache.bRequiresObjective == bRequiresObjective);
    Test.TestTrue(Label + TEXT(" is bound to and placed in its assigned room"),
        Cache.RequiredRoomId == Room.RoomId && Room.ContainsPoint(Cache.GetActorLocation()));
    Test.TestEqual(Label + TEXT(" uses the saved loot cache Blueprint"), Cache.GetClass()->GetPathName(),
        FString(TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C")));
    const auto* Definition = Cache.CacheDefinition.Get();
    if (!Test.TestNotNull(Label + TEXT(" has a saved loot definition"), Definition))
    {
        return;
    }
    Test.TestEqual(Label + TEXT(" uses its dedicated loot definition"), Definition->GetPathName(),
        FString::Printf(TEXT("/Game/Data/DataAssets/Expeditions/Loot/%s.%s"), DefinitionName, DefinitionName));
    Test.TestTrue(Label + TEXT(" grants the exact fixed awards"),
        Definition->FixedAwards.Num() == ExpectedAwards.Num()
        && Algo::AllOf(ExpectedAwards, [Definition](const FGirlSaviorMaterialAward& Award)
        {
            return Definition->FixedAwards.Contains(Award);
        }));
    TArray<FName> SortedPool = Definition->RandomMaterialPool;
    SortedPool.Sort(FNameLexicalLess());
    Test.TestTrue(Label + TEXT(" has the exact random material pool"), SortedPool == ExpectedPool);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringSavedMapTest, "GirlSavior.Expeditions.ResourceGathering.SavedMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringSavedMapTest::RunTest(const FString& Parameters)
{
    const auto* SavedCamp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Load the saved Camp definition"), SavedCamp))
    {
        return false;
    }
    const UWorld* CampWorld = LoadSavedWorld(SavedCamp->CampMap);
    if (!TestNotNull(TEXT("Load the saved Camp map"), CampWorld)
        || !TestNotNull(TEXT("The Camp map has a persistent level"), CampWorld->PersistentLevel.Get()))
    {
        return false;
    }
    const auto* Table = FindSingleSavedActor<AGirlSaviorExpeditionTable>(*this, *CampWorld->PersistentLevel,
        TEXT("Camp has one saved Expedition Table"));
    if (!TestTrue(TEXT("The placed Expedition Table uses the saved Camp definition"), Table && Table->GetCatalog() == SavedCamp))
    {
        return false;
    }

    const FName MissionId(TEXT("ResourceGathering.Weapon"));
    const TArray<FName> ExpectedOrder{TEXT("WeaponSearch.Shotgun"), TEXT("WeaponSearch.AssaultRifle"),
        TEXT("Rescue.Liora"), TEXT("Hunt.Stonebreaker"), MissionId, TEXT("Reconnaissance.Borderland"),
        TEXT("ResourceGathering.Borderland"), TEXT("Rescue.Ida"), TEXT("Rescue.Saira")};
    TestTrue(TEXT("The Weapon gathering mission keeps its place in the saved catalog"),
        SavedCamp->GetListedMissionIds() == ExpectedOrder);
    const auto* Catalog = SavedCamp->ExpeditionCatalog.Get();
    if (!TestNotNull(TEXT("Camp uses a saved expedition catalog"), Catalog))
    {
        return false;
    }
    FText Error;
    const auto* Definition = Catalog->FindUniqueExpedition(MissionId, Error);
    TestEqual(TEXT("The pilot uses its dedicated mission asset"), GetPathNameSafe(Definition),
        FString(TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_ResourceGathering.DA_Expedition_ResourceGathering")));

    FGirlSaviorExpeditionSpec Spec;
    if (!SavedCamp->ResolveExpedition(MissionId, Spec, Error))
    {
        AddError(FString::Printf(TEXT("The saved Expedition Table cannot resolve ResourceGathering.Weapon: %s"), *Error.ToString()));
        return false;
    }
    TestTrue(TEXT("The pilot uses the fixed two-branch resource gathering mode and an existing card icon"),
        Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
        && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchResourceGathering
        && Spec.LocationIcon);
    TestEqual(TEXT("The pilot points to the saved gathering world"), Spec.DestinationMap.ToSoftObjectPath().GetLongPackageFName(),
        FName(TEXT("/Game/Maps/TestMaps/ResourceGathering")));
    TestTrue(TEXT("The pilot uses the published weapon loot profile and its ordinary room cap"),
        Spec.CombatLootProfile && Spec.CombatLootProfile->GetPathName() ==
            TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon")
        && Spec.CombatLootProfile->OrdinaryMaterialId == FName(TEXT("TwilightAlloyShard"))
        && Spec.CombatLootProfile->OrdinaryUnitsPerRoom == 3);
    const auto& Gathering = Spec.ResourceGathering;
    TestEqual(TEXT("Saved objective ID"), Gathering.ObjectiveId, FName(TEXT("ResourceGathering.OpenMarkedCaches")));
    TestEqual(TEXT("Saved early target ID"), Gathering.EarlyTargetCacheId, FName(TEXT("ResourceGathering.Cache.Early")));
    TestEqual(TEXT("Saved shared target ID"), Gathering.SharedTargetCacheId, FName(TEXT("ResourceGathering.Cache.Shared")));
    TestTrue(TEXT("The posted reward is one core, six building materials and one mounting assembly"),
        Gathering.ObjectiveAwards == TArray<FGirlSaviorMaterialAward>{
            {TEXT("BuildingMaterials"), 6}, {TEXT("HardenedCore"), 1}, {TEXT("MountingAssembly"), 1}});

    UWorld* World = LoadSavedWorld(Spec.DestinationMap);
    if (!TestNotNull(TEXT("Load an isolated copy of the saved gathering route"), World)
        || !TestNotNull(TEXT("The route has a persistent level"), World->PersistentLevel.Get()))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::EditorPreview).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->InitWorld(UWorld::InitializationValues()
        .AllowAudioPlayback(false).RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).EnableTraceCollision(true).SetTransactional(false).CreateFXSystem(false));
    World->UpdateWorldComponents(false, false);

    auto* Route = FindSingleSavedActor<AGirlSaviorExpeditionRoute>(*this, *World->PersistentLevel,
        TEXT("The gathering map has one saved expedition route"));
    auto* Encounter = FindSingleSavedActor<AGirlSaviorCombatEncounter>(*this, *World->PersistentLevel,
        TEXT("The gathering map has one saved encounter"));
    FindSingleSavedActor<AGirlSaviorCombatFeedbackPresenter>(*this, *World->PersistentLevel,
        TEXT("The gathering map has one saved combat feedback presenter"));
    auto* SavedGate = FindSingleSavedActor<AGirlSaviorCombatDoor>(*this, *World->PersistentLevel,
        TEXT("The gathering map has one saved combat door"));
    if (!Route || !Encounter || !SavedGate)
    {
        return false;
    }
    TestFalse(TEXT("The saved gate starts closed"), SavedGate->bStartsOpen);
    // EditorPreview does not call BeginPlay to apply the initial door setting.
    SavedGate->SetOpen(SavedGate->bStartsOpen);
    FGirlSaviorResolvedFixedResourceGatheringRoute Resolved;
    if (!TryResolveFixedResourceGatheringRoute(Spec, *Route, *Encounter, Resolved, Error))
    {
        AddError(FString::Printf(TEXT("Saved room seams, branches or final gate failed route validation: %s"), *Error.ToString()));
        return false;
    }
    TestEqual(TEXT("Saved early hub room ID"), Resolved.EarlyHub->RoomId, FName(TEXT("ResourceGathering.EarlyHub")));
    TestEqual(TEXT("Saved shared cache room ID"), Resolved.SharedCacheRoom->RoomId, FName(TEXT("ResourceGathering.SharedCache")));
    TestEqual(TEXT("Saved final room ID"), Resolved.FinalRoom->RoomId, FName(TEXT("ResourceGathering.Final")));
    TestEqual(TEXT("Saved final gate connection ID"), Route->FixedResourceGatheringRoute.FinalGateConnectionId,
        FName(TEXT("ResourceGathering.Gate.Final")));
    TestEqual(TEXT("The route registers exactly three loot sources"), Route->LootCaches.Num(), 3);

    auto* Layout = Route->FixedResourceGatheringRoute.Layout.Get();
    const auto OriginalConnections = Layout->Connections;
    Layout->Connections.RemoveAll([](const auto& Connection)
    {
        return Connection.ConnectionId == FName(TEXT("ResourceGathering.Join.Fork.Risk"));
    });
    FGirlSaviorResolvedFixedResourceGatheringRoute Rejected;
    TestFalse(TEXT("Reject a disconnected risk retreat"), TryResolveFixedResourceGatheringRoute(Spec, *Route, *Encounter, Rejected, Error));
    Layout->Connections = OriginalConnections;
    const auto OriginalBindings = Route->FixedResourceGatheringRoute;
    auto InvalidFinalSpec = Spec;
    for (auto& Step : InvalidFinalSpec.Rooms)
    {
        Step.Rule = Step.RoomId == OriginalBindings.SharedCacheRoomId ? EGirlSaviorExpeditionRoomRule::RewardRoom
            : EGirlSaviorExpeditionRoomRule::PassThrough;
    }
    Swap(Route->FixedResourceGatheringRoute.SharedCacheRoomId, Route->FixedResourceGatheringRoute.FinalRoomId);
    TestFalse(TEXT("With valid physical seams, reject a final room reachable before crossing its gate"),
        TryResolveFixedResourceGatheringRoute(InvalidFinalSpec, *Route, *Encounter, Rejected, Error));
    Route->FixedResourceGatheringRoute = OriginalBindings;
    CheckSavedCache(*this, *Resolved.EarlyCache, TEXT("ResourceGathering.Cache.Early"), *Resolved.EarlyHub,
        TEXT("DA_LootCache_ResourceGatheringEarly"), false,
        {{TEXT("TwilightAlloyShard"), 2}, {TEXT("BuildingMaterials"), 4}}, {});
    CheckSavedCache(*this, *Resolved.SharedCache, TEXT("ResourceGathering.Cache.Shared"), *Resolved.SharedCacheRoom,
        TEXT("DA_LootCache_ResourceGatheringShared"), false,
        {{TEXT("TwilightAlloyShard"), 4}, {TEXT("HardenedCore"), 1}}, {});
    const auto* StandardFinalCache = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_Final.DA_LootCache_Final"));
    if (!TestNotNull(TEXT("Load the existing source of nine final-cache unique IDs"), StandardFinalCache))
    {
        return false;
    }
    TArray<FName> SortedFinalPool = StandardFinalCache->RandomMaterialPool;
    TestEqual(TEXT("The standard final-cache pool contains nine unique choices"), SortedFinalPool.Num(), 9);
    SortedFinalPool.Sort(FNameLexicalLess());
    CheckSavedCache(*this, *Resolved.FinalCache, TEXT("ResourceGathering.Cache.Final"), *Resolved.FinalRoom,
        TEXT("DA_LootCache_ResourceGatheringFinal"), true,
        {{TEXT("TwilightAlloyShard"), 4}, {TEXT("HardenedCore"), 1}}, SortedFinalPool);
    const auto& SupportAwards = Resolved.FinalCache->CacheDefinition->SupplementalAwards;
    TestTrue(TEXT("The saved repeatable final cache supplies support materials"),
        SupportAwards.Num() == 2 && SupportAwards.Contains(FGirlSaviorMaterialAward{TEXT("EchoThread"), 4})
        && SupportAwards.Contains(FGirlSaviorMaterialAward{TEXT("ResonancePrism"), 1}));

    if (!Route->BindRoute(*Encounter, Spec, nullptr, false, Error))
    {
        AddError(FString::Printf(TEXT("The saved gathering map failed native binding: %s"), *Error.ToString()));
        return false;
    }
    TestTrue(TEXT("Native binding uses the authored encounter and entrance and starts with the physical final gate closed"),
        Route->GetBoundEncounter() == Encounter && Route->GetEntryRoom() == Resolved.EntryRoom
        && !Route->IsObjectiveComplete() && !Resolved.FinalGate->IsOpen());

    FGirlSaviorRunLootInit LootInit;
    LootInit.RunId = FGuid::NewGuid();
    LootInit.MissionId = MissionId;
    LootInit.CombatLootProfile = Spec.CombatLootProfile;
    for (const AGirlSaviorCombatRoom* Room : Encounter->Rooms)
    {
        LootInit.RoomIds.Add(Room->RoomId);
    }
    Route->PopulateLootSources(LootInit);
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>(Encounter);
    if (!TestTrue(TEXT("Initialize the saved cache sources"), Loot->TryInitializeRun(LootInit, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    Route->BindLoot(*Loot);
    FGirlSaviorExpeditionLaunch Launch;
    Launch.RunId = LootInit.RunId;
    Launch.MissionId = MissionId;
    Launch.MissionSpec = Spec;
    Launch.ExpeditionMap = Spec.DestinationMap;
    const auto* PlayerStart = FindSingleSavedActor<APlayerStart>(*this, *World->PersistentLevel, TEXT("One saved route start"));
    if (!PlayerStart || !TestTrue(TEXT("Bind saved gathering checkpoint landmarks"),
        Route->InitializeCheckpointBindings(Launch, PlayerStart->GetActorTransform(), Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    FGirlSaviorExpeditionCheckpoint Initial;
    Initial.RunId = Launch.RunId;
    Initial.OperationId = FGuid::NewGuid();
    Initial.MissionId = MissionId;
    Initial.DestinationMap = Spec.DestinationMap.ToSoftObjectPath();
    Initial.RunType = EGirlSaviorExpeditionResultRunType::ResourceGathering;
    Initial.Experience.bHasExperience = true;
    if (!TestTrue(TEXT("Capture the saved route before either claim"), Route->CaptureRouteCheckpoint(
        EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch, nullptr, Initial, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Initial checkpoint describes two marked caches at 0/2"),
        Initial.IsStructurallyValid() && Initial.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches
        && Initial.Objective.CurrentCount == 0 && Initial.Objective.TargetCount == 2 && !Initial.Objective.bCompleted);
    const auto CrossBetween = [Route, Layout](FName ConnectionId)
    {
        const auto* Seam = Layout->Connections.FindByPredicate([ConnectionId](const auto& Connection)
            { return Connection.ConnectionId == ConnectionId; });
        if (!Seam) { return false; }
        FVector EntryLocations[2];
        const FGirlSaviorRoomOpeningRef Endpoints[] = {Seam->First, Seam->Second};
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const auto& Endpoint = Endpoints[Index];
            const auto* Module = Layout->Rooms.FindByPredicate([&Endpoint](const auto& Room)
                { return Room && Room->RoomInstanceId == Endpoint.RoomInstanceId; });
            if (!Module) { return false; }
            const auto* Opening = (*Module)->Openings.FindByPredicate([&Endpoint](const auto& Item)
                { return Item.OpeningId == Endpoint.OpeningId; });
            if (!Opening) { return false; }
            EntryLocations[Index] = (*Module)->GetActorTransform().TransformPosition(Opening->EntryTransformLocal.GetLocation());
        }
        Route->ResetCheckpointArrival(EntryLocations[0]);
        Route->TrackCheckpointArrival(EntryLocations[1]);
        FGirlSaviorExpeditionCheckpointMarker Marker;
        return Route->GetPendingCheckpointEntry(Marker) && Marker.ConnectionId == Seam->ConnectionId
            && Marker.RoomId == Seam->Second.RoomInstanceId;
    };
    Route->ActivateNavigationCues();
    const auto HasDestinationCue = [Route, World](const AGirlSaviorExpeditionInteractionPoint& Point,
        EGirlSaviorNavigationCueKind Kind, bool bAvailable)
    {
        for (TActorIterator<AGirlSaviorExpeditionNavigationCue> Cue(World); Cue; ++Cue)
        {
            if (Cue->GetOwner() == Route && !Cue->IsHidden() && Cue->bShowDestination && Cue->bCueAtDestination
                && Cue->CueKind == Kind && Cue->bCueAvailable == bAvailable
                && FVector::Dist2D(Cue->GetActorLocation(), Point.GetActorLocation()) <= 141.0)
            {
                return true;
            }
        }
        return false;
    };
    using ECue = EGirlSaviorNavigationCueKind;
    TestTrue(TEXT("Early hub shows the available early-exit cue"), HasDestinationCue(*Route->EarlyExtraction, ECue::EarlyExit, true));
    TestTrue(TEXT("Early hub shows a distinct marked-cache cue"), HasDestinationCue(*Resolved.EarlyCache, ECue::MarkedCache, true));
    TestTrue(TEXT("The shared cache starts locked"), HasDestinationCue(*Resolved.SharedCache, ECue::MarkedCache, false));
    TestTrue(TEXT("The final exit starts locked"), HasDestinationCue(*Route->FinalExtraction, ECue::FinalExit, false));

    FGirlSaviorRunLootSnapshot Candidate;
    if (!TestTrue(TEXT("Open the early target in the fixture"), Loot->TryOpenCache(Gathering.EarlyTargetCacheId, Error))
        || !TestTrue(TEXT("Stage the shared target for final path verification"),
            Loot->TryStageResourceGatheringCompletion(Gathering.SharedTargetCacheId, Candidate, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("An unverified shared claim leaves live progress at one"), Route->DescribeObjective().CurrentCount, 1);
    TestFalse(TEXT("An unverified shared claim leaves the gate closed"), Resolved.FinalGate->IsOpen());
    auto AfterEarly = Initial;
    AfterEarly.OperationId = FGuid::NewGuid();
    if (!TestTrue(TEXT("Cross a saved directional seam after the first claim"),
        CrossBetween(TEXT("ResourceGathering.Join.EarlyHub.Fork")))
        || !TestTrue(TEXT("Capture the next room after the first claim"), Route->CaptureRouteCheckpoint(
            EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry, nullptr, AfterEarly, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Room arrival captures 1/2 without the shared cache bonus"),
        AfterEarly.IsStructurallyValid() && AfterEarly.Objective.CurrentCount == 1
        && AfterEarly.ResourceGatheringObjectiveAwards.IsEmpty()
        && AfterEarly.Loot.Bag.MaterialCounts.FindRef(TEXT("BuildingMaterials")) == 4);
    Route->MarkRouteCheckpointCommitted(AfterEarly);
    auto Completed = Initial;
    Completed.OperationId = FGuid::NewGuid();
    Completed.Experience.EarnedExperience.ObjectiveExperience = Completed.Experience.Rules.ExperiencePerObjective;
    if (!TestTrue(TEXT("Stage the shared-side checkpoint without changing the map"), Route->CaptureRouteCheckpoint(
        EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted, nullptr, Completed, Error, &Candidate)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("The completed checkpoint is valid and starts on the shared side"),
        Completed.IsStructurallyValid() && Completed.Marker.RoomId == Resolved.SharedCacheRoom->RoomId
        && Completed.Objective.CurrentCount == 2 && Completed.Loot.Bag.MaterialCounts.FindRef(TEXT("HardenedCore")) == 2);
    TArray<EGirlSaviorLootSourceKind> Feedback;
    Loot->OnLootCommitted.AddLambda([&Feedback](const auto& Commit) { Feedback.Add(Commit.SourceKind); });
    TestTrue(TEXT("Project the exact verified checkpoint onto the live route"),
        Route->TryApplyVerifiedResourceGatheringCompletion(Completed.Loot));
    TestTrue(TEXT("Hold material feedback until explicitly published"), Feedback.IsEmpty());
    Loot->PublishVerifiedResourceGatheringAwards();
    Loot->PublishVerifiedResourceGatheringAwards();
    TestTrue(TEXT("Present each verified award once"), Feedback == TArray<EGirlSaviorLootSourceKind>{
        EGirlSaviorLootSourceKind::Cache, EGirlSaviorLootSourceKind::Objective});
    TestFalse(TEXT("The same snapshot cannot reopen the gate or cache"),
        Route->TryApplyVerifiedResourceGatheringCompletion(Completed.Loot));
    TestTrue(TEXT("Projection opens the physical gate and retains guidance on both sides"), Route->IsObjectiveComplete()
        && Resolved.FinalGate->IsOpen() && HasDestinationCue(*Route->EarlyExtraction, ECue::EarlyExit, true)
        && HasDestinationCue(*Route->FinalExtraction, ECue::FinalExit, true));

    auto* Pawn = World->SpawnActor<AGirlSaviorCharacter>(PlayerStart->GetActorLocation(), PlayerStart->GetActorRotation());
    if (!TestNotNull(TEXT("Spawn a hero capsule to verify the restore markers"), Pawn)) { return false; }
    FTransform Spawn;
    auto* EarlierLoot = NewObject<UGirlSaviorExpeditionLootComponent>(Encounter);
    if (!TestTrue(TEXT("Restore the earlier checkpoint and discard the later claims"),
        Route->RestoreRouteCheckpoint(Initial, LootInit, *EarlierLoot, nullptr, *Pawn, Spawn, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Restore 0/2 with an empty bag and the gate closed"),
        Route->DescribeObjective().CurrentCount == 0 && EarlierLoot->GetBagState().MaterialCounts.IsEmpty()
        && !Resolved.FinalGate->IsOpen());
    TestTrue(TEXT("An unrecorded claim can be repeated after returning to 0/2"),
        EarlierLoot->TryOpenCache(Gathering.EarlyTargetCacheId, Error)
        && EarlierLoot->GetBagState().MaterialCounts.FindRef(TEXT("BuildingMaterials")) == 4);
    auto* OneClaimLoot = NewObject<UGirlSaviorExpeditionLootComponent>(Encounter);
    TestTrue(TEXT("Restore the directional checkpoint with exactly the early cache open"),
        Route->RestoreRouteCheckpoint(AfterEarly, LootInit, *OneClaimLoot, nullptr, *Pawn, Spawn, Error)
        && Route->DescribeObjective().CurrentCount == 1 && !Resolved.FinalGate->IsOpen()
        && OneClaimLoot->GetBagState().MaterialCounts.FindRef(TEXT("BuildingMaterials")) == 4);
    auto* RestoredLoot = NewObject<UGirlSaviorExpeditionLootComponent>(Encounter);
    RestoredLoot->OnLootCommitted.AddLambda([&Feedback](const auto& Commit) { Feedback.Add(Commit.SourceKind); });
    if (!TestTrue(TEXT("Restore the completed checkpoint at the real shared-side marker"),
        Route->RestoreRouteCheckpoint(Completed, LootInit, *RestoredLoot, nullptr, *Pawn, Spawn, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    RestoredLoot->PublishVerifiedResourceGatheringAwards();
    const auto Restored = RestoredLoot->CaptureRunLoot();
    TestTrue(TEXT("Restore quietly reconstructs the exact completed bag, unique draw and open gate"),
        Route->DescribeObjective().CurrentCount == 2 && Resolved.FinalGate->IsOpen()
        && Resolved.SharedCacheRoom->ContainsPoint(Spawn.GetLocation()) && Feedback.Num() == 2
        && FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Completed.Loot, &Restored, 0));
    auto AfterFinal = Initial;
    AfterFinal.OperationId = FGuid::NewGuid();
    AfterFinal.Experience = Completed.Experience;
    if (!TestTrue(TEXT("Claim the optional final cache after completing the objective"),
        RestoredLoot->TryOpenCache(Resolved.FinalCache->CacheId, Error))
        || !TestTrue(TEXT("Return to an unvisited branch and capture the directional entry"),
            CrossBetween(TEXT("ResourceGathering.Join.Fork.Risk")))
        || !TestTrue(TEXT("Capture a later checkpoint with the final cache opened"), Route->CaptureRouteCheckpoint(
            EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry, nullptr, AfterFinal, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    auto* FinalLoot = NewObject<UGirlSaviorExpeditionLootComponent>(Encounter);
    TestTrue(TEXT("Restore the open final cache with the same draw and 2/2"),
        Route->RestoreRouteCheckpoint(AfterFinal, LootInit, *FinalLoot, nullptr, *Pawn, Spawn, Error)
        && FinalLoot->IsCacheOpened(Resolved.FinalCache->CacheId) && Route->DescribeObjective().CurrentCount == 2
        && AfterFinal.Loot.Caches.FindChecked(Resolved.FinalCache->CacheId).ResolvedAwards
            == Completed.Loot.Caches.FindChecked(Resolved.FinalCache->CacheId).ResolvedAwards);
    return true;
}

#endif
