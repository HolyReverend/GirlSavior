#include "Expeditions/Puzzles/Presentation/GalleryArt.h"

namespace GirlSavior::Gallery
{
namespace Joinery
{
using namespace PuzzleArt;

const FVector Front(-1,0,0), Right(0,1,0), Up(0,0,1);
const FLinearColor Ink(.029f,.017f,.022f,.36f), Crimson(.39f,.045f,.031f,.36f);
const FLinearColor Bone(.74f,.51f,.29f,.36f), Bronze(.33f,.146f,.044f,.6f);
const FLinearColor Linen(.55f,.34f,.16f,1), Wine(.16f,.018f,.012f,1);
const FLinearColor Honey(.52f,.263f,.069f,1), Cream(.92f,.65f,.29f,1);

FLinearColor Shade(FLinearColor C, float Gain)
{
    return {C.R*Gain,C.G*Gain,C.B*Gain,C.A};
}

void Vertex(FMesh& Mesh, FVector P, FVector Normal, FLinearColor Color, FVector2D UV)
{
    Mesh.Positions.Add(P);
    Mesh.Normals.Add(Normal);
    Mesh.Colors.Add(Color);
    Mesh.UVs.Add(UV);
}

void Triangle(FMesh& Mesh, int32 A, int32 B, int32 C)
{
    const FVector N = (Mesh.Positions[C]-Mesh.Positions[A]) ^ (Mesh.Positions[B]-Mesh.Positions[A]);
    if ((N | Mesh.Normals[A]) < 0) { Swap(B,C); }
    Mesh.Indices.Append({A,B,C});
}

void Stitch(FMesh& Mesh, int32 Start, int32 Count)
{
    for (int32 I=0; I<Count; ++I)
    {
        const int32 A = Start+I, B = Start+(I+1)%Count;
        Triangle(Mesh,A,B,B+Count);
        Triangle(Mesh,A,B+Count,A+Count);
    }
}

// Turn the profile in a plane perpendicular to the axle. Split normals at each sharp lip.
struct FLathe
{
    FMesh& Mesh;
    FVector Center;
    int32 Sides;
    FVector Axis = Front;
    FVector Horizontal = Right;
    double Aspect = 1;

    FVector Radius(int32 I) const
    {
        const double Angle = UE_DOUBLE_TWO_PI*(I%Sides)/Sides;
        return Horizontal*(Aspect*FMath::Cos(Angle)) + (Horizontal^Axis)*FMath::Sin(Angle);
    }

    void Band(double R0, double D0, double R1, double D1, FLinearColor C) const
    {
        const int32 Start = Mesh.Positions.Num();
        for (int32 End=0; End<=1; ++End)
        {
            for (int32 I=0; I<Sides; ++I)
            {
                const FVector Radial = Radius(I);
                const FVector Normal = Radial+Horizontal*((Radial|Horizontal)*(1./(Aspect*Aspect)-1.));
                const FVector Offset = Radial*(End?R1:R0);
                Vertex(Mesh,Center+Offset+Axis*(End?D1:D0),
                    (Normal*(D1-D0)+Axis*(R0-R1)).GetSafeNormal(),C,
                    {Offset|Horizontal,(Offset|(Horizontal^Axis))+(End?D1-D0:0.)});
            }
        }
        Stitch(Mesh,Start,Sides);
    }

    void Cap(double R, double Depth, FLinearColor C, double Sign=1.) const
    {
        const int32 Start = Mesh.Positions.Num();
        const FVector Origin = Center+Axis*Depth;
        Vertex(Mesh,Origin,Axis*Sign,C,FVector2D::ZeroVector);
        for (int32 I=0; I<Sides; ++I)
        {
            const FVector Offset = Radius(I)*R;
            Vertex(Mesh,Origin+Offset,Axis*Sign,C,{Offset|Horizontal,Offset|(Horizontal^Axis)});
        }
        for (int32 I=0; I<Sides; ++I) { Triangle(Mesh,Start,Start+1+I,Start+1+(I+1)%Sides); }
    }

