#pragma once

namespace ClothStudy
{
struct FProp
{
    FVector Center, Size;
    FRotator Rotation;
    FLinearColor Color;
    bool Sphere;
};

inline TArray<FProp> Props(int32 Object, double /*Seconds*/)
{
    TArray<FProp> Parts;
    const FLinearColor Oak(.145f,.052f,.024f), Bronze(.46f,.218f,.055f), Ink(.035f,.023f,.033f);
    auto Add = [&](FVector Center, FVector Size, FLinearColor Color, bool Sphere=false, double Roll=0.)
    {
        Parts.Add(FProp{Center,Size,FRotator(0.,0.,Roll),Color,Sphere});
    };
    auto Post = [&](double X, double Y, double H, double W)
    {
        Add({X,Y,H*.5},{W,W,H},Oak);
        Add({X,Y,5},{W+7,W+7,10},Ink);
        for (double Z : {11.,H-10.,H-5.})
            Add({X,Y,Z},{W+2,W+2,2.4},Bronze);
        Add({X,Y,H+2},{W+3,W+3,4},Ink);
        Add({X,Y,H+6},{W,W,W*1.25},Bronze,true);
    };
    if (Object==0)
    {
        for (double Y : {-149.,149.}) Post(0,Y,204,12);
        Add({0,0,202},{19,325,15},Oak);
        for (double Z : {195.,209.}) Add({0,0,Z},{21,328,2},Bronze);
        Add({12,0,202},{5,20,20},Bronze,false,45);
        Add({15,0,202},{4,13,13},Ink,false,45);
        Add({18,0,202},{5,7,11},Bronze,true);
    }
    else if (Object==1)
    {
        for (double X : {-80.,80.})
            for (double Y : {-118.,118.}) Post(X,Y,182.-X*.2,9);
        Add({0,0,9},{169,242,14},Oak);
        Add({0,0,16},{171,244,3},Bronze);
        Add({0,0,20},{158,226,6},Ink);
        for (double Y : {-74.,74.}) Add({-49,Y,27},{47,58,14},Oak,true);
    }
    else if (Object==2)
    {
        Post(0,-96,227,6);
        for (double Z : {106.,208.}) Add({0,-94,Z},{10,11,5},Bronze,true);
        Add({0,-96,4},{44,44,8},Ink);
        Add({0,-96,9},{31,31,3},Bronze);
    }
    else if (Object==3)
    {
        Add({0,0,82},{92,152,8},Oak);
        for (double X : {-36.,36.})
            for (double Y : {-65.,65.})
            {
                Add({X,Y,40},{10,10,80},Oak);
                Add({X,Y,6},{14,14,12},Ink);
                for (double Z : {13.,35.}) Add({X,Y,Z},{12,12,3},Bronze);
                Add({X,Y,42},{17,17,18},Oak,true);
            }
    }
    else
    {
        Add({0,0,4},{59,59,8},Ink,true);
        Add({0,0,8},{42,42,6},Bronze,true);
        Add({0,0,54},{7,7,95},Oak);
        Add({0,0,106},{31,47,37},Ink,true);
        Add({0,0,133},{35,54,60},Ink,true);
        Add({0,0,150},{31,81,28},Oak,true);
        Add({0,0,162},{19,21,18},Ink,true);
        Add({0,0,171},{22,24,5},Bronze,true);
        Add({0,0,177},{10,10,12},Oak,true);
        for (double Y : {-28.,28.}) Add({15,Y,154},{13,10,10},Bronze,true);
    }
    return Parts;
}

struct FCloth
{
    TArray<FVector> P,N;
    TArray<int32> I;
    TArray<FVector2D> UV;
    TArray<FLinearColor> C;
    TArray<FProcMeshTangent> T;

    int32 Kind=0, Mode=0, Width=0, Height=0, Panels=0;
    static constexpr int32 Skip=4;
    struct FNode
    {
        FVector Position, Previous, Guide;
        double Mobility;
    };
    TArray<FNode> Nodes;
    double Spring=0., Speed=0.;

