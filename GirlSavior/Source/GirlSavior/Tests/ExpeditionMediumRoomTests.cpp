#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorMediumRoomTest, "GirlSavior.Expeditions.MediumRooms.PlatesAndJunctions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorMediumRoomTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    using namespace GirlSavior::ExpeditionSelection;
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraMediumRooms.DA_ExpeditionAssembly_RescueLioraMediumRooms"));
    if (!TestNotNull(TEXT("Saved Liora metric catalog"), Catalog)) { return false; }
    TestEqual(TEXT("Independent catalog revision"), Catalog->Revision, 4);
    FGirlSaviorExpeditionAssemblyRequest Request;
    Request.MissionId = Catalog->MissionId;
    Request.ObjectiveId = Catalog->ObjectiveId;
    const auto* Legacy = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraSmallRooms.DA_ExpeditionAssembly_RescueLioraSmallRooms"));
    if (!TestNotNull(TEXT("Previous catalog still loads"), Legacy)) { return false; }
    TSet<FName> Shapes;
    for (const int32 Level : {1, 7})
    {
        FGirlSaviorExpeditionProgressInputs Progress;
        Progress.HeroLevel = Level;
        Request.Budget = ResolveExpeditionLaunchBudget(Catalog->Profile, Progress);
        bool bSawPlates = false;
        for (int32 Seed = 0; Seed < 256; ++Seed)
        {
            Request.Seed = Seed;
            FGirlSaviorResolvedExpeditionLayout Layout;
            FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
            if (!TryBuildExpeditionLayout(Request, *Catalog, Layout, Diagnostics)
                || !ValidateResolvedExpeditionLayout(Layout, *Catalog, Diagnostics))
            {
                AddError(FString::Printf(TEXT("Seed %d: %s"), Seed, *Diagnostics.Reason));
                return false;
            }
            if (!Shapes.Contains(Layout.ShapeId))
            {
                AddInfo(FString::Printf(TEXT("Level %d seed %d shape %s"), Level, Seed, *Layout.ShapeId.ToString()));
                Shapes.Add(Layout.ShapeId);
                if (Layout.PathLength == 18)
                {
                    auto OldLayout = Layout;
                    OldLayout.GridStepCm = 200.0;
                    OldLayout.CatalogRevision = Legacy->Revision;
                    for (auto& Row : OldLayout.Rooms) { Row.GridCenter /= 2; }
                    FGirlSaviorExpeditionRouteGeometry Original, Metric;
                    TestTrue(TEXT("Repeat protection survives the grid change"),
                        TryDescribeExpeditionRouteGeometry(OldLayout, *Legacy, Original)
                        && TryDescribeExpeditionRouteGeometry(Layout, *Catalog, Metric) && Original == Metric);
                }
            }
            TestTrue(TEXT("Metric route retains physical counts"), Layout.GridStepCm == 100.0
                && ((Layout.PathLength == 17 && Layout.Rooms.Num() == 20 + int32(Layout.bHasPocket))
                    || (Layout.PathLength == 18 && Layout.Rooms.Num() == 21 && !Layout.bHasPocket)));
            const int32 Junctions = Layout.Rooms.FilterByPredicate([](const auto& Room)
                { return Room.TemplateId == TEXT("Rescue.Room.MediumJunction"); }).Num();
            TestEqual(TEXT("Only the compact loop replaces both quiet junctions"), Junctions,
                Layout.ShapeId == TEXT("MediumRooms35.Path11.EastArc") ? 2 : 0);
            TestFalse(TEXT("Quiet junctions cannot schedule a local wave"), Layout.Rooms.ContainsByPredicate([](const auto& Room)
            {
                return Room.TemplateId == TEXT("Rescue.Room.MediumJunction")
                    && (!Room.WaveProfile.IsNull() || !Room.ActiveRescueWaveProfile.IsNull());
            }));
            if (!Layout.Puzzle.IsSet()) { continue; }
            const auto* Room = Layout.Rooms.FindByPredicate([&Layout](const auto& Row) { return Row.SlotId == Layout.Puzzle->RoomId; });
            if (!TestNotNull(TEXT("Puzzle room exists"), Room)) { return false; }
            if (Layout.Puzzle->Role == EGirlSaviorExpeditionPuzzleRole::Blocking)
            {
                TestTrue(TEXT("Long Liora retains the full merge"), Layout.PathLength == 18 && Room->TemplateId == TEXT("Rescue.Room.Junction"));
                continue;
            }
            TestTrue(TEXT("The optional pocket has no wave and retains its tier"), Layout.bHasPocket && Room->WaveProfile.IsNull()
                && Room->TemplateId == TEXT("Rescue.Room.MediumEnd") && Layout.Puzzle->Tier == (Level == 1 ? 1 : 3));
            if (bSawPlates) { continue; }
            bSawPlates = true;
            AddInfo(FString::Printf(TEXT("Plates tier %d seed %d"), Layout.Puzzle->Tier, Seed));
            auto* Broken = DuplicateObject(Catalog, GetTransientPackage());
            auto* Variant = Broken->Variants.FindByPredicate([Room](const auto& Row) { return Row.VariantId == Room->VariantId; });
            if (!TestNotNull(TEXT("Plate variant"), Variant)) { return false; }
            auto& Anchors = Variant->PuzzleAnchors;
            const auto Good = Anchors;
            Anchors.Plates[0].SetLocation(FVector(820, 0, 0));
            TestFalse(TEXT("Reject a clipped plate on replay"), ValidateResolvedExpeditionLayout(Layout, *Broken, Diagnostics));
            Anchors = Good;
            Anchors.PrimaryAction.SetLocation(FVector(600, 0, 90));
            TestFalse(TEXT("Reject a blocked landing"), ValidateResolvedExpeditionLayout(Layout, *Broken, Diagnostics));
            Anchors = Good;
            Anchors.Cache.SetLocation(FVector(430, -255, 0));
            TestFalse(TEXT("Reject a chest on the resonator"), ValidateResolvedExpeditionLayout(Layout, *Broken, Diagnostics));
        }
        TestTrue(TEXT("The selected progress admits a compact plate puzzle"), bSawPlates);
    }
    TestEqual(TEXT("All ordinary layouts remain reachable"), Shapes.Num(), 10);
    return true;
}

#endif
