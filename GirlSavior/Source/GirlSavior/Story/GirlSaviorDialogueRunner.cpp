#include "Story/GirlSaviorDialogueRunner.h"

#include "Story/GirlSaviorRelationshipProgression.h"
#include "Story/GirlSaviorStorySave.h"

namespace
{
using ERelationship = EGirlSaviorLioraRelationship;

ERelationship ResolveLioraDraftOutcome(const FName OutcomeId)
{
    static const FName FriendshipId(TEXT("LioraFriendship"));
    static const FName RomanceId(TEXT("LioraRomance"));
    if (OutcomeId == FriendshipId)
    {
        return ERelationship::Friendship;
    }
    return OutcomeId == RomanceId ? ERelationship::Romance : ERelationship::Undecided;
}

bool RejectRow(FString& OutError, const FName RowId, const TCHAR* Reason)
{
    OutError = FString::Printf(TEXT("Dialogue row '%s': %s"), *RowId.ToString(), Reason);
    return false;
}

bool MeetsVisitPrerequisites(const FName SceneId, const FGirlSaviorDialogueVisitFacts VisitFacts, FString& OutError)
{
    if (!GirlSavior::Story::GetLioraStorySceneLocation(SceneId).IsNone() && !VisitFacts.bLioraRescued)
    {
        OutError = TEXT("Liora's introduction requires her committed rescue.");
        return false;
    }
    return true;
}
}

bool FGirlSaviorDialogueRunner::StartScene(const FName SceneId, const FGirlSaviorDialogueSceneRow& Scene,
    const UDataTable& Lines, const FGirlSaviorDialogueVisitFacts VisitFacts, FString& OutError)
{
    FGirlSaviorDialogueRunner Candidate;
    if (!MeetsVisitPrerequisites(SceneId, VisitFacts, OutError)
        || !Candidate.LoadScene(SceneId, Scene, Lines, OutError))
    {
        return false;
    }

    *this = MoveTemp(Candidate);
    return true;
}

bool FGirlSaviorDialogueRunner::LoadScene(const FName SceneId, const FGirlSaviorDialogueSceneRow& Scene,
    const UDataTable& Lines, FString& OutError)
{
    OutError.Reset();
    if (SceneId.IsNone() || Scene.LocationId.IsNone() || Scene.Presentation != TEXT("VisualNovel")
        || Lines.GetRowStruct() != FGirlSaviorDialogueRow::StaticStruct())
    {
        OutError = TEXT("Expected a named visual novel scene and a dialogue line table.");
        return false;
    }

    ActiveSceneId = SceneId;
    const bool bCloseness = SceneId == GirlSavior::Story::LioraClosenessSceneId;
    TSet<int32> DialogueNumbers;
    for (const FName RowId : Lines.GetRowNames())
    {
        const auto* Row = Lines.FindRow<FGirlSaviorDialogueRow>(RowId, TEXT("Load dialogue scene"), false);
        if (!Row || RowId.IsNone() || Row->SceneId != SceneId || Row->LocationId != Scene.LocationId
            || Row->DialogueType != Scene.DialogueType)
        {
            return RejectRow(OutError, RowId, TEXT("row identity or scene context is invalid."));
        }
        if (Row->SpeakerId.IsNone() || Row->Text.IsEmptyOrWhitespace() || Row->DialogueNumber <= 0
            || DialogueNumbers.Contains(Row->DialogueNumber))
        {
            return RejectRow(OutError, RowId, TEXT("expected a speaker, text and a unique positive dialogue number."));
        }
        if (!Row->ConditionId.IsNone()
            || (!Row->DraftOutcomeId.IsNone() && (!bCloseness || Row->RowType != EGirlSaviorDialogueRowType::Choice
                || ResolveLioraDraftOutcome(Row->DraftOutcomeId) == ERelationship::Undecided)))
        {
            return RejectRow(OutError, RowId, TEXT("conditions and draft outcomes require registered native handlers."));
        }
        if (Row->Exit != EGirlSaviorDialogueExit::None && Row->Exit != EGirlSaviorDialogueExit::Complete
            && Row->Exit != EGirlSaviorDialogueExit::Defer)
        {
            return RejectRow(OutError, RowId, TEXT("unsupported exit."));
        }

        DialogueNumbers.Add(Row->DialogueNumber);
        Rows.Add(RowId, *Row);
    }

    const auto* Entry = Rows.Find(Scene.EntryRowName);
    if (!Entry || Entry->RowType != EGirlSaviorDialogueRowType::Line)
    {
        return RejectRow(OutError, Scene.EntryRowName, TEXT("scene entry must name a local line."));
    }

    for (const auto& Pair : Rows)
    {
        const FGirlSaviorDialogueRow& Row = Pair.Value;
        if (!Row.NextRowName.IsNone())
        {
            const auto* Target = Rows.Find(Row.NextRowName);
            if (!Target || Target->RowType != EGirlSaviorDialogueRowType::Line)
            {
                return RejectRow(OutError, Pair.Key, TEXT("next row must name a local line."));
            }
        }

        switch (Row.RowType)
        {
        case EGirlSaviorDialogueRowType::Line:
            if (!Row.FromRowName.IsNone())
            {
                return RejectRow(OutError, Pair.Key, TEXT("a line cannot name a choice parent."));
            }
            break;
        case EGirlSaviorDialogueRowType::Choice:
        {
            const auto* Parent = Rows.Find(Row.FromRowName);
            if (!Parent || Parent->RowType != EGirlSaviorDialogueRowType::Line)
            {
                return RejectRow(OutError, Pair.Key, TEXT("choice parent must name a local line."));
            }
            ChoicesByLineId.FindOrAdd(Row.FromRowName).Add(Pair.Key);
            break;
        }
        default:
            return RejectRow(OutError, Pair.Key, TEXT("unsupported row type."));
        }
    }

    if (!ValidateRoutes(Scene.EntryRowName, OutError))
    {
        return false;
    }
    for (auto& Pair : ChoicesByLineId)
    {
        Pair.Value.Sort([this](const FName Left, const FName Right)
        {
            return Rows.FindChecked(Left).DialogueNumber < Rows.FindChecked(Right).DialogueNumber;
        });
    }

    CurrentLineId = Scene.EntryRowName;
    EnteredLineIds.Add(CurrentLineId);
    return true;
}

