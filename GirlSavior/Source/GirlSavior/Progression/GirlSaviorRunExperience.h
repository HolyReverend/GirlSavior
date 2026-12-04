#pragma once

#include "Progression/GirlSaviorProgressionRules.h"

struct FGirlSaviorExpeditionExperienceReceipt;

enum class EGirlSaviorExperienceSource : uint8
{
    Enemy,
    Objective
};

struct FGirlSaviorExperienceAward
{
    EGirlSaviorExperienceSource Source;
    int64 AwardedExperience;
    FText EnemyName;
    FGirlSaviorHeroLevelView Before;
    FGirlSaviorHeroLevelView After;
    int32 LastUnlockedRank = 0;
};

class FGirlSaviorRunExperience
{
public:
    bool Initialize(FGuid InRunId, int64 InStartingExperience, const FGirlSaviorExperienceRules& InRules);
    bool TryRestore(FGuid InRunId, const FGirlSaviorExpeditionExperienceReceipt& Receipt);
    bool IsActive() const { return RunId.IsValid(); }
    int64 GetStartingExperience() const { return StartingExperience; }
    const FGirlSaviorExperienceRules& GetRules() const { return Rules; }
    const FGirlSaviorExperienceTotals& GetEarnedExperience() const { return EarnedExperience; }
    FGirlSaviorHeroLevelView GetLevelView() const;
    TOptional<FGirlSaviorExperienceAward> TryAwardEnemy(const FText& EnemyName = FText::GetEmpty());
    TOptional<FGirlSaviorExperienceAward> TryAwardObjective();

private:
    TOptional<FGirlSaviorExperienceAward> TryAward(EGirlSaviorExperienceSource Source, int32 Amount, int64& SourceTotal,
        const FText& EnemyName);

    FGuid RunId;
    int64 StartingExperience = 0;
    FGirlSaviorExperienceRules Rules;
    FGirlSaviorExperienceTotals EarnedExperience;
};
