#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorTorchSettings.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatTarget.h"
#include "Expeditions/Loot/GirlSaviorExpeditionBagProjection.h"
#include "Encounters/GirlSaviorWaveSpatial.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyAIController.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Expeditions/Passages/GirlSaviorEntranceRoster.h"
#include "Save/GirlSaviorVisitRoute.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Support/GirlSaviorSupportRun.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCombatEncounter"
DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorEncounter, Log, All);

namespace
{
void ConfigureTrigger(UBoxComponent& Volume)
{
    Volume.SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Volume.SetCollisionResponseToAllChannels(ECR_Ignore);
    Volume.SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Volume.SetGenerateOverlapEvents(true);
    Volume.SetCanEverAffectNavigation(false);
}

bool ContainsWholePawn(const UBoxComponent& Volume, const UCapsuleComponent& Capsule)
{
    const FQuat BoxRotation = Volume.GetComponentQuat();
    const FVector LocalCenter = BoxRotation.UnrotateVector(Capsule.GetComponentLocation() - Volume.GetComponentLocation());
    const FVector LocalCapsuleAxis = BoxRotation.UnrotateVector(Capsule.GetUpVector()).GetAbs();
    const double Radius = Capsule.GetScaledCapsuleRadius();
    const double AxisHalfLength = Capsule.GetScaledCapsuleHalfHeight() - Radius;
    const FVector RequiredExtent = LocalCenter.GetAbs() + FVector(Radius) + LocalCapsuleAxis * AxisHalfLength;
    const FVector BoxExtent = Volume.GetScaledBoxExtent();
    return RequiredExtent.X <= BoxExtent.X && RequiredExtent.Y <= BoxExtent.Y && RequiredExtent.Z <= BoxExtent.Z;
}
}

// Poll authored volumes once per late frame so possession and overlapping triggers share one order.
AGirlSaviorCombatEncounter::AGirlSaviorCombatEncounter()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    FirstRoomVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("FirstRoomVolume"));
    FirstRoomVolume->SetupAttachment(GetRootComponent());
    ConfigureTrigger(*FirstRoomVolume);
    ExitVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("ExitVolume"));
    ExitVolume->SetupAttachment(GetRootComponent());
    ConfigureTrigger(*ExitVolume);
    ExpeditionLoot = CreateDefaultSubobject<UGirlSaviorExpeditionLootComponent>(TEXT("ExpeditionLoot"));
}

// A pending Camp launch is claimed before any combat or support is initialized.
bool AGirlSaviorCombatEncounter::InitializeRun(APawn& Pawn)
{
    auto* Session = GetExpeditionSession();
    const AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
    FGirlSaviorExpeditionLaunch Launch;
    FText Error;
    const auto Claim = Session && GameMode ? Session->ClaimLaunch(*GetWorld(), GameMode->OptionsString, Launch, Error)
        : EGirlSaviorExpeditionClaim::Standalone;
    // A direct start may briefly possess a different pawn before the combat hero arrives.
    if (Claim == EGirlSaviorExpeditionClaim::Standalone && !Pawn.IsA<AGirlSaviorCharacter>())
    {
        return false;
    }
    bInitializationAttempted = true;
    if (Claim == EGirlSaviorExpeditionClaim::Duplicate)
    {
        return false;
    }

    bCampOrigin = Claim != EGirlSaviorExpeditionClaim::Standalone;
    CampRunId = Claim == EGirlSaviorExpeditionClaim::Claimed ? Launch.RunId
        : (bCampOrigin ? Session->GetActiveRunId(*GetWorld()) : FGuid());
    if (Claim == EGirlSaviorExpeditionClaim::Rejected)
    {
        EnterCampRecovery(Pawn.GetController(), Error);
        return false;
    }

    if (Claim == EGirlSaviorExpeditionClaim::Standalone && ExpeditionRoute)
    {
        bRequiresCampLaunch = true;
        EnterCampRecovery(Pawn.GetController(), LOCTEXT("RequiresCampLaunch", "Запустите вылазку со Стола экспедиций."));
        return false;
    }
    if (bCampOrigin)
    {
        if (auto* Controller = Cast<AGirlSaviorPlayerController>(Pawn.GetController()))
        {
            Controller->SetGameplayInputAvailable(false);
            Controller->FlushPressedKeys();
        }
    }

    if (!ApplyLaunchWavePolicy(Launch))
    {
        EnterCampRecovery(Pawn.GetController(), LOCTEXT("WavePolicyBinding", "Настройки волн этой вылазки несовместимы с маршрутом."));
        return false;
    }

    if (Launch.IsGeneratedLayout())
    {
        LayoutMaterializer = MakeShared<FGirlSaviorExpeditionLayoutMaterializer>();
        GeneratedReadinessDeadlineSeconds = FPlatformTime::Seconds() + 10.0;
        if (!IsValid(ExpeditionRoute) || !ExpeditionRoute->SupportsGeneratedCatalog(Launch.AssemblyCatalog)
            || !LayoutMaterializer->Begin(*Launch.AssemblyRecord, *Launch.AssemblyCatalog, *this, *ExpeditionRoute, Error))
        {
            EnterCampRecovery(Pawn.GetController(), Error.IsEmpty()
                ? LOCTEXT("AssemblyShellBinding", "На карте не удалось подготовить сборку вылазки.") : Error);
            return false;
        }
        if (Launch.AssemblyReadinessTest == EGirlSaviorAssemblyReadinessTest::RemoveGeneratedGate && ExpeditionRoute->GeneratedObjectiveGate)
        {
            ExpeditionRoute->GeneratedObjectiveGate->Destroy();
        }
        PendingGeneratedLaunch = MoveTemp(Launch);
        return false;
    }

    return FinishRunInitialization(Pawn, MoveTemp(Launch));
}

void AGirlSaviorCombatEncounter::PollGeneratedAssembly()
{
    const auto* Session = GetExpeditionSession();
    auto* Controller = UGameplayStatics::GetPlayerController(this, 0);
    auto* Pawn = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
    if (!Session || !Session->IsGeneratedLayoutPending(*GetWorld(), CampRunId)
        || FPlatformTime::Seconds() >= GeneratedReadinessDeadlineSeconds)
    {
        UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Generated layout acknowledgement expired run=%s: %s"),
            *CampRunId.ToString(), *LastGeneratedWaitReason.ToString());
        EnterCampRecovery(Controller, LOCTEXT("AssemblyReadyTimeout", "Маршрут не успел подготовиться. Можно вернуться в лагерь."));
        return;
    }
    if (!Pawn)
    {
        return;
    }

    FText Error;
    if (PendingGeneratedLaunch.AssemblyReadinessTest == EGirlSaviorAssemblyReadinessTest::RemainPending)
    {
        LastGeneratedWaitReason = LOCTEXT("AssemblyTestPending", "Тест удерживает сборку в ожидании готовности.");
        return;
    }
    EGirlSaviorExpeditionLayoutReadiness Readiness;
    if (PendingGeneratedLaunch.AssemblyReadinessTest == EGirlSaviorAssemblyReadinessTest::Fail)
    {
        Error = LOCTEXT("AssemblyTestFailure", "Тест остановил проверку готовности маршрута.");
        Readiness = EGirlSaviorExpeditionLayoutReadiness::Failed;
    }
    else
    {
        Readiness = LayoutMaterializer->Poll(*Pawn, Error);
    }
    if (Readiness == EGirlSaviorExpeditionLayoutReadiness::Pending)
    {
        LastGeneratedWaitReason = Error;
        return;
    }
    if (Readiness == EGirlSaviorExpeditionLayoutReadiness::Failed)
    {
        UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Generated layout failed readiness run=%s: %s"),
            *CampRunId.ToString(), *Error.ToString());
        EnterCampRecovery(Controller, Error);
        return;
    }

    const auto Entry = LayoutMaterializer->GetEntryTransform();
    auto* ActiveSession = GetExpeditionSession();
    if (FPlatformTime::Seconds() >= GeneratedReadinessDeadlineSeconds || !ActiveSession
        || !ActiveSession->AcknowledgeGeneratedLayout(*GetWorld(), CampRunId, ExpeditionRoute, &Error)
        || !LayoutMaterializer->MovePlayerStartToEntry()
        || !Pawn->SetActorLocationAndRotation(Entry.GetLocation(), Entry.Rotator(), false, nullptr, ETeleportType::TeleportPhysics))
    {
        EnterCampRecovery(Controller, Error.IsEmpty() ? LOCTEXT("AssemblyEntryUnavailable", "Не удалось разместить героя у начала маршрута.") : Error);
        return;
    }
    Controller->SetControlRotation(Entry.Rotator());
    if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager))
    {
        Camera->RequestFollowSnap();
    }
    auto Launch = MoveTemp(PendingGeneratedLaunch);
    PendingGeneratedLaunch = {};
    bInitialized = FinishRunInitialization(*Pawn, MoveTemp(Launch));
}

void AGirlSaviorCombatEncounter::ConfigureForPassage()
{
    check(IsInGameThread());
    bPassageEncounter = true;
    bInitializationAttempted = true;
}

bool AGirlSaviorCombatEncounter::BeginPassageAssembly(const FGirlSaviorExpeditionLaunch& Launch,
    const FTransform& EntrySocket, FText& OutError)
{
    check(IsInGameThread());
    if (bInitialized) { return false; }
    ConfigureForPassage();
    auto* Session = GetExpeditionSession();
    const auto* Requested = Session ? Session->GetPassageLaunch(*GetWorld()) : nullptr;
    if (LayoutMaterializer || !Requested || Requested->RunId != Launch.RunId
        || !Launch.IsGeneratedLayout() || !IsValid(ExpeditionRoute)
        || !ExpeditionRoute->SupportsGeneratedCatalog(Launch.AssemblyCatalog) || !ApplyLaunchWavePolicy(Launch))
    {
        OutError = LOCTEXT("PassageAssemblyUnavailable", "Не удалось подготовить маршрут за дверью.");
        return false;
    }

    bCampOrigin = true;
    CampRunId = Launch.RunId;
    GeneratedReadinessDeadlineSeconds = FPlatformTime::Seconds() + 10.0;
    LayoutMaterializer = MakeShared<FGirlSaviorExpeditionLayoutMaterializer>();
    const auto* Transition = GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
    const FVector2D CampOrigin(Transition->GetCampOrigin());
    // During a re-entry only the gateway is visible until Camp and the galleries detach.
    const FBox2D Retained = Launch.ResumeCheckpoint ? FBox2D(ForceInit)
        : GirlSavior::Passage::OccupiedCamp(CampOrigin);
    LayoutMaterializer->SetPassageSocket(EntrySocket, Retained);
    if (!LayoutMaterializer->Begin(*Launch.AssemblyRecord, *Launch.AssemblyCatalog, *this, *ExpeditionRoute, OutError))
    {
        return false;
    }
    PendingGeneratedLaunch = Launch;
    if (Launch.AssemblyReadinessTest == EGirlSaviorAssemblyReadinessTest::RemoveGeneratedGate && ExpeditionRoute->GeneratedObjectiveGate)
    {
        ExpeditionRoute->GeneratedObjectiveGate->Destroy();
    }
    return true;
}

EGirlSaviorExpeditionLayoutReadiness AGirlSaviorCombatEncounter::PollPassageAssembly(const AGirlSaviorCharacter& Pawn, FText& OutError)
{
    using EReady = EGirlSaviorExpeditionLayoutReadiness;
    auto* Session = GetExpeditionSession();
    const auto* Launch = Session ? Session->GetPassageLaunch(*GetWorld()) : nullptr;
    if (!bPassageEncounter || !LayoutMaterializer || !Launch || Launch->RunId != CampRunId)
    {
        OutError = LOCTEXT("PassageAssemblyStale", "Подготовка этого маршрута больше недоступна.");
        return EReady::Failed;
    }
    if (bPassageLayoutReady)
    {
        return EReady::Ready;
    }
    // The human may spend any amount of time in the corridor. Only time the two registration phases.
    if (GeneratedReadinessDeadlineSeconds == 0.) GeneratedReadinessDeadlineSeconds = FPlatformTime::Seconds() + 10.;
    if (bPassageBindingAttempted || FPlatformTime::Seconds() >= GeneratedReadinessDeadlineSeconds
        || Launch->AssemblyReadinessTest == EGirlSaviorAssemblyReadinessTest::Fail)
    {
        OutError = LOCTEXT("PassageAssemblyTimeout", "Маршрут за дверью не успел подготовиться.");
        return EReady::Failed;
    }
    if (Launch->AssemblyReadinessTest == EGirlSaviorAssemblyReadinessTest::RemainPending)
    {
        return EReady::Pending;
    }
    const bool bBuilding = !LayoutMaterializer->HasStagedPassageGeometry();
    const EReady Readiness = LayoutMaterializer->Poll(Pawn, OutError);
    if (bBuilding && LayoutMaterializer->HasStagedPassageGeometry() && Launch->ResumeCheckpoint)
        GeneratedReadinessDeadlineSeconds = 0.;
    if (Readiness != EReady::Ready)
    {
        return Readiness;
    }

    FGirlSaviorRunLootInit LootInit;
    bPassageBindingAttempted = true;
    const bool bBoundRoute = PrepareRun(PendingGeneratedLaunch, LootInit, OutError)
        && FPlatformTime::Seconds() < GeneratedReadinessDeadlineSeconds
        && Session->AcknowledgeGeneratedLayout(*GetWorld(), CampRunId, ExpeditionRoute, &OutError);
    const auto* Admitted = bBoundRoute ? Session->GetAdmittedLaunch(*GetWorld(), CampRunId) : nullptr;
    if (!Admitted || !ExpeditionRoute->InitializeCheckpointBindings(*Admitted, GetPassageEntryTransform(), OutError)
        || FPlatformTime::Seconds() >= GeneratedReadinessDeadlineSeconds)
    {
        if (OutError.IsEmpty()) { OutError = LOCTEXT("PassageBindingUnavailable", "Не удалось связать объекты маршрута."); }
        return EReady::Failed;
    }
    if (Admitted->ResumeCheckpoint) { PassageResumeLootInit = MakeShared<FGirlSaviorRunLootInit>(MoveTemp(LootInit)); }
    bPassageLayoutReady = true;
    return EReady::Ready;
}

