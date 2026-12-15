#include "Expeditions/Rooms/GirlSaviorAbyssDoorGeometry.h"
#include "Math/RandomStream.h"

namespace GirlSavior::AbyssDoor
{
namespace
{
    constexpr float Stone = 0;
    constexpr float Wood = .25f;
    constexpr float Iron = .5f;
    constexpr float Bronze = .75f;
    constexpr float Recess = 1;

    struct FGateWriter
    {
        FMesh& Mesh;
        FRandomStream Wear;
        double FaceSign;
        double LeafSign;
        double TravelSign = 0;
        bool bValid = true;

        // Work in the positive half of the elevation. Mirroring across either axis reverses winding.
        FVector Point(double Depth, FVector2D Elevation) const
        {
            return {FaceSign * Depth, LeafSign * Elevation.X, Elevation.Y};
        }

        template<int32 N>
        void WriteFacet(const FVector (&Points)[N], float Surface, float Variation, float Bevel)
        {
            const bool bReverse = FaceSign == LeafSign;
            const int32 First = Mesh.Positions.Num();
            FVector Normal;
            for (int32 I = 2; I < N; ++I)
            {
                const int32 B = bReverse ? I : I - 1;
                const int32 C = bReverse ? I - 1 : I;
                const FVector TriangleNormal = FVector::CrossProduct(
                    Points[C] - Points[0], Points[B] - Points[0]).GetSafeNormal();
                if (I == 2)
                {
                    Normal = TriangleNormal;
                }
                if (!TriangleNormal.IsNormalized() || (Normal | TriangleNormal) < .99999)
                {
                    bValid = false;
                    return;
                }
                Mesh.Indices.Append({First, First + B, First + C});
            }

            for (const FVector& P : Points)
            {
                Mesh.Positions.Add(P);
                Mesh.Normals.Add(Normal);
                if (FMath::Abs(Normal.X) >= FMath::Max(FMath::Abs(Normal.Y), FMath::Abs(Normal.Z)))
                {
                    Mesh.UVs.Emplace(P.Y, P.Z);
                }
                else
                {
                    Mesh.UVs.Emplace(P.X, FMath::Abs(Normal.Y) > FMath::Abs(Normal.Z) ? P.Z : P.Y);
                }
                Mesh.Motion.Emplace(FMath::Abs(P.Y), TravelSign);
                Mesh.Colors.Emplace(Variation, Bevel, Surface, static_cast<float>(P.Z / 330));
            }
        }

        template<int32 N>
        void Facet(const FVector (&Points)[N], float Surface, float Variation, float Bevel = 0)
        {
            // The core and straps run along the leaf. Split each long edge and its matching
            // bevel into six spans so WPO only compresses triangles already behind the jamb.
            if constexpr (N == 4)
            {
                if (TravelSign != 0 && FMath::Abs(Points[1].Y - Points[0].Y) > 29.9)
                {
                    constexpr int32 Spans = 6;
                    FVector A = Points[0];
                    FVector D = Points[3];
                    for (int32 I = 1; I <= Spans; ++I)
                    {
                        const double T = static_cast<double>(I) / Spans;
                        const FVector B = I == Spans ? Points[1] : FMath::Lerp(Points[0], Points[1], T);
                        const FVector C = I == Spans ? Points[2] : FMath::Lerp(Points[3], Points[2], T);
                        WriteFacet<4>({A, B, C, D}, Surface, Variation, Bevel);
                        A = B;
                        D = C;
                    }
                    return;
                }
            }
            WriteFacet(Points, Surface, Variation, Bevel);
        }

        enum class EEdge { Stepped, Sloped };

