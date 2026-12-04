#include "Enemies/GirlSaviorEnemyAttackComponent.h"

#include "Save/GirlSaviorExpeditionCheckpoint.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
using EEliteAttack = EGirlSaviorEliteAttackKind;
constexpr double FloorSampleStepCm = 20.0;
constexpr double ContactHeightToleranceCm = 45.0;
constexpr double CoverTraceHeightCm = 34.0;
constexpr double ShapeRefreshIntervalSeconds = 0.10;
}

bool UGirlSaviorEnemyAttackComponent::CanStonebreakerThreatenFrom(const FVector& Start,
    const AGirlSaviorCharacter& Hero) const
{
    using namespace GirlSavior::Stonebreaker;
    const auto* Capsule = Enemy->GetCapsuleComponent();
    const auto* HeroCapsule = Hero.GetCapsuleComponent();
    const auto* Encounter = OwningEncounter.Get();
    const FVector Target = HeroCapsule->GetComponentLocation();
    const FVector FloorStart = FloorPoint(Start);
    const FVector TargetFeet = Target - FVector(0, 0, HeroCapsule->GetScaledCapsuleHalfHeight());
    const auto Attack = SelectAttack(FVector::Dist2D(Start, Target), Stonebreaker.SlabMaxRange, Stonebreaker.WaveMaxRange);
    if (Attack == EAttack::None
        || FMath::Abs(TargetFeet.Z - FloorStart.Z) > ContactHeightToleranceCm
        || !Enemy->IsInFixtureRoom(Target) || Encounter->CrossesSafeArea(Start, Target)
        || !Encounter->IsBodyInView(Start, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()))
    {
        return false;
    }
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(StonebreakerAttackAdmission), false, Enemy.Get());
    if (GetWorld()->LineTraceTestByChannel(Start, Target, GirlSaviorCombatChannels::Occluder, Query))
    {
        return false;
    }
    const FVector Facing = (Target - Start).GetSafeNormal2D(UE_SMALL_NUMBER, Enemy->GetActorForwardVector());
    const float DistanceToCapsule = FMath::Max(0.0, FVector::Dist2D(Start, Target) - HeroCapsule->GetScaledCapsuleRadius());
    if (TraceStonebreakerReach(Start, FloorStart, Facing, DistanceToCapsule) < DistanceToCapsule)
    {
        return false;
    }
    const double Reach = Attack == EAttack::Slab ? Stonebreaker.SlabReach : Stonebreaker.WaveOuterRadius;
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Facing);
    const FVector ProbeCenter = FloorStart + Facing * Reach * 0.6;
    const FVector VisibleSamples[] = {FloorStart, ProbeCenter + Side * 65.0, ProbeCenter - Side * 65.0};
    return Encounter->IsWarningVisible(VisibleSamples);
}

bool UGirlSaviorEnemyAttackComponent::PrepareStonebreakerAttack(const AGirlSaviorCharacter& Hero, double Now)
{
    using namespace GirlSavior::Stonebreaker;
    const auto Attack = SelectAttack(FVector::Dist2D(Cue.Origin, Hero.GetActorLocation()),
        Stonebreaker.SlabMaxRange, Stonebreaker.WaveMaxRange);
    if (Attack == EAttack::None || (Attack == EAttack::Wave && Now < NextStoneWaveSeconds))
    {
        return false;
    }
    const bool bWave = Attack == EAttack::Wave;
    Cue.EliteAttack = bWave ? EEliteAttack::StoneWave : EEliteAttack::SlabStrike;
    Cue.bLocked = true;
    Preparation = bWave ? Stonebreaker.WavePreparation : Stonebreaker.SlabPreparation;
    Recovery = bWave ? Stonebreaker.WaveRecovery : Stonebreaker.SlabRecovery;
    LockedTail = Preparation;
    NextStonebreakerShapeRefreshSeconds = Now + ShapeRefreshIntervalSeconds;
    RefreshStonebreakerShape(true);
    if (bWave)
    {
        return true;
    }
    const auto* Capsule = Hero.GetCapsuleComponent();
    return CurrentStonebreakerShape.OverlapsCapsule(Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleRadius(),
        [this, &Hero](const FVector& FloorContact, const FVector& CapsuleCenter)
        {
            return CanStonebreakerContact(Hero, FloorContact, CapsuleCenter);
        });
}

