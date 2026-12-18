#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionAdmission.h"
#include "Misc/AutomationTest.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using EGate = EGirlSaviorExpeditionGatePurpose;
using EInsert = EGirlSaviorRoomInsert;
using FPlan = FGirlSaviorRuntimeExpeditionPlan;

void AddLink(FPlan& Plan, FName From, FName To, EGate Gate = EGate::None)
{
    auto& Link = Plan.Layout.Connections.AddDefaulted_GetRef();
    Link.ConnectionId = FName(*FString::Printf(TEXT("Connection.%d"), Plan.Layout.Connections.Num()));
    Link.First.RoomInstanceId = From;
    Link.Second.RoomInstanceId = To;
    Link.GatePurpose = Gate;
    Link.InsertKind = Gate == EGate::None ? EInsert::Arch : EInsert::Gate;
    if (Gate == EGate::Puzzle)
    {
        Plan.PuzzleGateIds.Add(Link.ConnectionId);
    }
    else if (Gate == EGate::Objective)
    {
        Plan.Milestones.FinalGateId = Link.ConnectionId;
    }
}

FPlan MakeTopologyFixture(int32 PhysicalRooms, bool bSplit, bool bGate)
{
    FPlan Plan;
    Plan.ProfileRevision = 5;
    Plan.Mode = EGirlSaviorExpeditionMode::Hunt;
    Plan.ProfileId = TEXT("Runtime.Table.SyntheticSharedPuzzle");
    Plan.SelectedPhysicalRoomCount = PhysicalRooms;
    Plan.Layout.Request.ObjectiveId = TEXT("Hunt.Target");
    const auto AddRoom = [&Plan](FName Id, FName Role, bool bRisk = false)
    {
        auto& Room = Plan.Layout.Rooms.AddDefaulted_GetRef();
        Room.SlotId = Id;
        Room.RoleId = Role;
        Room.bRiskBranch = bRisk;
        Plan.RoomBindings.Add({Id, Id, {}});
        return Id;
    };

    const int32 PathRooms = PhysicalRooms - (bSplit ? 2 : 1);
    for (int32 Index = 0; Index < PathRooms; ++Index)
    {
        Plan.PrimaryPath.Add(AddRoom(FName(*FString::Printf(TEXT("Room.%d"), Index)), TEXT("Passage")));
    }
    if (bSplit)
    {
        Plan.AlternatePath = Plan.PrimaryPath;
        Plan.AlternatePath[4] = AddRoom(TEXT("Risk"), TEXT("Passage"), true);
        Plan.Layout.SecondBranchRoomCount = 1;
    }
    Plan.AlternatePathRoomCount = Plan.AlternatePath.Num();
    Plan.Layout.PathLength = Plan.PrimaryPath.Num();
    const int32 GoalIndex = PathRooms - 3;
    Plan.Layout.Rooms[GoalIndex].ObjectiveId = Plan.Layout.Request.ObjectiveId;
    Plan.Milestones.StartSourceId = Plan.PrimaryPath[0];
    Plan.Milestones.EarlyExitSourceId = Plan.PrimaryPath[1];
    Plan.Milestones.ObjectiveSourceId = Plan.PrimaryPath[GoalIndex];
    Plan.Milestones.OrderedMilestoneSourceIds = {Plan.Milestones.ObjectiveSourceId};
    Plan.Milestones.FinalExitSourceId = Plan.PrimaryPath.Last();

    for (int32 Index = 1; Index < PathRooms; ++Index)
    {
        const EGate Gate = Index == PathRooms - 1 ? EGate::Objective
            : bGate && Index == 7 ? EGate::Puzzle : EGate::None;
        AddLink(Plan, Plan.PrimaryPath[Index - 1], Plan.PrimaryPath[Index], Gate);
    }
    if (bSplit)
    {
        AddLink(Plan, Plan.AlternatePath[3], Plan.AlternatePath[4]);
        AddLink(Plan, Plan.AlternatePath[4], Plan.AlternatePath[5]);
    }
    const FName Terminal = AddRoom(TEXT("DetourEnd"), TEXT("ThreeChests"));
    const FName Host = Plan.PrimaryPath[8];
    Plan.Spurs.Add({Host, {Terminal}});
    AddLink(Plan, Host, Terminal);
    return Plan;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSharedPuzzleTopology,
    "GirlSavior.ExpeditionRuntimeGeneration.SharedPuzzleTopology",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSharedPuzzleTopology::RunTest(const FString& Parameters)
{
    const auto Validate = [this](const FPlan& Plan, bool bExpected, const TCHAR* Scenario)
    {
        FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
        const bool bAccepted = ValidateRuntimeExpeditionTopology(Plan, Diagnostics);
        TestEqual(FString::Printf(TEXT("%s (rooms=%d, split=%d) %s"), Scenario, Plan.SelectedPhysicalRoomCount,
            !Plan.AlternatePath.IsEmpty(), *Diagnostics.Reason), bAccepted, bExpected);
    };
    for (bool bSplit : {false, true})
    {
        for (int32 Size : {29, 30, 40, 41, 50})
        {
            Validate(MakeTopologyFixture(Size, bSplit, Size >= 30), true, TEXT("Synthetic threshold control"));
            Validate(MakeTopologyFixture(Size, bSplit, Size < 30), false, TEXT("Wrong gate count"));
        }
    }

    auto Plan = MakeTopologyFixture(30, true, true);
    for (const FName Role : {FName(TEXT("ThreeChests")), FName(TEXT("SpurPuzzle")),
        FName(TEXT("MagicMirrors")), FName(TEXT("MagicShootingGallery"))})
    {
        Plan.Layout.Rooms.Last().RoleId = Role;
        Validate(Plan, true, TEXT("Sole terminal puzzle with gate"));
    }
    Plan.Layout.Rooms.Last().RoleId = TEXT("SpurElite");
    Plan.Layout.Rooms[9].RoleId = TEXT("MagicMirrors");
    Validate(Plan, false, TEXT("A transit puzzle cannot replace the terminal"));
    Plan.ProfileRevision = 4;
    Validate(Plan, true, TEXT("Historical graph retains its revision's topology rules"));

    Plan = MakeTopologyFixture(30, true, true);
    Plan.Layout.Connections.Pop();
    Validate(Plan, false, TEXT("Terminal disconnected from its host"));

    const auto SetGate = [](FPlan& Candidate, int32 ConnectionIndex, bool bGate)
    {
        auto& Link = Candidate.Layout.Connections[ConnectionIndex];
        Link.InsertKind = bGate ? EInsert::Gate : EInsert::Arch;
        Link.GatePurpose = bGate ? EGate::Puzzle : EGate::None;
        if (bGate)
        {
            Candidate.PuzzleGateIds.Add(Link.ConnectionId);
        }
        else
        {
            Candidate.PuzzleGateIds.Remove(Link.ConnectionId);
        }
    };
    Plan = MakeTopologyFixture(30, true, true);
    SetGate(Plan, 5, true);
    Validate(Plan, false, TEXT("Two puzzle gates"));

    Plan = MakeTopologyFixture(30, true, true);
    SetGate(Plan, 6, false);
    SetGate(Plan, 2, true);
    Validate(Plan, true, TEXT("A pre-fork gate controls both legs"));

    Plan = MakeTopologyFixture(30, true, true);
    SetGate(Plan, 6, false);
    SetGate(Plan, 3, true);
    Validate(Plan, false, TEXT("Alternate leg bypasses puzzle gate"));

    Plan = MakeTopologyFixture(30, false, true);
    SetGate(Plan, 6, false);
    SetGate(Plan, 0, true);
    Validate(Plan, false, TEXT("Gate cuts off early extraction"));

    Plan = MakeTopologyFixture(30, false, true);
    Plan.Mode = EGirlSaviorExpeditionMode::WeaponSearch;
    Plan.Layout.Request.MissionId = TEXT("WeaponSearch.Shotgun");
    const int32 FindIndex = Plan.PrimaryPath.Num() - 3;
    auto& RequiredRoom = Plan.Layout.Rooms[FindIndex - 1];
    RequiredRoom.RoleId = TEXT("RequiredEncounter");
    RequiredRoom.ObjectiveId = TEXT("SupplyVault.RequiredEncounter");
    Plan.RoomBindings[FindIndex - 1].SourceId = RequiredRoom.ObjectiveId;
    Plan.Layout.Rooms[FindIndex].RoleId = TEXT("WeaponFind");
    auto& FinalLink = Plan.Layout.Connections[Plan.PrimaryPath.Num() - 2];
    auto& FindLink = Plan.Layout.Connections[FindIndex - 1];
    Swap(FinalLink.GatePurpose, FindLink.GatePurpose);
    Swap(FinalLink.InsertKind, FindLink.InsertKind);
    Plan.Milestones.FinalGateId = FindLink.ConnectionId;
    Validate(Plan, true, TEXT("Weapon run protects the required encounter and preserves the find lock"));
    return true;
}
}

#endif