        // Convex counterclockwise outline in the YZ elevation. The supporting layer covers the back.
        template<int32 N>
        void Relief(const FVector2D (&Outline)[N], double Base, double Depth, double Bevel, float Surface,
            EEdge Edge = EEdge::Stepped)
        {
            const float Variation = Wear.FRand();
            FVector Cap[N];
            for (int32 I = 0; I < N; ++I)
            {
                const FVector2D Next = (Outline[(I + 1) % N] - Outline[I]).GetSafeNormal();
                const FVector2D Prev = (Outline[(I + N - 1) % N] - Outline[I]).GetSafeNormal();
                // A constant perpendicular inset keeps both triangles planar even at a chipped corner.
                const double Sine = FVector2D::CrossProduct(Next, Prev);
                if (Sine < .001)
                {
                    bValid = false;
                    return;
                }
                Cap[I] = Point(Depth, Outline[I] + (Next + Prev) * (Bevel / Sine));
            }
            Facet(Cap, Surface, Variation);
            for (int32 I = 0; I < N; ++I)
            {
                const int32 J = (I + 1) % N;
                // A shallow applique needs only one slope between its backing and its inset face.
                if (Edge == EEdge::Sloped)
                {
                    Facet<4>({Point(Base, Outline[I]), Point(Base, Outline[J]), Cap[J], Cap[I]}, Surface, Variation, .5f);
                    continue;
                }
                const FVector A = Point(Depth - Bevel, Outline[I]);
                const FVector B = Point(Depth - Bevel, Outline[J]);
                Facet<4>({Point(Base, Outline[I]), Point(Base, Outline[J]), B, A}, Surface, Variation);
                if (Bevel > 0)
                {
                    Facet<4>({A, B, Cap[J], Cap[I]}, Surface, Variation, 1);
                }
            }
        }

        void Block(double Left, double Right, double Bottom, double Top, double Base, double Depth,
            double Bevel, float Surface)
        {
            Relief<4>({{Left, Bottom}, {Right, Bottom}, {Right, Top}, {Left, Top}}, Base, Depth, Bevel, Surface);
        }

        void WeatheredBlock(double Left, double Right, double Bottom, double Top, double Base, double Depth,
            double Bevel, float Surface)
        {
            const double A = Bevel * (1.2 + Wear.FRand() * 1.8);
            const double B = Bevel * (1.2 + Wear.FRand() * 1.8);
            if (Wear.FRand() < .5f)
            {
                Relief<6>({{Left+A, Bottom}, {Right, Bottom}, {Right, Top-B},
                    {Right-B, Top}, {Left, Top}, {Left, Bottom+A}}, Base, Depth, Bevel, Surface);
            }
            else
            {
                Relief<6>({{Left, Bottom}, {Right-A, Bottom}, {Right, Bottom+A},
                    {Right, Top}, {Left+B, Top}, {Left, Top-B}}, Base, Depth, Bevel, Surface);
            }
        }

        void Frame()
        {
            TravelSign = 0;
            Block(170.2, 198, 0, 300, 10, 41, 0, Recess);
            WeatheredBlock(170, 200, 0, 38, 39, 59, 2.4, Stone);
            WeatheredBlock(170, 200, 38.5, 55, 39, 55, 1.8, Stone);
            for (int32 Course = 0; Course < 4; ++Course)
            {
                const double Z = 55.5 + Course * 55;
                WeatheredBlock(170.6, 197, Z, Z+54, 39, 48 + Wear.FRand() * 3, 2.2, Stone);
            }
            WeatheredBlock(170, 200, 275.5, 300, 39, 57, 2.1, Stone);
            Block(0, 199, 300.2, 324, 10, 41, 0, Recess);
            WeatheredBlock(20, 107, 300, 324, 39, 48, 1.9, Stone);
            WeatheredBlock(108, 200, 300, 324, 39, 49, 1.9, Stone);
            if (LeafSign > 0)
            {
                Relief<4>({{-16,300}, {16,300}, {24,330}, {-24,330}}, 39, 59, 2.5, Stone);
                Diamond(0, 315, 10, 58, 60, Bronze);
            }
        }

        void Diamond(double Y, double Z, double Radius, double Base, double Depth, float Surface)
        {
            Relief<4>({{Y, Z-Radius}, {Y+Radius, Z}, {Y, Z+Radius}, {Y-Radius, Z}},
                Base, Depth, FMath::Min(2., (Depth-Base) * .65), Surface, EEdge::Sloped);
        }

