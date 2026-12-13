#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionTableProfile.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionCardSettings.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

namespace
{
using namespace GirlSavior::ExpeditionAssembly;
using namespace GirlSavior::ExpeditionSelection;

struct FCompactLaunchFixture
{
    const UGirlSaviorExpeditionDefinition* Card = nullptr;
    FGirlSaviorExpeditionLaunch Launch;
    FGirlSaviorCampaignState Campaign;

    bool Load(FName MissionId, FAutomationTestBase& Test)
    {
        const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
        FText Error;
        Card = Camp && Camp->ExpeditionCatalog ? Camp->ExpeditionCatalog->FindUniqueExpedition(MissionId, Error) : nullptr;
        if (!Test.TestTrue(TEXT("The saved Table card and its generated catalog are available"),
            Card && Camp->ProgressionRules && Card->LaunchPolicy.AssemblyCatalog.LoadSynchronous()))
        {
            return false;
        }

        Campaign.CampBuildings.ExpeditionTableLevel = 2;
        Campaign.UnlockedWeaponIds.AddUnique(GirlSavior::Weapons::GetStarterWeaponId());
        if (MissionId == TEXT("Rescue.Liora"))
        {
            Campaign.CompletedExpeditionTeachingMissionIds.Add(MissionId);
        }
        Launch.RunId = FGuid::NewGuid();
        Launch.MissionId = MissionId;
        Launch.MissionDefinition = FSoftObjectPath(Card);
        Launch.MissionSpec = Card->MakeSpec();
        Launch.ExpeditionMap = Card->DestinationMap;
        Launch.CampMap = Camp->CampMap;
        Launch.WeaponTable = Camp->WeaponTable;
        Launch.PermanentBuild.ExperienceRules = Camp->ProgressionRules->ExperienceRules;
        return Test.TestTrue(TEXT("The normal Table resolves a valid type snapshot"),
            Camp->ExpeditionCatalog->TryResolveDepartureType(Launch.MissionSpec.Mode, Launch.TypeSnapshot, Error)
            && Launch.TypeSnapshot.IsValid());
    }

    void SetHighProgression()
    {
        Campaign.Progression.BankedExperience = 100000;
        Campaign.UnlockedWeaponIds.Append({TEXT("Shotgun"), TEXT("AssaultRifle")});
        Campaign.RescuedHeroineIds.Append({TEXT("Liora"), TEXT("Ida"), TEXT("Saira")});
        for (const FName WeaponId : Campaign.UnlockedWeaponIds)
        {
            auto& Ranks = Campaign.Progression.WeaponRanks.Add(WeaponId);
            Ranks.DamageRank = 3;
            Ranks.AttackRateRank = 3;
        }
        Campaign.Progression.LioraChainLightningRank = 9;
        Campaign.Progression.LioraStaticTraceRank = 9;
        Campaign.Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::MaximumHealth, 3);
        Campaign.Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::WalkSpeed, 3);
        Campaign.Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::PhysicalResistance, 3);
        Campaign.Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::MagicalResistance, 3);
    }
};

bool CheckFrozenModuleBindings(const FGirlSaviorExpeditionLaunch& Launch)
{
    const auto& Record = *Launch.AssemblyRecord;
    const auto& Plan = *Record.RuntimePlan;
    return Plan.RoomBindings.Num() == Record.Layout.Rooms.Num()
        && !Record.Layout.Rooms.ContainsByPredicate([&Launch, &Plan](const auto& Room)
        {
            const auto* Binding = Plan.RoomBindings.FindByPredicate([&Room](const auto& Row) { return Row.RoomId == Room.SlotId; });
            const auto* Template = Launch.AssemblyCatalog->Templates.FindByPredicate(
                [&Room](const auto& Row) { return Row.TemplateId == Room.TemplateId; });
            const UClass* ModuleClass = Template ? Template->ModuleClass.Get() : nullptr;
            return !Binding || !ModuleClass || FSoftClassPath(ModuleClass) != Binding->ModuleClass;
        });
}
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FGirlSaviorRuntimeExpeditionCompactLaunchTest,
    "GirlSavior.ExpeditionRuntimeGeneration.CompactLaunch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FGirlSaviorRuntimeExpeditionCompactLaunchTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    OutBeautifiedNames = {TEXT("Borderland"), TEXT("Liora")};
    OutTestCommands = {TEXT("Reconnaissance.Borderland"), TEXT("Rescue.Liora")};
}

