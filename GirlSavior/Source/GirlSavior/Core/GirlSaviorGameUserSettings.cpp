#include "Core/GirlSaviorGameUserSettings.h"

FGirlSaviorVisualNovelReadingOptions UGirlSaviorGameUserSettings::GetReadingOptions() const
{
    const FGirlSaviorVisualNovelReadingOptions Defaults;
    return {
        FMath::Clamp(StoryCharactersPerSecond, 15, 120),
        FMath::IsFinite(StoryAutoDelaySeconds) ? FMath::Clamp(StoryAutoDelaySeconds, 0.5f, 4.f) : Defaults.AutoDelaySeconds,
        bStoryInstantText,
        bStoryReducedMotion
    };
}

void UGirlSaviorGameUserSettings::SetReadingOptions(const FGirlSaviorVisualNovelReadingOptions& Options)
{
    StoryCharactersPerSecond = Options.CharactersPerSecond;
    StoryAutoDelaySeconds = Options.AutoDelaySeconds;
    bStoryInstantText = Options.bInstantText;
    bStoryReducedMotion = Options.bReducedMotion;
    const auto Validated = GetReadingOptions();
    StoryCharactersPerSecond = Validated.CharactersPerSecond;
    StoryAutoDelaySeconds = Validated.AutoDelaySeconds;
    SaveSettings();
}
