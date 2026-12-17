#include "Camp/GirlSaviorCampPlayerController.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampHeroine.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Core/GirlSaviorMainMenu.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampResults"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCampResults, Log, All);

const UGirlSaviorCampDefinition* AGirlSaviorCampPlayerController::ResolveAuthoredCampCatalog() const
{
    const auto* Table = ExpeditionTable.Get();
    return Table ? Table->GetCatalog() : nullptr;
}

UGirlSaviorCampaignSaveSubsystem* AGirlSaviorCampPlayerController::GetCampaignSave() const
{
    const auto* Profile = GetWeaponProfile();
    return Profile ? Profile->GetCampaignSave() : nullptr;
}

void AGirlSaviorCampPlayerController::RefreshCampHeroines()
{
    const auto RescuedHeroineIds = GetRescuedHeroineIds();
    for (TActorIterator<AGirlSaviorCampHeroine> It(GetWorld()); It; ++It)
    {
        if (MountedCamp.IsValid() && It->GetLevel() != MountedCamp.Get()) continue;
        It->RefreshAvailability(RescuedHeroineIds);
    }
}

void AGirlSaviorCampPlayerController::RefreshRescuedHeroineProgress()
{
    RefreshCampHeroines();
    RefreshSupportPresentation();
}

void AGirlSaviorCampPlayerController::RecoverPassageToMenu()
{
    const FText Error = LOCTEXT("PassageRestoreError", "Не удалось восстановить маршрут. Сохранение не изменено.");
    if (auto* Session = GetExpeditionSession()) Session->RecordResumeFailure(Error);
    const auto OnFailure = FSimpleDelegate::CreateWeakLambda(this, [this, Error]
    {
        if (!GetWorld() || GetWorld()->bIsTearingDown) return;
        PresentCampEntryStatus(Error);
        if (SecondaryModal) SecondaryModal->OnPrimary.BindUObject(this, &ThisClass::RecoverPassageToMenu);
    });
    if (!GirlSavior::MainMenu::Open(*GetWorld(), OnFailure)) OnFailure.ExecuteIfBound();
}

void AGirlSaviorCampPlayerController::ShowPendingCampReceipt()
{
    if (!bLiveExpedition && Page == EGirlSaviorCampPage::Walking)
    {
        ResolveCampArrival();
    }
}

FText AGirlSaviorCampPlayerController::DescribeSuspendedObjective(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto& Objective = Checkpoint.Objective;
    using EKind = EGirlSaviorExpeditionObjectiveKind;
    if (Objective.bCompleted) return LOCTEXT("ObjectiveDone", "Цель выполнена");
    switch (Objective.Kind)
    {
    case EKind::OpenMarkedCaches:
        return FText::Format(LOCTEXT("Caches", "Открыто тайников · {0} из {1}"),
            FText::AsNumber(Objective.CurrentCount), FText::AsNumber(Objective.TargetCount));
    case EKind::SurveyLandmarks:
        return FText::Format(LOCTEXT("Survey", "Ориентиры · {0} из {1}"),
            FText::AsNumber(Objective.CurrentCount), FText::AsNumber(Objective.TargetCount));
    case EKind::HeroineRescue:
        return FText::Format(LOCTEXT("RescueCharge", "Заряд портала · {0} с"),
            FText::AsNumber(Checkpoint.FrozenRescueChargeSeconds));
    case EKind::MarkedEliteDefeat: return LOCTEXT("MarkedElite", "Отмеченная цель жива");
    case EKind::WeaponPickup: return LOCTEXT("Pickup", "Оружие ещё не найдено");
    case EKind::CombatClear: return LOCTEXT("Clear", "Зачистка не завершена");
    }
    return LOCTEXT("ObjectivePending", "Цель не выполнена");
}

