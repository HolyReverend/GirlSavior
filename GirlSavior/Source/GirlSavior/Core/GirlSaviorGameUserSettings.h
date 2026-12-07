#pragma once

#include "GameFramework/GameUserSettings.h"
#include "Story/GirlSaviorVisualNovelView.h"
#include "GirlSaviorGameUserSettings.generated.h"

UCLASS(Config=GameUserSettings)
class GIRLSAVIOR_API UGirlSaviorGameUserSettings : public UGameUserSettings
{
    GENERATED_BODY()

public:
    FGirlSaviorVisualNovelReadingOptions GetReadingOptions() const;
    void SetReadingOptions(const FGirlSaviorVisualNovelReadingOptions& Options);

private:
    UPROPERTY(Config)
    int32 StoryCharactersPerSecond = 45;

    UPROPERTY(Config)
    float StoryAutoDelaySeconds = 1.5f;

    UPROPERTY(Config)
    bool bStoryInstantText = false;

    UPROPERTY(Config)
    bool bStoryReducedMotion = false;
};
