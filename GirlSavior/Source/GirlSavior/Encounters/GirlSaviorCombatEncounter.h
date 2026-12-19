#pragma once

#include "CoreMinimal.h"
#include "Combat/GirlSaviorDamageTypes.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorWavePolicy.h"
#include "Progression/GirlSaviorExpeditionSettlementTypes.h"
#include "Progression/GirlSaviorRunExperience.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionTypeProfile.h"
#include "GameFramework/Actor.h"
#include "SceneView.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "GirlSaviorCombatEncounter.generated.h"

class AGirlSaviorCharacter;
class FGirlSaviorExpeditionLayoutMaterializer;
class AGirlSaviorCombatTarget;
class AGirlSaviorCombatDoor;
class AGirlSaviorCombatHUD;
class AGirlSaviorCombatRoom;
class AGirlSaviorEnemyCharacter;
class AGirlSaviorExpeditionRoute;
class AGirlSaviorExpeditionInteractionPoint;
class AGirlSaviorLootCache;
class AGirlSaviorPlayerController;
class AGirlSaviorSafeArea;
class AGirlSaviorTestProjectile;
class UBoxComponent;
class UDataTable;
class UGirlSaviorDamageReceiverComponent;
class UGirlSaviorExpeditionLootComponent;
class UGirlSaviorExpeditionUpgradeRun;
class UGirlSaviorExpeditionSessionSubsystem;
class UGirlSaviorFireComponent;
class UGirlSaviorSupportRun;
class UMeshComponent;
class UPointLightComponent;
enum class EGirlSaviorExpeditionInteractionKind : uint8;
struct FGirlSaviorWeaponShotCue;
struct FGirlSaviorRescueObjectiveReceipt;
struct FGirlSaviorExpeditionCheckpoint;
struct FGirlSaviorRunLootInit;
enum class EGirlSaviorExpeditionCheckpointTrigger : uint8;
enum class EGirlSaviorExpeditionLayoutReadiness : uint8;
enum class EGirlSaviorCampaignCommitResult : uint8;
struct FGirlSaviorWaveEntrance;
struct FGirlSaviorExpeditionUpgradeCardDefinition;
struct FGirlSaviorUpgradeBuildSnapshot;
struct FGirlSaviorUpgradeSourceKey;

UENUM(BlueprintType)
enum class EGirlSaviorRunState : uint8
{
    Waiting,
    Active,
    Succeeded,
    Defeated,
    Recovery,
    ExtractionSavePending
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGirlSaviorCombatantEvent, AGirlSaviorEnemyCharacter*, Enemy);
DECLARE_MULTICAST_DELEGATE_OneParam(FGirlSaviorEncounterHeroChanged, AGirlSaviorCharacter*);
DECLARE_MULTICAST_DELEGATE_OneParam(FGirlSaviorEncounterStateChanged, EGirlSaviorRunState);
DECLARE_MULTICAST_DELEGATE_OneParam(FGirlSaviorCombatProjectileRegistered, AGirlSaviorTestProjectile&);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FGirlSaviorEnemyKillCredited, FName, EGirlSaviorEnemyRole,
    const FGirlSaviorDamageResult&);

UCLASS()
class GIRLSAVIOR_API AGirlSaviorCombatEncounter : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorCombatEncounter();
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
    TObjectPtr<UBoxComponent> FirstRoomVolume;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
    TObjectPtr<UBoxComponent> ExitVolume;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat")
    TObjectPtr<AGirlSaviorSafeArea> SafeArea;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat")
    TArray<TObjectPtr<AGirlSaviorEnemyCharacter>> PlacedEnemies;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat")
    TArray<TObjectPtr<AGirlSaviorCombatTarget>> PlacedTargets;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionRoute> ExpeditionRoute;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat|Waves")
    bool bWavesEnabled = false;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat|Waves")
    TObjectPtr<UGirlSaviorWaveSettings> WaveSettings;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat|Waves")
    TArray<TObjectPtr<AGirlSaviorCombatRoom>> Rooms;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat|Waves")
    TMap<EGirlSaviorEnemyRole, TSubclassOf<AGirlSaviorEnemyCharacter>> EnemyClasses;

    bool ValidateWaveRoute() const;

    UPROPERTY(BlueprintAssignable, Category = "Combat")
    FGirlSaviorCombatantEvent OnEnemyRegistered;

    UPROPERTY(BlueprintAssignable, Category = "Combat")
    FGirlSaviorCombatantEvent OnEnemyRemoved;

    FGirlSaviorEncounterHeroChanged OnHeroChanged;
    FGirlSaviorEncounterStateChanged OnRunStateChanged;
    FGirlSaviorCombatProjectileRegistered OnProjectileRegistered;
    FGirlSaviorEnemyKillCredited OnEnemyKillCredited;
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnExperienceAwarded, const FGirlSaviorExperienceAward&);
    FOnExperienceAwarded OnExperienceAwarded;
    TOptional<FGirlSaviorHeroLevelView> GetExperienceView() const;

    UFUNCTION(BlueprintPure, Category = "Combat")
    EGirlSaviorRunState GetRunState() const { return RunState; }

    UFUNCTION(BlueprintPure, Category = "Combat")
    AGirlSaviorCharacter* GetHero() const { return Hero.Get(); }

