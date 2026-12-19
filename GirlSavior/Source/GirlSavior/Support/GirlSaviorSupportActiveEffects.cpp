#include "Support/GirlSaviorSupportActiveEffects.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/World.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportValidation.h"

#define LOCTEXT_NAMESPACE "GirlSaviorActiveSupport"

namespace
{
bool Positive(float Value)
{
    return FMath::IsFinite(Value) && Value > 0.f;
}

bool ValidateTuning(const UObject& Definition, bool bValid, FText& OutError)
{
    return bValid || GirlSavior::SupportValidation::Fail(Definition, TEXT("Effects"),
        LOCTEXT("InvalidTuning", "Check the support effect's ranges, timing and amounts."), OutError);
}
}

bool UGirlSaviorChainLightningEffectDefinition::Validate(FText& OutError) const
{
    return ValidateTuning(*this, Positive(RangeCm) && Positive(JumpRangeCm) && Positive(Damage)
        && Positive(CooldownSeconds) && ExtraJumps >= 0 && ExtraJumps <= 2, OutError);
}

FName UGirlSaviorChainLightningEffectDefinition::GetEffectKey() const { return TEXT("ChainLightning"); }

float UGirlSaviorChainLightningEffectDefinition::ResolveOpeningDamage(int32 Rank) const
{
    return Damage * (1.f + 0.10f * Rank);
}

FText UGirlSaviorChainLightningEffectDefinition::BuildDetailsText(int32 Rank) const
{
    return FText::Format(LOCTEXT("LightningDetails", "Ближайшая цель до {0} м получает {1} магического урона. До {2} скачков на {3} м, каждый наносит половину урона. Перезарядка {4} с."),
        FText::AsNumber(RangeCm / 100.f), FText::AsNumber(ResolveOpeningDamage(Rank)), FText::AsNumber(ExtraJumps),
        FText::AsNumber(JumpRangeCm / 100.f), FText::AsNumber(CooldownSeconds));
}

UGirlSaviorSupportEffectRuntime* UGirlSaviorChainLightningEffectDefinition::CreateValidatedRuntime(UGirlSaviorSupportRun& Run, int32 Rank) const
{
    auto* Runtime = NewObject<UGirlSaviorActiveSupportRuntime>(&Run);
    Runtime->Kind = EGirlSaviorSupportActive::Lightning;
    Runtime->RangeCm = RangeCm;
    Runtime->SecondaryRangeCm = JumpRangeCm;
    Runtime->Amount = ResolveOpeningDamage(Rank);
    Runtime->Count = ExtraJumps;
    Runtime->Cooldown = CooldownSeconds;
    return Runtime;
}

bool UGirlSaviorRuneTurretEffectDefinition::Validate(FText& OutError) const
{
    return ValidateTuning(*this, Positive(RangeCm) && Positive(Damage) && Positive(ShotIntervalSeconds)
        && Positive(CooldownSeconds) && ShotCount >= 1 && ShotCount <= 4 && CooldownSeconds >= ShotIntervalSeconds * ShotCount, OutError);
}

FName UGirlSaviorRuneTurretEffectDefinition::GetEffectKey() const { return TEXT("RuneTurret"); }

FText UGirlSaviorRuneTurretEffectDefinition::BuildDetailsText(int32) const
{
    return FText::Format(LOCTEXT("TurretDetails", "Видимая цель до {0} м вызывает турель. До {1} выстрелов с интервалом {2} с по {3} физического урона. Перезарядка {4} с."),
        FText::AsNumber(RangeCm / 100.f), FText::AsNumber(ShotCount), FText::AsNumber(ShotIntervalSeconds),
        FText::AsNumber(Damage), FText::AsNumber(CooldownSeconds));
}

UGirlSaviorSupportEffectRuntime* UGirlSaviorRuneTurretEffectDefinition::CreateValidatedRuntime(UGirlSaviorSupportRun& Run, int32) const
{
    auto* Runtime = NewObject<UGirlSaviorActiveSupportRuntime>(&Run);
    Runtime->Kind = EGirlSaviorSupportActive::Turret;
    Runtime->RangeCm = RangeCm;
    Runtime->Amount = Damage;
    Runtime->Count = ShotCount;
    Runtime->Interval = ShotIntervalSeconds;
    Runtime->Cooldown = CooldownSeconds;
    return Runtime;
}

