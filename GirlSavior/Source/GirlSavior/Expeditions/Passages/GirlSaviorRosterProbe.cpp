#if WITH_EDITOR || UE_BUILD_DEVELOPMENT

#include "Algo/Find.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif
#include "Camp/GirlSaviorCampInteractable.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Engine/LatentActionManager.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "RHIStats.h"
#include "DynamicRHI.h"
#include "TimerManager.h"
#include "UObject/UObjectArray.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Expeditions/Puzzles/GirlSaviorShootingGallery.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlate.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"

#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/Traps/GirlSaviorBoulderDimensions.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Expeditions/Traps/GirlSaviorSlipDimensions.h"
#include "Expeditions/Traps/GirlSaviorSlimeVisuals.h"
#include "Expeditions/Puzzles/MagicShootingGallery.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Passages/GirlSaviorPassageProbeInput.h"
#include "Expeditions/Passages/GirlSaviorEntranceRoster.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/Loot/GirlSaviorFinalReward.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "InputAction.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "Save/GirlSaviorVisitRoute.h"

DEFINE_LOG_CATEGORY_STATIC(LogPassage60, Log, All);

namespace
{
bool ExitRosterProbe(bool bPass, const TCHAR* Reason)
{
    UE_LOG(LogPassage60, Display, TEXT("PASSAGE60 RESULT %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), Reason);
    FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("Passage60Walk"));
    return false;
}


// The probe walks the gallery. Stage only at interaction points within an admitted route.
using GirlSavior::Passage::Probe::StageAt;
using GirlSavior::Passage::Probe::MoveAlong;

struct FRosterCase
{
    const TCHAR* Name;
    const TCHAR* Mission;
    bool bReplay = false;
};

constexpr FRosterCase RosterCases[] = {
    {TEXT("Gathering"), TEXT("ResourceGathering.Weapon")},
    {TEXT("Liora"), TEXT("Rescue.Liora")},
    {TEXT("Hunt"), TEXT("Hunt.Stonebreaker")},
    {TEXT("Recon"), TEXT("Reconnaissance.Borderland")},
    {TEXT("Borderland"), TEXT("ResourceGathering.Borderland")},
    {TEXT("Vault"), TEXT("WeaponSearch.Shotgun")},
    {TEXT("Guardroom"), TEXT("WeaponSearch.AssaultRifle")},
    {TEXT("VaultReplay"), TEXT("WeaponSearch.Shotgun"), true},
    {TEXT("GuardroomReplay"), TEXT("WeaponSearch.AssaultRifle"), true},
    {TEXT("Ida"), TEXT("Rescue.Ida")},
    {TEXT("Saira"), TEXT("Rescue.Saira")},
};

bool IsRightAnnex(const FVector& Local)
{
    return Local.Y > 1200. && FMath::Abs(Local.X) < 900.;
}

bool IsLeftAnnex(const FVector& Local)
{
    return Local.X > 1200. && FMath::Abs(Local.Y) < 900.;
}

#include "GirlSaviorGalleryAcceptance.inl"
#include "GirlSaviorSoakAcceptance.inl"
#include "GirlSaviorVisitAcceptance.inl"

void PressRosterConfirm()
{
    auto& Slate = FSlateApplication::Get();
    const FKeyEvent Key(EKeys::Enter, Slate.GetModifierKeys(), 0, false, 0, 0);
    Slate.ProcessKeyDownEvent(Key);
    Slate.ProcessKeyUpEvent(Key);
}

class FRosterWalk
{
public:
    FRosterWalk(const FRosterCase& InScenario, bool bInDeath, bool bInLocked, bool bInComplete, bool bInFinal)
        : Scenario(InScenario), bDeath(bInDeath), bLocked(bInLocked), bComplete(bInComplete), bFinal(bInFinal) {}

    int32 CyclesLeft = 1;
    TSharedPtr<FPassageSoak> Soak;
    FGalleryDoorAcceptance GalleryAcceptance;
    bool bMenuPressed = false;
    bool bSetupDone = false;
    bool bReversing = false;
    bool bFinishingSoakLeg = false;
    double SoakSettleAt = 0.;
    uint64 CollectAfterFrame = 0;
    const bool bMenuStart = FParse::Param(FCommandLine::Get(), TEXT("Passage62Menu"));
    bool bPreviewMenuSeen = false;
    bool bSimulatedEarlyContinue = false;
    const bool bGalleryCheck = FParse::Param(FCommandLine::Get(), TEXT("Passage62Gallery"));

    static void StartSoakLeg(const TSharedPtr<FPassageSoak>& Session)
    {
        const bool bDelivery = Session->Leg >= 0 && Session->Leg % 5 == 3;
        const auto Next = MakeShared<FRosterWalk>(RosterCases[Session->ScenarioIndex()], false, false, bDelivery, bDelivery);
        Next->Soak = Session;
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Next](float) { return Next->Tick(); }));
    }

    bool Observe(UWorld& World, const FString& Label, bool bImmediate = false)
    {
        if (bMeasure || Soak) return true;
        if (bImmediate)
        {
            LastView = Label;
            ReadyAt = 0.;
        }
        if (LastView != Label)
        {
            LastView = Label;
            ReadyAt = FPlatformTime::Seconds() + .55;
            return false;
        }
        if (FPlatformTime::Seconds() < ReadyAt || FScreenshotRequest::IsScreenshotRequested()) return false;
        if (!FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("NullRHI")) || Captured.Contains(Label)) return true;
        Captured.Add(Label);
        const FString Output = FPaths::ProjectSavedDir() / TEXT("Passage60");
        IFileManager::Get().MakeDirectory(*Output, true);
        const FString File = FPaths::ConvertRelativePathToFull(Output / (Label + TEXT(".png")));
        UE_LOG(LogPassage60, Display, TEXT("view=%s file=%s"), *Label, *File);
        if (World.WorldType == EWorldType::PIE)
        {
            const auto View = World.GetGameViewport()->GetGameViewportWidget();
            TArray<FColor> Pixels;
            FIntVector Size = FIntVector::ZeroValue;
            if (!View || !FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size)
                || Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
                return Finish(false, TEXT("PIE viewport"));
            for (auto& Pixel : Pixels) Pixel.A = 255;
            TArray64<uint8> Encoded;
            FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Encoded);
            if (Encoded.IsEmpty() || !FFileHelper::SaveArrayToFile(Encoded, *File)) return Finish(false, TEXT("Capture"));
        }
        else FScreenshotRequest::RequestScreenshot(File, true, false);
        return false;
    }

    bool Tick()
    {
        if (FPlatformTime::Seconds() > StartedAt + 180.)
            return Finish(false, TEXT("timeout; see last position sample"));
        if (!GEngine || !FSlateApplication::IsInitialized()) return true;
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            auto* World = Context.World();
            if (World && World->IsGameWorld() && World->GetName().EndsWith(TEXT("MainMenu")) && !World->bIsTearingDown)
            {
                if (!bMenuStart) return Finish(false, TEXT("unexpected recovery"));
                int32 Tier = 0;
                if (FParse::Param(FCommandLine::Get(), TEXT("Puzzle69Manual"))) { bPreviewMenuSeen = true; }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage68Boulder"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Boulder68Manual")))
                {
                    bPreviewMenuSeen = true;
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage67Duck"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Duck67Manual")))
                {
                    bPreviewMenuSeen = true;
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage66Slip"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Slip66Manual")))
                {
                    bPreviewMenuSeen = true;
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage65Slime"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Slime65Manual")))
                {
                    bPreviewMenuSeen = true;
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage64Floor"))
                    && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source"))
                    && FParse::Value(FCommandLine::Get(), TEXT("Floor64Preview="), Tier)
                    && Tier >= 1 && Tier <= 3)
                {
                    bPreviewMenuSeen = true;
                    if (!bSimulatedEarlyContinue && World->GetTimeSeconds() > .5
                        && FParse::Param(FCommandLine::Get(), TEXT("Floor64EarlyContinue")))
                    {
                        bSimulatedEarlyContinue = true;
                        PressRosterConfirm();
                        continue;
                    }
                }
                if (!bMenuPressed && World->GetTimeSeconds() > 1. && Observe(*World, TEXT("00MainMenu")))
                {
                    UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 MainMenu confirm"));
                    bMenuPressed = true;
                    PressRosterConfirm();
                }
                continue;
            }
            if (!World || !World->IsGameWorld() || !World->GetName().EndsWith(TEXT("SeamlessWorld"))
                || World->bIsTearingDown || !World->HasBegunPlay()) continue;
            auto* Instance = World->GetGameInstance();
            auto* Save = Instance ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            auto* Transition = World->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>();
            auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
            auto* Pawn = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
            if (Save && Save->UsesIsolatedCampaignStorage() && Transition && Pawn)
            {
                // Manual preview can leave the menu before the automated Enter fires.
                if (bMenuStart && !bMenuPressed && !bPreviewMenuSeen) return Finish(false, TEXT("bypassed MainMenu"));
                if (bPreviewMenuSeen && !bMenuPressed)
                {
                    UE_LOG(LogPassage60, Display, TEXT("Trap preview accepted early menu Continue"));
                    bMenuPressed = true;
                }
                RunningTransition = Transition;
                return Advance(*World, *Save, *Transition, *Controller, *Pawn);
            }
        }
        return true;
    }

