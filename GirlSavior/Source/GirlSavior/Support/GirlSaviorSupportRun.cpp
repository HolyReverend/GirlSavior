#include "Support/GirlSaviorSupportRun.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportEffectDefinition.h"
#include "TimerManager.h"
#include "Support/GirlSaviorSupportTypes.h"

#define LOCTEXT_NAMESPACE "GirlSaviorSupportRun"

// Build a new set of immutable tuning snapshots before touching a world actor.
bool UGirlSaviorSupportRun::Configure(TConstArrayView<const UGirlSaviorSupportAbilityDefinition*> Abilities, FText& OutError)
{
    if (!Effects.IsEmpty() || Abilities.Num() != 2 || !IsValid(Abilities[0]) || !IsValid(Abilities[1]))
    {
        OutError = LOCTEXT("InvalidLoadout", "Не удалось загрузить два умения поддержки.");
        return false;
    }
    if (!UGirlSaviorSupportAbilityDefinition::ValidatePair(*Abilities[0], *Abilities[1], OutError))
    {
        return false;
    }
    for (const auto* Ability : Abilities)
    {
        for (const UGirlSaviorSupportEffectDefinition* Definition : Ability->Effects)
        {
            if (!Definition->CreateRuntime(*this, OutError))
            {
                Effects.Reset();
                return false;
            }
        }
    }
    return true;
}

bool UGirlSaviorSupportRun::ConfigureSlots(TConstArrayView<FGirlSaviorResolvedSupportSlot> Slots, FText& OutError)
{
    if (!Effects.IsEmpty() || !AbilityStates.IsEmpty() || Slots.IsEmpty() || Slots.Num() > 2)
    {
        OutError = LOCTEXT("InvalidSlots", "Не удалось загрузить поддержку.");
        return false;
    }
    for (const FGirlSaviorResolvedSupportSlot& Slot : Slots)
    {
        if (!Slot.ActiveAbility || !Slot.PassiveAbility)
        {
            Effects.Reset();
            AbilityStates.Reset();
            HeroineDefinitions.Reset();
            AbilityDefinitions.Reset();
            OutError = LOCTEXT("InvalidSlotAbilities", "У героини отсутствуют умения поддержки.");
            return false;
        }
        HeroineDefinitions.Add(Slot.Heroine);
        const int32 Index = AbilityStates.Add(
            {Slot.SlotIndex, Slot.Heroine.Get(), Slot.ActiveAbility.Get(), Slot.PassiveAbility.Get(), Slot.HeroineId});
        AbilityStates[Index].ActiveRank = Slot.ActiveRank;
        AbilityStates[Index].PassiveRank = Slot.PassiveRank;
        for (const UGirlSaviorSupportAbilityDefinition* Ability : {Slot.PassiveAbility.Get(), Slot.ActiveAbility.Get()})
        {
            AbilityDefinitions.Add(Ability);
            const int32 AbilityRank = Ability == Slot.ActiveAbility.Get() ? Slot.ActiveRank : Slot.PassiveRank;
            for (const UGirlSaviorSupportEffectDefinition* Definition : Ability->Effects)
            {
                auto* Runtime = Definition ? Definition->CreateRuntime(*this, OutError, AbilityRank) : nullptr;
                if (!Runtime)
                {
                    Effects.Reset();
                    AbilityStates.Reset();
                    HeroineDefinitions.Reset();
                    AbilityDefinitions.Reset();
                    return false;
                }
                Runtime->AbilityIndex = Index;
            }
        }
    }
    return true;
}

void UGirlSaviorSupportRun::CloseDispatch()
{
    bDispatchOpen = false;
    OnChanged.Broadcast();
}

void UGirlSaviorSupportRun::SetSuspended(bool bValue)
{
    if (bSuspended != bValue)
    {
        bSuspended = bValue;
        OnChanged.Broadcast();
    }
}

TOptional<double> UGirlSaviorSupportRun::GetBarrierRechargeEndsAt() const
{
    if (IsAttached())
    {
        for (const UGirlSaviorSupportEffectRuntime* Effect : Effects)
        {
            if (const auto* Barrier = Cast<UGirlSaviorRechargeBarrierRuntime>(Effect))
            {
                if (const auto Deadline = Barrier->GetOutstandingRechargeDeadline(); Deadline.IsSet())
                {
                    return Deadline;
                }
            }
        }
    }
    return {};
}

