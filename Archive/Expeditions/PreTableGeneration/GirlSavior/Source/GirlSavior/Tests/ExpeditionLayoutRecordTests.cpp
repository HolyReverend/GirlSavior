#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/Reverse.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Misc/AutomationTest.h"

#if !UE_BUILD_SHIPPING
#include "HAL/FileManager.h"
#include "HAL/PlatformFile.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#endif

using namespace GirlSavior::ExpeditionAssembly;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLayoutRecordRoundTripTest,
    "GirlSavior.ExpeditionRoomSelection.Record.RoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLayoutRecordMalformedTest,
    "GirlSavior.ExpeditionRoomSelection.Record.Malformed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionPuzzleLayoutRecordTest,
    "GirlSavior.ExpeditionRoomSelection.Record.Puzzles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLegacyLayoutRecordTest,
    "GirlSavior.ExpeditionRoomSelection.Record.LegacySchema",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionFiniteLayoutRecordTest,
    "GirlSavior.ExpeditionRoomSelection.Record.FiniteEncounter",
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
        { TEXT("Start.Arena"), { TEXT("Start"), TEXT("East") }, { TEXT("Arena"), TEXT("North") },
            EGirlSaviorRoomInsert::Gate, EGirlSaviorExpeditionGatePurpose::Objective },
    };
    Layout.WallCaps = { { TEXT("Start"), TEXT("West") }, { TEXT("Arena"), TEXT("East") } };
    return Record;
}

FGirlSaviorExpeditionLayoutRecord MakePuzzleLayoutRecord(EGirlSaviorExpeditionPuzzleRole Role)
{
    auto Record = MakeLayoutRecord();
    const bool bBlocking = Role == EGirlSaviorExpeditionPuzzleRole::Blocking;
    auto& Layout = Record.Layout;
    Layout.AlgorithmRevision = 2;
    auto& Puzzle = Layout.Puzzle.Emplace();
    Puzzle.RoomId = bBlocking ? TEXT("Start") : TEXT("Pocket");
    Puzzle.PuzzleId = TEXT("Expedition.Puzzle");
    Puzzle.FamilyId = bBlocking ? TEXT("CapriciousDoor") : TEXT("MusicalPlates");
    Puzzle.VariantId = TEXT("Puzzle.Variant");
    Puzzle.Role = Role;
    Puzzle.Tier = bBlocking ? 1 : 3;
    Puzzle.Definition = FSoftObjectPath(TEXT("/Game/Data/Puzzle.Puzzle"));
    Puzzle.CacheId = TEXT("Cache.Puzzle");
    Puzzle.Awards = {{TEXT("EchoThread"), bBlocking ? 3 : 6}};
    if (bBlocking)
    {
        Puzzle.InputOrder = {TEXT("Puzzle.Primary"), TEXT("Puzzle.Secondary")};
        auto& Link = Layout.Connections[0];
        Link.InsertKind = EGirlSaviorRoomInsert::Gate;
        Link.GatePurpose = EGirlSaviorExpeditionGatePurpose::Puzzle;
        Puzzle.GateConnectionId = Link.ConnectionId;
        Layout.Rooms[0].VariantId = Puzzle.VariantId;
    }
    else
    {
        Puzzle.InputOrder = {TEXT("Square"), TEXT("Star"), TEXT("Triangle"), TEXT("Square"), TEXT("Star"), TEXT("Circle")};
        Puzzle.Awards.Add({TEXT("ResonancePrism"), 2});
        Layout.Rooms[2].VariantId = Puzzle.VariantId;
    }
    Record.Sources.Add({Puzzle.RoomId, TEXT("Puzzle"), Puzzle.PuzzleId});
    Record.Sources.Add({Puzzle.RoomId, TEXT("Cache"), Puzzle.CacheId});
    Record.Sources.Add({Puzzle.RoomId, TEXT("PuzzleAction"), TEXT("Puzzle.Primary")});
    Record.Sources.Add({Puzzle.RoomId, TEXT("PuzzleAction"), TEXT("Puzzle.Secondary")});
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
    Reject(TEXT("Reject a future schema"), TEXT("\"schemaVersion\":2"), TEXT("\"schemaVersion\":5"));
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

    FGirlSaviorExpeditionLayoutRecord Decoded;
    const FString NestingFixture = TEXT("{\"extra\":") + FString::ChrN(17, TEXT('[')) + TEXT("null")
        + FString::ChrN(17, TEXT(']')) + TEXT(",") + Json.Mid(1);
    TestFalse(TEXT("Reject excessive nesting even in unrecognized fields"), TryDeserializeLayoutRecord(NestingFixture, Decoded, Error));
    TestTrue(TEXT("Nesting is rejected before DOM parsing"), Error.Contains(TEXT("nesting limit")));

    FString TooManyRooms = TEXT("\"rooms\":[{}");
    for (int32 Index = 1; Index < 33; ++Index)
    {
        TooManyRooms += TEXT(",{}");
    }
    const FString OversizeRooms = Json.Replace(TEXT("\"rooms\":["), *(TooManyRooms + TEXT(",")));
    TestFalse(TEXT("Reject excess layout rooms before decoding rows"), TryDeserializeLayoutRecord(OversizeRooms, Decoded, Error));
    TestTrue(TEXT("Room rejection identifies the bounded field"), Error == TEXT("layout.rooms: too many rows"));

    auto FallbackRecord = Record;
    FallbackRecord.bAuthoredFallback = true;
    FallbackRecord.FallbackReason = TEXT("Escaped \"quote\" and \\ ") + FString::ChrN(17, TEXT('['));
    TestTrue(TEXT("Encode a quoted string containing nested delimiters"), TrySerializeLayoutRecord(FallbackRecord, Json, Error));
    TestTrue(TEXT("Quoted delimiters do not contribute to nesting"), TryDeserializeLayoutRecord(Json, Decoded, Error));
    TestEqual(TEXT("Escaped fallback diagnostic survives"), Decoded.FallbackReason, FallbackRecord.FallbackReason);
    return true;
}