bool AGirlSaviorCombatEncounter::HasStagedPassageGeometry() const
{
    return LayoutMaterializer.IsValid() && LayoutMaterializer->HasStagedPassageGeometry();
}

FTransform AGirlSaviorCombatEncounter::GetPassageEntryTransform() const
{
    return LayoutMaterializer ? LayoutMaterializer->GetEntryTransform() : FTransform::Identity;
}

EGirlSaviorCampaignCommitResult AGirlSaviorCombatEncounter::TryActivatePassage(AGirlSaviorCharacter& Pawn, FText& OutError)
{
    using EResult = EGirlSaviorCampaignCommitResult;
    auto* Session = GetExpeditionSession();
    const auto* Launch = Session ? Session->GetPassageLaunch(*GetWorld()) : nullptr;
    if (IsPassageGameplayReleased() && Hero.Get() == &Pawn)
    {
        return EResult::AlreadyApplied;
    }
    const bool bResuming = Launch && Launch->ResumeCheckpoint.IsValid();
    const bool bContinue = bResuming && Session->IsContinuingVisit();
    if (!bPassageLayoutReady || !Launch || Launch->RunId != CampRunId || !IsValid(ExpeditionRoute)
        || Pawn.GetWorld() != GetWorld() || !Pawn.IsLocallyControlled() || !IsValid(SafeArea)
        || !IsValid(SafeArea->SafeVolume)
        || (!bResuming && !ContainsWholePawn(*SafeArea->SafeVolume, *Pawn.GetCapsuleComponent())))
    {
        OutError = LOCTEXT("PassageActivationUnavailable", "Эта вылазка больше недоступна.");
        return bPassageCommitUncertain ? EResult::Uncertain : EResult::Rejected;
    }

    if (!bPassageActivationStarted)
    {
        bPassageActivationStarted = true;
        if (!InitializeCombat(Pawn, true) || !ValidateInitialExpeditionUpgradeBuild(OutError))
        {
            if (OutError.IsEmpty()) { OutError = LOCTEXT("PassageCombatUnavailable", "Не удалось подготовить героя к вылазке."); }
            return EResult::Rejected;
        }
        if (bResuming)
        {
            const auto& Saved = *Launch->ResumeCheckpoint;
            FGirlSaviorExpeditionCheckpoint WorldCombat = Saved;
            FTransform Spawn;
            const auto* Rescue = Session->GetVerifiedRescueReceipt(*GetWorld(), CampRunId);
            if ((bContinue && !AcquireCheckpointPause()) || !PassageResumeLootInit
                || !GirlSavior::Visits::TransformCheckpointFrame(WorldCombat, ExpeditionRoute->PassageRoot, false)
                || !ExpeditionRoute->RestoreRouteCheckpoint(Saved, *PassageResumeLootInit, *ExpeditionLoot, Rescue, Pawn, Spawn, OutError)
                || !RestoreCombatCheckpointHeld(WorldCombat, Spawn, OutError, !bContinue))
            {
                return EResult::Rejected;
            }
            PendingCheckpointCandidate = Launch->ResumeCheckpoint;
        }
        else
        {
            const auto* Campaign = GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
            const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
            if (!State) return EResult::Rejected;
            auto* Vitals = Pawn.GetDamageReceiver();
            const double CarriedHealth = State->Visits.CurrentHealth > 0. ? State->Visits.CurrentHealth
                : Vitals->GetMaxHealth() * State->HeroHealthFraction;
            if (!Vitals->TryRestoreExpeditionHealth(FMath::Min(CarriedHealth, Vitals->GetHealth())))
                return EResult::Rejected;
            if (SupportRun && !SupportRun->Attach(Pawn, OutError))
            {
                return EResult::Rejected;
            }
            if (SupportRun) { SupportRun->SetSuspended(true); }

            auto Candidate = MakeShared<FGirlSaviorExpeditionCheckpoint>();
            {
                TGuardValue<bool> AllowHeldCapture(bCheckpointCombatHeld, false);
                if (!StageRouteCheckpoint(EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch, nullptr, *Candidate, OutError)
                    || !StageCombatCheckpoint(*Candidate, OutError))
                {
                    return EResult::Rejected;
                }
            }
            PendingCheckpointCandidate = MoveTemp(Candidate);
        }
    }
    if (!PendingCheckpointCandidate || Hero.Get() != &Pawn)
    {
        OutError = LOCTEXT("PassageCheckpointUnavailable", "Не удалось подготовить контрольную точку вылазки.");
        return bPassageCommitUncertain ? EResult::Uncertain : EResult::Rejected;
    }

    const EResult Result = bContinue ? EResult::AlreadyApplied
        : bResuming ? Session->TryCommitPassageResume(*GetWorld(), OutError)
        : Session->TryCommitCheckpoint(*GetWorld(), *PendingCheckpointCandidate, OutError);
    bPassageCommitUncertain = Result == EResult::Uncertain;
    if (Result != EResult::Applied && Result != EResult::AlreadyApplied)
    {
        return Result;
    }
    if (!Session->CommitLaunch(*GetWorld(), CampRunId, OutError))
    {
        bPassageCommitUncertain = true;
        return EResult::Uncertain;
    }

    ExpeditionRoute->MarkRouteCheckpointCommitted(*PendingCheckpointCandidate);
    bCheckpointObjectiveCommitted = PendingCheckpointCandidate->Objective.bCompleted;
    PassageResumeLootInit.Reset();
    PendingCheckpointCandidate.Reset();
    PendingGeneratedLaunch = {};
    bLiveCheckpoints = true;
    bInitialized = true;
    PassageHeroController = Cast<AGirlSaviorPlayerController>(Pawn.GetController());
    CheckpointUpdateHandle = FWorldDelegates::OnWorldTickEnd.AddUObject(this, &ThisClass::AtCheckpointUpdateEnd);
    ExpeditionRoute->ActivateNavigationCues();
    if (bContinue)
    {
        // The streamed presenter arrived before the hero. Bind the restored HUD now,
        // while the combat hold still prevents input and simulation.
        OnHeroChanged.Broadcast(&Pawn);
        CheckpointTravelFailureHandle = Session->OnTravelRequestFailed.AddUObject(this, &ThisClass::HandleCheckpointTravelFailure);
        CheckpointNavDeadline = FPlatformTime::Seconds() + 8.0;
        CheckpointNavTicker = FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateUObject(this, &ThisClass::PollRestoredCheckpointReadiness), 0.1f);
        return Result;
    }
    if (bResuming)
    {
        if (!ReleaseRestoredCombatCheckpoint(OutError))
        {
            bPassageCommitUncertain = true;
            return EResult::Uncertain;
        }
        UE_LOG(LogGirlSaviorEncounter, Display, TEXT("Passage resumed checkpoint verified: run=%s pawn=%s"),
            *CampRunId.ToString(), *Pawn.GetName());
        return Result;
    }
    bCheckpointCombatHeld = false;
    for (const auto& Entry : LiveEnemies)
    {
        if (auto* Enemy = Entry.Key.Get())
        {
            Enemy->SetActorEnableCollision(true);
            ActivateRegisteredEnemy(*Enemy);
        }
    }
    if (SupportRun) { SupportRun->SetSuspended(false); }
    UE_LOG(LogGirlSaviorEncounter, Display, TEXT("Passage initial checkpoint verified: run=%s pawn=%s"),
        *CampRunId.ToString(), *Pawn.GetName());
    OnHeroChanged.Broadcast(&Pawn);
    return Result;
}

void AGirlSaviorCombatEncounter::ReleaseRejectedPassageHero()
{
    if (!bPassageEncounter || bPassageCommitUncertain || bInitialized) return;
    UnbindHero();
    PendingCheckpointCandidate.Reset();
}

void AGirlSaviorCombatEncounter::CancelPassageAssembly()
{
    check(IsInGameThread());
    if (!bPassageEncounter || bPassageCommitUncertain || bInitialized)
    {
        return;
    }
    bPassageLayoutReady = false;
    ClearCheckpointRuntime();
    CloseExpeditionUpgrades();
    StopCampfire();
    UnbindHero();
    for (const auto& Entry : LiveEnemies)
    {
        if (auto* Enemy = Entry.Key.Get())
        {
            Enemy->StopForEncounter();
            Enemy->SetActorEnableCollision(false);
        }
    }
    LiveEnemies.Reset();
    for (const auto& Entry : LiveProjectiles)
    {
        if (auto* Projectile = Entry.Get()) { Projectile->Destroy(); }
    }
    LiveProjectiles.Reset();
    ExpeditionLoot->ResetRun();
    PendingGeneratedLaunch = {};
    LayoutMaterializer.Reset();
    CampRunId.Invalidate();
}

bool AGirlSaviorCombatEncounter::FinishRunInitialization(APawn& Pawn, FGirlSaviorExpeditionLaunch Launch)
{
    auto* Session = GetExpeditionSession();
    FText Error;
    FGirlSaviorRunLootInit LootInit;
    const bool bResuming = Launch.ResumeCheckpoint.IsValid();
    if (!PrepareRun(Launch, LootInit, Error))
    {
        EnterCampRecovery(Pawn.GetController(), Error);
        return false;
    }

    auto* CombatPawn = Cast<AGirlSaviorCharacter>(&Pawn);
    if (!CombatPawn || !InitializeCombat(*CombatPawn, bResuming)
        || (!bResuming && !ValidateInitialExpeditionUpgradeBuild(Error))
        || (Launch.IsGeneratedLayout() && FPlatformTime::Seconds() >= GeneratedReadinessDeadlineSeconds)
        || (bCampOrigin && (!Session || (!bSettlementRouteBound && !Session->CommitLaunch(*GetWorld(), CampRunId, Error)))))
    {
        if (bCampOrigin)
        {
            EnterCampRecovery(Pawn.GetController(), Error.IsEmpty()
                ? LOCTEXT("InitFailed", "Не удалось подготовить боевой маршрут.") : Error);
        }
        else
        {
            UnbindHero();
        }
        return false;
    }
    if (bCampOrigin)
    {
        if (bSettlementRouteBound && !FinishCheckpointInitialization(*CombatPawn, Launch, LootInit, Error))
        {
            EnterCampRecovery(Pawn.GetController(), Error);
            return false;
        }
        UE_LOG(LogGirlSaviorEncounter, Display, TEXT("Camp support attached: run=%s mission=%s count=%d map=%s"),
            *CampRunId.ToString(), *Launch.MissionId.ToString(), Launch.SupportSlots.Num(), *GetWorld()->GetPackage()->GetName());
    }
    if (bCampOrigin && !bSettlementRouteBound)
    {
        if (auto* Controller = Cast<AGirlSaviorPlayerController>(Pawn.GetController()))
        {
            Controller->SetGameplayInputAvailable(true);
        }
    }
    return true;
}

