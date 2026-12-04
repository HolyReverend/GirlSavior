#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SizeBox.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorExpeditionExperienceWidget.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Widgets/SWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExperienceHUDTimingTest, "GirlSavior.Progression.Experience.HUDTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExperienceHUDTimingTest::RunTest(const FString& Parameters)
{
    FGirlSaviorExperienceFeedback Feedback;
    FGirlSaviorExperienceAward Enemy{EGirlSaviorExperienceSource::Enemy, 1, FText::FromString(TEXT("Враг")), {}, {}};
    Feedback.ShowAward(Enemy, 10.0);
    Feedback.ShowAward(Enemy, 10.4);
    TestEqual(TEXT("Inclusive grouping boundary"), Feedback.EnemyTotal, int64(2));
    Feedback.ShowAward(Enemy, 10.41);
    TestEqual(TEXT("Window remains anchored to first kill"), Feedback.EnemyTotal, int64(1));
    FGirlSaviorExperienceAward Objective{EGirlSaviorExperienceSource::Objective, 30, {}, {}, {}};
    Objective.After.Level = 5;
    Objective.LastUnlockedRank = 2;
    Feedback.ShowAward(Objective, 11.0);
    TestTrue(TEXT("Independent rows, attained level and last milestone"), !Feedback.EnemyText.IsEmpty()
        && !Feedback.ObjectiveText.IsEmpty() && Feedback.LevelText.ToString().Contains(TEXT("5"))
        && Feedback.RankText.ToString().Contains(TEXT("II")));
    Feedback.Expire(11.92);
    TestTrue(TEXT("Only older row expires"), Feedback.EnemyText.IsEmpty() && !Feedback.ObjectiveText.IsEmpty());
    Feedback.Expire(12.5);
    TestTrue(TEXT("Award rows expire independently of rank notice"), Feedback.ObjectiveText.IsEmpty() && !Feedback.RankText.IsEmpty());
    Feedback.Expire(14.99);
    TestTrue(TEXT("Attained level remains readable"), !Feedback.LevelText.IsEmpty() && !Feedback.RankText.IsEmpty());
    Feedback.Expire(15.0);
    TestTrue(TEXT("Level and rank expire after four game seconds"), Feedback.LevelText.IsEmpty() && Feedback.RankText.IsEmpty() && !Feedback.NextExpiry().IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExperienceHUDCompositionTest, "GirlSavior.Progression.Experience.HUDComposition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExperienceHUDCompositionTest::RunTest(const FString& Parameters)
{
    UClass* AuthoredVitals = LoadClass<UGirlSaviorCombatVitalsWidget>(nullptr,
        TEXT("/Game/Blueprints/Combat/UI/WBP_CombatHUD.WBP_CombatHUD_C"));
    if (!TestNotNull(TEXT("Load the actual HUD Blueprint class"), AuthoredVitals))
    {
        return false;
    }

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    for (UClass* VitalsClass : {UGirlSaviorCombatVitalsWidget::StaticClass(), AuthoredVitals})
    {
        auto* Vitals = CreateWidget<UGirlSaviorCombatVitalsWidget>(World, VitalsClass);
        if (!TestNotNull(TEXT("Create the native or authored vitals widget"), Vitals))
        {
            return false;
        }
        const auto SlateRoot = Vitals->TakeWidget();
        auto* Experience = Vitals->GetExperienceWidget();
        if (!TestNotNull(TEXT("Vitals composition has the experience widget"), Experience))
        {
            return false;
        }
        const auto ExperienceSlate = Experience->TakeWidget();
        const FGirlSaviorExperienceRules Rules;
        Experience->ResetProjection(Rules.ProjectHeroLevel(60));
        TestTrue(TEXT("Initial readout shows the retained level and progress immediately"),
            Experience->GetDisplayedLevel().ToString().Contains(TEXT("0 / 60")));
        TestEqual(TEXT("Experience never handles hit tests"), Experience->GetVisibility(), ESlateVisibility::HitTestInvisible);
        TestTrue(TEXT("Initial projection omits transient award text"), Experience->GetAttainedLevelText().IsEmpty());

        Experience->ResetProjection(Rules.ProjectHeroLevel(540));
        TestTrue(TEXT("Level ten shows the cap label"), Experience->GetDisplayedLevel().ToString().Contains(TEXT("Максимальный уровень")));
        Experience->ShowAward({EGirlSaviorExperienceSource::Enemy, 1, {}, Rules.ProjectHeroLevel(540), Rules.ProjectHeroLevel(541)});
        TestFalse(TEXT("Enemy awards remain visible at cap"), Experience->GetEnemyAwardText().IsEmpty());
        TestTrue(TEXT("Earning at cap does not replay a level gain"), Experience->GetAttainedLevelText().IsEmpty());
        Experience->ResetProjection({});
        TestEqual(TEXT("Removing the run hides presentation immediately"), Experience->GetVisibility(), ESlateVisibility::Collapsed);
        TestTrue(TEXT("Removing the run clears award text"), Experience->GetEnemyAwardText().IsEmpty());
    }
    return true;
}

#endif
