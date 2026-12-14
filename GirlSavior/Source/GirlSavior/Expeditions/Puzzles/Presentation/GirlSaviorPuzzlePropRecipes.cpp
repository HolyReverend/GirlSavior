#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::PuzzleArt
{
namespace PropDetail
{
    const FVector X = FVector::ForwardVector;
    const FVector Y = FVector::RightVector;
    const FVector Z = FVector::UpVector;

    FLinearColor Shade(FLinearColor Surface, float Value)
    {
        return {Surface.R * Value, Surface.G * Value, Surface.B * Value, Surface.A};
    }

    // U and V can stretch the profile into an ellipse. The axial coordinate stays in cm.
    struct FTurned
    {
        FMesh& Mesh;
        FVector Origin;
        FVector U;
        FVector V;
        FVector Axis;
        int32 Sides;
        double Start = 0;
        double Arc = UE_DOUBLE_TWO_PI;

        FVector Radial(int32 Index) const
        {
            const double Angle = Start + Arc * Index / Sides;
            return U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
        }

        // A shared cut index on adjacent courses takes a bite out of the rim without opening a seam.
        void Course(double R0, double H0, double R1, double H1, FLinearColor Surface,
            int32 Cut = INDEX_NONE, double CutRadius = 0, double Depth = 0) const
        {
            const auto Point = [&](int32 Index, double Radius, double Height)
            {
                const double Bite = Index == Cut && Radius == CutRadius ? Depth : 0;
                return Origin + Axis * Height + Radial(Index) * (Radius - Bite);
            };
            for (int32 I = 0; I < Sides; ++I)
            {
                const FVector A = Point(I, R0, H0);
                const FVector B = Point(I + 1, R0, H0);
                const FVector C = Point(I + 1, R1, H1);
                const FVector D = Point(I, R1, H1);
                const FVector Outward = (Radial(I) + Radial(I + 1)) * (H1 - H0) + Axis * (R0 - R1);
                if (R0 > 0) { Mesh.Triangle(A, B, D, Outward, Surface); }
                if (R1 > 0) { Mesh.Triangle(B, C, D, Outward, Surface); }
            }
        }

        void Boss(double Radius, double Height, FLinearColor Surface) const
        {
            Course(0, 0, Radius, 0, Surface);
            Course(Radius, 0, Radius * .9, Height * .72, Surface);
            Course(Radius * .9, Height * .72, 0, Height, Surface);
        }

        void Lip(double Radius, double Height, FLinearColor Surface, uint32 Seed) const
        {
            const int32 Cut = 1 + Seed % (Sides - 1);
            const double Depth = Radius * (.045 + .005 * (Seed % 6));
            Course(Radius * .92, 0, Radius, Height * .25, Surface, Cut, Radius, Depth);
            Course(Radius, Height * .25, Radius, Height * .8, Surface, Cut, Radius, Depth);
            Course(Radius, Height * .8, Radius * .9, Height, Shade(Surface, 1.18f), Cut, Radius, Depth);
        }
    };

    struct FSurfacePoint
    {
        FVector Position;
        FVector Normal;
        FVector2D UV;
    };

    // Adjacent bands share vertices. Only the UV seam duplicates a point, with the same normal.
    template <typename TSample>
    void AddSmoothRing(FMesh& Mesh, int32 Sides, bool bFirst, FLinearColor Surface, TSample Sample)
    {
        const int32 First = Mesh.Positions.Num();
        for (int32 I = 0; I <= Sides; ++I)
        {
            const double Progress = double(I) / Sides;
            const double Angle = I == Sides ? 0. : Progress * UE_DOUBLE_TWO_PI;
            const FSurfacePoint Point = Sample(Angle, Progress);
            Mesh.Positions.Add(Point.Position);
            Mesh.Normals.Add(Point.Normal);
            Mesh.UVs.Add(Point.UV);
            Mesh.Colors.Add(Surface);
        }
        if (bFirst) { return; }
        for (int32 I = 0; I < Sides; ++I)
        {
            const int32 A = First + I - Sides - 1;
            const int32 B = First + I;
            const FVector Normal = FVector::CrossProduct(Mesh.Positions[B] - Mesh.Positions[A],
                Mesh.Positions[A + 1] - Mesh.Positions[A]);
            if ((Normal | Mesh.Normals[A]) > 0)
            {
                Mesh.Indices.Append({A, A + 1, B, B, A + 1, B + 1});
            }
            else
            {
                Mesh.Indices.Append({A, B, A + 1, B, B + 1, A + 1});
            }
        }
    }

    void AddClayBody(FMesh& Mesh, int32 Sides, uint32 Seed)
    {
        struct FProfileKnot
        {
            double HeightCm;
            double RadiusCm;
            double Slope;
            int32 StepsToNext;
        };
        // The shared slope dr/dz rounds the shoulder into the narrow neck without a lighting seam.
        constexpr FProfileKnot Profile[] = {
            {8, 17, .78, 4}, {24, 29, .57, 5}, {41, 34, 0, 3}, {50, 33, -.28, 3},
            {60, 27, -1.05, 4}, {68, 13, -.84, 4}, {76, 12, .08, 0}};
        for (int32 I = 1; I < UE_ARRAY_COUNT(Profile); ++I)
        {
            const FProfileKnot& A = Profile[I - 1];
            const FProfileKnot& B = Profile[I];
            const double Rise = B.HeightCm - A.HeightCm;
            for (int32 Step = I == 1 ? 0 : 1; Step <= A.StepsToNext; ++Step)
            {
                const double T = double(Step) / A.StepsToNext;
                const double Height = A.HeightCm + Rise * T;
                const double Radius = FMath::CubicInterp(A.RadiusCm, A.Slope * Rise, B.RadiusCm, B.Slope * Rise, T);
                const double Slope = FMath::CubicInterpDerivative(A.RadiusCm, A.Slope * Rise, B.RadiusCm, B.Slope * Rise, T) / Rise;
                const int32 RingStart = Mesh.Colors.Num();
                AddSmoothRing(Mesh, Sides, Step == 0, Clay, [&](double Angle, double Progress)
                {
                    const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0);
                    return FSurfacePoint{Radial * Radius + Z * Height, (Radial - Z * Slope).GetSafeNormal(),
                        {Progress * UE_DOUBLE_TWO_PI * 30, Height}};
                });
                // Fired slip darkens around the foot. Wrap the mottling across the UV seam.
                for (int32 Side = 0; Side <= Sides; ++Side)
                {
                    const uint32 Patch = HashCombineFast(Seed, (Side % Sides) + Sides * I);
                    const float Patina = .76f + .24f * float(FMath::Min(Height / 30., 1.));
                    Mesh.Colors[RingStart + Side] = Shade(Clay, Patina * (.89f + .01f * (Patch % 21)));
                }
            }
        }
    }

    void AddClayHandle(FMesh& Mesh, FVector Across, FVector Facing)
    {
        // End the sweep inside the neck and belly so the attachment stays closed from either side.
        const FVector Start = Across * 10 + Z * 69;
        const FVector End = Across * 27 + Z * 54;
        const FVector StartTangent = Across * 60 + Z * 40;
        const FVector EndTangent = Across * -37 - Z * 20;
        constexpr int32 Steps = 16;
        for (int32 I = 0; I <= Steps; ++I)
        {
            const double T = double(I) / Steps;
            const FVector Centre = FMath::CubicInterp(Start, StartTangent, End, EndTangent, T);
            const FVector Tangent = FMath::CubicInterpDerivative(Start, StartTangent, End, EndTangent, T);
            const FVector InPlane = FVector::CrossProduct(Tangent, Facing).GetSafeNormal();
            AddSmoothRing(Mesh, 8, I == 0, Shade(Clay, .84f), [&](double Angle, double Progress)
            {
                const FVector Normal = Facing * FMath::Cos(Angle) + InPlane * FMath::Sin(Angle);
                return FSurfacePoint{Centre + Normal * 2.8, Normal, {Progress * UE_DOUBLE_TWO_PI * 2.8, T * 42}};
            });
        }
    }

    void AddTablet(FMesh& Mesh, uint32 Seed)
    {
        Mesh.Box({0, 0, 4}, {70, 56, 8}, Stone, 3);
        Mesh.Box({0, 0, 8}, {64, 51, 5}, Brass, 1.8);
        Mesh.Box({0, 0, 10.5}, {58, 46, 3}, DarkStone, 1);
        for (double Side : {-1., 1.})
        {
            const int32 Count = 2 + Seed % 3;
            for (int32 I = 0; I < Count; ++I)
            {
                const double Along = 32. * I / (Count - 1) - 16;
                Mesh.Box({Side * 26, Along, 12}, {4, 4, 2}, Brass, .45, FRotator(0, 45, 0));
            }
        }
    }

    void AddSeal(FMesh& Mesh, FVector Origin, FVector Across, FVector Up, FVector Normal, uint32 Seed)
    {
        FTurned Seal{Mesh, Origin, Across, Up, Normal, 16};
        const FLinearColor Wax(.55f, .075f, .034f, Clay.A);
        Seal.Lip(21, 4, Brass, Seed);
        Seal.Course(18.9, 4, 16, 5, Wax);
        Seal.Course(16, 5, 0, 5, Shade(Wax, .68f));
        const FVector Centre = Origin + Normal * 5.3;
        for (double Side : {-1., 1.})
        {
            for (double Tip : {-1., 1.})
            {
                Mesh.Bar(Centre + Across * (Side * 11), Centre + Up * (Tip * 11), 3.6, 3.6, Ivory);
            }
        }
    }
}

