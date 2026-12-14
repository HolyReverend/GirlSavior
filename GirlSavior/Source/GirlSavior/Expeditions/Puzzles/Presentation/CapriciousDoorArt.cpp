#include "Expeditions/Puzzles/Presentation/CapriciousDoorArt.h"

#include "Expeditions/Puzzles/CapriciousDoorLap.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::CapriciousDoor
{
namespace Sculpture
{
using namespace GirlSavior::PuzzleArt;
const FLinearColor Bronze(.51f,.262f,.111f,.60f);
const FLinearColor Honey(.74f,.414f,.148f,.60f);
const FLinearColor Chestnut(.245f,.102f,.035f,.60f);
const FLinearColor Socket(.044f,.022f,.019f,.60f);
const FLinearColor Slate(.146f,.117f,.126f,.05f);
const FLinearColor Thread(.295f,.156f,.057f,1.f);
const FLinearColor Copper(.6f,.306f,.073f,1.f);
const FLinearColor Fault(.9f,.24f,.08f,1.f);
// M_CapriciousFootprint reads alpha as the inlay layer, independently of opacity.
const FLinearColor BlackEnamel(.008f,.005f,.009f,0.f);
const FLinearColor SoleFinish(.078f,.049f,.036f,.25f);
const FLinearColor Tread(.72f,.435f,.17f,.5f);
const FLinearColor Inlay(.86f,.54f,.225f,.75f);
const FVector Up = FVector::UpVector;

FLinearColor Shade(FLinearColor Color, float Value)
{
    return {Color.R*Value,Color.G*Value,Color.B*Value,Color.A};
}

struct FSample
{
    FVector Point;
    FVector Normal;
};

// At a deep crease retain a hard facet instead of interpolating through the back of the surface.
void Smooth(FMesh& Mesh, FSample A, FSample B, FSample C, FLinearColor Finish)
{
    const int32 First = Mesh.Positions.Num();
    Mesh.Triangle(A.Point,B.Point,C.Point,A.Normal+B.Normal+C.Normal,Finish);
    if (Mesh.Positions.Num() != First+3) { return; }
    if (Mesh.Positions[First+1] != B.Point) { Swap(B,C); }
    int32 Index = First;
    for (const FSample& Sample : {A,B,C})
    {
        if ((Mesh.Normals[Index] | Sample.Normal) > .52) { Mesh.Normals[Index] = Sample.Normal; }
        ++Index;
    }
}

void Oval(FMesh& Mesh, FVector Center, FVector Radii, FLinearColor Finish, int32 Sides = 8, int32 Rows = 4)
{
    const auto Sample = [&](int32 Side, int32 Row)
    {
        const double Longitude = UE_DOUBLE_TWO_PI*(Side%Sides)/Sides;
        const double Latitude = UE_DOUBLE_PI*(double(Row)/Rows-.5);
        const FVector Unit(FMath::Cos(Longitude)*FMath::Cos(Latitude),
            FMath::Sin(Longitude)*FMath::Cos(Latitude),FMath::Sin(Latitude));
        return FSample{Center+Radii*Unit,(Unit/Radii).GetSafeNormal()};
    };
    for (int32 Row = 0; Row < Rows; ++Row)
    {
        for (int32 Side = 0; Side < Sides; ++Side)
        {
            const auto A = Sample(Side,Row), B = Sample(Side+1,Row);
            const auto C = Sample(Side+1,Row+1), D = Sample(Side,Row+1);
            if (Row > 0) { Smooth(Mesh,A,B,C,Finish); }
            if (Row+1 < Rows) { Smooth(Mesh,A,C,D,Finish); }
        }
    }
}

struct FLock
{
    FVector Point;
    double Radius;
};

// Hermite interpolation keeps a continuous centre line. Transport the cross section through
// each turn so even a lock curling back on itself keeps the same fluted highlight.
template <int32 N>
void Sweep(FMesh& Mesh, const FLock (&Knots)[N], FLinearColor Color, int32 Sides = 6)
{
    constexpr int32 Last = (N-1)*2;
    FVector Centers[Last+1], Tangents[Last+1];
    double Radii[Last+1];
    const auto Slope = [&](int32 I)
    {
        return (Knots[FMath::Min(I+1,N-1)].Point-Knots[FMath::Max(0,I-1)].Point)
            * (I == 0 || I == N-1 ? 1. : .5);
    };
    for (int32 I = 0; I <= Last; ++I)
    {
        const int32 K = FMath::Min(I/2,N-2);
        const double T = I*.5-K;
        Centers[I] = FMath::CubicInterp(Knots[K].Point,Slope(K),Knots[K+1].Point,Slope(K+1),T);
        Tangents[I] = FMath::CubicInterpDerivative(Knots[K].Point,Slope(K),Knots[K+1].Point,Slope(K+1),T).GetSafeNormal();
        Radii[I] = FMath::Lerp(Knots[K].Radius,Knots[K+1].Radius,T);
    }
    FVector U,V;
    Tangents[0].FindBestAxisVectors(U,V);
    FSample Sections[2][8];
    check(Sides >= 3 && Sides <= 8);
    for (int32 I = 0; I <= Last; ++I)
    {
        U = (U-Tangents[I]*(U|Tangents[I])).GetSafeNormal();
        V = Tangents[I]^U;
        const int32 Before = FMath::Max(0,I-1), After = FMath::Min(Last,I+1);
        const double Taper = (Radii[After]-Radii[Before])/FVector::Distance(Centers[After],Centers[Before]);
        auto& Row = Sections[I%2];
        for (int32 J = 0; J < Sides; ++J)
        {
            const double Angle = UE_DOUBLE_TWO_PI*J/Sides;
            const FVector Out = U*FMath::Cos(Angle)+V*FMath::Sin(Angle);
            Row[J] = {Centers[I]+Out*Radii[I],(Out-Tangents[I]*Taper).GetSafeNormal()};
        }
        for (int32 J = 0; J < Sides; ++J)
        {
            const int32 K = (J+1)%Sides;
            if (I == 0 || I == Last)
            {
                Mesh.Triangle(Centers[I],Row[J].Point,Row[K].Point,I ? Tangents[I] : -Tangents[I],Color);
            }
            if (I > 0)
            {
                const auto& Prev = Sections[1-I%2];
                const auto Tint = Shade(Color,J == 0 ? 1.2f : J == 3 ? .75f : 1.f);
                Smooth(Mesh,Prev[J],Prev[K],Row[K],Tint);
                Smooth(Mesh,Prev[J],Row[K],Row[J],Tint);
            }
        }
    }
}

void Portrait(FMesh& Mesh, FRandomStream& Wear)
{
    Oval(Mesh,{0,0,0},{32,35,34},Bronze,14,8);
    Oval(Mesh,{19,0,-18},{15,21,14},Bronze);
    Oval(Mesh,{32,0,-18},{4,8,2.4},Socket,6,3);
    Oval(Mesh,{33,0,-20},{4,6,2.5},Honey,6,3);
    Oval(Mesh,{31,0,2},{6,5,13},Bronze);
    Oval(Mesh,{36,0,-2},{9,8,7.5},Honey);
    Oval(Mesh,{-9,0,9},{30,37,29},Chestnut,10,5);
    for (double S : {-1.,1.})
    {
        Oval(Mesh,{23,17*S,-5},{10,13,12},Bronze);
        Oval(Mesh,{1,34*S,0},{7,6,10},Bronze,6,4);
        Oval(Mesh,{6,35*S,1},{3,3,6},Chestnut,6,3);
        Oval(Mesh,{28,13*S,6},{4,10,5},Socket);
        Oval(Mesh,{30,13*S,6},{3,8,3},Honey,6,3);
        Oval(Mesh,{33,11*S,6},{1.6,2.6,3},Socket,6,3);
        const double Arch = S > 0 ? 5. : 0.;
        Sweep(Mesh,{{{33,3*S,11},2.4},{{29,14*S,14+Arch},4.6},{{21,26*S,14+Arch},.9}},Chestnut);
        Sweep(Mesh,{{{37,0,-10},3.7},{{38,10*S,-10},5.8},{{35,23*S,-14},4.2},
            {{32,32*S,-10},2.6},{{32,31*S,-5},.6}},Chestnut);
        Sweep(Mesh,{{{41,3*S,-8},1.3},{{42,12*S,-8},1.5},{{37,24*S,-12},.5}},Honey,5);
        const double Rise = Wear.FRandRange(-1.5f,1.5f);
        Sweep(Mesh,{{{13,6*S,28},9},{{14,22*S,28+Rise},10},{{10,36*S,18},7},
            {{1,40*S,17},4},{{-6,41*S,22},.9}},Chestnut,7);
        Sweep(Mesh,{{{10,29*S,21},5},{{4,35*S,13},6},{{-9,38*S,9},4},
            {{-17,37*S,15},.7}},Bronze);
        Sweep(Mesh,{{{-7,27*S,25},8},{{-19,28*S,14},9},{{-23,26*S,-1},6},
            {{-16,26*S,-9},1.5}},Chestnut);
    }
    for (int32 I = -1; I <= 1; ++I)
    {
        const double Y = I*12.;
        Sweep(Mesh,{{{18,Y-6,22},6},{{23,Y-4,33},8},{{13,Y,42-I*2.},9},
            {{-8,Y+3,39},7},{{-25,Y+4,26},2}},I == 0 ? Bronze : Chestnut,7);
    }
    const FQuat Lift = FRotator(20,0,0).Quaternion();
    for (FVector& P : Mesh.Positions) { P = Lift.RotateVector(P)+FVector(0,0,155); }
    for (FVector& N : Mesh.Normals) { N = Lift.RotateVector(N); }
}

void Quad(FMesh& Mesh, FVector A, FVector B, FVector C, FVector D, FVector Out, FLinearColor Color)
{
    Mesh.Triangle(A,B,C,Out,Color);
    Mesh.Triangle(A,C,D,Out,Color);
}

void ChippedCornice(FMesh& Mesh, FRandomStream& Wear)
{
    // Break the upper arris itself. Each chip takes a larger bite from both neighbouring faces.
    const FVector Corners[] = {{48,-52,0},{48,52,0},{-48,52,0},{-48,-52,0}};
    for (int32 Side=0; Side<4; ++Side)
    {
        const FVector A = Corners[Side], B = Corners[(Side+1)%4];
        const FVector Out = ((B-A)^Up).GetSafeNormal();
        const FVector InsetA = A*FVector(45.5/48.,49.5/52.,1.);
        const FVector InsetB = B*FVector(45.5/48.,49.5/52.,1.);
        Quad(Mesh,InsetA+Up*62.,InsetB+Up*62.,B+Up*64.5,A+Up*64.5,Out-Up,Slate);
        Mesh.Triangle(Up*62.,InsetA+Up*62.,InsetB+Up*62.,-Up,DarkStone);
        FVector PrevBase = A+Up*64.5, PrevEdge = A+Up*71.5, PrevCap = InsetA+Up*74.;
        const int32 Chips = Side == 0 ? 3 : 0;
        for (int32 I=0; I<=Chips*3; ++I)
        {
            const double T = I == Chips*3 ? 1. :
                (.48+I/3+(I%3-1)*.18+Wear.FRandRange(-.015f,.015f))/Chips;
            const double Bite = I%3 == 1 ? Wear.FRandRange(1.7f,4.4f) : 0.;
            const FVector Base = FMath::Lerp(A,B,T)+Up*64.5;
            const FVector Edge = Base+Up*(7.-Bite);
            const FVector Cap = FMath::Lerp(InsetA,InsetB,T)+Up*74.-Out*Bite;
            Quad(Mesh,PrevBase,Base,Edge,PrevEdge,Out,Stone);
            Quad(Mesh,PrevEdge,Edge,Cap,PrevCap,Out+Up,
                Bite > 0. ? Slate : Shade(Stone,Wear.FRandRange(1.04f,1.3f)));
            Mesh.Triangle(Up*74.,PrevCap,Cap,Up,Stone);
            PrevBase = Base;
            PrevEdge = Edge;
            PrevCap = Cap;
        }
    }
}

void Pedestal(FMesh& Mesh, FRandomStream& Wear)
{
    Mesh.Box({0,0,7},{98,106,14},Slate,3);
    Mesh.Box({0,0,17},{88,96,7},Stone);
    Mesh.Box({0,0,39},{76,84,41},DarkStone,3);
    Mesh.Box({0,0,59},{86,94,8},Chestnut);
    ChippedCornice(Mesh,Wear);
    for (double S : {-1.,1.})
    {
        Mesh.Box({0,36*S,39},{84,13,39},Slate,2.5);
    }
    Mesh.Box({39,0,39},{5,49,28},Slate);
    Mesh.Box({43,0,39},{5,15,15},Brass,1.1,{0,0,45});
    Mesh.Box({46,0,39},{2,8,8},Honey,.3,{0,0,45});
    Mesh.Cylinder({0,0,76},33,6,12,Chestnut);
    Oval(Mesh,{0,0,96},{24,39,22},Chestnut,10,5);
    Oval(Mesh,{0,0,118},{18,19,21},Bronze);
    for (double S : {-1.,1.})
    {
        Sweep(Mesh,{{{24,9*S,90},2},{{20,23*S,108},6},{{7,39*S,116},4},{{-7,44*S,113},1}},Honey);
        Sweep(Mesh,{{{22,2*S,108},3},{{26,7*S,98},5},{{28,12*S,86},6}},Brass,5);
    }
    Sweep(Mesh,{{{25,0,111},3},{{30,0,97},5},{{33,0,82},6}},Honey,5);
    Oval(Mesh,{25,0,109},{6,9,7},Honey);
}

// Cut silhouette repeated exactly on both enamel tablets. Local X is depth and Z is up.
void Cameo(FMesh& Mesh, FVector Where, double Size, int32 FirstMotif)
{
    const int32 First = Mesh.Positions.Num();
    Mesh.Box({0,0,0},{6,66,74},Brass,1.3);
    Mesh.Box({3,0,0},{3,59,67},Socket,.6);
    const FVector2D Edge[] = {{20,-23},{20,-17},{13,-16},{22,-8},{9,-4},{14,3},
        {20,9},{16,11},{17,17},{10,18},{7,24},{0,26}};
    for (int32 I=1; I<UE_ARRAY_COUNT(Edge); ++I)
    {
        const auto A = Edge[I-1], B = Edge[I];
        const FVector L(5,-A.X,A.Y), R(5,A.X,A.Y), T(5,B.X,B.Y);
        Mesh.Triangle(L,R,T,FVector::ForwardVector,Copper);
        if (B.X > 0) { Mesh.Triangle(L,T,{5,-B.X,B.Y},FVector::ForwardVector,Copper); }
    }
    for (double S : {-1.,1.})
    {
        Mesh.Triangle({5.5,0,4},{5.5,12*S,6},{5.5,6*S,1},FVector::ForwardVector,Socket);
        Mesh.Triangle({5.5,1*S,12},{5.5,12*S,14},{5.5,5*S,9},FVector::ForwardVector,Socket);
        for (int32 I=0; I<4; ++I)
        {
            const double Z = -24+I*16;
            const double Width = (FirstMotif+I)%2 ? 3. : 2.;
            Quad(Mesh,{5,25*S,Z-5},{5,25*S+Width,Z},{5,25*S,Z+5},{5,25*S-Width,Z},
                FVector::ForwardVector,Brass);
        }
    }
    const FQuat Tilt = FRotator(29,-135,0).Quaternion();
    for (int32 I=First; I<Mesh.Positions.Num(); ++I)
    {
        Mesh.Positions[I] = Where+Tilt.RotateVector(Mesh.Positions[I]*Size);
        Mesh.Normals[I] = Tilt.RotateVector(Mesh.Normals[I]);
    }
}

void Stripe(FMesh& Mesh, FVector A, FVector B, double Width, FLinearColor Finish)
{
    const FVector Side = ((B-A)^Up).GetSafeNormal()*(Width*.5);
    Quad(Mesh,A-Side,A+Side,B+Side,B-Side,Up,Finish);
}

void Guide(FMesh& Mesh, FVector ToPlaque, FRandomStream& Wear)
{
    const int32 Motif = Wear.RandRange(0,1);
    Cameo(Mesh,{0,0,259},.77,Motif);
    Cameo(Mesh,ToPlaque+Up*77.,1.2,Motif);
    Mesh.Box(ToPlaque+Up*29.,{14,14,58},Chestnut);
    Mesh.Box(ToPlaque+Up*5.,{36,36,10},Slate);
    const FVector Along = ToPlaque.GetSafeNormal2D();
    for (double D=RadiusCm+54.; D<ToPlaque.Size2D()-44.; D+=44.)
    {
        const FVector A = Along*D+Up*2.35;
        Stripe(Mesh,A,A+Along*29.,6.,Thread);
    }
}

void Band(FMesh& Mesh, double Radius, double Width, double Height, FLinearColor Finish, int32 Segments)
{
    const auto P = [=](int32 I, double Offset)
    {
        const double Angle = UE_DOUBLE_TWO_PI*(I%Segments)/Segments;
        return FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(Radius+Offset)+Up*Height;
    };
    for (int32 I=0; I<Segments; ++I)
    {
        Quad(Mesh,P(I,-Width*.5),P(I,Width*.5),P(I+1,Width*.5),P(I+1,-Width*.5),Up,Finish);
    }
}

FRotator PrintRotation(int32 Index, int32 Direction)
{
    return FRotator(0,90.*Direction+360.*Index/PrintCount,0);
}

void Print(FMesh& Mesh, int32 Index, int32 Direction, FRandomStream& Wear)
{
    const FVector Center = PrintOffset(Index);
    const FQuat Turn = PrintRotation(Index,Direction).Quaternion();
    const auto P = [&](double X, double Y, double Z = 2.8) { return Center+Turn.RotateVector({X,Y,Z}); };

    // Draw the halo first. Its RG channels carry local coordinates for radial falloff.
    const int32 HaloStart = Mesh.Positions.Num();
    Quad(Mesh,P(-55,-44,2.55),P(55,-44,2.55),P(55,44,2.55),P(-55,44,2.55),Up,FLinearColor::Black);
    for (int32 I=HaloStart; I<Mesh.Positions.Num(); ++I)
    {
        const FVector Local = Turn.UnrotateVector(Mesh.Positions[I]-Center);
        Mesh.Colors[I] = FLinearColor(Local.X > 0. ? 1.f : 0.f,Local.Y > 0. ? 1.f : 0.f,0.f,1.f);
    }

    // Fit the dark edge and brass rim side by side to avoid stacking opacity during a fade.
    struct FCrossSection { FVector2D Sole, Rim, Border; };
    const FCrossSection Outline[] = {
        {{-30,7},{-33,9},{-36,10}}, {{-26,11},{-28,14},{-30,17}},
        {{-15,11},{-14,14},{-13,17}}, {{-8,7},{-8,10.5},{-8,14}},
        {{6,15},{5,18},{4,21}}, {{22,14},{24,17},{26,20}}, {{32,0},{35,0},{38,0}}
    };
    const auto Edge = [&](FVector2D XY, double Sign) { return P(XY.X,Sign*XY.Y); };
    const auto Heel = [&](FVector2D Inner, FVector2D Outer, FLinearColor Color)
    {
        Quad(Mesh,Edge(Inner,1.),Edge(Inner,-1.),Edge(Outer,-1.),Edge(Outer,1.),Up,Color);
    };
    Heel(Outline[0].Rim,Outline[0].Border,BlackEnamel);
    Heel(Outline[0].Sole,Outline[0].Rim,Inlay);
    for (int32 I=1; I<UE_ARRAY_COUNT(Outline); ++I)
    {
        const auto& A = Outline[I-1];
        const auto& B = Outline[I];
        for (double S : {-1.,1.})
        {
            Quad(Mesh,Edge(A.Rim,S),Edge(B.Rim,S),Edge(B.Border,S),Edge(A.Border,S),Up,BlackEnamel);
            Quad(Mesh,Edge(A.Sole,S),Edge(B.Sole,S),Edge(B.Rim,S),Edge(A.Rim,S),Up,
                Shade(Inlay,Wear.FRandRange(.82f,1.08f)));
        }
        Mesh.Triangle(Edge(A.Sole,-1.),Edge(A.Sole,1.),Edge(B.Sole,1.),Up,SoleFinish);
        if (B.Sole.Y > 0)
        {
            Mesh.Triangle(Edge(A.Sole,-1.),Edge(B.Sole,1.),Edge(B.Sole,-1.),Up,SoleFinish);
        }
    }

    // Heel bars are square to the sole. Both toe chevrons point along the prescribed tangent.
    for (double X : {-25.,-18.})
    {
        const double Width = Wear.FRandRange(6.6f,8.5f);
        Stripe(Mesh,P(X,-Width,3.),P(X,Width,3.),Wear.FRandRange(3.f,4.2f),Tread);
    }
    Stripe(Mesh,P(-10,-8,3.),P(-10,8,3.),4.,BlackEnamel);
    for (double S : {-1.,1.})
    {
        Quad(Mesh,P(-2,8*S,3.),P(4,8*S,3.),P(12,0,3.),P(6,0,3.),Up,Tread);
        Quad(Mesh,P(8,11*S,3.),P(16,11*S,3.),P(27,0,3.),P(19,0,3.),Up,Inlay);
    }
}

bool InstallPrintSection(UProceduralMeshComponent& Component, const FMesh& Mesh, int32 Index,
    UMaterialInterface& Material)
{
    if (!Mesh.IsValid()) { return false; }
    auto* Ink = UMaterialInstanceDynamic::Create(&Material,&Component);
    if (!Ink) { return false; }
    Ink->SetFlags(RF_Transient);
    Component.SetMaterial(Index,Ink);
    TArray<FProcMeshTangent> Tangents;
    Tangents.Init(FProcMeshTangent(FVector::ForwardVector,false),Mesh.Positions.Num());
    Component.CreateMeshSection_LinearColor(Index,Mesh.Positions,Mesh.Indices,Mesh.Normals,Mesh.UVs,Mesh.Colors,
        Tangents,false,false);
    return true;
}

void Tint(UProceduralMeshComponent* Component, int32 Section, float Visibility, float Correct,
    float Failure, float Emphasis, float Success = 0.f)
{
    if (!Component) { return; }
    if (auto* Ink = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(Section)))
    {
        Ink->SetScalarParameterValue(TEXT("Visibility"),Visibility);
        Ink->SetScalarParameterValue(TEXT("Correct"),Correct);
        Ink->SetScalarParameterValue(TEXT("Failure"),Failure);
        Ink->SetScalarParameterValue(TEXT("Emphasis"),Emphasis);
        Ink->SetScalarParameterValue(TEXT("Success"),Success);
    }
}
}

