#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDisplay.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expeditions/Puzzles/Presentation/MusicalPuzzleArt.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
void AddPiece(UInstancedStaticMeshComponent& Pieces, const FVector& CenterCm, const FVector& SizeCm)
{
    Pieces.AddInstance(FTransform(FRotator::ZeroRotator, CenterCm, SizeCm / 100.0));
}

void ClearAndTint(UInstancedStaticMeshComponent& Pieces, const FLinearColor& Tint)
{
    Pieces.ClearInstances();
    UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Pieces.GetMaterial(0));
    if (!Material)
    {
        Material = Pieces.CreateDynamicMaterialInstance(0);
    }
    if (Material)
    {
        Material->SetVectorParameterValue(TEXT("Tint"), Tint);
    }
}
}

AGirlSaviorMusicalPlatesDisplay::AGirlSaviorMusicalPlatesDisplay()
{
    PrimaryActorTick.bCanEverTick = false;
    SetActorEnableCollision(false);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FloorAnchor")));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> CueMaterial(
        TEXT("/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard.M_ExpeditionHearthWard"));

    const auto CreatePieces = [this](const FName Name, UStaticMesh* Shape)
    {
        auto* Pieces = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
        Pieces->SetupAttachment(GetRootComponent());
        Pieces->SetMobility(EComponentMobility::Movable);
        Pieces->SetStaticMesh(Shape);
        Pieces->SetMaterial(0, CueMaterial.Object);
        Pieces->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Pieces->SetGenerateOverlapEvents(false);
        Pieces->SetCanEverAffectNavigation(false);
        Pieces->SetCastShadow(false);
        Pieces->SetReceivesDecals(false);
        return Pieces;
    };

    StoneBacking = CreatePieces(TEXT("StoneBacking"), Cube.Object);
    TileRecesses = CreatePieces(TEXT("TileRecesses"), Cube.Object);
    LightStrokes = CreatePieces(TEXT("LightStrokes"), Cube.Object);
    EmptyDots = CreatePieces(TEXT("EmptyDots"), Cylinder.Object);
    FilledDots = CreatePieces(TEXT("FilledDots"), Cylinder.Object);
    ErrorStrokes = CreatePieces(TEXT("ErrorStrokes"), Cube.Object);
    FaceDetails = CreatePieces(TEXT("FaceDetails"), Cylinder.Object);
    FaceCheeks = CreatePieces(TEXT("FaceCheeks"), Cylinder.Object);
    HintPlaqueBacking = CreatePieces(TEXT("HintPlaqueBacking"), Cube.Object);
    HintPlaqueStrokes = CreatePieces(TEXT("HintPlaqueStrokes"), Cube.Object);
    PipeOrgan = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PipeOrgan"));
    PipeOrgan->SetupAttachment(GetRootComponent());
    GirlSavior::PuzzleArt::Configure(*PipeOrgan);
}

void AGirlSaviorMusicalPlatesDisplay::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (!bHasRuntimePresentation)
    {
        DrawEditorDefaults();
    }
}

void AGirlSaviorMusicalPlatesDisplay::BeginPlay()
{
    Super::BeginPlay();
    if (!bHasRuntimePresentation)
    {
        DrawEditorDefaults();
    }
}

void AGirlSaviorMusicalPlatesDisplay::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ResetErrorReaction();
    Super::EndPlay(EndPlayReason);
}

void AGirlSaviorMusicalPlatesDisplay::ResetErrorReaction()
{
    if (FirstErrorReactionTimer.IsValid())
    {
        GetWorldTimerManager().ClearTimer(FirstErrorReactionTimer);
    }
    bFaceSighing = false;
}

void AGirlSaviorMusicalPlatesDisplay::DrawEditorDefaults()
{
    if (EntrancePreviewTier > 0)
    {
        DrawEntrancePreview(EntrancePreviewTier, false);
        return;
    }

    const int32 SlotCount = DisplayTier == 3 ? MaxSequenceSlots : FMath::Clamp(DisplayTier + 1, 2, 3);
    const EGirlSaviorMusicalPlateSymbol PlaceholderSequence[MaxSequenceSlots] = {};
    DrawSequence(MakeArrayView(PlaceholderSequence, SlotCount), INDEX_NONE, 0, INDEX_NONE, false, false,
        DisplayTier == 3 ? 3 : SlotCount);
}

void AGirlSaviorMusicalPlatesDisplay::ShowSequence(TConstArrayView<EGirlSaviorMusicalPlateSymbol> Sequence,
    int32 ActiveShowIndex, int32 EnteredCount, int32 ErrorStep, bool bRevealAll, bool bSolved, int32 FirstPhraseLength)
{
    bHasRuntimePresentation = true;
    DrawSequence(Sequence, ActiveShowIndex, EnteredCount, ErrorStep, bRevealAll, bSolved, FirstPhraseLength);
}

void AGirlSaviorMusicalPlatesDisplay::ShowEntrancePreview(int32 Tier, bool bRewardClaimed)
{
    bHasRuntimePresentation = true;
    DrawEntrancePreview(Tier, bRewardClaimed);
}