bool AGirlSaviorCombatEncounter::PrepareRun(FGirlSaviorExpeditionLaunch& Launch, FGirlSaviorRunLootInit& LootInit, FText& Error)
{
    const bool bResuming = Launch.ResumeCheckpoint.IsValid();
    if (bCampOrigin)
    {
        const bool bWeaponSearch = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch;
        const bool bRescue = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue;
        const bool bHunt = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Hunt;
        const bool bReconnaissance = Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Reconnaissance;
        const bool bSettlementRoute = bWeaponSearch || bRescue || Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::CombatClear
            || bHunt || bReconnaissance || Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering;
        const auto* RewardRow = bWeaponSearch && Launch.WeaponTable
            ? Launch.WeaponTable->FindRow<FGirlSaviorWeaponRow>(Launch.MissionSpec.RewardWeaponId, TEXT("ExpeditionRoute"), false)
            : nullptr;
        if ((bSettlementRoute && (!IsValid(ExpeditionRoute)
                || !ExpeditionRoute->BindRoute(*this, Launch.MissionSpec, RewardRow, Launch.bReplayForResources, Error,
                    Launch.IsGeneratedLayout() ? Launch.AssemblyRecord.Get() : nullptr,
                    Launch.IsGeneratedLayout() ? Launch.AssemblyCatalog.Get() : nullptr)))
            || (!bSettlementRoute && ExpeditionRoute))
        {
            UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Invalid expedition scene for %s: %s"),
                *Launch.MissionId.ToString(), *Error.ToString());
            Error = LOCTEXT("InvalidExpeditionScene", "Не удалось настроить маршрут вылазки.");
            return false;
        }
        bSettlementRouteBound = bSettlementRoute;
        if (bSettlementRoute && !RunExperience.Initialize(CampRunId, Launch.PermanentBuild.StartingExperience,
            Launch.PermanentBuild.ExperienceRules))
        {
            Error = LOCTEXT("InvalidRunExperience", "Не удалось подготовить опыт вылазки.");
            return false;
        }
        MissionName = Launch.MissionSpec.DisplayName;
        ResultRunType = Launch.bReplayForResources ? EGirlSaviorExpeditionResultRunType::ResourceReplay
            : (bWeaponSearch ? EGirlSaviorExpeditionResultRunType::Weapon
                : bRescue ? EGirlSaviorExpeditionResultRunType::HeroineRescue
                : bHunt ? EGirlSaviorExpeditionResultRunType::Hunt
                : bReconnaissance ? EGirlSaviorExpeditionResultRunType::Reconnaissance
                : Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering
                    ? EGirlSaviorExpeditionResultRunType::ResourceGathering : EGirlSaviorExpeditionResultRunType::CombatClear);
        ExpeditionLootWeaponTable = Launch.WeaponTable;
        if (Launch.MissionSpec.CombatLootProfile)
        {
            LootInit.RunId = Launch.RunId;
            LootInit.MissionId = Launch.MissionId;
            LootInit.CombatLootProfile = Launch.MissionSpec.CombatLootProfile.Get();
            LootInit.RescueObjectiveId = Launch.MissionSpec.RescuedHeroineId;
            LootInit.PersonalRequestId = Launch.PersonalRequestId;
            LootInit.RescueObjectiveAwards = Launch.MissionSpec.RescueObjectiveAwards;
            LootInit.HuntTargetInstanceId = Launch.MissionSpec.Hunt.TargetInstanceId;
            LootInit.HuntEliteAwards = Launch.MissionSpec.Hunt.EliteKillAwards;
            LootInit.HuntObjectiveAwards = Launch.MissionSpec.Hunt.ObjectiveAwards;
            for (const AGirlSaviorCombatRoom* Room : Rooms)
            {
                if (!IsValid(Room) || Room->RoomId.IsNone() || LootInit.RoomIds.Contains(Room->RoomId))
                {
                    Error = LOCTEXT("InvalidLootRoom", "Проверьте идентификаторы комнат вылазки.");
                    return false;
                }
                LootInit.RoomIds.Add(Room->RoomId);
            }
            if (bSettlementRouteBound)
            {
                ExpeditionRoute->PopulateLootSources(LootInit);
                if (bPassageEncounter)
                {
                    for (const auto& Cache : ExpeditionRoute->LootCaches)
                    {
                        if (Cache && Cache->bRequiresObjective && (Cache->CacheId.ToString().EndsWith(TEXT(".FinalCache")) || Cache->CacheId.ToString().EndsWith(TEXT(".Cache.Final")) || Cache->CacheId == LootInit.ResourceGatheringFinalCacheId))
                            LootInit.FinalRewardCacheId = Cache->CacheId;
                    }
                    const auto* Save = GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
                    const auto* Campaign = Save ? Save->GetCommittedCampaignState() : nullptr;
                    if (Campaign && ResultRunType == EGirlSaviorExpeditionResultRunType::Hunt)
                        LootInit.HuntRewardTargetId = Campaign->HuntTargetId;
                }
            }
            if (!bResuming && !ExpeditionLoot->TryInitializeRun(LootInit, Error))
            {
                return false;
            }
            if (bSettlementRouteBound && !bResuming)
            {
                ExpeditionRoute->BindLoot(*ExpeditionLoot);
            }
        }
        RunPermanentMaxHealthMultiplier = Launch.PermanentBuild.MaximumHealthMultiplier;
        RunWeaponSlots = MoveTemp(Launch.WeaponSlots);
        if (!Launch.SupportSlots.IsEmpty())
        {
            SupportRun = NewObject<UGirlSaviorSupportRun>(this);
            if (!SupportRun->ConfigureSlots(Launch.SupportSlots, Error))
            {
                return false;
            }
            SupportRun->OnChanged.AddWeakLambda(this, [this] { OnSupportChanged.Broadcast(); });
            SupportRun->OnCue.AddWeakLambda(this, [this](const FGirlSaviorSupportCue& Cue) { OnSupportCue.Broadcast(Cue); });
        }
        if (!InitializeExpeditionUpgrades(Error))
        {
            return false;
        }
    }

    return true;
}

// Bind receiver admission and every authored participant before opening combat.
bool AGirlSaviorCombatEncounter::InitializeCombat(AGirlSaviorCharacter& Pawn, bool bHoldForCheckpoint)
{
    const bool bHasValidOpposition = bWavesEnabled
        ? bSettlementRouteBound || ValidateWaveRoute()
        : !PlacedEnemies.IsEmpty();
    if (IsValid(SafeArea))
    {
        SafeArea->ConfigureForCombat();
    }
    bCheckpointCombatHeld = bHoldForCheckpoint;
    if (!IsValid(SafeArea) || !SafeArea->IsProtectionActive() || !bHasValidOpposition || !BindHero(Pawn))
    {
        UE_LOG(LogGirlSaviorEncounter, Error, TEXT("%s is missing a safe area, enemy, hero vitals or a valid weapon table."), *GetName());
        return false;
    }

    if (bWavesEnabled || bSettlementRouteBound)
    {
        for (const AGirlSaviorCombatRoom* Room : Rooms)
        {
            for (const FGirlSaviorRoomLink& Link : Room->Neighbors)
            {
                if (Link.Door)
                {
                    RouteDoors.AddUnique(TWeakObjectPtr<const AGirlSaviorCombatDoor>(Link.Door.Get()));
                }
            }
        }
    }
    for (AGirlSaviorCombatTarget* Target : PlacedTargets)
    {
        if (!IsValid(Target) || !Target->InitializeForEncounter())
        {
            UE_LOG(LogGirlSaviorEncounter, Error, TEXT("Invalid combat target %s."), *GetNameSafe(Target));
            return false;
        }
        BindAdmission(*Target->GetDamageReceiver());
    }
    for (AGirlSaviorEnemyCharacter* Enemy : PlacedEnemies)
    {
        if (!IsValid(Enemy) || LiveEnemies.Contains(Enemy))
        {
            UE_LOG(LogGirlSaviorEncounter, Error, TEXT("Invalid combat enemy %s."), *GetNameSafe(Enemy));
            return false;
        }
        AGirlSaviorCombatRoom* Room = FindRoomAt(Enemy->GetActorLocation());
        if (!RegisterEnemy(*Enemy, Room, Room ? Room->RoomId : NAME_None, true, 0))
        {
            if (bSettlementRouteBound || ExpeditionLoot->HasActiveRun())
            {
                UE_LOG(LogGirlSaviorEncounter, Error, TEXT("Could not register expedition enemy %s."), *GetNameSafe(Enemy));
                return false;
            }
            UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Removing invalid fixture %s."), *Enemy->GetName());
            Enemy->Destroy();
            continue;
        }
        if (!bCheckpointCombatHeld) { ActivateRegisteredEnemy(*Enemy); }
    }
    UE_LOG(LogGirlSaviorEncounter, Display, TEXT("First fight standing by. Enemies=%d"), LiveEnemies.Num());
    return bWavesEnabled || !LiveEnemies.IsEmpty();
}

// Give a newly possessed hero the run's loadout before publishing the hero to other systems.
bool AGirlSaviorCombatEncounter::BindHero(AGirlSaviorCharacter& Pawn)
{
    auto* Controller = Cast<AGirlSaviorPlayerController>(Pawn.GetController());
    auto* Receiver = Pawn.GetDamageReceiver();
    auto* Fire = Pawn.GetFireComponent();
    if (!Controller || !Controller->IsLocalController() || !IsValid(SafeArea) || !IsValid(SafeArea->SafeVolume))
    {
        return false;
    }
    if (RunWeaponSlots.IsEmpty())
    {
        bool bUseTestLoadout = false;
#if !UE_BUILD_SHIPPING
        bUseTestLoadout = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponCombatTest"));
#endif
        FText Error;
        if (bCampOrigin || !Fire->ResolveDefaultWeapons(bUseTestLoadout, RunWeaponSlots, Error))
        {
            UE_LOG(LogGirlSaviorEncounter, Error, TEXT("Cannot resolve run weapons: %s"), *Error.ToString());
            return false;
        }
    }
    auto* PreviousFire = SuspendedFire.Get();
    const TOptional<double> CarriedHealth = PreviousFire != Fire ? SuspendedHeroHealth : TOptional<double>();
    if (PreviousFire && PreviousFire != Fire)
    {
        PreviousFire->SetCombatEncounter(nullptr);
    }
    SuspendedFire.Reset();
    if (!Fire->SetCombatEncounter(this, RunWeaponSlots, RunActiveWeaponIndex, RunShotDeadline))
    {
        return false;
    }
    const bool bHadVitals = Receiver->HasVitals();
    if (bHadVitals
        ? Receiver->GetFaction() != EGirlSaviorFaction::Hero || !Receiver->IsAlive()
            || (bCampOrigin && !Receiver->TrySetPermanentMaxHealthMultiplier(RunPermanentMaxHealthMultiplier))
        : !Receiver->InitializeVitals(Pawn.CombatVitals, EGirlSaviorFaction::Hero, RunPermanentMaxHealthMultiplier))
    {
        Pawn.GetFireComponent()->SetCombatEncounter(nullptr);
        return false;
    }
    if (!RestoreExpeditionPawnUpgrades(Pawn, !bHadVitals && !CarriedHealth.IsSet()))
    {
        Fire->SetCombatEncounter(nullptr);
        return false;
    }
    if (SupportRun && !bCheckpointCombatHeld)
    {
        FText Error;
        if (!SupportRun->Attach(Pawn, Error))
        {
            UE_LOG(LogGirlSaviorEncounter, Error, TEXT("Camp support attach failed: run=%s reason=%s"),
                *CampRunId.ToString(), *Error.ToString());
            ClearExpeditionPawnUpgrades();
            Pawn.GetFireComponent()->SetCombatEncounter(nullptr);
            return false;
        }
    }

    if (!Controller->RegisterWeaponInput()
        || (bSettlementRouteBound && !Controller->RegisterExpeditionInteractionInput(*ExpeditionRoute))
        || (CarriedHealth.IsSet() && !Receiver->TryRestoreExpeditionHealth(CarriedHealth.GetValue())))
    {
        Controller->RemoveWeaponInput();
        Controller->RemoveExpeditionInteractionInput();
        if (SupportRun)
        {
            SupportRun->Detach();
        }
        ClearExpeditionPawnUpgrades();
        Pawn.GetFireComponent()->SetCombatEncounter(nullptr);
        return false;
    }

    Hero = &Pawn;
    SuspendedHeroHealth.Reset();
    if (bCampOrigin)
    {
        Pawn.OnEndPlay.AddUniqueDynamic(this, &ThisClass::RememberHeroHealthOnEndPlay);
    }
    RunActiveWeaponIndex = Fire->GetActiveWeaponSlot();
    Fire->OnWeaponChanged.AddUObject(this, &ThisClass::RememberWeaponSelection);
    Fire->OnWeaponShot.AddUObject(this, &ThisClass::RememberWeaponDeadline);
    Pawn.GetCapsuleComponent()->SetCollisionResponseToChannel(GirlSaviorCombatChannels::EnemyProjectile, ECR_Block);
    BindAdmission(*Receiver);
    Receiver->OnDied.AddUObject(this, &ThisClass::OnHeroDied);
    Controller->SetFireAllowed(RunState == EGirlSaviorRunState::Active);
    SafeArea->RegisterPawn(&Pawn);
    if (auto* Boundary = ActiveCampfireBoundary.Get())
    {
        Boundary->RegisterPawn(&Pawn);
    }
    AttachExpeditionTorch(Pawn);
    if (!bCheckpointCombatHeld) { OnHeroChanged.Broadcast(&Pawn); }
    return true;
}

void AGirlSaviorCombatEncounter::RememberHeroHealthOnEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason)
{
    // The pawn can be destroyed before the possession change is polled.
    if (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld)
    {
        SuspendedHeroHealth = CastChecked<AGirlSaviorCharacter>(Actor)->GetDamageReceiver()->GetHealth();
    }
}

void AGirlSaviorCombatEncounter::RememberWeaponSelection(int32 SlotIndex)
{
    RunActiveWeaponIndex = SlotIndex;
}

void AGirlSaviorCombatEncounter::RememberWeaponDeadline(const FGirlSaviorWeaponShotCue& Cue)
{
    if (const auto* BoundHero = Hero.Get())
    {
        RunShotDeadline = BoundHero->GetFireComponent()->GetNextShotGameTime();
    }
}

void AGirlSaviorCombatEncounter::UnbindHero(bool bPreserveWeapons)
{
    DetachExpeditionTorch();
    if (SupportRun)
    {
        SupportRun->Detach();
    }
    if (AGirlSaviorCharacter* Previous = Hero.Get())
    {
        if (bCampOrigin)
        {
            Previous->OnEndPlay.RemoveDynamic(this, &ThisClass::RememberHeroHealthOnEndPlay);
            if (bPreserveWeapons)
            {
                SuspendedHeroHealth = Previous->GetDamageReceiver()->GetHealth();
            }
        }
        if (auto* Controller = Cast<AGirlSaviorPlayerController>(Previous->GetController()))
        {
            Controller->RemoveWeaponInput();
            Controller->RemoveExpeditionInteractionInput();
        }
        Previous->GetDamageReceiver()->OnDied.RemoveAll(this);
        Previous->GetDamageReceiver()->DamageAdmission.Unbind();
        auto* Fire = Previous->GetFireComponent();
        Fire->OnWeaponChanged.RemoveAll(this);
        Fire->OnWeaponShot.RemoveAll(this);
        if (bPreserveWeapons)
        {
            Fire->SuspendCombatEncounter();
            SuspendedFire = Fire;
        }
        else
        {
            Fire->SetCombatEncounter(nullptr);
        }
        Previous->GetCapsuleComponent()->SetCollisionResponseToChannel(GirlSaviorCombatChannels::EnemyProjectile, ECR_Ignore);
    }
    if (!bPreserveWeapons)
    {
        SuspendedHeroHealth.Reset();
        ClearExpeditionPawnUpgrades();
        if (auto* Fire = SuspendedFire.Get())
        {
            Fire->SetCombatEncounter(nullptr);
        }
        SuspendedFire.Reset();
    }
    if (!Hero.IsExplicitlyNull())
    {
        Hero.Reset();
        OnHeroChanged.Broadcast(nullptr);
    }
}

