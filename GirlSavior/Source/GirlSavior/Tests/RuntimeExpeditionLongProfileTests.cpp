#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionGeometryFixture.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "Misc/AutomationTest.h"

namespace
{
void TestExampleGeometry(FAutomationTestBase& Test, int32 PhysicalRoomCount, int32 QuietPathRoomCount,
    int32 RiskPathRoomCount, TConstArrayView<int32> ExpectedDepths, int32 CampfireCount)
{
    using namespace GirlSavior::ExpeditionAssembly;
    FGirlSaviorRuntimeExpeditionPlan Plan;
    FString FailureReason;
    const auto Status = BuildRuntimeExpeditionLongGeometryWitness(41, Plan, FailureReason, PhysicalRoomCount);
    if (!Test.TestTrue(TEXT("Saved-module fit returned geometry-only status"),
        Status == ERuntimeExpeditionLongProfileStatus::GeometryFitPayloadsUnqualified))
    {
        Test.AddError(FailureReason);
        return;
    }

    Test.TestEqual(TEXT("One placement per physical room"), Plan.Layout.Rooms.Num(), PhysicalRoomCount);
    Test.TestEqual(TEXT("One seam per edge in the single-cycle graph"), Plan.Layout.Connections.Num(), PhysicalRoomCount);
    Test.TestEqual(TEXT("Complete quiet path"), Plan.PrimaryPath.Num(), QuietPathRoomCount);
    Test.TestEqual(TEXT("Complete risk path"), Plan.AlternatePath.Num(), RiskPathRoomCount);
    Test.TestEqual(TEXT("Independent room bindings"), Plan.RoomBindings.Num(), PhysicalRoomCount);
    Test.TestEqual(TEXT("Returnable spurs"), Plan.Spurs.Num(), ExpectedDepths.Num());
    for (int32 Index = 0; Index < FMath::Min(Plan.Spurs.Num(), ExpectedDepths.Num()); ++Index)
    {
        Test.TestEqual(TEXT("Spur depth includes the terminal"), Plan.Spurs[Index].RoomIds.Num(), ExpectedDepths[Index]);
    }
    TSet<FName> RoomSources;
    TSet<FIntPoint> Footprints;
    FName EarlyReturnRoom;
    FName FinalReturnRoom;
    for (const auto& Binding : Plan.RoomBindings)
    {
        RoomSources.Add(Binding.SourceId);
        const auto* Class = Binding.ModuleClass.TryLoadClass<AGirlSaviorExpeditionRoomModule>();
        const auto* Defaults = Class ? Cast<AGirlSaviorExpeditionRoomModule>(Class->GetDefaultObject()) : nullptr;
        if (Test.TestNotNull(TEXT("The fitted binding resolves a saved room class"), Defaults))
        {
            Footprints.Add(Defaults->FootprintInGridSteps);
            if (Binding.SourceId == Plan.Milestones.EarlyExitSourceId)
            {
                EarlyReturnRoom = Binding.RoomId;
                Test.TestEqual(TEXT("Early return uses the saved 12 m module"), Defaults->FootprintInGridSteps, FIntPoint(12, 12));
            }
            if (Binding.SourceId == Plan.Milestones.FinalExitSourceId)
            {
                FinalReturnRoom = Binding.RoomId;
                Test.TestEqual(TEXT("Final return uses the saved 12 m module"), Defaults->FootprintInGridSteps, FIntPoint(12, 12));
            }
        }
    }
    Test.TestEqual(TEXT("Unique source per room"), RoomSources.Num(), PhysicalRoomCount);
    Test.TestTrue(TEXT("Saved 12 m, 18 m and 24 m footprints are used"),
        Footprints.Contains(FIntPoint(12, 12)) && Footprints.Contains(FIntPoint(18, 18))
            && Footprints.Contains(FIntPoint(24, 24)));
    const auto CountSeams = [&Plan](FName RoomId)
    {
        return Plan.Layout.Connections.FilterByPredicate([RoomId](const auto& Link)
            { return Link.First.RoomInstanceId == RoomId || Link.Second.RoomInstanceId == RoomId; }).Num();
    };
    Test.TestEqual(TEXT("Early return has two active passages"), CountSeams(EarlyReturnRoom), 2);
    Test.TestEqual(TEXT("Final return is a terminal room"), CountSeams(FinalReturnRoom), 1);

    int32 SharedCampfireSlots = 0;
    for (const auto& Room : Plan.Layout.Rooms)
    {
        if (Room.RoleId == TEXT("Campfire") && Plan.PrimaryPath.Contains(Room.SlotId)
            && Plan.AlternatePath.Contains(Room.SlotId))
        {
            ++SharedCampfireSlots;
        }
    }
    Test.TestEqual(TEXT("Both paths share the campfire slots"), SharedCampfireSlots, CampfireCount);
    Test.TestEqual(TEXT("Exactly one gate is reserved for the objective"),
        Plan.Layout.Connections.FilterByPredicate([](const auto& Link)
            { return Link.GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective; }).Num(), 1);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorShortGeometrySavedModulesTest,
    "GirlSavior.ExpeditionRuntimeGeneration.LongTopology.SavedModuleGeometry18",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorShortGeometrySavedModulesTest::RunTest(const FString& Parameters)
{
    const int32 ExpectedDepths[] = {3};
    TestExampleGeometry(*this, 18, 13, 13, ExpectedDepths, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorLongGeometrySavedModulesTest,
    "GirlSavior.ExpeditionRuntimeGeneration.LongTopology.SavedModuleGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorLongGeometrySavedModulesTest::RunTest(const FString& Parameters)
{
    const int32 ExpectedDepths[] = {5, 6, 5, 6};
    TestExampleGeometry(*this, 50, 19, 23, ExpectedDepths, 2);
    return true;
}

#endif
