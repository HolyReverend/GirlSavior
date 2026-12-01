#include "Expeditions/GirlSaviorRescuePortal.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float DepartureDurationSeconds = 0.65f;
constexpr float EdgeThicknessCm = 5.f;
const FName GlowColorParameter(TEXT("GlowColor"));
const FName OpacityParameter(TEXT("Opacity"));
const FVector ReadyApertureScale(1.32, 0.018, 1.44);

void SetGlow(UMaterialInstanceDynamic* Material, const FLinearColor& Color, float Opacity)
{
    if (Material)
    {
        Material->SetVectorParameterValue(GlowColorParameter, Color);
        Material->SetScalarParameterValue(OpacityParameter, Opacity);
    }
}
}

AGirlSaviorRescuePortal::AGirlSaviorRescuePortal()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    InteractionKind = EGirlSaviorExpeditionInteractionKind::RescuePortal;
    VisualPhase = EGirlSaviorRescuePhase::AwaitingActivation;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    const auto ConfigureMesh = [](UStaticMeshComponent& Mesh, USceneComponent& Parent)
    {
        Mesh.SetupAttachment(&Parent);
        Mesh.SetStaticMesh(Cube.Object);
        Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh.SetCanEverAffectNavigation(false);
    };

    for (const FName Name : {FName(TEXT("WestChargeEdge")), FName(TEXT("EastChargeEdge")),
        FName(TEXT("SouthChargeEdge")), FName(TEXT("NorthChargeEdge"))})
    {
        auto* Edge = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        ConfigureMesh(*Edge, *InteractionVolume);
        Edge->SetCastShadow(false);
        BoundaryEdges.Add(Edge);
    }

    const auto AddFramePiece = [this, &ConfigureMesh](FName Name, const FVector& Position, const FVector& Scale)
    {
        auto* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        ConfigureMesh(*Piece, *GetRootComponent());
        Piece->SetRelativeLocation(Position);
        Piece->SetRelativeScale3D(Scale);
        FramePieces.Add(Piece);
    };
    AddFramePiece(TEXT("PortalWestPost"), FVector(-78, 42, -8), FVector(0.20, 0.34, 1.72));
    AddFramePiece(TEXT("PortalEastPost"), FVector(78, 42, -8), FVector(0.20, 0.34, 1.72));
    AddFramePiece(TEXT("PortalLintel"), FVector(0, 42, 78), FVector(1.76, 0.34, 0.20));
    AddFramePiece(TEXT("PortalThreshold"), FVector(0, 42, -91), FVector(1.76, 0.38, 0.08));

    PortalAperture = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalAperture"));
    ConfigureMesh(*PortalAperture, *GetRootComponent());
    PortalAperture->SetCastShadow(false);
    PortalAperture->SetRelativeLocation(FVector(0, 42, -8));
    PortalAperture->SetRelativeScale3D(ReadyApertureScale);
}

void AGirlSaviorRescuePortal::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    RefreshOutlineGeometry();
    for (UStaticMeshComponent* Piece : FramePieces)
    {
        Piece->SetMaterial(0, FrameMaterial);
    }
    for (UStaticMeshComponent* Edge : BoundaryEdges)
    {
        Edge->SetMaterial(0, PortalGlowMaterial);
    }
    PortalAperture->SetMaterial(0, PortalGlowMaterial);
}

void AGirlSaviorRescuePortal::BeginPlay()
{
    Super::BeginPlay();
    RefreshOutlineGeometry();
    if (PortalGlowMaterial)
    {
        BoundaryGlow = UMaterialInstanceDynamic::Create(PortalGlowMaterial, this);
        for (UStaticMeshComponent* Edge : BoundaryEdges)
        {
            Edge->SetMaterial(0, BoundaryGlow);
        }
        ApertureGlow = PortalAperture->CreateDynamicMaterialInstance(0, PortalGlowMaterial);
    }
    RefreshVisualState();
}

