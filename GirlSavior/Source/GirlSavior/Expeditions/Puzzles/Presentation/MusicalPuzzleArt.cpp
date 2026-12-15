#include "Expeditions/Puzzles/Presentation/MusicalPuzzleArt.h"

namespace GirlSavior::PuzzleArt
{
namespace
{
struct FTurnedRing
{
    double RadiusCm;
    double HeightCm;
};

FVector RingDirection(int32 Side, int32 Sides)
{
    const double Angle = (Side % Sides) * UE_TWO_PI / Sides;
    return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.);
}

// Each band shares its circumference, including the closing edge. Duplicate only at profile creases.
void AddTurnedBand(FMesh& Mesh, FVector Base, FTurnedRing Start, FTurnedRing End, int32 Sides, FLinearColor Surface)
{
    const int32 First = Mesh.Positions.Num();
    const double Rise = End.HeightCm - Start.HeightCm;
    const double Flare = End.RadiusCm - Start.RadiusCm;
    for (int32 Side = 0; Side < Sides; ++Side)
    {
        const FVector Radial = RingDirection(Side, Sides);
        const FVector Normal = (Radial*Rise - FVector::UpVector*Flare).GetSafeNormal();
        for (const FTurnedRing Ring : {Start,End})
        {
            const FVector P = Base + Radial*Ring.RadiusCm + FVector::UpVector*Ring.HeightCm;
            Mesh.Positions.Add(P);
            Mesh.Normals.Add(Normal);
            Mesh.Colors.Add(Surface);
            // Keep the finish in one projection across the shaft instead of switching axes per facet.
            Mesh.UVs.Add(FVector2D(P.X, Rise == 0. ? P.Y : P.Z));
        }
        const int32 A = First + 2*Side;
        const int32 B = First + 2*((Side+1) % Sides);
        Mesh.Indices.Append({A,B+1,B, A,A+1,B+1});
    }
}

void AddTurnedCap(FMesh& Mesh, FVector Center, double Radius, int32 Sides, FLinearColor Surface, bool bTop)
{
    const FVector Normal = bTop ? FVector::UpVector : -FVector::UpVector;
    const int32 First = Mesh.Positions.Num();
    for (int32 Side = 0; Side <= Sides; ++Side)
    {
        const FVector P = Side == Sides ? Center : Center + RingDirection(Side,Sides)*Radius;
        Mesh.Positions.Add(P);
        Mesh.Normals.Add(Normal);
        Mesh.Colors.Add(Surface);
        Mesh.UVs.Add(FVector2D(P.X,P.Y));
        if (Side < Sides)
        {
            const int32 A = First + Side;
            const int32 B = First + (Side+1)%Sides;
            Mesh.Indices.Append({First+Sides, bTop ? B : A, bTop ? A : B});
        }
    }
}

void AddRoundMount(FMesh& Mesh, FVector Center, double Radius, double Height, int32 Sides, FLinearColor Surface)
{
    const FVector Half = FVector::UpVector*(Height*.5);
    AddTurnedBand(Mesh,Center-Half,{Radius,0.},{Radius,Height},Sides,Surface);
    AddTurnedCap(Mesh,Center+Half,Radius,Sides,Surface,true);
    AddTurnedCap(Mesh,Center-Half,Radius,Sides,Surface,false);
}

void AddOpenPipe(FMesh& Mesh, FVector Base, double Radius, double Height, double CollarHeight)
{
    constexpr int32 Sides = 16;
    constexpr double Bevel = .42;
    const double Bore = Radius*.76;
    const FTurnedRing Profile[] = {{Radius,0.}, {Radius,Height-CollarHeight},
        {Radius+1.,Height-Bevel}, {Radius+1.-Bevel,Height}, {Bore+Bevel,Height},
        {Bore,Height-Bevel}, {Bore,Height-9.}};
    for (int32 Band = 0; Band+1 < UE_ARRAY_COUNT(Profile); ++Band)
    {
        AddTurnedBand(Mesh,Base,Profile[Band],Profile[Band+1],Sides,Band == 5 ? Iron : Brass);
    }
    AddTurnedCap(Mesh,Base+FVector::UpVector*(Height-9.),Bore,Sides,DarkStone,true);
}

void AddChoirMask(FMesh& Mesh, int32 Slot, int32 SlotCount, FRandomStream& Wear)
{
    const FTransform Pose = ChoirMaskTransform(Slot, SlotCount);
    AddRoundMount(Mesh, {Pose.GetLocation().X, -56, 44}, 16, 16, 16, Iron);
    const auto Point = [&Pose](FVector Local) { return Pose.TransformPosition(Local); };
    const auto Direction = [&Pose](FVector Local) { return Pose.TransformVectorNoScale(Local); };
    const FLinearColor Limestone = Stone * FLinearColor(Wear.FRandRange(.94f, 1.1f), .93f, .87f, 1.f);
    const FLinearColor Hair(.076f, .061f, .055f, .05f);
    const FLinearColor Lock(.14f, .107f, .084f, .05f);
    // Flat planes across the eyes and mouth keep the moving inlays flush with the carving.
    const FVector2D Outline[] = {{-17,15},{17,15},{25,7},{25,-8},{17,-15},{-17,-15},{-25,-8},{-25,7}};
    struct FRing { double Z, Scale; FLinearColor Finish; };
    const FRing Profile[] = {
        {-34, .54, Stone}, {-27, .79, Limestone}, {-12, 1., Limestone}, {15, 1., Hair},
        {18, 1.06, Brass}, {21, 1.06, Hair}, {28, 1.06, Lock}, {35, .63, Hair}};
    for (int32 Edge = 0; Edge < UE_ARRAY_COUNT(Outline); ++Edge)
    {
        const FVector2D A = Outline[Edge], B = Outline[(Edge + 1) % UE_ARRAY_COUNT(Outline)];
        const auto Vertex = [&](FVector2D XY, const FRing& Ring) { return Point(FVector(XY * Ring.Scale, Ring.Z)); };
        const FVector Outward = Direction(FVector(A+B, 0));
        for (int32 Ring = 1; Ring < UE_ARRAY_COUNT(Profile); ++Ring)
        {
            const FRing& Low = Profile[Ring-1];
            const FRing& High = Profile[Ring];
            Mesh.Triangle(Vertex(A,Low), Vertex(B,Low), Vertex(B,High), Outward, Low.Finish);
            Mesh.Triangle(Vertex(A,Low), Vertex(B,High), Vertex(A,High), Outward, Low.Finish);
        }
        for (const int32 Cap : {0, int32(UE_ARRAY_COUNT(Profile))-1})
        {
            Mesh.Triangle(Point({0,0,Profile[Cap].Z}), Vertex(A,Profile[Cap]), Vertex(B,Profile[Cap]),
                Direction({0,0,Profile[Cap].Z}), Cap == 0 ? Stone : Hair);
        }
    }

    // Sweep a tapered crest over the face. Both roots tuck into the stone, leaving a sharp carved ridge.
    const auto Carve = [&](FVector A, FVector Control, FVector B, double HalfWidth, double Depth, FLinearColor Surface)
    {
        const auto Section = [&](double T, double Side)
        {
            const FVector Tangent = FMath::Lerp(Control-A, B-Control, T);
            const FVector Across = FVector(-Tangent.Z, 0, Tangent.X).GetSafeNormal();
            const FVector Spine = FMath::Lerp(FMath::Lerp(A,Control,T), FMath::Lerp(Control,B,T), T);
            const double Taper = .2 + 3.2*T*(1.-T);
            return Point(Spine + Across*(Side*HalfWidth*Taper) + FVector(0,Side == 0 ? Depth*Taper : -2.,0));
        };
        for (int32 Segment = 0; Segment < 3; ++Segment)
        {
            const double T = Segment/3.;
            const double Next = (Segment+1)/3.;
            const FVector P = Section(T,0), Q = Section(Next,0);
            for (double Side : {-1.,1.})
            {
                const FVector L = Section(T,Side), R = Section(Next,Side);
                Mesh.Triangle(P,Q,R,Direction(FVector::RightVector),Surface);
                Mesh.Triangle(P,R,L,Direction(FVector::RightVector),Surface);
            }
        }
    };
    const FLinearColor Shadow(.084f,.051f,.042f,.05f);
    for (double S : {-1.,1.})
    {
        Carve({S*2,15,8}, {S*11,18,17}, {S*21,10,7}, 4.5, 5, Shadow);
        Carve({S*2,16,10}, {S*11,19,18}, {S*21,11,8}, 3.3, 5, Limestone);
        Carve({S*5,15,4}, {S*11,18,10}, {S*18,14,4}, 2, 2.8, Stone);
        Carve({S*5,15,3}, {S*11,17,-2}, {S*18,14,4}, 1.7, 2.1, Limestone);
        Carve({S*7,15,-5}, {S*15,18,0}, {S*21,10,-10}, 4, 3, Limestone);
        Carve({S*19,11,-4}, {S*19,14,-15}, {S*7,10,-27}, 4.2, 4, Stone);
        Carve({S*2,15,-3}, {S*6,20,-7}, {S*7,15,-5}, 2.2, 2, Shadow);
        const double CrestHeight = Wear.FRandRange(34.f,37.f);
        Carve({S*1,14,30}, {S*20,20,CrestHeight}, {S*25,6,16}, 6, 6, Hair);
        Carve({S*2,16,22}, {S*18,21,30}, {S*25,8,13}, 4.3, 4, Lock);
        Carve({S*21,10,20}, {S*30,14,7}, {S*22,8,-11}, 5, 5, Hair);
        Carve({S*19,12,17}, {S*25,17,5}, {S*20,11,-5}, 3, 3, Brass);
    }
    Carve({0,15,13}, {0,20,3}, {0,18,-7}, 4.4, 7, Limestone);
    Carve({-6,15,-6}, {0,27,-2}, {6,15,-6}, 4, 4, Limestone);
    Carve({-9,15,-17}, {0,21,-6}, {9,15,-17}, 3.4, 3, Shadow);
    Carve({-9,15,-17}, {0,20,-29}, {9,15,-17}, 3.9, 3.5, Stone);
    Carve({-8,11,-24}, {0,17,-29}, {8,11,-24}, 4, 4, Limestone);
    Mesh.Box(Point({0,18,21}), FVector(9,5,9)*Pose.GetScale3D().X, Brass, 1.,
        (Pose.GetRotation()*FRotator(45,0,0).Quaternion()).Rotator());
}

void AddOrganBank(FMesh& Mesh, double CenterX, double WidthCm, int32 PipeCount, FRandomStream& Wear)
{
    Mesh.Box({CenterX, -33.5, 6}, {WidthCm, 153, 12}, DarkStone, 3);
    Mesh.Box({CenterX, -33.5, 22}, {WidthCm - 6, 147, 22}, Stone, 3);
    Mesh.Box({CenterX, -33.5, 34}, {WidthCm, 153, 8}, Stone, 2);
    Mesh.Box({CenterX, -4, 39}, {WidthCm - 6, 68, 3}, Iron, 0.6);
    Mesh.Box({CenterX, 40, 24}, {WidthCm - 16, 3, 5}, Iron, 0.8);
    Mesh.Box({CenterX, 42, 24}, {WidthCm - 20, 2, 2}, Brass, 0.5);

    const double PipeY = -96.;
    const double Pitch = (WidthCm - 12) / PipeCount;
    const double Radius = Pitch * 0.38;
    const int32 Middle = PipeCount / 2;
    for (int32 Index = 0; Index < PipeCount; ++Index)
    {
        const double X = CenterX + (Index - Middle) * Pitch;
        const double Height = 68 + (Middle - FMath::Abs(Index - Middle)) * 14;
        const double CollarHeight = Wear.FRandRange(3.0f, 5.0f);
        AddOpenPipe(Mesh, {X, PipeY, 38}, Radius, Height, CollarHeight);
    }
}
}

