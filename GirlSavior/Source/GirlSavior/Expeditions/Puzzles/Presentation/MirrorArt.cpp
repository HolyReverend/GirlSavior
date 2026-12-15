#include "Expeditions/Puzzles/Presentation/MirrorArt.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::PuzzleArt
{
namespace MirrorDetail
{
const FVector X(1,0,0), Y(0,1,0), Z(0,0,1);
const FVector OpticalCentre(0,0,100);
const FVector Face = FRotator(35,0,0).Vector();
const FVector Rise = Face ^ Y;
const FVector SidePocket = OpticalCentre - Y * 69;
const FLinearColor Bronze(.26f,.125f,.044f,.60f);
const FLinearColor Chalk(.96f,.96f,.96f,1.f);

FLinearColor Shade(FLinearColor Surface, float Value)
{
    return {Surface.R * Value, Surface.G * Value, Surface.B * Value, Surface.A};
}

int32 Vertex(FMesh& Mesh, FVector Position, FVector Normal, FVector2D UV, FLinearColor Finish)
{
    Mesh.Normals.Add(Normal);
    Mesh.UVs.Add(UV);
    Mesh.Colors.Add(Finish);
    return Mesh.Positions.Add(Position);
}

void SmoothTriangle(FMesh& Mesh, int32 A, int32 B, int32 C)
{
    const FVector Outward = (Mesh.Positions[C]-Mesh.Positions[A]) ^ (Mesh.Positions[B]-Mesh.Positions[A]);
    if ((Outward | Mesh.Normals[A]) < 0.) { Swap(B,C); }
    Mesh.Indices.Append({A,B,C});
}

void JoinRings(FMesh& Mesh, int32 First, int32 Sides, bool bSplitUV = false)
{
    const int32 Pitch = Sides + (bSplitUV ? 1 : 0);
    for (int32 I=0; I<Sides; ++I)
    {
        const int32 A = First + I, B = First + ((I+1) % Pitch);
        SmoothTriangle(Mesh,A,B,B+Pitch);
        SmoothTriangle(Mesh,A,B+Pitch,A+Pitch);
    }
}

// Axial offsets are measured along Axis. Split the metalwork at profile creases.
struct FTurn
{
    FMesh& Mesh;
    FVector Centre, Right, Up, Axis;
    int32 Sides = 20;
    double Aspect = 1.;

    FVector Rim(int32 I) const
    {
        const double Angle = (I%Sides) * UE_DOUBLE_TWO_PI / Sides;
        return Right * (Aspect*FMath::Cos(Angle)) + Up * FMath::Sin(Angle);
    }

    void Band(double R0, double D0, double R1, double D1, FLinearColor Finish) const
    {
        const int32 Start = Mesh.Positions.Num();
        for (int32 End=0; End<=1; ++End)
        {
            for (int32 I=0; I<Sides; ++I)
            {
                const FVector Direction = Rim(I);
                const FVector RadialNormal = Direction + Right * ((Direction | Right) * (1./(Aspect*Aspect)-1.));
                const FVector Normal = (RadialNormal * (D1-D0) + Axis * (R0-R1)).GetSafeNormal();
                const FVector Offset = Direction * (End ? R1 : R0);
                const FVector Point = Centre + Offset + Axis * (End ? D1 : D0);
                Vertex(Mesh, Point, Normal, {(Offset|Right), (Offset|Up)+(End ? D1-D0 : 0.)}, Finish);
            }
        }
        JoinRings(Mesh,Start,Sides);
    }

    void Cap(double Radius, double Depth, FLinearColor Finish, double Sign = 1., bool bPane = false) const
    {
        const FVector Origin = Centre + Axis*Depth;
        const FVector2D CentreUV = bPane ? FVector2D(.5,.5) : FVector2D::ZeroVector;
        const int32 Start = Vertex(Mesh, Origin, Axis*Sign, CentreUV, Finish);
        for (int32 I=0; I<Sides; ++I)
        {
            const FVector Offset = Rim(I);
            const FVector2D UV = bPane ? FVector2D(.5+.5*(Offset|Right)/Aspect,.5-.5*(Offset|Up))
                : FVector2D((Offset|Right)*Radius,(Offset|Up)*Radius);
            Vertex(Mesh, Origin + Offset*Radius, Axis*Sign, UV, Finish);
        }
        for (int32 I=0; I<Sides; ++I) { SmoothTriangle(Mesh,Start,Start+1+I,Start+1+(I+1)%Sides); }
    }

    void Boss(double Radius, double Bottom, double Top, FLinearColor Finish) const
    {
        const double Edge = FMath::Min((Top-Bottom)*.32, Radius*.16);
        Band(Radius,Bottom,Radius,Top-Edge,Finish);
        Band(Radius,Top-Edge,Radius-Edge,Top,Shade(Finish,1.22f));
        Cap(Radius-Edge,Top,Finish);
        Cap(Radius,Bottom,Finish,-1.);
    }
};

void Plinth(FMesh& Mesh, uint32 Seed, double Height)
{
    FRandomStream Wear(static_cast<int32>(Seed));
    Mesh.Box(Z*5,{85,85,10},DarkStone,3.);
    Mesh.Box(Z*(Height*.5),{66,66,Height-9},Shade(Stone,Wear.FRandRange(.68f,.9f)),3.);
    Mesh.Box(Z*(Height-6),{79,79,11},Stone,3.);
    Mesh.Box(Z*(Height-1),{72,72,2},Bronze,.6);
    for (int32 I=0; I<4; ++I)
    {
        const FRotator Rot(0,90*I,0);
        const FVector Side = Rot.Vector();
        Mesh.Box(Side*33+Z*(Height*.5-1),{2,37,Height-24},DarkStone,.6,Rot);
        const double Inset = Wear.FRandRange(10.f,14.f);
        for (double Sign : {-1.,1.})
        {
            const FVector Across = (Z^Side)*Sign;
            Mesh.Bar(Side*34+Across*Inset+Z*(Height*.46),Side*34+Z*(Height-16),4,3,Bronze);
        }
    }
}

void SunTeeth(FMesh& Mesh, FVector Centre, double Radius, int32 Count, uint32 Seed)
{
    FRandomStream Relief(static_cast<int32>(Seed));
    for (int32 I=0; I<Count; ++I)
    {
        const double Angle = I*UE_DOUBLE_TWO_PI/Count;
        const FVector Radial = Y*FMath::Cos(Angle)+Rise*FMath::Sin(Angle);
        const FVector Tangent = Face ^ Radial;
        const FVector Root = Centre + Radial*(Radius-2);
        const FVector Tip = Centre + Radial*(Radius + Relief.FRandRange(7.f,10.f) + (I%2 ? 0. : 5.));
        const FVector Left = Root - Tangent*7, Right = Root + Tangent*7;
        Mesh.Triangle(Left,Tip,Root+Face*4,Face,Brass);
        Mesh.Triangle(Right,Tip,Root+Face*4,Face,Bronze);
        Mesh.Triangle(Left,Right,Tip,-Face,Bronze);
    }
}

void YokeArm(FMesh& Mesh, double Side)
{
    const FVector A(0,0,33), B(0,Side*49,100);
    const FVector StartTangent(0,Side*86,0), EndTangent(0,0,119);
    constexpr int32 Sides = 8;
    for (int32 I=0; I<=10; ++I)
    {
        const double T = I*.1;
        const FVector Centre = FMath::CubicInterp(A,StartTangent,B,EndTangent,T);
        const FVector Direction = FMath::CubicInterpDerivative(A,StartTangent,B,EndTangent,T).GetSafeNormal();
        const FVector Across = Direction ^ X;
        const int32 Ring = Mesh.Positions.Num();
        for (int32 J=0; J<Sides; ++J)
        {
            const double Angle = J*UE_DOUBLE_TWO_PI/Sides;
            const FVector Normal = X*FMath::Cos(Angle)+Across*FMath::Sin(Angle);
            Vertex(Mesh,Centre+Normal*5.2,Normal,{T*96.,J*4.},Brass);
        }
        if (I) { JoinRings(Mesh,Ring-Sides,Sides); }
    }
}

void Sign(FMesh& Mesh, FVector Centre, double Radius, bool bTriangle, bool bFilled)
{
    const int32 Sides = bTriangle ? 3 : 24;
    if (bTriangle) { Centre -= Rise*(Radius*.18); Radius *= 1.22; }
    const FTurn Shape{Mesh,Centre,Rise,Y,Face,Sides};
    if (bFilled) { Shape.Cap(Radius*.96,0,Chalk); }
    else { Shape.Band(Radius,0,Radius*(bTriangle ? .58 : .77),0,Chalk); }
}
}

bool InstallMirrorArt(UProceduralMeshComponent& Target, const FMesh& Mesh, UMaterialInterface* Instance, uint32 Seed)
{
    if (!IsInGameThread() || !IsValid(Instance) || Target.GetNumSections()>1) { return false; }
    const UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Instance);
    const UMaterialInstanceConstant* Asset = Dynamic ? Cast<UMaterialInstanceConstant>(Dynamic->Parent.Get())
        : Cast<UMaterialInstanceConstant>(Instance);
    if (!IsValid(Asset) || !IsValid(Asset->Parent.Get()) || !Mesh.IsValid()) { return false; }
    Configure(Target);
    Target.SetCastShadow(false);
    return InstallSection(Target,Mesh,Instance,static_cast<float>(Seed%65521u))
        && Target.GetMaterial(0)==Instance && Target.GetNumSections()==1;
}

