#include "Expeditions/Passages/GirlSaviorHallArt.h"

#include "Algo/Find.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Materials/MaterialInstance.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#endif

namespace GirlSavior::PassageArt
{
void BuildClosedFront(int32 Seed, TArray<PuzzleArt::FMesh>& Out);
}

namespace GirlSavior::HallArt
{
using namespace PuzzleArt;
using EState = EGirlSaviorVisitAvailability;
enum class EMark { Rescue, Hunt, Survey, Cart, Rack };

struct FEntrance
{
    FName Id;
    EMark Mark;
    const TCHAR* Hall;
    const TCHAR* Name;
};

const FEntrance Entrances[] = {
    {TEXT("Rescue.Liora"), EMark::Rescue, TEXT("СПАСЕНИЕ"), TEXT("ЛИОРА")},
    {TEXT("Hunt.Stonebreaker"), EMark::Hunt, TEXT("ОХОТА"), TEXT("КАМНЕЛОМ")},
    {TEXT("Reconnaissance.Borderland"), EMark::Survey, TEXT("РАЗВЕДКА"), TEXT("ПОГРАНИЧЬЕ")},
    {TEXT("ResourceGathering.Weapon"), EMark::Cart, TEXT("СБОР"), TEXT("РЕСУРСЫ")},
    {TEXT("ResourceGathering.Borderland"), EMark::Cart, TEXT("СБОР"), TEXT("ПОГРАНИЧЬЕ")},
    {TEXT("WeaponSearch.Shotgun"), EMark::Rack, TEXT("ОРУЖИЕ"), TEXT("СКЛАД")},
    {TEXT("WeaponSearch.AssaultRifle"), EMark::Rack, TEXT("ОРУЖИЕ"), TEXT("КАРАУЛЬНЯ")}
};

const FLinearColor Oak(.33f,.155f,.064f,.36f);
const FLinearColor Bronze(.64f,.344f,.115f,.60f);
const FLinearColor Wine(.39f,.033f,.056f,.22f);
const FLinearColor Teal(.03f,.295f,.32f,.22f);
const FLinearColor Bone(.79f,.615f,.366f,.05f);
const FLinearColor Slate(.153f,.142f,.178f,.05f);

// A small engraved alphabet keeps the signs on the same stone MI in cooked builds.
// Each path joins nodes of a 3 x 5 grid, numbered left-to-right from the top.
const char* Strokes(TCHAR Letter)
{
    switch (Letter)
    {
    case TEXT('А'): return "C315E 68";
    case TEXT('Б'): return "20CDB86";
    case TEXT('В'): return "0CDB86 8520";
    case TEXT('Г'): return "20C";
    case TEXT('Д'): return "C9BE 912B";
    case TEXT('Е'): return "20CE 68";
    case TEXT('Ж'): return "07C 1D 27E";
    case TEXT('З'): return "0257BEC 67";
    case TEXT('И'): return "0C2E";
    case TEXT('К'): return "0C 26E";
    case TEXT('Л'): return "C912E";
    case TEXT('М'): return "C042E";
    case TEXT('Н'): return "0C 68 2E";
    case TEXT('О'): return "315BD93";
    case TEXT('П'): return "C02E";
    case TEXT('Р'): return "C012586";
    case TEXT('С'): return "2139DE";
    case TEXT('Т'): return "02 1D";
    case TEXT('У'): return "037 2ADC";
    case TEXT('Х'): return "0E 2C";
    case TEXT('Ч'): return "0368 2E";
    case TEXT('Ы'): return "0CDA76 2E";
    case TEXT('Ь'): return "0CDB86";
    case TEXT('Я'): return "E21368 7C";
    default: return "";
    }
}

struct FSign
{
    FVector Center;
    FRotator Rotation = FRotator(29,225,0);

    FVector Point(double Across, double Up, double Depth = 0) const
    {
        return Center + Rotation.RotateVector(FVector(Depth,-Across,Up));
    }

