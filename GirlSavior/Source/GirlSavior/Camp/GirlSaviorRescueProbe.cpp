#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Algo/AllOf.h"
#include "Algo/Reverse.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampHeroine.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/ProgressBar.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "EnhancedPlayerInput.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "UnrealClient.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogRescueProbe, Log, All);
const FName LioraId(TEXT("Liora"));
const FName RescueMissionId(TEXT("Rescue.Liora"));
const FName FixedEarlyExitRoom(TEXT("Rescue.Liora.EarlyExit"));
const FName FixedForkRoom(TEXT("Rescue.Liora.Fork"));
const FName FixedQuietRoom(TEXT("Rescue.Liora.QuietBranch"));
const FName FixedRiskRoom(TEXT("Rescue.Liora.RiskBranch"));
const FName FixedMergeRoom(TEXT("Rescue.Liora.Approach"));
enum class ERescueProbeMode
{
    Success, Abort, DefeatAfter, RetryExit, EarlyAfter, DefeatBefore, DefeatPending, InterruptAfter, Campfire, FixedBranches,
    EarlyExit, BranchAbort
};

enum class EFixedRescueBranch : uint8 { None, Quiet, Risk, Loop };

class FRescueProbe
{
public:
    explicit FRescueProbe(ERescueProbeMode InMode, EFixedRescueBranch InFixedBranch, int32 InGeneratedPathLength)
        : Mode(InMode), FixedBranch(InFixedBranch), ExpectedGeneratedPathLength(InGeneratedPathLength), Deadline(FPlatformTime::Seconds()
            + (bLiveAttacks ? 1200.0 : InFixedBranch != EFixedRescueBranch::None ? 240.0
                : InMode == ERescueProbeMode::FixedBranches ? 180.0 : 90.0))
    {
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FRescueProbe::Tick);
    }

    static void MoveWithCamera(AGirlSaviorCharacter& Hero, FVector Position)
    {
        Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
        if (const auto* Controller = Cast<APlayerController>(Hero.GetController()))
        {
            if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager))
            {
                Camera->RequestFollowSnap();
            }
        }
    }

    ~FRescueProbe()
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        FTSTicker::RemoveTicker(CampfireUpgradeTicker);
        UnbindLiveShots();
        UnbindGeneratedDamage();
#if WITH_DEV_AUTOMATION_TESTS
        FTSTicker::RemoveTicker(CampfireSavePauseTicker);
        UnbindObjectiveAwards();
#endif
    }

private:
    bool ExpectsRescue() const
    {
        return Mode != ERescueProbeMode::Abort && Mode != ERescueProbeMode::Campfire
            && Mode != ERescueProbeMode::DefeatBefore && Mode != ERescueProbeMode::FixedBranches
            && Mode != ERescueProbeMode::EarlyExit && Mode != ERescueProbeMode::BranchAbort;
    }

    bool ExpectsDefeat() const
    {
        return Mode == ERescueProbeMode::DefeatAfter || Mode == ERescueProbeMode::DefeatBefore
            || Mode == ERescueProbeMode::DefeatPending;
    }

    void Finish(bool bPassed, const TCHAR* Description)
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        TickHandle.Reset();
        FTSTicker::RemoveTicker(CampfireUpgradeTicker);
        UnbindLiveShots();
        UnbindGeneratedDamage();
#if WITH_DEV_AUTOMATION_TESTS
        FTSTicker::RemoveTicker(CampfireSavePauseTicker);
        UnbindObjectiveAwards();
#endif
        UE_LOG(LogRescueProbe, Display, TEXT("LIORA RESCUE RESULT %s mode=%d %s"),
            bPassed ? TEXT("PASS") : TEXT("FAIL"), int32(Mode), Description);
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
    }

    void Capture(const TCHAR* Filename)
    {
        FString Directory;
        if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorRescueCaptureDir="), Directory))
        {
            FScreenshotRequest::RequestScreenshot(Directory / Filename, true, false);
        }
    }

    bool CheckCampVisuals(UWorld& World, bool bMustShowLiora)
    {
        int32 Observed = 0;
        for (TActorIterator<AGirlSaviorCampHeroine> It(&World); It; ++It)
        {
            const bool bShouldShow = bMustShowLiora && It->GetHeroineId() == LioraId;
            if (It->IsHidden() == bShouldShow)
            {
                return false;
            }
            TArray<AActor*> Attached;
            It->GetAttachedActors(Attached, true, true);
            if (Attached.ContainsByPredicate([bShouldShow](const AActor* Actor)
                {
                    return IsValid(Actor) && Actor->IsHidden() == bShouldShow;
                }))
            {
                return false;
            }
            ++Observed;
        }
        return Observed > 0;
    }

    static bool SendCampTableKey(AGirlSaviorCampPlayerController& Controller, EInputEvent Event)
    {
        const auto* Player = Controller.GetLocalPlayer();
        auto* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
        if (!Viewport)
        {
            return false;
        }
        Controller.InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, EKeys::E, Event, FPlatformTime::Cycles64()));
        return true;
    }

    void VisitCamp(UWorld& World, AGirlSaviorCampPlayerController& Controller)
    {
        Controller.SetAllowBackgroundViewportInputForTest(true);
        if (bCampTableKeyHeld)
        {
            SendCampTableKey(Controller, IE_Released);
            bCampTableKeyHeld = false;
        }
        auto* Profile = World.GetGameInstance()->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
#if WITH_DEV_AUTOMATION_TESTS
        if ((Mode == ERescueProbeMode::RetryExit || Mode == ERescueProbeMode::DefeatPending)
            && !bRescueLaunched && !bFaultStorageReady)
        {
            Profile->SetTestStorage(FGuid::NewGuid(), false, true);
            bFaultStorageReady = true;
        }
#endif
        const bool bReusePendingReport = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueReuseReport"));
        const bool bConsumePendingReport = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueConsumeReport"));
        auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueCheckRestart")) && State)
        {
            const bool bInterrupted = Mode == ERescueProbeMode::InterruptAfter;
            const auto Owned = Controller.GetRescuedHeroineIds();
            const bool bValid = Controller.GetCurrentPage() == EGirlSaviorCampPage::Walking
                && !Campaign->GetPendingExpeditionResult() && Owned.Num() == 1 && Owned.Contains(LioraId)
                && CheckCampVisuals(World, true) && State->RescueObjectiveReceipts.Num() == 1
                && (bInterrupted ? State->ExpeditionReceipts.IsEmpty() && State->Warehouse.IsEmpty()
                    : State->ExpeditionReceipts.Num() == 1 && CheckRescueResult(*Campaign, State->ExpeditionReceipts[0]));
            Finish(bValid, TEXT("reopened Camp roster, warehouse and result state"));
            return;
        }
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Results && (bRescueLaunched || bReusePendingReport))
        {
            const auto* Result = Campaign ? Campaign->GetPendingExpeditionResult() : nullptr;
            if (bLiveAttacks && Result && Result->MissionId == RescueMissionId
                && Result->Report.Request.Ending == EGirlSaviorExpeditionEnding::Defeated)
            {
                Finish(false, TEXT("live combat attempt ended in defeat and a Camp result"));
                return;
            }
            if (!Result || !CheckRescueResult(*Campaign, *Result))
            {
                Finish(false, TEXT("terminal report or warehouse differs from the verified rescue award"));
                return;
            }
            if (const auto* View = Cast<UGirlSaviorExpeditionResultsWidget>(Controller.GetModalWidget()))
            {
                if (!bCapturedResults)
                {
                    if (bVerifyRoomConnections || FixedBranch != EFixedRescueBranch::None)
                    {
                        if (!State || State->ExpeditionReceipts.Num() != 1)
                        {
                            Finish(false, TEXT("Camp must publish one terminal result for the rescue"));
                            return;
                        }
                        UE_LOG(LogRescueProbe, Display, TEXT("12D LIORA Camp result once completed=%d"), ExpectsRescue());
                        if (ExpectedGeneratedPathLength != 0)
                        {
                            int64 TotalMaterials = 0;
                            for (const auto& [MaterialId, Count] : Result->ResourceCredits)
                            {
                                TotalMaterials += Count;
                            }
                            const double Minutes = (GeneratedExtractionTime - GeneratedStartTime) / 60.0;
                            UE_LOG(LogRescueProbe, Display, TEXT("14D GENERATED settled run=%s materials=%lld materials_per_minute=%.2f"),
                                *Result->RunId.ToString(), TotalMaterials, Minutes > 0.0 ? TotalMaterials / Minutes : 0.0);
                        }
                    }
                    Capture(TEXT("RescueResults.png"));
                    bCapturedResults = true;
                    return;
                }
                if ((bReusePendingReport && !bConsumePendingReport)
                    || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueLeavePending")))
                {
                    Finish(true, TEXT("pending named rescue report and warehouse verified"));
                    return;
                }
                CompletedRescueRunId = Result->RunId;
                const_cast<UGirlSaviorExpeditionResultsWidget*>(View)->OnAcknowledge.ExecuteIfBound();
            }
            return;
        }
        if (Controller.GetCurrentPage() == EGirlSaviorCampPage::Walking)
        {
            const TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
            if (!Table || !Table->GetCatalog())
            {
                return;
            }
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (bVerifyRoomConnections || FixedBranch != EFixedRescueBranch::None || Mode == ERescueProbeMode::FixedBranches)
            {
                if (CampTableStagingWorld.Get() != &World)
                {
                    if (auto* CampHero = Cast<AGirlSaviorCharacter>(Controller.GetPawn()))
                    {
                        const FVector Anchor = Table->GetInteractionLocation();
                        FVector Approach = Anchor + (CampHero->GetActorLocation() - Anchor).GetSafeNormal2D() * 105.0;
                        Approach.Z = CampHero->GetActorLocation().Z;
                        CampHero->GetCharacterMovement()->StopMovementImmediately();
                        MoveWithCamera(*CampHero, Approach);
                        CampTableStagingWorld = &World;
                    }
                    return;
                }
                if (Controller.CanUseGameplayInput() && Controller.GetDisplayedTarget() == *Table)
                {
                    bCampTableKeyHeld = SendCampTableKey(Controller, IE_Pressed);
                }
                return;
            }
            Table->Interact(Controller);
        }
        if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Missions)
        {
            return;
        }
        FText Error;
        if (!bRescueLaunched && !bReusePendingReport)
        {
            if (!Controller.GetRescuedHeroineIds().IsEmpty() || !CheckCampVisuals(World, false)
                || !Controller.TrySelectExpeditionMission(RescueMissionId, Error))
            {
                Finish(false, TEXT("clean Camp must show the Rescue mission with heroines unavailable"));
                return;
            }
            if (!bCapturedMission)
            {
                if (bVerifyRoomConnections)
                {
                    UE_LOG(LogRescueProbe, Display, TEXT("12D LIORA opened the Camp Table with mapped E and selected Rescue.Liora"));
                }
                if (Mode == ERescueProbeMode::FixedBranches)
                {
                    UE_LOG(LogRescueProbe, Display, TEXT("13C LIORA opened the Camp Table with mapped E and selected Rescue.Liora"));
                }
                if (FixedBranch != EFixedRescueBranch::None)
                {
                    UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA opened the Camp Table with mapped E, branch=%d live_attacks=%d"),
                        int32(FixedBranch), bLiveAttacks);
                }
                Capture(TEXT("RescueTable.png"));
                bCapturedMission = true;
                return;
            }
            Controller.OpenPreparationPage();
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation)
            {
                Finish(false, TEXT("could not prepare the rescue mission"));
                return;
            }
            bRescueLaunched = true;
            Controller.RequestLaunch();
            return;
        }
        if (!bRanRescue && !bReusePendingReport)
        {
            return;
        }
        const bool bShouldUnlock = ExpectsRescue();
        const auto Owned = Controller.GetRescuedHeroineIds();
        if (Owned.Contains(LioraId) != bShouldUnlock || Owned.Num() != (bShouldUnlock ? 1 : 0)
            || !CheckCampVisuals(World, bShouldUnlock))
        {
            Finish(false, TEXT("Camp heroine visibility and persisted rescue unlock disagree"));
            return;
        }
        if (!Controller.TrySelectExpeditionMission(RescueMissionId, Error))
        {
            Finish(false, TEXT("the rescue mission card is missing on return"));
            return;
        }
        Controller.OpenPreparationPage();
        if (!bShouldUnlock)
        {
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation || !CompletedRescueRunId.IsValid())
            {
                Finish(false, TEXT("incomplete rescue cannot be retried from Camp"));
                return;
            }
            bCheckingFreshRetry = true;
            Controller.RequestLaunch();
            return;
        }
        if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Missions)
        {
            Finish(false, TEXT("completed rescue can still be prepared"));
            return;
        }
        if (FixedBranch != EFixedRescueBranch::None)
        {
            if (!Controller.TrySelectExpeditionMission(TEXT("Hunt.Stonebreaker"), Error))
            {
                Finish(false, TEXT("Stonebreaker Hunt is missing from the Table after verified rescue"));
                return;
            }
            Controller.OpenPreparationPage();
            if (Controller.GetCurrentPage() != EGirlSaviorCampPage::Preparation
                || Controller.GetDraft().GetMissionId() != FName(TEXT("Hunt.Stonebreaker")))
            {
                Finish(false, TEXT("Stonebreaker Hunt did not unlock at the Table after verified rescue"));
                return;
            }
            UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA Hunt.Stonebreaker preparation available"));
            Controller.RequestBack();
        }
        if (!Controller.TrySelectExpeditionMission(TEXT("WeaponSearch.Shotgun"), Error))
        {
            Finish(false, TEXT("weapon expedition unavailable on return"));
            return;
        }
        Controller.OpenPreparationPage();
        Controller.AssignSupportSlot(1, TEXT("StaticTrace"));
        const auto Picks = Controller.GetDraft().GetAbilityIds();
        const bool bSlotAssigned = Picks.IsValidIndex(1) && Picks[1] == FName(TEXT("StaticTrace"));
        if (bSlotAssigned != bShouldUnlock)
        {
            Finish(false, TEXT("Camp support slot disagrees with saved rescue ownership"));
            return;
        }
        Capture(TEXT("RescueReturnSupport.png"));
        bCampAssignmentChecked = true;
    }

    bool CheckRescueResult(const UGirlSaviorCampaignSaveSubsystem& Campaign, const FGirlSaviorExpeditionReceipt& Result) const
    {
        const auto* State = Campaign.GetCommittedCampaignState();
        const bool bCompleted = ExpectsRescue();
        const auto Ending = Mode == ERescueProbeMode::Success ? EGirlSaviorExpeditionEnding::FinalExit
            : ExpectsDefeat() ? EGirlSaviorExpeditionEnding::Defeated : EGirlSaviorExpeditionEnding::EarlyExit;
        const auto& Request = Result.Report.Request;
        if (!State || !Result.bHasFullReport || Result.MissionId != RescueMissionId || Request.Ending != Ending
            || Request.Objective.bCompleted != bCompleted || Request.Objective.ObjectiveId != LioraId
            || State->RescueObjectiveReceipts.Num() != (bCompleted ? 1 : 0)
            || !State->Warehouse.OrderIndependentCompareEqual(Result.ResourceCredits))
        {
            return false;
        }
        const int32 RiskAward = bOpenedFixedRiskCache || (!bRescueLaunched && FixedBranch == EFixedRescueBranch::Loop) ? 2 : 0;
        if (!bCompleted)
        {
            if (bLiveAttacks)
            {
                return Result.ResourceCredits.FindRef(TEXT("BuildingMaterials")) >= 4 + RiskAward
                    && Request.BagRows.Num() == Result.ResourceCredits.Num()
                    && Algo::AllOf(Request.BagRows, [&Result](const auto& Row)
                    {
                        return Row.OriginalCount > 0 && Result.ResourceCredits.FindRef(Row.MaterialId) == Row.OriginalCount;
                    });
            }
            return Result.ResourceCredits.Num() == 1
                && Result.ResourceCredits.FindRef(TEXT("BuildingMaterials")) == (ExpectsDefeat() ? 2 : 4 + RiskAward);
        }
        const auto& Objective = State->RescueObjectiveReceipts[0];
        if (Objective.RunId != Result.RunId || Objective.MissionId != RescueMissionId || Objective.HeroineId != LioraId
            || Objective.Awards.Num() != 4)
        {
            return false;
        }
        TMap<FName, int32> ExpectedBag = {
            {TEXT("EchoThread"), 4}, {TEXT("ResonancePrism"), 1}, {TEXT("BuildingMaterials"), 4}, {TEXT("MountingAssembly"), 1}
        };
        for (const auto& Award : Objective.Awards)
        {
            if (ExpectedBag.FindRef(Award.MaterialId) != Award.Count)
            {
                return false;
            }
        }
        if (!ExpectsDefeat())
        {
            ExpectedBag.FindChecked(TEXT("BuildingMaterials")) += 4 + RiskAward;
        }
        if (Mode == ERescueProbeMode::Success)
        {
            FName UniqueAwardId = FinalCacheAwardId;
            FString ExpectedAwardArg;
            if (UniqueAwardId.IsNone() && FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorRescueExpectedFinalAward="), ExpectedAwardArg))
            {
                UniqueAwardId = FName(*ExpectedAwardArg);
            }
            if (UniqueAwardId.IsNone() && !bRescueLaunched)
            {
                const auto* Extra = Request.BagRows.FindByPredicate([&ExpectedBag](const auto& Row)
                {
                    return Row.OriginalCount == ExpectedBag.FindRef(Row.MaterialId) + 1;
                });
                UniqueAwardId = Extra ? Extra->MaterialId : NAME_None;
            }
            if (UniqueAwardId.IsNone())
            {
                return false;
            }
            ++ExpectedBag.FindOrAdd(UniqueAwardId);
        }
        if (bLiveAttacks)
        {
            for (const auto& Required : ExpectedBag)
            {
                const auto* Row = Request.BagRows.FindByPredicate([&Required](const auto& Candidate)
                {
                    return Candidate.MaterialId == Required.Key;
                });
                if (!Row || Row->OriginalCount < Required.Value)
                {
                    return false;
                }
            }
        }
        else if (Request.BagRows.Num() != ExpectedBag.Num())
        {
            return false;
        }
        TMap<FName, int32> ExpectedCredits;
        for (const auto& Row : Request.BagRows)
        {
            const int32 Count = bLiveAttacks ? Row.OriginalCount : ExpectedBag.FindRef(Row.MaterialId);
            if (Count <= 0 || Row.OriginalCount != Count)
            {
                return false;
            }
            const int32 Credit = ExpectsDefeat() ? Count / 2 : Count;
            if (Credit > 0)
            {
                ExpectedCredits.Add(Row.MaterialId, Credit);
            }
        }
        return Result.ResourceCredits.OrderIndependentCompareEqual(ExpectedCredits);
    }

    bool CheckChargeHUD(const AGirlSaviorCharacter& Hero, float ExpectedCharge)
    {
        TArray<UUserWidget*> Vitals;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(&Hero, Vitals, UGirlSaviorCombatVitalsWidget::StaticClass(), false);
        for (const UUserWidget* Widget : Vitals)
        {
            const auto* Bar = Cast<UProgressBar>(Widget->GetWidgetFromName(TEXT("RescueChargeBar")));
            const auto* Time = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("RescueChargeTime")));
            if (Bar && Time && !Time->GetText().IsEmpty() && Time->GetVisibility() == ESlateVisibility::HitTestInvisible
                && FMath::IsNearlyEqual(Bar->GetPercent(), ExpectedCharge, 0.06f))
            {
                return true;
            }
        }
        return false;
    }

    static AGirlSaviorLootCache* FindCache(const AGirlSaviorExpeditionRoute& Route, FName CacheId)
    {
        for (AGirlSaviorLootCache* Cache : Route.LootCaches)
        {
            if (IsValid(Cache) && Cache->CacheId == CacheId)
            {
                return Cache;
            }
        }
        return nullptr;
    }

    static void MoveToCache(AGirlSaviorCharacter& Hero, const AGirlSaviorLootCache& Cache)
    {
        FVector Location = Cache.InteractionVolume->GetComponentLocation();
        Location.Z = Hero.GetActorLocation().Z;
        MoveWithCamera(Hero, Location);
    }

    void DefeatHero(AGirlSaviorCharacter& Hero)
    {
        FGirlSaviorDamageSpec Fatal;
        Fatal.Physical = 100000.f;
        Fatal.Delivery = EGirlSaviorDamageDelivery::Area;
        Fatal.Origin = Hero.GetActorLocation();
        Hero.GetDamageReceiver()->ResolveDamage(Fatal);
        bExitRequested = !Hero.GetDamageReceiver()->IsAlive();
        if (!bExitRequested)
        {
            Finish(false, TEXT("the lethal damage did not defeat the hero"));
        }
    }

