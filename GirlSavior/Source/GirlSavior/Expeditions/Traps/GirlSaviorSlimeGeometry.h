#pragma once

#include "CoreMinimal.h"

struct FGirlSaviorSlimeGeometry
{
    TArray<FVector2D> Boundary;
    FBox2D Bounds{ForceInit};
    int32 Tier = 0;
    FVector2D ColumnCenter = FVector2D::ZeroVector;
    double ColumnHalfWidth = 0;
    FVector2D Start{-495, 0};
    FVector2D Middle{0, 0};
    FVector2D Finish{495, 0};
    FVector2D Chest{580, -145};

    static FGirlSaviorSlimeGeometry Make(int32 Tier);
    bool Contains(FVector2D Feet) const;
};

enum class ESlimeCrossing : uint8 { None, Start, Middle, Finish, Retry, WrongWay };

struct FGirlSaviorSlimeTrial
{
    int32 Stage = 0;
    ESlimeCrossing Advance(const FGirlSaviorSlimeGeometry& Patch, FVector2D From, FVector2D To);
};