void UGirlSaviorEnemyAttackComponent::RefreshStonebreakerShape(bool bLockShape)
{
    using namespace GirlSavior::Stonebreaker;
    const bool bWave = Cue.EliteAttack == EEliteAttack::StoneWave;
    Cue.FloorStart = FloorPoint(Cue.Origin);
    CurrentStonebreakerShape = FClippedFan::Build(Cue.FloorStart, Cue.Direction,
        bWave ? 180.f : Stonebreaker.SlabHalfAngleDegrees, bWave ? Stonebreaker.WaveOuterRadius : Stonebreaker.SlabReach,
        [this](const FVector& Start, const FVector& Direction, float LimitCm)
        {
            return TraceStonebreakerReach(Cue.Origin, Start, Direction, LimitCm);
        }, bLockShape ? nullptr : &LockedStonebreakerShape);
    if (bLockShape)
    {
        LockedStonebreakerShape = CurrentStonebreakerShape;
    }
    if (Cue.Phase != EGirlSaviorEnemyAttackPhase::Active)
    {
        UpdateStonebreakerWarning(bWave ? Stonebreaker.WaveInnerRadius : 0.f,
            bWave ? Stonebreaker.WaveOuterRadius : Stonebreaker.SlabReach);
    }
}

bool UGirlSaviorEnemyAttackComponent::TryRestoreStonebreakerShapes(const FGirlSaviorExpeditionCheckpointAttack& Saved)
{
    if (Saved.EliteAttack == EGirlSaviorEliteAttackKind::None || !Saved.bLocked)
    {
        return false;
    }
    const bool bWave = Saved.EliteAttack == EGirlSaviorEliteAttackKind::StoneWave;
    const auto Unclipped = [](const FVector&, const FVector&, float LimitCm) { return LimitCm; };
    LockedStonebreakerShape = GirlSavior::Stonebreaker::FClippedFan::Build(Saved.FloorStart, Saved.Direction,
        bWave ? 180.f : Stonebreaker.SlabHalfAngleDegrees,
        bWave ? Stonebreaker.WaveOuterRadius : Stonebreaker.SlabReach, Unclipped);
    if (!LockedStonebreakerShape.TryApplyWedgeReachCm(Saved.LockedStonebreakerReachCm))
    {
        return false;
    }
    CurrentStonebreakerShape = LockedStonebreakerShape;
    if (!CurrentStonebreakerShape.TryApplyWedgeReachCm(Saved.CurrentStonebreakerReachCm))
    {
        return false;
    }
    Recovery = bWave ? Stonebreaker.WaveRecovery : Stonebreaker.SlabRecovery;
    return true;
}

void UGirlSaviorEnemyAttackComponent::UpdateStonebreakerWarning(float InnerRadiusCm, float OuterRadiusCm)
{
    using namespace GirlSavior::Stonebreaker;
    auto Segments = CurrentStonebreakerShape.GetOuterBoundarySegments(InnerRadiusCm, OuterRadiusCm);
    if (InnerRadiusCm > 0.f)
    {
        Segments.Append(CurrentStonebreakerShape.GetArcSegments(InnerRadiusCm, InnerRadiusCm));
    }
    Cue.EliteWarningLines.Reset(Segments.Num() * 2);
    for (const FLineSegment& Segment : Segments)
    {
        Cue.EliteWarningLines.Add(Segment.Start);
        Cue.EliteWarningLines.Add(Segment.End);
    }
}

float UGirlSaviorEnemyAttackComponent::TraceStonebreakerReach(const FVector& BodyStart, const FVector& FloorStart,
    const FVector& Direction, float LimitCm) const
{
    const auto* Body = Enemy.Get();
    const auto* Encounter = OwningEncounter.Get();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(StonebreakerWarningReach), false, Body);
    const FVector CoverStart = FloorStart + FVector(0, 0, CoverTraceHeightCm);
    FHitResult Blocker;
    if (GetWorld()->SweepSingleByChannel(Blocker, CoverStart, CoverStart + Direction * LimitCm,
        FQuat::Identity, GirlSaviorCombatChannels::Occluder, FCollisionShape::MakeSphere(5.f), Query))
    {
        LimitCm *= Blocker.Time;
    }
    if (Encounter->CrossesSafeArea(CoverStart, CoverStart + Direction * LimitCm))
    {
        double Open = 0.0;
        double Blocked = LimitCm;
        for (int32 Step = 0; Step < 8; ++Step)
        {
            const double Mid = (Open + Blocked) * 0.5;
            if (Encounter->CrossesSafeArea(CoverStart, CoverStart + Direction * Mid))
            {
                Blocked = Mid;
            }
            else
            {
                Open = Mid;
            }
        }
        LimitCm = Open;
    }

    double Clear = 0.0;
    while (Clear < LimitCm)
    {
        const double Next = FMath::Min(Clear + FloorSampleStepCm, double(LimitCm));
        const FVector FloorPointAtRange = FloorStart + Direction * Next;
        const FVector BodyPoint = BodyStart + Direction * Next;
        FHitResult Floor;
        if (!Body->IsInFixtureRoom(BodyPoint)
            || !GetWorld()->LineTraceSingleByObjectType(Floor, FloorPointAtRange + FVector(0, 0, 12),
                FloorPointAtRange - FVector(0, 0, 13), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
            || !Body->GetCharacterMovement()->IsWalkable(Floor))
        {
            break;
        }
        Clear = Next;
    }
    return Clear;
}

