#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorRescuePortal.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRescueExpeditionRouteTest, "GirlSavior.Expeditions.Rescue.Route",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRescuePortalPresentationTest, "GirlSavior.Expeditions.Rescue.PortalPresentation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRescuePortalPresentationTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Portal = World->SpawnActor<AGirlSaviorRescuePortal>();
    Portal->DispatchBeginPlay();
    TestTrue(TEXT("The unstarted portal shows its subject"), Portal->RescueSubjectVisual->IsVisible());
    Portal->SetRescueVisualState(EGirlSaviorRescuePhase::Evacuated, false);
    TestFalse(TEXT("Syncing the completed phase hides the evacuated subject"), Portal->RescueSubjectVisual->IsVisible());
    TestFalse(TEXT("Syncing the completed phase does not start the cue"), Portal->IsActorTickEnabled());

    Portal->PlayVerifiedRescueVisual();
    TestTrue(TEXT("The verified gameplay event starts the cue"), Portal->IsActorTickEnabled());
    Portal->Tick(1.f);
    TestFalse(TEXT("The departure cue completes and releases its tick"), Portal->IsActorTickEnabled());
    Portal->PlayVerifiedRescueVisual();
    TestFalse(TEXT("A duplicate event cannot replay the cue"), Portal->IsActorTickEnabled());
    return true;
}

