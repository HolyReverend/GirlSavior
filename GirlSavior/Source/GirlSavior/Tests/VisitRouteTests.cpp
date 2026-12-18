#include "Save/GirlSaviorVisitRoute.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Reverse.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "Misc/AutomationTest.h"
#include "Save/RuntimeExpeditionCheckpointFixture.h"

using namespace GirlSavior::Visits;
using namespace GirlSavior::ExpeditionAssembly;
using namespace GirlSavior::ExpeditionAssembly::Tests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitRouteDigestTest, "GirlSavior.Save.Visits.RouteDigest",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitRouteDigestTest::RunTest(const FString& Parameters)
{
    FRuntimeCheckpointFixture Fixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TestTrue(TEXT("Create runtime fixture"), TryMakeRuntimeCheckpointFixture(50, Fixture, Diagnostics)))
    {
        return false;
    }

    auto Original = Fixture.Checkpoint;
    Original.Route.Assembly.UnlockIds = {TEXT("TestA"), TEXT("TestB")};
    Original.Route.Runtime.Puzzles[0].InputOrder = {TEXT("InputA"), TEXT("InputB")};
    const FString Digest = RouteDigest(Original);
    TestFalse(TEXT("Runtime route has a digest"), Digest.IsEmpty());

    auto Reordered = Original;
    Algo::Reverse(Reordered.Route.Rooms);
    Algo::Reverse(Reordered.Route.Connections);
    Algo::Reverse(Reordered.Route.Sources);
    Algo::Reverse(Reordered.Route.Assembly.WallCaps);
    Algo::Reverse(Reordered.Route.Runtime.Puzzles);
    Algo::Reverse(Reordered.Route.Runtime.RoomBindings);
    Algo::Reverse(Reordered.Route.Runtime.Spurs);
    Reordered.Route.Assembly.UnlockIds = {TEXT("TestB"), TEXT("TestA")};
    Reordered.Route.Runtime.Puzzles[0].bSolved = true;
    Reordered.Route.Rooms[0].bVisited = true;
    TestEqual(TEXT("Set order and progress preserve identity"), RouteDigest(Reordered), Digest);

    auto Changed = Original;
    Algo::Reverse(Changed.Route.Runtime.Puzzles[0].InputOrder);
    TestNotEqual(TEXT("Puzzle sequence changes identity"), RouteDigest(Changed), Digest);
    Changed = Original;
    Algo::Reverse(Changed.Route.Runtime.PrimaryPath);
    TestNotEqual(TEXT("Ordered path changes identity"), RouteDigest(Changed), Digest);
    Changed = Original;
    ++Changed.Route.Runtime.RoomBindings[0].ModuleGeometrySignature;
    TestNotEqual(TEXT("Geometry binding changes identity"), RouteDigest(Changed), Digest);
    Changed = Original;
    Changed.Loot.Caches.FindChecked(Changed.Route.Runtime.Puzzles[0].CacheId).ResolvedAwards.Add({TEXT("TestMaterial"), 2});
    TestNotEqual(TEXT("Resolved cache awards change identity"), RouteDigest(Changed), Digest);
    TestFalse(TEXT("Refuse an unrelated route digest"), MatchesRouteDigest(Changed, Digest));
    TestTrue(TEXT("Allow a matching route digest"), MatchesRouteDigest(Original, Digest));
