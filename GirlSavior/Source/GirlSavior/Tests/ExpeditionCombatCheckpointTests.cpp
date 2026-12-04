#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Combat/GirlSaviorTestProjectile.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointWaveReservationTest,
    "GirlSavior.Expedition.Checkpoint.WaveReservationAndProjectile",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointWaveReservationTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Checkpoint test world"), World)) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Source = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Target = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    Room->RoomId = TEXT("Room.Wave");
    Room->bAllowsReinforcements = true;
    Room->Profile = NewObject<UGirlSaviorWaveProfile>(Room);
    auto& Entrance = Room->Entrances.AddDefaulted_GetRef();
    Entrance.EntranceId = TEXT("Entrance.Side");
    Entrance.Slots.Add(FTransform(FRotator::ZeroRotator, FVector(220, 180, 95)));
    Source->Rooms.Add(Room);
    Target->Rooms.Add(Room);
    Target->bWavesEnabled = true;
    Source->CurrentRoom = Room;
    Source->LastGroupId = 4;
    Source->LastCommittedGroupTime = 80.0;
    Source->NextWaveQuery = 106.0;
    Source->LastOutsideApproach = FVector(20, 200, 95);
    auto& Reserved = Source->Reservation.Emplace();
    Reserved.Id = 4;
    Reserved.Room = Room;
    Reserved.Profile = Room->Profile.Get();
    Reserved.EntranceId = Entrance.EntranceId;
    Reserved.DueAt = 100.0;
    Reserved.bIntroduction = true;
    Reserved.Members.Add({EGirlSaviorEnemyRole::Pursuer, 0, Entrance.Slots[0] * Room->GetActorTransform()});

    FGirlSaviorExpeditionCheckpoint Checkpoint;
    auto& SavedRoom = Checkpoint.Route.Rooms.AddDefaulted_GetRef();
    SavedRoom.RoomId = Room->RoomId;
    SavedRoom.WaveProfile = FSoftObjectPath(TEXT("/Game/Test/Wave.Wave"));
    TestTrue(TEXT("Capture the bound wave at its deadline"), Source->CaptureCheckpointWaves(Checkpoint, 100.0));
    TestTrue(TEXT("A present reservation due now is distinct from no reservation"), Checkpoint.Combat.Wave.PendingGroupId == 4
        && Checkpoint.Combat.Wave.PendingDelaySeconds == 0.0);
    if (TestTrue(TEXT("Restore the reservation on a different game clock"), Target->RestoreCheckpointWaves(Checkpoint, 250.0)))
    {
        TestTrue(TEXT("Keep the reserved placement, role, introduction and due-now status"), Target->Reservation
            && Target->Reservation->DueAt == 250.0 && Target->Reservation->bIntroduction && Target->Reservation->Members.Num() == 1
            && Target->Reservation->Members[0].Transform.Equals(Reserved.Members[0].Transform));
        TestEqual(TEXT("Reuse the saved age of the last wave"), Target->LastCommittedGroupTime.Get(0.0), 230.0);
        TestEqual(TEXT("Rebase the next query"), Target->NextWaveQuery, 256.0);
        auto Changed = Checkpoint;
        Changed.Combat.Wave.PendingMembers[0].EntranceSlotIndex = 42;
        TestFalse(TEXT("Reject a removed entrance slot"), Target->RestoreCheckpointWaves(Changed, 300.0));
        TestEqual(TEXT("Rejected placement keeps the admitted deadline"), Target->Reservation->DueAt, 250.0);
    }
    Target->RunState = EGirlSaviorRunState::Active;
    FGirlSaviorExpeditionCheckpointProjectile SavedShot;
    SavedShot.ProjectileId = 1;
    SavedShot.AttackId = 42;
    SavedShot.ProjectileClass = FSoftObjectPath(AGirlSaviorTestProjectile::StaticClass());
    SavedShot.Faction = EGirlSaviorFaction::Enemy;
    SavedShot.Location = FVector(1000, 0, 1000);
    SavedShot.Origin = FVector(900, 0, 1000);
    SavedShot.PhysicalDamage = 10.0;
    SavedShot.RadiusCm = 4.0;
    SavedShot.SpeedCmPerSecond = 100.0;
    SavedShot.DistanceTraveledCm = 100.0;
    SavedShot.MaxDistanceCm = 150.0;
    SavedShot.RemainingLifetimeSeconds = 4.0;
    SavedShot.bHoldsDangerousAttackSlot = true;
    auto* Shot = AGirlSaviorTestProjectile::SpawnExpeditionCheckpointProjectileHeld(*World, SavedShot, nullptr, *Target);
    if (TestNotNull(TEXT("Reconstruct a shot whose shooter has already died"), Shot))
    {
        Shot->DispatchBeginPlay();
        auto* Flight = Shot->FindComponentByClass<UProjectileMovementComponent>();
        if (!TestNotNull(TEXT("Restored flight component"), Flight)) { return false; }
        // The isolated world skips InitializeActorsForPlay, which normally activates movement.
        Flight->Activate(true);
        Flight->SetComponentTickEnabled(false);
        TestTrue(TEXT("Reinstate the shot as holder"), Target->TryAcquireDangerousAttack(SavedShot.AttackId, *Shot));
        Shot->Tick(1.f);
        TestTrue(TEXT("A held shot cannot advance or release its slot"),
            Shot->GetActorLocation().Equals(SavedShot.Location) && Target->HasDangerousAttack());
        Shot->ReleaseExpeditionCheckpointProjectile();
        Shot->Tick(0.25f);
        TestEqual(TEXT("The shot resumes at the saved speed"), Shot->GetActorLocation().X, 1025.0, 0.01);
        TestTrue(TEXT("A moving shot still owns the slot"), Target->HasDangerousAttack());
        double EndX = 0.0;
        const auto Completion = Shot->OnCompleted.AddLambda([&](AGirlSaviorTestProjectile* Ended,
            EGirlSaviorProjectileCompletion Reason)
        {
            TestEqual(TEXT("Unobstructed restored shot ends by range"), Reason, EGirlSaviorProjectileCompletion::RangeExpired);
            EndX = Ended->GetActorLocation().X;
        });
        Shot->Tick(0.26f);
        Shot->OnCompleted.Remove(Completion);
        TestEqual(TEXT("The final step is clipped to the saved remaining range"), EndX, 1050.0, 0.01);
        TestFalse(TEXT("The shot releases its slot at the saved range limit"), Target->HasDangerousAttack());
    }
    return true;
}

#endif
