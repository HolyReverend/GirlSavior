#include "Expeditions/Traps/GirlSaviorBoulderVisuals.h"

#include "Expeditions/Traps/GirlSaviorBoulderDimensions.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::BoulderArt
{
using namespace PuzzleArt;

enum EPart : int32
{
    Channel, Arch, Socket, Plate, Grate, StoneBall, Line, Ready, Locked, Rebuff,
    Fence, Fracture, Debris, Rut, Dust, FirstImpact, LastImpact=FirstImpact+2, Refuge, RewardGlow, Failure
};

const FLinearColor Light(.42f,.19f,.048f,1);
const FLinearColor Rim(.44f,.33f,.24f,.05f);
const FLinearColor Basalt(.14f,.114f,.127f,.05f);
const FLinearColor Bronze(.26f,.135f,.055f,.60f);
namespace Boulder = GirlSavior::Boulder;

FLinearColor Shade(FLinearColor C, float Scale)
{
    return FLinearColor(C.R*Scale,C.G*Scale,C.B*Scale,C.A);
}

FVector Ray(double A) { return {FMath::Cos(A),FMath::Sin(A),0}; }

void Quad(FMesh& M,FVector A,FVector B,FVector C,FVector D,FVector Out,FLinearColor Color)
{
    M.Triangle(A,B,C,Out,Color);
    M.Triangle(A,C,D,Out,Color);
}

void Band(FMesh& M,FVector Center,double Radius,double Width,FLinearColor Color,int32 Count=32)
{
    for (int32 I=0; I<Count; ++I)
    {
        const FVector A=Ray(UE_TWO_PI*I/Count), B=Ray(UE_TWO_PI*(I+1)/Count);
        Quad(M,Center+A*Radius,Center+B*Radius,Center+B*(Radius-Width),Center+A*(Radius-Width),
            FVector::UpVector,Color);
    }
}

// Split the octahedron on the equator. Each octant owns its side of the UV fold,
// but all copies of the same rock vertex receive the same area-weighted normal.
void RockFace(FMesh& M,FVector A,FVector B,FVector C,int32 Depth,const FVector& Grain,
    const TArray<FVector>& Chips,FLinearColor Color)
{
    if (Depth>0)
    {
        const FVector AB=(A+B).GetSafeNormal(), BC=(B+C).GetSafeNormal(), CA=(C+A).GetSafeNormal();
        RockFace(M,A,AB,CA,Depth-1,Grain,Chips,Color);
        RockFace(M,AB,B,BC,Depth-1,Grain,Chips,Color);
        RockFace(M,CA,BC,C,Depth-1,Grain,Chips,Color);
        RockFace(M,AB,BC,CA,Depth-1,Grain,Chips,Color);
        return;
    }
    const auto Vein=[&](FVector D)
    {
        const double Fault=(D|Chips[0])+.21*FMath::PerlinNoise3D(D*3+Grain);
        const double Fork=(D|Chips[1])+.19*FMath::PerlinNoise3D(D*4-Grain);
        const double Hairline=FMath::Abs(Fork)+FMath::Max(0.,-Fault);
        return FMath::Clamp(FMath::Min(FMath::Abs(Fault),Hairline)*5.,0.,1.);
    };
    const auto Cut=[&](FVector D)
    {
        double Gouge=0;
        for (const FVector& Chip : Chips)
            Gouge=FMath::Max(Gouge,7.*FMath::SmoothStep(.979,1.,D|Chip));
        const double R=Boulder::Radius-1.4-1.35*FMath::PerlinNoise3D(D*6+Grain)
            -Gouge-8.*(1.-FMath::SmoothStep(.03,.52,Vein(D)));
        return D*R;
    };
    const FVector Mid=(A+B+C).GetSafeNormal();
    M.Triangle(Cut(A),Cut(B),Cut(C),Mid,Color);
    for (int32 I=M.Positions.Num()-3; I<M.Positions.Num(); ++I)
    {
        const FVector D=M.Positions[I].GetSafeNormal();
        const double Width=Vein(D);
        const float Tone=1.f+.51f*FMath::PerlinNoise3D(D*3+Grain)+.23f*FMath::PerlinNoise3D(D*9+Grain);
        M.Colors[I]=Shade(Color,Tone*float(.29+.71*FMath::SmoothStep(.04,.44,Width)));
        M.Colors[I].A=float(.11+.30*Width);
        FVector O=D/(FMath::Abs(D.X)+FMath::Abs(D.Y)+FMath::Abs(D.Z));
        if (O.Z<0)
        {
            O.X-=(Mid.X<0 ? -1. : 1.)*O.Z;
            O.Y-=(Mid.Y<0 ? -1. : 1.)*O.Z;
        }
        M.UVs[I]=FVector2D(O.X,O.Y)*155.;
    }
}

void Globe(FMesh& M,FRandomStream& Random,FLinearColor Color)
{
    TArray<FVector> Chips;
    for (int32 I=0; I<24; ++I) Chips.Add(Random.VRand());
    const FVector Grain=Random.VRand()*81;
    const FVector Axes[]={FVector::ForwardVector,FVector::RightVector,-FVector::ForwardVector,-FVector::RightVector};
    for (int32 I=0; I<4; ++I)
        for (double Sign : {-1.,1.})
            RockFace(M,Axes[I],Axes[(I+1)%4],FVector(0,0,Sign),4,Grain,Chips,Color);
    TMap<FIntVector,FVector> Weighted;
    const auto Key=[](FVector V) { return FIntVector(FMath::RoundToInt(V.X*100.),FMath::RoundToInt(V.Y*100.),FMath::RoundToInt(V.Z*100.)); };
    for (int32 I=0; I<M.Positions.Num(); I+=3)
    {
        const FVector N=FVector::CrossProduct(M.Positions[I+2]-M.Positions[I],M.Positions[I+1]-M.Positions[I]);
        for (int32 J=0; J<3; ++J)
            Weighted.FindOrAdd(Key(M.Positions[I+J]),FVector::ZeroVector)+=N;
    }
    for (int32 I=0; I<M.Positions.Num(); ++I)
        M.Normals[I]=Weighted.FindChecked(Key(M.Positions[I])).GetSafeNormal();
}

// A radial masonry course. Each stone has a narrower, rubbed face and a chipped arris.
void Course(FMesh& M,FRandomStream& Random,FVector Origin,FVector U,FVector V,FVector Up,
    double Inner,double Outer,double Height,int32 Count,double Span)
{
    for (int32 I=0; I<Count; ++I)
    {
        const double A=Span*I/Count+.003, B=Span*(I+1)/Count-.003;
        const FVector L=U*FMath::Cos(A)+V*FMath::Sin(A), R=U*FMath::Cos(B)+V*FMath::Sin(B);
        const double Bite=Random.FRand()<.22 ? Random.FRandRange(3,8) : 1.5;
        const FVector Base[]={L*Inner,L*Outer,R*Outer,R*Inner};
        const FVector Center=(L+R)*(.25*(Inner+Outer));
        const FLinearColor Tint=Shade(Stone,Random.FRandRange(.76f,1.26f));
        FVector Cap[4];
        for (int32 K=0; K<4; ++K)
            Cap[K]=Origin+Base[K]+(Center-Base[K]).GetSafeNormal()*(K==0?Bite:1.6)+Up*Height;
        for (int32 K=0; K<4; ++K)
        {
            const int32 J=(K+1)%4;
            const FVector Side=(Base[K]+Base[J])*.5-Center;
            const FVector P=Origin+Base[K], Q=Origin+Base[J];
            const FVector S=P+Up*(Height-2), T=Q+Up*(Height-2);
            Quad(M,P,Q,T,S,Side,Tint);
            Quad(M,S,T,Cap[J],Cap[K],Side.GetSafeNormal()+Up,Shade(Tint,1.38f));
        }
        Quad(M,Cap[0],Cap[1],Cap[2],Cap[3],Up,Tint);
        Quad(M,Origin+Base[0],Origin+Base[1],Origin+Base[2],Origin+Base[3],-Up,DarkStone);
    }
}

void LaunchBay(TArray<FMesh>& P,FRandomStream& Random)
{
    FMesh& M=P[Arch];
    const bool bLozenge=Random.RandRange(0,1)!=0;
    for (double S : {-1.,1.})
    {
        const double Y=S*185;
        for (int32 I=0; I<4; ++I)
            M.Box({-878,Y,22.+44*I},{54,39,43.6},Shade(Stone,Random.FRandRange(.82f,1.12f)),2.5);
        for (double Z : {10.,72.,108.,177.})
            M.Box({-878,Y,Z},{59,44,Z==10 ? 20. : 9.},Rim,1.8);
        for (double Sign : {-1.,1.})
        {
            M.Bar({-850,Y+Sign*14,81},{-850,Y,99},5,5,Rim);
            if (bLozenge) M.Bar({-850,Y+Sign*14,99},{-850,Y,81},5,5,Bronze);
        }
        // Bond the jambs into the opening. The upper lintel ties both cheeks into the wall.
        for (int32 I=0; I<5; ++I)
            M.Box({-1033,Y,18.+36*I},{257,36,35.6},Shade(Basalt,Random.FRandRange(.8f,1.15f)),2);
        for (double Z : {14.,175.,345.}) M.Box({-1033,Y,Z},{263,40,18},Stone,2);
        for (int32 I=0; I<7; ++I)
            M.Box({-1140.+36*I,Y,263},{8,10,164},Iron);
        M.Bar({-1155,Y,266},{-890,Y,266},12,12,Bronze);
    }
    Course(M,Random,{-905,0,180},FVector::RightVector,FVector::UpVector,
        FVector::ForwardVector,165,206,55,17,UE_DOUBLE_PI);
    Course(M,Random,{Boulder::StartX,0,0},-FVector::RightVector,FVector::ForwardVector,
        FVector::UpVector,155,190,20,15,UE_DOUBLE_PI);
    M.Box({-1034,0,1},{319,337,4},DarkStone,1);
    FMesh& Gate=P[Grate];
    FMesh& Guard=P[Fence];
    for (int32 I=-4; I<=4; ++I)
    {
        const double Y=I*36.;
        const double Top=180+FMath::Sqrt(170.*170.-Y*Y);
        Gate.Box({0,Y,(Top+6)/2},{10,10,Top-6},Iron);
        Gate.Box({0,Y,38},{15,15,15},Bronze);
        Gate.Box({8,Y,38},{4,7,7},Brass);
        const double X=Boulder::StartX+FMath::Sqrt(175.*175.-Y*Y);
        Guard.Box({X,Y,54},{10,10,76},Iron);
        Guard.Box({X,Y,89},{13,13,12},Brass);
        if (I<4)
        {
            const double NextX=Boulder::StartX+FMath::Sqrt(175.*175.-(Y+36)*(Y+36));
            for (double Z : {39.,78.}) Guard.Bar({X,Y,Z},{NextX,Y+36,Z},8,9,Bronze);
        }
    }
    for (double Z : {38.,184.}) Gate.Box({0,0,Z},{12,336,11},Iron);
}

void Receiver(TArray<FMesh>& P,FRandomStream& Random)
{
    FMesh& M=P[Socket];
    Course(M,Random,{Boulder::EndX,0,0},FVector::RightVector,-FVector::ForwardVector,
        FVector::UpVector,145,185,29,16,UE_DOUBLE_PI);
    M.Box({1075,0,1},{168,346,5},DarkStone);
    M.Cylinder({Boulder::EndX,0,2},144,4,36,DarkStone);
    Band(M,{Boulder::EndX,0,4.6},138,6,Bronze);
    Band(M,{Boulder::EndX,0,4.6},104,3,Stone);
    for (double S : {-1.,1.})
    {
        for (int32 I=0; I<3; ++I)
        {
            const double X=1030.+52*I;
            M.Box({X,S*169,15.+9*I},{51,48,30.+18*I},Stone,3);
            M.Box({X,S*169,31.+18*I},{51,52,5},Rim);
        }
    }
    // Keep every triangle in the wall plane, facing into the room. When the
    // camera cuts through the near wall, the one-sided finish culls the entire
    // imprint, including its rim and branches. Only the fallen rubble remains.
    FMesh& Break=P[Fracture];
    const FVector Origin(1155,0,151);
    const FLinearColor Crack(.009f,.006f,.008f,.05f);
    const auto Face=[](double A) { return FVector(0,FMath::Cos(A),FMath::Sin(A)); };
    FVector RimPoints[24];
    for (int32 I=0; I<24; ++I)
        RimPoints[I]=Origin+Face(UE_DOUBLE_TWO_PI*I/24)*Random.FRandRange(91,132);
    for (int32 I=0; I<24; ++I)
    {
        const FVector A=RimPoints[I], B=RimPoints[(I+1)%24];
        Break.Triangle(Origin,A,B,-FVector::ForwardVector,Shade(DarkStone,Random.FRandRange(.26f,.68f)));
        const auto Outer=[&](FVector Q) { return Origin+FVector(0,Q.Y,Q.Z-Origin.Z)*1.13; };
        const float Relief=(A.Z>Origin.Z ? .33f : 1.15f)*Random.FRandRange(.71f,1.1f);
        Quad(Break,A,B,Outer(B),Outer(A),-FVector::ForwardVector,Shade(Stone,Relief));
        if (I%2) continue;
        const FVector Out=Face(UE_DOUBLE_TWO_PI*I/24);
        const FVector Across(0,-Out.Z,Out.Y);
        FVector Prev=Outer(A);
        for (int32 J=0; J<5; ++J)
        {
            const FVector Next=Prev+Out*Random.FRandRange(28,48)+FVector(0,Random.FRandRange(-17,17),Random.FRandRange(-16,16));
            if (Next.Z<8 || Next.Z>493) break;
            const FVector Wide=Across*(3.6-.68*J), Narrow=Across*(2.92-.68*J);
            Quad(Break,Prev-Wide,Prev+Wide,Next+Narrow,Next-Narrow,-FVector::ForwardVector,Crack);
            if (J==1 || J==3)
            {
                const FVector Fork=Next+Face(UE_DOUBLE_TWO_PI*I/24+.72)*Random.FRandRange(23,54);
                if (Fork.Z>0) Break.Triangle(Next-Narrow,Next+Narrow,Fork,-FVector::ForwardVector,Crack);
            }
            Prev=Next;
        }
    }
    for (int32 I=0; I<38; ++I)
    {
        const double S=(I%2 ? -1. : 1.);
        const double Size=Random.FRandRange(5,21);
        const FVector At(Random.FRandRange(894,1143),S*Random.FRandRange(137,237),Size*.36);
        P[Debris].Box(At,{Size,Size*.78,Size*.72},Shade(Basalt,Random.FRandRange(.65f,1.65f)),
            1.5,FRotator(Random.FRandRange(-24,24),Random.FRandRange(0,180),Random.FRandRange(-30,30)));
    }
}

void Runway(FMesh& M,FRandomStream& Random)
{
    for (int32 I=0; I<21; ++I)
    {
        const double X=-814.+80*I;
        M.Box({X,0,.7},{79.4,2*Boulder::Edge-18,2.4},Shade(Basalt,Random.FRandRange(.42f,.75f)),.5);
        for (double Side : {-1.,1.})
        {
            M.Box({X,Side*Boulder::Edge,3},{79.5,19,Random.FRandRange(7.f,10.f)},DarkStone,1.5);
            M.Box({X,Side*(Boulder::Edge-39),2.1},{80,6,.7},DarkStone,0);
            M.Box({X,Side*(Boulder::Edge-19),2.5},{79.7,5,1.7},Bronze,.3);
        }
    }
}

void PressurePlate(TArray<FMesh>& P,FRandomStream& Random)
{
    constexpr double W=Boulder::PlateHalfWidth, D=Boulder::PlateHalfDepth;
    constexpr double Inner=Boulder::ArmInnerX, Width=Boulder::ArmWidth;
    constexpr double Bottom=Boulder::ArmStartY-Boulder::PlateY;
    constexpr double Length=Boulder::ArmEndY-Boulder::ArmStartY;
    static_assert(Inner+Width==W && Boulder::ArmEndY==Boulder::PlateY-D);
    FMesh& Lid=P[Plate];
    // All nine tiles share the same downstroke. The empty doorway between the
    // returns must stay bare, including the backing stone and illuminated rim.
    const auto Bed=[&](double X,double Y,double SpanX,double SpanY)
    {
        P[Channel].Box({X,Boulder::PlateY+Y,.5},{SpanX,SpanY,2},DarkStone,.35);
        Lid.Box({X,Y,2},{SpanX,SpanY,5},Bronze,.6);
    };
    const auto Tile=[&](double X,double Y,double SpanX,double SpanY)
    {
        Lid.Box({X,Y,5},{SpanX-1.6,SpanY-1.6,4},Shade(DarkStone,Random.FRandRange(.66f,.96f)),.8);
        const FVector Center(X,Y,7.3);
        for (int32 I=0; I<4; ++I)
        {
            const FVector A=Ray(I*UE_DOUBLE_PI*.5), B=Ray((I+1)*UE_DOUBLE_PI*.5);
            Quad(Lid,Center+A*31,Center+B*31,Center+B*23,Center+A*23,FVector::UpVector,Brass);
        }
        for (double S : {-1.,1.}) Lid.Cylinder({X+S*33,Y+S*33,7.2},2.8,1,8,Bronze);
    };
    Bed(0,0,2*W,2*D);
    for (int32 I=-1; I<=1; ++I) Tile(I*2.*Inner/3,0,2*Inner/3,2*D);
    for (double S : {-1.,1.})
    {
        const double X=S*(Inner+Width*.5);
        Bed(X,Bottom+Length*.5,Width,Length);
        Tile(X,0,Width,2*D);
        for (int32 I=0; I<2; ++I) Tile(X,Bottom+(I+.5)*Length*.5,Width,Length*.5);
    }
    // Shared mitres turn the glow continuously around both inside corners.
    const auto RimLoop=[&](FMesh& Mesh,double Y,double Z,FLinearColor Color)
    {
        const auto Contour=[&](double Inset)
        {
            const double X=W-Inset, Gap=Inner+Inset;
            const double Top=Y+D-Inset, Foot=Y+Bottom+Inset, Under=Y-D+Inset;
            return TArray<FVector>{{-X,Foot,Z},{-X,Top,Z},{X,Top,Z},{X,Foot,Z},
                {Gap,Foot,Z},{Gap,Under,Z},{-Gap,Under,Z},{-Gap,Foot,Z}};
        };
        const auto Outer=Contour(2), Inside=Contour(7);
        for (int32 I=0; I<8; ++I)
        {
            const int32 J=(I+1)%8;
            Quad(Mesh,Outer[I],Outer[J],Inside[J],Inside[I],FVector::UpVector,Color);
        }
    };
    RimLoop(Lid,0,7.4,Bronze);
    RimLoop(P[Ready],Boulder::PlateY,7.9,Light);
    RimLoop(P[Locked],Boulder::PlateY,7.9,Iron);
    RimLoop(P[Rebuff],0,0,FLinearColor(.62f,.077f,.018f,1));
}

// Local UVs stay stationary as the front advances. A separate narrow strip survives
// after the drifting layers have dissipated, including on cold restore.
void WakeSheet(FMesh& M,FVector Bottom,FVector Top,double V0,double V1,FLinearColor Mask)
{
    const int32 Offset=M.Positions.Num();
    // The wake material uses a normalized two-second roll over twelve metres.
    const double Unit=(Boulder::EndX-Boulder::StartX)/1200.;
    const FVector Start(Boulder::StartX+120.*Unit,0,0), End(Boulder::StartX+1075.*Unit,0,0);
    M.Positions.Append({Start+Bottom,End+Bottom,End+Top,Start+Top});
    M.UVs.Append({{-480,V0},{475,V0},{475,V1},{-480,V1}});
    M.Indices.Append({Offset,Offset+1,Offset+2,Offset,Offset+2,Offset+3});
    const FVector Normal=FVector::CrossProduct(Top-Bottom,FVector::ForwardVector).GetSafeNormal();
    for (int32 I=0; I<4; ++I)
    {
        M.Normals.Add(Normal);
        M.Colors.Add(Mask);
    }
}

void Trial(TArray<FMesh>& P)
{
    // Reuse the metal bordering the safe side, keeping the lane free of symbols.
    for (double S : {-1.,1.})
    {
        P[Refuge].Box({0,S*(Boulder::Edge+12),4},{1550,5,3},Light);
        P[Failure].Box({0,S*(Boulder::Edge+12),4},{1550,6,3},FLinearColor(.54f,.055f,.012f,1));
        P[RewardGlow].Box({Boulder::ChestX,Boulder::ChestY+S*38,4},{104,6,3},Light);
        P[RewardGlow].Box({Boulder::ChestX+S*52,Boulder::ChestY,4},{6,76,3},Light);
    }
}

void Make(TArray<FMesh>& P,int32 Seed,bool bTrial)
{
    P.SetNum(bTrial ? Failure+1 : LastImpact+1);
    FRandomStream Random(Seed);
    FRandomStream Fractures(Seed^0x287f34ae);
    Globe(P[StoneBall],Fractures,FLinearColor(.29f,.22f,.19f,.05f));
    LaunchBay(P,Random);
    Receiver(P,Random);
    Runway(P[Channel],Random);
    PressurePlate(P,Random);
    for (double Side : {-1.,1.})
    {
        P[Line].Box({-.5,Side*Boulder::Edge,9.25},{1,9,1.4},Light,0);
        WakeSheet(P[Dust],{0,Side*24,2.4},{0,Side*83,Side>0 ? 164. : 186.},0,157,
            FLinearColor(Random.FRand(),1,Side<0 ? .19f : .91f,1));
    }
    WakeSheet(P[Dust],{0,-171,4},{0,171,4},-120,120,FLinearColor(Random.FRand(),.48f,.61f,1));
    WakeSheet(P[Rut],{0,-42,2.45},{0,42,2.45},-31,31,FLinearColor(Random.FRand(),0,0,1));
    for (int32 I=FirstImpact; I<=LastImpact; ++I)
    {
        for (int32 K=0; K<9; ++K)
        {
            const FVector Axis=Ray(UE_TWO_PI*K/9);
            P[I].Bar(Axis*32,Axis*Random.FRandRange(43,65)+FVector(0,0,Random.FRandRange(2,20)),3,3,Light);
        }
    }
    if (bTrial) Trial(P);
}
}

