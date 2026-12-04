#pragma once

#include "Blueprint/UserWidget.h"
#include "Progression/GirlSaviorRunExperience.h"
#include "TimerManager.h"
#include "GirlSaviorExpeditionExperienceWidget.generated.h"

class UProgressBar;
class USizeBox;
class UTextBlock;

struct FGirlSaviorExperienceFeedback
{
    void ShowAward(const FGirlSaviorExperienceAward& Award, double Now);
    void Expire(double Now);
    TOptional<double> NextExpiry() const;

    FText EnemyText, ObjectiveText, LevelText, RankText;
    int64 EnemyTotal = 0;
private:
    double GroupStart = 0.0;
    double EnemyExpiry = 0.0, ObjectiveExpiry = 0.0, LevelExpiry = 0.0;
};

FText FormatGirlSaviorRankUnlockHint(int32 Rank);

UCLASS()
class GIRLSAVIOR_API UGirlSaviorExpeditionExperienceWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Experience HUD")
    FText GetDisplayedLevel() const;

    UFUNCTION(BlueprintPure, Category = "Experience HUD")
    FText GetEnemyAwardText() const { return Feedback.EnemyText; }

    UFUNCTION(BlueprintPure, Category = "Experience HUD")
    FText GetObjectiveAwardText() const { return Feedback.ObjectiveText; }

    UFUNCTION(BlueprintPure, Category = "Experience HUD")
    FText GetAttainedLevelText() const { return Feedback.LevelText; }

    UFUNCTION(BlueprintPure, Category = "Experience HUD")
    FText GetRankHintText() const { return Feedback.RankText; }

    void ResetProjection(const TOptional<FGirlSaviorHeroLevelView>& View);
    void ShowAward(const FGirlSaviorExperienceAward& Award);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeDestruct() override;

private:
    void Render();
    void ExpireFeedback();

    TOptional<FGirlSaviorHeroLevelView> Level;
    FGirlSaviorExperienceFeedback Feedback;
    FTimerHandle ExpiryTimer;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LevelLabel;
    UPROPERTY(Transient)
    TObjectPtr<USizeBox> ProgressTrack;
    UPROPERTY(Transient)
    TObjectPtr<UProgressBar> ProgressBar;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> EnemyLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ObjectiveLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> AttainedLevel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RankLabel;
};