    FVector Sample(double U, double V, double Side, double Phase, double& Freedom, double& Ridge) const
    {
        const double Y=2.*U-1., X=2.*V-1.;
        const bool Rich=Mode!=0;
        const double Wind=FMath::Sin(Phase*2.-U*6.+V*3.);
        const double Gust=FMath::Sin(Phase-V*3.1);
        const double Lag=Mode==4 ? Spring-FMath::Sin(Phase) : 0.;
        Freedom=V;
        Ridge=0.;
        switch (Kind)
        {
        case 0:
        {
            const double Draw=FMath::SmoothStep(.12*V,.88+.12*V,.5-.5*FMath::Cos(Phase));
            const double Tie=Rich ? FMath::SmoothStep(0.,.57,V)-.28*FMath::SmoothStep(.65,1.,V) : 0.;
            const double Inner=-1.+Draw*(78.+42.*Tie)+Lag*V*8.;
            const double Belly=4.*U*(1.-U);
            const double Wave=UE_DOUBLE_TWO_PI*(5.*U+Belly*(Rich ? -.65*V*V+.15*Wind*V : -.24*V)
                +.056*FMath::Sin(16.*U+Side));
            Ridge=FMath::Cos(Wave);
            const double Lift=Draw*(1.-Draw)*4.;
            const double Fold=(Rich ? 6.7 : 4.8)*(1.-.56*Draw);
            return {Side*2.*(1.-U)+Fold*(Ridge+.12*FMath::Cos(2.*Wave))
                +V*(Rich ? 6.*Wind*V+11.*Lift*Belly : 0.),
                Side*FMath::Lerp(Inner,140.+2.*V,U),
                199.-186.*V+V*V*(2.*Ridge+Lift*6.+(Rich ? 7.*Draw*(1.-U)+2.*Gust : 0.))};
        }
        case 1:
        {
            const double Span=1.-Y*Y, Depth=1.-X*X;
            Freedom=1.-Y*Y*X*X;
            Ridge=FMath::Cos(17.*Y+3.*X+Wind)*Depth;
            return {80.*X+(Rich ? 5.*X*Span*Gust : 0.),118.*Y-5.*Y*Depth,
                182.-16.*X-24.*Span-10.*Depth+Freedom*(Rich ? 9.*Wind+5.*Lag+4.*Ridge : 4.*Gust)};
        }
        case 2:
        {
            Freedom=U;
            const double Wave=Phase*2.-8.*U+X*(Rich ? .85+.7*Gust : .25);
            Ridge=FMath::Sin(Wave);
            const double Fly=U*U;
            return {U*(18.*Ridge+(Rich ? 9.*Gust+6.*FMath::Sin(2.*Wave+Phase)+11.*Lag : 0.)),
                -93.+185.*U-(Rich ? Fly*(10.+7.*Wind+5.*X*Gust) : 0.),
                208.-102.*V+U*(Rich ? -14.+13.*Gust+6.*Wind+4.*FMath::Cos(Wave) : 6.*Wind)};
        }
        case 3:
        {
            const double A=FMath::Max(0.,(FMath::Abs(X)-.6)/.4);
            const double B=FMath::Max(0.,(FMath::Abs(Y)-.68)/.32);
            const double Drop=FMath::Sqrt(A*A+B*B);
            Freedom=FMath::Min(1.,Drop);
            Ridge=FMath::Cos(19.*Y+16.*X+(Rich ? .7*Wind : 0.))*Freedom;
            const double Flare=Rich ? 8.+3.*Ridge+3.5*Wind+2.*Lag : 4.+2.*Ridge;
            return {FMath::Clamp(X/.6,-1.,1.)*48.+FMath::Sign(X)*A*(Flare+11.*B),
                FMath::Clamp(Y/.68,-1.,1.)*78.+FMath::Sign(Y)*B*(Flare+11.*A),
                87.-32.*Drop+Freedom*(Rich ? 3.*Wind+2.*Ridge : 0.)};
        }
        default:
        {
            Ridge=FMath::Cos(11.*Y+(Rich ? V*1.4*Wind+.7*Y*Y : 0.));
            const double Swing=Rich ? 22.*Gust+14.*Lag+6.*Wind : 10.*Gust;
            return {19.8-6.*Y*Y+V*(27.+(Rich ? 15.*Wind+8.*Lag : 0.))+(2.+5.*V)*Ridge,
                Y*(32.+34.*V)+V*V*Swing,158.-6.*Y*Y-134.*V+V*V*(15.*Y*Y+3.*Ridge+(Rich ? 6.*Wind : 0.))};
        }
        }
    }

