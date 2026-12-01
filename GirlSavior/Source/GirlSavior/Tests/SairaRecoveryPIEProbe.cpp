#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportTypes.h"

struct FGirlSaviorSairaRecoveryPIEProbe
{
    static constexpr TCHAR DetachedTag[] = TEXT("SairaRecoveryDetachedPawn");

    static bool SetUp(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorPlayerController& Controller,
        AGirlSaviorCharacter& Original, float InitialBarrier)
    {
        if (Encounter.SupportRun || Encounter.GetRunState() != EGirlSaviorRunState::Active)
        {
            return false;
        }
        const auto* Saira = LoadObject<UGirlSaviorHeroineDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Camp/DA_Heroine_Saira.DA_Heroine_Saira"));
        if (!Saira)
        {
            return false;
        }
        FGirlSaviorResolvedSupportSlot Slot;
        Slot.SlotIndex = 0;
        Slot.Heroine = Saira;
        Slot.ActiveAbility = Saira->ActiveAbility.Get();
        Slot.PassiveAbility = Saira->PassiveAbility.Get();
        const TArray<FGirlSaviorResolvedSupportSlot> Slots{Slot};
        auto* Run = NewObject<UGirlSaviorSupportRun>(&Encounter);
        FText Error;
        if (!Run->ConfigureSlots(Slots, Error))
        {
            UE_LOG(LogTemp, Error, TEXT("9B PIE cannot configure Saira: %s"), *Error.ToString());
            return false;
        }

        UWorld* World = Encounter.GetWorld();
        const FTransform Transform = Original.GetActorTransform();
        auto* Hero = World->SpawnActorDeferred<AGirlSaviorCharacter>(Original.GetClass(), Transform,
            nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Hero)
        {
            return false;
        }
        const bool bVitalsReady = Hero->GetDamageReceiver()->InitializeVitals(
            FGirlSaviorVitals{100.f, InitialBarrier}, EGirlSaviorFaction::Hero);
        Hero->FinishSpawning(Transform);
        if (!bVitalsReady)
        {
            Hero->Destroy();
            return false;
        }

        Encounter.CancelReservation(TEXT("saira-recovery-probe"));
        Encounter.bWavesEnabled = false;
        for (auto* Enemy : Encounter.GetLivingEnemies())
        {
            Enemy->Destroy();
        }
        Encounter.SupportRun = Run;
        Run->OnChanged.AddWeakLambda(&Encounter, [&Encounter] { Encounter.OnSupportChanged.Broadcast(); });
        Run->OnCue.AddWeakLambda(&Encounter, [&Encounter](const FGirlSaviorSupportCue& Cue)
        {
            UE_LOG(LogTemp, Display, TEXT("9B cue kind=%d t=%.6f value=%.4f"), static_cast<int32>(Cue.Kind),
                Encounter.GetWorld()->GetTimeSeconds(), Cue.Value);
            Encounter.OnSupportCue.Broadcast(Cue);
        });
        Original.SetActorEnableCollision(false);
        Controller.Possess(Hero);
        return Controller.GetPawn() == Hero;
    }

