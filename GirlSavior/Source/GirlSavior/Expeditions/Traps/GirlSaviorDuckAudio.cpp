#include "Expeditions/Traps/GirlSaviorDuckCurse.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

void AGirlSaviorDuckCurse::PlayCue(FVector LocalPoint, ECue Cue)
{
    auto* World = GetWorld();
    if (!World || !World->GetAudioDevice()) { return; }
    Cues.RemoveAll([](const auto& Entry) { return !Entry.IsValid() || !Entry->IsPlaying(); });
    if (Cues.Num() >= 4) { return; }
    constexpr int32 Rate = 16000;
    const bool bVoice = Cue == ECue::Quack;
    const bool bTap = Cue == ECue::Step || Cue == ECue::Block || Cue == ECue::Recover;
    const bool bPoof = bVoice || Cue == ECue::Step || Cue == ECue::Recover;
    const float Duration = bPoof ? .235f : bTap ? .125f : .38f;
    const float Gain = Cue == ECue::Hum ? .046f : bVoice ? .28f : .16f;
    const float Frequency = Cue == ECue::Finish ? 660.f : Cue == ECue::Start ? 395.f :
        Cue == ECue::Hum ? 245.f : Cue == ECue::Recover ? 415.f : Cue == ECue::Step ? 130.f : 180.f;
    FRandomStream Noise(673);
    TArray<int16> Samples;
    Samples.SetNumUninitialized(FMath::RoundToInt(Duration * Rate));
    float Phase = 0, Air = 0, Breath = 0;
    for (int32 I = 0; I < Samples.Num(); ++I)
    {
        const float T = float(I) / Samples.Num();
        const float Envelope = FMath::SmoothStep(0.f, .08f, T) * FMath::Square(1.f - T);
        Air = .6f * Air + .4f * Noise.FRandRange(-1,1);
        // Brief nasal vowel with falling pitch and a breathy tail.
        const float Pitch = bVoice ? 282.f + 85.f * FMath::Sin(UE_PI * (T * 1.4f)) - 96.f*T
            : Frequency * (1.f + (Cue == ECue::Recover ? .6f : bTap ? -.55f : -.06f) * T);
        Phase += 2 * UE_PI * Pitch / Rate;
        const float Body = FMath::Sin(Phase);
        const float Tone = bVoice ? .25f*Body + .46f*FMath::Sin(3*Phase) + .36f*FMath::Sin(4*Phase)
                + .19f*FMath::Sin(6*Phase) + .32f*Air
            : bTap ? .55f*Body + .96f*Air : .7f*Body + .28f*FMath::Sin(1.5f*Phase);
        float Sample = Envelope * Tone;
        if (bPoof)
        {
            // A rounded pop followed by filtered air, mixed into the existing form cue.
            Breath += .17f * (Air - Breath);
            const float Pop = FMath::Sin(UE_TWO_PI * Duration * T * (177.f - 74.f*T));
            const float Puff = .54f * Pop * FMath::Square(1.f-T) + 1.65f * Breath;
            Sample = .82f * Sample + FMath::SmoothStep(0.f,.04f,T) * (1.f-T) * Puff;
        }
        Samples[I] = int16(18000 * FMath::Clamp(Sample,-1.8f,1.8f));
    }
    auto* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    Wave->Duration = Duration;
    Wave->bLooping = false;
    Wave->SoundClassObject = GetDefault<UAudioSettings>()->GetDefaultSoundClass();
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num()*sizeof(int16));
    auto* Falloff = NewObject<USoundAttenuation>(Wave);
    Falloff->Attenuation.AttenuationShapeExtents = FVector(260,0,0);
    Falloff->Attenuation.FalloffDistance = 1300;
    Wave->AttenuationSettings = Falloff;
    if (auto* Player = UGameplayStatics::SpawnSoundAtLocation(this, Wave, GetActorTransform().TransformPosition(LocalPoint),
        FRotator::ZeroRotator, Gain))
    {
        TWeakObjectPtr<UAudioComponent> Handle(Player);
        Cues.Add(Handle);
        FTimerHandle StopTimer;
        World->GetTimerManager().SetTimer(StopTimer, [Handle]()
        {
            if (Handle.IsValid()) { Handle->Stop(); }
        }, Duration + .06f, false);
    }
}
