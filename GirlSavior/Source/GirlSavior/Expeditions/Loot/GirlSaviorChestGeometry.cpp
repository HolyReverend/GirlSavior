#include "Expeditions/Loot/GirlSaviorChestGeometry.h"
#include "Math/RandomStream.h"

namespace GirlSavior::Chest
{
namespace
{
    using EStyle = EGirlSaviorChestStyle;
    const FVector X = FVector::ForwardVector;
    const FVector Y = FVector::RightVector;
    const FVector Z = FVector::UpVector;
    const FLinearColor Wood(0, 0, 0, .94f);
    const FLinearColor Shadow(0, 0, 0, .36f);
    const FLinearColor Iron(.5f, 0, 0, .91f);
    const FLinearColor Bronze(1, 0, 0, .98f);

    FLinearColor Rubbed(FLinearColor Surface)
    {
        Surface.G = .82f;
        return Surface;
    }

    struct FWriter
    {
        FMesh& Mesh;
        FRandomStream& Wear;
        bool bValid = true;

        // Supply an outward direction independently of point order, including for mirrored hardware.
        template<int32 N>
        void Face(const FVector (&Points)[N], FVector Outward, FLinearColor Surface)
        {
            const int32 First = Mesh.Positions.Num();
            FVector Normal;
            for (int32 I = 2; I < N; ++I)
            {
                const FVector Cross = FVector::CrossProduct(Points[I] - Points[0], Points[I - 1] - Points[0]);
                const bool bReverse = (Cross | Outward) < 0;
                const FVector Unit = (bReverse ? -Cross : Cross).GetSafeNormal();
                if (I == 2)
                {
                    Normal = Unit;
                }
                if ((Normal | Unit) < .99999 || (Unit | Outward) < .00001)
                {
                    bValid = false;
                    return;
                }
                Mesh.Indices.Append({First, First + (bReverse ? I : I - 1), First + (bReverse ? I - 1 : I)});
            }
            const FVector Grain = FMath::Abs(Normal.Y) > .7 ? X : Y;
            const FVector Across = FVector::CrossProduct(Normal, Grain).GetSafeNormal();
            for (const FVector& Point : Points)
            {
                Mesh.Positions.Add(Point);
                Mesh.Normals.Add(Normal);
                Mesh.UVs.Emplace(Point | Grain, Point | Across);
                Mesh.LidCoords.Emplace(Point.X, Point.Y);
                Mesh.Colors.Add(Surface);
            }
        }

        // A timber or plate with a flat back and a chamfer surrounding the exposed face.
        void Plate(FVector Centre, FVector HalfLength, FVector HalfWidth, FVector Rise,
            FLinearColor Surface, double Bevel = .65)
        {
            const double Cut = FMath::Min(Bevel, .45 * FMath::Min3(HalfLength.Size(), HalfWidth.Size(), Rise.Size()));
            const FVector A = HalfLength - HalfLength.GetSafeNormal() * Cut;
            const FVector B = HalfWidth - HalfWidth.GetSafeNormal() * Cut;
            const FVector Base[] = {Centre - HalfLength - HalfWidth, Centre + HalfLength - HalfWidth,
                Centre + HalfLength + HalfWidth, Centre - HalfLength + HalfWidth};
            const FVector Top = Centre + Rise;
            const FVector Cap[] = {Top - A - B, Top + A - B, Top + A + B, Top - A + B};
            Face(Base, -Rise, Surface);
            Face(Cap, Rise, Surface);
            const FVector Shoulder = Rise - Rise.GetSafeNormal() * Cut;
            for (int32 I = 0; I < 4; ++I)
            {
                const int32 J = (I + 1) % 4;
                const FVector Side = (Base[I] + Base[J]) * .5 - Centre;
                Face<4>({Base[I], Base[J], Base[J] + Shoulder, Base[I] + Shoulder}, Side, Surface);
                Face<4>({Base[I] + Shoulder, Base[J] + Shoulder, Cap[J], Cap[I]}, Side + Rise, Rubbed(Surface));
            }
        }

        void Bar(FVector Start, FVector End, FVector Rise, double Width, FLinearColor Surface)
        {
            const FVector Side = FVector::CrossProduct(End - Start, Rise).GetSafeNormal();
            Plate((Start + End) * .5, (End - Start) * .5, Side * (.5 * Width), Rise, Surface);
        }

