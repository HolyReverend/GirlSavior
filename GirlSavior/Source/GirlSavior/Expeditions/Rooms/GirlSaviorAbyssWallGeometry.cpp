#include "Expeditions/Rooms/GirlSaviorAbyssWallGeometry.h"

namespace GirlSavior::AbyssWall
{
namespace
{
    constexpr double HeightCm = 520;
    constexpr double HalfOpeningCm = 170;
    constexpr double SpringCm = 300;
    constexpr double BackingCm = 12;
    constexpr double RearCm = 0.5;
    constexpr int32 PassageStones = 15;
    constexpr float Trim = 0.85f;
    constexpr float Mortar = 0.15f;

    struct FStoneWriter
    {
        FMesh& Mesh;
        uint32 State;
        bool bValid = true;

        float NextVariation()
        {
            State = 1664525u * State + 1013904223u;
            return static_cast<float>(State >> 16) / 65535.f;
        }

        void Quad(FVector A, FVector B, FVector C, FVector D, float Variation, float Value, float Wear = 0)
        {
            // Unreal uses clockwise winding. All four vertices share a hard normal and a metric UV frame.
            const FVector Normal = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
            if (Normal.ContainsNaN() || FVector::DotProduct(Normal, FVector::CrossProduct(D - A, C - A)) <= 0.001)
            {
                bValid = false;
                return;
            }

            const FVector U = (B - A).GetSafeNormal();
            const FVector V = FVector::CrossProduct(U, Normal);
            const int32 First = Mesh.Positions.Num();
            for (const FVector& Point : {A, B, C, D})
            {
                Mesh.Positions.Add(Point);
                Mesh.Normals.Add(Normal);
                Mesh.UVs.Emplace(Point | U, Point | V);
                Mesh.Colors.Emplace(Variation, Wear, Value, static_cast<float>(Point.Z / HeightCm));
            }
            Mesh.Indices.Append({First, First + 1, First + 2, First, First + 2, First + 3});
        }

        // Convex counterclockwise outline in the XZ elevation. The backing hides the open rear face.
        void Stone(FVector2D A, FVector2D B, FVector2D C, FVector2D D, double Depth, float Value,
            double Bevel = 2, double Start = BackingCm)
        {
            const float Variation = NextVariation();
            const FVector Ring[] = {{A.X, Start, A.Y}, {B.X, Start, B.Y}, {C.X, Start, C.Y}, {D.X, Start, D.Y}};
            FVector Face[4];
            for (int32 I = 0; I < 4; ++I)
            {
                const FVector ToNext = (Ring[(I+1)%4] - Ring[I]).GetSafeNormal();
                const FVector ToPrevious = (Ring[(I+3)%4] - Ring[I]).GetSafeNormal();
                // Offset both incident edges by the same perpendicular distance. A varying offset
                // twists bevel quads on trapezoidal arch stones and sloping frieze segments.
                const double CornerSine = FVector::CrossProduct(ToNext, ToPrevious).Size();
                if (CornerSine < 0.001)
                {
                    bValid = false;
                    return;
                }
                Face[I] = Ring[I] + (ToNext + ToPrevious) * (Bevel / CornerSine);
                Face[I].Y = Depth;
            }
            Quad(Face[0], Face[1], Face[2], Face[3], Variation, Value);
            const FVector Rise(0, Depth - Bevel - Start, 0);
            for (int32 I = 0; I < 4; ++I)
            {
                const int32 J = (I+1)%4;
                Quad(Ring[I], Ring[J], Ring[J] + Rise, Ring[I] + Rise, Variation, Value);
                if (Bevel > 0)
                {
                    Quad(Ring[I] + Rise, Ring[J] + Rise, Face[J], Face[I], Variation, Value, 1);
                }
            }
        }

        void Block(double Left, double Right, double Bottom, double Top, double Depth, float Value = Trim,
            double Bevel = 2, double Start = BackingCm)
        {
            Stone({Left, Bottom}, {Right, Bottom}, {Right, Top}, {Left, Top}, Depth, Value, Bevel, Start);
        }