#if WITH_EDITOR
    // Exercise both historical receipt formats in the same target. Cooked banks are tested in Win64.
    auto Historical = Original;
    Historical.RunId = FGuid::NewGuid();
    Historical.Route.Runtime.ProfileRevision = 4;
    Historical.Route.Runtime.SideContent.Reset();
    Historical.Route.Runtime.SideContent.AddDefaulted_GetRef().FamilyId = TEXT("SpurElite");
    const auto Legacy = PreBoulderRouteDigestForTest(Historical);
    TestNotEqual(TEXT("An empty reflected array changes the signature"), Legacy, RouteDigest(Historical));
    TestTrue(TEXT("Earlier visit validates against the exact former layout"), MatchesRouteDigest(Historical, Legacy));
    FGirlSaviorCampaignVisits Book;
    auto& Receipt = Book.Receipts.AddDefaulted_GetRef();
    Receipt.Event = EGirlSaviorVisitEvent::Begin;
    Receipt.Visit.Number = 1;
    Receipt.Visit.RunId = Historical.RunId;
    Receipt.RouteDigest = Legacy;
    TestEqual(TEXT("Later events keep the verified original signature"), VisitRouteDigest(Historical, Book), Legacy);
    auto Tampered = Historical;
    ++Tampered.Route.Runtime.RoomBindings[0].ModuleGeometrySignature;
    TestFalse(TEXT("Reject a changed historical binding"), MatchesRouteDigest(Tampered, Legacy));
    Historical.Route.Runtime.SideContent[0].FamilyId = TEXT("RollingBoulder");
    TestFalse(TEXT("A Boulder never qualifies as pre-Boulder"), MatchesRouteDigest(Historical, PreBoulderRouteDigestForTest(Historical)));
    Historical.Route.Runtime.ProfileRevision = 5;
    Historical.Route.Runtime.SideContent[0].FamilyId = TEXT("SpurElite");
    TestFalse(TEXT("New layouts reject legacy encoding"), MatchesRouteDigest(Historical, PreBoulderRouteDigestForTest(Historical)));
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitGatewayTest, "GirlSavior.Save.Visits.EarlyGateway",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitGatewayTest::RunTest(const FString& Parameters)
{
    FRuntimeCheckpointFixture Fixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TestTrue(TEXT("Create runtime fixture"), TryMakeRuntimeCheckpointFixture(32, Fixture, Diagnostics)))
    {
        return false;
    }

    auto& Point = Fixture.Checkpoint;
    TestFalse(TEXT("Initial entry is not the early gateway"), IsEarlyGateway(Point));
    const auto& Runtime = Point.Route.Runtime;
    const auto& Gateway = *Runtime.RoomBindings.FindByPredicate([&Runtime](const auto& Binding)
        { return Binding.SourceId == Runtime.EarlyExitSourceId; });
    auto& Room = *Point.Route.Rooms.FindByPredicate([&Gateway](const auto& Row) { return Row.RoomId == Gateway.RoomId; });
    Room.bVisited = Room.bEntryCheckpointHandled = true;
    Point.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;

    const int32 GatewayIndex = Runtime.PrimaryPath.IndexOfByKey(Gateway.RoomId);
    const auto SetMarker = [&](FName AdjacentRoom)
    {
        const auto& Edge = *Point.Route.Connections.FindByPredicate([&](const auto& Connection)
        {
            return (Connection.First.RoomInstanceId == Gateway.RoomId && Connection.Second.RoomInstanceId == AdjacentRoom)
                || (Connection.Second.RoomInstanceId == Gateway.RoomId && Connection.First.RoomInstanceId == AdjacentRoom);
        });
        const auto& Endpoint = Edge.First.RoomInstanceId == Gateway.RoomId ? Edge.First : Edge.Second;
        const FName MarkerId(*FString::Printf(TEXT("%s.Entry.%s"), *Gateway.RoomId.ToString(), *Endpoint.OpeningId.ToString()));
        Point.Marker = {Gateway.RoomId, MarkerId, MarkerId, Edge.ConnectionId, Endpoint.OpeningId};
    };
    SetMarker(Runtime.PrimaryPath[GatewayIndex - 1]);
    TestTrue(TEXT("Accept the original incoming primary edge"), IsEarlyGateway(Point));
    Point.Marker.MarkerId = TEXT("Forged.Marker");
    TestFalse(TEXT("Reject a forged marker ID"), IsEarlyGateway(Point));
    SetMarker(Runtime.PrimaryPath[GatewayIndex + 1]);
    TestFalse(TEXT("Reject the other gateway opening"), IsEarlyGateway(Point));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorVisitRouteFrameTest, "GirlSavior.Save.Visits.RouteFrame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorVisitRouteFrameTest::RunTest(const FString& Parameters)
{
    FGirlSaviorExpeditionCheckpoint Local;
    Local.Hero.DashDirection = FVector::ForwardVector;
    auto& Enemy = Local.Combat.Enemies.AddDefaulted_GetRef();
    Enemy.Location = FVector(100.0, 0.0, 12.0);
    Enemy.Rotation = FRotator(0.0, 15.0, 0.0);
    Enemy.Attack.Phase = EGirlSaviorEnemyAttackPhase::Preparation;
    Enemy.Attack.Origin = Enemy.Location;
    Enemy.Attack.Direction = FVector::ForwardVector;
    Enemy.Attack.FloorPolygon = {Enemy.Location};
    Enemy.Attack.PhaseRemainingSeconds = 1.25;

    const FVector Directions[] = {FVector(1, 0, 0), FVector(0, 1, 0), FVector(-1, 0, 0), FVector(0, -1, 0)};
    const FVector Origins[] = {FVector(2000, -750, 30), FVector(-8000, 2375, 600)};
    for (const FVector& Origin : Origins)
    {
        for (int32 Turn = 0; Turn < 4; ++Turn)
        {
            const FTransform Frame(FRotator(0.0, Turn * 90.0, 0.0), Origin);
            auto Placed = Local;
            TestTrue(TEXT("Apply frame"), TransformCheckpointFrame(Placed, Frame, false));
            const FVector ExpectedLocation = Origin + Directions[Turn] * 100.0 + FVector(0, 0, 12);
            const auto& PlacedEnemy = Placed.Combat.Enemies[0];
            TestTrue(TEXT("Actor position rotates then translates"), PlacedEnemy.Location.Equals(ExpectedLocation));
            TestTrue(TEXT("Attack polygon moves with actor"), PlacedEnemy.Attack.FloorPolygon[0].Equals(ExpectedLocation));
            TestTrue(TEXT("Direction rotates without translation"), Placed.Hero.DashDirection.Equals(Directions[Turn]));
            TestTrue(TEXT("Yaw rotates"), PlacedEnemy.Rotation.Equals(FRotator(0.0, Turn * 90.0 + 15.0, 0.0)));
            TestEqual(TEXT("Phase remaining time is unchanged"), PlacedEnemy.Attack.PhaseRemainingSeconds, 1.25);
            TestTrue(TEXT("Invert frame"), TransformCheckpointFrame(Placed, Frame, true));
            TestTrue(TEXT("Recover local position"), PlacedEnemy.Location.Equals(Enemy.Location));
            TestTrue(TEXT("Recover local yaw"), PlacedEnemy.Rotation.Equals(Enemy.Rotation));
        }
    }

    const FTransform Tilted(FRotator(15, 90, 0), Origins[0]);
    TestFalse(TEXT("Reject a tilted route frame"), TransformCheckpointFrame(Local, Tilted, false));
    TestTrue(TEXT("Rejected placement preserves pose"), Enemy.Location.Equals(FVector(100.0, 0.0, 12.0)));
    return true;
}
#endif