#if WITH_DEV_AUTOMATION_TESTS
    bool StageCampfireForSaveCheck(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        if (Route.Campfire)
        {
            const FVector OriginalLocation = Hero.GetActorLocation();
            MoveWithCamera(Hero, Route.Campfire->GetActorLocation());
            const bool bIgnited = Route.Campfire->TryIgnite(Encounter);
            MoveWithCamera(Hero, OriginalLocation);
            return bIgnited;
        }
        UWorld& World = *Hero.GetWorld();
        const FVector OriginalLocation = Hero.GetActorLocation();
        // Isolate the timer from the live approach and cache checks in this save-fault probe.
        const FTransform Transform(OriginalLocation + FVector(100000, 100000, 0));
        auto* Boundary = World.SpawnActorDeferred<AGirlSaviorSafeArea>(AGirlSaviorSafeArea::StaticClass(), Transform);
        auto* Campfire = World.SpawnActor<AGirlSaviorExpeditionCampfire>(Transform.GetLocation(), FRotator::ZeroRotator);
        if (!Boundary || !Campfire)
        {
            return false;
        }
        Boundary->bStartsActive = false;
        Boundary->FinishSpawning(Transform);
        Campfire->SourceId = TEXT("Campfire.SaveFixture");
        Campfire->Boundary = Boundary;
        Route.Campfire = Campfire;
        Campfire->BindToEncounter(Encounter);
        MoveWithCamera(Hero, Transform.GetLocation());
        const bool bIgnited = Campfire->TryIgnite(Encounter);
        MoveWithCamera(Hero, OriginalLocation);
        return bIgnited;
    }

    void UnbindObjectiveAwards()
    {
        if (auto* Encounter = ObjectiveAwardEncounter.Get())
        {
            Encounter->GetExpeditionLoot().OnLootCommitted.Remove(ObjectiveAwardHandle);
        }
        ObjectiveAwardEncounter.Reset();
        ObjectiveAwardHandle.Reset();
    }

    bool HandleReadbackAndExit(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, AGirlSaviorCharacter& Hero)
    {
        FText Error;
        if (bWaitingForResumedWave)
        {
            if (Encounter.GetRunState() != EGirlSaviorRunState::Active || !Route.IsObjectiveComplete())
            {
                Finish(false, TEXT("the resumed rescue stopped before a fresh wave could commit"));
                return true;
            }
            if (Encounter.GetLastCommittedGroupTime() <= LastGroupTimeBeforePendingExit)
            {
                return true;
            }
            UE_LOG(LogRescueProbe, Display, TEXT("Rescue extraction retry committed a fresh wave at %.3fs (previous %.3fs)"),
                Encounter.GetLastCommittedGroupTime(), LastGroupTimeBeforePendingExit);
            bWaitingForResumedWave = false;
            bExitRequested = Route.TryInteract(Hero, Error);
            if (!bExitRequested)
            {
                Finish(false, TEXT("the resumed hero could not retry the early exit after a fresh wave"));
            }
            return true;
        }
        if ((Mode != ERescueProbeMode::RetryExit && Mode != ERescueProbeMode::DefeatPending)
            || Route.GetRescuePhase() != EGirlSaviorRescuePhase::AwaitingCommit)
        {
            return false;
        }
        auto* Profile = Hero.GetGameInstance()->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        if (!bReadbackFaultArmed)
        {
            if (bCheckCampfireSave && !StageCampfireForSaveCheck(Encounter, Route, Hero))
            {
                Finish(false, TEXT("the temporary campfire could not ignite for the save check"));
                return true;
            }
            Profile->SetTestReadbackUnavailable(true);
            ObjectiveAwardEncounter = &Encounter;
            ObjectiveAwardHandle = Encounter.GetExpeditionLoot().OnLootCommitted.AddLambda([this](const FGirlSaviorLootCommit& Commit)
            {
                if (Commit.SourceKind == EGirlSaviorLootSourceKind::Objective)
                {
                    ++PublishedObjectiveAwards;
                }
            });
            bReadbackFaultArmed = true;
        }
        else if (Encounter.GetRunState() == EGirlSaviorRunState::ExtractionSavePending)
        {
            const auto* Campfire = bCheckCampfireSave ? Route.Campfire.Get() : nullptr;
            if (bCheckCampfireSave)
            {
                if (!IsValid(Campfire) || !IsValid(Campfire->Boundary))
                {
                    Finish(false, TEXT("the save check lost its campfire fixture"));
                    return true;
                }
                if (Mode == ERescueProbeMode::DefeatPending)
                {
                    if (Campfire->GetCampfirePhase() != EGirlSaviorCampfirePhase::Spent
                        || Campfire->Boundary->IsProtectionActive() || Campfire->GetRemainingBurnSeconds() != 0.0)
                    {
                        Finish(false, TEXT("the pending defeat save retained the campfire"));
                        return true;
                    }
                    UE_LOG(LogRescueProbe, Display, TEXT("8B campfire pending defeat cleared protection before save retry"));
                }
                else
                {
                    const double Remaining = Campfire->GetRemainingBurnSeconds();
                    if (!Hero.GetWorld()->IsPaused() || !Campfire->Boundary->IsProtectionActive()
                        || Campfire->GetCampfirePhase() != EGirlSaviorCampfirePhase::Burning || Remaining <= 0.0)
                    {
                        Finish(false, TEXT("the pending nonlethal exit lost its paused campfire"));
                        return true;
                    }
                    if (!bCampfirePauseSampleReady)
                    {
                        if (!CampfireSavePauseTicker.IsValid())
                        {
                            CampfireRemainingAtPause = Remaining;
                            const TWeakObjectPtr<UWorld> PausedWorld(Hero.GetWorld());
                            // World post-actor callbacks stop while paused.
                            CampfireSavePauseTicker = FTSTicker::GetCoreTicker().AddTicker(
                                FTickerDelegate::CreateLambda([this, PausedWorld](float)
                                {
                                    CampfireSavePauseTicker.Reset();
                                    bCampfirePauseSampleReady = true;
                                    Tick(PausedWorld.Get(), LEVELTICK_PauseTick, 0.f);
                                    return false;
                                }), 0.25f);
                        }
                        return true;
                    }
                    if (!FMath::IsNearlyEqual(Remaining, CampfireRemainingAtPause, 0.001))
                    {
                        Finish(false, TEXT("the pending nonlethal exit advanced the paused burn"));
                        return true;
                    }
                }
            }
            const auto WaveStatePreserved = [&Encounter, this]()
            {
                return Encounter.GetReservedEnemyCount() == 0
                    && Encounter.GetLastCommittedGroupTime() == LastGroupTimeBeforePendingExit;
            };
            Profile->SetTestReadbackUnavailable(false);
            if (Mode == ERescueProbeMode::DefeatPending)
            {
                if (!Encounter.RetryExtractionSave(Error) || Encounter.GetRunState() != EGirlSaviorRunState::Defeated
                    || !Route.IsObjectiveComplete() || PublishedObjectiveAwards != 0)
                {
                    Finish(false, TEXT("defeat must adopt the rescue without publishing a live loot event"));
                }
                return true;
            }
            if (Encounter.bWavesEnabled && !WaveStatePreserved())
            {
                Finish(false, TEXT("pending extraction must cancel its reservation and preserve the group clock"));
                return true;
            }
            Profile->SetTestWriteFailure(true);
            const bool bSettled = Encounter.RetryExtractionSave(Error);
            Profile->SetTestWriteFailure(false);
            if (bSettled || Encounter.GetRunState() != EGirlSaviorRunState::Active || !Route.IsObjectiveComplete()
                || Route.RescuePortal->RescueSubjectVisual->IsVisible() || PublishedObjectiveAwards != 1)
            {
                Finish(false, TEXT("a failed exit did not resume with one adopted rescue and one loot event"));
                return true;
            }
            if (Campfire)
            {
                if (Hero.GetWorld()->IsPaused() || !Campfire->Boundary->IsProtectionActive()
                    || Campfire->GetCampfirePhase() != EGirlSaviorCampfirePhase::Burning
                    || !FMath::IsNearlyEqual(Campfire->GetRemainingBurnSeconds(), CampfireRemainingAtPause, 0.001))
                {
                    Finish(false, TEXT("the recoverable write resumed without the original burn clock"));
                    return true;
                }
                UE_LOG(LogRescueProbe, Display, TEXT("8B campfire pending exit resumed with %.3fs remaining"), CampfireRemainingAtPause);
            }
            if (Encounter.bWavesEnabled)
            {
                if (!WaveStatePreserved())
                {
                    Finish(false, TEXT("resume must keep the group clock and leave the canceled reservation released"));
                    return true;
                }
                UE_LOG(LogRescueProbe, Display, TEXT("Rescue extraction pending and resume preserved the %.3fs group clock and released %d reserved places"),
                    LastGroupTimeBeforePendingExit, ReservedEnemiesBeforePendingExit);
                bWaitingForResumedWave = true;
                return true;
            }
            bExitRequested = Route.TryInteract(Hero, Error);
            if (!bExitRequested)
            {
                Finish(false, TEXT("the resumed hero could not retry the early exit"));
            }
        }
        else if (Profile->GetCampaignSave()->HasUncertainWrite() && !bFaultExitStaged)
        {
            if (!bCapturedVerification)
            {
                if (!CheckChargeHUD(Hero, 1.f))
                {
                    Finish(false, TEXT("verification does not show the full charge bar"));
                    return true;
                }
                Capture(TEXT("RescueVerification.png"));
                bCapturedVerification = true;
                return true;
            }
            if (Mode == ERescueProbeMode::DefeatPending)
            {
                bFaultExitStaged = true;
                DefeatHero(Hero);
                return true;
            }
            if (!Encounter.bWavesEnabled || !bStagedWaveRetryApproach)
            {
                MoveWithCamera(Hero, Route.EarlyExtraction->GetActorLocation());
                if (Encounter.bWavesEnabled)
                {
                    // Free the quiet room's budget for a real reservation without crediting a kill.
                    for (auto* Enemy : Encounter.GetLivingEnemies())
                    {
                        Enemy->StopForEncounter();
                        Encounter.UnregisterEnemy(Enemy);
                        Enemy->Destroy();
                    }
                    bStagedWaveRetryApproach = true;
                    return true;
                }
            }
            if (Encounter.bWavesEnabled)
            {
                ReservedEnemiesBeforePendingExit = Encounter.GetReservedEnemyCount();
                const auto* ExitRoom = Encounter.GetPhysicalHeroRoom();
                if (!ExitRoom || ExitRoom != Encounter.GetCurrentRoom() || !ExitRoom->bAllowsReinforcements
                    || !Route.EarlyExtraction->IsPawnInReach(Hero) || ReservedEnemiesBeforePendingExit == 0)
                {
                    return true;
                }
                LastGroupTimeBeforePendingExit = Encounter.GetLastCommittedGroupTime();
                if (LastGroupTimeBeforePendingExit < 0.0)
                {
                    Finish(false, TEXT("the retry probe requires a committed wave before staging extraction"));
                    return true;
                }
            }
            bFaultExitStaged = Route.TryInteract(Hero, Error);
            if (!bFaultExitStaged || PublishedObjectiveAwards != 0)
            {
                Finish(false, TEXT("the unresolved portal either prevented an early exit or awarded loot too soon"));
            }
        }
        return true;
    }
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    bool RetryCampTravel(AGirlSaviorCombatEncounter& Encounter, UWorld& World)
    {
        if (!bTravelFaultArmed)
        {
            return false;
        }
        auto* Session = World.GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
        const auto* Campaign = World.GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
        const auto* Result = Campaign->GetPendingExpeditionResult();
        if (!TravelRetryRunId.IsValid())
        {
            if (!Session->IsReturnPendingFrom(World))
            {
                return false;
            }
            if (!Result || !Result->Report.Request.Objective.bCompleted)
            {
                Finish(false, TEXT("return to Camp started before the rescue result was durable"));
                return true;
            }
            TravelRetryRunId = Result->RunId;
            TravelRetryGeneration = Campaign->GetGeneration();
            Session->InjectSurvivingOriginTravelFailureForTest(World);
            return true;
        }
        if (Session->IsReturnPendingFrom(World))
        {
            return true;
        }
        bTravelFaultArmed = false;
        FText Error;
        if (!Result || Result->RunId != TravelRetryRunId || Campaign->GetGeneration() != TravelRetryGeneration
            || Encounter.RetryExtractionSave(Error) || !Encounter.ReturnToCamp(Error) || !Session->IsReturnPendingFrom(World)
            || Campaign->GetGeneration() != TravelRetryGeneration || !Campaign->GetPendingExpeditionResult()
            || Campaign->GetPendingExpeditionResult()->RunId != TravelRetryRunId)
        {
            Finish(false, TEXT("Camp return failure did not reuse the committed result"));
        }
        else
        {
            UE_LOG(LogRescueProbe, Display, TEXT("Rescue Camp travel retry reused the committed run and generation"));
        }
        return true;
    }
