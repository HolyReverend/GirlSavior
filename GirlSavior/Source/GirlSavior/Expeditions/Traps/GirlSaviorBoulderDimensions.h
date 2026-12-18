#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::Boulder
{
// Centimetres in the room frame. +Y follows the player, +X runs from right to left.
constexpr double Radius = 155.;
constexpr double StartX = -1040.;
constexpr double EndX = 1005.;
constexpr double Edge = 190.;
constexpr double PlateHalfWidth = 270.;
constexpr double PlateHalfDepth = 50.;
constexpr double PlateY = -910.;
constexpr double ChestX = -370.;
constexpr double ChestY = 505.;
constexpr double Warning = .72;
constexpr double Travel = 3.07;
constexpr double Total = Warning + Travel;
constexpr double Speed = (EndX-StartX)/Travel;
constexpr double DoorHalfWidth = 170.;
// Two flush runs start at the door jambs and share an edge with the crossbar.
constexpr double ArmInnerX = DoorHalfWidth;
constexpr double ArmWidth = PlateHalfWidth - ArmInnerX;
constexpr double ArmStartY = -1160.;
constexpr double ArmEndY = PlateY - PlateHalfDepth;
static_assert(ArmEndY > ArmStartY && ArmWidth == PlateHalfDepth * 2.);

inline bool CrossesPressureTiles(const FVector& From, const FVector& Feet)
{
    // Do not sweep a relocation between rooms as movement across a tile.
    const bool bSweep = FVector::DistSquared(From,Feet) <= FMath::Square(400.);
    const auto Touches = [&](double MinX, double MaxX, double MinY, double MaxY)
    {
        const FBox Bounds(FVector(MinX,MinY,-24.),FVector(MaxX,MaxY,42.));
        return Bounds.IsInsideOrOn(Feet) || (bSweep && FMath::LineBoxIntersection(Bounds,From,Feet,Feet-From));
    };
    return Touches(-PlateHalfWidth,PlateHalfWidth,ArmEndY,PlateY+PlateHalfDepth)
        || Touches(ArmInnerX,PlateHalfWidth,ArmStartY,ArmEndY)
        || Touches(-PlateHalfWidth,-ArmInnerX,ArmStartY,ArmEndY);
}

inline float X(double Remaining)
{
    return float(EndX - Speed * FMath::Clamp(Remaining,0.,Travel));
}
}
