#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Progression/GirlSaviorExpeditionSettlementTypes.h"
#include "Progression/GirlSaviorRunExperience.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionExperienceTest, "GirlSavior.Progression.Experience.Rules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionExperienceTest::RunTest(const FString& Parameters)
{
    const FGirlSaviorExperienceRules Rules;
    TestTrue(TEXT("The initial rules are valid"), Rules.IsValid());
    TestEqual(TEXT("59 XP is level 1"), Rules.ProjectHeroLevel(59).Level, 1);
    TestEqual(TEXT("60 XP is level 2"), Rules.ProjectHeroLevel(60).Level, 2);

    FGirlSaviorRunExperience Run;
    TestFalse(TEXT("Standalone cannot award experience"), Run.TryAwardEnemy().IsSet());
    TestTrue(TEXT("Initialize a managed run"), Run.Initialize(FGuid::NewGuid(), 238, Rules));
    const auto Objective = Run.TryAwardObjective();
    if (!TestTrue(TEXT("The objective awards once"), Objective.IsSet()))
    {
        return false;
    }
    TestEqual(TEXT("The objective award is 30"), Objective->AwardedExperience, int64(30));
    TestEqual(TEXT("Previous level is 4"), Objective->Before.Level, 4);
    TestEqual(TEXT("Resulting level is 5"), Objective->After.Level, 5);
    TestEqual(TEXT("Crossing level 5 opens rank II"), Objective->LastUnlockedRank, 2);
    TestEqual(TEXT("Remaining XP crosses the threshold"), Objective->After.ExperienceIntoLevel, int64(28));
    TestFalse(TEXT("The objective is deduplicated"), Run.TryAwardObjective().IsSet());
    TestTrue(TEXT("Enemy awards remain independent"), Run.TryAwardEnemy().IsSet());
    TestEqual(TEXT("One enemy XP"), Run.GetEarnedExperience().EnemyExperience, int64(1));
    TestEqual(TEXT("Thirty objective XP"), Run.GetEarnedExperience().ObjectiveExperience, int64(30));

    const FGuid ResumeRunId = FGuid::NewGuid();
    const FGirlSaviorExpeditionExperienceReceipt Checkpoint{true, 238, Run.GetEarnedExperience(), Rules};
    FGirlSaviorRunExperience Resumed;
    TestTrue(TEXT("Restore the frozen starting XP, rules and source totals"), Resumed.TryRestore(ResumeRunId, Checkpoint));
    TestEqual(TEXT("Restore projects the same level"), Resumed.GetLevelView().Level, Run.GetLevelView().Level);
    TestFalse(TEXT("Restoring a credited objective cannot award it again"), Resumed.TryAwardObjective().IsSet());
    TestTrue(TEXT("A subsequent kill credits XP"), Resumed.TryAwardEnemy().IsSet());
    TestEqual(TEXT("Two enemy XP after one resumed kill"), Resumed.GetEarnedExperience().EnemyExperience, int64(2));

    FGirlSaviorRunExperience CapRun;
    TestTrue(TEXT("Initialize at cap"), CapRun.Initialize(FGuid::NewGuid(), 540, Rules));
    TestTrue(TEXT("The hero is at cap"), CapRun.GetLevelView().bIsMaxLevel);
    TestTrue(TEXT("The cap still allows earning XP"), CapRun.TryAwardEnemy().IsSet());
    TestEqual(TEXT("Cap earns XP"), CapRun.GetEarnedExperience().EnemyExperience, int64(1));
    TestEqual(TEXT("XP cannot increase the cap"), CapRun.GetLevelView().Level, 10);

    FGirlSaviorExperienceRules LargeAward = Rules;
    LargeAward.ExperiencePerObjective = 245;
    FGirlSaviorRunExperience MultiLevelRun;
    TestTrue(TEXT("Initialize with a larger authored award"), MultiLevelRun.Initialize(FGuid::NewGuid(), 0, LargeAward));
    const auto LargeObjective = MultiLevelRun.TryAwardObjective();
    TestTrue(TEXT("A single award can cross multiple levels"), LargeObjective.IsSet());
    TestEqual(TEXT("Only the last crossed rank is reported"), LargeObjective->LastUnlockedRank, 2);
    TestEqual(TEXT("Multi-level award reaches level 5"), MultiLevelRun.GetLevelView().Level, 5);
    TestEqual(TEXT("Multi-level award retains remainder"), MultiLevelRun.GetLevelView().ExperienceIntoLevel, int64(5));

    FGirlSaviorRunExperience OverflowRun;
    TestTrue(TEXT("Initialize near the storage limit"), OverflowRun.Initialize(FGuid::NewGuid(), MAX_int64 - 1, Rules));
    TestFalse(TEXT("Overflow is rejected"), OverflowRun.TryAwardObjective().IsSet());
    TestEqual(TEXT("Rejection leaves totals intact"), OverflowRun.GetEarnedExperience().ObjectiveExperience, int64(0));
    TestTrue(TEXT("A valid smaller award still fits"), OverflowRun.TryAwardEnemy().IsSet());
    TestFalse(TEXT("Another award cannot overflow"), OverflowRun.TryAwardEnemy().IsSet());
    const FGirlSaviorExpeditionExperienceReceipt FullReceipt{true, MAX_int64 - 1, OverflowRun.GetEarnedExperience(), Rules};
    int64 ExperienceToBank = 0;
    TestTrue(TEXT("A completed objective at the storage limit can still settle"), FullReceipt.TryGetFinalExperience(true, ExperienceToBank));
    TestEqual(TEXT("Settlement retains the last representable XP"), ExperienceToBank, MAX_int64);
    return true;
}

#endif
