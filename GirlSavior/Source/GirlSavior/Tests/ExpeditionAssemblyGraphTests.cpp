#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyGraph.h"
#include "Misc/AutomationTest.h"

namespace
{
using EProfile = EGirlSaviorExpeditionSelectionProfile;
using GirlSavior::ExpeditionAssembly::ValidateAssemblyGraph;
using GirlSavior::ExpeditionAssembly::CanOpenAssemblyFinalGate;

const FName RequestTarget(TEXT("RequestedTarget"));

FName AddSlot(FGirlSaviorExpeditionAssemblyShape& Shape, FName SlotId)
{
    auto& Slot = Shape.Slots.AddDefaulted_GetRef();
    Slot.SlotId = SlotId;
    Slot.RoleId = FName(TEXT("Free"));
    return SlotId;
}

void AddLink(FGirlSaviorExpeditionAssemblyShape& Shape, FName From, FName To,
    EGirlSaviorRoomInsert Insert = EGirlSaviorRoomInsert::Arch)
{
    auto& Link = Shape.Links.AddDefaulted_GetRef();
    Link.ConnectionId = FName(*FString::Printf(TEXT("Link.%d"), Shape.Links.Num()));
    Link.FirstSlotId = From;
    Link.SecondSlotId = To;
    Link.InsertKind = Insert;
}

FGirlSaviorExpeditionAssemblySlot& SlotOnPath(FGirlSaviorExpeditionAssemblyShape& Shape,
    const TArray<FName>& Path, int32 PathIndex)
{
    const FName SlotId = Path[PathIndex];
    return *Shape.Slots.FindByPredicate([SlotId](const FGirlSaviorExpeditionAssemblySlot& Slot)
    {
        return Slot.SlotId == SlotId;
    });
}

void SetPrimaryRole(FGirlSaviorExpeditionAssemblyShape& Shape, int32 PathIndex, const TCHAR* Role,
    FName ObjectiveId = NAME_None)
{
    auto& Slot = SlotOnPath(Shape, Shape.PrimaryPath, PathIndex);
    Slot.RoleId = FName(Role);
    Slot.ObjectiveId = ObjectiveId;
}

FGirlSaviorExpeditionAssemblyShape MakeShape(int32 PathLength, int32 EarlyExitPathIndex,
    int32 BranchStartPathIndex = INDEX_NONE, int32 RoomsPerBranch = 0)
{
    FGirlSaviorExpeditionAssemblyShape Shape;
    Shape.ShapeId = FName(TEXT("GraphFixture"));
    Shape.PathLength = PathLength;
    for (int32 PathIndex = 0; PathIndex < PathLength; ++PathIndex)
    {
        Shape.PrimaryPath.Add(AddSlot(Shape, FName(*FString::Printf(TEXT("Primary.%d"), PathIndex))));
        if (PathIndex > 0)
        {
            AddLink(Shape, Shape.PrimaryPath[PathIndex - 1], Shape.PrimaryPath[PathIndex]);
        }
    }
    Shape.Links.Last().InsertKind = EGirlSaviorRoomInsert::Gate;
    SetPrimaryRole(Shape, 0, TEXT("Start"));
    SetPrimaryRole(Shape, EarlyExitPathIndex, TEXT("EarlyExit"));
    SetPrimaryRole(Shape, PathLength - 1, TEXT("FinalExit"));
    if (RoomsPerBranch > 0)
    {
        Shape.AlternatePath = Shape.PrimaryPath;
        for (int32 BranchIndex = 0; BranchIndex < RoomsPerBranch; ++BranchIndex)
        {
            const int32 PathIndex = BranchStartPathIndex + BranchIndex;
            Shape.AlternatePath[PathIndex] = AddSlot(Shape, FName(*FString::Printf(TEXT("Alternate.%d"), BranchIndex)));
            AddLink(Shape, Shape.AlternatePath[PathIndex - 1], Shape.AlternatePath[PathIndex]);
        }
        const int32 MergePathIndex = BranchStartPathIndex + RoomsPerBranch;
        AddLink(Shape, Shape.AlternatePath[MergePathIndex - 1], Shape.AlternatePath[MergePathIndex]);
    }
    return Shape;
}

FGirlSaviorExpeditionAssemblyShape MakeRescueShape(int32 PathLength)
{
    auto Shape = MakeShape(PathLength, 4, 6, 2);
    SetPrimaryRole(Shape, 1, TEXT("TeachPursuer"));
    SetPrimaryRole(Shape, 2, TEXT("TeachShooter"));
    SetPrimaryRole(Shape, 3, TEXT("TeachCharger"));
    SetPrimaryRole(Shape, 5, TEXT("Fork"));
    SetPrimaryRole(Shape, 6, TEXT("RepeatShooter"));
    SetPrimaryRole(Shape, 7, TEXT("RepeatCharger"));
    SlotOnPath(Shape, Shape.AlternatePath, 6).RoleId = FName(TEXT("RepeatShooter"));
    SlotOnPath(Shape, Shape.AlternatePath, 7).RoleId = FName(TEXT("RepeatCharger"));
    SetPrimaryRole(Shape, PathLength - 3, TEXT("QuietApproach"));
    SetPrimaryRole(Shape, PathLength - 2, TEXT("RescueArena"), RequestTarget);
    return Shape;
}

void ExpectGraph(FAutomationTestBase& Test, const TCHAR* Description, const FGirlSaviorExpeditionAssemblyShape& Shape,
    EProfile Profile, bool bExpectedToPass, FName ExpectedInvalidSlotId = NAME_None)
{
    FName InvalidSlotId(TEXT("StaleSlot"));
    FString Reason(TEXT("Stale reason"));
    const TArray<FName> RequiredWeaponEncounters = Profile == EProfile::WeaponSearch ? TArray<FName>{ TEXT("Fight.Corridor") } : TArray<FName>{};
    const bool bValid = ValidateAssemblyGraph(Shape, Profile, RequestTarget, InvalidSlotId, Reason, RequiredWeaponEncounters);
    Test.TestEqual(FString::Printf(TEXT("%s (%s)"), Description, *Reason), bValid, bExpectedToPass);
    Test.TestEqual(TEXT("Diagnostic is cleared on success and supplied on failure"), Reason.IsEmpty(), bExpectedToPass);
    if (bExpectedToPass || !ExpectedInvalidSlotId.IsNone())
    {
        Test.TestEqual(TEXT("Diagnostic identifies the invalid slot when applicable"), InvalidSlotId, ExpectedInvalidSlotId);
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionAssemblyGraphProfilesTest,
    "GirlSavior.ExpeditionRoomSelection.Layout.GraphProfiles", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionAssemblyGraphObjectivesTest,
    "GirlSavior.ExpeditionRoomSelection.Layout.GraphObjectives", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionAssemblyGraphTopologyTest,
    "GirlSavior.ExpeditionRoomSelection.Layout.GraphTopology", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionAssemblyGraphProfilesTest::RunTest(const FString& Parameters)
{
    auto Resource = MakeShape(9, 2);
    SetPrimaryRole(Resource, 2, TEXT("EarlyExit"), FName(TEXT("Cache.Hub")));
    SetPrimaryRole(Resource, 6, TEXT("ResourceCache"), FName(TEXT("Cache.Late")));
    ExpectGraph(*this, TEXT("Linear resource route places the first cache at the early exit"), Resource, EProfile::ResourceGathering, true);

    auto Recon = MakeShape(10, 2, 4, 1);
    SetPrimaryRole(Recon, 5, TEXT("ReconLandmark"), FName(TEXT("Landmark.First")));
    SetPrimaryRole(Recon, 7, TEXT("ReconLandmark"), FName(TEXT("Landmark.Second")));
    ExpectGraph(*this, TEXT("A ten-room recon route has two shared landmarks and one room per branch"), Recon, EProfile::Reconnaissance, true);

    auto Hunt = MakeShape(10, 2, 4, 1);
    SetPrimaryRole(Hunt, 7, TEXT("HuntTarget"), RequestTarget);
    ExpectGraph(*this, TEXT("Both hunt branches lead to the exact shared target"), Hunt, EProfile::Hunt, true);

    auto Weapon = MakeShape(11, 2, 4, 2);
    SetPrimaryRole(Weapon, 7, TEXT("RequiredEncounter"), TEXT("Fight.Corridor"));
    SetPrimaryRole(Weapon, 8, TEXT("WeaponFind"), RequestTarget);
    ExpectGraph(*this, TEXT("Both weapon paths pass the required encounter and exact find"), Weapon, EProfile::WeaponSearch, true);

    auto LinearWeapon = MakeShape(9, 2);
    SetPrimaryRole(LinearWeapon, 1, TEXT("WeaponIntroduction"));
    LinearWeapon.Links.Last().InsertKind = EGirlSaviorRoomInsert::Arch;
    LinearWeapon.Links[5].InsertKind = EGirlSaviorRoomInsert::Gate;
    SetPrimaryRole(LinearWeapon, 5, TEXT("RequiredEncounter"), TEXT("Fight.Corridor"));
    SetPrimaryRole(LinearWeapon, 6, TEXT("WeaponFind"), RequestTarget);
    ExpectGraph(*this, TEXT("Linear weapon gate leads from required clear directly to find"),
        LinearWeapon, EProfile::WeaponSearch, true);
    const TArray<FName> RequiredWeaponEncounters{TEXT("Fight.Corridor")};
    TestFalse(TEXT("Picking up a weapon cannot substitute for the required clear"),
        CanOpenAssemblyFinalGate(LinearWeapon, EProfile::WeaponSearch, RequestTarget, {RequestTarget}, RequiredWeaponEncounters));
    TestTrue(TEXT("The required clear opens the gate before reaching the weapon"),
        CanOpenAssemblyFinalGate(LinearWeapon, EProfile::WeaponSearch, RequestTarget, {TEXT("Fight.Corridor")}, RequiredWeaponEncounters));
    SetPrimaryRole(LinearWeapon, 6, TEXT("Free"));
    SetPrimaryRole(LinearWeapon, 7, TEXT("WeaponFind"), RequestTarget);
    ExpectGraph(*this, TEXT("Linear weapon find must immediately follow the clear gate"),
        LinearWeapon, EProfile::WeaponSearch, false);

    auto ShortRescue = MakeRescueShape(11);
    ExpectGraph(*this, TEXT("Short rescue merges at the quiet approach"), ShortRescue, EProfile::Rescue, true);
    auto LongRescue = MakeRescueShape(12);
    LongRescue.PocketSlotId = AddSlot(LongRescue, FName(TEXT("Pocket")));
    AddLink(LongRescue, LongRescue.AlternatePath[6], LongRescue.PocketSlotId);
    ExpectGraph(*this, TEXT("Long rescue has a shared variable room and an open retreat from the pocket"), LongRescue, EProfile::Rescue, true);
    return true;
}

bool FGirlSaviorExpeditionAssemblyGraphObjectivesTest::RunTest(const FString& Parameters)
{
    auto Resource = MakeShape(9, 2);
    SetPrimaryRole(Resource, 2, TEXT("EarlyExit"), FName(TEXT("Cache.Hub")));
    SetPrimaryRole(Resource, 6, TEXT("ResourceCache"), TEXT("Cache.Late"));
    TestFalse(TEXT("One cache credited keeps the gate closed"),
        CanOpenAssemblyFinalGate(Resource, EProfile::ResourceGathering, RequestTarget, { TEXT("Cache.Hub") }));
    TestTrue(TEXT("Both credited caches open the gate"),
        CanOpenAssemblyFinalGate(Resource, EProfile::ResourceGathering, RequestTarget, { TEXT("Cache.Hub"), TEXT("Cache.Late") }));

    auto Recon = MakeShape(10, 2, 4, 1);
    SetPrimaryRole(Recon, 4, TEXT("ReconLandmark"), FName(TEXT("Landmark.Primary")));
    auto& AlternateLandmark = SlotOnPath(Recon, Recon.AlternatePath, 4);
    AlternateLandmark.RoleId = FName(TEXT("ReconLandmark"));
    AlternateLandmark.ObjectiveId = FName(TEXT("Landmark.Alternate"));
    ExpectGraph(*this, TEXT("Recon landmarks cannot be split across branches"), Recon, EProfile::Reconnaissance, false,
        Recon.PrimaryPath[4]);
    SetPrimaryRole(Recon, 4, TEXT("Free"));
    AlternateLandmark.RoleId = TEXT("Free");
    AlternateLandmark.ObjectiveId = NAME_None;
    SetPrimaryRole(Recon, 5, TEXT("ReconLandmark"), TEXT("Landmark.First"));
    SetPrimaryRole(Recon, 7, TEXT("ReconLandmark"), TEXT("Landmark.Second"));
    TestFalse(TEXT("One visited landmark keeps the gate closed"),
        CanOpenAssemblyFinalGate(Recon, EProfile::Reconnaissance, RequestTarget, { TEXT("Landmark.First") }));
    TestTrue(TEXT("Both visited landmarks open the gate"),
        CanOpenAssemblyFinalGate(Recon, EProfile::Reconnaissance, RequestTarget, { TEXT("Landmark.First"), TEXT("Landmark.Second") }));

    auto Hunt = MakeShape(10, 2, 4, 1);
    SetPrimaryRole(Hunt, 7, TEXT("HuntTarget"), FName(TEXT("SideElite")));
    ExpectGraph(*this, TEXT("Another elite ID cannot satisfy the hunt"), Hunt, EProfile::Hunt, false, Hunt.PrimaryPath[7]);
    SetPrimaryRole(Hunt, 7, TEXT("HuntTarget"), RequestTarget);
    TestFalse(TEXT("A side elite receipt does not open the target gate"),
        CanOpenAssemblyFinalGate(Hunt, EProfile::Hunt, RequestTarget, { TEXT("SideElite") }));
    TestTrue(TEXT("The exact target receipt opens the gate"),
        CanOpenAssemblyFinalGate(Hunt, EProfile::Hunt, RequestTarget, { RequestTarget }));

    auto Weapon = MakeShape(11, 2, 4, 2);
    SetPrimaryRole(Weapon, 4, TEXT("RequiredEncounter"), TEXT("Fight.Corridor"));
    SetPrimaryRole(Weapon, 8, TEXT("WeaponFind"), RequestTarget);
    ExpectGraph(*this, TEXT("A required weapon encounter cannot be exclusive to one branch"), Weapon, EProfile::WeaponSearch, false,
        Weapon.PrimaryPath[4]);
    SetPrimaryRole(Weapon, 4, TEXT("Free"));
    ExpectGraph(*this, TEXT("A weapon shape cannot omit the card's required encounter"), Weapon, EProfile::WeaponSearch, false);

    auto Rescue = MakeRescueShape(11);
    SlotOnPath(Rescue, Rescue.AlternatePath, 7).RoleId = FName(TEXT("Free"));
    ExpectGraph(*this, TEXT("Both rescue paths must repeat Charger after Shooter"), Rescue, EProfile::Rescue, false,
        Rescue.AlternatePath[7]);
    return true;
}

bool FGirlSaviorExpeditionAssemblyGraphTopologyTest::RunTest(const FString& Parameters)
{
    auto Rescue = MakeRescueShape(12);
    AddLink(Rescue, Rescue.PrimaryPath[10], Rescue.PrimaryPath[0]);
    ExpectGraph(*this, TEXT("A cyclic connection cannot bypass the rescue lessons"), Rescue, EProfile::Rescue, false,
        Rescue.PrimaryPath[10]);

    Rescue = MakeRescueShape(12);
    AddLink(Rescue, Rescue.PrimaryPath[9], Rescue.PrimaryPath.Last());
    ExpectGraph(*this, TEXT("An extra arch cannot bypass the objective gate"), Rescue, EProfile::Rescue, false, Rescue.PrimaryPath[9]);

    Rescue = MakeRescueShape(12);
    Rescue.Links[0].InsertKind = EGirlSaviorRoomInsert::Gate;
    ExpectGraph(*this, TEXT("A second gate cannot block the entry and retreat route"), Rescue, EProfile::Rescue, false);

    Rescue = MakeRescueShape(12);
    Rescue.Links[10].InsertKind = EGirlSaviorRoomInsert::Arch;
    Rescue.Links[9].InsertKind = EGirlSaviorRoomInsert::Gate;
    ExpectGraph(*this, TEXT("The rescue arena must be reachable before the objective gate opens"), Rescue, EProfile::Rescue, false,
        Rescue.PrimaryPath[10]);

    Rescue = MakeRescueShape(11);
    Rescue.PocketSlotId = AddSlot(Rescue, FName(TEXT("Pocket")));
    AddLink(Rescue, Rescue.PrimaryPath[6], Rescue.PocketSlotId);
    AddLink(Rescue, Rescue.PocketSlotId, Rescue.AlternatePath[7]);
    ExpectGraph(*this, TEXT("A pocket is a leaf and cannot shorten either branch"), Rescue, EProfile::Rescue, false,
        Rescue.PocketSlotId);

    auto Hunt = MakeShape(10, 2, 4, 2);
    SetPrimaryRole(Hunt, 7, TEXT("HuntTarget"), RequestTarget);
    ExpectGraph(*this, TEXT("A ten-room full path cannot include two branch rooms"), Hunt, EProfile::Hunt, false);

    Hunt = MakeShape(10, 2, 4, 1);
    SetPrimaryRole(Hunt, 6, TEXT("HuntTarget"), RequestTarget);
    ExpectGraph(*this, TEXT("A quiet room can separate the shared objective from the gate"), Hunt, EProfile::Hunt, true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionAssemblyPuzzleGraphTest,
    "GirlSavior.ExpeditionRoomSelection.Layout.PuzzleGraph", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionAssemblyPuzzleGraphTest::RunTest(const FString& Parameters)
{
    auto Shape = MakeRescueShape(12);
    auto& Merge = SlotOnPath(Shape, Shape.PrimaryPath, 8);
    Merge.bAllowsBlockingPuzzle = true;
    Merge.bRequiresBlockingPuzzle = true;
    Merge.PuzzleGateConnectionId = Shape.Links[8].ConnectionId;
    ExpectGraph(*this, TEXT("Both branches and retreat precede the shared blocker"), Shape, EProfile::Rescue, true);

    auto WrongGate = Shape;
    SlotOnPath(WrongGate, WrongGate.PrimaryPath, 8).PuzzleGateConnectionId = WrongGate.Links[9].ConnectionId;
    ExpectGraph(*this, TEXT("The blocker cannot lock a later connection outside its solution room"),
        WrongGate, EProfile::Rescue, false, Shape.PrimaryPath[8]);

    auto SecondMandatoryGate = Shape;
    auto& Another = SlotOnPath(SecondMandatoryGate, SecondMandatoryGate.PrimaryPath, 9);
    Another.bAllowsBlockingPuzzle = true;
    Another.bRequiresBlockingPuzzle = true;
    Another.PuzzleGateConnectionId = SecondMandatoryGate.Links[9].ConnectionId;
    ExpectGraph(*this, TEXT("Two mandatory blockers cannot both consume the sole reservation"),
        SecondMandatoryGate, EProfile::Rescue, false, Shape.PrimaryPath[9]);

    auto Bypass = Shape;
    AddLink(Bypass, Bypass.AlternatePath[7], Bypass.PrimaryPath[9]);
    ExpectGraph(*this, TEXT("An alternate edge cannot bypass the conditional blocker"), Bypass, EProfile::Rescue,
        false, Shape.AlternatePath[7]);

    auto SideOnThroughRoute = Shape;
    SlotOnPath(SideOnThroughRoute, SideOnThroughRoute.PrimaryPath, 9).bAllowsSidePuzzle = true;
    ExpectGraph(*this, TEXT("Side puzzles use a leaf with its exact host as the sole return"),
        SideOnThroughRoute, EProfile::Rescue, false, Shape.PrimaryPath[9]);
    return true;
}

#endif
