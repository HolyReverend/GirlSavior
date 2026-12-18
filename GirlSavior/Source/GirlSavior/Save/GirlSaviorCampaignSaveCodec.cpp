#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Serialization/CustomVersion.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Save/GirlSaviorWeaponSaveGame.h"
#include "Story/GirlSaviorRelationshipProgression.h"

namespace GirlSavior::CampaignStorage
{
namespace
{
#if WITH_DEV_AUTOMATION_TESTS
FCampaignHistoryWork HistoryWork;
#endif
constexpr uint32 CampaignMagic = 0x56415347; // GSAV
constexpr int32 HeaderWithoutCrcBytes = CampaignHeaderBytes - sizeof(uint32);
constexpr uint32 HuntSchemaVersion = 7;
constexpr uint32 ProgressionSchemaVersion = 8;
constexpr uint32 ProgressionPurchaseSchemaVersion = 9;
constexpr uint32 ExpeditionCheckpointSchemaVersion = 10;
constexpr uint32 ResourceGatheringSchemaVersion = 11;
constexpr uint32 CampConstructionSchemaVersion = 12;
constexpr uint32 ReconnaissanceSchemaVersion = 13;
constexpr uint32 StoryCheckpointSchemaVersion = 14;
constexpr uint32 RelationshipsSchemaVersion = 15;
constexpr uint32 PersonalRequestsSchemaVersion = 16;
constexpr uint32 GameMenusSchemaVersion = 17;
constexpr uint32 ExpeditionTeachingSchemaVersion = 18;
constexpr uint32 GeneratedDepartureGeometrySchemaVersion = 19;
constexpr uint32 RuntimeExpeditionCheckpointSchemaVersion = 20;
constexpr uint32 CampaignVisitsSchemaVersion = 21;
constexpr int32 MaximumExpeditionTeachingMissions = 64;
static_assert(UGirlSaviorCampaignSaveGame::CurrentSchemaVersion == CampaignVisitsSchemaVersion,
    "Install the ordered campaign migrations before incrementing the schema.");

template <typename UInt>
void AppendLittleEndian(TArray<uint8>& Bytes, UInt Value)
{
    for (uint32 Byte = 0; Byte < sizeof(UInt); ++Byte)
    {
        Bytes.Add(static_cast<uint8>(Value >> (Byte * 8)));
    }
}

template <typename UInt>
UInt ReadLittleEndian(const uint8*& Bytes)
{
    UInt Value = 0;
    for (uint32 Byte = 0; Byte < sizeof(UInt); ++Byte)
    {
        Value |= static_cast<UInt>(*Bytes++) << (Byte * 8);
    }
    return Value;
}

bool SkipSaveHeaderString(const uint8*& Field, const uint8* End)
{
    if (End - Field < sizeof(int32))
    {
        return false;
    }
    const int32 SignedLength = static_cast<int32>(ReadLittleEndian<uint32>(Field));
    constexpr int32 MaxHeaderStringCharacters = 1024;
    if (SignedLength < -MaxHeaderStringCharacters || SignedLength > MaxHeaderStringCharacters)
    {
        return false;
    }
    const int32 ByteLength = SignedLength < 0 ? -SignedLength * sizeof(UTF16CHAR) : SignedLength;
    if (End - Field < ByteLength)
    {
        return false;
    }
    Field += ByteLength;
    return true;
}

bool HasSupportedLegacyHeader(const TArray<uint8>& Bytes)
{
    // UE5's stock header reader asserts on unknown custom-version encodings before the SaveGame sees the archive.
    constexpr uint32 UnrealSaveMagic = 0x53415647; // GVAS
    constexpr uint32 LegacyUnrealHeaderVersion = 3;
    constexpr int32 BranchOffset = 5 * sizeof(uint32) + 3 * sizeof(uint16);
    constexpr int32 CustomVersionEntryBytes = 5 * sizeof(uint32);
    if (Bytes.Num() < BranchOffset || Bytes.Num() > MaxCampaignPayloadBytes)
    {
        return false;
    }
    const uint8* Start = Bytes.GetData();
    const uint8* End = Start + Bytes.Num();
    const uint8* Field = Start;
    const uint32 Magic = ReadLittleEndian<uint32>(Field);
    const uint32 HeaderVersion = ReadLittleEndian<uint32>(Field);
    Field = Start + BranchOffset;
    if (Magic != UnrealSaveMagic || HeaderVersion != LegacyUnrealHeaderVersion || !SkipSaveHeaderString(Field, End)
        || End - Field < 2 * sizeof(uint32))
    {
        return false;
    }
    const uint32 CustomVersionFormat = ReadLittleEndian<uint32>(Field);
    const uint32 CustomVersionCount = ReadLittleEndian<uint32>(Field);
    if (CustomVersionFormat != static_cast<uint32>(ECustomVersionSerializationFormat::Optimized)
        || CustomVersionCount > (End - Field) / CustomVersionEntryBytes)
    {
        return false;
    }
    Field += CustomVersionCount * CustomVersionEntryBytes;
    const int64 ClassNameOffset = Field - Start;
    if (!SkipSaveHeaderString(Field, End) || Field == End)
    {
        return false;
    }
    FMemoryReader Reader(Bytes, true);
    Reader.Seek(ClassNameOffset);
    FString ClassName;
    Reader << ClassName;
    return !Reader.IsError() && ClassName == UGirlSaviorWeaponSaveGame::StaticClass()->GetPathName();
}

uint32 CalculateCampaignCrc(const uint8* Header, const uint8* Payload, uint32 PayloadBytes)
{
    const uint32 HeaderCrc = FCrc::MemCrc32(Header, HeaderWithoutCrcBytes);
    return FCrc::MemCrc32(Payload, static_cast<int32>(PayloadBytes), HeaderCrc);
}

FBank MakeBankFromSlot(FGirlSaviorSlotRead Slot)
{
    FBank Bank;
    switch (Slot.Status)
    {
    case EGirlSaviorSlotReadStatus::Missing:
        break;
    case EGirlSaviorSlotReadStatus::Unavailable:
        Bank.Status = EBankStatus::Unavailable;
        break;
    case EGirlSaviorSlotReadStatus::Present:
        Bank.Status = EBankStatus::Damaged;
        Bank.Bytes = MoveTemp(Slot.Bytes);
        break;
    }
    return Bank;
}

bool HasPositiveCounts(const TMap<FName, int32>& Counts)
{
    for (const TPair<FName, int32>& Entry : Counts)
    {
        if (Entry.Key.IsNone() || Entry.Value <= 0)
        {
            return false;
        }
    }
    return true;
}

bool HasValidFullReport(const FGirlSaviorExpeditionReceipt& Receipt, const TSet<FName>& Owned,
    const TArray<FName>& OpenRegions, int64 BankedExperience)
{
    const auto& Report = Receipt.Report;
    const auto& Request = Report.Request;
    const auto Outcome = Request.Ending == EGirlSaviorExpeditionEnding::Defeated
        ? EGirlSaviorExpeditionOutcome::Defeated : EGirlSaviorExpeditionOutcome::Extracted;
    if (!IsValidExpeditionSettlementRequest(Request) || Request.RunId != Receipt.RunId
        || Request.MissionId != Receipt.MissionId || Outcome != Receipt.Outcome
        || Request.BagRows.Num() != Report.RowResults.Num())
    {
        return false;
    }
    if (Report.PriorEnemyExperience < 0 || Report.PriorEnemyExperience > Request.Experience.StartingExperience
        || Report.FirstVisitStartingExperience < INDEX_NONE
        || (Report.FirstVisitStartingExperience != INDEX_NONE && (!Request.Experience.bHasExperience
            || Report.FirstVisitStartingExperience > Request.Experience.StartingExperience - Report.PriorEnemyExperience)))
    {
        return false;
    }
    FName PreviousMaterialId;
    for (const auto& Deposit : Report.PriorDeposits)
    {
        if (Deposit.MaterialId.IsNone() || Deposit.OriginalCount <= 0 || Deposit.DisplayName.IsEmpty()
            || Deposit.Find != FGirlSaviorRunFind{}
            || (!PreviousMaterialId.IsNone() && !PreviousMaterialId.LexicalLess(Deposit.MaterialId)))
        {
            return false;
        }
        PreviousMaterialId = Deposit.MaterialId;
    }
    if (Request.Experience.bHasExperience)
    {
        int64 FinalExperience = 0;
        const auto& Rules = Request.Experience.Rules;
        const int64 StartingExperience = Report.FirstVisitStartingExperience == INDEX_NONE
            ? Request.Experience.StartingExperience : Report.FirstVisitStartingExperience;
        if (!Request.Experience.TryGetFinalExperience(Request.Objective.bCompleted, FinalExperience)
            || FinalExperience > BankedExperience
            || Report.LevelBefore != Rules.ProjectHeroLevel(StartingExperience)
            || Report.LevelAfter != Rules.ProjectHeroLevel(FinalExperience))
        {
            return false;
        }
    }

    FName DeliveredWeaponId;
    FName DeliveredRegionId;
    TMap<FName, int32> AwardedResources;
    for (int32 RowIndex = 0; RowIndex < Request.BagRows.Num(); ++RowIndex)
    {
        const auto& Row = Request.BagRows[RowIndex];
        const auto& Result = Report.RowResults[RowIndex];
        if (Result != CalculateExpeditionSettlementRow(Row, Request.Ending))
        {
            return false;
        }
        if (Result.AwardedCount > 0)
        {
            AwardedResources.Add(Row.MaterialId, Result.AwardedCount);
        }
        if (Result.bFindDelivered)
        {
            if (Row.Find.FindKind == EGirlSaviorRunFindKind::RegionMap)
            {
                DeliveredRegionId = Row.Find.DefinitionId;
            }
            else if (Row.Find.FindKind == EGirlSaviorRunFindKind::Weapon)
            {
                DeliveredWeaponId = Row.Find.DefinitionId;
            }
        }
    }
    return DeliveredWeaponId == Receipt.ExtractedWeaponId
        && DeliveredRegionId == Report.NewlyUnlockedRegionId
        && (DeliveredRegionId.IsNone() || OpenRegions.Contains(DeliveredRegionId))
        && AwardedResources.OrderIndependentCompareEqual(Receipt.ResourceCredits)
        && (Report.NewlyUnlockedWeaponId.IsNone()
            || (Report.NewlyUnlockedWeaponId == DeliveredWeaponId && Owned.Contains(DeliveredWeaponId)));
}

bool HasValidCampaignProgression(const FGirlSaviorCampaignProgression& Progression, const TSet<FName>& Owned,
    uint32 SchemaVersion)
{
    constexpr int32 MaximumRank = 3;
    if (Progression.LioraChainLightningRank < 0 || Progression.LioraChainLightningRank > MaximumRank
        || Progression.LioraStaticTraceRank < 0 || Progression.LioraStaticTraceRank > MaximumRank
        || (SchemaVersion < PersonalRequestsSchemaVersion && Progression.GetPurchasedSupportRankSum() != 0)
        || Progression.BankedExperience < 0 || (SchemaVersion < ProgressionSchemaVersion
        && (Progression.BankedExperience != 0 || !Progression.PassiveRanks.IsEmpty() || !Progression.WeaponRanks.IsEmpty())))
    {
        return false;
    }
    for (const auto& Entry : Progression.PassiveRanks)
    {
        if (Entry.Key > EGirlSaviorHeroPassiveProgressionLine::MagicalResistance
            || Entry.Value < 1 || Entry.Value > MaximumRank)
        {
            return false;
        }
    }
    for (const auto& Entry : Progression.WeaponRanks)
    {
        const auto& Ranks = Entry.Value;
        if (!Owned.Contains(Entry.Key)
            || Ranks.DamageRank < 0 || Ranks.DamageRank > MaximumRank
            || Ranks.AttackRateRank < 0 || Ranks.AttackRateRank > MaximumRank
            || (Ranks.DamageRank == 0 && Ranks.AttackRateRank == 0))
        {
            return false;
        }
    }
    return true;
}

bool HasValidProgressionPurchaseReceipts(const FGirlSaviorCampaignState& State, FGuid CampaignId, uint32 SchemaVersion)
{
    using namespace GirlSavior::Progression;
    const auto& Receipts = State.ProgressionPurchaseReceipts;
    if (Receipts.Num() > (SchemaVersion < PersonalRequestsSchemaVersion ? MaximumPilotPurchaseReceipts : MaximumPurchaseReceipts)
        || (SchemaVersion < ProgressionPurchaseSchemaVersion && !Receipts.IsEmpty()))
    {
        return false;
    }

    TSet<FGuid> OperationIds;
    TMap<EGirlSaviorProgressionUpgrade, int32> ReceiptRanks;
    for (const auto& Receipt : Receipts)
    {
        int32& ValidatedRank = ReceiptRanks.FindOrAdd(Receipt.Upgrade);
        if (!Receipt.IsValid() || Receipt.CampaignId != CampaignId || OperationIds.Contains(Receipt.OperationId)
            || ValidatedRank != Receipt.ExpectedPriorRank
            || (SchemaVersion < PersonalRequestsSchemaVersion && IsSupportPurchase(Receipt.Upgrade)))
        {
            return false;
        }
        const int32 ResultingRank = State.Progression.GetUpgradeRank(Receipt.Upgrade, Receipt.WeaponId);
        if (ResultingRank < Receipt.ExpectedPriorRank + 1)
        {
            return false;
        }
        OperationIds.Add(Receipt.OperationId);
        ++ValidatedRank;
    }
    return ReceiptRanks.FindRef(EGirlSaviorProgressionUpgrade::LioraChainLightning) == State.Progression.LioraChainLightningRank
        && ReceiptRanks.FindRef(EGirlSaviorProgressionUpgrade::LioraStaticTrace) == State.Progression.LioraStaticTraceRank;
}

bool HasValidCampConstruction(const FGirlSaviorCampaignState& State, FGuid CampaignId, uint32 SchemaVersion)
{
    using namespace GirlSavior::CampConstruction;
    const auto& Receipts = State.CampConstructionPurchaseReceipts;
    const auto Offers = GetCampConstructionOffers();
    if (Receipts.Num() > Offers.Num() || (SchemaVersion < CampConstructionSchemaVersion && !Receipts.IsEmpty()))
    {
        return false;
    }

    TSet<FGuid> OperationIds;
    TSet<EGirlSaviorCampBuilding> PurchasedBuildings;
    for (const auto& Receipt : Receipts)
    {
        const auto* Offer = FindCampConstructionOffer(Receipt.Building);
        if (!Offer || !Receipt.IsValid() || Receipt.CampaignId != CampaignId || Receipt.ShownCost != Offer->Cost
            || OperationIds.Contains(Receipt.OperationId) || PurchasedBuildings.Contains(Receipt.Building))
        {
            return false;
        }
        OperationIds.Add(Receipt.OperationId);
        PurchasedBuildings.Add(Receipt.Building);
    }
    for (const auto& Offer : Offers)
    {
        const uint8 ExpectedSavedLevel = PurchasedBuildings.Contains(Offer.Building) ? Offer.TargetLevel : Offer.RequiredCurrentLevel;
        if (State.CampBuildings.GetLevel(Offer.Building) != ExpectedSavedLevel)
        {
            return false;
        }
    }
    return true;
}

bool HasValidGeneratedDepartures(const FGirlSaviorCampaignState& State, uint32 SchemaVersion)
{
    const auto& Departures = State.LatestGeneratedDepartures;
    if (SchemaVersion < GeneratedDepartureGeometrySchemaVersion)
    {
        return Departures.IsEmpty();
    }
    if (Departures.Num() > FGirlSaviorCampaignState::MaximumTrackedGeneratedDepartures)
    {
        return false;
    }
    TMap<FName, TSet<FName>> RegionsByMission;
    TSet<FGuid> RunIds;
    for (const auto& Departure : Departures)
    {
        if (!Departure.IsValid() || GirlSavior::FixedTestExpedition::IsMission(Departure.MissionId)
            || RunIds.Contains(Departure.RunId))
        {
            return false;
        }
        bool bAlreadyTracked = false;
        RegionsByMission.FindOrAdd(Departure.MissionId).Add(Departure.RegionId, &bAlreadyTracked);
        if (bAlreadyTracked)
        {
            return false;
        }
        RunIds.Add(Departure.RunId);
    }
    return true;
}

bool HasValidCampaignValues(const FGirlSaviorCampaignState& State, FGuid CampaignId, uint32 SchemaVersion)
{
    const TArray<FName>& SupportIds = State.ConfirmedSupportIds;
    if (SupportIds.Num() > FGirlSaviorCampaignState::ConfirmedSupportSlotCount
        || (SupportIds.Num() == 2 && !SupportIds[0].IsNone() && SupportIds[0] == SupportIds[1]))
    {
        return false;
    }
    if (!FMath::IsFinite(State.HeroHealthFraction) || State.HeroHealthFraction <= 0.f
        || State.HeroHealthFraction > 1.f || !State.Visits.IsValid(State)
        || (SchemaVersion < CampaignVisitsSchemaVersion && !State.Visits.Receipts.IsEmpty())) { return false; }
    const FGirlSaviorExpeditionCheckpoint* Checkpoint = State.GetActiveExpeditionCheckpoint();
    FGirlSaviorExpeditionCheckpoint EmptyCheckpoint;
    if (State.ActiveExpeditionCheckpoint.RecordVersion >= 1
        && State.ActiveExpeditionCheckpoint.RecordVersion <= FGirlSaviorExpeditionCheckpoint::CurrentRecordVersion)
    {
        // An older Camp bank can contain its own version of the empty record.
        EmptyCheckpoint.RecordVersion = State.ActiveExpeditionCheckpoint.RecordVersion;
    }
    const auto& CompletedLessons = State.CompletedExpeditionTeachingMissionIds;
    if (!HasPositiveCounts(State.Warehouse) || !HasValidCampConstruction(State, CampaignId, SchemaVersion)
        || !HasValidGeneratedDepartures(State, SchemaVersion)
        || CompletedLessons.Num() > MaximumExpeditionTeachingMissions || CompletedLessons.Contains(NAME_None)
        || CompletedLessons.Contains(GirlSavior::FixedTestExpedition::MissionId)
        || (SchemaVersion < ExpeditionTeachingSchemaVersion && !CompletedLessons.IsEmpty())
        || (SchemaVersion < ReconnaissanceSchemaVersion && !State.UnlockedRegionIds.IsEmpty())
        || (SchemaVersion < StoryCheckpointSchemaVersion ? !State.Story.IsEmpty() : !State.Story.IsStructurallyValid())
        || (SchemaVersion < RelationshipsSchemaVersion && State.Story.HasRelationshipProgress())
        || (Checkpoint && (SchemaVersion < ExpeditionCheckpointSchemaVersion
            || (SchemaVersion < RuntimeExpeditionCheckpointSchemaVersion
                && Checkpoint->RecordVersion >= FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion)
            || (Checkpoint->Route.IsRuntimeGenerated() && !State.LatestGeneratedDepartures.ContainsByPredicate([Checkpoint](const auto& Row)
                {
                    return Row.RunId == Checkpoint->RunId && Row.MissionId == Checkpoint->MissionId
                        && Row.RegionId == Checkpoint->Route.Runtime.RegionId;
                }))
            || (SchemaVersion < PersonalRequestsSchemaVersion
                && Checkpoint->RecordVersion >= FGirlSaviorExpeditionCheckpoint::PersonalRequestRecordVersion)
            || (SchemaVersion < ReconnaissanceSchemaVersion
                && Checkpoint->RecordVersion >= FGirlSaviorExpeditionCheckpoint::ReconnaissanceRecordVersion)
            || (Checkpoint->RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
                && State.UnlockedRegionIds.Contains(Checkpoint->Reconnaissance.TargetRegionId))
            || (SchemaVersion < ResourceGatheringSchemaVersion
                && Checkpoint->RecordVersion >= FGirlSaviorExpeditionCheckpoint::ResourceGatheringRecordVersion)
            || State.ResumeDestination != EGirlSaviorResumeDestination::Expedition
            || State.PendingExpeditionResultRunId.IsValid() || !Checkpoint->IsStructurallyValid()
            || Checkpoint->Experience.StartingExperience != State.Progression.BankedExperience))
        || (!Checkpoint && ((State.ResumeDestination != EGirlSaviorResumeDestination::Camp
                && !(SchemaVersion >= GameMenusSchemaVersion && State.ResumeDestination == EGirlSaviorResumeDestination::Story
                    && State.Story.Checkpoint.IsSet() && !State.PendingExpeditionResultRunId.IsValid()))
            || !State.ActiveExpeditionCheckpoint.MatchesIntent(EmptyCheckpoint))))
    {
        return false;
    }
    using namespace GirlSavior::Story;
    const int32 CopperRingCount = State.Warehouse.FindRef(LioraCopperRingId);
    const bool bAcceptedRequest = State.Story.HasCompletedScene(LioraRequestSceneId);
    const bool bCompletedHandover = State.Story.HasCompletedScene(LioraHandoverSceneId);
    const bool bHasSupportRanks = State.Progression.LioraChainLightningRank != 0 || State.Progression.LioraStaticTraceRank != 0;
    const bool bCompletedConductorScene = State.Story.HasCompletedScene(LioraConductorSceneId);
    if (CopperRingCount > 1 || (CopperRingCount == 1 && (!bAcceptedRequest || bCompletedHandover))
        || (bHasSupportRanks && !bCompletedHandover) || (bCompletedConductorScene && !bHasSupportRanks)
        || (Checkpoint && !Checkpoint->Launch.PersonalRequestId.IsNone()
            && !State.Visits.HasDeliveredRequest(Checkpoint->RunId) && !CanSearchForLioraCopperRing(State))
        || (Checkpoint && Checkpoint->SupportSlots.ContainsByPredicate([&State](const auto& Slot)
        {
            return Slot.HeroineId == LioraHeroineId
                && (Slot.ActiveRank != State.Progression.LioraChainLightningRank
                    || Slot.PassiveRank != State.Progression.LioraStaticTraceRank);
        }))
        || (SchemaVersion < PersonalRequestsSchemaVersion
            && (bAcceptedRequest || CopperRingCount != 0 || bHasSupportRanks
                || IsLioraPersonalRequestScene(State.Story.Checkpoint.SceneId)
                || State.Story.ReadMarksBySceneId.Contains(LioraRequestSceneId)
                || State.Story.ReadMarksBySceneId.Contains(LioraHandoverSceneId)
                || State.Story.ReadMarksBySceneId.Contains(LioraConductorSceneId))))
    {
        return false;
    }

    FName PreviousRegionId;
    for (const FName RegionId : State.UnlockedRegionIds)
    {
        if (!GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(RegionId)
            || RegionId == UGirlSaviorExpeditionCatalog::GetStartingRegionId()
            || (!PreviousRegionId.IsNone() && !PreviousRegionId.LexicalLess(RegionId)))
        {
            return false;
        }
        PreviousRegionId = RegionId;
    }

    TSet<FName> Rescued;
    for (const FName HeroineId : State.RescuedHeroineIds)
    {
        if (HeroineId.IsNone() || Rescued.Contains(HeroineId))
        {
            return false;
        }
        Rescued.Add(HeroineId);
    }

    TMap<FGuid, const FGirlSaviorRescueObjectiveReceipt*> RescueByRun;
    TSet<FName> RescueReceiptHeroineIds;
    for (const auto& Receipt : State.RescueObjectiveReceipts)
    {
        if (!Receipt.RunId.IsValid() || Receipt.MissionId.IsNone() || Receipt.HeroineId.IsNone()
            || !Receipt.HasCanonicalAwards() || !Rescued.Contains(Receipt.HeroineId)
            || RescueReceiptHeroineIds.Contains(Receipt.HeroineId) || RescueByRun.Contains(Receipt.RunId))
        {
            return false;
        }
        RescueReceiptHeroineIds.Add(Receipt.HeroineId);
        RescueByRun.Add(Receipt.RunId, &Receipt);
    }
    if (Checkpoint)
    {
        const auto* Rescue = RescueByRun.FindRef(Checkpoint->RunId);
        const bool bCompletedRescue = Checkpoint->RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue
            && Checkpoint->Objective.bCompleted;
        if (bCompletedRescue != (Rescue != nullptr) || (Rescue && !Checkpoint->MatchesRescueReceipt(*Rescue))
            || (Checkpoint->RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue
                && !Checkpoint->Objective.bCompleted && Rescued.Contains(Checkpoint->Objective.ObjectiveId)))
        {
            return false;
        }
    }

    TSet<FName> Owned;
    for (const FName WeaponId : State.UnlockedWeaponIds)
    {
        if (WeaponId.IsNone() || Owned.Contains(WeaponId))
        {
            return false;
        }
        Owned.Add(WeaponId);
    }
    if (!Owned.Contains(GirlSavior::Weapons::GetStarterWeaponId())
        || (!State.HuntTargetId.IsNone() && !Owned.Contains(State.HuntTargetId))
        || !HasValidCampaignProgression(State.Progression, Owned, SchemaVersion)
        || !HasValidProgressionPurchaseReceipts(State, CampaignId, SchemaVersion))
    {
        return false;
    }

    const FGirlSaviorWeaponLoadout& Loadout = State.ConfirmedLoadout;
    TSet<FName> Equipped;
    for (const FName WeaponId : {Loadout.Slot1, Loadout.Slot2, Loadout.Slot3})
    {
        if (!WeaponId.IsNone())
        {
            if (!Owned.Contains(WeaponId) || Equipped.Contains(WeaponId))
            {
                return false;
            }
            Equipped.Add(WeaponId);
        }
    }
    if (Equipped.IsEmpty())
    {
        return false;
    }

    TSet<FGuid> SettledRuns;
    FBlake3Hash Root;
    if (!State.HistoryPageRoot.IsEmpty() && (!TryLexFromString(Root, FStringView(State.HistoryPageRoot))
        || Root.IsZero() || !LexToString(Root).Equals(State.HistoryPageRoot, ESearchCase::CaseSensitive)))
    {
        return false;
    }
    for (const auto* Intents : {&State.ArchivedExpeditionIntentsV1, &State.ArchivedCreditIntentsV1})
    {
        for (const auto& Archived : *Intents)
        {
            if (!Archived.RunId.IsValid() || Archived.Digest.IsZero() || SettledRuns.Contains(Archived.RunId)
                || RescueByRun.Contains(Archived.RunId))
            {
                return false;
            }
            SettledRuns.Add(Archived.RunId);
        }
    }
    TSet<FName> PreviouslyDeliveredWeapons{GirlSavior::Weapons::GetStarterWeaponId()};
    TSet<FName> PreviouslyDeliveredRegions;
    FGuid LatestFullResultRunId;
    for (const FGirlSaviorExpeditionReceipt& Receipt : State.ExpeditionReceipts)
    {
        if (!Receipt.RunId.IsValid() || SettledRuns.Contains(Receipt.RunId) || Receipt.MissionId.IsNone()
            || (Receipt.Outcome != EGirlSaviorExpeditionOutcome::Extracted && Receipt.Outcome != EGirlSaviorExpeditionOutcome::Defeated)
            || (!Receipt.ExtractedWeaponId.IsNone()
                && (Receipt.Outcome != EGirlSaviorExpeditionOutcome::Extracted || !Owned.Contains(Receipt.ExtractedWeaponId)))
            || !HasPositiveCounts(Receipt.ResourceCredits) || Receipt.ResourceCredits.Contains(LioraCopperRingId))
        {
            return false;
        }
        if (const auto* Rescue = RescueByRun.FindRef(Receipt.RunId))
        {
            const auto& Request = Receipt.Report.Request;
            if (!Receipt.bHasFullReport || Request.RunType != EGirlSaviorExpeditionResultRunType::HeroineRescue
                || Request.MissionId != Rescue->MissionId
                || Request.Objective.Kind != EGirlSaviorExpeditionObjectiveKind::HeroineRescue
                || Request.Objective.ObjectiveId != Rescue->HeroineId || !Request.Objective.bCompleted)
            {
                return false;
            }
        }
        SettledRuns.Add(Receipt.RunId);
        if (Receipt.bHasFullReport)
        {
            if ((SchemaVersion < HuntSchemaVersion && Receipt.Report.Request.RunType == EGirlSaviorExpeditionResultRunType::Hunt)
                || (SchemaVersion < ReconnaissanceSchemaVersion
                    && Receipt.Report.Request.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance)
                || (SchemaVersion < ProgressionSchemaVersion && Receipt.Report.Request.Experience.bHasExperience)
                || (SchemaVersion < PersonalRequestsSchemaVersion
                    && Receipt.Report.Request.BagRows.ContainsByPredicate([](const auto& Row)
                        { return Row.Find.FindKind == EGirlSaviorRunFindKind::RequestItem; }))
                || !HasValidFullReport(Receipt, Owned, State.UnlockedRegionIds, State.Progression.BankedExperience)
                || (!Receipt.Report.NewlyUnlockedWeaponId.IsNone()
                    && PreviouslyDeliveredWeapons.Contains(Receipt.Report.NewlyUnlockedWeaponId))
                || (!Receipt.Report.NewlyUnlockedRegionId.IsNone()
                    && PreviouslyDeliveredRegions.Contains(Receipt.Report.NewlyUnlockedRegionId)))
            {
                return false;
            }
            if (!Receipt.Report.NewlyUnlockedRegionId.IsNone())
            {
                PreviouslyDeliveredRegions.Add(Receipt.Report.NewlyUnlockedRegionId);
            }
            LatestFullResultRunId = Receipt.RunId;
        }
        else if (Receipt.Report.Request.RunId.IsValid() || !Receipt.Report.Request.MissionId.IsNone()
            || !Receipt.Report.Request.MissionName.IsEmpty() || !Receipt.Report.Request.Objective.ObjectiveId.IsNone()
            || !Receipt.Report.Request.DeathCause.IsEmpty() || !Receipt.Report.Request.BagRows.IsEmpty()
            || !Receipt.Report.RowResults.IsEmpty() || !Receipt.Report.NewlyUnlockedWeaponId.IsNone()
            || !Receipt.Report.NewlyUnlockedRegionId.IsNone()
            || Receipt.Report.Request.Experience.bHasExperience)
        {
            return false;
        }
        if (!Receipt.ExtractedWeaponId.IsNone())
        {
            PreviouslyDeliveredWeapons.Add(Receipt.ExtractedWeaponId);
        }
    }
    return !State.Visits.Suspended.ContainsByPredicate([&](const auto& Entry)
        { return SettledRuns.Contains(Entry.Visit.RunId) || RescueByRun.Contains(Entry.Visit.RunId); })
        && (!Checkpoint || !SettledRuns.Contains(Checkpoint->RunId))
        && (!State.PendingExpeditionResultRunId.IsValid() || State.PendingExpeditionResultRunId == LatestFullResultRunId);
}
}

static TArray<uint8> SerializeExpeditionIntentV1(const FGirlSaviorExpeditionSettlementRequest& Request)
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    Writer.SetPortFlags(PPF_Duplicate);
    FArchive& Ar = Writer;
    const auto Scalar = [&Ar](auto Value) { Ar << Value; };
    const auto Name = [&Ar](FName Value)
    {
        // FName comparison ignores display casing; keep its numeric suffix distinct from the plain name.
        FString Folded = Value.GetPlainNameString().ToLower();
        int32 Number = Value.GetNumber();
        Ar << Folded << Number;
    };
    const auto TextHistory = [&Ar](FText Value)
    {
        // Persistent SaveGame archives omit empty histories and retain localized source, namespace and key.
        if (Value.IsEmpty())
        {
            Value = FText::GetEmpty();
        }
        Ar << Value;
    };

