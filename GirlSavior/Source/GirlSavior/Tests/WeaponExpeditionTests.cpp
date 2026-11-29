#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponExpeditionRouteTest, "GirlSavior.Expeditions.WeaponSearch.Route",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponExpeditionRouteTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-500, 0, 0), FRotator::ZeroRotator);
    Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(100));

    auto SpawnRoom = [&](FName RoomId, double PositionXCm)
    {
        auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(PositionXCm, 0, 0), FRotator::ZeroRotator);
        Room->RoomId = RoomId;
        Room->Volume->SetBoxExtent(FVector(200));
        return Room;
    };
    auto* Entry = SpawnRoom(TEXT("Entry"), 0);
    auto* Fight = SpawnRoom(TEXT("Fight"), 600);
    auto* Reward = SpawnRoom(TEXT("Reward"), 1200);
    auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(900, 0, 0), FRotator::ZeroRotator);
    Gate->bStartsOpen = false;
    Gate->SetOpen(false);
    Entry->Neighbors = {{Fight, nullptr}};
    Fight->Neighbors = {{Entry, nullptr}, {Reward, Gate}};
    Reward->Neighbors = {{Fight, Gate}};
    Encounter->Rooms = {Reward, Entry, Fight};

    auto* Bounds = World->SpawnActor<ATriggerBox>(Fight->GetActorLocation(), FRotator::ZeroRotator);
    CastChecked<UBoxComponent>(Bounds->GetCollisionComponent())->SetBoxExtent(FVector(200));
    auto* EnemyDefinition = NewObject<UGirlSaviorEnemyDefinition>(World);
    EnemyDefinition->Role = EGirlSaviorEnemyRole::Pursuer;
    auto SpawnEnemy = [&](double PositionXCm)
    {
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(PositionXCm, 0, 0), FRotator::ZeroRotator);
        Enemy->FixtureRoomBounds = Bounds;
        Enemy->Definition = EnemyDefinition;
        return Enemy;
    };
    auto* FirstEnemy = SpawnEnemy(550);
    auto* SecondEnemy = SpawnEnemy(650);
    Encounter->PlacedEnemies = {FirstEnemy, SecondEnemy};

    auto SpawnPoint = [&](EGirlSaviorExpeditionInteractionKind Kind, double PositionXCm)
    {
        auto* Point = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(
            FVector(PositionXCm, 0, 0), FRotator::ZeroRotator);
        Point->InteractionKind = Kind;
        return Point;
    };
    Route->MissionId = TEXT("WeaponSearch.Fixture");
    Route->WeaponPickup = SpawnPoint(EGirlSaviorExpeditionInteractionKind::WeaponPickup, 1100);
    Route->FinalExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::FinalExtraction, 1300);
    Route->EarlyExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::EarlyExtraction, 300);
    FGirlSaviorExpeditionSpec Spec;
    Spec.Mode = EGirlSaviorExpeditionMode::WeaponSearch;
    Spec.MissionId = Route->MissionId;
    Spec.RewardWeaponId = TEXT("Shotgun");
    Spec.EnemyRoles = {EGirlSaviorEnemyRole::Pursuer};
    Spec.Rooms = {{Entry->RoomId, EGirlSaviorExpeditionRoomRule::PassThrough},
        {Fight->RoomId, EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies},
        {Reward->RoomId, EGirlSaviorExpeditionRoomRule::RewardRoom}};
    FGirlSaviorWeaponRow RewardRow;
    RewardRow.DisplayName = FText::FromString(TEXT("Shotgun"));
    FText Error;
    Reward->Neighbors.Reset();
    TestFalse(TEXT("A missing reciprocal link refuses binding"), Route->BindRoute(*Encounter, Spec, RewardRow, false, Error));
    TestTrue(TEXT("The missing link diagnostic identifies the room to repair"), Error.ToString().Contains(Fight->RoomId.ToString()));
    Reward->Neighbors = {{Fight, Gate}};
    if (!TestTrue(TEXT("Reordered authored rooms bind through stable IDs"), Route->BindRoute(*Encounter, Spec, RewardRow, false, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("The ordered spec supplies the entry room"), Route->GetEntryRoom(), Entry);
    TestTrue(TEXT("Both placed combatants are required"), Route->IsRequiredEnemy(*FirstEnemy) && Route->IsRequiredEnemy(*SecondEnemy));

    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(300, 0, 0), FRotator::ZeroRotator);
    auto* Controller = World->SpawnActor<APlayerController>();
    Controller->SetAsLocalPlayerController();
    Controller->Possess(Hero);
    // Primitive components suppress overlap updates until their owning actor begins play.
    Hero->DispatchBeginPlay();
    Route->EarlyExtraction->DispatchBeginPlay();
    Route->WeaponPickup->DispatchBeginPlay();
    Route->FinalExtraction->DispatchBeginPlay();
    FGirlSaviorVitals Vitals;
    Vitals.MaxHealth = 50.f;
    Hero->GetDamageReceiver()->InitializeVitals(Vitals, EGirlSaviorFaction::Hero);
    Encounter->Hero = Hero;
    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->CampRunId = FGuid::NewGuid();
    Encounter->ExpeditionRoute = Route;
    Encounter->bSettlementRouteBound = true;

    const auto MoveTo = [&](const AGirlSaviorExpeditionInteractionPoint& Point)
    {
        Hero->SetActorLocation(Point.GetActorLocation() + FVector(25, 0, 0));
        Hero->GetRootComponent()->UpdateOverlaps();
    };
    EGirlSaviorExpeditionInteractionKind ExitKind;
    MoveTo(*Route->EarlyExtraction);
    TestTrue(TEXT("Fixture hero is locally controlled"), Hero->IsLocallyControlled());
    TestTrue(TEXT("Fixture hero's collision shape reaches the early point"),
        Route->EarlyExtraction->IsPawnInReach(*Hero));
    auto* Wall = World->SpawnActor<AActor>();
    auto* WallCollision = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(WallCollision);
    WallCollision->InitBoxExtent(FVector(2, 40, 100));
    WallCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    WallCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    WallCollision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    WallCollision->RegisterComponent();
    WallCollision->SetWorldLocation(Route->EarlyExtraction->GetActorLocation() + FVector(12, 0, 0));
    TestFalse(TEXT("A visibility-blocking wall prevents the early-exit action"), Route->TryInteract(*Hero, Error));
    WallCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestTrue(TEXT("The empty early exit can stage a request"), Route->TryInteract(*Hero, Error));
    TestFalse(TEXT("A request cannot resolve on the input frame"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
    {
        TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
        TestTrue(TEXT("The following frame can resolve the early request"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
        TestTrue(TEXT("The consumed request identifies the early exit"), ExitKind == EGirlSaviorExpeditionInteractionKind::EarlyExtraction);
        TestFalse(TEXT("A request can only be consumed once"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
    }

    MoveTo(*Route->WeaponPickup);
    TestFalse(TEXT("The pickup is blocked while its progression gate is closed"), Route->TryInteract(*Hero, Error));
    Route->NotifyRequiredEnemyKilled(*FirstEnemy);
    Route->NotifyRequiredEnemyKilled(*FirstEnemy);
    TestFalse(TEXT("A repeated kill cannot open the gate"), Gate->IsOpen());
    Route->NotifyRequiredEnemyKilled(*SecondEnemy);
    TestTrue(TEXT("The final distinct kill opens the gate"), Gate->IsOpen());

    MoveTo(*Route->FinalExtraction);
    TestFalse(TEXT("The final exit is blocked until the weapon is picked up"), Route->TryInteract(*Hero, Error));
    MoveTo(*Route->WeaponPickup);
    TestTrue(TEXT("The pickup stages the selected reward"), Route->TryInteract(*Hero, Error));
    TestEqual(TEXT("The pending weapon is the selected reward"), Route->GetPendingWeaponId(), Spec.RewardWeaponId);
    TestFalse(TEXT("A collected pickup cannot be used again"), Route->TryInteract(*Hero, Error));
    MoveTo(*Route->FinalExtraction);
    TestTrue(TEXT("The final exit can now stage a request"), Route->TryInteract(*Hero, Error));
    {
        TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
        TestTrue(TEXT("The staged final exit is ready on the next frame"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
        Route->RecordExtractionFailure();
        TestEqual(TEXT("Saving failure retains the weapon for retry"), Route->GetPendingWeaponId(), Spec.RewardWeaponId);
        TestFalse(TEXT("Saving failure reports status"), Route->GetInteractionView(*Hero).Status.IsEmpty());
        TestTrue(TEXT("Saving failure permits a fresh exit request"), Route->TryInteract(*Hero, Error));
        Encounter->OnHeroDied({});
    }
    {
        TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
        TestFalse(TEXT("Defeat cancels a staged request before the next frame"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
    }
    TestTrue(TEXT("Defeat reports the weapon lost"), Route->GetOutcome().WeaponStatus == EGirlSaviorExpeditionWeaponOutcome::Lost);
    TestTrue(TEXT("Defeat clears the pending reward"), Route->GetPendingWeaponId().IsNone());
    TestTrue(TEXT("Death with a staged request closes the encounter as defeated"),
        Encounter->GetRunState() == EGirlSaviorRunState::Defeated);

    Gate->SetOpen(false);
    auto* CombatClearRoute = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    CombatClearRoute->MissionId = TEXT("CombatClear.Fixture");
    CombatClearRoute->EarlyExtraction = Route->EarlyExtraction;
    CombatClearRoute->FinalExtraction = Route->FinalExtraction;
    Spec.MissionId = CombatClearRoute->MissionId;
    Spec.Mode = EGirlSaviorExpeditionMode::CombatClear;
    Spec.RewardWeaponId = NAME_None;
    Spec.Rooms.Last().Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
    if (!TestTrue(TEXT("Combat Clear binds without a pickup or weapon row"),
        CombatClearRoute->BindRoute(*Encounter, Spec, nullptr, false, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->ExpeditionRoute = CombatClearRoute;
    MoveTo(*CombatClearRoute->FinalExtraction);
    TestFalse(TEXT("Combat Clear final exit stays closed with an outstanding fight"),
        CombatClearRoute->TryInteract(*Hero, Error));
    MoveTo(*CombatClearRoute->EarlyExtraction);
    TestTrue(TEXT("Combat Clear permits an early exit before the fight"), CombatClearRoute->TryInteract(*Hero, Error));
    CombatClearRoute->CancelExtractionRequest();
    CombatClearRoute->NotifyRequiredEnemyKilled(*FirstEnemy);
    TestEqual(TEXT("Combat Clear captures the number of distinct credited objective enemies"),
        CombatClearRoute->GetDefeatedRequiredEnemyCount(), 1);
    CombatClearRoute->NotifyRequiredEnemyKilled(*SecondEnemy);
    TestTrue(TEXT("Combat Clear completes when its required fight is cleared"), CombatClearRoute->IsObjectiveComplete());
    TestTrue(TEXT("Early exit is still available after the objective"), CombatClearRoute->TryInteract(*Hero, Error));
    CombatClearRoute->CancelExtractionRequest();
    MoveTo(*CombatClearRoute->FinalExtraction);
    TestTrue(TEXT("Combat Clear reaches its final point without a weapon"), CombatClearRoute->TryInteract(*Hero, Error));
    return true;
}

#endif
