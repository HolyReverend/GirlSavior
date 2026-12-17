#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

void AGirlSaviorSlipperyFloor::PlayCue(FVector LocalPoint, float Frequency, float Gain, bool bFriction)
{
    auto* World = GetWorld();
    if (!World || !World->GetAudioDevice()) { return; }
    Cues.RemoveAll([](const auto& Entry) { return !Entry.IsValid() || !Entry->IsPlaying(); });
    if (Cues.Num() >= 4) { return; }
    constexpr int32 Rate = 16000;
    const float Duration = bFriction ? (Frequency < 100 ? .09f : .24f) : .29f;
    TArray<int16> Samples;
    Samples.SetNumUninitialized(FMath::RoundToInt(Duration * Rate));
    FRandomStream Noise(FMath::RoundToInt(Frequency));
    const bool bWater = bFriction && Frequency >= 100 && Frequency <= 240;
    float Phase = 0, Rustle = 0, DropPhase = 0;
    float Droplet = 0, PitchHz = 0;
    for (int32 I = 0; I < Samples.Num(); ++I)
    {
        const float T = float(I) / Samples.Num();
        const float Envelope = FMath::Min(1.f, T * 30) * FMath::Square(1-T);
        const float Bend = bFriction ? 1.05f - .28f*T : 1.17f - .54f*T + .09f*FMath::Sin(19*T);
        Phase += 2*UE_PI * Frequency * Bend / Rate;
        Rustle = .48f * Rustle + .52f * Noise.FRandRange(-1,1);
        const float Tone = FMath::Sin(Phase) + .25f*FMath::Sin(2.03f*Phase);
        float Texture = bFriction ? .88f * Rustle + .12f * Tone : .64f * Tone;
        if (bWater)
        {
            // Short rising drop resonances sit under the continuous glide.
            if (Noise.FRand() < .003f)
            {
                PitchHz = Noise.FRandRange(490,1350);
                Droplet = Noise.FRandRange(.13f,.34f);
                DropPhase = 0;
            }
            DropPhase += 2*UE_PI * PitchHz / Rate;
            PitchHz = FMath::Min(PitchHz + .85f, 2300.f);
            Droplet *= .993f;
            Texture = .76f*Texture + Droplet*FMath::Sin(DropPhase);
        }
        Samples[I] = int16(18000 * Envelope * Texture);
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
