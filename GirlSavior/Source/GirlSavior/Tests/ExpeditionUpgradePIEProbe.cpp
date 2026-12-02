#if WITH_EDITOR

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
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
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

void RunExpeditionUpgradeProbe(const TArray<FString>& Arguments, UWorld* World)
{
    if (!World || !World->IsGameWorld() || Arguments.IsEmpty())
    {
        return;
    }
    if (Arguments[0] == TEXT("Launch") && Arguments.Num() == 2)
    {
        FString Profile;
        if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile) || Profile.IsEmpty())
        {
            return;
        }
        auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController());
        const TActorIterator<AGirlSaviorExpeditionTable> Table(World);
        if (!Camp || !Table || !Table->GetCatalog())
        {
            return;
        }
        const bool bSupply = Arguments[1] == TEXT("Supply");
        // The isolated Supply fixture admits Liora without a prerequisite rescue run.
        if (bSupply && !Camp->GetRescuedHeroineIds().Contains(TEXT("Liora")))
        {
            Camp->ConsoleCommand(TEXT("sv_giveallheroines"), false);
        }
        Table->Interact(*Camp);
        FText Error;
        if (Camp->TrySelectExpeditionMission(bSupply ? FName(TEXT("WeaponSearch.Shotgun")) : FName(TEXT("Rescue.Liora")), Error))
        {
            Camp->OpenPreparationPage();
            Camp->AssignSupportSlot(1, bSupply ? FName(TEXT("StaticTrace")) : NAME_None);
            Camp->RequestLaunch();
        }
        else
        {
            UE_LOG(LogGirlSaviorUpgradeProbe, Error, TEXT("10C Table launch failed: %s"), *Error.ToString());
        }
        return;
    }
    if (Arguments[0] == TEXT("Repossess") && World->IsPaused())
    {
        if (auto* Controller = World->GetFirstPlayerController(); Controller && Controller->GetPawn())
        {
            APawn* Pawn = Controller->GetPawn();
            Controller->UnPossess();
            Controller->Possess(Pawn);
        }
        return;
    }
    if (Arguments[0] == TEXT("AttemptUnpause"))
    {
        if (auto* Controller = World->GetFirstPlayerController())
        {
            Controller->SetPause(false);
        }
        return;
    }
    if (Arguments[0] == TEXT("Key") && Arguments.Num() == 2)
    {
        SendUpgradeProbeSlateKey(FKey(*Arguments[1]));
        return;
    }
    if (Arguments[0] == TEXT("GameKey") && Arguments.Num() == 3)
    {
        if (auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController()))
        {
            SendUpgradeProbeGameKey(*Controller, FKey(*Arguments[1]),
                Arguments[2] == TEXT("Down") ? IE_Pressed : IE_Released);
        }
        return;
    }
    if (Arguments[0] == TEXT("State"))
    {
        const TActorIterator<AGirlSaviorCombatEncounter> Encounter(World);
        const auto* Run = Encounter ? Encounter->GetExpeditionUpgradeRun() : nullptr;
        const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
        const auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
        const auto* Campfire = Route ? Route->Campfire.Get() : nullptr;
        TArray<FString> OfferedIds;
        TArray<FString> AcquiredIds;
        if (Offer)
        {
            for (const FName CardId : Offer->CardIds)
            {
                OfferedIds.Add(CardId.ToString());
            }
        }
        if (Run)
        {
            for (const FName CardId : Run->GetAcquiredCardIds())
            {
                AcquiredIds.Add(CardId.ToString());
            }
        }
        UE_LOG(LogGirlSaviorUpgradeProbe, Display, TEXT("10C STATE paused=%d time=%.4f remaining=%.4f offer=%s acquired=%s"),
            World->IsPaused(), World->GetTimeSeconds(), Campfire ? Campfire->GetRemainingBurnSeconds() : 0.0,
            *FString::Join(OfferedIds, TEXT(",")), *FString::Join(AcquiredIds, TEXT(",")));
    }
}

FAutoConsoleCommandWithWorldAndArgs ExpeditionUpgradeProbeCommand(TEXT("GirlSavior.TestUpgradeFlow"),
    TEXT("Development probe for saved upgrade routes and Slate input."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunExpeditionUpgradeProbe));
}

#endif
