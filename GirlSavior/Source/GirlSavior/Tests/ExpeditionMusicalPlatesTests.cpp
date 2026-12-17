#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDisplay.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace
{
using ESymbol = EGirlSaviorMusicalPlateSymbol;
using EMusicalPlatesPhase = EGirlSaviorMusicalPlatesPhase;
using EStep = EGirlSaviorMusicalPlatesStep;

UGirlSaviorMusicalPlatesDefinition* MakeTierThree()
{
    auto* Definition = NewObject<UGirlSaviorMusicalPlatesDefinition>();
    Definition->Tier = 3;
    Definition->Sequence = {ESymbol::Square, ESymbol::Star, ESymbol::Triangle, ESymbol::Square, ESymbol::Star, ESymbol::Circle};
    Definition->FirstPhraseLength = 3;
    return Definition;
}

void FinishShow(FGirlSaviorMusicalPlatesAttempt& Attempt, const UGirlSaviorMusicalPlatesDefinition& Definition)
{
    for (int32 Segment = 1; Segment < 2 * Definition.Sequence.Num(); ++Segment)
    {
        Attempt.AdvanceShow(Definition, Segment);
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorMusicalPlatesTimingTest,
    "GirlSavior.Expeditions.Puzzles.Runtime.MusicalPlates.Timing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorMusicalPlatesTimingTest::RunTest(const FString& Parameters)
{
    const auto* TierOne = NewObject<UGirlSaviorMusicalPlatesDefinition>();
    auto* TierThree = MakeTierThree();
    FText Error;
    TestTrue(TEXT("Tier I definition is valid"), TierOne->IsValidDefinition(Error));
    TestTrue(TEXT("Tier III definition is valid"), TierThree->IsValidDefinition(Error));
    TestEqual(TEXT("Signal lasts 0.65 seconds by default"), TierOne->SignalSeconds, 0.65f);
    TestEqual(TEXT("Ordinary gap lasts 0.25 seconds by default"), TierOne->BetweenSignalsSeconds, 0.25f);
    TestEqual(TEXT("Phrase gap lasts 0.50 seconds by default"), TierThree->BetweenPhrasesSeconds, 0.5f);

    FGirlSaviorMusicalPlatesAttempt Attempt;
    Attempt.StartShow(*TierOne, 0.0);
    TestEqual(TEXT("First note starts immediately"), Attempt.GetActiveShowIndex(), 0);
    TestFalse(TEXT("First note still shows just before 0.65"), Attempt.AdvanceShow(*TierOne, 0.649));
    TestTrue(TEXT("First note ends just after 0.65"), Attempt.AdvanceShow(*TierOne, 0.651));
    TestEqual(TEXT("Nothing lights during the gap"), Attempt.GetActiveShowIndex(), INDEX_NONE);
    TestFalse(TEXT("Ordinary pause still in effect before 0.25"), Attempt.AdvanceShow(*TierOne, 0.900));
    TestTrue(TEXT("Second note appears after an ordinary pause"), Attempt.AdvanceShow(*TierOne, 0.902));
    TestEqual(TEXT("Second note active"), Attempt.GetActiveShowIndex(), 1);
    TestTrue(TEXT("Input starts as soon as the last note ends"), Attempt.AdvanceShow(*TierOne, 1.553));
    TestTrue(TEXT("Accepting input after Tier I"), Attempt.GetPhase() == EMusicalPlatesPhase::AcceptingInput);

    Attempt.StartShow(*TierThree, 0.0);
    for (int32 Segment = 1; Segment <= 5; ++Segment)
    {
        Attempt.AdvanceShow(*TierThree, Segment);
    }
    TestEqual(TEXT("End of first phrase leaves the display dark"), Attempt.GetActiveShowIndex(), INDEX_NONE);
    TestFalse(TEXT("A quarter second is insufficient for the phrase break"), Attempt.AdvanceShow(*TierThree, 5.25));
    TestFalse(TEXT("Phrase break continues at 0.499 seconds"), Attempt.AdvanceShow(*TierThree, 5.499));
    TestTrue(TEXT("Second phrase begins after half a second"), Attempt.AdvanceShow(*TierThree, 5.5));
    TestEqual(TEXT("Second phrase repeats the first symbol at position four"), Attempt.GetActiveShowIndex(), 3);
    TestFalse(TEXT("A skipped frame still leaves the new signal time to render"), Attempt.AdvanceShow(*TierThree, 5.501));

    TierThree->Sequence[3] = ESymbol::Triangle;
    TestFalse(TEXT("Adjacent repeats across the phrase break are invalid"), TierThree->IsValidDefinition(Error));
    TierThree->Sequence[3] = static_cast<ESymbol>(255);
    TestFalse(TEXT("An unknown symbol is invalid"), TierThree->IsValidDefinition(Error));
    TierThree->Sequence[3] = ESymbol::Square;
    TierThree->FirstPhraseLength = 2;
    TestFalse(TEXT("Tier III needs two groups of three"), TierThree->IsValidDefinition(Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorMusicalPlatesMiddlePhraseTest,
    "GirlSavior.Expeditions.Puzzles.Runtime.MusicalPlates.MiddlePhrase",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorMusicalPlatesMiddlePhraseTest::RunTest(const FString&)
{
    auto* Definition = LoadObject<UGirlSaviorMusicalPlatesDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_MusicalPlates_II.DA_Puzzle_MusicalPlates_II"));
    FText Error;
    const TArray<ESymbol> Expected = {ESymbol::Triangle, ESymbol::Square, ESymbol::Circle};
    if (!TestTrue(TEXT("Saved one-bank middle phrase"), Definition && Definition->Tier == 2
        && Definition->Sequence == Expected && Definition->FirstPhraseLength == 3 && Definition->IsValidDefinition(Error)))
    {
        return false;
    }
    auto* Invalid = DuplicateObject(Definition, GetTransientPackage());
    Invalid->FirstPhraseLength = 2;
    TestFalse(TEXT("II cannot split the three notes"), Invalid->IsValidDefinition(Error));
    Invalid->FirstPhraseLength = 3;
    Invalid->Sequence.Pop();
    TestFalse(TEXT("II cannot omit the final note"), Invalid->IsValidDefinition(Error));

    FGirlSaviorMusicalPlatesAttempt Attempt;
    Attempt.StartShow(*Definition, 0);
    FinishShow(Attempt, *Definition);
    for (int32 Miss = 1; Miss <= 2; ++Miss)
    {
        const double Now = Miss * 10.;
        TestTrue(TEXT("First step after playback or recovery"), Attempt.EnterPlate(*Definition, ESymbol::Triangle, Now - 1.) == EStep::Correct);
        TestTrue(TEXT("Star misses the second slot"), Attempt.EnterPlate(*Definition, ESymbol::Star, Now) == EStep::Wrong
            && Attempt.GetPhase() == EMusicalPlatesPhase::Recovering && Attempt.GetErrorStep() == 1 && Attempt.GetEnteredCount() == 0);
        TestEqual(TEXT("Unlock only on second miss"), Attempt.IsHintAvailable(), Miss == 2);
        TestFalse(TEXT("Cannot pin the answer during recovery"), Attempt.TryRevealHint());
        Attempt.StartShow(*Definition, Now + .2);
        TestTrue(TEXT("Cannot skip the pause with Show"), Attempt.GetPhase() == EMusicalPlatesPhase::Recovering);
        TestFalse(TEXT("Red ends before input resumes"), Attempt.FinishRecoveryIfDue(Now + .5));
        TestTrue(TEXT("Direct entry during wait has no effect"),
            Attempt.EnterPlate(*Definition, ESymbol::Triangle, Now + 1.) == EStep::Ignored && Attempt.GetErrorCount() == Miss);
        TestFalse(TEXT("Last frame of rest"), Attempt.FinishRecoveryIfDue(Now + 1.999));
        TestTrue(TEXT("Resume after exactly two seconds"), Attempt.FinishRecoveryIfDue(Now + 2.)
            && Attempt.GetPhase() == EMusicalPlatesPhase::AcceptingInput && Attempt.GetErrorStep() == INDEX_NONE);
    }
    TestTrue(TEXT("Pin"), Attempt.TryRevealHint());
    Attempt.ResetAttempt();
    Attempt.StartShow(*Definition, 0);
    FinishShow(Attempt, *Definition);
    TestTrue(TEXT("Hint survives the interruption and replay"), Attempt.IsHintRevealed() && Attempt.GetErrorCount() == 2);
    for (int32 Index = 0; Index < Expected.Num(); ++Index)
    {
        TestTrue(TEXT("Only the final circle completes II"),
            Attempt.EnterPlate(*Definition, Expected[Index], 30. + Index) == (Index == 2 ? EStep::Complete : EStep::Correct));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorMusicalPlatesEntryTest,
    "GirlSavior.Expeditions.Puzzles.Runtime.MusicalPlates.GroundedEntryAndRetry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorMusicalPlatesEntryTest::RunTest(const FString& Parameters)
{
    const auto* Definition = MakeTierThree();
    FGirlSaviorMusicalPlatesAttempt Attempt;
    Attempt.StartShow(*Definition, 0.0);
    Attempt.SampleGroundedEntry({}, true);
    TestFalse(TEXT("Entering during the show does not submit a step"), Attempt.SampleGroundedEntry(ESymbol::Square, true));
    FinishShow(Attempt, *Definition);
    TestFalse(TEXT("Held across the finish of the show"), Attempt.SampleGroundedEntry(ESymbol::Square, true));
    TestFalse(TEXT("Stepping straight from one plate to another cannot submit"), Attempt.SampleGroundedEntry(ESymbol::Star, true));
    Attempt.SampleGroundedEntry({}, true);
    TestFalse(TEXT("An airborne crossing cannot submit"), Attempt.SampleGroundedEntry(ESymbol::Square, false));
    TestFalse(TEXT("Landing on the plate does not count as a grounded entry"), Attempt.SampleGroundedEntry(ESymbol::Square, true));

    const auto WalkOnto = [&Attempt, Definition](ESymbol Symbol)
    {
        Attempt.SampleGroundedEntry({}, true);
        return Attempt.SampleGroundedEntry(Symbol, true) ? Attempt.EnterPlate(*Definition, Symbol, 20.) : EStep::Ignored;
    };
    for (int32 Step = 0; Step < 5; ++Step)
    {
        TestTrue(FString::Printf(TEXT("Tier III correct step %d"), Step + 1), WalkOnto(Definition->Sequence[Step]) == EStep::Correct);
        TestFalse(TEXT("Standing samples do not add another step"), Attempt.SampleGroundedEntry(Definition->Sequence[Step], true));
    }
    TestTrue(TEXT("Repeating the first phrase ending fails the last step"), WalkOnto(ESymbol::Triangle) == EStep::Wrong);
    TestEqual(TEXT("Wrong final step resets progress"), Attempt.GetEnteredCount(), 0);
    TestEqual(TEXT("The failed sixth slot is recessed"), Attempt.GetErrorStep(), 5);
    Attempt.SampleGroundedEntry({}, true);
    TestFalse(TEXT("Cannot queue a correct step in the pause"), Attempt.SampleGroundedEntry(ESymbol::Square, true));
    TestTrue(TEXT("Recovery expires"), Attempt.FinishRecoveryIfDue(22.));
    TestFalse(TEXT("Standing across the deadline does not count"), Attempt.SampleGroundedEntry(ESymbol::Square, true));
    Attempt.SampleGroundedEntry({}, true);
    TestTrue(TEXT("Next grounded entry starts a new attempt"), Attempt.SampleGroundedEntry(ESymbol::Square, true));
    TestTrue(TEXT("First correct step can be entered without replay"), Attempt.EnterPlate(*Definition, ESymbol::Square, 23.) == EStep::Correct);
    TestEqual(TEXT("Failed step cleared"), Attempt.GetErrorStep(), INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorMusicalPlatesHintTest,
    "GirlSavior.Expeditions.Puzzles.Runtime.MusicalPlates.InterruptionAndHint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorMusicalPlatesHintTest::RunTest(const FString& Parameters)
{
    const auto* Definition = NewObject<UGirlSaviorMusicalPlatesDefinition>();
    FGirlSaviorMusicalPlatesAttempt Attempt;
    Attempt.StartShow(*Definition, 0.0);
    Attempt.ResetAttempt();
    TestTrue(TEXT("Interruption during the show clears the active note"), Attempt.GetActiveShowIndex() == INDEX_NONE);
    TestFalse(TEXT("An expired time cannot resume the canceled show"), Attempt.AdvanceShow(*Definition, 5.0));

    Attempt.StartShow(*Definition, 0.0);
    FinishShow(Attempt, *Definition);
    TestFalse(TEXT("Hint is locked initially"), Attempt.TryRevealHint());
    TestTrue(TEXT("First wrong step recorded"), Attempt.EnterPlate(*Definition, ESymbol::Square, 5.) == EStep::Wrong);
    Attempt.ResetAttempt();
    TestFalse(TEXT("Departure cancels pending recovery"), Attempt.FinishRecoveryIfDue(7.));
    TestFalse(TEXT("Hint is still locked after one mistake"), Attempt.TryRevealHint());
    Attempt.StartShow(*Definition, 0.);
    FinishShow(Attempt, *Definition);
    TestTrue(TEXT("Second wrong step recorded"), Attempt.EnterPlate(*Definition, ESymbol::Star, 10.) == EStep::Wrong);
    Attempt.FinishRecoveryIfDue(12.);
    TestTrue(TEXT("Two errors unlock the hint"), Attempt.TryRevealHint());
    TestTrue(TEXT("The full sequence can now be pinned"), Attempt.IsHintRevealed());

    TestTrue(TEXT("Input entered before interruption"), Attempt.EnterPlate(*Definition, ESymbol::Circle, 13.) == EStep::Correct);
    Attempt.ResetAttempt();
    TestTrue(TEXT("Interruption during input returns to AwaitShow"), Attempt.GetPhase() == EMusicalPlatesPhase::AwaitShow);
    TestEqual(TEXT("Interruption clears partial input"), Attempt.GetEnteredCount(), 0);
    TestTrue(TEXT("Interruption preserves the revealed hint"), Attempt.IsHintRevealed());
    TestEqual(TEXT("Interruption preserves the two errors"), Attempt.GetErrorCount(), 2);

    Attempt.StartShow(*Definition, 0.0);
    FinishShow(Attempt, *Definition);
    Attempt.EnterPlate(*Definition, ESymbol::Circle, 13.);
    Attempt.StartShow(*Definition, 0.0);
    TestEqual(TEXT("Manual replay resets progress"), Attempt.GetEnteredCount(), 0);
    FinishShow(Attempt, *Definition);
    TestTrue(TEXT("The same first symbol remains valid after replay"), Attempt.EnterPlate(*Definition, ESymbol::Circle, 13.) == EStep::Correct);
    TestTrue(TEXT("The same final symbol requests a solve"), Attempt.EnterPlate(*Definition, ESymbol::Star, 14.) == EStep::Complete);
    TestTrue(TEXT("Input completion alone does not commit the solve"), Attempt.GetPhase() == EMusicalPlatesPhase::AcceptingInput);
    Attempt.ApplySolvedState(true);
    TestTrue(TEXT("After the reward owner commits, the puzzle can show its solve"), Attempt.GetPhase() == EMusicalPlatesPhase::Solved);
    TestTrue(TEXT("Solved puzzles ignore further entries"), Attempt.EnterPlate(*Definition, ESymbol::Circle, 13.) == EStep::Ignored);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorMusicalPlatesBindingTest,
    "GirlSavior.Expeditions.Puzzles.Runtime.MusicalPlates.BindingAndProjection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorMusicalPlatesBindingTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    Room->RoomId = TEXT("Puzzle.Side");
    Room->Volume->SetBoxExtent(FVector(600, 650, 200));
    Room->bAllowsReinforcements = false;
    auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(800, 0, 0), FRotator::ZeroRotator);
    Gate->SetOpen(false);

    auto* Puzzle = World->SpawnActor<AGirlSaviorMusicalPlates>();
    Puzzle->PuzzleId = TEXT("Puzzle.MusicalPlates");
    Puzzle->RoomId = Room->RoomId;
    Puzzle->ShowPoint = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(FVector(390, 40, 0), FRotator::ZeroRotator);
    Puzzle->HintPoint = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(FVector(390, 300, 0), FRotator::ZeroRotator);
    Puzzle->ShowPoint->InteractionKind = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
    Puzzle->HintPoint->InteractionKind = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
    Puzzle->ShowPoint->SourceId = TEXT("MusicalPlates.Show");
    Puzzle->HintPoint->SourceId = TEXT("MusicalPlates.Hint");
    Puzzle->Display = World->SpawnActor<AGirlSaviorMusicalPlatesDisplay>(FVector(420, 40, 0), FRotator::ZeroRotator);
    Puzzle->RewardCache = World->SpawnActor<AGirlSaviorLootCache>(FVector(-400, 0, 0), FRotator::ZeroRotator);
    Puzzle->RewardCache->CacheId = TEXT("Puzzle.Side.Reward");
    Puzzle->RewardCache->RequiredRoomId = Room->RoomId;
    Puzzle->RewardCache->bRequiresObjective = false;
    Puzzle->RewardCache->CacheDefinition = NewObject<UGirlSaviorLootCacheDefinition>(Puzzle->RewardCache);
    for (int32 Index = 0; Index < 4; ++Index)
    {
        auto* Plate = World->SpawnActor<AGirlSaviorMusicalPlate>(FVector(0, -315 + Index * 210, 0), FRotator::ZeroRotator);
        Plate->Symbol = static_cast<ESymbol>(Index);
        Puzzle->Plates.Add(Plate);
    }

    const auto* Definition = NewObject<UGirlSaviorMusicalPlatesDefinition>();
    FText Error;
    Puzzle->Plates.Last()->Symbol = ESymbol::Circle;
    TestFalse(TEXT("Duplicate plate symbols are rejected"), Puzzle->BindPuzzle(*Encounter, *Room, *Definition, Error));
    TestFalse(TEXT("Failed validation does not hide the cache"), Puzzle->RewardCache->IsHidden());
    Puzzle->Plates.Last()->Symbol = ESymbol::Star;
    const FVector LastPlateLocation = Puzzle->Plates.Last()->GetActorLocation();
    Puzzle->Plates.Last()->SetActorLocation(Puzzle->Plates[0]->GetActorLocation());
    TestFalse(TEXT("Distinct symbols still require distinct footprints"), Puzzle->BindPuzzle(*Encounter, *Room, *Definition, Error));
    Puzzle->Plates.Last()->SetActorLocation(LastPlateLocation);
    TestTrue(TEXT("Valid side puzzle binds without a door"), Puzzle->BindPuzzle(*Encounter, *Room, *Definition, Error));
    TestTrue(TEXT("Show is at the keyboard in display space"), Puzzle->ShowPoint->GetActorLocation().Equals(
        Puzzle->Display->GetActorTransform().TransformPosition(FVector(0,88,90))));
    TestTrue(TEXT("Hint is physically attached to the instrument instead of the old floor point"),
        Puzzle->HintPoint->GetActorLocation().Equals(Puzzle->Display->GetActorTransform().TransformPosition(
            AGirlSaviorMusicalPlatesDisplay::HintOrnamentLocalCm(2) + FVector(0,0,90))));
    TestTrue(TEXT("Unsolved side puzzle hides the cache"), Puzzle->RewardCache->IsHidden());
    TestTrue(TEXT("Single bank needs only one fill"), Puzzle->ChoirLight->IsVisible() && !Puzzle->SecondChoirLight->IsVisible());
    TestTrue(TEXT("Resonator has a prompt"), !Puzzle->GetActionPrompt(*Puzzle->ShowPoint).IsEmpty());
    TestTrue(TEXT("Hint prompt remains locked"), Puzzle->GetActionPrompt(*Puzzle->HintPoint).IsEmpty());

    const FName FamilyId(TEXT("MusicalPlates"));
    const FName VariantId(TEXT("MusicalPlates.I"));
    const FName CacheId = Puzzle->RewardCache->CacheId;
    const TArray<FGirlSaviorMaterialAward> AdmittedAwards{{TEXT("EchoThread"), 4}};
    FGirlSaviorRunLootSnapshot Loot;
    Loot.Caches.Add(CacheId).ResolvedAwards = AdmittedAwards;
    Puzzle->Attempt.StartShow(*Definition, 0.0);
    FinishShow(Puzzle->Attempt, *Definition);
    Puzzle->Attempt.EnterPlate(*Definition, ESymbol::Square, 5.);
    Puzzle->Attempt.FinishRecoveryIfDue(7.);
    Puzzle->Attempt.EnterPlate(*Definition, ESymbol::Star, 9.);
    Puzzle->Attempt.FinishRecoveryIfDue(11.);
    Puzzle->Attempt.TryRevealHint();
    Puzzle->Attempt.EnterPlate(*Definition, ESymbol::Circle, 13.);
    FGirlSaviorExpeditionCheckpointPuzzle Saved;
    if (TestTrue(TEXT("Capture the exact admitted side puzzle"),
        Puzzle->TryCaptureCheckpoint(Loot, FamilyId, VariantId, AdmittedAwards, Saved)))
    {
        TestTrue(TEXT("Capture retains error progress, unlocked hint and revealed hint"),
            Saved.ErrorCount == 2 && Saved.bHintUnlocked && Saved.bHintRevealed);
        auto Altered = Saved;
        Altered.InputOrder.Swap(0, 1);
        TestFalse(TEXT("Reject a changed sequence before resetting the current attempt"),
            Puzzle->CanRestoreCheckpoint(Altered, Loot, FamilyId, VariantId, AdmittedAwards, false));
        TestEqual(TEXT("Rejected validation leaves the live cursor intact"), Puzzle->GetEnteredCount(), 1);
        if (TestTrue(TEXT("Validate the saved unsolved puzzle"),
            Puzzle->CanRestoreCheckpoint(Saved, Loot, FamilyId, VariantId, AdmittedAwards, false)))
        {
            Puzzle->ApplyCheckpoint(Saved);
            TestTrue(TEXT("Restore returns unfinished input to AwaitShow"), Puzzle->GetPhase() == EMusicalPlatesPhase::AwaitShow);
            TestEqual(TEXT("Restore clears the live cursor"), Puzzle->GetEnteredCount(), 0);
            TestTrue(TEXT("Restore keeps the two errors and the revealed hint"),
                Puzzle->GetErrorCount() == 2 && Puzzle->IsHintAvailable() && Puzzle->IsHintRevealed());
        }
        for (const bool bOpened : {false, true})
        {
            Altered = Saved;
            Altered.bSolved = true;
            Loot.UnlockedPuzzleCacheId = CacheId;
            Loot.Caches.FindChecked(CacheId).bOpened = bOpened;
            if (TestTrue(TEXT("Validate solved puzzle with the matching chest state"),
                Puzzle->CanRestoreCheckpoint(Altered, Loot, FamilyId, VariantId, AdmittedAwards, false)))
            {
                Puzzle->ApplyCheckpoint(Altered);
                TestTrue(TEXT("Solved projection shows the cache"), Puzzle->IsSolved() && !Puzzle->RewardCache->IsHidden());
            }
        }
        TestFalse(TEXT("Reject rollback to unsolved with a claimed cache"),
            Puzzle->CanRestoreCheckpoint(Saved, Loot, FamilyId, VariantId, AdmittedAwards, false));
        Loot.UnlockedPuzzleCacheId = NAME_None;
        Loot.Caches.FindChecked(CacheId).bOpened = false;
        if (TestTrue(TEXT("Restore older puzzle and cache state together"),
            Puzzle->CanRestoreCheckpoint(Saved, Loot, FamilyId, VariantId, AdmittedAwards, false)))
        {
            Puzzle->ApplyCheckpoint(Saved);
            TestTrue(TEXT("Rollback hides the chest and retains the revealed hint"),
                !Puzzle->IsSolved() && Puzzle->RewardCache->IsHidden() && Puzzle->IsHintRevealed());
        }
    }
    TestFalse(TEXT("Reward cache is not an input"), Puzzle->OwnsPoint(*Puzzle->RewardCache));

    auto& Attempt = Puzzle->Attempt;
    Attempt.StartShow(*Definition, 0.0);
    Puzzle->SetActorTickEnabled(true);
    Puzzle->ApplySolvedState(false);
    TestTrue(TEXT("Replacing unsolved loot cancels its in-flight show"),
        Puzzle->GetPhase() == EMusicalPlatesPhase::AwaitShow && !Puzzle->IsActorTickEnabled());
    Attempt.StartShow(*Definition, 0.0);
    FinishShow(Attempt, *Definition);
    Attempt.EnterPlate(*Definition, ESymbol::Circle, 13.);
    Puzzle->ApplySolvedState(false);
    TestTrue(TEXT("Replacing unsolved loot clears a partial attempt"),
        Puzzle->GetPhase() == EMusicalPlatesPhase::AwaitShow && Puzzle->GetEnteredCount() == 0);

    Puzzle->ApplySolvedState(true);
    TestTrue(TEXT("Solved state reveals the cache"), !Puzzle->RewardCache->IsHidden());
    TestFalse(TEXT("Solved projection does not open an unrelated gate"), Gate->IsOpen());
    const FVector Home = Puzzle->RewardCache->GetActorLocation();
    TestTrue(TEXT("The arch opens towards the camera even on the older +X cache anchor"),
        Puzzle->RewardCache->GetActorForwardVector().Equals(FVector(-1., -1., 0.).GetSafeNormal()));
    Puzzle->StartRewardSlide();
    TestTrue(TEXT("The closed chest starts inside the niche and cannot pay during travel"),
        !Puzzle->IsRewardReady() && FMath::IsNearlyEqual(FVector::Distance(Home, Puzzle->RewardCache->GetActorLocation()), 95.));
    Puzzle->SetRewardSlideProgress(.5f);
    TestTrue(TEXT("Halfway out, the chest is still unavailable"),
        !Puzzle->IsRewardReady() && FMath::IsNearlyEqual(FVector::Distance(Home, Puzzle->RewardCache->GetActorLocation()), 47.5));
    Puzzle->ApplySolvedState(true);
    TestTrue(TEXT("Replacement snaps to the final anchored pose and leaves the guide"),
        Puzzle->IsRewardReady() && Puzzle->RewardCache->GetActorLocation().Equals(Home)
        && !Puzzle->IsActorTickEnabled() && Puzzle->RewardGuide->GetInstanceCount() > 0);
    Puzzle->SetRewardClaimed(true);
    TestTrue(TEXT("Claim retires the guide and the action"), !Puzzle->IsRewardReady() && Puzzle->RewardGuide->GetInstanceCount() == 0);
    TestTrue(TEXT("The solved puzzle hides show prompts"), Puzzle->GetActionPrompt(*Puzzle->ShowPoint).IsEmpty());
    Puzzle->ApplySolvedState(false);
    TestTrue(TEXT("Unsolved replacement hides the cache again"), Puzzle->RewardCache->IsHidden());
    TestFalse(TEXT("Unsolved replacement leaves gate alone"), Gate->IsOpen());

    // The old fixed fixture faces away from the camera, with the star on the direct reward line.
    Room->Volume->SetBoxExtent(FVector(1199, 1199, 320));
    const FVector Positions[] = {{-225,-125,0}, {225,-125,0}, {-225,225,0}, {225,225,0}};
    for (int32 Index = 0; Index < Puzzle->Plates.Num(); ++Index)
    {
        Puzzle->Plates[Index]->SetActorLocation(Positions[Index]);
    }
    Puzzle->RewardCache->SetActorLocationAndRotation(FVector(720,510,0), FRotator::ZeroRotator);
    if (TestTrue(TEXT("Rebind to fixed III"), Puzzle->BindPuzzle(*Encounter, *Room, *MakeTierThree(), Error)))
    {
        Puzzle->ApplySolvedState(true);
        TestTrue(TEXT("Both banks light the outer singers"), Puzzle->ChoirLight->IsVisible()
            && Puzzle->SecondChoirLight->IsVisible() && FMath::IsNearlyEqual(FVector::Dist(
                Puzzle->ChoirLight->GetComponentLocation(), Puzzle->SecondChoirLight->GetComponentLocation()), 202.));
        TestTrue(TEXT("Fixed reward opens toward the camera"),
            Puzzle->RewardCache->GetActorForwardVector().Equals(FVector(-1.,-1.,0.).GetSafeNormal()));
        TestTrue(TEXT("The guide reaches past the intervening star"), Puzzle->RewardGuide->GetInstanceCount() >= 20);
        for (int32 Index = 0; Index < Puzzle->RewardGuide->GetInstanceCount(); ++Index)
        {
            FTransform Dash;
            TestTrue(TEXT("Readable floor dash"), Puzzle->RewardGuide->GetInstanceTransform(Index, Dash, true));
            for (const FVector& Center : Positions)
            {
                TestTrue(TEXT("Dash leaves the entire sign clear"), FVector::Dist2D(Center, Dash.GetLocation()) > 96.);
            }
        }
    }
    Puzzle->DispatchBeginPlay();
    TestTrue(TEXT("The test actor can receive EndPlay"), Puzzle->IsActorInitialized() && Puzzle->HasActorBegunPlay());
    Puzzle->ApplySolvedState(false);
    auto* Square = Puzzle->Plates[int32(ESymbol::Square)].Get();
    const auto* Third = Puzzle->BoundDefinition.Get();
    Attempt.StartShow(*Third, 0.);
    Puzzle->RefreshPresentation();
    Square->Tick(.25f);
    TestEqual(TEXT("Controller lifts the first demonstrated plate"), Square->GetPlateLiftCm(), 6.);
    FinishShow(Attempt, *Third);
    Puzzle->RefreshPresentation(true);
    Puzzle->ProcessPlateEntry(*Square, Encounter->GetExpeditionLoot());
    Square->Tick(.25f);
    TestEqual(TEXT("Correct input lifts the same slab"), Square->GetPlateLiftCm(), 6.);
    Puzzle->UpdateAcceptedNote(World->GetTimeSeconds() + Third->SignalSeconds);
    Square->Tick(.25f);
    TestTrue(TEXT("A completed note keeps its slab raised and gold after the singer falls silent"),
        Square->GetPlateLiftCm() == 6. && Square->GetGoldStrength() == 1.f && Attempt.GetEnteredCount() == 1);
    auto* Star = Puzzle->Plates[int32(ESymbol::Star)].Get();
    Puzzle->ProcessPlateEntry(*Star, Encounter->GetExpeditionLoot());
    Star->Tick(.25f);
    TestTrue(TEXT("Both accepted signs remain lit without an idle tick"),
        Star->GetGoldStrength() == 1.f && Square->GetGoldStrength() == 1.f
        && !Square->IsActorTickEnabled() && !Star->IsActorTickEnabled());
    auto* Triangle = Puzzle->Plates[int32(ESymbol::Triangle)].Get();
    Puzzle->ProcessPlateEntry(*Triangle, Encounter->GetExpeditionLoot());
    Triangle->Tick(.25f);
    Puzzle->ProcessPlateEntry(*Square, Encounter->GetExpeditionLoot());
    TestTrue(TEXT("A repeated square at step four leaves the first three physical signs gold"),
        Attempt.GetEnteredCount() == 4 && Star->GetGoldStrength() == 1.f && Square->GetGoldStrength() == 1.f
        && Triangle->GetGoldStrength() == 1.f && Puzzle->Plates[0]->GetGoldStrength() == 0.f);
    Puzzle->ProcessPlateEntry(*Square, Encounter->GetExpeditionLoot());
    for (auto& Plate : Puzzle->Plates)
    {
        Plate->Tick(.25f);
        TestTrue(TEXT("All four slabs settle and glow red"), Plate->GetErrorStrength() == 1.f && Plate->GetPlateLiftCm() == 0.);
    }
    Puzzle->ApplySolvedState(false);
    for (auto& Plate : Puzzle->Plates)
    {
        TestTrue(TEXT("Reprojection stops the error on every plate"), Plate->GetErrorStrength() == 0.f && !Plate->IsActorTickEnabled());
    }
    Puzzle->ApplySolvedState(true);
    Puzzle->SetRewardClaimed(true);
    for (auto& Plate : Puzzle->Plates)
    {
        TestTrue(TEXT("Restoring a solved puzzle keeps all four lit after claim"),
            Plate->GetSolvedStrength() == 1.f && Plate->GetPlateLiftCm() == 6. && !Plate->IsActorTickEnabled());
    }
    Puzzle->ApplySolvedState(false);
    Attempt.StartShow(*Third, 0.);
    Puzzle->RefreshPresentation();
    Square->Tick(.125f);
    TestEqual(TEXT("Mid-note teardown starts with visible motion"), Square->GetPlateLiftCm(), 3.);
    TestTrue(TEXT("The controller is destroyed"), Puzzle->Destroy());
    TestTrue(TEXT("An independently owned plate is at rest after teardown"),
        IsValid(Square) && Square->GetPlateLiftCm() == 0. && !Square->IsActorTickEnabled());
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}

#endif
