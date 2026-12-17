#include "Encounters/GirlSaviorCombatEncounter.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Core/GirlSaviorMainMenu.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/GameInstance.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCheckpointScheduling.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NavigationSystem.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionCheckpointRuntime"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCheckpoint, Log, All);

namespace
{
using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;
using ECommit = EGirlSaviorCampaignCommitResult;
}

bool AGirlSaviorCombatEncounter::FinishCheckpointInitialization(AGirlSaviorCharacter& Pawn, const FGirlSaviorExpeditionLaunch& Launch,
    const FGirlSaviorRunLootInit& LootInit, FText& OutError)
{
    auto* Session = GetExpeditionSession();
    const auto* Admitted = Session ? Session->GetAdmittedLaunch(*GetWorld(), CampRunId) : nullptr;
    auto* Route = GetBoundExpeditionRoute();
    if (!Admitted || !Route || !Route->InitializeCheckpointBindings(*Admitted, Pawn.GetActorTransform(), OutError))
    {
        return false;
    }

    bLiveCheckpoints = true;
    CheckpointUpdateHandle = FWorldDelegates::OnWorldTickEnd.AddUObject(this, &ThisClass::AtCheckpointUpdateEnd);
    CheckpointTravelFailureHandle = Session->OnTravelRequestFailed.AddUObject(this, &ThisClass::HandleCheckpointTravelFailure);
    if (const auto* Saved = Launch.ResumeCheckpoint.Get())
    {
        if (!AcquireCheckpointPause())
        {
            OutError = LOCTEXT("ResumePauseUnavailable", "Не удалось приостановить игру для восстановления вылазки.");
            return false;
        }
        const auto* Receipt = Session->GetVerifiedRescueReceipt(*GetWorld(), CampRunId);
        FTransform Spawn;
        if (!Route->RestoreRouteCheckpoint(*Saved, LootInit, *ExpeditionLoot, Receipt, Pawn, Spawn, OutError)
            || !RestoreCombatCheckpointHeld(*Saved, Spawn, OutError))
        {
            return false;
        }
        bCheckpointObjectiveCommitted = Saved->Objective.bCompleted;
        Route->ActivateNavigationCues();
        CheckpointNavDeadline = FPlatformTime::Seconds() + 8.0;
        CheckpointNavTicker = FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateUObject(this, &ThisClass::PollRestoredCheckpointReadiness), 0.1f);
        return true;
    }

    // The local travel claim is consumed once. Input remains closed until the initial bank verifies.
    if (!Session->CommitLaunch(*GetWorld(), CampRunId, OutError)) { return false; }
    Route->ActivateNavigationCues();
    PendingCheckpointTrigger = ETrigger::InitialLaunch;
    if (!TryPublishCheckpoint(OutError))
    {
        if (!bLiveCheckpoints) { return true; }
        if (!AcquireCheckpointPause() || !RefreshCheckpointPause(OutError)) { return false; }
    }
    return true;
}

bool AGirlSaviorCombatEncounter::QueueCheckpointRescueActivation(AGirlSaviorCharacter& Pawn)
{
    if (!bLiveCheckpoints || PendingCheckpointTrigger || QueuedCheckpointPortalPawn.IsValid()
        || RunState != EGirlSaviorRunState::Active || Hero.Get() != &Pawn || GetWorld()->IsPaused())
    {
        return false;
    }
    QueuedCheckpointPortalPawn = &Pawn;
    return true;
}

bool AGirlSaviorCombatEncounter::TryCommitFloorTrialReward(AGirlSaviorCharacter& Pawn,
    AGirlSaviorLootCache& Cache, FText& OutError)
{
    auto* Route = GetBoundExpeditionRoute();
    if (!bLiveCheckpoints || bCheckpointCombatHeld || !Route || Hero.Get() != &Pawn
        || RunState != EGirlSaviorRunState::Active || PendingCheckpointTrigger
        || PendingCheckpointCandidate || GetWorld()->IsPaused())
    {
        OutError = LOCTEXT("FloorTrialCheckpointUnavailable", "Не удалось подготовить контрольную точку.");
        return false;
    }

    FGirlSaviorRunLootSnapshot StagedLoot;
    if (!Route->TryStageFloorTrialReward(Pawn, Cache, StagedLoot, OutError))
    {
        return false;
    }
    Route->PendingSideCheckpointRoom = Cache.RequiredRoomId;
    PendingCheckpointTrigger = ETrigger::SideChallengeUpdated;
    if (!TryPublishCheckpoint(OutError, &StagedLoot))
    {
        PresentCheckpointWriteFailure(OutError);
        return false;
    }
    return true;
}

