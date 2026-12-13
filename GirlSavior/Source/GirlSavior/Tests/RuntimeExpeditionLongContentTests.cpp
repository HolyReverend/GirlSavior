#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionChallengeRules.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Reverse.h"
#include "Misc/AutomationTest.h"

namespace
{
using namespace GirlSavior::ExpeditionAssembly;
using FAssignment = FGirlSaviorRuntimeExpeditionSideAssignment;
using FEndpoint = FGirlSaviorRuntimeExpeditionSideEndpoint;
using ESideRole = EGirlSaviorRuntimeExpeditionSideRole;
using EChallengeKind = EGirlSaviorRuntimeExpeditionChallengeKind;

const FName Plates(TEXT("Fixture.Plates"));
const FName Mirrors(TEXT("Fixture.Mirrors"));
const FName Chests(TEXT("Fixture.Chests"));
const FName Floor(TEXT("Fixture.Floor"));
const FName EndA(TEXT("EndA"));
const FName EndB(TEXT("EndB"));
const FName EndC(TEXT("EndC"));
const FName EndD(TEXT("EndD"));

bool AllowAllAllocations(TConstArrayView<FAssignment>)
{
    return true;
}

bool ValidateFiniteMasks(FAutomationTestBase& Test,
    const TArray<FGirlSaviorRuntimeExpeditionSidePatternPair>& Pairs,
    const TArray<FEndpoint>& Endpoints)
{
    bool bPassed = true;
    for (const FGirlSaviorRuntimeExpeditionSidePatternPair& Pair : Pairs)
    {
        const int32 GuaranteedIndex = Endpoints.IndexOfByPredicate([&Pair](const FEndpoint& Endpoint)
        {
            return Endpoint.RoomId == Pair.GuaranteedPuzzleRoomId;
        });
        if (!Test.TestTrue(TEXT("Guaranteed puzzle is an endpoint"), GuaranteedIndex != INDEX_NONE))
        {
            return false;
        }
        const int32 GuaranteedBit = 1 << GuaranteedIndex;
        const int32 FreeBits = ((1 << Endpoints.Num()) - 1) ^ GuaranteedBit;
        bPassed &= Test.TestEqual(TEXT("Each free endpoint flips across a pair"),
            Pair.FirstBattleMask ^ Pair.SecondBattleMask, FreeBits);
        bPassed &= Test.TestEqual(TEXT("Guaranteed endpoint stays a puzzle"),
            (Pair.FirstBattleMask | Pair.SecondBattleMask) & GuaranteedBit, 0);
    }
    return bPassed;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeSideContentFiniteChoicesTest,
    "GirlSavior.Expeditions.RuntimeLongContent.FiniteSideChoices",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeSideContentFiniteChoicesTest::RunTest(const FString& Parameters)
{
    const TArray<FEndpoint> Endpoints = {
        {EndA, {Plates, Mirrors, Chests}, true, true},
        {EndB, {Plates, Mirrors, Chests}, true, true},
        {EndC, {Plates, Mirrors, Chests}, true, true},
        {EndD, {Plates, Mirrors, Chests}, true, true},
    };
    for (const int32 Percent : {0, 100})
    {
        TArray<FAssignment> Draw;
        TestTrue(TEXT("A card can select a single combat subtype"),
            TryAssignRuntimeExpeditionSideContent(Endpoints, 420, AllowAllAllocations, Draw, Percent));
        const auto Expected = Percent == 100 ? ESideRole::MiniBoss : ESideRole::Elite;
        TestTrue(TEXT("Four endpoints require combat and respect the configured subtype"),
            Draw.ContainsByPredicate([Expected](const auto& Row) { return Row.Role == Expected; })
            && !Draw.ContainsByPredicate([Expected](const auto& Row) { return Row.Role != ESideRole::Puzzle && Row.Role != Expected; }));
    }
    const auto FullThreeEndpointPool = EnumerateRuntimeExpeditionSidePatternPairs(
        MakeArrayView(Endpoints).Left(3), AllowAllAllocations);
    TestEqual(TEXT("All four role masks viable per guaranteed endpoint"), FullThreeEndpointPool.Num(), 6);
    ValidateFiniteMasks(*this, FullThreeEndpointPool, TArray<FEndpoint>(MakeArrayView(Endpoints).Left(3)));

    const auto ConstrainedFourEndpointPool = EnumerateRuntimeExpeditionSidePatternPairs(Endpoints, AllowAllAllocations);
    TestEqual(TEXT("Three complementary pairs per guaranteed endpoint when four puzzles cannot fit"),
        ConstrainedFourEndpointPool.Num(), 12);
    ValidateFiniteMasks(*this, ConstrainedFourEndpointPool, Endpoints);
    for (const auto& Pair : ConstrainedFourEndpointPool)
    {
        TestTrue(TEXT("One or two battles only"),
            Pair.FirstBattleMask != 0 && Pair.SecondBattleMask != 0);
    }
    TestTrue(TEXT("Fail before drawing when the budget disallows the double-mini-boss outcome of every pair"),
        EnumerateRuntimeExpeditionSidePatternPairs(Endpoints, [](TConstArrayView<FAssignment> Candidate)
        {
            int32 MiniBossCount = 0;
            for (const FAssignment& Assignment : Candidate)
            {
                MiniBossCount += Assignment.Role == ESideRole::MiniBoss ? 1 : 0;
            }
            return MiniBossCount < 2;
        }).IsEmpty());

    TArray<FAssignment> Assignments;
    TArray<FEndpoint> Reordered = Endpoints;
    Algo::Reverse(Reordered);
    for (FEndpoint& Endpoint : Reordered)
    {
        Algo::Reverse(Endpoint.PuzzleFamilyIds);
    }
    TryAssignRuntimeExpeditionSideContent(Endpoints, 420, AllowAllAllocations, Assignments);
    TArray<FAssignment> Replayed;
    TestTrue(TEXT("Assignment succeeds after catalog reorder"),
        TryAssignRuntimeExpeditionSideContent(Reordered, 420, AllowAllAllocations, Replayed));
    TestTrue(TEXT("Catalog reorder preserves exact result"), Assignments == Replayed);

    const TArray<FEndpoint> SingleEndpoint = {{EndA, {Plates}, false, false}};
    TestTrue(TEXT("Single spur only needs eligible puzzle"),
        TryAssignRuntimeExpeditionSideContent(SingleEndpoint, 421, AllowAllAllocations, Assignments));
    TestTrue(TEXT("Single spur puzzle is concrete"),
        Assignments.Num() == 1 && Assignments[0].Role == ESideRole::Puzzle
        && Assignments[0].PuzzleFamilyId == Plates);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeSideContentRestrictionsTest,
    "GirlSavior.Expeditions.RuntimeLongContent.EligibilityAndSubtypeCoverage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeSideContentRestrictionsTest::RunTest(const FString& Parameters)
{
    TArray<FEndpoint> Endpoints = {
        {EndA, {Plates, Mirrors}, true, true},
        {EndB, {Mirrors}, true, true},
    };
    TArray<FAssignment> Assignments;
    const auto AllowBAsPuzzle = [](TConstArrayView<FAssignment> Candidate)
    {
        return Candidate[1].Role == ESideRole::Puzzle;
    };
    const auto BacktrackingPool = EnumerateRuntimeExpeditionSidePatternPairs(Endpoints, AllowBAsPuzzle);
    if (TestEqual(TEXT("Only EndB can guarantee tested allocation"), BacktrackingPool.Num(), 1))
    {
        TestEqual(TEXT("Correct guaranteed room"), BacktrackingPool[0].GuaranteedPuzzleRoomId, EndB);
    }
    TSet<ESideRole> ObservedBattleRoles;
    for (int32 Seed = 0; Seed < 64; ++Seed)
    {
        if (TestTrue(TEXT("Both eligible battle subtypes preserve the pattern"),
            TryAssignRuntimeExpeditionSideContent(Endpoints, Seed, AllowBAsPuzzle, Assignments)))
        {
            TestEqual(TEXT("Restricted endpoint gets the only eligible family"), Assignments[1].PuzzleFamilyId, Mirrors);
            if (Assignments[0].Role == ESideRole::Puzzle)
            {
                TestEqual(TEXT("Family search reserves the restrictive endpoint"), Assignments[0].PuzzleFamilyId, Plates);
            }
            else
            {
                ObservedBattleRoles.Add(Assignments[0].Role);
            }
        }
    }
    TestEqual(TEXT("Both battle subtypes selected in fixture"), ObservedBattleRoles.Num(), 2);

    Endpoints[0].bMiniBossEligible = false;
    TestFalse(TEXT("Reject if the free endpoint supports only one subtype"),
        TryAssignRuntimeExpeditionSideContent(Endpoints, 422, AllowBAsPuzzle, Assignments));
    TestTrue(TEXT("Failed selection leaves no stale assignments"), Assignments.IsEmpty());
    Endpoints[0].bMiniBossEligible = true;
    Endpoints[0].PuzzleFamilyIds = {Mirrors};
    TestFalse(TEXT("Reject when no two distinct families can satisfy the complementary masks"),
        TryAssignRuntimeExpeditionSideContent(Endpoints, 423, AllowBAsPuzzle, Assignments));
    Endpoints[0].PuzzleFamilyIds.Add(Plates);
    TestFalse(TEXT("Reject even when both endpoint assets exist if one subtype violates the shared budget"),
        TryAssignRuntimeExpeditionSideContent(Endpoints, 424,
            [](TConstArrayView<FAssignment> Candidate)
            {
                return Candidate[0].Role != ESideRole::MiniBoss && Candidate[1].Role != ESideRole::MiniBoss;
            }, Assignments));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeChallengePacingTest,
    "GirlSavior.Expeditions.RuntimeLongContent.ChallengePacing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeChallengePacingTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Trap threshold before 23"), GetRuntimeExpeditionChallengeQuotas(22, 0).Traps, 1);
    TestEqual(TEXT("Trap threshold at 23"), GetRuntimeExpeditionChallengeQuotas(23, 0).Traps, 2);
    TestEqual(TEXT("Puzzle threshold before 30"), GetRuntimeExpeditionChallengeQuotas(29, 0).Puzzles, 1);
    TestEqual(TEXT("Puzzle threshold at 30"), GetRuntimeExpeditionChallengeQuotas(30, 0).Puzzles, 2);
    TestEqual(TEXT("Trap threshold before 38"), GetRuntimeExpeditionChallengeQuotas(37, 0).Traps, 2);
    TestEqual(TEXT("Trap threshold at 38"), GetRuntimeExpeditionChallengeQuotas(38, 0).Traps, 3);
    TestEqual(TEXT("Puzzle threshold before 45"), GetRuntimeExpeditionChallengeQuotas(44, 0).Puzzles, 2);
    TestEqual(TEXT("Puzzle threshold at 45"), GetRuntimeExpeditionChallengeQuotas(45, 0).Puzzles, 3);
    TestEqual(TEXT("Mandatory and terminal puzzles can raise the quota to four"),
        GetRuntimeExpeditionChallengeQuotas(50, 4).Puzzles, 4);

    const FName Fork(TEXT("Fork")), Quiet(TEXT("Quiet")), QuietTurn(TEXT("QuietTurn")), Merge(TEXT("Merge"));
    const FName Risk(TEXT("Risk")), RiskTurn(TEXT("RiskTurn")), Goal(TEXT("Goal"));
    const TArray<FName> RoomIds = {Fork, Quiet, QuietTurn, Risk, RiskTurn, Merge, Goal, EndA, EndB};
    TArray<FGirlSaviorRuntimeExpeditionContentLink> Links = {
        {Fork, Quiet}, {Quiet, QuietTurn}, {QuietTurn, Merge}, {Fork, Risk}, {Risk, RiskTurn},
        {RiskTurn, Merge}, {Merge, Goal}, {Quiet, EndA}, {Risk, EndB},
    };
    const TArray<FName> Primary = {Fork, Quiet, QuietTurn, Merge, Goal};
    const TArray<FName> Alternate = {Fork, Risk, RiskTurn, Merge, Goal};
    const TSet<FName> OrdinaryCombat = {Quiet, Risk, QuietTurn, RiskTurn, Merge, Goal};
    TArray<FGirlSaviorRuntimeExpeditionChallenge> Challenges = {
        {EndA, Plates, EChallengeKind::Puzzle, true},
        {EndB, Mirrors, EChallengeKind::Puzzle, true},
    };
    FString Reason;
    TestTrue(TEXT("Separated terminal puzzles raise quota on connected split route"),
        ValidateRuntimeExpeditionChallengePacing(RoomIds, Links, Primary, Alternate, Challenges, OrdinaryCombat, Reason));
    Challenges[1].bMandatoryOrTerminalPuzzle = false;
    TestFalse(TEXT("Ordinary optional puzzle cannot raise quota"),
        ValidateRuntimeExpeditionChallengePacing(RoomIds, Links, Primary, Alternate, Challenges, OrdinaryCombat, Reason));
    Challenges[1] = {EndB, Plates, EChallengeKind::Puzzle, true};
    TestFalse(TEXT("Puzzle family must be distinct across legs"),
        ValidateRuntimeExpeditionChallengePacing(RoomIds, Links, Primary, Alternate, Challenges, OrdinaryCombat, Reason));
    Challenges[1] = {EndB, Floor, EChallengeKind::Trap, false};
    TestTrue(TEXT("Sparse eligible trap pool stays within quota"),
        ValidateRuntimeExpeditionChallengePacing(RoomIds, Links, Primary, Alternate, Challenges, OrdinaryCombat, Reason));
    Links.Add({EndA, Merge});
    Links.Add({EndB, Merge});
    TestFalse(TEXT("Physical shortcut through merge violates spacing"),
        ValidateRuntimeExpeditionChallengePacing(RoomIds, Links, Primary, Alternate, Challenges, OrdinaryCombat, Reason));
    Links.Pop();
    Links.Pop();
    Challenges[1] = {Risk, Floor, EChallengeKind::Trap, false};
    const TSet<FName> PrimaryHeavyCombat = {Quiet, QuietTurn, EndB, Goal};
    TestFalse(TEXT("Whole-map combat quota cannot compensate for a deficient alternate route"),
        ValidateRuntimeExpeditionChallengePacing(RoomIds, Links, Primary, Alternate, Challenges,
            PrimaryHeavyCombat, Reason));
    Challenges[1] = {EndB, Floor, EChallengeKind::Trap, false};
    Links.RemoveAt(2);
    TestFalse(TEXT("Ordered path cannot invent a missing physical link"),
        ValidateRuntimeExpeditionChallengePacing(RoomIds, Links, Primary, Alternate, Challenges, OrdinaryCombat, Reason));
    return true;
}

#endif
