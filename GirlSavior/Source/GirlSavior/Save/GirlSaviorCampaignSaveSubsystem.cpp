#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Expeditions/GirlSaviorFixedTestExpedition.h"

#include "Algo/Unique.h"
#include "Algo/AllOf.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Containers/StaticArray.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorVisitRoute.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"
#include "Expeditions/GirlSaviorExpeditionAccess.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Misc/SecureHash.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Story/GirlSaviorDialogueRunner.h"
#include "Story/GirlSaviorRelationshipProgression.h"
#include "Story/GirlSaviorVisualNovelCatalog.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampaignSave"
DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCampaignSave, Log, All);

struct FGirlSaviorStoryWriteIntent
{
    enum class EAction : uint8
    {
        SaveCheckpoint,
        DiscardCheckpoint,
        CompleteScene,
        DeferScene
    };

    EAction Action;
    FGirlSaviorStoryCheckpoint Position;
    FGirlSaviorStoryCheckpoint ExpectedCheckpoint;
    TArray<FName> ReadLineIds;
    EGirlSaviorResumeDestination Destination = EGirlSaviorResumeDestination::Camp;

    bool operator==(const FGirlSaviorStoryWriteIntent&) const = default;
};

namespace
{
using GirlSavior::CampaignStorage::EBankStatus;
using GirlSavior::CampaignStorage::FBank;
using GirlSavior::CampaignStorage::FBankRecord;
using FLoadStatus = EGirlSaviorCampaignLoadStatus;
using FCommitResult = EGirlSaviorCampaignCommitResult;

constexpr int32 BankCount = 2;

struct FBankSelection
{
    FLoadStatus Status;
    int32 SlotIndex = INDEX_NONE;
};

struct FRecoveryCandidate
{
    FGirlSaviorCampaignRecoveryOffer Offer;
    TArray<uint8> VerifiedBytes;
};

enum class ECampaignWriteKind : uint8
{
    NewCampaign,
    WeaponLoadout,
    Preparation,
    ExpeditionSettlement,
    ExpeditionResult,
    AcknowledgeExpeditionResult,
    HeroineRosterGrant,
    RescueObjective,
    ProgressionPurchase,
    CampConstructionPurchase,
    ExpeditionCheckpoint,
    Visit,
    TransferAcknowledgement,
    Story
};

#if UE_BUILD_DEVELOPMENT
bool ShouldMeasureCampaignIo()
{
    static const bool bEnabled = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorMeasureCheckpoint"));
    return bEnabled;
}

double CampaignElapsedMs(double StartSeconds)
{
    return (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
}
#endif

struct FPendingCampaignWrite
{
    FBank Candidate;
    FBankRecord PreviousTarget;
    int32 TargetIndex;
    ECampaignWriteKind Kind;
    FGuid AcknowledgedRunId;
    bool bWriteAttempted = false;
    bool bOutcomeUncertain = false;
    TOptional<FGirlSaviorStoryWriteIntent> StoryIntent;
    FName PreparationMissionId;
};

bool EqualExpeditionSettlements(const FGirlSaviorExpeditionReceipt& Left, const FGirlSaviorExpeditionReceipt& Right)
{
    return !Left.bHasFullReport && !Right.bHasFullReport
        && Left.RunId == Right.RunId && Left.MissionId == Right.MissionId && Left.Outcome == Right.Outcome
        && Left.ExtractedWeaponId == Right.ExtractedWeaponId
        && Left.ResourceCredits.OrderIndependentCompareEqual(Right.ResourceCredits);
}

const FGirlSaviorExpeditionReceipt* FindExpeditionReceipt(const FGirlSaviorCampaignState& State, FGuid RunId)
{
    return State.ExpeditionReceipts.FindByPredicate([RunId](const auto& Receipt) { return Receipt.RunId == RunId; });
}

const FGirlSaviorRescueObjectiveReceipt* FindRescueObjective(const FGirlSaviorCampaignState& State, FGuid RunId)
{
    return State.RescueObjectiveReceipts.FindByPredicate([RunId](const auto& Receipt) { return Receipt.RunId == RunId; });
}

bool MatchesActiveExpedition(const FGirlSaviorExpeditionCheckpoint& Checkpoint, FGuid RunId,
    FName MissionId, EGirlSaviorExpeditionResultRunType RunType,
    const FGirlSaviorExpeditionObjectiveSnapshot& Objective, const FGirlSaviorExpeditionExperienceReceipt& Experience)
{
    return Checkpoint.RunId == RunId && Checkpoint.MissionId == MissionId && Checkpoint.RunType == RunType
        && Checkpoint.Objective.Kind == Objective.Kind && Checkpoint.Objective.ObjectiveId == Objective.ObjectiveId
        && (!Checkpoint.Objective.bCompleted || Objective.bCompleted)
        && (RunType != EGirlSaviorExpeditionResultRunType::ResourceGathering
            || (Objective.TargetCount == Checkpoint.Objective.TargetCount && Objective.CurrentCount >= Checkpoint.Objective.CurrentCount))
        && Experience.bHasExperience && Experience.StartingExperience == Checkpoint.Experience.StartingExperience
        && Experience.Rules == Checkpoint.Experience.Rules
        && Experience.EarnedExperience.EnemyExperience >= Checkpoint.Experience.EarnedExperience.EnemyExperience
        && Experience.EarnedExperience.ObjectiveExperience >= Checkpoint.Experience.EarnedExperience.ObjectiveExperience;
}

bool ContainsCheckpointBag(const FGirlSaviorRunBagState& Bag, const FGirlSaviorRunBagState& CheckpointBag)
{
    for (const auto& Entry : CheckpointBag.MaterialCounts)
    {
        if (Bag.MaterialCounts.FindRef(Entry.Key) < Entry.Value)
        {
            return false;
        }
    }
    for (const auto& SavedFind : CheckpointBag.IndividualFinds)
    {
        if (!Bag.IndividualFinds.ContainsByPredicate([&SavedFind](const auto& Find)
            {
                return Find.FindInstanceId == SavedFind.FindInstanceId && Find.DefinitionId == SavedFind.DefinitionId
                    && Find.SourceId == SavedFind.SourceId && Find.FindKind == SavedFind.FindKind;
            }))
        {
            return false;
        }
    }
    return true;
}

bool PreservesReconnaissanceProgress(const FGirlSaviorExpeditionCheckpoint& Previous,
    const FGirlSaviorExpeditionCheckpoint& Next)
{
    using FTrigger = EGirlSaviorExpeditionCheckpointTrigger;
    if (Previous.Reconnaissance != Next.Reconnaissance
        || Previous.ReconnaissanceFinalGateId != Next.ReconnaissanceFinalGateId)
    {
        return false;
    }
    const int32 Count = Next.Objective.CurrentCount;
    return Next.Trigger == FTrigger::FirstRoomEntry || Next.Trigger == FTrigger::SideChallengeUpdated
        ? Count == Previous.Objective.CurrentCount
        : Count == Previous.Objective.CurrentCount + 1
            && (Next.Trigger == FTrigger::ReconnaissanceLandmarkActivated || Next.Trigger == FTrigger::ObjectiveCompleted);
}

bool PreservesCheckpointLoot(const FGirlSaviorRunLootSnapshot& Previous, const FGirlSaviorRunLootSnapshot& Next,
    const FGirlSaviorRescueObjectiveReceipt* NewRescueReceipt,
    TConstArrayView<FGirlSaviorMaterialAward> NewResourceGatheringAwards)
{
    if (!ContainsCheckpointBag(Next.Bag, Previous.Bag) || Next.Caches.Num() != Previous.Caches.Num())
    {
        return false;
    }

    TMap<FName, int64> AddedRewards;
    const auto AddRewards = [&AddedRewards](TConstArrayView<FGirlSaviorMaterialAward> Awards)
    {
        for (const auto& Award : Awards)
        {
            AddedRewards.FindOrAdd(Award.MaterialId) += Award.Count;
        }
    };
    for (const auto& Entry : Previous.Caches)
    {
        const auto* Cache = Next.Caches.Find(Entry.Key);
        if (!Cache || Cache->ResolvedAwards != Entry.Value.ResolvedAwards || (Entry.Value.bOpened && !Cache->bOpened))
        {
            return false;
        }
        if (Cache->bOpened && !Entry.Value.bOpened)
        {
            AddRewards(Cache->ResolvedAwards);
        }
    }
    if (NewRescueReceipt)
    {
        AddRewards(NewRescueReceipt->Awards);
    }
    AddRewards(NewResourceGatheringAwards);
    for (const auto& Entry : AddedRewards)
    {
        if (Next.Bag.MaterialCounts.FindRef(Entry.Key) < int64(Previous.Bag.MaterialCounts.FindRef(Entry.Key)) + Entry.Value)
        {
            return false;
        }
    }
    return true;
}

bool PreservesRuntimeCampfireProgress(const FGirlSaviorExpeditionCheckpoint& Previous,
    const FGirlSaviorExpeditionCheckpoint& Next)
{
    if (!Previous.Route.IsRuntimeGenerated())
    {
        return true;
    }
    for (const auto& Old : Previous.Campfires)
    {
        const auto* New = Next.Campfires.FindByPredicate([&Old](const auto& Entry)
            { return Entry.SourceId == Old.SourceId && Entry.RoomId == Old.RoomId; });
        if (!New || New->Phase < Old.Phase
            || (Old.Phase == EGirlSaviorCampfirePhase::Burning && New->Phase == Old.Phase
                && New->BurnRemainingSeconds > Old.BurnRemainingSeconds))
        {
            return false;
        }
    }
    return true;
}

bool PreservesResourceGatheringProgress(const FGirlSaviorExpeditionCheckpoint& Previous,
    const FGirlSaviorExpeditionCheckpoint& Next)
{
    if (Previous.ResourceGatheringEarlyTargetCacheId != Next.ResourceGatheringEarlyTargetCacheId
        || Previous.ResourceGatheringSharedTargetCacheId != Next.ResourceGatheringSharedTargetCacheId
        || Previous.ResourceGatheringFinalCacheId != Next.ResourceGatheringFinalCacheId
        || Previous.ResourceGatheringFinalGateId != Next.ResourceGatheringFinalGateId
        || (Previous.Objective.bCompleted && Previous.ResourceGatheringObjectiveAwards != Next.ResourceGatheringObjectiveAwards))
    {
        return false;
    }

    int64 AdditionalCreditedKills = 0;
    for (const auto& Entry : Previous.Loot.CombatByRoom)
    {
        const auto* NextRoom = Next.Loot.CombatByRoom.Find(Entry.Key);
        if (!NextRoom || NextRoom->OrdinaryUnitsAwarded < Entry.Value.OrdinaryUnitsAwarded)
        {
            return false;
        }
        for (const auto& Role : Entry.Value.KillsByRole)
        {
            if (NextRoom->KillsByRole.FindRef(Role.Key) < Role.Value)
            {
                return false;
            }
        }
        AdditionalCreditedKills -= Entry.Value.CreditedOrdinaryKills;
    }
    for (const auto& Entry : Next.Loot.CombatByRoom)
    {
        AdditionalCreditedKills += Entry.Value.CreditedOrdinaryKills;
    }
    const int64 AdditionalEnemyExperience = Next.Experience.EarnedExperience.EnemyExperience
        - Previous.Experience.EarnedExperience.EnemyExperience;
    const int64 RemainingExperienceBeforeNewObjective = MAX_int64 - Next.Experience.StartingExperience
        - Next.Experience.EarnedExperience.EnemyExperience - Previous.Experience.EarnedExperience.ObjectiveExperience;
    const int32 ExperiencePerEnemy = Next.Experience.Rules.ExperiencePerEnemy;
    return AdditionalCreditedKills <= AdditionalEnemyExperience / ExperiencePerEnemy
        || RemainingExperienceBeforeNewObjective < ExperiencePerEnemy;
}

bool SettlementContainsCheckpointBag(const FGirlSaviorExpeditionSettlementRequest& Request,
    const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    FGirlSaviorRunBagState OriginalBag;
    for (const auto& Row : Request.BagRows)
    {
        if (Row.MaterialId.IsNone())
        {
            OriginalBag.IndividualFinds.Add(Row.Find);
        }
        else
        {
            OriginalBag.MaterialCounts.Add(Row.MaterialId, Row.OriginalCount);
        }
    }
    FGirlSaviorRunBagState RequiredBag = Checkpoint.Loot.Bag;
    if (Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
        && Checkpoint.Objective.CurrentCount == 0 && Request.Objective.CurrentCount == 1)
    {
        const auto& EarlyCache = Checkpoint.Loot.Caches.FindChecked(Checkpoint.ResourceGatheringEarlyTargetCacheId);
        for (const auto& Award : EarlyCache.ResolvedAwards)
        {
            int32& RequiredCount = RequiredBag.MaterialCounts.FindOrAdd(Award.MaterialId);
            if (Award.Count > MAX_int32 - RequiredCount)
            {
                return false;
            }
            RequiredCount += Award.Count;
        }
    }
    return ContainsCheckpointBag(OriginalBag, RequiredBag);
}

const FGirlSaviorExpeditionReceipt* FindLatestFullReceipt(const FGirlSaviorCampaignState& State)
{
    for (int32 Index = State.ExpeditionReceipts.Num() - 1; Index >= 0; --Index)
    {
        if (State.ExpeditionReceipts[Index].bHasFullReport)
        {
            return &State.ExpeditionReceipts[Index];
        }
    }
    return nullptr;
}

bool MatchesBank(const FGirlSaviorSlotRead& Slot, const FBankRecord& Bank)
{
    if (Bank.Status == EBankStatus::Missing)
    {
        return Slot.Status == EGirlSaviorSlotReadStatus::Missing;
    }
    return Slot.Status == EGirlSaviorSlotReadStatus::Present && Bank.Bytes == Slot.Bytes;
}

FBankSelection SelectBank(const TStaticArray<FBank, BankCount>& Banks)
{
    const FBank& A = Banks[0];
    const FBank& B = Banks[1];
    if (A.Status == EBankStatus::FutureSchema || B.Status == EBankStatus::FutureSchema)
    {
        return {FLoadStatus::FutureSchema};
    }
    if (A.Status == EBankStatus::Unavailable || B.Status == EBankStatus::Unavailable)
    {
        return {FLoadStatus::Unavailable};
    }
    if (A.Status == EBankStatus::Valid && B.Status == EBankStatus::Valid)
    {
        const int32 LatestIndex = A.Generation >= B.Generation ? 0 : 1;
        const FBank& Latest = Banks[LatestIndex];
        const FBank& Earlier = Banks[1 - LatestIndex];
        if (((Latest.CampaignId != Earlier.CampaignId
                && (Latest.ReplacedCampaignId != Earlier.CampaignId || Latest.Generation - Earlier.Generation != 1))
            || (Latest.Generation == Earlier.Generation && Latest.Bytes != Earlier.Bytes)))
        {
            return {FLoadStatus::Conflict};
        }
        return {FLoadStatus::Ready, LatestIndex};
    }
    for (int32 Index = 0; Index < BankCount; ++Index)
    {
        if (Banks[Index].Status == EBankStatus::Valid)
        {
            return {Banks[1 - Index].Status == EBankStatus::Damaged
                ? FLoadStatus::RecoveryRequired : FLoadStatus::Ready, Index};
        }
    }
    if (A.Status == EBankStatus::Damaged || B.Status == EBankStatus::Damaged)
    {
        return {FLoadStatus::Damaged};
    }
    return {FLoadStatus::Ready};
}

FText DescribeLoadStatus(FLoadStatus Status)
{
    switch (Status)
    {
    case FLoadStatus::RecoveryRequired:
        return LOCTEXT("RecoveryRequired", "Одна запись повреждена. Можно восстановить предыдущую исправную запись.");
    case FLoadStatus::Damaged:
        return LOCTEXT("Damaged", "Не удалось прочитать сохранение кампании. Исходные файлы оставлены для восстановления.");
    case FLoadStatus::Conflict:
        return LOCTEXT("ConflictingBanks", "Две записи кампании противоречат друг другу. Исходные файлы оставлены для восстановления.");
    case FLoadStatus::FutureSchema:
        return LOCTEXT("FutureSchema", "Сохранение создано в более новой версии игры.");
    case FLoadStatus::Unavailable:
        return LOCTEXT("Unavailable", "Нет доступа к сохранению кампании. Проверьте доступ к файлам и повторите попытку.");
    default:
        return FText::GetEmpty();
    }
}

bool HasValidWeaponRow(const UDataTable& Table, FName WeaponId)
{
    if (Table.GetRowStruct() != FGirlSaviorWeaponRow::StaticStruct())
    {
        return false;
    }
    const auto* Row = Table.FindRow<FGirlSaviorWeaponRow>(WeaponId, TEXT("CampaignSave"), false);
    FText RowError;
    return Row && Row->Validate(RowError);
}

bool ValidateExpeditionRewards(const UDataTable& WeaponTable, const FGirlSaviorExpeditionReceipt& Settlement,
    const TSet<FName>& KnownResourceIds, FText& OutError)
{
    if (!Settlement.ExtractedWeaponId.IsNone()
        && (Settlement.Outcome != EGirlSaviorExpeditionOutcome::Extracted
            || !HasValidWeaponRow(WeaponTable, Settlement.ExtractedWeaponId)))
    {
        OutError = LOCTEXT("InvalidExtractedWeapon", "Награда вылазки недоступна в каталоге оружия.");
        return false;
    }
    for (const auto& Credit : Settlement.ResourceCredits)
    {
        if (Credit.Key.IsNone() || Credit.Key == GirlSavior::Story::LioraCopperRingId
            || !KnownResourceIds.Contains(Credit.Key) || Credit.Value <= 0)
        {
            OutError = LOCTEXT("InvalidExpeditionCredit", "В итогах вылазки указан неизвестный ресурс или неверное количество.");
            return false;
        }
    }
    return true;
}

bool ValidateCampaignContent(const UDataTable& Table, const FGirlSaviorCampaignState& State, FText& OutError)
{
    if (!HasValidWeaponRow(Table, GirlSavior::Weapons::GetStarterWeaponId()))
    {
        OutError = LOCTEXT("MissingStarterWeapon", "В каталоге оружия нет пригодной записи для стартового пистолета.");
        return false;
    }
    TArray<FGirlSaviorResolvedWeaponSlot> ResolvedSlots;
    if (!ResolveWeaponLoadout(Table, State.ConfirmedLoadout, ResolvedSlots, OutError))
    {
        return false;
    }
    const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
    if (!Checkpoint)
    {
        return true;
    }

    const auto HasPackage = [](const FSoftObjectPath& Path)
    {
        return Path.IsNull() || FPackageName::DoesPackageExist(Path.GetLongPackageName());
    };
    const auto MissingWeapon = [&Table](const auto& Weapon)
    {
        return !Weapon.WeaponId.IsNone() && !HasValidWeaponRow(Table, Weapon.WeaponId);
    };
    if (!HasPackage(Checkpoint->DestinationMap) || !HasPackage(Checkpoint->Launch.MissionDefinition)
        || !HasPackage(Checkpoint->Launch.WeaponTable) || !HasPackage(GirlSavior::ExpeditionAssembly::GetMissionGenerationPath(Checkpoint->Route.Assembly.Catalog))
        || Checkpoint->Hero.WeaponSlots.ContainsByPredicate(MissingWeapon)
        || (!Checkpoint->Launch.RewardWeaponId.IsNone() && !HasValidWeaponRow(Table, Checkpoint->Launch.RewardWeaponId)))
    {
        OutError = LOCTEXT("CheckpointContentUnavailable", "Карта или снаряжение сохранённой вылазки недоступны.");
        return false;
    }
    return true;
}

FText DescribeCommitFailure(FCommitResult Result)
{
    if (Result == FCommitResult::FailedUnchanged)
    {
        return LOCTEXT("WriteFailed", "Не удалось записать кампанию. Предыдущая запись сохранена. Попробуйте ещё раз.");
    }
    return LOCTEXT("WriteUncertain", "Не удалось проверить результат записи кампании. Проверьте доступ к файлам и повторите попытку.");
}
}

struct FGirlSaviorCampaignStorageState
{
    TUniquePtr<IGirlSaviorCampaignSlotStorage> Storage;
    FString CampaignPrefix = TEXT("E1_Campaign");
    FString LegacyPrefix = TEXT("WeaponProfile");
    bool bPlaytestProfile = false;
    bool bIsolatedNamespace = false;
    bool bFixedTestExpedition = false;
    FGuid SupportCommandCampaignId;
    bool bDeleteLegacyTestSlots = false;
    int32 ActiveSlotIndex = INDEX_NONE;
    TOptional<FBank> Committed;
    FBankRecord LastVerifiedCompanion;
    TOptional<FGirlSaviorCampaignState> PreparedLegacyCommitState;
    GirlSavior::CampaignStorage::FPreparedPages PreparedLegacyPages;
    TMap<FGuid, GirlSavior::CampaignStorage::FHistoryValue> PreparedLegacyIndex;