bool AGirlSaviorCombatEncounter::QueueCheckpointResourceGatheringClaim(AGirlSaviorCharacter& Pawn, AGirlSaviorLootCache& Cache)
{
    if (!bLiveCheckpoints || PendingCheckpointTrigger || QueuedResourceGatheringClaim || QueuedPersonalRequestPickup.IsValid() || bCheckpointObjectiveCommitted
        || ResultRunType != EGirlSaviorExpeditionResultRunType::ResourceGathering || !CampRunId.IsValid()
        || RunState != EGirlSaviorRunState::Active || Hero.Get() != &Pawn || GetWorld()->IsPaused())
    {
        return false;
    }

    QueuedResourceGatheringClaim = FQueuedResourceGatheringClaim{&Pawn, &Cache, CampRunId};
    return true;
}

bool AGirlSaviorCombatEncounter::QueueCheckpointPersonalRequestItem(AGirlSaviorCharacter& Pawn)
{
    const auto* Route = GetBoundExpeditionRoute();
    if (!bLiveCheckpoints || PendingCheckpointTrigger || QueuedPersonalRequestPickup.IsValid()
        || QueuedResourceGatheringClaim || ResultRunType != EGirlSaviorExpeditionResultRunType::ResourceGathering
        || Hero.Get() != &Pawn || RunState != EGirlSaviorRunState::Active || GetWorld()->IsPaused()
        || !Route || !Route->CanCollectPersonalRequestItem(Pawn))
    {
        return false;
    }
    QueuedPersonalRequestPickup = &Pawn;
    return true;
}

bool AGirlSaviorCombatEncounter::QueueCheckpointReconnaissanceLandmark(AGirlSaviorCharacter& Pawn,
    AGirlSaviorExpeditionInteractionPoint& Point)
{
    const auto* Route = GetBoundExpeditionRoute();
    if (!bLiveCheckpoints || PendingCheckpointTrigger || QueuedReconnaissanceLandmark || bCheckpointObjectiveCommitted
        || ResultRunType != EGirlSaviorExpeditionResultRunType::Reconnaissance || !Route
        || !Route->CanStageReconnaissanceLandmark(Pawn, Point, CampRunId))
    {
        return false;
    }

    QueuedReconnaissanceLandmark = FQueuedReconnaissanceLandmark{&Pawn, &Point, CampRunId};
    return true;
}

