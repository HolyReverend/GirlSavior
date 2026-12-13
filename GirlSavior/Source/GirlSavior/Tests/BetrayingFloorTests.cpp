#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorBetrayingFloorTest, "GirlSavior.Expeditions.Traps.BetrayingFloor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorBetrayingFloorTest::RunTest(const FString& Parameters)
{
    using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Isolated collision world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Floor = World->SpawnActor<AGirlSaviorBetrayingFloor>(FVector(250, -300, 100), FRotator(0, 90, 0));
    if (!TestNotNull(TEXT("Runtime floor actor"), Floor))
    {
        return false;
    }
    FGirlSaviorRuntimeCheckpointSideContent Ready;
    Ready.RoomId = TEXT("Room.16");
    Ready.SourceId = TEXT("Trap.16");
    Ready.FamilyId = TEXT("BetrayingFloor");
    Ready.VariantId = TEXT("Trial");
    Ready.Definition = FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Ready.RewardCacheId = TEXT("Cache.16");
    TestFalse(TEXT("Reject undersized envelope before publishing collision"), Floor->TryInitialize(Ready, {999, 1000}));
    if (!TestTrue(TEXT("Materialize at minimum size"), Floor->TryInitialize(Ready, {1000, 1000})))
    {
        return false;
    }
    const int32 ComponentCount = Floor->GetComponents().Num();
    TestFalse(TEXT("Cannot add a second floor"), Floor->TryInitialize(Ready, {2400, 2400}));
    const auto WorldPoint = [Floor](FVector Point) { return Floor->GetActorTransform().TransformPosition(Point); };
    const auto TraceFloor = [&](double X, double Y, double ExpectedZ)
    {
        FHitResult Hit;
        const bool bHit = World->LineTraceSingleByObjectType(Hit, WorldPoint({X, Y, 20}), WorldPoint({X, Y, -100}),
            FCollisionObjectQueryParams(ECC_WorldStatic));
        TestTrue(FString::Printf(TEXT("Local support at (%.0f, %.0f) has height %.0f"), X, Y, ExpectedZ),
            bHit && Hit.GetActor() == Floor && FMath::IsNearlyEqual(Hit.ImpactPoint.Z, WorldPoint({X, Y, ExpectedZ}).Z, 0.1));
        return Hit;
    };
    TraceFloor(0, 0, 0);
    TraceFloor(0, -180, 0);
    TraceFloor(0, 140, -60);
    TraceFloor(0, 285, -30);
    TraceFloor(0, 410, 0);

    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(WorldPoint({-200, 0, 90}), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Native hero"), Hero))
    {
        return false;
    }
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    Hero->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals(), EGirlSaviorFaction::Hero);
    const auto StepOn = [&](double X, double Y, double Z)
    {
        const FHitResult Hit = TraceFloor(X, Y, Z);
        Hero->SetActorLocation(WorldPoint({X, Y, Z + 90}), false, nullptr, ETeleportType::TeleportPhysics);
        Hero->GetCapsuleComponent()->UpdateOverlaps();
        Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        auto Base = MovementBaseUtility::GetMovementBaseDataFromHitResult(&Hit);
        Hero->SetBase(&Base);
        Floor->Tick(0.01f);
    };

    StepOn(-200, 0, 0);
    TestTrue(TEXT("Explicit trial start"), Floor->TryStartTrial(*Hero));
    StepOn(0, -180, 0);
    StepOn(190, 0, 0);
    StepOn(340, 210, 0);
    TestTrue(TEXT("Bypass never counts"), Floor->Capture().Phase == EPhase::Ready && !Floor->IsTrialRewardAvailable());
    StepOn(-200, 0, 0);
    TestTrue(TEXT("Retry after bypass"), Floor->TryStartTrial(*Hero));
    StepOn(0, 0, 0);
    const auto Warning = Floor->Capture();
    TestTrue(TEXT("First grounded step starts one game second"),
        Warning.Phase == EPhase::Active && Warning.PhaseRemainingSeconds == 1.0);
    StepOn(190, 0, 0);
    StepOn(340, 210, 0);
    auto Saved = Floor->Capture();
    TestTrue(TEXT("Finish is independent of collapse"), Saved.MechanismStateId == TEXT("Warning.TrialComplete"));
    Saved.PhaseRemainingSeconds = 0.125;
    TestTrue(TEXT("Restore late warning"), Floor->TryRestore(Saved));
    auto Invalid = Saved;
    Invalid.SourceId = TEXT("DifferentSource");
    TestFalse(TEXT("Reject another trap"), Floor->TryRestore(Invalid));
    Invalid = Saved;
    Invalid.PhaseRemainingSeconds = 1.01;
    TestFalse(TEXT("Reject a longer deadline"), Floor->TryRestore(Invalid));
    TestEqual(TEXT("Rejected writes leave remaining time intact"), Floor->Capture().PhaseRemainingSeconds, 0.125);
    TraceFloor(0, 0, 0);
    Floor->Tick(0.0625f);
    TestEqual(TEXT("Remaining game time"), Floor->Capture().PhaseRemainingSeconds, 0.0625);
    Floor->Tick(0.0625f);
    TraceFloor(0, 0, -60);
    TraceFloor(0, -180, 0);
    TestTrue(TEXT("Completed trial exposes one claim"), Floor->IsTrialRewardAvailable());
    FGirlSaviorRuntimeCheckpointSideContent Candidate;
    TestTrue(TEXT("Prepare cache transaction"), Floor->TryStageRewardClaim(Candidate));
    TestFalse(TEXT("Staging does not consume"), Floor->Capture().bRewardClaimed);
    TestTrue(TEXT("Apply verified transaction"), Floor->TryRestore(Candidate));
    TestFalse(TEXT("No duplicate claim"), Floor->TryStageRewardClaim(Candidate));
    TestEqual(TEXT("Restores reuse components"), Floor->GetComponents().Num(), ComponentCount);
    return true;
}

#endif
