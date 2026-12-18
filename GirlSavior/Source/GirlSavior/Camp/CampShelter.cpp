#include "Camp/CampShelter.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"

namespace CampShelter::SailV1
{
namespace Art = GirlSavior::PuzzleArt;
using Art::FMesh;
const FLinearColor Plank(.32f,.145f,.061f,.36f);
const FLinearColor Canvas(.86f,.465f,.123f,.22f);
const FLinearColor Cord(.77f,.47f,.205f,.22f);
const FLinearColor Hide(.30f,.092f,.04f,.36f);
const FLinearColor Patch(.345f,.121f,.061f,.22f);
const FLinearColor Purple(.32f,.187f,.40f,.22f);
const FLinearColor Linen(.84f,.61f,.38f,.22f);

FLinearColor Shade(FLinearColor C, float Scale)
{
    return {C.R*Scale,C.G*Scale,C.B*Scale,C.A};
}

void Panel(FMesh& M, FVector A, FVector B, FVector C, FVector D, FVector Facing, FLinearColor Tint,
    bool bReverseSide = false)
{
    M.Triangle(A,B,C,Facing,Tint);
    M.Triangle(C,D,A,Facing,Tint);
    if (bReverseSide)
    {
        M.Triangle(A,B,C,-Facing,Shade(Tint,.81f));
        M.Triangle(C,D,A,-Facing,Shade(Tint,.81f));
    }
}

// Continuous turns of rope around a post. The last wrap crosses the others diagonally.
void Lash(FMesh& M, FVector Centre, double Radius, double Gauge, int32 Turns)
{
    const int32 Count = Turns*16;
    const auto Strand = [&](int32 I, int32 Side)
    {
        const double T = I*UE_TWO_PI/16, A = Side*UE_TWO_PI/6;
        const double Cross = I > Count-16 ? (I-Count+16)/16. : 0.;
        const double R = Radius + Gauge*(FMath::Cos(A)+1.55*FMath::Sin(Cross*UE_PI));
        return Centre + FVector(R*FMath::Cos(T),R*FMath::Sin(T),
            Gauge*(FMath::Sin(A) + 1.86*(I/16.-Turns*.5) - 4.7*Cross));
    };
    for (int32 I=0; I<Count; ++I)
    {
        for (int32 J=0; J<6; ++J)
        {
            const FVector A = Strand(I,J), B = Strand(I+1,J), D = Strand(I,J+1);
            Panel(M,A,B,Strand(I+1,J+1),D,(B-A)^(D-A),Shade(Cord,I%3 ? .85f : 1.f));
        }
    }
}

void Plot(FMesh& M)
{
    // Four low layout pegs and a coil. The unbuilt site has no physical obstruction.
    for (double X : {-81.,81.})
    {
        for (double Y : {-104.,104.})
        {
            M.Cylinder({X,Y,14},5,26,7,Plank);
            Lash(M,{X,Y,20},6,1.35,3);
        }
        for (int32 I=0; I<8; ++I)
        {
            const auto CordPoint = [X](double T)
            {
                return FVector(X,208*T-104,19-13*FMath::Sin(T*UE_PI));
            };
            M.Bar(CordPoint(I/8.),CordPoint((I+1)/8.),1.8,1.8,Cord);
        }
    }
    for (int32 I=0; I<4; ++I)
    {
        M.Box({52.-I*15,9.+I*2,5},{14,142.+I*3,8},Shade(Plank,.83f+.1f*I),1.2);
    }
    Lash(M,{31,40,13},15,2,3);
    M.Bar({-65,-46,3},{-30,-46,3},4,4,Hide);
    M.Bar({-30,-57,4},{-30,-35,4},8,7,Art::Iron);
}

// Front is -X, towards the approach. U runs from the high mooring to the low one.
FVector Sail(double U, double V)
{
    const double Across = FMath::Sin(UE_PI*U), Depth = FMath::Sin(UE_PI*V);
    const double Front = 237-62*U-26*Across;
    const double Back = 213-26*U-13*Across;
    const double Crease = FMath::Sin(34*V/(1+U)+4*U)*FMath::Exp(-5*U)
        + FMath::Sin(28*V/(2-U)-4*U)*FMath::Exp(-5*(1-U));
    return {-80+166*V+11*Across*(1-2*V), (2*U-1)*(107-6*Depth),
        FMath::Lerp(Front,Back,V)-12*Depth+2.6*Crease*Depth+2*Across*FMath::Sin(11*U+5*V)};
}

// Keep paint and stitch boundaries sharp but share light across neighbouring folds.
void SmoothCloth(FMesh& M, int32 First)
{
    TMap<FVector,FVector> Normals;
    for (int32 I=First; I<M.Positions.Num(); ++I)
    {
        if (M.Normals[I].Z>0)
            Normals.FindOrAdd(M.Positions[I],FVector::ZeroVector) += M.Normals[I];
    }
    for (int32 I=First; I<M.Positions.Num(); ++I)
    {
        if (const FVector* Normal = Normals.Find(M.Positions[I]))
            M.Normals[I] = Normal->GetSafeNormal()*(M.Normals[I].Z>0 ? 1. : -1.);
    }
}

void Roof(FMesh& M, FRandomStream& Random)
{
    for (int32 I=0; I<32; ++I)
    {
        for (int32 J=0; J<20; ++J)
        {
            const bool bPatch = I>=19 && I<28 && J>=5 && J<15;
            const bool bHem = I==0 || I==31 || J==0 || J==19;
            const FLinearColor Tint = bPatch ? Patch : bHem ? Shade(Canvas,1.16f) : Canvas;
            Panel(M,Sail(I/32.,J/20.),Sail((I+1)/32.,J/20.),Sail((I+1)/32.,(J+1)/20.),
                Sail(I/32.,(J+1)/20.),FVector::UpVector,Shade(Tint,Random.FRandRange(.92f,1.05f)),true);
        }
    }
    SmoothCloth(M,0);
    const auto Stitch = [&](double U, double V, double DU, double DV)
    {
        const FVector Lift(0,0,.7);
        M.Bar(Sail(U-DU,V-DV)+Lift,Sail(U+DU,V+DV)+Lift,1.95,1.8,Cord);
    };
    for (int32 I=0; I<9; ++I)
    {
        for (double V : {.25,.75}) Stitch((19.5+I)/32.,V,.002,.021);
        for (double U : {19./32.,28./32.}) Stitch(U,.275+.055*I,.017,.002);
    }
    for (int32 I=0; I<16; ++I) Stitch((I+.5)/16.,.02,.002,.019);
}

void Windbreaks(FMesh& M)
{
    for (double Sign : {-1.,1.})
    {
        const auto Point = [Sign](double U, double V)
        {
            const FVector Top = Sail(Sign>0 ? 1 : 0,U);
            const double Gather = .46*FMath::Sin(UE_PI*V);
            const double Billow = FMath::Sin(UE_PI*U);
            return FVector(FMath::Lerp(Top.X,86.,Gather+.28*V),
                Top.Y+Billow*V*(5+6*FMath::Sin(18*U)),
                FMath::Lerp(Top.Z,30.+12*Billow,V));
        };
        for (int32 I=0; I<16; ++I)
        {
            for (int32 J=0; J<10; ++J)
            {
                Panel(M,Point(I/16.,J/10.),Point((I+1)/16.,J/10.),
                    Point((I+1)/16.,(J+1)/10.),Point(I/16.,(J+1)/10.),
                    {0,Sign,0},Shade(Canvas,J==9 ? .94f : .76f),true);
            }
            M.Bar(Point(I/16.,.54)+FVector(0,Sign,0),Point((I+1)/16.,.54)+FVector(0,Sign,0),3,3,Cord);
        }
    }
}

void Frame(FMesh& M, FRandomStream& Random)
{
    for (double Y : {-96.,0.,96.})
    {
        M.Box({0,Y,7},{185,15,12},Art::Wood);
    }
    for (int32 I=0; I<12; ++I)
    {
        const double X = -88+I*16;
        M.Box({X,0,16},{15.7,Random.FRandRange(218,223),8},Shade(Plank,Random.FRandRange(.79f,1.2f)),1.3);
        for (double Y : {-94.,94.}) M.Cylinder({X,Y,20.2},1.35,.8,6,Art::Iron);
    }
    for (double U : {0.,1.})
    {
        for (double V : {0.,1.})
        {
            const FVector Tie = Sail(U,V);
            const double Height = Tie.Z+15;
            M.Box({Tie.X,Tie.Y,10},{22,22,20},Art::Stone,2.4);
            M.Cylinder({Tie.X,Tie.Y,Height*.5+9},8,Height-18,9,Plank);
            M.Cylinder({Tie.X,Tie.Y,Height},6.6,2,9,Shade(Plank,1.3f));
            Lash(M,Tie,9.3,2.2,4);
        }
    }
    M.Bar(Sail(0,1)-FVector(0,0,18),Sail(1,1)-FVector(0,0,18),9,10,Art::Wood);
    for (double U : {0.,1.})
        M.Bar(Sail(U,0)-FVector(0,0,18),Sail(U,1)-FVector(0,0,18),7,7,Art::Wood);
}

// Folded edges return to the deck and the sewn corners pinch inward.
void Quilt(FMesh& M, FVector Centre, double Length, double Width, double Loft, FLinearColor Tint)
{
    const int32 First = M.Positions.Num();
    const auto Point = [&](double U, double V)
    {
        const double A = FMath::Sin(U*UE_PI), B = FMath::Sin(V*UE_PI);
        return Centre+FVector((U-.5)*(Length+3*B),(V-.5)*(Width+3*A),
            Loft*FMath::Pow(FMath::Max(0.,A*B),.32)+A*B*1.35*FMath::Sin(12*V+5*U));
    };
    for (int32 I=0; I<16; ++I)
    {
        for (int32 J=0; J<12; ++J)
        {
            const bool bTrim = Length>60 && (I==1 || J==1 || J==10);
            const bool bBand = Length>60 && (I==3 || (I==4 && J%2==0));
            Panel(M,Point(I/16.,J/12.),Point((I+1)/16.,J/12.),
                Point((I+1)/16.,(J+1)/12.),Point(I/16.,(J+1)/12.),
                FVector::UpVector,bTrim ? FMath::Lerp(Tint,Linen,.46f) : bBand ? Shade(Tint,.58f) : Tint);
        }
    }
    SmoothCloth(M,First);
}

void Bedding(FMesh& M)
{
    for (double Y : {-49.,29.})
    {
        const FLinearColor Cover = Y<0 ? Canvas : Purple;
        M.Box({2,Y,24},{153,70,8},Art::Wood,1.6);
        M.Box({2,Y,30},{148,68,6},Shade(Cover,.72f),1.2);
        Quilt(M,{-16,Y,32},111,65,11,Cover);
        Quilt(M,{55,Y,33},34,56,16,Linen);
        Quilt(M,{31,Y,36},21,64,7,Shade(Cover,.76f));
    }

    // Liora's low slatted crate, brass corners and a worn travel book.
    M.Box({-36,84,38},{38,34,36},Art::Wood);
    for (double Z : {23.,53.}) M.Box({-36,84,Z},{42,36,6},Plank);
    for (double Y : {69.,99.}) M.Box({-56,Y,38},{4,5,26},Plank);
    M.Bar({-57,71,26},{-57,97,50},4,4,Plank);
    M.Bar({-57,71,50},{-57,97,26},4,4,Plank);
    for (double Z : {23.,53.})
        for (double Y : {69.,99.}) M.Box({-58,Y,Z},{3,6,6},Art::Brass,.6);
    const FRotator Turn(0,-13,0);
    for (double Z : {57.,64.}) M.Box({-36,84,Z},{26,20,2},Hide,.4,Turn);
    M.Box({-36,84,60.5},{24,18,5},Linen,.6,Turn);
    M.Box({-36,84,65.2},{8,6,.7},Art::Brass,.1,FRotator(0,32,0));

    // Peg, suspended satchel and tongue buckle, clear of the left pillow.
    M.Bar({-80,-107,143},{-80,-82,143},5,6,Plank);
    M.Bar({-80,-83,142},{-80,-83,149},5,5,Art::Brass);
    for (double Y : {-102.,-72.})
        M.Bar({-80,-90,145},{-80,Y,111},3,3,Hide);
    M.Box({-80,-87,98},{14,32,28},Hide,3);
    M.Box({-87,-87,105},{5,34,16},Shade(Hide,1.5f),2);
    M.Box({-90,-87,98},{2,7,17},Art::Wood,.4);
    M.Box({-92,-87,98},{2,8,7},Art::Brass,.4);
}

void Generate(FMesh (&Parts)[5], uint32 Seed)
{
    FRandomStream Random(Seed);
    Plot(Parts[0]);
    Frame(Parts[1],Random);
    Roof(Parts[2],Random);
    Windbreaks(Parts[3]);
    Bedding(Parts[4]);
}
} // namespace CampShelter::SailV1