bool AGirlSaviorCampPlayerController::OpenAbandonConfirmation()
{
    const auto* Transition = GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
    const FName DoorId = Transition ? Transition->GetAbandonableDoorId() : NAME_None;
    if (DoorId.IsNone()) return false;
    const auto* Camp = ResolveAuthoredCampCatalog();
    const auto* Save = GetCampaignSave();
    if (!Camp || !Save) return false;
    const auto Door = Save->ProjectVisitDoor(*Camp, DoorId);
    if (Door.Availability != EGirlSaviorVisitAvailability::Suspended || Door.bPendingTransfer) return false;

    FText Error;
    FGirlSaviorExpeditionSpec Mission;
    if (!Camp->ResolveExpedition(Door.Door.MissionId, Mission, Error)) return false;
    const auto* Region = IsValid(Camp->ExpeditionCatalog) ? Camp->ExpeditionCatalog->Regions.FindByPredicate(
        [&Door](const auto& Entry) { return Entry.RegionId == Door.Door.RegionId; }) : nullptr;
    const FText RegionName = Region ? Region->DisplayName : FText::FromName(Door.Door.RegionId);
    const auto* State = Save->GetCommittedCampaignState();
    const auto* Suspended = State ? State->Visits.FindDoor(DoorId) : nullptr;
    if (!Suspended || Suspended->Visit.RunId != Door.RunId) return false;
    const FText Progress = DescribeSuspendedObjective(Suspended->Checkpoint);
    const FText MissionName = Door.Door.Mode == EGirlSaviorExpeditionResultRunType::ResourceReplay
        ? FText::Format(LOCTEXT("ReplayName", "{0} · сбор ресурсов"), Mission.DisplayName) : Mission.DisplayName;
    auto* Widget = CreateWidget<UGirlSaviorCampPauseMenuWidget>(this, UGirlSaviorCampPauseMenuWidget::StaticClass());
    if (!PresentModal(Widget, EGirlSaviorCampPage::AbandonConfirmation)) return false;
    SecondaryModal = Widget;
    AbandonIntent = FGirlSaviorVisitIntent{Door.CampaignId, Door.Generation,
        {Door.Door, Door.RunId, Door.VisitNumber}, FGuid::NewGuid()};
    Widget->SetActions(LOCTEXT("AbandonTitle", "Оставить поход?"),
        FText::Format(LOCTEXT("AbandonLoss", "{0} · {1}\n{2}\nМаршрут и временные усиления исчезнут.\nОпыт, открытия и сданная добыча сохранятся."),
            RegionName, MissionName, Progress), LOCTEXT("CancelAbandon", "Отмена"));
    Widget->SetSecondaryActionLabel(LOCTEXT("Abandon", "Оставить поход"));
    Widget->OnPrimary.BindUObject(this, &ThisClass::CancelAbandon);
    Widget->OnBack.BindUObject(this, &ThisClass::CancelAbandon);
    Widget->OnQuit.BindUObject(this, &ThisClass::ConfirmAbandon);
    Widget->FocusPrimaryAction();
    DeferModalFocus();
    return true;
}

static void ShowVerifiedAbandonFeedback(UWorld& World, const UGirlSaviorCampaignSaveSubsystem& Save,
    const FGirlSaviorVisitIntent& Intent)
{
    const auto* State = Save.GetCommittedCampaignState();
    if (!State || Save.GetCampaignId() != Intent.CampaignId) return;
    const auto* Receipt = State->Visits.FindReceipt(Intent.Visit.RunId, Intent.Visit.Number, EGirlSaviorVisitEvent::Abandon);
    if (!Receipt || Receipt->OperationId != Intent.OperationId) return;

    int64 DepositedUnits = 0;
    for (const auto& Transfer : State->Visits.Receipts)
    {
        if (Transfer.Event != EGirlSaviorVisitEvent::Suspend || Transfer.Visit.RunId != Intent.Visit.RunId) continue;
        for (const auto& Material : Transfer.Materials) DepositedUnits += Material.Value;
    }
    if (auto* Transition = World.GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>())
    {
        Transition->ShowCampReturnFeedback(FText::Format(
            LOCTEXT("Abandoned", "Поход оставлен · Ранее сдано {0} ед. · Новых начислений нет"),
            FText::AsNumber(DepositedUnits)));
    }
}

void AGirlSaviorCampPlayerController::CancelAbandon()
{
    if (Page != EGirlSaviorCampPage::AbandonConfirmation) return;
    if (auto* Save = GetCampaignSave(); Save && Save->HasUncertainWrite())
    {
        FText Error;
        if (!Save->VerifyPendingWrite(Error))
        {
            SecondaryModal->SetActions(LOCTEXT("VerifyAbandon", "Проверка сохранения"), Error,
                LOCTEXT("VerifyAgain", "Проверить ещё раз"));
            return;
        }
        if (AbandonIntent) ShowVerifiedAbandonFeedback(*GetWorld(), *Save, *AbandonIntent);
    }
    ResumeCampWalking();
}

