#include "Weapons/GirlSaviorWeaponProfileSubsystem.h"

#include "Engine/GameInstance.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Save/GirlSaviorCampaignSlotStorage.h"
#endif

#define LOCTEXT_NAMESPACE "GirlSaviorWeaponProfile"

#if WITH_DEV_AUTOMATION_TESTS
struct FGirlSaviorWeaponProfileTestFaults
{
    bool bFailWrite = false;
    bool bLoseReadback = false;
    FString UnreadableSlot;
};

namespace
{
class FFaultableWeaponProfileStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    FFaultableWeaponProfileStorage(TUniquePtr<IGirlSaviorCampaignSlotStorage> InStorage,
        TSharedRef<FGirlSaviorWeaponProfileTestFaults> InFaults)
        : Storage(MoveTemp(InStorage)), Faults(MoveTemp(InFaults))
    {
    }

    FGirlSaviorSlotRead Read(const FString& SlotName) override
    {
        if (Faults->bLoseReadback && SlotName == Faults->UnreadableSlot)
        {
            return {EGirlSaviorSlotReadStatus::Unavailable, {}};
        }
        return Storage->Read(SlotName);
    }

    bool Write(const FString& SlotName, const TArray<uint8>& Bytes) override
    {
        if (Faults->bFailWrite || !Storage->Write(SlotName, Bytes))
        {
            return false;
        }
        if (Faults->bLoseReadback)
        {
            Faults->UnreadableSlot = SlotName;
        }
        return true;
    }

#if !UE_BUILD_SHIPPING
    bool DeleteForReset(const FString& SlotName) override
    {
        return Storage->DeleteForReset(SlotName);
    }
#endif

private:
    TUniquePtr<IGirlSaviorCampaignSlotStorage> Storage;
    TSharedRef<FGirlSaviorWeaponProfileTestFaults> Faults;
};
}
#endif

void UGirlSaviorWeaponProfileSubsystem::Deinitialize()
{
#if WITH_DEV_AUTOMATION_TESTS
    if (TestCampaign)
    {
        TestCampaign->Deinitialize();
        TestCampaign.Reset();
    }
    TestFaults.Reset();
    TestStorageError = FText::GetEmpty();
#endif
    Super::Deinitialize();
}

UGirlSaviorCampaignSaveSubsystem* UGirlSaviorWeaponProfileSubsystem::GetCampaignSave() const
{
#if WITH_DEV_AUTOMATION_TESTS
    if (TestFaults)
    {
        return TestCampaign.Get();
    }
#endif
    return UGameInstance::GetSubsystem<UGirlSaviorCampaignSaveSubsystem>(GetGameInstance());
}

const FGirlSaviorCampaignState* UGirlSaviorWeaponProfileSubsystem::GetCommittedCampaign() const
{
    const auto* Campaign = GetCampaignSave();
    return Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
}

bool UGirlSaviorWeaponProfileSubsystem::EnsureLoaded(const UDataTable& Table, FText& OutError)
{
    if (auto* Campaign = GetCampaignSave())
    {
        return Campaign->EnsureCampaignLoaded(Table, OutError) == EGirlSaviorCampaignLoadStatus::Ready;
    }
#if WITH_DEV_AUTOMATION_TESTS
    if (!TestStorageError.IsEmpty())
    {
        OutError = TestStorageError;
        return false;
    }
#endif
    OutError = LOCTEXT("ProfileUnavailable", "Профиль оружия недоступен.");
    return false;
}

const FGirlSaviorWeaponLoadout& UGirlSaviorWeaponProfileSubsystem::GetConfirmedLoadout() const
{
    static const FGirlSaviorWeaponLoadout StarterLoadout;
    const auto* Campaign = GetCommittedCampaign();
    return Campaign ? Campaign->ConfirmedLoadout : StarterLoadout;
}

const TArray<FName>& UGirlSaviorWeaponProfileSubsystem::GetUnlockedWeaponIds() const
{
    static const TArray<FName> NoOwnedWeapons;
    const auto* Campaign = GetCommittedCampaign();
    return Campaign ? Campaign->UnlockedWeaponIds : NoOwnedWeapons;
}

FGuid UGirlSaviorWeaponProfileSubsystem::GetCampaignId() const
{
    const auto* Campaign = GetCampaignSave();
    return Campaign ? Campaign->GetCampaignId() : FGuid();
}

bool UGirlSaviorWeaponProfileSubsystem::HasUncertainWrite() const
{
    const auto* Campaign = GetCampaignSave();
    return Campaign && Campaign->HasUncertainWrite();
}

bool UGirlSaviorWeaponProfileSubsystem::VerifyPendingWrite(FText& OutError)
{
    if (auto* Campaign = GetCampaignSave())
    {
        return Campaign->VerifyPendingWrite(OutError);
    }
    OutError = LOCTEXT("ProfileUnavailable", "Профиль оружия недоступен.");
    return false;
}

const FGirlSaviorCampaignRecoveryOffer* UGirlSaviorWeaponProfileSubsystem::GetRecoveryOffer() const
{
    const auto* Campaign = GetCampaignSave();
    return Campaign ? Campaign->GetRecoveryOffer() : nullptr;
}

