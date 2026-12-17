#pragma once

#include "CoreMinimal.h"
#include "Chaos/ChaosEngineInterface.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorCombatFeedbackPresenter.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
class AGirlSaviorCombatHUD;
class AGirlSaviorCombatWarning;
class AGirlSaviorEnemyCharacter;
class AGirlSaviorTestProjectile;
class APlayerController;
class UAudioComponent;
class UGirlSaviorCombatOutcomeWidget;
class UGirlSaviorCombatVitalsWidget;
class UGirlSaviorExpeditionActiveUpgradesWidget;
class UGirlSaviorExpeditionUpgradeChoiceWidget;
class ULineBatchComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraComponent;
class UNiagaraSystem;
class UMeshComponent;
class USoundAttenuation;
class USoundBase;
class USoundConcurrency;
class UStaticMesh;
class UStaticMeshComponent;
enum class EGirlSaviorRunState : uint8;
struct FGirlSaviorDamageResult;
struct FGirlSaviorExperienceAward;
struct FGirlSaviorProjectileImpact;
struct FGirlSaviorWeaponShotCue;
struct FGirlSaviorSupportCue;
struct FBatchedLine;

UENUM(BlueprintType)
enum class EGirlSaviorFeedbackCue : uint8
{
    Muzzle, Geometry, HealthHit, BarrierSustain, BarrierBreak, EnemyDeath, HeroDefeat, Windup, Swing, ChargeStop, Ward, TurretShot,
    HeroLevelUp
};

UENUM(BlueprintType)
enum class EGirlSaviorSupportVisual : uint8
{
    StaticTrace, ChainLightning, MechanismOverdrive, RuneTurret, RuneTurretShot, TravelersBarrier,
    GuardianSeal, TravelersBarrierDepleted
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorCombatFeedbackPresenter : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorCombatFeedbackPresenter();

    void BindExpeditionCheckpointEnemy(AGirlSaviorEnemyCharacter& Enemy);
    void BindExpeditionCheckpointProjectile(AGirlSaviorTestProjectile& Projectile);

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat")
    TObjectPtr<AGirlSaviorCombatEncounter> Encounter;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    TSubclassOf<AGirlSaviorCombatWarning> WarningClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    TSubclassOf<UGirlSaviorCombatVitalsWidget> VitalsWidgetClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    TSubclassOf<UGirlSaviorCombatOutcomeWidget> OutcomeWidgetClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Expedition Upgrades")
    TSubclassOf<UGirlSaviorExpeditionUpgradeChoiceWidget> ExpeditionUpgradeChoiceWidgetClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Expedition Upgrades")
    TSubclassOf<UGirlSaviorExpeditionActiveUpgradesWidget> ExpeditionActiveUpgradesWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Visual")
    TObjectPtr<UMaterialInterface> DarkBodyMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Visual")
    TObjectPtr<UMaterialInterface> HeroLevelUpOverlay;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> HeroLevelUpSound;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundAttenuation> CueAttenuation;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> PistolShot;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundConcurrency> ShotConcurrency;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> GeometryImpact;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> GeometryStoneImpact;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> GeometryMetalImpact;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> GeometryWoodImpact;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> HealthHit;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> BarrierSustain;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> BarrierBreak;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> EnemyDeath;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> HeroDefeat;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> PursuerReady;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> ShooterReady;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> ChargerReady;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> PursuerSwing;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> ChargeStop;
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Audio")
    TObjectPtr<USoundBase> SafeWard;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Support")
    TMap<EGirlSaviorSupportVisual, TObjectPtr<UNiagaraSystem>> SupportSystems;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Support")
    TObjectPtr<USoundBase> RuneTurretShotSound;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Support|Ida")
    TObjectPtr<UStaticMesh> IdaPropBoxMesh;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Support|Ida")
    TObjectPtr<UStaticMesh> IdaPropCylinderMesh;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Support|Ida")
    TObjectPtr<UStaticMesh> IdaTurretRoundMesh;

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Support|Ida")
    TObjectPtr<UMaterialInterface> IdaPropAccentMaterial;

    // Weapon-local axes, in centimeters before held-mesh scaling.
    UPROPERTY(EditDefaultsOnly, Category = "Combat|Support|Ida")
    TMap<FName, FVector> IdaOverdriveWeaponOffsetsCm;

    UFUNCTION(BlueprintPure, Category = "Combat|Feedback")
    int32 GetCueCount(EGirlSaviorFeedbackCue Cue) const { return CueCounts.FindRef(Cue); }

    UFUNCTION(BlueprintPure, Category = "Combat|Feedback")
    int32 GetActiveWarningCount() const;

    int32 GetSupportVisualCount(EGirlSaviorSupportVisual Visual) const { return SupportVisualCounts.FindRef(Visual); }

    bool HasWarningClass() const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

private:
    friend class FGirlSaviorWeaponFeedbackTest;
    friend class FGirlSaviorHeroHurtPoseTest;
    friend class FGirlSaviorChargerPresenterDetachTest;
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FGirlSaviorSairaRecoveryPIEProbe;
    friend struct FGirlSaviorCuePIEProbe;
#endif

