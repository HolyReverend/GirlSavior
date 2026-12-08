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

#define LOCTEXT_NAMESPACE "GirlSaviorMainMenu"

namespace
{
const TCHAR MenuMap[] = TEXT("/Game/Maps/MainMenu");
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
                : FText::GetEmpty();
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
    RefreshMenu();
    FInputModeUIOnly InputMode;
    const auto FocusTarget = Menu->GetPrimaryFocusTarget();
    InputMode.SetWidgetToFocus(FocusTarget.IsValid() ? FocusTarget : Menu->TakeWidget());
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(InputMode);
    Menu->FocusPrimary();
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
    const bool bHasSave = State && DisplayedGeneration > 0;
    FText Destination = bHasSave && !Save->HasUncertainWrite() ? DescribeDestination(*Save, *Camp, *State) : FText{};
    if (Status.IsEmpty())
    {
        Status = State && !bHasSave ? LOCTEXT("NoSave", "Сохранённой игры пока нет.")
            : LOCTEXT("ContinueUnavailable", "Сохранённое место недоступно.");
    }
    Menu->SetMainMenuState(!OverrideStatus.IsEmpty() ? OverrideStatus : Destination.IsEmpty() ? Status : Destination,
        !Destination.IsEmpty(), State || bRetryNewGame, bHasSave && !bRetryNewGame, Save && Save->GetRecoveryOffer());
}

void AGirlSaviorMainMenuPlayerController::ContinueCampaign()
{
    auto* Save = GetCampaignSave();
    if (bTravelPending || !Save || !Camp || DisplayedGeneration <= 0)
    {
        return;
    }
    FText Error;
    if (Save->EnsureCampaignLoaded(Camp->WeaponTable, Error) != EGirlSaviorCampaignLoadStatus::Ready
        || Save->GetCampaignId() != DisplayedCampaignId || Save->GetGeneration() != DisplayedGeneration || Save->HasUncertainWrite())
    {
        RefreshMenu(Error);
        Menu->FocusPrimary();
        return;
    }
    const auto* State = Save->GetCommittedCampaignState();
    if (const auto* Point = State->GetActiveExpeditionCheckpoint();
        State->ResumeDestination == EGirlSaviorResumeDestination::Expedition && Point)
    {
        auto* Session = GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        SetTravelPending(true);
        if (Session && Session->RequestResume(*GetWorld(), *Camp, DisplayedCampaignId, Point->RunId, DisplayedGeneration, Error))
        {
            return;
        }
    }
    else if (OpenCamp(Error))
    {
        return;
    }
    HandleExpeditionTravelFailure(*GetWorld(), Error);
}

void AGirlSaviorMainMenuPlayerController::StartCampaign()
{
    auto* Save = GetCampaignSave();
    if (bTravelPending || !Save || !Camp || !Camp->WeaponTable)
    {
        return;
    }
    FText Error;
    const auto Result = Save->TryStartNewCampaign(*Camp->WeaponTable, DisplayedCampaignId, DisplayedGeneration, Error);
    bRetryNewGame = Result == EGirlSaviorCampaignCommitResult::Uncertain
        || Result == EGirlSaviorCampaignCommitResult::FailedUnchanged;
    if (Result == EGirlSaviorCampaignCommitResult::Applied && OpenCamp(Error))
    {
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
    if (bTravelPending || !Camp || !Camp->WeaponTable || !Offer)
    {
        return;
    }
    FText Error;
    const auto ConfirmedOffer = *Offer;
    Save->ConfirmCampaignRecovery(*Camp->WeaponTable, ConfirmedOffer, Error);
    RefreshMenu(Error);
    Menu->FocusPrimary();
}

bool AGirlSaviorMainMenuPlayerController::OpenCamp(FText& OutError)
{
    if (Camp->CampMap.IsNull() || !FPackageName::DoesPackageExist(Camp->CampMap.ToSoftObjectPath().GetLongPackageName()))
    {
        OutError = LOCTEXT("MissingCamp", "Не удалось открыть карту Лагеря.");
        return false;
    }
    SetTravelPending(true);
    UGameplayStatics::OpenLevelBySoftObjectPtr(this, Camp->CampMap);
    return true;
}

void AGirlSaviorMainMenuPlayerController::SetTravelPending(bool bPending)
{
    bTravelPending = bPending;
    Menu->SetBusy(bPending);
}

void AGirlSaviorMainMenuPlayerController::HandleExpeditionTravelFailure(UWorld& World, const FText& Error)
{
    if (&World == GetWorld() && !World.bIsTearingDown)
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
