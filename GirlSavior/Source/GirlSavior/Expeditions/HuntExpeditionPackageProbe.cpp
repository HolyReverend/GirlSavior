#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Characters/GirlSaviorDashSettings.h"
#include "Components/BoxComponent.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Puzzles/CapriciousDoorLap.h"
#include "Expeditions/Puzzles/RunawayKeyLayout.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "UnrealClient.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorHuntPackageProbe, Log, All);

namespace
{
const TCHAR* CampPackage = TEXT("/Game/Maps/TestMaps/CampPrototype");
const TCHAR* HuntPackage = TEXT("/Game/Maps/TestMaps/HuntStonebreaker");
const TCHAR* GeneratedHuntPackage = TEXT("/Game/Maps/TestMaps/HuntStonebreakerGenerated");
const FName HuntMission(TEXT("Hunt.Stonebreaker"));
const FName HuntTarget(TEXT("Hunt.Stonebreaker.Target"));
const FName SupplyCache(TEXT("Hunt.Stonebreaker.SupplyCache"));
const FName FinalCache(TEXT("Hunt.Stonebreaker.FinalCache"));
const FName Liora(TEXT("Liora"));
const FName StaticTrace(TEXT("StaticTrace"));
const FName ChainLightning(TEXT("ChainLightning"));
const FName Fortress(TEXT("Fortress"));
const FName Core(TEXT("HardenedCore"));
const FName Pin(TEXT("WatchmanFiringPin"));
const FName Shard(TEXT("TwilightAlloyShard"));
const FGuid HitRunId(11, 4, 2, 1);
const FGuid MissRunId(10, 4, 2, 1);

enum class EHuntPackageStep : uint8
{
    CampEntry, OpenTable, SelectMission, Launch, Arrival, BlockedFinalExit, ClosedGate, RetreatWalk,
    SupplyWalk, SupplyOpened, RetreatExit, Kill, Fire, Choice, Confirmed, Inspector, InspectorClosed,
    OpenGate, OpenFinalCache, FinalCacheOpened, FinalCacheRepeated, Extract, RetryExtract, Defeat,
    CampReceipt, Acknowledge, ReadDismissed,
    ReadRequest, ApproachVase, UseVase, CheckPuzzleGate, ClaimPuzzleCache, RepeatPuzzleCache, CrossPuzzleGate
};

enum class ERunawayKeyStep : uint8
{
    Approach, RunOut, Reenter, FindRestingKey, Held, Insert, Open, Cross, ReturnToChest, Claimed, Repeat,
    ThreatReset, DashStart, DashLanding, HeldThreat
};

enum class ECapriciousDoorStep : uint8
{
    Approach, RepeatRequest, CheckHint, ReachProp, InterruptLap, Threat, RecoverAfterThreat, ResetLap, LapBlackout,
    Aim, Fire, Dash, Solve,
    CrossSolved, Claim, RepeatClaim, CrossClaimed
};

bool FinishHuntProbe(const FString& Case, bool bPassed, const FString& Detail)
{
    UE_LOG(LogGirlSaviorHuntPackageProbe, Display, TEXT("11D HUNT RESULT %s case=%s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Case, *Detail);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("HuntExpeditionPackageProbe"));
    return false;
}

bool SendSlateKey(const FKey& Key)
{
    if (!FSlateApplication::IsInitialized())
    {
        return false;
    }
    const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
    FSlateApplication::Get().ProcessKeyDownEvent(Event);
    FSlateApplication::Get().ProcessKeyUpEvent(Event);
    return true;
}

bool FocusViaTab(AGirlSaviorPlayerController& Controller, const UWidget* Control)
{
    for (int32 Attempt = 0; Control && !Control->HasUserFocus(&Controller) && Attempt < 9; ++Attempt)
    {
        if (!SendSlateKey(EKeys::Tab))
        {
            return false;
        }
    }
    return Control && Control->HasUserFocus(&Controller);
}

const UClass* GetAuthoredWidgetClass(const UObject& Owner, const TCHAR* PropertyName)
{
    const auto* Property = FindFProperty<FClassProperty>(Owner.GetClass(), PropertyName);
    return Property ? Cast<UClass>(Property->GetObjectPropertyValue_InContainer(&Owner)) : nullptr;
}

bool IsAuthoredWidget(const UUserWidget& Widget, const UObject& Owner, const TCHAR* ClassProperty)
{
    return Widget.IsInViewport() && !Widget.GetClass()->HasAnyClassFlags(CLASS_Native)
        && Widget.GetClass() == GetAuthoredWidgetClass(Owner, ClassProperty);
}

void StagePawn(AGirlSaviorCharacter& Hero, FVector Position)
{
    Position.Z = Hero.GetActorLocation().Z;
    Hero.GetCharacterMovement()->StopMovementImmediately();
    Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
    const auto* Controller = Cast<APlayerController>(Hero.GetController());
    if (auto* Camera = Controller ? Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager) : nullptr)
    {
        Camera->RequestFollowSnap();
    }
}

FGirlSaviorDamageResult ApplyFixtureDamage(UGirlSaviorDamageReceiverComponent& Receiver, EGirlSaviorFaction Faction,
    float MagicalDamage, FName Source)
{
    FGirlSaviorDamageSpec Spec;
    Spec.Magical = MagicalDamage;
    Spec.SourceFaction = Faction;
    Spec.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
    Spec.SourceId = Source;
    Spec.Cause = FText::FromString(TEXT("Hunt Development fixture damage"));
    return Receiver.ResolveDamage(Spec);
}

class FHuntExpeditionPackageProbe
{
public:
    FHuntExpeditionPackageProbe(FString InCase, const FGuid& InProfile)
        : Case(MoveTemp(InCase)), Profile(InProfile)
    {
    }

    ~FHuntExpeditionPackageProbe()
    {
        if (auto* Combat = ObservedEncounter.Get())
        {
            Combat->OnEnemyKillCredited.Remove(KillListener);
        }
    }

    bool Tick(float)
    {
        if (FPlatformTime::Seconds() > Deadline)
        {
            return Fail(FString::Printf(TEXT("TIMEOUT location=%s"), *LastLocation.ToString()));
        }
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            UWorld* World = Context.World();
            if (!World || World->WorldType != EWorldType::Game || !World->HasBegunPlay() || World->bIsTearingDown)
            {
                continue;
            }

            auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
            auto* Hero = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
            auto* Instance = World->GetGameInstance();
            auto* Campaign = Instance ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            auto* Session = Instance ? Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>() : nullptr;
            if (!Hero || !Campaign || !Session)
            {
                continue;
            }
            LastLocation = Hero->GetActorLocation();
            if (PendingKey.IsValid())
            {
                SendGameKey(*Controller, PendingKey, IE_Released);
                PendingKey = FKey();
            }
            if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(Controller))
            {
                if (World->GetPackage()->GetName() != CampPackage)
                {
                    return Fail(TEXT("UNEXPECTED_CAMP_MAP"));
                }
                return TickCamp(*World, *Camp, *Hero, *Campaign, *Session);
            }
            const FString Package = World->GetPackage()->GetName();
            if (Package != GeneratedHuntPackage && (Package != HuntPackage
                || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorRequireGeneratedHunt"))))
            {
                return Fail(FString::Printf(TEXT("UNEXPECTED_MAP %s"), *World->GetPackage()->GetName()));
            }
            const TActorIterator<AGirlSaviorCombatEncounter> Encounter(World);
            auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller->GetHUD());
            auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
            if (HUD && Route && (Encounter->GetHero() == Hero
                || Encounter->GetRunState() == EGirlSaviorRunState::Recovery))
            {
                return TickHunt(*Controller, *Hero, *HUD, **Encounter, *Route, *Campaign, *Session);
            }
        }
        return true;
    }

private:
    bool Fail(const FString& Reason) const
    {
        if (IsCapriciousCase())
        {
            return FinishHuntProbe(Case, false, FString::Printf(TEXT("STEP50 hunt=%d puzzle=%d print=%d %s"),
                static_cast<int32>(Step), static_cast<int32>(CapriciousStep), CapriciousPrint, *Reason));
        }
        if (IsRunawayKeyCase())
        {
            return FinishHuntProbe(Case, false, FString::Printf(TEXT("STEP49 hunt=%d puzzle=%d %s"),
                static_cast<int32>(Step), static_cast<int32>(KeyStep), *Reason));
        }
        return FinishHuntProbe(Case, false, FString::Printf(TEXT("step=%d %s"), static_cast<int32>(Step), *Reason));
    }

    void Log(const FString& Detail) const
    {
        UE_LOG(LogGirlSaviorHuntPackageProbe, Display, TEXT("11D HUNT STEP case=%s %s"), *Case, *Detail);
    }

    void Advance(EHuntPackageStep Next)
    {
        Step = Next;
        StepStarted = FPlatformTime::Seconds();
    }

    bool Elapsed(double Seconds) const { return FPlatformTime::Seconds() >= StepStarted + Seconds; }
    bool IsLock() const { return Case == TEXT("Lock") || Case == TEXT("LockSupport"); }
    bool IsHit() const { return Case == TEXT("Hit"); }
    bool IsRetreat() const { return Case == TEXT("Retreat"); }
    bool IsCheckpointRead() const { return Case == TEXT("ReadBefore") || Case == TEXT("ReadAfter"); }
    bool IsRunawayKeyCase() const { return Case.StartsWith(TEXT("RunawayKey")); }
    bool IsRunawayKeyRead() const { return Case.StartsWith(TEXT("RunawayKeyRead")); }
    bool IsCapriciousCase() const { return Case.StartsWith(TEXT("Capricious")); }
    bool IsCapriciousRead() const { return IsCapriciousCase() && Case.Contains(TEXT("Read")); }
    bool IsFrameOrder() const { return Case == TEXT("EliteThenHero") || Case == TEXT("HeroThenElite"); }
    bool IsDefeat() const { return IsFrameOrder() || Case == TEXT("DefeatBefore") || Case == TEXT("DefeatAfter"); }
    bool IsCompleted() const
    {
        return !IsRetreat() && Case != TEXT("DefeatBefore") && Case != TEXT("HeroThenElite");
    }

    static bool SendGameKey(AGirlSaviorPlayerController& Controller, const FKey& Key, EInputEvent Event)
    {
        const auto* Player = Controller.GetLocalPlayer();
        auto* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
        if (!Viewport)
        {
            return false;
        }
        Controller.SetAllowBackgroundViewportInputForTest(true);
        Controller.InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
        return true;
    }

    bool Press(AGirlSaviorPlayerController& Controller, const FKey& Key)
    {
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        if (!SendGameKey(Controller, Key, IE_Pressed))
        {
            return false;
        }
        PendingKey = Key;
        return true;
    }

    bool StepWithKey(AGirlSaviorPlayerController& Controller, const FKey& Key, EHuntPackageStep Next)
    {
        if (!Press(Controller, Key))
        {
            return Fail(FString::Printf(TEXT("MAPPED_KEY_FAILED key=%s"), *Key.ToString()));
        }
        Advance(Next);
        return true;
    }

    bool Walk(AGirlSaviorPlayerController& Controller, const AGirlSaviorCharacter& Hero, const FVector& Destination) const
    {
        const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller.PlayerCameraManager);
        auto* Input = Cast<UEnhancedPlayerInput>(Controller.PlayerInput);
        const auto* MoveAction = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        if (!Camera || !Input || !MoveAction)
        {
            return false;
        }
        const FVector Delta = Destination - Hero.GetActorLocation();
        const FVector Direction = Delta.GetSafeNormal2D() * FMath::Min(1.0, Delta.Size2D() / 100.0);
        const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
            FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
        Input->InjectInputForAction(MoveAction, FInputActionValue(Intent));
        return true;
    }

    bool HasExactReceipt(const FGirlSaviorCampaignState& State, FGuid RunId) const
    {
        int32 MatchingReceipts = 0;
        for (const auto& Receipt : State.ExpeditionReceipts)
        {
            MatchingReceipts += Receipt.RunId == RunId ? 1 : 0;
        }
        return MatchingReceipts == 1;
    }

    bool VerifyReceipt(const FGirlSaviorExpeditionReceipt& Receipt, const UGirlSaviorExpeditionResultsWidget& Widget,
        const UGirlSaviorCampDefinition& Catalog, const FGirlSaviorCampaignState& State) const
    {
        const bool bColdRead = Case == TEXT("Read");
        const auto ExpectedEnding = IsDefeat() ? EGirlSaviorExpeditionEnding::Defeated
            : Case == TEXT("Miss") ? EGirlSaviorExpeditionEnding::FinalExit : EGirlSaviorExpeditionEnding::EarlyExit;
        const int32 Cores = IsCompleted() ? (IsDefeat() ? 2 : 4) : 0;
        const int32 Pins = Case == TEXT("Miss") ? 1 : 0;
        const int32 Shards = IsRetreat() ? 2 : 0;
        const auto& Request = Receipt.Report.Request;
        const auto& Objective = Request.Objective;
        const auto Projected = MakeExpeditionResultView(Receipt, Catalog);
        if (!Widget.IsInViewport() || !Widget.HasRequiredControls() || Projected.ObjectiveDescription.IsEmpty()
            || Projected.bObjectiveComplete != IsCompleted() || !Receipt.bHasFullReport
            || Receipt.RunId != (bColdRead ? HitRunId : FirstRunId) || !HasExactReceipt(State, Receipt.RunId)
            || Request.RunId != Receipt.RunId || Receipt.MissionId != HuntMission || Request.MissionId != HuntMission
            || Request.RunType != EGirlSaviorExpeditionResultRunType::Hunt || Request.Ending != ExpectedEnding
            || Objective.ObjectiveId != HuntTarget || Objective.Kind != EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat
            || Objective.TargetCount != 1 || Objective.CurrentCount != static_cast<int32>(IsCompleted())
            || Objective.bCompleted != IsCompleted() || Receipt.ResourceCredits.FindRef(Core) != Cores
            || Receipt.ResourceCredits.FindRef(Pin) != Pins || Receipt.ResourceCredits.FindRef(Shard) != Shards
            || (!bColdRead && (State.Warehouse.FindRef(Core) != WarehouseBefore.FindRef(Core) + Cores
                || State.Warehouse.FindRef(Pin) != WarehouseBefore.FindRef(Pin) + Pins
                || State.Warehouse.FindRef(Shard) != WarehouseBefore.FindRef(Shard) + Shards)))
        {
            return false;
        }
        if (Case == TEXT("DefeatAfter"))
        {
            const int32 Row = Request.BagRows.IndexOfByPredicate([](const FGirlSaviorExpeditionSettlementBagRow& Entry)
            {
                return Entry.MaterialId == Pin && Entry.OriginalCount == 1;
            });
            if (!Receipt.Report.RowResults.IsValidIndex(Row) || Receipt.Report.RowResults[Row].LostCount != 1
                || Receipt.Report.RowResults[Row].AwardedCount != 0)
            {
                return false;
            }
        }
        Log(FString::Printf(TEXT("CAMP_RECEIPT run=%s ending=%d complete=%d cores=%d pins=%d shards=%d objective=%s"),
            *Receipt.RunId.ToString(), static_cast<int32>(ExpectedEnding), IsCompleted(), Cores, Pins, Shards,
            *Projected.ObjectiveDescription.ToString()));
        return true;
    }

