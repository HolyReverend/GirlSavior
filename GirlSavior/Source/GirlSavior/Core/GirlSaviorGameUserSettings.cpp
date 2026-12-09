#include "Core/GirlSaviorGameUserSettings.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Templates/UnrealTemplate.h"
#include "UnrealClient.h"
#include "UnrealEngine.h"

#define LOCTEXT_NAMESPACE "GirlSaviorSettings"

namespace
{
constexpr int32 LightingScalabilityLevel = 1;

const FViewport* FindSettingsViewport(const UObject& Owner)
{
    const UWorld* World = Owner.GetWorld();
    const auto* ViewportClient = World ? World->GetGameViewport() : nullptr;
    return ViewportClient ? ViewportClient->Viewport : nullptr;
}
}

TArray<FIntPoint> UGirlSaviorGameUserSettings::GetSupportedResolutions(EWindowMode::Type Mode) const
{
    TArray<FIntPoint> Resolutions;
    if (Mode == EWindowMode::Fullscreen)
    {
        UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
    }
    else if (Mode == EWindowMode::Windowed)
    {
        UKismetSystemLibrary::GetConvenientWindowedResolutions(Resolutions);
    }
    return Resolutions;
}

bool UGirlSaviorGameUserSettings::BeginVideoPreview(UObject& Owner, EWindowMode::Type Mode, FIntPoint Resolution, FText& Error)
{
    Error = FText::GetEmpty();
    if (VideoPreview.IsSet())
    {
        Error = LOCTEXT("PreviewAlreadyOpen", "Сначала подтвердите или отмените текущее изменение.");
        return false;
    }
    const FViewport* Viewport = FindSettingsViewport(Owner);
    if (!Viewport)
    {
        Error = LOCTEXT("ViewportUnavailable", "Игровое окно недоступно.");
        return false;
    }
    if (Mode == EWindowMode::WindowedFullscreen)
    {
        // Borderless uses the desktop dimensions. Keep the last selected explicit resolution in config.
        Resolution = GetScreenResolution();
    }
    else if ((Mode != EWindowMode::Fullscreen && Mode != EWindowMode::Windowed)
        || !GetSupportedResolutions(Mode).Contains(Resolution))
    {
        Error = LOCTEXT("ResolutionUnavailable", "Выберите доступное разрешение для этого режима.");
        return false;
    }
    const auto CurrentWindowMode = Viewport->GetWindowMode();
    const FIntPoint ViewportSize = Viewport->GetSizeXY();
    const FIntPoint CurrentWindowResolution = ViewportSize.X > 0 && ViewportSize.Y > 0
        ? ViewportSize : FIntPoint(GSystemResolution.ResX, GSystemResolution.ResY);
    if (Mode == GetFullscreenMode() && Resolution == GetScreenResolution() && Mode == CurrentWindowMode
        && (Mode == EWindowMode::WindowedFullscreen || Resolution == CurrentWindowResolution))
    {
        return false;
    }

    auto& Preview = VideoPreview.Emplace();
    Preview.Owner = &Owner;
    Preview.PreviousWindowMode = CurrentWindowMode;
    Preview.PreviousWindowResolution = CurrentWindowResolution;
    Preview.PreviousConfiguredMode = FullscreenMode;
    Preview.PreviousConfiguredResolution = GetScreenResolution();
    Preview.PreviousPreferredFullscreenMode = PreferredFullscreenMode;
    Preview.DeadlineSeconds = FPlatformTime::Seconds() + 15.0;
    ApplyPreviewDisplay(Mode, Resolution);
    Preview.Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
    {
        if (!VideoPreview->Owner.IsValid() || FPlatformTime::Seconds() >= VideoPreview->DeadlineSeconds)
        {
            VideoPreview->Ticker.Reset();
            FinishVideoPreview(false);
            return false;
        }
        return true;
    }));
    return true;
}

bool UGirlSaviorGameUserSettings::ConfirmVideoPreview(const UObject& Owner)
{
    if (!VideoPreview.IsSet() || VideoPreview->Owner.Get() != &Owner)
    {
        return false;
    }
    const FViewport* Viewport = FindSettingsViewport(Owner);
    const auto Mode = GetFullscreenMode();
    const bool bApplied = Viewport && Viewport->GetWindowMode() == Mode
        && (Mode == EWindowMode::WindowedFullscreen || Viewport->GetSizeXY() == GetScreenResolution());
    const bool bKeep = bApplied && FPlatformTime::Seconds() < VideoPreview->DeadlineSeconds;
    FinishVideoPreview(bKeep);
    return bKeep;
}