void AGirlSaviorCampPlayerController::ConfirmAbandon()
{
    if (Page != EGirlSaviorCampPage::AbandonConfirmation || !SecondaryModal || !AbandonIntent) return;
    const auto* Camp = ResolveAuthoredCampCatalog();
    auto* Save = GetCampaignSave();
    FText Error;
    if (Camp && Save)
    {
        const auto Result = Save->TryAbandonVisit(*Camp, *AbandonIntent, Error);
        if (Result == EGirlSaviorCampaignCommitResult::Applied || Result == EGirlSaviorCampaignCommitResult::AlreadyApplied)
        {
            ShowVerifiedAbandonFeedback(*GetWorld(), *Save, *AbandonIntent);
            ResumeCampWalking();
            return;
        }
    }
    SecondaryModal->SetActions(LOCTEXT("AbandonFailed", "Поход не подтверждён"),
        Error.IsEmpty() ? LOCTEXT("AbandonError", "Не удалось проверить сохранение.") : Error,
        Save && Save->HasUncertainWrite() ? LOCTEXT("VerifyAgain", "Проверить ещё раз") : LOCTEXT("CancelAbandon", "Отмена"));
    SecondaryModal->SetSecondaryActionLabel(LOCTEXT("RetryAbandon", "Повторить отказ"));
    SecondaryModal->FocusPrimaryAction();
}

void AGirlSaviorCampPlayerController::ResolveCampArrival()
{
    auto* World = GetWorld();
    if (!World || !IsLocalController() || !GetPawn() || !GetLocalPlayer())
    {
        return;
    }
    const auto* Viewport = World->GetGameViewport();
    if (!Viewport || !Viewport->Viewport)
    {
        CampArrivalTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ResolveCampArrival);
        return;
    }

    const auto* Catalog = ResolveAuthoredCampCatalog();
    auto* Save = GetCampaignSave();
    FText Error;
    if (!Catalog || !Save)
    {
        PresentCampEntryStatus(Error.IsEmpty()
            ? LOCTEXT("CampCatalogMissing", "Данные лагеря недоступны.") : Error);
        return;
    }
    const auto LoadStatus = Save->EnsureCampaignLoaded(Catalog->WeaponTable.Get(), Error);
    if (LoadStatus == EGirlSaviorCampaignLoadStatus::RecoveryRequired
        && PresentCampaignRecovery(*Catalog, EGirlSaviorCampPage::CampEntryRecovery, Error))
    {
        return;
    }
    if (LoadStatus != EGirlSaviorCampaignLoadStatus::Ready)
    {
        PresentCampEntryStatus(Error);
        return;
    }
    RefreshCampHeroines();
    if (!Save->GetPendingExpeditionResult() && Save->HasUncertainWrite() && !Save->VerifyPendingWrite(Error))
    {
        PresentCampEntryStatus(Error);
        return;
    }
    RefreshCampConstructionPresentation();
    const auto* Session = GetExpeditionSession();
    const auto* TestSave = !IsSeamlessWorld() && Session ? Session->GetFixedTestResultCampaign(*World) : nullptr;
    const auto* ResultSave = TestSave ? TestSave : Save;
    if (const auto* Pending = ResultSave->GetPendingExpeditionResult())
    {
        const FGirlSaviorExpeditionReceipt Receipt = *Pending;
        if (!PresentExpeditionResult(Receipt, *Catalog, ResultSave->GetCampaignId()))
        {
            PresentCampEntryStatus(LOCTEXT("ResultsWidgetMissing", "Не удалось открыть итоги вылазки."));
        }
        return;
    }
    if (TryResumeStoryOnCampArrival()) return;
    if (!Catalog->ValidateTablePrerequisites(Error))
    {
        PresentCampEntryStatus(Error);
        return;
    }
    ResumeCampWalking();
}

void AGirlSaviorCampPlayerController::PresentCampEntryStatus(const FText& Status)
{
    auto* Widget = CreateWidget<UGirlSaviorCampPauseMenuWidget>(this,
        UGirlSaviorCampPauseMenuWidget::StaticClass());
    UUserWidget* Previous = ModalWidget;
    if (!PresentModal(Widget, EGirlSaviorCampPage::CampEntryStatus))
    {
        UE_LOG(LogGirlSaviorCampResults, Error, TEXT("Failed to attach the Camp entry status modal."));
        CampArrivalTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ResolveCampArrival);
        return;
    }
    if (SecondaryModal)
    {
        SecondaryModal->UnbindActions();
    }
    if (Previous)
    {
        Previous->RemoveFromParent();
    }
    SecondaryModal = Widget;
    Widget->SetActions(LOCTEXT("CampaignLoadTitle", "Загрузка кампании"),
        Status.IsEmpty() ? LOCTEXT("CampaignLoadFailed", "Не удалось загрузить сохранение.") : Status,
        LOCTEXT("RetryCampaignLoad", "Повторить загрузку"));
    Widget->OnPrimary.BindUObject(this, &ThisClass::ResolveCampArrival);
    Widget->OnQuit.BindUObject(this, &ThisClass::QuitFromCampModal);
    Widget->FocusPrimaryAction();
    DeferModalFocus();
}

