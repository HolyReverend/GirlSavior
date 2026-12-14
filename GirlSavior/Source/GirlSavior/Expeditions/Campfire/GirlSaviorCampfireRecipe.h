#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::PuzzleArt { struct FMesh; }

namespace GirlSavior::CampfireArt
{
    // One opaque section, centred on the floor beneath the bowl. Supply an empty mesh.
    void BuildHearth(PuzzleArt::FMesh& Out, uint32 Seed, bool bSpent);
}
