#include "Save/GirlSaviorCampaignSaveSubsystem.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Containers/StaticArray.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Serialization/MemoryWriter.h"

#define LOCTEXT_NAMESPACE "GirlSaviorCampaignSave"
DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorCampaignSave, Log, All);

namespace
{
using GirlSavior::CampaignStorage::EBankStatus;
using GirlSavior::CampaignStorage::FBank;
using FLoadStatus = EGirlSaviorCampaignLoadStatus;
using FCommitResult = EGirlSaviorCampaignCommitResult;

const FName StarterWeaponId(TEXT("Pistol"));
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
    LegacyImport,
    WeaponLoadout,
    ExpeditionSettlement,
    ExpeditionResult,
    AcknowledgeExpeditionResult,
    HeroineRosterGrant,
    RescueObjective
};

struct FPendingCampaignWrite
{
    FBank Candidate;
    FBank PreviousTarget;
    int32 TargetIndex;
    ECampaignWriteKind Kind;
    FGuid AcknowledgedRunId;
    bool bWriteAttempted = false;
    bool bOutcomeUncertain = false;
};

bool EqualExpeditionSettlements(const FGirlSaviorExpeditionReceipt& Left, const FGirlSaviorExpeditionReceipt& Right)
{
    return !Left.bHasFullReport && !Right.bHasFullReport
        && Left.RunId == Right.RunId && Left.MissionId == Right.MissionId && Left.Outcome == Right.Outcome
        && Left.ExtractedWeaponId == Right.ExtractedWeaponId
        && Left.ResourceCredits.OrderIndependentCompareEqual(Right.ResourceCredits);
}

bool EqualTextHistories(const FText& Left, const FText& Right)
{
    const auto SerializeHistory = [](FText Text)
    {
        TArray<uint8> Bytes;
        FMemoryWriter Writer(Bytes, true);
        // SaveGame's archive forwards FText serialization to its inner memory writer.
        Writer.SetPortFlags(PPF_Duplicate);
        static_cast<FArchive&>(Writer) << Text;
        return Bytes;
    };
    // Unreal's persistent archive omits the history of empty text.
    if (Left.IsEmpty() || Right.IsEmpty())
    {
        return Left.IsEmpty() && Right.IsEmpty();
    }
    return SerializeHistory(Left) == SerializeHistory(Right);
}

bool EqualExpeditionRequests(const FGirlSaviorExpeditionSettlementRequest& Left,
    const FGirlSaviorExpeditionSettlementRequest& Right)
{
    if (Left.RunId != Right.RunId || Left.MissionId != Right.MissionId || Left.RunType != Right.RunType
        || Left.Ending != Right.Ending || Left.Objective != Right.Objective || Left.BagRows.Num() != Right.BagRows.Num()
        || !EqualTextHistories(Left.MissionName, Right.MissionName) || !EqualTextHistories(Left.DeathCause, Right.DeathCause))
    {
        return false;
    }
    for (int32 Index = 0; Index < Left.BagRows.Num(); ++Index)
    {
        const auto& LeftRow = Left.BagRows[Index];
        const auto& RightRow = Right.BagRows[Index];
        if (LeftRow.MaterialId != RightRow.MaterialId || LeftRow.OriginalCount != RightRow.OriginalCount
            || LeftRow.Find.FindInstanceId != RightRow.Find.FindInstanceId || LeftRow.Find.FindKind != RightRow.Find.FindKind
            || LeftRow.Find.DefinitionId != RightRow.Find.DefinitionId || LeftRow.Find.SourceId != RightRow.Find.SourceId
            || !EqualTextHistories(LeftRow.DisplayName, RightRow.DisplayName))
        {
            return false;
        }
    }
    return true;
}

const FGirlSaviorExpeditionReceipt* FindExpeditionReceipt(const FGirlSaviorCampaignState& State, FGuid RunId)
{
    return State.ExpeditionReceipts.FindByPredicate([RunId](const auto& Receipt) { return Receipt.RunId == RunId; });
}

