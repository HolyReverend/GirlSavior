#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampConstruction.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"
#include "Serialization/MemoryReader.h"
#include "Sound/SoundWave.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportTypes.h"
#include "Save/RuntimeExpeditionCheckpointFixture.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionTableGenerator.h"
#include "UObject/StrongObjectPtr.h"
#include "Weapons/GirlSaviorPistol.h"
#include "Save/GirlSaviorWeaponSaveGame.h"

namespace
{
const FName CampaignTestPistol(TEXT("Pistol"));
const FName CampaignTestShotgun(TEXT("Shotgun"));
const FName CampaignTestRifle(TEXT("AssaultRifle"));

enum class ECampaignTestWriteFault : uint8
{
    None,
    KeepPriorBytes,
    WritePartialRecord,
    LoseReadback,
    LoseReadbackWithoutWrite
};

struct FCampaignTestBanks
{
    TMap<FString, TArray<uint8>> BytesBySlot;
    TSet<FString> UnavailableSlots;
    ECampaignTestWriteFault HistoryWriteFault = ECampaignTestWriteFault::None;
    ECampaignTestWriteFault WriteFault = ECampaignTestWriteFault::None;
    int32 WriteAttempts = 0;
    int32 PageReads = 0;
    int32 HeadWrites = 0;
    FString RefuseWriteSlot;
    FString RefuseDeleteSlot;
};

class FCampaignTestStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    explicit FCampaignTestStorage(TSharedRef<FCampaignTestBanks> InBanks) : Banks(MoveTemp(InBanks)) {}

    virtual FGirlSaviorSlotRead Read(const FString& SlotName) override
    {
        if (SlotName.Contains(TEXT("_H_"))) { ++Banks->PageReads; }
        if (Banks->UnavailableSlots.Contains(SlotName))
        {
            return {EGirlSaviorSlotReadStatus::Unavailable, {}};
        }
        if (const TArray<uint8>* Bytes = Banks->BytesBySlot.Find(SlotName))
        {
            return {EGirlSaviorSlotReadStatus::Present, *Bytes};
        }
        return {EGirlSaviorSlotReadStatus::Missing, {}};
    }

    virtual bool Write(const FString& SlotName, const TArray<uint8>& Bytes) override
    {
        ++Banks->WriteAttempts;
        if (!SlotName.Contains(TEXT("_H_"))) { ++Banks->HeadWrites; }
        if (SlotName == Banks->RefuseWriteSlot) { return false; }
        switch (SlotName.Contains(TEXT("_H_")) ? Banks->HistoryWriteFault : Banks->WriteFault)
        {
        case ECampaignTestWriteFault::KeepPriorBytes:
            return false;
        case ECampaignTestWriteFault::WritePartialRecord:
            Banks->BytesBySlot.Add(SlotName, TArray<uint8>{Bytes[0]});
            return false;
        case ECampaignTestWriteFault::LoseReadbackWithoutWrite:
            Banks->UnavailableSlots.Add(SlotName);
            return false;
        case ECampaignTestWriteFault::LoseReadback:
            Banks->UnavailableSlots.Add(SlotName);
            break;
        default:
            break;
        }
        Banks->BytesBySlot.Add(SlotName, Bytes);
        return true;
    }

    bool DeleteForReset(const FString& Key) override
    {
        if (Key == Banks->RefuseDeleteSlot) { return false; }
        Banks->BytesBySlot.Remove(Key);
        return true;
    }

    bool DeleteHistoryForReset(const FString& Prefix) override
    {
        for (auto It = Banks->BytesBySlot.CreateIterator(); It; ++It)
        {
            if (It.Key().StartsWith(Prefix + TEXT("_H_"))) { It.RemoveCurrent(); }
        }
        return true;
    }

private:
    TSharedRef<FCampaignTestBanks> Banks;
};

struct FCampaignSaveFixture
{
    const FGuid Namespace = FGuid::NewGuid();
    const TSharedRef<FCampaignTestBanks> Banks = MakeShared<FCampaignTestBanks>();
    UDataTable* const Table = NewObject<UDataTable>();

    FCampaignSaveFixture()
    {
        FGirlSaviorWeaponRow Row;
        Row.DisplayName = FText::FromString(TEXT("Weapon"));
        Row.Description = FText::FromString(TEXT("Test row"));
        Row.DamageCause = FText::FromString(TEXT("Shot"));
        Row.Icon = NewObject<UTexture2D>();
        Row.FirearmClass = UGirlSaviorPistol::StaticClass();
        Row.ProjectileClass = AGirlSaviorTestProjectile::StaticClass();
        Row.Presentation.HeldMesh = NewObject<UStaticMesh>();
        Row.Presentation.ShotSound = NewObject<USoundWave>();
        Row.DamagePerProjectile = 10.f;
        Row.ShotsPerSecond = 4.f;
        Row.ProjectileRadius = 6.f;
        Row.ProjectileSpeed = 2000.f;
        Row.FullDamageDistance = Row.MaxDistance = 1400.f;
        Table->RowStruct = FGirlSaviorWeaponRow::StaticStruct();
        Table->AddRow(CampaignTestPistol, Row);
        Table->AddRow(CampaignTestShotgun, Row);
        Table->AddRow(CampaignTestRifle, Row);
    }

    UGirlSaviorCampaignSaveSubsystem* NewCampaign() const
    {
        auto* Campaign = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
        Campaign->SetStorageForTests(MakeUnique<FCampaignTestStorage>(Banks), Namespace);
        return Campaign;
    }

    FString SlotName(bool bLegacy, TCHAR Bank) const
    {
        return FString::Printf(TEXT("%s%s_%c"), bLegacy ? TEXT("WeaponProfileTest_") : TEXT("CampaignTest_"),
            *Namespace.ToString(EGuidFormats::Digits), Bank);
    }

    bool SeedLegacy(TCHAR Bank, int64 Generation, const TArray<FName>& OwnedWeapons,
        const FGirlSaviorWeaponLoadout& Loadout) const
    {
        auto* Legacy = NewObject<UGirlSaviorWeaponSaveGame>();
        Legacy->Generation = Generation;
        Legacy->UnlockedWeaponIds = OwnedWeapons;
        Legacy->ConfirmedLoadout = Loadout;
        TArray<uint8> Bytes;
        if (!UGameplayStatics::SaveGameToMemory(Legacy, Bytes))
        {
            return false;
        }
        Banks->BytesBySlot.Add(SlotName(true, Bank), MoveTemp(Bytes));
        return true;
    }

    EGirlSaviorCampaignCommitResult CommitLoadout(UGirlSaviorCampaignSaveSubsystem& Campaign,
        const FGirlSaviorWeaponLoadout& Loadout, FText& Error) const
    {
        return Campaign.TryCommitWeaponLoadout(*Table, Campaign.GetCampaignId(), Loadout, Error);
    }
};

FGirlSaviorWeaponLoadout PistolInLaterSlot(bool bThirdSlot)
{
    FGirlSaviorWeaponLoadout Loadout;
    Loadout.Slot1 = NAME_None;
    (bThirdSlot ? Loadout.Slot3 : Loadout.Slot2) = CampaignTestPistol;
    return Loadout;
}

void SetEnvelopeSchema(TArray<uint8>& Bytes, uint32 Schema)
{
    constexpr int32 SchemaOffset = 4;
    constexpr int32 ChecksumOffset = 36;
    constexpr int32 PayloadOffset = 40;
    for (int32 ByteIndex = 0; ByteIndex < 4; ++ByteIndex)
    {
        Bytes[SchemaOffset + ByteIndex] = static_cast<uint8>(Schema >> (ByteIndex * 8));
    }
    const uint32 HeaderChecksum = FCrc::MemCrc32(Bytes.GetData(), ChecksumOffset);
    const uint32 Checksum = FCrc::MemCrc32(Bytes.GetData() + PayloadOffset, Bytes.Num() - PayloadOffset, HeaderChecksum);
    for (int32 ByteIndex = 0; ByteIndex < 4; ++ByteIndex)
    {
        Bytes[ChecksumOffset + ByteIndex] = static_cast<uint8>(Checksum >> (ByteIndex * 8));
    }
}

FGirlSaviorExpeditionSettlementRequest MakeHuntResult()
{
    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = FGuid::NewGuid();
    Request.MissionId = TEXT("Hunt.Stonebreaker");
    Request.MissionName = NSLOCTEXT("CampaignTest", "Hunt", "Stonebreaker Hunt");
    Request.RunType = EGirlSaviorExpeditionResultRunType::Hunt;
    Request.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    Request.Objective.ObjectiveId = TEXT("Hunt.Stonebreaker.Marked");
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat;
    Request.Objective.CurrentCount = 1;
    Request.Objective.TargetCount = 1;
    Request.Objective.bCompleted = true;
    return Request;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorNewCampaignTest, "GirlSavior.Save.Campaign.NewGame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorNewCampaignTest::RunTest(const FString& Parameters)
{
    using ECommit = EGirlSaviorCampaignCommitResult;
    using ELoad = EGirlSaviorCampaignLoadStatus;
    FCampaignSaveFixture Fixture;
    auto* Save = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Missing banks are readable"), Save->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TestEqual(TEXT("Opening a fresh menu does not write progress"), Fixture.Banks->HeadWrites, 0);
    TestEqual(TEXT("A fresh menu has no saved generation"), Save->GetGeneration(), int64{0});
    const FGuid EmptyId = Save->GetCampaignId();
    const FString BankA = Fixture.SlotName(false, TEXT('A'));
    const FString BankB = Fixture.SlotName(false, TEXT('B'));
    Fixture.Banks->RefuseWriteSlot = BankA;
    TestEqual(TEXT("A failed first write keeps the starting screen"), Save->TryStartNewCampaign(*Fixture.Table, EmptyId, 0, Error),
        ECommit::FailedUnchanged);
    Fixture.Banks->RefuseWriteSlot.Reset();
    if (!TestEqual(TEXT("Retry creates the initial verified save"), Save->TryStartNewCampaign(*Fixture.Table, EmptyId, 0, Error),
        ECommit::Applied))
    {
        return false;
    }
    const FGuid PreviousCampaign = Save->GetCampaignId();
    TestTrue(TEXT("New Game assigns a new identity"), PreviousCampaign != EmptyId);
    if (!TestEqual(TEXT("Previous campaign accumulates progress"),
        Fixture.CommitLoadout(*Save, PistolInLaterSlot(true), Error), ECommit::Applied))
    {
        return false;
    }
    TestEqual(TEXT("Stale confirmation cannot overwrite a newer generation"),
        Save->TryStartNewCampaign(*Fixture.Table, PreviousCampaign, 1, Error), ECommit::Rejected);
    Fixture.Banks->RefuseWriteSlot = BankB;
    TestEqual(TEXT("Failure to mirror is not acknowledged"),
        Save->TryStartNewCampaign(*Fixture.Table, PreviousCampaign, 2, Error), ECommit::Uncertain);
    TestEqual(TEXT("Competing writes are blocked during the mirror"),
        Fixture.CommitLoadout(*Save, PistolInLaterSlot(false), Error), ECommit::Uncertain);
    const FGuid Replacement = Save->GetCampaignId();
    TestTrue(TEXT("The verified replacement has a new identity"), Replacement != PreviousCampaign);
    Fixture.Banks->RefuseWriteSlot.Reset();
    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopening completes the interrupted mirror"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TestEqual(TEXT("Cold load keeps the replacement identity"), Reopened->GetCampaignId(), Replacement);
    TestEqual(TEXT("Mirroring does not advance generation"), Reopened->GetGeneration(), int64{3});
    TestTrue(TEXT("Reset restores Pistol to the default slot"),
        Reopened->GetCommittedCampaignState()->ConfirmedLoadout == FGirlSaviorCampaignState{}.ConfirmedLoadout);
    TestTrue(TEXT("Both banks hold the same replacement"), Fixture.Banks->BytesBySlot.FindRef(BankA) == Fixture.Banks->BytesBySlot.FindRef(BankB));
    Fixture.Banks->BytesBySlot.Add(BankA, TArray<uint8>{0});
    auto* Recovery = Fixture.NewCampaign();
    TestEqual(TEXT("Damage to one copy offers the replacement"), Recovery->EnsureCampaignLoaded(*Fixture.Table, Error),
        ELoad::RecoveryRequired);
    const auto* Offer = Recovery->GetRecoveryOffer();
    return TestTrue(TEXT("Recovery can't return to the previous campaign"), Offer && Offer->CampaignId == Replacement);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointSchemaTest, "GirlSavior.Save.Campaign.Checkpoints.Schema",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointSchemaTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FBank Bank;
    Bank.CampaignId = FGuid::NewGuid();
    Bank.Generation = 1;
    if (!TestTrue(TEXT("Encode a Camp bank"), EncodeCampaignBank(Bank)))
    {
        return false;
    }

    SetEnvelopeSchema(Bank.Bytes, 10);
    const FBank Supported = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Bank.Bytes});
    TestTrue(TEXT("Schema 10 can open a Camp bank without an active expedition"), Supported.Status == EBankStatus::Valid);
    SetEnvelopeSchema(Bank.Bytes, UGirlSaviorCampaignSaveGame::CurrentSchemaVersion + 1);
    TestTrue(TEXT("A schema beyond the current reader is reported as future"),
        DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bank.Bytes)}).Status == EBankStatus::FutureSchema);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointV1ReadTest, "GirlSavior.Save.Campaign.Checkpoints.ReadEarlierV10Record",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointV1ReadTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FString FixtureDirectory;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorCheckpointV1FixtureDir="), FixtureDirectory))
    {
        AddInfo(TEXT("Supply the 17A physical witness directory to check the original v10 record."));
        return true;
    }

    TArray<FString> BankNames;
    IFileManager::Get().FindFiles(BankNames, *FPaths::Combine(FixtureDirectory, TEXT("CampaignTest_*_?.sav")), true, false);
    if (!TestEqual(TEXT("Both 17A banks remain available"), BankNames.Num(), 2)) { return false; }
    for (const FString& BankName : BankNames)
    {
        TArray<uint8> Bytes;
        if (!TestTrue(TEXT("Read retained 17A bytes"), FFileHelper::LoadFileToArray(Bytes, *FPaths::Combine(FixtureDirectory, BankName))))
        {
            return false;
        }
        const auto Loaded = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bytes)});
        const auto* Checkpoint = Loaded.State.GetActiveExpeditionCheckpoint();
        TestTrue(TEXT("The old active checkpoint decodes with safe defaults for the new fields"),
            Loaded.Status == EBankStatus::Valid && Loaded.SchemaVersion == 10 && Checkpoint && Checkpoint->RecordVersion == 1
            && Checkpoint->Route.Assembly.FallbackReason.IsEmpty() && !Checkpoint->Route.Puzzle.bHintRevealed
            && Checkpoint->SupportSlots.Num() == 2 && Checkpoint->SupportSlots[1].Turret.NextShotIndex == 1);
    }
    return true;
}

