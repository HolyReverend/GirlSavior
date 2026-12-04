#pragma once

#include "CoreMinimal.h"
#include "Combat/GirlSaviorDamageTypes.h"
#include "TimerManager.h"
#include "UObject/Object.h"
#include "GirlSaviorSupportRun.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorEnemyCharacter;
class UGirlSaviorDamageReceiverComponent;
class UGirlSaviorFireComponent;
class UGirlSaviorSupportAbilityDefinition;
class UWorld;
class UGirlSaviorHeroineDefinition;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
struct FGirlSaviorResolvedSupportSlot;
struct FGirlSaviorExpeditionCheckpointSupportSlot;

enum class EGirlSaviorSupportCue : uint8
{
    SlowStarted, SlowEnded, LightningSegment,
    TurretStarted, TurretShot, TurretEnded,
    BarrierChanged, BarrierRefilled, SealStarted, SealEnded
};

enum class EGirlSaviorSlowEndReason : uint8 { Expired, Removed };

struct FGirlSaviorSupportCue
{
    EGirlSaviorSupportCue Kind;
    FVector Origin = FVector::ZeroVector;
    FVector Contact = FVector::ZeroVector;
    TWeakObjectPtr<AActor> Target;
    float Value = 0.0f;
    int32 SegmentIndex = 0;
    EGirlSaviorSlowEndReason SlowEndReason = EGirlSaviorSlowEndReason::Removed;
};

struct FGirlSaviorSupportAbilityState
{
    int32 SlotIndex = INDEX_NONE;
    const UGirlSaviorHeroineDefinition* Heroine = nullptr;
    const UGirlSaviorSupportAbilityDefinition* Active = nullptr;
    const UGirlSaviorSupportAbilityDefinition* Passive = nullptr;
    FName HeroineId;
    double CooldownSeconds = 0.0;
    double CooldownEndsAt = 0.0;
    double ActiveEndsAt = 0.0;
    double LastActivatedAt = -1.0;
    uint32 ActivationSequence = 0;
    bool bWaitsForDamage = false;
    TOptional<FVector> TurretOrigin;
    int32 ActiveRank = 0;
    int32 PassiveRank = 0;
};

enum class EGirlSaviorSupportActive : uint8 { Lightning, Turret, Seal };

struct FGirlSaviorSupportTargetQuery
{
    FVector Origin;
    double RangeCm = 0.0;
    float Physical = 0.0f;
    float Magical = 0.0f;
    TWeakObjectPtr<AActor> Source;
    TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>, TInlineAllocator<3>> Excluded;
};

struct FGirlSaviorSupportTarget
{
    TWeakObjectPtr<AGirlSaviorEnemyCharacter> Enemy;
    FVector Contact;
};

DECLARE_MULTICAST_DELEGATE(FGirlSaviorSupportChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FGirlSaviorSupportCueEvent, const FGirlSaviorSupportCue&);

UCLASS(Abstract, Transient)
class GIRLSAVIOR_API UGirlSaviorSupportEffectRuntime : public UObject
{
    GENERATED_BODY()

public:
    virtual bool Attach(AGirlSaviorCharacter& Hero, FText& OutError) { return true; }
    virtual void Detach() {}
    virtual void OnHeroWeaponDamage(AGirlSaviorEnemyCharacter& Enemy) {}
    virtual void ForgetEnemy(AGirlSaviorEnemyCharacter& Enemy) {}
    virtual void Advance(AGirlSaviorCombatEncounter& Encounter, double Now) {}
    int32 AbilityIndex = INDEX_NONE;
};

UCLASS(Transient)
class GIRLSAVIOR_API UGirlSaviorWeaponHitSlowRuntime : public UGirlSaviorSupportEffectRuntime
{
    GENERATED_BODY()

public:
    float SlowFraction = 0.f;
    float DurationSeconds = 0.f;
    virtual void Detach() override;
    virtual void OnHeroWeaponDamage(AGirlSaviorEnemyCharacter& Enemy) override;
    virtual void ForgetEnemy(AGirlSaviorEnemyCharacter& Enemy) override;

private:
    friend class UGirlSaviorSupportRun;

    void ApplySlow(AGirlSaviorEnemyCharacter& Enemy, float SpeedMultiplier, float DelaySeconds);
    void ClearEnemySlow(TWeakObjectPtr<AGirlSaviorEnemyCharacter> Enemy, EGirlSaviorSlowEndReason Reason);

    struct FAppliedSlow
    {
        FTimerHandle ExpiryTimer;
        float SpeedMultiplier = 1.f;
    };

