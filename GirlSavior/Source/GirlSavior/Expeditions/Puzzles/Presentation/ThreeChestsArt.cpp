#include "Expeditions/Puzzles/Presentation/ThreeChestsArt.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"

namespace GirlSavior::PuzzleArt
{
namespace ThreeChestsDetail
{
    const FVector X = FVector::ForwardVector;
    const FVector Y = FVector::RightVector;
    const FVector Z = FVector::UpVector;

    FLinearColor Tint(FLinearColor Surface, float Light)
    {
        return {Surface.R * Light, Surface.G * Light, Surface.B * Light, Surface.A};
    }

    void Quad(FMesh& Mesh, FVector A, FVector B, FVector C, FVector D, FVector Out, FLinearColor Surface)
    {
        Mesh.Triangle(A,B,C,Out,Surface);
        Mesh.Triangle(A,C,D,Out,Surface);
    }

    // Cut the top of each exposed stone edge back and down at a seeded point.
    void AddCoping(FMesh& Mesh, FVector Centre, FVector Out, double HalfWidth, FRandomStream& Wear)
    {
        const FVector Across = Z ^ Out;
        const double Nick = Wear.FRandRange(-.55f,.55f) * HalfWidth;
        const double Depth = Wear.FRandRange(1.3f,2.7f);
        const FLinearColor Face = Tint(Stone,Wear.FRandRange(.88f,1.14f));
        const double Stops[] = {-HalfWidth, Nick-4, Nick, Nick+4, HalfWidth};
        const auto Edge = [&](int32 Index, double Inset, double Height)
        {
            return Centre + Across*Stops[Index] - Out*Inset + Z*Height;
        };
        const auto Rim = [&](int32 Index) { return Edge(Index,Index == 2 ? Depth+1 : 1,5); };
        const auto Brow = [&](int32 Index) { return Edge(Index,0,Index == 2 ? 4-Depth : 4); };
        for (int32 I = 0; I < 4; ++I)
        {
            Quad(Mesh,Edge(I,0,0),Edge(I+1,0,0),Brow(I+1),Brow(I),Out,Face);
            Quad(Mesh,Brow(I),Brow(I+1),Rim(I+1),Rim(I),Out+Z,Tint(Face,1.35f));
            Quad(Mesh,Rim(I),Rim(I+1),Edge(I+1,12,5),Edge(I,12,5),Z,Face);
        }
        for (int32 End : {0,4})
        {
            const FVector Side = End == 0 ? -Across : Across;
            Quad(Mesh,Edge(End,0,0),Brow(End),Rim(End),Edge(End,12,5),Side,Face);
            Mesh.Triangle(Edge(End,0,0),Edge(End,12,5),Edge(End,12,0),Side,Face);
        }
        Quad(Mesh,Edge(0,0,0),Edge(4,0,0),Edge(4,12,0),Edge(0,12,0),-Z,DarkStone);
    }

    void AddArchStone(FMesh& Mesh, int32 Index, FRandomStream& Wear)
    {
        constexpr int32 Count = 13;
        const bool bKey = Index == Count/2;
        const double Start = UE_DOUBLE_PI * Index / Count + .003;
        const double End = UE_DOUBLE_PI * (Index+1) / Count - .003;
        const double Front = bKey ? -60 : Wear.FRandRange(-66.f,-64.f);
        const double Radius = bKey ? 98 : Wear.FRandRange(91.f,94.f);
        const FLinearColor Face = Tint(Stone,Wear.FRandRange(.8f,1.12f));
        const auto Point = [](double Angle, double RadiusCm, double Xcm)
        {
            return FVector(Xcm, RadiusCm*FMath::Cos(Angle), 80+RadiusCm*FMath::Sin(Angle));
        };
        const FVector Back[] = {Point(Start,68,-153),Point(Start,Radius,-153),
            Point(End,Radius,-153),Point(End,68,-153)};
        const FVector Centre = Point((Start+End)*.5,81,Front);
        for (int32 I = 0; I < 4; ++I)
        {
            const FVector A = Back[I], B = Back[(I+1)%4];
            const FVector C = B + X*(153+Front-1.6), D = A + X*(153+Front-1.6);
            const FVector E = FMath::Lerp(C+X*1.6,Centre,.12), F = FMath::Lerp(D+X*1.6,Centre,.12);
            const FVector Radial(0,(D.Y+C.Y)*.5-Centre.Y,(C.Z+D.Z)*.5-Centre.Z);
            Quad(Mesh,A,B,C,D,Radial, I == 3 ? Tint(Face,.57f) : Face);
            Quad(Mesh,C,D,F,E,X,Tint(Face,1.32f));
            Mesh.Triangle(F,E,Centre,X,Face);
            Mesh.Triangle(A,B,{ -153,Centre.Y,Centre.Z },-X,DarkStone);
        }
    }