void BuildDoorFace(FMesh& Mesh, bool bPositiveYLeaf, uint32 Seed)
{
    using namespace PropDetail;
    const double Side = bPositiveYLeaf ? 1. : -1.;
    for (double Front : {-1., 1.})
    {
        const FVector Forward = X * Front;
        const FVector Across = Y * Side;
        const FVector Centre = Z * 20 + Forward * 9 + Across * .6;
        FTurned Mask{Mesh, Centre, Across, Z * .92, Forward, 14, -UE_DOUBLE_HALF_PI, UE_DOUBLE_PI};
        Mask.Course(0, 0, 80.96, 0, Iron);
        Mask.Lip(88, 18, Brass, Seed);
        Mask.Course(79.2, 18, 74, 16, Iron);
        Mask.Course(74, 16, 59, 23, Shade(Brass, .72f));
        Mask.Course(59, 23, 0, 27, Shade(Brass, .85f));
        const auto Point = [&](double Width, double Height, double Relief)
        {
            return Centre + Across * Width + Z * Height + Forward * Relief;
        };
        // Close the exposed centre seam as the two leaves separate.
        for (double End : {-1., 1.})
        {
            const FVector2D Edge[] = {{80.96, 0}, {88, 4.5}, {88, 14.4}, {79.2, 18}, {74, 16}, {59, 23}, {0, 27}};
            for (int32 I = 1; I < UE_ARRAY_COUNT(Edge); ++I)
            {
                Mesh.Triangle(Centre, Point(0, End * .92 * Edge[I - 1].X, Edge[I - 1].Y),
                    Point(0, End * .92 * Edge[I].X, Edge[I].Y), -Across, Brass);
            }
        }
        const bool bMovingBrow = Side == Front;
        FTurned{Mesh, Point(33, 6, 21), Across, Z * .51, Forward, 12}.Boss(22, 7, DarkStone);
        FTurned{Mesh, Point(33, 5, 26), Across, Z * .37, Forward, 12}.Boss(17, 4, Ivory);
        FTurned{Mesh, Point(bMovingBrow ? 38 : 28, 5, 29), Across, Z, Forward, 8}.Boss(5.5, 2, Iron);
        if (!bMovingBrow)
        {
            Mesh.Bar(Point(5, 14, 29), Point(32, 26, 26), 11, 10, Shade(Brass, .52f));
            Mesh.Bar(Point(32, 26, 26), Point(56, 21, 21), 10, 9, Shade(Brass, .52f));
        }
        Mesh.Bar(Point(7, 8, 29), Point(8, -9, 34), 8, 12, Brass);
        Mesh.Bar(Point(2, -24, 27), Point(16, -25, 27), 6, 6, DarkStone);
        Mesh.Bar(Point(16, -25, 27), Point(32, -37, 25), 6, 6, DarkStone);
        const int32 Studs = 2 + Seed % 3;
        for (int32 I = 0; I < Studs; ++I)
        {
            const double Angle = (I / double(Studs - 1) - .5) * 1.6;
            FTurned{Mesh, Point(82 * FMath::Cos(Angle), 75 * FMath::Sin(Angle), 14),
                Across, Z, Forward, 6}.Boss(3.2, 5, Ivory);
        }
    }
}

