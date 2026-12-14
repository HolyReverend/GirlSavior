#include "Expeditions/Puzzles/Presentation/RunawayKeyArt.h"

#include "Encounters/GirlSaviorCombatRoom.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/RunawayKeyLayout.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::RunawayKey
{
namespace
{
using namespace GirlSavior::PuzzleArt;

const FLinearColor Polished(.49f, .205f, .034f, .60f);
// The surface shader reads alpha as a discrete material class. Interpolate only the brass tint.
const FLinearColor FlashedEdge(.69f, .395f, .095f, .60f);
const FLinearColor Tarnished(.155f, .073f, .023f, .60f);
const FLinearColor Leather(.064f, .022f, .013f, .22f);
const FLinearColor Sole(.015f, .011f, .014f, .05f);
const FLinearColor Steel(.035f, .039f, .055f, .60f);
const FLinearColor BlackIron(.015f, .018f, .028f, .60f);
const FLinearColor Masonry(.081f, .066f, .072f, .05f);
const FLinearColor Recess(.024f, .020f, .028f, .05f);
const FLinearColor CutStone(.123f, .095f, .085f, .05f);
const FVector SocketCenter(845, 214, 110);
const FVector GateFoot(900, 0, 0);
const FVector BowCenter(-20, 0, 0);

void Quad(FMesh& Mesh, FVector A, FVector B, FVector C, FVector D, FVector Out, FLinearColor Finish)
{
    Mesh.Triangle(A,B,C,Out,Finish);
    Mesh.Triangle(A,C,D,Out,Finish);
}

// Flat-backed inlays share the emblem, with the reverse face buried in the masonry or lock.
void Quatrefoil(FMesh& Mesh, FVector Center, FVector Horizontal, FVector Vertical, double Scale)
{
    const FVector Depth = Horizontal ^ Vertical;
    constexpr int32 Steps = 6;
    const auto Rim = [&](int32 Index, double Radius)
    {
        const double Quadrant = (Index / Steps % 4) * UE_DOUBLE_HALF_PI;
        const double Reach = UE_DOUBLE_PI * .25 + FMath::Asin(9. / Radius);
        const double Angle = Quadrant + Reach * (2. * (Index % Steps) / Steps - 1.);
        const double Offset = 9. * FMath::Sqrt(2.);
        return Center + Scale * (Horizontal * (Offset * FMath::Cos(Quadrant) + Radius * FMath::Cos(Angle))
            + Vertical * (Offset * FMath::Sin(Quadrant) + Radius * FMath::Sin(Angle)));
    };
    for (int32 I = 0; I < Steps * 4; ++I)
    {
        const FVector InnerA = Rim(I,10.), InnerB = Rim(I + 1,10.);
        const FVector OuterA = Rim(I,19.), OuterB = Rim(I + 1,19.);
        const FVector Half = Depth * (Scale * 5.);
        Quad(Mesh, OuterA-Half, OuterB-Half, OuterB+Half, OuterA+Half, (OuterB-OuterA)^Depth, Tarnished);
        Quad(Mesh, InnerA-Half, InnerB-Half, InnerB+Half, InnerA+Half, Depth^(InnerB-InnerA), Tarnished);
        Quad(Mesh, InnerA+Half, InnerB+Half, OuterB+Half, OuterA+Half, Depth, Polished);
    }
}

struct FRingPoint
{
    FVector Position;
    FVector Normal;
    FLinearColor Surface;
};

// As on the puzzle vase, only the texture seam duplicates the first vertex and normal.
template <typename TSample>
void AddRing(FMesh& Mesh, int32 Sides, bool bFirst, double LengthCm, double CircumferenceCm, TSample Sample)
{
    const int32 Start = Mesh.Positions.Num();
    for (int32 Side = 0; Side <= Sides; ++Side)
    {
        const FRingPoint Point = Sample(UE_DOUBLE_TWO_PI * (Side % Sides) / Sides);
        Mesh.Positions.Add(Point.Position);
        Mesh.Normals.Add(Point.Normal);
        Mesh.Colors.Add(Point.Surface);
        Mesh.UVs.Emplace(CircumferenceCm * Side / Sides,LengthCm);
    }
    if (bFirst) { return; }
    for (int32 Side = 0; Side < Sides; ++Side)
    {
        const int32 B = Start + Side;
        const int32 A = B - Sides - 1;
        const FVector Face = (Mesh.Positions[B]-Mesh.Positions[A]) ^ (Mesh.Positions[A+1]-Mesh.Positions[A]);
        if ((Face | Mesh.Normals[A]) > 0) { Mesh.Indices.Append({A,A+1,B, B,A+1,B+1}); }
        else { Mesh.Indices.Append({A,B,A+1, B,B+1,A+1}); }
    }
}

void BuildBow(FMesh& Mesh)
{
    // At the four valleys keep the bend radius larger than the tube radius. This prevents
    // adjacent rings folding through each other on the inside of a tight turn.
    struct FKnot { FVector Offset, Tangent; };
    const FKnot Knots[] = {
        {{27,0,0},{0,0,38}}, {{13,0,13},{-13,0,13}},
        {{0,0,27},{-38,0,0}}, {{-13,0,13},{-13,0,-13}},
        {{-27,0,0},{0,0,-38}}, {{-13,0,-13},{13,0,-13}},
        {{0,0,-27},{38,0,0}}, {{13,0,-13},{13,0,13}}
    };
    constexpr int32 Steps = 6;
    constexpr int32 Count = UE_ARRAY_COUNT(Knots);
    constexpr double Radius = 4.9;
    double LengthCm = 0.;
    FVector Previous = Knots[0].Offset;
    for (int32 I = 0; I <= Steps * Count; ++I)
    {
        const FKnot& A = Knots[I / Steps % Count];
        const FKnot& B = Knots[(I / Steps + 1) % Count];
        const double T = double(I % Steps) / Steps;
        const FVector Center = FMath::CubicInterp(A.Offset,A.Tangent,B.Offset,B.Tangent,T);
        const FVector Tangent = FMath::CubicInterpDerivative(A.Offset,A.Tangent,B.Offset,B.Tangent,T);
        const FVector Out = (FVector::RightVector ^ Tangent).GetSafeNormal();
        LengthCm += FVector::Distance(Center,Previous);
        Previous = Center;
        AddRing(Mesh,8,I == 0,LengthCm,UE_DOUBLE_TWO_PI * Radius,[&](double Angle)
        {
            const FVector Normal = Out * FMath::Cos(Angle) + FVector::RightVector * FMath::Sin(Angle);
            const FLinearColor Finish = FMath::Abs(Normal.Y) > .9 ? FlashedEdge : Polished;
            return FRingPoint{BowCenter + Center + Normal * Radius,Normal,Finish};
        });
    }
}

struct FTurnKnot
{
    double DistanceCm;
    double RadiusCm;
    int32 StepsToNext;
    FLinearColor Finish;
};

void TurnProfile(FMesh& Mesh, TConstArrayView<FTurnKnot> Profile, int32 Sides,
    FVector Origin, FVector Axis, FVector U, FVector V)
{
    // Knots sit at the crests and roots of the bands, where dr/dx is zero. Intermediate
    // rings use the derivative of the same cubic for a continuous highlight across collars.
    for (int32 I = 1; I < Profile.Num(); ++I)
    {
        const FTurnKnot& A = Profile[I-1];
        const FTurnKnot& B = Profile[I];
        const double Span = B.DistanceCm - A.DistanceCm;
        for (int32 Step = I == 1 ? 0 : 1; Step <= A.StepsToNext; ++Step)
        {
            const double T = double(Step) / A.StepsToNext;
            const double Distance = A.DistanceCm + T * Span;
            const double Radius = FMath::CubicInterp(A.RadiusCm,0.,B.RadiusCm,0.,T);
            const double Slope = FMath::CubicInterpDerivative(A.RadiusCm,0.,B.RadiusCm,0.,T) / Span;
            const FLinearColor Finish = FMath::Lerp(A.Finish,B.Finish,static_cast<float>(T));
            AddRing(Mesh,Sides,Step == 0,Distance,UE_DOUBLE_TWO_PI * 7.,[&](double Angle)
            {
                const FVector Radial = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
                return FRingPoint{Origin + Axis * Distance + Radial * Radius,
                    (Radial - Axis * Slope).GetSafeNormal(),Finish};
            });
        }
    }
    // The start is seated inside the bow or shoe. Only the free end needs a cap.
    const FVector Center = Origin + Axis * Profile.Last().DistanceCm;
    const int32 Last = Mesh.Positions.Num() - Sides - 1;
    for (int32 Side = 0; Side < Sides; ++Side)
    {
        Mesh.Triangle(Center,Mesh.Positions[Last+Side],Mesh.Positions[Last+Side+1],Axis,Profile.Last().Finish);
    }
}

void BuildKey(FMesh& Mesh, FRandomStream& Wear)
{
    BuildBow(Mesh);
    const FTurnKnot Shaft[] = {
        {7,4.7,4,Tarnished}, {12.5,9.8,3,Polished}, {16,7.4,3,Tarnished}, {19.5,9.5,3,FlashedEdge},
        {24,7,1,Polished}, {82,7,2,Polished}, {85.5,7.8,2,Tarnished}, {89,6.2,0,Polished}
    };
    TurnProfile(Mesh,Shaft,12,FVector::ZeroVector,FVector::ForwardVector,FVector::RightVector,FVector::UpVector);
    Mesh.Box({69,0,-12},{29,9,14},Polished,1.8);
    for (const double Tooth : {59.,79.})
    {
        Mesh.Box({Tooth,0,-24},{9,9,13},Polished,Wear.FRandRange(1.f,1.9f));
    }
}

void BuildBoot(FMesh& Mesh, FRandomStream& Wear)
{
    // Origin at the hip. The sole ends 39 cm below it in the planted pose.
    Mesh.Bar({0,0,3},{-5,0,-20},9,10,Recess);
    const FTurnKnot Cuff[] = {
        {-31,6.5,1,Leather}, {-21,7.,3,Leather}, {-17,8.5,2,{.155f,.073f,.023f,.22f}}, {-15,7.4,0,Leather}
    };
    TurnProfile(Mesh,Cuff,9,{-5,0,0},FVector::UpVector,FVector::ForwardVector,FVector::RightVector);
    Mesh.Box({1,0,-32},{25,15,12},Leather,Wear.FRandRange(1.7f,2.6f));
    Mesh.Box({1,0,-37},{26,16,4},Sole,.8);
    Mesh.Box({5,0,-29},{3,15.8,8},Tarnished,.6);
}

double PlantedHipHeight(double Pitch)
{
    // Both endpoints of the supporting sole bevel matter when the toes turn upward.
    const double Radians = FMath::DegreesToRadians(Pitch);
    const double Reach = Pitch > 0. ? 12. : 14.;
    const double Down = FMath::Cos(Radians), Forward = FMath::Abs(FMath::Sin(Radians));
    return FMath::Max(39.*Down + (Reach-.8)*Forward, 38.2*Down + Reach*Forward);
}

void Rivet(FMesh& Mesh, FVector Center, double Radius)
{
    const FVector Tip = Center - FVector(3,0,0);
    const FVector Ring[] = {{0,Radius,0},{0,0,Radius},{0,-Radius,0},{0,0,-Radius}};
    for (int32 I = 0; I < 4; ++I)
    {
        Mesh.Triangle(Tip,Center+Ring[I],Center+Ring[(I+1)%4],-FVector::ForwardVector,Tarnished);
    }
}

void BuildGrille(FMesh& Mesh, FRandomStream& Wear)
{
    for (const double Height : {49.,109.,169.,229.,289.})
    {
        Mesh.Box({5,0,Height},{11,340,15},BlackIron,2.2);
    }
    for (int32 Column = -3; Column <= 3; ++Column)
    {
        const double Y = Column * 48.;
        Mesh.Box({-4,Y,163},{13,17,274},Steel,Wear.FRandRange(1.6f,2.8f));
        const FVector Tip(-4,Y,0);
        const FVector Corners[] = {{-11,Y-9,28},{-11,Y+9,28},{3,Y+9,28},{3,Y-9,28}};
        for (int32 I = 0; I < 4; ++I)
        {
            Mesh.Triangle(Tip,Corners[I],Corners[(I+1)%4],-FVector::UpVector,Steel);
        }
        for (const double Height : {49.,109.,169.,229.,289.})
        {
            Rivet(Mesh,{-10.5,Y,Height},4.);
        }
    }
}

void BuildSocket(FMesh& Mesh, FRandomStream& Wear)
{
    Mesh.Box({30,0,0},{54,86,94},BlackIron,4.);
    Mesh.Box({0,0,0},{13,82,86},Tarnished,Wear.FRandRange(1.6f,2.9f));
    Mesh.Box({-7,0,0},{3,62,64},Recess,.5);
    Quatrefoil(Mesh,{-10,0,0}, -FVector::RightVector,FVector::UpVector,.94);
    for (double Y : {-34.,34.})
    {
        for (double Z : {-36.,36.}) { Rivet(Mesh,{-6.5,Y,Z},4.); }
    }
}

// Cut a shallow, asymmetric bite into each rim. Keep the lower course continuous.
void ChippedCap(FMesh& Mesh, FVector Center, FVector Size, FRandomStream& Wear)
{
    const FVector Half = Size * .5;
    const FVector Top = Center + FVector(0,0,Half.Z);
    const FVector Base = Center - FVector(0,0,Half.Z);
    const FVector Corners[] = {{-Half.X,-Half.Y,0},{Half.X,-Half.Y,0},{Half.X,Half.Y,0},{-Half.X,Half.Y,0}};
    const FLinearColor Fracture(.054f,.044f,.042f,.05f);
    for (int32 Side = 0; Side < 4; ++Side)
    {
        const FVector A = Corners[Side], B = Corners[(Side+1)%4];
        const FVector Out = (B-A).GetSafeNormal() ^ FVector::UpVector;
        const double CenterT = Wear.FRandRange(.29f,.71f);
        const double Width = Wear.FRandRange(7.f,13.f) / (B-A).Size();
        const double Depth = Wear.FRandRange(2.5f,5.5f);
        const double Samples[] = {0., CenterT-Width, CenterT, CenterT+Width*.83, 1.};
        FVector LastBottom(0), LastEdge(0), LastRim(0);
        for (int32 Index = 0; Index < 5; ++Index)
        {
            const FVector Offset = FMath::Lerp(A,B,Samples[Index]);
            const double Break = Index == 2 ? Depth : 0.;
            const FVector Bottom = Base + Offset;
            const FVector Edge = Top + Offset - FVector(0,0,2.+Break);
            const FVector Rim = Top + Offset * FVector(1.-2./Half.X,1.-2./Half.Y,1.) - Out*Break;
            if (Index > 0)
            {
                Mesh.Triangle(Base,LastBottom,Bottom,-FVector::UpVector,Recess);
                Quad(Mesh,LastBottom,Bottom,Edge,LastEdge,Out,Masonry);
                Quad(Mesh,LastEdge,Edge,Rim,LastRim,Out+FVector::UpVector,
                    Index == 2 || Index == 3 ? Fracture : CutStone);
                Mesh.Triangle(Top,LastRim,Rim,FVector::UpVector,Masonry);
            }
            LastBottom = Bottom;
            LastEdge = Edge;
            LastRim = Rim;
        }
    }
}

void BuildStonework(FMesh& Mesh, FRandomStream& Wear)
{
    Mesh.Box(Plinth+FVector(0,0,4),{126,126,8},Masonry,1.6);
    Mesh.Box(Plinth+FVector(0,0,17),{110,110,20},Recess,2.);
    for (double X : {-46.,46.})
    {
        for (double Y : {-46.,46.})
        {
            Mesh.Box(Plinth+FVector(X,Y,17),{23,23,20},Masonry,2.);
        }
    }
    ChippedCap(Mesh,Plinth+PlinthHeight-FVector(0,0,5),{124,124,10},Wear);
    Mesh.Cylinder(Plinth+FVector(0,0,35.),42,2.6,24,Recess);
    Quatrefoil(Mesh,Plinth+FVector(0,0,31.25),FVector::ForwardVector,FVector::RightVector,1.1);
    Quatrefoil(Mesh,Plinth+FVector(-56,0,18),-FVector::RightVector,FVector::UpVector,.3);

    Mesh.Box(Pier+FVector(0,0,7),{140,140,14},Masonry,3.);
    Mesh.Box(Pier+FVector(0,0,33),{125,125,40},Masonry,3.);
    Mesh.Box(Pier+FVector(0,0,64),{128,128,26},Recess,1.);
    for (double Height : {51.,77.}) { Mesh.Box(Pier+FVector(0,0,Height),{136,136,6},CutStone,1.2); }
    for (double Side : {-1.,1.})
    {
        ChippedCap(Mesh,Pier+FVector(Side*35,0,87.5),{70,140,15},Wear);
    }
    const int32 Pattern = Wear.RandRange(0,2);
    for (int32 Face = 0; Face < 4; ++Face)
    {
        const FRotator Rotation(0,Face*90.,0);
        const auto Point = [&](double Along, double Z) { return Pier + Rotation.RotateVector({65,Along,Z}); };
        for (double Center : {-42.,0.,42.})
        {
            if (Pattern == 0)
            {
                Mesh.Bar(Point(Center-17,56),Point(Center,72),4,4,CutStone);
                Mesh.Bar(Point(Center,72),Point(Center+17,56),4,4,CutStone);
            }
            else
            {
                const FRotator Diamond(0., Face*90., Pattern == 1 ? 45. : 0.);
                Mesh.Box(Point(Center,64),{4,15,15},CutStone,.8,Diamond);
                Mesh.Box(Point(Center,64)+Rotation.RotateVector({2,0,0}),{2,8,8},Recess,0,Diamond);
            }
        }
    }
}

void FloorStrip(FMesh& Mesh, FVector A, FVector B, double Width, FLinearColor Color)
{
    const FVector Side = (B - A).GetSafeNormal() ^ FVector::UpVector;
    const FVector Half = Side * (.5 * Width);
    Quad(Mesh,A-Half,A+Half,B+Half,B-Half,FVector::UpVector,Color);
}

void BuildTracks(FMesh& Mesh, FRandomStream& Wear)
{
    // Only the approach to the first exit is fixed. The later route follows the live chase.
    int32 Step = 0;
    for (int32 I = 1; I < static_cast<int32>(UE_ARRAY_COUNT(Path)) && I <= 3; ++I)
    {
        const FVector Start = Path[I-1], End = Path[I];
        const double Length = FVector::Dist(Start,End);
        const FVector Direction = (End-Start)/Length;
        const FVector Side = Direction ^ FVector::UpVector;
        for (double Along = I == 1 ? 92. : 21.; Along < Length-16.; Along += 39.)
        {
            FVector Tangent = Direction;
            FVector Foot = Start + Direction * Along + FVector(0,0,2.2);
            const auto RoundBend = [&](FVector Other, double Distance, double Sign)
            {
                const double Weight = FMath::Max(0., 1.-Distance/85.);
                Foot += (Other - Direction) * (Sign * 21.25 * Weight * Weight);
                Tangent += (Other - Direction) * (.5 * Weight);
            };
            if (I == 2 || I == 3) { RoundBend((Start-Path[I-2]).GetSafeNormal(),Along,-1.); }
            if (I < 3) { RoundBend((Path[I+1]-End).GetSafeNormal(),Length-Along,1.); }
            Foot += Side * ((Step++ % 2 ? 9. : -9.) + Wear.FRandRange(-1.5f,1.5f));
            Tangent.Normalize();
            const FLinearColor Print(.009f,.006f,.006f,.05f);
            FloorStrip(Mesh,Foot-14.*Tangent,Foot-5.*Tangent,13,Print);
            FloorStrip(Mesh,Foot-2.*Tangent,Foot+5.*Tangent,18,Print);
            FloorStrip(Mesh,Foot+6.*Tangent,Foot+10.*Tangent,17,Print);
            FloorStrip(Mesh,Foot+11.*Tangent,Foot+15.*Tangent,12,Print);
        }
    }
}

void BuildIntercept(FMesh& Mesh)
{
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        const FRotator Rotation(0,Corner*90.,0);
        const FVector Tip = Rotation.RotateVector({43,0,3.});
        for (double Side : {-1.,1.})
        {
            FloorStrip(Mesh,Rotation.RotateVector({62,Side*22,3.}),Tip,8,GoldenLight);
        }
    }
}

void BuildRewardLine(FMesh& Mesh)
{
    const FVector Start = GateFoot + FVector(-35,-140,2.5);
    const FVector End = Cache + FVector(0,0,2.5);
    const FVector Direction = (End-Start).GetSafeNormal();
    for (double Distance = 0; Distance < FVector::Dist(Start,End)-82.; Distance += 42.)
    {
        FloorStrip(Mesh,Start+Direction*Distance,Start+Direction*(Distance+27.),7,GoldenLight);
    }
}

void ShowPart(UProceduralMeshComponent* Part, bool bVisible)
{
    if (!Part) { return; }
    Part->SetVisibility(bVisible);
    Part->SetHiddenInGame(!bVisible);
}

struct FKeyPose
{
    FTransform Body;
    FTransform Boots[2];
};

FKeyPose ChasePose(double DistanceCm, double HeadingDegrees, double SpeedRatio, double Fatigue, double FallAlpha)
{
    const double Speed = FMath::Clamp(SpeedRatio,0.,1.);
    const double Tired = FMath::SmoothStep(0.,1.,Fatigue);
    const double Launch = FMath::SmoothStep(0.,50.,DistanceCm);
    const double Push = FMath::Sin(UE_DOUBLE_PI * Launch);
    const double Phase = DistanceCm * UE_DOUBLE_TWO_PI / 98.;
    const double Swing = FMath::Sin(Phase);
    const double Step = FMath::Cos(Phase);
    // Favour the left leg. The short right stride drops the bow and delays toe-off.
    const double Limp = Tired * FMath::Square(.5 + .5 * Step);
    const double RunPitch = Launch * (5.*Speed + 3.*Swing - 6.*Tired - 7.*Limp) - 6.*Push;
    const double Sway = Launch * (2.*Swing + 9.*Limp - 3.*Tired);
    const double HipHeight = 39. + Launch * (4.*Speed*Swing*Swing - 6.*Limp) - 4.*Push;
    const FRotator Heading(0,HeadingDegrees,0);
    const FRotator Run(RunPitch,HeadingDegrees,Sway);
    const FVector Hip = Heading.RotateVector({4.*Push,3.*Limp,HipHeight});

    // Carry the last stride into the stumble. The bit strikes first, then the bow rocks back.
    const double Drop = FMath::SmoothStep(.08,.70,FallAlpha);
    const double Stumble = FMath::Sin(UE_DOUBLE_PI * FMath::SmoothStep(0.,.39,FallAlpha));
    const double Bounce = FMath::Sin(UE_DOUBLE_PI * FMath::SmoothStep(.70,1.,FallAlpha));
    const double RestYaw = FMath::Abs(FMath::UnwindDegrees(HeadingDegrees+45.)) <= 90. ? -45. : 135.;
    const double Turn = FMath::UnwindDegrees(RestYaw-HeadingDegrees);
    const FRotator Rotation(FMath::Lerp(RunPitch,-65.,Drop)-11.*Stumble-6.*Bounce,
        HeadingDegrees+Turn*Drop, Sway*(1.-Drop)+12.*Stumble-4.*Bounce);
    const FVector RestOffset = FRotator(0,RestYaw,0).RotateVector({-10,0,0})
        - FRotator(-65,RestYaw,0).RotateVector({83.5,0,-30.5});
    FVector BodyOrigin = FMath::Lerp(Hip-Run.RotateVector({-20,0,-28}),RestOffset,Drop)
        + Heading.Vector() * (16.*Stumble + 4.*FMath::Sin(UE_DOUBLE_PI * Drop));
    // Keep the bevelled teeth above the floor as the key pivots through its lowest arc.
    const double ToothClearance = FMath::Min(Rotation.RotateVector({83.5,-4.5,-30.5}).Z,
        Rotation.RotateVector({83.5,4.5,-30.5}).Z);
    BodyOrigin.Z = FMath::Max(BodyOrigin.Z - 14.*Stumble,-ToothClearance) + 6.*Bounce;
    FKeyPose Result;
    Result.Body = FTransform(Rotation,BodyOrigin);
    for (int32 I = 0; I < 2; ++I)
    {
        const double Side = I == 0 ? -1. : 1.;
        const double Drag = I == 1 ? Tired : 0.;
        const double Stride = (21.+13.*Speed)*(1.-.6*Drag);
        const double RunAngle = Side * FMath::Lerp(24.,Stride*Swing,Launch);
        const double Tuck = FMath::SmoothStep(.08 + .10*I,.68 + .05*I,FallAlpha);
        const double BootPitch = FMath::Lerp(RunAngle,72.,Tuck) + 5.*Bounce;
        const double BootYaw = HeadingDegrees + FMath::UnwindDegrees(225.+Side*13.-HeadingDegrees)*Tuck;
        const double ToeLift = Launch * FMath::Square(FMath::Max(0.,Side*Step)) * (5.+6.*Speed)*(1.-.85*Drag);
        const double Lift = ((1.-Launch)*.3 + ToeLift)*(1.-Tuck) + 2.*Bounce;
        const FVector Running = Heading.RotateVector({Side*6.+4.*Push,Side*7.,0});
        const FVector Seated = FRotator(0,225,0).RotateVector({2.,Side*8.,0});
        FVector BootOrigin = FMath::Lerp(Running,Seated,Tuck) + Heading.Vector() * (9.*Stumble);
        BootOrigin.Z = PlantedHipHeight(BootPitch) + Lift;
        Result.Boots[I] = FTransform(FRotator(BootPitch,BootYaw,0),BootOrigin);
    }
    return Result;
}
}