    bool TickCamp(UWorld& World, AGirlSaviorCampPlayerController& Camp, AGirlSaviorCharacter& Hero,
        UGirlSaviorCampaignSaveSubsystem& Campaign, UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        const TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
        const auto* Catalog = Table ? Table->GetCatalog() : nullptr;
        const auto* State = Campaign.GetCommittedCampaignState();
        const auto Page = Camp.GetCurrentPage();
        if (!Catalog || !State)
        {
            return true;
        }
        if (Page == EGirlSaviorCampPage::CampEntryStatus)
        {
            return !Elapsed(0.5) || SendSlateKey(EKeys::Enter) || Fail(TEXT("CAMP_ENTRY_STATUS_KEY_FAILED"));
        }
        if ((IsCheckpointRead() || IsRunawayKeyRead() || IsCapriciousRead())
            && Step == EHuntPackageStep::CampEntry && Page == EGirlSaviorCampPage::Walking)
        {
            const auto* Saved = State->GetActiveExpeditionCheckpoint();
            if (!Saved || !Saved->IsStructurallyValid() || Saved->MissionId != HuntMission
                || Saved->Objective.bCompleted != (Case == TEXT("ReadAfter")))
            {
                return Fail(TEXT("HUNT_CHECKPOINT_WRITER_IDENTITY_MISSING"));
            }
            ReadCheckpoint = *Saved;
            if (IsRunawayKeyRead() || IsCapriciousRead())
            {
                Table->Interact(Camp);
                Advance(EHuntPackageStep::OpenTable);
                return true;
            }
            Table->Interact(Camp);
            if (Camp.GetCurrentPage() != EGirlSaviorCampPage::ContinueExpedition)
            {
                return Fail(TEXT("TABLE_CONTINUE_MISSING"));
            }
            Camp.RequestResume();
            if (!Session.IsLaunchPendingFrom(World))
            {
                return Fail(TEXT("TABLE_CONTINUE_DID_NOT_TRAVEL"));
            }
            Advance(EHuntPackageStep::Arrival);
            return true;
        }
        if ((IsRunawayKeyRead() || IsCapriciousRead())
            && Step == EHuntPackageStep::OpenTable && Page == EGirlSaviorCampPage::ContinueExpedition)
        {
            Camp.RequestResume();
            if (!Session.IsLaunchPendingFrom(World))
            {
                return Fail(TEXT("PUZZLE_CONTINUE_DID_NOT_TRAVEL"));
            }
            Advance(EHuntPackageStep::Arrival);
            return true;
        }
        if (Step == EHuntPackageStep::CampReceipt || (IsDefeat() && Step == EHuntPackageStep::Defeat)
            || (Case == TEXT("Read") && Step == EHuntPackageStep::CampEntry))
        {
            const auto* Receipt = Campaign.GetPendingExpeditionResult();
            const auto* Widget = Cast<UGirlSaviorExpeditionResultsWidget>(Camp.GetModalWidget());
            if (Page != EGirlSaviorCampPage::Results || !Widget)
            {
                return true;
            }
            if (!Receipt || !VerifyReceipt(*Receipt, *Widget, *Catalog, *State))
            {
                return Fail(TEXT("CAMP_RECEIPT_MISMATCH"));
            }
            if (IsHit())
            {
                return FinishHuntProbe(Case, true, TEXT("COMMITTED_EARLY_REPORT_LEFT_PENDING_FOR_COLD_READ"));
            }
            Advance(EHuntPackageStep::Acknowledge);
            return true;
        }
        if (Step == EHuntPackageStep::Acknowledge && Page == EGirlSaviorCampPage::Results)
        {
            if (Elapsed(0.35))
            {
                if (!SendSlateKey(EKeys::Enter))
                {
                    return Fail(TEXT("REPORT_ACKNOWLEDGE_KEY_FAILED"));
                }
                Advance(EHuntPackageStep::ReadDismissed);
            }
            return true;
        }
        if (Page == EGirlSaviorCampPage::Walking && (Step == EHuntPackageStep::ReadDismissed
            || (Case == TEXT("ReadAcknowledged") && Step == EHuntPackageStep::CampEntry)))
        {
            if (Campaign.GetPendingExpeditionResult())
            {
                return Fail(TEXT("REPORT_STILL_PENDING"));
            }
            if (Case == TEXT("Read") || Case == TEXT("ReadAcknowledged"))
            {
                return FinishHuntProbe(Case, HasExactReceipt(*State, HitRunId), TEXT("DISMISSED_REPORT_RETAINED_HISTORY"));
            }
            if (Case != TEXT("Miss") && !IsRetreat())
            {
                return FinishHuntProbe(Case, true, TEXT("REPORT_ACKNOWLEDGED"));
            }
            bRepeat = true;
            Advance(EHuntPackageStep::CampEntry);
        }
        if (Step == EHuntPackageStep::CampEntry && Page == EGirlSaviorCampPage::Walking)
        {
            const FGuid CampaignId = Campaign.GetCampaignId();
            const bool bCommittedRescue = Campaign.HasCommittedHeroineRescue(CampaignId, Liora);
            if ((IsRunawayKeyCase() || IsCapriciousCase())
                && (!Campaign.UsesIsolatedCampaignStorage() || State->GetActiveExpeditionCheckpoint()))
            {
                return Fail(TEXT("PUZZLE_FRESH_WRITE_REQUIRES_ISOLATED_PROFILE_WITHOUT_ACTIVE_RUN"));
            }
            if (!CampaignId.IsValid() || bCommittedRescue == IsLock() || Campaign.GetPendingExpeditionResult())
            {
                return Fail(TEXT("PROFILE_RESCUE_OR_PENDING_REPORT_PRECONDITION"));
            }
            if (Case == TEXT("Manual"))
            {
                if (State->ExpeditionReceipts.ContainsByPredicate([](const FGirlSaviorExpeditionReceipt& Entry)
                    { return Entry.RunId == HitRunId; })
                    || State->ArchivedExpeditionIntentsV1.ContainsByPredicate([](const FGirlSaviorArchivedExpeditionIntentV1& Entry)
                    { return Entry.RunId == HitRunId; }))
                {
                    return Fail(TEXT("MANUAL_HIT_GUID_ALREADY_USED"));
                }
                Session.SetNextHuntRunIdForTest(HitRunId);
                Log(TEXT("MANUAL_READY deterministic_next_hunt_hit=1 controller=player"));
                return false;
            }
            if (Case == TEXT("LockSupport"))
            {
                Camp.ConsoleCommand(TEXT("sv_giveallheroines"), false);
                if (!Camp.GetRescuedHeroineIds().Contains(Liora) || Campaign.HasCommittedHeroineRescue(CampaignId, Liora))
                {
                    return Fail(TEXT("SUPPORT_OVERRIDE_NOT_PRESENT_OR_GRANTED_RESCUE_RECEIPT"));
                }
                Log(TEXT("FIXTURE support-only Liora availability, no committed rescue receipt"));
            }
            else if (IsLock() && Camp.GetRescuedHeroineIds().Contains(Liora))
            {
                return Fail(TEXT("FRESH_LOCK_PROFILE_HAS_LIORA_SUPPORT"));
            }
            Camp.SetAllowBackgroundViewportInputForTest(true);
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            const FVector TableAnchor = Table->GetInteractionLocation();
            const FVector Offset = (Hero.GetActorLocation() - TableAnchor).GetSafeNormal2D() * 105.0;
            StagePawn(Hero, TableAnchor + Offset);
            Log(TEXT("FIXTURE positioned hero near saved Camp Table"));
            Advance(EHuntPackageStep::OpenTable);
            return true;
        }
        if (Step == EHuntPackageStep::OpenTable && Camp.CanUseGameplayInput() && Camp.GetDisplayedTarget() == *Table)
        {
            return StepWithKey(Camp, EKeys::E, EHuntPackageStep::SelectMission);
        }
        if (Step == EHuntPackageStep::SelectMission && Page == EGirlSaviorCampPage::Missions)
        {
            return SelectMission(World, Camp, *Catalog, Session);
        }
        if (Step == EHuntPackageStep::Launch && Page == EGirlSaviorCampPage::Preparation && Elapsed(0.20))
        {
            const FName SlotTwo = IsHit() ? StaticTrace : NAME_None;
            Camp.AssignSupportSlot(0, NAME_None);
            Camp.AssignSupportSlot(1, SlotTwo);
            const auto Slots = Camp.GetDraft().GetAbilityIds();
            if (IsHit() ? Slots.Num() != 2 || !Slots[0].IsNone() || Slots[1] != SlotTwo : !Slots.IsEmpty())
            {
                return Fail(TEXT("TABLE_SUPPORT_DRAFT_MISMATCH"));
            }
            const auto* Widget = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
            if (!Widget || !Widget->GetLaunchButton() || !Widget->GetLaunchButton()->GetIsEnabled())
            {
                return Fail(TEXT("TABLE_LAUNCH_CONTROL_DISABLED"));
            }
            if (!bRepeat)
            {
                WarehouseBefore = State->Warehouse;
                if (IsHit() || IsFrameOrder())
                {
                    Session.SetNextHuntRunIdForTest(HitRunId);
                }
                else if (Case == TEXT("Miss") || Case == TEXT("DefeatAfter") || Case == TEXT("WriteAfter"))
                {
                    Session.SetNextHuntRunIdForTest(MissRunId);
                }
            }
            Log(FString::Printf(TEXT("TABLE_LAUNCH map=%s mission=%s repeat=%d slot2=%s"),
                CampPackage, *HuntMission.ToString(), bRepeat, *SlotTwo.ToString()));
            Advance(EHuntPackageStep::Arrival);
            Camp.RequestLaunch();
        }
        return true;
    }

    bool SelectMission(UWorld& World, AGirlSaviorCampPlayerController& Camp, const UGirlSaviorCampDefinition& Catalog,
        UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        FText Error;
        if (!Camp.TrySelectExpeditionMission(HuntMission, Error))
        {
            return Fail(FString::Printf(TEXT("HUNT_CARD_SELECTION_FAILED %s"), *Error.ToString()));
        }
        const auto* Widget = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
        const auto* Card = Widget ? Widget->GetExpeditionCard(HuntMission) : nullptr;
        if (!Card || !Widget->GetConfigureButton() || Card->GetCardView().DisplayName.IsEmpty()
            || Widget->GetSelectedExpeditionMissionId() != HuntMission
            || Widget->GetConfigureButton()->GetIsEnabled() == IsLock())
        {
            return Fail(TEXT("AUTHORED_HUNT_CARD_MISMATCH"));
        }
        if (IsLock())
        {
            const auto& View = Card->GetCardView();
            if (View.Status != EGirlSaviorExpeditionCardStatus::Unavailable || View.StatusText.IsEmpty())
            {
                return Fail(TEXT("LOCK_STATUS_MISSING"));
            }
            Camp.OpenPreparationPage();
            const auto ResolveSelection = [&Catalog](FGirlSaviorExpeditionSelection& Selection, FText& SelectionError)
            {
                Selection.ProgressionRules = Catalog.ProgressionRules;
                return Catalog.ResolveExpedition(HuntMission, Selection.Mission, SelectionError);
            };
            const bool bAccepted = Session.RequestLaunch(World, Catalog, ResolveSelection, Error);
            if (bAccepted || Error.IsEmpty() || Session.IsLaunchPendingFrom(World)
                || Camp.GetCurrentPage() != EGirlSaviorCampPage::Missions)
            {
                return Fail(TEXT("LOCK_BYPASSED_BY_DIRECT_ADMISSION"));
            }
            return FinishHuntProbe(Case, true, FString::Printf(TEXT("LOCKED_CARD_AND_DIRECT_LAUNCH status=%s error=%s"),
                *View.StatusText.ToString(), *Error.ToString()));
        }
        Camp.OpenPreparationPage();
        Advance(EHuntPackageStep::Launch);
        return true;
    }

    const FGirlSaviorExpeditionCheckpointPuzzle* FindSavedKey(const FGirlSaviorExpeditionCheckpoint& Saved) const
    {
        return Saved.Route.Runtime.Puzzles.FindByPredicate([](const auto& Row)
        {
            return Row.FamilyId == GirlSavior::RunawayKey::FamilyId;
        });
    }

    bool VerifySavedKey(const FGirlSaviorExpeditionCheckpoint& Saved, const AGirlSaviorExpeditionPuzzle& Puzzle,
        const UGirlSaviorExpeditionLootComponent& Loot, bool bHeld, bool bInserted, bool bClaimed) const
    {
        const auto* Key = FindSavedKey(Saved);
        const auto* Connection = Saved.Route.Connections.FindByPredicate([&Puzzle](const auto& Row)
        {
            return Row.ConnectionId == Puzzle.GateConnectionId;
        });
        const auto* Cache = Saved.Loot.Caches.Find(Puzzle.RewardCache->CacheId);
        return Saved.IsStructurallyValid() && Saved.MissionId == HuntMission && Saved.Route.IsRuntimeGenerated()
            && !Saved.Objective.bCompleted && Saved.Marker.RoomId == Puzzle.RoomId
            && Key && Key->PuzzleId == Puzzle.PuzzleId && Key->RoomId == Puzzle.RoomId
            && Key->SwitchMask == (bHeld ? 1 : 0) && Key->bSolved == bInserted
            && Connection && Connection->bGateOpen == bInserted && Cache && Cache->bOpened == bClaimed
            && Saved.Loot.Bag.MaterialCounts.OrderIndependentCompareEqual(Loot.GetBagState().MaterialCounts);
    }

    bool SaveKeyBanks(const TCHAR* Label, const FGirlSaviorExpeditionCheckpoint& Saved, int64 Generation) const
    {
        const auto* Key = FindSavedKey(Saved);
        return Key && SavePuzzleBanks(Label, Saved, *Key, Generation);
    }

    bool SavePuzzleBanks(const TCHAR* Label, const FGirlSaviorExpeditionCheckpoint& Saved,
        const FGirlSaviorExpeditionCheckpointPuzzle& Puzzle, int64 Generation) const
    {
        const FString Directory = PuzzleEvidenceDir() / Label;
        if (!IFileManager::Get().MakeDirectory(*Directory, true))
        {
            return false;
        }
        bool bCopied = false;
        for (const TCHAR* Bank : { TEXT("A"), TEXT("B") })
        {
            TArray<uint8> Bytes;
            if (!ReadBank(Bank, Bytes))
            {
                continue;
            }
            const FString FileName = FString::Printf(TEXT("E1_CampaignTest_%s_%s.sav"), *Profile.ToString(EGuidFormats::Digits), Bank);
            if (!FFileHelper::SaveArrayToFile(Bytes, *(Directory / FileName), &IFileManager::Get(), FILEWRITE_NoReplaceExisting))
            {
                return false;
            }
            bCopied = true;
        }
        Log(FString::Printf(TEXT("STEP%d CHECKPOINT state=%s run=%s generation=%lld seed=%d room=%s variant=%s marker=%s dir=%s"),
            IsCapriciousCase() ? 50 : 49, Label, *Saved.RunId.ToString(), Generation, Saved.Route.Assembly.Seed,
            *Saved.Marker.RoomId.ToString(), *Puzzle.VariantId.ToString(), *Saved.Marker.MarkerId.ToString(), *Directory));
        return bCopied;
    }

