#include "Expeditions/Rooms/GirlSaviorFloorLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFloorLayoutTest, "GirlSavior.Expeditions.BetrayingFloor.RouteFrame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFloorLayoutTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    FGirlSaviorResolvedExpeditionLayout Layout;
    Layout.Rooms.SetNum(3);
    auto& Previous = Layout.Rooms[0];
    auto& Floor = Layout.Rooms[1];
    auto& Next = Layout.Rooms[2];
    Previous.SlotId = TEXT("Previous");
    Floor.SlotId = TEXT("Floor");
    Floor.RoleId = TEXT("BetrayingFloor");
    Floor.GridCenter = FIntPoint(12, 0);
    Floor.ActiveOpeningIds = { TEXT("B"), TEXT("C") };
    Floor.YawQuarterTurns = 2;
    Next.SlotId = TEXT("Next");
    Next.GridCenter = FIntPoint(24, 0);

    Layout.Connections.SetNum(2);
    auto& Onward = Layout.Connections[0];
    auto& Incoming = Layout.Connections[1];
    Onward.First = { Floor.SlotId, TEXT("C") };
    Onward.Second = { Next.SlotId, TEXT("D") };
    Incoming.First = { Previous.SlotId, TEXT("A") };
    Incoming.Second = { Floor.SlotId, TEXT("B") };

    FGirlSaviorFloorLayout Resolved;
    Floor.VariantId = TEXT("Runtime.BetrayingFloor");
    TestTrue(TEXT("Legacy transform"), TryResolveFloorLayout(Layout, Floor, 1800.0, false, Resolved));
    TestTrue(TEXT("Legacy keeps module yaw"), Resolved.FloorToRoom.TransformVectorNoScale(FVector::ForwardVector)
        .Equals(-FVector::ForwardVector));

    Floor.VariantId = TEXT("Runtime.BetrayingFloor.I.Trial");
    TestTrue(TEXT("Quiet straight transform"), TryResolveFloorLayout(Layout, Floor, 2400.0, false, Resolved));
    TestEqual(TEXT("Incoming opening"), Resolved.IncomingOpeningId, FName(TEXT("B")));
    TestEqual(TEXT("Outgoing opening"), Resolved.OutgoingOpeningId, FName(TEXT("C")));
    TestTrue(TEXT("Straight uses route yaw"), Resolved.FloorToRoom.Equals(FTransform::Identity));
    TestFalse(TEXT("Reject unsupported square width"), TryResolveFloorLayout(Layout, Floor, 2000.0, false, Resolved));

    Floor.VariantId = TEXT("Runtime.BetrayingFloor.II");
    TestFalse(TEXT("Tier II requires turn"), TryResolveFloorLayout(Layout, Floor, 2400.0, false, Resolved));
    Next.GridCenter = FIntPoint(12, 12);
    TestTrue(TEXT("Positive turn transform"), TryResolveFloorLayout(Layout, Floor, 2400.0, false, Resolved));
    TestEqual(TEXT("Plate at chord midpoint"), Resolved.FloorToRoom.GetTranslation(), FVector(-600.0, 600.0, 0.0));
    TestTrue(TEXT("Positive turn uses incoming heading"), Resolved.FloorToRoom.TransformVectorNoScale(FVector::ForwardVector)
        .Equals(FVector::ForwardVector));
    Next.GridCenter = FIntPoint(12, -12);
    TestTrue(TEXT("Negative turn transform"), TryResolveFloorLayout(Layout, Floor, 2400.0, false, Resolved));
    TestEqual(TEXT("Other chord midpoint"), Resolved.FloorToRoom.GetTranslation(), FVector(-600.0, -600.0, 0.0));
    TestTrue(TEXT("Negative turn uses outgoing heading"), Resolved.FloorToRoom.TransformVectorNoScale(FVector::ForwardVector)
        .Equals(-FVector::RightVector));
    TestEqual(TEXT("Rotated shell keeps unit scale"), Resolved.FloorToRoom.GetScale3D(), FVector::OneVector);

    Floor.VariantId = TEXT("Runtime.BetrayingFloor.III");
    Next.GridCenter = FIntPoint(24, 0);
    Floor.FiniteEncounterRoles.Init(EGirlSaviorEnemyRole::Pursuer, 3);
    TestFalse(TEXT("Tier III requires verified ramp"), TryResolveFloorLayout(Layout, Floor, 2400.0, false, Resolved));
    TestTrue(TEXT("Tier III with qualified finite group"), TryResolveFloorLayout(Layout, Floor, 2400.0, true, Resolved));
    Floor.VariantId = TEXT("Runtime.BetrayingFloor.III.Trial");
    TestTrue(TEXT("Rewarded tier III keeps its finite group and ramp"), TryResolveFloorLayout(Layout, Floor, 2400.0, true, Resolved));
    Floor.FiniteEncounterRoles[1] = EGirlSaviorEnemyRole::Shooter;
    TestFalse(TEXT("Reject special roster"), TryResolveFloorLayout(Layout, Floor, 2400.0, true, Resolved));
    Floor.FiniteEncounterRoles[1] = EGirlSaviorEnemyRole::Pursuer;
    Next.FiniteEncounterRoles.Add(EGirlSaviorEnemyRole::Pursuer);
    TestTrue(TEXT("Allow ordinary adjacent pressure"), TryResolveFloorLayout(Layout, Floor, 2400.0, true, Resolved));
    Next.FiniteEncounterRoles.Add(EGirlSaviorEnemyRole::Charger);
    TestFalse(TEXT("Reject exceptional adjacent pressure"), TryResolveFloorLayout(Layout, Floor, 2400.0, true, Resolved));
    return true;
}

#endif
