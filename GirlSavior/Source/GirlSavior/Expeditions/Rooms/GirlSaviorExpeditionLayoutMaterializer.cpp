#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.h"

#include "Algo/AllOf.h"
#include "Camera/GirlSaviorCameraChannels.h"
#include "Camera/GirlSaviorCameraRoomBounds.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Encounters/GirlSaviorWaveSpatial.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInterface.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavModifierVolume.h"
#include "NavigationSystem.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionLayoutMaterializer"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorLayoutMaterializer, Log, All);

namespace
{
using EReadiness = EGirlSaviorExpeditionLayoutReadiness;

constexpr EGirlSaviorEnemyRole WaveRoles[] = {
    EGirlSaviorEnemyRole::Pursuer, EGirlSaviorEnemyRole::Shooter, EGirlSaviorEnemyRole::Charger
};
// Floor contact fails the blocking capsule test. Keep the gap within the scheduler's floor trace.
constexpr double WaveSpawnFloorGapCm = 2.0;

const FName StartRole(TEXT("Start"));
const FName EarlyRole(TEXT("EarlyExit"));
const FName ArenaRole(TEXT("RescueArena"));
const FName FinalRole(TEXT("FinalExit"));
const FName RepeatChargerRole(TEXT("RepeatCharger"));
const FName TeachShooterRole(TEXT("TeachShooter"));
const FName RepeatShooterRole(TEXT("RepeatShooter"));

bool Fail(FText& OutError, const FString& Detail)
{
    UE_LOG(LogGirlSaviorLayoutMaterializer, Error, TEXT("%s"), *Detail);
    OutError = LOCTEXT("InvalidLayout", "Не удалось подготовить проходы и комнаты вылазки.");
    return false;
}

template <typename ActorType>
ActorType* SpawnOwned(UWorld& World, ULevel& Level, TArray<TWeakObjectPtr<AActor>>& Owned,
    const FTransform& Transform, UClass* Class = ActorType::StaticClass(), bool bDeferred = false)
{
    FActorSpawnParameters SpawnParameters;
    SpawnParameters.OverrideLevel = &Level;
    SpawnParameters.ObjectFlags |= RF_Transient;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    SpawnParameters.bDeferConstruction = bDeferred;
    ActorType* Actor = World.SpawnActor<ActorType>(Class, Transform, SpawnParameters);
    if (IsValid(Actor))
    {
        Owned.Add(Actor);
    }
    return Actor;
}

bool MoveWorldTransform(AActor& Actor, const FTransform& Transform)
{
    USceneComponent* Root = Actor.GetRootComponent();
    if (!IsValid(Root))
    {
        return false;
    }
    const EComponentMobility::Type OriginalMobility = Root->Mobility;
    if (OriginalMobility != EComponentMobility::Movable)
    {
        Root->SetMobility(EComponentMobility::Movable);
    }
    Actor.SetActorTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);
    if (OriginalMobility != EComponentMobility::Movable)
    {
        Root->SetMobility(OriginalMobility);
    }
    if (auto* ModifierVolume = Cast<ANavModifierVolume>(&Actor))
    {
        ModifierVolume->RebuildNavigationData();
    }
    return Actor.GetActorTransform().Equals(Transform, 0.1);
}

template <typename ActorType, typename Predicate>
ActorType* FindUniqueLevelActor(UWorld& World, const ULevel& Level, Predicate Matches)
{
    ActorType* Found = nullptr;
    for (TActorIterator<ActorType> It(&World); It; ++It)
    {
        if (It->GetLevel() == &Level && Matches(**It))
        {
            if (Found)
            {
                return nullptr;
            }
            Found = *It;
        }
    }
    return Found;
}

bool ResolveOpening(const FGirlSaviorResolvedExpeditionRoom& Placement, const AGirlSaviorExpeditionRoomModule& Module,
    FName OpeningId, const UGirlSaviorRoomConnectionStandard& Standard, FGirlSaviorRoomOpeningGeometry& OutGeometry)
{
    const FGirlSaviorRoomOpening* Opening = Module.Openings.FindByPredicate([OpeningId](const FGirlSaviorRoomOpening& Item)
    {
        return Item.OpeningId == OpeningId;
    });
    return Opening && GirlSavior::RoomConnection::TryResolveOpeningGeometry(
        Module.FootprintInGridSteps, Placement.GridCenter, Placement.YawQuarterTurns, *Opening, Standard, OutGeometry);
}

FVector ToWorld(FIntPoint GridPoint, double GridStepCm)
{
    return FVector(GridPoint.X * GridStepCm, GridPoint.Y * GridStepCm, 0.0);
}

