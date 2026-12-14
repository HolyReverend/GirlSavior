#include "Expeditions/Campfire/GirlSaviorCampfireRecipe.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

namespace GirlSavior::CampfireArt
{
namespace Hearth
{
    using PuzzleArt::FMesh;
    const FVector Up = FVector::UpVector;

    FLinearColor Shade(FLinearColor Tint, float Scale)
    {
        return {Tint.R * Scale, Tint.G * Scale, Tint.B * Scale, Tint.A};
    }

    void Quad(FMesh& Out, FVector A, FVector B, FVector C, FVector D, FVector Exterior, FLinearColor Tint)
    {
        Out.Triangle(A, B, C, Exterior, Tint);
        Out.Triangle(A, C, D, Exterior, Tint);
    }

    void StoneBlock(FMesh& Out, FRandomStream& Wear, FVector Centre, FVector Half, double TaperCm = 0.)
    {
        const FLinearColor Stone = Shade({.235f,.182f,.161f,.05f}, Wear.FRandRange(.76f,1.14f));
        const double Bevel = Wear.FRandRange(1.05f,1.9f);
        const int32 Chip = Wear.RandRange(0,3);
        const FVector Signs[] = {{-1,-1,0},{1,-1,0},{1,1,0},{-1,1,0}};
        FVector Rings[4][8];
        int32 Count = 0;
        for (int32 Corner = 0; Corner < 4; ++Corner)
        {
            const FVector Sign = Signs[Corner];
            const bool bClip = Corner == Chip || TaperCm > 0. || Wear.FRand() < .47f;
            const double Cut = Corner == Chip ? Wear.FRandRange(3.4f,5.6f) : Wear.FRandRange(1.4f,2.7f);
            const auto AddCorner = [&](FVector Offset)
            {
                const FVector Edge = Sign * (Half - Offset);
                // Translate both ends of a clipped edge together so each bevel stays planar.
                Rings[0][Count] = Centre + Edge - Sign * Bevel - Up * Half.Z;
                Rings[1][Count] = Centre + Edge - Up * (Half.Z - Bevel);
                Rings[2][Count] = Centre + Edge - Sign * TaperCm + Up * (Half.Z - Bevel);
                Rings[3][Count] = Centre + Edge - Sign * (TaperCm + Bevel) + Up * Half.Z;
                ++Count;
            };
            if (bClip)
            {
                const FVector AlongX(Cut,0,0), AlongY(0,Cut * Wear.FRandRange(.62f,1.17f),0);
                AddCorner(Corner % 2 ? AlongX : AlongY);
                AddCorner(Corner % 2 ? AlongY : AlongX);
            }
            else { AddCorner(FVector::ZeroVector); }
        }
        for (int32 I = 0; I < Count; ++I)
        {
            const int32 Next = (I+1) % Count;
            const FVector Side = FVector::CrossProduct(Rings[1][Next] - Rings[1][I], Up);
            for (int32 Band = 0; Band < 3; ++Band)
            {
                Quad(Out, Rings[Band][I], Rings[Band][Next], Rings[Band+1][Next], Rings[Band+1][I],
                    Side, Shade(Stone, Band == 2 ? 1.28f : (Band == 1 ? 1.f : .75f)));
            }
        }
        for (int32 I = 1; I+1 < Count; ++I)
        {
            Out.Triangle(Rings[0][0], Rings[0][I], Rings[0][I+1], -Up, Stone);
            Out.Triangle(Rings[3][0], Rings[3][I], Rings[3][I+1], Up, Stone);
        }
    }

    void Frieze(FMesh& Out, FVector Front, bool bFlankDiamonds, double WidthCm)
    {
        const FVector Along = FVector::CrossProduct(Up, Front);
        const FLinearColor Carving(.34f,.238f,.158f,.95f);
        const auto Diamond = [&](double Offset, double Width, double Height)
        {
            const FVector Centre = Front * 46. + Along * Offset + Up * 25.;
            const FVector Points[] = {Along*Width, Up*Height, -Along*Width, -Up*Height};
            for (int32 I = 0; I < 4; ++I)
            {
                const FVector A = Points[I], B = Points[(I+1)%4];
                const FVector CrestA = Centre + A*.78 + Front*4.;
                const FVector CrestB = Centre + B*.78 + Front*4.;
                Quad(Out, Centre+A, Centre+B, CrestB, CrestA, Front, Carving);
                Quad(Out, CrestA, CrestB, Centre+B*.50, Centre+A*.50, Front, Shade(Carving,.68f));
            }
        };
        Diamond(0., WidthCm, 12.);
        if (bFlankDiamonds)
        {
            Diamond(-21., 6., 6.);
            Diamond(21., 6., 6.);
        }
        else
        {
            for (const double Sign : {-1.,1.})
            {
                const FVector Centre = Front*46. + Along*(Sign*21.) + Up*25.;
                const FVector Tip = Centre + Front*3. + Along*(Sign*5.);
                for (const double Rise : {-8.,8.})
                {
                    const FVector Root = Centre + Up*Rise - Along*(Sign*4.);
                    const FVector Ridge = Root + Front*3.;
                    Quad(Out, Root - Along*(Sign*5.), Ridge, Tip, Centre, Front, Carving);
                    Quad(Out, Ridge, Root + Along*(Sign*3.), Centre + Along*(Sign*8.), Tip, Front, Shade(Carving,.65f));
                    Out.Triangle(Root - Along*(Sign*5.), Root + Along*(Sign*3.), Ridge, Up*Rise, Carving);
                }
            }
        }
    }

