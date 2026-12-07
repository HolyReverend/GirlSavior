#include "Story/GirlSaviorVisualNovelSession.h"

#include "Internationalization/BreakIterator.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"

#define LOCTEXT_NAMESPACE "GirlSaviorVisualNovelSession"

namespace
{
constexpr float PortraitFocusSeconds = 0.16f;
const FName HeroSpeakerId(TEXT("Hero"));
const FName LioraSpeakerId(TEXT("Liora"));
}

bool UGirlSaviorVisualNovelSession::Initialize(const UGirlSaviorVisualNovelCatalog& Catalog, FName SceneId,
    const FGirlSaviorCampaignStoryState& Story, const FGirlSaviorStoryCheckpoint* ResumePoint,
    FGirlSaviorVisualNovelReadingOptions Options, FString& OutError)
{
    OutError.Reset();
    FGirlSaviorDialogueRunner NewRunner;
    const FGirlSaviorDialogueVisitFacts NewVisitFacts{ResumePoint ? ResumePoint->bLioraRescued : true};
    if (ResumePoint)
    {
        if (ResumePoint->SceneId != SceneId)
        {
            OutError = TEXT("The saved position belongs to a different visual novel scene.");
            return false;
        }
        if (ResumePoint->RestoreDialogue(Catalog, NewRunner, OutError) != EGirlSaviorDialogueRestoreResult::Restored)
        {
            return false;
        }
    }
    else
    {
        const UDataTable* Lines = nullptr;
        const auto* Scene = Catalog.FindBoundVisualNovelScene(SceneId, Lines);
        if (!Scene)
        {
            OutError = FString::Printf(TEXT("Visual novel scene '%s' is unavailable."), *SceneId.ToString());
            return false;
        }
        if (!NewRunner.StartScene(SceneId, *Scene, *Lines, NewVisitFacts, OutError))
        {
            return false;
        }
    }

    Runner = MoveTemp(NewRunner);
    VisitFacts = NewVisitFacts;
    const uint32 PreviousFocusRevision = View.FocusRevision;
    View = {};
    View.FocusRevision = PreviousFocusRevision;
    View.Options = Options;
    SpeakerNames.Reset();
    Catalog.Speakers->ForeachRow<FGirlSaviorDialogueSpeakerRow>(TEXT("Visual novel reader"),
        [this](const FName& SpeakerId, const FGirlSaviorDialogueSpeakerRow& Speaker)
        {
            SpeakerNames.Add(SpeakerId, Speaker.DisplayName);
        });
    const auto* ReadMarks = Story.ReadMarksBySceneId.Find(SceneId);
    CommittedReadLineIds = ReadMarks ? ReadMarks->LineIds : TArray<FName>();
    VisitReadLineIds.Reset();
    OverlayBeforeSaveError = EGirlSaviorVisualNovelOverlay::Menu;
    PresentCurrentLine(ResumePoint != nullptr);
    return true;
}

void UGirlSaviorVisualNovelSession::UpdateReadingOptions(FGirlSaviorVisualNovelReadingOptions Options)
{
    View.Options = Options;
    AutoWaitSeconds = 0.f;
    if (View.Overlay == EGirlSaviorVisualNovelOverlay::Reader && Runner.GetCurrentLine())
    {
        if (Options.bReducedMotion)
        {
            SettlePortraitFocus();
        }
        if (Options.bInstantText)
        {
            FinishTextReveal();
        }
    }
}

void UGirlSaviorVisualNovelSession::PresentCurrentLine(bool bShowSettledFrame)
{
    const auto& Line = *Runner.GetCurrentLine();
    View.LineId = Runner.GetCurrentLineId();
    View.SpeakerId = Line.SpeakerId;
    View.Speaker = GetSpeakerName(Line.SpeakerId);
    View.VisibleText = FText::GetEmpty();
    View.Choices.Reset();
    View.bCanAdvance = true;
    View.bCanComplete = false;
    ++View.FocusRevision;

    CurrentLineText = Line.Text.ToString();
    GraphemeEndOffsets.Reset();
    RevealedGraphemes = 0;
    GraphemeBudget = 0.f;
    bTextFullyRevealed = false;
    AutoWaitSeconds = 0.f;

    StartingPortraitFocus = FVector2D(View.HeroFocus, View.LioraFocus);
    TargetPortraitFocus = FVector2D(Line.SpeakerId == HeroSpeakerId ? 1.f : 0.f,
        Line.SpeakerId == LioraSpeakerId ? 1.f : 0.f);
    FocusElapsedSeconds = 0.f;
    if (bShowSettledFrame || View.Options.bReducedMotion || StartingPortraitFocus == TargetPortraitFocus)
    {
        SettlePortraitFocus();
    }

    if (View.bSkip && !HasReadCurrentLine())
    {
        StopAutomaticReading();
    }
    if (View.bSkip)
    {
        SettlePortraitFocus();
    }
    if (bShowSettledFrame || View.Options.bInstantText || View.bSkip || CurrentLineText.IsEmpty())
    {
        FinishTextReveal();
        return;
    }

    const auto Boundaries = FBreakIterator::GetCharacterBoundaryIterator();
    Boundaries->SetStringRef(CurrentLineText);
    Boundaries->ResetToBeginning();
    for (int32 EndOffset = Boundaries->MoveToNext(); EndOffset != INDEX_NONE; EndOffset = Boundaries->MoveToNext())
    {
        GraphemeEndOffsets.Add(EndOffset);
    }
    Boundaries->ClearString();
}

