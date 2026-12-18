#include "Camp/GirlSaviorCampPlatform.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camera/GirlSaviorCameraSettings.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Expeditions/Passages/GirlSaviorPassageArt.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace GirlSavior::CampPlatformV2
{
using PuzzleArt::FMesh;

const FLinearColor Limestone(.205f,.159f,.117f,.05f);
const FLinearColor Basalt(.085f,.073f,.089f,.05f);
const FLinearColor Bronze(.35f,.178f,.058f,.60f);

FLinearColor Shade(FLinearColor Color, float Factor)
{
    return {Color.R*Factor, Color.G*Factor, Color.B*Factor, Color.A};
}

void Quad(FMesh& Mesh, FVector A, FVector B, FVector C, FVector D, FLinearColor Color,
    FVector Normal = FVector::UpVector)
{
    Mesh.Triangle(A,B,C,Normal,Color);
    Mesh.Triangle(A,C,D,Normal,Color);
}

// Open underside. Uneven shoulders catch the grazing light above the dark joints.
void Block(FMesh& Mesh, FRandomStream& Random, FVector Base, double Length, double Width,
    double Height, bool bAlongY, FLinearColor Tint, bool bFractured = false)
{
    const double X = (bAlongY ? Width : Length)*.5;
    const double Y = (bAlongY ? Length : Width)*.5;
    const FVector Corners[] = {{-X,-Y,0},{X,-Y,0},{X,Y,0},{-X,Y,0}};
    FVector Rim[4], Top[4];
    const FLinearColor Color = Shade(Tint,Random.FRandRange(.76f,1.14f));
    const int32 Scar = bFractured ? Random.RandRange(0,3) : INDEX_NONE;
    for (int32 I=0; I<4; ++I)
    {
        const double Cut = FMath::Min3(X,Y,Height)*Random.FRandRange(.12f,.29f);
        const FVector Inset(FMath::Sign(Corners[I].X)*Cut, FMath::Sign(Corners[I].Y)*Cut, 0);
        const double Crest = I==Scar ? Height*Random.FRandRange(.55f,.86f) : Height;
        Rim[I] = Base + Corners[I] + FVector(0,0,Crest-Cut);
        Top[I] = Base + Corners[I] - Inset*(I==Scar ? 1.65 : 1.) + FVector(0,0,Crest);
    }
    Quad(Mesh,Top[0],Top[1],Top[2],Top[3],Color);
    for (int32 I=0; I<4; ++I)
    {
        const int32 J = (I+1)%4;
        const FVector Side = (Corners[I]+Corners[J]).GetSafeNormal();
        Quad(Mesh,Base+Corners[I],Base+Corners[J],Rim[J],Rim[I],Shade(Color,.79f),Side);
        Quad(Mesh,Rim[I],Rim[J],Top[J],Top[I],Shade(Color,1.23f),Side+FVector::UpVector);
    }
}

void Course(FMesh& Mesh, FRandomStream& Random, FVector Start, bool bAlongY, double Span,
    int32 Count, double Width, double Height, bool bBroken)
{
    const FVector Axis = bAlongY ? FVector::RightVector : FVector::ForwardVector;
    const double Pitch = Span/Count;
    double From = 0;
    for (int32 I=0; I<Count; ++I)
    {
        const double To = I+1==Count ? Span : Pitch*(I+1+Random.FRandRange(-.16f,.16f));
        const double Rise = bBroken ? Height*Random.FRandRange(.42f,1.09f) : Height;
        Block(Mesh,Random,Start+Axis*((To+From)*.5),To-From-1.6,Width, Rise,bAlongY,
            bBroken ? FLinearColor(.154f,.128f,.131f,.05f) : Basalt,bBroken);
        From = To;
    }
}

void Paving(FMesh& Mesh)
{
    Quad(Mesh,{-1200,-1200,0},{1200,-1200,0},{1200,1200,0},{-1200,1200,0},Basalt);
    Quad(Mesh,{1200,-900,0},{3000,-900,0},{3000,900,0},{1200,900,0},Basalt);
    Quad(Mesh,{-900,1200,0},{900,1200,0},{900,3000,0},{-900,3000,0},Basalt);
}

// Flush cut stone borders follow the building axes. The interrupted bronze corners remain visible after upgrades.
void Plot(FMesh& Mesh, FVector Centre, double HalfX, double HalfY)
{
    const FRotator Rotation(0,45,0);
    for (const double Sign : {-1.,1.})
    {
        for (const bool bSide : {false,true})
        {
            const double HalfLength = bSide ? HalfY : HalfX;
            const auto Place = [&](double Along, double Across, double Z)
            {
                return Centre + Rotation.RotateVector(bSide ? FVector(Across*Sign,Along,Z)
                    : FVector(Along,Across*Sign,Z));
            };
            const double Edge = bSide ? HalfX : HalfY;
            const double Pitch = (HalfLength-11)*.5;
            for (int32 I=0; I<4; ++I)
            {
                const double Mid = Pitch*(I-1.5);
                Quad(Mesh,Place(Mid-Pitch*.48,Edge-9,1),Place(Mid+Pitch*.48,Edge-9,1),
                    Place(Mid+Pitch*.48,Edge+9,1),Place(Mid-Pitch*.48,Edge+9,1),Shade(Limestone,I%2 ? .72f : .91f));
            }
            const FVector Key = Place(Sign*(bSide ? -HalfLength : HalfLength),Edge,1);
            Mesh.Box(Key,{21,21,3},Bronze,.6,Rotation);
            Mesh.Box(Key+FVector(0,0,1.7),{11,11,1},Basalt,.2);
        }
    }
}

void Roundel(FMesh& Mesh)
{
    const FVector Hearth(20,60,0);
    const auto Point = [&](double Radius, double Sector, double Z)
    {
        const double Angle = Sector*UE_DOUBLE_PI/12;
        return Hearth+FVector(Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle),Z);
    };
    for (int32 I=0; I<24; ++I)
    {
        const double A = I+.026, B = I+.974;
        Quad(Mesh,Point(114,A,.8),Point(159,A,.8),Point(159,B,.8),Point(114,B,.8),
            Shade(Limestone,I%3 ? .63f : .87f));
        Quad(Mesh,Point(163,A,.75),Point(169,A,.75),Point(169,B,.75),Point(163,B,.75),Bronze);
        if (I%3==0)
        {
            Quad(Mesh,Point(119,I+.5,1.3),Point(136,I+.21,1.3),
                Point(154,I+.5,1.3),Point(136,I+.79,1.3),Bronze);
        }
    }
}