const FGirlSaviorRescueObjectiveReceipt* FindRescueObjective(const FGirlSaviorCampaignState& State, FGuid RunId)
{
    return State.RescueObjectiveReceipts.FindByPredicate([RunId](const auto& Receipt) { return Receipt.RunId == RunId; });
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

bool EqualLoadouts(const FGirlSaviorWeaponLoadout& Left, const FGirlSaviorWeaponLoadout& Right)
{
    return Left.Slot1 == Right.Slot1 && Left.Slot2 == Right.Slot2 && Left.Slot3 == Right.Slot3;
}

bool MatchesBank(const FGirlSaviorSlotRead& Slot, const FBank& Bank)
{
    if (Bank.Status == EBankStatus::Missing)
    {
        return Slot.Status == EGirlSaviorSlotReadStatus::Missing;
    }
    return Slot.Status == EGirlSaviorSlotReadStatus::Present && Bank.Bytes == Slot.Bytes;
}

FBankSelection SelectBank(const TStaticArray<FBank, BankCount>& Banks, bool bLegacy)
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
        if (!bLegacy && (A.CampaignId != B.CampaignId || (A.Generation == B.Generation && A.Bytes != B.Bytes)))
        {
            return {FLoadStatus::Conflict};
        }
        return {FLoadStatus::Ready, A.Generation >= B.Generation ? 0 : 1};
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
        if (Credit.Key.IsNone() || !KnownResourceIds.Contains(Credit.Key) || Credit.Value <= 0)
        {
            OutError = LOCTEXT("InvalidExpeditionCredit", "В итогах вылазки указан неизвестный ресурс или неверное количество.");
            return false;
        }
    }
    return true;
}

bool ValidateCampaignWeaponContent(const UDataTable& Table, const FGirlSaviorCampaignState& State, FText& OutError)
{
    if (!HasValidWeaponRow(Table, StarterWeaponId))
    {
        OutError = LOCTEXT("MissingStarterWeapon", "В каталоге оружия нет пригодной записи для стартового пистолета.");
        return false;
    }
    TArray<FGirlSaviorResolvedWeaponSlot> ResolvedSlots;
    return ResolveWeaponLoadout(Table, State.ConfirmedLoadout, ResolvedSlots, OutError);
}

void NormalizeLegacyWeapons(const UDataTable& Table, FGirlSaviorCampaignState& State)
{
    TSet<FName> OwnedWeapons;
    State.UnlockedWeaponIds.RemoveAll([&OwnedWeapons](FName Id)
    {
        if (Id.IsNone() || OwnedWeapons.Contains(Id))
        {
            return true;
        }
        OwnedWeapons.Add(Id);
        return false;
    });
    State.UnlockedWeaponIds.AddUnique(StarterWeaponId);

    TSet<FName> EquippedWeapons;
    FName* Slots[] = { &State.ConfirmedLoadout.Slot1, &State.ConfirmedLoadout.Slot2, &State.ConfirmedLoadout.Slot3 };
    for (FName* Slot : Slots)
    {
        if (Slot->IsNone() || EquippedWeapons.Contains(*Slot) || !State.UnlockedWeaponIds.Contains(*Slot)
            || !HasValidWeaponRow(Table, *Slot))
        {
            *Slot = NAME_None;
            continue;
        }
        EquippedWeapons.Add(*Slot);
    }
    if (EquippedWeapons.IsEmpty())
    {
        State.ConfirmedLoadout.Slot1 = StarterWeaponId;
    }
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
    FString CampaignPrefix = TEXT("Campaign");
    FString LegacyPrefix = TEXT("WeaponProfile");
    bool bPlaytestProfile = false;
    bool bIsolatedNamespace = false;
    FGuid SupportCommandCampaignId;
    bool bAllowLegacyImport = true;
    int32 ActiveSlotIndex = INDEX_NONE;
    TOptional<FBank> Committed;
    TOptional<FRecoveryCandidate> Recovery;
    TOptional<FPendingCampaignWrite> Pending;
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
            Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, OutError, LegacyPrefix);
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
            bAllowLegacyImport = false;
            CampaignPrefix = bPlaytestProfile ? TEXT("CampaignPIEPlaytest") : TEXT("CampaignPIE");
            if (Context->PIEInstance > 0)
            {
                CampaignPrefix += FString::Printf(TEXT("_%d"), Context->PIEInstance);
            }
            Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, OutError);
            return Storage.IsValid();
        }
        if (bPlaytestProfile)
        {
            CampaignPrefix = TEXT("CampaignPlaytest");
            LegacyPrefix = TEXT("WeaponPlaytest");
        }
        Storage = MakeGirlSaviorLocalCampaignSlotStorage(CampaignPrefix, OutError, LegacyPrefix);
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
        if (bAllowLegacyImport)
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
            && Storage->DeleteForReset(GetSlotName(false, LastIndex));
    }