bool FGirlSaviorExpeditionPuzzleLayoutRecordTest::RunTest(const FString& Parameters)
{
    FString Json;
    FString Error;
    FGirlSaviorExpeditionLayoutRecord Decoded;
    for (const auto Role : {EGirlSaviorExpeditionPuzzleRole::Side, EGirlSaviorExpeditionPuzzleRole::Blocking})
    {
        const auto Record = MakePuzzleLayoutRecord(Role);
        if (!TestTrue(TEXT("Encode a realized puzzle"), TrySerializeLayoutRecord(Record, Json, Error)))
        {
            AddError(Error);
            return false;
        }
        TestTrue(TEXT("Writer uses schema 2"), Json.Contains(TEXT("\"schemaVersion\":2")));
        if (!TestTrue(TEXT("Read a realized puzzle"), TryDeserializeLayoutRecord(Json, Decoded, Error)))
        {
            AddError(Error);
            return false;
        }
        TestTrue(TEXT("Exact assignment and awards survive"), Decoded.Layout.Puzzle == Record.Layout.Puzzle);
        TestTrue(TEXT("Gate purposes and endpoints survive"),
            Decoded.Layout.Connections.Contains(Record.Layout.Connections[0])
            && Decoded.Layout.Connections.Contains(Record.Layout.Connections[1]));
    }

    const auto Reject = [this, &Json, &Error, &Decoded](const TCHAR* Label, const TCHAR* Before, const TCHAR* After)
    {
        const FString Malformed = Json.Replace(Before, After, ESearchCase::CaseSensitive);
        if (TestTrue(TEXT("The fixture mutation changes JSON"), Malformed != Json))
        {
            TestFalse(Label, TryDeserializeLayoutRecord(Malformed, Decoded, Error));
            TestTrue(TEXT("Invalid puzzle payload reports a cause"), !Error.IsEmpty());
        }
    };
    Reject(TEXT("Reject a missing puzzle field in schema 2"), TEXT("\"puzzle\":"), TEXT("\"unknownPuzzle\":"));
    Reject(TEXT("Reject a schema-1 downgrade carrying a puzzle"), TEXT("\"schemaVersion\":2"), TEXT("\"schemaVersion\":1"));
    Reject(TEXT("Reject a gate whose purpose is changed to Objective"), TEXT("\"gatePurpose\":2"), TEXT("\"gatePurpose\":1"));
    Reject(TEXT("Reject a connection without explicit schema-2 purpose"), TEXT("\"gatePurpose\":2"), TEXT("\"bogusPurpose\":2"));
    Reject(TEXT("Reject a puzzle bound to the objective gate"), TEXT("\"gateConnectionId\":\"Start.Pocket\""),
        TEXT("\"gateConnectionId\":\"Start.Arena\""));
    Reject(TEXT("Reject a blocking tier other than I"), TEXT("\"tier\":1"), TEXT("\"tier\":3"));
    Reject(TEXT("Reject a gate input unbound to its source"), TEXT("\"inputOrder\":[\"Puzzle.Primary\",\"Puzzle.Secondary\"]"),
        TEXT("\"inputOrder\":[\"Puzzle.Primary\",\"Puzzle.Other\"]"));
    Reject(TEXT("Reject an invalid award"), TEXT("\"count\":3"), TEXT("\"count\":0"));
    Reject(TEXT("Reject an altered cache source binding"), TEXT("\"sourceId\":\"Cache.Puzzle\""),
        TEXT("\"sourceId\":\"Cache.Other\""));
    Reject(TEXT("Reject a missing action source"), TEXT("\"kind\":\"PuzzleAction\""), TEXT("\"kind\":\"Other\""));

    if (TestTrue(TEXT("Encode the side sequence again"),
        TrySerializeLayoutRecord(MakePuzzleLayoutRecord(EGirlSaviorExpeditionPuzzleRole::Side), Json, Error)))
    {
        Reject(TEXT("Reject an unknown plate symbol"), TEXT("\"Circle\""), TEXT("\"Hexagon\""));
        Reject(TEXT("Reject consecutive duplicate symbols"), TEXT("\"Square\",\"Star\""), TEXT("\"Square\",\"Square\""));
        Reject(TEXT("Reject a short side sequence"), TEXT(",\"Circle\"]"), TEXT("]"));
    }

    auto DuplicateAwards = MakePuzzleLayoutRecord(EGirlSaviorExpeditionPuzzleRole::Side);
    const FGirlSaviorMaterialAward RepeatedAward = DuplicateAwards.Layout.Puzzle->Awards[0];
    DuplicateAwards.Layout.Puzzle->Awards.Add(RepeatedAward);
    TestFalse(TEXT("Reject duplicate award material IDs on write"), TrySerializeLayoutRecord(DuplicateAwards, Json, Error));
    auto OrphanPuzzleGate = MakePuzzleLayoutRecord(EGirlSaviorExpeditionPuzzleRole::Blocking);
    OrphanPuzzleGate.Layout.Puzzle.Reset();
    TestFalse(TEXT("Reject a puzzle gate with no assignment"), TrySerializeLayoutRecord(OrphanPuzzleGate, Json, Error));
    return true;
}

