#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camp/GirlSaviorCampConstruction.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

namespace GirlSavior::CampConstructionCompatibilityTests
{
namespace
{
using namespace GirlSavior::CampaignStorage;
using ECommit = EGirlSaviorCampaignCommitResult;

constexpr TCHAR FixtureSwitch[] = TEXT("GirlSaviorConstructionV11Dir=");
const FName BuildingMaterials(TEXT("BuildingMaterials"));
const FName MountingAssembly(TEXT("MountingAssembly"));
const FGuid TablePurchaseOperation(0x754F9E61, 0x7B774648, 0x8DE4DB07, 0xEDAFC319);

class FCompatibilityBankStorage final : public IGirlSaviorCampaignSlotStorage
{
public:
    TMap<FString, TArray<uint8>> Banks;
    int32 WriteAttempts = 0;

    FGirlSaviorSlotRead Read(const FString& SlotName) override
    {
        if (const auto* Bytes = Banks.Find(SlotName))
        {
            return {EGirlSaviorSlotReadStatus::Present, *Bytes};
        }
        return {EGirlSaviorSlotReadStatus::Missing, {}};
    }

    bool Write(const FString& SlotName, const TArray<uint8>& Bytes) override
    {
        ++WriteAttempts;
        Banks.Add(SlotName, Bytes);
        return true;
    }
};

struct FConstructionCompatibilityPair
{
    TArray<FString> Paths;
    TArray<FBank> Original;
    int32 LatestIndex = INDEX_NONE;

    FString Slot(int32 Index) const
    {
        return FString::Printf(TEXT("CampaignTest_%s_%c"), *Latest().CampaignId.ToString(EGuidFormats::Digits),
            Index == 0 ? TEXT('A') : TEXT('B'));
    }

    bool Read(FAutomationTestBase& Test, const FString& Directory, int32 OlderSchema, int32 NewerSchema)
    {
        TArray<FString> Names;
        IFileManager::Get().FindFiles(Names, *FPaths::Combine(Directory, TEXT("Campaign*_?.sav")), true, false);
        if (!Test.TestEqual(Directory + TEXT(" has both bank files"), Names.Num(), 2))
        {
            return false;
        }
        Names.Sort();
        if (!Test.TestTrue(TEXT("Bank files are an A/B pair"), Names[0].EndsWith(TEXT("_A.sav"))
            && Names[1].EndsWith(TEXT("_B.sav")) && Names[0].LeftChop(6) == Names[1].LeftChop(6)))
        {
            return false;
        }
        for (const FString& Name : Names)
        {
            const FString& Path = Paths.Add_GetRef(FPaths::Combine(Directory, Name));
            TArray<uint8> Bytes;
            if (!Test.TestTrue(TEXT("Read retained bank ") + Path, FFileHelper::LoadFileToArray(Bytes, *Path)))
            {
                return false;
            }
            FBank Bank = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bytes)});
            if (!Test.TestTrue(TEXT("Retained bank is valid ") + Name, Bank.Status == EBankStatus::Valid))
            {
                return false;
            }
            Original.Add(MoveTemp(Bank));
        }
        LatestIndex = Original[0].Generation > Original[1].Generation ? 0 : 1;
        return Test.TestTrue(TEXT("Pair has the expected versions and consecutive generations"),
            Latest().CampaignId == Original[1 - LatestIndex].CampaignId
            && Latest().SchemaVersion == NewerSchema && Original[1 - LatestIndex].SchemaVersion == OlderSchema
            && Latest().Generation == Original[1 - LatestIndex].Generation + 1);
    }

    const FBank& Latest() const { return Original[LatestIndex]; }

    FCompatibilityBankStorage* AttachStorage(UGirlSaviorCampaignSaveSubsystem& Campaign) const
    {
        auto Storage = MakeUnique<FCompatibilityBankStorage>();
        for (int32 Index = 0; Index < Original.Num(); ++Index)
        {
            Storage->Banks.Add(Slot(Index), Original[Index].Bytes);
        }
        auto* StorageView = Storage.Get();
        Campaign.SetStorageForTests(MoveTemp(Storage), Latest().CampaignId);
        return StorageView;
    }

    bool BanksUnchanged(FCompatibilityBankStorage& Storage) const
    {
        if (Storage.WriteAttempts != 0)
        {
            return false;
        }
        for (int32 Index = 0; Index < Original.Num(); ++Index)
        {
            TArray<uint8> BytesOnDisk;
            if (Storage.Read(Slot(Index)).Bytes != Original[Index].Bytes
                || !FFileHelper::LoadFileToArray(BytesOnDisk, *Paths[Index])
                || BytesOnDisk != Original[Index].Bytes)
            {
                return false;
            }
        }
        return true;
    }

    bool CheckFirstMutation(FAutomationTestBase& Test, FCompatibilityBankStorage& Storage) const
    {
        const FBank NewBank = DecodeCampaignBank(Storage.Read(Slot(1 - LatestIndex)));
        return Test.TestTrue(TEXT("First mutation writes the current schema once to the partner bank"),
            Storage.WriteAttempts == 1 && NewBank.Status == EBankStatus::Valid
            && NewBank.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion
            && NewBank.CampaignId == Latest().CampaignId && NewBank.Generation == Latest().Generation + 1)
            && Test.TestTrue(TEXT("First mutation preserves the original newest v11 bank byte for byte"),
                Storage.Read(Slot(LatestIndex)).Bytes == Latest().Bytes);
    }
};