#endif

    TStaticArray<FBank, BankCount> ReadBanks(bool bLegacy) const
    {
        TStaticArray<FBank, BankCount> Banks;
        for (int32 Index = 0; Index < BankCount; ++Index)
        {
            FGirlSaviorSlotRead Slot = Storage->Read(GetSlotName(bLegacy, Index));
            Banks[Index] = bLegacy ? GirlSavior::CampaignStorage::DecodeLegacyBank(MoveTemp(Slot))
                : GirlSavior::CampaignStorage::DecodeCampaignBank(MoveTemp(Slot));
        }
        return Banks;
    }

    void Publish(FBank Bank, int32 BankIndex)
    {
        Committed.Emplace(MoveTemp(Bank));
        ActiveSlotIndex = BankIndex;
        Recovery.Reset();
        Pending.Reset();
    }

    FCommitResult ReconcilePendingWrite()
    {
        Pending->bOutcomeUncertain = true;
        const int32 TargetIndex = Pending->TargetIndex;
        const FGirlSaviorSlotRead Base = Storage->Read(GetSlotName(false, 1 - TargetIndex));
        const bool bBaseIsUnchanged = Committed.IsSet() ? MatchesBank(Base, *Committed)
            : Base.Status == EGirlSaviorSlotReadStatus::Missing;
        if (!bBaseIsUnchanged)
        {
            return FCommitResult::Uncertain;
        }

        FGirlSaviorSlotRead Target = Storage->Read(GetSlotName(false, TargetIndex));
        if (MatchesBank(Target, Pending->Candidate))
        {
            Publish(MoveTemp(Pending->Candidate), TargetIndex);
            return FCommitResult::Applied;
        }
        if (MatchesBank(Target, Pending->PreviousTarget) || Target.Status == EGirlSaviorSlotReadStatus::Missing
            || GirlSavior::CampaignStorage::DecodeCampaignBank(MoveTemp(Target)).Status == EBankStatus::Damaged)
        {
            Pending->bOutcomeUncertain = false;
            return FCommitResult::FailedUnchanged;
        }
        return FCommitResult::Uncertain;
    }

    FCommitResult WritePendingCandidate(const UDataTable* RetryTable, FText& OutError,
        const TSet<FName>& RetryResourceIds = {})
    {
        if (Pending->bWriteAttempted)
        {
            const FCommitResult Reconciled = ReconcilePendingWrite();
            if (Reconciled != FCommitResult::FailedUnchanged)
            {
                OutError = Reconciled == FCommitResult::Applied ? FText::GetEmpty() : DescribeCommitFailure(Reconciled);
                return Reconciled;
            }
            check(RetryTable);
            if (!ValidateCampaignWeaponContent(*RetryTable, Pending->Candidate.State, OutError))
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
        // Even a failed backend write may have installed the full record. The bytes decide the outcome.
        Storage->Write(GetSlotName(false, Pending->TargetIndex), Pending->Candidate.Bytes);
        const FCommitResult Result = ReconcilePendingWrite();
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

    FCommitResult BeginCommit(FBank Candidate, ECampaignWriteKind Kind, FText& OutError, FGuid AcknowledgedRunId = {})
    {
        const int32 TargetIndex = ActiveSlotIndex == 0 ? 1 : 0;
        const FGirlSaviorSlotRead Base = Storage->Read(GetSlotName(false, 1 - TargetIndex));
        FBank Target = GirlSavior::CampaignStorage::DecodeCampaignBank(Storage->Read(GetSlotName(false, TargetIndex)));
        const int64 BaseGeneration = Committed.IsSet() ? Committed->Generation : 0;
        const bool bBaseIsUnchanged = Committed.IsSet() ? MatchesBank(Base, *Committed)
            : Base.Status == EGirlSaviorSlotReadStatus::Missing;
        const bool bKnownOlderTarget = BaseGeneration > 0 && Target.Status == EBankStatus::Valid
            && Target.CampaignId == Candidate.CampaignId
            && (Target.Generation < BaseGeneration || Target.Bytes == Committed->Bytes);
        const bool bSafeTarget = Target.Status == EBankStatus::Missing || bKnownOlderTarget
            || (BaseGeneration > 0 && Target.Status == EBankStatus::Damaged);
        if (!bBaseIsUnchanged || !bSafeTarget)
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
            OutError = LOCTEXT("EncodeFailed", "Не удалось подготовить запись кампании.");
            return FCommitResult::FailedUnchanged;
        }
        Pending.Emplace(FPendingCampaignWrite{MoveTemp(Candidate), MoveTemp(Target), TargetIndex, Kind, AcknowledgedRunId});
        return WritePendingCandidate(nullptr, OutError);
    }

    FLoadStatus Load(const UDataTable& Table, FText& OutError);
    FLoadStatus ApplySelection(const UDataTable& Table, FBank Bank, FBankSelection Selection, bool bLegacy,
        FText& OutError);
};