bool AGirlSaviorCampPlayerController::PresentExpeditionResult(const FGirlSaviorExpeditionReceipt& Receipt,
    const UGirlSaviorCampDefinition& Catalog, FGuid CampaignId)
{
    UUserWidget* Previous = ModalWidget;
    const EGirlSaviorCampPage PreviousPage = Page;
    auto View = MakeExpeditionResultView(Receipt, Catalog);
    if (GirlSavior::FixedTestExpedition::IsMission(Receipt.MissionId))
    {
        View.WarehouseStatus = LOCTEXT("FixedTestWarehouse", "Награды и опыт остались в тестовой вылазке.");
        if (Receipt.Report.Request.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::HeroineRescue
            && View.bObjectiveComplete)
        {
            View.ObjectiveDescription = LOCTEXT("FixedTestHeroineRescued", "Героиня эвакуирована в тестовой вылазке.");
        }
    }
    const auto* Save = GetCampaignSave();
    const auto* State = Save && Save->GetCampaignId() == CampaignId ? Save->GetCommittedCampaignState() : nullptr;
    if (View.PersonalRequestResult.IsEmpty() && State && GirlSavior::Story::CanSearchForLioraCopperRing(*State)
        && Receipt.Report.Request.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering)
    {
        View.PersonalRequestResult = LOCTEXT("RingStillNeeded", "Кольцо для Лиоры ещё нужно найти. У Стола экспедиций выберите «Сбор ресурсов» и включите поиск кольца при подготовке.");
    }
    const auto TryPresent = [&](TSubclassOf<UGirlSaviorExpeditionResultsWidget> Class)
    {
        auto* Candidate = CreateWidget<UGirlSaviorExpeditionResultsWidget>(this, Class);
        if (Candidate)
        {
            Candidate->SetResultView(View);
            if (PresentModal(Candidate, EGirlSaviorCampPage::Results) && Candidate->HasRequiredControls())
            {
                return Candidate;
            }
            Candidate->RemoveFromParent();
        }
        ModalWidget = Previous;
        Page = PreviousPage;
        return static_cast<UGirlSaviorExpeditionResultsWidget*>(nullptr);
    };
    const auto NativeClass = UGirlSaviorExpeditionResultsWidget::StaticClass();
    auto* Widget = ExpeditionResultsWidgetClass ? TryPresent(ExpeditionResultsWidgetClass) : nullptr;
    if (!Widget && ExpeditionResultsWidgetClass != NativeClass)
    {
        Widget = TryPresent(NativeClass);
    }
    if (!Widget)
    {
        UE_LOG(LogGirlSaviorCampResults, Error, TEXT("Run %s could not present results with class %s or its fallback."),
            *Receipt.RunId.ToString(), *GetNameSafe(ExpeditionResultsWidgetClass.Get()));
        return false;
    }
    if (SecondaryModal)
    {
        SecondaryModal->UnbindActions();
        SecondaryModal = nullptr;
    }
    if (Previous)
    {
        Previous->RemoveFromParent();
    }
    ResultsWidget = Widget;
    ResultCampaignId = CampaignId;
    ResultRunId = Receipt.RunId;
    Widget->OnAcknowledge.BindUObject(this, &ThisClass::AcknowledgeExpeditionResult);
    Widget->OnBack.BindUObject(this, &ThisClass::RequestBack);
    Widget->FocusPrimaryAction();
    DeferModalFocus();
    return true;
}

