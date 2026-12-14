#include "Expeditions/Puzzles/GirlSaviorMusicalPlate.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Expeditions/Puzzles/Presentation/MusicalPuzzleArt.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr double PlateRadiusCm = 82.0;
constexpr double FloorToleranceCm = 35.0;

void SetTint(UStaticMeshComponent& Mesh, const FLinearColor& Tint)
{
    UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(0));
    if (!Material)
    {
        Material = Mesh.CreateDynamicMaterialInstance(0);
    }
    if (Material)
    {
        Material->SetVectorParameterValue(TEXT("Tint"), Tint);
    }
}

void AddStroke(UInstancedStaticMeshComponent& Strokes, const FVector& OriginCm, const FVector2D& FromCm,
    const FVector2D& ToCm, double StrokeWidthCm, int32 StrokeIndex)
{
    const FVector2D DeltaCm = ToCm - FromCm;
    const FVector2D MidpointCm = (FromCm + ToCm) * 0.5;
    // Offset adjoining stroke tops so overlapping corners cannot z-fight.
    const FVector CenterCm = OriginCm + FVector(MidpointCm.X, MidpointCm.Y, StrokeIndex * 0.08);
    const double YawDegrees = FMath::RadiansToDegrees(FMath::Atan2(DeltaCm.Y, DeltaCm.X));
    const FVector SizeCm(DeltaCm.Size() + StrokeWidthCm, StrokeWidthCm, 3.0);
    Strokes.AddInstance(FTransform(FRotator(0.0, YawDegrees, 0.0), CenterCm, SizeCm / 100.0));
}
}

AGirlSaviorMusicalPlate::AGirlSaviorMusicalPlate()
{
    PrimaryActorTick.bCanEverTick = false;
    SetActorEnableCollision(false);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FloorAnchor")));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> CueMaterial(
        TEXT("/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard.M_ExpeditionHearthWard"));

    const auto ConfigurePiece = [this](UStaticMeshComponent& Mesh, UStaticMesh* Shape)
    {
        Mesh.SetupAttachment(GetRootComponent());
        Mesh.SetMobility(EComponentMobility::Movable);
        Mesh.SetStaticMesh(Shape);
        Mesh.SetMaterial(0, CueMaterial.Object);
        Mesh.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Mesh.SetGenerateOverlapEvents(false);
        Mesh.SetCanEverAffectNavigation(false);
        Mesh.SetCastShadow(false);
        Mesh.SetReceivesDecals(false);
    };

    Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoneBase"));
    ConfigurePiece(*Base, Cylinder.Object);
    Base->SetRelativeLocation(FVector(0, 0, 2));
    Base->SetRelativeScale3D(FVector(PlateRadiusCm * 0.02, PlateRadiusCm * 0.02, 0.06));

    Rim = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SignalRim"));
    ConfigurePiece(*Rim, Cylinder.Object);
    Rim->SetRelativeScale3D(FVector(1.56, 1.56, 0.08));

    Face = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoneFace"));
    ConfigurePiece(*Face, Cylinder.Object);
    Face->SetRelativeScale3D(FVector(1.38, 1.38, 0.08));

    GlyphStrokes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PlateGlyph"));
    ConfigurePiece(*GlyphStrokes, Cube.Object);

    PlateBed = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PlateBed"));
    MovingSlab = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("MovingSlab"));
    for (UProceduralMeshComponent* Piece : {PlateBed.Get(), MovingSlab.Get()})
    {
        Piece->SetupAttachment(GetRootComponent());
        GirlSavior::PuzzleArt::Configure(*Piece);
    }
}

bool AGirlSaviorMusicalPlate::HasOverlappingFootprint(const AGirlSaviorMusicalPlate& Other) const
{
    return DoFootprintsOverlap(GetActorLocation(), Other.GetActorLocation());
}

bool AGirlSaviorMusicalPlate::DoFootprintsOverlap(const FVector& FirstCenter, const FVector& SecondCenter)
{
    return FVector::DistSquared2D(FirstCenter, SecondCenter) <= FMath::Square(2.0 * PlateRadiusCm);
}

void AGirlSaviorMusicalPlate::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ConfigurePlateArt(PresentationTier, PresentationRunId);
}

void AGirlSaviorMusicalPlate::BeginPlay()
{
    Super::BeginPlay();
    ConfigurePlateArt(PresentationTier, PresentationRunId);
}

void AGirlSaviorMusicalPlate::ConfigurePlateArt(int32 Tier, FGuid RunId)
{
    using namespace GirlSavior::PuzzleArt;
    PresentationTier = Tier;
    PresentationRunId = RunId;
    const uint32 Seed = CosmeticSeed(TEXT("MusicalPlate"), GetActorLocation(), Tier * 4 + static_cast<int32>(Symbol), RunId);
    if (!InstalledPlateSeed.IsSet() || InstalledPlateSeed.GetValue() != Seed)
    {
        const bool bInstalled = Install(*PlateBed, BuildMusicalPlateBase(Seed), Seed)
            && Install(*MovingSlab, BuildMusicalPlateFace(Seed, Tier == 3), Seed);
        InstalledPlateSeed.Reset();
        if (bInstalled)
        {
            InstalledPlateSeed = Seed;
        }
        PlateBed->SetVisibility(bInstalled);
        MovingSlab->SetVisibility(bInstalled);
        Base->SetVisibility(!bInstalled);
        Rim->SetVisibility(!bInstalled);
        Face->SetVisibility(!bInstalled);
    }
    RefreshPlateVisual();
}

