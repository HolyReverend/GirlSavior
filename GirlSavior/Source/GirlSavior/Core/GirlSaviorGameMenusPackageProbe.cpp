#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Containers/Ticker.h"
#include "Core/GirlSaviorGameUserSettings.h"
#include "Core/GirlSaviorMainMenu.h"
#include "Core/UI/GirlSaviorSessionMenuWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Story/GirlSaviorVisualNovelWidget.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorGameMenusProbe, Log, All);

namespace
{
template <typename WidgetType>
WidgetType* FindPresentedWidget(UWorld& World)
{
    for (TObjectIterator<WidgetType> It; It; ++It)
    {
        if (It->GetWorld() == &World && It->IsInViewport())
        {
            return *It;
        }
    }
    return nullptr;
}

bool FinishProbe(FName Scenario, bool bPassed)
{
    UE_LOG(LogGirlSaviorGameMenusProbe, Display, TEXT("%s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), *Scenario.ToString());
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("GameMenusPackageProbe"));
    return false;
}

struct FMenuProbe
{
    FName Scenario;
    TWeakObjectPtr<UGameInstance> Instance;
    double DeadlineSeconds = 0.0;
    int32 Step = 0;
    int64 Generation = 0;
    FGuid RunId;
    FName MarkerId;
    FGirlSaviorStoryCheckpoint StoryPoint;
    TMap<FName, int32> Warehouse;
    FIntPoint InitialViewportSize;
    EWindowMode::Type InitialWindowMode = EWindowMode::Windowed;

    bool CheckVideo(UWorld& World, AGirlSaviorCampPlayerController* Camp)
    {
        const auto* ViewportClient = World.GetGameViewport();
        FViewport* Viewport = ViewportClient ? ViewportClient->Viewport : nullptr;
        if (Step <= 1)
        {
            if (Step == 0 || !Camp || !Viewport || Camp->GetCurrentPage() != EGirlSaviorCampPage::Walking)
            {
                return true;
            }
            Camp->SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (!Camp->CanUseGameplayInput())
            {
                return true;
            }
            Step = 2;
            const bool bOpened = Camp->InputKey(
                FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, EKeys::Escape, IE_Pressed, FPlatformTime::Cycles64()));
            return bOpened || FinishProbe(Scenario, false);
        }
        auto* Pause = FindPresentedWidget<UGirlSaviorCampPauseMenuWidget>(World);
        auto* Settings = Cast<UGirlSaviorGameUserSettings>(UGameUserSettings::GetGameUserSettings());
        if (!Pause || !Settings || !Viewport || !UGameplayStatics::IsGamePaused(&World))
        {
            return Step == 2 ? true : FinishProbe(Scenario, false);
        }
        const FIntPoint ViewportSize = Viewport->GetSizeXY();
        const EWindowMode::Type Mode = Viewport->GetWindowMode();
        if (Step == 2)
        {
            InitialViewportSize = ViewportSize;
            InitialWindowMode = Mode;
            FText Error;
            if (Mode != EWindowMode::Windowed || !Settings->BeginVideoPreview(*Pause,
                EWindowMode::WindowedFullscreen, InitialViewportSize, Error))
            {
                UE_LOG(LogGirlSaviorGameMenusProbe, Display, TEXT("Preview unavailable mode=%d size=%s %s"),
                    int32(Mode), *ViewportSize.ToString(), *Error.ToString());
                return FinishProbe(Scenario, false);
            }
            UE_LOG(LogGirlSaviorGameMenusProbe, Display, TEXT("Initial paused display %s"), *ViewportSize.ToString());
            Step = 3;
        }
        else if (Step == 3 && Mode == EWindowMode::WindowedFullscreen && ViewportSize != InitialViewportSize)
        {
            UE_LOG(LogGirlSaviorGameMenusProbe, Display, TEXT("Preview paused display %s"), *ViewportSize.ToString());
            Step = 4;
        }
        else if (Step == 4 && Settings->GetVideoPreviewSecondsRemaining(*Pause) <= 0.0
            && Mode == InitialWindowMode && ViewportSize == InitialViewportSize)
        {
            UE_LOG(LogGirlSaviorGameMenusProbe, Display, TEXT("Restored paused display %s"), *ViewportSize.ToString());
            return FinishProbe(Scenario, true);
        }
        return true;
    }

    bool Tick(float)
    {
        auto* World = Instance.IsValid() ? Instance->GetWorld() : nullptr;
        auto* Save = Instance.IsValid() ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
        if (!World || FPlatformTime::Seconds() > DeadlineSeconds)
        {
            UE_LOG(LogGirlSaviorGameMenusProbe, Display, TEXT("Timed out in step %d"), Step);
            return FinishProbe(Scenario, false);
        }
        const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
        if (!State)
        {
            return true;
        }
        if (!Save->UsesIsolatedCampaignStorage())
        {
            return FinishProbe(Scenario, false);
        }
        auto* Menu = FindPresentedWidget<UGirlSaviorSessionMenuWidget>(*World);
        auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
        const auto* Checkpoint = State->GetActiveExpeditionCheckpoint();
        if (Step == 0 && Menu)
        {
            Generation = Save->GetGeneration();
            Warehouse = State->Warehouse;
            StoryPoint = State->Story.Checkpoint;
            if (Scenario == TEXT("StoryPrepare"))
            {
                const auto* Definition = LoadObject<UGirlSaviorCampDefinition>(nullptr,
                    TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
                FGirlSaviorStoryCheckpoint Point;
                Point.SceneId = GirlSavior::Story::LioraIntroductionSceneId;
                Point.CurrentLineId = TEXT("C01_M01_Liora_D03");
                Point.bLioraRescued = true;
                FText Error;
                const auto Result = Definition ? Save->TrySaveStoryCheckpointForDirectResume(*Definition,
                    Save->GetCampaignId(), Point, StoryPoint, {}, Error) : EGirlSaviorCampaignCommitResult::Rejected;
                if (!Error.IsEmpty())
                {
                    UE_LOG(LogGirlSaviorGameMenusProbe, Display, TEXT("%s"), *Error.ToString());
                }
                return FinishProbe(Scenario, Result == EGirlSaviorCampaignCommitResult::Applied);
            }
            if (Scenario == TEXT("Fresh") || Scenario == TEXT("Video"))
            {
                if (Generation != 0) { return FinishProbe(Scenario, false); }
                Step = 1;
                Menu->OnNewGame.ExecuteIfBound();
                return true;
            }
            if (Scenario == TEXT("Expedition") && Checkpoint)
            {
                RunId = Checkpoint->RunId;
                MarkerId = Checkpoint->Marker.MarkerId;
            }
            if (Scenario == TEXT("Results"))
            {
                RunId = State->PendingExpeditionResultRunId;
            }
            if (Generation <= 0 || ((Scenario == TEXT("Expedition") || Scenario == TEXT("Results")) && !RunId.IsValid()))
            {
                return FinishProbe(Scenario, false);
            }
            Step = 1;
            Menu->OnContinue.ExecuteIfBound();
            return true;
        }
        if (Scenario == TEXT("Fresh") && Camp && Camp->CanUseGameplayInput())
        {
            return FinishProbe(Scenario, Save->GetGeneration() == 1
                && State->ResumeDestination == EGirlSaviorResumeDestination::Camp && State->Warehouse.IsEmpty());
        }
        if (Scenario == TEXT("Video"))
        {
            return CheckVideo(*World, Camp);
        }
        if (Scenario == TEXT("Results"))
        {
            if (auto* Report = FindPresentedWidget<UGirlSaviorExpeditionResultsWidget>(*World); Step == 1 && Report)
            {
                if (Save->GetGeneration() != Generation || State->PendingExpeditionResultRunId != RunId)
                {
                    return FinishProbe(Scenario, false);
                }
                Step = 2;
                Report->OnAcknowledge.ExecuteIfBound();
                return true;
            }
            if (Step == 2 && Camp && Camp->CanUseGameplayInput())
            {
                return FinishProbe(Scenario, Save->GetGeneration() == Generation + 1
                    && !State->PendingExpeditionResultRunId.IsValid() && State->Warehouse.OrderIndependentCompareEqual(Warehouse));
            }
        }
        if (Scenario == TEXT("Expedition"))
        {
            const bool bSamePoint = Checkpoint && Checkpoint->RunId == RunId && Checkpoint->Marker.MarkerId == MarkerId
                && Save->GetGeneration() == Generation && State->Story.Checkpoint == StoryPoint;
            auto* Pause = FindPresentedWidget<UGirlSaviorCampPauseMenuWidget>(*World);
            if (Step == 1 && !Menu && Pause && UGameplayStatics::IsGamePaused(World))
            {
                if (!bSamePoint) { return FinishProbe(Scenario, false); }
                Pause->OnMainMenu.ExecuteIfBound();
                Pause->OnBack.ExecuteIfBound();
                if (!UGameplayStatics::IsGamePaused(World)) { return FinishProbe(Scenario, false); }
                Pause->OnMainMenu.ExecuteIfBound();
                Step = 2;
                Pause->OnQuit.ExecuteIfBound();
                return true;
            }
            if (Step == 2 && Menu)
            {
                if (!bSamePoint) { return FinishProbe(Scenario, false); }
                Step = 3;
                Menu->OnContinue.ExecuteIfBound();
                return true;
            }
            if (Step == 3 && !Menu && Pause && UGameplayStatics::IsGamePaused(World))
            {
                return FinishProbe(Scenario, bSamePoint);
            }
        }
        if (Scenario == TEXT("Story"))
        {
            if (auto* Reader = FindPresentedWidget<UGirlSaviorVisualNovelWidget>(*World); (Step == 1 || Step == 3) && Reader)
            {
                if (!Camp || Camp->GetCurrentPage() != EGirlSaviorCampPage::VisualNovel || !StoryPoint.IsSet()
                    || State->Story.Checkpoint != StoryPoint || Save->GetGeneration() != Generation)
                {
                    return FinishProbe(Scenario, false);
                }
                const bool bReturnToCamp = Step == 3;
                ++Step;
                Reader->OnAction.ExecuteIfBound(EGirlSaviorVisualNovelAction::OpenMenu, NAME_None);
                Reader->OnAction.ExecuteIfBound(bReturnToCamp ? EGirlSaviorVisualNovelAction::SaveAndReturn
                    : EGirlSaviorVisualNovelAction::SaveAndOpenMainMenu, NAME_None);
                return true;
            }
            if (Step == 2 && Menu)
            {
                if (State->ResumeDestination != EGirlSaviorResumeDestination::Story || State->Story.Checkpoint != StoryPoint
                    || Save->GetGeneration() != Generation)
                {
                    return FinishProbe(Scenario, false);
                }
                Step = 3;
                Menu->OnContinue.ExecuteIfBound();
                return true;
            }
            if (Step == 4 && Camp && Camp->CanUseGameplayInput())
            {
                return FinishProbe(Scenario, Save->GetGeneration() == Generation + 1
                    && State->ResumeDestination == EGirlSaviorResumeDestination::Camp && State->Story.Checkpoint == StoryPoint);
            }
        }
        return true;
    }
};

FAutoConsoleCommandWithWorldAndArgs ProbeGameMenus(
    TEXT("GirlSavior.TestGameMenus"),
    TEXT("Validate a packaged Main Menu route in an explicit isolated profile."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        FString Profile;
        FGuid ProfileId;
        if (!World || !GirlSavior::MainMenu::IsMenuWorld(*World) || Args.Num() != 1
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)
            || !FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid())
        {
            FinishProbe(TEXT("Preconditions"), false);
            return;
        }
        const FName Scenario(*Args[0]);
        const auto Probe = MakeShared<FMenuProbe>();
        Probe->Scenario = Scenario;
        Probe->Instance = World->GetGameInstance();
        Probe->DeadlineSeconds = FPlatformTime::Seconds() + 45.0;
        FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateLambda([Probe](float DeltaSeconds) { return Probe->Tick(DeltaSeconds); }), 0.1f);
    }));
}

#endif
