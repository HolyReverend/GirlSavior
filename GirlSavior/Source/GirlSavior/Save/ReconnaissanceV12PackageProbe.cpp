#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"

DEFINE_LOG_CATEGORY_STATIC(LogReconnaissanceV12PackageProbe, Log, All);

namespace
{
using namespace GirlSavior::CampaignStorage;

struct FExpectedReward
{
    FName MaterialId;
    const TCHAR* Label;
    int32 Count;
};

const FExpectedReward ExpectedRewards[] = {
    {TEXT("TwilightAlloyShard"), TEXT("Осколок сумеречного сплава"), 10},
    {TEXT("HardenedCore"), TEXT("Закалённый сердечник"), 3},
    {TEXT("BuildingMaterials"), TEXT("Стройматериалы"), 10},
    {TEXT("MountingAssembly"), TEXT("Монтажный узел"), 1},
    {TEXT("ThunderIronBolt"), TEXT("Затвор громового железа"), 1}
};

bool HasExpectedFixtureFacts(const FString& Case, const FGirlSaviorCampaignState& State)
{
    if (!State.UnlockedRegionIds.IsEmpty())
    {
        return false;
    }
    if (Case == TEXT("TableII"))
    {
        return State.CampBuildings.ExpeditionTableLevel == 2 && !State.CampConstructionPurchaseReceipts.IsEmpty();
    }
    if (Case == TEXT("ActiveRev5"))
    {
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        return Checkpoint && Checkpoint->RunId.IsValid() && Checkpoint->RecordVersion == 5
            && Checkpoint->RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
            && Checkpoint->Objective.bCompleted && Checkpoint->Objective.CurrentCount == 2
            && Checkpoint->Objective.TargetCount == 2 && Checkpoint->Reconnaissance == FGirlSaviorReconnaissanceSpec{}
            && Checkpoint->ReconnaissanceFinalGateId.IsNone();
    }

    const auto* Receipt = State.ExpeditionReceipts.FindByPredicate([&State](const auto& Entry)
    {
        return Entry.RunId == State.PendingExpeditionResultRunId;
    });
    if (!Receipt || !Receipt->bHasFullReport)
    {
        return false;
    }
    const auto& Report = Receipt->Report;
    if (Case == TEXT("WeaponUnread"))
    {
        const int32 Index = Report.Request.BagRows.IndexOfByPredicate([](const auto& Row)
        {
            return Row.MaterialId.IsNone() && Row.Find.FindKind == EGirlSaviorRunFindKind::Weapon
                && Row.Find.DefinitionId == TEXT("AssaultRifle") && Row.Find.FindInstanceId.IsValid()
                && !Row.Find.SourceId.IsNone() && !Row.DisplayName.IsEmpty();
        });
        return Report.Request.RunType == EGirlSaviorExpeditionResultRunType::Weapon
            && Receipt->ExtractedWeaponId == TEXT("AssaultRifle")
            && Report.RowResults.IsValidIndex(Index) && Report.RowResults[Index].bFindDelivered;
    }
    if (Report.Request.BagRows.Num() != UE_ARRAY_COUNT(ExpectedRewards)
        || Report.RowResults.Num() != UE_ARRAY_COUNT(ExpectedRewards))
    {
        return false;
    }
    for (const auto& Expected : ExpectedRewards)
    {
        const int32 Index = Report.Request.BagRows.IndexOfByPredicate([&Expected](const auto& Row)
        {
            return Row.MaterialId == Expected.MaterialId;
        });
        if (Index == INDEX_NONE || Report.Request.BagRows[Index].DisplayName.ToString() != Expected.Label
            || Report.Request.BagRows[Index].OriginalCount != Expected.Count
            || Report.RowResults[Index].AwardedCount != Expected.Count)
        {
            return false;
        }
    }
    return true;
}

bool CheckFixture(const FString& FixtureRoot, const FString& ExportRoot, const FString& Case, FString& OutError)
{
    const FString Directory = FPaths::Combine(FixtureRoot, Case);
    auto& Files = IFileManager::Get();
    TArray<FString> Names;
    Files.FindFiles(Names, *FPaths::Combine(Directory, TEXT("Campaign*_?.sav")), true, false);
    if (Names.Num() != 2 || FPaths::GetBaseFilename(Names[0]).LeftChop(2) != FPaths::GetBaseFilename(Names[1]).LeftChop(2)
        || !Names.ContainsByPredicate([](const FString& Name) { return Name.EndsWith(TEXT("_A.sav")); })
        || !Names.ContainsByPredicate([](const FString& Name) { return Name.EndsWith(TEXT("_B.sav")); }))
    {
        OutError = TEXT("expected one A/B fixture pair");
        return false;
    }

    FBank Banks[2];
    TArray<uint8> OriginalBytes[2];
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const FString Path = FPaths::Combine(Directory, Names[Index]);
        if (!FFileHelper::LoadFileToArray(OriginalBytes[Index], *Path))
        {
            OutError = FString::Printf(TEXT("could not load %s"), *Path);
            return false;
        }
        Banks[Index] = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, OriginalBytes[Index]});
        if (Banks[Index].Status != EBankStatus::Valid || Banks[Index].SchemaVersion != 12)
        {
            OutError = FString::Printf(TEXT("could not decode v12 %s"), *Names[Index]);
            return false;
        }
    }
    const int32 LatestIndex = Banks[0].Generation > Banks[1].Generation ? 0 : 1;
    const auto& Latest = Banks[LatestIndex];
    const auto& Older = Banks[1 - LatestIndex];
    if (Latest.CampaignId != Older.CampaignId || Latest.Generation != Older.Generation + 1
        || !HasExpectedFixtureFacts(Case, Latest.State))
    {
        OutError = TEXT("v12 generation, campaign identity, or saved facts did not match");
        return false;
    }

    FBank Upgrade = Latest;
    Upgrade.SchemaVersion = UGirlSaviorCampaignSaveGame::CurrentSchemaVersion;
    ++Upgrade.Generation;
    if (!EncodeCampaignBank(Upgrade))
    {
        OutError = TEXT("could not encode an upgraded copy");
        return false;
    }
    const auto Reopened = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Upgrade.Bytes});
    const auto* PreviousCheckpoint = Latest.State.GetActiveExpeditionCheckpoint();
    const auto* ReopenedCheckpoint = Reopened.State.GetActiveExpeditionCheckpoint();
    if (Reopened.Status != EBankStatus::Valid || Reopened.SchemaVersion != Upgrade.SchemaVersion
        || Reopened.Generation != Upgrade.Generation || Reopened.CampaignId != Latest.CampaignId
        || Reopened.State.PendingExpeditionResultRunId != Latest.State.PendingExpeditionResultRunId
        || (PreviousCheckpoint && (!ReopenedCheckpoint || !PreviousCheckpoint->MatchesIntent(*ReopenedCheckpoint)))
        || !HasExpectedFixtureFacts(Case, Reopened.State))
    {
        OutError = TEXT("upgraded copy did not preserve saved facts");
        return false;
    }
    if (!ExportRoot.IsEmpty())
    {
        const FString ExportDirectory = FPaths::Combine(ExportRoot, Case);
        const FString PeerPath = FPaths::Combine(ExportDirectory, Names[LatestIndex]);
        const FString HeadPath = FPaths::Combine(ExportDirectory, Names[1 - LatestIndex]);
        TArray<uint8> Readback;
        if (!Files.MakeDirectory(*ExportDirectory, true)
            || !FFileHelper::SaveArrayToFile(OriginalBytes[LatestIndex], *PeerPath)
            || !FFileHelper::SaveArrayToFile(Upgrade.Bytes, *HeadPath)
            || !FFileHelper::LoadFileToArray(Readback, *PeerPath) || Readback != OriginalBytes[LatestIndex]
            || !FFileHelper::LoadFileToArray(Readback, *HeadPath) || Readback != Upgrade.Bytes)
        {
            OutError = TEXT("could not export and verify the upgraded pair");
            return false;
        }
    }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        TArray<uint8> Readback;
        if (!FFileHelper::LoadFileToArray(Readback, *FPaths::Combine(Directory, Names[Index]))
            || Readback != OriginalBytes[Index])
        {
            OutError = TEXT("source bank changed during the check");
            return false;
        }
    }
    UE_LOG(LogReconnaissanceV12PackageProbe, Display,
        TEXT("20B RECONNAISSANCE V12 CASE PASS case=%s campaign=%s original_generation=%lld upgraded_generation=%lld source_bytes_unchanged=1"),
        *Case, *Latest.CampaignId.ToString(EGuidFormats::Digits), Latest.Generation, Reopened.Generation);
    return true;
}