        void Knocker(double Y, double Z)
        {
            Diamond(Y, Z, 29.5, 9, 14, Iron);
            Diamond(Y, Z, 26, 13, 15.5, Bronze);
            Diamond(Y, Z, 21, 15, 16.5, Recess);
            Diamond(Y, Z, 15, 16, 19.5, Bronze);
            WeatheredBlock(Y-5, Y+5, Z-23, Z-9, 12, 20, 1.2, Bronze);

            // Share the two closing seams. Project the whole loop onto the leaf so grain and
            // wear follow the handle continuously, even where the normal turns away from it.
            constexpr int32 Segments = 24;
            constexpr int32 ProfileSides = 6;
            constexpr double LoopRadiusCm = 18;
            constexpr double TubeRadiusCm = 3;
            const FVector Centre = Point(16, {Y, Z-36});
            const int32 First = Mesh.Positions.Num();
            const float Variation = Wear.FRand();
            const bool bReverse = FaceSign == LeafSign;
            for (int32 I = 0; I < Segments; ++I)
            {
                const double Angle = I * 2 * UE_DOUBLE_PI / Segments;
                const FVector Spoke(0, LeafSign * FMath::Cos(Angle), FMath::Sin(Angle));
                const FVector AxisPoint = Centre + LoopRadiusCm * Spoke;
                for (int32 J = 0; J < ProfileSides; ++J)
                {
                    const double SectionAngle = J * 2 * UE_DOUBLE_PI / ProfileSides;
                    const FVector Normal = Spoke * FMath::Cos(SectionAngle)
                        + FVector(FaceSign * FMath::Sin(SectionAngle), 0, 0);
                    const FVector P = AxisPoint + TubeRadiusCm * Normal;
                    Mesh.Positions.Add(P);
                    Mesh.Normals.Add(Normal);
                    Mesh.UVs.Emplace(P.Y, P.Z);
                    Mesh.Motion.Emplace(FMath::Abs(P.Y), TravelSign);
                    Mesh.Colors.Emplace(Variation, .5f, Bronze, static_cast<float>(P.Z / 330));

                    const int32 Next = (I+1) % Segments;
                    const int32 K = (J+1) % ProfileSides;
                    const int32 A = First + I * ProfileSides + J;
                    const int32 B = First + Next * ProfileSides + J;
                    const int32 C = First + Next * ProfileSides + K;
                    const int32 D = First + I * ProfileSides + K;
                    Mesh.Indices.Append({A, bReverse ? C : B, bReverse ? B : C,
                        A, bReverse ? D : C, bReverse ? C : D});
                }
            }
        }

        void BronzeShoe()
        {
            // Keep the broad top below even the lowest dither sample of the foreground cut.
            // The core covers the back and the finished floor covers the bottom.
            const FVector2D DepthHeight[] = {{3.9,0}, {20,0}, {20,19}, {18,21}, {3.9,21}};
            FVector Inner[5];
            FVector Outer[5];
            for (int32 I = 0; I < 5; ++I)
            {
                Inner[I] = Point(DepthHeight[I].X, {5, DepthHeight[I].Y});
                Outer[I] = Point(DepthHeight[I].X, {166, DepthHeight[I].Y});
            }
            const float Variation = Wear.FRand();
            Facet(Inner, Bronze, Variation);
            Facet<5>({Outer[4], Outer[3], Outer[2], Outer[1], Outer[0]}, Bronze, Variation);
            for (int32 I = 1; I <= 3; ++I)
            {
                Facet<4>({Inner[I], Outer[I], Outer[I+1], Inner[I+1]}, Bronze, Variation, I == 1 ? 0.f : 1.f);
            }
        }

        void Strap(double Z)
        {
            Relief<4>({{12,Z-10}, {168,Z-10}, {168,Z+10}, {12,Z+10}}, 6, 10.5, 1.5, Iron, EEdge::Sloped);
            Relief<4>({{13,Z-26}, {37,Z-8}, {37,Z+8}, {13,Z+26}}, 7, 11.5, 1.4, Iron, EEdge::Sloped);
            for (double Y : {24., 68., 110., 150.})
            {
                if (Z == 155 && Y == 68)
                {
                    continue;
                }
                const float Variation = Wear.FRand();
                const double Base = Y == 24 ? 11.4 : 10.4;
                const FVector Tip = Point(Base+3.5, {Y,Z});
                FVector Rim[6];
                for (int32 I = 0; I < 6; ++I)
                {
                    const double Angle = I * UE_DOUBLE_PI / 3;
                    Rim[I] = Point(Base, {Y+5*FMath::Cos(Angle), Z+5*FMath::Sin(Angle)});
                }
                for (int32 I = 0; I < 6; ++I)
                {
                    Facet<3>({Rim[I], Rim[(I+1)%6], Tip}, Bronze, Variation, .6f);
                }
            }
        }

