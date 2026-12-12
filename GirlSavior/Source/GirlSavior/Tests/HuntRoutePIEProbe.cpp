#if WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Widgets/SViewport.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorHuntRouteProbe, Log, All);

namespace
{
const FName HuntRouteProbeMissionId(TEXT("Hunt.Stonebreaker"));
const FName HuntCoreId(TEXT("HardenedCore"));
const FName HuntPinId(TEXT("WatchmanFiringPin"));
const FName HuntShardId(TEXT("TwilightAlloyShard"));

void FocusHuntPreviewViewport(AGirlSaviorCampPlayerController& Camp)
{
    const auto* Player = Camp.GetLocalPlayer();
    const auto Widget = Player && Player->ViewportClient ? Player->ViewportClient->GetGameViewportWidget() : nullptr;
    if (Widget && FSlateApplication::IsInitialized())
    {
        Camp.SetAllowBackgroundViewportInputForTest(true);
        Camp.SetInputMode(FInputModeGameOnly());
        FSlateApplication::Get().SetAllUserFocus(Widget, EFocusCause::SetDirectly);
    }
}

FGirlSaviorDamageResult ApplyHuntFixtureDamage(UGirlSaviorDamageReceiverComponent& Receiver, EGirlSaviorFaction Faction,
    float MagicalDamage, FName SourceId)
{
    FGirlSaviorDamageSpec Spec;
    Spec.Magical = MagicalDamage;
    Spec.SourceFaction = Faction;
    Spec.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
    Spec.SourceId = SourceId;
    Spec.Cause = FText::FromString(TEXT("Hunt PIE fixture damage"));
    return Receiver.ResolveDamage(Spec);
}

void RunHuntRouteProbe(const TArray<FString>& Arguments, UWorld* World)
{
    FString Namespace;
    FGuid IsolatedProfile;
    if (!World || World->WorldType != EWorldType::PIE || Arguments.Num() != 1
        || !FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorHuntRouteFixture"))
        || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Namespace)
        || !FGuid::Parse(Namespace, IsolatedProfile) || !IsolatedProfile.IsValid())
    {
        return;
    }
    UGameInstance* GameInstance = World->GetGameInstance();
    auto* Profile = GameInstance ? GameInstance->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>() : nullptr;
    const bool bUsesLiora = Arguments[0] == TEXT("LaunchHit");
    const bool bHit = bUsesLiora || Arguments[0] == TEXT("LaunchHitEmpty");
    const bool bMiss = Arguments[0] == TEXT("LaunchMiss");
    if (bHit || bMiss || Arguments[0] == TEXT("Launch"))
    {
        auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
        const TActorIterator<AGirlSaviorExpeditionTable> Table(World);
        const auto* CampDefinition = Table ? Table->GetCatalog() : nullptr;
        auto* Session = GameInstance ? GameInstance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>() : nullptr;
        if (!Camp || !CampDefinition || !Profile || !Session)
        {
            UE_LOG(LogGirlSaviorHuntRouteProbe, Error, TEXT("HUNT_PIE fixture launch prerequisites missing."));
            return;
        }
        FText Error;
        if (IsValid(CampDefinition->WeaponTable))
        {
            Profile->EnsureLoaded(*CampDefinition->WeaponTable, Error);
        }
        const auto EntryPage = Camp->GetCurrentPage();
        if (EntryPage == EGirlSaviorCampPage::Walking)
        {
            FocusHuntPreviewViewport(*Camp);
        }
        const auto* Campaign = Profile->GetCampaignSave();
        const bool bHasRescue = Campaign && Campaign->HasCommittedHeroineRescue(Campaign->GetCampaignId(), TEXT("Liora"));
        const bool bInputReady = Camp->CanUseGameplayInput();
        Table->Interact(*Camp);
        const bool bSelected = Camp->TrySelectExpeditionMission(HuntRouteProbeMissionId, Error);
        if (bSelected)
        {
            Camp->OpenPreparationPage();
        }
        const bool bPrepared = Camp->GetCurrentPage() == EGirlSaviorCampPage::Preparation;
        UE_LOG(LogGirlSaviorHuntRouteProbe, Display,
            TEXT("HUNT_PIE launch committedRescue=%d input=%d entryPage=%d selected=%d prepared=%d error=%s"),
            bHasRescue, bInputReady, static_cast<int32>(EntryPage), bSelected, bPrepared, *Error.ToString());
        if (bPrepared)
        {
            Camp->AssignSupportSlot(0, NAME_None);
            Camp->AssignSupportSlot(1, bUsesLiora ? FName(TEXT("StaticTrace")) : NAME_None);
            if (bHit || bMiss)
            {
                Session->SetNextHuntRunIdForTest(FGuid(bHit ? 11 : 10, 4, 2, 1));
            }
            Camp->RequestLaunch();
        }
        return;
    }
    if (Arguments[0] == TEXT("Report"))
    {
        const auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
        const auto* Receipt = Campaign ? Campaign->GetPendingExpeditionResult() : nullptr;
        if (Receipt && Receipt->bHasFullReport)
        {
            const auto& Request = Receipt->Report.Request;
            UE_LOG(LogGirlSaviorHuntRouteProbe, Display,
                TEXT("HUNT_PIE report run=%s mission=%s type=%d ending=%d objective=%s count=%d targetCount=%d complete=%d cores=%d pins=%d shards=%d"),
                *Request.RunId.ToString(), *Request.MissionId.ToString(), static_cast<int32>(Request.RunType),
                static_cast<int32>(Request.Ending), *Request.Objective.ObjectiveId.ToString(),
                Request.Objective.CurrentCount, Request.Objective.TargetCount, Request.Objective.bCompleted,
                Receipt->ResourceCredits.FindRef(HuntCoreId), Receipt->ResourceCredits.FindRef(HuntPinId),
                Receipt->ResourceCredits.FindRef(HuntShardId));
        }
        return;
    }
#if WITH_DEV_AUTOMATION_TESTS
    if (Arguments[0] == TEXT("WriteFail") || Arguments[0] == TEXT("WriteResume"))
    {
        auto* Campaign = Profile ? Profile->GetCampaignSave() : nullptr;
        const bool bFail = Arguments[0] == TEXT("WriteFail");
        if (Campaign && Campaign->SetBankWriteFailureForTests(Campaign->GetCampaignId(), bFail))
        {
            UE_LOG(LogGirlSaviorHuntRouteProbe, Display, TEXT("HUNT_PIE writeFail=%d"), bFail);
        }
        return;
    }
#endif
    const TActorIterator<AGirlSaviorCombatEncounter> Encounter(World);
    auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
    if (!Route || Route->GetHuntTargetInstanceId().IsNone())
    {
        return;
    }
    if (Arguments[0] == TEXT("State"))
    {
        const auto* Run = Encounter->GetExpeditionUpgradeRun();
        const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
        const TActorIterator<AGirlSaviorCombatDoor> Gate(World);
        const auto& Bag = Encounter->GetExpeditionLoot().GetBagState().MaterialCounts;
        UE_LOG(LogGirlSaviorHuntRouteProbe, Display,
            TEXT("HUNT_PIE state run=%s target=%s active=%d objective=%d gate=%d cores=%d pins=%d shards=%d paused=%d offered=%d acquired=%d time=%.4f"),
            *Encounter->GetCampRunId().ToString(), *Route->GetHuntTargetInstanceId().ToString(),
            Encounter->GetRunState() == EGirlSaviorRunState::Active, Route->IsObjectiveComplete(),
            Gate && Gate->IsOpen(), Bag.FindRef(HuntCoreId), Bag.FindRef(HuntPinId), Bag.FindRef(HuntShardId),
            World->IsPaused(), Offer ? Offer->CardIds.Num() : 0, Run ? Run->GetAcquiredCardIds().Num() : 0,
            World->GetTimeSeconds());
        return;
    }
    auto* Target = Route->MarkedHuntTarget.Get();
    auto* Hero = Encounter->GetHero();
    if (Encounter->GetRunState() != EGirlSaviorRunState::Active || !IsValid(Target) || !IsValid(Hero))
    {
        return;
    }
    auto& TargetVitals = *Target->GetDamageReceiver();
    if (Arguments[0] == TEXT("Weaken"))
    {
        const double Damage = (TargetVitals.GetHealth() + TargetVitals.GetBarrier() - 6.0)
            / FMath::Max(0.01, 1.0 - TargetVitals.GetMagicalResistance());
        if (Damage > 0.0)
        {
            ApplyHuntFixtureDamage(TargetVitals, EGirlSaviorFaction::Neutral, static_cast<float>(Damage), TEXT("Hunt.Test.Setup"));
        }
        UE_LOG(LogGirlSaviorHuntRouteProbe, Display, TEXT("HUNT_PIE weakened health=%.3f"), TargetVitals.GetHealth());
        return;
    }
    if (Arguments[0] == TEXT("EliteThenHero") || Arguments[0] == TEXT("HeroThenElite"))
    {
        const auto DefeatHero = [&]
        {
            return ApplyHuntFixtureDamage(*Hero->GetDamageReceiver(), EGirlSaviorFaction::Enemy, 5000.f,
                TEXT("Hunt.Test.HeroDefeat"));
        };
        const auto KillTarget = [&]
        {
            const auto Result = ApplyHuntFixtureDamage(TargetVitals, EGirlSaviorFaction::Hero, 5000.f, TEXT("Hunt.Test.EliteKill"));
            Encounter->NotifyEnemyKilled(*Target, Result);
            return Result;
        };
        FGirlSaviorDamageResult HeroHit;
        FGirlSaviorDamageResult EliteHit;
        if (Arguments[0] == TEXT("EliteThenHero"))
        {
            EliteHit = KillTarget();
            HeroHit = DefeatHero();
        }
        else
        {
            HeroHit = DefeatHero();
            EliteHit = KillTarget();
        }
        UE_LOG(LogGirlSaviorHuntRouteProbe, Display, TEXT("HUNT_PIE order=%s heroKilled=%d eliteKilled=%d complete=%d"),
            *Arguments[0], HeroHit.bKilled, EliteHit.bKilled, Route->IsObjectiveComplete());
    }
}

FAutoConsoleCommandWithWorldAndArgs HuntRouteProbeCommand(TEXT("GirlSavior.TestHuntRoute"),
    TEXT("Editor-only gameplay verification for the saved Stonebreaker Hunt using an isolated campaign."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunHuntRouteProbe));
}

#endif
