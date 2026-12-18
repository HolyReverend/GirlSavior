#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/Passages/GirlSaviorEntranceRoster.h"
#include "Expeditions/Passages/GirlSaviorPassagePath.h"
#include "Expeditions/Puzzles/CapriciousDoorLap.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchAssembly.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionAdmission.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "Expeditions/Rooms/GirlSaviorMissionRouteGenerator.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionCardSettings.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

namespace
{
using namespace GirlSavior::ExpeditionAssembly;
using namespace GirlSavior::ExpeditionSelection;

struct FTableLaunchFixture
{
    const UGirlSaviorExpeditionCatalog* Table = nullptr;
    const UGirlSaviorExpeditionDefinition* Card = nullptr;
    FGirlSaviorExpeditionLaunch Launch;
    FGirlSaviorCampaignState Campaign;

    bool Load(FName MissionId, FAutomationTestBase& Test)
    {
        const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
        FText Error;
        Table = Camp ? Camp->ExpeditionCatalog.Get() : nullptr;
        Card = Table ? Table->FindUniqueExpedition(MissionId, Error) : nullptr;
        if (!Test.TestTrue(TEXT("The saved Table card and its generated catalog are available"),
            Card && Camp->ProgressionRules && Card->LaunchPolicy.Generation.Get()))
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
        if (!Camp->ResolveExpedition(MissionId, Launch.MissionSpec, Error))
        {
            Test.AddError(MissionId.ToString() + TEXT(" Camp resolution failed: ") + Error.ToString());
            return false;
        }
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampRescueQueueGeneration, "GirlSavior.Camp.RescuePath.Generation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCampRescueQueueGeneration::RunTest(const FString&)
{
    for (const FName Id : {FName(TEXT("Rescue.Ida")), FName(TEXT("Rescue.Saira"))})
    {
        FTableLaunchFixture Fixture;
        if (!Fixture.Load(Id, *this)) return false;
        Fixture.Campaign.CompletedExpeditionTeachingMissionIds.Add(TEXT("Rescue.Liora"));
        Fixture.Campaign.RescuedHeroineIds.Add(TEXT("Liora"));
        if (Id == TEXT("Rescue.Saira")) Fixture.Campaign.RescuedHeroineIds.Add(TEXT("Ida"));
        FText Error;
        for (int32 Seed : {0, 3, 12})
        {
            auto Launch = Fixture.Launch;
            if (!TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, Seed, Launch, Error)
                || !Launch.AssemblyRecord.IsValid() || !Launch.AssemblyRecord->RuntimePlan.IsValid()
                || !Launch.ValidateMission(Error) || !CheckFrozenModuleBindings(Launch))
            {
                AddError(Id.ToString() + TEXT(" failed generation: ") + Error.ToString());
                return false;
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorTableSizeSettingsTest,
    "GirlSavior.ExpeditionRuntimeGeneration.TableSizeSettings", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorTableSizeSettingsTest::RunTest(const FString&)
{
    FTableLaunchFixture Fixture;
    if (!Fixture.Load(TEXT("Rescue.Liora"), *this)) { return false; }
    auto* Table = DuplicateObject<UGirlSaviorExpeditionCatalog>(Fixture.Table, GetTransientPackage());
    Table->RouteSize.StartingRoomCount = Table->RouteSize.SharedRoomLimit = 18;
    FText Error;
    auto Launch = Fixture.Launch;
    TestTrue(TEXT("Edited Table size reaches real departure without changing the saved asset"),
        TryPrepareGeneratedExpeditionLaunch(Table, Fixture.Campaign, 0, Launch, Error)
        && Launch.AssemblyRecord && Launch.AssemblyRecord->Layout.Rooms.Num() == 18);
    Table->RouteSize.SharedRoomLimit = Table->RouteSize.StartingRoomCount = 1;
    TestEqual(TEXT("Numerically valid settings can leave no playable size"),
        Fixture.Card->LaunchPolicy.Generation.Get()->TableSettings.ResolveRoomCount(
            Table->RouteSize, Fixture.Card->Mode, false, 1, 1), 0);
    Table->RouteSize.StartingRoomCount = 19;
    TestFalse(TEXT("An inverted size range refuses departure"),
        TryPrepareGeneratedExpeditionLaunch(Table, Fixture.Campaign, 0, Fixture.Launch, Error));
    TestFalse(TEXT("Invalid settings leave the draft unbound"), Fixture.Launch.AssemblyRecord.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorReplayWeightsTest,
    "GirlSavior.ExpeditionRuntimeGeneration.ReplayWeights", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorReplayWeightsTest::RunTest(const FString&)
{
    FTableLaunchFixture Fixture;
    if (!Fixture.Load(TEXT("WeaponSearch.Shotgun"), *this)) { return false; }
    Fixture.Campaign.UnlockedWeaponIds.AddUnique(Fixture.Launch.MissionSpec.RewardWeaponId);
    Fixture.Campaign.Progression.BankedExperience = 3 * Fixture.Launch.PermanentBuild.ExperienceRules.ExperiencePerLevel;
    auto* Table = DuplicateObject<UGirlSaviorExpeditionCatalog>(Fixture.Table, GetTransientPackage());
    // A reserved Camp approach changes which placement attempt fits. Compare the
    // exact same seed set on both sides of the weight change.
    const auto CheckSupplies = [&](bool bExpected)
    {
        bool bSawSupplies = false;
        for (int32 Seed = 0; Seed < 40; ++Seed)
        {
            auto Launch = Fixture.Launch;
            Launch.bReplayForResources = true;
            FText Error;
            if (!TryPrepareGeneratedExpeditionLaunch(Table, Fixture.Campaign, Seed, Launch, Error)) return false;
            bSawSupplies |= Launch.AssemblyRecord->Layout.Rooms.ContainsByPredicate(
                [](const auto& Room) { return Room.RoleId == TEXT("Supplies"); });
        }
        return bSawSupplies == bExpected;
    };
    TestTrue(TEXT("The reference replay draws supplies"), CheckSupplies(true));
    for (auto& Profile : Table->TypeProfiles)
    {
        if (Profile->Settings.Tuning.Type != EGirlSaviorExpeditionSelectionProfile::ResourceGathering) { continue; }
        Profile = DuplicateObject<UGirlSaviorExpeditionTypeProfile>(Profile.Get(), Table);
        for (auto& Rule : Profile->Settings.Tuning.RoomWeights)
        {
            if (Rule.RoomType == EGirlSaviorExpeditionRoomContentType::ResourceEvent)
            {
                Rule.BaseWeight = Rule.ProgressWeightGain = 0;
            }
        }
    }
    TestTrue(TEXT("The same replay respects the edited Gathering weights"), CheckSupplies(false));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorTableMusicalPlatesTest,
    "GirlSavior.ExpeditionRuntimeGeneration.MusicalPlates", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorTableMusicalPlatesTest::RunTest(const FString&)
{
    // Generate an isolated unrescued Camp for rendered verification without modifying any player slot.
    if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorCheckChoirIII")))
    {
        using namespace GirlSavior::CampaignStorage;
        FTableLaunchFixture Fresh;
        if (!Fresh.Load(TEXT("Rescue.Liora"), *this)) { return false; }
        FBank Bank;
        Bank.CampaignId = FGuid::NewGuid();
        Bank.Generation = 1;
        const auto& Rules = Fresh.Launch.PermanentBuild.ExperienceRules;
        Bank.State.Progression.BankedExperience = int64(Rules.MaximumLevel - 1) * Rules.ExperiencePerLevel;
        FText Error;
        bool bFoundChoir = false;
        for (int32 Seed = 0; Seed < 64 && !bFoundChoir; ++Seed)
        {
            auto Launch = Fresh.Launch;
            bFoundChoir = TryPrepareGeneratedExpeditionLaunch(Fresh.Table, Bank.State, Seed, Launch, Error)
                && Launch.AssemblyRecord && Launch.AssemblyRecord->Layout.Puzzles.ContainsByPredicate(
                    [](const auto& Row) { return Row.VariantId == TEXT("Runtime.Compact.ChoirIII"); });
        }
        if (!TestTrue(TEXT("Unrescued Liora reaches III through the Table"), bFoundChoir)
            || !TestTrue(TEXT("Camp round trip"), EncodeCampaignBank(Bank)
                && DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bank.Bytes}).Status == EBankStatus::Valid))
        {
            AddError(Error.ToString());
            return false;
        }
    }
    for (const int32 Tier : {1, 2, 3})
    {
        FTableLaunchFixture Fixture;
        if (!Fixture.Load(Tier == 1 ? TEXT("ResourceGathering.Weapon") : TEXT("Rescue.Liora"), *this)) { return false; }
        if (Tier == 3) { Fixture.SetHighProgression(); }
        TSet<int32> Turns;
        for (int32 Seed = 1; Seed <= 256 && Turns.Num() < 4; ++Seed)
        {
            auto Launch = Fixture.Launch;
            FText Error;
            if (!TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, Seed, Launch, Error)
                || !Launch.AssemblyRecord.IsValid())
            {
                AddError(FString::Printf(TEXT("Tier %d seed %d: %s"), Tier, Seed, *Error.ToString()));
                return false;
            }
            const auto& Layout = Launch.AssemblyRecord->Layout;
            const auto* Side = Layout.Puzzles.FindByPredicate([](const auto& Row) { return Row.Role == EGirlSaviorExpeditionPuzzleRole::Side; });
            if (!Side) { continue; }
            const auto& Puzzle = *Side;
            const auto* Room = Layout.Rooms.FindByPredicate([&Puzzle](const auto& Entry) { return Entry.SlotId == Puzzle.RoomId; });
            if (!TestTrue(TEXT("Highest legal musical tier at the ungated spur"), Room && Puzzle.Tier == Tier
                && Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Side && Puzzle.GateConnectionId.IsNone()
                && Puzzle.Tier == ResolveExpeditionContentTier(Layout.Request.Budget, false)
                && Puzzle.InputOrder.Num() == (Tier == 3 ? 6 : Tier + 1)
                && Puzzle.Awards.Num() == (Tier == 1 ? 1 : 2))) { return false; }
            if (!Turns.Contains(Room->YawQuarterTurns))
            {
                AddInfo(FString::Printf(TEXT("Plates %s tier=%d seed=%d yaw=%d heroLevel=%d variant=%s"),
                    *Launch.MissionId.ToString(), Tier, Seed, Room->YawQuarterTurns * 90,
                    Layout.Request.Budget.Progress.HeroLevel, *Puzzle.VariantId.ToString()));
                Turns.Add(Room->YawQuarterTurns);
            }
            if (Turns.Num() == 1)
            {
                if (Tier == 2)
                {
                    auto* Partial = DuplicateObject(Fixture.Card->LaunchPolicy.Generation.Get(), GetTransientPackage());
                    Partial->Variants.RemoveAll([](const auto& Row) { return Row.VariantId == TEXT("Runtime.Compact.MusicalPlatesII"); });
                    const auto Lower = BuildMusicalPocketForTest(*Partial, Layout.Request);
                    TestTrue(TEXT("Missing II leaves only I in both the module and the payload pool"),
                        Lower.Modules.Num() == 1 && Lower.Modules[0].Payload.VariantId == TEXT("Runtime.Compact.ChoirI")
                        && Lower.CompatiblePayloads.Num() == 1 && Lower.CompatiblePayloads[0].VariantId == Lower.Modules[0].Payload.VariantId);
                    Partial->Variants.RemoveAll([](const auto& Row) { return Row.VariantId == TEXT("Runtime.Compact.ChoirI"); });
                    const auto Empty = BuildMusicalPocketForTest(*Partial, Layout.Request);
                    TestTrue(TEXT("III alone cannot fill a tier II slot"), Empty.Modules.IsEmpty() && Empty.CompatiblePayloads.IsEmpty());
                }
                auto Repeat = Fixture.Launch;
                TestTrue(TEXT("Same seed keeps tier, orientation and awards"),
                    TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, Seed, Repeat, Error)
                    && Repeat.AssemblyRecord.IsValid() && Repeat.AssemblyRecord->Layout.Puzzles == Layout.Puzzles
                    && Repeat.AssemblyRecord->Layout.Rooms.ContainsByPredicate([Room](const auto& Actual)
                        { return Actual.SlotId == Room->SlotId && Actual.YawQuarterTurns == Room->YawQuarterTurns; }));
            }
        }
        TestEqual(FString::Printf(TEXT("Tier %d covers all allowed quarter turns"), Tier), Turns.Num(), 4);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHuntBlockingPuzzleGenerationTest,
    "GirlSavior.ExpeditionRuntimeGeneration.HuntBlockingPuzzle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHuntBlockingPuzzleGenerationTest::RunTest(const FString&)
{
    FTableLaunchFixture Fixture;
    if (!Fixture.Load(TEXT("Hunt.Stonebreaker"), *this)) { return false; }

    const auto& Rules = Fixture.Launch.PermanentBuild.ExperienceRules;
    const auto* Catalog = Fixture.Card->LaunchPolicy.Generation.Get();
    const FName KeyVariant(TEXT("Hunt.Stonebreaker.Variant.RunawayKeyI"));
    const FName VaseVariant(TEXT("Hunt.Stonebreaker.Variant.CapriciousDoorI"));
    {
        auto Launch = Fixture.Launch;
        FText Error;
        TestTrue(TEXT("A low-budget Hunt keeps its ordinary side puzzle route"),
            TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, 0, Launch, Error)
            && Launch.AssemblyRecord.IsValid() && Launch.AssemblyRecord->RuntimePlan.IsValid()
            && Launch.AssemblyRecord->RuntimePlan->PuzzleGateIds.IsEmpty()
            && !Launch.AssemblyRecord->RuntimePlan->Spurs.IsEmpty());
    }
    const int32 WitnessLevel = Rules.MaximumLevel - 2;
    const int32 TargetRooms = Catalog->TableSettings.ResolveRoomCount(Fixture.Table->RouteSize,
        Fixture.Card->Mode, false, WitnessLevel, Rules.MaximumLevel);
    if (!TestTrue(TEXT("Witness size has room for a gate and no more than three spurs"),
        FMath::IsWithinInclusive(TargetRooms, 30, 40))) { return false; }
    Fixture.Campaign.Progression.BankedExperience = (WitnessLevel - 1) * Rules.ExperiencePerLevel;
    TSet<FName> Blockers;
    TSet<FName> Requests;
    TSet<int32> Directions;
    for (int32 Seed = 0; Seed < 128 && (Blockers.Num() < 2 || Requests.Num() < 2 || Directions.Num() < 2); ++Seed)
    {
        auto Launch = Fixture.Launch;
        FText Error;
        if (!TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, Seed, Launch, Error)
            || !Launch.AssemblyRecord.IsValid() || !Launch.AssemblyRecord->RuntimePlan.IsValid())
        {
            AddError(FString::Printf(TEXT("Hunt seed %d did not prepare: %s"), Seed, *Error.ToString()));
            continue;
        }
        const auto& Record = *Launch.AssemblyRecord;
        const auto& Plan = *Record.RuntimePlan;
        const auto* GatePuzzle = Record.Layout.Puzzles.FindByPredicate([](const auto& Row)
            { return Row.Role == EGirlSaviorExpeditionPuzzleRole::Blocking; });
        if (!TestNotNull(TEXT("Long Hunt requires a shared puzzle"), GatePuzzle)) { return false; }
        const auto& Puzzle = *GatePuzzle;
        if (Puzzle.VariantId == VaseVariant && Puzzle.InputOrder.Num() == 2)
        {
            const FName Action = Puzzle.InputOrder[1];
            if (Action == GirlSavior::CapriciousDoor::StatueSourceId)
            {
                const int32 Direction = GirlSavior::CapriciousDoor::ChoosePrintDirection(Record.Layout.Request.Seed);
                if (!Directions.Contains(Direction))
                {
                    Directions.Add(Direction);
                    AddInfo(FString::Printf(TEXT("Statue travel seed=%d direction=%d"), Seed, Direction));
                }
            }
            if (!Requests.Contains(Action))
            {
                AddInfo(FString::Printf(TEXT("Door request %s seed %d level %d rooms %d"),
                    *Action.ToString(), Seed, WitnessLevel, Plan.SelectedPhysicalRoomCount));
                Requests.Add(Action);
            }
        }
        if (Blockers.Contains(Puzzle.VariantId)) { continue; }
        AddInfo(FString::Printf(TEXT("Hunt level %d seed %d variant %s physical rooms %d"),
            WitnessLevel, Seed, *Puzzle.VariantId.ToString(), Plan.SelectedPhysicalRoomCount));
        Blockers.Add(Puzzle.VariantId);
        const auto* Room = Record.Layout.Rooms.FindByPredicate([&Puzzle](const auto& Row) { return Row.SlotId == Puzzle.RoomId; });
        const auto* Gate = Record.Layout.Connections.FindByPredicate([&Puzzle](const auto& Link)
            { return Link.ConnectionId == Puzzle.GateConnectionId; });
        TestTrue(TEXT("One tier I blocker owns its outbound gate; the objective gate is independent"),
            Puzzle.Tier == 1 && Plan.PuzzleGateIds.Num() == 1 && Gate && Gate->First.RoomInstanceId == Puzzle.RoomId
            && Gate->ConnectionId != Plan.Milestones.FinalGateId);
        TestTrue(TEXT("The blocking room uses the straight medium kit"), Room && Room->TemplateId == TEXT("Rescue.Room.MediumStraight"));
        if (Puzzle.VariantId == KeyVariant)
        {
            if (!TestTrue(TEXT("The chase plan uses its authored east-facing orientation"), Room && Room->YawQuarterTurns == 0)) { return false; }
            const auto* Variant = Catalog->Variants.FindByPredicate([KeyVariant](const auto& Row) { return Row.VariantId == KeyVariant; });
            const auto* Module = Catalog->Templates.FindByPredicate([Room](const auto& Row) { return Row.TemplateId == Room->TemplateId; });
            if (!Variant || !Module) { AddError(TEXT("Missing admitted variant or module")); return false; }
            FGirlSaviorExpeditionAssemblySlot Slot;
            Slot.SlotId = Room->SlotId;
            Slot.bRequiresBlockingPuzzle = true;
            Slot.PuzzleGateConnectionId = Puzzle.GateConnectionId;
            FGirlSaviorResolvedExpeditionPuzzle Restored;
            auto Links = Record.Layout.Connections;
            TestTrue(TEXT("The original key assignment is replayable"),
                TryResolveRuntimeSlotPuzzle(*Catalog->Standard, Slot, *Variant, *Module, *Room, Links, Restored));
            for (auto& Link : Links)
            {
                for (auto* Endpoint : {&Link.First, &Link.Second})
                {
                    if (Endpoint->RoomInstanceId == Room->SlotId)
                    {
                        Endpoint->OpeningId = Endpoint->OpeningId == TEXT("East") ? TEXT("West") : TEXT("East");
                    }
                }
            }
            TestFalse(TEXT("Reject a western gate before materialization"),
                TryResolveRuntimeSlotPuzzle(*Catalog->Standard, Slot, *Variant, *Module, *Room, Links, Restored));
        }
        const auto Density = MeasureTableCombatDensity(Plan, *Catalog, Plan.PrimaryPath);
        TestTrue(TEXT("Finite fights still cover challenges"), Density.Challenges >= 1 && Density.OrdinaryRooms >= 2 * Density.Challenges);
        TestTrue(TEXT("A separate puzzle remains at a detour end"), Plan.Spurs.ContainsByPredicate([&Plan](const auto& Spur)
        {
            const auto* Terminal = Plan.Layout.Rooms.FindByPredicate([&Spur](const auto& Row) { return Row.SlotId == Spur.RoomIds.Last(); });
            return Terminal && (Terminal->RoleId == TEXT("SpurPuzzle") || Terminal->RoleId == TEXT("ThreeChests") || Terminal->RoleId == TEXT("MagicMirrors") || Terminal->RoleId == TEXT("MagicShootingGallery"));
        }));
        auto Invalid = Plan;
        const auto EarlyIndex = Invalid.PrimaryPath.IndexOfByKey(Plan.Milestones.EarlyExitSourceId);
        const int32 GateIndex = Invalid.Layout.Connections.IndexOfByPredicate([&Puzzle](const auto& Link)
            { return Link.ConnectionId == Puzzle.GateConnectionId; });
        if (TestTrue(TEXT("The test can locate the early return and original gate"), EarlyIndex > 0 && GateIndex != INDEX_NONE))
        {
            auto& Original = Invalid.Layout.Connections[GateIndex];
            auto* BeforeEarly = Invalid.Layout.Connections.FindByPredicate([&Invalid, EarlyIndex](const auto& Link)
                { return Link.Second.RoomInstanceId == Invalid.PrimaryPath[EarlyIndex]; });
            if (TestNotNull(TEXT("The test can locate the seam before early extraction"), BeforeEarly))
            {
                Swap(Original.InsertKind, BeforeEarly->InsertKind);
                Swap(Original.GatePurpose, BeforeEarly->GatePurpose);
                Invalid.PuzzleGateIds = {BeforeEarly->ConnectionId};
                FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
                TestFalse(TEXT("Admission rejects a gate cutting off early retreat"), ValidateRuntimeExpeditionTopology(Invalid, Diagnostics));
            }
        }
    }
    TestTrue(TEXT("Both mandatory directions occur on admitted Hunt layouts"), Directions.Contains(1) && Directions.Contains(-1));
    TestTrue(TEXT("The same family offers both request actions"), Requests.Contains(TEXT("CapriciousDoor.Vase"))
        && Requests.Contains(TEXT("CapriciousDoor.Statue")));
    TestTrue(TEXT("Fresh Hunt generation produces the Runaway Key"), Blockers.Contains(KeyVariant));
    TestTrue(TEXT("Fresh Hunt generation also produces the Capricious Door"), Blockers.Contains(VaseVariant));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSharedPuzzleFallbackTest,
    "GirlSavior.ExpeditionRuntimeGeneration.SharedPuzzleFallback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSharedPuzzleFallbackTest::RunTest(const FString&)
{
    FTableLaunchFixture Fixture;
    if (!Fixture.Load(TEXT("Hunt.Stonebreaker"), *this)) { return false; }
    Fixture.SetHighProgression();
    // Only the owning embedded object has the trusted save key. Restore its in-memory rows on every exit.
    auto* Catalog = Fixture.Card->LaunchPolicy.Generation.Get();
    const auto Original = Catalog->Variants;
    TGuardValue Guard(Catalog->Variants, Original);
    auto* Table = DuplicateObject<UGirlSaviorExpeditionCatalog>(Fixture.Table, GetTransientPackage());
    FText Error;
    for (const int32 Count : {29, 30, 40, 41})
    {
        Table->RouteSize.LengthRatioPercent = 100;
        Table->RouteSize.StartingRoomCount = Table->RouteSize.SharedRoomLimit = Count;
        auto Launch = Fixture.Launch;
        if (!TestTrue(TEXT("Force the boundary through normal planning"),
            TryPrepareGeneratedExpeditionLaunch(Table, Fixture.Campaign, 0, Launch, Error) && Launch.AssemblyRecord)) { return false; }
        const auto& Layout = Launch.AssemblyRecord->Layout;
        TestEqual(TEXT("Exact physical size"), Layout.Rooms.Num(), Count);
        TestEqual(TEXT("Required shared gate"), Launch.AssemblyRecord->RuntimePlan->PuzzleGateIds.Num(), int32(Count >= 30));
        if (Count != 30) { continue; }
        const auto* First = Layout.Puzzles.FindByPredicate([](const auto& Row)
            { return Row.Role == EGirlSaviorExpeditionPuzzleRole::Blocking; });
        if (!TestNotNull(TEXT("Gate has an interaction"), First)) { return false; }
        for (auto& Row : Catalog->Variants)
        {
            if (Row.VariantId == First->VariantId) { Row.PuzzleAnchors.PrimaryAction.SetLocation(FVector(9999, 0, 0)); }
        }
        auto Other = Fixture.Launch;
        TestTrue(TEXT("A broken anchor retries the other blocker at the same size"),
            TryPrepareGeneratedExpeditionLaunch(Table, Fixture.Campaign, 0, Other, Error) && Other.AssemblyRecord
            && Other.AssemblyRecord->Layout.Rooms.Num() == Count
            && Other.AssemblyRecord->Layout.Puzzles.ContainsByPredicate([First](const auto& Row)
                { return Row.Role == EGirlSaviorExpeditionPuzzleRole::Blocking && Row.FamilyId != First->FamilyId; }));
        Catalog->Variants.RemoveAll([](const auto& Row) { return Row.PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Blocking; });
        auto Rejected = Fixture.Launch;
        TestTrue(TEXT("Missing gates leave the draft unbound"),
            !TryPrepareGeneratedExpeditionLaunch(Table, Fixture.Campaign, 0, Rejected, Error)
            && !Error.IsEmpty() && !Rejected.AssemblyRecord);
        Catalog->Variants = Original;
        Catalog->Variants.RemoveAll([](const auto& Row)
        {
            return Row.PuzzleRole == EGirlSaviorExpeditionPuzzleRole::Side || Row.AllowedSlotRoles.Contains(TEXT("ThreeChests"))
                || Row.AllowedSlotRoles.Contains(TEXT("MagicMirrors")) || Row.AllowedSlotRoles.Contains(TEXT("MagicShootingGallery"));
        });
        TestTrue(TEXT("Missing terminals cannot be replaced by a gate"),
            !TryPrepareGeneratedExpeditionLaunch(Table, Fixture.Campaign, 0, Rejected, Error)
            && !Error.IsEmpty() && !Rejected.AssemblyRecord);
        Catalog->Variants = Original;
    }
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
    FTableLaunchFixture Fixture;
    if (!Fixture.Load(FName(MissionName), *this))
    {
        return false;
    }
    Fixture.Launch.bReplayForResources = bReplay;
    if (bReplay)
    {
        Fixture.Campaign.UnlockedWeaponIds.AddUnique(Fixture.Launch.MissionSpec.RewardWeaponId);
    }

    const auto* Catalog = Fixture.Card->LaunchPolicy.Generation.Get();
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
                const bool bBoulderPair = Room.RoleId == TEXT("RollingBoulder");
                const bool bRosterValid = bBoulderPair
                    ? Room.FiniteEncounterRoles.Num() == 2 && !Room.FiniteEncounterRoles.ContainsByPredicate(
                        [](auto Role) { return Role != EGirlSaviorEnemyRole::Pursuer; })
                    : Room.FiniteEncounterRoles.Num() >= 3 && Room.FiniteEncounterRoles.Num() <= 6
                        && Room.FiniteEncounterRoles.Contains(EGirlSaviorEnemyRole::Pursuer);
                TestTrue(TEXT("Finite room has a complete recipe"), !Room.WaveProfile.IsNull() && bRosterValid);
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
    TSet<FName> FloorVariants;
    TSet<FName> SlimeVariants;
    TSet<FName> SlipperyFloorVariants;
    TSet<FName> DuckCurseVariants;
    TSet<FName> BoulderVariants;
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
            TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, Seed, Launch, Error)
            && Launch.AssemblyRecord.IsValid() && Launch.AssemblyRecord->RuntimePlan.IsValid() && Launch.ValidateMission(Error)))
        {
            AddInfo(Error.ToString());
            return false;
        }
        TestTrue(TEXT("Each Table room retains its admitted module class"), CheckFrozenModuleBindings(Launch));
        const auto& Record = *Launch.AssemblyRecord;
        TestTrue(TEXT("The Table assembly record has no catalog shape"), Record.Layout.ShapeId.IsNone());
        CheckRoomSizes(*Record.RuntimePlan);
        const auto& Plan = *Record.RuntimePlan;
        TestTrue(TEXT("Both paths respect the card limits"), Settings.AllowsPaths(Plan.PrimaryPath.Num(), Plan.AlternatePath.Num()));
        int32 SupplyRooms = 0;
        int32 TrapTrials = 0;
        TSet<FName> SelectedTraps;
        for (const auto& Room : Record.Layout.Rooms)
        {
            if (MissionName == TEXT("Rescue.Liora"))
            {
                const auto* Module = Catalog->Templates.FindByPredicate([&Room](const auto& Row) { return Row.TemplateId == Room.TemplateId; });
                TestTrue(TEXT("Liora rooms clear the holding wall at -96 m"), Module
                    && Room.GridCenter.X - Module->FootprintInGridSteps[Room.YawQuarterTurns % 2] / 2 >= -90);
            }
            if (Room.RoleId == TEXT("Supplies")) { ++SupplyRooms; }
            if (Room.RoleId == TEXT("BetrayingFloor"))
            {
                ++Floors;
                if (!FloorVariants.Contains(Room.VariantId))
                {
                    AddInfo(FString::Printf(TEXT("Floor64 %s level=%d seed=%d variant=%s"), *MissionName, Level, Seed, *Room.VariantId.ToString()));
                    FloorVariants.Add(Room.VariantId);
                }
                TestTrue(TEXT("Every new pit has a chest"), Room.VariantId.ToString().EndsWith(TEXT(".Trial")));
            }
            if (Room.RoleId == TEXT("StickySlime") && !SlimeVariants.Contains(Room.VariantId))
            {
                AddInfo(FString::Printf(TEXT("Slime65 %s level=%d seed=%d variant=%s"), *Parameters, Level, Seed, *Room.VariantId.ToString()));
                SlimeVariants.Add(Room.VariantId);
            }
            if (Room.RoleId == TEXT("SlipperyFloor") && !SlipperyFloorVariants.Contains(Room.VariantId))
            {
                AddInfo(FString::Printf(TEXT("Slippery66 %s level=%d seed=%d variant=%s"), *Parameters, Level, Seed, *Room.VariantId.ToString()));
                SlipperyFloorVariants.Add(Room.VariantId);
            }
            if (Room.RoleId == TEXT("DuckCurse") && !DuckCurseVariants.Contains(Room.VariantId))
            {
                AddInfo(FString::Printf(TEXT("Duck67 %s level=%d seed=%d variant=%s"), *Parameters, Level, Seed, *Room.VariantId.ToString()));
                DuckCurseVariants.Add(Room.VariantId);
            }
            if (Room.RoleId == TEXT("RollingBoulder")) { BoulderVariants.Add(Room.VariantId); }
            if (IsRuntimeTrapRole(Room.RoleId))
            {
                TestFalse(TEXT("Unique trap family"), SelectedTraps.Contains(Room.RoleId));
                SelectedTraps.Add(Room.RoleId);
                TrapTrials += int32(Room.VariantId.ToString().EndsWith(TEXT(".Trial")));
            }
            if (Room.RoleId == TEXT("SpurHost") && Room.bRiskBranch) { ++RiskHosts; }
            if (Room.VariantId.ToString().StartsWith(TEXT("Runtime.Transit.")) && Room.RoleId != TEXT("Supplies"))
            {
                ++Puzzles;
                TestTrue(TEXT("A transit puzzle stays passable"), Room.ActiveOpeningIds.Num() == 2 && Plan.PrimaryPath.Contains(Room.SlotId));
            }
        }
        TestTrue(TEXT("At most one trap trial"), TrapTrials <= 1);
        TestTrue(TEXT("Physical room quota"), SelectedTraps.Num() <= FMath::Clamp((Record.Layout.Rooms.Num()+7)/15,1,3));
        TestTrue(TEXT("Only a pit reward may accompany a sealed elite"), TrapTrials == 0
            || SelectedTraps.Contains(TEXT("BetrayingFloor"))
            || !Record.Layout.Rooms.ContainsByPredicate([](const auto& Room) { return Room.RoleId == TEXT("SpurElite"); }));
        Supplies += SupplyRooms;
        TestTrue(TEXT("Supplies use the configured card cap"), SupplyRooms <= Settings.SupplyLimit);
        if (Level == Rules.MaximumLevel && !Plan.AlternatePath.IsEmpty())
        {
            ForkLengths.Add(Record.Layout.SecondBranchRoomCount);
            RiskDifferences.Add(Plan.AlternatePath.Num() - Plan.PrimaryPath.Num());
        }
        const int32 Count = Record.Layout.Rooms.Num();
        FString Terminals, Gates, Traps;
        for (const auto& Room : Record.Layout.Rooms)
        {
            const FString Entry = Room.SlotId.ToString() + TEXT("=") + Room.VariantId.ToString() + TEXT("|");
            if (IsRuntimeTrapRole(Room.RoleId)) { Traps += Entry; }
            if (Plan.Spurs.ContainsByPredicate([&](const auto& Spur) { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Room.SlotId; }))
            {
                Terminals += Entry;
            }
            for (const auto& Link : Record.Layout.Connections)
            {
                if (Link.First.RoomInstanceId == Room.SlotId && Plan.PuzzleGateIds.Contains(Link.ConnectionId))
                {
                    Gates += Link.ConnectionId.ToString() + TEXT("/") + Entry;
                }
            }
        }
        UE_LOG(LogTemp, Display, TEXT("PuzzlePlacement,%s,%d,%d,%d,%d,%d,%d,%s,%s,%s,%d"),
            *Parameters, Level, Seed, Count, Plan.AlternatePath.Num(), Plan.Spurs.Num(),
            MeasureTableCombatDensity(Plan, *Catalog).CombatRooms, *Gates, *Terminals, *Traps, Plan.bUsedPlacementReserve);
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
        TestEqual(TEXT("One common gate from thirty physical rooms"), Plan.PuzzleGateIds.Num(), int32(Count >= 30));
        TestTrue(TEXT("Guaranteed side puzzle at a terminal"), Plan.Spurs.ContainsByPredicate([&Record](const auto& Spur)
        {
            return !Spur.RoomIds.IsEmpty() && Record.Layout.Rooms.ContainsByPredicate([&](const auto& Room)
            {
                return Room.SlotId == Spur.RoomIds.Last() && Room.ActiveOpeningIds.Num() == 1
                    && (Room.RoleId == TEXT("SpurPuzzle") || Room.RoleId == TEXT("MagicMirrors")
                        || Room.RoleId == TEXT("ThreeChests") || Room.RoleId == TEXT("MagicShootingGallery"));
            });
        }));
    }

    AddInfo(FString::Printf(TEXT("Table variety supplies=%d puzzles=%d floors=%d riskHosts=%d forkLengths=%d riskDeltas=%d"),
        Supplies, Puzzles, Floors, RiskHosts, ForkLengths.Num(), RiskDifferences.Num()));
    AddInfo(FString::Printf(TEXT("Detour geometry bent=%d straight=%d"), BentSpurs, StraightSpurs));
    TestTrue(TEXT("Every card supports bends and straight detours"), BentSpurs > 0 && StraightSpurs > 0);
    TestTrue(TEXT("Current card draws supplies and floor trials"), Supplies > 0 && Floors > 0);
    TestFalse(TEXT("Every departure mode can generate slime"), SlimeVariants.IsEmpty());
    TestFalse(TEXT("Every departure mode can generate slippery floor"), SlipperyFloorVariants.IsEmpty());
    TestFalse(TEXT("Every departure mode can generate Duck Curse"), DuckCurseVariants.IsEmpty());
    TestFalse(TEXT("Every departure mode can generate Rolling Boulder"), BoulderVariants.IsEmpty());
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
    const bool bAdmitted = TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, 0,
        Rejected, Error, EGirlSaviorGeneratedLaunchFault::ImpossibleGeometry);
    TestTrue(TEXT("Failed native placement does not replace the card with a historical shape or authored fallback"),
        !bAdmitted && !Error.IsEmpty() && !Rejected.AssemblyRecord.IsValid() && Rejected.ExpeditionMap == Fixture.Launch.ExpeditionMap);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPassageProjectionTest, "GirlSavior.Seamless.ProjectedPlan",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPassageProjectionTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    // Exercise the real world-space offset, not just distant empty sockets. Seed zero
    // previously placed the Hunt approach and Gathering exit inside the streamed Camp.
    for (const auto& Entry : GirlSavior::Passage::EntranceRoster())
    {
        FTableLaunchFixture Fixture;
        if (!Fixture.Load(Entry.Mission, *this)) return false;
        if (Entry.SearchMode == GirlSavior::Passage::EMode::HeroineRescue && Entry.Mission != TEXT("Rescue.Liora"))
        {
            Fixture.Campaign.CompletedExpeditionTeachingMissionIds.Add(TEXT("Rescue.Liora"));
            Fixture.Campaign.RescuedHeroineIds.Add(TEXT("Liora"));
            if (Entry.Mission == TEXT("Rescue.Saira")) Fixture.Campaign.RescuedHeroineIds.Add(TEXT("Ida"));
        }
        const auto Path = GirlSavior::Passage::FPath::AtGateway(FTransform::Identity, Entry.FacesY());
        const FVector Socket = FVector(7100.,245.,0.) + Entry.Offset() - Path.Camp.GetLocation();
        for (int32 Seed : {0, 1, 7, 42})
        {
            auto Launch = Fixture.Launch;
            FText Error;
            FGirlSaviorExpeditionLayoutMaterializer Placement;
            Placement.SetPassageSocket(FTransform(Socket), GirlSavior::Passage::OccupiedCamp(FVector2D::ZeroVector));
            if (!TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, Seed, Launch, Error)
                || !Launch.AssemblyRecord || !Placement.ResolvePassageProjection(*Launch.AssemblyRecord, *Launch.AssemblyCatalog, Error))
            {
                AddError(FString::Printf(TEXT("Camp projection %s seed %d: %s"), *Entry.Mission.ToString(), Seed, *Error.ToString()));
                return false;
            }
        }
    }
    for (const bool bRescue : {false, true})
    {
        FTableLaunchFixture Fixture;
        if (!Fixture.Load(bRescue ? TEXT("Rescue.Liora") : TEXT("ResourceGathering.Weapon"), *this)) return false;
        const auto& Rules = Fixture.Launch.PermanentBuild.ExperienceRules;
        Fixture.Campaign.Progression.BankedExperience = int64(Rules.MaximumLevel - 1) * Rules.ExperiencePerLevel;
        const int32 Seed = bRescue ? 693317394 : 0;
        auto Baseline = Fixture.Launch;
        auto AsyncLaunch = Fixture.Launch;
        FText Error;
        if (!TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, Seed, Baseline, Error)) return false;
        FExpeditionPlanningPoll Poll;
        const auto Plan = [&]()
        {
            return TryPrepareGeneratedExpeditionLaunch(Fixture.Table, Fixture.Campaign, Seed, AsyncLaunch, Error,
                EGirlSaviorGeneratedLaunchFault::None, &Poll);
        };
        TestTrue(TEXT("One nonblocking placement request"), !Plan() && Poll.bPending && !AsyncLaunch.AssemblyRecord);
        Poll = {};
        const double Deadline = FPlatformTime::Seconds() + 10.;
        bool bReady = false;
        do
        {
            bReady = Plan();
            if (Poll.bPending) FPlatformProcess::SleepNoStats(.001f);
        } while (Poll.bPending && FPlatformTime::Seconds() < Deadline);
        if (!TestTrue(TEXT("Replanned after cancellation"), bReady && AsyncLaunch.AssemblyRecord.IsValid())) return false;
        const auto& Record = *AsyncLaunch.AssemblyRecord;
        const auto& Canonical = Baseline.AssemblyRecord->Layout;
        TestEqual(TEXT("Physical budget"), Record.Layout.Rooms.Num(), bRescue ? 50 : 33);
        TestTrue(TEXT("Identical placements and graph"), Record.Layout.Rooms == Canonical.Rooms
            && Record.Layout.Connections == Canonical.Connections && Record.Layout.WallCaps == Canonical.WallCaps
            && Record.EntryOpening == Baseline.AssemblyRecord->EntryOpening);
        FGirlSaviorExpeditionLayoutMaterializer Placement;
        for (const FVector Origin : {FVector(200000, 65000, 0), FVector(-160000, 48000, 0)})
        {
            for (int32 Turn = 0; Turn < 4; ++Turn)
            {
                const FTransform Socket(FRotator(0., Turn * 90., 0.), Origin);
                Placement.SetPassageSocket(Socket);
                if (!TestTrue(TEXT("Whole map fits at rotated socket"),
                    Placement.ResolvePassageProjection(Record, *AsyncLaunch.AssemblyCatalog, Error))) return false;
                for (const auto& Row : Record.Layout.Rooms)
                {
                    const FVector Position(Row.GridCenter.X * Record.Layout.GridStepCm, Row.GridCenter.Y * Record.Layout.GridStepCm, 0.);
                    const FVector World = Placement.RouteToWorld.TransformPosition(Position);
                    TestTrue(TEXT("Reversible local placement"), Position.Equals(Placement.RouteToWorld.InverseTransformPosition(World), .001));
                    if (Row.SlotId == Record.EntryRoomId)
                    {
                        const FVector Inward = Socket.GetRotation().GetForwardVector();
                        TestTrue(TEXT("Start centre projects one half-depth inside gateway"), World.Equals(Origin + 1200. * Inward, .01));
                        TestTrue(TEXT("Ward offset rotates with frame"), Placement.RouteToWorld.TransformPosition(
                            Position + FVector(-805,0,95)).Equals(Origin + 395. * Inward + FVector(0,0,95), .01));
                    }
                }
            }
        }
        AddExpectedError(TEXT("does not fit the passage envelope"), EAutomationExpectedErrorFlags::Contains, 1);
        Placement.SetPassageSocket(FTransform(FVector(0,245,0)));
        TestFalse(TEXT("Occupied Camp rejected"), Placement.ResolvePassageProjection(Record, *AsyncLaunch.AssemblyCatalog, Error));
    }
    return true;
}

#endif