    void Label(FMesh& Mesh, const TCHAR* Text, double Up, double Height) const
    {
        const int32 Count = FCString::Strlen(Text);
        const double Scale = FMath::Min(Height/4., 245./(Count*3.65));
        for (int32 I=0; I<Count; ++I)
        {
            const auto Node = [=](char Code)
            {
                const int32 N = Code >= 'A' ? Code-'A'+10 : Code-'0';
                return FVector2D(((I-(Count-1)*.5)*3.65+(N%3-1)*1.17)*Scale, Up+(2-N/3)*Scale);
            };
            for (const char* Path=Strokes(Text[I]); Path[0] && Path[1]; ++Path)
            {
                if (*Path==' ' || Path[1]==' ') { continue; }
                const FVector2D A=Node(*Path), B=Node(Path[1]);
                const FVector2D Along=(B-A).GetSafeNormal()*(Scale*.31);
                const FVector2D Edge(-Along.Y,Along.X);
                const auto Ink = [&](FVector2D P) { return Point(P.X,P.Y,10.); };
                const FVector Normal = Rotation.Vector();
                Mesh.Triangle(Ink(A-Along-Edge),Ink(A-Along+Edge),Ink(B+Along+Edge),Normal,Ivory);
                Mesh.Triangle(Ink(A-Along-Edge),Ink(B+Along+Edge),Ink(B+Along-Edge),Normal,Ivory);
            }
        }
    }
};

void Arc(FMesh& Mesh, const FSign& Sign, double Radius, double Begin, double End, int32 Segments,
    double Width, FLinearColor Finish)
{
    const auto Rim = [&](int32 I)
    {
        const double A = FMath::Lerp(Begin,End,double(I)/Segments);
        return Sign.Point(Radius*FMath::Cos(A),Radius*FMath::Sin(A));
    };
    for (int32 I=0; I<Segments; ++I) { Mesh.Bar(Rim(I),Rim(I+1),Width,Width,Finish); }
}

void StateBadge(FMesh& Mesh, EState State, FIntPoint Count)
{
    const FSign Sign{{-504,254,66}};
    Mesh.Box(Sign.Center,{20,119,119},DarkStone,5.,Sign.Rotation);
    Mesh.Box(Sign.Point(0,0,-10),{15,131,131},Brass,4.,Sign.Rotation);
    Mesh.Bar(Sign.Point(0,-50,-15),{-504,254,3},18,18,Wood);
    const auto P = [&](double X, double Y){ return Sign.Point(X,Y,17); };
    if (State==EState::Locked || State==EState::Unavailable)
    {
        Arc(Mesh,{P(0,8)},24,0,UE_PI,8,11,Bronze);
        Mesh.Box(P(0,-12),{13,67,48},Bronze,4.,Sign.Rotation);
        Mesh.Box(Sign.Point(0,-10,25),{5,10,23},DarkStone,1.,Sign.Rotation);
    }
    else if (State==EState::Suspended)
    {
        for (double Angle : {0.,double(UE_PI)})
        {
            Arc(Mesh,{P(0,5)},35,Angle+.22,Angle+UE_PI-.22,10,10,GoldenLight);
        }
        const int32 Steps=FMath::Clamp(Count.Y,1,8);
        for (int32 I=0; I<Steps; ++I)
        {
            const bool bFilled = Count.Y>0 && int64(Count.X)*Steps >= int64(I+1)*Count.Y;
            Mesh.Box(P((I-(Steps-1)*.5)*88/Steps,-45),{9,76./Steps,10},bFilled ? Ivory : Slate,1.,Sign.Rotation);
        }
    }
    else if (State==EState::Completed)
    {
        Arc(Mesh,{P(0,0)},42,0,UE_TWO_PI,12,11,Brass);
        Mesh.Bar(P(-23,1),P(-6,-17),11,11,Ivory);
        Mesh.Bar(P(-6,-17),P(24,18),11,11,Ivory);
    }
    else
    {
        for (double Side : {-1.,1.}) { Mesh.Bar(P(32*Side,-9),P(0,22),13,13,GoldenLight); }
        Mesh.Bar(P(0,20),P(0,-32),13,13,GoldenLight);
    }
}


void Cart(FMesh& Mesh, FRandomStream& Stream)
{
    for (double Side : {-1.,1.})
    {
        Mesh.Bar({-345,382+Side*50,4},{-82,382+Side*50,4},11,8,Iron);
        Mesh.Bar({-89,364+Side*133,4},{-91,364+Side*85,299},26,26,Oak);
        for (double Height : {40.,245.})
        {
            Mesh.Box({-91,364+Side*(133-Height*.16),Height},{32,32,14},Brass);
        }
        for (double X : {-261.,-156.})
        {
            const FSign Wheel{{X,382+Side*54,37},FRotator(0,90,0)};
            Arc(Mesh,Wheel,31,0,UE_TWO_PI,10,9,Iron);
            for (int32 I=0; I<3; ++I)
            {
                const double Angle=I*UE_PI/3;
                const FVector Spoke(28*FMath::Cos(Angle),0,28*FMath::Sin(Angle));
                Mesh.Bar(Wheel.Center-Spoke,Wheel.Center+Spoke,6,6,Brass);
            }
            Mesh.Box(Wheel.Center,{16,14,16},Bronze);
        }
    }
    for (int32 I=0; I<3; ++I)
    {
        Mesh.Box({-209,382,57.+I*21},{161.+I*10,95.+I*8,20},Oak,2.);
    }
    for (double Height : {51.,107.}) { Mesh.Box({-209,382,Height},{185,116,9},Iron); }
    for (int32 I=0; I<12; ++I)
    {
        Mesh.Box({-270.+(I%4)*40,347.+(I/4)*34,115.+Stream.FRandRange(0,22)},
            {43,37,43},I%3==0 ? Bronze : Clay,8.,FRotator(19,Stream.FRandRange(-35,35),25));
    }
}

void Banner(FMesh& Mesh)
{
    const FSign BannerFace{{-147,371,146},FRotator(0,215,0)};
    const auto P = [&](double X, double Z, double Depth=0.) { return BannerFace.Point(X,Z,Depth); };
    Mesh.Bar(P(-129,113),P(129,113),14,14,Bronze);
    for (int32 I=-5; I<=5; ++I)
    {
        const double Drop=130-9*FMath::Abs(I);
        Mesh.Box(P(I*19.,(112-Drop)/2.,4*FMath::Cos(I*1.6)),{9,20,112+Drop},Wine,1.,BannerFace.Rotation);
    }
    for (double Side : {-1.,1.})
    {
        const auto Link = [&](double X,double Z){return P(Side*(X+Z*.38),Side*(Z-X*.38),18);};
        const auto Edge = [&](int32 I)
        {
            const double Angle=I*UE_PI/8.;
            return Link(22*FMath::Cos(Angle),52+33*FMath::Sin(Angle));
        };
        for (int32 I=0; I<16; ++I)
        {
            if (I!=11 && I!=12) { Mesh.Bar(Edge(I),Edge(I+1),11,11,GoldenLight); }
        }
        Mesh.Bar(P(24*Side,0,18),P(50*Side,-9*Side,18),7,8,Bronze);
        Mesh.Bar(P(103*Side,112,5),P(103*Side,-81,5),6,6,Brass);
    }
}

void Hunt(FMesh& Mesh)
{
    const FSign StoneFace{{-150,368,145},FRotator(10,215,0)};
    const auto P = [&](double X,double Z,double D=0.) { return StoneFace.Point(X,Z,D); };
    Mesh.Box(StoneFace.Center,{46,184,257},Stone,18.,StoneFace.Rotation);
    Mesh.Box(P(0,-24,24),{9,75,60},DarkStone,4.,StoneFace.Rotation);
    for (int32 I=-1; I<=1; ++I)
    {
        Mesh.Box(P(44.*I,25-14.*I*I,25),{11,29,34},DarkStone,4.,StoneFace.Rotation);
        Mesh.Bar(P(43.*I,47-14.*I*I,26),P(54.*I+14,105-14.*I*I,26),12,11,DarkStone);
    }
    for (double Side : {-1.,1.})
    {
        const auto Tusk = [&](int32 Row,int32 Column)
        {
            const double T = Row/10., Angle=Column*UE_TWO_PI/10;
            const double Radius = 2+24*(1-T);
            return P(Side*(96+20*T-88*T*T)+Radius*FMath::Cos(Angle),
                -119+389*T-105*T*T,40+Radius*FMath::Sin(Angle));
        };
        for (int32 I=0; I<10; ++I)
        {
            for (int32 J=0; J<10; ++J)
            {
                const FVector A=Tusk(I,J), B=Tusk(I,J+1), C=Tusk(I+1,J+1), D=Tusk(I+1,J);
                const FVector Outward=(A+B-Tusk(I,J+5)-Tusk(I,J+6)).GetSafeNormal();
                const FLinearColor Finish=I==1 ? Brass : Bone;
                Mesh.Triangle(A,B,C,Outward,Finish);
                Mesh.Triangle(A,C,D,Outward,Finish);
                if (I==9) { Mesh.Triangle(C,D,(D+Tusk(10,J+5))*.5,FVector::UpVector,Bone); }
            }
        }
    }
}

void Survey(FMesh& Mesh)
{
    const FSign Map{{-158,376,124},FRotator(0,215,0)};
    const auto P = [&](double X,double Z,double D=0.) { return Map.Point(X,Z,D); };
    for (double Side : {-1.,1.})
    {
        Mesh.Bar(P(103*Side,-122),P(103*Side,347),11,11,Wood);
        Mesh.Box(P(103*Side,350),{18,22,22},Bronze,2.,FRotator(0,215,45));
        for (int32 I=0; I<5; ++I)
        {
            const double Height=59-I*10;
            Mesh.Box(P((113+I*18)*Side,309+I*3,6*FMath::Sin(I*1.5)),{7,20,Height},Teal,1.,Map.Rotation);
        }
    }
    const auto Rope = [&](int32 I){return P((I-4)*25.75,309+I*(I-8)*1.5);};
    for (int32 I=0; I<8; ++I) { Mesh.Bar(Rope(I),Rope(I+1),4,4,Brass); }
    Mesh.Box(Map.Center,{15,203,143},Bone,5.,Map.Rotation);
    for (double Side : {-1.,1.})
    {
        Mesh.Box(P(64*Side,37*Side,11),{10,25,25},Wine,2.,FRotator(0,215,45));
        Mesh.Bar(P(64*Side,37*Side,11),P(16*Side,-9*Side,11),7,7,Wood);
        Mesh.Bar(P(16*Side,-9*Side,11),P(0,0,11),7,7,Wood);
    }
}

void Rack(FMesh& Mesh, bool bLongCase)
{
    const FSign RackFace{{-162,383,169},FRotator(0,215,0)};
    const auto P = [&](double X,double Z,double D=0.) { return RackFace.Point(X,Z,D); };
    Mesh.Box(RackFace.Center,{26,186,215},Wood,6.,RackFace.Rotation);
    Mesh.Box(P(0,0,13),{8,165,191},DarkStone,3.,RackFace.Rotation);
    Mesh.Bar(P(-58,-62,21),P(64,68,21),10,16,Bone);
    Mesh.Bar(P(-61,-65,21),P(-18,-31,21),13,28,Bone);
    if (bLongCase) { Mesh.Bar(P(0,0,21),P(21,-34,21),11,19,Bone); }
    for (double Side : {-1.,1.})
    {
        Mesh.Bar(P(73*Side,-166),P(73*Side,109),18,18,Oak);
        Mesh.Bar(P(50*Side,41*Side,20),P(50*Side,41*Side,42),11,11,Brass);
        Mesh.Box(P(50*Side,41*Side+9,43),{10,11,27},Bronze,2.,RackFace.Rotation);
    }
    Mesh.Box(P(0,-134,77),{96,190,53},Oak,4.,RackFace.Rotation);
    Mesh.Box(P(0,-107,77),{77,171,8},DarkStone,2.,RackFace.Rotation);
    Mesh.Box(P(0,-69,31),{12,191,85},Wood,3.,RackFace.Rotation);
    for (double Side : {-1.,1.})
    {
        Mesh.Box(P(Side*78,-134,77),{100,9,56},Brass,1.,RackFace.Rotation);
    }
}

FLinearColor HallColor(EMark Mark)
{
    switch (Mark)
    {
    case EMark::Rescue: return Wine;
    case EMark::Survey: return Teal;
    case EMark::Cart: return Clay;
    case EMark::Rack: return FLinearColor(.15f,.21f,.38f,.22f);
    default: return FLinearColor(.38f,.205f,.045f,.22f);
    }
}

void BuildNameplate(FMesh& Mesh, const FSign& Header, const FEntrance& Entrance, bool bReplay)
{
    Mesh.Bar(Header.Point(0,0,-18),{Header.Center.X+15,Header.Center.Y+15,4},21,21,Wood);
    Mesh.Box(Header.Point(0,0,-8),{23,285,125},Brass,4.,Header.Rotation);
    Mesh.Box(Header.Center,{16,274,115},DarkStone,3.,Header.Rotation);
    Mesh.Box(Header.Point(0,26,8),{2,271,54},HallColor(bReplay ? EMark::Cart : Entrance.Mark),0.,Header.Rotation);
    Header.Label(Mesh,bReplay ? TEXT("СБОР") : Entrance.Hall,26,35);
    Header.Label(Mesh,Entrance.Name,-26,34);
    for (double Side : {-1.,1.})
    {
        Mesh.Box(Header.Point(130*Side,-26,9),{6,9,10},Bronze,1.,Header.Rotation);
    }
}

// The spine runs along Y. Its two arms project down-left and up-right in the fixed Camp view.
void BuildDirectory(FMesh& Mesh)
{
    const FSign Board{{-1375,353,128},FRotator(39,225,0)};
    Mesh.Bar(Board.Point(0,0,-25),{-1355,373,5},24,24,Wood);
    Mesh.Box(Board.Point(0,0,-9),{23,321,277},Brass,4.,Board.Rotation);
    Mesh.Box(Board.Center,{16,313,268},DarkStone,3.,Board.Rotation);
    const int32 Rows[]={0,1,2,3,5};
    for (int32 I=0; I<5; ++I)
    {
        const FEntrance& Row=Entrances[Rows[I]];
        const double Up=104-I*52.;
        const double Side=I<3 ? -1. : 1.;
        Mesh.Box(Board.Point(0,Up,8),{2,305,47},HallColor(Row.Mark),0.,Board.Rotation);
        Board.Label(Mesh,Row.Hall,Up,27);
        const auto Point=[&](double X,double Y){return Board.Point(X*Side,Up+Y*Side,14);};
        const FVector Tip=Point(143,10);
        Mesh.Bar(Point(112,-9),Tip,7,7,GoldenLight);
        Mesh.Bar(Point(123,14),Tip,7,7,GoldenLight);
        Mesh.Bar(Point(139,-10),Tip,7,7,GoldenLight);
        if (I==3)
        {
            Mesh.Bar(Board.Point(-143,Up+10,14),Board.Point(-112,Up-9,14),7,7,GoldenLight);
            Mesh.Bar(Board.Point(-143,Up+10,14),Board.Point(-123,Up+14,14),7,7,GoldenLight);
            Mesh.Bar(Board.Point(-143,Up+10,14),Board.Point(-139,Up-10,14),7,7,GoldenLight);
        }
    }
}

void BuildSigns(FMesh& Mesh, const FEntrance& Entrance, bool bReplay, uint8 Directions)
{
    BuildNameplate(Mesh,{{-435,316,166}},Entrance,bReplay);
    const bool bPointers=Entrance.Mark==EMark::Cart && Directions!=0;
    BuildNameplate(Mesh,{{-819,-318,bPointers ? 209. : 113.}},Entrance,bReplay);
    if (Entrance.Id==TEXT("ResourceGathering.Weapon")) { BuildDirectory(Mesh); }
    if (!bPointers) { return; }
    for (int32 I=0; I<2; ++I)
    {
        if (!(Directions & (1<<I))) { continue; }
        const FSign Board{{-920.-I*25,-385.-I*25,115.-I*54}};
        Mesh.Box(Board.Center,{17,282,58},Wood,3.,Board.Rotation);
        Board.Label(Mesh,I==0 ? TEXT("СКЛАД") : TEXT("КАРАУЛЬНЯ"),0,26);
        for (double Side : {-1.,1.})
        {
            Mesh.Bar(Board.Point(112,17*Side,11),Board.Point(130,0,11),7,7,GoldenLight);
        }
    }
}

void BuildInlay(FMesh& Mesh, EMark Mark)
{
    const FVector Origin(-875,0,0);
    Mesh.Cylinder(Origin+FVector(0,0,1),122,2,12,Brass);
    Mesh.Cylinder(Origin+FVector(0,0,2),113,1,12,HallColor(Mark));
    const auto P=[&](double Across,double Up){return Origin+FVector(Up,Across,3.);};
    const auto Line=[&](double X,double Y,double X2,double Y2)
    {
        Mesh.Bar(P(X,Y),P(X2,Y2),13,1.5,Bone);
    };
    for (double S : {-1.,1.})
    {
        switch (Mark)
        {
        case EMark::Hunt:
            Mesh.Box(P(17*S,-22),{58,34,1.5},Bone,0.);
            Line(50*S,9,43*S,59);
            Line(15*S,21,12*S,80);
            break;
        case EMark::Survey:
            Mesh.Cylinder(P(53*S,35*S),22,1.5,8,Bone);
            Line(53*S,35*S,12*S,-11*S);
            Line(12*S,-11*S,0,0);
            break;
        case EMark::Rescue:
            Line(-22*S,14*S,-22*S,64*S);
            Line(-22*S,64*S,22*S,64*S);
            Line(22*S,64*S,22*S,14*S);
            Line(22*S,14*S,8*S,14*S);
            Line(40*S,0,65*S,12*S);
            break;
        case EMark::Cart:
            Mesh.Cylinder(P(35*S,-47),16,1.5,8,Bone);
            Line(43*S,-19,67*S,36);
            Line(67*S,36,0,36);
            Line(43*S,-19,0,-19);
            Line(42*S,39,0,66);
            break;
        case EMark::Rack:
            Line(49*S,-57,49*S,57);
            Line(49*S,-18,28*S,-18);
            Line(49*S,18,28*S,18);
            Line(49*S,-57,0,-57);
            break;
        }
    }
}
void BuildApproach(FMesh& Mesh, FRandomStream& Stream, EMark Mark)
{
    BuildInlay(Mesh,Mark);
    for (double Side : {-1.,1.})
    {
        Mesh.Box({0,475*Side,169},{99,149,338},DarkStone,1.);
        for (int32 Row=0; Row<5; ++Row)
        {
            const double Width=Stream.FRandRange(64,86);
            for (int32 I=0; I<2; ++I)
            {
                const double Span=I==0 ? Width : 150-Width;
                Mesh.Box({-54,Side*(400+(I==0 ? 0 : Width)+Span*.5),33.+Row*66},
                    {Stream.FRandRange(15,23),Span-1,65},Stream.FRand()>.6 ? Stone : Slate,3.);
            }
        }
        Mesh.Box({0,475*Side,347},{127,149,33},Slate,4.);
        for (int32 I=0; I<7; ++I)
        {
            Mesh.Box({-146.-I*169,Side*151,1},{165,29,2},HallColor(Mark),0.);
            Mesh.Box({-146.-I*169,Side*151,2.4},{150,4,1.4},Brass,0.);
        }
        for (double X : {-630.,-1102.})
        {
            Mesh.Bar({X-53,Side*77,2},{X,0,2},13,2,Brass);
        }
    }
}

TArray<FMesh> Build(const FEntrance& Entrance, EState State, bool bActiveFrame, bool bReplay,
    uint8 Directions, FIntPoint Count, int32 Seed, bool bReuseLandmarks = false, bool bReusePortal = false)
{
    FRandomStream Stream(Seed);
    TArray<FMesh> Result;
    Result.SetNum(4);
    if (!bReuseLandmarks)
    {
        BuildApproach(Result[0],Stream,bReplay ? EMark::Cart : Entrance.Mark);
        FMesh& Landmark = Result[1];
        switch (Entrance.Mark)
        {
        case EMark::Rescue: Banner(Landmark); break;
        case EMark::Hunt: Hunt(Landmark); break;
        case EMark::Survey: Survey(Landmark); break;
        case EMark::Cart: Cart(Landmark,Stream); break;
        case EMark::Rack: Rack(Landmark,Entrance.Id==TEXT("WeaponSearch.AssaultRifle")); break;
        }
        BuildSigns(Result[2],Entrance,bReplay,Directions);
    }
    StateBadge(Result[3],State,Count);
    if (!bActiveFrame && !bReusePortal)
    {
        TArray<FMesh> Portal;
        PassageArt::BuildClosedFront(Seed,Portal);
        Result.Append(MoveTemp(Portal));
    }
    return Result;
}
}