    void Boss(double R, double Rear, double Face, FLinearColor C) const
    {
        const double Lip = FMath::Min(.19*R,.34*(Face-Rear));
        Band(R,Rear,R,Face-Lip,C);
        Band(R,Face-Lip,R-Lip,Face,Shade(C,1.22f));
        Cap(R-Lip,Face,C);
        Cap(R,Rear,C,-1);
    }
};

void Stud(FMesh& Mesh, FVector P, double R=3.)
{
    FLathe{Mesh,P,8}.Boss(R,-.6,R*.62,Brass);
}

// Hermite centerline in the facade plane with a tapered, smoothly shaded round section.
void Curl(FMesh& Mesh, FVector A, FVector TA, FVector B, FVector TB, double R0, double R1, FLinearColor C)
{
    constexpr int32 Steps=10, Sides=8;
    for (int32 I=0; I<=Steps; ++I)
    {
        const double T = double(I)/Steps;
        const FVector P = FMath::CubicInterp(A,TA,B,TB,T);
        const FVector Tangent = FMath::CubicInterpDerivative(A,TA,B,TB,T);
        const FVector Across = (Tangent^Front).GetSafeNormal();
        const int32 Start = Mesh.Positions.Num();
        for (int32 J=0; J<Sides; ++J)
        {
            const double Angle = J*UE_DOUBLE_TWO_PI/Sides;
            const FVector N = Front*FMath::Cos(Angle)+Across*FMath::Sin(Angle);
            const FVector Q = P+N*FMath::Lerp(R0,R1,T);
            Vertex(Mesh,Q,(N-Tangent*((R1-R0)/Tangent.SizeSquared())).GetSafeNormal(),C,{Q.Y,Q.Z});
        }
        if (I) { Stitch(Mesh,Start-Sides,Sides); }
    }
}

void Inlay(FMesh& Mesh, FVector P, double R)
{
    const FLathe Ring{Mesh,P,40};
    Ring.Band(R,0,R*.77,0,Wine);
    Ring.Band(R*.77,0,R*.54,0,Linen);
    Ring.Band(R*.54,0,R*.32,0,Wine);
    Ring.Band(R*.32,0,R*.165,0,Linen);
    Ring.Cap(R*.165,0,Wine);
}

void Target(FMesh& Mesh)
{
    const FVector P = Up*42;
    const FLathe Rim{Mesh,P,40};
    Rim.Boss(DiscRadiusCm,-6,5,Wood);
    Rim.Band(48,3,48,6,Bronze);
    Rim.Band(48,6,46,8,Brass);
    Rim.Band(46,8,42,8,Brass);
    Rim.Band(42,8,41,6,Bronze);
    Inlay(Mesh,P+Front*6,41);
    for (int32 I=0; I<8; ++I) { Stud(Mesh,P+Rim.Radius(I*5)*44+Front*8,1.45); }
    Mesh.Box(Up*1,{13,17,14},Brass);
}

constexpr double RailOffsetCm=15.;
constexpr double RailTopCm=21.;
constexpr double WheelRadiusCm=10.;

void Foot(FMesh& Mesh, bool bCart, bool bPedestal)
{
    Mesh.Box({0,0,48},{19,30,12},Bronze);
    FLathe{Mesh,Up*54,16,Right,Up}.Boss(6,-19,19,Brass);
    if (bCart)
    {
        Mesh.Box(Up*39,{34,76,11},Brass);
        Mesh.Box(Up*40+Front*17,{2,69,6},Bronze);
        for (double Y : {-26.,26.})
        {
            for (double X : {-RailOffsetCm,RailOffsetCm})
            {
                const FVector P(X,Y,RailTopCm+WheelRadiusCm);
                const FLathe Wheel{Mesh,P,16};
                Wheel.Boss(WheelRadiusCm,-3,3,Iron);
                Wheel.Band(WheelRadiusCm,3,8,4,Brass);
                Wheel.Cap(8,4,Bronze);
                Wheel.Boss(4,4,6,Brass);
            }
            Stud(Mesh,{-18,Y,40},2.4);
        }
    }
    else
    {
        Mesh.Box(Up*28,{46,58,25},bPedestal?Stone:Wood,3);
        Mesh.Box(Up*42,{52,64,6},bPedestal?Stone:Brass);
        Mesh.Box(Up*19,{52,64,6},DarkStone);
        Mesh.Box({-23,0,30},{3,36,17},DarkStone);
        Mesh.Box({-25,0,30},{3,29,12},bPedestal?Stone:Bronze);
        Stud(Mesh,{-27,0,30});
    }
}

void Rails(FMesh& Mesh, double Travel)
{
    const double Span = Travel+47;
    for (double X : {-RailOffsetCm,RailOffsetCm})
    {
        Mesh.Box({X,0,18},{8,2*Span,5},Bronze);
        Mesh.Box({X,0,RailTopCm-1},{6,2*Span,2},Brass);
        for (double Y : {-Span,Span})
        {
            Mesh.Box({X,Y,22},{14,11,12},Brass);
            Stud(Mesh,{X-7,Y,22},2.5);
        }
    }
}

void Cross(FMesh& Mesh, FVector P, double R, FLinearColor Finish)
{
    for (double Sign : {-1.,1.})
    {
        const FVector V = (Up+Right*Sign)*R;
        Mesh.Bar(P-V,P+V,R*.16,R*.36,Finish);
        P += Front*.18;
    }
}

void Shutter(FMesh& Mesh, FRandomStream& Wear)
{
    Mesh.Box({}, {10,108,111},Ink);
    for (int32 I=-3; I<=3; ++I)
    {
        Mesh.Box({-4,I*15.3,0},{6,15,105},Shade(Crimson,Wear.FRandRange(.76f,1.12f)));
    }
    for (double Z : {-50.,50.})
    {
        Mesh.Box({-7,0,Z},{9,112,13},Bronze);
        for (double Y : {-49.,49.})
        {
            Mesh.Box({-10,Y,Z},{8,14,15},Brass);
            Stud(Mesh,{-14,Y,Z},4);
        }
        Stud(Mesh,{-12,0,Z});
    }
    Cross(Mesh,Front*9,30,Linen);
}

void Jester(FMesh& Mesh)
{
    const FLinearColor Skin(.51f,.28f,.12f,1);
    FLathe{Mesh,{},24,Front,Right,.78}.Boss(28,-6,5,Skin);
    FLathe{Mesh,Up*18,16,Front,Right,1.42}.Boss(15,-7,7,Crimson);
    for (double Sign : {-1.,1.})
    {
        const FVector Side = Right*Sign;
        Curl(Mesh,Up*23,Side*32+Up*29,Side*31+Up*9,Side*6-Up*42,9,1.8,Sign<0?Bone:Crimson);
        Stud(Mesh,Side*31+Up*9,4);
        Curl(Mesh,Front*8+Up*13,Side*13+Up*12,Front*8+Side*20+Up*17,Side*18-Up*6,2.4,1.8,Brass);
        const FVector Eye = Side*9+Up*3;
        FLathe{Mesh,Eye,12,Front,Right,1.43}.Boss(5.5,5,6.6,Ink);
        FLathe{Mesh,Eye,12,Front,Right,1.5}.Cap(4,7,Linen);
        FLathe{Mesh,Eye-Right*3,10}.Cap(2.6,7.6,Ink);
        FLathe{Mesh,Eye-Right*4+Up,8}.Cap(.8,8,Cream);
        Curl(Mesh,Front*8+Side*3+Up*8,Side*13+Up*12,Front*8+Side*17+Up*8,Side*10-Up*12,1.8,.65,Ink);
        FLathe{Mesh,Side*14-Up*6,12}.Cap(4,6,Wine);
    }
    FLathe{Mesh,-Up*3,12}.Boss(3.3,5,11,Bone);
    Mesh.Triangle({-6,-12,-9},{-6,11,-8},{-6,1,-21},Front,Ink);
    Mesh.Triangle({-7,-9,-9.6},{-7,8,-9},{-7,0,-13},Front,Linen);
    for (int32 I=0; I<3; ++I)
    {
        FLathe{Mesh,{-14,-18,-20.-I*5},10,Front,Right,2.1}.Boss(2.4,-5,2,Skin);
    }
}

// Cut a missing corner in the actual outline. Facets stay flat across the split.
void Ashlar(FMesh& Mesh, FVector P, FVector Size, FRandomStream& Wear, FLinearColor Finish)
{
    const double W = Size.Y*.5, H = Size.Z*.5, Depth = Size.X*.5;
    const double Chip = FMath::Min(W,H)*Wear.FRandRange(.13f,.46f);
    FVector Corners[] = {{0,-W,-H},{0,W,-H},{0,W,H-Chip},{0,W-Chip,H},{0,-W,H}};
    const int32 Corner = Wear.RandRange(0,3);
    for (FVector& Point : Corners)
    {
        if (Corner&1) { Point.Y*=-1.; }
        if (Corner&2) { Point.Z*=-1.; }
    }
    const FLinearColor C = Shade(Finish,Wear.FRandRange(.78f,1.13f));
    for (int32 I=0; I<5; ++I)
    {
        const FVector A = Corners[I], B = Corners[(I+1)%5];
        const FVector FaceA=P+A+Front*(Depth-1.6), FaceB=P+B+Front*(Depth-1.6);
        const FVector BackA=P+A-Front*Depth, BackB=P+B-Front*Depth;
        const FVector InsetA=P+A*.918+Front*Depth, InsetB=P+B*.918+Front*Depth;
        const FVector Normal = (Corner==1 || Corner==2 ? -Front : Front)^(B-A);
        Mesh.Triangle(P+Front*Depth,InsetA,InsetB,Front,C);
        Mesh.Triangle(P-Front*Depth,BackA,BackB,-Front,C);
        const FLinearColor Edge = Shade(C,I==2?.59f:1.28f);
        Mesh.Triangle(FaceA,FaceB,InsetA,Front,Edge);
        Mesh.Triangle(InsetA,FaceB,InsetB,Front,Edge);
        Mesh.Triangle(FaceA,FaceB,BackB,Normal,C);
        Mesh.Triangle(FaceA,BackB,BackA,Normal,C);
    }
}

// The rear carriage needs another 38 cm behind its axle for the swept tip of the disc.
double RearExtension(int32 Tier) { return Tier==2 ? 38. : 0.; }

void Masonry(FMesh& Mesh, int32 Tier, FRandomStream& Wear)
{
    const double Extra = RearExtension(Tier);
    Mesh.Box({346+Extra,0,124},{10,677,248},Ink);
    for (int32 Course=0; Course<6; ++Course)
    {
        const int32 Count = Course%2?9:10;
        const double Width = 660./Count;
        for (int32 I=0; I<Count; ++I)
        {
            Ashlar(Mesh,{336+Extra,(I+.5)*Width-330,20.+40*Course},{13,Width-1.,39.2},Wear,DarkStone);
        }
    }
    for (double Y : {-335.,335.})
    {
        for (int32 I=0; I<6; ++I)
        {
            Ashlar(Mesh,{247+Extra*.5,Y,21.+42*I},{126+Extra,47,41.6},Wear,Shade(Stone,.7f));
        }
        const double Pier=Y+FMath::Sign(Y)*12.;
        Mesh.Box({159.,Pier,123.},{53,33,243},DarkStone,3.);
        Mesh.Box({132.,Pier,118.},{6,25,196},Shade(Stone,.47f),2.);
        for (double Z : {16.,99.,204.,245.})
        {
            Mesh.Box({153.,Pier,Z},{65,42,12},Shade(Stone,.72f),2.5);
            Mesh.Box({153.,Pier,Z-7.},{60,39,3},Bronze,.65);
        }
        for (double Sign : {-1.,1.})
        {
            Mesh.Bar({128,Pier,142},{128,Pier+Sign*10,130},3.,4.,Bronze);
        }
        for (double Z : {16.,99.,204.,245.})
        {
            Mesh.Box({247+Extra*.5,Y,Z},{137+Extra,58,14},Stone,3.);
            Mesh.Box({247+Extra*.5,Y,Z-9},{133+Extra,53,5},Bronze);
        }
        for (double Sign : {-1.,1.})
        {
            Mesh.Bar({181,Y,160},{181,Y+Sign*19,142},5,6,Stone);
        }
    }
}

void Arches(FMesh& Mesh, int32 Tier, FRandomStream& Wear)
{
    const double X = Tier==1?276:321+RearExtension(Tier);
    const double Radius = Tier==1?91:87;
    const double Pitch = Tier==1?200:195;
    for (int32 Bay=-1; Bay<=1; ++Bay)
    {
        const FVector Base(X,Pitch*Bay,112);
        for (int32 I=0; I<15; ++I)
        {
            const double T = (I+.5)*UE_DOUBLE_PI/15;
            const FVector Offset = (Right*FMath::Cos(T)+Up*FMath::Sin(T))*Radius;
            const bool bKey = I==7;
            Mesh.Box(Base+Offset,{bKey?22.:17.,18.7,bKey?27.:18.},
                Shade(Tier==1?Stone:DarkStone,Wear.FRandRange(.68f,1.18f)),2.,FRotator(0,0,-FMath::RadiansToDegrees(T)));
        }
        for (double Sign : {-1.,1.})
        {
            const double Y = Pitch*Bay+Sign*Radius;
            Mesh.Box({X,Y,64},{18,17,99},Tier==1?Stone:DarkStone);
            Mesh.Box({X,Y,112},{24,23,11},Tier==1?Stone:Iron);
        }
    }
}

void Dais(FMesh& Mesh, int32 Tier, FRandomStream& Wear)
{
    const double Extra = RearExtension(Tier);
    Mesh.Box({239+Extra*.5,0,8},{210+Extra,650,16},DarkStone);
    Mesh.Box({140,0,18},{13,630,36},Wood);
    for (double Z : {2.,34.}) { Mesh.Box({134,0,Z},{7,625,4},Brass); }
    Mesh.Box({135,0,18},{6,396,32},Ink);
    for (double Sign : {-1.,1.})
    {
        Stud(Mesh,{131,Sign*204,18},5.);
        for (int32 I=0; I<4; ++I)
        {
            const double Y = Sign*(225.+24*I);
            Mesh.Triangle({133,Y-12,32},{133,Y+12,32},{133,Y,4},Front,Tier==1?Bronze:Bone);
        }
    }
    for (int32 I=0; I<12; ++I)
    {
        Mesh.Box({240+Extra*.5,51.*I-280.5,14},{184+Extra,50.7,5},Shade(DarkStone,Wear.FRandRange(.82f,1.19f)));
    }
}

void Valance(FMesh& Mesh, FRandomStream& Wear)
{
    for (int32 I=-7; I<=7; ++I)
    {
        const double Y=41.*I;
        Stud(Mesh,{204,Y,227});

        const FLinearColor Fabric = Shade(I%2?Crimson:Bone,Wear.FRandRange(.82f,1.08f));
        Mesh.Box({213,Y,221},{14,40.5,23},Fabric);
        const FLathe Hem{Mesh,{213,Y,211},16,Front,Right,1.45};
        Hem.Boss(13.9,-6,7.3,Fabric);
        Hem.Band(12.6,7.4,11.3,7.4,Bronze);
    }

}

void Leaf(FMesh& Mesh, FVector Root, FVector Tip, double Width)
{
    Root.X=Tip.X=254.8;
    const FVector Mid=(Root+Tip)*.5;
    const FVector Edge=((Tip-Root)^Front).GetSafeNormal()*Width;
    const FVector Rib=Mid+Front*7.;
    for (double Sign : {-1.,1.})
    {
        const FVector Corner=Mid+Edge*Sign;
        const FLinearColor Color=Sign>0?Brass:Bronze;
        Mesh.Triangle(Root,Corner,Rib,Front,Color);
        Mesh.Triangle(Rib,Corner,Tip,Front,Color);
    }
}

void Canopy(FMesh& Mesh, int32 Tier, FRandomStream& Wear)
{
    Mesh.Box({263,0,222},{43,628,22},Wood);
    Mesh.Box({230,0,226},{28,625,14},Wood);
    // Recess the crossbar behind the clock plate so their brass and enamel faces never coincide.
    Mesh.Box({221,0,234},{18,627,6},Brass);
    Mesh.Box({239,0,222},{9,624,13},Brass);
    const double Run=Tier==1 ? 66. : Wear.FRandRange(68.f,101.f);
    const double Rise=Tier==1 ? 23. : Wear.FRandRange(24.f,36.f);
    const bool bFan=Wear.RandRange(0,1)==1;
    for (double Sign : {-1.,1.})
    {
        const FVector Side = Right*Sign;
        const FVector Center(255,0,231);
        const double Reach=Tier==1?219.:298.;
        for (int32 I=0; I<16; ++I)
        {
            const auto Edge = [&](int32 J)
            {
                const double T=J*UE_DOUBLE_HALF_PI/16;
                return Center+Side*(Reach*FMath::Cos(T))+Up*(116*FMath::Sin(T));
            };
            const FVector A=Edge(I), B=Edge(I+1);
            Mesh.Triangle(Center,A,B,Front,Tier==3&&I%2?Bone:Crimson);
            Mesh.Triangle(Center-Front*25,A-Front*25,B-Front*25,-Front,Wood);
            Mesh.Bar(A-Front*12,B-Front*12,30,11,Bronze);
            Mesh.Bar(A+Front*3,B+Front*3,6,7,Brass);
        }
        const FVector Origin(252,Sign*108,254);
        const double Swing = Wear.FRandRange(45.f,82.f);
        const FVector Bend=Origin+Side*Run, Bud=Bend+Up*Rise;
        Curl(Mesh,Origin,Side*52+Up*Swing,Bend,Side*62+Up*7,5.2,4.3,Brass);
        Curl(Mesh,Bend,Side*Rise*1.95+Up*5,Bud,-Side*Rise*1.8+Up*6,4.3,3.3,Brass);
        Stud(Mesh,Bud,6.);
        if (Tier>1)
        {
            const FVector Stem=Bend+Side*11+Up*6;
            const double Length=Wear.FRandRange(29.f,42.f);
            Leaf(Mesh,Stem,Stem+Side*Length+Up*(bFan?20.:3.),6.);
            Leaf(Mesh,Stem,Stem+Side*(Length*.88)-Up*(bFan?7.:15.),5.);
            if (bFan) { Leaf(Mesh,Stem,Stem+Side*(Length+10)+Up*6,4.); }
        }
    }
}

void Clock(FMesh& Mesh, int32 Tier, FRandomStream& Ornament)
{
    Mesh.Box({240,0,300},{47,154,83},Ink,5);
    Mesh.Box({216,0,300},{16,92,66},Linen,2);
    const double Spread=Ornament.FRandRange(28.f,49.f);
    const bool bLeafPair=Ornament.RandRange(0,1)==1;
    for (double Sign : {-1.,1.})
    {
        const double Y = Sign*73;
        Mesh.Box({214,Y,300},{18,10,87},Bronze);
        Mesh.Box({213,0,300+Sign*38},{17,158,10},Brass);
        const FLathe Spindle{Mesh,{233,0,300},20,Right*Sign,Up};
        Spindle.Boss(22,46,57,Bronze);
        Spindle.Boss(18,57,69,Brass);
        for (double Z : {262.,338.}) { Stud(Mesh,{204,Y,Z},4); }
        const double PlateHalfWidth=Tier==3 ? 140. : 100.;
        FLathe{Mesh,{215,Sign*PlateHalfWidth,232},24}.Boss(28,-16,11,Brass);
        Stud(Mesh,{204,Sign*(PlateHalfWidth+10),232},5);
        if (Tier>1)
        {
            const FVector Side=Right*Sign;
            const FVector Start(253,Sign*78,276);
            const FVector End=Start+Side*Spread+Up*29;
            Curl(Mesh,Start,Side*39+Up*9,End,Side*51+Up*4,5.5,3.5,Brass);
            Curl(Mesh,End,Side*29,End-Up*17,-Side*32,3.5,2.,Brass);
            Stud(Mesh,End-Up*17,4.5);
            Leaf(Mesh,Start+Side*6+Up*4,Start+Side*15+Up*38,6.);
            if (bLeafPair) { Leaf(Mesh,Start+Side*6+Up*4,Start+Side*35+Up*41,5.); }
        }
    }
    Mesh.Box({220,0,232},{31,Tier==3?285.:205.,61},Brass,4);
    Mesh.Box({207,0,232},{10,Tier==3?282.:202.,54},Ink,2);
    const FLathe Crest{Mesh,{232,0,343},24};
    Crest.Boss(24,-20,11,Bronze);
    if (Tier==2) { Inlay(Mesh,{220,0,343},20); }
    else
    {
        for (int32 I=0; I<7; ++I)
        {
            const double T = (I+.5)*UE_DOUBLE_PI/7;
            Mesh.Bar({220,0,344},{220,19*FMath::Cos(T),344+19*FMath::Sin(T)},3,3,Brass);
        }
        Stud(Mesh,{219,0,344},6);
    }
}

void Tiebacks(FMesh& Mesh, int32 Tier)
{
    for (double Sign : {-1.,1.})
    {
        const FVector Inward=-Right*Sign;
        const FVector Pin(132,Sign*343,164);
        const FVector Knot(134,Sign*(Tier==1 ? 284. : 311.),126);
        const FVector StartSlope=Inward*26.-Up*74.;
        const FVector EndSlope=Inward*34.+Up*14.;
        Curl(Mesh,Pin,StartSlope,Knot,EndSlope,2.4,2.,Brass);
        Curl(Mesh,Pin-Up*4.,StartSlope,Knot-Up*3.,EndSlope,1.3,1.3,Bronze);
        FLathe{Mesh,Pin,16}.Boss(8,-13,4,Brass);
        Stud(Mesh,Pin+Front*4.,4.);
        Stud(Mesh,Knot,5.);
        const FLathe Tassel{Mesh,Knot,16,-Up,Right};
        Tassel.Boss(2.,2.,12.,Bronze);
        Tassel.Boss(5.,11.,17.,Brass);
        Tassel.Band(3.,17.,7.,32.,Honey);
        Tassel.Boss(7.,32.,34.,Brass);
    }
}

void FloorMark(FMesh& Mesh)
{
    const FLathe Rim{Mesh,Mark,64,Up,Right};
    Rim.Band(53,.2,53,1.5,Bronze);
    Rim.Band(53,1.5,51,2.1,Brass);
    Rim.Band(51,2.1,41,2.1,Bronze);
    Rim.Band(41,2.1,39,1.,Brass);
    Rim.Band(39,1.,39,.1,Bronze);
    Rim.Band(150,.95,147,.95,Brass);
    for (int32 I=0; I<16; ++I)
    {
        const FVector Out=Rim.Radius(I*4);
        FLathe{Mesh,Mark+Out*46,8,Up,Right}.Boss(1.9,2,2.9,Brass);
        if (I%4==0)
        {
            const FVector Side = (Out^Up)*11;
            const FVector P=Mark+Up*1.6;
            Mesh.Triangle(P+Out*52+Side,P+Out*52-Side,P+Out*71,Up,Brass);
        }
        Mesh.Bar(Mark+Out*144+Up,Mark+Out*152+Up,4,1.5,Bronze);
    }
}

void Path(FMesh& Mesh)
{
    const FVector End=Chest-Right*47+Up*2;
    const FVector Bend(50,173,2);
    Mesh.Bar({126,0,2},Bend,4,1.4,Honey);
    Mesh.Bar(Bend,End,4,1.4,Honey);
    for (int32 I=0; I<5; ++I)
    {
        const FVector P=FMath::Lerp(Bend,End,(I+.7)/5.)+Up;
        for (double Sign : {-1.,1.}) { Mesh.Bar(P,P-Front*10+Right*Sign*9,3,1.5,Honey); }
    }
}

void Signal(FMesh& Mesh, EPart Part)
{
    if (Part==EPart::Warning)
    {
        FLathe{Mesh,FVector::ZeroVector,24}.Boss(20,-3,3,Brass);
        Inlay(Mesh,Front*3.4,17);
        Mesh.Box({4,0,-18},{5,6,30},Brass);
        return;
    }
    FLathe{Mesh,FVector::ZeroVector,20}.Boss(20,-3,2,Ink);
    if (Part==EPart::Miss) { Cross(Mesh,Front*4,11,Linen); }
    else
    {
        Mesh.Bar({-4,-13,1},{-4,-4,-9},3,6,Cream);
        Mesh.Bar({-4,-4,-9},{-4,13,11},3,6,Cream);
    }
}
}

TArray<FPiece> BuildGallery(int32 Tier, uint32 Seed)
{
    using namespace Joinery;
    TArray<FPiece> Parts;
    if (Tier<1 || Tier>3) { return Parts; }
    Parts.Reserve(36);
    auto Add = [&](EPart Part, int32 Index=0) -> PuzzleArt::FMesh&
    {
        return Parts.Add_GetRef(FPiece{Part,Index,{}}).Mesh;
    };
    FRandomStream StoneWear(Seed), Trim(Seed^0xd0317u), Paint(Seed^0xa739u);
    Masonry(Add(EPart::Stonework),Tier,StoneWear);
    Arches(Add(EPart::Arches),Tier,StoneWear);
    Dais(Add(EPart::Dais),Tier,StoneWear);
    Canopy(Add(EPart::Canopy),Tier,Trim);
    Valance(Add(EPart::Valance),Trim);
    Tiebacks(Add(EPart::Tieback),Tier);
    FRandomStream Ornament(Seed^0x1558au);
    Clock(Add(EPart::Clock),Tier,Ornament);
    FloorMark(Add(EPart::Marking));
    Path(Add(EPart::Path));
    for (int32 I=0; I<TargetCount(Tier); ++I)
    {
        if (IsCart(Tier,I)) { Rails(Add(EPart::Track,I),TravelCm(Tier,I)); }
        Foot(Add(EPart::Foot,I),IsCart(Tier,I),Tier==2);
        Target(Add(EPart::Disc,I));
        Signal(Add(EPart::Check,I),EPart::Check);
        Signal(Add(EPart::Miss,I),EPart::Miss);
    }
    if (Tier==3)
    {
        Shutter(Add(EPart::Shutter),Paint);
        Signal(Add(EPart::Warning),EPart::Warning);
        Jester(Add(EPart::Jester));
    }
    for (int32 I=0; I<9; ++I)
    {
        auto& Star = Add(EPart::Crest,I);
        for (double Sign : {-1.,1.})
        {
            Star.Triangle({0,-8,0},{0,8,0},{0,0,Sign*14},Front,Honey);
        }
    }
    return Parts;
}
}
