#include "Expeditions/Traps/GirlSaviorSlimeVisuals.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Traps/GirlSaviorSlimeGeometry.h"
#include "Algo/MaxElement.h"
#include "GameFramework/Character.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::SlimeArt
{
using namespace PuzzleArt;

enum EPart : int32 { Spill, Bubbles, Trail, Props, Tools, Plinth, UpperColumn, FirstSign, NextSign = FirstSign+3, Correction, FirstFoot };
constexpr int32 MaxContacts = 5;
constexpr float PeelDuration = .19f;
constexpr float FillDuration = .28f;
constexpr float CorrectionDuration = .68f;

const FLinearColor Honey(.53f,.36f,.076f,.8f);
const FLinearColor Olive(.17f,.155f,.039f,.8f);
const FLinearColor Shine(.76f,.58f,.185f,.8f);
const FLinearColor Light(.61f,.36f,.115f,1);
const FLinearColor Soot(.045f,.03f,.021f,.16f);

FLinearColor Shade(FLinearColor Color, float Factor)
{
    return {Color.R*Factor,Color.G*Factor,Color.B*Factor,Color.A};
}

FVector Radial(double Angle)
{
    return {FMath::Cos(Angle),FMath::Sin(Angle),0};
}

void Arc(FMesh& Mesh, FVector Center, double Radius, double Width, FLinearColor Tint,
    double Begin = 0, double End = UE_TWO_PI, int32 Steps = 24)
{
    for (int32 I=0; I<Steps; ++I)
    {
        const FVector A = Radial(FMath::Lerp(Begin,End,double(I)/Steps));
        const FVector B = Radial(FMath::Lerp(Begin,End,double(I+1)/Steps));
        const FVector OuterA = Center+A*Radius, OuterB = Center+B*Radius;
        const FVector InnerA = OuterA-A*Width, InnerB = OuterB-B*Width;
        Mesh.Triangle(OuterA,OuterB,InnerB,FVector::UpVector,Tint);
        Mesh.Triangle(OuterA,InnerB,InnerA,FVector::UpVector,Tint);
    }
}

void Bubble(FMesh& Mesh, FVector Center, double Radius)
{
    constexpr int32 Sides = 10;
    const auto Point = [&](int32 I, int32 Level)
    {
        const double Angle = Level*UE_DOUBLE_PI/6;
        return Center + Radius*(Radial(I*UE_TWO_PI/Sides)*FMath::Cos(Angle)
            + FVector::UpVector*(.72*FMath::Sin(Angle)));
    };
    const int32 First = Mesh.Positions.Num();
    for (int32 I=0; I<Sides; ++I)
    {
        for (int32 Level=0; Level<3; ++Level)
        {
            const FVector A=Point(I,Level), B=Point(I+1,Level), C=Point(I+1,Level+1), D=Point(I,Level+1);
            Mesh.Triangle(A,B,C,A+B+C-3*Center,Level==0 ? Honey : Olive);
            if (Level<2) { Mesh.Triangle(A,C,D,A+C+D-3*Center,Level==0 ? Honey : Olive); }
        }
    }
    for (int32 I=First; I<Mesh.Positions.Num(); ++I)
    {
        Mesh.Normals[I]=((Mesh.Positions[I]-Center)*FVector(1,1,1.93)).GetSafeNormal();
    }
    Arc(Mesh,Center,Radius*1.35,Radius*.17,Shine,.45,4.2,12);
}

void Tracks(FMesh& Mesh, const FGirlSaviorSlimeGeometry& G, bool bTrial)
{
    // Offset supporting lines of the wet contour give a continuous convex dry path.
    TArray<FVector> Path;
    for (int32 I=0; I<=36; ++I)
    {
        const FVector N=Radial(UE_DOUBLE_PI+UE_DOUBLE_PI*I/36.);
        double Support=0;
        for (const FVector2D& P : G.Boundary) { Support=FMath::Max(Support,FVector(P,0)|N); }
        const FVector Previous=I ? Radial(UE_DOUBLE_PI+UE_DOUBLE_PI*(I-1)/36.) : -FVector::ForwardVector;
        if (I)
        {
            const FVector Along(-Previous.Y,Previous.X,0);
            Path.Add(Path.Last()+Along*((Support+62.-(Path.Last()|N))/(Along|N)));
        }
        else { Path.Add(FVector(-Support-62,0,1.3)); }
    }
    // A tilted spill can have its far support behind the column. Stop the trail at the exit lane.
    Path.Add(FVector(Path.Last().X,0,1.3));
    // Blend into two approach arcs, staying clear of the trial sockets and chest.
    TArray<FVector> TrailPoints;
    const double CutY=bTrial ? -112. : -75.;
    for (int32 I=1; I<Path.Num(); ++I)
    {
        FVector A=Path[I-1], B=Path[I];
        if (A.Y>CutY && B.Y>CutY) { continue; }
        if (A.Y>CutY) { A=FMath::Lerp(A,B,(A.Y-CutY)/(A.Y-B.Y)); }
        if (B.Y>CutY) { B=FMath::Lerp(B,A,(B.Y-CutY)/(B.Y-A.Y)); }
        if (TrailPoints.IsEmpty()) { TrailPoints.Add(A); }
        TrailPoints.Add(B);
    }
    if (TrailPoints.IsEmpty()) { return; }
    const FVector Entry=TrailPoints[0], Exit=TrailPoints.Last();
    for (int32 I=1; I<=8; ++I)
    {
        const double T=I/8.;
        const FVector Offset(185*T*T,-CutY*(2*T-T*T),0);
        TrailPoints.Insert(Entry+FVector(-Offset.X,Offset.Y,0),0);
        TrailPoints.Add(Exit+Offset);
    }
    double Remaining=12;
    int32 Step=0;
    for (int32 I=1; I<TrailPoints.Num(); ++I)
    {
        const FVector Start=TrailPoints[I-1], End=TrailPoints[I];
        const FVector Delta=End-Start;
        const FVector Heading=Delta.GetSafeNormal();
        while (Remaining<Delta.Size())
        {
            const double Side=(Step++%2==0 ? 1. : -1.);
            const FVector Center=Start+Heading*Remaining+FVector(-Heading.Y,Heading.X,0)*Side*9;
            const FRotator Rotation=Heading.Rotation()+FRotator(0,Side*7,0);
            const float Fade=float(FMath::Min((Center-TrailPoints[0]).Size(),(Center-TrailPoints.Last()).Size()));
            const FLinearColor Ink=Shade(Soot,1.f+3.1f*(1.f-FMath::SmoothStep(0.f,140.f,Fade)));
            const auto Sole = [&](double X, double Y, double Length, double Width)
            {
                const FVector P=Center+Rotation.RotateVector({X,Y,0});
                for (int32 Segment=0; Segment<10; ++Segment)
                {
                    const auto Edge=[&](int32 Index)
                    {
                        const FVector R=Radial(Index*UE_TWO_PI/10.);
                        return P+Rotation.RotateVector({Length*.5*R.X,Width*.5*R.Y,0});
                    };
                    Mesh.Triangle(P,Edge(Segment),Edge(Segment+1),FVector::UpVector,Ink);
                }
            };
            if (!bTrial || (FVector2D::Distance(FVector2D(Center),G.Start)>57 &&
                FVector2D::Distance(FVector2D(Center),G.Start-FVector2D(0,47))>49 &&
                FVector2D::Distance(FVector2D(Center),G.Finish)>57))
            {
                Sole(-10,0,10,13);
                Sole(6,Side,18,15);
            }
            Remaining+=48;
        }
        Remaining-=Delta.Size();
    }
}

void Column(FMesh& Base, FMesh& Mesh, const FGirlSaviorSlimeGeometry& G, FRandomStream Stream)
{
    const double Half=G.ColumnHalfWidth;
    const FVector Origin(G.ColumnCenter,0);
    const auto Course = [&](double Bottom, double Top, double Inset, FLinearColor Color)
    {
        const double Width=(Half-Inset)*2;
        FMesh& CourseMesh=Top<=42 ? Base : Mesh;
        CourseMesh.Box(Origin+FVector(0,0,(Bottom+Top)*.5),{Width,Width,Top-Bottom},Color,2.4);
    };
    Course(0,35,0,DarkStone);
    Course(35,42,1,Stone);
    Course(42,294,10,DarkStone);
    Course(121,160,6,DarkStone);
    Course(117,125,2,Stone);
    Course(157,165,2,Stone);
    Course(293,310,0,Stone);
    for (int32 Side=0; Side<4; ++Side)
    {
        const FRotator Rotation(0,90*Side,0);
        const auto Point=[&](double X, double Y, double Z) { return Origin+Rotation.RotateVector({X,Y,Z}); };
        const double Breadth=2*(Half-8);
        for (int32 Row=0; Row<5; ++Row)
        {
            const double Height=Row<2 ? 37.5 : 42.6;
            const double Z=(Row<2 ? 42.+Row*Height : 165.+(Row-2)*Height)+Height*.5;
            const double Split=Stream.FRandRange(-31,31);
            for (double Sign : {-1.,1.})
            {
                const double Width=Breadth*.5-Sign*Split;
                const double Mid=Split+Sign*Width*.5;
                const double W=Width*.5-.3, H=Height*.5-.3;
                const double Bevel=Stream.FRandRange(1.1f,2.4f);
                const double Chip=Stream.FRandRange(2.f,9.f);
                const FLinearColor Color=Shade(Stone,Stream.FRandRange(.59f,.93f));
                const FVector Normal=Rotation.RotateVector(FVector::RightVector);
                const FVector Center=Point(Mid,Half-8,Z);
                // Split a corner off the facing stone. A recessed bed remains visible in each joint.
                const FVector2D Outline[]={{-W,-H},{W-Chip,-H},{W,-H+Chip*.75},{W,H},{-W,H}};
                const auto Front=[&](FVector2D P)
                {
                    return Point(Mid+Sign*P.X*(W-Bevel)/W,Half-8,Z+P.Y*(H-Bevel)/H);
                };
                const auto Back=[&](FVector2D P) { return Point(Mid+Sign*P.X,Half-10.4,Z+P.Y); };
                for (int32 J=0; J<5; ++J)
                {
                    const FVector2D A=Outline[J], B=Outline[(J+1)%5];
                    const FLinearColor Wear=Shade(Color,J==1 ? .57f : J==3 ? 1.17f : .89f);
                    Mesh.Triangle(Center,Front(A),Front(B),Normal,Color);
                    Mesh.Triangle(Front(A),Back(A),Back(B),Normal,Wear);
                    Mesh.Triangle(Front(A),Back(B),Front(B),Normal,Wear);
                }
            }
        }
        const int32 Count=Stream.RandRange(3,4);
        for (int32 I=0; I<Count; ++I)
        {
            const double X=Breadth*((I+.5)/Count-.5);
            const double Offset=Breadth/Count*.48;
            Mesh.Bar(Point(X-Offset,Half-5,131),Point(X,Half-5,151),5,6,Stone);
            Mesh.Bar(Point(X,Half-5,151),Point(X+Offset,Half-5,131),5,6,Stone);
            Mesh.Box(Point(X,Half-5,134),{7,4,7},Brass,.7,FRotator(45,90*Side,0));
        }
    }
}

void Cleaner(FMesh& CartMesh, FMesh& Mesh, const FGirlSaviorSlimeGeometry& G, FRandomStream Stream)
{
    const FVector2D Edge=*Algo::MaxElementBy(G.Boundary,[](FVector2D P){ return P.Y; });
    const FVector Base(FMath::Min(Edge.X-24.,G.ColumnHalfWidth>0 ? G.ColumnCenter.X-G.ColumnHalfWidth-105. : 0.),
        Edge.Y+52,0);
    const FRotator Tilt(-16,Stream.FRandRange(-10,10),0);
    const auto Cart=[&](double X,double Y,double Z)
    {
        return Base+FVector(0,0,44)+Tilt.RotateVector({X,Y,Z});
    };
    for (int32 Board=-2; Board<=2; ++Board)
    {
        CartMesh.Box(Cart(0,Board*14.,0),{124,13.4,6},Shade(Wood,Stream.FRandRange(.72f,1.3f)),1,Tilt);
    }
    for (double Sign : {-1.,1.})
    {
        CartMesh.Bar(Cart(-101,Sign*32,7),Cart(62,Sign*32,7),6,7,Wood);
        CartMesh.Bar(Cart(-61,Sign*32,9),Cart(-61,Sign*32,45),6,6,Iron);
        CartMesh.Bar(Cart(60,Sign*32,9),Cart(60,Sign*32,45),6,6,Iron);
        CartMesh.Bar(Cart(-63,Sign*32,44),Cart(63,Sign*32,44),6,6,Wood);
        CartMesh.Bar(Cart(61,Sign*32,-1),Base+FVector(62,Sign*32,2),6,7,Iron);
        const FVector Hub=Base+FVector(-17,Sign*42,34);
        const auto Wheel=[&](int32 I, double R) { return Hub+FVector(R*FMath::Cos(I*UE_TWO_PI/16),0,R*FMath::Sin(I*UE_TWO_PI/16)); };
        for (int32 I=0; I<16; ++I)
        {
            CartMesh.Bar(Wheel(I,31),Wheel(I+1,31),7,6,Wood);
            CartMesh.Bar(Wheel(I,34),Wheel(I+1,34),8,1.8,Iron);
            if (!(I%2)) { CartMesh.Bar(Hub,Wheel(I,30),3,3,Wood); }
        }
        CartMesh.Bar(Hub-FVector(0,8,0),Hub+FVector(0,8,0),12,12,Brass);
    }
    CartMesh.Bar(Base+FVector(-17,-44,34),Base+FVector(-17,44,34),8,8,Iron);
    CartMesh.Bar(Cart(-45,-35,44),Cart(-45,-38,30),2,2,Wood);
    CartMesh.Box(Cart(-45,-39,23),{19,1,22},Ivory,.3,Tilt);
    for (int32 I=0; I<4; ++I)
    {
        CartMesh.Bar(Cart(-51,-40,29-I*4),Cart(-41+I%2*3,-40,29-I*4),.6,1,Wood);
    }
    // Hollow stave pail on its side, rolled hoops and dark interior.
    const FVector Mouth=Base+FVector(22,-92,25);
    const auto Stave=[&](int32 I,double Depth,double Radius)
    {
        const double Angle=I*UE_TWO_PI/18;
        return Mouth+FVector(Radius*FMath::Cos(Angle),Depth,Radius*FMath::Sin(Angle));
    };
    for (int32 I=0; I<18; ++I)
    {
        const FVector Start=Stave(I,0,23), End=Stave(I,46,19);
        Mesh.Box((Start+End)*.5,{(End-Start).Size(),8,3},Shade(Wood,Stream.FRandRange(.7f,1.1f)),.55,
            FRotationMatrix::MakeFromXZ(End-Start,Start-Mouth).Rotator());
        for (double Depth : {1.,38.})
        {
            const double Radius=25-Depth*.09;
            Mesh.Bar(Stave(I,Depth,Radius),Stave(I+1,Depth,Radius),3.7,3.8,Brass);
        }
        Mesh.Triangle(Mouth+FVector(0,44,0),Stave(I,44,20),Stave(I+1,44,20),-FVector::RightVector,DarkStone);
    }
    const FVector Brush(FVector2D(Edge*.56),2);
    const FVector Head=Brush+FVector(-6,0,26);
    Mesh.Box(Head,{53,15,12},Wood,2,FRotator(0,-12,0));
    for (int32 I=-7; I<=7; ++I)
    {
        Mesh.Bar(Brush+FVector(I*4.,-I*.75,0),Head+FVector(I*3.,-I*.62,0),3.8,10,
            Shade(Brass,Stream.FRandRange(.54f,.98f)));
    }
    Mesh.Bar(Head,Head+FVector(-39,9,119),6,6,Wood);
    Mesh.Bar(Head,Head+FVector(-5,1.2,15),9,9,Brass);
}

void Arrow(FMesh& Mesh, FVector Center, FLinearColor Color)
{
    Mesh.Bar(Center+FVector(-8,-11,0),Center+FVector(5,0,0),5,1.8,Color);
    Mesh.Bar(Center+FVector(-8,11,0),Center+FVector(5,0,0),5,1.8,Color);
}

void Trial(FMesh& Base, FMesh& Fill, FVector Position, int32 Mark)
{
    Base.Cylinder(Position-FVector(0,0,1.6),32,2.4,32,DarkStone);
    Arc(Base,Position,31,3,Brass,.54,UE_TWO_PI-.54);
    Arc(Base,Position,21,3,Stone);
    for (int32 I=0; I<=Mark; ++I)
    {
        Base.Box(Position+FVector(-25,(I-Mark*.5)*7,1),{5,4,2},Ivory,.6);
    }
    if (!Mark)
    {
        // A drop beside a clasped coffer advertises the optional wet crossing.
        const FVector Drop=Position-FVector(0,47,1);
        Base.Cylinder(Drop,9,1.4,12,Honey);
        Base.Triangle(Drop+FVector(-7,1,.8),Drop+FVector(7,1,.8),Drop+FVector(0,17,.8),FVector::UpVector,Honey);
        Base.Box(Drop+FVector(26,0,0),{23,17,2},Brass,.8);
        Base.Box(Drop+FVector(26,0,1.4),{23,3,.6},DarkStone,.1);
        Base.Box(Drop+FVector(26,0,2),{5,6,1},Ivory,.2);
    }
    Fill.Cylinder({0,0,.7},17,1,24,Light);
    Arc(Fill,{0,0,.5},31,3,Light,-.54,.54,8);
    Arrow(Fill,{1,0,2},DarkStone);
}

void Threads(FMesh& Mesh)
{
    for (int32 I=-2; I<=2; ++I)
    {
        const FVector Anchor(-56+FMath::Abs(I)*6,I*16.,0);
        const FVector Ankle(-21,I*10.,27+4.*(I%2));
        const FVector Neck=FMath::Lerp(Anchor,Ankle,.52)-FVector(0,0,4);
        Mesh.Bar(Anchor,Neck,3.8,3.3,Shine);
        Mesh.Bar(Neck,Ankle,2.4,2.5,Light);
        Bubble(Mesh,Anchor,3.8);
    }
}

void Retire(TArray<TObjectPtr<UProceduralMeshComponent>>& Parts)
{
    for (auto& Part : Parts)
    {
        if (IsValid(Part)) { Part->DestroyComponent(); }
    }
    Parts.Reset();
}
}