    Scalar(uint8{1});
    Scalar(Request.RunId);
    Name(Request.MissionId);
    TextHistory(Request.MissionName);
    Scalar(static_cast<uint8>(Request.RunType));
    Scalar(static_cast<uint8>(Request.Ending));
    Name(Request.Objective.ObjectiveId);
    Scalar(static_cast<uint8>(Request.Objective.Kind));
    Scalar(static_cast<uint8>(Request.Objective.bCompleted));
    Scalar(Request.Objective.CurrentCount);
    Scalar(Request.Objective.TargetCount);
    TextHistory(Request.DeathCause);
    Scalar(Request.BagRows.Num());
    for (const auto& Row : Request.BagRows)
    {
        Name(Row.MaterialId);
        Scalar(Row.OriginalCount);
        Scalar(Row.Find.FindInstanceId);
        Scalar(static_cast<uint8>(Row.Find.FindKind));
        Name(Row.Find.DefinitionId);
        Name(Row.Find.SourceId);
        TextHistory(Row.DisplayName);
    }
    return Bytes;
}

FBlake3Hash HashExpeditionIntentV1(const FGirlSaviorExpeditionSettlementRequest& Request)
{
    const TArray<uint8> Bytes = SerializeExpeditionIntentV1(Request);
    return FBlake3::HashBuffer(Bytes.GetData(), Bytes.Num());
}

