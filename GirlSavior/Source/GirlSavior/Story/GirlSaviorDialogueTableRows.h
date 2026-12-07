#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GirlSaviorDialogueTableRows.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class EGirlSaviorDialogueType : uint8
{
    Meet,
    Story,
    Talk,
    Date,
    Intimate,
    Request
};

UENUM(BlueprintType)
enum class EGirlSaviorDialogueRowType : uint8
{
    Line,
    Choice
};

UENUM(BlueprintType)
enum class EGirlSaviorDialogueExit : uint8
{
    None,
    Complete,
    Defer
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorDialogueRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName SceneId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName LocationId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    EGirlSaviorDialogueType DialogueType = EGirlSaviorDialogueType::Story;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName SpeakerId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (ClampMin = "1"))
    int32 DialogueNumber = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (MultiLine))
    FText Text;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName EmotionId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    EGirlSaviorDialogueRowType RowType = EGirlSaviorDialogueRowType::Line;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName FromRowName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName NextRowName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    EGirlSaviorDialogueExit Exit = EGirlSaviorDialogueExit::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName ConditionId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName DraftOutcomeId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (MultiLine))
    FString Direction;
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorDialogueSceneRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName LocationId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    EGirlSaviorDialogueType DialogueType = EGirlSaviorDialogueType::Story;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName FocusId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName Presentation;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName EntryRowName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (MultiLine))
    FString TriggerDescription;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName Replay;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName Status;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FString SourceFile;
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorDialogueSpeakerRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FText DisplayName;
};

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorDialogueEmotionRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName SpeakerId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName EmotionId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    TSoftObjectPtr<UTexture2D> Portrait;
};
