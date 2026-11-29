#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "UObject/StrongObjectPtrTemplates.h"
#endif
#include "GirlSaviorWeaponProfileSubsystem.generated.h"

class UGirlSaviorCampaignSaveSubsystem;
enum class EGirlSaviorCampaignCommitResult : uint8;
struct FGirlSaviorCampaignRecoveryOffer;
struct FGirlSaviorCampaignState;
struct FGirlSaviorExpeditionReceipt;
struct FGirlSaviorWeaponProfileTestFaults;

UCLASS()
class GIRLSAVIOR_API UGirlSaviorWeaponProfileSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Deinitialize() override;

    bool EnsureLoaded(const UDataTable& Table, FText& OutError);
    bool TryConfirmLoadout(const UDataTable& Table, const FGirlSaviorWeaponLoadout& Draft, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCommitExtractedWeapon(const UDataTable& Table, FGuid ExpectedCampaignId,
        FGuid RunId, FName MissionId, FName WeaponId, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCommitExpeditionSettlement(const UDataTable& Table, FGuid ExpectedCampaignId,
        const FGirlSaviorExpeditionReceipt& Settlement, const TSet<FName>& KnownResourceIds, FText& OutError);
    bool ValidateLoadout(const UDataTable& Table, const FGirlSaviorWeaponLoadout& Draft,
        TArray<FGirlSaviorResolvedWeaponSlot>& OutSlots, FText& OutError) const;

    const FGirlSaviorWeaponLoadout& GetConfirmedLoadout() const;
    const TArray<FName>& GetUnlockedWeaponIds() const;
    FGuid GetCampaignId() const;
    UGirlSaviorCampaignSaveSubsystem* GetCampaignSave() const;
    bool HasUncertainWrite() const;
    bool VerifyPendingWrite(FText& OutError);
    const FGirlSaviorCampaignRecoveryOffer* GetRecoveryOffer() const;
    bool ConfirmRecovery(const UDataTable& Table, const FGirlSaviorCampaignRecoveryOffer& Offer, FText& OutError);

#if WITH_DEV_AUTOMATION_TESTS
    // Select isolated campaign storage before loading.
    void SetTestStorage(const FGuid& Namespace, bool bPlaytest, bool bInMemory = false);
    void SetTestWriteFailure(bool bFail);
    void SetTestReadbackUnavailable(bool bUnavailable);
#endif

private:
    const FGirlSaviorCampaignState* GetCommittedCampaign() const;

#if WITH_DEV_AUTOMATION_TESTS
    TStrongObjectPtr<UGirlSaviorCampaignSaveSubsystem> TestCampaign;
    TSharedPtr<FGirlSaviorWeaponProfileTestFaults> TestFaults;
    FText TestStorageError;
#endif
};