bool FArt::Install(AActor& Owner, FVector CentreLocal, FVector PlaqueLocal, uint32 Seed, int32 Direction)
{
    using namespace Sculpture;
    if (!IsValid(Owner.GetRootComponent()) || !Owner.GetWorld() || CentreLocal.ContainsNaN()
        || PlaqueLocal.ContainsNaN() || FVector::Dist2D(CentreLocal,PlaqueLocal) <= RadiusCm+HalfWidthCm
        || FVector::Dist2D(CentreLocal,PlaqueLocal) > 2000.) { return false; }
    if (Direction != 1 && Direction != -1) { return false; }
    auto* Ink = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/M_CapriciousFootprint.M_CapriciousFootprint"));
    if (!IsValid(Ink)) { return false; }
    FArt Pending;
    Pending.TravelSign = Direction;
    Pending.Centre = CentreLocal;
    const auto Mount = [&](FPart& Part, FName Name, const auto& Recipe, bool bShadow = false, double Yaw = 0.)
    {
        const uint32 PartSeed = HashCombineFast(Seed,FCrc::StrCrc32(*Name.ToString()));
        FRandomStream Wear(PartSeed);
        FMesh Mesh;
        Recipe(Mesh,Wear);
        auto* Component = NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
        Part = Component;
        Component->SetupAttachment(Owner.GetRootComponent());
        Component->SetRelativeLocationAndRotation(CentreLocal,FRotator(0,Yaw,0));
        Component->ComponentTags.Add(TEXT("CapriciousDoorArt"));
        Component->ComponentTags.Add(Name);
        PuzzleArt::Configure(*Component);
        Component->SetCastShadow(bShadow);
        const bool bBoots = &Part == &Pending.Fills;
        if (bBoots || &Part == &Pending.Origin || &Part == &Pending.Next
            || &Part == &Pending.Broken || &Part == &Pending.Closure)
        {
            // Draw the solved line below the soles and the individual feedback above them.
            Component->SetTranslucentSortPriority(&Part == &Pending.Closure ? 0 : bBoots ? 1 : 2);
            if (!InstallPrintSection(*Component,Mesh,0,*Ink)) { return false; }
            for (int32 I=1; bBoots && I<PrintCount; ++I)
            {
                FMesh Boot;
                Print(Boot,I,Direction,Wear);
                if (!InstallPrintSection(*Component,Boot,I,*Ink)) { return false; }
            }
        }
        else if (!PuzzleArt::Install(*Component,Mesh,PartSeed)) { return false; }
        Component->RegisterComponent();
        return Component->IsRegistered();
    };
    if (!Mount(Pending.Bust,TEXT("StatuePortrait"),Portrait,true,-124.)
        || !Mount(Pending.Plinth,TEXT("StatuePlinth"),Pedestal,true,-90.)
        || !Mount(Pending.Plaque,TEXT("StatueGuide"),[&](FMesh& Mesh, FRandomStream& Wear)
        {
            Guide(Mesh,PlaqueLocal-CentreLocal,Wear);
        })
        || !Mount(Pending.Ring,TEXT("StatueRing"),[](FMesh& Mesh, FRandomStream&)
        {
            Band(Mesh,RadiusCm,HalfWidthCm*2.,2.,Slate,48);
            for (double S : {-1.,1.}) { Band(Mesh,RadiusCm+S*HalfWidthCm,2.5,2.2,Brass,48); }
        })
        || !Mount(Pending.Fills,TEXT("StatueVisited"),[Direction](FMesh& Mesh, FRandomStream& Wear)
        {
            Print(Mesh,0,Direction,Wear);
        })
        || !Mount(Pending.Origin,TEXT("StatueStart"),[](FMesh& Mesh, FRandomStream&)
        {
            Band(Mesh,49.,17.,3.65,BlackEnamel,24);
            Band(Mesh,49.,7.,3.95,Inlay,24);
        })
        || !Mount(Pending.Next,TEXT("StatueNext"),[](FMesh& Mesh, FRandomStream&)
        {
            for (double S : {-1.,1.})
            {
                Stripe(Mesh,{-30,33*S,4.2},{4,51*S,4.2},19.,BlackEnamel);
                Stripe(Mesh,{4,51*S,4.2},{30,33*S,4.2},19.,BlackEnamel);
                Stripe(Mesh,{-26,35*S,4.5},{4,51*S,4.5},8.,Inlay);
                Stripe(Mesh,{4,51*S,4.5},{26,35*S,4.5},8.,Inlay);
            }
        })
        || !Mount(Pending.Broken,TEXT("StatueBroken"),[](FMesh& Mesh, FRandomStream&)
        {
            // Both arms extend beyond the hero's feet. Black enamel keeps the edges visible under the Torch.
            for (double S : {-1.,1.})
            {
                Stripe(Mesh,{-55,53*S,4.8},{55,-53*S,4.8},26.,BlackEnamel);
            }
            for (double S : {-1.,1.}) { Stripe(Mesh,{-52,50*S,5.1},{52,-50*S,5.1},17.,Shade(Inlay,.5f)); }
            for (double S : {-1.,1.}) { Stripe(Mesh,{-50,48*S,5.4},{50,-48*S,5.4},12.,Inlay); }
        })
        || !Mount(Pending.Blocked,TEXT("StatueBlocked"),[](FMesh& Mesh, FRandomStream&)
        {
            Band(Mesh,83.,5.,3.,Fault,32);
            for (double S : {-1.,1.}) { Stripe(Mesh,{-41,41*S,240.},{41,-41*S,240.},13.,Fault); }
        })
        || !Mount(Pending.Closure,TEXT("StatueClosedRing"),[](FMesh& Mesh, FRandomStream&)
        {
            Band(Mesh,RadiusCm,6.,2.45,Inlay,36);
        }))
    {
        Pending.Reset();
        return false;
    }
    Pending.Project(INDEX_NONE,0,INDEX_NONE,false,false,1.f,0.f,1.f);
    Reset();
    *this = Pending;
    return true;
}

