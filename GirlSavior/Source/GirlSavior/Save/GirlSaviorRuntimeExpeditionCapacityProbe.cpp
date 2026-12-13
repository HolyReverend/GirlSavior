#include "Save/RuntimeExpeditionCheckpointFixture.h"

#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT && !WITH_EDITOR
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"

DEFINE_LOG_CATEGORY_STATIC(LogRuntimeExpeditionCapacityProbe, Log, All);

namespace
{
using namespace GirlSavior::CampaignStorage;
using namespace GirlSavior::ExpeditionAssembly;
using namespace GirlSavior::ExpeditionAssembly::Tests;

bool TryGetProbeDirectory(const TCHAR* CommandLine, FString& OutDirectory)
{
    FString RequestedUserDir;
    if (!FParse::Value(CommandLine, TEXT("UserDir="), RequestedUserDir)
        || RequestedUserDir.IsEmpty() || FPaths::IsRelative(RequestedUserDir))
    {
        return false;
    }

    FString EffectiveUserDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir());
    RequestedUserDir = FPaths::ConvertRelativePathToFull(RequestedUserDir);
    FPaths::NormalizeDirectoryName(RequestedUserDir);
    FPaths::NormalizeDirectoryName(EffectiveUserDir);
    const FString Leaf = FPaths::GetCleanFilename(EffectiveUserDir);
    if (!FPaths::IsSamePath(RequestedUserDir, EffectiveUserDir) || !Leaf.StartsWith(TEXT("GS42Capacity-"))
        || Leaf == TEXT("GS42Capacity-"))
    {
        return false;
    }
    OutDirectory = EffectiveUserDir / TEXT("GS42Capacity");
    return true;
}

void StageDeterministicProgress(FRuntimeCheckpointFixture& Fixture, int32 RoomCount)
{
    auto& Checkpoint = Fixture.Checkpoint;
    Checkpoint.RunId = FGuid(0x47533432, 0x52554E00, 0, RoomCount);
    Checkpoint.OperationId = FGuid(0x47533432, 0x4F500000, 0, RoomCount);
    Checkpoint.Loot.RunId = Checkpoint.RunId;

    auto& Route = Checkpoint.Route;
    const FName SpurRoomId = Route.Runtime.Spurs.Last().RoomIds.Last();
    auto& Room = *Route.Rooms.FindByPredicate([SpurRoomId](const auto& Row) { return Row.RoomId == SpurRoomId; });
    const auto& Incoming = *Route.Connections.FindByPredicate(
        [SpurRoomId](const auto& Link) { return Link.Second.RoomInstanceId == SpurRoomId; });
    Room.bVisited = true;
    Room.bEntryCheckpointHandled = true;
    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
    Checkpoint.Marker = {SpurRoomId, TEXT("Spur.ReturnDoor"), TEXT("ReturnDoor"), Incoming.ConnectionId, Incoming.Second.OpeningId};

    if (RoomCount == 50)
    {
        auto& BlockingPuzzle = Route.Runtime.Puzzles[0];
        BlockingPuzzle.bSolved = true;
        auto& BlockingGate = *Route.Connections.FindByPredicate([&BlockingPuzzle](const auto& Link)
            { return Link.ConnectionId == BlockingPuzzle.GateConnectionId; });
        BlockingGate.bGateOpen = true;
        auto& SidePuzzle = Route.Runtime.Puzzles[1];
        SidePuzzle.ErrorCount = 2;
        SidePuzzle.bHintUnlocked = true;
        SidePuzzle.bHintRevealed = true;
        SidePuzzle.bSolved = true;
        Checkpoint.Loot.Caches.FindChecked(SidePuzzle.CacheId).bOpened = true;
        auto& Trap = Route.Runtime.SideContent[0];
        Trap.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Active;
        Trap.MechanismStateId = TEXT("Sliding");
        Trap.PhaseRemainingSeconds = 1.75;
        auto& MiniBoss = Route.Runtime.SideContent.Last();
        MiniBoss.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Resolved;
        MiniBoss.bRewardClaimed = true;
        Checkpoint.Loot.Caches.FindChecked(MiniBoss.RewardCacheId).bOpened = true;
        auto& Campfire = Checkpoint.Campfires[0];
        Campfire.Phase = EGirlSaviorCampfirePhase::Burning;
        Campfire.BurnRemainingSeconds = 8.0;
        Campfire.FadeRemainingSeconds = 3.0;
    }
}

FBank MakeExpectedBank(const FRuntimeCheckpointFixture& Fixture, const FGirlSaviorExpeditionRouteGeometry& Geometry)
{
    FBank Expected;
    Expected.CampaignId = FGuid(0x47533432, 0x43414D50, 0, Fixture.Plan.Layout.Rooms.Num());
    Expected.Generation = 1;
    Expected.State.ResumeDestination = EGirlSaviorResumeDestination::Expedition;
    Expected.State.bHasActiveExpeditionCheckpoint = true;
    Expected.State.ActiveExpeditionCheckpoint = Fixture.Checkpoint;
    Expected.State.LatestGeneratedDepartures = {{Fixture.Checkpoint.MissionId, Fixture.Content.RegionId,
        Fixture.Checkpoint.RunId, Geometry}};
    return Expected;
}

