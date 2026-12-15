#pragma once

#include "Expeditions/Puzzles/MagicShootingGallery.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

namespace GirlSavior::Gallery
{
enum class EPart : uint8
{
    Stonework, Arches, Dais, Canopy, Valance, Clock, Marking, Track, Foot, Disc, Check, Miss,
    Shutter, Warning, Jester, Crest, Path, Tieback
};

struct FPiece
{
    EPart Part;
    int32 Index;
    PuzzleArt::FMesh Mesh;
};

struct FPose
{
    FVector Location = FVector::ZeroVector;
    FRotator Rotation = FRotator::ZeroRotator;
    FVector Scale = FVector::OneVector;
    bool bVisible = true;
};

TArray<FPiece> BuildGallery(int32 Tier, uint32 Seed);
FPose Pose(EPart Part, int32 Index, const FView& View);

struct FArt
{
    bool Install(AActor& Owner, int32 Tier, uint32 Seed);
    void Apply(const FView& View);

private:
    struct FBinding
    {
        EPart Part;
        int32 Index;
        TWeakObjectPtr<UProceduralMeshComponent> Component;
    };
    TArray<FBinding> Pieces;
};
}