#endif

    bool InjectRescueWalkInput(AGirlSaviorCharacter& Hero, const FVector& WorldDirection)
    {
        const auto* Controller = Cast<APlayerController>(Hero.GetController());
        const auto* Camera = Controller ? Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager) : nullptr;
        auto* Input = Controller ? Cast<UEnhancedPlayerInput>(Controller->PlayerInput) : nullptr;
        if (!RescueWalkAction.IsValid())
        {
            RescueWalkAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        }
        if (!Camera || !Input || !RescueWalkAction.IsValid())
        {
            Finish(false, TEXT("the rescue walk requires the local movement action and camera"));
            return false;
        }
        // The controller clears raw pawn movement and evaluates the camera-relative action every frame.
        const FVector ScreenRight = Camera->ToWorldMoveIntent(FVector2D(1, 0));
        const FVector ScreenForward = Camera->ToWorldMoveIntent(FVector2D(0, 1));
        const FVector2D Intent(FVector::DotProduct(WorldDirection, ScreenRight),
            FVector::DotProduct(WorldDirection, ScreenForward));
        if (bTraceWalking)
        {
            LastInjectedIntent = Intent;
            LastInjectionFrame = GFrameCounter;
        }
        if (WorldDirection.IsNearlyZero())
        {
            WalkingLeg = NAME_None;
            SidestepTarget.Reset();
        }
        Input->InjectInputForAction(RescueWalkAction.Get(), FInputActionValue(Intent));
        return true;
    }

    static FHitResult SweepWalkPath(const AGirlSaviorCharacter& Hero, FVector Direction, double LengthCm)
    {
        const auto* Capsule = Hero.GetCapsuleComponent();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RescueProbeWalkPath), false, &Hero);
        Query.AddIgnoredActors(Capsule->GetMoveIgnoreActors());
        Query.AddIgnoredComponents(Capsule->GetMoveIgnoreComponents());
        FHitResult Hit;
        const FVector Start = Capsule->GetComponentLocation();
        Hero.GetWorld()->SweepSingleByChannel(Hit, Start, Start + Direction * LengthCm, Capsule->GetComponentQuat(),
            Capsule->GetCollisionObjectType(), Capsule->GetCollisionShape(), Query,
            FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
        return Hit;
    }

    void WalkToward(AGirlSaviorCharacter& Hero, const FVector& Goal, FName Leg)
    {
        const FVector Position = Hero.GetActorLocation();
        const double Now = Hero.GetWorld()->GetTimeSeconds();
        const double Distance = FVector::Dist2D(Position, Goal);
        const FVector Direct = (Goal - Position).GetSafeNormal2D();
        if (WalkingLeg != Leg || (SidestepTarget.IsSet()
            && (FVector::Dist2D(Position, SidestepTarget.GetValue()) <= 22.0 || Now >= SidestepEndTime)))
        {
            WalkingLeg = Leg;
            WalkingGoal = Goal;
            SidestepTarget.Reset();
            NextProgressCheck = Now + 0.45;
            PreviousGoalDistance = Distance;
            NextWalkTrace = 0.0;
        }
        if (!SidestepTarget.IsSet() && Now >= NextProgressCheck)
        {
            if (PreviousGoalDistance - Distance < 6.0)
            {
                const FHitResult Blocked = SweepWalkPath(Hero, Direct, 85.0);
                auto* Enemy = Cast<AGirlSaviorEnemyCharacter>(Blocked.GetActor());
                if (Enemy && Enemy->GetDamageReceiver()->IsAlive())
                {
                    // A moving pursuer can pin a straight input against another pawn. Walk around it like a player.
                    constexpr double SidestepLengthCm = 185.0;
                    double BestClearance = 0.0;
                    FVector BestDirection = FVector::ZeroVector;
                    for (const double Angle : {70.0, -70.0, 100.0, -100.0, 135.0, -135.0, 165.0, -165.0})
                    {
                        const FVector Direction = Direct.RotateAngleAxis(Angle, FVector::UpVector);
                        const FHitResult Hit = SweepWalkPath(Hero, Direction, SidestepLengthCm);
                        const double Clearance = Hit.bBlockingHit ? Hit.Distance : SidestepLengthCm;
                        if (Clearance > BestClearance)
                        {
                            BestClearance = Clearance;
                            BestDirection = Direction;
                        }
                        if (!Hit.bBlockingHit)
                        {
                            break;
                        }
                    }
                    if (BestClearance >= 85.0)
                    {
                        SidestepTarget = Position + BestDirection * (BestClearance - 5.0);
                        SidestepEndTime = Now + 1.25;
                    }
                    else if (bVerifyCampfireBeforeFinalRescue && bClearPinnedGateFixture && Leg == TEXT("ForwardGate"))
                    {
                        // This traversal fixture suppresses attacks and has no weapon input to clear a pin.
                        FGirlSaviorDamageSpec FixtureHit;
                        FixtureHit.Physical = 10000.f;
                        FixtureHit.Magical = 10000.f;
                        FixtureHit.Delivery = EGirlSaviorDamageDelivery::Area;
                        const FName EnemyName = Enemy->GetFName();
                        Enemy->GetDamageReceiver()->ResolveDamage(FixtureHit);
                        UE_LOG(LogRescueProbe, Display, TEXT("Rescue gate fixture cleared blocking enemy %s clearance=%.1f"),
                            *EnemyName.ToString(), BestClearance);
                        return;
                    }
                    if (bTraceWalking)
                    {
                        UE_LOG(LogRescueProbe, Display, TEXT("Rescue walk obstacle leg=%s actor=%s component=%s normal=%s clearance=%.1f sidestep=%s"),
                            *Leg.ToString(), *GetNameSafe(Enemy), *GetNameSafe(Blocked.GetComponent()),
                            *Blocked.ImpactNormal.ToCompactString(), BestClearance,
                            SidestepTarget.IsSet() ? *SidestepTarget.GetValue().ToCompactString() : TEXT("none"));
                    }
                }
            }
            NextProgressCheck = Now + 0.45;
            PreviousGoalDistance = Distance;
        }
        const FVector Target = SidestepTarget.Get(Goal);
        InjectRescueWalkInput(Hero, (Target - Position).GetSafeNormal2D());
    }

    void TraceWalking(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorCharacter& Hero)
    {
        const double Now = FPlatformTime::Seconds();
        if (!bTraceWalking || WalkingLeg.IsNone() || Now < NextWalkTrace)
        {
            return;
        }
        NextWalkTrace = Now + 1.0;
        const auto* Controller = Cast<AGirlSaviorPlayerController>(Hero.GetController());
        const auto* Input = Controller ? Cast<UEnhancedPlayerInput>(Controller->PlayerInput) : nullptr;
        const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
        const auto* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
        const auto* Movement = Hero.GetCharacterMovement();
        const auto* Room = Encounter.GetPhysicalHeroRoom();
        const FVector Position = Hero.GetActorLocation();
        const FVector Target = SidestepTarget.Get(WalkingGoal);
        const FHitResult Hit = SweepWalkPath(Hero, (Target - Position).GetSafeNormal2D(), 85.0);
        const FVector2D Evaluated = Input && RescueWalkAction.IsValid()
            ? Input->GetActionValue(RescueWalkAction.Get()).Get<FVector2D>() : FVector2D::ZeroVector;
        UE_LOG(LogRescueProbe, Display, TEXT("Rescue walk trace leg=%s frame=%llu requestedFrame=%llu world=%.2f room=%s run=%d rescue=%d inZone=%d position=%s goal=%s steer=%s distance=%.1f velocity=%s acceleration=%s mode=%s/%u requested=%s evaluated=%s accepted=%s available=%d ignored=%d paused=%d focus=%d foreground=%d projectedBlocker=%s/%s"),
            *WalkingLeg.ToString(), GFrameCounter, LastInjectionFrame, Hero.GetWorld()->GetTimeSeconds(),
            Room ? *Room->RoomId.ToString() : TEXT("none"), static_cast<int32>(Encounter.GetRunState()),
            static_cast<int32>(Route.GetRescuePhase()), Route.IsHeroInRescueZone(Hero), *Position.ToCompactString(),
            *WalkingGoal.ToCompactString(), *Target.ToCompactString(), FVector::Dist2D(Position, WalkingGoal),
            *Movement->Velocity.ToCompactString(), *Movement->GetCurrentAcceleration().ToCompactString(),
            *Movement->GetMovementName(), Movement->CustomMovementMode, *LastInjectedIntent.ToString(), *Evaluated.ToString(),
            Controller ? *Controller->GetScreenMoveIntent().ToString() : TEXT("none"), Controller && Controller->CanUseGameplayInput(),
            Controller && Controller->IsMoveInputIgnored(), Hero.GetWorld()->IsPaused(), Viewport && Viewport->HasFocus(),
            Viewport && Viewport->IsForegroundWindow(), *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()));
    }

    static const FGirlSaviorRoomLink* FindForwardRescueLink(const AGirlSaviorExpeditionRoute& Route)
    {
        const auto* Arena = Route.GetRescueRoom();
        const FVector FinalExitLocation = Route.FinalExtraction->GetActorLocation();
        return Arena ? Arena->Neighbors.FindByPredicate([&FinalExitLocation](const auto& Link)
        {
            return Link.Room && Link.Room->ContainsPoint(FinalExitLocation);
        }) : nullptr;
    }

    static bool VerifyBoundGateSegment(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCombatDoor& Gate,
        const AGirlSaviorCharacter& Hero)
    {
        const UBoxComponent& Bounds = *Gate.Bounds;
        const FVector Extent = Bounds.GetScaledBoxExtent();
        const bool bThinnerAlongX = Extent.X < Extent.Y;
        const FVector Normal = bThinnerAlongX ? Bounds.GetComponentQuat().GetAxisX() : Bounds.GetComponentQuat().GetAxisY();
        const float CapsuleRadius = Hero.GetCapsuleComponent()->GetScaledCapsuleRadius();
        const FVector Offset = Normal * ((bThinnerAlongX ? Extent.X : Extent.Y) + CapsuleRadius + 65.0);
        const FVector Center = Bounds.GetComponentLocation();
        const FVector Start = Center - Offset;
        const FVector End = Center + Offset;
        const bool bUnprotected = !Encounter.CrossesSafeArea(Start, End, CapsuleRadius);
        const bool bAdmitted = Encounter.CanTraverseCombatSegment(Start, End, CapsuleRadius);
        const bool bPassed = bUnprotected && bAdmitted == Gate.IsOpen();
        UE_LOG(LogRescueProbe, Display, TEXT("12D LIORA bound gate segment %s open=%d admitted=%d clear_of_wards=%d"),
            bPassed ? TEXT("PASS") : TEXT("FAIL"), Gate.IsOpen(), bAdmitted, bUnprotected);
        return bPassed;
    }

    bool WalkThroughForwardGate(const AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorExpeditionRoute& Route, AGirlSaviorCharacter& Hero)
    {
        const auto* ForwardLink = FindForwardRescueLink(Route);
        if (!ForwardLink || !ForwardLink->Door || !ForwardLink->Door->IsOpen())
        {
            Finish(false, TEXT("verified evacuation must open the forward gate before the walking exit"));
            return false;
        }

        const auto& DoorBounds = *ForwardLink->Door->Bounds;
        if ((bVerifyRoomConnections || FixedBranch != EFixedRescueBranch::None) && !bOpenGateGuardVerified)
        {
            bOpenGateGuardVerified = VerifyBoundGateSegment(Encounter, *ForwardLink->Door, Hero);
            if (!bOpenGateGuardVerified)
            {
                Finish(false, TEXT("bound open rescue gate rejected its ward-free crossing segment"));
                return false;
            }
        }
        const FVector DoorCenter = DoorBounds.GetComponentLocation();
        const FVector ExitPosition = Route.FinalExtraction->GetActorLocation();
        const FVector DoorExtent = DoorBounds.GetScaledBoxExtent();
        const bool bDoorThinnerAlongX = DoorExtent.X < DoorExtent.Y;
        const FQuat DoorRotation = DoorBounds.GetComponentQuat();
        FVector DoorNormal = bDoorThinnerAlongX ? DoorRotation.GetAxisX() : DoorRotation.GetAxisY();
        if (FVector::DotProduct(DoorNormal, ExitPosition - DoorCenter) < 0.0)
        {
            DoorNormal = -DoorNormal;
        }
        if (!bWalkedThroughDoorway)
        {
            constexpr double ArrivalToleranceCm = 45.0;
            const double DoorHalfThicknessCm = bDoorThinnerAlongX ? DoorExtent.X : DoorExtent.Y;
            const FVector PastDoorway = DoorCenter + DoorNormal * (DoorHalfThicknessCm + 90.0);
            const FVector ToPastDoorway = PastDoorway - Hero.GetActorLocation();
            if (ToPastDoorway.SizeSquared2D() > FMath::Square(ArrivalToleranceCm))
            {
                WalkToward(Hero, PastDoorway, TEXT("ForwardGate"));
                return false;
            }
            bWalkedThroughDoorway = true;
        }
        if (Encounter.GetPhysicalHeroRoom() != ForwardLink->Room.Get() || !Route.FinalExtraction->IsPawnInReach(Hero))
        {
            WalkToward(Hero, ExitPosition, TEXT("FinalExit"));
            return false;
        }
        if (!InjectRescueWalkInput(Hero, FVector::ZeroVector))
        {
            return false;
        }
        Hero.GetCharacterMovement()->StopMovementImmediately();
        UE_LOG(LogRescueProbe, Display, TEXT("Rescue walked through the verified forward gate into %s at %.3fs"),
            *ForwardLink->Room->RoomId.ToString(), Hero.GetWorld()->GetTimeSeconds());
        return true;
    }

    void WalkRescueRetreatAndReturn(const AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorExpeditionRoute& Route, AGirlSaviorCharacter& Hero)
    {
        const FVector PortalLocation = Route.RescuePortal->GetActorLocation();
        const auto* ForwardLink = FindForwardRescueLink(Route);
        if (!ForwardLink || !ForwardLink->Door || ForwardLink->Door->IsOpen())
        {
            Finish(false, TEXT("the forward gate must stay closed during the walking retreat and return"));
            return;
        }

        const double Now = Hero.GetWorld()->GetTimeSeconds();
        constexpr double ArrivalToleranceCm = 50.0;
        if (!bWalkingBackToPortal)
        {
            const FVector EarlyExitLocation = Route.EarlyExtraction->GetActorLocation();
            const FVector RetreatLocation = EarlyExitLocation + (EarlyExitLocation - PortalLocation).GetSafeNormal2D() * 120.0;
            const FVector ToRetreatLocation = RetreatLocation - Hero.GetActorLocation();
            if (ResumeAt == 0.f)
            {
                if (ToRetreatLocation.SizeSquared2D() > FMath::Square(ArrivalToleranceCm))
                {
                    WalkToward(Hero, RetreatLocation, TEXT("Retreat"));
                    return;
                }
                if (Route.IsHeroInRescueZone(Hero) || Encounter.GetPhysicalHeroRoom() != Route.GetEntryRoom())
                {
                    Finish(false, TEXT("walking retreat did not reach the approach room outside the charge zone"));
                    return;
                }
                if (!InjectRescueWalkInput(Hero, FVector::ZeroVector))
                {
                    return;
                }
                Hero.GetCharacterMovement()->StopMovementImmediately();
                SavedFraction = Route.GetRescueChargeFraction();
                ResumeAt = Now + 0.6;
                UE_LOG(LogRescueProbe, Display, TEXT("Rescue walking retreat reached the approach at %.2fs charge=%.3f"),
                    Now, SavedFraction);
                return;
            }
            if (!bCapturedRetreat)
            {
                Capture(TEXT("RescueRetreat.png"));
                bCapturedRetreat = true;
            }
            if (!FMath::IsNearlyEqual(Route.GetRescueChargeFraction(), SavedFraction))
            {
                Finish(false, TEXT("portal charge advanced during the walking retreat pause"));
                return;
            }
            if (Now >= ResumeAt)
            {
                bWalkingBackToPortal = true;
            }
            return;
        }

        const FVector ToPortal = PortalLocation - Hero.GetActorLocation();
        if (ToPortal.SizeSquared2D() > FMath::Square(ArrivalToleranceCm) || !Route.IsHeroInRescueZone(Hero))
        {
            WalkToward(Hero, PortalLocation, TEXT("PortalReturn"));
            return;
        }
        if (!InjectRescueWalkInput(Hero, FVector::ZeroVector))
        {
            return;
        }
        Hero.GetCharacterMovement()->StopMovementImmediately();
        bVerifiedPause = true;
        UE_LOG(LogRescueProbe, Display, TEXT("Rescue walking return reached the charge zone at %.2fs charge=%.3f"),
            Now, Route.GetRescueChargeFraction());
    }

    bool ObserveLiveReinforcementApproach(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCharacter& Hero)
    {
        const double CommitTime = Encounter.GetLastCommittedGroupTime();
        if (CommitTime <= RescueActivationTime)
        {
            return false;
        }
        const auto LivingEnemies = Encounter.GetLivingEnemies();
        if (CommitTime > LatestReinforcementGroupTime)
        {
            LatestReinforcementOrigins.Reset();
            for (const auto* Enemy : LivingEnemies)
            {
                const TWeakObjectPtr<const AGirlSaviorEnemyCharacter> EnemyRef(Enemy);
                if (!ObservedRescueEnemies.Contains(EnemyRef))
                {
                    LatestReinforcementOrigins.Add(EnemyRef, Enemy->GetActorLocation());
                    ObservedRescueEnemies.Add(EnemyRef);
                }
            }
            LatestReinforcementGroupTime = CommitTime;
        }
        for (const auto* Enemy : LivingEnemies)
        {
            const auto EnemyRef = TWeakObjectPtr<const AGirlSaviorEnemyCharacter>(Enemy);
            const auto* Origin = LatestReinforcementOrigins.Find(EnemyRef);
            if (!Origin || !Enemy->GetDamageReceiver()->IsAlive())
            {
                continue;
            }
            if (FixedBranch != EFixedRescueBranch::None)
            {
                const auto* Route = Encounter.GetBoundExpeditionRoute();
                if (!Route || !Route->GetRescueRoom() || !Route->GetRescueRoom()->ContainsPoint(Enemy->GetActorLocation())
                    || FVector::DistSquared2D(*Origin, Enemy->GetActorLocation()) < FMath::Square(75.0))
                {
                    continue;
                }
            }
            const auto* Controller = Enemy->GetController();
            const auto* Following = Controller ? Controller->FindComponentByClass<UPathFollowingComponent>() : nullptr;
            const auto Path = Following ? Following->GetPath() : nullptr;
            if (!Path.IsValid() || !Path->IsValid() || Path->IsPartial() || Following->GetStatus() != EPathFollowingStatus::Moving)
            {
                continue;
            }
            const auto* Capsule = Enemy->GetCapsuleComponent();
            const FVector Offset(0, 0, Capsule->GetScaledCapsuleHalfHeight());
            const auto& Points = Path->GetPathPoints();
            const int32 NextIndex = static_cast<int32>(Following->GetNextPathIndex());
            if (!Points.IsValidIndex(NextIndex)
                || FVector::DistSquared2D(Points.Last().Location, Hero.GetActorLocation()) > FMath::Square(200.0))
            {
                continue;
            }
            FVector Previous = Enemy->GetActorLocation();
            bool bRouteClear = true;
            for (int32 Index = NextIndex; Index < Points.Num(); ++Index)
            {
                const FVector Next = Points[Index].Location + Offset;
                if (!Encounter.CanTraverseCombatSegment(Previous, Next, Capsule->GetScaledCapsuleRadius()))
                {
                    bRouteClear = false;
                    break;
                }
                Previous = Next;
            }
            if (bRouteClear)
            {
                UE_LOG(LogRescueProbe, Display,
                    TEXT("12D LIORA live reinforcement=%s commit=%.3fs gate=closed points=%d pathEnd=%s"),
                    *Enemy->GetName(), LatestReinforcementGroupTime, Points.Num(), *Previous.ToCompactString());
                if (FixedBranch != EFixedRescueBranch::None)
                {
                    UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA active reinforcement moved %.1fcm in the arena with the gate shut"),
                        FVector::Dist2D(*Origin, Enemy->GetActorLocation()));
                }
                return true;
            }
        }
        return false;
    }

    void WalkEarlyExtractionWithClosedGate(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        const auto* ForwardLink = FindForwardRescueLink(Route);
        if (!ForwardLink || !ForwardLink->Door || ForwardLink->Door->IsOpen() || Route.IsObjectiveComplete())
        {
            Finish(false, TEXT("early extraction requires the rescue gate to remain closed and the objective incomplete"));
            return;
        }
        if (!bClosedGateGuardVerified)
        {
            bClosedGateGuardVerified = VerifyBoundGateSegment(Encounter, *ForwardLink->Door, Hero);
            if (!bClosedGateGuardVerified)
            {
                Finish(false, TEXT("bound closed rescue gate admitted its ward-free crossing segment"));
                return;
            }
        }
        if (!bObservedClosedGateReinforcement)
        {
            bObservedClosedGateReinforcement = ObserveLiveReinforcementApproach(Encounter, Hero);
            return;
        }
        const FVector EarlyLocation = Route.EarlyExtraction->GetActorLocation();
        if (!Route.EarlyExtraction->IsPawnInReach(Hero) || Route.IsHeroInRescueZone(Hero)
            || Encounter.GetPhysicalHeroRoom() != Route.GetEntryRoom())
        {
            WalkToward(Hero, EarlyLocation, TEXT("EarlyExtraction"));
            return;
        }
        if (!InjectRescueWalkInput(Hero, FVector::ZeroVector))
        {
            return;
        }
        Hero.GetCharacterMovement()->StopMovementImmediately();
        FText Error;
        bExitRequested = Route.TryInteract(Hero, Error);
        if (!bExitRequested)
        {
            Finish(false, TEXT("the reached early exit rejected an incomplete rescue"));
            return;
        }
        Capture(TEXT("RescueRetreat.png"));
        UE_LOG(LogRescueProbe, Display, TEXT("12D LIORA walked to early extraction gate=closed objective=incomplete"));
    }

    bool VerifySavedCampfire(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        auto* Hearth = Route.Campfire.Get();
        if (!IsValid(Hearth) || !IsValid(Hearth->Boundary) || !Hearth->IsBoundToCurrentRun(Encounter)
            || Hearth->SourceId != FName(TEXT("Rescue.Liora.Campfire")))
        {
            Finish(false, TEXT("8D campfire smoke did not bind the saved Liora hearth"));
            return false;
        }
        auto* Controller = Cast<AGirlSaviorPlayerController>(Hero.GetController());
        const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
        FViewport* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
        if (!Viewport)
        {
            Finish(false, TEXT("8D campfire smoke requires a rendered gameplay viewport"));
            return false;
        }
        const double Now = Hero.GetWorld()->GetTimeSeconds();
        const auto Phase = Hearth->GetCampfirePhase();
        if (!CampfirePressTime.IsSet())
        {
            if (Phase != EGirlSaviorCampfirePhase::Unlit || Hearth->Boundary->IsProtectionActive())
            {
                Finish(false, TEXT("8D saved campfire did not start unlit"));
                return false;
            }
            if (!Hearth->IsPawnInReach(Hero))
            {
                MoveWithCamera(Hero, Hearth->GetActorLocation());
            }
            Controller->SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            if (!Controller->CanUseGameplayInput())
            {
                return false;
            }
            CampfirePressTime = Now;
            Controller->InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, EKeys::E,
                IE_Pressed, FPlatformTime::Cycles64()));
            if (Encounter.GetExpeditionUpgradeRun())
            {
                const TWeakObjectPtr<AGirlSaviorCombatEncounter> ObservedEncounter(&Encounter);
                const TWeakObjectPtr<AGirlSaviorPlayerController> ObservedController(Controller);
                CampfireUpgradeTicker = FTSTicker::GetCoreTicker().AddTicker(
                    FTickerDelegate::CreateLambda([this, ObservedEncounter, ObservedController](float)
                    {
                        auto* Current = ObservedEncounter.Get();
                        auto* Player = ObservedController.Get();
                        const auto* Run = Current ? Current->GetExpeditionUpgradeRun() : nullptr;
                        const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
                        if (!Current || !Player || !Run || FPlatformTime::Seconds() >= Deadline)
                        {
                            CampfireUpgradeTicker.Reset();
                            Finish(false, TEXT("campfire smoke could not reach its mandatory offer"));
                            return false;
                        }
                        if (!Offer || !Current->GetWorld()->IsPaused())
                        {
                            return true;
                        }
                        const auto Choice = *Offer;
                        FText Error;
                        CampfireUpgradeTicker.Reset();
                        if (!Current->TryConfirmExpeditionUpgrade(*Player, Choice.RunId, Choice.Source, Choice.CardIds[0], Error))
                        {
                            Finish(false, *Error.ToString());
                        }
                        return false;
                    }));
            }
            return false;
        }
        if (bCampfireInteractHeld && Now > CampfirePressTime.GetValue() + 0.05)
        {
            Controller->InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, EKeys::E,
                IE_Released, FPlatformTime::Cycles64()));
            bCampfireInteractHeld = false;
        }
        if (Phase == EGirlSaviorCampfirePhase::Unlit)
        {
            if (Now > CampfirePressTime.GetValue() + 0.5)
            {
                Finish(false, TEXT("8D mapped E did not ignite the saved Liora hearth"));
            }
            return false;
        }
        if (!CampfireIgnitionObserved.IsSet())
        {
            if (Phase != EGirlSaviorCampfirePhase::Burning || !Hearth->Boundary->IsProtectionActive())
            {
                Finish(false, TEXT("8D saved campfire ignition did not enable the ward"));
                return false;
            }
            CampfireIgnitionObserved = Now;
            CampfireRunId = Encounter.GetCampRunId();
            UE_LOG(LogRescueProbe, Display, TEXT("8D campfire package ignition: run=%s id=%s t=%.3f live=%d reserved=%d"),
                *CampfireRunId.ToString(), *Hearth->SourceId.ToString(), Now,
                Encounter.GetLivingEnemies().Num(), Encounter.GetReservedEnemyCount());
            Capture(TEXT("CampfireBurning.png"));
        }
        if (Phase == EGirlSaviorCampfirePhase::Burning)
        {
            const auto View = Route.GetInteractionView(Hero);
            if (!bCampfireFadeObserved && View.CampfireFadeSeconds.IsSet())
            {
                bCampfireFadeObserved = true;
                UE_LOG(LogRescueProbe, Display, TEXT("8D campfire package fade: run=%s t=%.3f remaining=%.3f seconds=%lld"),
                    *CampfireRunId.ToString(), Now, Hearth->GetRemainingBurnSeconds(), View.CampfireFadeSeconds.GetValue());
                Capture(TEXT("CampfireFading.png"));
            }
            return false;
        }
        if (!bCampfireFadeObserved || Hearth->Boundary->IsProtectionActive() || Hearth->GetRemainingBurnSeconds() != 0.0
            || !Route.GetInteractionView(Hero).bCampfireSpentNearby || !Hearth->IsPawnInReach(Hero)
            || !FMath::IsNearlyEqual(Now - CampfireIgnitionObserved.GetValue(), double(Hearth->BurnDurationSeconds), 0.25))
        {
            Finish(false, TEXT("8D saved campfire did not expire after its full burn"));
            return false;
        }
        FText Error;
        if (Route.TryInteract(Hero, Error))
        {
            Finish(false, TEXT("8D spent campfire accepted a second interaction"));
            return false;
        }
        UE_LOG(LogRescueProbe, Display, TEXT("8D campfire package spent: run=%s t=%.3f live=%d reserved=%d"),
            *CampfireRunId.ToString(), Now, Encounter.GetLivingEnemies().Num(), Encounter.GetReservedEnemyCount());
        Capture(TEXT("CampfireSpent.png"));
        return true;
    }

    TArray<FName> FindGeneratedPath(FName Start, FName End, EFixedRescueBranch Branch) const
    {
        const auto& Layout = GeneratedRecord.Layout;
        TArray<FName> Queue{Start};
        TMap<FName, FName> Previous{{Start, NAME_None}};
        for (int32 Index = 0; Index < Queue.Num() && !Previous.Contains(End); ++Index)
        {
            const FName Current = Queue[Index];
            for (const auto& Link : Layout.Connections)
            {
                if (Link.InsertKind == EGirlSaviorRoomInsert::Gate)
                {
                    continue;
                }
                const FName Next = Link.First.RoomInstanceId == Current ? Link.Second.RoomInstanceId
                    : (Link.Second.RoomInstanceId == Current ? Link.First.RoomInstanceId : NAME_None);
                if (Next.IsNone() || Previous.Contains(Next))
                {
                    continue;
                }
                const auto* Room = Layout.Rooms.FindByPredicate([Next](const auto& Row) { return Row.SlotId == Next; });
                if (!Room || (Branch == EFixedRescueBranch::Quiet && Room->bRiskBranch)
                    || (Branch == EFixedRescueBranch::Risk && !Room->bRiskBranch
                        && (Room->RoleId == TEXT("RepeatShooter") || Room->RoleId == TEXT("RepeatCharger"))))
                {
                    continue;
                }
                Previous.Add(Next, Current);
                Queue.Add(Next);
            }
        }
        TArray<FName> Path;
        if (Previous.Contains(End))
        {
            for (FName Id = End; !Id.IsNone(); Id = Previous.FindChecked(Id))
            {
                Path.Add(Id);
            }
            Algo::Reverse(Path);
        }
        return Path;
    }

    bool PrepareGeneratedJourney(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        const FGuid RunId = Encounter.GetCampRunId();
        FString Json;
        FString Error;
        if (!RunId.IsValid() || !Route.GeneratedRescueLayout || !Route.GeneratedAssemblyCatalog || !Route.GetRescueRoom()
            || !FFileHelper::LoadFileToString(Json, *GirlSavior::ExpeditionAssembly::GetDevelopmentLayoutRecordPath(RunId))
            || !GirlSavior::ExpeditionAssembly::TryDeserializeLayoutRecord(Json, GeneratedRecord, Error)
            || GeneratedRecord.RunId != RunId || GeneratedRecord.bAuthoredFallback
            || GeneratedRecord.Layout.PathLength != ExpectedGeneratedPathLength
            || GeneratedRecord.Layout.Rooms.Num() != Encounter.Rooms.Num())
        {
            Finish(false, *FString::Printf(TEXT("14D expected an admitted generated layout: %s"), *Error));
            return false;
        }
        const auto& Rooms = GeneratedRecord.Layout.Rooms;
        for (const auto& Row : Rooms)
        {
            const auto* Variant = Route.GeneratedAssemblyCatalog->Variants.FindByPredicate(
                [&Row](const auto& Candidate) { return Candidate.VariantId == Row.VariantId; });
            if (Variant && Variant->Type == EGirlSaviorExpeditionRoomContentType::Ordinary)
            {
                GeneratedOrdinaryRoomIds.Add(Row.SlotId);
                if (Row.RoleId == TEXT("Variable"))
                {
                    GeneratedSharedOrdinaryRoomId = Row.SlotId;
                }
            }
        }
        if (bRequireGeneratedOrdinarySample && (!bLiveAttacks || GeneratedSharedOrdinaryRoomId.IsNone()))
        {
            Finish(false, TEXT("14D shared-wave observation requires enabled attacks and a recorded Ordinary variant."));
            return false;
        }
        const auto* Approach = Rooms.FindByPredicate([](const auto& Row) { return Row.RoleId == TEXT("QuietApproach"); });
        const auto* Risk = Rooms.FindByPredicate([](const auto& Row) { return Row.RoleId == TEXT("RepeatCharger") && Row.bRiskBranch; });
        const auto* Early = Rooms.FindByPredicate([](const auto& Row) { return Row.RoleId == TEXT("EarlyExit"); });
        if (!Approach || !Risk || !Early)
        {
            Finish(false, TEXT("14D generated record is missing the expected approach, risk or early exit identity."));
            return false;
        }
        GeneratedApproachRoomId = Approach->SlotId;
        GeneratedRiskCacheRoomId = Risk->SlotId;
        GeneratedEarlyRoomId = Early->SlotId;
        const EFixedRescueBranch FirstBranch = FixedBranch == EFixedRescueBranch::Risk ? EFixedRescueBranch::Risk : EFixedRescueBranch::Quiet;
        const FName Arena = Route.GetRescueRoom()->RoomId;
        const FName FirstEnd = Mode == ERescueProbeMode::EarlyExit ? GeneratedEarlyRoomId
            : (Mode == ERescueProbeMode::BranchAbort ? GeneratedRiskCacheRoomId : GeneratedApproachRoomId);
        GeneratedApproachPath = FindGeneratedPath(GeneratedRecord.EntryRoomId, FirstEnd,
            Mode == ERescueProbeMode::BranchAbort ? EFixedRescueBranch::Risk : FirstBranch);
        if (const auto* Pocket = Rooms.FindByPredicate([](const auto& Row) { return Row.RoleId == TEXT("Pocket"); });
            Pocket && FixedBranch == EFixedRescueBranch::Loop)
        {
            const auto ToPocket = FindGeneratedPath(GeneratedRecord.EntryRoomId, Pocket->SlotId, FirstBranch);
            if (ToPocket.Num() >= 2)
            {
                const FName Parent = ToPocket[ToPocket.Num() - 2];
                const int32 ParentIndex = GeneratedApproachPath.IndexOfByKey(Parent);
                if (ParentIndex != INDEX_NONE)
                {
                    GeneratedApproachPath.Insert(Pocket->SlotId, ParentIndex + 1);
                    GeneratedApproachPath.Insert(Parent, ParentIndex + 2);
                }
            }
        }
        if (FixedBranch == EFixedRescueBranch::Loop)
        {
            const auto RiskReturn = FindGeneratedPath(GeneratedApproachRoomId, FixedForkRoom, EFixedRescueBranch::Risk);
            if (RiskReturn.Num() < 2)
            {
                Finish(false, TEXT("14D generated loop is missing its risk leg."));
                return false;
            }
            GeneratedApproachPath.Append(RiskReturn.GetData() + 1, RiskReturn.Num() - 1);
            for (int32 Index = RiskReturn.Num() - 2; Index >= 0; --Index)
            {
                GeneratedApproachPath.Add(RiskReturn[Index]);
            }
        }
        if (Mode != ERescueProbeMode::EarlyExit && Mode != ERescueProbeMode::BranchAbort)
        {
            GeneratedApproachPath.Add(Arena);
        }
        GeneratedRetreatPath = FindGeneratedPath(Mode == ERescueProbeMode::BranchAbort ? FirstEnd : Arena,
            GeneratedEarlyRoomId, FixedBranch == EFixedRescueBranch::Quiet && Mode != ERescueProbeMode::BranchAbort
                ? EFixedRescueBranch::Quiet : EFixedRescueBranch::Risk);
        if (GeneratedApproachPath.Num() < 2 || GeneratedRetreatPath.Num() < 2)
        {
            Finish(false, TEXT("14D could not derive both traversal legs from the admitted openings."));
            return false;
        }
        GeneratedRetreatPath.RemoveAt(0);
        GeneratedStartTime = Hero.GetWorld()->GetTimeSeconds();
        ObservedGeneratedDamage = Hero.GetDamageReceiver();
        GeneratedDamageHandle = Hero.GetDamageReceiver()->OnDamagePresentation.AddLambda(
            [this](AActor&, const FGirlSaviorDamageResult& Hit)
            {
                if (Hit.HealthLost > 0.0 || Hit.BarrierLost > 0.0 || Hit.SupportBarrierLost > 0.0)
                {
                    ++GeneratedHits;
                    GeneratedHealthLost += Hit.HealthLost;
                }
            });
        UE_LOG(LogRescueProbe, Display, TEXT("14D GENERATED admitted run=%s seed=%d path=%d placements=%d branch=%d attacks=%d pocket=%d"),
            *RunId.ToString(), GeneratedRecord.Layout.Request.Seed, ExpectedGeneratedPathLength, Rooms.Num(),
            int32(FixedBranch), bLiveAttacks, GeneratedRecord.Layout.bHasPocket);
        return true;
    }

    void UnbindGeneratedDamage()
    {
        if (auto* Receiver = ObservedGeneratedDamage.Get())
        {
            Receiver->OnDamagePresentation.Remove(GeneratedDamageHandle);
        }
        ObservedGeneratedDamage.Reset();
        GeneratedDamageHandle.Reset();
    }

    TArray<FName> MakeFixedPath() const
    {
        if (ExpectedGeneratedPathLength != 0)
        {
            return GeneratedApproachPath;
        }
        TArray<FName> Path = {TEXT("Supply.Entry"), TEXT("Rescue.Liora.IntroPursuer"),
            TEXT("Rescue.Liora.IntroShooter"), TEXT("Rescue.Liora.IntroCharger"), FixedEarlyExitRoom};
        if (Mode == ERescueProbeMode::EarlyExit)
        {
            return Path;
        }
        Path.Append({TEXT("Rescue.Liora.RepeatShooter"), TEXT("Rescue.Liora.RepeatCharger"), FixedForkRoom,
            FixedBranch == EFixedRescueBranch::Risk ? FixedRiskRoom : FixedQuietRoom});
        if (Mode != ERescueProbeMode::BranchAbort)
        {
            Path.Add(FixedMergeRoom);
            if (FixedBranch == EFixedRescueBranch::Loop)
            {
                Path.Append({FixedRiskRoom, FixedForkRoom, FixedRiskRoom, FixedMergeRoom});
            }
            Path.Add(TEXT("Supply.Storage"));
        }
        return Path;
    }

    TArray<FName> MakeFixedRetreatPath(bool bFromArena) const
    {
        if (ExpectedGeneratedPathLength != 0)
        {
            return GeneratedRetreatPath;
        }
        TArray<FName> Path;
        if (bFromArena)
        {
            Path.Append({FixedMergeRoom, FixedBranch == EFixedRescueBranch::Quiet ? FixedQuietRoom : FixedRiskRoom});
        }
        Path.Append({FixedForkRoom, TEXT("Rescue.Liora.RepeatCharger"), TEXT("Rescue.Liora.RepeatShooter"), FixedEarlyExitRoom});
        return Path;
    }

    static const AGirlSaviorCombatRoom* FindFixedRoom(const AGirlSaviorCombatEncounter& Encounter, FName RoomId)
    {
        const auto* Found = Encounter.Rooms.FindByPredicate([RoomId](const auto& Room)
        {
            return IsValid(Room) && Room->RoomId == RoomId;
        });
        return Found ? Found->Get() : nullptr;
    }

    bool WalkToFixedPoint(AGirlSaviorCharacter& Hero, const AGirlSaviorExpeditionInteractionPoint& Point)
    {
        if (!Point.IsPawnInReach(Hero) || !Hero.GetCharacterMovement()->IsMovingOnGround())
        {
            WalkToward(Hero, Point.InteractionVolume->GetComponentLocation(), Point.SourceId);
            return false;
        }
        InjectRescueWalkInput(Hero, FVector::ZeroVector);
        Hero.GetCharacterMovement()->StopMovementImmediately();
        return true;
    }

    bool WalkIntoFixedRescueZone(AGirlSaviorCharacter& Hero, const AGirlSaviorExpeditionRoute& Route)
    {
        const auto& Portal = *Route.RescuePortal;
        // An interaction can be in reach while the pawn center is still outside the charge volume.
        if (!Route.IsHeroInRescueZone(Hero))
        {
            WalkToward(Hero, Portal.InteractionVolume->GetComponentLocation(), Portal.SourceId);
            return false;
        }
        return WalkToFixedPoint(Hero, Portal);
    }

    bool CheckFixedCache(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero, FName CacheId, bool bAlreadyOpened, int32 ExpectedAward)
    {
        auto* Cache = FindCache(Route, CacheId);
        if (!Cache || !Cache->InteractionVolume)
        {
            Finish(false, TEXT("fixed rescue could not find the authored cache interaction"));
            return false;
        }
        if (!WalkToFixedPoint(Hero, *Cache))
        {
            return false;
        }
        const auto& Loot = Encounter.GetExpeditionLoot();
        const int32 Before = Loot.GetBagState().MaterialCounts.FindRef(TEXT("BuildingMaterials"));
        FText Error;
        if (Loot.IsCacheOpened(CacheId) != bAlreadyOpened || Route.TryInteract(Hero, Error) == bAlreadyOpened
            || Route.TryInteract(Hero, Error) || !Loot.IsCacheOpened(CacheId)
            || Loot.GetBagState().MaterialCounts.FindRef(TEXT("BuildingMaterials")) != Before + ExpectedAward)
        {
            Finish(false, TEXT("fixed rescue cache did not grant exactly its first award"));
            return false;
        }
        UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA cache=%s revisit=%d credited=%d"),
            *CacheId.ToString(), bAlreadyOpened, ExpectedAward);
        return true;
    }

    bool WalkFixedWaypoints(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero, const TCHAR* Leg, bool bVisitCaches)
    {
        if (!FixedWalkPath.IsValidIndex(FixedWalkIndex))
        {
            return true;
        }
        const FName RoomId = FixedWalkPath[FixedWalkIndex];
        const auto* Room = FindFixedRoom(Encounter, RoomId);
        if (!Room || !Room->Volume)
        {
            Finish(false, TEXT("fixed rescue waypoint has no bound combat room"));
            return false;
        }
        if (!bFixedWaypointReached)
        {
            const FVector Center = Room->Volume->GetComponentLocation();
            const bool bObserveOrdinary = bRequireGeneratedOrdinarySample && RoomId == GeneratedSharedOrdinaryRoomId
                && !bObservedGeneratedOrdinary;
            const bool bObserveIntro = bWaitForLiveIntroductions && Room->Profile && Room->Profile->bHasIntroduction
                && !ObservedLiveIntroRooms.Contains(RoomId) && !TimedOutLiveIntroRooms.Contains(RoomId);
            if ((bObserveIntro || bObserveOrdinary) && Encounter.GetPhysicalHeroRoom() == Room && FixedWalkIndex > 0)
            {
                const double Now = Hero.GetWorld()->GetTimeSeconds();
                double& WaitBegan = LiveIntroWaitStarts.FindOrAdd(RoomId, Now);
                if (bObserveOrdinary && Encounter.GetCurrentRoom() == Room && Encounter.GetLastCommittedGroupTime() >= WaitBegan)
                {
                    const auto* Row = GeneratedRecord.Layout.Rooms.FindByPredicate(
                        [RoomId](const auto& Placement) { return Placement.SlotId == RoomId; });
                    if (!Row)
                    {
                        Finish(false, TEXT("14D shared Ordinary room is absent from the source record."));
                        return false;
                    }
                    bObservedGeneratedOrdinary = true;
                    UE_LOG(LogRescueProbe, Display, TEXT("14D GENERATED ordinary room=%s profile=%s group_max=%d target=%d threshold=%d interval=%.3f hp_scale=%.3f damage_scale=%.3f group_t=%.3f"),
                        *RoomId.ToString(), *GetNameSafe(Room->Profile), Row->WaveSettings.MaximumGroupSize, Row->WaveSettings.TargetCount,
                        Row->WaveSettings.RefillThreshold, Row->WaveSettings.IntervalSeconds, Row->WaveSettings.EnemyHealthScale,
                        Row->WaveSettings.EnemyDamageScale, Encounter.GetLastCommittedGroupTime());
                }
                else if (Now - WaitBegan < 25.0)
                {
                    const auto* PreviousRoom = FindFixedRoom(Encounter, FixedWalkPath[FixedWalkIndex - 1]);
                    const FVector TowardOpening = PreviousRoom
                        ? (PreviousRoom->GetActorLocation() - Center).GetSafeNormal2D() : FVector::ZeroVector;
                    const FVector HoldingPoint = Center + TowardOpening * 800.0;
                    if (FVector::DistSquared2D(Hero.GetActorLocation(), HoldingPoint) > FMath::Square(90.0))
                    {
                        WalkToward(Hero, HoldingPoint, RoomId);
                    }
                    else
                    {
                        InjectRescueWalkInput(Hero, FVector::ZeroVector);
                    }
                    return false;
                }
                else if (ExpectedGeneratedPathLength != 0)
                {
                    Finish(false, *FString::Printf(TEXT("14D generated room did not produce its expected live wave: %s"), *RoomId.ToString()));
                    return false;
                }
                else
                {
                    TimedOutLiveIntroRooms.Add(RoomId);
                    UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA introduction timed out room=%s t=%.3f"), *RoomId.ToString(), Now);
                }
            }
            if (Encounter.GetPhysicalHeroRoom() != Room || !Hero.GetCharacterMovement()->IsMovingOnGround()
                || FVector::DistSquared2D(Hero.GetActorLocation(), Center) > FMath::Square(85.0))
            {
                WalkToward(Hero, Center, RoomId);
                return false;
            }
            const FName Profile = Room->Profile ? Room->Profile->GetFName() : NAME_None;
            const auto* PreviousProfile = FixedVisitedProfiles.Find(RoomId);
            if (PreviousProfile && *PreviousProfile != Profile)
            {
                Finish(false, TEXT("the authored profile changed on a fixed rescue revisit"));
                return false;
            }
            const auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement());
            UE_LOG(LogRescueProbe, Display,
                TEXT("13D LIORA leg=%s room=%s profile=%s revisit=%d t=%.3f dash_cooldown=%.3f run=%s"),
                Leg, *RoomId.ToString(), *Profile.ToString(), PreviousProfile != nullptr,
                Hero.GetWorld()->GetTimeSeconds(), Movement ? Movement->GetDashCooldownRemaining() : 0.0,
                *Encounter.GetCampRunId().ToString());
            if (RoomId == FixedForkRoom && !PreviousProfile)
            {
                Capture(TEXT("FixedRescueFork.png"));
            }
            FixedVisitedProfiles.Add(RoomId, Profile);
            bFixedWaypointReached = true;
        }
        if (bVisitCaches && RoomId == FixedEarlyExitRoom && !bOpenedFixedConstructionCache)
        {
            if (!CheckFixedCache(Encounter, Route, Hero, TEXT("Rescue.Liora.ConstructionCache"), false, 4))
            {
                return false;
            }
            bOpenedFixedConstructionCache = true;
            // Return to the room center before steering through the next seam.
            bFixedWaypointReached = false;
            return false;
        }
        if (bVisitCaches && RoomId == (ExpectedGeneratedPathLength != 0 ? GeneratedRiskCacheRoomId : FixedRiskRoom)
            && FixedBranch == EFixedRescueBranch::Loop
            && FixedRiskCacheCheckedAt != FixedWalkIndex)
        {
            if (!CheckFixedCache(Encounter, Route, Hero, TEXT("Rescue.Liora.RiskCache"), bOpenedFixedRiskCache,
                bOpenedFixedRiskCache ? 0 : 2))
            {
                return false;
            }
            bOpenedFixedRiskCache = true;
            FixedRiskCacheCheckedAt = FixedWalkIndex;
            bFixedWaypointReached = false;
            return false;
        }
        InjectRescueWalkInput(Hero, FVector::ZeroVector);
        bFixedWaypointReached = false;
        return ++FixedWalkIndex == FixedWalkPath.Num();
    }

    void SetFixedWalkPath(TArray<FName> Path)
    {
        FixedWalkPath = MoveTemp(Path);
        FixedWalkIndex = 0;
        bFixedWaypointReached = false;
    }

    void RequestFixedExit(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero, const AGirlSaviorExpeditionInteractionPoint& Point)
    {
        if (!WalkToFixedPoint(Hero, Point))
        {
            return;
        }
        const auto* Room = Encounter.GetPhysicalHeroRoom();
        FText Error;
        bExitRequested = Route.TryInteract(Hero, Error);
        if (!bExitRequested)
        {
            Finish(false, *Error.ToString());
            return;
        }
        UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA exit=%s room=%s objective=%d charge=%.4f t=%.3f run=%s"),
            *Point.SourceId.ToString(), Room ? *Room->RoomId.ToString() : TEXT("none"), Route.IsObjectiveComplete(),
            Route.GetRescueChargeFraction(), Hero.GetWorld()->GetTimeSeconds(), *Encounter.GetCampRunId().ToString());
        if (ExpectedGeneratedPathLength != 0)
        {
            const double Now = Hero.GetWorld()->GetTimeSeconds();
            GeneratedExtractionTime = Now;
            UE_LOG(LogRescueProbe, Display, TEXT("14D GENERATED extraction run=%s gameplay_s=%.3f rooms=%d charge_s=%.3f ordinary_pressure_s=%.3f retreat_s=%.3f retreat_cm=%.1f health_lost=%.2f hits=%d"),
                *Encounter.GetCampRunId().ToString(), Now - GeneratedStartTime, GeneratedVisitedRooms.Num(),
                GeneratedChargeSeconds, GeneratedOrdinaryPressureSeconds, GeneratedRetreatSeconds,
                GeneratedRetreatDistanceCm, GeneratedHealthLost, GeneratedHits);
        }
    }

    void WalkFixedRetreat(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero, bool bFromArena)
    {
        if (!bFixedRetreatStarted)
        {
            SetFixedWalkPath(MakeFixedRetreatPath(bFromArena));
            bFixedRetreatStarted = true;
            if (bFromArena)
            {
                auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement());
                const auto* Approach = FindFixedRoom(Encounter, ExpectedGeneratedPathLength != 0
                    ? GeneratedApproachRoomId : Route.FixedRescueRoute.ApproachRoomId);
                if (Movement && Approach && Movement->TryStartDash(
                    (Approach->GetActorLocation() - Hero.GetActorLocation()).GetSafeNormal2D()))
                {
                    bAwaitingGroundedRetreat = true;
                    return;
                }
                if (ExpectedGeneratedPathLength != 0 && (!Movement || Movement->GetDashCooldownRemaining() <= 0.0))
                {
                    Finish(false, TEXT("14D retreat requires a measured dash cooldown before walking."));
                    return;
                }
            }
        }
        if (bAwaitingGroundedRetreat)
        {
            const auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement());
            if (!Movement || !Movement->IsMovingOnGround())
            {
                return;
            }
            UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA retreat walking after dash cooldown=%.3f"),
                Movement->GetDashCooldownRemaining());
            if (ExpectedGeneratedPathLength != 0 && Movement->GetDashCooldownRemaining() <= 0.0)
            {
                Finish(false, TEXT("14D retreat entered its walking leg without a dash cooldown."));
                return;
            }
            bAwaitingGroundedRetreat = false;
        }
        if (ExpectedGeneratedPathLength != 0 && GeneratedRetreatSeconds == 0.0)
        {
            const FVector Location = Hero.GetActorLocation();
            if (GeneratedRetreatStartTime == 0.0)
            {
                GeneratedRetreatStartTime = Hero.GetWorld()->GetTimeSeconds();
            }
            else
            {
                GeneratedRetreatDistanceCm += FVector::Dist2D(Location, GeneratedRetreatPreviousLocation);
            }
            GeneratedRetreatPreviousLocation = Location;
        }
        if (bFromArena && !Route.IsHeroInRescueZone(Hero))
        {
            if (!bFixedChargeFrozen)
            {
                SavedFraction = Route.GetRescueChargeFraction();
                bFixedChargeFrozen = true;
                UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA left charge zone gate=closed charge=%.4f t=%.3f"),
                    SavedFraction, Hero.GetWorld()->GetTimeSeconds());
                Capture(TEXT("RescueRetreat.png"));
            }
            else if (!FMath::IsNearlyEqual(SavedFraction, Route.GetRescueChargeFraction()))
            {
                Finish(false, TEXT("rescue charge advanced during the fixed retreat outside the arena zone"));
                return;
            }
        }
        if (!WalkFixedWaypoints(Encounter, Route, Hero, TEXT("retreat"), false))
        {
            return;
        }
        if (ExpectedGeneratedPathLength != 0 && GeneratedRetreatSeconds == 0.0)
        {
            GeneratedRetreatSeconds = Hero.GetWorld()->GetTimeSeconds() - GeneratedRetreatStartTime;
        }
        if (Mode != ERescueProbeMode::Success)
        {
            if (bFromArena && (!bFixedChargeFrozen || SavedFraction <= 0.f || SavedFraction >= 1.f))
            {
                Finish(false, TEXT("early extraction did not preserve partial charge"));
                return;
            }
            RequestFixedExit(Encounter, Route, Hero, *Route.EarlyExtraction);
            return;
        }
        TArray<FName> ReturnPath;
        for (int32 Index = FixedWalkPath.Num() - 2; Index >= 0; --Index)
        {
            ReturnPath.Add(FixedWalkPath[Index]);
        }
        ReturnPath.Add(Route.GetRescueRoom()->RoomId);
        SetFixedWalkPath(MoveTemp(ReturnPath));
        bWalkingBackToPortal = true;
    }

    void WalkFixedReturn(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        if (!Route.IsHeroInRescueZone(Hero) && !FMath::IsNearlyEqual(SavedFraction, Route.GetRescueChargeFraction()))
        {
            Finish(false, TEXT("rescue charge advanced before the physical return to the zone"));
            return;
        }
        if (!WalkFixedWaypoints(Encounter, Route, Hero, TEXT("return"), false) || !WalkIntoFixedRescueZone(Hero, Route))
        {
            return;
        }
        bVerifiedPause = true;
        UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA returned to charge saved=%.4f current=%.4f t=%.3f"),
            SavedFraction, Route.GetRescueChargeFraction(), Hero.GetWorld()->GetTimeSeconds());
    }

    void CompleteFixedRescue(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero, const AGirlSaviorCombatDoor& Gate)
    {
        if (!bCapturedDeparture)
        {
            const auto* Campaign = Hero.GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
            const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
            if (!bObservedClosedGateReinforcement || !bFixedChargeFrozen || !bVerifiedPause
                || !State || State->RescueObjectiveReceipts.Num() != 1
                || State->RescueObjectiveReceipts[0].RunId != Encounter.GetCampRunId() || !Gate.IsOpen()
                || Route.GetActiveRescueWaveProfile(*Route.GetRescueRoom()) || Encounter.GetLivingEnemies().IsEmpty())
            {
                Finish(false, TEXT("verified rescue must publish one receipt, open the gate and return to quiet waves with an enemy alive"));
                return;
            }
            UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA evacuation verified gate=open live=%d t=%.3f run=%s"),
                Encounter.GetLivingEnemies().Num(), Hero.GetWorld()->GetTimeSeconds(), *Encounter.GetCampRunId().ToString());
            Capture(TEXT("RescueDeparture.png"));
            bCapturedDeparture = true;
            return;
        }
        if (!bWalkedToFinalExit)
        {
            bWalkedToFinalExit = WalkThroughForwardGate(Encounter, Route, Hero);
            if (bWalkedToFinalExit)
            {
                Capture(TEXT("RescueFinalExit.png"));
            }
            return;
        }
        if (FinalCacheAwardId.IsNone())
        {
            auto* Cache = FindCache(Route, TEXT("Rescue.Liora.FinalCache"));
            if (!Cache || !Cache->InteractionVolume)
            {
                Finish(false, TEXT("fixed rescue has no bound final cache"));
                return;
            }
            if (!WalkToFixedPoint(Hero, *Cache))
            {
                return;
            }
            const auto RunLoot = Encounter.GetExpeditionLoot().CaptureRunLoot();
            const auto* PresetCache = RunLoot.Caches.Find(Cache->CacheId);
            FText Error;
            if (!PresetCache || PresetCache->ResolvedAwards.Num() != 1 || PresetCache->ResolvedAwards[0].Count != 1
                || !Route.TryInteract(Hero, Error) || Route.TryInteract(Hero, Error))
            {
                Finish(false, TEXT("fixed rescue final cache failed its one-time award"));
                return;
            }
            FinalCacheAwardId = PresetCache->ResolvedAwards[0].MaterialId;
            UE_LOG(LogRescueProbe, Display, TEXT("Rescue final cache award: %s"), *FinalCacheAwardId.ToString());
            return;
        }
        RequestFixedExit(Encounter, Route, Hero, *Route.FinalExtraction);
    }

    void PrepareFixedLoopWaveBudget(AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorCharacter& Hero)
    {
        if (!bPrepareLoopWaveBudget || bLiveAttacks || FixedBranch != EFixedRescueBranch::Loop || !Route.ActiveRescueWaveProfile)
        {
            return;
        }
        const FVector HeroLocation = Hero.GetActorLocation();
        auto Enemies = Encounter.GetLivingEnemies();
        Enemies.Sort([&HeroLocation](const AGirlSaviorEnemyCharacter& A, const AGirlSaviorEnemyCharacter& B)
        {
            return FVector::DistSquared2D(A.GetActorLocation(), HeroLocation)
                > FVector::DistSquared2D(B.GetActorLocation(), HeroLocation);
        });
        const int32 Count = FMath::Max(0, Enemies.Num() - Route.ActiveRescueWaveProfile->RefillThreshold);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            auto* Enemy = Enemies[Index];
            Enemy->StopForEncounter();
            Encounter.UnregisterEnemy(Enemy);
            Enemy->Destroy();
        }
        UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA loop fixture prepared active wave budget retired=%d living=%d"),
            Count, Enemies.Num() - Count);
    }

    void RunFixedJourney(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        if (auto* Controller = Cast<AGirlSaviorPlayerController>(Hero.GetController()))
        {
            Controller->SetAllowBackgroundViewportInputForTest(true);
        }
        const auto RunState = Encounter.GetRunState();
        if (RunState == EGirlSaviorRunState::Waiting)
        {
            const auto* Entry = Route.GetEntryRoom();
            if (!Entry || Entry->bAllowsReinforcements || Entry->Profile)
            {
                Finish(false, TEXT("fixed rescue must start with a reinforcement-free room"));
                return;
            }
            WalkToward(Hero, Entry->Volume->GetComponentLocation(), Entry->RoomId);
            return;
        }
        if (RunState != EGirlSaviorRunState::Active || bExitRequested)
        {
            return;
        }
        bRanRescue = true;
        if (ExpectedGeneratedPathLength != 0 && !GeneratedRecord.RunId.IsValid() && !PrepareGeneratedJourney(Encounter, Route, Hero))
        {
            return;
        }
        const auto* ForwardLink = FindForwardRescueLink(Route);
        if (!bRescueLaunched || !Encounter.GetCampRunId().IsValid() || !Encounter.bWavesEnabled
            || !ForwardLink || !IsValid(ForwardLink->Door) || !Route.EarlyExtraction || !Route.RescuePortal
            || !Route.GetRescueRoom())
        {
            Finish(false, TEXT("fixed rescue requires a real Table launch with gates, waves and interactions bound"));
            return;
        }
        if (Route.IsObjectiveComplete())
        {
            CompleteFixedRescue(Encounter, Route, Hero, *ForwardLink->Door);
            return;
        }
        if (ForwardLink->Door->IsOpen())
        {
            Finish(false, TEXT("the fixed rescue gate opened before verified evacuation"));
            return;
        }
        if (!bFixedApproachWalked)
        {
            if (FixedWalkPath.IsEmpty())
            {
                SetFixedWalkPath(MakeFixedPath());
            }
            if (!WalkFixedWaypoints(Encounter, Route, Hero, TEXT("approach"), true))
            {
                return;
            }
            bFixedApproachWalked = true;
            if (bRequireGeneratedOrdinarySample && !bObservedGeneratedOrdinary)
            {
                Finish(false, TEXT("14D ordinary wave case did not observe a committed ordinary group on the shared slot."));
                return;
            }
        }
        if (Mode == ERescueProbeMode::EarlyExit)
        {
            RequestFixedExit(Encounter, Route, Hero, *Route.EarlyExtraction);
            return;
        }
        if (Mode == ERescueProbeMode::BranchAbort)
        {
            WalkFixedRetreat(Encounter, Route, Hero, false);
            return;
        }
        if (!bPortalStarted)
        {
            if (!WalkIntoFixedRescueZone(Hero, Route))
            {
                return;
            }
            if (!bCapturedReady)
            {
                PrepareFixedLoopWaveBudget(Encounter, Route, Hero);
                Capture(TEXT("RescueReady.png"));
                bCapturedReady = true;
                return;
            }
            FText Error;
            if (Route.GetRescuePhase() != EGirlSaviorRescuePhase::AwaitingActivation || Route.GetRescueChargeFraction() != 0.f
                || !Route.TryInteract(Hero, Error) || Route.TryInteract(Hero, Error) || !Route.IsHeroInRescueZone(Hero)
                || !Route.GetActiveRescueWaveProfile(*Route.GetRescueRoom())
                || !VerifyBoundGateSegment(Encounter, *ForwardLink->Door, Hero))
            {
                Finish(false, TEXT("fixed rescue did not activate one zero-progress charge with the active arena profile"));
                return;
            }
            bPortalStarted = true;
            RescueActivationTime = Hero.GetWorld()->GetTimeSeconds();
            for (const auto* Enemy : Encounter.GetLivingEnemies())
            {
                ObservedRescueEnemies.Emplace(Enemy);
            }
            return;
        }
        if (bVerifiedPause)
        {
            return;
        }
        if (bWalkingBackToPortal)
        {
            WalkFixedReturn(Encounter, Route, Hero);
            return;
        }
        if (bFixedRetreatStarted)
        {
            WalkFixedRetreat(Encounter, Route, Hero, true);
            return;
        }
        const float Charge = Route.GetRescueChargeFraction();
        if (!bCapturedPortal && Charge >= 0.05f)
        {
            if (!CheckChargeHUD(Hero, Charge))
            {
                Finish(false, TEXT("fixed rescue charge HUD disagrees with the active objective"));
                return;
            }
            Capture(TEXT("RescuePortal.png"));
            bCapturedPortal = true;
            return;
        }
        if (!bObservedClosedGateReinforcement)
        {
            bObservedClosedGateReinforcement = ObserveLiveReinforcementApproach(Encounter, Hero);
            if (!bObservedClosedGateReinforcement && Charge >= 0.75f)
            {
                Finish(false, TEXT("fixed rescue did not observe a new live reinforcement path with the final gate shut"));
            }
            return;
        }
        if (!bCapturedPortal)
        {
            return;
        }
        WalkFixedRetreat(Encounter, Route, Hero, true);
    }

    void RunFixedBranches(AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        static const FName RoomPath[] = {
            TEXT("Supply.Entry"), TEXT("Rescue.Liora.IntroPursuer"), TEXT("Rescue.Liora.IntroShooter"),
            TEXT("Rescue.Liora.IntroCharger"), TEXT("Rescue.Liora.EarlyExit"), TEXT("Rescue.Liora.RepeatShooter"),
            TEXT("Rescue.Liora.RepeatCharger"), TEXT("Rescue.Liora.Fork"), TEXT("Rescue.Liora.QuietBranch"),
            TEXT("Rescue.Liora.Approach"), TEXT("Rescue.Liora.RiskBranch"), TEXT("Rescue.Liora.Fork"),
            TEXT("Rescue.Liora.RiskBranch"), TEXT("Rescue.Liora.Approach"), TEXT("Supply.Storage")
        };
        const FName RoomId = RoomPath[FixedWaypointIndex];
        const auto* FoundRoom = Encounter.Rooms.FindByPredicate([RoomId](const auto& Room)
        {
            return IsValid(Room) && Room->RoomId == RoomId;
        });
        const auto* Room = FoundRoom ? FoundRoom->Get() : nullptr;
        const auto* ForwardLink = FindForwardRescueLink(Route);
        if (!bRescueLaunched || !Encounter.GetCampRunId().IsValid() || !Encounter.bWavesEnabled
            || !Room || !IsValid(Room->Volume) || !ForwardLink || !IsValid(ForwardLink->Door) || ForwardLink->Door->IsOpen())
        {
            Finish(false, TEXT("FixedBranches requires a real Camp launch, the fixed rooms, waves and a closed final gate"));
            return;
        }
        if (auto* Controller = Cast<AGirlSaviorPlayerController>(Hero.GetController()))
        {
            Controller->SetAllowBackgroundViewportInputForTest(true);
        }

        const bool bStart = FixedWaypointIndex == 0;
        const bool bIntroPursuerRoom = FixedWaypointIndex == 1;
        const auto RunState = Encounter.GetRunState();
        if (RunState != EGirlSaviorRunState::Active && !(bStart && RunState == EGirlSaviorRunState::Waiting))
        {
            Finish(false, TEXT("FixedBranches left the active rescue run before reaching the arena"));
            return;
        }
        if (bStart && (Room != Route.GetEntryRoom() || Room->bAllowsReinforcements || Room->Profile
            || Encounter.GetLastCommittedGroupTime() >= 0.0 || Encounter.GetReservedEnemyCount() != 0))
        {
            Finish(false, TEXT("FixedBranches start admitted reinforcements or has unexpected bindings"));
            return;
        }

        const FVector Center = Room->Volume->GetComponentLocation();
        if (bIntroPursuerRoom && !bFixedPursuerIntroCommitted && Encounter.GetPhysicalHeroRoom() == Room)
        {
            if (Encounter.GetLastCommittedGroupTime() >= 0.0)
            {
                const auto Living = Encounter.GetLivingEnemies();
                if (Encounter.GetCurrentRoom() != Room || !Room->Profile || !Room->Profile->bHasIntroduction
                    || Living.Num() != 1 || !Living[0]->Definition
                    || Living[0]->Definition->Role != EGirlSaviorEnemyRole::Pursuer)
                {
                    Finish(false, TEXT("FixedBranches first commitment was not the authored lone Pursuer"));
                    return;
                }
                bFixedPursuerIntroCommitted = true;
                UE_LOG(LogRescueProbe, Display, TEXT("13C LIORA intro commit room=%s profile=%s role=Pursuer t=%.3f"),
                    *RoomId.ToString(), *GetNameSafe(Room->Profile.Get()), Encounter.GetLastCommittedGroupTime());
            }
            else
            {
                if (!FixedIntroWaitUntil.IsSet())
                {
                    const auto* EntryRoom = Route.GetEntryRoom();
                    const FVector TowardEntry = (EntryRoom->Volume->GetComponentLocation() - Center).GetSafeNormal2D();
                    FixedIntroWaitingPoint = Center + TowardEntry * 800.0;
                    FixedIntroWaitUntil = Hero.GetWorld()->GetTimeSeconds() + 18.0;
                }
                const FVector FromHold = Hero.GetActorLocation() - FixedIntroWaitingPoint;
                if (FromHold.SizeSquared2D() > FMath::Square(90.0))
                {
                    WalkToward(Hero, FixedIntroWaitingPoint, RoomId);
                }
                else
                {
                    InjectRescueWalkInput(Hero, FVector::ZeroVector);
                }
                if (Hero.GetWorld()->GetTimeSeconds() >= FixedIntroWaitUntil.GetValue())
                {
                    Finish(false, TEXT("FixedBranches did not observe a Pursuer introduction commit on the first room's approach"));
                }
                return;
            }
        }
        if (Encounter.GetPhysicalHeroRoom() != Room || FVector::DistSquared2D(Hero.GetActorLocation(), Center) > FMath::Square(85.0))
        {
            WalkToward(Hero, Center, RoomId);
            return;
        }
        if (RunState != EGirlSaviorRunState::Active || !Hero.GetCharacterMovement()->IsMovingOnGround())
        {
            InjectRescueWalkInput(Hero, FVector::ZeroVector);
            return;
        }
        const FName ProfileName = Room->Profile ? Room->Profile->GetFName() : NAME_None;
        const auto* VisitedProfile = FixedVisitedProfiles.Find(RoomId);
        if (VisitedProfile && *VisitedProfile != ProfileName)
        {
            Finish(false, TEXT("FixedBranches room profile changed on revisit"));
            return;
        }
        UE_LOG(LogRescueProbe, Display, TEXT("13C LIORA waypoint=%d room=%s profile=%s revisit=%d run=%s"),
            FixedWaypointIndex, *RoomId.ToString(), *ProfileName.ToString(), VisitedProfile != nullptr,
            *Encounter.GetCampRunId().ToString());
        FixedVisitedProfiles.Add(RoomId, ProfileName);
        if (RoomId == FName(TEXT("Rescue.Liora.Fork")) && !VisitedProfile)
        {
            Capture(TEXT("FixedRescueFork.png"));
        }
        InjectRescueWalkInput(Hero, FVector::ZeroVector);
        if (++FixedWaypointIndex == UE_ARRAY_COUNT(RoomPath))
        {
            Finish(Room == Route.GetRescueRoom() && bFixedPursuerIntroCommitted,
                TEXT("FixedBranches Table launch, Pursuer introduction, both branches and live arena arrival"));
        }
    }

    void RunRescueRoute(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCharacter& Hero)
    {
        if (Mode == ERescueProbeMode::FixedBranches)
        {
            RunFixedBranches(Encounter, Route, Hero);
            return;
        }
        if (Encounter.GetRunState() == EGirlSaviorRunState::Waiting && FixedBranch == EFixedRescueBranch::None)
        {
            if (const auto* Entry = Route.GetEntryRoom())
            {
                FVector Center = Entry->Volume->GetComponentLocation();
                Center.Z = Hero.GetActorLocation().Z;
                Hero.SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics);
            }
            return;
        }
        if (bCheckingFreshRetry && Encounter.GetRunState() == EGirlSaviorRunState::Active)
        {
            const bool bNewRun = Encounter.GetCampRunId().IsValid() && Encounter.GetCampRunId() != CompletedRescueRunId
                && Route.GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingActivation
                && Route.GetRescueChargeFraction() == 0.f && !Route.IsObjectiveComplete();
            if (Mode == ERescueProbeMode::Campfire)
            {
                const auto* Hearth = Route.Campfire.Get();
                const bool bFreshHearth = bNewRun && CampfireRunId == CompletedRescueRunId && IsValid(Hearth)
                    && Hearth->IsBoundToCurrentRun(Encounter) && Hearth->SourceId == FName(TEXT("Rescue.Liora.Campfire"))
                    && IsValid(Hearth->Boundary) && !Hearth->Boundary->IsProtectionActive()
                    && Hearth->GetCampfirePhase() == EGirlSaviorCampfirePhase::Unlit;
                UE_LOG(LogRescueProbe, Display, TEXT("8D CAMPFIRE PACKAGE %s previous=%s new=%s freshUnlit=%d"),
                    bFreshHearth ? TEXT("PASS") : TEXT("FAIL"), *CampfireRunId.ToString(),
                    *Encounter.GetCampRunId().ToString(), bFreshHearth);
                Finish(bFreshHearth, TEXT("saved campfire burn, early extraction and fresh unlit hearth"));
                return;
            }
            Finish(bNewRun, TEXT("fresh attempt uses a new run ID and starts at zero"));
            return;
        }
        if (FixedBranch != EFixedRescueBranch::None)
        {
            RunFixedJourney(Encounter, Route, Hero);
            return;
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active || bExitRequested)
        {
            return;
        }
        bRanRescue = true;
        const bool bVerifyCampfire = Mode == ERescueProbeMode::Campfire
            || (Mode == ERescueProbeMode::Success && bVerifyCampfireBeforeFinalRescue);
        if (bVerifyCampfire && !bCampfireSmokePassed)
        {
            bCampfireSmokePassed = VerifySavedCampfire(Encounter, Route, Hero);
            return;
        }
        if (Encounter.bWavesEnabled && Mode == ERescueProbeMode::Success && !bCheckedCaches)
        {
            const double Now = Hero.GetWorld()->GetTimeSeconds();
            if (!ObserveApproachUntil.IsSet())
            {
                ObserveApproachUntil = Now + 2.6;
            }
            if (Now < ObserveApproachUntil.GetValue())
            {
                return;
            }
        }
        FText Error;
        if (!bCheckedCaches)
        {
            auto* Construction = FindCache(Route, TEXT("Rescue.Liora.ConstructionCache"));
            auto* Final = FindCache(Route, TEXT("Rescue.Liora.FinalCache"));
            if (!Construction || !Final)
            {
                Finish(false, TEXT("the saved rescue route does not bind both cache sources"));
                return;
            }
            if (Mode != ERescueProbeMode::DefeatAfter && Mode != ERescueProbeMode::DefeatPending
                && Mode != ERescueProbeMode::InterruptAfter)
            {
                MoveToCache(Hero, *Construction);
                if (!Route.TryInteract(Hero, Error) || Route.TryInteract(Hero, Error)
                    || Encounter.GetExpeditionLoot().GetBagState().MaterialCounts.FindRef(TEXT("BuildingMaterials")) != 4)
                {
                    Finish(false, TEXT("the construction cache must award four units once before evacuation"));
                    return;
                }
            }
            MoveToCache(Hero, *Final);
            if (Route.TryInteract(Hero, Error) || Encounter.GetExpeditionLoot().IsCacheOpened(Final->CacheId))
            {
                Finish(false, TEXT("the final cache opened before verified evacuation"));
                return;
            }
            MoveWithCamera(Hero, Route.FinalExtraction->GetActorLocation());
            if (Route.TryInteract(Hero, Error))
            {
                Finish(false, TEXT("the final exit accepted interaction before evacuation"));
                return;
            }
            if (bVerifyRoomConnections && Mode == ERescueProbeMode::Abort)
            {
                UE_LOG(LogRescueProbe, Display, TEXT("12D LIORA final extraction unavailable before evacuation"));
            }
            bCheckedCaches = true;
        }
        if (!bPortalStarted)
        {
            MoveWithCamera(Hero, Route.RescuePortal->GetActorLocation());
            if (!bCapturedReady)
            {
                if (Encounter.bWavesEnabled && Mode == ERescueProbeMode::Success)
                {
                    UE_LOG(LogRescueProbe, Display, TEXT("Rescue probe uses scripted positioning for entry and cache checks"));
                }
                Capture(TEXT("RescueReady.png"));
                bCapturedReady = true;
                return;
            }
            if (Route.GetRescuePhase() != EGirlSaviorRescuePhase::AwaitingActivation
                || Route.GetRescueChargeFraction() != 0.f)
            {
                Finish(false, TEXT("charge must be zero before portal interaction"));
                return;
            }
            bPortalStarted = Route.TryInteract(Hero, Error);
            if (!bPortalStarted || Route.TryInteract(Hero, Error))
            {
                Finish(false, TEXT("exactly one portal activation must be accepted"));
                return;
            }
            if (bVerifyRoomConnections && Mode == ERescueProbeMode::Abort)
            {
                RescueActivationTime = Hero.GetWorld()->GetTimeSeconds();
                for (const auto* Enemy : Encounter.GetLivingEnemies())
                {
                    ObservedRescueEnemies.Emplace(Enemy);
                }
            }
            if (!Encounter.bWavesEnabled)
            {
                // Preserve the stationary roster used by the placed-enemy rescue probe.
                for (auto* Enemy : Encounter.GetLivingEnemies())
                {
                    if (auto* Controller = Enemy->GetController())
                    {
                        Controller->SetActorTickEnabled(false);
                    }
                    Enemy->GetAttackComponent()->SetComponentTickEnabled(false);
                }
            }
            return;
        }
        if (!bVerifiedPause && Route.GetRescueChargeFraction() >= 0.05f)
        {
            const float Now = Hero.GetWorld()->GetTimeSeconds();
            if (!bCapturedPortal)
            {
                if (!CheckChargeHUD(Hero, Route.GetRescueChargeFraction()))
                {
                    Finish(false, TEXT("the visible charge bar does not match the route"));
                    return;
                }
                Capture(TEXT("RescuePortal.png"));
                bCapturedPortal = true;
                return;
            }
            if (bVerifyRoomConnections && Mode == ERescueProbeMode::Abort)
            {
                WalkEarlyExtractionWithClosedGate(Encounter, Route, Hero);
                return;
            }
            if (Encounter.bWavesEnabled && Mode == ERescueProbeMode::Success)
            {
                WalkRescueRetreatAndReturn(Encounter, Route, Hero);
                return;
            }
            if (ResumeAt == 0.f)
            {
                SavedFraction = Route.GetRescueChargeFraction();
                ResumeAt = Now + 0.6f;
                MoveWithCamera(Hero, Route.EarlyExtraction->GetActorLocation());
            }
            else if (!bCapturedRetreat)
            {
                Capture(TEXT("RescueRetreat.png"));
                bCapturedRetreat = true;
            }
            else if (Now >= ResumeAt)
            {
                if (!FMath::IsNearlyEqual(Route.GetRescueChargeFraction(), SavedFraction))
                {
                    Finish(false, TEXT("portal charge advanced outside the zone"));
                    return;
                }
                bVerifiedPause = true;
                if (Mode == ERescueProbeMode::Abort || Mode == ERescueProbeMode::Campfire)
                {
                    bExitRequested = Route.TryInteract(Hero, Error);
                    if (!bExitRequested)
                    {
                        Finish(false, TEXT("early exit did not accept a partial charge"));
                    }
                }
                else if (Mode == ERescueProbeMode::DefeatBefore)
                {
                    DefeatHero(Hero);
                }
                else
                {
                    MoveWithCamera(Hero, Route.RescuePortal->GetActorLocation());
                }
            }
            return;
        }
        if (!Route.IsObjectiveComplete())
        {
            return;
        }
        if (!bCapturedDeparture)
        {
            if (!Encounter.GetLivingEnemies().ContainsByPredicate([](const AGirlSaviorEnemyCharacter* Enemy)
                { return Enemy->GetDamageReceiver()->IsAlive(); }))
            {
                Finish(false, TEXT("the saved rescue must complete with an enemy alive"));
                return;
            }
            Capture(TEXT("RescueDeparture.png"));
            bCapturedDeparture = true;
            return;
        }
        if (Mode == ERescueProbeMode::DefeatAfter)
        {
            DefeatHero(Hero);
            return;
        }
        if (Mode == ERescueProbeMode::InterruptAfter)
        {
            const auto* Campaign = Hero.GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
            const auto* State = Campaign->GetCommittedCampaignState();
            Finish(State && State->RescueObjectiveReceipts.Num() == 1 && State->ExpeditionReceipts.IsEmpty(),
                TEXT("closed an active run with a verified rescue and no terminal result"));
            return;
        }
        if (Mode == ERescueProbeMode::EarlyAfter)
        {
            MoveWithCamera(Hero, Route.EarlyExtraction->GetActorLocation());
            bExitRequested = Route.TryInteract(Hero, Error);
            if (!bExitRequested)
            {
                Finish(false, TEXT("early exit did not accept the completed rescue"));
            }
            return;
        }
        const bool bWalkToFinalExit = Encounter.bWavesEnabled && Mode == ERescueProbeMode::Success;
        if (bWalkToFinalExit && !bWalkedToFinalExit)
        {
            bWalkedToFinalExit = WalkThroughForwardGate(Encounter, Route, Hero);
            if (!bWalkedToFinalExit)
            {
                return;
            }
        }
        if (FinalCacheAwardId.IsNone())
        {
            auto* Cache = FindCache(Route, TEXT("Rescue.Liora.FinalCache"));
            const FVector BeforeCacheCheck = Hero.GetActorLocation();
            MoveToCache(Hero, *Cache);
            const auto PresetAward = Encounter.GetExpeditionLoot().CaptureRunLoot().Caches.FindChecked(Cache->CacheId).ResolvedAwards;
            if (PresetAward.Num() != 1 || PresetAward[0].Count != 1 || !Route.TryInteract(Hero, Error)
                || Route.TryInteract(Hero, Error))
            {
                Finish(false, TEXT("the final cache must pay its preselected unique award once"));
                return;
            }
            FinalCacheAwardId = PresetAward[0].MaterialId;
            UE_LOG(LogRescueProbe, Display, TEXT("Rescue final cache award: %s"), *FinalCacheAwardId.ToString());
            if (bWalkToFinalExit)
            {
                MoveWithCamera(Hero, BeforeCacheCheck);
            }
        }
        if (!bWalkToFinalExit)
        {
            MoveWithCamera(Hero, Route.FinalExtraction->GetActorLocation());
        }
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueRetryTravel")) && !bTravelFaultArmed)
        {
            auto* Session = Hero.GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>();
            Session->SetNextDispatchForTest([](UWorld&, const TSoftObjectPtr<UWorld>&, const FString&) { return true; });
            bTravelFaultArmed = true;
        }
