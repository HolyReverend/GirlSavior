#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampDefinition.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "Misc/AutomationTest.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

namespace
{
struct FEncounterRebalanceCard
{
    const TCHAR* TestName;
    const TCHAR* MissionId;
    const TCHAR* CatalogStem;
    const TCHAR* HistoricalSuffix;
    bool bResourceReplay = false;
    bool bUsesPacingRevision = false;
};

constexpr FEncounterRebalanceCard EncounterRebalanceCards[] = {
    {TEXT("Liora"), TEXT("Rescue.Liora"), TEXT("RescueLiora"), TEXT("MediumRooms"), false, true},
    {TEXT("StartingGathering"), TEXT("ResourceGathering.Weapon"), TEXT("ResourceGathering"), TEXT("RoomFormation"), false, true},
    {TEXT("BorderlandGathering"), TEXT("ResourceGathering.Borderland"), TEXT("ResourceGatheringBorderland"), TEXT("RoomFormation")},
    {TEXT("ShotgunSearch"), TEXT("WeaponSearch.Shotgun"), TEXT("SupplyVault"), TEXT("RoomFormation")},
    {TEXT("ShotgunReplay"), TEXT("WeaponSearch.Shotgun"), TEXT("SupplyVault"), TEXT("RoomFormation"), true},
    {TEXT("RifleSearch"), TEXT("WeaponSearch.AssaultRifle"), TEXT("AbandonedGuardroom"), TEXT("RoomFormation")},
    {TEXT("RifleReplay"), TEXT("WeaponSearch.AssaultRifle"), TEXT("AbandonedGuardroom"), TEXT("RoomFormation"), true},
    {TEXT("Stonebreaker"), TEXT("Hunt.Stonebreaker"), TEXT("HuntStonebreaker"), TEXT("RoomFormation")},
    {TEXT("Reconnaissance"), TEXT("Reconnaissance.Borderland"), TEXT("ReconnaissanceBorderland"), TEXT("RoomFormation")},
};

FString MakeEncounterRebalanceCatalogPath(const TCHAR* Stem, const TCHAR* Suffix)
{
    const FString Name = FString::Printf(TEXT("DA_ExpeditionAssembly_%s%s"), Stem, Suffix);
    return FString::Printf(TEXT("/Game/Data/DataAssets/Expeditions/%s.%s"), *Name, *Name);
}
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FGirlSaviorSavedEncounterRebalanceTest,
    "GirlSavior.Expeditions.EncounterRebalance.SavedCatalogs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FGirlSaviorSavedEncounterRebalanceTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
    for (const FEncounterRebalanceCard& Card : EncounterRebalanceCards)
    {
        OutNames.Add(Card.TestName);
        OutCommands.Add(Card.TestName);
    }
}

