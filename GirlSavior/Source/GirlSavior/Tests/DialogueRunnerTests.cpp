#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Story/GirlSaviorDialogueRunner.h"

namespace
{
const FName SceneId(TEXT("C01_M01"));
const FName EntryId(TEXT("C01_M01_Liora_D01"));
const FName SecondLineId(TEXT("C01_M01_Hero_D02"));
const FName QuestionId(TEXT("C01_M01_Liora_D03"));
const FName FirstChoiceId(TEXT("C01_M01_Hero_D04"));
const FName SecondChoiceId(TEXT("C01_M01_Hero_D05"));
const FName FirstReactionId(TEXT("C01_M01_Liora_D06"));
const FName SecondReactionId(TEXT("C01_M01_Liora_D07"));
const FName TerminalId(TEXT("C01_M01_Liora_D08"));
const FName MissingLineId(TEXT("C01_M01_Liora_D99"));

UDataTable* ImportDialogueTable(FAutomationTestBase& Test, const FString& FileName, UScriptStruct* RowType)
{
    const FString SourcePath = FPaths::ProjectDir() / TEXT("../Docs/Narrative/Dialogues") / FileName;
    FString Csv;
    if (!Test.TestTrue(*FString::Printf(TEXT("Read %s"), *SourcePath),
        FFileHelper::LoadFileToString(Csv, *SourcePath)))
    {
        return nullptr;
    }

    UDataTable* Table = NewObject<UDataTable>();
    Table->RowStruct = RowType;
    const TArray<FString> Problems = Table->CreateTableFromCSVString(Csv);
    for (const FString& Problem : Problems)
    {
        Test.AddError(FString::Printf(TEXT("%s: %s"), *FileName, *Problem));
    }
    return Problems.IsEmpty() ? Table : nullptr;
}

UDataTable* LoadIntroduction(FAutomationTestBase& Test, FGirlSaviorDialogueSceneRow& OutScene)
{
    const UDataTable* Scenes = ImportDialogueTable(Test, TEXT("Scenes.csv"),
        FGirlSaviorDialogueSceneRow::StaticStruct());
    const auto* Scene = Scenes
        ? Scenes->FindRow<FGirlSaviorDialogueSceneRow>(SceneId, TEXT("Dialogue runner test"), false)
        : nullptr;
    if (!Test.TestNotNull(TEXT("Introduction registry row"), Scene))
    {
        return nullptr;
    }
    OutScene = *Scene;
    return ImportDialogueTable(Test, Scene->SourceFile, FGirlSaviorDialogueRow::StaticStruct());
}

bool StartIntroduction(FAutomationTestBase& Test, FGirlSaviorDialogueRunner& Runner,
    const FGirlSaviorDialogueSceneRow& Scene, const UDataTable& Lines)
{
    FString Error;
    const bool bStarted = Runner.StartScene(SceneId, Scene, Lines, {true}, Error);
    return Test.TestTrue(*FString::Printf(TEXT("Start introduction: %s"), *Error), bStarted);
}

bool AdvanceToLine(FGirlSaviorDialogueRunner& Runner, FName TargetLineId)
{
    while (Runner.GetCurrentLineId() != TargetLineId)
    {
        if (!Runner.AdvanceLine())
        {
            return false;
        }
    }
    return true;
}

void CheckIntroductionReplies(FAutomationTestBase& Test, const FGirlSaviorDialogueRunner& Runner)
{
    Test.TestTrue(TEXT("Replies follow dialogue numbers"), Runner.GetAvailableChoiceIds() ==
        TArray<FName>{FirstChoiceId, SecondChoiceId});
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorDialogueRunnerBranchingTest, "GirlSavior.Story.DialogueRunner.Branching",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorDialogueRunnerBranchingTest::RunTest(const FString& Parameters)
{
    FGirlSaviorDialogueSceneRow Scene;
    UDataTable* Lines = LoadIntroduction(*this, Scene);
    if (!Lines)
    {
        return false;
    }

    FGirlSaviorDialogueRunner Runner;
    FString Error;
    TestFalse(TEXT("Introduction is blocked before rescue"), Runner.StartScene(SceneId, Scene, *Lines, {}, Error));
    TestTrue(TEXT("Blocked start leaves the runner closed"), Runner.GetSceneId().IsNone());
    for (const bool bUseFirstReply : {true, false})
    {
        if (!StartIntroduction(*this, Runner, Scene, *Lines))
        {
            return false;
        }
        TestEqual(TEXT("Start at the explicit entry"), Runner.GetCurrentLineId(), EntryId);
        TestTrue(TEXT("Starting again clears the draft"), Runner.GetSelectedChoiceIds().IsEmpty());
        TestFalse(TEXT("Entry cannot complete"), Runner.RequestCompletion());
        TestFalse(TEXT("Reply cannot be selected at entry"), Runner.SelectChoice(FirstChoiceId));
        TestTrue(TEXT("Advance to the second line"), Runner.AdvanceLine());
        TestEqual(TEXT("Second line"), Runner.GetCurrentLineId(), SecondLineId);
        if (!TestTrue(TEXT("Advance to the question"), AdvanceToLine(Runner, QuestionId)))
        {
            return false;
        }
        CheckIntroductionReplies(*this, Runner);
        TestFalse(TEXT("Cannot advance past an unanswered question"), Runner.AdvanceLine());
        TestFalse(TEXT("Foreign reply ID is rejected"), Runner.SelectChoice(TEXT("E01_S01_Hero_D04")));
        const FName ChoiceId = bUseFirstReply ? FirstChoiceId : SecondChoiceId;
        TestTrue(TEXT("Select the offered reply"), Runner.SelectChoice(ChoiceId));
        TestFalse(TEXT("Stale reply is rejected"), Runner.SelectChoice(ChoiceId));
        TestEqual(TEXT("Reply leads to its own reaction"), Runner.GetCurrentLineId(),
            bUseFirstReply ? FirstReactionId : SecondReactionId);
        TestFalse(TEXT("Reaction does not complete"), Runner.RequestCompletion());
        TestTrue(TEXT("Draft retains the selected reply"), Runner.GetSelectedChoiceIds() == TArray<FName>{ChoiceId});
        if (!TestTrue(TEXT("Advance to the common terminal"), AdvanceToLine(Runner, TerminalId)))
        {
            return false;
        }
        TestFalse(TEXT("Advance does not complete"), Runner.AdvanceLine());
        TestTrue(TEXT("Explicit completion is available"), Runner.RequestCompletion());
    }

    const auto* AuthoredReply = Lines->FindRow<FGirlSaviorDialogueRow>(
        FirstChoiceId, TEXT("Dialogue runner validation"));
    if (!TestNotNull(TEXT("First choice fixture exists"), AuthoredReply))
    {
        return false;
    }
    const FGirlSaviorDialogueRow OriginalRow = *AuthoredReply;
    const auto CheckInvalidReply = [this, &Runner, &Scene, Lines, &Error](const FGirlSaviorDialogueRow& InvalidRow,
        const TCHAR* Assertion)
    {
        Lines->AddRow(FirstChoiceId, InvalidRow);
        TestFalse(Assertion, Runner.StartScene(SceneId, Scene, *Lines, {true}, Error));
        TestFalse(TEXT("Graph validation reports a reason"), Error.IsEmpty());
        TestEqual(TEXT("Rejected scene keeps the prior position"), Runner.GetCurrentLineId(), TerminalId);
    };
    FGirlSaviorDialogueRow InvalidRow = OriginalRow;
    InvalidRow.NextRowName = MissingLineId;
    CheckInvalidReply(InvalidRow, TEXT("Reject a reply target missing from the table"));
    InvalidRow = OriginalRow;
    InvalidRow.Exit = EGirlSaviorDialogueExit::Complete;
    CheckInvalidReply(InvalidRow, TEXT("Reject a reply with both target and exit"));
    InvalidRow = OriginalRow;
    InvalidRow.ConditionId = TEXT("UnsupportedCondition");
    CheckInvalidReply(InvalidRow, TEXT("Reject an unsupported authored condition"));
    InvalidRow = OriginalRow;
    InvalidRow.DraftOutcomeId = TEXT("UnsupportedDraftOutcome");
    CheckInvalidReply(InvalidRow, TEXT("Reject an unsupported authored draft outcome"));

    Lines->AddRow(FirstChoiceId, OriginalRow);
    const auto* AuthoredReaction = Lines->FindRow<FGirlSaviorDialogueRow>(
        FirstReactionId, TEXT("Dialogue runner validation"));
    if (!TestNotNull(TEXT("First reaction fixture exists"), AuthoredReaction))
    {
        return false;
    }
    FGirlSaviorDialogueRow InvalidReaction = *AuthoredReaction;
    InvalidReaction.NextRowName = FirstReactionId;
    Lines->AddRow(FirstReactionId, InvalidReaction);
    TestFalse(TEXT("Reject a reachable branch with no ending"), Runner.StartScene(SceneId, Scene, *Lines, {true}, Error));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorDialogueRunnerRestoreTest, "GirlSavior.Story.DialogueRunner.Restore",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorDialogueRunnerRestoreTest::RunTest(const FString& Parameters)
{
    FGirlSaviorDialogueSceneRow Scene;
    const UDataTable* Lines = LoadIntroduction(*this, Scene);
    if (!Lines)
    {
        return false;
    }

    FGirlSaviorDialogueRunner Runner;
    FString Error;
    const auto CheckRestoration = [this, &Runner, &Scene, &Error](const UDataTable& Source)
    {
        TestEqual(TEXT("Restore to the unanswered question"),
            Runner.RestoreScene(SceneId, Scene, Source, {true}, QuestionId, {}, Error),
            EGirlSaviorDialogueRestoreResult::Restored);
        TestEqual(TEXT("Restored question ID"), Runner.GetCurrentLineId(), QuestionId);
        CheckIntroductionReplies(*this, Runner);
        TestTrue(TEXT("Unanswered question keeps an empty draft"), Runner.GetSelectedChoiceIds().IsEmpty());

        const TArray<FName> Draft{SecondChoiceId};
        TestEqual(TEXT("Restore to a reaction using its selected reply"),
            Runner.RestoreScene(SceneId, Scene, Source, {true}, SecondReactionId, Draft, Error),
            EGirlSaviorDialogueRestoreResult::Restored);
        TestEqual(TEXT("Restored reaction ID"), Runner.GetCurrentLineId(), SecondReactionId);
        TestTrue(TEXT("Restored draft is identical"), Runner.GetSelectedChoiceIds() == Draft);
        TestEqual(TEXT("Reject a previously unrescued visit snapshot"),
            Runner.RestoreScene(SceneId, Scene, Source, {}, SecondReactionId, Draft, Error),
            EGirlSaviorDialogueRestoreResult::PrerequisiteMissing);
        TestEqual(TEXT("Reject a saved line that no longer exists"),
            Runner.RestoreScene(SceneId, Scene, Source, {true}, MissingLineId, Draft, Error),
            EGirlSaviorDialogueRestoreResult::PositionUnavailable);
        TestEqual(TEXT("Reject a real line on the other branch"),
            Runner.RestoreScene(SceneId, Scene, Source, {true}, FirstReactionId, Draft, Error),
            EGirlSaviorDialogueRestoreResult::PositionUnavailable);
        TestEqual(TEXT("Reject a reply at the wrong point in the saved draft"),
            Runner.RestoreScene(SceneId, Scene, Source, {true}, TerminalId, {SecondChoiceId, FirstChoiceId}, Error),
            EGirlSaviorDialogueRestoreResult::PositionUnavailable);
        TestEqual(TEXT("Rejected restore preserves the live line"), Runner.GetCurrentLineId(), SecondReactionId);
        TestTrue(TEXT("Rejected restore preserves the live draft"), Runner.GetSelectedChoiceIds() == Draft);
    };

    CheckRestoration(*Lines);
    UDataTable* EditedLines = NewObject<UDataTable>();
    EditedLines->RowStruct = FGirlSaviorDialogueRow::StaticStruct();
    TArray<FName> RowNames = Lines->GetRowNames();
    RowNames.Sort([Lines](const FName Left, const FName Right)
    {
        return Lines->FindRow<FGirlSaviorDialogueRow>(Left, TEXT("Reordered dialogue"))->DialogueNumber >
            Lines->FindRow<FGirlSaviorDialogueRow>(Right, TEXT("Reordered dialogue"))->DialogueNumber;
    });
    for (const FName RowName : RowNames)
    {
        FGirlSaviorDialogueRow Row = *Lines->FindRow<FGirlSaviorDialogueRow>(RowName, TEXT("Reordered dialogue"));
        Row.Text = FText::FromString(RowName.ToString());
        EditedLines->AddRow(RowName, Row);
    }

    CheckRestoration(*EditedLines);
    if (TestNotNull(TEXT("Restored line has presentation data"), Runner.GetCurrentLine()))
    {
        TestEqual(TEXT("Restored line uses the edited text"), Runner.GetCurrentLine()->Text.ToString(),
            SecondReactionId.ToString());
    }
    EditedLines->EmptyTable();
    TestNotNull(TEXT("Runner owns its copy of the active line"), Runner.GetCurrentLine());
    TestTrue(TEXT("Runner can reach the terminal after the source table is cleared"), AdvanceToLine(Runner, TerminalId));
    TestTrue(TEXT("Restored branch still reaches completion"), Runner.RequestCompletion());
    return !HasAnyErrors();
}

#endif
