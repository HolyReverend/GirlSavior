#include "Expeditions/Puzzles/CapriciousDoorLap.h"
#include "Misc/Crc.h"

namespace GirlSavior::CapriciousDoor
{
namespace
{
constexpr double PrintPitch = UE_DOUBLE_TWO_PI / PrintCount;
constexpr double FlashPeak = .20;
constexpr double FadeStart = .34;
constexpr double InvisibleAt = .85;
constexpr double ReturnAt = InvisibleAt + 2.5;
constexpr double ReadyAt = ReturnAt + .65;
constexpr double StepBlend = .16;

int32 FindPrint(const FVector2D& Feet)
{
    const double PrintCoordinate = FMath::Atan2(Feet.Y, Feet.X) / PrintPitch;
    const int32 Nearest = FMath::RoundToInt(PrintCoordinate);
    return FMath::Abs(PrintCoordinate - Nearest) <= .32 ? (Nearest + PrintCount) % PrintCount : INDEX_NONE;
}
}

FVector PrintOffset(int32 Index)
{
    return FVector(FMath::Cos(Index * PrintPitch), FMath::Sin(Index * PrintPitch), 0.) * RadiusCm;
}

int32 ChoosePrintDirection(int32 RouteSeed)
{
    // The frozen route seed survives Continue. Keep this draw independent of rewards and surface variation.
    const uint32 Seed = FCrc::MemCrc32(&RouteSeed, sizeof(RouteSeed), 0x504C4150u);
    return FRandomStream(static_cast<int32>(Seed)).RandHelper(2) == 0 ? -1 : 1;
}

bool FLap::IsReady(double NowSeconds) const
{
    return !FailedAt.IsSet() || NowSeconds >= FailedAt.GetValue() + ReadyAt;
}

FPrintFeedback FLap::FeedbackAt(double NowSeconds) const
{
    FPrintFeedback Cue;
    if (!IsReady(NowSeconds))
    {
        const double Age = NowSeconds - FailedAt.GetValue();
        if (Age < InvisibleAt)
        {
            Cue.ErrorIndex = ErrorIndex;
            Cue.Failure = float(FMath::SmoothStep(0., FlashPeak, Age));
            Cue.Visibility = float(1. - FMath::SmoothStep(FadeStart, InvisibleAt, Age));
            Cue.Start = PreviousStart;
            Cue.Count = PreviousCount;
        }
        else
        {
            Cue.Visibility = float(FMath::SmoothStep(ReturnAt, ReadyAt, Age));
        }
        return Cue;
    }
    Cue.Start = Start;
    Cue.Count = Count;
    Cue.RecentProgress = float(FMath::SmoothStep(0., StepBlend, NowSeconds - AcceptedAt));
    return Cue;
}

FLap::EResult FLap::FailAt(int32 Index, double NowSeconds)
{
    if (!Count) { Previous.Reset(); Contact = INDEX_NONE; return EResult::Unchanged; }
    PreviousStart = Start;
    PreviousCount = Count;
    ErrorIndex = Index;
    FailedAt = NowSeconds;
    Start = Last = Contact = INDEX_NONE;
    Count = 0;
    Previous.Reset();
    return EResult::Reset;
}

FLap::EResult FLap::StepOn(int32 Index, double NowSeconds)
{
    if (Index == Contact) { return EResult::Unchanged; }
    Contact = Index;
    if (Index == INDEX_NONE || Index == Last) { return EResult::Unchanged; }
    if (Count == 0)
    {
        Start = Last = Index;
        Count = 1;
        AcceptedAt = NowSeconds;
        return EResult::Advanced;
    }
    const int32 Delta = (Index - Last + PrintCount) % PrintCount;
    const int32 Sign = Delta == 1 ? 1 : (Delta == PrintCount - 1 ? -1 : 0);
    if (Sign != Direction) { return FailAt(Index, NowSeconds); }
    AcceptedAt = NowSeconds;
    Last = Index;
    if (Index == Start && Count == PrintCount) { return EResult::Completed; }
    ++Count;
    return EResult::Advanced;
}

FLap::EResult FLap::Sample(FVector2D Feet, double NowSeconds)
{
    if (!IsReady(NowSeconds)) { return EResult::Unchanged; }
    FailedAt.Reset();
    const FVector2D From = Previous.Get(Feet);
    const double Distance = (Feet - From).Size();
    if (Feet.ContainsNaN() || Distance > RadiusCm) { return FailAt(Last, NowSeconds); }

    // Subdivide below the narrowest gap so a slow frame cannot skip a contact or cut through the plinth.
    const int32 Samples = FMath::Max(1, FMath::CeilToInt(Distance / 10.));
    Previous = Feet;
    EResult Result = EResult::Unchanged;
    for (int32 I = 1; I <= Samples; ++I)
    {
        const FVector2D Position = FMath::Lerp(From, Feet, double(I) / Samples);
        if (!FMath::IsWithinInclusive(Position.SizeSquared(), FMath::Square(RadiusCm - HalfWidthCm),
            FMath::Square(RadiusCm + HalfWidthCm)))
        {
            return FailAt(Last, NowSeconds);
        }
        const auto Step = StepOn(FindPrint(Position), NowSeconds);
        if (Step == EResult::Reset || Step == EResult::Completed) { return Step; }
        if (Step == EResult::Advanced) { Result = Step; }
    }
    return Result;
}
}