static TArray<uint8> SerializeExpeditionIntent(const FGirlSaviorExpeditionSettlementRequest& Request)
{
    TArray<uint8> Bytes = SerializeExpeditionIntentV1(Request);
    if (!Request.Experience.bHasExperience)
    {
        return Bytes;
    }

    // History pages keep the same digest format. Only requests with an XP receipt use the new intent encoding.
    Bytes[0] = 2;
    FMemoryWriter Writer(Bytes, true);
    Writer.Seek(Bytes.Num());
    const auto Scalar = [&Writer](auto Value) { Writer << Value; };
    const auto& Experience = Request.Experience;
    Scalar(Experience.StartingExperience);
    Scalar(Experience.EarnedExperience.EnemyExperience);
    Scalar(Experience.EarnedExperience.ObjectiveExperience);
    Scalar(Experience.Rules.ExperiencePerLevel);
    Scalar(Experience.Rules.MaximumLevel);
    Scalar(Experience.Rules.ExperiencePerEnemy);
    Scalar(Experience.Rules.ExperiencePerObjective);
    Scalar(Experience.Rules.RankUnlockLevels.Num());
    for (const int32 UnlockLevel : Experience.Rules.RankUnlockLevels)
    {
        Scalar(UnlockLevel);
    }
    return Bytes;
}

