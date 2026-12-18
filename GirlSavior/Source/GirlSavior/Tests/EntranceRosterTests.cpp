#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPaths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Expeditions/Passages/GirlSaviorPassagePath.h"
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
    TestTrue(TEXT("Each mission has a passage binding"), Errors.IsEmpty()
        && Missions.Num() == 9 && Missions.Num() == EntranceRoster().Num());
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
    TestEqual(TEXT("Nine missions and two legacy replay modes"), Combinations, 11);
    FGirlSaviorCampaignState State;
    const auto Current = [&]() { return GirlSavior::CampPaths::Missions(*Camp, &State); };
    TestEqual(TEXT("Four visible doors"), Current().Num(), 4);
    TestEqual(TEXT("First rescue"), Current()[0], FName(TEXT("Rescue.Liora")));
    TestEqual(TEXT("Pistol leads to shotgun"), Current()[2], FName(TEXT("WeaponSearch.Shotgun")));
    State.RescuedHeroineIds.Add(TEXT("Liora"));
    State.UnlockedWeaponIds.Add(TEXT("Shotgun"));
    TestEqual(TEXT("Second rescue"), Current()[0], FName(TEXT("Rescue.Ida")));
    TestEqual(TEXT("Shotgun leads to rifle"), Current()[2], FName(TEXT("WeaponSearch.AssaultRifle")));
    State.RescuedHeroineIds.Add(TEXT("Ida"));
    State.UnlockedWeaponIds.Add(TEXT("AssaultRifle"));
    TestEqual(TEXT("Third rescue"), Current()[0], FName(TEXT("Rescue.Saira")));
    TestEqual(TEXT("Same door gathers supplies"), Current()[2], FName(TEXT("ResourceGathering.Weapon")));
    for (const auto& Entry : EntranceRoster())
    {
        const auto* Anchor = FindEntrance(Entry.AnchorId());
        TestTrue(TEXT("Alias shares the physical aperture"), Anchor && Anchor->Threshold() == Entry.Threshold());
        for (int32 Turn = 0; Turn < 4; ++Turn)
        {
            const FTransform Frame(FRotator(0., Turn*90., 0.), FVector(123,456,0));
            const FPath Path = FPath::AtGateway(Frame, Entry.FacesY());
            TestTrue(TEXT("Camp orientation"), Path.Camp.GetRotation().GetForwardVector().Equals(
                Entry.FacesY() ? FVector::RightVector : FVector::ForwardVector, .01));
            for (double X = 1100.; X <= 7100.; X += 50.)
                TestTrue(TEXT("Bend station round trip"), FMath::Abs(Path.Station(Path.FloorAt(X))-X) < .01);
        }
    }
    TestNull(TEXT("Development-only IDs have no door"), FindEntrance(TEXT("Test.Settlement")));
    return true;
}
#endif
