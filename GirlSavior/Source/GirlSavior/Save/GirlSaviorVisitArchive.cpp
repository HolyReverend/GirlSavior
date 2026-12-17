#include "Save/GirlSaviorCampaignSaveCodec.h"

#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace GirlSavior::CampaignStorage
{
namespace
{
constexpr uint32 VisitPageMagic = 0x31565347; // GSV1
constexpr int32 VisitPageHeaderBytes = 4 + 16 + 4;
constexpr int32 ReceiptChunkSize = 64;

bool AdvanceGeneration(int64 Generation, int64& LastGeneration)
{
    if (Generation <= LastGeneration)
    {
        return false;
    }
    LastGeneration = Generation;
    return true;
}

bool DecodeVisitPage(TArray<uint8>& Bytes, FGuid ExpectedCampaign, int64& LastGeneration,
    TArray<FGirlSaviorVisitReceipt>& OutReceipts)
{
    FMemoryReader Reader(Bytes, true);
    uint32 Magic = 0;
    FGuid Campaign;
    int32 Count = 0;
    Reader << Magic << Campaign << Count;
    if (Reader.IsError() || Magic != VisitPageMagic || Campaign != ExpectedCampaign || Count != ReceiptChunkSize)
    {
        return false;
    }

    TArray<FGirlSaviorVisitReceipt> PageReceipts;
    PageReceipts.Reserve(ReceiptChunkSize);
    int64 PageGeneration = LastGeneration;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        auto& Receipt = PageReceipts.AddDefaulted_GetRef();
        Visits::SerializeReceipt(Reader, Receipt);
        if (Reader.IsError() || !AdvanceGeneration(Receipt.Generation, PageGeneration)
            || Receipt.Event > EGirlSaviorVisitEvent::Settle)
        {
            return false;
        }
    }
    if (!Reader.AtEnd())
    {
        return false;
    }
    OutReceipts.Append(MoveTemp(PageReceipts));
    LastGeneration = PageGeneration;
    return true;
}
}

bool PrepareVisitArchive(FGuid CampaignId, FGirlSaviorCampaignVisits& SaveCopy, FPreparedPages& OutPages)
{
    const int32 Count = SaveCopy.Receipts.Num();
    if (!CampaignId.IsValid() || Count > FGirlSaviorCampaignVisits::MaxReceipts)
    {
        return false;
    }
    int64 LastGeneration = 0;
    for (const auto& Receipt : SaveCopy.Receipts)
    {
        if (!AdvanceGeneration(Receipt.Generation, LastGeneration) || Receipt.Event > EGirlSaviorVisitEvent::Settle)
        {
            return false;
        }
    }

    // Only seal complete chunks and reserve the most recent full chunk inline.
    const int32 PageCount = FMath::Max(0, Count - ReceiptChunkSize) / ReceiptChunkSize;
    const int32 ArchivedCount = PageCount * ReceiptChunkSize;
    TArray<FString> Hashes;
    FPreparedPages Prepared;
    for (int32 Start = 0; Start < ArchivedCount; Start += ReceiptChunkSize)
    {
        auto Page = MakeShared<FHistoryPage>();
        FMemoryWriter Writer(Page->Bytes, true);
        uint32 Magic = VisitPageMagic;
        int32 ChunkCount = ReceiptChunkSize;
        Writer << Magic << CampaignId << ChunkCount;
        for (int32 Index = Start; Index < Start + ReceiptChunkSize; ++Index)
        {
            Visits::SerializeReceipt(Writer, SaveCopy.Receipts[Index]);
            if (Writer.IsError() || Page->Bytes.Num() > MaxCampaignPayloadBytes)
            {
                return false;
            }
        }
        Page->Hash = LexToString(FBlake3::HashBuffer(Page->Bytes.GetData(), Page->Bytes.Num()));
        Hashes.Add(Page->Hash);
        Prepared.Add(MoveTemp(Page));
    }

    SaveCopy.ReceiptPageHashes = MoveTemp(Hashes);
    SaveCopy.Receipts.RemoveAt(0, ArchivedCount, EAllowShrinking::No);
    OutPages.Append(MoveTemp(Prepared));
    return true;
}

bool RestoreVisitArchive(FGuid CampaignId, FGirlSaviorCampaignVisits& Loaded, IGirlSaviorCampaignSlotStorage& Storage,
    const FString& Prefix, bool& bUnavailable)
{
    bUnavailable = false;
    const int32 InlineCount = Loaded.Receipts.Num();
    const int32 PageCount = Loaded.ReceiptPageHashes.Num();
    if (!CampaignId.IsValid() || InlineCount >= ReceiptChunkSize * 2
        || (PageCount > 0 && InlineCount < ReceiptChunkSize)
        || PageCount > (FGirlSaviorCampaignVisits::MaxReceipts - InlineCount) / ReceiptChunkSize)
    {
        return false;
    }

    TArray<FGirlSaviorVisitReceipt> Mounted;
    TSet<FString> Seen;
    int64 LastGeneration = 0;
    for (const FString& Hash : Loaded.ReceiptPageHashes)
    {
        FBlake3Hash Expected;
        if (!TryLexFromString(Expected, FStringView(Hash)) || Expected.IsZero()
            || !LexToString(Expected).Equals(Hash, ESearchCase::CaseSensitive) || Seen.Contains(Hash))
        {
            return false;
        }
        Seen.Add(Hash);

        bool bPageUnavailable = false;
        bool bMounted = false;
        for (const TCHAR* CopySuffix : {TEXT("_A"), TEXT("_B")})
        {
            auto Slot = Storage.Read(Prefix + TEXT("_H_") + Hash + CopySuffix);
            bPageUnavailable |= Slot.Status == EGirlSaviorSlotReadStatus::Unavailable;
            if (Slot.Status == EGirlSaviorSlotReadStatus::Present
                && Slot.Bytes.Num() > VisitPageHeaderBytes && Slot.Bytes.Num() <= MaxCampaignPayloadBytes
                && FBlake3::HashBuffer(Slot.Bytes.GetData(), Slot.Bytes.Num()) == Expected
                && DecodeVisitPage(Slot.Bytes, CampaignId, LastGeneration, Mounted))
            {
                bMounted = true;
                break;
            }
        }
        if (!bMounted)
        {
            bUnavailable = bPageUnavailable;
            return false;
        }
    }
    for (const auto& Receipt : Loaded.Receipts)
    {
        if (!AdvanceGeneration(Receipt.Generation, LastGeneration) || Receipt.Event > EGirlSaviorVisitEvent::Settle)
        {
            return false;
        }
    }

    Mounted.Append(MoveTemp(Loaded.Receipts));
    Loaded.Receipts = MoveTemp(Mounted);
    return true;
}
}
