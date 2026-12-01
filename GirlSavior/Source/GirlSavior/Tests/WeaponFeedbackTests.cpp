#if WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Weapons/GirlSaviorFirearm.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorChargerPresenterDetachTest, "GirlSavior.Combat.Feedback.ChargerPresenterDetach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorChargerPresenterDetachTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Charger = World->SpawnActor<AGirlSaviorEnemyCharacter>();
    Charger->Definition = NewObject<UGirlSaviorEnemyDefinition>(Charger);
    Charger->Definition->Role = EGirlSaviorEnemyRole::Charger;
    auto* Receiver = Charger->GetDamageReceiver();
    if (!TestTrue(TEXT("The Charger starts alive"), Receiver->InitializeVitals(FGirlSaviorVitals{}, EGirlSaviorFaction::Enemy)
        && Receiver->IsAlive()))
    {
        return false;
    }
    const FTransform Rest = Charger->BodyVisual->GetRelativeTransform();
    FGirlSaviorAttackCue Cue;
    Cue.Role = EGirlSaviorEnemyRole::Charger;
    Cue.Phase = EGirlSaviorEnemyAttackPhase::Preparation;
    for (int32 Replacement = 0; Replacement < 2; ++Replacement)
    {
        auto* Presenter = World->SpawnActor<AGirlSaviorCombatFeedbackPresenter>();
        Presenter->BindEnemy(Charger);
        Presenter->HandleAttack(*Charger, Cue);
        Presenter->UpdateBodies(0., 0.1f);
        TestFalse(TEXT("Wind-up moves the living Charger's mesh"), Charger->BodyVisual->GetRelativeTransform().Equals(Rest));
        Presenter->UnbindBody(*Charger);
        TestTrue(TEXT("Detaching either presenter restores the authored transform"),
            Charger->BodyVisual->GetRelativeTransform().Equals(Rest));
    }
    auto* DeathPresenter = World->SpawnActor<AGirlSaviorCombatFeedbackPresenter>();
    DeathPresenter->BindEnemy(Charger);
    FGirlSaviorDamageSpec Lethal;
    Lethal.SourceFaction = EGirlSaviorFaction::Hero;
    Lethal.Physical = 150.f;
    if (!TestTrue(TEXT("A lethal hit enters death presentation"), Receiver->ResolveDamage(Lethal).bKilled))
    {
        return false;
    }
    DeathPresenter->UpdateBodies(World->GetTimeSeconds() + 0.1, 0.1f);
    const FTransform FallPose = Charger->BodyVisual->GetRelativeTransform();
    TestFalse(TEXT("The Charge fall has left the standing transform"), FallPose.Equals(Rest));
    DeathPresenter->UnbindBody(*Charger);
    TestTrue(TEXT("Detaching a dead enemy preserves the displayed fall"), Charger->BodyVisual->GetRelativeTransform().Equals(FallPose));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponFeedbackTest, "GirlSavior.Weapons.Feedback.GroupedCues",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// Count actual presenter effects without depending on map art, sound, or camera setup.
bool FGirlSaviorWeaponFeedbackTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Feedback test world"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    auto* Presenter = World->SpawnActor<AGirlSaviorCombatFeedbackPresenter>();
    auto* First = World->SpawnActor<AActor>();
    auto* Second = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Presenter"), Presenter) || !TestNotNull(TEXT("First contact identity"), First)
        || !TestNotNull(TEXT("Second contact identity"), Second))
    {
        return false;
    }

    using ECue = EGirlSaviorFeedbackCue;
    constexpr int64 Group = 12;
    FGirlSaviorWeaponShotCue Shot;
    Shot.WeaponId = TEXT("Shotgun");
    Shot.ShotGroupId = Group;
    Shot.AimDirection = FVector::ForwardVector;
    FGirlSaviorProjectileImpact Impact;
    Impact.WeaponId = Shot.WeaponId;
    Impact.ShotGroupId = Group;
    Impact.BlockingActor = First;
    Impact.SurfaceType = SurfaceType1;
    for (int32 Pellet = 0; Pellet < 5; ++Pellet)
    {
        Presenter->RegisterShotGroup(Group, 1.5);
        Presenter->HandleProjectileImpact(Impact);
    }
    Presenter->HandleShot(Shot);
    TestEqual(TEXT("A volley emits one muzzle cue"), Presenter->GetCueCount(ECue::Muzzle), 1);
    TestEqual(TEXT("Five contacts on the same blocker and surface share one cue"), Presenter->GetCueCount(ECue::Geometry), 1);
    Impact.SurfaceType = SurfaceType2;
    Presenter->HandleProjectileImpact(Impact);
    Impact.BlockingActor = Second;
    Presenter->HandleProjectileImpact(Impact);
    TestEqual(TEXT("A different surface and blocker each emit a cue"), Presenter->GetCueCount(ECue::Geometry), 3);
    Impact.BlockingActor.Reset();
    Impact.SurfaceType = SurfaceType_Default;
    Impact.GeometryKeyPoint = FVector(4, 0, 0);
    Presenter->HandleProjectileImpact(Impact);
    Impact.GeometryKeyPoint = FVector(8, 0, 0);
    Presenter->HandleProjectileImpact(Impact);
    Impact.GeometryKeyPoint = FVector(32, 0, 0);
    Presenter->HandleProjectileImpact(Impact);
    TestEqual(TEXT("Synthetic geometry groups by contact cell"), Presenter->GetCueCount(ECue::Geometry), 5);
    Impact.bWardContact = true;
    Presenter->HandleProjectileImpact(Impact);
    Presenter->HandleProjectileImpact(Impact);
    TestEqual(TEXT("Ward contact has its own grouped cue"), Presenter->GetCueCount(ECue::Ward), 1);

    FGirlSaviorDamageResult Damage;
    Damage.Outcome = EGirlSaviorDamageOutcome::Applied;
    Damage.Spec.SourceFaction = EGirlSaviorFaction::Hero;
    Damage.Spec.WeaponId = Shot.WeaponId;
    Damage.Spec.ShotGroupId = Group;
    Damage.BarrierLost = 1.0;
    Presenter->HandleDamage(*First, Damage);
    TestEqual(TEXT("An absorbing pellet emits a sustain cue"), Presenter->GetCueCount(ECue::BarrierSustain), 1);
    Presenter->HandleDamage(*First, Damage);
    TestEqual(TEXT("Absorption repeats share one sustain cue"), Presenter->GetCueCount(ECue::BarrierSustain), 1);
    TestEqual(TEXT("An absorbing pellet emits no break cue"), Presenter->GetCueCount(ECue::BarrierBreak), 0);
    TestEqual(TEXT("An absorbing pellet emits no health cue"), Presenter->GetCueCount(ECue::HealthHit), 0);

    Damage.bBarrierBroken = true;
    Presenter->HandleDamage(*First, Damage);
    TestEqual(TEXT("A later pellet in the same volley emits a distinct break cue"), Presenter->GetCueCount(ECue::BarrierBreak), 1);
    Presenter->HandleDamage(*First, Damage);
    TestEqual(TEXT("Break repeats share one break cue"), Presenter->GetCueCount(ECue::BarrierBreak), 1);
    TestEqual(TEXT("A break leaves the sustain cue count unchanged"), Presenter->GetCueCount(ECue::BarrierSustain), 1);
    TestEqual(TEXT("An exact barrier break emits no health cue"), Presenter->GetCueCount(ECue::HealthHit), 0);

    Damage.bBarrierBroken = false;
    Damage.BarrierLost = 0.0;
    Damage.HealthLost = 1.0;
    Presenter->HandleDamage(*First, Damage);
    TestEqual(TEXT("A later health hit emits a distinct health cue"), Presenter->GetCueCount(ECue::HealthHit), 1);
    Presenter->HandleDamage(*First, Damage);
    TestEqual(TEXT("Health hit repeats share one health cue"), Presenter->GetCueCount(ECue::HealthHit), 1);

    Damage.bKilled = true;
    Presenter->HandleDamage(*First, Damage);
    TestEqual(TEXT("A later lethal hit emits a distinct death cue"), Presenter->GetCueCount(ECue::EnemyDeath), 1);
    Presenter->HandleDamage(*First, Damage);
    TestEqual(TEXT("Lethal repeats share one death cue"), Presenter->GetCueCount(ECue::EnemyDeath), 1);
    TestEqual(TEXT("A lethal hit emits no additional health cue"), Presenter->GetCueCount(ECue::HealthHit), 1);

    Damage.bKilled = false;
    Presenter->HandleDamage(*Second, Damage);
    TestEqual(TEXT("A second target in the same volley emits its own health cue"), Presenter->GetCueCount(ECue::HealthHit), 2);

    auto* MixedTarget = World->SpawnActor<AActor>();
    auto* FatalTarget = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Mixed damage contact identity"), MixedTarget)
        || !TestNotNull(TEXT("Fatal damage contact identity"), FatalTarget))
    {
        return false;
    }

    Damage.BarrierLost = 1.0;
    Damage.bBarrierBroken = true;
    Presenter->HandleDamage(*MixedTarget, Damage);
    TestEqual(TEXT("A single pellet may break barrier and deal health damage"), Presenter->GetCueCount(ECue::BarrierBreak), 2);
    TestEqual(TEXT("Nonlethal mixed damage presents its health loss"), Presenter->GetCueCount(ECue::HealthHit), 3);

    Damage.bKilled = true;
    Presenter->HandleDamage(*FatalTarget, Damage);
    TestEqual(TEXT("A fatal break keeps its barrier visual"), Presenter->GetCueCount(ECue::BarrierBreak), 3);
    TestEqual(TEXT("A fatal break emits a death cue"), Presenter->GetCueCount(ECue::EnemyDeath), 2);
    TestEqual(TEXT("A fatal break emits no health cue"), Presenter->GetCueCount(ECue::HealthHit), 3);

    Presenter->PruneShotGroups(1.0);
    TestTrue(TEXT("Stopping pellets does not age out their contact group"), Presenter->ShotGroups.Contains(Group));
    Presenter->PruneShotGroups(2.0);
    TestFalse(TEXT("Shot groups expire after the projectile safety lifetime"), Presenter->ShotGroups.Contains(Group));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHeroHurtPoseTest, "GirlSavior.Weapons.Feedback.HeroHurtPose",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHeroHurtPoseTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Hurt pose test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Presenter = World->SpawnActor<AGirlSaviorCombatFeedbackPresenter>();
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("Presenter"), Presenter) || !TestNotNull(TEXT("Hero"), Hero)
        || !TestNotNull(TEXT("Engine mesh for the hero cosmetic body"), Cube))
    {
        return false;
    }

    auto* Mesh = NewObject<UStaticMeshComponent>(Hero);
    Hero->AddInstanceComponent(Mesh);
    Mesh->SetStaticMesh(Cube);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetupAttachment(Hero->GetCapsuleComponent());
    Mesh->SetRelativeTransform(FTransform(FRotator(2, 20, -3), FVector(4, -2, -22), FVector(0.7, 0.9, 1.1)));
    Mesh->RegisterComponent();
    const FTransform Rest = Mesh->GetRelativeTransform();
    const FTransform CapsuleBefore = Hero->GetCapsuleComponent()->GetComponentTransform();
    constexpr double TransformTolerance = 0.0001;

    auto* Receiver = Hero->GetDamageReceiver();
    FGirlSaviorVitals Vitals;
    Vitals.InitialBarrier = 10.f;
    if (!TestTrue(TEXT("Hero receiver has health and barrier"), Receiver->InitializeVitals(Vitals, EGirlSaviorFaction::Hero)))
    {
        return false;
    }

    Presenter->HandleHeroChanged(Hero);
    const auto* BoundPose = Presenter->BodyPoses.Find(Hero);
    if (!TestTrue(TEXT("Hero binding found the real cosmetic mesh"), BoundPose && BoundPose->Mesh.Get() == Mesh))
    {
        return false;
    }
    ON_SCOPE_EXIT { Presenter->HandleHeroChanged(nullptr); };

    FGirlSaviorDamageSpec EnemyHit;
    EnemyHit.SourceFaction = EGirlSaviorFaction::Enemy;
    EnemyHit.Physical = 10.f;
    const auto BarrierHit = Receiver->ResolveDamage(EnemyHit);
    TestEqual(TEXT("Barrier-only fixture drains the barrier"), BarrierHit.BarrierLost, 10.0);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestTrue(TEXT("A barrier-only hit leaves the body at rest"), Mesh->GetRelativeTransform().Equals(Rest, TransformTolerance));

    FGirlSaviorDamageResult Protected;
    Protected.Outcome = EGirlSaviorDamageOutcome::BlockedByDash;
    Receiver->OnDamagePresentation.Broadcast(*Hero, Protected);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestTrue(TEXT("Dash protection leaves the body at rest"), Mesh->GetRelativeTransform().Equals(Rest, TransformTolerance));

    FGirlSaviorDamageResult ZeroLoss;
    ZeroLoss.Outcome = EGirlSaviorDamageOutcome::Applied;
    Receiver->OnDamagePresentation.Broadcast(*Hero, ZeroLoss);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestTrue(TEXT("Applied zero loss leaves the body at rest"),
        Mesh->GetRelativeTransform().Equals(Rest, TransformTolerance));

    FTransform ExternalIdleTransform = Rest;
    ExternalIdleTransform.AddToTranslation(FVector(1, 0, 0));
    Mesh->SetRelativeTransform(ExternalIdleTransform);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestTrue(TEXT("An idle presenter does not overwrite the cosmetic transform"),
        Mesh->GetRelativeTransform().Equals(ExternalIdleTransform, TransformTolerance));
    Mesh->SetRelativeTransform(Rest);

    const auto HealthHit = Receiver->ResolveDamage(EnemyHit);
    TestEqual(TEXT("Enemy hit reaches hero health"), HealthHit.HealthLost, 10.0);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    const FTransform Peak = Mesh->GetRelativeTransform();
    const FQuat ExpectedPitch = Rest.GetRotation() * FRotator(6, 0, 0).Quaternion();
    TestTrue(TEXT("A nonlethal hit adds six degrees of local pitch"), Peak.GetRotation().Equals(ExpectedPitch, TransformTolerance));
    TestTrue(TEXT("Hurt keeps the authored translation"), Peak.GetTranslation().Equals(Rest.GetTranslation(), TransformTolerance));
    TestTrue(TEXT("Hurt keeps the authored scale"), Peak.GetScale3D().Equals(Rest.GetScale3D(), TransformTolerance));
    TestTrue(TEXT("Hurt does not move the capsule"),
        Hero->GetCapsuleComponent()->GetComponentTransform().Equals(CapsuleBefore, TransformTolerance));

    // Advance the game's clock while leaving actor ticks and movement outside the fixture.
    World->Tick(LEVELTICK_TimeOnly, 0.08f);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.08f);
    const FQuat Recovering = Mesh->GetRelativeTransform().GetRotation();
    const FQuat RestRotation = Rest.GetRotation();
    const double RemainingAngle = Recovering.AngularDistance(RestRotation);
    TestTrue(TEXT("The pitch decays between peak and rest"),
        RemainingAngle > 0.001 && RemainingAngle < Peak.GetRotation().AngularDistance(RestRotation));

    Receiver->ResolveDamage(EnemyHit);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestTrue(TEXT("A second hit refreshes the same bounded peak"), Mesh->GetRelativeTransform().Equals(Peak, TransformTolerance));
    World->Tick(LEVELTICK_TimeOnly, 0.08f);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.08f);
    TestFalse(TEXT("The refreshed reaction outlives the original hit"), Mesh->GetRelativeTransform().Equals(Rest, TransformTolerance));
    World->Tick(LEVELTICK_TimeOnly, 0.08f);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.08f);
    TestTrue(TEXT("The expired reaction restores the full rest transform"), Mesh->GetRelativeTransform().Equals(Rest, TransformTolerance));

    Receiver->ResolveDamage(EnemyHit);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestFalse(TEXT("An active reaction precedes unbinding"), Mesh->GetRelativeTransform().Equals(Rest, TransformTolerance));
    Presenter->HandleHeroChanged(nullptr);
    TestTrue(TEXT("Unbinding an active reaction restores rest immediately"), Mesh->GetRelativeTransform().Equals(Rest, TransformTolerance));
    const int32 HealthCuesBeforeDetachedHit = Presenter->GetCueCount(EGirlSaviorFeedbackCue::HealthHit);
    Receiver->ResolveDamage(EnemyHit);
    TestEqual(TEXT("Unbinding detaches the old damage listener"),
        Presenter->GetCueCount(EGirlSaviorFeedbackCue::HealthHit), HealthCuesBeforeDetachedHit);

    Presenter->HandleHeroChanged(Hero);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestTrue(TEXT("Rebinding begins at the original rest"), Mesh->GetRelativeTransform().Equals(Rest, TransformTolerance));
    Receiver->ResolveDamage(EnemyHit);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestTrue(TEXT("A hit after rebinding pitches from the original rest"), Mesh->GetRelativeTransform().Equals(Peak, TransformTolerance));
    TestEqual(TEXT("Rebinding installs exactly one damage listener"),
        Presenter->GetCueCount(EGirlSaviorFeedbackCue::HealthHit), HealthCuesBeforeDetachedHit + 1);

    World->Tick(LEVELTICK_TimeOnly, 0.05f);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.05f);
    const FTransform DisplayedBeforeDeath = Mesh->GetRelativeTransform();
    TestFalse(TEXT("The hero is still hurt before the lethal hit"), DisplayedBeforeDeath.Equals(Rest, TransformTolerance));
    EnemyHit.Physical = 100.f;
    const auto LethalHit = Receiver->ResolveDamage(EnemyHit);
    TestTrue(TEXT("The last enemy hit kills the hero"), LethalHit.bKilled);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.f);
    TestTrue(TEXT("The fall starts from the displayed hurt transform"),
        Mesh->GetRelativeTransform().Equals(DisplayedBeforeDeath, TransformTolerance));
    TestEqual(TEXT("The lethal hit emits the hero defeat cue"), Presenter->GetCueCount(EGirlSaviorFeedbackCue::HeroDefeat), 1);

    World->Tick(LEVELTICK_TimeOnly, 0.08f);
    Presenter->UpdateBodies(World->GetTimeSeconds(), 0.08f);
    TestTrue(TEXT("The fall proceeds below the authored rest height"), Mesh->GetRelativeLocation().Z < Rest.GetTranslation().Z);
    TestTrue(TEXT("The fall leaves the capsule unchanged"),
        Hero->GetCapsuleComponent()->GetComponentTransform().Equals(CapsuleBefore, TransformTolerance));
    return true;
}

#endif
