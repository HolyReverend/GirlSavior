#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/Reverse.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDefinition.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Misc/AutomationTest.h"

using namespace GirlSavior::ExpeditionAssembly;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLayoutFitTest, "GirlSavior.ExpeditionRoomSelection.Layout.Fit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLayoutRejectTest, "GirlSavior.ExpeditionRoomSelection.Layout.Rejection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
using EProfile = EGirlSaviorExpeditionSelectionProfile;

FGirlSaviorExpeditionAssemblyShape MakeRescueShape(bool bLong)
{
    FGirlSaviorExpeditionAssemblyShape Shape;
    Shape.ShapeId = bLong ? TEXT("Long") : TEXT("Short");
    Shape.PathLength = bLong ? 12 : 11;
    const auto AddSlot = [&Shape](FName Id, FName Role, int32 X, int32 Y) -> FGirlSaviorExpeditionAssemblySlot&
    {
        auto& Slot = Shape.Slots.AddDefaulted_GetRef();
        Slot.SlotId = Id;
        Slot.RoleId = Role;
        Slot.GridCenter = FIntPoint(X, Y) * 12;
        return Slot;
    };
    AddSlot(TEXT("Start"), TEXT("Start"), -3, -2);
    AddSlot(TEXT("Pursuer"), TEXT("TeachPursuer"), -2, -2).TeachingThreatId = TEXT("Pursuer");
    AddSlot(TEXT("Shooter"), TEXT("TeachShooter"), -1, -2).TeachingThreatId = TEXT("Shooter");
    AddSlot(TEXT("Charger"), TEXT("TeachCharger"), -1, -1).TeachingThreatId = TEXT("Charger");
    AddSlot(TEXT("Early"), TEXT("EarlyExit"), -2, -1);
    AddSlot(TEXT("Fork"), TEXT("Fork"), -2, 0);
    AddSlot(TEXT("QuietA"), TEXT("RepeatShooter"), -2, 1);
    AddSlot(TEXT("QuietB"), TEXT("RepeatCharger"), -1, 1);
    AddSlot(TEXT("RiskA"), TEXT("RepeatShooter"), -1, 0).bRiskBranch = true;
    AddSlot(TEXT("RiskB"), TEXT("RepeatCharger"), 0, 0).bRiskBranch = true;
    AddSlot(TEXT("Merge"), bLong ? TEXT("Variable") : TEXT("QuietApproach"), 0, 1);
    if (bLong)
    {
        AddSlot(TEXT("Approach"), TEXT("QuietApproach"), 1, 1);
    }
    AddSlot(TEXT("Arena"), TEXT("RescueArena"), bLong ? 2 : 1, 1).ObjectiveId = TEXT("Liora");
    AddSlot(TEXT("Final"), TEXT("FinalExit"), bLong ? 3 : 2, 1);
    AddSlot(TEXT("Pocket"), TEXT("Pocket"), -2, 2);
    Shape.PocketSlotId = TEXT("Pocket");
    Shape.PrimaryPath = { TEXT("Start"), TEXT("Pursuer"), TEXT("Shooter"), TEXT("Charger"), TEXT("Early"), TEXT("Fork") };
    Shape.AlternatePath = Shape.PrimaryPath;
    Shape.PrimaryPath.Append({ TEXT("QuietA"), TEXT("QuietB") });
    Shape.AlternatePath.Append({ TEXT("RiskA"), TEXT("RiskB") });
    TArray<FName> Tail = { TEXT("Merge") };
    if (bLong)
    {
        Tail.Add(TEXT("Approach"));
    }
    Tail.Append({ TEXT("Arena"), TEXT("Final") });
    Shape.PrimaryPath.Append(Tail);
    Shape.AlternatePath.Append(Tail);
    const auto AddLink = [&Shape](FName From, FName To)
    {
        const FName Id(*FString::Printf(TEXT("%s.%s"), *From.ToString(), *To.ToString()));
        if (!Shape.Links.ContainsByPredicate([Id](const auto& Edge) { return Edge.ConnectionId == Id; }))
        {
            Shape.Links.Add({ Id, From, To, To == TEXT("Final") ? EGirlSaviorRoomInsert::Gate : EGirlSaviorRoomInsert::Arch });
        }
    };
    for (const auto* Path : { &Shape.PrimaryPath, &Shape.AlternatePath })
    {
        for (int32 Index = 1; Index < Path->Num(); ++Index)
        {
            AddLink((*Path)[Index - 1], (*Path)[Index]);
        }
    }
    AddLink(TEXT("QuietA"), TEXT("Pocket"));
    return Shape;
}