bool FGirlSaviorSavedEncounterRebalanceTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    using ERole = EGirlSaviorEnemyRole;
    const FEncounterRebalanceCard* Card = nullptr;
    for (const FEncounterRebalanceCard& Candidate : EncounterRebalanceCards)
    {
        if (Parameters == Candidate.TestName)
        {
            Card = &Candidate;
            break;
        }
    }
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestTrue(TEXT("The test case and published Camp data are available"),
        Card && Camp && Camp->ExpeditionCatalog && Camp->ProgressionRules))
    {
        return false;
    }

    FText Error;
    const auto* Definition = Camp->ExpeditionCatalog->FindUniqueExpedition(FName(Card->MissionId), Error);
    if (!TestNotNull(TEXT("The Table mission resolves"), Definition))
    {
        AddError(Error.ToString());
        return false;
    }
    const auto& CatalogReference = Definition->LaunchPolicy.AssemblyCatalog;
    const auto* Catalog = CatalogReference.LoadSynchronous();
    const auto* Historical = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr,
        *MakeEncounterRebalanceCatalogPath(Card->CatalogStem, Card->HistoricalSuffix));
    if (!TestTrue(TEXT("The Table selects the exact finite catalog and the historical source still loads"),
        Catalog && CatalogReference.ToSoftObjectPath() == FSoftObjectPath(
            MakeEncounterRebalanceCatalogPath(Card->CatalogStem,
                Card->bUsesPacingRevision ? TEXT("EncounterRebalancePacing") : TEXT("EncounterRebalance")))
        && Catalog->bUseFiniteEncounters && Historical && !Historical->bUseFiniteEncounters))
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
    TestTrue(TEXT("The same saved shell supports both catalog identities"),
        Catalog->DestinationMap == Historical->DestinationMap && Route
        && Route->SupportsGeneratedCatalog(Catalog) && Route->SupportsGeneratedCatalog(Historical));
    TestTrue(TEXT("The route keeps the accepted grid"), Catalog->Standard && Historical->Standard
        && Catalog->Standard->GridStepCm == Historical->Standard->GridStepCm);

    FGirlSaviorCampaignState Campaign;
    Campaign.UnlockedWeaponIds.Add(GirlSavior::Weapons::GetStarterWeaponId());
    if (Definition->MissionId == TEXT("Rescue.Liora"))
    {
        Campaign.CompletedExpeditionTeachingMissionIds.Add(Definition->MissionId);
    }
    FGirlSaviorExpeditionLaunch Launch;
    Launch.MissionId = Definition->MissionId;
    Launch.MissionDefinition = FSoftObjectPath(Definition);
    Launch.MissionSpec = Definition->MakeSpec();
    Launch.ExpeditionMap = Launch.MissionSpec.DestinationMap;
    Launch.CampMap = Camp->CampMap;
    Launch.WeaponTable = Camp->WeaponTable;
    Launch.PermanentBuild.ExperienceRules = Camp->ProgressionRules->ExperienceRules;
    Launch.bReplayForResources = Card->bResourceReplay;
    if (Card->bResourceReplay)
    {
        Campaign.UnlockedWeaponIds.Add(Launch.MissionSpec.RewardWeaponId);
    }

    if (!TestTrue(TEXT("The ordinary departure resolves its type profile"),
        Camp->ExpeditionCatalog->TryResolveDepartureType(Launch.MissionSpec.Mode, Launch.TypeSnapshot, Error)))
    {
        AddError(Error.ToString());
        return false;
    }

    auto RepeatedLaunch = Launch;
    constexpr int32 Seed = 1;
    if (Card->bUsesPacingRevision)
    {
        const FSoftObjectPath PreviousPath(MakeEncounterRebalanceCatalogPath(Card->CatalogStem, TEXT("EncounterRebalance")));
        TSoftObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> PreviousCatalog(PreviousPath);
        auto PreviousLaunch = Launch;
        auto Resumed = Launch;
        PreviousLaunch.RunId = FGuid::NewGuid();
        Resumed.RunId = PreviousLaunch.RunId;
        if (!TestTrue(TEXT("The preceding finite catalog still admits its exact route in the current shell"),
            Route && Route->SupportsGeneratedCatalog(PreviousCatalog.LoadSynchronous())
            && TryPrepareGeneratedExpeditionLaunch(PreviousCatalog, Campaign, Seed, PreviousLaunch, Error)
            && PreviousLaunch.IsGeneratedLayout()))
        {
            AddError(Error.ToString());
            return false;
        }
        const bool bGathering = PreviousLaunch.MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering;
        auto PreviousRecordWithSources = MakeShared<FGirlSaviorExpeditionLayoutRecord>(*PreviousLaunch.AssemblyRecord);
        // Live shell readiness supplies sources before capture. Bind fixture sources in the same room roles.
        for (const auto& Room : PreviousRecordWithSources->Layout.Rooms)
        {
            if (Room.RoleId == TEXT("EarlyExit") || Room.RoleId == TEXT("FinalExit"))
            {
                PreviousRecordWithSources->Sources.Add({Room.SlotId, Room.RoleId, Room.SlotId});
            }
            if (bGathering)
            {
                if (Room.RoleId == TEXT("EarlyExit") || Room.RoleId == TEXT("ResourceCache"))
                {
                    PreviousRecordWithSources->Sources.Add({Room.SlotId, TEXT("Cache"), Room.ObjectiveId});
                }
                if (Room.RoleId == TEXT("FinalExit"))
                {
                    PreviousRecordWithSources->Sources.Add({Room.SlotId, TEXT("Cache"), TEXT("ResourceGathering.Cache.Final")});
                }
            }
            else if (Room.RoleId == TEXT("EarlyExit"))
            {
                PreviousRecordWithSources->Sources.Add({Room.SlotId, TEXT("Campfire"), TEXT("Fixture.Campfire")});
            }
            else if (Room.RoleId == TEXT("RescueArena"))
            {
                PreviousRecordWithSources->Sources.Add({Room.SlotId, TEXT("RescuePortal"), TEXT("Fixture.Portal")});
            }
        }
        if (PreviousRecordWithSources->Layout.Puzzle.IsSet())
        {
            const auto& Puzzle = PreviousRecordWithSources->Layout.Puzzle.GetValue();
            PreviousRecordWithSources->Sources.Add({Puzzle.RoomId, TEXT("Puzzle"), Puzzle.PuzzleId});
            PreviousRecordWithSources->Sources.Add({Puzzle.RoomId, TEXT("Cache"), Puzzle.CacheId});
            for (FName Input : Puzzle.InputOrder)
            {
                PreviousRecordWithSources->Sources.Add({Puzzle.RoomId, TEXT("PuzzleAction"), Input});
            }
        }
        PreviousLaunch.AssemblyRecord = PreviousRecordWithSources;

        FGirlSaviorExpeditionCheckpoint Checkpoint;
        Checkpoint.RecordVersion = FGirlSaviorExpeditionCheckpoint::FiniteEncounterRecordVersion;
        Checkpoint.RunId = PreviousLaunch.RunId;
        Checkpoint.MissionId = PreviousLaunch.MissionId;
        Checkpoint.RunType = bGathering
            ? EGirlSaviorExpeditionResultRunType::ResourceGathering : EGirlSaviorExpeditionResultRunType::HeroineRescue;
        Checkpoint.TypeSnapshot = PreviousLaunch.TypeSnapshot;
        Checkpoint.DestinationMap = PreviousLaunch.ExpeditionMap.ToSoftObjectPath();
        Checkpoint.Objective.ObjectiveId = GetGeneratedExpeditionObjectiveId(PreviousLaunch.MissionSpec);
        FString Reason;
        if (!TestTrue(TEXT("Capture the ready prior finite route in a v9 checkpoint"),
            TryCaptureGeneratedCheckpointLayout(PreviousLaunch, Checkpoint, Reason)))
        {
            AddError(Reason);
            return false;
        }
        if (!TestTrue(TEXT("Continue readmits the prior finite route from the v9 checkpoint"),
            TryPrepareGeneratedCheckpointLaunch(Checkpoint, Resumed, Error)
            && Resumed.IsGeneratedLayout()))
        {
            AddError(Error.ToString());
            return false;
        }
        const auto& PreviousRecord = *PreviousLaunch.AssemblyRecord;
        const auto& ResumedRecord = *Resumed.AssemblyRecord;
        TestTrue(TEXT("Continue retains the old identity, revision, placements, rosters and puzzle"),
            ResumedRecord.Catalog == PreviousPath && ResumedRecord.Catalog == PreviousRecord.Catalog
            && ResumedRecord.Layout.CatalogRevision == PreviousRecord.Layout.CatalogRevision
            && Catalog->Revision == PreviousRecord.Layout.CatalogRevision + 1
            && ResumedRecord.Layout.ShapeId == PreviousRecord.Layout.ShapeId
            && ResumedRecord.Layout.Rooms == PreviousRecord.Layout.Rooms
            && ResumedRecord.Layout.Connections == PreviousRecord.Layout.Connections
            && ResumedRecord.Layout.WallCaps == PreviousRecord.Layout.WallCaps
            && ResumedRecord.Layout.Puzzle == PreviousRecord.Layout.Puzzle
            && ResumedRecord.Sources == PreviousRecord.Sources);
    }
    Launch.RunId = FGuid::NewGuid();
    RepeatedLaunch.RunId = FGuid::NewGuid();
    if (!TestTrue(TEXT("The saved policy admits a generated departure through the regular resolver"),
        TryPrepareGeneratedExpeditionLaunch(CatalogReference, Campaign, Seed, Launch, Error)
        && Launch.IsGeneratedLayout() && Launch.ValidateMission(Error))
        || !TestTrue(TEXT("The same seed and campaign admit a second generated departure"),
            TryPrepareGeneratedExpeditionLaunch(CatalogReference, Campaign, Seed, RepeatedLaunch, Error)
            && RepeatedLaunch.IsGeneratedLayout()))
    {
        AddError(Error.ToString());
        return false;
    }
    const auto& Record = *Launch.AssemblyRecord;
    const auto& Repeated = RepeatedLaunch.AssemblyRecord->Layout;
    TestEqual(TEXT("The recorded catalog is the exact current Table catalog"), Record.Catalog, FSoftObjectPath(Catalog));
    TestTrue(TEXT("The repeated seed preserves every room, ordered roster, opening and puzzle"),
        Repeated.ShapeId == Record.Layout.ShapeId && Repeated.Rooms == Record.Layout.Rooms
        && Repeated.Connections == Record.Layout.Connections && Repeated.WallCaps == Record.Layout.WallCaps
        && Repeated.Puzzle == Record.Layout.Puzzle);
    const bool bNativePilot = Definition->MissionId == TEXT("Rescue.Liora")
        || Definition->MissionId == TEXT("Reconnaissance.Borderland");
    if (!TestEqual(TEXT("The two compact pilots use the runtime itinerary"), Record.RuntimePlan.IsValid(), bNativePilot))
    {
        return false;
    }

    FGirlSaviorResolvedExpeditionLayout LegacyLayout;
    if (bNativePilot)
    {
        TestTrue(TEXT("The native planner records its own algorithm revision without a legacy shape"),
            Record.Layout.AlgorithmRevision == FGirlSaviorRuntimeExpeditionPlan::CurrentAlgorithmRevision
            && Record.Layout.ShapeId.IsNone());
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        if (!TestTrue(TEXT("The previous planner can still resolve the catalog's historical finite shapes"),
            TryBuildExpeditionLayout(Record.Layout.Request, *Catalog, LegacyLayout, Diagnostics)))
        {
            AddInfo(Diagnostics.Reason);
            return false;
        }
    }
    const auto& Layout = bNativePilot ? LegacyLayout : Record.Layout;
    TestEqual(TEXT("The historical finite shapes retain their algorithm revision"), Layout.AlgorithmRevision,
        FGirlSaviorResolvedExpeditionLayout::FiniteEncounterAlgorithmRevision);

    const auto MatchesShape = [&Layout](const FGirlSaviorExpeditionAssemblyShape& Shape)
    {
        return Shape.ShapeId == Layout.ShapeId;
    };
    const auto* Shape = Catalog->Shapes.FindByPredicate(MatchesShape);
    const auto* HistoricalShape = Historical->Shapes.FindByPredicate(MatchesShape);
    if (!TestTrue(TEXT("The chosen shape exists in both saved revisions"), Shape && HistoricalShape))
    {
        return false;
    }
    TestTrue(TEXT("The matched shape preserves primary and alternate paths, pocket, and initial link count"),
        Shape->PrimaryPath == HistoricalShape->PrimaryPath && Shape->AlternatePath == HistoricalShape->AlternatePath
        && Shape->PocketSlotId == HistoricalShape->PocketSlotId && Shape->Slots.Num() == HistoricalShape->Slots.Num()
        && Shape->Links.Num() == HistoricalShape->Links.Num());
    for (const auto& Link : Shape->Links)
    {
        const auto* OldLink = HistoricalShape->Links.FindByPredicate(
            [&Link](const auto& Previous) { return Link.ConnectionId == Previous.ConnectionId; });
        TestTrue(Link.ConnectionId.ToString() + TEXT(" keeps its route endpoints and gate"),
            OldLink && Link.FirstSlotId == OldLink->FirstSlotId && Link.SecondSlotId == OldLink->SecondSlotId
            && Link.InsertKind == OldLink->InsertKind && Link.GetGatePurpose() == OldLink->GetGatePurpose());
    }

    if (Card->bUsesPacingRevision)
    {
        const auto FindRosterSize = [&Layout](FName SlotId)
        {
            const auto* Room = Layout.Rooms.FindByPredicate([SlotId](const auto& Row) { return Row.SlotId == SlotId; });
            return Room ? Room->FiniteEncounterRoles.Num() : INDEX_NONE;
        };
        if (Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::ResourceGathering)
        {
            const int32 Count = FindRosterSize(TEXT("ResourceGathering.Generated.ApproachPassage"));
            TestTrue(TEXT("Starting Gathering fills the common passage before the early hub with an ordinary group"),
                Count == 3 || Count == 4);
            TestEqual(TEXT("The first quiet branch hall remains empty"), FindRosterSize(TEXT("ResourceGathering.Generated.Quiet1")), 0);
        }
        else
        {
            const int32 ShooterCount = FindRosterSize(TEXT("Rescue.Liora.RiskShooter"));
            const int32 ChargerCount = FindRosterSize(TEXT("Rescue.Liora.RiskCharger"));
            TestTrue(TEXT("Liora's risky branch builds from an ordinary shooter group to a reinforced charger group"),
                (ShooterCount == 3 || ShooterCount == 4) && (ChargerCount == 5 || ChargerCount == 6));
            TestEqual(TEXT("The rescue approach remains a rest hall"), FindRosterSize(TEXT("Rescue.Liora.Approach")), 0);

            auto* ConstrainedCatalog = DuplicateObject(Catalog, GetTransientPackage());
            const auto* RiskChargerSlot = Shape->Slots.FindByPredicate([](const auto& Row)
                { return Row.SlotId == TEXT("Rescue.Liora.RiskCharger"); });
            auto* ConstrainedVariant = RiskChargerSlot ? ConstrainedCatalog->Variants.FindByPredicate(
                [RiskChargerSlot](const auto& Row) { return Row.VariantId == RiskChargerSlot->RequiredVariantId; }) : nullptr;
            if (TestNotNull(TEXT("The reinforced room has a dedicated finite variant"), ConstrainedVariant))
            {
                ConstrainedVariant->ApproachCapacity = 2;
                for (auto& CandidateShape : ConstrainedCatalog->Shapes)
                {
                    CandidateShape.bAllowNewDepartures = CandidateShape.ShapeId == Layout.ShapeId;
                }
                auto ConstrainedRequest = Layout.Request;
                ConstrainedRequest.Budget.NormalizedDifficulty = 1.0;
                FGirlSaviorResolvedExpeditionLayout ConstrainedLayout;
                FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
                if (TestTrue(TEXT("A restricted entrance still admits the route"),
                    TryBuildExpeditionLayout(ConstrainedRequest, *ConstrainedCatalog, ConstrainedLayout, Diagnostics)))
                {
                    const auto* ReinforcedRoom = ConstrainedLayout.Rooms.FindByPredicate([](const auto& Row)
                        { return Row.SlotId == TEXT("Rescue.Liora.RiskCharger"); });
                    TestTrue(TEXT("A six-enemy roster survives the two-place approach limit"),
                        ConstrainedLayout.ShapeId == Layout.ShapeId && ReinforcedRoom && ReinforcedRoom->FiniteEncounterRoles.Num() == 6
                        && ReinforcedRoom->WaveSettings.TargetCount == 6 && ReinforcedRoom->WaveSettings.MaximumGroupSize == 2);
                }
                else
                {
                    AddInfo(Diagnostics.Reason);
                }
            }
        }
    }

    if (Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::Reconnaissance)
    {
        TSet<ERole> SelectedRoles;
        for (const auto& Room : Record.Layout.Rooms)
        {
            SelectedRoles.Append(Room.FiniteEncounterRoles);
        }
        TestTrue(TEXT("Early Reconnaissance selects only Pursuers before the Liora lessons"),
            SelectedRoles.Num() == 1 && SelectedRoles.Contains(ERole::Pursuer));
        TestTrue(TEXT("The live bind receives exactly the selected roster roles, excluding unrealized recipes"),
            Launch.MissionSpec.EnemyRoles.Num() == SelectedRoles.Num()
            && Launch.MissionSpec.EnemyRoles.Contains(ERole::Pursuer));
    }

    auto Corrupted = Layout;
    int32 FiniteRoomCount = 0;
    for (auto& Room : Corrupted.Rooms)
    {
        const auto MatchesRoom = [&Room](const FGirlSaviorExpeditionAssemblySlot& Slot) { return Slot.SlotId == Room.SlotId; };
        const auto* Slot = Shape->Slots.FindByPredicate(MatchesRoom);
        const auto* OldSlot = HistoricalShape->Slots.FindByPredicate(MatchesRoom);
        const FString Case = Room.SlotId.ToString();
        if (!TestTrue(Case + TEXT(" preserves physical placement and entry checkpoint eligibility"),
            Slot && OldSlot && Room.GridCenter == OldSlot->GridCenter && Slot->MaximumFootprint == OldSlot->MaximumFootprint
            && Slot->bSkipEntryCheckpoint == OldSlot->bSkipEntryCheckpoint))
        {
            continue;
        }
        const bool bPuzzle = Layout.Puzzle.IsSet() && Layout.Puzzle->RoomId == Room.SlotId;
        if (!Slot->bFiniteEncounter || bPuzzle)
        {
            TestTrue(Case + TEXT(" leaves the protected or puzzle binding outside finite scheduling"),
                Room.FiniteEncounterRoles.IsEmpty());
            if (!bPuzzle && !OldSlot->RequiredVariantId.IsNone())
            {
                TestEqual(Case + TEXT(" retains the original reserved variant"), Room.VariantId, OldSlot->RequiredVariantId);
            }
            continue;
        }

        const auto& Budget = Layout.Request.Budget;
        const double Difficulty = Budget.NormalizedDifficulty
            + (Slot->bRiskBranch ? Budget.GetTypeTuning().RiskBranchDifficultyBonus : 0.0);
        const int32 Size = Slot->bReinforcedEncounter ? 5 + int32(Difficulty >= 2.0 / 3.0) : 3 + int32(Difficulty >= 1.0 / 3.0);
        const auto* Profile = Cast<UGirlSaviorWaveProfile>(Room.WaveProfile.TryLoad());
        TestTrue(Case + TEXT(" stores one complete ordered recipe for the room pressure tier"),
            Room.FiniteEncounterRoles.Num() == Size && Room.WaveSettings.TargetCount == Size
            && Room.WaveSettings.MaximumGroupSize == Size && Room.WaveSettings.RefillThreshold == 0
            && Profile && Profile->Recipes.ContainsByPredicate([&Room](const auto& Recipe)
                { return Recipe.Roles == Room.FiniteEncounterRoles; }));
        TestTrue(Case + TEXT(" keeps a Pursuer and the required specialist in a repeat lesson"),
            Room.FiniteEncounterRoles.Contains(ERole::Pursuer)
            && (Room.RoleId != TEXT("RepeatShooter") || Room.FiniteEncounterRoles.Contains(ERole::Shooter))
            && (Room.RoleId != TEXT("RepeatCharger") || Room.FiniteEncounterRoles.Contains(ERole::Charger)));
        TestTrue(Case + TEXT(" keeps reserved objectives and support rooms outside finite scheduling"),
            Slot->ObjectiveId.IsNone() && Slot->TeachingThreatId.IsNone() && !Slot->bRequiresBlockingPuzzle
            && Slot->SlotId != Shape->OptionalSupplyRoomId && Slot->SlotId != Shape->PocketSlotId
            && Slot->MaximumFootprint == FIntPoint(24, 24));
        if (++FiniteRoomCount == 1 && !Room.FiniteEncounterRoles.IsEmpty())
        {
            Room.FiniteEncounterRoles.Pop();
        }
    }
    if (TestTrue(TEXT("At least one ordinary encounter was selected"), FiniteRoomCount > 0))
    {
        FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
        TestTrue(TEXT("Replay accepts the saved planner output before altering its roster"),
            ValidateResolvedExpeditionLayout(Layout, *Catalog, Diagnostics));
        TestFalse(TEXT("Replay rejects a shortened ordered roster even when all other room fields match"),
            ValidateResolvedExpeditionLayout(Corrupted, *Catalog, Diagnostics));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFiniteEncounterBudgetTest,
    "GirlSavior.Expeditions.EncounterRebalance.BudgetBoundaries",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFiniteEncounterBudgetTest::RunTest(const FString& Parameters)
{
    using GirlSavior::ExpeditionSelection::ResolveFiniteEncounterWaveSettings;
    FGirlSaviorExpeditionLaunchBudget Budget;
    Budget.Profile = EGirlSaviorExpeditionSelectionProfile::Rescue;
    for (const bool bReinforced : {false, true})
    {
        const double Threshold = bReinforced ? 2.0 / 3.0 : 1.0 / 3.0;
        const int32 MinimumSize = bReinforced ? 5 : 3;
        const FString Case = bReinforced ? TEXT("Reinforced") : TEXT("Standard");
        Budget.NormalizedDifficulty = 0.0;
        TestEqual(Case + TEXT(" starts with an entire low-budget group"),
            ResolveFiniteEncounterWaveSettings(Budget, false, bReinforced, 1.0).MaximumGroupSize, MinimumSize);
        Budget.NormalizedDifficulty = Threshold - Budget.GetTypeTuning().RiskBranchDifficultyBonus / 2.0;
        TestEqual(Case + TEXT(" stays small below its threshold on the ordinary path"),
            ResolveFiniteEncounterWaveSettings(Budget, false, bReinforced, 1.0).MaximumGroupSize, MinimumSize);
        TestEqual(Case + TEXT(" crosses its threshold on the risk branch"),
            ResolveFiniteEncounterWaveSettings(Budget, true, bReinforced, 1.0).MaximumGroupSize, MinimumSize + 1);
        Budget.NormalizedDifficulty = Threshold;
        TestEqual(Case + TEXT(" uses the larger complete group at the exact threshold"),
            ResolveFiniteEncounterWaveSettings(Budget, false, bReinforced, 1.0).MaximumGroupSize, MinimumSize + 1);
        Budget.NormalizedDifficulty = 1.0;
        TestEqual(Case + TEXT(" stays capped at high pressure even on the risk branch"),
            ResolveFiniteEncounterWaveSettings(Budget, true, bReinforced, 1.0).MaximumGroupSize, MinimumSize + 1);
    }
    return true;
}

#endif