bool UGirlSaviorWeaponProfileSubsystem::ConfirmRecovery(const UDataTable& Table,
    const FGirlSaviorCampaignRecoveryOffer& Offer, FText& OutError)
{
    if (auto* Campaign = GetCampaignSave())
    {
        return Campaign->ConfirmCampaignRecovery(Table, Offer, OutError);
    }
    OutError = LOCTEXT("ProfileUnavailable", "Профиль оружия недоступен.");
    return false;
}

bool UGirlSaviorWeaponProfileSubsystem::ValidateLoadout(const UDataTable& Table, const FGirlSaviorWeaponLoadout& Draft,
    TArray<FGirlSaviorResolvedWeaponSlot>& OutSlots, FText& OutError) const
{
    const auto* Campaign = GetCommittedCampaign();
    if (!Campaign)
    {
        OutError = LOCTEXT("ProfileNotLoaded", "Профиль оружия ещё не загружен.");
        return false;
    }
    TArray<FGirlSaviorResolvedWeaponSlot> Resolved;
    if (!ResolveWeaponLoadout(Table, Draft, Resolved, OutError))
    {
        return false;
    }
    for (const FGirlSaviorResolvedWeaponSlot& Slot : Resolved)
    {
        if (!Slot.WeaponId.IsNone() && !Campaign->UnlockedWeaponIds.Contains(Slot.WeaponId))
        {
            OutError = FText::Format(LOCTEXT("WeaponLocked", "Оружие «{0}» ещё не получено."), Slot.Row.DisplayName);
            return false;
        }
    }
    OutSlots = MoveTemp(Resolved);
    return true;
}

bool UGirlSaviorWeaponProfileSubsystem::TryConfirmLoadout(const UDataTable& Table, const FGirlSaviorWeaponLoadout& Draft,
    FText& OutError)
{
    if (!EnsureLoaded(Table, OutError))
    {
        return false;
    }
    auto& Campaign = *GetCampaignSave();
    const auto Result = Campaign.TryCommitWeaponLoadout(Table, Campaign.GetCampaignId(), Draft, OutError);
    return Result == EGirlSaviorCampaignCommitResult::Applied || Result == EGirlSaviorCampaignCommitResult::NoChange;
}

EGirlSaviorCampaignCommitResult UGirlSaviorWeaponProfileSubsystem::TryCommitExtractedWeapon(const UDataTable& Table,
    FGuid ExpectedCampaignId, FGuid RunId, FName MissionId, FName WeaponId, FText& OutError)
{
    if (!EnsureLoaded(Table, OutError))
    {
        return HasUncertainWrite() ? EGirlSaviorCampaignCommitResult::Uncertain : EGirlSaviorCampaignCommitResult::Rejected;
    }
    return GetCampaignSave()->TryCommitExtractedWeapon(Table, ExpectedCampaignId, RunId, MissionId, WeaponId, OutError);
}

EGirlSaviorCampaignCommitResult UGirlSaviorWeaponProfileSubsystem::TryCommitExpeditionSettlement(const UDataTable& Table,
    FGuid ExpectedCampaignId, const FGirlSaviorExpeditionReceipt& Settlement,
    const TSet<FName>& KnownResourceIds, FText& OutError)
{
    if (!EnsureLoaded(Table, OutError))
    {
        return HasUncertainWrite() ? EGirlSaviorCampaignCommitResult::Uncertain : EGirlSaviorCampaignCommitResult::Rejected;
    }
    return GetCampaignSave()->TryCommitExpeditionSettlement(Table, ExpectedCampaignId, Settlement, KnownResourceIds, OutError);
}

#if WITH_DEV_AUTOMATION_TESTS
void UGirlSaviorWeaponProfileSubsystem::SetTestStorage(const FGuid& Namespace, bool bPlaytest, bool bInMemory)
{
    check(Namespace.IsValid() && !TestFaults);
    auto Faults = MakeShared<FGirlSaviorWeaponProfileTestFaults>();
    TestFaults = Faults;
    auto Storage = bInMemory ? MakeGirlSaviorMemoryCampaignSlotStorage()
        : MakeGirlSaviorLocalCampaignSlotStorage(TEXT("CampaignTest_") + Namespace.ToString(EGuidFormats::Digits),
            TestStorageError, TEXT("WeaponProfileTest_") + Namespace.ToString(EGuidFormats::Digits));
    if (Storage)
    {
        TestCampaign.Reset(NewObject<UGirlSaviorCampaignSaveSubsystem>(GetGameInstance()));
        TestCampaign->SetStorageForTests(MakeUnique<FFaultableWeaponProfileStorage>(MoveTemp(Storage), MoveTemp(Faults)),
            Namespace, bPlaytest);
    }
}

void UGirlSaviorWeaponProfileSubsystem::SetTestWriteFailure(bool bFail)
{
    check(TestFaults);
    TestFaults->bFailWrite = bFail;
}

void UGirlSaviorWeaponProfileSubsystem::SetTestReadbackUnavailable(bool bUnavailable)
{
    check(TestFaults);
    TestFaults->bLoseReadback = bUnavailable;
    if (!bUnavailable)
    {
        TestFaults->UnreadableSlot.Reset();
    }
}
#endif

#undef LOCTEXT_NAMESPACE
