#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Expeditions/Traps/GirlSaviorSlimeGeometry.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSlimeLayoutTest, "GirlSavior.Expeditions.StickySlime.RouteFrame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSlimeLayoutTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    FGirlSaviorResolvedExpeditionLayout Layout;
    Layout.Rooms.SetNum(3);
    auto& Previous = Layout.Rooms[0];
    auto& Slime = Layout.Rooms[1];
    auto& Next = Layout.Rooms[2];
    Previous.SlotId = TEXT("Previous");
    Slime.SlotId = TEXT("Slime");
    Slime.RoleId = TEXT("StickySlime");
    Slime.GridCenter = FIntPoint(12, 0);
    Slime.ActiveOpeningIds = { TEXT("B"), TEXT("C") };
    Slime.YawQuarterTurns = 2;
    Next.SlotId = TEXT("Next");
    Next.GridCenter = FIntPoint(24, 0);

    Layout.Connections.SetNum(2);
    auto& Onward = Layout.Connections[0];
    auto& Incoming = Layout.Connections[1];
    Onward.First = { Slime.SlotId, TEXT("C") };
    Onward.Second = { Next.SlotId, TEXT("D") };
    Incoming.First = { Previous.SlotId, TEXT("A") };
    Incoming.Second = { Slime.SlotId, TEXT("B") };

    FGirlSaviorSlimeLayout Resolved;
    Slime.VariantId = TEXT("Runtime.StickySlime.I.Trial");
    TestTrue(TEXT("Quiet straight transform"), TryResolveSlimeLayout(Layout, Slime, 2400.0, Resolved));
    TestEqual(TEXT("Incoming opening"), Resolved.IncomingOpeningId, FName(TEXT("B")));
    TestEqual(TEXT("Outgoing opening"), Resolved.OutgoingOpeningId, FName(TEXT("C")));
    TestTrue(TEXT("Straight uses route yaw"), Resolved.SlimeToRoom.Equals(FTransform::Identity));
    TestFalse(TEXT("Reject unsupported square width"), TryResolveSlimeLayout(Layout, Slime, 2000.0, Resolved));

    Slime.VariantId = TEXT("Runtime.StickySlime.II");
    TestFalse(TEXT("Tier II requires turn"), TryResolveSlimeLayout(Layout, Slime, 2400.0, Resolved));
    Next.GridCenter = FIntPoint(12, 12);
    TestTrue(TEXT("Positive turn transform"), TryResolveSlimeLayout(Layout, Slime, 2400.0, Resolved));
    TestEqual(TEXT("Inset from both corner walls"), Resolved.SlimeToRoom.GetTranslation(), FVector(-280.0, 280.0, 0.0));
    TestTrue(TEXT("Positive turn follows chord"), Resolved.SlimeToRoom.TransformVectorNoScale(FVector::ForwardVector)
        .Equals(FVector(1.0, 1.0, 0.0).GetSafeNormal()));
    Next.GridCenter = FIntPoint(12, -12);
    TestTrue(TEXT("Negative turn transform"), TryResolveSlimeLayout(Layout, Slime, 2400.0, Resolved));
    TestEqual(TEXT("Opposite inset"), Resolved.SlimeToRoom.GetTranslation(), FVector(-280.0, -280.0, 0.0));
    TestTrue(TEXT("Negative turn follows chord"), Resolved.SlimeToRoom.TransformVectorNoScale(FVector::ForwardVector)
        .Equals(FVector(1.0, -1.0, 0.0).GetSafeNormal()));
    TestEqual(TEXT("Rotated shell keeps unit scale"), Resolved.SlimeToRoom.GetScale3D(), FVector::OneVector);
    const auto Patch = FGirlSaviorSlimeGeometry::Make(2);
    for (const int32 Turn : {-1,1})
    {
        Next.GridCenter = FIntPoint(12,Turn*12);
        if (!TryResolveSlimeLayout(Layout,Slime,2400.,Resolved)) { return false; }
        const auto InRoom = [&](FVector2D Local)
        {
            return Resolved.SlimeToRoom.TransformPosition(FVector(Local,0));
        };
        for (const auto& Edge : Patch.Boundary)
        {
            TestTrue(TEXT("Rim leaves room for a walking bypass"),InRoom(Edge).GetAbsMax() < 1000.);
        }
        for (const FVector Landing : {FVector(-800,0,0),FVector(0,800*Turn,0)})
        {
            TestFalse(TEXT("Dry landing"),Patch.Contains(FVector2D(Resolved.SlimeToRoom.InverseTransformPosition(Landing))));
            TestTrue(TEXT("Chest clear of arrival"),FVector::Dist2D(InRoom(Patch.Chest),Landing) > 160.);
            TestTrue(TEXT("Column clear of arrival"),FVector::Dist2D(InRoom(Patch.ColumnCenter),Landing) > 215.);
        }
    }

    Slime.VariantId = TEXT("Runtime.StickySlime.III");
    Next.GridCenter = FIntPoint(24, 0);
    Slime.FiniteEncounterRoles.Init(EGirlSaviorEnemyRole::Pursuer, 3);
    TestTrue(TEXT("Tier III with qualified finite group"), TryResolveSlimeLayout(Layout, Slime, 2400.0, Resolved));
    Slime.FiniteEncounterRoles[1] = EGirlSaviorEnemyRole::Shooter;
    TestFalse(TEXT("Reject special roster"), TryResolveSlimeLayout(Layout, Slime, 2400.0, Resolved));
    Slime.FiniteEncounterRoles[1] = EGirlSaviorEnemyRole::Pursuer;
    Next.FiniteEncounterRoles.Add(EGirlSaviorEnemyRole::Pursuer);
    TestTrue(TEXT("Allow ordinary adjacent pressure"), TryResolveSlimeLayout(Layout, Slime, 2400.0, Resolved));
    Next.FiniteEncounterRoles.Add(EGirlSaviorEnemyRole::Shooter);
    TestFalse(TEXT("Reject exceptional adjacent pressure"), TryResolveSlimeLayout(Layout, Slime, 2400.0, Resolved));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSlipperyFloorLayoutTest, "GirlSavior.Expeditions.SlipperyFloor.RouteFrame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSlipperyFloorLayoutTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    FGirlSaviorResolvedExpeditionLayout Layout;
    Layout.Rooms.SetNum(3);
    auto& Previous = Layout.Rooms[0];
    auto& Room = Layout.Rooms[1];
    auto& Next = Layout.Rooms[2];
    Previous.SlotId = TEXT("Previous");
    Room.SlotId = TEXT("Floor");
    Room.RoleId = TEXT("SlipperyFloor");
    Room.ActiveOpeningIds = { TEXT("B"), TEXT("C") };
    Next.SlotId = TEXT("Next");

    Layout.Connections.SetNum(2);
    Layout.Connections[0].First = { Previous.SlotId, TEXT("A") };
    Layout.Connections[0].Second = { Room.SlotId, TEXT("B") };
    Layout.Connections[1].First = { Room.SlotId, TEXT("C") };
    Layout.Connections[1].Second = { Next.SlotId, TEXT("D") };

    FGirlSaviorSlimeLayout Resolved;
    const auto TryFit = [&] { return TryResolveSlipperyFloorLayout(Layout, Room, 2400.0, Resolved); };
    const FIntPoint GridDirections[] = { {1, 0}, {0, 1}, {-1, 0}, {0, -1} };
    for (int32 DirectionIndex = 0; DirectionIndex < UE_ARRAY_COUNT(GridDirections); ++DirectionIndex)
    {
        const FIntPoint Along = GridDirections[DirectionIndex];
        Previous.GridCenter = Room.GridCenter - Along * 12;
        Next.GridCenter = Room.GridCenter + Along * 12;
        Room.YawQuarterTurns = (DirectionIndex + 2) % 4;
        Room.VariantId = TEXT("Runtime.SlipperyFloor.I.Trial");
        TestTrue(TEXT("Tier I admits each cardinal approach"), TryFit());
        TestEqual(TEXT("Entry threshold follows the fitted link"), Resolved.IncomingOpeningId, FName(TEXT("B")));
        TestEqual(TEXT("Exit threshold follows the fitted link"), Resolved.OutgoingOpeningId, FName(TEXT("C")));
        TestTrue(TEXT("Crossing follows fitted approach rather than module yaw"),
            Resolved.SlimeToRoom.GetUnitAxis(EAxis::X).Equals(FVector(Along.X, Along.Y, 0)));
        Room.VariantId = TEXT("Runtime.SlipperyFloor.II.Trial");
        TestFalse(TEXT("Tier II rejects straight routes"), TryFit());

        for (const int32 Turn : {1, 3})
        {
            const FIntPoint Onward = GridDirections[(DirectionIndex + Turn) % 4];
            Next.GridCenter = Room.GridCenter + Onward * 12;
            const FIntPoint Bisector = Along + Onward;
            TestTrue(TEXT("Tier II admits a turn in either direction"), TryFit());
            TestTrue(TEXT("Turn crosses along the bisector"),
                Resolved.SlimeToRoom.GetUnitAxis(EAxis::X).Equals(FVector(Bisector.X, Bisector.Y, 0).GetSafeNormal()));
        }
    }

    Previous.GridCenter = Room.GridCenter - FIntPoint(12, 0);
    Next.GridCenter = Room.GridCenter + FIntPoint(12, 0);
    Room.VariantId = TEXT("Runtime.SlipperyFloor.III");
    TestFalse(TEXT("Tier III requires a qualified group"), TryFit());
    Room.FiniteEncounterRoles.Init(EGirlSaviorEnemyRole::Pursuer, 3);
    TestTrue(TEXT("Tier III admits qualified Pursuers"), TryFit());
    Room.FiniteEncounterRoles[1] = EGirlSaviorEnemyRole::Shooter;
    TestFalse(TEXT("Tier III rejects a special enemy"), TryFit());
    Room.VariantId = TEXT("Runtime.SlipperyFloor.I");
    TestFalse(TEXT("Tier I rejects any finite roster"), TryFit());
    Room.FiniteEncounterRoles.Reset();
    TestTrue(TEXT("Tier I admits quiet straight rooms"), TryFit());
    Room.VariantId = TEXT("Runtime.StickySlime.I");
    TestFalse(TEXT("Another family cannot supply a slippery floor variant"), TryFit());
    Room.VariantId = TEXT("Runtime.SlipperyFloor.I");
    TestFalse(TEXT("Reject a smaller room"), TryResolveSlipperyFloorLayout(Layout, Room, 2000.0, Resolved));
    Room.ActiveOpeningIds.Add(TEXT("Extra"));
    TestFalse(TEXT("Reject a third active opening"), TryFit());
    Room.ActiveOpeningIds.Remove(TEXT("Extra"));
    Layout.Connections.Pop();
    TestFalse(TEXT("Reject a missing onward link"), TryFit());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorDuckCurseLayoutTest, "GirlSavior.Expeditions.DuckCurse.RouteFrame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorDuckCurseLayoutTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    FGirlSaviorResolvedExpeditionLayout Layout;
    Layout.Rooms.SetNum(3);
    auto& Previous = Layout.Rooms[0];
    auto& Seal = Layout.Rooms[1];
    auto& Next = Layout.Rooms[2];
    Previous.SlotId = TEXT("Previous");
    Seal.SlotId = TEXT("Seal");
    Seal.RoleId = TEXT("DuckCurse");
    Seal.VariantId = TEXT("Runtime.DuckCurse.I.Trial");
    Seal.ActiveOpeningIds = { TEXT("B"), TEXT("C") };
    Next.SlotId = TEXT("Next");

    Layout.Connections.SetNum(2);
    Layout.Connections[0].First = { Previous.SlotId, TEXT("A") };
    Layout.Connections[0].Second = { Seal.SlotId, TEXT("B") };
    Layout.Connections[1].First = { Seal.SlotId, TEXT("C") };
    Layout.Connections[1].Second = { Next.SlotId, TEXT("D") };

    FGirlSaviorSlimeLayout Fit;
    const auto TryFit = [&] { return TryResolveDuckCurseLayout(Layout, Seal, 2400.0, Fit); };
    for (const FIntPoint Forward : { FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(0, -1) })
    {
        Seal.GridCenter = FIntPoint(12, 12);
        Previous.GridCenter = Seal.GridCenter - Forward * 12;
        Next.GridCenter = Seal.GridCenter + Forward * 12;
        if (!TestTrue(TEXT("Seal fits every straight direction"), TryFit())) { return false; }
        TestTrue(TEXT("Seal points from entry to exit"), Fit.SlimeToRoom.TransformVectorNoScale(FVector::ForwardVector)
            .Equals(FVector(Forward.X, Forward.Y, 0.0)));
        TestEqual(TEXT("Seal retains directed opening identity"), Fit.OutgoingOpeningId, FName(TEXT("C")));
    }

    Seal.VariantId = TEXT("Runtime.DuckCurse.I");
    TestTrue(TEXT("Unmarked seal fits the same room"), TryFit());
    Seal.FiniteEncounterRoles.Add(EGirlSaviorEnemyRole::Pursuer);
    TestFalse(TEXT("Reject combat roster inside the seal room"), TryFit());
    Seal.FiniteEncounterRoles.Reset();
    Seal.VariantId = TEXT("Runtime.DuckCurse.II");
    TestFalse(TEXT("Reject unauthored tier"), TryFit());
    Seal.VariantId = TEXT("Runtime.DuckCurse.I");
    Next.GridCenter = Seal.GridCenter + FIntPoint(12, 0);
    TestFalse(TEXT("Reject turn"), TryFit());
    return true;
}

#endif