    void Init(int32 Object, int32 Variant)
    {
        Kind=Object;
        Mode=Variant;
        Panels=Kind==0 ? 2 : 1;
        Width=Kind==0 ? 40 : 56;
        Height=Kind==0 ? 32 : 40;
        Spring=Speed=0.;
        Nodes.Reset();
        I.Reset();
        UV.Reset();
        for (int32 Panel=0;Panel<Panels;++Panel)
        {
            for (int32 Row=0;Row<=Height;++Row)
                for (int32 Col=0;Col<=Width;++Col)
                {
                    const int32 A=UV.Emplace(double(Col)/Width,double(Row)/Height);
                    if (Col==Width || Row==Height) continue;
                    const int32 B=A+1,D=B+Width+1,L=D-1;
                    if (Panel==0) I.Append({A,B,D,A,D,L});
                    else I.Append({A,D,B,A,L,D});
                }
        }
        P.SetNum(UV.Num());
        N.SetNum(UV.Num());
        T.SetNum(UV.Num());
        C.SetNum(UV.Num());
        Step(0.,0.);
    }

    // Длины связей следуют за выкройкой при сборке шторы. Мелкие складки остаются на плотной сетке.
    void Solve(double Phase, double Dt)
    {
        const int32 Stride=Width/Skip+1, Rows=Height/Skip+1;
        const int32 Count=Rows*Stride;
        const bool Start=Nodes.Num()==0;
        if (Start) Nodes.SetNum(Count*Panels);
        const int32 Steps=FMath::Clamp(FMath::CeilToInt(Dt*90.),1,12);
        const double H=FMath::Clamp(Dt/Steps,0.,1./90.);
        for (int32 Panel=0;Panel<Panels;++Panel)
        {
            FNode* Grid=Nodes.GetData()+Panel*Count;
            const int32 Base=Panel*(Width+1)*(Height+1);
            for (int32 J=0;J<Count;++J)
            {
                const int32 K=Base+Skip*((J/Stride)*(Width+1)+J%Stride);
                FNode& Node=Grid[J];
                Node.Guide=P[K];
                Node.Mobility=C[K].R;
                if (Start || Node.Mobility==0.) Node.Previous=Node.Position=Node.Guide;
            }
            auto Link = [&](int32 A, int32 B,double Stiffness)
            {
                FNode& Left=Grid[A];
                FNode& Right=Grid[B];
                const FVector Delta=Right.Position-Left.Position;
                const double Length=Delta.Size(), Mass=Left.Mobility+Right.Mobility;
                if (Length<.0001 || Mass<.0001) return;
                const FVector Correction=Delta*((1.-FVector::Dist(Left.Guide,Right.Guide)/Length)*Stiffness/Mass);
                Left.Position+=Left.Mobility*Correction;
                Right.Position-=Right.Mobility*Correction;
            };
            for (int32 Sub=0;Sub<Steps && H>0.;++Sub)
            {
                for (int32 J=0;J<Count;++J)
                {
                    FNode& Node=Grid[J];
                    if (Node.Mobility<=0.) continue;
                    const FVector Old=Node.Position;
                    const double Pulse=FMath::Sin(Phase*3.-4.*(J%Stride)/(Stride-1)+.26*(J/Stride));
                    const FVector Air=Kind==1 ? FVector(0.,0.,630.*Pulse) :
                        FVector(Kind==2 ? 1060.*Pulse : 380.*Pulse,Kind==4 ? 640.*Pulse : 0.,-180.);
                    Node.Position+=(Old-Node.Previous)*FMath::Exp(-5.*H)
                        +((Node.Guide-Old)*96.+Air*Node.Mobility)*(H*H);
                    Node.Previous=Old;
                }
                for (int32 Sweep=0;Sweep<4;++Sweep)
                {
                    for (int32 J=0;J<Count;++J)
                    {
                        const int32 A=Sweep%2 ? Count-1-J : J;
                        if (A%Stride) Link(A-1,A,.87);
                        if (A>=Stride) Link(A-Stride,A,.87);
                        if (A%Stride && A>=Stride)
                        {
                            Link(A-Stride-1,A,.24);
                            Link(A-Stride,A-1,.24);
                        }
                    }
                }
            }
            auto Offset = [&](int32 J) { return Grid[J].Position-Grid[J].Guide; };
            for (int32 Row=0;Row<=Height;++Row)
                for (int32 Col=0;Col<=Width;++Col)
                {
                    const int32 X=FMath::Min(Col/Skip,Stride-2),Y=FMath::Min(Row/Skip,Rows-2);
                    const int32 A=Y*Stride+X, K=Base+Row*(Width+1)+Col;
                    const double U=double(Col)/Skip-X, V=double(Row)/Skip-Y;
                    const FVector Delta=FMath::Lerp(FMath::Lerp(Offset(A),Offset(A+1),U),
                        FMath::Lerp(Offset(A+Stride),Offset(A+Stride+1),U),V);
                    const double Limit=Kind==3 ? 3. : (Kind==4 ? 26.*C[K].R : 26.);
                    P[K]+=Delta.GetClampedToMaxSize(Limit*C[K].R);
                }
        }
    }