#if !UE_BUILD_SHIPPING
    bool GiveAllWeaponsForCheat(FText& OutError);
    AGirlSaviorEnemyCharacter* SpawnPuzzlePressurePursuerForTest(const FVector& FloorLocation);
#endif

    UFUNCTION(BlueprintPure, Category = "Combat")
    const UGirlSaviorSupportRun* GetSupportRun() const { return SupportRun.Get(); }
    const UGirlSaviorExpeditionUpgradeRun* GetExpeditionUpgradeRun() const;
    FGirlSaviorUpgradeBuildSnapshot CaptureExpeditionUpgradeBuild() const;
    float ResolveExpeditionChainLightningDamage(FName HeroineId, float ResolvedDamage) const;
    bool TryConfirmExpeditionUpgrade(AGirlSaviorPlayerController& RequestingController, const FGuid& ExpectedRunId,
        const FGirlSaviorUpgradeSourceKey& ExpectedSource, FName CardId, FText& OutError);
    bool HasMandatoryExpeditionUpgradeChoice() const;
    bool TryOpenExpeditionUpgradeInspector(AGirlSaviorPlayerController& Controller);
    void CloseExpeditionUpgradeInspector();
    FGirlSaviorSupportChanged OnSupportChanged;
    FGirlSaviorSupportCueEvent OnSupportCue;
    TOptional<FGirlSaviorSupportTarget> FindClosestVisibleSupportTarget(const FGirlSaviorSupportTargetQuery& Query) const;
    AGirlSaviorCombatRoom* GetPhysicalHeroRoom() const;
    bool TryFindTurretFloor(FVector& OutFloor) const;

    int32 GetLiveEnemyCount() const { return LiveEnemies.Num(); }

    bool IsBurrowPending() const { return Reservation && Reservation->BurrowFloor.IsSet(); }
    FVector GetBurrowFloorPoint() const { return IsBurrowPending() ? *Reservation->BurrowFloor : FVector::ZeroVector; }

    UFUNCTION(BlueprintPure, Category = "Combat|Waves")
    int32 GetReservedEnemyCount() const { return Reservation.IsSet() ? Reservation->Members.Num() : 0; }

    UFUNCTION(BlueprintPure, Category = "Combat|Waves")
    int32 GetOccupiedRoleCount(EGirlSaviorEnemyRole EnemyRole) const;

    UFUNCTION(BlueprintPure, Category = "Combat|Waves")
    AGirlSaviorCombatRoom* GetCurrentRoom() const { return CurrentRoom.Get(); }

    UFUNCTION(BlueprintPure, Category = "Combat|Waves")
    double GetLastCommittedGroupTime() const { return LastCommittedGroupTime.Get(-1.0); }

    UFUNCTION(BlueprintPure, Category = "Combat")
    int32 GetLiveProjectileCount() const { return LiveProjectiles.Num(); }

    UFUNCTION(BlueprintPure, Category = "Combat")
    const FGirlSaviorDamageResult& GetDefeatResult() const { return DefeatResult; }

    UFUNCTION(BlueprintPure, Category = "Combat")
    bool IsOutcomeVisible() const;
    bool IsWaitingForAutomaticCampReturn() const;
    bool IsSettlementRejected() const { return bSettlementRejected; }

    UFUNCTION(BlueprintCallable, Category = "Combat")
    bool Retry();

    bool IsCampOrigin() const { return bCampOrigin; }
    bool CanRetry() const;
    FGuid GetCampRunId() const { return CampRunId; }
    AGirlSaviorExpeditionRoute* GetBoundExpeditionRoute() const;
    void ConfigureForPassage();
    bool BeginPassageAssembly(const FGirlSaviorExpeditionLaunch& Launch, const FTransform& EntrySocket, FText& OutError);
    EGirlSaviorExpeditionLayoutReadiness PollPassageAssembly(const AGirlSaviorCharacter& Pawn, FText& OutError);
    FTransform GetPassageEntryTransform() const;
    bool HasStagedPassageGeometry() const;
    EGirlSaviorCampaignCommitResult TryActivatePassage(AGirlSaviorCharacter& Pawn, FText& OutError);
    void CancelPassageAssembly();
    void ReleaseRejectedPassageHero();
    bool IsPassageEncounter() const { return bPassageEncounter; }
    bool NeedsInitialPassageSnapshot() const
    {
        return bPassageEncounter && bCheckpointCombatHeld && !PendingGeneratedLaunch.ResumeCheckpoint;
    }
    bool IsPassageGameplayReleased() const { return bPassageEncounter && bInitialized && !bCheckpointCombatHeld; }

    bool StageRouteCheckpoint(EGirlSaviorExpeditionCheckpointTrigger Trigger,
        const FGirlSaviorRescueObjectiveReceipt* RescueReceipt, FGirlSaviorExpeditionCheckpoint& OutCheckpoint,
        FText& OutError, const FGirlSaviorRunLootSnapshot* StagedObjectiveLoot = nullptr) const;
    bool StageCombatCheckpoint(FGirlSaviorExpeditionCheckpoint& Checkpoint, FText& OutError);
    bool RestoreCombatCheckpointHeld(const FGirlSaviorExpeditionCheckpoint& Checkpoint, const FTransform& Spawn, FText& OutError, bool bKeepLivePassagePawn = false);
    bool ReleaseRestoredCombatCheckpoint(FText& OutError);
    bool RestoreCampfireProtection(AGirlSaviorSafeArea& Boundary);
    bool UsesLiveExpeditionCheckpoints() const { return bLiveCheckpoints; }
    bool QueueCheckpointRescueActivation(AGirlSaviorCharacter& Pawn);
    bool TryCommitFloorTrialReward(AGirlSaviorCharacter& Pawn, AGirlSaviorLootCache& Cache, FText& OutError);
    bool QueueCheckpointResourceGatheringClaim(AGirlSaviorCharacter& Pawn, AGirlSaviorLootCache& Cache);
    bool QueueCheckpointPersonalRequestItem(AGirlSaviorCharacter& Pawn);
    bool QueueCheckpointReconnaissanceLandmark(AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionInteractionPoint& Point);
    bool WantsCheckpointPauseInput() const;
    bool TryOpenCheckpointPause();
    void ContinueCheckpointPause();
    void RetryCheckpointPause();
    void ExitCheckpointToCamp();
    void LeaveCheckpointSession(bool bQuitGame);
    const UGirlSaviorExpeditionLootComponent& GetExpeditionLoot() const { return *ExpeditionLoot; }
    UGirlSaviorExpeditionLootComponent& GetExpeditionLoot() { return *ExpeditionLoot; }
    const UDataTable* GetExpeditionLootWeaponTable() const { return ExpeditionLootWeaponTable; }
    const FText& GetRecoveryMessage() const { return RecoveryMessage; }
    const FText& GetExtractionSaveMessage() const { return ExtractionSaveMessage; }
    bool RetryExtractionSave(FText& OutError);
    bool CanReturnToCamp() const;
    bool ReturnToCamp(FText& OutError);
    void NotifyHeroWeaponDamage(AActor* HitActor, const FGirlSaviorDamageResult& Result);

    bool CanEnemyEngage(const AActor& Source) const;
    DECLARE_DELEGATE_RetVal(bool, FCanPresentWarning);
    bool TryAttachFeedbackPresenter(FCanPresentWarning WarningQuery);
    void DetachFeedback(const AActor& Presenter);
    bool HasFeedbackPresenter() const { return PresenterWarningQuery.IsBound(); }
    bool CanPresentCombatWarning() const;
    bool IsPresentationBoundsOffscreen(const FBox& Bounds) const;
    TArray<AGirlSaviorEnemyCharacter*> GetLivingEnemies() const;
    bool IsPointInSafeArea(const FVector& Point) const;
    bool IsHeroProtected() const;
    bool CrossesSafeArea(const FVector& Start, const FVector& End, float Radius = 0.f) const;
    bool CrossesSafeAreaWithCapsule(const FVector& Start, const FVector& End, float Radius, float HalfHeight) const;
    bool CanTraverseCombatSegment(const FVector& Start, const FVector& End, float Radius) const;
    TConstArrayView<TWeakObjectPtr<const AGirlSaviorCombatDoor>> GetRouteDoors() const { return RouteDoors; }
    void HandleCampfireProtectionChanged(AGirlSaviorSafeArea& Boundary, bool bActive);
    const AGirlSaviorSafeArea* GetActiveCampfireBoundary() const;
    TConstArrayView<TObjectPtr<AActor>> GetCampfireEgressAnchors() const;
    bool CanTraverseCampfireEgressSegment(const FVector& Start, const FVector& End, float Radius, float HalfHeight,
        const AGirlSaviorSafeArea& ExitBoundary) const;
    bool IsWarningVisible(TConstArrayView<FVector> FloorPolygon) const;
    bool TryReserveBurrow(double Now, AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile);
    bool IsBurrowSiteClear(const AGirlSaviorCombatRoom& Room, const FTransform& Placement, bool bCheckPath) const;
    bool IsRitualVisible(const FVector& Center, float HalfHeight) const;
    bool IsBodyInView(const FVector& Center, float Radius, float HalfHeight) const;
    bool IsEliteWarningVisible(TConstArrayView<FVector> SegmentEndpoints) const;
    bool IsStraightWarningVisible(const FVector& Start, const FVector& End, float StripeHalfWidth) const;
    int64 AllocateAttackId();
    bool HasDangerousAttack() const { return DangerousAttackId != 0; }
    bool CanAdvanceRollingBoulder() const { return RunState == EGirlSaviorRunState::Active && !bCheckpointCombatHeld; }
    bool TryAcquireDangerousAttack(int64 AttackId, UObject& Holder);
    bool TransferDangerousAttack(int64 AttackId, const UObject& Holder, UObject& NewHolder);
    void ReleaseDangerousAttack(int64 AttackId, const UObject& Holder);
    void UnregisterEnemy(AGirlSaviorEnemyCharacter* Enemy);
    void NotifyEnemyKilled(AGirlSaviorEnemyCharacter& Enemy, const FGirlSaviorDamageResult& Result);
    bool RegisterProjectile(AGirlSaviorTestProjectile* Projectile);
    void UnregisterProjectile(AGirlSaviorTestProjectile* Projectile);

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class AGirlSaviorRollingBoulder;
    friend class FBoulderTrialTest;
    friend struct FSummonerProbe;
    friend class FGirlSaviorShieldbearerCombatTest;
    friend class AGirlSaviorExpeditionRoute;
    friend class FGirlSaviorExpeditionLayoutMaterializer;
    friend class FGirlSaviorOffensiveSupportTest;
    friend class FGirlSaviorCampSupportMechanicsTest;
    friend struct FGirlSaviorOffensiveSupportPIEProbe;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FGirlSaviorOffensiveSupportAttackTest;
    friend class FGirlSaviorWeaponExpeditionRouteTest;
    friend struct FGirlSaviorHUDRecoveryPIEProbe;
    friend struct FGirlSaviorCuePIEProbe;
    friend struct FGirlSaviorMixedSupportRescuePIEProbe;
    friend struct FGirlSaviorSairaRecoveryPIEProbe;
    friend class FGirlSaviorRescueExpeditionRouteTest;
    friend class FGirlSaviorRescueWaveRouteTest;
    friend class FGirlSaviorCheckpointWaveReservationTest;
    friend class FGirlSaviorFiniteWaveCheckpointTest;
    friend class FGirlSaviorExpeditionTypeWaveTest;
    friend class FGirlSaviorExpeditionLootKillCreditTest;
    friend class FGalleryInterruptionTest;
    friend class FGirlSaviorExpeditionCampfireLifecycleTest;
    friend class FGirlSaviorExpeditionCampfireProtectionTest;
    friend class FGirlSaviorExpeditionCampfireWavesTest;
    friend class FGirlSaviorUpgradeStatsAndRebindTest;
    friend class FGirlSaviorPermanentCombatBuildTest;
    friend class FGirlSaviorPermanentPowerTest;
