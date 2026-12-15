#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;
class UMaterialInterface;

namespace GirlSavior::PuzzleArt
{
    // RGB is linear albedo. Alpha selects the finish in M_AbyssPuzzleSurface.
    inline const FLinearColor Stone(.26f, .22f, .19f, .05f);
    inline const FLinearColor DarkStone(.064f, .061f, .073f, .05f);
    inline const FLinearColor Clay(.48f, .205f, .096f, .22f);
    inline const FLinearColor Wood(.16f, .080f, .047f, .36f);
    inline const FLinearColor Brass(.48f, .27f, .104f, .60f);
    inline const FLinearColor Iron(.103f, .105f, .121f, .60f);
    inline const FLinearColor Glass(.27f, .46f, .51f, .80f);
    inline const FLinearColor Ivory(.78f, .69f, .46f, .98f);
    inline const FLinearColor GoldenLight(.96f, .63f, .27f, 1.f);

    struct FMesh
    {
        TArray<FVector> Positions, Normals;
        TArray<int32> Indices;
        TArray<FVector2D> UVs;
        TArray<FLinearColor> Colors;

        void Triangle(FVector A, FVector B, FVector C, FVector Outward, FLinearColor Surface);
        void Box(FVector Center, FVector Size, FLinearColor Surface, double BevelCm = 1.5,
            FRotator Rotation = FRotator::ZeroRotator);
        void Cylinder(FVector Center, double Radius, double Height, int32 Sides, FLinearColor Surface);
        void Bar(FVector Start, FVector End, double Width, double Height, FLinearColor Surface);
        bool IsValid() const;

    private:
        bool bInvalidFace = false;
    };

    uint32 CosmeticSeed(FName StableId, const FVector& AnchorCm, int32 PartIndex = 0, FGuid RunId = {});
    void Configure(UProceduralMeshComponent& Target);
    bool InstallSection(UProceduralMeshComponent& Target, const FMesh& Mesh, UMaterialInterface* Material, float PrimitiveData);
    bool Install(UProceduralMeshComponent& Target, const FMesh& Mesh, uint32 Seed);
    UMaterialInterface* MusicalCueMaterial();
    UMaterialInterface* MusicalSurfaceMaterial();
    bool InstallMusicalSurface(UProceduralMeshComponent& Target, const FMesh& Mesh, uint32 Seed);
    bool InstallMirrorShaft(UProceduralMeshComponent& Target, const FMesh& Mesh, bool bAlongY);
}