        void Ornament()
        {
            if (Mesh.Motif == EMotif::Diamonds)
            {
                for (double Y : {54., 93., 132.})
                {
                    Diamond(Y, 213, 18, 5, 9.5, Iron);
                    Diamond(Y, 213, 12, 9, 10, Wood);
                }
            }
            else if (Mesh.Motif == EMotif::BentCourses)
            {
                for (double Height : {199., 220.})
                {
                    for (int32 I = 0; I < 4; ++I)
                    {
                        const double Y = 33 + 29 * I;
                        const double A = Height + (I % 2 == 0 ? 0 : 14);
                        const double B = Height + (I % 2 == 0 ? 14 : 0);
                        Relief<4>({{Y,A-4}, {Y+29,B-4}, {Y+29,B+4}, {Y,A+4}}, 6, 10, 1, Iron, EEdge::Sloped);
                    }
                }
            }
            else
            {
                const bool bInverted = Mesh.Motif == EMotif::InvertedRelief;
                const FVector2D Centre(92, bInverted ? 236 : 189);
                for (int32 Arc = 0; Arc < 2; ++Arc)
                {
                    const int32 Count = Arc == 0 ? 5 : 3;
                    const double Radius = Arc == 0 ? 48 : 29.5;
                    for (int32 I = 0; I < Count; ++I)
                    {
                        const double Start = (bInverted ? UE_DOUBLE_PI : 0.) + I * UE_DOUBLE_PI / Count;
                        const double End = Start + UE_DOUBLE_PI / Count;
                        const FVector2D A(FMath::Cos(Start), FMath::Sin(Start));
                        const FVector2D B(FMath::Cos(End), FMath::Sin(End));
                        Relief<4>({Centre + A*(Radius-9), Centre + A*Radius,
                            Centre + B*Radius, Centre + B*(Radius-9)}, 6, 10, 1.2, Iron, EEdge::Sloped);
                    }
                }
            }
        }

        void Leaf()
        {
            TravelSign = LeafSign;
            Block(0, 170, 0, 300, 0, 4, 0, Recess);
            double Left = 1;
            for (int32 I = 1; I <= 6; ++I)
            {
                const double Right = I == 6 ? 169.5 : I * 28.3 + Wear.FRand() * 2.4 - 1.2;
                WeatheredBlock(Left, Right, .5, 299.5, 3.5, 7 + Wear.FRand() * .75, 1.25, Wood);
                Left = Right + 1.1;
            }
            Block(2, 17, 1, 299, 4, 10, 1.5, Iron);
            Block(155, 169, 1, 299, 4, 9, 1.5, Iron);
            Strap(36);
            Strap(155);
            Strap(258);
            Knocker(64, 155);
            Ornament();
            BronzeShoe();
        }
    };
}

bool TryBuildGate(uint32 Seed, FMesh& OutMesh)
{
    FMesh Result;
    Result.Positions.Reserve(11000);
    Result.Normals.Reserve(11000);
    Result.UVs.Reserve(11000);
    Result.Motion.Reserve(11000);
    Result.Colors.Reserve(11000);
    Result.Indices.Reserve(15000);
    const int32 Choice = FRandomStream(static_cast<int32>(Seed)).RandRange(0, 7);
    Result.Motif = Choice < 5 ? EMotif::Diamonds : static_cast<EMotif>(Choice - 4);
    for (double Face : {-1., 1.})
    {
        for (double Side : {-1., 1.})
        {
            // The same boards and chipped edges are visible from either room.
            FGateWriter Writer{Result, FRandomStream(static_cast<int32>(Seed ^ (Side < 0 ? 0x9182b651u : 0xb93ce527u))),
                Face, Side};
            Writer.Frame();
            Writer.Leaf();
            if (!Writer.bValid)
            {
                return false;
            }
        }
    }
    OutMesh = MoveTemp(Result);
    return true;
}
}