void CampShelter::Build(AActor& Owner, bool bBuilt)
{
    using namespace SailV1;
    constexpr uint32 Seed = 7401;
    FMesh Parts[5];
    Generate(Parts,Seed);

    TInlineComponentArray<UProceduralMeshComponent*> Previous(&Owner);
    TArray<UProceduralMeshComponent*> Ready;
    for (int32 Index=0; Index<UE_ARRAY_COUNT(Parts); ++Index)
    {
        auto* Part = NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
        Art::Configure(*Part);
        Part->SetupAttachment(Owner.GetRootComponent());
        Part->SetRelativeRotation(FRotator(0,-15,0));
        Part->ComponentTags.Add(Index==0 ? TEXT("CampPlot") : TEXT("CampBuilt"));
        Part->SetVisibility((Index!=0)==bBuilt);
        if (!ensureMsgf(Art::InstallMusicalSurface(*Part,Parts[Index],Seed+Index),
            TEXT("Shelter part %d failed (%d indices)"),Index,Parts[Index].Indices.Num()))
        {
            Part->DestroyComponent();
            for (auto* Other : Ready) Other->DestroyComponent();
            return;
        }
        Ready.Add(Part);
    }
    for (auto* Part : Previous)
    {
        if (Part->ComponentHasTag(TEXT("CampPlot")) || Part->ComponentHasTag(TEXT("CampBuilt")))
            Part->DestroyComponent();
    }
    for (auto* Part : Ready) Part->RegisterComponent();
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampShelterGeometry, "GirlSavior.Camp.Shelter.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorCampShelterGeometry::RunTest(const FString& Parameters)
{
    using namespace CampShelter::SailV1;
    FMesh First[5], Repeat[5], Alternate[5];
    Generate(First,7401);
    Generate(Repeat,7401);
    Generate(Alternate,7402);
    int32 BuiltTriangles = 0;
    const FQuat Orientation = FRotator(0,-15,0).Quaternion();
    for (int32 Index=0; Index<5; ++Index)
    {
        const FMesh& Part = First[Index];
        TestTrue(TEXT("Valid geometry in both finishes"),Part.IsValid() && Alternate[Index].IsValid());
        TestTrue(TEXT("Deterministic geometry and finish"),Part.Positions==Repeat[Index].Positions
            && Part.Indices==Repeat[Index].Indices && Part.Colors==Repeat[Index].Colors
            && Part.Normals==Repeat[Index].Normals && Part.UVs==Repeat[Index].UVs);
        TestTrue(TEXT("Wear preserves topology"),Part.Indices==Alternate[Index].Indices);
        if (Index) BuiltTriangles += Part.Indices.Num()/3;
        for (const FMesh* Sample : {&First[Index],&Alternate[Index]})
        {
            for (const FVector& Point : Sample->Positions)
            {
                const FVector Local = Orientation.RotateVector(Point);
                if (FMath::Abs(Local.X)>129 || FMath::Abs(Local.Y)>151 || Local.Z<0 || Local.Z>253)
                {
                    AddError(FString::Printf(TEXT("Shelter part %d outside plot at %s"),Index,*Local.ToString()));
                    return false;
                }
            }
        }
    }
    TestTrue(TEXT("Cosmetic wear on the same sail"),First[2].Positions==Alternate[2].Positions
        && First[2].Colors!=Alternate[2].Colors);
    TestTrue(TEXT("High left mooring"),Sail(0,0).Z-Sail(1,0).Z>60.);
    TestTrue(TEXT("Open edge above bedding"),Sail(.5,0).Z>170.);
    AddInfo(FString::Printf(TEXT("Plot %d triangles, built shelter %d"),First[0].Indices.Num()/3,BuiltTriangles));
    return true;
}
#endif