    bool AllowsExpeditionMission(FName MissionId) const
    {
        return GirlSavior::FixedTestExpedition::IsMission(MissionId) == bFixedTestExpedition;
    }

    TOptional<GirlSavior::CampaignStorage::FHistoryValue> FindArchivedIntent(FGuid RunId) const
    {
        using namespace GirlSavior::CampaignStorage;
        if (const auto* Value = Committed->HistoryIndex.Find(RunId)) { return *Value; }
        const auto Matches = [RunId](const auto& Entry) { return Entry.RunId == RunId; };
        if (const auto* Full = Committed->State.ArchivedExpeditionIntentsV1.FindByPredicate(Matches))
        {
            return FHistoryValue{EHistoryKind::FullResult, Full->Digest};
        }
        if (const auto* Credit = Committed->State.ArchivedCreditIntentsV1.FindByPredicate(Matches))
        {
            return FHistoryValue{EHistoryKind::LegacyCredits, Credit->Digest};
        }
        return {};
    }
    TOptional<FRecoveryCandidate> Recovery;
    TOptional<FPendingCampaignWrite> Pending;
    bool bReplacementNeedsMirror = false;
    bool bReplacementMirrorAttempted = false;
#if WITH_DEV_AUTOMATION_TESTS || UE_BUILD_DEVELOPMENT
    bool bFailBankWriteForTest = false;
    bool bLoseVisitReadback = false;
#endif
#if !UE_BUILD_SHIPPING
    bool bResetOnSessionEnd = false;
#endif

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT || WITH_DEV_AUTOMATION_TESTS
    void UseTestNamespace(const FGuid& Namespace)
    {
        bIsolatedNamespace = true;
        const FString Suffix = Namespace.ToString(EGuidFormats::Digits);
        CampaignPrefix = TEXT("CampaignTest_") + Suffix;
        LegacyPrefix = TEXT("WeaponProfileTest_") + Suffix;
    }
#endif

    bool EnsureStorage(UGameInstance* GameInstance, FText& OutError)
    {
        if (Storage)
        {
            return true;
        }
#if !UE_BUILD_SHIPPING
        bPlaytestProfile = FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponPlaytest"));
#endif
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
        FString TestNamespace;
        if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), TestNamespace))
        {
            FGuid Namespace;
            if (!FGuid::ParseExact(TestNamespace, EGuidFormats::Digits, Namespace) || !Namespace.IsValid())
            {
                OutError = LOCTEXT("InvalidTestNamespace", "Неверный идентификатор тестового сохранения.");
                return false;
            }
            UseTestNamespace(Namespace);
            CampaignPrefix = TEXT("E1_") + CampaignPrefix;
            Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, OutError);
            return Storage.IsValid();
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile")))
        {
            OutError = LOCTEXT("InvalidTestNamespace", "Неверный идентификатор тестового сохранения.");
            return false;
        }
#endif
        const FWorldContext* Context = GameInstance ? GameInstance->GetWorldContext() : nullptr;
        if (Context && Context->WorldType == EWorldType::PIE)
        {
            bDeleteLegacyTestSlots = false;
            CampaignPrefix = bPlaytestProfile ? TEXT("E1_CampaignPIEPlaytest") : TEXT("E1_CampaignPIE");
            if (Context->PIEInstance > 0)
            {
                CampaignPrefix += FString::Printf(TEXT("_%d"), Context->PIEInstance);
            }
            Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, OutError);
            return Storage.IsValid();
        }
        if (bPlaytestProfile)
        {
            CampaignPrefix = TEXT("E1_CampaignPlaytest");
        }
        Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, OutError);
        return Storage.IsValid();
    }

    FString GetSlotName(bool bLegacy, int32 Index) const
    {
        return (bLegacy ? LegacyPrefix : CampaignPrefix) + (Index == 0 ? TEXT("_A") : TEXT("_B"));
    }

#if !UE_BUILD_SHIPPING
    bool DeleteProgressForReset()
    {
        // Clear the legacy source first so a reset cannot import it on the next launch.
        if (bDeleteLegacyTestSlots)
        {
            for (int32 Index = 0; Index < BankCount; ++Index)
            {
                if (!Storage->DeleteForReset(GetSlotName(true, Index)))
                {
                    return false;
                }
            }
        }
        const int32 LastIndex = ActiveSlotIndex == 1 ? 1 : 0;
        return Storage->DeleteForReset(GetSlotName(false, 1 - LastIndex))
            && Storage->DeleteForReset(GetSlotName(false, LastIndex))
            && Storage->DeleteHistoryForReset(CampaignPrefix);
    }
#endif

    FBank ReadCampaignBank(FGirlSaviorSlotRead Slot) const
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(GS61_DecodeBank);
        FBank Bank = GirlSavior::CampaignStorage::DecodeCampaignBank(MoveTemp(Slot), Storage.Get(), CampaignPrefix);
        GirlSavior::CampaignStorage::MountCampaignHistory(Bank, *Storage, CampaignPrefix);
        return Bank;
    }

    TStaticArray<FBank, BankCount> ReadBanks() const
    {
        TStaticArray<FBank, BankCount> Banks;
        for (int32 Index = 0; Index < BankCount; ++Index)
        {
            Banks[Index] = ReadCampaignBank(Storage->Read(GetSlotName(false, Index)));
        }
        return Banks;
    }

    const FGirlSaviorCampaignState& GetCommitBase() const
    {
        return PreparedLegacyCommitState.Get(Committed->State);
    }

    FBankRecord ClassifyCompanion(FGirlSaviorSlotRead Slot) const
    {
        if ((LastVerifiedCompanion.Status == EBankStatus::Valid || LastVerifiedCompanion.Status == EBankStatus::Missing)
            && MatchesBank(Slot, LastVerifiedCompanion))
        {
            return {LastVerifiedCompanion.Status, LastVerifiedCompanion.CampaignId,
                LastVerifiedCompanion.Generation, MoveTemp(Slot.Bytes)};
        }
        // Only byte-identical input can reuse an earlier payload validation.
        return ReadCampaignBank(MoveTemp(Slot));
    }

    void Publish(FBank Bank, int32 BankIndex, FBankRecord Companion)
    {
        Committed.Emplace(MoveTemp(Bank));
        LastVerifiedCompanion = MoveTemp(Companion);
        PreparedLegacyCommitState.Reset();
        PreparedLegacyPages.Reset();
        PreparedLegacyIndex.Reset();
        ActiveSlotIndex = BankIndex;
        Recovery.Reset();
        Pending.Reset();
        bReplacementMirrorAttempted = false;
    }

    FCommitResult FinishCampaignReplacement(FText& OutError)
    {
        check(bReplacementNeedsMirror && Committed.IsSet() && ActiveSlotIndex != INDEX_NONE);
        const FString PrimarySlot = GetSlotName(false, ActiveSlotIndex);
        const FString MirrorSlot = GetSlotName(false, 1 - ActiveSlotIndex);
        if (MatchesBank(Storage->Read(PrimarySlot), *Committed))
        {
            const FGirlSaviorSlotRead Mirror = Storage->Read(MirrorSlot);
            if (MatchesBank(Mirror, LastVerifiedCompanion) || Mirror.Status == EGirlSaviorSlotReadStatus::Missing
                || (bReplacementMirrorAttempted && ReadCampaignBank(Mirror).Status == EBankStatus::Damaged))
            {
                bReplacementMirrorAttempted = true;
                Storage->Write(MirrorSlot, Committed->Bytes);
            }
            if (MatchesBank(Storage->Read(MirrorSlot), *Committed))
            {
                LastVerifiedCompanion = *Committed;
                bReplacementNeedsMirror = false;
                OutError = FText::GetEmpty();
                return FCommitResult::Applied;
            }
        }
        OutError = LOCTEXT("ResetMirrorPending", "Новая игра записана. Не удалось проверить её резервную копию. Повторите запись.");
        return FCommitResult::Uncertain;
    }

    bool HasVerifiedBaseDependencies(const FGirlSaviorSlotRead& Base) const
    {
        if (!Committed || Committed->State.Visits.Receipts.IsEmpty()) { return true; }
        const auto& State = Committed->State;
        if (State.HistoryPageRoot.IsEmpty() && State.Visits.Receipts.Num() <= 64
            && !State.Visits.Suspended.ContainsByPredicate([](const auto& Entry) { return Entry.PayloadSize != 0; }))
        {
            return true;
        }
        return ReadCampaignBank(Base).Status == EBankStatus::Valid;
    }

    FCommitResult ReconcilePendingWrite()
    {
        Pending->bOutcomeUncertain = true;
#if WITH_DEV_AUTOMATION_TESTS || UE_BUILD_DEVELOPMENT
        if (bLoseVisitReadback && (Pending->Kind == ECampaignWriteKind::Visit
            || Pending->Kind == ECampaignWriteKind::ExpeditionResult
            || Pending->Kind == ECampaignWriteKind::AcknowledgeExpeditionResult))
        {
            bLoseVisitReadback = false;
            return FCommitResult::Uncertain;
        }
#endif
        const int32 TargetIndex = Pending->TargetIndex;
        const FGirlSaviorSlotRead Base = Storage->Read(GetSlotName(false, 1 - TargetIndex));
        const bool bBaseIsUnchanged = Committed.IsSet() ? MatchesBank(Base, *Committed)
            : Base.Status == EGirlSaviorSlotReadStatus::Missing;
        if (!bBaseIsUnchanged || !HasVerifiedBaseDependencies(Base))
        {
            return FCommitResult::Uncertain;
        }

        FGirlSaviorSlotRead Target = Storage->Read(GetSlotName(false, TargetIndex));
        if (MatchesBank(Target, Pending->Candidate))
        {
            auto& Candidate = Pending->Candidate;
            const bool bNewCampaign = Pending->Kind == ECampaignWriteKind::NewCampaign;
            if (!GirlSavior::CampaignStorage::VerifyHistoryPages(Candidate.VisitPages, *Storage, CampaignPrefix, false)
                || !GirlSavior::CampaignStorage::VerifyHistoryPages(Candidate.NewPages, *Storage, CampaignPrefix, false))
            {
                return FCommitResult::Uncertain;
            }
            if (!bNewCampaign)
            {
                if (!PreparedLegacyPages.IsEmpty())
                {
                    Candidate.HistoryIndex = MoveTemp(PreparedLegacyIndex);
                }
                else if (Committed.IsSet())
                {
                    Candidate.HistoryIndex = MoveTemp(Committed->HistoryIndex);
                }
                GirlSavior::CampaignStorage::IndexHistoryPages(
                    MakeArrayView(Candidate.NewPages).RightChop(PreparedLegacyPages.Num()), Candidate.HistoryIndex);
            }
            const bool bNeedsMirror = Candidate.ReplacedCampaignId.IsValid();
            Candidate.NewPages.Reset();
            Candidate.VisitPages.Reset();
            FBankRecord PreviousBase;
            if (Committed.IsSet())
            {
                PreviousBase = MoveTemp(*Committed);
            }
            Publish(MoveTemp(Pending->Candidate), TargetIndex, MoveTemp(PreviousBase));
            bReplacementNeedsMirror = bNeedsMirror;
            return FCommitResult::Applied;
        }
        if ((Pending->PreviousTarget.Status == EBankStatus::Valid && MatchesBank(Target, Pending->PreviousTarget))
            || Target.Status == EGirlSaviorSlotReadStatus::Missing || ReadCampaignBank(MoveTemp(Target)).Status == EBankStatus::Damaged)
        {
            Pending->bOutcomeUncertain = false;
            return FCommitResult::FailedUnchanged;
        }
        return FCommitResult::Uncertain;
    }

    FCommitResult WritePendingCandidate(const UDataTable* RetryTable, FText& OutError,
        const TSet<FName>& RetryResourceIds = {})
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(GS61_CommitCandidate);
        if (Pending->bWriteAttempted)
        {
            const FCommitResult Reconciled = ReconcilePendingWrite();
            if (Reconciled != FCommitResult::FailedUnchanged)
            {
                OutError = Reconciled == FCommitResult::Applied ? FText::GetEmpty() : DescribeCommitFailure(Reconciled);
                return Reconciled;
            }
            check(RetryTable);
            if (!ValidateCampaignContent(*RetryTable, Pending->Candidate.State, OutError))
            {
                return FCommitResult::Rejected;
            }
            if (Pending->Kind == ECampaignWriteKind::ExpeditionSettlement
                && !ValidateExpeditionRewards(*RetryTable, Pending->Candidate.State.ExpeditionReceipts.Last(),
                    RetryResourceIds, OutError))
            {
                return FCommitResult::Rejected;
            }
        }
        Pending->bWriteAttempted = true;
#if UE_BUILD_DEVELOPMENT
        const double HistoryStartSeconds = ShouldMeasureCampaignIo() ? FPlatformTime::Seconds() : 0.0;
#endif
        if (!GirlSavior::CampaignStorage::VerifyHistoryPages(Pending->Candidate.VisitPages, *Storage, CampaignPrefix, true)
            || !GirlSavior::CampaignStorage::VerifyHistoryPages(Pending->Candidate.NewPages, *Storage, CampaignPrefix, true))
        {
            OutError = LOCTEXT("HistoryWriteFailed", "Не удалось проверить запись истории кампании. Повторите попытку.");
            return FCommitResult::FailedUnchanged;
        }
        // Even a failed backend write may have installed the full record. The bytes decide the outcome.
#if UE_BUILD_DEVELOPMENT
        const double WriteStartSeconds = HistoryStartSeconds > 0.0 ? FPlatformTime::Seconds() : 0.0;
        const int64 Generation = Pending->Candidate.Generation;
#endif
#if WITH_DEV_AUTOMATION_TESTS || UE_BUILD_DEVELOPMENT
        if (!bFailBankWriteForTest)
#endif
        {
            Storage->Write(GetSlotName(false, Pending->TargetIndex), Pending->Candidate.Bytes);
        }
#if UE_BUILD_DEVELOPMENT
        const double ReadbackStartSeconds = WriteStartSeconds > 0.0 ? FPlatformTime::Seconds() : 0.0;
#endif
        const FCommitResult Result = ReconcilePendingWrite();
#if UE_BUILD_DEVELOPMENT
        if (ReadbackStartSeconds > 0.0)
        {
            UE_LOG(LogGirlSaviorCampaignSave, Display, TEXT("CheckpointTiming generation=%lld historyMs=%.3f writeMs=%.3f readbackValidationMs=%.3f result=%d"),
                Generation, (WriteStartSeconds - HistoryStartSeconds) * 1000.0,
                (ReadbackStartSeconds - WriteStartSeconds) * 1000.0, CampaignElapsedMs(ReadbackStartSeconds), int32(Result));
        }