    FString PuzzleEvidenceDir() const
    {
        return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()
            / (IsCapriciousCase() ? TEXT("CapriciousDoorProbe") : TEXT("RunawayKeyProbe")) / Case);
    }

    void CaptureKey(const TCHAR* Label)
    {
        if (FParse::Param(FCommandLine::Get(),
            IsCapriciousCase() ? TEXT("GirlSaviorCapriciousDoorNoCapture") : TEXT("GirlSaviorRunawayKeyNoCapture")))
        {
            return;
        }
        IFileManager::Get().MakeDirectory(*PuzzleEvidenceDir(), true);
        const FString Path = PuzzleEvidenceDir() / (FString(Label) + TEXT(".png"));
        FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
        KeyCaptures.Add(Path);
    }

    void AdvanceKey(ERunawayKeyStep Next, const UWorld& World)
    {
        KeyStep = Next;
        KeyStepGameSeconds = World.GetTimeSeconds();
    }

    bool TickRunawayKey(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        UGirlSaviorCampaignSaveSubsystem& Campaign, UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        using namespace GirlSavior::RunawayKey;
        UWorld& World = *Hero.GetWorld();
        if (Encounter.GetRunState() == EGirlSaviorRunState::Recovery || Encounter.GetRunState() == EGirlSaviorRunState::Defeated)
        {
            return Fail(TEXT("RUNAWAY_KEY_RUN_RECOVERED_OR_HERO_DEFEATED"));
        }
        Controller.SetAllowBackgroundViewportInputForTest(true);
        if (!IsRunawayKeyRead() && Encounter.GetRunState() == EGirlSaviorRunState::Waiting)
        {
            const auto* Start = Encounter.Rooms.IsEmpty() ? nullptr : Encounter.Rooms[0].Get();
            return (Start && Walk(Controller, Hero, Start->GetActorLocation())) || Fail(TEXT("ENTRY_MOVE_MISSING"));
        }
        const auto* Saved = Session.GetVerifiedCheckpoint(World);
        if (!Saved || (!IsRunawayKeyRead() && Encounter.GetRunState() != EGirlSaviorRunState::Active))
        {
            return true;
        }
        const auto& Loot = Encounter.GetExpeditionLoot();
        auto* Puzzle = Route.FixedPuzzle.Get();
        if (!Puzzle || !Puzzle->IsRunawayKey() || !Puzzle->GetSecondaryPoint() || !Puzzle->RequestPoint
            || !Puzzle->RewardCache || !FindSavedKey(*Saved))
        {
            return Fail(FString::Printf(TEXT("NO_RUNAWAY_KEY seed=%d rooms=%d"),
                Saved->Route.Assembly.Seed, Saved->Route.Rooms.Num()));
        }
        if (!Route.GeneratedPuzzleGate || Route.GeneratedPuzzleGate->IsOpen() != Puzzle->IsSolved() || Route.IsObjectiveComplete()
            || !Route.GeneratedObjectiveGate || Route.GeneratedObjectiveGate->IsOpen())
        {
            return Fail(TEXT("HUNT_OBJECTIVE_OR_FINAL_GATE_CHANGED"));
        }
        const FName CacheId = Puzzle->RewardCache->CacheId;
        const FTransform RoomTransform = Puzzle->GetActorTransform();
        const auto AtLocal = [&Hero, &RoomTransform](const FVector& Local, double Radius = 43.0)
        {
            return FVector::Dist2D(Hero.GetActorLocation(), RoomTransform.TransformPosition(Local)) <= Radius;
        };
        const auto WalkLocal = [this, &Controller, &Hero, &RoomTransform](const FVector& Local)
        {
            return Walk(Controller, Hero, RoomTransform.TransformPosition(Local)) || Fail(TEXT("MOVE_ACTION_UNAVAILABLE"));
        };
        const auto KeyNear = [Puzzle, &RoomTransform](const FVector& Local)
        {
            return FVector::Dist2D(Puzzle->GetSecondaryPoint()->GetActorLocation(), RoomTransform.TransformPosition(Local)) <= 55.0;
        };
        const auto* PhysicalRoom = Encounter.GetPhysicalHeroRoom();
        const bool bInKeyRoom = PhysicalRoom && PhysicalRoom->RoomId == Puzzle->RoomId;
        const bool bOpened = Loot.IsCacheOpened(CacheId);
        const auto CopyCheckpoint = [this, &Campaign, Saved, Puzzle, &Loot](const TCHAR* Label, bool bHeld, bool bInserted, bool bClaimed)
        {
            return VerifySavedKey(*Saved, *Puzzle, Loot, bHeld, bInserted, bClaimed)
                && SaveKeyBanks(Label, *Saved, Campaign.GetGeneration());
        };
        if (IsRunawayKeyRead())
        {
            const bool bHeld = Case != TEXT("RunawayKeyReadBefore");
            const bool bClaimed = Case == TEXT("RunawayKeyReadClaimed");
            const bool bInserted = bClaimed || Case == TEXT("RunawayKeyReadInserted");
            const bool bMatches = ReadCheckpoint && Saved->RunId == ReadCheckpoint->RunId && Saved->Marker.MarkerId == ReadCheckpoint->Marker.MarkerId
                && Saved->Route.BindingSignature == ReadCheckpoint->Route.BindingSignature
                && Saved->Route.Assembly.Seed == ReadCheckpoint->Route.Assembly.Seed
                && bInKeyRoom && Puzzle->HasCapturedKey() == bHeld && Puzzle->IsSolved() == bInserted
                && bOpened == bClaimed && Loot.IsPuzzleCacheUnlocked(CacheId) == bInserted
                && (bHeld || (!Puzzle->CanCatchKey() && KeyNear(Plinth)))
                && VerifySavedKey(*Saved, *Puzzle, Loot, bHeld, bInserted, bClaimed);
            return FinishHuntProbe(Case, bMatches, FString::Printf(TEXT("STEP49 COLD_REPLAY held=%d inserted=%d claimed=%d room=%s"),
                bHeld, bInserted, bClaimed, *Saved->Marker.RoomId.ToString()));
        }
        if (!Controller.GetGameplayInputAvailable())
        {
            return true;
        }
        const FVector ApproachLane(525, 0, 0);
        const FVector LaunchChase(525, 225, 0);
        const FVector WestOutside(-1050, 0, 0);
        const FVector EastLane(770, 0, 0);
        const FVector EastOutside(1040, 0, 0);
        const FVector RestLane(-390, 0, 0);
        const FVector CacheLane(450, 0, 0);
        const bool bFirstIntercept = Case == TEXT("RunawayKeyFirst");
        const double StepAge = World.GetTimeSeconds() - KeyStepGameSeconds;
        switch (KeyStep)
        {
        case ERunawayKeyStep::Approach:
            if (!bKeyStaged)
            {
                Controller.SetAllowBackgroundViewportInputForTest(true);
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
                StagePawn(Hero, RoomTransform.TransformPosition(WestOutside));
                Route.ResetCheckpointArrival(Hero.GetActorLocation());
                bKeyStaged = true;
                Log(TEXT("STEP49 FIXTURE staged outside west puzzle entrance"));
                return true;
            }
            if (!AtLocal(ApproachLane))
            {
                return WalkLocal(ApproachLane);
            }
            if (!bInKeyRoom || !KeyNear(Plinth) || bOpened || !CopyCheckpoint(TEXT("Before"), false, false, false))
            {
                return Fail(TEXT("BEFORE_CAPTURE_CHECKPOINT_OR_PLINTH_MISMATCH"));
            }
            if (Case == TEXT("RunawayKeyManual"))
            {
                Controller.SetAllowBackgroundViewportInputForTest(false);
                Log(TEXT("STEP49 MANUAL_READY controller=player"));
                return false;
            }
            CaptureKey(TEXT("01-approach"));
            AdvanceKey(ERunawayKeyStep::RunOut, World);
            return true;
        case ERunawayKeyStep::RunOut:
            if (KeyNear(Plinth) && !bKeyChaseCaptured)
            {
                return WalkLocal(LaunchChase);
            }
            if (!bKeyChaseCaptured)
            {
                CaptureKey(TEXT("02-chase"));
                bKeyChaseCaptured = true;
            }
            if (!AtLocal(ApproachLane) && !bKeyInRetreatLane)
            {
                return WalkLocal(ApproachLane);
            }
            bKeyInRetreatLane = true;
            if (bInKeyRoom || !AtLocal(WestOutside))
            {
                return WalkLocal(WestOutside);
            }
            if (Puzzle->HasCapturedKey() || !KeyNear(Plinth) || Puzzle->CanCatchKey())
            {
                return Fail(TEXT("UNCAUGHT_RETREAT_DID_NOT_RESET"));
            }
            Log(TEXT("STEP49 UNCAUGHT_RETREAT reset_to_plinth=1"));
            AdvanceKey(ERunawayKeyStep::Reenter, World);
            return true;
        case ERunawayKeyStep::Reenter:
            if (!bKeyReturnedToApproach && !AtLocal(ApproachLane))
            {
                return WalkLocal(ApproachLane);
            }
            bKeyReturnedToApproach = true;
            if (KeyNear(Plinth) && !Puzzle->CanCatchKey())
            {
                return WalkLocal(LaunchChase);
            }
            AdvanceKey(ERunawayKeyStep::FindRestingKey, World);
            return true;
        case ERunawayKeyStep::ThreatReset:
            if (StepAge < .35) { return true; }
            if (!KeyPursuer.IsValid() || !AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(Encounter, Hero)
                || !KeyNear(Plinth) || Puzzle->CanCatchKey() || Puzzle->HasCapturedKey())
            {
                return Fail(TEXT("THREAT_DID_NOT_RESET_KEY"));
            }
            CaptureKey(TEXT("PressureReset"));
            Log(TEXT("STEP49 ACTIVE_PURSUER reset_to_plinth=1 controlled_removal=1"));
            ApplyFixtureDamage(*KeyPursuer->GetDamageReceiver(), EGirlSaviorFaction::Hero, 99999.f, TEXT("KeyPressureEnd"));
            StagePawn(Hero, RoomTransform.TransformPosition(ApproachLane));
            AdvanceKey(ERunawayKeyStep::DashStart, World);
            return true;
        case ERunawayKeyStep::DashStart:
            if (StepAge < .5) { return true; }
            if (FVector::Dist2D(Puzzle->GetSecondaryPoint()->GetActorLocation(), RoomTransform.TransformPosition(Plinth)) < 100.)
            {
                return WalkLocal(LaunchChase);
            }
            if (!CastChecked<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement())->TryStartDash(
                RoomTransform.TransformVectorNoScale(FVector::RightVector))) { return Fail(TEXT("DASH_REJECTED")); }
            AdvanceKey(ERunawayKeyStep::DashLanding, World);
            return true;
        case ERunawayKeyStep::DashLanding:
            if (StepAge < .45) { return true; }
            if (!Puzzle->CanCatchKey() || !Puzzle->GetSecondaryPoint()->IsPawnInReach(Hero)
                || KeyNear(FirstExit) || KeyNear(SecondCorner)) { return Fail(TEXT("DASH_DID_NOT_INTERCEPT")); }
            CaptureKey(TEXT("DashCatch"));
            Log(TEXT("STEP49 DASH_ENDPOINT stopped_off_corner=1"));
            if (!Press(Controller, EKeys::E)) { return Fail(TEXT("DASH_CATCH_E_FAILED")); }
            AdvanceKey(ERunawayKeyStep::Held, World);
            return true;
        case ERunawayKeyStep::HeldThreat:
        {
            if (StepAge < .25) { return true; }
            FText BlockReason;
            if (!KeyPursuer.IsValid() || !Puzzle->HasCapturedKey() || !Puzzle->RequestPoint->IsPawnInReach(Hero)
                || Route.TryInteract(Hero, BlockReason) || BlockReason.IsEmpty() || Puzzle->IsSolved())
            {
                return Fail(TEXT("HELD_PRESSURE_DID_NOT_BLOCK_INSERTION"));
            }
            Log(FString::Printf(TEXT("STEP49 HELD_PRESERVED blocked=%s"), *BlockReason.ToString()));
            return FinishHuntProbe(Case, true, TEXT("STEP49 pressure_reset dash_catch held_threat"));
        }
        case ERunawayKeyStep::FindRestingKey:
            if (Case == TEXT("RunawayKeyPressure"))
            {
                KeyPursuer = Encounter.SpawnPuzzlePressurePursuerForTest(RoomTransform.TransformPosition(FVector(230,110,0)));
                if (!KeyPursuer.IsValid()) { return Fail(TEXT("PRESSURE_SPAWN_FAILED")); }
                AdvanceKey(ERunawayKeyStep::ThreatReset, World);
                return true;
            }
            if (bFirstIntercept && !Puzzle->CanCatchKey())
            {
                return WalkLocal(FirstExit - FVector(0, 60, 0));
            }
            if (!bKeyReachedRestLane)
            {
                if (!bFirstIntercept)
                {
                    if (!AtLocal(FVector(-80,650,0)))
                    {
                        const FVector Local = RoomTransform.InverseTransformPosition(Hero.GetActorLocation());
                        return WalkLocal(Local.X > 10 ? FVector(-80,90,0) : FVector(-80,650,0));
                    }
                }
                bKeyReachedRestLane = true;
            }
            if (!bFirstIntercept && !Puzzle->CanCatchKey() && StepAge > 12. && !bLimpCaptured)
            {
                bLimpCaptured = true;
                CaptureKey(TEXT("Limp"));
            }
            if (!bFirstIntercept && Puzzle->CanCatchKey() && !bFallCaptured)
            {
                bFallCaptured = true;
                CaptureKey(TEXT("Fall"));
                Log(FString::Printf(TEXT("STEP49 EXHAUSTED after chase movement seconds=%.3f"), StepAge));
            }
            if (StepAge < 4.0 || !Puzzle->CanCatchKey())
            {
                return true;
            }
            if (!KeyFirstWaitingSeconds)
            {
                KeyFirstWaitingSeconds = World.GetTimeSeconds();
            }
            if (World.GetTimeSeconds() - *KeyFirstWaitingSeconds < 1.0)
            {
                return true;
            }
            const FVector CatchAt = bFirstIntercept ? FirstExit : SecondCorner;
            if (!KeyNear(CatchAt))
            {
                return Fail(bFirstIntercept ? TEXT("FIRST_EXIT_INTERCEPT_MISSED") : TEXT("LATE_CHASE_DID_NOT_WAIT_AT_SECOND_CORNER"));
            }
            if (!Puzzle->GetSecondaryPoint()->IsPawnInReach(Hero))
            {
                return WalkLocal(CatchAt);
            }
            if (!bKeySeatedCaptured)
            {
                CaptureKey(bFirstIntercept ? TEXT("03-first-exit") : TEXT("03-second-corner"));
                bKeySeatedCaptured = true;
                return true;
            }
            if (!Press(Controller, EKeys::E)) { return Fail(TEXT("CATCH_E_FAILED")); }
            AdvanceKey(ERunawayKeyStep::Held, World);
            return true;
        case ERunawayKeyStep::Held:
            if (!Puzzle->HasCapturedKey() || StepAge < 0.3) { return true; }
            if (Puzzle->IsSolved() || bOpened || !CopyCheckpoint(TEXT("Held"), true, false, false))
            {
                return Fail(TEXT("CATCH_E_CHECKPOINT_MISMATCH"));
            }
            if (Case == TEXT("RunawayKeyPressure"))
            {
                StagePawn(Hero, RoomTransform.TransformPosition(Lock));
                KeyPursuer = Encounter.SpawnPuzzlePressurePursuerForTest(RoomTransform.TransformPosition(FVector(440,80,0)));
                if (!KeyPursuer.IsValid()) { return Fail(TEXT("HELD_PRESSURE_SPAWN_FAILED")); }
                AdvanceKey(ERunawayKeyStep::HeldThreat, World);
                return true;
            }
            CaptureKey(TEXT("03b-held"));
            AdvanceKey(ERunawayKeyStep::Insert, World);
            return true;
        case ERunawayKeyStep::Insert:
            if (!bKeyLeftRestLane)
            {
                if (!AtLocal(RestLane)) { return WalkLocal(RestLane); }
                bKeyLeftRestLane = true;
            }
            if (!bKeyReachedEastLane)
            {
                if (!AtLocal(EastLane)) { return WalkLocal(EastLane); }
                bKeyReachedEastLane = true;
            }
            if (!Puzzle->RequestPoint->IsPawnInReach(Hero))
            {
                return WalkLocal(Lock);
            }
            if (!Press(Controller, EKeys::E)) { return Fail(TEXT("INSERT_E_FAILED")); }
            AdvanceKey(ERunawayKeyStep::Open, World);
            return true;
        case ERunawayKeyStep::Open:
            if (!Puzzle->IsSolved() || StepAge < 0.65) { return true; }
            if (bOpened || !Loot.IsPuzzleCacheUnlocked(CacheId) || !CopyCheckpoint(TEXT("Inserted"), true, true, false))
            {
                return Fail(TEXT("INSERT_E_CHECKPOINT_MISMATCH"));
            }
            BagBeforeKeyChest = Loot.GetBagState().MaterialCounts;
            CaptureKey(TEXT("04-inserted"));
            AdvanceKey(ERunawayKeyStep::Cross, World);
            return true;
        case ERunawayKeyStep::Cross:
            if (bOpened) { return Fail(TEXT("CHEST_OPENED_BEFORE_CROSSING")); }
            if (!bKeyReturnedToEastLane)
            {
                if (!AtLocal(EastLane)) { return WalkLocal(EastLane); }
                bKeyReturnedToEastLane = true;
            }
            if (bInKeyRoom || !PhysicalRoom)
            {
                return WalkLocal(EastOutside);
            }
            CaptureKey(TEXT("04b-crossing"));
            Log(FString::Printf(TEXT("STEP49 WALKED_OUTBOUND_GATE room=%s chest_closed=1"), *PhysicalRoom->RoomId.ToString()));
            AdvanceKey(ERunawayKeyStep::ReturnToChest, World);
            return true;
        case ERunawayKeyStep::ReturnToChest:
            if (!bKeyReachedCacheLane)
            {
                if (!AtLocal(CacheLane)) { return WalkLocal(CacheLane); }
                bKeyReachedCacheLane = true;
            }
            if (!Puzzle->RewardCache->IsPawnInReach(Hero))
            {
                return WalkLocal(Cache);
            }
            if (!bKeyChestCaptured)
            {
                if (bOpened || !bInKeyRoom) { return Fail(TEXT("CLOSED_CACHE_NOT_IN_PUZZLE_ROOM")); }
                if (!Route.GetInteractionView(Hero).Status.ToString().Contains(TEXT("сбежавшего ключа")))
                {
                    return Fail(TEXT("WRONG_KEY_CACHE_LABEL"));
                }
                CaptureKey(TEXT("05-closed-reward"));
                bKeyChestCaptured = true;
                return true;
            }
            if (!Press(Controller, EKeys::E)) { return Fail(TEXT("REWARD_E_FAILED")); }
            AdvanceKey(ERunawayKeyStep::Claimed, World);
            return true;
        case ERunawayKeyStep::Claimed:
            if (!bOpened || StepAge < 0.3) { return true; }
            for (const auto& Award : FindSavedKey(*Saved)->Awards)
            {
                BagBeforeKeyChest.FindOrAdd(Award.MaterialId) += Award.Count;
            }
            if (!BagBeforeKeyChest.OrderIndependentCompareEqual(Loot.GetBagState().MaterialCounts)
                || !CopyCheckpoint(TEXT("Claimed"), true, true, true))
            {
                return Fail(TEXT("REWARD_ONCE_CHECKPOINT_MISMATCH"));
            }
            CaptureKey(TEXT("06-claimed"));
            if (!Press(Controller, EKeys::E)) { return Fail(TEXT("REPEAT_REWARD_E_FAILED")); }
            AdvanceKey(ERunawayKeyStep::Repeat, World);
            return true;
        case ERunawayKeyStep::Repeat:
            if (StepAge < 0.5) { return true; }
            return FinishHuntProbe(Case, bOpened && BagBeforeKeyChest.OrderIndependentCompareEqual(Loot.GetBagState().MaterialCounts)
                && !KeyCaptures.ContainsByPredicate([](const FString& File) { return !IFileManager::Get().FileExists(*File); }),
                FString::Printf(TEXT("STEP49 REWARD_ONCE capture_requests=%d"), KeyCaptures.Num()));
        }
        return Fail(TEXT("UNEXPECTED_RUNAWAY_KEY_STEP"));
    }

    bool TickCapriciousDoor(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        UGirlSaviorCampaignSaveSubsystem& Campaign, UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        using namespace GirlSavior::CapriciousDoor;
        UWorld& World = *Hero.GetWorld();
        const auto RunState = Encounter.GetRunState();
        if (RunState == EGirlSaviorRunState::Recovery || RunState == EGirlSaviorRunState::Defeated)
        {
            return Fail(TEXT("CAPRICIOUS_RUN_RECOVERED_OR_HERO_DEFEATED"));
        }
        Controller.SetAllowBackgroundViewportInputForTest(true);
        const auto* Saved = Session.GetVerifiedCheckpoint(World);
        if (!IsCapriciousRead() && RunState == EGirlSaviorRunState::Waiting)
        {
            const auto* Start = Encounter.Rooms.IsEmpty() ? nullptr : Encounter.Rooms[0].Get();
            return (Start && Walk(Controller, Hero, Start->GetActorLocation())) || Fail(TEXT("ENTRY_MOVE_MISSING"));
        }
        if (!Campaign.UsesIsolatedCampaignStorage()) { return Fail(TEXT("CAPRICIOUS_REQUIRES_ISOLATED_PROFILE")); }
        if (!Saved) { return true; }
        const auto* Puzzle = Route.FixedPuzzle.Get();
        const auto* Gate = Route.GeneratedPuzzleGate.Get();
        const bool bStatue = Case.StartsWith(TEXT("CapriciousStatue"));
        if (!Puzzle || Puzzle->IsRunawayKey() || Puzzle->IsStatueRequest() != bStatue || !Puzzle->RequestPoint
            || !Puzzle->GetSecondaryPoint() || !Puzzle->RewardCache || !Gate)
        {
            return Fail(FString::Printf(TEXT("WRONG_CAPRICIOUS_REQUEST expected_statue=%d seed=%d puzzle=%s"),
                bStatue, Saved->Route.Assembly.Seed, Puzzle ? *Puzzle->PuzzleId.ToString() : TEXT("none")));
        }
        if (Gate->IsOpen() != Puzzle->IsSolved() || Route.IsObjectiveComplete()
            || !Route.GeneratedObjectiveGate || Route.GeneratedObjectiveGate->IsOpen())
        {
            return Fail(TEXT("CAPRICIOUS_GATE_OR_OBJECTIVE_CHANGED"));
        }
        const int32 LapDirection = bStatue ? Puzzle->GetLapDirection() : 0;
        if (bStatue && CapriciousLapDirection == 0)
        {
            int32 ExpectedDirection = LapDirection;
            FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorExpectedLapDirection="), ExpectedDirection);
            if ((LapDirection != 1 && LapDirection != -1) || LapDirection != ExpectedDirection)
            {
                return Fail(FString::Printf(TEXT("CAPRICIOUS_LAP_DIRECTION actual=%d expected=%d"), LapDirection, ExpectedDirection));
            }
            CapriciousLapDirection = LapDirection;
            Log(FString::Printf(TEXT("STEP50 LAP_DIRECTION direction=%d seed=%d read=%d"),
                LapDirection, Saved->Route.Assembly.Seed, IsCapriciousRead()));
        }
        if (LapDirection != CapriciousLapDirection) { return Fail(TEXT("CAPRICIOUS_LAP_DIRECTION_CHANGED")); }
        const auto* Row = Saved->Route.Runtime.Puzzles.FindByPredicate([Puzzle](const auto& Entry)
        {
            return Entry.PuzzleId == Puzzle->PuzzleId;
        });
        const auto& Loot = Encounter.GetExpeditionLoot();
        const FName CacheId = Puzzle->RewardCache->CacheId;
        const auto* SavedCache = Saved->Loot.Caches.Find(CacheId);
        if (!Row || Row->InputOrder.Num() != 2 || Row->InputOrder[0] != Puzzle->RequestPoint->SourceId
            || Row->InputOrder[1] != Puzzle->GetSecondaryPoint()->SourceId || !SavedCache
            || Row->Awards.Num() != 1 || Row->Awards[0].MaterialId != Loot.GetOrdinaryMaterialId()
            || Row->Awards[0].Count <= 0)
        {
            return Fail(TEXT("CAPRICIOUS_PAIR_OR_ORDINARY_CHIP_MISMATCH"));
        }
        const bool bOpened = Loot.IsCacheOpened(CacheId);
        const bool bUnlocked = Loot.IsPuzzleCacheUnlocked(CacheId);
        const auto* PhysicalRoom = Encounter.GetPhysicalHeroRoom();
        const bool bInPuzzleRoom = PhysicalRoom && PhysicalRoom->RoomId == Puzzle->RoomId;
        const auto VerifySavedState = [&](bool bSolved, bool bClaimed)
        {
            const auto* Connection = Saved->Route.Connections.FindByPredicate([Puzzle](const auto& Entry)
            {
                return Entry.ConnectionId == Puzzle->GateConnectionId;
            });
            return Saved->IsStructurallyValid() && Saved->MissionId == HuntMission && Saved->Route.IsRuntimeGenerated()
                && !Saved->Objective.bCompleted && Row->bSolved == bSolved && Connection && Connection->bGateOpen == bSolved
                && SavedCache->bOpened == bClaimed && Puzzle->IsSolved() == bSolved && bUnlocked == bSolved && bOpened == bClaimed
                && Saved->Loot.Bag.MaterialCounts.OrderIndependentCompareEqual(Loot.GetBagState().MaterialCounts);
        };
        if (IsCapriciousRead())
        {
            const bool bClaimed = Case.EndsWith(TEXT("Claimed"));
            const bool bSolved = bClaimed || Case.EndsWith(TEXT("Solved"));
            const auto* BeforeTravel = ReadCheckpoint ? ReadCheckpoint->Route.Runtime.Puzzles.FindByPredicate([Row](const auto& Entry)
            {
                return Entry.PuzzleId == Row->PuzzleId;
            }) : nullptr;
            if (!PhysicalRoom) { return true; }
            const bool bMatches = BeforeTravel && BeforeTravel->InputOrder == Row->InputOrder
                && BeforeTravel->VariantId == Row->VariantId && BeforeTravel->Awards == Row->Awards
                && PhysicalRoom->RoomId == Saved->Marker.RoomId
                && Saved->RunId == ReadCheckpoint->RunId && Saved->Marker.MarkerId == ReadCheckpoint->Marker.MarkerId
                && Saved->Route.Assembly.Seed == ReadCheckpoint->Route.Assembly.Seed
                && Saved->Route.BindingSignature == ReadCheckpoint->Route.BindingSignature
                && (bSolved || Puzzle->GetLapProgress() == 0) && VerifySavedState(bSolved, bClaimed);
            return FinishHuntProbe(Case, bMatches, FString::Printf(TEXT("STEP50 COLD_REPLAY statue=%d solved=%d claimed=%d direction=%d room=%s"),
                bStatue, bSolved, bClaimed, LapDirection, *Saved->Marker.RoomId.ToString()));
        }
        if (RunState != EGirlSaviorRunState::Active || !Controller.GetGameplayInputAvailable()) { return true; }

        const FTransform Room = Puzzle->GetActorTransform();
        const FVector Threshold = Gate->Bounds->GetComponentLocation();
        const FVector Outward = (Threshold - Room.GetLocation()).GetSafeNormal2D();
        const FVector Request = Puzzle->RequestPoint->InteractionVolume->GetComponentLocation();
        const FVector Secondary = Puzzle->GetSecondaryPoint()->InteractionVolume->GetComponentLocation();
        const FVector RingCenter = Puzzle->GetSecondaryPoint()->GetFloorCueLocation();
        const FVector Cache = Puzzle->RewardCache->InteractionVolume->GetComponentLocation();
        const bool bClaimBeforeCrossing = Case.EndsWith(TEXT("WriteClaimed"));
        const bool bWrongFirstNeighbor = Case == TEXT("CapriciousStatueWrongWay");
        const bool bReverseLap = Case == TEXT("CapriciousStatueReverse");
        const int32 RetryStartPrint = (bWrongFirstNeighbor || bReverseLap) ? 0 : LapDirection;
        const auto Near = [&Hero](const FVector& Target, double ToleranceCm = 25.0)
        {
            return FVector::Dist2D(Hero.GetActorLocation(), Target) <= ToleranceCm;
        };
        const auto Move = [&](const FVector& Target)
        {
            return Walk(Controller, Hero, Target) || Fail(TEXT("CAPRICIOUS_MOVE_ACTION_UNAVAILABLE"));
        };
        const auto SetStep = [this](ECapriciousDoorStep Next)
        {
            CapriciousStep = Next;
            StepStarted = FPlatformTime::Seconds();
        };
        const auto Print = [&](int32 Index, double RadiusScale = 1.0)
        {
            const int32 Wrapped = (Index % PrintCount + PrintCount) % PrintCount;
            return RingCenter + Room.TransformVectorNoScale(PrintOffset(Wrapped) * RadiusScale);
        };
        const auto CaptureLapPose = [&](const TCHAR* Label)
        {
            if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorCapriciousDoorNoCapture"))) { return true; }
            FVector2D HeroPixel;
            int32 ViewWidth = 0;
            int32 ViewHeight = 0;
            Controller.GetViewportSize(ViewWidth, ViewHeight);
            if (!Controller.ProjectWorldLocationToScreen(Hero.GetActorLocation(), HeroPixel)
                || HeroPixel.X < 0 || HeroPixel.Y < 0 || HeroPixel.X >= ViewWidth || HeroPixel.Y >= ViewHeight)
            {
                return Fail(FString::Printf(TEXT("CAPRICIOUS_HERO_OUT_OF_VIEW capture=%s"), Label));
            }
            CaptureKey(Label);
            return true;
        };
        const auto Finish = [&]()
        {
            return FinishHuntProbe(Case, bOpened && PuzzleMaterials.OrderIndependentCompareEqual(Loot.GetBagState().MaterialCounts)
                && !KeyCaptures.ContainsByPredicate([](const FString& File) { return !IFileManager::Get().FileExists(*File); }),
                FString::Printf(TEXT("STEP50 CROSSED_GATE REWARD_ONCE statue=%d capture_requests=%d"), bStatue, KeyCaptures.Num()));
        };
        switch (CapriciousStep)
        {
        case ECapriciousDoorStep::Approach:
            if (!bCapriciousStaged)
            {
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
                StagePawn(Hero, Room.TransformPosition(FVector(-1050, 0, 0)));
                Route.ResetCheckpointArrival(Hero.GetActorLocation());
                bCapriciousStaged = true;
                Log(TEXT("STEP50 FIXTURE staged outside west puzzle entrance"));
                return true;
            }
            if (!bInPuzzleRoom || !Near(Room.TransformPosition(FVector(475, 0, 0)), 45.0))
            {
                return Move(Room.TransformPosition(FVector(475, 0, 0)));
            }
            if (Saved->Marker.RoomId != Puzzle->RoomId) { return true; }
            if (Row->bRequestRead || !VerifySavedState(false, false)
                || !SavePuzzleBanks(TEXT("Before"), *Saved, *Row, Campaign.GetGeneration()))
            {
                return Fail(TEXT("CAPRICIOUS_BEFORE_CHECKPOINT_MISMATCH"));
            }
            if (Case.EndsWith(TEXT("Manual")))
            {
                Controller.SetAllowBackgroundViewportInputForTest(false);
                Log(TEXT("STEP50 MANUAL_READY controller=player"));
                return false;
            }
            CapriciousGeneration = Campaign.GetGeneration();
            CaptureKey(TEXT("01-approach"));
            SetStep(ECapriciousDoorStep::RepeatRequest);
            return true;
        case ECapriciousDoorStep::RepeatRequest:
        {
            if (!Puzzle->RequestPoint->IsPawnInReach(Hero)) { return Move(Request); }
            if (!Elapsed(0.35)) { return true; }
            const FString RequestStatus = Puzzle->GetActionStatus(*Puzzle->RequestPoint, Hero).ToString();
            if (RequestStatus.IsEmpty() || (CapriciousPrint == 1 && RequestStatus == CapriciousRequestStatus))
            {
                return Fail(TEXT("CAPRICIOUS_REQUEST_HINT_DID_NOT_APPEAR"));
            }
            CapriciousRequestStatus = RequestStatus;
            if (!Press(Controller, EKeys::E)) { return Fail(TEXT("CAPRICIOUS_REQUEST_E_FAILED")); }
            ++CapriciousPrint;
            if (CapriciousPrint == 2)
            {
                CaptureKey(TEXT("02-request"));
                CapriciousPrint = 0;
                SetStep(ECapriciousDoorStep::CheckHint);
            }
            else { SetStep(ECapriciousDoorStep::RepeatRequest); }
            return true;
        }
        case ECapriciousDoorStep::CheckHint:
            if (!Elapsed(0.35)) { return true; }
            if (Puzzle->IsSolved() || Campaign.GetGeneration() != CapriciousGeneration
                || Puzzle->GetActionStatus(*Puzzle->RequestPoint, Hero).ToString() != CapriciousRequestStatus)
            {
                return Fail(TEXT("CAPRICIOUS_REQUEST_CHANGED_CHECKPOINT_OR_GATE"));
            }
            SetStep(ECapriciousDoorStep::ReachProp);
            return true;
        case ECapriciousDoorStep::ReachProp:
            if (Case == TEXT("CapriciousVaseImpact"))
            {
                auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement());
                if (!Movement->DashSettings) { return Fail(TEXT("MISSING_DASH")); }
                const FVector Start = Secondary + FVector(Movement->DashSettings->Distance, 0, 0);
                if (!Near(Start)) { return Move(Start); }
                SetStep(ECapriciousDoorStep::Aim);
                return true;
            }
            if (!bStatue)
            {
                if (!Puzzle->GetSecondaryPoint()->IsPawnInReach(Hero)) { return Move(Secondary); }
                CaptureKey(TEXT("03-cracked-vase"));
                SetStep(ECapriciousDoorStep::Solve);
                return true;
            }
            if (!Near(Print(0))) { return Move(Print(0)); }
            if (Puzzle->GetLapProgress() != 1 || !Puzzle->CanStartLap()) { return Fail(TEXT("CAPRICIOUS_FIRST_PRINT")); }
            if (bWrongFirstNeighbor && !CaptureLapPose(TEXT("03-partial-lap"))) { return false; }
            SetStep(ECapriciousDoorStep::InterruptLap);
            return true;
        case ECapriciousDoorStep::Aim:
        {
            FVector2D Pixel;
            if (!Controller.ProjectWorldLocationToScreen(Secondary, Pixel)) { return Fail(TEXT("VASE_OUT_OF_VIEW")); }
            Controller.SetMouseLocation(FMath::RoundToInt(Pixel.X), FMath::RoundToInt(Pixel.Y));
            if (!Elapsed(.4)) { return true; }
            NextFireChange = Hero.GetFireComponent()->GetNextShotGameTime();
            if (!SendGameKey(Controller, EKeys::LeftMouseButton, IE_Pressed)) { return Fail(TEXT("VASE_INPUT")); }
            SetStep(ECapriciousDoorStep::Fire);
            return true;
        }
        case ECapriciousDoorStep::Fire:
            if (!Elapsed(.35)) { return true; }
            if (!SendGameKey(Controller, EKeys::LeftMouseButton, IE_Released)
                || Hero.GetFireComponent()->GetNextShotGameTime() <= NextFireChange || Puzzle->IsSolved()
                || !CastChecked<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement())->TryStartDash(
                    (Secondary - Hero.GetActorLocation()).GetSafeNormal2D()))
            {
                return Fail(TEXT("VASE_FIRE_OR_DASH"));
            }
            SetStep(ECapriciousDoorStep::Dash);
            return true;
        case ECapriciousDoorStep::Dash:
            if (!Elapsed(.5)) { return true; }
            if (Puzzle->IsSolved() || !Puzzle->GetSecondaryPoint()->IsPawnInReach(Hero))
            {
                return Fail(TEXT("VASE_IMPACT"));
            }
            CaptureKey(TEXT("03-vase-after-impact"));
            Log(TEXT("STEP50 MAPPED_SHOT_AND_DASH vase_intact=1"));
            SetStep(ECapriciousDoorStep::Solve);
            return true;
        case ECapriciousDoorStep::InterruptLap:
            if (bWrongFirstNeighbor)
            {
                if (!Puzzle->CanStartLap())
                {
                    if (Puzzle->GetLapProgress() != 0) { return Fail(TEXT("CAPRICIOUS_WRONG_FIRST_NEIGHBOR_ACCEPTED")); }
                    CapriciousResetGameSeconds = World.GetTimeSeconds();
                    SetStep(ECapriciousDoorStep::LapBlackout);
                    return true;
                }
                if (Near(Print(-LapDirection), 19.0)) { return Fail(TEXT("CAPRICIOUS_WRONG_FIRST_NEIGHBOR_DID_NOT_FAIL")); }
                return Move(Print(-LapDirection));
            }
            if (!Near(Print(LapDirection))) { return Move(Print(LapDirection)); }
            if (Puzzle->GetLapProgress() < 2) { return Fail(TEXT("CAPRICIOUS_LAP_DID_NOT_ADVANCE")); }
            if (!CaptureLapPose(TEXT("03-partial-lap"))) { return false; }
            if (Case == TEXT("CapriciousStatuePressure"))
            {
                KeyPursuer = Encounter.SpawnPuzzlePressurePursuerForTest(Room.TransformPosition(FVector(260, 210, 0)));
                if (!KeyPursuer.IsValid()) { return Fail(TEXT("STATUE_PURSUER_SPAWN")); }
                SetStep(ECapriciousDoorStep::Threat);
                return true;
            }
            SetStep(ECapriciousDoorStep::ResetLap);
            return true;
        case ECapriciousDoorStep::Threat:
            if (!Elapsed(.35)) { return true; }
            if (!KeyPursuer.IsValid() || !AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(Encounter,Hero)
                || Puzzle->GetLapProgress() != 0 || Puzzle->IsSolved()) { return Fail(TEXT("STATUE_THREAT_RESET")); }
            if (!bCapriciousThreatCaptured)
            {
                CaptureKey(TEXT("03-interruption"));
                bCapriciousThreatCaptured = true;
            }
            if (!Near(Print(RetryStartPrint, 1.65))) { return Move(Print(RetryStartPrint, 1.65)); }
            Log(TEXT("STEP50 PURSUER reset=1 controlled_removal=1"));
            ApplyFixtureDamage(*KeyPursuer->GetDamageReceiver(), EGirlSaviorFaction::Hero, 99999.f, TEXT("StatuePressureEnd"));
            SetStep(ECapriciousDoorStep::RecoverAfterThreat);
            return true;
        case ECapriciousDoorStep::RecoverAfterThreat:
            if (!Near(Print(RetryStartPrint, 1.65))) { return Move(Print(RetryStartPrint, 1.65)); }
            if (!Puzzle->CanStartLap()) { return !Elapsed(5.) || Fail(TEXT("CAPRICIOUS_THREAT_DID_NOT_CLEAR")); }
            SetStep(ECapriciousDoorStep::Solve);
            return true;
        case ECapriciousDoorStep::ResetLap:
            if (Puzzle->CanStartLap())
            {
                const FVector Misstep = bReverseLap ? Print(0) : Print(RetryStartPrint, 1.65);
                if (Near(Misstep, 19.0)) { return Fail(TEXT("CAPRICIOUS_PHYSICAL_MISSTEP_DID_NOT_FAIL")); }
                return Move(Misstep);
            }
            CapriciousResetGameSeconds = World.GetTimeSeconds();
            SetStep(ECapriciousDoorStep::LapBlackout);
            return true;
        case ECapriciousDoorStep::LapBlackout:
        {
            const double ResetAge = World.GetTimeSeconds() - CapriciousResetGameSeconds;
            const bool bReady = Puzzle->CanStartLap();
            if (Puzzle->GetLapProgress() != 0 || Puzzle->IsSolved() || Campaign.GetGeneration() != CapriciousGeneration
                || (bReady && ResetAge + World.GetDeltaSeconds() < 3.99))
            {
                return Fail(TEXT("CAPRICIOUS_BLACKOUT_ACCEPTED_INPUT_OR_ENDED_EARLY"));
            }
            if (!bCapriciousResetCaptured && ResetAge >= .20)
            {
                bCapriciousResetCaptured = true;
                if (ResetAge >= .75) { return Fail(TEXT("CAPRICIOUS_RESET_CAPTURE_WINDOW")); }
                return CaptureLapPose(TEXT("04-lap-reset"));
            }
            if (ResetAge < 1.0) { return true; }
            if (!bCapriciousVisitedHiddenPrint)
            {
                if (ResetAge >= 3.35) { return Fail(TEXT("CAPRICIOUS_HIDDEN_PRINT_NOT_REACHED")); }
                if (!Near(Print(RetryStartPrint), 27.0)) { return Move(Print(RetryStartPrint)); }
                bCapriciousVisitedHiddenPrint = true;
                return CaptureLapPose(TEXT("04-hidden"));
            }
            const FVector Outside = Print(RetryStartPrint, 1.65);
            if (!Near(Outside))
            {
                if (ResetAge >= 3.95) { return Fail(TEXT("CAPRICIOUS_DID_NOT_LEAVE_HIDDEN_PRINT")); }
                return Move(Outside);
            }
            if (!bReady) { return ResetAge < 4.6 || Fail(TEXT("CAPRICIOUS_LAP_DID_NOT_BECOME_READY")); }
            if (!CaptureLapPose(TEXT("04-ready"))) { return false; }
            Log(FString::Printf(TEXT("STEP50 LAP_BLACKOUT wrong_first=%d reverse=%d direction=%d hidden_contact_ignored=1 reset_seconds=%.2f"),
                bWrongFirstNeighbor, bReverseLap, LapDirection, ResetAge));
            SetStep(ECapriciousDoorStep::Solve);
            return true;
        }
        case ECapriciousDoorStep::Solve:
            if (!Elapsed(0.35)) { return true; }
            if (!Puzzle->IsSolved())
            {
                if (bStatue)
                {
                    if (CapriciousPrint > PrintCount) { return Fail(TEXT("CAPRICIOUS_LAP_FAILED_TO_SOLVE")); }
                    if (!Puzzle->CanStartLap()) { return Fail(TEXT("CAPRICIOUS_ASSIGNED_LAP_INTERRUPTED")); }
                    const FVector Target = Print(RetryStartPrint + CapriciousPrint * LapDirection);
                    if (!Near(Target, 19.0)) { return Move(Target); }
                    if (CapriciousPrint == PrintCount || Puzzle->GetLapProgress() != CapriciousPrint + 1)
                    {
                        return Fail(FString::Printf(TEXT("CAPRICIOUS_ASSIGNED_PRINT_NOT_COUNTED actual=%d"),
                            Puzzle->GetLapProgress()));
                    }
                    ++CapriciousPrint;
                    return true;
                }
                return Press(Controller, EKeys::E) || Fail(TEXT("CAPRICIOUS_VASE_E_FAILED"));
            }
            if (Campaign.GetGeneration() != CapriciousGeneration || bOpened || !bUnlocked)
            {
                return Fail(TEXT("CAPRICIOUS_SOLVE_COMMITTED_CHECKPOINT_OR_DELIVERED_REWARD"));
            }
            PuzzleMaterials = Loot.GetBagState().MaterialCounts;
            PuzzleMaterials.FindOrAdd(Row->Awards[0].MaterialId) += Row->Awards[0].Count;
            SetStep(bClaimBeforeCrossing ? ECapriciousDoorStep::Claim : ECapriciousDoorStep::CrossSolved);
            Log(TEXT("STEP50 SOLVED chest_closed=1 checkpoint_unchanged=1"));
            return true;
        case ECapriciousDoorStep::CrossSolved:
        case ECapriciousDoorStep::CrossClaimed:
        {
            const bool bClaimed = CapriciousStep == ECapriciousDoorStep::CrossClaimed;
            if (bOpened != bClaimed) { return Fail(TEXT("CAPRICIOUS_CROSSING_CHEST_STATE")); }
            if (Elapsed(0.55) && !bCapriciousCrossCapture)
            {
                CaptureKey(TEXT("05-solved"));
                bCapriciousCrossCapture = true;
            }
            if (!Elapsed(0.60)) { return true; }
            if (Campaign.GetGeneration() == CapriciousGeneration || bInPuzzleRoom || !PhysicalRoom)
            {
                const FVector Inside = Threshold - Outward * 160.0;
                if (!bCapriciousGateApproach)
                {
                    if (!Near(Inside, 40.0)) { return Move(Inside); }
                    bCapriciousGateApproach = true;
                }
                return Move(Threshold + Outward * 430.0);
            }
            if (Saved->Marker.RoomId != PhysicalRoom->RoomId || !Row->bRequestRead || !VerifySavedState(true, bClaimed)
                || !SavePuzzleBanks(bClaimed ? TEXT("Claimed") : TEXT("Solved"), *Saved, *Row, Campaign.GetGeneration()))
            {
                return Fail(TEXT("CAPRICIOUS_CROSSING_CHECKPOINT_MISMATCH"));
            }
            if (bClaimed) { return Finish(); }
            Log(TEXT("STEP50 WALKED_OUTBOUND_GATE chest_closed=1"));
            SetStep(ECapriciousDoorStep::Claim);
            return true;
        }
        case ECapriciousDoorStep::Claim:
            if (!bInPuzzleRoom)
            {
                CapriciousGeneration = Campaign.GetGeneration();
                return Move(Threshold - Outward * 160.0);
            }
            if (!Elapsed(0.6)) { return true; }
            if (bClaimBeforeCrossing && !bCapriciousCrossCapture)
            {
                CaptureKey(TEXT("05-solved"));
                bCapriciousCrossCapture = true;
            }
            if (!Puzzle->RewardCache->IsPawnInReach(Hero)) { return Move(Cache); }
            if (bOpened) { return Fail(TEXT("CAPRICIOUS_CACHE_ALREADY_OPEN")); }
            CaptureKey(TEXT("06-closed-reward"));
            CapriciousGeneration = Campaign.GetGeneration();
            if (!Press(Controller, EKeys::E)) { return Fail(TEXT("CAPRICIOUS_CLAIM_E_FAILED")); }
            SetStep(ECapriciousDoorStep::RepeatClaim);
            return true;
        case ECapriciousDoorStep::RepeatClaim:
            if (!Elapsed(0.5)) { return true; }
            if (!bOpened || !PuzzleMaterials.OrderIndependentCompareEqual(Loot.GetBagState().MaterialCounts)
                || Campaign.GetGeneration() != CapriciousGeneration)
            {
                return Fail(TEXT("CAPRICIOUS_CLAIM_REWARD_OR_CHECKPOINT_MISMATCH"));
            }
            if (!bCapriciousRepeatSent)
            {
                CaptureKey(TEXT("07-claimed"));
                if (!Press(Controller, EKeys::E)) { return Fail(TEXT("CAPRICIOUS_REPEAT_CLAIM_E_FAILED")); }
                bCapriciousRepeatSent = true;
                SetStep(ECapriciousDoorStep::RepeatClaim);
                return true;
            }
            if (!bClaimBeforeCrossing) { return Finish(); }
            SetStep(ECapriciousDoorStep::CrossClaimed);
            return true;
        }
        return Fail(TEXT("UNEXPECTED_CAPRICIOUS_STEP"));
    }

    bool TickHunt(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero, AGirlSaviorCombatHUD& HUD,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        UGirlSaviorCampaignSaveSubsystem& Campaign, UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        UWorld& World = *Hero.GetWorld();
        if (IsCapriciousCase())
        {
            return TickCapriciousDoor(Controller, Hero, Encounter, Route, Campaign, Session);
        }
        if (IsRunawayKeyCase())
        {
            return TickRunawayKey(Controller, Hero, Encounter, Route, Campaign, Session);
        }
        const TActorIterator<AGirlSaviorCombatDoor> FirstDoor(&World);
        auto* Gate = Route.GeneratedObjectiveGate ? Route.GeneratedObjectiveGate.Get() : (FirstDoor ? *FirstDoor : nullptr);
        AGirlSaviorEnemyCharacter* Target = Route.MarkedHuntTarget.Get();
        const auto* Run = Encounter.GetExpeditionUpgradeRun();
        const auto& Loot = Encounter.GetExpeditionLoot();
        const auto& Materials = Loot.GetBagState().MaterialCounts;
        const auto State = Encounter.GetRunState();
        auto* Supply = FindCache(Route, SupplyCache);
        auto* Final = FindCache(Route, FinalCache);
        if (!Gate || !Supply || !Final || !Route.EarlyExtraction || !Route.FinalExtraction)
        {
            return Fail(TEXT("AUTHORED_HUNT_CONTENT_MISSING"));
        }
        if (Step == EHuntPackageStep::Arrival)
        {
            if (IsCheckpointRead())
            {
                return VerifyColdHunt(Controller, Encounter, Route, Session, *Gate, Target, Materials.FindRef(Core));
            }
            return Arrive(Controller, Hero, HUD, Encounter, Route, Session, *Gate, Target);
        }
        if (Case == TEXT("Uncredited") && Step == EHuntPackageStep::Defeat && State == EGirlSaviorRunState::Recovery)
        {
            return FinishHuntProbe(Case, !Route.IsObjectiveComplete() && !Gate->IsOpen() && !Campaign.GetPendingExpeditionResult()
                && Materials.FindRef(Core) == 0 && !Run && !HUD.GetExpeditionUpgradeChoiceWidget(),
                TEXT("UNCREDITED_RECOVERY closed_gate no_receipt"));
        }
        if (Step == EHuntPackageStep::Defeat)
        {
            return TickDefeat(Controller, HUD, Encounter, Route);
        }
        if (Step == EHuntPackageStep::CampReceipt && State == EGirlSaviorRunState::Succeeded)
        {
            return true;
        }
        if (State == EGirlSaviorRunState::ExtractionSavePending)
        {
            return true;
        }
        if (State != EGirlSaviorRunState::Active || !Run)
        {
            return Fail(FString::Printf(TEXT("UNEXPECTED_RUN_STATE state=%d"), static_cast<int32>(State)));
        }
        switch (Step)
        {
        case EHuntPackageStep::ReadRequest:
        case EHuntPackageStep::ApproachVase:
        case EHuntPackageStep::UseVase:
        case EHuntPackageStep::CheckPuzzleGate:
        case EHuntPackageStep::ClaimPuzzleCache:
        case EHuntPackageStep::RepeatPuzzleCache:
        case EHuntPackageStep::CrossPuzzleGate:
        {
            auto* Puzzle = Route.FixedPuzzle.Get();
            auto* Door = Route.GeneratedPuzzleGate.Get();
            if (!Puzzle || !Door || Gate->IsOpen() || Route.IsObjectiveComplete())
            {
                return Fail(TEXT("HUNT_PUZZLE_GATE_IDENTITY"));
            }
            if (!Elapsed(0.35)) { return true; }
            if (Step == EHuntPackageStep::ReadRequest)
            {
                const auto* Retreat = UNavigationSystemV1::FindPathToLocationSynchronously(&World,
                    Hero.GetActorLocation(), Route.EarlyExtraction->InteractionVolume->GetComponentLocation(), &Hero);
                if (Door->IsOpen() || !Retreat || !Retreat->IsValid() || Retreat->IsPartial())
                {
                    return Fail(TEXT("HUNT_PUZZLE_RETREAT"));
                }
                Log(TEXT("HUNT_PUZZLE closed retreat_path=complete objective_gate=closed"));
                return StepWithKey(Controller, EKeys::E, EHuntPackageStep::ApproachVase);
            }
            if (Step == EHuntPackageStep::ApproachVase)
            {
                if (!Puzzle->VasePoint || !Puzzle->VasePoint->InteractionVolume)
                {
                    return Fail(TEXT("LEGACY_VASE_PROBE_REQUIRES_VASE_REQUEST"));
                }
                StagePawn(Hero, Puzzle->VasePoint->InteractionVolume->GetComponentLocation());
                Advance(EHuntPackageStep::UseVase);
                return true;
            }
            if (Step == EHuntPackageStep::UseVase)
            {
                return StepWithKey(Controller, EKeys::E, EHuntPackageStep::CheckPuzzleGate);
            }
            if (!Puzzle->IsSolved() || !Door->IsOpen()) { return Fail(TEXT("HUNT_PUZZLE_NOT_OPEN")); }
            const FName RewardId = Puzzle->RewardCache->CacheId;
            if (Step == EHuntPackageStep::CheckPuzzleGate)
            {
                if (!Loot.IsPuzzleCacheUnlocked(RewardId) || Loot.IsCacheOpened(RewardId))
                {
                    return Fail(TEXT("HUNT_PUZZLE_CACHE_STATE"));
                }
                Log(TEXT("HUNT_PUZZLE solved objective_gate=closed reward_available=1"));
                if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorClaimPuzzle")))
                {
                    StagePawn(Hero, Puzzle->RewardCache->InteractionVolume->GetComponentLocation());
                    Advance(EHuntPackageStep::ClaimPuzzleCache);
                    return true;
                }
            }
            if (Step == EHuntPackageStep::ClaimPuzzleCache)
            {
                return StepWithKey(Controller, EKeys::E, EHuntPackageStep::RepeatPuzzleCache);
            }
            if (Step == EHuntPackageStep::RepeatPuzzleCache)
            {
                if (!Loot.IsCacheOpened(RewardId) || Materials.IsEmpty()) { return Fail(TEXT("HUNT_PUZZLE_MISSING_REWARD")); }
                PuzzleMaterials = Materials;
                if (!Press(Controller, EKeys::E)) { return Fail(TEXT("HUNT_PUZZLE_REPEAT_INPUT")); }
                Advance(EHuntPackageStep::CrossPuzzleGate);
                return true;
            }
            if (!Materials.OrderIndependentCompareEqual(PuzzleMaterials)) { return Fail(TEXT("HUNT_PUZZLE_REPEATED_REWARD")); }
            const FVector Threshold = Door->Bounds->GetComponentLocation();
            if (Step != EHuntPackageStep::CrossPuzzleGate || !bAtPuzzleThreshold)
            {
                StagePawn(Hero, Threshold - FVector(250, 0, 0));
                bAtPuzzleThreshold = true;
                Advance(EHuntPackageStep::CrossPuzzleGate);
                return true;
            }
            const auto* CampaignState = Campaign.GetCommittedCampaignState();
            const auto* Saved = CampaignState ? CampaignState->GetActiveExpeditionCheckpoint() : nullptr;
            if (Saved && Saved->RunId == Encounter.GetCampRunId() && Saved->Route.Puzzle.bSolved
                && Saved->Loot.Caches.Contains(RewardId) && Saved->Loot.Caches.FindChecked(RewardId).bOpened == Loot.IsCacheOpened(RewardId))
            {
                Log(FString::Printf(TEXT("HUNT_PUZZLE saved solved=1 claimed=%d repeat_grant=0"), Loot.IsCacheOpened(RewardId)));
                return WriteHuntCheckpoint(Campaign, Encounter.GetCampRunId(), false);
            }
            return Walk(Controller, Hero, Threshold + FVector(650, 0, 0)) || Fail(TEXT("HUNT_PUZZLE_CROSS_INPUT"));
        }
        case EHuntPackageStep::BlockedFinalExit:
            if (!Elapsed(0.35))
            {
                return true;
            }
            if (Route.HasPendingExtractionRequest() || Campaign.GetPendingExpeditionResult() || Gate->IsOpen()
                || Route.IsObjectiveComplete() || Loot.IsCacheOpened(FinalCache) || Materials.FindRef(Pin) != 0
                || !Route.FinalExtraction->IsPawnInReach(Hero) || !Route.GetInteractionView(Hero).Prompt.IsEmpty())
            {
                return Fail(TEXT("LOCKED_FINAL_INTERACTION_ACCEPTED"));
            }
            StagePawn(Hero, Gate->Bounds->GetComponentLocation() - FVector(0, 240, 0));
            Log(TEXT("BLOCKED_FINAL_E fixture reposition at closed gate"));
            Advance(EHuntPackageStep::ClosedGate);
            return true;
        case EHuntPackageStep::ClosedGate:
        {
            const FVector GateCenter = Gate->Bounds->GetComponentLocation();
            if (!Elapsed(1.05))
            {
                return Walk(Controller, Hero, GateCenter + FVector(0, 550, 0)) || Fail(TEXT("GATE_MOVEMENT_ACTION_MISSING"));
            }
            const double Gap = GateCenter.Y - Hero.GetActorLocation().Y;
            if (Gate->IsOpen() || Gap < 15.0 || Gap > 105.0)
            {
                return Fail(FString::Printf(TEXT("GATE_DID_NOT_PHYSICALLY_BLOCK_HERO gap_cm=%.1f"), Gap));
            }
            Log(FString::Printf(TEXT("CLOSED_GATE_STOP gap_cm=%.1f"), Gap));
            Advance(EHuntPackageStep::RetreatWalk);
            return true;
        }
        case EHuntPackageStep::RetreatWalk:
        {
            if (RetreatWaypoints.IsEmpty())
            {
                const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&World,
                    Hero.GetActorLocation(), Route.EarlyExtraction->InteractionVolume->GetComponentLocation(), &Hero);
                if (!Path || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num() < 2)
                {
                    return Fail(TEXT("NO_PHYSICAL_ROUTE_BACK_TO_REFUGE"));
                }
                RetreatWaypoints = Path->PathPoints;
                RetreatWaypoint = 1;
            }
            const FVector& Waypoint = RetreatWaypoints[RetreatWaypoint];
            if (FVector::Dist2D(Waypoint, Hero.GetActorLocation()) > 34.0)
            {
                return Walk(Controller, Hero, Waypoint) || Fail(TEXT("RETREAT_MOVEMENT_ACTION_MISSING"));
            }
            if (++RetreatWaypoint == RetreatWaypoints.Num())
            {
                Advance(EHuntPackageStep::SupplyWalk);
            }
            return true;
        }
        case EHuntPackageStep::SupplyWalk:
            if (!MoveToPoint(Controller, Hero, *Supply))
            {
                return true;
            }
            if (!IsValid(Target) || !Target->GetDamageReceiver()->IsAlive() || Gate->IsOpen())
            {
                return Fail(TEXT("RETREAT_TARGET_OR_GATE_CHANGED"));
            }
            Log(TEXT("REFUGE_REACHED movement_only marked_target_alive=1"));
            return StepWithKey(Controller, EKeys::E, EHuntPackageStep::SupplyOpened);
        case EHuntPackageStep::SupplyOpened:
            if (!Elapsed(0.35))
            {
                return true;
            }
            if (!Loot.IsCacheOpened(SupplyCache) || Materials.FindRef(Shard) != 2 || Materials.FindRef(Core) != 0
                || Run->HasCheckedEliteReward(HuntTarget) || Run->GetPendingOffer() || World.IsPaused())
            {
                return Fail(TEXT("SUPPLY_CACHE_OR_INCOMPLETE_HUNT_MISMATCH"));
            }
            Log(TEXT("SUPPLY_E shards=2"));
            Advance(EHuntPackageStep::RetreatExit);
            return true;
        case EHuntPackageStep::RetreatExit:
            return !MoveToPoint(Controller, Hero, *Route.EarlyExtraction)
                || StepWithKey(Controller, EKeys::E, EHuntPackageStep::CampReceipt);
        case EHuntPackageStep::Kill:
            return SetupKill(Controller, Hero, Encounter, Route, Target);
        case EHuntPackageStep::Fire:
            return TickWeaponKill(Controller, Hero, HUD, Encounter, Route, Target);
        case EHuntPackageStep::Choice:
            return TickChoice(Controller, HUD, Encounter, Route);
        case EHuntPackageStep::Confirmed:
            return VerifyConfirmation(Controller, HUD, Encounter);
        case EHuntPackageStep::Inspector:
        {
            auto* Widget = HUD.GetExpeditionActiveUpgradesWidget();
            if (!Widget)
            {
                return true;
            }
            if (!World.IsPaused() || !IsAuthoredWidget(*Widget, HUD, TEXT("ActiveUpgradesClass"))
                || Widget->GetDisplayedCardCount() != 1 || Widget->GetSelectedCardId() != Fortress
                || !SendSlateKey(EKeys::U))
            {
                return Fail(TEXT("AUTHORED_INSPECTOR_MISMATCH"));
            }
            Log(FString::Printf(TEXT("INSPECTOR mapped_U=1 slate_U=1 class=%s card=Fortress"), *Widget->GetClass()->GetName()));
            Advance(EHuntPackageStep::InspectorClosed);
            return true;
        }
        case EHuntPackageStep::InspectorClosed:
            if (World.IsPaused() || HUD.GetExpeditionActiveUpgradesWidget())
            {
                return true;
            }
            StagePawn(Hero, Route.EarlyExtraction->InteractionVolume->GetComponentLocation());
            Log(TEXT("FIXTURE positioned hero at saved early exit for fault and retry"));
            Advance(EHuntPackageStep::Extract);
            return true;
        case EHuntPackageStep::OpenGate:
            if (Case == TEXT("WriteAfter"))
            {
                return WriteHuntCheckpoint(Campaign, Encounter.GetCampRunId(), true);
            }
            if (Hero.GetActorLocation().Y < Gate->Bounds->GetComponentLocation().Y + 245.0)
            {
                return Walk(Controller, Hero, Gate->Bounds->GetComponentLocation() + FVector(0, 370, 0))
                    || Fail(TEXT("OPEN_GATE_MOVEMENT_ACTION_MISSING"));
            }
            StagePawn(Hero, Final->InteractionVolume->GetComponentLocation());
            Log(TEXT("OPEN_GATE_CROSSED via mapped movement, fixture positioned at final cache"));
            Advance(EHuntPackageStep::OpenFinalCache);
            return true;
        case EHuntPackageStep::OpenFinalCache:
            return !Elapsed(0.20) || StepWithKey(Controller, EKeys::E, EHuntPackageStep::FinalCacheOpened);
        case EHuntPackageStep::FinalCacheOpened:
            if (!Elapsed(0.35))
            {
                return true;
            }
            if (!Loot.IsCacheOpened(FinalCache) || Materials.FindRef(Pin) != 1)
            {
                return Fail(TEXT("FINAL_CACHE_E_DID_NOT_AWARD_PIN"));
            }
            return StepWithKey(Controller, EKeys::E, EHuntPackageStep::FinalCacheRepeated);
        case EHuntPackageStep::FinalCacheRepeated:
            if (!Elapsed(0.35))
            {
                return true;
            }
            if (Materials.FindRef(Pin) != 1 || Materials.FindRef(Core) != 4 || !Gate->IsOpen() || !Route.IsObjectiveComplete())
            {
                return Fail(TEXT("REPEATED_CACHE_INTERACTION_CHANGED_REWARD"));
            }
            Log(TEXT("FINAL_CACHE_E twice pins=1 cores=4"));
            if (IsDefeat())
            {
                return DefeatHero(Hero);
            }
            StagePawn(Hero, Route.FinalExtraction->InteractionVolume->GetComponentLocation());
            Log(TEXT("FIXTURE positioned hero at saved final exit"));
            Advance(EHuntPackageStep::Extract);
            return true;
        case EHuntPackageStep::Extract:
            return TryExtract(Controller, Hero, Route, Campaign);
        case EHuntPackageStep::RetryExtract:
            return RetryExtract(Controller, Hero, HUD, Encounter, Route, Campaign, *Gate);
        case EHuntPackageStep::CampReceipt:
            return true;
        default:
            return Fail(TEXT("UNEXPECTED_HUNT_STEP"));
        }
    }

    bool Arrive(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero, const AGirlSaviorCombatHUD& HUD,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route, const UGirlSaviorExpeditionSessionSubsystem& Session,
        const AGirlSaviorCombatDoor& Gate, const AGirlSaviorEnemyCharacter* Target)
    {
        UWorld& World = *Hero.GetWorld();
        Controller.SetAllowBackgroundViewportInputForTest(true);
        if (Encounter.GetRunState() == EGirlSaviorRunState::Waiting)
        {
            const auto* Start = Encounter.Rooms.IsEmpty() ? nullptr : Encounter.Rooms[0].Get();
            return (Start && Walk(Controller, Hero, Start->GetActorLocation()))
                || Fail(TEXT("ENTRY_MOVEMENT_ACTION_MISSING"));
        }
        const auto RunId = Encounter.GetCampRunId();
        const auto* Run = Encounter.GetExpeditionUpgradeRun();
        const auto& Loot = Encounter.GetExpeditionLoot();
        const auto* Arena = Encounter.Rooms.FindByPredicate([Target](const AGirlSaviorCombatRoom* Room)
        {
            return IsValid(Target) && IsValid(Room) && Room->ContainsPoint(Target->GetActorLocation());
        });
        const auto* Room = Arena ? Arena->Get() : nullptr;
        const auto* Vitals = Target ? Target->GetDamageReceiver() : nullptr;
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active || !RunId.IsValid()
            || Session.GetActiveRunId(World) != RunId || !Controller.CanUseGameplayInput()
            || Route.MissionId != HuntMission || Route.GetHuntTargetInstanceId() != HuntTarget
            || !IsValid(Target) || !Route.IsMarkedHuntTarget(*Target) || !Target->ActorHasTag(HuntTarget)
            || !Target->Definition || Target->Definition->Role != EGirlSaviorEnemyRole::Stonebreaker
            || !Room || !Room->ContainsPoint(Target->GetActorLocation()) || !Vitals || !Vitals->IsAlive()
            || !FMath::IsNearlyEqual(Vitals->GetHealth(), Vitals->GetMaxHealth(), 0.001)
            || !Route.HasValidHuntActors() || Route.IsObjectiveComplete() || Gate.IsOpen() || Route.Campfire
            || !Run || Run->GetPendingOffer() || Run->HasQueuedRewards() || Run->HasCheckedEliteReward(HuntTarget)
            || !Run->GetAcquiredCardIds().IsEmpty() || !Loot.GetBagState().MaterialCounts.IsEmpty()
            || Loot.IsCacheOpened(SupplyCache) || Loot.IsCacheOpened(FinalCache) || World.IsPaused()
            || !HUD.GetVitalsWidget() || HUD.GetVitalsWidget()->GetDisplayedUpgradeIconCount() != 0
            || HUD.GetExpeditionUpgradeChoiceWidget() || HUD.GetExpeditionActiveUpgradesWidget()
            || !Route.GetInteractionView(Hero).Objective.ToString().Contains(Route.GetHuntTargetDisplayName().ToString()))
        {
            return Fail(TEXT("FRESH_AUTHORED_HUNT_MISMATCH"));
        }
        const auto* ChoiceClass = GetAuthoredWidgetClass(HUD, TEXT("UpgradeChoiceClass"));
        const auto* InspectorClass = GetAuthoredWidgetClass(HUD, TEXT("ActiveUpgradesClass"));
        if (!ChoiceClass || ChoiceClass->HasAnyClassFlags(CLASS_Native)
            || !InspectorClass || InspectorClass->HasAnyClassFlags(CLASS_Native))
        {
            return Fail(TEXT("SAVED_HUD_WIDGET_BINDINGS_MISSING"));
        }
        const auto Build = Encounter.CaptureExpeditionUpgradeBuild();
        const auto& SecondSlot = Build.ConfirmedSupportSlots[1];
        if (!Build.ConfirmedSupportSlots[0].HeroineId.IsNone()
            || (IsHit() ? SecondSlot.HeroineId != Liora || SecondSlot.ActiveAbilityEffectKey != ChainLightning
                || SecondSlot.ResolvedDamage <= 0.0 || !Encounter.GetSupportRun()
                : !SecondSlot.HeroineId.IsNone() || Encounter.GetSupportRun() != nullptr))
        {
            return Fail(TEXT("LIVE_SUPPORT_ASSIGNMENT_MISMATCH"));
        }
        Log(FString::Printf(TEXT("ARRIVAL map=%s run=%s target=%s targetId=%s room=%s hp=%.1f first_input=IA_Move hud=%s choice=%s inspector=%s"),
            *World.GetPackage()->GetName(), *RunId.ToString(), *Target->GetPathName(), *HuntTarget.ToString(), *Room->RoomId.ToString(),
            Vitals->GetHealth(), *HUD.GetClass()->GetPathName(), *ChoiceClass->GetName(), *InspectorClass->GetName()));
        if (bRepeat)
        {
            return FinishHuntProbe(Case, RunId != FirstRunId, TEXT("FRESH_RELAUNCH target_alive gate_closed empty_bag_and_cards"));
        }
        FirstRunId = RunId;
        if (Case == TEXT("WriteBefore") && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorSolveHuntPuzzle")))
        {
            if (!Route.FixedPuzzle || !Route.GeneratedPuzzleGate) { return Fail(TEXT("MISSING_HUNT_BLOCKER")); }
            StagePawn(Hero, Route.FixedPuzzle->RequestPoint->InteractionVolume->GetComponentLocation());
            Advance(EHuntPackageStep::ReadRequest);
            return true;
        }
        if (Case == TEXT("WriteBefore"))
        {
            const auto* Campaign = World.GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
            return Campaign ? WriteHuntCheckpoint(*Campaign, RunId, false) : Fail(TEXT("CAMPAIGN_SAVE_UNAVAILABLE"));
        }
        if (((IsHit() || IsFrameOrder()) && RunId != HitRunId)
            || ((Case == TEXT("Miss") || Case == TEXT("DefeatAfter")) && RunId != MissRunId))
        {
            return Fail(TEXT("DETERMINISTIC_HUNT_RUN_ID_NOT_CLAIMED"));
        }
        if (IsRetreat())
        {
            StagePawn(Hero, Route.FinalExtraction->InteractionVolume->GetComponentLocation());
            Log(TEXT("FIXTURE positioned hero at unreachable final exit to test locked E directly"));
            return StepWithKey(Controller, EKeys::E, EHuntPackageStep::BlockedFinalExit);
        }
        Hero.GetCharacterMovement()->StopMovementImmediately();
        StagePawn(Hero, Target->GetActorLocation() - FVector(0, 1000, 0));
        Log(TEXT("FIXTURE positioned hero at arena entry"));
        Advance(EHuntPackageStep::Kill);
        return true;
    }

    bool WriteHuntCheckpoint(const UGirlSaviorCampaignSaveSubsystem& Campaign, FGuid RunId, bool bCompleted) const
    {
        const auto* CampaignState = Campaign.GetCommittedCampaignState();
        const auto* Checkpoint = CampaignState ? CampaignState->GetActiveExpeditionCheckpoint() : nullptr;
        if (Checkpoint && Checkpoint->RunId == RunId && Checkpoint->Objective.bCompleted == bCompleted
            && Checkpoint->IsStructurallyValid() && Checkpoint->DestinationMap.GetLongPackageName() == GeneratedHuntPackage)
        {
            return FinishHuntProbe(Case, true, FString::Printf(TEXT("SAVED_HUNT_CHECKPOINT run=%s shape=%s complete=%d"),
                *RunId.ToString(), *Checkpoint->Route.Assembly.ShapeId.ToString(), bCompleted));
        }
        return !Elapsed(8.0) || Fail(TEXT("GENERATED_HUNT_CHECKPOINT_DID_NOT_COMMIT"));
    }

    bool VerifyColdHunt(AGirlSaviorPlayerController& Controller, AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorExpeditionRoute& Route, const UGirlSaviorExpeditionSessionSubsystem& Session,
        const AGirlSaviorCombatDoor& Gate, const AGirlSaviorEnemyCharacter* Target, int32 Cores)
    {
        const UWorld& World = *Controller.GetWorld();
        if (Encounter.GetRunState() == EGirlSaviorRunState::Recovery)
        {
            return Fail(TEXT("COLD_HUNT_ENTERED_RECOVERY"));
        }
        if (!Session.IsExpeditionActive(World, Encounter.GetCampRunId()))
        {
            return !Elapsed(20.0) || Fail(TEXT("COLD_HUNT_DID_NOT_FINISH_NAVIGATION_ADMISSION"));
        }
        const auto* Checkpoint = Session.GetVerifiedCheckpoint(World);
        const bool bCompleted = Case == TEXT("ReadAfter");
        if (ReleasedWorldTime.IsSet())
        {
            if (World.GetTimeSeconds() <= ReleasedWorldTime.GetValue())
            {
                return !Elapsed(4.0) || Fail(TEXT("COLD_HUNT_WORLD_DID_NOT_RESUME"));
            }
            return FinishHuntProbe(Case, !World.IsPaused() && Controller.GetGameplayInputAvailable(),
                FString::Printf(TEXT("RESTORED_HUNT_CHECKPOINT run=%s shape=%s complete=%d cores=%d"),
                    *ReadCheckpoint->RunId.ToString(), *ReadCheckpoint->Route.Assembly.ShapeId.ToString(), bCompleted, Cores));
        }
        const auto* Vitals = IsValid(Target) ? Target->GetDamageReceiver() : nullptr;
        const auto* SavedTarget = Checkpoint ? Checkpoint->Combat.Enemies.FindByPredicate([](const auto& Enemy)
            { return Enemy.Role == EGirlSaviorEnemyRole::Stonebreaker && !Enemy.AuthoredSourceId.IsNone(); }) : nullptr;
        if (!ReadCheckpoint.IsSet() || !Checkpoint || !Checkpoint->MatchesIntent(ReadCheckpoint.GetValue())
            || Encounter.GetCampRunId() != Checkpoint->RunId || !World.IsPaused()
            || Route.IsObjectiveComplete() != bCompleted || Gate.IsOpen() != bCompleted || Cores != (bCompleted ? 4 : 0)
            || (bCompleted ? SavedTarget != nullptr || (Vitals && Vitals->IsAlive())
                : !SavedTarget || !Vitals || !Vitals->IsAlive() || !FMath::IsNearlyEqual(Vitals->GetHealth(), SavedTarget->Health)))
        {
            return Fail(TEXT("RESTORED_HUNT_LAYOUT_TARGET_GATE_OR_AWARDS_MISMATCH"));
        }
        if (!Checkpoint->Route.Puzzle.PuzzleId.IsNone())
        {
            const auto& Puzzle = Checkpoint->Route.Puzzle;
            const auto* Cache = Checkpoint->Loot.Caches.Find(Puzzle.CacheId);
            if (!Route.FixedPuzzle || !Route.GeneratedPuzzleGate || !Cache
                || Route.GeneratedPuzzleGate->IsOpen() != Puzzle.bSolved || Route.FixedPuzzle->IsSolved() != Puzzle.bSolved
                || Encounter.GetExpeditionLoot().IsCacheOpened(Puzzle.CacheId) != Cache->bOpened)
            {
                return Fail(TEXT("HUNT_PUZZLE_RESTORE_MISMATCH"));
            }
            Log(FString::Printf(TEXT("HUNT_PUZZLE restored solved=%d claimed=%d"), Puzzle.bSolved, Cache->bOpened));
        }
        Controller.SetAllowBackgroundViewportInputForTest(true);
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        ReleasedWorldTime = World.GetTimeSeconds();
        StepStarted = FPlatformTime::Seconds();
        Encounter.ContinueCheckpointPause();
        return true;
    }

    static AGirlSaviorLootCache* FindCache(const AGirlSaviorExpeditionRoute& Route, FName CacheId)
    {
        for (const auto& Entry : Route.LootCaches)
        {
            auto* Cache = Entry.Get();
            if (IsValid(Cache) && Cache->CacheId == CacheId)
            {
                return Cache;
            }
        }
        return nullptr;
    }

    bool MoveToPoint(AGirlSaviorPlayerController& Controller, const AGirlSaviorCharacter& Hero,
        const AGirlSaviorExpeditionInteractionPoint& Point) const
    {
        const auto Destination = Point.InteractionVolume->GetComponentLocation();
        if (FVector::Dist2D(Destination, Hero.GetActorLocation()) < 36.0 && Point.IsPawnInReach(Hero))
        {
            return true;
        }
        Walk(Controller, Hero, Destination);
        return false;
    }

    bool SetupKill(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero, AGirlSaviorCombatEncounter& Encounter,
        AGirlSaviorExpeditionRoute& Route, AGirlSaviorEnemyCharacter* Target)
    {
        if (!Elapsed(0.20))
        {
            return true;
        }
        if (!IsValid(Target) || !Target->GetDamageReceiver()->IsAlive())
        {
            return Fail(TEXT("TARGET_DIED_BEFORE_TEST_STIMULUS"));
        }
        auto& Receiver = *Target->GetDamageReceiver();
        if (Case == TEXT("DefeatBefore"))
        {
            return DefeatHero(Hero);
        }
        if (Case == TEXT("Uncredited"))
        {
            const auto Result = ApplyFixtureDamage(Receiver, EGirlSaviorFaction::Neutral, 5000.0f, TEXT("Hunt.Test.Uncredited"));
            Encounter.NotifyEnemyKilled(*Target, Result);
            Log(TEXT("FIXTURE neutral lethal hit, expected required-actor recovery"));
            Advance(EHuntPackageStep::Defeat);
            const auto* Run = Encounter.GetExpeditionUpgradeRun();
            return (Result.bKilled && !Route.IsObjectiveComplete() && Run && !Run->HasCheckedEliteReward(HuntTarget)
                && Encounter.GetExpeditionLoot().GetBagState().MaterialCounts.FindRef(Core) == 0)
                || Fail(TEXT("NEUTRAL_HIT_DID_NOT_KILL_OR_WAS_CREDITED"));
        }
        if (Case == TEXT("Miss"))
        {
            if (Route.GeneratedRoomLayout && !bStagedOrdinaryWave)
            {
                const auto* OrdinaryRoom = Encounter.Rooms.FindByPredicate([](const AGirlSaviorCombatRoom* Room)
                {
                    return IsValid(Room) && Room->bAllowsReinforcements;
                });
                if (!OrdinaryRoom)
                {
                    return Fail(TEXT("GENERATED_APPROACH_WAVE_MISSING"));
                }
                StagePawn(Hero, (*OrdinaryRoom)->GetActorLocation());
                bStagedOrdinaryWave = true;
                return true;
            }
            const auto LivingEnemies = Encounter.GetLivingEnemies();
            auto* const* OrdinaryEnemy = LivingEnemies.FindByPredicate([Target](const AGirlSaviorEnemyCharacter* Enemy)
            {
                return Enemy != Target && IsValid(Enemy) && Enemy->Definition->Role == EGirlSaviorEnemyRole::Pursuer;
            });
            if (!OrdinaryEnemy && bStagedOrdinaryWave)
            {
                return !Elapsed(14.0) || Fail(TEXT("GENERATED_APPROACH_WAVE_DID_NOT_START"));
            }
            const auto* Run = Encounter.GetExpeditionUpgradeRun();
            if (!OrdinaryEnemy || !ApplyFixtureDamage(*(*OrdinaryEnemy)->GetDamageReceiver(), EGirlSaviorFaction::Hero,
                5000.f, TEXT("Hunt.Test.OrdinaryKill")).bKilled || Route.IsObjectiveComplete()
                || !Run || Run->HasCheckedEliteReward(HuntTarget) || Run->HasQueuedRewards()
                || Encounter.GetExpeditionLoot().GetBagState().MaterialCounts.FindRef(Core) != 0)
            {
                return Fail(TEXT("ORDINARY_KILL_CHANGED_HUNT_OBJECTIVE_OR_REWARD"));
            }
            Log(TEXT("FIXTURE credited an ordinary Pursuer before the marked kill, no Hunt reward or roll"));
        }
        if (IsFrameOrder())
        {
            const auto Kill = [&]
            {
                const auto Result = ApplyFixtureDamage(Receiver, EGirlSaviorFaction::Hero, 5000.f, TEXT("Hunt.Test.EliteKill"));
                if (IsValid(Target))
                {
                    Encounter.NotifyEnemyKilled(*Target, Result);
                }
                return Result;
            };
            const bool bEliteFirst = Case == TEXT("EliteThenHero");
            if (bEliteFirst)
            {
                const auto EliteHit = Kill();
                if (!EliteHit.bKilled || !Route.IsObjectiveComplete())
                {
                    return Fail(TEXT("ELITE_FIRST_NOT_CREDITED"));
                }
                Log(TEXT("FIXTURE same_tick elite_then_hero"));
                return DefeatHero(Hero);
            }
            if (!DefeatHero(Hero))
            {
                return false;
            }
            const auto EliteHit = Kill();
            Log(FString::Printf(TEXT("FIXTURE same_tick hero_then_elite late_kill=%d objective=%d"),
                EliteHit.bKilled, Route.IsObjectiveComplete()));
            return !Route.IsObjectiveComplete() || Fail(TEXT("LATE_ELITE_HIT_CREDITED"));
        }
        const double Damage = (Receiver.GetHealth() + Receiver.GetBarrier() - 6.0)
            / FMath::Max(0.01, 1.0 - Receiver.GetMagicalResistance());
        if (Damage <= 0.0 || ApplyFixtureDamage(Receiver, EGirlSaviorFaction::Neutral, static_cast<float>(Damage),
            TEXT("Hunt.Test.Weaken")).bKilled || !FMath::IsNearlyEqual(Receiver.GetHealth(), 6.0, 0.02))
        {
            return Fail(TEXT("NEUTRAL_WEAKENING_DID_NOT_LEAVE_SIX_HP"));
        }
        ObservedEncounter = &Encounter;
        KillListener = Encounter.OnEnemyKillCredited.AddLambda([this](FName, EGirlSaviorEnemyRole Role,
            const FGirlSaviorDamageResult& Result)
        {
            if (Role == EGirlSaviorEnemyRole::Stonebreaker)
            {
                CreditedKill = Result;
            }
        });
        StagePawn(Hero, Target->GetActorLocation() - FVector(0, 330, 0));
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        Log(TEXT("FIXTURE neutral weakening to six HP and positioned hero near target"));
        Advance(IsHit() ? EHuntPackageStep::Choice : EHuntPackageStep::Fire);
        return true;
    }

    bool TickWeaponKill(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero, const AGirlSaviorCombatHUD& HUD,
        const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorEnemyCharacter* Target)
    {
        const auto* Run = Encounter.GetExpeditionUpgradeRun();
        if (CreditedKill.IsSet())
        {
            if (bFireHeld)
            {
                SendGameKey(Controller, EKeys::LeftMouseButton, IE_Released);
                bFireHeld = false;
            }
            const auto& Hit = CreditedKill.GetValue();
            if (Hit.Spec.Delivery != EGirlSaviorDamageDelivery::DirectProjectile || Hit.Spec.WeaponId.IsNone()
                || !Route.IsObjectiveComplete() || Encounter.GetExpeditionLoot().GetBagState().MaterialCounts.FindRef(Core) != 4
                || !Run->HasCheckedEliteReward(HuntTarget) || Run->GetPendingOffer() || Run->HasQueuedRewards()
                || !Run->GetAcquiredCardIds().IsEmpty() || HUD.GetExpeditionUpgradeChoiceWidget() || Hero.GetWorld()->IsPaused())
            {
                return Fail(TEXT("PROJECTILE_KILL_OR_DETERMINISTIC_MISS_MISMATCH"));
            }
            const TActorIterator<AGirlSaviorCombatDoor> FirstDoor(Hero.GetWorld());
            auto* Gate = Route.GeneratedObjectiveGate ? Route.GeneratedObjectiveGate.Get() : (FirstDoor ? *FirstDoor : nullptr);
            if (!Gate)
            {
                return Fail(TEXT("HUNT_GATE_MISSING_AFTER_PROJECTILE"));
            }
            StagePawn(Hero, Gate->Bounds->GetComponentLocation() - FVector(0, 260, 0));
            Log(FString::Printf(TEXT("MAPPED_LMB weapon=%s four_cores upgrade_miss=1 fixture positioned at open gate"),
                *Hit.Spec.WeaponId.ToString()));
            Advance(EHuntPackageStep::OpenGate);
            return true;
        }
        if (!Elapsed(0.20))
        {
            return true;
        }
        if (!IsValid(Target) || !Target->GetDamageReceiver()->IsAlive())
        {
            return Fail(TEXT("TARGET_DIED_WITHOUT_CREDITED_PROJECTILE"));
        }
        FVector AimPoint = Target->GetActorLocation();
        AimPoint.Z = Hero.GetActorLocation().Z;
        FVector2D Pixel;
        if (!Controller.ProjectWorldLocationToScreen(AimPoint, Pixel))
        {
            return Fail(TEXT("MARKED_TARGET_NOT_IN_VIEW_FOR_MAPPED_LMB"));
        }
        Controller.SetMouseLocation(FMath::RoundToInt(Pixel.X), FMath::RoundToInt(Pixel.Y));
        const double Now = FPlatformTime::Seconds();
        if (Now >= NextFireChange)
        {
            if (!SendGameKey(Controller, EKeys::LeftMouseButton, bFireHeld ? IE_Released : IE_Pressed))
            {
                return Fail(TEXT("MAPPED_LMB_FAILED"));
            }
            bFireHeld = !bFireHeld;
            NextFireChange = Now + (bFireHeld ? 0.21 : 0.12);
        }
        return true;
    }

    bool TickChoice(AGirlSaviorPlayerController& Controller, const AGirlSaviorCombatHUD& HUD,
        const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route)
    {
        auto* Widget = HUD.GetExpeditionUpgradeChoiceWidget();
        const auto* Run = Encounter.GetExpeditionUpgradeRun();
        const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
        auto& World = *Encounter.GetWorld();
        if (!CreditedKill || !Offer || !Widget)
        {
            return true;
        }
        const auto* SourceProperty = FindFProperty<FObjectPropertyBase>(Widget->GetClass(), TEXT("SourceHeading"));
        const auto* SourceHeading = SourceProperty
            ? Cast<UTextBlock>(SourceProperty->GetObjectPropertyValue_InContainer(Widget)) : nullptr;
        const auto& Hit = CreditedKill.GetValue();
        const int32 FortressIndex = Offer->CardIds.IndexOfByKey(Fortress);
        if (Hit.Spec.SourceId != ChainLightning || Hit.Spec.Delivery != EGirlSaviorDamageDelivery::SupportStrike
            || Hit.Spec.Physical != 0.0f || Hit.Spec.Magical <= 0.0f || !Route.IsObjectiveComplete()
            || Encounter.GetExpeditionLoot().GetBagState().MaterialCounts.FindRef(Core) != 4
            || !Run->HasCheckedEliteReward(HuntTarget) || !Run->GetAcquiredCardIds().IsEmpty()
            || !World.IsPaused() || !IsAuthoredWidget(*Widget, HUD, TEXT("UpgradeChoiceClass"))
            || !SourceHeading || !SourceHeading->GetText().ToString().Contains(Route.GetHuntTargetDisplayName().ToString())
            || Offer->RunId != FirstRunId || Offer->Source.Kind != EGirlSaviorUpgradeSourceKind::Elite
            || Offer->Source.InstanceId != HuntTarget || !Offer->SourceDisplayName.EqualTo(Route.GetHuntTargetDisplayName())
            || Offer->CardIds.Num() != FGirlSaviorUpgradeOffer::CardCount || FortressIndex == INDEX_NONE)
        {
            return Fail(TEXT("CHAIN_LIGHTNING_OR_AUTHORED_NAMED_CHOICE_MISMATCH"));
        }
        if (!bChoicePreviewed)
        {
            TArray<FString> CardNames;
            for (int32 Index = 0; Index < Offer->CardIds.Num(); ++Index)
            {
                const FName CardId = Offer->CardIds[Index];
                const auto* Card = Run->FindCard(CardId);
                const FString Id = CardId.ToString();
                if (!Card || !Card->Icon || Card->Title.IsEmpty() || CardNames.Contains(Id) || Widget->GetOfferCardId(Index) != CardId)
                {
                    return Fail(TEXT("MISSING_OR_DUPLICATED_COOKED_CARDS"));
                }
                CardNames.Add(Id);
            }
            if (!Widget->GetApplyButton() || Widget->GetApplyButton()->GetIsEnabled()
                || !FocusViaTab(Controller, Widget->GetOfferCardButton(FortressIndex)) || !SendSlateKey(EKeys::Enter))
            {
                return Fail(TEXT("KEYBOARD_CARD_SELECTION_FAILED"));
            }
            const auto& Preview = Widget->GetDisplayedPreview();
            BuildBefore = Encounter.CaptureExpeditionUpgradeBuild();
            BuildAfter = BuildBefore;
            const auto Expected = GirlSavior::ExpeditionUpgrades::TryProjectUpgradeOntoBuild(BuildAfter, *Run->FindCard(Fortress));
            if (Widget->GetSelectedCardId() != Fortress || !Preview || !Expected
                || !FMath::IsNearlyEqual(Preview->ProjectedValue, Expected->ProjectedValue, 0.001)
                || Preview->ProjectedValue <= Preview->CurrentValue)
            {
                return Fail(TEXT("KEYBOARD_PREVIEW_MISMATCH"));
            }
            PauseGameSeconds = World.GetTimeSeconds();
            PreviewRealSeconds = FPlatformTime::Seconds();
            bChoicePreviewed = true;
            Log(FString::Printf(TEXT("CHAIN_LIGHTNING slot=2 no_weapon_input authored_choice=%s heading=%s cards=%s"),
                *Widget->GetClass()->GetName(), *SourceHeading->GetText().ToString(), *FString::Join(CardNames, TEXT(","))));
            return true;
        }
        const auto Current = Encounter.CaptureExpeditionUpgradeBuild();
        if (!FMath::IsNearlyEqual(World.GetTimeSeconds(), PauseGameSeconds, 0.001)
            || !FMath::IsNearlyEqual(Current.CurrentHealth, BuildBefore.CurrentHealth, 0.001)
            || !FMath::IsNearlyEqual(Current.ResolvedMaxHealth, BuildBefore.ResolvedMaxHealth, 0.001))
        {
            return Fail(TEXT("CHOICE_DID_NOT_HOLD_GAME_CLOCK_OR_PREVIEW_CHANGED_HEALTH"));
        }
        if (FPlatformTime::Seconds() - PreviewRealSeconds < 0.45)
        {
            return true;
        }
        if (!FocusViaTab(Controller, Widget->GetApplyButton()) || !SendSlateKey(EKeys::Enter))
        {
            return Fail(TEXT("KEYBOARD_APPLY_FAILED"));
        }
        Advance(EHuntPackageStep::Confirmed);
        return true;
    }

    bool VerifyConfirmation(AGirlSaviorPlayerController& Controller, const AGirlSaviorCombatHUD& HUD,
        const AGirlSaviorCombatEncounter& Encounter)
    {
        if (Encounter.GetWorld()->IsPaused() || HUD.GetExpeditionUpgradeChoiceWidget())
        {
            return true;
        }
        const auto* Run = Encounter.GetExpeditionUpgradeRun();
        const auto Current = Encounter.CaptureExpeditionUpgradeBuild();
        if (!Run || Run->GetPendingOffer() || Run->GetAcquiredCardIds().Num() != 1 || Run->GetAcquiredCardIds()[0] != Fortress
            || !HUD.GetVitalsWidget() || HUD.GetVitalsWidget()->GetDisplayedUpgradeIconCount() != 1
            || !FMath::IsNearlyEqual(Current.ResolvedMaxHealth, BuildAfter.ResolvedMaxHealth, 0.001)
            || !FMath::IsNearlyEqual(Current.CurrentHealth, BuildAfter.CurrentHealth, 0.001))
        {
            return Fail(TEXT("FORTRESS_EFFECT_OR_HUD_ICON_MISMATCH"));
        }
        Log(FString::Printf(TEXT("FORTRESS_APPLIED_ONCE max_hp=%.2f to %.2f game_pause_s=%.4f"),
            BuildBefore.ResolvedMaxHealth, Current.ResolvedMaxHealth, PauseGameSeconds));
        return StepWithKey(Controller, EKeys::U, EHuntPackageStep::Inspector);
    }

    bool TryExtract(AGirlSaviorPlayerController& Controller, const AGirlSaviorCharacter& Hero,
        const AGirlSaviorExpeditionRoute& Route, UGirlSaviorCampaignSaveSubsystem& Campaign)
    {
        if (!Elapsed(0.20))
        {
            return true;
        }
        const auto* Exit = IsHit() ? Route.EarlyExtraction.Get() : Route.FinalExtraction.Get();
        if (!Exit->IsPawnInReach(Hero))
        {
            return Fail(TEXT("STAGED_EXTRACTION_POINT_OUT_OF_REACH"));
        }
        if (!IsHit())
        {
            return StepWithKey(Controller, EKeys::E, EHuntPackageStep::CampReceipt);
        }
        GenerationBeforeFailure = Campaign.GetGeneration();
        const bool bFirstBank = ReadBank(TEXT("A"), BankBeforeFailure[0]);
        const bool bSecondBank = ReadBank(TEXT("B"), BankBeforeFailure[1]);
        if ((!bFirstBank && !bSecondBank) || Campaign.GetPendingExpeditionResult()
            || !Campaign.SetBankWriteFailureForTests(Campaign.GetCampaignId(), true))
        {
            return Fail(TEXT("ISOLATED_STORAGE_FAULT_COULD_NOT_BE_ARMED"));
        }
        Log(TEXT("FIXTURE active campaign write fault armed before mapped early E"));
        return StepWithKey(Controller, EKeys::E, EHuntPackageStep::RetryExtract);
    }

    bool ReadBank(const TCHAR* Bank, TArray<uint8>& Bytes) const
    {
        const FString FileName = FString::Printf(TEXT("E1_CampaignTest_%s_%s.sav"), *Profile.ToString(EGuidFormats::Digits), Bank);
        return FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectSavedDir() / TEXT("SaveGames") / FileName),
            FILEREAD_Silent);
    }

    bool RetryExtract(AGirlSaviorPlayerController& Controller, const AGirlSaviorCharacter& Hero, const AGirlSaviorCombatHUD& HUD,
        const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route,
        UGirlSaviorCampaignSaveSubsystem& Campaign, const AGirlSaviorCombatDoor& Gate)
    {
        if (!Elapsed(0.55))
        {
            return true;
        }
        TArray<uint8> BankAfter[2];
        ReadBank(TEXT("A"), BankAfter[0]);
        ReadBank(TEXT("B"), BankAfter[1]);
        const auto* Run = Encounter.GetExpeditionUpgradeRun();
        if (Route.GetInteractionView(Hero).Status.IsEmpty() || Campaign.GetGeneration() != GenerationBeforeFailure
            || BankAfter[0] != BankBeforeFailure[0] || BankAfter[1] != BankBeforeFailure[1]
            || Campaign.GetPendingExpeditionResult() || Campaign.HasUncertainWrite() || Route.HasPendingExtractionRequest()
            || !Route.IsObjectiveComplete() || !Gate.IsOpen() || Hero.GetWorld()->IsPaused()
            || Encounter.GetCampRunId() != FirstRunId || Encounter.GetExpeditionLoot().GetBagState().MaterialCounts.FindRef(Core) != 4
            || !Run || Run->GetAcquiredCardIds().Num() != 1 || Run->GetAcquiredCardIds()[0] != Fortress
            || HUD.GetExpeditionUpgradeChoiceWidget() || HUD.GetExpeditionActiveUpgradesWidget()
            || !Campaign.SetBankWriteFailureForTests(Campaign.GetCampaignId(), false))
        {
            return Fail(TEXT("FAILED_E_DID_NOT_PRESERVE_EXACT_BANKS_AND_LIVE_HUNT"));
        }
        Log(TEXT("FAILED_E unchanged_bank_bytes run gate cores=4 acquired=Fortress fault_cleared"));
        return StepWithKey(Controller, EKeys::E, EHuntPackageStep::CampReceipt);
    }

    bool DefeatHero(AGirlSaviorCharacter& Hero)
    {
        const auto Result = ApplyFixtureDamage(*Hero.GetDamageReceiver(), EGirlSaviorFaction::Enemy, 5000.0f,
            TEXT("Hunt.Test.HeroDefeat"));
        if (!Result.bKilled)
        {
            return Fail(TEXT("CONTROLLED_HERO_DEFEAT_NOT_ADMITTED"));
        }
        Log(TEXT("FIXTURE lethal enemy hit to hero"));
        Advance(EHuntPackageStep::Defeat);
        return true;
    }

    bool TickDefeat(AGirlSaviorPlayerController& Controller, const AGirlSaviorCombatHUD& HUD,
        const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorExpeditionRoute& Route)
    {
        if (HUD.GetExpeditionUpgradeChoiceWidget())
        {
            return Fail(TEXT("DEFEAT_DISPLAYED_UPGRADE_CHOICE"));
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Defeated)
        {
            return true;
        }
        if (Route.IsObjectiveComplete() != IsCompleted())
        {
            return Fail(TEXT("DEFEAT_OBJECTIVE_MISMATCH"));
        }
        const auto* Outcome = HUD.GetOutcomeWidget();
        if (Outcome && Outcome->IsOutcomePanelVisible() && Outcome->GetRetryButton()
            && Outcome->GetRetryButton()->HasUserFocus(&Controller))
        {
            if (!SendSlateKey(EKeys::Enter))
            {
                return Fail(TEXT("DEFEAT_RETURN_KEY_FAILED"));
            }
        }
        return true;
    }

    bool bAtPuzzleThreshold = false;
    ECapriciousDoorStep CapriciousStep = ECapriciousDoorStep::Approach;
    int32 CapriciousPrint = 0;
    int32 CapriciousLapDirection = 0;
    double CapriciousResetGameSeconds = 0.;
    bool bCapriciousResetCaptured = false;
    bool bCapriciousVisitedHiddenPrint = false;
    bool bCapriciousThreatCaptured = false;
    FString CapriciousRequestStatus;
    int64 CapriciousGeneration = 0;
    bool bCapriciousStaged = false;
    bool bCapriciousCrossCapture = false;
    bool bCapriciousGateApproach = false;
    bool bCapriciousRepeatSent = false;
    ERunawayKeyStep KeyStep = ERunawayKeyStep::Approach;
    double KeyStepGameSeconds = 0.0;
    TOptional<double> KeyFirstWaitingSeconds;
    TWeakObjectPtr<AGirlSaviorEnemyCharacter> KeyPursuer;
    bool bLimpCaptured = false;
    bool bFallCaptured = false;
    bool bKeyStaged = false;
    bool bKeyChaseCaptured = false;
    bool bKeyInRetreatLane = false;
    bool bKeyReturnedToApproach = false;
    bool bKeyReachedRestLane = false;
    bool bKeySeatedCaptured = false;
    bool bKeyLeftRestLane = false;
    bool bKeyReachedEastLane = false;
    bool bKeyReturnedToEastLane = false;
    bool bKeyReachedCacheLane = false;
    bool bKeyChestCaptured = false;
    TArray<FString> KeyCaptures;
    TMap<FName, int32> BagBeforeKeyChest;
    TMap<FName, int32> PuzzleMaterials;
    const FString Case;
    const FGuid Profile;
    const double Deadline = FPlatformTime::Seconds() + 85.0;
    EHuntPackageStep Step = EHuntPackageStep::CampEntry;
    double StepStarted = FPlatformTime::Seconds();
    FVector LastLocation = FVector::ZeroVector;
    FGuid FirstRunId;
    FKey PendingKey;
    TMap<FName, int32> WarehouseBefore;
    int32 RetreatWaypoint = 0;
    bool bRepeat = false;
    bool bFireHeld = false;
    bool bChoicePreviewed = false;
    bool bStagedOrdinaryWave = false;
    TArray<FVector> RetreatWaypoints;
    TOptional<FGirlSaviorExpeditionCheckpoint> ReadCheckpoint;
    TOptional<double> ReleasedWorldTime;
    double NextFireChange = 0.0;
    double PauseGameSeconds = 0.0;
    double PreviewRealSeconds = 0.0;
    int64 GenerationBeforeFailure = 0;
    TArray<uint8> BankBeforeFailure[2];
    TWeakObjectPtr<AGirlSaviorCombatEncounter> ObservedEncounter;
    FDelegateHandle KillListener;
    TOptional<FGirlSaviorDamageResult> CreditedKill;
    FGirlSaviorUpgradeBuildSnapshot BuildBefore;
    FGirlSaviorUpgradeBuildSnapshot BuildAfter;
};