void AGirlSaviorRescuePortal::RefreshOutlineGeometry()
{
    const FVector ZoneExtent = InteractionVolume->GetUnscaledBoxExtent();
    for (int32 Index = 0; Index < BoundaryEdges.Num(); ++Index)
    {
        const bool bAlongY = Index < 2;
        const double Side = Index % 2 == 0 ? -1.0 : 1.0;
        const FVector Center(bAlongY ? Side * ZoneExtent.X : 0.0,
            bAlongY ? 0.0 : Side * ZoneExtent.Y, FloorOffsetFromZoneCenterCm);
        const FVector SizeCm(bAlongY ? EdgeThicknessCm : 2.0 * ZoneExtent.X,
            bAlongY ? 2.0 * ZoneExtent.Y : EdgeThicknessCm, 1.5);
        BoundaryEdges[Index]->SetRelativeLocation(Center);
        BoundaryEdges[Index]->SetRelativeScale3D(SizeCm / 100.0);
    }
}

void AGirlSaviorRescuePortal::SetRescueVisualState(EGirlSaviorRescuePhase Phase, bool bHeroInChargeZone)
{
    if (VisualPhase == Phase && bHeroInside == bHeroInChargeZone)
    {
        return;
    }
    VisualPhase = Phase;
    bHeroInside = bHeroInChargeZone;
    RefreshVisualState();
}

void AGirlSaviorRescuePortal::RefreshVisualState()
{
    const bool bCharging = VisualPhase == EGirlSaviorRescuePhase::Charging;
    const bool bVerifying = VisualPhase == EGirlSaviorRescuePhase::AwaitingCommit;
    const bool bEvacuated = VisualPhase == EGirlSaviorRescuePhase::Evacuated;
    const bool bActiveCharge = bCharging && bHeroInside;
    const FLinearColor Lavender(0.50f, 0.35f, 1.15f);
    const FLinearColor Aqua(0.22f, 1.22f, 1.45f);
    SetGlow(BoundaryGlow, (bActiveCharge || bVerifying) ? Aqua : Lavender, bVerifying ? 0.92f : bActiveCharge ? 0.72f : 0.5f);
    SetGlow(ApertureGlow, bVerifying ? Aqua : Lavender, bVerifying ? 0.42f : bActiveCharge ? 0.22f : 0.09f);
    RescueSubjectVisual->SetVisibility(!bEvacuated);
    PortalAperture->SetVisibility(!bEvacuated || (bDeparturePresented && IsActorTickEnabled()));

    for (int32 Index = 0; Index < BoundaryEdges.Num(); ++Index)
    {
        auto* Edge = BoundaryEdges[Index].Get();
        const double WidthScale = bVerifying ? 1.6 : bActiveCharge ? 1.2 : 1.0;
        auto Scale = Edge->GetRelativeScale3D();
        if (Index < 2)
        {
            Scale.X = EdgeThicknessCm * WidthScale / 100.0;
        }
        else
        {
            Scale.Y = EdgeThicknessCm * WidthScale / 100.0;
        }
        Edge->SetRelativeScale3D(Scale);
        Edge->SetVisibility(!bEvacuated);
    }
}

void AGirlSaviorRescuePortal::PlayVerifiedRescueVisual()
{
    if (bDeparturePresented)
    {
        return;
    }
    bDeparturePresented = true;
    VisualPhase = EGirlSaviorRescuePhase::Evacuated;
    RefreshVisualState();
    DepartureElapsedSeconds = 0.f;
    PortalAperture->SetVisibility(true);
    PortalAperture->SetRelativeScale3D(FVector(0.09, ReadyApertureScale.Y, ReadyApertureScale.Z));
    SetGlow(ApertureGlow, FLinearColor(0.48f, 1.35f, 1.6f), 0.65f);
    SetActorTickEnabled(true);
}

void AGirlSaviorRescuePortal::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    DepartureElapsedSeconds += DeltaSeconds;
    const float Phase = FMath::Clamp(DepartureElapsedSeconds / DepartureDurationSeconds, 0.f, 1.f);
    FVector ApertureScale = ReadyApertureScale;
    ApertureScale.X = FMath::Lerp(0.09, ReadyApertureScale.X, FMath::Clamp(Phase * 3.f, 0.f, 1.f));
    PortalAperture->SetRelativeScale3D(ApertureScale);
    SetGlow(ApertureGlow, FLinearColor(0.48f, 1.35f, 1.6f), 0.65f * (1.f - Phase));
    if (Phase >= 1.f)
    {
        PortalAperture->SetVisibility(false);
        SetActorTickEnabled(false);
    }
}
