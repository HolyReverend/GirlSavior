#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/SceneComponent.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Misc/AutomationTest.h"

namespace GirlSavior::RoomConnectionTests
{
using ESide = EGirlSaviorRoomSide;
using EInsert = EGirlSaviorRoomInsert;

constexpr double GridStepCm = 200.0;
constexpr double EntryDepthCm = 200.0;
constexpr double EntryHeightCm = 88.0;

FName GetOpeningId(ESide Side)
{
    switch (Side)
    {
    case ESide::East: return TEXT("East");
    case ESide::North: return TEXT("North");
    case ESide::West: return TEXT("West");
    case ESide::South: return TEXT("South");
    }
    return NAME_None;
}

FTransform MakeEntryTransform(ESide Side, const FIntPoint& FootprintInGridSteps)
{
    const FVector EastEntry(FootprintInGridSteps.X * GridStepCm / 2.0 - EntryDepthCm, 0, EntryHeightCm);
    const FVector NorthEntry(0, FootprintInGridSteps.Y * GridStepCm / 2.0 - EntryDepthCm, EntryHeightCm);
    switch (Side)
    {
    case ESide::East: return FTransform(FRotator(0, 180, 0), EastEntry);
    case ESide::North: return FTransform(FRotator(0, 270, 0), NorthEntry);
    case ESide::West: return FTransform(FRotator::ZeroRotator, FVector(-EastEntry.X, 0, EntryHeightCm));
    case ESide::South: return FTransform(FRotator(0, 90, 0), FVector(0, -NorthEntry.Y, EntryHeightCm));
    }
    return FTransform::Identity;
}

void AddAllowedOpeningSet(AGirlSaviorExpeditionRoomModule& Room, const TArray<ESide>& Sides)
{
    auto& OpeningSet = Room.AllowedActiveOpeningSets.AddDefaulted_GetRef();
    for (const ESide Side : Sides)
    {
        OpeningSet.OpeningIds.Add(GetOpeningId(Side));
    }
}

struct FRoomConnectionFixture
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    AGirlSaviorRoomConnectionLayout* Layout = World->SpawnActor<AGirlSaviorRoomConnectionLayout>();

    FRoomConnectionFixture()
    {
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        auto* Standard = NewObject<UGirlSaviorRoomConnectionStandard>(Layout);
        Standard->FormatId = TEXT("Connections.TestFormat");
        Standard->GridStepCm = GridStepCm;
        Standard->ClearWidthCm = 340;
        Standard->ClearHeightCm = 300;
        Standard->LandingDepthCm = 400;
        Standard->InsertDepthPerSideCm = 60;
        Standard->InsertJambReserveCm = 30;
        Standard->InsertLintelReserveCm = 30;
        Layout->Standard = Standard;
    }

