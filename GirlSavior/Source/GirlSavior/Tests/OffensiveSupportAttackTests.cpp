#if WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Math/ScaleMatrix.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorOffensiveSupportAttackTest, "GirlSavior.Support.AttackPhaseTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorOffensiveSupportAttackTest::RunTest(const FString& Parameters)
{
    struct FAttackTiming
    {
        float ApproachSpeed = 0.f;
        double WarningStartsAt = 0.;
        double WarningLocksAt = 0.;
        double AttackStartsAt = 0.;
        double AttackDeadline = 0.;
        double FirstStepCm = 0.;
        double TotalTravelCm = 0.;
        double FlightSeconds = 0.;
        double RecoveryStartsAt = 0.;
        double RecoveryEndsAt = 0.;
    };
    const auto SampleAttack = [&](EGirlSaviorEnemyRole Role, bool bSlow, FAttackTiming& Timing)
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        if (!TestNotNull(TEXT("Attack comparison world"), World))
        {
            return false;
        }
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        ON_SCOPE_EXIT
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        };
        const FVector Origin(-100, 0, 88);
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(Origin, FRotator::ZeroRotator, Spawn);
        auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(Origin + FVector(450, 0, 0), FRotator::ZeroRotator, Spawn);
        auto* FloorActor = World->SpawnActor<AActor>();
        auto* Floor = NewObject<UBoxComponent>(FloorActor);
        FloorActor->SetRootComponent(Floor);
        Floor->InitBoxExtent(FVector(1600, 600, 10));
        Floor->SetCollisionObjectType(ECC_WorldStatic);
        Floor->SetCollisionResponseToAllChannels(ECR_Block);
        Floor->SetCollisionResponseToChannel(GirlSaviorCombatChannels::Occluder, ECR_Ignore);
        Floor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Floor->RegisterComponent();
        Floor->SetWorldLocation(FVector(0, 0, -10));
        Encounter->Hero = Hero;
        Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-3000, 0, 0), FRotator::ZeroRotator);
        Encounter->RunState = EGirlSaviorRunState::Active;
        Encounter->View.SetViewRectangle(FIntRect(0, 0, 1280, 720));
        Encounter->View.ViewRotationMatrix = FMatrix::Identity;
        Encounter->View.ProjectionMatrix = FScaleMatrix(FVector(0.0007, 0.0007, 0.0007));
        Encounter->ViewOrigin = FVector(0, 0, 400);
        Encounter->bViewValid = true;
        auto* Definition = NewObject<UGirlSaviorEnemyDefinition>(Enemy);
        Definition->Role = Role;
        Definition->Shooter.ProjectileClass = AGirlSaviorTestProjectile::StaticClass();
        Enemy->Definition = Definition;
        if (!TestTrue(TEXT("Register the matched enemy"), Encounter->RegisterEnemy(*Enemy, nullptr, NAME_None, false, 0)))
        {
            return false;
        }
        Encounter->ActivateRegisteredEnemy(*Enemy);
        auto& Attack = *Enemy->GetAttackComponent();
        auto* Movement = Enemy->GetCharacterMovement();
        Movement->SetMovementMode(MOVE_Walking);
        const bool bCharger = Role == EGirlSaviorEnemyRole::Charger;
        if (bCharger && bSlow)
        {
            Enemy->SetSupportWalkSpeedMultiplier(0.9f);
        }
        Timing.ApproachSpeed = Movement->GetMaxSpeed();
        TestEqual(TEXT("Walk speed uses the current support modifier"), Timing.ApproachSpeed,
            Definition->WalkSpeed * (bCharger && bSlow ? 0.9f : 1.f));
        if (!TestTrue(TEXT("Real attack admission opens the warning"), Attack.TryStartAttack(*Hero, 3.)))
        {
            return false;
        }
        Timing.WarningStartsAt = Attack.GetAttackCue().PhaseStart;
        Timing.WarningLocksAt = Attack.LockAt;
        Attack.UpdatePreparation(*Hero, Timing.WarningLocksAt);
        TestTrue(TEXT("Warning locks before commitment"), Attack.GetAttackCue().bLocked);
        Timing.AttackStartsAt = Attack.GetAttackCue().PhaseEnd;
        Attack.UpdatePreparation(*Hero, Timing.AttackStartsAt);
        // Move the hero aside after commitment so both samples observe full travel along the same locked ray.
        Hero->AddActorWorldOffset(FVector(0, 250, 0), false, nullptr, ETeleportType::TeleportPhysics);
        if (bCharger)
        {
            TestEqual(TEXT("Commit enters the active charge"), Attack.GetAttackPhase(), EGirlSaviorEnemyAttackPhase::Active);
            Timing.AttackDeadline = Attack.GetAttackCue().PhaseEnd;
            constexpr float StepSeconds = 0.0625f;
            Attack.AdvanceCharge(*Hero, Timing.AttackStartsAt + StepSeconds, StepSeconds);
            Timing.FirstStepCm = FVector::Dist2D(Origin, Enemy->GetActorLocation());
            Attack.AdvanceCharge(*Hero, Timing.AttackDeadline, 1.f);
            Timing.TotalTravelCm = FVector::Dist2D(Origin, Enemy->GetActorLocation());
            TestEqual(TEXT("Charge step follows the dedicated charge speed"), Timing.FirstStepCm,
                double(Definition->Charger.ChargeSpeed) * StepSeconds, 0.01);
            TestEqual(TEXT("Charge completes the full warned travel"), Timing.TotalTravelCm,
                double(Definition->Charger.MaxTravel), 0.01);
            TestEqual(TEXT("Walking resumes at its original or slowed speed"), Movement->GetMaxSpeed(), Timing.ApproachSpeed);
        }
        else
        {
            TActorIterator<AGirlSaviorTestProjectile> Projectiles(World);
            auto* Shot = Projectiles ? *Projectiles : nullptr;
            if (!TestNotNull(TEXT("Real Shooter commitment releases a projectile"), Shot))
            {
                return false;
            }
            Shot->DispatchBeginPlay();
            auto* ShotMovement = Shot->FindComponentByClass<UProjectileMovementComponent>();
            if (!TestNotNull(TEXT("Released shot has its movement component"), ShotMovement))
            {
                return false;
            }
            // This isolated world has not run InitializeActorsForPlay, which normally activates movement.
            ShotMovement->Activate(true);
            ShotMovement->SetComponentTickEnabled(false);
            if (bSlow)
            {
                Enemy->SetSupportWalkSpeedMultiplier(0.9f);
            }
            TestEqual(TEXT("Shooter walking can change after releasing the shot"), Movement->GetMaxSpeed(),
                Definition->WalkSpeed * (bSlow ? 0.9f : 1.f));
            const FVector ShotOrigin = Shot->GetActorLocation();
            constexpr float FirstFlightSeconds = 0.0625f;
            Shot->Tick(FirstFlightSeconds);
            Timing.FirstStepCm = FVector::Dist(ShotOrigin, Shot->GetActorLocation());
            const double RemainingCm = Shot->GetRangeRemaining();
            TestEqual(TEXT("Released shot uses authored projectile speed"), Timing.FirstStepCm,
                double(Definition->Shooter.ProjectileSpeed) * FirstFlightSeconds, 0.01);
            Timing.FlightSeconds = FirstFlightSeconds + RemainingCm / Definition->Shooter.ProjectileSpeed;
            const auto Handle = Shot->OnCompleted.AddLambda([&](AGirlSaviorTestProjectile* Ended,
                EGirlSaviorProjectileCompletion Reason)
            {
                TestEqual(TEXT("Unobstructed projectile expires at range"), Reason, EGirlSaviorProjectileCompletion::RangeExpired);
                Timing.TotalTravelCm = FVector::Dist(ShotOrigin, Ended->GetActorLocation());
            });
            Shot->Tick(float(RemainingCm / Definition->Shooter.ProjectileSpeed) + 0.01f);
            Shot->OnCompleted.Remove(Handle);
            TestEqual(TEXT("Released projectile covers the full range"), Timing.TotalTravelCm,
                double(Definition->Shooter.ProjectileRange), 0.01);
            TestEqual(TEXT("Released projectile completes and frees its slot"), Encounter->GetLiveProjectileCount(), 0);
            TestFalse(TEXT("No dangerous attack remains after flight"), Encounter->HasDangerousAttack());
        }
        TestEqual(TEXT("Attack enters recovery"), Attack.GetAttackPhase(), EGirlSaviorEnemyAttackPhase::Recovery);
        Timing.RecoveryStartsAt = Attack.GetAttackCue().PhaseStart;
        Timing.RecoveryEndsAt = Attack.GetAttackCue().PhaseEnd;
        AddInfo(FString::Printf(TEXT("Role=%d Slow=%d walk=%.2f start=%.6f lock=%.6f commit=%.6f deadline=%.6f step=%.2f travel=%.2f flight=%.6f recovery=%.6f..%.6f"),
            static_cast<int32>(Role), bSlow, Timing.ApproachSpeed, Timing.WarningStartsAt, Timing.WarningLocksAt,
            Timing.AttackStartsAt, Timing.AttackDeadline, Timing.FirstStepCm, Timing.TotalTravelCm, Timing.FlightSeconds,
            Timing.RecoveryStartsAt, Timing.RecoveryEndsAt));
        return true;
    };

    for (const auto Role : {EGirlSaviorEnemyRole::Charger, EGirlSaviorEnemyRole::Shooter})
    {
        FAttackTiming Control;
        FAttackTiming Slowed;
        if (!SampleAttack(Role, false, Control) || !SampleAttack(Role, true, Slowed))
        {
            return false;
        }
        TestEqual(TEXT("Matched warning starts at the same time"), Slowed.WarningStartsAt, Control.WarningStartsAt);
        TestEqual(TEXT("Matched warning locks at the same time"), Slowed.WarningLocksAt, Control.WarningLocksAt);
        TestEqual(TEXT("Matched attack commits at the same time"), Slowed.AttackStartsAt, Control.AttackStartsAt);
        TestEqual(TEXT("Committed charge deadline is unaffected"), Slowed.AttackDeadline, Control.AttackDeadline);
        TestEqual(TEXT("Committed attack initial travel is unaffected"), Slowed.FirstStepCm, Control.FirstStepCm);
        TestEqual(TEXT("Committed attack full travel is unaffected"), Slowed.TotalTravelCm, Control.TotalTravelCm);
        TestEqual(TEXT("Released projectile flight time is unaffected"), Slowed.FlightSeconds, Control.FlightSeconds);
        TestEqual(TEXT("Recovery starts at the same time"), Slowed.RecoveryStartsAt, Control.RecoveryStartsAt);
        TestEqual(TEXT("Recovery ends at the same time"), Slowed.RecoveryEndsAt, Control.RecoveryEndsAt);
    }
    return true;
}

#endif