UGirlSaviorSlimeVisuals::UGirlSaviorSlimeVisuals()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    PrimaryComponentTick.bStartWithTickEnabled=false;
}

bool UGirlSaviorSlimeVisuals::Build(const FGirlSaviorSlimeGeometry& Geometry,int32 Seed,bool bTrial)
{
    using namespace GirlSavior::SlimeArt;
    if (!GetOwner() || !GetOwner()->GetRootComponent() || Geometry.Boundary.Num()!=96) { return false; }
    auto* Finish=LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_StickySlime.MI_StickySlime"));
    if (!Finish || !Finish->GetMaterial() || Finish->GetMaterial()->GetFName()!=FName(TEXT("M_StickySlime"))) { return false; }

    TArray<FMesh> Meshes;
    Meshes.SetNum(FirstFoot+2*MaxContacts);
    FLiquidSurface NewLiquid;
    NewLiquid.Build(Geometry,Seed);
    Tracks(Meshes[Trail],Geometry,bTrial);
    if (Geometry.ColumnHalfWidth>0) { Column(Meshes[Plinth],Meshes[UpperColumn],Geometry,FRandomStream(Seed^0x5ca7)); }
    Cleaner(Meshes[Props],Meshes[Tools],Geometry,FRandomStream(Seed^0x1682));
    const FVector Positions[]={FVector(Geometry.Start,2.8),FVector(Geometry.Middle,22.5),FVector(Geometry.Finish,2.8)};
    if (bTrial)
    {
        for (int32 I=0; I<3; ++I) { Trial(Meshes[Tools],Meshes[FirstSign+I],Positions[I],I); }
        Arrow(Meshes[NextSign],{0,0,1.2},Light);
        Arrow(Meshes[Correction],{0,0,0},Light);
        Arrow(Meshes[Correction],{-15,0,0},Light);
    }
    Arc(Meshes[FirstFoot],{0,0,0},51,10,Shade(Olive,.14f),.5,UE_TWO_PI-.5);
    Arc(Meshes[FirstFoot],{0,0,.4},48,4,Light,.53,UE_TWO_PI-.53);
    for (double Side : {-1.,1.})
    {
        Meshes[FirstFoot].Bar({-8,Side*38,1},{11,Side*54,1},6,4,Light);
    }
    Threads(Meshes[FirstFoot+1]);
    TArray<TObjectPtr<UProceduralMeshComponent>> Pending;
    Pending.SetNum(Meshes.Num());
    int32 Triangles=0, Sections=0;
    for (int32 I=0; I<Pending.Num(); ++I)
    {
        if ((I==Plinth || I==UpperColumn) && Geometry.ColumnHalfWidth<=0) { continue; }
        if (!bTrial && I>=FirstSign && I<FirstFoot) { continue; }
        const FMesh& Mesh=I==Spill ? NewLiquid.Body : I==Bubbles ? NewLiquid.Foam :
            Meshes[I<FirstFoot ? I : FirstFoot+(I-FirstFoot)%2];
        auto* Part=NewObject<UProceduralMeshComponent>(GetOwner(),NAME_None,RF_Transient);
        Pending[I]=Part;
        Part->SetupAttachment(GetOwner()->GetRootComponent());
        Configure(*Part);
        Part->SetCastShadow(false);
        Part->SetVisibility(I<FirstSign);
        if (!InstallSection(*Part,Mesh,Finish,float(uint32(Seed)%65521u)) || Part->GetMaterial(0)!=Finish)
        {
            UE_LOG(LogTemp,Error,TEXT("Slime visual section %d rejected (%d triangles)"),I,Mesh.Indices.Num()/3);
            Retire(Pending);
            return false;
        }
        Triangles+=Mesh.Indices.Num()/3;
        ++Sections;
    }
    Retire(Parts);
    Parts=MoveTemp(Pending);
    Liquid=MoveTemp(NewLiquid);
    Contacts.SetNum(MaxContacts);
    for (auto& Contact : Contacts) { Contact={}; }
    for (auto& Part : Parts) { if (Part) { Part->RegisterComponent(); } }
    for (int32 I=0; I<3; ++I) { Marks[I]=Positions[I]; }
    TrialStage=bTrial ? 0 : INDEX_NONE;
    FillSeconds=CorrectionSeconds=0;
    UpperBounds=FBox(ForceInit);
    ColumnRetraction=0.f;
    if (Parts[UpperColumn])
    {
        for (const FVector& P : Meshes[UpperColumn].Positions) { UpperBounds+=P; }
    }
    SetComponentTickEnabled(true);
    SetTrialStage(0,true);
    UE_LOG(LogTemp,Display,TEXT("Slime visuals tier=%d seed=%d sections=%d triangles=%d finish=%s"),
        Geometry.Tier,Seed,Sections,Triangles,*Finish->GetPathName());
    return true;
}