    struct FContactCue
    {
        TWeakObjectPtr<UObject> Identity;
        FIntVector Cell = FIntVector::ZeroValue;
        EPhysicalSurface Surface = SurfaceType_Default;
        EGirlSaviorFeedbackCue Kind = EGirlSaviorFeedbackCue::Geometry;

        bool operator==(const FContactCue& Other) const
        {
            return Identity.HasSameIndexAndSerialNumber(Other.Identity)
                && Cell == Other.Cell && Surface == Other.Surface && Kind == Other.Kind;
        }
    };
    struct FShotGroup
    {
        double ExpiresAt = 0.0;
        TArray<FContactCue, TInlineAllocator<15>> Contacts;
    };
    struct FStroke
    {
        FVector From;
        FVector To;
        FVector Drift;
        FLinearColor Color;
        float Width;
        double Start;
        double Lifetime;
        TWeakObjectPtr<AActor> Anchor;
        FVector AnchorStart;
    };
    struct FBodyPose
    {
        TWeakObjectPtr<UMeshComponent> Mesh;
        FTransform Rest;
        FTransform FallStart;
        FVector BrakeLean = FVector::ZeroVector;
        double DeathTime = -1.0;
        double HurtTime = -1.0;
        double SwingUntil = 0.0;
        int64 AttackId = 0;
        EGirlSaviorEnemyRole EnemyRole = EGirlSaviorEnemyRole::Pursuer;
        EGirlSaviorEnemyAttackPhase Phase = EGirlSaviorEnemyAttackPhase::Approach;
        EGirlSaviorEliteAttackKind EliteAttack = EGirlSaviorEliteAttackKind::None;
        bool bHero = false;
    };

    void HandleHeroChanged(AGirlSaviorCharacter* Pawn);
    void HandleRunState(EGirlSaviorRunState State);
    void HandleExperienceAward(const FGirlSaviorExperienceAward& Award);
    void UpdateLevelUpCue(double Now);
    void ClearLevelUpCue();
    void ConfigureHUD();
    void UnbindHero();
    void BindBody(AActor& Actor, UMeshComponent* Mesh, bool bIsHero, EGirlSaviorEnemyRole EnemyRole);
    void UnbindBody(AActor& Actor);
    void BindProjectile(AGirlSaviorTestProjectile& Projectile);
    void HandleProjectileEnd(AGirlSaviorTestProjectile* Projectile, EGirlSaviorProjectileCompletion Reason);
    void HandleDamage(AActor& Target, const FGirlSaviorDamageResult& Result);
    void HandleAttack(AGirlSaviorEnemyCharacter& Enemy, const FGirlSaviorAttackCue& Cue);
    void HandleCheckpointAttackProjection(AGirlSaviorEnemyCharacter& Enemy, const FGirlSaviorAttackCue& Cue);
    void UpdateAttackPresentation(AGirlSaviorEnemyCharacter& Enemy, const FGirlSaviorAttackCue& Cue, bool bCheckpointProjection);
    void HandleChargeStop(const FVector& Position, const FVector& Normal);
    void HandleShot(const FGirlSaviorWeaponShotCue& Cue);
    void HandleSupportCue(const FGirlSaviorSupportCue& Cue);
    void UpdateSupportVisuals(double Now);
    void AppendSupportReadability(double Now, TArray<FBatchedLine, TInlineAllocator<80>>& Lines) const;
    void ClearSupportVisuals();
    void ClearBarrierVisual();
    void SetSupportVisualsVisible(bool bVisible);
    bool UpdateIdaSupportProps(const TOptional<FVector>& TurretFloor, double Now);
    void ClearIdaSupportProps();
    void SetIdaSupportPropsVisible(bool bVisible);
    bool PlayRuneTurretPropShot(const FGirlSaviorSupportCue& Cue, double Now);
    void PlayIdaOverdriveShot(const FGirlSaviorWeaponShotCue& Cue, const FVector& WeaponMuzzle, double Now);
    bool CanPresentOverdrive() const;
    void UpdateIdaAccelerator(double Now);
    void UpdateTurretRounds(double Now);
    void AppendTurretRoundTrails(double Now, TArray<FBatchedLine, TInlineAllocator<80>>& Batch) const;
    void ClearIdaAccelerator();
    void ClearRuneTurretAssembly();
    void ClearTurretRounds();
    UStaticMeshComponent* SpawnIdaProp(UStaticMesh* Mesh, USceneComponent& Parent, const FVector& Scale,
        bool bUseAccentMaterial = false);
    UNiagaraComponent* SpawnSupportVisual(EGirlSaviorSupportVisual Visual, const FTransform& Transform);
    void QueueSupportBurst(EGirlSaviorSupportVisual Visual, const FTransform& Transform, double StartsAt, double Duration);
    void UpdateSupportAttachment(TWeakObjectPtr<UNiagaraComponent>& Component, EGirlSaviorSupportVisual Visual,
        const FTransform& Transform);
    void HandleWeaponChanged(int32 SlotIndex);
    void RegisterShotGroup(int64 ShotGroupId, float SafetyLifetime);
    void PruneShotGroups(double Now);
    bool ShouldPlayContact(int64 ShotGroupId, const FContactCue& Contact);
    void ClearWarnings();
    void DrawCosmetics(double Now);
    void UpdateBodies(double Now, float DeltaSeconds);
    void UpdateWeapon(double Now);
    UAudioComponent* PlayCue(EGirlSaviorFeedbackCue Cue, USoundBase* Sound, const FVector& Position, bool bForeground = false);
    void StopEliteWindup(int64 AttackId);
    void AddStroke(const FVector& From, const FVector& To, const FLinearColor& Color,
        float Width, float Lifetime, const FVector& Drift = FVector::ZeroVector, AActor* Anchor = nullptr);
    void AddBurst(const FVector& Center, const FVector& Normal, const FLinearColor& Color,
        float Radius, int32 Count, float Lifetime, AActor* Anchor = nullptr, bool bClipToCover = false);
    void AddBarrier(AActor& Target, bool bBroken, bool bFatal);
    FVector ClipMuzzle(const FVector& Origin, const FVector& Desired) const;

