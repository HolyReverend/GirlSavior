#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Progression/GirlSaviorExpeditionSettlementTypes.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "Save/RuntimeExpeditionCheckpointFixture.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"

namespace
{
using ECommit = EGirlSaviorCampaignCommitResult;
using ELoad = EGirlSaviorCampaignLoadStatus;
using GirlSavior::ExpeditionAssembly::Tests::FRuntimeCheckpointFixture;
using GirlSavior::ExpeditionAssembly::Tests::TryMakeRuntimeVisitFixture;

const FName RescueMission(TEXT("Rescue.Liora"));
const FName GatheringMission(TEXT("ResourceGathering.Weapon"));
const TSet<FName> KnownMaterials{TEXT("EchoThread"), TEXT("PracticeStone")};

enum class EVisitWriteFault : uint8 { None, Refused, Short, LostReadback };

struct FVisitTestBanks
{
    TMap<FString, TArray<uint8>> Bytes;
    TSet<FString> Unavailable;
    EVisitWriteFault NextWriteFault = EVisitWriteFault::None;
    int32 Writes = 0;
};

class FVisitTestStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    explicit FVisitTestStorage(TSharedRef<FVisitTestBanks> InBanks) : Banks(MoveTemp(InBanks)) {}

    FGirlSaviorSlotRead Read(const FString& Name) override
    {
        if (Banks->Unavailable.Contains(Name))
        {
            return {EGirlSaviorSlotReadStatus::Unavailable, {}};
        }
        if (const auto* Bytes = Banks->Bytes.Find(Name))
        {
            return {EGirlSaviorSlotReadStatus::Present, *Bytes};
        }
        return {};
    }

    bool Write(const FString& Name, const TArray<uint8>& Bytes) override
    {
        ++Banks->Writes;
        const EVisitWriteFault Fault = Banks->NextWriteFault;
        Banks->NextWriteFault = EVisitWriteFault::None;
        if (Fault == EVisitWriteFault::Refused)
        {
            return false;
        }
        if (Fault == EVisitWriteFault::Short)
        {
            Banks->Bytes.Add(Name, TArray<uint8>{Bytes[0]});
            return false;
        }
        if (Fault == EVisitWriteFault::LostReadback)
        {
            Banks->Unavailable.Add(Name);
        }
        Banks->Bytes.Add(Name, Bytes);
        return true;
    }

private:
    TSharedRef<FVisitTestBanks> Banks;
};

struct FVisitTestCampaign
{
    const FGuid Namespace = FGuid::NewGuid();
    const TSharedRef<FVisitTestBanks> Banks = MakeShared<FVisitTestBanks>();
    const UGirlSaviorCampDefinition* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));

    UGirlSaviorCampaignSaveSubsystem* NewCampaign() const
    {
        auto* Save = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
        Save->SetStorageForTests(MakeUnique<FVisitTestStorage>(Banks), Namespace);
        return Save;
    }

    UGirlSaviorCampaignSaveSubsystem* Open(FAutomationTestBase& Test) const
    {
        if (!Test.TestTrue(TEXT("Cooked Camp and weapon table are available"), Camp && Camp->WeaponTable))
        {
            return nullptr;
        }
        auto* Save = NewCampaign();
        FText Error;
        const auto Status = Save->EnsureCampaignLoaded(*Camp->WeaponTable, Error);
        return Test.TestTrue(*FString::Printf(TEXT("Campaign loads: %s"), *Error.ToString()),
            Status == ELoad::Ready && Save->GetCommittedCampaignState()) ? Save : nullptr;
    }
};

FGirlSaviorVisitIntent MakeIntent(const UGirlSaviorCampaignSaveSubsystem& Save, const FGirlSaviorVisitKey& Visit,
    FGuid Operation = FGuid::NewGuid())
{
    return {Save.GetCampaignId(), Save.GetGeneration(), Visit, Operation};
}

bool ExpectCommit(FAutomationTestBase& Test, const TCHAR* Step, ECommit Result, ECommit Expected, const FText& Error)
{
    return Test.TestEqual(*FString::Printf(TEXT("%s: %s"), Step, *Error.ToString()), int32(Result), int32(Expected));
}

struct FDoorVisitFixture
{
    FRuntimeCheckpointFixture Route;
    FGirlSaviorVisitKey Visit;
    FString Label;

    bool Prepare(FAutomationTestBase& Test, const UGirlSaviorCampDefinition& Camp,
        const UGirlSaviorCampaignSaveSubsystem& Save, FName Mission, bool bCapacityStress = false)
    {
        FText Error;
        FGirlSaviorExpeditionSpec Spec;
        if (!Camp.ResolveExpedition(Mission, Spec, Error)
            || !GirlSavior::Visits::ResolveDoor(Camp, *Save.GetCommittedCampaignState(), Mission, Visit.Door, Error))
        {
            Test.AddError(FString::Printf(TEXT("Resolve %s: %s"), *Mission.ToString(), *Error.ToString()));
            return false;
        }
        FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
        if (!TryMakeRuntimeVisitFixture(50, Spec, true, bCapacityStress, Route, Diagnostics))
        {
            Test.AddError(FString::Printf(TEXT("Build fixture %s: %s"), *Mission.ToString(), *Diagnostics.Reason));
            return false;
        }
        Label = Spec.DisplayName.ToString();
        Visit.RunId = Route.Checkpoint.RunId;
        Visit.Number = 1;
        return true;
    }

    bool EnterAndSave(FAutomationTestBase& Test, const UGirlSaviorCampDefinition& Camp,
        UGirlSaviorCampaignSaveSubsystem& Save) const
    {
        FText Error;
        auto Result = Save.TryBeginVisit(Camp, MakeIntent(Save, Visit, Route.Checkpoint.OperationId),
            Route.Checkpoint, Route.Content, Error);
        if (!ExpectCommit(Test, TEXT("Begin visit"), Result, ECommit::Applied, Error))
        {
            return false;
        }

        Result = Save.TrySaveVisitCheckpoint(Camp, MakeIntent(Save, Visit, Route.EarlyCheckpoint.OperationId),
            Route.EarlyCheckpoint, Error);
        return ExpectCommit(Test, TEXT("Save early gateway"), Result, ECommit::Applied, Error);
    }
};

bool CheckStock(FAutomationTestBase& Test, const UGirlSaviorCampaignSaveSubsystem& Save, int32 DepositCount)
{
    const auto* State = Save.GetCommittedCampaignState();
    if (!Test.TestNotNull(TEXT("Stock belongs to a verified campaign"), State))
    {
        return false;
    }
    const auto& Stock = State->Warehouse;
    return Test.TestEqual(TEXT("Echo Thread"), Stock.FindRef(TEXT("EchoThread")), 2 * DepositCount)
        & Test.TestEqual(TEXT("Practice Stone"), Stock.FindRef(TEXT("PracticeStone")), 3 * DepositCount)
        & Test.TestEqual(TEXT("Stock material kinds"), Stock.Num(), DepositCount ? 2 : 0);
}

bool Acknowledge(FAutomationTestBase& Test, const UDataTable& Table, UGirlSaviorCampaignSaveSubsystem& Save,
    const FGirlSaviorVisitIntent& Suspend)
{
    FText Error;
    const auto Result = Save.TryAcknowledgeTransfer(Table, MakeIntent(Save, Suspend.Visit, Suspend.OperationId), Error);
    return ExpectCommit(Test, TEXT("Acknowledge transfer"), Result, ECommit::Applied, Error);
}

bool CheckDeposit(FAutomationTestBase& Test, const UGirlSaviorCampaignSaveSubsystem& Save,
    const FDoorVisitFixture& Fixture, const FGirlSaviorVisitIntent& Suspend, int32 DepositCount)
{
    const auto* State = Save.GetCommittedCampaignState();
    const auto* Pending = State ? State->Visits.PendingTransfer() : nullptr;
    return Test.TestTrue(TEXT("Camp owns pending deposit with exact mission label"),
        State && Pending && State->ResumeDestination == EGirlSaviorResumeDestination::Camp
        && !State->GetActiveExpeditionCheckpoint() && !State->Visits.Active.RunId.IsValid()
        && State->Visits.FindDoor(Fixture.Visit.Door.DoorId) && Pending->Visit == Suspend.Visit
        && Pending->OperationId == Suspend.OperationId && Pending->MissionLabel == Fixture.Label
        && Pending->Generation == Save.GetGeneration() && !Pending->bAcknowledged)
        & CheckStock(Test, Save, DepositCount);
}

