#pragma once

#include "CoreMinimal.h"

// Local cm. The opening includes the covered apron and the entire ascent.
// The actor transform is the sole placement and rotation of this frame.
struct FGirlSaviorFloorGeometry
{
    double PlateHalfLength = 200.0;
    double PlateHalfWidth = 160.0;
    double Depth = 90.0;
    double RampFootY = 260.0;
    double RampTopY = 470.0;

    FBox2D OpeningBounds() const
    {
        return FBox2D(FVector2D(-PlateHalfLength, -PlateHalfWidth), FVector2D(PlateHalfLength, RampTopY));
    }

    TArray<FVector> OpeningContour() const
    {
        const FBox2D Bounds = OpeningBounds();
        return {FVector(Bounds.Min, 0), FVector(Bounds.Max.X, Bounds.Min.Y, 0),
            FVector(Bounds.Max, 0), FVector(Bounds.Min.X, Bounds.Max.Y, 0)};
    }

    FTransform ChestToFloor() const
    {
        // Keep the front facing into the walking lane, away from the ramp.
        return FTransform(FRotator(0, 180, 0), FVector(PlateHalfLength - 85, RampFootY - 115, -Depth));
    }

    bool FitsRoom(FVector2D Size, FVector2D Center) const
    {
        const auto Bounds = OpeningBounds();
        return !Size.ContainsNaN() && !Center.ContainsNaN() && Size.GetMax() <= 10000
            && (Size * .5 - Center.GetAbs()).GetMin() >= 500
            && FMath::IsFinite(Depth) && Depth >= 65 && PlateHalfLength >= 160 && PlateHalfWidth >= 100
            && RampFootY >= PlateHalfWidth && RampTopY - RampFootY >= 2 * Depth
            && (Bounds.Min - (Center - Size * .5)).GetMin() >= 30
            && (Center + Size * .5 - Bounds.Max).GetMin() >= 30;
    }
};