    void Plinth(FMesh& Out, FRandomStream& Wear)
    {
        for (const bool bCap : {false,true})
        {
            const double Extent = bCap ? 57. : 59.;
            const double Joint = Wear.FRandRange(32.f,37.f);
            const double MidZ = bCap ? 44. : 6.;
            const double Edge = (Extent + Joint) * .5;
            const double HalfWidth = (Extent - Joint) * .5;
            Out.Box({0,0,MidZ}, {Joint*2.,Joint*2.,12}, PuzzleArt::Stone, 1.);
            for (const double X : {-1.,1.})
            {
                StoneBlock(Out, Wear, {X*Edge,0,MidZ}, {HalfWidth,Joint,6});
                StoneBlock(Out, Wear, {0,X*Edge,MidZ}, {Joint,HalfWidth,6});
                for (const double Y : {-1.,1.})
                {
                    StoneBlock(Out, Wear, {X*Edge,Y*Edge,MidZ}, {HalfWidth,HalfWidth,6});
                }
            }
        }
        Out.Box({0,0,25}, {94,94,26}, PuzzleArt::DarkStone, 1.);
        const bool bFlankDiamonds = Wear.FRand() < .5f;
        const double Width = Wear.FRandRange(14.f,18.f);
        for (const double X : {-1.,1.})
        {
            for (const double Y : {-1.,1.})
            {
                StoneBlock(Out, Wear, {X*43.,Y*43.,25}, {13,13,13}, 3.);
            }
            Frieze(Out, {X,0,0}, bFlankDiamonds, Width);
            Frieze(Out, {0,X,0}, bFlankDiamonds, Width);
        }
    }

    // Each run of profile points shares normals. Start a new run at a sharp lip or finish break.
    void BronzeBands(FMesh& Out, TConstArrayView<FVector2D> Profile, FLinearColor Surface)
    {
        constexpr int32 Sides = 24;
        double Distance = 0.;
        for (int32 Row = 0; Row < Profile.Num(); ++Row)
        {
            const FVector2D Point = Profile[Row];
            const FVector2D Slope = (Profile[FMath::Min(Row+1,Profile.Num()-1)]
                - Profile[FMath::Max(Row-1,0)]).GetSafeNormal();
            if (Row > 0) { Distance += (Point-Profile[Row-1]).Size(); }
            for (int32 I = 0; I <= Sides; ++I)
            {
                const double Angle = UE_DOUBLE_TWO_PI * I / Sides;
                const FVector Radial = I == Sides ? FVector::ForwardVector : FVector(FMath::Cos(Angle),FMath::Sin(Angle),0);
                const int32 Current = Out.Positions.Add(Radial * Point.X + Up * Point.Y);
                Out.Normals.Add(Radial * Slope.Y - Up * Slope.X);
                Out.UVs.Emplace(Angle * 49., Distance);
                Out.Colors.Add(Surface);
                if (Row > 0 && I > 0)
                {
                    const int32 Previous = Current - Sides - 1;
                    Out.Indices.Append({Previous-1, Current-1, Previous, Previous, Current-1, Current});
                }
            }
        }
    }

    void Bowl(FMesh& Out)
    {
        const FVector2D Outside[] = {{19,50},{27,51},{36,55},{43,62},{47,69},{49.5,76}};
        const FVector2D Lip[] = {{49.5,76},{51,77},{51,79.5},{49.8,81},{46.5,81},{45,79.5}};
        const FVector2D Inside[] = {{45,79.5},{43,71},{38,64},{31,59},{20,56}};
        BronzeBands(Out, Outside, {.29f,.138f,.064f,.25f});
        BronzeBands(Out, Lip, {.62f,.35f,.151f,.25f});
        BronzeBands(Out, Inside, {.091f,.047f,.035f,.25f});
        for (int32 I = 0; I < 24; ++I)
        {
            const FVector A = FVector::ForwardVector.RotateAngleAxis(15.*I, Up);
            const FVector B = FVector::ForwardVector.RotateAngleAxis(15.*((I+1)%24), Up);
            Out.Triangle(Up*56., Up*56.+A*20., Up*56.+B*20., Up, {.091f,.047f,.035f,.25f});
        }
    }