#endif
        OutError = Result == FCommitResult::Applied ? FText::GetEmpty() : DescribeCommitFailure(Result);
        return Result;
    }

    // An exact retry owns the prior result. A different command can proceed only from a verified unchanged base.
    TOptional<FCommitResult> ResolvePendingForCommand(const UDataTable& WeaponTable, bool bIsExactRetry, FText& OutError,
        const TSet<FName>& RetryResourceIds = {})
    {
        if (bIsExactRetry)
        {
            return WritePendingCandidate(&WeaponTable, OutError, RetryResourceIds);
        }
        const FCommitResult Result = ReconcilePendingWrite();
        if (Result == FCommitResult::FailedUnchanged)
        {
            Pending.Reset();
            return {};
        }
        if (Result == FCommitResult::Applied)
        {
            OutError = LOCTEXT("PreviousCommitApplied", "Предыдущая запись завершилась. Повторите действие с обновлёнными данными кампании.");
            return FCommitResult::Rejected;
        }
        OutError = DescribeCommitFailure(Result);
        return Result;
    }

    FCommitResult BeginCommit(FBank Candidate, ECampaignWriteKind Kind, FText& OutError,
        FGuid AcknowledgedRunId = {}, const FGirlSaviorStoryWriteIntent* StoryIntent = nullptr,
        FName PreparationMissionId = NAME_None)
    {
        if (bReplacementNeedsMirror)
        {
            OutError = DescribeCommitFailure(FCommitResult::Uncertain);
            return FCommitResult::Uncertain;
        }
        const int32 TargetIndex = ActiveSlotIndex == 0 ? 1 : 0;
        const FGirlSaviorSlotRead Base = Storage->Read(GetSlotName(false, 1 - TargetIndex));
        FBankRecord Target = ClassifyCompanion(Storage->Read(GetSlotName(false, TargetIndex)));
        const int64 BaseGeneration = Committed.IsSet() ? Committed->Generation : 0;
        const bool bBaseIsUnchanged = Committed.IsSet() ? MatchesBank(Base, *Committed)
            : Base.Status == EGirlSaviorSlotReadStatus::Missing;
        const bool bKnownOlderTarget = BaseGeneration > 0 && Target.Status == EBankStatus::Valid
            && Target.CampaignId == Committed->CampaignId
            && (Target.Generation < BaseGeneration || Target.Bytes == Committed->Bytes);
        const bool bAllowedDamage = BaseGeneration > 0 && Target.Status == EBankStatus::Damaged
            && (Kind != ECampaignWriteKind::NewCampaign
                || (LastVerifiedCompanion.Status == EBankStatus::Damaged && Target.Bytes == LastVerifiedCompanion.Bytes));
        const bool bSafeTarget = Target.Status == EBankStatus::Missing || bKnownOlderTarget || bAllowedDamage;
        if (!bBaseIsUnchanged || !bSafeTarget || !HasVerifiedBaseDependencies(Base))
        {
            OutError = DescribeCommitFailure(FCommitResult::Uncertain);
            return FCommitResult::Uncertain;
        }
        if (BaseGeneration == MAX_int64)
        {
            OutError = LOCTEXT("GenerationLimit", "Достигнут предел версий сохранения кампании.");
            return FCommitResult::Rejected;
        }
        Candidate.Generation = BaseGeneration + 1;
        if (Kind != ECampaignWriteKind::NewCampaign)
        {
            Candidate.NewPages = PreparedLegacyPages;
        }
        GirlSavior::CampaignStorage::CompactExpeditionHistory(Candidate.State);
        GirlSavior::CampaignStorage::SealHistoryPages(Candidate.CampaignId, Candidate.State, Candidate.NewPages);
#if UE_BUILD_DEVELOPMENT
        const double EncodeStartSeconds = ShouldMeasureCampaignIo() ? FPlatformTime::Seconds() : 0.0;
#endif
        if (!GirlSavior::CampaignStorage::EncodeCampaignBank(Candidate))
        {
            if (Kind == ECampaignWriteKind::RescueObjective)
            {
                OutError = LOCTEXT("RescuePayloadLimit", "Спасение героини не помещается в сохранение кампании.");
                return FCommitResult::Rejected;
            }
            if (Kind == ECampaignWriteKind::ExpeditionResult)
            {
                OutError = LOCTEXT("ResultPayloadLimit", "Итоги вылазки не помещаются в сохранение кампании.");
                return FCommitResult::Rejected;
            }
            if (Kind == ECampaignWriteKind::ExpeditionCheckpoint)
            {
                OutError = LOCTEXT("CheckpointPayloadLimit", "Контрольная точка вылазки не помещается в сохранение кампании.");
                return FCommitResult::Rejected;
            }
            OutError = LOCTEXT("EncodeFailed", "Не удалось подготовить запись кампании.");
            return FCommitResult::FailedUnchanged;
        }
#if UE_BUILD_DEVELOPMENT
        if (EncodeStartSeconds > 0.0)
        {
            UE_LOG(LogGirlSaviorCampaignSave, Display, TEXT("CheckpointTiming generation=%lld encodeMs=%.3f bankBytes=%d active=%d"),
                Candidate.Generation, CampaignElapsedMs(EncodeStartSeconds), Candidate.Bytes.Num(),
                Candidate.State.GetActiveExpeditionCheckpoint() != nullptr);
        }
#endif
        Pending.Emplace(FPendingCampaignWrite{MoveTemp(Candidate), MoveTemp(Target), TargetIndex, Kind, AcknowledgedRunId});
        Pending->PreparationMissionId = PreparationMissionId;
        if (StoryIntent)
        {
            Pending->StoryIntent = *StoryIntent;
        }
        return WritePendingCandidate(nullptr, OutError);
    }

    FLoadStatus Load(const UDataTable& Table, FText& OutError);
    FLoadStatus ApplySelection(const UDataTable& Table, FBank Bank, FBankSelection Selection,
        FText& OutError, FBankRecord Companion = {});
};

FLoadStatus FGirlSaviorCampaignStorageState::ApplySelection(const UDataTable& Table, FBank Bank,
    FBankSelection Selection, FText& OutError, FBankRecord Companion)
{
    const auto* Checkpoint = Bank.State.GetActiveExpeditionCheckpoint();
    const auto* PendingResult = Bank.State.PendingExpeditionResultRunId.IsValid()
        ? FindExpeditionReceipt(Bank.State, Bank.State.PendingExpeditionResultRunId) : nullptr;
    if ((Checkpoint && !AllowsExpeditionMission(Checkpoint->MissionId))
        || (PendingResult && !AllowsExpeditionMission(PendingResult->MissionId)))
    {
        Recovery.Reset();
        OutError = LOCTEXT("ExpeditionCampaignMismatch", "Сохранённая вылазка принадлежит другой кампании.");
        return FLoadStatus::ContentError;
    }
    if (!ValidateCampaignContent(Table, Bank.State, OutError))
    {
        Recovery.Reset();
        return FLoadStatus::ContentError;
    }
    if (Selection.Status == FLoadStatus::RecoveryRequired)
    {
        const auto Source = EGirlSaviorRecoverySource::Campaign;
        if (!Recovery.IsSet() || Recovery->Offer.Source != Source || Recovery->Offer.SlotIndex != Selection.SlotIndex
            || Recovery->VerifiedBytes != Bank.Bytes)
        {
            Recovery.Emplace(FRecoveryCandidate{
                {FGuid::NewGuid(), Source, Bank.CampaignId, Selection.SlotIndex, Bank.Generation}, MoveTemp(Bank.Bytes)});
        }
        OutError = DescribeLoadStatus(Selection.Status);
        return Selection.Status;
    }
    const bool bPrepareHistory = Bank.SchemaVersion > 0 && Bank.SchemaVersion < 6
        && (Bank.State.ExpeditionReceipts.Num() > GirlSavior::CampaignStorage::RecentOrdinaryReports
            || Bank.State.ArchivedExpeditionIntentsV1.Num() >= GirlSavior::CampaignStorage::IntentsPerPage);
    Publish(MoveTemp(Bank), Selection.SlotIndex, MoveTemp(Companion));
    bReplacementNeedsMirror = Committed->ReplacedCampaignId.IsValid()
        && LastVerifiedCompanion.Bytes != Committed->Bytes;
    if (bReplacementNeedsMirror)
    {
        return FinishCampaignReplacement(OutError) == FCommitResult::Applied
            ? FLoadStatus::Ready : FLoadStatus::Unavailable;
    }
    if (bPrepareHistory)
    {
        // A pre-v5 read still exposes the original receipt history until the next verified write.
        PreparedLegacyCommitState.Emplace(Committed->State);
        GirlSavior::CampaignStorage::CompactExpeditionHistory(*PreparedLegacyCommitState);
        GirlSavior::CampaignStorage::SealHistoryPages(Committed->CampaignId, *PreparedLegacyCommitState, PreparedLegacyPages);
        GirlSavior::CampaignStorage::IndexHistoryPages(PreparedLegacyPages, PreparedLegacyIndex);
        if (PreparedLegacyPages.IsEmpty() && PreparedLegacyCommitState->ExpeditionReceipts.Num() == Committed->State.ExpeditionReceipts.Num())
        {
            PreparedLegacyCommitState.Reset();
        }
    }
    OutError = FText::GetEmpty();
    return FLoadStatus::Ready;
}

FLoadStatus FGirlSaviorCampaignStorageState::Load(const UDataTable& Table, FText& OutError)
{
    if (bReplacementNeedsMirror)
    {
        return FinishCampaignReplacement(OutError) == FCommitResult::Applied
            ? FLoadStatus::Ready : FLoadStatus::Unavailable;
    }
    if (Committed.IsSet())
    {
        OutError = FText::GetEmpty();
        return FLoadStatus::Ready;
    }
    if (Pending.IsSet())
    {
        if (!ValidateCampaignContent(Table, Pending->Candidate.State, OutError))
        {
            return FLoadStatus::ContentError;
        }
        const FCommitResult Result = WritePendingCandidate(&Table, OutError);
        if (Result == FCommitResult::Rejected)
        {
            return FLoadStatus::ContentError;
        }
        return Result == FCommitResult::Applied ? FLoadStatus::Ready : FLoadStatus::Unavailable;
    }

    {
        auto Banks = ReadBanks();
        const FBankSelection Selection = SelectBank(Banks);
        if (Selection.SlotIndex != INDEX_NONE)
        {
            return ApplySelection(Table, MoveTemp(Banks[Selection.SlotIndex]), Selection, OutError,
                MoveTemp(Banks[1 - Selection.SlotIndex]));
        }
        if (Selection.Status != FLoadStatus::Ready)
        {
            Recovery.Reset();
            OutError = DescribeLoadStatus(Selection.Status);
            return Selection.Status;
        }
    }

    FBank Fresh;
    Fresh.CampaignId = FGuid::NewGuid();
    if (bPlaytestProfile)
    {
        Fresh.State.UnlockedWeaponIds.Append({FName(TEXT("Shotgun")), FName(TEXT("AssaultRifle"))});
    }
    return ApplySelection(Table, MoveTemp(Fresh), {FLoadStatus::Ready}, OutError);
}

void FGirlSaviorCampaignStorageStateDeleter::operator()(FGirlSaviorCampaignStorageState* State) const
{
    delete State;
}

bool UGirlSaviorCampaignSaveSubsystem::HasCommittedHeroineRescue(FGuid ExpectedCampaignId, FName HeroineId) const
{
    const auto* Committed = GetCommittedCampaignState();
    return Committed && ExpectedCampaignId.IsValid() && ExpectedCampaignId == GetCampaignId()
        && !HeroineId.IsNone() && Committed->RescueObjectiveReceipts.ContainsByPredicate([HeroineId](const auto& Receipt)
        {
            return Receipt.HeroineId == HeroineId;
        });
}