TArray<FGirlSaviorWaveEntrance> MakeEntrances(const AGirlSaviorExpeditionRoomModule& Module,
    const FGirlSaviorResolvedExpeditionRoom& Placement, const FVector2D& RoomHalfExtent, double SpawnCenterHeightCm)
{
    const FIntPoint SideAxes[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    constexpr const TCHAR* SideNames[] = {TEXT("East"), TEXT("North"), TEXT("West"), TEXT("South")};
    constexpr double StandardBankOffsets[2][4] = {{-875, -745, -615, -485}, {485, 615, 745, 875}};
    constexpr double EarlyExitBankOffsets[2][4] = {{-885, -755, -625, -495}, {125, 255, 385, 515}};
    TArray<int32, TInlineAllocator<4>> ClosedSides = {0, 1, 2, 3};
    for (const FGirlSaviorRoomOpening& Opening : Module.Openings)
    {
        if (Placement.ActiveOpeningIds.Contains(Opening.OpeningId))
        {
            ClosedSides.Remove((static_cast<int32>(Opening.Side) + Placement.YawQuarterTurns) % 4);
        }
    }
    if (ClosedSides.IsEmpty())
    {
        return {};
    }

    // The witness banks leave the landing clear. The early hub has two separate banks around its hearth.
    const bool bEarlyExit = Placement.RoleId == EarlyRole;
    TArray<FGirlSaviorWaveEntrance> Entrances;
    for (int32 BankIndex = 0; BankIndex < 2; ++BankIndex)
    {
        const int32 Side = bEarlyExit ? (BankIndex == 0 ? 2 : 3)
            : ClosedSides[FMath::Min(BankIndex, ClosedSides.Num() - 1)];
        const FIntPoint Axis = SideAxes[Side];
        const double SideDepth = (Axis.X != 0 ? RoomHalfExtent.X : RoomHalfExtent.Y) - 270.0;
        FGirlSaviorWaveEntrance& Bank = Entrances.AddDefaulted_GetRef();
        Bank.EntranceId = FName(*FString::Printf(TEXT("%sBank%d"), SideNames[Side], BankIndex + 1));
        Bank.ApproachDirection = FVector(-Axis.X, -Axis.Y, 0.0);
        for (const double Offset : bEarlyExit ? EarlyExitBankOffsets[BankIndex] : StandardBankOffsets[BankIndex])
        {
            const FVector LocalPosition(Axis.X * SideDepth - Axis.Y * Offset, Axis.Y * SideDepth + Axis.X * Offset, SpawnCenterHeightCm);
            Bank.Slots.Emplace(FRotator(0.0, Side * 90.0 + 180.0, 0.0), LocalPosition);
        }
    }
    return Entrances;
}

AStaticMeshActor* SpawnBox(UWorld& World, ULevel& Level, TArray<TWeakObjectPtr<AActor>>& Owned,
    UStaticMesh& Cube, const FVector& Position, const FRotator& Rotation, const FVector& Size, bool bCover)
{
    const FTransform Transform(Rotation, Position, Size / 100.0);
    AStaticMeshActor* Box = SpawnOwned<AStaticMeshActor>(World, Level, Owned, Transform,
        AStaticMeshActor::StaticClass(), true);
    if (!Box)
    {
        return nullptr;
    }
    UStaticMeshComponent* Mesh = Box->GetStaticMeshComponent();
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetStaticMesh(&Cube);
    Mesh->SetCollisionProfileName(TEXT("BlockAll"));
    Mesh->SetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel, ECR_Ignore);
    if (bCover)
    {
        Mesh->SetCollisionResponseToChannel(GirlSaviorCombatChannels::HeroProjectile, ECR_Block);
        Mesh->SetCollisionResponseToChannel(GirlSaviorCombatChannels::EnemyProjectile, ECR_Block);
        Mesh->SetCollisionResponseToChannel(GirlSaviorCombatChannels::Occluder, ECR_Block);
    }
    Box->FinishSpawning(Transform);
    Mesh->SetMobility(EComponentMobility::Static);
    return Box;
}
}

FGirlSaviorExpeditionLayoutMaterializer::~FGirlSaviorExpeditionLayoutMaterializer()
{
    Reset();
}