void AGirlSaviorCombatEncounter::AttachExpeditionTorch(AGirlSaviorCharacter& Pawn)
{
    if (IsValid(ExpeditionTorch) && ExpeditionTorch->GetOwner() == &Pawn)
    {
        return;
    }
    DetachExpeditionTorch();

    const UGirlSaviorTorchSettings* AuthoredSettings = Pawn.TorchSettings;
    const bool bUseAuthoredSettings = IsValid(AuthoredSettings) && AuthoredSettings->IsValidForUse();
    const auto& Settings = bUseAuthoredSettings ? *AuthoredSettings : *GetDefault<UGirlSaviorTorchSettings>();
    bool bExtended = false;
#if UE_BUILD_DEVELOPMENT
    bExtended = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorExtendedTorch"));
#endif
    const TCHAR* Preset = bExtended ? TEXT("Extended") : TEXT("Base");
    const float RadiusCm = bExtended ? Settings.ExtendedRadiusCm : Settings.BaseRadiusCm;
    ExpeditionTorchBaseRadiusCm = RadiusCm;
    // The fallback preserves the tint saved in the CP4 presenter.
    const FLinearColor Color = bUseAuthoredSettings ? Settings.LightColor : FLinearColor(1.f, 0.78f, 0.50f);

    ExpeditionTorch = NewObject<UPointLightComponent>(&Pawn, NAME_None, RF_Transient);
    ExpeditionTorch->SetMobility(EComponentMobility::Movable);
    ExpeditionTorch->SetIntensityUnits(ELightUnits::Lumens);
    ExpeditionTorch->SetIntensity(Settings.IntensityLumens);
    ExpeditionTorch->SetAttenuationRadius(ResolveExpeditionTorchRadius(RadiusCm));
    ExpeditionTorch->SetLightColor(Color);
    ExpeditionTorch->SetSourceRadius(Settings.SourceRadiusCm);
    ExpeditionTorch->SetCastShadows(true);
    ExpeditionTorch->SetupAttachment(Pawn.GetRootComponent());
    ExpeditionTorch->SetRelativeLocation(Settings.LocalOffsetCm);
    if (UMeshComponent* BodyMesh = Pawn.FindBodyMesh())
    {
        // The hero's body would cast a dark disk directly under the holder.
        TorchBodyMesh = BodyMesh;
        bTorchBodyOriginallyCastShadow = BodyMesh->CastShadow;
        BodyMesh->SetCastShadow(false);
    }
    ExpeditionTorch->RegisterComponent();

    if (AuthoredSettings && !bUseAuthoredSettings)
    {
        UE_LOG(LogGirlSaviorEncounter, Warning,
            TEXT("Invalid expedition Torch settings '%s' on %s. preset=%s radiusCm=%.1f source=CP4Fallback"),
            *GetNameSafe(AuthoredSettings), *Pawn.GetName(), Preset, RadiusCm);
    }
    else
    {
        UE_LOG(LogGirlSaviorEncounter, Display, TEXT("Expedition Torch: pawn=%s preset=%s radiusCm=%.1f source=%s"),
            *Pawn.GetName(), Preset, RadiusCm, bUseAuthoredSettings ? *AuthoredSettings->GetName() : TEXT("CP4Fallback-MissingSettings"));
    }
}

void AGirlSaviorCombatEncounter::DetachExpeditionTorch()
{
    if (IsValid(ExpeditionTorch))
    {
        ExpeditionTorch->DestroyComponent();
    }
    ExpeditionTorch = nullptr;
    ExpeditionTorchBaseRadiusCm = 0.f;
    if (UMeshComponent* BodyMesh = TorchBodyMesh.Get())
    {
        BodyMesh->SetCastShadow(bTorchBodyOriginallyCastShadow);
    }
    TorchBodyMesh.Reset();
}

bool AGirlSaviorCombatEncounter::TryRebindHero(APawn* Current)
{
    CancelReservation(TEXT("hero-changed"));
    const auto Enemies = LiveEnemies;
    for (const auto& Entry : Enemies)
    {
        if (Entry.Key.IsValid())
        {
            Entry.Key->GetAttackComponent()->CancelForTargetChange();
        }
    }
    UnbindHero(true);
    auto* Pawn = Cast<AGirlSaviorCharacter>(Current);
    return Pawn && BindHero(*Pawn);
}

void AGirlSaviorCombatEncounter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bCleanupPending)
    {
        bCleanupPending = false;
        // A lethal projectile may still be dispatching when the run first closes.
        if (SupportRun)
        {
            SupportRun->Detach();
            UE_LOG(LogGirlSaviorEncounter, Display, TEXT("Camp support detached: run=%s"), *CampRunId.ToString());
        }
        const auto Projectiles = MoveTemp(LiveProjectiles);
        LiveProjectiles.Reset();
        for (const auto& Projectile : Projectiles)
        {
            if (Projectile.IsValid())
            {
                Projectile->Destroy();
            }
        }
        const auto Enemies = MoveTemp(PendingRetirements);
        PendingRetirements.Reset();
        for (const auto& Enemy : Enemies)
        {
            if (Enemy.IsValid())
            {
                Enemy->Destroy();
            }
        }
    }
    if (!bInitializationAttempted)
    {
        if (auto* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
        {
            if (Pawn->GetController() && Pawn->GetController()->IsA<AGirlSaviorCampPlayerController>())
            {
                ConfigureForPassage();
            }
            else
            {
                bInitialized = InitializeRun(*Pawn);
            }
        }
    }
    if (!bPassageEncounter && PendingGeneratedLaunch.RunId.IsValid())
    {
        PollGeneratedAssembly();
    }
    if (!bInitialized)
    {
        return;
    }

    if (bCheckpointCombatHeld || bOwnsCheckpointPause)
    {
        return;
    }

    if (RunState == EGirlSaviorRunState::Waiting || RunState == EGirlSaviorRunState::Active)
    {
        if (bSettlementRouteBound && (bRequiredEnemyRemoved || !IsValid(ExpeditionRoute)))
        {
            EnterCampRecovery(GetWorld()->GetFirstPlayerController(),
                LOCTEXT("ExpeditionActorsRemoved", "Маршрут вылазки больше недоступен."));
            return;
        }
        if (bSettlementRouteBound && !ExpeditionRoute->HasValidRescueActors())
        {
            UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Rescue room, portal, evacuation door or exit unavailable: mission=%s"),
                *ExpeditionRoute->MissionId.ToString());
            EnterCampRecovery(GetWorld()->GetFirstPlayerController(),
                LOCTEXT("RescueActorsRemoved", "Портал, проход эвакуации или точка возврата больше недоступны."));
            return;
        }
        if (bSettlementRouteBound && !ExpeditionRoute->HasValidHuntActors())
        {
            EnterCampRecovery(GetWorld()->GetFirstPlayerController(),
                LOCTEXT("HuntActorsRemoved", "Цель, арена или выход охоты больше недоступны."));
            return;
        }
        const auto* PassageController = PassageHeroController.Get();
        if (bPassageEncounter && (!PassageController || PassageController->GetPawn() != Hero.Get()))
        {
            EnterCampRecovery(nullptr, LOCTEXT("PassageHeroChanged", "Управление героем вылазки прервано."));
            return;
        }
        APawn* Current = bPassageEncounter ? Hero.Get() : UGameplayStatics::GetPlayerPawn(this, 0);
        if (Current != Hero.Get() || (!Current && !Hero.IsExplicitlyNull()))
        {
            const bool bBound = TryRebindHero(Current);
            if (bCampOrigin && Current && !bBound)
            {
                EnterCampRecovery(Current->GetController(),
                    LOCTEXT("HeroRebindFailed", "Не удалось восстановить героя на боевом маршруте."));
                return;
            }
            if (bBound && bSettlementRouteBound)
            {
                ExpeditionRoute->ResetCheckpointArrival(Current->GetActorLocation());
            }
        }
    }
    if (!Hero.IsValid())
    {
        bViewValid = false;
        return;
    }
    if (IsValid(SafeArea))
    {
        SafeArea->RegisterPawn(Hero.Get());
    }
    if (auto* Boundary = ActiveCampfireBoundary.Get())
    {
        Boundary->RegisterPawn(Hero.Get());
    }
    CaptureView();
    RefreshHeroRoom();
    if (bSettlementRouteBound && RunState == EGirlSaviorRunState::Active)
    {
        ExpeditionRoute->TrackCheckpointArrival(Hero->GetActorLocation());
    }
    switch (RunState)
    {
    case EGirlSaviorRunState::Waiting:
    {
        bool bReachedEntry = false;
        if (bSettlementRouteBound)
        {
            const auto* EntryRoom = ExpeditionRoute->GetEntryRoom();
            bReachedEntry = EntryRoom && EntryRoom->ContainsPoint(Hero->GetActorLocation());
        }
        else
        {
            bReachedEntry = bWavesEnabled ? CurrentRoom.Get() == Rooms[0].Get() : FirstRoomVolume->IsOverlappingActor(Hero.Get());
        }
        if (!IsHeroProtected() && bReachedEntry)
        {
            RunState = EGirlSaviorRunState::Active;
            if (auto* Controller = Cast<AGirlSaviorPlayerController>(Hero->GetController()))
            {
                Controller->SetFireAllowed(true);
            }
            // Give the placed pair a readable opening before the first refill, including camera startup.
            if (bWavesEnabled && CurrentRoom.IsValid() && !bSettlementRouteBound)
            {
                const auto* Profile = ResolveWaveProfileForRoom(*CurrentRoom);
                if (Profile && (Profile->bAllowSummonRitual || Profile->AllowsBurrow()))
                {
                    NextWaveQuery = GetWorld()->GetTimeSeconds() + (Profile->AllowsBurrow() ? .65 : 1.5);
                }
            }
            UE_LOG(LogGirlSaviorEncounter, Display, TEXT("First fight active."));
            OnRunStateChanged.Broadcast(RunState);
        }
        break;
    }
    case EGirlSaviorRunState::Active:
        if (bSettlementRouteBound)
        {
            ExpeditionRoute->AdvanceRescue(*Hero.Get(), DeltaSeconds);
            if (!bPassageEncounter && !TryResolvePendingExtraction(*Hero.Get()) && !bLiveCheckpoints
                && ExpeditionRoute->IsRescueCommitReady(*Hero.Get()))
            {
                TryVerifyActiveRescue();
            }
        }
        else if (ExitVolume->IsOverlappingActor(Hero.Get()))
        {
            CloseRun(EGirlSaviorRunState::Succeeded);
        }
        break;
    default:
        break;
    }
    if (SupportRun && RunState == EGirlSaviorRunState::Active && !GetWorld()->IsPaused())
    {
        SupportRun->Advance(*this, GetWorld()->GetTimeSeconds());
    }
    if (bWavesEnabled && RunState == EGirlSaviorRunState::Active)
    {
        UpdateWaves(GetWorld()->GetTimeSeconds());
    }
    if (RunState == EGirlSaviorRunState::ExtractionSavePending && IsOutcomeVisible()
        && !bOwnsExtractionPause && !GetWorld()->IsPaused())
    {
        bOwnsExtractionPause = UGameplayStatics::SetGamePaused(this, true);
    }
    if (bSettlementRouteBound && !bAutomaticCampReturnAttempted && CanReturnToCamp()
        && RunState != EGirlSaviorRunState::Recovery)
    {
        bAutomaticCampReturnAttempted = true;
        ReturnToCamp(RecoveryMessage);
    }
}

AGirlSaviorExpeditionRoute* AGirlSaviorCombatEncounter::GetBoundExpeditionRoute() const
{
    return bSettlementRouteBound && IsValid(ExpeditionRoute) ? ExpeditionRoute.Get() : nullptr;
}

bool AGirlSaviorCombatEncounter::StageRouteCheckpoint(EGirlSaviorExpeditionCheckpointTrigger Trigger,
    const FGirlSaviorRescueObjectiveReceipt* RescueReceipt, FGirlSaviorExpeditionCheckpoint& OutCheckpoint,
    FText& OutError, const FGirlSaviorRunLootSnapshot* StagedObjectiveLoot) const
{
    const auto* Route = GetBoundExpeditionRoute();
    const auto* Session = GetExpeditionSession();
    const auto* Launch = Session ? Session->GetAdmittedLaunch(*GetWorld(), CampRunId) : nullptr;
    if (!Route || !Launch || !RunExperience.IsActive() || !Hero.IsValid() || !Hero->GetDamageReceiver()->IsAlive()
        || (RunState != EGirlSaviorRunState::Waiting && RunState != EGirlSaviorRunState::Active))
    {
        OutError = LOCTEXT("CheckpointRunUnavailable", "Не удалось подготовить контрольную точку вылазки.");
        return false;
    }
    FGirlSaviorExpeditionCheckpoint Candidate = OutCheckpoint;
    Candidate.RecordVersion = FGirlSaviorExpeditionCheckpoint::CurrentRecordVersion;
    if (bPassageEncounter && Launch->ResumeCheckpoint)
    {
        const auto& Prior = *Launch->ResumeCheckpoint;
        Candidate.RecordVersion = FGirlSaviorExpeditionCheckpoint::VisitRecordVersion;
        Candidate.DepositedMaterials = Prior.DepositedMaterials;
        Candidate.InactiveWeapons = Prior.InactiveWeapons;
        Candidate.InactiveSupport = Prior.InactiveSupport;
    }
    Candidate.OperationId = FGuid::NewGuid();
    Candidate.RunId = CampRunId;
    Candidate.MissionId = Launch->MissionId;
    Candidate.DestinationMap = Launch->ExpeditionMap.ToSoftObjectPath();
    Candidate.RunType = ResultRunType;
    Candidate.TypeSnapshot = Launch->TypeSnapshot;
    Candidate.Launch.MissionDefinition = Launch->MissionDefinition;
    Candidate.Launch.WeaponTable = FSoftObjectPath(Launch->WeaponTable.Get());
    Candidate.Launch.PersonalRequestId = Launch->PersonalRequestId;
    Candidate.Launch.MaximumHealthMultiplier = RunPermanentMaxHealthMultiplier;
    Candidate.Launch.RewardWeaponId = Launch->MissionSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch
        ? Launch->MissionSpec.RewardWeaponId : NAME_None;
    if (!Route->CaptureRouteCheckpoint(Trigger, RescueReceipt, Candidate, OutError, StagedObjectiveLoot))
    {
        return false;
    }
    FGirlSaviorRunExperience Experience = RunExperience;
    if (Candidate.Objective.bCompleted)
    {
        Experience.TryAwardObjective();
    }
    Candidate.Experience.bHasExperience = true;
    Candidate.Experience.StartingExperience = Experience.GetStartingExperience();
    Candidate.Experience.Rules = Experience.GetRules();
    Candidate.Experience.EarnedExperience = Experience.GetEarnedExperience();
    OutCheckpoint = MoveTemp(Candidate);
    return true;
}