        int32 CurvedVertex(FVector Point, FVector Normal, FVector2D UV, FLinearColor Surface)
        {
            Mesh.Normals.Add(Normal);
            Mesh.UVs.Add(UV);
            Mesh.LidCoords.Emplace(Point.X, Point.Y);
            Mesh.Colors.Add(Surface);
            return Mesh.Positions.Add(Point);
        }

        void CurvedTriangle(int32 A, int32 B, int32 C)
        {
            const FVector Normal = FVector::CrossProduct(Mesh.Positions[C] - Mesh.Positions[A],
                Mesh.Positions[B] - Mesh.Positions[A]).GetSafeNormal();
            const bool bReverse = (Normal | Mesh.Normals[A]) < 0;
            const FVector Outside = bReverse ? -Normal : Normal;
            if ((Outside | Mesh.Normals[A]) < .8 || (Outside | Mesh.Normals[B]) < .8 || (Outside | Mesh.Normals[C]) < .8)
            {
                bValid = false;
                return;
            }
            Mesh.Indices.Append({A, bReverse ? C : B, bReverse ? B : C});
        }

        void CurvedQuad(int32 A, int32 B, int32 C, int32 D)
        {
            CurvedTriangle(A, B, C);
            CurvedTriangle(A, C, D);
        }

        void Grip(double Sign)
        {
            // Quarter circles with tangent straight runs. Both ends terminate inside the mounts.
            constexpr int32 BendSteps = 5;
            constexpr int32 Sides = 8;
            constexpr double Radius = 2;
            int32 Previous = INDEX_NONE;
            const auto Section = [&](double CentreX, double CentreZ, FVector Out)
            {
                const int32 First = Mesh.Positions.Num();
                for (int32 J = 0; J < Sides; ++J)
                {
                    const double Angle = J * 2 * UE_DOUBLE_PI / Sides;
                    const FVector Normal = Out * FMath::Cos(Angle) + Y * FMath::Sin(Angle);
                    const FVector P = FVector(CentreX, Sign * 47.8, CentreZ) + Radius * Normal;
                    CurvedVertex(P, Normal, {P.X, P.Z}, FLinearColor(1, .42f, 0, .98f));
                }
                if (Previous != INDEX_NONE)
                {
                    for (int32 J = 0; J < Sides; ++J)
                    {
                        const int32 K = (J + 1) % Sides;
                        CurvedQuad(Previous + J, Previous + K, First + K, First + J);
                    }
                }
                Previous = First;
            };
            Section(-13, 30, -X);
            for (double Side : {-1., 1.})
            {
                for (int32 I = 0; I <= BendSteps; ++I)
                {
                    const double Angle = (Side < 0 ? I : BendSteps - I) * UE_DOUBLE_PI / (2 * BendSteps);
                    const FVector Out(Side * FMath::Cos(Angle), 0, -FMath::Sin(Angle));
                    Section(Side * 5 + 8 * Out.X, 27 + 8 * Out.Z, Out);
                }
            }
            Section(13, 30, X);
        }