bool FGirlSaviorRescueExpeditionRouteTest::RunTest(const FString& Parameters)
{
    const auto* SavedDefinition = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora.DA_Expedition_RescueLiora"));
    if (TestNotNull(TEXT("The saved Liora mission exists"), SavedDefinition))
    {
        TestEqual(TEXT("The saved Liora mission resolves to 30 seconds"), SavedDefinition->MakeSpec().RescueChargeDurationSeconds, 30.f);
    }

    enum class EFixtureEnding { Evacuated, DeathBeforeThresholdTick, DeathAfterThresholdTick };
    auto ExerciseRoute = [&](EFixtureEnding Ending)
    {
        const bool bSurvives = Ending == EFixtureEnding::Evacuated;
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        ON_SCOPE_EXIT { World->DestroyWorld(false); };
        auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
        auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
        Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-175, 0, 0), FRotator::ZeroRotator);
        Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(50));

        auto SpawnRoom = [&](FName RoomId, double CenterXCm)
        {
            auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(CenterXCm, 0, 0), FRotator::ZeroRotator);
            Room->RoomId = RoomId;
            Room->Volume->SetBoxExtent(FVector(290, 250, 150));
            return Room;
        };
        auto* Approach = SpawnRoom(TEXT("Approach"), 0);
        auto* Arena = SpawnRoom(TEXT("Arena"), 600);
        auto* FinalRoom = SpawnRoom(TEXT("Final"), 1200);
        auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(900, 0, 0), FRotator::ZeroRotator);
        Gate->bStartsOpen = false;
        Gate->SetOpen(false);
        Approach->Neighbors = {{Arena, nullptr}};
        Arena->Neighbors = {{Approach, nullptr}, {FinalRoom, Gate}};
        FinalRoom->Neighbors = {{Arena, Gate}};
        Encounter->Rooms = {FinalRoom, Arena, Approach};

        auto* Bounds = World->SpawnActor<ATriggerBox>(Arena->GetActorLocation(), FRotator::ZeroRotator);
        CastChecked<UBoxComponent>(Bounds->GetCollisionComponent())->SetBoxExtent(FVector(240));
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(600, -88, 0), FRotator::ZeroRotator);
        Enemy->FixtureRoomBounds = Bounds;
        Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(World);
        Enemy->Definition->Role = EGirlSaviorEnemyRole::Pursuer;
        Encounter->PlacedEnemies = {Enemy};

        auto SpawnPoint = [&](EGirlSaviorExpeditionInteractionKind Kind, FName SourceId, double CenterXCm)
        {
            auto* Point = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(
                FVector(CenterXCm, 0, 0), FRotator::ZeroRotator);
            Point->InteractionKind = Kind;
            Point->SourceId = SourceId;
            Point->InteractionVolume->SetBoxExtent(FVector(45, 45, 95));
            return Point;
        };
        Route->MissionId = TEXT("Rescue.Fixture");
        auto* Portal = SpawnPoint(EGirlSaviorExpeditionInteractionKind::RescuePortal, TEXT("Fixture.Portal"), 600);
        Route->RescuePortal = Portal;
        Route->EarlyExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::EarlyExtraction, TEXT("Fixture.Early"), 175);
        Route->FinalExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::FinalExtraction, TEXT("Fixture.Final"), 1350);
        Portal->InteractionVolume->SetRelativeRotation(FRotator(0, 90, 0));
        Portal->InteractionVolume->SetRelativeScale3D(FVector(2.5, 1, 1));

        auto* Definition = NewObject<UGirlSaviorExpeditionDefinition>(World);
        Definition->Mode = EGirlSaviorExpeditionMode::HeroineRescue;
        Definition->MissionId = Route->MissionId;
        Definition->RescuedHeroineId = TEXT("Liora");
        Definition->RescueChargeDurationSeconds = 2.f;
        Definition->EnemyRoles = {EGirlSaviorEnemyRole::Pursuer};
        Definition->Rooms = {{Approach->RoomId, EGirlSaviorExpeditionRoomRule::PassThrough},
            {Arena->RoomId, EGirlSaviorExpeditionRoomRule::EvacuateHeroine},
            {FinalRoom->RoomId, EGirlSaviorExpeditionRoomRule::PassThrough}};

        AGirlSaviorLootCache* Cache = nullptr;
        if (bSurvives)
        {
            const FName FixtureMaterialId(TEXT("Fixture.Material"));
            auto* Profile = NewObject<UGirlSaviorCombatLootProfile>(Definition);
            Profile->MaterialTable = NewObject<UDataTable>(Profile);
            Profile->MaterialTable->RowStruct = FGirlSaviorMaterialRow::StaticStruct();
            FGirlSaviorMaterialRow Material;
            Material.DisplayName = Material.ShortName = Material.Description = FText::FromString(TEXT("Fixture material"));
            Material.Icon = NewObject<UTexture2D>(Profile->MaterialTable);
            Material.Group = EGirlSaviorMaterialGroup::Weapon;
            Material.Tier = EGirlSaviorMaterialTier::Ordinary;
            Material.DisplayOrder = 10;
            Profile->MaterialTable->AddRow(FixtureMaterialId, Material);
            Profile->OrdinaryMaterialId = FixtureMaterialId;
            Profile->OrdinaryUnitsPerRoom = 1;
            Profile->CountingMode = EGirlSaviorCombatLootCountingMode::TotalKills;
            Profile->TotalKillsPerAward = 2;
            Definition->CombatLootProfile = Profile;
            Definition->RescueObjectiveAwards = {{FixtureMaterialId, 2}};

            Cache = World->SpawnActor<AGirlSaviorLootCache>(FVector(1060, 0, 0), FRotator::ZeroRotator);
            Cache->CacheId = Cache->SourceId = TEXT("Fixture.GoalCache");
            Cache->RequiredRoomId = FinalRoom->RoomId;
            Cache->bRequiresObjective = true;
            Cache->CacheDefinition = NewObject<UGirlSaviorLootCacheDefinition>(Cache);
            Cache->CacheDefinition->DisplayName = FText::FromString(TEXT("Fixture cache"));
            Cache->CacheDefinition->FixedAwards = {{FixtureMaterialId, 1}};
            Route->LootCaches = {Cache};
        }

        const auto Spec = Definition->MakeSpec();
        FText Error;
        if (bSurvives)
        {
            Route->RescuePortal = nullptr;
            TestFalse(TEXT("Missing portal rejects the native binding"), Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
            Route->RescuePortal = Portal;
            Portal->InteractionVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            TestFalse(TEXT("A portal without query collision rejects the native binding"), Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
            Portal->InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            FinalRoom->Neighbors = {{Arena, nullptr}};
            TestFalse(TEXT("Nonreciprocal evacuation door rejects the binding"), Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
            FinalRoom->Neighbors = {{Arena, Gate}};
            Portal->SetActorLocation(FVector(848, 0, 0));
            TestFalse(TEXT("An in-room portal anchor cannot admit a box crossing the arena wall"),
                Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
            Portal->SetActorLocation(Arena->GetActorLocation());
        }
        if (!TestTrue(TEXT("The ordered rescue rooms bind by ID"), Route->BindRoute(*Encounter, Spec, nullptr, false, Error)))
        {
            AddError(Error.ToString());
            return;
        }

        auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(Approach->GetActorLocation(), FRotator::ZeroRotator);
        auto* Controller = World->SpawnActor<APlayerController>();
        Controller->SetAsLocalPlayerController();
        Controller->Possess(Hero);
        // The transient fixture does not initialize the world's actors through GameMode.
        World->AddController(Controller);
        if (!TestTrue(TEXT("The encounter can resolve the fixture's possessed player"),
            UGameplayStatics::GetPlayerPawn(Encounter, 0) == Hero))
        {
            return;
        }
        Hero->DispatchBeginPlay();
        Portal->DispatchBeginPlay();
        Route->EarlyExtraction->DispatchBeginPlay();
        Route->FinalExtraction->DispatchBeginPlay();
        FGirlSaviorVitals Vitals;
        Vitals.MaxHealth = 50.f;
        auto* Receiver = Hero->GetDamageReceiver();
        Receiver->InitializeVitals(Vitals, EGirlSaviorFaction::Hero);
        Receiver->OnDied.AddUObject(Encounter, &AGirlSaviorCombatEncounter::OnHeroDied);
        Encounter->Hero = Hero;
        Encounter->RunState = EGirlSaviorRunState::Active;
        Encounter->CampRunId = FGuid::NewGuid();
        TestTrue(TEXT("Initialize experience for the rescue"), Encounter->RunExperience.Initialize(Encounter->CampRunId, 29, {}));
        Encounter->ExpeditionRoute = Route;
        Encounter->bSettlementRouteBound = true;
        Encounter->bInitializationAttempted = true;
        Encounter->bInitialized = true;

        const auto MoveHero = [&](const FVector& Location)
        {
            Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
            Hero->GetRootComponent()->UpdateOverlaps();
        };
        const auto PortalPosition = [&](double LocalXCm, double LocalYCm)
        {
            return Portal->InteractionVolume->GetComponentTransform().TransformPosition(FVector(LocalXCm, LocalYCm, 0));
        };
        FGirlSaviorDamageSpec Hit;
        Hit.SourceFaction = EGirlSaviorFaction::Enemy;
        Hit.SourceId = TEXT("Fixture.Enemy");
        Hit.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;

        MoveHero(PortalPosition(25, 0));
        if (bSurvives)
        {
            Cache->DispatchBeginPlay();
            FGirlSaviorRunLootInit LootInit;
            LootInit.RunId = Encounter->CampRunId;
            LootInit.MissionId = Spec.MissionId;
            LootInit.CombatLootProfile = Spec.CombatLootProfile;
            LootInit.RescueObjectiveId = Spec.RescuedHeroineId;
            LootInit.RescueObjectiveAwards = Spec.RescueObjectiveAwards;
            LootInit.RoomIds = {Approach->RoomId, Arena->RoomId, FinalRoom->RoomId};
            Route->PopulateLootSources(LootInit);
            if (!TestTrue(TEXT("The route initializes its goal-gated cache"),
                Encounter->ExpeditionLoot->TryInitializeRun(LootInit, Error)))
            {
                AddError(Error.ToString());
                return;
            }
            Route->BindLoot(*Encounter->ExpeditionLoot);
            TestFalse(TEXT("Bound goal cache also rejects a direct loot command before rescue"),
                Encounter->ExpeditionLoot->TryOpenCache(Cache->CacheId, Error));
            Encounter->Tick(1.f);
            TestTrue(TEXT("Entering the transformed box alone leaves activation pending"),
                Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingActivation);
            TestEqual(TEXT("Entry alone leaves charge at zero"), Route->GetRescueChargeFraction(), 0.f);

            MoveHero(PortalPosition(0, 50));
            TestTrue(TEXT("The capsule can reach with its center outside the transformed box"), Portal->IsPawnInReach(*Hero));
            TestFalse(TEXT("Reach alone cannot activate the portal"), Route->TryInteract(*Hero, Error));
            MoveHero(PortalPosition(25, 0));

            auto* Pauser = World->SpawnActor<APlayerState>();
            World->GetWorldSettings()->SetPauserPlayerState(Pauser);
            TestFalse(TEXT("A paused world cannot activate the portal"), Route->TryInteract(*Hero, Error));
            World->GetWorldSettings()->SetPauserPlayerState(nullptr);
        }

        if (!TestTrue(TEXT("Interaction from inside the rotated and scaled box starts charging"), Route->TryInteract(*Hero, Error)))
        {
            return;
        }
        TestTrue(TEXT("The portal enters Charging"), Route->GetRescuePhase() == EGirlSaviorRescuePhase::Charging);
        Encounter->Tick(0.5f);
        TestEqual(TEXT("Half a second inside with an enemy present adds one quarter"), Route->GetRescueChargeFraction(), 0.25f);

        if (bSurvives)
        {
            TestFalse(TEXT("Repeating activation is rejected"), Route->TryInteract(*Hero, Error));
            auto* Pauser = World->SpawnActor<APlayerState>();
            World->GetWorldSettings()->SetPauserPlayerState(Pauser);
            Encounter->Tick(1.f);
            World->GetWorldSettings()->SetPauserPlayerState(nullptr);
            TestEqual(TEXT("Pause preserves the accumulated charge"), Route->GetRescueChargeFraction(), 0.25f);

            MoveHero(Route->EarlyExtraction->GetActorLocation());
            Encounter->Tick(1.f);
            TestEqual(TEXT("Retreat into the approach room preserves charge"), Route->GetRescueChargeFraction(), 0.25f);
            TestTrue(TEXT("The approach still offers an early exit while charging"), Route->TryInteract(*Hero, Error));
            Route->CancelExtractionRequest();

            MoveHero(PortalPosition(25, 0));
            Hit.Physical = 5.f;
            TestTrue(TEXT("The damage receiver applies a nonlethal hit"), Receiver->ResolveDamage(Hit).Outcome == EGirlSaviorDamageOutcome::Applied);
            TestTrue(TEXT("The hero survives the hit"), Receiver->IsAlive());
            Route->NotifyRequiredEnemyKilled(*Enemy);
            Encounter->LiveEnemies.Add(Enemy);
            Encounter->UnregisterEnemy(Enemy);
            Enemy->Destroy();
            TestFalse(TEXT("Removing an arena enemy leaves the route valid"), Encounter->bRequiredEnemyRemoved);
            TestFalse(TEXT("Crediting and removing the placed enemy leaves the evacuation gate closed"), Gate->IsOpen());
        }

        Hit.Physical = 100.f;
        if (Ending == EFixtureEnding::DeathBeforeThresholdTick)
        {
            Receiver->ResolveDamage(Hit);
        }
        Encounter->Tick(1.5f);
        if (Ending != EFixtureEnding::DeathBeforeThresholdTick)
        {
            TestEqual(TEXT("The configured duration produces a full charge"), Route->GetRescueChargeFraction(), 1.f);
            TestTrue(TEXT("Full charge enters AwaitingCommit"), Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingCommit);
            TestFalse(TEXT("Threshold-frame charge cannot commit"), Route->IsRescueCommitReady(*Hero));
            TestFalse(TEXT("Full charge alone leaves the door closed"), Gate->IsOpen());
            TestEqual(TEXT("Full charge alone grants no objective experience"), Encounter->RunExperience.GetEarnedExperience().ObjectiveExperience, int64(0));
        }
        if (Ending == EFixtureEnding::DeathAfterThresholdTick)
        {
            Receiver->ResolveDamage(Hit);
        }
        if (!bSurvives)
        {
            TestFalse(TEXT("The receiver dispatched lethal damage"), Receiver->IsAlive());
            TestTrue(TEXT("Lethal damage beats the threshold update"), Encounter->GetRunState() == EGirlSaviorRunState::Defeated);
            TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
            TestFalse(TEXT("Defeat cannot commit on the next frame"), Route->IsRescueCommitReady(*Hero));
            TestFalse(TEXT("Defeat leaves the door closed"), Gate->IsOpen());
            TestEqual(TEXT("Defeat before verified evacuation earns no objective XP"), Encounter->RunExperience.GetEarnedExperience().ObjectiveExperience, int64(0));
            return;
        }

        MoveHero(Route->FinalExtraction->GetActorLocation());
        TestFalse(TEXT("The final point stays blocked at 100 percent"), Route->TryInteract(*Hero, Error));
        MoveHero(Cache->InteractionVolume->GetComponentLocation());
        TestFalse(TEXT("The goal cache stays blocked at 100 percent"), Route->TryInteract(*Hero, Error));
        EGirlSaviorExpeditionInteractionKind ExitKind;
        {
            // Model a later engine frame without ticking unrelated worlds or affecting other tests.
            TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
            TestTrue(TEXT("A live hero can commit on a later frame after leaving the zone"), Route->IsRescueCommitReady(*Hero));
            FGirlSaviorRescueObjectiveReceipt Verified;
            Verified.RunId = Encounter->CampRunId;
            Verified.MissionId = Spec.MissionId;
            Verified.HeroineId = Spec.RescuedHeroineId;
            Verified.Awards = Spec.RescueObjectiveAwards;
            TestTrue(TEXT("Deliver the verified receipt through the encounter"),
                Encounter->ApplyVerifiedRescueReceipt(Verified, Error));
            TestTrue(TEXT("Verified completion enters Evacuated"), Route->GetRescuePhase() == EGirlSaviorRescuePhase::Evacuated);
            TestEqual(TEXT("Verified evacuation grants objective XP"), Encounter->RunExperience.GetEarnedExperience().ObjectiveExperience, int64(30));
            TestTrue(TEXT("The verified rescue receipt can be reconciled again"), Encounter->ApplyVerifiedRescueReceipt(Verified, Error));
            TestEqual(TEXT("Reconciliation cannot grant twice"), Encounter->RunExperience.GetEarnedExperience().ObjectiveExperience, int64(30));
            TestTrue(TEXT("Verified completion opens the door"), Gate->IsOpen());
            TestFalse(TEXT("Evacuation does not stage an exit"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
            TestTrue(TEXT("The goal cache is now available"), Route->TryInteract(*Hero, Error));
            MoveHero(Route->FinalExtraction->GetActorLocation());
            TestTrue(TEXT("The final exit requires its own interaction"), Route->TryInteract(*Hero, Error));
            TestFalse(TEXT("The final exit cannot resolve on its input frame"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
        }
        {
            TGuardValue<uint64> FollowingExitFrame(GFrameCounter, GFrameCounter + 2);
            TestTrue(TEXT("The staged final exit resolves on a later frame"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
            TestTrue(TEXT("The resolved request identifies the final exit"), ExitKind == EGirlSaviorExpeditionInteractionKind::FinalExtraction);
        }
        const auto DefeatAfterEvacuation = Encounter->CaptureSettlement(EGirlSaviorExpeditionEnding::Defeated);
        TestTrue(TEXT("The terminal capture retains the completed rescue"), DefeatAfterEvacuation.Objective.bCompleted);
        TestEqual(TEXT("Defeat retains the verified objective XP in its request"),
            DefeatAfterEvacuation.Experience.EarnedExperience.ObjectiveExperience, int64(30));
        Route->FinalExtraction->Destroy();
        TestFalse(TEXT("Losing an exit invalidates the bound rescue actors"), Route->HasValidRescueActors());
    };

    ExerciseRoute(EFixtureEnding::Evacuated);
    ExerciseRoute(EFixtureEnding::DeathBeforeThresholdTick);
    ExerciseRoute(EFixtureEnding::DeathAfterThresholdTick);
    return true;
}

#endif