bool FGirlSaviorRuntimeExpeditionCompactLaunchTest::RunTest(const FString& Parameters)
{
    FCompactLaunchFixture Fixture;
    if (!Fixture.Load(FName(*Parameters), *this))
    {
        return false;
    }

    const bool bReconnaissance = Parameters == TEXT("Reconnaissance.Borderland");
    const int32 MinimumBaseLength = bReconnaissance ? 9 : 11;
    TSet<int32> VerifiedLengths;
    bool bSawLioraSidePocket = false;
    for (int32 ProgressionFixture = 0; ProgressionFixture < 2; ++ProgressionFixture)
    {
        if (ProgressionFixture == 1)
        {
            Fixture.SetHighProgression();
        }
        FGirlSaviorExpeditionProgressInputs Progress;
        if (!TestTrue(TEXT("Read progression for the normal length selector"),
            TryCaptureExpeditionProgress(Fixture.Campaign, Fixture.Launch.PermanentBuild.ExperienceRules, Progress)))
        {
            return false;
        }
        const auto Budget = ResolveExpeditionLaunchBudget(Fixture.Launch.TypeSnapshot, Progress);
        for (int32 Seed = 0; Seed < 64; ++Seed)
        {
            const auto LengthRandom = MakeExpeditionSelectionStream(Seed, EGirlSaviorExpeditionRandomPurpose::Length);
            const int32 BaseLength = ResolveExpeditionPathLength(Budget, MinimumBaseLength,
                ResolveExpeditionLengthDelta(LengthRandom.GetFraction(), Budget.GetTypeTuning()));
            const bool bCheckSidePocket = !bReconnaissance && BaseLength == 11 && !bSawLioraSidePocket
                && MakeExpeditionSelectionStream(Seed, EGirlSaviorExpeditionRandomPurpose::Pocket).GetFraction()
                    < ResolveExpeditionPocketChance(Budget);
            if (VerifiedLengths.Contains(BaseLength) && !bCheckSidePocket)
            {
                continue;
            }

            auto Launch = Fixture.Launch;
            FText Error;
            if (!TestTrue(FString::Printf(TEXT("Base length %d seed %d admits the saved compact profile"), BaseLength, Seed),
                TryPrepareGeneratedExpeditionLaunch(Fixture.Card->LaunchPolicy.AssemblyCatalog, Fixture.Campaign, Seed, Launch, Error)
                && Launch.IsGeneratedLayout() && Launch.AssemblyRecord->RuntimePlan.IsValid()
                && Launch.AssemblyRecord->RuntimeContent.IsValid() && Launch.ValidateMission(Error)))
            {
                AddInfo(Error.ToString());
                return false;
            }

            const auto& Record = *Launch.AssemblyRecord;
            const auto& Layout = Record.Layout;
            const auto& Plan = *Record.RuntimePlan;
            const int32 OrdinaryPathRoomCounts[] = {14, 15, 17, 18};
            const int32 PhysicalPathLength = OrdinaryPathRoomCounts[BaseLength - 9];
            TestTrue(TEXT("The exact saved catalog and shell own the native plan"),
                Record.Catalog == Fixture.Card->LaunchPolicy.AssemblyCatalog.ToSoftObjectPath()
                && Record.Catalog == Plan.Catalog && Launch.ExpeditionMap == Launch.AssemblyCatalog->DestinationMap
                && Layout.ShapeId.IsNone() && Plan.Layout.ShapeId.IsNone() && !Record.bAuthoredFallback);
            TestTrue(TEXT("The projected rooms retain their exact selected module classes"), CheckFrozenModuleBindings(Launch));
            TestTrue(TEXT("The native projection preserves rooms, connections and the saved entry"),
                Record.RequestedPathLength == BaseLength && Layout.Rooms == Plan.Layout.Rooms
                && Layout.Connections == Plan.Layout.Connections && Layout.WallCaps == Plan.Layout.WallCaps
                && Plan.PrimaryPath.Num() == PhysicalPathLength && Record.EntryRoomId == Plan.PrimaryPath[0]
                && Record.EntryMarkerId == TEXT("Start.SafePocket"));
            const auto* FinalGate = Layout.Connections.FindByPredicate([&Plan](const auto& Link)
                { return Link.ConnectionId == Plan.Milestones.FinalGateId; });
            TestTrue(TEXT("The plan identifies the separate final objective gate"),
                FinalGate && FinalGate->InsertKind == EGirlSaviorRoomInsert::Gate
                && FinalGate->GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective
                && !Plan.PuzzleGateIds.Contains(FinalGate->ConnectionId));

            if (bReconnaissance)
            {
                TestTrue(TEXT("Reconnaissance has one itinerary and no side payload"),
                    Plan.AlternatePath.IsEmpty() && Plan.Spurs.IsEmpty() && Plan.PuzzleGateIds.IsEmpty()
                    && !Layout.Puzzle.IsSet() && Layout.Rooms.Num() == PhysicalPathLength
                    && Layout.Connections.Num() == PhysicalPathLength - 1);
                TestTrue(TEXT("The survey retains both ordered landmark sources"),
                    Plan.Milestones.OrderedMilestoneSourceIds == TArray<FName>{
                        TEXT("Reconnaissance.Borderland.Marker.First"), TEXT("Reconnaissance.Borderland.Marker.Second")});
            }
            else
            {
                TestTrue(TEXT("Liora's two paths share entry and exit and differ between them"),
                    Plan.AlternatePath.Num() == PhysicalPathLength && Plan.AlternatePath[0] == Plan.PrimaryPath[0]
                    && Plan.AlternatePath.Last() == Plan.PrimaryPath.Last() && Plan.AlternatePath != Plan.PrimaryPath);
                if (BaseLength == 11)
                {
                    const bool bHasSidePocket = Plan.Spurs.Num() == 1;
                    bSawLioraSidePocket |= Layout.Puzzle.IsSet();
                    TestEqual(TEXT("The short route fits 20 rooms plus its optional side pocket"),
                        Layout.Rooms.Num(), bHasSidePocket ? 21 : 20);
                    TestTrue(TEXT("A short-route puzzle binds only its side pocket"),
                        Plan.PuzzleGateIds.IsEmpty() && Plan.Spurs.Num() <= 1 && (!Layout.Puzzle.IsSet()
                            || (bHasSidePocket && Layout.Puzzle->Role == EGirlSaviorExpeditionPuzzleRole::Side
                                && Plan.Spurs[0].RoomIds == TArray<FName>{Layout.Puzzle->RoomId})));
                }
                else
                {
                    TestEqual(TEXT("The long Liora pilot fits 21 physical rooms"), Layout.Rooms.Num(), 21);
                    TestTrue(TEXT("The long route binds an independent blocking puzzle"),
                        Layout.Puzzle.IsSet() && Layout.Puzzle->Role == EGirlSaviorExpeditionPuzzleRole::Blocking && Plan.Spurs.IsEmpty()
                        && Plan.PuzzleGateIds.Num() == 1 && Plan.PuzzleGateIds.Contains(Layout.Puzzle->GateConnectionId));
                }
            }
            VerifiedLengths.Add(BaseLength);
        }
    }
    TestTrue(TEXT("Exercise every accepted length, including the short Liora pocket"),
        bReconnaissance ? VerifiedLengths.Num() == 4 && VerifiedLengths.Contains(9) && VerifiedLengths.Contains(10)
            && VerifiedLengths.Contains(11) && VerifiedLengths.Contains(12)
            : VerifiedLengths.Num() == 2 && VerifiedLengths.Contains(11) && VerifiedLengths.Contains(12) && bSawLioraSidePocket);

    auto FallbackLaunch = Fixture.Launch;
    FText Error;
    TestTrue(TEXT("Rejected compact geometry uses only the verified authored fallback for this card"),
        TryPrepareCompactRuntimeExpeditionLaunchForTests(Fixture.Card->LaunchPolicy.AssemblyCatalog, Fixture.Campaign, 0,
            EGirlSaviorGeneratedLaunchFault::ImpossibleGeometry, FallbackLaunch, Error)
        && !FallbackLaunch.IsGeneratedLayout() && FallbackLaunch.MissionId == Fixture.Launch.MissionId
        && FallbackLaunch.ExpeditionMap == Fixture.Card->DestinationMap);
    auto RefusedLaunch = Fixture.Launch;
    TestFalse(TEXT("Rejected geometry without fallback refuses departure"),
        TryPrepareCompactRuntimeExpeditionLaunchForTests(Fixture.Card->LaunchPolicy.AssemblyCatalog, Fixture.Campaign, 0,
            EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback, RefusedLaunch, Error));
    TestTrue(TEXT("Refusal leaves the selected card, type, and destination intact"),
        !Error.IsEmpty() && RefusedLaunch.RunId == Fixture.Launch.RunId && RefusedLaunch.MissionId == Fixture.Launch.MissionId
        && RefusedLaunch.TypeSnapshot == Fixture.Launch.TypeSnapshot && RefusedLaunch.ExpeditionMap == Fixture.Launch.ExpeditionMap
        && !RefusedLaunch.AssemblyRecord.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorTableLoadTest,
    "GirlSavior.ExpeditionRuntimeGeneration.TableLoad", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorTableLoadTest::RunTest(const FString&)
{
    auto* Catalog = NewObject<UGirlSaviorExpeditionAssemblyCatalog>();
    auto& Variant = Catalog->Variants.AddDefaulted_GetRef();
    Variant.VariantId = TEXT("Sample");
    Variant.Tier = 2;
    FGirlSaviorRuntimeExpeditionPlan Plan;
    for (const TCHAR* Role : {TEXT("WeaponIntroduction"), TEXT("EarlyExit"), TEXT("BetrayingFloor"),
        TEXT("Combat"), TEXT("SpurElite"), TEXT("SpurPuzzle"), TEXT("SpurMiniBoss"), TEXT("RescueArena")})
    {
        auto& Room = Plan.Layout.Rooms.AddDefaulted_GetRef();
        Room.RoleId = Room.SlotId = Role;
        Room.VariantId = Variant.VariantId;
        if (Room.RoleId == TEXT("Combat") || Room.RoleId == TEXT("RescueArena")) { Room.FiniteEncounterRoles.SetNum(4); }
    }
    Plan.PrimaryPath = {TEXT("WeaponIntroduction"), TEXT("EarlyExit"), TEXT("BetrayingFloor"), TEXT("RescueArena")};
    Plan.AlternatePath = {TEXT("WeaponIntroduction"), TEXT("EarlyExit"), TEXT("Combat"), TEXT("RescueArena")};
    auto& Spur = Plan.Spurs.AddDefaulted_GetRef();
    Spur.HostRoomId = TEXT("Combat");
    Spur.RoomIds = {TEXT("SpurElite"), TEXT("SpurPuzzle"), TEXT("SpurMiniBoss")};
    FGirlSaviorTableCardSettings Settings;
    const auto Load = MeasureTableRouteLoad(Plan, *Catalog, Settings);
    TestEqual(TEXT("Early shared introduction"), Load.Early.Mandatory, 1);
    TestEqual(TEXT("Defense replaces its enemy count"), Load.Primary.Mandatory, 9);
    TestEqual(TEXT("Floor tier"), Load.Primary.Optional, 2);
    TestEqual(TEXT("No access to other leg's detour"), Load.Primary.Detours, 0);
    TestEqual(TEXT("Finite enemies add one point each"), Load.Alternate.Mandatory, 13);
    TestEqual(TEXT("Elite, puzzle and mini-boss once"), Load.Alternate.Detours, 16);
    TestEqual(TEXT("Shared rooms counted once"), Load.WholeMap, 31);
    Settings.ElitePoints = 7;
    TestEqual(TEXT("Card price override"), MeasureTableRouteLoad(Plan, *Catalog, Settings).WholeMap, 33);
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FGirlSaviorRuntimeTableReturnRoomsTest,
    "GirlSavior.ExpeditionRuntimeGeneration.TableReturnRooms", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FGirlSaviorRuntimeTableReturnRoomsTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    OutTestCommands = {TEXT("Rescue.Liora"), TEXT("Reconnaissance.Borderland"),
        TEXT("ResourceGathering.Weapon"), TEXT("ResourceGathering.Borderland"), TEXT("Hunt.Stonebreaker"),
        TEXT("WeaponSearch.Shotgun Search"), TEXT("WeaponSearch.AssaultRifle Search"),
        TEXT("WeaponSearch.Shotgun Replay"), TEXT("WeaponSearch.AssaultRifle Replay")};
    OutBeautifiedNames = OutTestCommands;
    for (FString& Name : OutBeautifiedNames)
    {
        Name.ReplaceInline(TEXT(" "), TEXT("."));
    }
}

bool FGirlSaviorRuntimeTableReturnRoomsTest::RunTest(const FString& Parameters)
{
    FString MissionName = Parameters;
    FString WeaponMode;
    Parameters.Split(TEXT(" "), &MissionName, &WeaponMode);
    const bool bReplay = WeaponMode == TEXT("Replay");
    FCompactLaunchFixture Fixture;
    if (!Fixture.Load(FName(MissionName), *this))
    {
        return false;
    }
    Fixture.Launch.bReplayForResources = bReplay;
    if (bReplay)
    {
        Fixture.Campaign.UnlockedWeaponIds.AddUnique(Fixture.Launch.MissionSpec.RewardWeaponId);
    }

    const auto* Catalog = Fixture.Card->LaunchPolicy.AssemblyCatalog.Get();
    TMap<int32, TSet<int32>> SmallRoomCountsByMapSize;
    int32 BentSpurs = 0;
    int32 StraightSpurs = 0;
    const auto CheckRoomSizes = [this, Catalog, &SmallRoomCountsByMapSize, &BentSpurs, &StraightSpurs](const FGirlSaviorRuntimeExpeditionPlan& Plan)
    {
        const auto& Layout = Plan.Layout;
        const int32 Count = Layout.Rooms.Num();
        TestTrue(TEXT("Physical budget counts both legs and every detour"), Layout.ShapeId.IsNone()
            && Count == Plan.SelectedPhysicalRoomCount && Count <= 50);
        int32 Large = 0;
        int32 Fighting = 0;
        int32 Returns = 0;
        int32 Transitions = 0;
        for (const auto& Room : Layout.Rooms)
        {
            const auto* Module = Catalog->Templates.FindByPredicate([&Room](const auto& Row) { return Row.TemplateId == Room.TemplateId; });
            const bool bSmall = Module && Module->FootprintInGridSteps == FIntPoint(12, 12);
            if (Module && Module->FootprintInGridSteps == FIntPoint(24, 24))
            {
                ++Large;
                Fighting += int32(!Room.WaveProfile.IsNull() || Room.RoleId == TEXT("RequiredEncounter")
                    || Room.RoleId == TEXT("WeaponIntroduction") || Room.RoleId == TEXT("HuntTarget")
                    || Room.RoleId == TEXT("RescueArena") || Room.RoleId == TEXT("SpurElite") || Room.RoleId == TEXT("SpurMiniBoss"));
            }
            if (!Room.FiniteEncounterRoles.IsEmpty())
            {
                TestTrue(TEXT("Finite room has a complete recipe"), !Room.WaveProfile.IsNull()
                    && Room.FiniteEncounterRoles.Num() >= 3 && Room.FiniteEncounterRoles.Num() <= 6
                    && Room.FiniteEncounterRoles.Contains(EGirlSaviorEnemyRole::Pursuer));
            }
            if (Room.RoleId == TEXT("EarlyExit") || Room.RoleId == TEXT("FinalExit"))
            {
                TestTrue(TEXT("Each return uses a 12 m module"), bSmall);
                ++Returns;
            }
            else if (bSmall)
            {
                TestTrue(TEXT("Small passages have two openings and no encounter"), Room.ActiveOpeningIds.Num() == 2 && Room.WaveProfile.IsNull());
                ++Transitions;
            }
        }
        const auto Counts = MeasureTableCombatDensity(Plan, *Catalog);
        TestTrue(TEXT("Count physical 24 m halls once"), Counts.LargeRooms == Large && Counts.CombatRooms == Fighting);
        TestTrue(TEXT("Ordinary fights cover the trial quota"), Counts.OrdinaryRooms >= 2 * Counts.Challenges);
        TestTrue(TEXT("Large rooms predominantly host encounters"), 2 * Fighting > Large);
        for (const auto& Path : {MakeArrayView(Plan.PrimaryPath), MakeArrayView(Plan.AlternatePath)})
        {
            if (Path.IsEmpty()) { continue; }
            const auto PathCounts = MeasureTableCombatDensity(Plan, *Catalog, Path);
            TestTrue(TEXT("Each path independently covers its trials"), PathCounts.OrdinaryRooms >= 2 * PathCounts.Challenges);
        }
        TestEqual(TEXT("Two separate returns"), Returns, 2);
        TestTrue(TEXT("Short map has 1-2 small connectors besides both returns"), Count > 20 || (Transitions >= 1 && Transitions <= 2));
        SmallRoomCountsByMapSize.FindOrAdd(Count).Add(Transitions);
        TestEqual(TEXT("Detour count follows the physical map size"), Plan.Spurs.Num(), Count <= 20 ? 1 : Count <= 30 ? 2 : Count <= 40 ? 3 : 4);
        const auto Turns = MeasureTableRouteTurns(Plan);
        TestTrue(TEXT("Every complete path changes direction"), Turns.Main > 0 && (Plan.AlternatePath.IsEmpty() || Turns.Alternate > 0));
        TestTrue(TEXT("Multi-detour maps turn on the route and in a detour"),
            Plan.Spurs.Num() < 2 || (Turns.Junctions > 0 && Turns.BentSpurs * 2 >= Plan.Spurs.Num()));
        TSet<FName> Visited(Plan.PrimaryPath);
        Visited.Append(Plan.AlternatePath);
        for (const auto& Spur : Plan.Spurs)
        {
            TestTrue(TEXT("Each detour starts on the main route"), Visited.Contains(Spur.HostRoomId));
            TestTrue(TEXT("A short dead end contains two approaches plus a terminal"), Count > 20 || Spur.RoomIds.Num() == 3);
            const auto* Host = Layout.Rooms.FindByPredicate([&Spur](const auto& Room) { return Room.SlotId == Spur.HostRoomId; });
            bool bBent = false;
            for (FName Id : Spur.RoomIds)
            {
                TestFalse(TEXT("Detours use distinct rooms"), Visited.Contains(Id));
                Visited.Add(Id);
                const auto* Row = Layout.Rooms.FindByPredicate([Id](const auto& Room) { return Room.SlotId == Id; });
                bBent |= Host && Row && Host->GridCenter.X != Row->GridCenter.X && Host->GridCenter.Y != Row->GridCenter.Y;
                TestTrue(TEXT("Only the endpoint has one opening"), Row && Row->ActiveOpeningIds.Num() == (Id == Spur.RoomIds.Last() ? 1 : 2));
            }
            if (bBent) { ++BentSpurs; }
            else { ++StraightSpurs; }
        }
        TestEqual(TEXT("No unaccounted rooms"), Visited.Num(), Count);
    };

    const auto& Settings = bReplay ? Catalog->ReplaySettings : Catalog->TableSettings;
    if (!TestTrue(TEXT("Card has explicit Table settings"), Settings.IsValid())) { return false; }
    TSet<int32> ForkLengths;
    TSet<int32> RiskDifferences;
    int32 RiskHosts = 0;
    int32 Supplies = 0;
    int32 Puzzles = 0;
    int32 Floors = 0;
    constexpr int32 SeedsPerProgression = 64;
    const auto& Rules = Fixture.Launch.PermanentBuild.ExperienceRules;
    int32 LastSize = 0;
    for (int32 Witness = 0; Witness < Rules.MaximumLevel * SeedsPerProgression; ++Witness)
    {
        const int32 Level = 1 + Witness / SeedsPerProgression;
        Fixture.Campaign.Progression.BankedExperience = (Level - 1) * Rules.ExperiencePerLevel;
        if (Level == Rules.MaximumLevel && Witness % SeedsPerProgression == 0)
        {
            Fixture.SetHighProgression();
        }
        const int32 Seed = Witness % SeedsPerProgression;
        auto Launch = Fixture.Launch;
        FText Error;
        if (!TestTrue(FString::Printf(TEXT("Table prepares a native runtime route for seed %d"), Seed),
            TryPrepareRuntimeTableDeparture(Fixture.Card->LaunchPolicy.AssemblyCatalog, Fixture.Campaign, Seed, Launch, Error)
            && Launch.AssemblyRecord.IsValid() && Launch.AssemblyRecord->RuntimePlan.IsValid() && Launch.ValidateMission(Error)))
        {
            AddInfo(Error.ToString());
            return false;
        }
        const auto& Record = *Launch.AssemblyRecord;
        TestTrue(TEXT("The Table assembly record has no catalog shape"), Record.Layout.ShapeId.IsNone());
        CheckRoomSizes(*Record.RuntimePlan);
        const auto& Plan = *Record.RuntimePlan;
        TestTrue(TEXT("Both paths respect the card limits"), Settings.AllowsPaths(Plan.PrimaryPath.Num(), Plan.AlternatePath.Num()));
        int32 SupplyRooms = 0;
        for (const auto& Room : Record.Layout.Rooms)
        {
            if (MissionName == TEXT("Rescue.Liora"))
            {
                const auto* Module = Catalog->Templates.FindByPredicate([&Room](const auto& Row) { return Row.TemplateId == Room.TemplateId; });
                TestTrue(TEXT("Liora rooms clear the holding wall at -96 m"), Module
                    && Room.GridCenter.X - Module->FootprintInGridSteps[Room.YawQuarterTurns % 2] / 2 >= -90);
            }
            if (Room.RoleId == TEXT("Supplies")) { ++SupplyRooms; }
            if (Room.RoleId == TEXT("BetrayingFloor")) { ++Floors; }
            if (Room.RoleId == TEXT("SpurHost") && Room.bRiskBranch) { ++RiskHosts; }
            if (Room.VariantId.ToString().StartsWith(TEXT("Runtime.Transit.")) && Room.RoleId != TEXT("Supplies"))
            {
                ++Puzzles;
                TestTrue(TEXT("A transit puzzle stays passable"), Room.ActiveOpeningIds.Num() == 2 && Plan.PrimaryPath.Contains(Room.SlotId));
            }
        }
        Supplies += SupplyRooms;
        TestTrue(TEXT("Supplies use the configured card cap"), SupplyRooms <= Settings.SupplyLimit);
        if (Level == Rules.MaximumLevel && !Plan.AlternatePath.IsEmpty())
        {
            ForkLengths.Add(Record.Layout.SecondBranchRoomCount);
            RiskDifferences.Add(Plan.AlternatePath.Num() - Plan.PrimaryPath.Num());
        }
        const int32 Count = Record.Layout.Rooms.Num();
        TestTrue(TEXT("Size is monotonic across levels and independent of seed"),
            Seed == 0 ? Count >= LastSize : Count == LastSize);
        LastSize = Count;
        if (Level == Rules.MaximumLevel)
        {
            using EMode = EGirlSaviorExpeditionMode;
            const auto Mode = Record.RuntimePlan->Mode;
            const int32 Cap = Launch.bReplayForResources ? 33 : Mode == EMode::HeroineRescue ? 50 : Mode == EMode::Hunt ? 46
                : Mode == EMode::WeaponSearch ? 42 : Mode == EMode::Reconnaissance ? 38 : 33;
            TestEqual(TEXT("Maximum-level Table route reaches its type cap"), Count, Cap);
        }
        TestTrue(TEXT("Guaranteed side puzzle at a terminal"), Record.Layout.Puzzle.IsSet()
            && Record.RuntimePlan->Spurs.ContainsByPredicate([&Record](const auto& Spur)
                { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Record.Layout.Puzzle->RoomId; }));
    }

    AddInfo(FString::Printf(TEXT("Table variety supplies=%d puzzles=%d floors=%d riskHosts=%d forkLengths=%d riskDeltas=%d"),
        Supplies, Puzzles, Floors, RiskHosts, ForkLengths.Num(), RiskDifferences.Num()));
    AddInfo(FString::Printf(TEXT("Detour geometry bent=%d straight=%d"), BentSpurs, StraightSpurs));
    TestTrue(TEXT("Every card supports bends and straight detours"), BentSpurs > 0 && StraightSpurs > 0);
    TestTrue(TEXT("Current card draws supplies and floor trials"), Supplies > 0 && Floors > 0);
    if (Settings.RiskSpurPercent > 0)
    {
        TestTrue(TEXT("Card varies the fork and supports a risk detour"), RiskHosts > 0 && ForkLengths.Num() > 1);
    }
    if (Fixture.Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::HeroineRescue)
    {
        TestTrue(TEXT("Rescue rolls both short and long risk extensions"), RiskDifferences.Contains(2) && RiskDifferences.Contains(4));
        TestTrue(TEXT("Surplus puzzle quota is available on the common path"), Puzzles > 0);
    }
    bool bSawDifferentFootprintCounts = false;
    for (const auto& Entry : SmallRoomCountsByMapSize)
    {
        bSawDifferentFootprintCounts |= Entry.Value.Num() > 1;
    }
    TestTrue(TEXT("The same physical map size can fit different numbers of small rooms"), bSawDifferentFootprintCounts);

    auto Rejected = Fixture.Launch;
    FText Error;
    const bool bAdmitted = TryPrepareRuntimeTableDeparture(Fixture.Card->LaunchPolicy.AssemblyCatalog, Fixture.Campaign, 0,
        Rejected, Error, EGirlSaviorGeneratedLaunchFault::ImpossibleGeometry);
    TestTrue(TEXT("Failed native placement does not replace the card with a historical shape or authored fallback"),
        !bAdmitted && !Error.IsEmpty() && !Rejected.AssemblyRecord.IsValid() && Rejected.ExpeditionMap == Fixture.Launch.ExpeditionMap);
    return true;
}

#endif
