#include "Save/RuntimeExpeditionCheckpointFixture.h"

#if WITH_DEV_AUTOMATION_TESTS || (PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT && !WITH_EDITOR)
#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorVisitRoute.h"

namespace GirlSavior::Visits::Tests
{
namespace
{
using namespace GirlSavior::CampaignStorage;
using namespace GirlSavior::ExpeditionAssembly;
using namespace GirlSavior::ExpeditionAssembly::Tests;

const TCHAR* TerminalLabel = TEXT("Вылазка · итог № 55");
const FGuid TerminalRun(0x47533535, 0x52455054, 0, 1);

FString VisitLabel(const FGirlSaviorVisitDoor& Door)
{
    return FString(TEXT("Вылазка · ")) + Door.MissionId.ToString();
}

void StageHistory(FBank& Bank)
{
    auto& State = Bank.State;
    for (int32 Index = 1; Index <= IntentsPerPage; ++Index)
    {
        FGirlSaviorExpeditionReceipt Credit;
        Credit.RunId = FGuid(0x47533535, 0x48495354, 0, Index);
        Credit.MissionId = TEXT("Capacity.History");
        Credit.ResourceCredits.Add(TEXT("PracticeStone"), 1);
        State.ArchivedCreditIntentsV1.Add({Credit.RunId, HashLegacyCreditsV1(Credit)});
    }
    SealHistoryPages(Bank.CampaignId, State, Bank.NewPages);

    auto& Receipt = State.ExpeditionReceipts.AddDefaulted_GetRef();
    Receipt.RunId = TerminalRun;
    Receipt.MissionId = TEXT("Capacity.Terminal");
    Receipt.bHasFullReport = true;
    auto& Request = Receipt.Report.Request;
    Request.RunId = Receipt.RunId;
    Request.MissionId = Receipt.MissionId;
    Request.MissionName = FText::AsCultureInvariant(TerminalLabel);
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::WeaponPickup;
    Request.Objective.ObjectiveId = TEXT("FindWeapon");
    State.PendingExpeditionResultRunId = Receipt.RunId;
}

bool VerifyBank(const FBank& Bank, FGuid CampaignId, int64 Generation, int32 DoorCount, bool bPendingTerminal)
{
    const auto& State = Bank.State;
    const auto& Visits = State.Visits;
    if (Bank.Status != EBankStatus::Valid || Bank.CampaignId != CampaignId || Bank.Generation != Generation
        || State.ResumeDestination != EGirlSaviorResumeDestination::Camp || State.GetActiveExpeditionCheckpoint()
        || Visits.Suspended.Num() != DoorCount || (Visits.PendingTransfer() != nullptr) == bPendingTerminal
        || Bank.HistoryIndex.Num() != IntentsPerPage || State.HistoryPageRoot.IsEmpty()
        || State.PendingExpeditionResultRunId != (bPendingTerminal ? TerminalRun : FGuid()) || State.ExpeditionReceipts.Num() != 1
        || State.ExpeditionReceipts[0].Report.Request.MissionName.ToString() != TerminalLabel
        || State.Warehouse.FindRef(TEXT("EchoThread")) != DoorCount * 2
        || State.Warehouse.FindRef(TEXT("PracticeStone")) != DoorCount * 3)
    {
        return false;
    }

    for (const auto& Entry : Visits.Suspended)
    {
        const auto& Point = Entry.Checkpoint;
        const auto* Receipt = Visits.FindReceipt(Entry.Visit.RunId, Entry.Visit.Number, EGirlSaviorVisitEvent::Suspend);
        if (!IsEarlyGateway(Point) || Point.Route.Rooms.Num() != 50 || Point.Combat.Enemies.Num() != 512
            || Point.Combat.Projectiles.Num() != 512 || !Point.Loot.Bag.MaterialCounts.IsEmpty()
            || !Receipt || Receipt->MissionLabel != VisitLabel(Entry.Visit.Door)
            || Receipt->Materials.FindRef(TEXT("EchoThread")) != 2 || Receipt->Materials.FindRef(TEXT("PracticeStone")) != 3)
        {
            return false;
        }
    }
    return true;
}

bool AddCapacityDoor(FBank& Bank, const FGirlSaviorVisitDoor& Door, const FGirlSaviorExpeditionSpec& Spec,
    FString& OutEvidence)
{
    FRuntimeCheckpointFixture Fixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TryMakeRuntimeVisitFixture(50, Spec, true, true, Fixture, Diagnostics))
    {
        OutEvidence = FString::Printf(TEXT("fixture=%s reason=\"%s\""), *Spec.MissionId.ToString(), *Diagnostics.Reason);
        return false;
    }
    if (!Spec.MissionId.ToString().StartsWith(TEXT("Capacity.")))
    {
        int64 Id = 0;
        for (auto& Enemy : Fixture.EarlyCheckpoint.Combat.Enemies)
        {
            auto& Attack = Enemy.Attack;
            Attack.AttackId = ++Id;
            Attack.Phase = EGirlSaviorEnemyAttackPhase::Preparation;
            Attack.Direction = FVector::ForwardVector;
            Attack.FloorPolygon.Init(FVector(10,20,0), 256);
            Attack.EliteWarningLines.Init(FVector(30,40,0), 256);
            Attack.CurrentRangesCm.Init(120.f, 256);
            Attack.LockedRangesCm.Init(120.f, 256);
            Attack.CurrentStonebreakerReachCm.Init(120.f, 256);
            Attack.LockedStonebreakerReachCm.Init(120.f, 256);
        }
        Fixture.EarlyCheckpoint.Combat.LastAttackId = Id;
    }
    if (!AppendCapacityRecord(Bank.State, Bank.CampaignId, Door, Fixture.EarlyCheckpoint, Diagnostics.Geometry, VisitLabel(Door)))
    {
        OutEvidence = FString::Printf(TEXT("append=%s"), *Door.DoorId.ToString());
        return false;
    }
    return true;
}

bool MakeRoster(const UGirlSaviorCampDefinition& Camp, TArray<FGirlSaviorExpeditionSpec>& OutSpecs,
    TArray<FGirlSaviorVisitDoor>& OutDoors, FString& OutEvidence)
{
    TArray<FName> MissionIds;
    TArray<FText> Errors;
    Camp.ExpeditionCatalog->InspectMissionIds(MissionIds, Errors);
    if (!Errors.IsEmpty() || MissionIds.IsEmpty()) { return false; }

    FGirlSaviorCampaignState Fresh;
    for (FName MissionId : MissionIds)
    {
        FText Error;
        FGirlSaviorExpeditionSpec Spec;
        FGirlSaviorVisitDoor Door;
        if (!Camp.ResolveExpedition(MissionId, Spec, Error) || !ResolveDoor(Camp, Fresh, MissionId, Door, Error))
        {
            OutEvidence = FString::Printf(TEXT("roster=%s reason=\"%s\""), *MissionId.ToString(), *Error.ToString());
            return false;
        }
        if (Spec.CanReplayForResources())
        {
            auto Owned = Fresh;
            Owned.UnlockedWeaponIds.AddUnique(Spec.RewardWeaponId);
            FGirlSaviorVisitDoor Replay;
            if (!ResolveDoor(Camp, Owned, MissionId, Replay, Error)
                || Replay.DoorId != Door.DoorId || Replay.LocationId != Door.LocationId || Replay.Mode == Door.Mode)
            {
                OutEvidence = FString::Printf(TEXT("ownedWeaponDoor=%s"), *MissionId.ToString());
                return false;
            }
        }
        if (!OutDoors.ContainsByPredicate([&Door](const auto& Existing) { return Existing.DoorId == Door.DoorId; }))
        {
            OutSpecs.Add(MoveTemp(Spec));
            OutDoors.Add(Door);
        }
    }
    return !OutDoors.IsEmpty() && OutDoors.Num() < FGirlSaviorCampaignVisits::MaxDoors;
}

bool CheckRoomBoundaries(const FGirlSaviorExpeditionSpec& Spec, FString& OutEvidence)
{
    for (int32 Rooms : {32, 33, 50, 51})
    {
        FRuntimeCheckpointFixture Fixture;
        FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
        const bool bAdmitted = TryMakeRuntimeVisitFixture(Rooms, Spec, true, false, Fixture, Diagnostics);
        if (bAdmitted != (Rooms <= 50)
            || (bAdmitted && (Fixture.Checkpoint.Route.Rooms.Num() != Rooms
                || Fixture.EarlyCheckpoint.Route.Rooms.Num() != Rooms || !IsEarlyGateway(Fixture.EarlyCheckpoint))))
        {
            OutEvidence = FString::Printf(TEXT("rooms=%d admitted=%d reason=\"%s\""), Rooms, bAdmitted, *Diagnostics.Reason);
            return false;
        }
    }
    return true;
}

bool PublishBank(FBank& Bank, IGirlSaviorCampaignSlotStorage& Storage, const FString& Prefix,
    const FString& Slot, FString& OutEvidence)
{
    if (!EncodeCampaignBank(Bank) || !VerifyHistoryPages(Bank.VisitPages, Storage, Prefix, true)
        || !VerifyHistoryPages(Bank.NewPages, Storage, Prefix, true)
        || !Storage.Write(Slot, Bank.Bytes))
    {
        OutEvidence = FString::Printf(TEXT("publishGeneration=%lld doors=%d bytes=%d"),
            Bank.Generation, Bank.State.Visits.Suspended.Num(), Bank.Bytes.Num());
        return false;
    }
    return true;
}
}