FLoadStatus FGirlSaviorCampaignStorageState::ApplySelection(const UDataTable& Table, FBank Bank,
    FBankSelection Selection, bool bLegacy, FText& OutError)
{
    if (bLegacy)
    {
        NormalizeLegacyWeapons(Table, Bank.State);
    }
    if (!ValidateCampaignWeaponContent(Table, Bank.State, OutError))
    {
        Recovery.Reset();
        return FLoadStatus::ContentError;
    }
    if (Selection.Status == FLoadStatus::RecoveryRequired)
    {
        const auto Source = bLegacy ? EGirlSaviorRecoverySource::LegacyWeaponProfile : EGirlSaviorRecoverySource::Campaign;
        if (!Recovery.IsSet() || Recovery->Offer.Source != Source || Recovery->Offer.SlotIndex != Selection.SlotIndex
            || Recovery->VerifiedBytes != Bank.Bytes)
        {
            Recovery.Emplace(FRecoveryCandidate{
                {FGuid::NewGuid(), Source, Bank.CampaignId, Selection.SlotIndex, Bank.Generation}, MoveTemp(Bank.Bytes)});
        }
        OutError = DescribeLoadStatus(Selection.Status);
        return Selection.Status;
    }
    if (bLegacy)
    {
        Recovery.Reset();
        FBank Imported;
        Imported.CampaignId = FGuid::NewGuid();
        Imported.State = MoveTemp(Bank.State);
        return BeginCommit(MoveTemp(Imported), ECampaignWriteKind::LegacyImport, OutError) == FCommitResult::Applied
            ? FLoadStatus::Ready : FLoadStatus::Unavailable;
    }
    Publish(MoveTemp(Bank), Selection.SlotIndex);
    OutError = FText::GetEmpty();
    return FLoadStatus::Ready;
}