    TMap<TWeakObjectPtr<AGirlSaviorEnemyCharacter>, FAppliedSlow> Slows;
    TWeakObjectPtr<UWorld> EffectWorld;
};

UCLASS(Transient)
class GIRLSAVIOR_API UGirlSaviorWeaponRateRuntime : public UGirlSaviorSupportEffectRuntime
{
    GENERATED_BODY()

public:
    float RateMultiplier = 1.f;
    virtual bool Attach(AGirlSaviorCharacter& Hero, FText& OutError) override;
    virtual void Detach() override;

private:
    TWeakObjectPtr<UGirlSaviorFireComponent> Fire;
};

UCLASS(Transient)
class GIRLSAVIOR_API UGirlSaviorRechargeBarrierRuntime : public UGirlSaviorSupportEffectRuntime
{
    GENERATED_BODY()

public:
    float HealthFraction = 0.f;
    float RechargeDelaySeconds = 0.f;
    virtual bool Attach(AGirlSaviorCharacter& Hero, FText& OutError) override;
    virtual void Detach() override;

private:
    friend class UGirlSaviorSupportRun;

    TOptional<double> GetOutstandingRechargeDeadline() const;
    bool InstallBarrier(AGirlSaviorCharacter& Hero, double Capacity, double Amount,
        TOptional<double> RechargeDelay, FText& OutError);

    UFUNCTION()
    void OnDamageResolved(const FGirlSaviorDamageResult& Result);
    void Recharge();

    TWeakObjectPtr<UGirlSaviorDamageReceiverComponent> Receiver;
    TWeakObjectPtr<UWorld> EffectWorld;
    FTimerHandle RechargeTimer;
    double SavedCapacity = 0.0;
    double SavedAmount = 0.0;
    double RechargeEndsAt = 0.0;
};

UCLASS(Transient)
class GIRLSAVIOR_API UGirlSaviorSupportRun : public UObject
{
    GENERATED_BODY()

public:
    bool Configure(TConstArrayView<const UGirlSaviorSupportAbilityDefinition*> Abilities, FText& OutError);
    bool Attach(AGirlSaviorCharacter& Hero, FText& OutError);
    bool ConfigureSlots(TConstArrayView<FGirlSaviorResolvedSupportSlot> Slots, FText& OutError);
    bool CaptureCheckpoint(TArray<FGirlSaviorExpeditionCheckpointSupportSlot>& OutSlots, double Now,
        TFunctionRef<FName(const AGirlSaviorEnemyCharacter&)> ResolveEnemyId) const;
    bool ApplyCheckpoint(AGirlSaviorCharacter& Hero, TConstArrayView<FGirlSaviorExpeditionCheckpointSupportSlot> Slots,
        double Now, TFunctionRef<AGirlSaviorEnemyCharacter*(FName)> ResolveEnemy,
        TFunctionRef<AGirlSaviorCombatRoom*(FName)> ResolveRoom, FText& OutError);
    void CloseDispatch();
    void Advance(AGirlSaviorCombatEncounter& Encounter, double Now);
    void SetSuspended(bool bSuspended);
    bool IsAttached() const { return bDispatchOpen; }
    TConstArrayView<FGirlSaviorSupportAbilityState> GetAbilities() const { return AbilityStates; }
    TOptional<double> GetBarrierRechargeEndsAt() const;
    void GetSlowedEnemies(TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>>& OutEnemies) const;
    FGirlSaviorSupportAbilityState& GetMutableAbility(int32 Index) { return AbilityStates[Index]; }
    FGirlSaviorSupportChanged OnChanged;
    FGirlSaviorSupportCueEvent OnCue;
    void Detach();
    void NotifyHeroWeaponDamage(AGirlSaviorEnemyCharacter& Enemy, const FGirlSaviorDamageResult& Result);
    void ForgetEnemy(AGirlSaviorEnemyCharacter& Enemy);
    bool IsDispatchOpen() const { return bDispatchOpen && !bSuspended; }

private:
    friend class UGirlSaviorSupportEffectDefinition;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FGirlSaviorOffensiveSupportTest;
    friend struct FGirlSaviorOffensiveSupportPIEProbe;
#endif

    UPROPERTY(Transient)
    TArray<TObjectPtr<UGirlSaviorSupportEffectRuntime>> Effects;
    UPROPERTY(Transient)
    TArray<TObjectPtr<const UGirlSaviorHeroineDefinition>> HeroineDefinitions;
    UPROPERTY(Transient)
    TArray<TObjectPtr<const UGirlSaviorSupportAbilityDefinition>> AbilityDefinitions;
    TArray<FGirlSaviorSupportAbilityState> AbilityStates;
    bool bDispatchOpen = false;
    bool bSuspended = false;
};
