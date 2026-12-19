#include "Enemies/GirlSaviorEnemyAttackComponent.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

bool UGirlSaviorEnemyAttackComponent::TryCaptureExpeditionCheckpoint(FGirlSaviorExpeditionCheckpointAttack& Out,
    bool bHoldsDangerousAttackSlot) const
{
    if (!OwningEncounter.IsValid() || !GetWorld())
    {
        return false;
    }

    const bool bActive = Cue.Phase == EGirlSaviorEnemyAttackPhase::Active;
    const bool bStoneWave = Cue.EliteAttack == EGirlSaviorEliteAttackKind::StoneWave;
    const bool bMovingThreat = Cue.Phase == EGirlSaviorEnemyAttackPhase::Preparation || bActive;
    if ((bActive && Role != EGirlSaviorEnemyRole::Charger && !bStoneWave)
        || (bMovingThreat && Cue.AttackId <= 0))
    {
        return false; // Instant attacks finish synchronously before a checkpoint boundary.
    }

    const double Now = bCheckpointHeld ? 0.0 : GetWorld()->GetTimeSeconds();
    const auto Remaining = [Now](double Deadline) { return FMath::Max(0.0, Deadline - Now); };
    Out = {};
    Out.Phase = Cue.Phase;
    Out.NextHeavyAdmissionSeconds = Remaining(NextHeavyAdmission);
    Out.NextStoneWaveSeconds = Remaining(NextStoneWaveSeconds);
    if (Cue.Phase == EGirlSaviorEnemyAttackPhase::Approach)
    {
        return true;
    }

    Out.AttackId = Cue.AttackId;
    Out.EliteAttack = Cue.EliteAttack;
    Out.PhaseAgeSeconds = FMath::Max(0.0, Now - Cue.PhaseStart);
    Out.PhaseRemainingSeconds = Remaining(Cue.PhaseEnd);
    Out.bHoldsDangerousAttackSlot = bHoldsDangerousAttackSlot;
    if (!bMovingThreat)
    {
        return true;
    }

    Out.Origin = Cue.Origin;
    Out.Direction = Cue.Direction;
    Out.FloorStart = Cue.FloorStart;
    Out.FloorEnd = Cue.FloorEnd;
    Out.FloorPolygon = Cue.FloorPolygon;
    Out.EliteWarningLines = Cue.EliteWarningLines;
    Out.bLocked = Cue.bLocked;
    Out.LockRemainingSeconds = Cue.bLocked ? 0.0 : Remaining(LockAt);
    if (Role == EGirlSaviorEnemyRole::Stonebreaker)
    {
        Out.NextShapeRefreshSeconds = Remaining(NextStonebreakerShapeRefreshSeconds);
        Out.LockedStonebreakerReachCm = LockedStonebreakerShape.CaptureWedgeReachCm();
        Out.CurrentStonebreakerReachCm = CurrentStonebreakerShape.CaptureWedgeReachCm();
        if (bActive && bStoneWave)
        {
            Out.CrestDistanceCm = GetStonebreakerCrestInnerRadiusCm(PreviousWaveSampleSeconds);
            Out.bContactApplied = bWaveContactAttempted;
        }
    }
    else if (UsesMeleeSwipe(Role))
    {
        Out.CurrentRangesCm = CurrentRanges;
        if (Cue.bLocked)
        {
            Out.LockedRangesCm = LockedRanges;
        }
    }
    else
    {
        Out.StraightRangeCm = StraightRange;
        Out.LockedStraightRangeCm = Cue.bLocked ? LockedStraightRange : 0.0;
        Out.ChargeDistanceCm = bActive ? ChargeRemaining : 0.0;
    }
    return true;
}

