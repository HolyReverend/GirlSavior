#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"

namespace
{
using namespace GirlSavior::CampaignStorage;

struct FStoryFixtureBanks
{
    TMap<FString, TArray<uint8>> Bytes;
    int32 Writes = 0;
};

class FStoryFixtureStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    explicit FStoryFixtureStorage(TSharedRef<FStoryFixtureBanks> InBanks) : Banks(MoveTemp(InBanks)) {}

    virtual FGirlSaviorSlotRead Read(const FString& Slot) override
    {
        const auto* Bytes = Banks->Bytes.Find(Slot);
        return Bytes ? FGirlSaviorSlotRead{EGirlSaviorSlotReadStatus::Present, *Bytes} : FGirlSaviorSlotRead{};
    }

    virtual bool Write(const FString& Slot, const TArray<uint8>& Bytes) override
    {
        ++Banks->Writes;
        Banks->Bytes.Add(Slot, Bytes);
        return true;
    }

private:
    TSharedRef<FStoryFixtureBanks> Banks;
};

bool MatchesCampaignProgress(const FGirlSaviorCampaignState& Before, const FGirlSaviorCampaignState& After)
{
    return Before.RescuedHeroineIds == After.RescuedHeroineIds
        && Before.UnlockedWeaponIds == After.UnlockedWeaponIds && Before.ConfirmedLoadout == After.ConfirmedLoadout
        && Before.Warehouse.OrderIndependentCompareEqual(After.Warehouse)
        && Before.CampBuildings.ExpeditionTableLevel == After.CampBuildings.ExpeditionTableLevel
        && Before.CampBuildings.LivingShelterLevel == After.CampBuildings.LivingShelterLevel
        && Before.CampConstructionPurchaseReceipts.Num() == After.CampConstructionPurchaseReceipts.Num()
        && Before.UnlockedRegionIds == After.UnlockedRegionIds
        && Before.Progression.BankedExperience == After.Progression.BankedExperience
        && Before.RescueObjectiveReceipts.Num() == After.RescueObjectiveReceipts.Num();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStoryV13Compatibility, "GirlSavior.Save.Campaign.StoryCompatibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStoryV13Compatibility::RunTest(const FString& Parameters)
{
    FString Root;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorStoryV13EditorDir="), Root))
    {
        AddInfo(TEXT("Use -GirlSaviorStoryV13EditorDir=<Editor fixture directory> for the pinned v13 fixtures."));
        return true;
    }
    FString Export;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorStoryV14EditorExport="), Export)
        && (!FPaths::CollapseRelativeDirectories(Export) || FPaths::IsRelative(Export)
            || IFileManager::Get().DirectoryExists(*Export)))
    {
        AddError(TEXT("The export path must be a new absolute directory."));
        return false;
    }
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestTrue(TEXT("Saved Camp and its data dependencies are available"),
        Camp && Camp->WeaponTable && Camp->VisualNovelCatalog))
    {
        return false;
    }

    for (const FString Case : {FString(TEXT("ActiveExpedition")), FString(TEXT("UnreadResult"))})
    {
        const FString CaseDir = Root / Case;
        TArray<FString> BankFiles;
        IFileManager::Get().FindFiles(BankFiles, *(CaseDir / TEXT("CampaignTest_*.sav")), true, false);
        if (!TestEqual(Case + TEXT(" has exactly two original banks"), BankFiles.Num(), 2))
        {
            return false;
        }
        const auto Banks = MakeShared<FStoryFixtureBanks>();
        FBank Latest;
        FString LatestSlot;
        for (const FString& File : BankFiles)
        {
            const FString Slot = FPaths::GetBaseFilename(File);
            auto& Bytes = Banks->Bytes.Add(Slot);
            if (!TestTrue(File + TEXT(" is readable"), FFileHelper::LoadFileToArray(Bytes, *(CaseDir / File))))
            {
                return false;
            }
            auto Bank = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bytes});
            if (!TestTrue(File + TEXT(" is a game-written v13 record without story progress"),
                Bank.SchemaVersion == 13 && Bank.Status == EBankStatus::Valid && Bank.State.Story.IsEmpty()))
            {
                return false;
            }
            if (Bank.Generation > Latest.Generation)
            {
                Latest = MoveTemp(Bank);
                LatestSlot = Slot;
            }
        }
        const auto SourceBytes = Banks->Bytes;
        FGuid Namespace;
        if (!TestTrue(Case + TEXT(" has a test namespace"),
            FGuid::ParseExact(LatestSlot.Mid(13, 32), EGuidFormats::Digits, Namespace)))
        {
            return false;
        }
        const auto OpenFixture = [&Banks, Namespace]()
        {
            auto* Save = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
            Save->SetStorageForTests(MakeUnique<FStoryFixtureStorage>(Banks), Namespace);
            return Save;
        };
        auto* Save = OpenFixture();
        FText Error;
        if (!TestEqual(Case + TEXT(" opens via the v14 campaign subsystem"),
            Save->EnsureCampaignLoaded(*Camp->WeaponTable, Error), EGirlSaviorCampaignLoadStatus::Ready))
        {
            AddError(Error.ToString());
            return false;
        }
        TestTrue(Case + TEXT(" cold open makes no writes and selects the original head"),
            Save->GetGeneration() == Latest.Generation && Banks->Writes == 0 && Save->GetCampaignId() == Latest.CampaignId);
        if (Case == TEXT("ActiveExpedition"))
        {
            const auto* Active = Save->GetCommittedCampaignState()->GetActiveExpeditionCheckpoint();
            const auto* Original = Latest.State.GetActiveExpeditionCheckpoint();
            TestTrue(TEXT("Original active expedition remains resumable"), Active && Original && Active->RunId.IsValid()
                && Active->MatchesIntent(*Original));
            FBank Upgraded = Latest;
            ++Upgraded.Generation;
            auto& Point = Upgraded.State.Story.Checkpoint;
            Point.SceneId = TEXT("C01_M01");
            Point.CurrentLineId = TEXT("C01_M01_Liora_D03");
            Point.bLioraRescued = true;
            if (!TestTrue(TEXT("The original active expedition can be encoded in v14"), EncodeCampaignBank(Upgraded)))
            {
                return false;
            }
            const auto RoundTrip = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Upgraded.Bytes)});
            const auto* Restored = RoundTrip.State.GetActiveExpeditionCheckpoint();
            TestTrue(TEXT("v14 preserves the v13 active expedition and campaign progress"),
                Active && Restored && RoundTrip.Status == EBankStatus::Valid
                && RoundTrip.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
                && Restored->MatchesIntent(*Active) && MatchesCampaignProgress(Latest.State, RoundTrip.State)
                && RoundTrip.State.Story.Checkpoint == Point);
        }
        else
        {
            const auto* Receipt = Save->GetPendingExpeditionResult();
            if (!TestTrue(TEXT("The pending v13 report still has its saved text"),
                Receipt && Receipt->bHasFullReport && !Receipt->Report.Request.BagRows.IsEmpty()
                && !Receipt->Report.Request.BagRows[0].DisplayName.IsEmpty()))
            {
                return false;
            }
            if (!TestEqual(TEXT("Normal acknowledgement makes the first v14 write"),
                Save->TryAcknowledgeExpeditionResult(*Camp->WeaponTable, Latest.CampaignId, Receipt->RunId, Error),
                EGirlSaviorCampaignCommitResult::Applied))
            {
                AddError(Error.ToString());
                return false;
            }
            TestTrue(TEXT("Acknowledgement writes only the partner and keeps campaign progress"),
                Banks->Writes == 1 && Banks->Bytes.FindRef(LatestSlot) == SourceBytes.FindRef(LatestSlot)
                && Save->GetGeneration() == Latest.Generation + 1
                && MatchesCampaignProgress(Latest.State, *Save->GetCommittedCampaignState()));

            const auto ExportBanks = [this, &Export, &Banks](const TCHAR* Kind)
            {
                if (!Export.IsEmpty())
                {
                    const FString Path = Export / Kind;
                    IFileManager::Get().MakeDirectory(*Path, true);
                    for (const auto& Entry : Banks->Bytes)
                    {
                        TestTrue(TEXT("Export compatibility bank"), FFileHelper::SaveArrayToFile(
                            Entry.Value, *(Path / (Entry.Key + TEXT(".sav")))));
                    }
                }
            };
            ExportBanks(TEXT("MixedV13V14"));
            const FName LineId(TEXT("C01_M01_Liora_D07"));
            const FName ChoiceId(TEXT("C01_M01_Hero_D05"));
            const FName ReadLineIds[] = {LineId};
            FGirlSaviorStoryCheckpoint Point;
            Point.SceneId = TEXT("C01_M01");
            Point.CurrentLineId = LineId;
            Point.SelectedChoiceIds = {ChoiceId};
            Point.bLioraRescued = true;
            if (!TestEqual(TEXT("Migrated campaign can save the introduction draft"),
                Save->TrySaveStoryCheckpoint(*Camp, Latest.CampaignId, Point, {}, ReadLineIds, Error),
                EGirlSaviorCampaignCommitResult::Applied))
            {
                AddError(Error.ToString());
                return false;
            }
            auto* Reopened = OpenFixture();
            if (!TestEqual(TEXT("Open committed v14 story from a new subsystem"),
                Reopened->EnsureCampaignLoaded(*Camp->WeaponTable, Error), EGirlSaviorCampaignLoadStatus::Ready))
            {
                return false;
            }
            const auto& Story = Reopened->GetCommittedCampaignState()->Story;
            FGirlSaviorDialogueRunner Runner;
            FString RestoreError;
            TestTrue(TEXT("v14 retains the exact line, reply draft, read mark and branch"),
                Story.Checkpoint == Point && Story.HasReadLine(Point.SceneId, LineId)
                && Story.Checkpoint.RestoreDialogue(*Camp->VisualNovelCatalog, Runner, RestoreError)
                    == EGirlSaviorDialogueRestoreResult::Restored
                && Runner.GetCurrentLineId() == LineId && Runner.GetSelectedChoiceIds() == Point.SelectedChoiceIds);
            ExportBanks(TEXT("StoryV14"));
        }

        for (const FString& File : BankFiles)
        {
            TArray<uint8> CurrentBytes;
            TestTrue(File + TEXT(" still matches the original bytes"),
                FFileHelper::LoadFileToArray(CurrentBytes, *(CaseDir / File))
                && CurrentBytes == SourceBytes.FindRef(FPaths::GetBaseFilename(File)));
        }
    }

    return !HasAnyErrors();
}

#endif
