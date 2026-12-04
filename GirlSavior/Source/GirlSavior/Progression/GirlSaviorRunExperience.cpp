#include "Progression/GirlSaviorRunExperience.h"
#include "Progression/GirlSaviorExpeditionSettlementTypes.h"

bool FGirlSaviorRunExperience::TryRestore(FGuid InRunId, const FGirlSaviorExpeditionExperienceReceipt& Receipt)
{
    int64 FinalExperience = 0;
    FGirlSaviorRunExperience Restored;
    if (!Receipt.bHasExperience || !Receipt.TryGetFinalExperience(Receipt.EarnedExperience.ObjectiveExperience > 0, FinalExperience)
        || !Restored.Initialize(InRunId, Receipt.StartingExperience, Receipt.Rules))
    {
        return false;
    }
    Restored.EarnedExperience = Receipt.EarnedExperience;
    *this = Restored;
    return true;
}

bool FGirlSaviorRunExperience::Initialize(FGuid InRunId, int64 InStartingExperience,
    const FGirlSaviorExperienceRules& InRules)
{
    if (IsActive() || !InRunId.IsValid() || InStartingExperience < 0 || !InRules.IsValid())
    {
        return false;
    }
    RunId = InRunId;
    StartingExperience = InStartingExperience;
    Rules = InRules;
    return true;
}

FGirlSaviorHeroLevelView FGirlSaviorRunExperience::GetLevelView() const
{
    return Rules.ProjectHeroLevel(StartingExperience + EarnedExperience.EnemyExperience + EarnedExperience.ObjectiveExperience);
}

TOptional<FGirlSaviorExperienceAward> FGirlSaviorRunExperience::TryAwardEnemy(const FText& EnemyName)
{
    return TryAward(EGirlSaviorExperienceSource::Enemy, Rules.ExperiencePerEnemy, EarnedExperience.EnemyExperience, EnemyName);
}

TOptional<FGirlSaviorExperienceAward> FGirlSaviorRunExperience::TryAwardObjective()
{
    if (EarnedExperience.ObjectiveExperience > 0)
    {
        return {};
    }
    return TryAward(EGirlSaviorExperienceSource::Objective, Rules.ExperiencePerObjective,
        EarnedExperience.ObjectiveExperience, FText::GetEmpty());
}

TOptional<FGirlSaviorExperienceAward> FGirlSaviorRunExperience::TryAward(EGirlSaviorExperienceSource Source, int32 Amount,
    int64& SourceTotal, const FText& EnemyName)
{
    const int64 CurrentExperience = StartingExperience + EarnedExperience.EnemyExperience + EarnedExperience.ObjectiveExperience;
    if (!IsActive() || CurrentExperience > MAX_int64 - Amount)
    {
        return {};
    }
    const auto Before = Rules.ProjectHeroLevel(CurrentExperience);
    SourceTotal += Amount;
    const auto After = Rules.ProjectHeroLevel(CurrentExperience + Amount);
    return FGirlSaviorExperienceAward{Source, Amount, EnemyName, Before, After,
        Rules.GetLastUnlockedRank(Before.Level, After.Level)};
}