namespace
{
FGirlSaviorExpeditionCheckpoint MakeRescueCheckpoint()
{
    FGirlSaviorExpeditionCheckpoint Checkpoint;
    Checkpoint.RunId = FGuid::NewGuid();
    Checkpoint.OperationId = FGuid::NewGuid();
    Checkpoint.MissionId = TEXT("Rescue.Liora");
    Checkpoint.DestinationMap = FSoftObjectPath(TEXT("/Game/Maps/TestMaps/RescueLiora.RescueLiora"));
    Checkpoint.RunType = EGirlSaviorExpeditionResultRunType::HeroineRescue;
    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch;
    Checkpoint.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::HeroineRescue;
    Checkpoint.Objective.ObjectiveId = TEXT("Liora");
    Checkpoint.Experience.bHasExperience = true;
    Checkpoint.Loot.RunId = Checkpoint.RunId;
    Checkpoint.Loot.MissionId = Checkpoint.MissionId;
    Checkpoint.Marker.RoomId = TEXT("Rescue.Entry");
    Checkpoint.Marker.MarkerId = TEXT("Rescue.Entry.Shelter");
    Checkpoint.Marker.DisplayLabelKey = TEXT("EntryShelter");
    auto& Room = Checkpoint.Route.Rooms.AddDefaulted_GetRef();
    Room.RoomId = Checkpoint.Marker.RoomId;
    Room.bVisited = true;
    Room.bEntryCheckpointHandled = true;
    return Checkpoint;
}

FGirlSaviorExpeditionCheckpoint MakePreRescueCheckpoint(const FGirlSaviorExpeditionCheckpoint& Launch)
{
    auto Checkpoint = Launch;
    Checkpoint.OperationId = FGuid::NewGuid();
    Checkpoint.Trigger = EGirlSaviorExpeditionCheckpointTrigger::BeforeRescueActivation;
    Checkpoint.Marker.MarkerId = TEXT("Rescue.Entry.Portal");
    Checkpoint.Marker.DisplayLabelKey = TEXT("RescuePortal");
    return Checkpoint;
}

const FGirlSaviorExpeditionCheckpoint* GetCommittedCheckpoint(const UGirlSaviorCampaignSaveSubsystem& Campaign)
{
    const auto* State = Campaign.GetCommittedCampaignState();
    return State ? State->GetActiveExpeditionCheckpoint() : nullptr;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGeneratedDepartureCommitTest, "GirlSavior.ExpeditionRouteVariety.AtomicHistory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGeneratedDepartureCommitTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    FBank Legacy;
    Legacy.CampaignId = FGuid::NewGuid();
    Legacy.Generation = 1;
    if (!TestTrue(TEXT("Encode a campaign with no route history"), EncodeCampaignBank(Legacy)))
    {
        return false;
    }
    SetEnvelopeSchema(Legacy.Bytes, 18);
    Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, TEXT('A')), MoveTemp(Legacy.Bytes));
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Schema 18 campaign opens"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TestTrue(TEXT("Schema 18 campaign has empty history"), Campaign->GetCommittedCampaignState()->LatestGeneratedDepartures.IsEmpty());

    using namespace GirlSavior::ExpeditionAssembly;
    GirlSavior::ExpeditionAssembly::Tests::FRuntimeCheckpointFixture RuntimeFixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TestTrue(TEXT("Prepare a runtime departure with history"),
        GirlSavior::ExpeditionAssembly::Tests::TryMakeRuntimeCheckpointFixture(50, RuntimeFixture, Diagnostics)))
    {
        AddInfo(Diagnostics.Reason);
        return false;
    }
    auto& Launch = RuntimeFixture.Checkpoint;
    Launch.Route.Assembly.Catalog = GetRuntimeTableCatalogPath(Launch.MissionId);
    const FGirlSaviorGeneratedDepartureGeometry Departure{Launch.MissionId, Launch.Route.Runtime.RegionId, Launch.RunId,
        {TEXT("0,0,6,0,1,0|12,0,|"), TEXT("0,0,6,0,1,0|12,0,|")}};
    const int64 BeforeLaunch = Campaign->GetGeneration();
    const FGuid CampaignId = Campaign->GetCampaignId();
    const auto Commit = [&](const FGirlSaviorExpeditionCheckpoint& Checkpoint,
        const FGirlSaviorGeneratedDepartureGeometry* History)
    {
        return Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, BeforeLaunch, Checkpoint,
            Error, false, History);
    };
    auto Fallback = Launch;
    Fallback.Route.Assembly.bAuthoredFallback = true;
    TestEqual(TEXT("An authored fallback cannot publish new geometry"), Commit(Fallback, &Departure), ECommit::Rejected);
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Unchanged write does not admit a route"), Commit(Launch, &Departure), ECommit::FailedUnchanged);
    TestTrue(TEXT("Unchanged write leaves history empty"), Campaign->GetCommittedCampaignState()->LatestGeneratedDepartures.IsEmpty());
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("The complete write awaiting readback is uncertain"), Commit(Launch, &Departure), ECommit::Uncertain);
    TestTrue(TEXT("Unverified write has not published the checkpoint or history"),
        !GetCommittedCheckpoint(*Campaign) && Campaign->GetCommittedCampaignState()->LatestGeneratedDepartures.IsEmpty());
    auto Conflict = Departure;
    Conflict.Geometry.Course = TEXT("0,0,6,0,1,0|12,6,|");
    TestEqual(TEXT("Retry cannot substitute different route geometry"), Commit(Launch, &Conflict), ECommit::Rejected);
    TestEqual(TEXT("Retry cannot discard the pending history"), Commit(Launch, nullptr), ECommit::Rejected);
    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;

    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("A cold campaign load reads the verified bank"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto* ReopenedState = Reopened->GetCommittedCampaignState();
    const auto* Stored = ReopenedState->FindLatestGeneratedDeparture(Departure.MissionId, Departure.RegionId);
    TestTrue(TEXT("The same generation contains the checkpoint and canonical geometry"),
        GetCommittedCheckpoint(*Reopened) && GetCommittedCheckpoint(*Reopened)->RunId == Launch.RunId
        && Stored && *Stored == Departure && Reopened->GetGeneration() == BeforeLaunch + 1);
    TestNull(TEXT("Other region history is independent"),
        ReopenedState->FindLatestGeneratedDeparture(Departure.MissionId, TEXT("Abyss.Start")));
    TestNull(TEXT("Other card history is independent"),
        ReopenedState->FindLatestGeneratedDeparture(TEXT("Hunt.Stonebreaker"), Departure.RegionId));
    TestEqual(TEXT("Exact retry verifies the same write"), Commit(Launch, &Departure), ECommit::Applied);
    TestEqual(TEXT("The same checkpoint and history are idempotent"), Commit(Launch, &Departure), ECommit::AlreadyApplied);
    TestEqual(TEXT("Conflicting history remains rejected after publication"), Commit(Launch, &Conflict), ECommit::Rejected);

    FCampaignSaveFixture MultiHistoryFixture;
    FBank Previous;
    Previous.CampaignId = FGuid::NewGuid();
    Previous.Generation = 7;
    auto PriorInRegion = Departure;
    PriorInRegion.RunId = FGuid::NewGuid();
    auto PriorOtherRegion = Departure;
    PriorOtherRegion.RegionId = TEXT("Abyss.Start");
    PriorOtherRegion.RunId = FGuid::NewGuid();
    Previous.State.LatestGeneratedDepartures = {PriorInRegion, PriorOtherRegion};
    if (!TestTrue(TEXT("Encode two populated region histories"), EncodeCampaignBank(Previous)))
    {
        return false;
    }
    MultiHistoryFixture.Banks->BytesBySlot.Add(MultiHistoryFixture.SlotName(false, TEXT('A')), MoveTemp(Previous.Bytes));
    auto* MultiHistoryCampaign = MultiHistoryFixture.NewCampaign();
    if (!TestEqual(TEXT("Open the campaign with two histories"),
        MultiHistoryCampaign->EnsureCampaignLoaded(*MultiHistoryFixture.Table, Error), ELoad::Ready)
        || !TestEqual(TEXT("New departure updates the selected region history"),
            MultiHistoryCampaign->TryCommitExpeditionCheckpoint(*MultiHistoryFixture.Table, Previous.CampaignId,
                MultiHistoryCampaign->GetGeneration(), Launch, Error, false, &Conflict), ECommit::Applied))
    {
        return false;
    }
    const auto* UpdatedState = MultiHistoryCampaign->GetCommittedCampaignState();
    const auto* UpdatedMatch = UpdatedState->FindLatestGeneratedDeparture(Conflict.MissionId, Conflict.RegionId);
    const auto* UpdatedOther = UpdatedState->FindLatestGeneratedDeparture(PriorOtherRegion.MissionId, PriorOtherRegion.RegionId);
    TestTrue(TEXT("The new entry replaces the selected history and preserves the other region"),
        UpdatedState->LatestGeneratedDepartures.Num() == 2 && UpdatedMatch && *UpdatedMatch == Conflict
        && UpdatedOther && *UpdatedOther == PriorOtherRegion);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeCheckpointAtomicBanksTest,
    "GirlSavior.ExpeditionRuntimeGeneration.Checkpoint.AtomicBanks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeCheckpointAtomicBanksTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::ExpeditionAssembly;
    using namespace GirlSavior::ExpeditionAssembly::Tests;
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;

    FRuntimeCheckpointFixture RuntimeFixture;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!TestTrue(TEXT("Prepare a 50-room runtime checkpoint"),
        TryMakeRuntimeCheckpointFixture(50, RuntimeFixture, Diagnostics)))
    {
        AddInfo(Diagnostics.Reason);
        return false;
    }
    auto& Launch = RuntimeFixture.Checkpoint;
    // The bank validates that the catalog package exists. The fixture supplies the in-memory room content.
    Launch.Route.Assembly.Catalog = GetRuntimeTableCatalogPath(Launch.MissionId);
    const FGirlSaviorGeneratedDepartureGeometry Departure{Launch.MissionId, Launch.Route.Runtime.RegionId, Launch.RunId,
        {TEXT("0,0,6,0,1,0|12,0,|"), TEXT("0,0,6,0,1,0|12,0,|")}};

    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Campaign is ready"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const FGuid CampaignId = Campaign->GetCampaignId();
    const int64 BeforeLaunch = Campaign->GetGeneration();
    const auto CommitLaunch = [&](const FGirlSaviorExpeditionCheckpoint& Checkpoint,
        const FGirlSaviorGeneratedDepartureGeometry* History)
    {
        return Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, BeforeLaunch, Checkpoint,
            Error, false, History);
    };
    const auto LaunchIsUnpublished = [&]()
    {
        return Campaign->GetGeneration() == BeforeLaunch && !GetCommittedCheckpoint(*Campaign)
            && Campaign->GetCommittedCampaignState()->LatestGeneratedDepartures.IsEmpty();
    };
    const auto HasExactCheckpointAndHistory = [&](const UGirlSaviorCampaignSaveSubsystem& Loaded,
        const FGirlSaviorExpeditionCheckpoint& Expected, int64 Generation)
    {
        const auto* SavedCheckpoint = GetCommittedCheckpoint(Loaded);
        const auto* State = Loaded.GetCommittedCampaignState();
        const auto* SavedDeparture = State ? State->FindLatestGeneratedDeparture(Departure.MissionId, Departure.RegionId) : nullptr;
        return Loaded.GetGeneration() == Generation && SavedCheckpoint && SavedCheckpoint->MatchesIntent(Expected)
            && SavedDeparture && *SavedDeparture == Departure;
    };

    auto ForeignDeparture = Departure;
    ForeignDeparture.RegionId = TEXT("RuntimeFixture.ForeignRegion");
    TestEqual(TEXT("Runtime launch requires departure history"), CommitLaunch(Launch, nullptr), ECommit::Rejected);
    TestEqual(TEXT("Runtime launch rejects history from another region"),
        CommitLaunch(Launch, &ForeignDeparture), ECommit::Rejected);
    TestEqual(TEXT("Rejected preparations attempt no writes"), Fixture.Banks->WriteAttempts, 0);

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Unchanged bank fails without publishing"),
        CommitLaunch(Launch, &Departure), ECommit::FailedUnchanged);
    TestTrue(TEXT("Failed write leaves the initial campaign view intact"), LaunchIsUnpublished());

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    if (!TestEqual(TEXT("Lost bank readback makes the full write uncertain"),
        CommitLaunch(Launch, &Departure), ECommit::Uncertain))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("A pending bank holds back both checkpoint and departure"),
        LaunchIsUnpublished() && Campaign->HasUncertainWrite());
    TestTrue(TEXT("The complete unverified launch bank exists in storage"),
        Fixture.Banks->BytesBySlot.FindRef(Fixture.SlotName(false, TEXT('A'))).Num() > 1);
    const int32 AttemptsAfterLostReadback = Fixture.Banks->WriteAttempts;
    auto ConflictingLaunch = Launch;
    ++ConflictingLaunch.Route.Runtime.ProfileRevision;
    TestTrue(TEXT("Changed profile revision still describes a structurally valid checkpoint"),
        ConflictingLaunch.IsStructurallyValid());
    TestEqual(TEXT("The pending operation rejects a different frozen profile"),
        CommitLaunch(ConflictingLaunch, &Departure), ECommit::Rejected);

    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    if (!TestEqual(TEXT("Exact retry verifies the installed bank"),
        CommitLaunch(Launch, &Departure), ECommit::Applied))
    {
        return false;
    }
    TestEqual(TEXT("A verified operation is idempotent"), CommitLaunch(Launch, &Departure), ECommit::AlreadyApplied);
    TestEqual(TEXT("A verified operation rejects a different frozen profile"),
        CommitLaunch(ConflictingLaunch, &Departure), ECommit::Rejected);
    TestEqual(TEXT("Retry and conflicts never write another bank"), Fixture.Banks->WriteAttempts, AttemptsAfterLostReadback);
    TestTrue(TEXT("One new generation publishes both exact records"),
        HasExactCheckpointAndHistory(*Campaign, Launch, BeforeLaunch + 1));

    const auto LaunchBanks = Fixture.Banks->BytesBySlot;
    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Cold load reads the verified runtime bank"),
        Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TestTrue(TEXT("Cold load keeps the exact intent and bank bytes"),
        HasExactCheckpointAndHistory(*Reopened, Launch, BeforeLaunch + 1)
        && Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(LaunchBanks)
        && Fixture.Banks->WriteAttempts == AttemptsAfterLostReadback);

    auto Arrival = Launch;
    const FName StartRoomId = Arrival.Route.Runtime.PrimaryPath[0];
    const FName NextRoomId = Arrival.Route.Runtime.PrimaryPath[1];
    const auto* Entrance = Arrival.Route.Connections.FindByPredicate([&](const auto& Connection)
    {
        return (Connection.First.RoomInstanceId == StartRoomId && Connection.Second.RoomInstanceId == NextRoomId)
            || (Connection.Second.RoomInstanceId == StartRoomId && Connection.First.RoomInstanceId == NextRoomId);
    });
    auto* ArrivalRoom = Arrival.Route.Rooms.FindByPredicate([&](const auto& Room) { return Room.RoomId == NextRoomId; });
    if (!TestNotNull(TEXT("The next room has a saved connection"), Entrance)
        || !TestNotNull(TEXT("The next room has a saved placement"), ArrivalRoom))
    {
        return false;
    }
    const auto& ReceivingOpening = Entrance->First.RoomInstanceId == NextRoomId ? Entrance->First : Entrance->Second;
    Arrival.OperationId = FGuid::NewGuid();
    Arrival.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
    Arrival.Marker.RoomId = NextRoomId;
    Arrival.Marker.MarkerId = TEXT("RuntimeFixture.Arrival");
    Arrival.Marker.DisplayLabelKey = TEXT("Arrival");
    Arrival.Marker.ConnectionId = Entrance->ConnectionId;
    Arrival.Marker.OpeningId = ReceivingOpening.OpeningId;
    ArrivalRoom->bVisited = true;
    ArrivalRoom->bEntryCheckpointHandled = true;
    auto* SolvedPuzzle = Arrival.Route.Runtime.Puzzles.FindByPredicate([](const auto& Puzzle)
    {
        return Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Side;
    });
    if (!TestNotNull(TEXT("The long route includes a side puzzle"), SolvedPuzzle))
    {
        return false;
    }
    SolvedPuzzle->bSolved = true;
    const auto CommitArrival = [&](const FGirlSaviorExpeditionCheckpoint& Checkpoint)
    {
        return Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, BeforeLaunch + 1, Checkpoint, Error);
    };
    auto ChangedRoute = Arrival;
    ++ChangedRoute.Route.Runtime.ProfileRevision;
    TestTrue(TEXT("Changed arrival is structurally valid before comparison"), ChangedRoute.IsStructurallyValid());
    TestEqual(TEXT("New arrival cannot change the frozen plan"), CommitArrival(ChangedRoute), ECommit::Rejected);
    TestTrue(TEXT("Rejected advancement retains the original bank"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(LaunchBanks)
        && HasExactCheckpointAndHistory(*Campaign, Launch, BeforeLaunch + 1));
    if (!TestEqual(TEXT("Valid arrival advances mutable state"), CommitArrival(Arrival), ECommit::Applied))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Arrival advances one generation and preserves departure history"),
        HasExactCheckpointAndHistory(*Campaign, Arrival, BeforeLaunch + 2));
    TestEqual(TEXT("Committed arrival rejects a different frozen plan under the same operation"),
        CommitArrival(ChangedRoute), ECommit::Rejected);

    auto RevertedPuzzle = Arrival;
    RevertedPuzzle.OperationId = FGuid::NewGuid();
    auto* RevertedPuzzleRow = RevertedPuzzle.Route.Runtime.Puzzles.FindByPredicate([&](const auto& Puzzle)
        { return Puzzle.PuzzleId == SolvedPuzzle->PuzzleId; });
    RevertedPuzzleRow->bSolved = false;
    const auto ArrivalBanks = Fixture.Banks->BytesBySlot;
    TestTrue(TEXT("The solved puzzle cache remains unopened"), !Arrival.Loot.Caches.FindChecked(SolvedPuzzle->CacheId).bOpened);
    TestTrue(TEXT("Puzzle rollback is structurally valid in isolation"), RevertedPuzzle.IsStructurallyValid());
    TestEqual(TEXT("A later checkpoint cannot revert a solved puzzle with an unopened cache"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, BeforeLaunch + 2, RevertedPuzzle, Error),
        ECommit::Rejected);
    TestTrue(TEXT("A rejected rollback preserves the saved puzzle and both banks"),
        HasExactCheckpointAndHistory(*Campaign, Arrival, BeforeLaunch + 2)
        && Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(ArrivalBanks));

    auto DamagedBanks = MakeShared<FCampaignTestBanks>(*Fixture.Banks);
    const FString NewestSlot = Fixture.SlotName(false, TEXT('B'));
    auto* NewestBytes = DamagedBanks->BytesBySlot.Find(NewestSlot);
    if (!TestNotNull(TEXT("The later checkpoint rotated to the second bank"), NewestBytes))
    {
        return false;
    }
    NewestBytes->SetNum(1);
    auto* RecoveryCampaign = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
    RecoveryCampaign->SetStorageForTests(MakeUnique<FCampaignTestStorage>(DamagedBanks), Fixture.Namespace);
    const int32 AttemptsBeforeRecovery = DamagedBanks->WriteAttempts;
    if (!TestEqual(TEXT("Corrupt newest bank offers the previous checkpoint"),
        RecoveryCampaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::RecoveryRequired)
        || !TestNotNull(TEXT("Explicit recovery is available"), RecoveryCampaign->GetRecoveryOffer()))
    {
        return false;
    }
    const auto Offer = *RecoveryCampaign->GetRecoveryOffer();
    TestTrue(TEXT("Recovery confirms the prior verified checkpoint"),
        RecoveryCampaign->ConfirmCampaignRecovery(*Fixture.Table, Offer, Error)
        && HasExactCheckpointAndHistory(*RecoveryCampaign, Launch, BeforeLaunch + 1));
    TestEqual(TEXT("Recovery never mutates the copied store"), DamagedBanks->WriteAttempts, AttemptsBeforeRecovery);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointRoundTripTest, "GirlSavior.Save.Campaign.Checkpoints.RoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointRoundTripTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Fresh campaign opens"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }

    const FGuid CampaignId = Campaign->GetCampaignId();
    const auto Launch = MakeRescueCheckpoint();
    auto Invalid = Launch;
    Invalid.Loot.RunId = FGuid::NewGuid();
    TestEqual(TEXT("The loot record cannot refer to a different run"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Invalid, Error), ECommit::Rejected);
    Invalid = Launch;
    Invalid.Route.Rooms[0].RoomId = TEXT("Rescue.Unrelated");
    TestEqual(TEXT("The checkpoint marker must refer to a recorded room"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Invalid, Error), ECommit::Rejected);
    TestEqual(TEXT("Malformed checkpoints do not write"), Fixture.Banks->WriteAttempts, 0);
    if (!TestEqual(TEXT("Commit initial launch"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Launch, Error), ECommit::Applied))
    {
        return false;
    }

    const auto BeforeOpen = Fixture.Banks->BytesBySlot;
    const int32 WritesBeforeOpen = Fixture.Banks->WriteAttempts;
    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("A separate subsystem opens the verified bytes"),
        Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto* Checkpoint = GetCommittedCheckpoint(*Reopened);
    if (!TestNotNull(TEXT("The active checkpoint round-trips"), Checkpoint))
    {
        return false;
    }
    TestEqual(TEXT("The reopened campaign identity is preserved"), Reopened->GetCampaignId(), CampaignId);
    TestEqual(TEXT("The launch used exactly one generation"), Reopened->GetGeneration(), int64{1});
    TestEqual(TEXT("Resume points to the expedition"), Reopened->GetCommittedCampaignState()->ResumeDestination,
        EGirlSaviorResumeDestination::Expedition);
    TestEqual(TEXT("Run identity round-trips"), Checkpoint->RunId, Launch.RunId);
    TestEqual(TEXT("Operation identity round-trips"), Checkpoint->OperationId, Launch.OperationId);
    TestEqual(TEXT("Mission identity round-trips"), Checkpoint->MissionId, Launch.MissionId);
    TestTrue(TEXT("Destination map round-trips"), Checkpoint->DestinationMap == Launch.DestinationMap);
    TestEqual(TEXT("Marker identity round-trips"), Checkpoint->Marker.MarkerId, Launch.Marker.MarkerId);
    TestEqual(TEXT("The display label round-trips independently"), Checkpoint->Marker.DisplayLabelKey, Launch.Marker.DisplayLabelKey);
    TestTrue(TEXT("The initial room visit is recorded and handled"), Checkpoint->Route.Rooms.Num() == 1
        && Checkpoint->Route.Rooms[0].RoomId == Launch.Marker.RoomId && Checkpoint->Route.Rooms[0].bVisited
        && Checkpoint->Route.Rooms[0].bEntryCheckpointHandled);
    TestTrue(TEXT("The frozen XP rules round-trip"), Checkpoint->Experience.bHasExperience
        && Checkpoint->Experience.Rules == Launch.Experience.Rules);
    TestTrue(TEXT("Reading preserves the bytes"), Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeOpen));
    TestEqual(TEXT("Reading does not issue a write"), Fixture.Banks->WriteAttempts, WritesBeforeOpen);

    TestEqual(TEXT("An exact launch retry returns its verified outcome"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Launch, Error), ECommit::AlreadyApplied);
    auto ConflictingLaunch = Launch;
    ConflictingLaunch.Marker.DisplayLabelKey = TEXT("ConflictingLabel");
    TestEqual(TEXT("The same operation ID cannot change the contents"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, ConflictingLaunch, Error), ECommit::Rejected);
    const auto Advance = MakePreRescueCheckpoint(Launch);
    TestEqual(TEXT("A stale base cannot advance a checkpoint"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Advance, Error), ECommit::Rejected);
    auto WrongRun = Advance;
    WrongRun.RunId = WrongRun.Loot.RunId = FGuid::NewGuid();
    TestEqual(TEXT("A different run cannot replace the active checkpoint"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, WrongRun, Error), ECommit::Rejected);
    auto Retuned = Advance;
    Retuned.Launch.MaximumHealthMultiplier = 2.0;
    TestEqual(TEXT("A room or objective checkpoint cannot retune the frozen build"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Retuned, Error), ECommit::Rejected);
    TestEqual(TEXT("Rejected writes and exact retries leave the same generation"), Reopened->GetGeneration(), int64{1});
    TestEqual(TEXT("Rejected writes and exact retries do not write"), Fixture.Banks->WriteAttempts, WritesBeforeOpen);
    TestTrue(TEXT("Resuming the initial checkpoint leaves the teaching record empty"),
        Reopened->GetCommittedCampaignState()->CompletedExpeditionTeachingMissionIds.IsEmpty());
    TestEqual(TEXT("An initial checkpoint cannot complete the lesson"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Launch, Error, true), ECommit::Rejected);
    TestEqual(TEXT("A stale lesson checkpoint cannot advance the campaign"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Advance, Error, true), ECommit::Rejected);
    TestTrue(TEXT("The rejected attempts never exposed a lesson record"),
        Reopened->GetCommittedCampaignState()->CompletedExpeditionTeachingMissionIds.IsEmpty());
    TestEqual(TEXT("The lesson commits with the verified checkpoint"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Advance, Error, true), ECommit::Applied);
    TestEqual(TEXT("Repeating the exact lesson checkpoint is idempotent"),
        Reopened->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Advance, Error, true), ECommit::AlreadyApplied);
    auto* LessonReopened = Fixture.NewCampaign();
    if (TestEqual(TEXT("The lesson campaign cold-loads"), LessonReopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        const auto* LessonCheckpoint = GetCommittedCheckpoint(*LessonReopened);
        TestTrue(TEXT("The same campaign and checkpoint carry the completed lesson after restart"),
            LessonReopened->GetCampaignId() == CampaignId && LessonReopened->GetGeneration() == 2
            && LessonReopened->GetCommittedCampaignState()->CompletedExpeditionTeachingMissionIds.Contains(Launch.MissionId)
            && LessonCheckpoint && LessonCheckpoint->RunId == Launch.RunId);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointMissingContentTest,
    "GirlSavior.Save.Campaign.Checkpoints.MissingContent", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointMissingContentTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FCampaignSaveFixture Fixture;
    FBank Bank;
    Bank.CampaignId = FGuid::NewGuid();
    Bank.Generation = 1;
    if (!TestTrue(TEXT("Encode the older usable Camp bank"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, TEXT('A')), Bank.Bytes);
    Bank.Generation = 2;
    Bank.State.ResumeDestination = EGirlSaviorResumeDestination::Expedition;
    Bank.State.bHasActiveExpeditionCheckpoint = true;
    Bank.State.ActiveExpeditionCheckpoint = MakeRescueCheckpoint();
    Bank.State.ActiveExpeditionCheckpoint.DestinationMap = FSoftObjectPath(TEXT("/Game/CheckpointMissingMap.MissingMap"));
    if (!TestTrue(TEXT("The newer bank is structurally valid with a missing destination"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, TEXT('B')), Bank.Bytes);
    const auto BeforeLoad = Fixture.Banks->BytesBySlot;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    TestEqual(TEXT("Missing content on the newest bank blocks loading"),
        Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::ContentError);
    TestTrue(TEXT("The content error preserves both original banks"), Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeLoad));
    TestEqual(TEXT("No fallback or implicit repair writes to disk"), Fixture.Banks->WriteAttempts, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFixedTestCampaignRejectsCheckpoint,
    "GirlSavior.Expeditions.FixedTest.OrdinaryCampaignRejectsTestCheckpoint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFixedTestCampaignRejectsCheckpoint::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FCampaignSaveFixture Fixture;
    auto Checkpoint = MakeRescueCheckpoint();
    Checkpoint.MissionId = TEXT("Test.FixedExpedition");
    Checkpoint.Loot.MissionId = Checkpoint.MissionId;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Load the ordinary campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error),
        EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }

    TestEqual(TEXT("Reject a test checkpoint even when the map is an existing campaign map"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, Campaign->GetCampaignId(),
            Campaign->GetGeneration(), Checkpoint, Error), EGirlSaviorCampaignCommitResult::Rejected);
    TestEqual(TEXT("Reject a legacy test weapon credit in the ordinary campaign"),
        Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table, Campaign->GetCampaignId(),
            Checkpoint.RunId, Checkpoint.MissionId, CampaignTestShotgun, Error), EGirlSaviorCampaignCommitResult::Rejected);
    TestEqual(TEXT("No ordinary campaign write"), Fixture.Banks->WriteAttempts, 0);

    FBank Bank;
    Bank.CampaignId = Campaign->GetCampaignId();
    Bank.Generation = 2;
    Bank.State.ResumeDestination = EGirlSaviorResumeDestination::Expedition;
    Bank.State.bHasActiveExpeditionCheckpoint = true;
    Bank.State.ActiveExpeditionCheckpoint = Checkpoint;
    if (!TestTrue(TEXT("Encode a structurally valid foreign checkpoint"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, TEXT('A')), Bank.Bytes);
    const auto BeforeLoad = Fixture.Banks->BytesBySlot;
    TestEqual(TEXT("Cold load rejects the reserved mission"), Fixture.NewCampaign()->EnsureCampaignLoaded(*Fixture.Table, Error),
        EGirlSaviorCampaignLoadStatus::ContentError);
    TestTrue(TEXT("Cold rejection preserves the bank bytes"), Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeLoad));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointDiskReadbackTest,
    "GirlSavior.Save.Campaign.Checkpoints.Win64DiskReadback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointDiskReadbackTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    using namespace GirlSavior::CampaignStorage;
    const FCampaignSaveFixture Fixture;
    const FString Prefix = TEXT("CampaignTest_") + Fixture.Namespace.ToString(EGuidFormats::Digits);
    const FString SlotA = Fixture.SlotName(false, TEXT('A'));
    const FString SlotB = Fixture.SlotName(false, TEXT('B'));
    FText Error;
    auto Storage = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
    if (!TestNotNull(TEXT("Acquire this test's physical namespace"), Storage.Get())
        || !TestTrue(TEXT("Both physical slots start missing"), Storage->Read(SlotA).Status == EGirlSaviorSlotReadStatus::Missing
            && Storage->Read(SlotB).Status == EGirlSaviorSlotReadStatus::Missing))
    {
        return false;
    }

    auto* Campaign = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
    auto* Reopened = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
    ON_SCOPE_EXIT
    {
        if (Campaign)
        {
            Campaign->Deinitialize();
        }
        Reopened->Deinitialize();
        for (const auto& Slot : {SlotA, SlotB})
        {
            if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
            {
                TestTrue(TEXT("Remove only the disposable disk fixture"), UGameplayStatics::DeleteGameInSlot(Slot, 0));
            }
        }
    };
    Campaign->SetStorageForTests(MoveTemp(Storage), Fixture.Namespace);
    if (!TestEqual(TEXT("Open the physical profile"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }

    auto Launch = MakeRescueCheckpoint();
    Launch.SupportSlots.SetNum(2);
    auto& SavedSupport = Launch.SupportSlots[1];
    SavedSupport.HeroineId = TEXT("Ida");
    SavedSupport.ActiveAbilityId = TEXT("RuneTurret");
    SavedSupport.CooldownSeconds = 12.5;
    SavedSupport.BarrierCapacity = 5.0;
    SavedSupport.bBarrierRechargePending = true;
    SavedSupport.BarrierRechargeRemainingSeconds = 3.25;
    SavedSupport.Turret.RoomId = Launch.Marker.RoomId;
    SavedSupport.Turret.NextShotIndex = 1;
    SavedSupport.Turret.NextShotDelaySeconds = 0.75;
    const auto Advance = MakePreRescueCheckpoint(Launch);
    const double WriteStart = FPlatformTime::Seconds();
    const FGuid CampaignId = Campaign->GetCampaignId();
    if (!TestEqual(TEXT("Write initial checkpoint through the Win64 backend"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Launch, Error), ECommit::Applied)
        || !TestEqual(TEXT("Write and verify the replacement bank"),
            Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Advance, Error), ECommit::Applied))
    {
        return false;
    }
    const double WritesMs = (FPlatformTime::Seconds() - WriteStart) * 1000;
    Campaign->Deinitialize();
    Campaign = nullptr;

    const double OpenStart = FPlatformTime::Seconds();
    auto ColdStorage = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
    if (!TestNotNull(TEXT("Acquire a fresh lease after shutdown"), ColdStorage.Get()))
    {
        return false;
    }
    const auto FileA = ColdStorage->Read(SlotA);
    const auto FileB = ColdStorage->Read(SlotB);
    Reopened->SetStorageForTests(MoveTemp(ColdStorage), Fixture.Namespace);
    if (!TestEqual(TEXT("Open the physically written profile"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const double OpenMs = (FPlatformTime::Seconds() - OpenStart) * 1000;
    const auto* Restored = GetCommittedCheckpoint(*Reopened);
    if (!TestTrue(TEXT("The complete replacement, including an exhausted barrier and unfinished turret, reloads exactly"),
        Restored && Restored->MatchesIntent(Advance) && Reopened->GetGeneration() == 2))
    {
        return false;
    }
    AddInfo(FString::Printf(TEXT("Checkpoint physical baseline A=%d B=%d bytes, two verified writes %.3f ms, reopen with raw bank reads %.3f ms"),
        FileA.Bytes.Num(), FileB.Bytes.Num(), WritesMs, OpenMs));

    FString ExportDirectory;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorCheckpointDiskEvidenceDir="), ExportDirectory))
    {
        TestTrue(TEXT("Export an independent A/B witness outside the disposable profile"),
            IFileManager::Get().MakeDirectory(*ExportDirectory, true)
            && FFileHelper::SaveArrayToFile(FileA.Bytes, *FPaths::Combine(ExportDirectory, SlotA + TEXT(".sav")))
            && FFileHelper::SaveArrayToFile(FileB.Bytes, *FPaths::Combine(ExportDirectory, SlotB + TEXT(".sav"))));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointWriteFaultTest, "GirlSavior.Save.Campaign.Checkpoints.WriteFaults",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointWriteFaultTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Fresh campaign opens"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const FGuid CampaignId = Campaign->GetCampaignId();
    const auto Launch = MakeRescueCheckpoint();
    auto Advance = MakePreRescueCheckpoint(Launch);
    const FName EchoThread(TEXT("EchoThread"));
    const FName PracticeStone(TEXT("PracticeStone"));
    Advance.Loot.Bag.MaterialCounts.Add(EchoThread, 2);
    Advance.Loot.Bag.MaterialCounts.Add(PracticeStone, 3);
    if (!TestEqual(TEXT("Persist the initial checkpoint"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Launch, Error), ECommit::Applied))
    {
        return false;
    }

    const FString ActiveSlot = Fixture.SlotName(false, TEXT('A'));
    const FString TargetSlot = Fixture.SlotName(false, TEXT('B'));
    const auto BeforeFaults = Fixture.Banks->BytesBySlot;
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Failed write classifies as unchanged"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Advance, Error), ECommit::FailedUnchanged);
    TestTrue(TEXT("Failed write preserves both banks"), Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeFaults));

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::WritePartialRecord;
    TestEqual(TEXT("Torn retry classifies as unchanged"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Advance, Error), ECommit::FailedUnchanged);
    TestEqual(TEXT("A torn candidate was written only to the inactive bank"),
        Fixture.Banks->BytesBySlot.FindRef(TargetSlot).Num(), 1);
    TestTrue(TEXT("Torn retry preserves the prior checkpoint bank"),
        Fixture.Banks->BytesBySlot.FindRef(ActiveSlot) == BeforeFaults.FindRef(ActiveSlot));

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("A full write with unreadable readback is uncertain"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Advance, Error), ECommit::Uncertain);
    const auto* Checkpoint = GetCommittedCheckpoint(*Campaign);
    TestTrue(TEXT("The published marker stays on the prior checkpoint while uncertain"),
        Checkpoint && Checkpoint->Marker.MarkerId == Launch.Marker.MarkerId && Campaign->GetGeneration() == 1);
    const int32 WritesBeforeRecheck = Fixture.Banks->WriteAttempts;
    auto Conflict = Advance;
    Conflict.Marker.DisplayLabelKey = TEXT("ConflictingPendingLabel");
    TestEqual(TEXT("Changing the uncertain operation's contents is rejected"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Conflict, Error), ECommit::Rejected);
    TestTrue(TEXT("The original candidate stays uncertain"), Campaign->HasUncertainWrite());
    Conflict.OperationId = FGuid::NewGuid();
    TestEqual(TEXT("A different operation cannot replace the uncertain write"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Conflict, Error), ECommit::Uncertain);
    TestEqual(TEXT("A conflicting pending request does not retry the disk write"),
        Fixture.Banks->WriteAttempts, WritesBeforeRecheck);
    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;

    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("A restart before live publication finds the complete candidate"),
        Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    Checkpoint = GetCommittedCheckpoint(*Reopened);
    TestTrue(TEXT("Restart reloads the newer generation, marker and bag"),
        Checkpoint && Checkpoint->OperationId == Advance.OperationId && Checkpoint->Marker.MarkerId == Advance.Marker.MarkerId
        && Checkpoint->Loot.Bag.MaterialCounts.OrderIndependentCompareEqual(Advance.Loot.Bag.MaterialCounts)
        && Reopened->GetGeneration() == 2);
    auto Reordered = Advance;
    Reordered.Loot.Bag.MaterialCounts.Reset();
    Reordered.Loot.Bag.MaterialCounts.Add(PracticeStone, 3);
    Reordered.Loot.Bag.MaterialCounts.Add(EchoThread, 2);
    TestEqual(TEXT("Retry adopts the written candidate with equivalent bag insertion order"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Reordered, Error), ECommit::Applied);
    TestEqual(TEXT("Verified retry publishes exactly one advance"), Campaign->GetGeneration(), int64{2});
    TestEqual(TEXT("Restart and exact retry issue no replacement write"), Fixture.Banks->WriteAttempts, WritesBeforeRecheck);
    return true;
}

namespace
{
FGirlSaviorExpeditionCheckpoint MakeGatheringLaunchCheckpoint()
{
    const FName Supply(TEXT("Supply"));
    const FName Core(TEXT("Core"));
    auto Launch = MakeRescueCheckpoint();
    Launch.MissionId = TEXT("ResourceGathering.Weapon");
    Launch.DestinationMap = FSoftObjectPath(TEXT("/Game/Maps/TestMaps/ResourceGathering.ResourceGathering"));
    Launch.RunType = EGirlSaviorExpeditionResultRunType::ResourceGathering;
    Launch.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches;
    Launch.Objective.ObjectiveId = TEXT("ResourceGathering.OpenMarkedCaches");
    Launch.Objective.CurrentCount = 0;
    Launch.Objective.TargetCount = 2;
    Launch.Loot.MissionId = Launch.MissionId;
    Launch.ResourceGatheringEarlyTargetCacheId = TEXT("Early");
    Launch.ResourceGatheringSharedTargetCacheId = TEXT("Shared");
    Launch.ResourceGatheringFinalCacheId = TEXT("Final");
    Launch.ResourceGatheringFinalGateId = TEXT("FinalGate");
    Launch.Loot.Caches.Add(Launch.ResourceGatheringEarlyTargetCacheId).ResolvedAwards = {{Supply, 2}};
    Launch.Loot.Caches.Add(Launch.ResourceGatheringSharedTargetCacheId).ResolvedAwards = {{Core, 1}};
    Launch.Loot.Caches.Add(Launch.ResourceGatheringFinalCacheId).ResolvedAwards = {{Core, 3}};
    Launch.Route.Rooms[0].ActiveOpeningIds = {TEXT("TowardsFinal")};
    auto& FinalRoom = Launch.Route.Rooms.AddDefaulted_GetRef();
    FinalRoom.RoomId = TEXT("FinalRoom");
    FinalRoom.ActiveOpeningIds = {TEXT("TowardsShared")};
    auto& Gate = Launch.Route.Connections.AddDefaulted_GetRef();
    Gate.ConnectionId = Launch.ResourceGatheringFinalGateId;
    Gate.First = {Launch.Route.Rooms[0].RoomId, TEXT("TowardsFinal")};
    Gate.Second = {FinalRoom.RoomId, TEXT("TowardsShared")};
    Gate.InsertKind = EGirlSaviorRoomInsert::Gate;
    Gate.GatePurpose = EGirlSaviorExpeditionGatePurpose::Objective;
    return Launch;
}

FGirlSaviorExpeditionCheckpoint MakeGatheringCompletedCheckpoint(const FGirlSaviorExpeditionCheckpoint& Launch)
{
    const FName Supply(TEXT("Supply"));
    const FName Core(TEXT("Core"));
    auto Completed = Launch;
    Completed.OperationId = FGuid::NewGuid();
    Completed.Trigger = EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted;
    Completed.Objective.CurrentCount = 2;
    Completed.Objective.bCompleted = true;
    Completed.Route.Connections[0].bGateOpen = true;
    Completed.ResourceGatheringObjectiveAwards = {{Core, 1}};
    Completed.Loot.AppliedResourceGatheringObjectiveId = Completed.Objective.ObjectiveId;
    Completed.Loot.Caches.FindChecked(Completed.ResourceGatheringEarlyTargetCacheId).bOpened = true;
    Completed.Loot.Caches.FindChecked(Completed.ResourceGatheringSharedTargetCacheId).bOpened = true;
    Completed.Loot.Bag.MaterialCounts.Add(Supply, 2);
    Completed.Loot.Bag.MaterialCounts.Add(Core, 2);
    Completed.Experience.EarnedExperience.ObjectiveExperience = Completed.Experience.Rules.ExperiencePerObjective;
    return Completed;
}

FGirlSaviorExpeditionSettlementRequest MakeGatheringResult(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    EGirlSaviorExpeditionEnding Ending)
{
    FGirlSaviorExpeditionSettlementRequest Terminal;
    Terminal.RunId = Checkpoint.RunId;
    Terminal.MissionId = Checkpoint.MissionId;
    Terminal.MissionName = FText::AsCultureInvariant(TEXT("Resource gathering"));
    Terminal.RunType = Checkpoint.RunType;
    Terminal.Ending = Ending;
    Terminal.Objective = Checkpoint.Objective;
    Terminal.Experience = Checkpoint.Experience;
    for (const auto& Entry : Checkpoint.Loot.Bag.MaterialCounts)
    {
        auto& Row = Terminal.BagRows.AddDefaulted_GetRef();
        Row.MaterialId = Entry.Key;
        Row.OriginalCount = Entry.Value;
        Row.DisplayName = FText::AsCultureInvariant(Entry.Key.ToString());
    }
    return Terminal;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRequestSettlementTest,
    "GirlSavior.Save.Campaign.PersonalRequests.Settlement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRequestSettlementTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    using EEnding = EGirlSaviorExpeditionEnding;
    using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;
    using namespace GirlSavior::CampaignStorage;
    using namespace GirlSavior::Story;
    FCampaignSaveFixture Fixture;
    const TSet<FName> Materials{TEXT("Supply"), TEXT("Core")};
    FBank Seed;
    Seed.CampaignId = FGuid::NewGuid();
    Seed.Generation = 1;
    Seed.State.RescuedHeroineIds.Add(LioraHeroineId);
    for (const FName SceneId : {LioraIntroductionSceneId, LioraRequestSceneId})
    {
        FGirlSaviorStoryCheckpoint Point;
        Point.SceneId = SceneId;
        Point.CurrentLineId = TEXT("Complete");
        Point.bLioraRescued = true;
        Seed.State.Story.Completions.Add({Point, {}});
    }
    if (!TestTrue(TEXT("Encode accepted request fixture"), EncodeCampaignBank(Seed)))
    {
        return false;
    }
    Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, 'A'), Seed.Bytes);
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open accepted request"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }

    for (const EEnding Ending : {EEnding::Defeated, EEnding::EarlyExit})
    {
        auto Launch = MakeGatheringLaunchCheckpoint();
        Launch.Launch.PersonalRequestId = LioraCopperRingId;
        if (!TestEqual(TEXT("Start fresh selected Gathering"),
            Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, Seed.CampaignId, Campaign->GetGeneration(), Launch, Error),
            ECommit::Applied))
        {
            return false;
        }
        auto Carried = Launch;
        Carried.OperationId = FGuid::NewGuid();
        Carried.Trigger = ETrigger::PersonalRequestItemCollected;
        Carried.Marker.MarkerId = GirlSavior::ExpeditionRequests::LioraCopperRingSourceId;
        const auto RingFind = GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Launch.RunId);
        Carried.Loot.Bag.IndividualFinds.Add(RingFind);
        auto UnpurchasedRank = Carried;
        UnpurchasedRank.SupportSlots.SetNum(FGirlSaviorSupportLoadout::SlotCount);
        UnpurchasedRank.SupportSlots[0].HeroineId = LioraHeroineId;
        UnpurchasedRank.SupportSlots[0].ActiveAbilityId = TEXT("Liora.ChainLightning");
        UnpurchasedRank.SupportSlots[0].PassiveAbilityId = TEXT("Liora.StaticTrace");
        UnpurchasedRank.SupportSlots[0].ActiveRank = 3;
        TestTrue(TEXT("Support rank III is structurally representable"), UnpurchasedRank.IsStructurallyValid());
        TestEqual(TEXT("An unpurchased support rank cannot enter the verified checkpoint"),
            Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, Seed.CampaignId, Campaign->GetGeneration(),
                UnpurchasedRank, Error), ECommit::Rejected);
        auto Terminal = MakeGatheringResult(Carried, Ending);
        auto& Row = Terminal.BagRows.AddDefaulted_GetRef();
        Row.Find = RingFind;
        Row.DisplayName = FText::AsCultureInvariant(TEXT("Copper ring"));
        TestEqual(TEXT("Reject a ring without a committed pickup"),
            Campaign->TryCommitExpeditionResult(*Fixture.Table, Seed.CampaignId, Terminal, Materials, Error), ECommit::Rejected);
        if (!TestEqual(TEXT("Commit one ring before the main objective"),
            Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, Seed.CampaignId, Campaign->GetGeneration(), Carried, Error),
            ECommit::Applied))
        {
            return false;
        }
        Campaign = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Cold open the pickup"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
        {
            return false;
        }
        const auto* Active = Campaign->GetCommittedCampaignState()->GetActiveExpeditionCheckpoint();
        TestTrue(TEXT("The exact carried ring survives restart"), Active && Active->Loot.Bag.IndividualFinds.Contains(RingFind));
        TestEqual(TEXT("Terminal result keeps the verified find in the original bag"),
            Campaign->TryCommitExpeditionResult(*Fixture.Table, Seed.CampaignId, MakeGatheringResult(Carried, Ending),
                Materials, Error), ECommit::Rejected);
        TestEqual(TEXT("Settle the request run"),
            Campaign->TryCommitExpeditionResult(*Fixture.Table, Seed.CampaignId, Terminal, Materials, Error), ECommit::Applied);
        TestEqual(TEXT("Exact settlement retry does not credit a second ring"),
            Campaign->TryCommitExpeditionResult(*Fixture.Table, Seed.CampaignId, Terminal, Materials, Error), ECommit::AlreadyApplied);
        TestEqual(TEXT("Ring credit follows extraction, independently of main objective"),
            Campaign->GetCommittedCampaignState()->Warehouse.FindRef(LioraCopperRingId), Ending == EEnding::EarlyExit ? 1 : 0);
        TestEqual(TEXT("Acknowledge terminal result"),
            Campaign->TryAcknowledgeExpeditionResult(*Fixture.Table, Seed.CampaignId, Launch.RunId, Error), ECommit::Applied);
    }
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Cold open delivered ring"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TestTrue(TEXT("Delivered ring enables handover"), CanStartLioraStoryScene(*Campaign->GetCommittedCampaignState(),
        LioraHandoverSceneId));
    TestFalse(TEXT("Delivered ring prevents another search"), CanSearchForLioraCopperRing(*Campaign->GetCommittedCampaignState()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGatheringCampaignTransactionTest,
    "GirlSavior.Expeditions.ResourceGathering.Persistence.CampaignTransaction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGatheringCampaignTransactionTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open a new campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }

    const FName Supply(TEXT("Supply"));
    const FName Core(TEXT("Core"));
    const TSet<FName> Materials{Supply, Core};
    const auto Launch = MakeGatheringLaunchCheckpoint();
    const FGuid CampaignId = Campaign->GetCampaignId();
    if (!TestEqual(TEXT("Persist the gathering launch checkpoint"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Launch, Error), ECommit::Applied))
    {
        return false;
    }

    const auto Completed = MakeGatheringCompletedCheckpoint(Launch);
    auto Terminal = MakeGatheringResult(Completed, EGirlSaviorExpeditionEnding::FinalExit);
    TestEqual(TEXT("A terminal result cannot finish the gathering objective"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Terminal, Materials, Error), ECommit::Rejected);
    auto RetitledDraw = Completed;
    ++RetitledDraw.Loot.Caches.FindChecked(RetitledDraw.ResourceGatheringFinalCacheId).ResolvedAwards[0].Count;
    TestEqual(TEXT("An advance cannot replace the saved optional chest draw"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, RetitledDraw, Error), ECommit::Rejected);

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Completion write can fail without advancing"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Completed, Error), ECommit::FailedUnchanged);
    auto* Saved = GetCommittedCheckpoint(*Campaign);
    TestTrue(TEXT("Unchanged write exposes neither loot nor XP nor gate"),
        Saved && Saved->MatchesIntent(Launch) && Campaign->GetGeneration() == 1);
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("Completion write with lost readback is uncertain"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Completed, Error), ECommit::Uncertain);
    Saved = GetCommittedCheckpoint(*Campaign);
    TestTrue(TEXT("Uncertain write keeps the complete prior checkpoint visible"),
        Saved && Saved->MatchesIntent(Launch) && Campaign->GetGeneration() == 1);
    const int32 WritesAfterFault = Fixture.Banks->WriteAttempts;
    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;

    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen the completed write"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    Saved = GetCommittedCheckpoint(*Reopened);
    TestTrue(TEXT("Restart reads loot, goal, XP and gate as one complete candidate"),
        Saved && Saved->MatchesIntent(Completed) && Reopened->GetGeneration() == 2);
    TestEqual(TEXT("Exact retry verifies the same candidate"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Completed, Error), ECommit::Applied);
    TestEqual(TEXT("A further completion retry is already applied"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, Completed, Error), ECommit::AlreadyApplied);
    TestEqual(TEXT("Readback and retries write no additional bank"), Fixture.Banks->WriteAttempts, WritesAfterFault);
    TestTrue(TEXT("The verified completion has not credited the warehouse"),
        Campaign->GetCommittedCampaignState()->Warehouse.IsEmpty());

    Terminal.Ending = EGirlSaviorExpeditionEnding::Defeated;
    if (!TestEqual(TEXT("Defeat settles the previously verified completion"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Terminal, Materials, Error), ECommit::Applied))
    {
        return false;
    }
    TestEqual(TEXT("The exact terminal retry is already applied"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Terminal, Materials, Error), ECommit::AlreadyApplied);
    Terminal.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    TestEqual(TEXT("A later exit cannot replace the recorded defeat"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Terminal, Materials, Error), ECommit::Rejected);
    auto* Settled = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen the settled campaign"), Settled->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto* State = Settled->GetCommittedCampaignState();
    const auto* Report = Settled->GetPendingExpeditionResult();
    TestTrue(TEXT("Defeat credits floor-half once and preserves verified objective XP and progress"),
        State && Report && !State->GetActiveExpeditionCheckpoint() && State->Warehouse.FindRef(Supply) == 1
        && State->Warehouse.FindRef(Core) == 1 && State->ExpeditionReceipts.Num() == 1 && Settled->GetGeneration() == 3
        && State->Progression.BankedExperience == Completed.Experience.Rules.ExperiencePerObjective
        && Report->Report.Request.Objective.CurrentCount == 2 && Report->Report.Request.Objective.bCompleted);

    FString ExportDirectory;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorGatheringV11FixtureDir="), ExportDirectory))
    {
        IFileManager::Get().MakeDirectory(*ExportDirectory, true);
        for (const TCHAR BankName : {TEXT('A'), TEXT('B')})
        {
            const FString Slot = Fixture.SlotName(false, BankName);
            TestTrue(TEXT("Export an original v11 campaign bank for the older-reader check"),
                FFileHelper::SaveArrayToFile(Fixture.Banks->BytesBySlot.FindChecked(Slot),
                    *FPaths::Combine(ExportDirectory, Slot + TEXT(".sav"))));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorQualifyingExpeditionTest,
    "GirlSavior.Save.Campaign.Relationships.QualifyingExpedition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorQualifyingExpeditionTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    using EEnding = EGirlSaviorExpeditionEnding;
    using namespace GirlSavior::CampaignStorage;
    using namespace GirlSavior::Story;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Open the campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }

    const FGuid CampaignId = Campaign->GetCampaignId();
    const FName Supply(TEXT("Supply"));
    const FName Core(TEXT("Core"));
    const TSet<FName> Materials{Supply, Core};
    const auto SaveCheckpoint = [&](const FGirlSaviorExpeditionCheckpoint& Checkpoint)
    {
        return Campaign->TryCommitExpeditionCheckpoint(
            *Fixture.Table, CampaignId, Campaign->GetGeneration(), Checkpoint, Error);
    };
    const auto StartGathering = [&](FGirlSaviorExpeditionCheckpoint& Launch)
    {
        Launch = MakeGatheringLaunchCheckpoint();
        Launch.SupportSlots.SetNum(2);
        Launch.Experience.StartingExperience = Campaign->GetCommittedCampaignState()->Progression.BankedExperience;
        return TestEqual(TEXT("Verify the Gathering launch checkpoint"), SaveCheckpoint(Launch), ECommit::Applied);
    };
    const auto Settle = [&](const FGirlSaviorExpeditionSettlementRequest& Request)
    {
        return Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, Materials, Error);
    };
    const auto Acknowledge = [&](const FGirlSaviorExpeditionSettlementRequest& Request)
    {
        return TestEqual(TEXT("Acknowledge the terminal report"),
            Campaign->TryAcknowledgeExpeditionResult(*Fixture.Table, CampaignId, Request.RunId, Error), ECommit::Applied);
    };
    const auto QualifyingRunId = [&] { return Campaign->GetCommittedCampaignState()->Story.LioraClosenessQualifyingRunId; };

    FGirlSaviorExpeditionCheckpoint Launch;
    if (!StartGathering(Launch))
    {
        return false;
    }
    const auto EarlierCompletion = MakeGatheringCompletedCheckpoint(Launch);
    const auto EarlierResult = MakeGatheringResult(EarlierCompletion, EEnding::FinalExit);
    if (!TestEqual(TEXT("Verify the pre-trust Gathering objective"), SaveCheckpoint(EarlierCompletion), ECommit::Applied)
        || !TestEqual(TEXT("Settle the completed Gathering before trust"), Settle(EarlierResult), ECommit::Applied))
    {
        return false;
    }
    TestFalse(TEXT("The completed pre-trust run does not qualify"), QualifyingRunId().IsValid());
    TestEqual(TEXT("The old result replays while pending"), Settle(EarlierResult), ECommit::AlreadyApplied);
    if (!Acknowledge(EarlierResult))
    {
        return false;
    }

    // Load valid story completions while retaining the actual pre-trust settlement receipt.
    FBank TrustedCamp;
    TrustedCamp.CampaignId = CampaignId;
    TrustedCamp.Generation = Campaign->GetGeneration() + 1;
    TrustedCamp.State = *Campaign->GetCommittedCampaignState();
    TrustedCamp.State.RescuedHeroineIds.Add(LioraHeroineId);
    for (const FName SceneId : {LioraIntroductionSceneId, LioraTrustSceneId})
    {
        auto& Completion = TrustedCamp.State.Story.Completions.AddDefaulted_GetRef();
        Completion.TerminalPosition.SceneId = SceneId;
        Completion.TerminalPosition.CurrentLineId = FName(*FString::Printf(TEXT("%s_Liora_D01"), *SceneId.ToString()));
        Completion.TerminalPosition.bLioraRescued = true;
        Completion.ReadLineIds.Add(Completion.TerminalPosition.CurrentLineId);
        TrustedCamp.State.Story.MergeReadLines(SceneId, Completion.ReadLineIds);
    }
    if (!TestTrue(TEXT("Encode the Camp bank with completed introduction and trust"), EncodeCampaignBank(TrustedCamp)))
    {
        return false;
    }
    Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, TEXT('A')), MoveTemp(TrustedCamp.Bytes));
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen the campaign after trust"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready)
        || !TestTrue(TEXT("The reopened campaign has the trust completion"),
            Campaign->GetCommittedCampaignState()->Story.HasCompletedScene(LioraTrustSceneId)))
    {
        return false;
    }
    const int64 TrustGeneration = Campaign->GetGeneration();
    TestEqual(TEXT("The old completed result replays after trust"), Settle(EarlierResult), ECommit::AlreadyApplied);
    TestFalse(TEXT("The old receipt cannot qualify after trust"), QualifyingRunId().IsValid());
    TestEqual(TEXT("The replay does not write a bank"), Campaign->GetGeneration(), TrustGeneration);

    const auto UnmanagedResult = MakeHuntResult();
    if (!TestEqual(TEXT("The legacy-compatible Hunt can settle without an active checkpoint"),
        Settle(UnmanagedResult), ECommit::Applied))
    {
        return false;
    }
    TestFalse(TEXT("A completed result without a verified checkpoint cannot qualify"), QualifyingRunId().IsValid());
    if (!Acknowledge(UnmanagedResult))
    {
        return false;
    }

    for (const EEnding Ending : {EEnding::EarlyExit, EEnding::Defeated})
    {
        if (!StartGathering(Launch))
        {
            return false;
        }
        const auto Incomplete = MakeGatheringResult(Launch, Ending);
        if (!TestEqual(TEXT("Settle a later Gathering with its objective incomplete"), Settle(Incomplete), ECommit::Applied))
        {
            return false;
        }
        TestFalse(TEXT("An unfinished main objective does not qualify"), QualifyingRunId().IsValid());
        if (!Acknowledge(Incomplete))
        {
            return false;
        }
    }

    if (!StartGathering(Launch))
    {
        return false;
    }
    const auto Completed = MakeGatheringCompletedCheckpoint(Launch);
    const auto Defeat = MakeGatheringResult(Completed, EEnding::Defeated);
    TestEqual(TEXT("A terminal report cannot bypass the saved Gathering objective"), Settle(Defeat), ECommit::Rejected);
    if (!TestEqual(TEXT("Commit the completed Gathering checkpoint"), SaveCheckpoint(Completed), ECommit::Applied))
    {
        return false;
    }
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen the completed checkpoint"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto* SavedCheckpoint = GetCommittedCheckpoint(*Campaign);
    if (!TestTrue(TEXT("The matching completed checkpoint resumed"), SavedCheckpoint && SavedCheckpoint->MatchesIntent(Completed)))
    {
        return false;
    }
    TestTrue(TEXT("The completed run has both support slots unassigned"), SavedCheckpoint->SupportSlots.Num() == 2
        && SavedCheckpoint->SupportSlots[0].HeroineId.IsNone() && SavedCheckpoint->SupportSlots[1].HeroineId.IsNone());
    auto WrongRun = Defeat;
    WrongRun.RunId = FGuid::NewGuid();
    TestEqual(TEXT("A completed report from a different run cannot qualify"), Settle(WrongRun), ECommit::Rejected);
    const int64 BeforeDefeat = Campaign->GetGeneration();
    const int32 ReceiptsBeforeDefeat = Campaign->GetCommittedCampaignState()->ExpeditionReceipts.Num();
    const int32 SupplyBeforeDefeat = Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Supply);
    const int32 CoreBeforeDefeat = Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Core);
    const auto CheckUnpublished = [&]
    {
        TestEqual(TEXT("Unconfirmed defeat keeps the verified generation"), Campaign->GetGeneration(), BeforeDefeat);
        TestEqual(TEXT("Unconfirmed defeat adds no receipt"),
            Campaign->GetCommittedCampaignState()->ExpeditionReceipts.Num(), ReceiptsBeforeDefeat);
        TestFalse(TEXT("Unconfirmed defeat does not qualify"), QualifyingRunId().IsValid());
        TestNull(TEXT("Unconfirmed defeat adds no pending report"), Campaign->GetPendingExpeditionResult());
    };
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("A failed terminal write leaves the campaign unchanged"), Settle(Defeat), ECommit::FailedUnchanged);
    CheckUnpublished();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("A terminal write without readback is uncertain"), Settle(Defeat), ECommit::Uncertain);
    CheckUnpublished();

    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    const int32 WritesAfterFault = Fixture.Banks->WriteAttempts;
    if (!TestEqual(TEXT("Retry verifies the same completed defeat"), Settle(Defeat), ECommit::Applied))
    {
        return false;
    }
    TestEqual(TEXT("Verification does not write another bank"), Fixture.Banks->WriteAttempts, WritesAfterFault);
    TestEqual(TEXT("Completed defeat qualifies in its first verified generation"), QualifyingRunId(), Defeat.RunId);
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen with the terminal report unread"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto* Receipt = Campaign->GetPendingExpeditionResult();
    const auto* State = Campaign->GetCommittedCampaignState();
    TestTrue(TEXT("One bank contains the qualification and the completed defeat receipt"),
        Campaign->GetGeneration() == BeforeDefeat + 1 && QualifyingRunId() == Defeat.RunId
        && Receipt && Receipt->RunId == Defeat.RunId && Receipt->Report.Request.Objective.bCompleted
        && !State->GetActiveExpeditionCheckpoint() && State->ExpeditionReceipts.Num() == ReceiptsBeforeDefeat + 1);
    TestTrue(TEXT("Defeat credits the original floor-half materials and objective experience once"),
        State->Warehouse.FindRef(Supply) == SupplyBeforeDefeat + 1 && State->Warehouse.FindRef(Core) == CoreBeforeDefeat + 1
        && State->Progression.BankedExperience == Completed.Experience.StartingExperience
            + Completed.Experience.Rules.ExperiencePerObjective);
    TestFalse(TEXT("The unread report gates Camp story actions"), IsStoryCampReady(State));
    TestEqual(TEXT("The exact qualifying result replays after reopening"), Settle(Defeat), ECommit::AlreadyApplied);
    if (!Acknowledge(Defeat))
    {
        return false;
    }
    State = Campaign->GetCommittedCampaignState();
    TestTrue(TEXT("Acknowledgement preserves the qualifying run and enables the closeness scene"),
        QualifyingRunId() == Defeat.RunId && IsStoryCampReady(State) && CanStartLioraStoryScene(*State, LioraClosenessSceneId));
    if (!StartGathering(Launch))
    {
        return false;
    }
    const auto LaterCompletion = MakeGatheringCompletedCheckpoint(Launch);
    const auto LaterResult = MakeGatheringResult(LaterCompletion, EEnding::FinalExit);
    if (!TestEqual(TEXT("Verify another later completed objective"), SaveCheckpoint(LaterCompletion), ECommit::Applied)
        || !TestEqual(TEXT("Settle another later completed objective"), Settle(LaterResult), ECommit::Applied))
    {
        return false;
    }
    TestEqual(TEXT("Another qualifying result cannot replace the first run"), QualifyingRunId(), Defeat.RunId);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorReconnaissanceCampaignTransactionTest,
    "GirlSavior.Expeditions.Reconnaissance.Persistence.CampaignTransaction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorReconnaissanceCampaignTransactionTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    using EEnding = EGirlSaviorExpeditionEnding;
    using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;

    struct FEndingScenario
    {
        int32 LandmarkCount;
        EEnding Ending;
    };
    const FEndingScenario Scenarios[] = {
        {0, EEnding::EarlyExit},
        {0, EEnding::Defeated},
        {1, EEnding::EarlyExit},
        {1, EEnding::Defeated},
        {2, EEnding::EarlyExit},
        {2, EEnding::FinalExit},
        {2, EEnding::Defeated}
    };
    const FName Supply(TEXT("Supply"));
    const TSet<FName> Materials{Supply};

    for (const auto& Scenario : Scenarios)
    {
        FCampaignSaveFixture Fixture;
        FText Error;
        using namespace GirlSavior::CampaignStorage;
        const auto* TableOffer = GirlSavior::CampConstruction::FindCampConstructionOffer(EGirlSaviorCampBuilding::ExpeditionTable);
        FBank TableTwoBank;
        TableTwoBank.CampaignId = FGuid::NewGuid();
        TableTwoBank.Generation = 1;
        TableTwoBank.State.CampBuildings.ExpeditionTableLevel = TableOffer->TargetLevel;
        TableTwoBank.State.CampConstructionPurchaseReceipts.Add({TableTwoBank.CampaignId, FGuid::NewGuid(),
            TableOffer->Building, TableOffer->RequiredCurrentLevel, TableOffer->TargetLevel, TableOffer->Cost});
        if (!TestTrue(TEXT("Seed the verified Table II prerequisite"), EncodeCampaignBank(TableTwoBank)))
        {
            return false;
        }
        Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, TEXT('A')), MoveTemp(TableTwoBank.Bytes));
        auto* Campaign = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Open a new campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
        {
            return false;
        }

        auto Launch = MakeRescueCheckpoint();
        Launch.MissionId = TEXT("Reconnaissance.Ash");
        Launch.RunType = EGirlSaviorExpeditionResultRunType::Reconnaissance;
        Launch.Reconnaissance.TargetRegionId = TEXT("Ash");
        Launch.Reconnaissance.ObjectiveId = TEXT("Survey.Ash");
        Launch.Reconnaissance.FirstLandmarkId = TEXT("Survey.First");
        Launch.Reconnaissance.SecondLandmarkId = TEXT("Survey.Second");
        Launch.Reconnaissance.MapFindInstanceId = TEXT("Survey.Map");
        Launch.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks;
        Launch.Objective.ObjectiveId = Launch.Reconnaissance.ObjectiveId;
        Launch.Objective.CurrentCount = 0;
        Launch.Objective.TargetCount = 2;
        Launch.Marker.MarkerId = TEXT("Start");
        Launch.Loot.MissionId = Launch.MissionId;
        Launch.ReconnaissanceFinalGateId = TEXT("FinalGate");
        Launch.Route.Rooms[0].ActiveOpeningIds = {TEXT("TowardsFinal")};
        auto& FinalRoom = Launch.Route.Rooms.AddDefaulted_GetRef();
        FinalRoom.RoomId = TEXT("FinalRoom");
        FinalRoom.ActiveOpeningIds = {TEXT("FromSurvey")};
        auto& Gate = Launch.Route.Connections.AddDefaulted_GetRef();
        Gate.ConnectionId = Launch.ReconnaissanceFinalGateId;
        Gate.First = {Launch.Route.Rooms[0].RoomId, TEXT("TowardsFinal")};
        Gate.Second = {FinalRoom.RoomId, TEXT("FromSurvey")};
        Gate.InsertKind = EGirlSaviorRoomInsert::Gate;
        Gate.GatePurpose = EGirlSaviorExpeditionGatePurpose::Objective;

        const FGuid CampaignId = Campaign->GetCampaignId();
        const auto CommitCheckpoint = [&](const FGirlSaviorExpeditionCheckpoint& Candidate)
        {
            return Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, Campaign->GetGeneration(),
                Candidate, Error);
        };
        if (!TestEqual(TEXT("Persist the closed gate and empty survey"), CommitCheckpoint(Launch), ECommit::Applied))
        {
            AddError(Error.ToString());
            return false;
        }

        auto FirstLandmark = Launch;
        FirstLandmark.OperationId = FGuid::NewGuid();
        FirstLandmark.Trigger = ETrigger::ReconnaissanceLandmarkActivated;
        FirstLandmark.Marker.MarkerId = Launch.Reconnaissance.FirstLandmarkId;
        FirstLandmark.Objective.CurrentCount = 1;
        auto Completed = FirstLandmark;
        Completed.OperationId = FGuid::NewGuid();
        Completed.Trigger = ETrigger::ObjectiveCompleted;
        Completed.Marker.MarkerId = Launch.Reconnaissance.SecondLandmarkId;
        Completed.Objective.CurrentCount = 2;
        Completed.Objective.bCompleted = true;
        Completed.Route.Connections[0].bGateOpen = true;
        const auto MapFind = Launch.Reconnaissance.MakeRegionMapFind(Launch.RunId);
        Completed.Loot.Bag.IndividualFinds.Add(MapFind);
        Completed.Experience.EarnedExperience.ObjectiveExperience = Completed.Experience.Rules.ExperiencePerObjective;

        const int32 WritesAfterLaunch = Fixture.Banks->WriteAttempts;
        TestEqual(TEXT("The complete snapshot cannot skip the first landmark"), CommitCheckpoint(Completed), ECommit::Rejected);
        auto WrongFirstLandmark = FirstLandmark;
        WrongFirstLandmark.Marker.MarkerId = Launch.Reconnaissance.SecondLandmarkId;
        TestEqual(TEXT("The first landmark is tied to its marker"), CommitCheckpoint(WrongFirstLandmark), ECommit::Rejected);
        TestEqual(TEXT("Rejected checkpoints leave both banks untouched"), Fixture.Banks->WriteAttempts, WritesAfterLaunch);
        if (Scenario.LandmarkCount >= 1
            && !TestEqual(TEXT("Persist the first landmark without a map"), CommitCheckpoint(FirstLandmark), ECommit::Applied))
        {
            return false;
        }
        if (Scenario.LandmarkCount == 2)
        {
            auto WrongMap = Completed;
            WrongMap.Loot.Bag.IndividualFinds[0].FindInstanceId = FGuid::NewGuid();
            TestEqual(TEXT("A different map instance cannot close the survey"), CommitCheckpoint(WrongMap), ECommit::Rejected);
            Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
            TestEqual(TEXT("An unchanged write keeps the first landmark verified"),
                CommitCheckpoint(Completed), ECommit::FailedUnchanged);
            const auto* Saved = GetCommittedCheckpoint(*Campaign);
            TestTrue(TEXT("A failed completion keeps the gate closed and the bag empty"),
                Saved && Saved->MatchesIntent(FirstLandmark));
            const int32 WritesAfterUnchanged = Fixture.Banks->WriteAttempts;
            Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
            TestEqual(TEXT("An unreadable completion write stays uncertain"), CommitCheckpoint(Completed), ECommit::Uncertain);
            Saved = GetCommittedCheckpoint(*Campaign);
            TestTrue(TEXT("Uncertain completion publishes neither checkpoint, map, gate nor XP"),
                Saved && Saved->MatchesIntent(FirstLandmark) && Campaign->HasUncertainWrite());
            Fixture.Banks->UnavailableSlots.Reset();
            Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
            if (!TestEqual(TEXT("Retry verifies the installed completed survey"), CommitCheckpoint(Completed), ECommit::Applied))
            {
                return false;
            }
            TestEqual(TEXT("Repeating a verified completion is idempotent"), CommitCheckpoint(Completed), ECommit::AlreadyApplied);
            TestEqual(TEXT("Completion reconciliation needs only the one successful write"),
                Fixture.Banks->WriteAttempts, WritesAfterUnchanged + 1);
        }

        auto LaterEntry = Completed;
        if (Scenario.Ending == EEnding::FinalExit)
        {
            LaterEntry.OperationId = FGuid::NewGuid();
            LaterEntry.Trigger = ETrigger::FirstRoomEntry;
            auto& ArrivalRoom = LaterEntry.Route.Rooms[1];
            ArrivalRoom.bVisited = true;
            ArrivalRoom.bEntryCheckpointHandled = true;
            LaterEntry.Marker.RoomId = ArrivalRoom.RoomId;
            LaterEntry.Marker.MarkerId = TEXT("FinalRoom.Entry");
            LaterEntry.Marker.DisplayLabelKey = TEXT("FinalRoom");
            LaterEntry.Marker.ConnectionId = LaterEntry.ReconnaissanceFinalGateId;
            LaterEntry.Marker.OpeningId = ArrivalRoom.ActiveOpeningIds[0];
            auto ChangedEntry = LaterEntry;
            ChangedEntry.Reconnaissance.FirstLandmarkId = TEXT("Survey.OtherFirst");
            TestEqual(TEXT("An arrival checkpoint cannot replace a verified landmark"),
                CommitCheckpoint(ChangedEntry), ECommit::Rejected);
            if (!TestEqual(TEXT("A later room entry retains the map and completed survey"),
                CommitCheckpoint(LaterEntry), ECommit::Applied))
            {
                return false;
            }
        }

        Campaign = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Reopen from the written checkpoint banks"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
        {
            return false;
        }
        const auto& ExpectedCheckpoint = Scenario.LandmarkCount == 2 ? LaterEntry
            : (Scenario.LandmarkCount == 1 ? FirstLandmark : Launch);
        const auto* Saved = GetCommittedCheckpoint(*Campaign);
        if (!TestTrue(TEXT("Reopening retains the survey proof, trigger, gate, bag and experience"),
            Saved && Saved->MatchesIntent(ExpectedCheckpoint)))
        {
            return false;
        }
        TestTrue(TEXT("The verified checkpoint does not itself open a region"),
            Campaign->GetCommittedCampaignState()->UnlockedRegionIds.IsEmpty());
        if (Scenario.Ending == EEnding::FinalExit)
        {
            using namespace GirlSavior::CampaignStorage;
            auto CheckpointBytes = Fixture.Banks->BytesBySlot.FindChecked(Fixture.SlotName(false, TEXT('B')));
            auto Current = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, CheckpointBytes});
            if (Current.Generation != Campaign->GetGeneration())
            {
                CheckpointBytes = Fixture.Banks->BytesBySlot.FindChecked(Fixture.SlotName(false, TEXT('A')));
                Current = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, CheckpointBytes});
            }
            TestTrue(TEXT("The newest bank uses the current schema and preserves the completed checkpoint"),
                Current.Status == EBankStatus::Valid && Current.Generation == Campaign->GetGeneration()
                && Current.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion);
            SetEnvelopeSchema(CheckpointBytes, 12);
            TestTrue(TEXT("A Reconnaissance checkpoint is invalid under a v12 envelope"),
                DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(CheckpointBytes)}).Status == EBankStatus::Damaged);
        }

        FGirlSaviorExpeditionSettlementRequest Terminal;
        Terminal.RunId = Launch.RunId;
        Terminal.MissionId = Launch.MissionId;
        Terminal.MissionName = FText::AsCultureInvariant(TEXT("Ash reconnaissance"));
        Terminal.RunType = Launch.RunType;
        Terminal.Ending = Scenario.Ending;
        Terminal.Objective = Saved->Objective;
        Terminal.Experience = Saved->Experience;
        auto& MaterialRow = Terminal.BagRows.AddDefaulted_GetRef();
        MaterialRow.MaterialId = Supply;
        MaterialRow.OriginalCount = 3;
        MaterialRow.DisplayName = FText::AsCultureInvariant(TEXT("Supply"));
        if (Saved->Objective.bCompleted)
        {
            auto& FindRow = Terminal.BagRows.AddDefaulted_GetRef();
            FindRow.Find = MapFind;
            FindRow.DisplayName = FText::AsCultureInvariant(TEXT("Map of Ash"));
        }

        const auto CommitResult = [&](const FGirlSaviorExpeditionSettlementRequest& Candidate)
        {
            return Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Candidate, Materials, Error);
        };
        auto Invalid = Terminal;
        if (Saved->Objective.bCompleted)
        {
            Invalid.BagRows.Last().Find.SourceId = Launch.Reconnaissance.FirstLandmarkId;
        }
        else
        {
            Invalid.Ending = EEnding::FinalExit;
        }
        TestEqual(TEXT("Settlement rejects an unverified find or premature final exit"), CommitResult(Invalid), ECommit::Rejected);
        const int32 WritesBeforeSettlement = Fixture.Banks->WriteAttempts;
        Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
        TestEqual(TEXT("Unreadable settlement remains uncertain"), CommitResult(Terminal), ECommit::Uncertain);
        TestNull(TEXT("Uncertain settlement publishes no result"), Campaign->GetPendingExpeditionResult());
        TestTrue(TEXT("Uncertain settlement keeps the checkpoint and grants no region or materials"),
            GetCommittedCheckpoint(*Campaign) && Campaign->GetCommittedCampaignState()->UnlockedRegionIds.IsEmpty()
            && Campaign->GetCommittedCampaignState()->Warehouse.IsEmpty());
        Fixture.Banks->UnavailableSlots.Reset();
        Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
        if (!TestEqual(TEXT("Exact retry verifies the installed settlement"), CommitResult(Terminal), ECommit::Applied))
        {
            return false;
        }
        TestEqual(TEXT("Exact settlement replay is idempotent while the result is pending"),
            CommitResult(Terminal), ECommit::AlreadyApplied);
        TestEqual(TEXT("Settlement reconciliation does not write twice"),
            Fixture.Banks->WriteAttempts, WritesBeforeSettlement + 1);

        Campaign = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Reopen the settled campaign"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
        {
            return false;
        }
        const auto* State = Campaign->GetCommittedCampaignState();
        const auto* Receipt = Campaign->GetPendingExpeditionResult();
        if (!TestNotNull(TEXT("The settled result is pending"), Receipt))
        {
            return false;
        }
        if (Scenario.LandmarkCount == 0)
        {
            using namespace GirlSavior::CampaignStorage;
            FBank Report;
            Report.CampaignId = CampaignId;
            Report.Generation = Campaign->GetGeneration();
            Report.State = *State;
            Report.State.CampBuildings = {};
            Report.State.CampConstructionPurchaseReceipts.Reset();
            if (!TestTrue(TEXT("Encode a report before testing legacy migration"), EncodeCampaignBank(Report)))
            {
                return false;
            }
            SetEnvelopeSchema(Report.Bytes, 1);
            TestEqual(TEXT("Schema 1 rejects a survey result before stripping the report"),
                DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Report.Bytes)}).Status, EBankStatus::Damaged);
        }
        const bool bCompleted = Scenario.LandmarkCount == 2;
        const bool bDefeated = Scenario.Ending == EEnding::Defeated;
        const FName ExpectedRegion = bCompleted && !bDefeated ? Launch.Reconnaissance.TargetRegionId : NAME_None;
        const auto& Report = Receipt->Report;
        TestTrue(TEXT("The verified end clears the checkpoint and preserves survey progress and XP"),
            !State->GetActiveExpeditionCheckpoint() && Report.Request.Objective == ExpectedCheckpoint.Objective
            && State->Progression.BankedExperience == Terminal.Experience.EarnedExperience.ObjectiveExperience);
        TestEqual(TEXT("Ordinary materials obey the existing extraction and defeat rules"),
            State->Warehouse.FindRef(Supply), bDefeated ? 1 : 3);
        TestEqual(TEXT("The result identifies the delivered region"), Report.NewlyUnlockedRegionId, ExpectedRegion);
        const TArray<FName> ExpectedUnlocks = ExpectedRegion.IsNone() ? TArray<FName>{} : TArray<FName>{ExpectedRegion};
        TestTrue(TEXT("Only a delivered map opens its region"), State->UnlockedRegionIds == ExpectedUnlocks);
        const int32 FindIndex = Report.Request.BagRows.IndexOfByPredicate([](const auto& Row) { return Row.MaterialId.IsNone(); });
        if (bCompleted)
        {
            TestTrue(TEXT("The receipt preserves exact map identity and its delivery or loss"),
                Report.Request.BagRows.IsValidIndex(FindIndex) && Report.RowResults.IsValidIndex(FindIndex)
                && Report.Request.BagRows[FindIndex].Find == MapFind
                && Report.RowResults[FindIndex].bFindDelivered == !bDefeated
                && Report.RowResults[FindIndex].bFindLost == bDefeated);
        }
        else
        {
            TestEqual(TEXT("An incomplete survey has no map receipt"), FindIndex, INDEX_NONE);
        }
        if (!TestEqual(TEXT("Acknowledge the survey result"), Campaign->TryAcknowledgeExpeditionResult(
            *Fixture.Table, CampaignId, Terminal.RunId, Error), ECommit::Applied))
        {
            return false;
        }
        const int32 WritesAfterAcknowledgement = Fixture.Banks->WriteAttempts;
        TestEqual(TEXT("Exact replay remains idempotent after acknowledgment"), CommitResult(Terminal), ECommit::AlreadyApplied);
        Invalid = Terminal;
        ++Invalid.BagRows[0].OriginalCount;
        TestEqual(TEXT("A conflicting replay is rejected after acknowledgment"), CommitResult(Invalid), ECommit::Rejected);
        TestEqual(TEXT("Both replays leave storage untouched"), Fixture.Banks->WriteAttempts, WritesAfterAcknowledgement);
        if (Scenario.Ending == EEnding::FinalExit)
        {
            using GirlSavior::CampaignStorage::RecentOrdinaryReports;
            auto LaterHunt = MakeHuntResult();
            LaterHunt.Ending = EEnding::EarlyExit;
            LaterHunt.Objective.CurrentCount = 0;
            LaterHunt.Objective.bCompleted = false;
            for (int32 Index = 0; Index < RecentOrdinaryReports; ++Index)
            {
                LaterHunt.RunId = FGuid::NewGuid();
                if (!TestEqual(TEXT("Settle a later run to age the full receipt"), CommitResult(LaterHunt), ECommit::Applied)
                    || !TestEqual(TEXT("Acknowledge the later run"), Campaign->TryAcknowledgeExpeditionResult(
                        *Fixture.Table, CampaignId, LaterHunt.RunId, Error), ECommit::Applied))
                {
                    return false;
                }
            }
            Campaign = Fixture.NewCampaign();
            if (!TestEqual(TEXT("Reopen after Reconnaissance history compacts"),
                Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
            {
                return false;
            }
            const auto* Compacted = Campaign->GetCommittedCampaignState();
            TestTrue(TEXT("The delivered region survives compaction of its full receipt"),
                Compacted->UnlockedRegionIds == ExpectedUnlocks
                && !Compacted->ExpeditionReceipts.ContainsByPredicate([&Terminal](const auto& Entry)
                    { return Entry.RunId == Terminal.RunId; })
                && Compacted->ArchivedExpeditionIntentsV1.ContainsByPredicate([&Terminal](const auto& Entry)
                    { return Entry.RunId == Terminal.RunId; }));
            const int32 WritesAfterCompaction = Fixture.Banks->WriteAttempts;
            TestEqual(TEXT("Exact compacted replay remains idempotent"), CommitResult(Terminal), ECommit::AlreadyApplied);
            TestEqual(TEXT("Conflicting compacted replay is rejected"), CommitResult(Invalid), ECommit::Rejected);
            TestEqual(TEXT("Compacted replays leave storage untouched"), Fixture.Banks->WriteAttempts, WritesAfterCompaction);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointSettlementTest, "GirlSavior.Save.Campaign.Checkpoints.RescueAndSettlement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointSettlementTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Fresh campaign opens"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const FGuid CampaignId = Campaign->GetCampaignId();
    const auto Launch = MakeRescueCheckpoint();
    const FName AwardMaterial(TEXT("EchoThread"));
    constexpr int32 PriorCount = 10;
    constexpr int32 AwardCount = 4;
    constexpr int32 CompleteBagCount = PriorCount + AwardCount;
    auto PreRescue = MakePreRescueCheckpoint(Launch);
    PreRescue.Loot.Bag.MaterialCounts.Add(AwardMaterial, PriorCount);
    if (!TestEqual(TEXT("Persist the initial checkpoint"),
        Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 0, Launch, Error), ECommit::Applied)
        || !TestEqual(TEXT("Persist the portal checkpoint"),
            Campaign->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, 1, PreRescue, Error), ECommit::Applied))
    {
        return false;
    }
    FGirlSaviorRescueObjectiveReceipt Rescue;
    Rescue.RunId = Launch.RunId;
    Rescue.MissionId = Launch.MissionId;
    Rescue.HeroineId = Launch.Objective.ObjectiveId;
    Rescue.Awards.Add({AwardMaterial, AwardCount});

    auto Completed = PreRescue;
    Completed.OperationId = FGuid::NewGuid();
    Completed.Trigger = EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted;
    Completed.Objective.bCompleted = true;
    Completed.Experience.EarnedExperience.ObjectiveExperience = Completed.Experience.Rules.ExperiencePerObjective;
    Completed.Route.RescuePhase = EGirlSaviorExpeditionCheckpointRescuePhase::Evacuated;
    Completed.RescueObjectiveAwards = Rescue.Awards;
    Completed.Loot.AppliedRescueObjectiveId = Rescue.HeroineId;
    Completed.Loot.Bag.MaterialCounts.Add(AwardMaterial, CompleteBagCount);
    FGirlSaviorRescueObjectiveReceipt Verified;
    auto ConflictingAward = Rescue;
    ++ConflictingAward.Awards[0].Count;
    const int32 WritesBeforeRescue = Fixture.Banks->WriteAttempts;
    TestEqual(TEXT("Rescue receipt and frozen award batch must agree"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, CampaignId, 2, ConflictingAward, Completed, Verified, Error),
        ECommit::Rejected);
    auto MissingRescueReward = Completed;
    MissingRescueReward.Loot.Bag.MaterialCounts.Add(AwardMaterial, PriorCount);
    TestEqual(TEXT("An existing stack cannot be counted as the new rescue award"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, CampaignId, 2, Rescue, MissingRescueReward, Verified, Error),
        ECommit::Rejected);
    TestEqual(TEXT("An inconsistent rescue cannot write"), Fixture.Banks->WriteAttempts, WritesBeforeRescue);

    const auto BeforeRescue = Fixture.Banks->BytesBySlot;
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Failed rescue write retains the portal checkpoint"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, CampaignId, 2, Rescue, Completed, Verified, Error),
        ECommit::FailedUnchanged);
    const auto* Checkpoint = GetCommittedCheckpoint(*Campaign);
    TestTrue(TEXT("No ownership, receipt, or completed checkpoint was published"),
        Checkpoint && Checkpoint->OperationId == PreRescue.OperationId && Campaign->GetGeneration() == 2
        && Campaign->GetCommittedCampaignState()->RescueObjectiveReceipts.IsEmpty()
        && !Campaign->HasCommittedHeroineRescue(CampaignId, Rescue.HeroineId));
    TestTrue(TEXT("The failed rescue preserves both banks"), Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeRescue));

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    if (!TestEqual(TEXT("The original rescue retries with one verified write"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, CampaignId, 2, Rescue, Completed, Verified, Error),
        ECommit::Applied))
    {
        return false;
    }
    TestTrue(TEXT("The verified rescue returns the saved award batch"), Verified.Awards == Rescue.Awards);
    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("A separate subsystem opens the completed rescue"),
        Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    Checkpoint = GetCommittedCheckpoint(*Reopened);
    TestTrue(TEXT("Completed checkpoint, award and ownership reopen together"),
        Checkpoint && Checkpoint->OperationId == Completed.OperationId && Checkpoint->Objective.bCompleted
        && Checkpoint->Loot.Bag.MaterialCounts.FindRef(AwardMaterial) == CompleteBagCount
        && Reopened->HasCommittedHeroineRescue(CampaignId, Rescue.HeroineId)
        && Reopened->GetCommittedCampaignState()->RescueObjectiveReceipts.Num() == 1 && Reopened->GetGeneration() == 3);
    TestEqual(TEXT("Rescue awards stay in the run bag until settlement"),
        Reopened->GetCommittedCampaignState()->Warehouse.FindRef(AwardMaterial), 0);
    const int32 WritesAfterRescue = Fixture.Banks->WriteAttempts;
    TestEqual(TEXT("Exact rescue retry confirms the same award once"),
        Reopened->TryCommitRescueObjective(*Fixture.Table, CampaignId, 2, Rescue, Completed, Verified, Error),
        ECommit::AlreadyApplied);
    TestEqual(TEXT("Retrying the completed rescue does not write"), Fixture.Banks->WriteAttempts, WritesAfterRescue);

    FGirlSaviorExpeditionSettlementRequest Terminal;
    Terminal.RunId = Completed.RunId;
    Terminal.MissionId = Completed.MissionId;
    Terminal.MissionName = FText::AsCultureInvariant(TEXT("Rescue Liora"));
    Terminal.RunType = Completed.RunType;
    Terminal.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    Terminal.Objective = Completed.Objective;
    Terminal.Experience = Completed.Experience;
    auto& BagRow = Terminal.BagRows.AddDefaulted_GetRef();
    BagRow.MaterialId = AwardMaterial;
    BagRow.OriginalCount = CompleteBagCount;
    BagRow.DisplayName = FText::AsCultureInvariant(TEXT("Echo Thread"));
    const TSet<FName> Materials{AwardMaterial};
    auto WrongRun = Terminal;
    WrongRun.RunId = FGuid::NewGuid();
    TestEqual(TEXT("A terminal result from another run is rejected"),
        Reopened->TryCommitExpeditionResult(*Fixture.Table, CampaignId, WrongRun, Materials, Error), ECommit::Rejected);
    auto MissingSavedLoot = Terminal;
    MissingSavedLoot.BagRows.Reset();
    TestEqual(TEXT("Settlement cannot discard loot already present in the checkpoint"),
        Reopened->TryCommitExpeditionResult(*Fixture.Table, CampaignId, MissingSavedLoot, Materials, Error), ECommit::Rejected);
    const auto BeforeSettlement = Fixture.Banks->BytesBySlot;
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("A failed terminal write leaves completed rescue active"),
        Reopened->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Terminal, Materials, Error), ECommit::FailedUnchanged);
    Checkpoint = GetCommittedCheckpoint(*Reopened);
    TestTrue(TEXT("Incomplete settlement publishes no report or credit and keeps the verified checkpoint"),
        Checkpoint && Checkpoint->OperationId == Completed.OperationId && !Reopened->GetPendingExpeditionResult()
        && Reopened->GetCommittedCampaignState()->Warehouse.FindRef(AwardMaterial) == 0
        && Reopened->GetCommittedCampaignState()->Progression.BankedExperience == 0 && Reopened->GetGeneration() == 3);
    TestTrue(TEXT("The failed terminal write preserves both banks"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeSettlement));
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    if (!TestEqual(TEXT("The matching terminal result settles"),
        Reopened->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Terminal, Materials, Error), ECommit::Applied))
    {
        return false;
    }
    auto* Camp = Fixture.NewCampaign();
    if (!TestEqual(TEXT("A separate subsystem opens the settled campaign"),
        Camp->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto* Report = Camp->GetPendingExpeditionResult();
    TestTrue(TEXT("Terminal result, removed checkpoint, Camp destination, loot and XP share one verified generation"),
        Report && Report->RunId == Terminal.RunId && !GetCommittedCheckpoint(*Camp)
        && Camp->GetCommittedCampaignState()->ResumeDestination == EGirlSaviorResumeDestination::Camp
        && Camp->GetCommittedCampaignState()->Warehouse.FindRef(AwardMaterial) == CompleteBagCount
        && Camp->GetCommittedCampaignState()->Progression.BankedExperience == Terminal.Experience.Rules.ExperiencePerObjective
        && Camp->GetGeneration() == 4);
    TestEqual(TEXT("Exact settlement retry does not credit again"),
        Camp->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Terminal, Materials, Error), ECommit::AlreadyApplied);
    if (!TestEqual(TEXT("Acknowledge the terminal report"),
        Camp->TryAcknowledgeExpeditionResult(*Fixture.Table, CampaignId, Terminal.RunId, Error), ECommit::Applied))
    {
        return false;
    }
    const auto BanksAfterSettlement = Fixture.Banks->BytesBySlot;
    TestEqual(TEXT("An old rescue receipt can still be confirmed after settlement"),
        Camp->TryCommitRescueObjective(*Fixture.Table, CampaignId, 2, Rescue, Completed, Verified, Error), ECommit::AlreadyApplied);
    TestEqual(TEXT("Even with the current generation, the old run cannot be launched again"),
        Camp->TryCommitExpeditionCheckpoint(*Fixture.Table, CampaignId, Camp->GetGeneration(), Launch, Error), ECommit::Rejected);
    TestNull(TEXT("The settled run stays cleared"), GetCommittedCheckpoint(*Camp));
    TestTrue(TEXT("The stale checkpoint leaves both banks unchanged"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BanksAfterSettlement));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCheckpointGenuineV9MigrationTest,
    "GirlSavior.Save.Campaign.Checkpoints.GenuineEditorV9Migration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCheckpointGenuineV9MigrationTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    using namespace GirlSavior::CampaignStorage;
    FString FixtureDirectory;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorCampaignV9EditorFixtureDir="), FixtureDirectory))
    {
        AddInfo(TEXT("Genuine v9 fixture check not run. Supply -GirlSaviorCampaignV9EditorFixtureDir with EditorPIEUnread's SaveGames directory."));
        return true;
    }

    FCampaignSaveFixture Fixture;
    TArray<FString> BankNames;
    IFileManager::Get().FindFiles(BankNames, *FPaths::Combine(FixtureDirectory, TEXT("CampaignTest_*_?.sav")), true, false);
    if (!TestEqual(TEXT("The Editor fixture has two banks"), BankNames.Num(), 2))
    {
        return false;
    }
    for (const FString& BankName : BankNames)
    {
        const TCHAR Suffix = BankName.EndsWith(TEXT("_A.sav")) ? TEXT('A') : TEXT('B');
        TArray<uint8> Bytes;
        if (!TestTrue(TEXT("Read original Editor bank data"),
            FFileHelper::LoadFileToArray(Bytes, *FPaths::Combine(FixtureDirectory, BankName))))
        {
            return false;
        }
        Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, Suffix), MoveTemp(Bytes));
    }
    const auto Original = Fixture.Banks->BytesBySlot;
    const FString SlotA = Fixture.SlotName(false, TEXT('A'));
    const FString SlotB = Fixture.SlotName(false, TEXT('B'));
    const auto Older = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Original.FindRef(SlotA)});
    const auto Newer = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Original.FindRef(SlotB)});
    if (!TestTrue(TEXT("Both Editor banks independently decode as v9 for one campaign"),
        Older.Status == EBankStatus::Valid && Newer.Status == EBankStatus::Valid
        && Older.SchemaVersion == 9 && Newer.SchemaVersion == 9 && Older.CampaignId == Newer.CampaignId
        && Older.Generation == 3 && Newer.Generation == 4))
    {
        return false;
    }
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open genuine Editor v9 pair"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto* PendingReport = Campaign->GetPendingExpeditionResult();
    if (!TestNotNull(TEXT("The existing unread v9 report survives loading"), PendingReport))
    {
        return false;
    }
    TestNull(TEXT("The older schema starts without a checkpoint"), GetCommittedCheckpoint(*Campaign));
    TestEqual(TEXT("The newer bank supplies the existing experience"), Campaign->GetCommittedCampaignState()->Progression.BankedExperience,
        int64{62});
    TestTrue(TEXT("Loading preserves both previous banks"), Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(Original));
    TestEqual(TEXT("Loading does not write"), Fixture.Banks->WriteAttempts, 0);
    const FGuid RunId = PendingReport->RunId;
    if (!TestEqual(TEXT("Acknowledge the old report in the first current-schema write"),
        Campaign->TryAcknowledgeExpeditionResult(*Fixture.Table, Campaign->GetCampaignId(), RunId, Error), ECommit::Applied))
    {
        return false;
    }
    const auto Migrated = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Fixture.Banks->BytesBySlot.FindRef(SlotA)});
    TestTrue(TEXT("The first current-schema write replaces only the older bank"),
        Migrated.Status == EBankStatus::Valid && Migrated.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
        && Migrated.Generation == 5
        && Fixture.Banks->BytesBySlot.FindRef(SlotB) == Original.FindRef(SlotB));
    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Independently reopen the upgraded bank"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TestEqual(TEXT("Reopen selects the upgraded generation"), Reopened->GetGeneration(), int64{5});
    TestEqual(TEXT("Reopen preserves campaign identity"), Reopened->GetCampaignId(), Newer.CampaignId);
    const auto* State = Reopened->GetCommittedCampaignState();
    TestTrue(TEXT("Existing warehouse, ownership, experience and terminal history survive"),
        State && State->Warehouse.OrderIndependentCompareEqual(Newer.State.Warehouse)
        && State->UnlockedWeaponIds == Newer.State.UnlockedWeaponIds && State->RescuedHeroineIds == Newer.State.RescuedHeroineIds
        && State->Progression.BankedExperience == Newer.State.Progression.BankedExperience
        && State->ExpeditionReceipts.Num() == Newer.State.ExpeditionReceipts.Num()
        && State->RescueObjectiveReceipts.Num() == Newer.State.RescueObjectiveReceipts.Num());
    TestNull(TEXT("The acknowledged report stays cleared"), Reopened->GetPendingExpeditionResult());
    TestNull(TEXT("The first v10 mutation does not fabricate a checkpoint"), GetCommittedCheckpoint(*Reopened));
    TestEqual(TEXT("Only acknowledgement wrote a bank"), Fixture.Banks->WriteAttempts, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHuntResultValidationTest, "GirlSavior.Save.Campaign.HuntResultValidation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHuntResultValidationTest::RunTest(const FString& Parameters)
{
    using GirlSavior::CampaignStorage::IsValidExpeditionSettlementRequest;
    const auto Completed = MakeHuntResult();
    auto Incomplete = Completed;
    Incomplete.Objective.CurrentCount = 0;
    Incomplete.Objective.bCompleted = false;
    TestTrue(TEXT("Completed Hunt can use the final exit"), IsValidExpeditionSettlementRequest(Completed));
    TestFalse(TEXT("Incomplete Hunt cannot use the final exit"), IsValidExpeditionSettlementRequest(Incomplete));
    Incomplete.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    TestTrue(TEXT("Incomplete Hunt can use the early exit"), IsValidExpeditionSettlementRequest(Incomplete));
    Incomplete.Ending = EGirlSaviorExpeditionEnding::Defeated;
    TestTrue(TEXT("Defeat can record an incomplete Hunt"), IsValidExpeditionSettlementRequest(Incomplete));

    auto Invalid = Completed;
    Invalid.Objective.ObjectiveId = NAME_None;
    TestFalse(TEXT("Marked target ID is required"), IsValidExpeditionSettlementRequest(Invalid));
    Invalid = Completed;
    Invalid.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::CombatClear;
    TestFalse(TEXT("Combat clear cannot stand in for the marked target"), IsValidExpeditionSettlementRequest(Invalid));
    Invalid = Completed;
    Invalid.Objective.CurrentCount = Invalid.Objective.TargetCount = INDEX_NONE;
    TestFalse(TEXT("Hunt requires counts"), IsValidExpeditionSettlementRequest(Invalid));
    Invalid = Completed;
    Invalid.Objective.CurrentCount = Invalid.Objective.TargetCount = 2;
    TestFalse(TEXT("Hunt has only one marked target"), IsValidExpeditionSettlementRequest(Invalid));
    Invalid = Incomplete;
    Invalid.Objective.bCompleted = true;
    TestFalse(TEXT("Zero kills cannot complete the objective"), IsValidExpeditionSettlementRequest(Invalid));
    Invalid = Completed;
    auto& Weapon = Invalid.BagRows.AddDefaulted_GetRef().Find;
    Weapon.FindInstanceId = FGuid::NewGuid();
    Weapon.SourceId = TEXT("Cache");
    Weapon.DefinitionId = CampaignTestShotgun;
    TestFalse(TEXT("Hunt cannot carry a weapon find"), IsValidExpeditionSettlementRequest(Invalid));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHuntResultPersistenceTest, "GirlSavior.Save.Campaign.HuntResultPersistence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHuntResultPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    using FCommit = EGirlSaviorCampaignCommitResult;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open clean campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready)
        || !TestEqual(TEXT("Create an ordinary campaign bank"),
            Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(false), Error), FCommit::Applied))
    {
        return false;
    }

    const FString SlotA = Fixture.SlotName(false, TEXT('A'));
    const FString SlotB = Fixture.SlotName(false, TEXT('B'));
    auto& V6Bytes = Fixture.Banks->BytesBySlot.FindChecked(SlotA);
    // The ordinary payload layout is shared with v6.
    SetEnvelopeSchema(V6Bytes, 6);
    auto V6 = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, V6Bytes});
    TestTrue(TEXT("Decode v6 envelope"), V6.Status == EBankStatus::Valid && V6.SchemaVersion == 6);
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen from v6"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    TestEqual(TEXT("v6 loadout survives reopening"), Campaign->GetCommittedCampaignState()->ConfirmedLoadout.Slot2,
        CampaignTestPistol);
    const FGuid CampaignId = Campaign->GetCampaignId();
    const int64 V6Generation = Campaign->GetGeneration();
    auto Request = MakeHuntResult();
    const FName Core(TEXT("HardenedCore"));
    auto& CoreRow = Request.BagRows.AddDefaulted_GetRef();
    CoreRow.MaterialId = Core;
    CoreRow.OriginalCount = 4;
    const auto Commit = [&](const FGirlSaviorExpeditionSettlementRequest& Candidate)
    {
        return Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Candidate, {Core}, Error);
    };

    const auto BeforeFailure = Fixture.Banks->BytesBySlot;
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Hunt write failure leaves the campaign unchanged"), Commit(Request), FCommit::FailedUnchanged);
    TestEqual(TEXT("Failed transaction keeps its generation"), Campaign->GetGeneration(), V6Generation);
    TestNull(TEXT("Failed transaction publishes no report"), Campaign->GetPendingExpeditionResult());
    TestTrue(TEXT("Failed transaction preserves both bank bytes"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeFailure));
    TestEqual(TEXT("Failed transaction awards no cores"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Core), 0);
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    if (!TestEqual(TEXT("Exact retry applies the Hunt once"), Commit(Request), FCommit::Applied))
    {
        return false;
    }
    const auto& HuntBankBytes = Fixture.Banks->BytesBySlot.FindChecked(SlotB);
    const auto HuntBank = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, HuntBankBytes});
    TestTrue(TEXT("New Hunt bank uses the current schema"),
        HuntBank.Status == EBankStatus::Valid && HuntBank.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion);
    TestTrue(TEXT("Hunt commit preserves the v6 peer"), Fixture.Banks->BytesBySlot.FindChecked(SlotA) == BeforeFailure.FindChecked(SlotA));
    auto HuntInV6Envelope = HuntBankBytes;
    SetEnvelopeSchema(HuntInV6Envelope, 6);
    TestTrue(TEXT("A Hunt receipt is invalid under a v6 envelope"),
        DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(HuntInV6Envelope)}).Status == EBankStatus::Damaged);

    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen the current Hunt bank alongside its v6 peer"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    const auto* Pending = Campaign->GetPendingExpeditionResult();
    if (!TestNotNull(TEXT("Hunt receipt is still unread after reopening"), Pending))
    {
        return false;
    }
    TestEqual(TEXT("Pending Hunt preserves the run ID"), Pending->RunId, Request.RunId);
    TestTrue(TEXT("Pending Hunt preserves the objective"), Pending->Report.Request.Objective == Request.Objective);
    TestTrue(TEXT("Pending Hunt preserves the run type"), Pending->Report.Request.RunType == Request.RunType);
    TestEqual(TEXT("One extraction credits four cores"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Core), 4);

    auto Conflict = Request;
    Conflict.BagRows[0].OriginalCount = 5;
    const auto CheckRetry = [&]
    {
        const int32 WritesBeforeRetry = Fixture.Banks->WriteAttempts;
        TestEqual(TEXT("Exact Hunt replay does not settle again"), Commit(Request), FCommit::AlreadyApplied);
        TestEqual(TEXT("Changed Hunt intent is rejected"), Commit(Conflict), FCommit::Rejected);
        TestEqual(TEXT("Hunt replays leave storage untouched"), Fixture.Banks->WriteAttempts, WritesBeforeRetry);
        TestEqual(TEXT("Hunt replay preserves warehouse credits"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Core), 4);
    };
    CheckRetry();
    if (!TestEqual(TEXT("Acknowledge the first Hunt"), Campaign->TryAcknowledgeExpeditionResult(
        *Fixture.Table, CampaignId, Request.RunId, Error), FCommit::Applied))
    {
        return false;
    }
    auto LaterHunt = MakeHuntResult();
    LaterHunt.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    LaterHunt.Objective.CurrentCount = 0;
    LaterHunt.Objective.bCompleted = false;
    for (int32 Index = 0; Index < 8; ++Index)
    {
        LaterHunt.RunId = FGuid::NewGuid();
        if (!TestEqual(TEXT("Settle later Hunt"), Commit(LaterHunt), FCommit::Applied)
            || !TestEqual(TEXT("Acknowledge later Hunt"), Campaign->TryAcknowledgeExpeditionResult(
                *Fixture.Table, CampaignId, LaterHunt.RunId, Error), FCommit::Applied))
        {
            return false;
        }
    }
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen after Hunt history compacts"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    TestTrue(TEXT("Original Hunt is retained as a compact intent"),
        Campaign->GetCommittedCampaignState()->ArchivedExpeditionIntentsV1.ContainsByPredicate([&](const auto& Intent)
        {
            return Intent.RunId == Request.RunId;
        }));
    CheckRetry();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignResultTest, "GirlSavior.Save.Campaign.FullExpeditionResult",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignResultTest::RunTest(const FString& Parameters)
{
    using FCommit = EGirlSaviorCampaignCommitResult;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }

    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = FGuid::NewGuid();
    Request.MissionId = FName(TEXT("Vault"));
    Request.MissionName = NSLOCTEXT("CampaignTest", "Vault", "Vault");
    Request.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Request.Objective.ObjectiveId = FName(TEXT("Vault.Weapon"));
    Request.DeathCause = NSLOCTEXT("CampaignTest", "Shot", "Shot");
    Request.Experience.bHasExperience = true;
    Request.Experience.EarnedExperience.EnemyExperience = 61;
    const FName MaterialId(TEXT("Metal"));
    auto& Material = Request.BagRows.AddDefaulted_GetRef();
    Material.MaterialId = MaterialId;
    Material.OriginalCount = 3;
    Material.DisplayName = FText::FromString(TEXT("Metal"));
    const FGuid CampaignId = Campaign->GetCampaignId();
    const auto Commit = [&]
    {
        return Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {MaterialId}, Error);
    };
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Failed write leaves generation unchanged"), Commit(), FCommit::FailedUnchanged);
    TestEqual(TEXT("Initial generation retained"), Campaign->GetGeneration(), int64{0});
    TestEqual(TEXT("A failed write banks no XP"), Campaign->GetCommittedCampaignState()->Progression.BankedExperience, int64{0});
    TestNull(TEXT("Failed write has no pending result"), Campaign->GetPendingExpeditionResult());
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("Unreadable write is uncertain"), Commit(), FCommit::Uncertain);
    TestNull(TEXT("Unverified write publishes no report"), Campaign->GetPendingExpeditionResult());
    TestEqual(TEXT("Unverified write publishes no XP"), Campaign->GetCommittedCampaignState()->Progression.BankedExperience, int64{0});
    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    TestEqual(TEXT("Exact retry reconciles installed record"), Commit(), FCommit::Applied);
    TestEqual(TEXT("Retry does not write twice"), Commit(), FCommit::AlreadyApplied);

    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reload v2"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    const auto* Receipt = Campaign->GetPendingExpeditionResult();
    if (!TestNotNull(TEXT("v2 restores full pending result"), Receipt))
    {
        return false;
    }
    TestEqual(TEXT("Run identity survives reload"), Receipt->RunId, Request.RunId);
    TestEqual(TEXT("Defeat retains all XP exactly once"), Campaign->GetCommittedCampaignState()->Progression.BankedExperience, int64{61});
    TestEqual(TEXT("Report retains level at departure"), Receipt->Report.LevelBefore.Level, 1);
    TestEqual(TEXT("Report records the higher level"), Receipt->Report.LevelAfter.Level, 2);
    TestEqual(TEXT("Report records carryover"), Receipt->Report.LevelAfter.ExperienceIntoLevel, int64{1});
    TestEqual(TEXT("Report records source XP"), Receipt->Report.Request.Experience.EarnedExperience.EnemyExperience, int64{61});
    TestEqual(TEXT("Warehouse contains the floor of half"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(MaterialId), 1);
    if (TestEqual(TEXT("One receipt row"), Receipt->Report.RowResults.Num(), 1))
    {
        TestEqual(TEXT("Lost amount survives reload"), Receipt->Report.RowResults[0].LostCount, 2);
    }
    TestEqual(TEXT("Localized cause survives reload"), Receipt->Report.Request.DeathCause.ToString(), Request.DeathCause.ToString());
    TestEqual(TEXT("Serialized text history and original intent survive reload"), Commit(), FCommit::AlreadyApplied);
    auto DifferentRequest = Request;
    DifferentRequest.DeathCause = NSLOCTEXT("CampaignTest", "DifferentShotKey", "Shot");
    TestEqual(TEXT("Same display text with different history changes intent"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, DifferentRequest, {MaterialId}, Error), FCommit::Rejected);
    DifferentRequest = Request;
    ++DifferentRequest.Experience.EarnedExperience.EnemyExperience;
    TestEqual(TEXT("Changed XP is a conflicting settlement"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, DifferentRequest, {MaterialId}, Error), FCommit::Rejected);
    DifferentRequest = Request;
    DifferentRequest.RunId = FGuid::NewGuid();
    TestEqual(TEXT("A new run cannot overwrite an unread result"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, DifferentRequest, {MaterialId}, Error), FCommit::Rejected);
    const auto Acknowledge = [&]
    {
        return Campaign->TryAcknowledgeExpeditionResult(*Fixture.Table, CampaignId, Request.RunId, Error);
    };
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("Interrupted acknowledgement is uncertain"), Acknowledge(), FCommit::Uncertain);
    TestNotNull(TEXT("The report remains published until acknowledgement is verified"), Campaign->GetPendingExpeditionResult());
    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    TestEqual(TEXT("Exact acknowledgement reconciles"), Acknowledge(), FCommit::Applied);
    TestEqual(TEXT("Latest acknowledgement retry is idempotent"), Acknowledge(), FCommit::AlreadyApplied);
    TestEqual(TEXT("Exact settlement stays idempotent after dismissal"), Commit(), FCommit::AlreadyApplied);

    Campaign = Fixture.NewCampaign();
    if (TestEqual(TEXT("Reload acknowledged result"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        TestNull(TEXT("Acknowledgement survives reload"), Campaign->GetPendingExpeditionResult());
        TestEqual(TEXT("Acknowledgement retains the receipt"), Campaign->GetCommittedCampaignState()->ExpeditionReceipts.Num(), 1);
        TestEqual(TEXT("One settlement and one acknowledgement"), Campaign->GetGeneration(), int64{2});
    }

    const FString AcknowledgementSlot = Fixture.SlotName(false, TEXT('B'));
    const auto AcknowledgementBytes = Fixture.Banks->BytesBySlot.FindRef(AcknowledgementSlot);
    Fixture.Banks->BytesBySlot.Remove(AcknowledgementSlot);
    Campaign = Fixture.NewCampaign();
    if (TestEqual(TEXT("Missing newest bank opens previous bank"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        TestNotNull(TEXT("Older bank contains the unacknowledged report"), Campaign->GetPendingExpeditionResult());
        TestEqual(TEXT("Older bank generation survives"), Campaign->GetGeneration(), int64{1});
    }
    if (TestTrue(TEXT("Acknowledgement had verified bytes"), !AcknowledgementBytes.IsEmpty()))
    {
        Fixture.Banks->BytesBySlot.Add(AcknowledgementSlot, {AcknowledgementBytes[0]});
        Campaign = Fixture.NewCampaign();
        TestEqual(TEXT("Corrupt acknowledgement requires recovery confirmation"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::RecoveryRequired);
        const auto* Recovery = Campaign->GetRecoveryOffer();
        if (TestNotNull(TEXT("Recovery offer identifies previous bank"), Recovery))
        {
            const auto Offer = *Recovery;
            TestTrue(TEXT("Confirm older bank"), Campaign->ConfirmCampaignRecovery(*Fixture.Table, Offer, Error));
            TestNotNull(TEXT("Recovered bank still has pending report"), Campaign->GetPendingExpeditionResult());
            TestEqual(TEXT("Recovery keeps the older credits"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(MaterialId), 1);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignExperienceTest, "GirlSavior.Save.Campaign.Experience",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignExperienceTest::RunTest(const FString& Parameters)
{
    using FCommit = EGirlSaviorCampaignCommitResult;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    using namespace GirlSavior::CampaignStorage;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open clean campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }

    const FGuid CampaignId = Campaign->GetCampaignId();
    const auto Commit = [&](const FGirlSaviorExpeditionSettlementRequest& Request)
    {
        return Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {}, Error);
    };
    const auto Acknowledge = [&](const FGirlSaviorExpeditionSettlementRequest& Request)
    {
        return Campaign->TryAcknowledgeExpeditionResult(*Fixture.Table, CampaignId, Request.RunId, Error);
    };
    const auto Legacy = MakeHuntResult();
    TestTrue(TEXT("Legacy intent still dispatches to the original digest"), HashExpeditionIntent(Legacy) == HashExpeditionIntentV1(Legacy));
    if (!TestEqual(TEXT("Commit an older-style result"), Commit(Legacy), FCommit::Applied)
        || !TestEqual(TEXT("Acknowledge it"), Acknowledge(Legacy), FCommit::Applied))
    {
        return false;
    }

    auto First = MakeHuntResult();
    First.Experience.bHasExperience = true;
    First.Experience.EarnedExperience.EnemyExperience = 30;
    First.Experience.EarnedExperience.ObjectiveExperience = 30;
    auto WrongStart = First;
    WrongStart.Experience.StartingExperience = 1;
    TestEqual(TEXT("Reject a stale starting total"), Commit(WrongStart), FCommit::Rejected);
    auto WrongAward = First;
    WrongAward.Experience.EarnedExperience.ObjectiveExperience = 0;
    TestEqual(TEXT("A completed objective needs the configured XP"), Commit(WrongAward), FCommit::Rejected);
    auto TooMuchExperience = First;
    TooMuchExperience.Experience.EarnedExperience.EnemyExperience = MAX_int64;
    TestFalse(TEXT("Award totals cannot overflow"), IsValidExpeditionSettlementRequest(TooMuchExperience));
    if (!TestEqual(TEXT("Final exit banks both types of XP"), Commit(First), FCommit::Applied)
        || !TestEqual(TEXT("Acknowledge final exit"), Acknowledge(First), FCommit::Applied))
    {
        return false;
    }

    auto Early = MakeHuntResult();
    Early.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    Early.Objective.bCompleted = false;
    Early.Objective.CurrentCount = 0;
    Early.Experience.bHasExperience = true;
    Early.Experience.StartingExperience = 60;
    Early.Experience.EarnedExperience.EnemyExperience = 2;
    if (!TestEqual(TEXT("Early exit banks earned XP without an objective bonus"), Commit(Early), FCommit::Applied)
        || !TestEqual(TEXT("Acknowledge early exit"), Acknowledge(Early), FCommit::Applied))
    {
        return false;
    }
    Early.Experience.StartingExperience = 62;
    Early.Experience.EarnedExperience.EnemyExperience = 0;
    for (int32 Index = 0; Index < RecentOrdinaryReports; ++Index)
    {
        Early.RunId = FGuid::NewGuid();
        if (!TestEqual(TEXT("An empty expedition settles with a present zero-XP receipt"), Commit(Early), FCommit::Applied)
            || !TestEqual(TEXT("Acknowledge new report"), Acknowledge(Early), FCommit::Applied))
        {
            return false;
        }
    }

    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen compacted campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    const auto& State = *Campaign->GetCommittedCampaignState();
    TestFalse(TEXT("Both initial results left the full-report list"), State.ExpeditionReceipts.ContainsByPredicate([&](const auto& Receipt)
    {
        return Receipt.RunId == First.RunId || Receipt.RunId == Legacy.RunId;
    }));
    TestEqual(TEXT("Old digest still supports exact archive retries"), Commit(Legacy), FCommit::AlreadyApplied);
    TestEqual(TEXT("XP digest still supports exact archive retries"), Commit(First), FCommit::AlreadyApplied);
    auto DifferentAmount = First;
    ++DifferentAmount.Experience.EarnedExperience.EnemyExperience;
    TestEqual(TEXT("Archive rejects a changed but valid award"), Commit(DifferentAmount), FCommit::Rejected);
    auto MissingExperience = Early;
    MissingExperience.Experience = {};
    TestEqual(TEXT("Present zero XP differs from absent XP"), Commit(MissingExperience), FCommit::Rejected);
    int64 BankedExperience = -1;
    TestTrue(TEXT("Read verified XP"), Campaign->TryGetBankedExperience(CampaignId, BankedExperience));
    TestEqual(TEXT("All retries bank XP only once"), BankedExperience, int64{62});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignProgressionPurchaseTest, "GirlSavior.Save.Campaign.ProgressionPurchase",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignProgressionPurchaseTest::RunTest(const FString& Parameters)
{
    using FCommit = EGirlSaviorCampaignCommitResult;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    using namespace GirlSavior::CampaignStorage;
    const FName Stone(TEXT("PracticeStone"));
    const FName Shard(TEXT("TwilightAlloyShard"));
    const FName Pin(TEXT("WatchmanFiringPin"));
    FCampaignSaveFixture Fixture;
    auto* Rules = NewObject<UGirlSaviorProgressionRules>();
    auto* Materials = NewObject<UDataTable>(Rules);
    Materials->RowStruct = FGirlSaviorMaterialRow::StaticStruct();
    FGirlSaviorMaterialRow Material;
    Material.DisplayName = FText::FromString(TEXT("Test material"));
    Material.Icon = NewObject<UTexture2D>(Materials);
    Materials->AddRow(Stone, Material);
    Material.Group = EGirlSaviorMaterialGroup::Weapon;
    Materials->AddRow(Shard, Material);
    Material.Tier = EGirlSaviorMaterialTier::Unique;
    Materials->AddRow(Pin, Material);
    Rules->PurchaseMaterialTable = Materials;
    Rules->PurchaseOffers = {
        {EGirlSaviorProgressionUpgrade::MaximumHealth, NAME_None, 2, 1.05f, {{Stone, 3}}},
        {EGirlSaviorProgressionUpgrade::WeaponDamage, CampaignTestPistol, 2, 1.05f, {{Shard, 8}, {Pin, 1}}}
    };

    FBank Seed;
    Seed.CampaignId = FGuid::NewGuid();
    Seed.Generation = 1;
    Seed.State.Progression.BankedExperience = 59;
    Seed.State.Warehouse = {{Stone, 3}, {Shard, 7}, {Pin, 1}};
    const auto OpenFixture = [&]()
    {
        if (!EncodeCampaignBank(Seed))
        {
            return static_cast<UGirlSaviorCampaignSaveSubsystem*>(nullptr);
        }
        SetEnvelopeSchema(Seed.Bytes, 8);
        Fixture.Banks->BytesBySlot.Add(Fixture.SlotName(false, 'A'), Seed.Bytes);
        return Fixture.NewCampaign();
    };
    auto* Campaign = OpenFixture();
    FText Error;
    if (!TestNotNull(TEXT("Create old campaign fixture"), Campaign)
        || !TestEqual(TEXT("Open v8 campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }

    FGirlSaviorProgressionPurchaseRequest Health{Seed.CampaignId, FGuid::NewGuid(), EGirlSaviorProgressionUpgrade::MaximumHealth,
        NAME_None, 0, {{Stone, 3}}};
    FGirlSaviorProgressionPurchaseRequest Weapon{Seed.CampaignId, FGuid::NewGuid(), EGirlSaviorProgressionUpgrade::WeaponDamage,
        CampaignTestPistol, 0, {{Shard, 8}, {Pin, 1}}};
    const auto Commit = [&](const auto& Request) { return Campaign->TryCommitProgressionPurchase(*Fixture.Table, *Rules, Request, Error); };
    TestEqual(TEXT("Level one cannot buy even with full stock"), Commit(Health), FCommit::Rejected);
    Seed.State.Progression.BankedExperience = 60;
    Campaign = OpenFixture();
    if (!TestNotNull(TEXT("Create level two fixture"), Campaign)
        || !TestEqual(TEXT("Open qualified campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    TestEqual(TEXT("Seven shards cannot buy the pistol rank"), Commit(Weapon), FCommit::Rejected);
    auto Changed = Health;
    Changed.CampaignId = FGuid::NewGuid();
    TestEqual(TEXT("Mismatched campaign cannot purchase"), Commit(Changed), FCommit::Rejected);
    Changed = Health;
    Changed.ShownCost[0].MaterialId = Pin;
    TestEqual(TEXT("A different material is not the price"), Commit(Changed), FCommit::Rejected);
    Changed = Health;
    Changed.ExpectedPriorRank = 1;
    TestEqual(TEXT("A stale expected rank cannot purchase"), Commit(Changed), FCommit::Rejected);
    Changed = Weapon;
    Changed.WeaponId = CampaignTestShotgun;
    TestEqual(TEXT("An unowned and unavailable weapon cannot purchase"), Commit(Changed), FCommit::Rejected);

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("A verified failed health write leaves the purchase retryable"), Commit(Health), FCommit::FailedUnchanged);
    TestEqual(TEXT("Failed write does not debit materials"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Stone), 3);
    Changed = Health;
    ++Changed.ShownCost[0].Count;
    TestEqual(TEXT("A pending operation retains its original price"), Commit(Changed), FCommit::Rejected);
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("Ambiguous health write retains the request"), Commit(Health), FCommit::Uncertain);
    TestTrue(TEXT("No new rank is visible before verification"), Campaign->GetCommittedCampaignState()->Progression.PassiveRanks.IsEmpty());
    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    TestEqual(TEXT("Exact retry verifies the installed candidate"), Commit(Health), FCommit::Applied);
    TestEqual(TEXT("Duplicate click cannot debit again"), Commit(Health), FCommit::AlreadyApplied);
    Changed = Health;
    ++Changed.ShownCost[0].Count;
    TestEqual(TEXT("Reusing the operation with a changed price conflicts"), Commit(Changed), FCommit::Rejected);
    TestFalse(TEXT("Spending all stones removes the empty stack"), Campaign->GetCommittedCampaignState()->Warehouse.Contains(Stone));

    FGirlSaviorExpeditionReceipt Supply;
    Supply.RunId = FGuid::NewGuid();
    Supply.MissionId = TEXT("PurchaseFixture");
    Supply.ResourceCredits.Add(Shard, 2);
    TestEqual(TEXT("Extract more shards through the campaign receipt"), Campaign->TryCommitLegacyExpeditionCredits(
        *Fixture.Table, Seed.CampaignId, Supply, {Shard}, Error), FCommit::Applied);
    TestEqual(TEXT("Verified weapon purchase succeeds with enough shards"), Commit(Weapon), FCommit::Applied);
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("A fresh subsystem loads both purchases"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    FGirlSaviorCampaignProgression Progression;
    TestTrue(TEXT("Read published ranks for this campaign"), Campaign->GetCommittedProgression(Seed.CampaignId, Progression));
    TestEqual(TEXT("Health rank persists"), Progression.PassiveRanks.FindRef(EGirlSaviorHeroPassiveProgressionLine::MaximumHealth), 1);
    TestEqual(TEXT("Pistol damage rank persists"), Progression.WeaponRanks.FindRef(CampaignTestPistol).DamageRank, 1);
    TestEqual(TEXT("Only the expected shard remainder persists"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Shard), 1);
    TestFalse(TEXT("The pin was spent"), Campaign->GetCommittedCampaignState()->Warehouse.Contains(Pin));
    TestEqual(TEXT("Exact replay remains idempotent after reopen"), Commit(Weapon), FCommit::AlreadyApplied);
    Changed = Weapon;
    Changed.OperationId = FGuid::NewGuid();
    Changed.ExpectedPriorRank = 1;
    TestEqual(TEXT("The pilot has no second rank purchase"), Commit(Changed), FCommit::Rejected);
    return true;
}

namespace
{
using EConstructionCommit = EGirlSaviorCampaignCommitResult;
using EConstructionLoad = EGirlSaviorCampaignLoadStatus;
using EConstructionBuilding = EGirlSaviorCampBuilding;
const FName ConstructionMaterials(TEXT("BuildingMaterials"));
const FName ConstructionAssembly(TEXT("MountingAssembly"));
const FName UnrelatedConstructionStock(TEXT("UnrelatedStock"));

struct FConstructionSaveFixture : FCampaignSaveFixture
{
    TStrongObjectPtr<UGirlSaviorCampDefinition> Camp{NewObject<UGirlSaviorCampDefinition>()};
    FGuid CampaignId = FGuid::NewGuid();
    FText Error;

    FConstructionSaveFixture()
    {
        Camp->WeaponTable = Table;
        auto* Materials = NewObject<UDataTable>(Camp.Get());
        Materials->RowStruct = FGirlSaviorMaterialRow::StaticStruct();
        FGirlSaviorMaterialRow Row;
        Row.Group = EGirlSaviorMaterialGroup::Construction;
        Row.DisplayName = FText::AsCultureInvariant(TEXT("Building materials"));
        Materials->AddRow(ConstructionMaterials, Row);
        Row.DisplayName = FText::AsCultureInvariant(TEXT("Mounting assembly"));
        Materials->AddRow(ConstructionAssembly, Row);
        Camp->ConstructionMaterialTable = Materials;
        auto* Liora = NewObject<UGirlSaviorHeroineDefinition>(Camp.Get());
        Liora->HeroineId = TEXT("Liora");
        Camp->Roster.Add(Liora);
    }

    bool SeedCamp(int32 BuildingStock = 12)
    {
        using namespace GirlSavior::CampaignStorage;
        FBank Bank;
        Bank.CampaignId = CampaignId;
        Bank.Generation = 1;
        Bank.State.RescuedHeroineIds.Add(TEXT("Liora"));
        Bank.State.Warehouse = {{ConstructionMaterials, BuildingStock},
            {ConstructionAssembly, 1}, {UnrelatedConstructionStock, 4}};
        if (!EncodeCampaignBank(Bank))
        {
            return false;
        }
        Banks->BytesBySlot.Add(SlotName(false, 'A'), MoveTemp(Bank.Bytes));
        return true;
    }

    FGirlSaviorCampConstructionPurchaseRequest TablePurchase() const
    {
        return {CampaignId, FGuid::NewGuid(), EConstructionBuilding::ExpeditionTable, 1, 2,
            {{ConstructionMaterials, 6}, {ConstructionAssembly, 1}}};
    }

    FGirlSaviorCampConstructionPurchaseRequest ShelterPurchase() const
    {
        return {CampaignId, FGuid::NewGuid(), EConstructionBuilding::LivingShelter, 0, 1,
            {{ConstructionMaterials, 6}}};
    }

    EConstructionCommit Commit(UGirlSaviorCampaignSaveSubsystem& Campaign,
        const FGirlSaviorCampConstructionPurchaseRequest& Request)
    {
        return Campaign.TryCommitCampConstructionPurchase(*Camp.Get(), Request, Error);
    }
};

void CheckConstructionSnapshot(FAutomationTestBase& Test, const TCHAR* Label,
    const UGirlSaviorCampaignSaveSubsystem& Campaign, int32 BuildingStock, bool bTableBought, bool bShelterBought)
{
    const auto* State = Campaign.GetCommittedCampaignState();
    if (!Test.TestNotNull(Label, State))
    {
        return;
    }
    const int32 PurchaseCount = static_cast<int32>(bTableBought) + static_cast<int32>(bShelterBought);
    const TMap<FName, int32> ExpectedWarehouse = [&]
    {
        TMap<FName, int32> Warehouse = {{UnrelatedConstructionStock, 4}};
        if (BuildingStock > 0)
        {
            Warehouse.Add(ConstructionMaterials, BuildingStock);
        }
        if (!bTableBought)
        {
            Warehouse.Add(ConstructionAssembly, 1);
        }
        return Warehouse;
    }();
    Test.TestTrue(FString(Label) + TEXT(" has exact warehouse balances"),
        State->Warehouse.OrderIndependentCompareEqual(ExpectedWarehouse));
    Test.TestEqual(FString(Label) + TEXT(" Table level"), State->CampBuildings.ExpeditionTableLevel,
        static_cast<uint8>(bTableBought ? 2 : 1));
    Test.TestEqual(FString(Label) + TEXT(" Shelter level"), State->CampBuildings.LivingShelterLevel,
        static_cast<uint8>(bShelterBought ? 1 : 0));
    Test.TestEqual(FString(Label) + TEXT(" receipt count"), State->CampConstructionPurchaseReceipts.Num(), PurchaseCount);
    Test.TestEqual(FString(Label) + TEXT(" Table II requirement"), Campaign.HasExpeditionTableLevelTwo(Campaign.GetCampaignId()),
        bTableBought);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorConstructionPurchaseOrderTest, "GirlSavior.Save.Campaign.Construction.PurchaseOrder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorConstructionPurchaseOrderTest::RunTest(const FString& Parameters)
{
    for (const bool bTableFirst : {true, false})
    {
        FConstructionSaveFixture Fixture;
        auto* Campaign = Fixture.NewCampaign();
        if (!TestTrue(TEXT("Encode funded Camp"), Fixture.SeedCamp())
            || !TestEqual(TEXT("Open funded Camp"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Fixture.Error),
                EConstructionLoad::Ready))
        {
            return false;
        }
        auto TablePurchase = Fixture.TablePurchase();
        const auto ShelterPurchase = Fixture.ShelterPurchase();
        TablePurchase.ShownCost.Swap(0, 1);
        const int32 WritesAtStart = Fixture.Banks->WriteAttempts;
        TestEqual(TEXT("Buy the first building"),
            Fixture.Commit(*Campaign, bTableFirst ? TablePurchase : ShelterPurchase), EConstructionCommit::Applied);
        CheckConstructionSnapshot(*this, TEXT("After first purchase"), *Campaign, 6, bTableFirst, !bTableFirst);
        TestEqual(TEXT("First purchase advances one generation"), Campaign->GetGeneration(), int64{2});
        TestEqual(TEXT("Buy the remaining building"),
            Fixture.Commit(*Campaign, bTableFirst ? ShelterPurchase : TablePurchase), EConstructionCommit::Applied);
        CheckConstructionSnapshot(*this, TEXT("After both purchases"), *Campaign, 0, true, true);
        TestEqual(TEXT("Two purchases advance two generations"), Campaign->GetGeneration(), int64{3});
        TestEqual(TEXT("Two purchases write two banks"), Fixture.Banks->WriteAttempts, WritesAtStart + 2);

        Campaign = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Open both purchases in a fresh subsystem"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Fixture.Error), EConstructionLoad::Ready))
        {
            return false;
        }
        CheckConstructionSnapshot(*this, TEXT("After cold reopen"), *Campaign, 0, true, true);
        TablePurchase.ShownCost.Swap(0, 1);
        TestEqual(TEXT("Cold replay accepts equivalent price order"), Fixture.Commit(*Campaign, TablePurchase),
            EConstructionCommit::AlreadyApplied);
        TestEqual(TEXT("Cold replay accepts Shelter purchase"), Fixture.Commit(*Campaign, ShelterPurchase),
            EConstructionCommit::AlreadyApplied);
        ++TablePurchase.ShownCost[0].Count;
        TestEqual(TEXT("Committed operation rejects changed price"), Fixture.Commit(*Campaign, TablePurchase),
            EConstructionCommit::Rejected);
        TestEqual(TEXT("New operation cannot buy a completed transition"), Fixture.Commit(*Campaign, Fixture.ShelterPurchase()),
            EConstructionCommit::Rejected);
        TestEqual(TEXT("No replay or rejection writes"), Fixture.Banks->WriteAttempts, WritesAtStart + 2);
        TestEqual(TEXT("Cold replays preserve generation"), Campaign->GetGeneration(), int64{3});
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorConstructionPurchaseGateTest, "GirlSavior.Save.Campaign.Construction.PurchaseGate",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorConstructionPurchaseGateTest::RunTest(const FString& Parameters)
{
    FConstructionSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestTrue(TEXT("Encode Camp with enough stock for one building"), Fixture.SeedCamp(6))
        || !TestEqual(TEXT("Open Camp"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Fixture.Error), EConstructionLoad::Ready))
    {
        return false;
    }
    const auto TablePurchase = Fixture.TablePurchase();
    const auto ShelterPurchase = Fixture.ShelterPurchase();
    const auto InitialBytes = Fixture.Banks->BytesBySlot;
    const int32 InitialWrites = Fixture.Banks->WriteAttempts;
    auto Changed = TablePurchase;
    Changed.CampaignId = FGuid::NewGuid();
    TestEqual(TEXT("Reject a request for another campaign"), Fixture.Commit(*Campaign, Changed), EConstructionCommit::Rejected);
    Changed = TablePurchase;
    Changed.ShownCost[0].MaterialId = UnrelatedConstructionStock;
    TestEqual(TEXT("Reject a substituted material"), Fixture.Commit(*Campaign, Changed), EConstructionCommit::Rejected);
    Changed = TablePurchase;
    --Changed.ShownCost[0].Count;
    TestEqual(TEXT("Reject a changed cost"), Fixture.Commit(*Campaign, Changed), EConstructionCommit::Rejected);
    Changed = TablePurchase;
    ++Changed.ExpectedCurrentLevel;
    TestEqual(TEXT("Reject a stale expected level"), Fixture.Commit(*Campaign, Changed), EConstructionCommit::Rejected);
    TestEqual(TEXT("Invalid requests never attempt a write"), Fixture.Banks->WriteAttempts, InitialWrites);
    TestTrue(TEXT("Invalid requests preserve both banks"), Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(InitialBytes));

    const auto Hunt = MakeHuntResult();
    if (!TestEqual(TEXT("Settle a Hunt to produce an unread result"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, Fixture.CampaignId, Hunt, {}, Fixture.Error), EConstructionCommit::Applied))
    {
        return false;
    }
    const int32 WritesWithUnreadResult = Fixture.Banks->WriteAttempts;
    TestEqual(TEXT("Unread result blocks an otherwise affordable purchase"), Fixture.Commit(*Campaign, ShelterPurchase),
        EConstructionCommit::Rejected);
    TestEqual(TEXT("Unread result rejection never writes"), Fixture.Banks->WriteAttempts, WritesWithUnreadResult);
    if (!TestEqual(TEXT("Acknowledge the result"), Campaign->TryAcknowledgeExpeditionResult(
            *Fixture.Table, Fixture.CampaignId, Hunt.RunId, Fixture.Error), EConstructionCommit::Applied)
        || !TestEqual(TEXT("Shelter becomes available after acknowledgement"), Fixture.Commit(*Campaign, ShelterPurchase),
            EConstructionCommit::Applied))
    {
        return false;
    }
    const int32 WritesAfterShelter = Fixture.Banks->WriteAttempts;
    TestEqual(TEXT("An assembly alone cannot fund Table II"), Fixture.Commit(*Campaign, TablePurchase),
        EConstructionCommit::Rejected);
    TestEqual(TEXT("Unaffordable purchase never writes"), Fixture.Banks->WriteAttempts, WritesAfterShelter);
    CheckConstructionSnapshot(*this, TEXT("After unaffordable purchase"), *Campaign, 0, false, true);

    FConstructionSaveFixture ActiveFixture;
    auto* ActiveCampaign = ActiveFixture.NewCampaign();
    auto Checkpoint = MakeRescueCheckpoint();
    Checkpoint.Objective.ObjectiveId = TEXT("Ida");
    Checkpoint.MissionId = TEXT("Rescue.Ida");
    Checkpoint.Loot.MissionId = Checkpoint.MissionId;
    if (!TestTrue(TEXT("Encode funded Camp for checkpoint case"), ActiveFixture.SeedCamp())
        || !TestEqual(TEXT("Open Camp for checkpoint case"),
            ActiveCampaign->EnsureCampaignLoaded(*ActiveFixture.Table, ActiveFixture.Error), EConstructionLoad::Ready)
        || !TestEqual(TEXT("Launch an expedition checkpoint"), ActiveCampaign->TryCommitExpeditionCheckpoint(
            *ActiveFixture.Table, ActiveFixture.CampaignId, ActiveCampaign->GetGeneration(), Checkpoint, ActiveFixture.Error),
            EConstructionCommit::Applied))
    {
        return false;
    }
    const int32 WritesWithCheckpoint = ActiveFixture.Banks->WriteAttempts;
    TestEqual(TEXT("Active checkpoint blocks an otherwise affordable purchase"),
        ActiveFixture.Commit(*ActiveCampaign, ActiveFixture.ShelterPurchase()), EConstructionCommit::Rejected);
    TestEqual(TEXT("Active checkpoint rejection never writes"), ActiveFixture.Banks->WriteAttempts, WritesWithCheckpoint);
    CheckConstructionSnapshot(*this, TEXT("While checkpoint is active"), *ActiveCampaign, 12, false, false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorConstructionPurchaseRecoveryTest, "GirlSavior.Save.Campaign.Construction.PurchaseRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorConstructionPurchaseRecoveryTest::RunTest(const FString& Parameters)
{
    for (const auto Fault : {ECampaignTestWriteFault::KeepPriorBytes, ECampaignTestWriteFault::WritePartialRecord,
        ECampaignTestWriteFault::LoseReadbackWithoutWrite, ECampaignTestWriteFault::LoseReadback})
    {
        FConstructionSaveFixture Fixture;
        auto* Campaign = Fixture.NewCampaign();
        if (!TestTrue(TEXT("Encode funded Camp for fault"), Fixture.SeedCamp())
            || !TestEqual(TEXT("Open Camp for fault"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Fixture.Error),
                EConstructionLoad::Ready))
        {
            return false;
        }
        const auto Request = Fixture.TablePurchase();
        const auto BaseSlot = Fixture.SlotName(false, 'A');
        const auto BaseBytes = Fixture.Banks->BytesBySlot.FindChecked(BaseSlot);
        const int32 InitialWrites = Fixture.Banks->WriteAttempts;
        Fixture.Banks->WriteFault = Fault;
        const bool bUncertain = Fault == ECampaignTestWriteFault::LoseReadbackWithoutWrite
            || Fault == ECampaignTestWriteFault::LoseReadback;
        const bool bCandidateInstalled = Fault == ECampaignTestWriteFault::LoseReadback;
        TestEqual(TEXT("Fault reports the bank outcome"), Fixture.Commit(*Campaign, Request),
            bUncertain ? EConstructionCommit::Uncertain : EConstructionCommit::FailedUnchanged);
        TestEqual(TEXT("Fault attempts exactly one bank write"), Fixture.Banks->WriteAttempts, InitialWrites + 1);
        CheckConstructionSnapshot(*this, TEXT("After failed verification"), *Campaign, 12, false, false);
        TestEqual(TEXT("Fault keeps verified generation"), Campaign->GetGeneration(), int64{1});
        TestTrue(TEXT("Fault preserves original verified bytes"), Fixture.Banks->BytesBySlot.FindChecked(BaseSlot) == BaseBytes);
        auto Conflict = Request;
        ++Conflict.ShownCost[0].Count;
        TestEqual(TEXT("Changed intent cannot reuse the pending operation"),
            Fixture.Commit(*Campaign, Conflict), EConstructionCommit::Rejected);
        if (bUncertain)
        {
            {
                TGuardValue<TObjectPtr<UDataTable>> MissingWeaponTable(Fixture.Camp->WeaponTable, nullptr);
                TestEqual(TEXT("Missing catalog cannot report an uncertain purchase as rejected"),
                    Fixture.Commit(*Campaign, Request), EConstructionCommit::Uncertain);
            }
            TestEqual(TEXT("Another purchase cannot publish while reconciliation fails"),
                Fixture.Commit(*Campaign, Fixture.ShelterPurchase()), EConstructionCommit::Uncertain);
            CheckConstructionSnapshot(*this, TEXT("After failed reconciliation"), *Campaign, 12, false, false);
        }
        TestEqual(TEXT("Conflicting and blocked attempts never write"), Fixture.Banks->WriteAttempts, InitialWrites + 1);
        Fixture.Banks->UnavailableSlots.Reset();
        Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;

        auto* Reopened = Fixture.NewCampaign();
        const bool bDamagedPartner = Fault == ECampaignTestWriteFault::WritePartialRecord;
        if (!TestEqual(TEXT("Fresh subsystem opens readable stored bytes"),
            Reopened->EnsureCampaignLoaded(*Fixture.Table, Fixture.Error),
            bDamagedPartner ? EConstructionLoad::RecoveryRequired : EConstructionLoad::Ready))
        {
            return false;
        }
        if (bDamagedPartner)
        {
            const auto* Offer = Reopened->GetRecoveryOffer();
            if (!TestNotNull(TEXT("Partial bank exposes the verified recovery candidate"), Offer))
            {
                return false;
            }
            const auto RecoveryOffer = *Offer;
            if (!TestTrue(TEXT("Explicit recovery adopts the unchanged bank"),
                Reopened->ConfirmCampaignRecovery(*Fixture.Table, RecoveryOffer, Fixture.Error)))
            {
                return false;
            }
            TestEqual(TEXT("Confirming recovery does not write"), Fixture.Banks->WriteAttempts, InitialWrites + 1);
        }
        CheckConstructionSnapshot(*this, TEXT("Cold snapshot before retry"), *Reopened,
            bCandidateInstalled ? 6 : 12, bCandidateInstalled, false);
        TestEqual(TEXT("Cold snapshot selects the valid generation"), Reopened->GetGeneration(),
            bCandidateInstalled ? int64{2} : int64{1});

        auto EquivalentRetry = Request;
        EquivalentRetry.ShownCost.Swap(0, 1);
        TestEqual(TEXT("Exact warm retry applies the original operation"),
            Fixture.Commit(*Campaign, EquivalentRetry), EConstructionCommit::Applied);
        CheckConstructionSnapshot(*this, TEXT("Warm snapshot after retry"), *Campaign, 6, true, false);
        TestEqual(TEXT("Only one generation publishes"), Campaign->GetGeneration(), int64{2});
        const int32 ExpectedWrites = InitialWrites + (bCandidateInstalled ? 1 : 2);
        TestEqual(TEXT("Retry rewrites only if the candidate is absent"), Fixture.Banks->WriteAttempts, ExpectedWrites);
        TestEqual(TEXT("Another warm retry returns already applied"), Fixture.Commit(*Campaign, Request),
            EConstructionCommit::AlreadyApplied);
        Reopened = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Fresh subsystem reopens the verified purchase"),
            Reopened->EnsureCampaignLoaded(*Fixture.Table, Fixture.Error), EConstructionLoad::Ready))
        {
            return false;
        }
        CheckConstructionSnapshot(*this, TEXT("Cold snapshot after retry"), *Reopened, 6, true, false);
        TestEqual(TEXT("Cold retry confirms the already applied operation"), Fixture.Commit(*Reopened, Request),
            EConstructionCommit::AlreadyApplied);
        TestEqual(TEXT("Warm and cold replays do not write"), Fixture.Banks->WriteAttempts, ExpectedWrites);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignV7ProgressionTest, "GirlSavior.Save.Campaign.V7Progression",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignV7ProgressionTest::RunTest(const FString& Parameters)
{
    using FCommit = EGirlSaviorCampaignCommitResult;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    using namespace GirlSavior::CampaignStorage;
    FCampaignSaveFixture Fixture;
    FText Error;
    FString PathToV7Bank;
    FBank OldBank;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorCampaignV7Bank="), PathToV7Bank))
    {
        TArray<uint8> Bytes;
        if (!TestTrue(TEXT("Read original v7 packaged bank"), FFileHelper::LoadFileToArray(Bytes, *PathToV7Bank)))
        {
            return false;
        }
        OldBank = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bytes)});
        if (!TestTrue(TEXT("Original bank is valid v7"), OldBank.Status == EBankStatus::Valid && OldBank.SchemaVersion == 7))
        {
            return false;
        }
    }
    else
    {
        auto* SeedCampaign = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Open synthetic migration profile"), SeedCampaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready)
            || !TestEqual(TEXT("Create an unacknowledged result without an XP receipt"),
                SeedCampaign->TryCommitExpeditionResult(*Fixture.Table, SeedCampaign->GetCampaignId(), MakeHuntResult(), {}, Error), FCommit::Applied))
        {
            return false;
        }
        OldBank.CampaignId = SeedCampaign->GetCampaignId();
        OldBank.Generation = SeedCampaign->GetGeneration();
        OldBank.State = *SeedCampaign->GetCommittedCampaignState();
        if (!TestTrue(TEXT("Encode synthetic old-state bank"), EncodeCampaignBank(OldBank)))
        {
            return false;
        }
        SetEnvelopeSchema(OldBank.Bytes, 7);
    }

    const FString OldSlot = Fixture.SlotName(false, 'A');
    Fixture.Banks->BytesBySlot.Add(OldSlot, OldBank.Bytes);
    FString PathToV7History;
    const bool bImportV7History = FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorCampaignV7HistoryDir="), PathToV7History);
    if (bImportV7History)
    {
        TArray<FString> PageNames;
        IFileManager::Get().FindFiles(PageNames, *FPaths::Combine(PathToV7History, TEXT("*_H_*.sav")), true, false);
        if (!TestTrue(TEXT("The genuine bank references archived pages"), !OldBank.State.HistoryPageRoot.IsEmpty() && !PageNames.IsEmpty()))
        {
            return false;
        }
        for (const FString& PageName : PageNames)
        {
            const int32 HistorySuffix = PageName.Find(TEXT("_H_"));
            const FString Slot = OldSlot.LeftChop(2) + FPaths::GetBaseFilename(PageName).Mid(HistorySuffix);
            TArray<uint8> PageBytes;
            if (!TestTrue(TEXT("Read original v7 history page"), FFileHelper::LoadFileToArray(PageBytes,
                *FPaths::Combine(PathToV7History, PageName))))
            {
                return false;
            }
            Fixture.Banks->BytesBySlot.Add(Slot, MoveTemp(PageBytes));
        }
    }
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open v7 profile"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    const auto& State = *Campaign->GetCommittedCampaignState();
    TestEqual(TEXT("Migration starts at zero XP"), State.Progression.BankedExperience, int64{0});
    TestTrue(TEXT("Migration starts without purchased ranks"), State.Progression.PassiveRanks.IsEmpty()
        && State.Progression.WeaponRanks.IsEmpty());
    TestTrue(TEXT("Warehouse survives v7 read"), State.Warehouse.OrderIndependentCompareEqual(OldBank.State.Warehouse));
    TestTrue(TEXT("Rescues and weapon ownership survive v7 read"), State.RescuedHeroineIds == OldBank.State.RescuedHeroineIds
        && State.UnlockedWeaponIds == OldBank.State.UnlockedWeaponIds);
    const auto* Pending = Campaign->GetPendingExpeditionResult();
    if (!TestNotNull(TEXT("An unread v7 result survives"), Pending))
    {
        return false;
    }
    TestFalse(TEXT("The old result has no XP block"), Pending->Report.Request.Experience.bHasExperience);
    const FGuid PendingRunId = Pending->RunId;
    if (!TestEqual(TEXT("First verified write upgrades the peer bank"), Campaign->TryAcknowledgeExpeditionResult(
        *Fixture.Table, Campaign->GetCampaignId(), PendingRunId, Error), FCommit::Applied))
    {
        return false;
    }
    TestTrue(TEXT("Migration preserves the original bank bytes"), Fixture.Banks->BytesBySlot.FindRef(OldSlot) == OldBank.Bytes);
    const auto NewBank = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, Fixture.Banks->BytesBySlot.FindRef(Fixture.SlotName(false, 'B'))});
    TestTrue(TEXT("Peer bank uses the current schema after a verified write"),
        NewBank.Status == EBankStatus::Valid && NewBank.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion);
    TestEqual(TEXT("Peer bank still has zero XP"), NewBank.State.Progression.BankedExperience, int64{0});
    if (bImportV7History)
    {
        auto* Reopened = Fixture.NewCampaign();
        if (!TestEqual(TEXT("Reopen the v8 bank with its genuine v7 history"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
        {
            return false;
        }
        TestEqual(TEXT("Migration preserves the history root"), Reopened->GetCommittedCampaignState()->HistoryPageRoot,
            OldBank.State.HistoryPageRoot);
        FGirlSaviorExpeditionSettlementRequest First;
        First.RunId = FGuid(1, 2, 3, 0);
        First.MissionId = TEXT("Warehouse");
        First.MissionName = FText::AsCultureInvariant(TEXT("Warehouse"));
        First.Objective.ObjectiveId = TEXT("Find");
        TestEqual(TEXT("The producing baseline's oldest intent still replays"),
            Reopened->TryCommitExpeditionResult(*Fixture.Table, Reopened->GetCampaignId(), First, {}, Error), FCommit::AlreadyApplied);
        First.Experience.bHasExperience = true;
        TestEqual(TEXT("Adding a zero-XP block conflicts with that legacy intent"),
            Reopened->TryCommitExpeditionResult(*Fixture.Table, Reopened->GetCampaignId(), First, {}, Error), FCommit::Rejected);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignResultValidationTest, "GirlSavior.Save.Campaign.ResultValidation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignResultValidationTest::RunTest(const FString& Parameters)
{
    using FCommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Open campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error),
        EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }
    const FGuid CampaignId = Campaign->GetCampaignId();
    const FName Ore(TEXT("Ore"));
    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = FGuid::NewGuid();
    Request.MissionId = FName(TEXT("Vault"));
    Request.MissionName = NSLOCTEXT("CampaignTest", "Vault", "Vault");
    Request.Objective.ObjectiveId = FName(TEXT("Vault.Weapon"));
    Request.Objective.bCompleted = true;
    Request.Ending = EGirlSaviorExpeditionEnding::Defeated;
    auto& Material = Request.BagRows.AddDefaulted_GetRef();
    Material.MaterialId = Ore;
    Material.OriginalCount = 1;
    auto& WeaponRow = Request.BagRows.AddDefaulted_GetRef();
    WeaponRow.Find.FindInstanceId = FGuid::NewGuid();
    WeaponRow.Find.DefinitionId = CampaignTestShotgun;
    WeaponRow.Find.SourceId = FName(TEXT("Vault.Pickup"));
    const auto Commit = [&](const TSet<FName>& KnownResources)
    {
        return Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, KnownResources, Error);
    };

    TestEqual(TEXT("Unknown fully lost resource is rejected"), Commit({}), FCommit::Rejected);
    TestEqual(TEXT("Validation failure dispatches no writes"), Fixture.Banks->WriteAttempts, 0);
    TestEqual(TEXT("Defeat commits even when all loot is lost"), Commit({Ore}), FCommit::Applied);
    if (const auto* Receipt = Campaign->GetPendingExpeditionResult())
    {
        TestTrue(TEXT("New unlabeled deaths have a fallback"), !Receipt->Report.Request.DeathCause.IsEmpty());
        TestTrue(TEXT("No credits for completely lost resource"), Receipt->ResourceCredits.IsEmpty());
        TestTrue(TEXT("No delivered weapon on defeat"), Receipt->ExtractedWeaponId.IsNone());
        TestTrue(TEXT("No new weapon unlock on defeat"), Receipt->Report.NewlyUnlockedWeaponId.IsNone());
        if (TestEqual(TEXT("Keep both lost rows"), Receipt->Report.RowResults.Num(), 2))
        {
            TestEqual(TEXT("One original unit is lost"), Receipt->Report.RowResults[0].LostCount, 1);
            TestTrue(TEXT("Individual find is lost"), Receipt->Report.RowResults[1].bFindLost);
        }
    }
    else
    {
        AddError(TEXT("Defeat must leave a pending report"));
        return false;
    }
    const FGuid DefeatRunId = Request.RunId;
    TestEqual(TEXT("Acknowledge defeat"), Campaign->TryAcknowledgeExpeditionResult(*Fixture.Table, CampaignId, DefeatRunId, Error),
        FCommit::Applied);
    Request.RunId = FGuid::NewGuid();
    Request.BagRows[1].Find.FindInstanceId = FGuid::NewGuid();
    Request.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    Request.Objective.bCompleted = false;
    TestEqual(TEXT("Final exit requires completed objective"), Commit({Ore}), FCommit::Rejected);
    Request.Objective.bCompleted = true;
    TestEqual(TEXT("Final exit delivers materials and find"), Commit({Ore}), FCommit::Applied);
    TestEqual(TEXT("Stale acknowledgement cannot clear newer report"),
        Campaign->TryAcknowledgeExpeditionResult(*Fixture.Table, CampaignId, DefeatRunId, Error), FCommit::Rejected);
    const auto* Receipt = Campaign->GetPendingExpeditionResult();
    if (TestNotNull(TEXT("Newer report remains pending"), Receipt))
    {
        TestEqual(TEXT("Record the delivered weapon"), Receipt->ExtractedWeaponId, CampaignTestShotgun);
        TestEqual(TEXT("Record the newly unlocked weapon"), Receipt->Report.NewlyUnlockedWeaponId, CampaignTestShotgun);
        TestEqual(TEXT("Preserve the confirmed slot"), Campaign->GetCommittedCampaignState()->ConfirmedLoadout.Slot1, CampaignTestPistol);
        TestEqual(TEXT("Deliver all material units"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Ore), 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignCapacityTest, "GirlSavior.Save.Campaign.ResultCapacity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignCapacityTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    using FCommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Open campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error),
        EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }
    const FGuid CampaignId = Campaign->GetCampaignId();
    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = FGuid::NewGuid();
    Request.MissionId = FName(TEXT("Vault"));
    Request.MissionName = FText::AsCultureInvariant(FString::ChrN(MaxCampaignPayloadBytes, TEXT('a')));
    Request.Objective.ObjectiveId = FName(TEXT("Vault.Weapon"));
    const FName Ore(TEXT("Ore"));
    auto& BagRow = Request.BagRows.AddDefaulted_GetRef();
    BagRow.MaterialId = Ore;
    BagRow.OriginalCount = 2;
    BagRow.DisplayName = NSLOCTEXT("CampaignTest", "Ore", "Ore");
    const auto Commit = [&]
    {
        return Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {Ore}, Error);
    };
    TestEqual(TEXT("Oversized payload is rejected"), Commit(), FCommit::Rejected);
    TestEqual(TEXT("Oversized payload does not dispatch a write"), Fixture.Banks->WriteAttempts, 0);
    TestEqual(TEXT("Oversized payload leaves generation unchanged"), Campaign->GetGeneration(), int64{0});
    TestTrue(TEXT("Oversized payload leaves credits absent"), Campaign->GetCommittedCampaignState()->Warehouse.IsEmpty());
    TestTrue(TEXT("Oversized payload leaves receipts absent"), Campaign->GetCommittedCampaignState()->ExpeditionReceipts.IsEmpty());

    Request.MissionName = NSLOCTEXT("CampaignTest", "Vault", "Vault");
    if (!TestEqual(TEXT("A valid result with the same run still commits"), Commit(), FCommit::Applied))
    {
        return false;
    }
    constexpr int32 SampleRunCount = 500;
    FBank LongCampaign;
    LongCampaign.CampaignId = CampaignId;
    LongCampaign.Generation = SampleRunCount * 2;
    LongCampaign.State = *Campaign->GetCommittedCampaignState();
    auto Receipt = LongCampaign.State.ExpeditionReceipts[0];
    for (int32 Index = 1; Index < SampleRunCount; ++Index)
    {
        Receipt.RunId = FGuid::NewGuid();
        Receipt.Report.Request.RunId = Receipt.RunId;
        LongCampaign.State.ExpeditionReceipts.Add(Receipt);
    }
    LongCampaign.State.Warehouse.FindChecked(Ore) = BagRow.OriginalCount * SampleRunCount;
    LongCampaign.State.PendingExpeditionResultRunId = Receipt.RunId;
    if (TestTrue(TEXT("Long campaign encodes with every receipt"), EncodeCampaignBank(LongCampaign)))
    {
        AddInfo(FString::Printf(TEXT("Synthetic campaign with %d full receipts: %d bytes of %d allowed."),
            SampleRunCount, LongCampaign.Bytes.Num(), MaxCampaignSlotBytes));
        const auto Decoded = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(LongCampaign.Bytes)});
        TestTrue(TEXT("Long campaign decodes"), Decoded.Status == EBankStatus::Valid);
        TestEqual(TEXT("Long campaign retains retry IDs"), Decoded.State.ExpeditionReceipts.Num(), SampleRunCount);
        TestEqual(TEXT("Long campaign retains the latest unread report"), Decoded.State.PendingExpeditionResultRunId, Receipt.RunId);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignRetentionTest, "GirlSavior.Save.Campaign.SettlementHistoryRetention",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignRetentionTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    using FCommit = EGirlSaviorCampaignCommitResult;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open clean campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    FGirlSaviorExpeditionSettlementRequest First;
    First.RunId = FGuid(0x9CC64403, 0x8432441A, 0x98114D10, 0x28207DDE);
    First.MissionId = TEXT("Warehouse_3");
    First.MissionName = NSLOCTEXT("Retention", "Warehouse", "Old Warehouse");
    First.Objective.ObjectiveId = TEXT("Warehouse.Weapon");
    TSet<FName> Materials;
    for (const TCHAR* Id : {TEXT("Ore"), TEXT("Wire"), TEXT("Cloth"), TEXT("Steel"), TEXT("Copper"), TEXT("Gears")})
    {
        auto& Row = First.BagRows.AddDefaulted_GetRef();
        Row.MaterialId = Id;
        Row.DisplayName = FText::AsCultureInvariant(Id);
        Row.OriginalCount = 3;
        Materials.Add(Row.MaterialId);
    }
    FGuid CampaignId = Campaign->GetCampaignId();
    TestTrue(TEXT("Version one intent retains its byte format across process and engine restarts"),
        HashExpeditionIntentV1(First) == FBlake3Hash(ANSITEXTVIEW("6cfab7eb1dab1dc65b8d12b87855178922b2c4694f1500d0a0d1519007bfab78")));
    const auto Commit = [&](const FGirlSaviorExpeditionSettlementRequest& Request)
    {
        return Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, Materials, Error);
    };
    if (!TestEqual(TEXT("Create authentic result with six material rows"), Commit(First), FCommit::Applied))
    {
        return false;
    }
    // Pin logical identities so a captured byte fixture can be replayed across builds.
    CampaignId = FGuid(0x3E8179E1, 0x82934E05, 0x883F5481, 0x19527D22);
    FBank Old;
    Old.CampaignId = CampaignId;
    Old.Generation = 2;
    Old.State = *Campaign->GetCommittedCampaignState();
    Old.State.PendingExpeditionResultRunId.Invalidate();
    auto Template = Old.State.ExpeditionReceipts[0];
    const auto AddReceipt = [&]
    {
        Template.RunId = FGuid(0xDEB718A3, 0x3FFC4BC0, 0xB44A967D, Old.State.ExpeditionReceipts.Num());
        Template.Report.Request.RunId = Template.RunId;
        Old.State.ExpeditionReceipts.Add(Template);
    };
    if (!TestTrue(TEXT("Encode history sample"), EncodeCampaignBank(Old)))
    {
        return false;
    }
    const int32 OneSize = Old.Bytes.Num();
    AddReceipt();
    if (!TestTrue(TEXT("Encode history sample"), EncodeCampaignBank(Old)))
    {
        return false;
    }
    const int32 ReceiptBytes = Old.Bytes.Num() - OneSize;
    if (!TestTrue(TEXT("Adding a report grows the serialized history"), ReceiptBytes > 0))
    {
        return false;
    }
    const int32 OldRuns = 1 + (MaxCampaignSlotBytes - OneSize) / ReceiptBytes;
    while (Old.State.ExpeditionReceipts.Num() < OldRuns)
    {
        AddReceipt();
    }
    for (const auto& Row : First.BagRows)
    {
        Old.State.Warehouse.FindChecked(Row.MaterialId) = OldRuns * Row.OriginalCount;
    }
    Old.Generation = OldRuns * 2;
    const double EncodeStart = FPlatformTime::Seconds();
    if (!TestTrue(TEXT("Encode full history just below the size guard"), EncodeCampaignBank(Old)))
    {
        return false;
    }
    const double OldEncodeMs = (FPlatformTime::Seconds() - EncodeStart) * 1000;
    SetEnvelopeSchema(Old.Bytes, 4);
    FString BenchmarkFile;
    if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorCampaignHistoryBenchmarkFile="), BenchmarkFile))
    {
        auto& Files = IFileManager::Get();
        const bool bLoadedOrCaptured = Files.FileExists(*BenchmarkFile)
            ? Files.FileSize(*BenchmarkFile) == Old.Bytes.Num() && FFileHelper::LoadFileToArray(Old.Bytes, *BenchmarkFile)
            : FFileHelper::SaveArrayToFile(Old.Bytes, *BenchmarkFile, &Files, FILEWRITE_NoReplaceExisting);
        if (!TestTrue(TEXT("Capture or replay the requested history benchmark bytes"), bLoadedOrCaptured))
        {
            return false;
        }
    }
    const FString SlotA = Fixture.SlotName(false, 'A');
    const FString SlotB = Fixture.SlotName(false, 'B');
    Fixture.Banks->BytesBySlot.Reset();
    Fixture.Banks->BytesBySlot.Add(SlotA, Old.Bytes);
    auto OlderPartner = Old.Bytes;
    const auto SetGeneration = [](TArray<uint8>& Bytes, int64 Generation)
    {
        for (int32 Byte = 0; Byte < 8; ++Byte)
        {
            Bytes[8 + Byte] = static_cast<uint8>(Generation >> (8 * Byte));
        }
        SetEnvelopeSchema(Bytes, 4);
    };
    SetGeneration(OlderPartner, Old.Generation - 1);
    Fixture.Banks->BytesBySlot.Add(SlotB, OlderPartner);
    AddInfo(FString::Printf(TEXT("Old A/B BLAKE3 %s %s"), *LexToString(FBlake3::HashBuffer(Old.Bytes.GetData(), Old.Bytes.Num())),
        *LexToString(FBlake3::HashBuffer(OlderPartner.GetData(), OlderPartner.Num()))));
    Fixture.Banks->WriteAttempts = 0;
    Campaign = Fixture.NewCampaign();
    const double CampStart = FPlatformTime::Seconds();
    if (!TestEqual(TEXT("Open two large existing banks in Camp"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    const double CampMs = (FPlatformTime::Seconds() - CampStart) * 1000;
    TestTrue(TEXT("Camp preparation preserves both old byte streams"), Fixture.Banks->WriteAttempts == 0
        && Fixture.Banks->BytesBySlot.FindChecked(SlotA) == Old.Bytes && Fixture.Banks->BytesBySlot.FindChecked(SlotB) == OlderPartner);
    TestEqual(TEXT("Public read view retains the verified old full reports"), Campaign->GetCommittedCampaignState()->ExpeditionReceipts.Num(), OldRuns);
    FGirlSaviorRescueObjectiveReceipt InExpedition;
    InExpedition.RunId = FGuid(0xBB97B9B0, 0x284E419C, 0xA97E2251, 0xE62CDC81);
    InExpedition.MissionId = TEXT("Rescue.Liora");
    InExpedition.HeroineId = TEXT("Liora");
    InExpedition.Awards.Add({First.BagRows[0].MaterialId, 1});
    FGirlSaviorRescueObjectiveReceipt Evacuated;
    const auto RescueCommit = [&]
    {
        return Campaign->TryCommitRescueObjective(*Fixture.Table, CampaignId, InExpedition, Evacuated, Error);
    };
    auto& Partner = Fixture.Banks->BytesBySlot.FindChecked(SlotB);
    SetEnvelopeSchema(Partner, UGirlSaviorCampaignSaveGame::CurrentSchemaVersion + 1);
    TestEqual(TEXT("Changed future partner cannot be overwritten"), RescueCommit(), FCommit::Uncertain);
    Partner = OlderPartner;
    SetGeneration(Partner, Old.Generation + 1);
    const auto BeforeNewer = GetCampaignHistoryWorkForTests();
    TestEqual(TEXT("Unfamiliar newer partner cannot be overwritten"), RescueCommit(), FCommit::Uncertain);
    TestEqual(TEXT("Unfamiliar supported partner is fully decoded"), GetCampaignHistoryWorkForTests().PayloadsDecoded - BeforeNewer.PayloadsDecoded, int64{1});
    TestEqual(TEXT("Changed partners do not dispatch a write"), Fixture.Banks->WriteAttempts, 0);
    Partner = OlderPartner;
    const auto BeforeRescue = GetCampaignHistoryWorkForTests();
    const double RescueStart = FPlatformTime::Seconds();
    TestEqual(TEXT("Active rescue commits against original pair"), RescueCommit(), FCommit::Applied);
    const double RescueMs = (FPlatformTime::Seconds() - RescueStart) * 1000;
    const auto AfterRescue = GetCampaignHistoryWorkForTests();
    AddInfo(FString::Printf(TEXT("Old A/B %d reports each: Camp %.2f ms; active rescue %.2f ms, payloads decoded %lld, receipts archived %lld (injected byte store)"),
        OldRuns, CampMs, RescueMs, AfterRescue.PayloadsDecoded - BeforeRescue.PayloadsDecoded, AfterRescue.ReceiptsArchived - BeforeRescue.ReceiptsArchived));
    TestEqual(TEXT("Active rescue avoids repeated old payload deserialization"), AfterRescue.PayloadsDecoded - BeforeRescue.PayloadsDecoded, int64{0});
    TestEqual(TEXT("Active rescue uses history already compacted in Camp"), AfterRescue.ReceiptsArchived - BeforeRescue.ReceiptsArchived, int64{0});
    TestEqual(TEXT("First verified rescue switches to a compact published view"), Campaign->GetCommittedCampaignState()->ExpeditionReceipts.Num(), 8);
    const auto BeforeRotation = GetCampaignHistoryWorkForTests();
    TestEqual(TEXT("A subsequent change targets the previously active v4 bank"), Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(false), Error), FCommit::Applied);
    TestEqual(TEXT("A bank previously active in this session retains its classification"), GetCampaignHistoryWorkForTests().PayloadsDecoded - BeforeRotation.PayloadsDecoded, int64{0});
    Fixture.Banks->BytesBySlot.Add(SlotA, Old.Bytes);
    Fixture.Banks->BytesBySlot.Add(SlotB, {0, 1, 2});
    Fixture.Banks->WriteAttempts = 0;
    Campaign = Fixture.NewCampaign();
    TestEqual(TEXT("Damaged partner requires recovery"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::RecoveryRequired);
    const auto* Recovery = Campaign->GetRecoveryOffer();
    if (!TestNotNull(TEXT("Old campaign offers explicit recovery"), Recovery))
    {
        return false;
    }
    const auto Offer = *Recovery;
    if (!TestTrue(TEXT("Recheck and select the old campaign"), Campaign->ConfirmCampaignRecovery(*Fixture.Table, Offer, Error)))
    {
        return false;
    }
    TestEqual(TEXT("Recovery confirmation and preparation are read-only"), Fixture.Banks->WriteAttempts, 0);
    const auto BeforeRecoveredRescue = GetCampaignHistoryWorkForTests();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Failed rescue after recovery leaves the old view intact"), RescueCommit(), FCommit::FailedUnchanged);
    TestEqual(TEXT("Retain original reports after uninstalled rescue"), Campaign->GetCommittedCampaignState()->ExpeditionReceipts.Num(), OldRuns);
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    TestEqual(TEXT("Retry rescue after recovery"), RescueCommit(), FCommit::Applied);
    TestEqual(TEXT("Confirmed recovery prepares old receipts before either gameplay attempt"),
        GetCampaignHistoryWorkForTests().ReceiptsArchived - BeforeRecoveredRescue.ReceiptsArchived, int64{0});

    Fixture.Banks->BytesBySlot.Reset();
    Fixture.Banks->BytesBySlot.Add(SlotA, Old.Bytes);
    Fixture.Banks->WriteAttempts = 0;
    Campaign = Fixture.NewCampaign();
    const double LoadStart = FPlatformTime::Seconds();
    if (!TestEqual(TEXT("Read v4 bank"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    const double OldReadMs = (FPlatformTime::Seconds() - LoadStart) * 1000;
    TestEqual(TEXT("Loading v4 performs no writes"), Fixture.Banks->WriteAttempts, 0);
    AddInfo(FString::Printf(TEXT("v4 %d six-row reports, %d bytes, marginal %d bytes, encode %.2f ms, open %.2f ms"),
        OldRuns, Old.Bytes.Num(), ReceiptBytes, OldEncodeMs, OldReadMs));
    auto Next = First;
    Next.RunId = FGuid::NewGuid();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    const double MigrationStart = FPlatformTime::Seconds();
    if (!TestEqual(TEXT("Near-full v4 accepts another result and reaches interrupted readback"), Commit(Next), FCommit::Uncertain))
    {
        return false;
    }
    TestTrue(TEXT("Original bank bytes survive interrupted migration"), Fixture.Banks->BytesBySlot.FindChecked(SlotA) == Old.Bytes);
    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    if (!TestEqual(TEXT("Retry verifies the frozen migration bytes"), Commit(Next), FCommit::Applied))
    {
        return false;
    }
    const double MigrateMs = (FPlatformTime::Seconds() - MigrationStart) * 1000;
    const auto& Compact = Fixture.Banks->BytesBySlot.FindChecked(SlotB);
    TestTrue(TEXT("Compact snapshot releases over 90 percent of this bank"), Compact.Num() < Old.Bytes.Num() / 10);
    TestEqual(TEXT("Eight most recent full reports retained"), Campaign->GetCommittedCampaignState()->ExpeditionReceipts.Num(), 8);
    AddInfo(FString::Printf(TEXT("Migrated snapshot %d bytes, uncertain commit and recovery %.2f ms"), Compact.Num(), MigrateMs));
#if PLATFORM_WINDOWS
    const FString DiskPrefix = SlotA.LeftChop(2);
    auto Disk = MakeGirlSaviorLocalCampaignSlotStorage(DiskPrefix, Error);
    if (!TestTrue(TEXT("Acquire isolated local disk slots"), Disk.IsValid()))
    {
        return false;
    }
    ON_SCOPE_EXIT { Disk->DeleteForReset(SlotA); Disk->DeleteForReset(SlotB); };
    const auto MeasureDisk = [&](const FString& Slot, const TArray<uint8>& Bytes)
    {
        const double Start = FPlatformTime::Seconds();
        TestTrue(TEXT("Write measured bank"), Disk->Write(Slot, Bytes));
        const double Written = FPlatformTime::Seconds();
        auto Read = Disk->Read(Slot);
        const double ReadAt = FPlatformTime::Seconds();
        TestTrue(TEXT("Disk read preserves all bytes"), Read.Bytes == Bytes);
        auto Decoded = DecodeCampaignBank(MoveTemp(Read));
        TestTrue(TEXT("Verify decoded disk bank"), Decoded.Status == EBankStatus::Valid);
        AddInfo(FString::Printf(TEXT("Game-thread disk sample %d bytes, write %.2f ms, read %.2f ms, compare+decode %.2f ms"),
            Bytes.Num(), (Written - Start) * 1000, (ReadAt - Written) * 1000, (FPlatformTime::Seconds() - ReadAt) * 1000));
        if (!Decoded.State.ArchivedExpeditionIntentsV1.IsEmpty())
        {
            const double EncodeAt = FPlatformTime::Seconds();
            TestTrue(TEXT("Re-encode compact snapshot"), EncodeCampaignBank(Decoded));
            const double EncodeMs = (FPlatformTime::Seconds() - EncodeAt) * 1000;
            const int32 CompleteBytes = Decoded.Bytes.Num();
            Decoded.State.ArchivedExpeditionIntentsV1.Pop();
            TestTrue(TEXT("Encode one fewer archival key for measurement"), EncodeCampaignBank(Decoded));
            const int32 KeyBytes = CompleteBytes - Decoded.Bytes.Num();
            TestEqual(TEXT("One durable archived identity occupies 48 bytes"), KeyBytes, 48);
            AddInfo(FString::Printf(TEXT("v6 head re-encode %.2f ms; hot-tail marginal %d bytes; tail seals at %d IDs"),
                EncodeMs, KeyBytes, IntentsPerPage));
        }
    };
    MeasureDisk(SlotA, Old.Bytes);
    MeasureDisk(SlotB, Compact);
#endif
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Restart into compact bank"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }
    TestEqual(TEXT("Acknowledge new report after restart"), Campaign->TryAcknowledgeExpeditionResult(
        *Fixture.Table, CampaignId, Next.RunId, Error), FCommit::Applied);
    const int32 Writes = Fixture.Banks->WriteAttempts;
    First.MissionId = TEXT("wareHOUSE_3");
    TestEqual(TEXT("Exact archived intent with case-equivalent names replays"), Commit(First), FCommit::AlreadyApplied);
    auto Changed = First;
    Changed.BagRows.Swap(0, 1);
    TestEqual(TEXT("Changed bag order conflicts"), Commit(Changed), FCommit::Rejected);
    Changed = First;
    Changed.MissionName = NSLOCTEXT("DifferentHistory", "Warehouse", "Old Warehouse");
    TestEqual(TEXT("Same display with different text history conflicts"), Commit(Changed), FCommit::Rejected);
    FGirlSaviorExpeditionReceipt Legacy;
    Legacy.RunId = First.RunId;
    Legacy.MissionId = First.MissionId;
    TestEqual(TEXT("Credit-only command cannot reuse archived run"), Campaign->TryCommitLegacyExpeditionCredits(
        *Fixture.Table, CampaignId, Legacy, Materials, Error), FCommit::Rejected);
    FGirlSaviorRescueObjectiveReceipt Rescue;
    Rescue.RunId = First.RunId;
    Rescue.MissionId = First.MissionId;
    Rescue.HeroineId = TEXT("Liora");
    Rescue.Awards.Add({First.BagRows[0].MaterialId, 1});
    FGirlSaviorRescueObjectiveReceipt Verified;
    TestEqual(TEXT("Rescue cannot claim archived run"), Campaign->TryCommitRescueObjective(
        *Fixture.Table, CampaignId, Rescue, Verified, Error), FCommit::Rejected);
    TestEqual(TEXT("All historical commands leave both banks untouched"), Fixture.Banks->WriteAttempts, Writes);
    for (const auto& Row : First.BagRows)
    {
        TestEqual(TEXT("Each material credited exactly once per run"),
            Campaign->GetCommittedCampaignState()->Warehouse.FindRef(Row.MaterialId), (OldRuns + 1) * Row.OriginalCount);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignLegacyArchiveTest, "GirlSavior.Save.Campaign.TypedCreditHistory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignLegacyArchiveTest::RunTest(const FString& Parameters)
{
    using FCommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    Campaign->EnsureCampaignLoaded(*Fixture.Table, Error);
    const auto Id = Campaign->GetCampaignId();
    FGirlSaviorExpeditionReceipt First;
    First.RunId = FGuid::NewGuid();
    First.MissionId = TEXT("RepeatVault");
    First.ExtractedWeaponId = CampaignTestShotgun;
    First.ResourceCredits.Add(TEXT("Ore"), 2);
    const TSet<FName> Resources{TEXT("Ore")};
    const auto Credit = [&](const FGirlSaviorExpeditionReceipt& Receipt)
    {
        return Campaign->TryCommitLegacyExpeditionCredits(*Fixture.Table, Id, Receipt, Resources, Error);
    };
    auto Second = First;
    Second.RunId = FGuid::NewGuid();
    if (!TestEqual(TEXT("First delivery"), Credit(First), FCommit::Applied)
        || !TestEqual(TEXT("Repeat presentation"), Credit(Second), FCommit::Applied))
    {
        return false;
    }
    for (int32 Index = 0; Index < 12; ++Index)
    {
        auto Later = First;
        Later.RunId = FGuid::NewGuid();
        if (!TestEqual(TEXT("Subsequent delivery"), Credit(Later), FCommit::Applied)) { return false; }
    }
    Campaign = Fixture.NewCampaign();
    Campaign->EnsureCampaignLoaded(*Fixture.Table, Error);
    const auto& Hot = Campaign->GetCommittedCampaignState()->ExpeditionReceipts;
    TestTrue(TEXT("First delivery remains complete"), Hot.ContainsByPredicate([&](const auto& R){ return R.RunId == First.RunId; }));
    TestFalse(TEXT("Older repeat presentation leaves the snapshot"), Hot.ContainsByPredicate([&](const auto& R){ return R.RunId == Second.RunId; }));
    TestEqual(TEXT("Archived credit matches including weapon and rewards"), Credit(Second), FCommit::AlreadyApplied);
    Second.ResourceCredits[TEXT("Ore")] = 3;
    TestEqual(TEXT("Altered historical credit conflicts"), Credit(Second), FCommit::Rejected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignLargePageMigrationTest, "GirlSavior.Save.Campaign.BeyondV5Capacity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignLargePageMigrationTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    using FCommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    const auto Banks = Fixture.Banks;
    const FString A = Fixture.SlotName(false, 'A'), B = Fixture.SlotName(false, 'B');
    FText Error;
    FBank Seed;
    Seed.CampaignId = FGuid::NewGuid();
    Seed.Generation = 12;
    if (!TestTrue(TEXT("Create old envelope header"), EncodeCampaignBank(Seed))) { return false; }
    auto* Old = NewObject<UGirlSaviorCampaignSaveGame>();
    auto& Keys = Old->Campaign.ArchivedExpeditionIntentsV1;
    FGirlSaviorExpeditionSettlementRequest First;
    First.RunId = FGuid(1, 2, 3, 0);
    First.MissionId = TEXT("Warehouse");
    First.MissionName = FText::AsCultureInvariant(TEXT("Warehouse"));
    First.Objective.ObjectiveId = TEXT("Find");
    Keys.Add({First.RunId, HashExpeditionIntentV1(First)});
    TArray<uint8> Payload;
    if (!TestTrue(TEXT("Measure v5-shaped payload size"), UGameplayStatics::SaveGameToMemory(Old, Payload))) { return false; }
    const int32 Count = 1 + (MaxCampaignPayloadBytes - Payload.Num()) / 48;
    Keys.Reserve(Count);
    for (int32 Run = 1; Run < Count; ++Run)
    {
        Keys.Add({FGuid(1, 2, 3, Run), FBlake3::HashBuffer(&Run, sizeof(Run))});
    }
    if (!TestTrue(TEXT("Serialize near-capacity v5 keys"), UGameplayStatics::SaveGameToMemory(Old, Payload)
        && Payload.Num() <= MaxCampaignPayloadBytes && MaxCampaignPayloadBytes - Payload.Num() < 48)) { return false; }
    Seed.Bytes.SetNum(CampaignHeaderBytes);
    for (int32 Byte = 0; Byte < 4; ++Byte) { Seed.Bytes[32 + Byte] = static_cast<uint8>(Payload.Num() >> (Byte * 8)); }
    Seed.Bytes.Append(Payload);
    SetEnvelopeSchema(Seed.Bytes, 5);
    Banks->BytesBySlot.Add(A, Seed.Bytes);
    auto* Campaign = Fixture.NewCampaign();
    const double Start = FPlatformTime::Seconds();
    if (!TestEqual(TEXT("Open near-capacity v5"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready)) { return false; }
    const double Opened = FPlatformTime::Seconds();
    TestEqual(TEXT("Preparing all old archive pages does not write or change generation"), Banks->WriteAttempts, 0);
    TestEqual(TEXT("Original v5 view remains intact"), Campaign->GetCommittedCampaignState()->ArchivedExpeditionIntentsV1.Num(), Count);
    auto Request = First;
    Request.RunId = FGuid::NewGuid();
    const auto Commit = [&](const auto& Expected){ return Campaign->TryCommitExpeditionResult(*Fixture.Table, Seed.CampaignId, Expected, {}, Error); };
    if (!TestEqual(TEXT("First command migrates and publishes pending result"), Commit(Request), FCommit::Applied)) { return false; }
    const double Written = FPlatformTime::Seconds();
    int64 PageBytes = 0;
    int32 PageCopies = 0;
    for (const auto& Pair : Banks->BytesBySlot)
    {
        if (Pair.Key.Contains(TEXT("_H_"))) { PageBytes += Pair.Value.Num(); ++PageCopies; }
    }
    TestEqual(TEXT("Every sealed page has two copies"), PageCopies, 2 * FMath::DivideAndRoundUp(Count / IntentsPerPage, MaxMigrationPageIntents / IntentsPerPage));
    const auto MigratedHead = Banks->BytesBySlot[B];
    TestTrue(TEXT("v6 head is small beside the prior snapshot"), MigratedHead.Num() < 256 * 1024);
    TestEqual(TEXT("Detect exact oldest full intent"), Commit(First), FCommit::AlreadyApplied);
    auto Conflict = First;
    Conflict.MissionId = TEXT("Other");
    TestEqual(TEXT("Reject modified oldest intent"), Commit(Conflict), FCommit::Rejected);
    const int32 ReadsBefore = Banks->PageReads;
    for (int32 Run = 0; Run < 128; ++Run)
    {
        if (!TestEqual(TEXT("Acknowledge pending report"), Campaign->TryAcknowledgeExpeditionResult(
            *Fixture.Table, Seed.CampaignId, Request.RunId, Error), FCommit::Applied)) { return false; }
        Request.RunId = FGuid::NewGuid();
        if (!TestEqual(TEXT("Add settlement after original bank was full"), Commit(Request), FCommit::Applied)) { return false; }
    }
    TestTrue(TEXT("Logical historical IDs alone now exceed the old snapshot size"),
        int64(Count + 128 - RecentOrdinaryReports) * 48 > MaxCampaignPayloadBytes);
    TestTrue(TEXT("Steady writes only touch newly sealed pages"), Banks->PageReads - ReadsBefore <= 6);
    Campaign->Deinitialize();
    Campaign = Fixture.NewCampaign();
    const double ReloadStart = FPlatformTime::Seconds();
    if (!TestEqual(TEXT("Cold restart after exceeding prior capacity"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready)) { return false; }
    const double Reloaded = FPlatformTime::Seconds();
    const auto* Pending = Campaign->GetPendingExpeditionResult();
    TestTrue(TEXT("Newest report survives cold restart"), Pending && Pending->RunId == Request.RunId);
    TestEqual(TEXT("Oldest exact retry after cold restart"), Commit(First), FCommit::AlreadyApplied);
    TestEqual(TEXT("Oldest changed retry after cold restart"), Commit(Conflict), FCommit::Rejected);
    TestEqual(TEXT("Acknowledge the restored report"), Campaign->TryAcknowledgeExpeditionResult(
        *Fixture.Table, Seed.CampaignId, Request.RunId, Error), FCommit::Applied);
    AddInfo(FString::Printf(TEXT("v5 %d IDs / %d bytes; Camp %.2f ms; first v6 commit %.2f ms; %d mirrored pages / %lld bytes; head %d bytes; cold A/B %.2f ms (injected byte store)."),
        Count, Seed.Bytes.Num(), (Opened - Start)*1000, (Written - Opened)*1000, PageCopies/2, PageBytes, MigratedHead.Num(), (Reloaded - ReloadStart)*1000));
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorHistoryDiskBenchmark")))
    {
        const FString Prefix = A.LeftChop(2);
        auto Disk = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
        if (!TestTrue(TEXT("Acquire isolated migration benchmark namespace"), Disk.IsValid()
            && Disk->Read(A).Status == EGirlSaviorSlotReadStatus::Missing && Disk->Read(B).Status == EGirlSaviorSlotReadStatus::Missing))
        {
            return false;
        }
        auto* DiskCampaign = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
        ON_SCOPE_EXIT
        {
            DiskCampaign->Deinitialize();
            Disk.Reset();
            auto Cleanup = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
            TestTrue(TEXT("Clear only the benchmark namespace"), Cleanup && Cleanup->DeleteForReset(A)
                && Cleanup->DeleteForReset(B) && Cleanup->DeleteHistoryForReset(Prefix));
        };
        if (!TestTrue(TEXT("Seed measured legacy disk bank"), Disk->Write(A, Seed.Bytes))) { return false; }
        DiskCampaign->SetStorageForTests(MoveTemp(Disk), Fixture.Namespace);
        const double DiskStart = FPlatformTime::Seconds();
        if (!TestEqual(TEXT("Open disk-backed near-limit bank"), DiskCampaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready)) { return false; }
        const double DiskOpened = FPlatformTime::Seconds();
        if (!TestEqual(TEXT("Persist mirrored migration on Win64"), DiskCampaign->TryCommitExpeditionResult(
            *Fixture.Table, Seed.CampaignId, Request, {}, Error), FCommit::Applied)) { return false; }
        const double DiskMigrated = FPlatformTime::Seconds();
        if (!TestEqual(TEXT("Acknowledge without rewriting immutable pages"), DiskCampaign->TryAcknowledgeExpeditionResult(
            *Fixture.Table, Seed.CampaignId, Request.RunId, Error), FCommit::Applied)) { return false; }
        const double DiskAcknowledged = FPlatformTime::Seconds();
        DiskCampaign->Deinitialize();
        Disk = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
        if (!TestTrue(TEXT("Reacquire benchmark disk namespace"), Disk.IsValid())) { return false; }
        DiskCampaign->SetStorageForTests(MoveTemp(Disk), Fixture.Namespace);
        const double DiskReloadStart = FPlatformTime::Seconds();
        if (!TestEqual(TEXT("Mount entire Win64 archive"), DiskCampaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready)) { return false; }
        AddInfo(FString::Printf(TEXT("Win64 %d mirrored pages: old Camp %.2f ms; first commit %.2f ms; first acknowledgement %.2f ms; cold A/B mount %.2f ms"),
            PageCopies / 2, (DiskOpened-DiskStart)*1000, (DiskMigrated-DiskOpened)*1000,
            (DiskAcknowledged-DiskMigrated)*1000, (FPlatformTime::Seconds()-DiskReloadStart)*1000));
    }
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignHistoryPageTest, "GirlSavior.Save.Campaign.HistoryPageTransactions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignHistoryPageTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    using FCommit = EGirlSaviorCampaignCommitResult;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    FCampaignSaveFixture Fixture;
    const auto Banks = Fixture.Banks;
    const FGuid Id = FGuid::NewGuid();
    const FString A = Fixture.SlotName(false, 'A'), B = Fixture.SlotName(false, 'B');
    const FString Prefix = A.LeftChop(2);
    FBank Base;
    Base.CampaignId = Id;
    Base.Generation = 1;
    FGirlSaviorExpeditionReceipt Credit;
    Credit.MissionId = TEXT("Supply");
    Credit.ResourceCredits.Add(TEXT("Ore"), 2);
    Credit.ResourceCredits.Add(TEXT("Wire"), 1);
    const TSet<FName> Resources{TEXT("Ore"), TEXT("Wire")};
    FGirlSaviorExpeditionReceipt OldCredit;
    for (int32 Row = 0; Row < IntentsPerPage - 1; ++Row)
    {
        Credit.RunId = FGuid::NewGuid();
        Base.State.ArchivedCreditIntentsV1.Add({Credit.RunId, HashLegacyCreditsV1(Credit)});
        if (!Row) { OldCredit = Credit; }
    }
    for (int32 Row = 0; Row < RecentOrdinaryReports; ++Row)
    {
        Credit.RunId = FGuid::NewGuid();
        Base.State.ExpeditionReceipts.Add(Credit);
    }
    Credit.RunId = FGuid::NewGuid();
    if (!TestTrue(TEXT("Encode head just below page boundary"), EncodeCampaignBank(Base))) { return false; }
    Banks->BytesBySlot.Add(A, Base.Bytes);
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    auto Open = [&] { Campaign = Fixture.NewCampaign(); return Campaign->EnsureCampaignLoaded(*Fixture.Table, Error); };
    auto Commit = [&] { return Campaign->TryCommitLegacyExpeditionCredits(*Fixture.Table, Id, Credit, Resources, Error); };
    TestEqual(TEXT("Open clean first head"), Open(), FLoad::Ready);
    Banks->HistoryWriteFault = ECampaignTestWriteFault::WritePartialRecord;
    TestEqual(TEXT("Incomplete page leaves the head unchanged"), Commit(), FCommit::FailedUnchanged);
    TestEqual(TEXT("No new head was attempted"), Banks->HeadWrites, 0);
    Banks->UnavailableSlots.Add(A);
    Banks->HistoryWriteFault = ECampaignTestWriteFault::None;
    TestEqual(TEXT("Exact retry still checks current base"), Commit(), FCommit::Uncertain);
    Banks->UnavailableSlots.Reset();
    Banks->HistoryWriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("Unreadable staged page cannot publish"), Commit(), FCommit::FailedUnchanged);
    TestEqual(TEXT("Orphan remains invisible on restart"), Open(), FLoad::Ready);
    TestEqual(TEXT("Orphan cannot publish its credit"), Campaign->GetCommittedCampaignState()->Warehouse.FindRef(TEXT("Ore")), 0);
    Banks->UnavailableSlots.Reset();
    Banks->HistoryWriteFault = ECampaignTestWriteFault::None;
    Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("Verified pages survive an uninstalled head"), Commit(), FCommit::FailedUnchanged);
    TestTrue(TEXT("Previous base remains exact"), Banks->BytesBySlot.FindChecked(A) == Base.Bytes);
    Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("Unknown head readback is uncertain"), Commit(), FCommit::Uncertain);
    Banks->WriteFault = ECampaignTestWriteFault::None;
    Banks->UnavailableSlots.Reset();
    TestEqual(TEXT("Reconcile exact installed head"), Commit(), FCommit::Applied);
    const FString Hash = Campaign->GetCommittedCampaignState()->HistoryPageRoot;
    const FString CopyA = Prefix + TEXT("_H_") + Hash + TEXT("_A");
    const FString CopyB = Prefix + TEXT("_H_") + Hash + TEXT("_B");
    if (!TestTrue(TEXT("Two independent verified page copies"), Banks->BytesBySlot.Contains(CopyA)
        && Banks->BytesBySlot.Contains(CopyB) && Banks->BytesBySlot[CopyA] == Banks->BytesBySlot[CopyB])) { return false; }
    const auto Page = Banks->BytesBySlot[CopyA];
    const auto Head = Banks->BytesBySlot.FindChecked(B);
    Banks->BytesBySlot.Remove(CopyA);
    TestEqual(TEXT("Reopen using second copy only"), Open(), FLoad::Ready);
    Banks->BytesBySlot.Add(CopyA, {1, 0});
    TestEqual(TEXT("Corrupt first copy falls back to intact second"), Open(), FLoad::Ready);
    OldCredit.ResourceCredits.Reset();
    OldCredit.ResourceCredits.Add(TEXT("wire"), 1);
    OldCredit.ResourceCredits.Add(TEXT("ore"), 2);
    TestEqual(TEXT("Historical credit matches reordered keys across a page boundary"), Campaign->TryCommitLegacyExpeditionCredits(
        *Fixture.Table, Id, OldCredit, {}, Error), FCommit::AlreadyApplied);
    OldCredit.ResourceCredits[TEXT("Ore")] = 17;
    TestEqual(TEXT("Historical credit conflict"), Campaign->TryCommitLegacyExpeditionCredits(
        *Fixture.Table, Id, OldCredit, Resources, Error), FCommit::Rejected);
    FGirlSaviorExpeditionSettlementRequest CrossKind;
    CrossKind.RunId = OldCredit.RunId;
    CrossKind.MissionId = OldCredit.MissionId;
    TestEqual(TEXT("Typed full settlement cannot reuse archived credit"), Campaign->TryCommitExpeditionResult(
        *Fixture.Table, Id, CrossKind, {}, Error), FCommit::Rejected);
    Banks->UnavailableSlots.Add(CopyB);
    TestEqual(TEXT("Unavailable remaining copy blocks version selection"), Open(), FLoad::Unavailable);
    Banks->UnavailableSlots.Reset();
    Banks->BytesBySlot.Remove(CopyB);
    TestEqual(TEXT("Two missing or corrupt copies require explicit fallback"), Open(), FLoad::RecoveryRequired);
    const auto* Recovery = Campaign->GetRecoveryOffer();
    if (!TestNotNull(TEXT("Previous independent root is offered"), Recovery)) { return false; }
    const auto Offer = *Recovery;
    if (!TestTrue(TEXT("Use previous root"), Campaign->ConfirmCampaignRecovery(*Fixture.Table, Offer, Error))) { return false; }
    TestTrue(TEXT("Recovered head has precisely its original root"), Campaign->GetCommittedCampaignState()->HistoryPageRoot.IsEmpty());
    Banks->BytesBySlot.Add(CopyB, Page);
    TestEqual(TEXT("Restored newer companion cannot be overwritten with a stale damage classification"), Commit(), FCommit::Uncertain);
    TestTrue(TEXT("Newer header remains untouched"), Banks->BytesBySlot.FindChecked(B) == Head);
    Banks->BytesBySlot.Add(CopyA, Page);
    TestEqual(TEXT("Reopen healed newest generation"), Open(), FLoad::Ready);
    const int32 PageReads = Banks->PageReads;
    TestEqual(TEXT("Normal change with existing history"), Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(false), Error), FCommit::Applied);
    TestEqual(TEXT("Normal unchanged-root commit does not traverse any page"), Banks->PageReads, PageReads);
    FBank Foreign;
    Foreign.CampaignId = FGuid::NewGuid();
    Foreign.Generation = 4;
    Foreign.State.HistoryPageRoot = Hash;
    TestTrue(TEXT("Encode foreign reference fixture"), EncodeCampaignBank(Foreign));
    Banks->BytesBySlot.Reset();
    Banks->BytesBySlot.Add(A, Foreign.Bytes);
    Banks->BytesBySlot.Add(CopyA, Page);
    TestEqual(TEXT("Another campaign's valid page cannot mount"), Open(), FLoad::Damaged);

    Banks->BytesBySlot.Add(A, Base.Bytes);
    Banks->BytesBySlot.Add(B, Head);
    TestEqual(TEXT("Restore pair for partial reset"), Open(), FLoad::Ready);
    Banks->RefuseDeleteSlot = B;
    AddExpectedError(TEXT("Deferred campaign reset could not clear all banks"), EAutomationExpectedErrorFlags::Contains, 1);
    TestTrue(TEXT("Request isolated reset"), Campaign->RequestResetOnSessionEnd(Error));
    Campaign->Deinitialize();
    TestTrue(TEXT("Surviving active head keeps all referenced pages"), Banks->BytesBySlot.Contains(B) && Banks->BytesBySlot.Contains(CopyA));
    TestEqual(TEXT("Surviving head reopens"), Open(), FLoad::Ready);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignPinnedHistoryTest, "GirlSavior.Save.Campaign.PinnedSettlementHistory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignPinnedHistoryTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    using FCommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Open clean campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error),
        EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }
    const FGuid Id = Campaign->GetCampaignId();
    FGirlSaviorExpeditionReceipt Credits;
    Credits.RunId = FGuid::NewGuid();
    Credits.MissionId = TEXT("OldCredits");
    Credits.ResourceCredits.Add(TEXT("Ore"), 2);
    if (!TestEqual(TEXT("Record credit-only receipt"), Campaign->TryCommitLegacyExpeditionCredits(
        *Fixture.Table, Id, Credits, {TEXT("Ore")}, Error), FCommit::Applied))
    {
        return false;
    }
    FGirlSaviorRescueObjectiveReceipt Rescue;
    Rescue.RunId = FGuid::NewGuid();
    Rescue.MissionId = TEXT("Rescue.Liora");
    Rescue.HeroineId = TEXT("Liora");
    Rescue.Awards.Add({TEXT("Ore"), 1});
    FGirlSaviorRescueObjectiveReceipt Verified;
    if (!TestEqual(TEXT("Record verified rescue"), Campaign->TryCommitRescueObjective(
        *Fixture.Table, Id, Rescue, Verified, Error), FCommit::Applied))
    {
        return false;
    }
    FGirlSaviorExpeditionSettlementRequest RescueResult;
    RescueResult.RunId = Rescue.RunId;
    RescueResult.MissionId = Rescue.MissionId;
    RescueResult.MissionName = NSLOCTEXT("Retention", "Rescue", "Rescue Liora");
    RescueResult.RunType = EGirlSaviorExpeditionResultRunType::HeroineRescue;
    RescueResult.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::HeroineRescue;
    RescueResult.Objective.ObjectiveId = Rescue.HeroineId;
    RescueResult.Objective.bCompleted = true;
    const auto SettleAndAcknowledge = [&](const FGirlSaviorExpeditionSettlementRequest& Request)
    {
        return TestEqual(TEXT("Settle expedition"), Campaign->TryCommitExpeditionResult(
            *Fixture.Table, Id, Request, {}, Error), FCommit::Applied)
            && TestEqual(TEXT("Acknowledge result"), Campaign->TryAcknowledgeExpeditionResult(
                *Fixture.Table, Id, Request.RunId, Error), FCommit::Applied);
    };
    if (!SettleAndAcknowledge(RescueResult))
    {
        return false;
    }
    FGirlSaviorExpeditionSettlementRequest Weapon;
    Weapon.RunId = FGuid::NewGuid();
    Weapon.MissionId = TEXT("Vault");
    Weapon.MissionName = NSLOCTEXT("Retention", "Vault", "Vault");
    Weapon.Objective.ObjectiveId = CampaignTestShotgun;
    Weapon.Objective.bCompleted = true;
    auto& Find = Weapon.BagRows.AddDefaulted_GetRef().Find;
    Find.FindInstanceId = FGuid::NewGuid();
    Find.SourceId = TEXT("Crate");
    Find.DefinitionId = CampaignTestShotgun;
    if (!SettleAndAcknowledge(Weapon))
    {
        return false;
    }
    auto Ordinary = Weapon;
    Ordinary.BagRows.Reset();
    Ordinary.Objective.bCompleted = false;
    for (int32 Index = 0; Index < 12; ++Index)
    {
        Ordinary.RunId = FGuid::NewGuid();
        if (!SettleAndAcknowledge(Ordinary))
        {
            return false;
        }
    }
    Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reload pinned history"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error),
        EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }
    const auto& State = *Campaign->GetCommittedCampaignState();
    TestEqual(TEXT("Eight ordinary receipts plus rescue, weapon and credit-only"), State.ExpeditionReceipts.Num(), 11);
    TestEqual(TEXT("Four other ordinary receipts archived"), State.ArchivedExpeditionIntentsV1.Num(), 4);
    for (const auto& Expected : {RescueResult, Weapon})
    {
        const auto* Full = State.ExpeditionReceipts.FindByPredicate([&Expected](const auto& Receipt)
        {
            return Receipt.RunId == Expected.RunId && Receipt.bHasFullReport;
        });
        if (TestNotNull(TEXT("Pinned report remains full"), Full))
        {
            TestEqual(TEXT("Pinned request still replays"), Campaign->TryCommitExpeditionResult(
                *Fixture.Table, Id, Expected, {}, Error), FCommit::AlreadyApplied);
        }
    }
    TestEqual(TEXT("Legacy exact credit-only retry preserved"), Campaign->TryCommitLegacyExpeditionCredits(
        *Fixture.Table, Id, Credits, {}, Error), FCommit::AlreadyApplied);
    Credits.ResourceCredits[TEXT("Ore")]++;
    TestEqual(TEXT("Changed old credit amount rejected"), Campaign->TryCommitLegacyExpeditionCredits(
        *Fixture.Table, Id, Credits, {}, Error), FCommit::Rejected);
    FBank Invalid;
    Invalid.Generation = Campaign->GetGeneration();
    Invalid.CampaignId = Id;
    Invalid.State = State;
    if (Invalid.State.ArchivedExpeditionIntentsV1.IsEmpty())
    {
        return false;
    }
    const auto FirstArchived = Invalid.State.ArchivedExpeditionIntentsV1[0];
    Invalid.State.ArchivedExpeditionIntentsV1.Add(FirstArchived);
    TestFalse(TEXT("Duplicate archived keys fail validation"), EncodeCampaignBank(Invalid));
    Invalid.State.ArchivedExpeditionIntentsV1.Last().RunId = Weapon.RunId;
    TestFalse(TEXT("Full and archived keys cannot overlap"), EncodeCampaignBank(Invalid));
    Invalid.State.ArchivedExpeditionIntentsV1.Last().RunId = Rescue.RunId;
    TestFalse(TEXT("Rescue and archived keys cannot overlap"), EncodeCampaignBank(Invalid));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignV1MigrationTest, "GirlSavior.Save.Campaign.V1SettlementMigration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignV1MigrationTest::RunTest(const FString& Parameters)
{
    using FCommit = EGirlSaviorCampaignCommitResult;
    using FLoad = EGirlSaviorCampaignLoadStatus;
    // Unmodified bytes from the S3 packaged Win64 v1 settlement save. Keep this independent of the current writer.
    const FString V1Base64 = TEXT(
        "R1NBVgEAAAABAAAAAAAAADiLd2pJmtNChQAHtkfvM9VFCwAA9vCrpUdWQVMDAAAACgIAAPoDAAAFAAkAAAA5zZ4DEgAAACsrVUU1"
        "K1JlbGVhc2UtNS45AAMAAABfAAAAItVUnL5PJqhGByGU0IK0YSwAAACjXJFi90uOHMcSDqP3nSHILAAAACQNQMx7Tungg6L5myfA"
        "wNwAAAAA5DLYsA1PiR+3fs+sokr9NgoAAAAoQ8bhU00sooaObKOMvRdkAAAAADzBXjf7SOQG8IQAtX5xKiYEAAAA7Wiw5OlClPQL"
        "2jGiQbtGLigAAAA/dPzPgESwQ98UkZNzIB0XJQAAALVJK7DpRCC7tzIEo2AD5FIDAAAAXBDkpLVJoVnEQMWn7t9+VAAAAADJMcg5"
        "3EfmWhecRJp8jhw+AAAAADMb8HiYT+rr6oS0uaJaucwUAAAADzgxZuBDTS0nzwmAWqlWaQAAAACfi/gS/Ep1iAzZfKYpvTo4MQAA"
        "AEznWnsQTHDSmFdYqVoqIQsNAAAAGGkp191L1h2oZOKdhDjBPAMAAAB4UqHC/krnv/+QF2xV9x1TAQAAANSjrG7BTOxA7YuGt8WP"
        "QgkDAAAA3XXlKSdGo+B20hCd6twsIxEAAABdpkOvR0nTf44+c5gFu8HZDwAAAOxsJmuPS8ce2eQLowf8QgkBAAAAYT33DepHP6Lp"
        "iSe3mklBDAEAAACGGB1ghE9krN7TFqrWx+oNEQEAAFssvI3gQ6dUu/xop2CQon0IAAAAtwZMW/hKYyRwv1uA3dD1zQ8AAABoYwjn"
        "WEwja3AbOYSRXiYWFQAAANa8/51YAU9JghIh4oiokjwLAAAArNCu8m9B/pp/qmSG/NYm+gEAAAALH08XpUXGtOguP7F9kfvQCgAA"
        "AINK+TVsQFji9QkYo3wkEJYpAAAAbsGPtuJCG4tcIVO0/kSIBQEAAAAGheGyws9zQrv0TqUHuot1AQAAADaJ9WS6Qhv9iXKWuk76"
        "0NUBAAAAgdV9aatBT+bsUUqqKLa3vn8AAABCXpvYRk29JKisEoR5F2TfRAAAAFJd2llISTISeFl4uIvpuHAJAAAAJ9gOb5VICaaN"
        "mZGcpA4YkAIAAADji9UwgkLqlVmx46ZqsOvYAQAAAOeef3E6SbDpMpGziAeBOBsYAAAAqhwe4l5CR6/Uar+Ju6hETAAAAAB+FUoT"
        "o0ni1TyETo0xnv6YBQAAAPwJxGiGSZVw0qxjiYNRhsQDAAAALiATlXmyoeu65X/x8sOQqwUAAAAcG+O27BGf0oWffoXicJlvAQAA"
        "APIVwtzQTLRsoKKTliNtar4CAAAAipkXhOxDwLsZ0bOBIictBxMAAAAASorXl0ZY6LUZqLq0Rn1IEgAAAIb4eVUfTDqTewi6gy+5"
        "YWMCAAAAUr4vYQtAU9qRTw2RfIWxnwEAAAABU9J5+EGvR+cQz60WXEGXAgAAADZ6I6TJQerK+Biij/MbaFgGAAAAdT9OgElLiHAG"
        "jNak3LZ+PAUAAAD0SNAeaEwuL6RT0IktEI/xAQAAAOq3YqQ6Tpn0H+zBmbLhJIIEAAAATzWdUC9J5vayhUmnHGM8BwAAAAC9/bUu"
        "EE2sAY/zNoHapZMzBQAAAHhWNBJ4VjQSeFY0EnhWNBIFAAAAjuGvI1hO4UxSwmGNt75TuQsAAAA+8KSV5EkLflbTQ7rZh/+UBwAA"
        "ABlNDENwSVRxaZtph+WwkN8PAAAAvTL+qhRMlVMlXmq23dEyEAEAAADyCmj7o0vvWbUZqLo9RMhzAgAAAA63UJkXThq0DfrMu9Z/"
        "gVcBAAAATnzngqVDIzPFE2u08w0xlwAAAAD6evX8g0J2UFjmqbkyLaD/XgAAAKf70kDlTEhLdVo4sJ5JTogKAAAAQOtWStwR9RB+"
        "NNOS52rJsgMAAAApI6V2tUUjCUHYrpjYai/PBQAAAAdpvF+uQMhVhPFnjj/x/14BAAAAe0clCQFAPXZz1pGdEbR1CwEAAAAbIYhC"
        "xhZIRbJndhoAKnpQAQAAAOejBGNZT1kAvSH8jE79IXcAAAAAm5VJ3OdNwFOI6laROV18XhsAAAD7DIKnWUOnIBQsVIxQzyOWMAAA"
        "ABpciuYNysNCskEUsN3ywSghAAAAhdLztwheHEpxn2stFIoOxQgAAADzerskg09GVsItLx//lq1JBQAAAKrh7ZN1c8oQKIr5TaBX"
        "sUkOAAAAQ4xzkpxNiCm+mz2awJ//bgYAAAAxE+IoI0cfUGT6EIEe2hDqEwAAAN7wxGA0TCaLAXKTqswJ/10BAAAAqYzLi3xJK2RU"
        "mHWr4VyHRAEAAAAnwiZUskUxSx/tm5smsX8yAgAAAHi73/bkoFC7TbgYQCOvy2AOAAAAE77pg9xFyLHl08SGkb5s5gAAAABHLp22"
        "A0Co4qQYd7+Z2MSSAgAAABIDJ8EeC3OrRcceC3MPx3GGAAAAiETnBBeHrEuUhrG7z/P4OQAAAACIROcEF4esS5SGsbvO8/g5AAAA"
        "AA2SYyc5S3gPs0tumG1mjagbAAAA7QoxEWFNVS6jmmevLAihxREAAACYveedskXUZ3OdDoxn4+H9BAAAAJs1SdznTcBTiOomkTld"
        "HF4AAAAAllGWq/wI2EWNIte3nlateAEAAADNsIrL3kuM55MTYqhi7+kUAAAAAC4AAAAvU2NyaXB0L0dpcmxTYXZpb3IuR2lybFNh"
        "dmlvckNhbXBhaWduU2F2ZUdhbWUAAAkAAABDYW1wYWlnbgAPAAAAU3RydWN0UHJvcGVydHkAAQAAABgAAABHaXJsU2F2aW9yQ2Ft"
        "cGFpZ25TdGF0ZQABAAAAEwAAAC9TY3JpcHQvR2lybFNhdmlvcgAAAAAA/QIAAAAKAAAAV2FyZWhvdXNlAAwAAABNYXBQcm9wZXJ0"
        "eQACAAAADQAAAE5hbWVQcm9wZXJ0eQAAAAAADAAAAEludFByb3BlcnR5AAAAAAAdAAAAAAAAAAABAAAADQAAAFNhdmVUZXN0Lk9y"
        "ZQAHAAAAEwAAAEV4cGVkaXRpb25SZWNlaXB0cwAOAAAAQXJyYXlQcm9wZXJ0eQABAAAADwAAAFN0cnVjdFByb3BlcnR5AAEAAAAc"
        "AAAAR2lybFNhdmlvckV4cGVkaXRpb25SZWNlaXB0AAEAAAATAAAAL1NjcmlwdC9HaXJsU2F2aW9yAAAAAAD/AQAAAAEAAAAGAAAA"
        "UnVuSWQADwAAAFN0cnVjdFByb3BlcnR5AAEAAAAFAAAAR3VpZAABAAAAFAAAAC9TY3JpcHQvQ29yZVVPYmplY3QAAAAAABAAAAAI"
        "8XsULZhBlLBZkUGPpLD+aAoAAABNaXNzaW9uSWQADQAAAE5hbWVQcm9wZXJ0eQAAAAAAGAAAAAAUAAAAU2F2ZVRlc3QuU2V0dGxl"
        "bWVudAAIAAAAT3V0Y29tZQANAAAARW51bVByb3BlcnR5AAIAAAAdAAAARUdpcmxTYXZpb3JFeHBlZGl0aW9uT3V0Y29tZQABAAAA"
        "EwAAAC9TY3JpcHQvR2lybFNhdmlvcgAAAAAADQAAAEJ5dGVQcm9wZXJ0eQAAAAAALAAAAAAoAAAARUdpcmxTYXZpb3JFeHBlZGl0"
        "aW9uT3V0Y29tZTo6RXh0cmFjdGVkABIAAABFeHRyYWN0ZWRXZWFwb25JZAANAAAATmFtZVByb3BlcnR5AAAAAAAJAAAAAAUAAABO"
        "b25lABAAAABSZXNvdXJjZUNyZWRpdHMADAAAAE1hcFByb3BlcnR5AAIAAAANAAAATmFtZVByb3BlcnR5AAAAAAAMAAAASW50UHJv"
        "cGVydHkAAAAAAB0AAAAAAAAAAAEAAAANAAAAU2F2ZVRlc3QuT3JlAAcAAAAFAAAATm9uZQAFAAAATm9uZQAFAAAATm9uZQAAAAAA");
    TArray<uint8> V1Bytes;
    if (!TestTrue(TEXT("Decode historical fixture bytes"), FBase64::Decode(V1Base64, V1Bytes)))
    {
        return false;
    }

    FCampaignSaveFixture Fixture;
    const FString FirstSlot = Fixture.SlotName(false, TEXT('A'));
    Fixture.Banks->BytesBySlot.Add(FirstSlot, V1Bytes);
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Load genuine v1 bytes"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        return false;
    }

    const FName Ore(TEXT("SaveTest.Ore"));
    const FGuid CampaignId(0x6A778B38, 0x42D39A49, 0xB6070085, 0xD533EF47);
    const FGuid OldRunId(0x2D147BF1, 0xB0944198, 0x8F419159, 0x68FEB0A4);
    const auto* State = Campaign->GetCommittedCampaignState();
    TestEqual(TEXT("Keep original campaign identity"), Campaign->GetCampaignId(), CampaignId);
    TestEqual(TEXT("Keep original generation"), Campaign->GetGeneration(), int64{1});
    TestEqual(TEXT("Keep original credits"), State->Warehouse.FindRef(Ore), 7);
    TestNull(TEXT("Credit-only record never becomes pending"), Campaign->GetPendingExpeditionResult());
    if (!TestEqual(TEXT("Keep original receipt"), State->ExpeditionReceipts.Num(), 1))
    {
        return false;
    }
    const FGirlSaviorExpeditionReceipt OldReceipt = State->ExpeditionReceipts[0];
    TestEqual(TEXT("Keep original run identity"), OldReceipt.RunId, OldRunId);
    TestFalse(TEXT("Old receipt has no report"), OldReceipt.bHasFullReport);
    TestEqual(TEXT("Original exact credit retry still works"),
        Campaign->TryCommitLegacyExpeditionCredits(*Fixture.Table, CampaignId, OldReceipt, {Ore}, Error), FCommit::AlreadyApplied);
    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = OldRunId;
    Request.MissionId = OldReceipt.MissionId;
    TestEqual(TEXT("Full result cannot reuse a credit-only ID"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {Ore}, Error), FCommit::Rejected);
    TestEqual(TEXT("Loading and retrying v1 dispatches no writes"), Fixture.Banks->WriteAttempts, 0);

    TestEqual(TEXT("Next confirmed change writes v2"), Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(true), Error), FCommit::Applied);
    TestTrue(TEXT("Previous bank retains exact v1 bytes"), Fixture.Banks->BytesBySlot.FindRef(FirstSlot) == V1Bytes);
    Campaign = Fixture.NewCampaign();
    if (TestEqual(TEXT("Reload migrated campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), FLoad::Ready))
    {
        State = Campaign->GetCommittedCampaignState();
        TestEqual(TEXT("Use newer generation"), Campaign->GetGeneration(), int64{2});
        TestEqual(TEXT("V2 keeps historical resource balance"), State->Warehouse.FindRef(Ore), 7);
        TestEqual(TEXT("V2 keeps changed slot ordering"), State->ConfirmedLoadout.Slot3, CampaignTestPistol);
        TestNull(TEXT("V2 keeps pending result empty"), Campaign->GetPendingExpeditionResult());
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignFreshTest, "GirlSavior.Save.Campaign.FreshWithoutWrite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignFreshTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Two missing pairs open a fresh campaign"),
        Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }
    const auto* State = Campaign->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("Fresh defaults are available to gameplay"), State))
    {
        return false;
    }
    TestTrue(TEXT("Fresh campaign owns only Pistol"), State->UnlockedWeaponIds == TArray<FName>{CampaignTestPistol});
    TestEqual(TEXT("Pistol starts in slot one"), State->ConfirmedLoadout.Slot1, CampaignTestPistol);
    TestEqual(TEXT("Slot two starts empty"), State->ConfirmedLoadout.Slot2, NAME_None);
    TestEqual(TEXT("Slot three starts empty"), State->ConfirmedLoadout.Slot3, NAME_None);
    TestEqual(TEXT("Opening fresh defaults does not advance a generation"), Campaign->GetGeneration(), int64{0});
    TestEqual(TEXT("Fresh defaults do not write a save"), Fixture.Banks->WriteAttempts, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignLegacyTest, "GirlSavior.Save.Campaign.LegacyImport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignLegacyTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    FGirlSaviorWeaponLoadout LatestLoadout;
    LatestLoadout.Slot1 = NAME_None;
    LatestLoadout.Slot2 = CampaignTestRifle;
    LatestLoadout.Slot3 = CampaignTestShotgun;
    const FName HistoricalWeapon(TEXT("RetiredWeapon"));
    if (!TestTrue(TEXT("Create the newest legacy record in A"),
            Fixture.SeedLegacy(TEXT('A'), 9, {CampaignTestRifle, HistoricalWeapon, CampaignTestShotgun,
                CampaignTestRifle, NAME_None}, LatestLoadout))
        || !TestTrue(TEXT("Create the older legacy record in B"),
            Fixture.SeedLegacy(TEXT('B'), 8, {CampaignTestPistol}, FGirlSaviorWeaponLoadout{})))
    {
        return false;
    }
    const auto LegacyBytes = Fixture.Banks->BytesBySlot;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Old profiles cannot seed a campaign"),
        Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready)) { return false; }
    TestEqual(TEXT("No imported generation"), Campaign->GetGeneration(), int64{0});
    TestNull(TEXT("No legacy recovery"), Campaign->GetRecoveryOffer());
    TestEqual(TEXT("Reading never writes an imported bank"), Fixture.Banks->WriteAttempts, 0);
    const auto* State = Campaign->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("Fresh Camp state"), State)) { return false; }
    TestTrue(TEXT("No historical unlocks"), State->UnlockedWeaponIds == TArray<FName>{CampaignTestPistol});
    TestTrue(TEXT("No old slot selection"), State->ConfirmedLoadout.Slot1 == CampaignTestPistol
        && State->ConfirmedLoadout.Slot2.IsNone() && State->ConfirmedLoadout.Slot3.IsNone());
    TestEqual(TEXT("Commit a real first generation"), Campaign->TryStartNewCampaign(*Fixture.Table,
        Campaign->GetCampaignId(), 0, Error), EGirlSaviorCampaignCommitResult::Applied);
    auto* Reloaded = Fixture.NewCampaign();
    TestEqual(TEXT("Reopen the fresh campaign beside old records"),
        Reloaded->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready);
    TestEqual(TEXT("Retain only the new ID"), Reloaded->GetCampaignId(), Campaign->GetCampaignId());
    for (const auto& LegacySlot : LegacyBytes)
    {
        TestTrue(TEXT("Legacy files remain byte-for-byte unchanged"),
            Fixture.Banks->BytesBySlot.FindRef(LegacySlot.Key) == LegacySlot.Value);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignInterruptedWriteTest, "GirlSavior.Save.Campaign.InterruptedWrite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignInterruptedWriteTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    const auto PistolInSlotTwo = PistolInLaterSlot(false);
    const auto PistolInSlotThree = PistolInLaterSlot(true);
    if (!TestEqual(TEXT("Fresh campaign loads"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready)
        || !TestEqual(TEXT("First confirmation writes a generation"),
            Fixture.CommitLoadout(*Campaign, PistolInSlotTwo, Error), EGirlSaviorCampaignCommitResult::Applied)
        || !TestEqual(TEXT("Second confirmation leaves an older valid partner"),
            Fixture.CommitLoadout(*Campaign, PistolInSlotThree, Error), EGirlSaviorCampaignCommitResult::Applied))
    {
        return false;
    }
    const auto BeforeFailure = Fixture.Banks->BytesBySlot;
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("A failed write can verify the previous partner bytes"),
        Fixture.CommitLoadout(*Campaign, PistolInSlotTwo, Error), EGirlSaviorCampaignCommitResult::FailedUnchanged);
    TestTrue(TEXT("Both previous copies survive the failed write"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeFailure));
    TestEqual(TEXT("Failed write retains the active generation"), Campaign->GetGeneration(), int64{2});

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::WritePartialRecord;
    TestEqual(TEXT("A partial write keeps the verified generation active"),
        Fixture.CommitLoadout(*Campaign, PistolInSlotTwo, Error), EGirlSaviorCampaignCommitResult::FailedUnchanged);
    TestEqual(TEXT("Partial write retains the active generation"), Campaign->GetGeneration(), int64{2});
    const FString ActiveSlot = Fixture.SlotName(false, TEXT('B'));
    TestTrue(TEXT("Partial write leaves the active bank untouched"),
        Fixture.Banks->BytesBySlot.FindRef(ActiveSlot) == BeforeFailure.FindRef(ActiveSlot));

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    TestEqual(TEXT("The original command can retry after the partial write"),
        Fixture.CommitLoadout(*Campaign, PistolInSlotTwo, Error), EGirlSaviorCampaignCommitResult::Applied);
    TestEqual(TEXT("Successful retry advances once"), Campaign->GetGeneration(), int64{3});
    const int32 WritesAfterRetry = Fixture.Banks->WriteAttempts;
    TestEqual(TEXT("Confirming the same loadout is a no-op"),
        Fixture.CommitLoadout(*Campaign, PistolInSlotTwo, Error), EGirlSaviorCampaignCommitResult::NoChange);
    TestEqual(TEXT("No-op does not write"), Fixture.Banks->WriteAttempts, WritesAfterRetry);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignRecoveryTest, "GirlSavior.Save.Campaign.ExplicitRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignRecoveryTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Fresh campaign loads"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready)
        || !TestEqual(TEXT("First generation commits"),
            Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(false), Error), EGirlSaviorCampaignCommitResult::Applied)
        || !TestEqual(TEXT("Second generation commits"),
            Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(true), Error), EGirlSaviorCampaignCommitResult::Applied))
    {
        return false;
    }
    const FString NewerSlot = Fixture.SlotName(false, TEXT('B'));
    auto* NewerBytes = Fixture.Banks->BytesBySlot.Find(NewerSlot);
    if (!TestNotNull(TEXT("Newest bank exists"), NewerBytes) || !TestTrue(TEXT("Newest bank has a payload"), NewerBytes->Num() > 40))
    {
        return false;
    }
    NewerBytes->Last() ^= 1;
    const auto BeforeRecovery = Fixture.Banks->BytesBySlot;
    auto* Reloaded = Fixture.NewCampaign();
    TestEqual(TEXT("Corrupt checksum requires explicit recovery"),
        Reloaded->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::RecoveryRequired);
    TestNull(TEXT("The recovery offer does not publish the old loadout"), Reloaded->GetCommittedCampaignState());
    TestEqual(TEXT("Commits remain blocked until recovery"),
        Fixture.CommitLoadout(*Reloaded, PistolInLaterSlot(true), Error), EGirlSaviorCampaignCommitResult::Rejected);
    TestTrue(TEXT("Offering recovery preserves both banks"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeRecovery));
    TestEqual(TEXT("Missing weapon table reports a content error"),
        Reloaded->EnsureCampaignLoaded(nullptr, Error), EGirlSaviorCampaignLoadStatus::ContentError);
    TestNull(TEXT("Missing content invalidates the outstanding recovery offer"), Reloaded->GetRecoveryOffer());
    TestTrue(TEXT("Missing content preserves both banks and returns a diagnostic"),
        !Error.IsEmpty() && Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeRecovery));
    TestEqual(TEXT("Restoring the table offers recovery again"),
        Reloaded->EnsureCampaignLoaded(Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::RecoveryRequired);
    const auto* CurrentOffer = Reloaded->GetRecoveryOffer();
    if (!TestNotNull(TEXT("Recovery has a specific offer to confirm"), CurrentOffer))
    {
        return false;
    }
    const FGirlSaviorCampaignRecoveryOffer Offer = *CurrentOffer;
    if (!TestTrue(TEXT("Explicitly confirm recovery"), Reloaded->ConfirmCampaignRecovery(*Fixture.Table, Offer, Error)))
    {
        return false;
    }
    const auto* State = Reloaded->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("Recovered generation publishes its loadout"), State))
    {
        return false;
    }
    TestEqual(TEXT("Recovered loadout is the known-good older snapshot"), State->ConfirmedLoadout.Slot2, CampaignTestPistol);
    TestEqual(TEXT("Damaged newer loadout is not published"), State->ConfirmedLoadout.Slot3, NAME_None);
    const FString KnownGoodSlot = Fixture.SlotName(false, TEXT('A'));
    TestEqual(TEXT("Next confirmation can replace the damaged bank"),
        Fixture.CommitLoadout(*Reloaded, PistolInLaterSlot(true), Error), EGirlSaviorCampaignCommitResult::Applied);
    TestTrue(TEXT("Recovery and the next confirmation preserve the known-good bank"),
        Fixture.Banks->BytesBySlot.FindRef(KnownGoodSlot) == BeforeRecovery.FindRef(KnownGoodSlot));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignUnsafeBanksTest, "GirlSavior.Save.Campaign.BlocksUnsafeBanks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignUnsafeBanksTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Fresh campaign loads"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready)
        || !TestEqual(TEXT("First generation commits"),
            Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(false), Error), EGirlSaviorCampaignCommitResult::Applied)
        || !TestEqual(TEXT("Second generation commits"),
            Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(true), Error), EGirlSaviorCampaignCommitResult::Applied)
        || !TestTrue(TEXT("A valid legacy profile still exists"),
            Fixture.SeedLegacy(TEXT('A'), 15, {CampaignTestPistol}, FGirlSaviorWeaponLoadout{})))
    {
        return false;
    }

    const FString OlderSlot = Fixture.SlotName(false, TEXT('A'));
    const FString NewerSlot = Fixture.SlotName(false, TEXT('B'));
    Fixture.Banks->UnavailableSlots.Add(OlderSlot);
    auto* WithUnavailablePartner = Fixture.NewCampaign();
    const auto BeforeUnavailable = Fixture.Banks->BytesBySlot;
    TestEqual(TEXT("One unreadable bank blocks selection of the readable partner"),
        WithUnavailablePartner->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Unavailable);
    TestNull(TEXT("Unavailable pair publishes no campaign"), WithUnavailablePartner->GetCommittedCampaignState());
    TestTrue(TEXT("Unavailable load preserves each campaign and legacy bank"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeUnavailable));

    Fixture.Banks->UnavailableSlots.Reset();
    auto* OlderBytes = Fixture.Banks->BytesBySlot.Find(OlderSlot);
    if (!TestNotNull(TEXT("Older bank exists"), OlderBytes) || !TestTrue(TEXT("Older bank has a payload"), OlderBytes->Num() > 40))
    {
        return false;
    }
    SetEnvelopeSchema(*OlderBytes, UGirlSaviorCampaignSaveGame::CurrentSchemaVersion + 1);
    SetEnvelopeSchema(Fixture.Banks->BytesBySlot.FindChecked(NewerSlot), 6);
    const auto BeforeFuture = Fixture.Banks->BytesBySlot;
    auto* WithFutureSchema = Fixture.NewCampaign();
    TestEqual(TEXT("A verified future schema blocks even a newer supported generation"),
        WithFutureSchema->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::FutureSchema);
    TestNull(TEXT("Future schema publishes no supported campaign"), WithFutureSchema->GetCommittedCampaignState());
    TestNull(TEXT("Future schema offers no recovery of its v6 peer"), WithFutureSchema->GetRecoveryOffer());
    TestTrue(TEXT("Future schema load preserves each campaign and legacy bank"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeFuture));

    Fixture.Banks->BytesBySlot.Add(OlderSlot, TArray<uint8>{1});
    Fixture.Banks->BytesBySlot.Add(NewerSlot, TArray<uint8>{2});
    const auto BeforeDamage = Fixture.Banks->BytesBySlot;
    auto* WithDamagedBanks = Fixture.NewCampaign();
    TestEqual(TEXT("Two damaged campaign banks block a fresh legacy import"),
        WithDamagedBanks->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Damaged);
    TestNull(TEXT("Damaged banks publish no campaign"), WithDamagedBanks->GetCommittedCampaignState());
    TestTrue(TEXT("Damaged load preserves each campaign and legacy bank"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeDamage));
    TestEqual(TEXT("Unsafe banks caused no writes"), Fixture.Banks->WriteAttempts, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignReadbackTest, "GirlSavior.Save.Campaign.AdoptsAmbiguousWrite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignReadbackTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Fresh campaign loads"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready)
        || !TestEqual(TEXT("First confirmation commits"),
            Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(false), Error), EGirlSaviorCampaignCommitResult::Applied))
    {
        return false;
    }
    const auto PendingLoadout = PistolInLaterSlot(true);
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("A complete write with unavailable readback is uncertain"),
        Fixture.CommitLoadout(*Campaign, PendingLoadout, Error), EGirlSaviorCampaignCommitResult::Uncertain);
    TestEqual(TEXT("Unverified writes do not publish their generation"), Campaign->GetGeneration(), int64{1});
    const auto* BeforeAdoption = Campaign->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("The last verified state remains available"), BeforeAdoption))
    {
        return false;
    }
    TestEqual(TEXT("Unverified writes do not publish their loadout"), BeforeAdoption->ConfirmedLoadout.Slot2, CampaignTestPistol);

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    const int32 WritesBeforeAdoption = Fixture.Banks->WriteAttempts;
    TestEqual(TEXT("Retry is blocked while its candidate cannot be read"),
        Fixture.CommitLoadout(*Campaign, PendingLoadout, Error), EGirlSaviorCampaignCommitResult::Uncertain);
    TestEqual(TEXT("Blocked retry does not start a write"), Fixture.Banks->WriteAttempts, WritesBeforeAdoption);
    Fixture.Banks->UnavailableSlots.Reset();

    auto* Reloaded = Fixture.NewCampaign();
    TestEqual(TEXT("A fresh owner discovers the verified on-disk candidate"),
        Reloaded->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready);
    TestEqual(TEXT("The fresh owner accepts the candidate's generation"), Reloaded->GetGeneration(), int64{2});
    TestEqual(TEXT("The original owner adopts the exact candidate on retry"),
        Fixture.CommitLoadout(*Campaign, PendingLoadout, Error), EGirlSaviorCampaignCommitResult::Applied);
    TestEqual(TEXT("Candidate adoption does not advance an extra generation"), Campaign->GetGeneration(), int64{2});
    TestEqual(TEXT("Candidate adoption does not write again"), Fixture.Banks->WriteAttempts, WritesBeforeAdoption);
    const auto* Adopted = Campaign->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("The adopted candidate is available to gameplay"), Adopted))
    {
        return false;
    }
    TestEqual(TEXT("Adoption publishes the requested loadout"), Adopted->ConfirmedLoadout.Slot3, CampaignTestPistol);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignExtractionReceiptTest, "GirlSavior.Save.Campaign.ExtractionReceipt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignExtractionReceiptTest::RunTest(const FString& Parameters)
{
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Fresh campaign loads"),
        Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }

    const FGuid CampaignId = Campaign->GetCampaignId();
    const FGuid RunId = FGuid::NewGuid();
    const FName MissionId(TEXT("ShotgunSearch"));
    TestEqual(TEXT("First extraction commits"),
        Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, RunId, MissionId, CampaignTestShotgun, Error),
        ECommit::Applied);
    TestEqual(TEXT("A distinct run gets a receipt even when the weapon is owned"),
        Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, FGuid::NewGuid(), MissionId, CampaignTestShotgun, Error),
        ECommit::Applied);

    auto* Reloaded = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Campaign reloads from another owner"),
        Reloaded->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }
    const auto& State = *Reloaded->GetCommittedCampaignState();
    TestTrue(TEXT("Reload preserves the extracted weapon"), State.UnlockedWeaponIds.Contains(CampaignTestShotgun));
    TestEqual(TEXT("Reload preserves both receipts"), State.ExpeditionReceipts.Num(), 2);
    TestEqual(TEXT("Extraction keeps the starter equipped"), State.ConfirmedLoadout.Slot1, CampaignTestPistol);
    TestEqual(TEXT("Extraction leaves the second slot empty"), State.ConfirmedLoadout.Slot2, NAME_None);
    TestEqual(TEXT("Extraction leaves the third slot empty"), State.ConfirmedLoadout.Slot3, NAME_None);
    const int32 WritesBeforeRetry = Fixture.Banks->WriteAttempts;
    TestEqual(TEXT("Exact retry after reload is already applied"),
        Reloaded->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, RunId, MissionId, CampaignTestShotgun, Error),
        ECommit::AlreadyApplied);
    TestEqual(TEXT("Reusing a run with a different weapon is rejected"),
        Reloaded->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, RunId, MissionId, CampaignTestRifle, Error),
        ECommit::Rejected);
    TestEqual(TEXT("Reusing a run with a different mission is rejected"),
        Reloaded->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, RunId, TEXT("OtherMission"), CampaignTestShotgun, Error),
        ECommit::Rejected);
    TestEqual(TEXT("Receipt replay and conflicts skip storage writes"), Fixture.Banks->WriteAttempts, WritesBeforeRetry);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignExtractionReadbackTest,
    "GirlSavior.Save.Campaign.ExtractionAdoptsAmbiguousWrite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignExtractionReadbackTest::RunTest(const FString& Parameters)
{
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Fresh campaign loads"),
        Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }

    const FGuid CampaignId = Campaign->GetCampaignId();
    const FGuid RunId = FGuid::NewGuid();
    const FName MissionId(TEXT("ShotgunSearch"));
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("Lost readback leaves extraction uncertain"),
        Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, RunId, MissionId, CampaignTestShotgun, Error),
        ECommit::Uncertain);
    TestTrue(TEXT("Campaign writes are blocked while the outcome is unknown"), Campaign->HasUncertainWrite());
    TestFalse(TEXT("Reward remains unpublished"), Campaign->GetCommittedCampaignState()->UnlockedWeaponIds.Contains(CampaignTestShotgun));
    TestEqual(TEXT("An unrelated loadout cannot replace the pending extraction"),
        Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(false), Error), ECommit::Uncertain);

    const int32 WritesBeforeRetry = Fixture.Banks->WriteAttempts;
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    Fixture.Banks->UnavailableSlots.Reset();
    const FGirlSaviorWeaponLoadout ConfirmedLoadout = Campaign->GetCommittedCampaignState()->ConfirmedLoadout;
    TestEqual(TEXT("Matching slots do not make loadout confirmation an extraction retry"),
        Fixture.CommitLoadout(*Campaign, ConfirmedLoadout, Error), ECommit::Rejected);
    TestFalse(TEXT("Readback verification clears uncertainty"), Campaign->HasUncertainWrite());
    TestEqual(TEXT("The original extraction sees its adopted receipt"),
        Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, RunId, MissionId, CampaignTestShotgun, Error),
        ECommit::AlreadyApplied);
    TestEqual(TEXT("Adoption and receipt replay do not write again"), Fixture.Banks->WriteAttempts, WritesBeforeRetry);

    const FGuid NextRunId = FGuid::NewGuid();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("A second extraction can lose readback"),
        Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, NextRunId, MissionId, CampaignTestRifle, Error),
        ECommit::Uncertain);
    const int32 WritesBeforeExactRetry = Fixture.Banks->WriteAttempts;
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    Fixture.Banks->UnavailableSlots.Reset();
    TestEqual(TEXT("The identical extraction adopts the pending candidate"),
        Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, NextRunId, MissionId, CampaignTestRifle, Error),
        ECommit::Applied);
    TestEqual(TEXT("The same command after adoption returns the receipt"),
        Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table, CampaignId, NextRunId, MissionId, CampaignTestRifle, Error),
        ECommit::AlreadyApplied);
    TestEqual(TEXT("Exact retry adopts the candidate without another write"),
        Fixture.Banks->WriteAttempts, WritesBeforeExactRetry);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignSettlementRetryTest, "GirlSavior.Save.Campaign.SettlementRetry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignSettlementRetryTest::RunTest(const FString& Parameters)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("The isolated campaign starts fresh"),
        Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }

    const FName SupplyId(TEXT("TestSupply"));
    const FName SalvageId(TEXT("TestSalvage"));
    const TSet<FName> ResourceCatalog{SupplyId, SalvageId};
    const FGuid CampaignId = Campaign->GetCampaignId();
    FGirlSaviorExpeditionReceipt Settlement;
    Settlement.RunId = FGuid::NewGuid();
    Settlement.MissionId = TEXT("TestSettlement");
    Settlement.ExtractedWeaponId = CampaignTestShotgun;
    Settlement.ResourceCredits.Add(SupplyId, 7);
    Settlement.ResourceCredits.Add(SalvageId, 3);
    const auto Commit = [&](const FGirlSaviorExpeditionReceipt& Command, const TSet<FName>& ApprovedResourceIds)
    {
        return Campaign->TryCommitLegacyExpeditionCredits(*Fixture.Table, CampaignId, Command, ApprovedResourceIds, Error);
    };

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::KeepPriorBytes;
    TestEqual(TEXT("A write that leaves the target unchanged fails safely"), Commit(Settlement, ResourceCatalog),
        FResult::FailedUnchanged);
    const int32 WritesAfterFailure = Fixture.Banks->WriteAttempts;
    TestEqual(TEXT("Retry revalidates resources before dispatching another write"),
        Commit(Settlement, TSet<FName>{SupplyId}), FResult::Rejected);
    TestEqual(TEXT("An invalid retry does not write"), Fixture.Banks->WriteAttempts, WritesAfterFailure);

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("The valid retry writes and loses readback"), Commit(Settlement, ResourceCatalog), FResult::Uncertain);
    const FGirlSaviorCampaignState* BeforeVerification = Campaign->GetCommittedCampaignState();
    TestEqual(TEXT("Both failure paths keep the verified generation"), Campaign->GetGeneration(), int64{0});
    TestTrue(TEXT("Unverified settlement publishes no warehouse, receipt, or weapon"),
        BeforeVerification->Warehouse.IsEmpty() && BeforeVerification->ExpeditionReceipts.IsEmpty()
        && !BeforeVerification->UnlockedWeaponIds.Contains(CampaignTestShotgun));

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    Fixture.Banks->UnavailableSlots.Reset();
    const int32 WritesBeforeVerification = Fixture.Banks->WriteAttempts;
    FGirlSaviorExpeditionReceipt Reordered = Settlement;
    Reordered.ResourceCredits.Reset();
    Reordered.ResourceCredits.Add(SalvageId, 3);
    Reordered.ResourceCredits.Add(SupplyId, 7);
    TestEqual(TEXT("The same credits in a different order adopt the accepted pending write"),
        Commit(Reordered, TSet<FName>{}), FResult::Applied);
    TestEqual(TEXT("Adopting the accepted write advances one generation"), Campaign->GetGeneration(), int64{1});

    auto* Reloaded = Fixture.NewCampaign();
    if (!TestEqual(TEXT("A new GameInstance loads the settlement"),
        Reloaded->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }
    const auto& State = *Reloaded->GetCommittedCampaignState();
    TestEqual(TEXT("Reload preserves the first resource credit"), State.Warehouse.FindRef(SupplyId), 7);
    TestEqual(TEXT("Reload preserves the second resource credit"), State.Warehouse.FindRef(SalvageId), 3);
    TestTrue(TEXT("Weapon ownership is part of the same generation"), State.UnlockedWeaponIds.Contains(CampaignTestShotgun));
    if (TestEqual(TEXT("There is exactly one receipt"), State.ExpeditionReceipts.Num(), 1))
    {
        TestEqual(TEXT("The receipt belongs to the settled run"), State.ExpeditionReceipts[0].RunId, Settlement.RunId);
        TestEqual(TEXT("The receipt stores the final credit"), State.ExpeditionReceipts[0].ResourceCredits.FindRef(SupplyId), 7);
    }
    TestEqual(TEXT("A replay after reload returns the existing receipt"),
        Reloaded->TryCommitLegacyExpeditionCredits(*Fixture.Table, CampaignId, Reordered, {}, Error), FResult::AlreadyApplied);
    Reordered.ResourceCredits[SupplyId] = 8;
    TestEqual(TEXT("Different values under the same run ID conflict"),
        Reloaded->TryCommitLegacyExpeditionCredits(*Fixture.Table, CampaignId, Reordered, ResourceCatalog, Error),
        FResult::Rejected);
    TestEqual(TEXT("Retry, replay and conflict dispatch no further writes"), Fixture.Banks->WriteAttempts,
        WritesBeforeVerification);
    TestEqual(TEXT("Replay and conflict leave the generation unchanged"), Reloaded->GetGeneration(), int64{1});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignSettlementValidationTest,
    "GirlSavior.Save.Campaign.SettlementValidation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignSettlementValidationTest::RunTest(const FString& Parameters)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("The isolated campaign starts fresh"),
        Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }

    const FName ResourceId(TEXT("TestSupply"));
    const TSet<FName> ResourceCatalog{ResourceId};
    FGirlSaviorExpeditionReceipt Settlement;
    Settlement.RunId = FGuid::NewGuid();
    Settlement.MissionId = TEXT("TestSettlement");
    Settlement.Outcome = EGirlSaviorExpeditionOutcome::Defeated;
    const auto Commit = [&]()
    {
        return Campaign->TryCommitLegacyExpeditionCredits(*Fixture.Table, Campaign->GetCampaignId(), Settlement,
            ResourceCatalog, Error);
    };

    Settlement.ResourceCredits.Add(TEXT("Unknown"), 1);
    TestEqual(TEXT("Reject unknown resources"), Commit(), FResult::Rejected);
    Settlement.ResourceCredits.Reset();
    Settlement.ResourceCredits.Add(ResourceId, 0);
    TestEqual(TEXT("Reject zero credits"), Commit(), FResult::Rejected);
    Settlement.ResourceCredits[ResourceId] = -1;
    TestEqual(TEXT("Reject negative credits"), Commit(), FResult::Rejected);
    Settlement.ResourceCredits[ResourceId] = MAX_int32;
    Settlement.ExtractedWeaponId = CampaignTestShotgun;
    TestEqual(TEXT("Defeat cannot extract a weapon"), Commit(), FResult::Rejected);
    Settlement.Outcome = EGirlSaviorExpeditionOutcome::Extracted;
    Settlement.ExtractedWeaponId = TEXT("Unknown");
    TestEqual(TEXT("Extraction cannot grant an unknown weapon"), Commit(), FResult::Rejected);
    TestEqual(TEXT("Rejected settlements dispatch no writes"), Fixture.Banks->WriteAttempts, 0);

    Settlement.Outcome = EGirlSaviorExpeditionOutcome::Defeated;
    Settlement.ExtractedWeaponId = NAME_None;
    TestEqual(TEXT("Resource-only defeat credits the approved final amount"), Commit(), FResult::Applied);
    Settlement.RunId = FGuid::NewGuid();
    Settlement.ResourceCredits[ResourceId] = 1;
    TestEqual(TEXT("Reject credit that would overflow the warehouse"), Commit(), FResult::Rejected);
    const auto& State = *Campaign->GetCommittedCampaignState();
    TestEqual(TEXT("Warehouse keeps the verified amount"), State.Warehouse.FindRef(ResourceId), MAX_int32);
    TestEqual(TEXT("Overflow does not create a receipt"), State.ExpeditionReceipts.Num(), 1);
    TestEqual(TEXT("Overflow does not dispatch a write"), Fixture.Banks->WriteAttempts, 1);
    TestEqual(TEXT("Overflow does not advance the generation"), Campaign->GetGeneration(), int64{1});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignNewestContentTest, "GirlSavior.Save.Campaign.NewestContentError",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignNewestContentTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    FGirlSaviorWeaponLoadout ShotgunLoadout;
    ShotgunLoadout.Slot1 = CampaignTestShotgun;
    if (!TestEqual(TEXT("Fresh generation opens"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error),
            EGirlSaviorCampaignLoadStatus::Ready)
        || !TestEqual(TEXT("Earn ownership before equipping"), Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table,
            Campaign->GetCampaignId(), FGuid::NewGuid(), TEXT("WeaponSearch.Shotgun"), CampaignTestShotgun, Error),
            EGirlSaviorCampaignCommitResult::Applied)
        || !TestEqual(TEXT("The newest generation equips the Shotgun"),
            Fixture.CommitLoadout(*Campaign, ShotgunLoadout, Error), EGirlSaviorCampaignCommitResult::Applied))
    {
        return false;
    }
    const auto BeforeLoad = Fixture.Banks->BytesBySlot;
    const int32 WritesBeforeLoad = Fixture.Banks->WriteAttempts;
    Fixture.Table->RemoveRow(CampaignTestShotgun);
    auto* Reloaded = Fixture.NewCampaign();
    TestEqual(TEXT("The newest verified record reports its missing required row"),
        Reloaded->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::ContentError);
    TestNull(TEXT("The older starter loadout is not published"), Reloaded->GetCommittedCampaignState());
    TestEqual(TEXT("Content error does not write"), Fixture.Banks->WriteAttempts, WritesBeforeLoad);
    TestTrue(TEXT("Content error preserves both campaign banks"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeLoad));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignMalformedLegacyTest, "GirlSavior.Save.Campaign.MalformedLegacyHeader",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignMalformedLegacyTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    if (!TestTrue(TEXT("Write the older legacy fixture"),
            Fixture.SeedLegacy(TEXT('A'), 1, {CampaignTestPistol}, FGirlSaviorWeaponLoadout{}))
        || !TestTrue(TEXT("Write the newer legacy fixture"),
            Fixture.SeedLegacy(TEXT('B'), 2, {CampaignTestPistol}, FGirlSaviorWeaponLoadout{})))
    {
        return false;
    }
    auto& Bytes = Fixture.Banks->BytesBySlot.FindChecked(Fixture.SlotName(true, TEXT('B')));
    // UE's GVAS v3 header stores the engine branch FString length at byte 26.
    constexpr int32 EngineBranchOffset = 26;
    FMemoryReader Header(Bytes);
    int32 Magic = 0;
    int32 FileVersion = 0;
    Header << Magic << FileVersion;
    if (!TestEqual(TEXT("Fixture uses a GVAS header"), Magic, int32{0x53415647})
        || !TestEqual(TEXT("Fixture uses header v3"), FileVersion, 3))
    {
        return false;
    }
    Header.Seek(EngineBranchOffset);
    int32 BranchLength = 0;
    Header << BranchLength;
    const int64 BranchBytes = BranchLength < 0 ? -int64{BranchLength} * 2 : BranchLength;
    const int64 FormatOffset = Header.Tell() + BranchBytes;
    if (!TestTrue(TEXT("Fixture has a custom version format field"), !Header.IsError() && FormatOffset + 4 <= Bytes.Num()))
    {
        return false;
    }
    Bytes[static_cast<int32>(FormatOffset)] = 0xFF;

    const auto BeforeLoad = Fixture.Banks->BytesBySlot;
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    TestEqual(TEXT("Malformed legacy header is rejected by the legacy decoder"),
        GirlSavior::CampaignStorage::DecodeLegacyBank({EGirlSaviorSlotReadStatus::Present, Bytes}).Status,
        GirlSavior::CampaignStorage::EBankStatus::Damaged);
    TestEqual(TEXT("Neither legacy slot can block the fresh Camp"),
        Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready);
    TestNull(TEXT("No legacy recovery source"), Campaign->GetRecoveryOffer());
    TestEqual(TEXT("Malformed legacy header does not trigger an import write"), Fixture.Banks->WriteAttempts, 0);
    TestTrue(TEXT("Both legacy banks stay unchanged"),
        Fixture.Banks->BytesBySlot.OrderIndependentCompareEqual(BeforeLoad));
    return true;
}

