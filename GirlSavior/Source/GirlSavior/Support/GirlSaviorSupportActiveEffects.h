#pragma once
#include "Support/GirlSaviorSupportEffectDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "GirlSaviorSupportActiveEffects.generated.h"

UCLASS(Transient)
class UGirlSaviorActiveSupportRuntime : public UGirlSaviorSupportEffectRuntime
{
    GENERATED_BODY()
public:
    EGirlSaviorSupportActive Kind = EGirlSaviorSupportActive::Lightning;
    float RangeCm = 0.f;
    float SecondaryRangeCm = 0.f;
    float Amount = 0.f;
    float Interval = 0.f;
    int32 Count = 0;
    float Cooldown = 0.f;
    float Threshold = 0.f;
    virtual bool Attach(AGirlSaviorCharacter& Hero, FText& OutError) override;
    virtual void Detach() override;
    virtual void Advance(AGirlSaviorCombatEncounter& Encounter, double Now) override;

private:
    friend class UGirlSaviorSupportRun;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FGirlSaviorOffensiveSupportTest;
    friend struct FGirlSaviorOffensiveSupportPIEProbe;
    bool bTestLatestTurretCheckOnly = false;
#endif

    UFUNCTION()
    void OnHeroDamage(const FGirlSaviorDamageResult& Result);
    void Activate(double Now, double Duration = 0.0);
    void StopTurret();
    bool Strike(AGirlSaviorCombatEncounter& Encounter, FGirlSaviorSupportTargetQuery& Query, int32 SegmentIndex);
    TWeakObjectPtr<AGirlSaviorCharacter> BoundHero;
    TWeakObjectPtr<AGirlSaviorCombatRoom> TurretRoom;
    FVector TurretFloor = FVector::ZeroVector;
    int32 NextShot = 0;
    double SealDamageMultiplier = 1.0;
    bool bSealArmed = false;
};

UCLASS(meta=(DisplayName="ChainLightning"))
class GIRLSAVIOR_API UGirlSaviorChainLightningEffectDefinition : public UGirlSaviorSupportEffectDefinition
{
    GENERATED_BODY()
public:
    virtual bool IsActiveEffect() const override { return true; }

    // Дальность до первой цели в сантиметрах.
    UPROPERTY(EditAnywhere, Category="Support")
    float RangeCm = 800.f;

    // Дальность между целями в сантиметрах.
    UPROPERTY(EditAnywhere, Category="Support")
    float JumpRangeCm = 300.f;

    // Магический урон первой цели. Прыжки наносят половину.
    UPROPERTY(EditAnywhere, Category="Support")
    float Damage = 12.f;

    float ResolveOpeningDamage(int32 Rank) const;

    // Максимум дополнительных целей.
    UPROPERTY(EditAnywhere, Category="Support")
    int32 ExtraJumps = 2;

    // Время до следующего разряда в игровых секундах.
    UPROPERTY(EditAnywhere, Category="Support")
    float CooldownSeconds = 8.f;

    virtual bool Validate(FText& OutError) const override;
    virtual FName GetEffectKey() const override;
    virtual FText BuildDetailsText(int32 Rank = 0) const override;
protected:
    virtual UGirlSaviorSupportEffectRuntime* CreateValidatedRuntime(UGirlSaviorSupportRun& Run, int32 Rank) const override;
};

UCLASS(meta=(DisplayName="RuneTurret"))
class GIRLSAVIOR_API UGirlSaviorRuneTurretEffectDefinition : public UGirlSaviorSupportEffectDefinition
{
    GENERATED_BODY()
public:
    virtual bool IsActiveEffect() const override { return true; }

    // Дальность появления турели и её выстрелов в сантиметрах.
    UPROPERTY(EditAnywhere, Category="Support")
    float RangeCm = 800.f;

    // Физический урон каждого выстрела.
    UPROPERTY(EditAnywhere, Category="Support")
    float Damage = 6.f;

    // Время между попытками выстрела в игровых секундах.
    UPROPERTY(EditAnywhere, Category="Support")
    float ShotIntervalSeconds = 1.f;

    // Количество попыток выстрела за установку.
    UPROPERTY(EditAnywhere, Category="Support")
    int32 ShotCount = 4;

    // Перезарядка с момента установки в игровых секундах.
    UPROPERTY(EditAnywhere, Category="Support")
    float CooldownSeconds = 12.f;

    virtual bool Validate(FText& OutError) const override;
    virtual FName GetEffectKey() const override;
    virtual FText BuildDetailsText(int32 Rank = 0) const override;
protected:
    virtual UGirlSaviorSupportEffectRuntime* CreateValidatedRuntime(UGirlSaviorSupportRun& Run, int32 Rank) const override;
};

UCLASS(meta=(DisplayName="GuardianSeal"))
class GIRLSAVIOR_API UGirlSaviorGuardianSealEffectDefinition : public UGirlSaviorSupportEffectDefinition
{
    GENERATED_BODY()
public:
    virtual bool IsActiveEffect() const override { return true; }

    // Доля оставшегося здоровья, при которой срабатывает печать.
    UPROPERTY(EditAnywhere, Category="Support")
    float HealthThreshold = 0.60f;

    // Доля входящего урона при действующей печати.
    UPROPERTY(EditAnywhere, Category="Support")
    float DamageMultiplier = 0.75f;

    // Длительность печати в игровых секундах.
    UPROPERTY(EditAnywhere, Category="Support")
    float DurationSeconds = 2.f;

    // Перезарядка с момента срабатывания в игровых секундах.
    UPROPERTY(EditAnywhere, Category="Support")
    float CooldownSeconds = 14.f;

    virtual bool Validate(FText& OutError) const override;
    virtual FName GetEffectKey() const override;
    virtual FText BuildDetailsText(int32 Rank = 0) const override;
protected:
    virtual UGirlSaviorSupportEffectRuntime* CreateValidatedRuntime(UGirlSaviorSupportRun& Run, int32 Rank) const override;
};