bool UGirlSaviorEnemyAttackComponent::CanStonebreakerContact(const AGirlSaviorCharacter& Hero,
    const FVector& FloorContact, const FVector& CapsuleCenter) const
{
    const double FeetHeight = CapsuleCenter.Z - Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const bool bWave = Cue.EliteAttack == EEliteAttack::StoneWave;
    const FVector CoverStart = bWave ? Cue.FloorStart + FVector(0, 0, CoverTraceHeightCm) : Cue.Origin;
    const FVector CoverEnd = bWave ? FloorContact + FVector(0, 0, CoverTraceHeightCm) : CapsuleCenter;
    if (FMath::Abs(FeetHeight - FloorContact.Z) > ContactHeightToleranceCm
        || !Enemy->IsInFixtureRoom(CapsuleCenter) || OwningEncounter->CrossesSafeArea(CoverStart, CoverEnd))
    {
        return false;
    }
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(StonebreakerContact), false, Enemy.Get());
    FHitResult Floor;
    return !GetWorld()->LineTraceTestByChannel(CoverStart, CoverEnd, GirlSaviorCombatChannels::Occluder, Query)
        && GetWorld()->LineTraceSingleByObjectType(Floor, FloorContact + FVector(0, 0, 12),
            FloorContact - FVector(0, 0, 13), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
        && Enemy->GetCharacterMovement()->IsWalkable(Floor);
}

void UGirlSaviorEnemyAttackComponent::ReleaseStonebreakerAttack(AGirlSaviorCharacter& Hero, double Now)
{
    RefreshStonebreakerShape(false);
    if (!CanSeeWarning())
    {
        CancelAttack();
        return;
    }

    const int64 AttackId = Cue.AttackId;
    const bool bWave = Cue.EliteAttack == EEliteAttack::StoneWave;
    Cue.Phase = EGirlSaviorEnemyAttackPhase::Active;
    Cue.PhaseStart = Now;
    Cue.PhaseEnd = bWave ? Now + Stonebreaker.WaveDuration : Now;
    const auto* HeroCapsule = Hero.GetCapsuleComponent();
    if (bWave)
    {
        PreviousWaveHeroCenter = HeroCapsule->GetComponentLocation();
        PreviousWaveSampleSeconds = Now;
        NextStoneWaveSeconds = Now + Stonebreaker.WaveCooldown;
        NextStonebreakerShapeRefreshSeconds = Now + ShapeRefreshIntervalSeconds;
        bWaveContactAttempted = false;
        UpdateStonebreakerWarning(Stonebreaker.WaveInnerRadius, Stonebreaker.WaveInnerRadius + Stonebreaker.WaveThickness);
        AdvanceStonebreakerWave(Hero, Now);
        return;
    }

    ShowShape(true);
    PublishCue();
    if (Cue.AttackId != AttackId)
    {
        return;
    }
    FVector HitPoint;
    if (CurrentStonebreakerShape.OverlapsCapsule(HeroCapsule->GetComponentLocation(), HeroCapsule->GetScaledCapsuleRadius(),
        [&](const FVector& Contact, const FVector& Center)
        {
            HitPoint = Contact;
            return CanStonebreakerContact(Hero, Contact, Center);
        }))
    {
        ApplyStonebreakerDamage(Hero, HitPoint);
    }
    if (Cue.AttackId == AttackId)
    {
        EnterRecovery(Now, true);
    }
}

