#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::PuzzleArt
{
    struct FMesh;

    // Floor-centred in cm. The case stands on the upper surface at Z = 20.
    void BuildChestPlinth(FMesh& Mesh, uint32 Seed);
    // Relative to the case, independent of the hinge and the planted feet.
    void BuildMimicEyes(FMesh& Mesh, uint32 Seed);
    // Pivot at sole centre. Toe and niche opening both face +X.
    void BuildJunkBoot(FMesh& Mesh, uint32 Seed);
    void BuildRewardNiche(FMesh& Mesh, uint32 Seed);
    // Scale along local X for a moving strip of light from 0 to 100 cm.
    void BuildChestPulse(FMesh& Mesh);
}
