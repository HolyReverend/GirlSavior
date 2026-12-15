#include "Expeditions/Loot/GirlSaviorLootCache.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorChestGeometry.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.h"
#include "Expeditions/Puzzles/Presentation/GirlSaviorPuzzlePropRecipes.h"
#include "Materials/MaterialInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float OpeningDurationSeconds = 0.25f;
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
    static ConstructorHelpers::FObjectFinder<UMaterialInstance> Finish(
        TEXT("/Game/Art/Materials/Expeditions/Loot/MI_AbyssChest.MI_AbyssChest"));
    ChestMaterial = Finish.Object;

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
#if WITH_EDITOR
    if (GetWorld() && !GetWorld()->IsGameWorld())
    {
        if (IsValid(CacheDefinition) && !CacheId.IsNone())
        {
            TryInstallChestVisual(FGuid(), CacheDefinition->ChestStyle);
        }
        else
        {
            RestoreBoxVisuals();
        }
    }
#endif
}

void AGirlSaviorLootCache::BeginPlay()
{
    Super::BeginPlay();
    ApplyVisualMaterials();
    if (!IsValid(ChestBody)) { RestoreBoxVisuals(); }
}

void AGirlSaviorLootCache::RestoreBoxVisuals()
{
    if (IsValid(ChestBody)) { ChestBody->DestroyComponent(); }
    if (IsValid(ChestLid)) { ChestLid->DestroyComponent(); }
    ChestBody = ChestLid = nullptr;
    for (UStaticMeshComponent* Part : WoodVisuals) { Part->SetVisibility(true); }
    for (UStaticMeshComponent* Part : MetalVisuals) { Part->SetVisibility(true); }
}

bool AGirlSaviorLootCache::TryInstallChestVisual(FGuid RunId, EGirlSaviorChestStyle Style)
{
    if (!IsValid(ChestMaterial) || CacheId.IsNone())
    {
        RestoreBoxVisuals();
        return false;
    }

    // Hash the stable spelling. FName indices and actor names can change across cold loads.
    constexpr uint32 RecipeVersion = 1;
    const uint32 Seed = FCrc::StrCrc32(*CacheId.ToString().ToLower(),
        FCrc::StrCrc32(*RunId.ToString(EGuidFormats::Digits), RecipeVersion));
    return TryInstallChestGeometry(Seed, Style);
}

