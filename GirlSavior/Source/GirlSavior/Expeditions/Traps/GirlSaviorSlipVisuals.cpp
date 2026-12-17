#include "Expeditions/Traps/GirlSaviorSlipVisuals.h"

#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Traps/GirlSaviorSlipDimensions.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::SlipArt
{
using namespace PuzzleArt;

enum EPart : int32 { Slabs, Paving, Trim, UpperColumn, Denied, FirstSign, NextSign = FirstSign+3, Correction, FirstFoot };
constexpr int32 MaxContacts = 5;
constexpr float FadeDuration = .32f;
constexpr float KickPeriod = .31f;
constexpr float DenialDuration = .43f;
constexpr float FillDuration = .28f;
constexpr float CorrectionDuration = .68f;

const FLinearColor Light(.61f,.36f,.115f,1);
const FLinearColor Cut(.012f,.014f,.019f,.05f);
const FLinearColor Bronze(.245f,.206f,.177f,.60f);
const FLinearColor Slate(.24f,.255f,.32f,.80f);

FLinearColor Shade(FLinearColor Color, float Factor)
{
    return {Color.R*Factor,Color.G*Factor,Color.B*Factor,Color.A};
}

void Quad(FMesh& Mesh, FVector A, FVector B, FVector C, FVector D, FLinearColor Color)
{
    Mesh.Triangle(A,B,C,FVector::UpVector,Color);
    Mesh.Triangle(A,C,D,FVector::UpVector,Color);
}

// Project a hipped slab onto the intact supporting floor. Broken corners expose the joint bed.
void Paver(FMesh& Mesh, FVector Center, double HalfX, double HalfY, double Bevel,
    double Chip, FLinearColor Color, double Shear=0)
{
    const FVector2D Corners[]={{-HalfX,-HalfY},{HalfX-Chip,-HalfY},{HalfX,-HalfY+Chip},
        {HalfX,HalfY},{-HalfX,HalfY}};
    const auto Point=[&](int32 Index, bool bTop)
    {
        const FVector2D P=Corners[Index%5];
        const double X=P.X*(bTop ? (HalfX-Bevel)/HalfX : 1.);
        const double Y=P.Y*(bTop ? (HalfY-Bevel)/HalfY : 1.);
        return Center+FVector(X,Y+X*Shear,bTop ? 0 : -.68);
    };
    for (int32 I=0; I<5; ++I)
    {
        const FVector A=Point(I,true), B=Point(I+1,true);
        Mesh.Triangle(Center,A,B,FVector::UpVector,Color);
        Quad(Mesh,A,B,Point(I+1,false),Point(I,false),Shade(Color,I==1 ? .42f : .76f));
    }
}

void Floor(FMesh& Smooth, FMesh& Rough, FVector2D Half, int32 Seed, int32 Tier)
{
    FRandomStream Chips(Seed^0x26bb), Tone(Seed^0x53f1);
    const double X=Half.X, Y=Half.Y;
    Quad(Smooth,{-X,-Y,.44},{X,-Y,.44},{X,Y,.44},{-X,Y,.44},Cut);
    // Bed the joints in shadow, keeping the much brighter supporting room surface out of the cracks.
    const double OuterX=X+270, OuterY=Y+162;
    Quad(Rough,{-OuterX,-OuterY,.28},{OuterX,-OuterY,.28},{OuterX,OuterY,.28},{-OuterX,OuterY,.28},Cut);
    if (Tier==2) { Quad(Rough,{10,OuterY,.28},{520,OuterY,.28},{520,OuterY+165,.28},{10,OuterY+165,.28},Cut); }
    const int32 Rows=FMath::RoundToInt(2*Y/121.);
    const double H=Y/Rows, W=X/5;
    for (int32 Row=0; Row<Rows; ++Row)
    {
        for (int32 Col=0; Col<5; ++Col)
        {
            Paver(Smooth,{(2*Col-4)*W,(2*Row+1-Rows)*H,1.3},W-.24,H-.24,.58,
                Chips.FRandRange(.8f,3.8f),Shade(Slate,Tone.FRandRange(.94f,1.06f)));
        }
    }
    // Dry bands connect to the room paving. The two angled exits converge toward the far door.
    for (double Side : {-1.,1.})
    {
        for (int32 Lane=0; Lane<3; ++Lane)
        {
            for (int32 Col=0; Col<11; ++Col)
            {
                const double MidX=X*((2.*Col+1)/11-1);
                const double MidY=Side*(Y+25+Lane*55);
                Paver(Rough,{MidX,MidY,1.14},X/11-.75,26.8,1.65,
                    Chips.FRandRange(3.f,11.f),Shade(Stone,Tone.FRandRange(.54f,1.04f)));
            }
        }
        const int32 Across=FMath::CeilToInt((Y+162)/70);
        const double Width=(Y+162)/Across;
        for (int32 Col=0; Col<3; ++Col)
        {
            for (int32 Row=0; Row<Across; ++Row)
            {
                const double MidY=(2*Row+1-Across)*Width;
                Paver(Rough,{Side*(X+45+90*Col),MidY,1.14},44.2,Width-.8,1.7,
                    Chips.FRandRange(3.f,12.f),Shade(Stone,Tone.FRandRange(.6f,1.01f)));
            }
        }
        if (Tier==2 && Side>0)
        {
            // Carry the outer route past the pilaster without narrowing the inner crossing.
            for (int32 Col=0; Col<6; ++Col)
            {
                for (int32 Lane=0; Lane<3; ++Lane)
                {
                    Paver(Rough,{52.5+Col*85.,OuterY+27.5+Lane*55.,1.14},41.7,26.8,1.65,
                        Chips.FRandRange(3.f,10.f),Shade(Stone,Tone.FRandRange(.6f,1.f)));
                }
            }
        }
        if (Tier==3)
        {
            Quad(Rough,{OuterX,Side*330,.28},{OuterX+320,Side*30,.28},
                {OuterX+320,Side*242,.28},{OuterX,Side*542,.28},Cut);
            for (int32 Col=0; Col<4; ++Col)
            {
                for (int32 Lane=0; Lane<3; ++Lane)
                {
                    const double Distance=40+Col*80;
                    Paver(Rough,{X+270+Distance,Side*(365+Lane*71-Distance*.9375),1.14},
                        39.2,34.8,1.8,Chips.FRandRange(3.f,10.f),Shade(Stone,Tone.FRandRange(.6f,1.f)),-Side*.9375);
                }
            }
        }
    }
}

void NotchedBand(FMesh& Mesh, FVector Center, FVector Along, double HalfLength, bool bBrake, FRandomStream& Wear)
{
    const FVector Across(-Along.Y,Along.X,0);
    const auto P=[&](double X, double Y, double Z) { return Center+Along*X+Across*Y+FVector(0,0,Z); };
    const double Width=bBrake ? 16 : 11;
    Quad(Mesh,P(-HalfLength,-Width,0),P(HalfLength,-Width,0),P(HalfLength,Width,0),P(-HalfLength,Width,0),bBrake ? Cut : Shade(Bronze,.71f));
    for (double Side : {-1.,1.})
    {
        const double Y=Side*Width;
        if (bBrake) { continue; }
        Quad(Mesh,P(-HalfLength,Y,.12),P(HalfLength,Y,.12),P(HalfLength,Y-Side*2.7,.32),
            P(-HalfLength,Y-Side*2.7,.32),Bronze);
    }
    const int32 Count=FMath::FloorToInt(2*HalfLength/(bBrake ? 20. : 26.));
    const double Pitch=2*HalfLength/Count;
    for (int32 I=0; I<Count; ++I)
    {
        const double X=(I+.5)*Pitch-HalfLength, W=Pitch*(bBrake ? .235 : .159), H=Width-(bBrake ? 2. : 4.5);
        const double Skew=Pitch*.19;
        const FVector A=P(X-W-Skew,-H,.21), B=P(X+W-Skew,-H,.21);
        const FVector C=P(X+W+Skew,H,.21), D=P(X-W+Skew,H,.21);
        const FLinearColor Hue=Shade(bBrake ? FLinearColor(.58f,.54f,.49f,.6f) : Cut,Wear.FRandRange(.74f,1.1f));
        Quad(Mesh,A,B,C,D,Hue);
        Quad(Mesh,A,D,D-Along*1.6-FVector(0,0,.2),A-Along*1.6-FVector(0,0,.2),bBrake ? Shade(Hue,.43f) : Shade(Bronze,1.3f));
    }
}

// Small recessed stamps in the corner stones. The bevel runs down toward the dark cut.
void CornerSeal(FMesh& Mesh, FVector Center, int32 Pattern)
{
    const int32 Sides=Pattern==2 ? 8 : 4;
    const auto Ring=[&](int32 I, double Radius, double Height)
    {
        const double Angle=(I+(Pattern==1 ? .5 : 0.))*UE_DOUBLE_PI*2/Sides;
        const double R=Pattern==2 && (I%2) ? Radius*.65 : Radius;
        return Center+FVector(R*FMath::Cos(Angle),R*FMath::Sin(Angle),Height);
    };
    for (int32 I=0; I<Sides; ++I)
    {
        const int32 J=(I+1)%Sides;
        Quad(Mesh,Ring(I,16,0),Ring(J,16,0),Ring(J,14,1.3),Ring(I,14,1.3),Bronze);
        Quad(Mesh,Ring(I,14,1.3),Ring(J,14,1.3),Ring(J,10,.2),Ring(I,10,.2),Shade(Bronze,.54f));
        Mesh.Triangle(Center+FVector(0,0,.2),Ring(I,10,.2),Ring(J,10,.2),FVector::UpVector,Cut);
        Mesh.Triangle(Center+FVector(0,0,1.1),Ring(I,5,.25),Ring(J,5,.25),FVector::UpVector,Bronze);
    }
}

void Border(FMesh& Mesh, FVector2D Half, int32 Seed)
{
    FRandomStream Wear(Seed^0x7d13);
    FRandomStream Carving(Seed^0x7ab8);
    const int32 Pattern=Carving.RandRange(0,2);
    for (double Side : {-1.,1.})
    {
        for (double End : {-1.,1.})
        {
            CornerSeal(Mesh,{End*(Half.X+45),Side*(Half.Y+56),1.18},Pattern);
        }
        NotchedBand(Mesh,{0,Side*Half.Y,1.6},FVector::ForwardVector,Half.X+11,false,Wear);
        NotchedBand(Mesh,{Side*Half.X,0,1.6},FVector::RightVector,Half.Y-11,false,Wear);
    }
    NotchedBand(Mesh,{Half.X-Slip::MarkInsetCm,0,1.6},FVector::RightVector,Half.Y-12,true,Wear);
}

void Pillar(FMesh& Base, FMesh& Upper, int32 Seed)
{
    const FVector Origin(Slip::ColumnCenter(),0);
    FRandomStream Joints(Seed^0x33d1);
    Base.Box(Origin+FVector(0,0,17),{170,170,34},Stone,3.);
    Base.Box(Origin+FVector(0,0,38),{165,165,8},Bronze,1.3);
    Upper.Box(Origin+FVector(0,0,166),{141,141,248},DarkStone,2.);
    for (int32 Row=0; Row<5; ++Row)
    {
        const double Z=Row<2 ? 62+40*Row : 184+(Row-2)*42;
        const double Height=Row<2 ? 39.6 : 41.6;
        Upper.Box(Origin+FVector(0,0,Z),{151,151,Height},Shade(Stone,Joints.FRandRange(.65f,.91f)),2.3);
    }
    Upper.Box(Origin+FVector(0,0,142.5),{156,156,41},Cut,2.);
    for (double Z : {124.,161.})
    {
        Upper.Box(Origin+FVector(0,0,Z),{166,166,8},Stone,1.7);
    }
    Upper.Box(Origin+FVector(0,0,299),{170,170,22},Stone,3.);
    for (int32 Side=0; Side<4; ++Side)
    {
        const FRotator Rotation(0,90*Side,0);
        const auto Point=[&](double X, double Z) { return Origin+Rotation.RotateVector({X,79,Z}); };
        for (int32 I=-1; I<=1; ++I)
        {
            const double X=I*50;
            Upper.Bar(Point(X-23,134),Point(X,152),5,6,Stone);
            Upper.Bar(Point(X,152),Point(X+23,134),5,6,Stone);
            Upper.Box(Point(X,136),{7,5,7},Bronze,.8,FRotator(45,90*Side,0));
        }
    }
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


const FLinearColor Foam(.49f,.87f,.98f,1);
const FLinearColor DeepWater(.055f,.16f,.215f,1);

void Droplet(FMesh& Mesh, FVector Center, double Radius)
{
    const FVector Tip=Center+FVector(0,0,Radius*1.6);
    const FVector Bottom=Center-FVector(0,0,Radius);
    for (int32 I=0; I<5; ++I)
    {
        const FVector A=Center+Radial(I*UE_TWO_PI/5)*Radius;
        const FVector B=Center+Radial((I+1)*UE_TWO_PI/5)*Radius;
        Mesh.Triangle(Tip,A,B,FVector::UpVector,I<2 ? Foam : Shade(Foam,.65f));
        Mesh.Triangle(Bottom,B,A,-FVector::UpVector,DeepWater);
    }
}

void WaterResponse(FMesh& Wake, FMesh& Splash, FMesh& Denial)
{
    // Bifurcated trail and raised shoulder run along the actual velocity, including lateral drifts.
    for (double Side : {-1.,1.})
    {
        for (int32 I=0; I<12; ++I)
        {
            const auto Edge=[&](int32 Index, double Offset)
            {
                const double T=Index/12.;
                const double Width=FMath::Sin(T*UE_DOUBLE_PI);
                return FVector(14-149*T,Side*(14+37*T+11*Width+Offset*Width),.4+Width*3.);
            };
            const FVector A=Edge(I,0), B=Edge(I+1,0);
            const auto Ribbon=[&](double Offset, FLinearColor Hue)
            {
                if (I>0) { Wake.Triangle(A,B,Edge(I,Offset),FVector::UpVector,Hue); }
                if (I<11) { Wake.Triangle(B,Edge(I+1,Offset),Edge(I,Offset),FVector::UpVector,Hue); }
            };
            Ribbon(-8,DeepWater);
            Ribbon(4.5,Shade(Foam,1.f-.055f*I));
        }
        const FVector Heel(-13,Side*14,0);
        Quad(Wake,Heel,Heel+FVector(-116,Side*10,0),Heel+FVector(-45,Side*7,0),Heel+FVector(4,Side*3,0),Foam);
        for (int32 I=0; I<5; ++I)
        {
            const double Height=17+((I*19+(Side>0 ? 13 : 0))%29);
            Droplet(Splash,{-I*10.,Side*(28+I*6),Height},I%2 ? 3.1 : 4.5);
        }
        for (int32 I=0; I<3; ++I)
        {
            const FVector Root(-13*I,Side*(17+I*3),0);
            const FVector Tip=Root+FVector(-8,Side*(10+3*I),15+I*4.);
            Splash.Triangle(Root,Root+FVector(-9,0,0),Tip,FVector::UpVector,Foam);
            Splash.Triangle(Root,Tip,Root+FVector(-9,0,0),-FVector::UpVector,DeepWater);
        }
    }
    Arc(Wake,{0,0,1.1},28,4,Shade(Foam,.85f),-1.11,1.11,14);
    Arc(Splash,{0,0,0},51,6,DeepWater);
    Arc(Splash,{0,0,.4},50,3,Foam,.23,5.84,30);
    Arc(Splash,{0,0,.7},34,2.4,Shade(Foam,.72f),1.6,4.7,16);
    // Opposed warm arcs close around the foot on refusal, distinct from a blue outward kick.
    for (int32 I=0; I<2; ++I)
    {
        const double Start=I*UE_DOUBLE_PI;
        Arc(Denial,{0,0,0},63,9,DeepWater,Start+.13,Start+UE_DOUBLE_PI-.13);
        Arc(Denial,{0,0,.6},61,5,Light,Start+.14,Start+UE_DOUBLE_PI-.14);
        const double Side=I==0 ? 1 : -1;
        Denial.Bar({-24,Side*39,1},{24,Side*39,1},6,2,Light);
        for (int32 J=0; J<5; ++J)
        {
            Droplet(Denial,Radial(Start+.34+J*.6)*51+FVector(0,0,23+9.*(J%3)),4.);
        }
    }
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
        // A small polished lane beside the coffer marks an optional crossing.
        const FVector Drop=Position-FVector(0,47,1);
        Base.Box(Drop,{18,24,1.4},Slate,.25);
        Base.Bar(Drop+FVector(-7,-5,1),Drop+FVector(7,4,1),3,1,Bronze);
        Base.Box(Drop+FVector(26,0,0),{23,17,2},Brass,.8);
        Base.Box(Drop+FVector(26,0,1.4),{23,3,.6},DarkStone,.1);
        Base.Box(Drop+FVector(26,0,2),{5,6,1},Ivory,.2);
    }
    Fill.Cylinder({0,0,.7},17,1,24,Light);
    Arc(Fill,{0,0,.5},31,3,Light,-.54,.54,8);
    Arrow(Fill,{1,0,2},DarkStone);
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

UGirlSaviorSlipVisuals::UGirlSaviorSlipVisuals()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    PrimaryComponentTick.bStartWithTickEnabled=false;
}


bool UGirlSaviorSlipVisuals::Build(int32 Tier,int32 Seed,bool bTrial)
{
    using namespace GirlSavior::SlipArt;
    if (!GetOwner() || !GetOwner()->GetRootComponent() || Tier<1 || Tier>3 || (Tier==3 && bTrial)) { return false; }
    auto* Finish=LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Traps/MI_SlipperyFloor.MI_SlipperyFloor"));
    if (!Finish || !Finish->GetMaterial() || Finish->GetMaterial()->GetFName()!=FName(TEXT("M_SlipperyFloor"))) { return false; }

    const FVector2D Half=GirlSavior::Slip::HalfSize(Tier);
    TArray<FMesh> Meshes;
    Meshes.SetNum(FirstFoot+2);
    Floor(Meshes[Slabs],Meshes[Paving],Half,Seed,Tier);
    Border(Meshes[Trim],Half,Seed);
    if (Tier==2) { Pillar(Meshes[Paving],Meshes[UpperColumn],Seed); }
    const double TrialX=GirlSavior::Slip::TrialX(Tier);
    const FVector Positions[]={{-TrialX,0,3.8},{0,0,3.8},{TrialX,0,3.8}};
    if (bTrial)
    {
        for (int32 I=0; I<3; ++I) { Trial(Meshes[Trim],Meshes[FirstSign+I],Positions[I],I); }
        Arrow(Meshes[NextSign],{0,0,1.2},Light);
        Arrow(Meshes[Correction],{0,0,0},Light);
        Arrow(Meshes[Correction],{-15,0,0},Light);
    }
    WaterResponse(Meshes[FirstFoot],Meshes[FirstFoot+1],Meshes[Denied]);
    TArray<TObjectPtr<UProceduralMeshComponent>> Pending;
    Pending.SetNum(FirstFoot+2*MaxContacts);
    int32 Triangles=0, Sections=0;
    for (int32 I=0; I<Pending.Num(); ++I)
    {
        if (I==UpperColumn && Tier!=2) { continue; }
        if (!bTrial && I>=FirstSign && I<FirstFoot) { continue; }
        const FMesh& Mesh=Meshes[I<FirstFoot ? I : FirstFoot+(I-FirstFoot)%2];
        auto* Part=NewObject<UProceduralMeshComponent>(GetOwner(),NAME_None,RF_Transient);
        Pending[I]=Part;
        Part->SetupAttachment(GetOwner()->GetRootComponent());
        Configure(*Part);
        Part->SetCastShadow(false);
        Part->SetVisibility(I<Denied);
        Part->SetCustomPrimitiveDataFloat(1,float(Half.X));
        Part->SetCustomPrimitiveDataFloat(2,float(Half.Y));
        if (!InstallSection(*Part,Mesh,Finish,float(uint32(Seed)%65521u)) || Part->GetMaterial(0)!=Finish)
        {
            UE_LOG(LogTemp,Error,TEXT("Slip visual section %d rejected (%d triangles)"),I,Mesh.Indices.Num()/3);
            Retire(Pending);
            return false;
        }
        Triangles+=Mesh.Indices.Num()/3;
        ++Sections;
    }
    Retire(Parts);
    Parts=MoveTemp(Pending);

    Contacts.SetNum(MaxContacts);
    for (auto& Contact : Contacts) { Contact={}; }
    for (auto& Part : Parts) { if (Part) { Part->RegisterComponent(); } }
    for (int32 I=0; I<3; ++I) { Marks[I]=Positions[I]; }
    TrialStage=bTrial ? 0 : INDEX_NONE;
    DeniedSeconds=FillSeconds=CorrectionSeconds=0;

    ColumnRetraction=0.f;
    SetComponentTickEnabled(Tier==2);
    SetTrialStage(0,true);
    UE_LOG(LogTemp,Display,TEXT("Slip visuals tier=%d seed=%d sections=%d triangles=%d finish=%s"),
        Tier,Seed,Sections,Triangles,*Finish->GetPathName());
    return true;
}
void UGirlSaviorSlipVisuals::SetTrialStage(int32 Stage,bool bSilent)
{
    using namespace GirlSavior::SlipArt;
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

void UGirlSaviorSlipVisuals::CueCorrection(FVector LocalPoint)
{
    using namespace GirlSavior::SlipArt;
    if (TrialStage<0 || TrialStage>=3) { return; }
    const FVector Direction=(Marks[TrialStage]-LocalPoint).GetSafeNormal2D();
    LocalPoint.Z=26;
    Parts[Correction]->SetRelativeLocationAndRotation(LocalPoint+Direction*49,Direction.Rotation());
    Parts[Correction]->SetRelativeScale3D(FVector(.6));
    Parts[Correction]->SetVisibility(true);
    CorrectionSeconds=CorrectionDuration;
    SetComponentTickEnabled(true);
}



void UGirlSaviorSlipVisuals::CueDashDenied(FVector LocalFoot)
{
    using namespace GirlSavior::SlipArt;
    if (Parts.IsEmpty()) { return; }
    LocalFoot.Z=9;
    DeniedSeconds=DenialDuration;
    Parts[Denied]->SetRelativeLocation(LocalFoot);
    Parts[Denied]->SetRelativeScale3D(FVector(1.25,1.25,.25));
    Parts[Denied]->SetVisibility(true);
    SetComponentTickEnabled(true);
}

void UGirlSaviorSlipVisuals::SetFootContact(ACharacter* Pawn,FVector LocalFoot,FVector LocalVelocity,
    bool bBraking,bool bOnSurface)
{
    using namespace GirlSavior::SlipArt;
    if (!IsValid(Pawn) || Contacts.IsEmpty()) { return; }
    int32 Slot=Contacts.IndexOfByPredicate([Pawn](const FContact& Contact){ return Contact.Character.Get()==Pawn; });
    const double Speed=LocalVelocity.Size2D();
    if (!bOnSurface || Speed<4.)
    {
        if (Slot!=INDEX_NONE) { Contacts[Slot].RemainingSeconds=FMath::Min(Contacts[Slot].RemainingSeconds,FadeDuration); }
        return;
    }
    if (Slot==INDEX_NONE)
    {
        Slot=Contacts.IndexOfByPredicate([](const FContact& Contact){ return !Contact.Character.IsValid(); });
        if (Slot==INDEX_NONE)
        {
            Slot=Contacts.IndexOfByPredicate([](const FContact& Contact){ return Contact.RemainingSeconds<FadeDuration; });
            if (Slot==INDEX_NONE && Pawn->IsPlayerControlled()) { Slot=0; }
            if (Slot==INDEX_NONE) { return; }
        }
        Contacts[Slot]={};
    }
    auto& Contact=Contacts[Slot];
    Contact.Character=Pawn;
    Contact.RemainingSeconds=FadeDuration+.08f;
    Contact.LengthScale=.32+.68*FMath::Min(Speed/500.,1.);
    Contact.WidthScale=bBraking ? 1.38 : 1.;
    auto* Wake=Parts[FirstFoot+2*Slot].Get();
    auto* Splash=Parts[FirstFoot+2*Slot+1].Get();
    const FRotator Heading=LocalVelocity.GetSafeNormal2D().Rotation();
    LocalFoot.Z=6.2;
    Wake->SetRelativeLocationAndRotation(LocalFoot,Heading);
    Wake->SetRelativeScale3D(FVector(Contact.LengthScale,Contact.WidthScale,1));
    Wake->SetVisibility(true);
    if (Contact.KickSeconds<=0 || (bBraking && !Contact.bBracing))
    {
        // Once emitted the crest and spray stay at the strike point while the pawn glides on.
        const double FootSide=++Contact.KickCount%2 ? 1. : -1.;
        Contact.KickSeconds=KickPeriod;
        Splash->SetRelativeLocationAndRotation(LocalFoot+Heading.RotateVector({0,FootSide*7,1.3}),Heading);
        Splash->SetRelativeScale3D(FVector(.42,.42,.18));
        Splash->SetVisibility(true);
    }
    Contact.bBracing=bBraking;
    SetComponentTickEnabled(true);
}
void UGirlSaviorSlipVisuals::UpdateColumnView(FVector CameraLocal,FVector HeroLocal,float DeltaTime)
{
    using namespace GirlSavior::SlipArt;
    const FVector Center(GirlSavior::Slip::ColumnCenter(),0);
    const FBox UpperBounds(Center+FVector(-85,-85,42),Center+FVector(85,85,310));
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

void UGirlSaviorSlipVisuals::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime,TickType,TickFunction);
    using namespace GirlSavior::SlipArt;
    if (Parts.IsEmpty()) { return; }
    if (Parts[UpperColumn])
    {
        APlayerController* Player=GetWorld()->GetFirstPlayerController();
        const APawn* Hero=Player ? Player->GetPawn() : nullptr;
        if (Hero && Player->PlayerCameraManager)
        {
            const FTransform& Root=GetOwner()->GetActorTransform();
            const FVector LocalHero=Root.InverseTransformPosition(Hero->GetActorLocation());
            if (ColumnRetraction>0 || FVector::DistSquared2D(FVector(GirlSavior::Slip::ColumnCenter(),0),LocalHero)<FMath::Square(900.))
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

    if (DeniedSeconds>0)
    {
        DeniedSeconds=FMath::Max(0.f,DeniedSeconds-DeltaTime);
        const double T=1-DeniedSeconds/DenialDuration;
        const double Radius=1.25-.52*FMath::SmoothStep(0.,.45,T)-.70*FMath::SmoothStep(.68,1.,T);
        Parts[Denied]->SetRelativeScale3D(FVector(Radius,Radius,.08+4*T*(1-T)));
        Parts[Denied]->SetVisibility(DeniedSeconds>0);
    }
    bool bActive=Parts[UpperColumn]!=nullptr || FillSeconds>0 || CorrectionSeconds>0 || DeniedSeconds>0;
    for (int32 I=0; I<Contacts.Num(); ++I)
    {
        FContact& Contact=Contacts[I];
        if (Contact.Character.IsExplicitlyNull()) { continue; }
        auto* Lines=Parts[FirstFoot+2*I].Get();
        auto* Splash=Parts[FirstFoot+2*I+1].Get();
        Contact.RemainingSeconds-=DeltaTime;
        if (!Contact.Character.IsValid() || Contact.RemainingSeconds<=0)
        {
            Lines->SetVisibility(false);
            Splash->SetVisibility(false);
            Contact={};
            continue;
        }
        bActive=true;
        const double Scale=FMath::Max(.01f,FMath::SmoothStep(0.f,FadeDuration,Contact.RemainingSeconds));
        if (Contact.KickSeconds>0)
        {
            Contact.KickSeconds=FMath::Max(0.f,Contact.KickSeconds-DeltaTime);
            const double T=1-Contact.KickSeconds/KickPeriod;
            const double Spread=(.42+.86*T)*Contact.WidthScale;
            const double Height=.06+4*T*(1.-T)*(Contact.bBracing ? 1.26 : .91);
            Splash->SetRelativeScale3D(FVector(Spread,Spread,Height));
            Splash->SetVisibility(Contact.KickSeconds>0);
        }
        Lines->SetRelativeScale3D(FVector(Contact.LengthScale*Scale,Contact.WidthScale*Scale,1));
    }
    if (!bActive) { SetComponentTickEnabled(false); }
}

void UGirlSaviorSlipVisuals::EndPlay(const EEndPlayReason::Type Reason)
{
    SetComponentTickEnabled(false);
    Contacts.Reset();
    TrialStage=INDEX_NONE;
    GirlSavior::SlipArt::Retire(Parts);
    Super::EndPlay(Reason);
}