void AGirlSaviorCampPlayerController::AcknowledgeExpeditionResult()
{
    if (Page != EGirlSaviorCampPage::Results || !ResultsWidget || bAcknowledgementInProgress)
    {
        return;
    }
    const auto* Catalog = ResolveAuthoredCampCatalog();
    auto* World = GetWorld();
    auto* Session = GetExpeditionSession();
    auto* TestSave = !IsSeamlessWorld() && Session && World ? Session->GetFixedTestResultCampaign(*World) : nullptr;
    auto* Save = TestSave ? TestSave : GetCampaignSave();
    if (!Catalog || !Catalog->WeaponTable || !Save)
    {
        ResultsWidget->SetAcknowledgementState(LOCTEXT("DismissUnavailable", "Не удалось подтвердить итоги."), true, true);
        return;
    }

    bAcknowledgementInProgress = true;
    ResultsWidget->SetAcknowledgementState(LOCTEXT("Confirming", "Проверяем запись…"), false);
    FText Error;
    const auto Result = Save->TryAcknowledgeExpeditionResult(*Catalog->WeaponTable, ResultCampaignId, ResultRunId, Error);
    if ((Result == EGirlSaviorCampaignCommitResult::Applied || Result == EGirlSaviorCampaignCommitResult::AlreadyApplied)
        && Save->GetCampaignId() == ResultCampaignId && !Save->GetPendingExpeditionResult())
    {
        if (TestSave)
        {
            Session->ReleaseAcknowledgedFixedTestResult(*World);
            ResolveCampArrival();
            return;
        }
        RefreshCampConstructionPresentation();
        ResumeCampWalking();
        return;
    }

    bAcknowledgementInProgress = false;
    if (Error.IsEmpty())
    {
        Error = Result == EGirlSaviorCampaignCommitResult::Uncertain
            ? LOCTEXT("DismissUncertain", "Не удалось проверить запись. Повторите проверку.")
            : LOCTEXT("DismissFailed", "Не удалось подтвердить итоги. Повторите попытку.");
    }
    ResultsWidget->SetAcknowledgementState(Error, true, true);
    ResultsWidget->FocusPrimaryAction();
}

void AGirlSaviorCampPlayerController::OpenResultsPause()
{
    const bool bFromResults = Page == EGirlSaviorCampPage::Results && ResultsWidget;
    if (!bFromResults && Page != EGirlSaviorCampPage::Walking) return;
    if (bFromResults) ResultsWidget->RememberFocusForPause();
    const auto NativeClass = UGirlSaviorCampPauseMenuWidget::StaticClass();
    auto* Widget = CreateWidget<UGirlSaviorCampPauseMenuWidget>(this,
        CampPauseMenuWidgetClass ? CampPauseMenuWidgetClass.Get() : NativeClass);
    if (!PresentModal(Widget, EGirlSaviorCampPage::ResultsPause, 20) || !Widget->HasRequiredControls())
    {
        UE_LOG(LogGirlSaviorCampResults, Error, TEXT("Failed to present Camp pause class %s. Trying native layout."),
            *GetNameSafe(CampPauseMenuWidgetClass.Get()));
        if (Widget)
        {
            Widget->RemoveFromParent();
        }
        ModalWidget = ResultsWidget;
        Page = bFromResults ? EGirlSaviorCampPage::Results : EGirlSaviorCampPage::Walking;
        Widget = CreateWidget<UGirlSaviorCampPauseMenuWidget>(this, NativeClass);
        if (!PresentModal(Widget, EGirlSaviorCampPage::ResultsPause, 20))
        {
            if (ResultsWidget) ResultsWidget->FocusPrimaryAction();
            else ResumeCampWalking();
            return;
        }
    }
    SecondaryModal = Widget;
    if (ResultsWidget) ResultsWidget->SetIsEnabled(false);
    Widget->SetActions(LOCTEXT("PauseTitle", "Пауза"), FText::GetEmpty(), LOCTEXT("Continue", "Продолжить"));
    Widget->OnPrimary.BindUObject(this, &ThisClass::CloseResultsPause);
    Widget->OnQuit.BindUObject(this, &ThisClass::LeavePausedCamp, true);
    Widget->OnMainMenu.BindUObject(this, &ThisClass::LeavePausedCamp, false);
    Widget->ShowSessionActions(false);
    Widget->OnBack.BindUObject(this, &ThisClass::RequestBack);
    Widget->FocusPrimaryAction();
    bOwnsResultsPause = !UGameplayStatics::IsGamePaused(this) && SetPause(true);
}

