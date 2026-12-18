#include "Expeditions/Passages/GirlSaviorPassageArt.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Core/GirlSaviorGameUserSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstance.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#endif

namespace GirlSavior::PassageArt
{
using namespace PuzzleArt;

constexpr double TravelCm = 174.;
const FLinearColor Limestone(.30f,.267f,.285f,.05f);
const FLinearColor Slate(.153f,.142f,.178f,.05f);
const FLinearColor Oak(.33f,.155f,.064f,.36f);
const FLinearColor Bronze(.64f,.344f,.115f,.60f);

struct FRecipe
{
    TArray<FMesh> Shell;
    FMesh NearPier, Crown, Left, Right, Pulse, Dust;
};

bool HasGate(int32 Section)
{
    return Section == 0 || Section == 2 || Section == 3 || Section == 5;
}

FLinearColor Shade(FLinearColor Color, float Factor)
{
    return FLinearColor(Color.R * Factor, Color.G * Factor, Color.B * Factor, Color.A);
}

void BuildPaving(FRecipe& Recipe, double Length, double HalfWidth, FRandomStream Stream)
{
    const int32 Rows = HalfWidth == 400. ? 8 : 10;
    const double RowWidth = 2. * HalfWidth / Rows;
    for (int32 Row = 0; Row < Rows; ++Row)
    {
        if (Row == 0 || (Length > 400. && Row % 4 == 0)) { Recipe.Shell.AddDefaulted(); }
        FMesh& Floor = Recipe.Shell.Last();
        const double Y = (Row + .5) * RowWidth - HalfWidth;
        Floor.Box({Length/2,Y,-11}, {Length,RowWidth,16}, DarkStone, 0);
        double Start = 0.;
        while (Start < Length)
        {
            const double Width = Start == 0 && Row % 2 ? 72. : Stream.FRandRange(124.f, 166.f);
            const double End = Start + Width + 62. > Length ? Length : Start + Width;
            const FLinearColor Color = Shade(Row == 0 || Row == Rows-1 ? Slate : Limestone, Stream.FRandRange(.68f,.96f));
            Floor.Box({(Start+End)/2,Y,-5}, {End-Start-.8,RowWidth-.8,10}, Color, 1.65);
            Start = End;
        }
    }
}

void TurnMeshClockwise(FMesh& Mesh, int32 FirstVertex, double NorthEdge)
{
    for (int32 Index = FirstVertex; Index < Mesh.Positions.Num(); ++Index)
    {
        FVector& Point = Mesh.Positions[Index];
        FVector& Normal = Mesh.Normals[Index];
        Point = FVector(400 + Point.Y, NorthEdge - Point.X, Point.Z);
        Normal = FVector(Normal.Y, -Normal.X, Normal.Z);
    }
}

void BuildTurnTrim(FMesh& Trim, int32 Turn)
{
    const auto LowWall = [&](double X, double Y, bool bAlongY)
    {
        const FRotator Rotation(0,bAlongY ? 90. : 0.,0);
        Trim.Box({X,Y,18},{398,68,36},Slate,3.,Rotation);
        Trim.Box({X,Y,40},{398,70,10},Limestone,1.5,Rotation);
    };
    if (Turn == -1)
    {
        for (int32 Bay = 0; Bay < 4; ++Bay) { LowWall(-35,-600-400.*Bay,true); }
    }
    else
    {
        LowWall(200,-435,false);
        LowWall(600,-435,false);
        LowWall(-35,600,true);
        if (Turn == 2) { LowWall(-200,765,false); }
        else
        {
            LowWall(-35,1000,true);
            LowWall(-35,1400,true);
            LowWall(-35,1800,true);
        }
    }
    // A pair of bronze seams follows the walk in either direction, including the return to Camp.
    const double Sign = Turn < 0 ? -1. : 1.;
    for (double Radius : {169.,271.})
    {
        const auto ArcPoint = [Sign](double Angle, double R, bool bSecond)
        {
            const double X = 180. + FMath::Sin(Angle)*R;
            const double Y = 220. - FMath::Cos(Angle)*R;
            return FVector(X,bSecond ? 1200.-Y : Sign*Y,1.);
        };
        FVector Inner(94,Sign*(227.-Radius),1);
        FVector Outer(94,Sign*(213.-Radius),1);
        const auto StripTo = [&](FVector NextInner, FVector NextOuter)
        {
            Trim.Triangle(Inner,Outer,NextOuter,FVector::UpVector,Bronze);
            Trim.Triangle(Inner,NextOuter,NextInner,FVector::UpVector,Bronze);
            Inner = NextInner;
            Outer = NextOuter;
        };
        for (int32 I = 0; I <= 12; ++I)
        {
            const double Angle = I*UE_PI/24.;
            StripTo(ArcPoint(Angle,Radius-7,false),ArcPoint(Angle,Radius+7,false));
        }
        if (Turn == 2)
        {
            for (int32 I = 12; I >= 0; --I)
            {
                const double Angle = I*UE_PI/24.;
                StripTo(ArcPoint(Angle,Radius-7,true),ArcPoint(Angle,Radius+7,true));
            }
            StripTo({-306,Inner.Y,1},{-306,Outer.Y,1});
        }
        else { StripTo({Inner.X,Sign*1906,1},{Outer.X,Sign*1906,1}); }
    }
}

void DressCampBay(FMesh& Wall, double X, double Y, int32 Bay, FRandomStream Stream)
{
    const FLinearColor Fabric(.19f,.018f,.024f,.22f);
    if (Bay >= 4) { return; }
    const double Span = 139. - 10.*Bay;
    const auto Drape = [&](int32 I, double V)
    {
        const double U = I/12. - 1.;
        const double Sag = (1.-U*U)*(45.-Bay*6.);
        return FVector(X+U*Span,Y+15+FMath::Cos(20.*U+V)*6.,
            300.-Sag-V*(61.-Bay*7.+7.*FMath::Cos(9.*U)));
    };
    for (int32 I=0; I<24; ++I)
    {
        const FVector A=Drape(I,0.), B=Drape(I+1,0.), C=Drape(I+1,1.), D=Drape(I,1.);
        const auto Cloth=Shade(Fabric,Stream.FRandRange(.82f,1.08f));
        Wall.Triangle(A,B,C,-FVector::RightVector,Cloth);
        Wall.Triangle(A,C,D,-FVector::RightVector,Cloth);
        Wall.Bar(D,C,2.,3.,Brass);
    }
    for (double Side : {-1.,1.})
    {
        Wall.Box({X+Side*Span,Y+20,294},{16,29,24},Bronze,2.);
    }
    if (Bay > 1) { return; }
    Wall.Box({X,Y+30,127},{260,48,11},Oak,2.);
    for (int32 Crate=0; Crate<3-Bay; ++Crate)
    {
        const double Center = X-78.+Crate*77.;
        const double Height = Stream.FRandRange(38.f,56.f);
        Wall.Box({Center,Y+32,133+Height*.5},{70,43,Height},Wood,2.);
        Wall.Box({Center,Y+30,133+Height},{72,45,9},Oak,1.);
        for (double Side : {-1.,1.})
        {
            Wall.Box({Center+Side*23,Y+8,133+Height*.5},{7,5,Height+6},Brass,1.);
        }
    }
}

void BuildGallery(FRecipe& Recipe, int32 Section, FRandomStream Stream, int32 Turn)
{
    const bool bTurned = Turn != 0;
    const int32 EastBays = Turn == 2 ? 5 : 6;
    const int32 NorthBays = Turn == 2 ? 3 : Turn == -1 ? 2 : 0;
    const int32 Bays = bTurned ? EastBays + NorthBays : (Section < 3 ? 6 : 3);
    const double NorthEdge = Turn == 2 ? 1600. : Turn == -1 ? 400. : 2000.;
    const double HalfWidth = Section < 3 ? 400. : 560.;
    BuildPaving(Recipe, (bTurned ? EastBays : Bays)*400., HalfWidth, Stream);
    if (bTurned)
    {
        for (FMesh& Floor : Recipe.Shell) { TurnMeshClockwise(Floor,0,NorthEdge); }
        if (Turn == 2)
        {
            const int32 FirstPatch = Recipe.Shell.Num();
            BuildPaving(Recipe,400.,400.,FRandomStream(Stream.GetUnsignedInt()));
            for (int32 Index = FirstPatch; Index < Recipe.Shell.Num(); ++Index)
            {
                for (FVector& Point : Recipe.Shell[Index].Positions) { Point += FVector(-400,1200,0); }
            }
        }
        BuildTurnTrim(Recipe.Shell[0],Turn);
    }
    for (int32 Bay = 0; Bay < Bays; ++Bay)
    {
        // Pair the blind arches in gallery B, keeping each section below 5,000 triangles.
        if (Section != 2 || Bay % 2 == 0) { Recipe.Shell.AddDefaulted(); }
        FMesh& Wall = Recipe.Shell.Last();
        const int32 FirstVertex = Wall.Positions.Num();
        const bool bNorth = bTurned && Bay >= EastBays;
        const double X = bNorth ? 1000. - NorthBays*400. + (Bay-EastBays)*400. : 200. + Bay*400.;
        const double Y = bNorth ? NorthEdge : HalfWidth;
        const bool bSupplies = Section == 1 && Bay < 2;
        Wall.Box({X,Y+(bSupplies ? 87. : 72.),200}, {400,bSupplies ? 26. : 56.,400}, DarkStone, 0);
        for (int32 Course = 0; Course < 6; ++Course)
        {
            const double Span = Course % 2 ? 100. : 400./3;
            for (int32 Block = 0; Block < (Course % 2 ? 4 : 3); ++Block)
            {
                const bool bRecess = bSupplies && Course == 2;
                Wall.Box({X-200+(Block+.5)*Span,Y+(bRecess ? 67. : 45.),33+Course*66.}, {Span-1.,20,65},
                    Shade(Slate,Stream.FRandRange(.72f,1.18f)), 2.2);
            }
        }
        Wall.Box({X,Y+28,28}, {398,26,56}, Stone, 3.);
        Wall.Box({X,Y+30,106}, {398,20,36}, DarkStone);
        for (double Height : {86.,126.}) { Wall.Box({X,Y+25,Height}, {398,22,6}, Limestone); }
        for (int32 I = 0; I < 8; ++I)
        {
            const double Offset = X - 200 + I*50.;
            Wall.Bar({Offset,Y+17,95},{Offset+25,Y+17,117},8,7,Stone);
            Wall.Bar({Offset+25,Y+17,117},{Offset+50,Y+17,95},8,7,Stone);
        }
        for (double Side : {-1.,1.})
        {
            const double Column = X + Side*174;
            Wall.Box({Column,Y+24,130}, {40,40,260}, Limestone, 3.);
            for (double Height : {24.,238.})
            {
                Wall.Box({Column,Y+22,Height},{51,44,40}, Stone, 3.);
                Wall.Box({Column,Y+23,Height+20},{50,46,9}, Limestone);
            }
        }
        const auto ArchPoint = [=](double Angle)
        {
            return FVector(X+174*FMath::Cos(Angle),Y+20,255+128*FMath::Sin(Angle));
        };
        for (int32 I = 0; I < 15; ++I)
        {
            Wall.Bar(ArchPoint(I*UE_PI/15), ArchPoint((I+1)*UE_PI/15), 34, I == 7 ? 46 : 32,
                Shade(Limestone,Stream.FRandRange(.76f,1.f)));
        }
        Wall.Box({X,Y+37,407}, {398,70,20}, Stone, 3.);
        // At the fixed isometric angle the foreground wall is shown in section.
        if (!bTurned)
        {
            Wall.Box({X,-Y-34,18}, {398,68,36}, Slate, 3.);
            Wall.Box({X,-Y-35,40}, {398,70,10}, Limestone);
        }
        if (Section == 1)
        {
            DressCampBay(Wall,X,Y,Bay,FRandomStream(Stream.GetUnsignedInt()));
        }
        else if (Section == 2)
        {
            for (int32 I = 0; I < (Bay%2 ? 4 : 1); ++I)
            {
                const double Size = I==0 ? 50. : Stream.FRandRange(8.f,20.f);
                Wall.Box({X+I*29-48,Y+8,234.-I*28.+Stream.FRandRange(-6.f,6.f)}, {Size,Size*.46,Size*.55},
                    Shade(Slate,.58f+.08f*I), 3., FRotator(39+I*23,12,17));
            }
        }
        if (bTurned && !bNorth) { TurnMeshClockwise(Wall,FirstVertex,NorthEdge); }
    }
    if (Section == 4)
    {
        FMesh& End = Recipe.Shell.AddDefaulted_GetRef();
        End.Box({1240,0,200},{48,1120,400},DarkStone);
        for (int32 Row = 0; Row < 6; ++Row)
        {
            for (int32 Tile = 0; Tile < 8; ++Tile)
            {
                End.Box({1210,-490.+Tile*140,33.+66*Row},{20,139,65},Shade(Slate,Stream.FRandRange(.8f,1.2f)),2.);
            }
        }
    }
}

void BuildCampLeaf(FMesh& Leaf, double Side)
{
    Leaf.Box({0,Side*85,150},{27,170,300},Shade(DarkStone,.44f),0);
    for (double Face : {-1.,1.})
    {
        const FVector Normal(Face,0,0);
        const auto Point=[&](double Across,double Height,double Depth)
        {
            return FVector(Face*Depth,Side*Across,Height);
        };
        // Narrow recessed joints and an understated split bronze seal leave the jamb signs dominant.
        for (int32 I=0; I<3; ++I)
        {
            const double Y=2.+56*I;
            const FLinearColor Tint=Shade(Slate,.29f+.044f*I);
            for (int32 K=0; K<3; ++K)
            {
                const double Edge[]={0,3,51,54}, Depth[]={13.5,16,16,13.5};
                const auto P=[&](int32 J,double Z){return Point(Y+Edge[J],Z,Depth[J]);};
                Leaf.Triangle(P(K,1),P(K+1,1),P(K+1,299),Normal,Tint);
                Leaf.Triangle(P(K,1),P(K+1,299),P(K,299),Normal,Tint);
            }
        }
        const auto Rim=[&](int32 Step,double Radius)
        {
            const double Angle=UE_DOUBLE_PI*(Step/8.-.5);
            return Point(1.+Radius*FMath::Cos(Angle),150+Radius*FMath::Sin(Angle),18.);
        };
        for (int32 I=0; I<8; ++I)
        {
            const FLinearColor Tint=Shade(Bronze,I%2 ? .27f : .38f);
            Leaf.Triangle(Rim(I,35),Rim(I,44),Rim(I+1,44),Normal,Tint);
            Leaf.Triangle(Rim(I,35),Rim(I+1,44),Rim(I+1,35),Normal,Tint);
            Leaf.Triangle(Point(1.,150,22),Rim(I,15),Rim(I+1,15),Normal,Tint);
        }
    }
}

void BuildLeaf(FMesh& Leaf, double Side)
{
    Leaf.Box({0,Side*85,150},{27,170,300},DarkStone,0);
    for (int32 I = 0; I < 3; ++I)
    {
        Leaf.Box({0,Side*(28+I*56),150},{31,55,297},Shade(Slate,.32f+.05f*I),2.);
    }
    for (double Face : {-1.,1.})
    {
        const auto SealPoint = [=](double Radius, double Angle)
        {
            return FVector(Face*19,Side*(1.+Radius*FMath::Cos(Angle)),150+Radius*FMath::Sin(Angle));
        };
        for (double Radius : {60.,112.})
        {
            const int32 Count = Radius > 80 ? 22 : 14;
            for (int32 I = 0; I < Count; ++I)
            {
                Leaf.Bar(SealPoint(Radius,UE_PI*(double(I)/Count-.5)),
                    SealPoint(Radius,UE_PI*(double(I+1)/Count-.5)),8,Radius > 80 ? 13 : 7,Shade(Bronze,.72f));
            }
        }
        for (int32 Ray = -1; Ray <= 1; ++Ray)
        {
            const double Angle = Ray*UE_PI/4;
            Leaf.Bar(SealPoint(11,Angle),SealPoint(109,Angle),7,8,Brass);
            Leaf.Box(SealPoint(112,Angle)+FVector(Face*5,0,0),{8,20,20},Bronze,1.5,FRotator(0,0,45));
        }
        Leaf.Box({Face*23,Side*9,150},{10,18,40},Bronze);
        Leaf.Box({Face*18,Side*2,150},{4,3,296},FLinearColor(.29f,.51f,.69f,.98f),.5);
        for (int32 Stud = -3; Stud <= 3; ++Stud)
        {
            Leaf.Box(SealPoint(89.,(Stud+.5)*UE_PI/8.)+FVector(Face*1.5,0,0),
                {9,6,6},Brass,1.,FRotator(0,0,45));
        }
        for (double Height : {22.,278.})
        {
            Leaf.Box({Face*17,Side*146,Height},{7,24,24},Brass,1.5,FRotator(0,0,45));
        }
    }
}

FRecipe BuildRecipe(int32 Section, int32 Seed, int32 Turn = 0)
{
    FRecipe Recipe;
    FRandomStream Stream(HashCombineFast(uint32(Seed), uint32(Section)));
    if (Section >= 1 && Section <= 4) { BuildGallery(Recipe, Section, Stream, Section == 2 ? Turn : 0); }
    if (Section == 3 && (Turn == 1 || Turn == 2))
    {
        // The gateway's +Y side now faces the camera. Swap its walls before adding the frame.
        for (FMesh& Mesh : Recipe.Shell)
        {
            for (FVector& Point : Mesh.Positions) { Point = FVector(1200-Point.X,-Point.Y,Point.Z); }
            for (FVector& Normal : Mesh.Normals) { Normal = FVector(-Normal.X,-Normal.Y,Normal.Z); }
        }
    }
    if (!HasGate(Section)) { return Recipe; }

    const double HalfWidth = Section >= 3 ? 560. : 400.;
    const double Span = HalfWidth-170;
    FMesh& FarPier = Recipe.Shell.AddDefaulted_GetRef();
    for (double Side : {-1.,1.})
    {
        FMesh& Pier = Side > 0 ? FarPier : Recipe.NearPier;
        for (double Face : {-1.,1.})
        {
            // Leave a 64 cm pocket through the centre for the travelling bronze relief.
            Pier.Box({Face*45,Side*(170+Span/2),150},{26,Span,300},DarkStone,0);
            for (int32 Row = 0; Row < 5; ++Row)
            {
                for (int32 Block = 0; Block < 3; ++Block)
                {
                    Pier.Box({Face*60,Side*(170+(Block+.5)*Span/3),30.+60*Row},
                        {14,Span/3-1,59},Shade(Slate,Stream.FRandRange(.83f,1.26f)),2.);
                }
            }
            Pier.Box({Face*64,Side*195,150},{29,48,296},Limestone,3.);
            for (double Height : {27.,273.})
            {
                Pier.Box({Face*62,Side*203,Height},{45,65,54},Stone,3.);
                Pier.Box({Face*60,Side*204,Height+19},{53,68,11},Limestone);
            }
        }
        Pier.Box({0,Side*(HalfWidth-18),150},{118,36,300},Slate);
    }
    Recipe.Crown.Box({0,0,343},{116,HalfWidth*2,86},Slate);
    for (double Face : {-1.,1.})
    {
        const auto Point = [Face](int32 I)
        {
            const double Angle = I*UE_PI/17.;
            return FVector(Face*60,195*FMath::Cos(Angle),319+78*FMath::Sin(Angle));
        };
        for (int32 I=0; I<17; ++I)
        {
            Recipe.Crown.Bar(Point(I),Point(I+1),36,I==8 ? 50 : 36,
                Shade(Limestone,Stream.FRandRange(.86f,1.22f)));
        }
        Recipe.Crown.Box({Face*75,0,394},{25,40,40},Stone,3.,FRotator(0,0,45));
    }
    const auto BuildGateLeaf = Section==0 ? BuildCampLeaf : BuildLeaf;
    BuildGateLeaf(Recipe.Left,-1.);
    BuildGateLeaf(Recipe.Right,1.);
    FRandomStream DustStream(HashCombineFast(uint32(Seed),0x6173u));
    for (double Face : {-1.,1.})
    {
        for (int32 I=0; I<12; ++I)
        {
            const double A=I*UE_PI/6.;
            const FVector Radial(0,FMath::Cos(A),FMath::Sin(A));
            const FVector Center(Face*24,0,0);
            Recipe.Pulse.Bar(Center+Radial*74.,Center+Radial*96.,6.,8.,FLinearColor(.11f,.46f,.76f,.98f));
            const double Size=DustStream.FRandRange(1.5f,4.5f);
            Recipe.Dust.Box({Face*DustStream.FRandRange(42.f,69.f),DustStream.FRandRange(-159.f,159.f),
                DustStream.FRandRange(200.f,292.f)}, {Size,Size,Size*1.4},Limestone,0.,FRotator(30,I*21.,33));
        }
    }
    return Recipe;
}

void BuildClosedFront(int32 Seed, TArray<PuzzleArt::FMesh>& Out)
{
    FRecipe Recipe = BuildRecipe(0, Seed);
    Out = MoveTemp(Recipe.Shell);
    Out.Add(MoveTemp(Recipe.NearPier));
    Out.Add(MoveTemp(Recipe.Crown));
    Out.Add(MoveTemp(Recipe.Left));
    Out.Add(MoveTemp(Recipe.Right));
}
}

