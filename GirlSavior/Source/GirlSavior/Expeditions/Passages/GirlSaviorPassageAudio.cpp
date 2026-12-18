#include "Expeditions/Passages/GirlSaviorPassageAudio.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

namespace
{
constexpr int32 SampleRateHz = 16000;
constexpr float GateDurationSeconds = 0.8f;

enum class EPassageSound : uint8
{
    Camp,
    Tunnel,
    Opening,
    Closing
};

TArray<int16> MakeCampHearthPcm()
{
    constexpr int32 LoopSeconds = 32;
    constexpr int32 SampleCount = LoopSeconds * SampleRateHz;
    const auto LowPassStep = [](float CutoffHz)
    {
        return 1.f - FMath::Exp(-2.f * PI * CutoffHz / SampleRateHz);
    };

    TArray<float> Mix;
    Mix.SetNumUninitialized(SampleCount);
    FRandomStream EmberNoise(1967);
    const float WarmStep = LowPassStep(260.f);
    const float EmberStep = LowPassStep(175.f);
    const float RumbleStep = LowPassStep(66.f);
    float WarmNoise = 0.f;
    float EmberNoiseFiltered = 0.f;
    float Rumble = 0.f;
    const auto FilterEmbers = [&](float Noise)
    {
        WarmNoise += WarmStep * (Noise - WarmNoise);
        EmberNoiseFiltered += EmberStep * (WarmNoise - EmberNoiseFiltered);
        Rumble += RumbleStep * (EmberNoiseFiltered - Rumble);
        return EmberNoiseFiltered - Rumble;
    };

    // Prime the filters with the previous loop's tail so the embers do not dip at the seam.
    constexpr int32 FilterHistory = SampleRateHz / 8;
    for (int32 Index = 0; Index < SampleCount; ++Index)
    {
        const float Noise = EmberNoise.FRandRange(-1.f, 1.f);
        if (Index >= SampleCount - FilterHistory)
        {
            FilterEmbers(Noise);
        }
    }
    EmberNoise.Reset();
    for (int32 Index = 0; Index < SampleCount; ++Index)
    {
        const float Phase = 2.f * PI * Index / SampleCount;
        const float Breath = 0.062f + 0.019f * FMath::Sin(3.f * Phase + 0.6f) +
            0.015f * FMath::Sin(7.f * Phase + 1.7f) + 0.009f * FMath::Sin(15.f * Phase);
        Mix[Index] = FilterEmbers(EmberNoise.FRandRange(-1.f, 1.f)) * Breath;
    }

    // Short, unpitched bursts read as dry wood. Roll out the bass so individual bursts cannot sound like claps.
    FRandomStream Timing(5659);
    FRandomStream SplinterNoise(3803);
    const auto AddSplinter = [&](int32 StartSample, float Gain)
    {
        const float AttackSeconds = SplinterNoise.FRandRange(0.00035f, 0.0012f);
        const float DecaySeconds = SplinterNoise.FRandRange(0.0024f, 0.009f);
        const float TextureStep = LowPassStep(SplinterNoise.FRandRange(1300.f, 2700.f));
        const float BodyStep = LowPassStep(SplinterNoise.FRandRange(340.f, 630.f));
        const int32 LengthSamples = FMath::RoundToInt(5.f * DecaySeconds * SampleRateHz);
        const float DecayStep = FMath::Exp(-1.f / (SampleRateHz * DecaySeconds));
        float Envelope = 1.f;
        float Texture = 0.f;
        float Body = 0.f;
        for (int32 Index = 0; Index < LengthSamples; ++Index)
        {
            const float Time = static_cast<float>(Index) / SampleRateHz;
            Texture += TextureStep * (SplinterNoise.FRandRange(-1.f, 1.f) - Texture);
            Body += BodyStep * (Texture - Body);
            const float Edge = FMath::Min(1.f, FMath::Min(Time / AttackSeconds, (LengthSamples - 1 - Index) / 32.f));
            Mix[(StartSample + Index) % SampleCount] += Edge * Gain * (Texture - Body) * Envelope;
            Envelope *= DecayStep;
        }
    };
    for (float Time = 0.23f; Time < LoopSeconds; Time += Timing.FRandRange(0.25f, 0.94f))
    {
        const float Strength = Timing.FRand();
        const float Gain = 0.075f + 0.21f * FMath::Square(Strength);
        AddSplinter(FMath::RoundToInt(Time * SampleRateHz), Gain);
        if (Timing.FRand() < 0.44f)
        {
            float OffsetSeconds = 0.f;
            const int32 ExtraCrackles = Timing.RandRange(1, 4);
            for (int32 Crackle = 0; Crackle < ExtraCrackles; ++Crackle)
            {
                OffsetSeconds += Timing.FRandRange(0.018f, 0.095f);
                AddSplinter(FMath::RoundToInt((Time + OffsetSeconds) * SampleRateHz),
                    Gain * Timing.FRandRange(0.45f, 0.95f));
            }
        }
    }

    TArray<int16> Samples;
    Samples.SetNumUninitialized(SampleCount);
    for (int32 Index = 0; Index < SampleCount; ++Index)
    {
        Samples[Index] = static_cast<int16>(32767.f * FMath::Clamp(Mix[Index], -1.f, 1.f));
    }
    return Samples;
}

TArray<int16> MakePcm(EPassageSound Sound, bool bLoop)
{
    const int32 Count = bLoop ? 2 * SampleRateHz : FMath::RoundToInt(SampleRateHz * GateDurationSeconds);
    TArray<int16> Samples;
    Samples.SetNumUninitialized(Count);
    FRandomStream Noise(1967);
    float SlowNoise = 0.f;
    float FastNoise = 0.f;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Time = static_cast<float>(Index) / SampleRateHz;
        const float Random = Noise.FRandRange(-1.f, 1.f);
        SlowNoise += (Random - SlowNoise) * 0.045f;
        FastNoise += (Random - FastNoise) * 0.22f;
        float Sample = 0.f;
        switch (Sound)
        {
        case EPassageSound::Tunnel:
            Sample = SlowNoise * (0.65f + 0.25f * FMath::Sin(PI * Time)) +
                0.035f * FMath::Sin(2.f * PI * 84.f * Time);
            break;
        case EPassageSound::Opening:
        case EPassageSound::Closing:
        {
            const bool bOpening = Sound == EPassageSound::Opening;
            const float ContactTime = Time - (bOpening ? 0.055f : 0.58f);
            const float Lock = ContactTime >= 0.f
                ? FMath::Exp(-38.f * ContactTime) * (0.19f * FastNoise + 0.24f * FMath::Sin(2.f * PI * 210.f * ContactTime))
                : 0.f;
            const float Grind = FMath::Max(0.f, FMath::Sin(PI * Time / GateDurationSeconds));
            Sample = Grind * (0.64f * SlowNoise + 0.32f * FastNoise + 0.085f * FMath::Sin(2.f * PI * 67.f * Time)) + Lock;
            break;
        }
        case EPassageSound::Camp:
            // The hearth uses its own longer loop.
            break;
        }
        const float EdgeBlend = FMath::Min(1.f, FMath::Min(Index, Count - 1 - Index) / 160.f);
        Samples[Index] = static_cast<int16>(32767.f * FMath::Clamp(Sample * EdgeBlend, -1.f, 1.f));
    }
    return Samples;
}

