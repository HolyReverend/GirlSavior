#pragma once

#include "CoreMinimal.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "GameFramework/Actor.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "GirlSaviorExpeditionRoute.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorCombatDoor;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
class AGirlSaviorEnemyCharacter;
class AGirlSaviorExpeditionCampfire;
class AGirlSaviorSafeArea;
class AGirlSaviorExpeditionNavigationCue;
class AGirlSaviorExpeditionPuzzle;
class AGirlSaviorMusicalPlates;
class AGirlSaviorMusicalPlatesDisplay;
class UGirlSaviorExpeditionAssemblyCatalog;
class UGirlSaviorExpeditionDefinition;
struct FGirlSaviorExpeditionLayoutRecord;
class UGirlSaviorExpeditionUpgradeCatalog;
class AGirlSaviorLootCache;
struct FGirlSaviorResolvedFixedResourceGatheringRoute;
class UGirlSaviorExpeditionLootComponent;
class UGirlSaviorWaveProfile;
enum class EGirlSaviorEnemyRole : uint8;
struct FGirlSaviorExpeditionSpec;
struct FGirlSaviorRunLootInit;
struct FGirlSaviorWeaponRow;
struct FGirlSaviorExpeditionLaunch;
struct FGirlSaviorExpeditionCheckpoint;
struct FGirlSaviorExpeditionCheckpointMarker;
struct FGirlSaviorExpeditionObjectiveSnapshot;
struct FGirlSaviorRescueObjectiveReceipt;
struct FGirlSaviorRouteCheckpointBindings;
enum class EGirlSaviorExpeditionCheckpointTrigger : uint8;
enum class EGirlSaviorExpeditionEnding : uint8;

namespace GirlSavior::ExpeditionValidation
{
bool IsWeaponExitOnOpenApproach(TConstArrayView<AGirlSaviorCombatRoom*> Rooms, int32 FirstClosedLink,
    const AGirlSaviorCombatDoor& Gate, const FVector& Point);
}

DECLARE_MULTICAST_DELEGATE_TwoParams(FGirlSaviorCampfireIgnited, FGuid, FName);

struct FGirlSaviorNavigationJunction
{
    FName RoomId;
    FName QuietNeighborId;
    FName RiskNeighborId;
};

enum class EGirlSaviorRescuePhase : uint8
{
    None,
    AwaitingActivation,
    Charging,
    AwaitingCommit,
    Evacuated
};

enum class EGirlSaviorExpeditionWeaponOutcome : uint8
{
    None,
    Extracted,
    Lost
};

struct FGirlSaviorExpeditionOutcome
{
    bool bObjectiveCompleted = false;
    EGirlSaviorExpeditionWeaponOutcome WeaponStatus = EGirlSaviorExpeditionWeaponOutcome::None;
    FText WeaponName;
    int64 CreditedResourceUnits = 0;
};

enum class EGirlSaviorRescueChargeDisplayState : uint8
{
    ChargingInZone,
    ChargingOutsideZone,
    Verifying
};

struct FGirlSaviorRescueChargeView
{
    float ChargeFraction = 0.f;
    float ElapsedSeconds = 0.f;
    float TargetSeconds = 0.f;
    EGirlSaviorRescueChargeDisplayState State = EGirlSaviorRescueChargeDisplayState::ChargingInZone;
};

struct FGirlSaviorExpeditionInteractionView
{
    FText Objective;
    FText Prompt;
    FText Status;
    FText NextStep;
    TOptional<int32> EarlyDepositUnits;
    FText PassageTransferSummary;
    bool bTerminalPassage = false;
    FText PersonalRequestStatus;
    TOptional<FGirlSaviorRescueChargeView> RescueCharge;
    TOptional<int64> CampfireFadeSeconds;
    bool bCampfireSpentNearby = false;
};