private:
    enum class EPhase { Camp, Spine, Approach, Cross, Outbound, Early, Publish, Inbound, Preparation, Prepared };
    EPhase Phase = EPhase::Camp;
    const FRosterCase Scenario;
    const bool bDeath;
    const bool bLocked;
    const bool bComplete;
    const bool bFinal;
    FName CompletedObjective;
    TSet<FName> TriggeredSources;
    const double StartedAt = FPlatformTime::Seconds();
    double ReadyAt = 0.;
    double NextSampleAt = 0.;
    double AtThresholdSince = 0.;
    FString LastView;
    TSet<FString> Captured;
    FTransform CampFrame = FTransform::Identity;
    TArray<FVector> AnnexWaypoints;
    int32 NextAnnexWaypoint = 0;
    double NextCampConfirmAt = 0.;
    FGuid CampaignId;
    FGirlSaviorVisitKey PriorVisit;
    FGirlSaviorVisitKey Visit;
    FString PriorRoute;
    TMap<FName, FString> DormantDigests;
    TMap<FName, int32> Warehouse;
    int64 BaseGeneration = 0;
    int32 BaseReturns = 0;
    bool bReturnCentered = false;
    bool bObservedAdmission = false;
    bool bStagedDefense = false;
    bool bEquipped = false;
    FName PriorMaterial;
    const bool bTakeOne = FParse::Param(FCommandLine::Get(), TEXT("Passage60TakeOne"));
    const bool bEquip = FParse::Param(FCommandLine::Get(), TEXT("Passage60Equip"));
    const bool bPrepare = FParse::Param(FCommandLine::Get(), TEXT("Passage60Prepare"));
    double ResumeCharge = 0.;
    const bool bPartial = FParse::Param(FCommandLine::Get(), TEXT("Passage60Partial"));
    const bool bStopInDefense = FParse::Param(FCommandLine::Get(), TEXT("Passage60StopDefense"));
    bool bCrossedCampPlane = false;

    const bool bMeasure = FParse::Param(FCommandLine::Get(), TEXT("Passage61Measure"));
    const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("Passage61Capture"));
    const bool bFast = FParse::Param(FCommandLine::Get(), TEXT("Passage61Fast"));
    const bool bReverse = FParse::Param(FCommandLine::Get(), TEXT("Passage61Reverse"));
    const bool bControl = FParse::Param(FCommandLine::Get(), TEXT("Passage61Control"));
    const bool bReject = FParse::Param(FCommandLine::Get(), TEXT("Passage61Reject"));
    const bool bDelay = FParse::Param(FCommandLine::Get(), TEXT("Passage61Delay"));
    TWeakObjectPtr<UGirlSaviorExpeditionTransitionSubsystem> RunningTransition;
    double ReturnStableAt = 0.;
    double DelayUntil = 0.;
    double LastPassageDistance = 0.;
    int32 ReverseLeg = 0;
    int32 DashStarts[2] = {};
    bool bControlReturn = false;
    bool bSawFailure = false;
    bool bDashHeld = false;
    bool bWasDashing = false;

    bool Finish(bool bPass, const TCHAR* Reason)
    {
        if (auto* Transition = RunningTransition.Get(); Transition && !Transition->FlushPassageMetrics())
            return ExitRosterProbe(false, TEXT("frame capture write failed"));
        if (bPass && bFast && !bReject && (!DashStarts[0] || !DashStarts[1]))
            return ExitRosterProbe(false, TEXT("dash was not observed on both gallery legs"));
        return ExitRosterProbe(bPass, Reason);
    }

    bool DepositIsEmpty(const FGirlSaviorCampaignState& State) const
    {
        const auto* Row = State.Visits.FindReceipt(Visit.RunId, Visit.Number, EGirlSaviorVisitEvent::Suspend);
        return Row && Row->Materials.IsEmpty() && Row->DeliveredRequest.IsNone();
    }

    bool CampReturnSettled(double Now)
    {
        if (!bMeasure && !bCapture) return true;
        if (ReturnStableAt == 0.) ReturnStableAt = Now + .6;
        return Now >= ReturnStableAt;
    }

    bool RequestCapture(const FString& Label)
    {
        if (bMeasure || !FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("NullRHI"))
            || FScreenshotRequest::IsScreenshotRequested() || Captured.Contains(Label)) return false;
        const FString Output = FPaths::ProjectSavedDir() / TEXT("Passage60");
        IFileManager::Get().MakeDirectory(*Output, true);
        const FString File = FPaths::ConvertRelativePathToFull(Output / (Label + TEXT(".png")));
        Captured.Add(Label);
        UE_LOG(LogPassage60, Display, TEXT("view=%s file=%s"), *Label, *File);
        FScreenshotRequest::RequestScreenshot(File, true, false);
        return true;
    }

    void CaptureGallery(UGirlSaviorExpeditionTransitionSubsystem& Transition,
        const AGirlSaviorCampPlayerController& Controller, double D, bool bInbound)
    {
        const TCHAR* Leg = bInbound ? TEXT("Inbound") : TEXT("Outbound");
        if (Transition.IsExchangingGateway())
            RequestCapture(FString::Printf(TEXT("61%s_00_HiddenSwap"), Leg));

        constexpr int32 Stations[] = {-1100, 400, 1600, 2100, 2350, 2600, 3200,
            4300, 4710, 4900, 5500, 5920, 6200};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Stations); ++Index)
        {
            const double Target = Stations[Index];
            const bool bCrossing = bInbound ? LastPassageDistance >= Target && D <= Target
                : LastPassageDistance <= Target && D >= Target;
            if (bCrossing && RequestCapture(FString::Printf(TEXT("61%s_%02d_D%d"), Leg,
                bInbound ? int32(UE_ARRAY_COUNT(Stations)) - Index : Index + 1, Stations[Index])))
            {
                const auto* Camera = Controller.PlayerCameraManager.Get();
                UE_LOG(LogPassage60, Display, TEXT("PASSAGE61 view leg=%s D=%.1f pitch=%.1f yaw=%.1f"),
                    Leg, D, Camera ? Camera->GetCameraRotation().Pitch : 0.,
                    Camera ? Camera->GetCameraRotation().Yaw : 0.);
            }
        }
        constexpr double ProbeGatePlanes[] = {0., 2400., 4800., 6000.};
        for (int32 Gate = 0; Gate < UE_ARRAY_COUNT(ProbeGatePlanes); ++Gate)
        {
            if (FMath::Abs(D - ProbeGatePlanes[Gate]) > 220.) continue;
            const TCHAR* Status = Transition.IsGateMoving(Gate) ? TEXT("Moving")
                : Transition.IsGateOpen(Gate) ? TEXT("Clear") : TEXT("Blocked");
            RequestCapture(FString::Printf(TEXT("61%s_Gate%d_%s"), Leg, Gate, Status));
        }
    }

    void UpdateDash(AGirlSaviorCampPlayerController& Controller, AGirlSaviorCharacter& Pawn,
        double D, double Now, bool bInbound)
    {
        const auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn.GetCharacterMovement());
        const bool bDashing = Movement->IsDashing();
        if (bDashing && !bWasDashing)
        {
            ++DashStarts[bInbound ? 1 : 0];
            UE_LOG(LogPassage60, Display, TEXT("PASSAGE61 dash leg=%s monotonic=%.6f D=%.1f"),
                bInbound ? TEXT("inbound") : TEXT("outbound"), Now, D);
        }
        bWasDashing = bDashing;
        const bool bGallery = Phase == EPhase::Outbound || Phase == EPhase::Inbound
            || (Phase == EPhase::Publish && !bDeath);
        const bool bPress = !bDashHeld && bGallery && D > 80. && D < 4800. && !bDashing
            && Movement->GetDashCooldownRemaining() <= 0. && Controller.CanUseGameplayInput();
        if (bPress || bDashHeld)
        {
            auto* Client = Controller.GetWorld()->GetGameViewport();
            Controller.InputKey(FInputKeyEventArgs(Client ? Client->Viewport : nullptr, INPUTDEVICEID_NONE,
                EKeys::LeftShift, bPress ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
            bDashHeld = bPress;
        }
    }

    bool ResolveObjective(AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route,
        const FGirlSaviorExpeditionCheckpoint& Point)
    {
        const auto Objective = Route.DescribeObjective();
        using EKind = EGirlSaviorExpeditionObjectiveKind;
        const auto Kill = [](AGirlSaviorEnemyCharacter& Enemy)
        {
            auto* Receiver = Enemy.GetDamageReceiver();
            if (!Receiver || !Receiver->IsAlive()) return;
            FGirlSaviorDamageSpec Hit;
            Hit.Magical = 50000.;
            Hit.SourceFaction = EGirlSaviorFaction::Hero;
            Hit.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
            Hit.SourceId = TEXT("Roster.ObjectiveFixture");
            Hit.Cause = FText::FromString(TEXT("Roster objective fixture"));
            Receiver->ResolveDamage(Hit);
        };

        const AGirlSaviorExpeditionInteractionPoint* Action = nullptr;
        FName Source;
        switch (Objective.Kind)
        {
        case EKind::OpenMarkedCaches:
        {
            Source = Objective.CurrentCount == 0 ? Point.ResourceGatheringEarlyTargetCacheId
                : Point.ResourceGatheringSharedTargetCacheId;
            const auto* Cache = Route.LootCaches.FindByPredicate([Source](const auto& Entry)
                { return Entry && Entry->CacheId == Source; });
            Action = Cache ? Cache->Get() : nullptr;
            break;
        }
        case EKind::SurveyLandmarks:
            Action = Objective.CurrentCount == 0 ? Route.FixedReconnaissanceRoute.FirstLandmark.Get()
                : Route.FixedReconnaissanceRoute.SecondLandmark.Get();
            break;
        case EKind::HeroineRescue:
            if (!bStagedDefense)
            {
                // Isolate charge persistence from combat balance in this disposable fixture.
                Pawn.GetDamageReceiver()->DamageAdmission.BindLambda([](const FGirlSaviorDamageSpec&)
                {
                    return EGirlSaviorDamageOutcome::BlockedBySafeArea;
                });
                bStagedDefense = true;
            }
            if (Route.GetRescuePhase() == EGirlSaviorRescuePhase::Charging)
            {
                if (!Route.RescuePortal->IsPawnInReach(Pawn))
                    return StageAt(Pawn, Route, *Route.RescuePortal->InteractionVolume) || Finish(false, TEXT("resume charge placement"));
                if (bStopInDefense && Route.GetRescueChargeFraction() > .35f)
                    return Finish(ResumeCharge > 0. && Point.FrozenRescueChargeSeconds == ResumeCharge
                        && Point.Trigger == EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry,
                        TEXT("defense kept gateway checkpoint and partial charge"));
                return true;
            }
            if (Route.GetRescuePhase() != EGirlSaviorRescuePhase::AwaitingActivation) return true;
            Action = Route.RescuePortal.Get();
            break;
        case EKind::WeaponPickup:
        case EKind::CombatClear:
        {
            bool bKilledRequiredEnemy = false;
            for (TActorIterator<AGirlSaviorEnemyCharacter> It(Pawn.GetWorld()); It; ++It)
            {
                if (Route.IsRequiredEnemy(**It) && It->GetDamageReceiver() && It->GetDamageReceiver()->IsAlive())
                {
                    Kill(**It);
                    bKilledRequiredEnemy = true;
                }
            }
            if (bKilledRequiredEnemy || Objective.Kind == EKind::CombatClear) return true;
            Action = Route.WeaponPickup.Get();
            break;
        }
        case EKind::MarkedEliteDefeat:
            if (!Route.MarkedHuntTarget) return Finish(false, TEXT("missing marked Hunt enemy"));
            Kill(*Route.MarkedHuntTarget);
            return true;
        }

        if (!Action || !Action->InteractionVolume)
        {
            UE_LOG(LogPassage60, Error, TEXT("missing action objective=%s progress=%d/%d source=%s"),
                *Objective.ObjectiveId.ToString(), Objective.CurrentCount, Objective.TargetCount, *Source.ToString());
            return Finish(false, TEXT("missing objective actor"));
        }
        if (Source.IsNone()) Source = Action->SourceId;
        if (TriggeredSources.Contains(Source)) return true;
        if (!Action->IsPawnInReach(Pawn))
            return StageAt(Pawn, Route, *Action->InteractionVolume) || Finish(false, TEXT("objective staging failed"));

        FText Error;
        if (!Route.TryInteract(Pawn, Error))
        {
            UE_LOG(LogPassage60, Error, TEXT("objective=%s source=%s progress=%d/%d error=%s"),
                *Objective.ObjectiveId.ToString(), *Source.ToString(), Objective.CurrentCount, Objective.TargetCount, *Error.ToString());
            return Finish(false, TEXT("objective interaction rejected"));
        }
        UE_LOG(LogPassage60, Display, TEXT("objective actor used objective=%s kind=%d source=%s progress=%d/%d"),
            *Objective.ObjectiveId.ToString(), int32(Objective.Kind), *Source.ToString(),
            Objective.CurrentCount, Objective.TargetCount);
        TriggeredSources.Add(Source);
        return true;
    }
#include "Puzzle69Witness.inl"
#include "Floor64Witness.inl"
#include "Slime65Witness.inl"
#include "Slip66Witness.inl"
#include "Duck67Witness.inl"
#include "Boulder68Witness.inl"
#include "Boulder68Kill.inl"

    bool Advance(UWorld& World, UGirlSaviorCampaignSaveSubsystem& Save,
        UGirlSaviorExpeditionTransitionSubsystem& Transition, AGirlSaviorCampPlayerController& Controller,
        AGirlSaviorCharacter& Pawn)
    {
        if (Soak && !bSetupDone && Transition.IsCampReady())
        {
            if (Soak->Leg == -2)
            {
                Soak->BoundWorld = &World;
                Soak->BoundPawn = &Pawn;
                Soak->Campaign = Save.GetCampaignId();
                const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
                    TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
                FText Error;
                if (!Camp || !Save.PrepareRosterFixture(*Camp, RosterCases[8].Mission, true, Error))
                    return Finish(false, TEXT("second repeatable site unavailable"));
            }
            bSetupDone = true;
        }
        if (Soak && bSetupDone && (Soak->BoundWorld.Get() != &World || Soak->BoundPawn.Get() != &Pawn
            || Soak->Campaign != Save.GetCampaignId())) return Finish(false, TEXT("soak world, hero or campaign changed"));
        const auto* State = Save.GetCommittedCampaignState();
        if (!State)
        {
            if (Transition.IsCampReady() && FPlatformTime::Seconds() > StartedAt + 30.)
                return Finish(false, TEXT("Camp mounted without a committed campaign"));
            return true;
        }
        const auto* Point = State->GetActiveExpeditionCheckpoint();
        if (FParse::Param(FCommandLine::Get(), TEXT("Passage69Puzzles")) && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source")))
        {
            if (!Point) { return true; }
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                auto* Encounter = It->GetBoundEncounter();
                if (!Encounter || Encounter->GetCampRunId() != Point->RunId) { continue; }
                if (World.IsPaused())
                {
                    if (Encounter->HasMandatoryExpeditionUpgradeChoice())
                    {
                        if (FParse::Param(FCommandLine::Get(), TEXT("Puzzle69Manual"))) { return false; }
                        const auto* Run = Encounter->GetExpeditionUpgradeRun();
                        const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
                        FText Error;
                        if (!Offer || Offer->CardIds.IsEmpty()) { return true; }
                        if (!Encounter->TryConfirmExpeditionUpgrade(Controller, Offer->RunId, Offer->Source, Offer->CardIds[0], Error))
                            return Finish(false, TEXT("Upgrade choice failed"));
                    }
                    else { Encounter->ContinueCheckpointPause(); }
                    return true;
                }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
                {
                    const auto& Corridor = Transition.GetPassagePath();
                    const FVector Position = Pawn.GetActorLocation();
                    return MoveAlong(Controller, Position, Corridor.FloorAt(Corridor.Station(Position) + 115.));
                }
                if (Encounter->GetRunState() != EGirlSaviorRunState::Active) { continue; }
                if (FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen"))) { Controller.SetAllowBackgroundViewportInputForTest(true); }
                if (!Controller.CanUseGameplayInput())
                {
                    UWidgetBlueprintLibrary::SetFocusToGameViewport();
                    return true;
                }
                const auto& Runtime = Point->Route.Runtime;
                const auto& Loot = Encounter->GetExpeditionLoot();
                if (!bPairStarted)
                {
                    for (const auto& Row : Runtime.Puzzles)
                    {
                        if (Loot.IsPuzzleCacheUnlocked(Row.CacheId) != Row.bSolved
                            || Loot.IsCacheOpened(Row.CacheId) != Point->Loot.Caches.FindChecked(Row.CacheId).bOpened)
                            return Finish(false, TEXT("Puzzle ledger changed during Continue"));
                    }
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Puzzle69Pair")))
                    return CheckPuzzle69Pair(World, Pawn, **It, *Point);
                if (!Observe(World, TEXT("69Preview"))) { return true; }
                UE_LOG(LogPassage60, Display, TEXT("Puzzle69 restored run=%s rooms=%d marker=%s puzzles=%d capFPS=%.0f"),
                    *Point->RunId.ToString(), Point->Route.Rooms.Num(), *Point->Marker.RoomId.ToString(), Runtime.Puzzles.Num(),
                    IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->GetFloat());
                if (FParse::Param(FCommandLine::Get(), TEXT("Puzzle69Manual"))) { return false; }
                return Finish(CheckVisitTopology(*Point), TEXT("Puzzle69 cold Continue"));
            }
            return true;
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("Passage68Boulder"))
            && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source")))
        {
            if (!Point) return true;
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                auto* Encounter = It->GetBoundEncounter();
                auto* Boulder = It->RuntimeRollingBoulder.Get();
                if (!Boulder || !Encounter) continue;
                if (World.IsPaused())
                {
                    const auto* Saved = Point->Route.Runtime.SideContent.FindByPredicate([](const auto& Row)
                        { return Row.FamilyId == TEXT("RollingBoulder"); });
                    const auto Current = Boulder->Capture();
                    if (!Saved || !FGirlSaviorRuntimeCheckpointSideContent::StaticStruct()->CompareScriptStruct(
                        Saved, &Current, 0)) return Finish(false, TEXT("Boulder state mismatch"));
                    Encounter->ContinueCheckpointPause();
                    return true;
                }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
                {
                    const auto& Corridor = Transition.GetPassagePath();
                    const FVector Position = Pawn.GetActorLocation();
                    return MoveAlong(Controller, Position, Corridor.FloorAt(Corridor.Station(Position) + 115.));
                }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Active)
                    return CheckBoulder(World, Controller, Pawn, **It, Point);
            }
            return true;
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("Passage67Duck"))
            && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source")))
        {
            if (!Point) return true;
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                auto* Encounter = It->GetBoundEncounter();
                auto* Duck = It->RuntimeDuckCurse.Get();
                if (!Duck || !Encounter) continue;
                if (World.IsPaused())
                {
                    FString Goal;
                    FParse::Value(FCommandLine::Get(), TEXT("DuckState="), Goal);
                    if (Goal == TEXT("Active"))
                    {
                        const auto* Saved = Point->Route.Runtime.SideContent.FindByPredicate([](const auto& Row)
                            { return Row.FamilyId == TEXT("DuckCurse"); });
                        if (!Saved || !Pawn.IsDuckCurseActive() || Saved->PhaseRemainingSeconds <= 0
                            || Saved->PhaseRemainingSeconds != Duck->Capture().PhaseRemainingSeconds)
                            return Finish(false, TEXT("Active Continue lost the saved curse clock"));
                        if (!Observe(World, TEXT("67Paused"))) return true;
                        UE_LOG(LogPassage60, Display, TEXT("Duck67 paused remaining=%.4f"), Saved->PhaseRemainingSeconds);
                    }
                    Encounter->ContinueCheckpointPause();
                    return true;
                }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
                {
                    const auto& Corridor = Transition.GetPassagePath();
                    const FVector Position = Pawn.GetActorLocation();
                    return MoveAlong(Controller, Position, Corridor.FloorAt(Corridor.Station(Position) + 115.));
                }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Active)
                    return CheckDuck(World, Controller, Pawn, **It, Point);
            }
            return true;
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("Passage66Slip"))
            && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source")))
        {
            if (!Point) return true;
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                auto* Encounter = It->GetBoundEncounter();
                if (!It->RuntimeSlipperyFloor.IsValid() || !Encounter) continue;
                if (World.IsPaused()) { Encounter->ContinueCheckpointPause(); return true; }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
                {
                    const auto& Corridor = Transition.GetPassagePath();
                    const FVector Position = Pawn.GetActorLocation();
                    return MoveAlong(Controller, Position, Corridor.FloorAt(Corridor.Station(Position) + 115.));
                }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Active)
                    return CheckSlip(World, Controller, Pawn, **It, Point);
            }
            return true;
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("Passage65Slime"))
            && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source")))
        {
            if (!Point) return true;
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                auto* Encounter = It->GetBoundEncounter();
                if (!It->RuntimeSlime.IsValid() || !Encounter) continue;
                if (World.IsPaused()) { Encounter->ContinueCheckpointPause(); return true; }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
                {
                    const auto& Corridor = Transition.GetPassagePath();
                    const FVector Position = Pawn.GetActorLocation();
                    return MoveAlong(Controller, Position, Corridor.FloorAt(Corridor.Station(Position) + 115.));
                }
                if (Encounter->GetRunState() == EGirlSaviorRunState::Active)
                    return CheckSlime(World, Controller, Pawn, **It, Point);
            }
            return true;
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("Passage64Floor"))
            && FParse::Param(FCommandLine::Get(), TEXT("Passage60Source")))
        {
            if (!Point) return true;
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                auto* Encounter = It->GetBoundEncounter();
                auto* Floor = It->RuntimeFloor.Get();
                if (!Floor || !Encounter) continue;
                if (World.IsPaused())
                {
                    Encounter->ContinueCheckpointPause();
                    return true;
                }
                int32 PreviewTier = 0;
                const bool bPreview = FParse::Value(FCommandLine::Get(), TEXT("Floor64Preview="), PreviewTier);
                if (bPreview && Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
                {
                    // The initial bank predates the first room crossing. Let the encounter
                    // enable input and waves through its ordinary entry check.
                    const auto& Corridor = Transition.GetPassagePath();
                    const FVector Position = Pawn.GetActorLocation();
                    return MoveAlong(Controller, Position, Corridor.FloorAt(Corridor.Station(Position) + 115.))
                        || Finish(false, TEXT("preview entry movement"));
                }
                if (Encounter->GetRunState() != EGirlSaviorRunState::Active) continue;
                if (bPreview)
                {
                    const auto Snapshot = Floor->Capture();
                    const FName Variants[] = { TEXT("Runtime.BetrayingFloor.I.Trial"),
                        TEXT("Runtime.BetrayingFloor.II.Trial"), TEXT("Runtime.BetrayingFloor.III.Trial") };
                    if (PreviewTier < 1 || PreviewTier > 3 || Snapshot.VariantId != Variants[PreviewTier - 1]
                        || Snapshot.Phase != EGirlSaviorRuntimeCheckpointSideContentPhase::Ready)
                        return Finish(false, TEXT("unexpected floor preview fixture"));
                    if (!FloorStep)
                    {
                        const FVector Start = Floor->GetActorTransform().TransformPosition(
                            FVector(-330, 0, Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2));
                        Pawn.GetCharacterMovement()->StopMovementImmediately();
                        if (!Pawn.SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics))
                            return Finish(false, TEXT("floor preview placement failed"));
                        It->ResetCheckpointArrival(Start);
                        ++FloorStep;
                        if (FParse::Param(FCommandLine::Get(), TEXT("Floor64Smoke"))) return true;
                        UE_LOG(LogPassage60, Display, TEXT("Floor64 manual control tier=%d"), PreviewTier);
                        return false; // Remove the fixture ticker and leave the game running.
                    }
                    if (!Observe(World, TEXT("64Preview"))) return true;
                    return Finish(Controller.CanUseGameplayInput() && Pawn.GetCharacterMovement()->IsMovingOnGround()
                        && FVector::Dist2D(Pawn.GetActorLocation(), Floor->GetActorTransform().TransformPosition(FVector(-330,0,0))) < 20,
                        TEXT("floor preview ready for manual play"));
                }
                if (FloorStep == 0)
                {
                    if (!It->FloorTrialReward.IsValid() || !StageAt(Pawn, **It, *It->FloorTrialReward->InteractionVolume))
                        return Finish(false, TEXT("restored chest unavailable"));
                    ++FloorStep;
                    return true;
                }
                if (!Observe(World, TEXT("64Restored"))) return true;
                const auto Restored = Floor->Capture();
                const auto SavedLoot = Point->MakeLiveLootSnapshot();
                const auto LiveLoot = Encounter->GetExpeditionLoot().CaptureRunLoot();
                FGirlSaviorRuntimeCheckpointSideContent Duplicate;
                return Finish(Restored.bRewardClaimed && Floor->IsTrialComplete() && !Floor->TryStageRewardClaim(Duplicate)
                    && Encounter->GetExpeditionLoot().IsCacheOpened(Restored.RewardCacheId)
                    && FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&SavedLoot, &LiveLoot, 0)
                    && !It->FloorTrialReward->IsHidden(), TEXT("restored open floor chest with exact bag"));
            }
            return true;
        }
        const auto& Path = Transition.GetPassagePath();
        const FVector Position = Pawn.GetActorLocation();
        const double Station = Path.Station(Position);
        const double D = Station - 1100.;
        const auto* Binding = GirlSavior::Passage::FindEntrance(FName(Scenario.Mission));
        if (!Binding) return Finish(false, TEXT("mission has no physical entrance"));
        const FVector Threshold = Binding->Threshold();
        const FVector Axis = Binding->FacesY() ? FVector::RightVector : FVector::ForwardVector;
        const bool bRightAnnex = IsRightAnnex(Threshold) || Threshold.Y > 1200.;
        const auto ThresholdTarget = [&](double Offset) { return CampFrame.TransformPosition(Threshold + Offset * Axis); };
        const auto Walk = [&](const FVector& Target)
        {
            return MoveAlong(Controller, Position, Target) || Finish(false, TEXT("move binding"));
        };
        const auto Near = [&](const FVector& Target, double Radius = 70.)
        {
            return FVector::DistSquared2D(Position, Target) <= FMath::Square(Radius);
        };

        const double Now = FPlatformTime::Seconds();
        if (Now >= NextSampleAt)
        {
            UE_LOG(LogPassage60, Display, TEXT("case=%s phase=%d position=%s station=%.1f camp=%d exchange=%d generation=%lld"),
                Scenario.Name, int32(Phase), *Position.ToCompactString(), Station,
                Transition.IsCampReady(), Transition.IsExchangingGateway(), Save.GetGeneration());
            NextSampleAt = Now + 1.;
        }
        const bool bInbound = Phase == EPhase::Inbound || (Phase == EPhase::Publish && !bDeath)
            || bControlReturn || bSawFailure || ReverseLeg == 1;
        if (bCapture && !bMeasure && (Phase == EPhase::Outbound || bInbound))
            CaptureGallery(Transition, Controller, D, bInbound);
        LastPassageDistance = D;
        if (bFast) UpdateDash(Controller, Pawn, D, Now, bInbound);

        if (Soak && bFinishingSoakLeg)
        {
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Walking || !Transition.IsCampReady()
                || Save.GetPendingExpeditionResult() || Now < SoakSettleAt) return true;
            if (Soak->IsAuditPoint())
            {
                if (CollectAfterFrame == 0)
                {
                    Soak->Audit(World, TEXT("before"));
                    CollectAfterFrame = uint64(GFrameCounter) + 10;
                    GEngine->ForceGarbageCollection(true);
                    return true;
                }
                if (GFrameCounter < CollectAfterFrame) return true;
                Soak->Audit(World, TEXT("after"));
                World.GetTimerManager().ListTimers();
            }
            if (Transition.GetReturnCount() != BaseReturns + 1 || !Soak->Sample(World, Controller, Transition, *State, Position))
                return Finish(false, TEXT("settled Camp invariant failed"));
            if (++Soak->Leg == Soak->Groups * 5)
            {
                UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 SOAK PASS cycles=%d returns=%d"),
                    Soak->Groups * 4, Transition.GetReturnCount());
                return Finish(true, TEXT("verified complete round trips"));
            }
            StartSoakLeg(Soak);
            return false;
        }
        if (Transition.HasLiveFailure())
        {
            if (!bReject || Phase != EPhase::Outbound)
                return Finish(false, TEXT("passage transition failed"));
            if (!bSawFailure)
                UE_LOG(LogPassage60, Display, TEXT("PASSAGE61 explicit streaming failure D=%.1f"), D);
            bSawFailure = true;
        }
        if (bSawFailure)
        {
            if (Save.GetGeneration() != BaseGeneration || Point || State->Visits.Active.RunId.IsValid()
                || State->Visits.PendingTransfer())
                return Finish(false, TEXT("failed passage changed committed visit or generation"));
            if (D < -100. && Transition.IsCampReady() && Transition.GetReturnCount() > BaseReturns)
            {
                if (!CampReturnSettled(Now)) return true;
                return Finish(true, TEXT("streaming failure returned to original Camp generation"));
            }
            return Walk(Path.FloorAt(Station - 115.));
        }
        if (Phase == EPhase::Camp)
        {
            if (Transition.IsCampReady() && (Controller.GetCurrentPage() == EGirlSaviorCampPage::Results
                    || Controller.GetCurrentPage() == EGirlSaviorCampPage::CampEntryStatus))
            {
                if (Now >= NextCampConfirmAt)
                {
                    PressRosterConfirm();
                    NextCampConfirmAt = Now + .6;
                }
                return true;
            }
            if (!Transition.IsCampReady() || Controller.GetCurrentPage() != EGirlSaviorCampPage::Walking
                || !Observe(World, TEXT("01Camp"))) return true;
            if (Point || !Save.GetCampaignId().IsValid()) return Finish(false, TEXT("expected committed Camp start"));
            if (bEquip && !bEquipped)
            {
                auto Slots = State->ConfirmedLoadout;
                Swap(Slots.Slot1, Slots.Slot2);
                const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
                    TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
                FText Error;
                if (!Camp || Save.TryCommitWeaponLoadout(*Camp->WeaponTable,Save.GetCampaignId(),Slots,Error)
                    != EGirlSaviorCampaignCommitResult::Applied) return Finish(false, TEXT("equipment swap failed"));
                bEquipped = true;
                return true;
            }
            if (FParse::Param(FCommandLine::Get(), TEXT("Passage62Edge")))
            {
                auto* Navigation = UNavigationSystemV1::GetCurrent(&World);
                if (!Navigation) return Finish(false, TEXT("navigation unavailable"));
                TActorIterator<ANavMeshBoundsVolume> Volume(&World);
                if (!Volume) return Finish(false, TEXT("no navigation bounds"));
                Volume->GetRootComponent()->SetMobility(EComponentMobility::Movable);
                Volume->AddActorWorldOffset(FVector(9500. - Volume->GetComponentsBoundingBox(true).Max.X, 0., 0.));
                Navigation->OnNavigationBoundsUpdated(*Volume);
            }
            CampFrame = FTransform(Transition.GetCampOrigin());
            const FVector Local = CampFrame.InverseTransformPosition(Position);
            if (IsRightAnnex(Local))
            {
                AnnexWaypoints.Add(FVector(0, 2100, 0));
                if (!bRightAnnex) AnnexWaypoints.Append({FVector(0, 650, 0), FVector(825, 650, 0), FVector(825, 0, 0)});
            }
            else if (IsLeftAnnex(Local))
            {
                AnnexWaypoints.Add(FVector(2100, 0, 0));
                if (bRightAnnex) AnnexWaypoints.Append({FVector(825, 0, 0), FVector(825, 650, 0), FVector(0, 650, 0)});
            }
            else
            {
                // Walk across the unobstructed band behind the hearth and outside
                // the workshop's collision, then turn toward the room opening.
                AnnexWaypoints.Add(FVector(825, 245, 0));
                if (bRightAnnex) AnnexWaypoints.Append({FVector(825, 650, 0), FVector(0, 650, 0)});
                else AnnexWaypoints.Add(FVector(825, 0, 0));
            }
            AnnexWaypoints.Add(bRightAnnex ? FVector(0, 2100, 0) : FVector(2100, 0, 0));
            CampaignId = Save.GetCampaignId();
            BaseGeneration = Save.GetGeneration();
            BaseReturns = Transition.GetReturnCount();
            Warehouse = State->Warehouse;
            for (const auto& Held : State->Visits.Suspended)
            {
                if (Held.Visit.Door.MissionId == FName(Scenario.Mission))
                {
                    PriorVisit = Held.Visit;
                    ResumeCharge = Held.Checkpoint.FrozenRescueChargeSeconds;
                    PriorRoute = GirlSavior::Visits::RouteDigest(Held.Checkpoint);
                    PriorMaterial = GirlSavior::ExpeditionRewards::GetFrozenMaterial(Held.Checkpoint.Loot);
                }
                else DormantDigests.Add(Held.Visit.Door.DoorId, Held.PayloadHash);
            }
            Phase = EPhase::Spine;
        }
        if (Save.GetCampaignId() != CampaignId) return Finish(false, TEXT("campaign changed"));
        for (const auto& Dormant : DormantDigests)
        {
            const auto* Held = State->Visits.FindDoor(Dormant.Key);
            if (!Held || Held->PayloadHash != Dormant.Value)
                return Finish(false, TEXT("unrelated suspension changed"));
        }
        if (Phase == EPhase::Spine)
        {
            while (AnnexWaypoints.IsValidIndex(NextAnnexWaypoint))
            {
                const FVector Target = CampFrame.TransformPosition(AnnexWaypoints[NextAnnexWaypoint]);
                if (!Near(Target, 35.)) return Walk(Target);
                ++NextAnnexWaypoint;
            }
            Phase = EPhase::Approach;
        }
        if (Phase == EPhase::Approach)
        {
            if (!Observe(World, TEXT("02Approach"))) return true;
            Phase = EPhase::Cross;
        }
        if (Phase == EPhase::Cross)
        {
            if (bCapture)
                RequestCapture(TEXT("61Outbound_01_D-1100"));
            const FVector Target = ThresholdTarget(-230.);
            if (!Near(Target, 65.)) return Walk(Target);
            const FString DoorView = bLocked ? TEXT("03LockedDoor")
                : PriorVisit.RunId.IsValid() ? TEXT("03SuspendedDoor") : TEXT("03Door");
            if (!Observe(World, DoorView)) return true;
            if (bPrepare)
            {
                auto& Slate = FSlateApplication::Get();
                const FKeyEvent Key(EKeys::E, Slate.GetModifierKeys(), 0, false, 0, 0);
                Phase = EPhase::Preparation;
                Slate.ProcessKeyDownEvent(Key);
                Slate.ProcessKeyUpEvent(Key);
                return true;
            }
            Phase = EPhase::Outbound;
            AtThresholdSince = Now;
        }
        if (Phase == EPhase::Preparation)
        {
            if (!Observe(World, TEXT("03Preparation"))) return true;
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation
                || Controller.GetDraft().GetMissionId() != FName(Scenario.Mission)) return Finish(false, TEXT("wrong preparation"));
            if (FName(Scenario.Mission) == TEXT("Hunt.Stonebreaker")) Controller.CycleHuntTarget();
            Phase = EPhase::Prepared;
            Controller.RequestLaunch();
            return true;
        }
        if (Phase == EPhase::Prepared)
        {
            if (!Observe(World, TEXT("03Saved"))) return true;
            return Finish(Controller.GetCurrentPage() == EGirlSaviorCampPage::Walking
                && !Point && !Transition.GetRequestCount(), TEXT("preparation returned to original threshold"));
        }
        if (Phase == EPhase::Outbound)
        {
            if (bLocked)
            {
                if (Point || Save.GetGeneration() != BaseGeneration || !Transition.IsCampReady())
                    return Finish(false, TEXT("locked approach changed foreground"));
                if (Now - AtThresholdSince > 3.)
                    return Finish(Near(ThresholdTarget(0.), 240.), TEXT("locked threshold"));
                return Walk(ThresholdTarget(260.));
            }
            if (!bCrossedCampPlane)
            {
                const double CrossedCm = FVector::DotProduct(CampFrame.InverseTransformPosition(Position) - Threshold, Axis);
                if (CrossedCm < 115.) return Walk(ThresholdTarget(160.));
                bCrossedCampPlane = true;
            }
            if (Soak && Soak->Leg >= 0 && Soak->Leg % 5 == 0)
            {
                if (D > ((Soak->Leg / 5) % 2 == 0 ? 800. : 4250.)) bReversing = true;
                if (bReversing)
                {
                    if (Point || Save.GetGeneration() != BaseGeneration)
                        return Finish(false, TEXT("reversal wrote a visit"));
                    if (D < -100. && Transition.GetReturnCount() > BaseReturns)
                    {
                        bFinishingSoakLeg = true;
                        SoakSettleAt = Now + .22;
                        return true;
                    }
                    return Walk(Path.FloorAt(Station - 115.));
                }
            }
            if (bControl && D >= 5570.) bControlReturn = true;
            if (bControlReturn)
            {
                if (D < -100. && Transition.GetReturnCount() > BaseReturns)
                    return Finish(!Point && Save.GetGeneration() == BaseGeneration, TEXT("clear control lane crossed far plane and returned"));
                return Walk(Path.FloorAt(Station - 115.));
            }
            if (bReverse)
            {
                if (ReverseLeg == 0 && D >= 4550. && !Transition.IsCampReady())
                {
                    ReverseLeg = 1;
                    UE_LOG(LogPassage60, Display, TEXT("PASSAGE61 reversing beyond midpoint D=%.1f"), D);
                }
                if (ReverseLeg == 1)
                {
                    if (D > 2050.) return Walk(Path.FloorAt(Station - 115.));
                    if (Point || Save.GetGeneration() != BaseGeneration)
                        return Finish(false, TEXT("midpoint reversal changed committed visit"));
                    ReverseLeg = 2;
                    UE_LOG(LogPassage60, Display, TEXT("PASSAGE61 back in first gallery D=%.1f"), D);
                }
            }
            if (bDelay && D >= 4610.)
            {
                if (DelayUntil == 0.)
                {
                    DelayUntil = Now + .55;
                    Pawn.GetCharacterMovement()->StopMovementImmediately();
                }
                if (Now < DelayUntil)
                {
                    RequestCapture(TEXT("61Outbound_WaitForRoute"));
                    return true;
                }
            }
            if (Transition.IsExchangingGateway()) return true;
            if (!Point || !Transition.IsLiveActive()) return Walk(Path.FloorAt(Station + 115.));
            if (bReject) return Finish(false, TEXT("expected streaming failure, admitted instead"));
            if (bReverse && ReverseLeg != 2) return Finish(false, TEXT("midpoint reversal was not observed"));
            const auto& Active = State->Visits.Active;
            if (!Active.RunId.IsValid() || Active.Door.MissionId != FName(Scenario.Mission)
                || !Active.Door.Matches(*Point) || (Scenario.bReplay && Active.Door.Mode != EGirlSaviorExpeditionResultRunType::ResourceReplay)
                || (PriorVisit.RunId.IsValid() && (Active.RunId != PriorVisit.RunId
                    || Active.Door != PriorVisit.Door || Active.Number != PriorVisit.Number + 1
                    || GirlSavior::Visits::RouteDigest(*Point) != PriorRoute)))
                return Finish(false, TEXT("wrong committed admission"));
            const auto Material = GirlSavior::ExpeditionRewards::GetFrozenMaterial(Point->Loot);
            UE_LOG(LogPassage60, Display, TEXT("reward=%s prior=%s activeSlot=%d"), *Material.ToString(),
                *PriorMaterial.ToString(), Point->Hero.ActiveWeaponSlot);
            if (Material.IsNone() || (PriorVisit.RunId.IsValid() && PriorMaterial != Material)
                || (bEquip && Point->Hero.ActiveWeaponSlot != 1)) return Finish(false, TEXT("reward or equipment drift"));
            if (FParse::Param(FCommandLine::Get(), TEXT("Passage62Check")) && !CheckVisitTopology(*Point, &State->Visits))
                return Finish(false, TEXT("frozen route coverage mismatch"));
            if (FParse::Param(FCommandLine::Get(), TEXT("Passage69Puzzles")))
            {
                const auto& Runtime = Point->Route.Runtime;
                int32 Gates = 0;
                int32 Terminals = 0;
                for (const auto& Puzzle : Runtime.Puzzles)
                {
                    Gates += int32(Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking);
                    Terminals += int32(Runtime.Spurs.ContainsByPredicate([&](const auto& Spur)
                        { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Puzzle.RoomId; }));
                    UE_LOG(LogPassage60, Display, TEXT("Puzzle69 room=%s variant=%s cache=%s"), *Puzzle.RoomId.ToString(),
                        *Puzzle.VariantId.ToString(), *Puzzle.CacheId.ToString());
                }
                UE_LOG(LogPassage60, Display, TEXT("Puzzle69 rooms=%d gates=%d terminals=%d capFPS=%.0f"),
                    Point->Route.Rooms.Num(), Gates, Terminals, IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->GetFloat());
                if (Runtime.ProfileRevision != 5 || Gates != int32(Point->Route.Rooms.Num() >= 30) || Terminals < 1)
                    return Finish(false, TEXT("Shared puzzle contract failed"));
                FString Focus;
                if (FParse::Value(FCommandLine::Get(), TEXT("Puzzle69Focus="), Focus))
                {
                    const auto* Destination = Runtime.Puzzles.FindByPredicate([&](const auto& Row)
                    {
                        if (Focus == TEXT("Gate")) { return Row.Role == EGirlSaviorExpeditionPuzzleRole::Blocking; }
                        if (Focus == TEXT("Plates")) { return Row.VariantId.ToString().StartsWith(TEXT("Runtime.Compact.")); }
                        return Runtime.Spurs.ContainsByPredicate([&](const auto& Spur)
                            { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Row.RoomId; });
                    });
                    if (!Destination) { return Finish(false, TEXT("Requested puzzle absent")); }
                    Puzzle69Destination = Destination->RoomId;
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Puzzle69SaveStart")))
                    return Finish(true, TEXT("New route ready for Continue"));
            }
            if (FParse::Param(FCommandLine::Get(), TEXT("Passage62Spur")))
                return Finish(PublishSpurCheckpoint(World, *Point), TEXT("validated terminal spur checkpoint"));
            Visit = Active;
            UE_LOG(LogPassage60, Display, TEXT("admitted campaign=%s mission=%s door=%s run=%s visit=%d marker=%s digest=%s dormant=%d"),
                *CampaignId.ToString(), Scenario.Mission, *Visit.Door.DoorId.ToString(), *Visit.RunId.ToString(),
                Visit.Number, *Point->Marker.MarkerId.ToString(), *GirlSavior::Visits::CheckpointDigest(*Point), DormantDigests.Num());
            Phase = EPhase::Early;
        }
        if (Phase == EPhase::Early)
        {
            if (Save.GetPendingExpeditionResult()) return Finish(false, TEXT("outcome before staged exit"));
            for (TActorIterator<AGirlSaviorExpeditionRoute> It(&World); It; ++It)
            {
                auto* Encounter = It->GetBoundEncounter();
                if (!Encounter || Encounter->GetRunState() != EGirlSaviorRunState::Active) continue;
                if (!bObservedAdmission)
                {
                    if (!Observe(World, TEXT("04Admitted"))) return true;
                    bObservedAdmission = true;
                }
                if (Encounter->HasMandatoryExpeditionUpgradeChoice())
                {
                    const auto* Run = Encounter->GetExpeditionUpgradeRun();
                    const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
                    if (!Offer || !World.IsPaused()) return true;
                    if (!Observe(World, TEXT("04Upgrade"))) return true;
                    const FGuid RunId = Offer->RunId;
                    const auto Source = Offer->Source;
                    FText Error;
                    if (Offer->CardIds.IsEmpty() || !Encounter->TryConfirmExpeditionUpgrade(
                        Controller, RunId, Source, Offer->CardIds[0], Error))
                        return Finish(false, TEXT("could not choose the offered upgrade in the fixture"));
                    return true;
                }
                if (!Puzzle69Destination.IsNone() && Point)
                {
                    return EnterPuzzle69(World, Pawn, **It, *Point);
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage68Boulder")))
                {
                    return CheckBoulder(World, Controller, Pawn, **It, nullptr);
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage67Duck")))
                {
                    return CheckDuck(World, Controller, Pawn, **It, nullptr);
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage66Slip")))
                {
                    return CheckSlip(World, Controller, Pawn, **It, nullptr);
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage65Slime")))
                {
                    return CheckSlime(World, Controller, Pawn, **It, nullptr);
                }
                if (FParse::Param(FCommandLine::Get(), TEXT("Passage64Floor")))
                {
                    return CheckFloor(World, Controller, Pawn, **It);
                }
                if (bGalleryCheck)
                {
                    if (!Point) return Finish(false, TEXT("gallery requires a live checkpoint"));
                    const auto Check = GalleryAcceptance.Tick(Pawn, **It, *Encounter, *Point, Save.GetGeneration(), Visit.Number);
                    if (Check == EGalleryDoorAcceptanceResult::Pending) return true;
                    if (Check == EGalleryDoorAcceptanceResult::Failed) return Finish(false, TEXT("gallery witness failed"));
                    if (FParse::Param(FCommandLine::Get(), TEXT("Passage62Claim")))
                        return Finish(true, TEXT("gallery claimed before cold Continue"));
                }
                if ((bTakeOne || (Soak && Soak->Leg >= 0 && Soak->Leg % 5 == 1)) && It->DescribeObjective().CurrentCount == 0 && Point)
                    return ResolveObjective(Pawn, **It, *Point);
                if (bPartial && It->GetRescueChargeFraction() < .25f && Point)
                    return ResolveObjective(Pawn, **It, *Point);
                if (bComplete || bStopInDefense)
                {
                    if (!Point) return Finish(false, TEXT("missing active objective checkpoint"));
                    const auto Objective = It->DescribeObjective();
                    if (!Objective.bCompleted) return ResolveObjective(Pawn, **It, *Point);
                    if (Objective.ObjectiveId.IsNone()) return Finish(false, TEXT("completed objective has no identity"));
                    CompletedObjective = Objective.ObjectiveId;
                }
                const auto* Exit = bFinal ? It->FinalExtraction.Get() : It->EarlyExtraction.Get();
                if (!Exit || !Exit->InteractionVolume) return Finish(false, TEXT("missing early exit"));
                if (!Exit->IsPawnInReach(Pawn))
                {
                    return StageAt(Pawn, **It, *Exit->InteractionVolume) || Finish(false, TEXT("exit staging failed"));
                }
                if (bMeasure || Soak || bGalleryCheck)
                {
                    const auto* Run = Encounter->GetExpeditionUpgradeRun();
                    if (Save.HasUncertainWrite() || (Run && Run->HasQueuedRewards())) return true;
                    FText Error;
                    if (!bDeath && !Transition.CanReturnThroughGateway(*Encounter, bFinal, Error)) return true;
                }
                if (!Observe(World, bFinal ? TEXT("05FinalExit") : TEXT("05EarlyExit"))) return true;
                if (bDeath)
                {
                    FGirlSaviorDamageSpec Hit;
                    Hit.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
                    Hit.SourceFaction = EGirlSaviorFaction::Enemy;
                    Hit.Physical = 100000.f;
                    Hit.Cause = FText::FromString(TEXT("Roster probe"));
                    auto* Receiver = Pawn.GetDamageReceiver();
                    if (!Receiver || !Receiver->ResolveDamage(Hit).bKilled) return Finish(false, TEXT("lethal hit rejected"));
                }
                else
                {
                    FText Error;
                    if (!It->TryInteract(Pawn, Error))
                    {
                        UE_LOG(LogPassage60, Error, TEXT("early exit: %s"), *Error.ToString());
                        return Finish(false, TEXT("early exit rejected"));
                    }
                }
                Phase = EPhase::Publish;
                return true;
            }
            return Walk(Path.FloorAt(Station + 115.));
        }
        if (Phase == EPhase::Publish)
        {
            if (bDeath)
            {
                const auto* Result = Save.GetPendingExpeditionResult();
                if (!Result || !Transition.IsCampReady() || Controller.GetCurrentPage() != EGirlSaviorCampPage::Results
                    || !CampReturnSettled(Now) || !Observe(World, TEXT("06Defeated"))) return true;
                return Finish(!Point && Result->RunId == Visit.RunId
                    && Result->Outcome == EGirlSaviorExpeditionOutcome::Defeated
                    && !State->Visits.FindDoor(Visit.Door.DoorId)
                    && State->Visits.FindReceipt(Visit.RunId, Visit.Number, EGirlSaviorVisitEvent::Settle),
                    TEXT("terminal defeat"));
            }
            if (bComplete)
            {
                const auto* Result = Save.GetPendingExpeditionResult();
                if (Result)
                {
                    const auto& Request = Result->Report.Request;
                    if (Point || Result->RunId != Visit.RunId || !Result->bHasFullReport
                        || !Request.Objective.bCompleted || Request.Objective.ObjectiveId != CompletedObjective
                        || Request.Ending != (bFinal ? EGirlSaviorExpeditionEnding::FinalExit : EGirlSaviorExpeditionEnding::EarlyExit)
                        || State->Visits.FindDoor(Visit.Door.DoorId)
                        || !State->Visits.FindReceipt(Visit.RunId, Visit.Number, EGirlSaviorVisitEvent::Settle))
                        return Finish(false, TEXT("terminal objective receipt mismatch"));
                    if (Transition.IsCampReady() && Controller.GetCurrentPage() == EGirlSaviorCampPage::Results)
                    {
                        if (!CampReturnSettled(Now) || !Observe(World, TEXT("06Result"))) return true;
                        if (!Scenario.bReplay && Binding->SearchMode == EGirlSaviorExpeditionResultRunType::Weapon)
                        {
                            const FName Weapon = Binding->Mission == TEXT("WeaponSearch.Shotgun") ? TEXT("Shotgun") : TEXT("AssaultRifle");
                            if (!State->UnlockedWeaponIds.Contains(Weapon)) return Finish(false, TEXT("extracted weapon was not unlocked"));
                        }
                        if (Binding->SearchMode == EGirlSaviorExpeditionResultRunType::Reconnaissance
                            && (!Result->Report.NewlyUnlockedRegionId.IsNone() || Request.BagRows.ContainsByPredicate([](const auto& Row)
                                { return Row.Find.FindKind == EGirlSaviorRunFindKind::RegionMap; })))
                            return Finish(false, TEXT("survey still issues a regional reward"));
                        if (Binding->SearchMode == EGirlSaviorExpeditionResultRunType::HeroineRescue
                            && !State->RescuedHeroineIds.Contains(CompletedObjective))
                            return Finish(false, TEXT("evacuated heroine was not registered in Camp"));
                        UE_LOG(LogPassage60, Display, TEXT("terminal success run=%s objective=%s visit=%d ending=%d"),
                            *Visit.RunId.ToString(), *CompletedObjective.ToString(), Visit.Number, int32(Request.Ending));
                        if (Soak)
                        {
                            bFinishingSoakLeg = true;
                            SoakSettleAt = Now + .22;
                            PressRosterConfirm();
                            return true;
                        }
                        return Finish(true, TEXT("terminal success and verified Camp report"));
                    }
                    if (Transition.IsExchangingGateway()) return true;
                    const FVector Center = Path.Gateway.TransformPosition(FVector(7700., 245., 0.));
                    if (Near(Center, 85.)) bReturnCentered = true;
                    return Walk(bReturnCentered ? Path.FloorAt(FMath::Min(7550., Station - 115.)) : Center);
                }
                return true;
            }
            const auto* Held = State->Visits.FindDoor(Visit.Door.DoorId);
            const auto* Deposit = State->Visits.FindReceipt(Visit.RunId, Visit.Number, EGirlSaviorVisitEvent::Suspend);
            if (!Held || !Deposit) return true;
            if (Soak && Soak->Leg >= 0)
            {
                if (Soak->Leg % 5 == 1 && (PriorVisit.RunId.IsValid() || Deposit->Materials.IsEmpty()
                    || Held->Checkpoint.Objective.CurrentCount != 1))
                    return Finish(false, TEXT("first deposit lost its milestone or cargo"));
                if (Soak->Leg % 5 == 2 && Held->Checkpoint.Objective.CurrentCount != 1)
                    return Finish(false, TEXT("second visit lost the first objective"));
                if (Soak->Leg % 5 == 4 && State->Visits.Suspended.Num() != 2)
                    return Finish(false, TEXT("mixed door lost a dormant run"));
            }
            if (bTakeOne && Held->Checkpoint.Objective.CurrentCount != 1) return Finish(false, TEXT("first milestone missing"));
            if (bPartial && Held->Checkpoint.FrozenRescueChargeSeconds <= 0.) return Finish(false, TEXT("no saved charge"));
            UE_LOG(LogPassage60, Display, TEXT("frozen charge=%.3f"), Held->Checkpoint.FrozenRescueChargeSeconds);
            for (const auto& Material : Deposit->Materials) Warehouse.FindOrAdd(Material.Key) += Material.Value;
            if (Point || Held->Visit != Visit || !State->Warehouse.OrderIndependentCompareEqual(Warehouse))
                return Finish(false, TEXT("deposit checkpoint or warehouse mismatch"));
            UE_LOG(LogPassage60, Display, TEXT("suspended run=%s visit=%d operation=%s units-types=%d payload=%s"),
                *Visit.RunId.ToString(), Visit.Number, *Deposit->OperationId.ToString(),
                Deposit->Materials.Num(), *Held->PayloadHash);
            Phase = EPhase::Inbound;
        }
        if (Transition.IsCampReady() && Transition.GetReturnCount() > BaseReturns && !State->Visits.PendingTransfer())
        {
            // The nearest door may change at the annex centre. Keep the shot on the
            // returning mission's axis even after the active passage switches doors.
            const FVector ReturnView = Transition.GetCampOrigin() + Threshold - Axis * 1200.;
            if (bCapture && !bMeasure && !Near(ReturnView, 50.))
                return Walk(ReturnView);
            if (!CampReturnSettled(Now) || !Observe(World, TEXT("06Returned"))) return true;
            if (Point || !State->Visits.FindDoor(Visit.Door.DoorId)) return Finish(false, TEXT("suspension missing"));
            if (Soak)
            {
                if (Soak->Leg >= 0 && Soak->Leg % 5 == 2 && (!PriorVisit.RunId.IsValid() || !DepositIsEmpty(*State)))
                    return Finish(false, TEXT("re-entry duplicated a deposit"));
                bFinishingSoakLeg = true;
                SoakSettleAt = Now + .22;
                return true;
            }
            if (bMeasure && CyclesLeft > 1)
            {
                UE_LOG(LogPassage60, Display, TEXT("PASSAGE61 warm restart remaining=%d"), CyclesLeft - 1);
                const auto Next = MakeShared<FRosterWalk>(Scenario, false, false, false, false);
                Next->CyclesLeft = CyclesLeft - 1;
                FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Next](float) { return Next->Tick(); }));
                return false;
            }
            return Finish(true, TEXT("Camp return with suspension"));
        }
        if (Transition.IsExchangingGateway()) return true;
        const FVector Center = Path.Gateway.TransformPosition(FVector(7700., 245., 0.));
        if (Near(Center, 85.)) bReturnCentered = true;
        return Walk(bReturnCentered ? Path.FloorAt(FMath::Min(7550., Station - 115.)) : Center);
    }
};