UGirlSaviorBoulderVisuals::UGirlSaviorBoulderVisuals()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=false;
}

bool UGirlSaviorBoulderVisuals::Build(int32 Seed,bool bTrial)
{
    using namespace GirlSavior::BoulderArt;
    auto* Surface=LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Traps/MI_RollingBoulder.MI_RollingBoulder"));
    auto* Smoke=LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Traps/MI_BoulderWake.MI_BoulderWake"));
    if (!Surface || !Surface->Parent || !Smoke || !Smoke->Parent || !GetOwner()->GetRootComponent()) return false;
    TArray<FMesh> Meshes;
    Make(Meshes,Seed,bTrial);
    TArray<TObjectPtr<UProceduralMeshComponent>> Pending;
    UMaterialInstanceDynamic* NewDust=nullptr;
    for (int32 I=0; I<Meshes.Num(); ++I)
    {
        auto* Part=NewObject<UProceduralMeshComponent>(GetOwner(),NAME_None,RF_Transient);
        Pending.Add(Part);
        Configure(*Part);
        Part->SetupAttachment(GetOwner()->GetRootComponent());
        Part->SetCastShadow((I>=Arch && I<=StoneBall) || I==Fence || I==Debris);
        Part->SetVisibility(I<=StoneBall);
        UMaterialInterface* FinishMaterial=Surface;
        if (I==Dust || I==Rut)
        {
            if (!NewDust) NewDust=UMaterialInstanceDynamic::Create(Smoke,this);
            FinishMaterial=NewDust;
        }
        if (!InstallSection(*Part,Meshes[I],FinishMaterial,float((uint32(Seed)+I)%65521u))
            || Part->GetMaterial(0)!=FinishMaterial)
        {
            UE_LOG(LogTemp,Error,TEXT("Boulder visual part %d rejected (%d triangles)"),I,Meshes[I].Indices.Num()/3);
            for (auto& Failed : Pending) Failed->DestroyComponent();
            return false;
        }
    }
    SetComponentTickEnabled(false);
    for (auto& Old : Parts) Old->DestroyComponent();
    Parts=MoveTemp(Pending);
    DustMaterial=NewDust;
    Rejection=0;
    SettleTime=0;
    bWasRolling=false;
    bMissed=false;
    for (float& Time : ImpactTime) Time=0;
    for (auto& Part : Parts) Part->RegisterComponent();
    Present(-1,false,false,false,false);
    return true;
}

