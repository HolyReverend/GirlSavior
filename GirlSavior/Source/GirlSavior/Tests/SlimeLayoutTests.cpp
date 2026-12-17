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

#endif