void BuildDoorBrow(FMesh& Mesh, bool bPositiveYLeaf)
{
    using namespace PropDetail;
    // Opposite faces present the same raised eyebrow when viewed from either room.
    const double Sign = bPositiveYLeaf ? 1. : -1.;
    const FVector Arch(35 * Sign, 32.6 * Sign, 49);
    Mesh.Bar({38 * Sign, 5.6 * Sign, 34}, Arch, 11, 10, Shade(Brass, .52f));
    Mesh.Bar(Arch, {30 * Sign, 56.6 * Sign, 41}, 10, 9, Shade(Brass, .52f));
}

void BuildRequestPlaque(FMesh& Mesh, uint32 Seed)
{
    using namespace PropDetail;
    AddTablet(Mesh, Seed);
    BuildVaseMark(Mesh);
}

void BuildVaseMark(FMesh& Mesh)
{
    using namespace PropDetail;
    // Flat amphora silhouette with the same single lightning-shaped fracture as the vessel.
    const FVector2D Outline[] = {{20, 10}, {16, 11}, {11, 6}, {6, 14}, {-2, 16}, {-10, 13}, {-18, 8}, {-20, 9}};
    for (int32 I = 1; I < UE_ARRAY_COUNT(Outline); ++I)
    {
        const auto A = Outline[I - 1];
        const auto B = Outline[I];
        Mesh.Triangle({A.X, -A.Y, 12.5}, {A.X, A.Y, 12.5}, {B.X, B.Y, 12.5}, Z, Ivory);
        Mesh.Triangle({A.X, -A.Y, 12.5}, {B.X, B.Y, 12.5}, {B.X, -B.Y, 12.5}, Z, Ivory);
    }
    const FVector Path[] = {{19, 3, 13}, {8, -4, 13}, {2, 3, 13}, {-6, -4, 13}, {-16, 2, 13}};
    for (int32 I = 1; I < UE_ARRAY_COUNT(Path); ++I)
    {
        Mesh.Bar(Path[I - 1], Path[I], 4, 1.5, Iron);
    }
}

