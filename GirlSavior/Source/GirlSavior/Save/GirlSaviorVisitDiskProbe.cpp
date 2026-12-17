#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Containers/Ticker.h"
#include "Core/GirlSaviorMainMenu.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "Save/RuntimeExpeditionCheckpointFixture.h"

DEFINE_LOG_CATEGORY_STATIC(LogVisitDiskProbe, Log, All);

namespace
{
using ECommit = EGirlSaviorCampaignCommitResult;
constexpr int32 GatewayRoomCount = 50;
const FName RescueMission(TEXT("Rescue.Liora"));
const TMap<FName, int32> TransferMaterials{{TEXT("EchoThread"), 2}, {TEXT("PracticeStone"), 3}};
const TSet<FName> KnownMaterials{TEXT("EchoThread"), TEXT("PracticeStone")};
const FGuid SuspendOperation(0x47533535, 0x4449534b, 0, 1);

bool FinishProbe(const FString& Mode, bool bPassed, const FString& Evidence)
{
    UE_LOG(LogVisitDiskProbe, Display, TEXT("GS55_DISK_%s mode=%s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Mode, *Evidence);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("VisitDiskProbe"));
    return false;
}

bool HasIsolatedArguments(const TCHAR* CommandLine)
{
    FString Requested;
    FString ProfileText;
    FGuid Profile;
    if (!FParse::Value(CommandLine, TEXT("UserDir="), Requested) || FPaths::IsRelative(Requested)
        || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid())
    {
        return false;
    }

    Requested = FPaths::ConvertRelativePathToFull(Requested);
    FString Effective = FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir());
    FPaths::NormalizeDirectoryName(Requested);
    FPaths::NormalizeDirectoryName(Effective);
    const FString Leaf = FPaths::GetCleanFilename(Effective);
    return FPaths::IsSamePath(Requested, Effective)
        && Leaf.StartsWith(TEXT("GS55Disk-")) && Leaf.Len() > FCString::Strlen(TEXT("GS55Disk-"));
}

FString CommitEvidence(const TCHAR* Operation, ECommit Result, const FText& Error)
{
    return FString::Printf(TEXT("operation=%s result=%d detail=%s"), Operation, int32(Result), *Error.ToString());
}

bool WriteWithLostReadback(const FString& Mode, UGirlSaviorCampaignSaveSubsystem& Save,
    const UGirlSaviorCampDefinition& Camp, const FGirlSaviorExpeditionSpec& Spec)
{
    using namespace GirlSavior::ExpeditionAssembly;
    using namespace GirlSavior::ExpeditionAssembly::Tests;
    const auto* State = Save.GetCommittedCampaignState();
    if (Save.GetGeneration() != 0 || !State->Warehouse.IsEmpty()
        || State->GetActiveExpeditionCheckpoint() || !State->Visits.Suspended.IsEmpty())
    {
        return FinishProbe(Mode, false, TEXT("writer requires a fresh campaign"));
    }

    FRuntimeCheckpointFixture Fixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TryMakeRuntimeVisitFixture(GatewayRoomCount, Spec, true, false, Fixture, Diagnostics))
    {
        return FinishProbe(Mode, false, Diagnostics.Reason);
    }

    FText Error;
    FGirlSaviorVisitDoor Door;
    if (!GirlSavior::Visits::ResolveDoor(Camp, *State, RescueMission, Door, Error))
    {
        return FinishProbe(Mode, false, Error.ToString());
    }

    const FGirlSaviorVisitKey Visit{Door, Fixture.Checkpoint.RunId, 1};
    const FGirlSaviorVisitIntent Begin{Save.GetCampaignId(), Save.GetGeneration(), Visit, Fixture.Checkpoint.OperationId};
    auto Result = Save.TryBeginVisit(Camp, Begin, Fixture.Checkpoint, Fixture.Content, Error);
    if (Result != ECommit::Applied)
    {
        return FinishProbe(Mode, false, CommitEvidence(TEXT("Begin"), Result, Error));
    }

    const auto& Gateway = Fixture.EarlyCheckpoint;
    const FGirlSaviorVisitIntent Checkpoint{Save.GetCampaignId(), Save.GetGeneration(), Visit, Gateway.OperationId};
    Result = Save.TrySaveVisitCheckpoint(Camp, Checkpoint, Gateway, Error);
    if (Result != ECommit::Applied)
    {
        return FinishProbe(Mode, false, CommitEvidence(TEXT("SaveEarly"), Result, Error));
    }

    const FGirlSaviorVisitIntent Suspend{Save.GetCampaignId(), Save.GetGeneration(), Visit, SuspendOperation};
    Save.LoseNextVisitReadbackForTest();
    Result = Save.TrySuspendVisit(Camp, Suspend, Gateway, KnownMaterials, Error);
    State = Save.GetCommittedCampaignState();
    const auto* ActivePoint = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    const bool bPreserved = Save.HasUncertainWrite() && Save.GetGeneration() == Suspend.ExpectedGeneration
        && ActivePoint && ActivePoint->OperationId == Gateway.OperationId && State->Visits.Active == Visit
        && State->Warehouse.IsEmpty() && State->Visits.Suspended.IsEmpty() && !State->Visits.PendingTransfer();
    return FinishProbe(Mode, Result == ECommit::Uncertain && bPreserved, FString::Printf(
        TEXT("%s previousStatePreserved=%d campaign=%s run=%s generation=%lld"),
        *CommitEvidence(TEXT("Suspend"), Result, Error), bPreserved, *Suspend.CampaignId.ToString(),
        *Visit.RunId.ToString(), Suspend.ExpectedGeneration));
}

bool RecoverAndReplay(const FString& Mode, UGirlSaviorCampaignSaveSubsystem& Save,
    const UGirlSaviorCampDefinition& Camp, const FGirlSaviorExpeditionSpec& Spec)
{
    const auto* State = Save.GetCommittedCampaignState();
    const auto* Receipt = State->Visits.PendingTransfer();
    if (Save.HasUncertainWrite() || State->GetActiveExpeditionCheckpoint() || State->Visits.Active.RunId.IsValid()
        || State->ResumeDestination != EGirlSaviorResumeDestination::Camp || State->Visits.Suspended.Num() != 1
        || !Receipt || Receipt->OperationId != SuspendOperation || Receipt->Event != EGirlSaviorVisitEvent::Suspend
        || Receipt->bAcknowledged || Receipt->EnemyExperience != 0 || State->Progression.BankedExperience != 0
        || Receipt->Generation != Save.GetGeneration()
        || Receipt->MissionLabel != Spec.DisplayName.ToString() || !Receipt->Materials.OrderIndependentCompareEqual(TransferMaterials)
        || !State->Warehouse.OrderIndependentCompareEqual(TransferMaterials))
    {
        return FinishProbe(Mode, false, TEXT("cold campaign, warehouse or pending receipt mismatch"));
    }

    const auto& Entry = State->Visits.Suspended[0];
    if (Entry.Visit != Receipt->Visit || Entry.Visit.Door.MissionId != RescueMission || Entry.Visit.Number != 1
        || Entry.Checkpoint.Route.Rooms.Num() != GatewayRoomCount || !Entry.Checkpoint.OperationId.IsValid()
        || !Entry.Checkpoint.DepositedMaterials.OrderIndependentCompareEqual(TransferMaterials)
        || !Entry.Checkpoint.Loot.Bag.MaterialCounts.IsEmpty())
    {
        return FinishProbe(Mode, false, TEXT("cold suspended gateway mismatch"));
    }

    auto Gateway = Entry.Checkpoint;
    Gateway.DepositedMaterials.Reset();
    Gateway.Loot.Bag.MaterialCounts = TransferMaterials;
    Gateway.RecordVersion = FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion;
    const int64 Generation = Save.GetGeneration();
    const int32 ReceiptCount = State->Visits.Receipts.Num();
    const FGirlSaviorVisitIntent Replay{Save.GetCampaignId(), Generation - 1, Entry.Visit, SuspendOperation};
    const FString MissionLabel = Receipt->MissionLabel;
    FText Error;
    const auto Result = Save.TrySuspendVisit(Camp, Replay, Gateway, KnownMaterials, Error);
    State = Save.GetCommittedCampaignState();
    const auto* ReplayedReceipt = State ? State->Visits.PendingTransfer() : nullptr;
    const bool bUnchanged = State && Save.GetGeneration() == Generation && State->Visits.Receipts.Num() == ReceiptCount
        && State->Warehouse.OrderIndependentCompareEqual(TransferMaterials) && State->Progression.BankedExperience == 0
        && State->Visits.Suspended.Num() == 1
        && !State->GetActiveExpeditionCheckpoint() && ReplayedReceipt && ReplayedReceipt->MissionLabel == MissionLabel
        && ReplayedReceipt->OperationId == SuspendOperation;
    return FinishProbe(Mode, Result == ECommit::AlreadyApplied && bUnchanged, FString::Printf(
        TEXT("%s unchanged=%d campaign=%s run=%s generation=%lld rooms=%d EchoThread=2 PracticeStone=3 label=%s"),
        *CommitEvidence(TEXT("ReplaySuspend"), Result, Error), bUnchanged, *Replay.CampaignId.ToString(),
        *Replay.Visit.RunId.ToString(), Generation, GatewayRoomCount, *MissionLabel));
}

const FDelegateHandle StartVisitDiskProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    FString Mode;
    if (IsRunningCommandlet() || !FParse::Value(CommandLine, TEXT("GS55Disk="), Mode))
    {
        return;
    }
    if ((Mode != TEXT("Lost") && Mode != TEXT("Recover")) || !HasIsolatedArguments(CommandLine))
    {
        FinishProbe(Mode, false, TEXT("invalid arguments or non-isolated user directory"));
        return;
    }