FBlake3Hash HashExpeditionIntent(const FGirlSaviorExpeditionSettlementRequest& Request)
{
    const TArray<uint8> Bytes = SerializeExpeditionIntent(Request);
    return FBlake3::HashBuffer(Bytes.GetData(), Bytes.Num());
}

bool HaveSameExpeditionIntent(const FGirlSaviorExpeditionSettlementRequest& Left,
    const FGirlSaviorExpeditionSettlementRequest& Right)
{
    return SerializeExpeditionIntent(Left) == SerializeExpeditionIntent(Right);
}

#if WITH_DEV_AUTOMATION_TESTS
FCampaignHistoryWork GetCampaignHistoryWorkForTests()
{
    return HistoryWork;
}
#endif

void CompactExpeditionHistory(FGirlSaviorCampaignState& State)
{
    if (State.ExpeditionReceipts.Num() <= RecentOrdinaryReports)
    {
        return;
    }
    TSet<FGuid> PinnedRuns;
    for (const auto& Rescue : State.RescueObjectiveReceipts)
    {
        PinnedRuns.Add(Rescue.RunId);
    }
    TSet<FName> DeliveredWeapons;
    for (const auto& Receipt : State.ExpeditionReceipts)
    {
        if (!Receipt.ExtractedWeaponId.IsNone() && !DeliveredWeapons.Contains(Receipt.ExtractedWeaponId))
        {
            DeliveredWeapons.Add(Receipt.ExtractedWeaponId);
            PinnedRuns.Add(Receipt.RunId);
        }
    }
    int32 FullCount = 0;
    int32 CreditCount = 0;
    TSet<FGuid> Keep = PinnedRuns;
    for (int32 Index = State.ExpeditionReceipts.Num() - 1; Index >= 0; --Index)
    {
        const auto& Receipt = State.ExpeditionReceipts[Index];
        if (!PinnedRuns.Contains(Receipt.RunId))
        {
            int32& Count = Receipt.bHasFullReport ? FullCount : CreditCount;
            if (++Count <= RecentOrdinaryReports || Receipt.RunId == State.PendingExpeditionResultRunId)
            {
                Keep.Add(Receipt.RunId);
            }
        }
    }
    int32 WriteIndex = 0;
    for (int32 Index = 0; Index < State.ExpeditionReceipts.Num(); ++Index)
    {
        auto& Receipt = State.ExpeditionReceipts[Index];
        if (!Keep.Contains(Receipt.RunId))
        {
            auto& Tail = Receipt.bHasFullReport ? State.ArchivedExpeditionIntentsV1 : State.ArchivedCreditIntentsV1;
            auto& Archived = Tail.AddDefaulted_GetRef();
#if WITH_DEV_AUTOMATION_TESTS
            ++HistoryWork.ReceiptsArchived;
#endif
            Archived.RunId = Receipt.RunId;
            Archived.Digest = Receipt.bHasFullReport ? HashExpeditionIntent(Receipt.Report.Request) : HashLegacyCreditsV1(Receipt);
            continue;
        }
        if (Index != WriteIndex)
        {
            State.ExpeditionReceipts[WriteIndex] = MoveTemp(Receipt);
        }
        ++WriteIndex;
    }
    State.ExpeditionReceipts.SetNum(WriteIndex);
}

