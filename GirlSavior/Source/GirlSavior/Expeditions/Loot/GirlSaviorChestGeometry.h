#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Loot/GirlSaviorChestStyle.h"

namespace GirlSavior::Chest
{
    struct FMesh
    {
        TArray<FVector> Positions;
        TArray<int32> Indices;
        TArray<FVector> Normals;
        TArray<FVector2D> UVs;
        TArray<FVector2D> LidCoords;
        TArray<FLinearColor> Colors;
    };

    // Body uses floor centre, lid uses its rear hinge at (-32.5, 0, 42) cm. X faces the clasp.
    bool TryBuildChest(EGirlSaviorChestStyle Style, uint32 Seed, FMesh& Body, FMesh& Lid);
}