    void SplitLog(FMesh& Out, FVector Start, FVector End, double Radius, bool bSpent)
    {
        const FVector Axis = (End - Start).GetSafeNormal();
        const FVector Across = FVector::CrossProduct(Up,Axis).GetSafeNormal();
        const FVector Rise = FVector::CrossProduct(Axis,Across);
        const FLinearColor Bark = bSpent ? FLinearColor(.041f,.029f,.027f,.45f) : FLinearColor(.198f,.077f,.026f,.45f);
        const FLinearColor Cut = bSpent ? FLinearColor(.086f,.065f,.058f,.55f) : FLinearColor(.52f,.263f,.097f,.55f);
        const FVector2D Section[] = {{-1,.37},{-.91,-.43},{-.36,-.94},{.52,-.82},{1,-.24},{.86,.52}};
        const auto Offset = [&](int32 I)
        {
            return (Across*Section[I].X + Rise*Section[I].Y) * Radius;
        };
        double Perimeter = 0.;
        for (int32 I = 0; I < 6; ++I)
        {
            const FVector A = Offset(I), B = Offset((I+1)%6);
            const FVector AlongFace = (B-A).GetSafeNormal();
            const int32 First = Out.Positions.Num();
            Quad(Out, Start+A, Start+B, End+B, End+A, A+B, Shade(Bark, I == 5 ? 1.8f : 1.f));
            for (int32 J = First; J < Out.Positions.Num(); ++J)
            {
                const FVector Local = Out.Positions[J] - Start;
                Out.UVs[J] = {Local | Axis, Perimeter + ((Local - A) | AlongFace)};
            }
            Perimeter += (B-A).Size();
            for (const bool bEnd : {false,true})
            {
                const FVector Centre = bEnd ? End : Start;
                const int32 Cap = Out.Positions.Num();
                Out.Triangle(Centre, Centre+A, Centre+B, bEnd ? Axis : -Axis, Cut);
                for (int32 J = Cap; J < Out.Positions.Num(); ++J)
                {
                    const FVector Local = Out.Positions[J] - Centre;
                    Out.UVs[J] = {Local | Across, Local | Rise};
                }
            }
        }
    }

    void Fuel(FMesh& Out, FRandomStream& Wear, bool bSpent)
    {
        const FLinearColor Bed = bSpent ? FLinearColor(.49f,.438f,.376f,.85f) : FLinearColor(.079f,.043f,.029f,.70f);
        const double Level = bSpent ? 66. : 71.;
        const double Radius = bSpent ? 41. : 44.;
        const double Angle = Wear.FRandRange(-17.f,17.f);
        const FVector Along = FVector::ForwardVector.RotateAngleAxis(Angle, Up);
        const FVector Across = FVector::CrossProduct(Up,Along);
        for (int32 I = 0; I < 20; ++I)
        {
            const FVector A = Along.RotateAngleAxis(I*18., Up);
            const FVector B = Along.RotateAngleAxis(((I+1)%20)*18., Up);
            Out.Triangle(Up*(Level+4.), A*Radius+Up*Level, B*Radius+Up*Level, Up, Shade(Bed,Wear.FRandRange(.82f,1.08f)));
            const double Distance = Wear.FRandRange(24.f,36.f);
            const double Size = Wear.FRandRange(4.f,7.f);
            const FVector Centre = A*Distance + Up*(Level+1.);
            const FVector Tangent = FVector::CrossProduct(Up,A);
            const FVector Corners[] = {A*Size,Tangent*Size,-A*Size,-Tangent*Size};
            const FLinearColor Fragment = Shade(Bed,Wear.FRandRange(.41f,1.19f));
            for (int32 Side = 0; Side < 4; ++Side)
            {
                Out.Triangle(Centre + Corners[Side] - Up*2., Centre + Corners[(Side+1)%4] - Up*2.,
                    Centre + Up*(Size*.73), Up, Fragment);
            }
        }
        if (bSpent)
        {
            for (int32 I = 0; I < 5; ++I)
            {
                const FVector Direction = Along.RotateAngleAxis(I*72.,Up);
                SplitLog(Out, Direction*31.+Up*68., -Direction*4.+Up*78., 2.8, true);
            }
        }
        else
        {
            for (const double Sign : {-1.,1.})
            {
                const FVector Centre = Along*(Sign*14.) + Up*78.;
                SplitLog(Out, Centre - Across*31., Centre + Across*31., 7., false);
            }
            SplitLog(Out, -Along*36.+Across*7.+Up*82., Along*35.-Across*4.+Up*93., 7.8, false);
            SplitLog(Out, -Across*34.+Along*6.+Up*89., Across*32.-Along*9.+Up*105., 6.7, false);
        }
    }
}

void BuildHearth(PuzzleArt::FMesh& Out, uint32 Seed, bool bSpent)
{
    FRandomStream Wear(static_cast<int32>(Seed));
    Hearth::Plinth(Out, Wear);
    Hearth::Bowl(Out);
    Hearth::Fuel(Out, Wear, bSpent);
}
}