bool UGirlSaviorGuardianSealEffectDefinition::Validate(FText& OutError) const
{
    return ValidateTuning(*this, Positive(HealthThreshold) && HealthThreshold <= 1.f
        && Positive(DamageMultiplier) && DamageMultiplier <= 1.f && Positive(DurationSeconds)
        && Positive(CooldownSeconds) && CooldownSeconds >= DurationSeconds, OutError);
}

FName UGirlSaviorGuardianSealEffectDefinition::GetEffectKey() const { return TEXT("GuardianSeal"); }

FText UGirlSaviorGuardianSealEffectDefinition::BuildDetailsText(int32) const
{
    return FText::Format(LOCTEXT("SealDetails", "Попадание, оставившее не более {0} здоровья, снижает следующий входящий урон на {1} на {2} с. Перезарядка {3} с."),
        FText::AsPercent(HealthThreshold), FText::AsPercent(1.f - DamageMultiplier),
        FText::AsNumber(DurationSeconds), FText::AsNumber(CooldownSeconds));
}

UGirlSaviorSupportEffectRuntime* UGirlSaviorGuardianSealEffectDefinition::CreateValidatedRuntime(UGirlSaviorSupportRun& Run, int32) const
{
    auto* Runtime = NewObject<UGirlSaviorActiveSupportRuntime>(&Run);
    Runtime->Kind = EGirlSaviorSupportActive::Seal;
    Runtime->Amount = DamageMultiplier;
    Runtime->Threshold = HealthThreshold;
    Runtime->Interval = DurationSeconds;
    Runtime->Cooldown = CooldownSeconds;
    return Runtime;
}

bool UGirlSaviorActiveSupportRuntime::Attach(AGirlSaviorCharacter& Hero, FText& OutError)
{
    if (!Hero.GetDamageReceiver() || !Hero.GetWorld() || AbilityIndex == INDEX_NONE)
    {
        OutError = LOCTEXT("ActiveAttachFailed", "Не удалось подключить активное умение поддержки.");
        return false;
    }
    BoundHero = &Hero;
    auto& State = GetTypedOuter<UGirlSaviorSupportRun>()->GetMutableAbility(AbilityIndex);
    State.CooldownSeconds = Cooldown;
    State.bWaitsForDamage = Kind == EGirlSaviorSupportActive::Seal;
    if (State.bWaitsForDamage)
    {
        auto* Receiver = Hero.GetDamageReceiver();
        Receiver->OnDamageResolved.AddUniqueDynamic(this, &ThisClass::OnHeroDamage);
        if (State.ActiveEndsAt > Hero.GetWorld()->GetTimeSeconds())
        {
            Receiver->SetSupportDamageReduction(*this, SealDamageMultiplier, State.ActiveEndsAt);
        }
    }
    return true;
}

void UGirlSaviorActiveSupportRuntime::Detach()
{
    StopTurret();
    if (auto* Hero = BoundHero.Get(); Hero && Kind == EGirlSaviorSupportActive::Seal)
    {
        auto* Receiver = Hero->GetDamageReceiver();
        Receiver->OnDamageResolved.RemoveDynamic(this, &ThisClass::OnHeroDamage);
        Receiver->ClearSupportDamageReduction(*this);
    }
    BoundHero.Reset();
}

void UGirlSaviorActiveSupportRuntime::Activate(double Now, double Duration)
{
    auto* Run = GetTypedOuter<UGirlSaviorSupportRun>();
    auto& State = Run->GetMutableAbility(AbilityIndex);
    State.LastActivatedAt = Now;
    State.CooldownEndsAt = Now + Cooldown;
    State.ActiveEndsAt = Duration > 0.0 ? Now + Duration : 0.0;
    ++State.ActivationSequence;
    Run->OnChanged.Broadcast();
}