void FArt::Project(int32 Start, int32 Count, int32 ErrorIndex, bool bBlocked, bool bSolved,
    float Visibility, float Failure, float RecentProgress)
{
    const auto Show = [&](FPart Part, bool bShow, int32 At = INDEX_NONE)
    {
        if (auto* Mesh = Part.Get())
        {
            if (bShow && At != INDEX_NONE)
            {
                Mesh->SetRelativeLocationAndRotation(Centre+PrintOffset(At),Sculpture::PrintRotation(At,TravelSign));
            }
            Mesh->SetVisibility(bShow);
            Mesh->SetHiddenInGame(!bShow);
        }
    };
    const bool bActive = !bSolved && !bBlocked && Start>=0 && Start<PrintCount && Count>0 && Count<=PrintCount;
    const bool bError = !bSolved && !bBlocked && ErrorIndex>=0 && ErrorIndex<PrintCount;
    const float Opacity = bSolved ? 0.f : FMath::Clamp(Visibility,0.f,1.f);
    const float Pulse = bError ? FMath::Clamp(Failure,0.f,1.f) : 0.f;
    const bool bGuide = bActive && !bError && Opacity > 0.f;
    Show(Plaque,!bSolved && !bBlocked);
    Show(Blocked,bBlocked && !bSolved);
    Show(Closure,false);
    Show(Origin,bGuide,Start);
    Show(Next,bGuide,bGuide ? (Start+TravelSign*Count+PrintCount)%PrintCount : INDEX_NONE);
    Show(Broken,Pulse*Opacity > 0.f,ErrorIndex);
    Show(Fills,Opacity > 0.f);
    Sculpture::Tint(Origin.Get(),0,Opacity,0.f,0.f,0.f);
    Sculpture::Tint(Next.Get(),0,Opacity,0.f,0.f,0.f);
    Sculpture::Tint(Broken.Get(),0,Opacity*Pulse,0.f,1.f,1.f);
    Sculpture::Tint(Closure.Get(),0,Opacity,1.f,0.f,0.f);
    if (auto* Mesh = Fills.Get())
    {
        for (int32 I=0; I<PrintCount; ++I)
        {
            const int32 Step = bActive ? ((I-Start)*TravelSign+PrintCount)%PrintCount : PrintCount;
            float Correct = 0.f;
            if (bActive && Step < Count)
            {
                Correct = Step == Count-1 ? FMath::Clamp(RecentProgress,0.f,1.f) : 1.f;
            }
            Sculpture::Tint(Mesh,I,Opacity,Correct,Pulse,bError && I == ErrorIndex ? 1.f : 0.f);
        }
    }
}