UGirlSaviorExpeditionAssemblyCatalog* MakeCatalog()
{
    auto* Catalog = NewObject<UGirlSaviorExpeditionAssemblyCatalog>();
    Catalog->MissionId = TEXT("Rescue.Liora");
    Catalog->ObjectiveId = TEXT("Liora");
    Catalog->RegionId = TEXT("Abyss");
    Catalog->Profile = EProfile::Rescue;
    Catalog->Standard = NewObject<UGirlSaviorRoomConnectionStandard>(Catalog);
    Catalog->Shapes = { MakeRescueShape(false), MakeRescueShape(true) };
    FGirlSaviorExpeditionAssemblyTemplate Template;
    Template.TemplateId = TEXT("Fixture.Square");
    Template.RegionId = Catalog->RegionId;
    Template.FootprintInGridSteps = FIntPoint(12, 12);
    Template.AllowedYawQuarterTurns = { 0, 1, 2, 3 };
    const FName OpeningIds[] = { TEXT("E"), TEXT("N"), TEXT("W"), TEXT("S") };
    for (int32 Index = 0; Index < 4; ++Index)
    {
        auto& Opening = Template.Openings.AddDefaulted_GetRef();
        Opening.OpeningId = OpeningIds[Index];
        Opening.FormatId = Catalog->Standard->FormatId;
        Opening.Side = static_cast<EGirlSaviorRoomSide>(Index);
        Opening.AllowedInserts = { EGirlSaviorRoomInsert::Arch, EGirlSaviorRoomInsert::Gate, EGirlSaviorRoomInsert::Wall };
        const FVector Inward = FRotator(0.0, 90.0 * (Index + 2), 0.0).Vector();
        Opening.EntryTransformLocal = FTransform(FRotator(0.0, 90.0 * (Index + 2), 0.0),
            -800.0 * Inward + FVector(0.0, 0.0, 88.0));
    }
    for (uint32 Mask = 1; Mask < 16; ++Mask)
    {
        auto& Set = Template.AllowedActiveOpeningSets.AddDefaulted_GetRef();
        for (int32 Index = 0; Index < 4; ++Index)
        {
            if (Mask & (1u << Index))
            {
                Set.OpeningIds.Add(OpeningIds[Index]);
            }
        }
    }
    Catalog->Templates.Add(Template);
    Template.TemplateId = TEXT("Fixture.SquareAlt");
    Catalog->Templates.Add(Template);
    auto& Variant = Catalog->Variants.AddDefaulted_GetRef();
    Variant.VariantId = TEXT("Fixture.Quiet");
    Variant.FamilyId = Variant.VariantId;
    Variant.TemplateIds = { TEXT("Fixture.Square"), TEXT("Fixture.SquareAlt") };
    Variant.AllowedSlotRoles = { TEXT("Start"), TEXT("EarlyExit"), TEXT("Fork"), TEXT("Variable"), TEXT("FinalExit"), TEXT("Pocket") };
    const TArray<FName> TemplateIds = Variant.TemplateIds;
    using EEnemy = EGirlSaviorEnemyRole;
    using EWaveMode = EGirlSaviorExpeditionWaveMode;
    const auto AddWaveVariant = [&](FName RoleId, EWaveMode Mode, EEnemy Enemy, bool bIntroduction) -> FGirlSaviorExpeditionAssemblyVariant&
    {
        auto* Profile = NewObject<UGirlSaviorWaveProfile>(Catalog);
        Profile->bHasIntroduction = bIntroduction;
        Profile->IntroductionRole = Enemy;
        Profile->Recipes = { { { EEnemy::Pursuer, Enemy } } };
        auto& WaveVariant = Catalog->Variants.AddDefaulted_GetRef();
        WaveVariant.VariantId = RoleId;
        WaveVariant.FamilyId = RoleId;
        WaveVariant.Type = Mode == EWaveMode::Quiet || RoleId == TEXT("RescueArena")
            ? EGirlSaviorExpeditionRoomContentType::Quiet : EGirlSaviorExpeditionRoomContentType::Ordinary;
        WaveVariant.TemplateIds = TemplateIds;
        WaveVariant.AllowedSlotRoles = { RoleId };
        WaveVariant.WaveProfile = Profile;
        WaveVariant.WaveMode = Mode;
        WaveVariant.UsableApproaches = 2;
        return WaveVariant;
    };
    AddWaveVariant(TEXT("TeachPursuer"), EWaveMode::Authored, EEnemy::Pursuer, true);
    AddWaveVariant(TEXT("TeachShooter"), EWaveMode::Authored, EEnemy::Shooter, true);
    AddWaveVariant(TEXT("TeachCharger"), EWaveMode::Authored, EEnemy::Charger, true);
    AddWaveVariant(TEXT("RepeatShooter"), EWaveMode::Ordinary, EEnemy::Shooter, false);
    AddWaveVariant(TEXT("RepeatCharger"), EWaveMode::Ordinary, EEnemy::Charger, false);
    AddWaveVariant(TEXT("QuietApproach"), EWaveMode::Quiet, EEnemy::Pursuer, false);
    auto& Rescue = AddWaveVariant(TEXT("RescueArena"), EWaveMode::Authored, EEnemy::Pursuer, false);
    Rescue.ClosedGateApproaches = 2;
    Rescue.ActiveRescueWaveProfile = Rescue.WaveProfile;
    return Catalog;
}