FMesh BuildMirrorBase(uint32 Seed, TConstArrayView<float> DetentYawDegrees)
{
    using namespace MirrorDetail;
    if (DetentYawDegrees.Num()<2 || DetentYawDegrees.Num()>3) { return {}; }
    FMesh Mesh;
    const FTurn Foot{Mesh,{},X,Y,Z,24};
    Foot.Boss(51,0,10,DarkStone);
    Foot.Boss(44,10,13,Bronze);
    Foot.Boss(27,13,19,Brass);
    Foot.Band(21,19,15,28,Iron);
    FRandomStream Wear(static_cast<int32>(Seed));
    // Individual stone voussoirs. A damaged outer corner never reaches the detent surface.
    for (int32 I=0; I<16; ++I)
    {
        const double Angle = I*UE_DOUBLE_TWO_PI/16;
        const FVector Out = X*FMath::Cos(Angle)+Y*FMath::Sin(Angle);
        const FVector Across = Z^Out;
        const FLinearColor Block = Shade(Stone,Wear.FRandRange(.63f,1.04f));
        const double Chip = Wear.FRandRange(.15f,3.8f);
        const FVector A = Out*42-Across*7.7+Z*12, B = Out*42+Across*7.7+Z*12;
        const FVector C = Out*52+Across*9.5+Z*12, D = Out*52-Across*(9.5-Chip)+Z*12;
        const FVector E = Out*(52-Chip)-Across*9.5+Z*12;
        Mesh.Triangle(A,B,C,Z,Block);
        Mesh.Triangle(A,C,D,Z,Block);
        Mesh.Triangle(A,D,E,Z,Block);
        const FVector Corners[] = {A,B,C,D,E,A};
        for (int32 J=0; J<5; ++J)
        {
            const FVector P = Corners[J], Q = Corners[J+1];
            const FVector Normal = Z^(Q-P);
            Mesh.Triangle(P,Q,Q-Z*10,Normal,Block);
            Mesh.Triangle(P,P-Z*10,Q-Z*10,Normal,Block);
        }
    }
    for (float Angle : DetentYawDegrees)
    {
        if (!FMath::IsFinite(Angle)) { return {}; }
        const FRotator Rotation(0,Angle,0);
        Mesh.Box(Rotation.Vector()*44+Z*13.4,{20,14,2},DarkStone,.4,Rotation);
        Mesh.Box(Rotation.Vector()*49+Z*14.5,{10,9,2},Ivory,.4,Rotation);
    }
    return Mesh;
}