bool RunCapacityCases(IGirlSaviorCampaignSlotStorage& Storage, const FString& Prefix, FGuid CampaignId,
    bool bWrite, FString& OutEvidence)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    TArray<FGirlSaviorExpeditionSpec> Specs;
    TArray<FGirlSaviorVisitDoor> Doors;
    if (!Camp || !Camp->ExpeditionCatalog || !MakeRoster(*Camp, Specs, Doors, OutEvidence))
    {
        return false;
    }
    const FString RosterSlot = Prefix + TEXT("_A");
    const FString GrowthSlot = Prefix + TEXT("_B");
    double PublishMs = 0.0;
    const uint64 BeforeStaging = FPlatformMemory::GetStats().UsedPhysical;
    uint64 MaxStaged = BeforeStaging;
    if (bWrite)
    {
        if (Storage.Read(RosterSlot).Status != EGirlSaviorSlotReadStatus::Missing
            || Storage.Read(GrowthSlot).Status != EGirlSaviorSlotReadStatus::Missing
            || !CheckRoomBoundaries(Specs[0], OutEvidence))
        {
            return false;
        }

        FBank Bank;
        Bank.CampaignId = CampaignId;
        StageHistory(Bank);
        for (int32 Index = 0; Index < Doors.Num(); ++Index)
        {
            if (!AddCapacityDoor(Bank, Doors[Index], Specs[Index], OutEvidence)) { return false; }
        }

        Bank.State.Visits.Receipts.Last().bAcknowledged = true;
        Bank.Generation = Bank.State.Visits.Receipts.Last().Generation + 1;
        double Started = FPlatformTime::Seconds();
        if (!PublishBank(Bank, Storage, Prefix, RosterSlot, OutEvidence)) { return false; }
        MaxStaged = FMath::Max(MaxStaged, uint64(FPlatformMemory::GetStats().UsedPhysical));
        PublishMs += (FPlatformTime::Seconds() - Started) * 1000.0;

        Bank.State.PendingExpeditionResultRunId.Invalidate();
        for (int32 Index = Doors.Num(); Index < FGirlSaviorCampaignVisits::MaxDoors; ++Index)
        {
            auto Spec = Specs[0];
            auto Door = Doors[0];
            Spec.MissionId = FName(*FString::Printf(TEXT("Capacity.Mission.%02d"), Index));
            Door.MissionId = Spec.MissionId;
            Door.LocationId = FName(*FString::Printf(TEXT("Capacity.Location.%02d"), Index));
            Door.DoorId = Spec.MissionId;
            if (!AddCapacityDoor(Bank, Door, Spec, OutEvidence)) { return false; }
        }
        Bank.Generation = Bank.State.Visits.Receipts.Last().Generation + 1;
        Started = FPlatformTime::Seconds();
        if (!PublishBank(Bank, Storage, Prefix, GrowthSlot, OutEvidence)) { return false; }
        MaxStaged = FMath::Max(MaxStaged, uint64(FPlatformMemory::GetStats().UsedPhysical));
        PublishMs += (FPlatformTime::Seconds() - Started) * 1000.0;
    }

    const double ReadStarted = FPlatformTime::Seconds();
    auto Roster = DecodeCampaignBank(Storage.Read(RosterSlot), &Storage, Prefix);
    auto Growth = DecodeCampaignBank(Storage.Read(GrowthSlot), &Storage, Prefix);
    MountCampaignHistory(Roster, Storage, Prefix);
    MountCampaignHistory(Growth, Storage, Prefix);
    const double ReadMs = (FPlatformTime::Seconds() - ReadStarted) * 1000.0;
    const auto Memory = FPlatformMemory::GetStats();
    int64 RosterBytes = 0, GrowthBytes = 0;
    for (const auto& Entry : Roster.State.Visits.Suspended) { RosterBytes += Entry.PayloadSize; }
    for (const auto& Entry : Growth.State.Visits.Suspended) { GrowthBytes += Entry.PayloadSize; }
    OutEvidence = FString::Printf(TEXT("realDoors=%d growthDoors=%d roomBounds=32/33/50/51 rosterStatus=%d growthStatus=%d ")
        TEXT("rosterBankBytes=%d growthBankBytes=%d publishMs=%.3f verifiedReadMs=%.3f processPeakPhysicalBytes=%llu historyRoot=%s ")
        TEXT("rosterPayloadBytes=%lld growthPayloadBytes=%lld sampledStagingDeltaBytes=%llu"),
        Doors.Num(), Growth.State.Visits.Suspended.Num(), int32(Roster.Status), int32(Growth.Status),
        Roster.Bytes.Num(), Growth.Bytes.Num(), PublishMs, ReadMs, static_cast<unsigned long long>(Memory.PeakUsedPhysical),
        *Growth.State.HistoryPageRoot, RosterBytes, GrowthBytes, MaxStaged - BeforeStaging);
    return VerifyBank(Roster, CampaignId, 2 * Doors.Num() + 1, Doors.Num(), true)
        && VerifyBank(Growth, CampaignId, 2 * FGirlSaviorCampaignVisits::MaxDoors + 1,
            FGirlSaviorCampaignVisits::MaxDoors, false)
        && Roster.State.HistoryPageRoot == Growth.State.HistoryPageRoot
        && !Roster.State.Visits.Suspended.ContainsByPredicate([&Growth](const auto& Entry)
        {
            const auto* GrownEntry = Growth.State.Visits.FindDoor(Entry.Visit.Door.DoorId);
            return !GrownEntry || GrownEntry->Visit != Entry.Visit || !GrownEntry->Checkpoint.MatchesIntent(Entry.Checkpoint);
        });
}
}
#endif