void UGirlSaviorVisualNovelSession::FinishTextReveal()
{
    if (bTextFullyRevealed)
    {
        return;
    }
    bTextFullyRevealed = true;
    View.VisibleText = Runner.GetCurrentLine()->Text;
    VisitReadLineIds.AddUnique(View.LineId);
    View.History.Add(FText::Format(LOCTEXT("HistoryLine", "{0}: {1}"), View.Speaker, View.VisibleText));
    ShowActionsForRevealedLine();
}

void UGirlSaviorVisualNovelSession::ShowActionsForRevealedLine()
{
    View.Choices.Reset();
    for (const FName ChoiceId : Runner.GetAvailableChoiceIds())
    {
        View.Choices.Add({ChoiceId, Runner.GetChoice(ChoiceId)->Text});
    }
    View.bCanAdvance = !Runner.GetCurrentLine()->NextRowName.IsNone();
    View.bCanComplete = Runner.RequestCompletion();
    if (!View.bCanAdvance)
    {
        ++View.FocusRevision;
        StopAutomaticReading();
    }
}

void UGirlSaviorVisualNovelSession::StopAutomaticReading()
{
    View.bAuto = false;
    View.bSkip = false;
    AutoWaitSeconds = 0.f;
}

bool UGirlSaviorVisualNovelSession::AdvanceToNextLine()
{
    if (!View.bCanAdvance || !Runner.AdvanceLine())
    {
        return false;
    }
    SettlePortraitFocus();
    PresentCurrentLine(false);
    return true;
}

void UGirlSaviorVisualNovelSession::TickReader(float DeltaSeconds)
{
    if (View.Overlay != EGirlSaviorVisualNovelOverlay::Reader || !Runner.GetCurrentLine() || DeltaSeconds <= 0.f)
    {
        return;
    }

    if (View.bSkip)
    {
        SettlePortraitFocus();
        FinishTextReveal();
        if (View.bSkip)
        {
            AdvanceToNextLine();
        }
        return;
    }

    const bool bReadyForAutoWait = bTextFullyRevealed && FocusElapsedSeconds >= PortraitFocusSeconds;
    if (View.Options.bReducedMotion)
    {
        SettlePortraitFocus();
    }
    else if (FocusElapsedSeconds < PortraitFocusSeconds)
    {
        FocusElapsedSeconds = FMath::Min(PortraitFocusSeconds, FocusElapsedSeconds + DeltaSeconds);
        const FVector2D Focus = FMath::Lerp(StartingPortraitFocus, TargetPortraitFocus,
            FocusElapsedSeconds / PortraitFocusSeconds);
        View.HeroFocus = static_cast<float>(Focus.X);
        View.LioraFocus = static_cast<float>(Focus.Y);
    }

    if (!bTextFullyRevealed)
    {
        GraphemeBudget += DeltaSeconds * FMath::Max(1, View.Options.CharactersPerSecond);
        const int32 GraphemesNowVisible =
            FMath::FloorToInt(FMath::Min(GraphemeBudget, static_cast<float>(GraphemeEndOffsets.Num())));
        if (View.Options.bInstantText || GraphemesNowVisible >= GraphemeEndOffsets.Num())
        {
            FinishTextReveal();
        }
        else if (GraphemesNowVisible > RevealedGraphemes)
        {
            RevealedGraphemes = GraphemesNowVisible;
            View.VisibleText = FText::AsCultureInvariant(CurrentLineText.Left(GraphemeEndOffsets[RevealedGraphemes - 1]));
        }
    }
    if (View.bAuto && bReadyForAutoWait)
    {
        AutoWaitSeconds += DeltaSeconds;
        if (AutoWaitSeconds >= View.Options.AutoDelaySeconds)
        {
            AdvanceToNextLine();
        }
    }
}