bool AGirlSaviorCombatEncounter::TryResolvePendingExtraction(AGirlSaviorCharacter& Pawn)
{
    EGirlSaviorExpeditionInteractionKind ExitKind;
    if (!ExpeditionRoute->TakeReadyExtractionRequest(Pawn, ExitKind))
    {
        return false;
    }
    UWorld& World = *GetWorld();
    auto* Session = GetExpeditionSession();
    if (!Session || !Session->IsExpeditionActive(World, CampRunId))
    {
        EnterCampRecovery(Pawn.GetController(), LOCTEXT("LostExpeditionSession", "Сеанс вылазки больше недоступен."));
        return true;
    }
    FText Error;
    if (bPassageEncounter && ExitKind == EGirlSaviorExpeditionInteractionKind::EarlyExtraction
        && !ExpeditionRoute->IsObjectiveComplete())
    {
        auto* Transition = World.GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
        if (Transition && Transition->CanIsolateEarlyGateway(*this, Error))
        {
            auto Candidate = MakeShared<FGirlSaviorExpeditionCheckpoint>();
            const auto* Rescue = Session->GetVerifiedRescueReceipt(World, CampRunId);
            if (StageRouteCheckpoint(EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch, Rescue, *Candidate, Error)
                && ExpeditionRoute->StageEarlyGatewayMarker(*Candidate, Error)
                && StageCombatCheckpoint(*Candidate, Error))
            {
                if (!AcquireCheckpointPause())
                {
                    GetBoundExpeditionRoute()->RecordExtractionFailure();
                    return true;
                }
                bCheckpointCombatHeld = true;
                PendingEarlyPassageDeposit = MoveTemp(Candidate);
                TryPublishEarlyPassageDeposit();
                return true;
            }
        }
        ExpeditionRoute->RecordExtractionFailure();
        UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Passage deposit unavailable: %s"), *Error.ToString());
        return true;
    }
    if (bPassageEncounter)
    {
        auto* Transition = World.GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
        if (!Transition || !Transition->CanReturnThroughGateway(*this,
            ExitKind == EGirlSaviorExpeditionInteractionKind::FinalExtraction, Error))
        {
            ExpeditionRoute->RecordExtractionFailure();
            UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("GS59 exit unavailable: %s"), *Error.ToString());
            return true;
        }
    }
    TryFinishExpedition(ExitKind == EGirlSaviorExpeditionInteractionKind::FinalExtraction
        ? EGirlSaviorExpeditionEnding::FinalExit : EGirlSaviorExpeditionEnding::EarlyExit, Error);
    return true;
}

void AGirlSaviorCombatEncounter::TryPublishEarlyPassageDeposit()
{
    using EResult = EGirlSaviorCampaignCommitResult;
    auto* Session = GetExpeditionSession();
    auto* World = GetWorld();
    if (!PendingEarlyPassageDeposit || !Session || !World) { return; }
    FText Error;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    auto* ProbeSave = GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    const bool bProbe = ProbeSave && ProbeSave->UsesIsolatedCampaignStorage()
        && FParse::Param(FCommandLine::Get(), TEXT("Passage58Walk"));
    if (bProbe && FParse::Param(FCommandLine::Get(), TEXT("Passage58LostDeposit")))
        ProbeSave->LoseNextVisitReadbackForTest();
    if (bProbe && FParse::Param(FCommandLine::Get(), TEXT("Passage58Before")))
    {
        UE_LOG(LogGirlSaviorEncounter, Display, TEXT("PASSAGE58 RESULT PASS stopped before publication generation=%lld run=%s"),
            ProbeSave->GetGeneration(), *CampRunId.ToString());
        FPlatformMisc::RequestExitWithStatus(false, 0, TEXT("Passage58Before"));
        return;
    }
#endif
    const auto Result = Session->TryDepositPassage(*World, *PendingEarlyPassageDeposit, Error);
    UE_LOG(LogGirlSaviorEncounter, Display, TEXT("GS58 deposit result=%d run=%s operation=%s reason=%s"),
        int32(Result), *CampRunId.ToString(), *PendingEarlyPassageDeposit->OperationId.ToString(), *Error.ToString());
    if (Result == EResult::Uncertain)
    {
        RefreshCheckpointPause(Error.IsEmpty()
            ? LOCTEXT("PassageDepositUncertain", "Проверка записи не завершена. Повторите запись.") : Error);
        return;
    }
    PendingEarlyPassageDeposit.Reset();
    if (Result != EResult::Applied && Result != EResult::AlreadyApplied)
    {
        bCheckpointCombatHeld = false;
        if (bOwnsCheckpointPause) { ReleaseCheckpointPause(true); }
        if (auto* Route = GetBoundExpeditionRoute()) { Route->RecordExtractionFailure(); }
        UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Passage deposit rejected: %s"), *Error.ToString());
        return;
    }

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (bProbe && FParse::Param(FCommandLine::Get(), TEXT("Passage58After")))
    {
        UE_LOG(LogGirlSaviorEncounter, Display, TEXT("PASSAGE58 RESULT PASS stopped after publication generation=%lld run=%s"),
            ProbeSave->GetGeneration(), *CampRunId.ToString());
        FPlatformMisc::RequestExitWithStatus(false, 0, TEXT("Passage58After"));
        return;
    }
#endif
    Session->FinishDepositedPassage(*World);
    RetireLivingPassage(false, false);
}

void AGirlSaviorCombatEncounter::RetireLivingPassage(bool bTerminal, bool bFinal)
{
    ClearCheckpointRuntime();
    CloseExpeditionUpgrades();
    StopCampfire();
    CancelReservation(TEXT("passage-return"));
    if (SupportRun) { SupportRun->CloseDispatch(); }
    UnbindHero();
    const auto Projectiles = MoveTemp(LiveProjectiles);
    for (const auto& Entry : Projectiles)
    {
        if (auto* Projectile = Entry.Get()) { Projectile->Destroy(); }
    }
    const auto Enemies = MoveTemp(LiveEnemies);
    for (const auto& Entry : Enemies)
    {
        if (auto* Enemy = Entry.Key.Get())
        {
            Enemy->StopForEncounter();
            if (Entry.Value.bPublished) { OnEnemyRemoved.Broadcast(Enemy); }
            Enemy->Destroy();
        }
    }
    ExpeditionLoot->ResetRun();
    RunState = EGirlSaviorRunState::Recovery;
    OnRunStateChanged.Broadcast(RunState);
    if (auto* Transition = GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>())
    {
        Transition->BeginDepositedReturn(*this, bTerminal, bFinal);
    }
}

void AGirlSaviorCombatEncounter::TryVerifyActiveRescue()
{
    using FResult = EGirlSaviorCampaignCommitResult;
    FText Error;
    FGirlSaviorRescueObjectiveReceipt Receipt;
    auto* Session = GetExpeditionSession();
    const FResult Result = Session ? Session->TryCommitHeroineRescue(*GetWorld(), CampRunId,
        ExpeditionRoute->GetRescueHeroineId(), Receipt, Error) : FResult::Rejected;
    if (Result == FResult::Applied || Result == FResult::AlreadyApplied)
    {
        if (ApplyVerifiedRescueReceipt(Receipt, Error))
        {
            PublishDeferredRescueAward();
            return;
        }
    }
    else if (Result == FResult::Uncertain || Result == FResult::FailedUnchanged)
    {
        ExpeditionRoute->ReportRescueSaveFailure(Error);
        return;
    }

    UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Rescue progression rejected: mission=%s details=%s"),
        *ExpeditionRoute->MissionId.ToString(), *Error.ToString());
    EnterCampRecovery(Hero->GetController(), Error);
}

bool AGirlSaviorCombatEncounter::ApplyVerifiedRescueReceipt(const FGirlSaviorRescueObjectiveReceipt& Receipt, FText& OutError)
{
    auto* Route = GetBoundExpeditionRoute();
    if (Route && Route->HasValidRescueActors()
        && (Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingCommit || Route->IsObjectiveComplete()))
    {
        FGirlSaviorLootCommit Commit;
        const auto AwardResult = ExpeditionLoot->TryApplyVerifiedRescueAwards(Receipt, Commit);
        if (AwardResult != EGirlSaviorRescueAwardResult::Rejected)
        {
            Route->CompleteRescue();
            if (AwardResult == EGirlSaviorRescueAwardResult::Applied)
            {
                DeferredRescueAward = MoveTemp(Commit);
            }
            TryAwardCompletedObjectiveExperience();
            return true;
        }
    }
    OutError = LOCTEXT("InvalidRescueReward", "Не удалось применить подтверждённую награду за эвакуацию.");
    return false;
}

void AGirlSaviorCombatEncounter::PublishDeferredRescueAward()
{
    if (DeferredRescueAward.IsSet())
    {
        auto Commit = MoveTemp(DeferredRescueAward.GetValue());
        DeferredRescueAward.Reset();
        if (auto* Route = GetBoundExpeditionRoute())
        {
            Route->PresentVerifiedEvacuation();
        }
        Commit.GameTimeSeconds = GetWorld()->GetTimeSeconds();
        ExpeditionLoot->PublishVerifiedRescueAwards(Commit);
    }
}

FGirlSaviorExpeditionSettlementRequest AGirlSaviorCombatEncounter::CaptureSettlement(
    EGirlSaviorExpeditionEnding Ending)
{
    auto& Route = *ExpeditionRoute;
    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = CampRunId;
    Request.MissionId = Route.MissionId;
    Request.MissionName = MissionName;
    Request.RunType = ResultRunType;
    Request.Ending = Ending;
    if (Ending == EGirlSaviorExpeditionEnding::Defeated)
    {
        Request.DeathCause = DefeatResult.Spec.Cause.IsEmpty()
            ? LOCTEXT("UnknownLethalCause", "Смертельное попадание") : DefeatResult.Spec.Cause;
    }
    Request.Objective = Route.DescribeObjective();
    Request.Experience.bHasExperience = RunExperience.IsActive();
    Request.Experience.StartingExperience = RunExperience.GetStartingExperience();
    Request.Experience.EarnedExperience = RunExperience.GetEarnedExperience();
    Request.Experience.Rules = RunExperience.GetRules();
    if (ExpeditionLoot->HasActiveRun())
    {
        Request.BagRows = GirlSavior::ExpeditionBag::CaptureSettlementRows(ExpeditionLoot->GetBagState(),
            ExpeditionLoot->GetMaterialTable(), ExpeditionLootWeaponTable.Get(), ExpeditionLoot->GetOrdinaryMaterialId());
    }
    else if (const auto* Find = Route.GetLegacyPendingWeaponFind())
    {
        auto& BagRow = Request.BagRows.AddDefaulted_GetRef();
        BagRow.Find = *Find;
        const auto* Weapon = ExpeditionLootWeaponTable
            ? ExpeditionLootWeaponTable->FindRow<FGirlSaviorWeaponRow>(Find->DefinitionId, TEXT("ExpeditionResult"), false) : nullptr;
        BagRow.DisplayName = Weapon ? Weapon->DisplayName : FText::FromName(Find->DefinitionId);
    }
    return Request;
}

