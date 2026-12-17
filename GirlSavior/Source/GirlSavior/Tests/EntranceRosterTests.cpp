#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Passages/GirlSaviorPassageSession.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorEntranceRosterTest, "GirlSavior.Seamless.EntranceRoster",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorEntranceRosterTest::RunTest(const FString&)
{
    using namespace GirlSavior::Passage;
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!Camp || !Camp->ExpeditionCatalog) return false;
    TArray<FName> Missions;
    TArray<FText> Errors;
    Camp->ExpeditionCatalog->InspectMissionIds(Missions, Errors);
    TestTrue(TEXT("All seven playable missions have one door"), Errors.IsEmpty()
        && Missions.Num() == 7 && Missions.Num() == EntranceRoster().Num());
    TSet<FName> Doors;
    TSet<int32> Lanes;
    TSet<FString> Shells;
    int32 Combinations = 0;
    for (const auto& Entry : EntranceRoster())
    {
        FText Error;
        FGirlSaviorExpeditionSpec Spec;
        if (!TestTrue(TEXT("Catalog resolves each physical binding"), Missions.Contains(Entry.Mission)
            && Camp->ResolveExpedition(Entry.Mission, Spec, Error))) return false;
        TestTrue(TEXT("Region and shell agree with a unique location"), Spec.RegionId == Entry.Region
            && FPackageName::DoesPackageExist(Entry.Package()) && !Doors.Contains(Entry.Mission)
            && !Lanes.Contains(Entry.Lane) && !Shells.Contains(Entry.Package()));
        Doors.Add(Entry.Mission);
        Lanes.Add(Entry.Lane);
        Shells.Add(Entry.Package());
        FGirlSaviorVisitDoor Door{Entry.Mission,Entry.Mission,Entry.Region,TEXT("Location"),Entry.SearchMode};
        TestTrue(TEXT("Base mode at correct location"), IsPlayableDoor(Door));
        ++Combinations;
        Door.Mode = EMode::ResourceReplay;
        TestEqual(TEXT("Only owned weapon locations can switch mode"), IsPlayableDoor(Door), Spec.CanReplayForResources());
        Combinations += int32(IsPlayableDoor(Door));
        Door.Mode = Entry.SearchMode;
        Door.DoorId = TEXT("Unlisted");
        TestFalse(TEXT("Reject a stale doorway"), IsPlayableDoor(Door));
        Door.DoorId = Entry.Mission;
        Door.RegionId = TEXT("WrongRegion");
        TestFalse(TEXT("Reject a stale region"), IsPlayableDoor(Door));
    }
    TestEqual(TEXT("Seven missions and two alternate modes"), Combinations, 9);
    TestNull(TEXT("Development-only IDs have no door"), FindEntrance(TEXT("Test.Settlement")));
    return true;
}
#endif