FMesh BuildMirrorFrame(uint32 Seed)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    FTurn{Mesh,{},X,Y,Z}.Boss(17,26,38,Bronze);
    const FTurn Frame{Mesh,OpticalCentre,Y,Z,X,36,.695};
    Frame.Band(55,-5,55,5,Bronze);
    Frame.Band(46,4,46,-4,Iron);
    for (double Side : {-1.,1.})
    {
        YokeArm(Mesh,Side);
        const FTurn Axle{Mesh,OpticalCentre,X,Z,Y*Side,12};
        Axle.Boss(9,36,55,Bronze);
        Axle.Boss(6,54,59,Brass);
        const FTurn Lip{Mesh,OpticalCentre,Y,Z,X*Side,36,.695};
        Lip.Band(55,5,52,7,Brass);
        Lip.Band(52,7,48,7,Bronze);
        Lip.Band(48,7,46,4,Iron);
        const int32 Count = 2 + Seed%3;
        for (int32 I=0; I<Count; ++I)
        {
            const double Offset = (I-(Count-1)*.5)*7.;
            Mesh.Box(OpticalCentre+Z*(53.-Offset*Offset*.018)+Y*Offset+X*(Side*6),{4,3,7},Brass,.6,
                FRotator(0,0,Offset*2.));
        }
    }
    return Mesh;
}