bool AGirlSaviorMusicalPlate::ContainsHeroAtFloor(const AGirlSaviorCharacter& Hero) const
{
    const UCapsuleComponent* Capsule = Hero.GetCapsuleComponent();
    if (!Capsule)
    {
        return false;
    }

    const FVector HeroFeet = Capsule->GetComponentLocation() - FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight());
    const FVector LocalFeetCm = GetActorTransform().InverseTransformPosition(HeroFeet);
    return LocalFeetCm.SizeSquared2D() <= FMath::Square(PlateRadiusCm)
        && FMath::Abs(LocalFeetCm.Z) <= FloorToleranceCm;
}

void AGirlSaviorMusicalPlate::SetPlateVisual(EGirlSaviorMusicalPlateVisual Visual)
{
    if (PlateVisual != Visual)
    {
        PlateVisual = Visual;
        RefreshPlateVisual();
    }
}

void AGirlSaviorMusicalPlate::RefreshPlateVisual()
{
    const bool bShowing = PlateVisual == EGirlSaviorMusicalPlateVisual::Showing;
    const bool bCorrect = PlateVisual == EGirlSaviorMusicalPlateVisual::Correct;
    const bool bWrong = PlateVisual == EGirlSaviorMusicalPlateVisual::Wrong;
    const double RimHeightCm = bShowing ? 12.0 : 6.0;
    const double LiftCm = RimHeightCm - 6.0;
    MovingSlab->SetRelativeLocation(FVector(0, 0, LiftCm));
    Rim->SetRelativeLocation(FVector(0, 0, RimHeightCm));
    Face->SetRelativeLocation(FVector(0, 0, RimHeightCm + 3.0));

    SetTint(*Base, FLinearColor(0.13f, 0.105f, 0.074f));
    SetTint(*Face, FLinearColor(0.045f, 0.039f, 0.031f));
    SetTint(*Rim, bShowing ? FLinearColor(1.0f, 0.87f, 0.56f) : FLinearColor(0.25f, 0.20f, 0.12f));
    SetTint(*GlyphStrokes, bWrong ? FLinearColor(1.0f, 0.38f, 0.27f) : FLinearColor(0.91f, 0.86f, 0.67f));

    GlyphStrokes->ClearInstances();
    const FVector GlyphCenterCm(0, 0, InstalledPlateSeed.IsSet() ? LiftCm + 13.4 : RimHeightCm + 9.0);
    if (bShowing && InstalledPlateSeed.IsSet())
    {
        const FVector2D Border[] = {{62, -35}, {62, 35}, {35, 62}, {-35, 62},
            {-62, 35}, {-62, -35}, {-35, -62}, {35, -62}};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Border); ++Index)
        {
            AddStroke(*GlyphStrokes, GlyphCenterCm + FVector(0, 0, 1),
                Border[Index], Border[(Index + 1) % UE_ARRAY_COUNT(Border)], 6, Index);
        }
    }
    if (bWrong)
    {
        AddCross(*GlyphStrokes, GlyphCenterCm, 43.0, 12.0);
    }
    else if (bCorrect)
    {
        AddSymbol(*GlyphStrokes, Symbol, GlyphCenterCm - FVector(0, 12, 0), 34.0, 8.0);
        const FVector TickCenterCm = GlyphCenterCm + FVector(0, 36, 0);
        AddStroke(*GlyphStrokes, TickCenterCm, FVector2D(-15, -1), FVector2D(-4, 9), 8.0, 0);
        AddStroke(*GlyphStrokes, TickCenterCm, FVector2D(-4, 9), FVector2D(15, -12), 8.0, 1);
    }
    else
    {
        AddSymbol(*GlyphStrokes, Symbol, GlyphCenterCm, 48.0, bShowing ? 12.0 : 9.0);
    }
}

void AGirlSaviorMusicalPlate::AddSymbol(UInstancedStaticMeshComponent& Strokes, EGirlSaviorMusicalPlateSymbol Glyph,
    const FVector& CenterCm, double RadiusCm, double StrokeWidthCm)
{
    int32 SideCount = 0;
    double StartAngle = -UE_HALF_PI;
    switch (Glyph)
    {
    case EGirlSaviorMusicalPlateSymbol::Circle:
        SideCount = 16;
        break;
    case EGirlSaviorMusicalPlateSymbol::Triangle:
        SideCount = 3;
        break;
    case EGirlSaviorMusicalPlateSymbol::Square:
        SideCount = 4;
        StartAngle = -UE_PI / 4.0;
        break;
    case EGirlSaviorMusicalPlateSymbol::Star:
        SideCount = 10;
        break;
    }

    const auto Corner = [Glyph, RadiusCm, StartAngle, SideCount](int32 Index)
    {
        const double Angle = StartAngle + UE_TWO_PI * Index / SideCount;
        const double CornerRadiusCm = Glyph == EGirlSaviorMusicalPlateSymbol::Star && Index % 2 == 1
            ? RadiusCm * 0.46 : RadiusCm;
        return FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * CornerRadiusCm;
    };

    for (int32 Index = 0; Index < SideCount; ++Index)
    {
        AddStroke(Strokes, CenterCm, Corner(Index), Corner(Index + 1), StrokeWidthCm, Index);
    }
}

void AGirlSaviorMusicalPlate::AddCross(UInstancedStaticMeshComponent& Strokes, const FVector& CenterCm,
    double HalfSpanCm, double StrokeWidthCm)
{
    AddStroke(Strokes, CenterCm, FVector2D(-HalfSpanCm, -HalfSpanCm), FVector2D(HalfSpanCm, HalfSpanCm), StrokeWidthCm, 0);
    AddStroke(Strokes, CenterCm, FVector2D(-HalfSpanCm, HalfSpanCm), FVector2D(HalfSpanCm, -HalfSpanCm), StrokeWidthCm, 1);
}
