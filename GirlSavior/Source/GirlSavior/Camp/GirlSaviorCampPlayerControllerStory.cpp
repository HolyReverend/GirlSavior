#include "Camp/GirlSaviorCampPlayerController.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampUpgradeWidget.h"
#include "Core/GirlSaviorGameUserSettings.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"
#include "Story/GirlSaviorVisualNovelSession.h"
#include "Story/GirlSaviorVisualNovelWidget.h"
#include "TimerManager.h"
#include "UObject/StrongObjectPtrTemplates.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampStory"

namespace
{
const FName CampfireIntroductionId(TEXT("C01_M01"));
using EStoryAction = EGirlSaviorVisualNovelAction;
using EStoryOverlay = EGirlSaviorVisualNovelOverlay;
using EStoryCommit = EGirlSaviorCampaignCommitResult;

bool IsStoryCampReady(const FGirlSaviorCampaignState* State)
{
    return State && State->ResumeDestination == EGirlSaviorResumeDestination::Camp
        && !State->GetActiveExpeditionCheckpoint() && !State->PendingExpeditionResultRunId.IsValid();
}

bool CanStartCampfireIntroduction(const FGirlSaviorCampaignState& State, const UGirlSaviorVisualNovelCatalog* Catalog)
{
    if (!Catalog || !State.RescuedHeroineIds.Contains(TEXT("Liora")) || State.Story.HasCompletedScene(CampfireIntroductionId))
    {
        return false;
    }
    const UDataTable* Lines = nullptr;
    const auto* Scene = Catalog->FindBoundVisualNovelScene(CampfireIntroductionId, Lines);
    FGirlSaviorDialogueRunner Runner;
    FString Error;
    return Scene && Runner.StartScene(CampfireIntroductionId, *Scene, *Lines, {true}, Error);
}

UTexture2D* LoadCampfirePortrait(const UGirlSaviorVisualNovelCatalog& Catalog, const FName RowId)
{
    if (!Catalog.Emotions || Catalog.Emotions->GetRowStruct() != FGirlSaviorDialogueEmotionRow::StaticStruct())
    {
        return nullptr;
    }
    const auto* Row = Catalog.Emotions->FindRow<FGirlSaviorDialogueEmotionRow>(RowId, TEXT("Campfire intro portraits"), false);
    return Row ? Row->Portrait.LoadSynchronous() : nullptr;
}

bool StoryCommitSucceeded(const EStoryCommit Result)
{
    return Result == EStoryCommit::Applied || Result == EStoryCommit::AlreadyApplied || Result == EStoryCommit::NoChange;
}
}

void AGirlSaviorCampPlayerController::RefreshCampfireStoryOffer(FGirlSaviorCampUpgradeView& View) const
{
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Camp = ResolveAuthoredCampCatalog();
    if (!Camp || !IsStoryCampReady(State))
    {
        return;
    }
    View.StoryStatus = StoryOfferStatus;
    if (StoryRecoveryPoint && Save->GetCampaignId() == StoryCampaignId
        && (PendingStoryAction.IsSet() || *StoryRecoveryPoint == State->Story.Checkpoint))
    {
        View.bCanBack = !PendingStoryAction.IsSet();
        if (PendingStoryAction.IsSet())
        {
            auto& RetryAction = StoryRecoveryRestart.Get(false) ? View.StoryRestartAction : View.StoryDiscardAction;
            RetryAction = LOCTEXT("RetryRecovery", "Повторить проверку");
            return;
        }
        if (!StoryRecoveryRestart.IsSet() || StoryRecoveryRestart.GetValue())
        {
            if (CanStartCampfireIntroduction(*State, Camp->VisualNovelCatalog))
            {
                View.StoryRestartAction = StoryRecoveryRestart.IsSet()
                    ? LOCTEXT("ConfirmRestart", "Подтвердить перезапуск") : LOCTEXT("Restart", "Начать сцену заново");
            }
        }
        if (!StoryRecoveryRestart.IsSet() || !StoryRecoveryRestart.GetValue())
        {
            View.StoryDiscardAction = StoryRecoveryRestart.IsSet()
                ? LOCTEXT("ConfirmReset", "Подтвердить сброс") : LOCTEXT("Reset", "Сбросить сохранённую точку");
        }
        return;
    }
    if (State->Story.Checkpoint.SceneId == CampfireIntroductionId)
    {
        View.StoryAction = LOCTEXT("Resume", "Продолжить сцену");
    }
    else if (CanStartCampfireIntroduction(*State, Camp->VisualNovelCatalog))
    {
        View.StoryAction = LOCTEXT("Introduction", "Знакомство с Лиорой");
    }
}

