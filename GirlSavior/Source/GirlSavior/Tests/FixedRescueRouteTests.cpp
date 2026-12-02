#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Rooms/GirlSaviorFixedRescueRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Misc/AutomationTest.h"

namespace GirlSavior::FixedRescueRouteTests
{
using ESide = EGirlSaviorRoomSide;
using EInsert = EGirlSaviorRoomInsert;
using ERule = EGirlSaviorExpeditionRoomRule;
using EPointKind = EGirlSaviorExpeditionInteractionKind;
using ETopology = EGirlSaviorExpeditionRouteTopology;

constexpr double RoomSpanCm = 800.0;
constexpr double RoomHalfSpanCm = RoomSpanCm / 2.0;
constexpr double InwardDepthCm = 200.0;
constexpr double EntryHeightCm = 88.0;
const FName FinalGateId(TEXT("Fixed.ArenaToFinal"));
const FName QuietToApproachId(TEXT("Fixed.QuietToApproach"));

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

FTransform MakeEntryTransform(ESide Side)
{
    const double EntryOffsetCm = RoomHalfSpanCm - InwardDepthCm;
    switch (Side)
    {
    case ESide::East: return FTransform(FRotator(0, 180, 0), FVector(EntryOffsetCm, 0, EntryHeightCm));
    case ESide::North: return FTransform(FRotator(0, 270, 0), FVector(0, EntryOffsetCm, EntryHeightCm));
    case ESide::West: return FTransform(FRotator::ZeroRotator, FVector(-EntryOffsetCm, 0, EntryHeightCm));
    case ESide::South: return FTransform(FRotator(0, 90, 0), FVector(0, -EntryOffsetCm, EntryHeightCm));
    }
    return FTransform::Identity;
}

struct FFixedRescueFixture
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    AGirlSaviorRoomConnectionLayout* Layout = World->SpawnActor<AGirlSaviorRoomConnectionLayout>();
    AGirlSaviorCombatEncounter* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    AGirlSaviorExpeditionRoute* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    FGirlSaviorExpeditionSpec Spec;
    AGirlSaviorExpeditionRoomModule* Entry = nullptr;
    AGirlSaviorExpeditionRoomModule* Early = nullptr;
    AGirlSaviorExpeditionRoomModule* Fork = nullptr;
    AGirlSaviorExpeditionRoomModule* Quiet = nullptr;
    AGirlSaviorExpeditionRoomModule* Risk = nullptr;
    AGirlSaviorExpeditionRoomModule* Approach = nullptr;
    AGirlSaviorExpeditionRoomModule* Arena = nullptr;
    AGirlSaviorExpeditionRoomModule* FinalRoom = nullptr;
    AGirlSaviorCombatDoor* FinalGate = nullptr;

