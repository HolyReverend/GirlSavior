#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Characters/GirlSaviorCharacter.h"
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
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSlimeContactTest, "GirlSavior.Expeditions.StickySlime.ContactAndTrial",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSlimeContactTest::RunTest(const FString& Parameters)
{
    for (int32 Tier = 1; Tier <= 3; ++Tier)
    {
        const auto Geometry = FGirlSaviorSlimeGeometry::Make(Tier);
        const FVector2D ExpectedSpans[] = {{708,1173},{728,1275},{1080,1861}};
        TestTrue(TEXT("Twice the original contour in both axes"), Geometry.Bounds.GetSize().Equals(ExpectedSpans[Tier-1], 2.0));
        TestTrue(TEXT("The old dry shoulder now slows walking"), Geometry.Contains({-245,0}) && Geometry.Contains({245,0}));
        for (int32 I = 0; I < Geometry.Boundary.Num(); ++I)
        {
            const auto A = Geometry.Boundary[I], B = Geometry.Boundary[(I+1)%Geometry.Boundary.Num()];
            const FVector2D Inset = FVector2D(A.Y-B.Y,B.X-A.X).GetSafeNormal() * .1;
            TestTrue(TEXT("Inside lip"), Geometry.Contains((A+B)*.5 + Inset));
            TestFalse(TEXT("Outside lip"), Geometry.Contains((A+B)*.5 - Inset));
        }
        TestFalse(TEXT("Dry chest"), Geometry.Contains(Geometry.Chest));
        TestTrue(TEXT("Wet middle"), Geometry.Contains(Geometry.Middle));
        TestFalse(TEXT("Dry starting pad"), Geometry.Contains(Geometry.Start));
        TestFalse(TEXT("Dry finish"), Geometry.Contains(Geometry.Finish));
        FGirlSaviorSurfaceTrial Trial;
        const auto Cross = [&](double A, double B) { return Trial.Advance(Geometry,{A,0},{B,0}); };
        const double Start = Geometry.Start.X, Finish = Geometry.Finish.X;
        TestTrue(TEXT("Wrong direction"), Cross(Finish+40,Finish-45) == ESurfaceCrossing::WrongWay);
        TestTrue(TEXT("Premature"), Cross(Finish-40,Finish+20) == ESurfaceCrossing::WrongWay);
        Cross(Start-35,Start+35);
        TestTrue(TEXT("Retreat"), Cross(Start+35,Start-15) == ESurfaceCrossing::Retry);
        Cross(Start-35,Start);
        TestTrue(TEXT("Reverse exactly at start"), Cross(Start,Start-1) == ESurfaceCrossing::Retry);
        Cross(Start-35,Start+35);
        TestTrue(TEXT("Bypass"), Trial.Advance(Geometry,{Start+35,0},{Start+95,-120}) == ESurfaceCrossing::Retry);
        Cross(Start-35,Start+35);
        TestTrue(TEXT("Sweep across marker"), Cross(-85,90) == ESurfaceCrossing::Middle);
        TestTrue(TEXT("Back through middle"), Cross(90,-45) == ESurfaceCrossing::Retry);
        Cross(Start-35,Start+35);
        Cross(-20,25);
        TestTrue(TEXT("Dash past finish"), Cross(Finish-15,Finish+60) == ESurfaceCrossing::Finish);
        TestTrue(TEXT("Latch"), Cross(Finish-30,Finish+15) == ESurfaceCrossing::None);
    }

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
    auto* Slime = World->SpawnActor<AGirlSaviorStickySlime>(Frame.GetLocation(), Frame.Rotator());
    FGirlSaviorRuntimeCheckpointSideContent Row;
    Row.RoomId = TEXT("Room.Slime");
    Row.SourceId = FGirlSaviorSideChallenge::Source(Row.RoomId);
    Row.FamilyId = TEXT("StickySlime");
    Row.VariantId = TEXT("Runtime.StickySlime.I.Trial");
    Row.Definition = FGirlSaviorSideChallenge::Definition(Row.FamilyId);
    Row.RewardCacheId = FGirlSaviorSideChallenge::Cache(Row.RoomId);
    if (!TestTrue(TEXT("Install once"), Slime && Slime->TryInitialize(Row,41))) { return false; }
    TestFalse(TEXT("No duplicate"), Slime->TryInitialize(Row,41));
    auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    auto* Cache = World->SpawnActor<AGirlSaviorLootCache>();
    if (!Route || !Cache) { return false; }
    Cache->CacheId = Row.RewardCacheId;
    Route->RuntimeSlime = Slime;
    Route->FloorTrialReward = Cache;
    Slime->BindReward(*Cache,*Route);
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
    TestEqual(TEXT("Dry"), Step(*Hero,-350,0), 500.f);
    TestEqual(TEXT("Approach beyond old rim"), Step(*Hero,-245,0), 325.f);
    TestEqual(TEXT("Wet"), Step(*Hero,0,0), 325.f);
    Move->SetExpeditionWalkSpeedBonus(100);
    TestEqual(TEXT("Bonus once"), Move->GetMaxSpeed(), 390.f);
    Move->SetMovementMode(MOVE_Falling);
    TestEqual(TEXT("No airborne drag"), UGirlSaviorSlimeSurfaces::WalkingFactor(Hero), 1.f);
    TestEqual(TEXT("Landing"), Step(*Hero,0,0), 390.f);
    TestEqual(TEXT("Dry cap immediately"), Step(*Hero,350,0), 600.f);
    Enemy->SetSupportWalkSpeedMultiplier(.8f);
    const float Dry = Step(*Enemy,-350,100);
    TestEqual(TEXT("Supported pursuer"), Step(*Enemy,0,100), Dry*.65f);
    Enemy->Definition->Role = EGirlSaviorEnemyRole::Shooter;
    TestEqual(TEXT("Unsupported role"), Enemy->GetCharacterMovement()->GetMaxSpeed(), Dry);
    FGirlSaviorRuntimeCheckpointSideContent Staged;
    TestFalse(TEXT("Cannot claim before finish"), Slime->TryStageRewardClaim(Staged));
    const auto Sample = [&](double X, ETeleportType Teleport = ETeleportType::None)
    {
        Hero->SetActorLocation(Frame.TransformPosition({X,0,Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2}),
            false,nullptr,Teleport);
        Slime->CheckTrial(Hero, .08f);
    };
    Sample(-560,ETeleportType::TeleportPhysics);
    Sample(-365);
    Sample(-200);
    Sample(-20);
    Sample(30);
    Sample(260);
    Sample(480);
    TestEqual(TEXT("Ordinary motion followed ordered markers"), Slime->GetTrialStage(), 2);
    Sample(505,ETeleportType::TeleportPhysics);
    TestEqual(TEXT("Short teleport over finish cancels attempt"), Slime->GetTrialStage(), 0);
    TestTrue(TEXT("No checkpoint or chest after teleport"), Route->PendingSideCheckpointRoom.IsNone() && Cache->IsHidden());
    Row.bRewardClaimed = true;
    TestFalse(TEXT("Reject claim without finish"), Slime->TryRestore(Row));
    Row.bRewardClaimed = false;
    Row.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Resolved;
    Row.MechanismStateId = TEXT("TrialComplete");
    TestTrue(TEXT("Restore closed"), Slime->TryRestore(Row) && Slime->IsTrialRewardAvailable());
    TestTrue(TEXT("Revealed anchor"), !Cache->IsHidden() && Route->IsTrapTrialRewardAvailable());
    TestTrue(TEXT("Stage only"), Slime->TryStageRewardClaim(Staged) && !Slime->Capture().bRewardClaimed);
    TestTrue(TEXT("Restore claimed"), Slime->TryRestore(Staged) && !Slime->IsTrialRewardAvailable());
    TestFalse(TEXT("No second claim"), Slime->TryStageRewardClaim(Staged));
    Step(*Hero,0,0);
    Slime->Destroy();
    TestEqual(TEXT("Unregister without moving"), Move->GetMaxSpeed(), 600.f);
    return true;
}
#endif
