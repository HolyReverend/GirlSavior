#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Characters/GirlSaviorDashSettings.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/Traps/GirlSaviorBoulderDimensions.h"

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoulderTrialTest, "GirlSavior.Expeditions.RollingBoulder.ContactAndTrial",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBoulderTrialTest::RunTest(const FString& Parameters)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    const FTransform Frame(FRotator(0,90,0), FVector(220,-400,50));
    auto* Floor = World->SpawnActor<AGirlSaviorRollingBoulder>(Frame.GetLocation(), Frame.Rotator());
    FGirlSaviorRuntimeCheckpointSideContent Row;
    Row.RoomId = TEXT("Room.Floor");
    Row.SourceId = FGirlSaviorSideChallenge::Source(Row.RoomId);
    Row.FamilyId = TEXT("RollingBoulder");
    Row.VariantId = TEXT("Runtime.RollingBoulder.I.Trial");
    Row.Definition = FGirlSaviorSideChallenge::Definition(Row.FamilyId);
    Row.RewardCacheId = FGirlSaviorSideChallenge::Cache(Row.RoomId);
    if (!TestTrue(TEXT("Install once"), Floor && Floor->TryInitialize(Row,41))) { return false; }
    TestFalse(TEXT("No duplicate"), Floor->TryInitialize(Row,41));
    auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    auto* Cache = World->SpawnActor<AGirlSaviorLootCache>();
    if (!Route || !Cache) { return false; }
    Cache->CacheId = Row.RewardCacheId;
    Route->RuntimeRollingBoulder = Floor;
    Route->FloorTrialReward = Cache;
    Floor->BindReward(*Cache,*Route);
    TestTrue(TEXT("Concealed anchor remains valid for admission"), Cache->IsHidden()
        && Cache->InteractionVolume->IsQueryCollisionEnabled() && !Route->IsTrapTrialRewardAvailable());
    using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(Frame.TransformPosition({0,0,90}), FRotator::ZeroRotator);
    if (!Hero || !Encounter) return false;
    using GirlSavior::Boulder::CrossesPressureTiles;
    TestFalse(TEXT("Open centre before crossbar"),CrossesPressureTiles({0,-1200,0},{165,-965,0}));
    TestFalse(TEXT("No phantom plate on old outer strip"),CrossesPressureTiles({355,-1100,0},{355,-780,0}));
    for (double Y : {-1120.,-1060.,-961.})
    for (double Side : {-1.,1.})
    {
        Hero->SetActorLocation(Frame.TransformPosition({0,Y,90}),false,nullptr,ETeleportType::TeleportPhysics);
        FHitResult Hit;
        Hero->AddActorWorldOffset(Frame.GetUnitAxis(EAxis::X)*Side*320.,true,&Hit);
        const FVector Local = Frame.InverseTransformPosition(Hero->GetActorLocation());
        TestTrue(TEXT("Walkable side tiles catch a dash through the whole strip"), !Hit.bBlockingHit
            && Local.X*Side > 310 && CrossesPressureTiles({0,Y,0},{Local.X,Local.Y,0}));
        TestTrue(TEXT("Side tile catches a footfall"),CrossesPressureTiles({0,Y,0},{Side*220,Y,0}));
        TestTrue(TEXT("Connected corner"),CrossesPressureTiles({Side*155,-980,0},{Side*285,-845,0}));
    }
    Hero->SetActorLocation(Frame.TransformPosition({0,0,90}),false,nullptr,ETeleportType::TeleportPhysics);
    Encounter->Hero = Hero;
    Encounter->RunState = EGirlSaviorRunState::Active;
    Floor->CombatEncounter = Encounter;
    Floor->BoundRoute.Reset();
    TestTrue(TEXT("Reserve conflicting attack"), Encounter->TryAcquireDangerousAttack(42,*Hero));
    TestFalse(TEXT("No queued release"), Floor->TryReserveAttack());
    Encounter->ReleaseDangerousAttack(42,*Hero);
    auto* Receiver = Hero->GetDamageReceiver();
    FGirlSaviorVitals Vitals;
    Vitals.InitialBarrier = 7;
    TestTrue(TEXT("Hero vitals"),Receiver->InitializeVitals(Vitals,EGirlSaviorFaction::Hero));
    auto Active = Row;
    Active.Phase = EPhase::Active;
    Active.PhaseRemainingSeconds = 3.79;
    TestTrue(TEXT("Warning loads before opponents"), Floor->TryRestore(Active) && Floor->TryReserveAttack());
    Floor->Tick(.7f);
    TestTrue(TEXT("Warning has no damage"), Encounter->HasDangerousAttack() && Floor->Capture().BoulderContacts.IsEmpty());
    TArray<AGirlSaviorEnemyCharacter*> Pair;
    for (int32 I=0; I<2; ++I)
    {
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(Frame.TransformPosition({I ? 240. : -240.,0,90}), FRotator::ZeroRotator);
        if (!Enemy || !Enemy->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals(),EGirlSaviorFaction::Enemy)) return false;
        Pair.Add(Enemy);
        auto& Info = Encounter->LiveEnemies.Add(Enemy);
        Info.bPublished = true;
        Info.GroupId = 1;
        Info.GroupMemberIndex = I;
    }
    Floor->Tick(1.56f);
    auto Mid = Floor->Capture();
    TestTrue(TEXT("Swept contact through first enemy and barrier"), Mid.BoulderContacts.Num() == 2
        && Receiver->GetHealth() == 57 && Receiver->GetBarrier() == 0 && Pair[0]->GetDamageReceiver()->GetHealth() == 50);
    const FVector SecondPosition = Pair[1]->GetActorLocation();
    Pair[1]->SetActorLocation(Frame.TransformPosition({240,330,90}));
    const FVector Origin = Hero->GetActorLocation();
    Floor->AdvanceKnockbacks(.1f);
    const FVector Part = Frame.InverseTransformVector(Hero->GetActorLocation()-Origin);
    TestTrue(TEXT("Normal shove eased in world yaw"), Part.X > 120 && Part.X < 140 && FMath::Abs(Part.Y)<1);
    Floor->AdvanceKnockbacks(.3f);
    TestTrue(TEXT("Three metre impulse"), FMath::IsNearlyEqual(FVector::Dist2D(Origin,Hero->GetActorLocation()),300.,.1));
    Hero->SetActorLocation(Origin,false,nullptr,ETeleportType::TeleportPhysics);
    Pair[1]->SetActorLocation(SecondPosition);
    Floor->ReleaseAttack();
    TestTrue(TEXT("Mid-roll slot reclaimed"),Floor->TryRestore(Mid) && Floor->TryReserveAttack());
    Floor->Tick(1.6f);
    TestTrue(TEXT("No repeated damage, second enemy struck and slot free"), Floor->Capture().BoulderContacts.Num() == 3
        && Receiver->GetHealth() == 57 && Pair[1]->GetDamageReceiver()->GetHealth() == 50 && !Encounter->HasDangerousAttack());
    Mid.BoulderContacts.Add(TEXT("Hero"));
    TestFalse(TEXT("Reject duplicate contacts"),Floor->TryRestore(Mid));
    auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
    Movement->DashSettings = NewObject<UGirlSaviorDashSettings>(Movement);
    FGirlSaviorExpeditionCheckpointHero Dash;
    Dash.DashRemainingSeconds = .15;
    Dash.DashProtectionSeconds = .1;
    Dash.DashDirection = FVector::ForwardVector;
    TestTrue(TEXT("Restored dash"),Movement->TryRestoreCheckpointDash(Dash,World->GetTimeSeconds()));
    Active.PhaseRemainingSeconds = 1.66;
    TestTrue(TEXT("Dash scenario"),Floor->TryRestore(Active) && Floor->TryReserveAttack());
    Floor->Tick(.13f);
    TestTrue(TEXT("Protected dash has no impulse"), Floor->Knockbacks.IsEmpty());
    Movement->SetMovementMode(MOVE_Walking);
    Floor->Tick(.05f);
    TestTrue(TEXT("Protected contact consumed"), Floor->Capture().BoulderContacts.Contains(TEXT("Hero")) && Receiver->GetHealth() == 57);
    Encounter->LiveEnemies.Reset();
    for (auto* Enemy : Pair) Enemy->SetActorEnableCollision(false);
    Hero->SetActorLocation(Frame.TransformPosition({0,100,90}));
    Floor->Knockbacks.Reset();
    Floor->State.BoulderContacts.Reset();
    Floor->SweepContacts(-250.f, 0.f);
    const FVector SideOrigin = Hero->GetActorLocation();
    Floor->AdvanceKnockbacks(.4f);
    const FVector Oblique = Frame.InverseTransformVector(Hero->GetActorLocation()-SideOrigin);
    TestTrue(TEXT("Glancing contact follows the normal instead of the lane"),
        Oblique.X > 150 && Oblique.Y > 150 && FMath::IsNearlyEqual(Oblique.Size2D(),300.,.1));
    Hero->SetActorLocation(Frame.TransformPosition({680,0,90}));
    Floor->Knockbacks.Add({Hero, Frame.GetUnitAxis(EAxis::X)});
    Floor->AdvanceKnockbacks(.4f);
    const double WallX = Frame.InverseTransformPosition(Hero->GetActorLocation()).X;
    TestTrue(TEXT("Receiver stops impulse before penetration"), WallX > 680 && WallX < 820 && Floor->Knockbacks.IsEmpty());
    Encounter->Hero.Reset();
    Floor->Tick(1.7f);
    TestFalse(TEXT("Empty hall releases slot"),Encounter->HasDangerousAttack());
    const auto Begin = [&]()
    {
        Active.PhaseRemainingSeconds = 2.;
        return Floor->TryRestore(Active) && Floor->TryReserveAttack();
    };
    const auto Step = [&](double Y, double Before, double After, bool bDash=false, double X=0.)
    {
        Floor->State.PhaseRemainingSeconds = After;
        Floor->AdvanceTrial({X,Y,0},Before,After,bDash);
    };
    TestTrue(TEXT("Fresh trial"), Begin());
    Step(-220,3.7,3.5); Step(-40,3.5,3.2,true); Step(100,3.2,3.05); Step(200,3.05,2.9);
    TestFalse(TEXT("Started in warning"), Floor->IsTrialComplete());
    Step(40,.65,.51,true); Step(-120,.51,.28); Step(-205,.28,.18);
    TestFalse(TEXT("Behind stone"), Floor->IsTrialComplete());
    Floor->Tick(.5f);
    TestFalse(TEXT("No points after stop"), Floor->IsTrialRewardAvailable());
    TestTrue(TEXT("No dash"), Begin());
    Step(-200,2.8,2.75); Step(-20,2.75,2.5); Step(185,2.5,2.2); Step(200,2.2,2.);
    TestFalse(TEXT("A walk cannot earn a trial even far ahead"),Floor->IsTrialComplete());
    TestTrue(TEXT("Dash during approach"),Begin());
    Step(-790,3.55,3.45,true); Step(-600,3.45,3.27,true); Step(-460,3.27,3.1);
    Step(-300,3.1,2.88); Step(-145,2.88,2.59); Step(15,2.59,2.27); Step(175,2.27,1.95);
    TestTrue(TEXT("Reward stays hidden until the opposite edge"),Cache->IsHidden() && !Floor->IsTrialRewardAvailable());
    Step(195,1.95,1.91);
    TestTrue(TEXT("Early dash remembered through the warning, instant reward"),
        Floor->IsAttackInProgress() && Floor->IsTrialRewardAvailable() && !Cache->IsHidden());
    FGirlSaviorRuntimeCheckpointSideContent MovingClaim;
    TestTrue(TEXT("Can claim before impact"),Floor->TryStageRewardClaim(MovingClaim)
        && Floor->TryRestore(MovingClaim) && Floor->IsAttackInProgress() && Encounter->HasDangerousAttack()
        && !Floor->IsTrialRewardAvailable() && !Cache->IsHidden());
    auto InvalidClaim = MovingClaim;
    InvalidClaim.MechanismStateId = NAME_None;
    TestFalse(TEXT("A moving rock alone does not unlock loot"), Floor->TryRestore(InvalidClaim));
    Floor->Tick(2.f);
    TestTrue(TEXT("Stop keeps claim and releases slot"),Floor->Capture().bRewardClaimed
        && !Floor->IsTrialRewardAvailable() && !Encounter->HasDangerousAttack());
    TestTrue(TEXT("Near miss with the stone still behind"),Begin());
    Step(-200,2.6,2.5); Step(-50,2.5,2.15,true); Step(100,2.15,1.9); Step(195,1.9,1.71);
    TestTrue(TEXT("The outer corner of the lane is not a square hitbox"),Floor->IsTrialComplete());
    TestTrue(TEXT("Second direction"),Begin());
    Step(200,2.5,2.4); Step(0,2.4,2.2,true); Step(-200,2.2,1.96);
    TestTrue(TEXT("Dash to opposite bank"), Floor->IsTrialComplete() && !Cache->IsHidden() && Floor->IsTrialRewardAvailable());
    const auto Won = Floor->Capture();
    Floor->ReleaseAttack();
    TestTrue(TEXT("Success recorded while rolling"),Floor->TryRestore(Won) && Floor->TryReserveAttack() && Floor->IsTrialComplete());
    TestTrue(TEXT("Moving reward restored immediately"), !Cache->IsHidden() && Floor->IsTrialRewardAvailable());
    Floor->Tick(2.f);
    Floor->Tick(.4f);
    FGirlSaviorRuntimeCheckpointSideContent Claimed;
    TestTrue(TEXT("One claim"),Floor->TryStageRewardClaim(Claimed) && Floor->TryRestore(Claimed) && !Floor->TryStageRewardClaim(Claimed));
    TestTrue(TEXT("Contact disqualifies crossing"),Begin());
    Step(-200,2.5,2.4); Step(0,2.4,2.2,true);
    Floor->State.BoulderContacts.Add(TEXT("Hero"));
    Step(200,2.2,1.96);
    TestFalse(TEXT("Impulse cannot earn chest"), Floor->IsTrialComplete());
    Floor->ReleaseAttack();
    Encounter->Hero = Hero;
    Hero->SetActorLocation(Frame.TransformPosition({0,-1050,90}));
    TestTrue(TEXT("Fresh plate"),Floor->TryRestore(Row));
    Floor->Tick(.01f);
    TestFalse(TEXT("Entry threshold safe"),Floor->IsAttackInProgress());
    Hero->SetActorLocation(Frame.TransformPosition({0,-750,90}));
    Floor->Tick(.01f);
    TestTrue(TEXT("Dash segment crosses complete plate in a frame"), Floor->IsAttackInProgress() && Floor->GetTriggerId() == TEXT("Hero"));
    Floor->ReleaseAttack();
    TestTrue(TEXT("Mixed plate"), Floor->TryRestore(Row));
    Pair[1]->SetActorEnableCollision(true);
    Pair[1]->SetActorLocation(Frame.TransformPosition({220,-1080,90}));
    auto& Trigger = Encounter->LiveEnemies.Add(Pair[1]);
    Trigger.bPublished = true;
    Trigger.GroupId = 2;
    Trigger.GroupMemberIndex = 0;
    Floor->Tick(.01f);
    TestTrue(TEXT("Pursuer starts the plate"),Floor->IsAttackInProgress() && Floor->GetTriggerId()==TEXT("Wave.2.0"));
    Floor->ReleaseAttack();
    Encounter->LiveEnemies.Reset();
    TestTrue(TEXT("Reset plate"),Floor->TryRestore(Row));
    Hero->SetActorLocation(Frame.TransformPosition({125,-920,90}));
    TestTrue(TEXT("Occupied at footfall"),Encounter->TryAcquireDangerousAttack(88,*Hero));
    Floor->Tick(.01f);
    const auto Held = Floor->Capture();
    Hero->SetActorLocation(Frame.TransformPosition({-125,-600,90}));
    TestTrue(TEXT("Deferred plate persists first footfall"),!Floor->IsAttackInProgress() && Held.PhaseRemainingSeconds>0
        && Floor->TryRestore(Held));
    Encounter->ReleaseDangerousAttack(88,*Hero);
    Floor->Tick(.01f);
    TestTrue(TEXT("Release after load uses original delay"),Floor->IsAttackInProgress()
        && Floor->Capture().PhaseRemainingSeconds == Held.PhaseRemainingSeconds && Floor->GetTriggerId()==TEXT("Hero"));
    Floor->ReleaseAttack();
    Hero->SetActorEnableCollision(false);

    // Reproduce the full doorway width at low and high sampling rates with and without upgrades.
    for (double Offset : {-130.,0.,130.})
    for (double Speed : {500.,565.,650.})
    for (double Hz : {30.,120.})
    {
        auto* Runner = World->SpawnActor<AGirlSaviorCharacter>(Frame.TransformPosition({Offset,-1110,90}),FRotator::ZeroRotator);
        if (!Runner || !Runner->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals(),EGirlSaviorFaction::Hero)) return false;
        Encounter->Hero = Runner;
        CastChecked<UGirlSaviorCharacterMovementComponent>(Runner->GetCharacterMovement())->SetExpeditionWalkSpeedBonus(Speed-500.);
        if (!Floor->TryRestore(Row)) return false;
        for (double Y=-1110.; Y<=470. && Runner->GetDamageReceiver()->GetHealth()==100.; Y+=Speed/Hz)
        {
            Runner->SetActorLocation(Frame.TransformPosition({Offset,Y,90}),false,nullptr,ETeleportType::TeleportPhysics);
            Floor->Tick(float(1./Hz));
        }
        TestTrue(FString::Printf(TEXT("Direct run hit once at X %.0f, %.0f cm/s, %.0f Hz"),Offset,Speed,Hz),
            Runner->GetDamageReceiver()->GetHealth()==50. && Floor->Capture().BoulderContacts.Num()==1);
        Floor->ReleaseAttack();
        Runner->SetActorEnableCollision(false);
    }
    return true;
}
#endif