const TArray<int16>& GetPcm(EPassageSound Sound)
{
    static const TArray<int16> Tunnel = MakePcm(EPassageSound::Tunnel, true);
    static const TArray<int16> Opening = MakePcm(EPassageSound::Opening, false);
    static const TArray<int16> Closing = MakePcm(EPassageSound::Closing, false);
    switch (Sound)
    {
    case EPassageSound::Camp:
    {
        static const TArray<int16> Camp = MakeCampHearthPcm();
        return Camp;
    }
    case EPassageSound::Tunnel: return Tunnel;
    case EPassageSound::Opening: return Opening;
    default: return Closing;
    }
}

USoundWaveProcedural* MakeWave(EPassageSound Sound, bool bLoop)
{
    const TArray<int16>& Samples = GetPcm(Sound);
    auto* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(SampleRateHz);
    Wave->NumChannels = 1;
    Wave->Duration = bLoop ? INDEFINITELY_LOOPING_DURATION : GateDurationSeconds;
    Wave->bLooping = bLoop;
    Wave->SoundClassObject = GetDefault<UAudioSettings>()->GetDefaultSoundClass();
    Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
    if (Sound == EPassageSound::Camp)
    {
        // The native callback fills the next render block before Unreal drains its FIFO.
        // Keep only that block in the FIFO to avoid shifting the full hearth loop on every read.
        Wave->OnSoundWaveProceduralUnderflow.BindLambda(
            [LoopSamples = &Samples, ReadSample = 0](USoundWaveProcedural* Source, int32 SamplesNeeded) mutable
            {
                while (SamplesNeeded > 0)
                {
                    const int32 ContiguousSamples = FMath::Min(SamplesNeeded, LoopSamples->Num() - ReadSample);
                    Source->QueueAudio(reinterpret_cast<const uint8*>(LoopSamples->GetData() + ReadSample),
                        ContiguousSamples * sizeof(int16));
                    ReadSample = (ReadSample + ContiguousSamples) % LoopSamples->Num();
                    SamplesNeeded -= ContiguousSamples;
                }
            });
        return Wave;
    }

    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));
    if (bLoop)
    {
        Wave->OnSoundWaveProceduralUnderflow.BindLambda([LoopSamples = &Samples](USoundWaveProcedural* Source, int32)
        {
            Source->QueueAudio(reinterpret_cast<const uint8*>(LoopSamples->GetData()), LoopSamples->Num() * sizeof(int16));
        });
    }
    return Wave;
}

