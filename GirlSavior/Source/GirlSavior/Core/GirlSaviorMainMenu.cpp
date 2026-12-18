#include "Core/GirlSaviorMainMenu.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Core/GirlSaviorGameUserSettings.h"
#include "Core/UI/GirlSaviorSessionMenuWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorMainMenu"

namespace
{
const TCHAR MenuMap[] = TEXT("/Game/Maps/MainMenu");
const TCHAR SeamlessWorldMap[] = TEXT("/Game/Maps/SeamlessWorld");
const TCHAR CampDefinition[] = TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype");

FText DescribeDestination(const UGirlSaviorCampaignSaveSubsystem& Save, const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorCampaignState& State)
{
    switch (State.ResumeDestination)
    {
    case EGirlSaviorResumeDestination::Camp:
        return Save.GetPendingExpeditionResult() ? LOCTEXT("Results", "Лагерь · Итоги вылазки") : LOCTEXT("Camp", "Лагерь");
    case EGirlSaviorResumeDestination::Expedition:
        if (const auto* Point = State.GetActiveExpeditionCheckpoint())
        {
            FText Error;
            FGirlSaviorExpeditionSpec Spec;
            const FText Label = GirlSavior::CampUI::GetCheckpointLabel(*Point);
            return Camp.ResolveExpedition(Point->MissionId, Spec, Error)
                ? FText::Format(LOCTEXT("Checkpoint", "{0} · {1}"), Spec.DisplayName, Label)
                : LOCTEXT("SavedExpedition", "Сохранённая вылазка");
        }
        break;
    case EGirlSaviorResumeDestination::Story:
        if (Camp.VisualNovelCatalog && State.Story.Checkpoint.IsSet())
        {
            if (const FText* Title = Camp.VisualNovelCatalog->SceneTitles.Find(State.Story.Checkpoint.SceneId))
            {
                return FText::Format(LOCTEXT("Story", "Сцена · {0}"), *Title);
            }
            return LOCTEXT("SavedScene", "Сохранённая сцена");
        }
        break;
    }
    return FText::GetEmpty();
}
}

bool GirlSavior::MainMenu::IsMenuWorld(const UWorld& World)
{
    const FString PackagePath = World.GetOutermost()->GetName();
    const FString Path = FPackageName::GetLongPackagePath(PackagePath);
    const FString ShortName = UWorld::RemovePIEPrefix(FPackageName::GetShortName(PackagePath));
    return Path / ShortName == MenuMap;
}

bool GirlSavior::MainMenu::Open(UWorld& World, FSimpleDelegate OnFailure)
{
    auto* Instance = World.GetGameInstance();
    auto* Session = Instance ? Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>() : nullptr;
    if (World.bIsTearingDown || !FPackageName::DoesPackageExist(MenuMap)
        || !Session || !Session->TrackMainMenuTravel(World, MoveTemp(OnFailure)))
    {
        return false;
    }
    UGameplayStatics::OpenLevel(&World, FName(MenuMap));
    return true;
}

AGirlSaviorMainMenuGameMode::AGirlSaviorMainMenuGameMode()
{
    DefaultPawnClass = nullptr;
    PlayerControllerClass = AGirlSaviorMainMenuPlayerController::StaticClass();
}

void AGirlSaviorMainMenuPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController())
    {
        return;
    }
    Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr, CampDefinition);
    if (auto* Settings = Cast<UGirlSaviorGameUserSettings>(UGameUserSettings::GetGameUserSettings()))
    {
        Settings->ApplyAudioSettings(GetWorld());
    }
    Menu = CreateWidget<UGirlSaviorSessionMenuWidget>(this);
    if (Menu)
    {
        Menu->SetIsFocusable(true);
    }
    if (!Menu || !Menu->AddToPlayerScreen())
    {
        UE_LOG(LogTemp, Error, TEXT("Could not present the GirlSavior Main Menu."));
        return;
    }
    Menu->OnContinue.BindUObject(this, &ThisClass::ContinueCampaign);
    Menu->OnNewGame.BindUObject(this, &ThisClass::StartCampaign);
    Menu->OnRecover.BindUObject(this, &ThisClass::RecoverCampaign);
    if (auto* Session = GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>())
    {
        Session->OnTravelRequestFailed.AddUObject(this, &ThisClass::HandleExpeditionTravelFailure);
    }
    GEngine->OnTravelFailure().AddUObject(this, &ThisClass::HandleTravelFailure);
    bShowMouseCursor = true;
    auto* OwnerSession = GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
    RefreshMenu(OwnerSession ? OwnerSession->TakeResumeFailure() : FText::GetEmpty());
    FInputModeUIOnly InputMode;
    const auto FocusTarget = Menu->GetPrimaryFocusTarget();
    InputMode.SetWidgetToFocus(FocusTarget.IsValid() ? FocusTarget : Menu->TakeWidget());
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(InputMode);
    Menu->FocusPrimary();
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    FString Mode;
    FString UserDir;
    if (FParse::Value(FCommandLine::Get(), TEXT("Passage54Check="), Mode)
        && FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir) && !UserDir.IsEmpty())
    {
        const auto* Save = GetCampaignSave();
        const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
        const bool bPresent = Menu->IsContinueEnabledForTest();
        const bool bClean = State && State->ResumeDestination == EGirlSaviorResumeDestination::Camp
            && !State->GetActiveExpeditionCheckpoint() && !State->Story.Checkpoint.IsSet()
            && !Save->GetPendingExpeditionResult() && State->Visits.Suspended.IsEmpty() && State->HeroHealthFraction == 1.f;
        const bool bEmpty = bClean && !bPresent && DisplayedGeneration == 0;
        const bool bExisting = bClean && bPresent && DisplayedGeneration > 0;
        const bool bCreate = Mode == TEXT("Create") && bEmpty;
        const bool bReplace = Mode == TEXT("NewGame") && bExisting;
        const bool bContinue = Mode == TEXT("Continue") && bExisting;
        const bool bHold = Mode == TEXT("Hold") && bClean;
        const bool bTravel = bCreate || bReplace || bContinue;
        const bool bExpected = bTravel || bHold || (Mode == TEXT("Empty") && bEmpty)
            || (Mode == TEXT("Blocked") && !bPresent && !State && Save && !Save->GetRecoveryOffer());
        const FGuid Before = DisplayedCampaignId;
        const int64 Generation = DisplayedGeneration;
        const TWeakObjectPtr<UGameInstance> Instance(GetGameInstance());
        const double Start = FPlatformTime::Seconds();
        UE_LOG(LogTemp, Display, TEXT("EPOCH54 menu continue=%d generation=%lld campaign=%s"), bPresent, Generation, *Before.ToString());
        if (bHold) { UE_LOG(LogTemp, Display, TEXT("EPOCH54 HOLDING")); }
        if (bContinue) { Menu->OnContinue.ExecuteIfBound(); }
        if (bCreate || bReplace) { Menu->OnNewGame.ExecuteIfBound(); }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
            [Instance, Mode, bExpected, bTravel, bHold, bContinue, Before, Generation, Start](float)
        {
            const double Elapsed = FPlatformTime::Seconds() - Start;
            if (bHold && Elapsed < 10.) { return true; }
            auto* World = Instance.IsValid() ? Instance->GetWorld() : nullptr;
            auto* Current = Instance.IsValid() ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            auto* CampController = World ? Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()) : nullptr;
            const bool bArrived = CampController && CampController->GetPawn() && Current && Current->GetCommittedCampaignState()
                && Current->GetCommittedCampaignState()->ResumeDestination == EGirlSaviorResumeDestination::Camp;
            if (bTravel && !bArrived && Elapsed < 15.) { return true; }
            const bool bPassed = bExpected && (!bTravel || (bArrived && !Current->HasUncertainWrite()
                && Current->GetGeneration() == Generation + (bContinue ? 0 : 1)
                && (Current->GetCampaignId() == Before) == bContinue));
            UE_LOG(LogTemp, Display, TEXT("EPOCH54 %s mode=%s camp=%d"), bPassed ? TEXT("PASS") : TEXT("FAIL"), *Mode, bArrived);
            FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("Passage54Check"));
            return false;
        }));
    }
#endif
}