    // Adjacent bands share vertices. Both copies at the UV seam have the same normal.
    template <typename TSample>
    void AddRing(FMesh& Mesh, int32 Sides, bool bFirst, double Distance, FLinearColor Surface, TSample Sample)
    {
        const int32 First = Mesh.Positions.Num();
        for (int32 I = 0; I <= Sides; ++I)
        {
            const double T = double(I)/Sides;
            FVector Position, Normal;
            Sample(I == Sides ? 0. : T*UE_DOUBLE_TWO_PI,Position,Normal);
            Mesh.Positions.Add(Position);
            Mesh.Normals.Add(Normal.GetSafeNormal());
            Mesh.Colors.Add(Surface);
            Mesh.UVs.Emplace(T*60,Distance);
            if (bFirst || !I) { continue; }
            const int32 B = First+I-1, A = B-Sides-1;
            const FVector Face = (Mesh.Positions[B]-Mesh.Positions[A]) ^ (Mesh.Positions[A+1]-Mesh.Positions[A]);
            if ((Face | Mesh.Normals[A]) > 0) { Mesh.Indices.Append({A,A+1,B,B,A+1,B+1}); }
            else { Mesh.Indices.Append({A,B,A+1,B,B+1,A+1}); }
        }
    }

    void AddLace(FMesh& Mesh, FVector Start, FVector End, double Bow)
    {
        for (int32 Step = 0; Step <= 6; ++Step)
        {
            const double T = Step/6.;
            const FVector Centre = FMath::Lerp(Start,End,T) + X*(4*T*(1-T)*Bow);
            const FVector Tangent = (End-Start + X*(4*(1-2*T)*Bow)).GetSafeNormal();
            const FVector Across = (Tangent ^ Z).GetSafeNormal();
            AddRing(Mesh,7,Step == 0,T*15,Tint(Clay,.83f),[&](double Angle, FVector& P, FVector& N)
            {
                N = Across*FMath::Cos(Angle) + (Tangent ^ Across)*FMath::Sin(Angle);
                P = Centre + N*.58;
            });
        }
    }
}

void BuildChestPlinth(FMesh& Mesh, uint32 Seed)
{
    using namespace ThreeChestsDetail;
    FRandomStream Wear(Seed);
    Mesh.Box({0,0,2.5},{120,150,5},Stone,1.1);
    Mesh.Box({0,0,10},{112,141,12},Tint(Stone,.53f),.8);
    Mesh.Box({0,0,17},{96,126,6},Stone,0);
    for (double Side : {-1.,1.})
    {
        for (double Other : {-1.,1.})
        {
            Mesh.Box({Side*53,Other*68,10},{13,13,11},Stone,1.1);
            AddCoping(Mesh,{60*Side,37.5*Other,15},X*Side,37.45,Wear);
            AddCoping(Mesh,{24*Other,75*Side,15},Y*Side,23.95,Wear);
        }
        for (int32 Slot = -2; Slot <= 2; ++Slot)
        {
            const FVector Centre(57.2*Side,Slot*24,9.9);
            const FLinearColor Relief = Tint(Stone,Wear.FRandRange(1.f,1.19f));
            for (double Sign : {-1.,1.})
            {
                if (Slot % 2)
                {
                    Mesh.Box(Centre+Y*(Sign*4),{3.6,2.3,9},Relief,.38);
                    Mesh.Box(Centre+Z*(Sign*3.5),{3.6,6,2},Relief,.38);
                }
                else
                {
                    Mesh.Bar(Centre+Y*(Sign*9)-Z*3.6,Centre+Z*3.6,3.8,2.6,Relief);
                }
            }
        }
    }
}

void BuildRewardNiche(FMesh& Mesh, uint32 Seed)
{
    using namespace ThreeChestsDetail;
    FRandomStream Wear(Seed);
    Mesh.Box({-156,0,40},{8,144,80},DarkStone,0);
    for (int32 I = 0; I < 13; ++I)
    {
        AddArchStone(Mesh,I,Wear);
        const auto Back = [](int32 Index)
        {
            const double A = Index*UE_DOUBLE_PI/13;
            return FVector(-152,72*FMath::Cos(A),80+72*FMath::Sin(A));
        };
        const FVector A = Back(I), B = Back(I+1);
        Mesh.Triangle({-152,0,80},A,B,X,DarkStone);
        Mesh.Triangle({-160,0,80},A-X*8,B-X*8,-X,DarkStone);
        Quad(Mesh,A,B,B-X*8,A-X*8,A-FVector(-152,0,80),DarkStone);
    }
    for (double Sign : {-1.,1.})
    {
        for (int32 Course = 0; Course < 4; ++Course)
        {
            Mesh.Box({-109,Sign*81,10+20.*Course},{90,26,20},
                Tint(Stone,Wear.FRandRange(.75f,1.09f)),Wear.FRandRange(1.2f,2.3f));
        }
        for (double Height : {6.,74.})
        {
            Mesh.Box({-108,Sign*81,Height},{95,34,12},Stone,2);
            Mesh.Box({-62,Sign*81,Height},{4,32,3},Tint(Brass,.61f),.65);
        }
    }
}

void BuildChestPulse(FMesh& Mesh)
{
    const FLinearColor Gold(1.f,.57f,.17f,.5f);
    Mesh.Triangle({0,0,0},{82,-4,0},{82,4,0},FVector::UpVector,Gold);
    Mesh.Triangle({100,0,0},{82,4,0},{82,-4,0},FVector::UpVector,Gold);
}

void BuildMimicEyes(FMesh& Mesh, uint32 Seed)
{
    using namespace ThreeChestsDetail;
    const FLinearColor Iris(.98f,.58f,.18f,Ivory.A);
    const FLinearColor Pupil(.017f,.008f,.016f,Stone.A);
    const double Glance = .1 * (Seed % 15) - .7;
    Mesh.Box({18,0,44},{12,63,15},Pupil,3);
    for (double Side : {-1.,1.})
    {
        const FVector Centre(26,Side*16,47);
        const FVector Forward = (X+Z*.46).GetSafeNormal();
        const FVector Up = Forward ^ Y;
        const auto Lens = [&](FVector Origin, double Radius, double Height, FLinearColor Surface)
        {
            for (int32 I = 0; I < 16; ++I)
            {
                const auto Ray = [&](int32 Point)
                {
                    const double A = Point*UE_DOUBLE_TWO_PI/16;
                    return Y*FMath::Cos(A)+Up*FMath::Sin(A);
                };
                const FVector A = Ray(I), B = Ray(I+1);
                const FVector C = Origin+A*(Radius*.8)+Forward*(Height*.75);
                const FVector D = Origin+B*(Radius*.8)+Forward*(Height*.75);
                Quad(Mesh,Origin+A*Radius,Origin+B*Radius,D,C,A+B,Surface);
                Mesh.Triangle(C,D,Origin+Forward*Height,Forward,Surface);
            }
        };
        Lens(Centre-X*3,7,5,Pupil);
        Lens(Centre,5.7,4,Iris);
        const FVector Focus = Centre + Forward*3.1 + Y*(Glance-Side*.8);
        Lens(Focus,3.2,2,Pupil);
        Lens(Focus+Forward*1.6+Up*1.2-Y*.8,1.14,.6,Ivory);
    }
}

void BuildJunkBoot(FMesh& Mesh, uint32 Seed)
{
    using namespace ThreeChestsDetail;
    const FLinearColor Leather(.29f,.126f,.063f,Clay.A);
    const FLinearColor Sole(.079f,.039f,.028f,Stone.A);
    const FLinearColor Inside(.039f,.019f,.015f,Stone.A);
    constexpr int32 Sides = 24;
    // Each section is (centre X, length radius, width radius) at the given height.
    // The tongue retreats sharply behind the toe, then wrinkles around the ankle.
    struct FCrossSection
    {
        double Height;
        FVector Shape;
        FVector Derivative;
    };
    const FCrossSection Sections[] = {
        {0,{0,21,10},{0,0,0}}, {3,{0,22,11},{0,0,0}},
        {4,{0,21.5,10.6},{0,0,0}}, {8,{0,21,10.5},{-.15,-.15,-.04}},
        {13,{-2,18.5,10},{-1,-1,-.2}}, {18,{-8,12.5,9},{-.55,-.55,-.08}},
        {22,{-9.5,10.5,9.3},{0,0,0}}, {25,{-9,10,8.5},{0,0,0}},
        {29,{-9,10.6,9.1},{0,0,0}}, {33,{-9.5,10,8.9},{0,0,0}},
        {39,{-10,10.6,9.6},{0,0,0}}, {41,{-10,12,10.6},{0,0,0}},
        {45,{-10,11.6,10.3},{0,0,0}}};
    const auto Outline = [](FVector Shape, double Angle)
    {
        return FVector(Shape.X+Shape.Y*FMath::Cos(Angle),Shape.Z*FMath::Sin(Angle),0);
    };
    for (int32 I = 1; I < UE_ARRAY_COUNT(Sections); ++I)
    {
        const FCrossSection& A = Sections[I-1];
        const FCrossSection& B = Sections[I];
        const double Rise = B.Height-A.Height;
        const FLinearColor Skin = I == 1 ? Sole : I == 2 ? Tint(Leather,1.45f)
            : I >= 11 ? Tint(Leather,.72f) : Leather;
        for (int32 Step = I == 1 ? 0 : 1; Step <= 3; ++Step)
        {
            const double T = Step/3.;
            const FVector Shape = FMath::CubicInterp(A.Shape,A.Derivative*Rise,B.Shape,B.Derivative*Rise,T);
            const FVector Slope = FMath::CubicInterpDerivative(A.Shape,A.Derivative*Rise,B.Shape,B.Derivative*Rise,T)/Rise;
            const double Height = A.Height+T*Rise;
            AddRing(Mesh,Sides,Step == 0,Height,Skin,[&](double Angle, FVector& P, FVector& N)
            {
                P = Outline(Shape,Angle)+Z*Height;
                const FVector Circumference(-Shape.Y*FMath::Sin(Angle),Shape.Z*FMath::Cos(Angle),0);
                N = Circumference ^ (Outline(Slope,Angle)+Z);
            });
        }
    }
    for (int32 I = 0; I < Sides; ++I)
    {
        const double A = I*UE_DOUBLE_TWO_PI/Sides, B = (I+1)*UE_DOUBLE_TWO_PI/Sides;
        Mesh.Triangle({0,0,0},Outline(Sections[0].Shape,A),Outline(Sections[0].Shape,B),-Z,Sole);
        const FVector Inner(-10,9.6,8.3);
        const FVector C = Outline(Inner,A)+Z*45, D = Outline(Inner,B)+Z*45;
        const FVector Cuff = Sections[UE_ARRAY_COUNT(Sections)-1].Shape;
        Quad(Mesh,Outline(Cuff,A)+Z*45,Outline(Cuff,B)+Z*45,
            D,C,Z,Tint(Leather,1.31f));
        Quad(Mesh,C,D,D-Z*11,C-Z*11,FVector(-10,0,45)-C,Inside);
        Mesh.Triangle({-10,0,34},C-Z*11,D-Z*11,Z,Inside);
    }

    for (double Sign : {-1.,1.})
    {
        AddLace(Mesh,{8,Sign*5,14},{-.8,-Sign*5,22},1.7);
        AddLace(Mesh,{-.8,Sign*5,22},{-.5,-Sign*5,29},2.4);
        AddLace(Mesh,{-.5,Sign*5,29},{-1.6,-Sign*5,36},2.8);
        const double PatchZ = 27.5 + .4*(Seed%8);
        Mesh.Box({-10,Sign*9,PatchZ},{10,1.6,12},Tint(Leather,1.47f),.34,FRotator(-9,0,0));
        for (double Edge : {-1.,1.})
        {
            for (int32 I = -1; I <= 1; ++I)
            {
                const FVector Stitch = FRotator(-9,0,0).RotateVector({Edge*4,0,I*3.8});
                Mesh.Box(FVector(-10,Sign*9.85,PatchZ)+Stitch,{1.9,.65,.64},Brass,.1,FRotator(-9,0,0));
            }
        }
    }
}
}
