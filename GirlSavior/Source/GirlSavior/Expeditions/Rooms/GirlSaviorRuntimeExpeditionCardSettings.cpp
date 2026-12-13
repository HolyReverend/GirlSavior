#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionCardSettings.h"

bool FGirlSaviorTableCardSettings::IsValid() const
{
    using namespace GirlSavior::ExpeditionAssembly;
    for (const int32 Points : {IntroductionPoints, ElitePoints, MiniBossPoints, DefensePoints})
    {
        if (!FMath::IsWithinInclusive(Points, 0, 10000)) { return false; }
    }
    return !ExcludedSizes.ContainsByPredicate([this](int32 Size) { return Size < MinimumRooms || Size > MaximumRooms; })
        && MinimumRooms >= 1 && MinimumRooms <= MaximumRooms && MaximumRooms <= MaximumRuntimeExpeditionRooms
        && MinimumPath >= 1 && MinimumPath <= MaximumPath && MaximumPath <= MaximumRuntimeExpeditionRooms
        && FMath::IsWithinInclusive(ExtraLegPairs, 0, 4) && FMath::IsWithinInclusive(RiskSpurPercent, 0, 100)
        && FMath::IsWithinInclusive(SupplyLimit, 0, 2);
}

bool FGirlSaviorTableCardSettings::AllowsPaths(int32 Primary, int32 Alternate) const
{
    return FMath::IsWithinInclusive(Primary, MinimumPath, MaximumPath)
        && (!Alternate || FMath::IsWithinInclusive(Alternate, MinimumPath, MaximumPath));
}
