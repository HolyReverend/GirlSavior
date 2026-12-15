#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDisplay.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expeditions/Puzzles/Presentation/MusicalPuzzleArt.h"
#include "Expeditions/Puzzles/MusicalPlateTiming.h"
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
    UMaterialInterface* CueMaterial = GirlSavior::PuzzleArt::MusicalCueMaterial();
    const auto CreatePieces = [this,CueMaterial](const FName Name, UStaticMesh* Shape)
    {
        auto* Pieces = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
        Pieces->SetupAttachment(GetRootComponent());
        Pieces->SetMobility(EComponentMobility::Movable);
        Pieces->SetStaticMesh(Shape);
        Pieces->SetMaterial(0, CueMaterial);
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
    ErrorStrokes = CreatePieces(TEXT("ErrorStrokes"), Cylinder.Object);
    FaceDetails = CreatePieces(TEXT("FaceDetails"), Cylinder.Object);
    FaceCheeks = CreatePieces(TEXT("FaceCheeks"), Cylinder.Object);
    HintPlaqueBacking = CreatePieces(TEXT("HintPlaqueBacking"), Cylinder.Object);
    HintPlaqueStrokes = CreatePieces(TEXT("HintPlaqueStrokes"), Cube.Object);
    PipeOrgan = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PipeOrgan"));
    SecondOrganBank = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SecondOrganBank"));
    for (UProceduralMeshComponent* Bank : {PipeOrgan.Get(), SecondOrganBank.Get()})
    {
        Bank->SetupAttachment(GetRootComponent());
        GirlSavior::PuzzleArt::Configure(*Bank);
    }
}

void AGirlSaviorMusicalPlatesDisplay::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ReconcileCueMaterials();
    if (!bHasRuntimePresentation)
    {
        DrawEditorDefaults();
    }
}

void AGirlSaviorMusicalPlatesDisplay::ReconcileCueMaterials()
{
    // Placed previews may have serialized the old base material. Keep any already projected cue tint.
    if (UMaterialInterface* Cue = GirlSavior::PuzzleArt::MusicalCueMaterial())
    {
        for (UInstancedStaticMeshComponent* Piece : {StoneBacking.Get(), TileRecesses.Get(), LightStrokes.Get(),
            EmptyDots.Get(), FilledDots.Get(), ErrorStrokes.Get(), FaceDetails.Get(), FaceCheeks.Get(),
            HintPlaqueBacking.Get(), HintPlaqueStrokes.Get()})
        {
            UMaterialInterface* Current = Piece->GetMaterial(0);
            const auto* Dynamic = Cast<UMaterialInstanceDynamic>(Current);
            if (Current == Cue || (Dynamic && Dynamic->Parent == Cue && Dynamic->GetOuter() == Piece)) { continue; }
            FLinearColor Tint = FLinearColor::White;
            const bool bHadTint = Current && Current->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Tint")), Tint);
            Piece->SetMaterial(0,Cue);
            if (bHadTint)
            {
                if (auto* Bound = Piece->CreateDynamicMaterialInstance(0))
                {
                    Bound->SetVectorParameterValue(TEXT("Tint"),Tint);
                }
            }
        }
    }
}

void AGirlSaviorMusicalPlatesDisplay::BeginPlay()
{
    Super::BeginPlay();
    ReconcileCueMaterials();
    if (!bHasRuntimePresentation)
    {
        DrawEditorDefaults();
    }
}

void AGirlSaviorMusicalPlatesDisplay::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(KeyTimer);
    GetWorldTimerManager().ClearTimer(HintTimer);
    ResetErrorReaction();
    Super::EndPlay(EndPlayReason);
}

void AGirlSaviorMusicalPlatesDisplay::ResetErrorReaction()
{
    if (FirstErrorReactionTimer.IsValid())
    {
        GetWorldTimerManager().ClearTimer(FirstErrorReactionTimer);
    }
    if (CheekInflation > 0.)
    {
        CheekInflation = 0.;
        DrawResonatorFace();
    }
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
        DisplayTier == 3 ? 3 : SlotCount, true);
}