FGirlSaviorVisitIntent MakeResumeIntent(const UGirlSaviorCampaignSaveSubsystem& Save, FGirlSaviorVisitKey Visit)
{
    ++Visit.Number;
    return MakeIntent(Save, Visit);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitTransactionsTest, "GirlSavior.Save.Campaign.Visits.Transactions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitTransactionsTest::RunTest(const FString& Parameters)
{
    const FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }

    const auto& Camp = *Campaign.Camp;
    FDoorVisitFixture Rescue;
    FDoorVisitFixture Gathering;
    if (!Rescue.Prepare(*this, Camp, *Save, RescueMission) || !Gathering.Prepare(*this, Camp, *Save, GatheringMission)
        || !Rescue.EnterAndSave(*this, Camp, *Save))
    {
        return false;
    }

    FText Error;
    const auto SuspendRescue = MakeIntent(*Save, Rescue.Visit);
    auto CrossedDoor = SuspendRescue;
    CrossedDoor.Visit.Door = Gathering.Visit.Door;
    auto Result = Save->TrySuspendVisit(Camp, CrossedDoor, Rescue.Route.EarlyCheckpoint, KnownMaterials, Error);
    ExpectCommit(*this, TEXT("Crossed door rejected"), Result, ECommit::Rejected, Error);
    auto Stale = SuspendRescue;
    --Stale.ExpectedGeneration;
    Result = Save->TrySuspendVisit(Camp, Stale, Rescue.Route.EarlyCheckpoint, KnownMaterials, Error);
    ExpectCommit(*this, TEXT("Fresh intent with stale generation rejected"), Result, ECommit::Rejected, Error);
    TestEqual(TEXT("Rejections preserve verified generation"), Save->GetGeneration(), SuspendRescue.ExpectedGeneration);
    CheckStock(*this, *Save, 0);

    Result = Save->TrySuspendVisit(Camp, SuspendRescue, Rescue.Route.EarlyCheckpoint, KnownMaterials, Error);
    if (!ExpectCommit(*this, TEXT("Suspend rescue"), Result, ECommit::Applied, Error)
        || !CheckDeposit(*this, *Save, Rescue, SuspendRescue, 1))
    {
        return false;
    }
    const int32 WritesAfterSuspend = Campaign.Banks->Writes;
    Result = Save->TrySuspendVisit(Camp, SuspendRescue, Rescue.Route.EarlyCheckpoint, KnownMaterials, Error);
    ExpectCommit(*this, TEXT("Exact deposit replay"), Result, ECommit::AlreadyApplied, Error);
    auto ChangedCargo = Rescue.Route.EarlyCheckpoint;
    ++ChangedCargo.Loot.Bag.MaterialCounts.FindChecked(TEXT("EchoThread"));
    Result = Save->TrySuspendVisit(Camp, SuspendRescue, ChangedCargo, KnownMaterials, Error);
    ExpectCommit(*this, TEXT("Altered deposit replay rejected"), Result, ECommit::Rejected, Error);
    TestEqual(TEXT("Deposit replays write no bank"), Campaign.Banks->Writes, WritesAfterSuspend);

    if (!Acknowledge(*this, *Camp.WeaponTable, *Save, SuspendRescue)
        || !Gathering.EnterAndSave(*this, Camp, *Save))
    {
        return false;
    }

    const auto SuspendGathering = MakeIntent(*Save, Gathering.Visit);
    Result = Save->TrySuspendVisit(Camp, SuspendGathering, Gathering.Route.EarlyCheckpoint, KnownMaterials, Error);
    if (!ExpectCommit(*this, TEXT("Suspend gathering"), Result, ECommit::Applied, Error)
        || !CheckDeposit(*this, *Save, Gathering, SuspendGathering, 2)
        || !Acknowledge(*this, *Camp.WeaponTable, *Save, SuspendGathering))
    {
        return false;
    }

    Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }
    const auto* State = Save->GetCommittedCampaignState();
    const auto* RescueReceipt = State->Visits.FindReceipt(Rescue.Visit.RunId, 1, EGirlSaviorVisitEvent::Suspend);
    const auto* GatheringReceipt = State->Visits.FindReceipt(Gathering.Visit.RunId, 1, EGirlSaviorVisitEvent::Suspend);
    TestTrue(TEXT("Both acknowledged labels survive cold open"), State->Visits.Suspended.Num() == 2
        && !State->Visits.PendingTransfer() && RescueReceipt && RescueReceipt->bAcknowledged
        && RescueReceipt->MissionLabel == Rescue.Label && GatheringReceipt && GatheringReceipt->bAcknowledged
        && GatheringReceipt->MissionLabel == Gathering.Label);

    FGirlSaviorVisitLoadout Loadout;
    Loadout.MaximumHealth = 1.;
    const auto ResumeGathering = MakeResumeIntent(*Save, Gathering.Visit);
    const FGirlSaviorRuntimeExpeditionContent MissingContent;
    const int32 WritesBeforeMissing = Campaign.Banks->Writes;
    Result = Save->TryResumeVisit(Camp, ResumeGathering, MissingContent, Loadout, Error);
    ExpectCommit(*this, TEXT("Missing content rejects suspended activation"), Result, ECommit::Rejected, Error);
    TestEqual(TEXT("Missing content writes no bank"), Campaign.Banks->Writes, WritesBeforeMissing);

    Result = Save->TryResumeVisit(Camp, ResumeGathering, Gathering.Route.Content, Loadout, Error);
    if (!ExpectCommit(*this, TEXT("Resume gathering first"), Result, ECommit::Applied, Error))
    {
        return false;
    }
    State = Save->GetCommittedCampaignState();
    const auto* Gateway = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    if (!TestTrue(TEXT("Resume owns visit two with empty live cargo"), Gateway
        && State->Visits.Active == ResumeGathering.Visit && Gateway->OperationId == ResumeGathering.OperationId
        && Gateway->Route.Rooms.Num() == 50 && Gateway->Loot.Bag.MaterialCounts.IsEmpty()
        && State->Visits.Suspended.Num() == 1 && State->Visits.FindDoor(Rescue.Visit.Door.DoorId)))
    {
        return false;
    }

    const auto EmptyGateway = *Gateway;
    const auto EmptySuspend = MakeIntent(*Save, ResumeGathering.Visit);
    Result = Save->TrySuspendVisit(Camp, EmptySuspend, EmptyGateway, KnownMaterials, Error);
    if (!ExpectCommit(*this, TEXT("Suspend restored gateway with no new cargo"), Result, ECommit::Applied, Error))
    {
        return false;
    }
    CheckStock(*this, *Save, 2);
    State = Save->GetCommittedCampaignState();
    const auto* EmptyReceipt = State ? State->Visits.FindReceipt(Gathering.Visit.RunId, 2, EGirlSaviorVisitEvent::Suspend) : nullptr;
    if (!TestTrue(TEXT("Second visit records no new material grant"), EmptyReceipt && EmptyReceipt->Materials.IsEmpty()))
    {
        return false;
    }
    if (State->Visits.PendingTransfer() && !Acknowledge(*this, *Camp.WeaponTable, *Save, EmptySuspend))
    {
        return false;
    }

    Result = Save->TryAbandonVisit(Camp, MakeIntent(*Save, ResumeGathering.Visit), Error);
    if (!ExpectCommit(*this, TEXT("Abandon gathering"), Result, ECommit::Applied, Error))
    {
        return false;
    }
    CheckStock(*this, *Save, 2);
    const auto ResumeRescue = MakeResumeIntent(*Save, Rescue.Visit);
    Result = Save->TryResumeVisit(Camp, ResumeRescue, Rescue.Route.Content, Loadout, Error);
    if (!ExpectCommit(*this, TEXT("Resume rescue second"), Result, ECommit::Applied, Error))
    {
        return false;
    }
    State = Save->GetCommittedCampaignState();
    TestTrue(TEXT("Only rescue owns the active checkpoint"), State && State->GetActiveExpeditionCheckpoint()
        && State->Visits.Active == ResumeRescue.Visit && State->Visits.Suspended.IsEmpty());

    const FGuid PreviousCampaign = Save->GetCampaignId();
    Result = Save->TryStartNewCampaign(*Camp.WeaponTable, PreviousCampaign, Save->GetGeneration(), Error);
    if (!ExpectCommit(*this, TEXT("Start new campaign"), Result, ECommit::Applied, Error))
    {
        return false;
    }

    Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }
    State = Save->GetCommittedCampaignState();
    return TestTrue(TEXT("Cold New Game replaces visit identity, receipts and owners"), Save->GetCampaignId() != PreviousCampaign
        && !State->GetActiveExpeditionCheckpoint() && !State->Visits.Active.RunId.IsValid()
        && State->Visits.Suspended.IsEmpty() && State->Visits.Receipts.IsEmpty())
        & CheckStock(*this, *Save, 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitBankFaultsTest, "GirlSavior.Save.Campaign.Visits.BankFaults",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitBankFaultsTest::RunTest(const FString& Parameters)
{
    for (const auto Fault : {EVisitWriteFault::Refused, EVisitWriteFault::Short, EVisitWriteFault::LostReadback})
    {
        const FVisitTestCampaign Campaign;
        auto* Save = Campaign.Open(*this);
        FDoorVisitFixture Rescue;
        if (!Save || !Rescue.Prepare(*this, *Campaign.Camp, *Save, RescueMission)
            || !Rescue.EnterAndSave(*this, *Campaign.Camp, *Save))
        {
            return false;
        }

        const auto Suspend = MakeIntent(*Save, Rescue.Visit);
        Campaign.Banks->NextWriteFault = Fault;
        FText Error;
        const auto Result = Save->TrySuspendVisit(*Campaign.Camp, Suspend, Rescue.Route.EarlyCheckpoint, KnownMaterials, Error);
        const bool bLostReadback = Fault == EVisitWriteFault::LostReadback;
        ExpectCommit(*this, TEXT("Injected suspend fault"), Result,
            bLostReadback ? ECommit::Uncertain : ECommit::FailedUnchanged, Error);
        TestEqual(TEXT("Uncertain only when completed write cannot be read"), Save->HasUncertainWrite(), bLostReadback);
        const auto* State = Save->GetCommittedCampaignState();
        TestTrue(TEXT("Fault preserves whole verified active state"),
            State && State->GetActiveExpeditionCheckpoint() && State->Visits.Active == Rescue.Visit
            && State->Visits.Suspended.IsEmpty() && !State->Visits.PendingTransfer()
            && Save->GetGeneration() == Suspend.ExpectedGeneration);
        CheckStock(*this, *Save, 0);

        if (bLostReadback)
        {
            const int32 WritesAfterFault = Campaign.Banks->Writes;
            Campaign.Banks->Unavailable.Reset();
            TestTrue(TEXT("Explicit readback adopts the completed bank"), Save->VerifyPendingWrite(Error));
            CheckDeposit(*this, *Save, Rescue, Suspend, 1);
            auto* Cold = Campaign.Open(*this);
            if (!Cold)
            {
                return false;
            }
            CheckDeposit(*this, *Cold, Rescue, Suspend, 1);
            const auto Replay = Cold->TrySuspendVisit(*Campaign.Camp, Suspend, Rescue.Route.EarlyCheckpoint, KnownMaterials, Error);
            ExpectCommit(*this, TEXT("Cold replay adopts receipt"), Replay, ECommit::AlreadyApplied, Error);
            TestEqual(TEXT("Verify, reopen and replay write no bank"), Campaign.Banks->Writes, WritesAfterFault);
            CheckStock(*this, *Cold, 1);
        }
        else
        {
            const auto Retry = Save->TrySuspendVisit(*Campaign.Camp, Suspend, Rescue.Route.EarlyCheckpoint, KnownMaterials, Error);
            ExpectCommit(*this, TEXT("Retry publishes exactly once after failed write"), Retry, ECommit::Applied, Error);
            CheckDeposit(*this, *Save, Rescue, Suspend, 1);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitTerminalTest, "GirlSavior.Save.Campaign.Visits.Terminal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitTerminalTest::RunTest(const FString& Parameters)
{
    const FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }

    const auto& Camp = *Campaign.Camp;
    FDoorVisitFixture Gathering;
    FDoorVisitFixture Rescue;
    if (!Gathering.Prepare(*this, Camp, *Save, GatheringMission) || !Rescue.Prepare(*this, Camp, *Save, RescueMission))
    {
        return false;
    }

    auto& GatheringPoint = Gathering.Route.EarlyCheckpoint;
    auto& GatheringCombat = GatheringPoint.Loot.CombatByRoom.Add(GatheringPoint.Marker.RoomId);
    GatheringCombat.CreditedOrdinaryKills = 1;
    GatheringCombat.KillsByRole.Add(EGirlSaviorEnemyRole::Pursuer, 1);
    const int64 InterleavedXP = GatheringPoint.Experience.Rules.ExperiencePerEnemy;
    GatheringPoint.Experience.EarnedExperience.EnemyExperience = InterleavedXP;
    FText Error;
    for (const FDoorVisitFixture* Fixture : {&Rescue, &Gathering})
    {
        if (!Fixture->EnterAndSave(*this, Camp, *Save))
        {
            return false;
        }
        const auto Suspend = MakeIntent(*Save, Fixture->Visit);
        const auto Result = Save->TrySuspendVisit(Camp, Suspend, Fixture->Route.EarlyCheckpoint, KnownMaterials, Error);
        if (!ExpectCommit(*this, TEXT("Suspend visit before terminal test"), Result, ECommit::Applied, Error)
            || !Acknowledge(*this, *Camp.WeaponTable, *Save, Suspend))
        {
            return false;
        }
    }

    const auto Resume = MakeResumeIntent(*Save, Rescue.Visit);
    FGirlSaviorVisitLoadout Loadout;
    Loadout.MaximumHealth = 1.;
    auto Result = Save->TryResumeVisit(Camp, Resume, Rescue.Route.Content, Loadout, Error);
    if (!ExpectCommit(*this, TEXT("Activate rescue visit two"), Result, ECommit::Applied, Error))
    {
        return false;
    }
    Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }
    const auto* State = Save->GetCommittedCampaignState();
    const auto* Point = State->GetActiveExpeditionCheckpoint();
    if (!TestTrue(TEXT("Cold active visit has no previously deposited cargo"), Point
        && State->Visits.Active == Resume.Visit && Point->Loot.Bag.MaterialCounts.IsEmpty()))
    {
        return false;
    }

    FGirlSaviorExpeditionSettlementRequest Defeat;
    Defeat.RunId = Point->RunId;
    Defeat.MissionId = Point->MissionId;
    Defeat.MissionName = FText::AsCultureInvariant(Rescue.Label);
    Defeat.RunType = Point->RunType;
    Defeat.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Defeat.Objective = Point->Objective;
    Defeat.Experience = Point->Experience;
    Defeat.DeathCause = FText::FromString(TEXT("Visit fixture defeat"));
    const auto Terminal = MakeIntent(*Save, Resume.Visit);
    const auto Settle = [&](const FGirlSaviorVisitIntent& Intent, const FGirlSaviorExpeditionSettlementRequest& Request)
    {
        return Save->TrySettleVisit(*Camp.WeaponTable, Intent, Request, KnownMaterials, Error);
    };

    const int32 WritesBeforeRejectedRequests = Campaign.Banks->Writes;
    auto AddedCargo = Defeat;
    auto& Cargo = AddedCargo.BagRows.AddDefaulted_GetRef();
    Cargo.MaterialId = TEXT("PracticeStone");
    Cargo.DisplayName = FText::FromString(TEXT("Practice Stone"));
    Cargo.OriginalCount = 3;
    Result = Settle(Terminal, AddedCargo);
    ExpectCommit(*this, TEXT("Reject terminal re-credit of deposited material"), Result, ECommit::Rejected, Error);
    auto AddedXP = Defeat;
    AddedXP.Experience.EarnedExperience.EnemyExperience += AddedXP.Experience.Rules.ExperiencePerEnemy;
    Result = Settle(Terminal, AddedXP);
    ExpectCommit(*this, TEXT("Reject terminal award above verified experience"), Result, ECommit::Rejected, Error);
    Result = Settle(MakeIntent(*Save, Rescue.Visit), Defeat);
    ExpectCommit(*this, TEXT("Reject terminal close from previous visit number"), Result, ECommit::Rejected, Error);
    TestEqual(TEXT("Rejected outcomes write no bank"), Campaign.Banks->Writes, WritesBeforeRejectedRequests);

    Campaign.Banks->NextWriteFault = EVisitWriteFault::Refused;
    Result = Settle(Terminal, Defeat);
    ExpectCommit(*this, TEXT("Failed terminal write"), Result, ECommit::FailedUnchanged, Error);
    State = Save->GetCommittedCampaignState();
    TestTrue(TEXT("Failed write keeps the active visit and grants no terminal result"),
        State && State->Visits.Active == Resume.Visit && State->GetActiveExpeditionCheckpoint()
        && !Save->GetPendingExpeditionResult() && State->Progression.BankedExperience == InterleavedXP
        && Save->GetGeneration() == Terminal.ExpectedGeneration);
    CheckStock(*this, *Save, 2);

    Campaign.Banks->NextWriteFault = EVisitWriteFault::LostReadback;
    Result = Settle(Terminal, Defeat);
    if (!ExpectCommit(*this, TEXT("Same intent retries and loses terminal readback"), Result, ECommit::Uncertain, Error))
    {
        return false;
    }
    const int32 WritesAfterFault = Campaign.Banks->Writes;
    Campaign.Banks->Unavailable.Reset();
    Result = Settle(MakeIntent(*Save, Resume.Visit), Defeat);
    ExpectCommit(*this, TEXT("Reject wrong operation while terminal result is pending"), Result, ECommit::Rejected, Error);
    TestEqual(TEXT("Wrong operation leaves verified generation unchanged"), Save->GetGeneration(), Terminal.ExpectedGeneration);

    Result = Settle(Terminal, Defeat);
    // The writer returns Applied on the first successful readback, then AlreadyApplied on playback.
    if (!ExpectCommit(*this, TEXT("Matching retry adopts committed terminal result"), Result, ECommit::Applied, Error))
    {
        return false;
    }
    TestEqual(TEXT("Terminal retries after readback fault write no bank"), Campaign.Banks->Writes, WritesAfterFault);

    Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }
    State = Save->GetCommittedCampaignState();
    const auto* Report = Save->GetPendingExpeditionResult();
    const auto* Receipt = State->Visits.FindReceipt(Rescue.Visit.RunId, 2, EGirlSaviorVisitEvent::Settle);
    TestTrue(TEXT("Cold terminal result closes only rescue and leaves gathering suspended"), Report && Receipt
        && Report->RunId == Rescue.Visit.RunId && Report->Outcome == EGirlSaviorExpeditionOutcome::Defeated
        && Report->Report.Request.BagRows.IsEmpty()
        && Report->Report.Request.Experience.StartingExperience == InterleavedXP
        && Report->Report.FirstVisitStartingExperience == 0
        && State->OpenRunStartingExperience.Contains(Gathering.Visit.RunId)
        && !State->OpenRunStartingExperience.Contains(Rescue.Visit.RunId) && Receipt->OperationId == Terminal.OperationId
        && !State->GetActiveExpeditionCheckpoint() && !State->Visits.Active.RunId.IsValid()
        && State->Visits.Suspended.Num() == 1 && State->Visits.FindDoor(Gathering.Visit.Door.DoorId)
        && State->Progression.BankedExperience == InterleavedXP);
    Result = Settle(Terminal, Defeat);
    ExpectCommit(*this, TEXT("Cold exact terminal replay"), Result, ECommit::AlreadyApplied, Error);
    auto Changed = Defeat;
    Changed.DeathCause = FText::FromString(TEXT("Different defeat cause"));
    Result = Settle(Terminal, Changed);
    ExpectCommit(*this, TEXT("Reject conflicting terminal replay"), Result, ECommit::Rejected, Error);
    return CheckStock(*this, *Save, 2)
        & TestEqual(TEXT("Cold terminal replay never writes"), Campaign.Banks->Writes, WritesAfterFault);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitPayloadRecoveryTest, "GirlSavior.Save.Campaign.Visits.PayloadRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitPayloadRecoveryTest::RunTest(const FString& Parameters)
{
    const FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }

    const auto& Camp = *Campaign.Camp;
    FDoorVisitFixture Rescue;
    if (!Rescue.Prepare(*this, Camp, *Save, RescueMission, true) || !Rescue.EnterAndSave(*this, Camp, *Save))
    {
        return false;
    }

    const auto Suspend = MakeIntent(*Save, Rescue.Visit);
    FText Error;
    auto Result = Save->TrySuspendVisit(Camp, Suspend, Rescue.Route.EarlyCheckpoint, KnownMaterials, Error);
    if (!ExpectCommit(*this, TEXT("Suspend loaded 50-room fixture"), Result, ECommit::Applied, Error))
    {
        return false;
    }
    const auto* State = Save->GetCommittedCampaignState();
    const auto* Entry = State->Visits.FindDoor(Rescue.Visit.Door.DoorId);
    if (!TestTrue(TEXT("Stress suspension publishes referenced payload"),
        Entry && !Entry->PayloadHash.IsEmpty() && Entry->PayloadSize > 0))
    {
        return false;
    }

    const FString PageKey = TEXT("_H_") + Entry->PayloadHash;
    TArray<FString> PageCopies;
    for (const auto& Slot : Campaign.Banks->Bytes)
    {
        if (Slot.Key.Contains(PageKey))
        {
            PageCopies.Add(Slot.Key);
        }
    }
    if (!TestEqual(TEXT("Payload has two independent bank copies"), PageCopies.Num(), 2))
    {
        return false;
    }
    const auto VerifiedSlots = Campaign.Banks->Bytes;
    Campaign.Banks->Bytes.Remove(PageCopies[0]);
    Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }
    State = Save->GetCommittedCampaignState();
    Entry = State->Visits.FindDoor(Rescue.Visit.Door.DoorId);
    TestTrue(TEXT("One payload copy restores all 512 enemies and projectiles"),
        Entry && Entry->Checkpoint.Route.Rooms.Num() == 50 && Entry->Checkpoint.Combat.Enemies.Num() == 512
        && Entry->Checkpoint.Combat.Projectiles.Num() == 512);
    CheckStock(*this, *Save, 1);

    Campaign.Banks->Bytes.FindChecked(PageCopies[1]) = {0};
    const auto BrokenSlots = Campaign.Banks->Bytes;
    const auto Resume = MakeResumeIntent(*Save, Rescue.Visit);
    FGirlSaviorVisitLoadout Loadout;
    Loadout.MaximumHealth = 1.;
    Result = Save->TryResumeVisit(Camp, Resume, Rescue.Route.Content, Loadout, Error);
    TestTrue(TEXT("Missing and malformed copies block activation without changing banks"),
        Result != ECommit::Applied && Result != ECommit::AlreadyApplied
        && Campaign.Banks->Bytes.OrderIndependentCompareEqual(BrokenSlots)
        && Save->GetGeneration() == Resume.ExpectedGeneration);
    CheckStock(*this, *Save, 1);

    auto* Cold = Campaign.NewCampaign();
    const auto ColdStatus = Cold->EnsureCampaignLoaded(*Camp.WeaponTable, Error);
    const auto* Offer = Cold->GetRecoveryOffer();
    TestTrue(TEXT("Cold fallback to the previous active generation requires explicit recovery"),
        ColdStatus == ELoad::RecoveryRequired && Offer && Offer->Generation == Suspend.ExpectedGeneration
        && !Cold->GetCommittedCampaignState());

    Campaign.Banks->Bytes = VerifiedSlots;
    if (!Acknowledge(*this, *Camp.WeaponTable, *Save, Suspend)) { return false; }
    const auto Ready = MakeResumeIntent(*Save, Rescue.Visit);
    const auto BothGenerations = Campaign.Banks->Bytes;
    Campaign.Banks->Bytes.Remove(PageCopies[0]);
    Campaign.Banks->Bytes.Remove(PageCopies[1]);
    const int32 Writes = Campaign.Banks->Writes;
    Result = Save->TryResumeVisit(Camp, Ready, Rescue.Route.Content, Loadout, Error);
    TestTrue(TEXT("A broken base cannot overwrite its peer even after acknowledgement"),
        Result == ECommit::Uncertain && Campaign.Banks->Writes == Writes);
    Campaign.Banks->Bytes = BothGenerations;
    Result = Save->TryResumeVisit(Camp, Ready, Rescue.Route.Content, Loadout, Error);
    if (!ExpectCommit(*this, TEXT("Restored dependencies allow the same activation"), Result, ECommit::Applied, Error))
    {
        return false;
    }
    State = Save->GetCommittedCampaignState();
    const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    return TestTrue(TEXT("Restored payload activates visit two without releasing prior cargo again"),
        Point && State->Visits.Active == Resume.Visit && State->Visits.Suspended.IsEmpty()
        && Point->Combat.Enemies.Num() == 512 && Point->Loot.Bag.MaterialCounts.IsEmpty())
        & CheckStock(*this, *Save, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitProgressionTest, "GirlSavior.Save.Campaign.Visits.Progression",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitProgressionTest::RunTest(const FString& Parameters)
{
    FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    if (!Save || !Campaign.Camp->ProgressionRules) { return false; }
    const auto& Camp = *Campaign.Camp;
    auto& Rules = *DuplicateObject<UGirlSaviorProgressionRules>(Camp.ProgressionRules, GetTransientPackage());
    const auto* Offer = Rules.FindPurchaseOffer(EGirlSaviorProgressionUpgrade::MaximumHealth, NAME_None);
    if (!TestNotNull(TEXT("Saved maximum health purchase"), Offer) || Offer->Cost.IsEmpty()) { return false; }
    const FName MaterialId = Offer->Cost[0].MaterialId;
    Rules.PurchaseOffers[Offer - Rules.PurchaseOffers.GetData()].Cost = {{MaterialId, 5}};
    FDoorVisitFixture Mission;
    if (!Mission.Prepare(*this, Camp, *Save, GatheringMission)) { return false; }
    auto& Initial = Mission.Route.Checkpoint;
    auto& Gateway = Mission.Route.EarlyCheckpoint;
    auto& InitialAwards = Initial.Loot.Caches.FindChecked(Mission.Route.ClaimedCacheId).ResolvedAwards;
    InitialAwards = {{MaterialId, 12}};
    Gateway.Loot.Caches.FindChecked(Mission.Route.ClaimedCacheId).ResolvedAwards = InitialAwards;
    Gateway.Loot.Bag.MaterialCounts.Reset();
    TSet<FName> Materials;
    for (const auto& Item : InitialAwards)
    {
        Gateway.Loot.Bag.MaterialCounts.Add(Item.MaterialId, Item.Count);
        Materials.Add(Item.MaterialId);
    }
    Initial.Hero.MaximumHealth = Gateway.Hero.MaximumHealth = Initial.Hero.Health = 100.;
    Gateway.Hero.Health = 61.;
    Initial.Experience.Rules = Gateway.Experience.Rules = Rules.ExperienceRules;
    const int32 Kills = FMath::DivideAndRoundUp((Offer->RequiredHeroLevel - 1) * Rules.ExperienceRules.ExperiencePerLevel,
        Rules.ExperienceRules.ExperiencePerEnemy);
    auto& Combat = Gateway.Loot.CombatByRoom.Add(Gateway.Marker.RoomId);
    Combat.CreditedOrdinaryKills = Kills;
    Combat.KillsByRole.Add(EGirlSaviorEnemyRole::Pursuer, Kills);
    const int64 Earned = int64(Kills) * Rules.ExperienceRules.ExperiencePerEnemy;
    Gateway.Experience.EarnedExperience.EnemyExperience = Earned;
    if (!Mission.EnterAndSave(*this, Camp, *Save)) { return false; }
    FText Error;
    const auto Suspend = MakeIntent(*Save, Mission.Visit);
    if (!TestEqual(TEXT("Transfer XP and the exact purchase cost"),
            Save->TrySuspendVisit(Camp, Suspend, Gateway, Materials, Error), ECommit::Applied)
        || !Acknowledge(*this, *Camp.WeaponTable, *Save, Suspend)) { return false; }
    const auto StaleResume = MakeResumeIntent(*Save, Mission.Visit);
    FGirlSaviorProgressionPurchaseRequest Purchase;
    Purchase.CampaignId = Save->GetCampaignId();
    Purchase.OperationId = FGuid::NewGuid();
    Purchase.ShownCost = Offer->Cost;
    if (!TestEqual(TEXT("Spend the deposit while the run is suspended"),
        Save->TryCommitProgressionPurchase(*Camp.WeaponTable, Rules, Purchase, Error), ECommit::Applied)) { return false; }
    Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto View = Save->ProjectVisitDoor(Camp, GatheringMission, &Mission.Route.Content);
    TestTrue(TEXT("Door observes the current generation, run and partial objective"),
        View.Availability == EGirlSaviorVisitAvailability::Suspended && View.Objective.CurrentCount == 1
        && View.Generation == Save->GetGeneration() && View.RunId == Mission.Visit.RunId && View.Marker.RoomId == Gateway.Marker.RoomId);
    auto Incomplete = Mission.Route.Content;
    Incomplete.Modules.Pop();
    const auto Missing = Save->ProjectVisitDoor(Camp, GatheringMission, &Incomplete);
    TestTrue(TEXT("Missing selected content keeps the original door occupied"),
        Missing.Availability == EGirlSaviorVisitAvailability::Unavailable && Missing.RunId == View.RunId);
    FGirlSaviorVisitLoadout Build;
    Build.MaximumHealthMultiplier = Offer->EffectMultiplier;
    Build.MaximumHealth = 100. * Build.MaximumHealthMultiplier;
    TestEqual(TEXT("Pre-purchase generation cannot activate"), Save->TryResumeVisit(Camp,
        StaleResume, Mission.Route.Content, Build, Error), ECommit::Rejected);
    auto Resume = MakeResumeIntent(*Save, Mission.Visit);
    auto ForgedBuild = Build;
    ForgedBuild.MaximumHealth += 100.;
    TestEqual(TEXT("Reject a forged maximum"), Save->TryResumeVisit(Camp,
        Resume, Mission.Route.Content, ForgedBuild, Error), ECommit::Rejected);
    if (!TestEqual(TEXT("Activate with purchased maximum"), Save->TryResumeVisit(Camp, Resume,
        Mission.Route.Content, Build, Error), ECommit::Applied)) { return false; }
    const auto* State = Save->GetCommittedCampaignState();
    const auto* Point = State->GetActiveExpeditionCheckpoint();
    if (!TestTrue(TEXT("Visit does not refill health, stock or XP"), Point && Point->Hero.Health == 61.
        && Point->Hero.MaximumHealth == Build.MaximumHealth && Point->Experience.StartingExperience == Earned
        && !Point->Experience.EarnedExperience.EnemyExperience && State->Warehouse.FindRef(MaterialId) == 7
        && Point->Loot.Bag.MaterialCounts.IsEmpty() && State->Progression.BankedExperience == Earned)) { return false; }
    const auto Again = MakeIntent(*Save, Resume.Visit);
    const auto Copy = *Point;
    TestEqual(TEXT("Second visit can leave with zero rewards"), Save->TrySuspendVisit(Camp, Again, Copy,
        Materials, Error), ECommit::Applied);
    TestTrue(TEXT("Zero source delta"), Save->GetCommittedCampaignState()->Warehouse.FindRef(MaterialId) == 7
        && Save->GetCommittedCampaignState()->Progression.BankedExperience == Earned);
    if (!Acknowledge(*this, *Camp.WeaponTable, *Save, Again)) { return false; }
    Resume = MakeIntent(*Save, Resume.Visit);
    ++Resume.Visit.Number;
    if (!ExpectCommit(*this, TEXT("Re-enter after empty deposit"),
        Save->TryResumeVisit(Camp, Resume, Mission.Route.Content, Build, Error), ECommit::Applied, Error))
    {
        return false;
    }
    Point = Save->GetCommittedCampaignState()->GetActiveExpeditionCheckpoint();
    if (!TestNotNull(TEXT("Resumed checkpoint"), Point)) { return false; }
    const int64 TerminalXP = Point->Experience.Rules.ExperiencePerEnemy;
    FGirlSaviorVisitTerminalSnapshot Live{Point->Loot, Point->Objective, Point->Experience, 0., Point->Hero.MaximumHealth};
    Live.Experience.EarnedExperience.EnemyExperience = TerminalXP;
    Live.Loot.Bag.MaterialCounts.Add(MaterialId, 5);
    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = Point->RunId;
    Request.MissionId = Point->MissionId;
    Request.MissionName = FText::FromString(Mission.Label);
    Request.RunType = Point->RunType;
    Request.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Request.Objective = Live.Objective;
    Request.Experience = Live.Experience;
    Request.DeathCause = FText::FromString(TEXT("Fatal blow"));
    Request.BagRows.Add({MaterialId, 5, {}, FText::FromString(TEXT("Fixture material"))});
    const auto Intent = MakeIntent(*Save, Resume.Visit);
    const auto Settle = [&](const FGirlSaviorVisitTerminalSnapshot& Snapshot)
    {
        return Save->TrySettleVisit(*Camp.WeaponTable, Intent, Request, Materials, Error, &Snapshot);
    };
    Campaign.Banks->NextWriteFault = EVisitWriteFault::LostReadback;
    if (!ExpectCommit(*this, TEXT("Lose terminal write readback"), Settle(Live), ECommit::Uncertain, Error)) { return false; }
    auto Changed = Live;
    Changed.MaximumHealth += 1.;
    Campaign.Banks->Unavailable.Reset();
    ExpectCommit(*this, TEXT("Ambiguous write rejects altered frozen health"), Settle(Changed), ECommit::Rejected, Error);
    TestEqual(TEXT("Altered retry retains old visible stock"), Save->GetCommittedCampaignState()->Warehouse.FindRef(MaterialId), 7);
    if (!ExpectCommit(*this, TEXT("Read back exact death settlement"), Settle(Live), ECommit::Applied, Error)) { return false; }

    Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto* Receipt = Save->GetPendingExpeditionResult();
    TestEqual(TEXT("Twelve deposited, five spent, two credited at death"),
        Save->GetCommittedCampaignState()->Warehouse.FindRef(MaterialId), 9);
    TestEqual(TEXT("Only new XP added to the bank"), Save->GetCommittedCampaignState()->Progression.BankedExperience,
        Earned + TerminalXP);
    if (!TestNotNull(TEXT("Receipt pending on cold open"), Receipt)) { return false; }
    const auto& Report = Receipt->Report;
    TestTrue(TEXT("Prior deposit amount and label survive spending and reopen"), Report.PriorDeposits.Num() == 1
        && Report.PriorDeposits[0].MaterialId == MaterialId && Report.PriorDeposits[0].OriginalCount == 12
        && Report.PriorDeposits[0].DisplayName.ToString() == TEXT("Fixture material"));
    TestTrue(TEXT("Only terminal bag is halved"), Report.RowResults.Num() == 1
        && Report.RowResults[0].AwardedCount == 2 && Report.RowResults[0].LostCount == 3);
    TestTrue(TEXT("Incomplete objective contributes zero XP"), !Report.Request.Objective.bCompleted
        && Report.Request.Experience.EarnedExperience.ObjectiveExperience == 0
        && Report.PriorEnemyExperience == Earned);
    TestTrue(TEXT("Report level begins at initial admission after a cold reopen"), Report.FirstVisitStartingExperience == 0
        && Report.LevelBefore == Request.Experience.Rules.ProjectHeroLevel(0)
        && Save->GetCommittedCampaignState()->OpenRunStartingExperience.IsEmpty());
    const auto Writes = Campaign.Banks->Writes;
    ExpectCommit(*this, TEXT("Cold exact terminal replay"), Settle(Live), ECommit::AlreadyApplied, Error);
    TestEqual(TEXT("Replay does not publish again"), Campaign.Banks->Writes, Writes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitStoryTest, "GirlSavior.Save.Campaign.Visits.StoryAndRollback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitStoryTest::RunTest(const FString& Parameters)
{
    FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto& Camp = *Campaign.Camp;
    FText Error;
    const FName Liora(TEXT("Liora"));
    if (!TestEqual(TEXT("Existing rescue"), Save->TryCommitHeroineRescues(*Camp.WeaponTable, Save->GetCampaignId(),
        MakeArrayView(&Liora, 1), Error), ECommit::Applied)) { return false; }
    for (FName Id : {GatheringMission, FName(TEXT("WeaponSearch.Shotgun"))})
    {
        FDoorVisitFixture Mission;
        if (!Mission.Prepare(*this, Camp, *Save, Id) || !Mission.EnterAndSave(*this, Camp, *Save)) { return false; }
        const int64 Generation = Save->GetGeneration();
        const auto Prior = Campaign.Banks->Bytes;
        auto RolledBack = Mission.Route.EarlyCheckpoint;
        RolledBack.OperationId = FGuid::NewGuid();
        RolledBack.Route.ConsumedSources.Reset();
        TestEqual(TEXT("Consumed source cannot disappear"), Save->TrySaveVisitCheckpoint(Camp,
            MakeIntent(*Save, Mission.Visit, RolledBack.OperationId), RolledBack, Error), ECommit::Rejected);
        auto Altered = Mission.Route.EarlyCheckpoint;
        Altered.OperationId = FGuid::NewGuid();
        ++Altered.Route.Runtime.RoomBindings[0].ModuleGeometrySignature;
        TestEqual(TEXT("A frozen binding cannot be replaced"), Save->TrySaveVisitCheckpoint(Camp,
            MakeIntent(*Save, Mission.Visit, Altered.OperationId), Altered, Error), ECommit::Rejected);
        TestTrue(TEXT("Rejected transitions leave both banks untouched"), Save->GetGeneration() == Generation
            && Campaign.Banks->Bytes.OrderIndependentCompareEqual(Prior));
        const auto Suspend = MakeIntent(*Save, Mission.Visit);
        if (!TestEqual(TEXT("Leave at gateway"), Save->TrySuspendVisit(Camp, Suspend,
                Mission.Route.EarlyCheckpoint, KnownMaterials, Error), ECommit::Applied)
            || !Acknowledge(*this, *Camp.WeaponTable, *Save, Suspend)) { return false; }
    }
    FGirlSaviorStoryCheckpoint Position;
    Position.SceneId = TEXT("C01_M01");
    Position.CurrentLineId = TEXT("C01_M01_Liora_D03");
    Position.bLioraRescued = true;
    const FName Read[] = {TEXT("C01_M01_Liora_D01"), TEXT("C01_M01_Hero_D02"), TEXT("C01_M01_Liora_D03")};
    const auto Story = Save->TrySaveStoryCheckpointForDirectResume(Camp, Save->GetCampaignId(), Position, {}, Read, Error);
    if (!ExpectCommit(*this, TEXT("Story resume with two suspended doors"), Story, ECommit::Applied, Error)) { return false; }
    Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto* State = Save->GetCommittedCampaignState();
    return TestTrue(TEXT("Story is the sole foreground, Camp retains its approach and two runs"),
        State->ResumeDestination == EGirlSaviorResumeDestination::Story && State->Story.Checkpoint == Position
        && State->Visits.Suspended.Num() == 2 && !State->GetActiveExpeditionCheckpoint()
        && State->Visits.CampApproach == TEXT("WeaponSearch.Shotgun"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitEquipmentTest, "GirlSavior.Save.Campaign.Visits.Equipment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitEquipmentTest::RunTest(const FString& Parameters)
{
    FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto& Camp = *Campaign.Camp;
    const auto& Table = *Camp.WeaponTable;
    const FName Liora(TEXT("Liora"));
    const auto* Support = Camp.FindUniqueRosterHeroine(Liora);
    FText Error;
    if (!Support || !Support->ActiveAbility || !Support->PassiveAbility
        || Save->TryCommitHeroineRescues(Table, Save->GetCampaignId(), MakeArrayView(&Liora, 1), Error) != ECommit::Applied
        || Save->TryCommitLegacyExtractedWeapon(Table, Save->GetCampaignId(), FGuid::NewGuid(),
            TEXT("WeaponSearch.Shotgun"), TEXT("Shotgun"), Error) != ECommit::Applied)
    {
        AddError(TEXT("Unable to set up a rescued companion and an additional slot choice"));
        return false;
    }
    FDoorVisitFixture Mission;
    if (!Mission.Prepare(*this, Camp, *Save, GatheringMission)) { return false; }
    auto& Initial = Mission.Route.Checkpoint;
    auto& Early = Mission.Route.EarlyCheckpoint;
    Initial.Hero.WeaponSlots.SetNum(3);
    Initial.Hero.ActiveWeaponSlot = 0;
    auto& Slot = Initial.Hero.WeaponSlots[0];
    Slot.WeaponId = TEXT("Pistol");
    Slot.DamagePerProjectile = Slot.ProjectileRadiusCm = Slot.ShotsPerSecond = Slot.ProjectileSpeedCmPerSecond = 1.;
    Slot.MaxDistanceCm = 100.;
    Slot.ProjectileCount = 1;
    Initial.SupportSlots.SetNum(2);
    auto& Companion = Initial.SupportSlots[1];
    Companion.HeroineId = Liora;
    Companion.ActiveAbilityId = Support->ActiveAbility->AbilityId;
    Companion.PassiveAbilityId = Support->PassiveAbility->AbilityId;
    Early.Hero = Initial.Hero;
    Early.Hero.WeaponSlots[0].FireCooldownSeconds = .45;
    Early.SupportSlots = Initial.SupportSlots;
    Early.SupportSlots[1].CooldownSeconds = 13.;
    Early.SupportSlots[1].Charges = 1;
    if (!Mission.EnterAndSave(*this, Camp, *Save)) { return false; }
    auto Visit = Mission.Visit;
    for (int32 Number : {2, 3})
    {
        const auto Point = *Save->GetCommittedCampaignState()->GetActiveExpeditionCheckpoint();
        const auto Suspend = MakeIntent(*Save, Visit);
        if (!TestEqual(TEXT("Suspend before equipment change"), Save->TrySuspendVisit(Camp, Suspend, Point, KnownMaterials, Error),
            ECommit::Applied) || !Acknowledge(*this, Table, *Save, Suspend)) { return false; }
        FGirlSaviorWeaponLoadout Slots;
        Slots.Slot1 = Number == 2 ? TEXT("Shotgun") : TEXT("Pistol");
        if (!TestEqual(TEXT("Camp changes the equipped slot"), Save->TryCommitWeaponLoadout(Table, Save->GetCampaignId(),
            Slots, Error), ECommit::Applied)) { return false; }
        FGirlSaviorVisitLoadout Build;
        Build.MaximumHealth = 1.;
        Build.ActiveWeaponSlot = 0;
        Build.WeaponSlots = Initial.Hero.WeaponSlots;
        Build.WeaponSlots[0].WeaponId = Slots.Slot1;
        Build.SupportSlots.SetNum(2);
        if (Number == 3)
        {
            Build.SupportSlots[0] = Companion;
            Build.SupportSlots[0].Charges = 5;
        }
        Visit.Number = Number;
        if (!TestEqual(TEXT("Activate the new loadout"), Save->TryResumeVisit(Camp, MakeIntent(*Save, Visit),
            Mission.Route.Content, Build, Error), ECommit::Applied)) { return false; }
        Save = Campaign.Open(*this);
        if (!Save) { return false; }
        const auto* Restored = Save->GetCommittedCampaignState()->GetActiveExpeditionCheckpoint();
        if (!TestTrue(TEXT("Cold Continue restores the exact active visit and selected slot"),
            Restored && Restored->Hero.WeaponSlots.Num() == 3 && Restored->Hero.WeaponSlots[0].WeaponId == Slots.Slot1
            && Restored->SupportSlots.Num() == 2 && Save->GetCommittedCampaignState()->Visits.Active == Visit)) { return false; }
        if (Number == 2)
        {
            TestTrue(TEXT("Unselected effects remain in this run"), Restored->InactiveWeapons.Num() == 1
                && Restored->InactiveSupport.Num() == 1 && Restored->SupportSlots[0].HeroineId.IsNone());
        }
        else
        {
            TestTrue(TEXT("Returning to an old selection does not refill charges or reset timers"),
                Restored->Hero.WeaponSlots[0].FireCooldownSeconds == .45 && Restored->SupportSlots[0].Charges == 1
                && Restored->SupportSlots[0].CooldownSeconds == 13.);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitSideStateTest, "GirlSavior.Save.Campaign.Visits.SideStateContinuity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitSideStateTest::RunTest(const FString& Parameters)
{
    FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto& Camp = *Campaign.Camp;
    FDoorVisitFixture Mission;
    if (!Mission.Prepare(*this, Camp, *Save, GatheringMission)) { return false; }
    auto& Early = Mission.Route.EarlyCheckpoint;
    if (!TestTrue(TEXT("Fixture has two hearths, a side puzzle, a trap, an elite and a miniboss"),
        Early.Campfires.Num() == 2 && Early.Route.Runtime.Puzzles.Num() >= 2 && Early.Route.Runtime.SideContent.Num() == 3))
    {
        return false;
    }

    auto& Puzzle = Early.Route.Runtime.Puzzles[1];
    Puzzle.ErrorCount = 2;
    Puzzle.bHintUnlocked = Puzzle.bHintRevealed = Puzzle.bSolved = true;
    using ESidePhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
    auto& Trap = Early.Route.Runtime.SideContent[0];
    Trap.Phase = ESidePhase::Active;
    Trap.MechanismStateId = TEXT("Sliding");
    Trap.PhaseRemainingSeconds = 1.75;
    auto& Elite = Early.Route.Runtime.SideContent[1];
    Elite.Phase = ESidePhase::Resolved;
    Elite.bRewardClaimed = true;
    Early.Route.ConsumedSources.Add({Elite.RoomId, TEXT("OptionalEncounter"), Elite.SourceId});
    auto& Miniboss = Early.Route.Runtime.SideContent[2];
    Miniboss.Phase = ESidePhase::Resolved;
    Early.Campfires[0].Phase = EGirlSaviorCampfirePhase::Spent;
    Early.Campfires[1].Phase = EGirlSaviorCampfirePhase::Burning;
    Early.Campfires[1].BurnRemainingSeconds = 8.0;
    Early.Campfires[1].FadeRemainingSeconds = 3.0;
    for (auto& Room : Early.Route.Rooms)
    {
        if (Room.RoomId == Puzzle.RoomId || Room.RoomId == Trap.RoomId || Room.RoomId == Elite.RoomId
            || Room.RoomId == Miniboss.RoomId || Room.RoomId == Early.Campfires[1].RoomId)
        {
            Room.bVisited = Room.bEntryCheckpointHandled = true;
        }
    }
    if (!Mission.EnterAndSave(*this, Camp, *Save)) { return false; }

    FText Error;
    auto Visit = Mission.Visit;
    FGirlSaviorVisitLoadout Loadout;
    Loadout.MaximumHealth = 1.;
    for (int32 NextVisitNumber : {2, 3})
    {
        const auto* Active = Save->GetCommittedCampaignState()->GetActiveExpeditionCheckpoint();
        if (!TestNotNull(TEXT("Active checkpoint before suspension"), Active)) { return false; }
        const auto Suspend = MakeIntent(*Save, Visit);
        auto Result = Save->TrySuspendVisit(Camp, Suspend, *Active, KnownMaterials, Error);
        if (!ExpectCommit(*this, TEXT("Suspend with side state"), Result, ECommit::Applied, Error)
            || !Acknowledge(*this, *Camp.WeaponTable, *Save, Suspend)) { return false; }

        Save = Campaign.Open(*this);
        if (!Save) { return false; }
        const auto Resume = MakeResumeIntent(*Save, Visit);
        Result = Save->TryResumeVisit(Camp, Resume, Mission.Route.Content, Loadout, Error);
        if (!ExpectCommit(*this, TEXT("Resume through the original door"), Result, ECommit::Applied, Error)) { return false; }
        Save = Campaign.Open(*this);
        if (!Save) { return false; }
        const auto& State = *Save->GetCommittedCampaignState();
        const auto* Restored = State.GetActiveExpeditionCheckpoint();
        if (!TestTrue(TEXT("Same run and gateway with the next visit number and empty transferred bag"),
            Restored && State.Visits.Active == Resume.Visit && Resume.Visit.Number == NextVisitNumber
            && FGirlSaviorExpeditionCheckpointMarker::StaticStruct()->CompareScriptStruct(&Restored->Marker, &Early.Marker, 0)
            && Restored->Loot.Bag.MaterialCounts.IsEmpty()))
        {
            return false;
        }
        const auto& Runtime = Restored->Route.Runtime;
        if (!TestTrue(TEXT("All recorded puzzle, trap, guardian and hearth bindings survive"),
            Runtime.Puzzles.Num() == Early.Route.Runtime.Puzzles.Num()
            && Runtime.SideContent.Num() == Early.Route.Runtime.SideContent.Num() && Restored->Campfires.Num() == 2))
        {
            return false;
        }
        const auto* PuzzleChest = Restored->Loot.Caches.Find(Puzzle.CacheId);
        TestTrue(TEXT("Puzzle remains solved with the hint revealed and chest unopened"),
            Runtime.Puzzles[1].bSolved && Runtime.Puzzles[1].bHintRevealed && Runtime.Puzzles[1].ErrorCount == 2
            && PuzzleChest && !PuzzleChest->bOpened);
        TestTrue(TEXT("Trap phase and remaining time survive both bank reopens"), Runtime.SideContent[0].Phase == ESidePhase::Active
            && Runtime.SideContent[0].MechanismStateId == Trap.MechanismStateId
            && Runtime.SideContent[0].PhaseRemainingSeconds == Trap.PhaseRemainingSeconds);
        const auto* MinibossChest = Restored->Loot.Caches.Find(Miniboss.RewardCacheId);
        TestTrue(TEXT("Defeated elite reward stays claimed and defeated miniboss chest stays unopened"),
            Runtime.SideContent[1].Phase == ESidePhase::Resolved && Runtime.SideContent[1].bRewardClaimed
            && Runtime.SideContent[2].Phase == ESidePhase::Resolved && !Runtime.SideContent[2].bRewardClaimed
            && MinibossChest && !MinibossChest->bOpened);
        TestTrue(TEXT("Spent hearth remains spent and the burning hearth retains both timers"),
            Restored->Campfires[0].Phase == EGirlSaviorCampfirePhase::Spent
            && Restored->Campfires[1].Phase == EGirlSaviorCampfirePhase::Burning
            && Restored->Campfires[1].BurnRemainingSeconds == 8.0 && Restored->Campfires[1].FadeRemainingSeconds == 3.0);
        CheckStock(*this, *Save, 1);
        Visit = Resume.Visit;
    }
    return true;
}

namespace
{
void SetVisitObjectiveCheckpoint(FGirlSaviorExpeditionCheckpoint& Point,
    EGirlSaviorExpeditionCheckpointTrigger Trigger)
{
    Point.OperationId = FGuid::NewGuid();
    Point.Trigger = Trigger;
    Point.Marker.ConnectionId = NAME_None;
    Point.Marker.OpeningId = NAME_None;
}

void CompleteVisitObjective(FGirlSaviorExpeditionCheckpoint& Point)
{
    SetVisitObjectiveCheckpoint(Point, EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted);
    Point.Objective.bCompleted = true;
    Point.Experience.EarnedExperience.ObjectiveExperience = Point.Experience.Rules.ExperiencePerObjective;
    for (auto& Link : Point.Route.Connections)
    {
        if (Link.GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective)
        {
            Link.bGateOpen = true;
        }
    }
}

FGirlSaviorExpeditionSettlementRequest MakeTerminalFixtureRequest(const FDoorVisitFixture& Fixture,
    const FGirlSaviorExpeditionCheckpoint& Point, EGirlSaviorExpeditionEnding Ending)
{
    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = Point.RunId;
    Request.MissionId = Point.MissionId;
    Request.MissionName = FText::FromString(Fixture.Label);
    Request.RunType = Point.RunType;
    Request.Ending = Ending;
    Request.Objective = Point.Objective;
    Request.Experience = Point.Experience;
    for (const auto& Entry : Point.Loot.Bag.MaterialCounts)
    {
        Request.BagRows.Add({Entry.Key, Entry.Value, {}, FText::FromName(Entry.Key)});
    }
    for (const auto& Find : Point.Loot.Bag.IndividualFinds)
    {
        Request.BagRows.Add({NAME_None, 0, Find, FText::FromName(Find.DefinitionId)});
    }
    return Request;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitWeaponDeliveryTest,
    "GirlSavior.Save.Campaign.Visits.TerminalWeaponDelivery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitWeaponDeliveryTest::RunTest(const FString& Parameters)
{
    const FName MissionId(TEXT("WeaponSearch.Shotgun"));
    const FName WeaponId(TEXT("Shotgun"));
    const FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    FDoorVisitFixture Mission;
    if (!Save || !Mission.Prepare(*this, *Campaign.Camp, *Save, MissionId))
    {
        return false;
    }
    const auto* RequiredRoom = Mission.Route.Plan.Layout.Rooms.FindByPredicate([](const auto& Room)
        { return Room.RoleId == TEXT("RequiredEncounter"); });
    if (!TestNotNull(TEXT("Weapon route has a required encounter"), RequiredRoom)) { return false; }
    const FGirlSaviorExpeditionCheckpointRoomSource Defender{
        RequiredRoom->SlotId, TEXT("RequiredEnemy"), RequiredRoom->ObjectiveId};
    Mission.Route.Checkpoint.Route.Sources.Add(Defender);
    Mission.Route.EarlyCheckpoint.Route.Sources.Add(Defender);
    if (!Mission.EnterAndSave(*this, *Campaign.Camp, *Save)) { return false; }

    const auto& Camp = *Campaign.Camp;
    FText Error;
    TestTrue(TEXT("Door starts in weapon mode with locked reward"),
        Mission.Visit.Door.Mode == EGirlSaviorExpeditionResultRunType::Weapon
        && !Save->GetCommittedCampaignState()->UnlockedWeaponIds.Contains(WeaponId));
    auto Completed = Mission.Route.EarlyCheckpoint;
    CompleteVisitObjective(Completed);
    Completed.Route.ConsumedSources.Add(Defender);
    Completed.Loot.Bag.IndividualFinds.Add(
        {FGuid::NewGuid(), EGirlSaviorRunFindKind::Weapon, WeaponId, TEXT("SupplyVault.WeaponPickup")});
    if (!ExpectCommit(*this, TEXT("Save pickup before unlocking weapon"),
        Save->TrySaveVisitCheckpoint(Camp, MakeIntent(*Save, Mission.Visit, Completed.OperationId), Completed, Error),
        ECommit::Applied, Error))
    {
        return false;
    }
    TestFalse(TEXT("Checkpoint pickup itself does not unlock the weapon"),
        Save->GetCommittedCampaignState()->UnlockedWeaponIds.Contains(WeaponId));

    const auto Intent = MakeIntent(*Save, Mission.Visit);
    const auto Request = MakeTerminalFixtureRequest(Mission, Completed, EGirlSaviorExpeditionEnding::EarlyExit);
    if (!ExpectCommit(*this, TEXT("Deliver weapon through early exit"),
        Save->TrySettleVisit(*Camp.WeaponTable, Intent, Request, KnownMaterials, Error), ECommit::Applied, Error))
    {
        return false;
    }
    Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto& State = *Save->GetCommittedCampaignState();
    const auto* Receipt = Save->GetPendingExpeditionResult();
    TestTrue(TEXT("Cold Camp retains original door anchor and exactly one weapon delivery"),
        State.Visits.CampApproach == Mission.Visit.Door.DoorId && !State.Visits.Active.RunId.IsValid()
        && !State.GetActiveExpeditionCheckpoint() && !State.Visits.FindDoor(Mission.Visit.Door.DoorId)
        && State.UnlockedWeaponIds.Contains(WeaponId) && Receipt && Receipt->RunId == Mission.Visit.RunId
        && Receipt->Report.NewlyUnlockedWeaponId == WeaponId);
    FGirlSaviorVisitDoor ReplayDoor;
    TestTrue(TEXT("Original physical door now resolves to resource replay"),
        GirlSavior::Visits::ResolveDoor(Camp, State, MissionId, ReplayDoor, Error)
        && ReplayDoor.DoorId == Mission.Visit.Door.DoorId
        && ReplayDoor.Mode == EGirlSaviorExpeditionResultRunType::ResourceReplay);
    const int32 Writes = Campaign.Banks->Writes;
    ExpectCommit(*this, TEXT("Exact delivery replay"),
        Save->TrySettleVisit(*Camp.WeaponTable, Intent, Request, KnownMaterials, Error), ECommit::AlreadyApplied, Error);
    return TestEqual(TEXT("Delivery replay writes no bank"), Campaign.Banks->Writes, Writes);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitRequestReservationTest,
    "GirlSavior.Save.Campaign.Visits.RequestReservation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitRequestReservationTest::RunTest(const FString& Parameters)
{
    const FName Ring = GirlSavior::Story::LioraCopperRingId;
    FGirlSaviorCampaignVisits Visits;
    FGirlSaviorExpeditionCheckpoint Active;
    Active.RunId = FGuid::NewGuid();
    Active.Launch.PersonalRequestId = Ring;
    TestEqual(TEXT("Active run reserves the request"), Visits.FindRequestReservation(Ring, &Active), Active.RunId);

    auto& Suspended = Visits.Suspended.AddDefaulted_GetRef();
    Suspended.Visit.RunId = Active.RunId;
    Suspended.Checkpoint = Active;
    TestEqual(TEXT("Suspended run retains exclusive reservation"),
        Visits.FindRequestReservation(Ring, nullptr), Active.RunId);

    auto& Receipt = Visits.Receipts.AddDefaulted_GetRef();
    Receipt.Visit = Suspended.Visit;
    Receipt.Event = EGirlSaviorVisitEvent::Suspend;
    Receipt.DeliveredRequest = Ring;
    TestTrue(TEXT("Delivery remains recorded after the request leaves the bag"), Visits.HasDeliveredRequest(Active.RunId));
    TestFalse(TEXT("Frozen landmark no longer reserves the request after delivery"),
        Visits.FindRequestReservation(Ring, &Active).IsValid());

    Visits.Suspended.Reset();
    TestTrue(TEXT("Abandoning the delivered run retains the receipt"), Visits.HasDeliveredRequest(Active.RunId));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitRingDepositTest,
    "GirlSavior.Save.Campaign.Visits.RingDeposit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitRingDepositTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::Story;
    using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;
    const FVisitTestCampaign Campaign;
    GirlSavior::CampaignStorage::FBank Seed;
    Seed.CampaignId = FGuid::NewGuid();
    Seed.Generation = 1;
    Seed.State.RescuedHeroineIds.Add(LioraHeroineId);
    for (const FName SceneId : {LioraIntroductionSceneId, LioraRequestSceneId})
    {
        FGirlSaviorStoryCheckpoint Position;
        Position.SceneId = SceneId;
        Position.CurrentLineId = TEXT("Complete");
        Position.bLioraRescued = true;
        Seed.State.Story.Completions.Add({Position, {}});
    }
    if (!TestTrue(TEXT("Encode accepted request fixture"), GirlSavior::CampaignStorage::EncodeCampaignBank(Seed)))
    {
        return false;
    }
    Campaign.Banks->Bytes.Add(FString::Printf(TEXT("CampaignTest_%s_A"),
        *Campaign.Namespace.ToString(EGuidFormats::Digits)), MoveTemp(Seed.Bytes));

    auto* Save = Campaign.Open(*this);
    FDoorVisitFixture Mission;
    if (!Save || !Mission.Prepare(*this, *Campaign.Camp, *Save, GatheringMission))
    {
        return false;
    }
    const auto& Camp = *Campaign.Camp;
    Mission.Route.Checkpoint.Launch.PersonalRequestId = LioraCopperRingId;
    Mission.Route.EarlyCheckpoint.Launch.PersonalRequestId = LioraCopperRingId;
    if (!Mission.EnterAndSave(*this, Camp, *Save))
    {
        return false;
    }
    const auto* Admitted = Save->GetCommittedCampaignState();
    TestTrue(TEXT("First visit reserves the request without crediting the ring"),
        Admitted->Visits.FindRequestReservation(LioraCopperRingId, Admitted->GetActiveExpeditionCheckpoint())
            == Mission.Visit.RunId
        && Admitted->Warehouse.FindRef(LioraCopperRingId) == 0);
    const auto& Gateway = Mission.Route.EarlyCheckpoint;
    const auto RingFind = GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Mission.Visit.RunId);
    auto Pickup = Gateway;
    SetVisitObjectiveCheckpoint(Pickup, ETrigger::PersonalRequestItemCollected);
    Pickup.Marker.MarkerId = GirlSavior::ExpeditionRequests::LioraCopperRingSourceId;
    Pickup.Loot.Bag.IndividualFinds.Add(RingFind);
    FText Error;
    if (!ExpectCommit(*this, TEXT("Commit ring pickup"),
        Save->TrySaveVisitCheckpoint(Camp, MakeIntent(*Save, Mission.Visit, Pickup.OperationId), Pickup, Error),
        ECommit::Applied, Error))
    {
        return false;
    }

    auto Deposit = Gateway;
    Deposit.Loot.Bag.IndividualFinds.Add(RingFind);
    const auto Suspend = MakeIntent(*Save, Mission.Visit);
    if (!ExpectCommit(*this, TEXT("Deposit ring with the objective still incomplete"),
        Save->TrySuspendVisit(Camp, Suspend, Deposit, KnownMaterials, Error), ECommit::Applied, Error))
    {
        return false;
    }
    Save = Campaign.Open(*this);
    if (!Save)
    {
        return false;
    }
    const auto* State = Save->GetCommittedCampaignState();
    const auto* Saved = State->Visits.FindDoor(Mission.Visit.Door.DoorId);
    const auto* Receipt = State->Visits.PendingTransfer();
    TestTrue(TEXT("The cold bank holds one ring, an empty suspended bag and an exact delivery receipt"),
        State->Warehouse.FindRef(LioraCopperRingId) == 1
        && Saved && Saved->Checkpoint.Loot.Bag.IndividualFinds.IsEmpty()
        && Receipt && Receipt->OperationId == Suspend.OperationId && Receipt->DeliveredRequest == LioraCopperRingId
        && CanStartLioraStoryScene(*State, LioraHandoverSceneId) && !CanSearchForLioraCopperRing(*State));
    ExpectCommit(*this, TEXT("Replay deposit after reopening"),
        Save->TrySuspendVisit(Camp, Suspend, Deposit, KnownMaterials, Error), ECommit::AlreadyApplied, Error);
    if (!Acknowledge(*this, *Camp.WeaponTable, *Save, Suspend))
    {
        return false;
    }

    const auto Resume = MakeResumeIntent(*Save, Mission.Visit);
    FGirlSaviorVisitLoadout Loadout;
    Loadout.MaximumHealth = Gateway.Hero.MaximumHealth;
    if (!ExpectCommit(*this, TEXT("Resume original visit after ring deposit"),
        Save->TryResumeVisit(Camp, Resume, Mission.Route.Content, Loadout, Error), ECommit::Applied, Error))
    {
        return false;
    }
    State = Save->GetCommittedCampaignState();
    const auto* Active = State->GetActiveExpeditionCheckpoint();
    if (!TestTrue(TEXT("The resumed visit still has an empty bag and the warehouse still has one ring"),
        Active && Active->Loot.Bag.IndividualFinds.IsEmpty() && State->Warehouse.FindRef(LioraCopperRingId) == 1))
    {
        return false;
    }
    auto Duplicate = *Active;
    SetVisitObjectiveCheckpoint(Duplicate, ETrigger::PersonalRequestItemCollected);
    Duplicate.Marker.MarkerId = GirlSavior::ExpeditionRequests::LioraCopperRingSourceId;
    Duplicate.Loot.Bag.IndividualFinds.Add(RingFind);
    const int32 Writes = Campaign.Banks->Writes;
    ExpectCommit(*this, TEXT("Reject a second pickup in the resumed visit"),
        Save->TrySaveVisitCheckpoint(Camp, MakeIntent(*Save, Resume.Visit, Duplicate.OperationId), Duplicate, Error),
        ECommit::Rejected, Error);
    TestEqual(TEXT("Duplicate pickup writes no bank"), Campaign.Banks->Writes, Writes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitPartialRescueTest,
    "GirlSavior.Save.Campaign.Visits.PartialRescue",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitPartialRescueTest::RunTest(const FString& Parameters)
{
    const FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    FDoorVisitFixture Mission;
    const auto& Camp = *Campaign.Camp;
    if (!Save || !Mission.Prepare(*this, Camp, *Save, RescueMission)
        || !Mission.EnterAndSave(*this, Camp, *Save)) { return false; }

    FText Error;
    FGirlSaviorExpeditionSpec Spec;
    if (!Camp.ResolveExpedition(RescueMission, Spec, Error) || Spec.RescueChargeDurationSeconds <= 0.) { return false; }
    auto Gateway = Mission.Route.EarlyCheckpoint;
    Gateway.RecordVersion = FGirlSaviorExpeditionCheckpoint::VisitRecordVersion;
    Gateway.FrozenRescueChargeSeconds = Spec.RescueChargeDurationSeconds;
    const auto Suspend = MakeIntent(*Save, Mission.Visit);
    if (!ExpectCommit(*this, TEXT("A full charge needs the evacuation path"),
        Save->TrySuspendVisit(Camp, Suspend, Gateway, KnownMaterials, Error), ECommit::Rejected, Error))
    {
        return false;
    }

    Gateway.FrozenRescueChargeSeconds *= .5;
    if (!ExpectCommit(*this, TEXT("A partial retreat can be deposited"),
        Save->TrySuspendVisit(Camp, Suspend, Gateway, KnownMaterials, Error), ECommit::Applied, Error)
        || !Acknowledge(*this, *Camp.WeaponTable, *Save, Suspend)) { return false; }

    Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto Resume = MakeResumeIntent(*Save, Mission.Visit);
    FGirlSaviorVisitLoadout Loadout;
    Loadout.MaximumHealth = Gateway.Hero.MaximumHealth;
    if (!ExpectCommit(*this, TEXT("Resume at the charged gateway"),
        Save->TryResumeVisit(Camp, Resume, Mission.Route.Content, Loadout, Error), ECommit::Applied, Error))
    {
        return false;
    }

    Save = Campaign.Open(*this);
    const auto* Active = Save ? Save->GetCommittedCampaignState()->GetActiveExpeditionCheckpoint() : nullptr;
    return TestTrue(TEXT("Cold Continue keeps the resumed charge and gateway"),
        Active && Active->FrozenRescueChargeSeconds == Gateway.FrozenRescueChargeSeconds
        && Active->Marker.MarkerId == Gateway.Marker.MarkerId);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitVerifiedRescueDeathTest,
    "GirlSavior.Save.Campaign.Visits.TerminalVerifiedRescueDeath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitVerifiedRescueDeathTest::RunTest(const FString& Parameters)
{
    const FVisitTestCampaign Campaign;
    auto* Save = Campaign.Open(*this);
    FDoorVisitFixture Mission;
    if (!Save || !Mission.Prepare(*this, *Campaign.Camp, *Save, RescueMission)
        || !Mission.EnterAndSave(*this, *Campaign.Camp, *Save))
    {
        return false;
    }
    const auto& Camp = *Campaign.Camp;
    FText Error;
    auto Point = Mission.Route.EarlyCheckpoint;
    SetVisitObjectiveCheckpoint(Point, EGirlSaviorExpeditionCheckpointTrigger::BeforeRescueActivation);
    if (!ExpectCommit(*this, TEXT("Save pre-activation checkpoint"),
        Save->TrySaveVisitCheckpoint(Camp, MakeIntent(*Save, Mission.Visit, Point.OperationId), Point, Error),
        ECommit::Applied, Error))
    {
        return false;
    }
    CompleteVisitObjective(Point);
    Point.Route.RescuePhase = EGirlSaviorExpeditionCheckpointRescuePhase::Evacuated;
    const FName AwardMaterial(TEXT("EchoThread"));
    FGirlSaviorRescueObjectiveReceipt Rescue;
    Rescue.RunId = Point.RunId;
    Rescue.MissionId = Point.MissionId;
    Rescue.HeroineId = Point.Objective.ObjectiveId;
    Rescue.Awards.Add({AwardMaterial, 3});
    Point.RescueObjectiveAwards = Rescue.Awards;
    Point.Loot.AppliedRescueObjectiveId = Rescue.HeroineId;
    Point.Loot.Bag.MaterialCounts.FindOrAdd(AwardMaterial) += 3;
    const auto Evacuate = MakeIntent(*Save, Mission.Visit, Point.OperationId);
    if (!ExpectCommit(*this, TEXT("Verify evacuation with the active visit checkpoint"),
        Save->TrySaveVisitCheckpoint(Camp, Evacuate, Point, Error, &Rescue), ECommit::Applied, Error))
    {
        return false;
    }
    const int32 WritesAfterRescue = Campaign.Banks->Writes;
    ExpectCommit(*this, TEXT("Exact evacuation replay"),
        Save->TrySaveVisitCheckpoint(Camp, Evacuate, Point, Error, &Rescue), ECommit::AlreadyApplied, Error);
    TestEqual(TEXT("Evacuation replay writes no bank"), Campaign.Banks->Writes, WritesAfterRescue);

    const auto Intent = MakeIntent(*Save, Mission.Visit);
    const auto Request = MakeTerminalFixtureRequest(Mission, Point, EGirlSaviorExpeditionEnding::Defeated);
    if (!ExpectCommit(*this, TEXT("Settle death after verified evacuation"),
        Save->TrySettleVisit(*Camp.WeaponTable, Intent, Request, KnownMaterials, Error), ECommit::Applied, Error))
    {
        return false;
    }
    Save = Campaign.Open(*this);
    if (!Save) { return false; }
    const auto& State = *Save->GetCommittedCampaignState();
    const auto* Receipt = Save->GetPendingExpeditionResult();
    TestTrue(TEXT("Cold Camp retains one verified evacuation and a completed objective in the defeat report"),
        State.RescuedHeroineIds.Contains(Rescue.HeroineId) && State.RescueObjectiveReceipts.Num() == 1
        && State.RescueObjectiveReceipts[0] == Rescue && Receipt && Receipt->RunId == Rescue.RunId
        && Receipt->Report.Request.Ending == EGirlSaviorExpeditionEnding::Defeated
        && Receipt->Report.Request.Objective.bCompleted && !State.Visits.Active.RunId.IsValid()
        && !State.GetActiveExpeditionCheckpoint());
    TestEqual(TEXT("Death rounds the five Echo Thread down to two"), State.Warehouse.FindRef(AwardMaterial), 2);
    const int32 Writes = Campaign.Banks->Writes;
    ExpectCommit(*this, TEXT("Exact terminal defeat replay"),
        Save->TrySettleVisit(*Camp.WeaponTable, Intent, Request, KnownMaterials, Error), ECommit::AlreadyApplied, Error);
    return TestEqual(TEXT("Death replay writes no bank"), Campaign.Banks->Writes, Writes);
}

#endif