void AGirlSaviorMainMenuPlayerController::EndPlay(EEndPlayReason::Type EndPlayReason)
{
    if (GEngine)
    {
        GEngine->OnTravelFailure().RemoveAll(this);
    }
    if (auto* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>() : nullptr)
    {
        Session->OnTravelRequestFailed.RemoveAll(this);
    }
    if (Menu)
    {
        Menu->RemoveFromParent();
        Menu = nullptr;
    }
    Super::EndPlay(EndPlayReason);
}

UGirlSaviorCampaignSaveSubsystem* AGirlSaviorMainMenuPlayerController::GetCampaignSave() const
{
    return GetGameInstance() ? GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
}

void AGirlSaviorMainMenuPlayerController::RefreshMenu(const FText& OverrideStatus)
{
    if (!Menu)
    {
        return;
    }
    auto* Save = GetCampaignSave();
    FText Status;
    const auto Load = Save && Camp ? Save->EnsureCampaignLoaded(Camp->WeaponTable, Status)
        : EGirlSaviorCampaignLoadStatus::ContentError;
    const auto* State = Load == EGirlSaviorCampaignLoadStatus::Ready ? Save->GetCommittedCampaignState() : nullptr;
    DisplayedCampaignId = State ? Save->GetCampaignId() : FGuid{};
    DisplayedGeneration = State ? Save->GetGeneration() : 0;
    const auto* RecoveryOffer = Save ? Save->GetRecoveryOffer() : nullptr;
    DisplayedRecoveryOfferId = RecoveryOffer ? RecoveryOffer->OfferId : FGuid{};
    const bool bHasSave = State && DisplayedGeneration > 0;
    FText Destination = bHasSave && !Save->HasUncertainWrite() ? DescribeDestination(*Save, *Camp, *State) : FText{};
    if (Status.IsEmpty())
    {
        Status = State && !bHasSave ? LOCTEXT("NoSave", "Сохранённой игры пока нет.")
            : LOCTEXT("ContinueUnavailable", "Сохранённое место недоступно.");
    }
    Menu->SetMainMenuState(!OverrideStatus.IsEmpty() ? OverrideStatus : Destination.IsEmpty() ? Status : Destination,
        !Destination.IsEmpty(), State || bRetryNewGame, bHasSave && !bRetryNewGame, DisplayedRecoveryOfferId.IsValid());
}

void AGirlSaviorMainMenuPlayerController::ContinueCampaign()
{
    auto* Save = GetCampaignSave();
    UWorld* World = GetWorld();
    if (bTravelPending || !Menu || !World || World->bIsTearingDown || !Save || !Camp || DisplayedGeneration <= 0)
    {
        return;
    }
    FText Error;
    if (Save->EnsureCampaignLoaded(Camp->WeaponTable, Error) != EGirlSaviorCampaignLoadStatus::Ready
        || Save->GetCampaignId() != DisplayedCampaignId || Save->GetGeneration() != DisplayedGeneration || Save->HasUncertainWrite())
    {
        RefreshMenu(Error.IsEmpty() ? LOCTEXT("ContinueChanged", "Сохранение изменилось. Проверьте место продолжения.") : Error);
        Menu->FocusPrimary();
        return;
    }
    const auto* State = Save->GetCommittedCampaignState();
    if (!State)
    {
        RefreshMenu();
        Menu->FocusPrimary();
        return;
    }
    SetTravelPending(true);
    switch (State->ResumeDestination)
    {
    case EGirlSaviorResumeDestination::Expedition:
        if (const auto* Point = State->GetActiveExpeditionCheckpoint())
        {
            auto* Session = GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
            if (Session && Session->RequestResume(*World, *Camp, DisplayedCampaignId, Point->RunId, DisplayedGeneration, Error))
            {
                return;
            }
        }
        if (Error.IsEmpty())
        {
            Error = LOCTEXT("SavedRouteUnavailable", "Не удалось восстановить маршрут вылазки.");
        }
        break;
    case EGirlSaviorResumeDestination::Camp:
    case EGirlSaviorResumeDestination::Story:
        if (const FName Map = ResolveCampBootstrapMap(Error); !Map.IsNone())
        {
            UGameplayStatics::OpenLevel(this, Map);
            return;
        }
        break;
    }
    HandleExpeditionTravelFailure(*World, Error);
}

