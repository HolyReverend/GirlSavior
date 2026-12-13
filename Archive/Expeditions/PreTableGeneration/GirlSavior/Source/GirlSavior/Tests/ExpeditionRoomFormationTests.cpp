#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyGraph.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "Misc/AutomationTest.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FGirlSaviorRoomFormationTest, "GirlSavior.Expeditions.RoomFormation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FGirlSaviorRoomFormationTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
    OutNames = {TEXT("StartingGathering"), TEXT("BorderlandGathering"), TEXT("Shotgun"), TEXT("AssaultRifle"),
        TEXT("Stonebreaker"), TEXT("Reconnaissance")};
    OutCommands = {TEXT("ResourceGathering.Weapon ResourceGathering"), TEXT("ResourceGathering.Borderland ResourceGatheringBorderland"),
        TEXT("WeaponSearch.Shotgun SupplyVault"), TEXT("WeaponSearch.AssaultRifle AbandonedGuardroom"),
        TEXT("Hunt.Stonebreaker HuntStonebreaker"), TEXT("Reconnaissance.Borderland ReconnaissanceBorderland")};
}

bool FGirlSaviorRoomFormationTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    FText Error;
    FString MissionId;
    FString CatalogStem;
    if (!Parameters.Split(TEXT(" "), &MissionId, &CatalogStem))
    {
        AddError(TEXT("Expected the mission ID and historical catalog stem"));
        return false;
    }
    const FString CatalogPath = FString::Printf(
        TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_%sRoomFormation.DA_ExpeditionAssembly_%sRoomFormation"),
        *CatalogStem, *CatalogStem);
    const TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> HistoricalCatalog{FSoftObjectPath(CatalogPath)};
    const auto* Definition = Camp && Camp->ExpeditionCatalog
        ? Camp->ExpeditionCatalog->FindUniqueExpedition(FName(*MissionId), Error) : nullptr;
    const auto* Catalog = Definition ? HistoricalCatalog.LoadSynchronous() : nullptr;
    if (!TestTrue(TEXT("The historical room formation catalog is loadable for this mission"),
        Catalog && Catalog->MissionId == Definition->MissionId && !Catalog->bUseFiniteEncounters && Camp->ProgressionRules))
    {
        return false;
    }

    for (const FString& ValidationError : Catalog->GetAssemblyValidationErrors())
    {
        AddError(ValidationError);
    }
    const auto* Shell = Catalog->DestinationMap.LoadSynchronous();
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    if (Shell && Shell->PersistentLevel)
    {
        for (const AActor* Actor : Shell->PersistentLevel->Actors)
        {
            if ((Route = Cast<AGirlSaviorExpeditionRoute>(Actor)))
            {
                break;
            }
        }
    }
    TestTrue(TEXT("The saved shell registers this exact catalog"), Route && Route->SupportsGeneratedCatalog(Catalog));

    const bool bGathering = Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    TMap<int32, int32> ShapesByLength;
    int32 CompactJunctions = 0;
    for (const auto& Shape : Catalog->Shapes)
    {
        if (!Shape.bAllowNewDepartures)
        {
            continue;
        }
        ++ShapesByLength.FindOrAdd(Shape.PathLength);
        const FString Case = Shape.ShapeId.ToString();
        const int32 PhysicalPathLength = (3 * Shape.PathLength + 1) / 2;
        const int32 ExtraBaseRooms = bGathering ? (Shape.PathLength <= 10 ? 1 : 2) : 0;
        TestEqual(Case + TEXT(" has the required physical path length"), Shape.PrimaryPath.Num(), PhysicalPathLength);
        TestEqual(Case + TEXT(" has the required second path length"), Shape.AlternatePath.Num(),
            bGathering ? PhysicalPathLength : 0);
        TestEqual(Case + TEXT(" has the required physical layout size"), Shape.Slots.Num(),
            (3 * (Shape.PathLength + ExtraBaseRooms) + 1) / 2);

        FName InvalidSlot;
        FString Reason;
        TestTrue(Case + TEXT(" matches the expanded graph contract"),
            ValidateExpandedAssemblyGraph(Shape, *Catalog, InvalidSlot, Reason));
        auto MissingCheckpoint = Shape;
        MissingCheckpoint.SmallTransitionCheckpointSlotId = NAME_None;
        TestFalse(Case + TEXT(" rejects missing checkpoint selection"),
            ValidateExpandedAssemblyGraph(MissingCheckpoint, *Catalog, InvalidSlot, Reason));
        auto WrongCheckpoint = Shape;
        WrongCheckpoint.SmallTransitionCheckpointSlotId = Shape.PrimaryPath[0];
        TestFalse(Case + TEXT(" rejects using a core room as the transition checkpoint"),
            ValidateExpandedAssemblyGraph(WrongCheckpoint, *Catalog, InvalidSlot, Reason));
        if (bGathering && Shape.PathLength == 9)
        {
            auto StartCheckpoint = Shape;
            for (auto& Slot : StartCheckpoint.Slots)
            {
                if (IsSmallTransitionRole(Slot.RoleId))
                {
                    Slot.bSkipEntryCheckpoint = Slot.SlotId != Shape.PrimaryPath[1];
                }
            }
            StartCheckpoint.SmallTransitionCheckpointSlotId = Shape.PrimaryPath[1];
            TestFalse(Case + TEXT(" rejects a correctly marked small checkpoint next to the protected start"),
                ValidateExpandedAssemblyGraph(StartCheckpoint, *Catalog, InvalidSlot, Reason));
        }

        for (const auto& Slot : Shape.Slots)
        {
            if (IsSmallTransitionRole(Slot.RoleId))
            {
                TestEqual(Case + TEXT(" preserves a 12 m connector"), Slot.MaximumFootprint, FIntPoint(12, 12));
                TestEqual(Case + TEXT(" enables only the selected entry checkpoint"), Slot.bSkipEntryCheckpoint,
                    Slot.SlotId != Shape.SmallTransitionCheckpointSlotId);
            }
            if ((Slot.RoleId == TEXT("Fork") || Slot.RoleId == TEXT("Merge"))
                && Slot.MaximumFootprint == FIntPoint(18, 18))
            {
                ++CompactJunctions;
            }
        }
    }
    for (int32 Length = 9; Length <= 12; ++Length)
    {
        TestTrue(FString::Printf(TEXT("Base length %d keeps more than one departure"), Length),
            ShapesByLength.FindRef(Length) >= 2);
    }
    if (bGathering)
    {
        TestTrue(TEXT("The Gathering catalog includes compatible medium junctions"), CompactJunctions > 0);
    }

    FGirlSaviorCampaignState Campaign;
    Campaign.UnlockedWeaponIds.Add(GirlSavior::Weapons::GetStarterWeaponId());
    FGirlSaviorExpeditionLaunch BaseLaunch;
    BaseLaunch.MissionId = Definition->MissionId;
    BaseLaunch.MissionDefinition = FSoftObjectPath(Definition);
    BaseLaunch.MissionSpec = Definition->MakeSpec();
    BaseLaunch.MissionSpec.LaunchPolicy.AssemblyCatalog = HistoricalCatalog;
    BaseLaunch.ExpeditionMap = BaseLaunch.MissionSpec.DestinationMap;
    BaseLaunch.CampMap = Camp->CampMap;
    BaseLaunch.WeaponTable = Camp->WeaponTable;
    BaseLaunch.PermanentBuild.ExperienceRules = Camp->ProgressionRules->ExperienceRules;
    if (!TestTrue(TEXT("The departure uses the saved type profile"), Camp->ExpeditionCatalog->TryResolveDepartureType(
            BaseLaunch.MissionSpec.Mode, BaseLaunch.TypeSnapshot, Error)))
    {
        return false;
    }

    const bool bWeaponSearch = Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch;
    for (int32 Mode = 0; Mode < (bWeaponSearch ? 2 : 1); ++Mode)
    {
        if (Mode == 1)
        {
            Campaign.UnlockedWeaponIds.Add(BaseLaunch.MissionSpec.RewardWeaponId);
        }
        for (int32 Seed = 0; Seed < 8; ++Seed)
        {
            auto Launch = BaseLaunch;
            Launch.RunId = FGuid::NewGuid();
            Launch.bReplayForResources = Mode == 1;
            if (!TestTrue(FString::Printf(TEXT("Mode %d seed %d fits the generated shell"), Mode, Seed),
                TryPrepareGeneratedExpeditionLaunch(HistoricalCatalog, Campaign, Seed, Launch, Error)
                && Launch.IsGeneratedLayout() && Launch.ValidateMission(Error)))
            {
                AddError(Error.ToString());
                return false;
            }
            const auto& Record = *Launch.AssemblyRecord;
            TestEqual(TEXT("The recorded catalog is the exact historical departure catalog"), Record.Catalog, FSoftObjectPath(Catalog));
            TestTrue(TEXT("The recorded length is physical"), Record.Layout.PathLength >= 14);
        }
    }
    return true;
}

#endif