    FFixedRescueFixture()
    {
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        Layout->Standard = NewObject<UGirlSaviorRoomConnectionStandard>(Layout);
        Spec.Mode = EGirlSaviorExpeditionMode::HeroineRescue;
        Spec.RouteTopology = ETopology::FixedTwoBranchRescue;
        Spec.MissionId = Route->MissionId = TEXT("Rescue.FixedFixture");
        Spec.RescuedHeroineId = TEXT("Liora");
        Spec.EnemyRoles = {EGirlSaviorEnemyRole::Pursuer};

        Entry = AddRoom(TEXT("Fixed.Entry"), -2, 0, {ESide::East});
        Early = AddRoom(TEXT("Fixed.Early"), -1, 0, {ESide::West, ESide::East});
        Fork = AddRoom(TEXT("Fixed.Fork"), 0, 0, {ESide::West, ESide::East, ESide::North});
        Quiet = AddRoom(TEXT("Fixed.Quiet"), 1, 0, {ESide::West, ESide::North});
        Risk = AddRoom(TEXT("Fixed.Risk"), 0, 1, {ESide::South, ESide::East});
        Approach = AddRoom(TEXT("Fixed.Approach"), 1, 1, {ESide::South, ESide::West, ESide::East});
        Arena = AddRoom(TEXT("Fixed.Arena"), 2, 1, {ESide::West, ESide::South}, ERule::EvacuateHeroine);
        FinalRoom = AddRoom(TEXT("Fixed.Final"), 2, 0, {ESide::North}, ERule::RewardRoom);

        auto& Bindings = Route->FixedRescueRoute;
        Bindings.Layout = Layout;
        Bindings.EntryRoomId = Entry->RoomInstanceId;
        Bindings.EarlyExitRoomId = Early->RoomInstanceId;
        Bindings.ForkRoomId = Fork->RoomInstanceId;
        Bindings.QuietBranchRoomId = Quiet->RoomInstanceId;
        Bindings.RiskBranchRoomId = Risk->RoomInstanceId;
        Bindings.ApproachRoomId = Approach->RoomInstanceId;
        Bindings.FinalGateConnectionId = FinalGateId;

        FinalGate = World->SpawnActor<AGirlSaviorCombatDoor>(
            FVector(2 * RoomSpanCm, RoomHalfSpanCm, 150), FRotator(0, 90, 0));
        FinalGate->Bounds->SetBoxExtent(FVector(30, 175, 155));
        FinalGate->bStartsOpen = false;
        FinalGate->SetOpen(false);

        AddConnection(TEXT("Fixed.EntryToEarly"), *Entry, ESide::East, *Early, ESide::West);
        AddConnection(TEXT("Fixed.EarlyToFork"), *Early, ESide::East, *Fork, ESide::West);
        AddConnection(TEXT("Fixed.ForkToQuiet"), *Fork, ESide::East, *Quiet, ESide::West);
        AddConnection(TEXT("Fixed.ForkToRisk"), *Fork, ESide::North, *Risk, ESide::South);
        AddConnection(QuietToApproachId, *Quiet, ESide::North, *Approach, ESide::South);
        AddConnection(TEXT("Fixed.RiskToApproach"), *Risk, ESide::East, *Approach, ESide::West);
        AddConnection(TEXT("Fixed.ApproachToArena"), *Approach, ESide::East, *Arena, ESide::West);
        AddConnection(FinalGateId, *Arena, ESide::South, *FinalRoom, ESide::North, FinalGate);

        Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(Entry->GetActorLocation(), FRotator::ZeroRotator);
        Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(50));
        Route->EarlyExtraction = SpawnPoint(EPointKind::EarlyExtraction, TEXT("Fixed.EarlyExit"), *Early);
        Route->FinalExtraction = SpawnPoint(EPointKind::FinalExtraction, TEXT("Fixed.FinalExit"), *FinalRoom);
        Route->RescuePortal = SpawnPoint(EPointKind::RescuePortal, TEXT("Fixed.Portal"), *Arena);

