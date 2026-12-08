#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"
#include "Story/GirlSaviorDialogueTableRows.h"
#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Story/GirlSaviorStorySave.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRelationshipProgressionTest, "GirlSavior.Save.Campaign.Relationships.Progression",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRelationshipProgressionTest::RunTest(const FString& Parameters)
{
    FStoryCampaignFixture Fixture;
    if (!Fixture.CheckContent(*this))
    {
        return false;
    }

    TStrongObjectPtr<UGirlSaviorCampDefinition> Camp(DuplicateObject(Fixture.Camp.Get(), GetTransientPackage()));
    Camp->VisualNovelCatalog = DuplicateObject(Fixture.Camp->VisualNovelCatalog.Get(), Camp.Get());
    auto& Catalog = *Camp->VisualNovelCatalog;
    Catalog.Scenes = DuplicateObject(Catalog.Scenes.Get(), &Catalog);
    auto* Lines = NewObject<UDataTable>(&Catalog);
    Lines->RowStruct = FGirlSaviorDialogueRow::StaticStruct();
    const FName TrustId(TEXT("C02_S01"));
    const FName TrustLineId(TEXT("C02_S01_Liora_D01"));
    FGirlSaviorDialogueSceneRow TrustScene;
    TrustScene.LocationId = TEXT("ExpeditionTable");
    TrustScene.DialogueType = EGirlSaviorDialogueType::Story;
    TrustScene.Presentation = TEXT("VisualNovel");
    TrustScene.EntryRowName = TrustLineId;
    TrustScene.Replay = TEXT("OncePerCampaign");
    TrustScene.Status = TEXT("Draft");
    Catalog.Scenes->AddRow(TrustId, TrustScene);
    FGirlSaviorDialogueRow TrustLine;
    TrustLine.SceneId = TrustId;
    TrustLine.LocationId = TrustScene.LocationId;
    TrustLine.DialogueType = TrustScene.DialogueType;
    TrustLine.SpeakerId = TEXT("Liora");
    TrustLine.DialogueNumber = 1;
    TrustLine.Text = FText::FromString(TEXT("A test line about the old crossing."));
    TrustLine.Exit = EGirlSaviorDialogueExit::Complete;
    Lines->AddRow(TrustLineId, TrustLine);
    Catalog.LinesBySceneId.Add(TrustId, Lines);

    FText Error;
    auto Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open Camp"), Campaign->EnsureCampaignLoaded(*Camp->WeaponTable, Error), EStoryLoad::Ready)
        || !Fixture.SaveRescuedLiora(*this, *Campaign, Error))
    {
        return false;
    }

    FGirlSaviorStoryCheckpoint TrustPosition;
    TrustPosition.SceneId = TrustId;
    TrustPosition.CurrentLineId = TrustLineId;
    TrustPosition.bLioraRescued = true;
    const FName TrustMarks[] = {TrustLineId};
    const FName IntroMarks[] = {TerminalLine};
    const FGuid CampaignId = Campaign->GetCampaignId();
    const int64 RescuedGeneration = Campaign->GetGeneration();
    if (!TestEqual(TEXT("Trust requires the completed introduction"),
        Campaign->TryCompleteStoryScene(*Camp, CampaignId, TrustPosition, TrustMarks, Error), EStoryCommit::Rejected))
    {
        return false;
    }
    TestEqual(TEXT("Out-of-order completion cannot publish a bank"), Campaign->GetGeneration(), RescuedGeneration);
    TestEqual(TEXT("Complete the introduction"), Campaign->TryCompleteStoryScene(*Camp, CampaignId,
        IntroPosition(TerminalLine, PortalReply), IntroMarks, Error), EStoryCommit::Applied);
    TestEqual(TEXT("The completed introduction permits trust"),
        Campaign->TryCompleteStoryScene(*Camp, CampaignId, TrustPosition, TrustMarks, Error), EStoryCommit::Applied);
    TestTrue(TEXT("Trust is durable"), Campaign->GetCommittedCampaignState()->Story.HasCompletedScene(TrustId));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRelationshipWritesTest, "GirlSavior.Save.Campaign.Relationships.Writes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRelationshipWritesTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    using ERelationship = EGirlSaviorLioraRelationship;
    const FName ClosenessId(TEXT("C02_S02"));
    const FName Drafts[] = {TEXT("C02_S02_Hero_D05"), TEXT("C02_S02_Hero_D06")};
    const ERelationship Outcomes[] = {ERelationship::Friendship, ERelationship::Romance};
    for (int32 Branch = 0; Branch < UE_ARRAY_COUNT(Drafts); ++Branch)
    {
        FStoryCampaignFixture Fixture;
        if (!Fixture.CheckContent(*this))
        {
            return false;
        }
        const auto& Camp = *Fixture.Camp;
        FText Error;
        auto Campaign = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Open clean campaign"), Campaign->EnsureCampaignLoaded(*Camp.WeaponTable, Error), EStoryLoad::Ready)
            || !Fixture.SaveRescuedLiora(*this, *Campaign, Error))
        {
            return false;
        }
        const FGuid CampaignId = Campaign->GetCampaignId();
        FBank Eligible;
        Eligible.CampaignId = CampaignId;
        Eligible.Generation = Campaign->GetGeneration() + 1;
        Eligible.State = *Campaign->GetCommittedCampaignState();
        auto& Story = Eligible.State.Story;
        Story.Completions.Add({IntroPosition(TerminalLine, PortalReply), {}});
        FGirlSaviorStoryCheckpoint Trust;
        Trust.SceneId = TEXT("C02_S01");
        Trust.CurrentLineId = TEXT("C02_S01_Liora_D13");
        Trust.bLioraRescued = true;
        Story.Completions.Add({Trust, {}});
        Story.LioraClosenessQualifyingRunId = FGuid::NewGuid();
        if (!TestTrue(TEXT("Encode eligible story fixture"), EncodeCampaignBank(Eligible)))
        {
            return false;
        }
        const FString Slot = TEXT("CampaignTest_") + Fixture.Namespace.ToString(EGuidFormats::Digits) + TEXT("_B");
        Fixture.Banks->BytesBySlot.Add(Slot, Eligible.Bytes);
        Campaign = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Reopen eligible campaign"),
            Campaign->EnsureCampaignLoaded(*Camp.WeaponTable, Error), EStoryLoad::Ready))
        {
            return false;
        }

        const UDataTable* Lines = nullptr;
        const auto* Scene = Camp.VisualNovelCatalog->FindBoundVisualNovelScene(ClosenessId, Lines);
        FGirlSaviorDialogueRunner AtQuestion;
        FString GraphError;
        if (!TestNotNull(TEXT("Saved closeness binding"), Scene)
            || !TestTrue(TEXT("Start closeness graph"), AtQuestion.StartScene(ClosenessId, *Scene, *Lines, {true}, GraphError)))
        {
            return false;
        }
        while (AtQuestion.AdvanceLine())
        {
        }
        const auto Position = [&ClosenessId](const FGirlSaviorDialogueRunner& Runner)
        {
            FGirlSaviorStoryCheckpoint Point;
            Point.SceneId = ClosenessId;
            Point.CurrentLineId = Runner.GetCurrentLineId();
            Point.SelectedChoiceIds = Runner.GetSelectedChoiceIds();
            Point.bLioraRescued = true;
            return Point;
        };
        const auto Question = Position(AtQuestion);
        const FName QuestionMarks[] = {Question.CurrentLineId};
        if (!TestEqual(TEXT("Save at the question"),
            Campaign->TrySaveStoryCheckpoint(Camp, CampaignId, Question, {}, QuestionMarks, Error), EStoryCommit::Applied))
        {
            return false;
        }
        auto Deferred = AtQuestion;
        if (!TestTrue(TEXT("Choose postpone"), Deferred.SelectChoice(TEXT("C02_S02_Hero_D07")))
            || !TestEqual(TEXT("Verified defer clears just the matching saved point"),
                Campaign->TryDeferStoryScene(Camp, CampaignId, Position(Deferred), Question, Error), EStoryCommit::Applied))
        {
            return false;
        }
        const auto& AfterDefer = *Campaign->GetCommittedCampaignState();
        TestFalse(TEXT("Defer clears the saved draft"), AfterDefer.Story.Checkpoint.IsSet());
        TestFalse(TEXT("Defer does not complete closeness"), AfterDefer.Story.HasCompletedScene(ClosenessId));
        TestTrue(TEXT("The postponed conversation can start again"),
            GirlSavior::Story::CanStartLioraStoryScene(AfterDefer, ClosenessId));
        TestEqual(TEXT("Relationship remains undecided"), AfterDefer.Story.LioraRelationship, ERelationship::Undecided);
        TestTrue(TEXT("Prior read marks survive defer"), AfterDefer.Story.HasReadLine(ClosenessId, Question.CurrentLineId));

        auto Chosen = AtQuestion;
        if (!TestTrue(TEXT("Select relationship reply"), Chosen.SelectChoice(Drafts[Branch])))
        {
            return false;
        }
        auto DraftPosition = Position(Chosen);
        TestEqual(TEXT("Save after selecting a reply"), Campaign->TrySaveStoryCheckpoint(Camp, CampaignId, DraftPosition,
            {}, {}, Error), EStoryCommit::Applied);
        TestEqual(TEXT("A saved reply is not a committed branch"), Campaign->GetCommittedCampaignState()->Story.LioraRelationship,
            ERelationship::Undecided);
        while (Chosen.AdvanceLine())
        {
        }
        const auto Terminal = Position(Chosen);
        if (!TestEqual(TEXT("Confirm the branch"), Campaign->TryCompleteStoryScene(Camp, CampaignId, Terminal,
            DraftPosition, {}, Error), EStoryCommit::Applied))
        {
            return false;
        }
        auto Reopened = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Reopen completed branch"),
            Reopened->EnsureCampaignLoaded(*Camp.WeaponTable, Error), EStoryLoad::Ready))
        {
            return false;
        }
        const auto& Committed = Reopened->GetCommittedCampaignState()->Story;
        TestEqual(TEXT("Committed branch survives cold open"), Committed.LioraRelationship, Outcomes[Branch]);
        TestFalse(TEXT("Committed branch clears checkpoint"), Committed.Checkpoint.IsSet());
        TestEqual(TEXT("Exact branch replay is already applied"), Reopened->TryCompleteStoryScene(Camp, CampaignId,
            Terminal, DraftPosition, {}, Error), EStoryCommit::AlreadyApplied);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRelationshipCompatibilityTest, "GirlSavior.Save.Campaign.Relationships.Compatibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRelationshipCompatibilityTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FString Path;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorV14StoryBank="), Path))
    {
        AddInfo(TEXT("Use -GirlSaviorV14StoryBank=<genuine v14 checkpoint bank> to run the compatibility fixture."));
        return true;
    }
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Load genuine compatibility fixture"), FFileHelper::LoadFileToArray(Bytes, *Path)))
    {
        return false;
    }
    const FBank Old = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bytes});
    if (!TestEqual(TEXT("Fixture is a valid v14 bank"), Old.Status, EBankStatus::Valid)
        || !TestEqual(TEXT("Fixture schema version"), Old.SchemaVersion, 14)
        || !TestTrue(TEXT("Fixture contains a genuine introduction checkpoint"), Old.State.Story.Checkpoint.SceneId == IntroScene))
    {
        return false;
    }
    TestFalse(TEXT("Old record supplies default relationship milestones"), Old.State.Story.HasRelationshipProgress());
    FStoryCampaignFixture Fixture;
    if (!Fixture.CheckContent(*this))
    {
        return false;
    }
    const FString Slot = TEXT("CampaignTest_") + Fixture.Namespace.ToString(EGuidFormats::Digits) + TEXT("_A");
    Fixture.Banks->BytesBySlot.Add(Slot, Bytes);
    auto Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Open the old campaign"),
        Campaign->EnsureCampaignLoaded(*Fixture.Camp->WeaponTable, Error), EStoryLoad::Ready))
    {
        return false;
    }
    TestEqual(TEXT("Read does not rewrite either bank"), Fixture.Banks->WriteAttempts, 0);
    TestTrue(TEXT("Read preserves all original bytes"), Fixture.Banks->BytesBySlot.FindChecked(Slot) == Bytes);
    const auto& Position = Old.State.Story.Checkpoint;
    TestTrue(TEXT("Old draft remains intact"), Campaign->GetCommittedCampaignState()->Story.Checkpoint == Position);
    TestEqual(TEXT("First explicit write clears the old checkpoint"),
        Campaign->TryDiscardStoryCheckpoint(*Fixture.Camp->WeaponTable, Old.CampaignId, Position, Error), EStoryCommit::Applied);
    TestTrue(TEXT("First new write preserves the original partner bank"), Fixture.Banks->BytesBySlot.FindChecked(Slot) == Bytes);
    TestEqual(TEXT("First new write creates one generation"), Campaign->GetGeneration(), Old.Generation + 1);
    const FString PartnerSlot = Slot.LeftChop(1) + TEXT("B");
    if (const auto* Partner = Fixture.Banks->BytesBySlot.Find(PartnerSlot))
    {
        const auto Upgraded = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, *Partner});
        TestEqual(TEXT("New target bank is a valid v15 bank"), Upgraded.Status, EBankStatus::Valid);
        TestEqual(TEXT("New target bank uses the current schema"), Upgraded.SchemaVersion, 15);
        TestTrue(TEXT("The upgrade preserves the prior read mark"), Upgraded.State.Story.HasReadLine(
            Position.SceneId, Position.CurrentLineId) == Old.State.Story.HasReadLine(Position.SceneId, Position.CurrentLineId));
    }
    else
    {
        AddError(TEXT("The verified write did not create its partner bank."));
    }

    return !HasAnyErrors();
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