void AGirlSaviorMusicalPlatesDisplay::PlayFirstErrorReaction()
{
    bFaceSighing = true;
    DrawResonatorFace();
    GetWorldTimerManager().SetTimer(FirstErrorReactionTimer, this,
        &AGirlSaviorMusicalPlatesDisplay::EndFirstErrorReaction, 0.45f, false);
}

void AGirlSaviorMusicalPlatesDisplay::SetHintPlaque(const FVector& FloorLocation, bool bVisible)
{
    ClearAndTint(*HintPlaqueBacking, FLinearColor(0.055f, 0.045f, 0.032f));
    ClearAndTint(*HintPlaqueStrokes, FLinearColor(0.98f, 0.88f, 0.68f));
    if (!bVisible)
    {
        return;
    }

    const FVector Center = GetActorTransform().InverseTransformPosition(FloorLocation);
    AddPiece(*HintPlaqueBacking, Center + FVector(0, 0, 4), FVector(70, 65, 8));
    const FVector2D Hook[] = {{-13, -9}, {-8, -18}, {10, -18}, {16, -9}, {11, 0}, {0, 6}, {0, 11}};
    for (int32 Index = 1; Index < UE_ARRAY_COUNT(Hook); ++Index)
    {
        const FVector2D Delta = Hook[Index] - Hook[Index - 1];
        const FVector2D Midpoint = (Hook[Index] + Hook[Index - 1]) * 0.5;
        const FVector StrokeCenter = Center + FVector(Midpoint.X, Midpoint.Y, 10.0 + Index * 0.12);
        const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
        HintPlaqueStrokes->AddInstance(FTransform(FRotator(0, Yaw, 0), StrokeCenter,
            FVector(Delta.Size() + 5.0, 5.5, 3.0) / 100.0));
    }
    AddPiece(*HintPlaqueStrokes, Center + FVector(0, 21, 10), FVector(7, 7, 3));
}

void AGirlSaviorMusicalPlatesDisplay::EndFirstErrorReaction()
{
    bFaceSighing = false;
    DrawResonatorFace();
}

void AGirlSaviorMusicalPlatesDisplay::DrawResonatorFace()
{
    ClearAndTint(*FaceDetails, FLinearColor(0.055f, 0.038f, 0.027f));
    ClearAndTint(*FaceCheeks, FLinearColor(0.56f, 0.32f, 0.18f));
    for (const double Side : {-1.0, 1.0})
    {
        AddPiece(*FaceDetails, FVector(Side * 11.0, 66, 36), FVector(6, bFaceSighing ? 6 : 11, 3));
        AddPiece(*FaceCheeks, FVector(Side * 21.0, 79, 36),
            bFaceSighing ? FVector(17, 15, 8) : FVector(8, 6, 3));
    }
    AddPiece(*FaceDetails, FVector(0, 82, 36), bFaceSighing ? FVector(13, 14, 3) : FVector(12, 4, 3));
}

void AGirlSaviorMusicalPlatesDisplay::ClearDisplay()
{
    ClearAndTint(*StoneBacking, FLinearColor(0.20f, 0.145f, 0.09f));
    ClearAndTint(*TileRecesses, FLinearColor(0.042f, 0.036f, 0.029f));
    ClearAndTint(*LightStrokes, FLinearColor(0.98f, 0.86f, 0.60f));
    ClearAndTint(*EmptyDots, FLinearColor(0.23f, 0.20f, 0.15f));
    ClearAndTint(*FilledDots, FLinearColor(0.97f, 0.93f, 0.77f));
    ClearAndTint(*ErrorStrokes, FLinearColor(1.0f, 0.38f, 0.27f));
    FaceDetails->ClearInstances();
    FaceCheeks->ClearInstances();
}

bool AGirlSaviorMusicalPlatesDisplay::TryShowPipeOrgan(int32 SlotCount, int32 FirstPhraseLength)
{
    using namespace GirlSavior::PuzzleArt;
    const uint32 Seed = CosmeticSeed(TEXT("MusicalResonator"), GetActorLocation(),
        SlotCount * (MaxSequenceSlots + 1) + FirstPhraseLength, CosmeticRunId);
    if (!InstalledOrganSeed.IsSet() || InstalledOrganSeed.GetValue() != Seed)
    {
        InstalledOrganSeed.Reset();
        if (Install(*PipeOrgan, BuildMusicalResonator(Seed, SlotCount, FirstPhraseLength), Seed))
        {
            InstalledOrganSeed = Seed;
        }
    }
    PipeOrgan->SetVisibility(InstalledOrganSeed.IsSet());
    return InstalledOrganSeed.IsSet();
}

