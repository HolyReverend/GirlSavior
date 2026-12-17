#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorDashSettings.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Expeditions/Traps/GirlSaviorSlipDimensions.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSlipContactTest, "GirlSavior.Expeditions.SlipperyFloor.ContactAndTrial",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSlipContactTest::RunTest(const FString& Parameters)
{
    FGirlSaviorSurfaceTrial Trial;
    FGirlSaviorSurfaceMarkers Markers;
    Trial.Advance(Markers, {-510,0}, {-480,0});
    Trial.Advance(Markers, {-10,0}, {10,0});
    TestTrue(TEXT("Retreat outside marker but inside lane"),
        Trial.Advance(Markers,{10,80},{-10,80}) == ESurfaceCrossing::Retry);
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
    auto* Floor = World->SpawnActor<AGirlSaviorSlipperyFloor>(Frame.GetLocation(), Frame.Rotator());
    FGirlSaviorRuntimeCheckpointSideContent Row;
    Row.RoomId = TEXT("Room.Floor");
    Row.SourceId = FGirlSaviorSideChallenge::Source(Row.RoomId);
    Row.FamilyId = TEXT("SlipperyFloor");
    Row.VariantId = TEXT("Runtime.SlipperyFloor.I.Trial");
    Row.Definition = FGirlSaviorSideChallenge::Definition(Row.FamilyId);
    Row.RewardCacheId = FGirlSaviorSideChallenge::Cache(Row.RoomId);
    if (!TestTrue(TEXT("Install once"), Floor && Floor->TryInitialize(Row,41))) { return false; }
    TestFalse(TEXT("No duplicate"), Floor->TryInitialize(Row,41));
    auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    auto* Cache = World->SpawnActor<AGirlSaviorLootCache>();
    if (!Route || !Cache) { return false; }
    Cache->CacheId = Row.RewardCacheId;
    Route->RuntimeSlipperyFloor = Floor;
    Route->FloorTrialReward = Cache;
    Floor->BindReward(*Cache,*Route);
    TestTrue(TEXT("Concealed anchor remains valid for admission"), Cache->IsHidden()
        && Cache->InteractionVolume->IsQueryCollisionEnabled() && !Route->IsTrapTrialRewardAvailable());
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(Frame.TransformPosition({-400,0,90}), FRotator::ZeroRotator);
    auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(Frame.TransformPosition({400,0,90}), FRotator::ZeroRotator);
    if (!Hero || !Enemy) { return false; }
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    Hero->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals(), EGirlSaviorFaction::Hero);
    Enemy->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals(), EGirlSaviorFaction::Enemy);
    Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(Enemy);
    Enemy->Definition->Role = EGirlSaviorEnemyRole::Pursuer;
    const auto Step = [&](ACharacter& Pawn, double X, double Y)
    {
        Pawn.SetActorLocation(Frame.TransformPosition({X,Y,Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2}),
            false,nullptr,ETeleportType::TeleportPhysics);
        Pawn.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        return Pawn.GetCharacterMovement()->GetMaxSpeed();
    };
    auto* Move = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
    auto* Controller = World->SpawnActor<APlayerController>();
    if (!Controller) { return false; }
    Controller->SetAsLocalPlayerController();
    Controller->Possess(Hero);
    Hero->SetPlayerState(World->SpawnActor<APlayerState>());
    if (!TestTrue(TEXT("Local player walking path"), Hero->IsLocallyControlled() && Hero->IsPlayerControlled())) { return false; }
    const auto Sliding = [](ACharacter* Pawn) { return UGirlSaviorSlipperySurfaces::IsSlidingSurface(Pawn); };
    for (int32 Tier = 1; Tier <= 3; ++Tier)
    {
        const auto Half = GirlSavior::Slip::HalfSize(Tier);
        const double OriginalAreaCm2[] = {860.*480,720.*640,860.*1000};
        TestTrue(TEXT("50 percent increase in footprint"), FMath::IsNearlyEqual(
            4.*Half.X*Half.Y, OriginalAreaCm2[Tier-1]*1.5, .001));
        TestTrue(TEXT("Dry start and finish"), GirlSavior::Slip::TrialX(Tier) > Half.X+34.);
    }
    const double Edge = GirlSavior::Slip::HalfSize(1).X;
    Step(*Hero,Edge+.1,0);
    TestFalse(TEXT("Beyond rim"), Sliding(Hero));
    Step(*Hero,Edge-.1,0);
    TestTrue(TEXT("Inside rim"), Sliding(Hero));
    Move->SetMovementMode(MOVE_Falling);
    TestFalse(TEXT("Airborne"), Sliding(Hero));
    Step(*Hero,0,0);
    const double Radius = Hero->GetCapsuleComponent()->GetScaledCapsuleRadius();
    TestTrue(TEXT("Free space from front at mark"), GirlSavior::Slip::MarkInsetCm - Radius >= 302.5);
    for (const float Speed : {500.f,565.f})
    {
        Move->SetExpeditionWalkSpeedBonus(Speed-500);
        TestEqual(TEXT("Unchanged cap"), Move->GetMaxSpeed(), Speed);
        for (const FVector Direction : {FVector::ForwardVector, FVector(1,1,0).GetSafeNormal()})
        {
            Move->Velocity = Direction * Speed;
            double Distance = 0;
            int32 Frames = 0;
            for (; Frames < 110 && !Move->Velocity.IsNearlyZero(.001); ++Frames)
            {
                Move->CalcVelocity(.01f, 0, false, 0);
                Distance += Move->Velocity.Size2D() * .01;
            }
            AddInfo(FString::Printf(TEXT("v=%.0f diagonal=%d frames=%d cm=%.3f"), Speed, Direction.Y != 0, Frames, Distance));
            TestEqual(TEXT("1000 ms"), Frames, 100);
            TestTrue(TEXT("Stopping distance within one step"), FMath::Abs(Distance-Speed*.5) < Speed*.01);
        }
        Move->Velocity = FVector::ZeroVector;
        Move->Acceleration = FVector::ForwardVector * Move->GetMaxAcceleration();
        for (int32 I=0; I<10; ++I) { Move->CalcVelocity(.01f, 0, false, 0); }
        TestTrue(TEXT("Normal launch"), FMath::IsNearlyEqual(Move->Velocity.X, double(Speed), .01));
        Move->Acceleration *= -1.;
        for (int32 I=0; I<100; ++I)
        {
            Move->CalcVelocity(.01f,0,false,0);
            if (I == 48) { TestTrue(TEXT("Reversal delayed"), Move->Velocity.X > 0 && Move->Velocity.X < 22); }
        }
        TestTrue(TEXT("Turn complete"), FMath::IsNearlyEqual(Move->Velocity.X, -double(Speed), .01));
        Move->Acceleration = FVector::ZeroVector;
        Step(*Hero,Edge+30,0);
        for (int32 I=0; I<8; ++I) { Move->CalcVelocity(.01f,0,false,0); }
        TestTrue(TEXT("Dry response restored"), Move->Velocity.IsNearlyZero(.001));
        Step(*Hero,0,0);
    }
    for (double LateBy : {0., 10., 95.})
    {
        double X = Edge - GirlSavior::Slip::MarkInsetCm + LateBy;
        Move->Velocity = FVector(565,0,0);
        for (int32 I=0; I<110 && Move->Velocity.X>0.; ++I)
        {
            Step(*Hero,X,0);
            Move->CalcVelocity(.01f,0,false,0);
            X += Move->Velocity.X * .01;
        }
        AddInfo(FString::Printf(TEXT("Release offset %.0f cm, front clearance %.2f cm"),LateBy,Edge-X-Radius));
        TestTrue(TEXT("Recovery stays on open paving"), Move->Velocity.IsNearlyZero(.01) && X + Radius < 600.);
        TestEqual(TEXT("Late release reaches dry support"), X > Edge, LateBy > 90.);
    }
    Step(*Hero,0,0);
    Move->Velocity = FVector(282.5,0,0);
    for (int32 I=0; I<51; ++I) { Move->CalcVelocity(.01f,0,false,0); }
    TestTrue(TEXT("Half speed stops in half the time"), Move->Velocity.IsNearlyZero(.01));
    Move->Velocity = FVector(565,0,0);
    Move->Acceleration = FVector::ForwardVector * Move->GetMaxAcceleration();
    double SideDistance = 0., PeakSideDistance = 0.;
    for (int32 I=0; I<170; ++I)
    {
        Move->CalcVelocity(.01f,0,false,0);
        SideDistance += Move->Velocity.Y * .01;
        PeakSideDistance = FMath::Max(PeakSideDistance, FMath::Abs(SideDistance));
        TestTrue(TEXT("No drift speed bonus"), Move->Velocity.Size2D() <= 565.001);
    }
    AddInfo(FString::Printf(TEXT("Held course peak lateral drift %.1f cm"),PeakSideDistance));
    TestTrue(TEXT("Perceptible correctable drift"), PeakSideDistance > 10 && PeakSideDistance < 60);
    Move->Acceleration = FVector::ZeroVector;
    const auto Heading = Move->Velocity.GetSafeNormal2D();
    for (int32 I=0; I<35; ++I) { Move->CalcVelocity(.01f,0,false,0); }
    TestTrue(TEXT("No new steering on release"), Heading.Equals(Move->Velocity.GetSafeNormal2D(), .001));
    TestTrue(TEXT("Wet dash denied"), UGirlSaviorSlipperySurfaces::RejectDashOnWetFloor(Hero));
    TestTrue(TEXT("No protection or cooldown"), !Move->IsDashProtected() && Move->GetDashCooldownRemaining()==0.);
    Step(*Hero,Edge+1,0);
    TestFalse(TEXT("Dry dash allowed by surface"), UGirlSaviorSlipperySurfaces::RejectDashOnWetFloor(Hero));
    Step(*Enemy,0,100);
    TestTrue(TEXT("Pursuer eligible"), Sliding(Enemy));
    auto* Pursuit = Enemy->GetCharacterMovement();
    const double PursuitSpeed = Pursuit->GetMaxSpeed();
    const FVector Course(PursuitSpeed,0,0);
    Pursuit->Velocity = Course;
    double LateralPeak = 0.;
    for (int32 I=0; I<120; ++I)
    {
        Pursuit->RequestDirectMove(Course,true);
        Pursuit->CalcVelocity(.01f,8.f,false,2048.f);
        LateralPeak = FMath::Max(LateralPeak, FMath::Abs(Pursuit->Velocity.Y));
    }
    AddInfo(FString::Printf(TEXT("AI speed %.1f peak lateral speed %.1f"),PursuitSpeed,LateralPeak));
    TestTrue(TEXT("Direct AI request also drifts"), LateralPeak > PursuitSpeed*.045 && LateralPeak < PursuitSpeed*.21);
    Pursuit->Velocity = Course;
    for (int32 I=0; I<100; ++I)
    {
        Pursuit->RequestDirectMove(-Course,true);
        Pursuit->CalcVelocity(.01f,8.f,false,2048.f);
        if (I==48) { TestTrue(TEXT("Direct pursuit reversal retains forward inertia"), Pursuit->Velocity.X > 0.); }
    }
    TestTrue(TEXT("Pursuer reverses in one second"), Pursuit->Velocity.Equals(-Course,.1));
    Pursuit->StopActiveMovement();
    Pursuit->Velocity = Course;
    for (int32 I=0; I<50; ++I) { Pursuit->CalcVelocity(.01f,8.f,false,2048.f); }
    TestTrue(TEXT("Pursuer half speed after 500 ms"),Pursuit->Velocity.Equals(Course*.5,.1));
    for (int32 I=0; I<51; ++I) { Pursuit->CalcVelocity(.01f,8.f,false,2048.f); }
    TestTrue(TEXT("Pursuer stops in one second"),Pursuit->Velocity.IsNearlyZero(.01));
    Step(*Enemy,Edge+25,100);
    Pursuit->Velocity = Course;
    for (int32 I=0; I<100; ++I)
    {
        Pursuit->RequestDirectMove(Course,true);
        Pursuit->CalcVelocity(.01f,8.f,false,2048.f);
    }
    TestTrue(TEXT("Dry AI request tracks course"),Pursuit->Velocity.Equals(Course,.01));
    Step(*Enemy,0,100);
    Enemy->Definition->Role = EGirlSaviorEnemyRole::Shooter;
    TestFalse(TEXT("Shooter excluded"), Sliding(Enemy));
    FGirlSaviorRuntimeCheckpointSideContent Staged;
    TestFalse(TEXT("Cannot claim before finish"), Floor->TryStageRewardClaim(Staged));
    const auto Sample = [&](double X, ETeleportType Teleport = ETeleportType::None)
    {
        Hero->SetActorLocation(Frame.TransformPosition({X,0,Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2}),
            false,nullptr,Teleport);
        Floor->CheckTrial(Hero, .08f);
    };
    Move->DashSettings = NewObject<UGirlSaviorDashSettings>(Move);
    Sample(-665,ETeleportType::TeleportPhysics);
    Sample(-470);
    Sample(-365);
    Sample(-200);
    Sample(-20);
    Sample(30);
    Sample(260);
    Sample(480);
    TestEqual(TEXT("Ordinary motion followed ordered markers"), Floor->GetTrialStage(), 2);
    Sample(570);
    Sample(605,ETeleportType::TeleportPhysics);
    TestEqual(TEXT("Short teleport over finish cancels attempt"), Floor->GetTrialStage(), 0);
    TestTrue(TEXT("No checkpoint or chest after teleport"), Route->PendingSideCheckpointRoom.IsNone() && Cache->IsHidden());
    Sample(-665,ETeleportType::TeleportPhysics);
    Sample(-440);
    Sample(-410);
    Sample(-160);
    Hero->SetActorLocation(Frame.TransformPosition({140,0,Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2}));
    Floor->CheckTrial(Hero, .22f);
    TestEqual(TEXT("One full dash frame crosses middle"), Floor->GetTrialStage(), 2);
    Row.bRewardClaimed = true;
    TestFalse(TEXT("Reject claim without finish"), Floor->TryRestore(Row));
    Row.bRewardClaimed = false;
    Row.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Resolved;
    Row.MechanismStateId = TEXT("TrialComplete");
    TestTrue(TEXT("Restore closed"), Floor->TryRestore(Row) && Floor->IsTrialRewardAvailable());
    TestTrue(TEXT("Revealed anchor"), !Cache->IsHidden() && Route->IsTrapTrialRewardAvailable());
    TestTrue(TEXT("Stage only"), Floor->TryStageRewardClaim(Staged) && !Floor->Capture().bRewardClaimed);
    TestTrue(TEXT("Restore claimed"), Floor->TryRestore(Staged) && !Floor->IsTrialRewardAvailable());
    TestFalse(TEXT("No second claim"), Floor->TryStageRewardClaim(Staged));
    Step(*Hero,0,0);
    Floor->Destroy();
    TestFalse(TEXT("Unregister without moving"), Sliding(Hero));
    return true;
}
#endif
