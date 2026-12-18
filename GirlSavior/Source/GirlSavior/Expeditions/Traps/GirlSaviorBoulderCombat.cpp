#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/Traps/GirlSaviorBoulderDimensions.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Traps/GirlSaviorBoulderVisuals.h"

bool AGirlSaviorRollingBoulder::IsAttackBlocked() const
{
    const auto* Encounter = CombatEncounter.Get();
    return !Encounter || !Encounter->CanAdvanceRollingBoulder() || Encounter->HasDangerousAttack()
        || Encounter->Reservation.IsSet() || Encounter->bCommittingFiniteWave;
}

bool AGirlSaviorRollingBoulder::TryReserveAttack()
{
    if (BoundRoute.IsValid()) CombatEncounter = BoundRoute->GetBoundEncounter();
    auto* Encounter = CombatEncounter.Get();
    if (!Encounter || Encounter->GetRunState() != EGirlSaviorRunState::Active)
    {
        return false;
    }
    if (Encounter->DangerousAttackHolder.Get() == this && AttackId == Encounter->DangerousAttackId)
    {
        return true;
    }
    if (Encounter->HasDangerousAttack() || Encounter->Reservation.IsSet() || Encounter->bCommittingFiniteWave)
    {
        return false;
    }
    const int64 NewAttackId = Encounter->AllocateAttackId();
    if (!Encounter->TryAcquireDangerousAttack(NewAttackId, *this))
    {
        return false;
    }
    AttackId = NewAttackId;
    return true;
}

void AGirlSaviorRollingBoulder::ReleaseAttack()
{
    if (auto* Encounter = CombatEncounter.Get())
    {
        Encounter->ReleaseDangerousAttack(AttackId, *this);
    }
    AttackId = 0;
}