FGirlSaviorExpeditionAssemblyRequest FreshRequest(const UGirlSaviorExpeditionAssemblyCatalog& Catalog)
{
    FGirlSaviorExpeditionAssemblyRequest Request;
    Request.MissionId = Catalog.MissionId;
    Request.ObjectiveId = Catalog.ObjectiveId;
    Request.Budget = GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Catalog.Profile, {});
    return Request;
}

FGirlSaviorExpeditionAssemblyVariant MakePuzzleVariant(UGirlSaviorExpeditionAssemblyCatalog& Catalog,
    EGirlSaviorExpeditionPuzzleRole Role, int32 Tier)
{
    FGirlSaviorExpeditionAssemblyVariant Variant;
    Variant.Type = EGirlSaviorExpeditionRoomContentType::Puzzle;
    Variant.Tier = Tier;
    Variant.PuzzleRole = Role;
    Variant.TemplateIds = Catalog.Variants[0].TemplateIds;
    Variant.PuzzleAnchors.PrimaryAction = FTransform(FVector(250, -400, 90));
    Variant.PuzzleAnchors.SecondaryAction = FTransform(FVector(200, 300, 90));
    Variant.PuzzleAnchors.Cache = FTransform(FVector(-625, 370, 0));
    if (Role == EGirlSaviorExpeditionPuzzleRole::Blocking)
    {
        Variant.VariantId = TEXT("Door.I");
        Variant.FamilyId = TEXT("Door");
        Variant.PuzzleId = TEXT("BlockingPuzzle");
        Variant.PuzzleCacheId = TEXT("BlockingPuzzle.Cache");
        Variant.AllowedSlotRoles = { TEXT("Variable") };
        Variant.PuzzleDefinition = NewObject<UGirlSaviorExpeditionPuzzleDefinition>(&Catalog);
    }
    else
    {
        auto* Definition = NewObject<UGirlSaviorMusicalPlatesDefinition>(&Catalog);
        if (Tier == 3)
        {
            using ESymbol = EGirlSaviorMusicalPlateSymbol;
            Definition->Tier = 3;
            Definition->FirstPhraseLength = 3;
            Definition->Sequence = { ESymbol::Square, ESymbol::Star, ESymbol::Triangle, ESymbol::Square, ESymbol::Star,
                ESymbol::Circle };
        }
        Variant.VariantId = Tier == 1 ? TEXT("Plates.I") : TEXT("Plates.III");
        Variant.FamilyId = TEXT("Plates");
        Variant.PuzzleId = TEXT("SidePuzzle");
        Variant.PuzzleCacheId = TEXT("SidePuzzle.Cache");
        Variant.AllowedSlotRoles = { TEXT("Pocket") };
        Variant.PuzzleDefinition = Definition;
        Variant.PuzzleAnchors.Display = FTransform(FVector(100, -500, 0));
        Variant.PuzzleAnchors.Plates = { FTransform(FVector(-225, -125, 0)), FTransform(FVector(225, -125, 0)),
            FTransform(FVector(-225, 225, 0)), FTransform(FVector(225, 225, 0)) };
    }
    return Variant;
}
}

bool FGirlSaviorExpeditionLayoutFitTest::RunTest(const FString& Parameters)
{
    auto* Catalog = MakeCatalog();
    auto Request = FreshRequest(*Catalog);
    FGirlSaviorResolvedExpeditionLayout Layout;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    TSet<int32> Lengths;
    TSet<int32> PlacementCounts;
    bool bSawPocket = false;
    bool bSawDifferentLayouts = false;
    TArray<FGirlSaviorResolvedExpeditionRoom> FirstRooms;
    for (int32 Seed = 0; Seed < 64; ++Seed)
    {
        Request.Seed = Seed;
        if (!TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics))
        {
            AddError(FString::Printf(TEXT("Seed %d should build a legal layout: %s"), Seed, *Diagnostics.Reason));
            return false;
        }
        TestTrue(TEXT("Independent validation accepts the recorded layout"), ValidateResolvedExpeditionLayout(Layout, *Catalog, Diagnostics));
        TestEqual(TEXT("Two branch rooms count separately and the optional pocket adds one"),
            Layout.Rooms.Num(), Layout.PathLength + 2 + int32(Layout.bHasPocket));
        Lengths.Add(Layout.PathLength);
        PlacementCounts.Add(Layout.Rooms.Num());
        bSawPocket |= Layout.bHasPocket;
        if (Seed == 0)
        {
            FirstRooms = Layout.Rooms;
        }
        bSawDifferentLayouts |= FirstRooms != Layout.Rooms;
    }
    TestTrue(TEXT("Both path lengths occur"), Lengths.Contains(11) && Lengths.Contains(12));
    TestTrue(TEXT("Pocket and alternate selections occur"), bSawPocket && bSawDifferentLayouts);
    TestTrue(TEXT("Short and long placements are represented"), PlacementCounts.Contains(13) && PlacementCounts.Contains(14));

    Request.Seed = 3;
    if (!TestTrue(TEXT("Original pinned request"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics)))
    {
        return false;
    }
    Swap(Catalog->Templates[0], Catalog->Templates[1]);
    Swap(Catalog->Shapes[0], Catalog->Shapes[1]);
    Algo::Reverse(Catalog->Shapes[0].Slots);
    Algo::Reverse(Catalog->Shapes[0].Links);
    Algo::Reverse(Catalog->Shapes[1].Slots);
    Algo::Reverse(Catalog->Shapes[1].Links);
    FGirlSaviorResolvedExpeditionLayout Reordered;
    TestTrue(TEXT("Reordered catalog remains satisfiable"), TryBuildExpeditionLayout(Request, *Catalog, Reordered, Diagnostics));
    TestTrue(TEXT("Pinned seed produces canonical placements and links"),
        Layout.Rooms == Reordered.Rooms && Layout.Connections == Reordered.Connections && Layout.WallCaps == Reordered.WallCaps);
    return true;
}

