#include "Expeditions/Puzzles/Presentation/GalleryCurtain.h"

#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceConstant.h"

namespace GirlSavior::Gallery
{
namespace Drapery
{
constexpr int32 Columns = 60;
constexpr int32 Rows = 15;
constexpr int32 Stride = Columns+1;

void Grid(PuzzleArt::FMesh& Mesh, int32 Start, int32 Width, int32 Height, bool bReverse)
{
    for (int32 Row=0; Row<Height; ++Row)
    {
        for (int32 Column=0; Column<Width; ++Column)
        {
            const int32 A=Start+Row*(Width+1)+Column;
            const int32 B=A+1, C=A+Width+1, D=C+1;
            if (bReverse) { Mesh.Indices.Append({A,B,D,A,D,C}); }
            else { Mesh.Indices.Append({A,D,B,A,C,D}); }
        }
    }
}
}

void FGalleryCurtain::Drape(double Travel)
{
    using namespace Drapery;
    const bool bBuild = LastTravel<0.;
    LastTravel=Travel;
    auto& Silk=Velvet.Mesh;
    auto& Gold=Braid.Mesh;
    for (FSurface* Surface : {&Velvet,&Braid})
    {
        Surface->Mesh.Positions.Reset();
        Surface->Mesh.Normals.Reset();
        Surface->Tangents.Reset();
    }
    for (const double Side : {-1.,1.})
    {
        const int32 Base=Silk.Positions.Num();
        if (bBuild) { Grid(Silk,Base,Columns,Rows,Side<0.); }
        for (int32 Row=0; Row<=Rows; ++Row)
        {
            const double V=double(Row)/Rows;
            const double Draw=FMath::SmoothStep(.16*V,.84+.16*V,Travel);
            const double Swell=4.*Draw*(1.-Draw);
            const double Skirt=FMath::SmoothStep(.52,1.,V);
            const double Outer=320.+16.*FMath::SmoothStep(0.,.62,V);
            // The head sweeps back to the canopy, gradually turning into a vertical drop.
            const double Head=FMath::Pow(1.-V,7.);
            const double Cinched=StageTier==1 ? 286. : 310.;
            const double Swag=FMath::Square(FMath::Max(0.,1.-V/.46));
            const double Edge=Cinched-Skirt*(StageTier==1 ? 33. : 6.);
            const double Inner=FMath::Lerp(-1.5,Edge,Draw)-(Cinched-182.)*Swag*Draw*Draw;
            // Keep the fold slope proportional to the cloth left between the tie and pillar.
            const double PitchScale=(Outer-Inner)/330.;
            const double Hem=FMath::SmoothStep(.69,1.,V);
            const double Amplitude=PitchScale*FMath::Lerp(6.7,1.35,Hem);
            for (int32 Column=0; Column<=Columns; ++Column)
            {
                const double U=double(Column)/Columns;
                const double Belly=4.*U*(1.-U);
                const double Drift=.085*FMath::Sin(17.*U+FoldPhase+Side*.29);
                const double Sweep=Belly*(.15*V-.96*V*V*V+.42*Draw*Swag);
                const double Wave=UE_DOUBLE_TWO_PI*(6.*U+Sweep+Drift);
                const double Ridge=FMath::Cos(Wave);
                const double Height=FMath::Lerp(215.,25.,V)+V*V*(.6*(1.-Ridge)+Swell*(1.+3.*Belly));
                const double Depth=155.+76.*Head+Side*3.*(1.-U)
                    -Amplitude*(Ridge+.09*FMath::Cos(2.*Wave))-Swell*Belly*(1.-Hem)*4.;
                Silk.Positions.Emplace(Depth,Side*FMath::Lerp(Inner,Outer,U),Height);
                if (bBuild)
                {
                    Silk.UVs.Emplace(U,V);
                    const float Tint=float(.69+.29*Ridge);
                    Silk.Colors.Emplace(Tint,Tint,Tint,1.f);
                }
            }
        }
        for (int32 Row=0; Row<=Rows; ++Row)
        {
            for (int32 Column=0; Column<=Columns; ++Column)
            {
                const int32 I=Base+Row*Stride+Column;
                const FVector Across=Silk.Positions[I+(Column<Columns)]-Silk.Positions[I-(Column>0)];
                const FVector Down=Silk.Positions[I+Stride*(Row<Rows)]-Silk.Positions[I-Stride*(Row>0)];
                Silk.Normals.Add(((Across^Down)*Side).GetSafeNormal());
                Velvet.Tangents.Emplace(Across.GetSafeNormal(),Side<0.);
            }
        }
        // Sample both ribbons directly from the cloth. Alternating knots form a diamond chain.
        for (bool bHem : {true,false})
        {
            const int32 Length=bHem ? Columns : Rows-1;
            const int32 Start=Gold.Positions.Num();
            if (bBuild) { Grid(Gold,Start,Length,4,bHem ? Side<0. : Side>0.); }
            for (int32 Line=0; Line<=4; ++Line)
            {
                constexpr double Fractions[]{0.,.16,.5,.84,1.};
                const double T=Fractions[Line];
                for (int32 J=0; J<=Length; ++J)
                {
                    const int32 A=Base+(bHem ? (Rows-1)*Stride+J : J*Stride);
                    const int32 B=A+(bHem ? Stride : 1);
                    const FVector P=FMath::Lerp(Silk.Positions[A],Silk.Positions[B],T);
                    const FVector Normal=FMath::Lerp(Silk.Normals[A],Silk.Normals[B],T).GetSafeNormal();
                    Gold.Positions.Add(P-FVector(1.1,0,0));
                    Gold.Normals.Add(Normal);
                    Braid.Tangents.Emplace((FVector::UpVector^Normal).GetSafeNormal(),false);
                    if (bBuild)
                    {
                        const bool bLight=Line==0 || Line==4 || (Line==2 && J%2==0);
                        Gold.Colors.Add(bLight ? FLinearColor(.97f,.61f,.19f,.60f) : FLinearColor(.16f,.046f,.008f,.60f));
                        Gold.UVs.Emplace(J*(bHem?5.:11.),T*(bHem?11.:5.));
                    }
                }
            }
        }
    }
}

bool FGalleryCurtain::Install(AActor& Owner, int32 Tier, uint32 Seed)
{
    if (Tier<1 || Tier>3 || !IsValid(Owner.GetRootComponent()) || !Owner.GetWorld()) { return false; }
    auto* Fabric=LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/Game/Art/Materials/Expeditions/Puzzles/MI_GalleryVelvet.MI_GalleryVelvet"));
    auto* Trim=Cast<UMaterialInstanceConstant>(PuzzleArt::MusicalSurfaceMaterial());
    if (!IsValid(Fabric) || !IsValid(Trim)) { return false; }
    FGalleryCurtain Pending;
    Pending.StageTier=Tier;
    Pending.FoldPhase=FRandomStream(Seed^0xbc03u).FRandRange(0.f,UE_TWO_PI);
    Pending.Drape(0.);
    if (!Pending.Velvet.Mesh.IsValid() || !Pending.Braid.Mesh.IsValid()) { return false; }
    auto* Panels=NewObject<UProceduralMeshComponent>(&Owner);
    PuzzleArt::Configure(*Panels);
    Panels->SetupAttachment(Owner.GetRootComponent());
    Panels->SetCastShadow(false);
    Panels->SetCustomPrimitiveDataFloat(0,float(Seed%65521u));
    const auto Mount=[&](int32 Index,const FSurface& Surface,UMaterialInstanceConstant* Finish)
    {
        const auto& Mesh=Surface.Mesh;
        Panels->SetMaterial(Index,Finish);
        Panels->CreateMeshSection_LinearColor(Index,Mesh.Positions,Mesh.Indices,Mesh.Normals,Mesh.UVs,
            Mesh.Colors,Surface.Tangents,false,false);
    };
    Mount(0,Pending.Velvet,Fabric);
    Mount(1,Pending.Braid,Trim);
    Panels->RegisterComponent();
    if (!Panels->IsRegistered() || Panels->GetMaterial(0)!=Fabric || Panels->GetMaterial(1)!=Trim)
    {
        Panels->DestroyComponent();
        return false;
    }
    if (auto* Old=Component.Get()) { Old->DestroyComponent(); }
    Pending.Component=Panels;
    *this=MoveTemp(Pending);
    return true;
}

void FGalleryCurtain::Apply(const FView& View)
{
    auto* Panels=Component.Get();
    const double Travel=FMath::Clamp(View.CurtainOpen,0.,1.);
    if (!Panels || Travel==LastTravel) { return; }
    Drape(Travel);
    const auto Update=[&](int32 Index,const FSurface& Surface)
    {
        const auto& Mesh=Surface.Mesh;
        Panels->UpdateMeshSection_LinearColor(Index,Mesh.Positions,Mesh.Normals,Mesh.UVs,
            Mesh.Colors,Surface.Tangents,false);
    };
    Update(0,Velvet);
    Update(1,Braid);
}
}