AGirlSaviorHallArt::AGirlSaviorHallArt()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("HallThreshold")));
    static ConstructorHelpers::FObjectFinder<UMaterialInstance> Finish(
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_MusicalPlatesSurface.MI_MusicalPlatesSurface"));
    Surface = Finish.Object;
}

void AGirlSaviorHallArt::SetGatheringDirections(bool bVaultReplay, bool bGuardroomReplay)
{
    RequestedDirections = (bVaultReplay ? 1 : 0) | (bGuardroomReplay ? 2 : 0);
}

void AGirlSaviorHallArt::SetEntranceState(FName MissionId, EGirlSaviorVisitAvailability State, bool bActiveFrame,
    bool bReplay, int32 Progress, int32 Target)
{
    using namespace GirlSavior::HallArt;
    const uint8 Flags=RequestedDirections | (bActiveFrame ? 4 : 0) | (bReplay ? 8 : 0);
    const FIntPoint Count(Progress,Target);
    const bool bSameHall = Parts.Num() >= 4 && DisplayedMission == MissionId
        && !Parts.ContainsByPredicate([this](const auto& Part){return !IsValid(Part) || Part->GetMaterial(0)!=Surface;});
    if (bSameHall && DisplayedState==State
        && DisplayedProgress==Count && DisplayedFlags==Flags) { return; }
    const FEntrance* Entrance=Algo::FindByPredicate(Entrances,[MissionId](const FEntrance& Row){return Row.Id==MissionId;});
    if (!ensureMsgf(Entrance && IsValid(Surface),TEXT("Unknown hall or missing MI for %s"),*MissionId.ToString())) { return; }

    const uint32 Seed=GirlSavior::PuzzleArt::CosmeticSeed(MissionId,FVector::ZeroVector);
    const bool bReuseLandmarks = bSameHall && ((Flags^DisplayedFlags)&11)==0;
    const bool bReusePortal = bSameHall && !bActiveFrame && Parts.Num()==9;
    const auto Recipe=Build(*Entrance,State,bActiveFrame,bReplay,RequestedDirections,Count,int32(Seed),
        bReuseLandmarks,bReusePortal);
    TArray<TObjectPtr<UProceduralMeshComponent>> Replacement;
    bool bReady=true;
    for (int32 Index = 0; Index < Recipe.Num(); ++Index)
    {
        if (bReuseLandmarks && Index < 3) { Replacement.Add(Parts[Index]); continue; }
        const auto& Mesh = Recipe[Index];
        auto* Part=NewObject<UProceduralMeshComponent>(this,NAME_None,RF_Transient | RF_DuplicateTransient);
        if (Index >= 4) { Part->ComponentTags.Add(TEXT("PassageOpaque")); }
        Replacement.Add(Part);
        Part->SetupAttachment(GetRootComponent());
        GirlSavior::PuzzleArt::Configure(*Part);
        bReady=GirlSavior::PuzzleArt::InstallSection(*Part,Mesh,Surface,
            float(HashCombineFast(Seed,Replacement.Num())%65521u)) && Part->GetMaterial(0)==Surface;
        if (!bReady) { break; }
    }
    if (ensureMsgf(bReady,TEXT("Failed hall mesh %d for %s"),Replacement.Num(),*MissionId.ToString()))
    {
        if (bReusePortal) { Replacement.Append(Parts.GetData()+4,5); }
        Swap(Parts,Replacement);
        for (auto& Part : Parts) { if (!Part->IsRegistered()) { Part->RegisterComponent(); } }
        DisplayedMission=MissionId;
        DisplayedState=State;
        DisplayedProgress=Count;
        DisplayedFlags=Flags;
    }
    for (auto& Part : Replacement) { if (IsValid(Part) && !Parts.Contains(Part)) { Part->DestroyComponent(); } }
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorHallArtTest,"GirlSavior.Expeditions.HallArt.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorHallArtTest::RunTest(const FString& Parameters)
{
    using namespace GirlSavior::HallArt;
    TestNotNull(TEXT("Hall surface MI"),GetDefault<AGirlSaviorHallArt>()->Surface.Get());
    int32 MaxTriangles=0;
    for (const auto& Entrance : Entrances)
    {
        for (const TCHAR* Label : {Entrance.Hall, Entrance.Name})
        {
            for (; *Label; ++Label) { TestTrue(TEXT("All letters have strokes"),*Strokes(*Label)!=0); }
        }
        for (const auto State : {EState::Locked,EState::Unavailable,EState::Completed,EState::Available,EState::Suspended,EState::Active})
        {
            for (bool bActive : {false,true})
            {
                const auto Recipe=Build(Entrance,State,bActive,Entrance.Mark==EMark::Rack && bActive,
                    3,{1,2},bActive ? 60 : 103);
                TestEqual(TEXT("One effective portal"),Recipe.Num(),bActive ? 4 : 9);
                int32 Triangles=0;
                bool bClear=true;
                for (int32 Index=0; Index<Recipe.Num(); ++Index)
                {
                    const auto& Mesh=Recipe[Index];
                    TestTrue(*FString::Printf(TEXT("%s part %d valid"),*Entrance.Id.ToString(),Index),Mesh.IsValid());
                    Triangles+=Mesh.Indices.Num()/3;
                    if (Index>=4) { continue; }
                    for (const FVector& P : Mesh.Positions)
                    {
                        bClear &= FMath::Abs(P.Y)<=550.01 && (P.Z<=4 || FMath::Abs(P.Y)>=170.)
                            && (P.X<=0 || FMath::Abs(P.Y)>=400.);
                    }
                }
                TestTrue(*FString::Printf(TEXT("Clear approach to %s"),*Entrance.Id.ToString()),bClear);
                MaxTriangles=FMath::Max(MaxTriangles,Triangles);
            }
        }
    }
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Transient hall world"),World)) { return false; }
    AGirlSaviorHallArt* Hall=World->SpawnActor<AGirlSaviorHallArt>(FVector(100,200,0),FRotator(0,90,0));
    if (TestNotNull(TEXT("Spawn rotated hall"),Hall))
    {
        Hall->SetGatheringDirections(true,true);
        const FName Mission(TEXT("ResourceGathering.Weapon"));
        Hall->SetEntranceState(Mission,EState::Suspended,false,false,1,2);
        TInlineComponentArray<UProceduralMeshComponent*> Closed(Hall);
        TestEqual(TEXT("One complete closed front"),Closed.Num(),9);
        Hall->SetEntranceState(Mission,EState::Suspended,false,false,1,2);
        TInlineComponentArray<UProceduralMeshComponent*> Reused(Hall);
        TestTrue(TEXT("Repeat projection keeps existing components"),Closed.Num()==Reused.Num()
            && !Closed.ContainsByPredicate([&](auto* Part){ return !Reused.Contains(Part); }));
        Hall->SetEntranceState(Mission,EState::Active,true,false,1,2);
        TInlineComponentArray<UProceduralMeshComponent*> ActiveParts(Hall);
        TestEqual(TEXT("No duplicate frame after activation"),ActiveParts.Num(),4);
        int32 SharedParts = 0;
        for (auto* Part : ActiveParts)
        {
            if (Closed.Contains(Part)) { ++SharedParts; }
            TestTrue(TEXT("Cosmetic mesh with saved MI"),Part->IsRegistered() && Part->GetMaterial(0)==Hall->Surface
                && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
        }
        TestEqual(TEXT("Approach, sign and cart survive activation"),SharedParts,3);
        if (!ActiveParts.IsEmpty())
        {
            ActiveParts.Last()->SetMaterial(0,nullptr);
            Hall->SetEntranceState(Mission,EState::Active,true,false,1,2);
            TInlineComponentArray<UProceduralMeshComponent*> Repaired(Hall);
            TestEqual(TEXT("Repair leaves one sign group"),Repaired.Num(),4);
            for (auto* Part : Repaired)
            {
                TestTrue(TEXT("Repeat projection repairs stale MI"),Part->GetMaterial(0)==Hall->Surface);
            }
        }
        Hall->Destroy();
    }
    World->DestroyWorld(false);
    AddInfo(FString::Printf(TEXT("Densest hall including inactive portal: %d triangles"),MaxTriangles));
    return true;
}
#endif
