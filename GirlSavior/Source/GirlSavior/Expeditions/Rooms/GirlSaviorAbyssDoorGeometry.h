#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::AbyssDoor
{
    enum class EMotif : uint8 { Diamonds, NestedArches, BentCourses, InvertedRelief };

    struct FMesh
    {
        TArray<FVector> Positions;
        TArray<FVector> Normals;
        TArray<int32> Indices;
        TArray<FVector2D> UVs;
        TArray<FVector2D> Motion;
        TArray<FLinearColor> Colors;
        EMotif Motif = EMotif::Diamonds;
    };

    // Threshold centre at floor level. X faces the rooms, Y follows the split, Z is height in cm.
    bool TryBuildGate(uint32 Seed, FMesh& OutMesh);
}