AGirlSaviorPassageArt::AGirlSaviorPassageArt()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Threshold")));
    static ConstructorHelpers::FObjectFinder<UMaterialInstance> Finish(
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_MusicalPlatesSurface.MI_MusicalPlatesSurface"));
    Surface = Finish.Object;
}

void AGirlSaviorPassageArt::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    BuildArt();
}

void AGirlSaviorPassageArt::BeginPlay()
{
    Super::BeginPlay();
    // Cooked, preplaced actors skip OnConstruction, and PIE does not duplicate transient parts.
    if (Parts.IsEmpty()) { BuildArt(); }
    if (GirlSavior::PassageArt::HasGate(SectionIndex))
    {
        GetWorldTimerManager().SetTimer(CutawayTimer,this,&AGirlSaviorPassageArt::RefreshCutaway,.075f,true,0.f);
        RefreshEffects(0.f);
    }
}

void AGirlSaviorPassageArt::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(CutawayTimer);
    Super::EndPlay(EndPlayReason);
}

void AGirlSaviorPassageArt::BuildArt()
{
    using namespace GirlSavior::PassageArt;
    const FRecipe Recipe = BuildRecipe(SectionIndex,MasonrySeed,GalleryTurn);
    TArray<TObjectPtr<UProceduralMeshComponent>> Replacement;
    const auto Add = [&](const GirlSavior::PuzzleArt::FMesh& Mesh)
    {
        auto* Part = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
        Replacement.Add(Part);
        Part->SetupAttachment(GetRootComponent());
        GirlSavior::PuzzleArt::Configure(*Part);
        return GirlSavior::PuzzleArt::InstallSection(*Part,Mesh,Surface,
            float(HashCombineFast(uint32(MasonrySeed),Replacement.Num()) % 65521u))
            && Part->GetMaterial(0) == Surface;
    };

    bool bReady = SectionIndex >= 0 && SectionIndex <= 5 && IsValid(Surface);
    // Keep moving and foreground parts first, independent of gallery length.
    if (bReady && HasGate(SectionIndex))
    {
        bReady = Add(Recipe.Left) && Add(Recipe.Right) && Add(Recipe.NearPier) && Add(Recipe.Crown)
            && Add(Recipe.Pulse) && Add(Recipe.Dust);
    }
    for (const auto& Mesh : Recipe.Shell) { bReady = bReady && Add(Mesh); }
    if (ensureMsgf(bReady,TEXT("Invalid passage section %d or missing surface"),SectionIndex))
    {
        Swap(Parts,Replacement);
        if (HasGate(SectionIndex))
        {
            for (int32 Index : {0,1,2,Parts.Num()-1}) { Parts[Index]->ComponentTags.Add(TEXT("PassageOpaque")); }
            for (int32 Index : {4,5})
            {
                Parts[Index]->SetCastShadow(false);
                Parts[Index]->SetVisibility(false);
            }
        }
        // The streamed Camp owns the four arch frames. Only the sliding leaves and feedback travel.
        if (SectionIndex == 0)
            for (int32 Index : {2,3,Parts.Num()-1}) Parts[Index]->SetHiddenInGame(true);
        bCutAway = false;
        ApplyLeafTravel();
        for (auto& Part : Parts) { Part->RegisterComponent(); }
    }
    for (auto& Part : Replacement) { if (IsValid(Part)) { Part->DestroyComponent(); } }
}

