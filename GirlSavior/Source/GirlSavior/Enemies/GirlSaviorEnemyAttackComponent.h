#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Enemies/GirlSaviorStonebreakerAttacks.h"
#include "GirlSaviorEnemyAttackComponent.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorCombatEncounter;
class AGirlSaviorEnemyCharacter;
class AGirlSaviorTestProjectile;
class ULineBatchComponent;
struct FGirlSaviorExpeditionCheckpointAttack;
enum class EGirlSaviorProjectileCompletion : uint8;

UENUM(BlueprintType)
enum class EGirlSaviorEnemyAttackPhase : uint8
{
    Approach,
    Preparation,
    Active,
    Recovery
};

UENUM(BlueprintType)
enum class EGirlSaviorAttackEndReason : uint8
{
    Completed,
    Cancelled
};

UENUM(BlueprintType)
enum class EGirlSaviorEliteAttackKind : uint8
{
    None,
    SlabStrike,
    StoneWave
};

USTRUCT(BlueprintType)
struct FGirlSaviorAttackCue
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    int64 AttackId = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    EGirlSaviorEnemyRole Role = EGirlSaviorEnemyRole::Pursuer;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    EGirlSaviorEliteAttackKind EliteAttack = EGirlSaviorEliteAttackKind::None;

    // Consecutive pairs are the segments of the current clipped elite warning.
    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    TArray<FVector> EliteWarningLines;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    EGirlSaviorEnemyAttackPhase Phase = EGirlSaviorEnemyAttackPhase::Approach;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    double PhaseStart = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    double PhaseEnd = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    bool bLocked = false;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    FVector Origin = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    FVector Direction = FVector::ForwardVector;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    TArray<FVector> FloorPolygon;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    FVector FloorStart = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    FVector FloorEnd = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Attack")
    float HalfWidth = 0.f;

    bool DoesFloorPolygonOverlapDisc(const FVector& Center, float Radius) const;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGirlSaviorAttackCueEvent, const FGirlSaviorAttackCue&, Cue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGirlSaviorAttackEndEvent, int64, AttackId,
    EGirlSaviorAttackEndReason, Reason);
DECLARE_MULTICAST_DELEGATE_TwoParams(FGirlSaviorNativeAttackCue, AGirlSaviorEnemyCharacter&, const FGirlSaviorAttackCue&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FGirlSaviorChargeBlockedCue, const FVector&, const FVector&);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class GIRLSAVIOR_API UGirlSaviorEnemyAttackComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UGirlSaviorEnemyAttackComponent();

    void ActivateForEncounter(AGirlSaviorCombatEncounter& Encounter, const UGirlSaviorEnemyDefinition& Definition,
        ULineBatchComponent& WarningVisual);
    void StopForEncounter();
    void CancelForTargetChange();
    bool ShouldHoldPosition(const AGirlSaviorCharacter& Hero) const;
    bool CanThreatenFrom(const FVector& Start, const AGirlSaviorCharacter& Hero) const;
    bool TryCaptureExpeditionCheckpoint(FGirlSaviorExpeditionCheckpointAttack& Out, bool bHoldsDangerousAttackSlot) const;
    bool TryApplyExpeditionCheckpointHeld(AGirlSaviorCombatEncounter& Encounter, const UGirlSaviorEnemyDefinition& Definition,
        ULineBatchComponent& WarningVisual, const FGirlSaviorExpeditionCheckpointAttack& Saved);
    void ProjectExpeditionCheckpointWarning();
    void ReleaseExpeditionCheckpointAttack();
    void BindExpeditionCheckpointProjectileCompletion(AGirlSaviorTestProjectile& Projectile);

    UFUNCTION(BlueprintPure, Category = "Combat|Attack")
    EGirlSaviorEnemyAttackPhase GetAttackPhase() const { return Cue.Phase; }

    UFUNCTION(BlueprintPure, Category = "Combat|Attack")
    FGirlSaviorAttackCue GetAttackCue() const { return Cue; }

    UPROPERTY(BlueprintAssignable, Category = "Combat|Attack")
    FGirlSaviorAttackCueEvent OnAttackCue;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Attack")
    FGirlSaviorAttackEndEvent OnAttackEnded;

    FGirlSaviorNativeAttackCue OnNativeAttackCue;
    FGirlSaviorNativeAttackCue OnCheckpointAttackProjection;
    FGirlSaviorChargeBlockedCue OnChargeBlocked;

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
    // The initial streamed checkpoint needs identity and tuning before combat is allowed to tick.
    void PrepareHeldEncounter(AGirlSaviorCombatEncounter& Encounter, const UGirlSaviorEnemyDefinition& Definition,
        ULineBatchComponent& VisualComponent) { BindEncounter(Encounter, Definition, VisualComponent); }