FMesh BuildMirrorGlass()
{
    using namespace MirrorDetail;
    FMesh Mesh;
    for (double Side : {-1.,1.})
    {
        FTurn{Mesh,OpticalCentre,Y*Side,Z,X*Side,36,.695}.Cap(46.1,4.05,Glass,1.,true);
    }
    return Mesh;
}

FMesh BuildMirrorRim()
{
    using namespace MirrorDetail;
    FMesh Mesh;
    for (double Side : {-1.,1.})
    {
        FTurn{Mesh,OpticalCentre,Y,Z,X*Side,36,.695}.Band(51,7.15,48.5,7.15,Chalk);
    }
    return Mesh;
}

FMesh BuildMirrorPointer()
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Mesh.Triangle({51,0,19.5},{25,-12,19.5},{25,12,19.5},Z,Chalk);
    Mesh.Box({23,0,19},{10,9,3},Chalk,.6);
    return Mesh;
}

FMesh BuildMirrorLatch()
{
    using namespace MirrorDetail;
    FMesh Mesh;
    const FTurn Halo{Mesh,Z*5,X,Y,Z,48};
    Halo.Band(61,0,57,0,Chalk);
    for (int32 I=0; I<12; ++I)
    {
        const FVector Out = Halo.Rim(I*4);
        const FVector Across = Z^Out;
        const FVector Root = Halo.Centre + Out*61;
        if (I%3 == 0)
        {
            const FVector Waist = Halo.Centre + Out*68;
            const FVector Tip = Halo.Centre + Out*76;
            Mesh.Triangle(Root,Waist-Across*6,Tip,Z,Chalk);
            Mesh.Triangle(Root,Waist+Across*6,Tip,Z,Chalk);
        }
        else
        {
            Mesh.Triangle(Root-Across*3,Root+Across*3,Root+Out*(I%2 ? 11. : 8.),Z,Chalk);
        }
    }
    return Mesh;
}