FVector MusicalHintAnchorCm(int32 SlotCount)
{
    const double BankWidth = (SlotCount == 2 ? 1 : 2)*MusicalSlotPitchCm + MusicalTileWidthCm + 14.;
    const double RightBankCenter = SlotCount == 6 ? (3*MusicalSlotPitchCm + MusicalPhraseGapCm)*.5 : 0.;
    return FVector(RightBankCenter + BankWidth*.5 + 23., 5., 0.);
}

FTransform ChoirMaskTransform(int32 Slot, int32 SlotCount)
{
    const double Offset = SlotCount == 2 ? Slot - .5 : Slot % 3 - 1.;
    const double Bank = SlotCount == 6 ? (Slot < 3 ? -1. : 1.) * (3*MusicalSlotPitchCm + MusicalPhraseGapCm)*.5 : 0.;
    const double Scale = SlotCount == 2 ? .93 : (Offset == 0. ? 1. : .84);
    return FTransform(FRotator(0, Offset*7., -25.), FVector(Bank + Offset*56., -61, 35.+42.*Scale), FVector(Scale));
}

FMesh BuildMusicalPlateBase(uint32 Seed)
{
    FMesh Mesh;
    AddRoundMount(Mesh, {0, 0, 1}, 82, 4, 32, DarkStone);
    AddRoundMount(Mesh, {0, 0, 4}, 77, 3, 32, Iron);
    FRandomStream Wear(static_cast<int32>(Seed));
    const double TabWidth = Wear.FRandRange(10.0f, 17.0f);
    for (int32 Side = 0; Side < 4; ++Side)
    {
        const FRotator Rotation(0, Side * 90.0, 0);
        Mesh.Box(Rotation.RotateVector({76, 0, 4}), {8, TabWidth, 4}, Stone, 1, Rotation);
    }
    return Mesh;
}