void UGirlSaviorActiveSupportRuntime::StopTurret()
{
    if (NextShot == 0)
    {
        return;
    }
    NextShot = 0;
    TurretRoom.Reset();
    auto* Run = GetTypedOuter<UGirlSaviorSupportRun>();
    auto& State = Run->GetMutableAbility(AbilityIndex);
    State.ActiveEndsAt = 0.0;
    State.TurretOrigin.Reset();
    Run->OnCue.Broadcast({EGirlSaviorSupportCue::TurretEnded, TurretFloor});
    Run->OnChanged.Broadcast();
}

bool UGirlSaviorActiveSupportRuntime::Strike(AGirlSaviorCombatEncounter& Encounter,
    FGirlSaviorSupportTargetQuery& Query, int32 SegmentIndex)
{
    const auto Target = Encounter.FindClosestVisibleSupportTarget(Query);
    auto* Enemy = Target.IsSet() ? Target->Enemy.Get() : nullptr;
    if (!Enemy)
    {
        return false;
    }
    auto* Run = GetTypedOuter<UGirlSaviorSupportRun>();
    const auto* Ability = Run->GetMutableAbility(AbilityIndex).Active;
    FGirlSaviorDamageSpec Spec;
    Spec.SourceFaction = EGirlSaviorFaction::Hero;
    Spec.Delivery = EGirlSaviorDamageDelivery::SupportStrike;
    Spec.SourceId = Ability->AbilityId;
    Spec.Cause = Ability->DisplayName;
    Spec.Instigator = BoundHero.Get();
    Spec.Causer = BoundHero.Get();
    Spec.Origin = Query.Origin;
    Spec.Contact = Target->Contact;
    Spec.bHasContact = true;
    Spec.Physical = Query.Physical;
    Spec.Magical = Query.Magical;
    if (Kind == EGirlSaviorSupportActive::Turret && Spec.Physical > 0.f
        && Enemy->TryBlockDirectPhysicalShot(Query.Origin - Target->Contact))
    {
        Spec.Physical = 0.f;
        if (Spec.Magical <= 0.f)
        {
            // The turret fired and spent this round, with the shield supplying the impact cue.
            if (Run->IsDispatchOpen())
            {
                Run->OnCue.Broadcast({EGirlSaviorSupportCue::TurretShot,
                    Query.Origin, Target->Contact, Enemy, 0.f, SegmentIndex});
            }
            return true;
        }
    }
    const auto Result = Enemy->GetDamageReceiver()->ResolveDamage(Spec);
    if (Result.Outcome != EGirlSaviorDamageOutcome::Applied || Result.HealthLost + Result.BarrierLost <= 0.0)
    {
        return false;
    }
    const bool bLightning = Kind == EGirlSaviorSupportActive::Lightning;
    if (Run->IsDispatchOpen())
    {
        if (bLightning && SegmentIndex == 0)
        {
            Activate(Encounter.GetWorld()->GetTimeSeconds());
        }
        Run->OnCue.Broadcast({bLightning ? EGirlSaviorSupportCue::LightningSegment : EGirlSaviorSupportCue::TurretShot,
            Query.Origin, Target->Contact, Target->Enemy.Get(), 0.f, SegmentIndex});
    }
    Query.Origin = Target->Contact;
    Query.Source = Target->Enemy.Get();
    Query.Excluded.Add(Target->Enemy);
    return true;
}

