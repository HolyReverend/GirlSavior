#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Puzzles/CapriciousDoorLap.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Sound/SoundBase.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCapriciousDoorLapTest, "GirlSavior.Expeditions.Puzzles.Runtime.CapriciousLap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCapriciousDoorLapTest::RunTest(const FString&)
{
    using namespace GirlSavior::CapriciousDoor;
    using EStep = FLap::EResult;
    for (int32 Start = 0; Start < PrintCount; ++Start)
    {
        for (const int32 Sign : {-1, 1})
        {
            FLap Lap(Sign);
            double Now = 10.;
            const auto Feet = [&](int32 Offset) { return FVector2D(PrintOffset(Start + Sign * Offset)); };
            const auto Step = [&](int32 Offset) { return Lap.Sample(Feet(Offset), Now); };
            TestTrue(TEXT("Direction is assigned before the first contact"),
                Step(0) == EStep::Advanced && Lap.Start == Start && Lap.Direction == Sign);
            const auto Green = Lap.FeedbackAt(Now + .08);
            TestTrue(TEXT("Jade fades up on a valid contact"), Green.RecentProgress > 0.f && Green.RecentProgress < 1.f);
            Now += .2;
            TestTrue(TEXT("The very first wrong neighbour fails"),
                Step(-1) == EStep::Reset && Lap.FeedbackAt(Now).ErrorIndex == (Start-Sign+PrintCount)%PrintCount);
            Lap.Interrupt();
            TestTrue(TEXT("The failure peaks before the marks fade out"),
                Lap.FeedbackAt(Now + .1).Failure > 0.f && Lap.FeedbackAt(Now + .1).Failure < 1.f
                && Lap.FeedbackAt(Now + .24).Failure == 1.f && Lap.FeedbackAt(Now + .24).Visibility == 1.f
                && Lap.FeedbackAt(Now + .6).Visibility > 0.f && Lap.FeedbackAt(Now + .6).Visibility < 1.f);
            for (double Time : {.86, 1.8, 3.34})
            {
                TestTrue(TEXT("All marks vanish and early contacts have no effect"),
                    Lap.FeedbackAt(Now + Time).Visibility == 0.f && !Lap.IsReady(Now + Time)
                    && Lap.Sample(Feet(3), Now + Time) == EStep::Unchanged && !Lap.Count);
            }
            TestTrue(TEXT("Return is smooth and still locked"), Lap.FeedbackAt(Now + 3.7).Visibility > 0.f
                && Lap.FeedbackAt(Now + 3.7).Visibility < 1.f && Lap.Sample(Feet(6), Now + 3.99) == EStep::Unchanged);
            Now += 4.;
            TestTrue(TEXT("A new start has no hidden contact history"),
                Lap.IsReady(Now) && Step(0) == EStep::Advanced && Lap.Count == 1 && Lap.Direction == Sign);
            TestTrue(TEXT("Aim and idle do not step"), Step(0) == EStep::Unchanged);
            for (int32 I = 1; I < PrintCount; ++I)
            {
                TestTrue(TEXT("Neither adjacent landing is skipped"), Step(I) == EStep::Advanced && Lap.Count == I + 1
                    && Lap.Direction == Sign);
                const FVector2D Gap = (Feet(I) + Feet(I+1)) * .5;
                TestTrue(TEXT("Moving inside gap and back to current print preserves progress"),
                    Lap.Sample(Gap, Now) == EStep::Unchanged && Step(I) == EStep::Unchanged && Lap.Count == I+1);
            }
            TestTrue(TEXT("Only return to first closes"), Step(PrintCount) == EStep::Completed);
            Lap.Clear();
            Step(0);
            Step(1);
            TestTrue(TEXT("Reverse reports the contact and discards progress"),
                Step(0) == EStep::Reset && Lap.FeedbackAt(Now).ErrorIndex == Start && !Lap.Count);
            TestFalse(TEXT("No immediate retry on reversal"), Lap.IsReady(Now));
            Now += 4.;
            Step(0);
            TestTrue(TEXT("Outer departure"), Lap.Sample(Feet(0) * 1.4, Now) == EStep::Reset
                && Lap.FeedbackAt(Now).ErrorIndex == Start && !Lap.Count);
            Now += 4.;
            Step(0);
            TestTrue(TEXT("Inner departure"), Lap.Sample(Feet(0) * .6, Now) == EStep::Reset && !Lap.Count);
            Now += 4.;
            Step(0);
            TestTrue(TEXT("Cutting across the bust is not a lap"), Step(6) == EStep::Reset && !Lap.Count);
            Now += 4.;
            Step(0);
            Step(1);
            Lap.Clear();
            TestTrue(TEXT("After interruption the current print starts a fresh lap"),
                Step(2) == EStep::Advanced && Lap.Count == 1 && Lap.Direction == Sign);
            Lap.Clear();
            Lap.Sample((Feet(0)+Feet(1))*.5, Now);
            Lap.Interrupt();
            TestTrue(TEXT("Movement between gaps during combat cannot count as a step"),
                Lap.Sample((Feet(1)+Feet(2))*.5, Now+1.) == EStep::Unchanged && !Lap.Count);
        }
    }
    int32 Clockwise = 0;
    for (int32 Seed = 0; Seed < 8192; ++Seed)
    {
        const int32 Direction = ChoosePrintDirection(Seed);
        if (Direction == 1) { ++Clockwise; }
        else if (Direction != -1) { AddError(TEXT("Non-unit direction")); return false; }
    }
    AddInfo(FString::Printf(TEXT("Clockwise %d of 8192 route seeds"), Clockwise));
    TestTrue(TEXT("Both draws are balanced over the sample"), FMath::Abs(Clockwise - 4096) < 200);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCapriciousDoorStatueTest, "GirlSavior.Expeditions.Puzzles.Runtime.CapriciousStatue",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCapriciousDoorStatueTest::RunTest(const FString&)
{
    using namespace GirlSavior::CapriciousDoor;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    auto* Next = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(1800,0,0), FRotator::ZeroRotator);
    auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(900,0,150), FRotator::ZeroRotator);
    Gate->bStartsOpen = false;
    Gate->SetOpen(false);
    Room->RoomId = TEXT("Door.Room");
    Room->Volume->SetBoxExtent(FVector(900,900,300));
    Room->bAllowsReinforcements = false;
    Room->Neighbors = {{Next, Gate}};
    Next->Neighbors = {{Room, Gate}};
    auto* Puzzle = World->SpawnActorDeferred<AGirlSaviorExpeditionPuzzle>(AGirlSaviorExpeditionPuzzle::StaticClass(), FTransform::Identity);
    Puzzle->Definition = LoadObject<UGirlSaviorExpeditionPuzzleDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_CapriciousDoor_Vase_I.DA_Puzzle_CapriciousDoor_Vase_I"));
    if (!TestTrue(TEXT("Saved request retains the cough and both clues"), Puzzle->Definition && Puzzle->Definition->SolveSound
        && !Puzzle->Definition->StatueRequest.IsEmpty() && !Puzzle->Definition->StatueHint.IsEmpty())) { return false; }
    Puzzle->PuzzleId = TEXT("Door.I");
    Puzzle->RoomId = Room->RoomId;
    Puzzle->GateConnectionId = TEXT("Door.Gate");
    Puzzle->RequestPoint = World->SpawnActor<AGirlSaviorPuzzleInteractionPoint>(FVector(650,400,90), FRotator::ZeroRotator);
    Puzzle->StatuePoint = World->SpawnActor<AGirlSaviorPuzzleInteractionPoint>(FVector(-180,420,90), FRotator::ZeroRotator);
    Puzzle->RequestPoint->SourceId = Puzzle->Definition->GetPrimarySourceId();
    Puzzle->StatuePoint->SourceId = StatueSourceId;
    auto* Chest = World->SpawnActor<AGirlSaviorLootCache>(FVector(450,-430,0), FRotator::ZeroRotator);
    Puzzle->RewardCache = Chest;
    Chest->CacheId = TEXT("Door.Cache");
    Chest->RequiredRoomId = Room->RoomId;
    Chest->bRequiresObjective = false;
    Chest->CacheDefinition = NewObject<UGirlSaviorLootCacheDefinition>(Chest);
    Puzzle->FinishSpawning(FTransform::Identity);
    FText Error;
    for (int32 Bind = 0; Bind < 2; ++Bind)
    {
        if (!TestTrue(TEXT("Repeatable binding"), Puzzle->BindPuzzle(*Encounter, *Room, *Gate, Error))) { return false; }
        TestEqual(TEXT("One local fill even after a rebind"), TInlineComponentArray<UPointLightComponent*>(Puzzle).Num(), 1);
        TestTrue(TEXT("Only the request accepts an action"), Puzzle->GetActionPrompt(*Puzzle->StatuePoint).IsEmpty()
            && !Puzzle->GetActionPrompt(*Puzzle->RequestPoint).IsEmpty());
    }
    const FName Variant(TEXT("Hunt.Stonebreaker.Variant.CapriciousDoorI"));
    const FName Family(TEXT("Hunt.Stonebreaker.Family.CapriciousDoor"));
    const TArray<FGirlSaviorMaterialAward> Awards = {{TEXT("TwilightAlloyShard"), 2}};
    FGirlSaviorRunLootSnapshot Loot;
    auto& Reward = Loot.Caches.Add(Chest->CacheId);
    Reward.ResolvedAwards = Awards;
    FGirlSaviorExpeditionCheckpointPuzzle Saved;
    if (!TestTrue(TEXT("Capture before approach"), Puzzle->TryCaptureCheckpoint(Loot, Family, Variant, Awards, Saved))) { return false; }
    const auto CanRestore = [&] { return Puzzle->CanRestoreCheckpoint(Saved,Loot,Family,Variant,Awards,Saved.bSolved); };
    TestTrue(TEXT("The pair identifies a statue"), CanRestore() && Saved.InputOrder[1] == StatueSourceId);
    Saved.InputOrder[1] = Puzzle->Definition->VaseSourceId;
    TestFalse(TEXT("The other request cannot restore on this anchor"), CanRestore());
    Saved.InputOrder[1] = StatueSourceId;
    const auto Before = Saved;
    Saved.bSolved = true;
    TestFalse(TEXT("Locked reward conflicts with completion"), CanRestore());
    Loot.UnlockedPuzzleCacheId = Chest->CacheId;
    TestTrue(TEXT("Closed chest"), CanRestore());
    Puzzle->ApplyCheckpoint(Saved);
    TestTrue(TEXT("Gate open before claim"), Gate->IsOpen() && !Chest->IsHidden() && !Puzzle->IsActorTickEnabled());
    Reward.bOpened = true;
    TestTrue(TEXT("Opened chest"), CanRestore());
    Puzzle->ApplyCheckpoint(Before);
    TestTrue(TEXT("Rewind leaves an empty lap and no chest"), !Gate->IsOpen() && !Puzzle->GetLapProgress() && Chest->IsHidden());
    return true;
}
#endif