bool InstallDoorGuide(UProceduralMeshComponent& Target, const TArray<FVector>& FloorPath, uint32 Seed)
{
    using namespace PropDetail;
    if (FloorPath.Num() < 2 || FloorPath.Num() > 12) { return false; }
    FMesh Mesh;
    const FLinearColor Inlay = Shade(GoldenLight, .45f);
    const auto Strip = [&](FVector Centre, FVector Along, FVector Across, FLinearColor Finish)
    {
        const FVector A = Centre - Along - Across, B = Centre - Along + Across;
        const FVector C = Centre + Along + Across, D = Centre + Along - Across;
        Mesh.Triangle(A, B, C, Z, Finish);
        Mesh.Triangle(A, C, D, Z, Finish);
    };
    for (int32 Index = 1; Index < FloorPath.Num(); ++Index)
    {
        const FVector Start = FloorPath[Index - 1], End = FloorPath[Index];
        const FVector Span = End - Start;
        const double Length = Span.Size2D();
        if (Span.ContainsNaN() || Length < 1. || Length > 5000.) { return false; }
        const FVector Along = Span / Length;
        const FVector Across = FVector::CrossProduct(Z, Along);
        const double Margin = FMath::Min(20., Length * .3);
        const double Run = Length - 2 * Margin;
        const int32 Count = FMath::Max(1, FMath::RoundToInt(Run / 47.));
        const double Spacing = Run / Count;
        for (int32 Dash = 0; Dash < Count; ++Dash)
        {
            const FVector Centre = Start + Along * (Margin + (Dash + .5) * Spacing);
            Strip(Centre + Z * 1.1, Along * (.39 * Spacing), Across * 5., Brass);
            Strip(Centre + Z * 1.5, Along * (.33 * Spacing), Across * 2.8, Inlay);
        }
        if (Index + 1 < FloorPath.Num())
        {
            const FRotator Turn(0, Along.Rotation().Yaw + 45., 0);
            Mesh.Box(End + Z * 1., {24, 24, 1.8}, Brass, .4, Turn);
            Mesh.Box(End + Z * 2., {16, 16, 1.2}, DarkStone, .25, Turn);
            Mesh.Box(End + Z * 2.7, {10, 10, 1.}, Inlay, .2, Turn);
        }
    }
    if (!Install(Target, Mesh, Seed)) { return false; }
    Target.SetCastShadow(false);
    return true;
}