void UGirlSaviorSlimeVisuals::SetTrialStage(int32 Stage,bool bSilent)
{
    using namespace GirlSavior::SlimeArt;
    if (TrialStage==INDEX_NONE || (!bSilent && Stage==TrialStage)) { return; }
    FillSeconds=!bSilent && Stage>TrialStage && Stage<=3 ? FillDuration : 0;
    TrialStage=FMath::Clamp(Stage,0,4);
    CorrectionSeconds=0;
    Parts[Correction]->SetVisibility(false);
    for (int32 I=0; I<3; ++I)
    {
        auto* Fill=Parts[FirstSign+I].Get();
        Fill->SetRelativeLocation(Marks[I]);
        Fill->SetRelativeScale3D(FVector(FillSeconds>0 && I==TrialStage-1 ? .35 : 1.));
        Fill->SetVisibility(I<TrialStage);
    }
    Parts[NextSign]->SetVisibility(TrialStage<3);
    if (TrialStage<3) { Parts[NextSign]->SetRelativeLocation(Marks[TrialStage]); }
    if (FillSeconds>0) { SetComponentTickEnabled(true); }
}

void UGirlSaviorSlimeVisuals::CueCorrection(FVector LocalPoint)
{
    using namespace GirlSavior::SlimeArt;
    if (TrialStage<0 || TrialStage>=3) { return; }
    const FVector Direction=(Marks[TrialStage]-LocalPoint).GetSafeNormal2D();
    LocalPoint.Z=26;
    Parts[Correction]->SetRelativeLocationAndRotation(LocalPoint+Direction*49,Direction.Rotation());
    Parts[Correction]->SetRelativeScale3D(FVector(.6));
    Parts[Correction]->SetVisibility(true);
    CorrectionSeconds=CorrectionDuration;
    SetComponentTickEnabled(true);
}