void AGirlSaviorMusicalPlatesDisplay::ShowSequence(TConstArrayView<EGirlSaviorMusicalPlateSymbol> Sequence,
    int32 ActiveShowIndex, int32 EnteredCount, int32 ErrorStep, bool bRevealAll, bool bSolved, int32 FirstPhraseLength,
    bool bInstant, bool bRecovering)
{
    bHasRuntimePresentation = true;
    if (bInstant) { ReconcileCueMaterials(); }
    DrawSequence(Sequence, ActiveShowIndex, EnteredCount, ErrorStep, bRevealAll, bSolved, FirstPhraseLength, bInstant, bRecovering);
}

void AGirlSaviorMusicalPlatesDisplay::ShowEntrancePreview(int32 Tier, bool bRewardClaimed)
{
    bHasRuntimePresentation = true;
    DrawEntrancePreview(Tier, bRewardClaimed);
}

void AGirlSaviorMusicalPlatesDisplay::PlayFirstErrorReaction()
{
    SighStartSeconds = GetWorld()->GetTimeSeconds();
    GetWorldTimerManager().SetTimer(FirstErrorReactionTimer, this,
        &AGirlSaviorMusicalPlatesDisplay::UpdateFirstErrorReaction, 1.f / 60.f, true);
    UpdateFirstErrorReaction();
}

void AGirlSaviorMusicalPlatesDisplay::UpdateFirstErrorReaction()
{
    const double Elapsed = GetWorld()->GetTimeSeconds() - SighStartSeconds;
    if (Elapsed >= .45)
    {
        ResetErrorReaction();
        return;
    }
    CheekInflation = Elapsed < .13 ? .2 + .8 * FMath::SmoothStep(0., .13, Elapsed)
        : 1. - FMath::SmoothStep(.18, .45, Elapsed);
    DrawResonatorFace();
}

FVector AGirlSaviorMusicalPlatesDisplay::HintOrnamentLocalCm(int32 SlotCount)
{
    return GirlSavior::PuzzleArt::MusicalHintAnchorCm(SlotCount);
}

void AGirlSaviorMusicalPlatesDisplay::SetHintOrnamentVisible(bool bVisible, bool bInstant)
{
    if (!bInstant && bVisible == bHintVisible)
    {
        return;
    }
    bHintVisible = bVisible;
    if (bInstant || !GetWorld() || !GetWorld()->IsGameWorld())
    {
        if (HintTimer.IsValid()) { GetWorldTimerManager().ClearTimer(HintTimer); }
        HintAmount = bVisible ? 1. : 0.;
        DrawHintOrnament();
        return;
    }
    InitialHintAmount = HintAmount;
    HintStartSeconds = GetWorld()->GetTimeSeconds();
    GetWorldTimerManager().SetTimer(HintTimer, this, &AGirlSaviorMusicalPlatesDisplay::UpdateHintOrnament, 1.f/60.f, true);
}

void AGirlSaviorMusicalPlatesDisplay::UpdateHintOrnament()
{
    const double Elapsed = GetWorld()->GetTimeSeconds() - HintStartSeconds;
    const double Alpha = FMath::SmoothStep(0., double(GirlSavior::MusicalPlates::TransitionSeconds), Elapsed);
    HintAmount = FMath::Lerp(InitialHintAmount, bHintVisible ? 1. : 0., Alpha);
    if (Alpha >= 1.)
    {
        GetWorldTimerManager().ClearTimer(HintTimer);
    }
    DrawHintOrnament();
}

void AGirlSaviorMusicalPlatesDisplay::DrawHintOrnament()
{
    ClearAndTint(*HintPlaqueBacking, FLinearColor(.012f,.008f,.006f));
    ClearAndTint(*HintPlaqueStrokes, FLinearColor(1.85f,1.08f,.23f));
    if (HintAmount <= .001 || !bShowingRow)
    {
        return;
    }
    const FVector Center = HintOrnamentLocalCm(Keys.Num()) + FVector(0,0,36.);
    const double Diameter = 43.*HintAmount;
    AddPiece(*HintPlaqueBacking, Center, FVector(Diameter,Diameter,1.5));
    const auto Stroke = [&](double X, double Y, double Width, double Height, double Yaw, double Z)
    {
        HintPlaqueStrokes->AddInstance(FTransform(FRotator(0,Yaw,0),
            Center+FVector(X*HintAmount,Y*HintAmount,Z), FVector(Width*HintAmount,Height*HintAmount,2.)/100.));
    };
    Stroke(-5,9,15,8,-20,1.5);
    Stroke(-5,9,10,12,-20,1.6);
    Stroke(1,-2,4.8,25,0,1.7);
    Stroke(6,-10,14,5,28,1.8);
    Stroke(11,-6,5,8,-10,1.9);
}

