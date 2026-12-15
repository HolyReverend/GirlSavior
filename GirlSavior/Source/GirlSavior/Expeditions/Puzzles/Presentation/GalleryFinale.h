#pragma once

#include "Expeditions/Puzzles/MagicShootingGallery.h"

class UProceduralMeshComponent;

namespace GirlSavior::Gallery
{
struct FGalleryFinale
{
    bool Install(AActor& Owner, int32 Tier, uint32 Seed);
    void Apply(const FView& View);

private:
    bool bPrimed = false;
    TWeakObjectPtr<UProceduralMeshComponent> Sparks;
    TWeakObjectPtr<UProceduralMeshComponent> Smoke;
};
}