void AGirlSaviorPassageArt::SetCampGalleryVisible(bool bFloorVisible, bool bWallsVisible)
{
    if (SectionIndex != 1) return;
    // BuildPaving batches the eight rows in two strips, followed by one section per wall bay.
    for (int32 Index = 0; Index < Parts.Num(); ++Index)
    {
        const bool bShow = Index < 2 ? bFloorVisible : bWallsVisible;
        if (Parts[Index]->IsVisible() != bShow) Parts[Index]->SetVisibility(bShow);
    }
}

void AGirlSaviorPassageArt::SetGalleryTurn(int32 QuarterTurns)
{
    if (SectionIndex != 2 && SectionIndex != 3) { return; }
    const int32 Wrapped = (QuarterTurns % 4 + 4) % 4;
    const int32 Turn = Wrapped == 3 ? -1 : Wrapped;
    if (GalleryTurn == Turn) { return; }
    if (SectionIndex == 3 && (GalleryTurn > 0) == (Turn > 0))
    {
        GalleryTurn = Turn;
        return;
    }
    GalleryTurn = Turn;
    BuildArt();
}

void AGirlSaviorPassageArt::ResetForThresholdChange()
{
    // One moving gate serves four physical sockets. Never carry a partial slide,
    // sparks or a cutaway from the old socket into a newly selected locked door.
    bTargetOpen = bWaitingForPath = bCutAway = false;
    OpenFraction = DustSeconds = PulseSeconds = 0.f;
    ApplyLeafTravel();
    RefreshEffects(0.f);
}