void UGirlSaviorSupportRun::GetSlowedEnemies(TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>>& OutEnemies) const
{
    OutEnemies.Reset();
    if (!IsAttached())
    {
        return;
    }

    for (const UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        if (const auto* Slow = Cast<UGirlSaviorWeaponHitSlowRuntime>(Effect))
        {
            for (const auto& Entry : Slow->Slows)
            {
                if (const auto* Enemy = Entry.Key.Get(); Enemy && Enemy->GetDamageReceiver()->IsAlive())
                {
                    OutEnemies.AddUnique(Entry.Key);
                }
            }
        }
    }
}

void UGirlSaviorSupportRun::Advance(AGirlSaviorCombatEncounter& Encounter, double Now)
{
    for (UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        if (!IsDispatchOpen())
        {
            return;
        }
        Effect->Advance(Encounter, Now);
    }
}

// The encounter supplies an initialized hero. Roll back any partial install on failure.
bool UGirlSaviorSupportRun::Attach(AGirlSaviorCharacter& Hero, FText& OutError)
{
    if (bDispatchOpen || Effects.IsEmpty())
    {
        OutError = LOCTEXT("InvalidInstall", "Не удалось подготовить умения поддержки.");
        return false;
    }
    for (UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        if (!Effect->Attach(Hero, OutError))
        {
            Detach();
            return false;
        }
    }
    bDispatchOpen = true;
    bSuspended = false;
    OnChanged.Broadcast();
    return true;
}

// Gate callbacks before resetting live tuning, timers and subscriptions.
void UGirlSaviorSupportRun::Detach()
{
    CloseDispatch();
    for (UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        Effect->Detach();
    }
}

// The encounter already checks that the target is a registered enemy and belongs to this run.
void UGirlSaviorSupportRun::NotifyHeroWeaponDamage(AGirlSaviorEnemyCharacter& Enemy,
    const FGirlSaviorDamageResult& Result)
{
    if (!IsDispatchOpen() || Result.Outcome != EGirlSaviorDamageOutcome::Applied || Result.bKilled
        || Result.Spec.SourceFaction != EGirlSaviorFaction::Hero
        || Result.Spec.WeaponId.IsNone() || Result.Spec.ShotGroupId <= 0
        || Result.Spec.Delivery != EGirlSaviorDamageDelivery::DirectProjectile
        || Result.HealthLost + Result.BarrierLost <= 0.0 || !Enemy.GetDamageReceiver()->IsAlive())
    {
        return;
    }
    for (UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        Effect->OnHeroWeaponDamage(Enemy);
    }
}

// Retirement may happen while the terminal dispatch gate is closed.
void UGirlSaviorSupportRun::ForgetEnemy(AGirlSaviorEnemyCharacter& Enemy)
{
    for (UGirlSaviorSupportEffectRuntime* Effect : Effects)
    {
        Effect->ForgetEnemy(Enemy);
    }
}

// A successful hit refreshes one game-time timer for its victim without stacking.
void UGirlSaviorWeaponHitSlowRuntime::OnHeroWeaponDamage(AGirlSaviorEnemyCharacter& Enemy)
{
    if (!Enemy.GetWorld())
    {
        return;
    }
    ApplySlow(Enemy, 1.f - SlowFraction, DurationSeconds);
    GetTypedOuter<UGirlSaviorSupportRun>()->OnCue.Broadcast(
        {EGirlSaviorSupportCue::SlowStarted, Enemy.GetActorLocation(), FVector::ZeroVector, &Enemy, DurationSeconds});
}

void UGirlSaviorWeaponHitSlowRuntime::ApplySlow(AGirlSaviorEnemyCharacter& Enemy, float SpeedMultiplier, float DelaySeconds)
{
    UWorld& World = *Enemy.GetWorld();
    EffectWorld = &World;
    const TWeakObjectPtr<AGirlSaviorEnemyCharacter> WeakEnemy(&Enemy);
    Enemy.SetSupportWalkSpeedMultiplier(SpeedMultiplier);
    auto& Slow = Slows.FindOrAdd(WeakEnemy);
    Slow.SpeedMultiplier = SpeedMultiplier;
    // Install the timer before listeners can retire the enemy or close the run.
    World.GetTimerManager().SetTimer(Slow.ExpiryTimer,
        FTimerDelegate::CreateWeakLambda(this, [this, WeakEnemy]
        {
            ClearEnemySlow(WeakEnemy, EGirlSaviorSlowEndReason::Expired);
        }),
        DurationSeconds, false, DelaySeconds);
}