void AGirlSaviorCombatEncounter::AtCheckpointUpdateEnd(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld() || World->bIsTearingDown || World->IsPaused() || PendingCheckpointTrigger || bCheckpointCombatHeld || !bLiveCheckpoints)
    {
        return;
    }
    auto* Route = GetBoundExpeditionRoute();
    auto* Pawn = Hero.Get();
    if (!Route || !Pawn || RunState != EGirlSaviorRunState::Active || !Pawn->GetDamageReceiver()->IsAlive())
    {
        QueuedCheckpointPortalPawn.Reset();
        QueuedResourceGatheringClaim.Reset();
        QueuedReconnaissanceLandmark.Reset();
        QueuedPersonalRequestPickup.Reset();
        return;
    }
    FGirlSaviorRunLootSnapshot StagedObjectiveLoot;
    bool bHasStagedObjectiveLoot = false;
    bool bFirstLandmarkReady = false;
    if (const auto* Activation = QueuedReconnaissanceLandmark.GetPtrOrNull())
    {
        const auto* Point = Activation->Point.Get();
        if (Activation->Pawn.Get() == Pawn && Point && !bCheckpointObjectiveCommitted
            && Route->CanStageReconnaissanceLandmark(*Pawn, *Point, Activation->RunId))
        {
            bFirstLandmarkReady = Route->DescribeObjective().CurrentCount == 0;
            if (!bFirstLandmarkReady)
            {
                FText Error;
                if (!ExpeditionLoot->TryStageReconnaissanceMap(StagedObjectiveLoot, Error))
                {
                    EnterCampRecovery(Pawn->GetController(), Error);
                    return;
                }
                bHasStagedObjectiveLoot = true;
            }
        }
    }
    QueuedReconnaissanceLandmark.Reset();
    if (const auto* Claim = QueuedResourceGatheringClaim.GetPtrOrNull())
    {
        const auto* Cache = Claim->Cache.Get();
        FText ClaimError;
        bHasStagedObjectiveLoot = Claim->Pawn.Get() == Pawn && Cache && !bCheckpointObjectiveCommitted
            && Route->TryStageResourceGatheringCompletion(*Pawn, *Cache, Claim->RunId, StagedObjectiveLoot, ClaimError);
    }
    QueuedResourceGatheringClaim.Reset();
    const bool bPersonalRequestReady = QueuedPersonalRequestPickup.Get() == Pawn
        && Route->CanCollectPersonalRequestItem(*Pawn);
    QueuedPersonalRequestPickup.Reset();
    if (bPersonalRequestReady)
    {
        if (!ExpeditionLoot->TryStagePersonalRequestItem(StagedObjectiveLoot))
        {
            EnterCampRecovery(Pawn->GetController(), LOCTEXT("RequestPickupUnavailable", "Не удалось получить медное кольцо."));
            return;
        }
        FText Error;
        PendingCheckpointTrigger = ETrigger::PersonalRequestItemCollected;
        if (!TryPublishCheckpoint(Error, &StagedObjectiveLoot)) { PresentCheckpointWriteFailure(Error); }
        return;
    }
    const auto RescuePhase = Route->GetRescuePhase();
    const bool bCharging = RescuePhase == EGirlSaviorRescuePhase::Charging || RescuePhase == EGirlSaviorRescuePhase::AwaitingCommit;
    const bool bObjectiveReady = !bCheckpointObjectiveCommitted
        && (bHasStagedObjectiveLoot || Route->IsObjectiveComplete() || Route->IsRescueCommitReady(*Pawn));
    const bool bPortalReady = QueuedCheckpointPortalPawn.Get() == Pawn && Route->CanStageCheckpointRescueActivation(*Pawn);
    QueuedCheckpointPortalPawn.Reset();
    FGirlSaviorExpeditionCheckpointMarker Arrival;
    if (bFirstLandmarkReady) { PendingCheckpointTrigger = ETrigger::ReconnaissanceLandmarkActivated; }
    else
    {
        PendingCheckpointTrigger = GirlSavior::ExpeditionCheckpoint::SelectUpdateCheckpoint(true, bObjectiveReady,
            bPortalReady, !bCharging && Route->GetPendingCheckpointEntry(Arrival));
    }
    if (!PendingCheckpointTrigger && !bCharging && !Route->PendingSideCheckpointRoom.IsNone())
    {
        PendingCheckpointTrigger = ETrigger::SideChallengeUpdated;
    }
    if (PendingCheckpointTrigger)
    {
        FText Error;
        if (!TryPublishCheckpoint(Error, bHasStagedObjectiveLoot ? &StagedObjectiveLoot : nullptr)) { PresentCheckpointWriteFailure(Error); }
    }
    if (bPassageEncounter && !PendingCheckpointTrigger && !World->IsPaused())
    {
        TryResolvePendingExtraction(*Pawn);
    }
}

