#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "Framework/Application/SlateApplication.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CoreDelegates.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Support/GirlSaviorSupportRun.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorUpgradeProbe, Log, All);

namespace
{
bool SendUpgradeProbeSlateKey(const FKey& Key)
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

bool SendUpgradeProbeGameKey(AGirlSaviorPlayerController& Controller, const FKey& Key, EInputEvent Event)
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


const FName UpgradeProbeLioraId(TEXT("Liora"));
const FName UpgradeProbeLightningId(TEXT("ChainLightning"));
const FName UpgradeProbeStrongDischargeId(TEXT("StrongDischarge"));

bool FinishUpgradePackageProbe(const FString& Case, bool bPassed, const FString& Result)
{
    UE_LOG(LogGirlSaviorUpgradeProbe, Display, TEXT("10D UPGRADE RESULT %s case=%s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Case, *Result);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("ExpeditionUpgradePackageProbe"));
    return false;
}

bool FocusUpgradeProbeControl(AGirlSaviorPlayerController& Controller, const UWidget* Control)
{
    for (int32 Attempt = 0; Control && Attempt < 7; ++Attempt)
    {
        if (Control->HasUserFocus(&Controller))
        {
            return true;
        }
        if (!SendUpgradeProbeSlateKey(EKeys::Tab))
        {
            break;
        }
    }
    return Control && Control->HasUserFocus(&Controller);
}

void PositionUpgradeProbeHero(AGirlSaviorCharacter& Hero, const FVector& Position)
{
    Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
    const auto* Controller = Cast<APlayerController>(Hero.GetController());
    if (auto* Camera = Controller ? Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager) : nullptr)
    {
        Camera->RequestFollowSnap();
    }
}

enum class EUpgradePackageStep : uint8
{
    CampLaunch,
    Arrival,
    WaitForOffer,
    PreviewCards,
    WaitForConfirmation,
    CheckInspector,
    CheckGuard,
    Combat,
    EarlyExit,
    CampReturn,
    FreshArrival,
    FreshInspector,
    FreshResume
};

class FExpeditionUpgradePackageProbe
{
public:
    explicit FExpeditionUpgradePackageProbe(const FString& InCase)
        : Case(InCase), MissionId((InCase == TEXT("Supply") || InCase == TEXT("SupplyNoSupport")) ? FName(TEXT("WeaponSearch.Shotgun"))
              : InCase == TEXT("Guard") ? FName(TEXT("WeaponSearch.AssaultRifle")) : FName(TEXT("Rescue.Liora")))
    {
    }

    ~FExpeditionUpgradePackageProbe()
    {
        ClearDamageListeners();
    }

    bool Tick(float)
    {
        if (FPlatformTime::Seconds() > Deadline)
        {
            return Fail(FString::Printf(TEXT("TIMEOUT step=%d"), static_cast<int32>(Step)));
        }
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            UWorld* World = Context.World();
            if (!World || World->WorldType != EWorldType::Game || !World->HasBegunPlay() || World->bIsTearingDown)
            {
                continue;
            }
            if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()))
            {
                return TickCamp(*World, *Camp);
            }
            const TActorIterator<AGirlSaviorCombatEncounter> Encounter(World);
            auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
            auto* Hero = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
            auto* HUD = Controller ? Cast<AGirlSaviorCombatHUD>(Controller->GetHUD()) : nullptr;
            auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
            if (!Hero || !HUD || !Route)
            {
                continue;
            }
            if (Encounter->GetRunState() == EGirlSaviorRunState::Waiting
                && (Step == EUpgradePackageStep::Arrival || Step == EUpgradePackageStep::FreshArrival))
            {
                return StageAtSavedEntry(*Hero, **Encounter, *Route);
            }
            if (Encounter->GetRunState() == EGirlSaviorRunState::Active)
            {
                return TickExpedition(*World, *Controller, *Hero, *HUD, **Encounter, *Route);
            }
        }
        return true;
    }

