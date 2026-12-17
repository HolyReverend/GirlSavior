#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace GirlSavior::CampaignStorage
{
namespace
{
constexpr uint32 HistoryPageMagic = 0x31485347; // GSH1
constexpr int32 PageHeaderBytes = 4 + 16 + 32;
constexpr int32 IntentBytes = 1 + 16 + 32;

bool HasValidPageLength(int64 Bytes)
{
    const int64 Payload = Bytes - PageHeaderBytes;
    return Payload >= IntentsPerPage * IntentBytes && Payload <= MaxMigrationPageIntents * IntentBytes
        && Payload % (IntentsPerPage * IntentBytes) == 0;
}

FString PageSlot(const FString& Prefix, const FString& Hash, int32 Copy)
{
    return Prefix + TEXT("_H_") + Hash + (Copy == 0 ? TEXT("_A") : TEXT("_B"));
}

bool HasPageHash(const TArray<uint8>& Bytes, const FString& Hash)
{
    return HasValidPageLength(Bytes.Num()) && LexToString(FBlake3::HashBuffer(Bytes.GetData(), Bytes.Num())) == Hash;
}

bool ReadPageHeader(FArchive& Ar, FGuid ExpectedCampaign, FString& Previous)
{
    uint32 Magic = 0;
    FGuid Campaign;
    FBlake3Hash Predecessor;
    Ar << Magic << Campaign << Predecessor;
    Previous = Predecessor.IsZero() ? FString() : LexToString(Predecessor);
    return Magic == HistoryPageMagic && Campaign == ExpectedCampaign;
}

bool ReadPageEntries(FArchive& Ar, TMap<FGuid, FHistoryValue>& Index)
{
    if (!HasValidPageLength(Ar.TotalSize()) || Ar.Tell() != PageHeaderBytes) { return false; }
    const int32 Count = static_cast<int32>((Ar.TotalSize() - PageHeaderBytes) / IntentBytes);
    for (int32 Row = 0; Row < Count; ++Row)
    {
        uint8 Kind = 0;
        FGuid Run;
        FBlake3Hash Digest;
        Ar << Kind << Run << Digest;
        if (Kind > static_cast<uint8>(EHistoryKind::LegacyCredits) || !Run.IsValid() || Digest.IsZero() || Index.Contains(Run))
        {
            return false;
        }
        Index.Add(Run, {static_cast<EHistoryKind>(Kind), Digest});
    }
    return !Ar.IsError() && Ar.AtEnd();
}
}

FBlake3Hash HashLegacyCreditsV1(const FGirlSaviorExpeditionReceipt& Receipt)
{
    TArray<uint8> Bytes;
    FMemoryWriter Ar(Bytes, true);
    const auto Name = [&Ar](FName Id)
    {
        FString Folded = Id.GetPlainNameString().ToLower();
        int32 Number = Id.GetNumber();
        Ar << Folded << Number;
    };
    uint8 Version = 1;
    FGuid Run = Receipt.RunId;
    uint8 Outcome = static_cast<uint8>(Receipt.Outcome);
    Ar << Version << Run;
    Name(Receipt.MissionId);
    Ar << Outcome;
    Name(Receipt.ExtractedWeaponId);
    TArray<FName> MaterialIds;
    Receipt.ResourceCredits.GetKeys(MaterialIds);
    MaterialIds.Sort(FNameLexicalLess());
    int32 Count = MaterialIds.Num();
    Ar << Count;
    for (FName Id : MaterialIds)
    {
        Name(Id);
        int32 Amount = Receipt.ResourceCredits.FindChecked(Id);
        Ar << Amount;
    }
    return FBlake3::HashBuffer(Bytes.GetData(), Bytes.Num());
}

void SealHistoryPages(FGuid CampaignId, FGirlSaviorCampaignState& State, FPreparedPages& OutPages)
{
    auto& Full = State.ArchivedExpeditionIntentsV1;
    auto& Credits = State.ArchivedCreditIntentsV1;
    int32 FullRead = 0;
    int32 CreditRead = 0;
    while (int64(Full.Num() - FullRead) + Credits.Num() - CreditRead >= IntentsPerPage)
    {
        auto Page = MakeShared<FHistoryPage>();
        // Old snapshots can supply many complete batches in one pass. Ordinary play seals one batch.
        const int64 Available = int64(Full.Num() - FullRead) + Credits.Num() - CreditRead;
        const int32 Count = static_cast<int32>(FMath::Min<int64>(Available / IntentsPerPage * IntentsPerPage, MaxMigrationPageIntents));
        const int32 PageBytes = PageHeaderBytes + Count * IntentBytes;
        Page->Bytes.Reserve(PageBytes);
        FMemoryWriter Ar(Page->Bytes, true);
        uint32 Magic = HistoryPageMagic;
        FBlake3Hash Previous = State.HistoryPageRoot.IsEmpty() ? FBlake3Hash() : FBlake3Hash(FStringView(State.HistoryPageRoot));
        Ar << Magic << CampaignId << Previous;
        for (int32 Row = 0; Row < Count; ++Row)
        {
            const bool bFull = FullRead < Full.Num();
            uint8 Kind = static_cast<uint8>(bFull ? EHistoryKind::FullResult : EHistoryKind::LegacyCredits);
            auto& Entry = bFull ? Full[FullRead++] : Credits[CreditRead++];
            Ar << Kind << Entry.RunId << Entry.Digest;
        }
        check(Page->Bytes.Num() == PageBytes);
        Page->Hash = LexToString(FBlake3::HashBuffer(Page->Bytes.GetData(), Page->Bytes.Num()));
        State.HistoryPageRoot = Page->Hash;
        OutPages.Add(Page);
    }
    if (FullRead) { Full.RemoveAt(0, FullRead); }
    if (CreditRead) { Credits.RemoveAt(0, CreditRead); }
}

void MountCampaignHistory(FBank& Bank, IGirlSaviorCampaignSlotStorage& Storage, const FString& Prefix)
{
    if (Bank.Status != EBankStatus::Valid || Bank.State.HistoryPageRoot.IsEmpty())
    {
        return;
    }
    FString Hash = Bank.State.HistoryPageRoot;
    FBlake3Hash Root;
    Bank.Status = EBankStatus::Damaged;
    if (!TryLexFromString(Root, FStringView(Hash)) || Root.IsZero() || LexToString(Root) != Hash)
    {
        return;
    }
    TSet<FString> Visited;
    while (!Hash.IsEmpty())
    {
        if (Visited.Contains(Hash)) { return; }
        Visited.Add(Hash);
        bool bUnavailable = false;
        bool bRead = false;
        for (int32 Copy = 0; Copy < 2; ++Copy)
        {
            auto Slot = Storage.Read(PageSlot(Prefix, Hash, Copy));
            bUnavailable |= Slot.Status == EGirlSaviorSlotReadStatus::Unavailable;
            if (Slot.Status != EGirlSaviorSlotReadStatus::Present || !HasPageHash(Slot.Bytes, Hash)) { continue; }
            FMemoryReader Ar(Slot.Bytes, true);
            if (!ReadPageHeader(Ar, Bank.CampaignId, Hash) || !ReadPageEntries(Ar, Bank.HistoryIndex)) { return; }
            bRead = true;
            break;
        }
        if (!bRead)
        {
            Bank.Status = bUnavailable ? EBankStatus::Unavailable : EBankStatus::Damaged;
            return;
        }
    }
    const auto Overlaps = [&Bank](const auto& Entry) { return Bank.HistoryIndex.Contains(Entry.RunId); };
    const auto* Checkpoint = Bank.State.GetActiveExpeditionCheckpoint();
    if (!Bank.State.ExpeditionReceipts.ContainsByPredicate(Overlaps)
        && !Bank.State.RescueObjectiveReceipts.ContainsByPredicate(Overlaps)
        && !Bank.State.ArchivedExpeditionIntentsV1.ContainsByPredicate(Overlaps)
        && !Bank.State.ArchivedCreditIntentsV1.ContainsByPredicate(Overlaps)
        && !Bank.State.Visits.Suspended.ContainsByPredicate([&](const auto& Entry) { return Overlaps(Entry.Visit); })
        && (!Checkpoint || !Overlaps(*Checkpoint)))
    {
        Bank.Status = EBankStatus::Valid;
    }
}

bool VerifyHistoryPages(const FPreparedPages& Pages, IGirlSaviorCampaignSlotStorage& Storage,
    const FString& Prefix, bool bInstall)
{
    for (const auto& Page : Pages)
    {
        bool bHasValidCopy = false;
        for (int32 Copy = 0; Copy < 2; ++Copy)
        {
            const FString Key = PageSlot(Prefix, Page->Hash, Copy);
            auto Existing = Storage.Read(Key);
            if (Existing.Status == EGirlSaviorSlotReadStatus::Present && Existing.Bytes == Page->Bytes)
            {
                bHasValidCopy = true;
            }
            else if (bInstall)
            {
                if (Existing.Status == EGirlSaviorSlotReadStatus::Unavailable) { return false; }
                Storage.Write(Key, Page->Bytes);
                const auto Readback = Storage.Read(Key);
                if (Readback.Status != EGirlSaviorSlotReadStatus::Present || Readback.Bytes != Page->Bytes) { return false; }
                bHasValidCopy = true;
            }
            if (!bInstall && bHasValidCopy) { break; }
        }
        if (!bHasValidCopy) { return false; }
    }
    return true;
}

void IndexHistoryPages(TConstArrayView<TSharedRef<const FHistoryPage>> Pages, TMap<FGuid, FHistoryValue>& Index)
{
    for (const auto& Page : Pages)
    {
        FMemoryReader Ar(Page->Bytes, true);
        Ar.Seek(PageHeaderBytes);
        const bool bIndexed = ReadPageEntries(Ar, Index);
        check(bIndexed);
    }
}
}
