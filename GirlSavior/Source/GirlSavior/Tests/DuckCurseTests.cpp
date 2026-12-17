#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Characters/GirlSaviorCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDuckContactTest, "GirlSavior.Expeditions.DuckCurse.ContactAndTrial",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDuckContactTest::RunTest(const FString& Parameters)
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
    auto* Floor = World->SpawnActor<AGirlSaviorDuckCurse>(Frame.GetLocation(), Frame.Rotator());
    FGirlSaviorRuntimeCheckpointSideContent Row;
    Row.RoomId = TEXT("Room.Floor");
    Row.SourceId = FGirlSaviorSideChallenge::Source(Row.RoomId);
    Row.FamilyId = TEXT("DuckCurse");
    Row.VariantId = TEXT("Runtime.DuckCurse.I.Trial");
    Row.Definition = FGirlSaviorSideChallenge::Definition(Row.FamilyId);
    Row.RewardCacheId = FGirlSaviorSideChallenge::Cache(Row.RoomId);
    if (!TestTrue(TEXT("Install once"), Floor && Floor->TryInitialize(Row,41))) { return false; }
    TestFalse(TEXT("No duplicate"), Floor->TryInitialize(Row,41));
    auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    auto* Cache = World->SpawnActor<AGirlSaviorLootCache>();
    if (!Route || !Cache) { return false; }
    Cache->CacheId = Row.RewardCacheId;
    Route->RuntimeDuckCurse = Floor;
    Route->FloorTrialReward = Cache;
    Floor->BindReward(*Cache,*Route);
    TestTrue(TEXT("Concealed anchor remains valid for admission"), Cache->IsHidden()
        && Cache->InteractionVolume->IsQueryCollisionEnabled() && !Route->IsTrapTrialRewardAvailable());
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(Frame.TransformPosition({-400,0,90}), FRotator::ZeroRotator);
    if (!Hero) { return false; }
    const auto Move = [&](double X, double Y = 0., bool bGround = true, float Time = .02f)
    {
        Floor->Advance(*Hero, FVector(X,Y,0), bGround, Time);
    };
    Move(-620);
    Move(-500);
    Move(-365,80);
    Move(-365,20);
    TestTrue(TEXT("Side step activates the intermediate marker"), Floor->GetTrialStage() == 2);
    Floor->LeaveRoom();
    Move(-620);
    Move(-500);
    Move(-215,0,false);
    TestFalse(TEXT("Flyover and broken path"), Hero->IsDuckCurseActive() || Floor->GetTrialStage() != 0);
    Move(-215);
    TestTrue(TEXT("Landing activates seal"), Hero->IsDuckCurseActive());
    Move(100,0,true,.5f);
    Move(-215,0,true,.5f);
    TestEqual(TEXT("No extension on return"), Floor->Capture().PhaseRemainingSeconds, 1.5);
    const auto Active = Floor->Capture();
    Move(-215,0,true,1.5f);
    Move(-215);
    TestFalse(TEXT("No retrigger while occupied"), Hero->IsDuckCurseActive());
    Floor->LeaveRoom();
    TestTrue(TEXT("Restore actual remainder"), Floor->TryRestore(Active)
        && Floor->Capture().PhaseRemainingSeconds == 1.5 && Floor->GetTrialStage() == 0);
    Floor->LeaveRoom();
    TestEqual(TEXT("Clear before adjacent checkpoint"), Floor->Capture().PhaseRemainingSeconds, 0.);
    Move(-610);
    Move(-510);
    Move(-430,-210);
    Move(300,-210);
    Move(405);
    TestFalse(TEXT("Dry detour"), Hero->IsDuckCurseActive() || Floor->IsTrialComplete());
    Move(-630,-450);
    Move(-610);
    Floor->bTeleported = true;
    Move(200);
    TestFalse(TEXT("Teleport over seal"), Hero->IsDuckCurseActive());
    Move(-620,-630);
    Move(-610);
    Move(-505);
    Move(-390);
    Move(-45);
    TestTrue(TEXT("Swept ground entry"), Hero->IsDuckCurseActive() && Floor->GetTrialStage() == 2);
    Move(300,0,true,2.5f);
    Move(410);
    TestTrue(TEXT("Finish after recovery"), Floor->IsTrialComplete() && !Hero->IsDuckCurseActive());
    Floor->Tick(.4f);
    TestTrue(TEXT("Closed chest published"), Route->IsTrapTrialRewardAvailable());
    FGirlSaviorRuntimeCheckpointSideContent Claim;
    TestTrue(TEXT("Claim once"), Floor->TryStageRewardClaim(Claim) && Floor->TryRestore(Claim)
        && !Floor->TryStageRewardClaim(Claim));
    Claim.PhaseRemainingSeconds = 2.51;
    TestFalse(TEXT("Reject invalid clock"), Floor->TryRestore(Claim));
    return true;
}
#endif