#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT && !WITH_EDITOR
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogVisitCapacityProbe, Log, All);

namespace
{
bool IsIsolatedCapacityUserDir(const TCHAR* CommandLine)
{
    FString Requested;
    if (!FParse::Value(CommandLine, TEXT("UserDir="), Requested) || FPaths::IsRelative(Requested)) { return false; }
    FString Effective = FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir());
    Requested = FPaths::ConvertRelativePathToFull(Requested);
    FPaths::NormalizeDirectoryName(Requested);
    FPaths::NormalizeDirectoryName(Effective);
    const FString Leaf = FPaths::GetCleanFilename(Effective);
    return FPaths::IsSamePath(Requested, Effective) && Leaf.StartsWith(TEXT("GS55Capacity-"))
        && Leaf.Len() > FCString::Strlen(TEXT("GS55Capacity-"));
}

const FDelegateHandle StartVisitCapacityProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    FString Mode;
    if (IsRunningCommandlet() || !FParse::Value(CommandLine, TEXT("GS55Capacity="), Mode)) { return; }

    FString Id;
    FGuid CampaignId;
    FString Evidence = TEXT("invalid arguments or unavailable storage");
    bool bPassed = false;
    if ((Mode == TEXT("Write") || Mode == TEXT("Read")) && IsIsolatedCapacityUserDir(CommandLine)
        && FParse::Value(CommandLine, TEXT("GS55CapacityId="), Id)
        && FGuid::ParseExact(Id, EGuidFormats::Digits, CampaignId) && CampaignId.IsValid())
    {
        const FString Prefix = TEXT("E1_CampaignTest_") + CampaignId.ToString(EGuidFormats::Digits);
        FText Error;
        if (auto Storage = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error))
        {
            bPassed = GirlSavior::Visits::Tests::RunCapacityCases(*Storage, Prefix, CampaignId, Mode == TEXT("Write"), Evidence);
        }
        else
        {
            Evidence = Error.ToString();
        }
    }
    UE_LOG(LogVisitCapacityProbe, Display, TEXT("GS55_CAPACITY_%s mode=%s campaign=%s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Mode, *CampaignId.ToString(), *Evidence);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("VisitCapacityProbe"));
});
}
#endif
