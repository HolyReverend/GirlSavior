#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::CapriciousDoor
{
inline const FName StatueSourceId(TEXT("CapriciousDoor.Statue"));
inline constexpr int32 PrintCount = 12;
inline constexpr double RadiusCm = 225.;
inline constexpr double HalfWidthCm = 75.;

FVector PrintOffset(int32 Index);

int32 ChoosePrintDirection(int32 RouteSeed);

struct FPrintFeedback
{
    int32 Start = INDEX_NONE;
    int32 Count = 0;
    int32 ErrorIndex = INDEX_NONE;
    float Visibility = 1.f;
    float Failure = 0.f;
    float RecentProgress = 1.f;
};

struct FLap
{
    explicit FLap(int32 AssignedDirection = 1) : Direction(AssignedDirection) { check(Direction == 1 || Direction == -1); }
    int32 Start = INDEX_NONE;
    int32 Direction;
    int32 Count = 0;
    int32 Last = INDEX_NONE;

    enum class EResult : uint8 { Unchanged, Advanced, Reset, Completed };
    EResult Sample(FVector2D FeetFromCentreCm, double NowSeconds);
    bool IsReady(double NowSeconds) const;
    FPrintFeedback FeedbackAt(double NowSeconds) const;
    void Clear() { *this = FLap(Direction); }
    void Interrupt()
    {
        if (Previous.IsSet()) { Clear(); }
    }

private:
    EResult StepOn(int32 Index, double NowSeconds);
    EResult FailAt(int32 Index, double NowSeconds);
    double AcceptedAt = -1.;
    TOptional<double> FailedAt;
    int32 ErrorIndex = INDEX_NONE;
    int32 PreviousStart = INDEX_NONE;
    int32 PreviousCount = 0;
    TOptional<FVector2D> Previous;
    int32 Contact = INDEX_NONE;
};
}
