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
        case EPassageSound::Camp:
            // Soft fire crackle, with rounded transients above the low air bed.
            Sample = 0.3f * SlowNoise + 0.7f * FastNoise * FMath::Square(FMath::Max(0.f, Random));
            break;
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
        }
        const float EdgeBlend = FMath::Min(1.f, FMath::Min(Index, Count - 1 - Index) / 160.f);
        Samples[Index] = static_cast<int16>(32767.f * FMath::Clamp(Sample * EdgeBlend, -1.f, 1.f));
    }
    return Samples;
}

const TArray<int16>& GetPcm(EPassageSound Sound)
{
    static const TArray<int16> Camp = MakePcm(EPassageSound::Camp, true);
    static const TArray<int16> Tunnel = MakePcm(EPassageSound::Tunnel, true);
    static const TArray<int16> Opening = MakePcm(EPassageSound::Opening, false);
    static const TArray<int16> Closing = MakePcm(EPassageSound::Closing, false);
    switch (Sound)
    {
    case EPassageSound::Camp: return Camp;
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

void FGirlSaviorPassageAudio::Tick(UWorld& World, double StationFromCampCm, bool bInCombat)
{
    if (World.GetNetMode() == NM_DedicatedServer || !World.GetAudioDevice())
    {
        return;
    }
    const float TunnelBlend = static_cast<float>(FMath::SmoothStep(-400., 1400., StationFromCampCm));
    const float PassageTail = 1.f - static_cast<float>(FMath::SmoothStep(4100., 4800., StationFromCampCm));
    UpdateBed(World, CampBed, EPassageSound::Camp, bInCombat ? 0.f : 0.22f * (1.f - TunnelBlend));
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
