#pragma once

#include "CoreMinimal.h"
#include "Camp/GirlSaviorCampConstruction.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRouteGeometry.h"
#include "Progression/GirlSaviorExpeditionSettlementTypes.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "GameFramework/SaveGame.h"
#include "Hash/Blake3.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "Story/GirlSaviorStorySave.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"
#include "GirlSaviorCampaignSaveGame.generated.h"

UENUM()
enum class EGirlSaviorResumeDestination : uint8
{
    Camp,
    Expedition,
    Story
};

UENUM()
enum class EGirlSaviorExpeditionOutcome : uint8
{
    Extracted,
    Defeated
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionReceipt
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid RunId;

    UPROPERTY()
    FName MissionId;

    UPROPERTY()
    EGirlSaviorExpeditionOutcome Outcome = EGirlSaviorExpeditionOutcome::Extracted;

    UPROPERTY()
    FName ExtractedWeaponId;

    UPROPERTY()
    TMap<FName, int32> ResourceCredits;

    UPROPERTY()
    bool bHasFullReport = false;

    UPROPERTY()
    FGirlSaviorExpeditionResultReport Report;
};

USTRUCT()
struct FGirlSaviorArchivedExpeditionIntentV1
{
    GENERATED_BODY()

    FGuid RunId;
    FBlake3Hash Digest;

    bool Serialize(FArchive& Ar)
    {
        Ar << RunId << Digest;
        return true;
    }

    bool operator==(const FGirlSaviorArchivedExpeditionIntentV1&) const = default;
};

template<>
struct TStructOpsTypeTraits<FGirlSaviorArchivedExpeditionIntentV1> : TStructOpsTypeTraitsBase2<FGirlSaviorArchivedExpeditionIntentV1>
{
    enum { WithSerializer = true, WithIdenticalViaEquality = true };
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorWeaponProgressionRanks
{
    GENERATED_BODY()

    UPROPERTY()
    int32 DamageRank = 0;

    UPROPERTY()
    int32 AttackRateRank = 0;
};

UENUM()
enum class EGirlSaviorHeroPassiveProgressionLine : uint8
{
    MaximumHealth,
    WalkSpeed,
    PhysicalResistance,
    MagicalResistance
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorCampaignProgression
{
    GENERATED_BODY()

    UPROPERTY()
    int64 BankedExperience = 0;

    UPROPERTY()
    TMap<EGirlSaviorHeroPassiveProgressionLine, int32> PassiveRanks;

    UPROPERTY()
    TMap<FName, FGirlSaviorWeaponProgressionRanks> WeaponRanks;

    UPROPERTY()
    int32 LioraChainLightningRank = 0;

    UPROPERTY()
    int32 LioraStaticTraceRank = 0;

    int32 GetPurchasedSupportRankSum() const { return LioraChainLightningRank + LioraStaticTraceRank; }

    int32 GetUpgradeRank(EGirlSaviorProgressionUpgrade Upgrade, FName WeaponId) const
    {
        switch (Upgrade)
        {
        case EGirlSaviorProgressionUpgrade::MaximumHealth:
            return PassiveRanks.FindRef(EGirlSaviorHeroPassiveProgressionLine::MaximumHealth);
        case EGirlSaviorProgressionUpgrade::WeaponDamage:
            return WeaponRanks.FindRef(WeaponId).DamageRank;
        case EGirlSaviorProgressionUpgrade::LioraChainLightning:
            return LioraChainLightningRank;
        case EGirlSaviorProgressionUpgrade::LioraStaticTrace:
            return LioraStaticTraceRank;
        default:
            return 0;
        }
    }
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorCampaignState
{
    GENERATED_BODY()

    UPROPERTY()
    EGirlSaviorResumeDestination ResumeDestination = EGirlSaviorResumeDestination::Camp;

    UPROPERTY()
    float HeroHealthFraction = 1.f;

    UPROPERTY()
    FGirlSaviorCampaignVisits Visits;

    UPROPERTY()
    TMap<FGuid, int64> OpenRunStartingExperience;

    UPROPERTY()
    TArray<FName> UnlockedWeaponIds = { GirlSavior::Weapons::GetStarterWeaponId() };

    UPROPERTY()
    FGirlSaviorWeaponLoadout ConfirmedLoadout;

    static constexpr int32 ConfirmedSupportSlotCount = 2;

    UPROPERTY()
    TArray<FName> ConfirmedSupportIds;

    UPROPERTY()
    bool bSearchForLioraRing = false;

    UPROPERTY(SaveGame)
    FName HuntTargetId;

    UPROPERTY()
    TMap<FName, int32> Warehouse;

    UPROPERTY()
    TArray<FGirlSaviorExpeditionReceipt> ExpeditionReceipts;

    UPROPERTY()
    TArray<FGirlSaviorArchivedExpeditionIntentV1> ArchivedExpeditionIntentsV1;

    UPROPERTY()
    FGuid PendingExpeditionResultRunId;

    UPROPERTY()
    TArray<FGirlSaviorArchivedExpeditionIntentV1> ArchivedCreditIntentsV1;

    UPROPERTY()
    FString HistoryPageRoot;

    UPROPERTY()
    TArray<FName> RescuedHeroineIds;

    UPROPERTY()
    TArray<FGirlSaviorRescueObjectiveReceipt> RescueObjectiveReceipts;

    UPROPERTY()
    FGirlSaviorCampaignProgression Progression;

    UPROPERTY()
    TArray<FGirlSaviorProgressionPurchaseRequest> ProgressionPurchaseReceipts;

    UPROPERTY()
    bool bHasActiveExpeditionCheckpoint = false;

    UPROPERTY()
    FGirlSaviorExpeditionCheckpoint ActiveExpeditionCheckpoint;

    UPROPERTY()
    FGirlSaviorCampBuildingLevels CampBuildings;

    UPROPERTY()
    TArray<FGirlSaviorCampConstructionPurchaseRequest> CampConstructionPurchaseReceipts;

    UPROPERTY()
    TArray<FName> UnlockedRegionIds;

    UPROPERTY()
    FGirlSaviorCampaignStoryState Story;

    UPROPERTY()
    TSet<FName> CompletedExpeditionTeachingMissionIds;

    UPROPERTY()
    TArray<FGirlSaviorGeneratedDepartureGeometry> LatestGeneratedDepartures;

    static constexpr int32 MaximumTrackedGeneratedDepartures = 64;

    const FGirlSaviorGeneratedDepartureGeometry* FindLatestGeneratedDeparture(FName MissionId, FName RegionId) const
    {
        return LatestGeneratedDepartures.FindByPredicate([MissionId, RegionId](const auto& Entry)
        {
            return Entry.MissionId == MissionId && Entry.RegionId == RegionId;
        });
    }

    const FGirlSaviorExpeditionCheckpoint* GetActiveExpeditionCheckpoint() const
    {
        return bHasActiveExpeditionCheckpoint ? &ActiveExpeditionCheckpoint : nullptr;
    }
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorCampaignSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    static constexpr int32 CurrentSchemaVersion = 21;

    UPROPERTY()
    FGirlSaviorCampaignState Campaign;

    UPROPERTY()
    FGuid ReplacedCampaignId;

    bool HasArchiveError() const { return bArchiveError; }
    virtual void Serialize(FArchive& Ar) override;

private:
    UPROPERTY(Transient)
    bool bArchiveError = false;
};