bool FGirlSaviorExpeditionLayoutRejectTest::RunTest(const FString& Parameters)
{
    auto* Catalog = MakeCatalog();
    auto Request = FreshRequest(*Catalog);
    FGirlSaviorResolvedExpeditionLayout Layout;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    if (!TestTrue(TEXT("Control record admitted"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics)))
    {
        return false;
    }

    auto Bad = Layout;
    Bad.Connections[0].First.OpeningId = TEXT("Missing");
    TestFalse(TEXT("Reject a forged opening"), ValidateResolvedExpeditionLayout(Bad, *Catalog, Diagnostics));
    Bad = Layout;
    Bad.Rooms[0].GridCenter = Bad.Rooms[1].GridCenter;
    TestFalse(TEXT("Reject overlapping/off-slot placement"), ValidateResolvedExpeditionLayout(Bad, *Catalog, Diagnostics));
    Bad = Layout;
    Bad.Rooms[0].YawQuarterTurns = (Bad.Rooms[0].YawQuarterTurns + 1) % 4;
    TestFalse(TEXT("Reject a rotated join whose opening record no longer matches"), ValidateResolvedExpeditionLayout(Bad, *Catalog, Diagnostics));
    Bad = Layout;
    const auto ReusedLink = Bad.Connections[0];
    Bad.Connections.Add(ReusedLink);
    TestFalse(TEXT("Reject reused opening endpoints"), ValidateResolvedExpeditionLayout(Bad, *Catalog, Diagnostics));
    Bad = Layout;
    Bad.WallCaps.Pop();
    TestFalse(TEXT("Reject missing wall cap"), ValidateResolvedExpeditionLayout(Bad, *Catalog, Diagnostics));

    for (auto& Shape : Catalog->Shapes)
    {
        Shape.Slots.FindByPredicate([](const auto& Slot) { return Slot.RoleId == TEXT("Pocket"); })->RequiredVariantId = TEXT("Missing");
    }
    bool bPocketWasDropped = false;
    for (int32 Seed = 0; Seed < 64 && !bPocketWasDropped; ++Seed)
    {
        Request.Seed = Seed;
        const bool bBuilt = TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics);
        bPocketWasDropped = bBuilt && Layout.bPocketRequested && !Layout.bHasPocket;
    }
    TestTrue(TEXT("A failing optional pocket leaves the same permitted path without pocket"), bPocketWasDropped);

    auto* Lesson = Catalog->Variants.FindByPredicate([](const auto& Variant) { return Variant.VariantId == TEXT("TeachShooter"); });
    const auto LessonProfile = Lesson->WaveProfile;
    Lesson->WaveProfile.Reset();
    TestFalse(TEXT("Reject a teaching room with no actual wave profile"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics));
    Lesson->WaveProfile = LessonProfile;
    LessonProfile.Get()->IntroductionRole = EGirlSaviorEnemyRole::Charger;
    TestFalse(TEXT("Reject a profile that teaches the wrong enemy"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics));
    LessonProfile.Get()->IntroductionRole = EGirlSaviorEnemyRole::Shooter;
    auto& LessonRecipe = LessonProfile.Get()->Recipes[0].Roles;
    LessonRecipe.Add(EGirlSaviorEnemyRole::Charger);
    TestFalse(TEXT("Reject a follow-up recipe that skips the Charger introduction"),
        TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics));
    LessonRecipe.Pop();
    auto* Arena = Catalog->Variants.FindByPredicate([](const auto& Variant) { return Variant.VariantId == TEXT("RescueArena"); });
    Arena->ClosedGateApproaches = 0;
    TestFalse(TEXT("Reject an arena with no usable approach when the gate is closed"),
        TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics));
    Arena->ClosedGateApproaches = 2;

    for (auto& Template : Catalog->Templates)
    {
        for (auto& Opening : Template.Openings)
        {
            Opening.bAllowsExit = false;
        }
    }
    TestFalse(TEXT("One-way retreat and impossible layout are rejected"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics));
    TestTrue(TEXT("Search remains in its attempt/placement bounds"),
        Diagnostics.Attempts <= 8 && Diagnostics.ExaminedPlacements <= 8 * 256);
    TestTrue(TEXT("No partial placements escape an exhausted search"), Layout.Rooms.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionBacktrackingTest, "GirlSavior.ExpeditionRoomSelection.Layout.Backtracking",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionBacktrackingTest::RunTest(const FString& Parameters)
{
    auto* Catalog = MakeCatalog();
    auto Request = FreshRequest(*Catalog);
    auto* Arena = Catalog->Variants.FindByPredicate([](const auto& Entry) { return Entry.VariantId == TEXT("RescueArena"); });
    Arena->bLimitsIncomingPursuit = true;
    Arena->AllowedIncomingPursuitIds = { TEXT("Pursuer") };
    const auto RestrictedArena = *Arena;
    auto* Approach = Catalog->Variants.FindByPredicate([](const auto& Entry) { return Entry.VariantId == TEXT("QuietApproach"); });
    Approach->TemplateIds.SetNum(1);
    Approach->AllowedYawQuarterTurns = { 0 };
    auto Unsafe = *Approach;
    Unsafe.VariantId = TEXT("UnsafeApproach");
    Unsafe.PursuingThreatIds = { TEXT("Charger") };
    Catalog->Variants.Add(Unsafe);

    FGirlSaviorResolvedExpeditionLayout Layout;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    bool bSawBacktrack = false;
    for (int32 Seed = 0; Seed < 64 && !bSawBacktrack; ++Seed)
    {
        Request.Seed = Seed;
        if (!TestTrue(TEXT("Search can try the safe sibling"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics)))
        {
            return false;
        }
        bSawBacktrack = Diagnostics.Backtracks > 0;
        TestFalse(TEXT("Unsafe pursuit candidate never reaches admission"), Layout.Rooms.ContainsByPredicate([](const auto& Room)
        {
            return Room.VariantId == TEXT("UnsafeApproach");
        }));
    }
    TestTrue(TEXT("A seeded unsafe choice must be undone"), bSawBacktrack);
    Catalog->Variants.RemoveAll([](const auto& Variant) { return Variant.VariantId == TEXT("QuietApproach"); });
    for (int32 Index = 0; Index < 16; ++Index)
    {
        auto Misfit = Unsafe;
        Misfit.VariantId = FName(*FString::Printf(TEXT("UnsafeApproach.%d"), Index));
        Catalog->Variants.Add(MoveTemp(Misfit));
    }
    for (int32 Index = 0; Index < 32; ++Index)
    {
        auto ArenaOption = RestrictedArena;
        ArenaOption.VariantId = FName(*FString::Printf(TEXT("RestrictedArena.%d"), Index));
        Catalog->Variants.Add(MoveTemp(ArenaOption));
    }
    TestFalse(TEXT("Impossible pursuit layout is rejected"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics));
    TestEqual(TEXT("Impossible search uses its attempt budget"), Diagnostics.Attempts, 8);
    TestEqual(TEXT("Impossible pursuit exhausts the placement limit on each attempt"), Diagnostics.ExaminedPlacements, 8 * 256);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionReplayTierTest, "GirlSavior.ExpeditionRoomSelection.Layout.ReplayTier",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionReplayTierTest::RunTest(const FString& Parameters)
{
    auto* Catalog = MakeCatalog();
    Catalog->Shapes.RemoveAt(0);
    auto& Shape = Catalog->Shapes[0];
    Shape.Slots.FindByPredicate([](const auto& Slot) { return Slot.RoleId == TEXT("Variable"); })->bLateStage = true;
    Catalog->Variants[0].AllowedSlotRoles.Remove(FName(TEXT("Variable")));
    FGirlSaviorExpeditionAssemblyVariant Trap;
    Trap.VariantId = TEXT("Trap.I");
    Trap.FamilyId = TEXT("Trap");
    Trap.Type = EGirlSaviorExpeditionRoomContentType::Trap;
    Trap.TemplateIds = Catalog->Variants[0].TemplateIds;
    Trap.AllowedSlotRoles = { TEXT("Variable") };
    Trap.bHasSafeTrapBypass = true;
    Catalog->Variants.Add(Trap);
    Trap.VariantId = TEXT("Trap.II");
    Trap.Tier = 2;
    Catalog->Variants.Add(Trap);

    const auto Request = FreshRequest(*Catalog);
    FGirlSaviorResolvedExpeditionLayout Layout;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    if (!TestTrue(TEXT("A long route with an eligible tier II trap resolves"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics)))
    {
        return false;
    }
    auto* Selected = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == TEXT("Variable"); });
    if (!TestNotNull(TEXT("Variable slot"), Selected))
    {
        return false;
    }
    TestEqual(TEXT("Highest eligible tier"), Selected->VariantId, FName(TEXT("Trap.II")));
    Selected->VariantId = TEXT("Trap.I");
    TestFalse(TEXT("Reproduction cannot substitute a lower eligible tier while tier II still fits"),
        ValidateResolvedExpeditionLayout(Layout, *Catalog, Diagnostics));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionPuzzlePlacementTest, "GirlSavior.ExpeditionRoomSelection.Layout.PuzzlePlacement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionPuzzlePlacementTest::RunTest(const FString& Parameters)
{
    using ERole = EGirlSaviorExpeditionPuzzleRole;
    using EPurpose = EGirlSaviorExpeditionGatePurpose;
    auto* Catalog = MakeCatalog();
    Catalog->Shapes.RemoveAt(0);
    auto& Shape = Catalog->Shapes[0];
    auto* BlockingSlot = Shape.Slots.FindByPredicate([](const auto& Slot) { return Slot.RoleId == TEXT("Variable"); });
    BlockingSlot->bAllowsBlockingPuzzle = true;
    BlockingSlot->bRequiresBlockingPuzzle = true;
    BlockingSlot->PuzzleGateConnectionId = TEXT("Merge.Approach");
    Shape.Slots.FindByPredicate([](const auto& Slot) { return Slot.RoleId == TEXT("Pocket"); })->bAllowsSidePuzzle = true;

    auto Blocking = MakePuzzleVariant(*Catalog, ERole::Blocking, 1);
    Blocking.TemplateIds = { TEXT("Fixture.SquareAlt") };
    Blocking.AllowedYawQuarterTurns = { 1 };
    Catalog->Variants.Add(Blocking);
    const auto Side = MakePuzzleVariant(*Catalog, ERole::Side, 1);
    Catalog->Variants.Add(Side);

    auto Request = FreshRequest(*Catalog);
    FGirlSaviorResolvedExpeditionLayout Layout;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    bool bSawOrdinaryPocketWithReservedPuzzle = false;
    for (int32 Seed = 0; Seed < 32 && !bSawOrdinaryPocketWithReservedPuzzle; ++Seed)
    {
        Request.Seed = Seed;
        if (!TestTrue(TEXT("A required blocker fits before random pocket selection"),
                TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics) && Layout.Puzzle.IsSet()))
        {
            AddError(Diagnostics.Reason);
            return false;
        }
        TestTrue(TEXT("Admission records the exact blocker and no wave profile"),
            Layout.Puzzle->Role == ERole::Blocking && Layout.Puzzle->PuzzleId == Blocking.PuzzleId
            && Layout.Puzzle->GateConnectionId == BlockingSlot->PuzzleGateConnectionId
            && Layout.Puzzle->Definition == Blocking.PuzzleDefinition.ToSoftObjectPath()
            && Layout.Rooms.ContainsByPredicate([&Blocking](const auto& Room)
            {
                return Room.VariantId == Blocking.VariantId && Room.YawQuarterTurns == 1 && Room.WaveProfile.IsNull()
                    && Room.WaveSettings.TargetCount == 0;
            }));
        TestTrue(TEXT("The converted link alone holds the puzzle gate"),
            Layout.Connections.ContainsByPredicate([BlockingSlot](const auto& Link)
            {
                return Link.ConnectionId == BlockingSlot->PuzzleGateConnectionId
                    && Link.GatePurpose == EPurpose::Puzzle && Link.InsertKind == EGirlSaviorRoomInsert::Gate;
            })
            && Layout.Connections.FilterByPredicate([](const auto& Link) { return Link.GatePurpose == EPurpose::Objective; }).Num() == 1);
        bSawOrdinaryPocketWithReservedPuzzle = Layout.bHasPocket && Layout.Rooms.ContainsByPredicate([](const auto& Room)
        {
            return Room.RoleId == TEXT("Pocket") && Room.VariantId == TEXT("Fixture.Quiet");
        });
    }
    TestTrue(TEXT("The generated route keeps an ordinary pocket after reserving the only puzzle"),
        bSawOrdinaryPocketWithReservedPuzzle);

    auto Altered = Layout;
    Altered.Puzzle->PuzzleId = TEXT("OtherPuzzle");
    TestFalse(TEXT("Reject a swapped puzzle identity during record admission"),
        ValidateResolvedExpeditionLayout(Altered, *Catalog, Diagnostics));
    Altered = Layout;
    Altered.Connections.FindByPredicate([](const auto& Link) { return Link.GatePurpose == EPurpose::Puzzle; })
        ->GatePurpose = EPurpose::Objective;
    TestFalse(TEXT("Reject a record that relabels the puzzle gate as the objective gate"),
        ValidateResolvedExpeditionLayout(Altered, *Catalog, Diagnostics));

    auto* ApproachVariant = Catalog->Variants.FindByPredicate([](const auto& Variant) { return Variant.VariantId == TEXT("QuietApproach"); });
    ApproachVariant->TemplateIds = { TEXT("Fixture.Square") };
    for (auto& Opening : Catalog->Templates[0].Openings)
    {
        Opening.AllowedInserts.Remove(EGirlSaviorRoomInsert::Gate);
    }
    TestFalse(TEXT("A required blocker cannot use an opposing opening that supports only the arch"),
        TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics));
    BlockingSlot->bRequiresBlockingPuzzle = false;
    TestTrue(TEXT("An unmatched random blocker can substitute an ordinary approach"),
        TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics));
    TestTrue(TEXT("The unmatched blocker stays an arch"),
        Layout.Connections.ContainsByPredicate([BlockingSlot](const auto& Link)
        {
            return Link.ConnectionId == BlockingSlot->PuzzleGateConnectionId && Link.GatePurpose == EPurpose::None
                && Link.InsertKind == EGirlSaviorRoomInsert::Arch;
        }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionSidePuzzleTierTest, "GirlSavior.ExpeditionRoomSelection.Layout.SidePuzzleTier",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionSidePuzzleTierTest::RunTest(const FString& Parameters)
{
    using ERole = EGirlSaviorExpeditionPuzzleRole;
    using EPurpose = EGirlSaviorExpeditionGatePurpose;
    auto* Catalog = MakeCatalog();
    Catalog->Variants[0].AllowedSlotRoles.Remove(FName(TEXT("Pocket")));
    for (auto& Shape : Catalog->Shapes)
    {
        Shape.Slots.FindByPredicate([](const auto& Slot) { return Slot.RoleId == TEXT("Pocket"); })->bAllowsSidePuzzle = true;
    }
    Catalog->Variants.Add(MakePuzzleVariant(*Catalog, ERole::Side, 1));
    Catalog->Variants.Add(MakePuzzleVariant(*Catalog, ERole::Side, 3));
    for (const int32 HeroLevel : {1, 7})
    {
        FGirlSaviorExpeditionProgressInputs Progress;
        Progress.HeroLevel = HeroLevel;
        auto Request = FreshRequest(*Catalog);
        Request.Budget = GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Catalog->Profile, Progress);
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        bool bSawShortPocket = false;
        for (int32 Seed = 0; Seed < 128 && !bSawShortPocket; ++Seed)
        {
            Request.Seed = Seed;
            if (!TestTrue(TEXT("Optional side layout resolves"), TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics)))
            {
                AddError(Diagnostics.Reason);
                return false;
            }
            if (Layout.PathLength == 11 && Layout.bHasPocket)
            {
                bSawShortPocket = true;
                TestTrue(TEXT("Short pocket chooses the highest eligible authored layout and adds no gate"),
                    Layout.Puzzle.IsSet() && Layout.Puzzle->RoomId == TEXT("Pocket") && Layout.Puzzle->Role == ERole::Side
                    && Layout.Puzzle->Tier == (HeroLevel == 7 ? 3 : 1)
                    && Layout.Puzzle->GateConnectionId.IsNone()
                    && !Layout.Connections.ContainsByPredicate([](const auto& Link) { return Link.GatePurpose == EPurpose::Puzzle; }));
            }
        }
        TestTrue(TEXT("Seed samples contain a short side-puzzle pocket"), bSawShortPocket);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorStandardRescueBranchLayoutsTest, "GirlSavior.ExpeditionRoomSelection.Layout.StandardRescueBranchLayouts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorStandardRescueBranchLayoutsTest::RunTest(const FString& Parameters)
{
    const auto* SavedCatalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraPuzzles.DA_ExpeditionAssembly_RescueLioraPuzzles"));
    if (!TestNotNull(TEXT("Saved standard rescue catalog"), SavedCatalog)) { return false; }

    auto* Catalog = DuplicateObject(SavedCatalog, GetTransientPackage());
    // Keep the original route witnesses pinned after those shapes retire from new departures.
    Catalog->Shapes.RemoveAll([](const auto& Shape) { return Shape.ShapeId.ToString().StartsWith(TEXT("RouteVariety33.")); });
    for (auto& Shape : Catalog->Shapes)
    {
        Shape.bAllowNewDepartures = true;
    }
    auto* Reordered = DuplicateObject(Catalog, GetTransientPackage());
    Algo::Reverse(Reordered->Shapes);
    auto Request = FreshRequest(*Catalog);
    TMap<int32, TSet<FName>> ShapesByLength;
    TMap<int32, TSet<FIntPoint>> QuietBranchDirectionsByLength;
    for (int32 Seed = 0; Seed < 64; ++Seed)
    {
        Request.Seed = Seed;
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorResolvedExpeditionLayout ReorderedLayout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        if (!TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics))
        {
            AddError(FString::Printf(TEXT("Standard rescue seed %d: %s"), Seed, *Diagnostics.Reason));
            return false;
        }
        if (!TestTrue(TEXT("A seed resolves the same shape after assets are reordered"),
                TryBuildExpeditionLayout(Request, *Reordered, ReorderedLayout, Diagnostics) && ReorderedLayout.ShapeId == Layout.ShapeId))
        {
            return false;
        }
        const auto FindRoom = [&Layout](FName SlotId)
        {
            return Layout.Rooms.FindByPredicate([SlotId](const auto& Room) { return Room.SlotId == SlotId; });
        };
        const auto* Fork = FindRoom(TEXT("Rescue.Liora.Fork"));
        const auto* QuietShooter = FindRoom(TEXT("Rescue.Liora.QuietShooter"));
        const auto* RiskShooter = FindRoom(TEXT("Rescue.Liora.RiskShooter"));
        const auto* Merge = FindRoom(Layout.PathLength == 11 ? TEXT("Rescue.Liora.Approach") : TEXT("Rescue.Liora.SharedVariable"));
        if (!TestTrue(TEXT("Both complete branches and the merge are placed"), Fork && QuietShooter && RiskShooter && Merge))
        {
            return false;
        }
        const bool bEastQuiet = Layout.ShapeId.ToString().EndsWith(TEXT(".EastQuiet"));
        const FIntPoint East(12, 0);
        const FIntPoint North(0, 12);
        const FIntPoint QuietDirection = QuietShooter->GridCenter - Fork->GridCenter;
        TestEqual(TEXT("The authored quiet branch has the correct world direction"), QuietDirection, bEastQuiet ? East : North);
        TestEqual(TEXT("The authored risk branch has the opposite choice at the fork"),
            RiskShooter->GridCenter - Fork->GridCenter, bEastQuiet ? North : East);
        TestEqual(TEXT("The actual merge moves with the two branches"), Merge->GridCenter,
            bEastQuiet ? FIntPoint(-12, 24) : FIntPoint(0, 12));
        ShapesByLength.FindOrAdd(Layout.PathLength).Add(Layout.ShapeId);
        QuietBranchDirectionsByLength.FindOrAdd(Layout.PathLength).Add(QuietDirection);
    }
    for (const int32 Length : {11, 12})
    {
        TestEqual(FString::Printf(TEXT("Two authored shapes are selected for length %d"), Length),
            ShapesByLength.FindRef(Length).Num(), 2);
        TestEqual(FString::Printf(TEXT("The quiet branch has two actual directions from the fork for length %d"), Length),
            QuietBranchDirectionsByLength.FindRef(Length).Num(), 2);
    }
    struct FSidePuzzleWitness
    {
        int32 Seed;
        int32 HeroLevel;
        FName ShapeId;
        int32 PocketYawQuarterTurns;
        int32 PuzzleTier;
    };
    const FSidePuzzleWitness SidePuzzleWitnesses[] = {
        {0, 7, TEXT("Rescue.Liora.Path11"), 3, 3},
        {8, 1, TEXT("Rescue.Liora.Path11.EastQuiet"), 2, 1},
    };
    for (const auto& Witness : SidePuzzleWitnesses)
    {
        FGirlSaviorExpeditionProgressInputs Progress;
        Progress.HeroLevel = Witness.HeroLevel;
        Request.Budget = GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Catalog->Profile, Progress);
        Request.Seed = Witness.Seed;
        FGirlSaviorResolvedExpeditionLayout Layout;
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        if (!TestTrue(TEXT("Resolve the pinned side puzzle on the expected shape"),
                TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics) && Layout.ShapeId == Witness.ShapeId
                && Layout.Puzzle.IsSet()))
        {
            return false;
        }
        const auto* Pocket = Layout.Rooms.FindByPredicate([&Layout](const auto& Room) { return Room.SlotId == Layout.Puzzle->RoomId; });
        TestTrue(TEXT("Musical Plates retain their authored tier and fit the selected pocket orientation"),
            Layout.Puzzle->PuzzleId == TEXT("Rescue.Liora.MusicalPlates") && Layout.Puzzle->Tier == Witness.PuzzleTier
            && Pocket && Pocket->YawQuarterTurns == Witness.PocketYawQuarterTurns);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionSavedAssemblyTest, "GirlSavior.ExpeditionRoomSelection.Layout.SavedCatalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionSavedAssemblyTest::RunTest(const FString& Parameters)
{
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLiora.DA_ExpeditionAssembly_RescueLiora"));
    if (!TestNotNull(TEXT("Saved Liora assembly catalog"), Catalog))
    {
        return false;
    }
    const auto Errors = Catalog->GetAssemblyValidationErrors();
    for (const FString& Error : Errors)
    {
        AddError(Error);
    }
    if (!Errors.IsEmpty())
    {
        return false;
    }

    auto Request = FreshRequest(*Catalog);
    FGirlSaviorResolvedExpeditionLayout Layout;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    TSet<int32> Lengths;
    bool bSawPocket = false;
    bool bSawLongFreeWave = false;
    for (int32 Seed = 0; Seed < 64; ++Seed)
    {
        Request.Seed = Seed;
        if (!TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics)
            || !ValidateResolvedExpeditionLayout(Layout, *Catalog, Diagnostics))
        {
            AddError(FString::Printf(TEXT("Saved catalog seed %d: %s (%s)"), Seed, *Diagnostics.Reason,
                *Diagnostics.SlotId.ToString()));
            return false;
        }
        Lengths.Add(Layout.PathLength);
        bSawPocket |= Layout.bHasPocket;
        bSawLongFreeWave |= Layout.Rooms.ContainsByPredicate([](const auto& Room)
        {
            return Room.RoleId == TEXT("Variable") && Room.WaveSettings.TargetCount > 2;
        });
    }
    TestTrue(TEXT("Saved Liora catalog admits short and long generated paths"), Lengths.Contains(11) && Lengths.Contains(12));
    TestTrue(TEXT("Saved Liora catalog admits the optional pocket"), bSawPocket);
    TestTrue(TEXT("Long generated path can select waves in the free slot"), bSawLongFreeWave);
    return true;
}

#endif