        void Field(double Left, double Right, double Bottom, double Top, bool bRecess = false)
        {
            // Stagger the joints without leaving narrow slivers at either end.
            const int32 Rows = FMath::RoundToInt((Top - Bottom) / 73);
            const int32 Columns = FMath::RoundToInt((Right - Left) / 155);
            for (int32 Row = 0; Row < Rows; ++Row)
            {
                const double Z = FMath::Lerp(Bottom, Top, double(Row) / Rows);
                const double NextZ = FMath::Lerp(Bottom, Top, double(Row + 1) / Rows);
                const int32 Count = Columns + Row % 2;
                double X = Left;
                for (int32 Column = 1; Column <= Count; ++Column)
                {
                    const double End = Column == Count ? Right : FMath::Lerp(Left, Right,
                        (Column - 0.5 * (Row % 2) + 0.2 * (NextVariation() - 0.5)) / Columns);
                    const double Depth = (bRecess ? 15 : 18) + NextVariation() * 2;
                    Block(X + 0.9, End - 0.9, Z + 0.9, NextZ - 0.9, Depth, bRecess ? 0.39f : 0.65f,
                        bRecess ? 1.4 : 2.5);
                    X = End;
                }
            }
        }

        void Backing(double Left, double Right, double Bottom, double Top)
        {
            // Recess the reverse face so paired rooms never submit coincident outer planes.
            Quad({Left,BackingCm,Bottom}, {Right,BackingCm,Bottom}, {Right,BackingCm,Top}, {Left,BackingCm,Top}, 0, Mortar);
            Quad({Right,RearCm,Bottom}, {Left,RearCm,Bottom}, {Left,RearCm,Top}, {Right,RearCm,Top}, 0, Mortar);
            Quad({Right,0,Top}, {Left,0,Top}, {Left,BackingCm,Top}, {Right,BackingCm,Top}, 0, Mortar);
        }

        void Arch(double X, double Z, double Radius, double Width, double Depth, int32 Count,
            bool bInverted = false, double Start = BackingCm)
        {
            const double Step = UE_DOUBLE_PI / Count;
            const double Gap = 0.8 / Radius;
            for (int32 I = 0; I < Count; ++I)
            {
                const bool bKey = I == Count / 2;
                const double Angle = (bInverted ? UE_DOUBLE_PI : 0) + I * Step;
                const auto Polar = [X, Z](double R, double AngleRad)
                {
                    return FVector2D(X + R * FMath::Cos(AngleRad), Z + R * FMath::Sin(AngleRad));
                };
                const double Outer = Radius + Width + (bKey ? 6 : 0);
                Stone(Polar(Radius, Angle + Gap), Polar(Outer, Angle + Gap),
                    Polar(Outer, Angle + Step - Gap), Polar(Radius, Angle + Step - Gap),
                    Depth + (bKey ? 2 : 0), bKey ? 0.95f : Trim, Width > 25 ? 2.6 : 1.3, Start);
            }
        }

        void Jambs(double X, double Bottom, double Top, double Radius, double Width, double Depth, bool bInverted = false)
        {
            for (double Sign : {-1., 1.})
            {
                const double Centre = X + Sign * (Radius + Width / 2);
                const double Left = Centre - Width / 2;
                const double Right = Centre + Width / 2;
                Block(Left, Right, bInverted ? Bottom + 16 : Bottom, bInverted ? Top : Top - 16,
                    Depth, 0.72f, 1.5, BackingCm);
                const double Collar = bInverted ? Bottom : Top - 16;
                Block(Left - 4, Right + 4, Collar, Collar + 16, Depth + 2, Trim, 1.5);
            }
        }

        void Seat(double X, double Z, double HalfWidth, bool bInverted = false)
        {
            for (double Sign : {-1., 1.})
            {
                const double Post = X + Sign * (HalfWidth - 19);
                Block(Post - 10, Post + 10, bInverted ? Z + 18 : Z - 39, bInverted ? Z + 57 : Z, 34, 0.69f, 2, BackingCm);
            }
            Block(X - HalfWidth, X + HalfWidth, Z, Z + 18, 40, Trim, 2.5, BackingCm);
        }