bool UGirlSaviorSlimeVisuals::HasSurfacePressure(const ACharacter* Pawn) const
{
    if (!IsValid(Pawn)) { return false; }
    const int32 Slot=Contacts.IndexOfByPredicate([Pawn](const FContact& Contact){ return Contact.Character.Get()==Pawn; });
    return Slot!=INDEX_NONE && Liquid.Feet[Slot].bActive && Liquid.Feet[Slot].Weight>0.f;
}

void UGirlSaviorSlimeVisuals::SetFootContact(ACharacter* Pawn,FVector LocalFoot,bool bWet,bool bFirstRelease)
{
    using namespace GirlSavior::SlimeArt;
    if (!IsValid(Pawn)) { return; }
    int32 Slot=Contacts.IndexOfByPredicate([Pawn](const FContact& Contact){ return Contact.Character.Get()==Pawn; });
    if (Slot==INDEX_NONE)
    {
        if (!bWet) { return; }
        Slot=Contacts.IndexOfByPredicate([](const FContact& Contact){ return !Contact.Character.IsValid(); });
        if (Slot==INDEX_NONE) { return; }
        Contacts[Slot]={};
        Contacts[Slot].Character=Pawn;
        Contacts[Slot].Foot=LocalFoot;
    }
    FContact& Contact=Contacts[Slot];
    auto* Sign=Parts[FirstFoot+Slot*2].Get();
    auto* Filaments=Parts[FirstFoot+Slot*2+1].Get();
    Liquid.Step(Slot,LocalFoot,bWet);
    Sign->SetVisibility(bWet);
    if (!bWet)
    {
        Contact.PeelSeconds=bFirstRelease ? PeelDuration : 0;
        if (!bFirstRelease)
        {
            Filaments->SetVisibility(false);
            Contact={};
        }
        return;
    }
    Contact.PeelSeconds=0;
    Contact.Stride=FMath::Fmod(Contact.Stride+float(FVector::Dist2D(Contact.Foot,LocalFoot)),70.f);
    Contact.Foot=LocalFoot;
    LocalFoot.Z=25.8;
    const FVector Velocity=GetOwner()->GetActorTransform().InverseTransformVectorNoScale(Pawn->GetVelocity());
    const FRotator Heading=Velocity.SizeSquared2D()>1 ? Velocity.GetSafeNormal2D().Rotation() : Sign->GetRelativeRotation();
    Sign->SetRelativeLocationAndRotation(LocalFoot,Heading);
    Filaments->SetRelativeLocationAndRotation(LocalFoot,Heading);
    const double Lift=.5-.5*FMath::Cos(Contact.Stride*UE_TWO_PI/70.);
    Filaments->SetRelativeScale3D(FVector(.76+.4*Lift,1,.6+.67*Lift));
    Filaments->SetVisibility(true);
    SetComponentTickEnabled(true);
}