#endif
        bExitRequested = Route.TryInteract(Hero, Error);
    }

    void TrackGeneratedJourney(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorCharacter& Hero, float DeltaSeconds)
    {
        if (!GeneratedRecord.RunId.IsValid() || GeneratedRecord.RunId != Encounter.GetCampRunId()
            || Encounter.GetRunState() != EGirlSaviorRunState::Active)
        {
            return;
        }
        if (Route.GetRescuePhase() == EGirlSaviorRescuePhase::Charging && Route.IsHeroInRescueZone(Hero))
        {
            GeneratedChargeSeconds += DeltaSeconds;
        }
        if (const auto* Room = Encounter.GetPhysicalHeroRoom())
        {
            GeneratedVisitedRooms.Add(Room->RoomId);
            if (GeneratedOrdinaryRoomIds.Contains(Room->RoomId) && Room->Profile && !Room->Profile->bHasIntroduction
                && !Encounter.GetLivingEnemies().IsEmpty())
            {
                GeneratedOrdinaryPressureSeconds += DeltaSeconds;
            }
        }
    }

    void Tick(UWorld* World, ELevelTick, float DeltaSeconds)
    {
        if (!World || !World->IsGameWorld() || (Instance.IsValid() && World->GetGameInstance() != Instance.Get()))
        {
            return;
        }
        if (FPlatformTime::Seconds() > Deadline)
        {
            if (bLiveAttacks)
            {
                UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA combat timed out last_room=%s"), *LastLiveRoom.ToString());
            }
            Finish(false, TEXT("rescue probe timed out"));
            return;
        }
        if (bCampAssignmentChecked)
        {
            Finish(true, TEXT("rescue outcome, Camp visibility and normal support assignment verified"));
            return;
        }
        if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()); Camp && Camp->GetPawn())
        {
            Instance = World->GetGameInstance();
            VisitCamp(*World, *Camp);
            return;
        }
        const TActorIterator<AGirlSaviorCombatEncounter> It(World);
        if (It && It->GetHero())
        {
            auto* Route = It->GetBoundExpeditionRoute();
            if (Route && Route->MissionId == RescueMissionId)
            {
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
                if (bObserveCampfirePresentation)
                {
                    return;
                }
#endif
                TraceWalking(**It, *Route, *It->GetHero());
                TrackGeneratedJourney(**It, *Route, *It->GetHero(), DeltaSeconds);
                if (bLiveAttacks)
                {
                    ObserveFixedCombat(**It, *It->GetHero());
                    DriveLiveCombat(**It, *It->GetHero());
                }
                else if (It->bWavesEnabled && It->GetRunState() == EGirlSaviorRunState::Active)
                {
                    // Reinforcements can join on any tick. Keep their navigation active for the rendered probe.
                    for (auto* Enemy : It->GetLivingEnemies())
                    {
                        auto* Attack = Enemy->GetAttackComponent();
                        if (Attack->IsComponentTickEnabled())
                        {
                            Attack->CancelForTargetChange();
                            Attack->SetComponentTickEnabled(false);
                        }
                    }
                }
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
                if (RetryCampTravel(**It, *World))
                {
                    return;
                }
#endif
#if WITH_DEV_AUTOMATION_TESTS
                if (HandleReadbackAndExit(**It, *Route, *It->GetHero()))
                {
                    return;
                }
#endif
                RunRescueRoute(**It, *Route, *It->GetHero());
            }
        }
    }

    void ObserveFixedCombat(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero)
    {
        const auto* Room = Encounter.GetPhysicalHeroRoom();
        if (Room && Room->RoomId != LastLiveRoom)
        {
            LastLiveRoom = Room->RoomId;
            UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA live combat entered room=%s t=%.3f shots=%d run=%s"),
                *LastLiveRoom.ToString(), Hero.GetWorld()->GetTimeSeconds(), LiveShots, *Encounter.GetCampRunId().ToString());
        }
        if (!Hero.GetDamageReceiver()->IsAlive() && !bLoggedLiveDefeat)
        {
            bLoggedLiveDefeat = true;
            UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA combat defeated last_room=%s t=%.3f shots=%d run=%s"),
                *LastLiveRoom.ToString(), Hero.GetWorld()->GetTimeSeconds(), LiveShots, *Encounter.GetCampRunId().ToString());
            Capture(TEXT("RescueCombatDefeat.png"));
        }
        const auto* Controller = Cast<APlayerController>(Hero.GetController());
        if (bCapturedLiveWarning || !Controller)
        {
            return;
        }
        for (const auto* Enemy : Encounter.GetLivingEnemies())
        {
            const auto Cue = Enemy->GetAttackComponent()->GetAttackCue();
            if (Cue.Phase != EGirlSaviorEnemyAttackPhase::Preparation)
            {
                continue;
            }
            FVector2D Pixel;
            int32 Width = 0;
            int32 Height = 0;
            Controller->GetViewportSize(Width, Height);
            if (Controller->ProjectWorldLocationToScreen(Cue.Origin, Pixel)
                && Pixel.X >= 0.0 && Pixel.Y >= 0.0 && Pixel.X < Width && Pixel.Y < Height)
            {
                bCapturedLiveWarning = true;
                UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA live warning role=%d room=%s t=%.3f"),
                    int32(Cue.Role), *LastLiveRoom.ToString(), Hero.GetWorld()->GetTimeSeconds());
                Capture(TEXT("RescueCombatWarning.png"));
                return;
            }
        }
    }

    void UnbindLiveShots()
    {
        if (auto* Fire = ObservedFire.Get())
        {
            Fire->OnWeaponShot.Remove(LiveShotHandle);
        }
        ObservedFire.Reset();
        LiveShotHandle.Reset();
    }

    void DriveLiveCombat(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero)
    {
        auto* Controller = Cast<AGirlSaviorPlayerController>(Hero.GetController());
        auto* Fire = Hero.GetFireComponent();
        const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
        auto* Client = Player ? Player->ViewportClient.Get() : nullptr;
        const FInputDeviceId Keyboard = FInputDeviceId::CreateFromInternalId(0);
        if (!Controller || !Fire || !Client || !Client->Viewport || !GEngine
            || GEngine->GetLocalPlayerFromInputDevice(Client, Keyboard) != Player)
        {
            return;
        }
        if (ObservedFire.Get() != Fire)
        {
            UnbindLiveShots();
            ObservedFire = Fire;
            LiveShotHandle = Fire->OnWeaponShot.AddLambda([this](const FGirlSaviorWeaponShotCue&)
            {
                if (++LiveShots == 1)
                {
                    UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA live pistol fired first shot"));
                }
            });
        }
        const auto SendFire = [&](EInputEvent Event)
        {
            Client->InputKey(FInputKeyEventArgs(Client->Viewport, Keyboard,
                EKeys::LeftMouseButton, Event, FPlatformTime::Cycles64()));
        };
        const double Now = Hero.GetWorld()->GetTimeSeconds();
        const bool bCanFight = Encounter.GetRunState() == EGirlSaviorRunState::Active && Hero.GetDamageReceiver()->IsAlive();
        if (bLiveFireHeld && (!bCanFight || Now >= LiveFireReleaseAt))
        {
            SendFire(IE_Released);
            bLiveFireHeld = false;
        }
        if (!bCanFight)
        {
            return;
        }
        const auto* Room = Encounter.GetPhysicalHeroRoom();
        const FVector Origin = Hero.GetActorLocation();
        FVector2D TargetPixel = FVector2D::ZeroVector;
        double TargetDistanceSquared = FMath::Square(1400.0);
        for (const auto* Enemy : Encounter.GetLivingEnemies())
        {
            const FVector Destination = Enemy->GetActorLocation();
            const auto* Capsule = Enemy->GetCapsuleComponent();
            FVector2D Pixel;
            if (!Encounter.IsBodyInView(Destination, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight())
                || !Controller->ProjectWorldLocationToScreen(Destination, Pixel))
            {
                continue;
            }
            FCollisionQueryParams Sight(SCENE_QUERY_STAT(RescueProbeSight), false, &Hero);
            Sight.AddIgnoredActor(Enemy);
            if (Hero.GetWorld()->LineTraceTestByChannel(Origin, Destination, ECC_Visibility, Sight))
            {
                continue;
            }
            if (Room && Room->Profile && Room->Profile->bHasIntroduction && Enemy->Definition
                && Enemy->Definition->Role == Room->Profile->IntroductionRole && !ObservedLiveIntroRooms.Contains(Room->RoomId))
            {
                ObservedLiveIntroRooms.Add(Room->RoomId);
                UE_LOG(LogRescueProbe, Display, TEXT("13D LIORA introduction visible room=%s role=%d t=%.3f"),
                    *Room->RoomId.ToString(), int32(Enemy->Definition->Role), Hero.GetWorld()->GetTimeSeconds());
            }
            const double DistanceSquared = FVector::DistSquared2D(Origin, Destination);
            if (DistanceSquared < TargetDistanceSquared)
            {
                TargetDistanceSquared = DistanceSquared;
                TargetPixel = Pixel;
            }
        }
        if (!TargetPixel.IsZero())
        {
            Controller->SetAllowBackgroundViewportInputForTest(true);
            Controller->SetMouseLocation(FMath::RoundToInt(TargetPixel.X), FMath::RoundToInt(TargetPixel.Y));
            if (!bLiveFireHeld && Now >= Fire->GetNextShotGameTime() && Controller->IsFireAllowed())
            {
                SendFire(IE_Pressed);
                bLiveFireHeld = true;
                LiveFireReleaseAt = Now + 0.30;
            }
        }
    }

    ERescueProbeMode Mode;
    const EFixedRescueBranch FixedBranch;
    const int32 ExpectedGeneratedPathLength;
    FGirlSaviorExpeditionLayoutRecord GeneratedRecord;
    TArray<FName> GeneratedApproachPath;
    TArray<FName> GeneratedRetreatPath;
    FName GeneratedApproachRoomId;
    FName GeneratedEarlyRoomId;
    FName GeneratedRiskCacheRoomId;
    TSet<FName> GeneratedOrdinaryRoomIds;
    FName GeneratedSharedOrdinaryRoomId;
    const bool bRequireGeneratedOrdinarySample = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueObserveOrdinaryRoom"));
    bool bObservedGeneratedOrdinary = false;
    double GeneratedStartTime = 0.0;
    double GeneratedExtractionTime = 0.0;
    TSet<FName> GeneratedVisitedRooms;
    double GeneratedChargeSeconds = 0.0;
    double GeneratedOrdinaryPressureSeconds = 0.0;
    double GeneratedRetreatStartTime = 0.0;
    double GeneratedRetreatSeconds = 0.0;
    double GeneratedRetreatDistanceCm = 0.0;
    FVector GeneratedRetreatPreviousLocation = FVector::ZeroVector;
    TWeakObjectPtr<UGirlSaviorDamageReceiverComponent> ObservedGeneratedDamage;
    FDelegateHandle GeneratedDamageHandle;
    double GeneratedHealthLost = 0.0;
    int32 GeneratedHits = 0;
    FDelegateHandle TickHandle;
    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<UInputAction> RescueWalkAction;
    FName WalkingLeg;
    FVector WalkingGoal = FVector::ZeroVector;
    TOptional<FVector> SidestepTarget;
    double SidestepEndTime = 0.0;
    double NextProgressCheck = 0.0;
    double PreviousGoalDistance = 0.0;
    int32 FixedWaypointIndex = 0;
    TMap<FName, FName> FixedVisitedProfiles;
    TOptional<double> FixedIntroWaitUntil;
    FVector FixedIntroWaitingPoint = FVector::ZeroVector;
    bool bFixedPursuerIntroCommitted = false;
    TArray<FName> FixedWalkPath;
    int32 FixedWalkIndex = 0;
    int32 FixedRiskCacheCheckedAt = INDEX_NONE;
    bool bFixedWaypointReached = false;
    bool bFixedApproachWalked = false;
    bool bFixedRetreatStarted = false;
    bool bFixedChargeFrozen = false;
    bool bAwaitingGroundedRetreat = false;
    bool bOpenedFixedConstructionCache = false;
    bool bOpenedFixedRiskCache = false;
    const bool bLiveAttacks = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueLiveAttacks"));
    const bool bPrepareLoopWaveBudget = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescuePrepareLoopWaveBudget"));
    const bool bWaitForLiveIntroductions = bLiveAttacks && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueTeachRoles"));
    TSet<FName> ObservedLiveIntroRooms;
    TSet<FName> TimedOutLiveIntroRooms;
    TMap<FName, double> LiveIntroWaitStarts;
    TWeakObjectPtr<UGirlSaviorFireComponent> ObservedFire;
    FDelegateHandle LiveShotHandle;
    int32 LiveShots = 0;
    bool bLiveFireHeld = false;
    double LiveFireReleaseAt = 0.0;
    FName LastLiveRoom;
    bool bCapturedLiveWarning = false;
    bool bLoggedLiveDefeat = false;
    const bool bTraceWalking = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueWalkDiagnostics"));
    const bool bClearPinnedGateFixture = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueClearPinnedGateFixture"));
    const bool bVerifyRoomConnections = UE_BUILD_DEVELOPMENT
        && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRescueRoomConnections"));
    TWeakObjectPtr<UWorld> CampTableStagingWorld;
    bool bCampTableKeyHeld = false;
    TSet<TWeakObjectPtr<const AGirlSaviorEnemyCharacter>> ObservedRescueEnemies;
    TMap<TWeakObjectPtr<const AGirlSaviorEnemyCharacter>, FVector> LatestReinforcementOrigins;
    double RescueActivationTime = 0.0;
    double LatestReinforcementGroupTime = -1.0;
    bool bObservedClosedGateReinforcement = false;
    bool bClosedGateGuardVerified = false;
    bool bOpenGateGuardVerified = false;
    double NextWalkTrace = 0.0;
    uint64 LastInjectionFrame = 0;
    FVector2D LastInjectedIntent = FVector2D::ZeroVector;
    double Deadline;
    double ResumeAt = 0.0;
    TOptional<double> ObserveApproachUntil;
    float SavedFraction = 0.f;
    bool bRescueLaunched = false;
    bool bRanRescue = false;
    bool bPortalStarted = false;
    bool bVerifiedPause = false;
    bool bWalkingBackToPortal = false;
    bool bWalkedThroughDoorway = false;
    bool bWalkedToFinalExit = false;
    bool bExitRequested = false;
    bool bCapturedMission = false;
    bool bCapturedResults = false;
    bool bCheckedCaches = false;
    bool bCapturedReady = false;
    bool bCapturedPortal = false;
    bool bCapturedRetreat = false;
    bool bCapturedDeparture = false;
    FName FinalCacheAwardId;
    bool bCampAssignmentChecked = false;
    FGuid CompletedRescueRunId;
    bool bCheckingFreshRetry = false;
    const bool bVerifyCampfireBeforeFinalRescue = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorCampfireThenRescue"));
    FGuid CampfireRunId;
    TOptional<double> CampfirePressTime;
    TOptional<double> CampfireIgnitionObserved;
    bool bCampfireInteractHeld = true;
    bool bCampfireFadeObserved = false;
    bool bCampfireSmokePassed = false;
    FTSTicker::FDelegateHandle CampfireUpgradeTicker;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    const bool bObserveCampfirePresentation = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorCampfirePresentationProbe"));
    bool bTravelFaultArmed = false;
    FGuid TravelRetryRunId;
    int64 TravelRetryGeneration = 0;
