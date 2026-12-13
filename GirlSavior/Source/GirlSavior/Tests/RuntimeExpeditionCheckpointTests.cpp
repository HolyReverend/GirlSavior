#include "Save/RuntimeExpeditionCheckpointFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
using namespace GirlSavior::CampaignStorage;
using namespace GirlSavior::ExpeditionAssembly;
using namespace GirlSavior::ExpeditionAssembly::Tests;

FBank MakeBank(const FGirlSaviorExpeditionCheckpoint& Checkpoint, const FGirlSaviorExpeditionRouteGeometry& Geometry)
{
    FBank Bank;
    Bank.CampaignId = FGuid::NewGuid();
    Bank.Generation = 1;
    Bank.State.bHasActiveExpeditionCheckpoint = true;
    Bank.State.ActiveExpeditionCheckpoint = Checkpoint;
    Bank.State.ResumeDestination = EGirlSaviorResumeDestination::Expedition;
    if (Checkpoint.Route.IsRuntimeGenerated())
    {
        Bank.State.LatestGeneratedDepartures = {{Checkpoint.MissionId, Checkpoint.Route.Runtime.RegionId,
            Checkpoint.RunId, Geometry}};
    }
    return Bank;
}

FGirlSaviorExpeditionCheckpoint MakeLegacyAuthoredCheckpoint(const FGirlSaviorExpeditionCheckpoint& Runtime)
{
    auto Checkpoint = Runtime;
    Checkpoint.RecordVersion = FGirlSaviorExpeditionCheckpoint::FiniteEncounterBatchRecordVersion;
    Checkpoint.Route = {};
    for (const auto& RuntimeRoom : Runtime.Route.Rooms)
    {
        auto& Room = Checkpoint.Route.Rooms.AddDefaulted_GetRef();
        Room.RoomId = RuntimeRoom.RoomId;
        Room.bVisited = RuntimeRoom.bVisited;
        Room.bEntryCheckpointHandled = RuntimeRoom.bEntryCheckpointHandled;
    }
    Checkpoint.Loot.Caches.Reset();
    Checkpoint.Campfires.Reset();
    return Checkpoint;
}

void MarkSpurRevisit(FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    auto& Route = Checkpoint.Route;
    auto& BlockingPuzzle = Route.Runtime.Puzzles[0];
    BlockingPuzzle.bSolved = true;
    auto* PuzzleGate = Route.Connections.FindByPredicate([&BlockingPuzzle](const auto& Link)
        { return Link.ConnectionId == BlockingPuzzle.GateConnectionId; });
    PuzzleGate->bGateOpen = true;

    auto& SidePuzzle = Route.Runtime.Puzzles[1];
    SidePuzzle.ErrorCount = 2;
    SidePuzzle.bHintUnlocked = true;
    SidePuzzle.bHintRevealed = true;
    SidePuzzle.bSolved = true;
    Checkpoint.Loot.Caches.FindChecked(SidePuzzle.CacheId).bOpened = true;

    auto& Trap = Route.Runtime.SideContent[0];
    Trap.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Active;
    Trap.MechanismStateId = TEXT("Sliding");
    Trap.PhaseRemainingSeconds = 1.75;
    auto& MiniBoss = Route.Runtime.SideContent.Last();
    MiniBoss.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Resolved;
    MiniBoss.bRewardClaimed = true;
    Checkpoint.Loot.Caches.FindChecked(MiniBoss.RewardCacheId).bOpened = true;
    auto& Campfire = Checkpoint.Campfires[0];
    Campfire.Phase = EGirlSaviorCampfirePhase::Burning;
    Campfire.BurnRemainingSeconds = 8.0;
    Campfire.FadeRemainingSeconds = 3.0;

    const FName RoomId = Route.Runtime.Spurs.Last().RoomIds.Last();
    auto* Room = Route.Rooms.FindByPredicate([RoomId](const auto& Row) { return Row.RoomId == RoomId; });
    Room->bVisited = true;
    Room->bEntryCheckpointHandled = true;
    const auto* Incoming = Route.Connections.FindByPredicate([RoomId](const auto& Link) { return Link.Second.RoomInstanceId == RoomId; });
    Checkpoint.OperationId = FGuid::NewGuid();
    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
    Checkpoint.Marker = {RoomId, TEXT("Spur.ReturnDoor"), TEXT("ReturnDoor"), Incoming->ConnectionId, Incoming->Second.OpeningId};
}