#endif

    struct FEnemyRecord
    {
        EGirlSaviorEnemyRole Role = EGirlSaviorEnemyRole::Pursuer;
        TWeakObjectPtr<AGirlSaviorCombatRoom> Room;
        FName LootRoomId;
        int32 ConsecutivePathFailures = 0;
        bool bFixture = false;
        bool bRetain = false;
        bool bPublished = false;
        uint64 RegistrationOrder = 0;
        bool bReportedVisible = false;
        bool bDeathProcessed = false;
        int64 GroupId = 0;
        int32 GroupMemberIndex = INDEX_NONE;
        FName AuthoredSourceId;
    };

    struct FWaveMember
    {
        EGirlSaviorEnemyRole Role;
        int32 SlotIndex;
        FTransform Transform;
        int32 FiniteRecipeMemberIndex = INDEX_NONE;
    };

    struct FWaveReservation
    {
        int64 Id = 0;
        TWeakObjectPtr<AGirlSaviorCombatRoom> Room;
        TWeakObjectPtr<const UGirlSaviorWaveProfile> Profile;
        FName EntranceId;
        TArray<FWaveMember> Members;
        double CreatedAt = 0.0;
        double DueAt = 0.0;
        bool bIntroduction = false;
        TWeakObjectPtr<AGirlSaviorEnemyCharacter> Summoner = nullptr;
        TOptional<FVector> RitualCenter = {};
        TOptional<FVector> BurrowFloor;
        TWeakObjectPtr<class AGirlSaviorBurrowerMark> BurrowMark;

    };

    bool InitializeRun(APawn& Pawn);
    bool FinishRunInitialization(APawn& Pawn, FGirlSaviorExpeditionLaunch Launch);
    void PollGeneratedAssembly();
    bool PrepareRun(FGirlSaviorExpeditionLaunch& Launch, FGirlSaviorRunLootInit& LootInit, FText& OutError);
    bool InitializeCombat(AGirlSaviorCharacter& Pawn, bool bHoldForCheckpoint = false);
    bool FinishCheckpointInitialization(AGirlSaviorCharacter& Pawn, const FGirlSaviorExpeditionLaunch& Launch,
        const FGirlSaviorRunLootInit& LootInit, FText& OutError);
    void AtCheckpointUpdateEnd(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    bool TryPublishCheckpoint(FText& OutError, const FGirlSaviorRunLootSnapshot* StagedObjectiveLoot = nullptr);
    void PresentCheckpointWriteFailure(const FText& Error);
    void HandleCheckpointTravelFailure(UWorld& World, const FText& Error);
    bool AcquireCheckpointPause();
    bool CanReleaseCheckpointPause() const { return !bOwnsCheckpointPause; }
    bool ReleaseCheckpointPause(bool bRestoreInput);
    bool RefreshCheckpointPause(const FText& Error = FText::GetEmpty());
    bool PollRestoredCheckpointReadiness(float DeltaSeconds);
    void ClearCheckpointRuntime();
    bool ShouldDeferUpgradeForCheckpoint() const;
    bool BindHero(AGirlSaviorCharacter& Pawn);
    void UnbindHero(bool bPreserveWeapons = false);
    UFUNCTION()
    void RememberHeroHealthOnEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason);
    void AttachExpeditionTorch(AGirlSaviorCharacter& Pawn);
    void DetachExpeditionTorch();
    float ResolveExpeditionTorchRadius(float BaseRadiusCm) const;
    bool TryApplyExpeditionUpgrade(const FGirlSaviorExpeditionUpgradeCardDefinition& Card, FText& OutError);
    bool RestoreExpeditionPawnUpgrades(AGirlSaviorCharacter& Pawn, bool bGrantAddedHealth);
    void ClearExpeditionPawnUpgrades();
    void CloseExpeditionUpgrades();
    bool InitializeExpeditionUpgrades(FText& OutError);
    bool ValidateInitialExpeditionUpgradeBuild(FText& OutError) const;
    void QueueCampfireUpgrade(FGuid RunId, FName SourceId);
    void RollEliteUpgradeReward(FGuid RunId, FName TargetInstanceId, const FText& TargetDisplayName);
    void ScheduleExpeditionUpgradeChoice(AGirlSaviorPlayerController* Controller);
    void ObserveExpeditionUpgradeWorldTick();
    void UpdateExpeditionUpgradePresentation(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    bool ShowNextExpeditionUpgradeChoice(AGirlSaviorCombatHUD& HUD, FText& OutError);
    void ReleaseExpeditionUpgradePresentation(bool bRestoreGameplay);
    void EnterExpeditionUpgradeRecovery(AGirlSaviorPlayerController* Controller, const FText& Error);
    bool AcquireExpeditionUpgradePause(AGirlSaviorPlayerController& Controller);
    bool CanReleaseExpeditionUpgradePause() const { return !bOwnsUpgradePause; }
    bool TryRebindHero(APawn* Current);
    void StopCampfire();
    bool IsActorProtected(const AActor& Actor) const;
    void RememberWeaponSelection(int32 SlotIndex);
    void RememberWeaponDeadline(const FGirlSaviorWeaponShotCue& Cue);
    void EnterCampRecovery(AController* LocalController, const FText& Message);
    UGirlSaviorExpeditionSessionSubsystem* GetExpeditionSession() const;
    void BindAdmission(UGirlSaviorDamageReceiverComponent& Receiver);
    EGirlSaviorDamageOutcome CheckDamageBoundary(const AActor& Target, const FGirlSaviorDamageSpec& Spec) const;
    void CaptureView();
    bool ProjectIntoView(const FVector& Point, FVector2D& Pixel, bool bRequireClearRay) const;
    void OnHeroDied(const FGirlSaviorDamageResult& Result);
    bool TryResolvePendingExtraction(AGirlSaviorCharacter& Pawn);
    void TryPublishEarlyPassageDeposit();
    void RetireLivingPassage(bool bTerminal, bool bFinal);
    FGirlSaviorExpeditionSettlementRequest CaptureSettlement(EGirlSaviorExpeditionEnding Ending);
    bool TryFinishExpedition(EGirlSaviorExpeditionEnding Ending, FText& OutError);
    void TryAwardCompletedObjectiveExperience();
    void AwardCreditedEnemyExperience(EGirlSaviorEnemyRole EnemyRole, const FText& AuthoredName = FText::GetEmpty());
    FGirlSaviorRunExperience RunExperience;
    void TryVerifyActiveRescue();
    bool ApplyVerifiedRescueReceipt(const FGirlSaviorRescueObjectiveReceipt& Receipt, FText& OutError);
    void PublishDeferredRescueAward();
    void ReleaseExtractionPause();
    void CloseRun(EGirlSaviorRunState TerminalState);
    bool RegisterEnemy(AGirlSaviorEnemyCharacter& Enemy, AGirlSaviorCombatRoom* Room, FName LootRoomId,
        bool bFixture, int64 GroupId, int32 GroupMemberIndex = INDEX_NONE, bool bStageFiniteWave = false);
    AGirlSaviorEnemyCharacter* SpawnWaveMember(const FWaveMember& Member, const AGirlSaviorCombatRoom& SourceRoom,
        bool bUseGeneratedRoomSettings, ESpawnActorCollisionHandlingMethod CollisionHandling, bool bStageFiniteWave = false);
    FName GetCheckpointEnemyId(const FEnemyRecord& Enemy) const;
    AGirlSaviorCombatRoom* FindCheckpointRoom(FName RoomId) const;
    bool CaptureCheckpointWaves(FGirlSaviorExpeditionCheckpoint& Checkpoint, double Now) const;
    bool RestoreCheckpointWaves(const FGirlSaviorExpeditionCheckpoint& Checkpoint, double Now);
    void ActivateRegisteredEnemy(AGirlSaviorEnemyCharacter& Enemy);
    const UGirlSaviorWaveProfile* ResolveWaveProfileForRoom(const AGirlSaviorCombatRoom& Room) const;
    bool ApplyLaunchWavePolicy(const FGirlSaviorExpeditionLaunch& Launch);
    bool AllowsWaveRecipe(TConstArrayView<EGirlSaviorEnemyRole> Roles) const;
    bool IsWaveProfileCompatible(const UGirlSaviorWaveProfile& Profile, const AGirlSaviorCombatRoom* Room = nullptr) const;
    int32 GetWaveGroupBudget(const AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile, int32 Occupied) const;
    static bool MeetsWaveGroupMinimum(int32 GroupSize, int32 AvailablePlaces, int32 MinimumGroupSize, bool bIntroduction);
    double GetWavePollIntervalSeconds() const;
    TOptional<FGirlSaviorExpeditionTypeTuning> RunWaveTuning;
    AGirlSaviorCombatRoom* FindRoomAt(const FVector& Location) const;
    void RefreshHeroRoom();
    void UpdateWaves(double Now);
    void UpdateEnemyRoomsAndRetire();
    void RecordVisibleArrivals(double Now);
    void TryReserveGroup(double Now, AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile);
    void TryReserveFiniteGroup(double Now, AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile);
    int32 GetLiveEnemyCountInRoom(const AGirlSaviorCombatRoom& Room) const;
    int32 GetFiniteBatchLimit(const AGirlSaviorCombatRoom& Room) const;
    bool FiniteBatchTimingAllows(const AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile, double Now) const;
    void RevalidateAndCommit(double Now);
    void RevalidateAndCommitFiniteGroup(double Now, AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile);
    void CommitFiniteGroup(double Now, AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile,
        const FWaveReservation& Group);
    bool AreWaveSlotsSeparated(const FWaveMember& First, const FWaveMember& Second) const;
    void CancelReservation(const TCHAR* Reason);
    void RevalidateReservationForCampfire();
    void LogGroup(const FWaveReservation& Group, const TCHAR* Action, const TCHAR* Reason, int32 Actual = 0) const;
    bool CanAccelerateWave() const;
    bool WaveTimingAllows(const UGirlSaviorWaveProfile& Profile, double Now) const;
    FGirlSaviorWavePopulation GetLivePopulation() const;
    const AGirlSaviorEnemyCharacter* GetEnemyDefaults(EGirlSaviorEnemyRole Role) const;
    bool CheckSpawnSlot(const AGirlSaviorCombatRoom& Room, const FGirlSaviorWaveEntrance& Entrance,
        const FWaveMember& Member, double& OutPathLength, const TCHAR** OutFailure = nullptr) const;
    bool IsRoomReachable(const AGirlSaviorCombatRoom* From, const AGirlSaviorCombatRoom* To) const;

    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<AGirlSaviorSafeArea> ActiveCampfireBoundary;

    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> ExpeditionTorch;
    float ExpeditionTorchBaseRadiusCm = 0.f;

    TWeakObjectPtr<UMeshComponent> TorchBodyMesh;
    bool bTorchBodyOriginallyCastShadow = false;

    FCanPresentWarning PresenterWarningQuery;
    TMap<TWeakObjectPtr<AGirlSaviorEnemyCharacter>, FEnemyRecord> LiveEnemies;
    uint64 NextEnemyRegistrationOrder = 0;
    TSet<TWeakObjectPtr<AGirlSaviorTestProjectile>> LiveProjectiles;
    TMap<FName, FName> DefeatedCheckpointSources;
    TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> PendingRetirements;
    FSceneViewProjectionData View;
    FVector ViewOrigin = FVector::ZeroVector;
    FGirlSaviorDamageResult DefeatResult;
    FGuid CampRunId;
    FText RecoveryMessage;

    UPROPERTY(VisibleAnywhere, Category = "Expedition")
    TObjectPtr<UGirlSaviorExpeditionLootComponent> ExpeditionLoot;

    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> ExpeditionLootWeaponTable;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorSupportRun> SupportRun;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorExpeditionUpgradeRun> UpgradeRun;

    TWeakObjectPtr<AGirlSaviorCharacter> UpgradeInstalledHero;

    enum class EUpgradeModal : uint8 { None, Choice, Inspector };
    EUpgradeModal UpgradeModal = EUpgradeModal::None;
    TWeakObjectPtr<AGirlSaviorPlayerController> UpgradeModalController;
    TWeakObjectPtr<AGirlSaviorCombatHUD> UpgradeModalHUD;
    FDelegateHandle UpgradeWorldTickHandle;
    FDelegateHandle CampfireUpgradeHandle;
    uint32 UpgradeModalPossessionRevision = 0;
    bool bOwnsUpgradePause = false;
    bool bUpgradeInputWasAvailable = false;

    UPROPERTY(Transient)
    TArray<FGirlSaviorResolvedWeaponSlot> RunWeaponSlots;

    TWeakObjectPtr<UGirlSaviorFireComponent> SuspendedFire;
    TOptional<double> SuspendedHeroHealth;
    double RunPermanentMaxHealthMultiplier = 1.0;
    int32 RunActiveWeaponIndex = INDEX_NONE;
    double RunShotDeadline = 0.0;

    EGirlSaviorRunState RunState = EGirlSaviorRunState::Waiting;
    double OutcomeVisibleAt = 0.0;
    TOptional<EGirlSaviorExpeditionEnding> PendingSettlementEnding;
    TOptional<FGirlSaviorExpeditionSettlementRequest> PendingExtractionSave;
    TSharedPtr<struct FGirlSaviorVisitTerminalSnapshot> PendingTerminalSnapshot;
    TOptional<FGirlSaviorLootCommit> DeferredRescueAward;
    FText MissionName;
    EGirlSaviorExpeditionResultRunType ResultRunType = EGirlSaviorExpeditionResultRunType::Weapon;
    bool bSettlementRejected = false;
    bool bResolvingSettlement = false;
    bool bAutomaticCampReturnAttempted = false;
    FText ExtractionSaveMessage;
    bool bOwnsExtractionPause = false;
    int64 LastAttackId = 0;
    int64 DangerousAttackId = 0;
    TWeakObjectPtr<UObject> DangerousAttackHolder;
    TWeakObjectPtr<AGirlSaviorCombatRoom> CurrentRoom;
    TArray<TWeakObjectPtr<const AGirlSaviorCombatDoor>> RouteDoors;
    TSet<FName> ServedIntroductions;
    TMap<FName, uint8> FiniteEncounterSpawnedMembers;
    TOptional<FVector> LastOutsideApproach;
    TOptional<FWaveReservation> Reservation;
    TOptional<double> LastCommittedGroupTime;
    double NextWaveQuery = 0.0;
    int64 LastGroupId = 0;
    int32 CommittedWaveGroups = 0;
    int32 RetiredWaveMembers = 0;
    bool bCommittingFiniteWave = false;
    TWeakObjectPtr<AGirlSaviorPlayerController> PassageHeroController;
    bool bPassageEncounter = false;
    bool bPassageLayoutReady = false;
    bool bPassageBindingAttempted = false;
    bool bPassageActivationStarted = false;
    TSharedPtr<FGirlSaviorRunLootInit> PassageResumeLootInit;
    bool bPassageCommitUncertain = false;
    TSharedPtr<const FGirlSaviorExpeditionCheckpoint> PendingEarlyPassageDeposit;
    bool bCheckpointCombatHeld = false;
    bool bCheckpointCombatRestored = false;
    bool bRestoredCombatActive = false;
    bool bLiveCheckpoints = false;
    bool bCheckpointObjectiveCommitted = false;
    bool bOwnsCheckpointPause = false;
    bool bCheckpointNavReady = false;
    bool bCheckpointLeaving = false;
    bool bPreserveCheckpointDashForUpgrade = false;
    double CheckpointNavDeadline = 0.0;
    TWeakObjectPtr<AGirlSaviorCharacter> QueuedCheckpointPortalPawn;
    struct FQueuedResourceGatheringClaim
    {
        TWeakObjectPtr<AGirlSaviorCharacter> Pawn;
        TWeakObjectPtr<AGirlSaviorLootCache> Cache;
        FGuid RunId;
    };
    TOptional<FQueuedResourceGatheringClaim> QueuedResourceGatheringClaim;
    struct FQueuedReconnaissanceLandmark
    {
        TWeakObjectPtr<AGirlSaviorCharacter> Pawn;
        TWeakObjectPtr<AGirlSaviorExpeditionInteractionPoint> Point;
        FGuid RunId;
    };
    TOptional<FQueuedReconnaissanceLandmark> QueuedReconnaissanceLandmark;
    TWeakObjectPtr<AGirlSaviorCharacter> QueuedPersonalRequestPickup;
    TWeakObjectPtr<AGirlSaviorPlayerController> CheckpointPauseController;
    TOptional<EGirlSaviorExpeditionCheckpointTrigger> PendingCheckpointTrigger;
    TSharedPtr<const FGirlSaviorExpeditionCheckpoint> PendingCheckpointCandidate;
    FDelegateHandle CheckpointUpdateHandle;
    FDelegateHandle CheckpointTravelFailureHandle;
    FTSTicker::FDelegateHandle CheckpointNavTicker;
    bool bInitialized = false;
    bool bInitializationAttempted = false;
    TSharedPtr<FGirlSaviorExpeditionLayoutMaterializer> LayoutMaterializer;
    UPROPERTY(Transient)
    FGirlSaviorExpeditionLaunch PendingGeneratedLaunch;
    double GeneratedReadinessDeadlineSeconds = 0.0;
    FText LastGeneratedWaitReason;
    bool bViewValid = false;
    bool bCleanupPending = false;
    bool bRetryRequested = false;
    bool bCampOrigin = false;
    bool bSettlementRouteBound = false;
    bool bRequiresCampLaunch = false;
    bool bRequiredEnemyRemoved = false;
};