// A fractured pentagonal foot and an off-centre ridge give each fallen fragment a distinct silhouette.
void Fragment(FMesh& Mesh, FRandomStream& Random, FVector Base, double Radius)
{
    const double Angle = Random.FRandRange(0.f,6.28f);
    const FVector Peak = Base + FVector(.21,-.19,Random.FRandRange(.61f,1.15f))*Radius;
    const FLinearColor Color = Shade(Limestone,Random.FRandRange(.48f,1.f));
    FVector Foot[5], Shoulder[5];
    for (int32 I=0; I<5; ++I)
    {
        const double A = Angle + I*(2*UE_DOUBLE_PI/5.) + Random.FRandRange(-.21f,.21f);
        const FVector Edge = FVector(FMath::Cos(A),FMath::Sin(A),0)*Radius*Random.FRandRange(.73f,1.1f);
        Foot[I] = Base + Edge;
        Shoulder[I] = Base + Edge*.78 + FVector(0,0,Radius*Random.FRandRange(.3f,.62f));
    }
    for (int32 I=0; I<5; ++I)
    {
        const int32 J = (I+1)%5;
        Quad(Mesh,Foot[I],Foot[J],Shoulder[J],Shoulder[I],Shade(Color,.72f),Foot[I]-Base);
        Mesh.Triangle(Shoulder[I],Shoulder[J],Peak,FVector::UpVector,Color);
    }
}

