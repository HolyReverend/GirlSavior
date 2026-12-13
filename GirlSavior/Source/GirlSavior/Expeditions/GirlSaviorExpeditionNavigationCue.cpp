#include "Expeditions/GirlSaviorExpeditionNavigationCue.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr double CubeWidthCm = 100.0;
constexpr double PlateCenterHeightCm = 5.0;
constexpr double StrokeCenterHeightCm = 10.0;
constexpr int32 MaxGlyphStrokes = 12; // Six for rescue, four for the lock, two for the branch.
const FName TintParameter(TEXT("Tint"));

void SetCubeDimensions(UStaticMeshComponent& Cube, const FVector& CenterCm, const FVector& SizeCm, double YawDegrees)
{
    Cube.SetRelativeLocationAndRotation(CenterCm, FRotator(0.0, YawDegrees, 0.0));
    Cube.SetRelativeScale3D(SizeCm / CubeWidthCm);
}
}

AGirlSaviorExpeditionNavigationCue::AGirlSaviorExpeditionNavigationCue()
{
    PrimaryActorTick.bCanEverTick = false;
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FloorAnchor")));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> CueMaterial(
        TEXT("/Game/Art/Materials/Expeditions/M_ExpeditionHearthWard.M_ExpeditionHearthWard"));

    const auto CreateVisualCube = [this](FName Name)
    {
        auto* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Mesh->SetupAttachment(GetRootComponent());
        Mesh->SetStaticMesh(Cube.Object);
        Mesh->SetMaterial(0, CueMaterial.Object);
        Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetVisibility(false);
        return Mesh;
    };

    CuePlate = CreateVisualCube(TEXT("CuePlate"));
    BranchPlate = CreateVisualCube(TEXT("BranchPlate"));
    for (int32 Index = 0; Index < MaxGlyphStrokes; ++Index)
    {
        GlyphStrokes.Add(CreateVisualCube(FName(*FString::Printf(TEXT("GlyphStroke%d"), Index))));
    }
}

void AGirlSaviorExpeditionNavigationCue::SetCue(EGirlSaviorNavigationCueKind Kind, bool bAvailable, bool bAtDestination)
{
    if (!bShowDestination || CueKind != Kind || bCueAvailable != bAvailable || bCueAtDestination != bAtDestination)
    {
        bHasPresentation = true;
        bShowDestination = true;
        CueKind = Kind;
        bCueAvailable = bAvailable;
        bCueAtDestination = bAtDestination;
        RefreshCuePresentation();
    }
    SetActorHiddenInGame(false);
}

void AGirlSaviorExpeditionNavigationCue::SetBranchMotif(bool bRisk)
{
    if (!bHasBranchMotif || bBranchIsRisk != bRisk)
    {
        bHasBranchMotif = true;
        bBranchIsRisk = bRisk;
        if (bHasPresentation)
        {
            RefreshCuePresentation();
        }
    }
}

void AGirlSaviorExpeditionNavigationCue::ShowBranchOnly()
{
    if (!bHasBranchMotif)
    {
        SetActorHiddenInGame(true);
        return;
    }
    if (!bHasPresentation || bShowDestination)
    {
        bHasPresentation = true;
        bShowDestination = false;
        RefreshCuePresentation();
    }
    SetActorHiddenInGame(false);
}

void AGirlSaviorExpeditionNavigationCue::RefreshCuePresentation()
{
    UpdateCuePresentation(CueKind, bCueAvailable, bCueAtDestination, bShowDestination, bHasBranchMotif, bBranchIsRisk);
}

