#include "Enemies/GirlSaviorStonebreakerAttacks.h"

namespace GirlSavior::Stonebreaker
{
namespace
{
constexpr float MaxWedgeDegrees = 10.f;
constexpr double ContactToleranceCm = 0.00001;
constexpr double TimeTolerance = 0.00000001;

using FContactTimes = TArray<double, TInlineAllocator<32>>;

FVector ToWorld(const FVector& Origin, const FVector2D& Offset)
{
    return Origin + FVector(Offset.X, Offset.Y, 0.0);
}

FVector2D ClosestPointOnWedge(const FVector2D& Center, const FVector2D& StartDirection, const FVector2D& EndDirection,
    double InnerRadiusCm, double OuterRadiusCm)
{
    if (FVector2D::CrossProduct(StartDirection, Center) >= 0.0 && FVector2D::CrossProduct(EndDirection, Center) <= 0.0
        && !Center.IsNearlyZero())
    {
        const double DistanceCm = Center.Size();
        return Center * (FMath::Clamp(DistanceCm, InnerRadiusCm, OuterRadiusCm) / DistanceCm);
    }

    const FVector2D StartPoint = StartDirection * FMath::Clamp(FVector2D::DotProduct(Center, StartDirection), InnerRadiusCm, OuterRadiusCm);
    const FVector2D EndPoint = EndDirection * FMath::Clamp(FVector2D::DotProduct(Center, EndDirection), InnerRadiusCm, OuterRadiusCm);
    return (Center - StartPoint).SizeSquared() <= (Center - EndPoint).SizeSquared() ? StartPoint : EndPoint;
}

void AddTimeInInterval(FContactTimes& Times, double Time, double StartTime, double EndTime)
{
    if (Time > StartTime && Time < EndTime)
    {
        Times.Add(Time);
    }
}

void AddLinearRoot(FContactTimes& Times, double ValueAtZero, double Slope, double StartTime, double EndTime)
{
    if (FMath::Abs(Slope) > TimeTolerance)
    {
        AddTimeInInterval(Times, -ValueAtZero / Slope, StartTime, EndTime);
    }
}

void AddDistanceRoots(FContactTimes& Times, const FVector2D& InitialOffset, const FVector2D& OffsetDelta,
    double InitialRadiusCm, double RadiusDeltaCm, double StartTime, double EndTime)
{
    // Both the offset and radius are linear in time, so equality of their squares is quadratic.
    const double A = OffsetDelta.SizeSquared() - FMath::Square(RadiusDeltaCm);
    const double B = 2.0 * (FVector2D::DotProduct(InitialOffset, OffsetDelta) - InitialRadiusCm * RadiusDeltaCm);
    const double C = InitialOffset.SizeSquared() - FMath::Square(InitialRadiusCm);
    if (FMath::Abs(A) <= TimeTolerance)
    {
        AddLinearRoot(Times, C, B, StartTime, EndTime);
        return;
    }

    const double Discriminant = B * B - 4.0 * A * C;
    const double DiscriminantTolerance = 1.e-14 * (FMath::Square(B) + FMath::Abs(4.0 * A * C));
    if (Discriminant < -DiscriminantTolerance)
    {
        return;
    }

    const double RootDistance = FMath::Sqrt(FMath::Max(0.0, Discriminant));
    const double StableNumerator = -0.5 * (B + (B >= 0.0 ? RootDistance : -RootDistance));
    if (FMath::Abs(StableNumerator) <= TimeTolerance)
    {
        AddTimeInInterval(Times, -B / (2.0 * A), StartTime, EndTime);
        return;
    }
    AddTimeInInterval(Times, StableNumerator / A, StartTime, EndTime);
    AddTimeInInterval(Times, C / StableNumerator, StartTime, EndTime);
}

void AddRayContactTimes(FContactTimes& Times, const FVector2D& RayDirection, const FVector2D& InitialCenter, const FVector2D& CenterDelta,
    double InitialInnerCm, double InnerDeltaCm, double InitialOuterCm, double OuterDeltaCm, double CapsuleRadiusCm,
    double StartTime, double EndTime)
{
    const double InitialAcrossRay = FVector2D::CrossProduct(RayDirection, InitialCenter);
    const double AcrossRayDelta = FVector2D::CrossProduct(RayDirection, CenterDelta);
    AddLinearRoot(Times, InitialAcrossRay, AcrossRayDelta, StartTime, EndTime);
    AddLinearRoot(Times, InitialAcrossRay - CapsuleRadiusCm, AcrossRayDelta, StartTime, EndTime);
    AddLinearRoot(Times, InitialAcrossRay + CapsuleRadiusCm, AcrossRayDelta, StartTime, EndTime);

    AddDistanceRoots(Times, InitialCenter - RayDirection * InitialInnerCm, CenterDelta - RayDirection * InnerDeltaCm,
        CapsuleRadiusCm, 0.0, StartTime, EndTime);
    AddDistanceRoots(Times, InitialCenter - RayDirection * InitialOuterCm, CenterDelta - RayDirection * OuterDeltaCm,
        CapsuleRadiusCm, 0.0, StartTime, EndTime);
}
}

EAttack SelectAttack(float DistanceCm, float SlabRangeCm, float WaveRangeCm)
{
    if (DistanceCm < 0.f)
    {
        return EAttack::None;
    }
    if (DistanceCm <= SlabRangeCm)
    {
        return EAttack::Slab;
    }
    return DistanceCm <= WaveRangeCm ? EAttack::Wave : EAttack::None;
}

FClippedFan FClippedFan::Build(const FVector& Origin, const FVector& Heading, float HalfAngleDegrees, float MaxRangeCm,
    FClearRangeTrace TraceClearRange, const FClippedFan* LockedFan)
{
    FClippedFan Fan;
    const auto TraceReach = [&](const FVector2D& Direction, float LimitCm)
    {
        if (LimitCm <= 0.f)
        {
            return 0.f;
        }
        return FMath::Clamp(TraceClearRange(Fan.FloorOrigin, FVector(Direction.X, Direction.Y, 0.0), LimitCm), 0.f, LimitCm);
    };

    if (LockedFan)
    {
        Fan = *LockedFan;
        for (FWedge& Wedge : Fan.Wedges)
        {
            const float LockedReachCm = Wedge.ReachCm;
            Wedge.ReachCm = FMath::Min3(TraceReach(Wedge.StartDirection, LockedReachCm),
                TraceReach(Wedge.MiddleDirection, LockedReachCm), TraceReach(Wedge.EndDirection, LockedReachCm));
        }
        return Fan;
    }

    Fan.FloorOrigin = Origin;
    HalfAngleDegrees = FMath::Clamp(HalfAngleDegrees, 0.f, 180.f);
    if (HalfAngleDegrees <= 0.f || MaxRangeCm <= 0.f)
    {
        return Fan;
    }
    Fan.bClosed = HalfAngleDegrees == 180.f;

    const double StartAngleDegrees = FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X)) - HalfAngleDegrees;
    const int32 WedgeCount = FMath::CeilToInt(HalfAngleDegrees * 2.f / MaxWedgeDegrees);
    const double WedgeDegrees = HalfAngleDegrees * 2.0 / WedgeCount;
    const auto DirectionAtWedge = [&](double WedgeIndex)
    {
        const double Angle = FMath::DegreesToRadians(StartAngleDegrees + WedgeIndex * WedgeDegrees);
        return FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
    };

    Fan.Wedges.Reserve(WedgeCount);
    const FVector2D FirstDirection = DirectionAtWedge(0.0);
    const float FirstReachCm = TraceReach(FirstDirection, MaxRangeCm);
    FVector2D StartDirection = FirstDirection;
    float StartReachCm = FirstReachCm;
    for (int32 WedgeIndex = 0; WedgeIndex < WedgeCount; ++WedgeIndex)
    {
        const bool bCloseLastWedge = Fan.bClosed && WedgeIndex + 1 == WedgeCount;
        const FVector2D MiddleDirection = DirectionAtWedge(WedgeIndex + 0.5);
        const FVector2D EndDirection = bCloseLastWedge ? FirstDirection : DirectionAtWedge(WedgeIndex + 1);
        const float EndReachCm = bCloseLastWedge ? FirstReachCm : TraceReach(EndDirection, MaxRangeCm);
        const float MiddleReachCm = TraceReach(MiddleDirection, MaxRangeCm);
        Fan.Wedges.Add({StartDirection, MiddleDirection, EndDirection, FMath::Min3(StartReachCm, MiddleReachCm, EndReachCm)});
        StartDirection = EndDirection;
        StartReachCm = EndReachCm;
    }
    return Fan;
}

