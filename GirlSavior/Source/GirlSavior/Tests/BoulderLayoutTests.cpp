#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Encounters/GirlSaviorWavePolicy.h"
#include "Expeditions/Rooms/GirlSaviorAbyssWallGeometry.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorBoulderLayoutTest, "GirlSavior.Expeditions.RollingBoulder.RouteFrame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorBoulderLayoutTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    FGirlSaviorResolvedExpeditionLayout Layout;
    Layout.Rooms.SetNum(3);
    auto& Previous = Layout.Rooms[0];
    auto& Room = Layout.Rooms[1];
    auto& Next = Layout.Rooms[2];
    Previous.SlotId = TEXT("Previous");
    Room.SlotId = TEXT("Boulder");
    Room.RoleId = TEXT("RollingBoulder");
    Room.ActiveOpeningIds = { TEXT("In"), TEXT("Out") };
    Next.SlotId = TEXT("Next");

    Layout.Connections.SetNum(2);
    Layout.Connections[0].First = { Previous.SlotId, TEXT("PreviousOut") };
    Layout.Connections[0].Second = { Room.SlotId, TEXT("In") };
    Layout.Connections[1].First = { Room.SlotId, TEXT("Out") };
    Layout.Connections[1].Second = { Next.SlotId, TEXT("NextIn") };

    FGirlSaviorSlimeLayout Frame;
    const auto TryFit = [&] { return TryResolveRollingBoulderLayout(Layout, Room, 2400.0, Frame); };
    const FIntPoint GridDirections[] = { {1, 0}, {0, 1}, {-1, 0}, {0, -1} };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(GridDirections); ++Index)
    {
        const FIntPoint Forward = GridDirections[Index];
        Previous.GridCenter = Forward * -12;
        Next.GridCenter = Forward * 12;
        Room.YawQuarterTurns = (Index + 2) % 4;
        Room.VariantId = TEXT("Runtime.RollingBoulder.I.Trial");
        TestTrue(TEXT("Trial fits each straight orientation"), TryFit());
        TestEqual(TEXT("Incoming opening"), Frame.IncomingOpeningId, FName(TEXT("In")));
        TestEqual(TEXT("Outgoing opening"), Frame.OutgoingOpeningId, FName(TEXT("Out")));
        TestTrue(TEXT("The roll crosses the route from the mouth toward the receiver"),
            Frame.SlimeToRoom.GetUnitAxis(EAxis::X).Equals(FVector(Forward.Y, -Forward.X, 0)));
        TestTrue(TEXT("Local Y follows the fitted route"),
            Frame.SlimeToRoom.GetUnitAxis(EAxis::Y).Equals(FVector(Forward.X, Forward.Y, 0)));
        Next.GridCenter = GridDirections[(Index + 1) % UE_ARRAY_COUNT(GridDirections)] * 12;
        TestFalse(TEXT("Reject a corner"), TryFit());
    }

    Previous.GridCenter = FIntPoint(-12, 0);
    Next.GridCenter = FIntPoint(12, 0);
    Room.VariantId = TEXT("Runtime.RollingBoulder.II");
    TestFalse(TEXT("Mixed room requires a finite pair"), TryFit());
    Room.WaveProfile = FSoftObjectPath(TEXT("/Game/TestProfile.TestProfile"));
    Room.FiniteEncounterRoles.Init(EGirlSaviorEnemyRole::Pursuer, 2);
    TestTrue(TEXT("Tier II admits a Pursuer pair"), TryFit());
    Room.VariantId = TEXT("Runtime.RollingBoulder.III");
    TestTrue(TEXT("Tier III admits a Pursuer pair"), TryFit());
    Room.FiniteEncounterRoles[1] = EGirlSaviorEnemyRole::Shooter;
    TestFalse(TEXT("Reject an incompatible finite role"), TryFit());
    Room.FiniteEncounterRoles[1] = EGirlSaviorEnemyRole::Pursuer;
    Next.FiniteEncounterRoles.Add(EGirlSaviorEnemyRole::Charger);
    TestFalse(TEXT("Reject incompatible pressure on the approach"), TryFit());
    Next.FiniteEncounterRoles.Reset();
    Room.VariantId = TEXT("Runtime.RollingBoulder.I");
    TestFalse(TEXT("Tier I requires a quiet room"), TryFit());
    Room.WaveProfile.Reset();
    Room.FiniteEncounterRoles.Reset();
    TestTrue(TEXT("Tier I admits a quiet hall"), TryFit());
    Room.ActiveOpeningIds.Add(TEXT("Extra"));
    TestFalse(TEXT("Reject an unqualified branch"), TryFit());

    const auto* Settings = NewObject<UGirlSaviorWaveSettings>();
    const TArray Pair = {EGirlSaviorEnemyRole::Pursuer, EGirlSaviorEnemyRole::Pursuer};
    const TArray MixedPair = {EGirlSaviorEnemyRole::Pursuer, EGirlSaviorEnemyRole::Shooter};
    TestFalse(TEXT("Ordinary finite groups retain their minimum"),
        GirlSaviorWavePolicy::IsFiniteRecipeSupported(*Settings, Pair));
    TestTrue(TEXT("A qualified Boulder bay supports its finite pair"),
        GirlSaviorWavePolicy::IsFiniteRecipeSupported(*Settings, Pair, true));
    TestFalse(TEXT("The Boulder exception excludes non-Pursuers"),
        GirlSaviorWavePolicy::IsFiniteRecipeSupported(*Settings, MixedPair, true));

    using namespace GirlSavior::AbyssWall;
    TestTrue(TEXT("A solid side can carry a pocket"), CanRecessBoulderPocket(GirlSavior::AbyssWall::ESideKind::Solid));
    TestTrue(TEXT("A capped side can carry a pocket"), CanRecessBoulderPocket(GirlSavior::AbyssWall::ESideKind::Capped));
    TestFalse(TEXT("A live passage must stay intact"), CanRecessBoulderPocket(GirlSavior::AbyssWall::ESideKind::Passage));
    TestFalse(TEXT("A live gate must stay intact"), CanRecessBoulderPocket(GirlSavior::AbyssWall::ESideKind::Gate));
    FMesh Wall;
    if (TestTrue(TEXT("Build the recessed wall mesh"),
        TryBuildSide(1200., GirlSavior::AbyssWall::ESideKind::BoulderPocket, EMotif::Plain, 68u, Wall)))
    {
        int32 BackTriangles = 0;
        int32 InteriorTriangles = 0;
        for (int32 Index = 0; Index < Wall.Indices.Num(); Index += 3)
        {
            const FVector Center = (Wall.Positions[Wall.Indices[Index]] + Wall.Positions[Wall.Indices[Index + 1]]
                + Wall.Positions[Wall.Indices[Index + 2]]) / 3.;
            if (FMath::Abs(Center.X) < BoulderPocketHalfWidthCm && Center.Z > 0. && Center.Z < BoulderPocketHeightCm)
            {
                if (FMath::IsNearlyEqual(Center.Y, BoulderPocketBackDepthCm)) { ++BackTriangles; }
                else { ++InteriorTriangles; }
            }
        }
        TestEqual(TEXT("The mouth has a solid back plane"), BackTriangles, 2);
        TestEqual(TEXT("No foreground stone fills the pocket"), InteriorTriangles, 0);
    }
    return true;
}

#endif