void UGirlSaviorSlimeVisuals::UpdateColumnView(FVector CameraLocal,FVector HeroLocal,float DeltaTime)
{
    using namespace GirlSavior::SlimeArt;
    if (!UpperBounds.IsValid) { return; }
    // Camera fade uses primitive data 0, already reserved for the finish seed on this opaque mesh.
    // Probe the full-height bounds even while lowered, so the upper courses never flicker back.
    const double Margin=ColumnRetraction>0 ? 34. : 26.;
    const FBox Probe=UpperBounds.ExpandBy(FVector(Margin,Margin,0));
    const auto Obstructed=[&](FVector Point)
    {
        return FMath::LineBoxIntersection(Probe,CameraLocal,Point,Point-CameraLocal);
    };
    const bool bBlocked=Obstructed(HeroLocal) || Obstructed(HeroLocal-FVector(0,0,78));
    const float Target=bBlocked ? 1.f : 0.f;
    if (ColumnRetraction==Target) { return; }
    ColumnRetraction=FMath::FInterpConstantTo(ColumnRetraction,Target,DeltaTime,bBlocked ? 10.f : 4.f);
    auto* Upper=Parts[UpperColumn].Get();
    const double Travel=UpperBounds.GetSize().Z+2.;
    Upper->SetRelativeLocation(FVector(0,0,-Travel*FMath::SmoothStep(0.f,1.f,ColumnRetraction)));
    Upper->SetVisibility(ColumnRetraction<1.f);
}

