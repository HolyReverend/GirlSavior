#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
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
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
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
        if (IsCheckpointRead() && Step == EHuntPackageStep::CampEntry && Page == EGirlSaviorCampPage::Walking)
        {
            const auto* Saved = State->GetActiveExpeditionCheckpoint();
            if (!Saved || !Saved->IsStructurallyValid() || Saved->MissionId != HuntMission
                || Saved->Objective.bCompleted != (Case == TEXT("ReadAfter")))
            {
                return Fail(TEXT("HUNT_CHECKPOINT_WRITER_IDENTITY_MISSING"));
            }
            ReadCheckpoint = *Saved;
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

    bool TickHunt(AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero, AGirlSaviorCombatHUD& HUD,
        AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        UGirlSaviorCampaignSaveSubsystem& Campaign, UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        UWorld& World = *Hero.GetWorld();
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
        const FString FileName = FString::Printf(TEXT("CampaignTest_%s_%s.sav"), *Profile.ToString(EGuidFormats::Digits), Bank);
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
        TEXT("WriteBefore"), TEXT("ReadBefore"), TEXT("WriteAfter"), TEXT("ReadAfter")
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