bool UGirlSaviorCampaignSaveSubsystem::GetRescuedHeroineIds(
    FGuid ExpectedCampaignId, TSet<FName>& OutHeroineIds) const
{
    OutHeroineIds.Reset();
    if (!ExpectedCampaignId.IsValid() || ExpectedCampaignId != GetCampaignId() || !GetCommittedCampaignState())
    {
        return false;
    }
    OutHeroineIds.Append(StorageState->Committed->State.RescuedHeroineIds);
#if WITH_DEV_AUTOMATION_TESTS
    if (ExpectedCampaignId == SupportFixtureCampaignId)
    {
        OutHeroineIds = SupportFixtureHeroineIds;
        return true;
    }
#endif
#if !UE_BUILD_SHIPPING
    FString FixtureIds;
    if (StorageState->bIsolatedNamespace
        && FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorSupportTestHeroines="), FixtureIds, false))
    {
        if (!StorageState->SupportCommandCampaignId.IsValid())
        {
            StorageState->SupportCommandCampaignId = ExpectedCampaignId;
        }
        if (StorageState->SupportCommandCampaignId != ExpectedCampaignId)
        {
            return true;
        }
        TArray<FString> Tokens;
        FixtureIds.ParseIntoArray(Tokens, TEXT(","), true);
        for (const FString& Token : Tokens)
        {
            if (Token == TEXT("Liora") || Token == TEXT("Ida") || Token == TEXT("Saira"))
            {
                OutHeroineIds.Add(FName(*Token));
            }
        }
    }
#endif
    return true;
}

UGirlSaviorCampaignSaveSubsystem::UGirlSaviorCampaignSaveSubsystem() = default;
UGirlSaviorCampaignSaveSubsystem::~UGirlSaviorCampaignSaveSubsystem() = default;

void UGirlSaviorCampaignSaveSubsystem::Deinitialize()
{
#if !UE_BUILD_SHIPPING
    if (StorageState && StorageState->bResetOnSessionEnd)
    {
        if (StorageState->DeleteProgressForReset())
        {
            UE_LOG(LogGirlSaviorCampaignSave, Display, TEXT("Deferred campaign reset completed for %s."),
                *StorageState->CampaignPrefix);
        }
        else
        {
            UE_LOG(LogGirlSaviorCampaignSave, Error, TEXT("Deferred campaign reset could not clear all banks for %s."),
                *StorageState->CampaignPrefix);
        }
    }
#endif
    StorageState.Reset();
    Super::Deinitialize();
}

#if !UE_BUILD_SHIPPING
bool UGirlSaviorCampaignSaveSubsystem::RequestResetOnSessionEnd(FText& OutError)
{
    check(IsInGameThread());
    if (!StorageState)
    {
        StorageState.Reset(new FGirlSaviorCampaignStorageState);
    }
    if (!StorageState->EnsureStorage(GetGameInstance(), OutError))
    {
        return false;
    }
    StorageState->bResetOnSessionEnd = true;
    OutError = FText::GetEmpty();
    return true;
}
#endif

FLoadStatus UGirlSaviorCampaignSaveSubsystem::EnsureCampaignLoaded(const UDataTable* WeaponTable, FText& OutError)
{
    if (!WeaponTable)
    {
        if (StorageState)
        {
            StorageState->Recovery.Reset();
        }
        OutError = LOCTEXT("MissingWeaponTable", "Для лагеря не назначена таблица оружия.");
        return FLoadStatus::ContentError;
    }
    return EnsureCampaignLoaded(*WeaponTable, OutError);
}

FLoadStatus UGirlSaviorCampaignSaveSubsystem::EnsureCampaignLoaded(const UDataTable& WeaponTable, FText& OutError)
{
    check(IsInGameThread());
#if UE_BUILD_DEVELOPMENT
    const double LoadStartSeconds = ShouldMeasureCampaignIo() && !GetCommittedCampaignState() ? FPlatformTime::Seconds() : 0.0;
#endif
    if (!StorageState)
    {
        StorageState.Reset(new FGirlSaviorCampaignStorageState);
    }
    const FLoadStatus LoadStatus = StorageState->EnsureStorage(GetGameInstance(), OutError)
        ? StorageState->Load(WeaponTable, OutError) : FLoadStatus::Unavailable;
#if UE_BUILD_DEVELOPMENT
    if (LoadStartSeconds > 0.0)
    {
        const auto* State = GetCommittedCampaignState();
        UE_LOG(LogGirlSaviorCampaignSave, Display, TEXT("CheckpointTiming coldCampaignLoadMs=%.3f active=%d status=%d"),
            CampaignElapsedMs(LoadStartSeconds), State && State->GetActiveExpeditionCheckpoint(), int32(LoadStatus));
    }
#endif
    return LoadStatus;
}

bool UGirlSaviorCampaignSaveSubsystem::ConfirmCampaignRecovery(const UDataTable& WeaponTable,
    const FGirlSaviorCampaignRecoveryOffer& ExpectedOffer, FText& OutError)
{
    check(IsInGameThread());
    if (!StorageState || !StorageState->Recovery.IsSet()
        || StorageState->Recovery->Offer.OfferId != ExpectedOffer.OfferId)
    {
        OutError = LOCTEXT("NoRecoveryOffer", "Нет записи, которую можно восстановить.");
        return false;
    }
    const FRecoveryCandidate Offer = *StorageState->Recovery;
    StorageState->Recovery.Reset();

    auto Banks = StorageState->ReadBanks();
    FBankSelection Selection = SelectBank(Banks);
    if (Selection.Status != FLoadStatus::RecoveryRequired || Selection.SlotIndex != Offer.Offer.SlotIndex
        || Banks[Selection.SlotIndex].Bytes != Offer.VerifiedBytes)
    {
        OutError = LOCTEXT("RecoveryChanged", "Записи изменились после предложения восстановления. Повторите загрузку.");
        return false;
    }
    Selection.Status = FLoadStatus::Ready;
    return StorageState->ApplySelection(WeaponTable, MoveTemp(Banks[Selection.SlotIndex]), Selection, OutError,
        MoveTemp(Banks[1 - Selection.SlotIndex])) == FLoadStatus::Ready;
}

const FGirlSaviorCampaignRecoveryOffer* UGirlSaviorCampaignSaveSubsystem::GetRecoveryOffer() const
{
    return StorageState && StorageState->Recovery.IsSet() ? &StorageState->Recovery->Offer : nullptr;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryStartNewCampaign(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, int64 ExpectedGeneration, FText& OutError)
{
    check(IsInGameThread());
    if (StorageState && StorageState->bReplacementNeedsMirror)
    {
        return StorageState->FinishCampaignReplacement(OutError);
    }
    if (!GetCommittedCampaignState() || ExpectedCampaignId != GetCampaignId() || ExpectedGeneration != GetGeneration())
    {
        OutError = LOCTEXT("NewGameStale", "Сохранение изменилось. Проверьте его и подтвердите новую игру ещё раз.");
        return FCommitResult::Rejected;
    }
    if (StorageState->Pending)
    {
        const bool bRetry = StorageState->Pending->Kind == ECampaignWriteKind::NewCampaign;
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bRetry, OutError))
        {
            return *Result == FCommitResult::Applied && StorageState->bReplacementNeedsMirror
                ? StorageState->FinishCampaignReplacement(OutError) : *Result;
        }
    }

    FBank Fresh;
    Fresh.CampaignId = FGuid::NewGuid();
    if (ExpectedGeneration > 0)
    {
        Fresh.ReplacedCampaignId = ExpectedCampaignId;
    }
    if (StorageState->bPlaytestProfile)
    {
        Fresh.State.UnlockedWeaponIds.Append({FName(TEXT("Shotgun")), FName(TEXT("AssaultRifle"))});
    }
#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR
    int32 FixtureLevel = 0;
    if (StorageState->bIsolatedNamespace && ExpectedGeneration == 0
        && FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorFreshFixtureLevel="), FixtureLevel))
    {
        const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
        FString StarterName;
        if (!Camp || !Camp->ProgressionRules || FixtureLevel < 1
            || FixtureLevel > Camp->ProgressionRules->ExperienceRules.MaximumLevel
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorFreshFixtureStarter="), StarterName)
            || (StarterName != TEXT("Pistol") && StarterName != TEXT("Shotgun") && StarterName != TEXT("AssaultRifle")))
        {
            OutError = LOCTEXT("InvalidFixture", "Некорректные параметры тестовой кампании.");
            return FCommitResult::Rejected;
        }
        Fresh.State.Progression.BankedExperience = int64(FixtureLevel - 1) * Camp->ProgressionRules->ExperienceRules.ExperiencePerLevel;
        Fresh.State.UnlockedWeaponIds.AddUnique(FName(*StarterName));
        Fresh.State.ConfirmedLoadout.Slot1 = FName(*StarterName);
    }
#endif
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    if (StorageState->bIsolatedNamespace && ExpectedGeneration == 0
        && FParse::Param(FCommandLine::Get(), TEXT("Passage58Walk"))
        && FParse::Param(FCommandLine::Get(), TEXT("Passage58Spend")))
    {
        const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
        const auto* Rules = Camp ? Camp->ProgressionRules.Get() : nullptr;
        const auto* Offer = Rules ? Rules->FindPurchaseOffer(EGirlSaviorProgressionUpgrade::WeaponDamage, TEXT("Pistol")) : nullptr;
        if (!Offer || Offer->Cost.IsEmpty()) return FCommitResult::Rejected;
        Fresh.State.Progression.BankedExperience = int64(Offer->RequiredHeroLevel - 1) * Rules->ExperienceRules.ExperiencePerLevel;
        // A prior expedition left this fixture exactly one shard short of its first purchase.
        for (const auto& Item : Offer->Cost)
        {
            const int32 Count = Item.Count - int32(Item.MaterialId == TEXT("TwilightAlloyShard"));
            if (Count > 0) Fresh.State.Warehouse.Add(Item.MaterialId, Count);
        }
        Fresh.State.HeroHealthFraction = .73f;
    }
#endif
    if (!ValidateCampaignContent(WeaponTable, Fresh.State, OutError))
    {
        return FCommitResult::Rejected;
    }
    const auto Result = StorageState->BeginCommit(MoveTemp(Fresh), ECampaignWriteKind::NewCampaign, OutError);
    return Result == FCommitResult::Applied && StorageState->bReplacementNeedsMirror
        ? StorageState->FinishCampaignReplacement(OutError) : Result;
}

bool UGirlSaviorCampaignSaveSubsystem::UsesIsolatedCampaignStorage() const
{
    return StorageState && StorageState->bIsolatedNamespace;
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
bool UGirlSaviorCampaignSaveSubsystem::PrepareMaximumLevelFixture(const UGirlSaviorCampDefinition& Camp,
    bool bRescue, FText& Error)
{
    check(IsInGameThread());
    const TCHAR* CommandLine = FCommandLine::Get();
    const auto* Rules = Camp.ProgressionRules.Get();
    const auto* State = GetCommittedCampaignState();
    if (!UsesIsolatedCampaignStorage() || !FParse::Param(CommandLine, bRescue ? TEXT("Passage57Rescue") : TEXT("Passage57Max"))
        || !State || !Camp.WeaponTable
        || !Rules || !Rules->ExperienceRules.IsValid() || !VerifyPendingWrite(Error))
    {
        Error = LOCTEXT("PassageFixtureUnavailable", "Для проверки похода нужно отдельное сохранение лагеря.");
        return false;
    }

    const FName RescueMissionId(TEXT("Rescue.Liora"));
    const int64 MaximumLevelExperience = int64(Rules->ExperienceRules.MaximumLevel - 1) * Rules->ExperienceRules.ExperiencePerLevel;
    const auto MatchesFixture = [&](const FGirlSaviorCampaignState& Verified)
    {
        return Verified.Progression.BankedExperience == MaximumLevelExperience
            && (!bRescue || Verified.CompletedExpeditionTeachingMissionIds.Contains(RescueMissionId));
    };
    State = GetCommittedCampaignState();
    if (!State || State->ResumeDestination != EGirlSaviorResumeDestination::Camp || State->GetActiveExpeditionCheckpoint()
        || State->PendingExpeditionResultRunId.IsValid() || !State->Visits.Receipts.IsEmpty() || !State->Visits.ReceiptPageHashes.IsEmpty()
        || !State->Visits.Suspended.IsEmpty())
    {
        Error = LOCTEXT("PassageFixtureNotCamp", "Для проверки похода нужна кампания без начатых походов.");
        return false;
    }
    if (MatchesFixture(*State))
    {
        return true;
    }
    if (State->Progression.BankedExperience != 0 || !State->CompletedExpeditionTeachingMissionIds.IsEmpty()
        || !State->LatestGeneratedDepartures.IsEmpty() || !State->RescuedHeroineIds.IsEmpty()
        || !State->ExpeditionReceipts.IsEmpty() || !State->ProgressionPurchaseReceipts.IsEmpty())
    {
        Error = LOCTEXT("PassageFixtureNotFresh", "Для проверки максимального маршрута нужна новая тестовая кампания.");
        return false;
    }

    FBank Candidate;
    Candidate.CampaignId = GetCampaignId();
    Candidate.State = *State;
    Candidate.State.Progression.BankedExperience = MaximumLevelExperience;
    if (bRescue)
    {
        Candidate.State.CompletedExpeditionTeachingMissionIds.Add(RescueMissionId);
    }
    if (!ValidateCampaignContent(*Camp.WeaponTable, Candidate.State, Error))
    {
        return false;
    }
    const auto Result = StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::ProgressionPurchase, Error);
    if (Result != FCommitResult::Applied && (Result != FCommitResult::Uncertain || !VerifyPendingWrite(Error)))
    {
        return false;
    }
    const auto* Verified = GetCommittedCampaignState();
    if (!Verified || !MatchesFixture(*Verified))
    {
        Error = LOCTEXT("PassageFixtureReadbackFailed", "Уровень героя для проверки похода не подтверждён.");
        return false;
    }
    return true;
}

bool UGirlSaviorCampaignSaveSubsystem::PrepareRosterFixture(const UGirlSaviorCampDefinition& Camp,
    FName MissionId, bool bReplay, FText& Error)
{
    check(IsInGameThread());
    const TCHAR* CommandLine = FCommandLine::Get();
    FString WalkCase;
    if (!UsesIsolatedCampaignStorage() || !FParse::Param(CommandLine, TEXT("Passage60Walk"))
        || !FParse::Value(CommandLine, TEXT("Passage60Case="), WalkCase) || WalkCase.IsEmpty())
    {
        Error = LOCTEXT("RosterFixtureUnavailable", "Для проверки входов нужно отдельное тестовое сохранение.");
        return false;
    }
    if (FParse::Param(CommandLine, TEXT("Passage60Locked")))
    {
        return true;
    }
    if (!VerifyPendingWrite(Error))
    {
        return false;
    }
    const auto* State = GetCommittedCampaignState();
    if (!State || !Camp.WeaponTable || State->ResumeDestination != EGirlSaviorResumeDestination::Camp
        || State->GetActiveExpeditionCheckpoint() || State->PendingExpeditionResultRunId.IsValid())
    {
        Error = LOCTEXT("RosterFixtureNotCamp", "Для проверки входов нужно подтверждённое сохранение лагеря.");
        return false;
    }

    FGirlSaviorExpeditionSpec Spec;
    if (!Camp.ResolveExpedition(MissionId, Spec, Error))
    {
        return false;
    }
    if (bReplay && !Spec.CanReplayForResources())
    {
        Error = LOCTEXT("RosterFixtureReplayUnavailable", "У этого похода нет повторного сбора ресурсов.");
        return false;
    }

    FBank Candidate;
    Candidate.CampaignId = GetCampaignId();
    Candidate.State = StorageState->GetCommitBase();
    auto& Prepared = Candidate.State;
    bool bChanged = false;
    const FName StarterWeaponId = GirlSavior::Weapons::GetStarterWeaponId();
    int32 FloorLevel = 0;
    if ((FParse::Param(CommandLine, TEXT("Passage64Floor")) || FParse::Param(CommandLine, TEXT("Passage65Slime"))
        || FParse::Param(CommandLine, TEXT("Passage67Duck"))
        || FParse::Param(CommandLine, TEXT("Passage68Boulder"))
        || FParse::Param(CommandLine, TEXT("Passage69Puzzles"))
        || FParse::Param(CommandLine, TEXT("Passage66Slip")))
        && Camp.ProgressionRules
        && FParse::Value(CommandLine, TEXT("Passage64Level="), FloorLevel)
        && FloorLevel > 0 && FloorLevel <= Camp.ProgressionRules->ExperienceRules.MaximumLevel)
    {
        Prepared.Progression.BankedExperience = int64(FloorLevel - 1) * Camp.ProgressionRules->ExperienceRules.ExperiencePerLevel;
        bChanged = true;
    }
    const bool bHunt = Spec.Mode == EGirlSaviorExpeditionMode::Hunt;
    const bool bRecon = Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance;
    const bool bTaught = Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue
        && FParse::Param(CommandLine, TEXT("Passage60Taught"));
    const bool bNeedsRegion = !Spec.RegionId.IsNone() && Spec.RegionId != UGirlSaviorExpeditionCatalog::GetStartingRegionId();
    if (bNeedsRegion && !Prepared.UnlockedRegionIds.Contains(Spec.RegionId))
    {
        Prepared.UnlockedRegionIds.Add(Spec.RegionId);
        Prepared.UnlockedRegionIds.Sort(FNameLexicalLess());
        bChanged = true;
    }
    if (bRecon && Prepared.CampBuildings.ExpeditionTableLevel != 2)
    {
        const auto* Offer = GirlSavior::CampConstruction::FindCampConstructionOffer(EGirlSaviorCampBuilding::ExpeditionTable);
        if (!Offer || Prepared.CampBuildings.ExpeditionTableLevel != Offer->RequiredCurrentLevel)
        {
            Error = LOCTEXT("RosterFixtureTableUnavailable", "Для теста разведки недоступно улучшение стола экспедиций.");
            return false;
        }
        // The bank validates the built level against the construction receipt on every read.
        auto& Receipt = Prepared.CampConstructionPurchaseReceipts.AddDefaulted_GetRef();
        Receipt.CampaignId = Candidate.CampaignId;
        Receipt.OperationId = FGuid::NewGuid();
        Receipt.Building = Offer->Building;
        Receipt.ExpectedCurrentLevel = Offer->RequiredCurrentLevel;
        Receipt.TargetLevel = Offer->TargetLevel;
        Receipt.ShownCost = Offer->Cost;
        Prepared.CampBuildings.ExpeditionTableLevel = Offer->TargetLevel;
        bChanged = true;
    }
    if (bHunt && !HasCommittedHeroineRescue(Candidate.CampaignId, Spec.Hunt.RequiredRescuedHeroineId))
    {
        FGirlSaviorExpeditionSpec RescueSpec;
        if (!Camp.ResolveExpedition(FName(TEXT("Rescue.Liora")), RescueSpec, Error))
        {
            return false;
        }
        if (RescueSpec.RescuedHeroineId != Spec.Hunt.RequiredRescuedHeroineId
            || !GirlSavior::Rescue::AreCanonicalAwards(RescueSpec.RescueObjectiveAwards))
        {
            Error = LOCTEXT("RosterFixtureRescueMismatch", "У тестовой охоты нет подходящего спасения героини.");
            return false;
        }
        Prepared.RescuedHeroineIds.AddUnique(RescueSpec.RescuedHeroineId);
        Prepared.RescueObjectiveReceipts.Add({FGuid::NewGuid(), RescueSpec.MissionId,
            RescueSpec.RescuedHeroineId, RescueSpec.RescueObjectiveAwards});
        bChanged = true;
    }
    if (bHunt && Prepared.HuntTargetId != StarterWeaponId)
    {
        Prepared.HuntTargetId = StarterWeaponId;
        bChanged = true;
    }
    if (bReplay && !Prepared.UnlockedWeaponIds.Contains(Spec.RewardWeaponId))
    {
        if (!HasValidWeaponRow(*Camp.WeaponTable, Spec.RewardWeaponId))
        {
            Error = LOCTEXT("RosterFixtureRewardUnavailable", "Оружие для проверки повторного похода недоступно.");
            return false;
        }
        Prepared.UnlockedWeaponIds.Add(Spec.RewardWeaponId);
        bChanged = true;
    }
    if (bTaught && !Prepared.CompletedExpeditionTeachingMissionIds.Contains(MissionId))
    {
        Prepared.CompletedExpeditionTeachingMissionIds.Add(MissionId);
        bChanged = true;
    }
    if (!bChanged)
    {
        return true;
    }
    if (!ValidateCampaignContent(*Camp.WeaponTable, Prepared, Error))
    {
        return false;
    }

    const int64 OriginalGeneration = GetGeneration();
    const auto Result = StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::Preparation, Error);
    if (Result != FCommitResult::Applied && (Result != FCommitResult::Uncertain || !VerifyPendingWrite(Error)))
    {
        return false;
    }
    const auto* Verified = GetCommittedCampaignState();
    if (!Verified || GetGeneration() <= OriginalGeneration
        || (bNeedsRegion && !Verified->UnlockedRegionIds.Contains(Spec.RegionId))
        || (bRecon && Verified->CampBuildings.ExpeditionTableLevel != 2)
        || (bHunt && (Verified->HuntTargetId != StarterWeaponId
            || !HasCommittedHeroineRescue(GetCampaignId(), Spec.Hunt.RequiredRescuedHeroineId)))
        || (bReplay && !Verified->UnlockedWeaponIds.Contains(Spec.RewardWeaponId))
        || (bTaught && !Verified->CompletedExpeditionTeachingMissionIds.Contains(MissionId)))
    {
        Error = LOCTEXT("RosterFixtureReadbackFailed", "Условия для проверки входа не подтверждены сохранением.");
        return false;
    }
    return true;
}
#endif

#if !UE_BUILD_SHIPPING
bool UGirlSaviorCampaignSaveSubsystem::InitializeFixedTestCampaign(const UDataTable& WeaponTable, FText& OutError)
{
    check(IsInGameThread());
    if (StorageState || this == UGameInstance::GetSubsystem<UGirlSaviorCampaignSaveSubsystem>(GetGameInstance()))
    {
        OutError = LOCTEXT("FixedTestStorageInUse", "Не удалось открыть отдельное сохранение тестовой вылазки.");
        return false;
    }
    StorageState.Reset(new FGirlSaviorCampaignStorageState);
    StorageState->Storage = MakeGirlSaviorMemoryCampaignSlotStorage();
    StorageState->bDeleteLegacyTestSlots = false;
    StorageState->bFixedTestExpedition = true;
    return EnsureCampaignLoaded(WeaponTable, OutError) == FLoadStatus::Ready;
}
#endif

const FGirlSaviorCampaignState* UGirlSaviorCampaignSaveSubsystem::GetCommittedCampaignState() const
{
    return StorageState && StorageState->Committed.IsSet() ? &StorageState->Committed->State : nullptr;
}

FGuid UGirlSaviorCampaignSaveSubsystem::GetCampaignId() const
{
    return GetCommittedCampaignState() ? StorageState->Committed->CampaignId : FGuid();
}

