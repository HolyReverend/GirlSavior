#if !UE_BUILD_SHIPPING

#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Weapons/GirlSaviorFirearm.h"

namespace GirlSavior::ShieldbearerTest
{
// Drive the actual weapon and movement in the opt-in maps without taking desktop input.
struct FWalk
{
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<UGirlSaviorFirearm> Pistol;
    TWeakObjectPtr<UInputAction> MoveAction;
    bool bFiredAtGuard = false;
    bool bDashed = false;
    bool bOpened = false;
    bool bFiredAtBody = false;
    bool bFiredInRecovery = false;
    bool bReturned = false;
    double NextShot = 0.;
    double NextLog = 0.;

    void Walk(AGirlSaviorCharacter& Hero, const FVector& Direction)
    {
        const auto* Player = Cast<APlayerController>(Hero.GetController());
        const auto* Camera = Player ? Cast<AGirlSaviorPlayerCameraManager>(Player->PlayerCameraManager) : nullptr;
        auto* Input = Player ? Cast<UEnhancedPlayerInput>(Player->PlayerInput) : nullptr;
        if (!MoveAction.IsValid())
        {
            MoveAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        }
        if (Camera && Input && MoveAction.IsValid())
        {
            const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
                FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
            Input->InjectInputForAction(MoveAction.Get(), FInputActionValue(Intent));
        }
    }

    bool Tick(float)
    {
        auto* Scene = World.Get();
        if (!Scene || Scene->GetTimeSeconds() > 12.) { return false; }
        AGirlSaviorEnemyCharacter* Guard = nullptr;
        for (TActorIterator<AGirlSaviorEnemyCharacter> It(Scene); It; ++It)
        {
            if (It->Definition && It->Definition->Role == EGirlSaviorEnemyRole::Shieldbearer)
            {
                Guard = *It;
                break;
            }
        }
        auto* Encounter = Guard ? Guard->Encounter.Get() : nullptr;
        auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
        if (!Hero) { return true; }
        const FVector Delta = Guard->GetActorLocation() - Hero->GetActorLocation();
        const FVector Direction = Delta.GetSafeNormal2D();
        const double Distance = Delta.Size2D();
        auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
        const double Now = Scene->GetTimeSeconds();
        if (Encounter->GetRunState() == EGirlSaviorRunState::Waiting)
        {
            Walk(*Hero, Direction);
            return true;
        }
        if (Encounter->GetRunState() != EGirlSaviorRunState::Active) { return false; }
        auto* Fire = Hero->GetFireComponent();
        if (!Pistol.IsValid())
        {
            const auto* Row = Fire->GetConfiguredWeaponDefinition();
            if (!Row || Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot()) != TEXT("Pistol")) { return false; }
            Pistol = NewObject<UGirlSaviorFirearm>(Hero, Row->FirearmClass);
            Pistol->Initialize(TEXT("Pistol"), *Row, 75);
        }
        const bool bRaised = Guard->IsShieldRaised();
        const auto Phase = Guard->GetAttackComponent()->GetAttackPhase();
        if (!bDashed && bRaised && Distance <= 545. && Distance > 380.)
        {
            bDashed = Movement->TryStartDash(Direction);
        }
        if (Phase == EGirlSaviorEnemyAttackPhase::Preparation)
        {
            bOpened = true;
            if (Distance < 300.) { Walk(*Hero, -Direction); }
        }
        if (bOpened && bRaised) { bReturned = true; }
        const bool bGuardShot = bRaised && !bFiredAtGuard && Distance < 850.;
        const bool bBodyShot = !bRaised && !bFiredAtBody && bOpened && !Movement->IsDashing();
        const bool bRecoveryShot = Phase == EGirlSaviorEnemyAttackPhase::Recovery && !bFiredInRecovery;
        const bool bReturnShot = bReturned && bRaised && bFiredAtBody;
        if ((bGuardShot || bBodyShot || bRecoveryShot || bReturnShot) && Now >= NextShot)
        {
            FGirlSaviorWeaponShotCue Cue;
            if (Pistol->TryFire({Hero, Encounter, Hero->GetActorLocation(), Direction, Now}, Cue))
            {
                Fire->OnWeaponShot.Broadcast(Cue);
                bFiredAtGuard |= bGuardShot;
                bFiredAtBody |= bBodyShot;
                bFiredInRecovery |= bRecoveryShot;
                NextShot = bReturnShot ? 15. : Now + 1. / Fire->GetEffectiveShotsPerSecond();
                UE_LOG(LogTemp, Display, TEXT("Guard75 pistol t=%.3f distance=%.1f raised=%d"), Now, Distance, bRaised);
            }
        }
        if (Now >= NextLog)
        {
            UE_LOG(LogTemp, Display, TEXT("Guard75 t=%.3f distance=%.1f phase=%d cooldown=%.2f hp=%.1f hero=%.1f"),
                Now, Distance, int32(Phase), Movement->GetDashCooldownRemaining(), Guard->GetDamageReceiver()->GetHealth(),
                Hero->GetDamageReceiver()->GetHealth());
            NextLog = Now + .1;
        }
        return true;
    }
};

FAutoConsoleCommandWithWorldAndArgs WalkCommand(TEXT("GirlSavior.TestShieldbearer"),
    TEXT("Exercise the Shieldbearer test maps with a starter pistol."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
    {
        if (World && World->IsGameWorld() && World->GetMapName().Contains(TEXT("Shieldbearer")))
        {
            auto Walk = MakeShared<FWalk>();
            Walk->World = World;
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
                [Walk](float Delta) { return Walk->Tick(Delta); }));
        }
    }));
}
#endif
