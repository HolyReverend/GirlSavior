#include "Expeditions/Traps/GirlSaviorFloorVisuals.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "GameFramework/Actor.h"
#include "Expeditions/Traps/GirlSaviorFloorGeometry.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceConstant.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::FloorArt
{
using namespace PuzzleArt;

enum EPart : int32
{
    Room, Slab, Stonework, UpperBoot, Boot, Dust, Contact, FirstSplit
};

const FLinearColor Ink(.001f,.001f,.001f,.05f);
const FLinearColor Chalk(.56f,.44f,.30f,.05f);
const FLinearColor Amber(.46f,.23f,.065f,1.f);

UMaterialInstanceConstant* FloorFinish()
{
    static TWeakObjectPtr<UMaterialInstanceConstant> Finish;
    if (!Finish.IsValid())
    {
        Finish = LoadObject<UMaterialInstanceConstant>(nullptr,
            TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_BetrayingFloor.MI_BetrayingFloor"));
    }
    return Finish.Get();
}

FLinearColor Shade(FLinearColor Color, float Value)
{
    return {Color.R * Value, Color.G * Value, Color.B * Value, Color.A};
}

void Stroke(FMesh& Mesh, FVector A, FVector B, double Width, FLinearColor Tint)
{
    const FVector Offset = FVector::CrossProduct(B-A, FVector::UpVector).GetSafeNormal() * Width * .5;
    Mesh.Triangle(A-Offset, A+Offset, B+Offset, FVector::UpVector, Tint);
    Mesh.Triangle(A-Offset, B+Offset, B-Offset, FVector::UpVector, Tint);
}

// The same profile builds both boots. Scale around the contact plane, including hardware.
void BootShape(FMesh& Mesh, FVector Origin, double Yaw)
{
    const FRotator Turn(0,Yaw,0);
    const auto Point = [&](FVector P) { return Origin + Turn.RotateVector(P*1.2); };
    const FLinearColor Leather(.42f,.15f,.055f,.36f);
    const FLinearColor Welt(.48f,.205f,.066f,.60f);
    const FLinearColor Sole(.033f,.016f,.009f,.36f);
    struct FRing
    {
        double X, RadiusX, RadiusY, Z;
    };
    constexpr int32 Sides = 24;
    const auto OnRing = [&](FRing Ring, int32 Index)
    {
        const double Angle = Index*(2.*UE_DOUBLE_PI/Sides);
        const double Cosine = FMath::Cos(Angle);
        return Point({Ring.X+Ring.RadiusX*Cosine,Ring.RadiusY*FMath::Sin(Angle)*(1.+.065*Cosine),Ring.Z});
    };
    // Share radial highlights around a band, retaining sharp creases between bands.
    const auto Band = [&](FRing From, FRing To, FLinearColor Tint)
    {
        const auto NormalAt = [&](int32 I)
        {
            return FVector::CrossProduct(OnRing(From,I+1)-OnRing(From,I-1),
                OnRing(To,I)-OnRing(From,I)).GetSafeNormal();
        };
        for (int32 I=0; I<Sides; ++I)
        {
            const FVector A = OnRing(From,I), B = OnRing(From,I+1);
            const FVector C = OnRing(To,I+1), D = OnRing(To,I);
            const FVector N0 = NormalAt(I), N1 = NormalAt(I+1);
            const int32 First = Mesh.Positions.Num();
            Mesh.Triangle(A,B,C,N0+N1,Tint);
            Mesh.Triangle(A,C,D,N0+N1,Tint);
            for (int32 J=First; J<Mesh.Positions.Num(); ++J)
            {
                const FVector P = Mesh.Positions[J];
                Mesh.Normals[J] = P==A || P==D ? N0 : N1;
            }
        }
    };
    const auto Cap = [&](FRing Ring, FVector Normal, FLinearColor Tint)
    {
        for (int32 I=0; I<Sides; ++I)
        {
            Mesh.Triangle(Point({Ring.X,0,Ring.Z}),OnRing(Ring,I),OnRing(Ring,I+1),Normal,Tint);
        }
    };
    for (const FRing Pad : {FRing{-9.5,6.6,6.3,0},FRing{8.8,7.5,6.6,0}})
    {
        Cap(Pad,-FVector::UpVector,Sole);
        Band(Pad,{Pad.X,Pad.RadiusX+.25,Pad.RadiusY+.2,2.4},Sole);
    }
    const FRing Base{0,16.3,8.1,1.9}, Edge{0,16.85,8.4,3.55}, Stitch{0,16.5,8.25,4.35};
    Cap(Base,-FVector::UpVector,Sole);
    Band(Base,Edge,Sole);
    Band(Edge,Stitch,Welt);
    const FRing Toe{0,16,7.95,5.1}, Crown{-.25,15.65,7.7,7.7}, Instep{-2.6,13.3,7.3,10};
    Band(Stitch,Toe,Shade(Leather,.62f));
    Band(Toe,Crown,Leather);
    Band(Crown,Instep,Shade(Leather,1.3f));
    const FRing Ankle{-7.2,8.25,6.8,13.1}, Strap{-7.45,8.55,7.3,13.5}, Top{-7.6,8.4,7.3,16.4};
    Band(Instep,Ankle,Leather);
    Band(Ankle,Strap,Welt);
    Band(Strap,Top,Shade(Leather,.35f));
    const FRing Fold{-8,8.2,7.4,18.9}, Cuff{-8,9.5,8.8,19.5}, Lip{-8,9.65,9,22.4};
    Band(Top,Fold,Leather);
    Band(Fold,Cuff,Shade(Leather,.6f));
    Band(Cuff,Lip,Shade(Leather,1.4f));
    const FRing Mouth{-8,7.85,7.1,23}, Lining{-8,6.8,6,22.5}, Inside{-8,6,5.5,16};
    Band(Lip,Mouth,Welt);
    Band(Mouth,Lining,Shade(Leather,1.7f));
    Band(Lining,Inside,Sole);
    Cap(Inside,FVector::UpVector,Ink);
    for (double Side : {-1.,1.})
    {
        const auto Buckle = [&](double X, double Z) { return Point({-6.7+X,Side*7.26,14.95+Z}); };
        for (double Sign : {-1.,1.})
        {
            Mesh.Bar(Buckle(-3,Sign*1.95),Buckle(3,Sign*1.95),1.25,1.2,Brass);
            Mesh.Bar(Buckle(2.6*Sign,-2),Buckle(2.6*Sign,2),1.25,1.3,Brass);
        }
        Mesh.Bar(Buckle(-2.6,0),Buckle(1,0),.9,.85,Brass);
        Mesh.Bar(Point({3,Side*4,9.95}),Point({.8,-Side*3.6,12.85}),1.3,1.1,Chalk);
    }
}

void PitAndRamp(FMesh& Mesh, FRandomStream& Random, const TArray<FVector>& Opening, double RampFootY, double Depth)
{
    const FVector Down(0,0,-Depth);
    const FVector A = Opening[0]+Down, B = Opening[1]+Down;
    const FVector C(B.X,RampFootY,-Depth), D(A.X,RampFootY,-Depth);
    const auto Quad = [&](FVector P, FVector Q, FVector R, FVector S, FVector Normal, FLinearColor Tint)
    {
        Mesh.Triangle(P,Q,R,Normal,Tint);
        Mesh.Triangle(P,R,S,Normal,Tint);
    };
    // Share exact boundary edges. In particular the ramp terminates on the floor plane at one line only.
    Quad(A,B,C,D,FVector::UpVector,Shade(Stone,.68f));
    Quad(D,C,Opening[2],Opening[3],FVector::UpVector,Stone);
    Quad(A,B,Opening[1],Opening[0],FVector::RightVector,Shade(Stone,.81f));
    for (int32 Side=0; Side<2; ++Side)
    {
        const FVector Back = Opening[Side], Top = Opening[3-Side];
        const FVector Foot = Side==0 ? D : C;
        const FVector Inward(Side==0 ? 1. : -1.,0,0);
        const FVector Shoulder(Foot.X,Foot.Y,0);
        Quad(Back,Shoulder,Foot,Back+Down,Inward,Shade(Stone,.55f));
        Mesh.Triangle(Shoulder,Top,Foot,Inward,Shade(Stone,.55f));

        // Individual dressed stones sit below the paving, with real mortar gaps on both ends.
        const int32 Rows = FMath::Max(1,FMath::RoundToInt32((Top.Y-Back.Y)/70.));
        const double Pitch = (Top.Y-Back.Y)/Rows;
        for (int32 Row=0; Row<Rows; ++Row)
        {
            const double FarY = Back.Y+(Row+1)*Pitch;
            const double Space = Depth*FMath::Min(1.,(Top.Y-FarY)/(Top.Y-RampFootY));
            if (Space<16) { break; }
            Mesh.Box(Back+Inward*1.6+FVector(0,Pitch*(Row+.5),-8),
                {4.,Pitch-1.,12},Shade(Stone,Random.FRandRange(.85f,1.15f)),Random.FRandRange(.7f,1.6f));
        }
        for (int32 I=0; I<24; ++I)
        {
            const double Size = Random.FRandRange(4,17);
            const double Y = FMath::Lerp(Back.Y+12,RampFootY-15,double(Random.FRand()));
            Mesh.Box(FVector(Back.X,Y,-Depth)+Inward*Random.FRandRange(8,21),
                {Size,Size*.86,Size},Shade(Stone,Random.FRandRange(.52f,1.f)),1.2,
                {Random.FRandRange(0,35),Random.FRandRange(0,90),13});
        }
    }
}

void FloorPanel(FMesh& Mesh, double X0, double Y0, double X1, double Y1)
{
    const FVector A(X0,Y0,0), B(X1,Y0,0), C(X1,Y1,0), D(X0,Y1,0);
    Mesh.Triangle(A,B,C,FVector::UpVector,FLinearColor::White);
    Mesh.Triangle(A,C,D,FVector::UpVector,FLinearColor::White);
}

struct FRevealSpan
{
    int32 First;
    FVector A, B;
    double Begin, Duration;
};

void Fracture(FMesh& Mesh, FRandomStream& Random, const TArray<FVector>& Opening, int32 Sector,
    TArray<FRevealSpan>& Spans)
{
    const int32 Edge = Sector/2;
    const FVector A0 = Opening[Edge], A1 = Opening[(Edge+1)%Opening.Num()];
    const FVector Middle = (A0+A1)*.5;
    const FVector End = Sector%2==0 ? A0 : A1;
    const FVector Inward = FVector::CrossProduct(FVector::UpVector,A1-A0).GetSafeNormal();
    const int32 Steps = FMath::Clamp(FMath::RoundToInt32((End-Middle).Size()/22.),3,36);
    FVector Last = Middle;
    for (int32 I=1; I<=Steps; ++I)
    {
        const FVector Next = FMath::Lerp(Middle,End,double(I)/Steps) +
            Inward*(I==Steps ? 0. : Random.FRandRange(-3,7));
        const FVector Lift(0,0,.62+Sector*.003);
        const auto Ribbon = [&](double Inset, double Width, double Height, FLinearColor Color)
        {
            const FVector Offset = Lift+Inward*Inset+FVector(0,0,Height);
            const FVector A = Last+Offset, B = Next+Offset;
            const FVector Half = Inward*(Width*.5);
            Spans.Add(FRevealSpan{Mesh.Positions.Num(),A,B,(I-1.)/Steps,1./Steps});
            Mesh.Triangle(A-Half,A+Half,B+Half,FVector::UpVector,Color);
            Mesh.Triangle(A-Half,B+Half,B-Half,FVector::UpVector,Color);
        };
        Ribbon(0,13,0,Ink);
        Ribbon(6,3.8,.38,Amber);
        if (I%3==1 && I<Steps)
        {
            const FVector Tip = Next + Inward*Random.FRandRange(11,24) + (Next-Last)*.8;
            const FVector BranchLift = Lift+FVector(0,0,.62);
            Spans.Add(FRevealSpan{Mesh.Positions.Num(),Next+BranchLift,Tip+BranchLift,double(I)/Steps,1./Steps});
            Stroke(Mesh,Next+BranchLift,Tip+BranchLift,4.2,Ink);
        }
        Last = Next;
    }
}

// UV0 stores the authored XY in cm. Spare channels preserve each vertex's anchored
// start, time interval and height for an absolute reveal, including checkpoint seeks.
void StoreRevealSpans(UProceduralMeshComponent& Part, const TArray<FRevealSpan>& Spans)
{
    auto& Vertices = Part.GetProcMeshSection(0)->ProcVertexBuffer;
    for (const FRevealSpan& Span : Spans)
    {
        const FVector Travel = Span.B-Span.A;
        for (int32 J=0; J<6; ++J)
        {
            auto& Vertex = Vertices[Span.First+J];
            const bool bTip = ((Vertex.Position-Span.A)|Travel)>Travel.SizeSquared()*.5;
            Vertex.UV1 = FVector2D(bTip ? Vertex.Position-Travel : Vertex.Position);
            Vertex.UV2 = {Span.Begin,Span.Duration};
            Vertex.UV3 = {Vertex.Position.Z,0};
        }
    }
}

void RevealSplit(UProceduralMeshComponent& Part, double Phase)
{
    Part.SetVisibility(Phase>0);
    if (Phase<=0) { return; }
    const auto* Section = Part.GetProcMeshSection(0);
    if (!Section) { return; }
    const auto& Vertices = Section->ProcVertexBuffer;
    TArray<FVector> Positions;
    Positions.Reserve(Vertices.Num());
    for (const auto& Vertex : Vertices)
    {
        const double T = FMath::Clamp((Phase-Vertex.UV2.X)/Vertex.UV2.Y,0.,1.);
        const FVector2D XY = FMath::Lerp(Vertex.UV1,Vertex.UV0,FMath::Max(.001,T));
        Positions.Emplace(XY,T>0 ? Vertex.UV3.X : -7.);
    }
    Part.UpdateMeshSection(0,Positions,{},{},{},{});
}
}

UGirlSaviorFloorVisuals::UGirlSaviorFloorVisuals()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UGirlSaviorFloorVisuals::Build(FVector2D FloorSizeCm, int32 Seed, bool bTrial, FVector2D RoomCenterLocalCm,
    const FGirlSaviorFloorGeometry& Geometry)
{
    using namespace GirlSavior::FloorArt;
    if (!Parts.IsEmpty()) { return; }
    const TArray<FVector> Opening = Geometry.OpeningContour();
    LowerBoot = FVector(Geometry.PlateHalfLength*.28,Geometry.PlateHalfWidth*.2875,-Geometry.Depth);
    ContactBounds = Geometry.OpeningBounds().ExpandBy(-22.);
    RoomFinish = LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/MI_AbyssFloor.MI_AbyssFloor"));
    FRandomStream Random(Seed);
    FMesh Mesh;
    const auto Publish = [&]()
    {
        auto* Part = NewObject<UProceduralMeshComponent>(GetOwner(), NAME_None, RF_Transient);
        Part->SetupAttachment(GetOwner()->GetRootComponent());
        Configure(*Part);
        Part->SetCastShadow(false);
        if (Parts.Num()==Stonework)
        {
            for (FLinearColor& Color : Mesh.Colors) { Color.A = .24f; }
        }
        const bool bPaving = Parts.Num()==Room || Parts.Num()==Slab;
        auto* Finish = bPaving ? RoomFinish.Get() : FloorFinish();
        const bool bInstalled = InstallSection(*Part,Mesh,Finish,bPaving ? 0.f : float(static_cast<uint32>(Seed)%65521u))
            && Part->GetMaterial(0)==Finish;
        ensureAlways(bInstalled);
        Part->RegisterComponent();
        Parts.Add(Part);
        Mesh = FMesh();
    };
    const FVector2D Min = RoomCenterLocalCm-FloorSizeCm*.5;
    const FVector2D Max = RoomCenterLocalCm+FloorSizeCm*.5;
    const double X[] = {Min.X,Opening[0].X,Opening[1].X,Max.X};
    const double Y[] = {Min.Y,Opening[0].Y,Opening[2].Y,Max.Y};
    for (int32 Row=0; Row<3; ++Row)
    {
        for (int32 Column=0; Column<3; ++Column)
        {
            if (Row!=1 || Column!=1) { FloorPanel(Mesh,X[Column],Y[Row],X[Column+1],Y[Row+1]); }
        }
    }
    Publish();
    for (int32 I=1; I+1<Opening.Num(); ++I)
    {
        Mesh.Triangle(Opening[0],Opening[I],Opening[I+1],FVector::UpVector,FLinearColor::White);
    }
    // M_AbyssFloor uses ObjectPositionWS. Unindexed corners keep both bounds centred on the room.
    for (const FVector2D Corner : {Min,Max})
    {
        Mesh.Positions.Emplace(Corner,0.);
        Mesh.Normals.Add(FVector::UpVector);
        Mesh.UVs.Add(Corner);
        Mesh.Colors.Add(FLinearColor::White);
    }
    Publish();
    PitAndRamp(Mesh,Random,Opening,Geometry.RampFootY,Geometry.Depth);
    Publish();
    BootShape(Mesh,{-Geometry.PlateHalfLength*.125,-Geometry.PlateHalfWidth*.075,0},25);
    Publish();
    BootShape(Mesh,FVector::ZeroVector,198);
    Publish();
    for (int32 I=0; I<34; ++I)
    {
        const double Radius = Random.FRandRange(1.2,4.6);
        Mesh.Box({Random.FRandRange(-83,83),Random.FRandRange(-65,67),Random.FRandRange(0,12)},
            {Radius*1.6,Radius,Radius},Shade(Chalk,Random.FRandRange(.56,1.05)),.4,
            {Random.FRandRange(0,50),Random.FRandRange(0,90),19});
    }
    Publish();
    for (int32 I=0; I<5; ++I)
    {
        const FVector Arm = FRotator(0,I*72.,0).RotateVector({20,0,0});
        const FVector Bend = Arm*.5+FVector(-Arm.Y,Arm.X,0)*.21;
        Stroke(Mesh,{0,0,.4},Bend+FVector(0,0,.4),4,Ink);
        Stroke(Mesh,Bend+FVector(0,0,.43),Arm+FVector(0,0,.43),3,Ink);
    }
    Publish();
    for (int32 I=0; I<Opening.Num()*2; ++I)
    {
        TArray<FRevealSpan> Spans;
        Fracture(Mesh,Random,Opening,I,Spans);
        Publish();
        if (Parts.Last()->GetProcMeshSection(0)) { StoreRevealSpans(*Parts.Last(),Spans); }
    }
    Restore(0,false,false);
}

void UGirlSaviorFloorVisuals::BindRoomFloor(const UStaticMeshComponent& Source)
{
    using namespace GirlSavior::FloorArt;
    auto* Finish = Cast<UMaterialInstanceConstant>(Source.GetMaterial(0));
    if (!ensure(Finish && Parts.IsValidIndex(Slab))) { return; }
    RoomFinish = Finish;
    const auto& Data = Source.GetCustomPrimitiveData().Data;
    for (int32 Index : {Room,Slab})
    {
        Parts[Index]->SetMaterial(0,Finish);
        for (int32 Channel=0; Channel<Data.Num(); ++Channel)
        {
            Parts[Index]->SetCustomPrimitiveDataFloat(Channel,Data[Channel]);
        }
    }
}

void UGirlSaviorFloorVisuals::Restore(float WarningProgress, bool bCollapsed, bool bComplete)
{
    using namespace GirlSavior::FloorArt;
    if (Parts.IsEmpty()) { return; }
    for (int32 Index=0; Index<Parts.Num(); ++Index)
    {
        auto* Finish = Index==Room || Index==Slab ? RoomFinish.Get() : FloorFinish();
        if (Parts[Index]->GetMaterial(0)!=Finish) { Parts[Index]->SetMaterial(0,Finish); }
    }
    DropAge = BootAge = -1;
    SetComponentTickEnabled(false);
    Parts[Stonework]->SetVisibility(bCollapsed);
    Parts[Slab]->SetVisibility(!bCollapsed);
    Parts[Slab]->SetRelativeLocation({0,0,bCollapsed ? LowerBoot.Z : 0.});
    Parts[UpperBoot]->SetRelativeLocation(Parts[Slab]->GetRelativeLocation());
    Parts[Boot]->SetRelativeLocationAndRotation(LowerBoot,FRotator::ZeroRotator);
    Parts[Boot]->SetVisibility(bCollapsed);
    Parts[Dust]->SetVisibility(false);
    Parts[Contact]->SetVisibility(false);
    SetWarningProgress(bCollapsed ? 0 : WarningProgress);
}

void UGirlSaviorFloorVisuals::BeginWarning(FVector LocalFeet)
{
    using namespace GirlSavior::FloorArt;
    Parts[Contact]->SetRelativeLocation({FMath::Clamp(LocalFeet.X,ContactBounds.Min.X,ContactBounds.Max.X),
        FMath::Clamp(LocalFeet.Y,ContactBounds.Min.Y,ContactBounds.Max.Y),0});
    Parts[Contact]->SetVisibility(true);
    SetWarningProgress(UE_SMALL_NUMBER);
}

void UGirlSaviorFloorVisuals::SetWarningProgress(float Progress)
{
    using namespace GirlSavior::FloorArt;
    for (int32 I=0; FirstSplit+I<Parts.Num(); ++I)
    {
        const double Start = (I/2)%2==0 ? -.10 : .12;
        const double T = Progress>0 ? FMath::SmoothStep(Start,.98,double(Progress)) : 0.;
        RevealSplit(*Parts[FirstSplit+I],T);
    }
}

void UGirlSaviorFloorVisuals::Collapse()
{
    using namespace GirlSavior::FloorArt;
    Parts[Contact]->SetVisibility(false);
    SetWarningProgress(0);
    Parts[Stonework]->SetVisibility(true);
    DropAge = 0;
    SetComponentTickEnabled(true);
}

void UGirlSaviorFloorVisuals::BounceBoot()
{
    BootAge = 0;
    SetComponentTickEnabled(true);
}

void UGirlSaviorFloorVisuals::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    using namespace GirlSavior::FloorArt;
    Super::TickComponent(DeltaTime,TickType,TickFunction);
    if (DropAge>=0)
    {
        DropAge += DeltaTime;
        const double Fall = FMath::Min(1.,double(DropAge)/ImpactSeconds);
        const FVector Drop(0,0,LowerBoot.Z*Fall*Fall);
        Parts[Slab]->SetRelativeLocation(Drop);
        Parts[UpperBoot]->SetRelativeLocation(Drop);
        // Retire the cover before it could pass through the chest already standing in the pit.
        Parts[Slab]->SetVisibility(Fall<1 && Drop.Z>LowerBoot.Z+62.);
        Parts[Boot]->SetVisibility(Fall>=1);
        const double Puff = FMath::Clamp((DropAge-ImpactSeconds)/.38,0.,1.);
        Parts[Dust]->SetVisibility(Fall>=1 && Puff<1);
        Parts[Dust]->SetRelativeLocation({0,0,LowerBoot.Z+2.+19.*FMath::Sin(Puff*UE_DOUBLE_PI)-16.*Puff});
        Parts[Dust]->SetRelativeScale3D({.72+.35*Puff,.72+.35*Puff,1.-.85*Puff});
        if (Puff>=1) { DropAge=-1; }
    }
    if (BootAge>=0)
    {
        BootAge += DeltaTime;
        const double T = FMath::Min(1.,BootAge/.36);
        const double Lift = 4.*T*(1.-T);
        Parts[Boot]->SetRelativeLocationAndRotation(LowerBoot+FVector(0,0,22*Lift),FRotator(24*Lift,0,-14*Lift));
        if (T>=1) { BootAge=-1; }
    }
    SetComponentTickEnabled(DropAge>=0 || BootAge>=0);
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorFloorVisualTest, "GirlSavior.Expeditions.Traps.BetrayingFloorVisuals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorFloorVisualTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::FloorArt;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Floor visual test world"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    // A translated five-sided boundary catches assumptions about centred rectangles and fixed sector counts.
    const TArray<FVector> Shifted = {{510,400,0},{870,400,0},{870,910,0},{720,1000,0},{510,910,0}};
    FRandomStream Random(17);
    for (int32 Sector=0; Sector<Shifted.Num()*2; ++Sector)
    {
        FMesh Mesh;
        TArray<FRevealSpan> Spans;
        Fracture(Mesh,Random,Shifted,Sector,Spans);
        const FVector A = Shifted[Sector/2], B = Shifted[(Sector/2+1)%Shifted.Num()];
        const FVector Inward = FVector::CrossProduct(FVector::UpVector,B-A).GetSafeNormal();
        if (!TestTrue(TEXT("Valid shifted edge"),Mesh.IsValid() && Spans.Num()>2)) { return false; }
        TestTrue(TEXT("Local inward accent follows edge direction"),
            FVector::DotProduct(Spans[1].A-Spans[0].A,Inward)>5.9);
        TestTrue(TEXT("Each crack joins its actual corner"),
            FVector::Dist2D(Spans[Spans.Num()-2].B,Sector%2==0 ? A : B)<.01);
    }
    TArray<FVector> Reference;
    for (int32 Case=0; Case<4; ++Case)
    {
        auto* Owner = World->SpawnActor<AGirlSaviorBetrayingFloor>(FVector(400,200,0), FRotator(0,90,0));
        auto* Art = Owner ? Owner->FindComponentByClass<UGirlSaviorFloorVisuals>() : nullptr;
        if (!TestNotNull(TEXT("Native presentation component"), Art)) { return false; }
        const bool bTurn = Case==3;
        const FVector2D Offset = bTurn ? FVector2D(600,-600) : FVector2D::ZeroVector;
        const FVector2D Size = bTurn ? FVector2D(2400,2400) : FVector2D(1800,1800);
        FGirlSaviorFloorGeometry Geometry;
        if (bTurn)
        {
            Geometry.PlateHalfLength = 226;
            Geometry.PlateHalfWidth = 183;
            Geometry.RampFootY = 280;
            Geometry.RampTopY = 537;
            Geometry.Depth = 108;
        }
        const TArray<FVector> Opening = Geometry.OpeningContour();
        Art->Build(Size,Case<2 ? 17 : 42,!bTurn,Offset,Geometry);
        const auto& Parts = Art->Parts;
        auto* Source = NewObject<UStaticMeshComponent>(Owner);
        Source->SetMaterial(0,Art->RoomFinish);
        Source->SetCustomPrimitiveDataVector3(0,FVector(Size.X*.5,Size.Y*.5,110));
        Source->SetCustomPrimitiveDataVector3(4,FVector(5,77,65535));
        Art->BindRoomFloor(*Source);
        TestEqual(TEXT("No trial markers"),Parts.Num(),int32(FirstSplit)+2*Opening.Num());
        for (int32 Index : {Room,Slab})
        {
            TestTrue(TEXT("Identical room shader inputs"),Parts[Index]->GetCustomPrimitiveData().Data
                ==Source->GetCustomPrimitiveData().Data && Parts[Index]->Bounds.Origin.Equals(
                    Owner->GetActorTransform().TransformPosition(FVector(Offset,0)),.01));
        }
        TestTrue(TEXT("Ramp and pit completely hidden"),!Parts[Stonework]->IsVisible()
            && !Parts[Boot]->IsVisible() && Parts[Slab]->IsVisible() && Parts[UpperBoot]->IsVisible());
        TArray<FVector> Positions;
        int32 Triangles = 0;
        for (auto& Part : Parts)
        {
            auto* Section = Part->GetProcMeshSection(0);
            if (!TestNotNull(TEXT("Section created"), Section)) { return false; }
            TestTrue(TEXT("Shared instance and no physical support"), Part->GetMaterial(0)==
                ((Part==Parts[Room] || Part==Parts[Slab]) ? Art->RoomFinish.Get() : FloorFinish())
                && Cast<UMaterialInstanceConstant>(Part->GetMaterial(0)) && !Section->bEnableCollision
                && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
            Triangles += Section->ProcIndexBuffer.Num()/3;
            for (const auto& Vertex : Section->ProcVertexBuffer)
            {
                if (Vertex.Position.ContainsNaN() || !Vertex.Normal.IsNormalized() || Vertex.UV0.ContainsNaN())
                {
                    AddError(TEXT("Invalid submitted floor attributes"));
                    return false;
                }
                Positions.Add(Vertex.Position);
            }
        }
        AddInfo(FString::Printf(TEXT("Case %d: %d procedural sections, %d triangles"),Case,Parts.Num(),Triangles));
        if (Case==0) { Reference=Positions; }
        if (Case==1) { TestTrue(TEXT("Seed replay"),Reference==Positions); }
        if (Case==2) { TestTrue(TEXT("Cosmetic wear varies"),Reference!=Positions); }
        const int32 Count = Parts.Num();
        const auto& StoneSection = *Parts[Stonework]->GetProcMeshSection(0);
        const auto& Vertices = StoneSection.ProcVertexBuffer;
        for (int32 I=0; I<StoneSection.ProcIndexBuffer.Num(); I+=3)
        {
            if (Vertices[StoneSection.ProcIndexBuffer[I]].Position.Z>=0 &&
                Vertices[StoneSection.ProcIndexBuffer[I+1]].Position.Z>=0 &&
                Vertices[StoneSection.ProcIndexBuffer[I+2]].Position.Z>=0)
            {
                AddError(TEXT("Exposed masonry coplanar with paving"));
                return false;
            }
        }
        for (int32 I=0; I<Opening.Num(); ++I)
        {
            const auto IsCorner = [&](const FProcMeshVertex& V) { return V.Position.Equals(Opening[I]); };
            TestTrue(TEXT("Paving and cover share exact corners"),
                Parts[Room]->GetProcMeshSection(0)->ProcVertexBuffer.ContainsByPredicate(IsCorner)
                && Parts[Slab]->GetProcMeshSection(0)->ProcVertexBuffer.ContainsByPredicate(IsCorner));
            const auto& Crack = Parts[FirstSplit+I*2]->GetProcMeshSection(0)->ProcVertexBuffer;
            TestTrue(TEXT("Split extends to actual opening corner"),
                Crack.ContainsByPredicate([&](const FProcMeshVertex& V)
                {
                    return FVector::Dist2D(V.Position,Opening[I])<7;
                }));
        }
        Art->Build(Size,12,false,Offset,Geometry);
        TestEqual(TEXT("Repeated setup leaves parts intact"),Parts.Num(),Count);
        const FVector RampContact(0,FMath::Lerp(Geometry.RampFootY,Geometry.RampTopY,.75),0);
        Art->BeginWarning(RampContact);
        TestTrue(TEXT("Contact stays underfoot on the upper ramp cover"),
            Parts[Contact]->GetRelativeLocation().Equals(RampContact));
        Art->BeginWarning(FVector(Geometry.OpeningBounds().Max,0));
        TestTrue(TEXT("Contact remains inside the far corner"),
            Parts[Contact]->GetRelativeLocation().Equals(FVector(Geometry.OpeningBounds().ExpandBy(-22.).Max,0)));
        TestTrue(TEXT("First contact"),Parts[Contact]->IsVisible() && Parts[FirstSplit]->IsVisible()
            && !Parts[FirstSplit+2]->IsVisible());
        const auto SplitPositions = [&]()
        {
            TArray<FVector> Result;
            for (const auto& Vertex : Parts[FirstSplit]->GetProcMeshSection(0)->ProcVertexBuffer)
            {
                Result.Add(Vertex.Position);
            }
            return Result;
        };
        Art->SetWarningProgress(.4f);
        const auto Before = SplitPositions();
        Art->SetWarningProgress(.41f);
        const auto After = SplitPositions();
        TestTrue(TEXT("Anchored split grows within a sector"), Before!=After && Before[0]==After[0] && Before[1]==After[1]);
        Art->Restore(.4f,false,false);
        TestTrue(TEXT("Exact partial split on restore"),SplitPositions()==Before);
        Parts[Boot]->SetMaterial(0,nullptr);
        Art->Restore(.85f,false,false);
        TestTrue(TEXT("Restore repairs secondary finish"),Parts[Boot]->GetMaterial(0)==FloorFinish());
        TestTrue(TEXT("Late warning without impact replay"),!Parts[Contact]->IsVisible() && Parts[FirstSplit+5]->IsVisible());
        Art->Collapse();
        const auto Advance = [Art](float Seconds)
        {
            Art->TickComponent(Seconds,LEVELTICK_All,&Art->PrimaryComponentTick);
        };
        Advance(.15f);
        TestTrue(TEXT("Slab falls in its own frame"),FMath::IsNearlyEqual(Parts[Slab]->GetRelativeLocation().Z,-Geometry.Depth*.25,.01));
        Advance(.07f);
        TestFalse(TEXT("Cover clears chest before impact"),Parts[Slab]->IsVisible());
        Advance(.09f);
        TestTrue(TEXT("Dust and second boot after impact"),Parts[Dust]->IsVisible() && Parts[Boot]->IsVisible());
        Art->BounceBoot();
        Advance(.18f);
        TestTrue(TEXT("Boot rises"),Parts[Boot]->GetRelativeLocation().Z>Art->LowerBoot.Z+20);
        Art->Restore(0,true,true);
        TestTrue(TEXT("Silent interruption"),!Parts[Dust]->IsVisible() && !Art->IsComponentTickEnabled()
            && Parts[Boot]->GetRelativeLocation().Equals(Art->LowerBoot)
            && !Parts[Slab]->IsVisible() && Parts[Stonework]->IsVisible());
        Parts[Slab]->SetMaterial(0,nullptr);
        Art->Restore(0,false,false);
        TestTrue(TEXT("Rearm concealed and match room"),Parts[Slab]->IsVisible() && !Parts[Stonework]->IsVisible()
            && Parts[Slab]->GetMaterial(0)==Source->GetMaterial(0)
            && Parts[Slab]->GetCustomPrimitiveData().Data==Source->GetCustomPrimitiveData().Data
            && Parts[UpperBoot]->GetRelativeLocation().IsNearlyZero());
        Owner->Destroy();
    }
    return true;
}
#endif