bool AGirlSaviorCombatEncounter::TryFinishExpedition(EGirlSaviorExpeditionEnding Ending, FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    if (bResolvingSettlement)
    {
        return false;
    }
    TGuardValue<bool> Resolving(bResolvingSettlement, true);
    const bool bWasPending = PendingSettlementEnding.IsSet();
    const bool bDefeated = Ending == EGirlSaviorExpeditionEnding::Defeated;
    const bool bRestoreUpgradeInput = !bWasPending && UpgradeModalController.IsValid() && bUpgradeInputWasAvailable;
    if (!bWasPending)
    {
        if (RunState != EGirlSaviorRunState::Active || !IsValid(ExpeditionRoute))
        {
            return false;
        }
        ExpeditionRoute->CancelExtractionRequest();
        PendingSettlementEnding = Ending;
        RunState = EGirlSaviorRunState::ExtractionSavePending;
        ReleaseExpeditionUpgradePresentation(false);
        CancelReservation(TEXT("settlement-pending"));
        if (bDefeated)
        {
            StopCampfire();
            CloseExpeditionUpgrades();
        }
        if (SupportRun)
        {
            if (bDefeated)
            {
                SupportRun->CloseDispatch();
                bCleanupPending = true;
            }
            else
            {
                SupportRun->SetSuspended(true);
            }
        }
    }
    auto* Session = GetExpeditionSession();
    FResult Result = FResult::Rejected;
    if (Session)
    {
        if (!PendingExtractionSave.IsSet())
        {
            Result = FResult::NoChange;
            if (ResultRunType == EGirlSaviorExpeditionResultRunType::HeroineRescue)
            {
                FGirlSaviorRescueObjectiveReceipt Receipt;
                Result = Session->TryResolveRescueForSettlement(*GetWorld(), CampRunId, Receipt, OutError);
                if (Result == FResult::Applied || Result == FResult::AlreadyApplied)
                {
                    Result = ApplyVerifiedRescueReceipt(Receipt, OutError) ? FResult::NoChange : FResult::Rejected;
                }
            }
            if (Result == FResult::NoChange)
            {
                TryAwardCompletedObjectiveExperience();
                PendingExtractionSave = CaptureSettlement(Ending);
                if (bPassageEncounter && Hero.IsValid())
                {
                    PendingTerminalSnapshot = MakeShared<FGirlSaviorVisitTerminalSnapshot>();
                    auto& Snapshot = *PendingTerminalSnapshot;
                    Snapshot.Loot = ExpeditionLoot->CaptureRunLoot();
                    Snapshot.Experience = PendingExtractionSave->Experience;
                    Snapshot.Objective = PendingExtractionSave->Objective;
                    Snapshot.MaterialTable = ExpeditionLoot->GetMaterialTable();
                    Snapshot.Health = Hero->GetDamageReceiver()->GetHealth();
                    Snapshot.MaximumHealth = Hero->GetDamageReceiver()->GetMaxHealth();
                }
            }
        }
        if (PendingExtractionSave.IsSet())
        {
            Result = Session->TryCommitExpeditionResult(*GetWorld(), PendingExtractionSave.GetValue(), OutError, PendingTerminalSnapshot.Get());
        }
    }
    const bool bCommitted = Result == FResult::Applied || Result == FResult::AlreadyApplied;
    auto* Controller = Hero.IsValid() ? Cast<AGirlSaviorPlayerController>(Hero->GetController()) : nullptr;

    // The writer retains its candidate even after a verified refusal. Retry the
    // same operation and snapshot while the exit remains held.
    if (!bCommitted && (bPassageEncounter || Result != FResult::FailedUnchanged || bDefeated))
    {
        const bool bWasRejected = bSettlementRejected;
        bSettlementRejected = Result == FResult::Rejected;
        ExtractionSaveMessage = OutError.IsEmpty()
            ? LOCTEXT("SettlementUnavailable", "Не удалось сохранить итог вылазки.") : OutError;
        if (!bWasPending)
        {
            OutcomeVisibleAt = GetWorld()->GetTimeSeconds() + (bDefeated ? 1.25 : 0.0);
            if (Controller)
            {
                Controller->SetGameplayInputAvailable(false);
            }
            if (!bDefeated)
            {
                bOwnsExtractionPause = !GetWorld()->IsPaused() && UGameplayStatics::SetGamePaused(this, true);
            }
            OnRunStateChanged.Broadcast(RunState);
        }
        else if (bSettlementRejected != bWasRejected)
        {
            OnRunStateChanged.Broadcast(RunState);
        }
        return false;
    }

    int64 CreditedUnits = 0;
    if (bCommitted)
    {
        const auto* Receipt = Session->GetVerifiedExpeditionReceipt(*GetWorld(), CampRunId);
        if (Receipt)
        {
            for (const auto& Credit : Receipt->ResourceCredits)
            {
                CreditedUnits += Credit.Value;
            }
        }
    }
    PendingSettlementEnding.Reset();
    PendingExtractionSave.Reset();
    PendingTerminalSnapshot.Reset();
    ExtractionSaveMessage = FText::GetEmpty();
    ReleaseExtractionPause();
    RunState = EGirlSaviorRunState::Active;
    if (!bCommitted)
    {
        ExpeditionRoute->RecordExtractionFailure();
        if (SupportRun)
        {
            SupportRun->SetSuspended(false);
        }
        if (bWasPending || bRestoreUpgradeInput)
        {
            if (Controller)
            {
                Controller->FlushPressedKeys();
                Controller->RestoreGameplayInputMode();
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
                Controller->SetGameplayInputAvailable(true);
            }
            OnRunStateChanged.Broadcast(RunState);
        }
        PublishDeferredRescueAward();
        if (HasMandatoryExpeditionUpgradeChoice())
        {
            ObserveExpeditionUpgradeWorldTick();
        }
        return false;
    }

    DeferredRescueAward.Reset();
    ExpeditionRoute->FinalizeOutcome(Ending, CreditedUnits);
    if (bPassageEncounter)
    {
        Session->FinishTerminalPassage(*GetWorld());
        if (!bDefeated)
        {
            RetireLivingPassage(true, Ending == EGirlSaviorExpeditionEnding::FinalExit);
            return true;
        }
        GetWorld()->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>()->BeginDefeatReturn();
    }
    CloseRun(bDefeated ? EGirlSaviorRunState::Defeated : EGirlSaviorRunState::Succeeded);
    if (bDefeated && bWasPending)
    {
        OutcomeVisibleAt = GetWorld()->GetTimeSeconds();
    }
    return true;
}

bool AGirlSaviorCombatEncounter::RetryExtractionSave(FText& OutError)
{
    return RunState == EGirlSaviorRunState::ExtractionSavePending && PendingSettlementEnding.IsSet()
        && !bSettlementRejected && TryFinishExpedition(PendingSettlementEnding.GetValue(), OutError);
}

void AGirlSaviorCombatEncounter::ReleaseExtractionPause()
{
    if (bOwnsExtractionPause)
    {
        bOwnsExtractionPause = false;
        UGameplayStatics::SetGamePaused(this, false);
    }
}

void AGirlSaviorCombatEncounter::BindAdmission(UGirlSaviorDamageReceiverComponent& Receiver)
{
    const TWeakObjectPtr<AActor> Target(Receiver.GetOwner());
    Receiver.DamageAdmission.BindWeakLambda(this, [this, Target](const FGirlSaviorDamageSpec& Spec)
    {
        return Target.IsValid() ? CheckDamageBoundary(*Target.Get(), Spec) : EGirlSaviorDamageOutcome::Rejected;
    });
}

// A hit can arrive at the edge of the pocket on the same update as the overlap begins.
EGirlSaviorDamageOutcome AGirlSaviorCombatEncounter::CheckDamageBoundary(
    const AActor& Target, const FGirlSaviorDamageSpec& Spec) const
{
    if (bCheckpointCombatHeld || RunState == EGirlSaviorRunState::Defeated || RunState == EGirlSaviorRunState::Succeeded
        || RunState == EGirlSaviorRunState::Recovery)
    {
        return EGirlSaviorDamageOutcome::Rejected;
    }
    const AActor* Source = Spec.Instigator.Get();
    if (IsActorProtected(Target)
        || (Source && (!Spec.bHasContact || Spec.Delivery != EGirlSaviorDamageDelivery::DirectProjectile)
            && IsActorProtected(*Source))
        || (Spec.bHasContact && CrossesSafeArea(Spec.Origin, Spec.Contact)))
    {
        return EGirlSaviorDamageOutcome::BlockedBySafeArea;
    }
    return RunState == EGirlSaviorRunState::Active ? EGirlSaviorDamageOutcome::Applied : EGirlSaviorDamageOutcome::Rejected;
}

bool AGirlSaviorCombatEncounter::CanEnemyEngage(const AActor& Source) const
{
    const auto* Enemy = Cast<AGirlSaviorEnemyCharacter>(&Source);
    if (Enemy && Enemy->Definition && Enemy->Definition->Role == EGirlSaviorEnemyRole::Burrower
        && Enemy->GetGameTimeSinceCreation() < .30f)
    {
        return false;
    }
    if (!(!bCheckpointCombatHeld && RunState == EGirlSaviorRunState::Active && Hero.IsValid() && IsValid(SafeArea)
        && Hero->IsLocallyControlled() && Hero->GetDamageReceiver()->IsAlive() && !IsActorProtected(Source)
        && !IsHeroProtected()
        && (!Enemy || !Enemy->Definition || !IsArenaElite(Enemy->Definition->Role)
            || Enemy->IsStonebreakerCapsuleInArena(Source.GetActorLocation()))
        && (!Enemy || (Enemy->IsInFixtureRoom(Source.GetActorLocation())
            && Enemy->IsInFixtureRoom(Hero->GetActorLocation())))))
    {
        return false;
    }
    if (!bWavesEnabled || !Enemy)
    {
        return true;
    }
    const FEnemyRecord* Record = LiveEnemies.Find(Enemy);
    if (!Record)
    {
        return false;
    }
    const AGirlSaviorCombatRoom* Room = FindRoomAt(Enemy->GetActorLocation());
    return IsRoomReachable(Room ? Room : Record->Room.Get(), CurrentRoom.Get());
}

bool AGirlSaviorCombatEncounter::TryAttachFeedbackPresenter(FCanPresentWarning WarningQuery)
{
    const auto* Presenter = Cast<AActor>(WarningQuery.GetUObject());
    if (PresenterWarningQuery.IsBound() || !IsValid(Presenter) || Presenter->GetWorld() != GetWorld())
    {
        return false;
    }
    PresenterWarningQuery = MoveTemp(WarningQuery);
    return true;
}

void AGirlSaviorCombatEncounter::DetachFeedback(const AActor& Presenter)
{
    if (PresenterWarningQuery.IsBoundToObject(&Presenter))
    {
        PresenterWarningQuery.Unbind();
    }
}

bool AGirlSaviorCombatEncounter::CanPresentCombatWarning() const
{
    return !PresenterWarningQuery.IsBound() || PresenterWarningQuery.Execute();
}

bool AGirlSaviorCombatEncounter::IsPresentationBoundsOffscreen(const FBox& Bounds) const
{
    using namespace GirlSaviorWaveSpatial;
    return bViewValid && ProjectLiveBounds(View, Bounds) == GirlSaviorWaveSpatial::EVisibility::Outside;
}

TArray<AGirlSaviorEnemyCharacter*> AGirlSaviorCombatEncounter::GetLivingEnemies() const
{
    TArray<AGirlSaviorEnemyCharacter*> Result;
    Result.Reserve(LiveEnemies.Num());
    for (const auto& Entry : LiveEnemies)
    {
        if (auto* Enemy = Entry.Key.Get())
        {
            Result.Add(Enemy);
        }
    }
    return Result;
}

AGirlSaviorCombatRoom* AGirlSaviorCombatEncounter::GetPhysicalHeroRoom() const
{
    return IsHeroProtected() ? nullptr : FindRoomAt(Hero->GetActorLocation());
}

bool AGirlSaviorCombatEncounter::TryFindTurretFloor(FVector& OutFloor) const
{
    const auto* Room = GetPhysicalHeroRoom();
    if (!Room)
    {
        return false;
    }
    const FVector Base = Hero->GetActorLocation() - FVector(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    FCollisionResponseParams Responses(ECR_Ignore);
    Responses.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
    Responses.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Block);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SupportTurretFloor), false, Hero.Get());
    FHitResult Hit;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Base + FVector(0, 0, 20), Base - FVector(0, 0, 130),
        ECC_Pawn, Params, Responses)
        || Hit.ImpactNormal.Z < 0.65 || IsPointInSafeArea(Hit.ImpactPoint)
        || FindRoomAt(Hit.ImpactPoint + FVector(0, 0, 5)) != Room)
    {
        return false;
    }
    OutFloor = Hit.ImpactPoint;
    return true;
}

TOptional<FGirlSaviorSupportTarget> AGirlSaviorCombatEncounter::FindClosestVisibleSupportTarget(
    const FGirlSaviorSupportTargetQuery& Query) const
{
    const auto* Room = GetPhysicalHeroRoom();
    if (RunState != EGirlSaviorRunState::Active || !bViewValid || !Room || !Hero->GetDamageReceiver()->IsAlive())
    {
        return {};
    }
    TOptional<FGirlSaviorSupportTarget> Best;
    double BestDistance = FMath::Square(Query.RangeCm);
    uint64 BestOrder = MAX_uint64;
    for (const auto& Entry : LiveEnemies)
    {
        AGirlSaviorEnemyCharacter* Enemy = Entry.Key.Get();
        if (!Enemy || !Entry.Value.bPublished || Entry.Value.bDeathProcessed || Query.Excluded.Contains(Entry.Key))
        {
            continue;
        }
        const auto* Receiver = Enemy->GetDamageReceiver();
        const auto* Capsule = Enemy->GetCapsuleComponent();
        const FVector Contact = Capsule->GetComponentLocation();
        const double Distance = FVector::DistSquared(Query.Origin, Contact);
        if (Distance > BestDistance || (Distance == BestDistance && Entry.Value.RegistrationOrder >= BestOrder)
            || !Receiver->IsAlive() || Receiver->ComputeResistedDamage(Query.Physical, Query.Magical) <= 0.0
            || FindRoomAt(Enemy->GetActorLocation()) != Room)
        {
            continue;
        }
        FGirlSaviorDamageSpec Admission;
        Admission.Origin = Query.Origin;
        Admission.Contact = Contact;
        Admission.bHasContact = true;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(SupportLineOfSight), false, Query.Source.Get());
        Params.AddIgnoredActor(Enemy);
        if (CheckDamageBoundary(*Enemy, Admission) != EGirlSaviorDamageOutcome::Applied
            || !CanTraverseCombatSegment(Query.Origin, Contact, 0.f)
            || GetWorld()->LineTraceTestByChannel(Query.Origin, Contact, GirlSaviorCombatChannels::Occluder, Params)
            || !IsBodyInView(Contact, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()))
        {
            continue;
        }
        Best = FGirlSaviorSupportTarget{Enemy, Contact};
        BestDistance = Distance;
        BestOrder = Entry.Value.RegistrationOrder;
    }
    return Best;
}

bool AGirlSaviorCombatEncounter::IsHeroProtected() const
{
    return !Hero.IsValid() || !IsValid(SafeArea) || !IsValid(SafeArea->SafeVolume)
        || !SafeArea->IsProtectionActive() || IsActorProtected(*Hero.Get());
}

bool AGirlSaviorCombatEncounter::IsActorProtected(const AActor& Actor) const
{
    const auto* Ward = GetActiveCampfireBoundary();
    return (IsValid(SafeArea) && IsValid(SafeArea->SafeVolume) && SafeArea->IsProtectionActive()
        && SafeArea->IntersectsCapsule(Actor)) || (Ward && Ward->IntersectsCapsule(Actor));
}

bool AGirlSaviorCombatEncounter::IsPointInSafeArea(const FVector& Point) const
{
    return CrossesSafeArea(Point, Point);
}

bool AGirlSaviorCombatEncounter::CrossesSafeArea(const FVector& Start, const FVector& End, float Radius) const
{
    const auto* Ward = GetActiveCampfireBoundary();
    return (IsValid(SafeArea) && IsValid(SafeArea->SafeVolume) && SafeArea->IsProtectionActive()
        && SafeArea->IntersectsSegment(Start, End, Radius)) || (Ward && Ward->IntersectsSegment(Start, End, Radius));
}