void BuildVase(FMesh& Mesh, bool bBroken, uint32 Seed)
{
    using namespace PropDetail;
    if (bBroken)
    {
        const FTurned Neck{Mesh, {12, 0, 17}, Y, Z, X, 16};
        Neck.Course(15, -6, 11, 2, Clay);
        Neck.Course(11, 2, 13, 17, Clay);
        Neck.Course(13, 17, 15, 17, Brass);
        const FTurned Rim{Mesh, {29, 0, 17}, Y, Z, X, 16};
        Rim.Lip(17, 6, Clay, Seed);
        Rim.Course(15.3, 6, 10, 6, Brass);
        Rim.Course(10, 6, 9, -17, Shade(Clay, .35f));
        Rim.Course(9, -17, 13, -23, Shade(Clay, .35f));
        Rim.Course(13, -23, 15, -23, Clay);
        // Uneven shell fragments, with dark inner faces and thick pale fracture edges.
        FRandomStream Wear(static_cast<int32>(Seed));
        for (const FVector Centre : {FVector(-19, -17, 0), FVector(-19, 17, 0), FVector(14, -25, 0), FVector(19, 24, 0)})
        {
            const double Radius = Centre.X < 0 ? 16 : 9;
            const FTurned Shard{Mesh, Centre, X, Y, Z, 6, Wear.FRandRange(0.f, 2.f)};
            for (int32 I = 0; I < Shard.Sides; ++I)
            {
                const auto Edge = [&](int32 Corner)
                {
                    return Centre + Shard.Radial(Corner) * Radius + Z * (Corner % 2 ? Radius * .65 : 3);
                };
                const FVector A = Edge(I);
                const FVector B = Edge(I + 1);
                const FVector Thickness = Z * 2.5;
                const FVector Out = Shard.Radial(I) + Shard.Radial(I + 1);
                Mesh.Triangle(Centre, A, B, -Z, Clay);
                Mesh.Triangle(Centre + Thickness, A + Thickness, B + Thickness, Z, Shade(Clay, .52f));
                Mesh.Triangle(A, B, B + Thickness, Out, Clay);
                Mesh.Triangle(A, B + Thickness, A + Thickness, Out, Clay);
            }
        }
        return;
    }

    const FTurned Pot{Mesh, FVector::ZeroVector, X, Y, Z, 28};
    Pot.Course(0, 0, 18, 0, Clay);
    Pot.Course(18, 0, 20, 5, Clay);
    Pot.Course(20, 5, 17, 8, Brass);
    AddClayBody(Mesh, Pot.Sides, Seed);
    Pot.Course(12, 76, 16.56, 78, Brass);
    const FTurned Lip{Mesh, Z * 78, X, Y, Z, Pot.Sides};
    Lip.Lip(18, 7, Clay, Seed);
    Lip.Course(16.2, 7, 11, 7, Brass);
    Lip.Course(11, 7, 10, -8, Shade(Clay, .42f));
    Lip.Course(10, -8, 0, -9, Iron);
    const FRotator TowardsCamera(0, 45, 0);
    for (double Side : {-1., 1.})
    {
        AddClayHandle(Mesh, TowardsCamera.RotateVector(Y * Side), TowardsCamera.RotateVector(-X));
    }
    const int32 Count = 10 + (Seed % 3) * 2;
    for (int32 I = 0; I < Count; ++I)
    {
        const double Angle = (I + .5) * UE_DOUBLE_TWO_PI / Count;
        const FVector Radial = X * FMath::Cos(Angle) + Y * FMath::Sin(Angle);
        const FVector Across = FVector::CrossProduct(Z, Radial);
        Mesh.Triangle(Radial * 26 + Z * 19 - Across * 4, Radial * 26 + Z * 19 + Across * 4,
            Radial * 21.5 + Z * 13, Radial, Brass);
    }
    const FVector Crack[] = {{-13, 3, 71}, {-21, -4, 64.5}, {-27, 4, 60}, {-33, -5, 50},
        {-34, 5, 41}, {-31.5, -4, 32}, {-29, 2, 24}};
    for (int32 I = 1; I < UE_ARRAY_COUNT(Crack); ++I)
    {
        Mesh.Bar(TowardsCamera.RotateVector(Crack[I - 1]), TowardsCamera.RotateVector(Crack[I]), 5.5, 5.5, DarkStone);
    }
}

