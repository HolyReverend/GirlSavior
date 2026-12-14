#include "Encounters/GirlSaviorCombatRoom.h"

#include "Camera/GirlSaviorCameraChannels.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "Expeditions/Rooms/GirlSaviorAbyssDoorGeometry.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionStandard.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "ProceduralMeshComponent.h"

namespace
{
    constexpr float GateOpeningSeconds = .35f;
    constexpr float GateTravelCm = 174.f;
    constexpr float BrowLiftSeconds = .18f;
    constexpr int32 TravelDataSlot = 1;
    constexpr int32 EngravingDataSlot = 2;
}

bool AGirlSaviorCombatDoor::TryInstallAbyssGate(const UGirlSaviorRoomConnectionStandard& Standard,
    UMaterialInterface* Material, int32 LayoutSeed, FName ConnectionId)
{
    if (!IsValid(Material) || ConnectionId.IsNone() || !Standard.IsConfigurationValid()
        || Standard.ClearWidthCm != 340 || Standard.ClearHeightCm != 300
        || Standard.InsertDepthPerSideCm < 60 || Standard.InsertJambReserveCm < 30 || Standard.InsertLintelReserveCm < 30
        || !Bounds->GetUnscaledBoxExtent().Equals(FVector(20, 170, 150)) || !GetActorScale3D().Equals(FVector::OneVector))
    {
        return false;
    }

    const uint32 Seed = FCrc::StrCrc32(*ConnectionId.ToString(), static_cast<uint32>(LayoutSeed));
    GirlSavior::AbyssDoor::FMesh Mesh;
    if (!GirlSavior::AbyssDoor::TryBuildGate(Seed, Mesh)) { return false; }
    TArray<FProcMeshTangent> Tangents;
    Tangents.Reserve(Mesh.Normals.Num());
    for (const FVector& Normal : Mesh.Normals)
    {
        const FVector Axis = FMath::Abs(Normal.Z) < .99 ? FVector::UpVector : FVector::RightVector;
        Tangents.Emplace(FVector::CrossProduct(Axis, Normal).GetSafeNormal(), false);
    }

    auto* Surface = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
    Surface->SetupAttachment(Bounds);
    Surface->SetRelativeLocation(FVector(0, 0, -150));
    Surface->SetCanEverAffectNavigation(false);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetGenerateOverlapEvents(false);
    Surface->SetComponentTickEnabled(false);
    Surface->ComponentTags.Add(TEXT("CameraFade"));
    Surface->ComponentTags.Add(TEXT("AbyssGate"));
    Surface->SetMaterial(0, Material);
    Surface->CreateMeshSection_LinearColor(0, Mesh.Positions, Mesh.Indices, Mesh.Normals, Mesh.UVs, Mesh.Motion,
        {}, {}, Mesh.Colors, Tangents, false, false);
    Surface->SetCustomPrimitiveDataFloat(EngravingDataSlot, static_cast<float>(HashCombineFast(Seed, 0xD045u) % 3));
    Surface->RegisterComponent();
    if (!Surface->IsRegistered())
    {
        Surface->DestroyComponent();
        return false;
    }

    // The stone frame still needs to yield when open. Wall probes use local Y as the thickness axis.
    auto* Probe = NewObject<UBoxComponent>(this, NAME_None, RF_Transient);
    Probe->SetupAttachment(Surface);
    Probe->SetRelativeLocationAndRotation(FVector(0, 0, 165), FRotator(0, -90, 0));
    Probe->InitBoxExtent(FVector(200, 20, 165));
    Probe->SetCanEverAffectNavigation(false);
    Probe->SetGenerateOverlapEvents(false);
    Probe->SetCollisionResponseToAllChannels(ECR_Ignore);
    Probe->SetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel, ECR_Overlap);
    Probe->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Probe->ComponentTags.Add(GirlSaviorCamera::FadeParentTag);
    Probe->RegisterComponent();
    if (!Probe->IsRegistered())
    {
        Probe->DestroyComponent();
        Surface->DestroyComponent();
        return false;
    }

    if (IsValid(GateCameraProbe)) { GateCameraProbe->DestroyComponent(); }
    if (IsValid(GateSurface)) { GateSurface->DestroyComponent(); }
    GateSurface = Surface;
    GateCameraProbe = Probe;
    Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Visual->SetVisibility(false);
    SnapGateToCurrentState();
    return true;
}

void AGirlSaviorCombatDoor::RestoreOpenState(bool bSavedOpen)
{
    SetOpen(bSavedOpen);
    SnapGateToCurrentState();
}

