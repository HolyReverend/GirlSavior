#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeEffects.h"
#include "GirlSaviorExpeditionUpgradeRun.generated.h"

enum class EGirlSaviorUpgradeSourceKind : uint8
{
    Campfire = 0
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
};

UCLASS(Transient)
class GIRLSAVIOR_API UGirlSaviorExpeditionUpgradeRun : public UObject
{
    GENERATED_BODY()

public:
    bool TryInitialize(const FGuid& InRunId, const UGirlSaviorExpeditionUpgradeCatalog& Catalog, FText& OutError);
    bool TryQueueReward(const FGuid& RewardRunId, const FGirlSaviorUpgradeSourceKey& Source);
    bool TryResolveNextOffer(const FGirlSaviorUpgradeBuildSnapshot& Build, FText& OutError);

    // The synchronous callback must leave live effects unchanged on failure.
    bool TryConfirmUpgrade(const FGuid& ExpectedRunId, const FGirlSaviorUpgradeSourceKey& ExpectedSource,
        FName CardId, TFunctionRef<bool(const FGirlSaviorExpeditionUpgradeCardDefinition&, FText&)> TryApplyCard,
        FText& OutError);

    // The view of an offer lasts until the next successful mutation that consumes it.
    const FGirlSaviorUpgradeOffer* GetPendingOffer() const { return PendingOffer.GetPtrOrNull(); }
    TConstArrayView<FName> GetAcquiredCardIds() const { return AcquiredCardIds; }
    const FGirlSaviorExpeditionUpgradeCardDefinition* FindCard(FName CardId) const;
    bool HasQueuedRewards() const { return !QueuedSources.IsEmpty(); }
    bool CanOfferThreeCards(const FGirlSaviorUpgradeBuildSnapshot& Build) const;

    FSimpleMulticastDelegate OnChanged;

private:
    bool IsEligibleForOffer(const FGirlSaviorUpgradeBuildSnapshot& Build,
        const FGirlSaviorExpeditionUpgradeCardDefinition& Card) const;

    FGuid RunId;
    int32 CatalogRevision = 0;

    UPROPERTY(Transient)
    TArray<FGirlSaviorExpeditionUpgradeCardDefinition> OrderedCards;

    FGirlSaviorUpgradeRarityWeights CampfireWeights;
    TSet<FGirlSaviorUpgradeSourceKey> AdmittedSources;
    TArray<FGirlSaviorUpgradeSourceKey> QueuedSources;
    TOptional<FGirlSaviorUpgradeOffer> PendingOffer;
    TArray<FName> AcquiredCardIds;
    bool bChangingState = false;
};
