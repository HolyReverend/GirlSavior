#include "Expeditions/Puzzles/Presentation/GalleryFinale.h"

#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace GirlSavior::Gallery
{
namespace Finale
{
struct FGeometry
{
    TArray<FVector> Points;
    TArray<int32> Indices;
    TArray<FVector2D> UVs;
    TArray<FColor> Colors;

    void Pair(FVector Center, FVector Across, double Channel, double V, FColor Color, bool bConnect)
    {
        const int32 Index = Points.Num();
        Points.Add(Center-Across);
        Points.Add(Center+Across);
        UVs.Emplace(Channel-1,V);
        UVs.Emplace(Channel+1,V);
        Colors.Add(Color);
        Colors.Add(Color);
        if (bConnect)
        {
            Indices.Append({Index-2,Index-1,Index, Index,Index-1,Index+1});
        }
    }

    void Star(FVector Center, double Radius, FColor Color)
    {
        const FVector Up(0,0,Radius*1.35);
        const FVector Right(0,Radius,0);
        Pair(Center-Up,Right,6,-1,Color,false);
        Pair(Center+Up,Right,6,1,Color,true);
    }

    void Arc(FVector Origin, FVector Velocity, double Fall, FColor Color, bool bBurst)
    {
        const int32 Steps = bBurst ? 3 : 8;
        for (int32 I=0; I<=Steps; ++I)
        {
            const double T = double(I)/Steps;
            const FVector Center = Origin + T*Velocity - FVector(0,0,Fall*T*T);
            const FVector Across(0,Velocity.Z-2*Fall*T,-Velocity.Y);
            Pair(Center,Across.GetSafeNormal()*(bBurst ? 4.3 : 5.4),bBurst ? 3 : 0,T,Color,I>0);
        }
    }
};

FGeometry BuildSparks(int32 Tier, FRandomStream& Stream)
{
    FGeometry Mesh;
    for (double Side : {-1.,1.})
    {
        const int32 Delay = Side<0 ? 0 : 39;
        const double Shoulder = Tier==1 ? 190. : 233.;
        const FVector Base(268,Shoulder*Side,264);
        const FVector Bloom(259,(Shoulder+73)*Side,Side<0 ? 378. : 395.);
        for (int32 I=0; I<5; ++I)
        {
            const double Spread = I-2.;
            constexpr double Runs[] = {-64.,43.,112.,166.,222.};
            constexpr double Gravity = 135.;
            const double Rise = (Bloom.Z-Base.Z)/.65+Gravity*.65-Spread*Spread*18;
            Mesh.Arc(Base,{0,Side*Runs[I],Rise},Gravity,
                FColor(255,130,23,Delay+Stream.RandRange(0,22)),false);
        }
        constexpr int32 Spokes = 18;
        for (int32 I=0; I<Spokes; ++I)
        {
            const double Angle = (I+Stream.FRandRange(-.21f,.21f))*UE_DOUBLE_TWO_PI/Spokes;
            const double Reach = Stream.FRandRange(53.f,94.f);
            const FVector Velocity(0,Reach*FMath::Cos(Angle),Reach*FMath::Sin(Angle)*1.12);
            const int32 Start = Delay+Stream.RandRange(82,109);
            Mesh.Arc(Bloom,Velocity,20.,I%3 ? FColor(255,18,4,Start) : FColor(255,138,26,Start),true);
            Mesh.Star(Bloom+.94*Velocity-FVector(0,0,18),Stream.FRandRange(4.f,8.f),
                FColor(255,116,14,Start+88));
        }
        Mesh.Star(Bloom,25.,FColor(255,178,53,Delay+87));
        for (int32 I=0; I<11; ++I)
        {
            const double Y = Stream.FRandRange(-75.f,164.f);
            const double Z = Stream.FRandRange(323.f,461.f);
            Mesh.Star({263,Side*(Shoulder+Y),Z},Stream.FRandRange(7.f,16.f),
                FColor(255,144,31,Stream.RandRange(116,252)));
        }
    }
    return Mesh;
}

FGeometry BuildSmoke(int32 Tier, FRandomStream& Stream)
{
    FGeometry Mesh;
    for (double Side : {-1.,1.})
    {
        const double Width = Side<0 ? 275. : 213.;
        const double Height = Side<0 ? 255. : 183.;
        const double Inner = (Tier==1 ? 190. : 233.)-.14*Width;
        const FColor Color(Stream.RandRange(0,255),0,0,Side<0 ? 0 : 255);
        for (int32 Row=0; Row<=1; ++Row)
        {
            const double Z = 271.+Height*(Row-.21);
            Mesh.Pair({268,Side*(Inner+.5*Width),Z},{0,.5*Width,0},0,Row,Color,Row>0);
            const int32 Last = Mesh.UVs.Num()-1;
            Mesh.UVs[Last-1].X = Side<0 ? 1 : 0;
            Mesh.UVs[Last].X = Side<0 ? 0 : 1;
        }
    }
    return Mesh;
}

UProceduralMeshComponent* Mount(AActor& Owner, const FGeometry& Mesh, const TCHAR* MaterialPath)
{
    auto* Parent = LoadObject<UMaterialInstanceConstant>(nullptr,MaterialPath);
    if (!Parent || !Parent->Parent) { return nullptr; }
    auto* Part = NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
    Part->SetupAttachment(Owner.GetRootComponent());
    Part->SetVisibility(false);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    auto* Material = UMaterialInstanceDynamic::Create(Parent,Part);
    Part->SetMaterial(0,Material);
    TArray<FVector> Normals;
    Normals.Init(FVector(-1,0,0),Mesh.Points.Num());
    Part->CreateMeshSection(0,Mesh.Points,Mesh.Indices,Normals,Mesh.UVs,Mesh.Colors,{},false);
    Part->RegisterComponent();
    if (!Part->IsRegistered() || !Material || Material->Parent!=Parent || Part->GetMaterial(0)!=Material)
    {
        Part->DestroyComponent();
        return nullptr;
    }
    return Part;
}

void Show(UProceduralMeshComponent* Part, bool bActive, double Age)
{
    if (!Part) { return; }
    if (bActive)
    {
        auto* Material = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
        if (Material) { Material->SetScalarParameterValue(TEXT("Age"),float(Age)); }
        else { bActive = false; }
    }
    if (Part->IsVisible()!=bActive) { Part->SetVisibility(bActive); }
}
}

bool FGalleryFinale::Install(AActor& Owner, int32 Tier, uint32 Seed)
{
    if (!IsValid(Owner.GetRootComponent()) || !Owner.GetWorld() || Tier<1 || Tier>3) { return false; }
    FRandomStream Stars(Seed^0xab04de31u), Soot(Seed^0x5ca7a4u);
    auto* NewSparks = Finale::Mount(Owner,Finale::BuildSparks(Tier,Stars),
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_GallerySparks.MI_GallerySparks"));
    if (!NewSparks) { return false; }
    auto* NewSmoke = Finale::Mount(Owner,Finale::BuildSmoke(Tier,Soot),
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_GallerySmoke.MI_GallerySmoke"));
    if (!NewSmoke)
    {
        NewSparks->DestroyComponent();
        return false;
    }
    if (Sparks.IsValid()) { Sparks->DestroyComponent(); }
    if (Smoke.IsValid()) { Smoke->DestroyComponent(); }
    Sparks = NewSparks;
    Smoke = NewSmoke;
    bPrimed = false;
    return true;
}

void FGalleryFinale::Apply(const FView& View)
{
    // Submit both translucent passes with zero opacity during the first draw so the first real
    // plume or burst does not have to create its render pipeline on the reveal frame.
    if (!bPrimed && View.Phase == EPhase::Countdown && View.CurtainOpen > 0.)
    {
        bPrimed = true;
        Finale::Show(Sparks.Get(), true, 0.);
        Finale::Show(Smoke.Get(), true, 0.);
        return;
    }
    const bool bActive = View.FinaleAge>=0. && View.FinaleAge<FinaleSeconds;
    Finale::Show(Sparks.Get(),bActive && View.Phase==EPhase::Solved,View.FinaleAge);
    Finale::Show(Smoke.Get(),bActive && View.Phase==EPhase::Timeout,View.FinaleAge);
}
}