void AGirlSaviorPassageArt::SetGateOpen(bool bOpen)
{
    if (bTargetOpen == bOpen) { return; }
    bTargetOpen = bOpen;
    DustSeconds = .56f;
    RefreshEffects(0.f);
}

bool AGirlSaviorPassageArt::IsPhysicallyClear() const
{
    return bTargetOpen && OpenFraction >= 1.f && GirlSavior::PassageArt::HasGate(SectionIndex)
        && Parts.Num() >= 7 && IsValid(Parts[0]) && IsValid(Parts[1]);
}

bool AGirlSaviorPassageArt::IsMoving() const
{
    return OpenFraction != (bTargetOpen ? 1.f : 0.f);
}

void AGirlSaviorPassageArt::SetWaiting(bool bWaiting)
{
    if (bWaitingForPath == bWaiting) { return; }
    bWaitingForPath = bWaiting;
    PulseSeconds = 0.f;
    RefreshEffects(0.f);
}

void AGirlSaviorPassageArt::RefreshEffects(float DeltaSeconds)
{
    if (!GirlSavior::PassageArt::HasGate(SectionIndex) || Parts.Num() < 7) { return; }
    const auto* Settings = Cast<UGirlSaviorGameUserSettings>(UGameUserSettings::GetGameUserSettings());
    static const bool bForceReduced = FParse::Param(FCommandLine::Get(),TEXT("Passage61Reduced"));
    const bool bReduce = bForceReduced || (Settings && (Settings->GetVisualEffectQuality() == 0
        || Settings->GetReadingOptions().bReducedMotion));
    const bool bPulse = bWaitingForPath && !bTargetOpen && OpenFraction == 0.f;
    Parts[4]->SetVisibility(bPulse);
    if (bPulse)
    {
        PulseSeconds = FMath::Fmod(PulseSeconds+DeltaSeconds,1.6f);
        const double Scale = bReduce ? 1. : 1.-.12*FMath::Cos(PulseSeconds*UE_TWO_PI/1.6);
        Parts[4]->SetRelativeLocation(FVector(0,0,150));
        Parts[4]->SetRelativeScale3D(FVector(1,Scale,Scale));
    }
    DustSeconds = bReduce ? 0.f : FMath::Max(0.f,DustSeconds-DeltaSeconds);
    Parts[5]->SetVisibility(DustSeconds > 0.f);
    if (DustSeconds > 0.f)
    {
        const double Age = .56-DustSeconds;
        Parts[5]->SetRelativeLocation(FVector(0,0,-490.*Age*Age));
    }
    SetActorTickEnabled((bPulse && !bReduce) || DustSeconds > 0.f || IsMoving());
}