// Forget an affected enemy even if it was destroyed just before the timer expired.
void UGirlSaviorWeaponHitSlowRuntime::ClearEnemySlow(TWeakObjectPtr<AGirlSaviorEnemyCharacter> Enemy,
    EGirlSaviorSlowEndReason Reason)
{
    FAppliedSlow Slow;
    if (Slows.RemoveAndCopyValue(Enemy, Slow))
    {
        if (auto* World = EffectWorld.Get())
        {
            World->GetTimerManager().ClearTimer(Slow.ExpiryTimer);
        }
        if (auto* Target = Enemy.Get())
        {
            Target->ClearSupportWalkSpeedMultiplier();
            GetTypedOuter<UGirlSaviorSupportRun>()->OnCue.Broadcast(
                {EGirlSaviorSupportCue::SlowEnded, Target->GetActorLocation(), FVector::ZeroVector, Target, 0.f, 0, Reason});
        }
    }
}

// Remove the modifier as soon as an enemy leaves the encounter.
void UGirlSaviorWeaponHitSlowRuntime::ForgetEnemy(AGirlSaviorEnemyCharacter& Enemy)
{
    ClearEnemySlow(&Enemy, EGirlSaviorSlowEndReason::Removed);
}

// Stop every pending timer and restore the authored speeds of surviving targets.
void UGirlSaviorWeaponHitSlowRuntime::Detach()
{
    while (!Slows.IsEmpty())
    {
        ClearEnemySlow(Slows.CreateConstIterator().Key(), EGirlSaviorSlowEndReason::Removed);
    }
    EffectWorld.Reset();
}

// The fire component validates the effective rate against the equipped pistol.
bool UGirlSaviorWeaponRateRuntime::Attach(AGirlSaviorCharacter& Hero, FText& OutError)
{
    if (auto* Component = Hero.GetFireComponent(); Component && Component->SetSupportRateMultiplier(RateMultiplier))
    {
        Fire = Component;
        return true;
    }
    OutError = LOCTEXT("InvalidPistolRate", "Не удалось применить усиление темпа стрельбы.");
    return false;
}

// Reset future intervals without moving an already-committed shot deadline.
void UGirlSaviorWeaponRateRuntime::Detach()
{
    if (auto* Component = Fire.Get())
    {
        Component->SetSupportRateMultiplier(1.f);
    }
    Fire.Reset();
}

bool UGirlSaviorRechargeBarrierRuntime::Attach(AGirlSaviorCharacter& Hero, FText& OutError)
{
    auto* Component = Hero.GetDamageReceiver();
    UWorld* World = Hero.GetWorld();
    const double Now = World ? World->GetTimeSeconds() : 0.0;
    const bool bRechargeDue = RechargeEndsAt > 0.0 && RechargeEndsAt <= Now;
    // Keep a transferred reserve on its installed cap until the recharge deadline.
    const bool bUseSavedBarrier = SavedCapacity > 0.0 && !bRechargeDue;
    const double Capacity = bUseSavedBarrier ? SavedCapacity : (Component ? Component->GetMaxHealth() * HealthFraction : 0.0);
    return InstallBarrier(Hero, Capacity, bUseSavedBarrier ? SavedAmount : Capacity,
        RechargeEndsAt > Now ? TOptional<double>(RechargeEndsAt - Now) : TOptional<double>(), OutError);
}

