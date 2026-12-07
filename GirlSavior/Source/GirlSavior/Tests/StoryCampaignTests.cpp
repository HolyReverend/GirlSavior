#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"
#include "Story/GirlSaviorStorySave.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
using EStoryCommit = EGirlSaviorCampaignCommitResult;
using EStoryLoad = EGirlSaviorCampaignLoadStatus;

const FName IntroScene(TEXT("C01_M01"));
const FName EntryLine(TEXT("C01_M01_Liora_D01"));
const FName QuestionLine(TEXT("C01_M01_Liora_D03"));
const FName PortalReply(TEXT("C01_M01_Hero_D04"));
const FName StormReply(TEXT("C01_M01_Hero_D05"));
const FName PortalReaction(TEXT("C01_M01_Liora_D06"));
const FName StormReaction(TEXT("C01_M01_Liora_D07"));
const FName TerminalLine(TEXT("C01_M01_Liora_D08"));

FGirlSaviorStoryCheckpoint IntroPosition(FName LineId, FName ReplyId = NAME_None)
{
    FGirlSaviorStoryCheckpoint Position;
    Position.SceneId = IntroScene;
    Position.CurrentLineId = LineId;
    Position.bLioraRescued = true;
    if (!ReplyId.IsNone())
    {
        Position.SelectedChoiceIds.Add(ReplyId);
    }
    return Position;
}

enum class EStoryWriteFault { None, KeepPriorBytes, LoseReadback };

struct FStoryTestBanks
{
    TMap<FString, TArray<uint8>> BytesBySlot;
    FString UnavailableSlot;
    EStoryWriteFault Fault = EStoryWriteFault::None;
    int32 WriteAttempts = 0;
};

class FStoryTestStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    explicit FStoryTestStorage(TSharedRef<FStoryTestBanks> InBanks) : Banks(MoveTemp(InBanks)) {}

    FGirlSaviorSlotRead Read(const FString& SlotName) override
    {
        if (Banks->UnavailableSlot == SlotName)
        {
            return {EGirlSaviorSlotReadStatus::Unavailable, {}};
        }
        if (const auto* Bytes = Banks->BytesBySlot.Find(SlotName))
        {
            return {EGirlSaviorSlotReadStatus::Present, *Bytes};
        }
        return {EGirlSaviorSlotReadStatus::Missing, {}};
    }

    bool Write(const FString& SlotName, const TArray<uint8>& Bytes) override
    {
        ++Banks->WriteAttempts;
        if (Banks->Fault == EStoryWriteFault::KeepPriorBytes)
        {
            return false;
        }
        Banks->BytesBySlot.Add(SlotName, Bytes);
        if (Banks->Fault == EStoryWriteFault::LoseReadback)
        {
            Banks->UnavailableSlot = SlotName;
        }
        return true;
    }

private:
    TSharedRef<FStoryTestBanks> Banks;
};

struct FStoryCampaignFixture
{
    const FGuid Namespace = FGuid::NewGuid();
    const TSharedRef<FStoryTestBanks> Banks = MakeShared<FStoryTestBanks>();
    const TStrongObjectPtr<UGirlSaviorCampDefinition> Camp{LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"))};

    TStrongObjectPtr<UGirlSaviorCampaignSaveSubsystem> NewCampaign() const
    {
        TStrongObjectPtr<UGirlSaviorCampaignSaveSubsystem> Campaign(
            NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>()));
        Campaign->SetStorageForTests(MakeUnique<FStoryTestStorage>(Banks), Namespace);
        return Campaign;
    }

    bool CheckContent(FAutomationTestBase& Test) const
    {
        return Test.TestNotNull(TEXT("Saved Camp definition"), Camp.Get())
            && Test.TestNotNull(TEXT("Saved Camp weapon table"), Camp->WeaponTable.Get());
    }

