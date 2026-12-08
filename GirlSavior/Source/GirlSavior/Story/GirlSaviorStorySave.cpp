#include "Story/GirlSaviorStorySave.h"

#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"

namespace
{
bool HasSortedUniqueIds(TConstArrayView<FName> Ids)
{
    FName PreviousId;
    for (const FName Id : Ids)
    {
        if (Id.IsNone() || (!PreviousId.IsNone() && !PreviousId.LexicalLess(Id)))
        {
            return false;
        }
        PreviousId = Id;
    }
    return true;
}
}

bool FGirlSaviorStoryCheckpoint::IsStructurallyValid() const
{
    if (!IsSet())
    {
        return *this == FGirlSaviorStoryCheckpoint{};
    }
    return !CurrentLineId.IsNone()
        && !SelectedChoiceIds.Contains(NAME_None);
}

EGirlSaviorDialogueRestoreResult FGirlSaviorStoryCheckpoint::RestoreDialogue(
    const UGirlSaviorVisualNovelCatalog& Catalog, FGirlSaviorDialogueRunner& OutRunner, FString& OutError) const
{
    const UDataTable* Lines = nullptr;
    const auto* Scene = Catalog.FindBoundVisualNovelScene(SceneId, Lines);
    if (!Scene)
    {
        OutError = FString::Printf(TEXT("Saved scene '%s' is unavailable."), *SceneId.ToString());
        return EGirlSaviorDialogueRestoreResult::InvalidScene;
    }
    return OutRunner.RestoreScene(SceneId, *Scene, *Lines, {bLioraRescued}, CurrentLineId, SelectedChoiceIds, OutError);
}

bool FGirlSaviorCampaignStoryState::IsStructurallyValid() const
{
    if (!Checkpoint.IsStructurallyValid())
    {
        return false;
    }
    for (const auto& Entry : ReadMarksBySceneId)
    {
        if (Entry.Key.IsNone() || Entry.Value.LineIds.IsEmpty() || !HasSortedUniqueIds(Entry.Value.LineIds))
        {
            return false;
        }
    }
    TSet<FName> CompletedSceneIds;
    for (const FGirlSaviorStoryCompletion& Completion : Completions)
    {
        const auto& Position = Completion.TerminalPosition;
        if (!Position.IsSet() || !Position.IsStructurallyValid() || Position.SceneId == Checkpoint.SceneId
            || CompletedSceneIds.Contains(Position.SceneId) || !HasSortedUniqueIds(Completion.ReadLineIds))
        {
            return false;
        }
        const auto* Marks = ReadMarksBySceneId.Find(Position.SceneId);
        for (const FName LineId : Completion.ReadLineIds)
        {
            if (!Marks || !Marks->LineIds.Contains(LineId))
            {
                return false;
            }
        }
        CompletedSceneIds.Add(Position.SceneId);
    }
    using namespace GirlSavior::Story;
    using ERelationship = EGirlSaviorLioraRelationship;
    const bool bHasTrust = CompletedSceneIds.Contains(LioraTrustSceneId);
    const bool bHasCloseness = CompletedSceneIds.Contains(LioraClosenessSceneId);
    const bool bHasQualifyingRun = LioraClosenessQualifyingRunId.IsValid();
    return (LioraRelationship == ERelationship::Undecided || LioraRelationship == ERelationship::Friendship
            || LioraRelationship == ERelationship::Romance)
        && (!bHasTrust || CompletedSceneIds.Contains(LioraIntroductionSceneId))
        && (!bHasQualifyingRun || bHasTrust)
        && (bHasCloseness == (LioraRelationship != ERelationship::Undecided))
        && (!bHasCloseness || bHasQualifyingRun)
        && (!CompletedSceneIds.Contains(LioraFriendshipSceneId) || LioraRelationship == ERelationship::Friendship)
        && (!CompletedSceneIds.Contains(LioraRomanceSceneId) || LioraRelationship == ERelationship::Romance)
        && (!CompletedSceneIds.Contains(LioraRequestSceneId) || CompletedSceneIds.Contains(LioraIntroductionSceneId))
        && (!CompletedSceneIds.Contains(LioraHandoverSceneId) || CompletedSceneIds.Contains(LioraRequestSceneId))
        && (!CompletedSceneIds.Contains(LioraConductorSceneId)
            || (CompletedSceneIds.Contains(LioraHandoverSceneId) && LioraRelationship == ERelationship::Romance))
        && !CompletedSceneIds.Contains(LioraRouteTalkSceneId);
}

bool FGirlSaviorCampaignStoryState::HasRelationshipProgress() const
{
    using namespace GirlSavior::Story;
    return LioraClosenessQualifyingRunId.IsValid() || LioraRelationship != EGirlSaviorLioraRelationship::Undecided
        || HasCompletedScene(LioraTrustSceneId) || HasCompletedScene(LioraClosenessSceneId)
        || HasCompletedScene(LioraFriendshipSceneId) || HasCompletedScene(LioraRomanceSceneId);
}

bool FGirlSaviorCampaignStoryState::HasReadLine(const FName SceneId, const FName LineId) const
{
    const auto* Marks = ReadMarksBySceneId.Find(SceneId);
    return Marks && Marks->LineIds.Contains(LineId);
}

const FGirlSaviorStoryCompletion* FGirlSaviorCampaignStoryState::FindCompletion(const FName SceneId) const
{
    return Completions.FindByPredicate([SceneId](const FGirlSaviorStoryCompletion& Completion)
    {
        return Completion.TerminalPosition.SceneId == SceneId;
    });
}

void FGirlSaviorCampaignStoryState::MergeReadLines(const FName SceneId, TConstArrayView<FName> ReadLineIds)
{
    if (!ReadLineIds.IsEmpty())
    {
        auto& Marks = ReadMarksBySceneId.FindOrAdd(SceneId).LineIds;
        for (const FName LineId : ReadLineIds)
        {
            Marks.AddUnique(LineId);
        }
        Marks.Sort(FNameLexicalLess());
    }
}
