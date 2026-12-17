#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::Slip
{
constexpr double MarkInsetCm = 350.;
constexpr double ResponseSeconds = 1.;

inline FVector2D HalfSize(int32 Tier)
{
    const FVector2D Original = Tier == 2 ? FVector2D(360,320) : FVector2D(430,Tier == 1 ? 240 : 500);
    return Original * FMath::Sqrt(1.5);
}

inline double TrialX(int32 Tier) { return HalfSize(Tier).X + 70.; }
inline FVector2D ColumnCenter() { return {330,510}; }

struct FDrift
{
    void Reset()
    {
        MovingSeconds = 0.;
        PulseSeconds = 0.;
    }

    FVector Steer(FVector Target, FVector Current, double MaxSpeed, double Seconds, int32 SurfaceSeed)
    {
        // Vary the heading only while cruising. A new acceleration, reversal or stop owns its entire response.
        if (Target.IsNearlyZero() || Current.Size2D() < MaxSpeed*.85
            || FVector::DotProduct(Target.GetSafeNormal2D(), Current.GetSafeNormal2D()) < .9)
        {
            Reset();
            return Target;
        }
        if (MovingSeconds == 0.)
        {
            Sequence.Initialize(HashCombineFast(SurfaceSeed, ++Crossing));
            Side = Sequence.RandRange(0,1) ? 1. : -1.;
            NextPulse();
        }
        MovingSeconds += Seconds;
        if (MovingSeconds <= .15) { return Target; }
        PulseSeconds += FMath::Min(Seconds, MovingSeconds-.15);
        while (PulseSeconds >= PulseDuration)
        {
            PulseSeconds -= PulseDuration;
            Side = -Side;
            NextPulse();
        }
        const double Angle = Side * Degrees * FMath::Square(FMath::Sin(UE_DOUBLE_PI * PulseSeconds / PulseDuration));
        return Target.RotateAngleAxis(Angle, FVector::UpVector);
    }

private:
    void NextPulse()
    {
        Degrees = Sequence.FRandRange(7.f, 11.f);
        PulseDuration = Sequence.FRandRange(.65f,.85f);
    }

    FRandomStream Sequence;
    uint32 Crossing = 0;
    double Side = 1., Degrees = 0., MovingSeconds = 0., PulseSeconds = 0., PulseDuration = 1.;
};

inline double ResponseRate(FVector Current, FVector Target, double MaxSpeed, double NormalSeconds)
{
    const bool bTurnOrBrake = !Current.IsNearlyZero() && (Target.SizeSquared2D() < Current.SizeSquared2D()
        || !Target.GetSafeNormal2D().Equals(Current.GetSafeNormal2D(), .001));
    return FMath::Max(MaxSpeed, (Target - Current).Size2D()) / (bTurnOrBrake ? ResponseSeconds : NormalSeconds);
}
}