void UGirlSaviorBoulderVisuals::Present(float Elapsed,bool bBlocked,bool bStarted,bool bCrossed,bool bComplete)
{
    using namespace GirlSavior::BoulderArt;
    if (Parts.IsEmpty()) return;
    const bool bIdle=Elapsed<0, bStopped=Elapsed>=float(Boulder::Total);
    const float Lift=FMath::SmoothStep(.035f,float(Boulder::Warning),Elapsed);
    const double X=Boulder::X(Boulder::Total-Elapsed);
    const double Distance=X-Boulder::StartX;
    const double Seat=FMath::SmoothStep(Boulder::EndX-114.,Boulder::EndX,X);
    Parts[StoneBall]->SetRelativeLocationAndRotation({X,0,Boulder::Radius-16*Seat},
        FRotator(-FMath::RadiansToDegrees(Distance/Boulder::Radius),0,0));
    Parts[Grate]->SetRelativeLocation({-878,0,320.*Lift});
    Parts[Grate]->SetRelativeScale3D({1,1,1.-.88*Lift});
    const double Rise=FMath::SmoothStep(-692.,-508.,X);
    Parts[Fence]->SetVisibility(Rise>0);
    Parts[Fence]->SetRelativeLocation({0,0,-98.*(1.-Rise)});
    // The pawl can latch before the combat window is available. The gate clock
    // must not lift the plate back up when that window finally opens.
    if (bIdle && !bBlocked) PlateTravel=0;
    else
    {
        PlateTravel=FMath::Clamp(FMath::Max(PlateTravel,FMath::Max(.001f,Elapsed)),0.f,.18f);
        if (PlateTravel<.18f) SetComponentTickEnabled(true);
    }
    Parts[Plate]->SetRelativeLocation({0,Boulder::PlateY,-3.*FMath::SmoothStep(0.f,.18f,PlateTravel)});
    Parts[Locked]->SetRelativeLocation({0,0,Parts[Plate]->GetRelativeLocation().Z});
    Parts[Ready]->SetVisibility(bIdle && !bBlocked);
    Parts[Locked]->SetVisibility(bIdle && bBlocked);
    const bool bMoving=!bIdle && !bStopped;
    Parts[Line]->SetVisibility(bMoving && X<826);
    if (bMoving)
    {
        Parts[Line]->SetRelativeLocation({826,0,-1.7*(1.-FMath::SmoothStep(0.f,.17f,Elapsed))});
        Parts[Line]->SetRelativeScale3D({FMath::Clamp(826-X,1.,1680.),1,1});
    }
    Parts[Fracture]->SetVisibility(bStopped);
    Parts[Debris]->SetVisibility(bStopped);
    if (bStopped)
        Parts[Debris]->SetRelativeLocation({0,0,bWasRolling ? 68. : 0.});
    const bool bRolling=bMoving && Distance>0;
    Parts[Rut]->SetVisibility(Distance>0);
    if (bRolling)
    {
        SettleTime=0;
        DustMaterial->SetScalarParameterValue(TEXT("Age"),float(2.*Distance/(Boulder::EndX-Boulder::StartX)));
    }
    else if (bStopped && bWasRolling)
    {
        SettleTime=1.23f;
        DustMaterial->SetScalarParameterValue(TEXT("Age"),2.f);
        SetComponentTickEnabled(true);
    }
    else if (!bStopped || SettleTime<=0)
    {
        SettleTime=0;
        DustMaterial->SetScalarParameterValue(TEXT("Age"),bStopped ? 3.23f : 0.f);
    }
    bWasRolling=bRolling;
    Parts[Dust]->SetVisibility(bRolling || SettleTime>0);
    if (Parts.IsValidIndex(Refuge))
    {
        bMissed=bStopped && !bComplete;
        Parts[Refuge]->SetVisibility((bRolling && bStarted) || bComplete);
        Parts[Refuge]->SetRelativeLocation({0,0,bCrossed && !bComplete ? 3. : 0.});
        Parts[RewardGlow]->SetVisibility(bComplete);
    }
}
void UGirlSaviorBoulderVisuals::Reject()
{
    if (Parts.IsEmpty()) return;
    Rejection=.36f;
    SetComponentTickEnabled(true);
}

