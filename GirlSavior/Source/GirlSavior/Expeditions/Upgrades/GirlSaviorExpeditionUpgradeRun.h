#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeEffects.h"
#include "GirlSaviorExpeditionUpgradeRun.generated.h"

struct FGirlSaviorExpeditionCheckpointUpgrades;

enum class EGirlSaviorUpgradeSourceKind : uint8
{
    Campfire = 0,
    Elite = 1
};

struct FGirlSaviorUpgradeSourceKey
{
    EGirlSaviorUpgradeSourceKind Kind = EGirlSaviorUpgradeSourceKind::Campfire;
    FName InstanceId;

    bool operator==(const FGirlSaviorUpgradeSourceKey& Other) const = default;

    friend uint32 GetTypeHash(const FGirlSaviorUpgradeSourceKey& Source)
    {
        return HashCombine(GetTypeHash(static_cast<uint8>(Source.Kind)), GetTypeHash(Source.InstanceId));
    }
};

struct FGirlSaviorUpgradeOffer
{
    static constexpr int32 CardCount = 3;

    FGuid RunId;
    FGirlSaviorUpgradeSourceKey Source;
    TArray<FName> CardIds;
    FText SourceDisplayName;
};

UCLASS(Transient)
class GIRLSAVIOR_API UGirlSaviorExpeditionUpgradeRun : public UObject
{
    GENERATED_BODY()

public:
    bool TryInitialize(const FGuid& InRunId, const UGirlSaviorExpeditionUpgradeCatalog& Catalog, FText& OutError);
    bool TryQueueReward(const FGuid& RewardRunId, const FGirlSaviorUpgradeSourceKey& Source);
    // Returns true only when the one-shot chance queues an offer.
    bool TryRollEliteReward(const FGuid& RewardRunId, FName TargetInstanceId,
        const FText& TargetDisplayName = FText::GetEmpty());
    bool HasCheckedEliteReward(FName TargetInstanceId) const;
    bool TryResolveNextOffer(const FGirlSaviorUpgradeBuildSnapshot& Build, FText& OutError);

    // The synchronous callback must leave live effects unchanged on failure.
    bool TryConfirmUpgrade(const FGuid& ExpectedRunId, const FGirlSaviorUpgradeSourceKey& ExpectedSource,
        FName CardId, TFunctionRef<bool(const FGirlSaviorExpeditionUpgradeCardDefinition&, FText&)> TryApplyCard,
        FText& OutError);

    // The view of an offer lasts until the next successful mutation that consumes it.
    const FGirlSaviorUpgradeOffer* GetPendingOffer() const { return PendingOffer.GetPtrOrNull(); }
    TConstArrayView<FName> GetAcquiredCardIds() const { return AcquiredCardIds; }
    const FGirlSaviorExpeditionUpgradeCardDefinition* FindCard(FName CardId) const;
    bool HasQueuedRewards() const { return !QueuedRewards.IsEmpty(); }
    void CaptureCheckpoint(FGirlSaviorExpeditionCheckpointUpgrades& Out) const;
    bool TryRestoreCheckpoint(const FGirlSaviorExpeditionCheckpointUpgrades& Saved,
        TFunctionRef<bool(const FGirlSaviorUpgradeSourceKey&, FText&)> ResolveSource);
    bool CanOfferThreeCards(const FGirlSaviorUpgradeBuildSnapshot& Build,
        EGirlSaviorUpgradeSourceKind SourceKind = EGirlSaviorUpgradeSourceKind::Campfire) const;

    FSimpleMulticastDelegate OnChanged;

private:
    struct FQueuedReward
    {
        FGirlSaviorUpgradeSourceKey Source;
        FText SourceDisplayName;
    };

    const FGirlSaviorUpgradeRarityWeights& GetSourceWeights(EGirlSaviorUpgradeSourceKind SourceKind) const;
    bool CanCheckReward(const FGuid& RewardRunId, const FGirlSaviorUpgradeSourceKey& Source) const;
    void EnqueueReward(const FGirlSaviorUpgradeSourceKey& Source, const FText& SourceDisplayName);
    bool IsEligibleForOffer(const FGirlSaviorUpgradeBuildSnapshot& Build,
        const FGirlSaviorExpeditionUpgradeCardDefinition& Card, const FGirlSaviorUpgradeRarityWeights& Weights) const;

    FGuid RunId;
    int32 CatalogRevision = 0;
    FSoftObjectPath CatalogPath;

    UPROPERTY(Transient)
    TArray<FGirlSaviorExpeditionUpgradeCardDefinition> OrderedCards;

    FGirlSaviorUpgradeRarityWeights CampfireWeights;
    FGirlSaviorUpgradeRarityWeights EliteWeights;
    int32 EliteDropChanceBasisPoints = 0;
    TSet<FGirlSaviorUpgradeSourceKey> CheckedRewardSources;
    TArray<FQueuedReward> QueuedRewards;
    TOptional<FGirlSaviorUpgradeOffer> PendingOffer;
    TArray<FName> AcquiredCardIds;
    bool bChangingState = false;
};
