#include "Encounters/GirlSaviorCombatEncounter.h"

#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/PointLightComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Level.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Save/GirlSaviorVisitRoute.h"
#include "Support/GirlSaviorSupportRun.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCombatCheckpoint"

namespace
{
const FName AuthoredEnemyKind(TEXT("AuthoredEnemy"));

FSoftObjectPath ResolveCheckpointProfile(const FGirlSaviorExpeditionCheckpointRoute& Route,
    const AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile)
{
    if (Profile.GetOuter() != &Room) { return FSoftObjectPath(&Profile); }
    const auto* Saved = Route.Rooms.FindByPredicate([&Room](const auto& Value) { return Value.RoomId == Room.RoomId; });
    return Saved ? Saved->WaveProfile : FSoftObjectPath();
}
}

FName AGirlSaviorCombatEncounter::GetCheckpointEnemyId(const FEnemyRecord& Enemy) const
{
    if (Enemy.bFixture) { return Enemy.AuthoredSourceId; }
    return Enemy.GroupId > 0 && Enemy.GroupMemberIndex >= 0
        ? FName(*FString::Printf(TEXT("Wave.%lld.%d"), Enemy.GroupId, Enemy.GroupMemberIndex)) : NAME_None;
}

AGirlSaviorCombatRoom* AGirlSaviorCombatEncounter::FindCheckpointRoom(FName RoomId) const
{
    const auto* Found = Rooms.FindByPredicate([RoomId](const auto& Room) { return IsValid(Room) && Room->RoomId == RoomId; });
    return Found ? Found->Get() : nullptr;
}

bool AGirlSaviorCombatEncounter::CaptureCheckpointWaves(FGirlSaviorExpeditionCheckpoint& Checkpoint, double Now) const
{
    if (bCommittingFiniteWave) { return false; }
    auto& Saved = Checkpoint.Combat.Wave;
    Saved.NextGroupId = LastGroupId + 1;
    Saved.GroupsCommitted = CommittedWaveGroups;
    Saved.FiniteEncounterSpawnedMembers = FiniteEncounterSpawnedMembers;
    Saved.GroupsRetired = RetiredWaveMembers;
    Saved.ServedIntroductionRoomIds = ServedIntroductions;
    Saved.PressureRoomId = CurrentRoom.IsValid() ? CurrentRoom->RoomId : NAME_None;
    Saved.bHasLastApproachLocation = LastOutsideApproach.IsSet();
    Saved.LastApproachLocation = LastOutsideApproach.Get(FVector::ZeroVector);
    Saved.bHasLastCommit = LastCommittedGroupTime.IsSet();
    Saved.LastCommitAgeSeconds = LastCommittedGroupTime ? FMath::Max(0.0, Now - LastCommittedGroupTime.GetValue()) : 0.0;
    Saved.NextQueryDelaySeconds = FMath::Max(0.0, NextWaveQuery - Now);
    if (!Reservation) { return true; }
    if (!Reservation->Room.IsValid() || !Reservation->Profile.IsValid()) { return false; }
    if (const auto* Route = GetBoundExpeditionRoute(); Route
        && Checkpoint.Route.RescuePhase == EGirlSaviorExpeditionCheckpointRescuePhase::Evacuated
        && Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingCommit
        && Route->GetActiveRescueWaveProfile(*Reservation->Room.Get()) == Reservation->Profile.Get()
        && Reservation->Room->Profile != Reservation->Profile.Get())
    {
        // The evacuation snapshot owns the quiet profile; charging-side reservations expire with it.
        return true;
    }
    Saved.PendingGroupId = Reservation->Id;
    Saved.PendingRoomId = Reservation->Room->RoomId;
    Saved.PendingEntranceId = Reservation->EntranceId;
    Saved.PendingProfile = ResolveCheckpointProfile(Checkpoint.Route, *Reservation->Room.Get(), *Reservation->Profile.Get());
    Saved.PendingDelaySeconds = FMath::Max(0.0, Reservation->DueAt - Now);
    Saved.bPendingIntroduction = Reservation->bIntroduction;
    for (const auto& Member : Reservation->Members)
    {
        auto& Value = Saved.PendingMembers.AddDefaulted_GetRef();
        Value.Role = Member.Role;
        Value.EntranceSlotIndex = Member.SlotIndex;
        Value.FiniteRecipeMemberIndex = Member.FiniteRecipeMemberIndex;
        Value.Location = Member.Transform.GetLocation();
        Value.Rotation = Member.Transform.Rotator();
    }
    return true;
}