void AGirlSaviorCampPlayerController::RequestCampfireStory()
{
    auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    if (Page == EGirlSaviorCampPage::Progression && CurrentStation == EGirlSaviorCampProgressionStation::Campfire
        && IsStoryCampReady(State))
    {
        OpenCampfireStory(State->Story.Checkpoint.SceneId == CampfireIntroductionId);
    }
}

void AGirlSaviorCampPlayerController::OpenCampfireStory(const bool bResume, const bool bRestartFromRecovery)
{
    auto* Source = Cast<UGirlSaviorCampUpgradeWidget>(ModalWidget);
    auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Camp = ResolveAuthoredCampCatalog();
    if (!Source || !Camp || !IsStoryCampReady(State))
    {
        return;
    }
    const auto* Catalog = Camp->VisualNovelCatalog.Get();
    if (!bResume && !CanStartCampfireIntroduction(*State, Catalog))
    {
        return;
    }
    const auto& Checkpoint = State->Story.Checkpoint;
    TStrongObjectPtr<UGirlSaviorVisualNovelSession> Visit(NewObject<UGirlSaviorVisualNovelSession>(this));
    const auto* Settings = Cast<UGirlSaviorGameUserSettings>(UGameUserSettings::GetGameUserSettings());
    FString RestoreError;
    if (!Catalog || !Visit->Initialize(*Catalog, CampfireIntroductionId, State->Story,
        bResume ? &Checkpoint : nullptr, Settings ? Settings->GetReadingOptions() : FGirlSaviorVisualNovelReadingOptions{},
        RestoreError))
    {
        if (bResume)
        {
            StoryRecoveryPoint = Checkpoint;
            StoryCampaignId = Save->GetCampaignId();
            StoryOfferStatus = LOCTEXT("MissingPoint", "Это место разговора больше недоступно. Можно сбросить сохранённую точку.");
        }
        else
        {
            StoryOfferStatus = LOCTEXT("MissingScene", "Не удалось открыть разговор.");
        }
        RefreshProgressionStation();
        Source->FocusAvailableAction();
        return;
    }

    auto* Background = Catalog->CampfireBackground.Get();
    auto* Hero = LoadCampfirePortrait(*Catalog, TEXT("Hero_Default"));
    auto* Liora = LoadCampfirePortrait(*Catalog, TEXT("Liora_Default"));
    const TSubclassOf<UGirlSaviorVisualNovelWidget> WidgetClass = Catalog->ReaderWidgetClass
        ? Catalog->ReaderWidgetClass.Get() : UGirlSaviorVisualNovelWidget::StaticClass();
    auto* Reader = CreateWidget<UGirlSaviorVisualNovelWidget>(this, WidgetClass);
    if (!Reader || !Background || !Hero || !Liora)
    {
        StoryOfferStatus = LOCTEXT("SceneAssetsUnavailable", "Не удалось подготовить экран разговора.");
        RefreshProgressionStation();
        Source->FocusAvailableAction();
        return;
    }

    Reader->SetPortraitAssets(Background, Hero, Liora);
    Reader->TakeWidget();
    if (!Reader->HasReaderLayout() || !PresentModal(Reader, EGirlSaviorCampPage::VisualNovel, 20))
    {
        StoryOfferStatus = LOCTEXT("SceneViewUnavailable", "Не удалось показать экран разговора.");
        RefreshProgressionStation();
        Source->FocusAvailableAction();
        return;
    }
    // Keep the old panel attached until the replacement reader and its write are ready.
    if (bRestartFromRecovery && !TryClearStoryRecoveryPoint())
    {
        Reader->RemoveFromParent();
        ModalWidget = Source;
        Page = EGirlSaviorCampPage::Progression;
        FInputModeUIOnly InputMode;
        InputMode.SetWidgetToFocus(Source->TakeWidget());
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        SetInputMode(InputMode);
        RefreshProgressionStation();
        Source->FocusAvailableAction();
        return;
    }
    StoryVisit = Visit.Get();
    StoryCampaignId = Save->GetCampaignId();
    StoryExpectedCheckpoint = Save->GetCommittedCampaignState()->Story.Checkpoint;
    Source->RemoveFromParent();
    Reader->OnAction.BindUObject(this, &ThisClass::HandleStoryAction);
    LastStoryReaderTickSeconds = FPlatformTime::Seconds();
    GetWorldTimerManager().SetTimer(StoryReaderTimer, this, &ThisClass::TickStoryReader, 1.f / 30.f, true);
    RefreshStoryReader();
    Reader->FocusPrimary();
}

