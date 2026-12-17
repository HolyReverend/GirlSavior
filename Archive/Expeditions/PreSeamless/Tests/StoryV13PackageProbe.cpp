#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT && WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryV13PackageProbe, Log, All);

namespace
{
using namespace GirlSavior::CampaignStorage;

struct FStoryV13Fixture
{
    const TCHAR* Directory;
    int64 Generation;
    bool bHasActiveExpedition;
    TOptional<EGirlSaviorExpeditionResultRunType> PendingResultType;
};

const FStoryV13Fixture StoryV13Fixtures[] = {
    {TEXT("RescuedCamp"), 16, false, {}},
    {TEXT("ActiveExpedition"), 36, true, {}},
    {TEXT("UnreadResult"), 15, false, EGirlSaviorExpeditionResultRunType::HeroineRescue},
    {TEXT("UnreadReconnaissance"), 38, false, EGirlSaviorExpeditionResultRunType::Reconnaissance}
};

const TCHAR* const StoryFixtureBankNames[] = {
    TEXT("CampaignTest_235E645C58C14144BC983089929C5574_A.sav"),
    TEXT("CampaignTest_235E645C58C14144BC983089929C5574_B.sav")
};

bool HasLocalizedLabel(const FString& Label)
{
    for (const TCHAR Character : Label)
    {
        if (Character >= 0x0400 && Character <= 0x04FF)
        {
            return true;
        }
    }
    return false;
}

bool HasExpectedStoryV13Facts(const FStoryV13Fixture& Fixture, const FGirlSaviorCampaignState& State)
{
    if (!State.RescuedHeroineIds.Contains(TEXT("Liora")) || State.RescueObjectiveReceipts.IsEmpty())
    {
        return false;
    }

    const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
    if (Fixture.bHasActiveExpedition)
    {
        return State.ResumeDestination == EGirlSaviorResumeDestination::Expedition && Checkpoint
            && Checkpoint->RecordVersion == FGirlSaviorExpeditionCheckpoint::ReconnaissanceRecordVersion
            && Checkpoint->RunId.IsValid()
            && Checkpoint->Marker.MarkerId == TEXT("Reconnaissance.Borderland.Marker.First")
            && Checkpoint->RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
            && Checkpoint->Objective.CurrentCount == 1 && Checkpoint->Objective.TargetCount == 2
            && !Checkpoint->Objective.bCompleted && !State.PendingExpeditionResultRunId.IsValid();
    }
    if (State.ResumeDestination != EGirlSaviorResumeDestination::Camp || Checkpoint)
    {
        return false;
    }
    if (!Fixture.PendingResultType.IsSet())
    {
        return !State.PendingExpeditionResultRunId.IsValid();
    }

    const auto* Receipt = State.ExpeditionReceipts.FindByPredicate([&State](const auto& Entry)
    {
        return Entry.RunId == State.PendingExpeditionResultRunId;
    });
    if (!Receipt || !Receipt->bHasFullReport || Receipt->Outcome != EGirlSaviorExpeditionOutcome::Extracted)
    {
        return false;
    }
    const auto& Report = Receipt->Report;
    if (Report.Request.RunType != Fixture.PendingResultType.GetValue() || !Report.Request.Objective.bCompleted
        || !Report.Request.BagRows.ContainsByPredicate([](const auto& Row) { return HasLocalizedLabel(Row.DisplayName.ToString()); }))
    {
        return false;
    }

    return Report.Request.RunType != EGirlSaviorExpeditionResultRunType::Reconnaissance
        || (Report.NewlyUnlockedRegionId == TEXT("Abyss.Borderland") && State.UnlockedRegionIds.Contains(TEXT("Abyss.Borderland")));
}

bool HasSameSavedReport(const FGirlSaviorExpeditionReceipt& Before, const FGirlSaviorExpeditionReceipt& After)
{
    if (Before.RunId != After.RunId || Before.MissionId != After.MissionId || Before.Outcome != After.Outcome
        || Before.ExtractedWeaponId != After.ExtractedWeaponId || Before.bHasFullReport != After.bHasFullReport
        || !Before.ResourceCredits.OrderIndependentCompareEqual(After.ResourceCredits))
    {
        return false;
    }
    if (!Before.bHasFullReport)
    {
        return true;
    }

    const auto& OldReport = Before.Report;
    const auto& NewReport = After.Report;
    if (!HaveSameExpeditionIntent(OldReport.Request, NewReport.Request)
        || OldReport.Request.MissionName.ToString() != NewReport.Request.MissionName.ToString()
        || OldReport.Request.DeathCause.ToString() != NewReport.Request.DeathCause.ToString()
        || OldReport.RowResults != NewReport.RowResults || OldReport.NewlyUnlockedWeaponId != NewReport.NewlyUnlockedWeaponId
        || OldReport.NewlyUnlockedRegionId != NewReport.NewlyUnlockedRegionId || OldReport.LevelBefore != NewReport.LevelBefore
        || OldReport.LevelAfter != NewReport.LevelAfter || OldReport.Request.BagRows.Num() != NewReport.Request.BagRows.Num())
    {
        return false;
    }
    for (int32 Index = 0; Index < OldReport.Request.BagRows.Num(); ++Index)
    {
        if (OldReport.Request.BagRows[Index].DisplayName.ToString() != NewReport.Request.BagRows[Index].DisplayName.ToString())
        {
            return false;
        }
    }
    return true;
}

bool HasSameNonStoryProgress(const FGirlSaviorCampaignState& Before, const FGirlSaviorCampaignState& After)
{
    const auto* OldCheckpoint = Before.GetActiveExpeditionCheckpoint();
    const auto* NewCheckpoint = After.GetActiveExpeditionCheckpoint();
    if (Before.ResumeDestination != After.ResumeDestination || Before.PendingExpeditionResultRunId != After.PendingExpeditionResultRunId
        || (OldCheckpoint ? !NewCheckpoint || !OldCheckpoint->MatchesIntent(*NewCheckpoint) : NewCheckpoint != nullptr)
        || Before.RescuedHeroineIds != After.RescuedHeroineIds || Before.RescueObjectiveReceipts != After.RescueObjectiveReceipts
        || Before.UnlockedWeaponIds != After.UnlockedWeaponIds || Before.ConfirmedLoadout != After.ConfirmedLoadout
        || Before.UnlockedRegionIds != After.UnlockedRegionIds || !Before.Warehouse.OrderIndependentCompareEqual(After.Warehouse)
        || Before.CampBuildings.ExpeditionTableLevel != After.CampBuildings.ExpeditionTableLevel
        || Before.CampBuildings.LivingShelterLevel != After.CampBuildings.LivingShelterLevel
        || Before.CampConstructionPurchaseReceipts.Num() != After.CampConstructionPurchaseReceipts.Num()
        || Before.Progression.BankedExperience != After.Progression.BankedExperience
        || Before.Progression.LioraChainLightningRank != After.Progression.LioraChainLightningRank
        || Before.Progression.LioraStaticTraceRank != After.Progression.LioraStaticTraceRank
        || Before.HistoryPageRoot != After.HistoryPageRoot || Before.ExpeditionReceipts.Num() != After.ExpeditionReceipts.Num())
    {
        return false;
    }

    for (int32 Index = 0; Index < Before.CampConstructionPurchaseReceipts.Num(); ++Index)
    {
        if (!Before.CampConstructionPurchaseReceipts[Index].HasSameIntent(After.CampConstructionPurchaseReceipts[Index]))
        {
            return false;
        }
    }
    for (int32 Index = 0; Index < Before.ExpeditionReceipts.Num(); ++Index)
    {
        if (!HasSameSavedReport(Before.ExpeditionReceipts[Index], After.ExpeditionReceipts[Index]))
        {
            return false;
        }
    }
    return true;
}

class FStoryV13PackageStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    explicit FStoryV13PackageStorage(const FString& InDirectory) : Directory(InDirectory) {}

