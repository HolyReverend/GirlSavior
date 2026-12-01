#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/Button.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

// Run in a disposable CombatPrototypeRoute PIE session. The retry enters the real rejection path
// because this standalone world has no trusted Camp launch; the Quit button is only inspected.
struct FGirlSaviorHUDRecoveryPIEProbe
{
    static void Run(const TArray<FString>& Args, UWorld* World)
    {
        if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
            || !World->GetPackage()->GetName().EndsWith(TEXT("CombatPrototypeRoute")))
        {
            return;
        }
        auto* PC = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
        auto* HUD = PC ? Cast<AGirlSaviorCombatHUD>(PC->GetHUD()) : nullptr;
        auto* Player = PC ? PC->GetLocalPlayer() : nullptr;
        TActorIterator<AGirlSaviorCombatEncounter> It(World);
        if (!HUD || !Player || !It)
        {
            return;
        }
        auto& Encounter = **It;
        if (Args[0] == TEXT("Begin") && !World->IsPaused() && HUD->GetOutcomeWidget() && HUD->GetVitalsWidget())
        {
            UClass* VitalsClass = HUD->GetVitalsWidget()->GetClass();
            UClass* OutcomeClass = HUD->GetOutcomeWidget()->GetClass();
            HUD->ReleasePresentation();
            Encounter.ExpeditionRoute = World->SpawnActor<AGirlSaviorExpeditionRoute>();
            Encounter.RunState = EGirlSaviorRunState::ExtractionSavePending;
            Encounter.PendingSettlementEnding = EGirlSaviorExpeditionEnding::EarlyExit;
            Encounter.OutcomeVisibleAt = 0.;
            Encounter.bSettlementRejected = false;
            if (!UGameplayStatics::SetGamePaused(World, true))
            {
                return;
            }
            {
                TGuardValue<TObjectPtr<UGameViewportClient>> DelayedViewport(Player->ViewportClient, nullptr);
                HUD->ConfigurePresentation(Encounter, VitalsClass, OutcomeClass);
            }
            UE_LOG(LogTemp, Display, TEXT("HUD recovery PIE delayed=%d"), !HUD->GetOutcomeWidget() && !HUD->GetVitalsWidget());
        }
        else if (Args[0] == TEXT("Verify") && World->IsPaused())
        {
            auto* Vitals = HUD->GetVitalsWidget();
            auto* Outcome = HUD->GetOutcomeWidget();
            auto* Retry = Outcome ? Outcome->GetRetryButton() : nullptr;
            const bool bAuthoredRetry = Vitals && Vitals->IsInViewport() && Outcome && Outcome->IsInViewport()
                && Outcome->GetClass() != UGirlSaviorCombatOutcomeWidget::StaticClass()
                && Retry && Retry->IsVisible() && Retry->GetIsEnabled() && Retry->HasUserFocus(PC);
            if (!bAuthoredRetry)
            {
                UE_LOG(LogTemp, Display,
                    TEXT("HUD recovery PIE authoredRetry=0 vitals=%d outcome=%s attached=%d visibleButton=%d enabled=%d focused=%d panel=%d"),
                    Vitals && Vitals->IsInViewport(), *GetNameSafe(Outcome ? Outcome->GetClass() : nullptr),
                    Outcome && Outcome->IsInViewport(), Retry && Retry->IsVisible(), Retry && Retry->GetIsEnabled(),
                    Retry && Retry->HasUserFocus(PC), Outcome && Outcome->IsOutcomePanelVisible());
                return;
            }
            UClass* VitalsClass = Vitals->GetClass();
            // The transient class has no instances or persisted asset. Only its abstract admission is exercised.
            UClass* AbstractOutcome = NewObject<UClass>();
            AbstractOutcome->SetSuperStruct(UGirlSaviorCombatOutcomeWidget::StaticClass());
            AbstractOutcome->ClassFlags |= CLASS_Abstract;
            HUD->ConfigurePresentation(Encounter, VitalsClass, AbstractOutcome);
            Outcome = HUD->GetOutcomeWidget();
            Retry = Outcome ? Outcome->GetRetryButton() : nullptr;
            const bool bNativeRetry = Outcome && Outcome->IsInViewport()
                && Outcome->GetClass() == UGirlSaviorCombatOutcomeWidget::StaticClass()
                && HUD->GetVitalsWidget() && HUD->GetVitalsWidget()->GetClass() == VitalsClass
                && Retry && Retry->IsVisible() && Retry->GetIsEnabled() && Retry->HasUserFocus(PC);
            const FText RetryLabel = bNativeRetry ? Outcome->GetDisplayedActionLabel() : FText::GetEmpty();
            if (bNativeRetry)
            {
                Retry->OnClicked.Broadcast();
            }
            const bool bQuit = bNativeRetry && Encounter.IsSettlementRejected() && Outcome->IsInViewport()
                && !Outcome->GetDisplayedActionLabel().IsEmpty() && !RetryLabel.EqualTo(Outcome->GetDisplayedActionLabel())
                && Retry->IsVisible() && Retry->GetIsEnabled() && Retry->HasUserFocus(PC);
            UE_LOG(LogTemp, Display, TEXT("HUD recovery PIE authoredRetry=%d nativeRetry=%d quit=%d"), bAuthoredRetry, bNativeRetry, bQuit);
        }
    }
};

static FAutoConsoleCommandWithWorldAndArgs VerifyHUDRecovery(TEXT("GirlSavior.TestHUDRecovery"),
    TEXT("Exercise paused viewport recovery in a disposable CombatPrototypeRoute PIE session (Begin or Verify)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FGirlSaviorHUDRecoveryPIEProbe::Run));

#endif
