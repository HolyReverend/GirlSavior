#include "Save/GirlSaviorCampaignSaveCodec.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace
{
using namespace GirlSavior::CampaignStorage;

class FVisitArchiveTestStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    TMap<FString, TArray<uint8>> Pages;
    TSet<FString> Unavailable;

    FGirlSaviorSlotRead Read(const FString& Name) override
    {
        if (Unavailable.Contains(Name))
        {
            return {EGirlSaviorSlotReadStatus::Unavailable, {}};
        }
        if (const auto* Bytes = Pages.Find(Name))
        {
            return {EGirlSaviorSlotReadStatus::Present, *Bytes};
        }
        return {};
    }

    bool Write(const FString& Name, const TArray<uint8>& Bytes) override
    {
        Pages.Add(Name, Bytes);
        return true;
    }
};

FGirlSaviorCampaignVisits MakeReceipts(int32 Count)
{
    FGirlSaviorCampaignVisits Visits;
    const FGuid RunId = FGuid::NewGuid();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        auto& Row = Visits.Receipts.AddDefaulted_GetRef();
        Row.Generation = Index + 1;
        Row.Visit.RunId = RunId;
        Row.Visit.Number = Index + 1;
        Row.OperationId = FGuid::NewGuid();
        Row.bAcknowledged = true;
        Row.MissionLabel = TEXT("Receipt label");
        Row.Materials.Add(TEXT("TestMaterial"), Index + 1);
    }
    return Visits;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitArchiveTest, "GirlSavior.Save.Visits.ReceiptArchive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitArchiveTest::RunTest(const FString& Parameters)
{
    constexpr int32 Receipts = 193;
    const FGuid Campaign = FGuid::NewGuid();
    const FString Prefix = TEXT("VisitArchiveTest");
    const auto Original = MakeReceipts(Receipts);
    auto Inline = Original;
    FPreparedPages Pages;
    if (!TestTrue(TEXT("Prepare visit pages"), PrepareVisitArchive(Campaign, Inline, Pages))
        || !TestEqual(TEXT("Two complete archived chunks"), Pages.Num(), 2))
    {
        return false;
    }
    TestEqual(TEXT("Retain newest whole chunk and remainder inline"), Inline.Receipts.Num(), 65);

    FVisitArchiveTestStorage Storage;
    if (!TestTrue(TEXT("Publish verified redundant pages"), VerifyHistoryPages(Pages, Storage, Prefix, true)))
    {
        return false;
    }
    auto Loaded = Inline;
    bool bUnavailable = false;
    if (TestTrue(TEXT("Restore full receipt history"), RestoreVisitArchive(Campaign, Loaded, Storage, Prefix, bUnavailable))
        && TestEqual(TEXT("Full history count"), Loaded.Receipts.Num(), Receipts))
    {
        for (int32 Index = 0; Index < Receipts; ++Index)
        {
            const auto& Expected = Original.Receipts[Index];
            const auto& Actual = Loaded.Receipts[Index];
            TestEqual(TEXT("Original receipt operation"), Actual.OperationId, Expected.OperationId);
            TestEqual(TEXT("Original receipt label"), Actual.MissionLabel, Expected.MissionLabel);
            TestEqual(TEXT("Original receipt award"), Actual.Materials.FindRef(TEXT("TestMaterial")), Index + 1);
        }
    }

    const FString Base = Prefix + TEXT("_H_") + Pages[0]->Hash;
    Storage.Pages.FindChecked(Base + TEXT("_A")).Pop();
    Loaded = Inline;
    TestTrue(TEXT("Torn first copy recovers from second"), RestoreVisitArchive(Campaign, Loaded, Storage, Prefix, bUnavailable));
    TestFalse(TEXT("Recovered page is available"), bUnavailable);

    Loaded = Inline;
    TestFalse(TEXT("Reject a page from another campaign"), RestoreVisitArchive(FGuid::NewGuid(), Loaded, Storage, Prefix, bUnavailable));
    TestFalse(TEXT("Wrong campaign is damage"), bUnavailable);

    auto UnknownFormat = Pages[0]->Bytes;
    UnknownFormat[0] ^= 0xFF;
    const FString UnknownHash = LexToString(FBlake3::HashBuffer(UnknownFormat.GetData(), UnknownFormat.Num()));
    Storage.Pages.Add(Prefix + TEXT("_H_") + UnknownHash + TEXT("_A"), MoveTemp(UnknownFormat));
    Loaded = Inline;
    Loaded.ReceiptPageHashes[0] = UnknownHash;
    TestFalse(TEXT("Matching hash does not admit an unknown page format"),
        RestoreVisitArchive(Campaign, Loaded, Storage, Prefix, bUnavailable));

    Loaded = Inline;
    Swap(Loaded.ReceiptPageHashes[0], Loaded.ReceiptPageHashes[1]);
    TestFalse(TEXT("Reject reversed receipt pages"), RestoreVisitArchive(Campaign, Loaded, Storage, Prefix, bUnavailable));
    TestEqual(TEXT("Failed mount preserves inline receipts"), Loaded.Receipts.Num(), 65);

    Storage.Unavailable.Add(Base + TEXT("_B"));
    Loaded = Inline;
    TestFalse(TEXT("Torn first copy and unreadable second block restore"), RestoreVisitArchive(Campaign, Loaded, Storage, Prefix, bUnavailable));
    TestTrue(TEXT("Unreadable surviving replica is unavailable"), bUnavailable);

    auto Boundary = MakeReceipts(127);
    FPreparedPages BoundaryPages;
    TestTrue(TEXT("127 receipts still fit inline"), PrepareVisitArchive(Campaign, Boundary, BoundaryPages));
    TestEqual(TEXT("No incomplete chunk is sealed"), BoundaryPages.Num(), 0);
    Boundary.Receipts.Add(MakeReceipts(128).Receipts.Last());
    TestTrue(TEXT("128 receipts seal the oldest chunk"), PrepareVisitArchive(Campaign, Boundary, BoundaryPages));
    TestEqual(TEXT("Boundary archives one page"), BoundaryPages.Num(), 1);
    TestEqual(TEXT("Boundary leaves 64 inline"), Boundary.Receipts.Num(), 64);
    return true;
}

#endif