        const FVector ArenaCenter = Arena->GetActorLocation();
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(ArenaCenter + FVector(100, 0, 88), FRotator::ZeroRotator);
        Enemy->FixtureRoomBounds = World->SpawnActor<ATriggerBox>(ArenaCenter, FRotator::ZeroRotator);
        CastChecked<UBoxComponent>(Enemy->FixtureRoomBounds->GetCollisionComponent())->SetBoxExtent(FVector(300, 300, 150));
        Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(World);
        Enemy->Definition->Role = EGirlSaviorEnemyRole::Pursuer;
        Encounter->PlacedEnemies = {Enemy};
    }

    ~FFixedRescueFixture()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }

    AGirlSaviorExpeditionRoomModule* AddRoom(FName RoomId, int32 Column, int32 Row, const TArray<ESide>& Sides,
        ERule Rule = ERule::PassThrough)
    {
        const FVector FloorCenterCm(Column * RoomSpanCm, Row * RoomSpanCm, 0);
        auto* Module = World->SpawnActor<AGirlSaviorExpeditionRoomModule>(FloorCenterCm, FRotator::ZeroRotator);
        Module->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        Module->RoomInstanceId = RoomId;
        Module->TemplateId = RoomId;
        Module->FootprintInGridSteps = {4, 4};
        Module->AllowedYawQuarterTurns = {0};
        Module->CombatRoom = World->SpawnActor<AGirlSaviorCombatRoom>(FloorCenterCm, FRotator::ZeroRotator);
        Module->CombatRoom->RoomId = RoomId;
        Module->CombatRoom->Volume->SetBoxExtent(FVector(RoomHalfSpanCm, RoomHalfSpanCm, 150));
        Module->AllowedActiveOpeningSets.AddDefaulted();
        for (const ESide Side : Sides)
        {
            AddOpening(*Module, Side);
        }
        Layout->Rooms.Add(Module);
        Encounter->Rooms.Add(Module->CombatRoom);
        Spec.Rooms.Add({RoomId, Rule});
        return Module;
    }

    void AddOpening(AGirlSaviorExpeditionRoomModule& Room, ESide Side)
    {
        auto& Opening = Room.Openings.AddDefaulted_GetRef();
        Opening.OpeningId = GetOpeningId(Side);
        Opening.Side = Side;
        Opening.FormatId = Layout->Standard->FormatId;
        Opening.AllowedInserts = {EInsert::Arch, EInsert::Gate, EInsert::Wall};
        Opening.EntryTransformLocal = MakeEntryTransform(Side);
        Room.AllowedActiveOpeningSets[0].OpeningIds.Add(Opening.OpeningId);
    }

    FGirlSaviorRoomConnection& FindConnection(FName ConnectionId)
    {
        auto* Connection = Layout->Connections.FindByPredicate([ConnectionId](const FGirlSaviorRoomConnection& Candidate)
        {
            return Candidate.ConnectionId == ConnectionId;
        });
        check(Connection);
        return *Connection;
    }

    FGirlSaviorRoomLink& FindNeighbor(const AGirlSaviorExpeditionRoomModule& From,
        const AGirlSaviorExpeditionRoomModule& To)
    {
        auto* Neighbor = From.CombatRoom->Neighbors.FindByPredicate([&To](const FGirlSaviorRoomLink& Candidate)
        {
            return Candidate.Room == To.CombatRoom;
        });
        check(Neighbor);
        return *Neighbor;
    }

    void AddConnection(FName ConnectionId, AGirlSaviorExpeditionRoomModule& First, ESide FirstSide,
        AGirlSaviorExpeditionRoomModule& Second, ESide SecondSide, AGirlSaviorCombatDoor* Door = nullptr)
    {
        auto& Connection = Layout->Connections.AddDefaulted_GetRef();
        Connection.ConnectionId = ConnectionId;
        Connection.First = {First.RoomInstanceId, GetOpeningId(FirstSide)};
        Connection.Second = {Second.RoomInstanceId, GetOpeningId(SecondSide)};
        Connection.InsertKind = Door ? EInsert::Gate : EInsert::Arch;
        Connection.InsertActor = Door ? Door : World->SpawnActor<AActor>();
        First.CombatRoom->Neighbors.Add({Second.CombatRoom.Get(), Door});
        Second.CombatRoom->Neighbors.Add({First.CombatRoom.Get(), Door});
    }

    AGirlSaviorExpeditionInteractionPoint* SpawnPoint(EPointKind Kind, FName SourceId,
        const AGirlSaviorExpeditionRoomModule& Room)
    {
        auto* Point = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(
            Room.GetActorLocation() + FVector(0, 0, EntryHeightCm), FRotator::ZeroRotator);
        Point->InteractionKind = Kind;
        Point->SourceId = SourceId;
        Point->InteractionVolume->SetBoxExtent(FVector(40, 40, 55));
        return Point;
    }
};

bool ExpectValidManifest(FAutomationTestBase& Test, const TCHAR* Description, const FFixedRescueFixture& Fixture)
{
    TArray<FString> Errors;
    const bool bValid = ValidateRoomConnectionLayout(*Fixture.Layout, Errors);
    return Test.TestTrue(FString::Printf(TEXT("%s passes the Step 12 validator [%s]"), Description,
        *FString::Join(Errors, TEXT(" | "))), bValid && Errors.IsEmpty());
}

bool ExpectValidBind(FAutomationTestBase& Test, const TCHAR* Description, const FFixedRescueFixture& Fixture)
{
    FText Error;
    const bool bBound = Fixture.Route->BindRoute(*Fixture.Encounter, Fixture.Spec, nullptr, false, Error);
    return Test.TestTrue(FString::Printf(TEXT("%s binds without a diagnostic [%s]"), Description, *Error.ToString()),
        bBound && Error.IsEmpty());
}

