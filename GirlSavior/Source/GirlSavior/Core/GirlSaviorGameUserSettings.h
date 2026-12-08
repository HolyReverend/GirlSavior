#pragma once

#include "GameFramework/GameUserSettings.h"
#include "Containers/Ticker.h"
#include "InputCoreTypes.h"
#include "Story/GirlSaviorVisualNovelView.h"
#include "GirlSaviorGameUserSettings.generated.h"

class UAudioComponent;
class UInputMappingContext;
class USoundClass;
class USoundMix;

struct FGirlSaviorAudioSettings
{
    int32 Overall = 100;
    int32 Music = 100;
    int32 Sfx = 100;
};

struct FGirlSaviorEditableBinding
{
    FName Id;
    FText Label;
    FKey Key;
    FKey DefaultKey;
};

UCLASS(Config=GameUserSettings)
class GIRLSAVIOR_API UGirlSaviorGameUserSettings : public UGameUserSettings
{
    GENERATED_BODY()

public:
    virtual void SaveSettings() override;
    virtual void BeginDestroy() override;
    virtual int32 GetOverallScalabilityLevel() const override;

    FGirlSaviorVisualNovelReadingOptions GetReadingOptions() const;
    void SetReadingOptions(const FGirlSaviorVisualNovelReadingOptions& Options);

    TArray<FIntPoint> GetSupportedResolutions(EWindowMode::Type Mode) const;
    bool BeginVideoPreview(UObject& Owner, EWindowMode::Type Mode, FIntPoint Resolution, FText& Error);
    bool ConfirmVideoPreview(const UObject& Owner);
    void CancelVideoPreview(const UObject& Owner);
    double GetVideoPreviewSecondsRemaining(const UObject& Owner) const;
    void ApplyVisualQuality(int32 Level);
    void ApplyFrameLimit(float Limit);

    FGirlSaviorAudioSettings GetAudioOptions() const;
    void SetAudioOptions(const FGirlSaviorAudioSettings& Options, UWorld* World);
    void ApplyAudioSettings(UWorld* World);
    void RouteMusicComponent(UAudioComponent& Component);

    TArray<FGirlSaviorEditableBinding> GetEditableBindings() const;
    bool ApplyBindings(const TMap<FName, FKey>& Bindings, FText& Error);
    FKey GetFireKey(const FKey& DefaultKey) const;
    FKey GetDashKey() const;
    UInputMappingContext* CreateEffectiveMappingContext(UInputMappingContext& Source, UObject& Owner) const;
    FSimpleMulticastDelegate OnBindingsChanged;

private:
    void FinishVideoPreview(bool bKeep);
    void ApplyPreviewDisplay(EWindowMode::Type Mode, FIntPoint Resolution);

    struct FVideoPreview
    {
        TWeakObjectPtr<UObject> Owner;
        FTSTicker::FDelegateHandle Ticker;
        FIntPoint PreviousWindowResolution;
        EWindowMode::Type PreviousWindowMode;
        FIntPoint PreviousConfiguredResolution;
        int32 PreviousConfiguredMode = 0;
        int32 PreviousPreferredFullscreenMode = 0;
        double DeadlineSeconds = 0.0;
    };
    TOptional<FVideoPreview> VideoPreview;

    UPROPERTY(Config)
    int32 OverallVolume = 100;

    UPROPERTY(Config)
    int32 MusicVolume = 100;

    UPROPERTY(Config)
    int32 SfxVolume = 100;

    UPROPERTY(Transient)
    TObjectPtr<USoundMix> PlayerVolumeMix;

    UPROPERTY(Transient)
    TObjectPtr<USoundClass> MusicSoundClass;

    UPROPERTY(Config)
    TMap<FName, FKey> BindingOverrides;

    UPROPERTY(Config)
    int32 StoryCharactersPerSecond = 45;

    UPROPERTY(Config)
    float StoryAutoDelaySeconds = 1.5f;

    UPROPERTY(Config)
    bool bStoryInstantText = false;

    UPROPERTY(Config)
    bool bStoryReducedMotion = false;
};