void UGirlSaviorBoulderVisuals::Contact(FVector WorldPoint,bool bProtected)
{
    using namespace GirlSavior::BoulderArt;
    if (Parts.IsEmpty()) return;
    auto* Accent=Parts[FirstImpact+NextImpact].Get();
    Accent->SetWorldLocation(WorldPoint);
    Accent->SetRelativeRotation(bProtected ? FRotator(60,0,0) : FRotator::ZeroRotator);
    ImpactTime[NextImpact]=.27f;
    NextImpact=(NextImpact+1)%3;
    SetComponentTickEnabled(true);
}

void UGirlSaviorBoulderVisuals::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* TickFunction)
{
    using namespace GirlSavior::BoulderArt;
    Super::TickComponent(DeltaTime,TickType,TickFunction);
    if (Parts.IsEmpty()) return;
    Rejection=FMath::Max(0.f,Rejection-DeltaTime);
    Parts[Rebuff]->SetVisibility(Rejection>0 && !bMissed);
    if (Parts.IsValidIndex(Failure))
    {
        Parts[Failure]->SetVisibility(Rejection>0 && bMissed);
        Parts[Failure]->SetRelativeLocation({0,0,-3.+5.*FMath::Sin(UE_PI*Rejection/.36f)});
    }
    if (Rejection>0)
    {
        const double Pulse=FMath::Sin(UE_PI*Rejection/.36f);
        Parts[Rebuff]->SetRelativeLocation({0,Boulder::PlateY,9.+Pulse*2});
        Parts[Rebuff]->SetRelativeScale3D(FVector(1,1,.05+Pulse));
    }
    if (SettleTime>0)
    {
        SettleTime=FMath::Max(0.f,SettleTime-DeltaTime);
        DustMaterial->SetScalarParameterValue(TEXT("Age"),3.23f-SettleTime);
        Parts[Dust]->SetVisibility(SettleTime>0);
        const double Fall=FMath::Clamp((1.23-SettleTime)/.54,0.,1.);
        const double Bounce=FMath::Abs(FMath::Sin(UE_DOUBLE_PI*(Fall-.63)*2.7));
        const double Height=Fall<.63 ? 68.*(1.-FMath::Square(Fall/.63)) : Bounce*(1.-Fall)*39.;
        Parts[Debris]->SetRelativeLocation({38.*(1.-Fall),0,Height});
    }
    if (PlateTravel>0 && PlateTravel<.18f)
    {
        PlateTravel=FMath::Min(.18f,PlateTravel+DeltaTime);
        Parts[Plate]->SetRelativeLocation({0,Boulder::PlateY,-3.*FMath::SmoothStep(0.f,.18f,PlateTravel)});
        Parts[Locked]->SetRelativeLocation({0,0,Parts[Plate]->GetRelativeLocation().Z});
    }
    bool bAnimating=Rejection>0 || SettleTime>0 || (PlateTravel>0 && PlateTravel<.18f);
    for (int32 I=0; I<3; ++I)
    {
        float& Time=ImpactTime[I];
        if (Time<=0) continue;
        Time=FMath::Max(0.f,Time-DeltaTime);
        auto* Accent=Parts[FirstImpact+I].Get();
        Accent->SetVisibility(Time>0);
        Accent->SetRelativeScale3D(FVector(.04+FMath::Sin(UE_PI*Time/.27f)));
        bAnimating|=Time>0;
    }
    if (!bAnimating) SetComponentTickEnabled(false);
}