    virtual FGirlSaviorSlotRead Read(const FString& Slot) override
    {
        const FString Path = Directory / (Slot + TEXT(".sav"));
        if (!IFileManager::Get().FileExists(*Path))
        {
            return {};
        }
        FGirlSaviorSlotRead Result;
        Result.Status = FFileHelper::LoadFileToArray(Result.Bytes, *Path)
            ? EGirlSaviorSlotReadStatus::Present : EGirlSaviorSlotReadStatus::Unavailable;
        return Result;
    }

    virtual bool Write(const FString& Slot, const TArray<uint8>& Bytes) override
    {
        return FFileHelper::SaveArrayToFile(Bytes, *(Directory / (Slot + TEXT(".sav"))));
    }

private:
    FString Directory;
};

bool WriteAndReopenPackagedStory(const FString& Directory, const FBank& Original,
    const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, const FName ReadLine, FString& OutError)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!Camp || !Camp->WeaponTable || !Camp->VisualNovelCatalog)
    {
        OutError = TEXT("packaged Camp has no story data");
        return false;
    }
    FGuid Namespace;
    FGuid::ParseExact(TEXT("235E645C58C14144BC983089929C5574"), EGuidFormats::Digits, Namespace);
    const auto OpenFixture = [&Directory, Namespace]()
    {
        auto* Save = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
        Save->SetStorageForTests(MakeUnique<FStoryV13PackageStorage>(Directory), Namespace);
        return Save;
    };
    auto* Save = OpenFixture();
    FText Error;
    const FName ReadLineIds[] = {ReadLine};
    if (Save->EnsureCampaignLoaded(*Camp->WeaponTable, Error) != EGirlSaviorCampaignLoadStatus::Ready
        || Save->GetGeneration() != Original.Generation
        || Save->TrySaveStoryCheckpoint(*Camp, Original.CampaignId, ExpectedCheckpoint, {}, ReadLineIds, Error)
            != EGirlSaviorCampaignCommitResult::Applied)
    {
        OutError = TEXT("packaged subsystem could not migrate and save the scene: ") + Error.ToString();
        return false;
    }
    auto* Reopened = OpenFixture();
    if (Reopened->EnsureCampaignLoaded(*Camp->WeaponTable, Error) != EGirlSaviorCampaignLoadStatus::Ready)
    {
        OutError = TEXT("packaged subsystem could not reopen the committed scene: ") + Error.ToString();
        return false;
    }
    const auto& Story = Reopened->GetCommittedCampaignState()->Story;
    FGirlSaviorDialogueRunner Runner;
    if (Reopened->GetGeneration() != Original.Generation + 1 || Story.Checkpoint != ExpectedCheckpoint
        || !Story.HasReadLine(ExpectedCheckpoint.SceneId, ReadLine)
        || Story.Checkpoint.RestoreDialogue(*Camp->VisualNovelCatalog, Runner, OutError)
            != EGirlSaviorDialogueRestoreResult::Restored
        || Runner.GetCurrentLineId() != ExpectedCheckpoint.CurrentLineId
        || Runner.GetSelectedChoiceIds() != ExpectedCheckpoint.SelectedChoiceIds)
    {
        OutError = TEXT("packaged subsystem did not restore the expected line and choices: ") + OutError;
        return false;
    }
    return true;
}

