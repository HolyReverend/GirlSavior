#pragma once

#include "CoreMinimal.h"

namespace GirlSavior::Passage
{
// Distances use the authored straight path's X axis, with the Camp threshold at 1100 cm.
// Solve in the local axes of the selected doorway. The mission grid stays world aligned.
struct FPath
{
    static constexpr double MidpointX = 3500.;
    static constexpr double RearX = 5900.;
    static constexpr double LaneY = 245.;
    int32 Turn = 0;
    FTransform Camp = FTransform::Identity;
    FTransform Gateway = FTransform::Identity;

    static FPath AtGateway(const FTransform& Frame, bool bFacesY = false)
    {
        if (bFacesY)
        {
            const FTransform Basis(FRotator(0.,90.,0.));
            FPath Path = AtGateway(Frame * Basis.Inverse());
            Path.Camp = Path.Camp * Basis;
            Path.Gateway = Frame;
            return Path;
        }
        FPath Result;
        Result.Gateway = Frame;
        Result.Turn = FMath::RoundToInt(Frame.Rotator().Yaw / 90.);
        if (Result.Turn == -2) Result.Turn = 2;
        const FVector Rear = Frame.TransformPosition({RearX, LaneY, 0.});
        const FVector End = Result.Turn == 2 ? FVector(-400,1200,0) :
            Result.Turn == 0 ? FVector(2400,0,0) : FVector(400,2000 * Result.Turn,0);
        Result.Camp = FTransform(Rear - End - FVector(MidpointX, LaneY, 0.));
        return Result;
    }

    FVector FloorAt(double X) const
    {
        if (!Turn || X <= MidpointX + 400.) return Camp.TransformPosition({X, LaneY, 0.});
        if (Turn == 2 && X < MidpointX + 1600.)
            return Camp.TransformPosition({MidpointX + 400., LaneY + X - MidpointX - 400., 0.});
        return Gateway.TransformPosition({X, LaneY, 0.});
    }

    // Inside the square turn, interpolate between the incoming and outgoing centrelines.
    // The full entrance edge measures zero and the full exit edge measures 800.
    static double Corner(double Along, double Across)
    {
        const double X = FMath::Clamp(Along, 0., 400.);
        const double Y = FMath::Clamp(Across, 0., 400.);
        if (Y <= 0.) return X;
        if (X >= 400.) return 400. + Y;
        if (Y >= 400.) return 800.;
        if (X <= 0.) return 0.;
        const double Blend = X * Y / (X * Y + (400. - X) * (400. - Y));
        return FMath::Lerp(X, 400. + Y, Blend);
    }

    double Station(const FVector& Position) const
    {
        const FVector P = Camp.InverseTransformPosition(Position);
        const double X = P.X - MidpointX;
        const double Y = (P.Y - LaneY) * (Turn < 0 ? -1. : 1.);
        if (!Turn) return P.X;
        // The gateway and early room are wider than the gallery. Near their outer
        // walls a point may project behind the midpoint on the Camp axis.
        const FVector Far = Gateway.InverseTransformPosition(Position);
        if (Far.X >= RearX && FMath::Abs(Far.Y - LaneY) <= 600.01) return Far.X;
        if (X <= 0. && (Turn != 2 || Y <= 580.)) return P.X;
        if (Turn == 2 && Y >= 800.)
            return MidpointX + 2000. - (X <= 0. ? X : Corner(X, 1200. - Y));
        if (Y >= 400.) return MidpointX + 400. + Y;
        return MidpointX + Corner(X, Y);
    }

    template<typename AddBox>
    void ForEachBendBox(AddBox Add) const
    {
        if (!Turn) return;
        const double Side = Turn == -1 ? -1. : 1.;
        const double EndY = Turn == 2 ? 1600. : 2000.;
        const auto Box = [&](double X0, double X1, double Y0, double Y1, bool bFloor = false)
        {
            Add(FVector((X1+X0)*.5, (Y1+Y0)*.5*Side, bFloor ? -20. : 150.),
                FVector((X1-X0)*.5, (Y1-Y0)*.5, bFloor ? 20. : 150.));
        };
        Box(0,800,-400,EndY,true);
        Box(800,840,-400,EndY);
        Box(0,800,-440,-400);
        Box(-40,0,400,Turn == 2 ? 800. : EndY);
        if (Turn == 2)
        {
            Box(-400,0,800,1600,true);
            Box(-400,800,1600,1640);
            Box(-400,0,760,800);
        }
    }
};
}