FMesh BuildMirrorSignBacking(EMirrorSignBacking Kind)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    // Keep an unlit layer between the torch-lit recess and its independent cue meshes.
    const FTurn Dial{Mesh,OpticalCentre,Y,Rise,Face,28};
    switch (Kind)
    {
    case EMirrorSignBacking::Lamp:
        Dial.Cap(27,5.5,Chalk);
        break;
    case EMirrorSignBacking::Receiver:
        Dial.Cap(31,5.3,Chalk);
        FTurn{Mesh,SidePocket,Y,Rise,Face,20}.Cap(21,6.5,Chalk);
        break;
    case EMirrorSignBacking::Reset:
        FTurn{Mesh,Z*80,Y,Rise,Face,28}.Cap(31,8.5,Chalk);
        break;
    }
    return Mesh;
}

FMesh BuildMirrorLamp(uint32 Seed, bool bSigned)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Plinth(Mesh,Seed,51);
    const FTurn Pedestal{Mesh,{},X,Y,Z,16};
    Pedestal.Boss(24,51,59,Bronze);
    Pedestal.Band(17,59,11,65,Brass);
    Pedestal.Band(11,65,12,76,Iron);
    if (bSigned)
    {
        const FTurn Dial{Mesh,OpticalCentre,Y,Rise,Face,28};
        Dial.Boss(35,-7,4,Bronze);
        Dial.Band(35,4,32,8,Brass);
        Dial.Band(32,8,29,8,Bronze);
        Dial.Band(29,8,27,5,Brass);
        Dial.Cap(27,5,DarkStone);
        for (double Sign : {-1.,1.})
        {
            FTurn{Mesh,OpticalCentre,X,Z,Y*Sign,10}.Boss(6,33,40,Brass);
        }
    }
    else
    {
        Pedestal.Band(12,76,24,84,Bronze);
        Pedestal.Band(24,84,21,86,Brass);
        for (int32 I=0; I<8; ++I)
        {
            const FVector Out = FRotator(0,45*I,0).Vector();
            const FVector Across = Z^Out;
            const FVector Root = Out*23+Z*83, Tip = Out*29+Z*100;
            Mesh.Triangle(Root-Across*6,Tip,Root+Out*3,Out-Across,Brass);
            Mesh.Triangle(Root+Across*6,Tip,Root+Out*3,Out+Across,Bronze);
            Mesh.Triangle(Root-Across*6,Tip,Root+Across*6,-Out,Brass);
        }
    }
    return Mesh;
}

FMesh BuildMirrorLampCore(bool bSigned, bool bTriangle)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    if (bSigned) { Sign(Mesh,OpticalCentre+Face*6,24,bTriangle,false); }
    else
    {
        const FTurn Gem{Mesh,OpticalCentre,X,Y,Z,8};
        for (int32 I=0; I<Gem.Sides; ++I)
        {
            const FVector A = OpticalCentre+Gem.Rim(I)*26, B = OpticalCentre+Gem.Rim(I+1)*26;
            const FVector Crown = OpticalCentre+(Gem.Rim(I)+Gem.Rim(I+1))*8+Z*19;
            const FVector Next = OpticalCentre+(Gem.Rim(I+1)+Gem.Rim(I+2))*8+Z*19;
            Mesh.Triangle(A,B,Crown,Z,Shade(Chalk,I%2 ? .72f : .91f));
            Mesh.Triangle(Crown,Next,B,Z,Shade(Chalk,.53f));
            Mesh.Triangle(Crown,Next,OpticalCentre+Z*29,Z,Chalk);
            Mesh.Triangle(A,B,OpticalCentre-Z*26,-Z,Shade(Chalk,.65f));
        }
    }
    return Mesh;
}

FMesh BuildMirrorReceiver(uint32 Seed)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Plinth(Mesh,Seed,45);
    Mesh.Box({-5,0,66},{29,36,51},Bronze,4.);
    const FTurn Socket{Mesh,OpticalCentre,Y,Rise,Face,28};
    Socket.Boss(40,-13,4,Iron);
    Socket.Band(40,4,37,8,Bronze);
    Socket.Band(37,8,33,8,Brass);
    Socket.Band(33,8,31,5,Bronze);
    Socket.Cap(31,5,DarkStone);
    SunTeeth(Mesh,OpticalCentre,40,14,Seed);
    Mesh.Bar(OpticalCentre-Face*6,SidePocket-Face*6,16,9,Iron);
    const FTurn Pocket{Mesh,SidePocket,Y,Rise,Face,20};
    Pocket.Boss(24,-9,4,Bronze);
    Pocket.Band(24,4,21,6,Brass);
    Pocket.Cap(21,6,DarkStone);
    return Mesh;
}