bool TryReadBankBytes(const FString& BankPath, TArray<uint8>& OutBytes)
{
    auto& Files = IFileManager::Get();
    const int64 Size = Files.FileSize(*BankPath);
    return Size > CampaignHeaderBytes && Size <= MaxCampaignSlotBytes
        && FFileHelper::LoadFileToArray(OutBytes, *BankPath) && OutBytes.Num() == Size;
}

bool VerifyNoChangeOnDisk(const FString& BankPath, const TArray<uint8>& OriginalBytes)
{
    TArray<uint8> CurrentBytes;
    return TryReadBankBytes(BankPath, CurrentBytes) && CurrentBytes == OriginalBytes;
}

bool TryPublishNewFixtureBank(const FString& Directory, const FString& BankPath, const TArray<uint8>& Bytes)
{
    auto& Files = IFileManager::Get();
    if (Files.FileExists(*BankPath) || Files.DirectoryExists(*BankPath) || !Files.MakeDirectory(*Directory, true))
    {
        return false;
    }

    // The UE 5.9 Win64 file writer can truncate an existing path even with FILEWRITE_NoReplaceExisting.
    const FString TemporaryPath = BankPath + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
    ON_SCOPE_EXIT { Files.Delete(*TemporaryPath, false, false, true); };
    return FFileHelper::SaveArrayToFile(Bytes, *TemporaryPath)
        && Files.Move(*BankPath, *TemporaryPath, false, false, false, true);
}

