#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionChallengeRules.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#if WITH_EDITOR
#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionTableGenerator.h"
#include "Progression/GirlSaviorProgressionRules.h"
#endif

namespace
{
using namespace GirlSavior::ExpeditionAssembly;
using FAssignment = FGirlSaviorRuntimeExpeditionSideAssignment;
using FEndpoint = FGirlSaviorRuntimeExpeditionSideEndpoint;
using ESideRole = EGirlSaviorRuntimeExpeditionSideRole;

struct FTerminalCounts
{
    int32 Recipes = 0;
    int32 Puzzles = 0;
    int32 Elites = 0;
    int32 MiniBosses = 0;

    void Add(ESideRole Role)
    {
        Puzzles += int32(Role == ESideRole::Puzzle);
        Elites += int32(Role == ESideRole::Elite);
        MiniBosses += int32(Role == ESideRole::MiniBoss);
    }

    int32 Battles() const { return Elites + MiniBosses; }
    int32 Slots() const { return Puzzles + Battles(); }

    FString Describe() const
    {
        return FString::Printf(TEXT("recipes=%d puzzles=%d/%d battles=%d/%d elite=%d/%d miniBoss=%d/%d"),
            Recipes, Puzzles, Slots(), Battles(), Slots(), Elites, Battles(), MiniBosses, Battles());
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPassageTerminalDrawDistribution,
    "GirlSavior.ExpeditionRuntimeGeneration.PassageDistribution.TerminalDraws",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorPassageTerminalDrawDistribution::RunTest(const FString& Parameters)
{
    const FName GuaranteedId(TEXT("EndA"));
    const TArray<FName> Families = {TEXT("Plates"), TEXT("Mirrors"), TEXT("Chests")};
    const TArray<FEndpoint> Endpoints = {
        {GuaranteedId, Families, true, true},
        {TEXT("EndB"), Families, true, true},
        {TEXT("EndC"), Families, true, true},
        {TEXT("EndD"), Families, true, true},
    };
    // Only the first endpoint can be guaranteed. This exposes the free-slot denominator.
    const auto RequiresFirstPuzzle = [GuaranteedId](TConstArrayView<FAssignment> Candidate)
    {
        return Candidate.ContainsByPredicate([GuaranteedId](const FAssignment& Assignment)
        {
            return Assignment.RoomId == GuaranteedId && Assignment.Role == ESideRole::Puzzle;
        });
    };
    constexpr int32 SeedCount = 1024;
    for (const int32 EndpointCount : {3, 4})
    {
        FTerminalCounts FreeSlots;
        int32 BattleCountHistogram[4] = {};
        int32 BattlesByEndpoint[4] = {};
        int32 GuaranteedPuzzles = 0;
        for (int32 Sample = 0; Sample < SeedCount; ++Sample)
        {
            const int32 Seed = int32(0x82A2B175u + uint32(Sample) * 0x9E3779B9u);
            TArray<FAssignment> Assignments;
            if (!TryAssignRuntimeExpeditionSideContent(MakeArrayView(Endpoints).Left(EndpointCount),
                Seed, RequiresFirstPuzzle, Assignments) || Assignments.Num() != EndpointCount
                || Assignments[0].RoomId != GuaranteedId || Assignments[0].Role != ESideRole::Puzzle)
            {
                AddError(FString::Printf(TEXT("Missing guaranteed puzzle or terminal assignments: endpoints=%d seed=%d"),
                    EndpointCount, Seed));
                return false;
            }
            ++GuaranteedPuzzles;
            ++FreeSlots.Recipes;
            int32 BattlesInRecipe = 0;
            for (int32 Index = 1; Index < Assignments.Num(); ++Index)
            {
                const ESideRole Role = Assignments[Index].Role;
                FreeSlots.Add(Role);
                const int32 Battle = int32(Role != ESideRole::Puzzle);
                BattlesByEndpoint[Index] += Battle;
                BattlesInRecipe += Battle;
            }
            ++BattleCountHistogram[BattlesInRecipe];
        }
        AddInfo(FString::Printf(TEXT("Before fit, %d endpoints: guaranteed=%d/%d; free %s; battle totals [0,1,2,3]=[%d,%d,%d,%d]"),
            EndpointCount, GuaranteedPuzzles, SeedCount, *FreeSlots.Describe(),
            BattleCountHistogram[0], BattleCountHistogram[1], BattleCountHistogram[2], BattleCountHistogram[3]));
        for (int32 Index = 1; Index < EndpointCount; ++Index)
        {
            TestTrue(FString::Printf(TEXT("%d endpoints: free endpoint %d has a 50%% battle share"), EndpointCount, Index),
                FMath::Abs(BattlesByEndpoint[Index] / double(SeedCount) - 0.5) <= 0.06);
        }
        TestTrue(TEXT("Mini-boss share is 25% among battle terminals"),
            FreeSlots.Battles() > 0 && FMath::Abs(FreeSlots.MiniBosses / double(FreeSlots.Battles()) - 0.25) <= 0.06);
        if (EndpointCount == 3)
        {
            const double ExpectedShares[] = {0.25, 0.5, 0.25};
            for (int32 Battles = 0; Battles < UE_ARRAY_COUNT(ExpectedShares); ++Battles)
            {
                TestTrue(FString::Printf(TEXT("Independent draw distribution for %d battles"), Battles),
                    FMath::Abs(BattleCountHistogram[Battles] / double(SeedCount) - ExpectedShares[Battles]) <= 0.06);
            }
        }
        else
        {
            TestEqual(TEXT("Complementary draw excludes zero battles"), BattleCountHistogram[0], 0);
            TestEqual(TEXT("Complementary draw excludes three battles"), BattleCountHistogram[3], 0);
            TestTrue(TEXT("Complementary draw gives one or two battles equally often"),
                FMath::Abs(BattleCountHistogram[1] / double(SeedCount) - 0.5) <= 0.06);
        }
    }
    return true;
}

#if WITH_EDITOR
namespace
{
ESideRole ReadTerminalRole(FName RoleId)
{
    if (RoleId == TEXT("SpurElite")) { return ESideRole::Elite; }
    if (RoleId == TEXT("SpurMiniBoss")) { return ESideRole::MiniBoss; }
    return ESideRole::Puzzle;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPassageTerminalFitDistribution,
    "GirlSavior.ExpeditionRuntimeGeneration.PassageDistribution.TerminalFit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorPassageTerminalFitDistribution::RunTest(const FString& Parameters)
{
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    const auto* SavedTable = Camp ? Camp->ExpeditionCatalog.Get() : nullptr;
    FText Error;
    const auto* Card = SavedTable ? SavedTable->FindUniqueExpedition(TEXT("Rescue.Liora"), Error) : nullptr;
    const auto* Modules = Card ? Card->LaunchPolicy.AssemblyCatalog.LoadSynchronous() : nullptr;
    FGirlSaviorExpeditionTypeSnapshot Type;
    if (!TestTrue(TEXT("Saved Liora catalog and departure type resolve"), Modules
        && SavedTable->TryResolveDepartureType(Card->Mode, Type, Error) && Type.IsValid()))
    {
        return false;
    }

    auto* Table = DuplicateObject<UGirlSaviorExpeditionCatalog>(SavedTable, GetTransientPackage());
    FGirlSaviorExpeditionAssemblyRequest Request;
    Request.MissionId = Modules->MissionId;
    Request.ObjectiveId = Modules->ObjectiveId;
    Request.Eligibility.KnownThreatIds = {TEXT("Pursuer"), TEXT("Shooter"), TEXT("Charger")};
    const int32 AuthoredMaximumLevel = Camp->ProgressionRules ? Camp->ProgressionRules->ExperienceRules.MaximumLevel : 0;
    if (!TestTrue(TEXT("Saved progression exposes an intermediate level"), AuthoredMaximumLevel >= 3))
    {
        return false;
    }

    const auto Measure = [&](int32 RequestedRooms, int32 Level, int32 MaximumLevel, int32 SeedCount)
    {
        const int32 ExpectedRooms = Modules->TableSettings.ResolveRoomCount(
            Table->RouteSize, Card->Mode, false, Level, MaximumLevel);
        if (!TestTrue(TEXT("Fixture resolves an exact supported size"), ExpectedRooms > 0
            && (!RequestedRooms || RequestedRooms == ExpectedRooms)))
        {
            return;
        }

        FGirlSaviorExpeditionProgressInputs Progress;
        Progress.HeroLevel = Level;
        Request.Budget = GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Type, Progress);
        FTerminalCounts BeforeFit;
        FTerminalCounts AfterFit;
        FTerminalCounts Selected;
        int32 ReserveRecipes = 0;
        int32 FittedReserveRecipes = 0;
        int32 PlannerAttempts = 0;
        int32 ExaminedPlacements = 0;
        int32 FailedSeeds = 0;
        for (int32 Seed = 0; Seed < SeedCount; ++Seed)
        {
            Request.Seed = Seed;
            FGirlSaviorRuntimeExpeditionPlan Plan;
            FGirlSaviorRuntimeExpeditionContent Content;
            FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
            TOptional<FGirlSaviorResolvedExpeditionPuzzle> Puzzle;
            const bool bBuilt = TryBuildTableExpedition(*Modules, *Table, Request, MaximumLevel, false,
                nullptr, Plan, Content, Puzzle, Diagnostics,
                [&](const FGirlSaviorRuntimeExpeditionProfile& Profile, bool bFitted, bool bReserve)
                {
                    ++BeforeFit.Recipes;
                    AfterFit.Recipes += int32(bFitted);
                    ReserveRecipes += int32(bReserve);
                    FittedReserveRecipes += int32(bReserve && bFitted);
                    for (const auto& Spur : Profile.Spurs)
                    {
                        const ESideRole Role = ReadTerminalRole(Spur.Rooms.Last().RoleId);
                        BeforeFit.Add(Role);
                        if (bFitted) { AfterFit.Add(Role); }
                    }
                });
            PlannerAttempts += Diagnostics.Attempts;
            ExaminedPlacements += Diagnostics.ExaminedPlacements;
            if (!bBuilt)
            {
                ++FailedSeeds;
                AddInfo(FString::Printf(TEXT("Table seed rejected: rooms=%d level=%d cap=%d seed=%d reason=%s"),
                    ExpectedRooms, Level, MaximumLevel, Seed, *Diagnostics.Reason));
                continue;
            }

            ++Selected.Recipes;
            TestEqual(TEXT("Fit preserves the requested physical budget"), Plan.Layout.Rooms.Num(), ExpectedRooms);
            TestEqual(TEXT("Fit preserves the requested spur count"), Plan.Spurs.Num(),
                ResolveScalableExpeditionDeadEndCount(ExpectedRooms));
            int32 PuzzleTerminals = 0;
            for (const auto& Spur : Plan.Spurs)
            {
                const auto* Terminal = Plan.Layout.Rooms.FindByPredicate([&Spur](const auto& Room)
                {
                    return Room.SlotId == Spur.RoomIds.Last();
                });
                if (TestNotNull(TEXT("The planned spur terminal has a physical room"), Terminal))
                {
                    const ESideRole Role = ReadTerminalRole(Terminal->RoleId);
                    Selected.Add(Role);
                    PuzzleTerminals += int32(Role == ESideRole::Puzzle);
                }
            }
            TestTrue(TEXT("Every fitted route retains a guaranteed puzzle"), PuzzleTerminals > 0);
        }

        const auto LogStage = [&](const TCHAR* Stage, const FTerminalCounts& Counts)
        {
            AddInfo(FString::Printf(TEXT("Liora rooms=%d level=%d cap=%d %s: %s guaranteed=%d freePuzzles=%d/%d freeBattles=%d/%d"),
                ExpectedRooms, Level, MaximumLevel, Stage, *Counts.Describe(), Counts.Recipes,
                Counts.Puzzles - Counts.Recipes, Counts.Slots() - Counts.Recipes,
                Counts.Battles(), Counts.Slots() - Counts.Recipes));
        };
        LogStage(TEXT("submitted to fit"), BeforeFit);
        LogStage(TEXT("passed native fit"), AfterFit);
        LogStage(TEXT("selected by Table"), Selected);
        AddInfo(FString::Printf(TEXT("Liora rooms=%d level=%d cap=%d rejectedRecipes=%d/%d fittedReserve=%d/%d failedSeeds=%d/%d plannerAttempts=%d examinedPlacements=%d"),
            ExpectedRooms, Level, MaximumLevel, BeforeFit.Recipes - AfterFit.Recipes, BeforeFit.Recipes,
            FittedReserveRecipes, ReserveRecipes, FailedSeeds, SeedCount, PlannerAttempts, ExaminedPlacements));
        TestTrue(TEXT("At least one researched seed produces a fitted Table route"), Selected.Recipes > 0);
        TestTrue(TEXT("Selected <= fitted <= submitted"), Selected.Recipes <= AfterFit.Recipes
            && AfterFit.Recipes <= BeforeFit.Recipes);
    };

    const int32 MidLevel = (AuthoredMaximumLevel + 1) / 2;
    for (const int32 Level : {1, MidLevel, AuthoredMaximumLevel})
    {
        Measure(0, Level, AuthoredMaximumLevel, 24);
    }
    Measure(0, MidLevel, AuthoredMaximumLevel + 4, 24);

    // Keep the authored catalog intact. A transient Table forces exact room-count boundaries.
    for (const int32 Rooms : {20, 21, 30, 31, 36, 37, 40, 41, 44, 50})
    {
        Table->RouteSize.StartingRoomCount = Table->RouteSize.SharedRoomLimit = Rooms;
        Measure(Rooms, AuthoredMaximumLevel, AuthoredMaximumLevel, 8);
    }
    return true;
}
#endif

#endif