    void Step(double Seconds, double Dt)
    {
        const double Phase=UE_DOUBLE_TWO_PI*Seconds/3.;
        if (Mode==4)
        {
            const int32 Steps=FMath::Clamp(FMath::CeilToInt(Dt*90.),1,12);
            const double H=FMath::Clamp(Dt/Steps,0.,1./90.);
            for (int32 J=0;J<Steps;++J)
            {
                Speed+=(12.*(FMath::Sin(Phase)-Spring)-3.*Speed)*H;
                Spring+=Speed*H;
            }
        }
        const int32 Stride=Width+1, Count=Stride*(Height+1);
        for (int32 K=0;K<UV.Num();++K)
        {
            const double U=UV[K].X, V=UV[K].Y;
            double Freedom,Ridge;
            P[K]=Sample(U,V,K<Count ? 1. : -1.,Phase,Freedom,Ridge);
            const double Edge=FMath::Min(FMath::Min(U,1.-U),FMath::Min(V,1.-V));
            C[K]=FLinearColor(float(Freedom),float(.75+.25*Ridge),float(1.-FMath::SmoothStep(.012,.036,Edge)),1.f);
        }
        if (Mode==5) Solve(Phase,Dt);
        for (int32 K=0;K<P.Num();++K)
        {
            const int32 Row=(K%Count)/Stride,Col=K%Stride;
            const FVector Across=P[K+(Col<Width)]-P[K-(Col>0)];
            const FVector Down=P[K+Stride*(Row<Height)]-P[K-Stride*(Row>0)];
            N[K]=((Down^Across)*(K<Count ? 1. : -1.)).GetSafeNormal();
            T[K]=FProcMeshTangent(Across.GetSafeNormal(),K<Count);
        }
    }
};
}

