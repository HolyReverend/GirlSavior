#pragma once

#include "CoreMinimal.h"

#include "Expeditions/Traps/GirlSaviorSurfaceTrial.h"

struct FGirlSaviorSlimeGeometry : FGirlSaviorSurfaceMarkers
{
    TArray<FVector2D> Boundary;
    FBox2D Bounds{ForceInit};
    int32 Tier = 0;
    FVector2D ColumnCenter = FVector2D::ZeroVector;
    double ColumnHalfWidth = 0;
    FVector2D Chest{580, -145};

    static FGirlSaviorSlimeGeometry Make(int32 Tier);
    bool Contains(FVector2D Feet) const;
};
