#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"

#include "Misc/Crc.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionUpgradeRun"

namespace
{
constexpr EGirlSaviorUpgradeRarity UpgradeRarities[] = {
    EGirlSaviorUpgradeRarity::Bronze, EGirlSaviorUpgradeRarity::Silver, EGirlSaviorUpgradeRarity::Gold
};

FName EncodeCheckpointSource(const FGirlSaviorUpgradeSourceKey& Source)
{
    return FName((FString(Source.Kind == EGirlSaviorUpgradeSourceKind::Elite ? TEXT("Elite:") : TEXT("Campfire:"))
        + Source.InstanceId.ToString()));
}

bool DecodeCheckpointSource(FName Encoded, FGirlSaviorUpgradeSourceKey& Out)
{
    FString Kind;
    FString Id;
    if (!Encoded.ToString().Split(TEXT(":"), &Kind, &Id) || (Kind != TEXT("Elite") && Kind != TEXT("Campfire"))) { return false; }
    Out = {Kind == TEXT("Elite") ? EGirlSaviorUpgradeSourceKind::Elite : EGirlSaviorUpgradeSourceKind::Campfire, FName(Id)};
    return GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(Out.InstanceId);
}

int32 MakeUpgradeSourceSeed(const FGuid& RunId, const FGirlSaviorUpgradeSourceKey& Source, const FString& SeedDomain)
{
    // IDs use only ASCII and cannot contain the separator. Case-insensitive FNames need one spelling in the seed.
    const FString SeedKey = FString::Printf(TEXT("%s|%u|%s|%s"), *RunId.ToString(EGuidFormats::DigitsLower),
        static_cast<uint32>(Source.Kind), *Source.InstanceId.ToString().ToLower(), *SeedDomain);
    const FTCHARToUTF8 SeedBytes(*SeedKey);
    return static_cast<int32>(FCrc::MemCrc32(SeedBytes.Get(), SeedBytes.Length()));
}

int32 DrawUpgradeIndex(FRandomStream& Random, int32 Count)
{
    check(Count > 0);
    const uint32 Bound = static_cast<uint32>(Count);
    // Scale all 32 random bits so small positive weights stay reachable. Drop the uneven tail of the range.
    const uint32 RejectionThreshold = static_cast<uint32>((uint64{1} << 32) % Bound);
    uint64 ScaledRoll;
    do
    {
        ScaledRoll = static_cast<uint64>(Random.GetUnsignedInt()) * Bound;
    }
    while (static_cast<uint32>(ScaledRoll) < RejectionThreshold);
    return static_cast<int32>(ScaledRoll >> 32);
}
}

bool UGirlSaviorExpeditionUpgradeRun::TryInitialize(const FGuid& InRunId,
    const UGirlSaviorExpeditionUpgradeCatalog& Catalog, FText& OutError)
{
    check(IsInGameThread());
    if (RunId.IsValid() || !InRunId.IsValid())
    {
        OutError = LOCTEXT("InvalidRun", "Каталог можно привязать один раз к действующей вылазке.");
        return false;
    }
    if (!Catalog.ValidateCatalog(OutError))
    {
        return false;
    }

    RunId = InRunId;
    CatalogRevision = Catalog.Revision;
    CatalogPath = FSoftObjectPath(&Catalog);
    CampfireWeights = Catalog.CampfireWeights;
    EliteWeights = Catalog.EliteWeights;
    EliteDropChanceBasisPoints = Catalog.EliteDropChanceBasisPoints;
    OrderedCards = Catalog.Cards;
    OrderedCards.Sort([](const auto& Left, const auto& Right) { return Left.CardId.LexicalLess(Right.CardId); });
    return true;
}

