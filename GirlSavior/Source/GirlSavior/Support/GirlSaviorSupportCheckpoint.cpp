#include "Support/GirlSaviorSupportRun.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportActiveEffects.h"
#include "Support/GirlSaviorSupportTypes.h"

#define LOCTEXT_NAMESPACE "GirlSaviorSupportCheckpoint"

namespace
{
bool IsCheckpointTimerDelay(double RemainingSeconds)
{
    return RemainingSeconds >= 0.0 && RemainingSeconds <= TNumericLimits<float>::Max();
}

bool IsEmptySlot(const FGirlSaviorExpeditionCheckpointSupportSlot& Slot)
{
    const FGirlSaviorExpeditionCheckpointSupportSlot Empty;
    return FGirlSaviorExpeditionCheckpointSupportSlot::StaticStruct()->CompareScriptStruct(&Slot, &Empty, 0);
}

bool DoesSlotMatch(const FGirlSaviorSupportAbilityState& Ability, const FGirlSaviorExpeditionCheckpointSupportSlot& Slot)
{
    return !Slot.HeroineId.IsNone() && Ability.HeroineId == Slot.HeroineId
        && Ability.Active && Ability.Active->AbilityId == Slot.ActiveAbilityId
        && Ability.Passive && Ability.Passive->AbilityId == Slot.PassiveAbilityId
        && Ability.ActiveRank == Slot.ActiveRank && Ability.PassiveRank == Slot.PassiveRank;
}

struct FCheckpointSupportTargets
{
    AGirlSaviorCombatRoom* TurretRoom = nullptr;
    TArray<AGirlSaviorEnemyCharacter*> SlowedEnemies;
};
}

bool UGirlSaviorSupportRun::CaptureCheckpoint(TArray<FGirlSaviorExpeditionCheckpointSupportSlot>& OutSlots, double Now,
    TFunctionRef<FName(const AGirlSaviorEnemyCharacter&)> ResolveEnemyId) const
{
    if (!IsAttached() || !FMath::IsFinite(Now))
    {
        return false;
    }

    TArray<FGirlSaviorExpeditionCheckpointSupportSlot> Slots;
    Slots.SetNum(FGirlSaviorSupportLoadout::SlotCount);
    for (const FGirlSaviorSupportAbilityState& Ability : AbilityStates)
    {
        if (!Slots.IsValidIndex(Ability.SlotIndex) || !Slots[Ability.SlotIndex].HeroineId.IsNone()
            || Ability.HeroineId.IsNone() || !Ability.Active || !Ability.Passive)
        {
            return false;
        }
        auto& Slot = Slots[Ability.SlotIndex];
        Slot.HeroineId = Ability.HeroineId;
        Slot.ActiveAbilityId = Ability.Active->AbilityId;
        Slot.PassiveAbilityId = Ability.Passive->AbilityId;
        Slot.ActiveRank = Ability.ActiveRank;
        Slot.PassiveRank = Ability.PassiveRank;
        Slot.CooldownSeconds = FMath::Max(0.0, Ability.CooldownEndsAt - Now);
    }

    for (const UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        if (!AbilityStates.IsValidIndex(Effect->AbilityIndex))
        {
            return false;
        }
        const auto& Ability = AbilityStates[Effect->AbilityIndex];
        auto& Slot = Slots[Ability.SlotIndex];
        if (const auto* Active = Cast<UGirlSaviorActiveSupportRuntime>(Effect))
        {
            if (Active->Kind == EGirlSaviorSupportActive::Seal && Active->bSealArmed)
            {
                Slot.bSealActive = true;
                Slot.SealRemainingSeconds = FMath::Max(0.0, Ability.ActiveEndsAt - Now);
                Slot.SealReduction = 1.0 - Active->SealDamageMultiplier;
            }
            if (Active->Kind == EGirlSaviorSupportActive::Turret && Active->NextShot > 0)
            {
                const auto* Room = Active->TurretRoom.Get();
                if (!Room || Room->RoomId.IsNone())
                {
                    return false;
                }
                Slot.Turret.RoomId = Room->RoomId;
                Slot.Turret.FloorLocation = Active->TurretFloor;
                Slot.Turret.NextShotIndex = Active->NextShot;
                Slot.Turret.NextShotDelaySeconds =
                    FMath::Max(0.0, Ability.LastActivatedAt + Active->NextShot * Active->Interval - Now);
            }
        }
        else if (const auto* Barrier = Cast<UGirlSaviorRechargeBarrierRuntime>(Effect))
        {
            const auto* Receiver = Barrier->Receiver.Get();
            const auto* World = Barrier->EffectWorld.Get();
            if (!Receiver || !World)
            {
                return false;
            }
            Slot.BarrierCapacity = Receiver->GetSupportBarrierCapacity();
            Slot.BarrierAmount = Receiver->GetSupportBarrier();
            const auto& Timers = World->GetTimerManager();
            Slot.bBarrierRechargePending = Timers.TimerExists(Barrier->RechargeTimer);
            Slot.BarrierRechargeRemainingSeconds = Slot.bBarrierRechargePending
                ? FMath::Max(0.f, Timers.GetTimerRemaining(Barrier->RechargeTimer)) : 0.0;
        }
        else if (const auto* Slow = Cast<UGirlSaviorWeaponHitSlowRuntime>(Effect); Slow && !Slow->Slows.IsEmpty())
        {
            const auto* World = Slow->EffectWorld.Get();
            if (!World)
            {
                return false;
            }
            const auto& Timers = World->GetTimerManager();
            for (const auto& Entry : Slow->Slows)
            {
                const auto* Enemy = Entry.Key.Get();
                const FName EnemyId = Enemy ? ResolveEnemyId(*Enemy) : NAME_None;
                if (EnemyId.IsNone() || !Enemy->GetDamageReceiver()->IsAlive() || !Timers.TimerExists(Entry.Value.ExpiryTimer)
                    || Slot.Slows.ContainsByPredicate([EnemyId](const auto& Saved) { return Saved.EnemyId == EnemyId; }))
                {
                    return false;
                }
                FGirlSaviorExpeditionCheckpointSupportSlow& Record = Slot.Slows.AddDefaulted_GetRef();
                Record.EnemyId = EnemyId;
                Record.RemainingSeconds = FMath::Max(0.f, Timers.GetTimerRemaining(Entry.Value.ExpiryTimer));
                Record.SpeedMultiplier = Entry.Value.SpeedMultiplier;
            }
            Slot.Slows.Sort([](const auto& Left, const auto& Right) { return Left.EnemyId.LexicalLess(Right.EnemyId); });
        }
    }

    OutSlots = MoveTemp(Slots);
    return true;
}