    static void Sample(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorPlayerController& Controller, const FString& Label)
    {
        auto* World = Encounter.GetWorld();
        auto* Hero = Encounter.GetHero();
        const auto* Room = Hero ? Encounter.FindRoomAt(Hero->GetActorLocation()) : nullptr;
        const auto* Run = Encounter.GetSupportRun();
        const auto Deadline = Run ? Run->GetBarrierRechargeEndsAt() : TOptional<double>();
        const auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller.GetHUD());
        const auto* Widget = HUD ? HUD->GetVitalsWidget() : nullptr;
        TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenters(World);
        const auto* Presenter = Presenters ? *Presenters : nullptr;
        const auto* Receiver = Hero ? Hero->GetDamageReceiver() : nullptr;
        if (!Receiver)
        {
            for (TActorIterator<AGirlSaviorCharacter> It(World); It; ++It)
            {
                if (It->ActorHasTag(DetachedTag))
                {
                    Receiver = It->GetDamageReceiver();
                    break;
                }
            }
        }
        UE_LOG(LogTemp, Display, TEXT("9B sample %s t=%.6f room=%s paused=%d pawn=%d hp=%.4f")
            TEXT(" support=%.4f total=%.4f cap=%.4f deadline=%.6f hud=%s drawn=%d visible=%d")
            TEXT(" ring=%d depleted=%d lastAbsorption=%.6f lastRefill=%.6f text=\"%s\" seal=\"%s\""),
            *Label, World->GetTimeSeconds(), Room ? *Room->RoomId.ToString() : TEXT("-"), World->IsPaused(),
            Hero != nullptr, Receiver ? Receiver->GetHealth() : 0.,
            Receiver ? Receiver->GetSupportBarrier() : 0., Receiver ? Receiver->GetBarrier() : 0.,
            Receiver ? Receiver->GetSupportBarrierCapacity() : 0., Deadline.Get(0.),
            *GetNameSafe(Widget ? Widget->GetClass() : nullptr),
            Widget && Widget->IsInViewport() && Widget->IsVisible(), Widget && Widget->IsBarrierRechargeVisible(),
            Presenter && Presenter->BarrierVisual.IsValid(), Presenter && Presenter->bDepletedBarrierVisual,
            Presenter ? Presenter->LastBarrierChangeAt : -1., Presenter ? Presenter->BarrierRefilledAt : -1.,
            Widget ? *Widget->GetDisplayedBarrierRechargeText().ToString() : TEXT(""),
            Widget ? *Widget->GetDisplayedSupportReadiness(0).ToString() : TEXT(""));
    }

    static void Run(const TArray<FString>& Args, UWorld* World)
    {
        if (!World || World->WorldType != EWorldType::PIE || Args.IsEmpty()
            || !World->GetPackage()->GetName().EndsWith(TEXT("CombatPrototypeRoute")))
        {
            return;
        }
        auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
        TActorIterator<AGirlSaviorCombatEncounter> It(World);
        if (!Controller || !It)
        {
            return;
        }
        auto& Encounter = **It;
        auto* Hero = Encounter.GetHero();
        const FString& Action = Args[0];
        if (Action == TEXT("Setup") && Hero && Args.Num() == 2)
        {
            if (!SetUp(Encounter, *Controller, *Hero, FCString::Atof(*Args[1])))
            {
                UE_LOG(LogTemp, Error, TEXT("9B PIE setup failed."));
            }
        }
        else if (Action == TEXT("Sample") && Args.Num() == 2)
        {
            Sample(Encounter, *Controller, Args[1]);
        }
        else if (Action == TEXT("Hit") && Hero && Args.Num() == 2)
        {
            FGirlSaviorDamageSpec Hit;
            Hit.Delivery = EGirlSaviorDamageDelivery::Area;
            Hit.SourceFaction = EGirlSaviorFaction::Enemy;
            Hit.SourceId = TEXT("SairaRecoveryFixture");
            Hit.Physical = FCString::Atof(*Args[1]);
            Hit.Origin = Hero->GetActorLocation();
            const auto Result = Hero->GetDamageReceiver()->ResolveDamage(Hit);
            UE_LOG(LogTemp, Display, TEXT("9B hit t=%.6f hpLoss=%.4f barrierLoss=%.4f supportLoss=%.4f"),
                World->GetTimeSeconds(), Result.HealthLost, Result.BarrierLost, Result.SupportBarrierLost);
        }
        else if (Action == TEXT("NextRoom") && Hero && Encounter.Rooms.IsValidIndex(1))
        {
            FVector Target = Encounter.Rooms[1]->Volume->GetComponentLocation();
            Target.Z = Hero->GetActorLocation().Z;
            Hero->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
        }
        else if (Action == TEXT("Detach") && Hero)
        {
            Hero->Tags.AddUnique(DetachedTag);
            Controller->UnPossess();
        }
        else if (Action == TEXT("Reattach") && !Controller->GetPawn())
        {
            for (TActorIterator<AGirlSaviorCharacter> Pawns(World); Pawns; ++Pawns)
            {
                if (Pawns->Tags.Remove(DetachedTag) > 0)
                {
                    Controller->Possess(*Pawns);
                    break;
                }
            }
        }
        else if (Action == TEXT("PauseExtraction") && Encounter.SupportRun && !World->IsPaused()
            && Encounter.GetRunState() == EGirlSaviorRunState::Active)
        {
            // Exercise the recoverable presentation boundary without touching campaign storage.
            if (UGameplayStatics::SetGamePaused(World, true))
            {
                Encounter.bOwnsExtractionPause = true;
                Encounter.RunState = EGirlSaviorRunState::ExtractionSavePending;
                Encounter.SupportRun->SetSuspended(true);
                Encounter.OnRunStateChanged.Broadcast(Encounter.RunState);
            }
        }
        else if (Action == TEXT("ResumeExtraction") && Encounter.bOwnsExtractionPause
            && Encounter.GetRunState() == EGirlSaviorRunState::ExtractionSavePending)
        {
            Encounter.ReleaseExtractionPause();
            Encounter.RunState = EGirlSaviorRunState::Active;
            Encounter.SupportRun->SetSuspended(false);
            Encounter.OnRunStateChanged.Broadcast(Encounter.RunState);
        }
        else if (Action == TEXT("Exit") && Hero && IsValid(Encounter.ExitVolume))
        {
            FVector Target = Encounter.ExitVolume->GetComponentLocation();
            Target.Z = Hero->GetActorLocation().Z;
            Hero->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
        }
    }
};

static FAutoConsoleCommandWithWorldAndArgs SairaRecoveryProbe(TEXT("GirlSavior.TestSairaRecovery"),
    TEXT("Observe Saira's real receiver and HUD in a disposable CombatPrototypeRoute PIE session."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FGirlSaviorSairaRecoveryPIEProbe::Run));

#endif
