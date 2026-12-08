#include "Camp/GirlSaviorCampPlayerController.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampUpgradeWidget.h"
#include "Core/GirlSaviorGameUserSettings.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"
#include "Story/GirlSaviorVisualNovelSession.h"
#include "Story/GirlSaviorVisualNovelWidget.h"
#include "TimerManager.h"
#include "UObject/StrongObjectPtrTemplates.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampStory"

namespace
{
using namespace GirlSavior::Story;
using EStoryAction = EGirlSaviorVisualNovelAction;
using EStoryOverlay = EGirlSaviorVisualNovelOverlay;
using EStoryCommit = EGirlSaviorCampaignCommitResult;
const FName CampfireMeeting(TEXT("Campfire"));
const FName LioraMeeting(TEXT("ExpeditionTable"));

FText SceneTitle(const UGirlSaviorVisualNovelCatalog* Catalog, FName Id)
{
    if (const FText* Title = Catalog ? Catalog->SceneTitles.Find(Id) : nullptr; Title && !Title->IsEmpty())
    {
        return *Title;
    }
    if (Id == LioraIntroductionSceneId) return LOCTEXT("Introduction", "Знакомство с Лиорой");
    if (Id == LioraRouteTalkSceneId) return LOCTEXT("RouteTalk", "Заметки о маршрутах");
    if (Id == LioraTrustSceneId) return LOCTEXT("Trust", "Старая схема");
    if (Id == LioraClosenessSceneId) return LOCTEXT("Closeness", "Разговор о сближении");
    if (Id == LioraFriendshipSceneId) return LOCTEXT("Friendship", "Место для друга");
    if (Id == LioraRomanceSceneId) return LOCTEXT("Romance", "Время для двоих");
    if (Id == LioraRequestSceneId) return LOCTEXT("RingRequest", "Просьба о медном кольце");
    if (Id == LioraHandoverSceneId) return LOCTEXT("RingReturn", "Передать медное кольцо");
    if (Id == LioraConductorSceneId) return LOCTEXT("Conductor", "Проводник");
    return FText::FromName(Id);
}

FText StageLabel(EGirlSaviorLioraStoryStage Stage)
{
    switch (Stage)
    {
    case EGirlSaviorLioraStoryStage::Rescued: return LOCTEXT("Rescued", "Лиора · Спасена");
    case EGirlSaviorLioraStoryStage::Acquainted: return LOCTEXT("Acquainted", "Лиора · Знакомство");
    case EGirlSaviorLioraStoryStage::Trusted: return LOCTEXT("Trusted", "Лиора · Доверие");
    case EGirlSaviorLioraStoryStage::Friendship: return LOCTEXT("Friends", "Лиора · Дружба");
    case EGirlSaviorLioraStoryStage::Romance: return LOCTEXT("Partners", "Лиора · Роман");
    default: return LOCTEXT("EmptyJournal", "В журнале пока нет историй");
    }
}

FName AvailableRequestScene(const FGirlSaviorCampaignState& State)
{
    for (const FName SceneId : {LioraRequestSceneId, LioraHandoverSceneId, LioraConductorSceneId})
    {
        if (CanStartLioraStoryScene(State, SceneId)) return SceneId;
    }
    return NAME_None;
}

FName AdditionalTopic(const FGirlSaviorCampaignState& State)
{
    const FName RequestScene = AvailableRequestScene(State);
    return !RequestScene.IsNone() && RequestScene == State.Story.Checkpoint.SceneId
        ? ResolveLioraStoryProgress(State).NextSceneId : RequestScene;
}

bool IsSceneBound(const UGirlSaviorVisualNovelCatalog* Catalog, FName SceneId)
{
    const UDataTable* Lines = nullptr;
    return Catalog && Catalog->FindBoundVisualNovelScene(SceneId, Lines);
}

UTexture2D* LoadStoryPortrait(const UGirlSaviorVisualNovelCatalog& Catalog, FName RowId);

UTexture2D* GetMeetingBackground(const UGirlSaviorVisualNovelCatalog& Catalog, FName Meeting)
{
    return Meeting == CampfireMeeting ? Catalog.CampfireBackground.Get() : Catalog.ExpeditionTableBackground.Get();
}

bool HasScenePresentation(const UGirlSaviorVisualNovelCatalog* Catalog, FName SceneId)
{
    return Catalog && GetMeetingBackground(*Catalog, GetLioraStorySceneLocation(SceneId))
        && LoadStoryPortrait(*Catalog, TEXT("Hero_Default")) && LoadStoryPortrait(*Catalog, TEXT("Liora_Default"));
}

FText NextMeetingText(const FGirlSaviorCampaignState& State, const UGirlSaviorVisualNovelCatalog* Catalog)
{
    const auto Progress = ResolveLioraStoryProgress(State);
    const auto& Point = State.Story.Checkpoint;
    const bool bPreferSavedPoint = Point.IsSet()
        && (Point.SceneId != LioraRouteTalkSceneId || (Progress.NextSceneId.IsNone() && !Progress.bWaitingForExpeditionObjective));
    const FName Id = bPreferSavedPoint ? Point.SceneId : Progress.NextSceneId;
    if (!Id.IsNone())
    {
        const FText Place = GetLioraStorySceneLocation(Id) == CampfireMeeting
            ? LOCTEXT("AtFire", "у костра") : LOCTEXT("AtTable", "у Лиоры возле Стола экспедиций");
        if (bPreferSavedPoint)
        {
            FGirlSaviorDialogueRunner Runner;
            FString Error;
            if (!HasScenePresentation(Catalog, Id)
                || Point.RestoreDialogue(*Catalog, Runner, Error) != EGirlSaviorDialogueRestoreResult::Restored)
            {
                return FText::Format(LOCTEXT("JournalRecovery", "Сохранённая точка недоступна. Откройте разговор {0} для восстановления."), Place);
            }
            return FText::Format(LOCTEXT("JournalContinue", "Продолжить сцену «{0}» {1}."), SceneTitle(Catalog, Id), Place);
        }
        return FText::Format(IsSceneBound(Catalog, Id)
            ? LOCTEXT("JournalMeet", "Личное событие «{0}» · встреча {1}.")
            : LOCTEXT("JournalMissing", "Сцена «{0}» {1} пока недоступна."), SceneTitle(Catalog, Id), Place);
    }
    return Progress.bWaitingForExpeditionObjective
        ? LOCTEXT("NeedsOuting", "Вернитесь в лагерь после вылазки с выполненной основной целью.")
        : FText::GetEmpty();
}

UTexture2D* LoadStoryPortrait(const UGirlSaviorVisualNovelCatalog& Catalog, const FName RowId)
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
    if (!Camp || !State)
    {
        return;
    }
    const auto Progress = ResolveLioraStoryProgress(*State);
    const auto* Catalog = Camp->VisualNovelCatalog.Get();
    View.bShowJournal = true;
    View.JournalStage = StageLabel(Progress.Stage);
    if (Progress.Stage != EGirlSaviorLioraStoryStage::Unrescued)
    {
        const auto* Liora = Camp->FindUniqueRosterHeroine(LioraHeroineId);
        View.JournalPortrait = Liora ? Liora->Portrait.Get() : nullptr;
        View.JournalNext = NextMeetingText(*State, Catalog);
        const FName RequestScene = AvailableRequestScene(*State);
        FText RequestStep;
        if (!RequestScene.IsNone() && RequestScene != State->Story.Checkpoint.SceneId)
        {
            RequestStep = FText::Format(IsSceneBound(Catalog, RequestScene)
                ? LOCTEXT("JournalRequestTopic", "У Стола экспедиций поговорите с Лиорой: «{0}».")
                : LOCTEXT("JournalRequestUnavailable", "Разговор «{0}» пока недоступен."), SceneTitle(Catalog, RequestScene));
        }
        else if (CanSearchForLioraCopperRing(*State))
        {
            RequestStep = LOCTEXT("JournalSearch", "Из Лагеря: Стол экспедиций → Сбор ресурсов → Подготовка. Включите поиск медного кольца перед выходом.");
        }
        else if (State->Story.HasCompletedScene(LioraHandoverSceneId) && State->Progression.GetPurchasedSupportRankSum() == 0)
        {
            RequestStep = LOCTEXT("JournalBuy", "У костра откройте «Улучшения» и купите ранг умения Лиоры.");
        }
        else if (State->Story.HasCompletedScene(LioraHandoverSceneId) && State->Story.LioraRelationship == EGirlSaviorLioraRelationship::Undecided)
        {
            RequestStep = LOCTEXT("JournalRomance", "Для разговора «Проводник» нужен взаимный роман с Лиорой.");
        }
        if (!RequestStep.IsEmpty())
        {
            View.JournalNext = View.JournalNext.IsEmpty() ? RequestStep : FText::Format(
                LOCTEXT("JournalNextSteps", "{0}\n{1}"), View.JournalNext, RequestStep);
        }
        if (!Progress.LastCompletedSceneId.IsNone())
        {
            View.JournalLatest = FText::Format(LOCTEXT("Latest", "Последний эпизод · {0}"), SceneTitle(Catalog, Progress.LastCompletedSceneId));
        }
        TArray<FText> Titles;
        for (const auto& Completion : State->Story.Completions)
        {
            const FName Id = Completion.TerminalPosition.SceneId;
            if (Id != LioraRouteTalkSceneId && !GetLioraStorySceneLocation(Id).IsNone())
            {
                Titles.Add(SceneTitle(Catalog, Id));
                View.JournalLatest = FText::Format(LOCTEXT("Latest", "Последний эпизод · {0}"), Titles.Last());
            }
        }
        View.JournalHistory = FText::Join(FText::FromString(TEXT("\n")), Titles);
    }
    RefreshMeetingStoryOffer(View, CampfireMeeting);
}