        void Boss(FVector Base, FVector Rise, double Radius, int32 Sides = 7, double CapScale = .64)
        {
            const FVector Axis = Rise.GetSafeNormal();
            const FVector U = FVector::CrossProduct(Axis, FMath::Abs(Axis.Z) < .85 ? Z : X).GetSafeNormal();
            const FVector V = FVector::CrossProduct(Axis, U);
            const bool bRound = Sides >= 7;
            const int32 First = Mesh.Positions.Num();
            if (bRound)
            {
                // The normal of a truncated cone includes its axial slope. Keep cap edges sharp.
                const double Slope = Radius * (1 - CapScale) / Rise.Size();
                for (int32 I = 0; I < Sides; ++I)
                {
                    const double Angle = I * (2 * UE_DOUBLE_PI / Sides);
                    const FVector Radial = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
                    const FVector Normal = (Radial + Axis * Slope).GetSafeNormal();
                    const FVector A = Base + Radial * Radius;
                    const FVector B = Base + Rise + Radial * (Radius * CapScale);
                    for (const FVector& P : {A, B})
                    {
                        const FVector2D UV = CapScale == 1 ? FVector2D(P.Y, P.Z) : FVector2D(P | U, P | V);
                        CurvedVertex(P, Normal, UV, Rubbed(Bronze));
                    }
                }
            }
            FVector Previous = U * Radius;
            for (int32 I = 1; I <= Sides; ++I)
            {
                if (bRound)
                {
                    const int32 Start = First + (I - 1) * 2;
                    const int32 End = First + (I % Sides) * 2;
                    CurvedQuad(Start, End, End + 1, Start + 1);
                    Face<3>({Mesh.Positions[Start + 1], Mesh.Positions[End + 1], Base + Rise}, Rise, Bronze);
                    if (CapScale == 1 || Radius >= 10)
                    {
                        Face<3>({Base, Mesh.Positions[Start], Mesh.Positions[End]}, -Rise, Bronze);
                    }
                }
                else
                {
                    const double Angle = I * (2 * UE_DOUBLE_PI / Sides);
                    const FVector Next = I == Sides ? U * Radius : (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * Radius;
                    const FVector A = Base + Rise + Previous * CapScale;
                    const FVector B = Base + Rise + Next * CapScale;
                    Face<4>({Base + Previous, Base + Next, B, A}, Previous + Next, Rubbed(Bronze));
                    Face<3>({A, B, Base + Rise}, Rise, Bronze);
                    Previous = Next;
                }
            }
        }

        // The middle station cuts a wedge out of the lip. Split the bevel into triangles
        // because the damage changes the slope along the board.
        void Board(FVector Centre, FVector Along, FVector Outside, double HalfSpan, double Height, double Thickness,
            double Flare = 0)
        {
            const double Nick = Wear.FRandRange(-.68f, .68f) * HalfSpan;
            const double Width = Wear.FRandRange(1.7f, 4.f);
            const double Depth = Wear.FRandRange(.65f, 2.4f);
            const double Bevel = Wear.FRandRange(.45f, .9f);
            const double Stations[] = {-HalfSpan, Nick - Width, Nick, Nick + Width, HalfSpan};
            FLinearColor Surface = Wood;
            Surface.A = Wear.FRandRange(.80f, 1.f);
            const FVector Inner = Centre - Outside * Thickness;
            const FVector Up = Z + Outside * (Flare / Height);
            const FVector Top = Centre + Up * Height;
            const FVector Lip = Top - Outside * Bevel;
            const FVector End = Along * HalfSpan;
            Face<4>({Inner - End, Inner + End, Inner + End + Up * Height, Inner - End + Up * Height}, -Outside, Shadow);
            Face<4>({Inner - End, Inner + End, Centre + End, Centre - End}, -Z, Surface);
            Face<4>({Lip - End, Lip + End, Inner + End + Up * Height, Inner - End + Up * Height}, Z, Surface);
            for (int32 I = 0; I < 4; ++I)
            {
                const FVector A = Along * Stations[I];
                const FVector B = Along * Stations[I + 1];
                const FVector Left = Top + A - Up * (Bevel + (I == 2 ? Depth : 0));
                const FVector Right = Top + B - Up * (Bevel + (I == 1 ? Depth : 0));
                Face<4>({Centre + A, Centre + B, Right, Left}, Outside, Surface);
                Face<3>({Left, Right, Lip + B}, Outside + Z, Rubbed(Surface));
                Face<3>({Left, Lip + B, Lip + A}, Outside + Z, Rubbed(Surface));
            }
            for (double Sign : {-1., 1.})
            {
                const FVector E = End * Sign;
                Face<5>({Centre + E, Top + E - Up * Bevel, Lip + E, Inner + E + Up * Height, Inner + E},
                    E, Surface);
            }
        }
    };

