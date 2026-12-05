#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGatheringGenuineV10Test,
    "GirlSavior.Expeditions.ResourceGathering.Persistence.GenuineV10",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGatheringGenuineV10Test::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FString ActiveDirectory;
    FString ReportDirectory;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGatheringV10ActiveDir="), ActiveDirectory)
        || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGatheringV10ReportDir="), ReportDirectory))
    {
        AddInfo(TEXT("Supply the retained Step 17 active-checkpoint and report bank directories to run the genuine v10 check."));
        return true;
    }

    const auto ReadPair = [this](const FString& Directory, TArray<FBank>& OutBanks)
    {
        TArray<FString> BankNames;
        IFileManager::Get().FindFiles(BankNames, *FPaths::Combine(Directory, TEXT("CampaignTest_*_?.sav")), true, false);
        if (!TestEqual(TEXT("The retained profile has both physical banks"), BankNames.Num(), 2)) { return false; }
        for (const auto& BankName : BankNames)
        {
            TArray<uint8> Bytes;
            if (!TestTrue(TEXT("Read original bank bytes"), FFileHelper::LoadFileToArray(Bytes, *FPaths::Combine(Directory, BankName))))
            {
                return false;
            }
            auto Bank = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bytes)});
            if (!TestTrue(TEXT("The bank is genuine v10 and retains a campaign identity"),
                Bank.Status == EBankStatus::Valid && Bank.SchemaVersion == 10 && Bank.CampaignId.IsValid()))
            {
                return false;
            }
            OutBanks.Add(MoveTemp(Bank));
        }
        return TestEqual(TEXT("Both banks belong to the same campaign"), OutBanks[0].CampaignId, OutBanks[1].CampaignId);
    };

    TArray<FBank> ActiveBanks;
    TArray<FBank> ReportBanks;
    if (!ReadPair(ActiveDirectory, ActiveBanks) || !ReadPair(ReportDirectory, ReportBanks)) { return false; }
    for (const auto& Bank : ActiveBanks)
    {
        const auto* Checkpoint = Bank.State.GetActiveExpeditionCheckpoint();
        TestTrue(TEXT("The v10 active checkpoint loads with empty gathering fields"),
            Checkpoint && Checkpoint->RecordVersion < 5
            && Checkpoint->Loot.AppliedResourceGatheringObjectiveId.IsNone()
            && Checkpoint->ResourceGatheringObjectiveAwards.IsEmpty()
            && Checkpoint->ResourceGatheringFinalGateId.IsNone());
    }
    const auto* PendingBank = ReportBanks.FindByPredicate([](const auto& Bank)
        { return Bank.State.PendingExpeditionResultRunId.IsValid(); });
    if (!TestNotNull(TEXT("The genuine v10 report profile preserves its unread bank"), PendingBank)) { return false; }
    const auto* Receipt = PendingBank->State.ExpeditionReceipts.FindByPredicate([PendingBank](const auto& Entry)
        { return Entry.RunId == PendingBank->State.PendingExpeditionResultRunId; });
    TestTrue(TEXT("The unread rescue report retains its full report and original objective"),
        Receipt && Receipt->bHasFullReport && Receipt->Report.Request.RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue
        && Receipt->Report.Request.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::HeroineRescue);
    return true;
}

#endif
