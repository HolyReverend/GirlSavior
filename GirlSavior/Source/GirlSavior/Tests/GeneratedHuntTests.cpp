#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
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

const FName HuntMissionId(TEXT("Hunt.Stonebreaker"));
const FName HuntTargetId(TEXT("Hunt.Stonebreaker.Target"));
const FName HuntTargetRoomRole(TEXT("HuntTarget"));
const FName FinalExitRoomRole(TEXT("FinalExit"));
const FSoftObjectPath HuntCatalogPath(TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_HuntStonebreakerRoomFormation.DA_ExpeditionAssembly_HuntStonebreakerRoomFormation"));
const FSoftObjectPath HuntEncounterCatalogPath(TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_HuntStonebreakerEncounterRebalance.DA_ExpeditionAssembly_HuntStonebreakerEncounterRebalance"));
const FSoftObjectPath LegacyHuntCatalogPath(TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_HuntStonebreakerMediumRooms.DA_ExpeditionAssembly_HuntStonebreakerMediumRooms"));
const FSoftObjectPath HuntShellPath(TEXT("/Game/Maps/TestMaps/HuntStonebreakerGenerated.HuntStonebreakerGenerated"));

struct FGeneratedHuntFixture
{
    const UGirlSaviorCampDefinition* Camp = nullptr;
    const UGirlSaviorExpeditionDefinition* Card = nullptr;
    UGirlSaviorExpeditionAssemblyCatalog* Catalog = nullptr;
    FGirlSaviorExpeditionLaunch CardLaunch;
    FGirlSaviorCampaignState Campaign;

    bool Load(FAutomationTestBase& Test)
    {
        Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
        FText Error;
        Card = Camp && Camp->ExpeditionCatalog ? Camp->ExpeditionCatalog->FindUniqueExpedition(HuntMissionId, Error) : nullptr;
        if (!Test.TestNotNull(TEXT("The saved Table lists the exact Hunt card"), Card)
            || !Test.TestNotNull(TEXT("Camp progression rules load"), Camp->ProgressionRules.Get())
            || !Test.TestTrue(TEXT("The card uses Generated policy"), Card->LaunchPolicy.Policy == EGirlSaviorExpeditionLaunchPolicy::Generated)
            || !Test.TestTrue(TEXT("The card references the current registered Hunt catalog"),
                Card->LaunchPolicy.AssemblyCatalog.ToSoftObjectPath() == HuntEncounterCatalogPath))
        {
            return false;
        }

        Catalog = Cast<UGirlSaviorExpeditionAssemblyCatalog>(HuntCatalogPath.TryLoad());
        if (!Test.TestNotNull(TEXT("The Step 36 assembly catalog still loads"), Catalog))
        {
            return false;
        }

        Campaign.UnlockedWeaponIds.AddUnique(GirlSavior::Weapons::GetStarterWeaponId());
        CardLaunch.RunId = FGuid::NewGuid();
        CardLaunch.MissionId = Card->MissionId;
        CardLaunch.MissionDefinition = FSoftObjectPath(Card);
        CardLaunch.MissionSpec = Card->MakeSpec();
        CardLaunch.ExpeditionMap = Card->DestinationMap;
        CardLaunch.CampMap = Camp->CampMap;
        CardLaunch.WeaponTable = Camp->WeaponTable;
        CardLaunch.PermanentBuild.ExperienceRules = Camp->ProgressionRules->ExperienceRules;
        return Test.TestTrue(TEXT("The Table can resolve the saved Hunt type snapshot"),
            Camp->ExpeditionCatalog->TryResolveDepartureType(CardLaunch.MissionSpec.Mode, CardLaunch.TypeSnapshot, Error));
    }

    bool Prepare(int32 Seed, FGirlSaviorExpeditionLaunch& Launch, FText& Error) const
    {
        Launch = CardLaunch;
        return TryPrepareGeneratedExpeditionLaunch(TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>(HuntCatalogPath),
            Campaign, Seed, Launch, Error);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedHuntSavedCatalogTest, "GirlSavior.EliteHunt.Generated.SavedCatalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedHuntSavedCatalogTest::RunTest(const FString& Parameters)
{
    FGeneratedHuntFixture Fixture;
    if (!Fixture.Load(*this))
    {
        return false;
    }

    const auto& Spec = Fixture.CardLaunch.MissionSpec;
    TestTrue(TEXT("Hunt mode and profile are saved"), Spec.Mode == EGirlSaviorExpeditionMode::Hunt
        && Fixture.Catalog->Profile == EGirlSaviorExpeditionSelectionProfile::Hunt);
    TestEqual(TEXT("The mission retains its rescue prerequisite"), Spec.Hunt.RequiredRescuedHeroineId, FName(TEXT("Liora")));
    TestEqual(TEXT("The card and the catalog use the exact same marked identity"), Spec.Hunt.TargetInstanceId, HuntTargetId);
    TestEqual(TEXT("Exact catalog objective"), Fixture.Catalog->ObjectiveId, HuntTargetId);
    TestEqual(TEXT("Exact authored destination"), Fixture.Card->DestinationMap.ToSoftObjectPath().GetLongPackageFName(),
        FName(TEXT("/Game/Maps/TestMaps/HuntStonebreaker")));
    TestTrue(TEXT("The fallback retains the original card"), Fixture.Catalog->FallbackDefinition.LoadSynchronous() == Fixture.Card);
    TestTrue(TEXT("The shell uses the registered generated map"), Fixture.Catalog->DestinationMap.ToSoftObjectPath() == HuntShellPath);

    const auto* Shell = Fixture.Catalog->DestinationMap.LoadSynchronous();
    if (!TestNotNull(TEXT("The generated Hunt map loads"), Shell) || !Shell->PersistentLevel)
    {
        return false;
    }
    int32 MarkedActorCount = 0;
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    for (const AActor* Actor : Shell->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor))
        {
            TestNull(TEXT("The shell has a single route"), Route);
            Route = Candidate;
        }
        MarkedActorCount += Actor && Actor->ActorHasTag(HuntTargetId) ? 1 : 0;
    }
    TestEqual(TEXT("One saved actor carries the exact marked identity"), MarkedActorCount, 1);
    TestTrue(TEXT("The route points to the saved elite of the required role"), Route && Route->MarkedHuntTarget
        && Route->MarkedHuntTarget->ActorHasTag(HuntTargetId) && Route->MarkedHuntTarget->Definition
        && Route->MarkedHuntTarget->Definition->Role == Spec.Hunt.TargetRole);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedHuntSeedBatchTest, "GirlSavior.EliteHunt.Generated.SeedBatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedHuntSeedBatchTest::RunTest(const FString& Parameters)
{
    FGeneratedHuntFixture Fixture;
    if (!Fixture.Load(*this))
    {
        return false;
    }

    TMap<int32, TSet<FIntPoint>> ArenaCentersByLength;
    TMap<int32, TSet<FString>> OrdinaryProfilesByLength;
    TSet<FName> ArenaVariants;
    int32 Blockers = 0;
    FText Error;
    constexpr int32 SeedsPerProgressionState = 64;
    for (int32 Sample = 0; Sample < 2 * SeedsPerProgressionState; ++Sample)
    {
        if (Sample == SeedsPerProgressionState)
        {
            Fixture.Campaign.Progression.BankedExperience = 100000;
            Fixture.Campaign.UnlockedWeaponIds.Append({TEXT("Shotgun"), TEXT("AssaultRifle")});
            Fixture.Campaign.RescuedHeroineIds.Append({TEXT("Liora"), TEXT("Ida"), TEXT("Saira")});
        }
        const int32 Seed = Sample % SeedsPerProgressionState;
        FGirlSaviorExpeditionLaunch Launch;
        if (!TestTrue(FString::Printf(TEXT("Seed %d admits a generated departure"), Seed), Fixture.Prepare(Seed, Launch, Error)
            && Launch.IsGeneratedLayout() && Launch.ValidateMission(Error)))
        {
            AddInfo(Error.ToString());
            return false;
        }
        const auto& Layout = Launch.AssemblyRecord->Layout;
        const int32 BasePathLength = Launch.AssemblyRecord->RequestedPathLength;
        const auto* Arena = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == HuntTargetRoomRole; });
        const auto* Final = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == FinalExitRoomRole; });
        if (!TestNotNull(TEXT("The layout contains the reserved arena"), Arena)
            || !TestNotNull(TEXT("The layout contains the final exit"), Final)
            || !TestTrue(TEXT("The Hunt uses one linear room sequence"), Layout.Rooms.Num() == Layout.PathLength
                && Layout.PathLength == (3 * BasePathLength + 1) / 2
                && Layout.Connections.Num() == Layout.PathLength - 1 && Launch.MissionSpec.Rooms.Num() == Layout.PathLength
                && !Layout.bHasPocket && Layout.GridStepCm == 100.0))
        {
            return false;
        }
        TestEqual(TEXT("The arena holds the exact objective"), Arena->ObjectiveId, HuntTargetId);
        TestTrue(TEXT("The arena carries no ordinary or rescue wave"), Arena->WaveProfile.IsNull() && Arena->ActiveRescueWaveProfile.IsNull());
        TestTrue(TEXT("The penultimate room requires the marked elite"),
            Launch.MissionSpec.Rooms[Layout.PathLength - 2].RoomId == Arena->SlotId
            && Launch.MissionSpec.Rooms[Layout.PathLength - 2].Rule == EGirlSaviorExpeditionRoomRule::DefeatMarkedElite);
        TestTrue(TEXT("The final room is a pass-through"), Launch.MissionSpec.Rooms.Last().RoomId == Final->SlotId
            && Launch.MissionSpec.Rooms.Last().Rule == EGirlSaviorExpeditionRoomRule::PassThrough);
        int32 GateCount = 0;
        for (const auto& Link : Layout.Connections)
        {
            if (Link.InsertKind == EGirlSaviorRoomInsert::Gate)
            {
                if (Link.GatePurpose == EGirlSaviorExpeditionGatePurpose::Puzzle)
                {
                    TestTrue(TEXT("The blocking condition belongs to the compact passage"), Layout.Puzzle.IsSet()
                        && Layout.Puzzle->GateConnectionId == Link.ConnectionId
                        && Layout.Puzzle->RoomId == Launch.MissionSpec.Rooms[Layout.PathLength - 4].RoomId
                        && Layout.Puzzle->Tier == 1 && Layout.Puzzle->Role == EGirlSaviorExpeditionPuzzleRole::Blocking);
                    ++Blockers;
                    AddInfo(FString::Printf(TEXT("Hunt blocker seed %d sample %d"), Seed, Sample));
                    continue;
                }
                ++GateCount;
                TestTrue(TEXT("The objective gate directly links the arena and final exit"), Link.GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective
                    && ((Link.First.RoomInstanceId == Arena->SlotId && Link.Second.RoomInstanceId == Final->SlotId)
                        || (Link.Second.RoomInstanceId == Arena->SlotId && Link.First.RoomInstanceId == Final->SlotId)));
            }
        }
        TestEqual(TEXT("One objective gate"), GateCount, 1);
        TestEqual(TEXT("Exactly one gate per active condition"),
            Layout.Connections.FilterByPredicate([](const auto& Link) { return Link.InsertKind == EGirlSaviorRoomInsert::Gate; }).Num(),
            1 + int32(Layout.Puzzle.IsSet()));
        FString ProfileSequence;
        for (const auto& Room : Layout.Rooms)
        {
            if (!Room.WaveProfile.IsNull())
            {
                ProfileSequence += Room.WaveProfile.ToString() + TEXT(";");
            }
        }
        TestFalse(TEXT("The route supplies ordinary waves before the arena"), ProfileSequence.IsEmpty());
        OrdinaryProfilesByLength.FindOrAdd(BasePathLength).Add(MoveTemp(ProfileSequence));
        ArenaCentersByLength.FindOrAdd(BasePathLength).Add(Arena->GridCenter);
        ArenaVariants.Add(Arena->VariantId);

        if (Seed == 0)
        {
            FGirlSaviorExpeditionLaunch Repeated;
            TestTrue(TEXT("The same seed and campaign reproduce the placed rooms, profiles and seams"),
                Fixture.Prepare(Seed, Repeated, Error) && Repeated.IsGeneratedLayout()
                && Repeated.AssemblyRecord->Layout.Rooms == Layout.Rooms
                && Repeated.AssemblyRecord->Layout.Connections == Layout.Connections);
        }
    }

    const auto& Tuning = Fixture.CardLaunch.TypeSnapshot.Tuning;
    TestEqual(TEXT("Starter and advanced Hunts exercise every supported length"),
        ArenaCentersByLength.Num(), Tuning.MaximumPathLength - Tuning.MinimumPathLength + 1);
    for (const auto& [Length, Centers] : ArenaCentersByLength)
    {
        TestTrue(FString::Printf(TEXT("Length %d has visibly different arena locations"), Length), Centers.Num() > 1);
        TestTrue(FString::Printf(TEXT("Length %d varies its ordinary profile sequence"), Length),
            OrdinaryProfilesByLength.FindChecked(Length).Num() > 1);
    }
    TestTrue(TEXT("Ordinary Hunt draws cover the compact puzzle and non-puzzle routes"), Blockers > 0 && Blockers < 128);
    TestEqual(TEXT("The same arena variant survives every route"), ArenaVariants.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedHuntAdmissionTest, "GirlSavior.EliteHunt.Generated.AdmissionRejectsChangedContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedHuntAdmissionTest::RunTest(const FString& Parameters)
{
    FGeneratedHuntFixture Fixture;
    if (!Fixture.Load(*this))
    {
        return false;
    }
    FText Error;
    FGirlSaviorExpeditionLaunch Control;
    if (!TestTrue(TEXT("Control admits the saved layout"), Fixture.Prepare(0, Control, Error) && Control.IsGeneratedLayout()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    const auto* Copy = DuplicateObject(Fixture.Catalog, GetTransientPackage());
    auto WrongCatalog = Fixture.CardLaunch;
    TestFalse(TEXT("An otherwise identical catalog at a different asset path cannot depart"),
        TryPrepareGeneratedExpeditionLaunch(TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>(FSoftObjectPath(Copy)),
            Fixture.Campaign, 0, WrongCatalog, Error));

    {
        TGuardValue TemplatesGuard(Fixture.Catalog->Templates, TArray<FGirlSaviorExpeditionAssemblyTemplate>{});
        FGirlSaviorExpeditionLaunch Fallback;
        TestTrue(TEXT("Unavailable generation uses the original verified Hunt map"), Fixture.Prepare(0, Fallback, Error)
            && !Fallback.IsGeneratedLayout() && Fallback.ExpeditionMap == Fixture.Card->DestinationMap && Fallback.ValidateMission(Error));
    }
    TGuardValue FallbackGuard(Fixture.Catalog->FallbackDefinition, TSoftObjectPtr<UGirlSaviorExpeditionDefinition>{});
    {
        TGuardValue ShapesGuard(Fixture.Catalog->Shapes, TArray<FGirlSaviorExpeditionAssemblyShape>(Fixture.Catalog->Shapes));
        for (auto& Shape : Fixture.Catalog->Shapes)
        {
            for (auto& Slot : Shape.Slots)
            {
                if (Slot.RoleId == HuntTargetRoomRole)
                {
                    Slot.ObjectiveId = TEXT("Hunt.Stonebreaker.WrongTarget");
                }
            }
        }
        FGirlSaviorExpeditionLaunch WrongTarget;
        TestFalse(TEXT("The launch validator rejects an arena with the wrong target identity"), Fixture.Prepare(0, WrongTarget, Error));
    }
    {
        TGuardValue ShapesGuard(Fixture.Catalog->Shapes, TArray<FGirlSaviorExpeditionAssemblyShape>(Fixture.Catalog->Shapes));
        for (auto& Shape : Fixture.Catalog->Shapes)
        {
            for (auto& Link : Shape.Links)
            {
                if (Link.InsertKind == EGirlSaviorRoomInsert::Gate)
                {
                    Link.InsertKind = EGirlSaviorRoomInsert::Arch;
                    Link.GatePurpose = EGirlSaviorExpeditionGatePurpose::None;
                }
            }
        }
        FGirlSaviorExpeditionLaunch MissingGate;
        TestFalse(TEXT("The launch validator rejects a route that bypasses the target gate"), Fixture.Prepare(0, MissingGate, Error));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHuntHallComparisonTest, "GirlSavior.EliteHunt.Generated.HallComparison",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHuntHallComparisonTest::RunTest(const FString& Parameters)
{
    FGeneratedHuntFixture Fixture;
    if (!Fixture.Load(*this)) { return false; }
    TOptional<FGirlSaviorResolvedExpeditionPuzzle> Comparison;
    for (const int32 Width : {18, 24})
    {
        auto Launch = Fixture.CardLaunch;
        FText Error;
        const FName Id = Width == 18 ? TEXT("Hunt18") : TEXT("Hunt24");
        if (!TryPrepareGeneratedExpeditionLaunch(Fixture.Campaign, 0, FGuid(), EGirlSaviorGeneratedLaunchFault::None,
                Launch, Error, false, false, Id) || !Launch.IsGeneratedLayout() || !Launch.AssemblyRecord->Layout.Puzzle.IsSet())
        {
            AddError(FString::Printf(TEXT("Missing %d m Hunt comparison: %s"), Width, *Error.ToString()));
            return false;
        }
        const auto& Layout = Launch.AssemblyRecord->Layout;
        const auto& Puzzle = Layout.Puzzle.GetValue();
        const auto* Hall = Layout.Rooms.FindByPredicate([&Puzzle](const auto& Row) { return Row.SlotId == Puzzle.RoomId; });
        TestTrue(TEXT("Comparison selects the requested straight hall without waves"),
            Hall && Hall->WaveProfile.IsNull() && Hall->TemplateId == (Width == 18 ? TEXT("Rescue.Room.MediumStraight") : TEXT("Rescue.Room.Straight")));
        if (Comparison.IsSet())
        {
            TestTrue(TEXT("The control keeps puzzle, cache, award and gate identity"), Comparison.GetValue() == Puzzle);
        }
        Comparison = Puzzle;
        if (Width == 18)
        {
            auto* LegacyCatalog = Cast<UGirlSaviorExpeditionAssemblyCatalog>(LegacyHuntCatalogPath.TryLoad());
            if (!TestNotNull(TEXT("Load the compact comparison's historical catalog"), LegacyCatalog)) { return false; }
            auto* Broken = DuplicateObject(LegacyCatalog, GetTransientPackage());
            auto* Variant = Broken->Variants.FindByPredicate([&Puzzle](const auto& Row) { return Row.VariantId == Puzzle.VariantId; });
            if (!TestNotNull(TEXT("Compact door variant"), Variant)) { return false; }
            Variant->PuzzleAnchors.PrimaryAction.SetLocation(FVector(650, 0, 90));
            FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
            TestFalse(TEXT("Reject a request in the through lane"), ValidateResolvedExpeditionLayout(Layout, *Broken, Diagnostics));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedHuntCheckpointTest, "GirlSavior.EliteHunt.Generated.CheckpointLayout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedHuntCheckpointTest::RunTest(const FString& Parameters)
{
    FGeneratedHuntFixture Fixture;
    if (!Fixture.Load(*this))
    {
        return false;
    }
    FText Error;
    TArray<FGirlSaviorExpeditionLaunch> CheckpointLaunches;
    for (const int32 Seed : {0, 29})
    {
        auto Launch = Fixture.CardLaunch;
        if (!TestTrue(TEXT("The historical Hunt catalog generates a layout to checkpoint"),
            TryPrepareGeneratedExpeditionLaunch(TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog>(LegacyHuntCatalogPath),
                Fixture.Campaign, Seed, Launch, Error) && Launch.IsGeneratedLayout()))
        {
            AddInfo(Error.ToString());
            return false;
        }
        TestEqual(TEXT("Historical checkpoint pair covers both gate configurations"), Launch.AssemblyRecord->Layout.Puzzle.IsSet(), Seed == 29);
        CheckpointLaunches.Add(MoveTemp(Launch));
    }

    bool bFoundCurrentPlainLayout = false;
    bool bFoundCurrentBlockerLayout = false;
    constexpr int32 CurrentSeedSearchLimit = 128;
    for (int32 Seed = 0; Seed < CurrentSeedSearchLimit && !(bFoundCurrentPlainLayout && bFoundCurrentBlockerLayout); ++Seed)
    {
        FGirlSaviorExpeditionLaunch Launch;
        if (!Fixture.Prepare(Seed, Launch, Error) || !Launch.IsGeneratedLayout())
        {
            continue;
        }
        bool& bFoundLayout = Launch.AssemblyRecord->Layout.Puzzle.IsSet() ? bFoundCurrentBlockerLayout : bFoundCurrentPlainLayout;
        if (!bFoundLayout)
        {
            bFoundLayout = true;
            AddInfo(FString::Printf(TEXT("Current Hunt checkpoint seed %d selects shape %s"), Seed,
                *Launch.AssemblyRecord->Layout.ShapeId.ToString()));
            CheckpointLaunches.Add(MoveTemp(Launch));
        }
    }
    if (!TestTrue(TEXT("Ordinary Hunt preflight finds both plain and blocker layouts to checkpoint"),
        bFoundCurrentPlainLayout && bFoundCurrentBlockerLayout))
    {
        return false;
    }

    for (auto& Launch : CheckpointLaunches)
    {
        // Live readiness supplies these source rows after placing the shell actors.
        auto Original = MakeShared<FGirlSaviorExpeditionLayoutRecord>(*Launch.AssemblyRecord);
        for (const auto& Room : Original->Layout.Rooms)
        {
            if (Room.RoleId == TEXT("EarlyExit"))
            {
                Original->Sources.Add({Room.SlotId, TEXT("EarlyExit"), TEXT("Hunt.Stonebreaker.EarlyExtraction")});
                Original->Sources.Add({Room.SlotId, TEXT("Cache"), TEXT("Hunt.Stonebreaker.SupplyCache")});
            }
            if (Room.RoleId == HuntTargetRoomRole)
            {
                Original->Sources.Add({Room.SlotId, HuntTargetRoomRole, HuntTargetId});
            }
            if (Room.RoleId == FinalExitRoomRole)
            {
                Original->Sources.Add({Room.SlotId, FinalExitRoomRole, TEXT("Hunt.Stonebreaker.FinalExtraction")});
                Original->Sources.Add({Room.SlotId, TEXT("Cache"), TEXT("Hunt.Stonebreaker.FinalCache")});
            }
        }
        if (Original->Layout.Puzzle.IsSet())
        {
            const auto& Puzzle = Original->Layout.Puzzle.GetValue();
            Original->Sources.Add({Puzzle.RoomId, TEXT("Puzzle"), Puzzle.PuzzleId});
            Original->Sources.Add({Puzzle.RoomId, TEXT("Cache"), Puzzle.CacheId});
        }
        Launch.AssemblyRecord = Original;

        FGirlSaviorExpeditionCheckpoint Checkpoint;
        Checkpoint.RunId = Launch.RunId;
        Checkpoint.MissionId = Launch.MissionId;
        Checkpoint.RunType = EGirlSaviorExpeditionResultRunType::Hunt;
        Checkpoint.TypeSnapshot = Launch.TypeSnapshot;
        Checkpoint.DestinationMap = HuntShellPath;
        Checkpoint.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat;
        Checkpoint.Objective.ObjectiveId = HuntTargetId;
        Checkpoint.Objective.TargetCount = 1;
        FString Reason;
        if (!TestTrue(TEXT("The ready layout is captured in typed checkpoint fields"), TryCaptureGeneratedCheckpointLayout(Launch, Checkpoint, Reason)))
        {
            AddInfo(Reason);
            return false;
        }

        auto Resumed = Fixture.CardLaunch;
        Resumed.PermanentBuild.StartingExperience = 100000;
        if (!TestTrue(TEXT("Continue uses the recorded layout after progression changes"),
            TryPrepareGeneratedCheckpointLaunch(Checkpoint, Resumed, Error) && Resumed.IsGeneratedLayout()))
        {
            AddInfo(Error.ToString());
            return false;
        }
        const auto& Actual = *Resumed.AssemblyRecord;
        TestTrue(TEXT("Continue restores the same destination, catalog, seed and shape"), Actual.Destination == Original->Destination
            && Actual.Catalog == Original->Catalog && Actual.Layout.Request.Seed == Original->Layout.Request.Seed
            && Actual.Layout.ShapeId == Original->Layout.ShapeId);
        TestTrue(TEXT("Continue preserves rooms, wave settings, seams and source identities"), Actual.Layout.Rooms == Original->Layout.Rooms
            && Actual.Layout.Connections == Original->Layout.Connections && Actual.Layout.WallCaps == Original->Layout.WallCaps
            && Actual.Layout.Puzzle == Original->Layout.Puzzle && Actual.Sources == Original->Sources);

        auto Changed = Checkpoint;
        for (auto& Source : Changed.Route.Sources)
        {
            if (Source.Kind == HuntTargetRoomRole)
            {
                Source.SourceId = TEXT("Hunt.Stonebreaker.WrongTarget");
            }
        }
        auto Rejected = Fixture.CardLaunch;
        TestFalse(TEXT("Continue rejects a changed marked source"), TryPrepareGeneratedCheckpointLaunch(Changed, Rejected, Error));
        Changed = Checkpoint;
        for (auto& Link : Changed.Route.Connections)
        {
            if (Link.GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective)
            {
                Link.GatePurpose = EGirlSaviorExpeditionGatePurpose::None;
                Link.InsertKind = EGirlSaviorRoomInsert::Arch;
            }
        }
        TestFalse(TEXT("Continue rejects a changed target gate"), TryPrepareGeneratedCheckpointLaunch(Changed, Rejected, Error));
        TestTrue(TEXT("Broken checkpoints leave the authored card and run ID intact without publishing a layout"),
            Rejected.ExpeditionMap == Fixture.Card->DestinationMap && Rejected.RunId == Checkpoint.RunId && !Rejected.AssemblyRecord.IsValid());
    }
    return true;
}

#endif