void AGirlSaviorMusicalPlatesDisplay::DrawSequence(TConstArrayView<EGirlSaviorMusicalPlateSymbol> Sequence,
    int32 ActiveShowIndex, int32 EnteredCount, int32 ErrorStep, bool bRevealAll, bool bSolved, int32 FirstPhraseLength)
{
    using namespace GirlSavior::PuzzleArt;
    ClearDisplay();
    const int32 SlotCount = FMath::Min(Sequence.Num(), MaxSequenceSlots);
    if (SlotCount == 0)
    {
        PipeOrgan->SetVisibility(false);
        return;
    }

    const bool bSplitPhrases = FirstPhraseLength > 0 && FirstPhraseLength < SlotCount;
    const double RowHalfSpanCm = ((SlotCount - 1) * MusicalSlotPitchCm + (bSplitPhrases ? MusicalPhraseGapCm : 0.0)) * 0.5;
    const auto SlotCenterX = [RowHalfSpanCm, bSplitPhrases, FirstPhraseLength](int32 Index)
    {
        return Index * MusicalSlotPitchCm - RowHalfSpanCm
            + (bSplitPhrases && Index >= FirstPhraseLength ? MusicalPhraseGapCm : 0.0);
    };
    const auto AddPhraseBacking = [this, &SlotCenterX](int32 FirstSlot, int32 LastSlot)
    {
        const double FirstX = SlotCenterX(FirstSlot);
        const double LastX = SlotCenterX(LastSlot);
        AddPiece(*StoneBacking, FVector((FirstX + LastX) * 0.5, 0, 19.0),
            FVector(LastX - FirstX + MusicalTileWidthCm + 14.0, 82.0, 38.0));
    };
    if (!TryShowPipeOrgan(SlotCount, FirstPhraseLength))
    {
        if (bSplitPhrases)
        {
            AddPhraseBacking(0, FirstPhraseLength - 1);
            AddPhraseBacking(FirstPhraseLength, SlotCount - 1);
        }
        else
        {
            AddPhraseBacking(0, SlotCount - 1);
        }
        AddPiece(*StoneBacking, FVector(0, 74, 17), FVector(67, 45, 34));
    }
    DrawResonatorFace();

    for (int32 Index = 0; Index < SlotCount; ++Index)
    {
        const double X = SlotCenterX(Index);
        const bool bHighlighted = Index == ActiveShowIndex || (bSolved && Index == SlotCount - 1);
        const double RaisedHeightCm = bHighlighted ? 4.0 : 0.0;
        if (bHighlighted)
        {
            AddPiece(*LightStrokes, FVector(X, -4.0, 38.5 + RaisedHeightCm), FVector(56.0, 62.0, 6.0));
        }
        AddPiece(*TileRecesses, FVector(X, -4.0, 42.0 + RaisedHeightCm), FVector(MusicalTileWidthCm, 58.0, 4.0));
        if (Index == ActiveShowIndex || bRevealAll || bSolved)
        {
            AGirlSaviorMusicalPlate::AddSymbol(*LightStrokes, Sequence[Index],
                FVector(X, -10.0, 46.0 + RaisedHeightCm), 19.0, 6.0);
        }

        const FVector ProgressCenterCm(X, 25.0, 46.0 + RaisedHeightCm);
        if (Index == ErrorStep)
        {
            AGirlSaviorMusicalPlate::AddCross(*ErrorStrokes, ProgressCenterCm, 10.0, 5.5);
        }
        else if (Index < EnteredCount || bSolved)
        {
            AddPiece(*FilledDots, ProgressCenterCm, FVector(14.0, 14.0, 2.0));
        }
        else
        {
            AddPiece(*EmptyDots, ProgressCenterCm, FVector(10.0, 10.0, 2.0));
        }
    }
}

void AGirlSaviorMusicalPlatesDisplay::DrawEntrancePreview(int32 Tier, bool bRewardClaimed)
{
    ResetErrorReaction();
    if (InstalledOrganSeed.IsSet())
    {
        PipeOrgan->ClearAllMeshSections();
        InstalledOrganSeed.Reset();
    }
    PipeOrgan->SetVisibility(false);
    ClearDisplay();
    AddPiece(*StoneBacking, FVector(0, 0, 4), FVector(148, 68, 8));
    AddPiece(*TileRecesses, FVector(0, 0, 8), FVector(137, 57, 4));
    if (!bRewardClaimed)
    {
        AddPiece(*LightStrokes, FVector(-31, -10, 12), FVector(55, 19, 3));
        AddPiece(*LightStrokes, FVector(-31, 11, 12), FVector(50, 20, 3));
        AddPiece(*LightStrokes, FVector(-31, 0, 14), FVector(12, 12, 3));
        AddPiece(*TileRecesses, FVector(-31, 0, 16), FVector(4, 6, 2));
    }

    const int32 TierStrokeCount = FMath::Clamp(Tier, 1, 3);
    for (int32 Index = 0; Index < TierStrokeCount; ++Index)
    {
        const double X = 37.0 + (Index - (TierStrokeCount - 1) * 0.5) * 13.0;
        AddPiece(*LightStrokes, FVector(X, 0, 12), FVector(7, 37, 3));
    }
    if (TierStrokeCount == 1)
    {
        AddPiece(*LightStrokes, FVector(37, -17, 13), FVector(19, 6, 3));
        AddPiece(*LightStrokes, FVector(37, 17, 13), FVector(19, 6, 3));
    }
}