const FDelegateHandle StartHuntPackageProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    FString Case;
    if (GIsEditor || IsRunningCommandlet() || !FParse::Value(CommandLine, TEXT("GirlSaviorHuntPackageProbe="), Case))
    {
        return;
    }
    const TSet<FString> Cases = {
        TEXT("Lock"), TEXT("LockSupport"), TEXT("Retreat"), TEXT("Miss"), TEXT("Hit"),
        TEXT("DefeatBefore"), TEXT("DefeatAfter"), TEXT("EliteThenHero"), TEXT("HeroThenElite"),
        TEXT("Uncredited"), TEXT("Read"), TEXT("ReadAcknowledged"), TEXT("Manual"),
        TEXT("WriteBefore"), TEXT("ReadBefore"), TEXT("WriteAfter"), TEXT("ReadAfter"),
        TEXT("RunawayKey"), TEXT("RunawayKeyManual"), TEXT("RunawayKeyFirst"), TEXT("RunawayKeyPressure"), TEXT("RunawayKeyReadBefore"), TEXT("RunawayKeyReadHeld"),
        TEXT("RunawayKeyReadInserted"), TEXT("RunawayKeyReadClaimed"),
        TEXT("CapriciousStatuePressure"), TEXT("CapriciousStatueWrongWay"), TEXT("CapriciousStatueReverse"), TEXT("CapriciousVaseImpact"),
        TEXT("CapriciousStatue"), TEXT("CapriciousStatueManual"), TEXT("CapriciousStatueReadBefore"),
        TEXT("CapriciousStatueReadSolved"), TEXT("CapriciousStatueReadClaimed"), TEXT("CapriciousStatueWriteClaimed"),
        TEXT("CapriciousVase"), TEXT("CapriciousVaseManual"), TEXT("CapriciousVaseReadBefore"),
        TEXT("CapriciousVaseReadSolved"), TEXT("CapriciousVaseReadClaimed"), TEXT("CapriciousVaseWriteClaimed")
    };
    FString ProfileText;
    FGuid Profile;
    FString UserDir;
    if (!Cases.Contains(Case) || FParse::Param(CommandLine, TEXT("GirlSaviorWeaponPlaytest"))
        || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid()
        || !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || UserDir.IsEmpty() || FPaths::IsRelative(UserDir))
    {
        FinishHuntProbe(Case, false, TEXT("EXPECTED_CASE_ISOLATED_GUID_AND_ABSOLUTE_USERDIR"));
        return;
    }
    FString ResolvedUserDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir());
    FString RequestedUserDir = FPaths::ConvertRelativePathToFull(UserDir);
    FPaths::NormalizeDirectoryName(ResolvedUserDir);
    FPaths::NormalizeDirectoryName(RequestedUserDir);
    if (!FPaths::IsSamePath(ResolvedUserDir, RequestedUserDir)
        || FPaths::IsSamePath(ResolvedUserDir, FPaths::ConvertRelativePathToFull(FPaths::ProjectDir())))
    {
        FinishHuntProbe(Case, false, FString::Printf(TEXT("USERDIR_NOT_ISOLATED expected=%s actual=%s"),
            *RequestedUserDir, *ResolvedUserDir));
        return;
    }
    UE_LOG(LogGirlSaviorHuntPackageProbe, Display, TEXT("11D HUNT START case=%s profile=%s saved=%s"),
        *Case, *Profile.ToString(EGuidFormats::Digits), *FPaths::ProjectSavedDir());
    const auto Probe = MakeShared<FHuntExpeditionPackageProbe>(Case, Profile);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float DeltaSeconds)
    {
        return Probe->Tick(DeltaSeconds);
    }));
});

}

#endif
