#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "HAL/IConsoleManager.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportActiveEffects.h"
#include "Support/GirlSaviorSupportTypes.h"
#include "Weapons/GirlSaviorFirearm.h"

struct FGirlSaviorOffensiveSupportPIEProbe
{
    static const UGirlSaviorHeroineDefinition* LoadHeroine(const TCHAR* Name)
    {
        return LoadObject<UGirlSaviorHeroineDefinition>(nullptr,
            *FString::Printf(TEXT("/Game/Data/DataAssets/Camp/DA_Heroine_%s.DA_Heroine_%s"), Name, Name));
    }

    static void Run(const TArray<FString>& Args, UWorld* World)
    {
        if (!World || World->WorldType != EWorldType::PIE || Args.IsEmpty()
            || !World->GetPackage()->GetName().EndsWith(TEXT("CombatPrototypeRoute")))
        {
            return;
        }
        TActorIterator<AGirlSaviorCombatEncounter> Encounters(World);
        auto* Encounter = Encounters ? *Encounters : nullptr;
        auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
        auto* Controller = Hero ? Cast<AGirlSaviorPlayerController>(Hero->GetController()) : nullptr;
        if (!Controller || Encounter->GetRunState() != EGirlSaviorRunState::Active)
        {
            return;
        }
        const FString& Action = Args[0];
        auto* Fire = Hero->GetFireComponent();
        auto* Run = Encounter->SupportRun.Get();
        if (Action == TEXT("Observe") && Args.Num() == 2)
        {
            // A fresh PIE world is required because the probe replaces its disposable opposition.
            if (Run || Fire->OnWeaponShot.IsBoundToObject(Controller))
            {
                return;
            }
            const auto* Room = Encounter->GetPhysicalHeroRoom();
            if (!Room)
            {
                return;
            }
            Encounter->CancelReservation(TEXT("offensive-support-probe"));
            Encounter->bWavesEnabled = false;
            for (auto* Enemy : Encounter->GetLivingEnemies())
            {
                Enemy->Destroy();
            }
            const bool bTrace = Args[1] == TEXT("Trace");
            const bool bTurret = Args[1] == TEXT("Turret") || Args[1] == TEXT("Latest");
            const bool bIda = bTurret || Args[1] == TEXT("Ida");
            const FVector Origin = Hero->GetActorLocation();
            const auto SpawnTarget = [&](FName Label, FVector Offset, float MaxHealth, float Barrier)
            {
                const FTransform Transform(Origin + Offset);
                auto* Target = World->SpawnActorDeferred<AGirlSaviorEnemyCharacter>(
                    AGirlSaviorEnemyCharacter::StaticClass(), Transform, nullptr, nullptr,
                    ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                if (!Target)
                {
                    return false;
                }
                Target->AutoPossessAI = EAutoPossessAI::Disabled;
                Target->Definition = NewObject<UGirlSaviorEnemyDefinition>(Target);
                Target->Definition->Vitals.MaxHealth = MaxHealth;
                Target->Tags.Add(Label);
                Target->FinishSpawning(Transform);
                auto* TargetRoom = Encounter->FindRoomAt(Target->GetActorLocation());
                if (TargetRoom != Room || !Encounter->RegisterEnemy(*Target, TargetRoom, Room->RoomId, false, 0)
                    || (Barrier > 0.f && !Target->GetDamageReceiver()->InstallSupportBarrier(Barrier)))
                {
                    Target->Destroy();
                    return false;
                }
                // Register real collision and damage. Keep the target stationary for matched firing lanes.
                Encounter->ActivateRegisteredEnemy(*Target);
                Target->GetAttackComponent()->SetComponentTickEnabled(false);
                Target->GetCharacterMovement()->DisableMovement();
                return true;
            };
            const bool bTargetsReady = (!bTrace
                || (SpawnTarget(TEXT("SupportA"), FVector(220, 0, 0), 200.f, 0.f)
                    && SpawnTarget(TEXT("SupportB"), FVector(280, 60, 0), 200.f, 40.f)))
                && (!bTurret || SpawnTarget(TEXT("SupportA"), FVector(200, 0, 0), 100.f, 0.f));
            if (!bTargetsReady)
            {
                UE_LOG(LogTemp, Error, TEXT("9A PIE target lane is outside the combat room or registration failed."));
                return;
            }
            if (bTrace || bIda)
            {
                const auto* Heroine = LoadHeroine(bTrace ? TEXT("Liora") : TEXT("Ida"));
                if (!Heroine)
                {
                    UE_LOG(LogTemp, Error, TEXT("9A PIE heroine definition did not resolve."));
                    return;
                }
                FGirlSaviorResolvedSupportSlot Slot;
                Slot.SlotIndex = 0;
                Slot.Heroine = Heroine;
                Slot.ActiveAbility = Heroine->ActiveAbility.Get();
                Slot.PassiveAbility = Heroine->PassiveAbility.Get();
                const TArray<FGirlSaviorResolvedSupportSlot> Slots{Slot};
                Run = NewObject<UGirlSaviorSupportRun>(Encounter);
                FText Error;
                if (!Run->ConfigureSlots(Slots, Error) || !Run->Attach(*Hero, Error))
                {
                    UE_LOG(LogTemp, Error, TEXT("9A PIE support attach failed: %s"), *Error.ToString());
                    return;
                }
                Encounter->SupportRun = Run;
                Run->OnChanged.AddWeakLambda(Encounter, [Encounter] { Encounter->OnSupportChanged.Broadcast(); });
                Run->OnCue.AddWeakLambda(Encounter, [Encounter](const FGirlSaviorSupportCue& Cue)
                {
                    UE_LOG(LogTemp, Display, TEXT("9A cue t=%.6f kind=%d index=%d target=%s tags=%s"),
                        Encounter->GetWorld()->GetTimeSeconds(), static_cast<int32>(Cue.Kind), Cue.SegmentIndex,
                        *GetNameSafe(Cue.Target.Get()), Cue.Target.IsValid() && !Cue.Target->Tags.IsEmpty()
                            ? *Cue.Target->Tags.Last().ToString() : TEXT("-"));
                    Encounter->OnSupportCue.Broadcast(Cue);
                });
                if (Args[1] == TEXT("Latest"))
                {
                    CastChecked<UGirlSaviorActiveSupportRuntime>(Run->Effects.Last())->bTestLatestTurretCheckOnly = true;
                }
                Encounter->OnSupportChanged.Broadcast();
            }
            Fire->OnWeaponShot.AddWeakLambda(Controller, [Hero, Fire](const FGirlSaviorWeaponShotCue& Cue)
            {
                UE_LOG(LogTemp, Display, TEXT("9A shot t=%.6f weapon=%s group=%lld deadline=%.6f dashing=%d"),
                    Hero->GetWorld()->GetTimeSeconds(), *Cue.WeaponId.ToString(), Cue.ShotGroupId,
                    Fire->GetNextShotGameTime(),
                    CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement())->IsDashing());
            });
            UE_LOG(LogTemp, Display, TEXT("9A setup mode=%s origin=%s"), *Args[1], *Origin.ToString());
            return;
        }
        if (Run && (Action == TEXT("Suspend") || Action == TEXT("Resume")))
        {
            Run->SetSuspended(Action == TEXT("Suspend"));
            return;
        }
        if (Run && Action == TEXT("Close"))
        {
            Run->Detach();
            return;
        }
        if (Action == TEXT("TargetAway") || Action == TEXT("TargetBack"))
        {
            for (auto* Enemy : Encounter->GetLivingEnemies())
            {
                if (Enemy->ActorHasTag(TEXT("SupportA")))
                {
                    const double DeltaY = Action == TEXT("TargetAway") ? 1400. : -1400.;
                    Enemy->AddActorWorldOffset(FVector(0, DeltaY, 0), false, nullptr, ETeleportType::TeleportPhysics);
                }
            }
            return;
        }
        if (Action == TEXT("Snapshot") && Args.Num() == 2)
        {
            auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller->GetHUD());
            auto* Widget = HUD ? HUD->GetVitalsWidget() : nullptr;
            TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenters(World);
            const auto* Presenter = Presenters ? *Presenters : nullptr;
            const auto* Ability = Run && !Run->GetAbilities().IsEmpty() ? &Run->GetAbilities()[0] : nullptr;
            UE_LOG(LogTemp, Display, TEXT("9A snapshot %s t=%.6f slot=%d deadline=%.6f paused=%d hud=%d view=%d")
                TEXT(" rate=%.6f activated=%.6f activeUntil=%.6f readyAt=%.6f prop=%d slowSpawns=%d turretSpawns=%d"),
                *Args[1], World->GetTimeSeconds(), Fire->GetActiveWeaponSlot(), Fire->GetNextShotGameTime(),
                World->IsPaused(), Widget && Widget->IsInViewport() && Widget->IsVisible(), Encounter->bViewValid,
                Fire->GetEffectiveShotsPerSecond(), Ability ? Ability->LastActivatedAt : -1.,
                Ability ? Ability->ActiveEndsAt : 0., Ability ? Ability->CooldownEndsAt : 0.,
                Ability && Ability->TurretOrigin.IsSet(),
                Presenter ? Presenter->GetSupportVisualCount(EGirlSaviorSupportVisual::StaticTrace) : -1,
                Presenter ? Presenter->GetSupportVisualCount(EGirlSaviorSupportVisual::RuneTurret) : -1);
            for (auto* Enemy : Encounter->GetLivingEnemies())
            {
                if (Enemy->ActorHasTag(TEXT("SupportA")) || Enemy->ActorHasTag(TEXT("SupportB")))
                {
                    const auto* Receiver = Enemy->GetDamageReceiver();
                    UE_LOG(LogTemp, Display, TEXT("9A target %s %s hp=%.3f barrier=%.3f walk=%.3f"), *Args[1],
                        *Enemy->Tags.Last().ToString(), Receiver->GetHealth(), Receiver->GetBarrier(),
                        Enemy->GetCharacterMovement()->MaxWalkSpeed);
                }
            }
        }
    }
};

static FAutoConsoleCommandWithWorldAndArgs OffensiveSupportProbe(TEXT("GirlSavior.TestOffensiveSupport"),
    TEXT("Observe real offensive support in a disposable CombatPrototypeRoute PIE session."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FGirlSaviorOffensiveSupportPIEProbe::Run));

#endif
