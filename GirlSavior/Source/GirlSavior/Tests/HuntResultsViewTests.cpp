#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveGame.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHuntResultsViewTest, "GirlSavior.Camp.Results.HuntTargetPresentation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHuntResultsViewTest::RunTest(const FString& Parameters)
{
    auto* Camp = NewObject<UGirlSaviorCampDefinition>();
    Camp->ExpeditionCatalog = NewObject<UGirlSaviorExpeditionCatalog>(Camp);
    auto* Hunt = NewObject<UGirlSaviorExpeditionDefinition>(Camp->ExpeditionCatalog);
    Hunt->MissionId = TEXT("Hunt.Stonebreaker");
    Hunt->Mode = EGirlSaviorExpeditionMode::Hunt;
    Hunt->Hunt.TargetInstanceId = TEXT("Hunt.Stonebreaker.Marked");
    Hunt->Hunt.TargetDisplayName = NSLOCTEXT("HuntResultsTest", "Stonebreaker", "Камнелом");
    Camp->ExpeditionCatalog->Expeditions.Add(Hunt);

    FGirlSaviorExpeditionReceipt Receipt;
    Receipt.bHasFullReport = true;
    auto& Request = Receipt.Report.Request;
    Request.MissionId = Hunt->MissionId;
    Request.MissionName = NSLOCTEXT("HuntResultsTest", "Hunt", "Охота на Камнелома");
    Request.RunType = EGirlSaviorExpeditionResultRunType::Hunt;
    Request.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::MarkedEliteDefeat;
    Request.Objective.ObjectiveId = Hunt->Hunt.TargetInstanceId;
    Request.Objective.CurrentCount = Request.Objective.TargetCount = 1;
    Request.Objective.bCompleted = true;

    const auto Completed = MakeExpeditionResultView(Receipt, *Camp);
    TestEqual(TEXT("Hunt is labeled by mission type"), Completed.MissionType.ToString(), FString(TEXT("Охота")));
    TestTrue(TEXT("Completed Hunt displays the authored target name"), Completed.ObjectiveDescription.ToString().Contains(
        Hunt->Hunt.TargetDisplayName.ToString()));

    Request.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    Request.Objective.CurrentCount = 0;
    Request.Objective.bCompleted = false;
    Request.Objective.ObjectiveId = TEXT("Hunt.Stonebreaker.PreviousTarget");
    const auto Historical = MakeExpeditionResultView(Receipt, *Camp);
    TestFalse(TEXT("Incomplete Hunt displays an incomplete objective"), Historical.bObjectiveComplete);
    TestTrue(TEXT("Changed target uses the localized generic label"), Historical.ObjectiveDescription.ToString().Contains(
        TEXT("Отмеченная цель")));
    TestFalse(TEXT("Changed target cannot inherit another target name"), Historical.ObjectiveDescription.ToString().Contains(
        Hunt->Hunt.TargetDisplayName.ToString()));
    return true;
}

#endif