bool FGirlSaviorExpeditionLegacyLayoutRecordTest::RunTest(const FString& Parameters)
{
    auto Record = MakeLayoutRecord();
    FString Json;
    FString Error;
    for (const bool bAuthoredFallback : {false, true})
    {
        Record.bAuthoredFallback = bAuthoredFallback;
        Record.FallbackReason = bAuthoredFallback ? TEXT("Legacy fallback") : TEXT("");
        if (!TestTrue(TEXT("Encode baseline fixture for schema adaptation"), TrySerializeLayoutRecord(Record, Json, Error)))
        {
            AddError(Error);
            return false;
        }
        const FString Legacy = Json.Replace(TEXT("\"schemaVersion\":2"), TEXT("\"schemaVersion\":1"))
            .Replace(TEXT(",\"gatePurpose\":0"), TEXT(""))
            .Replace(TEXT(",\"gatePurpose\":1"), TEXT(""))
            .Replace(TEXT(",\"puzzle\":null"), TEXT(""));
        FGirlSaviorExpeditionLayoutRecord Decoded;
        if (!TestTrue(TEXT("Read schema-1 objective gate and route"), TryDeserializeLayoutRecord(Legacy, Decoded, Error)))
        {
            AddError(Error);
            return false;
        }
        TestEqual(TEXT("Decoded wire schema remains identifiable"), Decoded.SchemaVersion, 1);
        TestFalse(TEXT("Legacy record has no puzzle"), Decoded.Layout.Puzzle.IsSet());
        TestTrue(TEXT("Legacy goal gate acquires the Objective purpose"), Decoded.Layout.Connections.Contains(Record.Layout.Connections[1]));
        FString Canonical;
        TestTrue(TEXT("A decoded legacy payload can be re-encoded"), TrySerializeLayoutRecord(Decoded, Canonical, Error));
        TestEqual(TEXT("Migration preserves the canonical payload"), Canonical, Json);

#if !UE_BUILD_SHIPPING
        const FString Path = FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(), TEXT("LegacyLayout"), TEXT(".json"));
        ON_SCOPE_EXIT { IFileManager::Get().Delete(*Path); };
        if (!TestTrue(TEXT("Write a schema-1 diagnostic fixture"), FFileHelper::SaveStringToFile(Legacy, *Path,
            FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)))
        {
            return false;
        }
        FGirlSaviorExpeditionLayoutRecord Imported;
        TestTrue(TEXT("Import a schema-1 file with the Development diagnostics reader"),
            TryImportDevelopmentLayoutRecord(Path, Imported, Error));
        TestTrue(TEXT("File import preserves historical schema and identity"),
            Imported.SchemaVersion == 1 && Imported.RunId == Record.RunId);
        if (!bAuthoredFallback)
        {
            TUniquePtr<IFileHandle> File(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*Path, true));
            const uint8 TrailingByte = ' ';
            if (!TestTrue(TEXT("Create an oversized file"), File && File->Seek(32 * 1024 * 1024) && File->Write(&TrailingByte, 1)))
            {
                return false;
            }
            File.Reset();
            TestFalse(TEXT("Reject an oversized file before decoding"), TryImportDevelopmentLayoutRecord(Path, Imported, Error));
            TestTrue(TEXT("Size rejection preserves the previous result"), Error.Contains(TEXT("file size"))
                && Imported.SchemaVersion == 1 && Imported.RunId == Record.RunId);
        }