#if PLATFORM_WINDOWS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignEpochDiskTest, "GirlSavior.Save.Campaign.EpochIsolation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignEpochDiskTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    const FString Id = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString OldPrefix = TEXT("CampaignTest_") + Id;
    const FString Prefix = TEXT("E1_") + OldPrefix;
    const FString OldKey = OldPrefix + TEXT("_A");
    const FString Key = Prefix + TEXT("_A");
    const FString HistoryKey = Prefix + TEXT("_H_") + FString::ChrN(64, 'a') + TEXT("_B");
    const FString Peer = TEXT("CampaignTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT("_B");
    const FString Marker = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (TEXT("GirlSaviorEpoch1_") + OldPrefix + TEXT(".state"));
    ON_SCOPE_EXIT
    {
        for (const auto& Slot : {OldKey, Key, HistoryKey, Peer})
        {
            if (UGameplayStatics::DoesSaveGameExist(Slot, 0)) { UGameplayStatics::DeleteGameInSlot(Slot, 0); }
        }
        IFileManager::Get().Delete(*Marker);
    };
    FBank Fresh;
    Fresh.Generation = 1;
    Fresh.CampaignId = FGuid::NewGuid();
    FText Error;
    if (!TestTrue(TEXT("Encode a clean Camp"), EncodeCampaignBank(Fresh))) { return false; }
    auto Retired = Fresh.Bytes;
    SetEnvelopeSchema(Retired, 20);
    if (!TestTrue(TEXT("Create synthetic pre-epoch data"), UGameplayStatics::SaveDataToSlot(Retired, OldKey, 0)
        && UGameplayStatics::SaveDataToSlot(Retired, Peer, 0))) { return false; }
    auto Disk = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
    if (!TestNotNull(TEXT("Open epoch in the GUID namespace"), Disk.Get())) { return false; }
    TestFalse(TEXT("Remove only the selected legacy GUID"), UGameplayStatics::DoesSaveGameExist(OldKey, 0));
    TestTrue(TEXT("Leave adjacent namespace alone"), UGameplayStatics::DoesSaveGameExist(Peer, 0));
    TestEqual(TEXT("No resurrection"), Disk->Read(Key).Status, EGirlSaviorSlotReadStatus::Missing);
    TestFalse(TEXT("Reject a cross-namespace write"), Disk->Write(Peer, Fresh.Bytes));
    TestTrue(TEXT("Persist the current bank and its independently typed page"), Disk->Write(Key, Fresh.Bytes)
        && Disk->Write(HistoryKey, Fresh.Bytes));
    TArray<uint8> Encoded;
    TestTrue(TEXT("New history discriminator"), UGameplayStatics::LoadDataFromSlot(Encoded, HistoryKey, 0)
        && Encoded.Num() > 8 && FMemory::Memcmp(Encoded.GetData(), "GHE1", 4) == 0);
    TestTrue(TEXT("New campaign discriminator"), UGameplayStatics::LoadDataFromSlot(Encoded, Key, 0)
        && Encoded.Num() > 8 && FMemory::Memcmp(Encoded.GetData(), "GSE1", 4) == 0);
    Disk.Reset();
    IFileManager::Get().Delete(*Marker);
    Disk = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
    if (!TestNotNull(TEXT("Reopen without marker"), Disk.Get())) { return false; }
    TestTrue(TEXT("Marker repair preserves current bytes"), Disk->Read(Key).Bytes == Fresh.Bytes
        && Disk->Read(HistoryKey).Bytes == Fresh.Bytes);
    TestTrue(TEXT("Copy pre-epoch bank to the new name"), UGameplayStatics::SaveDataToSlot(Retired, Key, 0));
    TestEqual(TEXT("Wrong discriminator cannot become playable"), DecodeCampaignBank(Disk->Read(Key)).Status, EBankStatus::Damaged);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignDiskLeaseTest, "GirlSavior.Save.Campaign.Win64DiskLease",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignDiskLeaseTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    const FString Prefix = FString(TEXT("CampaignTest_")) + Fixture.Namespace.ToString(EGuidFormats::Digits);
    const FString SlotA = Fixture.SlotName(false, TEXT('A'));
    const FString SlotB = Fixture.SlotName(false, TEXT('B'));
    FText Error;
    auto Storage = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
    if (!TestNotNull(TEXT("Acquire the disposable namespace lease"), Storage.Get())
        || !TestEqual(TEXT("Fixture slot A must be absent"), Storage->Read(SlotA).Status, EGirlSaviorSlotReadStatus::Missing)
        || !TestEqual(TEXT("Fixture slot B must be absent"), Storage->Read(SlotB).Status, EGirlSaviorSlotReadStatus::Missing)
        || !TestFalse(TEXT("No legacy profile shares the disposable namespace"),
            UGameplayStatics::DoesSaveGameExist(Fixture.SlotName(true, TEXT('A')), 0)
                || UGameplayStatics::DoesSaveGameExist(Fixture.SlotName(true, TEXT('B')), 0)))
    {
        return false;
    }

    auto* Campaign = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
    auto* Reloaded = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
    ON_SCOPE_EXIT
    {
        if (UGameplayStatics::DoesSaveGameExist(SlotA, 0))
        {
            TestTrue(TEXT("Remove the test's slot A"), UGameplayStatics::DeleteGameInSlot(SlotA, 0));
        }
        if (UGameplayStatics::DoesSaveGameExist(SlotB, 0))
        {
            TestTrue(TEXT("Remove the test's slot B"), UGameplayStatics::DeleteGameInSlot(SlotB, 0));
        }
        if (Campaign)
        {
            Campaign->Deinitialize();
        }
        Reloaded->Deinitialize();
    };
    auto SecondStorage = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
    TestNull(TEXT("A second owner on the same thread cannot acquire the namespace"), SecondStorage.Get());
    SecondStorage.Reset();

    Campaign->SetStorageForTests(MoveTemp(Storage), Fixture.Namespace);
    if (!TestEqual(TEXT("Disk fixture starts fresh"),
            Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready)
        || !TestEqual(TEXT("Store a loadout through the real disk backend"),
            Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(true), Error), EGirlSaviorCampaignCommitResult::Applied))
    {
        return false;
    }
    const FGuid SavedCampaignId = Campaign->GetCampaignId();
    Campaign->Deinitialize();
    Campaign = nullptr;

    auto ReopenedStorage = MakeGirlSaviorLocalCampaignSlotStorage(Prefix, Error);
    if (!TestNotNull(TEXT("The namespace can be opened after the first owner releases it"), ReopenedStorage.Get()))
    {
        return false;
    }
    Reloaded->SetStorageForTests(MoveTemp(ReopenedStorage), Fixture.Namespace);
    if (!TestEqual(TEXT("Reopened disk fixture loads the saved generation"),
        Reloaded->EnsureCampaignLoaded(*Fixture.Table, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        return false;
    }
    TestEqual(TEXT("Disk reload preserves campaign identity"), Reloaded->GetCampaignId(), SavedCampaignId);
    TestEqual(TEXT("Disk reload preserves generation"), Reloaded->GetGeneration(), int64{1});
    const auto* State = Reloaded->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("Saved loadout is available"), State))
    {
        return false;
    }
    TestEqual(TEXT("Disk reload preserves the leading gap"), State->ConfirmedLoadout.Slot1, NAME_None);
    TestEqual(TEXT("Disk reload preserves the confirmed slot"), State->ConfirmedLoadout.Slot3, CampaignTestPistol);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorDeferredDiskResetTest, "GirlSavior.Save.Campaign.DeferredDiskReset",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorDeferredDiskResetTest::RunTest(const FString& Parameters)
{
    FCampaignSaveFixture Fixture;
    const FString Guid = Fixture.Namespace.ToString(EGuidFormats::Digits);
    const FString CampaignPrefix = TEXT("CampaignTest_") + Guid;
    const FString LegacyPrefix = TEXT("WeaponProfileTest_") + Guid;
    TArray<FString> Slots = {Fixture.SlotName(false, TEXT('A')), Fixture.SlotName(false, TEXT('B')),
        Fixture.SlotName(true, TEXT('A')), Fixture.SlotName(true, TEXT('B'))};
    FText Error;
    auto Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, Error, LegacyPrefix);
    if (!TestNotNull(TEXT("Acquire isolated reset fixture"), Storage.Get()))
    {
        return false;
    }
    for (const FString& Slot : Slots)
    {
        if (!TestEqual(TEXT("Only previously absent fixture slots may be used"), Storage->Read(Slot).Status,
            EGirlSaviorSlotReadStatus::Missing))
        {
            return false;
        }
    }
    auto* Campaign = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
    auto* Reloaded = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
    ON_SCOPE_EXIT
    {
        Campaign->Deinitialize();
        Reloaded->Deinitialize();
        for (const FString& Slot : Slots)
        {
            if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
            {
                UGameplayStatics::DeleteGameInSlot(Slot, 0);
            }
        }
    };
    using namespace GirlSavior::CampaignStorage;
    FBank Boundary;
    Boundary.CampaignId = FGuid::NewGuid();
    Boundary.Generation = 1;
    FGirlSaviorExpeditionReceipt Fee;
    Fee.MissionId = TEXT("Supply");
    Fee.ResourceCredits.Add(TEXT("Ore"), 1);
    for (int32 Row = 0; Row < IntentsPerPage - 1; ++Row)
    {
        Fee.RunId = FGuid::NewGuid();
        Boundary.State.ArchivedCreditIntentsV1.Add({Fee.RunId, HashLegacyCreditsV1(Fee)});
    }
    const auto HistoricalRun = Fee;
    for (int32 Row = 0; Row < RecentOrdinaryReports; ++Row)
    {
        Fee.RunId = FGuid::NewGuid();
        Boundary.State.ExpeditionReceipts.Add(Fee);
    }
    Fee.RunId = FGuid::NewGuid();
    if (!TestTrue(TEXT("Place bounded prior head on isolated Win64 disk"), EncodeCampaignBank(Boundary)
        && Storage->Write(Slots[0], Boundary.Bytes))) { return false; }
    Campaign->SetStorageForTests(MoveTemp(Storage), Fixture.Namespace);
    using ECommit = EGirlSaviorCampaignCommitResult;
    using ELoad = EGirlSaviorCampaignLoadStatus;
    if (!TestEqual(TEXT("Start the disk campaign"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready)
        || !TestEqual(TEXT("Ninth legacy result seals a mirrored page on disk"), Campaign->TryCommitLegacyExpeditionCredits(
            *Fixture.Table, Boundary.CampaignId, Fee, {TEXT("Ore")}, Error), ECommit::Applied))
    {
        return false;
    }
    const FString Root = Campaign->GetCommittedCampaignState()->HistoryPageRoot;
    if (!TestEqual(TEXT("Disk head contains a fixed hash reference"), Root.Len(), 64)) { return false; }
    Slots.Add(CampaignPrefix + TEXT("_H_") + Root + TEXT("_A"));
    Slots.Add(CampaignPrefix + TEXT("_H_") + Root + TEXT("_B"));
    Campaign->Deinitialize();
    Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, Error, LegacyPrefix);
    if (!TestTrue(TEXT("Reacquire isolated campaign lease"), Storage.IsValid())) { return false; }
    const FString OtherPrefix = CampaignPrefix.LeftChop(1) + (CampaignPrefix.EndsWith(TEXT("0")) ? TEXT("1") : TEXT("0"));
    const FString OtherPage = OtherPrefix + TEXT("_H_") + Root + TEXT("_A");
    auto Other = MakeGirlSaviorLocalCampaignSlotStorage(OtherPrefix, Error);
    if (!TestTrue(TEXT("Acquire independent neighbouring lease"), Other.IsValid())) { return false; }
    ON_SCOPE_EXIT { Other->DeleteHistoryForReset(OtherPrefix); };
    const auto Page = Storage->Read(Slots[4]);
    TestTrue(TEXT("Both local archive copies contain exactly the same bytes"), Page.Status == EGirlSaviorSlotReadStatus::Present
        && Page.Bytes == Storage->Read(Slots[5]).Bytes);
    TestFalse(TEXT("Campaign cannot write another namespace's page"), Storage->Write(OtherPage, Page.Bytes));
    TestTrue(TEXT("Neighbouring campaign can write its own page"), Other->Write(OtherPage, Page.Bytes));
    Campaign->SetStorageForTests(MoveTemp(Storage), Fixture.Namespace);
    if (!TestEqual(TEXT("Reopen real sealed page"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready)
        || !TestEqual(TEXT("Exact archived disk credit is idempotent"), Campaign->TryCommitLegacyExpeditionCredits(
            *Fixture.Table, Boundary.CampaignId, HistoricalRun, {}, Error), ECommit::AlreadyApplied)
        || !TestEqual(TEXT("Record shotgun extraction"), Campaign->TryCommitLegacyExtractedWeapon(*Fixture.Table,
            Campaign->GetCampaignId(), FGuid::NewGuid(), TEXT("WeaponSearch.Shotgun"), CampaignTestShotgun, Error),
            ECommit::Applied)
        || !TestEqual(TEXT("Create the second bank"), Fixture.CommitLoadout(*Campaign, PistolInLaterSlot(true), Error),
            ECommit::Applied))
    {
        return false;
    }
    auto* Legacy = NewObject<UGirlSaviorWeaponSaveGame>();
    Legacy->Generation = 1;
    Legacy->UnlockedWeaponIds = {CampaignTestPistol, CampaignTestShotgun};
    TestTrue(TEXT("Seed the old profile's first bank"), UGameplayStatics::SaveGameToSlot(Legacy, Slots[2], 0));
    Legacy->Generation = 2;
    TestTrue(TEXT("Seed the old profile's second bank"), UGameplayStatics::SaveGameToSlot(Legacy, Slots[3], 0));
    if (!TestTrue(TEXT("Request a reset at shutdown"), Campaign->RequestResetOnSessionEnd(Error)))
    {
        return false;
    }
    TestTrue(TEXT("Queued reset leaves current ownership available"),
        Campaign->GetCommittedCampaignState()->UnlockedWeaponIds.Contains(CampaignTestShotgun));
    for (const FString& Slot : Slots)
    {
        TestTrue(TEXT("Queued reset keeps banks and both archive copies during play"), UGameplayStatics::DoesSaveGameExist(Slot, 0));
    }
    Campaign->Deinitialize();
    for (const FString& Slot : Slots)
    {
        TestFalse(TEXT("Shutdown removed the fixture bank"), UGameplayStatics::DoesSaveGameExist(Slot, 0));
    }
    TestTrue(TEXT("Reset preserves neighbouring namespace"), Other->Read(OtherPage).Bytes == Page.Bytes);
    auto FreshStorage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, Error, LegacyPrefix);
    if (!TestNotNull(TEXT("Next session acquires the cleared namespace"), FreshStorage.Get()))
    {
        return false;
    }
    Reloaded->SetStorageForTests(MoveTemp(FreshStorage), Fixture.Namespace);
    if (!TestEqual(TEXT("Next session loads defaults"), Reloaded->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto& State = *Reloaded->GetCommittedCampaignState();
    TestTrue(TEXT("Next session starts with only the pistol"), State.UnlockedWeaponIds == TArray<FName>{CampaignTestPistol}
        && State.ConfirmedLoadout.Slot1 == CampaignTestPistol);
    TestTrue(TEXT("Next session has no recorded outcomes"), State.ExpeditionReceipts.IsEmpty());
    TestEqual(TEXT("Opening defaults does not create a new save"), Reloaded->GetGeneration(), int64{0});
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignRescueRosterTest,
    "GirlSavior.Save.Campaign.Rescue.Roster", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignRescueRosterTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Campaign ready"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }

    const FGuid CampaignId = Campaign->GetCampaignId();
    const FName Roster[] = { TEXT("Liora"), TEXT("Ida"), TEXT("Saira") };
    TestEqual(TEXT("Liora was previously rescued"),
        Campaign->TryCommitHeroineRescues(*Fixture.Table, CampaignId, MakeArrayView(Roster, 1), Error), ECommit::Applied);

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("Unverified roster grant waits for readback"),
        Campaign->TryCommitHeroineRescues(*Fixture.Table, CampaignId, Roster, Error), ECommit::Uncertain);
    TSet<FName> Rescued;
    TestTrue(TEXT("Only the previously rescued heroine is published while the grant is unverified"),
        Campaign->GetRescuedHeroineIds(CampaignId, Rescued) && Rescued.Num() == 1 && Rescued.Contains(Roster[0]));

    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    TestEqual(TEXT("Retry confirms the roster grant"),
        Campaign->TryCommitHeroineRescues(*Fixture.Table, CampaignId, Roster, Error), ECommit::Applied);
    TestEqual(TEXT("Granting the full roster advances one generation"), Campaign->GetGeneration(), int64{2});
    TestEqual(TEXT("Grant can be repeated without writing"),
        Campaign->TryCommitHeroineRescues(*Fixture.Table, CampaignId, Roster, Error), ECommit::AlreadyApplied);
    TestEqual(TEXT("Repeated grant leaves the generation unchanged"), Campaign->GetGeneration(), int64{2});

    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Campaign reload is ready"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TestTrue(TEXT("All three heroines are saved"), Reopened->GetRescuedHeroineIds(CampaignId, Rescued)
        && Rescued.Num() == UE_ARRAY_COUNT(Roster)
        && Rescued.Contains(Roster[0]) && Rescued.Contains(Roster[1]) && Rescued.Contains(Roster[2]));
    TestTrue(TEXT("Roster grants create no objective receipts"), Reopened->GetCommittedCampaignState()->RescueObjectiveReceipts.IsEmpty());
    return true;
}

