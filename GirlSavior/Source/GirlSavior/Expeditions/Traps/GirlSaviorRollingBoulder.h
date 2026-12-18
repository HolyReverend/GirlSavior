#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "GirlSaviorRollingBoulder.generated.h"

class ACharacter;
class AGirlSaviorCharacter;
class AGirlSaviorCombatEncounter;
class AGirlSaviorExpeditionRoute;
class AGirlSaviorLootCache;

UCLASS(NotBlueprintable)
class GIRLSAVIOR_API AGirlSaviorRollingBoulder : public AActor
{
    GENERATED_BODY()
public:
    AGirlSaviorRollingBoulder();
    static bool HasEarnedMovingReward(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    static bool IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    bool TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, int32 Seed);
    void BindEncounter(AGirlSaviorExpeditionRoute& Route);
    bool TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    FGirlSaviorRuntimeCheckpointSideContent Capture() const { return State; }
    FName GetRoomId() const { return State.RoomId; }
    FName GetTriggerId() const { return TriggerId; }
    bool IsAttackInProgress() const { return State.Phase == EGirlSaviorRuntimeCheckpointSideContentPhase::Active; }
    bool TryReserveAttack();
    int32 GetTrialStage() const { return Stage; }
    bool IsTrialComplete() const { return Stage == 3; }
    bool IsTrialRewardAvailable() const { return IsTrialComplete() && !State.bRewardClaimed; }
    bool TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const;
    void BindReward(AGirlSaviorLootCache& Cache, AGirlSaviorExpeditionRoute& Route);
    FTransform GetRewardChestTransform() const;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FBoulderTrialTest;
    void UpdatePressurePlate();
    double ClockRate() const;
    void AdvanceTrial(FVector Feet, double Before, double After, bool bDashing);
    TMap<TWeakObjectPtr<ACharacter>, FVector> PreviousPositions;
    FName TriggerId;
    bool bUsedDash = false;
    struct FBoulderKnockback
    {
        TWeakObjectPtr<ACharacter> Target;
        FVector Direction;
        float Elapsed = 0.f;
    };
    TArray<FBoulderKnockback> Knockbacks;
    void AdvanceKnockbacks(float DeltaSeconds);
    void RefreshReward();
    void Present();
    void ReleaseAttack();
    bool IsAttackBlocked() const;
    void SweepContacts(float FromX, float ToX);
    enum class ECue : uint8 { Click, Locked, Lift, Roll, Impact, Shield, Stop, Cross, Finish };
    void PlayContact(FVector WorldPoint, bool bProtected);
    void PlayCue(FVector LocalPoint, ECue Cue, float DurationOverride = 0);
    void StopAudio();
    UPROPERTY()
    TObjectPtr<class UGirlSaviorBoulderVisuals> Visuals;
    UPROPERTY()
    FGirlSaviorRuntimeCheckpointSideContent State;
    TWeakObjectPtr<AGirlSaviorCombatEncounter> CombatEncounter;
    TWeakObjectPtr<AGirlSaviorLootCache> Reward;
    TWeakObjectPtr<AGirlSaviorExpeditionRoute> BoundRoute;
    TArray<TWeakObjectPtr<UAudioComponent>> Cues;
    TWeakObjectPtr<UAudioComponent> MovementAudio;
    int64 AttackId = 0;
    int32 CrossingSide = 0;
    int32 Stage = 0;
    TOptional<FVector> PreviousFeet;
};