bool AGirlSaviorCombatEncounter::RestoreCheckpointWaves(const FGirlSaviorExpeditionCheckpoint& Checkpoint, double Now)
{
    if (!Checkpoint.HasValidFiniteEncounterState()) { return false; }
    for (const auto& SavedRoom : Checkpoint.Route.Rooms)
    {
        if (SavedRoom.FiniteEncounterRoles.IsEmpty()) { continue; }
        const auto* Room = FindCheckpointRoom(SavedRoom.RoomId);
        if (!bWavesEnabled || !Room || Room->FiniteEncounterRoles != SavedRoom.FiniteEncounterRoles) { return false; }
    }
    for (const auto& Room : Rooms)
    {
        if (!IsValid(Room) || Room->FiniteEncounterRoles.IsEmpty()) { continue; }
        const auto* SavedRoom = Checkpoint.Route.Rooms.FindByPredicate([&Room](const auto& Value)
            { return Value.RoomId == Room->RoomId; });
        if (!SavedRoom || SavedRoom->FiniteEncounterRoles != Room->FiniteEncounterRoles) { return false; }
    }
    const auto& Saved = Checkpoint.Combat.Wave;
    TOptional<FWaveReservation> Restored;
    if (Saved.PendingGroupId > 0)
    {
        auto* Room = FindCheckpointRoom(Saved.PendingRoomId);
        const auto* Profile = Room ? ResolveWaveProfileForRoom(*Room) : nullptr;
        const auto* Entrance = Room ? Room->Entrances.FindByPredicate([&Saved](const auto& Value)
            { return Value.EntranceId == Saved.PendingEntranceId; }) : nullptr;
        if (!bWavesEnabled || !Profile || !Entrance
            || ResolveCheckpointProfile(Checkpoint.Route, *Room, *Profile) != Saved.PendingProfile) { return false; }
        Restored = FWaveReservation{Saved.PendingGroupId, Room, Profile, Saved.PendingEntranceId,
            {}, Now, Now + Saved.PendingDelaySeconds, Saved.bPendingIntroduction};
        const bool bLegacyFiniteGroup = Checkpoint.RecordVersion == FGirlSaviorExpeditionCheckpoint::FiniteEncounterRecordVersion
            && !Room->FiniteEncounterRoles.IsEmpty();
        for (int32 Index = 0; Index < Saved.PendingMembers.Num(); ++Index)
        {
            const auto& Member = Saved.PendingMembers[Index];
            const FTransform Placement(Member.Rotation, Member.Location);
            if (!Entrance->Slots.IsValidIndex(Member.EntranceSlotIndex)
                || !(Entrance->Slots[Member.EntranceSlotIndex] * Room->GetActorTransform()).Equals(Placement, 0.01))
            {
                return false;
            }
            Restored->Members.Add({Member.Role, Member.EntranceSlotIndex, Placement,
                bLegacyFiniteGroup ? Index : Member.FiniteRecipeMemberIndex});
        }
    }
    Reservation = MoveTemp(Restored);
    LastGroupId = Saved.NextGroupId - 1;
    CommittedWaveGroups = Saved.GroupsCommitted;
    FiniteEncounterSpawnedMembers = Saved.FiniteEncounterSpawnedMembers;
    if (!Saved.CommittedFiniteWaveGroups.IsEmpty())
    {
        for (const auto& SavedRoom : Checkpoint.Route.Rooms)
        {
            if (Saved.CommittedFiniteWaveGroups.Contains(SavedRoom.RoomId))
            {
                const uint8 AllMembersSpawned = uint8((1u << SavedRoom.FiniteEncounterRoles.Num()) - 1u);
                FiniteEncounterSpawnedMembers.Add(SavedRoom.RoomId, AllMembersSpawned);
            }
        }
    }
    RetiredWaveMembers = Saved.GroupsRetired;
    ServedIntroductions = Saved.ServedIntroductionRoomIds;
    LastOutsideApproach.Reset();
    if (Saved.bHasLastApproachLocation) { LastOutsideApproach = Saved.LastApproachLocation; }
    LastCommittedGroupTime.Reset();
    if (Saved.bHasLastCommit) { LastCommittedGroupTime = Now - Saved.LastCommitAgeSeconds; }
    NextWaveQuery = Now + Saved.NextQueryDelaySeconds;
    return true;
}