TArray<float> FClippedFan::CaptureWedgeReachCm() const
{
    TArray<float> ReachByWedgeCm;
    ReachByWedgeCm.Reserve(Wedges.Num());
    for (const FWedge& Wedge : Wedges)
    {
        ReachByWedgeCm.Add(Wedge.ReachCm);
    }
    return ReachByWedgeCm;
}

bool FClippedFan::TryApplyWedgeReachCm(TConstArrayView<float> ReachByWedgeCm)
{
    if (ReachByWedgeCm.Num() != Wedges.Num())
    {
        return false;
    }
    for (int32 Index = 0; Index < Wedges.Num(); ++Index)
    {
        if (!FMath::IsFinite(ReachByWedgeCm[Index]) || ReachByWedgeCm[Index] < 0.f
            || ReachByWedgeCm[Index] > Wedges[Index].ReachCm)
        {
            return false;
        }
    }
    for (int32 Index = 0; Index < Wedges.Num(); ++Index)
    {
        Wedges[Index].ReachCm = ReachByWedgeCm[Index];
    }
    return true;
}

TArray<FLineSegment> FClippedFan::GetArcSegments(float RadiusCm, float MinReachCm) const
{
    TArray<FLineSegment> Segments;
    Segments.Reserve(Wedges.Num());
    for (const FWedge& Wedge : Wedges)
    {
        const float ClippedRadiusCm = FMath::Min(Wedge.ReachCm, RadiusCm);
        if (ClippedRadiusCm > 0.f && ClippedRadiusCm >= MinReachCm)
        {
            Segments.Add({ToWorld(FloorOrigin, Wedge.StartDirection * ClippedRadiusCm),
                ToWorld(FloorOrigin, Wedge.EndDirection * ClippedRadiusCm)});
        }
    }
    return Segments;
}