bool AGirlSaviorCombatEncounter::ShouldDeferUpgradeForCheckpoint() const
{
    if (!bLiveCheckpoints) { return false; }
    const auto* Route = GetBoundExpeditionRoute();
    const auto* Pawn = Hero.Get();
    FGirlSaviorExpeditionCheckpointMarker Arrival;
    return PendingCheckpointTrigger.IsSet() || (Route && Pawn
        && ((!bCheckpointObjectiveCommitted && (Route->IsObjectiveComplete() || Route->IsRescueCommitReady(*Pawn)))
            || QueuedCheckpointPortalPawn.IsValid()
            || QueuedResourceGatheringClaim.IsSet()
            || QueuedReconnaissanceLandmark.IsSet()
            || QueuedPersonalRequestPickup.IsValid()
            || (Route->GetRescuePhase() != EGirlSaviorRescuePhase::Charging
                && Route->GetRescuePhase() != EGirlSaviorRescuePhase::AwaitingCommit
                && Route->GetPendingCheckpointEntry(Arrival))));
}

bool AGirlSaviorCombatEncounter::TryPublishCheckpoint(FText& OutError, const FGirlSaviorRunLootSnapshot* StagedObjectiveLoot)
{
#if UE_BUILD_DEVELOPMENT
    static const bool bMeasureCheckpoint = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorMeasureCheckpoint"));
    const double PublishStartSeconds = bMeasureCheckpoint ? FPlatformTime::Seconds() : 0.0;
#endif
    auto* Route = GetBoundExpeditionRoute();
    auto* Session = GetExpeditionSession();
    if (!Route || !Session || !PendingCheckpointTrigger || !Hero.IsValid())
    {
        OutError = LOCTEXT("WriteUnavailable", "Не удалось подготовить контрольную точку.");
        return false;
    }
    const ETrigger Trigger = PendingCheckpointTrigger.GetValue();
    const bool bCommitsGathering = Trigger == ETrigger::ObjectiveCompleted
        && ResultRunType == EGirlSaviorExpeditionResultRunType::ResourceGathering;
    const bool bCommitsReconnaissance = ResultRunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
        && (Trigger == ETrigger::ReconnaissanceLandmarkActivated || Trigger == ETrigger::ObjectiveCompleted);
    const bool bCommitsRescue = Trigger == ETrigger::ObjectiveCompleted
        && Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingCommit;
    FGirlSaviorRescueObjectiveReceipt ProposedReceipt;
    const FGirlSaviorRescueObjectiveReceipt* Receipt = Session->GetVerifiedRescueReceipt(*GetWorld(), CampRunId);
    if (bCommitsRescue)
    {
        const auto* Admitted = Session->GetAdmittedLaunch(*GetWorld(), CampRunId);
        if (!Admitted)
        {
            OutError = LOCTEXT("RescueSessionUnavailable", "Сеанс спасения больше недоступен.");
            return false;
        }
        ProposedReceipt.RunId = CampRunId;
        ProposedReceipt.MissionId = Admitted->MissionId;
        ProposedReceipt.HeroineId = Route->GetRescueHeroineId();
        ProposedReceipt.Awards = Admitted->MissionSpec.RescueObjectiveAwards;
        Receipt = &ProposedReceipt;
    }
    if (!PendingCheckpointCandidate)
    {
#if UE_BUILD_DEVELOPMENT
        const double CaptureStartSeconds = bMeasureCheckpoint ? FPlatformTime::Seconds() : 0.0;
#endif
        auto Candidate = MakeShared<FGirlSaviorExpeditionCheckpoint>();
        if (!StageRouteCheckpoint(Trigger, Receipt, *Candidate, OutError, StagedObjectiveLoot)
            || !StageCombatCheckpoint(*Candidate, OutError))
        {
            EnterCampRecovery(Hero->GetController(), OutError);
            return false;
        }
#if UE_BUILD_DEVELOPMENT
        if (bMeasureCheckpoint)
        {
            UE_LOG(LogGirlSaviorCheckpoint, Display, TEXT("CheckpointTiming run=%s trigger=%d captureMs=%.3f enemies=%d projectiles=%d"),
                *CampRunId.ToString(), int32(Trigger), (FPlatformTime::Seconds() - CaptureStartSeconds) * 1000.0,
                Candidate->Combat.Enemies.Num(), Candidate->Combat.Projectiles.Num());
        }
#endif
        PendingCheckpointCandidate = MoveTemp(Candidate);
    }

    FGirlSaviorRescueObjectiveReceipt VerifiedRescue;
    const ECommit Result = bCommitsRescue
        ? Session->TryCommitHeroineRescue(*GetWorld(), CampRunId, Route->GetRescueHeroineId(),
            *PendingCheckpointCandidate, VerifiedRescue, OutError)
        : Session->TryCommitCheckpoint(*GetWorld(), *PendingCheckpointCandidate, OutError);
    if (Result != ECommit::Applied && Result != ECommit::AlreadyApplied)
    {
        UE_LOG(LogGirlSaviorCheckpoint, Warning, TEXT("Checkpoint write failed Run=%s Trigger=%d Result=%d: %s"),
            *CampRunId.ToString(), int32(Trigger), int32(Result), *OutError.ToString());
        if (Result != ECommit::FailedUnchanged && Result != ECommit::Uncertain)
        {
            EnterCampRecovery(Hero->GetController(), OutError);
        }
        return false;
    }
    const auto Published = MoveTemp(PendingCheckpointCandidate);
    PendingCheckpointTrigger.Reset();
    Route->MarkRouteCheckpointCommitted(*Published);
    Route->PendingSideCheckpointRoom = NAME_None;
    bCheckpointObjectiveCommitted |= Published->Objective.bCompleted;
#if UE_BUILD_DEVELOPMENT
    if (bMeasureCheckpoint)
    {
        UE_LOG(LogGirlSaviorCheckpoint, Display, TEXT("CheckpointTiming run=%s trigger=%d captureToPublishMs=%.3f"),
            *CampRunId.ToString(), int32(Trigger), (FPlatformTime::Seconds() - PublishStartSeconds) * 1000.0);
    }
#endif
    if (Trigger == ETrigger::SideChallengeUpdated && !Route->TryApplyVerifiedFloorTrialReward(*Published))
    {
        OutError = LOCTEXT("FloorTrialProjectionUnavailable", "Не удалось восстановить награду за испытание.");
        EnterCampRecovery(Hero->GetController(), OutError);
        return false;
    }
    if (bCommitsRescue && !ApplyVerifiedRescueReceipt(VerifiedRescue, OutError))
    {
        EnterCampRecovery(Hero->GetController(), OutError);
        return false;
    }
    if (bCommitsRescue) { PublishDeferredRescueAward(); }
    if (bCommitsGathering)
    {
        if (!Route->TryApplyVerifiedResourceGatheringCompletion(Published->MakeLiveLootSnapshot()))
        {
            OutError = LOCTEXT("GatheringProjectionUnavailable", "Не удалось восстановить подтверждённую награду за сбор ресурсов.");
            EnterCampRecovery(Hero->GetController(), OutError);
            return false;
        }
        TryAwardCompletedObjectiveExperience();
        ExpeditionLoot->PublishVerifiedResourceGatheringAwards();
    }
    if (bCommitsReconnaissance)
    {
        if (!Route->TryApplyVerifiedReconnaissanceLandmark(*Published))
        {
            OutError = LOCTEXT("ReconnaissanceProjectionUnavailable", "Не удалось восстановить подтверждённое состояние разведки.");
            EnterCampRecovery(Hero->GetController(), OutError);
            return false;
        }
        if (Published->Objective.bCompleted)
        {
            TryAwardCompletedObjectiveExperience();
            ExpeditionLoot->PublishVerifiedReconnaissanceMap();
        }
    }
    if (Trigger == ETrigger::PersonalRequestItemCollected)
    {
        if (!ExpeditionLoot->TryApplyVerifiedPersonalRequestItem(Published->MakeLiveLootSnapshot()))
        {
            OutError = LOCTEXT("RequestPickupProjectionUnavailable", "Не удалось восстановить медное кольцо из контрольной точки.");
            EnterCampRecovery(Hero->GetController(), OutError);
            return false;
        }
        Route->RefreshLootPresentation();
    }
    if (Trigger == ETrigger::BeforeRescueActivation && !Route->BeginVerifiedRescueActivation(*Hero.Get()))
    {
        OutError = LOCTEXT("PortalActivationUnavailable", "Не удалось запустить сохранённый портал.");
        EnterCampRecovery(Hero->GetController(), OutError);
        return false;
    }
    UE_LOG(LogGirlSaviorCheckpoint, Display, TEXT("Checkpoint verified Run=%s Trigger=%d Marker=%s"),
        *CampRunId.ToString(), int32(Trigger), *Published->Marker.MarkerId.ToString());
    if (Trigger == ETrigger::InitialLaunch && !bOwnsCheckpointPause)
    {
        if (auto* Controller = Cast<AGirlSaviorPlayerController>(Hero->GetController()))
        {
            Controller->FlushPressedKeys();
            Controller->SetGameplayInputAvailable(true);
        }
    }
    return true;
}

