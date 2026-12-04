#include "Encounters/GirlSaviorExpeditionExperienceWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExperienceHUD"

FText FormatGirlSaviorRankUnlockHint(int32 Rank)
{
    if (Rank < 1)
    {
        return FText::GetEmpty();
    }
    const TCHAR* Numerals[] = {TEXT("I"), TEXT("II"), TEXT("III")};
    const FText Number = Rank <= UE_ARRAY_COUNT(Numerals)
        ? FText::FromString(Numerals[Rank - 1]) : FText::AsNumber(Rank);
    return FText::Format(LOCTEXT("RankHint", "Ранг {0} · улучшения в Лагере"), Number);
}

void FGirlSaviorExperienceFeedback::ShowAward(const FGirlSaviorExperienceAward& Award, double Now)
{
    constexpr double AwardRowSeconds = 1.5;
    constexpr double LevelNoticeSeconds = 4.0;
    if (Award.Source == EGirlSaviorExperienceSource::Enemy)
    {
        const bool bGroup = !EnemyText.IsEmpty() && Now <= GroupStart + 0.4;
        if (!bGroup)
        {
            EnemyTotal = 0;
            GroupStart = Now;
        }
        EnemyTotal += Award.AwardedExperience;
        EnemyExpiry = Now + AwardRowSeconds;
        EnemyText = FText::Format(LOCTEXT("EnemyAward", "Опыт +{0} · {1}"), FText::AsNumber(EnemyTotal),
            bGroup || Award.EnemyName.IsEmpty() ? LOCTEXT("Enemies", "За врагов") : Award.EnemyName);
    }
    else
    {
        ObjectiveText = FText::Format(LOCTEXT("ObjectiveAward", "Опыт +{0} · За цель"), FText::AsNumber(Award.AwardedExperience));
        ObjectiveExpiry = Now + AwardRowSeconds;
    }
    if (Award.After.Level > Award.Before.Level)
    {
        LevelText = FText::Format(LOCTEXT("LevelGain", "Уровень {0}"), FText::AsNumber(Award.After.Level));
        RankText = FormatGirlSaviorRankUnlockHint(Award.LastUnlockedRank);
        LevelExpiry = Now + LevelNoticeSeconds;
    }
}

void FGirlSaviorExperienceFeedback::Expire(double Now)
{
    if (Now >= EnemyExpiry)
    {
        EnemyText = {};
    }
    if (Now >= ObjectiveExpiry)
    {
        ObjectiveText = {};
    }
    if (Now >= LevelExpiry)
    {
        LevelText = {};
        RankText = {};
    }
}

TOptional<double> FGirlSaviorExperienceFeedback::NextExpiry() const
{
    double Earliest = TNumericLimits<double>::Max();
    if (!EnemyText.IsEmpty()) Earliest = EnemyExpiry;
    if (!ObjectiveText.IsEmpty()) Earliest = FMath::Min(Earliest, ObjectiveExpiry);
    if (!LevelText.IsEmpty()) Earliest = FMath::Min(Earliest, LevelExpiry);
    return Earliest == TNumericLimits<double>::Max() ? TOptional<double>() : TOptional<double>(Earliest);
}

TSharedRef<SWidget> UGirlSaviorExpeditionExperienceWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        WidgetTree->RootWidget = Column;
        auto AddLabel = [&](FName Name, bool bBold)
        {
            auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
            Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", 13));
            Label->SetAutoWrapText(true);
            Column->AddChildToVerticalBox(Label)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
            return Label;
        };
        LevelLabel = AddLabel(TEXT("ExperienceLevel"), true);
        ProgressTrack = WidgetTree->ConstructWidget<USizeBox>();
        ProgressTrack->SetHeightOverride(4.f);
        ProgressBar = WidgetTree->ConstructWidget<UProgressBar>();
        FProgressBarStyle Style;
        Style.SetBackgroundImage(FSlateColorBrush(FLinearColor(0.09f, 0.11f, 0.14f)));
        Style.SetFillImage(FSlateColorBrush(FLinearColor::White));
        ProgressBar->SetWidgetStyle(Style);
        ProgressTrack->SetContent(ProgressBar);
        Column->AddChildToVerticalBox(ProgressTrack)->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
        EnemyLabel = AddLabel(TEXT("EnemyExperience"), false);
        ObjectiveLabel = AddLabel(TEXT("ObjectiveExperience"), false);
        AttainedLevel = AddLabel(TEXT("AttainedLevel"), true);
        RankLabel = AddLabel(TEXT("UnlockedRank"), false);
        SetIsFocusable(false);
        Render();
    }
    return Super::RebuildWidget();
}

void UGirlSaviorExpeditionExperienceWidget::ResetProjection(const TOptional<FGirlSaviorHeroLevelView>& View)
{
    if (auto* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ExpiryTimer);
    }
    Feedback = {};
    Level = View;
    Render();
}

void UGirlSaviorExpeditionExperienceWidget::NativeDestruct()
{
    ResetProjection({});
    Super::NativeDestruct();
}

void UGirlSaviorExpeditionExperienceWidget::ShowAward(const FGirlSaviorExperienceAward& Award)
{
    if (auto* World = GetWorld())
    {
        Level = Award.After;
        Feedback.ShowAward(Award, World->GetTimeSeconds());
        ExpireFeedback();
    }
}

void UGirlSaviorExpeditionExperienceWidget::ExpireFeedback()
{
    auto* World = GetWorld();
    if (!World)
    {
        return;
    }
    const double Now = World->GetTimeSeconds();
    Feedback.Expire(Now);
    Render();
    if (const auto Expiry = Feedback.NextExpiry())
    {
        const float Delay = static_cast<float>(FMath::Max(0.001, *Expiry - Now));
        World->GetTimerManager().SetTimer(ExpiryTimer, this, &ThisClass::ExpireFeedback, Delay, false);
    }
}

FText UGirlSaviorExpeditionExperienceWidget::GetDisplayedLevel() const
{
    return Level && LevelLabel ? LevelLabel->GetText() : FText::GetEmpty();
}

void UGirlSaviorExpeditionExperienceWidget::Render()
{
    SetVisibility(Level ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (!Level || !LevelLabel)
    {
        return;
    }
    const auto& View = *Level;
    LevelLabel->SetText(View.bIsMaxLevel
        ? FText::Format(LOCTEXT("MaxLevel", "Ур. {0} · Максимальный уровень"), FText::AsNumber(View.Level))
        : FText::Format(LOCTEXT("LevelProgress", "Ур. {0} · {1} / {2} опыта"), FText::AsNumber(View.Level),
            FText::AsNumber(View.ExperienceIntoLevel), FText::AsNumber(View.ExperienceForNextLevel)));
    ProgressTrack->SetVisibility(View.bIsMaxLevel ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    if (View.ExperienceForNextLevel > 0)
    {
        ProgressBar->SetPercent(static_cast<float>(double(View.ExperienceIntoLevel) / View.ExperienceForNextLevel));
    }
    ProgressBar->SetFillColorAndOpacity(Feedback.LevelText.IsEmpty()
        ? FLinearColor(0.77f, 0.51f, 0.24f) : FLinearColor(1.f, 0.87f, 0.61f));
    auto ShowRow = [](UTextBlock& Label, const FText& Text)
    {
        Label.SetText(Text);
        Label.SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    };
    ShowRow(*EnemyLabel, Feedback.EnemyText);
    ShowRow(*ObjectiveLabel, Feedback.ObjectiveText);
    ShowRow(*AttainedLevel, Feedback.LevelText);
    ShowRow(*RankLabel, Feedback.RankText);
}

#undef LOCTEXT_NAMESPACE
