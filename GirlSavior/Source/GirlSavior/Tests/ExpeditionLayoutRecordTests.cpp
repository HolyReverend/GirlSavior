#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/Reverse.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Misc/AutomationTest.h"

using namespace GirlSavior::ExpeditionAssembly;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLayoutRecordRoundTripTest,
    "GirlSavior.ExpeditionRoomSelection.Record.RoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLayoutRecordMalformedTest,
    "GirlSavior.ExpeditionRoomSelection.Record.Malformed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
FGirlSaviorExpeditionLayoutRecord MakeLayoutRecord()
{
    FGirlSaviorExpeditionLayoutRecord Record;
    Record.RunId = FGuid(1, 2, 3, 4);
    Record.Destination = FSoftObjectPath(TEXT("/Game/Maps/Rescue.Rescue"));
    Record.Catalog = FSoftObjectPath(TEXT("/Game/Data/Rooms.Rooms"));
    Record.EntryRoomId = TEXT("Start");
    Record.EntryMarkerId = TEXT("Start.SafePocket");
    Record.EntryOpening = { TEXT("Start"), TEXT("East") };
    Record.EntryConnectionId = TEXT("Start.Arena");
    Record.RequestedPathLength = 3;
    Record.Sources = {
        { TEXT("Arena"), TEXT("WaveEntrance"), TEXT("WestBank") },
        { TEXT("Arena"), TEXT("RescuePortal"), TEXT("Rescue.Liora.Portal") },
        { TEXT("Pocket"), TEXT("Cache"), TEXT("Cache.Side") },
    };

    auto& Layout = Record.Layout;
    Layout.CatalogRevision = 7;
    Layout.AlgorithmRevision = 1;
    Layout.Request.MissionId = TEXT("Rescue.Liora");
    Layout.Request.ObjectiveId = TEXT("Liora");
    Layout.Request.Seed = MIN_int32;
    auto& Budget = Layout.Request.Budget;
    Budget.Profile = EGirlSaviorExpeditionSelectionProfile::Rescue;
    Budget.Progress = { 7, 2, 1, 8, 3, 4 };
    Budget.MissionMultiplier = 2.0;
    Budget.ProgressFraction = 0.12345678901234568;
    Budget.DifficultyBudget = 2.086419752308642;
    Budget.NormalizedDifficulty = 0.6390704425344953;
    Budget.BasePathLength = 11;
    Layout.Request.Eligibility.UnlockIds = { TEXT("Unlock.Z"), TEXT("Unlock.A") };
    Layout.Request.Eligibility.KnownThreatIds = { TEXT("Shooter"), TEXT("Charger") };
    Layout.ShapeId = TEXT("FixtureLayout");
    Layout.GridStepCm = 150.25;
    Layout.PathLength = 2;
    Layout.SecondBranchRoomCount = 0;
    Layout.bPocketRequested = true;
    Layout.bHasPocket = true;

    auto& Start = Layout.Rooms.AddDefaulted_GetRef();
    Start.SlotId = TEXT("Start");
    Start.TemplateId = TEXT("Hall");
    Start.VariantId = TEXT("Quiet");
    Start.RoleId = TEXT("Start");
    Start.GridCenter = FIntPoint(-11, 3);
    Start.ActiveOpeningIds = { TEXT("South"), TEXT("East") };
    auto& Arena = Layout.Rooms.AddDefaulted_GetRef();
    Arena.SlotId = TEXT("Arena");
    Arena.TemplateId = TEXT("Square");
    Arena.VariantId = TEXT("Heavy");
    Arena.RoleId = TEXT("RescueArena");
    Arena.ObjectiveId = TEXT("Liora");
    Arena.GridCenter = FIntPoint(1, 3);
    Arena.YawQuarterTurns = 3;
    Arena.bRiskBranch = true;
    Arena.ActiveOpeningIds = { TEXT("North") };
    Arena.WaveProfile = FSoftObjectPath(TEXT("/Game/Data/Waves.Waves"));
    Arena.ActiveRescueWaveProfile = FSoftObjectPath(TEXT("/Game/Data/RescueWaves.RescueWaves"));
    Arena.ClosedGateApproaches = 2;
    Arena.WaveSettings = { 6, 2, 5.612345678901234, 3, 2, 1.212345678901234, 1.012345678901234 };
    auto& Pocket = Layout.Rooms.AddDefaulted_GetRef();
    Pocket.SlotId = TEXT("Pocket");
    Pocket.TemplateId = TEXT("Square");
    Pocket.VariantId = TEXT("Cache");
    Pocket.RoleId = TEXT("Pocket");
    Pocket.GridCenter = FIntPoint(-11, -9);
    Pocket.ActiveOpeningIds = { TEXT("North") };

    Layout.Connections = {
        { TEXT("Start.Pocket"), { TEXT("Start"), TEXT("South") }, { TEXT("Pocket"), TEXT("North") }, EGirlSaviorRoomInsert::Arch },
        { TEXT("Start.Arena"), { TEXT("Start"), TEXT("East") }, { TEXT("Arena"), TEXT("North") }, EGirlSaviorRoomInsert::Gate },
    };
    Layout.WallCaps = { { TEXT("Start"), TEXT("West") }, { TEXT("Arena"), TEXT("East") } };
    return Record;
}
}

