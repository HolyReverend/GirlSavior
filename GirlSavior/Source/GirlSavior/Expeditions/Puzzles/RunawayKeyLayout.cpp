#include "Expeditions/Puzzles/RunawayKeyLayout.h"
#include "Algo/BinarySearch.h"

namespace GirlSavior::RunawayKey
{
namespace
{
constexpr double LaunchSeconds = .65;
constexpr double LimpSeconds = 3.;

// Integral of smoothstep. Evaluating distance from time avoids accumulating frame-rate error.
double EasedSeconds(double Time, double Duration)
{
    const double T = FMath::Clamp(Time / Duration, 0., 1.);
    return Duration * T*T*T * (1.-.5*T) + FMath::Max(0., Time-Duration);
}

double RunningSeconds(double Time)
{
    return EasedSeconds(Time, LaunchSeconds) - .8 * EasedSeconds(Time - (FChase::TimeLimit - LimpSeconds), LimpSeconds);
}

void BuildCourse(FChase& Chase, double HeroSpeed)
{
    FRandomStream Stream(static_cast<int32>(Chase.AttemptSeed));
    const double Target = HeroSpeed * RunningSeconds(FChase::TimeLimit);
    double Best = TNumericLimits<double>::Max();
    TArray<FVector> Curve;
    TArray<double> Lengths;
    Curve.Reserve(224);
    Lengths.Reserve(224);
    // Keep the readable first cut and the last resting place. Fit a winding run through
    // the open half of the hall to the hero's travel budget, independent of loot and art.
    for (int32 Trial = 0; Trial < 48; ++Trial)
    {
        const auto Point = [&Stream](float X, float Y, float SpreadX, float SpreadY)
        {
            return FVector(X + Stream.FRandRange(-SpreadX,SpreadX), Y + Stream.FRandRange(-SpreadY,SpreadY), 0.);
        };
        TArray<FVector,TInlineAllocator<20>> Nodes;
        Nodes.Append(Path,UE_ARRAY_COUNT(Path));
        Nodes.Add(FVector(95,105,0));
        const double Side = Stream.RandBool() ? 1. : -1.;
        Nodes.Add(Point(590*Side,-30,95,115));
        Nodes.Add(Point(595*Side,-605,90,90));
        Nodes.Add(Point(20,-360,215,185));
        Nodes.Add(Point(-600*Side,-620,90,75));
        Nodes.Add(Point(-590*Side,-60,90,135));
        const int32 Loops = FMath::Clamp(FMath::RoundToInt((Target - 5700.) / 1550.) + Stream.RandRange(-1,1),0,3);
        for (int32 I=0; I<Loops; ++I)
        {
            Nodes.Add(Point(0,-540,160,135));
            Nodes.Add(Point(555*Side,-30,100,110));
            if (I+1 < Loops) { Nodes.Add(Point(-545*Side,-90,105,115)); }
        }
        Nodes.Add(Point(-155,70,100,85));
        Nodes.Add(Point(-645,310,55,120));
        Nodes.Add(SecondCorner);
        Curve.Reset();
        Lengths.Reset();
        double Length = 0., Exit = 0.;
        const auto Add = [&](FVector P)
        {
            if (!Curve.IsEmpty())
            {
                const double Delta = FVector::Dist(Curve.Last(),P);
                if (Delta < .001) { return; }
                Length += Delta;
            }
            Curve.Add(P);
            Lengths.Add(Length);
        };
        Add(Plinth);
        for (int32 I=1; I+1<Nodes.Num(); ++I)
        {
            const FVector Pivot = Nodes[I];
            if (I == 3) { Add(FirstExit); Exit = Length; continue; }
            const FVector In = Pivot-Nodes[I-1], Out = Nodes[I+1]-Pivot;
            const double Cut = FMath::Min(I <= 2 ? 85. : 210., .42 * FMath::Min(In.Size(),Out.Size()));
            const FVector A = Pivot-In.GetSafeNormal()*Cut, B = Pivot+Out.GetSafeNormal()*Cut;
            for (int32 J=0; J<=16; ++J)
            {
                const double T = J/16.;
                Add(A*FMath::Square(1.-T) + Pivot*(2.*T*(1.-T)) + B*T*T);
            }
        }
        Add(SecondCorner);
        // Prefer an oversize loop. Pull its wandering portion inward to match the
        // actual running speed, without moving the plinth, first exit or rest position.
        const double Error = FMath::Abs(Length-Target) * (Length < Target ? 10. : 1.);
        if (Error < Best)
        {
            Best = Error;
            Chase.Samples = Curve;
            Chase.ArcLengths = Lengths;
            Chase.FirstExitDistance = Exit;
            if (Length >= Target && Error < Target*.03) { break; }
        }
    }
    const auto Original = Chase.Samples;
    const int32 Begin = Algo::UpperBound(Chase.ArcLengths,Chase.FirstExitDistance);
    double Low = .65, High = 1.;
    for (int32 Pass=0; Pass<14; ++Pass)
    {
        const double Scale = (Low+High)*.5;
        for (int32 I=Begin; I<Original.Num(); ++I)
        {
            const FVector P = Original[I];
            const double Weight = FMath::SmoothStep(0.,260.,FVector::Dist(P,FirstExit))
                * FMath::SmoothStep(0.,350.,FVector::Dist(P,SecondCorner));
            // Preserve the far reaches of the hall while shortening diagonal crossings.
            const FVector Anchor(-540,-540,0);
            Chase.Samples[I] = FMath::Lerp(P,Anchor,Weight*(1.-Scale));
            Chase.ArcLengths[I] = Chase.ArcLengths[I-1] + FVector::Dist(Chase.Samples[I],Chase.Samples[I-1]);
        }
        if (Chase.ArcLengths.Last() > Target) { High = Scale; }
        else { Low = Scale; }
    }
    Chase.CruiseSpeed = Chase.ArcLengths.Last()/RunningSeconds(FChase::TimeLimit);
}
}

void FChase::ResetUncaught()
{
    if (HasKey()) { return; }
    const uint32 NextSeed = AttemptSeed + (Phase == EPhase::Perched ? 0u : 0x9E3779B9u);
    *this = {};
    AttemptSeed = NextSeed;
}

FVector FChase::AtDistance(double Cm) const
{
    if (Samples.IsEmpty() || Cm <= 0.) { return Plinth; }
    const int32 I = Algo::UpperBound(ArcLengths,Cm);
    if (I >= Samples.Num()) { return Samples.Last(); }
    return FMath::Lerp(Samples[I-1], Samples[I], (Cm-ArcLengths[I-1])/(ArcLengths[I]-ArcLengths[I-1]));
}

void FChase::Advance(const FVector& Hero, bool bDashing, double DeltaSeconds, double HeroSpeed,
    double StartRadiusCm, double StopRadiusCm)
{
    if (HasKey()) { return; }
    if (Feet.ContainsNaN() || FMath::Abs(Feet.X)>800 || FMath::Abs(Feet.Y)>800 || Feet.Z<0 || Feet.Z>100)
    {
        ResetUncaught();
        return;
    }
    if (Phase == EPhase::Waiting)
    {
        FallSeconds = FMath::Min(FallDuration,FallSeconds+DeltaSeconds);
        return;
    }
    if (Phase == EPhase::Perched)
    {
        if (FVector::Dist2D(Hero,Plinth)>StartRadiusCm) { return; }
        BuildCourse(*this,HeroSpeed);
        Phase = EPhase::Running;
    }
    const bool bLanding = bWasDashing && !bDashing;
    bWasDashing = bDashing;
    const double Previous = DistanceCm;
    ElapsedSeconds = FMath::Min(TimeLimit,ElapsedSeconds+DeltaSeconds);
    const double Goal = CruiseSpeed*RunningSeconds(ElapsedSeconds);
    Fatigue = FMath::Clamp((ElapsedSeconds-12.)/LimpSeconds,0.,1.);
    SpeedRatio = FMath::SmoothStep(0.,LaunchSeconds,ElapsedSeconds)*(1.-.8*FMath::SmoothStep(0.,1.,Fatigue));
    DistanceCm = Goal;
    if (!bDashing && Previous < FirstExitDistance && Goal >= FirstExitDistance
        && FVector::Dist2D(Hero,FirstExit)<=StopRadiusCm)
    {
        DistanceCm = FirstExitDistance;
        Phase = EPhase::Waiting;
    }
    else if (!bDashing && (bLanding || Goal > FirstExitDistance))
    {
        // Sweep short chords so a long frame cannot skip a player cutting across the route.
        for (double Start = FMath::Max(Previous,bLanding ? 150. : FirstExitDistance); Start < Goal; Start += 25.)
        {
            const double End = FMath::Min(Goal,Start+25.);
            const FVector A = AtDistance(Start), B = AtDistance(End);
            const FVector Closest = FMath::ClosestPointOnSegment(FVector(Hero.X,Hero.Y,0),A,B);
            if (FVector::Dist2D(Closest,Hero)<=StopRadiusCm)
            {
                DistanceCm = Start+FVector::Dist(A,Closest);
                Phase = EPhase::Waiting;
                break;
            }
        }
    }
    if (ElapsedSeconds >= TimeLimit && Phase == EPhase::Running)
    {
        Phase = EPhase::Waiting;
        DistanceCm = ArcLengths.Last();
    }
    Feet = AtDistance(DistanceCm);
    const double Jump = FMath::Min(1.,DistanceCm/150.);
    Feet.Z = (1.-Jump)*(PlinthHeight.Z+128.*Jump);
    const FVector Direction = AtDistance(DistanceCm+48.)-AtDistance(DistanceCm-48.);
    const double Turn = FMath::FindDeltaAngleDegrees(HeadingDegrees,Direction.Rotation().Yaw);
    HeadingDegrees += FMath::Clamp(Turn,-420.*DeltaSeconds,420.*DeltaSeconds);
}
}
