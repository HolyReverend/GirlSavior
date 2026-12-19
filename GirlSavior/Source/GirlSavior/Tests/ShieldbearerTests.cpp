#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/LineBatchComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorShieldbearerCombatTest, "GirlSavior.Enemies.Shieldbearer.Combat",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorShieldbearerCombatTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Shieldbearer test world"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Definition = LoadObject<UGirlSaviorEnemyDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Combat/DA_EnemyShieldbearer.DA_EnemyShieldbearer"));
    if (!TestNotNull(TEXT("Authored Shieldbearer definition"), Definition)) { return false; }
    TestEqual(TEXT("Authored Shieldbearer role"), Definition->Role, EGirlSaviorEnemyRole::Shieldbearer);

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector EnemyCenter(0, 0, 100);
    auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(EnemyCenter, FRotator::ZeroRotator, SpawnParameters);
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(800, 0, 100), FRotator::ZeroRotator, SpawnParameters);
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    if (!TestNotNull(TEXT("Enemy"), Enemy) || !TestNotNull(TEXT("Hero"), Hero)
        || !TestNotNull(TEXT("Encounter"), Encounter))
    {
        return false;
    }

    Encounter->Hero = Hero;
    Encounter->RunState = EGirlSaviorRunState::Waiting;
    Enemy->Definition = Definition;
    if (!TestTrue(TEXT("Initialize Shieldbearer from authored tuning"), Encounter->RegisterEnemy(*Enemy, nullptr, NAME_None, true, 0)))
    {
        return false;
    }
    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->SupportRun = NewObject<UGirlSaviorSupportRun>(Encounter);
    const UGirlSaviorSupportAbilityDefinition* Pair[] = {
        LoadObject<UGirlSaviorSupportAbilityDefinition>(nullptr, TEXT("/Game/Data/DataAssets/Camp/DA_Support_StaticTrace.DA_Support_StaticTrace")),
        LoadObject<UGirlSaviorSupportAbilityDefinition>(nullptr, TEXT("/Game/Data/DataAssets/Camp/DA_Support_TravelersBarrier.DA_Support_TravelersBarrier"))
    };
    FText Error;
    if (!TestTrue(TEXT("Attach Static Trace"), Hero->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals{}, EGirlSaviorFaction::Hero)
        && Encounter->SupportRun->Configure(Pair, Error) && Encounter->SupportRun->Attach(*Hero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    ON_SCOPE_EXIT { Encounter->SupportRun->Detach(); };
    auto* Receiver = Enemy->GetDamageReceiver();
    TestTrue(TEXT("Shield starts raised"), Enemy->IsShieldRaised());
    TestEqual(TEXT("Shieldbearer starts with 40 health"), Receiver->GetHealth(), 40.0);

    int64 ShotGroupId = 1;
    const auto Shoot = [&](const TCHAR* Label, double AngleDegrees, float Physical, float Magical, bool bDamageExpected)
    {
        const double AngleRadians = FMath::DegreesToRadians(AngleDegrees);
        const FVector TowardSource(FMath::Cos(AngleRadians), FMath::Sin(AngleRadians), 0);
        FGirlSaviorProjectileLaunch Launch;
        Launch.Radius = 4.f;
        Launch.Speed = 1200.f;
        Launch.MaxDistance = 400.f;
        Launch.Damage.Origin = EnemyCenter + TowardSource * 160.0;
        Launch.Damage.SourceFaction = EGirlSaviorFaction::Hero;
        Launch.Damage.Physical = Physical;
        Launch.Damage.Magical = Magical;
        Launch.Damage.WeaponId = ShotGroupId == 2 ? TEXT("Shotgun") : TEXT("Pistol");
        Launch.Damage.ShotGroupId = ShotGroupId;
        Launch.Damage.AttackId = Encounter->AllocateAttackId();
        Launch.Damage.Instigator = Hero;
        const double BeforeHealth = Receiver->GetHealth();
        const double BeforeBarrier = Receiver->GetBarrier();
        int32 CommittedHits = 0;
        const auto DamageHandle = Receiver->OnTestDamageResolved.AddLambda(
            [&CommittedHits](const FGirlSaviorDamageResult&) { ++CommittedHits; });
        ON_SCOPE_EXIT { Receiver->OnTestDamageResolved.Remove(DamageHandle); };
        TOptional<EGirlSaviorProjectileCompletion> Reason;
        auto* Projectile = AGirlSaviorTestProjectile::SpawnCombatProjectile(*World,
            AGirlSaviorTestProjectile::StaticClass(), Hero, -TowardSource, Launch, *Encounter, nullptr,
            FGirlSaviorProjectileCompleted::FDelegate::CreateLambda(
                [&Reason](AGirlSaviorTestProjectile*, EGirlSaviorProjectileCompletion Completion) { Reason = Completion; }));
        const FString Case(Label);
        if (!TestNotNull(Case + TEXT(" spawns a projectile"), Projectile)) { return; }
        if (!Projectile->HasActorBegunPlay())
        {
            Projectile->DispatchBeginPlay();
        }
        // Use the range-ending sweep without starting AI or a world movement tick.
        Projectile->Tick(Launch.MaxDistance / Launch.Speed + .01f);
        if (!Reason.IsSet())
        {
            Projectile->Destroy();
        }
        TestTrue(Case + TEXT(" spends the projectile on contact"),
            Reason.IsSet() && Reason.GetValue() == EGirlSaviorProjectileCompletion::Impact);
        TestEqual(Case + TEXT(" damage dispatch count"), CommittedHits, bDamageExpected ? 1 : 0);
        if (bDamageExpected)
        {
            TestTrue(Case + TEXT(" deals damage"),
                Receiver->GetHealth() + Receiver->GetBarrier() < BeforeHealth + BeforeBarrier);
        }
        else
        {
            TestEqual(Case + TEXT(" keeps health"), Receiver->GetHealth(), BeforeHealth);
            TestEqual(Case + TEXT(" keeps barrier"), Receiver->GetBarrier(), BeforeBarrier);
        }
    };

    Shoot(TEXT("Front physical shot"), 0.0, 1.f, 0.f, false);
    TestEqual(TEXT("No Static Trace on shield"), Enemy->GetCharacterMovement()->MaxWalkSpeed, 280.f);
    ++ShotGroupId;
    Shoot(TEXT("Pellet exactly at the left edge"), 60.0, 1.f, 0.f, false);
    Shoot(TEXT("Pellet just outside the left edge in the same discharge"), 60.1, 1.f, 0.f, true);
    TestTrue(TEXT("Unblocked pellet triggers Static Trace"), Enemy->GetCharacterMovement()->MaxWalkSpeed < 280.f);
    ++ShotGroupId;
    Shoot(TEXT("Right guard edge"), -60.0, 1.f, 0.f, false);
    Shoot(TEXT("Rear physical shot"), 180.0, 1.f, 0.f, true);
    Shoot(TEXT("Front magical shot"), 0.0, 0.f, 1.f, true);

    FGirlSaviorDamageSpec Area;
    Area.Delivery = EGirlSaviorDamageDelivery::Area;
    Area.SourceFaction = EGirlSaviorFaction::Hero;
    Area.Physical = 1.f;
    Area.Origin = EnemyCenter + FVector(100, 0, 0);
    Area.Instigator = Hero;
    TestTrue(TEXT("Raised shield preserves front area damage"), Receiver->ResolveDamage(Area).HealthLost > 0.0);

    auto* Warning = Enemy->FindComponentByClass<ULineBatchComponent>();
    auto* Attack = Enemy->GetAttackComponent();
    FGirlSaviorExpeditionCheckpointAttack SavedWindup;
    SavedWindup.AttackId = Encounter->AllocateAttackId();
    SavedWindup.Phase = EGirlSaviorEnemyAttackPhase::Preparation;
    SavedWindup.PhaseRemainingSeconds = 0.2;
    SavedWindup.LockRemainingSeconds = 0.1;
    SavedWindup.Origin = EnemyCenter;
    SavedWindup.FloorPolygon.Init(EnemyCenter, 18);
    SavedWindup.CurrentRangesCm.Init(0.f, 17);
    if (!TestNotNull(TEXT("Melee warning component"), Warning)
        || !TestTrue(TEXT("Restore the shieldbearer mid-windup"),
            Attack->TryApplyExpeditionCheckpointHeld(*Encounter, *Definition, *Warning, SavedWindup)))
    {
        return false;
    }
    Attack->ReleaseExpeditionCheckpointAttack();
    TestFalse(TEXT("Windup lowers the shield"), Enemy->IsShieldRaised());
    Shoot(TEXT("Front physical shot during windup"), 0.0, 1.f, 0.f, true);
    Attack->CancelForTargetChange();
    TestTrue(TEXT("Cancelling windup raises the shield"), Enemy->IsShieldRaised());
    Shoot(TEXT("Front physical shot after cancellation"), 0.0, 1.f, 0.f, false);

    Attack->StopForEncounter();
    FGirlSaviorExpeditionCheckpointAttack SavedRecovery;
    SavedRecovery.Phase = EGirlSaviorEnemyAttackPhase::Recovery;
    SavedRecovery.PhaseRemainingSeconds = 0.2;
    SavedRecovery.Origin = EnemyCenter;
    if (!TestTrue(TEXT("Restore the shieldbearer mid-recovery"),
        Attack->TryApplyExpeditionCheckpointHeld(*Encounter, *Definition, *Warning, SavedRecovery)))
    {
        return false;
    }
    Attack->ReleaseExpeditionCheckpointAttack();
    TestFalse(TEXT("No local controller to maintain engagement"), Encounter->CanEnemyEngage(*Enemy));
    static_cast<UActorComponent*>(Attack)->TickComponent(.01f, LEVELTICK_All, &Attack->PrimaryComponentTick);
    TestFalse(TEXT("Recovery keeps the shield lowered"), Enemy->IsShieldRaised());
    Shoot(TEXT("Front physical shot during recovery"), 0.0, 1.f, 0.f, true);
    return true;
}

#endif