void StopComponent(TWeakObjectPtr<UAudioComponent>& Handle)
{
    if (UAudioComponent* Component = Handle.Get())
    {
        Component->Stop();
    }
    Handle.Reset();
}

void UpdateBed(UWorld& World, TWeakObjectPtr<UAudioComponent>& Handle, EPassageSound Sound, float TargetGain)
{
    if (UAudioComponent* Component = Handle.Get(); Component && Component->IsPlaying())
    {
        Component->SetVolumeMultiplier(FMath::FInterpTo(Component->VolumeMultiplier, TargetGain, World.GetDeltaSeconds(), 7.f));
        if (TargetGain == 0.f && Component->VolumeMultiplier < 0.001f)
        {
            StopComponent(Handle);
        }
        return;
    }
    if (TargetGain <= 0.001f)
    {
        return;
    }
    if (UAudioComponent* Component = UGameplayStatics::CreateSound2D(&World, MakeWave(Sound, true), 0.001f))
    {
        Handle = Component;
        Component->Play();
    }
}
}

void FGirlSaviorPassageAudio::Tick(UWorld& World, double StationFromCampCm, bool bInCombat,
    const TOptional<FVector>& HearthWorldLocation, FVector HeroWorldLocation)
{
    if (World.GetNetMode() == NM_DedicatedServer || !World.GetAudioDevice())
    {
        return;
    }
    const float TunnelBlend = static_cast<float>(FMath::SmoothStep(-400., 1400., StationFromCampCm));
    const float PassageTail = 1.f - static_cast<float>(FMath::SmoothStep(4100., 4800., StationFromCampCm));
    // Measure from the hero so the overhead camera and a change of gate selection cannot move the hearth.
    const float HearthPresence = HearthWorldLocation.IsSet()
        ? 1.f - static_cast<float>(FMath::SmoothStep(350., 1750., FVector::Dist2D(HeroWorldLocation, HearthWorldLocation.GetValue())))
        : 1.f - TunnelBlend;
    UpdateBed(World, CampBed, EPassageSound::Camp, bInCombat ? 0.f : 0.22f * HearthPresence);
    UpdateBed(World, TunnelBed, EPassageSound::Tunnel, bInCombat ? 0.f : 0.19f * TunnelBlend * PassageTail);
    GateSounds.RemoveAll([](const FGateSound& Cue) { return !Cue.Component.IsValid(); });
}

void FGirlSaviorPassageAudio::GateChanged(UWorld& World, FVector Position, bool bOpen)
{
    if (World.GetNetMode() == NM_DedicatedServer || !World.GetAudioDevice())
    {
        return;
    }

    GateSounds.RemoveAll([](const FGateSound& Cue) { return !Cue.Component.IsValid(); });
    for (FGateSound& Cue : GateSounds)
    {
        if (Cue.Position.Equals(Position, 1.))
        {
            if (Cue.bOpen == bOpen)
            {
                return;
            }
            StopComponent(Cue.Component);
            break;
        }
    }

    auto* Wave = MakeWave(bOpen ? EPassageSound::Opening : EPassageSound::Closing, false);
    auto* Attenuation = NewObject<USoundAttenuation>(Wave);
    Attenuation->Attenuation.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
    Attenuation->Attenuation.FalloffDistance = 1500.f;
    Wave->AttenuationSettings = Attenuation;
    if (UAudioComponent* Component = UGameplayStatics::SpawnSoundAtLocation(&World, Wave, Position))
    {
        const TWeakObjectPtr<UAudioComponent> Handle(Component);
        GateSounds.Add({Handle, Position, bOpen});

        // A procedural wave can keep supplying silence once the queued sample ends.
        FTimerHandle StopTimer;
        World.GetTimerManager().SetTimer(StopTimer, [Handle]()
        {
            if (UAudioComponent* PlayingCue = Handle.Get())
            {
                PlayingCue->Stop();
            }
        }, GateDurationSeconds + 0.15f, false);
    }
}

void FGirlSaviorPassageAudio::Stop()
{
    StopComponent(CampBed);
    StopComponent(TunnelBed);
    for (FGateSound& Cue : GateSounds)
    {
        StopComponent(Cue.Component);
    }
    GateSounds.Reset();
}
