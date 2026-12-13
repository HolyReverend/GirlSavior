#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Reverse.h"
#include "Misc/AutomationTest.h"

#include <initializer_list>

namespace
{
using namespace GirlSavior::ExpeditionAssembly;
using ESide = EGirlSaviorRoomSide;
using EInsert = EGirlSaviorRoomInsert;
using EMode = EGirlSaviorExpeditionMode;
using EFailure = EGirlSaviorRuntimeExpeditionFailure;

const FName FirstLandmark(TEXT("Reconnaissance.Borderland.Marker.First"));
const FName SecondLandmark(TEXT("Reconnaissance.Borderland.Marker.Second"));
const FName EarlyHub(TEXT("EarlyHub"));
const FName FinalExit(TEXT("FinalExit"));
const FName RescueArena(TEXT("RescueArena"));

struct FRuntimePlannerFixture
{
    FGirlSaviorRuntimeExpeditionRequest Request;
    FGirlSaviorRuntimeExpeditionContent Content;
};

FSoftClassPath FixtureClass(const FString& Name)
{
    return FSoftClassPath(FString::Printf(TEXT("/Game/TestFixtures/Step38/%s.%s_C"), *Name, *Name));
}

FGirlSaviorRoomOpening MakeOpening(ESide Side, int32 WidthInGridSteps, FName FormatId)
{
    static const FName SideNames[] = {TEXT("East"), TEXT("North"), TEXT("West"), TEXT("South")};
    const int32 OutwardTurns = static_cast<int32>(Side);
    const double InwardYaw = 90.0 * ((OutwardTurns + 2) % 4);
    const FVector OutwardDirection = FRotator(0.0, OutwardTurns * 90.0, 0.0).Vector();
    const FVector LandingPositionCm = OutwardDirection * (WidthInGridSteps * 50.0 - 150.0) + FVector(0, 0, 100);
    FGirlSaviorRoomOpening Opening;
    Opening.OpeningId = SideNames[OutwardTurns];
    Opening.Side = Side;
    Opening.FormatId = FormatId;
    Opening.AllowedInserts = {EInsert::Arch, EInsert::Gate, EInsert::Wall};
    Opening.EntryTransformLocal = FTransform(FRotator(0.0, InwardYaw, 0.0), LandingPositionCm);
    return Opening;
}

void AddModule(FRuntimePlannerFixture& Fixture, const FGirlSaviorRuntimeExpeditionSlotRule& Slot,
    int32 WidthInGridSteps, std::initializer_list<ESide> ActiveSides, FName ObjectiveId = NAME_None,
    int32 YawQuarterTurns = 0)
{
    FGirlSaviorRuntimeExpeditionModule& Module = Fixture.Content.Modules.AddDefaulted_GetRef();
    const FString Name = FString::Printf(TEXT("Room_%d"), Fixture.Content.Modules.Num());
    Module.ModuleClass = FixtureClass(Name);
    Module.Payload.TemplateId = FName(*Name);
    Module.Payload.VariantId = FName(*FString::Printf(TEXT("%s_Variant"), *Name));
    Module.SourceId = Slot.SourceId;
    Module.Payload.RoleId = Slot.RoleId;
    Module.Payload.ObjectiveId = ObjectiveId;
    Module.FootprintInGridSteps = FIntPoint(WidthInGridSteps, WidthInGridSteps);
    Module.AllowedYawQuarterTurns = {YawQuarterTurns};
    FGirlSaviorRoomOpeningSet& ActiveSet = Module.AllowedActiveOpeningSets.AddDefaulted_GetRef();
    for (ESide Side : ActiveSides)
    {
        const auto& Opening = Module.Openings.Add_GetRef(MakeOpening(Side, WidthInGridSteps,
            Fixture.Content.ConnectionRules.FormatId));
        ActiveSet.OpeningIds.Add(Opening.OpeningId);
    }
    if (Slot.RoleId == TEXT("Start"))
    {
        Module.Openings.Add(MakeOpening(ESide::West, WidthInGridSteps, Fixture.Content.ConnectionRules.FormatId));
    }
}

FGirlSaviorRuntimeExpeditionSlotRule AddSlot(FRuntimePlannerFixture& Fixture,
    TArray<FGirlSaviorRuntimeExpeditionSlotRule>& Section, FName RoleId, FName SourceId,
    int32 WidthInGridSteps, std::initializer_list<ESide> ActiveSides, FName ObjectiveId = NAME_None,
    int32 YawQuarterTurns = 0)
{
    const FGirlSaviorRuntimeExpeditionSlotRule Slot{RoleId, SourceId};
    Section.Add(Slot);
    AddModule(Fixture, Slot, WidthInGridSteps, ActiveSides, ObjectiveId, YawQuarterTurns);
    return Slot;
}

FRuntimePlannerFixture MakeFixture(EMode Mode, FName MissionId, FName ObjectiveId, int32 PhysicalRoomCount,
    int32 PrimaryPathRoomCount, int32 AlternatePathRoomCount = 0)
{
    FRuntimePlannerFixture Fixture;
    auto& Request = Fixture.Request;
    Request.RegionId = TEXT("Abyss.Borderland");
    Request.Assembly.MissionId = MissionId;
    Request.Assembly.ObjectiveId = ObjectiveId;
    Request.Assembly.Budget.Profile = Mode == EMode::Reconnaissance
        ? EGirlSaviorExpeditionSelectionProfile::Reconnaissance : EGirlSaviorExpeditionSelectionProfile::Rescue;
    Request.Assembly.Budget.DifficultyBudget = 2.75;
    Request.Profile.ProfileId = MissionId;
    Request.Profile.Revision = 2;
    Request.Profile.Mode = Mode;
    Request.Profile.Size.Scale.StartingRoomCount = PhysicalRoomCount;
    Request.Profile.Size.CompatibleRoomCounts = {PhysicalRoomCount};
    Request.Profile.PrimaryPathRoomCount = PrimaryPathRoomCount;
    Request.Profile.AlternatePathRoomCount = AlternatePathRoomCount;
    Request.Profile.Milestones.StartSourceId = TEXT("Start");
    Request.Profile.Milestones.EarlyExitSourceId = EarlyHub;
    Request.Profile.Milestones.FinalExitSourceId = FinalExit;
    Request.Profile.Milestones.FinalGateId = Mode == EMode::Reconnaissance
        ? FName(TEXT("Reconnaissance.Borderland.Gate.Final")) : FName(TEXT("Rescue.Liora.Gate.Final"));

    auto& Content = Fixture.Content;
    Content.MissionId = MissionId;
    Content.RegionId = Request.RegionId;
    Content.ObjectiveId = ObjectiveId;
    Content.Mode = Mode;
    Content.Revision = 3;
    Content.ConnectionRules.GridStepCm = 100.0;
    Content.MaximumGridCorner = FIntPoint(350, 200);
    Content.Catalog = FSoftObjectPath(TEXT("/Game/TestFixtures/Step38/Catalog.Catalog"));
    Content.ArchClass = FixtureClass(TEXT("Arch"));
    Content.GateClass = FixtureClass(TEXT("Gate"));
    Content.WallCapClass = FixtureClass(TEXT("WallCap"));
    return Fixture;
}

FRuntimePlannerFixture MakeReconnaissanceFixture()
{
    auto Fixture = MakeFixture(EMode::Reconnaissance, TEXT("Reconnaissance.Borderland"),
        TEXT("Reconnaissance.Borderland.Survey"), 14, 14);
    auto& Prefix = Fixture.Request.Profile.Prefix;
    const auto Straight = {ESide::West, ESide::East};
    AddSlot(Fixture, Prefix, TEXT("Start"), TEXT("Start"), 24, {ESide::East});
    AddSlot(Fixture, Prefix, TEXT("EarlyExit"), EarlyHub, 18, Straight);
    const auto EarlyPassage = AddSlot(Fixture, Prefix, TEXT("Passage"), TEXT("OpeningPassage"), 24, Straight);
    AddModule(Fixture, EarlyPassage, 24, {ESide::West, ESide::North});
    for (int32 Index = 0; Index < 9; ++Index)
    {
        if (Index == 3)
        {
            AddSlot(Fixture, Prefix, TEXT("ReconLandmark"), FirstLandmark, 18, Straight);
            Fixture.Content.Modules.Last().AllowedYawQuarterTurns = {0, 1};
            continue;
        }
        AddSlot(Fixture, Prefix, TEXT("Passage"), FName(*FString::Printf(TEXT("Passage_%d"), Index)), 12, Straight);
        Fixture.Content.Modules.Last().AllowedYawQuarterTurns = {0, 1};
    }
    auto& Suffix = Fixture.Request.Profile.Suffix;
    AddSlot(Fixture, Suffix, TEXT("ReconLandmark"), SecondLandmark, 18, Straight, Fixture.Request.Assembly.ObjectiveId);
    Fixture.Content.Modules.Last().AllowedYawQuarterTurns = {0, 1};
    AddSlot(Fixture, Suffix, TEXT("FinalExit"), FinalExit, 24, {ESide::West});
    Fixture.Content.Modules.Last().AllowedYawQuarterTurns = {0, 1};

    auto& Milestones = Fixture.Request.Profile.Milestones;
    Milestones.OrderedMilestoneSourceIds = {EarlyHub, FirstLandmark, SecondLandmark};
    Milestones.ObjectiveSourceId = SecondLandmark;
    Fixture.Content.Milestones = Milestones;
    return Fixture;
}

FRuntimePlannerFixture MakeLioraFixture()
{
    auto Fixture = MakeFixture(EMode::HeroineRescue, TEXT("Rescue.Liora"), TEXT("Liora"), 20, 17, 17);
    auto& Profile = Fixture.Request.Profile;
    const auto Straight = {ESide::West, ESide::East};
    AddSlot(Fixture, Profile.Prefix, TEXT("Start"), TEXT("Start"), 24, {ESide::East});
    const auto OpeningPassage = AddSlot(Fixture, Profile.Prefix, TEXT("Passage"), TEXT("OpeningPassage"), 12, Straight);
    AddModule(Fixture, OpeningPassage, 18, Straight);
    const FGirlSaviorRuntimeExpeditionSlotRule Introductions[] = {
        {TEXT("TeachPursuer"), TEXT("Rescue.Liora.IntroPursuer")},
        {TEXT("TeachShooter"), TEXT("Rescue.Liora.IntroShooter")},
        {TEXT("TeachCharger"), TEXT("Rescue.Liora.IntroCharger")},
    };
    for (const auto& Introduction : Introductions)
    {
        AddSlot(Fixture, Profile.Prefix, Introduction.RoleId, Introduction.SourceId, 24, Straight);
        Profile.Milestones.OrderedMilestoneSourceIds.Add(Introduction.SourceId);
    }
    AddSlot(Fixture, Profile.Prefix, TEXT("EarlyExit"), EarlyHub, 18, Straight);
    AddSlot(Fixture, Profile.Prefix, TEXT("Passage"), TEXT("ForkApproach"), 12, Straight);
    AddSlot(Fixture, Profile.Prefix, TEXT("Fork"), TEXT("Fork"), 18, {ESide::West, ESide::North, ESide::South});

    AddSlot(Fixture, Profile.QuietLeg, TEXT("Passage"), TEXT("QuietEntrance"), 24, {ESide::South, ESide::East});
    AddSlot(Fixture, Profile.QuietLeg, TEXT("Passage"), TEXT("QuietPassage"), 12, Straight);
    AddSlot(Fixture, Profile.QuietLeg, TEXT("Passage"), TEXT("QuietReturn"), 24, {ESide::West, ESide::South});
    AddSlot(Fixture, Profile.RiskLeg, TEXT("Passage"), TEXT("RiskEntrance"), 24, {ESide::North, ESide::East});
    // A rotated straight module keeps the world-space leg fixed while exercising local-side rotation.
    AddSlot(Fixture, Profile.RiskLeg, TEXT("Passage"), TEXT("RiskPassage"), 12, {ESide::North, ESide::South}, NAME_None, 1);
    AddSlot(Fixture, Profile.RiskLeg, TEXT("Passage"), TEXT("RiskReturn"), 24, {ESide::West, ESide::North});

    AddSlot(Fixture, Profile.Suffix, TEXT("Merge"), TEXT("Merge"), 18, {ESide::East, ESide::North, ESide::South});
    AddSlot(Fixture, Profile.Suffix, TEXT("Passage"), TEXT("SharedPassageOne"), 12, Straight);
    AddSlot(Fixture, Profile.Suffix, TEXT("Passage"), TEXT("SharedPassageTwo"), 12, Straight);
    AddSlot(Fixture, Profile.Suffix, TEXT("QuietApproach"), TEXT("QuietApproach"), 18, Straight);
    AddSlot(Fixture, Profile.Suffix, RescueArena, RescueArena, 24, Straight, Fixture.Request.Assembly.ObjectiveId);
    AddSlot(Fixture, Profile.Suffix, TEXT("FinalExit"), FinalExit, 24, {ESide::West});

    Profile.Milestones.OrderedMilestoneSourceIds.Append({EarlyHub, TEXT("Fork"), TEXT("Merge"),
        TEXT("QuietApproach"), RescueArena});
    Profile.Milestones.ObjectiveSourceId = RescueArena;
    Fixture.Content.Milestones = Profile.Milestones;
    return Fixture;
}

bool BuildFixture(FAutomationTestBase& Test, const FRuntimePlannerFixture& Fixture,
    FGirlSaviorRuntimeExpeditionPlan& OutPlan, FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    if (TryBuildRuntimeExpeditionPlan(Fixture.Request, Fixture.Content, OutPlan, OutDiagnostics))
    {
        return true;
    }
    Test.AddError(FString::Printf(TEXT("%s seed %d: %s (%s, attempts %d, placements %d)"),
        *Fixture.Request.Profile.ProfileId.ToString(), Fixture.Request.Assembly.Seed, *OutDiagnostics.Reason,
        *OutDiagnostics.SubjectId.ToString(), OutDiagnostics.Attempts, OutDiagnostics.ExaminedPlacements));
    return false;
}

FName FindVisit(const FGirlSaviorRuntimeExpeditionPlan& Plan, FName SourceId)
{
    const auto* Binding = Plan.RoomBindings.FindByPredicate([SourceId](const auto& Entry) { return Entry.SourceId == SourceId; });
    return Binding ? Binding->RoomId : NAME_None;
}

void ReverseContentDescriptors(FGirlSaviorRuntimeExpeditionContent& Content)
{
    Algo::Reverse(Content.Modules);
    for (auto& Module : Content.Modules)
    {
        Algo::Reverse(Module.Openings);
        Algo::Reverse(Module.AllowedYawQuarterTurns);
        Algo::Reverse(Module.AllowedActiveOpeningSets);
        for (auto& Set : Module.AllowedActiveOpeningSets)
        {
            Algo::Reverse(Set.OpeningIds);
        }
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimePlannerControls,
    "GirlSavior.ExpeditionRuntimeGeneration.Controls",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimePlannerControls::RunTest(const FString& Parameters)
{
    for (const auto& Fixture : {MakeReconnaissanceFixture(), MakeLioraFixture()})
    {
        const auto& Profile = Fixture.Request.Profile;
        FGirlSaviorRuntimeExpeditionPlan Plan;
        FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
        if (!BuildFixture(*this, Fixture, Plan, Diagnostics))
        {
            return false;
        }
        const int32 PhysicalCount = Profile.Size.Scale.StartingRoomCount;
        const bool bSplit = Profile.AlternatePathRoomCount != 0;
        TestEqual(TEXT("Physical count excludes shared visits counted twice"), Plan.SelectedPhysicalRoomCount, PhysicalCount);
        TestEqual(TEXT("Every physical room is resolved"), Plan.Layout.Rooms.Num(), PhysicalCount);
        TestEqual(TEXT("The merge adds one extra link over a linear layout"), Plan.Layout.Connections.Num(), PhysicalCount - 1 + bSplit);
        TestEqual(TEXT("Complete primary path"), Plan.PrimaryPath.Num(), Profile.PrimaryPathRoomCount);
        TestEqual(TEXT("Complete alternate path"), Plan.AlternatePath.Num(), Profile.AlternatePathRoomCount);
        TestTrue(TEXT("No authored shape identity"), Plan.Layout.ShapeId.IsNone());
        TestEqual(TEXT("The launch budget is carried through"), Plan.Layout.Request.Budget.DifficultyBudget, 2.75);
        TestEqual(TEXT("Exactly one unused opening is capped"), Plan.Layout.WallCaps.Num(), 1);
        TestTrue(TEXT("The first passage uses the 100 cm grid"), Plan.Layout.GridStepCm == 100.0);
        const auto* Gate = Plan.Layout.Connections.FindByPredicate([&Profile](const auto& Link)
        {
            return Link.ConnectionId == Profile.Milestones.FinalGateId;
        });
        if (TestNotNull(TEXT("The target gate has its reserved connection identity"), Gate))
        {
            TestTrue(TEXT("The final seam is gated from the objective to the final exit"),
                Gate->InsertKind == EInsert::Gate && Gate->GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective
                && Gate->First.RoomInstanceId == FindVisit(Plan, Profile.Milestones.ObjectiveSourceId)
                && Gate->Second.RoomInstanceId == FindVisit(Plan, FinalExit));
        }
        if (bSplit)
        {
            int32 SharedVisitCount = 0;
            for (FName VisitId : Plan.PrimaryPath)
            {
                SharedVisitCount += Plan.AlternatePath.Contains(VisitId);
            }
            TestEqual(TEXT("Both paths share 14 physical rooms"), SharedVisitCount, 14);
            TestTrue(TEXT("Fork and merge are distinct visits"), FindVisit(Plan, TEXT("Fork")) != FindVisit(Plan, TEXT("Merge")));
            TestTrue(TEXT("A local opening rotation was required"), Plan.Layout.Rooms.ContainsByPredicate([](const auto& Room)
            {
                return Room.YawQuarterTurns == 1;
            }));
        }
        for (const auto* Path : {&Plan.PrimaryPath, &Plan.AlternatePath})
        {
            if (Path->IsEmpty())
            {
                continue;
            }
            int32 PreviousIndex = INDEX_NONE;
            for (FName SourceId : Profile.Milestones.OrderedMilestoneSourceIds)
            {
                const int32 MilestoneIndex = Path->IndexOfByKey(FindVisit(Plan, SourceId));
                TestTrue(FString::Printf(TEXT("Ordered milestone %s"), *SourceId.ToString()), MilestoneIndex > PreviousIndex);
                PreviousIndex = MilestoneIndex;
            }
        }
        TestTrue(TEXT("Independent validation accepts the published control"), ValidateRuntimeExpeditionPlan(Plan, Fixture.Content, Diagnostics));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimePlannerSeedSweep,
    "GirlSavior.ExpeditionRuntimeGeneration.SeedSweep",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimePlannerSeedSweep::RunTest(const FString& Parameters)
{
    for (auto Fixture : {MakeReconnaissanceFixture(), MakeLioraFixture()})
    {
        auto Reordered = Fixture;
        ReverseContentDescriptors(Reordered.Content);
        TSet<FString> Courses;
        TSet<FString> Openings;
        int32 MostAttempts = 0;
        int32 MostExaminedPlacements = 0;
        for (int32 Seed = 0; Seed < 1000; ++Seed)
        {
            Fixture.Request.Assembly.Seed = Seed;
            Reordered.Request.Assembly.Seed = Seed;
            FGirlSaviorRuntimeExpeditionPlan Plan;
            FGirlSaviorRuntimeExpeditionPlan ReorderedPlan;
            FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
            FGirlSaviorRuntimeExpeditionDiagnostics ReorderedDiagnostics;
            if (!BuildFixture(*this, Fixture, Plan, Diagnostics)
                || !BuildFixture(*this, Reordered, ReorderedPlan, ReorderedDiagnostics))
            {
                return false;
            }
            if (Plan.PrimaryPath != ReorderedPlan.PrimaryPath || Plan.AlternatePath != ReorderedPlan.AlternatePath
                || Plan.RoomBindings != ReorderedPlan.RoomBindings || Plan.Layout.Rooms != ReorderedPlan.Layout.Rooms
                || Plan.Layout.Connections != ReorderedPlan.Layout.Connections || Plan.Layout.WallCaps != ReorderedPlan.Layout.WallCaps
                || !(Diagnostics.Geometry == ReorderedDiagnostics.Geometry)
                || Diagnostics.Attempts != ReorderedDiagnostics.Attempts
                || Diagnostics.ExaminedPlacements != ReorderedDiagnostics.ExaminedPlacements)
            {
                AddError(FString::Printf(TEXT("Descriptor order changes the resolved route or search at seed %d"), Seed));
                return false;
            }
            if (!Diagnostics.Geometry.IsValid() || Diagnostics.Attempts < 1 || Diagnostics.Attempts > 8
                || Diagnostics.ExaminedPlacements < 1 || Diagnostics.ExaminedPlacements > Diagnostics.Attempts * 256)
            {
                AddError(FString::Printf(TEXT("Invalid geometry or search counters at seed %d"), Seed));
                return false;
            }
            Courses.Add(Diagnostics.Geometry.Course);
            Openings.Add(Diagnostics.Geometry.Opening);
            MostAttempts = FMath::Max(MostAttempts, Diagnostics.Attempts);
            MostExaminedPlacements = FMath::Max(MostExaminedPlacements, Diagnostics.ExaminedPlacements);
        }
        TestTrue(TEXT("Multiple normalized full courses"), Courses.Num() > 1);
        TestTrue(TEXT("Multiple normalized opening courses"), Openings.Num() > 1);
        AddInfo(FString::Printf(TEXT("%s: 1000 seeds, %d normalized courses, %d openings, up to %d attempts and %d placements"),
            *Fixture.Request.Profile.ProfileId.ToString(), Courses.Num(), Openings.Num(), MostAttempts, MostExaminedPlacements));
    }
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimePlannerConstructionFailures,
    "GirlSavior.ExpeditionRuntimeGeneration.ConstructionFailures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimePlannerConstructionFailures::RunTest(const FString& Parameters)
{
    const auto Fixture = MakeReconnaissanceFixture();
    FGirlSaviorRuntimeExpeditionPlan ValidPlan;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!BuildFixture(*this, Fixture, ValidPlan, Diagnostics))
    {
        return false;
    }
    const auto Reject = [this, &Fixture, &ValidPlan](const TCHAR* Reason, auto Mutate, EFailure ExpectedFailure)
    {
        auto Invalid = Fixture;
        auto Plan = ValidPlan;
        FGirlSaviorRuntimeExpeditionDiagnostics Rejection;
        Mutate(Invalid);
        TestFalse(Reason, TryBuildRuntimeExpeditionPlan(Invalid.Request, Invalid.Content, Plan, Rejection));
        TestTrue(TEXT("A construction failure identifies the phase and supplies a reason"),
            Rejection.Failure != EFailure::None && !Rejection.Reason.IsEmpty());
        TestTrue(Reason, Rejection.Failure == ExpectedFailure);
        TestTrue(TEXT("A failed construction clears the previously published plan"),
            Plan.ProfileId.IsNone() && Plan.Layout.Rooms.IsEmpty() && Plan.RoomBindings.IsEmpty()
            && Plan.PrimaryPath.IsEmpty() && Plan.AlternatePath.IsEmpty() && Plan.Layout.Connections.IsEmpty()
            && Plan.Layout.WallCaps.IsEmpty());
        return Rejection;
    };

    Reject(TEXT("Incorrect selected path count"), [](auto& Invalid)
    {
        --Invalid.Request.Profile.PrimaryPathRoomCount;
    }, EFailure::Profile);
    Reject(TEXT("Attempt limit outside the supported range"), [](auto& Invalid)
    {
        Invalid.Request.MaximumAttempts = 9;
    }, EFailure::Profile);
    Reject(TEXT("Placement limit outside the supported range"), [](auto& Invalid)
    {
        Invalid.Request.MaximumPlacementsPerAttempt = 257;
    }, EFailure::Profile);
    const auto Exhausted = Reject(TEXT("Bounded placement exhaustion"), [](auto& Invalid)
    {
        Invalid.Request.MaximumAttempts = 2;
        Invalid.Request.MaximumPlacementsPerAttempt = 1;
    }, EFailure::PlacementLimit);
    TestEqual(TEXT("Exactly both allowed attempts are made"), Exhausted.Attempts, 2);
    TestEqual(TEXT("Each attempt examines exactly one placement"), Exhausted.ExaminedPlacements, 2);
    Reject(TEXT("The envelope cannot contain the entry footprint"), [](auto& Invalid)
    {
        Invalid.Content.MinimumGridCorner = FIntPoint(-11, -11);
        Invalid.Content.MaximumGridCorner = FIntPoint(11, 11);
    }, EFailure::Placement);
    Reject(TEXT("No opposite normal is available at the final gate"), [](auto& Invalid)
    {
        auto& Module = Invalid.Content.Modules.Last();
        Module.AllowedYawQuarterTurns = {0};
        Module.Openings[0] = MakeOpening(ESide::East, 24, Invalid.Content.ConnectionRules.FormatId);
        Module.AllowedActiveOpeningSets[0].OpeningIds[0] = Module.Openings[0].OpeningId;
    }, EFailure::Placement);
    Reject(TEXT("A declared opening cannot be closed with a wall cap"), [](auto& Invalid)
    {
        Invalid.Content.Modules[0].Openings.Last().AllowedInserts.Remove(EInsert::Wall);
    }, EFailure::Placement);
    Reject(TEXT("An unsupported yaw is rejected even alongside an allowed yaw"), [](auto& Invalid)
    {
        Invalid.Content.Modules[0].AllowedYawQuarterTurns.Add(4);
    }, EFailure::Dependency);
    Reject(TEXT("An entry marker points out of its room"), [](auto& Invalid)
    {
        auto& Opening = Invalid.Content.Modules[0].Openings[0];
        Opening.EntryTransformLocal.SetRotation(FQuat::Identity);
    }, EFailure::Dependency);
    Reject(TEXT("An allowed active seam must permit retreat in both directions"), [](auto& Invalid)
    {
        Invalid.Content.Modules[0].Openings[0].bAllowsEntry = false;
    }, EFailure::Placement);
    Reject(TEXT("Frozen content for a different objective"), [](auto& Invalid)
    {
        Invalid.Content.ObjectiveId = TEXT("WrongObjective");
    }, EFailure::Dependency);
    Reject(TEXT("A required start source may not disappear"), [](auto& Invalid)
    {
        Invalid.Request.Profile.Prefix[0].SourceId = NAME_None;
        Invalid.Content.Modules[0].SourceId = NAME_None;
    }, EFailure::Graph);
    Reject(TEXT("An unknown insert value corrupts a module descriptor"), [](auto& Invalid)
    {
        Invalid.Content.Modules[0].Openings[0].AllowedInserts.Add(static_cast<EInsert>(255));
    }, EFailure::Dependency);
    auto ConflictingTemplate = MakeLioraFixture();
    ConflictingTemplate.Content.Modules[2].ModuleClass = ConflictingTemplate.Content.Modules[1].ModuleClass;
    ConflictingTemplate.Content.Modules[2].Payload.TemplateId = ConflictingTemplate.Content.Modules[1].Payload.TemplateId;
    FGirlSaviorRuntimeExpeditionPlan RejectedPlan;
    TestFalse(TEXT("Content cannot give one room class both 12 m and 18 m footprints"),
        TryBuildRuntimeExpeditionPlan(ConflictingTemplate.Request, ConflictingTemplate.Content, RejectedPlan, Diagnostics));
    TestTrue(TEXT("Conflicting template dimensions are rejected before fitting"),
        Diagnostics.Failure == EFailure::Dependency && Diagnostics.Attempts == 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimePlannerCapacity,
    "GirlSavior.ExpeditionRuntimeGeneration.PhysicalCapacity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimePlannerCapacity::RunTest(const FString& Parameters)
{
    auto Fixture = MakeLioraFixture();
    auto& Profile = Fixture.Request.Profile;
    const FGirlSaviorRuntimeExpeditionSlotRule Connector{TEXT("CapacityConnector"), NAME_None};
    AddModule(Fixture, Connector, 12, {ESide::West, ESide::East});
    const int32 ExtraRoomCount = MaximumRuntimeExpeditionRooms - Profile.Size.CompatibleRoomCounts[0];
    for (int32 Index = 0; Index < ExtraRoomCount; ++Index)
    {
        Profile.Prefix.Insert(Connector, Profile.Prefix.Num() - 1);
    }
    Profile.Size.CompatibleRoomCounts = {MaximumRuntimeExpeditionRooms};
    Profile.PrimaryPathRoomCount += ExtraRoomCount;
    Profile.AlternatePathRoomCount += ExtraRoomCount;
    Fixture.Content.MaximumGridCorner.X = 800;

    FGirlSaviorRuntimeExpeditionPlan Plan;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!BuildFixture(*this, Fixture, Plan, Diagnostics))
    {
        return false;
    }
    TestEqual(TEXT("Fifty physical placements coexist in one admitted plan"), Plan.Layout.Rooms.Num(), 50);
    TestEqual(TEXT("Shared rooms appear in each full path"), Plan.PrimaryPath.Num(), 47);

    Plan.Layout.Rooms.AddDefaulted();
    ++Plan.SelectedPhysicalRoomCount;
    TestFalse(TEXT("Admission rejects a fifty-first physical room"), ValidateRuntimeExpeditionPlan(Plan, Fixture.Content, Diagnostics));
    TestTrue(TEXT("The capacity failure occurs at the topology boundary"), Diagnostics.Failure == EFailure::Graph);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimePlannerLongWitness,
    "GirlSavior.ExpeditionRuntimeGeneration.LongTopology.PhysicalWitness",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimePlannerLongWitness::RunTest(const FString& Parameters)
{
    auto Fixture = MakeFixture(EMode::HeroineRescue, TEXT("Rescue.Liora"), TEXT("Liora"), 50, 19, 23);
    auto& Profile = Fixture.Request.Profile;
    Profile.Size.bScalable = true;
    Fixture.Content.MaximumGridCorner = FIntPoint(280, 180);
    Fixture.Content.MinimumGridCorner = FIntPoint(-20, -120);
    const auto Straight = {ESide::West, ESide::East};
    AddSlot(Fixture, Profile.Prefix, TEXT("Start"), TEXT("Start"), 12, {ESide::East});
    for (int32 Index = 1; Index < 8; ++Index)
    {
        const FName Id(*FString::Printf(TEXT("Common%02d"), Index));
        if (Index == 7)
        {
            AddSlot(Fixture, Profile.Prefix, TEXT("SpurHost"), Id, 12, {ESide::West, ESide::East, ESide::South});
        }
        else if (Index == 4)
        {
            AddSlot(Fixture, Profile.Prefix, TEXT("EarlyExit"), EarlyHub, 18, Straight);
        }
        else
        {
            AddSlot(Fixture, Profile.Prefix, TEXT("Passage"), Id, 12, Straight);
        }
    }
    AddSlot(Fixture, Profile.Prefix, TEXT("Fork"), TEXT("Fork"), 12, {ESide::West, ESide::East, ESide::North});
    for (int32 Index = 1; Index <= 5; ++Index)
    {
        const FName Id(*FString::Printf(TEXT("Quiet%02d"), Index));
        if (Index == 3)
        {
            AddSlot(Fixture, Profile.QuietLeg, TEXT("SpurHost"), Id, 12, {ESide::West, ESide::East, ESide::South});
        }
        else
        {
            AddSlot(Fixture, Profile.QuietLeg, TEXT("Quiet"), Id, 12, Straight);
        }
    }
    AddSlot(Fixture, Profile.RiskLeg, TEXT("Passage"), TEXT("Risk01"), 12, {ESide::South, ESide::North});
    AddSlot(Fixture, Profile.RiskLeg, TEXT("Passage"), TEXT("Risk02"), 12, {ESide::South, ESide::East});
    for (int32 Index = 3; Index <= 7; ++Index)
    {
        const FName Id(*FString::Printf(TEXT("Risk%02d"), Index));
        if (Index == 4 || Index == 7)
        {
            AddSlot(Fixture, Profile.RiskLeg, TEXT("SpurHost"), Id, 12, {ESide::West, ESide::East, ESide::North});
        }
        else
        {
            AddSlot(Fixture, Profile.RiskLeg, TEXT("Risk"), Id, 12, Straight);
        }
    }
    AddSlot(Fixture, Profile.RiskLeg, TEXT("Passage"), TEXT("Risk08"), 12, {ESide::West, ESide::South});
    AddSlot(Fixture, Profile.RiskLeg, TEXT("Passage"), TEXT("Risk09"), 12, {ESide::North, ESide::South});
    AddSlot(Fixture, Profile.Suffix, TEXT("Merge"), TEXT("Merge"), 12, {ESide::West, ESide::North, ESide::East});
    AddSlot(Fixture, Profile.Suffix, TEXT("Campfire"), TEXT("LateHearth"), 18, Straight);
    AddSlot(Fixture, Profile.Suffix, TEXT("Quiet"), TEXT("Approach"), 12, Straight);
    AddSlot(Fixture, Profile.Suffix, TEXT("RescueArena"), TEXT("Rescue"), 24, Straight, TEXT("Liora"));
    AddSlot(Fixture, Profile.Suffix, TEXT("FinalExit"), FinalExit, 18, {ESide::West});
    Profile.Milestones.ObjectiveSourceId = TEXT("Rescue");
    Profile.Milestones.OrderedMilestoneSourceIds = {EarlyHub, TEXT("Rescue")};
    Fixture.Content.Milestones = Profile.Milestones;

    const FName Hosts[] = {TEXT("Common07"), TEXT("Quiet03"), TEXT("Risk04"), TEXT("Risk07")};
    const int32 Depths[] = {5, 6, 5, 6};
    for (int32 SpurIndex = 0; SpurIndex < UE_ARRAY_COUNT(Hosts); ++SpurIndex)
    {
        auto& Spur = Profile.Spurs.AddDefaulted_GetRef();
        Spur.HostSourceId = Hosts[SpurIndex];
        for (int32 Index = 1; Index <= Depths[SpurIndex]; ++Index)
        {
            const FName Id(*FString::Printf(TEXT("Side%02d_%02d"), SpurIndex + 1, Index));
            if (Index == Depths[SpurIndex])
            {
                AddSlot(Fixture, Spur.Rooms, TEXT("Terminal"), Id, 18,
                    {SpurIndex < 2 ? ESide::North : ESide::South});
            }
            else
            {
                AddSlot(Fixture, Spur.Rooms, TEXT("Passage"), Id, 12, {ESide::North, ESide::South});
            }
        }
    }

    FGirlSaviorRuntimeExpeditionPlan Plan;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!BuildFixture(*this, Fixture, Plan, Diagnostics))
    {
        return false;
    }
    TestEqual(TEXT("The reference fits fifty unique physical rooms"), Plan.Layout.Rooms.Num(), 50);
    TestEqual(TEXT("The complete quiet path has nineteen rooms"), Plan.PrimaryPath.Num(), 19);
    TestEqual(TEXT("The complete risk path has twenty-three rooms"), Plan.AlternatePath.Num(), 23);
    TestEqual(TEXT("The reference declares four returnable spurs"), Plan.Spurs.Num(), 4);
    TestEqual(TEXT("The one main cycle and four chains use fifty physical seams"), Plan.Layout.Connections.Num(), 50);
    for (int32 Index = 0; Index < Plan.Spurs.Num(); ++Index)
    {
        TestEqual(TEXT("The spur depth counts its terminal"), Plan.Spurs[Index].RoomIds.Num(), Depths[Index]);
    }
    Profile.Spurs[1].HostSourceId = TEXT("Common07");
    TestFalse(TEXT("Two scalable spurs cannot share an attachment"),
        TryBuildRuntimeExpeditionPlan(Fixture.Request, Fixture.Content, Plan, Diagnostics));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimePlannerAdmissionFailures,
    "GirlSavior.ExpeditionRuntimeGeneration.AdmissionFailures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimePlannerAdmissionFailures::RunTest(const FString& Parameters)
{
    const auto Fixture = MakeReconnaissanceFixture();
    FGirlSaviorRuntimeExpeditionPlan ValidPlan;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!BuildFixture(*this, Fixture, ValidPlan, Diagnostics))
    {
        return false;
    }
    const auto Reject = [this, &Fixture, &ValidPlan](const TCHAR* Reason, auto Mutate, EFailure ExpectedFailure)
    {
        auto Damaged = ValidPlan;
        Mutate(Damaged);
        FGirlSaviorRuntimeExpeditionDiagnostics Rejection;
        TestFalse(Reason, ValidateRuntimeExpeditionPlan(Damaged, Fixture.Content, Rejection));
        TestTrue(TEXT("Independent validation identifies the rejected layer"), Rejection.Failure == ExpectedFailure
            && !Rejection.Reason.IsEmpty());
    };
    Reject(TEXT("A different objective cannot be opened with a valid plan"), [](auto& Plan)
    {
        Plan.Layout.Request.ObjectiveId = TEXT("WrongObjective");
    }, EFailure::Progression);
    Reject(TEXT("Reconnaissance cannot exchange its two named landmarks"), [](auto& Plan)
    {
        const int32 FirstIndex = Plan.RoomBindings.IndexOfByPredicate([](const auto& Binding) { return Binding.SourceId == FirstLandmark; });
        const int32 SecondIndex = Plan.RoomBindings.IndexOfByPredicate([](const auto& Binding) { return Binding.SourceId == SecondLandmark; });
        Swap(Plan.RoomBindings[FirstIndex].SourceId, Plan.RoomBindings[SecondIndex].SourceId);
    }, EFailure::Progression);
    Reject(TEXT("Resolved combat payload cannot disagree with its selected variant"), [](auto& Plan)
    {
        ++Plan.Layout.Rooms[1].ClosedGateApproaches;
    }, EFailure::Placement);
    Reject(TEXT("A shifted module leaves its opening thresholds separated"), [](auto& Plan)
    {
        Plan.Layout.Rooms.Last().GridCenter.X += 1;
    }, EFailure::Placement);
    Reject(TEXT("A moved room cannot overlap the entry footprint"), [](auto& Plan)
    {
        Plan.Layout.Rooms.Last().GridCenter = Plan.Layout.Rooms[0].GridCenter;
    }, EFailure::Placement);
    Reject(TEXT("A missing declared wall cap leaves an unused opening exposed"), [](auto& Plan)
    {
        Plan.Layout.WallCaps.Reset();
    }, EFailure::Placement);
    Reject(TEXT("A connection cannot bind an unknown opening"), [](auto& Plan)
    {
        Plan.Layout.Connections[0].First.OpeningId = TEXT("UnknownOpening");
    }, EFailure::Placement);
    Reject(TEXT("A link cannot be dropped and strand a visit"), [](auto& Plan)
    {
        Plan.Layout.Connections.RemoveAt(1);
    }, EFailure::Graph);
    Reject(TEXT("An undeclared shortcut cannot bypass the itinerary"), [](auto& Plan)
    {
        auto Shortcut = Plan.Layout.Connections[0];
        Shortcut.ConnectionId = TEXT("Bypass");
        Shortcut.Second = Plan.Layout.Connections.Last().Second;
        Plan.Layout.Connections.Add(Shortcut);
    }, EFailure::Graph);
    Reject(TEXT("The same route cannot supply a different gate identity"), [](auto& Plan)
    {
        Plan.Layout.Connections.Last().ConnectionId = TEXT("WrongGate");
    }, EFailure::Progression);
    Reject(TEXT("Replacing the final gate with an arch exposes the final exit"), [](auto& Plan)
    {
        Plan.Layout.Connections.Last().InsertKind = EInsert::Arch;
        Plan.Layout.Connections.Last().GatePurpose = EGirlSaviorExpeditionGatePurpose::None;
    }, EFailure::Progression);
    auto OneWayContent = Fixture.Content;
    OneWayContent.Modules[0].Openings[0].bAllowsEntry = false;
    TestFalse(TEXT("Previously valid connections cannot be readmitted after becoming one-way"),
        ValidateRuntimeExpeditionPlan(ValidPlan, OneWayContent, Diagnostics));
    TestTrue(TEXT("A one-way passage is a placement failure"), Diagnostics.Failure == EFailure::Placement);

    FGirlSaviorRuntimeExpeditionPlan SplitPlan;
    const auto SplitFixture = MakeLioraFixture();
    if (!BuildFixture(*this, SplitFixture, SplitPlan, Diagnostics))
    {
        return false;
    }
    SplitPlan.AlternatePath.RemoveAt(2);
    TestFalse(TEXT("The risk itinerary cannot skip an enemy introduction"),
        ValidateRuntimeExpeditionPlan(SplitPlan, SplitFixture.Content, Diagnostics));
    TestTrue(TEXT("Skipping a shared visit is a graph failure"), Diagnostics.Failure == EFailure::Graph);
    return true;
}

#endif
