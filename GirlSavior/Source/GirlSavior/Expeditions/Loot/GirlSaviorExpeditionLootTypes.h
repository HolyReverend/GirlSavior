#pragma once

#include "CoreMinimal.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "GirlSaviorExpeditionLootTypes.generated.h"

class UGirlSaviorCombatLootProfile;
class UGirlSaviorLootCacheDefinition;

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorMaterialAward
{
    GENERATED_BODY()

    // Ключ материала в таблице вылазки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
    FName MaterialId;

    // Количество единиц, которое выдаёт этот источник.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "1"))
    int32 Count = 0;

    bool operator==(const FGirlSaviorMaterialAward&) const = default;
};

UENUM()
enum class EGirlSaviorRunFindKind : uint8
{
    Weapon
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorRunFind
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid FindInstanceId;

    UPROPERTY()
    EGirlSaviorRunFindKind FindKind = EGirlSaviorRunFindKind::Weapon;

    UPROPERTY()
    FName DefinitionId;

    UPROPERTY()
    FName SourceId;
};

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
};

struct FGirlSaviorRunLootInit
{
    FGuid RunId;
    FName MissionId;
    TSet<FName> RoomIds;
    const UGirlSaviorCombatLootProfile* CombatLootProfile = nullptr;
    TMap<FName, const UGirlSaviorLootCacheDefinition*> CacheDefinitions;
    FName WeaponPickupSourceId;
    FName RewardWeaponId;
    TSet<FName> WeaponGatedCacheIds;
    TSet<FName> RescueGatedCacheIds;
    FName RescueObjectiveId;
    TArray<FGirlSaviorMaterialAward> RescueObjectiveAwards;
};

enum class EGirlSaviorRescueAwardResult : uint8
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
