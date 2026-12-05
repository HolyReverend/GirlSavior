#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Support/GirlSaviorHeroineDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionResultsViewTest,
    "GirlSavior.Camp.Results.CommittedPresentation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionResultsViewTest::RunTest(const FString& Parameters)
{
    auto* Camp = NewObject<UGirlSaviorCampDefinition>();
    FGirlSaviorExpeditionReceipt Receipt;
    Receipt.bHasFullReport = true;
    auto& Report = Receipt.Report;
    auto& Request = Report.Request;
    Request.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Request.RunType = EGirlSaviorExpeditionResultRunType::Weapon;
    Request.MissionName = FText::FromString(TEXT("Test weapon expedition"));
    Request.DeathCause = FText::FromString(TEXT("Test lethal cause"));
    Request.Objective.bCompleted = true;

    auto& Resource = Request.BagRows.AddDefaulted_GetRef();
    Resource.MaterialId = TEXT("TestMaterial");
    Resource.DisplayName = FText::FromString(TEXT("Saved material name"));
    Resource.OriginalCount = 1;
    Report.RowResults.Add(CalculateExpeditionSettlementRow(Resource, Request.Ending));
    auto& Find = Request.BagRows.AddDefaulted_GetRef();
    Find.Find.DefinitionId = TEXT("TestWeapon");
    Find.DisplayName = FText::FromString(TEXT("Saved find name"));
    Report.RowResults.Add(CalculateExpeditionSettlementRow(Find, Request.Ending));

    const auto Defeat = MakeExpeditionResultView(Receipt, *Camp);
    TestTrue(TEXT("Death retains the independent completed objective"), Defeat.bObjectiveComplete);
    TestTrue(TEXT("Death cause comes from the committed receipt"), Defeat.DeathCause.EqualTo(Request.DeathCause));
    TestTrue(TEXT("A missing catalog definition keeps the persisted names"),
        Defeat.Resources.Num() == 1 && Defeat.Resources[0].Name.EqualTo(Request.BagRows[0].DisplayName)
        && Defeat.Finds.Num() == 1 && Defeat.Finds[0].Name.EqualTo(Find.DisplayName));
    TestTrue(TEXT("A fully lost row still shows the original, zero award and loss"),
        Defeat.Resources.Num() == 1 && Defeat.Resources[0].OriginalCount == 1
        && Defeat.Resources[0].AwardedCount == 0 && Defeat.Resources[0].LostCount == 1);
    TestTrue(TEXT("A lost find remains a row without an unlock"),
        Defeat.Finds.Num() == 1 && Defeat.Finds[0].bLostFind && Defeat.Unlocks.IsEmpty());

    Request.Ending = EGirlSaviorExpeditionEnding::FinalExit;
    Report.RowResults[0] = CalculateExpeditionSettlementRow(Request.BagRows[0], Request.Ending);
    Report.RowResults[1] = CalculateExpeditionSettlementRow(Find, Request.Ending);
    Report.NewlyUnlockedWeaponId = Find.Find.DefinitionId;
    const auto Success = MakeExpeditionResultView(Receipt, *Camp);
    TestTrue(TEXT("Final exit shows zero loss and no cause"),
        Success.Resources.Num() == 1 && Success.Resources[0].AwardedCount == 1
        && Success.Resources[0].LostCount == 0 && Success.DeathCause.IsEmpty());
    TestTrue(TEXT("Only a newly unlocked find appears in the unlock section"),
        Success.Finds.Num() == 1 && !Success.Finds[0].bLostFind && Success.Unlocks.Num() == 1
        && Success.Unlocks[0].Name.EqualTo(Find.DisplayName));

    Request.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    Request.RunType = EGirlSaviorExpeditionResultRunType::CombatClear;
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::CombatClear;
    Request.Objective.CurrentCount = 1;
    Request.Objective.TargetCount = 3;
    Request.Objective.bCompleted = false;
    Request.BagRows.Empty();
    Report.RowResults.Empty();
    Report.NewlyUnlockedWeaponId = NAME_None;
    const auto Early = MakeExpeditionResultView(Receipt, *Camp);
    TestFalse(TEXT("Early return leaves an unfinished objective visible"), Early.bObjectiveComplete);
    TestTrue(TEXT("Combat objective includes the persisted count and roster size"),
        Early.ObjectiveDescription.ToString().Contains(TEXT("1")) && Early.ObjectiveDescription.ToString().Contains(TEXT("3")));
    TestTrue(TEXT("Empty bag and future sections have no values"), Early.Resources.IsEmpty() && Early.Finds.IsEmpty()
        && Early.Unlocks.IsEmpty() && !Early.Experience.IsSet() && Early.WarehouseStatus.IsEmpty());

    FGirlSaviorExpeditionReceipt XPReceipt = Receipt;
    auto& XPReport = XPReceipt.Report;
    auto& SavedXP = XPReport.Request.Experience;
    SavedXP.bHasExperience = true;
    SavedXP.EarnedExperience.EnemyExperience = 24;
    SavedXP.EarnedExperience.ObjectiveExperience = 30;
    XPReport.LevelBefore.Level = 4;
    XPReport.LevelAfter.Level = 5;
    XPReport.LevelAfter.ExperienceIntoLevel = 28;
    XPReport.LevelAfter.ExperienceForNextLevel = 60;
    const auto Awarded = MakeExpeditionResultView(XPReceipt, *Camp).Experience;
    TestTrue(TEXT("Saved projection supplies source split, exact progress and rank hint"),
        Awarded && Awarded->Total == 54 && Awarded->Enemies == 24 && Awarded->Objective == 30
        && Awarded->Progress.IsSet() && FMath::IsNearlyEqual(*Awarded->Progress, 28.f/60.f)
        && Awarded->RankHint.ToString().Contains(TEXT("II")));
    XPReport.LevelAfter.bIsMaxLevel = true;
    XPReport.LevelAfter.Level = 10;
    SavedXP.EarnedExperience.EnemyExperience = int64(MAX_int32) + 1;
    const auto Capped = MakeExpeditionResultView(XPReceipt, *Camp).Experience;
    TestTrue(TEXT("Capped result retains 64-bit earnings and replaces the bar with a label"),
        Capped && Capped->Total == int64(MAX_int32) + 31 && !Capped->Progress.IsSet() && !Capped->ProgressStatus.IsEmpty());

    auto* Heroine = NewObject<UGirlSaviorHeroineDefinition>();
    Heroine->HeroineId = TEXT("Liora");
    Heroine->DisplayName = FText::FromString(TEXT("Test heroine name"));
    Heroine->Portrait = NewObject<UTexture2D>();
    Camp->Roster.Add(Heroine);
    Request.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Request.RunType = EGirlSaviorExpeditionResultRunType::HeroineRescue;
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::HeroineRescue;
    Request.Objective.ObjectiveId = Heroine->HeroineId;
    Request.Objective.bCompleted = true;
    const auto RescueAfterDefeat = MakeExpeditionResultView(Receipt, *Camp);
    TestTrue(TEXT("A committed rescue shows the roster name and portrait alongside defeat"),
        RescueAfterDefeat.bObjectiveComplete && RescueAfterDefeat.DeathCause.EqualTo(Request.DeathCause)
        && RescueAfterDefeat.RescuedHeroineName.EqualTo(Heroine->DisplayName)
        && RescueAfterDefeat.RescuedHeroinePortrait == Heroine->Portrait
        && !RescueAfterDefeat.ObjectiveDescription.IsEmpty());

    Camp->Roster.Reset();
    const auto MissingHistoricalHeroine = MakeExpeditionResultView(Receipt, *Camp);
    TestTrue(TEXT("An unavailable historical heroine keeps a generic successful objective"),
        MissingHistoricalHeroine.bObjectiveComplete && MissingHistoricalHeroine.RescuedHeroineName.IsEmpty()
        && !MissingHistoricalHeroine.RescuedHeroinePortrait
        && MissingHistoricalHeroine.ObjectiveDescription.EqualTo(RescueAfterDefeat.ObjectiveDescription));

    Camp->Roster.Add(Heroine);
    Camp->Roster.Add(Heroine);
    const auto AmbiguousHeroine = MakeExpeditionResultView(Receipt, *Camp);
    TestTrue(TEXT("A duplicate roster ID also uses the generic successful objective"),
        AmbiguousHeroine.bObjectiveComplete && AmbiguousHeroine.RescuedHeroineName.IsEmpty()
        && !AmbiguousHeroine.RescuedHeroinePortrait);
    Camp->Roster.Pop();

    Request.Objective.bCompleted = false;
    const auto FailedRescue = MakeExpeditionResultView(Receipt, *Camp);
    TestTrue(TEXT("An incomplete rescue has generic failure text without roster presentation"),
        !FailedRescue.bObjectiveComplete && FailedRescue.RescuedHeroineName.IsEmpty()
        && !FailedRescue.RescuedHeroinePortrait && !FailedRescue.ObjectiveDescription.IsEmpty()
        && !FailedRescue.ObjectiveDescription.EqualTo(RescueAfterDefeat.ObjectiveDescription));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorGatheringResultsViewTest,
    "GirlSavior.Camp.Results.ResourceGatheringProgress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorGatheringResultsViewTest::RunTest(const FString& Parameters)
{
    auto* Camp = NewObject<UGirlSaviorCampDefinition>();
    FGirlSaviorExpeditionReceipt Receipt;
    Receipt.bHasFullReport = true;
    auto& Request = Receipt.Report.Request;
    Request.RunType = EGirlSaviorExpeditionResultRunType::ResourceGathering;
    Request.Ending = EGirlSaviorExpeditionEnding::EarlyExit;
    Request.Objective.Kind = EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches;
    Request.Objective.CurrentCount = 1;
    Request.Objective.TargetCount = 2;
    const auto Early = MakeExpeditionResultView(Receipt, *Camp);
    TestEqual(TEXT("Gathering type"), Early.MissionType.ToString(), FString(TEXT("Сбор ресурсов")));
    TestEqual(TEXT("Early exit retains the partial cache count"), Early.ObjectiveDescription.ToString(),
        FString(TEXT("Открыто отмеченных тайников · 1 из 2")));
    TestFalse(TEXT("One cache leaves the objective incomplete"), Early.bObjectiveComplete);
    TestEqual(TEXT("Early extraction title"), Early.OutcomeTitle.ToString(), FString(TEXT("Досрочный выход")));

    Request.Ending = EGirlSaviorExpeditionEnding::Defeated;
    Request.DeathCause = FText::FromString(TEXT("Test lethal cause"));
    Request.Objective.CurrentCount = 2;
    Request.Objective.bCompleted = true;
    const auto Defeat = MakeExpeditionResultView(Receipt, *Camp);
    TestEqual(TEXT("Defeat retains the completed count"), Defeat.ObjectiveDescription.ToString(),
        FString(TEXT("Открыто отмеченных тайников · 2 из 2")));
    TestTrue(TEXT("Completed gathering and death are shown together"),
        Defeat.bObjectiveComplete && Defeat.DeathCause.EqualTo(Request.DeathCause));
    TestTrue(TEXT("Gathering grants no weapon unlock"), Defeat.Unlocks.IsEmpty());
    return true;
}

#endif