bool AGirlSaviorCombatEncounter::CrossesSafeAreaWithCapsule(const FVector& Start, const FVector& End,
    float Radius, float HalfHeight) const
{
    const auto Intersects = [&](const AGirlSaviorSafeArea& Area)
    {
        return Start == End ? Area.IntersectsCapsuleAt(Start, Radius, HalfHeight)
            : Area.IntersectsCapsuleSweep(Start, End, Radius, HalfHeight);
    };
    const auto* Ward = GetActiveCampfireBoundary();
    return (IsValid(SafeArea) && IsValid(SafeArea->SafeVolume) && SafeArea->IsProtectionActive()
        && Intersects(*SafeArea)) || (Ward && Intersects(*Ward));
}

const AGirlSaviorSafeArea* AGirlSaviorCombatEncounter::GetActiveCampfireBoundary() const
{
    const auto* Boundary = ActiveCampfireBoundary.Get();
    return Boundary && IsValid(Boundary->SafeVolume) && Boundary->IsProtectionActive() ? Boundary : nullptr;
}

TConstArrayView<TObjectPtr<AActor>> AGirlSaviorCombatEncounter::GetCampfireEgressAnchors() const
{
    const auto* Boundary = GetActiveCampfireBoundary();
    const auto* Campfire = Boundary && IsValid(ExpeditionRoute) ? ExpeditionRoute->FindCampfireByBoundary(*Boundary) : nullptr;
    return IsValid(Campfire)
        ? MakeArrayView(Campfire->EgressAnchors) : TConstArrayView<TObjectPtr<AActor>>();
}

void AGirlSaviorCombatEncounter::HandleCampfireProtectionChanged(AGirlSaviorSafeArea& Boundary, bool bActive)
{
    if (bActive)
    {
        if (&Boundary == SafeArea || !IsValid(Boundary.SafeVolume) || Boundary.GetWorld() != GetWorld()
            || !ActiveCampfireBoundary.IsExplicitlyNull())
        {
            return;
        }
        ActiveCampfireBoundary = &Boundary;
        Boundary.ConfigureForCombat();
        Boundary.SetProtectionActive(true);
        Boundary.RegisterPawn(Hero.Get());
        RevalidateReservationForCampfire();
    }
    else
    {
        if (ActiveCampfireBoundary.Get(true) != &Boundary)
        {
            return;
        }
        ActiveCampfireBoundary.Reset();
        Boundary.SetProtectionActive(false);
        if (RunState == EGirlSaviorRunState::Active)
        {
            RefreshHeroRoom();
        }
    }

    // Cancel callbacks can unregister their own attacks or projectiles.
    TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> EnemySnapshot;
    EnemySnapshot.Reserve(LiveEnemies.Num());
    for (const auto& Entry : LiveEnemies)
    {
        EnemySnapshot.Add(Entry.Key);
    }
    for (const auto& Entry : EnemySnapshot)
    {
        if (bActive && GetActiveCampfireBoundary() != &Boundary)
        {
            return;
        }
        auto* Enemy = Entry.Get();
        if (!Enemy)
        {
            continue;
        }
        auto* Attack = Enemy->GetAttackComponent();
        if (bActive)
        {
            const auto Cue = Attack->GetAttackCue();
            const bool bIntersectsCue = Cue.AttackId != 0 && (UsesMeleeSwipe(Cue.Role)
                ? Cue.FloorPolygon.ContainsByPredicate([&](const FVector& End)
                    { return Boundary.IntersectsSegment(Cue.Origin, End); })
                : Boundary.IntersectsSegment(Cue.Origin,
                    FVector(Cue.FloorEnd.X, Cue.FloorEnd.Y, Cue.Origin.Z), Cue.HalfWidth));
            if (IsHeroProtected() || Boundary.IntersectsCapsule(*Enemy) || bIntersectsCue)
            {
                Attack->CancelForTargetChange();
            }
        }
        if (Entry.IsValid())
        {
            if (auto* AI = Cast<AGirlSaviorEnemyAIController>(Enemy->GetController()))
            {
                AI->OnCampfireBoundaryChanged();
            }
        }
    }
    if (bActive && GetActiveCampfireBoundary() == &Boundary)
    {
        const auto Projectiles = LiveProjectiles;
        for (const auto& Entry : Projectiles)
        {
            if (GetActiveCampfireBoundary() != &Boundary)
            {
                return;
            }
            auto* Shot = Entry.Get();
            if (Shot && IsValid(Shot->CollisionSphere))
            {
                const FVector Center = Shot->CollisionSphere->GetComponentLocation();
                if (Boundary.IntersectsSegment(Center, Center, Shot->CollisionSphere->GetScaledSphereRadius()))
                {
                    Shot->Destroy();
                }
            }
        }
    }
}

void AGirlSaviorCombatEncounter::StopCampfire()
{
    if (IsValid(ExpeditionRoute))
    {
        ExpeditionRoute->StopCampfire();
    }
    if (auto* Boundary = ActiveCampfireBoundary.Get())
    {
        HandleCampfireProtectionChanged(*Boundary, false);
    }
    ActiveCampfireBoundary.Reset();
}

void AGirlSaviorCombatEncounter::CaptureView()
{
    const auto* Controller = Cast<APlayerController>(Hero->GetController());
    const auto* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
    FViewport* Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->Viewport : nullptr;
    bViewValid = Viewport && LocalPlayer->GetProjectionData(Viewport, View)
        && View.GetConstrainedViewRect().Width() > 0 && View.GetConstrainedViewRect().Height() > 0;
    ViewOrigin = bViewValid ? View.ViewOrigin : FVector::ZeroVector;
}

// A warned floor patch needs a sample inside the constrained view with a clear camera ray.
bool AGirlSaviorCombatEncounter::IsWarningVisible(TConstArrayView<FVector> FloorPolygon) const
{
    for (const FVector& Point : FloorPolygon)
    {
        FVector2D Pixel;
        if (ProjectIntoView(Point + FVector(0, 0, 3), Pixel, true))
        {
            return true;
        }
    }
    return false;
}

bool AGirlSaviorCombatEncounter::ProjectIntoView(const FVector& Point, FVector2D& Pixel, bool bRequireClearRay) const
{
    if (!bViewValid)
    {
        return false;
    }
    const FIntRect& Rect = View.GetConstrainedViewRect();
    return FSceneView::ProjectWorldToScreen(Point, Rect, View.ComputeViewProjectionMatrix(), Pixel)
        && Pixel.X >= Rect.Min.X && Pixel.X < Rect.Max.X && Pixel.Y >= Rect.Min.Y && Pixel.Y < Rect.Max.Y
        && (!bRequireClearRay
            || !GetWorld()->LineTraceTestByChannel(ViewOrigin, Point, GirlSaviorCombatChannels::Occluder));
}

bool AGirlSaviorCombatEncounter::IsBodyInView(const FVector& Center, float Radius, float HalfHeight) const
{
    FVector2D Pixel;
    for (const FVector& Offset : {FVector::ZeroVector, FVector(Radius, 0, 0), FVector(-Radius, 0, 0),
        FVector(0, Radius, 0), FVector(0, -Radius, 0), FVector(0, 0, HalfHeight), FVector(0, 0, -HalfHeight)})
    {
        if (ProjectIntoView(Center + Offset, Pixel, true))
        {
            return true;
        }
    }
    return false;
}

bool AGirlSaviorCombatEncounter::IsEliteWarningVisible(TConstArrayView<FVector> SegmentEndpoints) const
{
    constexpr double MinimumVisiblePixels = 32.0;
    const FVector Offset(0, 0, 3);
    double VisiblePixels = 0.0;
    for (int32 EndIndex = 1; EndIndex < SegmentEndpoints.Num(); EndIndex += 2)
    {
        const FVector From = SegmentEndpoints[EndIndex - 1] + Offset;
        const FVector To = SegmentEndpoints[EndIndex] + Offset;
        const FVector Midpoint = FMath::Lerp(From, To, 0.5);
        FVector2D FromPixel;
        FVector2D MidPixel;
        FVector2D ToPixel;
        if (ProjectIntoView(Midpoint, MidPixel, true))
        {
            if (ProjectIntoView(From, FromPixel, true))
            {
                VisiblePixels += FVector2D::Distance(FromPixel, MidPixel);
            }
            if (ProjectIntoView(To, ToPixel, true))
            {
                VisiblePixels += FVector2D::Distance(MidPixel, ToPixel);
            }
            if (VisiblePixels >= MinimumVisiblePixels)
            {
                return true;
            }
        }
    }
    return false;
}

// Require a continuous visible section, including the edges of a stripe at one sample.
bool AGirlSaviorCombatEncounter::IsStraightWarningVisible(
    const FVector& Start, const FVector& End, float StripeHalfWidth) const
{
    const FVector Edge = FVector::CrossProduct(FVector::UpVector, (End - Start).GetSafeNormal2D()) * StripeHalfWidth;
    FVector2D PreviousPixel = FVector2D::ZeroVector;
    bool bPreviousVisible = false;
    bool bPreviousEdgesVisible = false;
    for (int32 Index = 0; Index <= 4; ++Index)
    {
        const FVector Point = FMath::Lerp(Start, End, Index * 0.25) + FVector(0, 0, 3);
        FVector2D Pixel;
        FVector2D EdgePixel;
        const bool bVisible = ProjectIntoView(Point, Pixel, true);
        const bool bEdgesVisible = bVisible && (StripeHalfWidth <= 0.f
            || (ProjectIntoView(Point - Edge, EdgePixel, true) && ProjectIntoView(Point + Edge, EdgePixel, true)));
        if (bVisible && bPreviousVisible && (bEdgesVisible || bPreviousEdgesVisible)
            && FVector2D::DistSquared(PreviousPixel, Pixel) >= FMath::Square(24.0))
        {
            return true;
        }
        if (bVisible)
        {
            PreviousPixel = Pixel;
        }
        bPreviousVisible = bVisible;
        bPreviousEdgesVisible = bEdgesVisible;
    }
    return false;
}

int64 AGirlSaviorCombatEncounter::AllocateAttackId()
{
    return ++LastAttackId;
}

bool AGirlSaviorCombatEncounter::TryAcquireDangerousAttack(int64 AttackId, UObject& Holder)
{
    if (RunState != EGirlSaviorRunState::Active || AttackId <= 0 || HasDangerousAttack() || !IsValid(&Holder))
    {
        return false;
    }
    DangerousAttackId = AttackId;
    DangerousAttackHolder = &Holder;
    UE_LOG(LogGirlSaviorEncounter, Log, TEXT("Dangerous attack %lld acquired by %s."), AttackId, *Holder.GetName());
    return true;
}

bool AGirlSaviorCombatEncounter::TransferDangerousAttack(int64 AttackId, const UObject& Holder, UObject& NewHolder)
{
    if (RunState != EGirlSaviorRunState::Active || AttackId <= 0 || DangerousAttackId != AttackId
        || !DangerousAttackHolder.HasSameIndexAndSerialNumber(TWeakObjectPtr<const UObject>(&Holder))
        || !IsValid(&NewHolder))
    {
        return false;
    }
    DangerousAttackHolder = &NewHolder;
    UE_LOG(LogGirlSaviorEncounter, Log, TEXT("Dangerous attack %lld transferred to %s."), AttackId, *NewHolder.GetName());
    return true;
}

void AGirlSaviorCombatEncounter::ReleaseDangerousAttack(int64 AttackId, const UObject& Holder)
{
    // Compare weak object identity even if the holder is already being destroyed.
    if (AttackId > 0 && DangerousAttackId == AttackId
        && DangerousAttackHolder.HasSameIndexAndSerialNumber(TWeakObjectPtr<const UObject>(&Holder)))
    {
        DangerousAttackId = 0;
        DangerousAttackHolder.Reset();
        UE_LOG(LogGirlSaviorEncounter, Log, TEXT("Dangerous attack %lld released by %s."), AttackId, *Holder.GetName());
    }
}

void AGirlSaviorCombatEncounter::UnregisterEnemy(AGirlSaviorEnemyCharacter* Enemy)
{
    if (Enemy && Reservation && Reservation->Summoner.Get() == Enemy)
    {
        CancelReservation(TEXT("summoner-removed"));
    }
    FEnemyRecord Removed;
    if (Enemy && LiveEnemies.RemoveAndCopyValue(Enemy, Removed))
    {
        if (const auto* Route = GetBoundExpeditionRoute(); Route && !GetWorld()->bIsTearingDown
            && (RunState == EGirlSaviorRunState::Waiting || RunState == EGirlSaviorRunState::Active)
            && Route->IsRequiredEnemy(*Enemy))
        {
            bRequiredEnemyRemoved = true;
        }
        if (SupportRun)
        {
            SupportRun->ForgetEnemy(*Enemy);
        }
        if (Removed.bPublished)
        {
            OnEnemyRemoved.Broadcast(Enemy);
        }
    }
}

TOptional<FGirlSaviorHeroLevelView> AGirlSaviorCombatEncounter::GetExperienceView() const
{
    return RunExperience.IsActive() ? TOptional<FGirlSaviorHeroLevelView>(RunExperience.GetLevelView()) : TOptional<FGirlSaviorHeroLevelView>();
}

void AGirlSaviorCombatEncounter::AwardCreditedEnemyExperience(EGirlSaviorEnemyRole EnemyRole, const FText& AuthoredName)
{
    FText EnemyName = AuthoredName;
    if (EnemyName.IsEmpty())
    {
        switch (EnemyRole)
        {
        case EGirlSaviorEnemyRole::Burrower: EnemyName = LOCTEXT("ExperienceBurrower", "Подкопник"); break;
        case EGirlSaviorEnemyRole::Summoner: EnemyName = LOCTEXT("ExperienceSummoner", "Призыватель"); break;
        case EGirlSaviorEnemyRole::Shieldbearer: EnemyName = LOCTEXT("ExperienceShieldbearer", "Щитоносец"); break;
        case EGirlSaviorEnemyRole::Pursuer: EnemyName = LOCTEXT("ExperiencePursuer", "Преследователь"); break;
        case EGirlSaviorEnemyRole::Shooter: EnemyName = LOCTEXT("ExperienceShooter", "Стрелок"); break;
        case EGirlSaviorEnemyRole::Charger: EnemyName = LOCTEXT("ExperienceCharger", "Таранщик"); break;
        case EGirlSaviorEnemyRole::RiftWeaver: EnemyName = LOCTEXT("ExperienceWeaver", "Ткач разломов"); break;
        case EGirlSaviorEnemyRole::Stonebreaker: EnemyName = LOCTEXT("ExperienceStonebreaker", "Камнелом"); break;
        }
    }
    if (const auto Award = RunExperience.TryAwardEnemy(EnemyName))
    {
        OnExperienceAwarded.Broadcast(Award.GetValue());
    }
}

