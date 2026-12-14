#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

namespace GirlSavior::PuzzleArt
{
    struct FMesh;

    // Gate centre at 150 cm. Each half carries its own relief on both sides.
    void BuildDoorFace(FMesh& Mesh, bool bPositiveYLeaf, uint32 Seed);
    void BuildDoorBrow(FMesh& Mesh, bool bPositiveYLeaf);
    void BuildRequestPlaque(FMesh& Mesh, uint32 Seed);
    void BuildVaseMark(FMesh& Mesh);
    bool InstallDoorGuide(UProceduralMeshComponent& Target, const TArray<FVector>& FloorPath, uint32 Seed);
    void BuildVase(FMesh& Mesh, bool bBroken, uint32 Seed);

    // Supply lid hinge space. All other free-standing props use the floor as their origin.
    void BuildChestClue(FMesh& Mesh, int32 ChoiceIndex, uint32 Seed);
    void BuildChestCluePlate(FMesh& Mesh, uint32 Seed);
    void BuildMimicFeet(FMesh& Mesh, uint32 Seed);

    // The mirror lies in XZ at zero yaw. The optical path crosses each centre at Z = 100 cm.
    void BuildMirror(FMesh& Mesh, uint32 Seed);
    void BuildLightSource(FMesh& Mesh, uint32 Seed);
    void BuildReceiver(FMesh& Mesh, bool bLit, uint32 Seed);
    // The light shader reads axial progress from UV0.X and the miss flag from vertex alpha.
    void BuildLightBeam(FMesh& Mesh, double LengthCm, bool bMiss);
}