void AGirlSaviorMainMenuPlayerController::StartCampaign()
{
    auto* Save = GetCampaignSave();
    if (bTravelPending || !Menu || !GetWorld() || GetWorld()->bIsTearingDown || !Save || !Camp || !Camp->WeaponTable)
    {
        return;
    }
    FText Error;
    const FName Map = ResolveCampBootstrapMap(Error);
    if (Map.IsNone())
    {
        if (bRetryNewGame)
        {
            Menu->SetMainMenuState(Error, false, true, false, false);
        }
        else
        {
            RefreshMenu(Error);
        }
        Menu->FocusPrimary();
        return;
    }
    const auto Result = Save->TryStartNewCampaign(*Camp->WeaponTable, DisplayedCampaignId, DisplayedGeneration, Error);
    bRetryNewGame = Result == EGirlSaviorCampaignCommitResult::Uncertain
        || Result == EGirlSaviorCampaignCommitResult::FailedUnchanged;
    if (Result == EGirlSaviorCampaignCommitResult::Applied)
    {
        SetTravelPending(true);
        UGameplayStatics::OpenLevel(this, Map, true, TEXT("CampIgnition"));
        return;
    }
    if (bRetryNewGame)
    {
        Menu->SetMainMenuState(Error, false, true, false, false);
        Menu->FocusPrimary();
        return;
    }
    RefreshMenu(Error);
    Menu->FocusPrimary();
}

void AGirlSaviorMainMenuPlayerController::RecoverCampaign()
{
    auto* Save = GetCampaignSave();
    const auto* Offer = Save ? Save->GetRecoveryOffer() : nullptr;
    if (bTravelPending || !Menu || !Camp || !Camp->WeaponTable)
    {
        return;
    }
    FText Error;
    if (!Offer || Offer->OfferId != DisplayedRecoveryOfferId)
    {
        RefreshMenu(LOCTEXT("RecoveryChanged", "Предложение восстановления изменилось. Проверьте сохранение."));
        Menu->FocusPrimary();
        return;
    }
    const auto ConfirmedOffer = *Offer;
    Save->ConfirmCampaignRecovery(*Camp->WeaponTable, ConfirmedOffer, Error);
    RefreshMenu(Error);
    Menu->FocusPrimary();
}

FName AGirlSaviorMainMenuPlayerController::ResolveCampBootstrapMap(FText& OutError) const
{
    FName Map(SeamlessWorldMap);
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    FString Mode;
    FString UserDir;
    if (const auto* Save = GetCampaignSave(); Save && Save->UsesIsolatedCampaignStorage()
        && FParse::Value(FCommandLine::Get(), TEXT("Passage54Check="), Mode)
        && FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir) && !UserDir.IsEmpty())
    {
        Map = Camp->CampMap.ToSoftObjectPath().GetLongPackageFName();
    }
#endif
    if (Map.IsNone() || !FPackageName::DoesPackageExist(Map.ToString()))
    {
        OutError = LOCTEXT("MissingCamp", "Не удалось открыть карту Лагеря.");
        return NAME_None;
    }
    return Map;
}

void AGirlSaviorMainMenuPlayerController::SetTravelPending(bool bPending)
{
    bTravelPending = bPending;
    Menu->SetBusy(bPending);
}

void AGirlSaviorMainMenuPlayerController::HandleExpeditionTravelFailure(UWorld& World, const FText& Error)
{
    if (bTravelPending && Menu && &World == GetWorld() && !World.bIsTearingDown)
    {
        SetTravelPending(false);
        RefreshMenu(Error.IsEmpty() ? LOCTEXT("TravelFailed", "Не удалось открыть сохранённое место.") : Error);
        Menu->FocusPrimary();
    }
}

void AGirlSaviorMainMenuPlayerController::HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error)
{
    if (bTravelPending && World && World == GetWorld())
    {
        HandleExpeditionTravelFailure(*World, LOCTEXT("MapFailed", "Не удалось открыть карту. Повторите попытку."));
    }
}

#undef LOCTEXT_NAMESPACE