void AGirlSaviorPassageArt::ApplyLeafTravel()
{
    if (!GirlSavior::PassageArt::HasGate(SectionIndex) || Parts.Num() < 4) { return; }
    const double Offset = GirlSavior::PassageArt::TravelCm * FMath::SmoothStep(0.f,1.f,OpenFraction);
    Parts[0]->SetRelativeLocation(FVector(0,-Offset,0));
    Parts[1]->SetRelativeLocation(FVector(0,Offset,0));
    if (SectionIndex == 0)
        for (int32 Side : {0, 1}) Parts[Side]->SetVisibility(OpenFraction < 1.f);
}

void AGirlSaviorPassageArt::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!GirlSavior::PassageArt::HasGate(SectionIndex) || Parts.Num() < 4) { return; }
    const float Target = bTargetOpen ? 1.f : 0.f;
    if (Target != OpenFraction)
    {
        OpenFraction = FMath::FInterpConstantTo(OpenFraction,Target,DeltaSeconds,1.f/FMath::Clamp(SlideSeconds,.01f,.32f));
        ApplyLeafTravel();
        RefreshCutaway();
    }
    RefreshEffects(DeltaSeconds);
}

void AGirlSaviorPassageArt::RefreshCutaway()
{
    if (IsHidden() || Parts.Num() < 7) { return; }
    if (SectionIndex == 0) return; // The Camp platform owns its cutaway.
    // Camera looks along (+X,+Y) at 35 degrees. Only cut the foreground, never expose a closed opening.
    const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Pawn) { return; }
    const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
    const FVector View = GetActorTransform().InverseTransformVectorNoScale(FVector(1,1,0));
    const double Depth = View.X < 0 ? -Local.X : Local.X;
    const double AcrossAtGate = (View.Y < 0 ? -Local.Y : Local.Y) - Depth;
    const bool bForeground = Depth > -120 && Depth < 460 && AcrossAtGate < 230;
    if (bCutAway != bForeground)
    {
        bCutAway = bForeground;
        Parts[3]->SetVisibility(!bCutAway);
    }
    // Keep the cut jamb at the height of the gallery parapet. Immediately restoring the full
    // jamb at the first closing frame hides the traveller while they are still beside the gate.
    for (int32 Side=0; Side<2; ++Side)
    {
        const bool bNear = bCutAway && ((Side == 1) == (View.Y < 0));
        auto* Pier = Parts[Side == 1 ? Parts.Num()-1 : 2].Get();
        Pier->SetRelativeLocation(FVector(0,0,bNear ? -255. : 0.));
        Parts[Side]->SetVisibility(!bNear || OpenFraction < 1.f);
    }
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPassageArtTest, "GirlSavior.Expeditions.PassageArt.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorPassageArtTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::PassageArt;
    TestNotNull(TEXT("Saved stone, wood and bronze finish"),GetDefault<AGirlSaviorPassageArt>()->Surface.Get());
    for (int32 Turn : {-1,1,2})
    {
        const FRecipe Gallery = BuildRecipe(2,56,Turn);
        const int32 FloorCount = Turn == 2 ? 3 : 2;
        FBox FloorBounds(ForceInit);
        int32 Triangles = 0;
        for (int32 Index = 0; Index < Gallery.Shell.Num(); ++Index)
        {
            const FMesh& Mesh = Gallery.Shell[Index];
            TestTrue(TEXT("Turned shell buffers valid"),Mesh.IsValid());
            Triangles += Mesh.Indices.Num()/3;
            if (Index < FloorCount)
            {
                for (const FVector& Point : Mesh.Positions) { if (Point.Z < 0) { FloorBounds += Point; } }
            }
        }
        TestTrue(TEXT("Bent floor bounds include the outlet"),
            FloorBounds.Min.X == (Turn == 2 ? -400 : 0) && FloorBounds.Max.X == 800
            && FloorBounds.Min.Y == (Turn == -1 ? -2000 : -400)
            && FloorBounds.Max.Y == (Turn == 2 ? 1600 : Turn == -1 ? 400 : 2000));
        TestTrue(TEXT("Bent gallery component budget"),Gallery.Shell.Num()+6 <= 14);
        TestTrue(TEXT("Turn keeps the entrance gate centred"),FBox(Gallery.Crown.Positions).GetCenter().Size2D() < .01);
        AddInfo(FString::Printf(TEXT("Gallery turn %d shell: %d triangles"),Turn,Triangles));
        const FRecipe Gateway = BuildRecipe(3,56,Turn);
        FBox FirstWall(ForceInit);
        for (const FVector& Point : Gateway.Shell[3].Positions) { if (Point.Z > 100) { FirstWall += Point; } }
        TestTrue(TEXT("Gateway high wall stays behind the path"),
            Turn == -1 ? FirstWall.Min.Y > 500 : FirstWall.Max.Y < -500);
    }
    for (int32 Section = 0; Section <= 5; ++Section)
    {
        for (int32 Seed : {56, -171})
        {
            const FRecipe Recipe = BuildRecipe(Section,Seed);
            int32 TriangleCount = 0;
            const auto CheckMesh = [&](const GirlSavior::PuzzleArt::FMesh& Mesh)
            {
                TriangleCount += Mesh.Indices.Num()/3;
                return Mesh.IsValid();
            };
            for (const auto& Mesh : Recipe.Shell)
            {
                TestTrue(TEXT("Valid bounded shell mesh"),CheckMesh(Mesh));
            }
            if (HasGate(Section))
            {
                TestTrue(TEXT("Frame valid"),CheckMesh(Recipe.Crown) && CheckMesh(Recipe.NearPier));
                TestTrue(TEXT("Waiting and dust buffers valid"),CheckMesh(Recipe.Pulse) && CheckMesh(Recipe.Dust));
                for (double Side : {-1.,1.})
                {
                    const auto& Leaf = Side < 0 ? Recipe.Left : Recipe.Right;
                    TestTrue(TEXT("Leaf valid"),CheckMesh(Leaf));
                    const FBox Bounds(Leaf.Positions);
                    TestTrue(TEXT("Meeting edges, full coverage, and hardware stays inside the sliding pocket"),
                        FMath::Abs(Side > 0 ? Bounds.Min.Y : Bounds.Max.Y) < .01
                        && Bounds.Min.Z == 0 && Bounds.Max.Z == 300
                        && Bounds.Min.X > -32 && Bounds.Max.X < 32);
                    for (double Progress : {0.,.5,1.})
                    {
                        const FBox Moved = Bounds.ShiftBy({0,Side*TravelCm*Progress,0});
                        TestTrue(TEXT("Travel respects pocket stops and aperture"),
                            FMath::Max(FMath::Abs(Moved.Min.Y),FMath::Abs(Moved.Max.Y)) < 364.
                            && (Progress != 1. || Moved.Min.Y > 170. || Moved.Max.Y < -170.));
                    }
                }
            }
            TestTrue(TEXT("Bounded component count"),Recipe.Shell.Num() + (HasGate(Section) ? 6 : 0) <= 14);
            AddInfo(FString::Printf(TEXT("Section %d seed %d: %d triangles"),Section,Seed,TriangleCount));
        }
    }
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Transient gate world"),World)) { return false; }
    AGirlSaviorPassageArt* Gate = World->SpawnActor<AGirlSaviorPassageArt>(FVector(80,40,0),FRotator(0,90,0));
    if (TestNotNull(TEXT("Rotated passage"),Gate))
    {
        TInlineComponentArray<UProceduralMeshComponent*> Components(Gate);
        TestEqual(TEXT("Two leaves, two piers, crown, pulse and dust"),Components.Num(),7);
        int32 OpaqueParts = 0;
        for (auto* Part : Components)
        {
            if (Part->ComponentHasTag(TEXT("PassageOpaque"))) { ++OpaqueParts; }
            TestTrue(TEXT("Registered cosmetic surface"),Part->IsRegistered() && Part->GetMaterial(0)==Gate->Surface
                && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
        }
        TestEqual(TEXT("Opaque leaves and piers"),OpaqueParts,4);
        Gate->SetWaiting(true);
        Gate->Tick(.1f);
        TestFalse(TEXT("Waiting leaves remain closed"),Gate->IsPhysicallyClear());
        Gate->SetWaiting(false);
        Gate->SetGateOpen(true);
        Gate->Tick(Gate->SlideSeconds*.5f);
        TestTrue(TEXT("Opening in progress"),Gate->IsMoving());
        TestFalse(TEXT("Incomplete travel"),Gate->IsPhysicallyClear());
        Gate->SetGateOpen(false);
        TestTrue(TEXT("Closing in progress"),Gate->IsMoving());
        Gate->Tick(Gate->SlideSeconds);
        TestFalse(TEXT("Closed and settled"),Gate->IsMoving());
        TestFalse(TEXT("Reversed travel"),Gate->IsPhysicallyClear());
        Gate->SetGateOpen(true);
        Gate->Tick(1.f);
        TestTrue(TEXT("Settled leaves have cleared the pocket"),Gate->IsPhysicallyClear());
        TestFalse(TEXT("No animation tick at rest"),Gate->IsActorTickEnabled());
        Gate->SetGateOpen(false);
        Gate->Tick(.05f);
        Gate->Destroy();
    }
    World->DestroyWorld(false);
    return true;
}
#endif