        void Frieze(double X, double Z, double HalfWidth, double Slope = 0)
        {
            for (double Offset : {-21., 21.})
            {
                const double Left = Z + Offset - Slope;
                const double Right = Z + Offset + Slope;
                Stone({X-HalfWidth,Left-4}, {X+HalfWidth,Right-4}, {X+HalfWidth,Right+4},
                    {X-HalfWidth,Left+4}, 26, 0.75f, 1, BackingCm);
            }
            for (int32 I = 0; I < 4; ++I)
            {
                const double Left = X - HalfWidth + I * HalfWidth / 2;
                const double Right = Left + HalfWidth / 2;
                const double A = Z + (I % 2 ? 11 : -11) + (I * 0.5 - 1) * Slope;
                const double B = Z - (I % 2 ? 11 : -11) + (I * 0.5 - 0.5) * Slope;
                Stone({Left,A-5}, {Right,B-5}, {Right,B+5}, {Left,A+5}, 25, 0.8f, 1, BackingCm);
            }
        }

        void BlindBay(double X)
        {
            Arch(X, 290, 83, 24, 31, 9);
            Jambs(X, 124, 290, 83, 24, 30);
            Block(X-109, X+109, 110, 124, 33);
            Frieze(X, 163, 80);
            Seat(X, 87, 107);
        }

        void QuarterTurn(double X, double Z, double Radius, double Width, double Depth, int32 Count)
        {
            for (int32 I = 0; I < Count; ++I)
            {
                const double Step = UE_DOUBLE_PI / (2 * Count);
                const double A = (I - Count) * Step;
                const double B = A + Step;
                const auto Point = [X,Z](double R, double Angle)
                {
                    return FVector2D(X + R * FMath::Cos(Angle), Z + R * FMath::Sin(Angle));
                };
                Stone(Point(Radius,A), Point(Radius+Width,A), Point(Radius+Width,B), Point(Radius,B),
                    Depth, Trim, 1.3, BackingCm);
            }
        }

        void Anomaly(double X, EMotif Motif)
        {
            switch (Motif)
            {
            case EMotif::NestedArches:
                Arch(X, 303, 108, 19, 36, 11);
                Jambs(X, 130, 303, 108, 19, 35);
                Arch(X-40, 267, 52, 13, 30, 7);
                Jambs(X-40, 141, 267, 52, 13, 29);
                Arch(X+55, 299, 32, 10, 25, 7);
                Jambs(X+55, 209, 299, 32, 10, 24);
                Stone({X-110,113}, {X+108,177}, {X+108,193}, {X-110,129}, 34, Trim);
                Frieze(X-40, 194, 49);
                Seat(X+55, 211, 37);
                break;
            case EMotif::BentCourses:
                Arch(X-30, 320, 49, 16, 25, 7);
                Jambs(X-30, 217, 320, 49, 16, 24);
                for (int32 Row = 0; Row < 3; ++Row)
                {
                    const double Radius = 92 + Row * 43;
                    Block(X-127, X-95, 303-Radius, 344-Radius, 32, Trim, 2, BackingCm);
                    QuarterTurn(X-95, 344, Radius, 41, 32, 6);
                    Block(X-95+Radius, X-54+Radius, 344, 460, 32, Trim, 2, BackingCm);
                }
                Stone({X-57,186}, {X-35,208}, {X-57,230}, {X-79,208}, 37, Trim, 2, 26);
                Stone({X-57,197}, {X-46,208}, {X-57,219}, {X-68,208}, 38, 0.3f, 0, 36);
                Block(X-23, X+8, 142, 152, 36, Trim, 1, 25);
                break;
            case EMotif::RisingBench:
                Arch(X-33, 273, 65, 17, 29, 9);
                Jambs(X-33, 116, 273, 65, 17, 28);
                Frieze(X-33, 214, 63, 54);
                Seat(X-46, 98, 79);
                QuarterTurn(X+33, 174, 58, 18, 40, 6);
                Block(X+91, X+109, 174, 426, 40, Trim, 2, BackingCm);
                for (double Z : {222., 358.})
                {
                    Block(X+109, X+130, Z, Z+22, 36, Trim, 2, BackingCm);
                }
                break;
            case EMotif::InvertedBay:
                Arch(X, 233, 85, 24, 33, 11, true);
                Jambs(X, 233, 370, 85, 24, 31, true);
                Frieze(X, 277, 82);
                Seat(X, 370, 108, true);
                break;
            case EMotif::Plain:
                Frieze(X, 200, 125);
                break;
            }
        }

        void Pier(double X)
        {
            Block(X-31, X+31, 0, 56, 40);
            Block(X-29, X+29, 56, 75, 38);
            for (int32 Course = 0; Course < 5; ++Course)
            {
                Block(X-23, X+23, 75 + Course*81, 155 + Course*81, 33, 0.71f);
            }
            Block(X-29, X+29, 284, 308, 39, Trim, 2, 32);
            Block(X-32, X+32, 480, HeightCm, 40);
        }

