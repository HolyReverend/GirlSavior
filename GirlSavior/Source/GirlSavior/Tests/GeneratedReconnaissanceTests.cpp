#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "Misc/AutomationTest.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

namespace
{
using namespace GirlSavior::ExpeditionAssembly;

const FName SurveyMission(TEXT("Reconnaissance.Borderland"));
const FName SurveyObjective(TEXT("Reconnaissance.Borderland.Survey"));
const FName FirstLandmark(TEXT("Reconnaissance.Borderland.Marker.First"));
const FName SecondLandmark(TEXT("Reconnaissance.Borderland.Marker.Second"));
const FName FinalGate(TEXT("Reconnaissance.Borderland.Gate.Final"));
const FName LandmarkSourceKind(TEXT("ReconnaissanceLandmark"));
const FSoftObjectPath SurveyShell(TEXT("/Game/Maps/TestMaps/ReconnaissanceBorderlandGenerated.ReconnaissanceBorderlandGenerated"));
const FSoftObjectPath HistoricalSurveyCatalog(
    TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_ReconnaissanceBorderlandRoomFormation.DA_ExpeditionAssembly_ReconnaissanceBorderlandRoomFormation"));

struct FGeneratedSurveyFixture
{
    const UGirlSaviorExpeditionDefinition* Card = nullptr;
    UGirlSaviorExpeditionAssemblyCatalog* Catalog = nullptr;
    FGirlSaviorExpeditionLaunch CardLaunch;
    FGirlSaviorCampaignState Campaign;

    bool Load(FAutomationTestBase& Test, bool bUseHistoricalCatalog = false)
    {
        const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
        FText Error;
        Card = Camp && Camp->ExpeditionCatalog ? Camp->ExpeditionCatalog->FindUniqueExpedition(SurveyMission, Error) : nullptr;
        if (!Test.TestNotNull(TEXT("The saved Table lists Borderland Reconnaissance"), Card)
            || !Test.TestNotNull(TEXT("Camp progression rules load"), Camp->ProgressionRules.Get())
            || !Test.TestEqual(TEXT("The saved survey policy is Generated"), Card->LaunchPolicy.Policy,
                EGirlSaviorExpeditionLaunchPolicy::Generated))
        {
            return false;
        }
        Catalog = bUseHistoricalCatalog ? TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>(HistoricalSurveyCatalog).LoadSynchronous()
            : Card->LaunchPolicy.AssemblyCatalog.LoadSynchronous();
        if (!Test.TestNotNull(TEXT("The saved survey assembly catalog loads"), Catalog))
        {
            return false;
        }
        Campaign.CampBuildings.ExpeditionTableLevel = 2;
        Campaign.UnlockedWeaponIds.AddUnique(GirlSavior::Weapons::GetStarterWeaponId());
        CardLaunch.RunId = FGuid::NewGuid();
        CardLaunch.MissionId = Card->MissionId;
        CardLaunch.MissionDefinition = FSoftObjectPath(Card);
        CardLaunch.MissionSpec = Card->MakeSpec();
        CardLaunch.ExpeditionMap = Card->DestinationMap;
        CardLaunch.CampMap = Camp->CampMap;
        CardLaunch.WeaponTable = Camp->WeaponTable;
        CardLaunch.PermanentBuild.ExperienceRules = Camp->ProgressionRules->ExperienceRules;
        return Test.TestTrue(TEXT("The Table can resolve the saved Reconnaissance type snapshot"),
            Camp->ExpeditionCatalog->TryResolveDepartureType(CardLaunch.MissionSpec.Mode, CardLaunch.TypeSnapshot, Error));
    }

    bool Prepare(int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& Error) const
    {
        Launch = CardLaunch;
        return TryPrepareGeneratedExpeditionLaunch(TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>(Catalog),
            Campaign, Seed, Launch, Error);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedSurveySavedCatalogTest, "GirlSavior.Expeditions.Reconnaissance.Generated.SavedCatalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedSurveySavedCatalogTest::RunTest(const FString& Parameters)
{
    FGeneratedSurveyFixture Fixture;
    if (!Fixture.Load(*this))
    {
        return false;
    }
    TestEqual(TEXT("The catalog owns the exact survey objective"), Fixture.Catalog->ObjectiveId, SurveyObjective);
    TestEqual(TEXT("The catalog's region is the region of departure"), Fixture.Catalog->RegionId, FName(TEXT("Abyss.Start")));
    TestTrue(TEXT("The catalog retains the original authored card as fallback"), Fixture.Catalog->FallbackDefinition.LoadSynchronous() == Fixture.Card
        && Fixture.Card->DestinationMap.ToSoftObjectPath().GetLongPackageFName() == TEXT("/Game/Maps/TestMaps/ReconnaissanceBorderland"));
    TestTrue(TEXT("The eligible card uses the exact generated shell"), Fixture.Catalog->DestinationMap.ToSoftObjectPath() == SurveyShell);
    const UWorld* World = Fixture.Catalog->DestinationMap.LoadSynchronous();
    if (!TestNotNull(TEXT("The generated survey world loads"), World) || !World->PersistentLevel)
    {
        return false;
    }
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    for (const AActor* Actor : World->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor))
        {
            TestNull(TEXT("The shell has a single route"), Route);
            Route = Candidate;
        }
    }
    if (!TestNotNull(TEXT("The shell has its own Reconnaissance route"), Route))
    {
        return false;
    }
    const auto& Survey = Route->FixedReconnaissanceRoute;
    TestTrue(TEXT("The shell binds the ordered local landmark payload without an authored room manifest"),
        Route->MissionId == SurveyMission && Route->SupportsGeneratedCatalog(Fixture.Catalog) && !Survey.Layout
        && Survey.FirstLandmark && Survey.FirstLandmark->SourceId == FirstLandmark && Survey.FirstLandmark->GetLevel() == World->PersistentLevel
        && Survey.SecondLandmark && Survey.SecondLandmark->SourceId == SecondLandmark && Survey.SecondLandmark->GetLevel() == World->PersistentLevel);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedSurveyShapeTest, "GirlSavior.Expeditions.Reconnaissance.Generated.LinearSurvey",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedSurveyShapeTest::RunTest(const FString& Parameters)
{
    FGeneratedSurveyFixture Fixture;
    if (!Fixture.Load(*this, true))
    {
        return false;
    }
    TMap<int32, TSet<FName>> ShapesByLength;
    constexpr int32 SeedsPerProgressionState = 64;
    for (int32 Sample = 0; Sample < 2 * SeedsPerProgressionState; ++Sample)
    {
        if (Sample == SeedsPerProgressionState)
        {
            // Exercise the selector's upper bound with a synthetic progression fixture.
            Fixture.Campaign.Progression.BankedExperience = 100000;
            Fixture.Campaign.UnlockedWeaponIds.Append({TEXT("Shotgun"), TEXT("AssaultRifle")});
            Fixture.Campaign.RescuedHeroineIds.Append({TEXT("Liora"), TEXT("Ida"), TEXT("Saira")});
            auto& Progression = Fixture.Campaign.Progression;
            for (const FName WeaponId : Fixture.Campaign.UnlockedWeaponIds)
            {
                auto& Ranks = Progression.WeaponRanks.Add(WeaponId);
                Ranks.DamageRank = 3;
                Ranks.AttackRateRank = 3;
            }
            Progression.LioraChainLightningRank = 9;
            Progression.LioraStaticTraceRank = 9;
            Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::MaximumHealth, 3);
            Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::WalkSpeed, 3);
            Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::PhysicalResistance, 3);
            Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::MagicalResistance, 3);
        }
        FText Error;
        FGirlSaviorExpeditionLaunch Launch;
        if (!TestTrue(FString::Printf(TEXT("Sample %d admits a generated survey"), Sample),
            Fixture.Prepare(Sample % SeedsPerProgressionState, Launch, Error) && Launch.IsGeneratedLayout()
            && !Launch.AssemblyRecord->RuntimePlan.IsValid() && Launch.ValidateMission(Error)))
        {
            AddInfo(Error.ToString());
            return false;
        }
        const auto& Layout = Launch.AssemblyRecord->Layout;
        const int32 BasePathLength = Launch.AssemblyRecord->RequestedPathLength;
        const auto* Early = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == TEXT("EarlyExit"); });
        const auto* First = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.ObjectiveId == FirstLandmark; });
        const auto* Second = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.ObjectiveId == SecondLandmark; });
        const auto* Final = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == TEXT("FinalExit"); });
        if (!TestTrue(TEXT("One main path contains both landmarks, early refuge and final exit"),
            Early && First && Second && Final && Layout.Rooms.Num() == Layout.PathLength && Layout.Connections.Num() == Layout.PathLength - 1
            && Layout.PathLength == (3 * BasePathLength + 1) / 2 && Launch.MissionSpec.Rooms.Num() == Layout.PathLength
            && !Layout.bHasPocket && !Layout.Puzzle.IsSet()))
        {
            return false;
        }
        const auto& Steps = Launch.MissionSpec.Rooms;
        const auto FindIndex = [&Steps](FName RoomId)
        {
            return Steps.IndexOfByPredicate([RoomId](const auto& Step) { return Step.RoomId == RoomId; });
        };
        const int32 EarlyIndex = FindIndex(Early->SlotId);
        const int32 FirstIndex = FindIndex(First->SlotId);
        TestTrue(TEXT("Refuge lies before both ordered landmarks and the final exit"), EarlyIndex > 0 && EarlyIndex < FirstIndex
            && FirstIndex < Steps.Num() - 2 && Steps[Steps.Num() - 2].RoomId == Second->SlotId && Steps.Last().RoomId == Final->SlotId);
        TestFalse(TEXT("The survey uses pass-through room rules"), Steps.ContainsByPredicate([](const auto& Step)
            { return Step.Rule != EGirlSaviorExpeditionRoomRule::PassThrough; }));
        const auto IsGate = [](const auto& Link) { return Link.InsertKind == EGirlSaviorRoomInsert::Gate; };
        const auto* Gate = Layout.Connections.FindByPredicate(IsGate);
        TestTrue(TEXT("Only the final objective gate restricts the route"), Gate && Gate->ConnectionId == FinalGate
            && Gate->GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective
            && ((Gate->First.RoomInstanceId == Second->SlotId && Gate->Second.RoomInstanceId == Final->SlotId)
                || (Gate->Second.RoomInstanceId == Second->SlotId && Gate->First.RoomInstanceId == Final->SlotId))
            && Layout.Connections.FilterByPredicate(IsGate).Num() == 1);
        ShapesByLength.FindOrAdd(BasePathLength).Add(Layout.ShapeId);
    }
    const auto& Tuning = Fixture.CardLaunch.TypeSnapshot.Tuning;
    TestEqual(TEXT("The sample covers all current Reconnaissance lengths"), ShapesByLength.Num(),
        Tuning.MaximumPathLength - Tuning.MinimumPathLength + 1);
    for (const auto& [Length, Shapes] : ShapesByLength)
    {
        const auto Available = Fixture.Catalog->Shapes.FilterByPredicate([Length](const auto& Shape)
            { return Shape.PathLength == Length && Shape.bAllowNewDepartures; });
        TestEqual(FString::Printf(TEXT("Length %d admits each enabled shape"), Length), Shapes.Num(), Available.Num());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedSurveyRestoreTest, "GirlSavior.Expeditions.Reconnaissance.Generated.CheckpointAndFallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedSurveyRestoreTest::RunTest(const FString& Parameters)
{
    FGeneratedSurveyFixture Fixture;
    if (!Fixture.Load(*this, true))
    {
        return false;
    }
    FText Error;
    FGirlSaviorExpeditionLaunch Launch;
    if (!TestTrue(TEXT("The historical catalog prepares a survey in the legacy layout format"),
        Fixture.Prepare(0, Launch, Error) && Launch.IsGeneratedLayout() && !Launch.AssemblyRecord->RuntimePlan.IsValid()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    const UWorld* World = Fixture.Catalog->DestinationMap.LoadSynchronous();
    const AGirlSaviorExpeditionRoute* ShellRoute = nullptr;
    if (World && World->PersistentLevel)
    {
        for (const AActor* Actor : World->PersistentLevel->Actors)
        {
            if ((ShellRoute = Cast<AGirlSaviorExpeditionRoute>(Actor)))
            {
                break;
            }
        }
    }
    if (!TestTrue(TEXT("Saved extraction sources are available"), ShellRoute && ShellRoute->EarlyExtraction && ShellRoute->FinalExtraction))
    {
        return false;
    }

    // The destination adds these source bindings when it places the saved actors.
    auto Recorded = MakeShared<FGirlSaviorExpeditionLayoutRecord>(*Launch.AssemblyRecord);
    for (const auto& Room : Recorded->Layout.Rooms)
    {
        if (Room.RoleId == TEXT("EarlyExit"))
        {
            Recorded->Sources.Add({Room.SlotId, Room.RoleId, ShellRoute->EarlyExtraction->SourceId});
        }
        if (Room.RoleId == TEXT("FinalExit"))
        {
            Recorded->Sources.Add({Room.SlotId, Room.RoleId, ShellRoute->FinalExtraction->SourceId});
        }
        if (Room.RoleId == TEXT("ReconLandmark"))
        {
            Recorded->Sources.Add({Room.SlotId, LandmarkSourceKind, Room.ObjectiveId});
        }
    }
    Launch.AssemblyRecord = Recorded;
    FGirlSaviorExpeditionCheckpoint Checkpoint;
    Checkpoint.RunId = Launch.RunId;
    Checkpoint.MissionId = Launch.MissionId;
    Checkpoint.RunType = EGirlSaviorExpeditionResultRunType::Reconnaissance;
    Checkpoint.TypeSnapshot = Launch.TypeSnapshot;
    Checkpoint.DestinationMap = SurveyShell;
    Checkpoint.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks;
    Checkpoint.Objective.ObjectiveId = SurveyObjective;
    Checkpoint.Objective.TargetCount = 2;
    Checkpoint.Reconnaissance = Launch.MissionSpec.Reconnaissance;
    Checkpoint.ReconnaissanceFinalGateId = FinalGate;
    FString Reason;
    if (!TestTrue(TEXT("The checkpoint records the ready generated route"), TryCaptureGeneratedCheckpointLayout(Launch, Checkpoint, Reason)))
    {
        AddInfo(Reason);
        return false;
    }

    auto Resumed = Fixture.CardLaunch;
    Resumed.MissionSpec.LaunchPolicy = {};
    ++Resumed.TypeSnapshot.Revision;
    if (!TestTrue(TEXT("Policy rollback and an updated type profile preserve generated Continue"),
        TryPrepareGeneratedCheckpointLaunch(Checkpoint, Resumed, Error) && Resumed.IsGeneratedLayout()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    const auto& Actual = *Resumed.AssemblyRecord;
    TestTrue(TEXT("Continue preserves route geometry, entrances, waves and both landmark bindings"),
        Actual.Layout.ShapeId == Recorded->Layout.ShapeId && Actual.Layout.Rooms == Recorded->Layout.Rooms
        && Actual.Layout.Connections == Recorded->Layout.Connections && Actual.Layout.WallCaps == Recorded->Layout.WallCaps
        && Actual.Sources == Recorded->Sources && Resumed.RunId == Checkpoint.RunId);
    TestTrue(TEXT("Continue preserves the saved Reconnaissance type snapshot"), Resumed.TypeSnapshot == Checkpoint.TypeSnapshot);

    auto Changed = Checkpoint;
    for (auto& Source : Changed.Route.Sources)
    {
        if (Source.Kind == LandmarkSourceKind)
        {
            Source.SourceId = Source.SourceId == FirstLandmark ? SecondLandmark : FirstLandmark;
        }
    }
    auto Rejected = Fixture.CardLaunch;
    TestFalse(TEXT("Continue rejects swapped landmark sources"), TryPrepareGeneratedCheckpointLaunch(Changed, Rejected, Error));

    {
        TGuardValue TemplatesGuard(Fixture.Catalog->Templates, TArray<FGirlSaviorExpeditionAssemblyTemplate>{});
        FGirlSaviorExpeditionLaunch Fallback;
        TestTrue(TEXT("Unavailable generation uses the same survey's verified authored route"), Fixture.Prepare(0, Fallback, Error)
            && !Fallback.IsGeneratedLayout() && Fallback.ExpeditionMap == Fixture.Card->DestinationMap && Fallback.ValidateMission(Error));
        TGuardValue FallbackGuard(Fixture.Catalog->FallbackDefinition, TSoftObjectPtr<UGirlSaviorExpeditionDefinition>{});
        FGirlSaviorExpeditionLaunch Neither;
        TestFalse(TEXT("The preparer rejects departure when neither candidate is valid"), Fixture.Prepare(0, Neither, Error));
        TestFalse(TEXT("Rejection supplies no generated route"), Neither.IsGeneratedLayout());
    }
    TGuardValue FallbackGuard(Fixture.Catalog->FallbackDefinition, TSoftObjectPtr<UGirlSaviorExpeditionDefinition>{});
    auto Shapes = Fixture.Catalog->Shapes;
    for (auto& Shape : Shapes)
    {
        for (auto& Slot : Shape.Slots)
        {
            if (Slot.RoleId == TEXT("ReconLandmark"))
            {
                Slot.ObjectiveId = Slot.ObjectiveId == FirstLandmark ? SecondLandmark : FirstLandmark;
            }
        }
    }
    {
        TGuardValue ShapesGuard(Fixture.Catalog->Shapes, MoveTemp(Shapes));
        TestFalse(TEXT("Departure rejects layouts that reverse the survey identities"), Fixture.Prepare(0, Rejected, Error));
    }
    Shapes = Fixture.Catalog->Shapes;
    for (auto& Shape : Shapes)
    {
        for (auto& Link : Shape.Links)
        {
            if (Link.ConnectionId == FinalGate)
            {
                Link.InsertKind = EGirlSaviorRoomInsert::Arch;
                Link.GatePurpose = EGirlSaviorExpeditionGatePurpose::None;
            }
        }
    }
    TGuardValue ShapesGuard(Fixture.Catalog->Shapes, MoveTemp(Shapes));
    TestFalse(TEXT("Departure rejects layouts that leave the final exit ungated"), Fixture.Prepare(0, Rejected, Error));
    return true;
}

#endif
