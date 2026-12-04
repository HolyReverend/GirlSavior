#pragma once

#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"

namespace GirlSavior::CampaignStorage
{
enum class EBankStatus : uint8
{
    Missing,
    Valid,
    Damaged,
    FutureSchema,
    Unavailable
};

struct FBankRecord
{
    EBankStatus Status = EBankStatus::Missing;
    FGuid CampaignId;
    int64 Generation = 0;
    TArray<uint8> Bytes;
};

enum class EHistoryKind : uint8 { FullResult, LegacyCredits };

struct FHistoryValue
{
    EHistoryKind Kind;
    FBlake3Hash Digest;
};

struct FHistoryPage
{
    FString Hash;
    TArray<uint8> Bytes;
};

inline constexpr int32 IntentsPerPage = 1024;
inline constexpr int32 MaxMigrationPageIntents = 32 * IntentsPerPage;
using FPreparedPages = TArray<TSharedRef<const FHistoryPage>>;

struct FBank : FBankRecord
{
    int32 SchemaVersion = 0;
    FGirlSaviorCampaignState State;
    TMap<FGuid, FHistoryValue> HistoryIndex;
    FPreparedPages NewPages;
};

inline constexpr int32 RecentOrdinaryReports = 8;

#if WITH_DEV_AUTOMATION_TESTS
struct FCampaignHistoryWork
{
    int64 PayloadsDecoded = 0;
    int64 ReceiptsArchived = 0;
};
FCampaignHistoryWork GetCampaignHistoryWorkForTests();
#endif

FBlake3Hash HashLegacyCreditsV1(const FGirlSaviorExpeditionReceipt& Receipt);
void SealHistoryPages(FGuid CampaignId, FGirlSaviorCampaignState& State, FPreparedPages& OutPages);
void MountCampaignHistory(FBank& Bank, IGirlSaviorCampaignSlotStorage& Storage, const FString& Prefix);
bool VerifyHistoryPages(const FPreparedPages& Pages, IGirlSaviorCampaignSlotStorage& Storage,
    const FString& Prefix, bool bInstall);
void IndexHistoryPages(TConstArrayView<TSharedRef<const FHistoryPage>> Pages, TMap<FGuid, FHistoryValue>& Index);
bool EncodeCampaignBank(FBank& Bank);
void CompactExpeditionHistory(FGirlSaviorCampaignState& State);
TArray<uint8> SerializeExpeditionIntentV1(const FGirlSaviorExpeditionSettlementRequest& Request);
FBlake3Hash HashExpeditionIntentV1(const FGirlSaviorExpeditionSettlementRequest& Request);
TArray<uint8> SerializeExpeditionIntent(const FGirlSaviorExpeditionSettlementRequest& Request);
FBlake3Hash HashExpeditionIntent(const FGirlSaviorExpeditionSettlementRequest& Request);
bool IsValidExpeditionSettlementRequest(const FGirlSaviorExpeditionSettlementRequest& Request);
FBank DecodeCampaignBank(FGirlSaviorSlotRead Slot);
FBank DecodeLegacyBank(FGirlSaviorSlotRead Slot);
}