// Each opening has local axes across the wall, outward into the tunnel and up.
struct FOpening
{
    FVector Origin;
    bool bAlongY;
    double HalfWidth, HalfWall;

    FVector At(double Across, double Depth, double Z) const
    {
        return Origin + (bAlongY ? FVector(Depth,Across,Z) : FVector(Across,Depth,Z));
    }
    FVector Across() const { return bAlongY ? FVector::RightVector : FVector::ForwardVector; }
    FVector Inward() const { return bAlongY ? -FVector::ForwardVector : -FVector::RightVector; }
};

const FOpening Openings[] = {
    {{1200,0,0},true,200,1200}, {{0,1200,0},false,200,1200},
    {{3000,0,0},true,170,900}, {{2100,900,0},false,170,900},
    {{900,2100,0},true,170,900}, {{0,3000,0},false,170,900}
};

void WallBase(FMesh& Mesh, FRandomStream& Random, const FOpening& Wall)
{
    const double Span = Wall.HalfWall-Wall.HalfWidth;
    for (double Start : {-Wall.HalfWall,Wall.HalfWidth})
    {
        Course(Mesh,Random,Wall.At(Start,0,-46),Wall.bAlongY,Span,FMath::RoundToInt(Span/132.),70,108,false);
        const double Middle = Start+Span*.53;
        for (int32 I=0; I<2; ++I)
        {
            const double Offset = I*25.-38. + Random.FRandRange(-6.f,6.f);
            const double Depth = Random.FRandRange(-72.f,-47.f);
            Fragment(Mesh,Random,Wall.At(Middle+Offset,Depth,0),I==0 ? 22. : 8.+I*2.);
        }
    }
}

void Courtyard(FMesh& Mesh, FRandomStream& Random)
{
    for (bool bY : {false,true})
    {
        Course(Mesh,Random,{-1200,-1200,-46},bY,2400,16,70,88,false);
        Course(Mesh,Random,{-1200,-1200,42},bY,2400,15,65,41,true);
    }
    WallBase(Mesh,Random,Openings[0]);
    WallBase(Mesh,Random,Openings[1]);
    Plot(Mesh,{-325,-345,0},101,134);
    Plot(Mesh,{-550,555,0},126,147);
    Plot(Mesh,{560,-350,0},129,151);
    Roundel(Mesh);
}

void Galleries(FMesh& Mesh, FRandomStream& Random)
{
    for (int32 I=2; I<6; ++I) WallBase(Mesh,Random,Openings[I]);
    for (bool bY : {false,true})
    {
        const FVector Start = bY ? FVector(-900,1235,-46) : FVector(1235,-900,-46);
        Course(Mesh,Random,Start,bY,1730,12,70,91,false);
        Course(Mesh,Random,Start+FVector(0,0,45),bY,1730,13,65,44,true);
    }
}