void AGirlSaviorRollingBoulder::SweepContacts(float FromX, float ToX)
{
    auto* Encounter = CombatEncounter.Get();
    if (!Encounter || !Encounter->CanAdvanceRollingBoulder() || ToX < FromX)
    {
        return;
    }
    constexpr double RadiusCm = GirlSavior::Boulder::Radius;
    constexpr double CenterHeightCm = RadiusCm;
    constexpr double ChannelHalfWidthCm = GirlSavior::Boulder::Edge;
    struct FContact
    {
        TWeakObjectPtr<ACharacter> Target;
        FName Id;
        double CenterX;
        FVector CapsuleAxisPoint;
        bool bHero;
    };
    TArray<FContact, TInlineAllocator<8>> Contacts;
    const FTransform TrapToWorld = GetActorTransform();
    const auto CheckCapsule = [&](ACharacter& Target, FName Id, bool bHero)
    {
        if (Id.IsNone() || State.BoulderContacts.Contains(Id) || !Target.GetActorEnableCollision())
        {
            return;
        }
        const UCapsuleComponent& Capsule = *Target.GetCapsuleComponent();
        const FVector Center = TrapToWorld.InverseTransformPosition(Capsule.GetComponentLocation());
        const double TargetRadius = Capsule.GetScaledCapsuleRadius();
        const double AxisHalfHeight = Capsule.GetScaledCapsuleHalfHeight_WithoutHemisphere();
        // A body wholly outside the curb cannot be reached by the rock.
        if (FMath::Abs(Center.Y) - TargetRadius >= ChannelHalfWidthCm)
        {
            return;
        }
        const double AxisZ = FMath::Clamp(CenterHeightCm, Center.Z - AxisHalfHeight, Center.Z + AxisHalfHeight);
        const double ReachSquared = FMath::Square(RadiusCm + TargetRadius)
            - FMath::Square(Center.Y) - FMath::Square(AxisZ - CenterHeightCm);
        if (ReachSquared < 0.)
        {
            return;
        }
        const double ReachX = FMath::Sqrt(ReachSquared);
        const double FirstX = FMath::Max(double(FromX), Center.X - ReachX);
        if (FirstX <= ToX && FirstX <= Center.X + ReachX)
        {
            Contacts.Add({&Target, Id, FirstX, FVector(Center.X, Center.Y, AxisZ), bHero});
        }
    };
    if (auto* Hero = Encounter->GetHero())
    {
        CheckCapsule(*Hero, TEXT("Hero"), true);
    }
    const auto* Route = Encounter->GetBoundExpeditionRoute();
    for (const auto& [Key, Record] : Encounter->LiveEnemies)
    {
        auto* Enemy = Key.Get();
        if (Enemy && Record.bPublished && !Record.bDeathProcessed && Record.Role == EGirlSaviorEnemyRole::Pursuer
            && (!Route || (!Route->IsRequiredEnemy(*Enemy) && !Route->IsMarkedHuntTarget(*Enemy))))
        {
            CheckCapsule(*Enemy, Encounter->GetCheckpointEnemyId(Record), false);
        }
    }
    Contacts.Sort([](const FContact& A, const FContact& B)
    {
        return A.CenterX != B.CenterX ? A.CenterX < B.CenterX : A.Id.LexicalLess(B.Id);
    });
    for (const FContact& Hit : Contacts)
    {
        if (!IsValid(this) || !Encounter->CanAdvanceRollingBoulder())
        {
            break;
        }
        auto* Target = Hit.Target.Get();
        auto* Receiver = Target ? Target->FindComponentByClass<UGirlSaviorDamageReceiverComponent>() : nullptr;
        if (!Receiver || !Receiver->IsAlive())
        {
            continue;
        }
        State.BoulderContacts.Add(Hit.Id);
        const FVector BoulderCenter(Hit.CenterX, 0., CenterHeightCm);
        FVector ImpactDirection = (Hit.CapsuleAxisPoint - BoulderCenter).GetSafeNormal();
        if (ImpactDirection.IsNearlyZero())
        {
            ImpactDirection = FVector::ForwardVector;
        }
        FGirlSaviorDamageSpec Spec;
        Spec.Physical = 50.f;
        Spec.Delivery = EGirlSaviorDamageDelivery::DirectBoulder;
        Spec.SourceFaction = Hit.bHero ? EGirlSaviorFaction::Neutral : EGirlSaviorFaction::Hero;
        Spec.SourceId = State.SourceId;
        Spec.Cause = NSLOCTEXT("GirlSaviorRollingBoulder", "DeathCause", "Катящийся валун");
        Spec.Instigator = this;
        Spec.Causer = this;
        Spec.AttackId = AttackId;
        Spec.Origin = TrapToWorld.TransformPosition(BoulderCenter);
        Spec.Contact = TrapToWorld.TransformPosition(BoulderCenter + ImpactDirection * RadiusCm);
        Spec.ContactNormal = TrapToWorld.TransformVectorNoScale(ImpactDirection);
        Spec.bHasContact = true;
        const auto Result = Receiver->ResolveDamage(Spec);
        if (IsValid(this) && Result.Outcome == EGirlSaviorDamageOutcome::Applied
            && !Result.bKilled && Hit.Target.IsValid())
        {
            FVector KnockbackDirection = Spec.ContactNormal.GetSafeNormal2D();
            if (KnockbackDirection.IsNearlyZero())
            {
                KnockbackDirection = GetActorForwardVector().GetSafeNormal2D();
            }
            Knockbacks.Add({Hit.Target, KnockbackDirection});
        }
        if (IsValid(this) && Result.Outcome != EGirlSaviorDamageOutcome::Rejected)
        {
            const bool bProtected = Result.Outcome != EGirlSaviorDamageOutcome::Applied || Result.HealthLost <= 0.;
            Visuals->Contact(Spec.Contact, bProtected);
            PlayContact(Spec.Contact, bProtected);
        }
    }
}

void AGirlSaviorRollingBoulder::AdvanceKnockbacks(float DeltaSeconds)
{
    constexpr float DurationSeconds = .4f;
    constexpr double DistanceCm = 300.;
    const auto DisplacementAt = [](float Seconds)
    {
        return DistanceCm * (1. - FMath::Square(1. - Seconds / DurationSeconds));
    };
    for (int32 Index = Knockbacks.Num() - 1; Index >= 0; --Index)
    {
        auto& Knockback = Knockbacks[Index];
        ACharacter* Target = Knockback.Target.Get();
        const auto* Receiver = Target ? Target->FindComponentByClass<UGirlSaviorDamageReceiverComponent>() : nullptr;
        if (!Receiver || !Receiver->IsAlive() || !Target->GetActorEnableCollision())
        {
            Knockbacks.RemoveAtSwap(Index);
            continue;
        }
        const float NextElapsed = FMath::Min(Knockback.Elapsed + DeltaSeconds, DurationSeconds);
        const double StepCm = DisplacementAt(NextElapsed) - DisplacementAt(Knockback.Elapsed);
        Knockback.Elapsed = NextElapsed;
        FHitResult Hit;
        Target->AddActorWorldOffset(Knockback.Direction * StepCm, true, &Hit, ETeleportType::TeleportPhysics);
        if (Hit.bBlockingHit || NextElapsed >= DurationSeconds)
        {
            Knockbacks.RemoveAtSwap(Index);
        }
    }
}