bool UGirlSaviorEnemyAttackComponent::TryApplyExpeditionCheckpointHeld(AGirlSaviorCombatEncounter& Encounter,
    const UGirlSaviorEnemyDefinition& Definition, ULineBatchComponent& WarningVisual,
    const FGirlSaviorExpeditionCheckpointAttack& Saved)
{
    const bool bActive = Saved.Phase == EGirlSaviorEnemyAttackPhase::Active;
    const bool bPreparation = Saved.Phase == EGirlSaviorEnemyAttackPhase::Preparation;
    const bool bStoneWave = Saved.EliteAttack == EGirlSaviorEliteAttackKind::StoneWave;
    if (OwningEncounter.IsValid() || !Encounter.GetHero() || !GetWorld()
        || (bActive && Definition.Role != EGirlSaviorEnemyRole::Charger && !bStoneWave))
    {
        return false;
    }
    if (bPreparation && UsesMeleeSwipe(Definition.Role)
        && (Saved.FloorPolygon.Num() != PursuerFanSegments + 2 || Saved.CurrentRangesCm.Num() != PursuerFanSegments + 1
            || (Saved.bLocked && Saved.LockedRangesCm.Num() != PursuerFanSegments + 1)))
    {
        return false;
    }

    BindEncounter(Encounter, Definition, WarningVisual);
    if (Role == EGirlSaviorEnemyRole::Stonebreaker && (bPreparation || bActive)
        && !TryRestoreStonebreakerShapes(Saved))
    {
        RemoveTickPrerequisiteActor(&Encounter);
        OwningEncounter.Reset();
        return false;
    }

    Cue.AttackId = Saved.AttackId;
    Cue.Phase = Saved.Phase;
    Cue.EliteAttack = Saved.EliteAttack;
    Cue.Origin = Saved.Origin;
    Cue.Direction = Saved.Direction;
    Cue.FloorStart = Saved.FloorStart;
    Cue.FloorEnd = Saved.FloorEnd;
    Cue.FloorPolygon = Saved.FloorPolygon;
    Cue.EliteWarningLines = Saved.EliteWarningLines;
    Cue.HalfWidth = Role == EGirlSaviorEnemyRole::Charger
        ? Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.f;
    Cue.bLocked = Saved.bLocked;
    Cue.PhaseStart = -Saved.PhaseAgeSeconds;
    Cue.PhaseEnd = Saved.PhaseRemainingSeconds;
    LockAt = Saved.LockRemainingSeconds;
    NextHeavyAdmission = Saved.NextHeavyAdmissionSeconds;
    NextStoneWaveSeconds = Saved.NextStoneWaveSeconds;
    NextStonebreakerShapeRefreshSeconds = Saved.NextShapeRefreshSeconds;
    CurrentRanges = Saved.CurrentRangesCm;
    LockedRanges = Saved.LockedRangesCm;
    StraightRange = Saved.StraightRangeCm;
    LockedStraightRange = Saved.LockedStraightRangeCm;
    ChargeRemaining = Saved.ChargeDistanceCm;
    bWaveContactAttempted = Saved.bContactApplied;
    if (bActive && bStoneWave)
    {
        const double LastCrestCm = Stonebreaker.WaveOuterRadius - Stonebreaker.WaveThickness;
        const double SampleProgress = FMath::Clamp((Saved.CrestDistanceCm - Stonebreaker.WaveInnerRadius)
            / (LastCrestCm - Stonebreaker.WaveInnerRadius), 0.0, 1.0);
        PreviousWaveSampleSeconds = Cue.PhaseStart + SampleProgress * Stonebreaker.WaveDuration;
    }
    bSuspendedWalking = bActive && Role == EGirlSaviorEnemyRole::Charger;
    if (bSuspendedWalking)
    {
        Enemy->GetCharacterMovement()->DisableMovement();
    }
    bCheckpointHeld = true;
    return true;
}

void UGirlSaviorEnemyAttackComponent::ProjectExpeditionCheckpointWarning()
{
    if (AGirlSaviorEnemyCharacter* Body = Enemy.Get(); Body && Cue.Phase != EGirlSaviorEnemyAttackPhase::Approach)
    {
        if (Cue.Phase != EGirlSaviorEnemyAttackPhase::Recovery)
        {
            ShowShape(Cue.Phase == EGirlSaviorEnemyAttackPhase::Active
                && Cue.EliteAttack == EGirlSaviorEliteAttackKind::StoneWave);
        }
        FGirlSaviorAttackCue Projection = Cue;
        if (bCheckpointHeld)
        {
            const double Now = GetWorld()->GetTimeSeconds();
            Projection.PhaseStart += Now;
            Projection.PhaseEnd += Now;
        }
        OnCheckpointAttackProjection.Broadcast(*Body, Projection);
    }
}

void UGirlSaviorEnemyAttackComponent::ReleaseExpeditionCheckpointAttack()
{
    if (!bCheckpointHeld || !GetWorld() || !OwningEncounter.IsValid())
    {
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    Cue.PhaseStart += Now;
    Cue.PhaseEnd += Now;
    LockAt += Now;
    NextHeavyAdmission += Now;
    NextStoneWaveSeconds += Now;
    NextStonebreakerShapeRefreshSeconds += Now;
    if (Cue.Phase == EGirlSaviorEnemyAttackPhase::Active && Cue.EliteAttack == EGirlSaviorEliteAttackKind::StoneWave)
    {
        // Continue the crest without sweeping the hero's travel to the arrival marker.
        PreviousWaveSampleSeconds += Now;
        PreviousWaveHeroCenter = OwningEncounter->GetHero()->GetCapsuleComponent()->GetComponentLocation();
    }
    bCheckpointHeld = false;
    ProjectExpeditionCheckpointWarning();
    SetComponentTickEnabled(Role != EGirlSaviorEnemyRole::RiftWeaver);
}

void UGirlSaviorEnemyAttackComponent::BindExpeditionCheckpointProjectileCompletion(AGirlSaviorTestProjectile& Projectile)
{
    Projectile.OnCompleted.AddUObject(this, &ThisClass::OnProjectileCompleted);
}
