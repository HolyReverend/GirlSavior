#include "Expeditions/Traps/DuckVisualRecipe.h"

namespace GirlSavior::DuckArt
{
using namespace PuzzleArt;

namespace
{
const FLinearColor Ink(.024f,.014f,.018f,.05f);
const FLinearColor Amber(.67f,.33f,.068f,1);
const FLinearColor LitGold(.43f,.21f,.052f,1);
const FLinearColor Quill(.91f,.80f,.58f,.98f);
const FLinearColor Down(.68f,.53f,.34f,.98f);
const FLinearColor Bill(.93f,.31f,.021f,.98f);
const FLinearColor Leather(.22f,.082f,.025f,.36f);
const FLinearColor Hair(.047f,.033f,.037f,.05f);

FVector Ray(double A) { return {FMath::Cos(A),FMath::Sin(A),0}; }

void Band(FMesh& M,FVector C,double R,double Width,FLinearColor Color,
    int32 Steps=48,double Start=0,double Span=UE_TWO_PI)
{
    for (int32 I=0; I<Steps; ++I)
    {
        FVector A=Ray(Start+I*Span/Steps), B=Ray(Start+(I+1)*Span/Steps);
        M.Triangle(C+A*R,C+B*R,C+A*(R-Width),FVector::UpVector,Color);
        M.Triangle(C+B*R,C+B*(R-Width),C+A*(R-Width),FVector::UpVector,Color);
    }
}

// One indexed surface per plumage lobe. The inverse radii give the smooth ellipsoid normal.
void Oval(FMesh& M,FVector C,FVector Radius,FLinearColor Color,FRotator Tilt=FRotator::ZeroRotator,int32 N=8)
{
    FQuat Q=Tilt.Quaternion();
    const int32 Base=M.Positions.Num();
    const int32 Rows=N/2;
    for (int32 J=0; J<=Rows; ++J)
    {
        double V=UE_DOUBLE_PI*(double(J)/Rows-.5);
        for (int32 I=0; I<(J && J<Rows ? N : 1); ++I)
        {
            FVector D=Ray(UE_TWO_PI*I/N)*FMath::Cos(V)+FVector(0,0,FMath::Sin(V));
            FVector P=Q.RotateVector(D*Radius)+C;
            M.Positions.Add(P);
            M.Normals.Add(Q.RotateVector(D/Radius).GetSafeNormal());
            M.UVs.Emplace(P.X+P.Y*.4,P.Z+P.Y*.6);
            M.Colors.Add(Color);
        }
    }
    const auto Index=[&](int32 J,int32 I)
    {
        if (!J) return Base;
        if (J==Rows) return Base+1+(Rows-1)*N;
        return Base+1+(J-1)*N+I%N;
    };
    for (int32 J=0; J<Rows; ++J)
    {
        for (int32 I=0; I<N; ++I)
        {
            int32 A=Index(J,I), B=Index(J,I+1), D=Index(J+1,I), E=Index(J+1,I+1);
            if (J) { M.Indices.Append({A,E,B}); }
            if (J+1<Rows) { M.Indices.Append({A,D,E}); }
        }
    }
}

void Pistol(FMesh& M,FVector P,double S,FLinearColor Color)
{
    M.Box(P+FVector(0,-5,0)*S,FVector(34,9,2)*S,Color,.65*S);
    M.Bar(P+FVector(-8,-3,.5)*S,P+FVector(-15,14,.5)*S,9*S,2*S,Color);
    M.Box(P+FVector(16,-11,0)*S,FVector(4,4,1.8)*S,Color,.2);
    M.Bar(P+FVector(3,0,0)*S,P+FVector(0,6,0)*S,3*S,1.8*S,Color);
    M.Bar(P+FVector(0,6,0)*S,P+FVector(-11,6,0)*S,3*S,1.5*S,Color);
}

void Web(FMesh& M,FVector P,double S,FLinearColor Color)
{
    FVector Last=P;
    for (int32 I=-2; I<=2; ++I)
    {
        FVector Toe=P+FVector(I%2 ? 11 : 18,I*6.,0)*S;
        if (I>-2) M.Triangle(P,Last,Toe,FVector::UpVector,Color);
        Last=Toe;
    }
}

void Medallion(FMesh& M,FMesh& Rim,FRandomStream& Random)
{
    FVector C(-220,0,1.2);
    M.Cylinder(C,155,2.4,64,Ink);
    C.Z=2.65;
    Band(M,C,154,17,Iron,64);
    Band(M,C+FVector(0,0,.2),155,2,Brass,64);
    Band(M,C,133,2,Brass,64);
    const int32 Count=Random.RandRange(10,15);
    for (int32 I=0; I<Count; ++I)
    {
        double A=I*UE_TWO_PI/Count;
        const double Span=UE_TWO_PI/Count;
        Band(M,C+FVector(0,0,.4),151,10,LitGold,6,A+.067,Span-.134);
        FVector Rivet=C+Ray(A)*146+FVector(0,0,.55);
        M.Cylinder(Rivet,Random.FRandRange(2.6f,3.8f),1.6,6,Brass);
        if (I%2==0)
        {
            FVector T=Ray(A+UE_HALF_PI);
            M.Triangle(C+Ray(A)*Random.FRandRange(119.f,125.f),C+Ray(A)*131+T*5,C+Ray(A)*131-T*5,
                FVector::UpVector,Brass);
        }
    }
    Band(Rim,C+FVector(0,0,1.45),151,10,Amber,64);
    FVector P=C+FVector(-46,-2,1.5);
    Oval(M,P,{33,18,1.3},Amber,{0,-12,0},16);
    Oval(M,P+FVector(24,-25,0),{13,13,1.2},Amber,FRotator::ZeroRotator,14);
    Oval(M,P+FVector(28,-29,1.1),{2.8,2.7,.45},Ink);
    M.Triangle(P+FVector(34,-26,0),P+FVector(53,-30,0),P+FVector(34,-19,0),FVector::UpVector,Amber);
    M.Bar(P+FVector(17,-4,0),P+FVector(21,-24,0),13,2,Amber);
    for (int32 I=0; I<3; ++I)
    {
        Oval(M,P+FVector(-23,-13+I*6.,1),{28.-I*3,5,1.3},Amber,{0,25.-I*5,0});
        M.Bar(P+FVector(-75.+I*3,-12.+I*11,0),P+FVector(-51.+I*4,-12.+I*11,0),3,1,Amber);
    }
    M.Bar(P+FVector(-8,9,0),P+FVector(-40,31,0),8,2,Amber);
    M.Bar(P+FVector(-39,29,.1),P+FVector(-44,46,.1),8,2,Amber);
    M.Bar(P+FVector(8,9,0),P+FVector(26,38,0),8,2,Amber);
    M.Bar(P+FVector(23,38,.1),P+FVector(45,28,.1),8,2,Amber);
    FVector Gun=C+FVector(63,0,2);
    Band(M,Gun,51,7,Amber,36);
    Pistol(M,Gun,1.87,Amber);
    M.Bar(Gun+FVector(-40,25,3.8),Gun+FVector(40,-25,3.8),16,2,Ink);
    M.Bar(Gun+FVector(-40,25,5),Gun+FVector(40,-25,5),9,2,FLinearColor(.77f,.13f,.021f,1));
}

void Road(FMesh& M,FRandomStream& Random)
{
    for (int32 I=0; I<10; ++I)
    {
        FVector P(-46.+39*I,I%2 ? -13. : 13.,1.45);
        Web(M,P,1.65,Ink);
        Web(M,P+FVector(4,0,.3),1.04,LitGold);
    }
    // A broad dry arc around the seal remains legible in either travel direction.
    auto Path=[](double T) { return FVector(-500+875*T,-303*FMath::Sin(T*UE_DOUBLE_PI),1.2); };
    for (int32 I=0; I<18; ++I)
    {
        FVector A=Path(I/18.),B=Path((I+1)/18.);
        const FVector D=(B-A).GetSafeNormal();
        const FVector Side(-D.Y,D.X,0);
        const FVector Center=(A+B)*.5;
        const double Width=Random.FRandRange(53,61);
        M.Box(Center,FVector((A-B).Size()*.81,Width,1.7),Stone,.36,D.Rotation());
        for (double Sign : {-1.,1.})
        {
            FVector Edge=Center+Sign*Side*(Width*.5-5)+FVector(0,0,.96);
            M.Bar(Edge-D*14,Edge+D*14,2,.75,Brass);
        }
    }
    Pistol(M,Path(.5)+FVector(0,0,2.7),1.34,LitGold);
}

void Cover(FMesh& Base,FMesh& Top,FRandomStream& Random)
{
    FVector C(375,155,0);
    Base.Box(C+FVector(0,0,14),{190,190,28},Stone,4);
    Base.Box(C+FVector(0,0,34),{184,184,12},DarkStone,2);
    Base.Box(C+FVector(0,0,44),{188,188,8},Stone,1.5);
    for (int32 I=0; I<4; ++I)
    {
        FLinearColor Rock=Stone*Random.FRandRange(.59f,.88f);
        Top.Box(C+FVector(0,0,68.+40*I),{170,170,39.8},Rock,2.3);
    }
    Top.Box(C+FVector(0,0,212),{180,180,8},Stone,1.5);
    Top.Box(C+FVector(0,0,233),{190,190,34},Stone,4);
    Top.Box(C+FVector(0,0,126),{174,174,42},DarkStone,1.7);
    for (double Z : {103.,149.}) Top.Box(C+FVector(0,0,Z),{180,180,6},Stone,1.2);
    for (int32 I=0; I<4; ++I)
    {
        FVector N=Ray(I*UE_HALF_PI),T=Ray((I+1)*UE_HALF_PI);
        FVector P=C+N*88+FVector(0,0,126);
        for (double Side : {-1.,1.})
        {
            Top.Bar(P+T*(20*Side)-FVector(0,0,10),P+T*(47*Side)+FVector(0,0,10),6,7,Stone);
            Top.Bar(P+T*(47*Side)+FVector(0,0,10),P+T*(74*Side)-FVector(0,0,10),6,7,Stone);
        }
        Top.Box(P,{7,24,24},Stone,1.4,{0,90.*I,0});
        Top.Box(P+N*3.5,{2,13,13},Brass,.4,{0,90.*I,0});
    }
}

void Plumage(TArray<FMesh>& Parts,FRandomStream& Random)
{
    FMesh& M=Parts[Body];
    Oval(M,{-5,0,37},{38,26,24},Quill,{8,0,0},16);
    Oval(M,{-36,0,47},{22,14,9},Quill,{-32,0,0},10);
    Oval(M,{20,0,73},{31,28,29},Quill,FRotator::ZeroRotator,16);
    Oval(M,{51,0,68},{19,15,5.6},Bill,{-6,0,0},12);
    Oval(M,{51,0,64},{16,13,2.8},Clay,{-4,0,0},10);
    Oval(M,{14,0,91},{29,27,17},Hair,{-9,0,0},14);
    for (int32 I=-2; I<=2; ++I)
    {
        Oval(M,{7,I*11.,99.-2*FMath::Abs(I)},{Random.FRandRange(23,31),7,8},Hair,
            {-Random.FRandRange(12,31),I*5.,0},8);
    }
    Oval(M,{8,0,106},{22,6,6},Hair,{26,0,0},8);
    for (int32 I=0; I<2; ++I)
    {
        double Side=I ? 1 : -1;
        Oval(M,{40,Side*19,79},{5,4,6},Ink,FRotator::ZeroRotator,10);
        Oval(M,{42,Side*22,81},{1.6,1.6,1.6},Quill);
        Oval(M,{38,Side*18,84},{12,3,3},Hair,{-22,-Side*38,0});
        Oval(M,{12,Side*24,86},{19,5,7},Hair,{30,Side*2,0});
        Oval(M,{54,Side*6,73},{3,1.4,1.1},Leather);
        FMesh& Wing=Parts[LeftWing+I];
        Oval(Wing,{-10,Side*5,2},{24,9,13},Quill,{-18,0,0},12);
        for (int32 J=0; J<5; ++J)
        {
            Oval(Wing,{-21.-J*4,Side*9,-6.+J*5},{19.+J,5,4.7},J%2 ? Quill : Down,
                {-J*6.,-Side*7,0});
        }
        FMesh& Leg=Parts[LeftLeg+I];
        Oval(Leg,{0,0,-12},{5,5,13},Bill);
        Oval(Leg,{6,0,-23},{14,8,3},Bill);
        for (int32 J=-1; J<=1; ++J)
        {
            Oval(Leg,{12,J*5.,-23},{12,4,3.3},Bill,{0,J*23.,0});
        }
        // The satchel sits under the wing so it can still swing forward.
        M.Bar({16,Side*17,60},{-17,Side*26,29},5,4,Leather);
        if (I)
        {
            M.Box({-17,24,27},{29,12,23},Leather,3,{-10,0,0});
            M.Box({-16,30,31},{28,4,12},Wood,1.5,{-10,0,0});
            M.Box({-16,33,28},{7,3,8},Brass,.9);
        }
    }
    // XY is normalized to the capsule. Only the outline clears the tallest pulsing trial
    // arrow (8 cm relief + 6 cm lift), the duck's feet stay on the walkable surface.
    Band(Parts[Footprint],{0,0,14.6},1,.225,Ink);
    Band(Parts[Footprint],{0,0,14.95},.945,.115,Amber);
    for (int32 I=0; I<7; ++I)
    {
        FVector P=Ray(I*UE_TWO_PI/7)*Random.FRandRange(30,57)+FVector(0,0,Random.FRandRange(-25,24));
        FRotator Rotation(Random.FRandRange(-45,45),Random.FRandRange(0,360),0);
        Oval(Parts[Feathers],P,{13,4,2},Quill,Rotation);
    }
    // Each bank breaks away as a single scalloped volume. Preserve the seed of the floor.
    for (int32 I=FirstPuff; I<=LastPuff; ++I)
    {
        FMesh& Cloud=Parts[I];
        const double R=Random.FRandRange(28.f,34.f);
        const FLinearColor Cream(.95f,.77f,.54f,.98f);
        const FLinearColor Shadow(.43f,.31f,.29f,.98f);
        Oval(Cloud,{0,0,0},{R,R*.91,R*.86},Cream,FRotator::ZeroRotator,12);
        Oval(Cloud,{R*.62,-R*.24,-4},{R*.68,R*.7,R*.68},Down,FRotator::ZeroRotator,10);
        Oval(Cloud,{-R*.16,R*.67,1},{R*.62,R*.6,R*.63},Shadow,FRotator::ZeroRotator,10);
        Oval(Cloud,{R*.61,R*.5,4},{R*.49,R*.47,R*.51},Cream);
        Oval(Cloud,{R*1.57,R*.12,0},{6,6,6},Quill);
    }
}

void Marks(TArray<FMesh>& Parts)
{
    FVector Stations[]={{-555,0,2.4},{-220,0,5},{375,0,2.4}};
    for (int32 I=0; I<3; ++I)
    {
        FVector P=Stations[I];
        if (I==1) Band(Parts[SealMark],P,129,5,LitGold,64);
        else
        {
            Parts[Routes].Cylinder(P-FVector(0,0,1.1),52,1.8,32,DarkStone);
            Band(Parts[Routes],P,51,9,Brass);
            Band(Parts[StartMark+I],P+FVector(0,0,.4),49,5,LitGold);
        }
        for (double Side : {-1.,1.})
        {
            FVector Arrow=P+FVector(0,Side*(I==1 ? 83 : 0),1);
            Parts[Routes].Bar(Arrow+FVector(-12,Side*19,0),Arrow+FVector(12,0,0),8,2,Brass);
            Parts[StartMark+I].Bar(Arrow+FVector(-12,Side*19,1),Arrow+FVector(12,0,1),6,2,LitGold);
        }
    }
    for (int32 I=0; I<2; ++I)
    {
        for (double Side : {-1.,1.})
        {
            FVector P(257-I*38.,0,4);
            Parts[Retry].Bar(P+FVector(21,Side*22,0),P,7,2,Amber);
        }
    }
}
}

void Make(TArray<FMesh>& Parts,int32 Seed,bool bTrial)
{
    Parts.SetNum(bTrial ? Retry+1 : StartMark);
    FRandomStream Random(Seed);
    Medallion(Parts[Seal],Parts[ReadyRim],Random);
    Road(Parts[Routes],Random);
    Cover(Parts[Plinth],Parts[Column],Random);
    Plumage(Parts,Random);
    FMesh& Sign=Parts[Badge];
    Sign.Cylinder({0,0,0},31,2,36,Ink);
    Band(Sign,{0,0,1.25},TimerRadius,6,Iron);
    Pistol(Sign,{0,0,3},1.08,Amber);
    Parts[Slash].Bar({-18,18,6},{18,-18,6},10,2,Ink);
    Parts[Slash].Bar({-18,18,8},{18,-18,8},6,2,FLinearColor(.83f,.065f,.018f,1));
    Band(Parts[Timer],{0,0,2},TimerRadius,6,Amber,TimerSteps,-UE_HALF_PI);
    if (bTrial) Marks(Parts);
}
}