bool FGirlSaviorDialogueRunner::ValidateRoutes(const FName EntryId, FString& OutError) const
{
    TMap<FName, TArray<FName>> Predecessors;
    TSet<FName> RowsWithExit;
    for (const auto& Pair : Rows)
    {
        const FGirlSaviorDialogueRow& Row = Pair.Value;
        const TArray<FName>* Choices = ChoicesByLineId.Find(Pair.Key);
        const bool bHasNext = !Row.NextRowName.IsNone();
        const bool bHasExit = Row.Exit != EGirlSaviorDialogueExit::None;
        const int32 RouteCount = static_cast<int32>(bHasNext) + static_cast<int32>(bHasExit)
            + static_cast<int32>(Choices != nullptr);
        if (RouteCount != 1)
        {
            return RejectRow(OutError, Pair.Key, TEXT("expected exactly one next line, choice group or explicit exit."));
        }

        if (bHasNext)
        {
            Predecessors.FindOrAdd(Row.NextRowName).Add(Pair.Key);
        }
        if (bHasExit)
        {
            RowsWithExit.Add(Pair.Key);
        }
        if (Choices)
        {
            for (const FName ChoiceId : *Choices)
            {
                Predecessors.FindOrAdd(ChoiceId).Add(Pair.Key);
            }
        }
    }

    TSet<FName> Reachable;
    TArray<FName> Pending{EntryId};
    while (!Pending.IsEmpty())
    {
        const FName RowId = Pending.Pop();
        if (Reachable.Contains(RowId))
        {
            continue;
        }
        Reachable.Add(RowId);

        const FName NextId = Rows.FindChecked(RowId).NextRowName;
        if (!NextId.IsNone())
        {
            Pending.Add(NextId);
        }
        if (const auto* Choices = ChoicesByLineId.Find(RowId))
        {
            Pending.Append(*Choices);
        }
    }

    // Walking backward from every terminal proves each admitted choice has a route to an exit.
    Pending = RowsWithExit.Array();
    while (!Pending.IsEmpty())
    {
        const FName RowId = Pending.Pop();
        if (const auto* Incoming = Predecessors.Find(RowId))
        {
            for (const FName PreviousId : *Incoming)
            {
                if (!RowsWithExit.Contains(PreviousId))
                {
                    RowsWithExit.Add(PreviousId);
                    Pending.Add(PreviousId);
                }
            }
        }
    }

    for (const auto& Pair : Rows)
    {
        if (!Reachable.Contains(Pair.Key))
        {
            return RejectRow(OutError, Pair.Key, TEXT("row cannot be reached from the entry."));
        }
        if (!RowsWithExit.Contains(Pair.Key))
        {
            return RejectRow(OutError, Pair.Key, TEXT("row has no path to an explicit exit."));
        }
    }
    if (ActiveSceneId == GirlSavior::Story::LioraClosenessSceneId)
    {
        struct FDraftPath
        {
            FName RowId;
            bool bHasDraft;
        };
        TSet<FName> VisitedWithDraft;
        TSet<FName> VisitedWithoutDraft;
        TArray<FDraftPath> DraftPaths{{EntryId, false}};
        while (!DraftPaths.IsEmpty())
        {
            const FDraftPath Path = DraftPaths.Pop();
            auto& Visited = Path.bHasDraft ? VisitedWithDraft : VisitedWithoutDraft;
            if (Visited.Contains(Path.RowId))
            {
                continue;
            }
            Visited.Add(Path.RowId);
            const auto& Row = Rows.FindChecked(Path.RowId);
            if (Path.bHasDraft && !Row.DraftOutcomeId.IsNone())
            {
                return RejectRow(OutError, Path.RowId, TEXT("multiple relationship choices on one path."));
            }
            const bool bHasDraft = Path.bHasDraft || !Row.DraftOutcomeId.IsNone();
            if ((Row.Exit == EGirlSaviorDialogueExit::Complete && !bHasDraft)
                || (Row.Exit == EGirlSaviorDialogueExit::Defer && bHasDraft))
            {
                return RejectRow(OutError, Path.RowId, TEXT("complete requires one relationship draft; defer requires none."));
            }
            if (!Row.NextRowName.IsNone())
            {
                DraftPaths.Add({Row.NextRowName, bHasDraft});
            }
            if (const auto* Choices = ChoicesByLineId.Find(Path.RowId))
            {
                for (const FName ChoiceId : *Choices)
                {
                    DraftPaths.Add({ChoiceId, bHasDraft});
                }
            }
        }
    }
    return true;
}

