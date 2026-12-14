#include "Expeditions/Puzzles/Presentation/MusicalPuzzleArt.h"

namespace GirlSavior::PuzzleArt
{
namespace
{
void AddOrganBank(FMesh& Mesh, double CenterX, double WidthCm, int32 PipeCount, FRandomStream& Wear)
{
    Mesh.Box({CenterX, -12, 6}, {WidthCm, 110, 12}, DarkStone, 3);
    Mesh.Box({CenterX, -12, 22}, {WidthCm - 6, 104, 22}, Stone, 3);
    Mesh.Box({CenterX, -12, 34}, {WidthCm, 110, 8}, Stone, 2);
    Mesh.Box({CenterX, -4, 39}, {WidthCm - 6, 68, 3}, Iron, 0.6);
    Mesh.Box({CenterX, 40, 24}, {WidthCm - 16, 3, 5}, Iron, 0.8);
    Mesh.Box({CenterX, 42, 24}, {WidthCm - 20, 2, 2}, Brass, 0.5);

    const double Pitch = (WidthCm - 12) / PipeCount;
    const double Radius = Pitch * 0.38;
    const int32 Middle = PipeCount / 2;
    for (int32 Index = 0; Index < PipeCount; ++Index)
    {
        const double X = CenterX + (Index - Middle) * Pitch;
        const double Height = 40 + (Middle - FMath::Abs(Index - Middle)) * 14;
        const double CollarHeight = Wear.FRandRange(3.0f, 5.0f);
        Mesh.Cylinder({X, -51, 38 + Height * 0.5}, Radius, Height, 8, Brass);
        Mesh.Cylinder({X, -51, 38 + Height - CollarHeight * 0.5 + 0.5}, Radius + 1, CollarHeight, 8, Brass);
        Mesh.Cylinder({X, -51, 38 + Height}, Radius * 0.78, 2, 8, Iron);
        Mesh.Box({X, -51 + Radius, 53}, {Radius, 2, 12}, Iron, 0.8);
    }
}
}

FMesh BuildMusicalPlateBase(uint32 Seed)
{
    FMesh Mesh;
    Mesh.Cylinder({0, 0, 1}, 82, 4, 32, DarkStone);
    Mesh.Cylinder({0, 0, 4}, 77, 3, 32, Iron);
    FRandomStream Wear(static_cast<int32>(Seed));
    const double TabWidth = Wear.FRandRange(10.0f, 17.0f);
    for (int32 Side = 0; Side < 4; ++Side)
    {
        const FRotator Rotation(0, Side * 90.0, 0);
        Mesh.Box(Rotation.RotateVector({76, 0, 4}), {8, TabWidth, 4}, Stone, 1, Rotation);
    }
    return Mesh;
}

FMesh BuildMusicalPlateFace(uint32 Seed, bool bStudded)
{
    FMesh Mesh;
    FRandomStream Wear(static_cast<int32>(Seed));
    // Clip the square inside the existing circular foot test. A chipped bevel never reaches the inlay.
    const FVector2D Corners[] = {{71, -40}, {71, 40}, {40, 71}, {-40, 71},
        {-71, 40}, {-71, -40}, {-40, -71}, {40, -71}};
    struct FProfilePoint
    {
        FVector2D Position;
        double ChipDepthCm;
    };
    TArray<FProfilePoint, TInlineAllocator<20>> Outline;
    for (int32 Edge = 0; Edge < UE_ARRAY_COUNT(Corners); ++Edge)
    {
        const FVector2D Start = Corners[Edge];
        const FVector2D Delta = Corners[(Edge + 1) % UE_ARRAY_COUNT(Corners)] - Start;
        Outline.Add({Start, 0});
        if (Edge % 2 == 0)
        {
            const double Along = Wear.FRandRange(0.20f, 0.80f);
            Outline.Add({Start + Delta * (Along - 0.07), 0});
            Outline.Add({Start + Delta * Along, Wear.FRandRange(1.0f, 3.0f)});
            Outline.Add({Start + Delta * (Along + 0.07), 0});
        }
    }
    const auto RingPoint = [](const FProfilePoint& Point, double Inset, double Z)
    {
        return FVector(Point.Position * ((71 - Inset) / 71), Z);
    };
    for (int32 Index = 0; Index < Outline.Num(); ++Index)
    {
        const FProfilePoint& A = Outline[Index];
        const FProfilePoint& B = Outline[(Index + 1) % Outline.Num()];
        const auto Strip = [&Mesh](FVector Start, FVector End, FVector NextEnd, FVector NextStart, FLinearColor Surface)
        {
            Mesh.Triangle(Start, End, NextEnd, ((End - Start) ^ (NextEnd - Start)).GetSafeNormal(), Surface);
            Mesh.Triangle(Start, NextEnd, NextStart, ((NextEnd - Start) ^ (NextStart - Start)).GetSafeNormal(), Surface);
        };
        const FVector LowA = RingPoint(A, 0, -2);
        const FVector LowB = RingPoint(B, 0, -2);
        const FVector LipA = RingPoint(A, 3 + A.ChipDepthCm, 13);
        const FVector LipB = RingPoint(B, 3 + B.ChipDepthCm, 13);
        Mesh.Triangle({0, 0, -2}, LowB, LowA, -FVector::UpVector, Iron);
        Strip(LowA, LowB, RingPoint(B, 0, 10), RingPoint(A, 0, 10), Stone);
        Strip(RingPoint(A, 0, 10), RingPoint(B, 0, 10), LipB, LipA, Stone);
        Strip(LipA, LipB, RingPoint(B, 7, 13), RingPoint(A, 7, 13), Stone);
        Strip(RingPoint(A, 7, 13), RingPoint(B, 7, 13), RingPoint(B, 10, 13), RingPoint(A, 10, 13), Brass);
        Strip(RingPoint(A, 10, 13), RingPoint(B, 10, 13), RingPoint(B, 12, 12), RingPoint(A, 12, 12), Iron);
        Mesh.Triangle({0, 0, 12}, RingPoint(A, 12, 12), RingPoint(B, 12, 12), FVector::UpVector, DarkStone);
    }
    if (bStudded)
    {
        const double Radius = Wear.FRandRange(3.2f, 4.5f);
        for (double X : {-52.0, 52.0})
        {
            for (double Y : {-33.0, 33.0})
            {
                Mesh.Cylinder({X, Y, 12.5}, Radius, 2.5, 8, Brass);
            }
        }
    }
    return Mesh;
}

FMesh BuildMusicalResonator(uint32 Seed, int32 SlotCount, int32 FirstPhraseLength)
{
    FMesh Mesh;
    FRandomStream Wear(static_cast<int32>(Seed));
    if (SlotCount == 6 && FirstPhraseLength == 3)
    {
        const double BankOffset = (3 * MusicalSlotPitchCm + MusicalPhraseGapCm) * 0.5;
        for (double Side : {-1.0, 1.0})
        {
            AddOrganBank(Mesh, Side * BankOffset, 2 * MusicalSlotPitchCm + MusicalTileWidthCm + 14, 9, Wear);
        }
    }
    else if (SlotCount == 2 && (FirstPhraseLength == 2 || FirstPhraseLength == 0))
    {
        AddOrganBank(Mesh, 0, MusicalSlotPitchCm + MusicalTileWidthCm + 14, 7, Wear);
    }
    else
    {
        return Mesh;
    }

    Mesh.Box({0, 58, 10}, {71, 76, 20}, DarkStone, 4);
    Mesh.Box({0, 71, 24}, {68, 51, 20}, Stone, 5);
    Mesh.Box({0, 57, 34}, {48, 7, 5}, Stone, 2);
    Mesh.Box({0, 71, 34}, {7, 13, 6}, Stone, 2);
    for (double Side : {-1.0, 1.0})
    {
        Mesh.Box({Side * 31, 69, 29}, {9, 41, 12}, Brass, 3);
    }
    return Mesh;
}
}
