#pragma once

#include "Expeditions/Puzzles/MagicShootingGallery.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::Gallery
{
struct FGalleryCurtain
{
    bool Install(AActor& Owner, int32 Tier, uint32 Seed);
    void Apply(const FView& View);

private:
    struct FSurface
    {
        PuzzleArt::FMesh Mesh;
        TArray<FProcMeshTangent> Tangents;
    };
    void Drape(double Travel);
    TWeakObjectPtr<UProceduralMeshComponent> Component;
    FSurface Velvet;
    FSurface Braid;
    double LastTravel = -1.;
    double FoldPhase = 0.;
    int32 StageTier = 1;
};
}
