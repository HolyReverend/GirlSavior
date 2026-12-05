#if WITH_EDITOR

#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Components/Button.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionFixtureGate.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "SceneView.h"
#include "Slate/SceneViewport.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Weapons/GirlSaviorFirearm.h"
#include "Widgets/SViewport.h"

namespace
{
void RunBarrierVolley(UWorld& World, AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero)
{
    TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenters(&World);
    auto* Presenter = Presenters ? *Presenters : nullptr;
    const auto* Fire = Hero.GetFireComponent();
    const auto* Weapon = Fire->GetConfiguredWeaponDefinition();
    const FName WeaponId = Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot());
    if (!Presenter || !Weapon || WeaponId != TEXT("Shotgun") || Weapon->ProjectileCount != 5)
    {
        UE_LOG(LogTemp, Warning, TEXT("7C BARRIER VOLLEY FAIL: requires an active presenter and the equipped five-pellet Shotgun."));
        return;
    }

    constexpr float TargetDistanceCm = 100.f;
    const FVector Origin = Hero.GetActorLocation();
    const FVector Direction = Hero.GetActorForwardVector().GetSafeNormal2D();
    const FTransform TargetTransform(Direction.Rotation(), Origin + Direction * TargetDistanceCm);
    if (Encounter.CrossesSafeArea(Origin, TargetTransform.GetLocation(), Weapon->ProjectileRadius))
    {
        UE_LOG(LogTemp, Warning, TEXT("7C BARRIER VOLLEY FAIL: stand outside the safe area facing open space."));
        return;
    }
    auto* Target = World.SpawnActorDeferred<AGirlSaviorEnemyCharacter>(AGirlSaviorEnemyCharacter::StaticClass(),
        TargetTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Target)
    {
        UE_LOG(LogTemp, Warning, TEXT("7C BARRIER VOLLEY FAIL: fixture target could not spawn."));
        return;
    }
    Target->AutoPossessAI = EAutoPossessAI::Disabled;
    Target->Definition = NewObject<UGirlSaviorEnemyDefinition>(Target);
    Target->FinishSpawning(TargetTransform);
    auto* Receiver = Target->GetDamageReceiver();
    FGirlSaviorVitals Vitals;
    Vitals.InitialBarrier = Weapon->DamagePerProjectile * 2.f;
    Vitals.MaxHealth = Weapon->DamagePerProjectile * 2.5f;
    if (!Receiver->InitializeVitals(Vitals, EGirlSaviorFaction::Enemy))
    {
        Target->Destroy();
        UE_LOG(LogTemp, Warning, TEXT("7C BARRIER VOLLEY FAIL: fixture vitals could not initialize."));
        return;
    }
    // Bind the live presenter's damage listener without adding opposition to the run.
    Encounter.OnEnemyRegistered.Broadcast(Target);

    using ECue = EGirlSaviorFeedbackCue;
    const ECue Cues[] = {ECue::BarrierSustain, ECue::BarrierBreak, ECue::HealthHit, ECue::EnemyDeath};
    const int32 ExpectedCueDeltas[][UE_ARRAY_COUNT(Cues)] = {
        {1, 0, 0, 0}, {1, 1, 0, 0}, {1, 1, 1, 0}, {1, 1, 1, 0}, {1, 1, 1, 1}
    };
    int32 InitialCueCounts[UE_ARRAY_COUNT(Cues)];
    for (int32 CueIndex = 0; CueIndex < UE_ARRAY_COUNT(Cues); ++CueIndex)
    {
        InitialCueCounts[CueIndex] = Presenter->GetCueCount(Cues[CueIndex]);
    }

