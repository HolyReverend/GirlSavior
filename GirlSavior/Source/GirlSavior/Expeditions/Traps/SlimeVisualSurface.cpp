#include "Expeditions/Traps/SlimeVisualSurface.h"

#include "Expeditions/Traps/GirlSaviorSlimeGeometry.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::SlimeArt
{
namespace
{
constexpr float BurstAt=.74f;
constexpr float WakeSeconds=.86f;
constexpr float DragSpacingCm=48.f;

void AddQuad(TArray<int32>& Indices,int32 InnerA,int32 OuterA,int32 OuterB,int32 InnerB)
{
    Indices.Append({InnerA,OuterB,OuterA,InnerA,InnerB,OuterB});
}

double RestHeight(FVector2D P,float Phase)
{
    return 11.6+1.35*FMath::Sin(.028*P.X+.012*P.Y+Phase)*FMath::Cos(.033*P.Y)
        +.72*FMath::Cos(.058*P.X-.043*P.Y+Phase);
}
}

void FLiquidSurface::Build(const FGirlSaviorSlimeGeometry& G,int32 Seed)
{
    FRandomStream Stream(Seed^0x311a);
    Phase=Stream.FRandRange(0.f,6.f);
    const double OuterRadius[]={.884,.908,.934,.966,1.};
    const double OuterHeight[]={12.6,17.1,20.5,11.8,1.1};
    const FLinearColor Tints[]={
        {.21f,.18f,.04f,.8f},{.32f,.26f,.055f,.8f},{.59f,.42f,.10f,.8f},
        {.46f,.34f,.086f,.8f},{.21f,.164f,.042f,.8f}};
    Body.Positions.Add(FVector(0,0,RestHeight(FVector2D::ZeroVector,Phase)));
    Body.Colors.Add({.16f,.147f,.04f,.8f});
    Body.UVs.Add(FVector2D::ZeroVector);
    for (int32 Ring=0; Ring<Rings; ++Ring)
    {
        const int32 Outer=Ring-(Rings-5);
        const double Scale=Outer<0 ? .86*(Ring+1)/(Rings-5) : OuterRadius[Outer];
        for (const FVector2D& Edge : G.Boundary)
        {
            const FVector2D P=Edge*Scale;
            const double Height=Outer<0 ? RestHeight(P,Phase) : OuterHeight[Outer]
                +(Ring==Rings-1 ? 0. : 1.45*FMath::Sin(P.X*.039+P.Y*.031+Phase));
            Body.Positions.Add(FVector(P,Height));
            Body.UVs.Add(P);
            Body.Colors.Add(Outer<0 ? FLinearColor(.16f,.147f,.04f,.8f) : Tints[Outer]);
        }
    }
    for (int32 I=0; I<Sectors; ++I)
    {
        const int32 Next=(I+1)%Sectors;
        Body.Indices.Append({0,1+Next,1+I});
        for (int32 Ring=1; Ring<Rings; ++Ring)
        {
            const int32 A=1+Ring*Sectors+I, B=1+Ring*Sectors+Next;
            AddQuad(Body.Indices,A-Sectors,A,B,B-Sectors);
        }
    }
    Rest=Body.Positions;
    SurfaceColors.Reserve(Rest.Num());
    for (const FLinearColor& Tint : Body.Colors) { SurfaceColors.Add(Tint.ToFColor(false)); }
    Body.Normals.SetNumUninitialized(Rest.Num());
    ShapeSurface();

    // Independent clocks and fixed anchors keep the foam reproducible after restore.
    Bubbles.Reserve(BubbleCount);
    for (int32 I=0; I<BubbleCount; ++I)
    {
        int32 Anchor=0;
        double BestSpacing=-1;
        for (int32 Attempt=0; Attempt<18; ++Attempt)
        {
            const int32 Candidate=1+Stream.RandRange(4,17)*Sectors+Stream.RandRange(0,Sectors-1);
            const FVector P=Rest[Candidate];
            double Spacing=FVector::Dist2D(P,FVector(G.Middle,0))-55;
            if (G.ColumnHalfWidth>0)
            {
                Spacing=FMath::Min(Spacing,FVector::Dist2D(P,FVector(G.ColumnCenter,0))-G.ColumnHalfWidth*1.5);
            }
            for (const auto& Other : Bubbles)
            {
                Spacing=FMath::Min(Spacing,FVector::Dist2D(P,Rest[Other.Anchor]));
            }
            for (int32 J=0; J<Sectors; ++J)
            {
                Spacing=FMath::Min(Spacing,FMath::PointDistToSegment(P,FVector(G.Boundary[J],P.Z),
                    FVector(G.Boundary[(J+1)%Sectors],P.Z)));
            }
            if (Spacing>BestSpacing) { BestSpacing=Spacing; Anchor=Candidate; }
        }
        FBubble& Bubble=Bubbles.AddDefaulted_GetRef();
        Bubble.Anchor=Anchor;
        Bubble.Period=Stream.FRandRange(4.3f,8.5f);
        Bubble.Age=Bubble.Period*(I+.23f)/BubbleCount;
        Bubble.Radius=FMath::Clamp(float(BestSpacing*.32),2.f,Stream.FRandRange(10.f,21.f));
        const int32 Base=I*BubbleVertices;
        for (int32 J=0; J<BubbleSides; ++J)
        {
            const int32 A=Base+1+J, B=Base+1+(J+1)%BubbleSides;
            Foam.Indices.Append({Base,B,A});
            for (int32 Band=1; Band<BubbleBands; ++Band)
            {
                const int32 C=A+Band*BubbleSides, D=B+Band*BubbleSides;
                AddQuad(Foam.Indices,C-BubbleSides,C,D,D-BubbleSides);
            }
            const int32 InnerA=A+BubbleBands*BubbleSides, InnerB=B+BubbleBands*BubbleSides;
            AddQuad(Foam.Indices,InnerA,InnerA+BubbleSides,InnerB+BubbleSides,InnerB);
        }
    }
    Foam.Positions.SetNumUninitialized(BubbleVertices*BubbleCount);
    Foam.Normals.SetNumUninitialized(Foam.Positions.Num());
    ShapeBubbles();
    for (int32 I=0; I<Foam.Positions.Num(); ++I)
    {
        const int32 Offset=I%BubbleVertices;
        const int32 Band=Offset==0 ? -1 : (Offset-1)/BubbleSides;
        Foam.UVs.Add(FVector2D(Foam.Positions[I]));
        Foam.Colors.Add(Band>=BubbleBands ? FLinearColor(.72f,.55f,.15f,.8f) :
            Band==3 ? FLinearColor(.57f,.44f,.13f,.8f) : FLinearColor(.25f,.215f,.052f,.8f));
    }
}

void FLiquidSurface::Step(int32 Slot,FVector Foot,bool bWet)
{
    FPressure& Pressure=Feet[Slot];
    const FVector2D Point(Foot);
    if (bWet!=Pressure.bActive || (bWet && FVector2D::Distance(Point,Pressure.LastWave)>DragSpacingCm))
    {
        FWave& Wake=Waves[NextWave];
        NextWave=(NextWave+1)%UE_ARRAY_COUNT(Waves);
        Wake.Center=Pressure.bActive ? Pressure.LastWave : Point;
        Wake.Strength=bWet ? 1.f : 1.28f;
        Wake.Age=0;
        Pressure.LastWave=Point;
    }
    if (bWet) { Pressure.Center=Point; }
    Pressure.bActive=bWet;
}

void FLiquidSurface::Advance(float DeltaTime,TArray<FVector,TInlineAllocator<BubbleCount>>& Bursts)
{
    Time+=DeltaTime;
    for (auto& Foot : Feet)
    {
        Foot.Weight=FMath::FInterpConstantTo(Foot.Weight,Foot.bActive ? 1.f : 0.f,DeltaTime,Foot.bActive ? 8.f : 3.8f);
    }
    for (auto& Wave : Waves) { Wave.Age+=DeltaTime; }
    ShapeSurface();
    for (auto& Bubble : Bubbles)
    {
        const float Pop=Bubble.Period*BurstAt;
        const bool bWasInflating=Bubble.Age<Pop;
        Bubble.Age+=DeltaTime;
        if (bWasInflating && Bubble.Age>=Pop) { Bursts.Add(Body.Positions[Bubble.Anchor]); }
        Bubble.Age=FMath::Fmod(Bubble.Age,Bubble.Period);
    }
    ShapeBubbles();
}


void FLiquidSurface::ShapeSurface()
{
    for (int32 I=0; I<RimStart; ++I)
    {
        const FVector2D P=Body.UVs[I];
        const float RimWeight=FMath::Clamp(float(RimStart-I)/(Sectors*3.f),0.f,1.f);
        double Height=.86*FMath::Sin(.028*P.X+.035*P.Y+Time*1.35+Phase)
            +.64*FMath::Cos(.036*P.X-.017*P.Y-Time*1.08);
        double Pressure=0., Crest=0., Trough=0.;
        for (const FPressure& Foot : Feet)
        {
            if (Foot.Weight<=0) { continue; }
            const double Squared=(P-Foot.Center).SizeSquared();
            if (Squared>32400.) { continue; }
            const double Distance=FMath::Sqrt(Squared);
            const double Pulse=FMath::Sin(Time*4.3+Phase+Foot.Center.X*.008);
            const double Ridge=FMath::Max(0.,1.-FMath::Square((Distance-69.-Pulse*5.)/33.));
            Pressure=FMath::Max(Pressure,Foot.Weight*(1.-Distance/(167.+Pulse*11.)));
            Crest=FMath::Max(Crest,Foot.Weight*Ridge*Ridge*.68);
            Height+=Foot.Weight*(6.1*Ridge*Ridge-7.7*(1.-FMath::SmoothStep(18.,62.,Distance)));
        }
        for (const FWave& Wave : Waves)
        {
            if (Wave.Age>=WakeSeconds) { continue; }
            const double Squared=(P-Wave.Center).SizeSquared();
            if (Squared>44100.) { continue; }
            const double Progress=Wave.Age/WakeSeconds;
            const double Offset=FMath::Sqrt(Squared)-42.-Progress*128.;
            const double Amplitude=Wave.Strength*(1.-Progress)*FMath::SmoothStep(0.,.11,Progress);
            const double Front=Amplitude*FMath::Square(FMath::Max(0.,1.-FMath::Square(Offset/34.)));
            const double Hollow=Amplitude*FMath::Square(FMath::Max(0.,1.-FMath::Square((Offset+36.)/27.)));
            Crest=FMath::Max(Crest,Front);
            Trough=FMath::Max(Trough,Hollow);
            Height+=4.4*Front-2.7*Hollow;
        }
        // Keep all wet pixels inside the reserved material range. Alpha travels with pressure,
        // while the lighter crest and darker wake can outlast the foot that displaced them.
        const FLinearColor& Base=Body.Colors[I];
        const float Shade=1.f-float(FMath::Min(.68,Trough*.68))*RimWeight;
        const float FoamTint=float(FMath::Min(1.,Crest))*RimWeight;
        const FLinearColor Tint(Base.R*Shade+.36f*FoamTint,Base.G*Shade+.234f*FoamTint,
            Base.B*Shade+.063f*FoamTint,.8f);
        SurfaceColors[I]=Tint.ToFColor(false);
        SurfaceColors[I].A=uint8(204+FMath::RoundToInt(23.*Pressure*RimWeight));
        Body.Positions[I].Z=Rest[I].Z+RimWeight*FMath::Clamp(Height,-7.8,6.6);
    }
    // Shared vertices carry the changing horizontal slopes all the way to the Torch specular response.
    for (auto& N : Body.Normals) { N=FVector::ZeroVector; }
    for (int32 I=0; I<Body.Indices.Num(); I+=3)
    {
        const int32 A=Body.Indices[I], B=Body.Indices[I+1], C=Body.Indices[I+2];
        const FVector Face=((Body.Positions[C]-Body.Positions[A])^(Body.Positions[B]-Body.Positions[A])).GetSafeNormal();
        Body.Normals[A]+=Face;
        Body.Normals[B]+=Face;
        Body.Normals[C]+=Face;
    }
    for (auto& N : Body.Normals) { N.Normalize(); }
}

void FLiquidSurface::ShapeBubbles()
{
    for (int32 I=0; I<Bubbles.Num(); ++I)
    {
        const FBubble& Bubble=Bubbles[I];
        const FVector Center=Body.Positions[Bubble.Anchor];
        const double Seconds=Bubble.Age-Bubble.Period*BurstAt;
        const double Inflate=FMath::SmoothStep(.04,.74,double(Bubble.Age/Bubble.Period));
        const double Break=FMath::SmoothStep(0.,.108,Seconds);
        const double Radius=Bubble.Radius*(.1+.9*Inflate)*(1.+Break*.18);
        const double Lift=Radius*(.47+.48*Inflate)*(1.-Break);
        const double BaseZ=-2.2-15.*Break;
        const int32 Base=I*BubbleVertices;
        Foam.Positions[Base]=Center+FVector(0,0,BaseZ+Lift);
        Foam.Normals[Base]=FVector::UpVector;
        const double Ripple=FMath::Clamp(Seconds/.71,0.,1.);
        const double Width=2.7-2.55*Ripple;
        const double RingRadius=Bubble.Radius*(1.+1.8*Ripple);
        const double RingZ=Seconds<0 ? -16. : 3.2-18.*FMath::SmoothStep(.48,1.,Ripple);
        for (int32 Side=0; Side<BubbleSides; ++Side)
        {
            const double Angle=UE_TWO_PI*Side/BubbleSides;
            const FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0);
            for (int32 Band=0; Band<BubbleBands; ++Band)
            {
                const double Theta=UE_DOUBLE_PI*.5*(Band+1)/BubbleBands;
                const int32 Index=Base+1+Side+Band*BubbleSides;
                const FVector Direction=Out*FMath::Sin(Theta);
                Foam.Positions[Index]=Center+Direction*Radius+FVector(0,0,BaseZ+Lift*FMath::Cos(Theta));
                Foam.Normals[Index]=(Direction+FVector::UpVector*FMath::Cos(Theta)).GetSafeNormal();
            }
            const int32 Ring=Base+1+Side+BubbleBands*BubbleSides;
            Foam.Positions[Ring]=Center+Out*(RingRadius-Width)+FVector(0,0,RingZ);
            Foam.Positions[Ring+BubbleSides]=Center+Out*RingRadius+FVector(0,0,RingZ-.62);
            Foam.Normals[Ring]=Foam.Normals[Ring+BubbleSides]=(FVector::UpVector+Out*.31).GetSafeNormal();
        }
    }
}

void FLiquidSurface::Upload(UProceduralMeshComponent& Pool,UProceduralMeshComponent& Domes) const
{
    // UVs, tangents and triangle indices remain fixed. Wet colour and pressure share one upload.
    Pool.UpdateMeshSection(0,Body.Positions,Body.Normals,{},SurfaceColors,{});
    Domes.UpdateMeshSection(0,Foam.Positions,Foam.Normals,{},{},{});
}
}