FLoadStatus FGirlSaviorCampaignStorageState::Load(const UDataTable& Table, FText& OutError)
{
    if (Committed.IsSet())
    {
        OutError = FText::GetEmpty();
        return FLoadStatus::Ready;
    }
    if (Pending.IsSet())
    {
        if (!ValidateCampaignWeaponContent(Table, Pending->Candidate.State, OutError))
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

    for (const bool bLegacy : {false, true})
    {
        if (bLegacy && !bAllowLegacyImport)
        {
            break;
        }
        auto Banks = ReadBanks(bLegacy);
        const FBankSelection Selection = SelectBank(Banks, bLegacy);
        if (Selection.SlotIndex != INDEX_NONE)
        {
            return ApplySelection(Table, MoveTemp(Banks[Selection.SlotIndex]), Selection, bLegacy, OutError);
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
    return ApplySelection(Table, MoveTemp(Fresh), {FLoadStatus::Ready}, false, OutError);
}

void FGirlSaviorCampaignStorageStateDeleter::operator()(FGirlSaviorCampaignStorageState* State) const
{
    delete State;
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

FLoadStatus UGirlSaviorCampaignSaveSubsystem::EnsureCampaignLoaded(const UGirlSaviorCampDefinition& Camp, FText& OutError)
{
    if (!Camp.WeaponTable)
    {
        if (StorageState)
        {
            StorageState->Recovery.Reset();
        }
        OutError = LOCTEXT("MissingWeaponTable", "Для лагеря не назначена таблица оружия.");
        return FLoadStatus::ContentError;
    }
    return EnsureCampaignLoaded(*Camp.WeaponTable, OutError);
}

FLoadStatus UGirlSaviorCampaignSaveSubsystem::EnsureCampaignLoaded(const UDataTable& WeaponTable, FText& OutError)
{
    check(IsInGameThread());
    if (!StorageState)
    {
        StorageState.Reset(new FGirlSaviorCampaignStorageState);
    }
    return StorageState->EnsureStorage(GetGameInstance(), OutError)
        ? StorageState->Load(WeaponTable, OutError) : FLoadStatus::Unavailable;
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

    const bool bLegacy = Offer.Offer.Source == EGirlSaviorRecoverySource::LegacyWeaponProfile;
    auto Banks = StorageState->ReadBanks(false);
    if (bLegacy && Banks[0].Status == EBankStatus::Missing && Banks[1].Status == EBankStatus::Missing)
    {
        Banks = StorageState->ReadBanks(true);
    }
    else if (bLegacy)
    {
        OutError = LOCTEXT("CampaignAppeared", "Записи кампании изменились. Повторите загрузку.");
        return false;
    }

    FBankSelection Selection = SelectBank(Banks, bLegacy);
    if (Selection.Status != FLoadStatus::RecoveryRequired || Selection.SlotIndex != Offer.Offer.SlotIndex
        || Banks[Selection.SlotIndex].Bytes != Offer.VerifiedBytes)
    {
        OutError = LOCTEXT("RecoveryChanged", "Записи изменились после предложения восстановления. Повторите загрузку.");
        return false;
    }
    Selection.Status = FLoadStatus::Ready;
    return StorageState->ApplySelection(WeaponTable, MoveTemp(Banks[Selection.SlotIndex]), Selection, bLegacy, OutError)
        == FLoadStatus::Ready;
}

const FGirlSaviorCampaignRecoveryOffer* UGirlSaviorCampaignSaveSubsystem::GetRecoveryOffer() const
{
    return StorageState && StorageState->Recovery.IsSet() ? &StorageState->Recovery->Offer : nullptr;
}

const FGirlSaviorCampaignState* UGirlSaviorCampaignSaveSubsystem::GetCommittedCampaignState() const
{
    return StorageState && StorageState->Committed.IsSet() ? &StorageState->Committed->State : nullptr;
}

FGuid UGirlSaviorCampaignSaveSubsystem::GetCampaignId() const
{
    return GetCommittedCampaignState() ? StorageState->Committed->CampaignId : FGuid();
}

int64 UGirlSaviorCampaignSaveSubsystem::GetGeneration() const
{
    return GetCommittedCampaignState() ? StorageState->Committed->Generation : 0;
}

bool UGirlSaviorCampaignSaveSubsystem::HasUncertainWrite() const
{
    return StorageState && StorageState->Pending.IsSet() && StorageState->Pending->bOutcomeUncertain;
}

bool UGirlSaviorCampaignSaveSubsystem::VerifyPendingWrite(FText& OutError)
{
    check(IsInGameThread());
    if (HasUncertainWrite())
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
            && EqualLoadouts(Draft, Pending.Candidate.State.ConfirmedLoadout);
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bIsExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    if (EqualLoadouts(Draft, StorageState->Committed->State.ConfirmedLoadout))
    {
        OutError = FText::GetEmpty();
        return FCommitResult::NoChange;
    }

    FBank Candidate;
    Candidate.CampaignId = ExpectedCampaignId;
    Candidate.State = StorageState->Committed->State;
    Candidate.State.ConfirmedLoadout = Draft;
    for (const FName WeaponId : {Draft.Slot1, Draft.Slot2, Draft.Slot3})
    {
        if (!WeaponId.IsNone() && !Candidate.State.UnlockedWeaponIds.Contains(WeaponId))
        {
            OutError = LOCTEXT("WeaponNotOwned", "Выбранное оружие ещё не открыто.");
            return FCommitResult::Rejected;
        }
    }
    return ValidateCampaignWeaponContent(WeaponTable, Candidate.State, OutError)
        ? StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::WeaponLoadout, OutError) : FCommitResult::Rejected;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryResolveRescueObjective(FGuid CampaignId,
    const FGirlSaviorRescueObjectiveReceipt& Expected, FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError)
{
    check(IsInGameThread());
    OutReceipt = {};
    OutError = FText::GetEmpty();
    const auto* Committed = GetCommittedCampaignState();
    if (!Committed || CampaignId != GetCampaignId() || !Expected.RunId.IsValid()
        || Expected.MissionId.IsNone() || Expected.HeroineId.IsNone() || !Expected.HasCanonicalAwards())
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
    if (Committed->RescuedHeroineIds.Contains(Expected.HeroineId) || FindExpeditionReceipt(*Committed, Expected.RunId))
    {
        OutError = LOCTEXT("RescueObjectiveUnavailable", "Эту героиню уже спасли или вылазка завершена.");
        return FCommitResult::Rejected;
    }

    FBank Candidate;
    Candidate.CampaignId = CampaignId;
    Candidate.State = *Committed;
    Candidate.State.RescuedHeroineIds.Add(Expected.HeroineId);
    Candidate.State.RescueObjectiveReceipts.Add(Expected);
    if (!ValidateCampaignWeaponContent(WeaponTable, Candidate.State, OutError))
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
    Candidate.State = StorageState->Committed->State;
    Candidate.State.RescuedHeroineIds = MoveTemp(RescuedHeroineIds);
    return StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::HeroineRosterGrant, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitExtractedWeapon(const UDataTable& WeaponTable,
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
    return TryCommitExpeditionSettlement(WeaponTable, ExpectedCampaignId, Settlement, {}, OutError);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryCommitExpeditionSettlement(const UDataTable& WeaponTable,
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
    if (Settlement.bHasFullReport || !Settlement.RunId.IsValid() || Settlement.MissionId.IsNone()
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

    if (FindRescueObjective(*CommittedState, Settlement.RunId))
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
    Candidate.State = *CommittedState;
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
    return ValidateCampaignWeaponContent(WeaponTable, Candidate.State, OutError)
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
    check(IsInGameThread());
    const auto* CommittedState = GetCommittedCampaignState();
    if (!CommittedState || ExpectedCampaignId != GetCampaignId())
    {
        OutError = LOCTEXT("CampaignChanged", "Кампания не загружена или успела измениться.");
        return FCommitResult::Rejected;
    }

    FGirlSaviorExpeditionSettlementRequest CanonicalRequest = Request;
    if (CanonicalRequest.Ending == EGirlSaviorExpeditionEnding::Defeated && CanonicalRequest.DeathCause.IsEmpty())
    {
        CanonicalRequest.DeathCause = LOCTEXT("UnknownLethalHit", "Смертельное попадание");
    }
    if (const auto* Existing = FindExpeditionReceipt(*CommittedState, Request.RunId))
    {
        if (Existing->bHasFullReport && EqualExpeditionRequests(Existing->Report.Request, CanonicalRequest))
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
        const bool bIsExactRetry = Pending.Kind == ECampaignWriteKind::ExpeditionResult
            && EqualExpeditionRequests(Pending.Candidate.State.ExpeditionReceipts.Last().Report.Request, CanonicalRequest);
        if (const auto Result = StorageState->ResolvePendingForCommand(WeaponTable, bIsExactRetry, OutError); Result.IsSet())
        {
            return *Result;
        }
    }
    CommittedState = GetCommittedCampaignState();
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

    FBank Candidate;
    Candidate.CampaignId = ExpectedCampaignId;
    Candidate.State = *CommittedState;
    auto& Receipt = Candidate.State.ExpeditionReceipts.AddDefaulted_GetRef();
    Receipt.RunId = Request.RunId;
    Receipt.MissionId = Request.MissionId;
    Receipt.Outcome = Request.Ending == EGirlSaviorExpeditionEnding::Defeated
        ? EGirlSaviorExpeditionOutcome::Defeated : EGirlSaviorExpeditionOutcome::Extracted;
    Receipt.bHasFullReport = true;
    Receipt.Report.Request = MoveTemp(CanonicalRequest);
    Receipt.Report.RowResults.Reserve(Request.BagRows.Num());
    for (const auto& Row : Request.BagRows)
    {
        const auto& Result = Receipt.Report.RowResults.Add_GetRef(CalculateExpeditionSettlementRow(Row, Request.Ending));
        if (!Row.MaterialId.IsNone())
        {
            if (!KnownResourceIds.Contains(Row.MaterialId))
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

        if (!HasValidWeaponRow(WeaponTable, Row.Find.DefinitionId))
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
    Candidate.State.PendingExpeditionResultRunId = Request.RunId;
    return ValidateCampaignWeaponContent(WeaponTable, Candidate.State, OutError)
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
    Candidate.State = *CommittedState;
    Candidate.State.PendingExpeditionResultRunId.Invalidate();
    return ValidateCampaignWeaponContent(WeaponTable, Candidate.State, OutError)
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

void UGirlSaviorCampaignSaveSubsystem::SetStorageForTests(TUniquePtr<IGirlSaviorCampaignSlotStorage> InStorage,
    const FGuid& Namespace, bool bPlaytest)
{
    check(IsInGameThread() && !StorageState && InStorage && Namespace.IsValid());
    StorageState.Reset(new FGirlSaviorCampaignStorageState);
    StorageState->UseTestNamespace(Namespace);
    StorageState->bPlaytestProfile = bPlaytest;
    StorageState->Storage = MoveTemp(InStorage);
}
#endif

#undef LOCTEXT_NAMESPACE
