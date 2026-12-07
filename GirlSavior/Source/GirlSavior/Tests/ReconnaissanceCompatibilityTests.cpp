#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"

namespace
{
class FReconnaissanceLegacyBanks final : public IGirlSaviorCampaignSlotStorage
{
public:
    TMap<FString, TArray<uint8>> Banks;
    int32 WriteCount = 0;

    FGirlSaviorSlotRead Read(const FString& Name) override
    {
        const auto* Bytes = Banks.Find(Name);
        return Bytes ? FGirlSaviorSlotRead{EGirlSaviorSlotReadStatus::Present, *Bytes}
            : FGirlSaviorSlotRead{EGirlSaviorSlotReadStatus::Missing, {}};
    }

    bool Write(const FString& Name, const TArray<uint8>& Bytes) override
    {
        ++WriteCount;
        Banks.Add(Name, Bytes);
        return true;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorReconnaissanceV12Test,
    "GirlSavior.Save.Campaign.Reconnaissance.Compatibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorReconnaissanceV12Test::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FString Root;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorReconnaissanceV12Dir="), Root))
    {
        AddInfo(TEXT("Set GirlSaviorReconnaissanceV12Dir to run with the pinned Editor fixture pairs."));
        return true;
    }

    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestTrue(TEXT("The published Camp supplies its weapon table"), Camp && Camp->WeaponTable))
    {
        return false;
    }
    TArray<FString> Cases{TEXT("TableII"), TEXT("ActiveRev5"), TEXT("UnreadLocalizedReport")};
    if (IFileManager::Get().DirectoryExists(*FPaths::Combine(Root, TEXT("WeaponUnread"))))
    {
        Cases.Add(TEXT("WeaponUnread"));
    }
    for (const FString& Case : Cases)
    {
        const FString Directory = FPaths::Combine(Root, Case);
        TArray<FString> Names;
        IFileManager::Get().FindFiles(Names, *FPaths::Combine(Directory, TEXT("Campaign*_?.sav")), true, false);
        if (!TestEqual(Case + TEXT(" has both genuine banks"), Names.Num(), 2))
        {
            return false;
        }
        FBank Latest;
        auto Storage = MakeUnique<FReconnaissanceLegacyBanks>();
        for (const FString& Name : Names)
        {
            const FString Path = FPaths::Combine(Directory, Name);
            TArray<uint8> Original;
            if (!TestTrue(Path, FFileHelper::LoadFileToArray(Original, *Path)))
            {
                return false;
            }
            FBank Bank = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Original});
            TestEqual(Case + TEXT(" bank decodes"), Bank.Status, EBankStatus::Valid);
            Storage->Banks.Add(FString::Printf(TEXT("CampaignTest_%s_%c"), *Bank.CampaignId.ToString(EGuidFormats::Digits),
                Name.EndsWith(TEXT("_A.sav")) ? TEXT('A') : TEXT('B')), Original);
            TArray<uint8> Reopened;
            TestTrue(Case + TEXT(" read preserves physical bytes"), FFileHelper::LoadFileToArray(Reopened, *Path) && Reopened == Original);
            if (Bank.Generation > Latest.Generation)
            {
                Latest = MoveTemp(Bank);
            }
        }
        TestEqual(Case + TEXT(" verified head is v12"), Latest.SchemaVersion, 12);
        TestTrue(Case + TEXT(" starts with no discovered neighbors"), Latest.State.UnlockedRegionIds.IsEmpty());
        auto* StorageView = Storage.Get();
        auto* Save = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
        Save->SetStorageForTests(MoveTemp(Storage), Latest.CampaignId);
        FText Error;
        if (!TestEqual(Case + TEXT(" opens through the campaign subsystem"),
            Save->EnsureCampaignLoaded(*Camp->WeaponTable, Error), EGirlSaviorCampaignLoadStatus::Ready))
        {
            AddError(Error.ToString());
            return false;
        }
        TestTrue(Case + TEXT(" startup selects the same generation without a write"),
            Save->GetGeneration() == Latest.Generation && StorageView->WriteCount == 0);
        if (Case == TEXT("TableII"))
        {
            TestEqual(TEXT("Table II survives"), Latest.State.CampBuildings.ExpeditionTableLevel, 2);
        }
        else if (Case == TEXT("ActiveRev5"))
        {
            const auto* Checkpoint = Latest.State.GetActiveExpeditionCheckpoint();
            TestTrue(TEXT("Active Gathering keeps its revision, run identity and completed objective"),
                Checkpoint && Checkpoint->RecordVersion == 5 && Checkpoint->RunId.IsValid()
                && Checkpoint->Objective.bCompleted);
        }
        else if (Case == TEXT("WeaponUnread"))
        {
            const auto* Receipt = Save->GetPendingExpeditionResult();
            TestTrue(TEXT("The v12 unread weapon keeps its label, kind, source and instance"),
                Receipt && Receipt->bHasFullReport && Receipt->ExtractedWeaponId == TEXT("AssaultRifle")
                && Receipt->Report.Request.BagRows.ContainsByPredicate([](const auto& Row)
                    {
                        return Row.MaterialId.IsNone() && Row.Find.FindKind == EGirlSaviorRunFindKind::Weapon
                            && Row.Find.DefinitionId == TEXT("AssaultRifle") && Row.Find.FindInstanceId.IsValid()
                            && !Row.Find.SourceId.IsNone() && !Row.DisplayName.IsEmpty();
                    }));
        }
        else
        {
            const auto* Receipt = Latest.State.ExpeditionReceipts.FindByPredicate([&Latest](const auto& Entry)
            {
                return Entry.RunId == Latest.State.PendingExpeditionResultRunId;
            });
            TestTrue(TEXT("Unread result retains the same receipt and five localized rows"),
                Receipt && Receipt->bHasFullReport && Receipt->Report.Request.BagRows.Num() == 5
                && Receipt->Report.Request.BagRows.ContainsByPredicate([](const auto& Row)
                    { return Row.DisplayName.ToString() == TEXT("Рунный маховик") && Row.OriginalCount == 1; })
                && !Receipt->Report.Request.BagRows.ContainsByPredicate([](const auto& Row) { return Row.DisplayName.IsEmpty(); }));
            TestEqual(TEXT("Normal acknowledgement upgrades the old unread bank"),
                Save->TryAcknowledgeExpeditionResult(*Camp->WeaponTable, Latest.CampaignId,
                    Latest.State.PendingExpeditionResultRunId, Error), EGirlSaviorCampaignCommitResult::Applied);
            TestTrue(TEXT("Only one partner bank is written and the result is acknowledged"),
                StorageView->WriteCount == 1 && Save->GetGeneration() == Latest.Generation + 1
                && Save->GetPendingExpeditionResult() == nullptr);
            for (const auto& Entry : StorageView->Banks)
            {
                const FBank Written = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Entry.Value});
                if (Written.Generation == Latest.Generation + 1)
                {
                    TestTrue(TEXT("The normal acknowledgement writes a valid current-schema bank"),
                        Written.Status == EBankStatus::Valid
                        && Written.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
                        && Written.State.Warehouse.OrderIndependentCompareEqual(Latest.State.Warehouse));
                }
            }
        }
        Latest.SchemaVersion = UGirlSaviorCampaignSaveGame::CurrentSchemaVersion;
        ++Latest.Generation;
        if (TestTrue(Case + TEXT(" encodes an upgraded copy"), EncodeCampaignBank(Latest)))
        {
            const auto Reopened = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Latest.Bytes});
            TestTrue(Case + TEXT(" upgraded bank is readable"), Reopened.Status == EBankStatus::Valid
                && Reopened.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
                && Reopened.Generation == Latest.Generation);
        }
    }
    return true;
}

#endif