void AGirlSaviorCombatEncounter::PresentCheckpointWriteFailure(const FText& Error)
{
    if (!bLiveCheckpoints) { return; }
    if ((!bOwnsCheckpointPause && !AcquireCheckpointPause()) || !RefreshCheckpointPause(Error))
    {
        EnterCampRecovery(Hero.IsValid() ? Hero->GetController() : nullptr, Error);
    }
}

bool AGirlSaviorCombatEncounter::WantsCheckpointPauseInput() const
{
    return bLiveCheckpoints && (RunState == EGirlSaviorRunState::Waiting || RunState == EGirlSaviorRunState::Active);
}

bool AGirlSaviorCombatEncounter::TryOpenCheckpointPause()
{
    if (!WantsCheckpointPauseInput() || bOwnsCheckpointPause || GetWorld()->IsPaused() || HasMandatoryExpeditionUpgradeChoice())
    {
        return false;
    }
    if (!AcquireCheckpointPause()) { return false; }
    if (RefreshCheckpointPause()) { return true; }
    ReleaseCheckpointPause(true);
    return false;
}

bool AGirlSaviorCombatEncounter::AcquireCheckpointPause()
{
    auto* Controller = Hero.IsValid() ? Cast<AGirlSaviorPlayerController>(Hero->GetController()) : nullptr;
    if (!Controller || !Controller->IsLocalController() || bOwnsCheckpointPause || GetWorld()->IsPaused()) { return false; }
    CheckpointPauseController = Controller;
    const bool bWasInputAvailable = Controller->GetGameplayInputAvailable();
    Controller->SetCheckpointDashProtectedFromInputReset(true);
    Controller->SetGameplayInputAvailable(false);
    Controller->FlushPressedKeys();
    bOwnsCheckpointPause = true;
    if (Controller->SetPause(true, FCanUnpause::CreateUObject(this, &ThisClass::CanReleaseCheckpointPause))) { return true; }
    bOwnsCheckpointPause = false;
    CheckpointPauseController.Reset();
    Controller->SetCheckpointDashProtectedFromInputReset(false);
    Controller->SetGameplayInputAvailable(bWasInputAvailable);
    return false;
}

