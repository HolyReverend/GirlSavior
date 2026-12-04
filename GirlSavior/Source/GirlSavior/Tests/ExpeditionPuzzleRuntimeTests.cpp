#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCapriciousDoorBindingTest,
    "GirlSavior.Expeditions.Puzzles.Runtime.CapriciousDoorBinding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCapriciousDoorBindingTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    auto* NextRoom = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(850, 0, 0), FRotator::ZeroRotator);
    auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(400, 0, 0), FRotator::ZeroRotator);
    Gate->bStartsOpen = false;
    Gate->SetOpen(false);
    Room->RoomId = TEXT("Puzzle.Room");
    Room->Volume->SetBoxExtent(FVector(400, 400, 150));
    Room->bAllowsReinforcements = false;
    Room->Neighbors = {{NextRoom, Gate}};
    NextRoom->Neighbors = {{Room, Gate}};
    auto* Puzzle = World->SpawnActor<AGirlSaviorExpeditionPuzzle>();
    Puzzle->PuzzleId = TEXT("Puzzle.CapriciousDoor");
    Puzzle->RoomId = Room->RoomId;
    Puzzle->GateConnectionId = TEXT("Puzzle.ToNext");
    Puzzle->Definition = NewObject<UGirlSaviorExpeditionPuzzleDefinition>(Puzzle);
    Puzzle->RequestPoint = World->SpawnActor<AGirlSaviorPuzzleInteractionPoint>();
    Puzzle->VasePoint = World->SpawnActor<AGirlSaviorPuzzleInteractionPoint>(FVector(0, 50, 0), FRotator::ZeroRotator);
    Puzzle->RewardCache = World->SpawnActor<AGirlSaviorLootCache>(FVector(0, -50, 0), FRotator::ZeroRotator);
    Puzzle->RewardCache->CacheId = TEXT("Puzzle.Reward");
    Puzzle->RewardCache->RequiredRoomId = Room->RoomId;
    Puzzle->RewardCache->bRequiresObjective = false;
    Puzzle->RewardCache->CacheDefinition = NewObject<UGirlSaviorLootCacheDefinition>(Puzzle->RewardCache);
    Puzzle->RequestPoint->SourceId = Puzzle->Definition->RequestSourceId;
    Puzzle->VasePoint->SourceId = Puzzle->RequestPoint->SourceId;
    Puzzle->VasePoint->bMarkedVase = true;

    FText Error;
    TestFalse(TEXT("Duplicate request and vase sources cannot bind"), Puzzle->BindPuzzle(*Encounter, *Room, *Gate, Error));
    TestFalse(TEXT("A rejected bind leaves the cache unchanged"), Puzzle->RewardCache->IsHidden());
    Puzzle->VasePoint->SourceId = Puzzle->Definition->VaseSourceId;

    Puzzle->VasePoint->SetActorLocation(FVector(850, 50, 0));
    TestFalse(TEXT("The vase on the far side cannot bind"), Puzzle->BindPuzzle(*Encounter, *Room, *Gate, Error));
    Puzzle->VasePoint->SetActorLocation(FVector(0, 50, 0));

    Gate->SetOpen(true);
    TestFalse(TEXT("A gate that is already open cannot bind"), Puzzle->BindPuzzle(*Encounter, *Room, *Gate, Error));
    Gate->SetOpen(false);
    Room->bAllowsReinforcements = true;
    TestFalse(TEXT("A room admitting reinforcements cannot bind"), Puzzle->BindPuzzle(*Encounter, *Room, *Gate, Error));
    Room->bAllowsReinforcements = false;

    TestTrue(TEXT("The valid request, vase, room, gate, and cache bind"), Puzzle->BindPuzzle(*Encounter, *Room, *Gate, Error));
    TestTrue(TEXT("An unsolved puzzle hides its reward cache"), Puzzle->RewardCache->IsHidden());
    TestFalse(TEXT("Binding does not solve the puzzle"), Puzzle->IsSolved());
    TestFalse(TEXT("Binding leaves the gate shut"), Gate->IsOpen());
    TestFalse(TEXT("The loot cache is not a puzzle input"), Puzzle->OwnsPoint(*Puzzle->RewardCache));
    TestTrue(TEXT("The marked vase has a prompt"), !Puzzle->GetActionPrompt(*Puzzle->VasePoint).IsEmpty());

    Puzzle->ApplySolvedState(true);
    TestTrue(TEXT("The solved projection opens the puzzle gate"), Gate->IsOpen());
    TestTrue(TEXT("The solved projection reveals the existing cache"), !Puzzle->RewardCache->IsHidden());
    TestTrue(TEXT("The solved projection clears the vase prompt"), Puzzle->GetActionPrompt(*Puzzle->VasePoint).IsEmpty());
    Puzzle->ApplySolvedState(false);
    TestFalse(TEXT("The unsolved projection closes the gate again"), Gate->IsOpen());
    TestTrue(TEXT("The unsolved projection hides the cache again"), Puzzle->RewardCache->IsHidden());
    TestFalse(TEXT("The unsolved projection returns puzzle interaction"), Puzzle->GetActionPrompt(*Puzzle->VasePoint).IsEmpty());

    World->DestroyWorld(false);
    return true;
}

#endif