void AGirlSaviorCombatDoor::InstallCapriciousDoorFace(FName ConnectionId, FGuid RunId)
{
    using namespace GirlSavior::PuzzleArt;
    if (!CapriciousFaceHalves.IsEmpty() || !Bounds->GetUnscaledBoxExtent().Equals(FVector(20, 170, 150))
        || !GetActorScale3D().Equals(FVector::OneVector))
    {
        return;
    }

    const uint32 Seed = CosmeticSeed(ConnectionId, GetActorLocation(), 0, RunId);
    // Authored rescue rooms predate the generated seam pass that normally installs the two leaves.
    if (!IsValid(GateSurface))
    {
        TryInstallAbyssGate(*GetDefault<UGirlSaviorRoomConnectionStandard>(),
            GetDefault<AGirlSaviorExpeditionRoomModule>()->GateMaterial, static_cast<int32>(Seed), ConnectionId);
    }
    const auto Mount = [this, Seed](USceneComponent* Parent, const FMesh& Mesh, FName Tag)
    {
        auto* Part = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
        Part->SetupAttachment(Parent);
        Configure(*Part);
        Part->ComponentTags.Add(Tag);
        if (Install(*Part, Mesh, Seed))
        {
            Part->RegisterComponent();
            if (Part->IsRegistered()) { return Part; }
        }
        Part->DestroyComponent();
        return static_cast<UProceduralMeshComponent*>(nullptr);
    };
    for (const bool bPositiveY : {false, true})
    {
        FMesh FaceMesh;
        BuildDoorFace(FaceMesh, bPositiveY, Seed);
        if (auto* Half = Mount(Bounds, FaceMesh, TEXT("CapriciousDoorFace")))
        {
            CapriciousFaceHalves.Add(Half);
            FMesh BrowMesh;
            BuildDoorBrow(BrowMesh, bPositiveY);
            if (auto* Brow = Mount(Half, BrowMesh, TEXT("CapriciousDoorBrow")))
            {
                CapriciousBrows.Add(Brow);
                continue;
            }
        }
        for (UProceduralMeshComponent* AddedBrow : CapriciousBrows) { AddedBrow->DestroyComponent(); }
        CapriciousBrows.Reset();
        for (UProceduralMeshComponent* AddedHalf : CapriciousFaceHalves) { AddedHalf->DestroyComponent(); }
        CapriciousFaceHalves.Reset();
        return;
    }
    ProjectCapriciousFaceTravel(bOpen ? GateTravelCm : 0.f);
}

void AGirlSaviorCombatDoor::SetPortcullisOwner(AGirlSaviorExpeditionPuzzle* Puzzle)
{
    PortcullisOwner = Puzzle;
    // Keep the registered foreground probe even when the ordinary sliding panel is replaced.
    if (IsValid(GateSurface)) { GateSurface->SetVisibility(!Puzzle); }
    Visual->SetVisibility(!Puzzle && !GateSurface && !bOpen);
}

void AGirlSaviorCombatDoor::SetFaceHiddenByCamera(bool bCameraObstructed)
{
    if (auto* Puzzle = PortcullisOwner.Get()) { Puzzle->SetGateHiddenByCamera(bCameraObstructed); }
    // HiddenInGame and travel visibility are independent. Clearing the camera must keep a parked face hidden.
    for (UProceduralMeshComponent* Half : CapriciousFaceHalves) { Half->SetHiddenInGame(bCameraObstructed, true); }
}

void AGirlSaviorCombatDoor::SetCapriciousBrowRaised(bool bRaised)
{
    if (bOpen || CapriciousBrows.IsEmpty() || bBrowRaised == bRaised) { return; }
    bBrowRaised = bRaised;
    SetActorTickEnabled(true);
}

void AGirlSaviorCombatDoor::ProjectCapriciousBrow(float LiftFraction)
{
    BrowLiftFraction = LiftFraction;
    const float LiftCm = 16.f * FMath::SmoothStep(0.f, 1.f, LiftFraction);
    for (UProceduralMeshComponent* Brow : CapriciousBrows)
    {
        Brow->SetRelativeLocation(FVector(0, 0, LiftCm));
    }
}

void AGirlSaviorCombatDoor::ProjectCapriciousFaceTravel(float TravelCm)
{
    const bool bParked = TravelCm >= GateTravelCm;
    for (int32 Index = 0; Index < CapriciousFaceHalves.Num(); ++Index)
    {
        auto* Half = CapriciousFaceHalves[Index].Get();
        Half->SetVisibility(!bParked, true);
        Half->SetRelativeLocation(FVector(0, bParked ? 0.f : (Index == 0 ? -TravelCm : TravelCm), 0));
    }
}

void AGirlSaviorCombatDoor::SnapGateToCurrentState()
{
    const float TravelCm = bOpen ? GateTravelCm : 0.f;
    bBrowRaised = false;
    ProjectCapriciousBrow(0.f);
    SetActorTickEnabled(false);
    if (IsValid(GateSurface))
    {
        OpeningSeconds = 0.f;
        GateSurface->SetCustomPrimitiveDataFloat(TravelDataSlot, TravelCm);
    }
    ProjectCapriciousFaceTravel(TravelCm);
}

void AGirlSaviorCombatDoor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bOpen)
    {
        const float Target = bBrowRaised ? 1.f : 0.f;
        ProjectCapriciousBrow(FMath::FInterpConstantTo(BrowLiftFraction, Target, DeltaSeconds, 1.f / BrowLiftSeconds));
        if (BrowLiftFraction == Target) { SetActorTickEnabled(false); }
        return;
    }
    if (!IsValid(GateSurface)) { SetActorTickEnabled(false); return; }

    OpeningSeconds += DeltaSeconds;
    if (OpeningSeconds >= GateOpeningSeconds)
    {
        SnapGateToCurrentState();
        return;
    }
    const float Remaining = 1.f - OpeningSeconds / GateOpeningSeconds;
    const float TravelCm = GateTravelCm * (1.f - Remaining * Remaining);
    GateSurface->SetCustomPrimitiveDataFloat(TravelDataSlot, TravelCm);
    ProjectCapriciousFaceTravel(TravelCm);
}
