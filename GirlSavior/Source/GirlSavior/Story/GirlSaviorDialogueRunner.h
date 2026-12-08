#pragma once

#include "Story/GirlSaviorDialogueTableRows.h"

enum class EGirlSaviorLioraRelationship : uint8;

enum class EGirlSaviorDialogueRestoreResult : uint8
{
    Restored,
    InvalidScene,
    PrerequisiteMissing,
    PositionUnavailable
};

struct FGirlSaviorDialogueVisitFacts
{
    bool bLioraRescued = false;
};

class GIRLSAVIOR_API FGirlSaviorDialogueRunner
{
public:
    bool StartScene(FName SceneId, const FGirlSaviorDialogueSceneRow& Scene, const UDataTable& Lines,
        FGirlSaviorDialogueVisitFacts VisitFacts, FString& OutError);
    EGirlSaviorDialogueRestoreResult RestoreScene(FName SceneId, const FGirlSaviorDialogueSceneRow& Scene,
        const UDataTable& Lines, FGirlSaviorDialogueVisitFacts SavedVisitFacts, FName SavedLineId,
        const TArray<FName>& SavedChoiceIds, FString& OutError);

    bool AdvanceLine();
    bool SelectChoice(FName ChoiceId);
    bool RequestCompletion() const;

    FName GetSceneId() const { return ActiveSceneId; }
    FName GetCurrentLineId() const { return CurrentLineId; }
    const FGirlSaviorDialogueRow* GetCurrentLine() const { return Rows.Find(CurrentLineId); }
    TArray<FName> GetAvailableChoiceIds() const;
    const FGirlSaviorDialogueRow* GetChoice(FName ChoiceId) const;
    const TArray<FName>& GetSelectedChoiceIds() const { return SelectedChoiceIds; }
    bool HasEnteredLine(FName LineId) const { return EnteredLineIds.Contains(LineId); }
    EGirlSaviorDialogueExit GetCurrentExit() const;
    EGirlSaviorLioraRelationship GetLioraRelationshipDraft() const;

private:
    bool LoadScene(FName SceneId, const FGirlSaviorDialogueSceneRow& Scene, const UDataTable& Lines,
        FString& OutError);
    bool ValidateRoutes(FName EntryId, FString& OutError) const;

    TMap<FName, FGirlSaviorDialogueRow> Rows;
    TMap<FName, TArray<FName>> ChoicesByLineId;
    FName ActiveSceneId;
    FName CurrentLineId;
    TArray<FName> SelectedChoiceIds;
    TSet<FName> EnteredLineIds;
    EGirlSaviorDialogueExit SelectedChoiceExit = EGirlSaviorDialogueExit::None;
};