bool UGirlSaviorCampaignSaveSubsystem::HasExpeditionTableLevelTwo(FGuid ExpectedCampaignId) const
{
    const auto* State = GetCommittedCampaignState();
    return State && ExpectedCampaignId == GetCampaignId() && State->CampBuildings.ExpeditionTableLevel == 2;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TrySaveStoryCheckpoint(const UGirlSaviorCampDefinition& Camp,
    const FGuid CampaignId, const FGirlSaviorStoryCheckpoint& Checkpoint,
    const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, TConstArrayView<FName> ReadLineIds, FText& OutError)
{
    return CommitStoryWrite(Camp.WeaponTable, Camp.VisualNovelCatalog, CampaignId,
        {FGirlSaviorStoryWriteIntent::EAction::SaveCheckpoint, Checkpoint, ExpectedCheckpoint, TArray<FName>(ReadLineIds)},
        OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TrySaveStoryCheckpointForDirectResume(const UGirlSaviorCampDefinition& Camp,
    const FGuid CampaignId, const FGirlSaviorStoryCheckpoint& Checkpoint,
    const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, TConstArrayView<FName> ReadLineIds, FText& OutError)
{
    return CommitStoryWrite(Camp.WeaponTable, Camp.VisualNovelCatalog, CampaignId,
        {FGirlSaviorStoryWriteIntent::EAction::SaveCheckpoint, Checkpoint, ExpectedCheckpoint,
            TArray<FName>(ReadLineIds), EGirlSaviorResumeDestination::Story}, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryDiscardStoryCheckpoint(const UDataTable& WeaponTable,
    const FGuid CampaignId, const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, FText& OutError)
{
    return CommitStoryWrite(&WeaponTable, nullptr, CampaignId,
        {FGirlSaviorStoryWriteIntent::EAction::DiscardCheckpoint, {}, ExpectedCheckpoint, {}}, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCompleteStoryScene(const UGirlSaviorCampDefinition& Camp,
    const FGuid CampaignId, const FGirlSaviorStoryCheckpoint& TerminalPosition,
    TConstArrayView<FName> ReadLineIds, FText& OutError)
{
    return TryCompleteStoryScene(Camp, CampaignId, TerminalPosition, {}, ReadLineIds, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCompleteStoryScene(const UGirlSaviorCampDefinition& Camp,
    const FGuid CampaignId, const FGirlSaviorStoryCheckpoint& TerminalPosition,
    const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, TConstArrayView<FName> ReadLineIds, FText& OutError)
{
    return CommitStoryWrite(Camp.WeaponTable, Camp.VisualNovelCatalog, CampaignId,
        {FGirlSaviorStoryWriteIntent::EAction::CompleteScene, TerminalPosition, ExpectedCheckpoint,
            TArray<FName>(ReadLineIds)}, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryDeferStoryScene(const UGirlSaviorCampDefinition& Camp,
    const FGuid CampaignId, const FGirlSaviorStoryCheckpoint& TerminalPosition,
    const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, FText& OutError)
{
    return CommitStoryWrite(Camp.WeaponTable, Camp.VisualNovelCatalog, CampaignId,
        {FGirlSaviorStoryWriteIntent::EAction::DeferScene, TerminalPosition, ExpectedCheckpoint, {}}, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::CommitStoryWrite(const UDataTable* WeaponTable,
    const UGirlSaviorVisualNovelCatalog* Catalog, const FGuid CampaignId, FGirlSaviorStoryWriteIntent Intent,
    FText& OutError)
{
    check(IsInGameThread());
    using EAction = FGirlSaviorStoryWriteIntent::EAction;
    using namespace GirlSavior::Story;
    OutError = FText::GetEmpty();
    const auto* Committed = GetCommittedCampaignState();
    if (!Committed || CampaignId != GetCampaignId())
    {
        OutError = LOCTEXT("StoryCampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }

    const bool bDiscard = Intent.Action == EAction::DiscardCheckpoint;
    const bool bComplete = Intent.Action == EAction::CompleteScene;
    const bool bDefer = Intent.Action == EAction::DeferScene;
    const bool bSaveCheckpoint = Intent.Action == EAction::SaveCheckpoint;
    const FName SceneId = bDiscard ? Intent.ExpectedCheckpoint.SceneId : Intent.Position.SceneId;
    if (SceneId.IsNone() || !Intent.Position.IsStructurallyValid() || !Intent.ExpectedCheckpoint.IsStructurallyValid()
        || Intent.ReadLineIds.Contains(NAME_None))
    {
        OutError = LOCTEXT("StoryInvalidPosition", "Не удалось определить сохранённое место разговора.");
        return FCommitResult::Rejected;
    }
    Intent.ReadLineIds.Sort(FNameLexicalLess());
    Intent.ReadLineIds.SetNum(Algo::Unique(Intent.ReadLineIds), EAllowShrinking::No);

    if (!IsValid(WeaponTable))
    {
        if (HasUncertainWrite())
        {
            OutError = DescribeCommitFailure(FCommitResult::Uncertain);
            return FCommitResult::Uncertain;
        }
        OutError = LOCTEXT("StoryCampCatalogUnavailable", "Данные лагеря недоступны.");
        return FCommitResult::Rejected;
    }
    if (const auto& Pending = StorageState->Pending; Pending.IsSet())
    {
        const bool bExactRetry = Pending->StoryIntent.IsSet() && *Pending->StoryIntent == Intent;
        if (auto Result = StorageState->ResolvePendingForCommand(*WeaponTable, bExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    const auto& Story = Committed->Story;
    if (const auto* Completion = bDiscard ? nullptr : Story.FindCompletion(SceneId))
    {
        if (bComplete && Completion->TerminalPosition == Intent.Position && Completion->ReadLineIds == Intent.ReadLineIds)
        {
            return FCommitResult::AlreadyApplied;
        }
        OutError = LOCTEXT("StoryAlreadyCompleted", "Этот разговор уже завершён.");
        return FCommitResult::Rejected;
    }
    const bool bMatchesCheckpointScene = Story.Checkpoint.SceneId == SceneId;
    if (!IsStoryCampReady(Committed)
        && !(Committed->ResumeDestination == EGirlSaviorResumeDestination::Story && bMatchesCheckpointScene
            && !Committed->PendingExpeditionResultRunId.IsValid() && !Committed->GetActiveExpeditionCheckpoint()))
    {
        OutError = LOCTEXT("StoryCampRequired", "Разговор доступен в Лагере после закрытия итогов вылазки.");
        return FCommitResult::Rejected;
    }

    const bool bRepeatable = SceneId == LioraRouteTalkSceneId;
    EGirlSaviorLioraRelationship DraftRelationship = EGirlSaviorLioraRelationship::Undecided;
    if (bDiscard)
    {
        if (Story.Checkpoint.SceneId != SceneId)
        {
            return FCommitResult::NoChange;
        }
        if (Story.Checkpoint != Intent.ExpectedCheckpoint)
        {
            OutError = LOCTEXT("StoryCheckpointChanged", "Сохранённое место разговора изменилось.");
            return FCommitResult::Rejected;
        }
    }
    else
    {
        if (!CanStartLioraStoryScene(*Committed, SceneId))
        {
            OutError = LOCTEXT("StoryPrerequisiteMissing", "Условия для этого разговора ещё не выполнены.");
            return FCommitResult::Rejected;
        }

        const UDataTable* Lines = nullptr;
        const auto* Scene = IsValid(Catalog) ? Catalog->FindBoundVisualNovelScene(SceneId, Lines) : nullptr;
        FGirlSaviorDialogueRunner Runner;
        FString PositionError;
        if (!Scene || Scene->LocationId != GetLioraStorySceneLocation(SceneId)
            || Scene->Replay != (bRepeatable ? TEXT("Repeatable") : TEXT("OncePerCampaign"))
            || Runner.RestoreScene(SceneId, *Scene, *Lines, {Intent.Position.bLioraRescued},
            Intent.Position.CurrentLineId, Intent.Position.SelectedChoiceIds, PositionError)
                != EGirlSaviorDialogueRestoreResult::Restored
            || (bComplete && !Runner.RequestCompletion())
            || (bDefer && ((SceneId != LioraClosenessSceneId && SceneId != LioraRequestSceneId && SceneId != LioraHandoverSceneId)
                || Runner.GetCurrentExit() != EGirlSaviorDialogueExit::Defer))
            || (bSaveCheckpoint && Runner.GetCurrentExit() == EGirlSaviorDialogueExit::Defer))
        {
            OutError = LOCTEXT("StoryPositionUnavailable", "Это место разговора недоступно. Проверьте сохранённую сцену.");
            return FCommitResult::Rejected;
        }
        bool bAllLinesAlreadyRead = true;
        for (const FName LineId : Intent.ReadLineIds)
        {
            if (!Runner.HasEnteredLine(LineId))
            {
                OutError = LOCTEXT("StoryInvalidReadLine", "Не удалось записать прочитанные реплики этой сцены.");
                return FCommitResult::Rejected;
            }
            bAllLinesAlreadyRead &= Story.HasReadLine(SceneId, LineId);
        }
        if (bSaveCheckpoint)
        {
            if (Story.Checkpoint == Intent.Position && bAllLinesAlreadyRead
                && Committed->ResumeDestination == Intent.Destination)
            {
                return FCommitResult::NoChange;
            }
            if (Story.Checkpoint != Intent.ExpectedCheckpoint)
            {
                OutError = LOCTEXT("StoryCheckpointChanged", "Сохранённое место разговора изменилось.");
                return FCommitResult::Rejected;
            }
        }
        else if (bDefer || bRepeatable)
        {
            if (bMatchesCheckpointScene && Story.Checkpoint != Intent.ExpectedCheckpoint)
            {
                OutError = LOCTEXT("StoryCheckpointChanged", "Сохранённое место разговора изменилось.");
                return FCommitResult::Rejected;
            }
            if (!bMatchesCheckpointScene && bAllLinesAlreadyRead)
            {
                return FCommitResult::NoChange;
            }
        }
        if (bComplete && SceneId == LioraClosenessSceneId)
        {
            DraftRelationship = Runner.GetLioraRelationshipDraft();
            if (DraftRelationship == EGirlSaviorLioraRelationship::Undecided)
            {
                OutError = LOCTEXT("StoryRelationshipChoiceMissing", "Не удалось записать выбор отношений.");
                return FCommitResult::Rejected;
            }
        }
    }

    FBank Candidate;
    Candidate.CampaignId = CampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.ResumeDestination = Intent.Destination;
    auto& CandidateStory = Candidate.State.Story;
    if (bSaveCheckpoint)
    {
        CandidateStory.Checkpoint = Intent.Position;
    }
    else if (CandidateStory.Checkpoint.SceneId == SceneId)
    {
        CandidateStory.Checkpoint = {};
    }
    CandidateStory.MergeReadLines(SceneId, Intent.ReadLineIds);
    if (bComplete && !bRepeatable)
    {
        CandidateStory.Completions.Add({Intent.Position, Intent.ReadLineIds});
        if (SceneId == LioraClosenessSceneId)
        {
            CandidateStory.LioraRelationship = DraftRelationship;
        }
        if (SceneId == LioraHandoverSceneId)
        {
            Candidate.State.Warehouse.Remove(LioraCopperRingId);
        }
    }
    return ValidateCampaignContent(*WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::Story, OutError, {}, &Intent)
        : FCommitResult::Rejected;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitCampConstructionPurchase(
    const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampConstructionPurchaseRequest& Request, FText& OutError)
{
    check(IsInGameThread());
    const auto* State = GetCommittedCampaignState();
    if (!State || Request.CampaignId != GetCampaignId())
    {
        OutError = LOCTEXT("ConstructionCampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }
    if (!Request.IsValid())
    {
        OutError = LOCTEXT("InvalidConstructionPurchase", "Проверьте выбранную постройку, её уровень и цену.");
        return FCommitResult::Rejected;
    }
    if (const auto* Receipt = State->CampConstructionPurchaseReceipts.FindByPredicate([&Request](const auto& Entry)
        { return Entry.OperationId == Request.OperationId; }))
    {
        if (Receipt->HasSameIntent(Request))
        {
            OutError = FText::GetEmpty();
            return FCommitResult::AlreadyApplied;
        }
        OutError = LOCTEXT("ConflictingConstructionPurchase", "Эта покупка уже подтверждена с другими параметрами.");
        return FCommitResult::Rejected;
    }
    if (!IsValid(Camp.WeaponTable))
    {
        if (HasUncertainWrite())
        {
            OutError = DescribeCommitFailure(FCommitResult::Uncertain);
            return FCommitResult::Uncertain;
        }
        OutError = LOCTEXT("ConstructionCatalogUnavailable", "Данные лагеря недоступны.");
        return FCommitResult::Rejected;
    }
    if (StorageState->Pending.IsSet())
    {
        const auto& Pending = *StorageState->Pending;
        const auto* PendingPurchase = Pending.Kind == ECampaignWriteKind::CampConstructionPurchase
            ? &Pending.Candidate.State.CampConstructionPurchaseReceipts.Last() : nullptr;
        const bool bExactRetry = PendingPurchase && PendingPurchase->HasSameIntent(Request);
        if (PendingPurchase && PendingPurchase->OperationId == Request.OperationId && !bExactRetry)
        {
            OutError = LOCTEXT("ConflictingPendingConstruction", "Эта покупка ожидает проверки с другими параметрами.");
            return FCommitResult::Rejected;
        }
        if (auto Result = StorageState->ResolvePendingForCommand(*Camp.WeaponTable, bExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    if (State->ResumeDestination != EGirlSaviorResumeDestination::Camp || State->GetActiveExpeditionCheckpoint()
        || State->PendingExpeditionResultRunId.IsValid())
    {
        OutError = LOCTEXT("ConstructionCampRequired", "Строительство доступно в Лагере после закрытия итогов вылазки.");
        return FCommitResult::Rejected;
    }
    using EOfferState = EGirlSaviorCampConstructionOfferState;
    const auto Quote = GirlSavior::CampConstruction::EvaluateCampConstructionOffer(*State, Camp, Request.Building);
    switch (Quote.State)
    {
    case EOfferState::Unavailable:
        OutError = Quote.UnavailableReason;
        return FCommitResult::Rejected;
    case EOfferState::RescueRequired:
        OutError = LOCTEXT("ConstructionRescueRequired", "Сначала выполните условие спасения для этой постройки.");
        return FCommitResult::Rejected;
    case EOfferState::Unaffordable:
        OutError = LOCTEXT("ConstructionShortfall", "Не хватает строительных ресурсов на складе.");
        return FCommitResult::Rejected;
    case EOfferState::Built:
        OutError = LOCTEXT("ConstructionAlreadyBuilt", "Этот уровень постройки уже приобретён.");
        return FCommitResult::Rejected;
    case EOfferState::Available:
        break;
    }
    const auto& Offer = *GirlSavior::CampConstruction::FindCampConstructionOffer(Request.Building);
    if (!GirlSavior::Progression::ArePurchaseCostsEqual(Offer.Cost, Request.ShownCost))
    {
        OutError = LOCTEXT("ConstructionPriceChanged", "Цена изменилась. Проверьте стоимость и повторите покупку.");
        return FCommitResult::Rejected;
    }

    FBank Candidate;
    Candidate.CampaignId = Request.CampaignId;
    Candidate.State = StorageState->GetCommitBase();
    for (const FGirlSaviorMaterialAward& Cost : Offer.Cost)
    {
        int32& Stock = Candidate.State.Warehouse.FindChecked(Cost.MaterialId);
        Stock -= Cost.Count;
        if (Stock == 0)
        {
            Candidate.State.Warehouse.Remove(Cost.MaterialId);
        }
    }
    if (Offer.Building == EGirlSaviorCampBuilding::ExpeditionTable)
    {
        Candidate.State.CampBuildings.ExpeditionTableLevel = Offer.TargetLevel;
    }
    else
    {
        Candidate.State.CampBuildings.LivingShelterLevel = Offer.TargetLevel;
    }
    auto& Receipt = Candidate.State.CampConstructionPurchaseReceipts.Add_GetRef(Request);
    Receipt.ShownCost = Offer.Cost;
    return ValidateCampaignContent(*Camp.WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::CampConstructionPurchase, OutError)
        : FCommitResult::Rejected;
}

bool UGirlSaviorCampaignSaveSubsystem::TryGetBankedExperience(FGuid ExpectedCampaignId, int64& OutExperience) const
{
    const auto* State = GetCommittedCampaignState();
    if (!State || ExpectedCampaignId != GetCampaignId())
    {
        return false;
    }
    OutExperience = State->Progression.BankedExperience;
    return true;
}

bool UGirlSaviorCampaignSaveSubsystem::GetCommittedProgression(FGuid ExpectedCampaignId,
    FGirlSaviorCampaignProgression& OutProgression) const
{
    const auto* State = GetCommittedCampaignState();
    if (!State || ExpectedCampaignId != GetCampaignId())
    {
        return false;
    }
    OutProgression = State->Progression;
    return true;
}

FText UGirlSaviorCampaignSaveSubsystem::GetProgressionPurchaseBlockReason(const UGirlSaviorProgressionRules& Rules,
    EGirlSaviorProgressionUpgrade Upgrade, FName WeaponId) const
{
    const auto* State = GetCommittedCampaignState();
    if (!State || State->ResumeDestination != EGirlSaviorResumeDestination::Camp || State->PendingExpeditionResultRunId.IsValid())
    {
        return LOCTEXT("PurchaseCampaignUnavailable", "Покупки доступны в Лагере после закрытия итогов вылазки.");
    }
    if (HasUncertainWrite())
    {
        return LOCTEXT("PurchaseWriteUncertain", "Сначала проверьте предыдущую запись кампании.");
    }
    FText Error;
    if (!Rules.ValidatePurchaseCatalog(Error))
    {
        return Error;
    }
    if (Upgrade == EGirlSaviorProgressionUpgrade::WeaponDamage && !State->UnlockedWeaponIds.Contains(WeaponId))
    {
        return LOCTEXT("PurchaseWeaponLocked", "Сначала вынесите это оружие из вылазки.");
    }
    const bool bSupport = GirlSavior::Progression::IsSupportPurchase(Upgrade);
    if (bSupport && !State->Story.HasCompletedScene(GirlSavior::Story::LioraHandoverSceneId))
    {
        return LOCTEXT("PurchaseLioraRequestIncomplete", "Сначала передайте Лиоре медное кольцо.");
    }
    const int32 PriorRank = State->Progression.GetUpgradeRank(Upgrade, WeaponId);
    if (PriorRank >= (bSupport ? GirlSavior::Progression::MaximumSupportRank : 1))
    {
        return LOCTEXT("PurchaseRankCapped", "Куплен максимальный доступный ранг.");
    }
    const auto* Offer = Rules.FindPurchaseOffer(Upgrade, WeaponId, PriorRank);
    if (!Offer)
    {
        return LOCTEXT("PurchaseOfferUnavailable", "Это улучшение пока недоступно.");
    }
    if (Rules.ExperienceRules.ProjectHeroLevel(State->Progression.BankedExperience).Level < Offer->RequiredHeroLevel)
    {
        return FText::Format(LOCTEXT("PurchaseLevelLocked", "Требуется уровень героя {0}."), FText::AsNumber(Offer->RequiredHeroLevel));
    }
    for (const auto& Item : Offer->Cost)
    {
        if (State->Warehouse.FindRef(Item.MaterialId) < Item.Count)
        {
            return LOCTEXT("PurchaseInsufficientMaterials", "Не хватает материалов на складе.");
        }
    }
    return FText::GetEmpty();
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitProgressionPurchase(const UDataTable& WeaponTable,
    const UGirlSaviorProgressionRules& Rules, const FGirlSaviorProgressionPurchaseRequest& Request, FText& OutError)
{
    check(IsInGameThread());
    const auto* State = GetCommittedCampaignState();
    if (!State || Request.CampaignId != GetCampaignId())
    {
        OutError = LOCTEXT("CampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }
    if (!Request.IsValid())
    {
        OutError = LOCTEXT("PurchaseInvalidRequest", "Проверьте выбранное улучшение, текущий ранг и цену.");
        return FCommitResult::Rejected;
    }
    if (const auto* Receipt = State->ProgressionPurchaseReceipts.FindByPredicate([&Request](const auto& Entry)
        { return Entry.OperationId == Request.OperationId; }))
    {
        if (Receipt->HasSameIntent(Request))
        {
            OutError = FText::GetEmpty();
            return FCommitResult::AlreadyApplied;
        }
        OutError = LOCTEXT("PurchaseConflictingOperation", "Эта покупка уже подтверждена с другими параметрами.");
        return FCommitResult::Rejected;
    }
    if (StorageState->Pending.IsSet())
    {
        const auto& Pending = *StorageState->Pending;
        const auto* PendingPurchase = Pending.Kind == ECampaignWriteKind::ProgressionPurchase
            ? &Pending.Candidate.State.ProgressionPurchaseReceipts.Last() : nullptr;
        const bool bExactRetry = PendingPurchase && PendingPurchase->HasSameIntent(Request);
        if (PendingPurchase && PendingPurchase->OperationId == Request.OperationId && !bExactRetry)
        {
            OutError = LOCTEXT("PurchaseConflictingPending", "Эта покупка ожидает проверки с другими параметрами.");
            return FCommitResult::Rejected;
        }
        if (auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    OutError = GetProgressionPurchaseBlockReason(Rules, Request.Upgrade, Request.WeaponId);
    if (!OutError.IsEmpty())
    {
        return FCommitResult::Rejected;
    }
    if (State->Progression.GetUpgradeRank(Request.Upgrade, Request.WeaponId) != Request.ExpectedPriorRank)
    {
        OutError = LOCTEXT("PurchaseRankChanged", "Текущий ранг изменился. Проверьте предложение и повторите покупку.");
        return FCommitResult::Rejected;
    }
    const auto& Offer = *Rules.FindPurchaseOffer(Request.Upgrade, Request.WeaponId, Request.ExpectedPriorRank);
    if (!GirlSavior::Progression::ArePurchaseCostsEqual(Offer.Cost, Request.ShownCost))
    {
        OutError = LOCTEXT("PurchasePriceChanged", "Цена изменилась. Проверьте стоимость и повторите покупку.");
        return FCommitResult::Rejected;
    }

    FBank Candidate;
    Candidate.CampaignId = Request.CampaignId;
    Candidate.State = StorageState->GetCommitBase();
    for (const auto& Item : Offer.Cost)
    {
        int32& Count = Candidate.State.Warehouse.FindChecked(Item.MaterialId);
        Count -= Item.Count;
        if (Count == 0)
        {
            Candidate.State.Warehouse.Remove(Item.MaterialId);
        }
    }
    const int32 PurchasedRank = Request.ExpectedPriorRank + 1;
    switch (Request.Upgrade)
    {
    case EGirlSaviorProgressionUpgrade::MaximumHealth:
        Candidate.State.Progression.PassiveRanks.Add(EGirlSaviorHeroPassiveProgressionLine::MaximumHealth, PurchasedRank);
        break;
    case EGirlSaviorProgressionUpgrade::WeaponDamage:
        Candidate.State.Progression.WeaponRanks.FindOrAdd(Request.WeaponId).DamageRank = PurchasedRank;
        break;
    case EGirlSaviorProgressionUpgrade::LioraChainLightning:
        Candidate.State.Progression.LioraChainLightningRank = PurchasedRank;
        break;
    case EGirlSaviorProgressionUpgrade::LioraStaticTrace:
        Candidate.State.Progression.LioraStaticTraceRank = PurchasedRank;
        break;
    }
    Candidate.State.ProgressionPurchaseReceipts.Add(Request);
    return ValidateCampaignContent(WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::ProgressionPurchase, OutError)
        : FCommitResult::Rejected;
}

int64 UGirlSaviorCampaignSaveSubsystem::GetGeneration() const
{
    return GetCommittedCampaignState() ? StorageState->Committed->Generation : 0;
}

bool UGirlSaviorCampaignSaveSubsystem::HasUncertainWrite() const
{
    return StorageState && (StorageState->bReplacementNeedsMirror
        || (StorageState->Pending.IsSet() && StorageState->Pending->bOutcomeUncertain));
}

bool UGirlSaviorCampaignSaveSubsystem::VerifyPendingWrite(FText& OutError)
{
    check(IsInGameThread());
    if (StorageState && StorageState->Pending.IsSet() && StorageState->Pending->bOutcomeUncertain)
    {
        const FCommitResult Result = StorageState->ReconcilePendingWrite();
        if (Result == FCommitResult::Uncertain)
        {
            OutError = DescribeCommitFailure(Result);
            return false;
        }
        if (Result == FCommitResult::FailedUnchanged)
        {
            StorageState->Pending.Reset();
        }
    }
    if (StorageState && StorageState->bReplacementNeedsMirror)
    {
        return StorageState->FinishCampaignReplacement(OutError) == FCommitResult::Applied;
    }
    OutError = FText::GetEmpty();
    return true;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitWeaponLoadout(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, const FGirlSaviorWeaponLoadout& Draft, FText& OutError)
{
    check(IsInGameThread());
    if (!GetCommittedCampaignState() || ExpectedCampaignId != GetCampaignId())
    {
        OutError = LOCTEXT("CampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }

    if (StorageState->Pending.IsSet())
    {
        const auto& Pending = *StorageState->Pending;
        const bool bIsExactRetry = Pending.Kind == ECampaignWriteKind::WeaponLoadout
            && Draft == Pending.Candidate.State.ConfirmedLoadout;
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bIsExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    if (Draft == StorageState->Committed->State.ConfirmedLoadout)
    {
        OutError = FText::GetEmpty();
        return FCommitResult::NoChange;
    }
    if (StorageState->Committed->State.GetActiveExpeditionCheckpoint())
    {
        OutError = LOCTEXT("CheckpointBlocksLoadout", "Сначала завершите сохранённую вылазку.");
        return FCommitResult::Rejected;
    }

    FBank Candidate;
    Candidate.CampaignId = ExpectedCampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.ConfirmedLoadout = Draft;
    for (const FName WeaponId : {Draft.Slot1, Draft.Slot2, Draft.Slot3})
    {
        if (!WeaponId.IsNone() && !Candidate.State.UnlockedWeaponIds.Contains(WeaponId))
        {
            OutError = LOCTEXT("WeaponNotOwned", "Выбранное оружие ещё не открыто.");
            return FCommitResult::Rejected;
        }
    }
    return ValidateCampaignContent(WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::WeaponLoadout, OutError) : FCommitResult::Rejected;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryConfirmPreparation(const UGirlSaviorCampDefinition& Catalog,
    FGuid ExpectedCampaignId, int64 ExpectedGeneration, TConstArrayView<FName> SupportIds, FName MissionId,
    bool bSearchForLioraRing, FText& OutError, FName HuntTargetId)
{
    check(IsInGameThread());
    const auto* Committed = GetCommittedCampaignState();
    if (!Committed || ExpectedCampaignId != GetCampaignId() || ExpectedGeneration != GetGeneration())
    {
        OutError = LOCTEXT("PreparationCampaignChanged", "Кампания изменилась. Откройте подготовку заново.");
        return FCommitResult::Rejected;
    }

    FGirlSaviorExpeditionSpec Mission;
    if (!Catalog.WeaponTable || MissionId.IsNone())
    {
        OutError = LOCTEXT("PreparationUnavailable", "Подготовка к выбранной вылазке недоступна.");
        return FCommitResult::Rejected;
    }
    if (!Catalog.ResolveExpedition(MissionId, Mission, OutError))
    {
        return FCommitResult::Rejected;
    }
    if (Committed->GetActiveExpeditionCheckpoint() || Committed->Visits.PendingTransfer())
    {
        OutError = LOCTEXT("PreparationBlocked", "Сначала завершите текущую вылазку.");
        return FCommitResult::Rejected;
    }
    static_assert(FGirlSaviorCampaignState::ConfirmedSupportSlotCount == FGirlSaviorCampPreparation::SlotCount);
    if (SupportIds.Num() > FGirlSaviorCampaignState::ConfirmedSupportSlotCount)
    {
        OutError = LOCTEXT("PreparationSlotCount", "Слишком много слотов поддержки.");
        return FCommitResult::Rejected;
    }
    TSet<FName> RescuedHeroineIds;
    GetRescuedHeroineIds(ExpectedCampaignId, RescuedHeroineIds);
    TSet<FName> SelectedHeroineIds;
    for (const FName AbilityId : SupportIds)
    {
        if (AbilityId.IsNone())
        {
            continue;
        }
        const auto Offer = Catalog.FindOffer(AbilityId);
        if (!Offer.Ability || !Offer.Heroine || !RescuedHeroineIds.Contains(Offer.Heroine->HeroineId)
            || SelectedHeroineIds.Contains(Offer.Heroine->HeroineId))
        {
            OutError = LOCTEXT("PreparationSupportUnavailable", "Выберите разных доступных героинь.");
            return FCommitResult::Rejected;
        }
        SelectedHeroineIds.Add(Offer.Heroine->HeroineId);
    }

    const bool bGathering = Mission.Mode == EGirlSaviorExpeditionMode::ResourceGathering
        || Mission.Mode == EGirlSaviorExpeditionMode::WeaponSearch;
    if (bGathering && bSearchForLioraRing && !Committed->bSearchForLioraRing
        && (!GirlSavior::Story::CanSearchForLioraCopperRing(*Committed)
            || Committed->Visits.FindRequestReservation(GirlSavior::Story::LioraCopperRingId, nullptr).IsValid()))
    {
        OutError = LOCTEXT("PreparationRingUnavailable", "Просьба Лиоры сейчас недоступна.");
        return FCommitResult::Rejected;
    }
    const bool bConfirmedRingSearch = bGathering ? bSearchForLioraRing : Committed->bSearchForLioraRing;
    if (!HuntTargetId.IsNone() && (!Committed->UnlockedWeaponIds.Contains(HuntTargetId)
        || !HasValidWeaponRow(*Catalog.WeaponTable, HuntTargetId)))
    {
        OutError = LOCTEXT("PreparationHuntTargetUnavailable", "Выберите уже открытое оружие для награды охоты.");
        return FCommitResult::Rejected;
    }
    const FName ConfirmedHuntTargetId = HuntTargetId.IsNone() ? Committed->HuntTargetId : HuntTargetId;
    TArray<FName> ConfirmedSupportIds;
    ConfirmedSupportIds.Append(SupportIds.GetData(), SupportIds.Num());
    if (StorageState->Pending.IsSet())
    {
        const auto& Pending = *StorageState->Pending;
        const bool bIsExactRetry = Pending.Kind == ECampaignWriteKind::Preparation
            && Pending.PreparationMissionId == MissionId
            && Pending.Candidate.State.ConfirmedSupportIds == ConfirmedSupportIds
            && Pending.Candidate.State.bSearchForLioraRing == bConfirmedRingSearch
            && Pending.Candidate.State.HuntTargetId == ConfirmedHuntTargetId;
        if (const auto Result = StorageState->ResolvePendingForCommand(*Catalog.WeaponTable, bIsExactRetry, OutError);
            Result.IsSet())
        {
            return *Result;
        }
    }
    if (Committed->ConfirmedSupportIds == ConfirmedSupportIds && Committed->bSearchForLioraRing == bConfirmedRingSearch
        && Committed->HuntTargetId == ConfirmedHuntTargetId)
    {
        OutError = FText::GetEmpty();
        return FCommitResult::NoChange;
    }

    FBank Candidate;
    Candidate.CampaignId = ExpectedCampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.ConfirmedSupportIds = MoveTemp(ConfirmedSupportIds);
    Candidate.State.bSearchForLioraRing = bConfirmedRingSearch;
    Candidate.State.HuntTargetId = ConfirmedHuntTargetId;
    return ValidateCampaignContent(*Catalog.WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::Preparation, OutError, {}, nullptr, MissionId)
        : FCommitResult::Rejected;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitExpeditionCheckpoint(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, int64 ExpectedGeneration, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    FText& OutError, bool bCompletesExpeditionTeaching, const FGirlSaviorGeneratedDepartureGeometry* GeneratedDeparture)
{
    return CommitExpeditionCheckpoint(WeaponTable, ExpectedCampaignId, ExpectedGeneration, Checkpoint, nullptr,
        OutError, bCompletesExpeditionTeaching, GeneratedDeparture);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::CommitExpeditionCheckpoint(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, int64 ExpectedGeneration, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    const FGirlSaviorRescueObjectiveReceipt* RescueReceipt, FText& OutError, bool bCompletesExpeditionTeaching,
    const FGirlSaviorGeneratedDepartureGeometry* GeneratedDeparture, const FGirlSaviorVisitIntent* Visit)
{
    check(IsInGameThread());
    const auto* Committed = GetCommittedCampaignState();
    if (!Committed || ExpectedCampaignId != GetCampaignId() || !StorageState->AllowsExpeditionMission(Checkpoint.MissionId))
    {
        OutError = LOCTEXT("CampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }

    using FTrigger = EGirlSaviorExpeditionCheckpointTrigger;
    const bool bRescue = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue;
    const bool bResourceGathering = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering;
    const bool bReconnaissance = Checkpoint.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance;
    const bool bCompletingRescue = bRescue && Checkpoint.Trigger == FTrigger::ObjectiveCompleted;
    const bool bStarting = Checkpoint.Trigger == FTrigger::InitialLaunch;
    const bool bRuntimeRoute = Checkpoint.Route.IsRuntimeGenerated();
    if (!Checkpoint.IsStructurallyValid() || bCompletingRescue != (RescueReceipt != nullptr)
        || (bCompletesExpeditionTeaching && (!bRescue || StorageState->bFixedTestExpedition
            || Checkpoint.Trigger == FTrigger::InitialLaunch
            || (!Checkpoint.Route.Assembly.Catalog.IsNull() && !(bRuntimeRoute && Checkpoint.Route.Runtime.ProfileRevision >= 4))))
        || (bRuntimeRoute && bStarting && !GeneratedDeparture)
        || (GeneratedDeparture && (!bStarting || StorageState->bFixedTestExpedition
            || Checkpoint.Route.Assembly.Catalog.IsNull() || Checkpoint.Route.Assembly.bAuthoredFallback
            || !GeneratedDeparture->IsValid() || GeneratedDeparture->MissionId != Checkpoint.MissionId
            || (bRuntimeRoute && GeneratedDeparture->RegionId != Checkpoint.Route.Runtime.RegionId)
            || GeneratedDeparture->RunId != Checkpoint.RunId))
        || (RescueReceipt && !Checkpoint.MatchesRescueReceipt(*RescueReceipt)))
    {
        OutError = LOCTEXT("InvalidCheckpoint", "Не удалось подготовить контрольную точку вылазки.");
        return FCommitResult::Rejected;
    }

    const auto MatchesGeneratedDepartureIntent = [&](const FGirlSaviorCampaignState& State)
    {
        if (!bStarting)
        {
            return true;
        }
        const auto* Stored = State.LatestGeneratedDepartures.FindByPredicate([&Checkpoint](const auto& Entry)
        {
            return Entry.RunId == Checkpoint.RunId;
        });
        return GeneratedDeparture ? Stored && *Stored == *GeneratedDeparture : !Stored;
    };
    const auto* Current = Committed->GetActiveExpeditionCheckpoint();
    if (Visit ? (Committed->Visits.Active != Visit->Visit || Visit->OperationId != Checkpoint.OperationId
            || Visit->Visit.RunId != Checkpoint.RunId || bStarting || !Current
            || !Current->DepositedMaterials.OrderIndependentCompareEqual(Checkpoint.DepositedMaterials)
            || (!Checkpoint.Objective.bCompleted && Checkpoint.FrozenRescueChargeSeconds < Current->FrozenRescueChargeSeconds))
        : (!Committed->Visits.Receipts.IsEmpty() || Checkpoint.RecordVersion >= FGirlSaviorExpeditionCheckpoint::VisitRecordVersion))
    {
        OutError = LOCTEXT("WrongVisit", "Состояние похода изменилось.");
        return FCommitResult::Rejected;
    }
    if (Current && Current->OperationId == Checkpoint.OperationId)
    {
        if (Current->MatchesIntent(Checkpoint) && MatchesGeneratedDepartureIntent(*Committed) && (!bCompletesExpeditionTeaching
            || Committed->CompletedExpeditionTeachingMissionIds.Contains(Checkpoint.MissionId)))
        {
            OutError = FText::GetEmpty();
            return FCommitResult::AlreadyApplied;
        }
        OutError = LOCTEXT("ConflictingCheckpoint", "Для этой записи сохранена другая контрольная точка.");
        return FCommitResult::Rejected;
    }
    const bool bSearchingForRing = Checkpoint.Launch.PersonalRequestId == GirlSavior::Story::LioraCopperRingId
        && !Committed->Visits.HasDeliveredRequest(Checkpoint.RunId);
    const auto RingFind = bSearchingForRing ? GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Checkpoint.RunId)
        : FGirlSaviorRunFind{};
    const bool bHasRing = bSearchingForRing && Checkpoint.Loot.Bag.IndividualFinds.Contains(RingFind);
    const bool bCanStart = !Current && Committed->ResumeDestination == EGirlSaviorResumeDestination::Camp
        && !Committed->PendingExpeditionResultRunId.IsValid() && !FindExpeditionReceipt(*Committed, Checkpoint.RunId)
        && !StorageState->FindArchivedIntent(Checkpoint.RunId).IsSet() && !FindRescueObjective(*Committed, Checkpoint.RunId)
        && (!bRescue || !Committed->RescuedHeroineIds.Contains(Checkpoint.Objective.ObjectiveId))
        && (!bSearchingForRing || (!bHasRing && GirlSavior::Story::CanSearchForLioraCopperRing(*Committed)
            && !Committed->Visits.FindRequestReservation(Checkpoint.Launch.PersonalRequestId, Current).IsValid()))
        && (!bReconnaissance || ((StorageState->bFixedTestExpedition || Committed->CampBuildings.ExpeditionTableLevel == 2)
            && !Committed->UnlockedRegionIds.Contains(Checkpoint.Reconnaissance.TargetRegionId)));
    FGirlSaviorExpeditionCheckpointLaunch CurrentLaunch = Current ? Current->Launch : FGirlSaviorExpeditionCheckpointLaunch{};
    if (Current && Current->RecordVersion < 4 && Checkpoint.RecordVersion >= 4)
    {
        // Older checkpoints can supply missing launch identity from the admitted route on the first new capture.
        CurrentLaunch.RewardWeaponId = Checkpoint.Launch.RewardWeaponId;
        if (CurrentLaunch.MissionDefinition.IsNull()) { CurrentLaunch.MissionDefinition = Checkpoint.Launch.MissionDefinition; }
        if (CurrentLaunch.WeaponTable.IsNull()) { CurrentLaunch.WeaponTable = Checkpoint.Launch.WeaponTable; }
    }
    const bool bCanAdvance = Current && Current->DestinationMap == Checkpoint.DestinationMap
        && (!Visit || (Checkpoint.RecordVersion >= Current->RecordVersion
            && Checkpoint.Combat.Wave.NextGroupId >= Current->Combat.Wave.NextGroupId
            && Checkpoint.Combat.Wave.GroupsCommitted >= Current->Combat.Wave.GroupsCommitted
            && Checkpoint.Combat.Wave.GroupsRetired >= Current->Combat.Wave.GroupsRetired
            && Current->Combat.Wave.ServedIntroductionRoomIds.Difference(Checkpoint.Combat.Wave.ServedIntroductionRoomIds).IsEmpty()
            && Current->Upgrades.CheckedSourceIds.Difference(Checkpoint.Upgrades.CheckedSourceIds).IsEmpty()
            && !Current->Upgrades.AcquiredCardIds.ContainsByPredicate([&](FName Id)
                { return !Checkpoint.Upgrades.AcquiredCardIds.Contains(Id); })
            && !Current->Combat.DefeatedAuthoredSources.ContainsByPredicate([&](const auto& Old)
                { return !Checkpoint.Combat.DefeatedAuthoredSources.ContainsByPredicate([&](const auto& Row)
                    { return Row.RoomId == Old.RoomId && Row.SourceId == Old.SourceId && Row.Kind == Old.Kind; }); })
            && Algo::AllOf(Current->Loot.CombatByRoom, [&](const auto& Pair)
                { const auto* New = Checkpoint.Loot.CombatByRoom.Find(Pair.Key);
                  return New && New->CreditedOrdinaryKills >= Pair.Value.CreditedOrdinaryKills
                    && New->OrdinaryUnitsAwarded >= Pair.Value.OrdinaryUnitsAwarded; })))
        && Current->Route.Revision == Checkpoint.Route.Revision
        && Current->Route.BindingSignature == Checkpoint.Route.BindingSignature
        && Current->Route.MatchesFrozenRuntimeRoute(Checkpoint.Route)
        && Checkpoint.Route.PreservesRuntimeRouteProgressFrom(Current->Route)
        && PreservesRuntimeCampfireProgress(*Current, Checkpoint)
        && Current->TypeSnapshot == Checkpoint.TypeSnapshot
        && FGirlSaviorExpeditionCheckpointLaunch::StaticStruct()->CompareScriptStruct(&CurrentLaunch, &Checkpoint.Launch, 0)
        && MatchesActiveExpedition(*Current, Checkpoint.RunId, Checkpoint.MissionId, Checkpoint.RunType,
            Checkpoint.Objective, Checkpoint.Experience)
        && (!bResourceGathering || PreservesResourceGatheringProgress(*Current, Checkpoint))
        && (!bReconnaissance || PreservesReconnaissanceProgress(*Current, Checkpoint))
        && ((Checkpoint.Trigger == FTrigger::PersonalRequestItemCollected)
            == (bHasRing && !Current->Loot.Bag.IndividualFinds.Contains(RingFind)))
        && PreservesCheckpointLoot(Current->Loot, Checkpoint.Loot, RescueReceipt,
            bResourceGathering && !Current->Objective.bCompleted
                ? TConstArrayView<FGirlSaviorMaterialAward>(Checkpoint.ResourceGatheringObjectiveAwards)
                : TConstArrayView<FGirlSaviorMaterialAward>{})
        && ((Checkpoint.Trigger == FTrigger::ObjectiveCompleted) == (!Current->Objective.bCompleted && Checkpoint.Objective.bCompleted))
        && (!bCompletingRescue || Current->Trigger == FTrigger::BeforeRescueActivation
            || (Visit && Current->FrozenRescueChargeSeconds > 0. && GirlSavior::Visits::IsEarlyGateway(*Current)));
    if (ExpectedGeneration != GetGeneration() || Checkpoint.Experience.StartingExperience != Committed->Progression.BankedExperience
        || (bStarting ? !bCanStart : !bCanAdvance))
    {
        if (Visit && Current)
            UE_LOG(LogTemp, Warning, TEXT("Visit continuity rejected gen=%d binding=%d frozen=%d progress=%d loot=%d landmarks=%d"),
                ExpectedGeneration == GetGeneration(), Current->Route.BindingSignature == Checkpoint.Route.BindingSignature,
                Current->Route.MatchesFrozenRuntimeRoute(Checkpoint.Route), Checkpoint.Route.PreservesRuntimeRouteProgressFrom(Current->Route),
                PreservesCheckpointLoot(Current->Loot, Checkpoint.Loot, RescueReceipt, {}),
                !bReconnaissance || PreservesReconnaissanceProgress(*Current, Checkpoint));
        OutError = LOCTEXT("CheckpointRunChanged", "Кампания или состояние этой вылазки успели измениться.");
        return FCommitResult::Rejected;
    }

    const auto WriteKind = RescueReceipt ? ECampaignWriteKind::RescueObjective : ECampaignWriteKind::ExpeditionCheckpoint;
    if (StorageState->Pending.IsSet())
    {
        const auto& Pending = *StorageState->Pending;
        const auto* PendingCheckpoint = (Pending.Kind == ECampaignWriteKind::ExpeditionCheckpoint
            || Pending.Kind == ECampaignWriteKind::RescueObjective)
            ? Pending.Candidate.State.GetActiveExpeditionCheckpoint() : nullptr;
        const bool bSameOperation = PendingCheckpoint && PendingCheckpoint->OperationId == Checkpoint.OperationId;
        const bool bAddsLesson = bCompletesExpeditionTeaching
            && !Committed->CompletedExpeditionTeachingMissionIds.Contains(Checkpoint.MissionId);
        const bool bPendingAddsLesson = Pending.Candidate.State.CompletedExpeditionTeachingMissionIds.Contains(Checkpoint.MissionId)
            && !Committed->CompletedExpeditionTeachingMissionIds.Contains(Checkpoint.MissionId);
        if (bSameOperation && (Pending.Kind != WriteKind || !PendingCheckpoint->MatchesIntent(Checkpoint)
            || bAddsLesson != bPendingAddsLesson || !MatchesGeneratedDepartureIntent(Pending.Candidate.State)))
        {
            OutError = LOCTEXT("ConflictingPendingCheckpoint", "Для этой записи уже подготовлена другая контрольная точка.");
            return FCommitResult::Rejected;
        }
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bSameOperation, OutError); Result.IsSet())
        {
            return *Result;
        }
    }

    FBank Candidate;
    Candidate.CampaignId = ExpectedCampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.ResumeDestination = EGirlSaviorResumeDestination::Expedition;
    Candidate.State.bHasActiveExpeditionCheckpoint = true;
    Candidate.State.ActiveExpeditionCheckpoint = Checkpoint;
    if (Visit)
    {
        Candidate.State.Visits.CurrentHealth = Checkpoint.Hero.Health;
        Candidate.State.HeroHealthFraction = float(Checkpoint.Hero.Health / Checkpoint.Hero.MaximumHealth);
    }
    if (GeneratedDeparture)
    {
        auto& Departures = Candidate.State.LatestGeneratedDepartures;
        if (auto* Existing = Departures.FindByPredicate([GeneratedDeparture](const auto& Entry)
            { return Entry.MissionId == GeneratedDeparture->MissionId && Entry.RegionId == GeneratedDeparture->RegionId; }))
        {
            *Existing = *GeneratedDeparture;
        }
        else
        {
            if (Departures.Num() >= FGirlSaviorCampaignState::MaximumTrackedGeneratedDepartures)
            {
                OutError = LOCTEXT("GeneratedDepartureHistoryLimit", "Не удалось записать маршрут вылазки.");
                return FCommitResult::Rejected;
            }
            Departures.Add(*GeneratedDeparture);
        }
    }
    if (bCompletesExpeditionTeaching)
    {
        Candidate.State.CompletedExpeditionTeachingMissionIds.Add(Checkpoint.MissionId);
    }
    if (RescueReceipt)
    {
        Candidate.State.RescuedHeroineIds.Add(RescueReceipt->HeroineId);
        Candidate.State.RescueObjectiveReceipts.Add(*RescueReceipt);
    }
    return ValidateCampaignContent(WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), WriteKind, OutError) : FCommitResult::Rejected;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryResolveRescueObjective(FGuid CampaignId,
    const FGirlSaviorRescueObjectiveReceipt& Expected, FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError)
{
    check(IsInGameThread());
    OutReceipt = {};
    OutError = FText::GetEmpty();
    const auto* Committed = GetCommittedCampaignState();
    if (!Committed || CampaignId != GetCampaignId() || !Expected.RunId.IsValid()
        || Expected.MissionId.IsNone() || !StorageState->AllowsExpeditionMission(Expected.MissionId)
        || Expected.HeroineId.IsNone() || !Expected.HasCanonicalAwards())
    {
        OutError = LOCTEXT("InvalidRescueObjective", "Не удалось определить сохранение спасения героини.");
        return FCommitResult::Rejected;
    }

    const auto MatchCommitted = [&](const FGirlSaviorRescueObjectiveReceipt& Stored, FCommitResult Success)
    {
        if (Stored == Expected)
        {
            OutReceipt = Stored;
            return Success;
        }
        OutError = LOCTEXT("ConflictingRescueObjective", "Для этой вылазки записано другое спасение.");
        return FCommitResult::Rejected;
    };

    if (const auto* Stored = FindRescueObjective(*Committed, Expected.RunId))
    {
        return MatchCommitted(*Stored, FCommitResult::AlreadyApplied);
    }
    if (!StorageState->Pending.IsSet())
    {
        return FCommitResult::NoChange;
    }

    const auto& Pending = *StorageState->Pending;
    bool bExactRetry = false;
    if (Pending.Kind == ECampaignWriteKind::RescueObjective)
    {
        const auto& PendingReceipt = Pending.Candidate.State.RescueObjectiveReceipts.Last();
        bExactRetry = PendingReceipt == Expected;
        if (!bExactRetry && PendingReceipt.RunId == Expected.RunId)
        {
            OutError = LOCTEXT("ConflictingPendingRescueObjective", "Сохраняется другое спасение для этой вылазки.");
            return FCommitResult::Rejected;
        }
    }

    const FCommitResult Result = StorageState->ReconcilePendingWrite();
    if (Result == FCommitResult::FailedUnchanged)
    {
        StorageState->Pending.Reset();
        return FCommitResult::NoChange;
    }
    if (Result == FCommitResult::Applied)
    {
        if (bExactRetry)
        {
            if (const auto* Stored = FindRescueObjective(*GetCommittedCampaignState(), Expected.RunId))
            {
                return MatchCommitted(*Stored, FCommitResult::Applied);
            }
        }
        OutError = LOCTEXT("PreviousCommitApplied", "Предыдущая запись завершилась. Повторите действие с обновлёнными данными кампании.");
        return FCommitResult::Rejected;
    }
    OutError = DescribeCommitFailure(Result);
    return Result;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitRescueObjective(const UDataTable& WeaponTable,
    FGuid CampaignId, const FGirlSaviorRescueObjectiveReceipt& Expected,
    FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError)
{
    const FCommitResult Resolved = TryResolveRescueObjective(CampaignId, Expected, OutReceipt, OutError);
    if (Resolved != FCommitResult::NoChange)
    {
        return Resolved;
    }

    const auto* Committed = GetCommittedCampaignState();
    if (Committed->GetActiveExpeditionCheckpoint() || Committed->RescuedHeroineIds.Contains(Expected.HeroineId)
        || FindExpeditionReceipt(*Committed, Expected.RunId)
        || StorageState->FindArchivedIntent(Expected.RunId).IsSet())
    {
        OutError = LOCTEXT("RescueObjectiveUnavailable", "Эту героиню уже спасли или вылазка завершена.");
        return FCommitResult::Rejected;
    }

    FBank Candidate;
    Candidate.CampaignId = CampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.RescuedHeroineIds.Add(Expected.HeroineId);
    Candidate.State.RescueObjectiveReceipts.Add(Expected);
    if (!ValidateCampaignContent(WeaponTable, Candidate.State, OutError))
    {
        return FCommitResult::Rejected;
    }
    const FCommitResult Result = StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::RescueObjective, OutError);
    if (Result == FCommitResult::Applied)
    {
        OutReceipt = GetCommittedCampaignState()->RescueObjectiveReceipts.Last();
    }
    return Result;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitRescueObjective(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, int64 ExpectedGeneration, const FGirlSaviorRescueObjectiveReceipt& Expected,
    const FGirlSaviorExpeditionCheckpoint& CompletedCheckpoint, FGirlSaviorRescueObjectiveReceipt& OutReceipt,
    FText& OutError)
{
    OutReceipt = {};
    if (const auto* State = GetCommittedCampaignState(); State && ExpectedCampaignId == GetCampaignId())
    {
        const auto* Active = State->GetActiveExpeditionCheckpoint();
        const auto* Stored = FindRescueObjective(*State, Expected.RunId);
        if (Stored && (!Active || Active->OperationId != CompletedCheckpoint.OperationId)
            && CompletedCheckpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted
            && CompletedCheckpoint.IsStructurallyValid() && CompletedCheckpoint.MatchesRescueReceipt(Expected))
        {
            // Confirm the permanent award without replaying the checkpoint that originally carried it.
            if (*Stored == Expected)
            {
                OutReceipt = *Stored;
                OutError = FText::GetEmpty();
                return FCommitResult::AlreadyApplied;
            }
            OutError = LOCTEXT("ConflictingRescueObjective", "Для этой вылазки записано другое спасение.");
            return FCommitResult::Rejected;
        }
    }
    const auto Result = CommitExpeditionCheckpoint(WeaponTable, ExpectedCampaignId, ExpectedGeneration,
        CompletedCheckpoint, &Expected, OutError);
    if (Result == FCommitResult::Applied || Result == FCommitResult::AlreadyApplied)
    {
        OutReceipt = *FindRescueObjective(*GetCommittedCampaignState(), Expected.RunId);
    }
    return Result;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitHeroineRescues(const UDataTable& WeaponTable,
    FGuid CampaignId, TConstArrayView<FName> HeroineIds, FText& OutError)
{
    const auto* CampaignState = GetCommittedCampaignState();
    if (HeroineIds.IsEmpty() || HeroineIds.Contains(NAME_None) || !CampaignId.IsValid()
        || CampaignId != GetCampaignId() || !CampaignState)
    {
        OutError = LOCTEXT("RescueCampaignUnavailable", "Не удалось сохранить спасение героини.");
        return FCommitResult::Rejected;
    }

    TArray<FName> RescuedHeroineIds = CampaignState->RescuedHeroineIds;
    for (const FName HeroineId : HeroineIds)
    {
        RescuedHeroineIds.AddUnique(HeroineId);
    }
    if (CampaignState->GetActiveExpeditionCheckpoint() && RescuedHeroineIds != CampaignState->RescuedHeroineIds)
    {
        OutError = LOCTEXT("CheckpointBlocksRoster", "Спасение должно быть записано вместе с контрольной точкой вылазки.");
        return FCommitResult::Rejected;
    }
    if (StorageState->Pending)
    {
        const auto& Pending = *StorageState->Pending;
        const bool bExactRetry = Pending.Kind == ECampaignWriteKind::HeroineRosterGrant
            && Pending.Candidate.State.RescuedHeroineIds == RescuedHeroineIds;
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    if (StorageState->Committed->State.RescuedHeroineIds == RescuedHeroineIds)
    {
        OutError = FText::GetEmpty();
        return FCommitResult::AlreadyApplied;
    }
    FBank Candidate;
    Candidate.CampaignId = CampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.RescuedHeroineIds = MoveTemp(RescuedHeroineIds);
    return StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::HeroineRosterGrant, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitLegacyExtractedWeapon(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, FGuid RunId, FName MissionId, FName WeaponId, FText& OutError)
{
    if (WeaponId.IsNone())
    {
        OutError = LOCTEXT("InvalidExtraction", "Не удалось определить вылазку или вынесенное оружие.");
        return FCommitResult::Rejected;
    }
    FGirlSaviorExpeditionReceipt Settlement;
    Settlement.RunId = RunId;
    Settlement.MissionId = MissionId;
    Settlement.ExtractedWeaponId = WeaponId;
    return TryCommitLegacyExpeditionCredits(WeaponTable, ExpectedCampaignId, Settlement, {}, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitLegacyExpeditionCredits(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, const FGirlSaviorExpeditionReceipt& Settlement, const TSet<FName>& KnownResourceIds,
    FText& OutError)
{
    check(IsInGameThread());
    const auto* CommittedState = GetCommittedCampaignState();
    if (!CommittedState || ExpectedCampaignId != GetCampaignId())
    {
        OutError = LOCTEXT("CampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }
    if (CommittedState->Visits.HasRun(Settlement.RunId) || Settlement.bHasFullReport || !Settlement.RunId.IsValid() || Settlement.MissionId.IsNone()
        || !StorageState->AllowsExpeditionMission(Settlement.MissionId)
        || (Settlement.Outcome != EGirlSaviorExpeditionOutcome::Extracted
            && Settlement.Outcome != EGirlSaviorExpeditionOutcome::Defeated))
    {
        OutError = LOCTEXT("InvalidSettlement", "Не удалось определить вылазку или её исход.");
        return FCommitResult::Rejected;
    }

    const auto* Receipt = FindExpeditionReceipt(*CommittedState, Settlement.RunId);
    if (Receipt)
    {
        if (EqualExpeditionSettlements(*Receipt, Settlement))
        {
            OutError = FText::GetEmpty();
            return FCommitResult::AlreadyApplied;
        }
        OutError = LOCTEXT("ConflictingExtraction", "Для этой вылазки уже сохранён другой результат.");
        return FCommitResult::Rejected;
    }

    if (const auto Archived = StorageState->FindArchivedIntent(Settlement.RunId); Archived.IsSet())
    {
        if (Archived->Kind == GirlSavior::CampaignStorage::EHistoryKind::LegacyCredits
            && Archived->Digest == GirlSavior::CampaignStorage::HashLegacyCreditsV1(Settlement))
        {
            OutError = FText::GetEmpty();
            return FCommitResult::AlreadyApplied;
        }
        OutError = LOCTEXT("ConflictingExtraction", "Для этой вылазки уже сохранён другой результат.");
        return FCommitResult::Rejected;
    }

    if (StorageState->Pending.IsSet())
    {
        const auto& Pending = *StorageState->Pending;
        const auto* PendingReceipt = Pending.Kind == ECampaignWriteKind::ExpeditionSettlement
            ? &Pending.Candidate.State.ExpeditionReceipts.Last() : nullptr;
        const bool bIsExactRetry = PendingReceipt && EqualExpeditionSettlements(*PendingReceipt, Settlement);
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bIsExactRetry, OutError,
            KnownResourceIds); Result.IsSet())
        {
            return *Result;
        }
    }

    if (CommittedState->GetActiveExpeditionCheckpoint() || FindRescueObjective(*CommittedState, Settlement.RunId))
    {
        OutError = LOCTEXT("RescueRequiresFullReport", "Для вылазки со спасением героини нужен полный отчёт.");
        return FCommitResult::Rejected;
    }
    if (CommittedState->PendingExpeditionResultRunId.IsValid())
    {
        OutError = LOCTEXT("UnreadExpeditionResult", "Сначала закройте предыдущие итоги вылазки.");
        return FCommitResult::Rejected;
    }
    if (!ValidateExpeditionRewards(WeaponTable, Settlement, KnownResourceIds, OutError))
    {
        return FCommitResult::Rejected;
    }
    FBank Candidate;
    Candidate.CampaignId = ExpectedCampaignId;
    Candidate.State = StorageState->GetCommitBase();
    for (const auto& Credit : Settlement.ResourceCredits)
    {
        int32& WarehouseCount = Candidate.State.Warehouse.FindOrAdd(Credit.Key);
        if (Credit.Value > MAX_int32 - WarehouseCount)
        {
            OutError = LOCTEXT("ExpeditionCreditOverflow", "Достигнут предел количества ресурса на складе.");
            return FCommitResult::Rejected;
        }
        WarehouseCount += Credit.Value;
    }
    if (!Settlement.ExtractedWeaponId.IsNone())
    {
        Candidate.State.UnlockedWeaponIds.AddUnique(Settlement.ExtractedWeaponId);
    }
    Candidate.State.ExpeditionReceipts.Add(Settlement);
    return ValidateCampaignContent(WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::ExpeditionSettlement, OutError)
        : FCommitResult::Rejected;
}

const FGirlSaviorExpeditionReceipt* UGirlSaviorCampaignSaveSubsystem::GetPendingExpeditionResult() const
{
    const auto* State = GetCommittedCampaignState();
    return State && State->PendingExpeditionResultRunId.IsValid()
        ? FindExpeditionReceipt(*State, State->PendingExpeditionResultRunId) : nullptr;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitExpeditionResult(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, const FGirlSaviorExpeditionSettlementRequest& Request,
    const TSet<FName>& KnownResourceIds, FText& OutError)
{
    return CommitTerminalResult(WeaponTable, ExpectedCampaignId, Request, KnownResourceIds, OutError, nullptr);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TrySettleVisit(const UDataTable& Table,
    const FGirlSaviorVisitIntent& Intent, const FGirlSaviorExpeditionSettlementRequest& Request,
    const TSet<FName>& KnownMaterials, FText& Error, const FGirlSaviorVisitTerminalSnapshot* Live)
{
    return CommitTerminalResult(Table, Intent.CampaignId, Request, KnownMaterials, Error, &Intent, Live);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::CommitTerminalResult(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, const FGirlSaviorExpeditionSettlementRequest& Request,
    const TSet<FName>& KnownResourceIds, FText& OutError, const FGirlSaviorVisitIntent* Visit,
    const FGirlSaviorVisitTerminalSnapshot* Live)
{
    check(IsInGameThread());
    const auto* CommittedState = GetCommittedCampaignState();
    if (!CommittedState || ExpectedCampaignId != GetCampaignId() || !StorageState->AllowsExpeditionMission(Request.MissionId))
    {
        OutError = LOCTEXT("CampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }

    const auto& Visits = CommittedState->Visits;
    const auto* Settled = Visit ? Visits.FindReceipt(Request.RunId, Visit->Visit.Number, EGirlSaviorVisitEvent::Settle) : nullptr;
    if ((!Visit && !Visits.Receipts.IsEmpty()) || (Visit && (Visit->Visit.RunId != Request.RunId
        || !Visit->OperationId.IsValid() || (Settled ? (Settled->OperationId != Visit->OperationId || Settled->Visit != Visit->Visit
                || Visit->ExpectedGeneration != Settled->Generation - 1)
            : (Visits.Active != Visit->Visit || Visit->ExpectedGeneration != GetGeneration()
                || (Request.Ending == EGirlSaviorExpeditionEnding::EarlyExit && !Request.Objective.bCompleted))))))
    {
        OutError = LOCTEXT("WrongTerminalVisit", "Нельзя закрыть другой визит.");
        return FCommitResult::Rejected;
    }
    FGirlSaviorExpeditionSettlementRequest CanonicalRequest = Request;
    if (CanonicalRequest.Ending == EGirlSaviorExpeditionEnding::Defeated && CanonicalRequest.DeathCause.IsEmpty())
    {
        CanonicalRequest.DeathCause = LOCTEXT("UnknownLethalHit", "Смертельное попадание");
    }
    FString LiveIntentDigest;
    if (Live)
    {
        const auto& Loot = Live->Loot;
        const auto& Experience = Live->Experience;
        const auto& Bag = Loot.Bag;
        if (Loot.RunId != Request.RunId || Loot.MissionId != Request.MissionId || Live->Objective != Request.Objective
            || Experience.bHasExperience != Request.Experience.bHasExperience
            || Experience.StartingExperience != Request.Experience.StartingExperience
            || Experience.Rules != Request.Experience.Rules
            || Experience.EarnedExperience.EnemyExperience != Request.Experience.EarnedExperience.EnemyExperience
            || Experience.EarnedExperience.ObjectiveExperience != Request.Experience.EarnedExperience.ObjectiveExperience
            || !FMath::IsFinite(Live->Health) || !FMath::IsFinite(Live->MaximumHealth)
            || Live->MaximumHealth <= 0. || Live->Health < 0. || Live->Health > Live->MaximumHealth
            || ((Live->Health == 0.) != (Request.Ending == EGirlSaviorExpeditionEnding::Defeated))
            || Request.BagRows.Num() != Bag.MaterialCounts.Num() + Bag.IndividualFinds.Num()
            || Request.BagRows.ContainsByPredicate([&Bag](const auto& Row)
            {
                return Row.MaterialId.IsNone() ? !Bag.IndividualFinds.Contains(Row.Find)
                    : Bag.MaterialCounts.FindRef(Row.MaterialId) != Row.OriginalCount;
            }))
        {
            OutError = LOCTEXT("InvalidLiveVisit", "Не удалось подтвердить итоговое состояние похода.");
            return FCommitResult::Rejected;
        }
        TArray<uint8> Bytes;
        FMemoryWriter Writer(Bytes);
        FString RequestDigest = LexToString(GirlSavior::CampaignStorage::HashExpeditionIntent(CanonicalRequest));
        double Health = Live->Health;
        double MaximumHealth = Live->MaximumHealth;
        Writer << RequestDigest << Health << MaximumHealth;
        LiveIntentDigest = FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString();
        if (Settled && Settled->Digest != LiveIntentDigest)
        {
            OutError = LOCTEXT("ConflictingLiveVisit", "Для этого визита уже сохранён другой итог.");
            return FCommitResult::Rejected;
        }
    }
    if (const auto* Existing = FindExpeditionReceipt(*CommittedState, Request.RunId))
    {
        if (Existing->bHasFullReport
            && GirlSavior::CampaignStorage::HaveSameExpeditionIntent(Existing->Report.Request, CanonicalRequest))
        {
            OutError = FText::GetEmpty();
            return FCommitResult::AlreadyApplied;
        }
        OutError = LOCTEXT("ConflictingExtraction", "Для этой вылазки уже сохранён другой результат.");
        return FCommitResult::Rejected;
    }
    if (const auto Archived = StorageState->FindArchivedIntent(Request.RunId); Archived.IsSet())
    {
        if (Archived->Kind == GirlSavior::CampaignStorage::EHistoryKind::FullResult
            && Archived->Digest == GirlSavior::CampaignStorage::HashExpeditionIntent(CanonicalRequest))
        {
            OutError = FText::GetEmpty();
            return FCommitResult::AlreadyApplied;
        }
        OutError = LOCTEXT("ConflictingExtraction", "Для этой вылазки уже сохранён другой результат.");
        return FCommitResult::Rejected;
    }
    if (StorageState->Pending.IsSet())
    {
        const auto& Pending = *StorageState->Pending;
        if (Visit)
        {
            const auto* PendingEvent = Pending.Candidate.State.Visits.FindReceipt(Request.RunId, Visit->Visit.Number,
                EGirlSaviorVisitEvent::Settle);
            const auto* Active = CommittedState->GetActiveExpeditionCheckpoint();
            const FString Digest = Live ? LiveIntentDigest : Active ? GirlSavior::Visits::CheckpointDigest(*Active) : FString();
            if (Pending.Kind != ECampaignWriteKind::ExpeditionResult || !PendingEvent
                || PendingEvent->OperationId != Visit->OperationId || PendingEvent->Visit != Visit->Visit
                || PendingEvent->Digest != Digest
                || !GirlSavior::CampaignStorage::HaveSameExpeditionIntent(
                    Pending.Candidate.State.ExpeditionReceipts.Last().Report.Request, CanonicalRequest))
            {
                OutError = LOCTEXT("ConflictingPendingVisit", "Для этого визита уже проверяется другой итог.");
                return FCommitResult::Rejected;
            }
        }
        const bool bIsExactRetry = Pending.Kind == ECampaignWriteKind::ExpeditionResult
            && GirlSavior::CampaignStorage::HaveSameExpeditionIntent(
                Pending.Candidate.State.ExpeditionReceipts.Last().Report.Request, CanonicalRequest);
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bIsExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    CommittedState = GetCommittedCampaignState();
    const auto* Checkpoint = CommittedState->GetActiveExpeditionCheckpoint();
    const bool bResourceGathering = Request.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering;
    if (Visit && !Live)
    {
        if (!Checkpoint || Checkpoint->Objective != Request.Objective
            || Request.Experience.EarnedExperience.EnemyExperience != Checkpoint->Experience.EarnedExperience.EnemyExperience
            || Request.Experience.EarnedExperience.ObjectiveExperience != Checkpoint->Experience.EarnedExperience.ObjectiveExperience
            || Request.BagRows.Num() != Checkpoint->Loot.Bag.MaterialCounts.Num() + Checkpoint->Loot.Bag.IndividualFinds.Num()
            || Request.BagRows.ContainsByPredicate([&](const auto& Item)
            {
                return Item.MaterialId.IsNone() ? !Checkpoint->Loot.Bag.IndividualFinds.Contains(Item.Find)
                    : Checkpoint->Loot.Bag.MaterialCounts.FindRef(Item.MaterialId) != Item.OriginalCount;
            }))
        {
            OutError = LOCTEXT("UnverifiedVisitResult", "Сначала сохраните итоговое состояние похода.");
            return FCommitResult::Rejected;
        }
    }
    const bool bReconnaissance = Request.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance;
    if ((Checkpoint && !MatchesActiveExpedition(*Checkpoint, Request.RunId, Request.MissionId, Request.RunType,
            Request.Objective, Request.Experience))
        || (Visit && !Checkpoint)
        || (Live && Checkpoint && !PreservesCheckpointLoot(Checkpoint->Loot, Live->Loot, nullptr, {}))
        || (bResourceGathering && (!Checkpoint || Checkpoint->Objective.bCompleted != Request.Objective.bCompleted))
        || (bReconnaissance && (!Checkpoint || Checkpoint->Objective != Request.Objective
            || CommittedState->UnlockedRegionIds.Contains(Checkpoint->Reconnaissance.TargetRegionId))))
    {
        OutError = LOCTEXT("CheckpointResultMismatch", "Итоги не совпадают с сохранённой вылазкой.");
        return FCommitResult::Rejected;
    }
    const bool bRescue = Request.RunType == EGirlSaviorExpeditionResultRunType::HeroineRescue;
    const auto* Rescue = FindRescueObjective(*CommittedState, Request.RunId);
    if ((Rescue && (!bRescue || Request.Objective.Kind != EGirlSaviorExpeditionObjectiveKind::HeroineRescue
            || Rescue->MissionId != Request.MissionId || Rescue->HeroineId != Request.Objective.ObjectiveId))
        || (bRescue && Request.Objective.bCompleted != (Rescue != nullptr)))
    {
        OutError = LOCTEXT("RescueResultMismatch", "Итоги вылазки не совпадают с сохранённым спасением героини.");
        return FCommitResult::Rejected;
    }
    if (CommittedState->PendingExpeditionResultRunId.IsValid())
    {
        OutError = LOCTEXT("UnreadExpeditionResult", "Сначала закройте предыдущие итоги вылазки.");
        return FCommitResult::Rejected;
    }
    if (!GirlSavior::CampaignStorage::IsValidExpeditionSettlementRequest(CanonicalRequest))
    {
        OutError = LOCTEXT("InvalidSettlement", "Не удалось определить вылазку или её исход.");
        return FCommitResult::Rejected;
    }
    if (Checkpoint && !SettlementContainsCheckpointBag(CanonicalRequest, *Checkpoint))
    {
        OutError = LOCTEXT("CheckpointResultMissingLoot", "В итогах вылазки отсутствует сохранённая добыча.");
        return FCommitResult::Rejected;
    }

    int64 FinalExperience = CommittedState->Progression.BankedExperience;
    const auto& Experience = CanonicalRequest.Experience;
    if (Experience.bHasExperience && (Experience.StartingExperience != FinalExperience
        || !Experience.TryGetFinalExperience(CanonicalRequest.Objective.bCompleted, FinalExperience)))
    {
        OutError = LOCTEXT("ExpeditionExperienceMismatch", "Опыт вылазки не совпадает с текущим прогрессом кампании.");
        return FCommitResult::Rejected;
    }

    FBank Candidate;
    Candidate.CampaignId = ExpectedCampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.Progression.BankedExperience = FinalExperience;
    auto& Story = Candidate.State.Story;
    if (Checkpoint && CanonicalRequest.Objective.bCompleted && !Story.LioraClosenessQualifyingRunId.IsValid()
        && Story.HasCompletedScene(GirlSavior::Story::LioraTrustSceneId))
    {
        Story.LioraClosenessQualifyingRunId = CanonicalRequest.RunId;
    }
    auto& Receipt = Candidate.State.ExpeditionReceipts.AddDefaulted_GetRef();
    Receipt.RunId = Request.RunId;
    Receipt.MissionId = Request.MissionId;
    Receipt.Outcome = Request.Ending == EGirlSaviorExpeditionEnding::Defeated
        ? EGirlSaviorExpeditionOutcome::Defeated : EGirlSaviorExpeditionOutcome::Extracted;
    Receipt.bHasFullReport = true;
    Receipt.Report.Request = MoveTemp(CanonicalRequest);
    const auto& ReportExperience = Receipt.Report.Request.Experience;
    if (ReportExperience.bHasExperience)
    {
        const int64* FirstVisitXP = Visit ? CommittedState->OpenRunStartingExperience.Find(Request.RunId) : nullptr;
        if (FirstVisitXP)
        {
            Receipt.Report.FirstVisitStartingExperience = *FirstVisitXP;
            Candidate.State.OpenRunStartingExperience.Remove(Request.RunId);
        }
        Receipt.Report.LevelBefore = ReportExperience.Rules.ProjectHeroLevel(
            FirstVisitXP ? *FirstVisitXP : ReportExperience.StartingExperience);
        Receipt.Report.LevelAfter = ReportExperience.Rules.ProjectHeroLevel(FinalExperience);
    }
    if (Visit)
    {
        TArray<FName> MaterialIds;
        Checkpoint->DepositedMaterials.GetKeys(MaterialIds);
        MaterialIds.Sort(FNameLexicalLess());
        for (const FName MaterialId : MaterialIds)
        {
            auto& Deposit = Receipt.Report.PriorDeposits.AddDefaulted_GetRef();
            Deposit.MaterialId = MaterialId;
            Deposit.OriginalCount = Checkpoint->DepositedMaterials.FindChecked(MaterialId);
            const auto* Material = Live && Live->MaterialTable
                ? Live->MaterialTable->FindRow<FGirlSaviorMaterialRow>(MaterialId, TEXT("Terminal deposit label"), false) : nullptr;
            const auto* TerminalRow = Request.BagRows.FindByPredicate([MaterialId](const auto& Row)
                { return Row.MaterialId == MaterialId; });
            Deposit.DisplayName = Material && !Material->DisplayName.IsEmpty() ? Material->DisplayName
                : TerminalRow && !TerminalRow->DisplayName.IsEmpty() ? TerminalRow->DisplayName : FText::FromName(MaterialId);
        }
        for (const auto& Event : Visits.Receipts)
        {
            if (Event.Event == EGirlSaviorVisitEvent::Suspend && Event.Visit.RunId == Request.RunId)
            {
                if (Event.EnemyExperience > MAX_int64 - Receipt.Report.PriorEnemyExperience)
                {
                    return FCommitResult::Rejected;
                }
                Receipt.Report.PriorEnemyExperience += Event.EnemyExperience;
            }
        }
    }
    Receipt.Report.RowResults.Reserve(Request.BagRows.Num());
    for (const auto& Row : Request.BagRows)
    {
        const auto& Result = Receipt.Report.RowResults.Add_GetRef(CalculateExpeditionSettlementRow(Row, Request.Ending));
        if (!Row.MaterialId.IsNone())
        {
            if (Row.MaterialId == GirlSavior::Story::LioraCopperRingId || !KnownResourceIds.Contains(Row.MaterialId))
            {
                OutError = LOCTEXT("InvalidExpeditionCredit", "В итогах вылазки указан неизвестный ресурс или неверное количество.");
                return FCommitResult::Rejected;
            }
            if (Result.AwardedCount > 0)
            {
                int32& WarehouseCount = Candidate.State.Warehouse.FindOrAdd(Row.MaterialId);
                if (Result.AwardedCount > MAX_int32 - WarehouseCount)
                {
                    OutError = LOCTEXT("ExpeditionCreditOverflow", "Достигнут предел количества ресурса на складе.");
                    return FCommitResult::Rejected;
                }
                WarehouseCount += Result.AwardedCount;
                Receipt.ResourceCredits.Add(Row.MaterialId, Result.AwardedCount);
            }
            continue;
        }

        if (Row.Find.FindKind == EGirlSaviorRunFindKind::RegionMap)
        {
            if (!Checkpoint || Row.Find != Checkpoint->Reconnaissance.MakeRegionMapFind(Request.RunId))
            {
                OutError = LOCTEXT("InvalidRegionMap", "Карта региона не совпадает с сохранённой вылазкой.");
                return FCommitResult::Rejected;
            }
            if (Result.bFindDelivered)
            {
                Candidate.State.UnlockedRegionIds.Add(Row.Find.DefinitionId);
                Candidate.State.UnlockedRegionIds.Sort(FNameLexicalLess());
                Receipt.Report.NewlyUnlockedRegionId = Row.Find.DefinitionId;
            }
            continue;
        }

        if (Row.Find.FindKind == EGirlSaviorRunFindKind::RequestItem)
        {
            using namespace GirlSavior::Story;
            if (!Checkpoint || Checkpoint->Launch.PersonalRequestId != LioraCopperRingId
                || Row.Find != GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Request.RunId)
                || !Checkpoint->Loot.Bag.IndividualFinds.Contains(Row.Find)
                || Visits.HasDeliveredRequest(Request.RunId)
                || !CanSearchForLioraCopperRing(*CommittedState))
            {
                OutError = LOCTEXT("InvalidRequestItem", "Находка для личной просьбы не совпадает с сохранённой вылазкой.");
                return FCommitResult::Rejected;
            }
            if (Result.bFindDelivered)
            {
                Candidate.State.Warehouse.Add(LioraCopperRingId, 1);
            }
            continue;
        }

        if (!HasValidWeaponRow(WeaponTable, Row.Find.DefinitionId)
            || (Visit && (!Request.Objective.bCompleted || Checkpoint->Launch.RewardWeaponId != Row.Find.DefinitionId
                || (Checkpoint->Combat.bHasRuntimeState && !Checkpoint->Route.Sources.ContainsByPredicate([&Row](const auto& Source)
                {
                    return Source.Kind == TEXT("WeaponPickup") && Source.SourceId == Row.Find.SourceId;
                })))))
        {
            OutError = LOCTEXT("InvalidExtractedWeapon", "Награда вылазки недоступна в каталоге оружия.");
            return FCommitResult::Rejected;
        }
        if (Result.bFindDelivered)
        {
            Receipt.ExtractedWeaponId = Row.Find.DefinitionId;
            if (!Candidate.State.UnlockedWeaponIds.Contains(Row.Find.DefinitionId))
            {
                Candidate.State.UnlockedWeaponIds.Add(Row.Find.DefinitionId);
                Receipt.Report.NewlyUnlockedWeaponId = Row.Find.DefinitionId;
            }
        }
    }
    Candidate.State.ResumeDestination = EGirlSaviorResumeDestination::Camp;
    Candidate.State.bHasActiveExpeditionCheckpoint = false;
    Candidate.State.ActiveExpeditionCheckpoint = {};
    Candidate.State.PendingExpeditionResultRunId = Request.RunId;
    if (Visit)
    {
        auto& Book = Candidate.State.Visits;
        auto& Event = Book.Receipts.AddDefaulted_GetRef();
        Event.Event = EGirlSaviorVisitEvent::Settle;
        Event.Visit = Visit->Visit;
        Event.OperationId = Visit->OperationId;
        Event.Generation = GetGeneration() + 1;
        Event.RouteDigest = GirlSavior::Visits::VisitRouteDigest(*Checkpoint, Book);
        Event.Digest = Live ? LiveIntentDigest : GirlSavior::Visits::CheckpointDigest(*Checkpoint);
        Event.MissionLabel = Request.MissionName.ToString();
        Book.CampApproach = Visit->Visit.Door.DoorId;
        Book.Active = {};
        if (Request.Ending == EGirlSaviorExpeditionEnding::Defeated)
        {
            Book.CurrentHealth = 0.;
            Candidate.State.HeroHealthFraction = 1.f;
        }
        else if (Live)
        {
            Book.CurrentHealth = Live->Health;
            Candidate.State.HeroHealthFraction = float(Live->Health / Live->MaximumHealth);
        }
    }
    return ValidateCampaignContent(WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::ExpeditionResult, OutError)
        : FCommitResult::Rejected;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryAcknowledgeExpeditionResult(const UDataTable& WeaponTable,
    FGuid ExpectedCampaignId, FGuid ExpectedRunId, FText& OutError)
{
    check(IsInGameThread());
    const auto* CommittedState = GetCommittedCampaignState();
    if (!CommittedState || ExpectedCampaignId != GetCampaignId())
    {
        OutError = LOCTEXT("CampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }
    const auto* Latest = FindLatestFullReceipt(*CommittedState);
    if (!Latest || Latest->RunId != ExpectedRunId)
    {
        OutError = LOCTEXT("ResultChanged", "Итоги вылазки успели измениться.");
        return FCommitResult::Rejected;
    }
    if (!CommittedState->PendingExpeditionResultRunId.IsValid())
    {
        OutError = FText::GetEmpty();
        return FCommitResult::AlreadyApplied;
    }
    if (StorageState->Pending.IsSet())
    {
        const auto& Pending = *StorageState->Pending;
        const bool bIsExactRetry = Pending.Kind == ECampaignWriteKind::AcknowledgeExpeditionResult
            && Pending.AcknowledgedRunId == ExpectedRunId;
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bIsExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    FBank Candidate;
    Candidate.CampaignId = ExpectedCampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.PendingExpeditionResultRunId.Invalidate();
    return ValidateCampaignContent(WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::AcknowledgeExpeditionResult, OutError, ExpectedRunId)
        : FCommitResult::Rejected;
}

#if WITH_DEV_AUTOMATION_TESTS
bool UGirlSaviorCampaignSaveSubsystem::SetRescuedHeroineIdsForTests(
    FGuid ExpectedCampaignId, TSet<FName> HeroineIds)
{
    if (!ExpectedCampaignId.IsValid() || ExpectedCampaignId != GetCampaignId() || !StorageState->bIsolatedNamespace)
    {
        return false;
    }
    SupportFixtureCampaignId = ExpectedCampaignId;
    SupportFixtureHeroineIds = MoveTemp(HeroineIds);
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS || UE_BUILD_DEVELOPMENT
void UGirlSaviorCampaignSaveSubsystem::LoseNextVisitReadbackForTest()
{
    if (StorageState && UsesIsolatedCampaignStorage()) { StorageState->bLoseVisitReadback = true; }
}

bool UGirlSaviorCampaignSaveSubsystem::SetBankWriteFailureForTests(FGuid ExpectedCampaignId, bool bFail)
{
    if (!ExpectedCampaignId.IsValid() || ExpectedCampaignId != GetCampaignId() || !StorageState->bIsolatedNamespace)
    {
        return false;
    }
    StorageState->bFailBankWriteForTest = bFail;
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
void UGirlSaviorCampaignSaveSubsystem::SetStorageForTests(TUniquePtr<IGirlSaviorCampaignSlotStorage> InStorage,
    const FGuid& Namespace, bool bPlaytest)
{
    check(IsInGameThread() && !StorageState && InStorage && Namespace.IsValid());
    StorageState.Reset(new FGirlSaviorCampaignStorageState);
    StorageState->UseTestNamespace(Namespace);
    // Historical codec tests inject their own private store. No gameplay storage uses this path.
    StorageState->bDeleteLegacyTestSlots = true;
    StorageState->bPlaytestProfile = bPlaytest;
    StorageState->Storage = MoveTemp(InStorage);
}
#endif

#include "Save/GirlSaviorVisitTransactions.inl"

#undef LOCTEXT_NAMESPACE
