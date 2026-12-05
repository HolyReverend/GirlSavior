#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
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
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Rooms/GirlSaviorFixedRescueRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorFixedResourceGatheringRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Misc/AutomationTest.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFixedRescueDirectionalCheckpointTest,
    "GirlSavior.ExpeditionCheckpoints.FixedRescue.DirectionalGateRestore",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFixedRescueDirectionalCheckpointTest::RunTest(const FString& Parameters)
{
    using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;
    FFixedRescueFixture Fixture;
    const auto* SavedRescue = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora.DA_Expedition_RescueLiora"));
    if (!TestNotNull(TEXT("Saved Liora loot settings"), SavedRescue)
        || !ExpectValidBind(*this, TEXT("The directional checkpoint fixture"), Fixture))
    {
        return false;
    }

    auto* Floor = Fixture.World->SpawnActor<AActor>();
    auto* FloorBounds = NewObject<UBoxComponent>(Floor);
    Floor->SetRootComponent(FloorBounds);
    FloorBounds->InitBoxExtent(FVector(3000, 2000, 20));
    FloorBounds->SetCollisionObjectType(ECC_WorldStatic);
    FloorBounds->SetCollisionResponseToAllChannels(ECR_Block);
    FloorBounds->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    FloorBounds->SetWorldLocation(FVector(0, 0, -20));
    FloorBounds->RegisterComponent();

    const FTransform Start(FRotator::ZeroRotator, Fixture.Entry->GetActorLocation() + FVector(0, 0, EntryHeightCm));
    auto* Pawn = Fixture.World->SpawnActor<AGirlSaviorCharacter>(Start.GetLocation(), Start.Rotator());
    if (!TestNotNull(TEXT("Checkpoint pawn with its authored capsule"), Pawn))
    {
        return false;
    }

    FGirlSaviorExpeditionLaunch Launch;
    Launch.RunId = FGuid::NewGuid();
    Launch.MissionId = Fixture.Spec.MissionId;
    Launch.MissionSpec = Fixture.Spec;
    Launch.ExpeditionMap = SavedRescue->DestinationMap;
    FGirlSaviorRunLootInit LootInit;
    LootInit.RunId = Launch.RunId;
    LootInit.MissionId = Launch.MissionId;
    LootInit.CombatLootProfile = SavedRescue->CombatLootProfile;
    LootInit.RescueObjectiveId = Fixture.Spec.RescuedHeroineId;
    LootInit.RescueObjectiveAwards = SavedRescue->RescueObjectiveAwards;
    for (const auto& Room : Fixture.Spec.Rooms)
    {
        LootInit.RoomIds.Add(Room.RoomId);
    }
    Fixture.Route->PopulateLootSources(LootInit);
    auto* Loot = NewObject<UGirlSaviorExpeditionLootComponent>(Fixture.Encounter);
    FText Error;
    if (!TestTrue(TEXT("Initialize the run's loot"), Loot->TryInitializeRun(LootInit, Error))
        || !TestTrue(TEXT("Bind the directional checkpoint markers"), Fixture.Route->InitializeCheckpointBindings(Launch, Start, Error)))
    {
        AddInfo(Error.ToString());
        return false;
    }
    Fixture.Route->BindLoot(*Loot);

    const auto NewCheckpoint = [&Launch]()
    {
        FGirlSaviorExpeditionCheckpoint Checkpoint;
        Checkpoint.RunId = Launch.RunId;
        Checkpoint.OperationId = FGuid::NewGuid();
        Checkpoint.MissionId = Launch.MissionId;
        Checkpoint.DestinationMap = Launch.ExpeditionMap.ToSoftObjectPath();
        Checkpoint.RunType = EGirlSaviorExpeditionResultRunType::HeroineRescue;
        Checkpoint.Experience.bHasExperience = true;
        return Checkpoint;
    };
    const auto Restore = [&](const FGirlSaviorExpeditionCheckpoint& Checkpoint,
        const FGirlSaviorRescueObjectiveReceipt* Receipt, FTransform& OutSpawn)
    {
        auto* RestoredLoot = NewObject<UGirlSaviorExpeditionLootComponent>(Fixture.Encounter);
        if (!Fixture.Route->RestoreRouteCheckpoint(Checkpoint, LootInit, *RestoredLoot, Receipt, *Pawn, OutSpawn, Error))
        {
            return false;
        }
        Loot = RestoredLoot;
        return true;
    };
    auto BeforePortal = NewCheckpoint();
    if (!TestTrue(TEXT("Capture before portal activation"),
        Fixture.Route->CaptureRouteCheckpoint(ETrigger::BeforeRescueActivation, nullptr, BeforePortal, Error)))
    {
        AddInfo(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Before-portal capture is valid and keeps the rescue and its rewards pending"),
        BeforePortal.IsStructurallyValid() && !BeforePortal.Objective.bCompleted
        && BeforePortal.RescueObjectiveAwards.IsEmpty() && BeforePortal.Loot.AppliedRescueObjectiveId.IsNone()
        && BeforePortal.Experience.EarnedExperience.ObjectiveExperience == 0);
    auto Initial = NewCheckpoint();
    if (!TestTrue(TEXT("Capture the separate start landmark"),
        Fixture.Route->CaptureRouteCheckpoint(ETrigger::InitialLaunch, nullptr, Initial, Error)))
    {
        return false;
    }
    FTransform RejectedSpawn;
    auto WrongLandmark = BeforePortal;
    WrongLandmark.Marker = Initial.Marker;
    TestFalse(TEXT("The valid start landmark cannot replace the portal marker"),
        Restore(WrongLandmark, nullptr, RejectedSpawn));
    auto WrongDestination = BeforePortal;
    WrongDestination.DestinationMap = FSoftObjectPath(TEXT("/Game/Maps/TestMaps/SupplyVault.SupplyVault"));
    TestFalse(TEXT("Another saved map cannot be restored into the admitted run"),
        Restore(WrongDestination, nullptr, RejectedSpawn));
    auto WrongRun = BeforePortal;
    WrongRun.RunId = WrongRun.Loot.RunId = FGuid::NewGuid();
    auto WrongRunInit = LootInit;
    WrongRunInit.RunId = WrongRun.RunId;
    auto* ForeignLoot = NewObject<UGirlSaviorExpeditionLootComponent>(Fixture.Encounter);
    TestFalse(TEXT("Another run is rejected even when its loot initialization matches"),
        Fixture.Route->RestoreRouteCheckpoint(WrongRun, WrongRunInit, *ForeignLoot, nullptr, *Pawn, RejectedSpawn, Error));

    const auto EntryOn = [](const AGirlSaviorExpeditionRoomModule& Room, ESide Side)
    {
        return MakeEntryTransform(Side) * Room.GetActorTransform();
    };
    const FTransform ArenaEntry = EntryOn(*Fixture.Arena, ESide::South);
    const FTransform FinalEntry = EntryOn(*Fixture.FinalRoom, ESide::North);
    const FCollisionQueryParams CapsuleQuery(SCENE_QUERY_STAT(CheckpointGateFixture), false, Pawn);
    // Match the production marker's floor clearance while using the hero's actual capsule dimensions.
    const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Pawn->GetCapsuleComponent()->GetScaledCapsuleRadius() - 1.0,
        Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 1.0);
    const auto Sweep = [&](const FVector& From, const FVector& To, FHitResult& Hit)
    {
        return Fixture.World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, Capsule, CapsuleQuery);
    };
    const auto CheckCrossing = [&](const FTransform& From, const FTransform& To, const AGirlSaviorExpeditionRoomModule& Destination,
        ESide OpeningSide, FGirlSaviorExpeditionCheckpointMarker& OutMarker)
    {
        FHitResult Hit;
        TestTrue(TEXT("The closed gate physically blocks the pawn capsule"),
            Sweep(From.GetLocation(), To.GetLocation(), Hit) && Hit.GetActor() == Fixture.FinalGate);
        Fixture.Route->ResetCheckpointArrival(From.GetLocation());
        Fixture.Route->TrackCheckpointArrival(To.GetLocation());
        TestFalse(TEXT("Tracking across a closed connection cannot produce a room entry"),
            Fixture.Route->GetPendingCheckpointEntry(OutMarker));

        // This Development witness lets each side be reached while keeping the rescue objective pending.
        Fixture.FinalGate->SetOpen(true);
        if (!TestFalse(TEXT("Opening that same gate clears the capsule path"), Sweep(From.GetLocation(), To.GetLocation(), Hit)))
        {
            return false;
        }
        Fixture.Route->ResetCheckpointArrival(From.GetLocation());
        Fixture.Route->TrackCheckpointArrival(To.GetLocation());
        if (!TestTrue(TEXT("Crossing the open seam records an arrival"), Fixture.Route->GetPendingCheckpointEntry(OutMarker)))
        {
            return false;
        }
        TestEqual(TEXT("The arrival belongs to the receiving room"), OutMarker.RoomId, Destination.RoomInstanceId);
        TestEqual(TEXT("The arrival uses the receiving room's opening"), OutMarker.OpeningId, GetOpeningId(OpeningSide));
        TestEqual(TEXT("Both directions name the one shared gate connection"), OutMarker.ConnectionId, FinalGateId);

        Fixture.FinalGate->SetOpen(false);
        auto Coalesced = NewCheckpoint();
        if (!TestTrue(TEXT("A portal checkpoint can coalesce a pending room entry"),
            Fixture.Route->CaptureRouteCheckpoint(ETrigger::BeforeRescueActivation, nullptr, Coalesced, Error)))
        {
            return false;
        }
        TestTrue(TEXT("The coalesced generation records the first entry as handled"),
            Coalesced.Route.Rooms.ContainsByPredicate([&Destination](const auto& Room)
                { return Room.RoomId == Destination.RoomInstanceId && Room.bVisited && Room.bEntryCheckpointHandled; }));
        auto Checkpoint = NewCheckpoint();
        if (!TestTrue(TEXT("Capture the arrival while the shared gate is closed"),
            Fixture.Route->CaptureRouteCheckpoint(ETrigger::FirstRoomEntry, nullptr, Checkpoint, Error)))
        {
            AddInfo(Error.ToString());
            return false;
        }
        TestEqual(TEXT("Capture retains the incoming marker"), Checkpoint.Marker.MarkerId, OutMarker.MarkerId);
        const auto* SavedGate = Checkpoint.Route.Connections.FindByPredicate([](const auto& Link)
            { return Link.ConnectionId == FinalGateId; });
        if (!TestTrue(TEXT("The checkpoint is valid and stores one closed gate"), Checkpoint.IsStructurallyValid() && SavedGate && !SavedGate->bGateOpen))
        {
            return false;
        }
        Fixture.FinalGate->SetOpen(true);
        FTransform Restored;
        if (!TestTrue(TEXT("Restore the closed gate onto the recorded side"), Restore(Checkpoint, nullptr, Restored)))
        {
            AddInfo(Error.ToString());
            return false;
        }
        TestTrue(TEXT("The restored capsule faces into the receiving room"), Restored.Equals(To));
        TestTrue(TEXT("Restoring really closes gate collision before play resumes"),
            !Fixture.FinalGate->IsOpen() && Sweep(Restored.GetLocation(), From.GetLocation(), Hit) && Hit.GetActor() == Fixture.FinalGate);
        FGirlSaviorExpeditionCheckpointMarker QuietArrival;
        Fixture.Route->TrackCheckpointArrival(Restored.GetLocation());
        TestFalse(TEXT("Restoring onto a marker does not produce another entry"), Fixture.Route->GetPendingCheckpointEntry(QuietArrival));
        return true;
    };

    FGirlSaviorExpeditionCheckpointMarker Forward;
    FGirlSaviorExpeditionCheckpointMarker Reverse;
    if (!CheckCrossing(ArenaEntry, FinalEntry, *Fixture.FinalRoom, ESide::North, Forward)
        || !CheckCrossing(FinalEntry, ArenaEntry, *Fixture.Arena, ESide::South, Reverse))
    {
        return false;
    }
    TestNotEqual(TEXT("Opposite gate directions have distinct marker IDs"), Forward.MarkerId, Reverse.MarkerId);

    FTransform RestoredPortal;
    if (!TestTrue(TEXT("Restore the pre-activation checkpoint"), Restore(BeforePortal, nullptr, RestoredPortal)))
    {
        AddInfo(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Pre-activation restore places the hero at the portal with zero charge and no loot credit"),
        RestoredPortal.Equals(Fixture.Route->RescuePortal->GetActorTransform())
        && Fixture.Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingActivation
        && Fixture.Route->GetRescueChargeFraction() == 0.f && !Fixture.FinalGate->IsOpen()
        && Loot->GetBagState().MaterialCounts.IsEmpty());

    // Readmit a completed snapshot using the real reward projection. The synthetic encounter
    // has no active Camp session to drive the charging and campaign commit lifecycle.
    FGirlSaviorRescueObjectiveReceipt Receipt;
    Receipt.RunId = Launch.RunId;
    Receipt.MissionId = Launch.MissionId;
    Receipt.HeroineId = Fixture.Spec.RescuedHeroineId;
    Receipt.Awards = LootInit.RescueObjectiveAwards;
    auto AfterPortal = BeforePortal;
    AfterPortal.OperationId = FGuid::NewGuid();
    AfterPortal.Trigger = ETrigger::ObjectiveCompleted;
    AfterPortal.Marker.MarkerId = AfterPortal.Marker.DisplayLabelKey = TEXT("ObjectiveComplete");
    AfterPortal.Objective.bCompleted = true;
    AfterPortal.Route.RescuePhase = EGirlSaviorExpeditionCheckpointRescuePhase::Evacuated;
    AfterPortal.RescueObjectiveAwards = Receipt.Awards;
    AfterPortal.Experience.EarnedExperience.ObjectiveExperience = AfterPortal.Experience.Rules.ExperiencePerObjective;
    auto* OpenGate = AfterPortal.Route.Connections.FindByPredicate([](const auto& Link) { return Link.ConnectionId == FinalGateId; });
    if (!TestNotNull(TEXT("Objective gate is present in the completed snapshot"), OpenGate))
    {
        return false;
    }
    OpenGate->bGateOpen = true;
    if (!TestTrue(TEXT("Project the exact receipt awards into the completed snapshot"),
        Loot->TryProjectRescueAwards(Receipt, AfterPortal.Loot) == EGirlSaviorRescueAwardResult::Applied)
        || !TestTrue(TEXT("The completed checkpoint is structurally valid"), AfterPortal.IsStructurallyValid()))
    {
        return false;
    }
    auto ChangedReceipt = Receipt;
    ChangedReceipt.Awards[0].Count = ChangedReceipt.Awards[0].Count == 1 ? 2 : 1;
    FTransform RestoredGoal;
    TestFalse(TEXT("Completed rescue rejects an absent receipt"), Restore(AfterPortal, nullptr, RestoredGoal));
    TestFalse(TEXT("Completed rescue rejects a different award on the same receipt"), Restore(AfterPortal, &ChangedReceipt, RestoredGoal));
    TestFalse(TEXT("Rejected receipts leave the objective gate closed"), Fixture.FinalGate->IsOpen());
    if (!TestTrue(TEXT("Completed rescue accepts the original receipt"), Restore(AfterPortal, &Receipt, RestoredGoal)))
    {
        AddInfo(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Verified completion restores the objective gate, goal and rescue phase"),
        RestoredGoal.Equals(Fixture.Route->RescuePortal->GetActorTransform())
        && Fixture.Route->GetRescuePhase() == EGirlSaviorRescuePhase::Evacuated
        && Fixture.Route->IsObjectiveComplete() && Fixture.FinalGate->IsOpen());
    for (const auto& Award : Receipt.Awards)
    {
        TestEqual(TEXT("Restored bag contains the exact verified award"), Loot->GetBagState().MaterialCounts.FindRef(Award.MaterialId), Award.Count);
    }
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringRouteGateTest,
    "GirlSavior.Expeditions.ResourceGathering.RouteGate", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringRouteGateTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::FixedRescueRouteTests;
    FFixedRescueFixture Fixture;
    auto& Spec = Fixture.Spec;
    Spec.Mode = EGirlSaviorExpeditionMode::ResourceGathering;
    Spec.RouteTopology = ETopology::FixedTwoBranchResourceGathering;
    Spec.MissionId = Fixture.Route->MissionId = TEXT("Gathering.FixedFixture");
    Spec.RescuedHeroineId = NAME_None;
    Spec.CombatLootProfile = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
    Spec.ResourceGathering.ObjectiveId = TEXT("Gathering.TwoTargets");
    Spec.ResourceGathering.EarlyTargetCacheId = TEXT("Gathering.EarlyCache");
    Spec.ResourceGathering.SharedTargetCacheId = TEXT("Gathering.SharedCache");
    Spec.ResourceGathering.ObjectiveAwards = {{TEXT("BuildingMaterials"), 6}, {TEXT("HardenedCore"), 1}, {TEXT("MountingAssembly"), 1}};
    auto* OldArena = Spec.Rooms.FindByPredicate([](const auto& Room) { return Room.Rule == ERule::EvacuateHeroine; });
    if (!TestNotNull(TEXT("Fixture has a shared target room"), OldArena))
    {
        return false;
    }
    OldArena->Rule = ERule::PassThrough;

    auto& Bindings = Fixture.Route->FixedResourceGatheringRoute;
    Bindings.Layout = Fixture.Layout;
    Bindings.EntryRoomId = Fixture.Entry->RoomInstanceId;
    Bindings.EarlyHubRoomId = Fixture.Early->RoomInstanceId;
    Bindings.ForkRoomId = Fixture.Fork->RoomInstanceId;
    Bindings.QuietBranchRoomId = Fixture.Quiet->RoomInstanceId;
    Bindings.RiskBranchRoomId = Fixture.Risk->RoomInstanceId;
    Bindings.MergeRoomId = Fixture.Approach->RoomInstanceId;
    Bindings.SharedCacheRoomId = Fixture.Arena->RoomInstanceId;
    Bindings.FinalRoomId = Fixture.FinalRoom->RoomInstanceId;
    Bindings.FinalGateConnectionId = FinalGateId;
    const auto AddCache = [&Fixture](FName Id, FName RoomId, bool bRequiresObjective)
    {
        auto* Cache = Fixture.World->SpawnActor<AGirlSaviorLootCache>();
        Cache->CacheId = Id;
        Cache->RequiredRoomId = RoomId;
        Cache->bRequiresObjective = bRequiresObjective;
        Fixture.Route->LootCaches.Add(Cache);
    };
    AddCache(Spec.ResourceGathering.EarlyTargetCacheId, Bindings.EarlyHubRoomId, false);
    AddCache(Spec.ResourceGathering.SharedTargetCacheId, Bindings.SharedCacheRoomId, false);
    AddCache(TEXT("Gathering.FinalCache"), Bindings.FinalRoomId, true);

    FText Error;
    FGirlSaviorResolvedFixedResourceGatheringRoute Resolved;
    const auto ResolveRoute = [&]()
    {
        return TryResolveFixedResourceGatheringRoute(Spec, *Fixture.Route, *Fixture.Encounter, Resolved, Error);
    };
    if (!TestTrue(TEXT("A two-branch route binds its full-aperture final gate"), ResolveRoute()))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Both branches resolve the same physical final gate"), Resolved.FinalGate == Fixture.FinalGate);
    Fixture.FinalGate->Bounds->SetBoxExtent(FVector(30, 2, 155));
    TestFalse(TEXT("A central blocker that leaves the sides walkable is rejected"), ResolveRoute());
    return true;
}

#endif