void UGirlSaviorGameUserSettings::CancelVideoPreview(const UObject& Owner)
{
    if (VideoPreview.IsSet() && VideoPreview->Owner.Get() == &Owner)
    {
        FinishVideoPreview(false);
    }
}

double UGirlSaviorGameUserSettings::GetVideoPreviewSecondsRemaining(const UObject& Owner) const
{
    return VideoPreview.IsSet() && VideoPreview->Owner.Get() == &Owner
        ? FMath::Max(0.0, VideoPreview->DeadlineSeconds - FPlatformTime::Seconds()) : 0.0;
}

void UGirlSaviorGameUserSettings::ApplyPreviewDisplay(EWindowMode::Type Mode, FIntPoint Resolution)
{
    const float RenderScale = ScalabilityQuality.ResolutionQuality;
    SetFullscreenMode(Mode);
    SetScreenResolution(Resolution);
    ApplyResolutionSettings(false);
    ScalabilityQuality.ResolutionQuality = RenderScale;
}

void UGirlSaviorGameUserSettings::FinishVideoPreview(bool bKeep)
{
    const FVideoPreview Preview = *VideoPreview;
    VideoPreview.Reset();
    if (Preview.Ticker.IsValid())
    {
        FTSTicker::RemoveTicker(Preview.Ticker);
    }
    if (bKeep)
    {
        ConfirmVideoMode();
        SaveSettings();
        return;
    }
    ApplyPreviewDisplay(Preview.PreviousWindowMode, Preview.PreviousWindowResolution);
    // Command-line overrides affect the current window without changing the saved preferences.
    FullscreenMode = Preview.PreviousConfiguredMode;
    ResolutionSizeX = static_cast<uint32>(Preview.PreviousConfiguredResolution.X);
    ResolutionSizeY = static_cast<uint32>(Preview.PreviousConfiguredResolution.Y);
    PreferredFullscreenMode = Preview.PreviousPreferredFullscreenMode;
    if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.FullScreenMode")))
    {
        CVar->Set(PreferredFullscreenMode, ECVF_SetByGameSetting);
    }
}

void UGirlSaviorGameUserSettings::SaveSettings()
{
    if (!VideoPreview.IsSet())
    {
        Super::SaveSettings();
        return;
    }
    // Persist unrelated settings using the display values the player has accepted.
    const TGuardValue<int32> Mode(FullscreenMode, VideoPreview->PreviousConfiguredMode);
    const TGuardValue<uint32> Width(ResolutionSizeX, static_cast<uint32>(VideoPreview->PreviousConfiguredResolution.X));
    const TGuardValue<uint32> Height(ResolutionSizeY, static_cast<uint32>(VideoPreview->PreviousConfiguredResolution.Y));
    const TGuardValue<int32> PreferredMode(PreferredFullscreenMode, VideoPreview->PreviousPreferredFullscreenMode);
    Super::SaveSettings();
}

void UGirlSaviorGameUserSettings::BeginDestroy()
{
    if (VideoPreview.IsSet() && VideoPreview->Ticker.IsValid())
    {
        FTSTicker::RemoveTicker(VideoPreview->Ticker);
    }
    VideoPreview.Reset();
    Super::BeginDestroy();
}

void UGirlSaviorGameUserSettings::ApplyVisualQuality(int32 Level)
{
    const float RenderScale = ScalabilityQuality.ResolutionQuality;
    SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 3));
    ScalabilityQuality.ResolutionQuality = RenderScale;
    ScalabilityQuality.SetGlobalIlluminationQuality(LightingScalabilityLevel);
    ScalabilityQuality.SetReflectionQuality(LightingScalabilityLevel);
    ApplyNonResolutionSettings();
    SaveSettings();
}

int32 UGirlSaviorGameUserSettings::GetOverallScalabilityLevel() const
{
    auto Quality = ScalabilityQuality;
    Scalability::FQualityLevels Preset;
    Preset.SetFromSingleQualityLevel(Quality.ViewDistanceQuality);
    Quality.ResolutionQuality = Preset.ResolutionQuality;
    Quality.GlobalIlluminationQuality = Preset.GlobalIlluminationQuality;
    Quality.ReflectionQuality = Preset.ReflectionQuality;
    return Quality.GetSingleQualityLevel();
}

void UGirlSaviorGameUserSettings::ApplyFrameLimit(float Limit)
{
    if (FMath::IsFinite(Limit) && Limit >= 0.f)
    {
        SetFrameRateLimit(Limit);
        ApplyNonResolutionSettings();
        SaveSettings();
    }
}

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

#undef LOCTEXT_NAMESPACE