bool AGirlSaviorCombatEncounter::ReleaseCheckpointPause(bool bRestoreInput)
{
    auto* Controller = CheckpointPauseController.Get();
    if (!bOwnsCheckpointPause || !Controller) { return false; }
    bOwnsCheckpointPause = false;
    if (GetWorld()->IsPaused() && !Controller->SetPause(false))
    {
        bOwnsCheckpointPause = true;
        return false;
    }
    CheckpointPauseController.Reset();
    if (auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller->GetHUD())) { HUD->HideCheckpointPause(); }
    Controller->FlushPressedKeys();
    if (!bPreserveCheckpointDashForUpgrade) { Controller->SetCheckpointDashProtectedFromInputReset(false); }
    if (bRestoreInput)
    {
        Controller->RestoreGameplayInputMode();
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        Controller->SetGameplayInputAvailable(true);
    }
    return true;
}

bool AGirlSaviorCombatEncounter::RefreshCheckpointPause(const FText& Error)
{
    auto* Controller = CheckpointPauseController.Get();
    auto* HUD = Controller ? Cast<AGirlSaviorCombatHUD>(Controller->GetHUD()) : nullptr;
    if (!HUD) { return false; }
    const auto* Session = GetExpeditionSession();
    const auto* Saved = Session ? Session->GetVerifiedCheckpoint(*GetWorld()) : nullptr;
    const FText Marker = Saved ? GirlSavior::CampUI::GetCheckpointLabel(*Saved)
        : LOCTEXT("NoSavedMarker", "Первая контрольная точка ещё не записана");
    const FText Message = !Error.IsEmpty() ? Error : (PendingCheckpointTrigger
        ? LOCTEXT("CheckpointWriteFailed", "Не удалось записать контрольную точку. Повторите запись.") : FText::GetEmpty());
    return HUD->ShowCheckpointPause(Marker, Message, PendingCheckpointTrigger.IsSet() || PendingEarlyPassageDeposit.IsValid());
}