#endif
    }
    return true;
}

bool FGirlSaviorExpeditionFiniteLayoutRecordTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionSelection;
    using ERole = EGirlSaviorEnemyRole;
    auto Record = MakeLayoutRecord();
    auto& Layout = Record.Layout;
    auto& Snapshot = Layout.Request.Budget.TypeSnapshot;
    Snapshot.ProfileId = GetExpeditionTypeProfileId(EGirlSaviorExpeditionSelectionProfile::Rescue);
    Snapshot.Revision = 1;
    Snapshot.Tuning = MakeLegacyExpeditionTypeTuning(EGirlSaviorExpeditionSelectionProfile::Rescue);
    FString LegacyJson;
    FString Error;
    if (!TestTrue(TEXT("A historical layout carrying a type snapshot still uses schema 3"),
        TrySerializeLayoutRecord(Record, LegacyJson, Error) && LegacyJson.Contains(TEXT("\"schemaVersion\":3"))))
    {
        AddError(Error);
        return false;
    }

    FGirlSaviorExpeditionLayoutRecord Decoded;
    TestTrue(TEXT("Decode a schema-3 type snapshot"), TryDeserializeLayoutRecord(LegacyJson, Decoded, Error)
        && Decoded.SchemaVersion == 3 && Decoded.Layout.Request.Budget.TypeSnapshot.IsSet());

    Layout.AlgorithmRevision = FGirlSaviorResolvedExpeditionLayout::FiniteEncounterAlgorithmRevision;
    auto& EncounterRoom = Layout.Rooms[2];
    EncounterRoom.WaveProfile = FSoftObjectPath(TEXT("/Game/Data/ExactWaves.ExactWaves"));
    EncounterRoom.FiniteEncounterRoles = {ERole::Pursuer, ERole::Shooter, ERole::Pursuer,
        ERole::Charger, ERole::Pursuer, ERole::Pursuer};
    FString Json;
    if (!TestTrue(TEXT("The finite algorithm writes schema 4"),
        TrySerializeLayoutRecord(Record, Json, Error) && Json.Contains(TEXT("\"schemaVersion\":4"))))
    {
        AddError(Error);
        return false;
    }
    if (!TestTrue(TEXT("Decode schema 4"), TryDeserializeLayoutRecord(Json, Decoded, Error)))
    {
        AddError(Error);
        return false;
    }
    const auto* DecodedRoom = Decoded.Layout.Rooms.FindByPredicate([&EncounterRoom](const auto& Room)
        { return Room.SlotId == EncounterRoom.SlotId; });
    TestTrue(TEXT("The ordered roster and repeated roles are retained"),
        DecodedRoom && DecodedRoom->FiniteEncounterRoles == EncounterRoom.FiniteEncounterRoles);
    FString RoundTrip;
    TestTrue(TEXT("The canonical complete record is stable"), TrySerializeLayoutRecord(Decoded, RoundTrip, Error) && Json == RoundTrip);

    const FString UnsupportedRole = Json.Replace(TEXT("\"Shooter\""), TEXT("\"Stonebreaker\""));
    TestFalse(TEXT("Reject a boss in an ordinary room recipe"), TryDeserializeLayoutRecord(UnsupportedRole, Decoded, Error));
    const FString MissingRoster = Json.Replace(TEXT("\"finiteEncounterRoles\""), TEXT("\"unexpectedField\""));
    TestFalse(TEXT("Schema 4 requires an explicit roster on every room"), TryDeserializeLayoutRecord(MissingRoster, Decoded, Error));
    const FString WrongVersion = Json.Replace(TEXT("\"schemaVersion\":4"), TEXT("\"schemaVersion\":3"));
    TestFalse(TEXT("The finite algorithm cannot read under an older schema"), TryDeserializeLayoutRecord(WrongVersion, Decoded, Error));
    const FString SmuggledRoster = LegacyJson.Replace(TEXT("\"closedGateApproaches\""),
        TEXT("\"finiteEncounterRoles\":[\"Pursuer\",\"Pursuer\",\"Pursuer\"],\"closedGateApproaches\""));
    TestFalse(TEXT("Legacy schemas reject a finite roster field"), TryDeserializeLayoutRecord(SmuggledRoster, Decoded, Error));

    Record.bAuthoredFallback = true;
    Record.FallbackReason = TEXT("Fixture fallback");
    TestFalse(TEXT("A finite recipe cannot be an authored fallback"), TrySerializeLayoutRecord(Record, RoundTrip, Error));
    return true;
}

#endif
