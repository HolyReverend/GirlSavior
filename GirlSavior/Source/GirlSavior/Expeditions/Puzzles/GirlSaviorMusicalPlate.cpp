#include "Expeditions/Puzzles/GirlSaviorMusicalPlate.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Expeditions/Puzzles/MusicalPlateTiming.h"
#include "Expeditions/Puzzles/Presentation/MusicalPuzzleArt.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr double PlateRadiusCm = 82.0;
constexpr double FloorToleranceCm = 35.0;

bool IsMusicalPlateRaised(EGirlSaviorMusicalPlateVisual Visual)
{
    return Visual == EGirlSaviorMusicalPlateVisual::Showing || Visual == EGirlSaviorMusicalPlateVisual::Correct
        || Visual == EGirlSaviorMusicalPlateVisual::Solved;
}

void BindPlateCue(UStaticMeshComponent& Mesh, UMaterialInterface* Cue)
{
    // Saved component overrides may still point at the old base material or a shared dynamic instance.
    const auto* Current = Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(0));
    if (Cue && (!Current || Current->Parent != Cue || Current->GetOuter() != &Mesh))
    {
        Mesh.CreateDynamicMaterialInstance(0, Cue);
    }
}

void SetTint(UStaticMeshComponent& Mesh, const FLinearColor& Tint)
{
    if (auto* Material = Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(0)))
    {
        Material->SetVectorParameterValue(TEXT("Tint"), Tint);
    }
}

void AddStroke(UInstancedStaticMeshComponent& Strokes, const FVector& OriginCm, const FVector2D& FromCm,
    const FVector2D& ToCm, double StrokeWidthCm, int32 StrokeIndex, double EndExtensionCm = -1.)
{
    const FVector2D DeltaCm = ToCm - FromCm;
    const FVector2D MidpointCm = (FromCm + ToCm) * 0.5;
    // Offset adjoining stroke tops so overlapping corners cannot z-fight.
    const FVector CenterCm = OriginCm + FVector(MidpointCm.X, MidpointCm.Y, StrokeIndex * 0.08);
    const double YawDegrees = FMath::RadiansToDegrees(FMath::Atan2(DeltaCm.Y, DeltaCm.X));
    const FVector SizeCm(DeltaCm.Size() + (EndExtensionCm < 0. ? StrokeWidthCm : EndExtensionCm), StrokeWidthCm, 3.0);
    Strokes.AddInstance(FTransform(FRotator(0.0, YawDegrees, 0.0), CenterCm, SizeCm / 100.0));
}
}