    ~FRoomConnectionFixture()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }

    AGirlSaviorExpeditionRoomModule& AddRoom(FName RoomId, FName TemplateId, const FIntPoint& FootprintInGridSteps,
        const FVector& CenterCm, int32 YawQuarterTurns, const TArray<ESide>& PreparedSides)
    {
        FActorSpawnParameters SpawnParameters;
        SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FRotator Rotation(0, 90 * YawQuarterTurns, 0);
        auto* Room = World->SpawnActor<AGirlSaviorExpeditionRoomModule>(CenterCm, Rotation, SpawnParameters);
        Room->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        Room->RoomInstanceId = RoomId;
        Room->TemplateId = TemplateId;
        Room->FootprintInGridSteps = FootprintInGridSteps;
        Room->AllowedYawQuarterTurns = {0, 1, 2, 3};
        Room->CombatRoom = World->SpawnActor<AGirlSaviorCombatRoom>(CenterCm, Rotation, SpawnParameters);
        Room->CombatRoom->RoomId = RoomId;
        for (const ESide Side : PreparedSides)
        {
            auto& Opening = Room->Openings.AddDefaulted_GetRef();
            Opening.OpeningId = GetOpeningId(Side);
            Opening.Side = Side;
            Opening.FormatId = Layout->Standard->FormatId;
            Opening.AllowedInserts = {EInsert::Arch, EInsert::Gate, EInsert::Wall};
            Opening.EntryTransformLocal = MakeEntryTransform(Side, FootprintInGridSteps);
        }
        Layout->Rooms.Add(Room);
        return *Room;
    }

    AGirlSaviorExpeditionRoomModule& AddStraightRoom(FName RoomId, const FVector& CenterCm, int32 YawQuarterTurns)
    {
        auto& Room = AddRoom(RoomId, TEXT("Test.Straight"), {8, 6}, CenterCm, YawQuarterTurns, {ESide::East, ESide::West});
        AddAllowedOpeningSet(Room, {ESide::East});
        AddAllowedOpeningSet(Room, {ESide::West});
        AddAllowedOpeningSet(Room, {ESide::West, ESide::East});
        return Room;
    }

    void AddPair(FName ConnectionId, AGirlSaviorExpeditionRoomModule& FirstRoom, ESide FirstSide,
        AGirlSaviorExpeditionRoomModule& SecondRoom, ESide SecondSide, AGirlSaviorCombatDoor* Gate = nullptr) const
    {
        auto& Pair = Layout->Connections.AddDefaulted_GetRef();
        Pair.ConnectionId = ConnectionId;
        Pair.First = {FirstRoom.RoomInstanceId, GetOpeningId(FirstSide)};
        Pair.Second = {SecondRoom.RoomInstanceId, GetOpeningId(SecondSide)};
        Pair.InsertKind = Gate ? EInsert::Gate : EInsert::Arch;
        Pair.InsertActor = Gate ? Gate : World->SpawnActor<AActor>();
        FirstRoom.CombatRoom->Neighbors.Add({SecondRoom.CombatRoom.Get(), Gate});
        SecondRoom.CombatRoom->Neighbors.Add({FirstRoom.CombatRoom.Get(), Gate});
    }

    void AddWallCap(const AGirlSaviorExpeditionRoomModule& Room, ESide Side) const
    {
        auto& WallCap = Layout->WallCaps.AddDefaulted_GetRef();
        WallCap.Opening = {Room.RoomInstanceId, GetOpeningId(Side)};
        WallCap.WallActor = World->SpawnActor<AActor>();
    }
};

struct FTurnedConnectionFixture : FRoomConnectionFixture
{
    AGirlSaviorExpeditionRoomModule& RoomA1 = AddStraightRoom(TEXT("Test.A1"), FVector::ZeroVector, 0);
    AGirlSaviorExpeditionRoomModule& RoomB1 = AddRoom(TEXT("Test.B1"), TEXT("Test.Turn"), {6, 4},
        FVector(7 * GridStepCm, 0, 0), 0, {ESide::West, ESide::North});
    AGirlSaviorExpeditionRoomModule& RoomA2 = AddStraightRoom(TEXT("Test.A2"),
        FVector(7 * GridStepCm, 6 * GridStepCm, 0), 3);
    AGirlSaviorCombatDoor* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(
        FVector(7 * GridStepCm, 2 * GridStepCm, 0), FRotator(0, 90, 0));

    FTurnedConnectionFixture()
    {
        Gate->bStartsOpen = false;
        AddAllowedOpeningSet(RoomB1, {ESide::West});
        AddAllowedOpeningSet(RoomB1, {ESide::North});
        AddAllowedOpeningSet(RoomB1, {ESide::North, ESide::West});
        AddPair(TEXT("Test.Arch"), RoomA1, ESide::East, RoomB1, ESide::West);
        AddPair(TEXT("Test.Gate"), RoomB1, ESide::North, RoomA2, ESide::East, Gate);
        AddWallCap(RoomA1, ESide::West);
        AddWallCap(RoomA2, ESide::West);
    }
};