void UGirlSaviorExpeditionUpgradeRun::CaptureCheckpoint(FGirlSaviorExpeditionCheckpointUpgrades& Out) const
{
    Out = {};
    Out.Catalog = CatalogPath;
    Out.CatalogRevision = CatalogRevision;
    Out.AcquiredCardIds = AcquiredCardIds;
    for (const auto& Source : CheckedRewardSources) { Out.CheckedSourceIds.Add(EncodeCheckpointSource(Source)); }
    for (const auto& Entry : QueuedRewards) { Out.QueuedSourceIds.Add(EncodeCheckpointSource(Entry.Source)); }
    if (PendingOffer)
    {
        Out.PendingSourceId = EncodeCheckpointSource(PendingOffer->Source);
        Out.PendingCardIds = PendingOffer->CardIds;
    }
}

bool UGirlSaviorExpeditionUpgradeRun::TryRestoreCheckpoint(const FGirlSaviorExpeditionCheckpointUpgrades& Saved,
    TFunctionRef<bool(const FGirlSaviorUpgradeSourceKey&, FText&)> ResolveSource)
{
    if (!RunId.IsValid() || bChangingState || Saved.Catalog != CatalogPath || Saved.CatalogRevision != CatalogRevision)
    {
        return false;
    }
    TSet<FName> CheckedCards;
    for (const FName Card : Saved.AcquiredCardIds)
    {
        if (CheckedCards.Contains(Card) || !FindCard(Card)) { return false; }
        CheckedCards.Add(Card);
    }

    TMap<FName, FQueuedReward> Sources;
    TSet<FGirlSaviorUpgradeSourceKey> RestoredChecked;
    for (const FName Id : Saved.CheckedSourceIds)
    {
        FQueuedReward Reward;
        if (!DecodeCheckpointSource(Id, Reward.Source) || !ResolveSource(Reward.Source, Reward.SourceDisplayName))
        {
            return false;
        }
        RestoredChecked.Add(Reward.Source);
        Sources.Add(Id, MoveTemp(Reward));
    }

    TOptional<FGirlSaviorUpgradeOffer> RestoredPending;
    if (!Saved.PendingSourceId.IsNone())
    {
        auto* Source = Sources.Find(Saved.PendingSourceId);
        if (!Source || Saved.PendingCardIds.Num() != FGirlSaviorUpgradeOffer::CardCount) { return false; }
        for (const FName Card : Saved.PendingCardIds)
        {
            if (CheckedCards.Contains(Card) || !FindCard(Card)) { return false; }
            CheckedCards.Add(Card);
        }
        RestoredPending = FGirlSaviorUpgradeOffer{RunId, Source->Source, Saved.PendingCardIds, Source->SourceDisplayName};
        Sources.Remove(Saved.PendingSourceId);
    }
    else if (!Saved.PendingCardIds.IsEmpty()) { return false; }
    TArray<FQueuedReward> RestoredQueue;
    for (const FName Id : Saved.QueuedSourceIds)
    {
        auto* Reward = Sources.Find(Id);
        if (!Reward) { return false; }
        RestoredQueue.Add(MoveTemp(*Reward));
        Sources.Remove(Id);
    }
    CheckedRewardSources = MoveTemp(RestoredChecked);
    QueuedRewards = MoveTemp(RestoredQueue);
    PendingOffer = MoveTemp(RestoredPending);
    AcquiredCardIds = Saved.AcquiredCardIds;
    return true;
}

bool UGirlSaviorExpeditionUpgradeRun::TryQueueReward(const FGuid& RewardRunId,
    const FGirlSaviorUpgradeSourceKey& Source)
{
    check(IsInGameThread());
    if (Source.Kind != EGirlSaviorUpgradeSourceKind::Campfire || !CanCheckReward(RewardRunId, Source))
    {
        return false;
    }

    const TGuardValue<bool> ChangingState(bChangingState, true);
    CheckedRewardSources.Add(Source);
    EnqueueReward(Source, FText::GetEmpty());
    return true;
}