void UGirlSaviorSlimeVisuals::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime,TickType,TickFunction);
    using namespace GirlSavior::SlimeArt;
    if (UpperBounds.IsValid)
    {
        APlayerController* Player=GetWorld()->GetFirstPlayerController();
        const APawn* Hero=Player ? Player->GetPawn() : nullptr;
        if (Hero && Player->PlayerCameraManager)
        {
            const FTransform& Root=GetOwner()->GetActorTransform();
            const FVector LocalHero=Root.InverseTransformPosition(Hero->GetActorLocation());
            if (ColumnRetraction>0 || UpperBounds.ComputeSquaredDistanceToPoint(LocalHero)<FMath::Square(900.))
            {
                UpdateColumnView(Root.InverseTransformPosition(Player->PlayerCameraManager->GetCameraLocation()),
                    LocalHero,DeltaTime);
            }
        }
    }
    if (FillSeconds>0)
    {
        FillSeconds=FMath::Max(0.f,FillSeconds-DeltaTime);
        const float Progress=1-FillSeconds/FillDuration;
        Parts[FirstSign+TrialStage-1]->SetRelativeScale3D(FVector(.35+.65*FMath::SmoothStep(0.f,.67f,Progress)
            +.1*FMath::Sin(UE_PI*Progress)));
    }
    if (CorrectionSeconds>0)
    {
        CorrectionSeconds=FMath::Max(0.f,CorrectionSeconds-DeltaTime);
        const float Progress=1-CorrectionSeconds/CorrectionDuration;
        const double Scale=(.6+.55*FMath::SmoothStep(0.f,.23f,Progress))*(1-.98*FMath::SmoothStep(.61f,1.f,Progress));
        Parts[Correction]->SetRelativeScale3D(FVector(Scale));
        Parts[Correction]->SetVisibility(CorrectionSeconds>0);
    }
    bool bAnyContact=false;
    for (int32 I=0; I<Contacts.Num(); ++I)
    {
        FContact& Contact=Contacts[I];
        if (Contact.Character.IsExplicitlyNull()) { continue; }
        auto* Filaments=Parts[FirstFoot+I*2+1].Get();
        if (Contact.PeelSeconds>0)
        {
            Contact.PeelSeconds=FMath::Max(0.f,Contact.PeelSeconds-DeltaTime);
            const float Fraction=Contact.PeelSeconds/PeelDuration;
            const double Scale=FMath::Max(.015f,FMath::SmoothStep(0.f,.86f,Fraction));
            Filaments->SetRelativeScale3D(FVector(Scale,Scale,Scale*(1+.58*FMath::Sin(UE_PI*Fraction))));
            if (Contact.PeelSeconds<=0) { Contact={}; }
        }
        if (!Contact.Character.IsValid())
        {
            Liquid.Step(I,Contact.Foot,false);
            Parts[FirstFoot+I*2]->SetVisibility(false);
            Filaments->SetVisibility(false);
            Contact={};
        }
        else { bAnyContact=true; }
    }
    if (Parts.IsEmpty()) { return; }
    const APlayerController* Controller=GetWorld()->GetFirstPlayerController();
    const APawn* LocalPawn=Controller ? Controller->GetPawn() : nullptr;
    // The longest tier reaches over nine metres from its anchor. Leave room for the visible approach.
    if (!bAnyContact && (!LocalPawn || FVector::DistSquared2D(LocalPawn->GetActorLocation(),
        GetOwner()->GetActorLocation())>FMath::Square(2350.))) { return; }
    Liquid.Accumulated+=DeltaTime;
    constexpr float SamplePeriod=1.f/30.f;
    if (Liquid.Accumulated>=SamplePeriod)
    {
        TArray<FVector,TInlineAllocator<FLiquidSurface::BubbleCount>> Bursts;
        const float AdvanceSeconds=FMath::FloorToFloat(Liquid.Accumulated/SamplePeriod)*SamplePeriod;
        Liquid.Accumulated-=AdvanceSeconds;
        Liquid.Advance(AdvanceSeconds,Bursts);
        Liquid.Upload(*Parts[Spill],*Parts[Bubbles]);
        for (const FVector& Point : Bursts) { OnBubbleBurst.Broadcast(Point); }
    }
}

void UGirlSaviorSlimeVisuals::EndPlay(const EEndPlayReason::Type Reason)
{
    SetComponentTickEnabled(false);
    UpperBounds=FBox(ForceInit);
    Contacts.Reset();
    Liquid=GirlSavior::SlimeArt::FLiquidSurface();
    OnBubbleBurst.Clear();
    TrialStage=INDEX_NONE;
    GirlSavior::SlimeArt::Retire(Parts);
    Super::EndPlay(Reason);
}
