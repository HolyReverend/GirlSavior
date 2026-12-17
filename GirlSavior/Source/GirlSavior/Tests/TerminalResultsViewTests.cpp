#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveGame.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorTerminalResultsViewTest,
    "GirlSavior.Camp.Results.TerminalVisit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorTerminalResultsViewTest::RunTest(const FString& Parameters)
{
    auto* Camp = NewObject<UGirlSaviorCampDefinition>();
    FGirlSaviorExpeditionReceipt Receipt;
    Receipt.bHasFullReport = true;
    auto& Report = Receipt.Report;
    auto& Request = Report.Request;
    Request.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Request.RunType = EGirlSaviorExpeditionResultRunType::ResourceGathering;
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches;
    Request.Objective.CurrentCount = 1;
    Request.Objective.TargetCount = 2;
    Request.Experience.bHasExperience = true;
    Request.Experience.EarnedExperience.EnemyExperience = 7;
    Report.PriorEnemyExperience = 10;
    Report.LevelAfter.bIsMaxLevel = true;
    auto& Earlier = Report.PriorDeposits.AddDefaulted_GetRef();
    Earlier.MaterialId = TEXT("Material");
    Earlier.DisplayName = FText::FromString(TEXT("Saved material"));
    Earlier.OriginalCount = 12;
    auto& Final = Request.BagRows.Add_GetRef(Earlier);
    Final.OriginalCount = 5;
    Report.RowResults.Add(CalculateExpeditionSettlementRow(Final, Request.Ending));

    const auto Defeat = MakeExpeditionResultView(Receipt, *Camp);
    TestTrue(TEXT("Prior deposits are independent of terminal credit"), Defeat.PriorDeposits.Num() == 1
        && Defeat.PriorDeposits[0].AwardedCount == 12 && Defeat.PriorDeposits[0].Name.EqualTo(Earlier.DisplayName));
    TestTrue(TEXT("Only the final bag is subject to loss"), Defeat.Resources.Num() == 1
        && Defeat.Resources[0].OriginalCount == 5 && Defeat.Resources[0].AwardedCount == 2 && Defeat.Resources[0].LostCount == 3);
    TestTrue(TEXT("All visits count once, unfinished goal grants nothing, capped level has no bar"),
        Defeat.Experience && Defeat.Experience->Total == 17 && Defeat.Experience->Enemies == 17
        && Defeat.Experience->Objective == 0 && !Defeat.Experience->Progress && !Defeat.Experience->ProgressStatus.IsEmpty());

    Request.BagRows.Reset();
    Report.RowResults.Reset();
    Request.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    Request.Objective.CurrentCount = 2;
    Request.Objective.bCompleted = true;
    const auto Early = MakeExpeditionResultView(Receipt, *Camp);
    TestTrue(TEXT("Empty final bag retains earlier transfers"), Early.Resources.IsEmpty() && Early.PriorDeposits.Num() == 1);
    Request.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    TestTrue(TEXT("Completed early delivery is a success"), Early.OutcomeTitle.EqualTo(MakeExpeditionResultView(Receipt, *Camp).OutcomeTitle));
    return true;
}

#endif
