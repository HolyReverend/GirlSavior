#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"

namespace
{
void RelabelGatheringBankAsV10(TArray<uint8>& Bytes)
{
    constexpr int32 SchemaOffset = sizeof(uint32);
    constexpr int32 ChecksumOffset = GirlSavior::CampaignStorage::CampaignHeaderBytes - sizeof(uint32);
    constexpr int32 PayloadOffset = GirlSavior::CampaignStorage::CampaignHeaderBytes;
    Bytes[SchemaOffset] = 10;
    const uint32 HeaderChecksum = FCrc::MemCrc32(Bytes.GetData(), ChecksumOffset);
    const uint32 Checksum = FCrc::MemCrc32(Bytes.GetData() + PayloadOffset, Bytes.Num() - PayloadOffset, HeaderChecksum);
    for (uint32 ByteIndex = 0; ByteIndex < sizeof(Checksum); ++ByteIndex)
    {
        Bytes[ChecksumOffset + ByteIndex] = static_cast<uint8>(Checksum >> (ByteIndex * 8));
    }
}

FGirlSaviorExpeditionCheckpoint MakeGatheringPersistenceCheckpoint()
{
    FGirlSaviorExpeditionCheckpoint Checkpoint;
    Checkpoint.RunId = FGuid::NewGuid();
    Checkpoint.OperationId = FGuid::NewGuid();
    Checkpoint.MissionId = TEXT("ResourceGathering.Weapon");
    Checkpoint.DestinationMap = FSoftObjectPath(TEXT("/Game/Maps/TestMaps/ResourceGathering.ResourceGathering"));
    Checkpoint.RunType = EGirlSaviorExpeditionResultRunType::ResourceGathering;
    Checkpoint.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches;
    Checkpoint.Objective.ObjectiveId = TEXT("ResourceGathering.OpenMarkedCaches");
    Checkpoint.Objective.CurrentCount = 0;
    Checkpoint.Objective.TargetCount = 2;
    Checkpoint.Experience.bHasExperience = true;
    Checkpoint.Loot.RunId = Checkpoint.RunId;
    Checkpoint.Loot.MissionId = Checkpoint.MissionId;
    Checkpoint.ResourceGatheringEarlyTargetCacheId = TEXT("ResourceGathering.Cache.Early");
    Checkpoint.ResourceGatheringSharedTargetCacheId = TEXT("ResourceGathering.Cache.Shared");
    Checkpoint.ResourceGatheringFinalCacheId = TEXT("ResourceGathering.Cache.Final");
    Checkpoint.ResourceGatheringFinalGateId = TEXT("ResourceGathering.Gate.Final");
    Checkpoint.Loot.Caches.Add(Checkpoint.ResourceGatheringEarlyTargetCacheId).ResolvedAwards = {{TEXT("Supply"), 1}};
    Checkpoint.Loot.Caches.Add(Checkpoint.ResourceGatheringSharedTargetCacheId).ResolvedAwards = {{TEXT("Core"), 1}};
    Checkpoint.Loot.Caches.Add(Checkpoint.ResourceGatheringFinalCacheId).ResolvedAwards = {{TEXT("Unique"), 1}};

    Checkpoint.Marker.RoomId = TEXT("Shared");
    Checkpoint.Marker.MarkerId = TEXT("SharedMarker");
    Checkpoint.Marker.DisplayLabelKey = TEXT("SharedLabel");
    auto& SharedRoom = Checkpoint.Route.Rooms.AddDefaulted_GetRef();
    SharedRoom.RoomId = Checkpoint.Marker.RoomId;
    SharedRoom.ActiveOpeningIds = {TEXT("ToFinal")};
    SharedRoom.bVisited = true;
    SharedRoom.bEntryCheckpointHandled = true;
    auto& FinalRoom = Checkpoint.Route.Rooms.AddDefaulted_GetRef();
    FinalRoom.RoomId = TEXT("Final");
    FinalRoom.ActiveOpeningIds = {TEXT("ToShared")};
    auto& Gate = Checkpoint.Route.Connections.AddDefaulted_GetRef();
    Gate.ConnectionId = Checkpoint.ResourceGatheringFinalGateId;
    Gate.First = {Checkpoint.Marker.RoomId, TEXT("ToFinal")};
    Gate.Second = {FinalRoom.RoomId, TEXT("ToShared")};
    Gate.InsertKind = EGirlSaviorRoomInsert::Gate;
    Gate.GatePurpose = EGirlSaviorExpeditionGatePurpose::Objective;
    return Checkpoint;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSharedPathRequestCheckpointTest,
    "GirlSavior.Expeditions.WeaponSearch.Persistence.PersonalRequest",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSharedPathRequestCheckpointTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionRequests;
    auto Point = MakeGatheringPersistenceCheckpoint();
    Point.RunType = EGirlSaviorExpeditionResultRunType::Weapon;
    Point.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::WeaponPickup;
    Point.Objective.ObjectiveId = TEXT("Shotgun");
    Point.Objective.CurrentCount = Point.Objective.TargetCount = INDEX_NONE;
    Point.ResourceGatheringEarlyTargetCacheId = Point.ResourceGatheringSharedTargetCacheId =
        Point.ResourceGatheringFinalCacheId = Point.ResourceGatheringFinalGateId = NAME_None;
    Point.Launch.RewardWeaponId = TEXT("Shotgun");
    Point.Launch.PersonalRequestId = LioraCopperRingId;
    Point.Trigger = EGirlSaviorExpeditionCheckpointTrigger::PersonalRequestItemCollected;
    Point.Marker.MarkerId = LioraCopperRingSourceId;
    Point.Loot.Bag.IndividualFinds.Add(MakeLioraCopperRingFind(Point.RunId));
    TestTrue(TEXT("A request can be collected before the weapon"), Point.IsStructurallyValid());

    Point.Objective.bCompleted = true;
    Point.Experience.EarnedExperience.ObjectiveExperience = Point.Experience.Rules.ExperiencePerObjective;
    Point.Trigger = EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted;
    const FGirlSaviorRunFind Weapon{FGuid::NewGuid(), EGirlSaviorRunFindKind::Weapon, TEXT("Shotgun"), TEXT("WeaponPickup")};
    Point.Loot.Bag.IndividualFinds.Add(Weapon);
    TestTrue(TEXT("A request and a weapon can share the bag"), Point.IsStructurallyValid());

    Point.Loot.Bag.IndividualFinds.Pop();
    TestFalse(TEXT("The request item cannot stand in for the weapon"), Point.IsStructurallyValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringRequestCheckpointTest,
    "GirlSavior.Expeditions.ResourceGathering.Persistence.PersonalRequest",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringRequestCheckpointTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionRequests;
    auto Checkpoint = MakeGatheringPersistenceCheckpoint();
    Checkpoint.Launch.PersonalRequestId = LioraCopperRingId;
    TestTrue(TEXT("A selected request starts with an empty bag"), Checkpoint.IsStructurallyValid());

    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::PersonalRequestItemCollected;
    Checkpoint.Marker.MarkerId = LioraCopperRingSourceId;
    TestFalse(TEXT("The pickup marker requires the ring in the bag"), Checkpoint.IsStructurallyValid());

    const auto Ring = MakeLioraCopperRingFind(Checkpoint.RunId);
    Checkpoint.Loot.Bag.IndividualFinds.Add(Ring);
    TestTrue(TEXT("The ring checkpoint can precede both cache claims"), Checkpoint.IsStructurallyValid());
    auto Invalid = Checkpoint;
    Invalid.Loot.Bag.IndividualFinds[0] = MakeLioraCopperRingFind(FGuid::NewGuid());
    TestFalse(TEXT("Reject a ring from another run"), Invalid.IsStructurallyValid());
    Invalid = Checkpoint;
    Invalid.Loot.Bag.IndividualFinds.Add(Ring);
    TestFalse(TEXT("Reject a duplicate ring"), Invalid.IsStructurallyValid());

    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    TestTrue(TEXT("Write revision seven"), Checkpoint.Serialize(Writer) && !Writer.IsError());
    FMemoryReader Reader(Bytes, true);
    FGirlSaviorExpeditionCheckpoint Decoded;
    TestTrue(TEXT("Revision seven restores the selected request and exact carried ring"),
        Decoded.Serialize(Reader) && !Reader.IsError() && Decoded.IsStructurallyValid()
        && Decoded.MatchesIntent(Checkpoint));

    auto Legacy = MakeGatheringPersistenceCheckpoint();
    Legacy.RecordVersion = FGirlSaviorExpeditionCheckpoint::ReconnaissanceRecordVersion;
    TArray<uint8> LegacyBytes;
    FMemoryWriter LegacyWriter(LegacyBytes, true);
    TestTrue(TEXT("Write revision six"), Legacy.Serialize(LegacyWriter) && !LegacyWriter.IsError());
    FMemoryReader LegacyReader(LegacyBytes, true);
    TestTrue(TEXT("Revision six clears the selected request"),
        Decoded.Serialize(LegacyReader) && !LegacyReader.IsError() && Decoded.IsStructurallyValid()
        && Decoded.Launch.PersonalRequestId.IsNone() && Decoded.MatchesIntent(Legacy));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringCheckpointCodecTest,
    "GirlSavior.Expeditions.ResourceGathering.Persistence.CheckpointCodec",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringCheckpointCodecTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    auto Checkpoint = MakeGatheringPersistenceCheckpoint();
    TestTrue(TEXT("Both marked caches can start closed"), Checkpoint.IsStructurallyValid());
    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
    Checkpoint.Marker.ConnectionId = Checkpoint.ResourceGatheringFinalGateId;
    Checkpoint.Marker.OpeningId = TEXT("ToFinal");
    Checkpoint.Objective.CurrentCount = 1;
    Checkpoint.Loot.Caches.FindChecked(Checkpoint.ResourceGatheringEarlyTargetCacheId).bOpened = true;
    Checkpoint.Loot.Bag.MaterialCounts.Add(TEXT("Supply"), 1);
    TestTrue(TEXT("A later room can preserve the first claim"), Checkpoint.IsStructurallyValid());
    auto Invalid = Checkpoint;
    Invalid.Route.Connections[0].bGateOpen = true;
    TestFalse(TEXT("The gate must remain closed at one of two"), Invalid.IsStructurallyValid());

    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted;
    Checkpoint.Marker.ConnectionId = NAME_None;
    Checkpoint.Marker.OpeningId = NAME_None;
    Checkpoint.Objective.CurrentCount = 2;
    Checkpoint.Objective.bCompleted = true;
    Checkpoint.Experience.EarnedExperience.ObjectiveExperience = Checkpoint.Experience.Rules.ExperiencePerObjective;
    Checkpoint.Loot.Caches.FindChecked(Checkpoint.ResourceGatheringSharedTargetCacheId).bOpened = true;
    Checkpoint.Loot.Bag.MaterialCounts.Add(TEXT("Core"), 2);
    Checkpoint.Loot.AppliedResourceGatheringObjectiveId = Checkpoint.Objective.ObjectiveId;
    Checkpoint.ResourceGatheringObjectiveAwards = {{TEXT("Core"), 1}};
    Checkpoint.Route.Connections[0].bGateOpen = true;
    TestTrue(TEXT("Both sources of the same material count in the completed bag"), Checkpoint.IsStructurallyValid());
    Invalid = Checkpoint;
    Invalid.Loot.Bag.MaterialCounts.FindChecked(TEXT("Core")) = 1;
    TestFalse(TEXT("A shared-cache award cannot also satisfy the posted bonus"), Invalid.IsStructurallyValid());
    Invalid = Checkpoint;
    Invalid.Loot.Bag.MaterialCounts.Add(TEXT("Unattributed"), 1);
    TestFalse(TEXT("A material without a source cannot be added to the bag"), Invalid.IsStructurallyValid());
    Invalid = Checkpoint;
    Invalid.Experience.EarnedExperience.ObjectiveExperience = 0;
    TestFalse(TEXT("Completed gathering includes the posted objective XP"), Invalid.IsStructurallyValid());
    Invalid = Checkpoint;
    Invalid.RecordVersion = 4;
    TestFalse(TEXT("A legacy record cannot contain gathering state"), Invalid.IsStructurallyValid());

    FBank Bank;
    Bank.CampaignId = FGuid::NewGuid();
    Bank.Generation = 1;
    Bank.State.bHasActiveExpeditionCheckpoint = true;
    Bank.State.ResumeDestination = EGirlSaviorResumeDestination::Expedition;
    Bank.State.ActiveExpeditionCheckpoint = Checkpoint;
    if (!TestTrue(TEXT("Encode a completed gathering checkpoint"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    const auto Reopened = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bank.Bytes});
    const auto* Saved = Reopened.State.GetActiveExpeditionCheckpoint();
    TestTrue(TEXT("The current campaign schema preserves the complete checkpoint intent"),
        Reopened.Status == EBankStatus::Valid && Reopened.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
        && Saved && Saved->RecordVersion == Checkpoint.RecordVersion && Saved->MatchesIntent(Checkpoint));
    RelabelGatheringBankAsV10(Bank.Bytes);
    TestTrue(TEXT("A checksummed v10 bank cannot carry a gathering checkpoint"),
        DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bank.Bytes)}).Status == EBankStatus::Damaged);

    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
    Checkpoint.Marker.ConnectionId = Checkpoint.ResourceGatheringFinalGateId;
    Checkpoint.Marker.OpeningId = TEXT("ToShared");
    Checkpoint.Marker.RoomId = TEXT("Final");
    Checkpoint.Route.Rooms[1].bVisited = true;
    Checkpoint.Route.Rooms[1].bEntryCheckpointHandled = true;
    Checkpoint.Loot.Caches.FindChecked(Checkpoint.ResourceGatheringFinalCacheId).bOpened = true;
    Checkpoint.Loot.Bag.MaterialCounts.Add(TEXT("Unique"), 1);
    TestTrue(TEXT("A later room can preserve the optional chest and its original draw"), Checkpoint.IsStructurallyValid());
    Bank.State.ActiveExpeditionCheckpoint = Checkpoint;
    ++Bank.Generation;
    if (!TestTrue(TEXT("Encode a gathering checkpoint after the optional chest"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    const auto ReopenedFinal = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bank.Bytes)});
    const auto* SavedFinal = ReopenedFinal.State.GetActiveExpeditionCheckpoint();
    TestTrue(TEXT("The later bank preserves the optional claim and resolved unique"),
        ReopenedFinal.Status == EBankStatus::Valid && SavedFinal && SavedFinal->MatchesIntent(Checkpoint));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorResourceGatheringSettlementCodecTest,
    "GirlSavior.Expeditions.ResourceGathering.Persistence.SettlementCodec",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorResourceGatheringSettlementCodecTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FBank Bank;
    Bank.CampaignId = FGuid::NewGuid();
    Bank.Generation = 1;
    auto& Receipt = Bank.State.ExpeditionReceipts.AddDefaulted_GetRef();
    Receipt.RunId = FGuid::NewGuid();
    Receipt.MissionId = TEXT("ResourceGathering.Weapon");
    Receipt.bHasFullReport = true;
    Bank.State.PendingExpeditionResultRunId = Receipt.RunId;
    auto& Request = Receipt.Report.Request;
    Request.RunId = Receipt.RunId;
    Request.MissionId = Receipt.MissionId;
    Request.MissionName = FText::FromString(TEXT("Resource gathering"));
    Request.RunType = EGirlSaviorExpeditionResultRunType::ResourceGathering;
    Request.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches;
    Request.Objective.ObjectiveId = TEXT("ResourceGathering.OpenMarkedCaches");
    Request.Objective.CurrentCount = 1;
    Request.Objective.TargetCount = 2;
    Request.Experience.bHasExperience = true;
    Receipt.Report.LevelBefore = Request.Experience.Rules.ProjectHeroLevel(0);
    Receipt.Report.LevelAfter = Receipt.Report.LevelBefore;
    auto& Row = Request.BagRows.AddDefaulted_GetRef();
    Row.MaterialId = TEXT("Supply");
    Row.OriginalCount = 1;
    Receipt.Report.RowResults.Add(CalculateExpeditionSettlementRow(Row, Request.Ending));
    Receipt.ResourceCredits.Add(Row.MaterialId, Row.OriginalCount);
    Bank.State.Warehouse = Receipt.ResourceCredits;
    TestTrue(TEXT("Early exit can report one of two"), IsValidExpeditionSettlementRequest(Request));
    auto Invalid = Request;
    Invalid.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    TestFalse(TEXT("Final exit cannot report one of two"), IsValidExpeditionSettlementRequest(Invalid));
    Invalid = Request;
    Invalid.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::CombatClear;
    TestFalse(TEXT("Gathering cannot report a combat-clear objective"), IsValidExpeditionSettlementRequest(Invalid));
    Invalid = Request;
    Invalid.RunType = EGirlSaviorExpeditionResultRunType::ResourceReplay;
    TestFalse(TEXT("Weapon replay cannot report gathering progress"), IsValidExpeditionSettlementRequest(Invalid));
    Invalid = Request;
    Invalid.Objective.bCompleted = true;
    TestFalse(TEXT("One of two cannot be completed"), IsValidExpeditionSettlementRequest(Invalid));

    if (!TestTrue(TEXT("Encode the pending gathering report"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    const auto Reopened = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bank.Bytes});
    TestTrue(TEXT("The current campaign schema retains the reported progress and credits"),
        Reopened.Status == EBankStatus::Valid && Reopened.State.PendingExpeditionResultRunId == Receipt.RunId
        && Reopened.State.Warehouse.OrderIndependentCompareEqual(Receipt.ResourceCredits)
        && Reopened.State.ExpeditionReceipts.Num() == 1
        && HashExpeditionIntent(Reopened.State.ExpeditionReceipts[0].Report.Request) == HashExpeditionIntent(Request));
    RelabelGatheringBankAsV10(Bank.Bytes);
    TestTrue(TEXT("A checksummed v10 bank cannot carry a gathering report"),
        DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bank.Bytes)}).Status == EBankStatus::Damaged);
    return true;
}

#endif