bool UGirlSaviorVisualNovelSession::HandleReaderAction(EGirlSaviorVisualNovelAction Action, FName ChoiceId)
{
    using EAction = EGirlSaviorVisualNovelAction;
    using EOverlay = EGirlSaviorVisualNovelOverlay;
    if (!Runner.GetCurrentLine())
    {
        return false;
    }
    if (Action == EAction::Back)
    {
        return CloseTopOverlay();
    }
    if (Action == EAction::OpenSettings && View.Overlay == EOverlay::Menu)
    {
        SetOverlay(EOverlay::Settings);
        return true;
    }
    if (View.Overlay != EOverlay::Reader)
    {
        return false;
    }

    switch (Action)
    {
    case EAction::Advance:
        StopAutomaticReading();
        if (!bTextFullyRevealed)
        {
            FinishTextReveal();
            return true;
        }
        return AdvanceToNextLine();
    case EAction::SelectChoice:
        if (const auto* Choice = bTextFullyRevealed ? Runner.GetChoice(ChoiceId) : nullptr)
        {
            View.History.Add(FText::Format(LOCTEXT("HistoryReply", "{0} (ответ): {1}"),
                GetSpeakerName(Choice->SpeakerId), Choice->Text));
            Runner.SelectChoice(ChoiceId);
            if (Runner.GetCurrentLineId() == View.LineId && Runner.GetCurrentExit() != EGirlSaviorDialogueExit::None)
            {
                ShowActionsForRevealedLine();
            }
            else
            {
                SettlePortraitFocus();
                PresentCurrentLine(false);
            }
            return true;
        }
        return false;
    case EAction::OpenMenu:
        SetOverlay(EOverlay::Menu);
        return true;
    case EAction::OpenHistory:
        SetOverlay(EOverlay::History);
        return true;
    case EAction::HidePanel:
        SetOverlay(EOverlay::Hidden);
        return true;
    case EAction::ToggleAuto:
    {
        const bool bEnable = !View.bAuto && View.bCanAdvance;
        StopAutomaticReading();
        View.bAuto = bEnable;
        return true;
    }
    case EAction::ToggleSkip:
    {
        const bool bEnable = !View.bSkip && View.bCanAdvance && HasReadCurrentLine();
        StopAutomaticReading();
        View.bSkip = bEnable;
        return true;
    }
    default:
        return false;
    }
}

bool UGirlSaviorVisualNovelSession::CloseTopOverlay()
{
    using EOverlay = EGirlSaviorVisualNovelOverlay;
    switch (View.Overlay)
    {
    case EOverlay::Reader:
    case EOverlay::Settings:
    case EOverlay::ConfirmDiscard:
    case EOverlay::ConfirmReplace:
        SetOverlay(EOverlay::Menu);
        return true;
    case EOverlay::SaveError:
        if (!View.bCanBackFromError)
        {
            return false;
        }
        SetOverlay(OverlayBeforeSaveError);
        return true;
    default:
        SetOverlay(EOverlay::Reader);
        return true;
    }
}

void UGirlSaviorVisualNovelSession::SetOverlay(EGirlSaviorVisualNovelOverlay Overlay, const FText& Status,
    bool bCanBackFromError)
{
    using EOverlay = EGirlSaviorVisualNovelOverlay;
    if (Overlay == EOverlay::SaveError && View.Overlay != EOverlay::SaveError)
    {
        OverlayBeforeSaveError = View.Overlay == EOverlay::Reader ? EOverlay::Reader : EOverlay::Menu;
    }
    if (View.Overlay != Overlay)
    {
        ++View.FocusRevision;
    }
    View.Overlay = Overlay;
    View.Status = Status;
    View.bCanBackFromError = bCanBackFromError;
    StopAutomaticReading();
}

FGirlSaviorStoryCheckpoint UGirlSaviorVisualNovelSession::GetCheckpoint() const
{
    FGirlSaviorStoryCheckpoint Checkpoint;
    Checkpoint.SceneId = Runner.GetSceneId();
    Checkpoint.CurrentLineId = Runner.GetCurrentLineId();
    Checkpoint.SelectedChoiceIds = Runner.GetSelectedChoiceIds();
    Checkpoint.bLioraRescued = VisitFacts.bLioraRescued;
    return Checkpoint;
}

bool UGirlSaviorVisualNovelSession::HasReadCurrentLine() const
{
    return VisitReadLineIds.Contains(View.LineId) || CommittedReadLineIds.Contains(View.LineId);
}

void UGirlSaviorVisualNovelSession::SettlePortraitFocus()
{
    FocusElapsedSeconds = PortraitFocusSeconds;
    View.HeroFocus = static_cast<float>(TargetPortraitFocus.X);
    View.LioraFocus = static_cast<float>(TargetPortraitFocus.Y);
}

FText UGirlSaviorVisualNovelSession::GetSpeakerName(FName SpeakerId) const
{
    if (const FText* DisplayName = SpeakerNames.Find(SpeakerId))
    {
        return *DisplayName;
    }
    return FText::FromName(SpeakerId);
}

#undef LOCTEXT_NAMESPACE