void Arch(FMesh& Mesh, FRandomStream& Random, const FOpening& Wall)
{
    const FLinearColor Trim(.113f,.077f,.064f,.05f);
    const double Gap = Wall.HalfWidth;
    const double Length = Wall.HalfWall-Gap-78;
    for (double Sign : {-1.,1.})
    {
        const double Start = Sign<0 ? -Wall.HalfWall : Gap+78;
        const int32 Count = FMath::RoundToInt(Length/143.);
        Course(Mesh,Random,Wall.At(Start,0,62),Wall.bAlongY,Length,Count,72,86,false);
        Course(Mesh,Random,Wall.At(Start,0,148),Wall.bAlongY,Length,Count,72,87,false);
        Course(Mesh,Random,Wall.At(Start,0,235),Wall.bAlongY,Length,Count,72,Random.FRandRange(102.f,117.f),false);
        // A 300 cm leaf slides 174 cm to either side. The solid pocket closes
        // bevel seams and the triangular space between the jamb and vault.
        if (Gap == 170.)
        {
            for (double Depth : {-28.,28.})
            {
                const auto P = [&](double U, double Z) { return Wall.At(Sign*U,Depth,Z); };
                Quad(Mesh,P(170,0),P(368,0),P(368,326),P(170,326),Basalt,
                    Depth < 0 ? Wall.Inward() : -Wall.Inward());
            }
            Quad(Mesh,Wall.At(Sign*170,-28,326),Wall.At(Sign*368,-28,326),
                Wall.At(Sign*368,28,326),Wall.At(Sign*170,28,326),Basalt);
        }
        for (int32 I=0; I<3; ++I)
        {
            Block(Mesh,Random,Wall.At(Sign*(Gap+39),0,62+54*I),78,96,54,Wall.bAlongY,Trim);
        }
        Block(Mesh,Random,Wall.At(Sign*(Gap+39),0,224),78,110,23,Wall.bAlongY,Trim);
    }
    // Shallow elliptical vault. Both faces and the underside are visible on return.
    const auto Point = [&](double Step, double Band, double Side)
    {
        const double A = Step*UE_DOUBLE_PI/11;
        return Wall.At((Gap+Band)*FMath::Cos(A),Side,247+(Gap*.69+Band)*FMath::Sin(A));
    };
    for (int32 I=0; I<11; ++I)
    {
        const double A=I+.012, B=I+.988, Inner=I==5 ? -9. : 0., Outer=I==5 ? 86. : 74.;
        const FLinearColor Color=Shade(Trim,I==5 ? 1.24f : Random.FRandRange(.65f,1.12f));
        const double Face=I==5 ? 58. : Random.FRandRange(44.f,52.f);
        for (double Side : {-Face,Face})
            Quad(Mesh,Point(A,Inner,Side),Point(A,Outer,Side),Point(B,Outer,Side),Point(B,Inner,Side),
                Color,Side<0 ? Wall.Inward() : -Wall.Inward());
        for (double Band : {Outer,Inner})
            Quad(Mesh,Point(A,Band,-Face),Point(B,Band,-Face),Point(B,Band,Face),Point(A,Band,Face),
                Shade(Color,.80f),(Point(I+.5,1,0)-Point(I+.5,0,0))*(Band==Outer ? 1. : -1.));
        for (double Edge : {A,B})
            Quad(Mesh,Point(Edge,Inner,-Face),Point(Edge,Outer,-Face),Point(Edge,Outer,Face),Point(Edge,Inner,Face),
                Shade(Color,.58f),Point(Edge,Inner,0)-Point(I+.5,Inner,0));
    }
}