int64 FindRuntimeRoomCountOffset(FMemoryReader& Reader)
{
    int32 Version = 0;
    uint8 Format = 0;
    FGuid RunId;
    FGuid OperationId;
    Reader << Version << Format << RunId << OperationId;
    const auto SkipName = [&Reader]()
    {
        int32 Size = 0;
        Reader << Size;
        Reader.Seek(Reader.Tell() + Size);
    };
    SkipName(); // Mission
    SkipName(); // Destination package
    SkipName(); // Destination asset
    Reader.Seek(Reader.Tell() + sizeof(EGirlSaviorExpeditionResultRunType) + sizeof(EGirlSaviorExpeditionCheckpointTrigger));
    for (int32 MarkerField = 0; MarkerField < 5; ++MarkerField)
    {
        SkipName();
    }
    int32 RouteRevision = 0;
    uint64 BindingSignature = 0;
    Reader << RouteRevision << BindingSignature;
    return Reader.Tell();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeCheckpointCapacityTest, "GirlSavior.ExpeditionRuntimeGeneration.Checkpoint.Capacity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeCheckpointCapacityTest::RunTest(const FString& Parameters)
{
    for (const int32 RoomCount : {31, 32, 33, 49, 50, 51})
    {
        FRuntimeCheckpointFixture Fixture;
        FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
        const bool bAdmitted = TryMakeRuntimeCheckpointFixture(RoomCount, Fixture, Diagnostics);
        if (!TestEqual(FString::Printf(TEXT("Native admission for %d physical rooms: %s"), RoomCount, *Diagnostics.Reason),
            bAdmitted, RoomCount <= 50))
        {
            return false;
        }
        if (!bAdmitted)
        {
            TestTrue(TEXT("A 51-room plan leaves no output"), Fixture.Checkpoint.Route.Rooms.IsEmpty());
            continue;
        }
        auto Legacy = MakeLegacyAuthoredCheckpoint(Fixture.Checkpoint);
        auto LegacyBank = MakeBank(Legacy, {});
        const bool bLegacyEncoded = EncodeCampaignBank(LegacyBank);
        TestEqual(FString::Printf(TEXT("Legacy bank room limit at %d"), RoomCount), bLegacyEncoded, RoomCount <= 32);
        if (bLegacyEncoded)
        {
            const auto Decoded = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, LegacyBank.Bytes});
            const auto* Restored = Decoded.State.GetActiveExpeditionCheckpoint();
            TestTrue(TEXT("Legacy authored rows retain exact intent"), Decoded.Status == EBankStatus::Valid
                && Restored && Restored->MatchesIntent(Legacy));
        }

        auto Bank = MakeBank(Fixture.Checkpoint, Diagnostics.Geometry);
        if (!TestTrue(TEXT("Encode bounded native bank"), EncodeCampaignBank(Bank)))
        {
            return false;
        }
        const auto Loaded = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bank.Bytes});
        const auto* Checkpoint = Loaded.State.GetActiveExpeditionCheckpoint();
        TestTrue(TEXT("Native bank retains exact checkpoint intent"), Loaded.Status == EBankStatus::Valid
            && Checkpoint && Checkpoint->MatchesIntent(Fixture.Checkpoint));
        TestTrue(TEXT("Fixture fits the campaign envelope"), Bank.Bytes.Num() < 16 * 1024 * 1024);
        AddInfo(FString::Printf(TEXT("Rooms=%d BankBytes=%d Seams=%d Caps=%d"), RoomCount, Bank.Bytes.Num(),
            Fixture.Plan.Layout.Connections.Num(), Fixture.Plan.Layout.WallCaps.Num()));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeCheckpointReplayTest, "GirlSavior.ExpeditionRuntimeGeneration.Checkpoint.ExactReplay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeCheckpointReplayTest::RunTest(const FString& Parameters)
{
    FRuntimeCheckpointFixture Fixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TestTrue(TEXT("Capture the full native route"), TryMakeRuntimeCheckpointFixture(50, Fixture, Diagnostics)))
    {
        AddError(Diagnostics.Reason);
        return false;
    }
    TestEqual(TEXT("Quiet itinerary length"), Fixture.Plan.PrimaryPath.Num(), 19);
    TestEqual(TEXT("Risk itinerary length"), Fixture.Plan.AlternatePath.Num(), 23);
    TestEqual(TEXT("Physical edge count"), Fixture.Plan.Layout.Connections.Num(), 50);
    TestEqual(TEXT("Unlinked openings"), Fixture.Plan.Layout.WallCaps.Num(), 100);
    TestEqual(TEXT("Spur chains"), Fixture.Plan.Spurs.Num(), 4);

    auto& Checkpoint = Fixture.Checkpoint;
    MarkSpurRevisit(Checkpoint);
    Checkpoint.Route.Assembly.AlgorithmRevision = 77;
    auto Bank = MakeBank(Checkpoint, Diagnostics.Geometry);
    auto MissingDeparture = Bank;
    MissingDeparture.State.LatestGeneratedDepartures.Reset();
    TestFalse(TEXT("Native bank requires the matching departure row"), EncodeCampaignBank(MissingDeparture));
    if (!TestTrue(TEXT("Write independent content state from a far spur"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    const auto Loaded = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bank.Bytes});
    const auto* Restored = Loaded.State.GetActiveExpeditionCheckpoint();
    if (!TestTrue(TEXT("Checkpoint and content state survive cold bank decode"), Restored && Restored->MatchesIntent(Checkpoint)))
    {
        return false;
    }

    FGirlSaviorRuntimeExpeditionPlan Reopened;
    auto Compatible = Fixture.Content;
    auto Extra = Compatible.Modules[0];
    Extra.SourceId = TEXT("UnusedDepartureCandidate");
    Extra.Openings.Reset();
    Compatible.Modules.Add(MoveTemp(Extra));
    const auto RestoreWith = [&](const FGirlSaviorRuntimeExpeditionContent& Content)
    {
        return TryRestoreRuntimeExpeditionRoute(*Restored, Checkpoint.DestinationMap, Content, Reopened, Diagnostics);
    };
    if (!TestTrue(TEXT("Compatible catalog additions permit exact replay"), RestoreWith(Compatible)))
    {
        AddError(Diagnostics.Reason);
        return false;
    }
    TestTrue(TEXT("Concrete placements, source bindings, seams and caps match"),
        Reopened.Layout.Rooms == Fixture.Plan.Layout.Rooms
        && Reopened.RoomBindings == Fixture.Plan.RoomBindings
        && Reopened.Layout.Connections == Fixture.Plan.Layout.Connections
        && Reopened.Layout.WallCaps == Fixture.Plan.Layout.WallCaps
        && Reopened.Layout.AlgorithmRevision == 77 && Reopened.Layout.Request.Seed == 39);
    TestTrue(TEXT("Both path orders, all spur chains and milestones match"),
        Reopened.PrimaryPath == Fixture.Plan.PrimaryPath && Reopened.AlternatePath == Fixture.Plan.AlternatePath
        && Reopened.Spurs == Fixture.Plan.Spurs && Reopened.Milestones == Fixture.Plan.Milestones);

    auto ChangedModule = Fixture.Content;
    ChangedModule.Modules[0].Openings[0].EntryTransformLocal.AddToTranslation(FVector(0, 0, 1));
    TestFalse(TEXT("Incompatible selected module geometry fails exact replay"), RestoreWith(ChangedModule));
    TestTrue(TEXT("Failed module resolution clears output"), Reopened.Layout.Rooms.IsEmpty());
    auto AmbiguousModule = Fixture.Content;
    AmbiguousModule.Modules.Add(Fixture.Content.Modules[0]);
    TestFalse(TEXT("The exact selected module must have one compatible binding"), RestoreWith(AmbiguousModule));
    auto MissingPayload = Fixture.Content;
    MissingPayload.CompatiblePayloads.Pop();
    TestFalse(TEXT("A missing selected payload fails exact replay"), RestoreWith(MissingPayload));
    TestTrue(TEXT("Failed payload resolution clears output"), Reopened.Layout.Rooms.IsEmpty());
    TestTrue(TEXT("A retry resolves the same unchanged bank"), RestoreWith(Fixture.Content));
    auto Uncapturable = Fixture.Checkpoint;
    TestFalse(TEXT("The writer rejects a payload the same caller cannot reopen"),
        TryCaptureRuntimeExpeditionRoute(Fixture.Plan, MissingPayload, Fixture.EntryMarker, Uncapturable, Diagnostics));
    TestTrue(TEXT("Failed capture preserves the input checkpoint"), Uncapturable.MatchesIntent(Fixture.Checkpoint));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeCheckpointSourceBudgetTest,
    "GirlSavior.ExpeditionRuntimeGeneration.Checkpoint.SourceBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeCheckpointSourceBudgetTest::RunTest(const FString& Parameters)
{
    FRuntimeCheckpointFixture Fixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TestTrue(TEXT("Capture the source budget fixture"), TryMakeRuntimeCheckpointFixture(50, Fixture, Diagnostics)))
    {
        AddError(Diagnostics.Reason);
        return false;
    }
    auto& Route = Fixture.Checkpoint.Route;
    TMap<FName, int32> Counts;
    for (const auto& Source : Route.Sources)
    {
        ++Counts.FindOrAdd(Source.RoomId);
    }
    for (const auto& Room : Route.Rooms)
    {
        for (int32 Index = Counts.FindRef(Room.RoomId); Index < FGirlSaviorRuntimeCheckpointRoute::MaxSourcesPerRoom; ++Index)
        {
            const FString Prefix = FString::Printf(TEXT("%s.Source%d."), *Room.RoomId.ToString(), Index);
            const FName SourceId(*(Prefix + FString::ChrN(NAME_SIZE - 1 - Prefix.Len(), TEXT('x'))));
            Route.Sources.Add({Room.RoomId, TEXT("TestEncounterMember"), SourceId});
            Route.ConsumedSources.Add(Route.Sources.Last());
        }
    }
    auto Bank = MakeBank(Fixture.Checkpoint, Diagnostics.Geometry);
    const double EncodeStart = FPlatformTime::Seconds();
    if (!TestTrue(TEXT("Every room fits its persistent source quota at maximum name width"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    const double DecodeStart = FPlatformTime::Seconds();
    const auto Loaded = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bank.Bytes});
    const double DecodeEnd = FPlatformTime::Seconds();
    const auto* Restored = Loaded.State.GetActiveExpeditionCheckpoint();
    TestTrue(TEXT("All source IDs and consumed-source records are exact on readback"), Restored && Restored->MatchesIntent(Fixture.Checkpoint));
    TestEqual(TEXT("Fifty full source quotas fit in the runtime bank"), Route.Sources.Num(), 500);
    auto& Invalid = Bank.State.ActiveExpeditionCheckpoint.Route;
    Invalid.Sources.Add({Route.Rooms[0].RoomId, TEXT("TestEncounterMember"), TEXT("OneSourceOverQuota")});
    const TArray<uint8> VerifiedBytes = Bank.Bytes;
    TestFalse(TEXT("An eleventh source in a room rejects the new bank"), EncodeCampaignBank(Bank));
    TestTrue(TEXT("Rejection preserves the already encoded bytes"), Bank.Bytes == VerifiedBytes);
    AddInfo(FString::Printf(TEXT("50-room saturated source budget: %d bytes, encode %.2f ms, decode %.2f ms"),
        VerifiedBytes.Num(), (DecodeStart - EncodeStart) * 1000.0, (DecodeEnd - DecodeStart) * 1000.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeCheckpointCorruptionTest, "GirlSavior.ExpeditionRuntimeGeneration.Checkpoint.Malformed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeCheckpointCorruptionTest::RunTest(const FString& Parameters)
{
    FRuntimeCheckpointFixture Fixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TestTrue(TEXT("Capture a valid 50-room checkpoint"), TryMakeRuntimeCheckpointFixture(50, Fixture, Diagnostics)))
    {
        return false;
    }
    auto& Checkpoint = Fixture.Checkpoint;
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    if (!TestTrue(TEXT("Write the checkpoint wire bytes"), Checkpoint.Serialize(Writer) && !Writer.IsError()))
    {
        return false;
    }
    auto InvalidTag = Bytes;
    InvalidTag[sizeof(int32)] = MAX_uint8;
    FGirlSaviorExpeditionCheckpoint Decoded;
    FMemoryReader TagReader(InvalidTag, true);
    TestTrue(TEXT("An unknown discriminator rejects before run fields"),
        Decoded.Serialize(TagReader) && TagReader.IsError() && TagReader.Tell() == sizeof(int32) + sizeof(uint8));

    auto OversizeRoomCount = Bytes;
    FMemoryReader PrefixReader(Bytes, true);
    const int64 CountOffset = FindRuntimeRoomCountOffset(PrefixReader);
    int32 Count = 0;
    PrefixReader << Count;
    if (!TestEqual(TEXT("Found the encoded room array count"), Count, 50))
    {
        return false;
    }
    FMemoryWriter CountWriter(OversizeRoomCount, true);
    CountWriter.Seek(CountOffset);
    ++Count;
    CountWriter << Count;
    FMemoryReader CountReader(OversizeRoomCount, true);
    TestTrue(TEXT("A 51-room count rejects before reading room rows"), Decoded.Serialize(CountReader)
        && CountReader.IsError() && CountReader.Tell() == CountOffset + sizeof(int32));

    auto Truncated = Bytes;
    Truncated.Pop();
    FMemoryReader TruncatedReader(Truncated, true);
    TestTrue(TEXT("A truncated nested content record rejects"), Decoded.Serialize(TruncatedReader) && TruncatedReader.IsError());
    auto Oversize = Checkpoint;
    Oversize.Route.Rooms.AddDefaulted();
    TArray<uint8> RejectedBytes;
    FMemoryWriter RejectedWriter(RejectedBytes, true);
    TestTrue(TEXT("Encoder rejects a 51st physical room"), Oversize.Serialize(RejectedWriter) && RejectedWriter.IsError());
    return true;
}
#endif