bool FGirlSaviorExpeditionLayoutRecordRoundTripTest::RunTest(const FString& Parameters)
{
    auto Record = MakeLayoutRecord();
    FString Json;
    FString Error;
    if (!TestTrue(TEXT("Encode a generated record"), TrySerializeLayoutRecord(Record, Json, Error)))
    {
        AddError(Error);
        return false;
    }

    FGirlSaviorExpeditionLayoutRecord Decoded;
    if (!TestTrue(TEXT("Decode without any loaded catalog or current campaign"), TryDeserializeLayoutRecord(Json, Decoded, Error)))
    {
        AddError(Error);
        return false;
    }
    TestTrue(TEXT("Run, map and catalog survive exactly"),
        Decoded.RunId == Record.RunId && Decoded.Destination == Record.Destination && Decoded.Catalog == Record.Catalog);
    TestTrue(TEXT("Entry identities survive exactly"),
        Decoded.EntryOpening == Record.EntryOpening && Decoded.EntryRoomId == Record.EntryRoomId
        && Decoded.EntryConnectionId == Record.EntryConnectionId && Decoded.EntryMarkerId == Record.EntryMarkerId);
    TestTrue(TEXT("Stable source IDs survive and use a canonical order"), Decoded.Sources.Num() == 3
        && Decoded.Sources[0] == Record.Sources[1] && Decoded.Sources[1] == Record.Sources[0]
        && Decoded.Sources[2] == Record.Sources[2]);
    TestTrue(TEXT("Requested length and resolved geometry survive separately"),
        Decoded.RequestedPathLength == 3 && Decoded.Layout.PathLength == 2 && Decoded.Layout.SecondBranchRoomCount == 0
        && Decoded.Layout.GridStepCm == 150.25 && Decoded.Layout.ShapeId == TEXT("FixtureLayout"));
    TestTrue(TEXT("Mission and versioned layout identity survive"),
        Decoded.Layout.Request.MissionId == TEXT("Rescue.Liora") && Decoded.Layout.Request.ObjectiveId == TEXT("Liora")
        && Decoded.Layout.AlgorithmRevision == 1 && Decoded.Layout.CatalogRevision == 7);
    TestEqual(TEXT("Signed seed survives exactly"), Decoded.Layout.Request.Seed, MIN_int32);
    const auto& Budget = Decoded.Layout.Request.Budget;
    const auto& Progress = Budget.Progress;
    TestTrue(TEXT("Raw progress survives exactly"), Progress.HeroLevel == 7 && Progress.UnlockedWeaponCount == 2
        && Progress.RescuedHeroineCount == 1 && Progress.WeaponRankSum == 8
        && Progress.SupportRankSum == 3 && Progress.PassiveRankSum == 4);
    TestTrue(TEXT("Budget values retain full double precision"),
        Budget.Profile == EGirlSaviorExpeditionSelectionProfile::Rescue && Budget.BasePathLength == 11
        && Budget.MissionMultiplier == 2.0 && Budget.DifficultyBudget == 2.086419752308642
        && Budget.ProgressFraction == 0.12345678901234568 && Budget.NormalizedDifficulty == 0.6390704425344953);
    TestTrue(TEXT("Eligibility sets retain both kinds of ID"), Decoded.Layout.Request.Eligibility.UnlockIds.Num() == 2
        && Decoded.Layout.Request.Eligibility.KnownThreatIds.Num() == 2
        && Decoded.Layout.Request.Eligibility.UnlockIds.Contains(TEXT("Unlock.Z"))
        && Decoded.Layout.Request.Eligibility.KnownThreatIds.Contains(TEXT("Charger")));
    TestTrue(TEXT("Room wave paths and settings survive exactly"), Decoded.Layout.Rooms.Num() == 3
        && Decoded.Layout.Rooms[0] == Record.Layout.Rooms[1]);
    TestTrue(TEXT("Connection ID, endpoint direction and insert survive exactly"), Decoded.Layout.Connections.Num() == 2
        && Decoded.Layout.Connections[0] == Record.Layout.Connections[1]);
    TestTrue(TEXT("Wall cap survives exactly"), Decoded.Layout.WallCaps.Num() == 2
        && Decoded.Layout.WallCaps[0] == Record.Layout.WallCaps[1]);
    TestTrue(TEXT("Both pocket decisions survive"), Decoded.Layout.bPocketRequested && Decoded.Layout.bHasPocket);

    FString CanonicalJson;
    TestTrue(TEXT("Re-encode the loaded record"), TrySerializeLayoutRecord(Decoded, CanonicalJson, Error));
    TestEqual(TEXT("The complete canonical record round-trips"), CanonicalJson, Json);

    Algo::Reverse(Record.Layout.Rooms[0].ActiveOpeningIds);
    Algo::Reverse(Record.Layout.Rooms);
    Algo::Reverse(Record.Layout.Connections);
    Algo::Reverse(Record.Layout.WallCaps);
    Record.Layout.Request.Eligibility.UnlockIds = { TEXT("Unlock.A"), TEXT("Unlock.Z") };
    TestTrue(TEXT("Encode with unordered inputs shuffled"), TrySerializeLayoutRecord(Record, CanonicalJson, Error));
    TestEqual(TEXT("Input order cannot change canonical JSON"), CanonicalJson, Json);

    Record.bAuthoredFallback = true;
    Record.FallbackReason = TEXT("No verified generated placement remained.");
    Record.Destination = FSoftObjectPath(TEXT("/Game/Maps/FixedRescue.FixedRescue"));
    Record.Layout.ShapeId = TEXT("FixedRescue");
    TestTrue(TEXT("Encode the authored fallback"), TrySerializeLayoutRecord(Record, CanonicalJson, Error));
    TestTrue(TEXT("Decode the authored fallback"), TryDeserializeLayoutRecord(CanonicalJson, Decoded, Error));
    TestTrue(TEXT("Authored source and original failure are preserved"),
        Decoded.bAuthoredFallback && Decoded.FallbackReason == Record.FallbackReason && Decoded.Layout.Request.Seed == MIN_int32
        && Decoded.Destination == Record.Destination && Decoded.Layout.ShapeId == TEXT("FixedRescue"));
    return true;
}

