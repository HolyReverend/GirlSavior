#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyGraph.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace
{
const TCHAR SmallRoomCatalogPath[] =
    TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraSmallRooms.DA_ExpeditionAssembly_RescueLioraSmallRooms");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSmallRoomCatalogTest, "GirlSavior.Expeditions.SmallRooms.SavedCatalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSmallRoomCatalogTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr, SmallRoomCatalogPath);
    if (!TestNotNull(TEXT("Saved Liora small room catalog"), Catalog))
    {
        return false;
    }

    for (const FString& Error : Catalog->GetAssemblyValidationErrors())
    {
        AddError(Error);
    }

    int32 ShortFormCount = 0;
    int32 LongFormCount = 0;
    int32 ShortPocketFormCount = 0;
    for (const auto& Shape : Catalog->Shapes)
    {
        if (!Shape.bAllowNewDepartures)
        {
            continue;
        }
        const FString Case = Shape.ShapeId.ToString();
        const bool bShort = Shape.PathLength == 11;
        TestTrue(Case + TEXT(" has a supported core length"), bShort || Shape.PathLength == 12);
        const int32 PhysicalPathLength = bShort ? 17 : 18;
        const int32 WithoutPocketRoomCount = bShort ? 20 : 21;
        TestEqual(Case + TEXT(" primary physical length"), Shape.GetPhysicalPathLength(), PhysicalPathLength);
        TestEqual(Case + TEXT(" alternate physical length"), Shape.AlternatePath.Num(), PhysicalPathLength);
        TestTrue(Case + TEXT(" validates with the pocket omitted"), HasValidExpandedRoomCounts(Shape, false));
        TestTrue(Case + TEXT(" fits the checkpoint room cap"),
            Shape.Slots.Num() <= FGirlSaviorExpeditionCheckpointRoute::MaxRoomCount);

        const bool bHasPocket = !Shape.PocketSlotId.IsNone();
        TestTrue(Case + TEXT(" has an eligible pocket only on a short form"), !bHasPocket || bShort);
        TestEqual(Case + TEXT(" total physical rooms"), Shape.Slots.Num(), WithoutPocketRoomCount + int32(bHasPocket));
        if (bHasPocket)
        {
            ShortPocketFormCount += int32(bShort);
            TestTrue(Case + TEXT(" validates with the pocket admitted"), HasValidExpandedRoomCounts(Shape, true));
        }

        int32 SharedInsertCount = 0;
        int32 PrimaryInsertCount = 0;
        int32 AlternateInsertCount = 0;
        for (const auto& Slot : Shape.Slots)
        {
            if (!IsSmallTransitionRole(Slot.RoleId))
            {
                continue;
            }
            const bool bOnPrimary = Shape.PrimaryPath.Contains(Slot.SlotId);
            const bool bOnAlternate = Shape.AlternatePath.Contains(Slot.SlotId);
            SharedInsertCount += int32(bOnPrimary && bOnAlternate);
            PrimaryInsertCount += int32(bOnPrimary && !bOnAlternate);
            AlternateInsertCount += int32(bOnAlternate && !bOnPrimary);
        }
        TestEqual(Case + TEXT(" shared inserts"), SharedInsertCount, 5);
        TestEqual(Case + TEXT(" primary branch inserts"), PrimaryInsertCount, 1);
        TestEqual(Case + TEXT(" alternate branch inserts"), AlternateInsertCount, 1);
        ShortFormCount += int32(bShort);
        LongFormCount += int32(Shape.PathLength == 12);
    }
    TestEqual(TEXT("Five ordinary short forms"), ShortFormCount, 5);
    TestEqual(TEXT("Five ordinary long forms"), LongFormCount, 5);
    TestTrue(TEXT("At least one ordinary short form can admit a pocket"), ShortPocketFormCount > 0);

    const auto* Baseline = Catalog->Shapes.FindByPredicate([](const auto& Shape)
        { return Shape.ShapeId == TEXT("SmallRooms34.Comparison.Baseline"); });
    const auto* TwoTransitions = Catalog->Shapes.FindByPredicate([](const auto& Shape)
        { return Shape.ShapeId == TEXT("SmallRooms34.Comparison.TwoTransitions"); });
    if (!TestNotNull(TEXT("No-pocket comparison baseline"), Baseline)
        || !TestNotNull(TEXT("Two-transition comparison"), TwoTransitions))
    {
        return false;
    }
    TestFalse(TEXT("Comparison baseline is excluded from ordinary departures"), Baseline->bAllowNewDepartures);
    TestFalse(TEXT("Two-transition comparison is excluded from ordinary departures"), TwoTransitions->bAllowNewDepartures);
    TestEqual(TEXT("Comparison uses the pinned baseline"), TwoTransitions->CoreShapeId, Baseline->ShapeId);
    TestEqual(TEXT("Baseline path count"), Baseline->GetPhysicalPathLength(), 11);
    TestEqual(TEXT("Baseline total count"), Baseline->Slots.Num(), 13);
    TestEqual(TEXT("Comparison path count"), TwoTransitions->GetPhysicalPathLength(), 13);
    TestEqual(TEXT("Comparison total count"), TwoTransitions->Slots.Num(), 15);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSmallRoomRejectionTest, "GirlSavior.Expeditions.SmallRooms.RejectInvalidExpansion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSmallRoomRejectionTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    const auto* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr, SmallRoomCatalogPath);
    if (!TestNotNull(TEXT("Saved Liora small room catalog"), Catalog))
    {
        return false;
    }
    const auto* GoodShape = Catalog->Shapes.FindByPredicate([](const auto& Shape)
        { return Shape.ShapeId == TEXT("SmallRooms34.Path11.EastArc"); });
    if (!TestNotNull(TEXT("Ordinary East Arc expansion"), GoodShape))
    {
        return false;
    }

    FName InvalidId;
    FString Reason;
    if (!ValidateExpandedAssemblyGraph(*GoodShape, *Catalog, InvalidId, Reason))
    {
        AddError(FString::Printf(TEXT("Saved East Arc failed validation at %s: %s"), *InvalidId.ToString(), *Reason));
        return false;
    }

    auto BrokenRole = *GoodShape;
    auto Unnamed = *GoodShape;
    Unnamed.ShapeId = NAME_None;
    TestFalse(TEXT("An expanded route needs a stable recordable identity"),
        ValidateExpandedAssemblyGraph(Unnamed, *Catalog, InvalidId, Reason));

    auto* StartSlot = BrokenRole.Slots.FindByPredicate([](const auto& Slot) { return Slot.RoleId == TEXT("Start"); });
    if (!TestNotNull(TEXT("East Arc start slot"), StartSlot))
    {
        return false;
    }
    StartSlot->RoleId = TEXT("QuietApproach");
    TestFalse(TEXT("An expansion cannot replace a core role"),
        ValidateExpandedAssemblyGraph(BrokenRole, *Catalog, InvalidId, Reason));

    auto BrokenLink = *GoodShape;
    BrokenLink.Links.Pop();
    TestFalse(TEXT("An expansion cannot omit the return leg of a seam"),
        ValidateExpandedAssemblyGraph(BrokenLink, *Catalog, InvalidId, Reason));

    auto BrokenAnchor = *GoodShape;
    auto* AnchorSlot = BrokenAnchor.Slots.FindByPredicate([](const auto& Slot)
        { return IsSmallTransitionRole(Slot.RoleId) && !Slot.bSkipEntryCheckpoint; });
    if (!TestNotNull(TEXT("East Arc small checkpoint slot"), AnchorSlot))
    {
        return false;
    }
    AnchorSlot->bSkipEntryCheckpoint = true;
    TestFalse(TEXT("An expansion cannot suppress the designated checkpoint"),
        ValidateExpandedAssemblyGraph(BrokenAnchor, *Catalog, InvalidId, Reason));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSmallRoomCountTest, "GirlSavior.Expeditions.SmallRooms.SideChainAndCheckpointCap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSmallRoomCountTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    FGirlSaviorExpeditionAssemblyShape Linear;
    Linear.CoreShapeId = TEXT("LinearCore");
    Linear.SmallRoomExpansion = EGirlSaviorExpeditionSmallRoomExpansion::Full;
    Linear.PathLength = 10;
    Linear.PrimaryPath.SetNum(15);
    Linear.PocketSlotId = TEXT("Pocket");
    Linear.PocketApproachSlotId = TEXT("PocketApproach");
    Linear.Slots.SetNum(17);
    TestTrue(TEXT("A linear path with a pocket and its connector fits"),
        HasValidExpandedRoomCounts(Linear, true));
    TestTrue(TEXT("A linear path fits when both optional rooms are dropped"),
        HasValidExpandedRoomCounts(Linear, false));
    Linear.PocketApproachSlotId = NAME_None;
    TestFalse(TEXT("An extra room without a declared side connector fails admission"),
        HasValidExpandedRoomCounts(Linear, true));

    // Isolate the count validation from the catalog's supported core lengths.
    FGirlSaviorExpeditionAssemblyShape Oversized;
    Oversized.CoreShapeId = TEXT("OversizedCore");
    Oversized.SmallRoomExpansion = EGirlSaviorExpeditionSmallRoomExpansion::Full;
    Oversized.PathLength = 22;
    Oversized.PrimaryPath.SetNum(FGirlSaviorExpeditionCheckpointRoute::MaxRoomCount + 1);
    Oversized.Slots.SetNum(Oversized.PrimaryPath.Num());
    TestFalse(TEXT("The rounding formula cannot admit more than 32 checkpoint rooms"),
        HasValidExpandedRoomCounts(Oversized, false));
    return !HasAnyErrors();
}

#endif