    void BuildCase(FWriter& W, EStyle Style)
    {
        const bool bCoffer = Style == EStyle::TrapTrial;
        const double Footprint = bCoffer ? 19 : 28;
        W.Plate({0, 0, .35}, X * Footprint, Y * 45, Z * 4.25, Shadow);
        for (double Sign : {-1., 1.})
        {
            for (int32 Row = 0; Row < 3; ++Row)
            {
                const double Bottom = 4.5 + 12.5 * Row;
                constexpr double CofferDepth[] = {19, 24.5, 27.25, 28};
                const double Outside = bCoffer ? CofferDepth[Row] : 28;
                const double Flare = bCoffer ? CofferDepth[Row + 1] - Outside : 0;
                W.Board({Sign * Outside, 0, Bottom}, Y, X * Sign, 45, 12.5, 5, Flare);
                if (bCoffer)
                {
                    const double Base = Outside - 5;
                    const double Top = Base + Flare;
                    const FVector A(0, Sign * 45, Bottom);
                    const FVector B = A + Z * 12.5;
                    const FVector Inset = -Sign * Y * 5;
                    W.Face<4>({A - X * Base, A + X * Base, B + X * Top, B - X * Top}, Y * Sign, Wood);
                    W.Face<4>({A + Inset - X * Base, A + Inset + X * Base, B + Inset + X * Top,
                        B + Inset - X * Top}, Inset, Shadow);
                    if (Row == 2)
                    {
                        W.Face<4>({B - X * Top, B + X * Top, B + Inset + X * Top, B + Inset - X * Top}, Z, Wood);
                    }
                }
                else
                {
                    W.Board({0, Sign * 45, Bottom}, X, Y * Sign, Outside - 5, 12.5, 5);
                }
            }
            // Both knuckles share the actor's actual rotation axis. The fixed leaf reaches the rear wall.
            W.Plate({-27.5, Sign * 26, 36.5}, Y * 5, Z * 5, -X * 5, Bronze);
            W.Boss({-32.5, Sign * 26 - 6, 42}, Y * 12, 3, 12, 1);
            if (Style == EStyle::Expedition)
            {
                const FVector Out = Y * Sign;
                for (double End : {-1., 1.})
                {
                    W.Plate({End * 13, Sign * 44.8, 29}, X * 4, Z * 4, Out * 5.15, Bronze);
                }
                W.Grip(Sign);
            }
            for (double Side : {-1., 1.})
            {
                const FVector Out = X * Sign;
                const double PostY = Side * 41;
                if (!bCoffer)
                {
                    const bool bGilded = Style == EStyle::Final;
                    W.Plate({Sign * 24.9, PostY, 24.5}, Y * 5.5, Z * 17.45, Out * 5.3, bGilded ? Bronze : Wood);
                    if (bGilded || Style == EStyle::Puzzle)
                    {
                        W.Plate({Sign * 22, PostY, 38.5}, Y * 7.5, Z * 3.5, Out * 9.5, Bronze, 1);
                    }
                }
                const double ShoeX = bCoffer ? 17 : 23;
                const double ShoeDepth = bCoffer ? 6 : 7.5;
                W.Plate({Sign * ShoeX, PostY, 5.5}, Y * 7.8, Z * 5.5, Out * ShoeDepth, Bronze, 1.2);
                W.Boss({Sign * (ShoeX + ShoeDepth - .1), PostY, 5.5}, Out * 1.65, 2.25);
                if (Style == EStyle::Expedition)
                {
                    W.Plate({Sign * 27.8, Side * 32, 22}, Y * 4.6, Z * 19.9, Out * 2.8, Bronze);
                    for (double Height : {10., 34.})
                    {
                        W.Boss({Sign * 30.45, Side * 32, Height}, Out * 1.7, 2.15);
                    }
                }
            }

            if (Style == EStyle::Sealed)
            {
                W.Bar({27.9, Sign * 38, 6}, {27.9, Sign * 11, 25}, X * 2.9, 10, Iron);
                W.Bar({27.85, Sign * 12, 24}, {27.85, Sign * 3, 33}, X * .6, 10, Iron);
            }

            // Inlaid nails form either a kite or a square on the two side panels.
            const double Tilt = W.Wear.RandRange(0, 1) ? 0 : UE_DOUBLE_PI * .25;
            const double CentreZ = Style == EStyle::Expedition ? 11 : 24;
            const double Radius = W.Wear.FRandRange(3.2f, 4.3f);
            for (int32 I = 0; I < 4; ++I)
            {
                const double Angle = Tilt + I * UE_DOUBLE_PI * .5;
                W.Boss({Radius * FMath::Cos(Angle), 44.7 * Sign, CentreZ + Radius * FMath::Sin(Angle)},
                    Y * Sign * 1.15, 1.45, 4);
            }
        }
    }

    using FProfile = TArray<FVector2D, TInlineAllocator<14>>;

    FProfile Roof(EStyle Style)
    {
        switch (Style)
        {
        case EStyle::Supply:
            return {{4, 0}, {4, 6}, {7, 14}, {13, 20}, {22, 24}, {32.5, 25.5}, {43, 24}, {52, 20},
                {58, 14}, {61, 6}, {61, 0}};
        case EStyle::Expedition:
            return {{4, 0}, {4, 7}, {9, 12}, {21, 12}, {33, 12}, {45, 12}, {56, 12}, {61, 7}, {61, 0}};
        case EStyle::Final:
            return {{4, 0}, {5, 10}, {9, 20}, {15, 28}, {23, 35}, {32.5, 41}, {42, 35}, {50, 28},
                {56, 20}, {60, 10}, {61, 0}};
        case EStyle::Sealed:
            return {{4, 0}, {4, 10}, {11, 17}, {25, 17}, {40, 17}, {54, 17}, {61, 10}, {61, 0}};
        case EStyle::Puzzle:
            return {{4, 0}, {4, 7}, {15, 7}, {32.5, 7}, {50, 7}, {61, 7}, {61, 0}};
        default:
            return {{6, 0}, {7, 8}, {11, 16}, {17, 22}, {24, 26}, {32.5, 27.5}, {41, 26}, {48, 22},
                {54, 16}, {58, 8}, {59, 0}};
        }
    }

