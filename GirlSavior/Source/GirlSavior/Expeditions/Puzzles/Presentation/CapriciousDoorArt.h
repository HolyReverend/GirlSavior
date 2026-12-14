#pragma once

#include "CoreMinimal.h"

class AActor;
class UProceduralMeshComponent;

namespace GirlSavior::CapriciousDoor
{
struct FArt
{
    bool Install(AActor& Owner, FVector CentreLocal, FVector PlaqueLocal, uint32 Seed, int32 Direction);
    void Project(int32 Start, int32 Count, int32 ErrorIndex, bool bBlocked, bool bSolved,
        float Visibility, float Failure, float RecentProgress);
    bool UpdateSuccessWave(int32 FirstPrint, double ElapsedSeconds);
    void Reset();

private:
    using FPart = TWeakObjectPtr<UProceduralMeshComponent>;
    FPart Bust, Plinth, Ring, Plaque, Fills, Origin, Next, Broken, Blocked, Closure;
    FVector Centre = FVector::ZeroVector;
    int32 TravelSign = 1;
};
}