void FinishProbe(bool bPassed, const FString& Details)
{
    UE_LOG(LogReconnaissanceV12PackageProbe, Display, TEXT("20B RECONNAISSANCE V12 RESULT %s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Details);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("ReconnaissanceV12PackageProbe"));
}

const FDelegateHandle StartReconnaissanceV12Probe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (GIsEditor || IsRunningCommandlet() || !FParse::Param(CommandLine, TEXT("GirlSaviorReconnaissanceV12Probe")))
    {
        return;
    }

    FString FixtureRoot;
    FString ExportRoot;
    const bool bExport = FParse::Value(CommandLine, TEXT("GirlSaviorReconnaissanceV13ExportDir="), ExportRoot);
    if (!FParse::Value(CommandLine, TEXT("GirlSaviorReconnaissanceV12Dir="), FixtureRoot)
        || FPaths::IsRelative(FixtureRoot) || !FPaths::CollapseRelativeDirectories(FixtureRoot)
        || !IFileManager::Get().DirectoryExists(*FixtureRoot)
        || (bExport && (FPaths::IsRelative(ExportRoot) || !FPaths::CollapseRelativeDirectories(ExportRoot)
            || FPaths::IsUnderDirectory(ExportRoot, FixtureRoot) || IFileManager::Get().DirectoryExists(*ExportRoot)
            || IFileManager::Get().FileExists(*ExportRoot))))
    {
        FinishProbe(false, TEXT("supply an absolute fixture root and, for export, a new absolute directory outside it"));
        return;
    }

    TArray<FString> Cases{TEXT("TableII"), TEXT("ActiveRev5"), TEXT("UnreadLocalizedReport")};
    if (IFileManager::Get().DirectoryExists(*FPaths::Combine(FixtureRoot, TEXT("WeaponUnread"))))
    {
        Cases.Add(TEXT("WeaponUnread"));
    }
    for (const FString& Case : Cases)
    {
        FString Error;
        if (!CheckFixture(FixtureRoot, ExportRoot, Case, Error))
        {
            FinishProbe(false, Case + TEXT(" ") + Error);
            return;
        }
    }
    FinishProbe(true, FString::Printf(TEXT("%d v12 pairs decoded and upgraded copies verified"), Cases.Num()));
});
}

#endif