TArray<FLineSegment> FClippedFan::GetRadialSegments(float InnerRadiusCm, float OuterRadiusCm) const
{
    TArray<FLineSegment> Segments;
    if (Wedges.IsEmpty() || InnerRadiusCm < 0.f || OuterRadiusCm <= InnerRadiusCm)
    {
        return Segments;
    }
    Segments.Reserve(Wedges.Num() + 1);
    const auto AddExposedEdge = [&](const FVector2D& Direction, float PreviousReachCm, float NextReachCm)
    {
        const float PreviousEdgeCm = FMath::Clamp(PreviousReachCm, InnerRadiusCm, OuterRadiusCm);
        const float NextEdgeCm = FMath::Clamp(NextReachCm, InnerRadiusCm, OuterRadiusCm);
        if (PreviousEdgeCm != NextEdgeCm)
        {
            Segments.Add({ToWorld(FloorOrigin, Direction * PreviousEdgeCm), ToWorld(FloorOrigin, Direction * NextEdgeCm)});
        }
    };

    float PreviousReachCm = bClosed ? Wedges.Last().ReachCm : 0.f;
    for (const FWedge& Wedge : Wedges)
    {
        AddExposedEdge(Wedge.StartDirection, PreviousReachCm, Wedge.ReachCm);
        PreviousReachCm = Wedge.ReachCm;
    }
    if (!bClosed)
    {
        AddExposedEdge(Wedges.Last().EndDirection, PreviousReachCm, 0.f);
    }
    return Segments;
}

TArray<FLineSegment> FClippedFan::GetOuterBoundarySegments(float InnerRadiusCm, float MaxOuterRadiusCm) const
{
    TArray<FLineSegment> Segments = GetArcSegments(MaxOuterRadiusCm, InnerRadiusCm);
    Segments.Append(GetRadialSegments(InnerRadiusCm, MaxOuterRadiusCm));
    return Segments;
}

bool FClippedFan::OverlapsCapsule(const FVector& CapsuleCenter, float CapsuleRadiusCm, FContactEligibility IsEligibleContact) const
{
    if (CapsuleRadiusCm < 0.f)
    {
        return false;
    }

    const FVector2D Center(CapsuleCenter - FloorOrigin);
    const double AllowedDistanceSquared = FMath::Square(CapsuleRadiusCm + ContactToleranceCm);
    for (const FWedge& Wedge : Wedges)
    {
        if (Wedge.ReachCm <= 0.f)
        {
            continue;
        }
        const FVector2D Point = ClosestPointOnWedge(Center, Wedge.StartDirection, Wedge.EndDirection, 0.0, Wedge.ReachCm);
        if ((Center - Point).SizeSquared() <= AllowedDistanceSquared && IsEligibleContact(ToWorld(FloorOrigin, Point), CapsuleCenter))
        {
            return true;
        }
    }
    return false;
}