    FVector OnProfile(FVector2D Point, double Across)
    {
        return {Point.X, Across, Point.Y};
    }

    void BuildRoof(FWriter& W, const FProfile& Profile, EStyle Style)
    {
        const bool bPaint = Style == EStyle::Supply || Style == EStyle::Expedition || Style == EStyle::TrapTrial;
        const double HalfWidth = 45;
        for (int32 I = 1; I < Profile.Num(); ++I)
        {
            const FVector A = OnProfile(Profile[I - 1], 0);
            const FVector B = OnProfile(Profile[I], 0);
            const FVector Along = (B - A).GetSafeNormal();
            const FVector Normal = FVector::CrossProduct(Along, Y);
            const FVector Left = A + Along * .48 + Normal * .51;
            const FVector Right = B - Along * .48 + Normal * .51;
            const FVector End = Y * HalfWidth;
            FLinearColor Surface = Wood;
            Surface.A = W.Wear.FRandRange(.82f, 1.f);
            Surface.B = bPaint && Normal.Z > .2 ? 1.f : 0.f;
            W.Face<4>({Left - End, Left + End, Right + End, Right - End}, Normal, Surface);
            W.Face<4>({A - End, A + End, Left + End, Left - End}, Normal - Along, Rubbed(Surface));
            W.Face<4>({B - End, B + End, Right + End, Right - End}, Normal + Along, Rubbed(Surface));
            for (double Sign : {-1., 1.})
            {
                const FVector Edge = End * Sign;
                W.Face<4>({A + Edge, Left + Edge, Right + Edge, B + Edge}, Edge, Wood);
                W.Face<3>({A + Edge, B + Edge, FVector(32.5, Edge.Y, 3)}, Edge, Wood);
            }
        }
        const double Back = Profile[0].X;
        const double Front = Profile.Last().X;
        for (double Sign : {-1., 1.})
        {
            const double Side = Sign * HalfWidth;
            W.Face<3>({{Back, Side, 0}, {Front, Side, 0}, {32.5, Side, 3}}, Y * Sign, Wood);
            W.Plate({32.5, Sign * 42.7, 4.5}, X * ((Front - Back) * .5 - .1), Y * 2.4, -Z * 4.5, Wood);
            W.Plate({Sign > 0 ? Front - 2.25 : Back + 2.25, 0, 4.45}, X * 2.25, Y * 40.4, -Z * 4.45, Wood);
        }
        const double PinOffset = W.Wear.FRandRange(24.f, 28.f);
        for (double Sign : {-1., 1.})
        {
            // The moving leaf engages the barrel and spans the wider setback of the round coffer.
            W.Plate({(Back + 4) * .5, Sign * 26, 2.5}, X * ((Back + 2) * .5), Y * 4.35, -Z * 2.35, Bronze);
            W.Plate({Back + 7, Sign * 26, 4.5}, X * 4.5, Y * 4.35, -Z * 1.65, Bronze);
            W.Boss({Back + 8, Sign * PinOffset, 3.05}, -Z * 1.4, 1.75, 5);
        }
        const double Step = (Front - Back - 8) * .25;
        for (int32 I = 0; I < 4; ++I)
        {
            W.Plate({Back + 4 + Step * (I + .5), 0, 5.6}, X * (.5 * Step), Y * 40.7, -Z * 1.4, Shadow);
        }
    }