bool CheckStoryV13Fixture(const FString& FixtureRoot, const FString& ExportRoot, const FStoryV13Fixture& Fixture,
    FString& OutError)
{
    const FString SourceDirectory = FPaths::Combine(FixtureRoot, Fixture.Directory);
    const auto& BankNames = StoryFixtureBankNames;
    auto& Files = IFileManager::Get();
    FBank Banks[2];
    TArray<uint8> OriginalBytes[2];
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Banks); ++Index)
    {
        const FString Path = FPaths::Combine(SourceDirectory, BankNames[Index]);
        const int64 Size = Files.FileSize(*Path);
        if (Size < CampaignHeaderBytes || Size > MaxCampaignSlotBytes || !FFileHelper::LoadFileToArray(OriginalBytes[Index], *Path))
        {
            OutError = FString::Printf(TEXT("invalid size or unable to read %s"), *Path);
            return false;
        }

        Banks[Index] = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, OriginalBytes[Index]});
        if (Banks[Index].Status != EBankStatus::Valid || Banks[Index].SchemaVersion != 13 || !Banks[Index].State.Story.IsEmpty())
        {
            OutError = FString::Printf(TEXT("could not open genuine v13 bank with default story state %s"), BankNames[Index]);
            return false;
        }
    }
    const int32 CurrentIndex = Banks[0].Generation > Banks[1].Generation ? 0 : 1;
    const auto& Current = Banks[CurrentIndex];
    const auto& Partner = Banks[1 - CurrentIndex];
    if (Current.CampaignId.ToString(EGuidFormats::Digits) != TEXT("BB677E554489DA0E565E239A7C51E255")
        || Current.CampaignId != Partner.CampaignId || Current.Generation != Fixture.Generation
        || Partner.Generation != Fixture.Generation - 1 || !HasExpectedStoryV13Facts(Fixture, Current.State))
    {
        OutError = TEXT("v13 campaign identity, generation or saved facts did not match");
        return false;
    }

    FBank Upgrade = Current;
    ++Upgrade.Generation;
    const bool bUseStoryTransaction = !Fixture.bHasActiveExpedition && !Fixture.PendingResultType.IsSet();
    const FName StoryScene(TEXT("C01_M01"));
    const FName ReadLine(TEXT("C01_M01_Liora_D03"));
    auto& Story = Upgrade.State.Story;
    Story.Checkpoint.SceneId = StoryScene;
    Story.Checkpoint.CurrentLineId = TEXT("C01_M01_Liora_D07");
    Story.Checkpoint.SelectedChoiceIds.Add(TEXT("C01_M01_Hero_D05"));
    Story.Checkpoint.bLioraRescued = true;
    Story.MergeReadLines(StoryScene, MakeArrayView(&ReadLine, 1));

    const FString ExportDirectory = FPaths::Combine(ExportRoot, Fixture.Directory);
    if (!Files.MakeDirectory(*ExportDirectory, true))
    {
        OutError = FString::Printf(TEXT("could not create export directory %s"), *ExportDirectory);
        return false;
    }
    if (bUseStoryTransaction)
    {
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Banks); ++Index)
        {
            if (!FFileHelper::SaveArrayToFile(OriginalBytes[Index], *(ExportDirectory / BankNames[Index])))
            {
                OutError = TEXT("could not copy the v13 bank into the packaged transaction fixture");
                return false;
            }
        }
        if (!WriteAndReopenPackagedStory(ExportDirectory, Current, Story.Checkpoint, ReadLine, OutError))
        {
            return false;
        }
        if (!FFileHelper::LoadFileToArray(Upgrade.Bytes, *(ExportDirectory / BankNames[1 - CurrentIndex])))
        {
            OutError = TEXT("could not read back the partner after packaged story commit");
            return false;
        }
    }
    else if (!EncodeCampaignBank(Upgrade))
    {
        OutError = TEXT("could not encode an upgraded copy");
        return false;
    }
    const auto Reopened = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Upgrade.Bytes});
    if (Reopened.Status != EBankStatus::Valid || Reopened.SchemaVersion != UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
        || Reopened.CampaignId != Current.CampaignId || Reopened.Generation != Upgrade.Generation
        || !HasSameNonStoryProgress(Current.State, Reopened.State) || !HasExpectedStoryV13Facts(Fixture, Reopened.State)
        || Reopened.State.Story.Checkpoint != Story.Checkpoint || !Reopened.State.Story.HasReadLine(StoryScene, ReadLine)
        || Reopened.State.Story.HasCompletedScene(StoryScene))
    {
        OutError = TEXT("upgraded copy did not preserve the expected campaign and story progress");
        return false;
    }

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Banks); ++Index)
    {
        const FString ExportPath = FPaths::Combine(ExportDirectory, BankNames[Index]);
        const auto& ExportBytes = Index == CurrentIndex ? OriginalBytes[Index] : Upgrade.Bytes;
        TArray<uint8> Readback;
        if ((!bUseStoryTransaction && (Files.FileExists(*ExportPath) || !FFileHelper::SaveArrayToFile(ExportBytes, *ExportPath)))
            || !FFileHelper::LoadFileToArray(Readback, *ExportPath) || Readback != ExportBytes)
        {
            OutError = FString::Printf(TEXT("could not export and verify %s"), *ExportPath);
            return false;
        }
        if (!FFileHelper::LoadFileToArray(Readback, *FPaths::Combine(SourceDirectory, BankNames[Index]))
            || Readback != OriginalBytes[Index])
        {
            OutError = TEXT("source bank changed during the check");
            return false;
        }
    }
    UE_LOG(LogStoryV13PackageProbe, Display,
        TEXT("21B STORY V13 CASE PASS case=%s original_generation=%lld upgraded_generation=%lld story_transaction=%d source_bytes_unchanged=1"),
        Fixture.Directory, Current.Generation, Reopened.Generation, bUseStoryTransaction);
    return true;
}