        void OpenArchBacking()
        {
            // Each unbroken chord backs a wedge and its half-joints. Continue the intrados
            // to the room boundary, where the opposing half of the passage takes over.
            FVector2D Right(HalfOpeningCm, SpringCm);
            for (int32 I = 1; I <= PassageStones; ++I)
            {
                const double Angle = UE_DOUBLE_PI * I / PassageStones;
                const FVector2D Left = I == PassageStones ? FVector2D(-HalfOpeningCm, SpringCm)
                    : FVector2D(HalfOpeningCm * FMath::Cos(Angle), SpringCm + HalfOpeningCm * FMath::Sin(Angle));
                const float Variation = NextVariation();
                Quad({Left.X,BackingCm,Left.Y}, {Right.X,BackingCm,Right.Y},
                    {Right.X,BackingCm,HeightCm}, {Left.X,BackingCm,HeightCm}, 0.5f, 0.55f);
                Quad({Right.X,RearCm,Right.Y}, {Left.X,RearCm,Left.Y},
                    {Left.X,RearCm,HeightCm}, {Right.X,RearCm,HeightCm}, 0, Mortar);
                Quad({Left.X,0,Left.Y}, {Right.X,0,Right.Y},
                    {Right.X,BackingCm,Right.Y}, {Left.X,BackingCm,Left.Y}, Variation, 0.56f);
                Right = Left;
            }
            Quad({170,0,HeightCm}, {-170,0,HeightCm}, {-170,BackingCm,HeightCm}, {170,BackingCm,HeightCm}, 0, Mortar);
        }

        void Passage(ESideKind Kind)
        {
            if (Kind == ESideKind::Gate)
            {
                Backing(-HalfOpeningCm, HalfOpeningCm, SpringCm, HeightCm);
                Field(-HalfOpeningCm, HalfOpeningCm, SpringCm, HeightCm, true);
                Quad({-170,0,300}, {170,0,300}, {170,BackingCm,300}, {-170,BackingCm,300}, 0, 0.45f);
            }
            else
            {
                OpenArchBacking();
            }
            Arch(0, SpringCm, HalfOpeningCm, 39, 38, PassageStones);
            for (double Sign : {-1., 1.})
            {
                const double X = Sign * 170;
                const double Centre = Sign * 190;
                const double FromZ = Sign < 0 ? 0 : 300;
                const double ToZ = 300 - FromZ;
                Quad({X,0,FromZ}, {X,0,ToZ}, {X,BackingCm,ToZ}, {X,BackingCm,FromZ}, 0, Mortar);
                for (int32 Course = 0; Course < 5; ++Course)
                {
                    const double HalfWidth = Course == 0 ? 20 : 18;
                    Block(Centre-HalfWidth, Centre+HalfWidth, Course*55, Course*55+54, Course == 0 ? 40 : 35);
                }
                Block(Centre-20, Centre+20, 275, 300, 40);
            }
        }