bool RunCapacityProbe(const FString& Mode, int32 RoomCount, bool bInjectInvalidDependency, const FString& ProbeDirectory,
    FString& OutEvidence)
{
    const FString BankPath = ProbeDirectory / FString::Printf(TEXT("Rooms-%d.bank"), RoomCount);
    const bool bWrite = Mode == TEXT("Write");
    auto& Files = IFileManager::Get();
    FRuntimeCheckpointFixture Fixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    const bool bAdmitted = TryMakeRuntimeCheckpointFixture(RoomCount, Fixture, Diagnostics);
    if (RoomCount == 51)
    {
        OutEvidence = FString::Printf(TEXT("admitted=%d bankAbsent=%d reason=\"%s\""), bAdmitted,
            !Files.FileExists(*BankPath), *Diagnostics.Reason);
        return !bAdmitted && Diagnostics.Failure == EGirlSaviorRuntimeExpeditionFailure::Graph
            && Fixture.Checkpoint.Route.Rooms.IsEmpty() && !Files.FileExists(*BankPath) && !Files.DirectoryExists(*BankPath);
    }
    if (!bAdmitted || Fixture.Plan.Layout.Rooms.Num() != RoomCount)
    {
        OutEvidence = FString::Printf(TEXT("fixtureAdmissionFailed reason=\"%s\""), *Diagnostics.Reason);
        return false;
    }

    StageDeterministicProgress(Fixture, RoomCount);
    FBank Expected = MakeExpectedBank(Fixture, Diagnostics.Geometry);
    if (!EncodeCampaignBank(Expected))
    {
        OutEvidence = TEXT("fixtureEncodeFailed");
        return false;
    }
    if (bWrite && !TryPublishNewFixtureBank(ProbeDirectory, BankPath, Expected.Bytes))
    {
        OutEvidence = FString::Printf(TEXT("fixtureWriteFailed path=\"%s\""), *BankPath);
        return false;
    }

    TArray<uint8> OriginalBytes;
    if (!TryReadBankBytes(BankPath, OriginalBytes))
    {
        OutEvidence = FString::Printf(TEXT("fixtureReadFailed path=\"%s\""), *BankPath);
        return false;
    }
    const FBank Decoded = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, OriginalBytes});
    const auto* Checkpoint = Decoded.State.GetActiveExpeditionCheckpoint();
    if (Decoded.Status != EBankStatus::Valid || Decoded.SchemaVersion != UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
        || Decoded.CampaignId != Expected.CampaignId || Decoded.Generation != Expected.Generation
        || Decoded.State.ResumeDestination != EGirlSaviorResumeDestination::Expedition || !Checkpoint
        || Checkpoint->RecordVersion != FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion
        || !Checkpoint->MatchesIntent(Fixture.Checkpoint)
        || Decoded.State.LatestGeneratedDepartures != Expected.State.LatestGeneratedDepartures
        || OriginalBytes != Expected.Bytes)
    {
        OutEvidence = FString::Printf(TEXT("decodedFixtureMismatch status=%d schema=%d generation=%lld canonicalBytes=%d"),
            static_cast<int32>(Decoded.Status), Decoded.SchemaVersion, Decoded.Generation, OriginalBytes == Expected.Bytes);
        return false;
    }

    FGirlSaviorRuntimeExpeditionPlan Restored;
    if (bInjectInvalidDependency)
    {
        auto IncompatibleContent = Fixture.Content;
        IncompatibleContent.Modules[0].Openings[0].EntryTransformLocal.AddToTranslation(FVector(0, 0, 1));
        if (TryRestoreRuntimeExpeditionRoute(*Checkpoint, Fixture.Checkpoint.DestinationMap, IncompatibleContent, Restored, Diagnostics)
            || Diagnostics.Failure != EGirlSaviorRuntimeExpeditionFailure::Dependency || !Restored.Layout.Rooms.IsEmpty()
            || !VerifyNoChangeOnDisk(BankPath, OriginalBytes))
        {
            OutEvidence = FString::Printf(TEXT("incompatibleDependencyCheckFailed reason=\"%s\""), *Diagnostics.Reason);
            return false;
        }
    }

    if (!TryRestoreRuntimeExpeditionRoute(*Checkpoint, Fixture.Checkpoint.DestinationMap, Fixture.Content, Restored, Diagnostics))
    {
        OutEvidence = FString::Printf(TEXT("fixtureRestoreFailed reason=\"%s\""), *Diagnostics.Reason);
        return false;
    }
    const auto& Plan = Fixture.Plan;
    if (Restored.Layout.Rooms != Plan.Layout.Rooms || Restored.RoomBindings != Plan.RoomBindings
        || Restored.Layout.Connections != Plan.Layout.Connections || Restored.Layout.WallCaps != Plan.Layout.WallCaps
        || Restored.PrimaryPath != Plan.PrimaryPath || Restored.AlternatePath != Plan.AlternatePath
        || Restored.Spurs != Plan.Spurs || !(Restored.Milestones == Plan.Milestones)
        || !(Diagnostics.Geometry == Expected.State.LatestGeneratedDepartures[0].Geometry)
        || !VerifyNoChangeOnDisk(BankPath, OriginalBytes))
    {
        OutEvidence = TEXT("restoredGeometryOrBankBytesMismatch");
        return false;
    }

    OutEvidence = FString::Printf(
        TEXT("schema=%d record=%d generation=%lld bytes=%d blake3=%s campaign=%s run=%s operation=%s marker=%s markerRoom=%s ")
        TEXT("paths=%d/%d spurs=%d seams=%d caps=%d exactLayout=1 exactProgress=1 bytesPreserved=1 invalidDependencyRejected=%d recovered=%d"),
        Decoded.SchemaVersion, Checkpoint->RecordVersion, Decoded.Generation, OriginalBytes.Num(),
        *LexToString(FBlake3::HashBuffer(OriginalBytes.GetData(), OriginalBytes.Num())), *Decoded.CampaignId.ToString(),
        *Checkpoint->RunId.ToString(), *Checkpoint->OperationId.ToString(), *Checkpoint->Marker.MarkerId.ToString(),
        *Checkpoint->Marker.RoomId.ToString(), Restored.PrimaryPath.Num(), Restored.AlternatePath.Num(), Restored.Spurs.Num(),
        Restored.Layout.Connections.Num(), Restored.Layout.WallCaps.Num(), bInjectInvalidDependency, bInjectInvalidDependency);
    return true;
}

const FDelegateHandle StartCapacityProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    FString Mode;
    if (IsRunningCommandlet() || !FParse::Value(CommandLine, TEXT("GS42CapacityProbe="), Mode))
    {
        return;
    }

    int32 RoomCount = 0;
    FString ProbeDirectory;
    const bool bInjectInvalidDependency = FParse::Param(CommandLine, TEXT("GS42CapacityInvalidDependency"));
    FString Evidence = TEXT("invalid arguments; require Write or Read, rooms 32/33/50/51, and an absolute GS42Capacity-* UserDir");
    const bool bPassed = (Mode == TEXT("Write") || Mode == TEXT("Read"))
        && FParse::Value(CommandLine, TEXT("GS42CapacityRooms="), RoomCount)
        && (RoomCount == 32 || RoomCount == 33 || RoomCount == 50 || RoomCount == 51)
        && (!bInjectInvalidDependency || (Mode == TEXT("Read") && RoomCount != 51))
        && TryGetProbeDirectory(CommandLine, ProbeDirectory)
        && RunCapacityProbe(Mode, RoomCount, bInjectInvalidDependency, ProbeDirectory, Evidence);
    UE_LOG(LogRuntimeExpeditionCapacityProbe, Display, TEXT("GS42_CAPACITY_%s mode=%s rooms=%d scope=detachedFixtureBank %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Mode, RoomCount, *Evidence);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("RuntimeExpeditionCapacityProbe"));
});
}
#endif
