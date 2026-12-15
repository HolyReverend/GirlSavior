#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

#include "Engine/CollisionProfile.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/Crc.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::PuzzleArt
{
void FMesh::Triangle(FVector A, FVector B, FVector C, FVector Outward, FLinearColor Surface)
{
    FVector Normal = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
    if (Normal.IsNearlyZero() || Outward.IsNearlyZero() || Normal.ContainsNaN())
    {
        bInvalidFace = true;
        return;
    }
    if ((Normal | Outward) < 0)
    {
        Swap(B, C);
        Normal *= -1.;
    }
    const FVector Weights = Normal.GetAbs();
    const bool bTop = Weights.Z >= FMath::Max(Weights.X, Weights.Y);
    const bool bXFace = Weights.X > Weights.Y;
    for (const FVector& Point : {A, B, C})
    {
        Indices.Add(Positions.Add(Point));
        Normals.Add(Normal);
        UVs.Add(bTop ? FVector2D(Point.X, Point.Y) : FVector2D(bXFace ? Point.Y : Point.X, Point.Z));
        Colors.Add(Surface);
    }
}

void FMesh::Box(FVector Center, FVector Size, FLinearColor Surface, double BevelCm, FRotator Rotation)
{
    const FVector Half = Size * .5;
    if (Half.GetMin() <= 0.) { bInvalidFace = true; return; }
    const double Cut = FMath::Clamp(BevelCm, 0., Half.GetMin() * .45);
    const FQuat Orientation = Rotation.Quaternion();
    const auto Point = [&](FVector Local) { return Center + Orientation.RotateVector(Local); };
    const auto Quad = [&](FVector A, FVector B, FVector C, FVector D, FVector Direction)
    {
        Triangle(Point(A), Point(B), Point(C), Orientation.RotateVector(Direction), Surface);
        Triangle(Point(A), Point(C), Point(D), Orientation.RotateVector(Direction), Surface);
    };
    const FVector2D Corners[] = {{-1,-1},{1,-1},{1,1},{-1,1}};
    for (int32 I = 0; I < 4; ++I)
    {
        const FVector2D A = Corners[I], B = Corners[(I + 1) % 4];
        const auto Corner = [&](FVector2D XY, double Inset, double Z)
        {
            return FVector(XY.X * (Half.X - Inset), XY.Y * (Half.Y - Inset), Z);
        };
        const FVector Side(A.X + B.X, A.Y + B.Y, 0);
        Quad(Corner(A,0,-Half.Z+Cut), Corner(B,0,-Half.Z+Cut),
            Corner(B,0,Half.Z-Cut), Corner(A,0,Half.Z-Cut), Side);
        for (const double Sign : {-1., 1.})
        {
            const FVector Up(0,0,Sign);
            const FVector CapA = Corner(A,Cut,Sign*Half.Z), CapB = Corner(B,Cut,Sign*Half.Z);
            Triangle(Point({0,0,Sign*Half.Z}), Point(CapA), Point(CapB), Orientation.RotateVector(Up), Surface);
            if (Cut > 0.)
            {
                Quad(Corner(A,0,Sign*(Half.Z-Cut)), Corner(B,0,Sign*(Half.Z-Cut)),
                    CapB, CapA, Side + Up);
            }
        }
    }
}

void FMesh::Cylinder(FVector Center, double Radius, double Height, int32 Sides, FLinearColor Surface)
{
    if (Radius <= 0. || Height <= 0. || Sides < 3 || Sides > 128) { bInvalidFace = true; return; }
    const FVector Rise(0,0,Height);
    const FVector Base = Center - Rise * .5;
    const auto Rim = [Radius, Sides](int32 Index)
    {
        const double Angle = (Index % Sides) * UE_TWO_PI / Sides;
        return FVector(Radius*FMath::Cos(Angle), Radius*FMath::Sin(Angle), 0);
    };
    for (int32 I = 0; I < Sides; ++I)
    {
        const FVector A = Rim(I), B = Rim(I + 1);
        Triangle(Base, Base+A, Base+B, -Rise, Surface);
        Triangle(Base+Rise, Base+A+Rise, Base+B+Rise, Rise, Surface);
        Triangle(Base+A, Base+B, Base+B+Rise, A+B, Surface);
        Triangle(Base+A, Base+B+Rise, Base+A+Rise, A+B, Surface);
    }
}

void FMesh::Bar(FVector Start, FVector End, double Width, double Height, FLinearColor Surface)
{
    const FVector Span = End - Start;
    Box((Start + End) * .5, FVector(Span.Size(), Width, Height), Surface,
        FMath::Min(Width, Height) * .19, Span.Rotation());
}

bool FMesh::IsValid() const
{
    const int32 Count = Positions.Num();
    if (bInvalidFace || Count == 0 || Normals.Num() != Count || UVs.Num() != Count || Colors.Num() != Count
        || Indices.IsEmpty() || Indices.Num() % 3 || Indices.Num() > 15000)
    {
        return false;
    }
    for (int32 Index : Indices)
    {
        if (!Positions.IsValidIndex(Index)) { return false; }
    }
    for (int32 I = 0; I < Count; ++I)
    {
        if (Positions[I].ContainsNaN() || !Normals[I].IsNormalized() || UVs[I].ContainsNaN()
            || !FMath::IsFinite(Colors[I].R + Colors[I].G + Colors[I].B + Colors[I].A)) { return false; }
    }
    return true;
}

uint32 CosmeticSeed(FName StableId, const FVector& AnchorCm, int32 PartIndex, FGuid RunId)
{
    uint32 Seed = FCrc::StrCrc32(*StableId.ToString(), 0x475001u);
    if (RunId.IsValid()) { Seed = HashCombineFast(Seed, GetTypeHash(RunId)); }
    for (int32 Coordinate : {FMath::RoundToInt32(AnchorCm.X), FMath::RoundToInt32(AnchorCm.Y),
        FMath::RoundToInt32(AnchorCm.Z), PartIndex})
    {
        Seed = HashCombineFast(Seed, static_cast<uint32>(Coordinate));
    }
    return Seed;
}

void Configure(UProceduralMeshComponent& Target)
{
    Target.SetMobility(EComponentMobility::Movable);
    Target.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Target.SetGenerateOverlapEvents(false);
    Target.SetCanEverAffectNavigation(false);
    Target.SetComponentTickEnabled(false);
}

bool InstallSection(UProceduralMeshComponent& Target, const FMesh& Mesh,
    UMaterialInterface* Material, float PrimitiveData)
{
    if (!Mesh.IsValid() || !IsValid(Material)) { return false; }
    TArray<FProcMeshTangent> Tangents;
    Tangents.Reserve(Mesh.Normals.Num());
    for (const FVector& Normal : Mesh.Normals)
    {
        const FVector Axis = FMath::Abs(Normal.Z) > .85 ? FVector::RightVector : FVector::UpVector;
        Tangents.Emplace(FVector::CrossProduct(Axis, Normal).GetSafeNormal(), false);
    }
    Target.SetMaterial(0, Material);
    Target.SetCustomPrimitiveDataFloat(0, PrimitiveData);
    Target.CreateMeshSection_LinearColor(0, Mesh.Positions, Mesh.Indices, Mesh.Normals, Mesh.UVs, Mesh.Colors,
        Tangents, false, false);
    return true;
}

bool Install(UProceduralMeshComponent& Target, const FMesh& Mesh, uint32 Seed)
{
    auto* Material = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/M_AbyssPuzzleSurface.M_AbyssPuzzleSurface"));
    return InstallSection(Target, Mesh, Material, static_cast<float>(Seed % 65521u));
}

UMaterialInterface* MusicalCueMaterial()
{
    static TWeakObjectPtr<UMaterialInstanceConstant> Cue;
    if (!Cue.IsValid())
    {
        Cue = LoadObject<UMaterialInstanceConstant>(nullptr,
            TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_MusicalPlatesCue.MI_MusicalPlatesCue"));
    }
    return Cue.Get();
}

UMaterialInterface* MusicalSurfaceMaterial()
{
    static TWeakObjectPtr<UMaterialInstanceConstant> Surface;
    if (!Surface.IsValid())
    {
        Surface = LoadObject<UMaterialInstanceConstant>(nullptr,
            TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_MusicalPlatesSurface.MI_MusicalPlatesSurface"));
    }
    return Surface.Get();
}

bool InstallMusicalSurface(UProceduralMeshComponent& Target, const FMesh& Mesh, uint32 Seed)
{
    UMaterialInterface* Finish = MusicalSurfaceMaterial();
    return IsValid(Finish) && InstallSection(Target, Mesh, Finish, static_cast<float>(Seed % 65521u))
        && Target.GetMaterial(0) == Finish;
}

bool InstallMirrorShaft(UProceduralMeshComponent& Target, const FMesh& Mesh, bool bAlongY)
{
    auto* Material = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/M_AbyssMirrorShaft.M_AbyssMirrorShaft"));
    Target.SetCastShadow(false);
    return InstallSection(Target, Mesh, Material, bAlongY ? 1.f : 0.f);
}
}