void AGirlSaviorMusicalPlatesDisplay::DrawResonatorFace()
{
    const int32 FaceCount = InstalledOrganSeed.IsSet() ? Keys.Num() : 0;
    const bool bNewFaces = FaceDetails->GetInstanceCount() != FaceCount*3 || FaceCheeks->GetInstanceCount() != FaceCount*2;
    if (bNewFaces)
    {
        ClearAndTint(*FaceDetails, FLinearColor(.025f, .016f, .013f));
        ClearAndTint(*FaceCheeks, FLinearColor(.40f, .18f, .09f));
    }
    for (int32 Slot = 0; Slot < FaceCount; ++Slot)
    {
        const double Puff = CheekInflation;
        const double Open = FMath::Max(Keys[Slot].Singing, Puff);
        const FTransform Pose = GirlSavior::PuzzleArt::ChoirMaskTransform(Slot, FaceCount);
        const auto SetInlay = [&](UInstancedStaticMeshComponent& Pieces, int32 Index, FVector Center, FVector Size)
        {
            const FRotator Rotation(0,0,90);
            const FTransform Placement = FTransform(Rotation, Center, Size/100.) * Pose;
            if (bNewFaces)
            {
                Pieces.AddInstance(Placement);
            }
            else
            {
                Pieces.UpdateInstanceTransform(Index, Placement, false, Index == Pieces.GetInstanceCount()-1);
            }
        };
        for (int32 Eye = 0; Eye < 2; ++Eye)
        {
            const double Side = Eye == 0 ? -1. : 1.;
            SetInlay(*FaceDetails, Slot*3+Eye, FVector(Side*11,16,4), FVector(11,3.8+2.6*Open-4*Puff,3));
            SetInlay(*FaceCheeks, Slot*2+Eye, FVector(Side*15,14.7,-7), FVector(5+13*Puff,4+12*Puff,3+14*Puff));
        }
        SetInlay(*FaceDetails, Slot*3+2, FVector(0,17,-16), FVector(12+2*Open,4+12*Open,3.5));
    }
}

void AGirlSaviorMusicalPlatesDisplay::ClearDisplay()
{
    ClearAndTint(*StoneBacking, FLinearColor(0.20f, 0.145f, 0.09f));
    ClearAndTint(*LightStrokes, FLinearColor(0.98f, 0.86f, 0.60f));
    ClearAndTint(*EmptyDots, FLinearColor(0.23f, 0.20f, 0.15f));
    ClearAndTint(*FilledDots, FLinearColor(0.97f, 0.93f, 0.77f));
    ClearAndTint(*ErrorStrokes, FLinearColor(.55f, .061f, .031f));
}

bool AGirlSaviorMusicalPlatesDisplay::TryShowPipeOrgan(int32 SlotCount, int32 FirstPhraseLength)
{
    using namespace GirlSavior::PuzzleArt;
    const uint32 Seed = CosmeticSeed(TEXT("MusicalResonator"), GetActorLocation(),
        SlotCount * (MaxSequenceSlots + 1) + FirstPhraseLength, CosmeticRunId);
    const bool bSplit = SlotCount == 6;
    if (!InstalledOrganSeed.IsSet() || InstalledOrganSeed.GetValue() != Seed)
    {
        const FMesh First = BuildMusicalOrganBank(Seed, SlotCount, FirstPhraseLength, 0);
        const FMesh Second = bSplit ? BuildMusicalOrganBank(Seed, SlotCount, FirstPhraseLength, 1) : FMesh{};
        if (!First.IsValid() || (bSplit && !Second.IsValid())
            || !InstallMusicalSurface(*PipeOrgan, First, Seed)
            || (bSplit && !InstallMusicalSurface(*SecondOrganBank, Second, Seed)))
        {
            return false;
        }
        if (!bSplit) { SecondOrganBank->ClearAllMeshSections(); }
        InstalledOrganSeed = Seed;
    }
    UMaterialInterface* Finish = MusicalSurfaceMaterial();
    if (!Finish) { return false; }
    if (PipeOrgan->GetMaterial(0) != Finish) { PipeOrgan->SetMaterial(0, Finish); }
    if (bSplit && SecondOrganBank->GetMaterial(0) != Finish) { SecondOrganBank->SetMaterial(0, Finish); }
    PipeOrgan->SetVisibility(true);
    SecondOrganBank->SetVisibility(bSplit);
    return true;
}