void AGirlSaviorCampPlayerController::RequestStoryRecovery(const bool bRestart)
{
    auto* Widget = Cast<UGirlSaviorCampUpgradeWidget>(ModalWidget);
    auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Camp = ResolveAuthoredCampCatalog();
    if (Page != EGirlSaviorCampPage::Progression || CurrentStation != EGirlSaviorCampProgressionStation::Campfire
        || !Widget || !Camp || !Camp->WeaponTable || !IsStoryCampReady(State) || !StoryRecoveryPoint
        || Save->GetCampaignId() != StoryCampaignId || StoryRecoveryPoint->SceneId != CampfireIntroductionId
        || (PendingStoryAction.IsSet() ? StoryRecoveryRestart.Get(false) != bRestart
            : *StoryRecoveryPoint != State->Story.Checkpoint)
        || (bRestart && !CanStartCampfireIntroduction(*State, Camp->VisualNovelCatalog)))
    {
        return;
    }
    if (!StoryRecoveryRestart.IsSet() || StoryRecoveryRestart.GetValue() != bRestart)
    {
        StoryRecoveryRestart = bRestart;
        StoryOfferStatus = LOCTEXT("ReviewReset", "Сохранённое место знакомства будет удалено. Подтвердите действие.");
        RefreshProgressionStation();
        Widget->FocusAvailableAction();
        return;
    }
    if (bRestart)
    {
        OpenCampfireStory(false, true);
        return;
    }
    TryClearStoryRecoveryPoint();
    RefreshProgressionStation();
    Widget->FocusAvailableAction();
}

bool AGirlSaviorCampPlayerController::TryClearStoryRecoveryPoint()
{
    auto* Save = GetCampaignSave();
    const auto* Camp = ResolveAuthoredCampCatalog();
    if (!Save || !Camp || !Camp->WeaponTable || !StoryRecoveryPoint || Save->GetCampaignId() != StoryCampaignId)
    {
        StoryOfferStatus = LOCTEXT("RecoveryUnavailable", "Сохранённая точка недоступна. Повторите проверку.");
        return false;
    }
    const auto Result = Save->TryDiscardStoryCheckpoint(*Camp->WeaponTable, StoryCampaignId, *StoryRecoveryPoint, StoryOfferStatus);
    PendingStoryAction.Reset();
    if (StoryCommitSucceeded(Result))
    {
        StoryRecoveryPoint.Reset();
        StoryRecoveryRestart.Reset();
        StoryOfferStatus = LOCTEXT("PointReset", "Сохранённая точка разговора сброшена.");
        return true;
    }
    if (Result == EStoryCommit::Uncertain)
    {
        PendingStoryAction = EStoryAction::ConfirmDiscard;
    }
    return false;
}

void AGirlSaviorCampPlayerController::HandleStoryAction(const EStoryAction Action, const FName Argument)
{
    if (!StoryVisit || Page != EGirlSaviorCampPage::VisualNovel || bStoryExitQueued || bStoryWriteInProgress)
    {
        return;
    }
    const auto& View = StoryVisit->GetView();
    if (View.Overlay == EStoryOverlay::SaveError && Action == EStoryAction::Retry && PendingStoryAction)
    {
        CommitStoryAction(PendingStoryAction.GetValue());
        return;
    }
    if (View.Overlay == EStoryOverlay::ConfirmDiscard && Action == EStoryAction::ConfirmDiscard)
    {
        CommitStoryAction(Action);
        return;
    }
    if (View.Overlay == EStoryOverlay::ConfirmReplace && Action == EStoryAction::ConfirmSave)
    {
        CommitStoryAction(EStoryAction::SaveAndReturn);
        return;
    }
    if (View.Overlay == EStoryOverlay::Reader && View.bCanComplete && Action == EStoryAction::Complete)
    {
        CommitStoryAction(Action);
        return;
    }
    if (View.Overlay == EStoryOverlay::Menu && Action == EStoryAction::SaveAndReturn)
    {
        if (StoryExpectedCheckpoint.IsSet() && StoryExpectedCheckpoint.SceneId != CampfireIntroductionId)
        {
            StoryVisit->SetOverlay(EStoryOverlay::ConfirmReplace, FText::Format(
                LOCTEXT("Replace", "Заменить сохранённую точку сцены «{0}»?"), FText::FromName(StoryExpectedCheckpoint.SceneId)));
        }
        else
        {
            CommitStoryAction(Action);
            return;
        }
    }
    else if (View.Overlay == EStoryOverlay::Menu && Action == EStoryAction::RequestDiscard)
    {
        StoryVisit->SetOverlay(EStoryOverlay::ConfirmDiscard,
            LOCTEXT("Discard", "Выйти из разговора и сбросить черновик знакомства?"));
    }
    else if (View.Overlay == EStoryOverlay::Settings)
    {
        auto Options = View.Options;
        switch (Action)
        {
        case EStoryAction::ToggleInstantText: Options.bInstantText = !Options.bInstantText; break;
        case EStoryAction::ToggleReducedMotion: Options.bReducedMotion = !Options.bReducedMotion; break;
        case EStoryAction::CycleTextSpeed:
            Options.CharactersPerSecond = Options.CharactersPerSecond < 45 ? 45 : Options.CharactersPerSecond < 75 ? 75 : 25;
            break;
        case EStoryAction::CycleAutoDelay:
            Options.AutoDelaySeconds = Options.AutoDelaySeconds < 1.5f ? 1.5f : Options.AutoDelaySeconds < 2.5f ? 2.5f : 0.75f;
            break;
        default:
            StoryVisit->HandleReaderAction(Action, Argument);
            RefreshStoryReader();
            return;
        }
        if (auto* Settings = Cast<UGirlSaviorGameUserSettings>(UGameUserSettings::GetGameUserSettings()))
        {
            Settings->SetReadingOptions(Options);
        }
        StoryVisit->UpdateReadingOptions(Options);
    }
    else
    {
        StoryVisit->HandleReaderAction(Action, Argument);
    }
    RefreshStoryReader();
}