void FinishStoryV13Probe(bool bPassed, const FString& Details)
{
    UE_LOG(LogStoryV13PackageProbe, Display, TEXT("21B STORY V13 RESULT %s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Details);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("StoryV13PackageProbe"));
}

const FDelegateHandle StartStoryV13Probe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (GIsEditor || IsRunningCommandlet() || !FParse::Param(CommandLine, TEXT("GirlSaviorStoryV13Probe")))
    {
        return;
    }

    auto& Files = IFileManager::Get();
    FString FixtureRoot;
    FString ExportRoot;
    if (!FParse::Value(CommandLine, TEXT("GirlSaviorStoryV13Dir="), FixtureRoot)
        || !FParse::Value(CommandLine, TEXT("GirlSaviorStoryV14Export="), ExportRoot))
    {
        FinishStoryV13Probe(false, TEXT("supply GirlSaviorStoryV13Dir and GirlSaviorStoryV14Export"));
        return;
    }
    FPaths::NormalizeDirectoryName(FixtureRoot);
    FPaths::NormalizeDirectoryName(ExportRoot);
    if (FPaths::IsRelative(FixtureRoot) || !FPaths::CollapseRelativeDirectories(FixtureRoot) || !Files.DirectoryExists(*FixtureRoot)
        || FPaths::IsRelative(ExportRoot) || !FPaths::CollapseRelativeDirectories(ExportRoot)
        || FPaths::IsUnderDirectory(ExportRoot, FixtureRoot) || Files.DirectoryExists(*ExportRoot) || Files.FileExists(*ExportRoot))
    {
        FinishStoryV13Probe(false, TEXT("supply an absolute fixture root and a new absolute export directory outside it"));
        return;
    }

    for (const FStoryV13Fixture& Fixture : StoryV13Fixtures)
    {
        FString Error;
        if (!CheckStoryV13Fixture(FixtureRoot, ExportRoot, Fixture, Error))
        {
            FinishStoryV13Probe(false, FString::Printf(TEXT("case=%s %s"), Fixture.Directory, *Error));
            return;
        }
    }
    FinishStoryV13Probe(true, FString::Printf(TEXT("%d Win64 v13 pairs decoded and v14 copies verified"),
        static_cast<int32>(UE_ARRAY_COUNT(StoryV13Fixtures))));
});

