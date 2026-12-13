#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRouteSize.h"
#include "Misc/AutomationTest.h"

using namespace GirlSavior::ExpeditionAssembly;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeExpeditionSizeExamplesTest,
    "GirlSavior.ExpeditionRuntimeGeneration.SizePolicy.WorkedExamples",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeExpeditionSizeBoundsTest,
    "GirlSavior.ExpeditionRuntimeGeneration.SizePolicy.CompatibilityAndBounds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeExpeditionSizeContentThresholdsTest,
    "GirlSavior.ExpeditionRuntimeGeneration.SizePolicy.ContentThresholds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeExpeditionSizeExamplesTest::RunTest(const FString& Parameters)
{
    FGirlSaviorExpeditionRouteSizePolicy Policy;
    Policy.bScalable = true;
    for (int32 RoomCount = 1; RoomCount <= MaximumRuntimeExpeditionRooms; ++RoomCount)
    {
        Policy.CompatibleRoomCounts.Add(RoomCount);
    }

    constexpr EGirlSaviorExpeditionMode Modes[] = {
        EGirlSaviorExpeditionMode::HeroineRescue, EGirlSaviorExpeditionMode::Hunt,
        EGirlSaviorExpeditionMode::WeaponSearch, EGirlSaviorExpeditionMode::Reconnaissance,
        EGirlSaviorExpeditionMode::ResourceGathering,
    };
    constexpr struct
    {
        int32 Level;
        int32 MaxLevel;
        int32 RoomCounts[UE_ARRAY_COUNT(Modes)];
    } Examples[] = {
        {1, 10, {16, 15, 13, 12, 11}},
        {1, 50, {16, 15, 13, 12, 11}},
        {5, 10, {23, 21, 19, 17, 15}},
        {9, 10, {43, 39, 36, 33, 28}},
        {10, 10, {50, 46, 42, 38, 33}},
        {10, 50, {17, 16, 14, 13, 12}},
        {25, 50, {24, 22, 20, 18, 16}},
        {40, 50, {38, 35, 31, 28, 25}},
        {50, 50, {50, 46, 42, 38, 33}},
    };
    for (const auto& Example : Examples)
    {
        for (int32 TypeRank = 0; TypeRank < UE_ARRAY_COUNT(Modes); ++TypeRank)
        {
            TestEqual(FString::Printf(TEXT("Level %d/%d and length rank %d"), Example.Level, Example.MaxLevel, TypeRank),
                ResolveRuntimeExpeditionRoomCount(Policy, Modes[TypeRank], 1, Example.Level, Example.MaxLevel),
                Example.RoomCounts[TypeRank]);
        }
    }

    return true;
}

bool FGirlSaviorRuntimeExpeditionSizeBoundsTest::RunTest(const FString& Parameters)
{
    FGirlSaviorExpeditionRouteSizePolicy Policy;
    const auto ResolveRescue = [&Policy](int32 Level, int32 FirstLevel = 1, int32 MaxLevel = 10)
    {
        return ResolveRuntimeExpeditionRoomCount(Policy, EGirlSaviorExpeditionMode::HeroineRescue,
            FirstLevel, Level, MaxLevel);
    };

    Policy.CompatibleRoomCounts = {14};
    TestEqual(TEXT("Compact Recon preserves 14 rooms independently of type weight"), ResolveRuntimeExpeditionRoomCount(
        Policy, EGirlSaviorExpeditionMode::Reconnaissance, 1, 10, 10), 14);
    Policy.CompatibleRoomCounts = {20};
    TestEqual(TEXT("Compact rescue preserves 20 rooms at the first level"), ResolveRescue(1), 20);
    Policy.CompatibleRoomCounts.Add(21);
    TestEqual(TEXT("Compact policy requires one compatible total"), ResolveRescue(10), 0);

    Policy.bScalable = true;
    Policy.CompatibleRoomCounts = {50, 30, 20, 16};
    TestEqual(TEXT("A gap rounds down to the closest compatible total"), ResolveRescue(5), 20);
    TestEqual(TEXT("Progress below the range clamps to the first level"), ResolveRescue(-1), 16);
    TestEqual(TEXT("Progress above the range clamps to the maximum"), ResolveRescue(11), 50);
    TestEqual(TEXT("A single progression level is the maximum"), ResolveRescue(5, 5, 5), 50);
    TestEqual(TEXT("A reversed progression range is malformed"), ResolveRescue(5, 6, 4), 0);
    TestEqual(TEXT("An extreme level span preserves exact arithmetic"), ResolveRescue(0, MIN_int32, MAX_int32), 20);
    TestEqual(TEXT("An extreme span cannot reach the last size early"), ResolveRescue(MAX_int32 - 1, MIN_int32, MAX_int32), 30);
    TestEqual(TEXT("The extreme span reaches the last size at the maximum"), ResolveRescue(MAX_int32, MIN_int32, MAX_int32), 50);

    Policy.CardRoomLimit = 12;
    TestEqual(TEXT("No compatible size fits the individual ceiling"), ResolveRescue(10), 0);
    Policy.CompatibleRoomCounts = {11, 12, 30};
    TestEqual(TEXT("Use the largest compatible total when all fall below the desired minimum"), ResolveRescue(1), 12);
    Policy.CompatibleRoomCounts = {12};
    TestEqual(TEXT("A single compatible total remains fixed"), ResolveRescue(1), 12);

    Policy.CardRoomLimit = 50;
    Policy.StartingRoomCount = 20;
    Policy.CompatibleRoomCounts = {20, 21, 22};
    TestEqual(TEXT("A half-room at the midpoint rounds up"), ResolveRescue(2, 1, 3), 21);
    Policy.LengthRatioNumerator = 2;
    Policy.LengthRatioDenominator = 2;
    TestEqual(TEXT("Equal type weights give Gathering the same ceiling as Rescue"),
        ResolveRuntimeExpeditionRoomCount(Policy, EGirlSaviorExpeditionMode::ResourceGathering, 1, 10, 10), 22);
    Policy.LengthRatioDenominator = 0;
    TestEqual(TEXT("A zero length ratio denominator is malformed"), ResolveRescue(1), 0);
    Policy.LengthRatioDenominator = 2;
    Policy.CompatibleRoomCounts.Add(51);
    TestEqual(TEXT("A supported-size list may not claim 51 rooms"), ResolveRescue(1), 0);

    return true;
}