void AGirlSaviorExpeditionNavigationCue::UpdateCuePresentation_Implementation(EGirlSaviorNavigationCueKind Kind,
    bool bAvailable, bool bAtDestination, bool bShowDestinationCue, bool bShowBranchMotif, bool bRiskBranch)
{
    if (!bNativeMaterialsReady)
    {
        if (UMaterialInstanceDynamic* PlateMaterial = CuePlate->CreateDynamicMaterialInstance(0))
        {
            PlateMaterial->SetVectorParameterValue(TintParameter, CueBackingTint);
            BranchPlate->SetMaterial(0, PlateMaterial);
        }
        if (UMaterialInstanceDynamic* GlyphMaterial = GlyphStrokes[0]->CreateDynamicMaterialInstance(0))
        {
            GlyphMaterial->SetVectorParameterValue(TintParameter, CueGlyphTint);
            for (UStaticMeshComponent* Stroke : GlyphStrokes)
            {
                Stroke->SetMaterial(0, GlyphMaterial);
            }
        }
        bNativeMaterialsReady = true;
    }

    const bool bIsMergeLandmark = Kind == EGirlSaviorNavigationCueKind::MergeLandmark;
    const bool bShowArrow = bShowDestinationCue && !bIsMergeLandmark && bAvailable && !bAtDestination;
    const bool bShowLock = bShowDestinationCue && !bIsMergeLandmark && !bAvailable;
    const bool bShowSecondaryGlyph = bShowArrow || bShowLock;
    const double DestinationGlyphX = bAtDestination || bIsMergeLandmark ? 0.0 : -48.0;
    const double SecondaryGlyphX = bAtDestination ? 95.0 : 48.0;
    CuePlate->SetVisibility(bShowDestinationCue);
    if (bShowDestinationCue)
    {
        const double PlateCenterX = bShowSecondaryGlyph ? (DestinationGlyphX + SecondaryGlyphX) * 0.5 : DestinationGlyphX;
        SetCubeDimensions(*CuePlate, FVector(PlateCenterX, 0.0, PlateCenterHeightCm),
            FVector(bShowSecondaryGlyph ? 204.0 : 108.0, 110.0, 6.0), 0.0);
    }

    int32 UsedStrokes = 0;
    const auto AddStroke = [this, &UsedStrokes](const FVector2D& GlyphCenterCm, FVector2D FromCm, FVector2D ToCm,
        double WidthCm = 10.0)
    {
        UStaticMeshComponent& Stroke = *GlyphStrokes[UsedStrokes++];
        const FVector2D DeltaCm = ToCm - FromCm;
        const FVector2D CenterCm = GlyphCenterCm + (FromCm + ToCm) * 0.5;
        const double YawDegrees = FMath::RadiansToDegrees(FMath::Atan2(DeltaCm.Y, DeltaCm.X));
        SetCubeDimensions(Stroke, FVector(CenterCm.X, CenterCm.Y, StrokeCenterHeightCm),
            FVector(DeltaCm.Size() + WidthCm, WidthCm, 4.0), YawDegrees);
        Stroke.SetVisibility(true);
    };

    const FVector2D DestinationCenter(DestinationGlyphX, 0.0);
    if (bShowDestinationCue && bIsMergeLandmark)
    {
        // Twin mooring bollards identify the same place from either branch.
        for (const double SideCm : {-24.0, 24.0})
        {
            AddStroke(DestinationCenter, {-22, SideCm}, {20, SideCm}, 12.0);
            AddStroke(DestinationCenter, {20, SideCm - 12}, {20, SideCm + 12}, 12.0);
        }
    }
    else if (bShowDestinationCue && Kind == EGirlSaviorNavigationCueKind::Rescue)
    {
        // Liora's mooring ring.
        const FVector2D RingCorners[] = {{31, 0}, {16, 29}, {-16, 29}, {-31, 0}, {-16, -29}, {16, -29}};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(RingCorners); ++Index)
        {
            AddStroke(DestinationCenter, RingCorners[Index], RingCorners[(Index + 1) % UE_ARRAY_COUNT(RingCorners)]);
        }
    }
    else if (bShowDestinationCue && Kind == EGirlSaviorNavigationCueKind::WeaponFind)
    {
        // A diamond on a stand also marks the pickup in the destination room.
        AddStroke(DestinationCenter, {-19, 0}, {8, -27});
        AddStroke(DestinationCenter, {8, -27}, {35, 0});
        AddStroke(DestinationCenter, {35, 0}, {8, 27});
        AddStroke(DestinationCenter, {8, 27}, {-19, 0});
        AddStroke(DestinationCenter, {-35, -31}, {-35, 31});
    }
    else if (bShowDestinationCue && Kind == EGirlSaviorNavigationCueKind::PersonalRequest)
    {
        const FVector2D RingCorners[] = {{31, 0}, {16, 29}, {-16, 29}, {-31, 0}, {-16, -29}, {16, -29}};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(RingCorners); ++Index)
        {
            AddStroke(DestinationCenter, RingCorners[Index], RingCorners[(Index + 1) % UE_ARRAY_COUNT(RingCorners)]);
        }
        AddStroke(DestinationCenter, {31, -8}, {42, 0}, 12.0);
    }
    else if (bShowDestinationCue && Kind == EGirlSaviorNavigationCueKind::MarkedCache)
    {
        AddStroke(DestinationCenter, {-25, -32}, {-25, 32});
        AddStroke(DestinationCenter, {25, -32}, {25, 32});
        AddStroke(DestinationCenter, {-25, -32}, {25, -32});
        AddStroke(DestinationCenter, {-25, 32}, {25, 32});
        AddStroke(DestinationCenter, {0, -32}, {0, 32});
    }
    else if (bShowDestinationCue)
    {
        // The two opening leaves are shared by both exits. Only the final door has a lintel.
        AddStroke(DestinationCenter, {-25, -36}, {26, -36});
        AddStroke(DestinationCenter, {-25, 36}, {26, 36});
        AddStroke(DestinationCenter, {-13, -11}, {26, -36});
        AddStroke(DestinationCenter, {-13, 11}, {26, 36});
        if (Kind == EGirlSaviorNavigationCueKind::FinalExit)
        {
            AddStroke(DestinationCenter, {35, -36}, {35, 36}, 13.0);
        }
    }

    const FVector2D SecondaryCenter(SecondaryGlyphX, 0.0);
    if (bShowArrow)
    {
        AddStroke(SecondaryCenter, {-32, 0}, {34, 0}, 14.0);
        AddStroke(SecondaryCenter, {5, -31}, {34, 0}, 14.0);
        AddStroke(SecondaryCenter, {5, 31}, {34, 0}, 14.0);
    }
    else if (bShowLock)
    {
        // A padlock replaces the arrow. The destination remains visible when the route closes.
        AddStroke(SecondaryCenter, {-9, -16}, {-9, 16}, 26.0);
        AddStroke(SecondaryCenter, {5, -13}, {24, -13});
        AddStroke(SecondaryCenter, {5, 13}, {24, 13});
        AddStroke(SecondaryCenter, {24, -13}, {24, 13});
    }

    BranchPlate->SetVisibility(bShowBranchMotif);
    if (bShowBranchMotif)
    {
        const FVector2D BranchCenter(DestinationGlyphX, 76.0);
        SetCubeDimensions(*BranchPlate, FVector(BranchCenter.X, BranchCenter.Y, PlateCenterHeightCm),
            FVector(72.0, 42.0, 6.0), 0.0);
        if (bRiskBranch)
        {
            AddStroke(BranchCenter, {-23, -10}, {0, 10}, 8.0);
            AddStroke(BranchCenter, {0, 10}, {23, -10}, 8.0);
        }
        else
        {
            AddStroke(BranchCenter, {-23, -8}, {23, -8}, 8.0);
            AddStroke(BranchCenter, {-23, 8}, {23, 8}, 8.0);
        }
    }

    for (; UsedStrokes < GlyphStrokes.Num(); ++UsedStrokes)
    {
        GlyphStrokes[UsedStrokes]->SetVisibility(false);
    }
}