bool FArt::Install(AActor& Puzzle, AGirlSaviorCombatDoor& Gate, uint32 Seed)
{
    if (!IsValid(Puzzle.GetRootComponent()) || !Puzzle.GetWorld() || Gate.GetWorld() != Puzzle.GetWorld())
    {
        return false;
    }
    FArt Pending;
    int32 TotalTriangles = 0;
    const auto Mount = [&](FPart& Part, FName Tag, const auto& Recipe, bool bCastShadow = true)
    {
        const uint32 PartSeed = HashCombineFast(Seed,PuzzleArt::CosmeticSeed(Tag,Plinth));
        FRandomStream Wear(static_cast<int32>(PartSeed));
        PuzzleArt::FMesh Mesh;
        Recipe(Mesh,Wear);
        TotalTriangles += Mesh.Indices.Num()/3;
        if (TotalTriangles > 5000) { return false; }
        auto* Component = NewObject<UProceduralMeshComponent>(&Puzzle,NAME_None,RF_Transient);
        Part = Component;
        Component->SetupAttachment(Puzzle.GetRootComponent());
        Component->ComponentTags.Add(TEXT("RunawayKeyArt"));
        Component->ComponentTags.Add(Tag);
        PuzzleArt::Configure(*Component);
        Component->SetCastShadow(bCastShadow);
        if (!PuzzleArt::Install(*Component,Mesh,PartSeed)) { return false; }
        Component->RegisterComponent();
        return Component->IsRegistered();
    };
    if (!Mount(Pending.Body,TEXT("RunawayKeyBody"),BuildKey)
        || !Mount(Pending.Boots[0],TEXT("RunawayKeyLeftBoot"),BuildBoot)
        || !Mount(Pending.Boots[1],TEXT("RunawayKeyRightBoot"),BuildBoot)
        || !Mount(Pending.Grille,TEXT("RunawayKeyGrille"),BuildGrille)
        || !Mount(Pending.Socket,TEXT("RunawayKeySocket"),BuildSocket)
        || !Mount(Pending.Stonework,TEXT("RunawayKeyStonework"),BuildStonework)
        || !Mount(Pending.Tracks,TEXT("RunawayKeyTracks"),BuildTracks,false)
        || !Mount(Pending.Intercept,TEXT("RunawayKeyIntercept"),
            [](PuzzleArt::FMesh& Mesh, FRandomStream&) { BuildIntercept(Mesh); },false)
        || !Mount(Pending.RewardLine,TEXT("RunawayKeyRewardLine"),
            [](PuzzleArt::FMesh& Mesh, FRandomStream&) { BuildRewardLine(Mesh); },false))
    {
        Pending.Reset();
        return false;
    }
    Pending.Socket->SetRelativeLocation(SocketCenter);
    Pending.bCameraHidden = bCameraHidden;
    Pending.Project(Plinth+PlinthHeight,0,false,false,false,false,0,0);
    Reset();
    *this = Pending;
    return true;
}