bool FGirlSaviorRuntimeExpeditionSizeContentThresholdsTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("20 rooms have one dead end"), ResolveScalableExpeditionDeadEndCount(20), 1);
    TestEqual(TEXT("21 rooms have two dead ends"), ResolveScalableExpeditionDeadEndCount(21), 2);
    TestEqual(TEXT("30 rooms have two dead ends"), ResolveScalableExpeditionDeadEndCount(30), 2);
    TestEqual(TEXT("31 rooms have three dead ends"), ResolveScalableExpeditionDeadEndCount(31), 3);
    TestEqual(TEXT("40 rooms have three dead ends"), ResolveScalableExpeditionDeadEndCount(40), 3);
    TestEqual(TEXT("41 rooms have four dead ends"), ResolveScalableExpeditionDeadEndCount(41), 4);
    TestEqual(TEXT("50 rooms have four dead ends"), ResolveScalableExpeditionDeadEndCount(50), 4);
    TestEqual(TEXT("51 rooms exceed the supported dead-end budget"), ResolveScalableExpeditionDeadEndCount(51), 0);
    TestEqual(TEXT("36 rooms have one campfire"), ResolveScalableExpeditionCampfireCount(36), 1);
    TestEqual(TEXT("37 rooms have two campfires"), ResolveScalableExpeditionCampfireCount(37), 2);
    TestEqual(TEXT("51 rooms still calculate two campfires"), ResolveScalableExpeditionCampfireCount(51), 2);
    TestEqual(TEXT("52 rooms calculate a future third campfire"), ResolveScalableExpeditionCampfireCount(52), 3);

    const FIntPoint WitnessCounts[] = {
        {18, 15}, {20, 15}, {21, 15}, {30, 14}, {31, 14}, {32, 14}, {33, 14},
        {36, 14}, {37, 14}, {40, 14}, {41, 14}, {44, 14}, {50, 14},
    };
    for (const FIntPoint Witness : WitnessCounts)
    {
        const FIntPoint QuietRange(Witness.X >= 44 ? 4 : 0, Witness.X >= 44 ? 5 : 10);
        for (int32 Seed = 0; Seed < 32; ++Seed)
        {
            FGirlSaviorScalableExpeditionSections Sections;
            if (!TestTrue(FString::Printf(TEXT("Feasible scalable counts at %d rooms"), Witness.X),
                TryAllocateScalableExpeditionSections(Witness.X, Witness.Y, QuietRange, Seed, Sections)))
            {
                return false;
            }
            const FIntPoint SpurRange = ResolveScalableExpeditionSpurRoomRange(Witness.X);
            int32 Total = Witness.Y + Sections.QuietLegRoomCount + Sections.RiskLegRoomCount;
            for (const int32 Depth : Sections.SpurRoomCounts)
            {
                TestTrue(TEXT("A spur stays inside the depth range"), Depth >= SpurRange.X && Depth <= SpurRange.Y);
                Total += Depth;
            }
            TestEqual(TEXT("Sections spend the exact selected room count"), Total, Witness.X);
            TestEqual(TEXT("The planner reserves the promised number of spurs"), Sections.SpurRoomCounts.Num(),
                ResolveScalableExpeditionDeadEndCount(Witness.X));
            if (Witness.X >= 44)
            {
                const int32 RiskExtra = Sections.RiskLegRoomCount - Sections.QuietLegRoomCount;
                TestTrue(TEXT("The risk leg is two to four rooms longer"), RiskExtra >= 2 && RiskExtra <= 4);
            }
        }
    }
    FGirlSaviorScalableExpeditionSections ImpossibleSections;
    TestFalse(TEXT("No long route can spend the budget exclusively on shared rooms"),
        TryAllocateScalableExpeditionSections(50, 35, FIntPoint(4, 5), 1, ImpossibleSections));
    TestFalse(TEXT("The scalable allocator rejects 51 rooms"),
        TryAllocateScalableExpeditionSections(51, 14, FIntPoint(4, 5), 1, ImpossibleSections));
    return true;
}

#endif
