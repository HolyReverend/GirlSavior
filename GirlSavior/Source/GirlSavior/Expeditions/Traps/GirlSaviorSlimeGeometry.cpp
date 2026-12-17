#include "Expeditions/Traps/GirlSaviorSlimeGeometry.h"

FGirlSaviorSlimeGeometry FGirlSaviorSlimeGeometry::Make(int32 Tier)
{
    FGirlSaviorSlimeGeometry Patch;
    if (Tier < 1 || Tier > 3) { return Patch; }
    Patch.Tier = Tier;
    if (Tier > 1)
    {
        Patch.ColumnHalfWidth = 95;
        Patch.ColumnCenter = Tier == 2 ? FVector2D(350,390) : FVector2D(550,580);
    }
    // Keep the trial cache off both possible checkpoint landings on the turn.
    if (Tier == 2) { Patch.Chest.Y = -355; }
    constexpr int32 Samples = 96;
    Patch.Boundary.Reserve(Samples);
    for (int32 Index = 0; Index < Samples; ++Index)
    {
        const double Angle = 2 * UE_DOUBLE_PI * Index / Samples;
        const double U = FMath::Cos(Angle);
        const double V = FMath::Sin(Angle);
        const double Ripple = 1.0 + .032 * FMath::Sin(11*Angle) + .022 * FMath::Sin(17*Angle + .7)
            + .014 * FMath::Cos(23*Angle);
        const double Tongue = U < 0 ? 53 * FMath::Exp(-FMath::Square((V + .21) / .105)) : 0.;
        const double Bend = Tier == 2 ? 110 * FMath::Square(V) : Tier == 3 ? 208 * V : 0.;
        const double Span = Tier == 1 ? 290 : Tier == 2 ? 315 : 460;
        constexpr double FootprintScale = 2.;
        const FVector2D Point = FVector2D((150 * U + Bend) * Ripple - Tongue, Span * V * Ripple) * FootprintScale;
        Patch.Boundary.Add(Point);
        Patch.Bounds += Point;
    }
    return Patch;
}

bool FGirlSaviorSlimeGeometry::Contains(FVector2D Feet) const
{
    if (Boundary.IsEmpty() || !Bounds.IsInsideOrOn(Feet)) { return false; }
    bool bInside = false;
    for (int32 I = 0, J = Boundary.Num() - 1; I < Boundary.Num(); J = I++)
    {
        const auto& A = Boundary[I];
        const auto& B = Boundary[J];
        if ((A.Y > Feet.Y) != (B.Y > Feet.Y)
            && Feet.X < A.X + (Feet.Y - A.Y) * (B.X - A.X) / (B.Y - A.Y))
        {
            bInside = !bInside;
        }
    }
    return bInside;
}
