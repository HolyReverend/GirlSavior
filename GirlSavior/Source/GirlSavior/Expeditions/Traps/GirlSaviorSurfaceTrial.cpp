#include "Expeditions/Traps/GirlSaviorSurfaceTrial.h"

ESurfaceCrossing FGirlSaviorSurfaceTrial::Advance(const FGirlSaviorSurfaceMarkers& Patch, FVector2D From, FVector2D To)
{
    if (Stage >= 3) { return ESurfaceCrossing::None; }
    const bool bForward = To.X > From.X;
    const auto Crosses = [&](double X)
    {
        if (bForward ? (From.X >= X || To.X < X) : (From.X < X || To.X >= X)) { return false; }
        return FMath::Abs(FMath::Lerp(From.Y, To.Y, (X - From.X) / (To.X - From.X))) <= 65;
    };
    if (bForward && Stage == 2 && Crosses(Patch.Finish.X))
    {
        Stage = 3;
        return ESurfaceCrossing::Finish;
    }
    if (FMath::Abs(To.Y) > 98 || To.X < Patch.Start.X - 46 || To.X > Patch.Finish.X + 46)
    {
        if (!Stage) { return ESurfaceCrossing::None; }
        Stage = 0;
        return ESurfaceCrossing::Retry;
    }
    if (!bForward)
    {
        if (Stage && To.X < (Stage == 2 ? Patch.Middle.X : Patch.Start.X))
        {
            Stage = 0;
            return ESurfaceCrossing::Retry;
        }
        return Crosses(Patch.Finish.X) || Crosses(Patch.Middle.X) ? ESurfaceCrossing::WrongWay : ESurfaceCrossing::None;
    }
    if (Crosses(Patch.Start.X))
    {
        Stage = 1;
        return ESurfaceCrossing::Start;
    }
    if (Crosses(Patch.Middle.X))
    {
        if (Stage != 1) { return ESurfaceCrossing::WrongWay; }
        Stage = 2;
        return ESurfaceCrossing::Middle;
    }
    if (Crosses(Patch.Finish.X)) { return ESurfaceCrossing::WrongWay; }
    return ESurfaceCrossing::None;
}