void FArt::SetRewardClaimed(bool bClaimed)
{
    bRewardClaimed = bClaimed;
    ShowPart(RewardLine.Get(), bInserted && !bRewardClaimed);
}

void FArt::SetGateHiddenByCamera(bool bHidden)
{
    bCameraHidden = bHidden;
    ShowPart(Grille.Get(),!bCameraHidden && !bParked);
    ShowPart(Socket.Get(),!bCameraHidden);
    if (bInserted) { ShowPart(Body.Get(),!bCameraHidden); }
}

void FArt::Project(const FVector& LocalFeet, double DistanceCm, bool bRunning, bool bSeated,
    bool bHeld, bool bSolved, float OpenFraction, int32 HintIndex, double HeadingDegrees,
    double SpeedRatio, double Fatigue, double FallAlpha, FVector HintLocation)
{
    if (!Body.IsValid() || !Grille.IsValid() || !Intercept.IsValid()) { return; }
    bInserted = bSolved;
    const double Travel = bInserted ? FMath::SmoothStep(0.f,1.f,OpenFraction) : 0.;
    bParked = Travel >= 1.;
    Grille->SetRelativeLocation(GateFoot + FVector(0,0,Travel*305.));
    SetGateHiddenByCamera(bCameraHidden);
    ShowPart(RewardLine.Get(), bSolved && !bRewardClaimed);
    ShowPart(Tracks.Get(),!bHeld && !bSolved);
    ShowPart(Intercept.Get(),!bHeld && !bSolved && (bSeated || HintIndex > 0));
    const FVector Target = bSeated || HintIndex == 3 ? LocalFeet : HintIndex == 2 ? HintLocation : FirstExit;
    Intercept->SetRelativeLocation(FVector(Target.X,Target.Y,0));
    for (const FPart& Boot : Boots) { ShowPart(Boot.Get(),!bSolved && !bHeld); }
    if (bSolved)
    {
        Body->SetRelativeLocationAndRotation(SocketCenter-FVector(31,0,0),FRotator(0,0,90.*Travel));
        return;
    }
    ShowPart(Body.Get(),!bHeld);
    if (bHeld) { return; }

    const FKeyPose Pose = bRunning || bSeated
        ? ChasePose(DistanceCm,HeadingDegrees,SpeedRatio,Fatigue,bSeated ? FallAlpha : 0.)
        : ChasePose(0.,135.,0.,0.,0.);
    Body->SetRelativeLocationAndRotation(LocalFeet+Pose.Body.GetLocation(),Pose.Body.GetRotation());
    for (int32 I = 0; I < 2; ++I)
    {
        if (auto* Boot = Boots[I].Get())
        {
            Boot->SetRelativeLocationAndRotation(LocalFeet+Pose.Boots[I].GetLocation(),Pose.Boots[I].GetRotation());
        }
    }
}

void FArt::Reset()
{
    for (FPart Part : {Body,Boots[0],Boots[1],Grille,Socket,Stonework,Tracks,Intercept,RewardLine})
    {
        if (auto* Component = Part.Get()) { Component->DestroyComponent(); }
    }
    *this = {};
}
}