USTRUCT()
struct FGirlSaviorFixedRescueRouteBindings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Fixed Rescue")
    TObjectPtr<AGirlSaviorRoomConnectionLayout> Layout;

    UPROPERTY(EditAnywhere, Category = "Fixed Rescue")
    FName EntryRoomId;

    UPROPERTY(EditAnywhere, Category = "Fixed Rescue")
    FName EarlyExitRoomId;

    UPROPERTY(EditAnywhere, Category = "Fixed Rescue")
    FName ForkRoomId;

    UPROPERTY(EditAnywhere, Category = "Fixed Rescue")
    FName QuietBranchRoomId;

    UPROPERTY(EditAnywhere, Category = "Fixed Rescue")
    FName RiskBranchRoomId;

    UPROPERTY(EditAnywhere, Category = "Fixed Rescue")
    FName ApproachRoomId;

    UPROPERTY(EditAnywhere, Category = "Fixed Rescue")
    FName FinalGateConnectionId;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Rescue")
    FName PuzzleGateConnectionId;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Rescue")
    FName PostPuzzleApproachRoomId;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Rescue")
    FName PuzzlePocketRoomId;
};

USTRUCT()
struct FGirlSaviorFixedResourceGatheringRouteBindings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    TObjectPtr<AGirlSaviorRoomConnectionLayout> Layout;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName EntryRoomId;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName EarlyHubRoomId;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName ForkRoomId;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName QuietBranchRoomId;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName RiskBranchRoomId;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName MergeRoomId;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName SharedCacheRoomId;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName FinalRoomId;

    UPROPERTY(EditAnywhere, Category = "Resource Gathering")
    FName FinalGateConnectionId;
};