void BuildChestClue(FMesh& Mesh, int32 ChoiceIndex, uint32 Seed)
{
    using namespace PropDetail;
    if (ChoiceIndex < 0 || ChoiceIndex > 2) { return; }
    // A tilted lock bridges the supply lid's arch. Its top stays visible from the expedition camera.
    const FVector Origin(56, 0, 20);
    const FVector Normal = (Z + X).GetSafeNormal();
    const FVector Up = (Z - X).GetSafeNormal();
    const FRotator Tilt(-45, 0, 0);
    Mesh.Box(Origin - Normal * 5, {41, 52, 10}, Iron, 2, Tilt);
    Mesh.Box(Origin + Up * 17, {6, 53, 5}, Brass, 1, Tilt);
    for (double Side : {-1., 1.})
    {
        const double Offset = 9 + Seed % 6;
        FTurned{Mesh, Origin + Y * (Side * 23) + Up * Offset, Y, Up, Normal, 6}.Boss(2.4, 3.5, Brass);
    }
    if (ChoiceIndex == 1)
    {
        AddSeal(Mesh, Origin, Y, Up, Normal, Seed);
    }
    else if (ChoiceIndex == 0)
    {
        for (int32 I = -2; I <= 2; ++I)
        {
            const FVector Root = Origin + Y * (9 * I) + Up * 14;
            const FVector Tip = Root - Up * (I % 2 ? 19 : 26) + Normal * 3;
            const FVector Ridge = Root + Normal * 7;
            Mesh.Triangle(Root - Y * 4.4, Ridge, Tip, Normal - Y, Ivory);
            Mesh.Triangle(Root + Y * 4.4, Ridge, Tip, Normal + Y, Shade(Ivory, .78f));
            Mesh.Triangle(Root - Y * 4.4, Root + Y * 4.4, Ridge, Up, Ivory);
        }
    }
    else
    {
        for (double Side : {-1., 1.})
        {
            Mesh.Box(Origin + Y * (Side * 14), {18, 14, 6}, Brass, 1.4, Tilt);
            Mesh.Bar(Origin + Y * (Side * 9) + Up * 6, Origin + Y * (Side * 4), 5, 6, Brass);
            Mesh.Bar(Origin + Y * (Side * 4), Origin + Y * (Side * 9) - Up * 6, 5, 6, Brass);
        }
        Mesh.Box({69, -25, -5}, {15, 13, 18}, Wood, 3, FRotator(14, -12, 0));
        Mesh.Box({77, -25, -10}, {19, 16, 11}, Shade(Wood, .74f), 3);
        Mesh.Box({77, -25, -15}, {20, 17, 4}, Iron, 1);
    }
}

void BuildChestCluePlate(FMesh& Mesh, uint32 Seed)
{
    using namespace PropDetail;
    AddTablet(Mesh, Seed);
    AddSeal(Mesh, Z * 12, X, Y, Z, Seed);
}