    bool SaveRescuedLiora(FAutomationTestBase& Test, UGirlSaviorCampaignSaveSubsystem& Campaign, FText& Error) const
    {
        const FName Liora(TEXT("Liora"));
        return Test.TestEqual(TEXT("Commit Liora to the roster"),
            Campaign.TryCommitHeroineRescues(*Camp->WeaponTable, Campaign.GetCampaignId(), MakeArrayView(&Liora, 1),
                Error), EStoryCommit::Applied);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStoryCheckpointTest, "GirlSavior.Save.Campaign.StoryCheckpoint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStoryCheckpointTest::RunTest(const FString& Parameters)
{
    FStoryCampaignFixture Fixture;
    if (!Fixture.CheckContent(*this))
    {
        return false;
    }

    auto Campaign = Fixture.NewCampaign();
    FText Error;
    const auto& Camp = *Fixture.Camp;
    if (!TestEqual(TEXT("Open fresh Camp"), Campaign->EnsureCampaignLoaded(*Camp.WeaponTable, Error), EStoryLoad::Ready)
        || !Fixture.SaveRescuedLiora(*this, *Campaign, Error))
    {
        return false;
    }

    const FGuid CampaignId = Campaign->GetCampaignId();
    const FGirlSaviorStoryCheckpoint NoCheckpoint;
    const auto AtQuestion = IntroPosition(QuestionLine);
    const auto AtStormReaction = IntroPosition(StormReaction, StormReply);
    const FName OpeningMarks[] = {EntryLine, FName(TEXT("C01_M01_Hero_D02")), QuestionLine};
    const int64 RescuedGeneration = Campaign->GetGeneration();
    const auto RescuedBytes = Fixture.Banks->BytesBySlot;
    const int32 RescuedWrites = Fixture.Banks->WriteAttempts;

    TestEqual(TEXT("Wrong campaign cannot save a checkpoint"),
        Campaign->TrySaveStoryCheckpoint(Camp, FGuid::NewGuid(), AtQuestion, NoCheckpoint, OpeningMarks, Error),
        EStoryCommit::Rejected);
    TestEqual(TEXT("Choice draft must lead to the requested reaction"),
        Campaign->TrySaveStoryCheckpoint(Camp, CampaignId, IntroPosition(StormReaction, PortalReply),
            NoCheckpoint, OpeningMarks, Error), EStoryCommit::Rejected);
    TestEqual(TEXT("Invalid requests leave the generation intact"), Campaign->GetGeneration(), RescuedGeneration);
    TestEqual(TEXT("Invalid requests never write"), Fixture.Banks->WriteAttempts, RescuedWrites);
    TestTrue(TEXT("Invalid requests preserve rescued bytes"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(RescuedBytes));

    if (!TestEqual(TEXT("Save at the choice boundary"),
        Campaign->TrySaveStoryCheckpoint(Camp, CampaignId, AtQuestion, NoCheckpoint, OpeningMarks, Error),
        EStoryCommit::Applied))
    {
        return false;
    }
    TestEqual(TEXT("Checkpoint save advances one generation"), Campaign->GetGeneration(), RescuedGeneration + 1);
    TestEqual(TEXT("Checkpoint save writes one bank"), Fixture.Banks->WriteAttempts, RescuedWrites + 1);
    for (const auto& Bank : RescuedBytes)
    {
        TestTrue(TEXT("Checkpoint save preserves the prior verified bank"),
            Fixture.Banks->BytesBySlot.FindRef(Bank.Key) == Bank.Value);
    }

    const auto QuestionBytes = Fixture.Banks->BytesBySlot;
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Cold open the choice boundary"),
        Campaign->EnsureCampaignLoaded(*Camp.WeaponTable, Error), EStoryLoad::Ready))
    {
        return false;
    }
    const auto& QuestionStory = Campaign->GetCommittedCampaignState()->Story;
    TestEqual(TEXT("Saved current line"), QuestionStory.Checkpoint.CurrentLineId, QuestionLine);
    TestTrue(TEXT("Choice draft is empty at the question"), QuestionStory.Checkpoint.SelectedChoiceIds.IsEmpty());
    TestTrue(TEXT("Saved rescue fact survives reopening"), QuestionStory.Checkpoint.bLioraRescued);
    TestTrue(TEXT("Fully presented opening survives reopening"), QuestionStory.HasReadLine(IntroScene, EntryLine));
    TestFalse(TEXT("Unread branch is not marked"), QuestionStory.HasReadLine(IntroScene, StormReaction));
    TestTrue(TEXT("Cold open preserves bank bytes"), Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(QuestionBytes));

    const FName StormMark[] = {StormReaction};
    TestEqual(TEXT("Stale expected checkpoint cannot replace the saved question"),
        Campaign->TrySaveStoryCheckpoint(Camp, CampaignId, AtStormReaction, NoCheckpoint, StormMark, Error),
        EStoryCommit::Rejected);
    TestEqual(TEXT("Rejected replacement leaves question authoritative"),
        Campaign->GetCommittedCampaignState()->Story.Checkpoint.CurrentLineId, QuestionLine);
    TestTrue(TEXT("Rejected replacement preserves both banks"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(QuestionBytes));

    if (!TestEqual(TEXT("Replace the expected question with the chosen branch"),
        Campaign->TrySaveStoryCheckpoint(Camp, CampaignId, AtStormReaction, AtQuestion, StormMark, Error),
        EStoryCommit::Applied))
    {
        return false;
    }
    const auto& ReactionStory = Campaign->GetCommittedCampaignState()->Story;
    TestEqual(TEXT("Checkpoint retains the chosen branch"), ReactionStory.Checkpoint.CurrentLineId, StormReaction);
    TestTrue(TEXT("Selected reply is durable"), ReactionStory.Checkpoint.SelectedChoiceIds == AtStormReaction.SelectedChoiceIds);
    TestTrue(TEXT("Earlier marks survive replacement"), ReactionStory.HasReadLine(IntroScene, EntryLine));
    TestTrue(TEXT("Reaction mark is merged"), ReactionStory.HasReadLine(IntroScene, StormReaction));

    const auto ReactionBytes = Fixture.Banks->BytesBySlot;
    const int64 ReactionGeneration = Campaign->GetGeneration();
    auto OtherScene = AtStormReaction;
    OtherScene.SceneId = TEXT("C01_P01");
    Campaign->TryDiscardStoryCheckpoint(*Camp.WeaponTable, CampaignId, OtherScene, Error);
    TestEqual(TEXT("Discard for another scene preserves the current checkpoint"),
        Campaign->GetCommittedCampaignState()->Story.Checkpoint.CurrentLineId, StormReaction);
    TestEqual(TEXT("Discard for another scene preserves generation"), Campaign->GetGeneration(), ReactionGeneration);
    TestTrue(TEXT("Discard for another scene preserves both banks"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(ReactionBytes));

    if (!TestEqual(TEXT("Discard the matching checkpoint"),
        Campaign->TryDiscardStoryCheckpoint(*Camp.WeaponTable, CampaignId, AtStormReaction, Error), EStoryCommit::Applied))
    {
        return false;
    }
    const auto* Discarded = Campaign->GetCommittedCampaignState();
    TestTrue(TEXT("Discard clears the checkpoint"), Discarded->Story.Checkpoint.SceneId.IsNone());
    TestTrue(TEXT("Discard preserves permanent marks"), Discarded->Story.HasReadLine(IntroScene, EntryLine)
        && Discarded->Story.HasReadLine(IntroScene, StormReaction));
    TestEqual(TEXT("Discard advances one generation"), Campaign->GetGeneration(), ReactionGeneration + 1);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStoryCompletionTest, "GirlSavior.Save.Campaign.StoryCompletion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStoryCompletionTest::RunTest(const FString& Parameters)
{
    FStoryCampaignFixture Fixture;
    if (!Fixture.CheckContent(*this))
    {
        return false;
    }

    auto Campaign = Fixture.NewCampaign();
    FText Error;
    const auto& Camp = *Fixture.Camp;
    if (!TestEqual(TEXT("Open fresh Camp"), Campaign->EnsureCampaignLoaded(*Camp.WeaponTable, Error), EStoryLoad::Ready))
    {
        return false;
    }
    const FGuid CampaignId = Campaign->GetCampaignId();
    const auto AtPortalReaction = IntroPosition(PortalReaction, PortalReply);
    const auto AtPortalTerminal = IntroPosition(TerminalLine, PortalReply);
    const FName PortalMarks[] = {PortalReaction};
    const FName TerminalMarks[] = {TerminalLine};
    TestEqual(TEXT("Completion requires the committed rescue"),
        Campaign->TryCompleteStoryScene(Camp, CampaignId, AtPortalTerminal, TerminalMarks, Error), EStoryCommit::Rejected);
    TestEqual(TEXT("Completion without rescue never writes"), Fixture.Banks->WriteAttempts, 0);
    if (!Fixture.SaveRescuedLiora(*this, *Campaign, Error)
        || !TestEqual(TEXT("Save the portal reaction"),
            Campaign->TrySaveStoryCheckpoint(Camp, CampaignId, AtPortalReaction, {}, PortalMarks, Error),
            EStoryCommit::Applied))
    {
        return false;
    }

    const int64 CheckpointGeneration = Campaign->GetGeneration();
    const auto CheckpointBytes = Fixture.Banks->BytesBySlot;
    const int32 CheckpointWrites = Fixture.Banks->WriteAttempts;
    const FGirlSaviorCampaignState BeforeCompletion = *Campaign->GetCommittedCampaignState();
    TestEqual(TEXT("Cross-campaign completion is rejected"),
        Campaign->TryCompleteStoryScene(Camp, FGuid::NewGuid(), AtPortalTerminal, TerminalMarks, Error),
        EStoryCommit::Rejected);
    TestEqual(TEXT("Nonterminal position cannot complete"),
        Campaign->TryCompleteStoryScene(Camp, CampaignId, AtPortalReaction, PortalMarks, Error), EStoryCommit::Rejected);
    const FName InvalidMark[] = {PortalReply};
    TestEqual(TEXT("A reply choice cannot be recorded as a presented line"),
        Campaign->TryCompleteStoryScene(Camp, CampaignId, AtPortalTerminal, InvalidMark, Error), EStoryCommit::Rejected);
    const FName UnvisitedMark[] = {StormReaction};
    TestEqual(TEXT("Cannot mark unread rows from a different branch"),
        Campaign->TryCompleteStoryScene(Camp, CampaignId, AtPortalTerminal, UnvisitedMark, Error), EStoryCommit::Rejected);
    TestEqual(TEXT("Rejected completions never write"), Fixture.Banks->WriteAttempts, CheckpointWrites);

    Fixture.Banks->Fault = EStoryWriteFault::KeepPriorBytes;
    TestEqual(TEXT("A confirmed failed completion leaves the save unchanged"),
        Campaign->TryCompleteStoryScene(Camp, CampaignId, AtPortalTerminal, TerminalMarks, Error),
        EStoryCommit::FailedUnchanged);
    TestTrue(TEXT("Confirmed failure preserves both banks"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(CheckpointBytes));

    Fixture.Banks->Fault = EStoryWriteFault::LoseReadback;
    TestEqual(TEXT("A full write with lost readback is uncertain"),
        Campaign->TryCompleteStoryScene(Camp, CampaignId, AtPortalTerminal, TerminalMarks, Error), EStoryCommit::Uncertain);
    const auto& PendingStory = Campaign->GetCommittedCampaignState()->Story;
    TestEqual(TEXT("Uncertain write does not advance visible generation"), Campaign->GetGeneration(), CheckpointGeneration);
    TestEqual(TEXT("Uncertain write keeps the committed checkpoint"), PendingStory.Checkpoint.CurrentLineId, PortalReaction);
    TestFalse(TEXT("Uncertain write does not publish an outcome"), PendingStory.HasCompletedScene(IntroScene));
    TestFalse(TEXT("Uncertain write does not publish the terminal mark"), PendingStory.HasReadLine(IntroScene, TerminalLine));

    const auto WrittenBytes = Fixture.Banks->BytesBySlot;
    const int32 WritesAfterFault = Fixture.Banks->WriteAttempts;
    Fixture.Banks->UnavailableSlot.Reset();
    Fixture.Banks->Fault = EStoryWriteFault::None;
    auto Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Cold open verifies the written completion"),
        Reopened->EnsureCampaignLoaded(*Camp.WeaponTable, Error), EStoryLoad::Ready))
    {
        return false;
    }
    const auto& Completed = Reopened->GetCommittedCampaignState()->Story;
    TestTrue(TEXT("Terminal outcome survives cold open"), Completed.HasCompletedScene(IntroScene));
    TestTrue(TEXT("Completion cleared the matching checkpoint"), Completed.Checkpoint.SceneId.IsNone());
    TestTrue(TEXT("Cold completion preserves prior marks and records the terminal"),
        Completed.HasReadLine(IntroScene, PortalReaction) && Completed.HasReadLine(IntroScene, TerminalLine));
    TestEqual(TEXT("Cold completion advances one durable generation"), Reopened->GetGeneration(), CheckpointGeneration + 1);
    TestEqual(TEXT("Exact retry adopts the earlier write"),
        Campaign->TryCompleteStoryScene(Camp, CampaignId, AtPortalTerminal, TerminalMarks, Error), EStoryCommit::Applied);
    TestEqual(TEXT("Exact replay after reopening is already applied"),
        Reopened->TryCompleteStoryScene(Camp, CampaignId, AtPortalTerminal, TerminalMarks, Error),
        EStoryCommit::AlreadyApplied);
    TestEqual(TEXT("Another valid branch conflicts with the completed occurrence"),
        Reopened->TryCompleteStoryScene(Camp, CampaignId, IntroPosition(TerminalLine, StormReply), TerminalMarks, Error),
        EStoryCommit::Rejected);
    TestEqual(TEXT("Reconciliation and replays issue no writes"), Fixture.Banks->WriteAttempts, WritesAfterFault);
    TestTrue(TEXT("Reconciliation and replays preserve both banks"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(WrittenBytes));

    using namespace GirlSavior::CampaignStorage;
    FStoryCampaignFixture OtherCheckpointFixture;
    FBank OtherCheckpointBank;
    OtherCheckpointBank.CampaignId = CampaignId;
    OtherCheckpointBank.Generation = CheckpointGeneration;
    OtherCheckpointBank.State = BeforeCompletion;
    auto& OtherCheckpoint = OtherCheckpointBank.State.Story.Checkpoint;
    OtherCheckpoint.SceneId = TEXT("C01_P01");
    OtherCheckpoint.CurrentLineId = TEXT("C01_P01_Liora_D01");
    OtherCheckpoint.SelectedChoiceIds.Reset();
    if (!TestTrue(TEXT("Encode a structurally valid saved checkpoint for another scene"),
        EncodeCampaignBank(OtherCheckpointBank)))
    {
        return false;
    }

    const FString OtherCheckpointSlot = TEXT("CampaignTest_")
        + OtherCheckpointFixture.Namespace.ToString(EGuidFormats::Digits) + TEXT("_A");
    OtherCheckpointFixture.Banks->BytesBySlot.Add(OtherCheckpointSlot, OtherCheckpointBank.Bytes);
    auto WithOtherCheckpoint = OtherCheckpointFixture.NewCampaign();
    if (!TestEqual(TEXT("Open Camp with a different scene saved"),
        WithOtherCheckpoint->EnsureCampaignLoaded(*Camp.WeaponTable, Error), EStoryLoad::Ready)
        || !TestEqual(TEXT("Complete the introduction while another scene is saved"),
            WithOtherCheckpoint->TryCompleteStoryScene(Camp, CampaignId, AtPortalTerminal, TerminalMarks, Error),
            EStoryCommit::Applied))
    {
        return false;
    }
    const auto& OtherSceneStory = WithOtherCheckpoint->GetCommittedCampaignState()->Story;
    TestTrue(TEXT("Introduction is recorded alongside the unrelated checkpoint"), OtherSceneStory.HasCompletedScene(IntroScene));
    TestEqual(TEXT("Completion preserves the unrelated checkpoint scene"),
        OtherSceneStory.Checkpoint.SceneId, OtherCheckpoint.SceneId);
    TestEqual(TEXT("Completion preserves the unrelated checkpoint line"),
        OtherSceneStory.Checkpoint.CurrentLineId, OtherCheckpoint.CurrentLineId);

    return !HasAnyErrors();
}

#endif