USTRUCT(BlueprintType)
struct FGirlSaviorFixedReconnaissanceRouteBindings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Reconnaissance")
    TObjectPtr<AGirlSaviorRoomConnectionLayout> Layout;

    UPROPERTY(EditAnywhere, Category = "Reconnaissance")
    FName EarlyHubRoomId;

    UPROPERTY(EditAnywhere, Category = "Reconnaissance")
    FName FirstLandmarkRoomId;

    UPROPERTY(EditAnywhere, Category = "Reconnaissance")
    FName SecondLandmarkRoomId;

    UPROPERTY(EditAnywhere, Category = "Reconnaissance")
    FName FinalGateConnectionId;

    UPROPERTY(EditAnywhere, Category = "Reconnaissance")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> FirstLandmark;

    UPROPERTY(EditAnywhere, Category = "Reconnaissance")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> SecondLandmark;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorExpeditionRoute : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorExpeditionRoute();
    FTransform PassageRoot = FTransform::Identity;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    FName MissionId;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Rescue")
    FGirlSaviorFixedRescueRouteBindings FixedRescueRoute;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Resource Gathering")
    FGirlSaviorFixedResourceGatheringRouteBindings FixedResourceGatheringRoute;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Reconnaissance")
    FGirlSaviorFixedReconnaissanceRouteBindings FixedReconnaissanceRoute;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Puzzle")
    TObjectPtr<AGirlSaviorExpeditionPuzzle> FixedPuzzle;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Puzzle")
    TObjectPtr<AGirlSaviorMusicalPlates> FixedSidePuzzle;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Puzzle")
    TObjectPtr<AGirlSaviorMusicalPlatesDisplay> SidePuzzleEntrancePreview;

    // Миссия, которой принадлежит эта оболочка и её набор комнат.
    UPROPERTY(EditInstanceOnly, Category = "Expedition|Generation")
    TObjectPtr<UGirlSaviorExpeditionDefinition> GeneratedMission;

    bool SupportsGeneratedCatalog(const UGirlSaviorExpeditionAssemblyCatalog* Catalog) const;

    UPROPERTY(Transient)
    TObjectPtr<AGirlSaviorRoomConnectionLayout> GeneratedRoomLayout;

    UPROPERTY(Transient)
    TObjectPtr<AGirlSaviorCombatDoor> GeneratedObjectiveGate;

    UPROPERTY(Transient)
    TObjectPtr<AGirlSaviorCombatDoor> GeneratedPuzzleGate;

    FGirlSaviorNavigationJunction GeneratedNavigationFork;
    FGirlSaviorNavigationJunction GeneratedNavigationMerge;

    TArray<FGirlSaviorSideChallenge> SideChallenges;
    FName PendingSideCheckpointRoom;
    TWeakObjectPtr<class AGirlSaviorBetrayingFloor> RuntimeFloor;
    TWeakObjectPtr<class AGirlSaviorStickySlime> RuntimeSlime;
    TWeakObjectPtr<class AGirlSaviorSlipperyFloor> RuntimeSlipperyFloor;
    TWeakObjectPtr<class AGirlSaviorDuckCurse> RuntimeDuckCurse;
    TWeakObjectPtr<class AGirlSaviorRollingBoulder> RuntimeRollingBoulder;
    TWeakObjectPtr<AGirlSaviorLootCache> FloorTrialReward;
    bool IsTrapTrialRewardAvailable() const;
    bool TryStageFloorTrialReward(const AGirlSaviorCharacter& Hero, const AGirlSaviorLootCache& Cache,
        FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const;
    bool TryApplyVerifiedFloorTrialReward(const FGirlSaviorExpeditionCheckpoint& Checkpoint);
    void ClearGeneratedGatheringBinding();

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Navigation")
    TSubclassOf<AGirlSaviorExpeditionNavigationCue> NavigationCueClass;

    void ActivateNavigationCues();

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> WeaponPickup;

    // Портал спасения. Его объём задаёт зону зарядки.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> RescuePortal;

    // Профиль волн в комнате портала с начала зарядки до подтверждения эвакуации.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition|Rescue")
    TObjectPtr<UGirlSaviorWaveProfile> ActiveRescueWaveProfile;

    // Размещённая цель охоты. Её тег совпадает с постоянным ID цели в заказе вылазки.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition|Hunt")
    TObjectPtr<AGirlSaviorEnemyCharacter> MarkedHuntTarget;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> EarlyExtraction;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> FinalExtraction;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TObjectPtr<AGirlSaviorExpeditionCampfire> Campfire;

    // Каталог карточек для источников усиления на этом маршруте.
    UPROPERTY(EditInstanceOnly, Category="Expedition|Upgrades")
    TObjectPtr<UGirlSaviorExpeditionUpgradeCatalog> UpgradeCatalog;

    FGirlSaviorCampfireIgnited OnCampfireIgnited;
    AGirlSaviorCombatEncounter* GetBoundEncounter() const;
    bool HasPendingExtractionRequest() const { return ExtractionRequest.IsSet(); }

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Expedition")
    TArray<TObjectPtr<AGirlSaviorLootCache>> LootCaches;

    UPROPERTY(EditInstanceOnly, Category = "Expedition|Checkpoints")
    TMap<FName, FTransform> CheckpointLandmarks;

    bool BindRoute(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorExpeditionSpec& Spec,
        const FGirlSaviorWeaponRow* RewardRow, bool bInResourceReplay, FText& OutError,
        const FGirlSaviorExpeditionLayoutRecord* GeneratedRecord = nullptr,
        const UGirlSaviorExpeditionAssemblyCatalog* AdmittedCatalog = nullptr);
    bool ValidateGatheringPayload(const FGirlSaviorExpeditionSpec& Spec, const AGirlSaviorCombatEncounter& SourceEncounter,
        const FGirlSaviorResolvedFixedResourceGatheringRoute& Gathering, FText& OutError) const;
    bool BindRoute(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorExpeditionSpec& Spec,
        const FGirlSaviorWeaponRow& RewardRow, bool bInResourceReplay, FText& OutError)
    {
        return BindRoute(InEncounter, Spec, &RewardRow, bInResourceReplay, OutError);
    }
    void PopulateLootSources(FGirlSaviorRunLootInit& Init) const;
    void BindLoot(UGirlSaviorExpeditionLootComponent& InLoot);
    void RefreshLootPresentation();
    bool CanCollectPersonalRequestItem(const AGirlSaviorCharacter& Hero) const;
    bool InitializeCheckpointBindings(const FGirlSaviorExpeditionLaunch& Launch, const FTransform& Spawn,
        FText& OutError);
    void TrackCheckpointArrival(const FVector& Location);
    void ResetCheckpointArrival(const FVector& Location);
    bool GetPendingCheckpointEntry(FGirlSaviorExpeditionCheckpointMarker& OutMarker) const;
    void MarkRouteCheckpointCommitted(const FGirlSaviorExpeditionCheckpoint& Checkpoint);
    bool StageEarlyGatewayMarker(FGirlSaviorExpeditionCheckpoint& Candidate, FText& Error) const;
    FName GetGatewayRoomId(bool bFinal) const;
    bool GetReturnGatewaySockets(bool bFinal, FTransform& Rear, TArray<FTransform>& Other) const;
    bool WasCheckpointRoomVisited(FName RoomId) const;

    FGirlSaviorExpeditionObjectiveSnapshot DescribeObjective() const;
    bool CaptureRouteCheckpoint(EGirlSaviorExpeditionCheckpointTrigger Trigger,
        const FGirlSaviorRescueObjectiveReceipt* RescueReceipt, FGirlSaviorExpeditionCheckpoint& OutCheckpoint,
        FText& OutError, const FGirlSaviorRunLootSnapshot* StagedObjectiveLoot = nullptr) const;
    bool RestoreRouteCheckpoint(const FGirlSaviorExpeditionCheckpoint& Checkpoint, const FGirlSaviorRunLootInit& LootInit,
        UGirlSaviorExpeditionLootComponent& InLoot, const FGirlSaviorRescueObjectiveReceipt* VerifiedRescue,
        const AGirlSaviorCharacter& Pawn, FTransform& OutSpawn, FText& OutError);
    AGirlSaviorCombatRoom* GetEntryRoom() const { return EntryRoom.Get(); }
    bool IsRequiredEnemy(const AGirlSaviorEnemyCharacter& Enemy) const;
    void NotifyRequiredEnemyKilled(const AGirlSaviorEnemyCharacter& Enemy);
    bool IsMarkedHuntTarget(const AGirlSaviorEnemyCharacter& Enemy) const;
    bool CanCompleteHuntTargetKill(const AGirlSaviorEnemyCharacter& Enemy) const;
    void ApplyCommittedHuntTargetKill();
    bool HasValidHuntActors() const;
    FName GetHuntTargetInstanceId() const { return HuntTargetInstanceId; }
    const FText& GetHuntTargetDisplayName() const { return HuntTargetDisplayName; }

    FGirlSaviorExpeditionInteractionView GetInteractionView(const AGirlSaviorCharacter& Hero) const;
    bool CanOpenLootBag(const AGirlSaviorCharacter& Hero) const;
    bool TryInteract(AGirlSaviorCharacter& Hero, FText& OutError);
    bool CanStageCheckpointRescueActivation(const AGirlSaviorCharacter& Hero) const;
    bool TryStageResourceGatheringCompletion(const AGirlSaviorCharacter& Hero, const AGirlSaviorLootCache& Cache,
        FGuid RunId, FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const;
    bool TryApplyVerifiedResourceGatheringCompletion(const FGirlSaviorRunLootSnapshot& Snapshot);
    bool CanStageReconnaissanceLandmark(const AGirlSaviorCharacter& Hero,
        const AGirlSaviorExpeditionInteractionPoint& Point, FGuid RunId) const;
    bool TryApplyVerifiedReconnaissanceLandmark(const FGirlSaviorExpeditionCheckpoint& Checkpoint);
    bool BeginVerifiedRescueActivation(const AGirlSaviorCharacter& Hero);
    bool TryBindRuntimeCampfire(AGirlSaviorExpeditionCampfire& Hearth, FName SourceId, FName RoomId);
    void ClearRuntimeCampfireBindings();
    TArray<AGirlSaviorExpeditionCampfire*, TInlineAllocator<2>> GetCampfires() const;
    AGirlSaviorExpeditionCampfire* FindCampfireBySource(FName SourceId) const;
    AGirlSaviorExpeditionCampfire* FindCampfireByBoundary(const AGirlSaviorSafeArea& Boundary) const;
    FName FindRuntimeCampfireRoomId(FName SourceId) const;
    void StopCampfire();

    bool TakeReadyExtractionRequest(const AGirlSaviorCharacter& Hero, EGirlSaviorExpeditionInteractionKind& OutKind);
    FName GetPendingWeaponId() const;
    const FGirlSaviorRunFind* GetLegacyPendingWeaponFind() const { return LegacyPendingWeaponFind.GetPtrOrNull(); }
    bool IsResourceReplay() const { return bResourceReplay; }
    void CancelExtractionRequest() { ExtractionRequest.Reset(); }
    bool IsObjectiveComplete() const;
    bool IsHeroInRescueZone(const AGirlSaviorCharacter& Hero) const;
    void AdvanceRescue(const AGirlSaviorCharacter& Hero, float DeltaSeconds);
    bool IsRescueCommitReady(const AGirlSaviorCharacter& Hero) const;
    void CompleteRescue();
    void PresentVerifiedEvacuation();
    void ReportRescueSaveFailure(const FText& Error);
    bool HasValidRescueActors() const;
    EGirlSaviorRescuePhase GetRescuePhase() const { return RescuePhase; }
    const AGirlSaviorCombatRoom* GetRescueRoom() const { return RescueRoom.Get(); }
    const UGirlSaviorWaveProfile* GetActiveRescueWaveProfile(const AGirlSaviorCombatRoom& Room) const;
    bool TryGetAuthoredRescueWaveRoles(const AGirlSaviorCombatEncounter& InEncounter,
        const AGirlSaviorCombatRoom& Arena, TSet<EGirlSaviorEnemyRole>& OutWaveRoles) const;
    FName GetRescueHeroineId() const { return RescueHeroineId; }
    float GetRescueChargeFraction() const { return FMath::Clamp(RescueChargeSeconds / RescueTargetSeconds, 0.f, 1.f); }
    int32 GetRequiredEnemyCount() const { return RequiredEnemyCount; }
    int32 GetDefeatedRequiredEnemyCount() const;
    void FinalizeOutcome(EGirlSaviorExpeditionEnding Ending, int64 CreditedResourceUnits);
    void RecordExtractionFailure();
    const FGirlSaviorExpeditionOutcome& GetOutcome() const { return Outcome; }

protected:
    virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
    struct FRuntimeCampfireBinding
    {
        FName RoomId;
        TWeakObjectPtr<AGirlSaviorExpeditionCampfire> Hearth;
    };

    TMap<FName, FRuntimeCampfireBinding> RuntimeCampfiresBySource;
    TArray<TWeakObjectPtr<AGirlSaviorCombatRoom>> CheckpointRoomsInSpecOrder;
    TSharedPtr<FGirlSaviorRouteCheckpointBindings> CheckpointBindings;
    bool bApplyingRouteCheckpoint = false;
    TArray<AGirlSaviorExpeditionInteractionPoint*, TInlineAllocator<4>> GetFixedPuzzleActionPoints() const;
    bool IsFixedPuzzleRewardCache(const AGirlSaviorLootCache* Cache) const;
    void RefreshSidePuzzlePreview();
    int32 SidePuzzleTier = 0;
    TArray<FGirlSaviorMaterialAward> FixedPuzzleAwards;
    TArray<FGirlSaviorMaterialAward> RuntimeSidePuzzleAwards;
    bool bUsesRuntimePuzzleLoot = false;
    FText PuzzleSolveStatus;
    double PuzzleSolveStatusUntilSeconds = 0.0;

    struct FNavigationOpeningCue
    {
        FGirlSaviorRoomOpeningRef Opening;
        TWeakObjectPtr<AGirlSaviorCombatRoom> FromRoom;
        TWeakObjectPtr<AGirlSaviorCombatRoom> ToRoom;
        TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> Cue;
        TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> AdditionalCue;
        TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> PersonalRequestCue;
        FTransform Transform;
        TOptional<bool> RiskBranch;
        bool bFromObjectiveToFinal = false;
    };

    void InitializeNavigationCues(const AGirlSaviorRoomConnectionLayout& Layout, FName EarlyRoomId, FName FinalRoomId,
        const FGirlSaviorNavigationJunction& Fork, const FGirlSaviorNavigationJunction& Merge);
    void RefreshNavigationCues();
    void ClearNavigationCues();

    TArray<FNavigationOpeningCue> NavigationOpenings;
    TArray<TWeakObjectPtr<AGirlSaviorCombatDoor>> NavigationDoors;
    TArray<TWeakObjectPtr<AActor>> NavigationRiskCachePreviews;
    TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> PersonalRequestDestinationCue;
    TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> EarlyDestinationCue;
    TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> EarlyCacheDestinationCue;
    TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> ObjectiveDestinationCue;
    TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> FinalDestinationCue;
    TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue> MergeLandmarkCue;
    FName NavigationWeaponRoomId;
    FName NavigationEarlyRoomId;
    FName NavigationFinalRoomId;
    FName NavigationForkRoomId;
    FName NavigationMergeRoomId;

    struct FProgressionGate
    {
        TWeakObjectPtr<AGirlSaviorCombatRoom> CombatRoom;
        TWeakObjectPtr<AGirlSaviorCombatDoor> Door;
        int32 RemainingEnemies = 0;
    };

    struct FExtractionRequest
    {
        TWeakObjectPtr<const AGirlSaviorCharacter> Hero;
        TWeakObjectPtr<const AGirlSaviorExpeditionInteractionPoint> Point;
        FGuid RunId;
        uint64 InputFrame = 0;
    };

    bool CanHeroInteract(const AGirlSaviorCharacter& Hero) const;
    int32 GetResourceGatheringTargetCount() const;
    bool AreProgressionGatesOpen() const;
    bool IsPointAvailable(const AGirlSaviorExpeditionInteractionPoint& Point) const;
    bool ValidateCampfirePlacement(const AGirlSaviorCombatEncounter& SourceEncounter,
        TConstArrayView<AGirlSaviorCombatRoom*> Rooms, const FBox& SafeBox, TArray<FBox>& InteractionBoxes,
        FText& OutError) const;
    bool ValidateLootPoints(const FGirlSaviorExpeditionSpec& Spec, TConstArrayView<AGirlSaviorCombatRoom*> Rooms,
        const FBox& SafeBox, TArray<FBox> InteractionBoxes, FText& OutError) const;
    AGirlSaviorExpeditionInteractionPoint* FindNearestAvailablePoint(const AGirlSaviorCharacter& Hero) const;

    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    TWeakObjectPtr<UGirlSaviorExpeditionLootComponent> Loot;
    TWeakObjectPtr<AGirlSaviorCombatRoom> EntryRoom;
    TWeakObjectPtr<AGirlSaviorCombatRoom> RescueRoom;
    TWeakObjectPtr<AGirlSaviorCombatDoor> RescueDoor;
    FGirlSaviorResourceGatheringSpec ResourceGathering;
    FGirlSaviorReconnaissanceSpec Reconnaissance;
    int32 SurveyedLandmarkCount = 0;
    TWeakObjectPtr<AGirlSaviorCombatDoor> ReconnaissanceFinalGate;
    AGirlSaviorExpeditionInteractionPoint* GetNextReconnaissanceLandmark() const;
    void ApplyReconnaissancePresentation(bool bPlayActivationCue);
    TWeakObjectPtr<AGirlSaviorLootCache> ResourceGatheringEarlyCache;
    TWeakObjectPtr<AGirlSaviorLootCache> ResourceGatheringSharedCache;
    TWeakObjectPtr<AGirlSaviorLootCache> ResourceGatheringFinalCache;
    TWeakObjectPtr<AGirlSaviorCombatDoor> ResourceGatheringFinalGate;
    TWeakObjectPtr<const AGirlSaviorEnemyCharacter> BoundHuntTarget;
    TWeakObjectPtr<AGirlSaviorCombatRoom> HuntArena;
    TWeakObjectPtr<AGirlSaviorCombatDoor> HuntGate;
    FName HuntTargetInstanceId;
    FText HuntTargetDisplayName;
    bool bHuntObjectiveComplete = false;
    TArray<FProgressionGate> ProgressionGates;
    TMap<TWeakObjectPtr<const AGirlSaviorEnemyCharacter>, int32> GateIndexByRequiredEnemy;
    FName RewardWeaponId;
    FText RewardWeaponName;
    UPROPERTY(Transient)
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> PersonalRequestPickup;

    FName WeaponPickupSourceId;
    TOptional<FGirlSaviorRunFind> LegacyPendingWeaponFind;
    TOptional<FExtractionRequest> ExtractionRequest;
    FText InteractionStatus;
    FGirlSaviorExpeditionOutcome Outcome;
    bool bResourceReplay = false;
    bool bCombatClear = false;
    FName RescueHeroineId;
    FText RescueCompletionText;
    float RescueChargeSeconds = 0.f;
    float RescueTargetSeconds = 30.f;
    double NextRescueSaveAttemptAt = 0.0;
    uint64 RescueFullFrame = 0;
    EGirlSaviorRescuePhase RescuePhase = EGirlSaviorRescuePhase::None;
    bool bRescueVisualHeroInChargeZone = false;
    bool bPresentedVerifiedRescue = false;
    int32 RequiredEnemyCount = 0;
    bool bOutcomeFinalized = false;
};