void AGirlSaviorCampPlayerController::RefreshMeetingStoryOffer(FGirlSaviorCampUpgradeView& View, FName Meeting) const
{
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Camp = ResolveAuthoredCampCatalog();
    if (!IsStoryCampReady(State) || !Camp || Meeting.IsNone())
    {
        return;
    }
    View.StoryStatus = StoryOfferStatus;
    if (StoryRecoveryPoint && GetLioraStorySceneLocation(StoryRecoveryPoint->SceneId) == Meeting && Save->GetCampaignId() == StoryCampaignId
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
            if (CanStartLioraStoryScene(*State, StoryRecoveryPoint->SceneId)
                && IsSceneBound(Camp->VisualNovelCatalog, StoryRecoveryPoint->SceneId)
                && HasScenePresentation(Camp->VisualNovelCatalog, StoryRecoveryPoint->SceneId))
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
    const auto Progress = ResolveLioraStoryProgress(*State);
    const auto& Point = State->Story.Checkpoint;
    if (GetLioraStorySceneLocation(Point.SceneId) == Meeting)
    {
        View.StoryAction = LOCTEXT("Resume", "Продолжить сцену");
    }
    else if (GetLioraStorySceneLocation(Progress.NextSceneId) == Meeting)
    {
        if (IsSceneBound(Camp->VisualNovelCatalog, Progress.NextSceneId))
        {
            View.StoryAction = SceneTitle(Camp->VisualNovelCatalog, Progress.NextSceneId);
        }
        else
        {
            View.StoryStatus = NextMeetingText(*State, Camp->VisualNovelCatalog);
        }
    }
}

FName AGirlSaviorCampPlayerController::CurrentStoryMeeting() const
{
    if (Page == EGirlSaviorCampPage::Progression && CurrentStation == EGirlSaviorCampProgressionStation::Campfire)
        return CampfireMeeting;
    if (Page == EGirlSaviorCampPage::Heroine && ProfileHeroineId == LioraHeroineId)
        return LioraMeeting;
    return NAME_None;
}

void AGirlSaviorCampPlayerController::RefreshStorySource()
{
    if (auto* Widget = Cast<UGirlSaviorCampUpgradeWidget>(ModalWidget))
    {
        RefreshProgressionStation();
        Widget->FocusAvailableAction();
    }
    else
    {
        RefreshLioraTopics();
    }
}

FText AGirlSaviorCampPlayerController::GetMeetingPrompt(FName Meeting, const FText& DefaultPrompt) const
{
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Camp = ResolveAuthoredCampCatalog();
    if (!IsStoryCampReady(State) || !Camp) return DefaultPrompt;
    if (GetLioraStorySceneLocation(State->Story.Checkpoint.SceneId) == Meeting)
        return LOCTEXT("PromptResume", "E — Продолжить сцену");
    const FName RequestScene = AvailableRequestScene(*State);
    if (Meeting == LioraMeeting && !RequestScene.IsNone() && IsSceneBound(Camp->VisualNovelCatalog, RequestScene))
        return FText::Format(LOCTEXT("PromptRequestTopic", "E — Лиора · {0}"), SceneTitle(Camp->VisualNovelCatalog, RequestScene));
    const auto Progress = ResolveLioraStoryProgress(*State);
    if (GetLioraStorySceneLocation(Progress.NextSceneId) == Meeting && IsSceneBound(Camp->VisualNovelCatalog, Progress.NextSceneId))
        return LOCTEXT("PromptPersonal", "E — Личное событие");
    if (Meeting == LioraMeeting && Progress.bCanTalkAboutRoutes && IsSceneBound(Camp->VisualNovelCatalog, LioraRouteTalkSceneId))
        return LOCTEXT("PromptTalk", "E — Поговорить");
    return DefaultPrompt;
}

void AGirlSaviorCampPlayerController::RefreshLioraTopics()
{
    auto* Widget = Cast<UGirlSaviorCampHeroineInfoWidget>(ModalWidget);
    if (!Widget || CurrentStoryMeeting() != LioraMeeting) return;
    FGirlSaviorCampUpgradeView View;
    RefreshMeetingStoryOffer(View, LioraMeeting);
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Camp = ResolveAuthoredCampCatalog();
    FText Talk;
    FText Additional;
    if (Camp && IsStoryCampReady(State) && !StoryRecoveryPoint)
    {
        const auto Progress = ResolveLioraStoryProgress(*State);
        const FName SecondTopicId = State->Story.Checkpoint.SceneId == LioraRouteTalkSceneId
            ? Progress.NextSceneId : LioraRouteTalkSceneId;
        if (CanStartLioraStoryScene(*State, SecondTopicId) && GetLioraStorySceneLocation(SecondTopicId) == LioraMeeting
            && IsSceneBound(Camp->VisualNovelCatalog, SecondTopicId))
        {
            Talk = SceneTitle(Camp->VisualNovelCatalog, SecondTopicId);
        }
        const FName TopicId = AdditionalTopic(*State);
        if (!TopicId.IsNone() && GetLioraStorySceneLocation(TopicId) == LioraMeeting
            && IsSceneBound(Camp->VisualNovelCatalog, TopicId))
        {
            Additional = SceneTitle(Camp->VisualNovelCatalog, TopicId);
        }
        if (View.StoryStatus.IsEmpty())
        {
            if (CanStartLioraStoryScene(*State, LioraHandoverSceneId))
                View.StoryStatus = LOCTEXT("RingInWarehouse", "На складе: Медное кольцо Лиоры ×1");
            else if (CanSearchForLioraCopperRing(*State))
                View.StoryStatus = LOCTEXT("JournalSearch", "Из Лагеря: Стол экспедиций → Сбор ресурсов → Подготовка. Включите поиск медного кольца перед выходом.");
            else if (State->Story.HasCompletedScene(LioraHandoverSceneId))
                View.StoryStatus = LOCTEXT("RingHandedOver", "Кольцо передано. У костра доступны улучшения: Цепная молния и Статический след.");
            else if (Progress.bWaitingForExpeditionObjective)
                View.StoryStatus = NextMeetingText(*State, Camp->VisualNovelCatalog);
        }
    }
    Widget->SetStoryTopics(View.StoryAction, Talk, View.StoryRestartAction, View.StoryDiscardAction, View.StoryStatus, View.bCanBack, Additional);
}

void AGirlSaviorCampPlayerController::RequestCampfireStory()
{
    if (CurrentStoryMeeting() != CampfireMeeting) return;
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    if (IsStoryCampReady(State)) OpenCampStory(LioraIntroductionSceneId, State->Story.Checkpoint.SceneId == LioraIntroductionSceneId);
}

void AGirlSaviorCampPlayerController::RequestLioraAdditionalTopic()
{
    if (CurrentStoryMeeting() != LioraMeeting || StoryRecoveryPoint) return;
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    if (IsStoryCampReady(State)) OpenCampStory(AdditionalTopic(*State), false);
}

void AGirlSaviorCampPlayerController::RequestLioraTopic(bool bSecondTopic)
{
    if (CurrentStoryMeeting() != LioraMeeting || StoryRecoveryPoint) return;
    const auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    if (!IsStoryCampReady(State)) return;
    const auto& Point = State->Story.Checkpoint;
    const bool bResume = !bSecondTopic && GetLioraStorySceneLocation(Point.SceneId) == LioraMeeting;
    const auto Progress = ResolveLioraStoryProgress(*State);
    const FName SceneId = bResume ? Point.SceneId
        : bSecondTopic && Point.SceneId != LioraRouteTalkSceneId ? LioraRouteTalkSceneId : Progress.NextSceneId;
    OpenCampStory(SceneId, bResume);
}

void AGirlSaviorCampPlayerController::OpenCampStory(FName SceneId, bool bResume, bool bRestartFromRecovery)
{
    auto* Source = ModalWidget.Get();
    const auto SourcePage = Page;
    const FName Meeting = CurrentStoryMeeting();
    auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Camp = ResolveAuthoredCampCatalog();
    if (!Source || Meeting.IsNone() || GetLioraStorySceneLocation(SceneId) != Meeting || !Camp || !IsStoryCampReady(State))
    {
        return;
    }
    const auto* Catalog = Camp->VisualNovelCatalog.Get();
    if (bResume ? State->Story.Checkpoint.SceneId != SceneId : !CanStartLioraStoryScene(*State, SceneId))
    {
        return;
    }
    const auto& Checkpoint = State->Story.Checkpoint;
    TStrongObjectPtr<UGirlSaviorVisualNovelSession> Visit(NewObject<UGirlSaviorVisualNovelSession>(this));
    const auto* Settings = Cast<UGirlSaviorGameUserSettings>(UGameUserSettings::GetGameUserSettings());
    FString RestoreError;
    if (!Catalog || !Visit->Initialize(*Catalog, SceneId, State->Story,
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
        RefreshStorySource();
        return;
    }

    auto* Background = GetMeetingBackground(*Catalog, Meeting);
    auto* Hero = LoadStoryPortrait(*Catalog, TEXT("Hero_Default"));
    auto* Liora = LoadStoryPortrait(*Catalog, TEXT("Liora_Default"));
    const TSubclassOf<UGirlSaviorVisualNovelWidget> WidgetClass = Catalog->ReaderWidgetClass
        ? Catalog->ReaderWidgetClass.Get() : UGirlSaviorVisualNovelWidget::StaticClass();
    auto* Reader = CreateWidget<UGirlSaviorVisualNovelWidget>(this, WidgetClass);
    if (!Reader || !Background || !Hero || !Liora)
    {
        if (bResume)
        {
            StoryRecoveryPoint = Checkpoint;
            StoryCampaignId = Save->GetCampaignId();
        }
        StoryOfferStatus = LOCTEXT("SceneAssetsUnavailable", "Не удалось подготовить экран разговора.");
        RefreshStorySource();
        return;
    }

    if (SceneId == LioraHandoverSceneId && State->Warehouse.FindRef(LioraCopperRingId) == 1)
        Reader->ShowRingHandoverContext();
    Reader->SetPortraitAssets(Background, Hero, Liora);
    Reader->TakeWidget();
    if (!Reader->HasReaderLayout() || !PresentModal(Reader, EGirlSaviorCampPage::VisualNovel, 20))
    {
        StoryOfferStatus = LOCTEXT("SceneViewUnavailable", "Не удалось показать экран разговора.");
        RefreshStorySource();
        return;
    }
    // Keep the old panel attached until the replacement reader and its write are ready.
    if (bRestartFromRecovery && !TryClearStoryRecoveryPoint())
    {
        Reader->RemoveFromParent();
        ModalWidget = Source;
        Page = SourcePage;
        FInputModeUIOnly InputMode;
        InputMode.SetWidgetToFocus(Source->TakeWidget());
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        SetInputMode(InputMode);
        RefreshStorySource();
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
    auto* Save = GetCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Camp = ResolveAuthoredCampCatalog();
    if (CurrentStoryMeeting().IsNone() || !ModalWidget || !Camp || !Camp->WeaponTable || !IsStoryCampReady(State) || !StoryRecoveryPoint
        || Save->GetCampaignId() != StoryCampaignId || GetLioraStorySceneLocation(StoryRecoveryPoint->SceneId) != CurrentStoryMeeting()
        || (PendingStoryAction.IsSet() ? StoryRecoveryRestart.Get(false) != bRestart
            : *StoryRecoveryPoint != State->Story.Checkpoint)
        || (bRestart && !CanStartLioraStoryScene(*State, StoryRecoveryPoint->SceneId)))
    {
        return;
    }
    if (!StoryRecoveryRestart.IsSet() || StoryRecoveryRestart.GetValue() != bRestart)
    {
        StoryRecoveryRestart = bRestart;
        StoryOfferStatus = LOCTEXT("ReviewReset", "Сохранённое место разговора будет удалено. Подтвердите действие.");
        RefreshStorySource();
        return;
    }
    if (bRestart)
    {
        OpenCampStory(StoryRecoveryPoint->SceneId, false, true);
        return;
    }
    TryClearStoryRecoveryPoint();
    RefreshStorySource();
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
        if (StoryExpectedCheckpoint.IsSet() && StoryExpectedCheckpoint.SceneId != StoryVisit->GetCheckpoint().SceneId)
        {
            const auto* Camp = ResolveAuthoredCampCatalog();
            StoryVisit->SetOverlay(EStoryOverlay::ConfirmReplace, FText::Format(
                LOCTEXT("Replace", "Заменить сохранённую точку сцены «{0}»?"),
                SceneTitle(Camp ? Camp->VisualNovelCatalog.Get() : nullptr, StoryExpectedCheckpoint.SceneId)));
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
            LOCTEXT("Discard", "Выйти из разговора и сбросить черновик сцены?"));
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
        if (StoryVisit->HandleReaderAction(Action, Argument) && Action == EStoryAction::SelectChoice
            && StoryVisit->GetCurrentExit() == EGirlSaviorDialogueExit::Defer)
        {
            CommitStoryAction(Action);
            return;
        }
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
            Result = StoryExpectedCheckpoint.SceneId == StoryVisit->GetCheckpoint().SceneId
                ? Save->TryDiscardStoryCheckpoint(*Camp->WeaponTable, StoryCampaignId, StoryExpectedCheckpoint, Error)
                : EStoryCommit::NoChange;
            break;
        case EStoryAction::Complete:
            Result = Save->TryCompleteStoryScene(*Camp, StoryCampaignId, StoryVisit->GetCheckpoint(),
                StoryExpectedCheckpoint, StoryVisit->GetReadLineIds(), Error);
            break;
        case EStoryAction::SelectChoice:
            Result = Save->TryDeferStoryScene(*Camp, StoryCampaignId, StoryVisit->GetCheckpoint(), StoryExpectedCheckpoint, Error);
            break;
        default: break;
        }
    }
    if (StoryCommitSucceeded(Result))
    {
        bStoryExitQueued = true;
        return;
    }
    StoryVisit->SetOverlay(EStoryOverlay::SaveError, Error, Result != EStoryCommit::Uncertain && Action != EStoryAction::SelectChoice);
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
            const auto* Camp = ResolveAuthoredCampCatalog();
            const auto* Liora = PendingStoryAction == EStoryAction::Complete && Camp
                && StoryVisit->GetCheckpoint().SceneId == LioraHandoverSceneId
                ? Camp->FindUniqueRosterHeroine(LioraHeroineId) : nullptr;
            ResumeCampWalking();
            if (Liora) OpenHeroineInfo(*Liora);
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