void AGirlSaviorCampPlayerController::CloseResultsPause()
{
    if (Page != EGirlSaviorCampPage::ResultsPause || !SecondaryModal)
    {
        return;
    }
    ReleaseResultsPause();
    SecondaryModal->UnbindActions();
    SecondaryModal->RemoveFromParent();
    SecondaryModal = nullptr;

    if (!ResultsWidget)
    {
        ResumeCampWalking();
        return;
    }
    ModalWidget = ResultsWidget;
    Page = EGirlSaviorCampPage::Results;
    FlushPressedKeys();
    ResultsWidget->SetIsEnabled(true);
    FInputModeUIOnly InputMode;
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    InputMode.SetWidgetToFocus(ResultsWidget->TakeWidget());
    SetInputMode(InputMode);
    ResultsWidget->RestoreFocusAfterPause();
    DeferModalFocus();
}

void AGirlSaviorCampPlayerController::LeavePausedCamp(bool bQuitGame)
{
    if (Page != EGirlSaviorCampPage::ResultsPause || !SecondaryModal) return;
    auto* Save = GetCampaignSave();
    FText Error;
    if (!Save || !Save->GetCommittedCampaignState() || (Save->HasUncertainWrite() && !Save->VerifyPendingWrite(Error)))
    {
        SecondaryModal->SetActions(LOCTEXT("PauseTitle", "Пауза"), Error.IsEmpty() ?
            LOCTEXT("LeaveSaveError","Не удалось подтвердить сохранение лагеря.") : Error, LOCTEXT("Continue","Продолжить"));
        return;
    }
    if (bQuitGame)
    {
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
        return;
    }
    const auto OnFailure = FSimpleDelegate::CreateWeakLambda(this, [this]
    {
        if (Page == EGirlSaviorCampPage::ResultsPause && SecondaryModal)
        {
            SecondaryModal->SetActions(LOCTEXT("PauseTitle", "Пауза"), LOCTEXT("MenuUnavailable", "Не удалось открыть главное меню."),
                LOCTEXT("Continue", "Продолжить"));
        }
    });
    if (!GirlSavior::MainMenu::Open(*GetWorld(), OnFailure))
    {
        OnFailure.ExecuteIfBound();
    }
}

void AGirlSaviorCampPlayerController::QuitFromCampModal()
{
    if (Page == EGirlSaviorCampPage::ResultsPause || Page == EGirlSaviorCampPage::CampEntryStatus)
    {
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
    }
}

void AGirlSaviorCampPlayerController::DeferModalFocus()
{
    GetWorldTimerManager().ClearTimer(ModalFocusTimer);
    ModalFocusTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::FocusCurrentCampModal);
}

void AGirlSaviorCampPlayerController::FocusCurrentCampModal()
{
    if (Page == EGirlSaviorCampPage::Results && ResultsWidget)
    {
        ResultsWidget->RestoreFocusAfterPause();
    }
    else if ((Page == EGirlSaviorCampPage::ResultsPause || Page == EGirlSaviorCampPage::CampEntryStatus
        || Page == EGirlSaviorCampPage::AbandonConfirmation) && SecondaryModal)
    {
        SecondaryModal->FocusPrimaryAction();
    }
    else if (Page == EGirlSaviorCampPage::CampEntryRecovery)
    {
        if (auto* Recovery = Cast<UGirlSaviorCampRecoveryWidget>(ModalWidget))
        {
            Recovery->FocusCancelAction();
        }
    }
}

void AGirlSaviorCampPlayerController::ReleaseResultsPause()
{
    if (bOwnsResultsPause)
    {
        bOwnsResultsPause = false;
        SetPause(false);
    }
}

void AGirlSaviorCampPlayerController::ResetResultModals()
{
    GetWorldTimerManager().ClearTimer(ModalFocusTimer);
    ReleaseResultsPause();
    if (SecondaryModal)
    {
        SecondaryModal->UnbindActions();
        if (SecondaryModal.Get() != ModalWidget.Get())
        {
            SecondaryModal->RemoveFromParent();
        }
        SecondaryModal = nullptr;
    }
    if (ResultsWidget)
    {
        ResultsWidget->OnAcknowledge.Unbind();
        ResultsWidget->OnBack.Unbind();
        if (ResultsWidget.Get() != ModalWidget.Get())
        {
            ResultsWidget->RemoveFromParent();
        }
        ResultsWidget = nullptr;
    }
    AbandonIntent.Reset();
    ResultCampaignId.Invalidate();
    ResultRunId.Invalidate();
    bAcknowledgementInProgress = false;
}

#undef LOCTEXT_NAMESPACE