FMesh BuildMirrorRequiredSign(bool bTriangle)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Sign(Mesh,OpticalCentre+Face*6,27,bTriangle,false);
    return Mesh;
}

FMesh BuildMirrorIncomingSign(bool bTriangle)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Sign(Mesh,SidePocket+Face*7,18,bTriangle,false);
    return Mesh;
}

FMesh BuildMirrorMismatch()
{
    using namespace MirrorDetail;
    FMesh Mesh;
    const FVector Centre = OpticalCentre + Face*8;
    for (double Side : {-1.,1.})
    {
        const FVector Diagonal = (Rise+Y*Side)*8;
        Mesh.Bar(Centre-Diagonal,Centre+Diagonal,5,5,Chalk);
    }
    return Mesh;
}

FMesh BuildMirrorFill(bool bTriangle)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Sign(Mesh,OpticalCentre+Face*5.6,27,bTriangle,true);
    return Mesh;
}

FMesh BuildMirrorDummyBase(uint32 Seed)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Mesh.Box(Z*4,{58,65,8},Wood,2);
    Mesh.Box(Z*29,{13,13,51},Wood,1.);
    for (double Side : {-1.,1.})
    {
        Mesh.Bar({0,24*Side,6},{0,0,38},9,8,Wood);
        Mesh.Box({0,23*Side,8},{54,6,4},Bronze,.6);
    }
    FTurn{Mesh,Z*MirrorDummyPivotZCm,X,Z,Y,12}.Boss(9,-13,13,Seed%2 ? Iron : Bronze);
    return Mesh;
}

FMesh BuildMirrorDummy(uint32 Seed)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    FRandomStream Straw(static_cast<int32>(Seed));
    const FLinearColor Hemp(.55f,.34f,.15f,.36f);
    const FLinearColor Rust(.35f,.081f,.041f,.22f);
    const FTurn Torso{Mesh,{},X,Y,Z,20};
    Torso.Boss(10,-2,14,Wood);
    Torso.Band(23,8,18,24,Hemp);
    Torso.Band(18,24,24,53,Hemp);
    Torso.Band(24,53,11,63,Hemp);
    Torso.Boss(12,60,67,Rust);
    Torso.Boss(20,19,24,Bronze);
    Torso.Band(10,65,20,73,Hemp);
    Torso.Band(20,73,21,88,Hemp);
    Torso.Band(21,88,16,95,Hemp);
    Torso.Cap(16,95,Hemp);
    for (int32 I=0; I<20; ++I)
    {
        const FVector Radial = Torso.Rim(I);
        const FVector A = Torso.Rim(I+1)*21+Z*15, B = Radial*21+Z*15;
        const FVector Tip = (Torso.Rim(I+1)+Radial)*12+Z*Straw.FRandRange(-4.f,5.f);
        Mesh.Triangle(A,B,Tip,Radial,Shade(Hemp,Straw.FRandRange(.76f,1.22f)));
        Mesh.Triangle(A,B,Tip,-Radial,Wood);
    }
    for (double Side : {-1.,1.})
    {
        const FTurn Arm{Mesh,Z*51,X,Z,Y*Side,12};
        Arm.Boss(9,17,50,Hemp);
        Arm.Boss(10,38,43,Rust);
        for (int32 I=0; I<12; ++I)
        {
            Mesh.Triangle(Arm.Centre+Arm.Axis*48+Arm.Rim(I)*9,Arm.Centre+Arm.Axis*48+Arm.Rim(I+1)*9,
                Arm.Centre+Arm.Axis*Straw.FRandRange(54.f,60.f)+Arm.Rim(I)*12,Arm.Rim(I),Hemp);
        }
        FTurn{Mesh,{18,Side*7,80},Y,Z,X,8}.Boss(2.7,-2,3,DarkStone);
    }
    Mesh.Bar({20,-5,74},{21,5,73},2,2,Wood);
    const FTurn Target{Mesh,{22,0,46},Y,Z,X,20};
    Target.Boss(14,-6,2,Hemp);
    Target.Band(13,2.4,9,2.4,Rust);
    Target.Cap(5,2.4,Rust);
    const FVector HatCentre = Z*92;
    const FRotator Tilt(-5,0,Straw.FRandRange(-10.f,-4.f));
    const FTurn Hat{Mesh,HatCentre,Tilt.RotateVector(X),Tilt.RotateVector(Y),Tilt.RotateVector(Z),24};
    Hat.Band(16,-2,38,-3,Wood);
    Hat.Band(38,-3,38,0,Hemp);
    Hat.Band(38,0,19,5,Hemp);
    Hat.Band(19,5,17,10,Rust);
    Hat.Band(17,10,11,19,Hemp);
    Hat.Cap(11,19,Hemp);
    return Mesh;
}