#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignRescuePersistenceTest,
    "GirlSavior.Save.Campaign.Rescue.Persistence", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignRescuePersistenceTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Campaign ready"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const FGuid Id = Campaign->GetCampaignId();
    FGirlSaviorRescueObjectiveReceipt Expected;
    Expected.RunId = FGuid::NewGuid();
    Expected.MissionId = TEXT("Rescue.Liora");
    Expected.HeroineId = TEXT("Liora");
    Expected.Awards.Add({TEXT("EchoThread"), 4});
    FGirlSaviorRescueObjectiveReceipt Verified;
    TestEqual(TEXT("Stale campaign cannot unlock"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, FGuid::NewGuid(), Expected, Verified, Error), ECommit::Rejected);

    auto Malformed = Expected;
    Malformed.Awards[0].Count = 0;
    TestEqual(TEXT("A structurally invalid award cannot write"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, Id, Malformed, Verified, Error), ECommit::Rejected);

    const FString FirstSlot = Fixture.SlotName(false, TEXT('A'));
    Fixture.Banks->UnavailableSlots.Add(FirstSlot);
    TestEqual(TEXT("Unavailable preflight does not write"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, Id, Expected, Verified, Error), ECommit::Uncertain);
    TestEqual(TEXT("Preflight produces no write attempts"), Fixture.Banks->WriteAttempts, 0);
    TestEqual(TEXT("Preflight has no pending candidate to adopt"),
        Campaign->TryResolveRescueObjective(Id, Expected, Verified, Error), ECommit::NoChange);
    Fixture.Banks->UnavailableSlots.Reset();

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadbackWithoutWrite;
    TestEqual(TEXT("A missing candidate is initially unreadable"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, Id, Expected, Verified, Error), ECommit::Uncertain);
    Fixture.Banks->UnavailableSlots.Reset();
    TestEqual(TEXT("Read-only resolution clears the missing candidate"),
        Campaign->TryResolveRescueObjective(Id, Expected, Verified, Error), ECommit::NoChange);
    TestEqual(TEXT("Resolution never retries a write"), Fixture.Banks->WriteAttempts, 1);

    Fixture.Banks->WriteFault = ECampaignTestWriteFault::LoseReadback;
    TestEqual(TEXT("A written candidate waits for readback"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, Id, Expected, Verified, Error), ECommit::Uncertain);
    TestFalse(TEXT("Unverified result returns no receipt"), Verified.RunId.IsValid());
    TestEqual(TEXT("Terminal resolution waits for readable banks"),
        Campaign->TryResolveRescueObjective(Id, Expected, Verified, Error), ECommit::Uncertain);
    Fixture.Banks->UnavailableSlots.Reset();
    Fixture.Banks->WriteFault = ECampaignTestWriteFault::None;
    TestEqual(TEXT("Read-only resolution adopts a verified candidate"),
        Campaign->TryResolveRescueObjective(Id, Expected, Verified, Error), ECommit::Applied);
    TestTrue(TEXT("Resolution returns the exact award batch"), Verified == Expected);
    TestEqual(TEXT("Adoption performs no new write"), Fixture.Banks->WriteAttempts, 2);

    FGirlSaviorExpeditionSettlementRequest Defeat;
    Defeat.RunId = Expected.RunId;
    Defeat.MissionId = Expected.MissionId;
    Defeat.MissionName = FText::FromString(TEXT("Liora rescue"));
    Defeat.RunType = EGirlSaviorExpeditionResultRunType::HeroineRescue;
    Defeat.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Defeat.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::HeroineRescue;
    Defeat.Objective.ObjectiveId = Expected.HeroineId;
    TestEqual(TEXT("A terminal command cannot omit verified completion"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, Id, Defeat, {}, Error), ECommit::Rejected);
    Defeat.Objective.bCompleted = true;
    auto InvalidDefeat = Defeat;
    InvalidDefeat.MissionId = TEXT("Rescue.Other");
    TestEqual(TEXT("The same run cannot settle with another mission"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, Id, InvalidDefeat, {}, Error), ECommit::Rejected);
    TestEqual(TEXT("Verified rescue can settle as a defeat"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, Id, Defeat, {}, Error), ECommit::Applied);
    TestEqual(TEXT("Frozen report retries exactly"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, Id, Defeat, {}, Error), ECommit::AlreadyApplied);

    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Campaign reload is ready"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TSet<FName> Rescued;
    TestTrue(TEXT("Verified ownership survives reload"), Reopened->GetRescuedHeroineIds(Id, Rescued)
        && Rescued.Num() == 1 && Rescued.Contains(Expected.HeroineId));
    TestEqual(TEXT("Evacuation retries are exact even after settlement"),
        Reopened->TryCommitRescueObjective(*Fixture.Table, Id, Expected, Verified, Error), ECommit::AlreadyApplied);
    auto Conflicting = Expected;
    Conflicting.Awards[0].Count += 1;
    TestEqual(TEXT("Different awards conflict with a saved receipt"),
        Reopened->TryCommitRescueObjective(*Fixture.Table, Id, Conflicting, Verified, Error), ECommit::Rejected);
    Conflicting = Expected;
    Conflicting.RunId = FGuid::NewGuid();
    auto OtherHeroine = Conflicting;
    OtherHeroine.HeroineId = TEXT("Ida");
    OtherHeroine.RunId = Expected.RunId;
    TestEqual(TEXT("A second heroine cannot reuse an existing rescue run"),
        Reopened->TryCommitRescueObjective(*Fixture.Table, Id, OtherHeroine, Verified, Error), ECommit::Rejected);
    TestEqual(TEXT("An owned heroine cannot receive a second receipt"),
        Reopened->TryCommitRescueObjective(*Fixture.Table, Id, Conflicting, Verified, Error), ECommit::Rejected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignRescueRosterSettlementTest,
    "GirlSavior.Save.Campaign.Rescue.RosterDoesNotCompleteRun", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignRescueRosterSettlementTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    FCampaignSaveFixture Fixture;
    auto* Campaign = Fixture.NewCampaign();
    FText Error;
    if (!TestEqual(TEXT("Campaign ready"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }

    const FGuid CampaignId = Campaign->GetCampaignId();
    const FName Liora(TEXT("Liora"));
    TestEqual(TEXT("Grant campaign roster ownership"),
        Campaign->TryCommitHeroineRescues(*Fixture.Table, CampaignId, MakeArrayView(&Liora, 1), Error), ECommit::Applied);
    FGirlSaviorExpeditionSettlementRequest Request;
    Request.RunId = FGuid::NewGuid();
    Request.MissionId = TEXT("Rescue.Liora");
    Request.MissionName = FText::FromString(TEXT("Liora rescue"));
    Request.RunType = EGirlSaviorExpeditionResultRunType::HeroineRescue;
    Request.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::HeroineRescue;
    Request.Objective.ObjectiveId = Liora;
    Request.Objective.bCompleted = true;
    TestEqual(TEXT("Roster ownership cannot prove completion"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {}, Error), ECommit::Rejected);
    Request.Objective.bCompleted = false;
    TestEqual(TEXT("Incomplete rescue report can be saved"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {}, Error), ECommit::Applied);
    TestEqual(TEXT("Incomplete report can be retried exactly"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {}, Error), ECommit::AlreadyApplied);
    const auto* Report = Campaign->GetPendingExpeditionResult();
    TestTrue(TEXT("Saved report shows this run did not evacuate the heroine"),
        Report && !Report->Report.Request.Objective.bCompleted);
    FGirlSaviorRescueObjectiveReceipt Expected;
    Expected.RunId = Request.RunId;
    Expected.MissionId = Request.MissionId;
    Expected.HeroineId = TEXT("Ida");
    Expected.Awards.Add({TEXT("EchoThread"), 4});
    FGirlSaviorRescueObjectiveReceipt Verified;
    TestEqual(TEXT("A settled run cannot commit a new objective"),
        Campaign->TryCommitRescueObjective(*Fixture.Table, CampaignId, Expected, Verified, Error), ECommit::Rejected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignConstructionBankValidationTest,
    "GirlSavior.Save.Campaign.Construction.BankValidation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignConstructionBankValidationTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    FConstructionSaveFixture Fixture;
    FBank Bank;
    Bank.CampaignId = Fixture.CampaignId;
    Bank.Generation = 2;
    Bank.State.CampBuildings.ExpeditionTableLevel = 3;
    TestFalse(TEXT("Reject a Table level outside the available transitions"), EncodeCampaignBank(Bank));
    Bank.State.CampBuildings.ExpeditionTableLevel = 2;
    TestFalse(TEXT("Reject an upgraded Table without a corresponding receipt"), EncodeCampaignBank(Bank));
    const auto Purchase = Fixture.TablePurchase();
    Bank.State.CampConstructionPurchaseReceipts = {Purchase, Purchase};
    TestFalse(TEXT("Reject duplicate construction receipts"), EncodeCampaignBank(Bank));
    Bank.State.CampConstructionPurchaseReceipts = {Purchase};
    if (!TestTrue(TEXT("Encode a valid purchased level with its receipt"), EncodeCampaignBank(Bank)))
    {
        return false;
    }

    SetEnvelopeSchema(Bank.Bytes, 11);
    FGirlSaviorSlotRead Relabelled{EGirlSaviorSlotReadStatus::Present, Bank.Bytes};
    TestTrue(TEXT("A v11-labelled record cannot smuggle construction data"),
        DecodeCampaignBank(MoveTemp(Relabelled)).Status == EBankStatus::Damaged);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampaignRescueV3MigrationTest,
    "GirlSavior.Save.Campaign.Rescue.V3Migration", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampaignRescueV3MigrationTest::RunTest(const FString& Parameters)
{
    using ELoad = EGirlSaviorCampaignLoadStatus;
    using ECommit = EGirlSaviorCampaignCommitResult;
    // Captured from the isolated pass 6A CampSuccess test, before its report acknowledgement.
    const FString V3Base64 = TEXT(
        "R1NBVgMAAAACAAAAAAAAAGCsy22bqX9Mt4POlXhzRoycFgAAQC0yikdWQVMDAAAACgIAAPoDAAAFAAkAAAA5zZ4DEgAAACsrVUU1K1JlbGVhc2UtNS45"
        "AAMAAABgAAAAItVUnL5PJqhGByGU0IK0YSwAAACjXJFi90uOHMcSDqP3nSHILAAAACQNQMx7Tungg6L5myfAwNwAAAAA5DLYsA1PiR+3fs+sokr9NgoA"
        "AAAoQ8bhU00sooaObKOMvRdkAAAAADzBXjf7SOQG8IQAtX5xKiYEAAAA7Wiw5OlClPQL2jGiQbtGLigAAAA/dPzPgESwQ98UkZNzIB0XJQAAALVJK7Dp"
        "RCC7tzIEo2AD5FIDAAAAXBDkpLVJoVnEQMWn7t9+VAAAAADJMcg53EfmWhecRJp8jhw+AAAAADMb8HiYT+rr6oS0uaJaucwUAAAADzgxZuBDTS0nzwmA"
        "WqlWaQAAAACfi/gS/Ep1iAzZfKYpvTo4MQAAAEznWnsQTHDSmFdYqVoqIQsNAAAAGGkp191L1h2oZOKdhDjBPAMAAAB4UqHC/krnv/+QF2xV9x1TAQAA"
        "ANSjrG7BTOxA7YuGt8WPQgkDAAAA3XXlKSdGo+B20hCd6twsIxEAAABdpkOvR0nTf44+c5gFu8HZDwAAAOxsJmuPS8ce2eQLowf8QgkBAAAAYT33DepH"
        "P6LpiSe3mklBDAEAAACGGB1ghE9krN7TFqrWx+oNEQEAAFssvI3gQ6dUu/xop2CQon0IAAAAtwZMW/hKYyRwv1uA3dD1zQ8AAABoYwjnWEwja3AbOYSR"
        "XiYWFQAAANa8/51YAU9JghIh4oiokjwLAAAArNCu8m9B/pp/qmSG/NYm+gEAAAALH08XpUXGtOguP7F9kfvQCgAAAINK+TVsQFji9QkYo3wkEJYpAAAA"
        "bsGPtuJCG4tcIVO0/kSIBQEAAAAGheGyws9zQrv0TqUHuot1AQAAADaJ9WS6Qhv9iXKWuk760NUBAAAAgdV9aatBT+bsUUqqKLa3vn8AAABCXpvYRk29"
        "JKisEoR5F2TfRAAAAFJd2llISTISeFl4uIvpuHAJAAAAJ9gOb5VICaaNmZGcpA4YkAIAAADji9UwgkLqlVmx46ZqsOvYAQAAAOeef3E6SbDpMpGziAeB"
        "OBsYAAAAqhwe4l5CR6/Uar+Ju6hETAAAAAB+FUoTo0ni1TyETo0xnv6YBQAAAPwJxGiGSZVw0qxjiYNRhsQDAAAALiATlXmyoeu65X/x8sOQqwUAAACz"
        "3H2Ou0fagKJG05/2TZiTAQAAAEOMc5KcTYgpvps9msCf/24GAAAAllGWq/wI2EWNIte3nlateAEAAADNsIrL3kuM55MTYqhi7+kUAAAAAGIDJ8EfCiOr"
        "Nscey6tfJ3EBAAAA8gpo+6NL71m1Gai6PUTIcwIAAACRhuCvUkkNOjtnc7YeLfJ8AgAAAL39tS4QTawBj/M2gdqlkzMFAAAATzWdUC9J5vayhUmnHGM8"
        "BwAAAADqt2KkOk6Z9B/swZmy4SSCBAAAABlNDENwSVRxaZtph+WwkN8PAAAAvTL+qhRMlVMlXmq23dEyEAEAAAB4VjQSeFY0EnhWNBJ4VjQSBQAAAI7h"
        "ryNYTuFMUsJhjbe+U7kLAAAAHBvjtuwRn9KFn36F4nCZbwEAAADyFcLc0Ey0bKCik5YjbWq+AgAAAIqZF4TsQ8C7GdGzgSInLQcTAAAAAEqK15dGWOi1"
        "Gai6tEZ9SBIAAACG+HlVH0w6k3sIuoMvuWFjAgAAAFK+L2ELQFPakU8NkXyFsZ8BAAAAAVPSefhBr0fnEM+tFlxBlwIAAAA2eiOkyUHqyvgYoo/zG2hY"
        "BgAAAHU/ToBJS4hwBozWpNy2fjwFAAAA9EjQHmhMLi+kU9CJLRCP8QEAAAD6evX8g0J2UFjmqbkyLaD/XgAAAKf70kDlTEhLdVo4sJ5JTogKAAAAKSOl"
        "drVFIwlB2K6Y2GovzwUAAAAHabxfrkDIVYTxZ44/8f9eAQAAAPN6uySDT0ZWwi0vH/+WrUkFAAAA56MEY1lPWQC9IfyMTv0hdwAAAAAOt1CZF04atA36"
        "zLvWf4FXAQAAABIDJ8EeC3OrRcceC3MPx3GGAAAAQOtWStwR9RB+NNOS52rJsgMAAACblUnc503AU4jqVpE5XXxeGwAAAJs1SdznTcBTiOomkTldHF4A"
        "AAAA+wyCp1lDpyAULFSMUM8jljAAAABOfOeCpUMjM8UTa7TzDTGXAAAAADET4igjRx9QZPoQgR7aEOoTAAAA3vDEYDRMJosBcpOqzAn/XQEAAACq4e2T"
        "dXPKECiK+U2gV7FJDgAAAEcunbYDQKjipBh3v5nYxJICAAAA7QoxEWFNVS6jmmevLAihxREAAACpjMuLfEkrZFSYdavhXIdEAQAAACfCJlSyRTFLH+2b"
        "myaxfzICAAAAmL3nnbJF1GdznQ6MZ+Ph/QQAAACIROcEF4esS5SGsbvP8/g5AAAAAIhE5wQXh6xLlIaxu87z+DkAAAAADZJjJzlLeA+zS26YbWaNqBsA"
        "AAAaXIrmDcrDQrJBFLDd8sEoIQAAAIXS87cIXhxKcZ9rLRSKDsUIAAAAe0clCQFAPXZz1pGdEbR1CwEAAAAbIYhCxhZIRbJndhoAKnpQAQAAAHi73/bk"
        "oFC7TbgYQCOvy2AOAAAALgAAAC9TY3JpcHQvR2lybFNhdmlvci5HaXJsU2F2aW9yQ2FtcGFpZ25TYXZlR2FtZQAACQAAAENhbXBhaWduAA8AAABTdHJ1"
        "Y3RQcm9wZXJ0eQABAAAAGAAAAEdpcmxTYXZpb3JDYW1wYWlnblN0YXRlAAEAAAATAAAAL1NjcmlwdC9HaXJsU2F2aW9yAAAAAABADgAAAAoAAABXYXJl"
        "aG91c2UADAAAAE1hcFByb3BlcnR5AAIAAAANAAAATmFtZVByb3BlcnR5AAAAAAAMAAAASW50UHJvcGVydHkAAAAAACMAAAAAAAAAAAEAAAATAAAAVHdp"
        "bGlnaHRBbGxveVNoYXJkAAIAAAATAAAARXhwZWRpdGlvblJlY2VpcHRzAA4AAABBcnJheVByb3BlcnR5AAEAAAAPAAAAU3RydWN0UHJvcGVydHkAAQAA"
        "ABwAAABHaXJsU2F2aW9yRXhwZWRpdGlvblJlY2VpcHQAAQAAABMAAAAvU2NyaXB0L0dpcmxTYXZpb3IAAAAAAHIMAAAAAQAAAAYAAABSdW5JZAAPAAAA"
        "U3RydWN0UHJvcGVydHkAAQAAAAUAAABHdWlkAAEAAAAUAAAAL1NjcmlwdC9Db3JlVU9iamVjdAAAAAAAEAAAAAjGskneFapCSJ5YkH2rrbRlCgAAAE1p"
        "c3Npb25JZAANAAAATmFtZVByb3BlcnR5AAAAAAARAAAAAA0AAABSZXNjdWUuTGlvcmEACAAAAE91dGNvbWUADQAAAEVudW1Qcm9wZXJ0eQACAAAAHQAA"
        "AEVHaXJsU2F2aW9yRXhwZWRpdGlvbk91dGNvbWUAAQAAABMAAAAvU2NyaXB0L0dpcmxTYXZpb3IAAAAAAA0AAABCeXRlUHJvcGVydHkAAAAAACwAAAAA"
        "KAAAAEVHaXJsU2F2aW9yRXhwZWRpdGlvbk91dGNvbWU6OkV4dHJhY3RlZAASAAAARXh0cmFjdGVkV2VhcG9uSWQADQAAAE5hbWVQcm9wZXJ0eQAAAAAA"
        "CQAAAAAFAAAATm9uZQAQAAAAUmVzb3VyY2VDcmVkaXRzAAwAAABNYXBQcm9wZXJ0eQACAAAADQAAAE5hbWVQcm9wZXJ0eQAAAAAADAAAAEludFByb3Bl"
        "cnR5AAAAAAAjAAAAAAAAAAABAAAAEwAAAFR3aWxpZ2h0QWxsb3lTaGFyZAACAAAADwAAAGJIYXNGdWxsUmVwb3J0AA0AAABCb29sUHJvcGVydHkAAAAA"
        "AAAAAAAQBwAAAFJlcG9ydAAPAAAAU3RydWN0UHJvcGVydHkAAQAAACEAAABHaXJsU2F2aW9yRXhwZWRpdGlvblJlc3VsdFJlcG9ydAABAAAAEwAAAC9T"
        "Y3JpcHQvR2lybFNhdmlvcgAAAAAA3AkAAAAIAAAAUmVxdWVzdAAPAAAAU3RydWN0UHJvcGVydHkAAQAAACYAAABHaXJsU2F2aW9yRXhwZWRpdGlvblNl"
        "dHRsZW1lbnRSZXF1ZXN0AAEAAAATAAAAL1NjcmlwdC9HaXJsU2F2aW9yAAAAAADeBwAAAAYAAABSdW5JZAAPAAAAU3RydWN0UHJvcGVydHkAAQAAAAUA"
        "AABHdWlkAAEAAAAUAAAAL1NjcmlwdC9Db3JlVU9iamVjdAAAAAAAEAAAAAjGskneFapCSJ5YkH2rrbRlCgAAAE1pc3Npb25JZAANAAAATmFtZVByb3Bl"
        "cnR5AAAAAAARAAAAAA0AAABSZXNjdWUuTGlvcmEADAAAAE1pc3Npb25OYW1lAA0AAABUZXh0UHJvcGVydHkAAAAAACsAAAAAAgAAAP8BAAAA8f///yEE"
        "PwQwBEEENQQ9BDgENQQgABsEOAQ+BEAESwQAAAgAAABSdW5UeXBlAA0AAABFbnVtUHJvcGVydHkAAgAAACMAAABFR2lybFNhdmlvckV4cGVkaXRpb25S"
        "ZXN1bHRSdW5UeXBlAAEAAAATAAAAL1NjcmlwdC9HaXJsU2F2aW9yAAAAAAANAAAAQnl0ZVByb3BlcnR5AAAAAAA2AAAAADIAAABFR2lybFNhdmlvckV4"
        "cGVkaXRpb25SZXN1bHRSdW5UeXBlOjpIZXJvaW5lUmVzY3VlAAcAAABFbmRpbmcADQAAAEVudW1Qcm9wZXJ0eQACAAAAHAAAAEVHaXJsU2F2aW9yRXhw"
        "ZWRpdGlvbkVuZGluZwABAAAAEwAAAC9TY3JpcHQvR2lybFNhdmlvcgAAAAAADQAAAEJ5dGVQcm9wZXJ0eQAAAAAAKwAAAAAnAAAARUdpcmxTYXZpb3JF"
        "eHBlZGl0aW9uRW5kaW5nOjpGaW5hbEV4aXQACgAAAE9iamVjdGl2ZQAPAAAAU3RydWN0UHJvcGVydHkAAQAAACYAAABHaXJsU2F2aW9yRXhwZWRpdGlv"
        "bk9iamVjdGl2ZVNuYXBzaG90AAEAAAATAAAAL1NjcmlwdC9HaXJsU2F2aW9yAAAAAAB1AQAAAAwAAABPYmplY3RpdmVJZAANAAAATmFtZVByb3BlcnR5"
        "AAAAAAAKAAAAAAYAAABMaW9yYQAFAAAAS2luZAANAAAARW51bVByb3BlcnR5AAIAAAAjAAAARUdpcmxTYXZpb3JFeHBlZGl0aW9uT2JqZWN0aXZlS2lu"
        "ZAABAAAAEwAAAC9TY3JpcHQvR2lybFNhdmlvcgAAAAAADQAAAEJ5dGVQcm9wZXJ0eQAAAAAANgAAAAAyAAAARUdpcmxTYXZpb3JFeHBlZGl0aW9uT2Jq"
        "ZWN0aXZlS2luZDo6SGVyb2luZVJlc2N1ZQALAAAAYkNvbXBsZXRlZAANAAAAQm9vbFByb3BlcnR5AAAAAAAAAAAAEA0AAABDdXJyZW50Q291bnQADAAA"
        "AEludFByb3BlcnR5AAAAAAAEAAAAAP////8MAAAAVGFyZ2V0Q291bnQADAAAAEludFByb3BlcnR5AAAAAAAEAAAAAP////8FAAAATm9uZQALAAAARGVh"
        "dGhDYXVzZQANAAAAVGV4dFByb3BlcnR5AAAAAAAJAAAAAAAAAAD/AAAAAAgAAABCYWdSb3dzAA4AAABBcnJheVByb3BlcnR5AAEAAAAPAAAAU3RydWN0"
        "UHJvcGVydHkAAQAAACUAAABHaXJsU2F2aW9yRXhwZWRpdGlvblNldHRsZW1lbnRCYWdSb3cAAQAAABMAAAAvU2NyaXB0L0dpcmxTYXZpb3IAAAAAAO0C"
        "AAAAAQAAAAsAAABNYXRlcmlhbElkAA0AAABOYW1lUHJvcGVydHkAAAAAABcAAAAAEwAAAFR3aWxpZ2h0QWxsb3lTaGFyZAAOAAAAT3JpZ2luYWxDb3Vu"
        "dAAMAAAASW50UHJvcGVydHkAAAAAAAQAAAAAAgAAAAUAAABGaW5kAA8AAABTdHJ1Y3RQcm9wZXJ0eQABAAAAEgAAAEdpcmxTYXZpb3JSdW5GaW5kAAEA"
        "AAATAAAAL1NjcmlwdC9HaXJsU2F2aW9yAAAAAABuAQAAAA8AAABGaW5kSW5zdGFuY2VJZAAPAAAAU3RydWN0UHJvcGVydHkAAQAAAAUAAABHdWlkAAEA"
        "AAAUAAAAL1NjcmlwdC9Db3JlVU9iamVjdAAAAAAAEAAAAAgAAAAAAAAAAAAAAAAAAAAACQAAAEZpbmRLaW5kAA0AAABFbnVtUHJvcGVydHkAAgAAABcA"
        "AABFR2lybFNhdmlvclJ1bkZpbmRLaW5kAAEAAAATAAAAL1NjcmlwdC9HaXJsU2F2aW9yAAAAAAANAAAAQnl0ZVByb3BlcnR5AAAAAAAjAAAAAB8AAABF"
        "R2lybFNhdmlvclJ1bkZpbmRLaW5kOjpXZWFwb24ADQAAAERlZmluaXRpb25JZAANAAAATmFtZVByb3BlcnR5AAAAAAAJAAAAAAUAAABOb25lAAkAAABT"
        "b3VyY2VJZAANAAAATmFtZVByb3BlcnR5AAAAAAAJAAAAAAUAAABOb25lAAUAAABOb25lAAwAAABEaXNwbGF5TmFtZQANAAAAVGV4dFByb3BlcnR5AAAA"
        "AAB/AAAAAAAAAAAAHAAAAEdpcmxTYXZpb3IuVXBncmFkZU1hdGVyaWFscwAYAAAAVHdpbGlnaHRBbGxveVNoYXJkLk5hbWUA5f///x4EQQQ6BD4EOwQ+"
        "BDoEIABBBEMEPAQ1BEAENQRHBD0EPgQzBD4EIABBBD8EOwQwBDIEMAQAAAAAAAAFAAAATm9uZQAFAAAATm9uZQALAAAAUm93UmVzdWx0cwAOAAAAQXJy"
        "YXlQcm9wZXJ0eQABAAAADwAAAFN0cnVjdFByb3BlcnR5AAEAAAAoAAAAR2lybFNhdmlvckV4cGVkaXRpb25TZXR0bGVtZW50Um93UmVzdWx0AAEAAAAT"
        "AAAAL1NjcmlwdC9HaXJsU2F2aW9yAAAAAAC7AAAAAAEAAAANAAAAQXdhcmRlZENvdW50AAwAAABJbnRQcm9wZXJ0eQAAAAAABAAAAAACAAAACgAAAExv"
        "c3RDb3VudAAMAAAASW50UHJvcGVydHkAAAAAAAQAAAAAAAAAAA8AAABiRmluZERlbGl2ZXJlZAANAAAAQm9vbFByb3BlcnR5AAAAAAAAAAAAAAoAAABi"
        "RmluZExvc3QADQAAAEJvb2xQcm9wZXJ0eQAAAAAAAAAAAAAFAAAATm9uZQAWAAAATmV3bHlVbmxvY2tlZFdlYXBvbklkAA0AAABOYW1lUHJvcGVydHkA"
        "AAAAAAkAAAAABQAAAE5vbmUABQAAAE5vbmUABQAAAE5vbmUAHQAAAFBlbmRpbmdFeHBlZGl0aW9uUmVzdWx0UnVuSWQADwAAAFN0cnVjdFByb3BlcnR5"
        "AAEAAAAFAAAAR3VpZAABAAAAFAAAAC9TY3JpcHQvQ29yZVVPYmplY3QAAAAAABAAAAAIxrJJ3hWqQkieWJB9q620ZRIAAABSZXNjdWVkSGVyb2luZUlk"
        "cwAOAAAAQXJyYXlQcm9wZXJ0eQABAAAADQAAAE5hbWVQcm9wZXJ0eQAAAAAADgAAAAABAAAABgAAAExpb3JhAAUAAABOb25lAAUAAABOb25lAAAAAAA="
    );
    TArray<uint8> V3Bytes;
    if (!TestTrue(TEXT("Decode the original v3 bank"), FBase64::Decode(V3Base64, V3Bytes)))
    {
        return false;
    }
    FCampaignSaveFixture Fixture;
    const FString SourceSlot = Fixture.SlotName(false, TEXT('A'));
    Fixture.Banks->BytesBySlot.Add(SourceSlot, V3Bytes);
    FText Error;
    auto* Campaign = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Open unmodified schema v3 bytes"), Campaign->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    const auto* Pending = Campaign->GetPendingExpeditionResult();
    const FName Liora(TEXT("Liora"));
    if (!TestTrue(TEXT("V3 bank has a completed pending Liora rescue"), Pending && Pending->bHasFullReport
        && Pending->Report.Request.Objective.bCompleted && Pending->Report.Request.Objective.ObjectiveId == Liora))
    {
        return false;
    }
    const auto Request = Pending->Report.Request;
    const FGuid CampaignId = Campaign->GetCampaignId();
    TestTrue(TEXT("Loading leaves the original bytes and generation intact"),
        Fixture.Banks->BytesBySlot.FindRef(SourceSlot) == V3Bytes && Fixture.Banks->WriteAttempts == 0);
    TestTrue(TEXT("Migration fabricates no receipt"), Campaign->GetCommittedCampaignState()->RescueObjectiveReceipts.IsEmpty());
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestNotNull(TEXT("Load the Camp for the legacy rescue gate"), Camp))
    {
        return false;
    }
    FGirlSaviorCampaignState LegacyQuote = *Campaign->GetCommittedCampaignState();
    LegacyQuote.Warehouse.Add(ConstructionMaterials, 6);
    LegacyQuote.Warehouse.Add(ConstructionAssembly, 1);
    TestEqual(TEXT("The real v3 rescued roster qualifies for Table II with enough stock"),
        GirlSavior::CampConstruction::EvaluateCampConstructionOffer(LegacyQuote, *Camp,
            EGirlSaviorCampBuilding::ExpeditionTable).State,
        EGirlSaviorCampConstructionOfferState::Available);
    TestEqual(TEXT("Exact historic terminal retry succeeds without an objective receipt"),
        Campaign->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {}, Error), ECommit::AlreadyApplied);
    TestEqual(TEXT("Acknowledge the old report"), Campaign->TryAcknowledgeExpeditionResult(*Fixture.Table,
        CampaignId, Request.RunId, Error), ECommit::Applied);
    const auto Bytes = Fixture.Banks->BytesBySlot.FindRef(Fixture.SlotName(false, TEXT('B')));
    TestTrue(TEXT("Acknowledgement writes the current schema"), Bytes.Num() > 4
        && Bytes[4] == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion);
    auto* Reopened = Fixture.NewCampaign();
    if (!TestEqual(TEXT("Reopen migrated bank"), Reopened->EnsureCampaignLoaded(*Fixture.Table, Error), ELoad::Ready))
    {
        return false;
    }
    TestNull(TEXT("The pending pointer is cleared"), Reopened->GetPendingExpeditionResult());
    TSet<FName> Roster;
    TestTrue(TEXT("Liora remains owned"), Reopened->GetRescuedHeroineIds(CampaignId, Roster) && Roster.Contains(Liora));
    TestTrue(TEXT("Rewrite fabricates no receipt"), Reopened->GetCommittedCampaignState()->RescueObjectiveReceipts.IsEmpty());
    TestEqual(TEXT("The historic report survives the rewrite"),
        Reopened->TryCommitExpeditionResult(*Fixture.Table, CampaignId, Request, {}, Error), ECommit::AlreadyApplied);
    TestEqual(TEXT("Acknowledgement remains idempotent"), Reopened->TryAcknowledgeExpeditionResult(*Fixture.Table,
        CampaignId, Request.RunId, Error), ECommit::AlreadyApplied);
    return true;
}

#endif