bool IsValidExpeditionSettlementRequest(const FGirlSaviorExpeditionSettlementRequest& Request)
{
    const auto& Objective = Request.Objective;
    if (!Request.RunId.IsValid() || Request.MissionId.IsNone() || Request.MissionName.IsEmpty()
        || Objective.ObjectiveId.IsNone()
        || (Request.Ending != EGirlSaviorExpeditionEnding::EarlyExit
            && Request.Ending != EGirlSaviorExpeditionEnding::FinalExit
            && Request.Ending != EGirlSaviorExpeditionEnding::Defeated)
        || (Request.Ending == EGirlSaviorExpeditionEnding::FinalExit && !Objective.bCompleted)
        || (Request.Ending != EGirlSaviorExpeditionEnding::Defeated && !Request.DeathCause.IsEmpty()))
    {
        return false;
    }

    switch (Request.RunType)
    {
    case EGirlSaviorExpeditionResultRunType::Weapon:
        if (Objective.Kind != EGirlSaviorExpeditionObjectiveKind::WeaponPickup)
        {
            return false;
        }
        break;
    case EGirlSaviorExpeditionResultRunType::ResourceReplay:
    case EGirlSaviorExpeditionResultRunType::CombatClear:
        if (Objective.Kind != EGirlSaviorExpeditionObjectiveKind::CombatClear)
        {
            return false;
        }
        break;
    case EGirlSaviorExpeditionResultRunType::HeroineRescue:
        if (Objective.Kind != EGirlSaviorExpeditionObjectiveKind::HeroineRescue)
        {
            return false;
        }
        break;
    case EGirlSaviorExpeditionResultRunType::Hunt:
        if (Objective.Kind != EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat || Objective.TargetCount != 1)
        {
            return false;
        }
        break;
    case EGirlSaviorExpeditionResultRunType::ResourceGathering:
        if (Objective.Kind != EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches || Objective.TargetCount != 2
            || !Request.Experience.bHasExperience)
        {
            return false;
        }
        break;
    case EGirlSaviorExpeditionResultRunType::Reconnaissance:
        if (Objective.Kind != EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks || Objective.TargetCount != 2
            || !Request.Experience.bHasExperience)
        {
            return false;
        }
        break;
    default:
        return false;
    }

    if ((Objective.CurrentCount != INDEX_NONE || Objective.TargetCount != INDEX_NONE)
        && (Objective.CurrentCount < 0 || Objective.TargetCount <= 0 || Objective.CurrentCount > Objective.TargetCount
            || Objective.bCompleted != (Objective.CurrentCount == Objective.TargetCount)))
    {
        return false;
    }

    int64 FinalExperience = 0;
    if (Request.Experience.bHasExperience
        && !Request.Experience.TryGetFinalExperience(Objective.bCompleted, FinalExperience))
    {
        return false;
    }

    TSet<FName> MaterialIds;
    bool bHasFind = false;
    bool bHasRequestFind = false;
    for (const auto& Row : Request.BagRows)
    {
        if (!Row.MaterialId.IsNone())
        {
            if (Row.OriginalCount <= 0 || Row.Find.FindInstanceId.IsValid() || !Row.Find.DefinitionId.IsNone()
                || !Row.Find.SourceId.IsNone() || Row.Find.FindKind != EGirlSaviorRunFindKind::Weapon
                || MaterialIds.Contains(Row.MaterialId))
            {
                return false;
            }
            MaterialIds.Add(Row.MaterialId);
            continue;
        }
        const bool bWeaponFind = Request.RunType == EGirlSaviorExpeditionResultRunType::Weapon
            && Row.Find.FindKind == EGirlSaviorRunFindKind::Weapon;
        const bool bMapFind = Request.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
            && Row.Find.FindKind == EGirlSaviorRunFindKind::RegionMap
            && GirlSavior::ExpeditionUpgrades::IsStableUpgradeId(Row.Find.DefinitionId)
            && Row.Find.DefinitionId != UGirlSaviorExpeditionCatalog::GetStartingRegionId();
        const bool bRequestFind = (Request.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
            || Request.RunType == EGirlSaviorExpeditionResultRunType::Weapon)
            && Row.Find == GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Request.RunId);
        if ((bRequestFind ? bHasRequestFind : bHasFind) || Row.OriginalCount != 0 || !Row.Find.FindInstanceId.IsValid()
            || Row.Find.DefinitionId.IsNone() || Row.Find.SourceId.IsNone() || (!bWeaponFind && !bMapFind && !bRequestFind))
        {
            return false;
        }
        if (bRequestFind) bHasRequestFind = true;
        else bHasFind = true;
    }
    // Legacy surveys carry a map. New ones can complete without a reward find.
    if (Request.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance)
        return Objective.bCompleted || !bHasFind;
    return Request.RunType != EGirlSaviorExpeditionResultRunType::Weapon || Objective.bCompleted == bHasFind;
}