bool UGirlSaviorExpeditionUpgradeRun::TryRollEliteReward(const FGuid& RewardRunId, FName TargetInstanceId,
    const FText& TargetDisplayName)
{
    check(IsInGameThread());
    const FGirlSaviorUpgradeSourceKey Source{EGirlSaviorUpgradeSourceKind::Elite, TargetInstanceId};
    if (!CanCheckReward(RewardRunId, Source))
    {
        return false;
    }

    const TGuardValue<bool> ChangingState(bChangingState, true);
    CheckedRewardSources.Add(Source);
    FRandomStream Random(MakeUpgradeSourceSeed(RunId, Source, TEXT("elite-upgrade-chance")));
    if (DrawUpgradeIndex(Random, UGirlSaviorExpeditionUpgradeCatalog::MaxEliteDropChanceBasisPoints)
        >= EliteDropChanceBasisPoints)
    {
        return false;
    }

    EnqueueReward(Source, TargetDisplayName);
    return true;
}

bool UGirlSaviorExpeditionUpgradeRun::HasCheckedEliteReward(FName TargetInstanceId) const
{
    return CheckedRewardSources.Contains({EGirlSaviorUpgradeSourceKind::Elite, TargetInstanceId});
}

bool UGirlSaviorExpeditionUpgradeRun::CanCheckReward(const FGuid& RewardRunId,
    const FGirlSaviorUpgradeSourceKey& Source) const
{
    return !bChangingState && RunId.IsValid() && RewardRunId == RunId
        && GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(Source.InstanceId) && !CheckedRewardSources.Contains(Source);
}

void UGirlSaviorExpeditionUpgradeRun::EnqueueReward(const FGirlSaviorUpgradeSourceKey& Source, const FText& SourceDisplayName)
{
    QueuedRewards.Add({Source, SourceDisplayName});
    OnChanged.Broadcast();
}

const FGirlSaviorUpgradeRarityWeights& UGirlSaviorExpeditionUpgradeRun::GetSourceWeights(EGirlSaviorUpgradeSourceKind SourceKind) const
{
    return SourceKind == EGirlSaviorUpgradeSourceKind::Elite ? EliteWeights : CampfireWeights;
}

bool UGirlSaviorExpeditionUpgradeRun::IsEligibleForOffer(const FGirlSaviorUpgradeBuildSnapshot& Build,
    const FGirlSaviorExpeditionUpgradeCardDefinition& Card, const FGirlSaviorUpgradeRarityWeights& Weights) const
{
    return Weights.GetWeight(Card.Rarity) > 0 && !AcquiredCardIds.Contains(Card.CardId)
        && GirlSavior::ExpeditionUpgrades::ProjectImprovedValue(Build, Card).IsSet();
}

bool UGirlSaviorExpeditionUpgradeRun::CanOfferThreeCards(const FGirlSaviorUpgradeBuildSnapshot& Build,
    EGirlSaviorUpgradeSourceKind SourceKind) const
{
    const auto& Weights = GetSourceWeights(SourceKind);
    int32 EligibleCount = 0;
    for (const auto& Card : OrderedCards)
    {
        if (IsEligibleForOffer(Build, Card, Weights) && ++EligibleCount == FGirlSaviorUpgradeOffer::CardCount)
        {
            return true;
        }
    }
    return false;
}