    // Miter the two ends of each strap segment against its neighbours, including the ridge.
    void Hoop(FWriter& W, const FProfile& Path, double Across, double HalfWidth, EStyle Style)
    {
        const bool bTeeth = Style == EStyle::TrapTrial;
        const FLinearColor Surface = bTeeth ? Iron : Bronze;
        const double Height = bTeeth ? 2 : 2.45;
        FVector Previous[6];
        int32 PreviousStrip[3] = {};
        double Distance = 0;
        for (int32 I = 0; I < Path.Num(); ++I)
        {
            const FVector P = OnProfile(Path[I], Across);
            const FVector Prev = OnProfile(Path[FMath::Max(0, I - 1)], Across);
            const FVector Next = OnProfile(Path[FMath::Min(Path.Num() - 1, I + 1)], Across);
            const FVector Incoming = FVector::CrossProduct((P - Prev).GetSafeNormal(), Y);
            const FVector Outgoing = FVector::CrossProduct((Next - P).GetSafeNormal(), Y);
            const FVector Miter = (Incoming + Outgoing) / (1 + (Incoming | Outgoing));
            const FVector Outer = P + Height * Miter;
            const FVector Shoulder = Outer - .52 * Miter;
            const FVector Edge = Y * HalfWidth;
            const FVector TopEdge = Y * (HalfWidth - .62);
            const FVector Ring[] = {P - Edge, Shoulder - Edge, Outer - TopEdge, Outer + TopEdge, Shoulder + Edge, P + Edge};
            Distance += (P - Prev).Size();
            const bool bRidge = Style == EStyle::Final && I == Path.Num() / 2;
            // The broad crown and two edge bevels have separate normals but continuous metric UVs.
            const auto AddStrip = [&](int32 J, FVector CrownNormal)
            {
                const FVector Direction = J == 2 ? CrownNormal :
                    (CrownNormal * .62 + Y * (J == 1 ? -.52 : .52)).GetSafeNormal();
                const FLinearColor Finish = J == 2 ? Surface : Rubbed(Surface);
                const int32 First = W.CurvedVertex(Ring[J], Direction, {Ring[J].Y, Distance}, Finish);
                W.CurvedVertex(Ring[J + 1], Direction, {Ring[J + 1].Y, Distance}, Finish);
                return First;
            };
            if (Style != EStyle::Expedition)
            {
                for (int32 J = 1; J <= 3; ++J)
                {
                    const int32 Current = AddStrip(J, bRidge ? Incoming : Miter.GetSafeNormal());
                    if (I > 0)
                    {
                        const int32 Start = PreviousStrip[J - 1];
                        W.CurvedQuad(Start, Start + 1, Current + 1, Current);
                    }
                    PreviousStrip[J - 1] = bRidge ? AddStrip(J, Outgoing) : Current;
                }
            }
            if (I == 0 || I == Path.Num() - 1)
            {
                W.Face(Ring, I == 0 ? P - Next : P - Prev, Surface);
            }
            if (I > 0)
            {
                const FVector Directions[] = {-Y, -Y + Incoming, Incoming, Y + Incoming, Y, -Incoming};
                for (int32 J = 0; J < 6; ++J)
                {
                    if (Style != EStyle::Expedition && J >= 1 && J <= 3)
                    {
                        continue;
                    }
                    const int32 K = (J + 1) % 6;
                    W.Face<4>({Previous[J], Previous[K], Ring[K], Ring[J]}, Directions[J],
                        J == 1 || J == 3 ? Rubbed(Surface) : Surface);
                }
                if (bTeeth && I % 2 == 1)
                {
                    W.Plate((Prev + P) * .5 + Incoming * 1.8, (P - Prev) * .31, Edge * 1.06, Incoming * 1.35, Bronze);
                }
            }
            for (int32 J = 0; J < 6; ++J)
            {
                Previous[J] = Ring[J];
            }
        }
    }

    void PointedArch(FWriter& W, double Sign, double Height)
    {
        // Two quadratic shoulders meet at a hard miter. Embed the back in the wooden end panel.
        constexpr int32 Steps = 6;
        const FVector Out = Sign * Y;
        const double Depth = Height == 0 ? 2.5 : 1.75;
        for (double Side : {-1., 1.})
        {
            const FVector Foot(32.5 + Side * (Height == 0 ? 26. : 24.5), Sign * 44.9, 2 + Height);
            const FVector Control(32.5 + Side * (Height == 0 ? 22. : 20.5), Sign * 44.9, 16 + Height);
            const FVector Peak(32.5, Sign * 44.9, 28 + Height);
            int32 Previous[3] = {};
            for (int32 I = 0; I <= Steps; ++I)
            {
                const double T = static_cast<double>(I) / Steps;
                const FVector A = FMath::Lerp(Foot, Control, T);
                const FVector B = FMath::Lerp(Control, Peak, T);
                const FVector Centre = FMath::Lerp(A, B, T);
                const FVector Tangent = (B - A).GetSafeNormal();
                const FVector Radial = FVector::CrossProduct(Tangent, Y) * -Side;
                const FVector Offset = I == Steps ? Z / Radial.Z : Radial;
                const FVector Ring[] = {Centre - Offset * 1.85, Centre - Offset * 1.18 + Out * Depth,
                    Centre + Offset * 1.18 + Out * Depth, Centre + Offset * 1.85};
                if (I == 0)
                {
                    W.Face(Ring, -Tangent, Bronze);
                }
                for (int32 J = 0; J < 3; ++J)
                {
                    const FVector Normal = (Out * .67 + Radial * (Depth * (J - 1))).GetSafeNormal();
                    const FLinearColor Surface = J == 1 ? Bronze : Rubbed(Bronze);
                    const int32 Current = W.CurvedVertex(Ring[J], Normal, {Ring[J].X, Ring[J].Z}, Surface);
                    W.CurvedVertex(Ring[J + 1], Normal, {Ring[J + 1].X, Ring[J + 1].Z}, Surface);
                    if (I > 0)
                    {
                        W.CurvedQuad(Previous[J], Previous[J] + 1, Current + 1, Current);
                    }
                    Previous[J] = Current;
                }
            }
        }
    }