AGirlSaviorMusicalPlate::AGirlSaviorMusicalPlate()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetActorEnableCollision(false);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FloorAnchor")));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    UMaterialInterface* CueMaterial = GirlSavior::PuzzleArt::MusicalCueMaterial();

    const auto ConfigurePiece = [this, CueMaterial](UStaticMeshComponent& Mesh, UStaticMesh* Shape)
    {
        Mesh.SetupAttachment(GetRootComponent());
        Mesh.SetMobility(EComponentMobility::Movable);
        Mesh.SetStaticMesh(Shape);
        Mesh.SetMaterial(0, CueMaterial);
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
    GlyphInlay = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PlateGlyphInlay"));
    ConfigurePiece(*GlyphInlay, Cube.Object);

    SignalTrim = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SignalTrim"));
    ConfigurePiece(*SignalTrim, Cube.Object);
    SignalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SignalLight"));
    SignalLight->SetupAttachment(GetRootComponent());
    SignalLight->SetMobility(EComponentMobility::Movable);
    SignalLight->SetCastShadows(false);
    SignalLight->SetIndirectLightingIntensity(0.f);
    SignalLight->SetVolumetricScatteringIntensity(0.f);
    SignalLight->SetSpecularScale(.15f);
    SignalLight->SetIntensityUnits(ELightUnits::Lumens);
    SignalLight->SetAttenuationRadius(154.f);
    SignalLight->SetRelativeLocation(FVector(0, 0, 66));
    SignalLight->SetIntensity(0.f);
    SignalLight->SetVisibility(false);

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
    UMaterialInterface* Cue = MusicalCueMaterial();
    UStaticMeshComponent* CuePieces[] = {Base.Get(), Face.Get(), Rim.Get(), GlyphStrokes.Get(), GlyphInlay.Get()};
    for (UStaticMeshComponent* Piece : CuePieces)
    {
        BindPlateCue(*Piece, Cue);
    }
    SignalTrim->SetMaterial(0, Rim->GetMaterial(0));
    SetTint(*Base, FLinearColor(.13f, .105f, .074f));
    SetTint(*Face, FLinearColor(.045f, .039f, .031f));
    SetTint(*GlyphInlay, FLinearColor(.018f, .012f, .009f));

    PresentationTier = Tier;
    PresentationRunId = RunId;
    const uint32 Seed = CosmeticSeed(TEXT("MusicalPlate"), GetActorLocation(), Tier * 4 + static_cast<int32>(Symbol), RunId);
    UMaterialInterface* Surface = MusicalSurfaceMaterial();
    if (Surface && InstalledPlateSeed.IsSet() && InstalledPlateSeed.GetValue() == Seed
        && PlateBed->GetProcMeshSection(0) && MovingSlab->GetProcMeshSection(0))
    {
        PlateBed->SetMaterial(0, Surface);
        MovingSlab->SetMaterial(0, Surface);
    }
    else
    {
        const bool bInstalled = InstallMusicalSurface(*PlateBed, BuildMusicalPlateBase(Seed), Seed)
            && InstallMusicalSurface(*MovingSlab, BuildMusicalPlateFace(Seed, Tier == 3), Seed);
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
        BuildPlateInlays();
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

void AGirlSaviorMusicalPlate::BuildPlateInlays()
{
    // The Torch can lift stone above the unlit glyph. Keep a dark outline in every pose.
    GlyphInlay->ClearInstances();
    GlyphStrokes->ClearInstances();
    const double InlayHeightCm = InstalledPlateSeed.IsSet() ? 13.4 : 15.;
    AddSymbol(*GlyphInlay, Symbol, FVector(0, 0, InlayHeightCm), 48., 18.);
    // Clear the highest overlapping inlay segment (15 * 0.08 cm on the circle).
    AddSymbol(*GlyphStrokes, Symbol, FVector(0, 0, InlayHeightCm + 1.5), 48., 10.);

    SignalTrim->ClearInstances();
    const FVector2D Border[] = {{61, -34}, {61, 34}, {34, 61}, {-34, 61},
        {-61, 34}, {-61, -34}, {-34, -61}, {34, -61}};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Border); ++Index)
    {
        const FVector2D& Start = Border[Index];
        const FVector2D& End = Border[(Index + 1) % UE_ARRAY_COUNT(Border)];
        AddStroke(*SignalTrim, FVector::ZeroVector, Start, End, 6., Index, 4.);
        AddStroke(*SignalTrim, FVector::ZeroVector, Start * 1.085, End * 1.085, 1.6, Index, 1.);
    }
}

double AGirlSaviorMusicalPlate::GetPlateLiftCm() const
{
    return MovingSlab->GetRelativeLocation().Z;
}

void AGirlSaviorMusicalPlate::SetPlateVisual(EGirlSaviorMusicalPlateVisual Visual, bool bInstant)
{
    if (!bInstant && PlateVisual == Visual)
    {
        return;
    }
    PlateVisual = Visual;
    TransitionElapsedSeconds = 0.f;
    InitialLiftAlpha = LiftAlpha;
    InitialSolvedStrength = SolvedStrength;
    InitialErrorStrength = ErrorStrength;
    InitialDimming = Dimming;
    const bool bWrong = Visual == EGirlSaviorMusicalPlateVisual::Wrong;
    const float TargetLiftAlpha = IsMusicalPlateRaised(PlateVisual) ? 1.f : 0.f;
    const float TargetSolvedStrength = Visual == EGirlSaviorMusicalPlateVisual::Solved ? 1.f : 0.f;
    if (bInstant)
    {
        LiftAlpha = TargetLiftAlpha;
        SolvedStrength = TargetSolvedStrength;
        ErrorStrength = bWrong ? 1.f : 0.f;
        Dimming = 0.f;
    }
    SetActorTickEnabled(!bInstant && (bWrong || ErrorStrength > 0.f || Dimming > 0.f
        || LiftAlpha != TargetLiftAlpha || SolvedStrength != TargetSolvedStrength));
    RefreshPlateVisual();
}