bool UGirlSaviorSupportRun::ApplyCheckpoint(AGirlSaviorCharacter& Hero,
    TConstArrayView<FGirlSaviorExpeditionCheckpointSupportSlot> Slots, double Now,
    TFunctionRef<AGirlSaviorEnemyCharacter*(FName)> ResolveEnemy,
    TFunctionRef<AGirlSaviorCombatRoom*(FName)> ResolveRoom, FText& OutError)
{
    const auto Reject = [&OutError]
    {
        OutError = LOCTEXT("InvalidCheckpoint", "Не удалось восстановить умения поддержки.");
        return false;
    };
    auto* Receiver = Hero.GetDamageReceiver();
    const auto* World = Hero.GetWorld();
    if (IsAttached() || Effects.IsEmpty() || Slots.Num() != FGirlSaviorSupportLoadout::SlotCount
        || !World || !Receiver || !Receiver->IsAlive() || !FMath::IsFinite(Now))
    {
        return Reject();
    }

    FCheckpointSupportTargets Targets[FGirlSaviorSupportLoadout::SlotCount];
    int32 OccupiedSlots = 0;
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        const auto& Slot = Slots[SlotIndex];
        const int32 AbilityIndex = AbilityStates.IndexOfByPredicate(
            [SlotIndex](const auto& Ability) { return Ability.SlotIndex == SlotIndex; });
        if (AbilityIndex == INDEX_NONE)
        {
            if (!IsEmptySlot(Slot))
            {
                return Reject();
            }
            continue;
        }
        ++OccupiedSlots;
        if (!DoesSlotMatch(AbilityStates[AbilityIndex], Slot) || Slot.Charges != 0 || Slot.Stacks != 0
            || !IsCheckpointTimerDelay(Slot.CooldownSeconds) || !IsCheckpointTimerDelay(Slot.SealRemainingSeconds)
            || !IsCheckpointTimerDelay(Slot.BarrierRechargeRemainingSeconds)
            || !IsCheckpointTimerDelay(Slot.BarrierCapacity) || !IsCheckpointTimerDelay(Slot.BarrierAmount)
            || Slot.BarrierAmount > Slot.BarrierCapacity)
        {
            return Reject();
        }

        const UGirlSaviorActiveSupportRuntime* Active = nullptr;
        bool bHasBarrier = false;
        bool bHasSlow = false;
        for (const UGirlSaviorSupportEffectRuntime* Effect : Effects)
        {
            if (Effect->AbilityIndex == AbilityIndex)
            {
                if (const auto* Candidate = Cast<UGirlSaviorActiveSupportRuntime>(Effect))
                {
                    if (Active)
                    {
                        return Reject();
                    }
                    Active = Candidate;
                }
                bHasBarrier |= Effect->IsA<UGirlSaviorRechargeBarrierRuntime>();
                bHasSlow |= Effect->IsA<UGirlSaviorWeaponHitSlowRuntime>();
            }
        }
        const auto& Turret = Slot.Turret;
        if (bHasBarrier != (Slot.BarrierCapacity > 0.0)
            || (!Slot.bBarrierRechargePending && Slot.BarrierRechargeRemainingSeconds != 0.0)
            || (Slot.bBarrierRechargePending && !bHasBarrier)
            || (Slot.bSealActive && (!Active || Active->Kind != EGirlSaviorSupportActive::Seal
                || !(Slot.SealReduction >= 0.0 && Slot.SealReduction < 1.0)))
            || (!Slot.bSealActive && (Slot.SealRemainingSeconds != 0.0 || Slot.SealReduction != 0.0))
            || (!Active && Slot.CooldownSeconds != 0.0) || (!bHasSlow && !Slot.Slows.IsEmpty()))
        {
            return Reject();
        }
        if (Turret.NextShotIndex > 0)
        {
            auto* Room = Turret.RoomId.IsNone() ? nullptr : ResolveRoom(Turret.RoomId);
            if (!Active || Active->Kind != EGirlSaviorSupportActive::Turret || Turret.NextShotIndex > Active->Count
                || !IsValid(Room) || Room->GetWorld() != World || Room->RoomId != Turret.RoomId
                || Turret.FloorLocation.ContainsNaN() || !IsCheckpointTimerDelay(Turret.NextShotDelaySeconds))
            {
                return Reject();
            }
            Targets[SlotIndex].TurretRoom = Room;
        }
        else if (Turret.NextShotIndex != 0 || !Turret.RoomId.IsNone()
            || Turret.FloorLocation != FVector::ZeroVector || Turret.NextShotDelaySeconds != 0.0)
        {
            return Reject();
        }
        for (const auto& Slow : Slot.Slows)
        {
            auto* Enemy = Slow.EnemyId.IsNone() ? nullptr : ResolveEnemy(Slow.EnemyId);
            if (!IsValid(Enemy) || Enemy->GetWorld() != World || !Enemy->GetDamageReceiver()->IsAlive()
                || !IsCheckpointTimerDelay(Slow.RemainingSeconds)
                || !(Slow.SpeedMultiplier > 0.0 && Slow.SpeedMultiplier < 1.0)
                || Targets[SlotIndex].SlowedEnemies.Contains(Enemy))
            {
                return Reject();
            }
            Targets[SlotIndex].SlowedEnemies.Add(Enemy);
        }
    }
    if (OccupiedSlots != AbilityStates.Num())
    {
        return Reject();
    }

    bSuspended = true;
    for (UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        const auto& Slot = Slots[AbilityStates[Effect->AbilityIndex].SlotIndex];
        auto* Barrier = Cast<UGirlSaviorRechargeBarrierRuntime>(Effect);
        const bool bAttached = Barrier
            ? Barrier->InstallBarrier(Hero, Slot.BarrierCapacity, Slot.BarrierAmount,
                Slot.bBarrierRechargePending ? TOptional<double>(Slot.BarrierRechargeRemainingSeconds) : TOptional<double>(), OutError)
            : Effect->Attach(Hero, OutError);
        if (!bAttached)
        {
            for (UGirlSaviorSupportEffectRuntime* Installed : Effects)
            {
                Installed->Detach();
            }
            return false;
        }
    }

    for (auto& Ability : AbilityStates)
    {
        const auto& Slot = Slots[Ability.SlotIndex];
        Ability.CooldownEndsAt = Now + Slot.CooldownSeconds;
        Ability.ActiveEndsAt = 0.0;
        Ability.LastActivatedAt = -1.0;
        Ability.ActivationSequence = 0;
        Ability.TurretOrigin.Reset();
    }
    for (UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        auto& Ability = AbilityStates[Effect->AbilityIndex];
        const auto& Slot = Slots[Ability.SlotIndex];
        const auto& SlotTargets = Targets[Ability.SlotIndex];
        if (auto* Active = Cast<UGirlSaviorActiveSupportRuntime>(Effect))
        {
            if (Active->Kind == EGirlSaviorSupportActive::Seal)
            {
                Receiver->ClearSupportDamageReduction(*Active);
                Active->bSealArmed = Slot.bSealActive;
                if (Slot.bSealActive)
                {
                    Ability.ActiveEndsAt = Now + Slot.SealRemainingSeconds;
                    Active->SealDamageMultiplier = 1.0 - Slot.SealReduction;
                    Receiver->SetSupportDamageReduction(*Active, Active->SealDamageMultiplier, Ability.ActiveEndsAt);
                }
            }
            if (SlotTargets.TurretRoom)
            {
                const auto& Turret = Slot.Turret;
                const double NextShotAt = Now + Turret.NextShotDelaySeconds;
                Active->TurretRoom = SlotTargets.TurretRoom;
                Active->TurretFloor = Turret.FloorLocation;
                Active->NextShot = Turret.NextShotIndex;
                Ability.TurretOrigin = Turret.FloorLocation;
                Ability.LastActivatedAt = NextShotAt - Active->NextShot * Active->Interval;
                Ability.ActiveEndsAt = NextShotAt + (Active->Count - Active->NextShot) * Active->Interval;
            }
        }
        else if (auto* Slow = Cast<UGirlSaviorWeaponHitSlowRuntime>(Effect))
        {
            for (int32 Index = 0; Index < Slot.Slows.Num(); ++Index)
            {
                const auto& Target = Slot.Slows[Index];
                Slow->ApplySlow(*SlotTargets.SlowedEnemies[Index], static_cast<float>(Target.SpeedMultiplier),
                    static_cast<float>(Target.RemainingSeconds));
            }
        }
    }
    bDispatchOpen = true;
    return true;
}

#undef LOCTEXT_NAMESPACE