void UGirlSaviorEnemyAttackComponent::AdvanceStonebreakerWave(AGirlSaviorCharacter& Hero, double Now)
{
    const int64 AttackId = Cue.AttackId;
    if (Now >= NextStonebreakerShapeRefreshSeconds)
    {
        RefreshStonebreakerShape(false);
        NextStonebreakerShapeRefreshSeconds = Now + ShapeRefreshIntervalSeconds;
    }
    const double SampleTime = FMath::Min(Now, Cue.PhaseEnd);
    const auto* HeroCapsule = Hero.GetCapsuleComponent();
    const FVector CurrentHeroCenter = HeroCapsule->GetComponentLocation();
    const FVector ContactEnd = SampleTime < Now
        ? FMath::Lerp(PreviousWaveHeroCenter, CurrentHeroCenter,
            (SampleTime - PreviousWaveSampleSeconds) / (Now - PreviousWaveSampleSeconds)) : CurrentHeroCenter;
    const float PreviousInner = GetStonebreakerCrestInnerRadiusCm(PreviousWaveSampleSeconds);
    const float CurrentInner = GetStonebreakerCrestInnerRadiusCm(SampleTime);
    FVector HitPoint;
    if (!bWaveContactAttempted && CurrentStonebreakerShape.SweepCrestAgainstCapsule(PreviousWaveHeroCenter, ContactEnd,
        HeroCapsule->GetScaledCapsuleRadius(), PreviousInner, CurrentInner, Stonebreaker.WaveThickness,
        [&](const FVector& Contact, const FVector& Center)
        {
            HitPoint = Contact;
            return CanStonebreakerContact(Hero, Contact, Center);
        }))
    {
        bWaveContactAttempted = true;
        ApplyStonebreakerDamage(Hero, HitPoint);
    }
    if (Cue.AttackId != AttackId)
    {
        return;
    }
    UpdateStonebreakerWarning(CurrentInner, CurrentInner + Stonebreaker.WaveThickness);
    if (Now >= Cue.PhaseEnd || Cue.EliteWarningLines.IsEmpty())
    {
        // Recovery time starts at release even while the crest still owns the slot.
        Recovery = FMath::Max(0.0, Cue.PhaseStart + Stonebreaker.WaveRecovery - Now);
        EnterRecovery(Now, true);
        return;
    }
    PreviousWaveHeroCenter = CurrentHeroCenter;
    PreviousWaveSampleSeconds = SampleTime;
    ShowShape(true);
    PublishCue();
}

float UGirlSaviorEnemyAttackComponent::GetStonebreakerCrestInnerRadiusCm(double GameTimeSeconds) const
{
    const double Fraction = FMath::Clamp((GameTimeSeconds - Cue.PhaseStart) / Stonebreaker.WaveDuration, 0.0, 1.0);
    return FMath::Lerp(Stonebreaker.WaveInnerRadius, Stonebreaker.WaveOuterRadius - Stonebreaker.WaveThickness, Fraction);
}

void UGirlSaviorEnemyAttackComponent::ApplyStonebreakerDamage(AGirlSaviorCharacter& Hero, const FVector& Contact)
{
    const bool bWave = Cue.EliteAttack == EEliteAttack::StoneWave;
    FGirlSaviorDamageSpec Spec;
    Spec.Delivery = bWave ? EGirlSaviorDamageDelivery::FloorHazard : EGirlSaviorDamageDelivery::DirectMelee;
    Spec.Physical = bWave ? Stonebreaker.WavePhysicalDamage : Stonebreaker.SlabPhysicalDamage;
    Spec.SourceFaction = EGirlSaviorFaction::Enemy;
    Spec.SourceId = bWave ? FName(TEXT("Enemy.Stonebreaker.StoneWave")) : FName(TEXT("Enemy.Stonebreaker.SlabStrike"));
    Spec.Cause = bWave ? NSLOCTEXT("GirlSaviorCombat", "StonebreakerWave", "Каменная волна Камнелома")
        : NSLOCTEXT("GirlSaviorCombat", "StonebreakerSlab", "Удар плитой Камнелома");
    Spec.Instigator = Enemy.Get();
    Spec.Causer = Enemy.Get();
    Spec.AttackId = Cue.AttackId;
    Spec.Origin = bWave ? Cue.FloorStart : Cue.Origin;
    Spec.Contact = Contact;
    Spec.ContactNormal = (Spec.Origin - Contact).GetSafeNormal();
    Spec.bHasContact = true;
    Hero.GetDamageReceiver()->ResolveDamage(Spec);
}