bool EncodeCampaignBank(FBank& Bank)
{
    if (!Bank.CampaignId.IsValid() || Bank.Generation <= 0
        || !HasValidCampaignValues(Bank.State, Bank.CampaignId, UGirlSaviorCampaignSaveGame::CurrentSchemaVersion)
        || int64(Bank.State.ArchivedCreditIntentsV1.Num()) + Bank.State.ArchivedExpeditionIntentsV1.Num() >= IntentsPerPage)
    {
        return false;
    }
    Bank.VisitPages.Reset();
    for (auto& Record : Bank.State.Visits.Suspended)
    {
        Record.PayloadHash.Reset();
        Record.PayloadSize = 0;
        auto Page = MakeShared<FHistoryPage>();
        FMemoryWriter Writer(Page->Bytes, true);
        FGuid Owner = Bank.CampaignId;
        Writer << Owner;
        if (!Record.Checkpoint.Serialize(Writer) || Writer.IsError() || Page->Bytes.Num() > MaxCampaignPayloadBytes) { return false; }
        // A 64-door inline roster leaves 12 MiB for the active visit and campaign metadata.
        if (Page->Bytes.Num() > 64 * 1024)
        {
            Page->Hash = LexToString(FBlake3::HashBuffer(Page->Bytes.GetData(), Page->Bytes.Num()));
            Record.PayloadHash = Page->Hash;
            Record.PayloadSize = Page->Bytes.Num();
            Bank.VisitPages.Add(Page);
        }
    }
    auto* Save = NewObject<UGirlSaviorCampaignSaveGame>();
    Save->Campaign = Bank.State;
    if (!PrepareVisitArchive(Bank.CampaignId, Save->Campaign.Visits, Bank.VisitPages)) { return false; }
    Save->ReplacedCampaignId = Bank.ReplacedCampaignId;
    TArray<uint8> Payload;
    if (!UGameplayStatics::SaveGameToMemory(Save, Payload) || Save->HasArchiveError()
        || Payload.IsEmpty() || Payload.Num() > MaxCampaignPayloadBytes)
    {
        return false;
    }

    TArray<uint8> Envelope;
    Envelope.Reserve(CampaignHeaderBytes + Payload.Num());
    AppendLittleEndian(Envelope, CampaignMagic);
    AppendLittleEndian(Envelope, static_cast<uint32>(UGirlSaviorCampaignSaveGame::CurrentSchemaVersion));
    AppendLittleEndian(Envelope, static_cast<uint64>(Bank.Generation));
    AppendLittleEndian(Envelope, Bank.CampaignId.A);
    AppendLittleEndian(Envelope, Bank.CampaignId.B);
    AppendLittleEndian(Envelope, Bank.CampaignId.C);
    AppendLittleEndian(Envelope, Bank.CampaignId.D);
    AppendLittleEndian(Envelope, static_cast<uint32>(Payload.Num()));
    const uint32 Crc = CalculateCampaignCrc(Envelope.GetData(), Payload.GetData(), Payload.Num());
    AppendLittleEndian(Envelope, Crc);
    Envelope.Append(Payload);
    Bank.Bytes = MoveTemp(Envelope);
    Bank.Status = EBankStatus::Valid;
    return true;
}