// Cast relief on a single jamb. All motifs stay clear of the actual doorway.
void Signet(FMesh& Mesh, const FOpening& Wall, int32 Index, bool bGathering)
{
    if (Index<2) return;
    const double Center = (Index==2 || Index==3) ? -209. : 209.;
    const auto P = [&](double U,double V,double Depth=0.) {return Wall.At(Center+U,-51-Depth,148+V);};
    const auto Medal = [&](double U,double V,double W,double H,const FLinearColor& Color, double Depth=2.)
    {
        const auto Point = [&](int32 I,double Scale,double Rise)
        {
            const double A=UE_TWO_PI*I/12;
            return P(U+W*Scale*FMath::Cos(A),V+H*Scale*FMath::Sin(A),Rise);
        };
        for (int32 I=0; I<12; ++I)
        {
            const FVector Normal=Point(I,1,0)-P(U,V);
            Quad(Mesh,Point(I,1,-4),Point(I+1,1,-4),Point(I+1,.82,Depth),Point(I,.82,Depth),Color,Normal);
            Mesh.Triangle(P(U,V,Depth+2),Point(I,.82,Depth),Point(I+1,.82,Depth),Wall.Inward(),Color);
        }
    };
    const FLinearColor Gold(.74f,.36f,.076f,.6f);
    if (Index==2)
    {
        const FLinearColor Red(.59f,.024f,.046f,.22f);
        for (int32 I=0; I<6; ++I)
        {
            const auto Node=[&](int32 J,bool bTop)
            {
                return P(-34+J*11.,bTop ? 53-4*FMath::Min(J,6-J) : -26-(J*19)%37,(J%2)*6.+2.);
            };
            Quad(Mesh,Node(I,true),Node(I+1,true),Node(I+1,false),Node(I,false),Red,Wall.Inward());
        }
        Medal(-33,54,5,5,Gold,9);
        Medal(22,54,5,5,Gold,9);
        for (double Z : {-19.,12.})
        {
            const double Offset=Z<0 ? 8. : -5.;
            for (int32 J=0; J<8; ++J)
            {
                if (J==1 && Z<0) continue;
                const auto Link=[&](int32 K)
                {
                    const double A=K*UE_DOUBLE_PI/4;
                    return P(Offset+10*FMath::Cos(A),Z+19*FMath::Sin(A),Z<0 ? 17 : 12);
                };
                Mesh.Bar(Link(J),Link(J+1),5,5,Gold);
            }
        }
    }
    if (Index==3)
    {
        Medal(0,3,23,17,Gold,8);
        for (int32 I=0; I<4; ++I) Medal(-25.5+17*I,I==0 || I==3 ? 22 : 36,7,10,Gold,6);
        for (int32 I=-1; I<=1; ++I)
            Mesh.Triangle(P(12*I-4,-20),P(12*I+3,-19),P(12*I-12,-56),Wall.Inward(),Bronze);
    }
    if (Index==4)
    {
        const FRotator Rotation(0,Wall.bAlongY ? 90 : 0,0);
        const auto Box=[&](FVector Point,FVector Size,FLinearColor Color){ Mesh.Box(Point,Size,Color,1.,Rotation); };
        Box(P(0,0,2),{66,11,101},PuzzleArt::Wood);
        if (!bGathering)
        {
            Box(P(-7,-28,12),{18,13,44},Bronze);
            for (double X : {-6.,6.}) Mesh.Cylinder(P(X,24,15),5.5,65,8,PuzzleArt::Iron);
            for (double Z : {-6.,34.}) Box(P(0,Z,15),{27,15,7},Gold);
            Box(P(15,-13,15),{6,8,19},Gold);
        }
        else
        {
            Box(P(0,0,17),{70,32,55},PuzzleArt::Wood);
            for (double X : {-23.,23.}) Box(P(X,0,34),{6,5,52},Gold);
            Box(P(0,9,37),{69,6,6},Bronze);
            Medal(0,0,10,11,Gold,42);
        }
    }
    if (Index==5)
    {
        Medal(0,0,40,40,Gold,6);
        Medal(0,0,36,36,FLinearColor(.028f,.19f,.22f,.22f),9);
        for (int32 I=0; I<8; ++I)
        {
            const double A=I*UE_DOUBLE_PI/4.;
            const double R=I%2 ? 22. : 35.;
            const FVector Tip=P(R*FMath::Cos(A),R*FMath::Sin(A),11);
            for (double Side : {-1.,1.})
                Mesh.Triangle(Tip,P(-Side*6*FMath::Sin(A),Side*6*FMath::Cos(A),13),P(0,0,19),
                    Wall.Inward(),Side>0 ? Gold : Bronze);
        }
    }
}
}

AGirlSaviorCampPlatform::AGirlSaviorCampPlatform()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("CampOrigin")));
    RootComponent->SetMobility(EComponentMobility::Static);
    Deck = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Deck"));
    Ruins = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ruins"));
    Halls = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Halls"));
    for (auto* Part : {Deck.Get(),Ruins.Get(),Halls.Get()})
    {
        Part->SetupAttachment(RootComponent);
        GirlSavior::PuzzleArt::Configure(*Part);
        Part->SetMobility(EComponentMobility::Static);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paving(
        TEXT("/Game/Art/Materials/Expeditions/MI_AbyssFloor.MI_AbyssFloor"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/M_AbyssPuzzleSurface.M_AbyssPuzzleSurface"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Crown(
        TEXT("/Game/Art/Materials/Camp/M_CampMasonry.M_CampMasonry"));
    CrownMaterial = Crown.Object;
    PavingMaterial = Paving.Object;
    MasonryMaterial = Stone.Object;
}

void AGirlSaviorCampPlatform::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    RebuildPlatform();
}