void AGirlSaviorMusicalPlatesDisplay::DrawSequence(TConstArrayView<EGirlSaviorMusicalPlateSymbol> Sequence,
    int32 ActiveShowIndex, int32 EnteredCount, int32 ErrorStep, bool bRevealAll, bool bSolved, int32 FirstPhraseLength,
    bool bInstant, bool bRecovering)
{
    using namespace GirlSavior::PuzzleArt;
    const int32 SlotCount = FMath::Min(Sequence.Num(), MaxSequenceSlots);
    const bool bNewRow = !bShowingRow || Keys.Num() != SlotCount;
    if (SlotCount > 0 && !TryShowPipeOrgan(SlotCount, FirstPhraseLength)) { return; }
    if (SlotCount == 0)
    {
        if (KeyTimer.IsValid()) { GetWorldTimerManager().ClearTimer(KeyTimer); }
        ResetErrorReaction();
        ClearDisplay();
        Keys.Reset();
        TileRecesses->ClearInstances();
        FaceDetails->ClearInstances();
        FaceCheeks->ClearInstances();
        PipeOrgan->SetVisibility(false);
        SecondOrganBank->SetVisibility(false);
        bShowingRow = false;
        SetHintOrnamentVisible(false, true);
        return;
    }
    Notes.Reset();
    Notes.Append(Sequence.GetData(), SlotCount);
    if (bNewRow)
    {
        ClearDisplay();
        ClearAndTint(*TileRecesses, FLinearColor(.042f, .036f, .029f));
        Keys.Reset();
        Keys.SetNum(SlotCount);
        TargetKeys.Reset();
        TargetKeys.SetNum(SlotCount);
        bShowingRow = true;
        DrawHintOrnament();
    }
    bool bChanged = bNewRow;
    for (int32 Index = 0; Index < SlotCount; ++Index)
    {
        const bool bPlaying = Index == ActiveShowIndex;
        FKeyPose Goal;
        Goal.Singing = bPlaying ? 1. : 0.;
        Goal.Raised = bPlaying || (bSolved && Index == SlotCount-1) ? 1. : 0.;
        Goal.Progress = Index < EnteredCount || bSolved ? 1. : 0.;
        Goal.Reveal = bPlaying || Index < EnteredCount || bRevealAll || bSolved ? 1. : 0.;
        Goal.Error = Index == ErrorStep ? (bRecovering ? 1. : .6) : 0.;
        bChanged |= !(TargetKeys[Index] == Goal);
        TargetKeys[Index] = Goal;
    }
    if (bInstant || bNewRow || !GetWorld() || !GetWorld()->IsGameWorld())
    {
        if (KeyTimer.IsValid()) { GetWorldTimerManager().ClearTimer(KeyTimer); }
        Keys = TargetKeys;
        DrawKeys();
    }
    else if (bChanged)
    {
        InitialKeys = Keys;
        TransitionStart = GetWorld()->GetTimeSeconds();
        GetWorldTimerManager().SetTimer(KeyTimer, this, &AGirlSaviorMusicalPlatesDisplay::UpdateKeys, 1.f/60.f, true);
    }
}