FBank DecodeCampaignBank(FGirlSaviorSlotRead Slot, IGirlSaviorCampaignSlotStorage* Storage, const FString& Prefix)
{
    FBank Bank = MakeBankFromSlot(MoveTemp(Slot));
    if (Bank.Bytes.Num() <= CampaignHeaderBytes)
    {
        return Bank;
    }

    const uint8* Header = Bank.Bytes.GetData();
    const uint8* Field = Header;
    const uint32 Magic = ReadLittleEndian<uint32>(Field);
    const uint32 SchemaVersion = ReadLittleEndian<uint32>(Field);
    const uint64 Generation = ReadLittleEndian<uint64>(Field);
    const uint32 GuidA = ReadLittleEndian<uint32>(Field);
    const uint32 GuidB = ReadLittleEndian<uint32>(Field);
    const uint32 GuidC = ReadLittleEndian<uint32>(Field);
    const uint32 GuidD = ReadLittleEndian<uint32>(Field);
    const uint32 PayloadBytes = ReadLittleEndian<uint32>(Field);
    const uint32 SavedCrc = ReadLittleEndian<uint32>(Field);
    const FGuid CampaignId(GuidA, GuidB, GuidC, GuidD);
    if (Magic != CampaignMagic || SchemaVersion == 0 || SchemaVersion > MAX_int32 || !CampaignId.IsValid()
        || Generation == 0 || Generation > MAX_int64 || PayloadBytes > MaxCampaignPayloadBytes
        || PayloadBytes != static_cast<uint32>(Bank.Bytes.Num() - CampaignHeaderBytes)
        || SavedCrc != CalculateCampaignCrc(Header, Field, PayloadBytes))
    {
        return Bank;
    }

    Bank.CampaignId = CampaignId;
    Bank.Generation = static_cast<int64>(Generation);
    Bank.SchemaVersion = static_cast<int32>(SchemaVersion);
    if (SchemaVersion > UGirlSaviorCampaignSaveGame::CurrentSchemaVersion)
    {
        Bank.Status = EBankStatus::FutureSchema;
        return Bank;
    }

#if WITH_DEV_AUTOMATION_TESTS
    ++HistoryWork.PayloadsDecoded;
#endif
    const TArray<uint8> Payload(Field, static_cast<int32>(PayloadBytes));
    auto* Save = Cast<UGirlSaviorCampaignSaveGame>(UGameplayStatics::LoadGameFromMemory(Payload));
    if (!Save || Save->HasArchiveError()
        || (Save->ReplacedCampaignId.IsValid() && (SchemaVersion < GameMenusSchemaVersion
            || Save->ReplacedCampaignId == CampaignId || Bank.Generation <= 1
            || Save->Campaign.ResumeDestination != EGirlSaviorResumeDestination::Camp)))
    {
        return Bank;
    }
    if (SchemaVersion < ResourceGatheringSchemaVersion
        && Save->Campaign.ExpeditionReceipts.ContainsByPredicate([](const auto& Receipt)
        {
            return Receipt.Report.Request.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
                || Receipt.Report.Request.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches;
        }))
    {
        return Bank;
    }
    if (SchemaVersion < ReconnaissanceSchemaVersion
        && (!Save->Campaign.UnlockedRegionIds.IsEmpty() || Save->Campaign.ExpeditionReceipts.ContainsByPredicate([](const auto& Receipt)
        {
            return Receipt.Report.Request.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
                || Receipt.Report.Request.Objective.Kind == EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks
                || !Receipt.Report.NewlyUnlockedRegionId.IsNone()
                || Receipt.Report.Request.BagRows.ContainsByPredicate([](const auto& Row)
                    { return Row.Find.FindKind == EGirlSaviorRunFindKind::RegionMap; });
        })))
    {
        return Bank;
    }
    if ((SchemaVersion < 6 && (!Save->Campaign.HistoryPageRoot.IsEmpty() || !Save->Campaign.ArchivedCreditIntentsV1.IsEmpty()))
        || (SchemaVersion >= 6 && int64(Save->Campaign.ArchivedCreditIntentsV1.Num()) + Save->Campaign.ArchivedExpeditionIntentsV1.Num() >= IntentsPerPage)
        || (SchemaVersion < 5 && !Save->Campaign.ArchivedExpeditionIntentsV1.IsEmpty()))
    {
        return Bank;
    }
    if (SchemaVersion < 4)
    {
        Save->Campaign.RescueObjectiveReceipts.Reset();
    }
    switch (SchemaVersion)
    {
    case 1:
        Save->Campaign.RescuedHeroineIds.Reset();
        Save->Campaign.PendingExpeditionResultRunId.Invalidate();
        for (auto& Receipt : Save->Campaign.ExpeditionReceipts)
        {
            Receipt.bHasFullReport = false;
            Receipt.Report = {};
        }
        break;
    case 2:
        Save->Campaign.RescuedHeroineIds.Reset();
        break;
    case 3:
    case 4:
    case 5:
    case 6:
    case HuntSchemaVersion:
    case ProgressionSchemaVersion:
    case ProgressionPurchaseSchemaVersion:
    case ExpeditionCheckpointSchemaVersion:
    case ResourceGatheringSchemaVersion:
    case CampConstructionSchemaVersion:
    case ReconnaissanceSchemaVersion:
    case StoryCheckpointSchemaVersion:
    case RelationshipsSchemaVersion:
    case PersonalRequestsSchemaVersion:
    case GameMenusSchemaVersion:
    case ExpeditionTeachingSchemaVersion:
    case GeneratedDepartureGeometrySchemaVersion:
    case RuntimeExpeditionCheckpointSchemaVersion:
    case CampaignVisitsSchemaVersion:
        break;
    default:
        return Bank;
    }
    if (!Save->Campaign.Visits.ReceiptPageHashes.IsEmpty())
    {
        bool bUnavailable = false;
        if (!Storage || !RestoreVisitArchive(CampaignId, Save->Campaign.Visits, *Storage, Prefix, bUnavailable))
        {
            if (bUnavailable) { Bank.Status = EBankStatus::Unavailable; }
            return Bank;
        }
    }
    for (auto& Record : Save->Campaign.Visits.Suspended)
    {
        if (!Record.PayloadSize) { continue; }
        FBlake3Hash Hash;
        if (!Storage || !TryLexFromString(Hash, FStringView(Record.PayloadHash))
            || LexToString(Hash) != Record.PayloadHash) { return Bank; }
        bool bMounted = false, bUnavailable = false;
        for (const TCHAR* Suffix : {TEXT("_A"), TEXT("_B")})
        {
            const auto Page = Storage->Read(Prefix + TEXT("_H_") + Record.PayloadHash + Suffix);
            bUnavailable |= Page.Status == EGirlSaviorSlotReadStatus::Unavailable;
            if (Page.Status != EGirlSaviorSlotReadStatus::Present || Page.Bytes.Num() != Record.PayloadSize
                || FBlake3::HashBuffer(Page.Bytes.GetData(), Page.Bytes.Num()) != Hash) { continue; }
            FMemoryReader Reader(Page.Bytes, true);
            FGuid Owner;
            Reader << Owner;
            if (Owner != CampaignId || !Record.Checkpoint.Serialize(Reader) || Reader.IsError() || !Reader.AtEnd()) { return Bank; }
            bMounted = true;
            break;
        }
        if (!bMounted)
        {
            if (bUnavailable) { Bank.Status = EBankStatus::Unavailable; }
            return Bank;
        }
    }
    if ((!Save->Campaign.Visits.Receipts.IsEmpty() && Save->Campaign.Visits.Receipts.Last().Generation > Bank.Generation)) { return Bank; }
    if (HasValidCampaignValues(Save->Campaign, CampaignId, SchemaVersion))
    {
        Bank.ReplacedCampaignId = Save->ReplacedCampaignId;
        if (!Save->Campaign.GetActiveExpeditionCheckpoint())
        {
            Save->Campaign.ActiveExpeditionCheckpoint = {};
        }
        Bank.State = MoveTemp(Save->Campaign);
        Bank.Status = EBankStatus::Valid;
    }
    return Bank;
}

FBank DecodeLegacyBank(FGirlSaviorSlotRead Slot)
{
    FBank Bank = MakeBankFromSlot(MoveTemp(Slot));
    if (!HasSupportedLegacyHeader(Bank.Bytes))
    {
        return Bank;
    }

    const auto* Save = Cast<UGirlSaviorWeaponSaveGame>(UGameplayStatics::LoadGameFromMemory(Bank.Bytes));
    if (!Save || Save->Generation <= 0 || Save->SchemaVersion <= 0)
    {
        return Bank;
    }
    if (Save->SchemaVersion != UGirlSaviorWeaponSaveGame::CurrentSchemaVersion)
    {
        Bank.Status = EBankStatus::FutureSchema;
        return Bank;
    }
    Bank.Generation = Save->Generation;
    Bank.State.UnlockedWeaponIds = Save->UnlockedWeaponIds;
    Bank.State.ConfirmedLoadout = Save->ConfirmedLoadout;
    Bank.Status = EBankStatus::Valid;
    return Bank;
}
}
