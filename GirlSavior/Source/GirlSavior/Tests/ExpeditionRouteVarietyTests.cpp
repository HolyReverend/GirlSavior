#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionRouteVarietyPreferenceTest,
    "GirlSavior.ExpeditionRouteVariety.Preference",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionRouteVarietyPreferenceTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraPuzzles.DA_ExpeditionAssembly_RescueLioraPuzzles"));
    if (!TestNotNull(TEXT("Ordinary Liora catalog"), Catalog))
    {
        return false;
    }

    FGirlSaviorExpeditionAssemblyRequest Request;
    Request.MissionId = Catalog->MissionId;
    Request.ObjectiveId = Catalog->ObjectiveId;
    Request.Seed = 2;
    Request.Budget = GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Catalog->Profile, {});
    FGirlSaviorResolvedExpeditionLayout Original;
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    if (!TestTrue(TEXT("First departure admits a generated route"),
        TryBuildExpeditionLayout(Request, *Catalog, Original, Diagnostics)))
    {
        AddInfo(Diagnostics.Reason);
        return false;
    }
    const FGirlSaviorExpeditionRouteGeometry OriginalGeometry = Diagnostics.Geometry;
    TestTrue(TEXT("The chosen route has canonical comparison evidence"), OriginalGeometry.IsValid());
    TestFalse(TEXT("No prior departure cannot be a limited repeat"), Diagnostics.bLimitedVariety);

    auto Equivalent = Original;
    for (auto& Room : Equivalent.Rooms)
    {
        Room.GridCenter = FIntPoint(-Room.GridCenter.Y, Room.GridCenter.X) + FIntPoint(50, -60);
        Room.YawQuarterTurns = (Room.YawQuarterTurns + 1) % 4;
        Room.bRiskBranch = !Room.bRiskBranch;
    }
    auto* FixtureCatalog = DuplicateObject<UGirlSaviorExpeditionAssemblyCatalog>(Catalog, GetTransientPackage());
    auto* OriginalShape = FixtureCatalog->Shapes.FindByPredicate([&Original](const auto& Entry)
    {
        return Entry.ShapeId == Original.ShapeId;
    });
    if (!TestNotNull(TEXT("Chosen shape is present"), OriginalShape))
    {
        return false;
    }
    Swap(OriginalShape->PrimaryPath, OriginalShape->AlternatePath);
    FGirlSaviorExpeditionRouteGeometry EquivalentGeometry;
    TestTrue(TEXT("Describe the same course after a rotation and lane swap"),
        TryDescribeExpeditionRouteGeometry(Equivalent, *FixtureCatalog, EquivalentGeometry));
    TestTrue(TEXT("Translation, rotation and lane labels do not change route identity"), EquivalentGeometry == OriginalGeometry);
    Swap(OriginalShape->PrimaryPath, OriginalShape->AlternatePath);
    for (auto& Shape : FixtureCatalog->Shapes)
    {
        Shape.bAllowNewDepartures = Shape.ShapeId == Original.ShapeId;
    }

    FGirlSaviorResolvedExpeditionLayout Next;
    const auto Accept = [](const FGirlSaviorResolvedExpeditionLayout&) { return true; };
    TestTrue(TEXT("One course can still depart successfully"),
        TryBuildExpeditionLayout(Request, *FixtureCatalog, Next, Diagnostics, &OriginalGeometry, Accept));
    TestTrue(TEXT("An admitted duplicate is reported as limited variety"),
        Diagnostics.bLimitedVariety && Diagnostics.Geometry.Course == OriginalGeometry.Course);
    TestTrue(TEXT("Original bounds still apply"), Diagnostics.Attempts <= 8 && Diagnostics.ExaminedPlacements <= 8 * 256);

    TestTrue(TEXT("Same seed can choose a different course"), TryBuildExpeditionLayout(Request, *Catalog, Next,
        Diagnostics, &OriginalGeometry, Accept));
    TestTrue(TEXT("The bounded search prefers a different course over a repeat"),
        Diagnostics.Geometry.Course != OriginalGeometry.Course && !Diagnostics.bLimitedVariety);
    const FName RejectedAlternative = Next.ShapeId;
    const auto RejectOtherCourses = [Original, RejectedAlternative](const FGirlSaviorResolvedExpeditionLayout& Candidate)
    {
        return Candidate.ShapeId == Original.ShapeId && Candidate.ShapeId != RejectedAlternative;
    };
    TestTrue(TEXT("When other courses fail preflight the admitted repeat remains available"),
        TryBuildExpeditionLayout(Request, *Catalog, Next, Diagnostics, &OriginalGeometry, RejectOtherCourses));
    TestTrue(TEXT("A rejected candidate cannot displace the admitted repeat"),
        Next.ShapeId == Original.ShapeId && Diagnostics.bLimitedVariety);

    // EastArc and WestMerge have the same opening, and SouthDetour turns by room three.
    // With only SouthDetour and WestMerge eligible, select WestMerge first in the seed's shape order.
    FRandomStream ShapeRandom = GirlSavior::ExpeditionSelection::MakeExpeditionSelectionStream(
        Request.Seed, EGirlSaviorExpeditionRandomPurpose::Shape);
    for (int32 SeedOffset = 0; SeedOffset < 32 && ShapeRandom.RandHelper(2) != 1; ++SeedOffset)
    {
        ++Request.Seed;
        ShapeRandom = GirlSavior::ExpeditionSelection::MakeExpeditionSelectionStream(
            Request.Seed, EGirlSaviorExpeditionRandomPurpose::Shape);
    }
    const int32 PathLength = ResolveRequestedExpeditionPathLength(*Catalog, Request);
    const FString ShapePrefix = FString::Printf(TEXT("RouteVariety33.Liora.Path%d."), PathLength);
    const FName PreviousShapeId(*(ShapePrefix + TEXT("EastArc")));
    const FName LaterShapeId(*(ShapePrefix + TEXT("WestMerge")));
    const FName EarlyShapeId(*(ShapePrefix + TEXT("SouthDetour")));
    const auto SetEligibleShapes = [FixtureCatalog](FName First, FName Second = NAME_None)
    {
        for (auto& Shape : FixtureCatalog->Shapes)
        {
            Shape.bAllowNewDepartures = Shape.ShapeId == First || Shape.ShapeId == Second;
        }
    };
    SetEligibleShapes(PreviousShapeId);
    if (!TestTrue(TEXT("EastArc supplies the previous departure"),
        TryBuildExpeditionLayout(Request, *FixtureCatalog, Next, Diagnostics)))
    {
        AddInfo(Diagnostics.Reason);
        return false;
    }
    const auto EastArcGeometry = Diagnostics.Geometry;
    SetEligibleShapes(EarlyShapeId, LaterShapeId);
    TArray<FName> AdmittedShapes;
    const auto TrackAdmissions = [&AdmittedShapes](const FGirlSaviorResolvedExpeditionLayout& Candidate)
    {
        AdmittedShapes.Add(Candidate.ShapeId);
        return true;
    };
    TestTrue(TEXT("The search can find early variation after admitting a later-only change"),
        TryBuildExpeditionLayout(Request, *FixtureCatalog, Next, Diagnostics, &EastArcGeometry, TrackAdmissions));
    TestTrue(TEXT("The earlier admission was WestMerge and the selected course is SouthDetour"),
        AdmittedShapes == TArray<FName>{LaterShapeId, EarlyShapeId} && Next.ShapeId == EarlyShapeId
        && Diagnostics.Geometry.Opening != EastArcGeometry.Opening);

    bool bExaminedEarlyChange = false;
    const auto RejectEarlyChange = [&bExaminedEarlyChange, EarlyShapeId](const FGirlSaviorResolvedExpeditionLayout& Candidate)
    {
        bExaminedEarlyChange |= Candidate.ShapeId == EarlyShapeId;
        return Candidate.ShapeId != EarlyShapeId;
    };
    TestTrue(TEXT("The later-only change remains eligible when early changes fail preflight"),
        TryBuildExpeditionLayout(Request, *FixtureCatalog, Next, Diagnostics, &EastArcGeometry, RejectEarlyChange));
    TestTrue(TEXT("WestMerge changes the course after the opening and does not count as a repeat"),
        bExaminedEarlyChange && Next.ShapeId == LaterShapeId && Diagnostics.Geometry.Course != EastArcGeometry.Course
        && Diagnostics.Geometry.Opening == EastArcGeometry.Opening && !Diagnostics.bLimitedVariety);
    return true;
}

#endif