bool UGirlSaviorRechargeBarrierRuntime::InstallBarrier(AGirlSaviorCharacter& Hero, double Capacity, double Amount,
    TOptional<double> RechargeDelay, FText& OutError)
{
    auto* Component = Hero.GetDamageReceiver();
    UWorld* World = Hero.GetWorld();
    if (!Component || !World || !Component->InstallSupportBarrier(Capacity, Amount))
    {
        OutError = LOCTEXT("InvalidBarrier", "Не удалось применить барьер поддержки.");
        return false;
    }
    Receiver = Component;
    EffectWorld = World;
    Component->OnDamageResolved.AddUniqueDynamic(this, &ThisClass::OnDamageResolved);
    if (RechargeDelay.IsSet())
    {
        const double DelaySeconds = RechargeDelay.GetValue();
        RechargeEndsAt = World->GetTimeSeconds() + DelaySeconds;
        World->GetTimerManager().SetTimer(RechargeTimer, this, &ThisClass::Recharge, RechargeDelaySeconds, false,
            static_cast<float>(DelaySeconds));
    }
    else
    {
        RechargeEndsAt = 0.0;
    }
    return true;
}

TOptional<double> UGirlSaviorRechargeBarrierRuntime::GetOutstandingRechargeDeadline() const
{
    const auto* Component = Receiver.Get();
    const auto* World = EffectWorld.Get();
    return Component && World && Component->IsAlive()
        && Component->GetSupportBarrier() < Component->GetSupportBarrierCapacity()
        && RechargeEndsAt > World->GetTimeSeconds() ? TOptional<double>(RechargeEndsAt) : TOptional<double>();
}

// Every committed loss restarts the game-time wait, even when the barrier absorbed the entire hit.
void UGirlSaviorRechargeBarrierRuntime::OnDamageResolved(const FGirlSaviorDamageResult& Result)
{
    auto* World = EffectWorld.Get();
    auto* Run = GetTypedOuter<UGirlSaviorSupportRun>();
    auto* Component = Receiver.Get();
    if (World && Component && Run->IsDispatchOpen()
        && Result.Outcome == EGirlSaviorDamageOutcome::Applied && !Result.bKilled
        && Result.HealthLost + Result.BarrierLost > 0.0)
    {
        RechargeEndsAt = World->GetTimeSeconds() + RechargeDelaySeconds;
        World->GetTimerManager().SetTimer(RechargeTimer, this, &ThisClass::Recharge, RechargeDelaySeconds, false);
        if (Result.SupportBarrierLost > 0.0)
        {
            AActor* Hero = Component->GetOwner();
            Run->OnCue.Broadcast(
                {EGirlSaviorSupportCue::BarrierChanged, Hero->GetActorLocation(), FVector::ZeroVector, Hero,
                    static_cast<float>(Component->GetSupportBarrier() / Component->GetSupportBarrierCapacity())});
        }
        Run->OnChanged.Broadcast();
    }
}

// The world clock handles pause. A temporary settlement suspension must not consume the timer.
void UGirlSaviorRechargeBarrierRuntime::Recharge()
{
    auto* Run = GetTypedOuter<UGirlSaviorSupportRun>();
    if (auto* Component = Receiver.Get(); Component && Run->IsAttached())
    {
        const double PreviousDeadline = RechargeEndsAt;
        RechargeEndsAt = 0.0;
        const double PreviousAmount = Component->GetSupportBarrier();
        if (!Component->RefillSupportBarrier(Component->GetMaxHealth() * HealthFraction))
        {
            RechargeEndsAt = PreviousDeadline;
            return;
        }
        if (Receiver.Get() == Component && Component->GetSupportBarrier() > PreviousAmount)
        {
            AActor* Hero = Component->GetOwner();
            Run->OnCue.Broadcast(
                {EGirlSaviorSupportCue::BarrierRefilled, Hero->GetActorLocation(), FVector::ZeroVector, Hero, 1.0f});
            Run->OnChanged.Broadcast();
        }
    }
}

// Cancel the refill and disconnect before changing the receiver's displayed barrier cap.
void UGirlSaviorRechargeBarrierRuntime::Detach()
{
    if (auto* World = EffectWorld.Get())
    {
        World->GetTimerManager().ClearTimer(RechargeTimer);
    }
    if (auto* Component = Receiver.Get())
    {
        Component->OnDamageResolved.RemoveDynamic(this, &ThisClass::OnDamageResolved);
        SavedCapacity = Component->GetSupportBarrierCapacity();
        SavedAmount = Component->GetSupportBarrier();
        Component->RemoveSupportBarrier();
    }
    Receiver.Reset();
    EffectWorld.Reset();
}

#undef LOCTEXT_NAMESPACE
