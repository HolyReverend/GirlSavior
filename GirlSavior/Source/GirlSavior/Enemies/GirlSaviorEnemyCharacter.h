#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GirlSaviorEnemyCharacter.generated.h"

class AGirlSaviorCombatEncounter;
class ATriggerBox;
class UGirlSaviorDamageReceiverComponent;
class UGirlSaviorEnemyAttackComponent;
class UGirlSaviorEnemyDefinition;
class UBoxComponent;
class ULineBatchComponent;
class UStaticMeshComponent;
struct FGirlSaviorDamageResult;
struct FGirlSaviorExpeditionCheckpointEnemy;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorEnemyCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    explicit AGirlSaviorEnemyCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat")
    TObjectPtr<AGirlSaviorCombatEncounter> Encounter;

    // Placed fixtures share this volume with the hero before they can engage.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat")
    TObjectPtr<ATriggerBox> FixtureRoomBounds;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    TObjectPtr<UGirlSaviorEnemyDefinition> Definition;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Visual")
    TObjectPtr<UStaticMeshComponent> BodyVisual;

    // World-space offsets from the authored home, in priority order for equal distances.
    UPROPERTY(EditAnywhere, Category = "Combat")
    TArray<FVector> RiftExitOffsets;

    bool IsRiftWeaver() const;
    bool IsSummoner() const;
    bool IsSummoning() const { return SummonStartedAt.IsSet(); }
    float GetSummonProgress() const;
    bool IsSummonRecovering() const;
    bool IsShieldRaised() const;
    bool TryBlockDirectPhysicalShot(const FVector& DirectionTowardSource,
        const class AGirlSaviorTestProjectile* Projectile = nullptr);
    bool InitializeForEncounter(AGirlSaviorCombatEncounter& InEncounter);
    void ActivateForEncounter();
    void StopForEncounter();
    bool TryCaptureExpeditionCheckpointState(FGirlSaviorExpeditionCheckpointEnemy& Out,
        bool bHoldsDangerousAttackSlot) const;
    bool TryApplyExpeditionCheckpointStateHeld(const FGirlSaviorExpeditionCheckpointEnemy& Saved);
    void ReleaseExpeditionCheckpointState();
    bool IsInFixtureRoom(const FVector& Location) const;
    const UBoxComponent* GetStonebreakerArenaAtAuthoredHome() const;
    bool IsStonebreakerCapsuleInArena(const FVector& CapsuleCenter) const;
    const FTransform& GetStonebreakerHomeTransform() const { return StonebreakerHomeTransform; }
    void SetSupportWalkSpeedMultiplier(float Multiplier);
    void ClearSupportWalkSpeedMultiplier();

    UFUNCTION(BlueprintPure, Category = "Combat")
    UGirlSaviorDamageReceiverComponent* GetDamageReceiver() const { return DamageReceiver; }

    UFUNCTION(BlueprintPure, Category = "Combat")
    UGirlSaviorEnemyAttackComponent* GetAttackComponent() const { return Attack; }

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class AGirlSaviorCombatEncounter;
    friend class AGirlSaviorEnemyAIController;
    friend class FRiftWeaver78Probe;
    void RefreshRiftWeaverVisuals();
    void ClearSeam();
    void CancelRiftActions();
    bool UpdateRiftActions(class AGirlSaviorCharacter& Hero, double Now);
    bool ClipSeam();
    bool CanUseRiftExit(const FVector& Center) const;
    bool HasRiftSight(const FVector& Target) const;
    bool bSeamWarning = false, bSeamActive = false, bRiftStepping = false;
    FVector SeamCenter = FVector::ZeroVector, SeamAxis = FVector::ForwardVector, RiftExit = FVector::ZeroVector;
    FVector SeamOrigin = FVector::ZeroVector, LastSeamFeet = FVector::ZeroVector;
    FVector RiftContactPoint = FVector::ZeroVector;
    float RiftContactTime = -10.f;
    float SeamHalfLength = 0, RiftPhaseRemaining = 0, SeamRemaining = 0, RiftRecoveryRemaining = 0;
    double NextRiftStepAt = 0, NextSeamAt = 0, RiftPhaseEnd = 0, SeamEnd = 0, RiftRecoveryEnd = 0;
    int64 SeamAttackId = 0;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> RiftVisuals;

    static constexpr double RitualSeconds = 1.2;
    TOptional<double> SummonStartedAt;
    double NextSummonAt = 0;
    double RecoverUntil = 0;
    void BeginSummon(double Now);
    void FinishSummon(bool bArrived);

    UPROPERTY(Transient)
    TObjectPtr<class UGirlSaviorSummonerVisualComponent> SummonerVisual;

    FSoftObjectPath GetExpeditionCheckpointDefinitionPath() const;
    bool TryCaptureStonebreakerArena();
    void HandleDeath(const FGirlSaviorDamageResult& Result);

    UPROPERTY(VisibleAnywhere, Category = "Combat")
    TObjectPtr<UGirlSaviorDamageReceiverComponent> DamageReceiver;

    UPROPERTY(VisibleAnywhere, Category = "Combat")
    TObjectPtr<UGirlSaviorEnemyAttackComponent> Attack;

    UPROPERTY()
    TObjectPtr<ULineBatchComponent> AttackVisual;

    FTransform StonebreakerHomeTransform = FTransform::Identity;
    FTransform StonebreakerArenaTransform = FTransform::Identity;
    FVector StonebreakerArenaExtent = FVector::ZeroVector;
    bool bEncounterInitialized = false;
    bool bExpeditionCheckpointHeld = false;
    UPROPERTY(Transient)
    TObjectPtr<class UGirlSaviorShieldbearerVisualComponent> ShieldVisual;

    TMap<int64, double> BlockCueExpiryByShotGroup;
    bool bRetired = false;
};
