#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::Stonebreaker
{
enum class EAttack : uint8
{
    None,
    Slab,
    Wave
};

EAttack SelectAttack(float DistanceCm, float SlabRangeCm, float WaveRangeCm);

struct FLineSegment
{
    FVector Start;
    FVector End;
};

class FClippedFan
{
public:
    using FClearRangeTrace = TFunctionRef<float(const FVector& Start, const FVector& UnitDirection, float LimitCm)>;
    using FContactEligibility = TFunctionRef<bool(const FVector& FloorPoint, const FVector& CapsuleCenter)>;

    // Rechecking a committed fan keeps its original pose and can only shorten its visible reach.
    static FClippedFan Build(const FVector& Origin, const FVector& Heading, float HalfAngleDegrees, float MaxRangeCm,
        FClearRangeTrace TraceClearRange, const FClippedFan* LockedFan = nullptr);

    TArray<float> CaptureWedgeReachCm() const;
    bool TryApplyWedgeReachCm(TConstArrayView<float> ReachByWedgeCm);

    TArray<FLineSegment> GetArcSegments(float RadiusCm, float MinReachCm = 0.f) const;
    TArray<FLineSegment> GetRadialSegments(float InnerRadiusCm, float OuterRadiusCm) const;
    TArray<FLineSegment> GetOuterBoundarySegments(float InnerRadiusCm = 0.f, float MaxOuterRadiusCm = TNumericLimits<float>::Max()) const;

    bool OverlapsCapsule(const FVector& CapsuleCenter, float CapsuleRadiusCm, FContactEligibility IsEligibleContact) const;
    bool SweepCrestAgainstCapsule(const FVector& PreviousCapsuleCenter, const FVector& CurrentCapsuleCenter, float CapsuleRadiusCm,
        float PreviousInnerRadiusCm, float CurrentInnerRadiusCm, float CrestThicknessCm, FContactEligibility IsEligibleContact) const;

private:
    struct FWedge
    {
        FVector2D StartDirection;
        FVector2D MiddleDirection;
        FVector2D EndDirection;
        float ReachCm = 0.f;
    };

    FVector FloorOrigin = FVector::ZeroVector;
    TArray<FWedge> Wedges;
    bool bClosed = false;
};
}