void BuildMimicFeet(FMesh& Mesh, uint32 Seed)
{
    using namespace PropDetail;
    for (double Side : {-1., 1.})
    {
        const FVector Paw(34, 24 * Side, 0);
        FTurned{Mesh, Paw, X, Y * .8, Z, 10}.Boss(14, 13, Shade(Wood, .7f));
        for (int32 Toe = -1; Toe <= 1; ++Toe)
        {
            const FVector Claw = Paw + FVector(10, Toe * 6, 4);
            FTurned{Mesh, Claw, Y, Z, X, 6}.Course(3.2, 0, 0, 5 + (Seed + Toe) % 4, Ivory);
        }
        const FVector Eye(16, 17 * Side, 46);
        FTurned{Mesh, Eye - Z * 6, X, Y, Z, 10}.Boss(10, 15, DarkStone);
        FTurned{Mesh, Eye + X * 4, Y, Z, X, 10}.Boss(5, 4, Ivory);
        FTurned{Mesh, Eye + X * 7, Y, Z, X, 8}.Boss(2.5, 2, Iron);
    }
}

void BuildMirror(FMesh& Mesh, uint32 Seed)
{
    using namespace PropDetail;
    Mesh.Cylinder(Z * 5, 70, 10, 20, DarkStone);
    FTurned Foot{Mesh, Z * 7, X, Y, Z, 20};
    Foot.Lip(68, 9, Brass, Seed);
    Foot.Course(61.2, 9, 0, 9, Iron);
    Mesh.Cylinder(Z * 21, 28, 12, 12, Brass);
    Mesh.Cylinder(Z * 31, 17, 15, 12, Iron);
    // The pointer follows the plane of the glass, including when it is edge-on to the camera.
    for (double Side : {-1., 1.})
    {
        Mesh.Triangle({Side * 61, 0, 16.7}, {Side * 35, -11, 16.7}, {Side * 35, 11, 16.7}, Z, Ivory);
        Mesh.Bar({Side * 9, 0, 31}, {Side * 47, 0, 43}, 12, 11, Brass);
        Mesh.Bar({Side * 46, 0, 42}, {Side * 66, 0, 66}, 12, 11, Brass);
        Mesh.Bar({Side * 66, 0, 64}, {Side * 66, 0, 100}, 12, 11, Brass);
        FTurned{Mesh, {Side * 54, 0, 100}, Y, Z, X * Side, 10}.Boss(12, 23, Brass);
        FTurned{Mesh, {Side * 68, 0, 100}, Y, Z, X * Side, 8}.Boss(7, 11, Iron);

        const FTurned Frame{Mesh, Z * 100, X * .86, Z, Y * Side, 24};
        Frame.Lip(67, 10, Brass, Seed);
        Frame.Course(60.3, 10, 57, 7, Iron);
        Frame.Course(57, 7, 50, 8.5, Shade(Glass, 1.25f));
        Frame.Course(50, 8.5, 0, 10, Glass);
        const int32 Count = 2 + Seed % 3;
        for (int32 I = 0; I < Count; ++I)
        {
            const double T = (I / double(Count - 1) - .5) * 1.3;
            const FVector Pivot(54 * FMath::Sin(T), Side * 8, 100 + 63 * FMath::Cos(T));
            FTurned{Mesh, Pivot, X, Z, Y * Side, 6}.Boss(2.4, 4, Ivory);
        }
    }
}

namespace PropDetail
{
    void AddOpticalStand(FMesh& Mesh, uint32 Seed)
    {
        Mesh.Box({0, 0, 6}, {92, 92, 12}, Stone, 4);
        Mesh.Box({0, 0, 15}, {78, 78, 9}, DarkStone, 3);
        Mesh.Cylinder(Z * 33, 30, 30, 8, Stone);
        const FTurned Collar{Mesh, Z * 43, X, Y, Z, 12};
        Collar.Lip(36, 10, Brass, Seed);
        Collar.Course(32.4, 10, 0, 10, Iron);
        Mesh.Cylinder(Z * 61, 19, 20, 10, Brass);
        const int32 Count = 4 + 2 * (Seed % 3);
        for (int32 I = 0; I < Count; ++I)
        {
            const double Angle = (I + .5) * UE_DOUBLE_TWO_PI / Count;
            const FVector Radial = X * FMath::Cos(Angle) + Y * FMath::Sin(Angle);
            Mesh.Bar(Radial * 32 + Z * 17, Radial * 29 + Z * 45, 7, 7, Iron);
        }
    }
}