bool AGirlSaviorCombatEncounter::StageCombatCheckpoint(FGirlSaviorExpeditionCheckpoint& Checkpoint, FText& OutError)
{
    OutError = LOCTEXT("CaptureFailed", "Не удалось записать состояние боя.");
    const auto* Pawn = Hero.Get();
    const auto* Route = GetBoundExpeditionRoute();
    const auto* Session = GetExpeditionSession();
    const auto* Admitted = Session ? Session->GetAdmittedLaunch(*GetWorld(), CampRunId) : nullptr;
    const auto* Movement = Pawn ? Cast<UGirlSaviorCharacterMovementComponent>(Pawn->GetCharacterMovement()) : nullptr;
    if (!Pawn || !Route || !Admitted || !Movement || !Pawn->GetDamageReceiver()->IsAlive() || bCheckpointCombatHeld || bCommittingFiniteWave
        || Checkpoint.RunId != CampRunId || (RunState != EGirlSaviorRunState::Waiting && RunState != EGirlSaviorRunState::Active)
        || !PendingRetirements.IsEmpty())
    {
        return false;
    }
    auto Staged = Checkpoint;
    Staged.Hero = {};
    Staged.Combat = {};
    Staged.SupportSlots.Reset();
    Staged.Campfires.Reset();
    Staged.Upgrades = {};
    const double Now = GetWorld()->GetTimeSeconds();
    const auto* Vitals = Pawn->GetDamageReceiver();
    Staged.Hero.Health = Vitals->GetHealth();
    Staged.Hero.MaximumHealth = Vitals->GetMaxHealth();
    Staged.Hero.BaseBarrier = Vitals->GetBaseBarrier();
    Staged.Hero.MaximumBaseBarrier = Vitals->GetInitialBarrier();
    Movement->CaptureCheckpointDash(Staged.Hero, Now);
    const auto WasEquippedAtLaunch = [Admitted](int32 Index, FName WeaponId)
    {
        return Admitted->WeaponSlots.IsValidIndex(Index) && Admitted->WeaponSlots[Index].WeaponId == WeaponId;
    };
    if (!Pawn->GetFireComponent()->CaptureCheckpointWeapons(Staged.Hero, Now)
        || !Staged.Hero.TryKeepCheckpointWeapons(WasEquippedAtLaunch) || !CaptureCheckpointWaves(Staged, Now))
    {
        return false;
    }
    auto& Combat = Staged.Combat;
    Combat.bCombatActive = RunState == EGirlSaviorRunState::Active;
    Combat.LastAttackId = LastAttackId;
    Combat.NextEnemyRegistrationOrder = NextEnemyRegistrationOrder;
    const auto ResolveId = [this](const AGirlSaviorEnemyCharacter& Enemy)
    {
        const auto* Found = LiveEnemies.Find(&Enemy);
        return Found && Enemy.GetDamageReceiver()->IsAlive() ? GetCheckpointEnemyId(*Found) : NAME_None;
    };
    for (const auto& [WeakEnemy, Record] : LiveEnemies)
    {
        const auto* Enemy = WeakEnemy.Get();
        if (!Enemy || !Enemy->GetDamageReceiver()->IsAlive()) { continue; }
        auto& Saved = Combat.Enemies.AddDefaulted_GetRef();
        Saved.EnemyId = GetCheckpointEnemyId(Record);
        Saved.RoomId = Record.LootRoomId;
        Saved.AuthoredSourceId = Record.AuthoredSourceId;
        Saved.OccupiedRoomId = Record.Room.IsValid() ? Record.Room->RoomId : NAME_None;
        Saved.WaveGroupId = Record.GroupId;
        Saved.WaveMemberIndex = Record.GroupMemberIndex;
        Saved.RegistrationOrder = Record.RegistrationOrder;
        Saved.ConsecutivePathFailures = Record.ConsecutivePathFailures;
        if (Saved.EnemyId.IsNone() || !Enemy->TryCaptureExpeditionCheckpointState(Saved,
            DangerousAttackHolder.Get() == Enemy->GetAttackComponent() || DangerousAttackHolder.Get() == Enemy))
        {
            return false;
        }
        if (!Record.bFixture)
        {
            const auto* Defaults = GetEnemyDefaults(Record.Role);
            if (!Defaults || !Defaults->Definition) { return false; }
            Saved.Definition = FSoftObjectPath(Defaults->Definition.Get());
            Saved.bUsesGeneratedTuning = Enemy->Definition->GetOuter() == Enemy;
        }
    }
    Combat.Enemies.Sort([](const auto& A, const auto& B) { return A.RegistrationOrder < B.RegistrationOrder; });
    for (const auto& [SourceId, RoomId] : DefeatedCheckpointSources)
    {
        Combat.DefeatedAuthoredSources.Add({RoomId, AuthoredEnemyKind, SourceId});
    }
    Combat.DefeatedAuthoredSources.Sort([](const auto& A, const auto& B) { return A.SourceId.LexicalLess(B.SourceId); });
    TArray<AGirlSaviorTestProjectile*> Projectiles;
    for (const auto& Entry : LiveProjectiles)
    {
        if (auto* Projectile = Entry.Get()) { Projectiles.Add(Projectile); }
    }
    Projectiles.Sort([](const auto& A, const auto& B) { return A.GetFName().LexicalLess(B.GetFName()); });
    for (const auto* Projectile : Projectiles)
    {
        const auto* EnemyOwner = Cast<AGirlSaviorEnemyCharacter>(Projectile->GetOwner());
        const FName OwnerId = EnemyOwner ? ResolveId(*EnemyOwner) : NAME_None;
        const int64 ProjectileId = Combat.Projectiles.Num() + 1;
        if (!Projectile->TryCaptureExpeditionCheckpoint(Combat.Projectiles.AddDefaulted_GetRef(), ProjectileId, OwnerId,
            DangerousAttackHolder.Get() == Projectile))
        {
            return false;
        }
    }
    if (HasDangerousAttack()
        && (!Route->RuntimeRollingBoulder.IsValid() || DangerousAttackHolder.Get() != Route->RuntimeRollingBoulder.Get())
        && !Combat.Enemies.ContainsByPredicate([](const auto& Enemy) { return Enemy.Attack.bHoldsDangerousAttackSlot; })
        && !Combat.Projectiles.ContainsByPredicate([](const auto& Projectile) { return Projectile.bHoldsDangerousAttackSlot; }))
    {
        return false;
    }
    if (SupportRun)
    {
        if (!SupportRun->CaptureCheckpoint(Staged.SupportSlots, Now, ResolveId)) { return false; }
    }
    else { Staged.SupportSlots.SetNum(FGirlSaviorSupportLoadout::SlotCount); }
    for (const auto* Hearth : Route->GetCampfires())
    {
        if (!IsValid(Hearth)) { return false; }
        const FName RoomId = Route->FindRuntimeCampfireRoomId(Hearth->SourceId);
        const auto* Room = RoomId.IsNone() ? FindRoomAt(Hearth->GetActorLocation()) : FindCheckpointRoom(RoomId);
        if (!Room || !Hearth->CaptureCheckpoint(Room->RoomId, Staged.Campfires.AddDefaulted_GetRef())) { return false; }
    }
    if (UpgradeRun)
    {
        if (!UpgradeRun->GetPendingOffer() && UpgradeRun->HasQueuedRewards()
            && !UpgradeRun->TryResolveNextOffer(CaptureExpeditionUpgradeBuild(), OutError))
        {
            return false;
        }
        UpgradeRun->CaptureCheckpoint(Staged.Upgrades);
    }
    Combat.bHasRuntimeState = true;
    if ((bPassageEncounter && !GirlSavior::Visits::TransformCheckpointFrame(Staged, Route->PassageRoot, true))
        || !Staged.IsStructurallyValid())
    {
        return false;
    }
    Checkpoint = MoveTemp(Staged);
    OutError = FText::GetEmpty();
    return true;
}