#endif
#if WITH_DEV_AUTOMATION_TESTS
    TWeakObjectPtr<AGirlSaviorCombatEncounter> ObjectiveAwardEncounter;
    const bool bCheckCampfireSave = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorCampfireSaveFixture"));
    FTSTicker::FDelegateHandle CampfireSavePauseTicker;
    bool bCampfirePauseSampleReady = false;
    double CampfireRemainingAtPause = 0.0;
    FDelegateHandle ObjectiveAwardHandle;
    bool bFaultStorageReady = false;
    bool bReadbackFaultArmed = false;
    bool bCapturedVerification = false;
    bool bFaultExitStaged = false;
    bool bStagedWaveRetryApproach = false;
    bool bWaitingForResumedWave = false;
    double LastGroupTimeBeforePendingExit = -1.0;
    int32 ReservedEnemiesBeforePendingExit = 0;
    int32 PublishedObjectiveAwards = 0;
#endif
};

TUniquePtr<FRescueProbe> RescueProbe;
const FDelegateHandle RescueProbeStart = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    FString Mode;
    FString Profile;
    FGuid ProfileId;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorRescueProbe="), Mode)
        || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)
        || !FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid())
    {
        return;
    }
    const TMap<FString, ERescueProbeMode> Modes = {
        {TEXT("Success"), ERescueProbeMode::Success}, {TEXT("Abort"), ERescueProbeMode::Abort},
        {TEXT("EarlyExit"), ERescueProbeMode::EarlyExit}, {TEXT("BranchAbort"), ERescueProbeMode::BranchAbort},
        {TEXT("Campfire"), ERescueProbeMode::Campfire}, {TEXT("FixedBranches"), ERescueProbeMode::FixedBranches},
        {TEXT("DefeatBefore"), ERescueProbeMode::DefeatBefore}, {TEXT("DefeatAfter"), ERescueProbeMode::DefeatAfter},
        {TEXT("EarlyAfter"), ERescueProbeMode::EarlyAfter}, {TEXT("InterruptAfter"), ERescueProbeMode::InterruptAfter},
#if WITH_DEV_AUTOMATION_TESTS
        {TEXT("RetryExit"), ERescueProbeMode::RetryExit}, {TEXT("DefeatPending"), ERescueProbeMode::DefeatPending},
#endif
    };
    if (const auto* RunMode = Modes.Find(Mode))
    {
        FString BranchName;
        EFixedRescueBranch Branch = EFixedRescueBranch::None;
        const bool bUsesFixedRoute = FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorRescueFixedRoute="), BranchName);
        if (bUsesFixedRoute)
        {
            const TMap<FString, EFixedRescueBranch> Branches = {{TEXT("Quiet"), EFixedRescueBranch::Quiet},
                {TEXT("Risk"), EFixedRescueBranch::Risk}, {TEXT("Loop"), EFixedRescueBranch::Loop}};
            Branch = Branches.FindRef(BranchName);
            if (Branch == EFixedRescueBranch::None || (*RunMode != ERescueProbeMode::Success && Branch == EFixedRescueBranch::Loop)
                || (*RunMode != ERescueProbeMode::Success && *RunMode != ERescueProbeMode::Abort
                    && *RunMode != ERescueProbeMode::EarlyExit && *RunMode != ERescueProbeMode::BranchAbort))
            {
                UE_LOG(LogRescueProbe, Error, TEXT("LIORA RESCUE RESULT FAIL unsupported fixed route %s for %s"), *BranchName, *Mode);
                FPlatformMisc::RequestExitWithStatus(false, 1);
                return;
            }
        }
        else if (*RunMode == ERescueProbeMode::EarlyExit || *RunMode == ERescueProbeMode::BranchAbort
            || *RunMode == ERescueProbeMode::Abort || (*RunMode == ERescueProbeMode::Success
                && !FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorCampfireThenRescue"))))
        {
            Branch = EFixedRescueBranch::Quiet;
        }
        int32 GeneratedPathLength = 0;
        if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorRescueGeneratedPath="), GeneratedPathLength)
            && ((GeneratedPathLength != 11 && GeneratedPathLength != 12) || Branch == EFixedRescueBranch::None
                || !FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorGeneratedRescue"))))
        {
            UE_LOG(LogRescueProbe, Error, TEXT("LIORA RESCUE RESULT FAIL generated traversal requires an opted-in fixed probe mode and path 11 or 12"));
            FPlatformMisc::RequestExitWithStatus(false, 1);
            return;
        }
        RescueProbe = MakeUnique<FRescueProbe>(*RunMode, Branch, GeneratedPathLength);
    }
    else
    {
        UE_LOG(LogRescueProbe, Error, TEXT("LIORA RESCUE RESULT FAIL unknown mode %s"), *Mode);
        FPlatformMisc::RequestExitWithStatus(false, 1);
    }
});
}

#endif