void BuildLightSource(FMesh& Mesh, uint32 Seed)
{
    using namespace PropDetail;
    AddOpticalStand(Mesh, Seed);
    const FTurned Bowl{Mesh, Z * 62, X, Y, Z, 12};
    Bowl.Course(16, 0, 36, 19, Brass);
    Bowl.Course(36, 19, 28, 21, Shade(Brass, 1.35f));
    Bowl.Course(28, 21, 0, 12, Iron);
    const FTurned Orb{Mesh, Z * 100, X, Y, Z, 10};
    Orb.Course(0, -27, 24, -15, Shade(GoldenLight, .72f));
    Orb.Course(24, -15, 29, 1, GoldenLight);
    Orb.Course(29, 1, 21, 19, GoldenLight);
    Orb.Course(21, 19, 0, 31, Shade(GoldenLight, .85f));
    for (int32 I = 0; I < 6; ++I)
    {
        const double Angle = I * UE_DOUBLE_PI / 3;
        const FVector Radial = X * FMath::Cos(Angle) + Y * FMath::Sin(Angle);
        Mesh.Bar(Radial * 31 + Z * 78, Radial * 38 + Z * 98, 6, 6, Brass);
        Mesh.Bar(Radial * 38 + Z * 98, Radial * 24 + Z * 119, 5, 5, Brass);
    }
}

void BuildReceiver(FMesh& Mesh, bool bLit, uint32 Seed)
{
    using namespace PropDetail;
    AddOpticalStand(Mesh, Seed);
    const FVector Centre = Z * 100;
    const FTurned Sun{Mesh, Centre, X, Z, -Y, 20};
    Sun.Course(0, -11, 33, -10, Iron);
    Sun.Course(33, -10, 36.8, 0, Brass);
    Sun.Lip(40, 10, Brass, Seed);
    Sun.Course(36, 10, 28, 10, Shade(Brass, 1.3f));
    Sun.Course(28, 10, 25, 0, Iron);
    Sun.Course(25, 0, 0, 0, DarkStone);
    for (int32 I = 0; I < 10; ++I)
    {
        const FVector Radial = Sun.Radial(I * 2);
        const FVector Across = FVector::CrossProduct(Radial, Y);
        const FVector A = Centre + Radial * 32 - Across * 8;
        const FVector B = Centre + Radial * 32 + Across * 8;
        const FVector Tip = Centre + Radial * 47;
        const FVector Peak = Centre + Radial * 36 - Y * 7;
        Mesh.Triangle(A, B, Tip, Y, Brass);
        Mesh.Triangle(A, Peak, Tip, -Y, Brass);
        Mesh.Triangle(B, Peak, Tip, -Y, Shade(Brass, .64f));
        Mesh.Triangle(A, Peak, B, -Radial, Brass);
    }
    if (bLit)
    {
        Sun.Course(25, 0, 25, 11, Shade(GoldenLight, .72f));
        Sun.Course(25, 11, 16, 19, GoldenLight);
        Sun.Course(16, 19, 0, 22, GoldenLight);
    }
}

void BuildLightBeam(FMesh& Mesh, double LengthCm, bool bMiss)
{
    using namespace PropDetail;
    if (!FMath::IsFinite(LengthCm) || LengthCm < 1.) { return; }
    FLinearColor Light = GoldenLight;
    Light.A = bMiss ? 1.f : 0.f;
    // Radial normals keep the camera falloff symmetric even on the wider miss. Caps would add bright discs.
    for (double Progress : {0., 1.})
    {
        const double Radius = Progress == 0. ? 5. : (bMiss ? 38. : 22.);
        const FVector Centre = X * ((Progress - .5) * LengthCm);
        AddSmoothRing(Mesh, 16, Progress == 0., Light, [&](double Angle, double Around)
        {
            const FVector Normal(0, FMath::Cos(Angle), FMath::Sin(Angle));
            return FSurfacePoint{Centre + Normal * Radius, Normal, {Progress, Around}};
        });
    }
}
}
