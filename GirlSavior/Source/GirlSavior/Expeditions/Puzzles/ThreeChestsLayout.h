#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::ThreeChests
{
constexpr int32 Mimic = 0;
constexpr int32 Seal = 1;
constexpr int32 Junk = 2;
constexpr double Scale = 1.25;
constexpr double PlinthHeightCm = 20.;
inline const FVector ActionExtentCm(67, 62, 96);

struct FLayout
{
    FTransform Seats[3];
    FTransform Actions[3];
    FTransform Plate;
    FTransform Reward;

    FLayout(FVector Center, int32 LayoutSeed)
    {
        // Role order and this exact draw are part of existing expedition checkpoints.
        constexpr int32 Positions[6][3] = {{0,1,2}, {0,2,1}, {1,0,2}, {1,2,0}, {2,0,1}, {2,1,0}};
        const int32 Draw = FRandomStream(LayoutSeed ^ 0x1ADE3FC2).RandHelper(6);
        const auto InRoom = [Center](double Back, double Right)
        {
            return Center + FRotator(0,45,0).RotateVector({Back, Right, 0});
        };
        for (int32 Role = 0; Role < 3; ++Role)
        {
            const int32 Side = Positions[Draw][Role] - 1;
            const FRotator Facing(0,-135 + Side * 13,0);
            const FVector Seat = InRoom(Side ? 42 : 138, Side * 290);
            Seats[Role] = FTransform(Facing, Seat, FVector(Scale));
            Actions[Role] = FTransform(Facing, Seat + Facing.Vector() * 173. + FVector(0,0,90));
        }
        Plate = FTransform(FRotator(0,-135,0), InRoom(-156, -125), FVector(1.45));
        Reward = FTransform(FRotator(0,-135,0), InRoom(-435, 166));
    }

    FTransform Choice(int32 Role) const
    {
        FTransform Result = Seats[Role];
        Result.AddToTranslation(FVector::UpVector * (PlinthHeightCm * Scale));
        return Result;
    }
};
}
