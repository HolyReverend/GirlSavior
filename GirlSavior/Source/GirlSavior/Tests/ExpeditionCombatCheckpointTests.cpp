#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFiniteWaveCheckpointTest,
    "GirlSavior.Expedition.Checkpoint.FiniteWave",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFiniteWaveCheckpointTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Checkpoint test world"), World)) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    Room->RoomId = TEXT("Room.Finite");
    Room->bAllowsReinforcements = true;
    Room->Profile = NewObject<UGirlSaviorWaveProfile>(Room);
    using ERole = EGirlSaviorEnemyRole;
    Room->FiniteEncounterRoles = {ERole::Pursuer, ERole::Shooter, ERole::Pursuer,
        ERole::Charger, ERole::Pursuer, ERole::Pursuer};
    auto& Entrance = Room->Entrances.AddDefaulted_GetRef();
    Entrance.EntranceId = TEXT("Entrance.Side");
    Encounter->Rooms.Add(Room);
    Encounter->bWavesEnabled = true;

    FGirlSaviorExpeditionCheckpoint Pending;
    Pending.RecordVersion = FGirlSaviorExpeditionCheckpoint::FiniteEncounterRecordVersion;
    auto& RoomRow = Pending.Route.Rooms.AddDefaulted_GetRef();
    RoomRow.RoomId = Room->RoomId;
    RoomRow.WaveProfile = FSoftObjectPath(TEXT("/Game/Test/Wave.Wave"));
    RoomRow.FiniteEncounterRoles = Room->FiniteEncounterRoles;
    auto& Wave = Pending.Combat.Wave;
    Wave.PendingGroupId = 3;
    Wave.NextGroupId = 4;
    Wave.PendingRoomId = Room->RoomId;
    Wave.PendingProfile = RoomRow.WaveProfile;
    Wave.PendingEntranceId = Entrance.EntranceId;
    Wave.PendingDelaySeconds = 1.5;
    for (int32 Index = 0; Index < RoomRow.FiniteEncounterRoles.Num(); ++Index)
    {
        Entrance.Slots.Emplace(FRotator::ZeroRotator, FVector(220, Index * 160, 95));
        auto& Member = Wave.PendingMembers.AddDefaulted_GetRef();
        const FTransform Placement = Entrance.Slots.Last() * Room->GetActorTransform();
        Member.EntranceSlotIndex = Index;
        Member.Role = RoomRow.FiniteEncounterRoles[Index];
        Member.Location = Placement.GetLocation();
        Member.Rotation = Placement.Rotator();
    }

    TArray<uint8> PendingV9Bytes;
    FMemoryWriter PendingV9Writer(PendingV9Bytes, true);
    TestTrue(TEXT("Write a v9 reservation with implicit recipe indices"),
        Pending.Serialize(PendingV9Writer) && !PendingV9Writer.IsError());
    FGirlSaviorExpeditionCheckpoint DecodedPendingV9;
    FMemoryReader PendingV9Reader(PendingV9Bytes, true);
    TestTrue(TEXT("Read the legacy pending member layout"),
        DecodedPendingV9.Serialize(PendingV9Reader) && !PendingV9Reader.IsError()
        && PendingV9Reader.AtEnd() && DecodedPendingV9.MatchesIntent(Pending));
    TestTrue(TEXT("Restore the complete pending group on a new clock"), Encounter->RestoreCheckpointWaves(DecodedPendingV9, 17.0));
    TestTrue(TEXT("The complete ordered group waits for the remaining delay"), Encounter->Reservation
        && Encounter->Reservation->DueAt == 18.5 && Encounter->Reservation->Members.Num() == 6
        && Encounter->Reservation->Members.Last().FiniteRecipeMemberIndex == 5);
    auto Changed = Pending;
    Changed.Combat.Wave.PendingMembers.Pop();
    TestFalse(TEXT("Reject a truncated pending group"), Encounter->RestoreCheckpointWaves(Changed, 90.0));
    Changed = Pending;
    Changed.Combat.Wave.PendingMembers[1].EntranceSlotIndex = 0;
    TestFalse(TEXT("Reject a duplicated entrance slot"), Encounter->RestoreCheckpointWaves(Changed, 90.0));
    Changed = Pending;
    Changed.Combat.Wave.PendingMembers[1].Location.X += 100.0;
    TestFalse(TEXT("Reject a moved entrance slot"), Encounter->RestoreCheckpointWaves(Changed, 90.0));
    Changed = Pending;
    Changed.Route.Rooms[0].FiniteEncounterRoles.Swap(0, 1);
    Changed.Combat.Wave.PendingMembers.Swap(0, 1);
    TestFalse(TEXT("Reject a recipe that differs from the reconstructed room"),
        Encounter->RestoreCheckpointWaves(Changed, 90.0));
    Changed = Pending;
    Changed.Combat.Wave.CommittedFiniteWaveGroups.Add(Room->RoomId, Wave.PendingGroupId);
    TestFalse(TEXT("Reject a group claimed as pending and committed"),
        Encounter->RestoreCheckpointWaves(Changed, 90.0));
    TestTrue(TEXT("Rejected state leaves the prior reservation intact"),
        Encounter->Reservation && Encounter->Reservation->DueAt == 18.5);

    auto Committed = Pending;
    Committed.Combat.Wave = {};
    Committed.Combat.Wave.NextGroupId = 4;
    Committed.Combat.Wave.GroupsCommitted = 1;
    Committed.Combat.Wave.CommittedFiniteWaveGroups.Add(Room->RoomId, 3);
    auto& Survivor = Committed.Combat.Enemies.AddDefaulted_GetRef();
    Survivor.RoomId = Room->RoomId;
    Survivor.WaveGroupId = 3;
    Survivor.WaveMemberIndex = 1;
    Survivor.Role = ERole::Shooter;
    TestTrue(TEXT("Restore the ledger with a surviving member at its original index"),
        Encounter->RestoreCheckpointWaves(Committed, 25.0)
        && Encounter->FiniteEncounterSpawnedMembers.FindRef(Room->RoomId) == 0x3f && !Encounter->Reservation);
    Changed = Committed;
    Changed.Combat.Enemies[0].Role = ERole::Charger;
    TestFalse(TEXT("Reject a survivor with a forged role"), Encounter->RestoreCheckpointWaves(Changed, 25.0));
    Changed = Committed;
    Changed.Combat.Enemies[0].RoomId = TEXT("Room.Other");
    TestFalse(TEXT("Reject a survivor with a forged group origin"), Encounter->RestoreCheckpointWaves(Changed, 25.0));
    Changed = Committed;
    Changed.Combat.Wave.CommittedFiniteWaveGroups.Add(Room->RoomId, 4);
    TestFalse(TEXT("Reject a future committed group ID"), Encounter->RestoreCheckpointWaves(Changed, 25.0));

    Committed.Combat.Enemies.Reset();
    TestTrue(TEXT("A fully defeated group remains consumed"), Encounter->RestoreCheckpointWaves(Committed, 25.0)
        && Encounter->FiniteEncounterSpawnedMembers.FindRef(Room->RoomId) == 0x3f);
    FGirlSaviorExpeditionCheckpoint Captured = Committed;
    Captured.RecordVersion = FGirlSaviorExpeditionCheckpoint::CurrentRecordVersion;
    Captured.Combat.Wave = {};
    Encounter->bCommittingFiniteWave = true;
    TestFalse(TEXT("Capture cannot observe a staged group"), Encounter->CaptureCheckpointWaves(Captured, 30.0));
    Encounter->bCommittingFiniteWave = false;
    TestTrue(TEXT("Capture publishes the committed ledger"), Encounter->CaptureCheckpointWaves(Captured, 30.0)
        && Captured.Combat.Wave.FiniteEncounterSpawnedMembers.FindRef(Room->RoomId) == 0x3f);

    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    TestTrue(TEXT("Write the finite recipe and ledger"), Committed.Serialize(Writer) && !Writer.IsError());
    FGirlSaviorExpeditionCheckpoint Decoded;
    FMemoryReader Reader(Bytes, true);
    TestTrue(TEXT("Both finite fields round trip in the checkpoint"),
        Decoded.Serialize(Reader) && !Reader.IsError() && Reader.AtEnd() && Decoded.MatchesIntent(Committed));

    auto Partial = Pending;
    Partial.RecordVersion = FGirlSaviorExpeditionCheckpoint::FiniteEncounterBatchRecordVersion;
    auto& PartialWave = Partial.Combat.Wave;
    PartialWave.PendingGroupId = 5;
    PartialWave.NextGroupId = 6;
    PartialWave.GroupsCommitted = 2;
    PartialWave.FiniteEncounterSpawnedMembers.Add(Room->RoomId, 0x0f);
    PartialWave.PendingMembers.RemoveAt(0, 4);
    PartialWave.PendingMembers[0].FiniteRecipeMemberIndex = 4;
    PartialWave.PendingMembers[1].FiniteRecipeMemberIndex = 5;
    auto& FirstBatchSurvivor = Partial.Combat.Enemies.AddDefaulted_GetRef();
    FirstBatchSurvivor.RoomId = Room->RoomId;
    FirstBatchSurvivor.WaveGroupId = 3;
    FirstBatchSurvivor.WaveMemberIndex = 1;
    FirstBatchSurvivor.Role = ERole::Shooter;
    auto SecondBatchSurvivor = FirstBatchSurvivor;
    SecondBatchSurvivor.WaveGroupId = 4;
    SecondBatchSurvivor.WaveMemberIndex = 3;
    SecondBatchSurvivor.Role = ERole::Charger;
    Partial.Combat.Enemies.Add(SecondBatchSurvivor);

    TArray<uint8> PartialBytes;
    FMemoryWriter PartialWriter(PartialBytes, true);
    TestTrue(TEXT("Write a partially emitted recipe with a pending batch"),
        Partial.Serialize(PartialWriter) && !PartialWriter.IsError());
    FMemoryReader PartialReader(PartialBytes, true);
    TestTrue(TEXT("Read the spawned mask and pending recipe indices into a reused checkpoint"),
        Decoded.Serialize(PartialReader) && !PartialReader.IsError() && PartialReader.AtEnd() && Decoded.MatchesIntent(Partial));
    TestTrue(TEXT("Restore wave state for two committed batches and the remaining reservation"),
        Encounter->RestoreCheckpointWaves(Decoded, 40.0)
        && Encounter->FiniteEncounterSpawnedMembers.FindRef(Room->RoomId) == 0x0f
        && Encounter->Reservation && Encounter->Reservation->DueAt == 41.5
        && Encounter->Reservation->Members.Num() == 2
        && Encounter->Reservation->Members[0].FiniteRecipeMemberIndex == 4
        && Encounter->Reservation->Members[1].FiniteRecipeMemberIndex == 5);
    FGirlSaviorExpeditionCheckpoint Recaptured = Partial;
    Recaptured.Combat.Wave = {};
    TestTrue(TEXT("Re-capture preserves retired members and the pending recipe indices"),
        Encounter->CaptureCheckpointWaves(Recaptured, 40.0)
        && Recaptured.Combat.Wave.FiniteEncounterSpawnedMembers.FindRef(Room->RoomId) == 0x0f
        && Recaptured.Combat.Wave.PendingMembers.Num() == 2
        && Recaptured.Combat.Wave.PendingMembers[0].FiniteRecipeMemberIndex == 4
        && Recaptured.Combat.Wave.PendingMembers[1].FiniteRecipeMemberIndex == 5);
    Changed = Partial;
    Changed.Combat.Wave.PendingMembers[1].FiniteRecipeMemberIndex = 4;
    TestFalse(TEXT("Reject a duplicate pending member"), Changed.HasValidFiniteEncounterState());
    Changed = Partial;
    Changed.Combat.Wave.PendingMembers[0].FiniteRecipeMemberIndex = 0;
    TestFalse(TEXT("Reject pending members already spawned and retired"), Changed.HasValidFiniteEncounterState());
    Changed = Partial;
    Changed.Combat.Wave.FiniteEncounterSpawnedMembers[Room->RoomId] |= 0x40;
    TestFalse(TEXT("Reject an out-of-recipe ledger bit"), Changed.HasValidFiniteEncounterState());
    Changed = Partial;
    Changed.Combat.Enemies[1].WaveMemberIndex = 1;
    Changed.Combat.Enemies[1].Role = ERole::Shooter;
    TestFalse(TEXT("Reject duplicate survivors across batches"), Changed.HasValidFiniteEncounterState());
    Changed = Partial;
    Changed.Combat.Enemies[1].WaveGroupId = PartialWave.PendingGroupId;
    TestFalse(TEXT("Reject a committed actor with the pending batch ID"), Changed.HasValidFiniteEncounterState());

    auto Legacy = Committed;
    Legacy.RecordVersion = FGirlSaviorExpeditionCheckpoint::TypeSnapshotRecordVersion;
    TArray<uint8> InvalidBytes;
    FMemoryWriter InvalidWriter(InvalidBytes, true);
    TestTrue(TEXT("An older writer refuses to discard finite state"),
        Legacy.Serialize(InvalidWriter) && InvalidWriter.IsError());
    Legacy.Route.Rooms[0].FiniteEncounterRoles.Reset();
    Legacy.Combat.Wave.CommittedFiniteWaveGroups.Reset();
    TArray<uint8> LegacyBytes;
    FMemoryWriter LegacyWriter(LegacyBytes, true);
    TestTrue(TEXT("Write a legacy room and wave"), Legacy.Serialize(LegacyWriter) && !LegacyWriter.IsError());
    FMemoryReader LegacyReader(LegacyBytes, true);
    TestTrue(TEXT("Legacy reads clear finite state from a reused destination"),
        Decoded.Serialize(LegacyReader) && !LegacyReader.IsError() && LegacyReader.AtEnd() && Decoded.MatchesIntent(Legacy));

    Encounter->FiniteEncounterSpawnedMembers.Reset();
    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(0, 5000, 100), FRotator::ZeroRotator);
    Encounter->WaveSettings = NewObject<UGirlSaviorWaveSettings>(Encounter);
    Encounter->CurrentRoom = Room;
    Encounter->LastCommittedGroupTime = 10.0;
    Room->Volume->SetBoxExtent(FVector(1200, 1200, 300));
    auto* PursuerClass = LoadClass<AGirlSaviorEnemyCharacter>(nullptr,
        TEXT("/Game/Blueprints/Combat/BP_EnemyPursuer.BP_EnemyPursuer_C"));
    if (!TestNotNull(TEXT("Load the actual Pursuer class"), PursuerClass))
    {
        return false;
    }
    Encounter->EnemyClasses.Reset();
    Encounter->EnemyClasses.Add(ERole::Pursuer, PursuerClass);
    auto& FaultedReservation = Encounter->Reservation.Emplace();
    FaultedReservation = {4, Room, Room->Profile.Get(), Entrance.EntranceId, {}, 30.0, 30.2, false};
    FaultedReservation.Members = {
        {ERole::Pursuer, 0, FTransform(FVector(300, 100, 100)), 0},
        {ERole::Charger, 1, FTransform(FVector(500, 100, 100)), 1},
        {ERole::Pursuer, 2, FTransform(FVector(700, 100, 100)), 2},
    };
    Room->FiniteEncounterRoles = {ERole::Pursuer, ERole::Charger, ERole::Pursuer};
    const auto AttemptedGroup = FaultedReservation;
    const uint64 BeforeRegistrationOrder = Encounter->NextEnemyRegistrationOrder;
    Encounter->CommitFiniteGroup(30.2, *Room, *Room->Profile, AttemptedGroup);
    TestEqual(TEXT("The failure occurs after staging the first member"), Encounter->NextEnemyRegistrationOrder,
        BeforeRegistrationOrder + uint64(1));
    TestTrue(TEXT("Failed batch releases every staged actor and its reservation"),
        Encounter->LiveEnemies.IsEmpty() && !Encounter->Reservation && Encounter->FiniteEncounterSpawnedMembers.IsEmpty());
    TestFalse(TEXT("The staged enemy is gone from the world"), bool(TActorIterator<AGirlSaviorEnemyCharacter>(World)));
    TestEqual(TEXT("Failed batch preserves last successful timing"), Encounter->LastCommittedGroupTime.Get(0.0), 10.0);

    Room->FiniteEncounterRoles.Init(ERole::Pursuer, 6);
    Room->GeneratedMaximumGroupSize = 2;
    Room->GeneratedFiniteRoomCapacity = 2;
    for (int32 Batch = 0; Batch < 3; ++Batch)
    {
        TestEqual(TEXT("A two-place hall can start a two-member batch"), Encounter->GetFiniteBatchLimit(*Room), 2);
        const double Now = 34.0 + Batch * 4.0;
        auto& PendingBatch = Encounter->Reservation.Emplace();
        PendingBatch = {5 + Batch, Room, Room->Profile.Get(), Entrance.EntranceId,
            {{ERole::Pursuer, 0, FTransform(FVector(300, 100, 100)), Batch * 2},
             {ERole::Pursuer, 1, FTransform(FVector(500, 100, 100)), Batch * 2 + 1}}, Now - 0.2, Now, false};
        const auto BatchToCommit = PendingBatch;
        Encounter->CommitFiniteGroup(Now, *Room, *Room->Profile, BatchToCommit);
        TestEqual(TEXT("Only the successfully spawned members are recorded"),
            Encounter->FiniteEncounterSpawnedMembers.FindRef(Room->RoomId), static_cast<uint8>((1u << (2 * (Batch + 1))) - 1u));
        TestEqual(TEXT("Two living members fill the hall"), Encounter->GetFiniteBatchLimit(*Room), 0);
        TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> LiveActors;
        Encounter->LiveEnemies.GetKeys(LiveActors);
        if (TestEqual(TEXT("Only two living actors were registered"), LiveActors.Num(), 2))
        {
            if (auto* Enemy = LiveActors.Pop(EAllowShrinking::No).Get())
            {
                Encounter->UnregisterEnemy(Enemy);
                Enemy->Destroy();
                TestEqual(TEXT("One departure frees one place"), Encounter->GetFiniteBatchLimit(*Room), 1);
            }
        }
        for (const auto& Entry : LiveActors)
        {
            if (auto* Enemy = Entry.Get())
            {
                Encounter->UnregisterEnemy(Enemy);
                Enemy->Destroy();
            }
        }
    }
    return true;
}

#endif