TStrongObjectPtr<UGirlSaviorCampaignSaveSubsystem> NewCampaign()
{
    return TStrongObjectPtr<UGirlSaviorCampaignSaveSubsystem>(
        NewObject<UGirlSaviorCampaignSaveSubsystem>(NewObject<UGameInstance>()));
}

const UGirlSaviorCampDefinition* LoadCamp()
{
    return LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
}

FGirlSaviorCampConstructionPurchaseRequest TablePurchase(FGuid CampaignId)
{
    FGirlSaviorCampConstructionPurchaseRequest Request;
    Request.CampaignId = CampaignId;
    Request.OperationId = TablePurchaseOperation;
    Request.Building = EGirlSaviorCampBuilding::ExpeditionTable;
    Request.ExpectedCurrentLevel = 1;
    Request.TargetLevel = 2;
    Request.ShownCost = {{BuildingMaterials, 6}, {MountingAssembly, 1}};
    return Request;
}

bool HasDefaultConstruction(const FGirlSaviorCampaignState& State)
{
    return State.CampBuildings.ExpeditionTableLevel == 1 && State.CampBuildings.LivingShelterLevel == 0
        && State.CampConstructionPurchaseReceipts.IsEmpty();
}

bool HasSameCampaignRecords(const FGirlSaviorCampaignState& Before, const FGirlSaviorCampaignState& After)
{
    return Before.UnlockedWeaponIds == After.UnlockedWeaponIds && Before.ConfirmedLoadout == After.ConfirmedLoadout
        && Before.RescuedHeroineIds == After.RescuedHeroineIds && Before.HistoryPageRoot == After.HistoryPageRoot
        && Before.ArchivedCreditIntentsV1 == After.ArchivedCreditIntentsV1
        && Before.ArchivedExpeditionIntentsV1 == After.ArchivedExpeditionIntentsV1
        && FGirlSaviorCampaignProgression::StaticStruct()->CompareScriptStruct(&Before.Progression, &After.Progression, 0)
        && FGirlSaviorCampaignState::StaticStruct()->FindPropertyByName(TEXT("ProgressionPurchaseReceipts"))
            ->Identical_InContainer(&Before, &After)
        && FGirlSaviorCampaignState::StaticStruct()->FindPropertyByName(TEXT("RescueObjectiveReceipts"))
            ->Identical_InContainer(&Before, &After)
        && FGirlSaviorCampaignState::StaticStruct()->FindPropertyByName(TEXT("ExpeditionReceipts"))
            ->Identical_InContainer(&Before, &After);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorConstructionGenuineV11Test,
    "GirlSavior.Save.Campaign.Construction.GenuineV11",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorConstructionGenuineV11Test::RunTest(const FString& Parameters)
{
    FString Root;
    if (!FParse::Value(FCommandLine::Get(), FixtureSwitch, Root))
    {
        AddInfo(TEXT("Genuine v11 compatibility fixtures were not supplied. Pass -GirlSaviorConstructionV11Dir."));
        return true;
    }

    const auto* Camp = LoadCamp();
    if (!TestTrue(TEXT("Load the authored Camp and its weapon table"), Camp && Camp->WeaponTable))
    {
        return false;
    }

    FConstructionCompatibilityPair Rescue;
    FConstructionCompatibilityPair Active;
    FConstructionCompatibilityPair Report;
    if (!Rescue.Read(*this, FPaths::Combine(Root, TEXT("Rescue")), 11, 11)
        || !Active.Read(*this, FPaths::Combine(Root, TEXT("Active")), 11, 11)
        || !Report.Read(*this, FPaths::Combine(Root, TEXT("Report")), 11, 11))
    {
        return false;
    }

    for (const FConstructionCompatibilityPair* Pair : {&Rescue, &Active, &Report})
    {
        auto Campaign = NewCampaign();
        auto& Storage = *Pair->AttachStorage(*Campaign);
        FText Error;
        if (!TestEqual(TEXT("Open the genuine v11 profile"), Campaign->EnsureCampaignLoaded(*Camp->WeaponTable, Error),
            EGirlSaviorCampaignLoadStatus::Ready))
        {
            AddInfo(Error.ToString());
            return false;
        }
        TestTrue(TEXT("Opening leaves both banks byte-identical"), Pair->BanksUnchanged(Storage));
        const FBank& Prior = Pair->Latest();
        const auto* State = Campaign->GetCommittedCampaignState();
        if (!TestNotNull(TEXT("The verified v11 snapshot is available"), State))
        {
            return false;
        }
        TestTrue(TEXT("Load defaults and original balances and records at the old generation"),
            HasDefaultConstruction(*State) && Campaign->GetGeneration() == Prior.Generation
            && State->Warehouse.OrderIndependentCompareEqual(Prior.State.Warehouse)
            && HasSameCampaignRecords(Prior.State, *State));

        auto ExpectedWarehouse = Prior.State.Warehouse;
        if (Pair == &Rescue)
        {
            if (!TestTrue(TEXT("The acknowledged rescued profile already funds Table II"),
                State->RescuedHeroineIds.Contains(FName(TEXT("Liora"))) && !State->RescueObjectiveReceipts.IsEmpty()
                && State->ResumeDestination == EGirlSaviorResumeDestination::Camp
                && !State->GetActiveExpeditionCheckpoint() && !State->PendingExpeditionResultRunId.IsValid()
                && ExpectedWarehouse.FindRef(BuildingMaterials) == 6 && ExpectedWarehouse.FindRef(MountingAssembly) == 1))
            {
                return false;
            }
            if (!TestEqual(TEXT("The genuine rescued profile buys Table II"),
                Campaign->TryCommitCampConstructionPurchase(*Camp, TablePurchase(Prior.CampaignId), Error), ECommit::Applied))
            {
                AddInfo(Error.ToString());
                return false;
            }
            ExpectedWarehouse.Remove(BuildingMaterials);
            ExpectedWarehouse.Remove(MountingAssembly);
        }
        else if (Pair == &Report)
        {
            const auto* PendingReport = Campaign->GetPendingExpeditionResult();
            if (!TestTrue(TEXT("The original v11 Gathering report remains unread and complete"),
                PendingReport && PendingReport->bHasFullReport && PendingReport->RunId == Prior.State.PendingExpeditionResultRunId
                && PendingReport->Report.Request.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
                && PendingReport->Report.Request.Objective.bCompleted
                && !PendingReport->Report.Request.BagRows.IsEmpty()
                && !PendingReport->Report.Request.BagRows.ContainsByPredicate([](const auto& Row)
                {
                    return Row.DisplayName.IsEmptyOrWhitespace();
                })))
            {
                return false;
            }
            const FGuid RunId = PendingReport->RunId;
            if (!TestEqual(TEXT("Acknowledge the migrated Gathering report"),
                Campaign->TryAcknowledgeExpeditionResult(*Camp->WeaponTable, Prior.CampaignId, RunId, Error), ECommit::Applied))
            {
                AddInfo(Error.ToString());
                return false;
            }
            TestNull(TEXT("Acknowledgement clears the pending report"), Campaign->GetPendingExpeditionResult());
        }
        else
        {
            const auto* Checkpoint = State->GetActiveExpeditionCheckpoint();
            const auto* OriginalCheckpoint = Prior.State.GetActiveExpeditionCheckpoint();
            if (!TestTrue(TEXT("Load the complete revision 5 Gathering checkpoint without changing its intent"),
                Checkpoint && OriginalCheckpoint && Checkpoint->MatchesIntent(*OriginalCheckpoint)
                && Checkpoint->RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
                && Checkpoint->RecordVersion == 5 && Checkpoint->Objective.bCompleted
                && !Checkpoint->ResourceGatheringObjectiveAwards.IsEmpty()))
            {
                return false;
            }
            const auto& LaterV11Bank = Report.Original[1 - Report.LatestIndex];
            const auto* Advance = LaterV11Bank.State.GetActiveExpeditionCheckpoint();
            if (!TestTrue(TEXT("The unread profile's companion retained the next checkpoint of the same run"),
                Advance && Active.Latest().CampaignId == LaterV11Bank.CampaignId
                && LaterV11Bank.Generation == Prior.Generation + 1 && Advance->RunId == Checkpoint->RunId))
            {
                return false;
            }
            if (!TestEqual(TEXT("Commit the next captured checkpoint from the resumed Gathering run"),
                Campaign->TryCommitExpeditionCheckpoint(*Camp->WeaponTable, Prior.CampaignId, Prior.Generation,
                    *Advance, Error), ECommit::Applied))
            {
                AddInfo(Error.ToString());
                return false;
            }
            const auto* SavedCheckpoint = Campaign->GetCommittedCampaignState()->GetActiveExpeditionCheckpoint();
            TestTrue(TEXT("The current bank preserves the supplied checkpoint exactly"),
                SavedCheckpoint && SavedCheckpoint->RecordVersion == 5 && SavedCheckpoint->MatchesIntent(*Advance));
        }

        if (!Pair->CheckFirstMutation(*this, Storage))
        {
            return false;
        }
        const FBank WrittenBank = DecodeCampaignBank(Storage.Read(Pair->Slot(1 - Pair->LatestIndex)));
        TestTrue(TEXT("The written bank preserves unrelated balances and campaign records"),
            WrittenBank.State.Warehouse.OrderIndependentCompareEqual(ExpectedWarehouse)
            && HasSameCampaignRecords(Prior.State, WrittenBank.State));
        if (Pair == &Rescue)
        {
            TestTrue(TEXT("The written bank records Table II and exactly one construction receipt"),
                WrittenBank.State.CampBuildings.ExpeditionTableLevel == 2
                && WrittenBank.State.CampBuildings.LivingShelterLevel == 0
                && WrittenBank.State.CampConstructionPurchaseReceipts.Num() == 1
                && WrittenBank.State.CampConstructionPurchaseReceipts[0].OperationId == TablePurchaseOperation);

            const FString MixedDir = FPaths::Combine(Root, TEXT("Mixed"));
            if (!TestTrue(TEXT("Create the isolated mixed-version export directory"),
                IFileManager::Get().MakeDirectory(*MixedDir, true)))
            {
                return false;
            }
            for (int32 Index = 0; Index < 2; ++Index)
            {
                const FString Filename = FPaths::Combine(MixedDir, Pair->Slot(Index) + TEXT(".sav"));
                if (!TestTrue(TEXT("Export physical bank ") + Filename,
                    FFileHelper::SaveArrayToFile(Storage.Read(Pair->Slot(Index)).Bytes, *Filename)))
                {
                    return false;
                }
            }
        }
        else
        {
            TestTrue(TEXT("Unrelated migration does not construct buildings"), HasDefaultConstruction(WrittenBank.State));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorConstructionMixedV12ColdReplayTest,
    "GirlSavior.Save.Campaign.Construction.MixedV12ColdReplay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorConstructionMixedV12ColdReplayTest::RunTest(const FString& Parameters)
{
    FString Root;
    if (!FParse::Value(FCommandLine::Get(), FixtureSwitch, Root)
        || !FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorConstructionColdReplay")))
    {
        AddInfo(TEXT("For cold replay, pass -GirlSaviorConstructionColdReplay and the genuine v11 fixture root in a fresh process."));
        return true;
    }

    const auto* Camp = LoadCamp();
    FConstructionCompatibilityPair Mixed;
    if (!TestTrue(TEXT("Load the authored Camp and its weapon table"), Camp && Camp->WeaponTable)
        || !Mixed.Read(*this, FPaths::Combine(Root, TEXT("Mixed")), 11, 12))
    {
        return false;
    }
    auto Campaign = NewCampaign();
    FText Error;
    const FGuid DiskNamespace = FGuid::NewGuid();
    const FString DiskPrefix = TEXT("CampaignTest_") + DiskNamespace.ToString(EGuidFormats::Digits);
    auto Disk = MakeGirlSaviorLocalCampaignSlotStorage(DiskPrefix, Error);
    if (!TestTrue(TEXT("Acquire an isolated local storage namespace"), Disk.IsValid()))
    {
        AddInfo(Error.ToString());
        return false;
    }
    const FString DiskSlots[] = {DiskPrefix + TEXT("_A"), DiskPrefix + TEXT("_B")};
    for (int32 Index = 0; Index < Mixed.Original.Num(); ++Index)
    {
        if (!TestTrue(TEXT("Copy the retained bytes into the isolated local save slots"),
            Disk->Read(DiskSlots[Index]).Status == EGirlSaviorSlotReadStatus::Missing
            && Disk->Write(DiskSlots[Index], Mixed.Original[Index].Bytes)))
        {
            return false;
        }
    }
    auto* Storage = Disk.Get();
    Campaign->SetStorageForTests(MoveTemp(Disk), DiskNamespace);
    const auto BanksUnchanged = [&]()
    {
        return Storage->Read(DiskSlots[0]).Bytes == Mixed.Original[0].Bytes
            && Storage->Read(DiskSlots[1]).Bytes == Mixed.Original[1].Bytes;
    };
    if (!TestEqual(TEXT("Open physical v11/v12 pair in a new campaign subsystem"),
        Campaign->EnsureCampaignLoaded(*Camp->WeaponTable, Error), EGirlSaviorCampaignLoadStatus::Ready))
    {
        AddInfo(Error.ToString());
        return false;
    }
    const auto* Committed = Campaign->GetCommittedCampaignState();
    if (!TestTrue(TEXT("The mixed pair selects Table II and its single receipt"),
        Committed && Committed->CampBuildings.ExpeditionTableLevel == 2 && Committed->CampBuildings.LivingShelterLevel == 0
        && Committed->CampConstructionPurchaseReceipts.Num() == 1 && Campaign->GetGeneration() == Mixed.Latest().Generation))
    {
        return false;
    }
    TestTrue(TEXT("Cold open preserves both physical bank bytes"), BanksUnchanged());
    TestEqual(TEXT("Repeat the exact purchase after restarting"),
        Campaign->TryCommitCampConstructionPurchase(*Camp, TablePurchase(Mixed.Latest().CampaignId), Error),
        ECommit::AlreadyApplied);
    TestTrue(TEXT("Cold replay leaves both physical banks, generation and wallet unchanged"),
        BanksUnchanged() && Campaign->GetGeneration() == Mixed.Latest().Generation
        && Campaign->GetCommittedCampaignState()->Warehouse.OrderIndependentCompareEqual(Mixed.Latest().State.Warehouse));

    auto RecoveryCampaign = NewCampaign();
    auto& RecoveryStorage = *Mixed.AttachStorage(*RecoveryCampaign);
    auto& DamagedBytes = RecoveryStorage.Banks.FindChecked(Mixed.Slot(1 - Mixed.LatestIndex));
    DamagedBytes[0] ^= 1;
    if (!TestEqual(TEXT("Damaged v11 companion requires explicit recovery"),
            RecoveryCampaign->EnsureCampaignLoaded(*Camp->WeaponTable, Error), EGirlSaviorCampaignLoadStatus::RecoveryRequired))
    {
        return false;
    }
    const auto* Recovery = RecoveryCampaign->GetRecoveryOffer();
    if (!TestTrue(TEXT("Recovery identifies the valid v12 purchase bank"),
            Recovery && Recovery->CampaignId == Mixed.Latest().CampaignId && Recovery->Generation == Mixed.Latest().Generation))
    {
        return false;
    }
    const auto RecoveryOffer = *Recovery;
    if (!TestTrue(TEXT("Confirm recovery of the purchase bank"),
            RecoveryCampaign->ConfirmCampaignRecovery(*Camp->WeaponTable, RecoveryOffer, Error)))
    {
        return false;
    }
    const auto* Recovered = RecoveryCampaign->GetCommittedCampaignState();
    TestTrue(TEXT("Recovery leaves the durable purchase and warehouse intact without a write"),
        Recovered && Recovered->CampBuildings.ExpeditionTableLevel == 2 && Recovered->CampConstructionPurchaseReceipts.Num() == 1
        && Recovered->Warehouse.OrderIndependentCompareEqual(Mixed.Latest().State.Warehouse)
        && RecoveryStorage.WriteAttempts == 0);
    return true;
}
}

#endif