FMesh BuildMusicalPlateFace(uint32 Seed, bool bStudded)
{
    FMesh Mesh;
    FRandomStream Wear(static_cast<int32>(Seed));
    // Clip the square inside the existing circular foot test. A chipped bevel never reaches the inlay.
    const FVector2D Corners[] = {{71, -40}, {71, 40}, {40, 71}, {-40, 71},
        {-71, 40}, {-71, -40}, {-40, -71}, {40, -71}};
    struct FProfilePoint
    {
        FVector2D Position;
        double ChipDepthCm;
    };
    TArray<FProfilePoint, TInlineAllocator<20>> Outline;
    for (int32 Edge = 0; Edge < UE_ARRAY_COUNT(Corners); ++Edge)
    {
        const FVector2D Start = Corners[Edge];
        const FVector2D Delta = Corners[(Edge + 1) % UE_ARRAY_COUNT(Corners)] - Start;
        Outline.Add({Start, 0});
        if (Edge % 2 == 0)
        {
            const double Along = Wear.FRandRange(0.20f, 0.80f);
            Outline.Add({Start + Delta * (Along - 0.07), 0});
            Outline.Add({Start + Delta * Along, Wear.FRandRange(1.0f, 3.0f)});
            Outline.Add({Start + Delta * (Along + 0.07), 0});
        }
    }
    const auto RingPoint = [](const FProfilePoint& Point, double Inset, double Z)
    {
        return FVector(Point.Position * ((71 - Inset) / 71), Z);
    };
    for (int32 Index = 0; Index < Outline.Num(); ++Index)
    {
        const FProfilePoint& A = Outline[Index];
        const FProfilePoint& B = Outline[(Index + 1) % Outline.Num()];
        const auto Strip = [&Mesh](FVector Start, FVector End, FVector NextEnd, FVector NextStart, FLinearColor Surface)
        {
            Mesh.Triangle(Start, End, NextEnd, ((End - Start) ^ (NextEnd - Start)).GetSafeNormal(), Surface);
            Mesh.Triangle(Start, NextEnd, NextStart, ((NextEnd - Start) ^ (NextStart - Start)).GetSafeNormal(), Surface);
        };
        const FVector LowA = RingPoint(A, 0, -2);
        const FVector LowB = RingPoint(B, 0, -2);
        const FVector LipA = RingPoint(A, 3 + A.ChipDepthCm, 13);
        const FVector LipB = RingPoint(B, 3 + B.ChipDepthCm, 13);
        Mesh.Triangle({0, 0, -2}, LowB, LowA, -FVector::UpVector, Iron);
        Strip(LowA, LowB, RingPoint(B, 0, 10), RingPoint(A, 0, 10), Stone);
        Strip(RingPoint(A, 0, 10), RingPoint(B, 0, 10), LipB, LipA, Stone);
        Strip(LipA, LipB, RingPoint(B, 7, 13), RingPoint(A, 7, 13), Stone);
        Strip(RingPoint(A, 7, 13), RingPoint(B, 7, 13), RingPoint(B, 10, 13), RingPoint(A, 10, 13), Brass);
        Strip(RingPoint(A, 10, 13), RingPoint(B, 10, 13), RingPoint(B, 12, 12), RingPoint(A, 12, 12), Iron);
        Mesh.Triangle({0, 0, 12}, RingPoint(A, 12, 12), RingPoint(B, 12, 12), FVector::UpVector, DarkStone);
    }
    if (bStudded)
    {
        const double Radius = Wear.FRandRange(3.2f, 4.5f);
        for (double X : {-52.0, 52.0})
        {
            for (double Y : {-33.0, 33.0})
            {
                AddRoundMount(Mesh, {X, Y, 12.5}, Radius, 2.5, 16, Brass);
            }
        }
    }
    return Mesh;
}

