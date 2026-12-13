#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::AbyssWall
{
    enum class ESideKind : uint8 { Solid, Capped, Passage, Gate };
    enum class EMotif : uint8 { Plain, NestedArches, BentCourses, RisingBench, InvertedBay };

    struct FMesh
    {
        TArray<FVector> Positions;
        TArray<FVector> Normals;
        TArray<int32> Indices;
        TArray<FVector2D> UVs;
        TArray<FLinearColor> Colors;
    };

    // Origin at the finished floor on the outer edge. +Y faces inwards. The next side owns the +X corner.
    bool TryBuildSide(double HalfSpanCm, ESideKind Kind, EMotif Motif, uint32 Seed, FMesh& OutMesh);
}
