#include "Expeditions/Traps/GirlSaviorStickySlime.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

void AGirlSaviorStickySlime::PlayCue(FVector LocalPoint, float Frequency, float Gain, bool bPeel)
{
    auto* World = GetWorld();
    if (!World || !World->GetAudioDevice()) { return; }
    Cues.RemoveAll([](const auto& Entry) { return !Entry.IsValid() || !Entry->IsPlaying(); });
    if (Cues.Num() >= 4) { return; }
    constexpr int32 Rate = 16000;
    const float Duration = bPeel ? .125f : .22f;
    TArray<int16> Samples;
    Samples.SetNumUninitialized(FMath::RoundToInt(Duration * Rate));
    FRandomStream Noise(FMath::RoundToInt(Frequency));
    float Phase = 0, Rustle = 0;
    for (int32 I = 0; I < Samples.Num(); ++I)
    {
        const float T = float(I) / Samples.Num();
        const float Envelope = FMath::Min(1.f, T * 30) * FMath::Square(1-T);
        const float Bend = bPeel ? .72f + 1.65f*T : 1.17f - .54f*T + .09f*FMath::Sin(19*T);
        Phase += 2*UE_PI * Frequency * Bend / Rate;
        Rustle = .77f * Rustle + .23f * Noise.FRandRange(-1,1);
        Samples[I] = int16(18000 * Envelope * (.68f*FMath::Sin(Phase) + .21f*FMath::Sin(2.03f*Phase)
            + Rustle * (Frequency < 200 ? .65f : .12f)));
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