    const double Deadline = FPlatformTime::Seconds() + 30.0;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Mode, Deadline](float)
    {
        if (FPlatformTime::Seconds() > Deadline)
        {
            return FinishProbe(Mode, false, TEXT("timed out waiting for the main menu campaign"));
        }

        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            auto* World = Context.World();
            if (!World || !GirlSavior::MainMenu::IsMenuWorld(*World)
                || !Cast<AGirlSaviorMainMenuPlayerController>(World->GetFirstPlayerController()))
            {
                continue;
            }

            auto* Instance = World->GetGameInstance();
            auto* Save = Instance ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            if (!Save || !Save->GetCommittedCampaignState())
            {
                continue;
            }

            const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
                TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
            FGirlSaviorExpeditionSpec Spec;
            FText Error;
            if (!Save->UsesIsolatedCampaignStorage() || !Save->GetCampaignId().IsValid()
                || !Camp || !Camp->ResolveExpedition(RescueMission, Spec, Error))
            {
                return FinishProbe(Mode, false, FString::Printf(TEXT("isolated campaign or mission unavailable %s"),
                    *Error.ToString()));
            }

            return Mode == TEXT("Lost") ? WriteWithLostReadback(Mode, *Save, *Camp, Spec)
                : RecoverAndReplay(Mode, *Save, *Camp, Spec);
        }
        return true;
    }));
});
}

#endif