bool AGirlSaviorCombatEncounter::RestoreCampfireProtection(AGirlSaviorSafeArea& Boundary)
{
    if (!bCheckpointCombatHeld || !ActiveCampfireBoundary.IsExplicitlyNull() || Boundary.GetWorld() != GetWorld())
    {
        return false;
    }
    ActiveCampfireBoundary = &Boundary;
    Boundary.SetProtectionActive(true);
    return true;
}

bool AGirlSaviorCombatEncounter::RestoreCombatCheckpointHeld(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    const FTransform& Spawn, FText& OutError, bool bKeepLivePassagePawn)
{
    OutError = LOCTEXT("RestoreFailed", "Сохранённое состояние боя не удалось восстановить.");
    auto* Pawn = Hero.Get();
    auto* Route = GetBoundExpeditionRoute();
    auto* Movement = Pawn ? Cast<UGirlSaviorCharacterMovementComponent>(Pawn->GetCharacterMovement()) : nullptr;
    const auto& Combat = Checkpoint.Combat;
    if (!bCheckpointCombatHeld || bCheckpointCombatRestored || (!bKeepLivePassagePawn && !GetWorld()->IsPaused()) || !Pawn || !Route || !Movement
        || !Combat.bHasRuntimeState || Checkpoint.RunId != CampRunId || !Checkpoint.IsStructurallyValid()
        || !LiveProjectiles.IsEmpty() || Spawn.ContainsNaN())
    {
        return false;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Route->GetCampfires().Num() != Checkpoint.Campfires.Num())
    {
        return false;
    }
    TArray<AGirlSaviorExpeditionCampfire*, TInlineAllocator<2>> SavedCampfires;
    bool bHasBurningCampfire = false;
    for (const auto& State : Checkpoint.Campfires)
    {
        auto* Hearth = Route->FindCampfireBySource(State.SourceId);
        if (!Hearth) { return false; }
        const FName RoomId = Route->FindRuntimeCampfireRoomId(State.SourceId);
        const auto* Room = RoomId.IsNone() ? FindRoomAt(Hearth->GetActorLocation()) : FindCheckpointRoom(RoomId);
        const bool bBurning = State.Phase == EGirlSaviorCampfirePhase::Burning;
        if (!Room || Room->RoomId != State.RoomId || (bHasBurningCampfire && bBurning))
        {
            return false;
        }
        bHasBurningCampfire |= bBurning;
        SavedCampfires.Add(Hearth);
    }
    const auto ResolveSource = [Route](const FGirlSaviorUpgradeSourceKey& Source, FText& DisplayName)
    {
        if (Source.Kind == EGirlSaviorUpgradeSourceKind::Campfire) { return Route->FindCampfireBySource(Source.InstanceId) != nullptr; }
        if (Route->SideChallenges.ContainsByPredicate([&](const auto& Entry)
            { return Entry.Role == TEXT("SpurElite") && Entry.RoomId == Source.InstanceId; }))
        {
            DisplayName = NSLOCTEXT("GirlSaviorCombat", "SideElite", "Элитный враг");
            return true;
        }
        if (Source.InstanceId != Route->GetHuntTargetInstanceId()) { return false; }
        DisplayName = Route->GetHuntTargetDisplayName();
        return true;
    };
    // Older generated shells had working hearths but no upgrade catalog. Keep their saved fire phases.
    const bool bLegacyHearth = UpgradeRun && Checkpoint.Upgrades.Catalog.IsNull()
        && Checkpoint.Route.IsRuntimeGenerated() && !Checkpoint.Campfires.IsEmpty() && !Route->UpgradeCatalog;
    if ((!bLegacyHearth && ((UpgradeRun != nullptr) != !Checkpoint.Upgrades.Catalog.IsNull()
        || (UpgradeRun && !UpgradeRun->TryRestoreCheckpoint(Checkpoint.Upgrades, ResolveSource))))
        || !RunExperience.TryRestore(CampRunId, Checkpoint.Experience)
        || !RestoreExpeditionPawnUpgrades(*Pawn, false))
    {
        return false;
    }
    if (IsValid(ExpeditionTorch))
    {
        ExpeditionTorch->SetAttenuationRadius(ResolveExpeditionTorchRadius(ExpeditionTorchBaseRadiusCm));
    }
    auto* Vitals = Pawn->GetDamageReceiver();
    const auto& SavedHero = Checkpoint.Hero;
    FText WeaponError;
    if (Checkpoint.Launch.MaximumHealthMultiplier != RunPermanentMaxHealthMultiplier
        || Vitals->GetMaxHealth() != SavedHero.MaximumHealth || Vitals->GetInitialBarrier() != SavedHero.MaximumBaseBarrier
        || !Vitals->TryRestoreHeroExpeditionVitals(SavedHero.Health, SavedHero.BaseBarrier)
        || !Pawn->GetFireComponent()->TryRestoreCheckpointWeapons(SavedHero, Now, RunWeaponSlots, WeaponError))
    {
        if (!WeaponError.IsEmpty()) { OutError = MoveTemp(WeaponError); }
        return false;
    }
    RunActiveWeaponIndex = SavedHero.ActiveWeaponSlot;
    RunShotDeadline = Pawn->GetFireComponent()->GetNextShotGameTime();
    auto* SpawnRoom = FindCheckpointRoom(Checkpoint.Marker.RoomId);
    if (!SpawnRoom
        || (bKeepLivePassagePawn && !SpawnRoom->ContainsPoint(Pawn->GetActorLocation()))
        || (!bKeepLivePassagePawn
            && !Pawn->SetActorLocationAndRotation(Spawn.GetLocation(), Spawn.Rotator(), false, nullptr, ETeleportType::TeleportPhysics))
        || !Movement->TryRestoreCheckpointDash(SavedHero, Now))
    {
        return false;
    }
    CurrentRoom = SpawnRoom;
    // Continue is paused. World-space curse parts must follow the restored pawn before its first tick.
    if (Route->RuntimeDuckCurse.IsValid()) { Route->RuntimeDuckCurse->RefreshRestoredForm(*Pawn); }
    if (IsValid(SafeArea)) { SafeArea->RegisterPawn(Pawn); }
    if (auto* Controller = Cast<AGirlSaviorPlayerController>(Pawn->GetController()); Controller && !bKeepLivePassagePawn)
    {
        if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager)) { Camera->RequestFollowSnap(); }
    }
    for (int32 Index = 0; Index < SavedCampfires.Num(); ++Index)
    {
        const auto& State = Checkpoint.Campfires[Index];
        auto* Hearth = SavedCampfires[Index];
        if (!IsValid(Hearth) || !Hearth->ApplyCheckpoint(State, State.RoomId))
        {
            return false;
        }
    }
    if (auto* Boundary = ActiveCampfireBoundary.Get()) { Boundary->RegisterPawn(Pawn); }
    if (!RestoreCheckpointWaves(Checkpoint, Now)) { return false; }

    TMap<FName, AGirlSaviorEnemyCharacter*> EnemyById;
    for (const auto& [Key, Record] : LiveEnemies)
    {
        const FName Id = GetCheckpointEnemyId(Record);
        if (!Key.IsValid() || !Record.bFixture || Record.bPublished || Id.IsNone() || EnemyById.Contains(Id)) { return false; }
        EnemyById.Add(Id, Key.Get());
    }
    for (const auto& Source : Combat.DefeatedAuthoredSources)
    {
        auto* Enemy = EnemyById.FindRef(Source.SourceId);
        if (!Enemy || Source.Kind != AuthoredEnemyKind || LiveEnemies.FindChecked(Enemy).LootRoomId != Source.RoomId
            || Route->IsRequiredEnemy(*Enemy)) { return false; }
        DefeatedCheckpointSources.Add(Source.SourceId, Source.RoomId);
        LiveEnemies.Remove(Enemy);
        EnemyById.Remove(Source.SourceId);
        Enemy->Destroy();
    }
    DangerousAttackId = 0;
    DangerousAttackHolder.Reset();
    TSet<FName> BoundEnemyIds;
    for (const auto& Saved : Combat.Enemies)
    {
        auto* Occupied = FindCheckpointRoom(Saved.OccupiedRoomId);
        auto* Enemy = EnemyById.FindRef(Saved.EnemyId);
        if (Saved.AuthoredSourceId.IsNone())
        {
            const auto* Defaults = GetEnemyDefaults(Saved.Role);
            const auto* LootRoom = FindCheckpointRoom(Saved.RoomId);
            if (Enemy || !Defaults || !LootRoom || FSoftObjectPath(Defaults->Definition.Get()) != Saved.Definition) { return false; }
            const FWaveMember Placement{Saved.Role, INDEX_NONE, FTransform(Saved.Rotation, Saved.Location)};
            Enemy = SpawnWaveMember(Placement, *LootRoom, Saved.bUsesGeneratedTuning, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            if (!Enemy || !RegisterEnemy(*Enemy, Occupied, Saved.RoomId, false, Saved.WaveGroupId, Saved.WaveMemberIndex))
            {
                if (IsValid(Enemy)) { Enemy->Destroy(); }
                return false;
            }
            EnemyById.Add(Saved.EnemyId, Enemy);
        }
        if (!Enemy || (!Saved.OccupiedRoomId.IsNone() && !Occupied)
            || (Route->IsObjectiveComplete() && Route->IsMarkedHuntTarget(*Enemy))) { return false; }
        auto& Record = LiveEnemies.FindChecked(Enemy);
        if (Record.LootRoomId != Saved.RoomId || GetCheckpointEnemyId(Record) != Saved.EnemyId
            || !Enemy->TryApplyExpeditionCheckpointStateHeld(Saved)) { return false; }
        Record.Room = Occupied;
        Record.RegistrationOrder = Saved.RegistrationOrder;
        Record.ConsecutivePathFailures = Saved.ConsecutivePathFailures;
        BoundEnemyIds.Add(Saved.EnemyId);
        if (Saved.Attack.bHoldsDangerousAttackSlot)
        {
            DangerousAttackId = Saved.Attack.AttackId;
            DangerousAttackHolder = Enemy->IsRiftWeaver() ? static_cast<UObject*>(Enemy) : Enemy->GetAttackComponent();
        }
    }
    if (BoundEnemyIds.Num() != EnemyById.Num()) { return false; }
    NextEnemyRegistrationOrder = Combat.NextEnemyRegistrationOrder;
    LastAttackId = Combat.LastAttackId;
    for (const auto& Saved : Combat.Projectiles)
    {
        AActor* ShotOwner = Saved.Faction == EGirlSaviorFaction::Hero ? static_cast<AActor*>(Pawn) : EnemyById.FindRef(Saved.OwnerEnemyId);
        if (!Saved.OwnerEnemyId.IsNone() && !ShotOwner) { return false; }
        auto* Projectile = AGirlSaviorTestProjectile::SpawnExpeditionCheckpointProjectileHeld(*GetWorld(), Saved, ShotOwner, *this);
        if (!Projectile) { return false; }
        LiveProjectiles.Add(Projectile);
        if (Saved.bHoldsDangerousAttackSlot)
        {
            DangerousAttackId = Saved.AttackId;
            DangerousAttackHolder = Projectile;
        }
    }
    if (SupportRun)
    {
        if (!SupportRun->ApplyCheckpoint(*Pawn, Checkpoint.SupportSlots, Now,
            [&EnemyById](FName Id) { return EnemyById.FindRef(Id); },
            [this](FName Id) { return FindCheckpointRoom(Id); }, OutError))
        {
            return false;
        }
    }
    else
    {
        const FGirlSaviorExpeditionCheckpointSupportSlot Empty;
        if (Checkpoint.SupportSlots.Num() != FGirlSaviorSupportLoadout::SlotCount
            || Checkpoint.SupportSlots.ContainsByPredicate([&Empty](const auto& Slot)
                { return !FGirlSaviorExpeditionCheckpointSupportSlot::StaticStruct()->CompareScriptStruct(&Slot, &Empty, 0); }))
        {
            return false;
        }
    }
    bRestoredCombatActive = Combat.bCombatActive;
    bCheckpointCombatRestored = true;
    for (AActor* Actor : GetLevel()->Actors)
    {
        auto* Presenter = Cast<AGirlSaviorCombatFeedbackPresenter>(Actor);
        if (!IsValid(Presenter) || Presenter->Encounter != this) { continue; }
        for (const auto& Entry : LiveEnemies)
        {
            if (auto* Enemy = Entry.Key.Get()) { Presenter->BindExpeditionCheckpointEnemy(*Enemy); }
        }
        for (const auto& Entry : LiveProjectiles)
        {
            if (auto* Projectile = Entry.Get()) { Presenter->BindExpeditionCheckpointProjectile(*Projectile); }
        }
    }
    for (const auto& Entry : LiveEnemies)
    {
        if (auto* Enemy = Entry.Key.Get()) { Enemy->GetAttackComponent()->ProjectExpeditionCheckpointWarning(); }
    }
    OutError = FText::GetEmpty();
    return true;
}

