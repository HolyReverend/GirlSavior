#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

struct FGirlSaviorSlimeGeometry;

namespace GirlSavior::SlimeArt
{
struct FLiquidSurface
{
    static constexpr int32 Rings=26;
    static constexpr int32 Sectors=96;
    static constexpr int32 RimStart=1+(Rings-1)*Sectors;
    static constexpr int32 BubbleCount=15;
    static constexpr int32 BubbleSides=16;
    static constexpr int32 BubbleBands=5;
    static constexpr int32 BubbleVertices=1+BubbleSides*(BubbleBands+2);

    struct FBubble
    {
        int32 Anchor=0;
        float Age=0;
        float Period=0;
        float Radius=0;
    };
    struct FWave
    {
        FVector2D Center=FVector2D::ZeroVector;
        float Age=1.f;
        float Strength=0;
    };
    struct FPressure
    {
        FVector2D Center=FVector2D::ZeroVector;
        FVector2D LastWave=FVector2D::ZeroVector;
        float Weight=0;
        bool bActive=false;
    };
    PuzzleArt::FMesh Body, Foam;
    TArray<FVector> Rest;
    TArray<FColor> SurfaceColors;
    TArray<FBubble> Bubbles;
    FWave Waves[18]{};
    FPressure Feet[5]{};
    int32 NextWave=0;
    float Time=0;
    float Accumulated=0;
    float Phase=0;

    void Build(const FGirlSaviorSlimeGeometry& G,int32 Seed);
    void Step(int32 Slot,FVector Foot,bool bWet);
    void Advance(float DeltaTime,TArray<FVector,TInlineAllocator<BubbleCount>>& Bursts);
    void Upload(UProceduralMeshComponent& Pool,UProceduralMeshComponent& Domes) const;

private:
    void ShapeBubbles();
    void ShapeSurface();
};
}
