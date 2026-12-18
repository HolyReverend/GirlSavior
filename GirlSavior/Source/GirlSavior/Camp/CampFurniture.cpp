#include "Camp/CampFurniture.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"

namespace CampFurniture
{
namespace V1
{
using GirlSavior::PuzzleArt::FMesh;
using FPaint = FLinearColor;
const FVector X(1,0,0), Y(0,1,0), Z(0,0,1);
const FPaint Oak(.39f,.17f,.067f,.36f), Walnut(.20f,.076f,.035f,.36f);
const FPaint Steel(.26f,.209f,.176f,.60f), Cast(.136f,.115f,.118f,.60f);
const FPaint Bronze(.57f,.30f,.115f,.60f), Brass(.77f,.46f,.185f,.60f);
const FPaint Parchment(.92f,.65f,.348f,.22f), Ink(.125f,.042f,.025f,.22f);
const FPaint Leather(.251f,.046f,.029f,.22f), Shadow(.037f,.021f,.020f,.22f);

FPaint Tint(FPaint C, float Scale)
{
    return {C.R*Scale,C.G*Scale,C.B*Scale,C.A};
}

void Quad(FMesh& M, FVector A, FVector B, FVector C, FVector D, FVector Facing, FPaint Color)
{
    M.Triangle(A,B,C,Facing,Color);
    M.Triangle(A,C,D,Facing,Color);
}

// Lathed fittings use the same local centimetre projection and finish masks as the planks.
void Ring(FMesh& M, FVector Centre, FVector Axis, double Outer, double Bore, double Depth,
    FPaint Color, int32 Sides=16)
{
    const FVector U = Axis.Equals(Z) ? X : Z;
    const FVector V = Axis ^ U;
    const FVector Half = Axis * (.5*Depth);
    auto Radius = [&](int32 I)
    {
        const double Angle = (I%Sides)*UE_TWO_PI/Sides;
        return U*FMath::Cos(Angle)+V*FMath::Sin(Angle);
    };
    for (int32 I=0; I<Sides; ++I)
    {
        const FVector A = Radius(I), B = Radius(I+1);
        const FVector P = Centre + A*Outer, Q = Centre + B*Outer;
        const FVector R = Centre + A*Bore, S = Centre + B*Bore;
        Quad(M,P-Half,Q-Half,Q+Half,P+Half,A+B,Color);
        if (Bore>0.) Quad(M,R-Half,S-Half,S+Half,R+Half,-A-B,Tint(Color,.53f));
        for (double Sign : {-1.,1.})
        {
            const FVector Offset = Half*Sign;
            if (Bore>0.) Quad(M,P+Offset,Q+Offset,S+Offset,R+Offset,Offset,Color);
            else M.Triangle(P+Offset,Q+Offset,Centre+Offset,Offset,Color);
        }
    }
}

void Bolt(FMesh& M, FVector At, FVector Axis, double Radius=2.)
{
    Ring(M,At,Axis,Radius*1.35,0,1.,Cast,10);
    Ring(M,At+Axis*.85,Axis,Radius,0,1.4,Bronze,6);
}

void FieldChest(FMesh& M, FRandomStream& Wear)
{
    for (int32 I=0; I<4; ++I)
    {
        M.Box({0,0,19.+14*I},{173,109,14},Tint(Walnut,Wear.FRandRange(.86f,1.24f)),1.0);
    }
    for (int32 I=0; I<8; ++I)
    {
        M.Box({-78.75+22.5*I,0,74},{22.45,116,12},Tint(Oak,Wear.FRandRange(.85f,1.16f)),1.);
    }

    for (double S : {-1.,1.})
    {
        M.Box({0,S*55,15},{166,5,8},Oak,1.);
        for (double T : {-1.,1.})
        {
            M.Box({S*78,T*47,7},{24,22,14},Walnut);
            M.Box({S*78,T*47,10},{24.8,22.8,5},Steel,.8);
            M.Box({S*81,T*54,42},{15,6,58},Steel,1.);
            M.Box({S*86,T*48,42},{6,17,58},Cast,1.);
            M.Box({S*81,T*49,73},{19,19,12},Steel,1.);
            for (double H : {22.,58.,73.})
            {
                Bolt(M,{S*81,T*(H>70 ? 58.2 : 57),H},Y*T);
                Bolt(M,{S*(H>70 ? 90.5 : 89),T*48,H},X*S);
            }
        }
    }
    M.Box({0,57,65},{26,6,12},Cast);
    M.Box({0,61,64},{21,4,8},Bronze);
    M.Box({0,64,57},{13,4,17},Steel);
    M.Box({0,66.1,56},{7,.75,4},Shadow,.3);
    for (double S : {-1.,1.}) Bolt(M,{S*9,63,64},Y,1.15);
}

// Uneven woven and paper edges. Keep the centre flat so the ink never sinks into the map.
void Sheet(FMesh& M, FVector Centre, double Width, double Depth, FPaint Color, FRandomStream& Wear)
{
    const FVector Corners[] = {{-1,-1,0},{1,-1,0},{1,1,0},{-1,1,0}};
    for (int32 I=0; I<4; ++I)
    {
        const FVector A = Corners[I], B = Corners[(I+1)%4];
        const FVector Out = (A+B)*.5;
        FVector Last = Centre + A*FVector(Width,Depth,0);
        for (int32 J=1; J<=18; ++J)
        {
            FVector P = Centre + (A+(B-A)*(J/18.))*FVector(Width,Depth,0);
            if (J!=18) P += Out*Wear.FRandRange(-1.3f,.6f);
            const FVector Below = -.6*Z;
            M.Triangle(Centre,Last,P,Z,Color);
            Quad(M,Last,P,P+Below,Last+Below,Out,Tint(Color,.55f));
            Last = P;
        }
    }
}

void InkStroke(FMesh& M, FVector2D Start, FVector2D End, double Width=2.2, double Height=81.55)
{
    const FVector Side = (FVector(End-Start,0)^Z).GetSafeNormal()*(Width*.5);
    const FVector A(Start,Height), B(End,Height);
    Quad(M,A+Side,A-Side,B-Side,B+Side,Z,Ink);
}

void Room(FMesh& M, FVector2D C, double R=6)
{
    for (double S : {-1.,1.})
    {
        InkStroke(M,C+FVector2D(-R-1,S*R),C+FVector2D(R+1,S*R));
        InkStroke(M,C+FVector2D(S*R,-R),C+FVector2D(S*R,R));
    }
}

void Scroll(FMesh& M, FVector At)
{
    Ring(M,At,Y,6.6,2.,43,Tint(Parchment,.87f));
    for (double S : {-1.,1.})
    {
        Ring(M,At+Y*(21.6*S),Y,5.,4.1,.4,Walnut);
        Ring(M,At+Y*(2*S),Y,7.2,6.4,2.,Walnut);
    }
    M.Box(At+Z*6.7,{4,5,3},Bronze,.6);
}

void Cartography(FMesh& M, FRandomStream& Wear)
{
    Sheet(M,{0,0,80.68},74,57,Leather,Wear);
    // The hem catches on the left corner. Leave the locking tongue completely free.
    FVector Last(-71,59,75);
    for (int32 I=1; I<=16; ++I)
    {
        const double Along = -71.+3*I;
        const FVector Edge(Along,59.5+FMath::Sin(I*1.6),76.-7*FMath::Sin(I*UE_PI/16)+Wear.FRandRange(-1.f,1.f));
        const FVector A(Last.X,55.25,80.78), B(Along,55.25,80.78);
        const FVector C(Along,59,80.1), D(Last.X,59,80.1);
        Quad(M,A,B,C,D,Z,Leather);
        Quad(M,D,C,Edge,Last,Y,Tint(Leather,I%3==0 ? .79f : 1.1f));
        Last = Edge;
    }
    Sheet(M,{-5,0,81.29},57,43,Parchment,Wear);
    for (double S : {-1.,1.})
    {
        M.Box({-12,S*46,84.8},{39,10,7.4},Oak,.9);
        for (double T : {-1.,1.}) M.Box({-12+T*16,S*46,85},{2.5,10.4,7.8},Bronze,.5);
        for (int32 I=0; I<18; ++I)
        {
            const FVector P(-67+I*7.7,S*54,80.84);
            Quad(M,P,P+X*4,P+X*4+Y,P+Y,Z,Tint(Oak,1.32f));
        }
    }
    Room(M,{-14,0},10);
    Room(M,{-45,-21});
    Room(M,{-45,20});
    Room(M,{-18,30},4);
    Room(M,{8,-29});
    InkStroke(M,{-45,-15},{-45,14});
    InkStroke(M,{-45,0},{-24,0});
    InkStroke(M,{-39,20},{-18,20});
    InkStroke(M,{-18,19},{-18,26});
    InkStroke(M,{-14,-10},{-14,-29});
    InkStroke(M,{-15,-29},{2,-29});
    for (int32 I=0; I<7; ++I) InkStroke(M,{-4.+6*I,0},{-1.+6*I,0},1.6);
    for (int32 I=0; I<6; ++I)
    {
        const double H = 6.*I;
        InkStroke(M,{16,H},{16,H+2.8},1.45);
        InkStroke(M,{16+H,33},{19+H,33},1.45);
    }
    // Faded ruling inside the paper's irregular edge.
    for (double S : {-1.,1.})
    {
        InkStroke(M,{-58,39*S},{48,39*S},.48);
        InkStroke(M,{-5+53*S,-39},{-5+53*S,39},.48);
    }
    Scroll(M,{58,-14,87.3});
}

void SurveyEquipment(FMesh& M)
{
    // Trace over the old dotted survey route, one ink layer higher.
    InkStroke(M,{-4,0},{34,0},2.8,81.83);
    Room(M,{16,-14},5);
    Room(M,{16,20});
    Room(M,{39,0},5);
    InkStroke(M,{16,-9},{16,14});
    InkStroke(M,{16,-19},{16,-29});
    InkStroke(M,{14,-29},{17,-29});

    M.Box({76,-10,86},{19,94,10},Walnut);
    for (double H : {-25.,29.})
    {
        M.Box({76,H,86},{20,6,11},Bronze,.9);
        Bolt(M,{66,H,86},-X,1.4);
    }
    Scroll(M,{76,1,97.6});
    Ring(M,{75,-42,99},Z,9,7,16,Steel);
    Ring(M,{75,-42,107},Z,9.4,7,1.5,Brass);
    Ring(M,{75,-42,98},Z,7.1,0,.8,Shadow);
    Ring(M,{84,-42,99},Y,6,4,3,Bronze);
    M.Box({65,43,83.8},{29,19,6},Parchment);
    M.Box({65,43,87.6},{31,21,2},Walnut,.65);
    M.Box({70,43,89},{4,21.5,1.2},Leather,.2);
    M.Bar({49,15,82.5},{49,40,82.5},2.5,2.5,Cast);
}

void MachineFrame(FMesh& M)
{
    // Extrude the curved arch through the entire frame. Leave the underside open to the floor.
    for (double S : {-1.,1.})
    {
        M.Box({S*56,0,9},{35,104,18},Steel,2.);
        M.Box({S*58,0,37},{39,73.6,46.6},Cast,2.);
        for (double T : {-1.,1.})
        {
            M.Bar({S*68,44*T,15},{S*68,34*T,67},10,12,Steel);
            Bolt(M,{S*50,44*T,18},Z,4.);
        }
    }
    for (int32 I=0; I<20; ++I)
    {
        auto Curve = [](int32 K)
        {
            const double A = K*UE_PI/20.;
            return FVector(39*FMath::Cos(A),0,17+36*FMath::Sin(A));
        };
        const FVector A = Curve(I), B = Curve(I+1);
        Quad(M,A-Y*37,B-Y*37,B+Y*37,A+Y*37,-Z,Cast);
        for (double T : {-1.,1.})
        {
            const FVector Offset = Y*(37*T);
            Quad(M,A+Offset,B+Offset,FVector(B.X,0,64)+Offset,FVector(A.X,0,64)+Offset,T*Y,Steel);
            const FVector Lip = Y*(38*T);
            Quad(M,A+Lip,B+Lip,B+Lip+Z*3,A+Lip+Z*3,T*Y,Bronze);
        }
    }
    M.Box({0,0,66},{166,92,12},Cast);
    // A bronze inspection port let into the outer cheek of the casting.
    M.Box({79,40,47},{19,17,18},Cast);
    M.Box({79,49,47},{16,2,15},Bronze,.65);
    M.Box({79,50.2,47},{12,1,11},Shadow,.25);
    M.Box({79,51,47},{6,2,6},FPaint(.92f,.38f,.06f,.8f),.7,FRotator(45,0,0));
    for (double S : {-1.,1.})
    {
        Ring(M,{S*46,37,48},Y,6.4,4.,2.,Steel);
        Ring(M,{S*46,37.5,48},Y,4.2,0,1.3,Shadow);
    }
}

void Gear(FMesh& M)
{
    const FVector Centre(82,0,32);
    Ring(M,Centre,X,27,19,12,Steel,32);
    Ring(M,Centre+X*6,X,26,23,2,Bronze,32);
    Ring(M,Centre,X,12,0,25,Bronze);
    Ring(M,Centre+X*13,X,8,0,4,Cast,8);
    Ring(M,Centre+X*15,X,4,0,2,Steel,6);
    for (int32 I=0; I<16; ++I)
    {
        const double A = I*UE_TWO_PI/16;
        const FVector Radius(0,FMath::Sin(A),FMath::Cos(A));
        M.Box(Centre+Radius*28,{13,6.5,8},Bronze,1.,FRotator(0,0,I*22.5));
        if (I%2==0) M.Bar(Centre+Radius*10,Centre+Radius*21,6,6,Steel);
    }
}

void WorkSurface(FMesh& M, FRandomStream& Wear)
{
    for (int32 I=0; I<5; ++I)
    {
        const double Row = -44.+I*22;
        M.Box({0,Row,78},{Wear.FRandRange(177.f,181.f),21.9,12},Tint(Oak,Wear.FRandRange(.76f,1.16f)),1.3);
        for (int32 J=0; J<9; ++J)
        {
            const FVector P(Wear.FRandRange(-83.f,61.f), Row+Wear.FRandRange(-9.f,9.f),84.13);
            M.Triangle(P,P+X*Wear.FRandRange(6.f,22.f),P+Y*Wear.FRandRange(.25f,.96f)+X*3,Z,
                J%3==0 ? Tint(Oak,1.42f) : Walnut);
        }
    }
    for (double S : {-1.,1.})
    {
        M.Box({S*62,33,85},{13,46,2.4},Steel,.8);
        M.Box({S*62,55,75},{13,4,21},Steel,.8);
        for (double Row : {16.,47.}) Bolt(M,{S*62,Row,86.2},Z,2.55);
        Bolt(M,{S*62,57,75},Y,2.55);
    }

    // Reclaimed cylindrical housing with two mounting flanges.
    for (double S : {-1.,1.})
    {
        M.Box({-58+S*15,-26,87},{10,44,6},Steel);
        for (double T : {-1.,1.}) Bolt(M,{-58+S*15,-26+T*16,90},Z,1.8);
    }
    for (int32 I=0; I<12; ++I)
    {
        auto Edge = [](int32 K)
        {
            return FVector(13*FMath::Cos(K*UE_PI/12),0,13*FMath::Sin(K*UE_PI/12));
        };
        const FVector A = Edge(I), B = Edge(I+1), C(-58,-26,89);
        Quad(M,C+A-Y*19,C+B-Y*19,C+B+Y*19,C+A+Y*19,A+B,Steel);
        Quad(M,C+A*.8-Y*19,C+B*.8-Y*19,C+B*.8+Y*19,C+A*.8+Y*19,-A-B,Cast);
        for (double S : {-1.,1.})
        {
            const FVector End = C+Y*(19*S);
            Quad(M,End+A,End+B,End+B*.8,End+A*.8,S*Y,Bronze);
        }
    }
    // Open-ended spanner, with a forged strip down the handle and an eye at its tail.
    M.Bar({-15,-22,86},{19,-11,86},7,4,Steel);
    M.Bar({-14,-22,88},{19,-11,88},2,.6,Cast);
    Ring(M,{23,-10,86},Z,7,3.8,4,Steel,12);
    M.Bar({-13,-28,86},{-17,-16,86},6,4,Steel);
    M.Bar({-12,-28,86},{-24,-32,86},6,4,Steel);
    M.Bar({-16,-16,86},{-28,-20,86},6,4,Steel);
}

void Vise(FMesh& M)
{
    M.Box({59,-26,88},{43,42,8},Steel);
    for (double S : {-1.,1.})
    {
        for (double T : {-1.,1.}) Bolt(M,{59+S*17,-26+T*17,92},Z,2.1);
        M.Box({60+S*12,-26,103},{13,25,24},Cast);
        M.Box({60+S*12,-26,116},{14,34,10},Steel);
        M.Box({60+S*5.2,-26,116},{2,33,9},Bronze,.5);
    }
    Ring(M,{61,-26,102},X,5,0,55,Steel);
    Ring(M,{83,-26,102},X,11,0,11,Bronze);
    Ring(M,{96,-26,102},X,3.5,0,17,Cast);
    for (int32 I=0; I<5; ++I) Ring(M,{90.+I*2,-26,102},X,4,0,1,Steel,12);
    Ring(M,{104,-26,102},X,5,0,6,Bronze);
    M.Bar({104,-38,89},{104,-14,115},3.8,3.8,Steel);
    for (double S : {-1.,1.}) Ring(M,{104,-26+12*S,102+13*S},X,4,0,7,Brass,10);
}

void Mount(AActor& Owner, FName Part, FMesh& M, uint32 Seed, bool bTable, bool bSurvey=false, bool bShow=true)
{
    auto* Piece = FindObjectFast<UProceduralMeshComponent>(&Owner,Part);
    if (!Piece)
    {
        Piece = NewObject<UProceduralMeshComponent>(&Owner,Part,RF_Transient);
        Piece->SetupAttachment(Owner.GetRootComponent());
    }
    GirlSavior::PuzzleArt::Configure(*Piece);
    Piece->SetRelativeLocationAndRotation(bTable ? FVector(65,65,-90) : FVector(0,120,-90),
        FRotator(0,bTable ? 115 : 165,0));
    Piece->ComponentTags.AddUnique(bSurvey ? FName(TEXT("CampSurvey")) : FName(TEXT("CampFurnitureBase")));
    if (!ensureAlwaysMsgf(GirlSavior::PuzzleArt::InstallMusicalSurface(*Piece,M,Seed),
        TEXT("Camp furniture %s invalid, %d triangles"), *Part.ToString(), M.Indices.Num()/3)) return;
    Piece->SetHiddenInGame(!bShow);
    if (!Piece->IsRegistered()) Piece->RegisterComponent();
}
}

void BuildTable(AActor& Owner, bool bSurvey)
{
    const uint32 Seed = GirlSavior::PuzzleArt::CosmeticSeed(TEXT("FieldChest.V1"), Owner.GetActorLocation());
    FRandomStream Wear(Seed);
    V1::FMesh Chest, Map, Equipment;
    V1::FieldChest(Chest,Wear);
    V1::Cartography(Map,Wear);
    V1::SurveyEquipment(Equipment);
    V1::Mount(Owner,TEXT("FieldChestV1"),Chest,Seed,true);
    V1::Mount(Owner,TEXT("FieldMapV1"),Map,Seed,true);
    V1::Mount(Owner,TEXT("SurveyRackV1"),Equipment,Seed,true,true,bSurvey);
}

void BuildWorkshop(AActor& Owner)
{
    const uint32 Seed = GirlSavior::PuzzleArt::CosmeticSeed(TEXT("MachineBench.V1"), Owner.GetActorLocation());
    FRandomStream Wear(Seed);
    V1::FMesh Frame, Tools;
    V1::MachineFrame(Frame);
    V1::Gear(Frame);
    V1::WorkSurface(Tools,Wear);
    V1::Vise(Tools);
    V1::Mount(Owner,TEXT("MachineFrameV1"),Frame,Seed,false);
    V1::Mount(Owner,TEXT("BenchToolsV1"),Tools,Seed,false);
}
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampFurnitureGeometryTest, "GirlSavior.Camp.Furniture.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCampFurnitureGeometryTest::RunTest(const FString& Parameters)
{
    using namespace CampFurniture::V1;
    TArray<FVector> Previous;
    TArray<FLinearColor> PreviousFinish;
    for (int32 Seed : {71,71,73})
    {
        FRandomStream Wear(Seed);
        FMesh Chest, Map, Equipment, Frame, Tools;
        FieldChest(Chest,Wear);
        Cartography(Map,Wear);
        SurveyEquipment(Equipment);
        MachineFrame(Frame);
        Gear(Frame);
        WorkSurface(Tools,Wear);
        Vise(Tools);
        TArray<FVector> Positions;
        TArray<FLinearColor> Finish;
        for (const FMesh* Part : {&Chest,&Map,&Equipment,&Frame,&Tools})
        {
            TestTrue(TEXT("Valid finite mesh under 5000 triangles per section"),Part->IsValid());
            Positions.Append(Part->Positions);
            Finish.Append(Part->Colors);
        }
        const FBox Bounds(Positions);
        TestTrue(FString::Printf(TEXT("Mounted silhouettes fit their plots (%s)"), *Bounds.ToString()), Bounds.Min.Z>=-.01 && Bounds.Max.Z<125.
            && Bounds.Min.X>-95. && Bounds.Max.X<110. && Bounds.Min.Y>-60. && Bounds.Max.Y<68.);
        TestTrue(TEXT("Survey kit stays on the lid"),FBox(Equipment.Positions).Min.Z>=80.);
        if (!Previous.IsEmpty())
        {
            TestEqual(TEXT("Consistent furniture topology"),Previous.Num(),Positions.Num());
            TestTrue(TEXT("Only a new seed changes plank wear and cloth edges"),
                (Previous==Positions)==(Seed==71) && (PreviousFinish==Finish)==(Seed==71));
        }
        Previous = MoveTemp(Positions);
        PreviousFinish = MoveTemp(Finish);
    }
    return true;
}
#endif