FMesh BuildMusicalOrganBank(uint32 Seed, int32 SlotCount, int32 FirstPhraseLength, int32 BankIndex)
{
    FMesh Mesh;
    const bool bPair = SlotCount == 2 && (FirstPhraseLength == 2 || FirstPhraseLength == 0);
    if (BankIndex < 0 || BankIndex > (SlotCount == 6 ? 1 : 0)
        || (!bPair && !((SlotCount == 3 || SlotCount == 6) && FirstPhraseLength == 3)))
    {
        return Mesh;
    }

    const double Width = (bPair ? 1 : 2)*MusicalSlotPitchCm + MusicalTileWidthCm + 14.;
    const double BankOffset = (3*MusicalSlotPitchCm + MusicalPhraseGapCm)*.5;
    const int32 PipeCount = bPair ? 7 : (SlotCount == 6 ? 9 : 11);
    const double CenterX = SlotCount == 6 ? (BankIndex == 0 ? -BankOffset : BankOffset) : 0.;
    const int32 FirstSlot = BankIndex*3;
    const int32 EndSlot = FMath::Min(FirstSlot+3, SlotCount);
    // Keep the two halves independently reproducible, whatever order the caller builds them in.
    FRandomStream PipeWear(static_cast<int32>(Seed ^ (BankIndex*0x3a6e719b)));
    AddOrganBank(Mesh, CenterX, Width, PipeCount, PipeWear);
    for (int32 Slot = FirstSlot; Slot < EndSlot; ++Slot)
    {
        FRandomStream FaceWear(static_cast<int32>(HashCombineFast(Seed, Slot)));
        AddChoirMask(Mesh, Slot, SlotCount, FaceWear);
    }
    if (EndSlot == SlotCount)
    {
        const FVector Pedestal = MusicalHintAnchorCm(SlotCount);
        Mesh.Box(Pedestal + FVector(-12,0,9), {38,41,18}, DarkStone, 3);
        AddRoundMount(Mesh, Pedestal + FVector(0,0,4), 25., 8., 20, Stone);
        AddRoundMount(Mesh, Pedestal + FVector(0,0,19), 21., 24., 20, Stone);
        AddRoundMount(Mesh, Pedestal + FVector(0,0,31), 25., 5., 20, Brass);
        AddRoundMount(Mesh, Pedestal + FVector(0,0,34), 22., 2., 20, DarkStone);
    }
    return Mesh;
}
}
