#include "Expeditions/Loot/GirlSaviorLootCache.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float OpeningDurationSeconds = 0.25f;
constexpr float OpenAngleDegrees = 105.0f;
}

AGirlSaviorLootCache::AGirlSaviorLootCache()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    InteractionKind = EGirlSaviorExpeditionInteractionKind::LootCache;
    InteractionVolume->SetRelativeLocation(FVector(45, 0, 60));
    InteractionVolume->InitBoxExtent(FVector(31, 43, 60));
    LidHinge = CreateDefaultSubobject<USceneComponent>(TEXT("LidHinge"));
    LidHinge->SetupAttachment(GetRootComponent());
    LidHinge->SetRelativeLocation(FVector(-32.5, 0, 42));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    const auto MakeBox = [this](FName Name, USceneComponent* Parent, const FVector& CenterCm, const FVector& SizeCm,
        TArray<TObjectPtr<UStaticMeshComponent>>& Parts)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(Parent);
        Part->SetStaticMesh(Cube.Object);
        Part->SetRelativeLocation(CenterCm);
        Part->SetRelativeScale3D(SizeCm / 100.0);
        Part->SetCollisionProfileName(TEXT("NoCollision"));
        Part->SetCanEverAffectNavigation(false);
        Parts.Add(Part);
    };
    MakeBox(TEXT("ChestFloor"), GetRootComponent(), FVector(0, 0, 3), FVector(65, 100, 6), WoodVisuals);
    MakeBox(TEXT("FrontWall"), GetRootComponent(), FVector(29.5, 0, 24), FVector(6, 100, 36), WoodVisuals);
    MakeBox(TEXT("BackWall"), GetRootComponent(), FVector(-29.5, 0, 24), FVector(6, 100, 36), WoodVisuals);
    MakeBox(TEXT("LeftWall"), GetRootComponent(), FVector(0, -47, 24), FVector(53, 6, 36), WoodVisuals);
    MakeBox(TEXT("RightWall"), GetRootComponent(), FVector(0, 47, 24), FVector(53, 6, 36), WoodVisuals);
    MakeBox(TEXT("Lid"), LidHinge, FVector(32.5, 0, 5.5), FVector(65, 100, 11), WoodVisuals);
    MakeBox(TEXT("LeftBand"), LidHinge, FVector(32.5, -29, 12), FVector(63, 9, 2), MetalVisuals);
    MakeBox(TEXT("RightBand"), LidHinge, FVector(32.5, 29, 12), FVector(63, 9, 2), MetalVisuals);
    MakeBox(TEXT("Clasp"), LidHinge, FVector(66.5, 0, 0), FVector(3, 24, 13), MetalVisuals);
    MakeBox(TEXT("RearHingeTrim"), GetRootComponent(), FVector(-33, 0, 40), FVector(2, 61, 4), MetalVisuals);
}

void AGirlSaviorLootCache::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyVisualMaterials();
}

void AGirlSaviorLootCache::BeginPlay()
{
    Super::BeginPlay();
    ApplyVisualMaterials();
}

FVector AGirlSaviorLootCache::GetInteractionTraceAnchor() const
{
    return InteractionVolume->GetComponentLocation();
}

void AGirlSaviorLootCache::ApplyVisualMaterials()
{
    if (WoodMaterial)
    {
        for (UStaticMeshComponent* Part : WoodVisuals)
        {
            Part->SetMaterial(0, WoodMaterial);
        }
    }
    if (MetalMaterial)
    {
        for (UStaticMeshComponent* Part : MetalVisuals)
        {
            Part->SetMaterial(0, MetalMaterial);
        }
    }
}

void AGirlSaviorLootCache::ApplyOpenedVisual(bool bOpened, bool bAnimate)
{
    if (bOpened && bAnimate && bOpeningRequested)
    {
        return;
    }

    const bool bShouldAnimate = bOpened && bAnimate;
    bOpeningRequested = bOpened;
    OpeningSeconds = bOpened && !bShouldAnimate ? OpeningDurationSeconds : 0.0f;
    SetLidProgress(OpeningSeconds / OpeningDurationSeconds);
    SetActorTickEnabled(bShouldAnimate);
    OnOpenedVisualChanged(bOpened, bShouldAnimate);
}

void AGirlSaviorLootCache::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    OpeningSeconds = FMath::Min(OpeningSeconds + DeltaSeconds, OpeningDurationSeconds);
    SetLidProgress(OpeningSeconds / OpeningDurationSeconds);
    if (OpeningSeconds >= OpeningDurationSeconds)
    {
        SetActorTickEnabled(false);
    }
}

void AGirlSaviorLootCache::SetLidProgress(float Progress)
{
    LidHinge->SetRelativeRotation(FRotator(FMath::InterpEaseInOut(0.0f, OpenAngleDegrees, Progress, 2.0f), 0, 0));
}
