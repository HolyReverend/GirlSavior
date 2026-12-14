#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AGirlSaviorPuzzleInteractionPoint::AGirlSaviorPuzzleInteractionPoint()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    InteractionKind = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

    RequestSign = CreateDefaultSubobject<USceneComponent>(TEXT("RequestSign"));
    RequestSign->SetupAttachment(GetRootComponent());
    IntactVase = CreateDefaultSubobject<USceneComponent>(TEXT("IntactVase"));
    IntactVase->SetupAttachment(GetRootComponent());
    BrokenVase = CreateDefaultSubobject<USceneComponent>(TEXT("BrokenVase"));
    BrokenVase->SetupAttachment(GetRootComponent());

    const auto AddPiece = [this](const FName Name, USceneComponent* Parent, UStaticMesh* Mesh,
        const FVector& CenterCm, const FVector& SizeCm, const FRotator& Rotation, bool bCrack = false)
    {
        auto* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Piece->SetupAttachment(Parent);
        Piece->SetStaticMesh(Mesh);
        Piece->SetRelativeTransform(FTransform(Rotation, CenterCm, SizeCm / 100.0));
        Piece->SetCollisionProfileName(TEXT("NoCollision"));
        Piece->SetCanEverAffectNavigation(false);
        (bCrack ? CrackPieces : ClayPieces).Add(Piece);
    };

    AddPiece(TEXT("RequestPlaque"), RequestSign, Cube.Object, FVector(0, 0, 5), FVector(70, 56, 10), FRotator::ZeroRotator);
    AddPiece(TEXT("RequestCrackTop"), RequestSign, Cube.Object, FVector(-13, 3, 11), FVector(24, 7, 3), FRotator(0, 25, 0), true);
    AddPiece(TEXT("RequestCrackMiddle"), RequestSign, Cube.Object, FVector(0, 0, 11), FVector(21, 7, 3), FRotator(0, -57, 0), true);
    AddPiece(TEXT("RequestCrackBottom"), RequestSign, Cube.Object, FVector(13, -3, 11), FVector(24, 7, 3), FRotator(0, 25, 0), true);

    AddPiece(TEXT("VaseBody"), IntactVase, Sphere.Object, FVector(0, 0, 36), FVector(69, 69, 70), FRotator::ZeroRotator);
    AddPiece(TEXT("VaseNeck"), IntactVase, Cylinder.Object, FVector(0, 0, 66), FVector(24, 24, 25), FRotator::ZeroRotator);
    AddPiece(TEXT("VaseRim"), IntactVase, Cylinder.Object, FVector(0, 0, 80), FVector(36, 36, 8), FRotator::ZeroRotator);
    AddPiece(TEXT("VaseMouth"), IntactVase, Cylinder.Object, FVector(0, 0, 84), FVector(20, 20, 2), FRotator::ZeroRotator, true);
    AddPiece(TEXT("VaseCrackTop"), IntactVase, Cube.Object, FVector(-19, 17, 61), FVector(19, 7, 5), FRotator(25, 36, 0), true);
    AddPiece(TEXT("VaseCrackMiddle"), IntactVase, Cube.Object, FVector(-26, 18, 53), FVector(19, 7, 5), FRotator(67, -20, 0), true);
    AddPiece(TEXT("VaseCrackBottom"), IntactVase, Cube.Object, FVector(-30, 17, 43), FVector(17, 7, 5), FRotator(60, 33, 0), true);

    AddPiece(TEXT("BrokenNeck"), BrokenVase, Cylinder.Object, FVector(23, 12, 14), FVector(24, 24, 40), FRotator(72, -24, 0));
    AddPiece(TEXT("BrokenBodyLeft"), BrokenVase, Cube.Object, FVector(-25, 15, 11), FVector(35, 18, 11), FRotator(15, -29, 11));
    AddPiece(TEXT("BrokenBodyRight"), BrokenVase, Cube.Object, FVector(4, -26, 9), FVector(27, 21, 10), FRotator(7, 26, 16));
    AddPiece(TEXT("BrokenBodyChip"), BrokenVase, Cube.Object, FVector(-32, -19, 5), FVector(14, 12, 6), FRotator(-7, 49, 15));
}

void AGirlSaviorPuzzleInteractionPoint::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyPuzzleVisual(false);
}

FVector AGirlSaviorPuzzleInteractionPoint::GetFloorCueLocation() const
{
    return GetActorLocation() + FVector(0, 0, FloorOffsetFromPointCm);
}

