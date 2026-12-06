#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/LinkerInstancingContext.h"
#include "UObject/Package.h"

namespace
{
UWorld* ReopenSavedWorld(const TSoftObjectPtr<UWorld>& Map)
{
    const FName Source = Map.ToSoftObjectPath().GetLongPackageFName();
    const FName Instance = MakeUniqueObjectName(nullptr, UPackage::StaticClass(), TEXT("/Temp/ReconnaissanceSavedContent"));
    UPackage* InstancePackage = CreatePackage(*Instance.ToString());
    InstancePackage->SetFlags(RF_Transient);
    FLinkerInstancingContext Context;
    Context.AddPackageMapping(Source, Instance);
    UWorld::WorldTypePreLoadMap.Add(Instance, EWorldType::EditorPreview);
    ON_SCOPE_EXIT { UWorld::WorldTypePreLoadMap.Remove(Instance); };
    UPackage* Loaded = LoadPackage(InstancePackage, *Source.ToString(), LOAD_None, nullptr, &Context);
    return Loaded ? UWorld::FindWorldInPackage(Loaded) : nullptr;
}

template <typename ActorType>
ActorType* RequireSavedActor(FAutomationTestBase& Test, const ULevel& Level, const FString& Description)
{
    ActorType* Found = nullptr;
    int32 Count = 0;
    for (AActor* Actor : Level.Actors)
    {
        if (auto* Match = Cast<ActorType>(Actor))
        {
            Found = Match;
            ++Count;
        }
    }
    return Test.TestEqual(Description, Count, 1) ? Found : nullptr;
}

bool IsLocalActor(const AActor* Actor, const ULevel& Level)
{
    return IsValid(Actor) && Actor->GetLevel() == &Level;
}

void CheckLayoutReferences(FAutomationTestBase& Test, const AGirlSaviorRoomConnectionLayout& Layout, const ULevel& Level)
{
    for (const auto& Module : Layout.Rooms)
    {
        Test.TestTrue(TEXT("Saved room module and combat volume both belong to the reopened world"),
            IsLocalActor(Module, Level) && IsLocalActor(Module->CombatRoom, Level));
    }
    for (const auto& Connection : Layout.Connections)
    {
        Test.TestTrue(Connection.ConnectionId.ToString() + TEXT(" has a map-local insert"),
            IsLocalActor(Connection.InsertActor, Level));
    }
    for (const auto& Cap : Layout.WallCaps)
    {
        Test.TestTrue(TEXT("The wall cap belongs to the reopened world"), IsLocalActor(Cap.WallActor, Level));
    }
}

void CheckSavedDestination(FAutomationTestBase& Test, const UGirlSaviorCampDefinition& Camp,
    const TCHAR* MissionName, const TCHAR* AssetName, const TCHAR* MapName, bool bReconnaissance)
{
    const FName MissionId(MissionName);
    const FString AssetPath = FString::Printf(TEXT("/Game/Data/DataAssets/Expeditions/%s.%s"), AssetName, AssetName);
    const FName MapPackage(*FString::Printf(TEXT("/Game/Maps/TestMaps/%s"), MapName));
    FText Error;
    const auto* Definition = Camp.ExpeditionCatalog->FindUniqueExpedition(MissionId, Error);
    Test.TestEqual(FString(MissionName) + TEXT(" resolves its saved asset"), GetPathNameSafe(Definition), AssetPath);

    FGirlSaviorExpeditionSpec Spec;
    if (!Camp.ResolveExpedition(MissionId, Spec, Error))
    {
        Test.AddError(FString::Printf(TEXT("Saved Camp cannot resolve %s: %s"), MissionName, *Error.ToString()));
        return;
    }
    Test.TestEqual(TEXT("Mission resolves the published world package"),
        Spec.DestinationMap.ToSoftObjectPath().GetLongPackageFName(), MapPackage);
    Test.TestTrue(TEXT("Mission mode, topology and region match its card"),
        bReconnaissance
            ? Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance
                && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::Linear && Spec.RegionId == FName(TEXT("Abyss.Start"))
            : Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
                && Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchResourceGathering
                && Spec.RegionId == FName(TEXT("Abyss.Borderland")));
    if (bReconnaissance)
    {
        const auto& Survey = Spec.Reconnaissance;
        Test.TestTrue(TEXT("Mission publishes stable survey, destination region and map IDs"),
            Survey.TargetRegionId == FName(TEXT("Abyss.Borderland"))
            && Survey.ObjectiveId == FName(TEXT("Reconnaissance.Borderland.Survey"))
            && Survey.FirstLandmarkId == FName(TEXT("Reconnaissance.Borderland.Marker.First"))
            && Survey.SecondLandmarkId == FName(TEXT("Reconnaissance.Borderland.Marker.Second"))
            && Survey.MapFindInstanceId == FName(TEXT("Reconnaissance.Borderland.Map")));
    }

    UWorld* World = ReopenSavedWorld(Spec.DestinationMap);
    if (!Test.TestNotNull(TEXT("Reopen the saved destination"), World)
        || !Test.TestNotNull(TEXT("Reopened world has a persistent level"), World->PersistentLevel.Get()))
    {
        return;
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

    const auto& Level = *World->PersistentLevel;
    auto* Route = RequireSavedActor<AGirlSaviorExpeditionRoute>(Test, Level, TEXT("Exactly one placed route"));
    auto* Encounter = RequireSavedActor<AGirlSaviorCombatEncounter>(Test, Level, TEXT("Exactly one placed encounter receiver"));
    auto* Gate = RequireSavedActor<AGirlSaviorCombatDoor>(Test, Level, TEXT("Exactly one final gate"));
    const auto* PlayerStart = RequireSavedActor<APlayerStart>(Test, Level, TEXT("Exactly one player start"));
    if (!Route || !Encounter || !Gate || !PlayerStart)
    {
        return;
    }
    Test.TestEqual(TEXT("The route identifies the same mission as the card"), Route->MissionId, MissionId);
    Test.TestFalse(TEXT("The saved gate starts closed"), Gate->bStartsOpen);
    // EditorPreview does not apply the authored gate state at BeginPlay.
    Gate->SetOpen(Gate->bStartsOpen);
    Test.TestTrue(TEXT("The exit references are local and have the expected kinds"),
        IsLocalActor(Route->EarlyExtraction, Level) && IsLocalActor(Route->FinalExtraction, Level)
        && Route->EarlyExtraction->InteractionKind == EGirlSaviorExpeditionInteractionKind::EarlyExtraction
        && Route->FinalExtraction->InteractionKind == EGirlSaviorExpeditionInteractionKind::FinalExtraction);
    if (bReconnaissance)
    {
        const auto& Fixed = Route->FixedReconnaissanceRoute;
        Test.TestEqual(TEXT("Reconnaissance final gate connection"), Fixed.FinalGateConnectionId,
            FName(TEXT("Reconnaissance.Borderland.Gate.Final")));
        Test.TestEqual(TEXT("Reconnaissance contains the seven authored rooms"), Encounter->Rooms.Num(), 7);
        Test.TestTrue(TEXT("The early hub and ordered landmark rooms have stable IDs"),
            Fixed.EarlyHubRoomId == FName(TEXT("Reconnaissance.Borderland.EarlyHub"))
            && Fixed.FirstLandmarkRoomId == FName(TEXT("Reconnaissance.Borderland.LandmarkOne"))
            && Fixed.SecondLandmarkRoomId == FName(TEXT("Reconnaissance.Borderland.LandmarkTwo")));
        for (const auto* Point : {Fixed.FirstLandmark.Get(), Fixed.SecondLandmark.Get()})
        {
            const auto* Marker = Point ? Cast<AStaticMeshActor>(Point->SurveyedMarker.Get()) : nullptr;
            const auto* Mesh = Marker ? Marker->GetStaticMeshComponent() : nullptr;
            Test.TestTrue(TEXT("The landmark is local and its visible marker does not block movement or navigation"),
                IsLocalActor(Point, Level) && IsLocalActor(Marker, Level) && Mesh && Mesh->GetStaticMesh()
                && Mesh->GetCollisionProfileName() == FName(TEXT("NoCollision"))
                && !Mesh->CanEverAffectNavigation());
            const FTransform* Resume = Point ? Route->CheckpointLandmarks.Find(Point->SourceId) : nullptr;
            const auto* Room = Encounter->Rooms.FindByPredicate([&Fixed, Point](const auto& Entry)
            {
                return Entry && Entry->RoomId == (Point == Fixed.FirstLandmark ? Fixed.FirstLandmarkRoomId : Fixed.SecondLandmarkRoomId);
            });
            Test.TestTrue(TEXT("Each saved landmark has a finite resume transform in its own room"),
                Resume && !Resume->ContainsNaN() && Room && (*Room)->ContainsPoint(Resume->GetLocation()));
        }
    }
    else
    {
        Test.TestEqual(TEXT("The duplicated gathering route retains three caches"), Route->LootCaches.Num(), 3);
        for (const auto& Cache : Route->LootCaches)
        {
            Test.TestTrue(TEXT("The duplicated cache and its loot asset resolve"), IsLocalActor(Cache, Level) && Cache->CacheDefinition);
        }
    }

    const auto* Layout = bReconnaissance ? Route->FixedReconnaissanceRoute.Layout.Get() : Route->FixedResourceGatheringRoute.Layout.Get();
    if (Test.TestTrue(TEXT("The saved connection layout is local"), IsLocalActor(Layout, Level)))
    {
        CheckLayoutReferences(Test, *Layout, Level);
    }
    if (!Route->BindRoute(*Encounter, Spec, nullptr, false, Error))
    {
        Test.AddError(FString::Printf(TEXT("Saved destination failed native route admission: %s"), *Error.ToString()));
        return;
    }
    Test.TestTrue(TEXT("Native admission resolves the saved receiver, entry and initial gate"),
        Route->GetBoundEncounter() == Encounter && Route->GetEntryRoom()
        && Route->GetEntryRoom()->ContainsPoint(PlayerStart->GetActorLocation()) && !Gate->IsOpen());
    if (bReconnaissance)
    {
        // The playable survey checkpoint additionally requires the possessed hero for its retreat clearance sweeps.
        return;
    }

    FGirlSaviorExpeditionLaunch Launch;
    Launch.RunId = FGuid::NewGuid();
    Launch.MissionId = MissionId;
    Launch.MissionSpec = Spec;
    Launch.ExpeditionMap = Spec.DestinationMap;
    if (!Route->InitializeCheckpointBindings(Launch, PlayerStart->GetActorTransform(), Error))
    {
        Test.AddError(FString::Printf(TEXT("Saved destination failed checkpoint binding: %s"), *Error.ToString()));
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorReconnaissanceSavedContentTest, "GirlSavior.Expeditions.Reconnaissance.SavedContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorReconnaissanceSavedContentTest::RunTest(const FString& Parameters)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr, TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Load the saved Camp and expedition catalog"), Camp && Camp->ExpeditionCatalog ? Camp : nullptr))
    {
        return false;
    }
    const auto* World = ReopenSavedWorld(Camp->CampMap);
    if (!TestNotNull(TEXT("Reopen the published Camp world"), World)
        || !TestNotNull(TEXT("Camp has a persistent level"), World->PersistentLevel.Get()))
    {
        return false;
    }
    const auto* Table = RequireSavedActor<AGirlSaviorExpeditionTable>(*this, *World->PersistentLevel, TEXT("Exactly one saved Table"));
    TestTrue(TEXT("The placed Table points to this saved Camp catalog"), Table && Table->GetCatalog() == Camp);
    const TArray<FName> Order{TEXT("WeaponSearch.Shotgun"), TEXT("WeaponSearch.AssaultRifle"), TEXT("Rescue.Liora"),
        TEXT("Hunt.Stonebreaker"), TEXT("ResourceGathering.Weapon"), TEXT("Reconnaissance.Borderland"),
        TEXT("ResourceGathering.Borderland")};
    TestTrue(TEXT("The new saved cards follow all five established cards"), Camp->GetListedMissionIds() == Order);
    CheckSavedDestination(*this, *Camp, TEXT("Reconnaissance.Borderland"), TEXT("DA_Expedition_ReconnaissanceBorderland"),
        TEXT("ReconnaissanceBorderland"), true);
    CheckSavedDestination(*this, *Camp, TEXT("ResourceGathering.Borderland"), TEXT("DA_Expedition_ResourceGatheringBorderland"),
        TEXT("ResourceGatheringBorderland"), false);
    return true;
}

#endif