bool FClippedFan::SweepCrestAgainstCapsule(const FVector& PreviousCapsuleCenter, const FVector& CurrentCapsuleCenter, float CapsuleRadiusCm,
    float PreviousInnerRadiusCm, float CurrentInnerRadiusCm, float CrestThicknessCm, FContactEligibility IsEligibleContact) const
{
    if (CapsuleRadiusCm < 0.f || PreviousInnerRadiusCm < 0.f || CurrentInnerRadiusCm < PreviousInnerRadiusCm || CrestThicknessCm <= 0.f)
    {
        return false;
    }

    const FVector2D InitialCenter(PreviousCapsuleCenter - FloorOrigin);
    const FVector2D FinalCenter(CurrentCapsuleCenter - FloorOrigin);
    const FVector2D CenterDelta = FinalCenter - InitialCenter;
    const double InitialInnerCm = PreviousInnerRadiusCm;
    const double InnerDeltaCm = static_cast<double>(CurrentInnerRadiusCm) - InitialInnerCm;
    const double InitialOuterCm = InitialInnerCm + CrestThicknessCm;
    const double AllowedDistanceSquared = FMath::Square(CapsuleRadiusCm + ContactToleranceCm);

    for (const FWedge& Wedge : Wedges)
    {
        if (Wedge.ReachCm <= 0.f || Wedge.ReachCm < InitialInnerCm)
        {
            continue;
        }
        if (FMath::Max(FVector2D::CrossProduct(Wedge.StartDirection, InitialCenter),
                FVector2D::CrossProduct(Wedge.StartDirection, FinalCenter)) < -CapsuleRadiusCm - ContactToleranceCm
            || FMath::Min(FVector2D::CrossProduct(Wedge.EndDirection, InitialCenter),
                FVector2D::CrossProduct(Wedge.EndDirection, FinalCenter)) > CapsuleRadiusCm + ContactToleranceCm)
        {
            continue;
        }
        const double EndTime = InnerDeltaCm > 0.0 ? FMath::Min(1.0, (Wedge.ReachCm - InitialInnerCm) / InnerDeltaCm) : 1.0;
        const double OuterClipTime = InnerDeltaCm > 0.0 ? FMath::Clamp((Wedge.ReachCm - InitialOuterCm) / InnerDeltaCm, 0.0, EndTime)
            : (InitialOuterCm <= Wedge.ReachCm ? EndTime : 0.0);
        const auto CheckContactAtTime = [&](double Time)
        {
            const FVector2D CenterAtTime = InitialCenter + CenterDelta * Time;
            const double InnerAtTimeCm = FMath::Min(InitialInnerCm + InnerDeltaCm * Time, static_cast<double>(Wedge.ReachCm));
            const double OuterAtTimeCm = FMath::Min(InitialOuterCm + InnerDeltaCm * Time, static_cast<double>(Wedge.ReachCm));
            const FVector2D Point = ClosestPointOnWedge(CenterAtTime, Wedge.StartDirection, Wedge.EndDirection, InnerAtTimeCm, OuterAtTimeCm);
            return (CenterAtTime - Point).SizeSquared() <= AllowedDistanceSquared
                && IsEligibleContact(ToWorld(FloorOrigin, Point), FMath::Lerp(PreviousCapsuleCenter, CurrentCapsuleCenter, Time));
        };
        const auto CheckInterval = [&](double IntervalStart, double IntervalEnd, double OuterAtZeroCm, double OuterDeltaCm)
        {
            if (IntervalStart == IntervalEnd)
            {
                return CheckContactAtTime(IntervalStart);
            }

            FContactTimes Times = {IntervalStart, IntervalEnd};
            // Contact can begin or end only at an arc, an edge ray, or an endpoint of an edge ray.
            AddDistanceRoots(Times, InitialCenter, CenterDelta, InitialInnerCm - CapsuleRadiusCm, InnerDeltaCm, IntervalStart, IntervalEnd);
            AddDistanceRoots(Times, InitialCenter, CenterDelta, OuterAtZeroCm + CapsuleRadiusCm, OuterDeltaCm, IntervalStart, IntervalEnd);
            AddRayContactTimes(Times, Wedge.StartDirection, InitialCenter, CenterDelta, InitialInnerCm, InnerDeltaCm, OuterAtZeroCm,
                OuterDeltaCm, CapsuleRadiusCm, IntervalStart, IntervalEnd);
            AddRayContactTimes(Times, Wedge.EndDirection, InitialCenter, CenterDelta, InitialInnerCm, InnerDeltaCm, OuterAtZeroCm,
                OuterDeltaCm, CapsuleRadiusCm, IntervalStart, IntervalEnd);
            Times.Sort();

            if (CheckContactAtTime(Times[0]))
            {
                return true;
            }
            for (int32 Index = 1; Index < Times.Num(); ++Index)
            {
                const double PreviousTime = Times[Index - 1];
                const double Time = Times[Index];
                if (Time > PreviousTime
                    && (CheckContactAtTime((Time + PreviousTime) * 0.5) || CheckContactAtTime(Time)))
                {
                    return true;
                }
            }
            return false;
        };

        if ((OuterClipTime > 0.0 && CheckInterval(0.0, OuterClipTime, InitialOuterCm, InnerDeltaCm))
            || (OuterClipTime < EndTime && CheckInterval(OuterClipTime, EndTime, Wedge.ReachCm, 0.0))
            || (EndTime == 0.0 && CheckContactAtTime(0.0)))
        {
            return true;
        }
    }
    return false;
}
}