bool AGirlSaviorCombatEncounter::PollRestoredCheckpointReadiness(float DeltaSeconds)
{
    auto* Session = GetExpeditionSession();
    auto* World = GetWorld();
    if (!bLiveCheckpoints || !bOwnsCheckpointPause || !World || World->bIsTearingDown) { return false; }
    const bool bNavigationBusy = bWavesEnabled && UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(World);
    if (bNavigationBusy && FPlatformTime::Seconds() < CheckpointNavDeadline) { return true; }
    CheckpointNavTicker.Reset();
    FText Error;
    // The shared world already claimed the visit before navigation finished.
    if (bNavigationBusy || !Session || (bPassageEncounter ? !Session->IsExpeditionActive(*World, CampRunId)
        : !Session->CommitLaunch(*World, CampRunId, Error)))
    {
        EnterCampRecovery(CheckpointPauseController.Get(), Error.IsEmpty()
            ? LOCTEXT("ResumeNavigationUnavailable", "Не удалось подготовить проходы для продолжения.") : Error);
        return false;
    }
    bCheckpointNavReady = true;
    if (bPassageEncounter && HasMandatoryExpeditionUpgradeChoice())
    {
        ContinueCheckpointPause();
        return false;
    }
    if (!RefreshCheckpointPause())
    {
        EnterCampRecovery(CheckpointPauseController.Get(), LOCTEXT("ResumeHUDUnavailable", "Не удалось открыть паузу вылазки."));
        return false;
    }
    UE_LOG(LogGirlSaviorCheckpoint, Display, TEXT("Checkpoint restored and paused Run=%s"), *CampRunId.ToString());
    return false;
}

void AGirlSaviorCombatEncounter::ContinueCheckpointPause()
{
    if (!bOwnsCheckpointPause || PendingCheckpointTrigger || PendingEarlyPassageDeposit || bCheckpointLeaving
        || (bCheckpointCombatRestored && !bCheckpointNavReady))
    {
        return;
    }
    const auto* Controller = CheckpointPauseController.Get();
    if (!Controller || Controller->GetPawn() != Hero.Get())
    {
        EnterCampRecovery(CheckpointPauseController.Get(), LOCTEXT("ResumePawnUnavailable", "Не удалось восстановить управление героем."));
        return;
    }
    const bool bReleaseRestore = bCheckpointCombatRestored;
    bPreserveCheckpointDashForUpgrade = bReleaseRestore && HasMandatoryExpeditionUpgradeChoice();
    if (!ReleaseCheckpointPause(true))
    {
        bPreserveCheckpointDashForUpgrade = false;
        RefreshCheckpointPause(LOCTEXT("ContinuePauseUnavailable", "Не удалось снять паузу вылазки."));
        return;
    }
    FText Error;
    if (bReleaseRestore && !ReleaseRestoredCombatCheckpoint(Error))
    {
        EnterCampRecovery(Hero.IsValid() ? Hero->GetController() : nullptr, Error);
    }
}

void AGirlSaviorCombatEncounter::RetryCheckpointPause()
{
    if (bOwnsCheckpointPause && PendingEarlyPassageDeposit)
    {
        TryPublishEarlyPassageDeposit();
        return;
    }
    if (!bOwnsCheckpointPause || !PendingCheckpointTrigger || bCheckpointLeaving) { return; }
    FText Error;
    if (TryPublishCheckpoint(Error)) { ContinueCheckpointPause(); }
    else if (bLiveCheckpoints) { RefreshCheckpointPause(Error); }
}