bool FArt::UpdateSuccessWave(int32 FirstPrint, double ElapsedSeconds)
{
    auto* Soles = Fills.Get();
    auto* Circle = Closure.Get();
    if (!Soles || !Circle) { return false; }
    constexpr double WaveSeconds = 1.;
    constexpr double EndSeconds = WaveSeconds + 2.;
    constexpr double RiseSeconds = .08;
    constexpr double FallSeconds = .12;
    constexpr double Stagger = (WaveSeconds - RiseSeconds - FallSeconds) / (PrintCount - 1);
    const bool bActive = ElapsedSeconds < EndSeconds;
    const float Opacity = float(1. - FMath::SmoothStep(EndSeconds - .35, EndSeconds, ElapsedSeconds));
    for (auto* Part : {Soles, Circle})
    {
        Part->SetVisibility(bActive);
        Part->SetHiddenInGame(!bActive);
    }
    for (int32 Step = 0; Step < PrintCount; ++Step)
    {
        const int32 Index = (FirstPrint + TravelSign * Step + PrintCount) % PrintCount;
        const double Age = ElapsedSeconds - Step * Stagger;
        const double Rise = FMath::SmoothStep(0., RiseSeconds, Age);
        const double Settle = FMath::SmoothStep(RiseSeconds, RiseSeconds + FallSeconds, Age);
        Sculpture::Tint(Soles, Index, Opacity, 1.f, 0.f, 0.f, float(Rise * (2. - Settle)));
    }
    Sculpture::Tint(Circle, 0, Opacity * float(FMath::SmoothStep(.70, WaveSeconds, ElapsedSeconds)),
        0.f, 0.f, 0.f, 1.f);
    return bActive;
}

void FArt::Reset()
{
    for (FPart Part : {Bust,Plinth,Ring,Plaque,Fills,Origin,Next,Broken,Blocked,Closure})
    {
        if (auto* Component = Part.Get()) { Component->DestroyComponent(); }
    }
    *this = {};
}
}