bool FGirlSaviorExpeditionLayoutRecordMalformedTest::RunTest(const FString& Parameters)
{
    const auto Record = MakeLayoutRecord();
    FString Json;
    FString Error;
    if (!TestTrue(TEXT("Encode the valid baseline"), TrySerializeLayoutRecord(Record, Json, Error)))
    {
        AddError(Error);
        return false;
    }

    const auto Reject = [this, &Json, &Error](const TCHAR* Label, const TCHAR* Before, const TCHAR* After)
    {
        const FString Malformed = Json.Replace(Before, After, ESearchCase::CaseSensitive);
        if (TestTrue(TEXT("The fixture mutation changes JSON"), Malformed != Json))
        {
            FGirlSaviorExpeditionLayoutRecord Decoded;
            Decoded.RunId = FGuid(4, 3, 2, 1);
            TestFalse(Label, TryDeserializeLayoutRecord(Malformed, Decoded, Error));
            TestTrue(TEXT("Failure reports a diagnostic and leaves output untouched"),
                !Error.IsEmpty() && Decoded.RunId == FGuid(4, 3, 2, 1));
        }
    };
    Reject(TEXT("Reject a future schema"), TEXT("\"schemaVersion\":1"), TEXT("\"schemaVersion\":2"));
    Reject(TEXT("Reject a missing field"), TEXT("\"schemaVersion\""), TEXT("\"unrecognizedVersionKey\""));
    Reject(TEXT("Reject a numeric string"), TEXT("\"seed\":-2147483648"), TEXT("\"seed\":\"-2147483648\""));
    Reject(TEXT("Reject an embedded null in a package path"), TEXT("/Game/Maps/Rescue.Rescue"),
        TEXT("/Game/Maps/Res\\u0000cue.Rescue"));
    Reject(TEXT("Reject an embedded null in a stable ID"), TEXT("\"entryRoomId\":\"Start\""),
        TEXT("\"entryRoomId\":\"Sta\\u0000rt\""));
    Reject(TEXT("Reject a fractional integer"), TEXT("\"seed\":-2147483648"), TEXT("\"seed\":-0.25"));
    Reject(TEXT("Reject a number outside int32"), TEXT("\"seed\":-2147483648"), TEXT("\"seed\":2147483648"));
    Reject(TEXT("Reject an unrecognized profile"), TEXT("\"profile\":4"), TEXT("\"profile\":5"));
    Reject(TEXT("Reject an invalid cardinal rotation"), TEXT("\"yawQuarterTurns\":3"), TEXT("\"yawQuarterTurns\":4"));
    Reject(TEXT("Reject a wrong container type"), TEXT("\"knownThreatIds\":[\"Charger\",\"Shooter\"]"), TEXT("\"knownThreatIds\":{}"));
    Reject(TEXT("Reject an endpoint missing from its room"), TEXT("\"openingId\":\"South\""), TEXT("\"openingId\":\"Unknown\""));
    return true;
}

#endif