bool UGirlSaviorExpeditionUpgradeRun::TryResolveNextOffer(const FGirlSaviorUpgradeBuildSnapshot& Build, FText& OutError)
{
    check(IsInGameThread());
    if (bChangingState || PendingOffer.IsSet() || QueuedRewards.IsEmpty())
    {
        OutError = LOCTEXT("NoQueuedOffer", "Сейчас нельзя открыть следующее предложение.");
        return false;
    }

    const auto& Reward = QueuedRewards[0];
    const auto& Weights = GetSourceWeights(Reward.Source.Kind);
    int32 EligibleCount = 0;
    TArray<FName> CardsByRarity[UE_ARRAY_COUNT(UpgradeRarities)];
    for (const auto& Card : OrderedCards)
    {
        if (IsEligibleForOffer(Build, Card, Weights))
        {
            CardsByRarity[static_cast<int32>(Card.Rarity)].Add(Card.CardId);
            ++EligibleCount;
        }
    }
    if (EligibleCount < FGirlSaviorUpgradeOffer::CardCount)
    {
        OutError = FText::Format(LOCTEXT("NotEnoughCards", "Для награды «{0}» подходят только {1} из трёх нужных карт."),
            FText::FromName(Reward.Source.InstanceId), FText::AsNumber(EligibleCount));
        return false;
    }

    FRandomStream Random(MakeUpgradeSourceSeed(RunId, Reward.Source, FString::FromInt(CatalogRevision)));
    FGirlSaviorUpgradeOffer Offer{RunId, Reward.Source, {}, Reward.SourceDisplayName};
    for (int32 CardIndex = 0; CardIndex < FGirlSaviorUpgradeOffer::CardCount; ++CardIndex)
    {
        int32 AvailableWeights[UE_ARRAY_COUNT(UpgradeRarities)] = {};
        int32 TotalWeight = 0;
        for (int32 RarityIndex = 0; RarityIndex < UE_ARRAY_COUNT(UpgradeRarities); ++RarityIndex)
        {
            if (!CardsByRarity[RarityIndex].IsEmpty())
            {
                AvailableWeights[RarityIndex] = Weights.GetWeight(UpgradeRarities[RarityIndex]);
                TotalWeight += AvailableWeights[RarityIndex];
            }
        }

        int32 RarityRoll = DrawUpgradeIndex(Random, TotalWeight);
        for (int32 RarityIndex = 0; RarityIndex < UE_ARRAY_COUNT(UpgradeRarities); ++RarityIndex)
        {
            RarityRoll -= AvailableWeights[RarityIndex];
            if (RarityRoll < 0)
            {
                auto& RarityCards = CardsByRarity[RarityIndex];
                const int32 Pick = DrawUpgradeIndex(Random, RarityCards.Num());
                Offer.CardIds.Add(RarityCards[Pick]);
                RarityCards.RemoveAt(Pick, EAllowShrinking::No);
                break;
            }
        }
    }

    const TGuardValue<bool> ChangingState(bChangingState, true);
    QueuedRewards.RemoveAt(0, EAllowShrinking::No);
    PendingOffer = MoveTemp(Offer);
    OutError = FText::GetEmpty();
    OnChanged.Broadcast();
    return true;
}

bool UGirlSaviorExpeditionUpgradeRun::TryConfirmUpgrade(const FGuid& ExpectedRunId,
    const FGirlSaviorUpgradeSourceKey& ExpectedSource, FName CardId,
    TFunctionRef<bool(const FGirlSaviorExpeditionUpgradeCardDefinition&, FText&)> TryApplyCard, FText& OutError)
{
    check(IsInGameThread());
    if (bChangingState || !PendingOffer.IsSet() || ExpectedRunId != RunId || ExpectedSource != PendingOffer->Source
        || !PendingOffer->CardIds.Contains(CardId) || AcquiredCardIds.Contains(CardId))
    {
        OutError = LOCTEXT("InvalidChoice", "Эта карта отсутствует в текущем выборе.");
        return false;
    }

    const auto* Card = FindCard(CardId);
    check(Card);
    const TGuardValue<bool> ChangingState(bChangingState, true);
    OutError = FText::GetEmpty();
    if (!TryApplyCard(*Card, OutError))
    {
        if (OutError.IsEmpty())
        {
            OutError = LOCTEXT("ApplyFailed", "Карту не удалось применить. Выбор доступен для повтора.");
        }
        return false;
    }

    AcquiredCardIds.Add(CardId);
    PendingOffer.Reset();
    OutError = FText::GetEmpty();
    OnChanged.Broadcast();
    return true;
}

const FGirlSaviorExpeditionUpgradeCardDefinition* UGirlSaviorExpeditionUpgradeRun::FindCard(FName CardId) const
{
    return OrderedCards.FindByPredicate([CardId](const auto& Card) { return Card.CardId == CardId; });
}

#undef LOCTEXT_NAMESPACE
