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
bool PrepareVisitArchive(FGuid CampaignId, FGirlSaviorCampaignVisits& SaveCopy, FPreparedPages& OutPages);
bool RestoreVisitArchive(FGuid CampaignId, FGirlSaviorCampaignVisits& Loaded, IGirlSaviorCampaignSlotStorage& Storage,
    const FString& Prefix, bool& bUnavailable);

struct FBank : FBankRecord
{
    int32 SchemaVersion = 0;
    FGuid ReplacedCampaignId;
    FGirlSaviorCampaignState State;
    TMap<FGuid, FHistoryValue> HistoryIndex;
    FPreparedPages NewPages;
    FPreparedPages VisitPages;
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
FBlake3Hash HashExpeditionIntentV1(const FGirlSaviorExpeditionSettlementRequest& Request);
FBlake3Hash HashExpeditionIntent(const FGirlSaviorExpeditionSettlementRequest& Request);
bool HaveSameExpeditionIntent(const FGirlSaviorExpeditionSettlementRequest& Left,
    const FGirlSaviorExpeditionSettlementRequest& Right);
bool IsValidExpeditionSettlementRequest(const FGirlSaviorExpeditionSettlementRequest& Request);
FBank DecodeCampaignBank(FGirlSaviorSlotRead Slot, IGirlSaviorCampaignSlotStorage* Storage = nullptr, const FString& Prefix = {});
FBank DecodeLegacyBank(FGirlSaviorSlotRead Slot);
}