EGirlSaviorDialogueRestoreResult FGirlSaviorDialogueRunner::RestoreScene(const FName SceneId,
    const FGirlSaviorDialogueSceneRow& Scene, const UDataTable& Lines,
    const FGirlSaviorDialogueVisitFacts SavedVisitFacts, const FName SavedLineId,
    const TArray<FName>& SavedChoiceIds, FString& OutError)
{
    if (!MeetsVisitPrerequisites(SceneId, SavedVisitFacts, OutError))
    {
        return EGirlSaviorDialogueRestoreResult::PrerequisiteMissing;
    }

    FGirlSaviorDialogueRunner Candidate;
    if (!Candidate.LoadScene(SceneId, Scene, Lines, OutError))
    {
        return EGirlSaviorDialogueRestoreResult::InvalidScene;
    }

    const auto* SavedLine = Candidate.Rows.Find(SavedLineId);
    if (SavedLine && SavedLine->RowType == EGirlSaviorDialogueRowType::Line)
    {
        // Each straight segment ends at a choice or terminal in a validated graph.
        while (true)
        {
            const int32 ReplayedChoices = Candidate.SelectedChoiceIds.Num();
            if (Candidate.CurrentLineId == SavedLineId && ReplayedChoices == SavedChoiceIds.Num())
            {
                *this = MoveTemp(Candidate);
                return EGirlSaviorDialogueRestoreResult::Restored;
            }
            if (Candidate.AdvanceLine())
            {
                continue;
            }
            if (!SavedChoiceIds.IsValidIndex(ReplayedChoices)
                || !Candidate.SelectChoice(SavedChoiceIds[ReplayedChoices]))
            {
                break;
            }
        }
    }

    OutError = FString::Printf(TEXT("Saved dialogue position '%s' cannot be reached with the saved choices."),
        *SavedLineId.ToString());
    return EGirlSaviorDialogueRestoreResult::PositionUnavailable;
}

bool FGirlSaviorDialogueRunner::AdvanceLine()
{
    const auto* Line = GetCurrentLine();
    if (!Line || Line->NextRowName.IsNone())
    {
        return false;
    }

    CurrentLineId = Line->NextRowName;
    EnteredLineIds.Add(CurrentLineId);
    return true;
}

const FGirlSaviorDialogueRow* FGirlSaviorDialogueRunner::GetChoice(const FName ChoiceId) const
{
    const auto* Choices = ChoicesByLineId.Find(CurrentLineId);
    return SelectedChoiceExit == EGirlSaviorDialogueExit::None && Choices && Choices->Contains(ChoiceId)
        ? Rows.Find(ChoiceId)
        : nullptr;
}

TArray<FName> FGirlSaviorDialogueRunner::GetAvailableChoiceIds() const
{
    const auto* Choices = ChoicesByLineId.Find(CurrentLineId);
    return SelectedChoiceExit == EGirlSaviorDialogueExit::None && Choices ? *Choices : TArray<FName>();
}

bool FGirlSaviorDialogueRunner::SelectChoice(const FName ChoiceId)
{
    const auto* Choice = GetChoice(ChoiceId);
    if (!Choice)
    {
        return false;
    }

    SelectedChoiceIds.Add(ChoiceId);
    if (Choice->Exit == EGirlSaviorDialogueExit::None)
    {
        CurrentLineId = Choice->NextRowName;
        EnteredLineIds.Add(CurrentLineId);
    }
    else
    {
        SelectedChoiceExit = Choice->Exit;
    }
    return true;
}

EGirlSaviorDialogueExit FGirlSaviorDialogueRunner::GetCurrentExit() const
{
    if (SelectedChoiceExit != EGirlSaviorDialogueExit::None)
    {
        return SelectedChoiceExit;
    }

    const auto* Line = GetCurrentLine();
    return Line ? Line->Exit : EGirlSaviorDialogueExit::None;
}

bool FGirlSaviorDialogueRunner::RequestCompletion() const
{
    return GetCurrentExit() == EGirlSaviorDialogueExit::Complete;
}

ERelationship FGirlSaviorDialogueRunner::GetLioraRelationshipDraft() const
{
    for (const FName ChoiceId : SelectedChoiceIds)
    {
        const auto Draft = ResolveLioraDraftOutcome(Rows.FindChecked(ChoiceId).DraftOutcomeId);
        if (Draft != ERelationship::Undecided)
        {
            return Draft;
        }
    }
    return ERelationship::Undecided;
}
