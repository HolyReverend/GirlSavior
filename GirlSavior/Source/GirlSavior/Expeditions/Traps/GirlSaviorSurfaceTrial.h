#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorSurfaceMarkers
{
    FVector2D Start{-495, 0};
    FVector2D Middle{0, 0};
    FVector2D Finish{495, 0};
};

enum class ESurfaceCrossing : uint8 { None, Start, Middle, Finish, Retry, WrongWay };

struct FGirlSaviorSurfaceTrial
{
    int32 Stage = 0;
    ESurfaceCrossing Advance(const FGirlSaviorSurfaceMarkers& Patch, FVector2D From, FVector2D To);
};