bool FGirlSaviorExpeditionLayoutMaterializer::Begin(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, FText& OutError)
{
    OutError = FText::GetEmpty();
    if (BoundEncounter.IsValid())
    {
        return Fail(OutError, TEXT("The generated expedition layout was already started."));
    }
    if (!Build(Layout, Catalog, Encounter, Route, OutError))
    {
        UE_LOG(LogGirlSaviorLayoutMaterializer, Warning, TEXT("Generated expedition setup failed for seed %d, shape %s."),
            Layout.Request.Seed, *Layout.ShapeId.ToString());
        Reset();
        return false;
    }
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::Build(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, FText& OutError)
{
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    if (!GirlSavior::ExpeditionAssembly::ValidateResolvedExpeditionLayout(Layout, Catalog, Diagnostics))
    {
        return Fail(OutError, FString::Printf(TEXT("Seed %d, shape %s, slot %s: %s"), Layout.Request.Seed,
            *Layout.ShapeId.ToString(), *Diagnostics.SlotId.ToString(), *Diagnostics.Reason));
    }
    UWorld* World = Encounter.GetWorld();
    ULevel* Level = Encounter.GetLevel();
    if (!World || !Level || Route.GetLevel() != Level || Encounter.ExpeditionRoute != &Route
        || Route.MissionId != Layout.Request.MissionId || !Encounter.Rooms.IsEmpty() || Encounter.bWavesEnabled
        || !IsValid(Encounter.WaveSettings) || !IsValid(Encounter.FirstRoomVolume) || !IsValid(Encounter.ExitVolume))
    {
        return Fail(OutError, TEXT("Invalid generated rescue shell bindings."));
    }
    auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    const auto* Recast = Navigation
        ? Cast<ARecastNavMesh>(Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate)) : nullptr;
    if (!Recast || Recast->GetRuntimeGenerationMode() != ERuntimeGenerationType::Dynamic)
    {
        return Fail(OutError, TEXT("Generated rescue shell requires dynamic Recast navigation."));
    }
    double TallestWaveHalfHeightCm = 0.0;
    for (const EGirlSaviorEnemyRole Role : WaveRoles)
    {
        const auto* Defaults = Encounter.GetEnemyDefaults(Role);
        if (!Defaults || !Defaults->Definition || !Defaults->Definition->IsValidForSpawn())
        {
            return Fail(OutError, FString::Printf(TEXT("Generated wave has no valid enemy class for role %d."), int32(Role)));
        }
        TallestWaveHalfHeightCm = FMath::Max(TallestWaveHalfHeightCm, double(Defaults->Definition->CapsuleHalfHeight));
    }
    const double SpawnCenterHeightCm = TallestWaveHalfHeightCm + WaveSpawnFloorGapCm;

    BoundEncounter = &Encounter;
    BoundRoute = &Route;
    OriginalActiveRescueProfile = Route.ActiveRescueWaveProfile.Get();
    OriginalFirstRoomVolumeLocation = Encounter.FirstRoomVolume->GetRelativeLocation();
    OriginalExitVolumeLocation = Encounter.ExitVolume->GetRelativeLocation();
    const auto& Standard = *Catalog.Standard;
    auto* Manifest = SpawnOwned<AGirlSaviorRoomConnectionLayout>(*World, *Level, SpawnedActors, FTransform::Identity);
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Manifest || !Cube)
    {
        return Fail(OutError, TEXT("Unable to create the live layout manifest or load the graybox mesh."));
    }
    Manifest->Standard = Catalog.Standard;

    TMap<FName, AGirlSaviorExpeditionRoomModule*> Modules;
    TMap<FName, const FGirlSaviorResolvedExpeditionRoom*> Placements;
    TMap<FName, int32> ReadinessIndices;
    AGirlSaviorCombatRoom* Start = nullptr;
    AGirlSaviorCombatRoom* Early = nullptr;
    AGirlSaviorCombatRoom* Arena = nullptr;
    AGirlSaviorCombatRoom* Final = nullptr;
    AGirlSaviorCombatRoom* Risk = nullptr;
    FVector EntryInward = FVector::ZeroVector;

    for (const auto& Placement : Layout.Rooms)
    {
        const auto* Template = Catalog.Templates.FindByPredicate([&Placement](const auto& Item)
        {
            return Item.TemplateId == Placement.TemplateId;
        });
        UClass* ModuleClass = Template ? Template->ModuleClass.LoadSynchronous() : nullptr;
        if (!ModuleClass || ModuleClass == AGirlSaviorExpeditionRoomModule::StaticClass())
        {
            return Fail(OutError, FString::Printf(TEXT("Missing physical module %s for %s."),
                *Placement.TemplateId.ToString(), *Placement.SlotId.ToString()));
        }
        const FVector Center = ToWorld(Placement.GridCenter, Layout.GridStepCm);
        const FTransform RoomTransform(FQuat::Identity, Center);
        const FTransform ModuleTransform(FRotator(0.0, Placement.YawQuarterTurns * 90.0, 0.0), Center);
        auto* Combat = SpawnOwned<AGirlSaviorCombatRoom>(*World, *Level, SpawnedActors, RoomTransform,
            AGirlSaviorCombatRoom::StaticClass(), true);
        auto* Module = SpawnOwned<AGirlSaviorExpeditionRoomModule>(*World, *Level, SpawnedActors, ModuleTransform,
            ModuleClass, true);
        auto* Camera = SpawnOwned<AGirlSaviorCameraRoomBounds>(*World, *Level, SpawnedActors, RoomTransform);
        if (!Combat || !Module || !Camera || Module->TemplateId != Placement.TemplateId
            || Module->FootprintInGridSteps != Template->FootprintInGridSteps)
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to materialize module %s."), *Placement.SlotId.ToString()));
        }
        const FIntPoint WorldFootprint = GirlSavior::RoomConnection::RotateFootprint(
            Module->FootprintInGridSteps, Placement.YawQuarterTurns);
        const FVector2D RoomHalfExtent(WorldFootprint.X * Layout.GridStepCm / 2.0, WorldFootprint.Y * Layout.GridStepCm / 2.0);
        Combat->RoomId = Placement.SlotId;
        Combat->Volume->SetBoxExtent(FVector(RoomHalfExtent.X - 1.0, RoomHalfExtent.Y - 1.0, 320.0));
        Camera->MembershipBox->SetBoxExtent(FVector(RoomHalfExtent.X - 1.0, RoomHalfExtent.Y - 1.0, 360.0));
        Combat->bAllowsReinforcements = !Placement.WaveProfile.IsNull();
        if (Combat->bAllowsReinforcements)
        {
            const auto* Source = Cast<UGirlSaviorWaveProfile>(Placement.WaveProfile.TryLoad());
            if (!Source)
            {
                return Fail(OutError, FString::Printf(TEXT("Missing selected wave profile for %s."), *Placement.SlotId.ToString()));
            }
            auto* RuntimeProfile = DuplicateObject<UGirlSaviorWaveProfile>(Source, Combat);
            RuntimeProfile->SetFlags(RF_Transient);
            const auto& Wave = Placement.WaveSettings;
            RuntimeProfile->TargetCount = Wave.TargetCount;
            RuntimeProfile->RefillThreshold = Wave.RefillThreshold;
            RuntimeProfile->Interval = static_cast<float>(Wave.IntervalSeconds);
            Combat->GeneratedMaximumGroupSize = Wave.MaximumGroupSize;
            Combat->GeneratedEnemyHealthScale = Wave.EnemyHealthScale;
            Combat->GeneratedEnemyDamageScale = Wave.EnemyDamageScale;
            Combat->Profile = RuntimeProfile;
            Combat->Entrances = MakeEntrances(*Module, Placement, RoomHalfExtent, SpawnCenterHeightCm);
            if (Combat->Entrances.IsEmpty() || !RuntimeProfile->IsConfigurationValid(Encounter.WaveSettings))
            {
                return Fail(OutError, FString::Printf(TEXT("Invalid runtime wave profile for %s."), *Placement.SlotId.ToString()));
            }
        }
        Combat->FinishSpawning(RoomTransform);
        Module->RoomInstanceId = Placement.SlotId;
        Module->CombatRoom = Combat;
        Module->FinishSpawning(ModuleTransform);
        TInlineComponentArray<UStaticMeshComponent*> Meshes(Module);
        if (!Meshes.ContainsByPredicate([](const UStaticMeshComponent* Mesh)
        {
            return IsValid(Mesh) && Mesh->GetStaticMesh() && Mesh->IsQueryCollisionEnabled()
                && Mesh->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
        }))
        {
            return Fail(OutError, FString::Printf(TEXT("Module %s has no pawn-blocking geometry."), *Placement.SlotId.ToString()));
        }

        Manifest->Rooms.Add(Module);
        Modules.Add(Placement.SlotId, Module);
        Placements.Add(Placement.SlotId, &Placement);
        ReadinessIndices.Add(Placement.SlotId, Rooms.Num());
        Rooms.Add({Combat, Camera, {}, Placement.ClosedGateApproaches});

        if (Placement.RoleId == StartRole)
        {
            FGirlSaviorRoomOpeningGeometry Opening;
            if (Start || Placement.ActiveOpeningIds.Num() != 1
                || !ResolveOpening(Placement, *Module, Placement.ActiveOpeningIds[0], Standard, Opening))
            {
                return Fail(OutError, TEXT("Generated start must have one active opening."));
            }
            Start = Combat;
            EntryInward = ToWorld(Opening.Normal, 1.0);
            EntryLandingFloor = ToWorld(Opening.Threshold, Layout.GridStepCm) - EntryInward * Standard.LandingDepthCm;
        }
        else if (Placement.RoleId == EarlyRole)
        {
            Early = Combat;
        }
        else if (Placement.RoleId == ArenaRole)
        {
            Arena = Combat;
            Route.ActiveRescueWaveProfile = Cast<UGirlSaviorWaveProfile>(Placement.ActiveRescueWaveProfile.TryLoad());
            if (!IsValid(Route.ActiveRescueWaveProfile))
            {
                return Fail(OutError, TEXT("The admitted active rescue profile is unavailable."));
            }
        }
        else if (Placement.RoleId == FinalRole)
        {
            Final = Combat;
        }
        else if (Placement.RoleId == RepeatChargerRole && Placement.bRiskBranch)
        {
            Risk = Combat;
        }
        if (Placement.RoleId == TeachShooterRole || Placement.RoleId == RepeatShooterRole || Placement.RoleId == ArenaRole)
        {
            // These are the two cover positions checked in the 14B witness.
            if (!SpawnBox(*World, *Level, SpawnedActors, *Cube, Center + FVector(-380, -360, 65),
                FRotator::ZeroRotator, FVector(250, 160, 130), true)
                || !SpawnBox(*World, *Level, SpawnedActors, *Cube, Center + FVector(400, 365, 65),
                    FRotator::ZeroRotator, FVector(250, 160, 130), true))
            {
                return Fail(OutError, FString::Printf(TEXT("Unable to place cover in %s."), *Placement.SlotId.ToString()));
            }
        }
    }

    AGirlSaviorCombatDoor* FinalGate = nullptr;
    for (const auto& Connection : Layout.Connections)
    {
        AGirlSaviorExpeditionRoomModule* First = Modules.FindChecked(Connection.First.RoomInstanceId);
        AGirlSaviorExpeditionRoomModule* Second = Modules.FindChecked(Connection.Second.RoomInstanceId);
        FGirlSaviorRoomOpeningGeometry Opening;
        if (!ResolveOpening(*Placements.FindChecked(Connection.First.RoomInstanceId), *First,
            Connection.First.OpeningId, Standard, Opening))
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to resolve live connection %s."), *Connection.ConnectionId.ToString()));
        }
        const FVector Threshold = ToWorld(Opening.Threshold, Layout.GridStepCm);
        const FVector Normal = ToWorld(Opening.Normal, 1.0);
        const FVector LandingOffset = Normal * Standard.LandingDepthCm;
        const FRotator Rotation = Normal.Rotation();
        const bool bGated = Connection.InsertKind == EGirlSaviorRoomInsert::Gate;
        AGirlSaviorCombatDoor* Door = nullptr;
        AActor* Insert = nullptr;
        if (bGated)
        {
            const FTransform Transform(Rotation, Threshold + FVector(0, 0, Standard.ClearHeightCm / 2.0));
            Door = SpawnOwned<AGirlSaviorCombatDoor>(*World, *Level, SpawnedActors, Transform,
                AGirlSaviorCombatDoor::StaticClass(), true);
            if (FinalGate || !Door)
            {
                return Fail(OutError, TEXT("Generated rescue requires one shared gate."));
            }
            Door->bStartsOpen = false;
            Door->Bounds->SetBoxExtent(FVector(20.0, Standard.ClearWidthCm / 2.0, Standard.ClearHeightCm / 2.0));
            Door->FinishSpawning(Transform);
            Door->Visual->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/Art/Materials/M_PrototypeCameraFade.M_PrototypeCameraFade")));
            Door->Visual->SetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel, ECR_Overlap);
            Door->Visual->ComponentTags.Add(TEXT("CameraFade"));
            Door->Visual->bDisallowNanite = true;
            Door->Visual->MarkRenderStateDirty();
            FinalGate = Door;
            Insert = Door;
        }
        else
        {
            Insert = SpawnOwned<ATargetPoint>(*World, *Level, SpawnedActors, FTransform(Rotation, Threshold));
            Rooms[ReadinessIndices.FindChecked(Connection.First.RoomInstanceId)].OpenLandingFloors.Add(Threshold - LandingOffset);
            Rooms[ReadinessIndices.FindChecked(Connection.Second.RoomInstanceId)].OpenLandingFloors.Add(Threshold + LandingOffset);
        }
        if (!Insert)
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to place insert %s."), *Connection.ConnectionId.ToString()));
        }
        Insert->Tags.Add(Connection.ConnectionId);
        Manifest->Connections.Add({Connection.ConnectionId, Connection.First, Connection.Second, Connection.InsertKind, Insert});
        First->CombatRoom->Neighbors.Add({Second->CombatRoom, Door});
        Second->CombatRoom->Neighbors.Add({First->CombatRoom, Door});
        Seams.Add({Connection.ConnectionId, Threshold, Threshold - LandingOffset, Threshold + LandingOffset, Door, {}, bGated, false});
    }

    for (const auto& Cap : Layout.WallCaps)
    {
        const auto& Module = *Modules.FindChecked(Cap.RoomInstanceId);
        FGirlSaviorRoomOpeningGeometry Opening;
        if (!ResolveOpening(*Placements.FindChecked(Cap.RoomInstanceId), Module, Cap.OpeningId, Standard, Opening))
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to resolve the wall cap in %s."), *Cap.RoomInstanceId.ToString()));
        }
        const FVector Normal = ToWorld(Opening.Normal, 1.0);
        const FVector Threshold = ToWorld(Opening.Threshold, Layout.GridStepCm);
        auto* Wall = SpawnBox(*World, *Level, SpawnedActors, *Cube,
            Threshold + FVector(0, 0, Standard.ClearHeightCm / 2.0), Normal.Rotation(),
            FVector(40.0, Standard.ClearWidthCm, Standard.ClearHeightCm), false);
        if (!Wall)
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to place the wall cap in %s."), *Cap.RoomInstanceId.ToString()));
        }
        Manifest->WallCaps.Add({Cap, Wall});
        const FVector Offset = Normal * Standard.LandingDepthCm;
        Seams.Add({Cap.OpeningId, Threshold, Threshold - Offset, Threshold + Offset, {}, Wall, false, true});
    }

    const TArray<FString> LiveErrors = Manifest->GetLayoutValidationErrors();
    if (!LiveErrors.IsEmpty() || !Start || !Early || !Arena || !Final || !Risk || !FinalGate)
    {
        return Fail(OutError, FString::Printf(TEXT("Invalid generated rescue manifest: %s"), *FString::Join(LiveErrors, TEXT("; "))));
    }
    // Two floor envelopes can touch without the record linking their rooms.
    for (int32 FirstIndex = 0; FirstIndex < Rooms.Num(); ++FirstIndex)
    {
        const auto& First = *Rooms[FirstIndex].CombatRoom.Get();
        const FVector FirstCenter = First.GetActorLocation();
        const FVector FirstHalfExtent = First.Volume->GetUnscaledBoxExtent() + FVector(1.0, 1.0, 0.0);
        for (int32 SecondIndex = FirstIndex + 1; SecondIndex < Rooms.Num(); ++SecondIndex)
        {
            const auto& Second = *Rooms[SecondIndex].CombatRoom.Get();
            if (First.IsAdjacentTo(Second))
            {
                continue;
            }
            const FVector SecondCenter = Second.GetActorLocation();
            const FVector SecondHalfExtent = Second.Volume->GetUnscaledBoxExtent() + FVector(1.0, 1.0, 0.0);
            const FVector Difference = SecondCenter - FirstCenter;
            const FVector CombinedHalfExtent = FirstHalfExtent + SecondHalfExtent;
            const bool bTouchesX = FMath::IsNearlyEqual(FMath::Abs(Difference.X), CombinedHalfExtent.X)
                && FMath::Abs(Difference.Y) < CombinedHalfExtent.Y;
            const bool bTouchesY = FMath::IsNearlyEqual(FMath::Abs(Difference.Y), CombinedHalfExtent.Y)
                && FMath::Abs(Difference.X) < CombinedHalfExtent.X;
            if (bTouchesX || bTouchesY)
            {
                const FVector Normal = bTouchesX ? FVector(FMath::Sign(Difference.X), 0.0, 0.0)
                    : FVector(0.0, FMath::Sign(Difference.Y), 0.0);
                const FVector OverlapStart = (FirstCenter - FirstHalfExtent).ComponentMax(SecondCenter - SecondHalfExtent);
                const FVector OverlapEnd = (FirstCenter + FirstHalfExtent).ComponentMin(SecondCenter + SecondHalfExtent);
                FVector Threshold = (OverlapStart + OverlapEnd) * 0.5;
                Threshold.Z = FirstCenter.Z;
                const FVector Offset = Normal * Standard.LandingDepthCm;
                const FName ContactId(*FString::Printf(TEXT("%s / %s"), *First.RoomId.ToString(), *Second.RoomId.ToString()));
                Seams.Add({ContactId, Threshold, Threshold - Offset, Threshold + Offset, {}, {}, false, true});
            }
        }
    }
    if (!PlaceRescuePayloads(Encounter, Route, *Start, *Early, *Arena, *Final, *Risk, OutError))
    {
        return false;
    }
    const auto* Shape = Catalog.Shapes.FindByPredicate([&Layout](const auto& Entry) { return Entry.ShapeId == Layout.ShapeId; });
    AGirlSaviorExpeditionRoomModule* Fork = nullptr;
    AGirlSaviorExpeditionRoomModule* Merge = nullptr;
    if (Shape && Shape->PrimaryPath.Num() == Shape->AlternatePath.Num())
    {
        bool bDiverged = false;
        for (int32 Index = 1; Index < Shape->PrimaryPath.Num(); ++Index)
        {
            if (!bDiverged && Shape->PrimaryPath[Index] != Shape->AlternatePath[Index])
            {
                Fork = Modules.FindRef(Shape->PrimaryPath[Index - 1]);
                bDiverged = true;
            }
            if (bDiverged && Shape->PrimaryPath[Index] == Shape->AlternatePath[Index])
            {
                Merge = Modules.FindRef(Shape->PrimaryPath[Index]);
                break;
            }
        }
    }
    if (!Fork || !Merge)
    {
        return Fail(OutError, TEXT("Generated branch cues have no fork or merge room."));
    }
    int32 ForkCues = 0;
    int32 MergeCues = 0;
    for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
    {
        auto* Cue = *It;
        const bool bFork = Cue->ActorHasTag(TEXT("GeneratedRescue.Cue.Fork"));
        const bool bMerge = Cue->ActorHasTag(TEXT("GeneratedRescue.Cue.Merge"));
        if (Cue->GetLevel() == Level && (bFork || bMerge))
        {
            const FVector Offset = Cue->GetActorLocation() + FVector(0.0, 0.0, 14000.0);
            if (bFork == bMerge || !MoveGroup(*Cue, {}, (bFork ? Fork : Merge)->GetActorLocation() + Offset))
            {
                return Fail(OutError, TEXT("Unable to place generated branch cues."));
            }
            (bFork ? ForkCues : MergeCues)++;
        }
    }
    if (ForkCues == 0 || MergeCues == 0)
    {
        return Fail(OutError, TEXT("The generated shell is missing saved branch cues."));
    }
    EntryTransform.SetRotation(EntryInward.Rotation().Quaternion());
    Encounter.Rooms.Add(Start);
    for (const auto& Module : Manifest->Rooms)
    {
        if (Module->CombatRoom != Start)
        {
            Encounter.Rooms.Add(Module->CombatRoom);
        }
    }
    Encounter.bWavesEnabled = true;
    Route.GeneratedRescueLayout = Manifest;
    Route.GeneratedRescueGate = FinalGate;
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::MoveGroup(AActor& Anchor, TConstArrayView<AActor*> Companions,
    const FVector& Position)
{
    const FVector Delta = Position - Anchor.GetActorLocation();
    const int32 FirstMovedIndex = MovedActors.Num();
    MovedActors.Add({&Anchor, Anchor.GetActorTransform()});
    for (AActor* Companion : Companions)
    {
        if (!IsValid(Companion))
        {
            return false;
        }
        MovedActors.Add({Companion, Companion->GetActorTransform()});
    }
    for (int32 Index = FirstMovedIndex; Index < MovedActors.Num(); ++Index)
    {
        const FMovedActor& Move = MovedActors[Index];
        FTransform Target = Move.OriginalTransform;
        Target.AddToTranslation(Delta);
        if (!MoveWorldTransform(*Move.Actor.Get(), Target))
        {
            return false;
        }
    }
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::PlaceRescuePayloads(AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early,
    const AGirlSaviorCombatRoom& Arena, const AGirlSaviorCombatRoom& Final, const AGirlSaviorCombatRoom& Risk, FText& OutError)
{
    if (!IsValid(Encounter.SafeArea) || !IsValid(Route.EarlyExtraction) || !IsValid(Route.FinalExtraction)
        || !IsValid(Route.RescuePortal) || !IsValid(Route.Campfire) || !IsValid(Route.Campfire->Boundary))
    {
        return Fail(OutError, TEXT("Generated shell is missing a rescue payload or the start ward."));
    }

    UWorld& World = *Encounter.GetWorld();
    const ULevel& Level = *Encounter.GetLevel();
    const auto Near = [](const AActor& Anchor)
    {
        return [Position = Anchor.GetActorLocation()](const AActor& Actor)
        {
            return FVector::DistSquared(Actor.GetActorLocation(), Position) < FMath::Square(900.0);
        };
    };
    const auto NearWard = Near(*Encounter.SafeArea);
    auto* PlayerStart = FindUniqueLevelActor<APlayerStart>(World, Level, NearWard);
    auto* WardNavExclusion = FindUniqueLevelActor<ANavModifierVolume>(World, Level, NearWard);
    auto* WardProjectilePanel = FindUniqueLevelActor<ATriggerBox>(World, Level, NearWard);
    auto* EarlyMark = FindUniqueLevelActor<AStaticMeshActor>(World, Level, Near(*Route.EarlyExtraction));
    auto* EarlyLight = FindUniqueLevelActor<APointLight>(World, Level, Near(*Route.EarlyExtraction));
    auto* FinalMark = FindUniqueLevelActor<AStaticMeshActor>(World, Level, Near(*Route.FinalExtraction));
    auto* FinalLight = FindUniqueLevelActor<APointLight>(World, Level, Near(*Route.FinalExtraction));
    if (!PlayerStart || !WardNavExclusion || !WardProjectilePanel || !EarlyMark || !EarlyLight || !FinalMark || !FinalLight)
    {
        return Fail(OutError, TEXT("The staged ward or extraction presentation has a missing or ambiguous companion actor."));
    }

    // The staging spawn and ward share the tested relative transforms from the authored rescue.
    AActor* WardCompanions[] = {WardNavExclusion, WardProjectilePanel};
    AActor* EarlyCompanions[] = {EarlyMark, EarlyLight};
    AActor* FinalCompanions[] = {FinalMark, FinalLight};
    TArray<AActor*, TInlineAllocator<4>> HearthCompanions = {Route.Campfire->Boundary.Get()};
    for (AActor* Anchor : Route.Campfire->EgressAnchors)
    {
        HearthCompanions.Add(Anchor);
    }
    const FVector EarlyCenter = Early.GetActorLocation();
    const FVector FinalCenter = Final.GetActorLocation();
    const FVector WardLocation = Start.GetActorLocation() + FVector(-805, 0, 100);
    const FVector EntryLocation = PlayerStart->GetActorLocation() + WardLocation - Encounter.SafeArea->GetActorLocation();
    if (!MoveGroup(*Encounter.SafeArea, WardCompanions, WardLocation)
        || !MoveGroup(*Route.EarlyExtraction, EarlyCompanions, EarlyCenter + FVector(260, 335, 90))
        || !MoveGroup(*Route.FinalExtraction, FinalCompanions, FinalCenter + FVector(180, 0, 90))
        || !MoveGroup(*Route.RescuePortal, {}, Arena.GetActorLocation() + FVector(0, 0, 95))
        || !MoveGroup(*Route.Campfire, HearthCompanions, EarlyCenter + FVector(630, -620, 90)))
    {
        return Fail(OutError, TEXT("Unable to move the staged ward, exits, portal or hearth."));
    }

    struct FCachePlacement
    {
        const TCHAR* CacheId;
        const AGirlSaviorCombatRoom& Room;
        FVector Offset;
    };
    const FCachePlacement Caches[] = {
        {TEXT("Rescue.Liora.ConstructionCache"), Early, FVector(-540, -635, 0)},
        {TEXT("Rescue.Liora.FinalCache"), Final, FVector(405, -620, 0)},
        {TEXT("Rescue.Liora.RiskCache"), Risk, FVector(570, -510, 0)},
    };
    if (Route.LootCaches.Num() != UE_ARRAY_COUNT(Caches))
    {
        return Fail(OutError, TEXT("Generated rescue shell cache count differs from the payload contract."));
    }
    for (const FCachePlacement& Placement : Caches)
    {
        const auto* Found = Route.LootCaches.FindByPredicate([Id = FName(Placement.CacheId)](const auto& Cache)
        {
            return IsValid(Cache) && Cache->CacheId == Id;
        });
        if (!Found)
        {
            return Fail(OutError, FString::Printf(TEXT("Missing generated rescue cache %s."), Placement.CacheId));
        }
        auto* Cache = Found->Get();
        OriginalCacheRoomIds.Add(Cache, Cache->RequiredRoomId);
        Cache->RequiredRoomId = Placement.Room.RoomId;
        if (!MoveGroup(*Cache, {}, Placement.Room.GetActorLocation() + Placement.Offset))
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to move rescue cache %s."), Placement.CacheId));
        }
    }
    Encounter.FirstRoomVolume->SetWorldLocation(Start.GetActorLocation() + FVector(-405, 0, 100));
    Encounter.ExitVolume->SetWorldLocation(FinalCenter + FVector(950, 730, 100));
    EntryTransform = PlayerStart->GetActorTransform();
    EntryTransform.SetLocation(EntryLocation);
    EntryTransform.SetScale3D(FVector::OneVector);
    HoldingPlayerStart = PlayerStart;
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::MovePlayerStartToEntry()
{
    auto* Start = HoldingPlayerStart.Get();
    if (!Start || !MoveGroup(*Start, {}, EntryTransform.GetLocation()))
    {
        return false;
    }
    return Start->SetActorRotation(EntryTransform.Rotator(), ETeleportType::TeleportPhysics);
}

EGirlSaviorExpeditionLayoutReadiness FGirlSaviorExpeditionLayoutMaterializer::Poll(
    const AGirlSaviorCharacter& Pawn, FText& OutError) const
{
    OutError = FText::GetEmpty();
    const auto Failed = [&OutError](const FString& Detail)
    {
        Fail(OutError, Detail);
        return EReadiness::Failed;
    };
    const auto Pending = [&OutError](const FText& Reason)
    {
        OutError = Reason;
        return EReadiness::Pending;
    };
    auto* Encounter = BoundEncounter.Get();
    auto* Route = BoundRoute.Get();
    UWorld* World = Pawn.GetWorld();
    const UCapsuleComponent* Capsule = Pawn.GetCapsuleComponent();
    if (!World || !Encounter || !Route || Encounter->GetWorld() != World || !Capsule
        || !IsValid(Route->GeneratedRescueGate) || Route->GeneratedRescueGate->IsOpen()
        || !IsValid(Route->GeneratedRescueLayout) || !IsValid(Encounter->SafeArea)
        || Encounter->Rooms.IsEmpty() || !IsValid(Encounter->Rooms[0])
        || !IsValid(Route->EarlyExtraction) || !IsValid(Route->FinalExtraction) || !IsValid(Route->RescuePortal)
        || SpawnedActors.ContainsByPredicate([](const auto& Actor) { return !Actor.IsValid(); }))
    {
        return Failed(TEXT("The pending layout, pawn or closed gate is no longer available."));
    }

    const FName Profile = Capsule->GetCollisionProfileName();
    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const double Radius = Capsule->GetScaledCapsuleRadius();
    const FVector CapsuleBaseOffset(0, 0, HalfHeight + 2.5);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    FCollisionQueryParams CollisionParams(SCENE_QUERY_STAT(ExpeditionLayoutAdmission), false, &Pawn);
    const auto FloorSupported = [&](const FVector& Floor)
    {
        FHitResult Hit;
        FCollisionQueryParams FloorParams = CollisionParams;
        FloorParams.AddIgnoredActor(Route->GeneratedRescueGate.Get());
        return World->LineTraceSingleByProfile(Hit, Floor + FVector(0, 0, 20), Floor - FVector(0, 0, 20), Profile, FloorParams)
            && Hit.ImpactNormal.Z > 0.95 && FMath::Abs(Hit.ImpactPoint.Z - Floor.Z) <= 2.0;
    };
    const auto Sweep = [&](const FVector& FirstCenter, const FVector& SecondCenter, FHitResult& Hit)
    {
        return World->SweepSingleByProfile(Hit, FirstCenter, SecondCenter, FQuat::Identity, Profile, Shape, CollisionParams);
    };
    const auto CapsuleClear = [&](const FVector& Center)
    {
        return !World->OverlapBlockingTestByProfile(Center, FQuat::Identity, Profile, Shape, CollisionParams);
    };

    const FVector Entry = EntryTransform.GetLocation();
    const FVector EntryFloor(Entry.X, Entry.Y, Encounter->Rooms[0]->GetActorLocation().Z);
    const auto* EntryBounds = Rooms.FindByPredicate([Encounter](const FRoomReadiness& Room)
    {
        return Room.CombatRoom.Get() == Encounter->Rooms[0].Get();
    });
    FHitResult EntrySweep;
    if (!EntryBounds || !EntryBounds->CameraBounds.IsValid() || !EntryBounds->CameraBounds->ContainsPoint(Entry)
        || !Encounter->Rooms[0]->ContainsPoint(Entry) || !Encounter->SafeArea->IntersectsCapsuleAt(Entry, Radius, HalfHeight)
        || !FloorSupported(EntryFloor) || !CapsuleClear(Entry) || !FloorSupported(EntryLandingFloor)
        || Sweep(EntryFloor + CapsuleBaseOffset, EntryLandingFloor + CapsuleBaseOffset, EntrySweep))
    {
        return Failed(TEXT("The start ward entry or its physical egress is obstructed."));
    }

    for (const FSeam& Seam : Seams)
    {
        const bool bFloorSupported = Seam.bSealed || (FloorSupported(Seam.FirstFloor)
            && FloorSupported(Seam.Threshold) && FloorSupported(Seam.SecondFloor));
        FHitResult Forward;
        FHitResult Back;
        const FVector FirstCenter = Seam.FirstFloor + CapsuleBaseOffset;
        const FVector SecondCenter = Seam.SecondFloor + CapsuleBaseOffset;
        const bool bForwardBlocked = Sweep(FirstCenter, SecondCenter, Forward);
        const bool bBackBlocked = Sweep(SecondCenter, FirstCenter, Back);
        const bool bCorrectObstruction = Seam.bSealed ? (bForwardBlocked && bBackBlocked)
            : Seam.bGated ? (Seam.Gate.IsValid() && Forward.GetActor() == Seam.Gate.Get() && Back.GetActor() == Seam.Gate.Get())
            : (!bForwardBlocked && !bBackBlocked);
        if (!bFloorSupported || !bCorrectObstruction)
        {
            return Failed(FString::Printf(TEXT("Physical admission failed at seam %s."), *Seam.Id.ToString()));
        }
    }
    for (const FRoomReadiness& Room : Rooms)
    {
        if (!Room.CombatRoom.IsValid() || !Room.CameraBounds.IsValid() || !Room.CameraBounds->IsConfigurationValid()
            || !Room.CameraBounds->ContainsPoint(Room.CombatRoom->GetActorLocation()))
        {
            return Failed(TEXT("A generated room has no valid combat or camera bounds."));
        }
    }

    auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    FNavAgentProperties Agent = Pawn.GetNavAgentPropertiesRef();
    Agent.AgentRadius = Radius;
    Agent.AgentHeight = HalfHeight * 2.0;
    const ANavigationData* NavData = Navigation ? Navigation->GetNavDataForProps(Agent, EntryLandingFloor) : nullptr;
    if (!NavData || UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(World))
    {
        return Pending(LOCTEXT("NavigationBuilding", "Ожидаем построения путей в комнатах вылазки."));
    }
    const auto Project = [&](const FVector& Floor, FNavLocation& Point)
    {
        return Navigation->ProjectPointToNavigation(Floor, Point, FVector(55, 55, 150), NavData)
            && FVector::DistSquared2D(Floor, Point.Location) <= FMath::Square(50.0)
            && FMath::Abs(Floor.Z - Point.Location.Z) <= 40.0;
    };
    const auto HasPath = [&](const FNavLocation& From, const FNavLocation& To, double MaxLength = TNumericLimits<double>::Max())
    {
        if (From.Location.Equals(To.Location, 1.0))
        {
            return true;
        }
        FPathFindingQuery Query(Encounter, *NavData, From.Location, To.Location);
        Query.SetAllowPartialPaths(false);
        const FPathFindingResult Result = Navigation->FindPathSync(Agent, Query);
        return Result.IsSuccessful() && Result.Path.IsValid() && !Result.Path->IsPartial()
            && Result.Path->GetLength() <= MaxLength;
    };
    const auto PathBothWays = [&](const FVector& First, const FVector& Second)
    {
        FNavLocation From;
        FNavLocation To;
        return Project(First, From) && Project(Second, To) && HasPath(From, To) && HasPath(To, From);
    };
    const auto NavFailure = [&Pending](const FString& Detail)
    {
        return Pending(FText::Format(LOCTEXT("NavigationIncomplete", "Ожидаем готовности путей вылазки ({0})."),
            FText::FromString(Detail)));
    };

    FNavLocation EntryEgress;
    if (!Project(EntryLandingFloor, EntryEgress))
    {
        return NavFailure(TEXT("Start"));
    }
    for (const FSeam& Seam : Seams)
    {
        if (Seam.bSealed)
        {
            continue;
        }
        FNavLocation First;
        FNavLocation Second;
        if (!Project(Seam.FirstFloor, First) || !Project(Seam.SecondFloor, Second))
        {
            return NavFailure(Seam.Id.ToString());
        }
        const double MaxLength = Seam.bGated ? TNumericLimits<double>::Max()
            : FVector::Dist(First.Location, Second.Location) + 120.0;
        if (HasPath(First, Second, MaxLength) == Seam.bGated || HasPath(Second, First, MaxLength) == Seam.bGated)
        {
            return NavFailure(Seam.Id.ToString());
        }
    }

    const auto PayloadFloor = [](const AActor& Actor)
    {
        const FVector Position = Actor.GetActorLocation();
        return FVector(Position.X, Position.Y, 0.0);
    };
    const FVector EarlyFloor = PayloadFloor(*Route->EarlyExtraction);
    const FVector RescueFloor = PayloadFloor(*Route->RescuePortal);
    const FVector FinalFloor = PayloadFloor(*Route->FinalExtraction);
    FNavLocation FinalNav;
    if (!PathBothWays(EntryLandingFloor, EarlyFloor) || !PathBothWays(EntryLandingFloor, RescueFloor)
        || !PathBothWays(RescueFloor, EarlyFloor) || !Project(FinalFloor, FinalNav)
        || HasPath(EntryEgress, FinalNav) || HasPath(FinalNav, EntryEgress))
    {
        return NavFailure(TEXT("Rescue.Liora"));
    }

    for (const FRoomReadiness& Room : Rooms)
    {
        const AGirlSaviorCombatRoom& Combat = *Room.CombatRoom.Get();
        // The quiet final room lies on the isolated side of the gate during admission.
        const FVector Destination = Room.OpenLandingFloors.IsEmpty()
            ? Combat.GetActorLocation() : Room.OpenLandingFloors[0];
        for (const FVector& Landing : Room.OpenLandingFloors)
        {
            if (!PathBothWays(Destination, Landing))
            {
                return NavFailure(Combat.RoomId.ToString());
            }
        }
        int32 ClearBanks = 0;
        int32 UsableBanks = 0;
        const int32 RequiredSlots = FMath::Max(1, Combat.GeneratedMaximumGroupSize);
        for (const FGirlSaviorWaveEntrance& Bank : Combat.Entrances)
        {
            int32 ClearSlots = 0;
            int32 UsableSlots = 0;
            for (const FTransform& Slot : Bank.Slots)
            {
                const FTransform SpawnTransform = Slot * Combat.GetActorTransform();
                const FVector Center = SpawnTransform.GetLocation();
                const FVector Floor(Center.X, Center.Y, Combat.GetActorLocation().Z);
                const bool bWaveCapsulesClear = Algo::AllOf(WaveRoles, [&](const EGirlSaviorEnemyRole Role)
                {
                    const auto* Defaults = Encounter->GetEnemyDefaults(Role);
                    return Defaults && GirlSaviorWaveSpatial::IsSlotClear(*Encounter, *Defaults, SpawnTransform);
                });
                ClearSlots += bWaveCapsulesClear ? 1 : 0;
                UsableSlots += bWaveCapsulesClear && PathBothWays(Floor, Destination) ? 1 : 0;
            }
            ClearBanks += ClearSlots >= RequiredSlots ? 1 : 0;
            UsableBanks += UsableSlots >= RequiredSlots ? 1 : 0;
        }
        const int32 RequiredBanks = FMath::Max(Room.RequiredClosedGateApproaches, Combat.bAllowsReinforcements ? 1 : 0);
        if (ClearBanks < RequiredBanks)
        {
            return Failed(FString::Printf(TEXT("Enemy capsules lack spawn clearance or floor support in %s."), *Combat.RoomId.ToString()));
        }
        if (UsableBanks < RequiredBanks)
        {
            return NavFailure(Combat.RoomId.ToString());
        }
    }
    return EReadiness::Ready;
}

void FGirlSaviorExpeditionLayoutMaterializer::Reset()
{
    if (auto* Encounter = BoundEncounter.Get())
    {
        Encounter->Rooms.Reset();
        Encounter->bWavesEnabled = false;
        if (IsValid(Encounter->FirstRoomVolume))
        {
            Encounter->FirstRoomVolume->SetRelativeLocation(OriginalFirstRoomVolumeLocation);
        }
        if (IsValid(Encounter->ExitVolume))
        {
            Encounter->ExitVolume->SetRelativeLocation(OriginalExitVolumeLocation);
        }
    }
    if (auto* Route = BoundRoute.Get())
    {
        Route->GeneratedRescueLayout = nullptr;
        Route->GeneratedRescueGate = nullptr;
        Route->ActiveRescueWaveProfile = OriginalActiveRescueProfile.Get();
    }
    for (const auto& [WeakCache, RoomId] : OriginalCacheRoomIds)
    {
        if (auto* Cache = WeakCache.Get())
        {
            Cache->RequiredRoomId = RoomId;
        }
    }
    // Restore parent transforms first. Attached companions then return to their exact world transform.
    for (const FMovedActor& Move : MovedActors)
    {
        if (auto* Actor = Move.Actor.Get())
        {
            UWorld* World = Actor->GetWorld();
            if (World && !World->bIsTearingDown)
            {
                MoveWorldTransform(*Actor, Move.OriginalTransform);
            }
        }
    }
    for (int32 Index = SpawnedActors.Num() - 1; Index >= 0; --Index)
    {
        if (auto* Actor = SpawnedActors[Index].Get())
        {
            UWorld* World = Actor->GetWorld();
            if (World && !World->bIsTearingDown)
            {
                Actor->Destroy();
            }
        }
    }
    BoundEncounter.Reset();
    BoundRoute.Reset();
    OriginalActiveRescueProfile.Reset();
    SpawnedActors.Reset();
    MovedActors.Reset();
    OriginalCacheRoomIds.Reset();
    Seams.Reset();
    Rooms.Reset();
    EntryTransform = FTransform::Identity;
    EntryLandingFloor = FVector::ZeroVector;
}

#undef LOCTEXT_NAMESPACE