void UGirlSaviorBoulderVisuals::EndPlay(const EEndPlayReason::Type Reason)
{
    SetComponentTickEnabled(false);
    for (auto& Part : Parts) if (IsValid(Part)) Part->DestroyComponent();
    Parts.Reset();
    DustMaterial=nullptr;
    Super::EndPlay(Reason);
}


#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoulderVisualRecipeTest,"GirlSavior.Expeditions.Traps.RollingBoulderVisuals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBoulderVisualRecipeTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::BoulderArt;
    TArray<FVector> Previous;
    for (int32 Seed : {41,41,95,MIN_int32,MAX_int32})
    {
        TArray<FMesh> Meshes;
        Make(Meshes,Seed,Seed!=MIN_int32);
        FBox PlateBounds(ForceInit);
        for (const FVector& V : Meshes[Plate].Positions)
        {
            const FVector Local=V+FVector(0,Boulder::PlateY,0);
            PlateBounds+=Local;
            if (Local.Y<Boulder::ArmEndY && FMath::Abs(Local.X)<Boulder::ArmInnerX)
            {
                AddError(TEXT("Pressure tile intrudes into the open entry"));
                return false;
            }
        }
        if (!TestTrue(TEXT("Flat plate reaches both jambs and retains relief after depression"),
            PlateBounds.Min.Equals({-Boulder::PlateHalfWidth,Boulder::ArmStartY,-.5},.01)
            && PlateBounds.Max.Equals({Boulder::PlateHalfWidth,Boulder::PlateY+Boulder::PlateHalfDepth,7.7},.01)
            && Meshes[Ready].Indices.Num()==48)) return false;
        int32 Total=0;
        for (const FMesh& Mesh : Meshes)
        {
            if (!TestTrue(TEXT("Finite, bounded boulder section"),Mesh.IsValid())) return false;
            Total+=Mesh.Indices.Num()/3;
            for (int32 I=0; I<Mesh.Indices.Num(); I+=3)
            {
                const int32 A=Mesh.Indices[I], B=Mesh.Indices[I+1], C=Mesh.Indices[I+2];
                const FVector Normal=FVector::CrossProduct(Mesh.Positions[C]-Mesh.Positions[A],Mesh.Positions[B]-Mesh.Positions[A]);
                if ((Normal|Mesh.Normals[A])<=0 || (Normal|Mesh.Normals[B])<=0 || (Normal|Mesh.Normals[C])<=0)
                {
                    AddError(TEXT("Invalid boulder normal or degenerate face"));
                    return false;
                }
            }
        }
        AddInfo(FString::Printf(TEXT("Boulder seed %d: %d triangles, %d sections"),Seed,Total,Meshes.Num()));
        for (const FVector& N : Meshes[Fracture].Normals)
        {
            if (N.X>-.9999)
            {
                AddError(TEXT("Wall damage visible through the near-side cutaway"));
                return false;
            }
        }
        const auto& Ball=Meshes[StoneBall].Positions;
        if (!Previous.IsEmpty()) TestEqual(TEXT("Fracture field follows seed"),Ball==Previous,Seed==41);
        Previous=Ball;
        TMap<FIntVector,FVector> CornerNormals;
        for (int32 I=0; I<Ball.Num(); ++I)
        {
            const FVector V=Ball[I];
            const FIntVector Key(FMath::RoundToInt(V.X*100.),FMath::RoundToInt(V.Y*100.),FMath::RoundToInt(V.Z*100.));
            const FVector N=Meshes[StoneBall].Normals[I];
            if (!CornerNormals.FindOrAdd(Key,N).Equals(N,1.e-5))
            {
                AddError(TEXT("Lighting seam between neighbouring stone facets"));
                return false;
            }
            if (V.Size()>Boulder::Radius+.01 || V.Size()<Boulder::Radius-20)
            {
                AddError(TEXT("Boulder silhouette outside swept envelope"));
                return false;
            }
        }
        for (const FVector& V : Meshes[Grate].Positions)
        {
            if (V.Z*.12+320<2*Boulder::Radius)
            {
                AddError(TEXT("Raised gate clips moving stone"));
                return false;
            }
        }
    }
    return true;
}
#endif
