#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::RunawayKey
{
inline const FName FamilyId(TEXT("RunawayKey"));
inline const FVector Plinth(525, 335, 0);
inline const FVector Pier(290, 475, 0);
inline const FVector FirstExit(95, 300, 0);
inline const FVector SecondCorner(-390, 650, 0);
inline const FVector Cache(450, -430, 0);
inline const FVector Lock(740, 255, 0);
inline const FVector Path[] = {Plinth, FVector(540, 675, 0), FVector(95, 675, 0), FirstExit};
inline const FVector ActionHeight(0, 0, 90);
inline const FVector PlinthHeight(0, 0, 36);

enum class EPhase : uint8 { Perched, Running, Waiting, Captured, Inserted };

struct FChase
{
    EPhase Phase = EPhase::Perched;
    FVector Feet = Plinth + PlinthHeight;
    double DistanceCm = 0;
    double ElapsedSeconds = 0.;
    double FallSeconds = 0.;
    double HeadingDegrees = 135.;
    double SpeedRatio = 0.;
    double Fatigue = 0.;
    double CruiseSpeed = 0.;
    double FirstExitDistance = 0.;
    TArray<FVector> Samples;
    TArray<double> ArcLengths;
    uint32 AttemptSeed = 0;
    bool HasPassedPier() const { return FirstExitDistance > 0 && DistanceCm >= FirstExitDistance; }
    FVector AtDistance(double Cm) const;
    FVector InterceptHint() const { return AtDistance(DistanceCm + 350.); }
    static constexpr double FallDuration = .65;
    static constexpr double TimeLimit = 15.;
    bool bWasDashing = false;

    bool HasKey() const { return Phase == EPhase::Captured || Phase == EPhase::Inserted; }
    void ResetUncaught();
    void Advance(const FVector& Hero, bool bDashing, double DeltaSeconds, double HeroSpeed, double StartRadiusCm, double StopRadiusCm);
};
}