    void AddSpiral(FWriter& W, FVector Centre, FVector Right, FVector Up, FVector Rise)
    {
        const FVector2D Turns[] = {{-1, -1}, {-1, 1}, {1, 1}, {1, -.92}, {-.34, -.92},
            {-.34, .31}, {.36, .31}, {.36, -.22}};
        const auto Point = [&](FVector2D UV) { return Centre + Right * UV.X + Up * UV.Y; };
        for (int32 I = 1; I < UE_ARRAY_COUNT(Turns); ++I)
        {
            const FVector A = Point(Turns[I - 1]);
            const FVector B = Point(Turns[I]);
            const double Width = Up.Size() * .37;
            const FVector Extension = (B - A).GetSafeNormal() * (Width * .5);
            W.Bar(A - Extension, B + Extension, Rise * (I % 2 ? 1. : .95), Width, Bronze);
        }
    }

    void AddLatch(FWriter& W, EStyle Style)
    {
        if (Style == EStyle::Sealed)
        {
            W.Boss({61, 0, 1}, X * 2.3, 15, 32, .9);
            W.Plate({63.15, 0, 1}, {0, 4.65, 4.65}, {0, -4.65, 4.65}, X * .85, Iron);
            for (double Sign : {-1., 1.})
            {
                W.Boss({63.16, Sign * 11.6, 1}, X * 1.6, 1.85);
                W.Boss({63.16, 0, Sign * 11.6 + 1}, X * 1.6, 1.85);
                W.Plate({63.9, Sign * 3.2, 1}, Y * .85, Z * 4.4, X * .8, Bronze);
            }
            W.Plate({63.9, 0, 1}, Y * .85, Z * 7, X * .8, Bronze);
            return;
        }
        if (Style == EStyle::Final)
        {
            const FVector Centre(61, 0, 3);
            W.Plate(Centre, {0, 6, 10}, {0, -6, 10}, X * 1.6, Iron);
            const FVector Shoulders[] = {{62.45, 0, 20}, {62.45, 10, 3}, {62.45, 0, -14}, {62.45, -10, 3}};
            for (int32 I = 0; I < 4; ++I)
            {
                W.Face<3>({Shoulders[I], Shoulders[(I + 1) % 4], {65, 0, 3}}, X, I % 2 ? Bronze : Rubbed(Bronze));
            }
            return;
        }
        if (Style == EStyle::TrapTrial)
        {
            W.Plate({58.5, 0, 3.2}, Y * 10, Z * 3, X * 3, Iron);
        }
        W.Boss({62.2, -10, 2.9}, Y * 20, 2.3, 12, 1);
        if (Style == EStyle::Puzzle)
        {
            W.Plate({61.1, 0, -9}, Y * 12, Z * 11, X * 2.2, Iron);
            AddSpiral(W, {63.2, 0, -9}, Y * 8.6, Z * 8, X * 1.25);
        }
        else
        {
            W.Plate({61.1, 0, -5.8}, Y * 13, Z * 6.8, X * 2.15, Bronze, 1.2);
            if (Style == EStyle::TrapTrial)
            {
                for (double Sign : {-1., 1.})
                {
                    W.Boss({63.1, Sign * 6.3, -5.8}, X * 1.85, 2.45);
                }
            }
            else
            {
                W.Plate({63.15, 0, -5.8}, {0, 2.8, 2.8}, {0, -2.8, 2.8}, X * .85, Iron);
                W.Plate({63.9, 0, -5.8}, {0, 1.95, 1.95}, {0, -1.95, 1.95}, X, Bronze);
                for (double Sign : {-1., 1.})
                {
                    for (double Tip : {-1., 1.})
                    {
                        W.Bar({63.2, Sign * 9.5, -5.8}, {63.2, Sign * 6, -5.8 + Tip * 3.65}, X * .56, 1.2, Iron);
                    }
                }
            }
        }
    }

