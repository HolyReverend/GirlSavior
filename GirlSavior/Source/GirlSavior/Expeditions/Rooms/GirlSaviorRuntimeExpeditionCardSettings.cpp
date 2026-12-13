#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionCardSettings.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"

bool FGirlSaviorTableCardSettings::IsValid() const
{
    using namespace GirlSavior::ExpeditionAssembly;
    for (const int32 Points : {IntroductionPoints, ElitePoints, MiniBossPoints, DefensePoints, RequiredEncounterPoints})
    {
        if (!FMath::IsWithinInclusive(Points, 0, 10000)) { return false; }
    }
    return FMath::IsWithinInclusive(MiniBossPercent, 0, 100)
        && !ExcludedSizes.ContainsByPredicate([this](int32 Size) { return Size < MinimumRooms || Size > MaximumRooms; })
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

int32 FGirlSaviorTableCardSettings::ResolveRoomCount(const FGirlSaviorExpeditionSizeSettings& Scale,
    EGirlSaviorExpeditionMode Mode, bool bResourceReplay, int32 HeroLevel, int32 MaximumLevel) const
{
    using namespace GirlSavior::ExpeditionAssembly;
    using EMode = EGirlSaviorExpeditionMode;
    if (!IsValid() || !Scale.IsValid()) { return 0; }

    // Replays use Gathering's length weight but keep the weapon location's linear topology.
    const bool bSplit = Mode == EMode::HeroineRescue || Mode == EMode::ResourceGathering;
    FGirlSaviorExpeditionRouteSizePolicy Size;
    Size.Scale = Scale;
    Size.bScalable = true;
    Size.CardRoomLimit = MaximumRooms;
    Size.CompatibleRoomCounts.Reserve(MaximumRooms - MinimumRooms + 1);
    for (int32 Count = MinimumRooms; Count <= MaximumRooms; ++Count)
    {
        const int32 Spurs = ResolveScalableExpeditionDeadEndCount(Count);
        const auto Depth = ResolveScalableExpeditionSpurRoomRange(Count);
        if (!ExcludedSizes.Contains(Count) && Count - Spurs * Depth.X - int32(bSplit) >= MinimumPath
            && (bSplit || Count - Spurs * Depth.Y <= MaximumPath))
        {
            Size.CompatibleRoomCounts.Add(Count);
        }
    }
    return ResolveRuntimeExpeditionRoomCount(Size, bResourceReplay ? EMode::ResourceGathering : Mode, 1, HeroLevel, MaximumLevel);
}