FMesh BuildMirrorVase(uint32 Seed)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    BuildVase(Mesh,false,Seed);
    // Keep the existing bilateral handles broadside and put the hairline on the far side.
    const FRotator Turn(0,-45,0);
    for (FVector& Point : Mesh.Positions) { Point = Turn.RotateVector(Point)+Z*(MirrorVaseLipZCm-85); }
    for (FVector& Normal : Mesh.Normals) { Normal = Turn.RotateVector(Normal); }
    // Keep this pedestal quiet under the patterned belly and its pair of curved handles.
    const double Height = MirrorVaseLipZCm-85;
    Mesh.Box(Z*5,{85,85,10},DarkStone,3.);
    Mesh.Box(Z*(Height*.5),{66,66,Height-9},Stone,3.);
    Mesh.Box(Z*(Height-6),{79,79,11},DarkStone,3.);
    Mesh.Box(Z*(Height-1),{72,72,2},Bronze,.6);
    const FTurn Decoration{Mesh,{},X,Y,Z,28};
    const FLinearColor Glaze(.055f,.107f,.14f,.22f);
    Decoration.Band(34.4,91,34.4,96,Glaze);
    Decoration.Band(33.7,101,32.2,107,Glaze);
    for (int32 I=0; I<14; ++I)
    {
        const FVector Out = Decoration.Rim(I*2);
        const FVector Centre = Out*34.7 + Z*98.5, Across = (Z^Out)*5;
        Mesh.Triangle(Centre-Across,Centre+Across,Centre+Z*5,Out,Brass);
        Mesh.Triangle(Centre-Across,Centre+Across,Centre-Z*5,Out,Brass);
    }
    return Mesh;
}

FMesh BuildMirrorDust(uint32 Seed)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    FRandomStream Scatter(static_cast<int32>(Seed));
    for (int32 I=0; I<14; ++I)
    {
        const FVector Centre = FRotator(0,I*137.5,0).Vector()*(4+1.4*I)+Z*Scatter.FRandRange(2.f,34.f);
        const double Size = Scatter.FRandRange(1.3f,4.2f);
        const FTurn Speck{Mesh,Centre,X,Y,Z,4};
        for (int32 J=0; J<4; ++J)
        {
            for (double Sign : {-1.,1.})
            {
                Mesh.Triangle(Centre+Speck.Rim(J)*Size,Centre+Speck.Rim(J+1)*Size,
                    Centre+Z*(Sign*Size),Z*Sign,Chalk);
            }
        }
    }
    return Mesh;
}

