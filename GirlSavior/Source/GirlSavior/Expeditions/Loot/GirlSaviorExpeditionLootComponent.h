#pragma once

#include "Components/ActorComponent.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "GirlSaviorExpeditionLootComponent.generated.h"

class UDataTable;
struct FGirlSaviorRescueObjectiveReceipt;

DECLARE_MULTICAST_DELEGATE_OneParam(FGirlSaviorLootCommitted, const FGirlSaviorLootCommit&);
enum class EGirlSaviorCombatLootCountingMode : uint8;

UCLASS()
class GIRLSAVIOR_API UGirlSaviorExpeditionLootComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    bool TryInitializeRun(const FGirlSaviorRunLootInit& Init, FText& OutError, FRandomStream* RandomStream = nullptr);
    bool TryRestoreRunLoot(const FGirlSaviorRunLootInit& Init, const FGirlSaviorRunLootSnapshot& Snapshot, FText& OutError,
        const FGirlSaviorRescueObjectiveReceipt* VerifiedRescueReceipt = nullptr);
    bool RecordCreditedOrdinaryKill(FName RoomId, EGirlSaviorEnemyRole EnemyRole);
    // The puzzle instance owns the solved state. The bag only opens its matching cache.
    bool TryUnlockPuzzleCache(FName CacheId);
    bool TryOpenCache(FName CacheId, FText& OutError);
    bool TryStageResourceGatheringCompletion(FName SharedCacheId, FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const;
    bool TryApplyVerifiedResourceGatheringCompletion(const FGirlSaviorRunLootSnapshot& Snapshot);
    void PublishVerifiedResourceGatheringAwards();
    bool TryStagePersonalRequestItem(FGirlSaviorRunLootSnapshot& OutSnapshot) const;
    bool TryApplyVerifiedPersonalRequestItem(const FGirlSaviorRunLootSnapshot& Snapshot);
    bool HasPersonalRequestItem() const;
    bool TryStageReconnaissanceMap(FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const;
    bool TryApplyVerifiedReconnaissanceMap(const FGirlSaviorRunLootSnapshot& Snapshot);
    void PublishVerifiedReconnaissanceMap();
    bool TryCollectWeapon(FName SourceId, FName WeaponId, FText& OutError);
    // Returns a candidate only for a newly applicable receipt. The live bag stays at its current checkpoint.
    EGirlSaviorRescueAwardResult TryProjectRescueAwards(const FGirlSaviorRescueObjectiveReceipt& Receipt,
        FGirlSaviorRunLootSnapshot& OutSnapshot) const;
    EGirlSaviorRescueAwardResult TryApplyVerifiedRescueAwards(const FGirlSaviorRescueObjectiveReceipt& Receipt,
        FGirlSaviorLootCommit& OutCommit);
    void PublishVerifiedRescueAwards(const FGirlSaviorLootCommit& Commit) const;
    EGirlSaviorHuntAwardResult TryCommitHuntAwards(FGuid RunId, FName TargetInstanceId, FGirlSaviorHuntLootCommits& OutCommits);
    void PublishHuntAwards(const FGirlSaviorHuntLootCommits& Commits) const;
    void ResetRun();

#if !UE_BUILD_SHIPPING
    bool TryGrantFeedFixtureMaterials(const TArray<FGirlSaviorMaterialAward>& Awards);
#endif

    bool HasActiveRun() const { return State.RunId.IsValid(); }
    FGuid GetRunId() const { return State.RunId; }
    bool HasRoom(FName RoomId) const { return RoomIds.Contains(RoomId); }
    bool IsCacheOpened(FName CacheId) const;
    int32 GetResourceGatheringTargetCount() const;
    bool IsPuzzleCacheUnlocked(FName CacheId) const;
    FName GetCollectedWeaponId(FName SourceId) const;
    const FGirlSaviorRunBagState& GetBagState() const { return State.Bag; }
    const UDataTable* GetMaterialTable() const { return MaterialTable; }
    FName GetOrdinaryMaterialId() const { return Rules.OrdinaryMaterialId; }
    FGirlSaviorRunLootSnapshot CaptureRunLoot() const { return State; }

    FGirlSaviorLootCommitted OnLootCommitted;
    FSimpleMulticastDelegate OnRunLootStateReplaced;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class AGirlSaviorExpeditionRoute;
    bool TryStageFloorTrialCacheClaim(FName CacheId, FGirlSaviorRunLootSnapshot& OutSnapshot) const;
    bool TryApplyVerifiedFloorTrialCacheClaim(const FGirlSaviorRunLootSnapshot& Snapshot);
    void PublishVerifiedFloorTrialCacheAward();
    FName FloorTrialCacheId;
    void AdoptRun(const FGirlSaviorRunLootInit& Init, FGirlSaviorRunLootSnapshot Snapshot,
        TArray<FGirlSaviorMaterialAward> HuntAwardTotal);
    EGirlSaviorRescueAwardResult TryAddRescueAwardsToSnapshot(const FGirlSaviorRescueObjectiveReceipt& Receipt,
        FGirlSaviorRunLootSnapshot& Snapshot) const;
    TConstArrayView<FGirlSaviorMaterialAward> GetReservedObjectiveMaterialAwards() const;
    bool TryAddRunMaterialAwards(TConstArrayView<FGirlSaviorMaterialAward> Awards);
    void PublishLoot(FGirlSaviorLootCommit Commit) const;

    struct FCombatLootRules
    {
        FName OrdinaryMaterialId;
        int32 OrdinaryUnitsPerRoom = 0;
        EGirlSaviorCombatLootCountingMode CountingMode{};
        int32 TotalKillsPerAward = 0;
        TMap<EGirlSaviorEnemyRole, int32> KillsPerAwardByRole;
    };

    FCombatLootRules Rules;
    bool bHasUnpublishedResourceGatheringAwards = false;
    bool bHasUnpublishedReconnaissanceMap = false;

    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> MaterialTable;

    FGirlSaviorRunLootSnapshot State;
    TSet<FName> RoomIds;
    FName WeaponPickupSourceId;
    FName PersonalRequestId;
    FName RewardWeaponId;
    TSet<FName> WeaponGatedCacheIds;
    TSet<FName> RescueGatedCacheIds;
    FName RescueObjectiveId;
    TArray<FGirlSaviorMaterialAward> RescueObjectiveAwards;
    TSet<FName> HuntGatedCacheIds;
    FName HuntTargetInstanceId;
    TArray<FGirlSaviorMaterialAward> HuntEliteAwards;
    TArray<FGirlSaviorMaterialAward> HuntObjectiveAwards;
    TArray<FGirlSaviorMaterialAward> HuntAwardTotal;
    FName PuzzleCacheId;
    TSet<FName> RuntimePuzzleCacheIds;
    TSet<FName> UnlockedRuntimePuzzleCacheIds;
    FGirlSaviorResourceGatheringSpec ResourceGathering;
    FName ResourceGatheringFinalCacheId;
    FGirlSaviorReconnaissanceSpec Reconnaissance;
};