bool HasSameLegacyStory(const FGirlSaviorCampaignStoryState& Before, const FGirlSaviorCampaignStoryState& After)
{
    if (Before.Checkpoint != After.Checkpoint || Before.Completions != After.Completions
        || Before.ReadMarksBySceneId.Num() != After.ReadMarksBySceneId.Num() || After.HasRelationshipProgress())
    {
        return false;
    }

    for (const auto& Scene : Before.ReadMarksBySceneId)
    {
        const auto* Marks = After.ReadMarksBySceneId.Find(Scene.Key);
        if (!Marks || Marks->LineIds != Scene.Value.LineIds)
        {
            return false;
        }
    }
    return true;
}

bool CheckRelationshipDraftFixture(const FString& FixtureRoot, const FString& ExportRoot, const FStoryV13Fixture& Fixture,
    int32 SourceSchema, FString& OutError)
{
    const FString SourceDirectory = FixtureRoot / Fixture.Directory;
    const FString ExportDirectory = ExportRoot / Fixture.Directory;
    auto& Files = IFileManager::Get();
    FBank Banks[UE_ARRAY_COUNT(StoryFixtureBankNames)];
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Banks); ++Index)
    {
        const FString Path = SourceDirectory / StoryFixtureBankNames[Index];
        const int64 Size = Files.FileSize(*Path);
        FGirlSaviorSlotRead Slot;
        if (Size < CampaignHeaderBytes || Size > MaxCampaignSlotBytes || !FFileHelper::LoadFileToArray(Slot.Bytes, *Path))
        {
            OutError = FString::Printf(TEXT("invalid size or unable to read %s"), *Path);
            return false;
        }
        Slot.Status = EGirlSaviorSlotReadStatus::Present;
        Banks[Index] = DecodeCampaignBank(MoveTemp(Slot));
        if (Banks[Index].Status != EBankStatus::Valid
            || (Banks[Index].SchemaVersion != SourceSchema - 1 && Banks[Index].SchemaVersion != SourceSchema))
        {
            OutError = FString::Printf(TEXT("could not open genuine v%d/v%d bank %s"), SourceSchema - 1, SourceSchema, *Path);
            return false;
        }
    }

    const int32 CurrentIndex = Banks[0].Generation > Banks[1].Generation ? 0 : 1;
    const auto& Current = Banks[CurrentIndex];
    const auto& Partner = Banks[1 - CurrentIndex];
    const auto& Story = Current.State.Story;
    const FName IntroScene(TEXT("C01_M01"));
    const FName IntroReadLine(TEXT("C01_M01_Liora_D03"));
    FGirlSaviorStoryCheckpoint ExpectedDraft;
    ExpectedDraft.SceneId = IntroScene;
    ExpectedDraft.CurrentLineId = TEXT("C01_M01_Liora_D07");
    ExpectedDraft.SelectedChoiceIds.Add(TEXT("C01_M01_Hero_D05"));
    ExpectedDraft.bLioraRescued = true;
    const int64 ExpectedGeneration = Fixture.Generation + (SourceSchema - 13);
    if (Current.SchemaVersion != SourceSchema || Current.CampaignId.ToString(EGuidFormats::Digits) != TEXT("BB677E554489DA0E565E239A7C51E255")
        || Current.CampaignId != Partner.CampaignId || Current.Generation != ExpectedGeneration
        || Partner.Generation + 1 != ExpectedGeneration || !HasExpectedStoryV13Facts(Fixture, Current.State)
        || Story.Checkpoint != ExpectedDraft || !Story.HasReadLine(IntroScene, IntroReadLine)
        || !Story.Completions.IsEmpty() || Story.HasRelationshipProgress())
    {
        OutError = TEXT("campaign identity, generation, gameplay or saved story facts did not match");
        return false;
    }

    FBank Upgrade = Current;
    ++Upgrade.Generation;
    if (!EncodeCampaignBank(Upgrade) || !Files.MakeDirectory(*ExportDirectory, true))
    {
        OutError = TEXT("could not encode the upgrade or create its export directory");
        return false;
    }

    FBank Reopened;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Banks); ++Index)
    {
        const FString SourcePath = SourceDirectory / StoryFixtureBankNames[Index];
        const FString ExportPath = ExportDirectory / StoryFixtureBankNames[Index];
        const auto& ExportBytes = Index == CurrentIndex ? Current.Bytes : Upgrade.Bytes;
        FGirlSaviorSlotRead Readback;
        if (Files.FileExists(*ExportPath) || !FFileHelper::SaveArrayToFile(ExportBytes, *ExportPath)
            || !FFileHelper::LoadFileToArray(Readback.Bytes, *ExportPath) || Readback.Bytes != ExportBytes)
        {
            OutError = FString::Printf(TEXT("could not export and verify %s"), *ExportPath);
            return false;
        }
        if (Index != CurrentIndex)
        {
            Readback.Status = EGirlSaviorSlotReadStatus::Present;
            Reopened = DecodeCampaignBank(MoveTemp(Readback));
        }
        if (!FFileHelper::LoadFileToArray(Readback.Bytes, *SourcePath) || Readback.Bytes != Banks[Index].Bytes)
        {
            OutError = FString::Printf(TEXT("source bank changed during the check: %s"), *SourcePath);
            return false;
        }
    }

    if (Reopened.Status != EBankStatus::Valid || Reopened.SchemaVersion != UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
        || Reopened.CampaignId != Current.CampaignId || Reopened.Generation != Upgrade.Generation
        || !HasSameLegacyStory(Story, Reopened.State.Story) || !HasSameNonStoryProgress(Current.State, Reopened.State)
        || !HasExpectedStoryV13Facts(Fixture, Reopened.State))
    {
        OutError = TEXT("the current-schema partner did not preserve the expected campaign and story progress");
        return false;
    }

    UE_LOG(LogStoryV13PackageProbe, Display,
        TEXT("RELATIONSHIP DRAFT CASE PASS case=%s original_schema=%d upgraded_schema=%d original_generation=%lld upgraded_generation=%lld source_bytes_unchanged=1"),
        Fixture.Directory, SourceSchema, Reopened.SchemaVersion, Current.Generation, Reopened.Generation);
    return true;
}