        void BaseAndCoping(double Left, double Right, bool bCoping)
        {
            const int32 Count = FMath::CeilToInt((Right-Left) / 189);
            for (int32 I = 0; I < Count; ++I)
            {
                const double A = FMath::Lerp(Left, Right, double(I) / Count);
                const double B = FMath::Lerp(Left, Right, double(I+1) / Count);
                if (bCoping)
                {
                    Block(A+0.5, B-0.5, 471, HeightCm - 4, 29, 0.68f);
                }
                else
                {
                    Block(A+0.5, B-0.5, 0, 59, 30, 0.71f);
                }
            }
        }
    };
}

bool TryBuildSide(double HalfSpanCm, ESideKind Kind, EMotif Motif, uint32 Seed, FMesh& OutMesh)
{
    OutMesh = FMesh{};
    if ((HalfSpanCm != 600 && HalfSpanCm != 900 && HalfSpanCm != 1200)
        || Kind > ESideKind::BoulderPocket || Motif > EMotif::InvertedBay)
    {
        return false;
    }

    const double Left = -HalfSpanCm;
    const double Right = HalfSpanCm - 40;
    const bool bOpen = Kind == ESideKind::Passage || Kind == ESideKind::Gate;
    FStoneWriter Writer{OutMesh, Seed};
    if (Kind == ESideKind::BoulderPocket)
    {
        constexpr double HalfWidth = BoulderPocketHalfWidthCm;
        constexpr double Top = BoulderPocketHeightCm;
        constexpr double Back = BoulderPocketBackDepthCm;
        constexpr double Lip = 40.;
        Writer.Backing(Left, -HalfWidth, 0, HeightCm);
        Writer.Backing(HalfWidth, Right, 0, HeightCm);
        Writer.Field(Left, -HalfWidth, 0, HeightCm);
        Writer.Field(HalfWidth, Right, 0, HeightCm);
        Writer.BaseAndCoping(Left + 40, -HalfWidth, false);
        Writer.BaseAndCoping(HalfWidth, Right, false);
        Writer.Block(-HalfWidth, HalfWidth, Top, Top + 60., Lip, Trim, 2., Back);
        Writer.Backing(-HalfWidth, HalfWidth, Top + 60., HeightCm);
        Writer.Field(-HalfWidth, HalfWidth, Top + 60., HeightCm);
        Writer.Quad({-HalfWidth, Back, 0}, {HalfWidth, Back, 0},
            {HalfWidth, Back, Top}, {-HalfWidth, Back, Top}, 0, Mortar);
        Writer.Quad({-HalfWidth, Back, 0}, {-HalfWidth, Back, Top},
            {-HalfWidth, Lip, Top}, {-HalfWidth, Lip, 0}, 0, Trim);
        Writer.Quad({HalfWidth, Lip, 0}, {HalfWidth, Lip, Top},
            {HalfWidth, Back, Top}, {HalfWidth, Back, 0}, 0, Trim);
        Writer.Block(Left, Left+40, 0, HeightCm, Lip, 0.65f, 0);
        if (!Writer.bValid) { OutMesh = FMesh{}; }
        return Writer.bValid;
    }
    if (bOpen)
    {
        Writer.Backing(Left, -170, 0, HeightCm);
        Writer.Backing(170, Right, 0, HeightCm);
        Writer.Passage(Kind);
        Writer.Block(-170, 170, 471, HeightCm - 4, 18, 0.6f);
    }
    else
    {
        Writer.Backing(Left, Right, 0, HeightCm);
        Writer.Field(-170, 170, 0, HeightCm, Kind == ESideKind::Capped);
        if (Kind == ESideKind::Capped)
        {
            Writer.BlindBay(0);
        }
        else
        {
            Writer.Frieze(0, 200, 163);
        }
        Writer.BaseAndCoping(-170, 170, false);
        Writer.BaseAndCoping(-170, 170, true);
    }

    const double End = HalfSpanCm - 40;
    Writer.Field(Left, -170, 0, HeightCm);
    Writer.Field(170, Right, 0, HeightCm);
    const double PlinthEnd = bOpen ? 210 : HalfOpeningCm;
    Writer.BaseAndCoping(Left + 40, -PlinthEnd, false);
    Writer.BaseAndCoping(PlinthEnd, Right, false);
    Writer.BaseAndCoping(Left + 40, -170, true);
    Writer.BaseAndCoping(170, Right, true);
    Writer.Quad({Left,0,HeightCm}, {Left,0,0}, {Left,BackingCm,0}, {Left,BackingCm,HeightCm}, 0, Mortar);
    Writer.Block(Left, Left+40, 0, HeightCm, 40, 0.65f, 0);

    const int32 Bays = static_cast<int32>(HalfSpanCm / 300) - 1;
    const double Pitch = (End - 243) / Bays;
    const bool bMirror = Writer.NextVariation() < 0.5f;
    for (double Sign : {-1., 1.})
    {
        for (int32 I = 0; I < Bays; ++I)
        {
            Writer.Pier(Sign * (243 + I * Pitch));
            const double X = Sign * (243 + (I+0.5) * Pitch + (I == Bays-1 ? 12 : 0));
            if (I == 0 && (Sign > 0) != bMirror)
            {
                Writer.Anomaly(X, Motif);
            }
            else if (I == 0)
            {
                Writer.BlindBay(X);
            }
            else if (I % 2 == 0)
            {
                Writer.Frieze(X, 200, 112);
            }
        }
    }
    if (!Writer.bValid)
    {
        OutMesh = FMesh{};
        return false;
    }
    return true;
}
}