FMesh BuildMirrorPlate(uint32 Seed)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Plinth(Mesh,Seed,46);
    Mesh.Box({-6,0,72},{18,22,55},Iron,2.);
    Mesh.Box(OpticalCentre,{16,103,71},Bronze,4.);
    Mesh.Box(OpticalCentre+X*8,{5,93,61},DarkStone,1.);
    for (double Side : {-1.,1.})
    {
        for (double End : {-1.,1.})
        {
            FTurn{Mesh,{10,Side*40,100+End*24},Y,Z,X,10}.Boss(4,-1,3,Brass);
        }
    }
    return Mesh;
}

FMesh BuildMirrorReset(uint32 Seed)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Plinth(Mesh,Seed,53);
    const FTurn Pedestal{Mesh,{},X,Y,Z,20};
    Pedestal.Boss(18,53,76,Iron);
    const FTurn Dial{Mesh,Z*80,Y,Rise,Face,28};
    Dial.Boss(36,-10,5,Brass);
    Dial.Boss(32,5,8,DarkStone);
    return Mesh;
}

FMesh BuildMirrorRewind()
{
    using namespace MirrorDetail;
    FMesh Mesh;
    const FVector Origin = Z*80+Face*9;
    const FTurn Dial{Mesh,Origin,Y,Rise,Face,24};
    for (int32 I=10; I<29; ++I)
    {
        const FVector A = Dial.Rim(I), B = Dial.Rim(I+1);
        Mesh.Triangle(Origin+A*23,Origin+B*23,Origin+B*16,Face,Chalk);
        Mesh.Triangle(Origin+A*23,Origin+A*16,Origin+B*16,Face,Chalk);
    }
    Mesh.Triangle(Origin+Rise*10+Y*6,Origin+Rise*27+Y*7,Origin+Rise*20-Y*12,Face,Chalk);
    return Mesh;
}

FMesh BuildMirrorGuide(double LengthCm, bool bToChest)
{
    using namespace MirrorDetail;
    if (!FMath::IsFinite(LengthCm) || LengthCm < 1. || LengthCm > 4000.) { return {}; }
    FMesh Mesh;
    const double Height = bToChest ? 2.8 : 1.9;
    const double HalfWidth = bToChest ? 2.6 : 1.6;
    const FVector A(0,-HalfWidth,Height), B(0,HalfWidth,Height), Span(LengthCm,0,0);
    const FLinearColor Finish = bToChest ? Chalk : Bronze;
    Mesh.Triangle(A,B,A+Span,Z,Finish);
    Mesh.Triangle(A+Span,B+Span,B,Z,Finish);
    if (bToChest)
    {
        for (double Distance=58.; Distance<LengthCm-18.; Distance+=88.)
        {
            const FVector Point(Distance,0,Height+.3);
            Mesh.Triangle(Point+X*12,Point-Y*11,Point+Y*11,Z,Chalk);
        }
    }
    return Mesh;
}

FMesh BuildMirrorBeam(double LengthCm, double StartRadiusCm, double EndRadiusCm)
{
    using namespace MirrorDetail;
    if (!FMath::IsFinite(LengthCm+StartRadiusCm+EndRadiusCm) || LengthCm < 1. || LengthCm > 4000.
        || StartRadiusCm < .05 || EndRadiusCm < .05 || StartRadiusCm > 100. || EndRadiusCm > 100.) { return {}; }
    FMesh Mesh;
    constexpr int32 Sides = 16;
    const FTurn Beam{Mesh,{},Y,Z,X,Sides};
    for (int32 End=0; End<=1; ++End)
    {
        for (int32 I=0; I<=Sides; ++I)
        {
            const FVector Radial = Beam.Rim(I);
            const FVector Point = End ? X*LengthCm+Radial*EndRadiusCm : Radial*StartRadiusCm;
            Vertex(Mesh,Point,Radial,{double(End),double(I)/Sides},Chalk);
        }
    }
    JoinRings(Mesh,0,Sides,true);
    return Mesh;
}

FMesh BuildMirrorBead(bool bTriangle)
{
    using namespace MirrorDetail;
    FMesh Mesh;
    Sign(Mesh,{},14,bTriangle,false);
    return Mesh;
}
}