const FDelegateHandle StartRosterWalk = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("Passage60Walk"))) return;
    FString CaseName;
    FString ProfileText;
    FString UserDir;
    FGuid Profile;
    FParse::Value(CommandLine, TEXT("Passage60Case="), CaseName);
    const auto* Scenario = Algo::FindByPredicate(RosterCases,
        [&](const FRosterCase& Entry) { return CaseName == Entry.Name; });
    if (!Scenario || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid()
        || !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || UserDir.IsEmpty() || FPaths::IsRelative(UserDir)
        || !FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir()), UserDir)
        || FPaths::IsSamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), UserDir))
    {
        ExitRosterProbe(false, TEXT("valid mission case and isolated absolute user directory required"));
        return;
    }
    int32 Groups = 0;
    if (FParse::Value(CommandLine, TEXT("Passage62Groups="), Groups))
    {
        if (Groups < 1 || Groups > 25 || Scenario != &RosterCases[7])
        {
            ExitRosterProbe(false, TEXT("soak requires 1..25 groups and the VaultReplay fixture"));
            return;
        }
        auto Session = MakeShared<FPassageSoak>();
        Session->Groups = Groups;
        FRosterWalk::StartSoakLeg(Session);
        return;
    }
    const auto Probe = MakeShared<FRosterWalk>(*Scenario, FParse::Param(CommandLine, TEXT("Passage60Death")),
        FParse::Param(CommandLine, TEXT("Passage60Locked")), FParse::Param(CommandLine, TEXT("Passage60Complete")),
        FParse::Param(CommandLine, TEXT("Passage60Final")));
    FParse::Value(CommandLine, TEXT("Passage61Cycles="), Probe->CyclesLeft);
    Probe->CyclesLeft = FMath::Clamp(Probe->CyclesLeft, 1, 4);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Tick(); }));
});
}

#endif