private:
    static constexpr int32 PursuerFanSegments = 16;

#if WITH_DEV_AUTOMATION_TESTS
    friend class FGirlSaviorExpeditionCampfireProtectionTest;
    friend class FGirlSaviorOffensiveSupportAttackTest;
#endif

    void BindEncounter(AGirlSaviorCombatEncounter& Encounter, const UGirlSaviorEnemyDefinition& Definition,
        ULineBatchComponent& WarningVisual);
    bool TryStartAttack(AGirlSaviorCharacter& Hero, double Now);
    void UpdatePreparation(AGirlSaviorCharacter& Hero, double Now);
    void CommitAttack(AGirlSaviorCharacter& Hero, double Now);
    void LaunchShooter(double Now);
    void AdvanceCharge(AGirlSaviorCharacter& Hero, double Now, float DeltaSeconds);
    void FinishCharge(const FHitResult* Hit, double Now);
    void OnProjectileCompleted(AGirlSaviorTestProjectile* Projectile, EGirlSaviorProjectileCompletion Reason);
    void EnterRecovery(double Now, bool bFinishCue);
    void CancelAttack();
    void NotifyAttackEnded(EGirlSaviorAttackEndReason Reason);
    void RestoreWalking();
    FVector DirectionTo(const AGirlSaviorCharacter& Hero) const;
    void UpdateUnlockedShape(const AGirlSaviorCharacter& Hero);
    void UpdateShape(bool bLimitToLockedRange);
    void BuildFloorPolygon(TConstArrayView<float> MaximumRanges, TArray<float>& OutRanges);
    bool CanSeeWarning() const;
    FVector FloorPoint(const FVector& BodyPoint) const;
    double MeasureStraightRange(const FVector& Start, const FVector& Direction, double MaxRange) const;
    bool HasChargeSupport(const FVector& Position) const;
    bool CanContact(const AGirlSaviorCharacter& Hero) const;
    void ShowShape(bool bSwing) const;
    void PublishCue();
    bool CanStonebreakerThreatenFrom(const FVector& Start, const AGirlSaviorCharacter& Hero) const;
    bool PrepareStonebreakerAttack(const AGirlSaviorCharacter& Hero, double Now);
    void RefreshStonebreakerShape(bool bLockShape);
    void UpdateStonebreakerWarning(float InnerRadiusCm, float OuterRadiusCm);
    void ReleaseStonebreakerAttack(AGirlSaviorCharacter& Hero, double Now);
    void AdvanceStonebreakerWave(AGirlSaviorCharacter& Hero, double Now);
    float GetStonebreakerCrestInnerRadiusCm(double GameTimeSeconds) const;
    bool TryRestoreStonebreakerShapes(const FGirlSaviorExpeditionCheckpointAttack& Saved);
    float TraceStonebreakerReach(const FVector& BodyStart, const FVector& FloorStart, const FVector& Direction,
        float LimitCm) const;
    bool CanStonebreakerContact(const AGirlSaviorCharacter& Hero, const FVector& FloorContact,
        const FVector& CapsuleCenter) const;
    void ApplyStonebreakerDamage(AGirlSaviorCharacter& Hero, const FVector& Contact);

    TWeakObjectPtr<AGirlSaviorEnemyCharacter> Enemy;
    TWeakObjectPtr<AGirlSaviorCombatEncounter> OwningEncounter;
    TWeakObjectPtr<ULineBatchComponent> Visual;
    FGirlSaviorPursuerTuning Pursuer;
    UPROPERTY()
    FGirlSaviorShooterTuning Shooter;
    FGirlSaviorChargerTuning Charger;
    FGirlSaviorStonebreakerTuning Stonebreaker;
    GirlSavior::Stonebreaker::FClippedFan LockedStonebreakerShape;
    GirlSavior::Stonebreaker::FClippedFan CurrentStonebreakerShape;
    FVector PreviousWaveHeroCenter = FVector::ZeroVector;
    double PreviousWaveSampleSeconds = 0.0;
    double NextStoneWaveSeconds = 0.0;
    double NextStonebreakerShapeRefreshSeconds = 0.0;
    bool bWaveContactAttempted = false;
    EGirlSaviorEnemyRole Role = EGirlSaviorEnemyRole::Pursuer;
    FGirlSaviorAttackCue Cue;
    TArray<float> CurrentRanges;
    TArray<float> LockedRanges;
    double LockAt = 0.0;
    double NextHeavyAdmission = 0.0;
    double Preparation = 0.0;
    double LockedTail = 0.0;
    double Recovery = 0.0;
    double StraightRange = 0.0;
    double LockedStraightRange = 0.0;
    double ChargeRemaining = 0.0;
    double SwingClearAt = 0.0;
    bool bSuspendedWalking = false;
    bool bCheckpointHeld = false;
};
