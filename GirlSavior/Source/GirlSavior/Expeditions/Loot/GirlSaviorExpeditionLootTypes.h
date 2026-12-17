#pragma once

#include "CoreMinimal.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "GirlSaviorExpeditionLootTypes.generated.h"

class UGirlSaviorCombatLootProfile;
class UGirlSaviorLootCacheDefinition;

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorRunBagState
{
    GENERATED_BODY()

    UPROPERTY()
    TMap<FName, int32> MaterialCounts;

    UPROPERTY()
    TArray<FGirlSaviorRunFind> IndividualFinds;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorRoomLootState
{
    GENERATED_BODY()

    UPROPERTY()
    int32 CreditedOrdinaryKills = 0;

    UPROPERTY()
    TMap<EGirlSaviorEnemyRole, int32> KillsByRole;

    UPROPERTY()
    int32 OrdinaryUnitsAwarded = 0;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorRunCacheState
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> ResolvedAwards;

    UPROPERTY()
    bool bOpened = false;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorRunLootSnapshot
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid RunId;

    UPROPERTY()
    FName MissionId;

    UPROPERTY()
    FGirlSaviorRunBagState Bag;

    UPROPERTY()
    TMap<FName, FGirlSaviorRoomLootState> CombatByRoom;

    UPROPERTY()
    TMap<FName, FGirlSaviorRunCacheState> Caches;

    UPROPERTY()
    FName AppliedRescueObjectiveId;

    UPROPERTY()
    FName AppliedHuntEliteId;

    UPROPERTY()
    FName AppliedHuntObjectiveId;

    UPROPERTY()
    FName UnlockedPuzzleCacheId;

    UPROPERTY()
    FName AppliedResourceGatheringObjectiveId;

    // Rebound from the route when adopting saved loot.
    FName FinalRewardCacheId;
};

struct FGirlSaviorRunLootInit
{
    FGuid RunId;
    FName MissionId;
    TSet<FName> RoomIds;
    const UGirlSaviorCombatLootProfile* CombatLootProfile = nullptr;
    TMap<FName, const UGirlSaviorLootCacheDefinition*> CacheDefinitions;
    FName FinalRewardCacheId;
    FName HuntRewardTargetId;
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
    FName PuzzleCacheId;
    TArray<FGirlSaviorMaterialAward> PuzzleCacheAwards;
    FName FloorTrialCacheId;
    TMap<FName, TArray<FGirlSaviorMaterialAward>> RuntimePuzzleCacheAwards;
    TSet<FName> RestoredUnlockedPuzzleCacheIds;
    TMap<FName, TArray<FGirlSaviorMaterialAward>> RestoredRuntimeEncounterAwards;
    TMap<FName, int32> PreviouslyDepositedMaterials;
    FGirlSaviorResourceGatheringSpec ResourceGathering;
    FName ResourceGatheringFinalCacheId;
    FGirlSaviorReconnaissanceSpec Reconnaissance;
};

enum class EGirlSaviorRescueAwardResult : uint8
{
    Applied,
    AlreadyApplied,
    Rejected
};

enum class EGirlSaviorHuntAwardResult : uint8
{
    Applied,
    AlreadyApplied,
    Rejected
};

enum class EGirlSaviorLootSourceKind : uint8
{
    Combat,
    Cache,
    Pickup,
    Objective
};

struct FGirlSaviorLootCommit
{
    FGuid RunId;
    EGirlSaviorLootSourceKind SourceKind = EGirlSaviorLootSourceKind::Combat;
    TArray<FGirlSaviorMaterialAward> MaterialAwards;
    TArray<FGirlSaviorRunFind> IndividualFinds;
    double GameTimeSeconds = 0.0;
};

struct FGirlSaviorHuntLootCommits
{
    FGirlSaviorLootCommit Elite;
    FGirlSaviorLootCommit Objective;
};
