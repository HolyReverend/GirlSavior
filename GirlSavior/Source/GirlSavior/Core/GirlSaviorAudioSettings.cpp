#include "Core/GirlSaviorGameUserSettings.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

FGirlSaviorAudioSettings UGirlSaviorGameUserSettings::GetAudioOptions() const
{
    return {FMath::Clamp(OverallVolume, 0, 100), FMath::Clamp(MusicVolume, 0, 100), FMath::Clamp(SfxVolume, 0, 100)};
}

void UGirlSaviorGameUserSettings::SetAudioOptions(const FGirlSaviorAudioSettings& Options, UWorld* World)
{
    OverallVolume = FMath::Clamp(Options.Overall, 0, 100);
    MusicVolume = FMath::Clamp(Options.Music, 0, 100);
    SfxVolume = FMath::Clamp(Options.Sfx, 0, 100);
    ApplyAudioSettings(World);
    SaveSettings();
}

void UGirlSaviorGameUserSettings::ApplyAudioSettings(UWorld* World)
{
    FAudioDeviceHandle Device = World ? World->GetAudioDevice() : FAudioDeviceHandle();
    if (!Device)
    {
        return;
    }

    if (!PlayerVolumeMix)
    {
        PlayerVolumeMix = NewObject<USoundMix>(this, TEXT("PlayerVolumeMix"));
        MusicSoundClass = NewObject<USoundClass>(this, TEXT("PlayerMusicSoundClass"));
    }

    const auto Options = GetAudioOptions();
    Device->SetTransientPrimaryVolume(Options.Overall / 100.f);
    Device->RegisterSoundClass(MusicSoundClass);
    Device->SetBaseSoundMix(PlayerVolumeMix);
    // The existing gameplay sounds use the engine's default class. Music uses its own class.
    if (USoundClass* EffectsClass = GetDefault<UAudioSettings>()->GetDefaultSoundClass())
    {
        Device->SetSoundMixClassOverride(PlayerVolumeMix, EffectsClass, Options.Sfx / 100.f, 1.f, 0.f, true);
    }
    Device->SetSoundMixClassOverride(PlayerVolumeMix, MusicSoundClass, Options.Music / 100.f, 1.f, 0.f, false);
}

void UGirlSaviorGameUserSettings::RouteMusicComponent(UAudioComponent& Component)
{
    ApplyAudioSettings(Component.GetWorld());
    Component.SoundClassOverride = MusicSoundClass;
}
