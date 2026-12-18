#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class UWorld;

struct FGirlSaviorPassageAudio
{
    void Tick(UWorld& World, double StationFromCampCm, bool bInCombat,
        const TOptional<FVector>& HearthWorldLocation, FVector HeroWorldLocation);
    void GateChanged(UWorld& World, FVector Position, bool bOpen);
    void Stop();

private:
    struct FGateSound
    {
        TWeakObjectPtr<UAudioComponent> Component;
        FVector Position;
        bool bOpen;
    };

    TWeakObjectPtr<UAudioComponent> CampBed;
    TWeakObjectPtr<UAudioComponent> TunnelBed;
    TArray<FGateSound> GateSounds;
};