bool AGirlSaviorLootCache::TryInstallChestGeometry(uint32 Seed, EGirlSaviorChestStyle Style)
{
    if (!IsValid(ChestMaterial) || !ChestMaterial->IsA<UMaterialInstance>())
    {
        RestoreBoxVisuals();
        return false;
    }
    if (IsValid(ChestBody) && IsValid(ChestLid) && ChestBody->IsRegistered() && ChestLid->IsRegistered()
        && InstalledSeed == Seed && InstalledStyle == Style)
    {
        for (auto* Part : {ChestBody.Get(), ChestLid.Get()})
        {
            if (Part->GetMaterial(0) != ChestMaterial) { Part->SetMaterial(0, ChestMaterial); }
        }
        return true;
    }

    GirlSavior::Chest::FMesh Body, Lid;
    if (!GirlSavior::Chest::TryBuildChest(Style, Seed, Body, Lid))
    {
        RestoreBoxVisuals();
        return false;
    }
    const auto MountPart = [&](USceneComponent* Parent, const GirlSavior::Chest::FMesh& Mesh, FName Tag)
    {
        TArray<FProcMeshTangent> Tangents;
        Tangents.Reserve(Mesh.Normals.Num());
        for (const FVector& Normal : Mesh.Normals)
        {
            const FVector Axis = FMath::Abs(Normal.Z) < .99 ? FVector::UpVector : FVector::RightVector;
            Tangents.Emplace(FVector::CrossProduct(Axis, Normal).GetSafeNormal(), false);
        }
        auto* Part = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
        Part->SetupAttachment(Parent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetComponentTickEnabled(false);
        Part->ComponentTags.Add(Tag);
        Part->SetMaterial(0, ChestMaterial);
        Part->SetCustomPrimitiveDataFloat(0, static_cast<float>(Seed % 65536u) / 64.f);
        Part->SetCustomPrimitiveDataFloat(1, static_cast<float>(Style));
        Part->CreateMeshSection_LinearColor(0, Mesh.Positions, Mesh.Indices, Mesh.Normals, Mesh.UVs, Mesh.LidCoords,
            {}, {}, Mesh.Colors, Tangents, false, false);
        Part->RegisterComponent();
        return Part;
    };
    auto* NewBody = MountPart(GetRootComponent(), Body, TEXT("AbyssChestBody"));
    auto* NewLid = MountPart(LidHinge, Lid, TEXT("AbyssChestLid"));
    if (!NewBody->IsRegistered() || !NewLid->IsRegistered())
    {
        NewBody->DestroyComponent();
        NewLid->DestroyComponent();
        RestoreBoxVisuals();
        return false;
    }
    if (IsValid(ChestBody)) { ChestBody->DestroyComponent(); }
    if (IsValid(ChestLid)) { ChestLid->DestroyComponent(); }
    ChestBody = NewBody;
    ChestLid = NewLid;
    InstalledStyle = Style;
    InstalledSeed = Seed;
    for (UStaticMeshComponent* Part : WoodVisuals) { Part->SetVisibility(false); }
    for (UStaticMeshComponent* Part : MetalVisuals) { Part->SetVisibility(false); }
    return true;
}

bool AGirlSaviorLootCache::TryInstallPuzzleChoiceVisual(FName ActionId, int32 ChoiceIndex, FGuid RunId)
{
    using namespace GirlSavior::PuzzleArt;
    if (IsValid(PuzzleChoiceClue)) { return true; }
    if (!CacheId.IsNone() || IsValid(CacheDefinition) || ActionId.IsNone() || ChoiceIndex < 0 || ChoiceIndex > 2)
    {
        return false;
    }

    const uint32 Seed = CosmeticSeed(ActionId, GetActorLocation(), 0, RunId);
    if (!TryInstallChestGeometry(Seed, EGirlSaviorChestStyle::Supply)) { return false; }

    const auto Mount = [&](USceneComponent* Parent, const FMesh& Mesh, FName Tag)
    {
        auto* Art = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
        Art->SetupAttachment(Parent);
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
    BuildChestClue(Mesh, ChoiceIndex, Seed);
    PuzzleChoiceClue = Mount(LidHinge, Mesh, TEXT("PuzzleChestClue"));
    if (!IsValid(PuzzleChoiceClue))
    {
        RestoreBoxVisuals();
        return false;
    }

    if (ChoiceIndex == 0)
    {
        Mesh = {};
        BuildMimicFeet(Mesh, Seed);
        DiscoveredMimic = Mount(GetRootComponent(), Mesh, TEXT("PuzzleMimicDiscovered"));
        if (IsValid(DiscoveredMimic))
        {
            DiscoveredMimic->SetVisibility(false);
            OpeningAngleDegrees = 32.f;
        }
    }
    return true;
}

void AGirlSaviorLootCache::PosePuzzleChoice(float LidDegrees, float LiftCm, float PawExtension, float SealPress)
{
    const FVector Lift(0,0,LiftCm);
    if (IsValid(ChestBody)) { ChestBody->SetRelativeLocation(Lift); }
    LidHinge->SetRelativeLocationAndRotation(FVector(-32.5,0,42) + Lift, FRotator(LidDegrees,0,0));
    if (IsValid(DiscoveredMimic))
    {
        DiscoveredMimic->SetVisibility(PawExtension > 0.f);
        DiscoveredMimic->SetRelativeScale3D(FVector(1,1,FMath::Max(.01f, PawExtension)));
    }
    if (IsValid(PuzzleChoiceClue)) { PuzzleChoiceClue->SetRelativeLocation(FVector(-2.45,0,-2.45) * SealPress); }
}

void AGirlSaviorLootCache::LogChestWitness() const
{
#if !UE_BUILD_SHIPPING
    if (IsValid(ChestBody) && IsValid(ChestLid) && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorChestWitness")))
    {
        uint32 Digest = 0;
        for (auto* Part : {ChestBody.Get(), ChestLid.Get()})
        {
            const auto* Section = Part->GetProcMeshSection(0);
            for (const auto& Vertex : Section->ProcVertexBuffer)
            {
                Digest = FCrc::MemCrc32(&Vertex.Position, sizeof(Vertex.Position), Digest);
            }
            Digest = FCrc::MemCrc32(Section->ProcIndexBuffer.GetData(), Section->ProcIndexBuffer.Num() * sizeof(uint32), Digest);
        }
        const auto& BodyData = ChestBody->GetCustomPrimitiveData().Data;
        const auto& LidData = ChestLid->GetCustomPrimitiveData().Data;
        UE_LOG(LogTemp, Display, TEXT("Chest46 id=%s style=%d seed=%u mesh=%08x finish=%s opened=%d hinge=%s moving=%d hidden=%d body=%.6f/%.0f lid=%.6f/%.0f"),
            *CacheId.ToString(), static_cast<int32>(InstalledStyle), InstalledSeed, Digest, *GetNameSafe(ChestBody->GetMaterial(0)),
            bOpeningRequested, *LidHinge->GetRelativeRotation().ToString(), IsActorTickEnabled(), IsHidden(),
            BodyData.IsValidIndex(0) ? BodyData[0] : -1.f, BodyData.IsValidIndex(1) ? BodyData[1] : -1.f,
            LidData.IsValidIndex(0) ? LidData[0] : -1.f, LidData.IsValidIndex(1) ? LidData[1] : -1.f);
    }
#endif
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
    if (IsValid(DiscoveredMimic)) { DiscoveredMimic->SetVisibility(bOpened); }
    OpeningSeconds = bOpened && !bShouldAnimate ? OpeningDurationSeconds : 0.0f;
    SetLidProgress(OpeningSeconds / OpeningDurationSeconds);
    SetActorTickEnabled(bShouldAnimate);
    OnOpenedVisualChanged(bOpened, bShouldAnimate);
    LogChestWitness();
}

void AGirlSaviorLootCache::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    OpeningSeconds = FMath::Min(OpeningSeconds + DeltaSeconds, OpeningDurationSeconds);
    SetLidProgress(OpeningSeconds / OpeningDurationSeconds);
    if (OpeningSeconds >= OpeningDurationSeconds)
    {
        SetActorTickEnabled(false);
        LogChestWitness();
    }
}

void AGirlSaviorLootCache::SetLidProgress(float Progress)
{
    LidHinge->SetRelativeRotation(FRotator(FMath::InterpEaseInOut(0.0f, OpeningAngleDegrees, Progress, 2.0f), 0, 0));
}
