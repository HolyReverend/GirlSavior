#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Expeditions/Puzzles/RunawayKeyLayout.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunawayKeyChaseTest, "GirlSavior.Expeditions.Puzzles.Runtime.RunawayKeyChase",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRunawayKeyChaseTest::RunTest(const FString&)
{
    using namespace GirlSavior::RunawayKey;
    FChase Key;
    const FVector Aside(-80,650,0);
    const auto Move = [&](FVector Hero, double Seconds, bool bDash = false)
    {
        Key.Advance(Hero,bDash,Seconds,500.,280.,105.);
    };
    Move(FVector::ZeroVector, 2.);
    TestTrue(TEXT("Return lane preserves plinth"), Key.Phase == EPhase::Perched);
    Move(Plinth,.35);
    TestTrue(TEXT("Visible acceleration and hop"), Key.SpeedRatio > 0 && Key.SpeedRatio < 1 && Key.Feet.Z > 36);
    Move(FirstExit - FVector(0,60,0),4.);
    TestTrue(TEXT("Cut on long frame"), Key.Phase == EPhase::Waiting && Key.Feet.Equals(FirstExit));
    Move(SecondCorner,20.);
    TestTrue(TEXT("No auto pickup"), Key.Feet.Equals(FirstExit) && !Key.HasKey() && Key.FallSeconds == FChase::FallDuration);
    const auto FirstRoute = Key.Samples;
    Key.ResetUncaught();
    Move(Plinth,.85,true);
    TestTrue(TEXT("New attempt rerolls"), Key.Samples != FirstRoute);
    const FVector Landing = Key.Feet;
    Move(Landing,.012);
    TestTrue(TEXT("End dash near key"), Key.Feet.Equals(Landing) && Key.Phase == EPhase::Waiting);
    Key.Feet.X = 1000.;
    Move(Landing,.1);
    TestTrue(TEXT("Out-of-area recovery"), Key.Phase == EPhase::Perched);
    Move(Plinth,.8,true);
    Move(FirstExit,2.,true);
    Move(Aside,.1);
    TestTrue(TEXT("Dash past keeps running"), Key.Phase == EPhase::Running);
    const FVector Cut = Key.AtDistance(Key.DistanceCm+200.);
    Move(Cut,.65);
    TestTrue(TEXT("Later cut on foot"), Key.Phase == EPhase::Waiting && FVector::Dist2D(Cut,Key.Feet)<=105.);
    bool bClear = true, bTimed = true, bRoomWide = true;
    double MaxSpeedError = 0.;
    for (int32 Seed=0; Seed<128; ++Seed)
    {
        FChase Run;
        Run.AttemptSeed = Seed;
        const double HeroSpeed = Seed%2 ? 500. : 575.;
        const auto Step = [&](double Seconds) { Run.Advance(Aside,false,Seconds,HeroSpeed,280.,105.); };
        Run.Advance(Plinth,false,0.,HeroSpeed,280.,105.);
        MaxSpeedError = FMath::Max(MaxSpeedError,FMath::Abs(Run.CruiseSpeed/HeroSpeed-1.));
        FBox Bounds(ForceInit);
        for (const FVector& Point : Run.Samples)
        {
            Bounds += Point;
            bClear &= Point.GetAbsMax() < 750. && (FMath::Abs(Point.X-Pier.X)>120. || FMath::Abs(Point.Y-Pier.Y)>120.);
        }
        bRoomWide &= Bounds.Min.X < -490 && Bounds.Min.Y < -500 && Bounds.Max.X > 490 && Bounds.Max.Y > 600;
        Step(12.);
        bTimed &= Run.Phase == EPhase::Running && Run.Fatigue == 0. && Run.SpeedRatio == 1.;
        Step(1.5);
        bTimed &= Run.Fatigue == .5 && Run.SpeedRatio < 1. && Run.SpeedRatio > .2;
        Step(1.49);
        bTimed &= Run.Phase == EPhase::Running;
        Step(.011);
        bTimed &= Run.Phase == EPhase::Waiting && Run.Feet.Equals(SecondCorner) && Run.ElapsedSeconds == 15.;
        Step(30.);
        bTimed &= Run.Feet.Equals(SecondCorner) && Run.Phase == EPhase::Waiting;
    }
    AddInfo(FString::Printf(TEXT("128 paths, maximum relative cruise speed error %.4f"),MaxSpeedError));
    TestTrue(TEXT("Hero pace within five percent"), MaxSpeedError < .05);
    TestTrue(TEXT("Routes clear pier and walls"), bClear);
    TestTrue(TEXT("All routes use full room"), bRoomWide);
    TestTrue(TEXT("Fatigue at 12, rest at 15, wait indefinitely"), bTimed);
    Key.Phase = EPhase::Captured;
    Key.ResetUncaught();
    TestTrue(TEXT("Interruption keeps the held key"), Key.HasKey());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunawayKeyRestoreTest, "GirlSavior.Expeditions.Puzzles.Runtime.RunawayKeyRestore",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRunawayKeyRestoreTest::RunTest(const FString&)
{
    using namespace GirlSavior::RunawayKey;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    auto* Next = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(1800,0,0), FRotator::ZeroRotator);
    auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(900,0,150), FRotator::ZeroRotator);
    Gate->bStartsOpen = false;
    Gate->SetOpen(false);
    Room->RoomId = TEXT("Key.Room");
    Room->Volume->SetBoxExtent(FVector(900,900,300));
    Room->bAllowsReinforcements = false;
    Room->Neighbors = {{Next, Gate}};
    Next->Neighbors = {{Room, Gate}};
    auto* Puzzle = World->SpawnActor<AGirlSaviorExpeditionPuzzle>();
    Puzzle->Definition = LoadObject<UGirlSaviorExpeditionPuzzleDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_RunawayKey_I.DA_Puzzle_RunawayKey_I"));
    if (!TestTrue(TEXT("Saved key definition"), Puzzle->IsRunawayKey())) { return false; }
    Puzzle->PuzzleId = TEXT("Key.I");
    Puzzle->RoomId = Room->RoomId;
    Puzzle->GateConnectionId = TEXT("Key.Gate");
    Puzzle->RequestPoint = World->SpawnActor<AGirlSaviorPuzzleInteractionPoint>(Lock + ActionHeight, FRotator::ZeroRotator);
    Puzzle->CatchPoint = World->SpawnActor<AGirlSaviorPuzzleInteractionPoint>(Plinth + ActionHeight, FRotator::ZeroRotator);
    Puzzle->RequestPoint->SourceId = Puzzle->Definition->GetPrimarySourceId();
    Puzzle->CatchPoint->SourceId = Puzzle->Definition->GetSecondarySourceId();
    auto* Chest = World->SpawnActor<AGirlSaviorLootCache>(Cache, FRotator::ZeroRotator);
    Puzzle->RewardCache = Chest;
    Chest->CacheId = TEXT("Key.Cache");
    Chest->RequiredRoomId = Room->RoomId;
    Chest->bRequiresObjective = false;
    Chest->CacheDefinition = NewObject<UGirlSaviorLootCacheDefinition>(Chest);
    FText Error;
    for (int32 Bind = 0; Bind < 2; ++Bind)
    {
        if (!TestTrue(TEXT("Repeatable binding"), Puzzle->BindPuzzle(*Encounter, *Room, *Gate, Error))) { return false; }
        TestEqual(TEXT("One art kit remains"), Puzzle->GetComponentsByTag(UActorComponent::StaticClass(), TEXT("RunawayKeyArt")).Num(), 9);
    }
    const FName Variant(TEXT("Hunt.Stonebreaker.Variant.RunawayKeyI"));
    const TArray<FGirlSaviorMaterialAward> Awards = {{TEXT("TwilightAlloyShard"), 2}};
    TestEqual(TEXT("A tier I spur adds its own bonus to the gate award"),
        GirlSavior::Puzzles::GetTableSideAwards(Awards,true)[0].Count, 3);
    FGirlSaviorRunLootSnapshot Loot;
    auto& Reward = Loot.Caches.Add(Chest->CacheId);
    Reward.ResolvedAwards = Awards;
    FGirlSaviorExpeditionCheckpointPuzzle Saved;
    if (!TestTrue(TEXT("Capture before approach"), Puzzle->TryCaptureCheckpoint(Loot, FamilyId, Variant, Awards, Saved))) { return false; }
    const auto CanRestore = [&] { return Puzzle->CanRestoreCheckpoint(Saved,Loot,FamilyId,Variant,Awards,Saved.bSolved); };
    TestTrue(TEXT("Initial state"), CanRestore() && !Saved.SwitchMask && !Saved.bSolved && Chest->IsHidden());
    Saved.SwitchMask = 2;
    TestFalse(TEXT("Reject unrelated bits"), CanRestore());
    Saved.SwitchMask = 1;
    TestTrue(TEXT("Held snapshot"), CanRestore());
    Puzzle->ApplyCheckpoint(Saved);
    TestTrue(TEXT("Silent held projection"), Puzzle->HasCapturedKey() && !Gate->IsOpen() && Chest->IsHidden()
        && Puzzle->GetActionPrompt(*Puzzle->CatchPoint).IsEmpty()
        && Puzzle->GetActionPrompt(*Puzzle->RequestPoint).ToString() == TEXT("Вставить ключ"));
    Saved.bSolved = true;
    TestFalse(TEXT("A locked chest cannot represent an open gate"), CanRestore());
    Loot.UnlockedPuzzleCacheId = Chest->CacheId;
    Saved.SwitchMask = 0;
    TestFalse(TEXT("Insert requires a catch"), CanRestore());
    Saved.SwitchMask = 1;
    TestTrue(TEXT("Solved and unclaimed"), CanRestore());
    Puzzle->ApplyCheckpoint(Saved);
    TestTrue(TEXT("Silent solved projection"), Gate->IsOpen() && !Chest->IsHidden() && !Puzzle->IsActorTickEnabled());
    Reward.bOpened = true;
    TestTrue(TEXT("Claimed chest with same assignment"), CanRestore());
    Saved.InputOrder.Swap(0,1);
    TestFalse(TEXT("Changed actions rejected"), CanRestore());
    return true;
}
#endif