bool CanReachThroughOpenLinks(const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Target,
    const AGirlSaviorCombatRoom* ExcludedRoom = nullptr)
{
    TArray<const AGirlSaviorCombatRoom*> PendingRooms{&Start};
    TSet<const AGirlSaviorCombatRoom*> VisitedRooms{&Start};
    while (!PendingRooms.IsEmpty())
    {
        const AGirlSaviorCombatRoom* Room = PendingRooms.Pop(EAllowShrinking::No);
        if (Room == &Target)
        {
            return true;
        }
        for (const FGirlSaviorRoomLink& Link : Room->Neighbors)
        {
            const AGirlSaviorCombatRoom* Neighbor = Link.Room.Get();
            if (Neighbor && Neighbor != ExcludedRoom && !VisitedRooms.Contains(Neighbor) && Room->HasOpenLinkTo(*Neighbor))
            {
                VisitedRooms.Add(Neighbor);
                PendingRooms.Add(Neighbor);
            }
        }
    }
    return false;
}

void ExpectRejectedBind(FAutomationTestBase& Test, const TCHAR* Description, const FFixedRescueFixture& Fixture,
    const TCHAR* ExpectedRule = nullptr)
{
    FText Error;
    const bool bBound = Fixture.Route->BindRoute(*Fixture.Encounter, Fixture.Spec, nullptr, false, Error);
    Test.TestFalse(FString::Printf(TEXT("%s is rejected [%s]"), Description, *Error.ToString()), bBound);
    Test.TestFalse(FString::Printf(TEXT("%s reports the reason for rejection"), Description), Error.IsEmpty());
    if (ExpectedRule)
    {
        Test.TestTrue(FString::Printf(TEXT("%s reports %s [%s]"), Description, ExpectedRule, *Error.ToString()),
            Error.ToString().Contains(ExpectedRule, ESearchCase::CaseSensitive));
    }
    Test.TestNull(FString::Printf(TEXT("%s leaves the route without an encounter"), Description),
        Fixture.Route->GetBoundEncounter());
    Test.TestNull(FString::Printf(TEXT("%s leaves the entry unset"), Description), Fixture.Route->GetEntryRoom());
    Test.TestTrue(FString::Printf(TEXT("%s leaves the rescue phase unset"), Description),
        Fixture.Route->GetRescuePhase() == EGirlSaviorRescuePhase::None);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFixedRescueAdmitsDiamondTest,
    "GirlSavior.Expeditions.Rescue.FixedRoute.AdmitsDiamond",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFixedRescueAdmitsDiamondTest::RunTest(const FString& Parameters)
{
    FFixedRescueFixture Fixture;
    Fixture.Spec.Rooms.Swap(0, 6);
    Fixture.Spec.Rooms.Swap(3, 7);
    Fixture.Encounter->Rooms.Swap(0, 7);
    Fixture.Encounter->Rooms.Swap(1, 5);
    if (!ExpectValidManifest(*this, TEXT("The unordered diamond"), Fixture)
        || !ExpectValidBind(*this, TEXT("The unordered diamond"), Fixture))
    {
        return false;
    }
    TestEqual(TEXT("The binder associates the current encounter"), Fixture.Route->GetBoundEncounter(), Fixture.Encounter);
    TestEqual(TEXT("The binder takes the named entry instead of row zero"), Fixture.Route->GetEntryRoom(),
        Fixture.Entry->CombatRoom.Get());
    TestTrue(TEXT("The binder takes the arena from the evacuation rule"),
        Fixture.Route->GetRescueRoom() == Fixture.Arena->CombatRoom);
    TestTrue(TEXT("The resolved route enters AwaitingActivation"),
        Fixture.Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingActivation);

    FGirlSaviorResolvedFixedRescueRoute Resolved;
    FText ResolveError;
    const bool bResolved = TryResolveFixedRescueRoute(Fixture.Spec, Fixture.Route->FixedRescueRoute, *Fixture.Encounter,
        Resolved, ResolveError);
    if (!TestTrue(FString::Printf(TEXT("Saved-map admission resolves the same diamond [%s]"), *ResolveError.ToString()), bResolved))
    {
        return false;
    }
    TestEqual(TEXT("The named early exit resolves separately from the entry"), Resolved.EarlyExitRoom, Fixture.Early->CombatRoom.Get());
    TestEqual(TEXT("The reward rule resolves the final room"), Resolved.FinalRoom, Fixture.FinalRoom->CombatRoom.Get());
    TestEqual(TEXT("The final connection resolves the shared gate"), Resolved.FinalGate, Fixture.FinalGate);
    TestFalse(TEXT("Binding leaves the final gate closed"), Fixture.FinalGate->IsOpen());
    TestEqual(TEXT("The final room has just one neighbor"), Fixture.FinalRoom->CombatRoom->Neighbors.Num(), 1);
    TestTrue(TEXT("That neighbor is the arena"), Fixture.FinalRoom->CombatRoom->IsAdjacentTo(*Fixture.Arena->CombatRoom));
    TestFalse(TEXT("There is no open link through the pending final gate"),
        Fixture.Arena->CombatRoom->HasOpenLinkTo(*Fixture.FinalRoom->CombatRoom));
    TestTrue(TEXT("The quiet branch has open links back to the fork and forward to the approach"),
        Fixture.Quiet->CombatRoom->HasOpenLinkTo(*Fixture.Fork->CombatRoom)
        && Fixture.Quiet->CombatRoom->HasOpenLinkTo(*Fixture.Approach->CombatRoom));
    TestTrue(TEXT("The risky branch has open links back to the fork and forward to the approach"),
        Fixture.Risk->CombatRoom->HasOpenLinkTo(*Fixture.Fork->CombatRoom)
        && Fixture.Risk->CombatRoom->HasOpenLinkTo(*Fixture.Approach->CombatRoom));
    TestTrue(TEXT("Closing the forward gate leaves a retreat through the quiet branch alone"),
        CanReachThroughOpenLinks(*Resolved.RescueRoom, *Resolved.EarlyExitRoom, Fixture.Risk->CombatRoom.Get()));
    TestTrue(TEXT("Closing the forward gate leaves a retreat through the risky branch alone"),
        CanReachThroughOpenLinks(*Resolved.RescueRoom, *Resolved.EarlyExitRoom, Fixture.Quiet->CombatRoom.Get()));
    TestFalse(TEXT("The final room is unreachable while the gate is closed"),
        CanReachThroughOpenLinks(*Resolved.EntryRoom, *Resolved.FinalRoom));
    Fixture.FinalGate->SetOpen(true);
    TestTrue(TEXT("The final room becomes reachable through the shared gate"),
        CanReachThroughOpenLinks(*Resolved.RescueRoom, *Resolved.FinalRoom));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFixedRescueInvalidBindingsTest,
    "GirlSavior.Expeditions.Rescue.FixedRoute.RejectsInvalidBindings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFixedRescueInvalidBindingsTest::RunTest(const FString& Parameters)
{
    const auto CheckMutation = [this](const TCHAR* Description, auto Mutate, const TCHAR* ExpectedRule = nullptr)
    {
        FFixedRescueFixture Fixture;
        Mutate(Fixture);
        ExpectRejectedBind(*this, Description, Fixture, ExpectedRule);
    };

    CheckMutation(TEXT("Missing layout"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Route->FixedRescueRoute.Layout = nullptr;
    }, TEXT("FixedRouteBinding"));
    CheckMutation(TEXT("Unknown fork ID"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Route->FixedRescueRoute.ForkRoomId = TEXT("Fixed.UnknownFork");
    }, TEXT("Fixed.UnknownFork"));
    CheckMutation(TEXT("Mismatched trusted room ID"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Spec.Rooms[0].RoomId = TEXT("Fixed.OtherEntry");
    }, TEXT("Fixed.OtherEntry"));
    CheckMutation(TEXT("Missing final gate connection"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Route->FixedRescueRoute.FinalGateConnectionId = NAME_None;
    }, TEXT("FixedRouteGate"));
    CheckMutation(TEXT("Fixed rescue used with Combat Clear"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Spec.Mode = EGirlSaviorExpeditionMode::CombatClear;
    });
    CheckMutation(TEXT("Asymmetric combat neighbors"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Quiet->CombatRoom->Neighbors.RemoveAll([&Fixture](const FGirlSaviorRoomLink& Link)
        {
            return Link.Room == Fixture.Fork->CombatRoom;
        });
    }, TEXT("CombatNeighbors"));
    CheckMutation(TEXT("The final combat link uses a different door than the manifest"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.FindNeighbor(*Fixture.Arena, *Fixture.FinalRoom).Door =
            Fixture.World->SpawnActor<AGirlSaviorCombatDoor>();
    }, TEXT("CombatNeighbors"));
    CheckMutation(TEXT("The final gate is authored open"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.FinalGate->bStartsOpen = true;
    }, TEXT("FixedRouteGate"));
    CheckMutation(TEXT("The final gate is currently open"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.FinalGate->SetOpen(true);
    }, TEXT("FixedRouteGate"));
    CheckMutation(TEXT("The final gate ignores pawns"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.FinalGate->Bounds->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    }, TEXT("FixedRouteGate"));
    CheckMutation(TEXT("The configured final gate blocker is unregistered"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.FinalGate->Bounds->UnregisterComponent();
    }, TEXT("FixedRouteGate"));
    CheckMutation(TEXT("A positive gate box covers only part of the threshold"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.FinalGate->Bounds->SetBoxExtent(FVector(30, 150, 155));
    }, TEXT("FixedRouteGate"));
    CheckMutation(TEXT("The final gate box extends outside its reserved depth"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.FinalGate->Bounds->SetBoxExtent(FVector(500, 175, 155));
    }, TEXT("FixedRouteGate"));
    CheckMutation(TEXT("The early extraction is in the entry room"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Route->EarlyExtraction->SetActorLocation(Fixture.Entry->GetActorLocation() + FVector(100, 0, EntryHeightCm));
    });
    CheckMutation(TEXT("The final extraction is in the approach room"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Route->FinalExtraction->SetActorLocation(Fixture.Approach->GetActorLocation() + FVector(0, 0, EntryHeightCm));
    });
    CheckMutation(TEXT("The portal anchor is inside the arena but its volume crosses the wall"), [](FFixedRescueFixture& Fixture)
    {
        Fixture.Route->RescuePortal->SetActorLocation(Fixture.Arena->GetActorLocation()
            + FVector(RoomHalfSpanCm - 10, 0, EntryHeightCm));
    });
    {
        FFixedRescueFixture Fixture;
        const FFixedRescueFixture ForeignFixture;
        Fixture.Route->FixedRescueRoute.Layout = ForeignFixture.Layout;
        ExpectRejectedBind(*this, TEXT("A valid manifest from another world"), Fixture, TEXT("FixedRouteBinding"));
    }
    {
        FFixedRescueFixture Fixture;
        Fixture.Spec.Rooms[1].Rule = ERule::EvacuateHeroine;
        FGirlSaviorResolvedFixedRescueRoute Resolved;
        Resolved.FinalGate = Fixture.FinalGate;
        FText Error;
        TestFalse(TEXT("Direct map validation rejects two evacuation rules"),
            TryResolveFixedRescueRoute(Fixture.Spec, Fixture.Route->FixedRescueRoute, *Fixture.Encounter, Resolved, Error));
        TestFalse(TEXT("Direct map validation reports the invalid room rules"), Error.IsEmpty());
        TestNull(TEXT("Direct map validation clears previously resolved actors on failure"), Resolved.FinalGate);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFixedRescueBrokenRetreatTest,
    "GirlSavior.Expeditions.Rescue.FixedRoute.RejectsBrokenRetreatAndBypass",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFixedRescueBrokenRetreatTest::RunTest(const FString& Parameters)
{
    {
        FFixedRescueFixture Fixture;
        if (!ExpectValidManifest(*this, TEXT("The retreat control"), Fixture)
            || !ExpectValidBind(*this, TEXT("The retreat control"), Fixture))
        {
            return false;
        }
    }
    {
        FFixedRescueFixture Fixture;
        auto* Opening = Fixture.Quiet->Openings.FindByPredicate([](const FGirlSaviorRoomOpening& Candidate)
        {
            return Candidate.Side == ESide::North;
        });
        check(Opening);
        Opening->bAllowsEntry = false;
        ExpectRejectedBind(*this, TEXT("The quiet branch cannot be entered on retreat from the approach"), Fixture,
            TEXT("JoinCompatibility"));
    }
    {
        FFixedRescueFixture Fixture;
        Fixture.AddOpening(*Fixture.Quiet, ESide::East);
        Fixture.AddOpening(*Fixture.FinalRoom, ESide::West);
        Fixture.AddConnection(TEXT("Fixed.QuietToFinalBypass"), *Fixture.Quiet, ESide::East, *Fixture.FinalRoom, ESide::West);
        ExpectValidManifest(*this, TEXT("The extra arch around the final gate"), Fixture);
        ExpectRejectedBind(*this, TEXT("An open path reaches the final room before evacuation"), Fixture, TEXT("FixedRouteGraph"));
    }
    {
        FFixedRescueFixture Fixture;
        auto* Door = Fixture.World->SpawnActor<AGirlSaviorCombatDoor>(
            FVector(RoomSpanCm, RoomHalfSpanCm, 150), FRotator(0, 90, 0));
        Door->bStartsOpen = false;
        Door->SetOpen(false);
        auto& Connection = Fixture.FindConnection(QuietToApproachId);
        Connection.InsertKind = EInsert::Gate;
        Connection.InsertActor = Door;
        Fixture.FindNeighbor(*Fixture.Quiet, *Fixture.Approach).Door = Door;
        Fixture.FindNeighbor(*Fixture.Approach, *Fixture.Quiet).Door = Door;
        ExpectValidManifest(*this, TEXT("The shared closed gate on the retreat"), Fixture);
        ExpectRejectedBind(*this, TEXT("The quiet retreat has a second closed gate"), Fixture, TEXT("FixedRouteGate"));
    }
    {
        FFixedRescueFixture Fixture;
        Fixture.FinalGate->Bounds->SetBoxExtent(FVector(30, 2000, 155));
        ExpectValidManifest(*this, TEXT("A final gate with an oversized blocker"), Fixture);
        ExpectRejectedBind(*this, TEXT("The final gate box extends sideways across both retreat paths"), Fixture,
            TEXT("FixedRouteGate"));
    }
    {
        FFixedRescueFixture Fixture;
        const FVector EntryCenterCm = Fixture.Entry->GetActorLocation();
        const FVector EarlyCenterCm = Fixture.Early->GetActorLocation();
        Fixture.Entry->SetActorLocation(EarlyCenterCm);
        Fixture.Entry->CombatRoom->SetActorLocation(EarlyCenterCm);
        Fixture.Early->SetActorLocation(EntryCenterCm);
        Fixture.Early->CombatRoom->SetActorLocation(EntryCenterCm);
        Fixture.Route->EarlyExtraction->SetActorLocation(EntryCenterCm + FVector(0, 0, EntryHeightCm));
        Fixture.Encounter->SafeArea->SetActorLocation(EarlyCenterCm);

        Fixture.Layout->Connections.RemoveAll([](const FGirlSaviorRoomConnection& Connection)
        {
            return Connection.ConnectionId == TEXT("Fixed.EntryToEarly") || Connection.ConnectionId == TEXT("Fixed.EarlyToFork");
        });
        Fixture.Entry->CombatRoom->Neighbors.Reset();
        Fixture.Early->CombatRoom->Neighbors.Reset();
        Fixture.Fork->CombatRoom->Neighbors.RemoveAll([&Fixture](const FGirlSaviorRoomLink& Link)
        {
            return Link.Room == Fixture.Early->CombatRoom;
        });
        Fixture.Early->Openings.RemoveAll([](const FGirlSaviorRoomOpening& Opening) { return Opening.Side == ESide::West; });
        Fixture.Early->AllowedActiveOpeningSets[0].OpeningIds.Remove(GetOpeningId(ESide::West));
        Fixture.AddOpening(*Fixture.Entry, ESide::West);
        Fixture.AddConnection(TEXT("Fixed.EntryToEarlyDetour"), *Fixture.Entry, ESide::West, *Fixture.Early, ESide::East);
        Fixture.AddConnection(TEXT("Fixed.EntryToForkBypass"), *Fixture.Entry, ESide::East, *Fixture.Fork, ESide::West);
        ExpectValidManifest(*this, TEXT("The entry-to-fork path with an early-exit detour"), Fixture);
        ExpectRejectedBind(*this, TEXT("The entry-to-fork path bypasses the early-exit room"), Fixture, TEXT("FixedRouteGraph"));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFixedRescueLinearAdmissionTest,
    "GirlSavior.Expeditions.Rescue.FixedRoute.PreservesLinearAdmission",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFixedRescueLinearAdmissionTest::RunTest(const FString& Parameters)
{
    FFixedRescueFixture Fixture;
    auto* Definition = NewObject<UGirlSaviorExpeditionDefinition>(Fixture.World);
    Definition->Mode = Fixture.Spec.Mode;
    Definition->MissionId = Fixture.Spec.MissionId;
    Definition->RescuedHeroineId = Fixture.Spec.RescuedHeroineId;
    Definition->EnemyRoles = Fixture.Spec.EnemyRoles;
    Definition->Rooms = {
        {Fixture.Approach->RoomInstanceId, ERule::PassThrough},
        {Fixture.Arena->RoomInstanceId, ERule::EvacuateHeroine},
        {Fixture.FinalRoom->RoomInstanceId, ERule::PassThrough}};
    Fixture.Spec = Definition->MakeSpec();
    TestTrue(TEXT("A definition with no authored topology resolves to Linear"), Fixture.Spec.RouteTopology == ETopology::Linear);
    Fixture.Encounter->Rooms = {Fixture.FinalRoom->CombatRoom.Get(), Fixture.Approach->CombatRoom.Get(),
        Fixture.Arena->CombatRoom.Get()};
    Fixture.Approach->CombatRoom->Neighbors = {{Fixture.Arena->CombatRoom.Get(), nullptr}};
    Fixture.Route->EarlyExtraction->SetActorLocation(Fixture.Approach->GetActorLocation() + FVector(0, 0, EntryHeightCm));
    Fixture.Spec.Rooms.Swap(0, 1);
    ExpectRejectedBind(*this, TEXT("Evacuation before the approach in a linear definition"), Fixture);
    Fixture.Spec.Rooms.Swap(0, 1);
    if (ExpectValidBind(*this, TEXT("The three-room linear rescue"), Fixture))
    {
        TestEqual(TEXT("The linear route still uses the first definition row for entry"), Fixture.Route->GetEntryRoom(),
            Fixture.Approach->CombatRoom.Get());
    }

    Definition->RouteTopology = ETopology::FixedTwoBranchRescue;
    TestTrue(TEXT("MakeSpec copies an explicitly authored fixed topology"),
        Definition->MakeSpec().RouteTopology == ETopology::FixedTwoBranchRescue);

    const auto* SavedWeaponDefinition = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_SupplyVault.DA_Expedition_SupplyVault"));
    if (!TestNotNull(TEXT("The existing weapon expedition definition is available"), SavedWeaponDefinition))
    {
        return false;
    }
    FGirlSaviorExpeditionLaunch Launch;
    Launch.MissionSpec = SavedWeaponDefinition->MakeSpec();
    Launch.MissionId = Launch.MissionSpec.MissionId;
    Launch.ExpeditionMap = Launch.MissionSpec.DestinationMap;
    Launch.CampMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/TestMaps/FixedTestCamp.FixedTestCamp")));
    Launch.WeaponTable = NewObject<UDataTable>(Fixture.World);
    FText Error;
    const bool bValidLaunch = Launch.ValidateMission(Error);
    TestTrue(FString::Printf(TEXT("The existing linear weapon launch is valid [%s]"), *Error.ToString()), bValidLaunch);
    TestTrue(TEXT("The saved definition resolves to Linear"), Launch.MissionSpec.RouteTopology == ETopology::Linear);
    Launch.MissionSpec.RouteTopology = ETopology::FixedTwoBranchRescue;
    TestFalse(TEXT("The unchanged weapon launch rejects an unsupported fixed rescue topology"), Launch.ValidateMission(Error));
    TestFalse(TEXT("Unsupported launch topology reports an error"), Error.IsEmpty());
    return true;
}
}

#endif