void AGirlSaviorCombatEncounter::TryAwardCompletedObjectiveExperience()
{
    const auto* Route = GetBoundExpeditionRoute();
    if ((RunState == EGirlSaviorRunState::Active || RunState == EGirlSaviorRunState::ExtractionSavePending)
        && Route && Route->IsObjectiveComplete())
    {
        if (const auto Award = RunExperience.TryAwardObjective())
        {
            OnExperienceAwarded.Broadcast(Award.GetValue());
        }
    }
}

void AGirlSaviorCombatEncounter::NotifyEnemyKilled(AGirlSaviorEnemyCharacter& Enemy, const FGirlSaviorDamageResult& Result)
{
    FEnemyRecord* Record = LiveEnemies.Find(&Enemy);
    if (RunState != EGirlSaviorRunState::Active || !Record || Record->bDeathProcessed
        || Result.Outcome != EGirlSaviorDamageOutcome::Applied || !Result.bKilled || Enemy.GetDamageReceiver()->IsAlive())
    {
        return;
    }

    Record->bDeathProcessed = true;
    if (!Record->AuthoredSourceId.IsNone())
    {
        DefeatedCheckpointSources.Add(Record->AuthoredSourceId, Record->LootRoomId);
    }
    const FName LootRoomId = Record->LootRoomId;
    const EGirlSaviorEnemyRole EnemyRole = Record->Role;
    const bool bCredited = Result.Spec.SourceFaction == EGirlSaviorFaction::Hero;
    if (auto* Route = GetBoundExpeditionRoute())
    {
        if (auto* Challenge = Route->SideChallenges.FindByPredicate([&](const auto& Row) { return Row.Guardian.Get() == &Enemy; }))
        {
            if (bCredited && Challenge->TryResolve(*ExpeditionLoot))
            {
                Route->PendingSideCheckpointRoom = Challenge->RoomId;
                if (Challenge->Role == TEXT("SpurElite") && Enemy.IsRiftWeaver())
                {
                    RollEliteUpgradeReward(CampRunId, Challenge->RoomId, LOCTEXT("SideWeaver", "Ткач разломов"));
                }
                AwardCreditedEnemyExperience(EnemyRole);
                OnEnemyKillCredited.Broadcast(LootRoomId, EnemyRole, Result);
            }
            return;
        }
        if (Route->IsMarkedHuntTarget(Enemy))
        {
            FGirlSaviorHuntLootCommits Commits;
            if (!bCredited || !Hero.IsValid() || !Hero->GetDamageReceiver()->IsAlive()
                || !Route->CanCompleteHuntTargetKill(Enemy)
                || ExpeditionLoot->TryCommitHuntAwards(CampRunId, Route->GetHuntTargetInstanceId(), Commits)
                    != EGirlSaviorHuntAwardResult::Applied)
            {
                bRequiredEnemyRemoved = true;
                return;
            }
            // The route and the bag agree before any reward observers run.
            Route->ApplyCommittedHuntTargetKill();
            AwardCreditedEnemyExperience(EnemyRole, Route->GetHuntTargetDisplayName());
            TryAwardCompletedObjectiveExperience();
            RollEliteUpgradeReward(CampRunId, Route->GetHuntTargetInstanceId(), Route->GetHuntTargetDisplayName());
            ExpeditionLoot->PublishHuntAwards(Commits);
            OnEnemyKillCredited.Broadcast(LootRoomId, EnemyRole, Result);
            return;
        }
    }
    if (bCredited)
    {
        AwardCreditedEnemyExperience(EnemyRole);
    }
    if (auto* Route = GetBoundExpeditionRoute())
    {
        Route->NotifyRequiredEnemyKilled(Enemy);
    }
    if (bCredited)
    {
        ExpeditionLoot->RecordCreditedOrdinaryKill(LootRoomId, EnemyRole);
        OnEnemyKillCredited.Broadcast(LootRoomId, EnemyRole, Result);
    }
}

// Forward committed weapon hits on living registered enemies to support.
void AGirlSaviorCombatEncounter::NotifyHeroWeaponDamage(AActor* HitActor, const FGirlSaviorDamageResult& Result)
{
    auto* Enemy = Cast<AGirlSaviorEnemyCharacter>(HitActor);
    if (SupportRun && RunState == EGirlSaviorRunState::Active && IsValid(Enemy) && LiveEnemies.Contains(Enemy))
    {
        SupportRun->NotifyHeroWeaponDamage(*Enemy, Result);
    }
}

bool AGirlSaviorCombatEncounter::RegisterProjectile(AGirlSaviorTestProjectile* Projectile)
{
    if (RunState != EGirlSaviorRunState::Active || !IsValid(Projectile))
    {
        return false;
    }
    LiveProjectiles.Add(Projectile);
    OnProjectileRegistered.Broadcast(*Projectile);
    return IsValid(Projectile) && LiveProjectiles.Contains(Projectile);
}

void AGirlSaviorCombatEncounter::UnregisterProjectile(AGirlSaviorTestProjectile* Projectile)
{
    LiveProjectiles.Remove(Projectile);
}

void AGirlSaviorCombatEncounter::OnHeroDied(const FGirlSaviorDamageResult& Result)
{
    if (RunState == EGirlSaviorRunState::Active)
    {
        DefeatResult = Result;
        if (auto* Route = GetBoundExpeditionRoute())
        {
            if (bCampOrigin)
            {
                FText Error;
                TryFinishExpedition(EGirlSaviorExpeditionEnding::Defeated, Error);
                return;
            }
            Route->FinalizeOutcome(EGirlSaviorExpeditionEnding::Defeated, 0);
        }
        CloseRun(EGirlSaviorRunState::Defeated);
    }
}

// Freeze combat immediately. Projectile removal waits for the dispatch frame to finish.
void AGirlSaviorCombatEncounter::CloseRun(EGirlSaviorRunState TerminalState)
{
    if (RunState != EGirlSaviorRunState::Active
        && !(TerminalState == EGirlSaviorRunState::Recovery && RunState == EGirlSaviorRunState::Waiting))
    {
        return;
    }
    RunState = TerminalState;
    CloseExpeditionUpgrades();
    StopCampfire();
    ExpeditionLoot->ResetRun();
    ExpeditionLootWeaponTable = nullptr;
    if (SupportRun)
    {
        SupportRun->CloseDispatch();
    }
    CancelReservation(TEXT("terminal"));
    DangerousAttackId = 0;
    DangerousAttackHolder.Reset();
    OutcomeVisibleAt = GetWorld()->GetTimeSeconds() + (TerminalState == EGirlSaviorRunState::Defeated ? 1.25 : 0.0);
    if (AGirlSaviorCharacter* BoundPawn = Hero.Get())
    {
        if (auto* Controller = Cast<AGirlSaviorPlayerController>(BoundPawn->GetController()))
        {
            Controller->SetGameplayInputAvailable(false);
            Controller->RemoveWeaponInput();
            Controller->RemoveExpeditionInteractionInput();
        }
        BoundPawn->GetCharacterMovement()->DisableMovement();
    }
    const auto Enemies = MoveTemp(LiveEnemies);
    LiveEnemies.Reset();
    for (const auto& Entry : Enemies)
    {
        if (AGirlSaviorEnemyCharacter* Enemy = Entry.Key.Get())
        {
            Enemy->StopForEncounter();
            Enemy->SetActorEnableCollision(false);
            PendingRetirements.Add(Enemy);
            if (Entry.Value.bPublished)
            {
                OnEnemyRemoved.Broadcast(Enemy);
            }
        }
    }
    bCleanupPending = true;
    OnRunStateChanged.Broadcast(RunState);
    UE_LOG(LogGirlSaviorEncounter, Display, TEXT("First fight ended (%s)."),
        TerminalState == EGirlSaviorRunState::Defeated ? TEXT("defeat")
            : (TerminalState == EGirlSaviorRunState::Recovery ? TEXT("recovery") : TEXT("success")));
}

// Publish the diagnostic only after releasing the partial setup and recording trusted recovery.
void AGirlSaviorCombatEncounter::EnterCampRecovery(AController* LocalController, const FText& Message)
{
    if (bPassageEncounter)
    {
        RecoveryMessage = Message;
        UE_LOG(LogGirlSaviorEncounter, Warning, TEXT("Passage recovery run=%s reason=%s"), *CampRunId.ToString(), *Message.ToString());
        ClearCheckpointRuntime();
        if (bInitialized)
        {
            RunState = EGirlSaviorRunState::Recovery;
            bCheckpointCombatHeld = true;
            CancelReservation(TEXT("passage-recovery"));
            for (const auto& Entry : LiveEnemies)
            {
                if (auto* Enemy = Entry.Key.Get()) { Enemy->StopForEncounter(); }
            }
            UnbindHero();
            OnRunStateChanged.Broadcast(RunState);
        }
        if (auto* Controller = Cast<AGirlSaviorCampPlayerController>(LocalController)) Controller->RecoverPassageToMenu();
        return;
    }
    ClearCheckpointRuntime();
    CloseExpeditionUpgrades();
    RecoveryMessage = Message.IsEmpty() ? LOCTEXT("LaunchFailed", "Не удалось запустить вылазку.") : Message;
    if (auto* Session = GetExpeditionSession(); Session && CampRunId.IsValid())
    {
        Session->EnterRecovery(*GetWorld(), CampRunId, RecoveryMessage);
    }
    if (auto* Controller = Cast<AGirlSaviorPlayerController>(LocalController))
    {
        Controller->SetGameplayInputAvailable(false);
        if (auto* CurrentPawn = Cast<ACharacter>(Controller->GetPawn()))
        {
            CurrentPawn->GetCharacterMovement()->DisableMovement();
        }
    }
    if (SupportRun)
    {
        SupportRun->CloseDispatch();
    }
    StopCampfire();
    UnbindHero();
    PendingGeneratedLaunch = {};
    LayoutMaterializer.Reset();
    CloseRun(EGirlSaviorRunState::Recovery);
}

UGirlSaviorExpeditionSessionSubsystem* AGirlSaviorCombatEncounter::GetExpeditionSession() const
{
    return UGameInstance::GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>(GetGameInstance());
}

bool AGirlSaviorCombatEncounter::IsOutcomeVisible() const
{
    return (RunState == EGirlSaviorRunState::ExtractionSavePending && GetWorld()->GetTimeSeconds() >= OutcomeVisibleAt)
        || ((RunState == EGirlSaviorRunState::Defeated || RunState == EGirlSaviorRunState::Succeeded
        || RunState == EGirlSaviorRunState::Recovery)
        && GetWorld()->GetTimeSeconds() >= OutcomeVisibleAt);
}

bool AGirlSaviorCombatEncounter::IsWaitingForAutomaticCampReturn() const
{
    const auto* Session = GetExpeditionSession();
    return !bPassageEncounter && bSettlementRouteBound && (RunState == EGirlSaviorRunState::Succeeded || RunState == EGirlSaviorRunState::Defeated)
        && (!bAutomaticCampReturnAttempted || (Session && Session->IsReturnPendingFrom(*GetWorld())));
}

bool AGirlSaviorCombatEncounter::Retry()
{
    if (!CanRetry())
    {
        return false;
    }
    bRetryRequested = true;
    UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
    return true;
}

bool AGirlSaviorCombatEncounter::CanRetry() const
{
    return !bPassageEncounter && !bCampOrigin && !bRequiresCampLaunch && !bRetryRequested && IsOutcomeVisible();
}

// Only the trusted route instance can return to its recorded Camp.
bool AGirlSaviorCombatEncounter::CanReturnToCamp() const
{
    const auto* Session = GetExpeditionSession();
    return !bPassageEncounter && bCampOrigin && RunState != EGirlSaviorRunState::ExtractionSavePending
        && IsOutcomeVisible() && Session && Session->CanReturn(*GetWorld());
}

bool AGirlSaviorCombatEncounter::ReturnToCamp(FText& OutError)
{
    auto* Session = GetExpeditionSession();
    if (!CanReturnToCamp() || !Session)
    {
        OutError = LOCTEXT("ReturnUnavailable", "Возвращение в лагерь недоступно.");
        return false;
    }
    return Session->RequestReturn(*GetWorld(), OutError);
}

void AGirlSaviorCombatEncounter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearCheckpointRuntime();
    CloseExpeditionUpgrades();
    StopCampfire();
    ReleaseExtractionPause();
    CancelReservation(TEXT("end-play"));
    UnbindHero();
    if (bPassageEncounter)
    {
        const auto Projectiles = MoveTemp(LiveProjectiles);
        const auto Enemies = MoveTemp(LiveEnemies);
        for (const auto& Entry : Projectiles)
        {
            if (auto* Projectile = Entry.Get()) { Projectile->Destroy(); }
        }
        for (const auto& Entry : Enemies)
        {
            if (auto* Enemy = Entry.Key.Get())
            {
                Enemy->StopForEncounter();
                Enemy->Destroy();
            }
        }
    }
    LiveProjectiles.Reset();
    LiveEnemies.Reset();
    PendingRetirements.Reset();
    CurrentRoom.Reset();
    RouteDoors.Reset();
    ServedIntroductions.Reset();
    FiniteEncounterSpawnedMembers.Reset();
    LastOutsideApproach.Reset();
    LastCommittedGroupTime.Reset();
    DangerousAttackId = 0;
    DangerousAttackHolder.Reset();
    PendingGeneratedLaunch = {};
    LayoutMaterializer.Reset();
    Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
