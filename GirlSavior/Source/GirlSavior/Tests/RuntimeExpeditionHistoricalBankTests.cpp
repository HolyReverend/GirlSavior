#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Find.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveCodec.h"

namespace
{
struct FHistoricalBankFixture
{
    const TCHAR* Name;
    const TCHAR* SavedRelativePath;
    int32 CampaignSchema;
    int32 CheckpointVersion;
    bool bGenerated;
    int32 CrossTargetTextDiagnostics = 0;
};

constexpr FHistoricalBankFixture HistoricalBanks[] = {
    {TEXT("AuthoredReconV6"), TEXT("ExpeditionRoomFormation/36/Cooked/GatheringRecon/Recon1/MainMenuLegacy/MainMenuContinue/Banks/")
        TEXT("CampaignTest_235E645C58C14144BC983089929C5574_B.sav"), 13, 6, false, 10},
    {TEXT("GeneratedLioraV5"), TEXT("SmallExpeditionRooms/34/QA/CookedLegacyExtra01/Cold-LegacyOriginalV5/User/Saved/SaveGames/")
        TEXT("CampaignTest_DE587E2AD1BD4922BC21FDDF9D28B38D_A.sav"), 11, 5, true},
    {TEXT("GeneratedLioraV8"), TEXT("SmallExpeditionRooms/34/QA/CookedLegacyExtra01/Cold-LegacyOriginalV8/User/Saved/SaveGames/")
        TEXT("CampaignTest_07AF3D4CB4BE42978A4E227177AB46D7_A.sav"), 17, 8, true},
    {TEXT("GeneratedLioraV9"), TEXT("ExpeditionEncounterRebalance/37/BatchFollowup/RenderedQA/LioraColdV9/User/Saved/SaveGames/")
        TEXT("CampaignTest_FD73211FCA5A4B19AF8B3509C3FF0A48_B.sav"), 19, 9, true},
    {TEXT("GeneratedGatheringV10"), TEXT("ExpeditionEncounterRebalance/37/BatchFollowup/RenderedQA/GatheringColdV10/User/Saved/SaveGames/")
        TEXT("CampaignTest_59B7AF1167FE43C4B716B154357FB15F_B.sav"), 19, 10, true},
};
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FGirlSaviorRuntimeHistoricalBanks, "GirlSavior.ExpeditionRuntimeGeneration.Checkpoint.HistoricalBanks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FGirlSaviorRuntimeHistoricalBanks::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorStep39ReadLegacyBanks")))
    {
        for (const auto& Fixture : HistoricalBanks)
        {
            OutBeautifiedNames.Add(Fixture.Name);
            OutTestCommands.Add(Fixture.Name);
        }
    }
}

bool FGirlSaviorRuntimeHistoricalBanks::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::CampaignStorage;
    const auto* Fixture = Algo::FindByPredicate(HistoricalBanks, [&Parameters](const auto& Entry) { return Parameters == Entry.Name; });
    if (!TestNotNull(TEXT("Known historical bank fixture"), Fixture))
    {
        return false;
    }

    const FString Path = FPaths::ProjectDir() / TEXT("Saved") / Fixture->SavedRelativePath;
    TArray<uint8> OriginalBytes;
    if (!TestTrue(TEXT("The retained original bank is readable"), FFileHelper::LoadFileToArray(OriginalBytes, *Path)))
    {
        return false;
    }
    if (Fixture->CrossTargetTextDiagnostics > 0)
    {
        // This cooked fixture's historical result labels use the packaged FText encoding.
        AddExpectedError(TEXT("Failed loading tagged TextProperty /Script/GirlSavior.GirlSaviorExpeditionSettlementBagRow:DisplayName."),
            EAutomationExpectedErrorFlags::Contains, Fixture->CrossTargetTextDiagnostics);
        AddInfo(TEXT("This cross-target check verifies the active route and marker. Historical result labels are covered by same-target checks."));
    }
    const double StartSeconds = FPlatformTime::Seconds();
    auto Bank = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, OriginalBytes});
    const double DecodeMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
    if (!TestTrue(TEXT("Historical header, checksum and values are valid"), Bank.Status == EBankStatus::Valid))
    {
        return false;
    }
    TestEqual(TEXT("Original campaign schema"), Bank.SchemaVersion, Fixture->CampaignSchema);
    const auto* Checkpoint = Bank.State.GetActiveExpeditionCheckpoint();
    if (!TestNotNull(TEXT("The original checkpoint is available"), Checkpoint))
    {
        return false;
    }
    TestEqual(TEXT("The historical record version is preserved"), Checkpoint->RecordVersion, Fixture->CheckpointVersion);
    TestTrue(TEXT("The record remains legacy and retains its authorized route kind"), !Checkpoint->Route.IsRuntimeGenerated()
        && (!Checkpoint->Route.Assembly.Catalog.IsNull() && !Checkpoint->Route.Assembly.bAuthoredFallback) == Fixture->bGenerated);
    const FGirlSaviorExpeditionCheckpoint Expected = *Checkpoint;
    if (!TestTrue(TEXT("The original checkpoint can be written to a new schema bank in memory"), EncodeCampaignBank(Bank)))
    {
        return false;
    }
    const auto Reopened = DecodeCampaignBank({EGirlSaviorSlotReadStatus::Present, MoveTemp(Bank.Bytes)});
    const auto* Reconstructed = Reopened.State.GetActiveExpeditionCheckpoint();
    TestTrue(TEXT("The in-memory upgrade preserves the exact legacy checkpoint"), Reopened.Status == EBankStatus::Valid
        && Reopened.SchemaVersion == UGirlSaviorCampaignSaveGame::CurrentSchemaVersion && Reconstructed && Reconstructed->MatchesIntent(Expected));
    TArray<uint8> VerifiedBytes;
    TestTrue(TEXT("The on-disk fixture remains byte-identical"), FFileHelper::LoadFileToArray(VerifiedBytes, *Path) && VerifiedBytes == OriginalBytes);
    AddInfo(FString::Printf(TEXT("%s: schema %d, record %d, %d bytes, %.2f ms decode, run %s, marker %s"), Fixture->Name,
        Fixture->CampaignSchema, Fixture->CheckpointVersion, OriginalBytes.Num(), DecodeMs,
        *Expected.RunId.ToString(), *Expected.Marker.MarkerId.ToString()));
    return true;
}

#endif