private:
    bool Fail(const FString& Result) const { return FinishUpgradePackageProbe(Case, false, Result); }
    bool IsSupply() const { return Case == TEXT("Supply") || Case == TEXT("SupplyNoSupport"); }
    bool UsesLiora() const { return Case == TEXT("Supply"); }
    bool IsGuard() const { return Case == TEXT("Guard"); }

    void LogStep(const FString& Detail) const
    {
        UE_LOG(LogGirlSaviorUpgradeProbe, Display, TEXT("10D UPGRADE STEP case=%s %s"), *Case, *Detail);
    }

    bool StageAtSavedEntry(AGirlSaviorCharacter& Hero, const AGirlSaviorCombatEncounter& Encounter,
        const AGirlSaviorExpeditionRoute& Route)
    {
        const FGuid RunId = Encounter.GetCampRunId();
        if (!RunId.IsValid() || LastStagedEntryRun == RunId)
        {
            return true;
        }
        const auto* Entry = Route.GetEntryRoom();
        if (!Entry || !Entry->Volume)
        {
            return Fail(TEXT("MISSING_SAVED_ENTRY_ROOM"));
        }
        FVector EntryPoint = Entry->Volume->GetComponentLocation();
        EntryPoint.Z = Hero.GetActorLocation().Z;
        PositionUpgradeProbeHero(Hero, EntryPoint);
        LastStagedEntryRun = RunId;
        LogStep(FString::Printf(TEXT("FIXTURE crossed start pocket to saved Entry room=%s"), *Entry->RoomId.ToString()));
        return true;
    }

    bool TickCamp(UWorld& World, AGirlSaviorCampPlayerController& Camp)
    {
        if (Step == EUpgradePackageStep::CampReturn && Camp.GetCurrentPage() == EGirlSaviorCampPage::Results)
        {
            auto* Campaign = UGameInstance::GetSubsystem<UGirlSaviorCampaignSaveSubsystem>(World.GetGameInstance());
            const auto* Receipt = Campaign ? Campaign->GetPendingExpeditionResult() : nullptr;
            const auto* Results = Cast<UGirlSaviorExpeditionResultsWidget>(Camp.GetModalWidget());
            if (!Receipt || Receipt->RunId != FirstRunId || Receipt->MissionId != MissionId || !Receipt->bHasFullReport
                || Receipt->Report.Request.Ending != EGirlSaviorExpeditionEnding::EarlyExit || !Results)
            {
                return Fail(TEXT("MISSING_VERIFIED_EARLY_EXIT_RECEIPT"));
            }
            LogStep(FString::Printf(TEXT("CAMP_RETURN early_exit_receipt=%s"), *FirstRunId.ToString()));
            bVerifiedReturn = true;
            const_cast<UGirlSaviorExpeditionResultsWidget*>(Results)->OnAcknowledge.ExecuteIfBound();
            return true;
        }
        const bool bRelaunch = Step == EUpgradePackageStep::CampReturn && bVerifiedReturn;
        if ((Step != EUpgradePackageStep::CampLaunch && !bRelaunch)
            || Camp.GetCurrentPage() != EGirlSaviorCampPage::Walking || !Camp.GetPawn())
        {
            return true;
        }
        const TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
        if (!Table || !Table->GetCatalog())
        {
            return true;
        }
        Camp.SetAllowBackgroundViewportInputForTest(true);
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        if (!Camp.CanUseGameplayInput())
        {
            return true;
        }
        if (UsesLiora() && !Camp.GetRescuedHeroineIds().Contains(UpgradeProbeLioraId))
        {
            Camp.ConsoleCommand(TEXT("sv_giveallheroines"), false);
            if (!Camp.GetRescuedHeroineIds().Contains(UpgradeProbeLioraId))
            {
                return Fail(TEXT("FIXTURE_LIORA_NOT_AVAILABLE"));
            }
            LogStep(TEXT("FIXTURE seeded isolated Camp roster"));
        }
        Table->Interact(Camp);
        FText Error;
        if (!Camp.TrySelectExpeditionMission(MissionId, Error))
        {
            return Fail(FString::Printf(TEXT("TABLE_MISSION_FAILED %s"), *Error.ToString()));
        }
        Camp.OpenPreparationPage();
        if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Preparation)
        {
            return Fail(TEXT("TABLE_PREPARATION_MISSING"));
        }
        Camp.AssignSupportSlot(0, NAME_None);
        const FName SecondSlot = UsesLiora() && !bRelaunch ? FName(TEXT("StaticTrace")) : NAME_None;
        Camp.AssignSupportSlot(1, SecondSlot);
        const auto Slots = Camp.GetDraft().GetAbilityIds();
        if (SecondSlot.IsNone() ? !Slots.IsEmpty() : Slots.Num() != 2 || !Slots[0].IsNone() || Slots[1] != SecondSlot)
        {
            return Fail(TEXT("TABLE_SUPPORT_DRAFT_MISMATCH"));
        }
        LogStep(FString::Printf(TEXT("TABLE_LAUNCH mission=%s relaunch=%d slot2=%s"), *MissionId.ToString(),
            bRelaunch, *SecondSlot.ToString()));
        Step = bRelaunch ? EUpgradePackageStep::FreshArrival : EUpgradePackageStep::Arrival;
        Camp.RequestLaunch();
        return true;
    }

    bool TickExpedition(UWorld& World, AGirlSaviorPlayerController& Controller, AGirlSaviorCharacter& Hero,
        AGirlSaviorCombatHUD& HUD, AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route)
    {
        const auto* Run = Encounter.GetExpeditionUpgradeRun();
        const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
        auto* Hearth = Route.Campfire.Get();
        const TCHAR* ExpectedMap = IsSupply() ? TEXT("/Game/Maps/TestMaps/SupplyVault")
            : IsGuard() ? TEXT("/Game/Maps/TestMaps/AbandonedGuardroom") : TEXT("/Game/Maps/TestMaps/RescueLiora");
        if (World.GetPackage()->GetName() != ExpectedMap)
        {
            return Fail(FString::Printf(TEXT("UNEXPECTED_EXPEDITION_MAP %s"), *World.GetPackage()->GetName()));
        }
        if (PendingKey.IsValid())
        {
            SendUpgradeProbeGameKey(Controller, PendingKey, IE_Released);
            PendingKey = FKey();
        }
        switch (Step)
        {
        case EUpgradePackageStep::Arrival:
            FirstRunId = Encounter.GetCampRunId();
            if (IsGuard())
            {
                if (!FirstRunId.IsValid() || Run || Hearth || Route.UpgradeCatalog || World.IsPaused())
                {
                    return Fail(TEXT("GUARD_HAS_UPGRADES_OR_HEARTH"));
                }
                if (!PressGameplayKey(Controller, EKeys::U))
                {
                    return Fail(TEXT("GUARD_NO_GAMEPLAY_U"));
                }
                GameSecondsAtPause = World.GetTimeSeconds();
                Step = EUpgradePackageStep::CheckGuard;
                return true;
            }
            if (!FirstRunId.IsValid() || !Run || !Hearth || !Hearth->IsBoundToCurrentRun(Encounter) || !Hearth->Boundary
                || Hearth->GetCampfirePhase() != EGirlSaviorCampfirePhase::Unlit || Hearth->Boundary->IsProtectionActive()
                || Offer || !Run->GetAcquiredCardIds().IsEmpty() || World.IsPaused()
                || Hearth->SourceId != FName(IsSupply() ? TEXT("SupplyVault.Campfire") : TEXT("Rescue.Liora.Campfire")))
            {
                return Fail(TEXT("SAVED_HEARTH_OR_EMPTY_RUN_MISMATCH"));
            }
            if (!Hearth->IsPawnInReach(Hero))
            {
                PositionUpgradeProbeHero(Hero, Hearth->GetActorLocation());
                LogStep(TEXT("FIXTURE positioned hero at saved hearth"));
            }
            if (!Hearth->IsPawnInReach(Hero) || !PressGameplayKey(Controller, EKeys::E))
            {
                return Fail(TEXT("HEARTH_OUT_OF_REACH_OR_NO_GAMEPLAY_E"));
            }
            Step = EUpgradePackageStep::WaitForOffer;
            return true;

        case EUpgradePackageStep::WaitForOffer:
            return StartPreview(World, Encounter, HUD, Run, Offer, Hearth);

        case EUpgradePackageStep::PreviewCards:
            return PreviewCard(World, Controller, Encounter, HUD, Run, Offer, Hearth);

        case EUpgradePackageStep::WaitForConfirmation:
            if (World.IsPaused() || World.GetTimeSeconds() <= GameSecondsAtPause || !Hearth
                || Hearth->GetRemainingBurnSeconds() >= HearthSecondsAtPause)
            {
                return true;
            }
            if (!Run || Offer || Run->GetAcquiredCardIds().Num() != 1 || Run->GetAcquiredCardIds()[0] != SelectedCard
                || HUD.GetExpeditionUpgradeChoiceWidget() || !HUD.GetVitalsWidget()
                || HUD.GetVitalsWidget()->GetDisplayedUpgradeIconCount() != 1
                || !HaveEqualUpgradeValues(AfterConfirmation, Encounter.CaptureExpeditionUpgradeBuild()))
            {
                return Fail(TEXT("SINGLE_CONFIRMATION_EFFECT_OR_HUD_ICON_MISMATCH"));
            }
            LogStep(FString::Printf(TEXT("CONFIRMED card=%s game=%.4f remaining=%.4f strip=1"),
                *SelectedCard.ToString(), World.GetTimeSeconds(), Hearth->GetRemainingBurnSeconds()));
            if (!PressGameplayKey(Controller, EKeys::U))
            {
                return Fail(TEXT("INSPECTOR_NO_GAMEPLAY_U"));
            }
            Step = EUpgradePackageStep::CheckInspector;
            return true;

        case EUpgradePackageStep::CheckInspector:
            if (auto* Inspector = HUD.GetExpeditionActiveUpgradesWidget())
            {
                const int32 CardCount = Inspector->GetDisplayedCardCount();
                const FName InspectorCard = Inspector->GetSelectedCardId();
                if (!World.IsPaused() || !Inspector->IsInViewport() || CardCount != 1 || InspectorCard != SelectedCard)
                {
                    return Fail(FString::Printf(TEXT("INSPECTOR_MISMATCH paused=%d attached=%d native=%d class=%s count=%d card=%s expected=%s"),
                        World.IsPaused(), Inspector->IsInViewport(), Inspector->GetClass()->HasAnyClassFlags(CLASS_Native),
                        *Inspector->GetClass()->GetName(), CardCount, *InspectorCard.ToString(), *SelectedCard.ToString()));
                }
                const auto* AuthoredClassProperty = FindFProperty<FClassProperty>(HUD.GetClass(), TEXT("ActiveUpgradesClass"));
                const auto* AuthoredClass = AuthoredClassProperty
                    ? Cast<UClass>(AuthoredClassProperty->GetObjectPropertyValue_InContainer(&HUD)) : nullptr;
                LogStep(FString::Printf(TEXT("INSPECTOR class=%s configured=%s configured_flags=0x%08x card=%s dismiss=SlateU"),
                    *Inspector->GetClass()->GetName(), *GetNameSafe(AuthoredClass),
                    AuthoredClass ? static_cast<uint32>(AuthoredClass->GetClassFlags()) : 0u, *SelectedCard.ToString()));
                if (!AuthoredClass || Inspector->GetClass() != AuthoredClass
                    || AuthoredClass->HasAnyClassFlags(CLASS_Native))
                {
                    return Fail(TEXT("INSPECTOR_AUTHORED_CLASS_NOT_USED"));
                }
                if (!SendUpgradeProbeSlateKey(EKeys::U))
                {
                    return Fail(TEXT("INSPECTOR_NO_SLATE_U"));
                }
                Step = UsesLiora() ? EUpgradePackageStep::Combat : EUpgradePackageStep::EarlyExit;
            }
            return true;

        case EUpgradePackageStep::CheckGuard:
            if (World.IsPaused() || Run || HUD.GetExpeditionUpgradeChoiceWidget() || HUD.GetExpeditionActiveUpgradesWidget())
            {
                return Fail(TEXT("GUARD_MAPPED_U_OPENED_MODAL"));
            }
            if (World.GetTimeSeconds() > GameSecondsAtPause + 0.25)
            {
                LogStep(TEXT("GUARD no_upgrade_run no_hearth mapped_U_left_game_unpaused"));
                Step = EUpgradePackageStep::EarlyExit;
            }
            return true;

        case EUpgradePackageStep::Combat:
            return TickSupplyCombat(World, Hero, HUD, Encounter);

        case EUpgradePackageStep::EarlyExit:
            if (World.IsPaused() || HUD.GetExpeditionActiveUpgradesWidget())
            {
                return Fail(TEXT("INSPECTOR_DID_NOT_RELEASE_PAUSE"));
            }
            if (!Route.EarlyExtraction)
            {
                return Fail(TEXT("EARLY_EXTRACTION_POINT_MISSING"));
            }
            PositionUpgradeProbeHero(Hero, Route.EarlyExtraction->GetActorLocation());
            if (!Route.EarlyExtraction->IsPawnInReach(Hero) || !PressGameplayKey(Controller, EKeys::E))
            {
                return Fail(TEXT("EARLY_EXTRACTION_OUT_OF_REACH_OR_NO_GAMEPLAY_E"));
            }
            LogStep(TEXT("FIXTURE positioned hero at saved early extraction, pressed mapped E"));
            Step = EUpgradePackageStep::CampReturn;
            return true;

        case EUpgradePackageStep::FreshArrival:
            if (!bVerifiedReturn || !Encounter.GetCampRunId().IsValid() || Encounter.GetCampRunId() == FirstRunId
                || World.IsPaused() || Encounter.GetSupportRun() || HUD.GetExpeditionUpgradeChoiceWidget()
                || HUD.GetExpeditionActiveUpgradesWidget() || !HUD.GetVitalsWidget()
                || HUD.GetVitalsWidget()->GetDisplayedUpgradeIconCount() != 0
                || (IsGuard() ? Run != nullptr || Hearth != nullptr
                    : !Run || Offer || Run->HasQueuedRewards() || !Run->GetAcquiredCardIds().IsEmpty()
                        || !Hearth || !Hearth->IsBoundToCurrentRun(Encounter)
                        || Hearth->GetCampfirePhase() != EGirlSaviorCampfirePhase::Unlit))
            {
                return Fail(TEXT("RELAUNCH_IS_NOT_FRESH_AND_EMPTY"));
            }
            if (IsGuard())
            {
                return FinishUpgradePackageProbe(Case, true, FString::Printf(TEXT("FRESH_EMPTY_RELAUNCH run=%s"),
                    *Encounter.GetCampRunId().ToString()));
            }
            if (!PressGameplayKey(Controller, EKeys::U))
            {
                return Fail(TEXT("FRESH_INSPECTOR_NO_GAMEPLAY_U"));
            }
            Step = EUpgradePackageStep::FreshInspector;
            return true;

        case EUpgradePackageStep::FreshInspector:
            if (const auto* Inspector = HUD.GetExpeditionActiveUpgradesWidget())
            {
                if (!World.IsPaused() || !Inspector->IsInViewport() || Inspector->GetDisplayedCardCount() != 0
                    || !SendUpgradeProbeSlateKey(EKeys::U))
                {
                    return Fail(TEXT("FRESH_INSPECTOR_NOT_EMPTY"));
                }
                Step = EUpgradePackageStep::FreshResume;
            }
            return true;

        case EUpgradePackageStep::FreshResume:
            if (!World.IsPaused() && !HUD.GetExpeditionActiveUpgradesWidget())
            {
                return FinishUpgradePackageProbe(Case, true, FString::Printf(TEXT("FRESH_EMPTY_RELAUNCH run=%s inspector=empty"),
                    *Encounter.GetCampRunId().ToString()));
            }
            return true;

        default:
            return true;
        }
    }

    bool PressGameplayKey(AGirlSaviorPlayerController& Controller, const FKey& Key)
    {
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        if (!SendUpgradeProbeGameKey(Controller, Key, IE_Pressed))
        {
            return false;
        }
        PendingKey = Key;
        return true;
    }

    static bool HaveEqualUpgradeValues(const FGirlSaviorUpgradeBuildSnapshot& Expected,
        const FGirlSaviorUpgradeBuildSnapshot& Actual)
    {
        return FMath::IsNearlyEqual(Expected.ResolvedWalkSpeedCmPerSecond, Actual.ResolvedWalkSpeedCmPerSecond, 0.001)
            && FMath::IsNearlyEqual(Expected.ResolvedMaxHealth, Actual.ResolvedMaxHealth, 0.001)
            && FMath::IsNearlyEqual(Expected.CurrentHealth, Actual.CurrentHealth, 0.001)
            && FMath::IsNearlyEqual(Expected.ResolvedPhysicalResistance, Actual.ResolvedPhysicalResistance, 0.001)
            && FMath::IsNearlyEqual(Expected.ResolvedTorchRadiusCm, Actual.ResolvedTorchRadiusCm, 0.001)
            && FMath::IsNearlyEqual(Expected.ConfirmedSupportSlots[0].ResolvedDamage, Actual.ConfirmedSupportSlots[0].ResolvedDamage, 0.001)
            && FMath::IsNearlyEqual(Expected.ConfirmedSupportSlots[1].ResolvedDamage, Actual.ConfirmedSupportSlots[1].ResolvedDamage, 0.001);
    }

    bool StartPreview(const UWorld& World, const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCombatHUD& HUD,
        const UGirlSaviorExpeditionUpgradeRun* Run, const FGirlSaviorUpgradeOffer* Offer,
        const AGirlSaviorExpeditionCampfire* Hearth)
    {
        const auto* Widget = HUD.GetExpeditionUpgradeChoiceWidget();
        if (!World.IsPaused() || !Offer || !Widget)
        {
            return true;
        }
        if (!Hearth || !Hearth->Boundary || !Hearth->Boundary->IsProtectionActive()
            || Hearth->GetCampfirePhase() != EGirlSaviorCampfirePhase::Burning || Hearth->GetRemainingBurnSeconds() <= 0.0
            || Offer->RunId != FirstRunId || Offer->Source.InstanceId != Hearth->SourceId || Offer->CardIds.Num() != 3
            || !Run->GetAcquiredCardIds().IsEmpty() || !Widget->IsInViewport() || !Widget->GetSelectedCardId().IsNone()
            || Widget->GetClass()->HasAnyClassFlags(CLASS_Native) || !Widget->GetApplyButton()
            || Widget->GetApplyButton()->GetIsEnabled())
        {
            return Fail(TEXT("WARD_OR_INITIAL_SAVED_CHOICE_MISMATCH"));
        }
        BeforePreview = Encounter.CaptureExpeditionUpgradeBuild();
        const auto& SecondSlot = BeforePreview.ConfirmedSupportSlots[1];
        if (!BeforePreview.ConfirmedSupportSlots[0].HeroineId.IsNone()
            || (UsesLiora() ? SecondSlot.HeroineId != UpgradeProbeLioraId
                || SecondSlot.ActiveAbilityEffectKey != UpgradeProbeLightningId || SecondSlot.ResolvedDamage <= 0.0
                : !SecondSlot.HeroineId.IsNone()))
        {
            return Fail(TEXT("CONFIRMED_EXPEDITION_SUPPORT_SLOT_MISMATCH"));
        }
        TArray<FString> CardNames;
        for (int32 Index = 0; Index < Offer->CardIds.Num(); ++Index)
        {
            const FName CardId = Offer->CardIds[Index];
            const auto* Card = Run->FindCard(CardId);
            const FString CardName = CardId.ToString();
            if (!Card || !Card->Icon || CardNames.Contains(CardName) || Widget->GetOfferCardId(Index) != CardId)
            {
                return Fail(TEXT("COOKED_CARD_ICON_OR_TRIPLE_MISMATCH"));
            }
            CardNames.Add(CardName);
        }
        LogStep(FString::Printf(TEXT("OFFER ward=active saved_widget=%s cards=%s run=%s"),
            *Widget->GetClass()->GetName(), *FString::Join(CardNames, TEXT(",")), *FirstRunId.ToString()));
        if (UsesLiora() && !Offer->CardIds.Contains(UpgradeProbeStrongDischargeId))
        {
            return Fail(TEXT("NO_STRONG_OFFER retryable_normal_draw"));
        }
        if (!UsesLiora() && Offer->CardIds.Contains(UpgradeProbeStrongDischargeId))
        {
            return Fail(TEXT("STRONG_OFFER_WITHOUT_LIORA"));
        }
        SelectedCard = UsesLiora() ? UpgradeProbeStrongDischargeId : Offer->CardIds[0];
        GameSecondsAtPause = World.GetTimeSeconds();
        HearthSecondsAtPause = Hearth->GetRemainingBurnSeconds();
        RealSecondsAtPause = FPlatformTime::Seconds();
        Step = EUpgradePackageStep::PreviewCards;
        return true;
    }

    bool PreviewCard(const UWorld& World, AGirlSaviorPlayerController& Controller,
        const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCombatHUD& HUD,
        const UGirlSaviorExpeditionUpgradeRun* Run, const FGirlSaviorUpgradeOffer* Offer,
        const AGirlSaviorExpeditionCampfire* Hearth)
    {
        auto* Widget = HUD.GetExpeditionUpgradeChoiceWidget();
        if (!World.IsPaused() || !Offer || !Widget || !Hearth || !Run->GetAcquiredCardIds().IsEmpty()
            || !FMath::IsNearlyEqual(World.GetTimeSeconds(), GameSecondsAtPause, 0.001)
            || !FMath::IsNearlyEqual(Hearth->GetRemainingBurnSeconds(), HearthSecondsAtPause, 0.001)
            || !HaveEqualUpgradeValues(BeforePreview, Encounter.CaptureExpeditionUpgradeBuild()))
        {
            return Fail(TEXT("CHOICE_DID_NOT_HOLD_GAME_HEARTH_OR_LIVE_VALUES"));
        }
        if (PreviewedCardCount < Offer->CardIds.Num())
        {
            const FName CardId = Offer->CardIds[PreviewedCardCount];
            const auto* Card = Run->FindCard(CardId);
            if (!Card || !FocusUpgradeProbeControl(Controller, Widget->GetOfferCardButton(PreviewedCardCount))
                || !SendUpgradeProbeSlateKey(EKeys::Enter))
            {
                return Fail(TEXT("SLATE_CARD_FOCUS_OR_ACTIVATION_FAILED"));
            }
            const auto& Preview = Widget->GetDisplayedPreview();
            const auto Expected = GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(BeforePreview, *Card);
            if (Widget->GetSelectedCardId() != CardId || !Preview || !Expected
                || Preview->AffectedEffect != Expected->AffectedEffect
                || Preview->AffectedSupportSlotIndex != Expected->AffectedSupportSlotIndex
                || !FMath::IsNearlyEqual(Preview->CurrentValue, Expected->CurrentValue, 0.001)
                || !FMath::IsNearlyEqual(Preview->ProjectedValue, Expected->ProjectedValue, 0.001)
                || Preview->ProjectedValue <= Preview->CurrentValue
                || (CardId == UpgradeProbeStrongDischargeId && Preview->AffectedSupportSlotIndex != 1))
            {
                return Fail(TEXT("CARD_PREVIEW_DOES_NOT_MATCH_LIVE_BUILD"));
            }
            LogStep(FString::Printf(TEXT("PREVIEW card=%s value=%.4f projected=%.4f slot=%d"),
                *CardId.ToString(), Preview->CurrentValue, Preview->ProjectedValue, Preview->AffectedSupportSlotIndex + 1));
            ++PreviewedCardCount;
            return true;
        }
        const double HeldRealSeconds = FPlatformTime::Seconds() - RealSecondsAtPause;
        if (HeldRealSeconds < 0.45)
        {
            return true;
        }
        const auto* Card = Run->FindCard(SelectedCard);
        AfterConfirmation = BeforePreview;
        if (!Card || !GirlSavior::ExpeditionUpgrades::TryProjectUpgradeOntoBuild(AfterConfirmation, *Card)
            || !FocusUpgradeProbeControl(Controller, Widget->GetOfferCardButton(Offer->CardIds.IndexOfByKey(SelectedCard)))
            || !SendUpgradeProbeSlateKey(EKeys::Enter) || Widget->GetSelectedCardId() != SelectedCard
            || !FocusUpgradeProbeControl(Controller, Widget->GetApplyButton()) || !SendUpgradeProbeSlateKey(EKeys::Enter))
        {
            return Fail(TEXT("SLATE_SINGLE_APPLY_FAILED"));
        }
        LogStep(FString::Printf(TEXT("CLOCKS_HELD real=%.4f game=%.4f remaining=%.4f"),
            HeldRealSeconds, GameSecondsAtPause, HearthSecondsAtPause));
        Step = EUpgradePackageStep::WaitForConfirmation;
        return true;
    }

    bool TickSupplyCombat(UWorld& World, AGirlSaviorCharacter& Hero, const AGirlSaviorCombatHUD& HUD,
        const AGirlSaviorCombatEncounter& Encounter)
    {
        if (World.IsPaused() || HUD.GetExpeditionActiveUpgradesWidget())
        {
            return Fail(TEXT("INSPECTOR_DID_NOT_RELEASE_PAUSE"));
        }
        if (ObservedLightning.IsSet())
        {
            const auto& Hit = ObservedLightning.GetValue();
            const double Baseline = BeforePreview.ConfirmedSupportSlots[1].ResolvedDamage;
            const double Expected = Baseline * 1.20;
            const auto* Support = Encounter.GetSupportRun();
            const auto* Slot = Support ? Support->GetAbilities().FindByPredicate([](const auto& Entry)
            {
                return Entry.SlotIndex == 1 && Entry.HeroineId == UpgradeProbeLioraId;
            }) : nullptr;
            if (!Slot || Slot->ActivationSequence <= LightningActivationBeforeCombat || !Hit.bInStorage
                || Hit.Physical != 0.0f || Hit.HealthAndBarrierLost <= 0.0
                || !FMath::IsNearlyEqual(static_cast<double>(Hit.Magical), Expected, 0.001))
            {
                return Fail(FString::Printf(TEXT("CHAIN_LIGHTNING_DAMAGE_MISMATCH baseline=%.4f expected=%.4f actual=%.4f room=%d loss=%.4f"),
                    Baseline, Expected, Hit.Magical, Hit.bInStorage, Hit.HealthAndBarrierLost));
            }
            LogStep(FString::Printf(TEXT("COMBAT room=Supply.Storage target=%s slot=2 baseline=%.4f strike=%.4f damage_applied=%.4f"),
                *Hit.Target, Baseline, Hit.Magical, Hit.HealthAndBarrierLost));
            ClearDamageListeners();
            Step = EUpgradePackageStep::EarlyExit;
            return true;
        }
        if (!DamageListeners.IsEmpty())
        {
            return true;
        }
        const FName StorageId(TEXT("Supply.Storage"));
        const auto* Support = Encounter.GetSupportRun();
        const auto* Slot = Support ? Support->GetAbilities().FindByPredicate([](const auto& Entry)
        {
            return Entry.SlotIndex == 1 && Entry.HeroineId == UpgradeProbeLioraId;
        }) : nullptr;
        if (!Slot)
        {
            return Fail(TEXT("LIORA_RUNTIME_SLOT_MISSING"));
        }
        if (World.GetTimeSeconds() < Slot->CooldownEndsAt)
        {
            return true;
        }
        LightningActivationBeforeCombat = Slot->ActivationSequence;
        for (auto* Enemy : Encounter.GetLivingEnemies())
        {
            auto* Receiver = Enemy->GetDamageReceiver();
            if (!IsValid(Receiver) || !Receiver->IsAlive())
            {
                continue;
            }
            const FDelegateHandle Handle = Receiver->OnDamagePresentation.AddLambda(
                [this, StorageId, WeakEncounter = TWeakObjectPtr<const AGirlSaviorCombatEncounter>(&Encounter)](
                    AActor& Target, const FGirlSaviorDamageResult& Result)
                {
                    if (ObservedLightning || Result.Spec.SourceId != UpgradeProbeLightningId
                        || Result.Spec.Delivery != EGirlSaviorDamageDelivery::SupportStrike
                        || Result.Outcome != EGirlSaviorDamageOutcome::Applied)
                    {
                        return;
                    }
                    const auto* ActiveEncounter = WeakEncounter.Get();
                    const auto* PhysicalRoom = ActiveEncounter ? ActiveEncounter->GetPhysicalHeroRoom() : nullptr;
                    ObservedLightning = FObservedLightning{Target.GetName(), Result.Spec.Physical, Result.Spec.Magical,
                        Result.HealthLost + Result.BarrierLost, PhysicalRoom && PhysicalRoom->RoomId == StorageId
                            && PhysicalRoom->ContainsPoint(Target.GetActorLocation())};
                });
            DamageListeners.Emplace(Receiver, Handle);
        }
        for (TActorIterator<AGirlSaviorCombatRoom> Room(&World); Room; ++Room)
        {
            if (Room->RoomId != StorageId)
            {
                continue;
            }
            for (const auto* Enemy : Encounter.GetLivingEnemies())
            {
                if (!Room->ContainsPoint(Enemy->GetActorLocation()) || !Enemy->GetDamageReceiver()->IsAlive())
                {
                    continue;
                }
                const FVector Position = Enemy->GetActorLocation()
                    + (Room->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D() * 175.0;
                if (Room->ContainsPoint(Position))
                {
                    PositionUpgradeProbeHero(Hero, Position);
                    LogStep(FString::Printf(TEXT("FIXTURE positioned hero near saved Supply.Storage enemy=%s"), *Enemy->GetName()));
                    return true;
                }
            }
        }
        return Fail(TEXT("NO_SAVED_STORAGE_ENEMY_FOR_REAL_LIGHTNING"));
    }

    void ClearDamageListeners()
    {
        for (const auto& Listener : DamageListeners)
        {
            if (auto* Receiver = Listener.Key.Get())
            {
                Receiver->OnDamagePresentation.Remove(Listener.Value);
            }
        }
        DamageListeners.Reset();
    }

    struct FObservedLightning
    {
        FString Target;
        float Physical;
        float Magical;
        double HealthAndBarrierLost;
        bool bInStorage;
    };

    const FString Case;
    const FName MissionId;
    const double Deadline = FPlatformTime::Seconds() + 70.0;
    EUpgradePackageStep Step = EUpgradePackageStep::CampLaunch;
    FGuid FirstRunId;
    FGuid LastStagedEntryRun;
    FKey PendingKey;
    FName SelectedCard;
    FGirlSaviorUpgradeBuildSnapshot BeforePreview;
    FGirlSaviorUpgradeBuildSnapshot AfterConfirmation;
    double GameSecondsAtPause = 0.0;
    double HearthSecondsAtPause = 0.0;
    double RealSecondsAtPause = 0.0;
    int32 PreviewedCardCount = 0;
    uint32 LightningActivationBeforeCombat = 0;
    bool bVerifiedReturn = false;
    TOptional<FObservedLightning> ObservedLightning;
    TArray<TPair<TWeakObjectPtr<UGirlSaviorDamageReceiverComponent>, FDelegateHandle>> DamageListeners;
};

const FDelegateHandle StartUpgradePackageProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    FString Case;
    if (GIsEditor || IsRunningCommandlet()
        || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorUpgradePackageProbe="), Case))
    {
        return;
    }
    FString Profile;
    FGuid ProfileId;
    if ((Case != TEXT("Rescue") && Case != TEXT("Supply") && Case != TEXT("SupplyNoSupport") && Case != TEXT("Guard"))
        || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)
        || !FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid()
        || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponPlaytest")))
    {
        FinishUpgradePackageProbe(Case, false, TEXT("INVALID_CASE_OR_ISOLATED_PROFILE_GUID"));
        return;
    }
    const auto Probe = MakeShared<FExpeditionUpgradePackageProbe>(Case);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float DeltaSeconds)
    {
        return Probe->Tick(DeltaSeconds);
    }), 0.05f);
});

}

#endif