void AGirlSaviorCampPlayerController::CommitStoryAction(const EStoryAction Action)
{
    TGuardValue<bool> InFlight(bStoryWriteInProgress, true);
    PendingStoryAction = Action;
    auto* Save = GetCampaignSave();
    const auto* Camp = ResolveAuthoredCampCatalog();
    const auto& View = StoryVisit->GetView();
    EStoryCommit Result = View.Overlay == EStoryOverlay::SaveError && !View.bCanBackFromError
        ? EStoryCommit::Uncertain : EStoryCommit::Rejected;
    FText Error = LOCTEXT("StorySaveUnavailable", "Сохранение разговора недоступно. Повторите проверку.");
    if (Save && Camp && Camp->WeaponTable && Save->GetCampaignId() == StoryCampaignId)
    {
        switch (Action)
        {
        case EStoryAction::SaveAndReturn:
            Result = Save->TrySaveStoryCheckpoint(*Camp, StoryCampaignId, StoryVisit->GetCheckpoint(),
                StoryExpectedCheckpoint, StoryVisit->GetReadLineIds(), Error);
            break;
        case EStoryAction::ConfirmDiscard:
            Result = StoryExpectedCheckpoint.SceneId == CampfireIntroductionId
                ? Save->TryDiscardStoryCheckpoint(*Camp->WeaponTable, StoryCampaignId, StoryExpectedCheckpoint, Error)
                : EStoryCommit::NoChange;
            break;
        case EStoryAction::Complete:
            Result = Save->TryCompleteStoryScene(*Camp, StoryCampaignId, StoryVisit->GetCheckpoint(),
                StoryVisit->GetReadLineIds(), Error);
            break;
        default: break;
        }
    }
    if (StoryCommitSucceeded(Result))
    {
        bStoryExitQueued = true;
        return;
    }
    StoryVisit->SetOverlay(EStoryOverlay::SaveError, Error, Result != EStoryCommit::Uncertain);
    RefreshStoryReader();
}

void AGirlSaviorCampPlayerController::TickStoryReader()
{
    if (Page != EGirlSaviorCampPage::VisualNovel || !StoryVisit)
    {
        ResetStoryVisit();
        return;
    }
    if (bStoryExitQueued)
    {
        if (!FSlateApplication::IsInitialized()
            || !FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton))
        {
            ResumeCampWalking();
        }
        return;
    }
    const double Seconds = FPlatformTime::Seconds();
    const float DeltaSeconds = static_cast<float>(FMath::Clamp(Seconds - LastStoryReaderTickSeconds, 0.0, 0.10));
    LastStoryReaderTickSeconds = Seconds;
    StoryVisit->TickReader(DeltaSeconds);
    RefreshStoryReader();
}

void AGirlSaviorCampPlayerController::RefreshStoryReader()
{
    if (auto* Reader = Cast<UGirlSaviorVisualNovelWidget>(ModalWidget); StoryVisit && Reader)
    {
        Reader->Refresh(StoryVisit->GetView());
    }
}

void AGirlSaviorCampPlayerController::ResetStoryVisit()
{
    if (auto* Reader = Cast<UGirlSaviorVisualNovelWidget>(ModalWidget))
    {
        Reader->OnAction.Unbind();
    }
    GetWorldTimerManager().ClearTimer(StoryReaderTimer);
    StoryVisit = nullptr;
    StoryCampaignId.Invalidate();
    StoryExpectedCheckpoint = {};
    StoryRecoveryPoint.Reset();
    StoryRecoveryRestart.Reset();
    PendingStoryAction.Reset();
    StoryOfferStatus = FText::GetEmpty();
    bStoryExitQueued = false;
}

#undef LOCTEXT_NAMESPACE