bool AGirlSaviorCombatEncounter::ReleaseRestoredCombatCheckpoint(FText& OutError)
{
    if (!bCheckpointCombatHeld || !bCheckpointCombatRestored || !Hero.IsValid() || GetWorld()->IsPaused())
    {
        OutError = LOCTEXT("ReleaseNotReady", "Бой ещё не готов к продолжению.");
        return false;
    }
    RunState = bRestoredCombatActive ? EGirlSaviorRunState::Active : EGirlSaviorRunState::Waiting;
    const auto* Route = GetBoundExpeditionRoute();
    auto* Boulder = Route ? Route->RuntimeRollingBoulder.Get() : nullptr;
    if (Boulder && Boulder->IsAttackInProgress() && !Boulder->TryReserveAttack())
    {
        OutError = LOCTEXT("RestoreBoulderReleaseFailed", "Не удалось восстановить спуск валуна.");
        return false;
    }
    if (HasMandatoryExpeditionUpgradeChoice())
    {
        ObserveExpeditionUpgradeWorldTick();
        UpdateExpeditionUpgradePresentation(GetWorld(), LEVELTICK_All, 0.f);
        if (!bOwnsUpgradePause)
        {
            OutError = LOCTEXT("ReleaseUpgradeFailed", "Не удалось восстановить выбор усиления.");
            return false;
        }
    }
    bCheckpointCombatHeld = false;
    bCheckpointCombatRestored = false;
    for (auto& [Key, Record] : LiveEnemies)
    {
        if (auto* Enemy = Key.Get())
        {
            Enemy->SetActorEnableCollision(true);
            Enemy->ReleaseExpeditionCheckpointState();
            Record.bPublished = true;
        }
    }
    for (const auto& Entry : LiveProjectiles)
    {
        if (auto* Projectile = Entry.Get()) { Projectile->ReleaseExpeditionCheckpointProjectile(); }
    }
    if (SupportRun) { SupportRun->SetSuspended(false); }
    if (auto* Controller = Cast<AGirlSaviorPlayerController>(Hero->GetController()))
    {
        Controller->SetFireAllowed(RunState == EGirlSaviorRunState::Active);
    }
    if (!bPassageEncounter || !bCheckpointNavReady) OnHeroChanged.Broadcast(Hero.Get());
    OutError = FText::GetEmpty();
    return true;
}

#undef LOCTEXT_NAMESPACE