bool ExpectValidLayout(FAutomationTestBase& Test, const TCHAR* Description, const AGirlSaviorRoomConnectionLayout& Layout)
{
    TArray<FString> Errors;
    const bool bValid = ValidateRoomConnectionLayout(Layout, Errors);
    return Test.TestTrue(FString::Printf(TEXT("%s has no layout diagnostics [%s]"), Description,
        *FString::Join(Errors, TEXT(" | "))), bValid && Errors.IsEmpty());
}

TArray<FString> ExpectInvalidLayout(FAutomationTestBase& Test, const TCHAR* Description,
    const AGirlSaviorRoomConnectionLayout& Layout, const TCHAR* ExpectedRule, const TCHAR* ExpectedSubject)
{
    TArray<FString> Errors;
    Test.TestFalse(Description, ValidateRoomConnectionLayout(Layout, Errors));
    Test.TestTrue(FString::Printf(TEXT("%s diagnoses %s for %s [%s]"), Description, ExpectedRule, ExpectedSubject,
            *FString::Join(Errors, TEXT(" | "))),
        Errors.ContainsByPredicate([ExpectedRule, ExpectedSubject](const FString& Error)
        {
            return Error.StartsWith(ExpectedRule) && Error.Contains(ExpectedSubject);
        }));
    return Errors;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRoomConnectionFitTest, "GirlSavior.Expeditions.RoomConnections.FitAndOrientation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRoomConnectionFitTest::RunTest(const FString& Parameters)
{
    FTurnedConnectionFixture Fixture;
    if (!ExpectValidLayout(*this, TEXT("The straight arch and turned gate layout is valid"), *Fixture.Layout))
    {
        return false;
    }

    const auto& Standard = *Fixture.Layout->Standard;
    FTransform JoinedTransform;
    TestTrue(TEXT("A west opening fits the fixed east opening"),
        TryCalculateJoinedRoomTransform(Fixture.RoomA1, TEXT("East"), Fixture.RoomB1, TEXT("West"), 0, Standard,
            JoinedTransform));
    TestTrue(TEXT("Straight fit reproduces the authored placement"),
        JoinedTransform.Equals(Fixture.RoomB1.GetActorTransform()));
    TestTrue(TEXT("A local east opening rotated 270 degrees fits a fixed north opening"),
        TryCalculateJoinedRoomTransform(Fixture.RoomB1, TEXT("North"), Fixture.RoomA2, TEXT("East"), 3, Standard,
            JoinedTransform));
    TestTrue(TEXT("Turned fit reproduces the authored placement"),
        JoinedTransform.Equals(Fixture.RoomA2.GetActorTransform()));

    Fixture.Layout->Connections.RemoveAt(1);
    Fixture.RoomB1.CombatRoom->Neighbors.RemoveAt(1);
    Fixture.RoomA2.CombatRoom->Neighbors.Reset();
    Fixture.Layout->Rooms.Remove(&Fixture.RoomA2);
    TestTrue(TEXT("Remove the unused straight placement from the west-only scene"), Fixture.RoomA2.Destroy());
    Fixture.Layout->WallCaps.RemoveAt(1);
    Fixture.AddWallCap(Fixture.RoomB1, ESide::North);
    ExpectValidLayout(*this, TEXT("The same turn module also admits only its west opening"), *Fixture.Layout);

    FTurnedConnectionFixture NorthOnlyTurn;
    NorthOnlyTurn.Layout->Connections.RemoveAt(0);
    NorthOnlyTurn.RoomB1.CombatRoom->Neighbors.RemoveAt(0);
    NorthOnlyTurn.RoomA1.CombatRoom->Neighbors.Reset();
    NorthOnlyTurn.Layout->Rooms.Remove(&NorthOnlyTurn.RoomA1);
    TestTrue(TEXT("Remove the unused straight placement from the north-only scene"), NorthOnlyTurn.RoomA1.Destroy());
    NorthOnlyTurn.Layout->WallCaps.Reset();
    NorthOnlyTurn.AddWallCap(NorthOnlyTurn.RoomB1, ESide::West);
    auto& RoomA3 = NorthOnlyTurn.AddStraightRoom(TEXT("Test.A3"), FVector(7 * GridStepCm, 14 * GridStepCm, 0), 1);
    NorthOnlyTurn.AddPair(TEXT("Test.Continuation"), NorthOnlyTurn.RoomA2, ESide::West, RoomA3, ESide::West);
    NorthOnlyTurn.AddWallCap(RoomA3, ESide::East);
    ExpectValidLayout(*this, TEXT("North-only turn connects to a straight room with both openings and a west-only straight room"),
        *NorthOnlyTurn.Layout);

    FRoomConnectionFixture FitFixture;
    const FVector FixedCenterCm(400, -200, 80);
    const auto& FixedRoom = FitFixture.AddRoom(TEXT("Fit.Fixed"), TEXT("Fit.FixedTemplate"), {8, 6},
        FixedCenterCm, 0, {ESide::East});
    auto& Substitute = FitFixture.AddRoom(TEXT("Fit.Substitute"), TEXT("Fit.SubstituteTemplate"), {4, 6},
        FVector(5000, 5000, 0), 0, {ESide::East, ESide::North, ESide::West, ESide::South});
    const FTransform UnplacedTransform = Substitute.GetActorTransform();
    const ESide OpposingSideByTurn[] = {ESide::West, ESide::North, ESide::East, ESide::South};
    const double HalfLengthAlongJoinInSteps[] = {2, 3, 2, 3};
    const FVector FixedThresholdCm = FixedCenterCm + FVector(4 * GridStepCm, 0, 0);
    for (const int32 Turn : Substitute.AllowedYawQuarterTurns)
    {
        TestTrue(FString::Printf(TEXT("A compatible substitute fits at quarter turn %d"), Turn),
            TryCalculateJoinedRoomTransform(FixedRoom, TEXT("East"), Substitute, GetOpeningId(OpposingSideByTurn[Turn]),
                Turn, *FitFixture.Layout->Standard, JoinedTransform));
        const FTransform ExpectedTransform(FRotator(0, 90 * Turn, 0),
            FixedThresholdCm + FVector(HalfLengthAlongJoinInSteps[Turn] * GridStepCm, 0, 0));
        TestTrue(FString::Printf(TEXT("Substitution preserves the threshold and floor at quarter turn %d"), Turn),
            JoinedTransform.Equals(ExpectedTransform));
    }
    TestTrue(TEXT("Fitting leaves the fixed and candidate actors in place"),
        FixedRoom.GetActorLocation().Equals(FixedCenterCm) && Substitute.GetActorTransform().Equals(UnplacedTransform));
    TestFalse(TEXT("An undeclared opening cannot be fitted"),
        TryCalculateJoinedRoomTransform(FixedRoom, TEXT("East"), Substitute, TEXT("Missing"), 0,
            *FitFixture.Layout->Standard, JoinedTransform));
    TestFalse(TEXT("Perpendicular normals cannot be fitted"),
        TryCalculateJoinedRoomTransform(FixedRoom, TEXT("East"), Substitute, TEXT("North"), 0,
            *FitFixture.Layout->Standard, JoinedTransform));
    Substitute.Openings[2].Side = static_cast<ESide>(255);
    TestFalse(TEXT("An unsupported side cannot be fitted"),
        TryCalculateJoinedRoomTransform(FixedRoom, TEXT("East"), Substitute, TEXT("West"), 0,
            *FitFixture.Layout->Standard, JoinedTransform));
    Substitute.AllowedYawQuarterTurns = {0};
    TestFalse(TEXT("An otherwise compatible opening cannot use a disallowed turn"),
        TryCalculateJoinedRoomTransform(FixedRoom, TEXT("East"), Substitute, TEXT("North"), 1,
            *FitFixture.Layout->Standard, JoinedTransform));

    FRoomConnectionFixture ExactEnvelope;
    auto& ExactEastRoom = ExactEnvelope.AddRoom(TEXT("Envelope.East"), TEXT("Envelope.EastTemplate"), {2, 2},
        FVector::ZeroVector, 0, {ESide::East});
    auto& ExactWestRoom = ExactEnvelope.AddRoom(TEXT("Envelope.West"), TEXT("Envelope.WestTemplate"), {2, 2},
        FVector(2 * GridStepCm, 0, 0), 0, {ESide::West});
    AddAllowedOpeningSet(ExactEastRoom, {ESide::East});
    AddAllowedOpeningSet(ExactWestRoom, {ESide::West});
    ExactEnvelope.AddPair(TEXT("Envelope.Arch"), ExactEastRoom, ESide::East, ExactWestRoom, ESide::West);
    ExpectValidLayout(*this, TEXT("The exact width with both jamb reserves and full landing depth accommodates the opening"),
        *ExactEnvelope.Layout);
    const auto& ExactStandard = *ExactEnvelope.Layout->Standard;
    TestTrue(TEXT("A candidate with the exact envelope fits"),
        TryCalculateJoinedRoomTransform(ExactEastRoom, TEXT("East"), ExactWestRoom, TEXT("West"), 0,
            ExactStandard, JoinedTransform));
    TestTrue(TEXT("The exact envelope fit reproduces the authored placement"),
        JoinedTransform.Equals(ExactWestRoom.GetActorTransform()));
    ++ExactEnvelope.Layout->Standard->InsertJambReserveCm;
    ExpectInvalidLayout(*this, TEXT("Room too narrow for the opening and both jamb reserves"),
        *ExactEnvelope.Layout, TEXT("OpeningMetadata"), TEXT("Envelope.East/East"));
    --ExactEnvelope.Layout->Standard->InsertJambReserveCm;
    ++ExactEnvelope.Layout->Standard->LandingDepthCm;
    ExpectInvalidLayout(*this, TEXT("Room too shallow for the full landing depth"),
        *ExactEnvelope.Layout, TEXT("OpeningMetadata"), TEXT("Envelope.East/East"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRoomConnectionMetadataTest,
    "GirlSavior.Expeditions.RoomConnections.RejectInvalidMetadata",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRoomConnectionMetadataTest::RunTest(const FString& Parameters)
{
    const auto CheckMutation = [this](const TCHAR* Description, const TCHAR* ExpectedRule,
                                   const TCHAR* ExpectedSubject, auto Mutate)
    {
        FTurnedConnectionFixture Fixture;
        const FString ControlDescription = FString::Printf(TEXT("Valid control for %s"), Description);
        if (ExpectValidLayout(*this, *ControlDescription, *Fixture.Layout))
        {
            Mutate(Fixture);
            ExpectInvalidLayout(*this, Description, *Fixture.Layout, ExpectedRule, ExpectedSubject);
        }
    };

    CheckMutation(TEXT("Off-grid pivot"), TEXT("RoomPlacement"), TEXT("Test.B1"), [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomB1.AddActorWorldOffset(FVector(1, 0, 0));
    });
    CheckMutation(TEXT("Mismatched floor"), TEXT("RoomPlacement"), TEXT("Test.B1"), [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomB1.AddActorWorldOffset(FVector(0, 0, 1));
    });
    CheckMutation(TEXT("Non-unit room scale"), TEXT("RoomPlacement"), TEXT("Test.B1"), [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomB1.SetActorScale3D(FVector(1.01, 1, 1));
    });
    CheckMutation(TEXT("Mismatched opening format"), TEXT("OpeningMetadata"), TEXT("Test.B1/West"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomB1.Openings[0].FormatId = TEXT("Test.Incompatible");
    });
    CheckMutation(TEXT("Unapproved active opening set"), TEXT("OpeningSet"), TEXT("Test.B1"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomB1.AllowedActiveOpeningSets.RemoveAt(2);
    });
    CheckMutation(TEXT("Unapproved quarter turn"), TEXT("RoomPlacement"), TEXT("Test.A2"), [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomA2.AllowedYawQuarterTurns.Remove(3);
    });
    CheckMutation(TEXT("Two openings on one side"), TEXT("OpeningMetadata"), TEXT("Test.A1/West"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomA1.Openings[1].Side = ESide::East;
    });
    CheckMutation(TEXT("Reused connection endpoint"), TEXT("OpeningBinding"), TEXT("Test.B1/West"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.Layout->Connections[1].First = Fixture.Layout->Connections[0].Second;
    });
    CheckMutation(TEXT("Duplicate room instance ID"), TEXT("RoomIdentity"), TEXT("Test.A1"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomA2.RoomInstanceId = Fixture.RoomA1.RoomInstanceId;
        Fixture.RoomA2.CombatRoom->RoomId = Fixture.RoomA1.RoomInstanceId;
    });
    CheckMutation(TEXT("Placed room omitted from the manifest"), TEXT("RoomIdentity"), TEXT("missing from the layout"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.Layout->Rooms.Remove(&Fixture.RoomA2);
    });
    CheckMutation(TEXT("Missing wall cap"), TEXT("OpeningBinding"), TEXT("Test.A2/West"), [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.Layout->WallCaps.RemoveAt(1);
    });
    CheckMutation(TEXT("Two connections reuse the same gate"), TEXT("InsertBinding"), TEXT("Test.Gate"),
        [](FTurnedConnectionFixture& Fixture)
    {
        auto& StraightPair = Fixture.Layout->Connections[0];
        StraightPair.InsertKind = EInsert::Gate;
        StraightPair.InsertActor = Fixture.Gate;
        Fixture.RoomA1.CombatRoom->Neighbors[0].Door = Fixture.Gate;
        Fixture.RoomB1.CombatRoom->Neighbors[0].Door = Fixture.Gate;
    });
    CheckMutation(TEXT("Asymmetric combat neighbors"), TEXT("CombatNeighbors"), TEXT("Test.A1"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomA1.CombatRoom->Neighbors.Reset();
    });
    CheckMutation(TEXT("Undeclared combat neighbors"), TEXT("CombatNeighbors"), TEXT("Test.A1"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomA1.CombatRoom->Neighbors.Add({Fixture.RoomA2.CombatRoom.Get(), nullptr});
        Fixture.RoomA2.CombatRoom->Neighbors.Add({Fixture.RoomA1.CombatRoom.Get(), nullptr});
    });
    CheckMutation(TEXT("Gate is absent from one reciprocal link"), TEXT("CombatNeighbors"), TEXT("Test.A2"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomA2.CombatRoom->Neighbors[0].Door = nullptr;
    });
    CheckMutation(TEXT("Entry marker faces outward"), TEXT("EntryMarker"), TEXT("Test.A1/East"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomA1.Openings[0].EntryTransformLocal.SetRotation(FQuat::Identity);
    });
    CheckMutation(TEXT("One-way opening connected to a bidirectional arch"), TEXT("JoinCompatibility"), TEXT("Test.Arch"),
        [](FTurnedConnectionFixture& Fixture)
    {
        Fixture.RoomA1.Openings[0].bAllowsExit = false;
    });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRoomConnectionLoopTest,
    "GirlSavior.Expeditions.RoomConnections.OverlapAndLoopClosure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRoomConnectionLoopTest::RunTest(const FString& Parameters)
{
    FRoomConnectionFixture Fixture;
    const double RoomSpanCm = 4 * GridStepCm;
    auto& RoomA = Fixture.AddRoom(TEXT("Loop.A"), TEXT("Loop.A.Template"), {4, 4},
        FVector::ZeroVector, 0, {ESide::East, ESide::North});
    auto& RoomB = Fixture.AddRoom(TEXT("Loop.B"), TEXT("Loop.B.Template"), {4, 4},
        FVector(RoomSpanCm, 0, 0), 0, {ESide::West, ESide::North});
    auto& RoomC = Fixture.AddRoom(TEXT("Loop.C"), TEXT("Loop.C.Template"), {4, 4},
        FVector(RoomSpanCm, RoomSpanCm, 0), 0, {ESide::South, ESide::West});
    auto& RoomD = Fixture.AddRoom(TEXT("Loop.D"), TEXT("Loop.D.Template"), {4, 4},
        FVector(0, RoomSpanCm, 0), 0, {ESide::East, ESide::South});
    auto& UnlinkedRoom = Fixture.AddRoom(TEXT("Loop.Unlinked"), TEXT("Loop.Unlinked.Template"), {4, 4},
        FVector(2 * RoomSpanCm, RoomSpanCm, 0), 0, {ESide::West});
    AddAllowedOpeningSet(RoomA, {ESide::North, ESide::East});
    AddAllowedOpeningSet(RoomB, {ESide::North, ESide::West});
    AddAllowedOpeningSet(RoomC, {ESide::West, ESide::South});
    AddAllowedOpeningSet(RoomD, {ESide::South, ESide::East});
    AddAllowedOpeningSet(UnlinkedRoom, {});
    Fixture.AddPair(TEXT("Loop.AB"), RoomA, ESide::East, RoomB, ESide::West);
    Fixture.AddPair(TEXT("Loop.BC"), RoomB, ESide::North, RoomC, ESide::South);
    Fixture.AddPair(TEXT("Loop.CD"), RoomC, ESide::West, RoomD, ESide::East);
    Fixture.AddPair(TEXT("Loop.DA"), RoomD, ESide::South, RoomA, ESide::North);
    Fixture.AddWallCap(UnlinkedRoom, ESide::West);
    if (!ExpectValidLayout(*this, TEXT("Closed loop and edge/corner contact without an implicit link"), *Fixture.Layout))
    {
        return false;
    }

    RoomD.FootprintInGridSteps = {6, 4};
    RoomD.SetActorLocation(FVector(-GridStepCm, RoomSpanCm, 0));
    RoomD.Openings[0].EntryTransformLocal = MakeEntryTransform(ESide::East, RoomD.FootprintInGridSteps);
    const TArray<FString> ClosureErrors = ExpectInvalidLayout(*this, TEXT("Closing threshold misses by one grid step"),
        *Fixture.Layout, TEXT("JoinThreshold"), TEXT("Loop.DA"));
    TestEqual(TEXT("Only the loop-closing connection is invalid"), ClosureErrors.Num(), 1);

    RoomD.FootprintInGridSteps = {4, 4};
    RoomD.SetActorLocation(FVector(0, RoomSpanCm, 0));
    RoomD.Openings[0].EntryTransformLocal = MakeEntryTransform(ESide::East, RoomD.FootprintInGridSteps);
    if (!ExpectValidLayout(*this, TEXT("Restored loop with edge-only contact for the unlinked room"), *Fixture.Layout))
    {
        return false;
    }

    UnlinkedRoom.AddActorWorldOffset(FVector(-GridStepCm, 0, 0));
    const TArray<FString> OverlapErrors = ExpectInvalidLayout(*this, TEXT("Unlinked rooms still reject positive-area overlap"),
        *Fixture.Layout, TEXT("RoomOverlap"), TEXT("Loop.Unlinked"));
    TestEqual(TEXT("Only one overlapping footprint pair is reported"), OverlapErrors.Num(), 1);
    TestTrue(TEXT("The overlap diagnostic identifies both rooms"), OverlapErrors.ContainsByPredicate([](const FString& Error)
    {
        return Error.Contains(TEXT("Loop.C")) && Error.Contains(TEXT("Loop.Unlinked"));
    }));
    return true;
}
}

#endif