void AGirlSaviorCampPlatform::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    // Placed actors can stream without rerunning construction. Restore non-serialized primitive data as well.
    if (!Deck->GetNumSections() || Ruins->GetNumSections()!=3 || Halls->GetNumSections()!=9)
    {
        RebuildPlatform();
    }
    else
    {
        ApplySurfaceParameters();
    }
}

void AGirlSaviorCampPlatform::ApplySurfaceParameters()
{
    // One uninterrupted world-space paving pattern. Real perimeter stones replace the rectangular shader trim.
    Deck->SetCustomPrimitiveDataVector3(0,FVector(3200,3200,0));
    const uint32 Seed = static_cast<uint32>(WeatheringSeed);
    Deck->SetCustomPrimitiveDataVector3(4,FVector(0,Seed&65535u,Seed>>16));
    Ruins->SetCustomPrimitiveDataFloat(0,static_cast<float>(Seed%65521u));
    Halls->SetCustomPrimitiveDataFloat(0,static_cast<float>(Seed%65521u));
}

namespace GirlSavior::CampPlatformV2
{
void WriteSection(UProceduralMeshComponent* Part, int32 Section, const FMesh& Mesh, UMaterialInterface* Material)
{
    if (!ensure(Mesh.IsValid())) return;
    const bool bVisible = Section>=Part->GetNumSections() || Part->IsMeshSectionVisible(Section);
    TArray<FProcMeshTangent> Tangents;
    Tangents.Reserve(Mesh.Normals.Num());
    for (const FVector& Normal : Mesh.Normals)
    {
        const FVector Axis=FMath::Abs(Normal.Z)>.85 ? FVector::RightVector : FVector::UpVector;
        Tangents.Emplace(FVector::CrossProduct(Axis,Normal).GetSafeNormal(),false);
    }
    Part->SetMaterial(Section,Material);
    Part->CreateMeshSection_LinearColor(Section,Mesh.Positions,Mesh.Indices,Mesh.Normals,Mesh.UVs,Mesh.Colors,Tangents,false,false);
    if (!bVisible) Part->SetMeshSectionVisible(Section,false);
}
}

void AGirlSaviorCampPlatform::RebuildPlatform()
{
    using namespace GirlSavior::CampPlatformV2;
    FRandomStream Random(WeatheringSeed);
    FMesh FloorMesh, CampMesh, HallMesh;
    Paving(FloorMesh);
    Courtyard(CampMesh,Random);
    Galleries(HallMesh,Random);
    if (!ensure(FloorMesh.IsValid() && CampMesh.IsValid() && HallMesh.IsValid() && PavingMaterial && MasonryMaterial))
    {
        return;
    }
    GirlSavior::PuzzleArt::InstallSection(*Deck,FloorMesh,PavingMaterial,0);
    GirlSavior::PuzzleArt::InstallSection(*Ruins,CampMesh,MasonryMaterial,0);
    GirlSavior::PuzzleArt::InstallSection(*Halls,HallMesh,MasonryMaterial,0);
    for (int32 I=0; I<6; ++I) RebuildCrown(I);
    for (int32 I=2; I<6; ++I)
    {
        FMesh Pair;
        for (double Sign : {-1.,1.}) GirlSavior::PassageArt::BuildCampLeaf(Pair,Sign);
        const FOpening& Wall=Openings[I];
        const FRotator Rotation(0,Wall.bAlongY ? 0 : 90,0);
        for (auto& Position : Pair.Positions) Position=Wall.Origin+Rotation.RotateVector(Position);
        for (auto& Normal : Pair.Normals) Normal=Rotation.RotateVector(Normal);
        WriteSection(Halls,I+3,Pair,MasonryMaterial);
    }
    ApplySurfaceParameters();
}