    UFUNCTION()
    void BindEnemy(AGirlSaviorEnemyCharacter* Enemy);
    UFUNCTION()
    void RemoveSlowSupportVisual(AGirlSaviorEnemyCharacter* Enemy);
    UFUNCTION()
    void HandleBodyEndPlay(AActor* Actor, EEndPlayReason::Type Reason);
    UFUNCTION()
    void HandleAttackEnd(int64 AttackId, EGirlSaviorAttackEndReason Reason);
    UFUNCTION()
    void HandleProjectileImpact(const FGirlSaviorProjectileImpact& Impact);

    UPROPERTY()
    TObjectPtr<ULineBatchComponent> Lines;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Weapon;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> IdaAcceleratorBody;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> IdaAcceleratorPiston;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> RuneTurretBase;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> RuneTurretHead;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> RuneTurretBarrel;

    struct FTurretRound
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector Muzzle;
        FVector Contact;
        double LaunchedAt;
        double ArrivesAt;
    };
    TArray<FTurretRound, TInlineAllocator<8>> TurretRounds;
    TWeakObjectPtr<AGirlSaviorCombatRoom> RuneTurretPropRoom;
    FVector RuneTurretAimDirection = FVector::ForwardVector;
    double LastTurretPropShotAt = -1.0;
    int64 LastOverdriveShotGroup = 0;
    double LastOverdrivePistonAt = -1.0;
    bool bIdaSupportPropsVisible = true;

    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<UMeshComponent> LevelUpBody;
    TWeakObjectPtr<UAudioComponent> LevelUpAudio;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ActiveLevelUpOverlay;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> PreviousBodyOverlay;
    double LevelUpStartedAt = 0.;
    TWeakObjectPtr<APlayerController> ListeningController;
    TWeakObjectPtr<AGirlSaviorCombatHUD> ConfiguredHUD;
    TMap<TWeakObjectPtr<AActor>, FBodyPose> BodyPoses;
    TMap<int64, TWeakObjectPtr<AGirlSaviorCombatWarning>> Warnings;
    TMap<int64, TWeakObjectPtr<UAudioComponent>> EliteWindups;
    TSet<TWeakObjectPtr<AGirlSaviorTestProjectile>> Projectiles;
    TArray<TWeakObjectPtr<UAudioComponent>> Sounds;
    TArray<FStroke> Strokes;
    struct FSupportBurst
    {
        EGirlSaviorSupportVisual Visual;
        FTransform Transform;
        double StartsAt;
        double EndsAt;
        TWeakObjectPtr<UNiagaraComponent> Component;
    };
    struct FSlowSupportVisual
    {
        TWeakObjectPtr<UNiagaraComponent> Component;
        double FadeEndsAt = 0.;
    };

    TMap<EGirlSaviorSupportVisual, int32> SupportVisualCounts;
    TSet<EGirlSaviorSupportVisual> MissingSupportSystems;
    TArray<FSupportBurst> SupportBursts;
    TMap<TWeakObjectPtr<AActor>, FSlowSupportVisual> SlowedSupportTargets;
    bool bSeededSlowSupportVisuals = false;
    TWeakObjectPtr<UNiagaraComponent> TurretVisual;
    TWeakObjectPtr<UNiagaraComponent> BarrierVisual;
    TWeakObjectPtr<UNiagaraComponent> SealVisual;
    bool bDepletedBarrierVisual = false;
    double LastOverdriveCue = -1.0;
    double BarrierRefilledAt = -1.0;
    double LastBarrierChangeAt = -1.0;
    TMap<EGirlSaviorFeedbackCue, int32> CueCounts;
    TMap<int64, FShotGroup> ShotGroups;
    double LastRecoil = -1.0;
    float KickDistance = 0.f;
    float KickRecoverSeconds = 1.f;
    bool bAttached = false;
};
