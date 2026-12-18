#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

void AGirlSaviorRollingBoulder::PlayCue(FVector LocalPoint, ECue Cue, float DurationOverride)
{
    auto* World = GetWorld();
    if (!World || !World->GetAudioDevice()) { return; }
    Cues.RemoveAll([](const auto& Entry) { return !Entry.IsValid() || !Entry->IsPlaying(); });
    if (Cue != ECue::Roll && Cue != ECue::Lift && Cue != ECue::Stop && Cues.Num() >= 6) { return; }
    constexpr int32 Rate = 16000;
    const bool bMoving = Cue == ECue::Lift || Cue == ECue::Roll;
    const bool bChime = Cue == ECue::Cross || Cue == ECue::Finish || Cue == ECue::Shield;
    const float Duration = bMoving ? FMath::Max(.03f,DurationOverride) : Cue == ECue::Stop ? 1.05f : bChime ? .38f : .16f;
    const float Gain = Cue == ECue::Roll ? .48f : bMoving ? .15f : Cue == ECue::Stop ? .86f : .2f;
    const float Frequency = Cue == ECue::Lift ? 145 : Cue == ECue::Roll ? 53 : Cue == ECue::Click ? 260 :
        Cue == ECue::Cross ? 440 : Cue == ECue::Finish ? 660 : Cue == ECue::Shield ? 790 :
        Cue == ECue::Locked ? 118 : 76;
    FRandomStream Noise(680 + int32(Cue));
    TArray<int16> Samples;
    Samples.SetNumUninitialized(FMath::RoundToInt(Duration * Rate));
    float Body = 0, Air = 0;
    float Sub = 0, Stone = 0, Gravel = 0, Thump = 0, PhaseRad = 0;
    float NextSeam = .015f;
    for (int32 I = 0; I < Samples.Num(); ++I)
    {
        const float Time = float(I)/Rate;
        const float T = Time/Duration;
        const float Attack = FMath::SmoothStep(0.f,.008f,Time);
        const float Pulse = .78f + .2f*FMath::Sin(43*Time) + .12f*FMath::Sin(77*Time);
        const float Envelope = Attack * (bMoving ? Pulse * (Cue == ECue::Lift ? .3f+.7f*T : 1.f)
            * FMath::SmoothStep(0.f,.04f,Duration-Time) : FMath::Square(1.f-T));
        Air += .52f*(Noise.FRandRange(-1,1)-Air);
        Body += .07f*(Air-Body);
        if (Cue == ECue::Stop)
        {
            // Short fracture noise over a descending masonry impact and delayed room reflections.
            Sub += .023f * (Body-Sub);
            PhaseRad += UE_TWO_PI * (43.f + 63.f*FMath::Exp(-Time*23.f)) / Rate;
            const float Boom = .78f*FMath::Sin(PhaseRad) + .36f*FMath::Sin(1.81f*PhaseRad) + 2.4f*Sub;
            const float Crack = 1.5f*Air*FMath::Exp(-Time*28.f);
            const float Debris = Body*(1.9f + .8f*FMath::Sin(Time*94.f));
            const float Echo = .38f*FMath::Exp(-FMath::Abs(Time-.105f)*27.f)
                + .23f*FMath::Exp(-FMath::Abs(Time-.24f)*20.f);
            const float Mix = Boom*(FMath::Exp(-Time*5.f)+Echo) + Crack + Debris*(.45f+Echo);
            Samples[I] = int16(29000.f * Attack * (1.f-T) * FMath::Tanh(Mix));
            continue;
        }
        if (Cue == ECue::Roll)
        {
            // Heavy, uneven slab impacts under a continuously changing low rumble.
            Sub += .019f * (Body-Sub);
            Stone += .105f * (Air-Stone);
            Gravel += .28f * (Air-Gravel);
            if (Time >= NextSeam)
            {
                Thump = Noise.FRandRange(.65f,1.f);
                NextSeam += Noise.FRandRange(.093f,.172f);
            }
            Thump *= .9985f;
            PhaseRad += UE_TWO_PI * (49.f + 13.f*Thump + 27.f*Sub) / Rate;
            const float Rumble = 3.8f*Sub + 1.65f*(Body-Sub) + .28f*FMath::Sin(PhaseRad)
                + .19f*FMath::Sin(PhaseRad*1.83f) + .085f*FMath::Sin(PhaseRad*3.13f);
            const float Crumble = (Stone-Body)*.95f + (Gravel-Stone)*.46f + (Air-Gravel)*.12f;
            const float Strike = Thump * (.57f*FMath::Sin(PhaseRad*1.24f) + 1.4f*Crumble);
            const float Fade = FMath::SmoothStep(0.f,.045f,Time)*FMath::SmoothStep(0.f,.035f,Duration-Time);
            Samples[I] = int16(28500.f * Fade * FMath::Tanh(Rumble + Crumble + Strike));
            continue;
        }
        const float Phase = UE_TWO_PI*Frequency*Time*(bMoving || bChime ? 1.f : 1.f-.26f*T);
        const float Tone = .46f*FMath::Sin(Phase)+.24f*FMath::Sin(Phase*1.52f);
        const float Sample = Envelope * (bChime ? Tone : Tone*.6f + 1.8f*Body + .68f*Air);
        Samples[I] = int16(18000*FMath::Clamp(Sample,-1.8f,1.8f));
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
    Falloff->Attenuation.FalloffDistance = Cue == ECue::Stop ? 2550 : 1550;
    Wave->AttenuationSettings = Falloff;
    if (auto* Player = UGameplayStatics::SpawnSoundAtLocation(this, Wave, GetActorTransform().TransformPosition(LocalPoint),
        FRotator::ZeroRotator, Gain))
    {
        TWeakObjectPtr<UAudioComponent> Handle(Player);
        Cues.Add(Handle);
        if (bMoving) MovementAudio = Player;
        FTimerHandle StopTimer;
        World->GetTimerManager().SetTimer(StopTimer, [Handle]()
        {
            if (Handle.IsValid()) { Handle->Stop(); }
        }, Duration + .06f, false);
    }
}

void AGirlSaviorRollingBoulder::PlayContact(FVector WorldPoint, bool bProtected)
{
    PlayCue(GetActorTransform().InverseTransformPosition(WorldPoint), bProtected ? ECue::Shield : ECue::Impact);
}

void AGirlSaviorRollingBoulder::StopAudio()
{
    for (auto& Cue : Cues) if (Cue.IsValid()) Cue->Stop();
    Cues.Reset();
    MovementAudio.Reset();
}