void FinishRelationshipsV14Probe(bool bPassed, const FString& Details)
{
    UE_LOG(LogStoryV13PackageProbe, Display, TEXT("22A RELATIONSHIPS V14 RESULT %s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Details);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("RelationshipsV14PackageProbe"));
}

const FDelegateHandle StartRelationshipsV14Probe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    const bool bPersonalRequests = FParse::Param(CommandLine, TEXT("GirlSaviorPersonalRequestsV15Probe"));
    if (GIsEditor || IsRunningCommandlet()
        || (!bPersonalRequests && !FParse::Param(CommandLine, TEXT("GirlSaviorRelationshipsV14Probe"))))
    {
        return;
    }

    FString FixtureRoot;
    FString ExportRoot;
    const TCHAR* FixtureArg = bPersonalRequests ? TEXT("GirlSaviorPersonalRequestsV15Dir=") : TEXT("GirlSaviorRelationshipsV14Dir=");
    const TCHAR* ExportArg = bPersonalRequests ? TEXT("GirlSaviorPersonalRequestsV16Export=") : TEXT("GirlSaviorRelationshipsV15Export=");
    if (!FParse::Value(CommandLine, FixtureArg, FixtureRoot) || !FParse::Value(CommandLine, ExportArg, ExportRoot))
    {
        FinishRelationshipsV14Probe(false, FString::Printf(TEXT("supply %s and %s"), FixtureArg, ExportArg));
        return;
    }

    FPaths::NormalizeDirectoryName(FixtureRoot);
    FPaths::NormalizeDirectoryName(ExportRoot);
    auto& Files = IFileManager::Get();
    if (FPaths::IsRelative(FixtureRoot) || !FPaths::CollapseRelativeDirectories(FixtureRoot) || !Files.DirectoryExists(*FixtureRoot)
        || FPaths::IsRelative(ExportRoot) || !FPaths::CollapseRelativeDirectories(ExportRoot)
        || FPaths::IsUnderDirectory(ExportRoot, FixtureRoot) || Files.DirectoryExists(*ExportRoot) || Files.FileExists(*ExportRoot))
    {
        FinishRelationshipsV14Probe(false, TEXT("supply an absolute fixture root and a new absolute export directory outside it"));
        return;
    }

    const int32 SourceSchema = bPersonalRequests ? 15 : 14;
    for (const FStoryV13Fixture& Fixture : StoryV13Fixtures)
    {
        FString Error;
        if (!CheckRelationshipDraftFixture(FixtureRoot, ExportRoot, Fixture, SourceSchema, Error))
        {
            FinishRelationshipsV14Probe(false, FString::Printf(TEXT("case=%s %s"), Fixture.Directory, *Error));
            return;
        }
    }
    FinishRelationshipsV14Probe(true, FString::Printf(TEXT("%d Win64 v%d pairs decoded and v%d partners verified"),
        static_cast<int32>(UE_ARRAY_COUNT(StoryV13Fixtures)), SourceSchema, UGirlSaviorCampaignSaveGame::CurrentSchemaVersion));
});
}

#endif