    FGirlSaviorProjectileLaunch Launch;
    Launch.Radius = Weapon->ProjectileRadius;
    Launch.Speed = Weapon->ProjectileSpeed;
    Launch.MaxDistance = Weapon->MaxDistance;
    Launch.bApplyDamageFalloff = true;
    Launch.FullDamageDistance = Weapon->FullDamageDistance;
    Launch.Damage.Physical = Weapon->DamagePerProjectile;
    Launch.Damage.Cause = Weapon->DamageCause;
    Launch.Damage.SourceFaction = EGirlSaviorFaction::Hero;
    Launch.Damage.WeaponId = WeaponId;
    Launch.Damage.ShotGroupId = Encounter.AllocateAttackId();
    Launch.Damage.Instigator = &Hero;
    Launch.Damage.Origin = Origin;

    const int32 LiveBefore = Encounter.GetLiveProjectileCount();
    bool bPassed = true;
    for (int32 PelletIndex = 0; PelletIndex < UE_ARRAY_COUNT(ExpectedCueDeltas); ++PelletIndex)
    {
        const float SpreadDegrees = (PelletIndex - 2) * Weapon->PelletStepDegrees;
        const FVector PelletDirection = Direction.RotateAngleAxis(SpreadDegrees, FVector::UpVector);
        Launch.Damage.AttackId = Encounter.AllocateAttackId();
        const double VitalsBefore = Receiver->GetBarrier() + Receiver->GetHealth();
        auto* Pellet = AGirlSaviorTestProjectile::SpawnCombatProjectile(World, Weapon->ProjectileClass,
            &Hero, PelletDirection, Launch, Encounter);
        if (IsValid(Pellet))
        {
            // Advance real collision before spawning the next pellet so contact order is deterministic.
            Pellet->Tick(TargetDistanceCm * 1.5f / Launch.Speed);
            if (IsValid(Pellet))
            {
                Pellet->Destroy();
            }
        }

        int32 CueDeltas[UE_ARRAY_COUNT(Cues)];
        bool bPelletPassed = Receiver->GetBarrier() + Receiver->GetHealth() < VitalsBefore;
        for (int32 CueIndex = 0; CueIndex < UE_ARRAY_COUNT(Cues); ++CueIndex)
        {
            CueDeltas[CueIndex] = Presenter->GetCueCount(Cues[CueIndex]) - InitialCueCounts[CueIndex];
            bPelletPassed &= CueDeltas[CueIndex] == ExpectedCueDeltas[PelletIndex][CueIndex];
        }
        bPassed &= bPelletPassed;
        UE_LOG(LogTemp, Display, TEXT("7C pellet=%d %s barrier=%.1f health=%.1f cumulative sustain=%d break=%d body=%d death=%d"),
            PelletIndex + 1, bPelletPassed ? TEXT("PASS") : TEXT("FAIL"), Receiver->GetBarrier(), Receiver->GetHealth(),
            CueDeltas[0], CueDeltas[1], CueDeltas[2], CueDeltas[3]);
    }
    bPassed &= !Receiver->IsAlive() && Encounter.GetLiveProjectileCount() == LiveBefore;
    Target->Destroy();
    UE_LOG(LogTemp, Display, TEXT("7C BARRIER VOLLEY %s group=%lld"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), Launch.Damage.ShotGroupId);
}