void UGirlSaviorActiveSupportRuntime::Advance(AGirlSaviorCombatEncounter& Encounter, double Now)
{
    auto* Hero = BoundHero.Get();
    if (!Hero)
    {
        return;
    }
    auto* Run = GetTypedOuter<UGirlSaviorSupportRun>();
    auto& State = Run->GetMutableAbility(AbilityIndex);
    if (Kind == EGirlSaviorSupportActive::Seal)
    {
        if (bSealArmed && Now >= State.ActiveEndsAt)
        {
            bSealArmed = false;
            State.ActiveEndsAt = 0.0;
            Hero->GetDamageReceiver()->ClearSupportDamageReduction(*this);
            Run->OnCue.Broadcast({EGirlSaviorSupportCue::SealEnded, Hero->GetActorLocation(), FVector::ZeroVector, Hero});
            Run->OnChanged.Broadcast();
        }
        return;
    }
    if (Kind == EGirlSaviorSupportActive::Turret && NextShot > 0)
    {
        if (!TurretRoom.IsValid() || Encounter.GetPhysicalHeroRoom() != TurretRoom.Get())
        {
            StopTurret();
            return;
        }
#if WITH_DEV_AUTOMATION_TESTS
        if (bTestLatestTurretCheckOnly)
        {
            const double ElapsedGameSeconds = Now - State.LastActivatedAt;
            if (ElapsedGameSeconds >= (Count + 1) * Interval)
            {
                StopTurret();
                return;
            }
            const int32 LatestDueCheck = FMath::FloorToInt32(ElapsedGameSeconds / Interval);
            NextShot = FMath::Max(NextShot, LatestDueCheck);
        }
#endif
        while (NextShot <= Count && Now >= State.LastActivatedAt + NextShot * Interval && Run->IsDispatchOpen())
        {
            FGirlSaviorSupportTargetQuery Query{TurretFloor + FVector(0, 0, 45), RangeCm, Amount};
            Strike(Encounter, Query, NextShot++);
        }
        if (NextShot > Count)
        {
            StopTurret();
        }
        return;
    }
    if (Now < State.CooldownEndsAt)
    {
        return;
    }
    FGirlSaviorSupportTargetQuery Query{Hero->GetActorLocation(), RangeCm};
    Query.Source = Hero;
    if (Kind == EGirlSaviorSupportActive::Lightning)
    {
        Query.Magical = Encounter.ResolveExpeditionChainLightningDamage(State.HeroineId, Amount);
        if (Strike(Encounter, Query, 0))
        {
            Query.RangeCm = SecondaryRangeCm;
            Query.Magical *= 0.5f;
            for (int32 Jump = 1; Jump <= Count && Run->IsDispatchOpen(); ++Jump)
            {
                if (!Strike(Encounter, Query, Jump))
                {
                    break;
                }
            }
        }
    }
    else
    {
        Query.Physical = Amount;
        if (Encounter.FindClosestVisibleSupportTarget(Query).IsSet() && Encounter.TryFindTurretFloor(TurretFloor))
        {
            TurretRoom = Encounter.GetPhysicalHeroRoom();
            NextShot = 1;
            State.TurretOrigin = TurretFloor;
            Activate(Now, Count * Interval);
            Run->OnCue.Broadcast({EGirlSaviorSupportCue::TurretStarted, TurretFloor, FVector::ZeroVector,
                nullptr, Count * Interval});
        }
    }
}

void UGirlSaviorActiveSupportRuntime::OnHeroDamage(const FGirlSaviorDamageResult& Result)
{
    auto* Run = GetTypedOuter<UGirlSaviorSupportRun>();
    auto* Hero = BoundHero.Get();
    if (!Run->IsDispatchOpen() || !Hero || Hero->GetWorld()->IsPaused()
        || Result.Outcome != EGirlSaviorDamageOutcome::Applied || Result.HealthLost <= 0.0 || Result.bKilled)
    {
        return;
    }
    auto* Receiver = Hero->GetDamageReceiver();
    const double Now = Hero->GetWorld()->GetTimeSeconds();
    if (Now < Run->GetMutableAbility(AbilityIndex).CooldownEndsAt
        || Result.HealthAfter > static_cast<double>(Threshold) * Receiver->GetMaxHealth())
    {
        return;
    }
    SealDamageMultiplier = Amount;
    bSealArmed = true;
    Receiver->SetSupportDamageReduction(*this, SealDamageMultiplier, Now + Interval);
    Activate(Now, Interval);
    Run->OnCue.Broadcast({EGirlSaviorSupportCue::SealStarted, Hero->GetActorLocation(), FVector::ZeroVector, Hero, Interval});
}

#undef LOCTEXT_NAMESPACE
