#pragma once

#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorStorySave.h"
#include "Story/GirlSaviorVisualNovelView.h"
#include "GirlSaviorVisualNovelSession.generated.h"

UCLASS(Transient)
class GIRLSAVIOR_API UGirlSaviorVisualNovelSession : public UObject
{
    GENERATED_BODY()

public:
    bool Initialize(const UGirlSaviorVisualNovelCatalog& Catalog, FName SceneId,
        const FGirlSaviorCampaignStoryState& Story, const FGirlSaviorStoryCheckpoint* ResumePoint,
        FGirlSaviorVisualNovelReadingOptions Options, FString& OutError);
    const FGirlSaviorVisualNovelView& GetView() const { return View; }
    void UpdateReadingOptions(FGirlSaviorVisualNovelReadingOptions Options);
    void TickReader(float DeltaSeconds);
    bool HandleReaderAction(EGirlSaviorVisualNovelAction Action, FName ChoiceId = NAME_None);
    void SetOverlay(EGirlSaviorVisualNovelOverlay Overlay, const FText& Status = FText::GetEmpty(),
        bool bCanBackFromError = false);
    FGirlSaviorStoryCheckpoint GetCheckpoint() const;
    EGirlSaviorDialogueExit GetCurrentExit() const { return Runner.GetCurrentExit(); }
    const TArray<FName>& GetReadLineIds() const { return VisitReadLineIds; }

private:
    void PresentCurrentLine(bool bShowSettledFrame);
    void FinishTextReveal();
    void ShowActionsForRevealedLine();
    void StopAutomaticReading();
    bool AdvanceToNextLine();
    bool CloseTopOverlay();
    bool HasReadCurrentLine() const;
    void SettlePortraitFocus();
    FText GetSpeakerName(FName SpeakerId) const;

    FGirlSaviorDialogueRunner Runner;
    FGirlSaviorDialogueVisitFacts VisitFacts;
    FGirlSaviorVisualNovelView View;
    TMap<FName, FText> SpeakerNames;
    TArray<FName> CommittedReadLineIds;
    TArray<FName> VisitReadLineIds;
    TArray<int32> GraphemeEndOffsets;
    FString CurrentLineText;
    int32 RevealedGraphemes = 0;
    float GraphemeBudget = 0.f;
    float AutoWaitSeconds = 0.f;
    float FocusElapsedSeconds = 0.f;
    FVector2D StartingPortraitFocus = FVector2D::ZeroVector;
    FVector2D TargetPortraitFocus = FVector2D::ZeroVector;
    EGirlSaviorVisualNovelOverlay OverlayBeforeSaveError = EGirlSaviorVisualNovelOverlay::Menu;
    bool bTextFullyRevealed = false;
};
