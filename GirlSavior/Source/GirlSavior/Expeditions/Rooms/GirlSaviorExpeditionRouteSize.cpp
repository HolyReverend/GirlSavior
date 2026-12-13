#include "Expeditions/Rooms/GirlSaviorExpeditionRouteSize.h"

#include "Expeditions/GirlSaviorExpeditionDefinition.h"

bool FGirlSaviorExpeditionSizeSettings::IsValid() const
{
    return StartingRoomCount >= 1 && StartingRoomCount <= SharedRoomLimit
        && SharedRoomLimit <= GirlSavior::ExpeditionAssembly::MaximumRuntimeExpeditionRooms && LengthRatioPercent >= 100;
}

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
constexpr int32 LastTypeRank = 4;

int32 GetExpeditionLengthRank(EGirlSaviorExpeditionMode Mode)
{
    switch (Mode)
    {
    case EGirlSaviorExpeditionMode::HeroineRescue: return 0;
    case EGirlSaviorExpeditionMode::Hunt: return 1;
    case EGirlSaviorExpeditionMode::WeaponSearch: return 2;
    case EGirlSaviorExpeditionMode::Reconnaissance: return 3;
    case EGirlSaviorExpeditionMode::ResourceGathering: return 4;
    default: return INDEX_NONE;
    }
}

bool IsSupportedRoomCount(int32 RoomCount)
{
    return RoomCount >= 1 && RoomCount <= MaximumRuntimeExpeditionRooms;
}

int32 RoundWeightedRoomCount(int32 RoomCount, int64 WeightNumerator, int64 WeightDenominator)
{
    return static_cast<int32>((2 * RoomCount * WeightNumerator + WeightDenominator) / (2 * WeightDenominator));
}

int32 RoundProgressionRoomGrowth(int32 RoomGrowth, uint64 ElapsedLevels, uint64 LevelSpan)
{
    const uint64 ProgressSquared = ElapsedLevels * ElapsedLevels;
    const uint64 SpanSquared = LevelSpan * LevelSpan;
    const uint64 Denominator = 2 * static_cast<uint64>(RoomGrowth);
    int32 RoundedGrowth = 0;
    for (int32 Growth = 1; Growth <= RoomGrowth; ++Growth)
    {
        // A half-up boundary needs ceil(SpanSquared * (2 * Growth - 1) / Denominator).
        // Split the quotient and remainder so even a full int32 level span fits in uint64.
        const uint64 Numerator = 2 * static_cast<uint64>(Growth) - 1;
        const uint64 Threshold = (SpanSquared / Denominator) * Numerator
            + ((SpanSquared % Denominator) * Numerator + Denominator - 1) / Denominator;
        if (ProgressSquared < Threshold)
        {
            break;
        }
        RoundedGrowth = Growth;
    }
    return RoundedGrowth;
}
}

int32 ResolveRuntimeExpeditionRoomCount(const FGirlSaviorExpeditionRouteSizePolicy& Policy,
    EGirlSaviorExpeditionMode Mode, int32 FirstHeroLevel, int32 HeroLevel, int32 MaxHeroLevel)
{
    const int32 TypeRank = GetExpeditionLengthRank(Mode);
    if (TypeRank == INDEX_NONE || MaxHeroLevel < FirstHeroLevel || !IsSupportedRoomCount(Policy.Scale.SharedRoomLimit)
        || !IsSupportedRoomCount(Policy.CardRoomLimit) || Policy.CompatibleRoomCounts.IsEmpty()
        || Policy.CompatibleRoomCounts.Num() > MaximumRuntimeExpeditionRooms)
    {
        return 0;
    }

    uint64 CompatibleRoomMask = 0;
    for (const int32 RoomCount : Policy.CompatibleRoomCounts)
    {
        if (!IsSupportedRoomCount(RoomCount))
        {
            return 0;
        }
        const uint64 RoomBit = uint64{1} << RoomCount;
        if ((CompatibleRoomMask & RoomBit) != 0)
        {
            return 0;
        }
        CompatibleRoomMask |= RoomBit;
    }

    const int32 RoomLimit = FMath::Min(Policy.Scale.SharedRoomLimit, Policy.CardRoomLimit);
    if (!Policy.bScalable)
    {
        const int32 CompactRoomCount = Policy.CompatibleRoomCounts[0];
        return Policy.CompatibleRoomCounts.Num() == 1 && CompactRoomCount <= RoomLimit ? CompactRoomCount : 0;
    }

    if (!Policy.Scale.IsValid()) { return 0; }

    const int64 WeightDenominator = LastTypeRank * static_cast<int64>(Policy.Scale.LengthRatioPercent);
    const int64 WeightNumerator = WeightDenominator
        - TypeRank * (static_cast<int64>(Policy.Scale.LengthRatioPercent) - 100);
    const int32 DesiredMinimum = RoundWeightedRoomCount(Policy.Scale.StartingRoomCount, WeightNumerator, WeightDenominator);
    const int32 TypeLimit = RoundWeightedRoomCount(Policy.Scale.SharedRoomLimit, WeightNumerator, WeightDenominator);
    const int32 ScalableRoomLimit = FMath::Min(TypeLimit, Policy.CardRoomLimit);
    int32 MaximumRoomCount = 0;
    int32 MinimumRoomCount = 0;
    for (const int32 RoomCount : Policy.CompatibleRoomCounts)
    {
        if (RoomCount <= ScalableRoomLimit)
        {
            MaximumRoomCount = FMath::Max(MaximumRoomCount, RoomCount);
            if (RoomCount >= DesiredMinimum && (MinimumRoomCount == 0 || RoomCount < MinimumRoomCount))
            {
                MinimumRoomCount = RoomCount;
            }
        }
    }

    if (MinimumRoomCount == 0 || MinimumRoomCount == MaximumRoomCount || HeroLevel >= MaxHeroLevel
        || FirstHeroLevel == MaxHeroLevel)
    {
        return MaximumRoomCount;
    }

    const uint64 LevelSpan = static_cast<int64>(MaxHeroLevel) - FirstHeroLevel;
    const uint64 ElapsedLevels = static_cast<int64>(FMath::Max(HeroLevel, FirstHeroLevel)) - FirstHeroLevel;
    const int32 Target = MinimumRoomCount
        + RoundProgressionRoomGrowth(MaximumRoomCount - MinimumRoomCount, ElapsedLevels, LevelSpan);
    int32 SelectedRoomCount = MinimumRoomCount;
    for (const int32 RoomCount : Policy.CompatibleRoomCounts)
    {
        if (RoomCount <= Target && RoomCount < MaximumRoomCount)
        {
            SelectedRoomCount = FMath::Max(SelectedRoomCount, RoomCount);
        }
    }
    return SelectedRoomCount;
}