void AGirlSaviorMusicalPlatesDisplay::UpdateKeys()
{
    const double Elapsed = GetWorld()->GetTimeSeconds() - TransitionStart;
    const double Alpha = FMath::SmoothStep(0., double(GirlSavior::MusicalPlates::TransitionSeconds), Elapsed);
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        const FKeyPose& Start = InitialKeys[Index];
        const FKeyPose& End = TargetKeys[Index];
        FKeyPose& Pose = Keys[Index];
        Pose.Singing = FMath::Lerp(Start.Singing, End.Singing, Alpha);
        Pose.Raised = FMath::Lerp(Start.Raised, End.Raised, Alpha);
        Pose.Progress = FMath::Lerp(Start.Progress, End.Progress, Alpha);
        Pose.Reveal = FMath::Lerp(Start.Reveal, End.Reveal, Alpha);
        Pose.Error = FMath::Lerp(Start.Error, End.Error, Alpha);
    }
    if (Alpha >= 1.)
    {
        Keys = TargetKeys;
        GetWorldTimerManager().ClearTimer(KeyTimer);
    }
    DrawKeys();
}

void AGirlSaviorMusicalPlatesDisplay::DrawKeys()
{
    using namespace GirlSavior::PuzzleArt;
    DrawResonatorFace();
    LightStrokes->ClearInstances();
    FilledDots->ClearInstances();
    ErrorStrokes->ClearInstances();
    const int32 SlotCount = Keys.Num();
    const bool bNewRow = TileRecesses->GetInstanceCount() == 0;
    const double Gap = SlotCount == 6 ? MusicalPhraseGapCm : 0.;
    for (int32 Index = 0; Index < SlotCount; ++Index)
    {
        const double X = (Index-(SlotCount-1)*.5)*MusicalSlotPitchCm + (Index < 3 ? -.5 : .5)*Gap;
        const FKeyPose& Pose = Keys[Index];
        const double Lift = 5.*Pose.Raised - 1.4*Pose.Error;
        if (Pose.Raised > .01)
        {
            AddPiece(*LightStrokes, FVector(X,-4,37.4+Lift), FVector(52.+7.*Pose.Raised,58.+8.*Pose.Raised,6));
        }
        const FTransform Tile(FRotator::ZeroRotator, FVector(X,-4,42.+Lift), FVector(MusicalTileWidthCm,58,4)/100.);
        if (bNewRow)
        {
            TileRecesses->AddInstance(Tile);
            AddPiece(*TileRecesses, FVector(X,37,42), FVector(30,24,4));
            AddPiece(*EmptyDots, FVector(X,37,44.5), FVector(9,9,1));
        }
        else
        {
            TileRecesses->UpdateInstanceTransform(Index*2,Tile,false,Index == SlotCount-1);
        }
        if (Pose.Reveal > .01)
        {
            AGirlSaviorMusicalPlate::AddSymbol(*LightStrokes, Notes[Index],
                FVector(X,-9,46.+Lift), 19.*Pose.Reveal, 6.5*Pose.Reveal);
        }
        if (Pose.Error > .01)
        {
            AddPiece(*ErrorStrokes, FVector(X,37,45.3), FVector(23.*Pose.Error,12.*Pose.Error,1.3));
        }
        else if (Pose.Progress > .01)
        {
            const double Width = 17.*Pose.Progress;
            AddPiece(*FilledDots, FVector(X,37,45.+Pose.Progress), FVector(Width,Width,2.));
        }
    }
}

void AGirlSaviorMusicalPlatesDisplay::DrawEntrancePreview(int32 Tier, bool bRewardClaimed)
{
    if (KeyTimer.IsValid()) { GetWorldTimerManager().ClearTimer(KeyTimer); }
    ResetErrorReaction();
    SetHintOrnamentVisible(false, true);
    if (InstalledOrganSeed.IsSet())
    {
        PipeOrgan->ClearAllMeshSections();
        SecondOrganBank->ClearAllMeshSections();
        InstalledOrganSeed.Reset();
    }
    PipeOrgan->SetVisibility(false);
    SecondOrganBank->SetVisibility(false);
    ClearDisplay();
    bShowingRow = false;
    ClearAndTint(*TileRecesses, FLinearColor(.042f, .036f, .029f));
    FaceDetails->ClearInstances();
    FaceCheeks->ClearInstances();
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