void AGirlSaviorCampPlatform::RebuildCrown(int32 Index)
{
    using namespace GirlSavior::CampPlatformV2;
    FRandomStream Random(WeatheringSeed ^ (Index*319));
    FMesh Mesh;
    Arch(Mesh,Random,Openings[Index]);
    Signet(Mesh,Openings[Index],Index,bResourceGathering);
    if (!ensure(Mesh.IsValid())) return;
    auto* Part = Index<2 ? Ruins.Get() : Halls.Get();
    const int32 Section = Index<2 ? Index+1 : Index-1;
    // Marker changes rebuild one section without resetting an in-progress cut.
    UMaterialInterface* Surface = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Section));
    WriteSection(Part,Section,Mesh,Surface ? Surface : CrownMaterial.Get());
}

void AGirlSaviorCampPlatform::SetSelectedThreshold(const FVector& WorldLocation)
{
    using namespace GirlSavior::CampPlatformV2;
    const FVector Local=GetActorTransform().InverseTransformPosition(WorldLocation);
    for (int32 I=2; I<6; ++I)
    {
        const bool bDormant = FVector::DistSquared2D(Openings[I].Origin,Local)>FMath::Square(90.);
        if (Halls->IsMeshSectionVisible(I+3)!=bDormant) Halls->SetMeshSectionVisible(I+3,bDormant);
    }
}

void AGirlSaviorCampPlatform::SetResourceGatheringMarker(bool bGathering)
{
    if (bResourceGathering==bGathering) return;
    bResourceGathering = bGathering;
    RebuildCrown(4);
}

void AGirlSaviorCampPlatform::SetViewerLocation(const FVector& WorldLocation)
{
    const auto* World = GetWorld();
    if (!World) return;
    const auto* Controller = World->GetFirstPlayerController();
    const auto* Camera = Controller ? Cast<AGirlSaviorPlayerCameraManager>(Controller->PlayerCameraManager) : nullptr;
    const float Seconds = Camera ? Camera->GetCameraSettings().FadeSeconds : .15f;
    UpdateCutaway(WorldLocation, World->GetDeltaSeconds() / FMath::Max(.01f, Seconds));
}

void AGirlSaviorCampPlatform::UpdateCutaway(const FVector& WorldLocation, float FadeStep)
{
    using namespace GirlSavior::CampPlatformV2;
    const FVector Local=GetActorTransform().InverseTransformPosition(WorldLocation);
    for (int32 I=0; I<6; ++I)
    {
        const auto& Wall = Openings[I];
        const FVector Offset = Local-Wall.Origin;
        const double Behind = -FVector::DotProduct(Offset,Wall.Inward());
        const double Across = FVector::DotProduct(Offset,Wall.Across())-Behind;
        // A closed leaf stops the hero just before the plane. Never cut the wall
        // on that side. The camera looks along the positive XY diagonal.
        const bool bOccludes = Behind > 0. && Behind < 470. && FMath::Abs(Across) < Wall.HalfWall+60;
        const float Next = FMath::FInterpConstantTo(CrownFade[I], bOccludes ? 1.f : 0.f, FadeStep, 1.f);
        if (Next == CrownFade[I]) continue;
        auto* Part = I<2 ? Ruins.Get() : Halls.Get();
        const int32 Section = I<2 ? I+1 : I-1;
        auto* Material = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Section));
        if (!Material) Material = Part->CreateDynamicMaterialInstance(Section, CrownMaterial);
        if (!Material) continue;
        Material->SetScalarParameterValue(TEXT("CampBaseZ"), GetActorLocation().Z);
        Material->SetScalarParameterValue(TEXT("ForegroundFade"), Next);
        CrownFade[I] = Next;
    }
}