void AGirlSaviorCombatEncounter::ExitCheckpointToCamp()
{
    if (bPassageEncounter || !bOwnsCheckpointPause || bCheckpointLeaving) { return; }
    if (PendingCheckpointTrigger)
    {
        RefreshCheckpointPause(LOCTEXT("FinishWriteFirst", "Перед выходом завершите запись контрольной точки."));
        return;
    }
    auto* Session = GetExpeditionSession();
    FText Error;
    if (!Session || !Session->RequestLeaveToCamp(*GetWorld(), Error))
    {
        RefreshCheckpointPause(Error.IsEmpty() ? LOCTEXT("LeaveUnavailable", "Не удалось вернуться в лагерь.") : Error);
        return;
    }
    bCheckpointLeaving = true;
}

void AGirlSaviorCombatEncounter::LeaveCheckpointSession(bool bQuitGame)
{
    if (!bOwnsCheckpointPause || bCheckpointLeaving) return;
    auto* Session = GetExpeditionSession();
    FText Error;
    if (PendingEarlyPassageDeposit || PendingCheckpointTrigger || !Session || !Session->VerifyCheckpointBeforeLeaving(*GetWorld(), Error))
    {
        RefreshCheckpointPause(Error.IsEmpty() ? LOCTEXT("FinishWriteFirst","Перед выходом завершите запись контрольной точки.") : Error);
        return;
    }
    if (bQuitGame)
    {
        UKismetSystemLibrary::QuitGame(this, CheckpointPauseController.Get(), EQuitPreference::Quit, false);
        return;
    }
    const FText TravelError = LOCTEXT("MainUnavailable", "Не удалось открыть главное меню.");
    if (GirlSavior::MainMenu::Open(*GetWorld(), FSimpleDelegate::CreateWeakLambda(this, [this, TravelError]
        { HandleCheckpointTravelFailure(*GetWorld(), TravelError); })))
    {
        bCheckpointLeaving = true;
    }
    else
    {
        RefreshCheckpointPause(TravelError);
    }
}

void AGirlSaviorCombatEncounter::HandleCheckpointTravelFailure(UWorld& World, const FText& Error)
{
    if (&World == GetWorld() && bOwnsCheckpointPause && bCheckpointLeaving)
    {
        bCheckpointLeaving = false;
        RefreshCheckpointPause(Error);
    }
}

void AGirlSaviorCombatEncounter::ClearCheckpointRuntime()
{
    bLiveCheckpoints = false;
    if (CheckpointNavTicker.IsValid()) { FTSTicker::GetCoreTicker().RemoveTicker(CheckpointNavTicker); CheckpointNavTicker.Reset(); }
    if (CheckpointUpdateHandle.IsValid()) { FWorldDelegates::OnWorldTickEnd.Remove(CheckpointUpdateHandle); CheckpointUpdateHandle.Reset(); }
    if (CheckpointTravelFailureHandle.IsValid())
    {
        if (auto* Session = GetExpeditionSession()) { Session->OnTravelRequestFailed.Remove(CheckpointTravelFailureHandle); }
        CheckpointTravelFailureHandle.Reset();
    }
    bPreserveCheckpointDashForUpgrade = false;
    if (bOwnsCheckpointPause) { ReleaseCheckpointPause(false); }
    if (auto* Controller = Hero.IsValid() ? Cast<AGirlSaviorPlayerController>(Hero->GetController()) : nullptr)
    {
        Controller->SetCheckpointDashProtectedFromInputReset(false);
    }
    PendingCheckpointTrigger.Reset();
    PendingCheckpointCandidate.Reset();
    PendingEarlyPassageDeposit.Reset();
    QueuedCheckpointPortalPawn.Reset();
    QueuedResourceGatheringClaim.Reset();
    QueuedReconnaissanceLandmark.Reset();
    QueuedPersonalRequestPickup.Reset();
}

#undef LOCTEXT_NAMESPACE