void AGirlSaviorMusicalPlate::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    using namespace GirlSavior::MusicalPlates;
    TransitionElapsedSeconds += DeltaSeconds;
    const bool bWrong = PlateVisual == EGirlSaviorMusicalPlateVisual::Wrong;
    const float MotionAlpha = FMath::SmoothStep(0.f, TransitionSeconds, TransitionElapsedSeconds);
    LiftAlpha = FMath::Lerp(InitialLiftAlpha, IsMusicalPlateRaised(PlateVisual) ? 1.f : 0.f, MotionAlpha);
    SolvedStrength = FMath::Lerp(InitialSolvedStrength,
        PlateVisual == EGirlSaviorMusicalPlateVisual::Solved ? 1.f : 0.f, MotionAlpha);
    if (bWrong)
    {
        // The entire red pulse fits inside the first half-second, including its release.
        const float Release = FMath::SmoothStep(TransitionSeconds, ErrorRedSeconds, TransitionElapsedSeconds);
        ErrorStrength = FMath::Lerp(InitialErrorStrength, 1.f, MotionAlpha) * (1.f - Release);
        const float Wake = FMath::SmoothStep(RecoverySeconds - TransitionSeconds, RecoverySeconds, TransitionElapsedSeconds);
        Dimming = InitialDimming * (1.f - MotionAlpha) + Release * (1.f - Wake);
    }
    else
    {
        ErrorStrength = InitialErrorStrength * (1.f - MotionAlpha);
        Dimming = InitialDimming * (1.f - MotionAlpha);
    }
    RefreshPlateVisual();
    if (TransitionElapsedSeconds >= (bWrong ? RecoverySeconds : TransitionSeconds))
    {
        SetActorTickEnabled(false);
    }
}

void AGirlSaviorMusicalPlate::RefreshPlateVisual()
{
    const FVector Lift(0, 0, 6. * LiftAlpha);
    MovingSlab->SetRelativeLocation(Lift);
    GlyphInlay->SetRelativeLocation(Lift);
    GlyphStrokes->SetRelativeLocation(Lift);
    Rim->SetRelativeLocation(Lift + FVector(0, 0, 6));
    Face->SetRelativeLocation(Lift + FVector(0, 0, 9));

    const FLinearColor Gold(3.2f, 1.59f, .28f);
    const FLinearColor Jade(.11f, 2.35f, .29f);
    const FLinearColor Red(3.3f, .075f, .035f);
    const float Intensity = FMath::Max(LiftAlpha, ErrorStrength);
    const auto WithSignal = [&](const FLinearColor& Rest)
    {
        const FLinearColor Raised = Rest * (1.f - LiftAlpha) + Gold * GetGoldStrength() + Jade * SolvedStrength;
        return FMath::Lerp(Raised, Red, ErrorStrength);
    };
    const FLinearColor TrimTint = WithSignal(FLinearColor(.25f, .20f, .12f));
    SetTint(*Rim, TrimTint);
    const FLinearColor Glyph = FMath::Lerp(FLinearColor(.91f, .86f, .67f), FLinearColor(.14f, .11f, .08f), Dimming);
    SetTint(*GlyphStrokes, WithSignal(Glyph));
    SignalTrim->SetRelativeLocation(Lift + FVector(0, 0, 9.9 + 4.1 * Intensity));
    SignalTrim->SetVisibility(Intensity > 0.f && InstalledPlateSeed.IsSet());
    const float SpillStrength = FMath::Max(GetGoldStrength(), ErrorStrength);
    const float RedFraction = ErrorStrength / FMath::Max(UE_SMALL_NUMBER, SpillStrength);
    SignalLight->SetLightColor(FMath::Lerp(FLinearColor(1.f, .48f, .09f), FLinearColor(1.f, .025f, .01f), RedFraction));
    SignalLight->SetIntensity(68.f * SpillStrength);
    SignalLight->SetVisibility(SpillStrength > 0.f);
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
