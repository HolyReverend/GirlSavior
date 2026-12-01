#if UE_BUILD_DEVELOPMENT

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"

namespace GirlSavior::CampaignSettlementProbe
{
DEFINE_LOG_CATEGORY_STATIC(LogCampaignSettlementProbe, Log, All);

const FName TestResourceId(TEXT("SaveTest.Ore"));
const FName TestMissionId(TEXT("SaveTest.Settlement"));
const FGuid TestRunId(0x2D147BF1, 0xB0944198, 0x8F419159, 0x68FEB0A4);
constexpr int32 TestResourceCount = 7;

bool Fail(const TCHAR* Check, const FText& Error = FText::GetEmpty())
{
    UE_LOG(LogCampaignSettlementProbe, Error, TEXT("S3 SETTLEMENT FAIL %s %s"), Check, *Error.ToString());
    if (!GIsEditor)
    {
        FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("CampaignSettlementProbe"));
    }
    return false;
}

bool HasTestSettlement(const FGirlSaviorCampaignState* State)
{
    if (!State || State->Warehouse.Num() != 1 || State->Warehouse.FindRef(TestResourceId) != TestResourceCount
        || State->ExpeditionReceipts.Num() != 1)
    {
        return false;
    }
    const FGirlSaviorExpeditionReceipt& Receipt = State->ExpeditionReceipts[0];
    return Receipt.RunId == TestRunId && Receipt.MissionId == TestMissionId
        && Receipt.Outcome == EGirlSaviorExpeditionOutcome::Extracted && Receipt.ExtractedWeaponId.IsNone()
        && Receipt.ResourceCredits.Num() == 1 && Receipt.ResourceCredits.FindRef(TestResourceId) == TestResourceCount;
}

bool Run(UWorld& World, const UDataTable& WeaponTable, const FString& ProfileNamespace, bool bWrite)
{
    using ECommit = EGirlSaviorCampaignCommitResult;
    const FString CampaignPrefix = TEXT("CampaignTest_") + ProfileNamespace;
    const FString LegacyPrefix = TEXT("WeaponProfileTest_") + ProfileNamespace;
    const bool bCampaignAExists = UGameplayStatics::DoesSaveGameExist(CampaignPrefix + TEXT("_A"), 0);
    if (bCampaignAExists == bWrite || UGameplayStatics::DoesSaveGameExist(CampaignPrefix + TEXT("_B"), 0)
        || UGameplayStatics::DoesSaveGameExist(LegacyPrefix + TEXT("_A"), 0)
        || UGameplayStatics::DoesSaveGameExist(LegacyPrefix + TEXT("_B"), 0))
    {
        return Fail(TEXT("Expected a fresh Write namespace or its single persisted bank for Read."));
    }

    auto* Campaign = UGameInstance::GetSubsystem<UGirlSaviorCampaignSaveSubsystem>(World.GetGameInstance());
    FText Error;
    if (!Campaign || Campaign->EnsureCampaignLoaded(WeaponTable, Error) != EGirlSaviorCampaignLoadStatus::Ready)
    {
        return Fail(TEXT("Could not load the isolated campaign."), Error);
    }
    const FGuid CampaignId = Campaign->GetCampaignId();
    const int64 InitialGeneration = Campaign->GetGeneration();
    if (!CampaignId.IsValid() || (bWrite ? InitialGeneration != 0
        : InitialGeneration != 1 || !HasTestSettlement(Campaign->GetCommittedCampaignState())))
    {
        return Fail(TEXT("The initial generation, warehouse, or receipt is incorrect."));
    }

    const TSet<FName> TestResourceCatalog{TestResourceId};
    FGirlSaviorExpeditionReceipt Settlement;
    Settlement.RunId = TestRunId;
    Settlement.MissionId = TestMissionId;
    Settlement.ResourceCredits.Add(TestResourceId, TestResourceCount);
    const ECommit Result = Campaign->TryCommitLegacyExpeditionCredits(WeaponTable, CampaignId, Settlement,
        TestResourceCatalog, Error);
    if (Result != (bWrite ? ECommit::Applied : ECommit::AlreadyApplied)
        || Campaign->GetGeneration() != 1 || !HasTestSettlement(Campaign->GetCommittedCampaignState()))
    {
        return Fail(TEXT("The settlement did not produce exactly one verified credit and one receipt."), Error);
    }
    if (!bWrite)
    {
        Settlement.ResourceCredits[TestResourceId] = TestResourceCount + 1;
        if (Campaign->TryCommitLegacyExpeditionCredits(WeaponTable, CampaignId, Settlement, TestResourceCatalog, Error)
                != ECommit::Rejected
            || Campaign->GetGeneration() != InitialGeneration || !HasTestSettlement(Campaign->GetCommittedCampaignState()))
        {
            return Fail(TEXT("A different reward under the same run ID changed the verified settlement."), Error);
        }
    }

    UE_LOG(LogCampaignSettlementProbe, Display,
        TEXT("S3 SETTLEMENT PASS mode=%s generation=%lld credits=%d receipts=1 campaign=%s run=%s replay=%s"),
        bWrite ? TEXT("Write") : TEXT("Read"), Campaign->GetGeneration(), TestResourceCount,
        *CampaignId.ToString(), *TestRunId.ToString(), bWrite ? TEXT("Applied") : TEXT("AlreadyApplied conflict=Rejected"));
    if (!GIsEditor)
    {
        FPlatformMisc::RequestExitWithStatus(false, 0, TEXT("CampaignSettlementProbe"));
    }
    return true;
}

FAutoConsoleCommandWithWorldAndArgs TestCampaignSettlement(TEXT("GirlSavior.TestCampaignSettlement"),
    TEXT("Verify a resource settlement across launches. Use Write or Read and an isolated weapon test profile GUID."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld*)
    {
        FString NamespaceArg;
        FGuid ProfileId;
        if (Args.Num() != 1 || (Args[0] != TEXT("Write") && Args[0] != TEXT("Read"))
            || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), NamespaceArg)
            || !FGuid::ParseExact(NamespaceArg, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid()
            || FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponPlaytest")))
        {
            Fail(TEXT("Use Write or Read and an isolated profile GUID without playtest provisioning."));
            return;
        }
        const double Deadline = FPlatformTime::Seconds() + 20.0;
        const bool bWrite = Args[0] == TEXT("Write");
        const FString ProfileNamespace = ProfileId.ToString(EGuidFormats::Digits);
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Deadline, bWrite, ProfileNamespace](float)
        {
            for (const auto& Context : GEngine->GetWorldContexts())
            {
                UWorld* World = Context.World();
                if (!World || World->WorldType != EWorldType::Game || !World->GetGameInstance())
                {
                    continue;
                }
                for (TActorIterator<AGirlSaviorExpeditionTable> It(World); It; ++It)
                {
                    const auto* Catalog = It->GetCatalog();
                    if (Catalog && Catalog->WeaponTable)
                    {
                        Run(*World, *Catalog->WeaponTable, ProfileNamespace, bWrite);
                        return false;
                    }
                }
            }
            if (FPlatformTime::Seconds() > Deadline)
            {
                return Fail(TEXT("A game world with the Camp weapon table did not load."));
            }
            return true;
        }), 0.1f);
    }));
}

#endif