    void BuildFittings(FWriter& Case, FWriter& Lid, EStyle Style, const FProfile& Profile)
    {
        if (Style == EStyle::Puzzle)
        {
            Lid.Plate({32.5, 0, 7.15}, X * 25, Y * 39, Z * 7, Wood, 1.35);
            Lid.Plate({32.5, 0, 14}, X * 21, Y * 33, Z * 5, Wood, 1.15);
            AddSpiral(Lid, {32.5, 0, 18.85}, Y * 24, -X * 16, Z * 2.25);
        }
        if (Style == EStyle::Final)
        {
            Lid.Plate({32.5, 0, 38.5}, X * 3.5, Y * 46, Z * 5.2, Bronze, 1.1);
        }
        for (double Sign : {-1., 1.})
        {
            switch (Style)
            {
            case EStyle::Final:
                Hoop(Lid, Profile, Sign * 42.8, 5, Style);
                for (double Height : {0., 8.})
                {
                    PointedArch(Lid, Sign, Height);
                }
                Lid.Bar({60.4, Sign * 9, 3.6}, {60.4, Sign * 47, 3.6}, X * 2.7, 7, Bronze);
                for (double Offset : {17., 30., 42.})
                {
                    Lid.Boss({62.95, Sign * Offset, 3.6}, X * 1.7, 2.05);
                }
                Lid.Bar({60, Sign * 16, 4}, {57.6, Sign * 11, 15}, FVector(2.2, 0, .48), 4, Bronze);
                Lid.Bar({57.6, Sign * 11, 15}, {52.6, 0, 25}, FVector(2.4, 0, 1.2), 4, Bronze);
                break;
            case EStyle::Puzzle:
                Lid.Plate({32.5, Sign * 40, 6.8}, X * 27.5, Y * 5, Z * 3, Bronze);
                Lid.Plate({32.5, Sign * 34, 13.9}, X * 23, Y * 4, Z * 2.75, Bronze);
                break;
            case EStyle::Sealed:
                Lid.Bar({10, Sign * 37, 17.25}, {54, Sign * 5, 17.25}, Z * 2.55, 11, Iron);
                Lid.Bar({53.5, Sign * 5, 18.6}, {62, Sign * 2, 10.1}, FVector(1.45, 0, 1.45), 10, Iron);
                Lid.Boss({15, Sign * 33, 19.65}, Z * 2.05, 3.4);
                break;
            case EStyle::TrapTrial:
                Hoop(Lid, Profile, Sign * 43, 4.2, Style);
                Hoop(Case, {{27.7, 41.8}, {27, 30}, {24.4, 17}, {19, 7}, {0, 3}, {-19, 7},
                    {-24.4, 17}, {-27, 30}, {-27.7, 41.8}}, Sign * 43, 4.2, Style);
                break;
            default:
                Hoop(Lid, Profile, Sign * 32, 4.75, Style);
                Lid.Boss({63.1, Sign * 32, 3.5}, X * 1.8, 2.25);
                break;
            }
        }
        AddLatch(Lid, Style);
    }
}

bool TryBuildChest(EGirlSaviorChestStyle Style, uint32 Seed, FMesh& Body, FMesh& Lid)
{
    if (Style > EStyle::TrapTrial || &Body == &Lid)
    {
        return false;
    }
    FRandomStream Wear(static_cast<int32>(Seed));
    FMesh NewBody;
    FMesh NewLid;
    FWriter CaseWriter{NewBody, Wear};
    FWriter LidWriter{NewLid, Wear};
    const FProfile Profile = Roof(Style);
    BuildCase(CaseWriter, Style);
    BuildRoof(LidWriter, Profile, Style);
    BuildFittings(CaseWriter, LidWriter, Style, Profile);
    if (!CaseWriter.bValid || !LidWriter.bValid || NewBody.Indices.Num() + NewLid.Indices.Num() > 9000)
    {
        return false;
    }
    Body = MoveTemp(NewBody);
    Lid = MoveTemp(NewLid);
    return true;
}
}
