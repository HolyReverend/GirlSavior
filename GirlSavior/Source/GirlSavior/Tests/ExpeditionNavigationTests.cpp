#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionNavigation.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace GirlSavior::ExpeditionNavigationTests
{
using ExpeditionNavigation::FPassage;
using ExpeditionNavigation::MakeCueTransform;
using ExpeditionNavigation::ResolveDirections;

const FName Early(TEXT("Early"));
const FName Fork(TEXT("Fork"));
const FName Quiet(TEXT("Quiet"));
const FName Risk(TEXT("Risk"));
const FName RiskApproach(TEXT("RiskApproach"));
const FName MergeRoom(TEXT("Merge"));
const FName Arena(TEXT("Arena"));
const FName Final(TEXT("Final"));
const FName CycleFirst(TEXT("CycleFirst"));
const FName CycleSecond(TEXT("CycleSecond"));

const FPassage ForkToEarly{{Fork, TEXT("West")}, Early};
const FPassage ForkToQuiet{{Fork, TEXT("East")}, Quiet};
const FPassage ForkToRisk{{Fork, TEXT("North")}, Risk};
const FPassage QuietToFork{{Quiet, TEXT("West")}, Fork};
const FPassage QuietToMerge{{Quiet, TEXT("East")}, MergeRoom};
const FPassage RiskToFork{{Risk, TEXT("South")}, Fork};
const FPassage RiskToRiskApproach{{Risk, TEXT("East")}, RiskApproach};
const FPassage RiskApproachToRisk{{RiskApproach, TEXT("West")}, Risk};
const FPassage RiskApproachToMerge{{RiskApproach, TEXT("East")}, MergeRoom};
const FPassage MergeToQuiet{{MergeRoom, TEXT("West")}, Quiet};
const FPassage MergeToRiskApproach{{MergeRoom, TEXT("South")}, RiskApproach};
const FPassage MergeToArena{{MergeRoom, TEXT("East")}, Arena};
const FPassage ArenaToMerge{{Arena, TEXT("West")}, MergeRoom};
const FPassage ArenaToFinal{{Arena, TEXT("East")}, Final};

const TArray<FPassage> BranchPassages{
    ForkToEarly, ForkToQuiet, ForkToRisk, QuietToFork, QuietToMerge, RiskToFork, RiskToRiskApproach,
    RiskApproachToRisk, RiskApproachToMerge, MergeToQuiet, MergeToRiskApproach, MergeToArena, ArenaToMerge
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionNavigationBranchTest,
    "GirlSavior.Expeditions.Puzzles.Navigation.Branches",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionNavigationBranchTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionNavigationTests;

    TArray<FPassage> OpenPassages = BranchPassages;
    OpenPassages.Add({{CycleFirst, TEXT("East")}, CycleSecond});
    OpenPassages.Add({{CycleSecond, TEXT("West")}, CycleFirst});

    const TSet<FGirlSaviorRoomOpeningRef> BeforeClosure = ResolveDirections(OpenPassages, Early, MergeRoom);
    TestEqual(TEXT("Only the seven openings forming the two return chains and their approach are marked"),
        BeforeClosure.Num(), 7);
    TestTrue(TEXT("The arena can reach early extraction through the merge"), BeforeClosure.Contains(ArenaToMerge.From));
    TestTrue(TEXT("The merge marks the shorter quiet return"), BeforeClosure.Contains(MergeToQuiet.From));
    TestTrue(TEXT("The quiet branch marks the fork"), BeforeClosure.Contains(QuietToFork.From));
    TestTrue(TEXT("The merge marks the longer risk return"), BeforeClosure.Contains(MergeToRiskApproach.From));
    TestTrue(TEXT("The risk approach marks the risk branch"), BeforeClosure.Contains(RiskApproachToRisk.From));
    TestTrue(TEXT("The risk branch marks the fork"), BeforeClosure.Contains(RiskToFork.From));
    TestTrue(TEXT("The fork marks the early exit"), BeforeClosure.Contains(ForkToEarly.From));
    TestFalse(TEXT("The first disconnected cycle opening is unmarked"),
        BeforeClosure.Contains({CycleFirst, TEXT("East")}));
    TestFalse(TEXT("The second disconnected cycle opening is unmarked"),
        BeforeClosure.Contains({CycleSecond, TEXT("West")}));

    OpenPassages.RemoveAll([](const FPassage& Passage)
    {
        return Passage.From == RiskToFork.From || Passage.From == ForkToRisk.From;
    });
    const TSet<FGirlSaviorRoomOpeningRef> AfterClosure = ResolveDirections(OpenPassages, Early, MergeRoom);
    TestFalse(TEXT("The open local risk link loses its cue when it only leads back to the merge"),
        AfterClosure.Contains(MergeToRiskApproach.From));
    TestTrue(TEXT("The quiet return stays marked"), AfterClosure.Contains(MergeToQuiet.From));
    TestTrue(TEXT("The arena still reaches early extraction through the merge"), AfterClosure.Contains(ArenaToMerge.From));
    TestTrue(TEXT("The stranded risk branch directs players to the risk approach"),
        AfterClosure.Contains(RiskToRiskApproach.From));
    TestTrue(TEXT("The risk approach now directs players back to the merge"),
        AfterClosure.Contains(RiskApproachToMerge.From));
    TestFalse(TEXT("The risk approach cannot also direct players back to the stranded risk branch"),
        AfterClosure.Contains(RiskApproachToRisk.From));
    TestFalse(TEXT("The removed opening cannot be marked"), AfterClosure.Contains(RiskToFork.From));

    OpenPassages.Add(RiskToFork);
    OpenPassages.Add(ForkToRisk);
    const TSet<FGirlSaviorRoomOpeningRef> AfterReopening = ResolveDirections(OpenPassages, Early, MergeRoom);
    TestEqual(TEXT("Reopening restores the number of return cues"), AfterReopening.Num(), BeforeClosure.Num());
    for (const FGirlSaviorRoomOpeningRef& Opening : BeforeClosure)
    {
        TestTrue(FString::Printf(TEXT("Reopening restores %s.%s"),
            *Opening.RoomInstanceId.ToString(), *Opening.OpeningId.ToString()), AfterReopening.Contains(Opening));
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionNavigationGateTest,
    "GirlSavior.Expeditions.Puzzles.Navigation.RescueAndFinalGate",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionNavigationGateTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionNavigationTests;

    TArray<FPassage> OpenPassages = BranchPassages;
    const TSet<FGirlSaviorRoomOpeningRef> ToRescue = ResolveDirections(OpenPassages, Arena, Fork);
    TestTrue(TEXT("Both fork branches lead toward the rescue through the merge"), ToRescue.Contains(ForkToQuiet.From)
        && ToRescue.Contains(ForkToRisk.From));
    TestTrue(TEXT("The quiet forward chain runs through the merge"), ToRescue.Contains(QuietToMerge.From));
    TestTrue(TEXT("The longer risk forward chain runs through the merge"), ToRescue.Contains(RiskToRiskApproach.From)
        && ToRescue.Contains(RiskApproachToMerge.From));
    TestTrue(TEXT("The merge points toward the rescue"), ToRescue.Contains(MergeToArena.From));
    TestTrue(TEXT("A closed gate leaves final extraction unmarked"), ResolveDirections(OpenPassages, Final, Fork).IsEmpty());

    OpenPassages.Add(ArenaToFinal);
    const TSet<FGirlSaviorRoomOpeningRef> ToFinal = ResolveDirections(OpenPassages, Final, Fork);
    TestTrue(TEXT("Opening the gate keeps both forward choices available"), ToFinal.Contains(ForkToQuiet.From)
        && ToFinal.Contains(ForkToRisk.From));
    TestTrue(TEXT("The merge directs players through the arena"), ToFinal.Contains(MergeToArena.From));
    TestTrue(TEXT("The arena directs players through the open gate"), ToFinal.Contains(ArenaToFinal.From));
    TestFalse(TEXT("The arena has no backward cue for final extraction"), ToFinal.Contains(ArenaToMerge.From));
    TestTrue(TEXT("The arena still directs players toward early extraction"),
        ResolveDirections(OpenPassages, Early, MergeRoom).Contains(ArenaToMerge.From));

    const TArray<FPassage> OneWayPassages{ArenaToFinal, {{Arena, TEXT("Side")}, Final}};
    const TSet<FGirlSaviorRoomOpeningRef> OneWayDirections = ResolveDirections(OneWayPassages, Final, Arena);
    TestEqual(TEXT("Distinct legal openings to the same destination keep their identities"), OneWayDirections.Num(), 2);
    TestTrue(TEXT("Directed edges do not imply an available reverse passage"),
        ResolveDirections(OneWayPassages, Arena, Final).IsEmpty());

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionNavigationCueTransformTest,
    "GirlSavior.Expeditions.Puzzles.Navigation.CueTransform",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionNavigationCueTransformTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionNavigationTests;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Cue transform test world"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    const FVector FloorPivotCm(500.0, -300.0, 60.0);
    auto* Module = World->SpawnActor<AGirlSaviorExpeditionRoomModule>(FloorPivotCm, FRotator(0.0, 90.0, 0.0));
    if (!TestNotNull(TEXT("Room with a quarter-turn rotation"), Module))
    {
        return false;
    }

    constexpr double GridStepCm = 200.0;
    Module->FootprintInGridSteps = {12, 12};
    FGirlSaviorRoomOpening Opening;
    Opening.OpeningId = TEXT("East");
    Opening.Side = EGirlSaviorRoomSide::East;
    Opening.EntryTransformLocal = FTransform(FRotator(0.0, 180.0, 0.0), FVector(980.0, 0.0, 88.0));

    const FTransform CueTransform = MakeCueTransform(*Module, Opening, GridStepCm);
    TestTrue(TEXT("The floor cue sits 190 cm inward from the rotated east threshold at room floor height"),
        CueTransform.GetLocation().Equals(FVector(500.0, 710.0, 60.0), 0.1));
    TestTrue(TEXT("Local cue +X points outward through the rotated east opening"),
        CueTransform.GetUnitAxis(EAxis::X).Equals(FVector(0.0, 1.0, 0.0), UE_KINDA_SMALL_NUMBER));
    const FTransform JunctionTransform = MakeCueTransform(*Module, Opening, GridStepCm, true);
    TestTrue(TEXT("Decision cue stays on shared floor closer to the center of the rotated junction"),
        JunctionTransform.GetLocation().Equals(FVector(500.0, 250.0, 60.0), 0.1));
    TestTrue(TEXT("The closer decision cue still points through its own opening"),
        JunctionTransform.GetUnitAxis(EAxis::X).Equals(CueTransform.GetUnitAxis(EAxis::X), UE_KINDA_SMALL_NUMBER));

    return true;
}

#endif