// Drive real combat services in PIE with deterministic stimuli for the presentation checks.
void RunFeedbackFixture(const TArray<FString>& Args, UWorld* World)
{
    if (!World || World->WorldType != EWorldType::PIE || Args.IsEmpty())
    {
        return;
    }
    const FString& Action = Args[0];
    if (Action == TEXT("GateKey"))
    {
        const TActorIterator<AGirlSaviorRoomConnectionFixtureGate> FixtureGates(World);
        if (!FixtureGates || Args.Num() != 2 || (Args[1] != TEXT("Down") && Args[1] != TEXT("Up")))
        {
            return;
        }

        APlayerController* Controller = World->GetFirstPlayerController();
        const ULocalPlayer* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
        UGameViewportClient* Client = Player ? Player->ViewportClient.Get() : nullptr;
        if (FViewport* Viewport = Client ? Client->Viewport : nullptr)
        {
            const EInputEvent Event = Args[1] == TEXT("Down") ? IE_Pressed : IE_Released;
            Controller->InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, EKeys::G,
                Event, FPlatformTime::Cycles64()));
        }
        return;
    }

    TActorIterator<AGirlSaviorCombatEncounter> Encounters(World);
    AGirlSaviorCombatEncounter* Encounter = Encounters ? *Encounters : nullptr;
    auto* Hero = Encounter && (Encounter->HasFeedbackPresenter() || Action == TEXT("Slot"))
        ? Encounter->GetHero() : nullptr;
    auto* Controller = Hero ? Cast<AGirlSaviorPlayerController>(Hero->GetController()) : nullptr;
    if (!Controller)
    {
        return;
    }
    const auto* Player = Controller->GetLocalPlayer();
    UGameViewportClient* Client = Player ? Player->ViewportClient.Get() : nullptr;
    FViewport* Viewport = Client ? Client->Viewport : nullptr;
    if (Action == TEXT("Viewport") && Client && Args.Num() == 3)
    {
        if (auto* Scene = Client->GetGameViewport())
        {
            Scene->SetFixedViewportSize(FCString::Atoi(*Args[1]), FCString::Atoi(*Args[2]));
        }
        return;
    }
    if (Action == TEXT("Focus") && Client && FSlateApplication::IsInitialized())
    {
        if (Args.Num() == 2 && (Args[1] == TEXT("Background") || Args[1] == TEXT("Foreground")))
        {
            Controller->SetAllowBackgroundViewportInputForTest(Args[1] == TEXT("Background"));
        }
        if (const auto Widget = Client->GetGameViewportWidget())
        {
            FSlateApplication::Get().SetAllUserFocus(Widget, EFocusCause::SetDirectly);
        }
        UE_LOG(LogTemp, Display, TEXT("CP4 input available=%d focus=%d foreground=%d"),
            Controller->CanUseGameplayInput(), Viewport && Viewport->HasFocus(), Viewport && Viewport->IsForegroundWindow());
        return;
    }
    if (Action == TEXT("MeasureView") && Player && Viewport)
    {
        FSceneViewProjectionData Projection;
        if (Player->GetProjectionData(Viewport, Projection))
        {
            const FIntRect& Rect = Projection.GetConstrainedViewRect();
            UE_LOG(LogTemp, Display, TEXT("CP4 constrained view %dx%d."), Rect.Width(), Rect.Height());
        }
        return;
    }
    if (Action == TEXT("Retry"))
    {
        auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller->GetHUD());
        if (HUD && HUD->GetOutcomeWidget() && HUD->GetOutcomeWidget()->IsOutcomePanelVisible())
        {
            auto* Retry = HUD->GetOutcomeWidget()->GetRetryButton();
            if (Retry && Retry->HasUserFocus(Controller))
            {
                UE_LOG(LogTemp, Display, TEXT("CP4 Retry button owns the player's focus."));
                Retry->OnClicked.Broadcast();
            }
        }
        return;
    }
    if (Action == TEXT("Aim") && Args.Num() == 3)
    {
        FVector2D Pixel;
        if (Controller->ProjectWorldLocationToScreen(FVector(FCString::Atod(*Args[1]), FCString::Atod(*Args[2]),
            Hero->GetActorLocation().Z), Pixel))
        {
            Controller->SetMouseLocation(FMath::RoundToInt(Pixel.X), FMath::RoundToInt(Pixel.Y));
        }
        return;
    }
    if (Action == TEXT("WalkWorld") && Args.Num() == 3)
    {
        const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager);
        auto* Input = Cast<UEnhancedPlayerInput>(Controller->PlayerInput);
        const auto* MoveAction = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        if (Camera && Input && MoveAction)
        {
            const FVector Direction = FVector(FCString::Atod(*Args[1]), FCString::Atod(*Args[2]), 0).GetSafeNormal2D();
            const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
                FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
            Input->InjectInputForAction(MoveAction, FInputActionValue(Intent));
        }
        return;
    }
    static const TMap<FString, FKey> MappedTestKeys = {
        {TEXT("Fire"), EKeys::LeftMouseButton}, {TEXT("Move"), EKeys::D},
        {TEXT("Interact"), EKeys::E}, {TEXT("DashKey"), EKeys::LeftShift}, {TEXT("PauseKey"), EKeys::Escape}
    };
    if (const FKey* Key = MappedTestKeys.Find(Action); Key && Args.Num() == 2 && Viewport)
    {
        const EInputEvent Event = Args[1] == TEXT("Down") ? IE_Pressed : IE_Released;
        Controller->InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, *Key,
            Event, FPlatformTime::Cycles64()));
        return;
    }
    if (Action == TEXT("Slot") && Args.Num() == 3 && Viewport)
    {
        const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three};
        const int32 Index = FCString::Atoi(*Args[1]) - 1;
        if (Index >= 0 && Index < UE_ARRAY_COUNT(Keys))
        {
            const EInputEvent Event = Args[2] == TEXT("Down") ? IE_Pressed : IE_Released;
            Controller->InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, Keys[Index],
                Event, FPlatformTime::Cycles64()));
        }
        return;
    }
    if (Encounter->GetRunState() != EGirlSaviorRunState::Active)
    {
        return;
    }
    if (Action == TEXT("BarrierVolley"))
    {
        RunBarrierVolley(*World, *Encounter, *Hero);
        return;
    }
    if (Action == TEXT("VolleyWall"))
    {
        const TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenters(World);
        auto* Presenter = Presenters ? *Presenters : nullptr;
        auto* Fire = Hero->GetFireComponent();
        const auto* Weapon = Fire->GetConfiguredWeaponDefinition();
        if (!Presenter || !Weapon)
        {
            return;
        }
        // Force five synchronous spawn-time contacts with the same temporary blocker.
        auto* Blocker = World->SpawnActor<AActor>();
        if (!Blocker)
        {
            return;
        }
        auto* Box = NewObject<UBoxComponent>(Blocker);
        Blocker->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(22));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionObjectType(ECC_WorldDynamic);
        Box->SetCollisionResponseToAllChannels(ECR_Block);
        Box->SetGenerateOverlapEvents(false);
        Box->SetWorldLocation(Hero->GetActorLocation());
        Box->RegisterComponent();
        const int32 GeometryBefore = Presenter->GetCueCount(EGirlSaviorFeedbackCue::Geometry);
        const int32 LiveBefore = Encounter->GetLiveProjectileCount();
        const int64 GroupId = Encounter->AllocateAttackId();
        FGirlSaviorProjectileLaunch Launch;
        Launch.Radius = Weapon->ProjectileRadius;
        Launch.Speed = Weapon->ProjectileSpeed;
        Launch.MaxDistance = Weapon->MaxDistance;
        Launch.Damage.Physical = Weapon->DamagePerProjectile;
        Launch.Damage.SourceFaction = EGirlSaviorFaction::Hero;
        Launch.Damage.WeaponId = Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot());
        Launch.Damage.ShotGroupId = GroupId;
        Launch.Damage.Instigator = Hero;
        Launch.Damage.Origin = Hero->GetActorLocation();
        int32 Count = 0;
        for (const float Angle : {-12.f, -6.f, 0.f, 6.f, 12.f})
        {
            Launch.Damage.AttackId = Encounter->AllocateAttackId();
            const auto Direction = FVector::ForwardVector.RotateAngleAxis(Angle, FVector::UpVector);
            Count += AGirlSaviorTestProjectile::SpawnCombatProjectile(*World, Weapon->ProjectileClass,
                Hero, Direction, Launch, *Encounter) != nullptr;
        }
        const int32 Geometry = Presenter->GetCueCount(EGirlSaviorFeedbackCue::Geometry) - GeometryBefore;
        const bool bPassed = Count == 5 && Geometry == 1 && Encounter->GetLiveProjectileCount() == LiveBefore;
        UE_LOG(LogTemp, Display, TEXT("W4 VOLLEY %s projectiles=%d geometry=%d"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Count, Geometry);
        Blocker->Destroy();
        return;
    }
    if (Action == TEXT("Hit") || Action == TEXT("Dash"))
    {
        const bool bDash = Action == TEXT("Dash");
        if (bDash && !CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement())
            ->TryStartDash(FVector::ForwardVector))
        {
            UE_LOG(LogTemp, Display, TEXT("CP4 dash could not start (input=%d)."), Controller->CanUseGameplayInput());
            return;
        }
        FGirlSaviorDamageSpec Spec;
        Spec.SourceFaction = EGirlSaviorFaction::Enemy;
        Spec.SourceId = TEXT("CP4.PIE.Fixture");
        Spec.Delivery = bDash ? EGirlSaviorDamageDelivery::DirectProjectile : EGirlSaviorDamageDelivery::Area;
        Spec.Physical = bDash ? 7.f : Args.Num() == 2 ? FCString::Atof(*Args[1]) : 0.f;
        const auto Result = Hero->GetDamageReceiver()->ResolveDamage(Spec);
        UE_LOG(LogTemp, Display, TEXT("CP4 fixture damage result=%d health=%.1f barrier=%.1f."),
            static_cast<int32>(Result.Outcome), Result.HealthAfter, Result.BarrierAfter);
    }
    if (Action == TEXT("Shot") && Args.Num() == 3)
    {
        auto* Fire = Hero->GetFireComponent();
        const auto* Weapon = Fire->GetConfiguredWeaponDefinition();
        if (!Weapon)
        {
            return;
        }
        FGirlSaviorProjectileLaunch Launch;
        Launch.Radius = Weapon->ProjectileRadius;
        Launch.Speed = Weapon->ProjectileSpeed;
        Launch.MaxDistance = Weapon->MaxDistance;
        Launch.Damage.Physical = Weapon->DamagePerProjectile;
        Launch.Damage.Cause = Weapon->DamageCause;
        Launch.Damage.SourceFaction = EGirlSaviorFaction::Hero;
        Launch.Damage.SourceId = TEXT("CP4.PIE.Pistol");
        Launch.Damage.Instigator = Hero;
        Launch.Damage.AttackId = Encounter->AllocateAttackId();
        Launch.Damage.ShotGroupId = Launch.Damage.AttackId;
        Launch.Damage.WeaponId = Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot());
        Launch.Damage.Origin = Hero->GetActorLocation();
        const FVector Direction = FVector(FCString::Atod(*Args[1]), FCString::Atod(*Args[2]), 0).GetSafeNormal();
        if (AGirlSaviorTestProjectile::SpawnCombatProjectile(*World, Weapon->ProjectileClass, Hero, Direction, Launch, *Encounter))
        {
            Fire->OnWeaponShot.Broadcast({Launch.Damage.WeaponId, Launch.Damage.ShotGroupId,
                Launch.Damage.Origin, Direction, Weapon->Presentation});
        }
    }
}

FAutoConsoleCommandWithWorldAndArgs FeedbackFixtureCommand(TEXT("GirlSavior.TestFeedback"),
    TEXT("Combat PIE stimuli: Viewport W H, MeasureView, Focus [Background/Foreground], Aim X Y, Fire or Move or Interact or DashKey or PauseKey Down/Up, WalkWorld X Y, Slot N Down/Up, Hit N, Dash, Shot Dx Dy, VolleyWall, BarrierVolley, Retry. Room connection fixture: GateKey Down/Up."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunFeedbackFixture));
}

#endif
