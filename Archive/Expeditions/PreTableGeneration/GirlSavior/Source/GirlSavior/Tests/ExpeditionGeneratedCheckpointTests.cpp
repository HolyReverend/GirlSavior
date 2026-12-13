#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedCheckpointTest, "GirlSavior.ExpeditionCheckpoints.GeneratedLayout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedCheckpointTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    using EFault = EGirlSaviorGeneratedLaunchFault;
    const auto* Rescue = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora.DA_Expedition_RescueLiora"));
    if (!TestNotNull(TEXT("Saved Liora expedition"), Rescue))
    {
        return false;
    }
    auto* TypeProfile = LoadObject<UGirlSaviorExpeditionTypeProfile>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/TypeProfiles/DA_ExpeditionType_Rescue.DA_ExpeditionType_Rescue"));
    if (!TestNotNull(TEXT("Saved Rescue type profile"), TypeProfile))
    {
        return false;
    }
    const auto BaselineType = TypeProfile->Settings;
    ON_SCOPE_EXIT { TypeProfile->Settings = BaselineType; };

    const auto MakeLaunch = [Rescue](FGuid RunId)
    {
        FGirlSaviorExpeditionLaunch Launch;
        Launch.RunId = RunId;
        Launch.MissionSpec = Rescue->MakeSpec();
        Launch.MissionId = Launch.MissionSpec.MissionId;
        Launch.ExpeditionMap = Launch.MissionSpec.DestinationMap;
        return Launch;
    };
    const struct FCase
    {
        const TCHAR* Name;
        int32 Seed;
        int32 RequestedLength;
        bool bPuzzleCatalog;
        bool bFallback;
        bool bProfileSnapshot;
    } Cases[] = {
        {TEXT("Legacy short"), 2, 11, false, false, false},
        {TEXT("Profiled long puzzle"), 1, 12, true, false, true},
        {TEXT("Legacy authored fallback"), 2, 11, false, true, false},
        {TEXT("Profiled authored puzzle fallback"), 1, 12, true, true, true},
    };

    for (const auto& Case : Cases)
    {
        const FGuid RunId = FGuid::NewGuid();
        auto Launch = MakeLaunch(RunId);
        TypeProfile->Settings = BaselineType;
        if (Case.bProfileSnapshot)
        {
            Launch.TypeSnapshot = TypeProfile->Settings;
        }
        const FGirlSaviorCampaignState Campaign;
        FText Error;
        if (!TestTrue(Case.Name, TryPrepareGeneratedExpeditionLaunch(Campaign, Case.Seed, {},
            Case.bFallback ? EFault::UseFallback : EFault::None, Launch, Error, Case.bPuzzleCatalog)))
        {
            AddInfo(Error.ToString());
            return false;
        }

        auto Original = MakeShared<FGirlSaviorExpeditionLayoutRecord>(*Launch.AssemblyRecord);
        if (!Case.bFallback)
        {
            // Generated source IDs are normally supplied by live readiness. Use known room roles so this
            // test can exercise preflight independently of world construction and navigation.
            for (const auto& Room : Original->Layout.Rooms)
            {
                if (Room.RoleId == TEXT("EarlyExit"))
                {
                    Original->Sources.Add({Room.SlotId, TEXT("EarlyExit"), Room.SlotId});
                    Original->Sources.Add({Room.SlotId, TEXT("Campfire"), TEXT("Fixture.Campfire")});
                }
                if (Room.RoleId == TEXT("RescueArena"))
                {
                    Original->Sources.Add({Room.SlotId, TEXT("RescuePortal"), TEXT("Fixture.Portal")});
                }
                if (Room.RoleId == TEXT("FinalExit"))
                {
                    Original->Sources.Add({Room.SlotId, TEXT("FinalExit"), Room.SlotId});
                }
            }
            if (Original->Layout.Puzzle.IsSet())
            {
                const auto& Puzzle = Original->Layout.Puzzle.GetValue();
                Original->Sources.Add({Puzzle.RoomId, TEXT("Puzzle"), Puzzle.PuzzleId});
                Original->Sources.Add({Puzzle.RoomId, TEXT("Cache"), Puzzle.CacheId});
                for (FName Input : Puzzle.InputOrder)
                {
                    Original->Sources.Add({Puzzle.RoomId, TEXT("PuzzleAction"), Input});
                }
            }
            Launch.AssemblyRecord = Original;
        }
        TestEqual(TEXT("Original requested path"), Original->RequestedPathLength, Case.RequestedLength);
        TestEqual(TEXT("Original authored decision"), Original->bAuthoredFallback, Case.bFallback);
        TestEqual(TEXT("Original puzzle assignment"), Original->Layout.Puzzle.IsSet(), Case.bPuzzleCatalog);
        if (Case.bProfileSnapshot)
        {
            FString Json, CodecError;
            FGirlSaviorExpeditionLayoutRecord Decoded;
            if (!TestTrue(TEXT("Encode and decode a schema 3 record with a type profile"),
                TrySerializeLayoutRecord(*Original, Json, CodecError) && TryDeserializeLayoutRecord(Json, Decoded, CodecError)))
            {
                AddError(CodecError);
                return false;
            }
            TestEqual(TEXT("Type snapshot layout schema"), Decoded.SchemaVersion, 3);
            TestTrue(TEXT("Layout JSON preserves exact type tuning"),
                Decoded.Layout.Request.Budget.TypeSnapshot == Launch.TypeSnapshot);
            const auto MissingProfile = Json.Replace(TEXT("\"typeSnapshot\":"), TEXT("\"removedProfile\":"));
            TestFalse(TEXT("Schema 3 rejects missing type settings"), TryDeserializeLayoutRecord(MissingProfile, Decoded, CodecError));
        }

        FGirlSaviorExpeditionCheckpoint Checkpoint;
        Checkpoint.RunId = RunId;
        Checkpoint.MissionId = Launch.MissionId;
        Checkpoint.RunType = EGirlSaviorExpeditionResultRunType::HeroineRescue;
        Checkpoint.TypeSnapshot = Launch.TypeSnapshot;
        if (!Case.bProfileSnapshot)
        {
            Checkpoint.RecordVersion = FGirlSaviorExpeditionCheckpoint::PersonalRequestRecordVersion;
        }
        Checkpoint.DestinationMap = Launch.ExpeditionMap.ToSoftObjectPath();
        Checkpoint.Objective.ObjectiveId = Launch.MissionSpec.RescuedHeroineId;
        const auto* LaterRoom = Original->Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == TEXT("EarlyExit"); });
        if (!TestNotNull(TEXT("Original early exit room"), LaterRoom))
        {
            return false;
        }
        Checkpoint.Marker.RoomId = LaterRoom->SlotId;
        Checkpoint.Marker.MarkerId = TEXT("Later.Marker");
        auto& Visit = Checkpoint.Route.Rooms.AddDefaulted_GetRef();
        Visit.RoomId = LaterRoom->SlotId;
        Visit.bVisited = true;
        Visit.bEntryCheckpointHandled = true;
        const auto* ObjectiveGate = Original->Layout.Connections.FindByPredicate([](const auto& Connection)
            { return Connection.GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective; });
        if (!TestNotNull(TEXT("Original objective gate"), ObjectiveGate))
        {
            return false;
        }
        auto& Gate = Checkpoint.Route.Connections.AddDefaulted_GetRef();
        Gate.ConnectionId = ObjectiveGate->ConnectionId;
        Gate.bGateOpen = true;
        if (Original->Layout.Puzzle.IsSet())
        {
            Checkpoint.Route.Puzzle.PuzzleId = Original->Layout.Puzzle->PuzzleId;
            Checkpoint.Route.Puzzle.bRequestRead = true;
        }

        FString Reason;
        if (!TestTrue(TEXT("Capture the prepared route into typed fields"), TryCaptureGeneratedCheckpointLayout(Launch, Checkpoint, Reason)))
        {
            AddInfo(Reason);
            return false;
        }
        TestTrue(TEXT("Captured visit remains attached to its room"),
            Checkpoint.Route.Rooms.ContainsByPredicate([LaterRoom](const auto& Room)
            { return Room.RoomId == LaterRoom->SlotId && Room.bVisited && Room.bEntryCheckpointHandled; }));
        TestTrue(TEXT("Captured open state remains attached to the objective gate"),
            Checkpoint.Route.Connections.ContainsByPredicate([ObjectiveGate](const auto& Connection)
            { return Connection.ConnectionId == ObjectiveGate->ConnectionId && Connection.bGateOpen; }));
        TestEqual(TEXT("Captured puzzle progress remains attached to its assignment"),
            Checkpoint.Route.Puzzle.bRequestRead, Original->Layout.Puzzle.IsSet());
        TestEqual(TEXT("Player marker stays in the later room"), Checkpoint.Marker.RoomId, LaterRoom->SlotId);
        TestEqual(TEXT("Record still has its canonical start marker"), Checkpoint.Route.Assembly.EntryMarkerId, Original->EntryMarkerId);
        TestTrue(TEXT("Canonical entry differs from the later player marker"),
            Checkpoint.Route.Assembly.EntryOpening.RoomInstanceId != Checkpoint.Marker.RoomId);

        auto Resumed = MakeLaunch(RunId);
        Resumed.PermanentBuild.StartingExperience = 100000;
        ++TypeProfile->Settings.Revision;
        TypeProfile->Settings.Tuning.EarlyWaveTargetCount = 8;
        TypeProfile->Settings.Tuning.MinimumGroupGapSeconds = 5.0;
        if (!TestTrue(TEXT("Readmit from the typed checkpoint without using current campaign progress"),
            TryPrepareGeneratedCheckpointLaunch(Checkpoint, Resumed, Error)))
        {
            AddInfo(Error.ToString());
            return false;
        }
        const auto& Actual = *Resumed.AssemblyRecord;
        TestTrue(TEXT("Continue takes the checkpoint settings after the asset is edited"),
            Resumed.TypeSnapshot == Launch.TypeSnapshot && Actual.Layout.Request.Budget.TypeSnapshot == Launch.TypeSnapshot);
        TestEqual(TEXT("Original run ID"), Actual.RunId, RunId);
        TestTrue(TEXT("Original destination"), Actual.Destination == Original->Destination);
        TestEqual(TEXT("Original fallback reason"), Actual.FallbackReason, Original->FallbackReason);
        TestEqual(TEXT("Original seed"), Actual.Layout.Request.Seed, Case.Seed);
        TestEqual(TEXT("Original progress budget"), Actual.Layout.Request.Budget.DifficultyBudget,
            Original->Layout.Request.Budget.DifficultyBudget);
        TestTrue(TEXT("Exact ordered room placements and numeric wave settings"), Actual.Layout.Rooms == Original->Layout.Rooms);
        TestTrue(TEXT("Exact connections and wall caps"),
            Actual.Layout.Connections == Original->Layout.Connections && Actual.Layout.WallCaps == Original->Layout.WallCaps);
        TestTrue(TEXT("Exact source order, puzzle assignment, sequence and awards"),
            Actual.Sources == Original->Sources && Actual.Layout.Puzzle == Original->Layout.Puzzle);

        auto Rejected = MakeLaunch(RunId);
        auto Changed = Checkpoint;
        ++Changed.Route.Assembly.CatalogRevision;
        TestFalse(TEXT("Incompatible catalog revision rejects without reroll"),
            TryPrepareGeneratedCheckpointLaunch(Changed, Rejected, Error));
        Changed = Checkpoint;
        ++Changed.Route.Rooms[0].GridCenter.X;
        TestFalse(TEXT("Changed room placement rejects without selecting a fallback"),
            TryPrepareGeneratedCheckpointLaunch(Changed, Rejected, Error));
        Changed = Checkpoint;
        Changed.Route.Assembly.EntryMarkerId = Checkpoint.Marker.MarkerId;
        TestFalse(TEXT("Later marker cannot replace the canonical start"),
            TryPrepareGeneratedCheckpointLaunch(Changed, Rejected, Error));
        Changed = Checkpoint;
        Changed.Route.Sources.Reset();
        TestFalse(TEXT("A record without acknowledged sources cannot be restored"),
            TryPrepareGeneratedCheckpointLaunch(Changed, Rejected, Error));
        TestTrue(TEXT("A rejected record never publishes a replacement launch"),
            !Rejected.AssemblyRecord.IsValid() && Rejected.ExpeditionMap == Rescue->DestinationMap && Rejected.RunId == RunId);
    }
    return true;
}

#endif