int32 ResolveScalableExpeditionDeadEndCount(int32 PhysicalRoomCount)
{
    return IsSupportedRoomCount(PhysicalRoomCount) ? FMath::Max(1, (PhysicalRoomCount - 1) / 10) : 0;
}

int32 ResolveScalableExpeditionCampfireCount(int32 PhysicalRoomCount)
{
    return PhysicalRoomCount > 0 ? FMath::Max(1, 1 + (PhysicalRoomCount - 22) / 15) : 0;
}

FIntPoint ResolveScalableExpeditionSpurRoomRange(int32 PhysicalRoomCount)
{
    switch (ResolveScalableExpeditionDeadEndCount(PhysicalRoomCount))
    {
    case 1: return FIntPoint(3, 3);
    case 2: return FIntPoint(3, 4);
    case 3: return FIntPoint(4, 5);
    case 4: return FIntPoint(4, 6);
    default: return FIntPoint::ZeroValue;
    }
}

bool TryAllocateScalableExpeditionSections(int32 PhysicalRoomCount, int32 SharedRoomCount,
    FIntPoint QuietLegRoomRange, int32 Seed, FGirlSaviorScalableExpeditionSections& OutSections)
{
    OutSections = {};
    const int32 SpurCount = ResolveScalableExpeditionDeadEndCount(PhysicalRoomCount);
    const FIntPoint DepthRange = ResolveScalableExpeditionSpurRoomRange(PhysicalRoomCount);
    if (SpurCount == 0 || SharedRoomCount < 3 || SharedRoomCount >= PhysicalRoomCount
        || QuietLegRoomRange.X < 0 || QuietLegRoomRange.Y < QuietLegRoomRange.X
        || QuietLegRoomRange.Y > PhysicalRoomCount || (PhysicalRoomCount >= 44 && QuietLegRoomRange.X == 0))
    {
        return false;
    }

    const bool bAsymmetric = PhysicalRoomCount >= 44;
    TArray<FGirlSaviorScalableExpeditionSections> FeasibleSections;
    for (int32 QuietRooms = QuietLegRoomRange.X; QuietRooms <= QuietLegRoomRange.Y; ++QuietRooms)
    {
        for (int32 RiskExtra = bAsymmetric ? 2 : 0; RiskExtra <= (bAsymmetric ? 4 : 0); ++RiskExtra)
        {
            const int32 RiskRooms = QuietRooms + RiskExtra;
            const int32 SpurBudget = PhysicalRoomCount - SharedRoomCount - QuietRooms - RiskRooms;
            if (SpurBudget < SpurCount * DepthRange.X || SpurBudget > SpurCount * DepthRange.Y)
            {
                continue;
            }
            auto& Sections = FeasibleSections.AddDefaulted_GetRef();
            Sections.QuietLegRoomCount = QuietRooms;
            Sections.RiskLegRoomCount = RiskRooms;
        }
    }
    if (FeasibleSections.IsEmpty())
    {
        return false;
    }

    FRandomStream Random(Seed);
    OutSections = MoveTemp(FeasibleSections[Random.RandHelper(FeasibleSections.Num())]);
    int32 Remaining = PhysicalRoomCount - SharedRoomCount - OutSections.QuietLegRoomCount - OutSections.RiskLegRoomCount;
    for (int32 After = SpurCount - 1; After >= 0; --After)
    {
        const int32 Minimum = FMath::Max(DepthRange.X, Remaining - After * DepthRange.Y);
        const int32 Maximum = FMath::Min(DepthRange.Y, Remaining - After * DepthRange.X);
        const int32 Depth = Random.RandRange(Minimum, Maximum);
        OutSections.SpurRoomCounts.Add(Depth);
        Remaining -= Depth;
    }
    return true;
}
}
