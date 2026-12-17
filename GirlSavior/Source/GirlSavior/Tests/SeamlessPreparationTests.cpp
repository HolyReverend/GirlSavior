#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignSlotStorage.h"
#include "Support/GirlSaviorHeroineDefinition.h"

namespace
{
class FSharedPreparationStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    explicit FSharedPreparationStorage(TSharedRef<IGirlSaviorCampaignSlotStorage> InStorage)
        : Storage(MoveTemp(InStorage))
    {
    }

    FGirlSaviorSlotRead Read(const FString& Name) override { return Storage->Read(Name); }
    bool Write(const FString& Name, const TArray<uint8>& Bytes) override { return Storage->Write(Name, Bytes); }

private:
    TSharedRef<IGirlSaviorCampaignSlotStorage> Storage;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSeamlessPreparationTest, "GirlSavior.Seamless.PreparationPersistence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSeamlessPreparationTest::RunTest(const FString& Parameters)
{
    using ECommit = EGirlSaviorCampaignCommitResult;
    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    if (!TestTrue(TEXT("Camp catalog is available"), Camp && Camp->WeaponTable))
    {
        return false;
    }
    const FGuid Namespace = FGuid::NewGuid();
    const TSharedRef<IGirlSaviorCampaignSlotStorage> Banks = MakeShareable(
        MakeGirlSaviorMemoryCampaignSlotStorage().Release());
    const auto Open = [&]()
    {
        auto* Save = NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>());
        Save->SetStorageForTests(MakeUnique<FSharedPreparationStorage>(Banks), Namespace);
        FText Error;
        const auto Status = Save->EnsureCampaignLoaded(*Camp->WeaponTable, Error);
        TestTrue(*FString::Printf(TEXT("Open isolated campaign: %s"), *Error.ToString()),
            Status == EGirlSaviorCampaignLoadStatus::Ready);
        return Save;
    };
    auto* Save = Open();
    FText Error;
    if (!TestTrue(TEXT("Write a fresh campaign bank before confirming preparation"),
        Save->TryStartNewCampaign(*Camp->WeaponTable, Save->GetCampaignId(), Save->GetGeneration(), Error)
            == ECommit::Applied))
    {
        return false;
    }
    Save = Open();
    const auto* Initial = Save->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("Fresh E1 campaign loads"), Initial))
    {
        return false;
    }
    const FGirlSaviorWeaponLoadout OriginalWeapons = Initial->ConfirmedLoadout;
    TestTrue(TEXT("E1 with absent fields defaults to empty preparation"),
        Initial->ConfirmedSupportIds.IsEmpty() && !Initial->bSearchForLioraRing);

    FName AbilityId;
    FName HeroineId;
    for (const FName OfferedId : Camp->AvailableAbilityIds)
    {
        const auto Offer = Camp->FindOffer(OfferedId);
        if (Offer.Ability && Offer.Heroine)
        {
            AbilityId = OfferedId;
            HeroineId = Offer.Heroine->HeroineId;
            break;
        }
    }
    if (!TestFalse(TEXT("Catalog has an offered ability"), AbilityId.IsNone()))
    {
        return false;
    }
    const FGuid CampaignId = Save->GetCampaignId();
    const int64 Generation = Save->GetGeneration();
    const TArray<FName> Draft{NAME_None, AbilityId};
    const auto Confirm = [&](FGuid Owner, int64 ExpectedGeneration)
    {
        return Save->TryConfirmPreparation(*Camp, Owner, ExpectedGeneration, Draft,
            GirlSavior::ExpeditionRequests::GatheringMissionId, false, Error);
    };
    TestTrue(TEXT("Unrescued support rejected"), Confirm(CampaignId, Generation) == ECommit::Rejected);
    TestTrue(TEXT("Unaccepted ring request rejected on Gathering"),
        Save->TryConfirmPreparation(*Camp, CampaignId, Generation, {},
            GirlSavior::ExpeditionRequests::GatheringMissionId, true, Error) == ECommit::Rejected);
    TestTrue(TEXT("Support fixture granted"), Save->SetRescuedHeroineIdsForTests(CampaignId, {HeroineId}));
    TestTrue(TEXT("Different campaign rejected"), Confirm(FGuid::NewGuid(), Generation) == ECommit::Rejected);
    TestTrue(TEXT("Stale generation rejected"), Confirm(CampaignId, Generation - 1) == ECommit::Rejected);
    TestTrue(TEXT("Failure injection enabled"), Save->SetBankWriteFailureForTests(CampaignId, true));
    TestTrue(TEXT("Failed write does not publish"), Confirm(CampaignId, Generation) == ECommit::FailedUnchanged);
    TestTrue(TEXT("Published preparation stays empty"), Save->GetCommittedCampaignState()->ConfirmedSupportIds.IsEmpty());
    TestEqual(TEXT("Generation remains unchanged"), Save->GetGeneration(), Generation);
    TestTrue(TEXT("Failure injection disabled"), Save->SetBankWriteFailureForTests(CampaignId, false));
    const auto Result = Confirm(CampaignId, Generation);
    TestTrue(*FString::Printf(TEXT("Exact retry applies: %s"), *Error.ToString()), Result == ECommit::Applied);
    TestEqual(TEXT("Retry advances generation once"), Save->GetGeneration(), Generation + 1);
    TestTrue(TEXT("Same confirmed preparation is a no-op"), Confirm(CampaignId, Generation + 1) == ECommit::NoChange);

    Save = Open();
    const auto* Reopened = Save->GetCommittedCampaignState();
    if (!TestNotNull(TEXT("Campaign reopens"), Reopened))
    {
        return false;
    }
    TestTrue(TEXT("Support order and empty first slot survive"), Reopened->ConfirmedSupportIds == Draft);
    TestTrue(TEXT("Equipment remains intact"), Reopened->ConfirmedLoadout == OriginalWeapons);
    TestTrue(TEXT("Preparation creates no visit or departure history"), !Reopened->Visits.Active.RunId.IsValid()
        && Reopened->Visits.Receipts.IsEmpty() && Reopened->Visits.Suspended.IsEmpty()
        && Reopened->LatestGeneratedDepartures.IsEmpty() && !Reopened->GetActiveExpeditionCheckpoint());
    return true;
}

#endif