void AGirlSaviorPuzzleInteractionPoint::InstallPuzzleArt(FGuid RunId)
{
    using namespace GirlSavior::PuzzleArt;
    if (bMarkedVase ? IsValid(IntactVaseArt) && IsValid(BrokenVaseArt) && IsValid(VaseMarkArt) : IsValid(RequestArt))
    {
        return;
    }

    const uint32 Seed = CosmeticSeed(SourceId, GetFloorCueLocation(), 0, RunId);
    const auto Mount = [&](USceneComponent* Parent, const FMesh& Mesh, FName Tag)
    {
        auto* Art = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
        Art->SetupAttachment(Parent);
        Art->SetRelativeRotation(FRotator(0, -GetActorRotation().Yaw, 0));
        Configure(*Art);
        Art->ComponentTags.Add(Tag);
        if (Install(*Art, Mesh, Seed))
        {
            Art->RegisterComponent();
            if (Art->IsRegistered()) { return Art; }
        }
        Art->DestroyComponent();
        return static_cast<UProceduralMeshComponent*>(nullptr);
    };

    FMesh Mesh;
    if (bMarkedVase)
    {
        if (!IsValid(IntactVaseArt))
        {
            BuildVase(Mesh, false, Seed);
            IntactVaseArt = Mount(IntactVase, Mesh, TEXT("PuzzleVaseIntact"));
            Mesh = {};
        }
        if (!IsValid(BrokenVaseArt))
        {
            BuildVase(Mesh, true, Seed);
            BrokenVaseArt = Mount(BrokenVase, Mesh, TEXT("PuzzleVaseBroken"));
        }
        if (!IsValid(VaseMarkArt))
        {
            FMesh Mark;
            BuildVaseMark(Mark);
            VaseMarkArt = Mount(IntactVase, Mark, TEXT("PuzzleVaseMark"));
            if (IsValid(VaseMarkArt))
            {
                const FRotator FacingCamera(45, 45 - GetActorRotation().Yaw, 0);
                const FVector Centre(0, 0, 124);
                VaseMarkArt->SetRelativeLocationAndRotation(
                    Centre - FacingCamera.RotateVector(FVector(0, 0, 12.5)), FacingCamera);
                VaseMarkArt->SetCastShadow(false);
            }
        }
    }
    else
    {
        BuildRequestPlaque(Mesh, Seed);
        RequestArt = Mount(RequestSign, Mesh, TEXT("PuzzleVaseRequest"));
    }
}

void AGirlSaviorPuzzleInteractionPoint::ApplyPuzzleVisual(bool bPuzzleSolved)
{
    SetActorTickEnabled(false);
    VaseTipSeconds = 0.f;
    VasePose = bPuzzleSolved ? EVasePose::Broken : EVasePose::Standing;
    if (IsValid(IntactVaseArt))
    {
        IntactVaseArt->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(0, -GetActorRotation().Yaw, 0));
    }
    const FVector OffsetFromAnchor(0, 0, FloorOffsetFromPointCm);
    RequestSign->SetRelativeLocation(OffsetFromAnchor);
    IntactVase->SetRelativeLocation(OffsetFromAnchor);
    BrokenVase->SetRelativeLocation(OffsetFromAnchor);
    RequestSign->SetVisibility(!bMarkedVase && !bPuzzleSolved, true);
    IntactVase->SetVisibility(bMarkedVase && !bPuzzleSolved, true);
    BrokenVase->SetVisibility(bMarkedVase && bPuzzleSolved, true);

    const auto UpdateBlockout = [&](const TArray<TObjectPtr<UStaticMeshComponent>>& Pieces, FLinearColor Color)
    {
        for (UStaticMeshComponent* Piece : Pieces)
        {
            const auto* Parent = Piece->GetAttachParent();
            const bool bReplaced = Parent == RequestSign ? IsValid(RequestArt)
                : Parent == IntactVase ? IsValid(IntactVaseArt) : IsValid(BrokenVaseArt);
            if (bReplaced)
            {
                Piece->SetVisibility(false);
                continue;
            }
            if (!Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0)))
            {
                if (auto* Material = Piece->CreateDynamicMaterialInstance(0))
                {
                    Material->SetVectorParameterValue(TEXT("Color"), Color);
                }
            }
        }
    };
    UpdateBlockout(ClayPieces, FLinearColor(0.78f, 0.31f, 0.13f));
    UpdateBlockout(CrackPieces, FLinearColor(0.025f, 0.019f, 0.014f));
}

void AGirlSaviorPuzzleInteractionPoint::PlayVaseTip()
{
    if (!bMarkedVase || VasePose != EVasePose::Broken || !IsValid(IntactVaseArt) || !IsValid(BrokenVaseArt)) { return; }
    VasePose = EVasePose::Tipping;
    BrokenVase->SetVisibility(false, true);
    IntactVase->SetVisibility(true);
    IntactVaseArt->SetVisibility(true);
    SetActorTickEnabled(true);
}

void AGirlSaviorPuzzleInteractionPoint::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (VasePose != EVasePose::Tipping) { SetActorTickEnabled(false); return; }
    constexpr float TipDurationSeconds = .32f;
    VaseTipSeconds += DeltaSeconds;
    if (VaseTipSeconds >= TipDurationSeconds || !IsValid(IntactVaseArt))
    {
        ApplyPuzzleVisual(true);
        return;
    }

    // Pivot on the foot's forward edge until the rounded belly strikes the floor.
    const double Progress = VaseTipSeconds / TipDurationSeconds;
    const FQuat Tip = FRotator(-65. * Progress * (.35 + .65 * Progress), 0, 0).Quaternion();
    const FVector Pivot(18, 0, 0);
    const FQuat ToAnchor = FRotator(0, -GetActorRotation().Yaw, 0).Quaternion();
    IntactVaseArt->SetRelativeLocationAndRotation(ToAnchor.RotateVector(Pivot - Tip.RotateVector(Pivot)), ToAnchor * Tip);
}

void AGirlSaviorPuzzleInteractionPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (VasePose == EVasePose::Tipping) { ApplyPuzzleVisual(true); }
    Super::EndPlay(EndPlayReason);
}
