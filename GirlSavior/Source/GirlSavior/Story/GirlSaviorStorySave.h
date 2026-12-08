#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorStorySave.generated.h"

class FGirlSaviorDialogueRunner;
class UGirlSaviorVisualNovelCatalog;
enum class EGirlSaviorDialogueRestoreResult : uint8;

UENUM()
enum class EGirlSaviorLioraRelationship : uint8
{
    Undecided,
    Friendship,
    Romance
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorStoryCheckpoint
{
    GENERATED_BODY()

    UPROPERTY()
    FName SceneId;

    UPROPERTY()
    FName CurrentLineId;

    UPROPERTY()
    TArray<FName> SelectedChoiceIds;

    UPROPERTY()
    bool bLioraRescued = false;

    bool IsSet() const { return !SceneId.IsNone(); }
    bool IsStructurallyValid() const;
    bool operator==(const FGirlSaviorStoryCheckpoint&) const = default;
    EGirlSaviorDialogueRestoreResult RestoreDialogue(const UGirlSaviorVisualNovelCatalog& Catalog,
        FGirlSaviorDialogueRunner& OutRunner, FString& OutError) const;
};

USTRUCT()
struct FGirlSaviorStoryReadMarks
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FName> LineIds;
};

USTRUCT()
struct FGirlSaviorStoryCompletion
{
    GENERATED_BODY()

    UPROPERTY()
    FGirlSaviorStoryCheckpoint TerminalPosition;

    UPROPERTY()
    TArray<FName> ReadLineIds;

    bool operator==(const FGirlSaviorStoryCompletion&) const = default;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorCampaignStoryState
{
    GENERATED_BODY()

    UPROPERTY()
    FGirlSaviorStoryCheckpoint Checkpoint;

    UPROPERTY()
    TMap<FName, FGirlSaviorStoryReadMarks> ReadMarksBySceneId;

    UPROPERTY()
    TArray<FGirlSaviorStoryCompletion> Completions;

    UPROPERTY()
    FGuid LioraClosenessQualifyingRunId;

    UPROPERTY()
    EGirlSaviorLioraRelationship LioraRelationship = EGirlSaviorLioraRelationship::Undecided;

    bool HasRelationshipProgress() const;

    bool IsEmpty() const
    {
        return Checkpoint == FGirlSaviorStoryCheckpoint{} && ReadMarksBySceneId.IsEmpty() && Completions.IsEmpty()
            && !HasRelationshipProgress();
    }

    bool IsStructurallyValid() const;
    bool HasReadLine(FName SceneId, FName LineId) const;
    bool HasCompletedScene(FName SceneId) const { return FindCompletion(SceneId) != nullptr; }
    const FGirlSaviorStoryCompletion* FindCompletion(FName SceneId) const;
    void MergeReadLines(FName SceneId, TConstArrayView<FName> ReadLineIds);
};
