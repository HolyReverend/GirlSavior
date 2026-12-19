#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "Algo/AllOf.h"
#include "Algo/Count.h"
#include "Camera/GirlSaviorCameraChannels.h"
#include "Camera/GirlSaviorCameraRoomBounds.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Encounters/GirlSaviorWaveSpatial.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Level.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionTransitionSubsystem.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Expeditions/Rooms/GirlSaviorFloorLayout.h"
#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Passages/GirlSaviorPassageMarker.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorThreeChestsPresentation.h"
#include "Expeditions/Puzzles/ThreeChestsLayout.h"
#include "Expeditions/Puzzles/RunawayKeyLayout.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzleDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDisplay.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Puzzles/GirlSaviorShootingGallery.h"
#include "Expeditions/Puzzles/GirlSaviorMirrorBoard.h"
#include "Expeditions/Puzzles/MagicMirrors.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInterface.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavModifierVolume.h"
#include "NavigationSystem.h"
#include "ProceduralMeshComponent.h"
#include "UObject/StrongObjectPtr.h"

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
constexpr double SmallRoomHalfWidthCm = 600.0;
constexpr double MediumRoomHalfWidthCm = 900.0;
constexpr double RoomTriggerInsetCm = 1.0;

const FName StartRole(TEXT("Start"));
const FName EarlyRole(TEXT("EarlyExit"));
const FName ArenaRole(TEXT("RescueArena"));
const FName SharedCacheRole(TEXT("ResourceCache"));
const FName FinalRole(TEXT("FinalExit"));
const FName QuietPassageRole(TEXT("QuietPassage"));
const FName RepeatChargerRole(TEXT("RepeatCharger"));
const FName TeachShooterRole(TEXT("TeachShooter"));
const FName RepeatShooterRole(TEXT("RepeatShooter"));
const FName WeaponIntroductionRole(TEXT("WeaponIntroduction"));

bool IsSmallReturnRoom(const AGirlSaviorCombatRoom& Room)
{
    const FVector Extent = Room.Volume->Bounds.BoxExtent;
    return Extent.X < SmallRoomHalfWidthCm && Extent.Y < SmallRoomHalfWidthCm;
}

bool FitsInsideRoomFootprint(const AGirlSaviorCombatRoom& Room, const FBox& Bounds)
{
    const FBox RoomBounds = Room.Volume->Bounds.GetBox();
    return Bounds.Min.X >= RoomBounds.Min.X && Bounds.Max.X <= RoomBounds.Max.X
        && Bounds.Min.Y >= RoomBounds.Min.Y && Bounds.Max.Y <= RoomBounds.Max.Y;
}
const FName WeaponRequiredRole(TEXT("RequiredEncounter"));
const FName WeaponFindRole(TEXT("WeaponFind"));
const FName HuntTargetRole(TEXT("HuntTarget"));
const FName HuntSupplyCacheId(TEXT("Hunt.Stonebreaker.SupplyCache"));
const FName HuntFinalCacheId(TEXT("Hunt.Stonebreaker.FinalCache"));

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
    const FGirlSaviorResolvedExpeditionRoom& Placement, const FVector2D& RoomHalfExtent, double SpawnCenterHeightCm,
    double FiniteSlotSpacingCm)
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
    const bool bFinite = !Placement.FiniteEncounterRoles.IsEmpty();
    const auto FiniteCorner = [&](int32 Side, double Sign)
    {
        const FIntPoint Axis = SideAxes[Side];
        const double Depth = (Axis.X != 0 ? RoomHalfExtent.X : RoomHalfExtent.Y) - 270.0;
        const double TangentExtent = Axis.X != 0 ? RoomHalfExtent.Y : RoomHalfExtent.X;
        const double Offset = Sign * (TangentExtent - 260.0);
        return FVector(Axis.X * Depth - Axis.Y * Offset, Axis.Y * Depth + Axis.X * Offset, 0.0);
    };
    TArray<FGirlSaviorWaveEntrance> Entrances;
    FVector FirstFiniteCorner = FVector::ZeroVector;
    for (int32 BankIndex = 0; BankIndex < 2; ++BankIndex)
    {
        const int32 Side = bEarlyExit ? (BankIndex == 0 ? 2 : 3)
            : ClosedSides[FMath::Min(BankIndex, ClosedSides.Num() - 1)];
        const FIntPoint Axis = SideAxes[Side];
        const double SideDepth = (Axis.X != 0 ? RoomHalfExtent.X : RoomHalfExtent.Y) - 270.0;
        FGirlSaviorWaveEntrance& Bank = Entrances.AddDefaulted_GetRef();
        Bank.EntranceId = FName(*FString::Printf(TEXT("%s%sBank%d"), bFinite ? TEXT("Finite") : TEXT(""),
            SideNames[Side], BankIndex + 1));
        Bank.ApproachDirection = FVector(-Axis.X, -Axis.Y, 0.0);
        if (bFinite)
        {
            const FVector NegativeCorner = FiniteCorner(Side, -1.0);
            const FVector PositiveCorner = FiniteCorner(Side, 1.0);
            const double BankSign = BankIndex == 0
                || FVector::DistSquared(FirstFiniteCorner, NegativeCorner) > FVector::DistSquared(FirstFiniteCorner, PositiveCorner)
                ? -1.0 : 1.0;
            if (BankIndex == 0)
            {
                FirstFiniteCorner = NegativeCorner;
            }
            const double TangentExtent = Axis.X != 0 ? RoomHalfExtent.Y : RoomHalfExtent.X;
            const double CornerOffset = TangentExtent - 260.0;
            for (int32 Row = 0; Row < 2; ++Row)
            {
                for (int32 Column = 0; Column < 3; ++Column)
                {
                    const double Depth = SideDepth - Row * FiniteSlotSpacingCm;
                    const double Offset = BankSign * (CornerOffset - Column * FiniteSlotSpacingCm);
                    const FVector Position(Axis.X * Depth - Axis.Y * Offset, Axis.Y * Depth + Axis.X * Offset, SpawnCenterHeightCm);
                    Bank.Slots.Emplace(FRotator(0.0, Side * 90.0 + 180.0, 0.0), Position);
                }
            }
            continue;
        }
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

bool PlaceTableChallenges(AGirlSaviorExpeditionRoute& Route, AGirlSaviorCombatEncounter& Encounter,
    const FGirlSaviorResolvedExpeditionLayout& Layout, TArray<TWeakObjectPtr<AActor>>& Owned, const auto& Seams,
    const FTransform& RouteToWorld)
{
    auto& World = *Route.GetWorld();
    auto& Level = *Route.GetLevel();
    for (const auto& Row : Layout.Rooms)
    {
        const bool bSupplies = Row.RoleId == TEXT("Supplies");
        const bool bFloorTrial = Row.RoleId == TEXT("BetrayingFloor") && Row.VariantId.ToString().EndsWith(TEXT(".Trial"));
        const bool bSlimeTrial = Row.RoleId == TEXT("StickySlime") && Row.VariantId.ToString().EndsWith(TEXT(".Trial"));
        const bool bSlipperyFloorTrial = Row.RoleId == TEXT("SlipperyFloor") && Row.VariantId.ToString().EndsWith(TEXT(".Trial"));
        const bool bDuckCurseTrial = Row.RoleId == TEXT("DuckCurse") && Row.VariantId.ToString().EndsWith(TEXT(".Trial"));
        const bool bBoulderTrial = Row.RoleId == TEXT("RollingBoulder") && Row.VariantId.ToString().EndsWith(TEXT(".Trial"));
        const bool bTrapTrial = bFloorTrial || bSlimeTrial || bSlipperyFloorTrial || bDuckCurseTrial || bBoulderTrial;
        if (!bTrapTrial && !bSupplies && !FGirlSaviorSideChallenge::IsChallenge(Row.RoleId)) { continue; }
        if (bTrapTrial && Route.FloorTrialReward.IsValid()) { return false; }
        const FVector LocalCenter = ToWorld(Row.GridCenter, Layout.GridStepCm);
        const FVector Center = RouteToWorld.TransformPosition(LocalCenter);
        const FQuat Rotation = RouteToWorld.GetRotation();
        const auto InRoom = [&Center, &Rotation](const FVector& Offset)
        {
            return FTransform(Rotation, Center + Rotation.RotateVector(Offset));
        };
        UClass* CacheClass = LoadClass<AGirlSaviorLootCache>(nullptr,
            TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C"));
        auto* Definition = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr, bSupplies
            ? TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_Construction.DA_LootCache_Construction")
            : TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_LootCache_MusicalPlates.DA_LootCache_MusicalPlates"));
        const auto* Floor = bFloorTrial ? Route.RuntimeFloor.Get() : nullptr;
        if (bFloorTrial && (!Floor || Floor->Capture().RewardCacheId != FGirlSaviorSideChallenge::Cache(Row.SlotId)))
        {
            return false;
        }
        auto* Slime = bSlimeTrial ? Route.RuntimeSlime.Get() : nullptr;
        if (bSlimeTrial && (!Slime || Slime->Capture().RewardCacheId != FGirlSaviorSideChallenge::Cache(Row.SlotId)))
        {
            return false;
        }
        auto* SlipperyFloor = bSlipperyFloorTrial ? Route.RuntimeSlipperyFloor.Get() : nullptr;
        if (bSlipperyFloorTrial && (!SlipperyFloor || SlipperyFloor->Capture().RewardCacheId != FGirlSaviorSideChallenge::Cache(Row.SlotId)))
        {
            return false;
        }
        auto* DuckCurse = bDuckCurseTrial ? Route.RuntimeDuckCurse.Get() : nullptr;
        if (bDuckCurseTrial && (!DuckCurse || DuckCurse->Capture().RewardCacheId != FGirlSaviorSideChallenge::Cache(Row.SlotId)))
        {
            return false;
        }
        auto* Boulder = bBoulderTrial ? Route.RuntimeRollingBoulder.Get() : nullptr;
        if (bBoulderTrial && (!Boulder || Boulder->Capture().RewardCacheId != FGirlSaviorSideChallenge::Cache(Row.SlotId)))
        {
            return false;
        }
        const FTransform RewardTransform = Boulder ? Boulder->GetRewardChestTransform()
            : DuckCurse ? DuckCurse->GetRewardChestTransform()
            : SlipperyFloor ? SlipperyFloor->GetRewardChestTransform()
            : Slime ? Slime->GetRewardChestTransform()
            : Floor ? Floor->GetRewardChestTransform() : InRoom(FVector(530, 570, 0));
        auto* Reward = CacheClass ? SpawnOwned<AGirlSaviorLootCache>(World, Level, Owned,
            RewardTransform, CacheClass) : nullptr;
        if (!Reward || !Definition) { return false; }
        Reward->CacheId = Reward->SourceId = FGirlSaviorSideChallenge::Cache(Row.SlotId);
        Reward->RequiredRoomId = Row.SlotId;
        Reward->bRequiresObjective = false;
        Reward->CacheDefinition = Definition;
        Route.LootCaches.Add(Reward);
        if (bSupplies) { continue; }
        if (bTrapTrial)
        {
            Route.FloorTrialReward = Reward;
            if (Slime) { Slime->BindReward(*Reward, Route); }
            if (SlipperyFloor) { SlipperyFloor->BindReward(*Reward, Route); }
            if (DuckCurse) { DuckCurse->BindReward(*Reward, Route); }
            if (Boulder) { Boulder->BindReward(*Reward, Route); }
            continue;
        }
        auto& Challenge = Route.SideChallenges.AddDefaulted_GetRef();
        Challenge.RoomId = Row.SlotId;
        Challenge.Role = Row.RoleId;
        Challenge.VariantId = Row.VariantId;
        Challenge.Reward = Reward;
        if (Challenge.IsBattle())
        {
            UClass* EnemyClass = LoadClass<AGirlSaviorEnemyCharacter>(nullptr,
                Row.RoleId == TEXT("SpurElite") && FParse::Param(FCommandLine::Get(), TEXT("RiftWeaver78"))
                ? TEXT("/Game/Blueprints/Combat/BP_EnemyRiftWeaver.BP_EnemyRiftWeaver_C")
                : TEXT("/Game/Blueprints/Combat/BP_EnemyStonebreaker.BP_EnemyStonebreaker_C"));
            auto* Bounds = SpawnOwned<ATriggerBox>(World, Level, Owned, InRoom(FVector::ZeroVector));
            auto* Box = Bounds ? Cast<UBoxComponent>(Bounds->GetCollisionComponent()) : nullptr;
            const auto* Defaults = EnemyClass ? EnemyClass->GetDefaultObject<AGirlSaviorEnemyCharacter>() : nullptr;
            if (!Box || !Defaults || !Defaults->Definition) { return false; }
            Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Box->SetBoxExtent(FVector(1199, 1199, 320));
            const FTransform Spawn = InRoom(FVector(0, 0, Defaults->Definition->CapsuleHalfHeight + 2));
            auto* Guardian = SpawnOwned<AGirlSaviorEnemyCharacter>(World, Level, Owned, Spawn, EnemyClass, true);
            if (!Guardian) { return false; }
            Guardian->FixtureRoomBounds = Bounds;
            if (Guardian->IsRiftWeaver())
            {
                Guardian->RiftExitOffsets = { FVector(280,0,0), FVector(-280,0,0), FVector(0,280,0), FVector(0,-280,0),
                    FVector(240,240,0), FVector(-240,240,0), FVector(240,-240,0), FVector(-240,-240,0) };
            }
            Guardian->Tags.Add(TEXT("Runtime.SideGuardian"));
            Guardian->Tags.Add(FName(*(TEXT("CheckpointEnemy.") + Row.SlotId.ToString() + TEXT(".Guardian"))));
            Guardian->FinishSpawning(Spawn);
            Encounter.PlacedEnemies.Add(Guardian);
            Challenge.Guardian = Guardian;
        }
        else if (Row.RoleId == TEXT("MagicShootingGallery"))
        {
            using namespace GirlSavior::Gallery;
            const int32 Tier = TierForVariant(Row.VariantId);
            const FTransform Stage(Rotation * BoardRotation.Quaternion(), Center);
            auto* Board = SpawnOwned<AGirlSaviorShootingGallery>(World, Level, Owned, Stage);
            const uint32 Seed = HashCombineFast(uint32(Layout.Request.Seed), FCrc::StrCrc32(*Row.SlotId.ToString()));
            if (!Board || !Board->Install(Tier, Seed, Route, Encounter, *Reward)) { return false; }
            Challenge.GalleryTier = Tier;
            Challenge.GalleryBoard = Board;
            const FTransform Action(Stage.GetRotation(), Stage.TransformPosition(Mark + FVector(0,0,85)));
            auto* Point = SpawnOwned<AGirlSaviorExpeditionInteractionPoint>(World, Level, Owned, Action);
            if (!Point) { return false; }
            Point->InteractionKind = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
            Point->SourceId = FName(*(Row.SlotId.ToString() + TEXT(".Start")));
            Point->InteractionVolume->SetBoxExtent(FVector(72, 72, 100));
            Challenge.Actions.Add(Point);
        }
        else if (Row.RoleId == TEXT("MagicMirrors"))
        {
            using namespace GirlSavior::Mirrors;
            const int32 Tier = TierForVariant(Row.VariantId);
            if (!Tier) { return false; }
            Challenge.MirrorTier = Tier;
            const FTransform BoardTransform(Rotation * BoardRotation.Quaternion(), Center);
            auto* Board = SpawnOwned<AGirlSaviorMirrorBoard>(World, Level, Owned, BoardTransform);
            if (!Board || !Board->Install(Tier, Layout.Request.Seed, Row.SlotId, *Reward)) { return false; }
            Challenge.MirrorBoard = Board;
            for (int32 Index = 0; Index <= FrameCount(Tier); ++Index)
            {
                const FVector Pivot = Anchor(Tier, ActionNode(Tier, Index));
                const FTransform Action(BoardTransform.GetRotation(), BoardTransform.TransformPosition(Pivot + FVector(0,0,85)));
                auto* Point = SpawnOwned<AGirlSaviorExpeditionInteractionPoint>(World, Level, Owned, Action);
                if (!Point) { return false; }
                Point->InteractionKind = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
                Point->SourceId = FName(*FString::Printf(TEXT("%s.Action%d"), *Row.SlotId.ToString(), Index));
                Point->InteractionVolume->SetBoxExtent(FVector(118, 118, 100));
                Challenge.Actions.Add(Point);
            }
        }
        if (const int32 Tier = Challenge.TieredRewardLevel())
        {
            for (const auto& Edge : Layout.Connections)
            {
                if (Edge.First.RoomInstanceId != Row.SlotId && Edge.Second.RoomInstanceId != Row.SlotId) { continue; }
                const auto* Seam = Seams.FindByPredicate([&Edge](const auto& Candidate) { return Candidate.Id == Edge.ConnectionId; });
                if (!Seam) { return false; }
                const FVector Outward = (Seam->Threshold - Center).GetSafeNormal2D();
                auto* Sign = SpawnOwned<AGirlSaviorMusicalPlatesDisplay>(World, Level, Owned,
                    FTransform(Rotation * FRotator(0, 135, 0).Quaternion(), Seam->Threshold + Outward * 265.));
                if (!Sign) { return false; }
                Sign->ShowEntrancePreview(Tier, false);
                Challenge.TierSigns.Add(Sign);
            }
        }
        else if (!Challenge.IsBattle())
        {
            auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
            if (!Cube) { return false; }
            const auto Display = [&](FVector Offset, FVector Size, UMaterialInterface* Material)
            {
                auto* Actor = SpawnOwned<AStaticMeshActor>(World, Level, Owned, InRoom(Offset));
                if (!Actor) { return Actor; }
                auto* Mesh = Actor->GetStaticMeshComponent();
                Mesh->SetMobility(EComponentMobility::Movable);
                Mesh->SetStaticMesh(Cube);
                Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Mesh->SetCanEverAffectNavigation(false);
                Mesh->SetWorldScale3D(Size / 100);
                if (Material) { Mesh->SetMaterial(0, Material); }
                return Actor;
            };
            const auto PropAnchor = [&](const FVector& Offset)
            {
                auto* Actor = SpawnOwned<AStaticMeshActor>(World, Level, Owned, InRoom(Offset));
                if (Actor)
                {
                    Actor->SetActorEnableCollision(false);
                    Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
                    Actor->GetStaticMeshComponent()->SetCanEverAffectNavigation(false);
                }
                return Actor;
            };
            const auto DropProp = [&](AStaticMeshActor* Actor)
            {
                if (Actor)
                {
                    Owned.RemoveSingleSwap(TWeakObjectPtr<AActor>(Actor));
                    Actor->Destroy();
                }
            };
            auto* Bronze = LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/Art/Materials/Expeditions/Loot/M_LootCache_Bronze.M_LootCache_Bronze"));
            GirlSavior::ThreeChests::FLayout Chests(LocalCenter, Layout.Request.Seed);
            for (int32 Index = 0; Index < 3; ++Index)
            {
                Chests.Seats[Index] *= RouteToWorld;
                Chests.Actions[Index] *= RouteToWorld;
            }
            Chests.Plate *= RouteToWorld;
            Chests.Reward *= RouteToWorld;
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const FVector Offset = Rotation.UnrotateVector(Chests.Choice(Index).GetLocation() - Center);
                auto* Point = SpawnOwned<AGirlSaviorExpeditionInteractionPoint>(World, Level, Owned, Chests.Actions[Index]);
                if (!Point) { return false; }
                Point->InteractionKind = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
                Point->SourceId = FName(*FString::Printf(TEXT("%s.Action%d"), *Row.SlotId.ToString(), Index));
                Point->InteractionVolume->SetBoxExtent(GirlSavior::ThreeChests::ActionExtentCm);
                Challenge.Actions.Add(Point);
                {
                    auto* Chest = SpawnOwned<AGirlSaviorLootCache>(World, Level, Owned, Chests.Choice(Index), CacheClass);
                    if (!Chest) { return false; }
                    Chest->SetActorEnableCollision(false);
                    Challenge.Indicators.Add(Chest);
                    if (Chest->TryInstallPuzzleChoiceVisual(Point->SourceId, Index, Encounter.GetCampRunId()))
                    {
                        continue;
                    }
                    const int32 Marks = Index == 0 ? 5 : Index == 1 ? 1 : 2;
                    for (int32 Mark = 0; Mark < Marks; ++Mark)
                    {
                        const double Y = (Mark - (Marks - 1) / 2.0) * (Index == 0 ? 18 : 46);
                        if (!Display(Offset + FVector(0, Y, 108), Index == 1 ? FVector(45, 45, 16) : FVector(14, 14, 30), Bronze))
                        {
                            return false;
                        }
                    }
                }
            }
            {
                Reward->SetActorTransform(Chests.Reward);
                const auto* Link = Layout.Connections.FindByPredicate([&Row](const auto& Edge)
                {
                    return Edge.First.RoomInstanceId == Row.SlotId || Edge.Second.RoomInstanceId == Row.SlotId;
                });
                const auto* Entrance = Link ? Seams.FindByPredicate([Link](const auto& Seam)
                    { return Seam.Id == Link->ConnectionId; }) : nullptr;
                if (!Entrance) { return false; }
                const FVector IntoApproach = (Entrance->Threshold - Center).GetSafeNormal2D();
                Challenge.EntranceSign = SpawnOwned<AGirlSaviorMusicalPlatesDisplay>(World, Level, Owned,
                    FTransform(Rotation * FRotator(0, 135, 0).Quaternion(), Entrance->Threshold + IntoApproach * 265.));
                if (!Challenge.EntranceSign.IsValid()) { return false; }
                Challenge.EntranceSign->ShowEntrancePreview(1,false);
                auto* Scenery = PropAnchor(FVector::ZeroVector);
                if (!Scenery) { return false; }
                auto* Presentation = NewObject<UGirlSaviorThreeChestsPresentation>(Scenery, NAME_None, RF_Transient);
                Presentation->RegisterComponent();
                if (!Presentation->Install(Chests, Challenge, Encounter))
                {
                    DropProp(Scenery);
                    UE_LOG(LogTemp, Warning, TEXT("Three Chests scenery unavailable for %s"), *Row.SlotId.ToString());
                }
                else { Challenge.ChestPresentation = Presentation; }
            }
        }
        Challenge.Refresh();
    }
    return true;
}

bool MatchesConnectionStandard(const UGirlSaviorRoomConnectionStandard& Standard, const FGirlSaviorRoomConnectionRules& Rules)
{
    return Standard.FormatId == Rules.FormatId && Standard.GridStepCm == Rules.GridStepCm
        && Standard.ClearWidthCm == Rules.ClearWidthCm && Standard.ClearHeightCm == Rules.ClearHeightCm
        && Standard.LandingDepthCm == Rules.LandingDepthCm && Standard.InsertDepthPerSideCm == Rules.InsertDepthPerSideCm
        && Standard.InsertJambReserveCm == Rules.InsertJambReserveCm && Standard.InsertLintelReserveCm == Rules.InsertLintelReserveCm;
}

bool MatchesProjectedPuzzle(const FGirlSaviorResolvedExpeditionLayout& Layout, const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorResolvedExpeditionPuzzle& Puzzle)
{
    const auto* Room = Layout.Rooms.FindByPredicate([&Puzzle](const auto& Row) { return Row.SlotId == Puzzle.RoomId; });
    const auto* Variant = Catalog.Variants.FindByPredicate([&Puzzle](const auto& Row) { return Row.VariantId == Puzzle.VariantId; });
    if (!Room || Room->VariantId != Puzzle.VariantId || !Variant || Variant->PuzzleRole != Puzzle.Role
        || Variant->PuzzleId != Puzzle.PuzzleId || Variant->FamilyId != Puzzle.FamilyId || Variant->Tier != Puzzle.Tier
        || Variant->PuzzleCacheId != Puzzle.CacheId || Variant->PuzzleDefinition.ToSoftObjectPath() != Puzzle.Definition)
    {
        return false;
    }
    if (Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking)
    {
        return (Plan.Spurs.IsEmpty() || (Plan.ProfileRevision >= 4 && Plan.PrimaryPath.Contains(Puzzle.RoomId)
                && (Plan.AlternatePath.IsEmpty() || Plan.AlternatePath.Contains(Puzzle.RoomId))))
            && Plan.PuzzleGateIds.Num() == 1 && Plan.PuzzleGateIds.Contains(Puzzle.GateConnectionId)
            && Layout.Connections.ContainsByPredicate([&Puzzle](const auto& Connection)
            {
                return Connection.ConnectionId == Puzzle.GateConnectionId
                    && (Connection.First.RoomInstanceId == Puzzle.RoomId || Connection.Second.RoomInstanceId == Puzzle.RoomId);
            });
    }
    return Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Side && Puzzle.GateConnectionId.IsNone()
        && Plan.Spurs.ContainsByPredicate([&Puzzle](const auto& Spur)
            { return !Spur.RoomIds.IsEmpty() && Spur.RoomIds.Last() == Puzzle.RoomId; });
}

bool MatchesRuntimePuzzle(const FGirlSaviorResolvedExpeditionLayout& Layout, const FGirlSaviorRuntimeExpeditionPlan& Plan,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog)
{
    TSet<FName> RoomsWithPuzzles;
    int32 Gates = 0;
    for (const auto& Puzzle : Layout.Puzzles)
    {
        if (RoomsWithPuzzles.Contains(Puzzle.RoomId) || !MatchesProjectedPuzzle(Layout, Plan, Catalog, Puzzle)) { return false; }
        RoomsWithPuzzles.Add(Puzzle.RoomId);
        Gates += int32(Puzzle.Role == EGirlSaviorExpeditionPuzzleRole::Blocking);
    }
    for (const auto& Room : Layout.Rooms)
    {
        const auto* Variant = Catalog.Variants.FindByPredicate([&Room](const auto& Row) { return Row.VariantId == Room.VariantId; });
        if (!Variant || RoomsWithPuzzles.Contains(Room.SlotId) != (Variant->PuzzleRole != EGirlSaviorExpeditionPuzzleRole::None))
        {
            return false;
        }
    }
    return Gates == Plan.PuzzleGateIds.Num();
}
}

FGirlSaviorExpeditionLayoutMaterializer::~FGirlSaviorExpeditionLayoutMaterializer()
{
    Reset();
}

bool FGirlSaviorExpeditionLayoutMaterializer::Begin(const FGirlSaviorExpeditionLayoutRecord& Record,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, FText& OutError)
{
    OutError = FText::GetEmpty();
    if (BoundEncounter.IsValid())
    {
        return Fail(OutError, TEXT("The generated expedition layout was already started."));
    }
    if (!Build(Record, Catalog, Encounter, Route, OutError))
    {
        UE_LOG(LogGirlSaviorLayoutMaterializer, Warning, TEXT("Generated expedition setup failed for run %s, seed %d, route %s."),
            *Record.RunId.ToString(), Record.Layout.Request.Seed,
            *(Record.RuntimePlan ? Record.RuntimePlan->ProfileId : Record.Layout.ShapeId).ToString());
        Reset();
        return false;
    }
    return true;
}

namespace
{
bool ValidateMaterializationRecord(const FGirlSaviorExpeditionLayoutRecord& Record,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FText& OutError)
{
    const auto& Layout = Record.Layout;
    const auto* RuntimePlan = Record.RuntimePlan.Get();
    const auto* RuntimeContent = Record.RuntimeContent.Get();
    if (!RuntimePlan || !RuntimeContent)
    {
        return Fail(OutError, TEXT("The runtime expedition is missing its frozen plan or compatible content."));
    }
    const auto& Planned = RuntimePlan->Layout;
    if (!IsValid(Catalog.Standard) || !MatchesConnectionStandard(*Catalog.Standard, RuntimeContent->ConnectionRules)
        || Record.Catalog != GirlSavior::ExpeditionAssembly::GetCatalogSaveKey(&Catalog)
        || RuntimePlan->Catalog != Record.Catalog || Layout.CatalogRevision != Catalog.Revision
        || RuntimePlan->ArchClass != FSoftClassPath(ATargetPoint::StaticClass())
        || RuntimePlan->GateClass != FSoftClassPath(AGirlSaviorCombatDoor::StaticClass())
        || RuntimePlan->WallCapClass != FSoftClassPath(AStaticMeshActor::StaticClass()))
    {
        return Fail(OutError, TEXT("The frozen runtime expedition catalog, connection standard or seam classes differ from the shell."));
    }
    if (Layout.CatalogRevision != Planned.CatalogRevision || Layout.AlgorithmRevision != Planned.AlgorithmRevision
        || Layout.Request.MissionId != Planned.Request.MissionId || Layout.Request.ObjectiveId != Planned.Request.ObjectiveId
        || Layout.Request.Seed != Planned.Request.Seed || Layout.Request.Budget.Profile != Catalog.Profile
        || Layout.Request.Budget.Profile != Planned.Request.Budget.Profile || !Layout.ShapeId.IsNone()
        || Layout.GridStepCm != Planned.GridStepCm || Layout.PathLength != Planned.PathLength
        || Layout.SecondBranchRoomCount != Planned.SecondBranchRoomCount || Layout.bPocketRequested != Planned.bPocketRequested
        || Layout.bHasPocket != Planned.bHasPocket || Layout.Rooms != Planned.Rooms
        || Layout.Connections != Planned.Connections || Layout.WallCaps != Planned.WallCaps)
    {
        return Fail(OutError, TEXT("The projected layout differs from the frozen runtime expedition."));
    }
    if (!MatchesRuntimePuzzle(Layout, *RuntimePlan, Catalog))
    {
        return Fail(OutError, FString::Printf(TEXT("Projected puzzle %s does not match the selected room content (%d puzzle gates, %d spurs)."),
            !Layout.Puzzles.IsEmpty() ? *Layout.Puzzles[0].PuzzleId.ToString() : TEXT("<none>"),
            RuntimePlan->PuzzleGateIds.Num(), RuntimePlan->Spurs.Num()));
    }
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!GirlSavior::ExpeditionAssembly::ValidateRuntimeExpeditionPlan(*RuntimePlan, *RuntimeContent, Diagnostics))
    {
        return Fail(OutError, FString::Printf(TEXT("Runtime expedition slot %s: %s"),
            *Diagnostics.SubjectId.ToString(), *Diagnostics.Reason));
    }
    if (Record.EntryRoomId != RuntimePlan->PrimaryPath[0] || Record.EntryMarkerId != TEXT("Start.SafePocket")
        || !Layout.Connections.ContainsByPredicate([&Record](const auto& Connection)
        {
            return Connection.ConnectionId == Record.EntryConnectionId
                && (Connection.First == Record.EntryOpening || Connection.Second == Record.EntryOpening);
        }))
    {
        return Fail(OutError, TEXT("The frozen runtime entry does not match the recorded shell marker and passage."));
    }
    return true;
}
}

struct FGirlSaviorExpeditionLayoutMaterializer::FBuildRooms
{
    TMap<FName, AGirlSaviorExpeditionRoomModule*> Modules;
    TMap<FName, const FGirlSaviorResolvedExpeditionRoom*> Placements;
    TMap<FName, int32> ReadinessIndices;
    AGirlSaviorCombatRoom* Start = nullptr;
    AGirlSaviorCombatRoom* Early = nullptr;
    AGirlSaviorCombatRoom* Arena = nullptr;
    AGirlSaviorCombatRoom* Final = nullptr;
    int32 FinalModuleYawQuarterTurns = 0;
    AGirlSaviorCombatRoom* Risk = nullptr;
    AGirlSaviorCombatRoom* FirstLandmark = nullptr;
    AGirlSaviorCombatRoom* SecondLandmark = nullptr;
    AGirlSaviorCombatRoom* WeaponIntroduction = nullptr;
    AGirlSaviorCombatRoom* WeaponRequired = nullptr;
    AGirlSaviorCombatRoom* WeaponFind = nullptr;
    const FGirlSaviorResolvedExpeditionRoom* EarlyPlacement = nullptr;
    const FGirlSaviorResolvedExpeditionRoom* SharedPlacement = nullptr;
    FVector EntryInward = FVector::ZeroVector;
};

struct FGirlSaviorExpeditionLayoutMaterializer::FPendingPassageBuild
{
    FGirlSaviorExpeditionLayoutRecord Record;
    TStrongObjectPtr<UGirlSaviorExpeditionAssemblyCatalog> Catalog;
    TStrongObjectPtr<UStaticMesh> Cube;
    TWeakObjectPtr<AGirlSaviorRoomConnectionLayout> Manifest;
    FBuildRooms LiveRooms;
    double SpawnCenterHeightCm = 0.0;
    double WidestWaveRadiusCm = 0.0;
    int32 NextRoomIndex = 0;
    uint64 LastRegistrationFrame = 0;
};

bool FGirlSaviorExpeditionLayoutMaterializer::ResolvePassageProjection(
    const FGirlSaviorExpeditionLayoutRecord& Record, const UGirlSaviorExpeditionAssemblyCatalog& Catalog, FText& OutError)
{
    if (!PassageSocket)
    {
        return true;
    }

    PassageNavigationBounds = FBox(ForceInit);
    const FTransform& Socket = *PassageSocket;
    const FVector Facing = Socket.GetRotation().GetForwardVector();
    const double SocketYaw = Facing.Rotation().Yaw;
    const double SocketQuarterTurns = FMath::RoundToDouble(SocketYaw / 90.0);
    if (!Socket.IsValid() || !Socket.GetScale3D().Equals(FVector::OneVector)
        || !Socket.GetRotation().GetUpVector().Equals(FVector::UpVector)
        || !Facing.Equals(FRotator(0, SocketQuarterTurns * 90.0, 0).Vector()))
    {
        return Fail(OutError, TEXT("The passage socket requires a rigid horizontal quarter turn."));
    }

    const auto& Layout = Record.Layout;
    const auto FindTemplate = [&Catalog](FName TemplateId)
    {
        return Catalog.Templates.FindByPredicate([TemplateId](const auto& Row) { return Row.TemplateId == TemplateId; });
    };
    const auto* Start = Layout.Rooms.FindByPredicate([&Record](const auto& Room) { return Room.SlotId == Record.EntryRoomId; });
    const auto* StartTemplate = Start ? FindTemplate(Start->TemplateId) : nullptr;
    UClass* StartClass = StartTemplate ? StartTemplate->ModuleClass.LoadSynchronous() : nullptr;
    const auto* StartModule = StartClass ? StartClass->GetDefaultObject<AGirlSaviorExpeditionRoomModule>() : nullptr;
    FGirlSaviorRoomOpeningGeometry InteriorOpening;
    if (!Start || !StartModule || Start->RoleId != StartRole || Start->ActiveOpeningIds.Num() != 1
        || Start->ActiveOpeningIds[0] != Record.EntryOpening.OpeningId
        || !ResolveOpening(*Start, *StartModule, Record.EntryOpening.OpeningId, *Catalog.Standard, InteriorOpening))
    {
        return Fail(OutError, TEXT("The passage start room requires one interior connection."));
    }

    const FVector Inward = ToWorld(InteriorOpening.Normal, 1.0);
    const FVector StartCenter = ToWorld(Start->GridCenter, Layout.GridStepCm);
    const FIntPoint StartFootprint = GirlSavior::RoomConnection::RotateFootprint(
        StartTemplate->FootprintInGridSteps, Start->YawQuarterTurns);
    const double StartHalfDepthCm = (InteriorOpening.Normal.X ? StartFootprint.X : StartFootprint.Y) * Layout.GridStepCm / 2.0;
    const FVector LocalSocket = StartCenter - Inward * StartHalfDepthCm;
    const FQuat Rotation = FRotator(0, SocketQuarterTurns * 90.0 - Inward.Rotation().Yaw, 0).Quaternion();
    RouteToWorld = FTransform(Rotation, Socket.GetLocation() - Rotation.RotateVector(LocalSocket));

    // The retained Camp and corridor share this reserved horizontal envelope.
    const FBox2D RetainedBounds(FVector2D(-8200., -1045.), FVector2D(0., 600.));
    const FTransform RouteToSocket = RouteToWorld.GetRelativeTransform(Socket);
    constexpr double BoundaryToleranceCm = 0.01;
    for (const auto& Placement : Layout.Rooms)
    {
        const auto* Template = FindTemplate(Placement.TemplateId);
        if (!Template)
        {
            return Fail(OutError, TEXT("A projected room has no catalog footprint."));
        }

        const FIntPoint Footprint = GirlSavior::RoomConnection::RotateFootprint(Template->FootprintInGridSteps, Placement.YawQuarterTurns);
        const FVector HalfExtent(Footprint.X * Layout.GridStepCm / 2.0, Footprint.Y * Layout.GridStepCm / 2.0, 0.0);
        const FVector Center = ToWorld(Placement.GridCenter, Layout.GridStepCm);
        const FBox Bounds = FBox(Center - HalfExtent, Center + HalfExtent).TransformBy(RouteToWorld);
        PassageNavigationBounds += Bounds;
        const FBox Local = FBox(Center - HalfExtent, Center + HalfExtent).TransformBy(RouteToSocket);
        const bool bOverlapsRetained = Local.Min.X < RetainedBounds.Max.X - BoundaryToleranceCm
            && Local.Max.X > RetainedBounds.Min.X + BoundaryToleranceCm
            && Local.Min.Y < RetainedBounds.Max.Y - BoundaryToleranceCm
            && Local.Max.Y > RetainedBounds.Min.Y + BoundaryToleranceCm;
        const bool bIntersectsHome = RetainedCampBounds.bIsValid
            && RetainedCampBounds.Intersect(FBox2D(FVector2D(Bounds.Min), FVector2D(Bounds.Max)));
        if (bOverlapsRetained || bIntersectsHome || Bounds.Min.GetAbsMax() >= HALF_WORLD_MAX || Bounds.Max.GetAbsMax() >= HALF_WORLD_MAX)
        {
            return Fail(OutError, FString::Printf(TEXT("Projected room %s does not fit the passage envelope."),
                *Placement.SlotId.ToString()));
        }
    }
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::Build(const FGirlSaviorExpeditionLayoutRecord& Record,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, FText& OutError)
{
    const auto& Layout = Record.Layout;
    if (!ValidateMaterializationRecord(Record, Catalog, OutError))
    {
        return false;
    }
    if (!ResolvePassageProjection(Record, Catalog, OutError))
    {
        return false;
    }
    UWorld* World = Encounter.GetWorld();
    ULevel* Level = Encounter.GetLevel();
    const bool bGathering = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    bWeaponSearch = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::WeaponSearch;
    bHunt = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::Hunt;
    bReconnaissance = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::Reconnaissance;
    const bool bFiniteLayout = Catalog.bUseFiniteEncounters;
    if (!World || !Level || Route.GetLevel() != Level || Encounter.ExpeditionRoute != &Route
        || Route.MissionId != Layout.Request.MissionId || !Encounter.Rooms.IsEmpty() || Encounter.bWavesEnabled
        || Route.FixedPuzzle || Route.FixedSidePuzzle || Route.SidePuzzleEntrancePreview
        || Route.GeneratedRoomLayout || Route.GeneratedObjectiveGate || Route.GeneratedPuzzleGate
        || (bGathering && (Route.FixedResourceGatheringRoute.Layout || !Encounter.PlacedEnemies.IsEmpty()))
        || (bWeaponSearch && (Route.RescuePortal || Encounter.PlacedEnemies.Num() != 4))
        || (bHunt && (Route.RescuePortal || Route.Campfire || Route.WeaponPickup
            || Route.ActiveRescueWaveProfile || !Route.CheckpointLandmarks.IsEmpty()
            || Encounter.PlacedEnemies.Num() != 1 || Encounter.PlacedEnemies[0] != Route.MarkedHuntTarget))
        || (bReconnaissance && (Route.RescuePortal || Route.Campfire || Route.WeaponPickup
            || Route.ActiveRescueWaveProfile || Route.FixedReconnaissanceRoute.Layout
            || !Encounter.PlacedEnemies.IsEmpty() || !Route.LootCaches.IsEmpty()))
        || ((!bWeaponSearch || bFiniteLayout) && !IsValid(Encounter.WaveSettings))
        || !IsValid(Encounter.FirstRoomVolume) || !IsValid(Encounter.ExitVolume))
    {
        return Fail(OutError, TEXT("Invalid generated expedition shell bindings."));
    }
    auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    auto* Recast = Navigation
        ? Cast<ARecastNavMesh>(Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate)) : nullptr;
    if (!Recast || Recast->GetRuntimeGenerationMode() != ERuntimeGenerationType::Dynamic)
    {
        return Fail(OutError, TEXT("The generated shell requires dynamic Recast navigation."));
    }
    if (PassageSocket)
    {
        // Each live return aligns Camp to a different world-space exit. Only move
        // the navigation envelope, never the occupied floor, pawn or saved plan.
        ANavMeshBoundsVolume* Volume = nullptr;
        for (TActorIterator<ANavMeshBoundsVolume> It(World); It; ++It)
        {
            if (It->GetLevel() != World->PersistentLevel) continue;
            if (Volume) return Fail(OutError, TEXT("More than one persistent navigation volume."));
            Volume = *It;
        }
        if (!Volume || !Volume->GetRootComponent() || !PassageNavigationBounds.IsValid)
            return Fail(OutError, TEXT("Missing persistent passage navigation volume."));
        if (RetainedCampBounds.bIsValid)
        {
            PassageNavigationBounds += FVector(RetainedCampBounds.Min, 0.);
            PassageNavigationBounds += FVector(RetainedCampBounds.Max, 0.);
        }
        PassageNavigationBounds = PassageNavigationBounds.ExpandBy(FVector(300., 300., 0.));
        const FBox Existing = Volume->GetComponentsBoundingBox(true);
        if (!Existing.IsInsideOrOn(PassageNavigationBounds))
        {
            FVector Shift = PassageNavigationBounds.GetCenter() - Existing.GetCenter();
            Shift.Z = 0.;
            if (!Existing.ShiftBy(Shift).IsInsideOrOn(PassageNavigationBounds))
                return Fail(OutError, TEXT("Projected rooms exceed the supported navigation span."));
            Volume->GetRootComponent()->SetMobility(EComponentMobility::Movable);
            if (!Volume->SetActorLocation(Volume->GetActorLocation() + Shift, false, nullptr, ETeleportType::TeleportPhysics)
                || !Volume->GetComponentsBoundingBox(true).IsInsideOrOn(PassageNavigationBounds))
                return Fail(OutError, TEXT("Unable to align passage navigation bounds."));
            if (auto* Transition = World->GetSubsystem<UGirlSaviorExpeditionTransitionSubsystem>())
                Transition->BeginNavigationWindowUpdate(*Recast);
            Navigation->OnNavigationBoundsUpdated(Volume);
            UE_LOG(LogTemp, Display, TEXT("Passage navigation recentered delta=%s rooms=%s"),
                *Shift.ToCompactString(), *PassageNavigationBounds.ToString());
        }
    }
    double TallestWaveHalfHeightCm = 0.0;
    double WidestWaveRadiusCm = 0.0;
    if (!bWeaponSearch || bFiniteLayout)
    {
        for (const EGirlSaviorEnemyRole Role : WaveRoles)
        {
            const auto* Defaults = Encounter.GetEnemyDefaults(Role);
            if (!Defaults || !Defaults->Definition || !Defaults->Definition->IsValidForSpawn())
            {
                return Fail(OutError, FString::Printf(TEXT("Generated wave has no valid enemy class for role %d."), int32(Role)));
            }
            TallestWaveHalfHeightCm = FMath::Max(TallestWaveHalfHeightCm, double(Defaults->Definition->CapsuleHalfHeight));
            WidestWaveRadiusCm = FMath::Max(WidestWaveRadiusCm, double(Defaults->Definition->CapsuleRadius));
        }
    }
    const double SpawnCenterHeightCm = TallestWaveHalfHeightCm + WaveSpawnFloorGapCm;

    BoundEncounter = &Encounter;
    BoundRoute = &Route;
    Route.PassageRoot = RouteToWorld;
    OriginalActiveRescueProfile = Route.ActiveRescueWaveProfile.Get();
    if (bReconnaissance)
    {
        const auto& Binding = Route.FixedReconnaissanceRoute;
        OriginalReconnaissanceLayout = Binding.Layout.Get();
        OriginalReconnaissanceEarlyRoomId = Binding.EarlyHubRoomId;
        OriginalReconnaissanceFirstRoomId = Binding.FirstLandmarkRoomId;
        OriginalReconnaissanceSecondRoomId = Binding.SecondLandmarkRoomId;
        OriginalReconnaissanceGateId = Binding.FinalGateConnectionId;
        OriginalReconnaissanceCheckpointLandmarks = Route.CheckpointLandmarks;
    }
    OriginalFirstRoomVolumeTransform = Encounter.FirstRoomVolume->GetRelativeTransform();
    OriginalExitVolumeTransform = Encounter.ExitVolume->GetRelativeTransform();
    OriginalExitVolumeExtent = Encounter.ExitVolume->GetUnscaledBoxExtent();
    auto* Manifest = SpawnOwned<AGirlSaviorRoomConnectionLayout>(*World, *Level, SpawnedActors, FTransform(RouteToWorld.GetLocation()));
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Manifest || !Cube)
    {
        return Fail(OutError, TEXT("Unable to create the live layout manifest or load the graybox mesh."));
    }
    Manifest->Standard = Catalog.Standard;

    if (PassageSocket)
    {
        PendingPassageBuild = MakeShared<FPendingPassageBuild>();
        PendingPassageBuild->Record = Record;
        PendingPassageBuild->Catalog.Reset(const_cast<UGirlSaviorExpeditionAssemblyCatalog*>(&Catalog));
        PendingPassageBuild->Cube.Reset(Cube);
        PendingPassageBuild->Manifest = Manifest;
        PendingPassageBuild->SpawnCenterHeightCm = SpawnCenterHeightCm;
        PendingPassageBuild->WidestWaveRadiusCm = WidestWaveRadiusCm;
        PendingPassageBuild->LastRegistrationFrame = GFrameCounter;
        return true;
    }

    FBuildRooms LiveRooms;
    return SpawnLayoutRooms(Record, Catalog, Encounter, Route, *Manifest, *Cube,
            SpawnCenterHeightCm, WidestWaveRadiusCm, 0, Layout.Rooms.Num(), LiveRooms, OutError)
        && FinishBuild(Record, Catalog, Encounter, Route, Manifest, Cube, LiveRooms, OutError);
}

bool FGirlSaviorExpeditionLayoutMaterializer::FinishBuild(const FGirlSaviorExpeditionLayoutRecord& Record,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, AGirlSaviorRoomConnectionLayout* Manifest, UStaticMesh* Cube,
    FBuildRooms& LiveRooms, FText& OutError)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(GS61_RegisterRoute);
    const auto& Layout = Record.Layout;
    const auto& RuntimePlan = *Record.RuntimePlan;
    const auto& Standard = *Catalog.Standard;
    const bool bGathering = Catalog.Profile == EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    const bool bFiniteLayout = Catalog.bUseFiniteEncounters;
    AGirlSaviorCombatDoor* FinalGate = nullptr;
    AGirlSaviorCombatDoor* PuzzleGate = nullptr;
    if (!SpawnLayoutSeamActors(Layout, *Manifest, *Cube, LiveRooms, FinalGate, PuzzleGate, OutError))
    {
        return false;
    }

    const TArray<FString> LiveErrors = Manifest->GetLayoutValidationErrors();
    const bool bEntryFacesForward = LiveRooms.EntryInward.Equals(RouteToWorld.TransformVectorNoScale(FVector::ForwardVector));
    if (!LiveErrors.IsEmpty() || !LiveRooms.Start || !LiveRooms.Early || !LiveRooms.Final || !FinalGate
        || (bWeaponSearch && (!LiveRooms.WeaponIntroduction || !LiveRooms.WeaponRequired || !LiveRooms.WeaponFind || !bEntryFacesForward))
        || (bGathering && (!LiveRooms.SharedPlacement || !bEntryFacesForward))
        || (bHunt && (!LiveRooms.Arena || !bEntryFacesForward))
        || (bReconnaissance && (!LiveRooms.FirstLandmark || !LiveRooms.SecondLandmark || !bEntryFacesForward
            || LiveRooms.Early->bAllowsReinforcements || LiveRooms.Final->bAllowsReinforcements))
        || (!bWeaponSearch && !bGathering && !bHunt && !bReconnaissance && (!LiveRooms.Arena || !LiveRooms.Risk)))
    {
        return Fail(OutError, FString::Printf(TEXT("Invalid generated expedition manifest: %s"), *FString::Join(LiveErrors, TEXT("; "))));
    }
    const bool bSmallEarlyReturnRoom = IsSmallReturnRoom(*LiveRooms.Early);
    const bool bSmallFinalReturnRoom = IsSmallReturnRoom(*LiveRooms.Final);
    bHasSmallReturnRooms = bSmallEarlyReturnRoom || bSmallFinalReturnRoom;
    if ((bSmallEarlyReturnRoom && LiveRooms.Early->bAllowsReinforcements)
        || (bSmallFinalReturnRoom && LiveRooms.Final->bAllowsReinforcements))
    {
        return Fail(OutError, TEXT("A small return room must be quiet."));
    }
    RecordUnlinkedRoomContacts(Standard.LandingDepthCm);
    if (Route.Campfire && bSmallEarlyReturnRoom)
    {
        const int32 EarlyIndex = RuntimePlan.PrimaryPath.IndexOfByKey(LiveRooms.Early->RoomId);
        for (const int32 CandidateIndex : {EarlyIndex - 1, EarlyIndex + 1})
        {
            if (EarlyIndex == INDEX_NONE || !RuntimePlan.PrimaryPath.IsValidIndex(CandidateIndex))
            {
                continue;
            }
            const FName CandidateId = RuntimePlan.PrimaryPath[CandidateIndex];
            const auto* CandidatePlacement = LiveRooms.Placements.FindRef(CandidateId);
            const auto* CandidateLink = LiveRooms.Early->Neighbors.FindByPredicate([CandidateId](const FGirlSaviorRoomLink& Link)
            {
                return Link.Room && Link.Room->RoomId == CandidateId && !Link.Door;
            });
            if (CandidatePlacement && CandidatePlacement->RoleId == QuietPassageRole && CandidateLink
                && !CandidateLink->Room->bAllowsReinforcements)
            {
                const FVector Extent = CandidateLink->Room->Volume->GetUnscaledBoxExtent();
                if (Extent.X >= MediumRoomHalfWidthCm - RoomTriggerInsetCm
                    && Extent.Y >= MediumRoomHalfWidthCm - RoomTriggerInsetCm)
                {
                    SmallExitHearthRoom = CandidateLink->Room.Get();
                    break;
                }
            }
        }
        if (!SmallExitHearthRoom.IsValid())
        {
            return Fail(OutError, TEXT("The small early return room has no adjoining quiet passage for its hearth."));
        }
    }

    if (bWeaponSearch || bHunt || bReconnaissance)
    {
        const bool bPlaced = bReconnaissance
            ? PlaceReconnaissancePayloads(Encounter, Route, *LiveRooms.Start, *LiveRooms.Early,
                *LiveRooms.FirstLandmark, *LiveRooms.SecondLandmark, *LiveRooms.Final, OutError)
            : bHunt
            ? PlaceHuntPayloads(Encounter, Route, *LiveRooms.Start, *LiveRooms.Early, *LiveRooms.Arena, *LiveRooms.Final, OutError)
            : PlaceWeaponSearchPayloads(Encounter, Route, *LiveRooms.Start, *LiveRooms.WeaponIntroduction,
                *LiveRooms.Early, *LiveRooms.WeaponRequired, *LiveRooms.WeaponFind, *LiveRooms.Final, OutError);
        if (!bPlaced)
        {
            return false;
        }
    }
    else if (!bGathering && !PlaceRescuePayloads(Encounter, Route, *LiveRooms.Start, *LiveRooms.Early,
        *LiveRooms.Arena, *LiveRooms.Final, *LiveRooms.Risk, LiveRooms.FinalModuleYawQuarterTurns, OutError))
    {
        return false;
    }
    if (RuntimePlan.ProfileRevision >= 4 && !SpawnRuntimeCampfires(Layout, Route, LiveRooms, OutError))
    {
        return false;
    }
    Route.GeneratedPuzzleGate = PuzzleGate;
    const auto PlacePuzzles = [&]()
    {
        for (const auto& Puzzle : Layout.Puzzles)
        {
            if (!PlacePuzzle(Layout, Puzzle, Catalog, *LiveRooms.Modules.FindChecked(Puzzle.RoomId), Route, OutError))
            {
                return false;
            }
        }
        return true;
    };
    if (!bGathering && !PlacePuzzles()) { return false; }
    if (bWeaponSearch || bHunt || bReconnaissance)
    {
        if (bWeaponSearch && !SpawnWeaponPassageSupplyCache(RuntimePlan, Route, LiveRooms, OutError))
        {
            return false;
        }
        RegisterEncounterRooms(Encounter, *Manifest, *LiveRooms.Start, LiveRooms.EntryInward);
        Route.GeneratedRoomLayout = Manifest;
        Route.GeneratedObjectiveGate = FinalGate;
        Encounter.bWavesEnabled = bHunt || bReconnaissance || bFiniteLayout;
        if (bReconnaissance)
        {
            const FName FinalGateId = RuntimePlan.Milestones.FinalGateId;
            const auto* FinalConnection = Layout.Connections.FindByPredicate([FinalGateId](const auto& Connection)
            {
                return Connection.InsertKind == EGirlSaviorRoomInsert::Gate
                    && Connection.GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective
                    && Connection.ConnectionId == FinalGateId;
            });
            if (!FinalConnection)
            {
                return Fail(OutError, TEXT("Generated Reconnaissance is missing its identified final objective gate."));
            }
            auto& Binding = Route.FixedReconnaissanceRoute;
            Binding.Layout = Manifest;
            Binding.EarlyHubRoomId = LiveRooms.Early->RoomId;
            Binding.FirstLandmarkRoomId = LiveRooms.FirstLandmark->RoomId;
            Binding.SecondLandmarkRoomId = LiveRooms.SecondLandmark->RoomId;
            Binding.FinalGateConnectionId = FinalConnection->ConnectionId;
        }
        return PlaceTableChallenges(Route, Encounter, Layout, SpawnedActors, Seams, RouteToWorld);
    }
    AGirlSaviorExpeditionRoomModule* Fork = nullptr;
    AGirlSaviorExpeditionRoomModule* Merge = nullptr;
    const auto ResolveNavigationJunction = [&LiveRooms, bGathering](FName RoomId, FName PrimaryNeighbor, FName AlternateNeighbor)
    {
        FGirlSaviorNavigationJunction Junction;
        Junction.RoomId = RoomId;
        if (bGathering)
        {
            // Gathering assigns risk to the alternate path even where its nearest room is a quiet connector.
            Junction.QuietNeighborId = PrimaryNeighbor;
            Junction.RiskNeighborId = AlternateNeighbor;
            return Junction;
        }
        for (const FName Neighbor : {PrimaryNeighbor, AlternateNeighbor})
        {
            if (const auto* Placement = LiveRooms.Placements.FindRef(Neighbor))
            {
                (Placement->bRiskBranch ? Junction.RiskNeighborId : Junction.QuietNeighborId) = Neighbor;
            }
        }
        return Junction;
    };
    {
        const auto& Primary = RuntimePlan.PrimaryPath;
        const auto& Alternate = RuntimePlan.AlternatePath;
        const int32 SharedLimit = FMath::Min(Primary.Num(), Alternate.Num());
        int32 SharedPrefix = 0;
        while (SharedPrefix < SharedLimit && Primary[SharedPrefix] == Alternate[SharedPrefix])
        {
            ++SharedPrefix;
        }
        int32 SharedSuffix = 0;
        while (SharedPrefix + SharedSuffix < SharedLimit
            && Primary[Primary.Num() - 1 - SharedSuffix] == Alternate[Alternate.Num() - 1 - SharedSuffix])
        {
            ++SharedSuffix;
        }
        if (SharedPrefix > 0 && SharedSuffix > 0 && SharedPrefix + SharedSuffix < SharedLimit)
        {
            const FName ForkId = Primary[SharedPrefix - 1];
            const int32 PrimaryMergeIndex = Primary.Num() - SharedSuffix;
            const int32 AlternateMergeIndex = Alternate.Num() - SharedSuffix;
            const FName MergeId = Primary[PrimaryMergeIndex];
            Fork = LiveRooms.Modules.FindRef(ForkId);
            Merge = LiveRooms.Modules.FindRef(MergeId);
            Route.GeneratedNavigationFork = ResolveNavigationJunction(ForkId, Primary[SharedPrefix], Alternate[SharedPrefix]);
            Route.GeneratedNavigationMerge = ResolveNavigationJunction(MergeId,
                Primary[PrimaryMergeIndex - 1], Alternate[AlternateMergeIndex - 1]);
        }
    }
    if (!Fork || !Merge)
    {
        return Fail(OutError, TEXT("Generated branch cues have no fork or merge room."));
    }
    if (bGathering)
    {
        const auto* FinalConnection = Layout.Connections.FindByPredicate([](const auto& Connection)
        {
            return Connection.GatePurpose == EGirlSaviorExpeditionGatePurpose::Objective
                && Connection.InsertKind == EGirlSaviorRoomInsert::Gate;
        });
        const auto* Shared = LiveRooms.Modules.FindChecked(LiveRooms.SharedPlacement->SlotId)->CombatRoom.Get();
        if (!FinalConnection || LiveRooms.EarlyPlacement->ObjectiveId.IsNone() || LiveRooms.SharedPlacement->ObjectiveId.IsNone()
            || Route.GeneratedNavigationFork.QuietNeighborId.IsNone() || Route.GeneratedNavigationFork.RiskNeighborId.IsNone()
            || Route.GeneratedNavigationMerge.QuietNeighborId.IsNone() || Route.GeneratedNavigationMerge.RiskNeighborId.IsNone())
        {
            return Fail(OutError, TEXT("Generated Gathering must have both marked caches, both branches and one objective gate."));
        }
        if (!PlaceGatheringPayloads(Encounter, Route, *LiveRooms.Start, *LiveRooms.Early, *Shared, *LiveRooms.Final,
            LiveRooms.EarlyPlacement->ObjectiveId, LiveRooms.SharedPlacement->ObjectiveId, OutError))
        {
            return false;
        }
        if (!PlacePuzzles())
        {
            return false;
        }
        auto& Binding = Route.FixedResourceGatheringRoute;
        Binding.Layout = Manifest;
        Binding.EntryRoomId = LiveRooms.Start->RoomId;
        Binding.EarlyHubRoomId = LiveRooms.Early->RoomId;
        Binding.ForkRoomId = Fork->RoomInstanceId;
        Binding.QuietBranchRoomId = Route.GeneratedNavigationFork.QuietNeighborId;
        Binding.RiskBranchRoomId = Route.GeneratedNavigationFork.RiskNeighborId;
        Binding.MergeRoomId = Merge->RoomInstanceId;
        Binding.SharedCacheRoomId = Shared->RoomId;
        Binding.FinalRoomId = LiveRooms.Final->RoomId;
        Binding.FinalGateConnectionId = FinalConnection->ConnectionId;
    }
    if (!PlaceTableChallenges(Route, Encounter, Layout, SpawnedActors, Seams, RouteToWorld))
    {
        return Fail(OutError, TEXT("Failed to place the side challenge."));
    }
    if (!MoveBranchCues(Route, *Fork, *Merge, LiveRooms, bGathering, OutError))
    {
        return false;
    }
    RegisterEncounterRooms(Encounter, *Manifest, *LiveRooms.Start, LiveRooms.EntryInward);
    Encounter.bWavesEnabled = true;
    Route.GeneratedRoomLayout = Manifest;
    Route.GeneratedObjectiveGate = FinalGate;
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::SpawnLayoutRooms(const FGirlSaviorExpeditionLayoutRecord& Record,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, AGirlSaviorRoomConnectionLayout& Manifest, UStaticMesh& Cube,
    double SpawnCenterHeightCm, double WidestWaveRadiusCm, int32 FirstRoomIndex, int32 EndRoomIndex,
    FBuildRooms& LiveRooms, FText& OutError)
{
    const auto& Layout = Record.Layout;
    const auto& RuntimePlan = *Record.RuntimePlan;
    const auto& Standard = *Catalog.Standard;
    UWorld* World = Encounter.GetWorld();
    ULevel* Level = Encounter.GetLevel();

    TMap<FName, const FGirlSaviorExpeditionAssemblyTemplate*> TemplatesById;
    TemplatesById.Reserve(Catalog.Templates.Num());
    for (const auto& Template : Catalog.Templates)
    {
        TemplatesById.FindOrAdd(Template.TemplateId, &Template);
    }
    TMap<FName, const FGirlSaviorRuntimeExpeditionRoomBinding*> RoomBindingsById;
    RoomBindingsById.Reserve(RuntimePlan.RoomBindings.Num());
    for (const auto& Binding : RuntimePlan.RoomBindings)
    {
        RoomBindingsById.FindOrAdd(Binding.RoomId, &Binding);
    }

    for (int32 RoomIndex = FirstRoomIndex; RoomIndex < EndRoomIndex; ++RoomIndex)
    {
        const auto& Placement = Layout.Rooms[RoomIndex];
        const auto* Template = TemplatesById.FindRef(Placement.TemplateId);
        const auto* RuntimeBinding = RoomBindingsById.FindRef(Placement.SlotId);
        if (!RuntimeBinding || !Template || RuntimeBinding->ModuleClass.GetAssetPath()
            != Template->ModuleClass.ToSoftObjectPath().GetAssetPath())
        {
            return Fail(OutError, FString::Printf(TEXT("Frozen module class differs from the catalog for %s."), *Placement.SlotId.ToString()));
        }
        UClass* ModuleClass = Template->ModuleClass.LoadSynchronous();
        if (!ModuleClass || ModuleClass == AGirlSaviorExpeditionRoomModule::StaticClass()
            || RuntimeBinding->ModuleClass != FSoftClassPath(ModuleClass))
        {
            return Fail(OutError, FString::Printf(TEXT("Missing physical module %s for %s."),
                *Placement.TemplateId.ToString(), *Placement.SlotId.ToString()));
        }
        const FVector Center = ToWorld(Placement.GridCenter, Layout.GridStepCm);
        const FTransform RoomTransform = FTransform(Center) * RouteToWorld;
        const FTransform ModuleTransform = FTransform(FRotator(0.0, Placement.YawQuarterTurns * 90.0, 0.0), Center) * RouteToWorld;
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
        Combat->Volume->SetBoxExtent(FVector(RoomHalfExtent.X - RoomTriggerInsetCm, RoomHalfExtent.Y - RoomTriggerInsetCm, 320.0));
        Camera->MembershipBox->SetBoxExtent(FVector(RoomHalfExtent.X - 1.0, RoomHalfExtent.Y - 1.0, 360.0));
        Combat->bAllowsReinforcements = !Placement.WaveProfile.IsNull();
        Combat->FiniteEncounterRoles = Placement.FiniteEncounterRoles;
        Combat->bAllowsFinitePursuerPair = Placement.RoleId == TEXT("RollingBoulder");
        if (!Combat->FiniteEncounterRoles.IsEmpty())
        {
            const auto* Variant = Catalog.Variants.FindByPredicate([&Placement](const auto& Row) { return Row.VariantId == Placement.VariantId; });
            if (!Variant)
            {
                return Fail(OutError, FString::Printf(TEXT("Missing finite encounter variant for %s."), *Placement.SlotId.ToString()));
            }
            Combat->GeneratedFiniteRoomCapacity = Variant->RoomCapacity;
        }
        if (Combat->bAllowsReinforcements)
        {
            const auto* Source = Cast<UGirlSaviorWaveProfile>(Placement.WaveProfile.TryLoad());
            if (!Source)
            {
                return Fail(OutError, FString::Printf(TEXT("Missing selected wave profile for %s."), *Placement.SlotId.ToString()));
            }
            auto* RuntimeProfile = DuplicateObject<UGirlSaviorWaveProfile>(Source, Combat);
            RuntimeProfile->SetFlags(RF_Transient);
            if (Combat->bAllowsFinitePursuerPair && !Combat->FiniteEncounterRoles.IsEmpty())
            {
                RuntimeProfile->Recipes.Reset();
                RuntimeProfile->Recipes.AddDefaulted_GetRef().Roles = Combat->FiniteEncounterRoles;
            }
            const auto& Wave = Placement.WaveSettings;
            RuntimeProfile->TargetCount = Wave.TargetCount;
            RuntimeProfile->RefillThreshold = Wave.RefillThreshold;
            RuntimeProfile->Interval = static_cast<float>(Wave.IntervalSeconds);
            Combat->GeneratedMaximumGroupSize = Wave.MaximumGroupSize;
            Combat->GeneratedEnemyHealthScale = Wave.EnemyHealthScale;
            Combat->GeneratedEnemyDamageScale = Wave.EnemyDamageScale;
            Combat->Profile = RuntimeProfile;
            const double FiniteSlotSpacingCm = FMath::Max(130.0, WidestWaveRadiusCm * 2.0 + 20.0);
            Combat->Entrances = MakeEntrances(*Module, Placement, RoomHalfExtent, SpawnCenterHeightCm, FiniteSlotSpacingCm);
            const bool bFinite = !Combat->FiniteEncounterRoles.IsEmpty();
            if (Combat->Entrances.IsEmpty()
                || !RuntimeProfile->IsConfigurationValid(bFinite ? nullptr : Encounter.WaveSettings.Get()))
            {
                return Fail(OutError, FString::Printf(TEXT("Invalid runtime wave profile for %s."), *Placement.SlotId.ToString()));
            }
        }
        Combat->FinishSpawning(RoomTransform);
        if (PassageSocket)
        {
            // The canonical placement was already checked against template-local allowed turns.
            Module->AllowedYawQuarterTurns.AddUnique((FMath::RoundToInt(ModuleTransform.Rotator().Yaw / 90.0) + 4) % 4);
        }
        Module->RoomInstanceId = Placement.SlotId;
        Module->CombatRoom = Combat;
        Module->FinishSpawning(ModuleTransform);
        TInlineComponentArray<UStaticMeshComponent*> Meshes(Module);
        auto* Slab = Meshes.FindByPredicate([](const auto* Mesh) { return Mesh->GetFName() == TEXT("Floor"); });
        if (!Slab)
        {
            return Fail(OutError, FString::Printf(TEXT("Missing floor in module %s."), *Placement.SlotId.ToString()));
        }
        if (Placement.RoleId == TEXT("BetrayingFloor"))
        {
            if (Route.RuntimeFloor.IsValid()) { return Fail(OutError, TEXT("Duplicate trap floor.")); }
            (*Slab)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            (*Slab)->SetVisibility(false);
            FGirlSaviorFloorLayout FloorLayout;
            if (RoomHalfExtent.X != RoomHalfExtent.Y || !GirlSavior::ExpeditionAssembly::TryResolveFloorLayout(
                Layout, Placement, RoomHalfExtent.X * 2, true, FloorLayout))
            {
                return Fail(OutError, TEXT("Unqualified floor openings or roster."));
            }
            const auto Frame = FloorLayout.FloorToRoom * RoomTransform;
            auto* Floor = SpawnOwned<AGirlSaviorBetrayingFloor>(*World, *Level, SpawnedActors, Frame);
            FGirlSaviorRuntimeCheckpointSideContent State;
            State.RoomId = Placement.SlotId;
            State.SourceId = FGirlSaviorSideChallenge::Source(State.RoomId);
            State.FamilyId = Placement.RoleId;
            State.VariantId = Placement.VariantId;
            State.Definition = FGirlSaviorSideChallenge::Definition(State.FamilyId);
            if (Placement.VariantId.ToString().EndsWith(TEXT(".Trial")))
            {
                State.RewardCacheId = FGirlSaviorSideChallenge::Cache(State.RoomId);
            }
            const int32 Seed = HashCombineFast(Layout.Request.Seed, FCrc::StrCrc32(*State.RoomId.ToString()));
            const FVector LocalCenter = Frame.InverseTransformPosition(RoomTransform.GetLocation());
            if (!Floor || !Floor->TryInitialize(State, RoomHalfExtent * 2, Seed, FVector2D(LocalCenter)))
            {
                return Fail(OutError, TEXT("Unable to install the collapsible floor."));
            }
            if (!Module->TryConfigureStoneFloor(**Slab, Placement, Standard, Layout.Request.Seed))
            {
                return Fail(OutError, TEXT("Missing room floor shader inputs."));
            }
            Floor->BindRoomFloor(**Slab);
            Route.RuntimeFloor = Floor;
        }
        else if (!Module->TryConfigureStoneFloor(**Slab, Placement, Standard, Layout.Request.Seed))
        {
            return Fail(OutError, FString::Printf(TEXT("Cannot resolve floor openings in %s."), *Placement.SlotId.ToString()));
        }
        const auto InstallSurfaceTrap = [&]<typename TrapType>(TWeakObjectPtr<TrapType>& RuntimeTrap, auto ResolveLayout)
        {
            FGirlSaviorSlimeLayout Fit;
            if (RuntimeTrap.IsValid() || RoomHalfExtent.X != RoomHalfExtent.Y
                || !ResolveLayout(Layout, Placement, RoomHalfExtent.X * 2, Fit))
            {
                return Fail(OutError, TEXT("Unqualified surface trap openings or roster."));
            }
            auto* Trap = SpawnOwned<TrapType>(*World, *Level, SpawnedActors, Fit.SlimeToRoom * RoomTransform);
            FGirlSaviorRuntimeCheckpointSideContent State;
            State.RoomId = Placement.SlotId;
            State.SourceId = FGirlSaviorSideChallenge::Source(State.RoomId);
            State.FamilyId = Placement.RoleId;
            State.VariantId = Placement.VariantId;
            State.Definition = FGirlSaviorSideChallenge::Definition(State.FamilyId);
            if (Placement.VariantId.ToString().EndsWith(TEXT(".Trial")))
            {
                State.RewardCacheId = FGirlSaviorSideChallenge::Cache(State.RoomId);
            }
            const int32 Seed = HashCombineFast(Layout.Request.Seed, FCrc::StrCrc32(*State.RoomId.ToString()));
            if (!Trap || !Trap->TryInitialize(State, Seed))
            {
                return Fail(OutError, TEXT("Cannot install surface trap."));
            }
            RuntimeTrap = Trap;
            return true;
        };
        if ((Placement.RoleId == TEXT("StickySlime")
                && !InstallSurfaceTrap(Route.RuntimeSlime, GirlSavior::ExpeditionAssembly::TryResolveSlimeLayout))
            || (Placement.RoleId == TEXT("SlipperyFloor")
                && !InstallSurfaceTrap(Route.RuntimeSlipperyFloor,
                    GirlSavior::ExpeditionAssembly::TryResolveSlipperyFloorLayout))
            || (Placement.RoleId == TEXT("DuckCurse")
                && !InstallSurfaceTrap(Route.RuntimeDuckCurse, GirlSavior::ExpeditionAssembly::TryResolveDuckCurseLayout))
            || (Placement.RoleId == TEXT("RollingBoulder")
                && !InstallSurfaceTrap(Route.RuntimeRollingBoulder, GirlSavior::ExpeditionAssembly::TryResolveRollingBoulderLayout)))
        {
            return false;
        }
        if (Placement.RoleId == TEXT("RollingBoulder"))
        {
            auto* Boulder = Route.RuntimeRollingBoulder.Get();
            Boulder->BindEncounter(Route);
            if (!Combat->FiniteEncounterRoles.IsEmpty())
            {
                const FTransform TrapToRoom = Boulder->GetActorTransform().GetRelativeTransform(RoomTransform);
                const double StartEnd = Placement.VariantId == TEXT("Runtime.RollingBoulder.II") ? -1.0 : 1.0;
                const double BoulderSlotSpacingCm = FMath::Max(130.0, WidestWaveRadiusCm * 2.0 + 20.0);
                Combat->Entrances.Reset();
                for (int32 BankIndex = 0; BankIndex < 2; ++BankIndex)
                {
                    auto& Bank = Combat->Entrances.AddDefaulted_GetRef();
                    Bank.EntranceId = BankIndex == 0 ? TEXT("BoulderLeftBank") : TEXT("BoulderRightBank");
                    Bank.ApproachDirection = TrapToRoom.TransformVectorNoScale(FVector(-StartEnd, 0, 0));
                    const double Side = BankIndex == 0 ? -1.0 : 1.0;
                    for (int32 Slot = 0; Slot < 2; ++Slot)
                    {
                        const FVector LocalPosition(StartEnd * 740.0, Side * (460.0 + Slot * BoulderSlotSpacingCm),
                            SpawnCenterHeightCm);
                        Bank.Slots.Emplace(Bank.ApproachDirection.Rotation(), TrapToRoom.TransformPosition(LocalPosition));
                    }
                }
            }
        }
        const bool bOpenPassage = PassageSocket.IsSet() && Placement.RoleId == StartRole;
        if (!Module->TryInstallStoneWalls(**Slab, Placement, Standard, Layout, bOpenPassage))
        {
            if (bOpenPassage)
            {
                return Fail(OutError, TEXT("Unable to clear the exterior passage opening."));
            }
            if (Placement.RoleId == TEXT("RollingBoulder"))
            {
                return Fail(OutError, TEXT("Unable to install the recessed wall for Rolling Boulder."));
            }
            UE_LOG(LogGirlSaviorLayoutMaterializer, Warning, TEXT("Keeping authored walls for %s (%s)."),
                *Placement.SlotId.ToString(), *Module->TemplateId.ToString());
        }
        if (!Meshes.ContainsByPredicate([](const UStaticMeshComponent* Mesh)
        {
            return IsValid(Mesh) && Mesh->GetStaticMesh() && Mesh->IsQueryCollisionEnabled()
                && Mesh->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
        }))
        {
            return Fail(OutError, FString::Printf(TEXT("Module %s has no pawn-blocking geometry."), *Placement.SlotId.ToString()));
        }

        Manifest.Rooms.Add(Module);
        LiveRooms.Modules.Add(Placement.SlotId, Module);
        LiveRooms.Placements.Add(Placement.SlotId, &Placement);
        LiveRooms.ReadinessIndices.Add(Placement.SlotId, Rooms.Num());
        Rooms.Add({Combat, Camera, {}, Placement.ClosedGateApproaches});

        if (Placement.RoleId == StartRole)
        {
            FGirlSaviorRoomOpeningGeometry Opening;
            if (LiveRooms.Start || Placement.ActiveOpeningIds.Num() != 1
                || Placement.SlotId != RuntimePlan.PrimaryPath[0] || Record.EntryRoomId != Placement.SlotId
                || Record.EntryOpening.RoomInstanceId != Placement.SlotId || Record.EntryOpening.OpeningId != Placement.ActiveOpeningIds[0]
                || !ResolveOpening(Placement, *Module, Placement.ActiveOpeningIds[0], Standard, Opening))
            {
                return Fail(OutError, TEXT("Generated start must have one active opening."));
            }
            LiveRooms.Start = Combat;
            LiveRooms.EntryInward = RouteToWorld.TransformVectorNoScale(ToWorld(Opening.Normal, 1.0));
            EntryLandingFloor = RouteToWorld.TransformPosition(ToWorld(Opening.Threshold, Layout.GridStepCm)) - LiveRooms.EntryInward * Standard.LandingDepthCm;
        }
        else if (Placement.RoleId == EarlyRole)
        {
            LiveRooms.Early = Combat;
            LiveRooms.EarlyPlacement = &Placement;
        }
        else if (Placement.RoleId == SharedCacheRole)
        {
            LiveRooms.SharedPlacement = &Placement;
        }
        else if (Placement.RoleId == ArenaRole)
        {
            LiveRooms.Arena = Combat;
            Route.ActiveRescueWaveProfile = Cast<UGirlSaviorWaveProfile>(Placement.ActiveRescueWaveProfile.TryLoad());
            if (!IsValid(Route.ActiveRescueWaveProfile))
            {
                return Fail(OutError, TEXT("The admitted active rescue profile is unavailable."));
            }
        }
        else if (bHunt && Placement.RoleId == HuntTargetRole)
        {
            if (LiveRooms.Arena || Combat->bAllowsReinforcements)
            {
                return Fail(OutError, TEXT("Generated Hunt requires one reserved arena without ordinary waves."));
            }
            LiveRooms.Arena = Combat;
        }
        else if (bReconnaissance && Placement.RoleId == TEXT("ReconLandmark"))
        {
            AGirlSaviorCombatRoom** Landmark = Placement.ObjectiveId == TEXT("Reconnaissance.Borderland.Marker.First")
                ? &LiveRooms.FirstLandmark : Placement.ObjectiveId == TEXT("Reconnaissance.Borderland.Marker.Second") ? &LiveRooms.SecondLandmark : nullptr;
            if (!Landmark || *Landmark || Combat->bAllowsReinforcements)
            {
                return Fail(OutError, TEXT("Generated Reconnaissance requires exactly two identified quiet landmarks."));
            }
            *Landmark = Combat;
        }
        else if (Placement.RoleId == FinalRole)
        {
            LiveRooms.Final = Combat;
            LiveRooms.FinalModuleYawQuarterTurns = Placement.YawQuarterTurns;
        }
        else if (Placement.RoleId == WeaponIntroductionRole)
        {
            LiveRooms.WeaponIntroduction = Combat;
        }
        else if (Placement.RoleId == WeaponRequiredRole)
        {
            LiveRooms.WeaponRequired = Combat;
        }
        else if (Placement.RoleId == WeaponFindRole)
        {
            LiveRooms.WeaponFind = Combat;
        }
        else if (Placement.RoleId == RepeatChargerRole && Placement.bRiskBranch)
        {
            LiveRooms.Risk = Combat;
        }
        if (Placement.RoleId == TeachShooterRole || Placement.RoleId == RepeatShooterRole || Placement.RoleId == ArenaRole
            || ((bHunt || bReconnaissance) && Combat->bAllowsReinforcements)
            || Combat->FiniteEncounterRoles.Contains(EGirlSaviorEnemyRole::Shooter)
            || Placement.RoleId == WeaponIntroductionRole || Placement.RoleId == WeaponRequiredRole)
        {
            // These are the two cover positions checked in the 14B witness.
            if (!SpawnBox(*World, *Level, SpawnedActors, Cube, RoomTransform.TransformPosition(FVector(-380, -360, 65)),
                RoomTransform.Rotator(), FVector(250, 160, 130), true)
                || !SpawnBox(*World, *Level, SpawnedActors, Cube, RoomTransform.TransformPosition(FVector(400, 365, 65)),
                RoomTransform.Rotator(), FVector(250, 160, 130), true))
            {
                return Fail(OutError, FString::Printf(TEXT("Unable to place cover in %s."), *Placement.SlotId.ToString()));
            }
        }
    }

    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::SpawnLayoutSeamActors(const FGirlSaviorResolvedExpeditionLayout& Layout,
    AGirlSaviorRoomConnectionLayout& Manifest, UStaticMesh& Cube, const FBuildRooms& LiveRooms,
    AGirlSaviorCombatDoor*& FinalGate, AGirlSaviorCombatDoor*& PuzzleGate, FText& OutError)
{
    UWorld* World = Manifest.GetWorld();
    ULevel* Level = Manifest.GetLevel();
    const auto& Standard = *Manifest.Standard;
    for (const auto& Connection : Layout.Connections)
    {
        AGirlSaviorExpeditionRoomModule* First = LiveRooms.Modules.FindChecked(Connection.First.RoomInstanceId);
        AGirlSaviorExpeditionRoomModule* Second = LiveRooms.Modules.FindChecked(Connection.Second.RoomInstanceId);
        FGirlSaviorRoomOpeningGeometry Opening;
        if (!ResolveOpening(*LiveRooms.Placements.FindChecked(Connection.First.RoomInstanceId), *First,
            Connection.First.OpeningId, Standard, Opening))
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to resolve live connection %s."), *Connection.ConnectionId.ToString()));
        }
        const FVector Threshold = RouteToWorld.TransformPosition(ToWorld(Opening.Threshold, Layout.GridStepCm));
        const FVector Normal = RouteToWorld.TransformVectorNoScale(ToWorld(Opening.Normal, 1.0));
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
            const bool bPuzzleGate = Connection.GatePurpose == EGirlSaviorExpeditionGatePurpose::Puzzle;
            auto*& Gate = bPuzzleGate ? PuzzleGate : FinalGate;
            if (Gate || !Door)
            {
                return Fail(OutError, TEXT("A generated route cannot bind two gates with the same purpose."));
            }
            Door->bStartsOpen = false;
            Door->Bounds->SetBoxExtent(FVector(20.0, Standard.ClearWidthCm / 2.0, Standard.ClearHeightCm / 2.0));
            Door->FinishSpawning(Transform);
            if (IsValid(First->ClosedPanelMaterial))
            {
                Door->EnableClosedPanelCameraFade(*First->ClosedPanelMaterial);
            }
            if (!Door->TryInstallAbyssGate(Standard, First->GateMaterial, Layout.Request.Seed, Connection.ConnectionId))
            {
                UE_LOG(LogGirlSaviorLayoutMaterializer, Warning, TEXT("Using fallback gate panel for %s"),
                    *Connection.ConnectionId.ToString());
            }
            Gate = Door;
            Insert = Door;
        }
        else
        {
            Insert = SpawnOwned<ATargetPoint>(*World, *Level, SpawnedActors, FTransform(Rotation, Threshold));
            Rooms[LiveRooms.ReadinessIndices.FindChecked(Connection.First.RoomInstanceId)].OpenLandingFloors.Add(Threshold - LandingOffset);
            Rooms[LiveRooms.ReadinessIndices.FindChecked(Connection.Second.RoomInstanceId)].OpenLandingFloors.Add(Threshold + LandingOffset);
        }
        if (!Insert)
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to place insert %s."), *Connection.ConnectionId.ToString()));
        }
        UE_LOG(LogGirlSaviorLayoutMaterializer, Verbose, TEXT("Seam %s %s -> %s at %s"),
            *Connection.ConnectionId.ToString(), *Connection.First.RoomInstanceId.ToString(), *Connection.Second.RoomInstanceId.ToString(), *Threshold.ToString());
        Insert->Tags.Add(Connection.ConnectionId);
        Manifest.Connections.Add({Connection.ConnectionId, Connection.First, Connection.Second, Connection.InsertKind, Insert});
        First->CombatRoom->Neighbors.Add({Second->CombatRoom, Door});
        Second->CombatRoom->Neighbors.Add({First->CombatRoom, Door});
        Seams.Add({Connection.ConnectionId, Threshold, Threshold - LandingOffset, Threshold + LandingOffset, Door, {}, bGated, false});
    }

    for (const auto& Cap : Layout.WallCaps)
    {
        const auto& Module = *LiveRooms.Modules.FindChecked(Cap.RoomInstanceId);
        FGirlSaviorRoomOpeningGeometry Opening;
        if (!ResolveOpening(*LiveRooms.Placements.FindChecked(Cap.RoomInstanceId), Module, Cap.OpeningId, Standard, Opening))
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to resolve the wall cap in %s."), *Cap.RoomInstanceId.ToString()));
        }
        const FVector Normal = RouteToWorld.TransformVectorNoScale(ToWorld(Opening.Normal, 1.0));
        const FVector Threshold = RouteToWorld.TransformPosition(ToWorld(Opening.Threshold, Layout.GridStepCm));
        auto* Wall = SpawnBox(*World, *Level, SpawnedActors, Cube,
            Threshold + FVector(0, 0, Standard.ClearHeightCm / 2.0), Normal.Rotation(),
            FVector(40.0, Standard.ClearWidthCm, Standard.ClearHeightCm), false);
        if (!Wall)
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to place the wall cap in %s."), *Cap.RoomInstanceId.ToString()));
        }
        const bool bPassageOpening = PassageSocket && LiveRooms.Start && Cap.RoomInstanceId == LiveRooms.Start->RoomId
            && Threshold.Equals(PassageSocket->GetLocation(), 0.1);
        if (bPassageOpening || Module.OwnsBoulderPocketCapCollision(Cap.OpeningId))
        {
            // Preserve the canonical cap binding. The passage or recessed wall owns physical closure.
            Wall->SetActorEnableCollision(false);
            Wall->GetStaticMeshComponent()->SetCanEverAffectNavigation(false);
        }
        if (bPassageOpening || Module.HasStoneWalls())
        {
            Wall->GetStaticMeshComponent()->SetVisibility(false);
        }
        Manifest.WallCaps.Add({Cap, Wall});
        const FVector Offset = Normal * Standard.LandingDepthCm;
        if (!bPassageOpening)
        {
            Seams.Add({Cap.OpeningId, Threshold, Threshold - Offset, Threshold + Offset, {}, Wall, false, true});
        }
    }

    return true;
}

void FGirlSaviorExpeditionLayoutMaterializer::RecordUnlinkedRoomContacts(double LandingDepthCm)
{
    // Two floor envelopes can touch without the record linking their rooms.
    for (int32 FirstIndex = 0; FirstIndex < Rooms.Num(); ++FirstIndex)
    {
        const auto& First = *Rooms[FirstIndex].CombatRoom.Get();
        const FVector FirstCenter = First.GetActorLocation();
        const FVector FirstHalfExtent = First.Volume->Bounds.BoxExtent + FVector(1.0, 1.0, 0.0);
        for (int32 SecondIndex = FirstIndex + 1; SecondIndex < Rooms.Num(); ++SecondIndex)
        {
            const auto& Second = *Rooms[SecondIndex].CombatRoom.Get();
            if (First.IsAdjacentTo(Second))
            {
                continue;
            }
            const FVector SecondCenter = Second.GetActorLocation();
            const FVector SecondHalfExtent = Second.Volume->Bounds.BoxExtent + FVector(1.0, 1.0, 0.0);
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
                const FVector Offset = Normal * LandingDepthCm;
                const FName ContactId(*FString::Printf(TEXT("%s / %s"), *First.RoomId.ToString(), *Second.RoomId.ToString()));
                Seams.Add({ContactId, Threshold, Threshold - Offset, Threshold + Offset, {}, {}, false, true});
            }
        }
    }
}

bool FGirlSaviorExpeditionLayoutMaterializer::SpawnRuntimeCampfires(const FGirlSaviorResolvedExpeditionLayout& Layout,
    AGirlSaviorExpeditionRoute& Route, const FBuildRooms& LiveRooms, FText& OutError)
{
    UWorld* World = Route.GetWorld();
    ULevel* Level = Route.GetLevel();
    for (const auto& Row : Layout.Rooms)
    {
        const bool bLate = Row.SlotId.ToString().EndsWith(TEXT(".LateHearth"));
        if (Row.RoleId != QuietPassageRole || (!bLate && Route.Campfire)) { continue; }
        const FVector Center = LiveRooms.Modules.FindChecked(Row.SlotId)->GetActorLocation();
        const FTransform Anchor(RouteToWorld.GetRotation(), Center + RouteToWorld.TransformVectorNoScale(FVector(480, -480, 90)));
        UClass* HearthClass = LoadClass<AGirlSaviorExpeditionCampfire>(nullptr,
            TEXT("/Game/Blueprints/Expeditions/BP_ExpeditionCampfire.BP_ExpeditionCampfire_C"));
        auto* Hearth = HearthClass ? SpawnOwned<AGirlSaviorExpeditionCampfire>(*World, *Level, SpawnedActors, Anchor, HearthClass) : nullptr;
        auto* Ward = SpawnOwned<AGirlSaviorSafeArea>(*World, *Level, SpawnedActors, Anchor, AGirlSaviorSafeArea::StaticClass(), true);
        auto* Egress = SpawnOwned<ATargetPoint>(*World, *Level, SpawnedActors, FTransform(Center + FVector(0, 0, 90)));
        if (!Hearth || !Ward || !Egress) { return Fail(OutError, TEXT("Missing runtime hearth actors.")); }
        Ward->bStartsActive = false;
        Ward->SafeVolume->SetBoxExtent(FVector(300, 300, 150));
        Ward->FinishSpawning(Anchor);
        Hearth->SourceId = bLate ? TEXT("Runtime.Campfire.Late") : TEXT("Runtime.Campfire.Early");
        Hearth->Boundary = Ward;
        Hearth->InteractionVolume->SetBoxExtent(FVector(150, 150, 90));
        Hearth->EgressAnchors = {Egress};
        if (!Route.TryBindRuntimeCampfire(*Hearth, Hearth->SourceId, Row.SlotId))
        {
            return Fail(OutError, TEXT("Invalid runtime hearth binding."));
        }
    }
    if (Route.GetCampfires().Num() != GirlSavior::ExpeditionAssembly::ResolveScalableExpeditionCampfireCount(Layout.Rooms.Num()))
    {
        return Fail(OutError, TEXT("Missing shared route campfire."));
    }
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::SpawnWeaponPassageSupplyCache(const FGirlSaviorRuntimeExpeditionPlan& RuntimePlan,
    AGirlSaviorExpeditionRoute& Route, const FBuildRooms& LiveRooms, FText& OutError)
{
    const FName PassageSourceId = Route.MissionId == TEXT("WeaponSearch.Shotgun")
        ? FName(TEXT("SupplyVault.Generated.Passage2")) : FName(TEXT("AbandonedGuardroom.Generated.Passage2"));
    const auto* SupplyBinding = RuntimePlan.RoomBindings.FindByPredicate([PassageSourceId](const auto& Binding)
    {
        return Binding.SourceId == PassageSourceId;
    });
    if (!SupplyBinding || SupplyBinding->RoomId.IsNone())
    {
        return true;
    }

    const auto* SupplyModule = LiveRooms.Modules.FindRef(SupplyBinding->RoomId);
    UClass* CacheClass = LoadClass<AGirlSaviorLootCache>(nullptr,
        TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C"));
    auto* CacheDefinition = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_Construction.DA_LootCache_Construction"));
    if (!SupplyModule || !CacheClass || !CacheDefinition)
    {
        return Fail(OutError, TEXT("The weapon passage supply cache is missing its room or assets."));
    }
    const FTransform Anchor = FTransform(FVector(340, -440, 0)) * SupplyModule->GetActorTransform();
    auto* SupplyCache = SpawnOwned<AGirlSaviorLootCache>(*Route.GetWorld(), *Route.GetLevel(), SpawnedActors, Anchor, CacheClass);
    if (!SupplyCache)
    {
        return Fail(OutError, TEXT("Unable to place the weapon passage supply cache."));
    }
    SupplyCache->CacheId = SupplyCache->SourceId = FName(*(SupplyBinding->SourceId.ToString() + TEXT(".SupplyCache")));
    SupplyCache->RequiredRoomId = SupplyBinding->RoomId;
    SupplyCache->bRequiresObjective = false;
    SupplyCache->CacheDefinition = CacheDefinition;
    Route.LootCaches.Add(SupplyCache);
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::MoveBranchCues(AGirlSaviorExpeditionRoute& Route,
    const AGirlSaviorExpeditionRoomModule& Fork, const AGirlSaviorExpeditionRoomModule& Merge,
    const FBuildRooms& LiveRooms, bool bGathering, FText& OutError)
{
    UWorld* World = Route.GetWorld();
    ULevel* Level = Route.GetLevel();
    int32 ForkCues = 0;
    TSet<FName> GatheringForkCueRooms;
    for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
    {
        auto* Cue = *It;
        const bool bFork = Cue->ActorHasTag(bGathering ? TEXT("GeneratedGathering.Cue.Fork") : TEXT("GeneratedRescue.Cue.Fork"));
        const bool bMerge = Cue->ActorHasTag(bGathering ? TEXT("GeneratedGathering.Cue.Merge") : TEXT("GeneratedRescue.Cue.Merge"));
        if (Cue->GetLevel() == Level && (bFork || bMerge))
        {
            FVector Offset = Cue->GetActorLocation() + FVector(0.0, 0.0, 14000.0);
            Offset = RouteToWorld.TransformVectorNoScale(Offset);
            if (bGathering && bFork)
            {
                const bool bQuiet = Cue->ActorHasTag(TEXT("GeneratedGathering.Cue.Quiet"));
                const bool bRisk = Cue->ActorHasTag(TEXT("GeneratedGathering.Cue.Risk"));
                const FName Neighbor = bQuiet ? Route.GeneratedNavigationFork.QuietNeighborId : Route.GeneratedNavigationFork.RiskNeighborId;
                const auto* NeighborModule = LiveRooms.Modules.FindRef(Neighbor);
                if (bQuiet == bRisk || !NeighborModule || GatheringForkCueRooms.Contains(Neighbor))
                {
                    return Fail(OutError, TEXT("The Gathering shell needs one cue for each fork direction."));
                }
                GatheringForkCueRooms.Add(Neighbor);
                const FVector Direction = (NeighborModule->GetActorLocation() - Fork.GetActorLocation()).GetSafeNormal2D();
                Offset = Direction * Offset.Size2D() + FVector(0.0, 0.0, Offset.Z);
            }
            if (bFork == bMerge || !MoveGroup(*Cue, {}, (bFork ? Fork : Merge).GetActorLocation() + Offset, RouteToWorld.GetRotation()))
            {
                return Fail(OutError, TEXT("Unable to place generated branch cues."));
            }
            ForkCues += bFork;
        }
    }
    if (ForkCues == 0 || (bGathering && GatheringForkCueRooms.Num() != 2))
    {
        return Fail(OutError, TEXT("The generated shell is missing saved branch cues."));
    }
    return true;
}

void FGirlSaviorExpeditionLayoutMaterializer::RegisterEncounterRooms(AGirlSaviorCombatEncounter& Encounter,
    const AGirlSaviorRoomConnectionLayout& Manifest, AGirlSaviorCombatRoom& Start, const FVector& EntryInward)
{
    if (!PassageSocket)
    {
        EntryTransform.SetRotation(EntryInward.Rotation().Quaternion());
    }
    Encounter.Rooms.Add(&Start);
    for (const auto& Module : Manifest.Rooms)
    {
        if (Module->CombatRoom != &Start)
        {
            Encounter.Rooms.Add(Module->CombatRoom);
        }
    }
}

bool FGirlSaviorExpeditionLayoutMaterializer::PlacePuzzle(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionPuzzle& Resolved,
    const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const AGirlSaviorExpeditionRoomModule& Module,
    AGirlSaviorExpeditionRoute& Route, FText& OutError)
{
    const auto* Variant = Catalog.Variants.FindByPredicate([&Resolved](const auto& Row) { return Row.VariantId == Resolved.VariantId; });
    const bool bBlocking = Resolved.Role == EGirlSaviorExpeditionPuzzleRole::Blocking;
    if (!Variant || !Module.CombatRoom || Module.CombatRoom->bAllowsReinforcements
        || (bBlocking ? IsValid(Route.FixedPuzzle) || !IsValid(Route.GeneratedPuzzleGate) : IsValid(Route.FixedSidePuzzle)))
    {
        return Fail(OutError, TEXT("Generated puzzle room or gate disagrees with the admitted assignment."));
    }

    auto& World = *Route.GetWorld();
    auto& Level = *Route.GetLevel();
    const auto& Anchors = Variant->PuzzleAnchors;
    const FTransform RoomTransform = Module.GetActorTransform();
    FTransform AnchorFrame = RoomTransform;
    AnchorFrame.SetRotation(Anchors.ResolveAnchorRotation(RoomTransform.GetRotation()));
    const auto AtAnchor = [&AnchorFrame](const FTransform& Local) { return Local * AnchorFrame; };
    UClass* CacheClass = LoadClass<AGirlSaviorLootCache>(nullptr,
        TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C"));
    const TCHAR* CachePath = Resolved.FamilyId == GirlSavior::RunawayKey::FamilyId
        ? TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_LootCache_RunawayKey.DA_LootCache_RunawayKey")
        : bBlocking ? TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_LootCache_CapriciousDoor.DA_LootCache_CapriciousDoor")
            : TEXT("/Game/Data/DataAssets/Expeditions/Puzzles/DA_LootCache_MusicalPlates.DA_LootCache_MusicalPlates");
    auto* CacheDefinition = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr, CachePath);
    auto* Cache = CacheClass && CacheDefinition
        ? SpawnOwned<AGirlSaviorLootCache>(World, Level, SpawnedActors, AtAnchor(Anchors.Cache), CacheClass) : nullptr;
    if (!Cache)
    {
        return Fail(OutError, TEXT("The generated puzzle cache assets are unavailable."));
    }
    Cache->CacheId = Cache->SourceId = Resolved.CacheId;
    Cache->RequiredRoomId = Resolved.RoomId;
    Cache->bRequiresObjective = false;
    Cache->CacheDefinition = CacheDefinition;
    Cache->SetActorHiddenInGame(true);

    if (bBlocking)
    {
        auto* Definition = Cast<UGirlSaviorExpeditionPuzzleDefinition>(Resolved.Definition.TryLoad());
        const bool bKey = Definition && Definition->bRunawayKey;
        UClass* PuzzleClass = bKey ? AGirlSaviorExpeditionPuzzle::StaticClass() : LoadClass<AGirlSaviorExpeditionPuzzle>(nullptr,
            TEXT("/Game/Blueprints/Expeditions/Puzzles/BP_Puzzle_CapriciousDoor.BP_Puzzle_CapriciousDoor_C"));
        auto* Request = SpawnOwned<AGirlSaviorPuzzleInteractionPoint>(World, Level, SpawnedActors, AtAnchor(Anchors.PrimaryAction));
        auto* Secondary = SpawnOwned<AGirlSaviorPuzzleInteractionPoint>(World, Level, SpawnedActors, AtAnchor(Anchors.SecondaryAction));
        auto* Puzzle = PuzzleClass ? SpawnOwned<AGirlSaviorExpeditionPuzzle>(World, Level, SpawnedActors, RoomTransform,
            PuzzleClass, true) : nullptr;
        if (!Definition || !Request || !Secondary || !Puzzle)
        {
            return Fail(OutError, TEXT("The blocking puzzle's definition, request or vase is unavailable."));
        }
        Request->SourceId = Definition->GetPrimarySourceId();
        const bool bStatue = !bKey && Resolved.InputOrder.Num() == 2
            && Resolved.InputOrder[1] == GirlSavior::CapriciousDoor::StatueSourceId;
        Secondary->SourceId = bStatue ? GirlSavior::CapriciousDoor::StatueSourceId : Definition->GetSecondarySourceId();
        Secondary->bMarkedVase = !bKey && !bStatue;
        Puzzle->PuzzleId = Resolved.PuzzleId;
        Puzzle->RoomId = Resolved.RoomId;
        Puzzle->GateConnectionId = Resolved.GateConnectionId;
        Puzzle->Definition = Definition;
        Puzzle->RequestPoint = Request;
        if (bKey)
        {
            Puzzle->CatchPoint = Secondary;
            Request->SetActorHiddenInGame(true);
            Secondary->SetActorHiddenInGame(true);
        }
        else if (bStatue)
        {
            Puzzle->ConfigureStatueRequest(*Secondary, Layout.Request.Seed);
            Request->SetActorHiddenInGame(true);
            Secondary->SetActorHiddenInGame(true);
        }
        else { Puzzle->VasePoint = Secondary; }
        Puzzle->RewardCache = Cache;
        Puzzle->FinishSpawning(RoomTransform);
        Route.FixedPuzzle = Puzzle;
    }
    else
    {
        const auto* Link = Layout.Connections.FindByPredicate([&Resolved](const auto& Connection)
        {
            return Connection.First.RoomInstanceId == Resolved.RoomId || Connection.Second.RoomInstanceId == Resolved.RoomId;
        });
        const auto* Seam = Link ? Seams.FindByPredicate([Link](const auto& Row) { return Row.Id == Link->ConnectionId; }) : nullptr;
        UClass* PuzzleClass = LoadClass<AGirlSaviorMusicalPlates>(nullptr,
            TEXT("/Game/Blueprints/Expeditions/Puzzles/BP_Puzzle_MusicalPlates.BP_Puzzle_MusicalPlates_C"));
        auto* Puzzle = PuzzleClass ? SpawnOwned<AGirlSaviorMusicalPlates>(World, Level, SpawnedActors, RoomTransform,
            PuzzleClass, true) : nullptr;
        auto* Show = SpawnOwned<AGirlSaviorExpeditionInteractionPoint>(World, Level, SpawnedActors, AtAnchor(Anchors.PrimaryAction));
        auto* Hint = SpawnOwned<AGirlSaviorExpeditionInteractionPoint>(World, Level, SpawnedActors, AtAnchor(Anchors.SecondaryAction));
        // The fixed isometric view reads along world yaw 135 even when the pocket turns.
        const FQuat ReadingRotation = RouteToWorld.GetRotation() * FRotator(0, 135, 0).Quaternion();
        FTransform DisplayTransform = AtAnchor(Anchors.Display);
        DisplayTransform.SetRotation(ReadingRotation);
        auto* Display = SpawnOwned<AGirlSaviorMusicalPlatesDisplay>(World, Level, SpawnedActors, DisplayTransform);
        if (!Seam || Seam->bGated || !Puzzle || !Show || !Hint || !Display || Anchors.Plates.Num() != 4)
        {
            return Fail(OutError, TEXT("The side puzzle's opening, resonator or plates are unavailable."));
        }
        const FVector IntoHost = (Seam->Threshold - Module.GetActorLocation()).GetSafeNormal2D();
        auto* Preview = SpawnOwned<AGirlSaviorMusicalPlatesDisplay>(World, Level, SpawnedActors,
            FTransform(FRotator(0, 135, 0), Seam->Threshold + IntoHost * 460));
        if (!Preview)
        {
            return Fail(OutError, TEXT("The side puzzle's entrance sign is unavailable."));
        }
        Show->InteractionKind = Hint->InteractionKind = EGirlSaviorExpeditionInteractionKind::PuzzleAction;
        Show->SourceId = TEXT("MusicalPlates.Show");
        Hint->SourceId = TEXT("MusicalPlates.Hint");
        Puzzle->PuzzleId = Resolved.PuzzleId;
        Puzzle->RoomId = Resolved.RoomId;
        Puzzle->ShowPoint = Show;
        Puzzle->HintPoint = Hint;
        Puzzle->Display = Display;
        Puzzle->RewardCache = Cache;
        for (int32 Index = 0; Index < Anchors.Plates.Num(); ++Index)
        {
            FTransform PlateTransform = AtAnchor(Anchors.Plates[Index]);
            PlateTransform.SetRotation(ReadingRotation);
            auto* Plate = SpawnOwned<AGirlSaviorMusicalPlate>(World, Level, SpawnedActors, PlateTransform,
                AGirlSaviorMusicalPlate::StaticClass(), true);
            if (!Plate)
            {
                return Fail(OutError, TEXT("Unable to spawn a selected musical plate."));
            }
            Plate->Symbol = static_cast<EGirlSaviorMusicalPlateSymbol>(Index);
            Plate->FinishSpawning(PlateTransform);
            Puzzle->Plates.Add(Plate);
        }
        Puzzle->FinishSpawning(RoomTransform);
        Route.FixedSidePuzzle = Puzzle;
        Route.SidePuzzleEntrancePreview = Preview;
    }
    Route.LootCaches.Add(Cache);
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::MoveGroup(AActor& Anchor, TConstArrayView<AActor*> Companions,
    const FVector& Position, const FQuat& RelativeRotation)
{
    const FVector OriginalAnchor = Anchor.GetActorLocation();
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
        Target.SetLocation(Position + RelativeRotation.RotateVector(Target.GetLocation() - OriginalAnchor));
        Target.SetRotation(RelativeRotation * Target.GetRotation());
        if (!MoveWorldTransform(*Move.Actor.Get(), Target))
        {
            return false;
        }
    }
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::MoveRoomPayload(AActor& Anchor, TConstArrayView<AActor*> Companions,
    const AGirlSaviorCombatRoom& Room, const FVector& LegacyOffset, const FVector& SmallRoomOffset,
    const FQuat& RelativeRotation)
{
    const bool bSmallRoom = IsSmallReturnRoom(Room);
    const FVector Offset = bSmallRoom ? SmallRoomOffset : LegacyOffset;
    const FQuat WorldRotation = RouteToWorld.GetRotation() * RelativeRotation;
    if (!MoveGroup(Anchor, Companions, Room.GetActorLocation() + WorldRotation.RotateVector(Offset), WorldRotation))
    {
        return false;
    }
    if (!bSmallRoom)
    {
        return true;
    }

    const auto* Point = Cast<AGirlSaviorExpeditionInteractionPoint>(&Anchor);
    return Point && IsValid(Point->InteractionVolume)
        && FitsInsideRoomFootprint(Room, Point->InteractionVolume->Bounds.GetBox())
        && Algo::AllOf(Companions, [&Room](const AActor* Companion)
        {
            const FVector Location = Companion->GetActorLocation();
            const auto* Mesh = Cast<AStaticMeshActor>(Companion);
            return FitsInsideRoomFootprint(Room, Mesh ? Mesh->GetStaticMeshComponent()->Bounds.GetBox() : FBox(Location, Location));
        });
}

bool FGirlSaviorExpeditionLayoutMaterializer::MoveHearth(AGirlSaviorExpeditionCampfire& Hearth,
    TConstArrayView<AActor*> Companions, const AGirlSaviorCombatRoom& Early, const FVector& LegacyOffset)
{
    if (!IsSmallReturnRoom(Early))
    {
        return MoveGroup(Hearth, Companions, Early.GetActorLocation() + RouteToWorld.TransformVectorNoScale(LegacyOffset),
            RouteToWorld.GetRotation());
    }
    const auto* Host = SmallExitHearthRoom.Get();
    const auto* Ward = IsValid(Hearth.Boundary.Get()) ? Hearth.Boundary->SafeVolume.Get() : nullptr;
    if (!Host || !Ward || !IsValid(Hearth.InteractionVolume.Get())
        || !Algo::AllOf(Companions, [](const AActor* Actor) { return IsValid(Actor); }))
    {
        return false;
    }

    const FVector HostCenter = Host->GetActorLocation();
    const FVector OriginalLocation = Hearth.GetActorLocation();
    const bool bCompact = Host->Volume->GetUnscaledBoxExtent().X < MediumRoomHalfWidthCm;
    const double X = bCompact ? 525 : 630;
    const double Y = bCompact ? 525 : 620;
    for (const FVector& Offset : {FVector(X, -Y, 90), FVector(X, Y, 90),
        FVector(-X, -Y, 90), FVector(-X, Y, 90)})
    {
        const FVector Delta = HostCenter + Offset - OriginalLocation;
        const FBox WardBounds = Ward->Bounds.GetBox().ShiftBy(Delta);
        // Doorways are centered, so keep the activated ward clear of both central passage axes.
        constexpr double PassageClearanceCm = 150.0;
        const FVector WardMin = WardBounds.Min - HostCenter;
        const FVector WardMax = WardBounds.Max - HostCenter;
        if (FitsInsideRoomFootprint(*Host, WardBounds)
            && (WardMin.X >= PassageClearanceCm || WardMax.X <= -PassageClearanceCm)
            && (WardMin.Y >= PassageClearanceCm || WardMax.Y <= -PassageClearanceCm)
            && FitsInsideRoomFootprint(*Host, Hearth.InteractionVolume->Bounds.GetBox().ShiftBy(Delta))
            && Algo::AllOf(Hearth.EgressAnchors, [Host, &Delta](const AActor* Anchor)
            {
                const FVector Location = Anchor->GetActorLocation() + Delta;
                return FitsInsideRoomFootprint(*Host, FBox(Location, Location));
            }))
        {
            return MoveGroup(Hearth, Companions, HostCenter + Offset);
        }
    }
    return false;
}

void FGirlSaviorExpeditionLayoutMaterializer::PlaceExitVolume(UBoxComponent& Exit, const AGirlSaviorCombatRoom& Final,
    const FVector& LegacyOffset)
{
    if (PassageSocket)
    {
        Exit.SetWorldRotation(RouteToWorld.GetRotation() * Exit.GetComponentQuat());
    }
    if (!IsSmallReturnRoom(Final))
    {
        Exit.SetWorldLocation(Final.GetActorLocation() + RouteToWorld.TransformVectorNoScale(LegacyOffset));
        return;
    }
    Exit.SetWorldLocation(Final.GetActorLocation() + FVector(0, 0, 100));
    const FVector Extent = Exit.GetUnscaledBoxExtent();
    // Keep the legacy witness volume inside even when a shell has a larger authored box.
    Exit.SetBoxExtent(FVector(FMath::Min(Extent.X, 200.0), FMath::Min(Extent.Y, 200.0), Extent.Z));
}

bool FGirlSaviorExpeditionLayoutMaterializer::PlaceStartWard(AGirlSaviorCombatEncounter& Encounter,
    const AGirlSaviorCombatRoom& Start, FText& OutError)
{
    ULevel& Level = *Encounter.GetLevel();
    AGirlSaviorPassageMarker* Marker = nullptr;
    for (AActor* Actor : Level.Actors)
    {
        if (auto* Candidate = Cast<AGirlSaviorPassageMarker>(Actor); IsValid(Candidate))
        {
            if (Marker)
            {
                return Fail(OutError, TEXT("The generated shell has multiple passage markers."));
            }
            Marker = Candidate;
        }
    }

    AActor& Ward = *Encounter.SafeArea;
    FTransform WardRelativeEntry;
    TArray<AActor*, TInlineAllocator<5>> Companions;
    Companions.SetNumZeroed(2);
    if (Marker)
    {
        if (Marker->Ward.Get() != &Ward || !IsValid(Marker->NavExclusion.Get()) || !IsValid(Marker->ProjectilePanel.Get())
            || Marker->NavExclusion->GetLevel() != &Level || Marker->ProjectilePanel->GetLevel() != &Level
            || !Marker->NavExclusion->IsA<ANavModifierVolume>() || !Marker->ProjectilePanel->IsA<ATriggerBox>()
            || Marker->WardRelativeEntry.ContainsNaN()
            || !(Marker->WardRelativeEntry * Ward.GetActorTransform()).Equals(Marker->GetActorTransform(), 0.1))
        {
            return Fail(OutError, TEXT("The passage marker has invalid ward references or entry transform."));
        }
        WardRelativeEntry = Marker->WardRelativeEntry;
        Companions[0] = Marker->NavExclusion.Get();
        Companions[1] = Marker->ProjectilePanel.Get();
        // The legacy adapter may use the marker for its entry witness without treating it as a spawn point.
        HoldingPlayerStart = Marker;
    }
    else if (!PassageSocket)
    {
        const auto NearWard = [Center = Ward.GetActorLocation()](const AActor& Actor)
        {
            return FVector::DistSquared(Actor.GetActorLocation(), Center) < FMath::Square(900.0);
        };
        UWorld& World = *Encounter.GetWorld();
        auto* PlayerStart = FindUniqueLevelActor<APlayerStart>(World, Level, NearWard);
        if (!PlayerStart)
        {
            return Fail(OutError, TEXT("The legacy generated shell has no unique PlayerStart near the ward."));
        }
        HoldingPlayerStart = PlayerStart;
        WardRelativeEntry = PlayerStart->GetActorTransform().GetRelativeTransform(Ward.GetActorTransform());
        Companions[0] = FindUniqueLevelActor<ANavModifierVolume>(World, Level, NearWard);
        Companions[1] = FindUniqueLevelActor<ATriggerBox>(World, Level, NearWard);
    }
    else
    {
        return Fail(OutError, TEXT("The live generated shell is missing its passage marker."));
    }

    if (bHunt)
    {
        for (AActor* Actor : Level.Actors)
        {
            if (IsValid(Actor) && Actor != &Ward && Actor->ActorHasTag(TEXT("GeneratedHunt.WardCompanion")))
                Companions.AddUnique(Actor);
        }
        if (Companions.Num() != 5) return Fail(OutError, TEXT("Hunt start pocket is incomplete."));
    }
    const FQuat Rotation = RouteToWorld.GetRotation();
    if (!MoveGroup(Ward, Companions, Start.GetActorLocation() + Rotation.RotateVector(FVector(-805, 0, 100)), Rotation))
    {
        return Fail(OutError, TEXT("Unable to place the start ward and its companions."));
    }
    EntryTransform = WardRelativeEntry * Ward.GetActorTransform();
    EntryTransform.SetScale3D(FVector::OneVector);
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::PlaceRescuePayloads(AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early,
    const AGirlSaviorCombatRoom& Arena, const AGirlSaviorCombatRoom& Final, const AGirlSaviorCombatRoom& Risk,
    int32 FinalModuleYawQuarterTurns, FText& OutError)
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
    auto* EarlyMark = FindUniqueLevelActor<AStaticMeshActor>(World, Level, Near(*Route.EarlyExtraction));
    auto* EarlyLight = FindUniqueLevelActor<APointLight>(World, Level, Near(*Route.EarlyExtraction));
    auto* FinalMark = FindUniqueLevelActor<AStaticMeshActor>(World, Level, Near(*Route.FinalExtraction));
    auto* FinalLight = FindUniqueLevelActor<APointLight>(World, Level, Near(*Route.FinalExtraction));
    if (!EarlyMark || !EarlyLight || !FinalMark || !FinalLight)
    {
        return Fail(OutError, TEXT("The staged ward or extraction presentation has a missing or ambiguous companion actor."));
    }

    AActor* EarlyCompanions[] = {EarlyMark, EarlyLight};
    AActor* FinalCompanions[] = {FinalMark, FinalLight};
    TArray<AActor*, TInlineAllocator<4>> HearthCompanions = {Route.Campfire->Boundary.Get()};
    for (AActor* Anchor : Route.Campfire->EgressAnchors)
    {
        HearthCompanions.Add(Anchor);
    }
    // The authored pose faces an entry on West. Other approaches rotate the room and all landmarks together.
    const FQuat FinalRelativeRotation = FRotator(0, (FinalModuleYawQuarterTurns - 2) * 90.0, 0).Quaternion();
    if (!PlaceStartWard(Encounter, Start, OutError))
    {
        return false;
    }
    if (!MoveRoomPayload(*Route.EarlyExtraction, EarlyCompanions, Early,
            FVector(260, 335, 90), FVector(220, 220, 90))
        || !MoveRoomPayload(*Route.FinalExtraction, FinalCompanions, Final,
            FVector(180, 0, 90), FVector(220, 220, 90), FinalRelativeRotation)
        || !MoveGroup(*Route.RescuePortal, {}, Arena.GetActorLocation() + FVector(0, 0, 95), RouteToWorld.GetRotation())
        || !MoveHearth(*Route.Campfire, HearthCompanions, Early, FVector(630, -620, 90)))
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
        const FQuat Rotation = &Placement.Room == &Final ? FinalRelativeRotation : FQuat::Identity;
        if (!MoveRoomPayload(*Cache, {}, Placement.Room, Placement.Offset, FVector(-240, -240, 0), Rotation))
        {
            return Fail(OutError, FString::Printf(TEXT("Unable to move rescue cache %s."), Placement.CacheId));
        }
    }
    if (PassageSocket)
    {
        Encounter.FirstRoomVolume->SetWorldRotation(RouteToWorld.GetRotation() * Encounter.FirstRoomVolume->GetComponentQuat());
    }
    Encounter.FirstRoomVolume->SetWorldLocation(Start.GetActorLocation() + RouteToWorld.TransformVectorNoScale(FVector(-405, 0, 100)));
    PlaceExitVolume(*Encounter.ExitVolume, Final, FinalRelativeRotation.RotateVector(FVector(950, 730, 100)));
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::PlaceGatheringPayloads(AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early,
    const AGirlSaviorCombatRoom& Shared, const AGirlSaviorCombatRoom& Final, FName EarlyCacheId, FName SharedCacheId, FText& OutError)
{
    if (!IsValid(Encounter.SafeArea) || !IsValid(Route.EarlyExtraction) || !IsValid(Route.FinalExtraction)
        || Route.LootCaches.Num() != 3 || EarlyCacheId == SharedCacheId)
    {
        return Fail(OutError, TEXT("Generated Gathering shell needs the start ward, both exits and three caches."));
    }

    UWorld& World = *Encounter.GetWorld();
    const ULevel& Level = *Encounter.GetLevel();
    if (!PlaceStartWard(Encounter, Start, OutError))
    {
        return false;
    }

    const auto PlaceExit = [&](AGirlSaviorExpeditionInteractionPoint& Point, const AGirlSaviorCombatRoom& Room, FName Tag)
    {
        const auto Matches = [Tag](const AActor& Actor) { return Actor.ActorHasTag(Tag); };
        AActor* Companions[] = {FindUniqueLevelActor<AStaticMeshActor>(World, Level, Matches),
            FindUniqueLevelActor<APointLight>(World, Level, Matches)};
        return MoveRoomPayload(Point, Companions, Room, FVector(270, 320, 90), FVector(220, 220, 90));
    };
    if (!PlaceExit(*Route.EarlyExtraction, Early, TEXT("GeneratedGathering.Exit.Early"))
        || !PlaceExit(*Route.FinalExtraction, Final, TEXT("GeneratedGathering.Exit.Final")))
    {
        return Fail(OutError, TEXT("Unable to move the staged Gathering exits and their tagged markers and lights."));
    }

    TSet<FName> BoundCacheRooms;
    for (const auto& CacheActor : Route.LootCaches)
    {
        auto* Cache = CacheActor.Get();
        if (!IsValid(Cache) || Cache->GetLevel() != &Level || Cache->CacheId.IsNone() || !Cache->CacheDefinition)
        {
            return Fail(OutError, TEXT("The staged Gathering cache has no valid identity or loot definition."));
        }
        const bool bEarly = Cache->CacheId == EarlyCacheId;
        const bool bShared = Cache->CacheId == SharedCacheId;
        const auto& Room = bEarly ? Early : bShared ? Shared : Final;
        if (Cache->bRequiresObjective != (!bEarly && !bShared) || BoundCacheRooms.Contains(Room.RoomId))
        {
            return Fail(OutError, TEXT("The staged Gathering caches do not match the two marked and one optional role."));
        }
        BoundCacheRooms.Add(Room.RoomId);
        const FName Tag = bEarly ? FName(TEXT("GeneratedGathering.Cue.Cache.Early"))
            : bShared ? FName(TEXT("GeneratedGathering.Cue.Cache.Shared")) : FName(TEXT("GeneratedGathering.Cue.Cache.Final"));
        TArray<AActor*, TInlineAllocator<2>> Marks;
        for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
        {
            if (It->GetLevel() == &Level && It->ActorHasTag(Tag))
            {
                Marks.Add(*It);
            }
        }
        OriginalCacheRoomIds.Add(Cache, Cache->RequiredRoomId);
        Cache->RequiredRoomId = Room.RoomId;
        if (Marks.Num() != (bShared ? 2 : 1)
            || !MoveRoomPayload(*Cache, Marks, Room, FVector(-285, -375, 0), FVector(-240, -240, 0)))
        {
            return Fail(OutError, TEXT("Unable to move a staged Gathering cache and its floor symbols."));
        }
    }

    if (PassageSocket)
    {
        Encounter.FirstRoomVolume->SetWorldRotation(RouteToWorld.GetRotation() * Encounter.FirstRoomVolume->GetComponentQuat());
    }
    Encounter.FirstRoomVolume->SetWorldLocation(Start.GetActorLocation() + RouteToWorld.TransformVectorNoScale(FVector(-405, 0, 100)));
    PlaceExitVolume(*Encounter.ExitVolume, Final, FVector(920, 680, 100));
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::PlaceWeaponSearchPayloads(AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Introduction,
    const AGirlSaviorCombatRoom& Early, const AGirlSaviorCombatRoom& Required, const AGirlSaviorCombatRoom& Find,
    const AGirlSaviorCombatRoom& Final, FText& OutError)
{
    auto& World = *Encounter.GetWorld();
    auto& Level = *Encounter.GetLevel();
    const bool bSupplyVault = Route.MissionId == TEXT("WeaponSearch.Shotgun");
    const FName PickupId = bSupplyVault ? FName(TEXT("SupplyVault.ShotgunPickup"))
        : FName(TEXT("AbandonedGuardroom.AssaultRiflePickup"));
    if (!IsValid(Encounter.SafeArea) || !IsValid(Route.EarlyExtraction)
        || !IsValid(Route.FinalExtraction) || !IsValid(Route.WeaponPickup) || Route.WeaponPickup->SourceId != PickupId)
    {
        return Fail(OutError, TEXT("The generated weapon shell is missing its start ward, exits or exact weapon pickup."));
    }

    const auto MovePayload = [&](AActor& Anchor, FName CompanionTag, const FVector& Position,
        const AGirlSaviorCombatRoom* ReturnRoom = nullptr)
    {
        TArray<AActor*> Companions;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (*It != &Anchor && It->GetLevel() == &Level && It->ActorHasTag(CompanionTag))
            {
                Companions.Add(*It);
            }
        }
        return ReturnRoom
            ? MoveRoomPayload(Anchor, Companions, *ReturnRoom, Position, FVector(220, 220, 90))
            : MoveGroup(Anchor, Companions, Position);
    };
    if (!PlaceStartWard(Encounter, Start, OutError)
        || !MovePayload(*Route.EarlyExtraction, TEXT("GeneratedWeapon.EarlyCompanion"), FVector(260, 335, 90), &Early)
        || !MovePayload(*Route.WeaponPickup, TEXT("GeneratedWeapon.PickupCompanion"),
            Find.GetActorLocation() + FVector(0, -340, 90))
        || !MovePayload(*Route.FinalExtraction, TEXT("GeneratedWeapon.FinalCompanion"), FVector(260, 335, 90), &Final))
    {
        return Fail(OutError, TEXT("Unable to place the weapon search start ward, pickup or exits."));
    }

    if (auto* Campfire = Route.Campfire.Get())
    {
        TArray<AActor*> Companions = { Campfire->Boundary.Get() };
        for (AActor* Egress : Campfire->EgressAnchors)
        {
            Companions.Add(Egress);
        }
        if (!MoveHearth(*Campfire, Companions, Early, FVector(510, -510, 90)))
        {
            return Fail(OutError, TEXT("Unable to place the optional weapon search hearth."));
        }
    }

    const FName FinalCacheId = bSupplyVault ? FName(TEXT("SupplyVault.FinalCache"))
        : FName(TEXT("AbandonedGuardroom.FinalCache"));
    const FName TrainingCacheId(TEXT("SupplyVault.TrainingCache"));
    TSet<FName> BoundCacheIds;
    for (AGirlSaviorLootCache* Cache : Route.LootCaches)
    {
        if (!IsValid(Cache) || BoundCacheIds.Contains(Cache->CacheId)
            || (Cache->CacheId != FinalCacheId && (!bSupplyVault || Cache->CacheId != TrainingCacheId)))
        {
            return Fail(OutError, TEXT("Unexpected cache in the generated weapon shell."));
        }
        BoundCacheIds.Add(Cache->CacheId);
        const auto& CacheRoom = Cache->CacheId == FinalCacheId ? Final : Find;
        OriginalCacheRoomIds.Add(Cache, Cache->RequiredRoomId);
        Cache->RequiredRoomId = CacheRoom.RoomId;
        if (!MoveRoomPayload(*Cache, {}, CacheRoom, FVector(-300, 410, 0), FVector(-240, -240, 0)))
        {
            return Fail(OutError, TEXT("Unable to place a generated weapon search cache."));
        }
    }
    if (!BoundCacheIds.Contains(FinalCacheId) || (bSupplyVault && !BoundCacheIds.Contains(TrainingCacheId)))
    {
        return Fail(OutError, TEXT("The generated weapon shell is missing a required cache."));
    }

    const auto MakeFixtureBounds = [&](const AGirlSaviorCombatRoom& Room) -> ATriggerBox*
    {
        auto* Bounds = SpawnOwned<ATriggerBox>(World, Level, SpawnedActors, Room.GetActorTransform());
        auto* Box = Bounds ? Cast<UBoxComponent>(Bounds->GetCollisionComponent()) : nullptr;
        if (Box)
        {
            Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Box->SetBoxExtent(Room.Volume->GetUnscaledBoxExtent());
        }
        return Box ? Bounds : nullptr;
    };
    auto* IntroductionBounds = MakeFixtureBounds(Introduction);
    auto* RequiredBounds = MakeFixtureBounds(Required);
    if (!IntroductionBounds || !RequiredBounds)
    {
        return Fail(OutError, TEXT("Unable to create the weapon search enemy bounds."));
    }

    const FVector RequiredOffsets[] = { FVector(-380, 240, 0), FVector(190, -270, 0), FVector(380, 0, 0) };
    int32 IntroductionCount = 0;
    int32 RequiredCount = 0;
    TArray<EGirlSaviorEnemyRole> RequiredRoles;
    TSet<FName> RequiredSourceIds;
    for (AGirlSaviorEnemyCharacter* Enemy : Encounter.PlacedEnemies)
    {
        const bool bIntroduction = IsValid(Enemy) && Enemy->ActorHasTag(TEXT("GeneratedWeapon.Introduction"));
        const bool bRequired = IsValid(Enemy) && Enemy->ActorHasTag(TEXT("GeneratedWeapon.Required"));
        if (bIntroduction == bRequired || !IsValid(Enemy->Definition) || !Enemy->Definition->IsValidForSpawn()
            || (bIntroduction && ++IntroductionCount != 1)
            || (bRequired && RequiredCount == UE_ARRAY_COUNT(RequiredOffsets)))
        {
            return Fail(OutError, TEXT("The weapon shell does not contain one introduction and one three-enemy clear."));
        }
        const auto& Room = bIntroduction ? Introduction : Required;
        const FVector Offset = bIntroduction ? FVector(240, 0, 0) : RequiredOffsets[RequiredCount++];
        const FVector SpawnFloor = Room.GetActorLocation() + Offset;
        PlacedEnemyBindings.Add({Enemy, Enemy->FixtureRoomBounds.Get(), Enemy->Tags, SpawnFloor});
        Enemy->FixtureRoomBounds = bIntroduction ? IntroductionBounds : RequiredBounds;
        // The introduction is preplaced. A path query from behind the start ward can fail before first contact.
        if (bIntroduction) { Enemy->Tags.AddUnique(TEXT("CombatRetainFixture")); }
        const auto EnemyRole = Enemy->Definition->Role;
        if (bIntroduction && EnemyRole != (bSupplyVault ? EGirlSaviorEnemyRole::Pursuer : EGirlSaviorEnemyRole::Shooter))
        {
            return Fail(OutError, TEXT("The generated weapon introduction has the wrong enemy role."));
        }
        if (bRequired)
        {
            const auto IsCheckpointTag = [](FName Tag) { return Tag.ToString().StartsWith(TEXT("CheckpointEnemy.")); };
            const FName* SourceTag = Enemy->Tags.FindByPredicate(IsCheckpointTag);
            FString Suffix;
            if (!SourceTag || !SourceTag->ToString().Split(TEXT("."), nullptr, &Suffix, ESearchCase::CaseSensitive,
                    ESearchDir::FromEnd) || Suffix.IsEmpty())
            {
                return Fail(OutError, TEXT("A required weapon enemy lacks its saved source tag."));
            }
            const FName SourceId(*FString::Printf(TEXT("CheckpointEnemy.%s.%s"), *Room.RoomId.ToString(), *Suffix));
            if (RequiredSourceIds.Contains(SourceId) || Enemy->Tags.RemoveAll(IsCheckpointTag) != 1)
            {
                return Fail(OutError, TEXT("Required weapon enemy sources must be unique."));
            }
            RequiredSourceIds.Add(SourceId);
            Enemy->Tags.Add(SourceId);
            RequiredRoles.Add(EnemyRole);
        }
        const auto* Capsule = Enemy->GetCapsuleComponent();
        if (!Capsule || !MoveGroup(*Enemy, {}, SpawnFloor
                + FVector(0, 0, Enemy->Definition->CapsuleHalfHeight * Capsule->GetShapeScale() + WaveSpawnFloorGapCm)))
        {
            return Fail(OutError, TEXT("Unable to place a weapon search enemy on the room floor."));
        }
    }
    if (IntroductionCount != 1 || RequiredRoles.Num() != 3 || !RequiredRoles.Contains(EGirlSaviorEnemyRole::Pursuer)
        || !RequiredRoles.Contains(EGirlSaviorEnemyRole::Shooter)
        || RequiredRoles.Contains(EGirlSaviorEnemyRole::Charger) == bSupplyVault
        || (bSupplyVault && Algo::Count(RequiredRoles, EGirlSaviorEnemyRole::Pursuer) != 2))
    {
        return Fail(OutError, TEXT("The generated required clear differs from its authored enemy roster."));
    }
    Encounter.FirstRoomVolume->SetWorldLocation(Start.GetActorLocation() + FVector(-405, 0, 100));
    PlaceExitVolume(*Encounter.ExitVolume, Final, FVector(920, 680, 100));
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::PlaceHuntPayloads(AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early,
    const AGirlSaviorCombatRoom& Arena, const AGirlSaviorCombatRoom& Final, FText& OutError)
{
    UWorld& World = *Encounter.GetWorld();
    ULevel& Level = *Encounter.GetLevel();
    auto* Target = Route.MarkedHuntTarget.Get();
    const FVector ArenaCenter = Arena.GetActorLocation();
    const auto* TargetCapsule = IsValid(Target) ? Target->GetCapsuleComponent() : nullptr;
    if (!IsValid(Encounter.SafeArea) || !IsValid(Route.EarlyExtraction)
        || !IsValid(Route.FinalExtraction) || !TargetCapsule || !IsValid(Target->Definition)
        || !Target->Definition->IsValidForSpawn() || Target->Definition->Role != EGirlSaviorEnemyRole::Stonebreaker
        || !Target->ActorHasTag(TEXT("Hunt.Stonebreaker.Target"))
        || !(Final.GetActorLocation() - ArenaCenter).GetSafeNormal2D().Equals(FVector::RightVector))
    {
        return Fail(OutError, TEXT("Generated Hunt requires the authored marked actor, oriented arena, start ward and both exits."));
    }

    const auto PlaceTaggedGroup = [&](AActor& Anchor, FName Tag, int32 ExpectedCompanions, const FVector& Position,
        const AGirlSaviorCombatRoom* ReturnRoom = nullptr)
    {
        TArray<AActor*> Companions;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (*It != &Anchor && It->GetLevel() == &Level && It->ActorHasTag(Tag))
            {
                Companions.Add(*It);
            }
        }
        return Companions.Num() == ExpectedCompanions && (ReturnRoom
            ? MoveRoomPayload(Anchor, Companions, *ReturnRoom, Position, FVector(220, 220, 90))
            : MoveGroup(Anchor, Companions, Position));
    };

    if (!PlaceStartWard(Encounter, Start, OutError)
        || !PlaceTaggedGroup(*Route.EarlyExtraction, TEXT("GeneratedHunt.EarlyCompanion"), 1, FVector(415, 0, 90), &Early)
        || !PlaceTaggedGroup(*Route.FinalExtraction, TEXT("GeneratedHunt.FinalCompanion"), 1, FVector(0, 480, 90), &Final))
    {
        return Fail(OutError, TEXT("Unable to place generated Hunt start protection or extraction markers."));
    }

    TSet<FName> BoundCacheIds;
    for (AGirlSaviorLootCache* Cache : Route.LootCaches)
    {
        const bool bFinalCache = IsValid(Cache) && Cache->CacheId == HuntFinalCacheId;
        if (!IsValid(Cache) || (!bFinalCache && Cache->CacheId != HuntSupplyCacheId)
            || BoundCacheIds.Contains(Cache->CacheId) || Cache->bRequiresObjective != bFinalCache)
        {
            return Fail(OutError, TEXT("Generated Hunt requires one refuge cache and one objective-gated final cache."));
        }
        BoundCacheIds.Add(Cache->CacheId);
        const auto& Room = bFinalCache ? Final : Early;
        OriginalCacheRoomIds.Add(Cache, Cache->RequiredRoomId);
        Cache->RequiredRoomId = Room.RoomId;
        if (!MoveRoomPayload(*Cache, {}, Room, FVector(-415, 0, 0), FVector(-240, -240, 0)))
        {
            return Fail(OutError, TEXT("Unable to place a generated Hunt cache."));
        }
    }
    if (BoundCacheIds.Num() != 2)
    {
        return Fail(OutError, TEXT("The generated Hunt shell is missing a required cache."));
    }

    auto* Bounds = SpawnOwned<ATriggerBox>(World, Level, SpawnedActors, Arena.Volume->GetComponentTransform());
    auto* Box = Bounds ? Cast<UBoxComponent>(Bounds->GetCollisionComponent()) : nullptr;
    if (!Box)
    {
        return Fail(OutError, TEXT("Unable to create the marked target's arena bounds."));
    }
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Box->SetBoxExtent(Arena.Volume->GetUnscaledBoxExtent());

    const FVector TargetLocalPosition = Target->GetActorLocation() - FVector(0, 0, -10000);
    const FVector SpawnFloor = ArenaCenter + FVector(TargetLocalPosition.X, TargetLocalPosition.Y, 0);
    PlacedEnemyBindings.Add({Target, Target->FixtureRoomBounds.Get(), Target->Tags, SpawnFloor});
    Target->FixtureRoomBounds = Bounds;
    if (!PlaceTaggedGroup(*Target, TEXT("GeneratedHunt.ArenaCompanion"), 3, ArenaCenter + TargetLocalPosition))
    {
        return Fail(OutError, TEXT("Unable to place the authored Stonebreaker arena payload."));
    }
    // The shell is loaded below the floor. During multi-frame assembly the target can
    // fall relative to its static companions. Preserve their group translation, then
    // position the character at the same capsule centre checked by navigation readiness.
    if (PassageSocket)
    {
        const auto* Capsule = Target->GetCapsuleComponent();
        auto* Movement = Target->GetCharacterMovement();
        if (!Capsule || !Target->Definition || !Movement) return Fail(OutError, TEXT("Missing Hunt target movement or capsule."));
        const FVector Center = SpawnFloor + FVector(0., 0.,
            Target->Definition->CapsuleHalfHeight * Capsule->GetShapeScale() + WaveSpawnFloorGapCm);
        const double PreviousZ = Target->GetActorLocation().Z;
        Movement->StopMovementImmediately();
        if (!Target->SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics)
            || !Arena.ContainsPoint(Target->GetActorLocation()))
            return Fail(OutError, TEXT("Hunt target did not land inside its generated arena."));
        UE_LOG(LogTemp, Display, TEXT("Passage Hunt placement room=%s previousZ=%.2f centerZ=%.2f"),
            *Arena.RoomId.ToString(), PreviousZ, Center.Z);
    }
    Route.CheckpointLandmarks.Add(TEXT("ObjectiveComplete"),
        FTransform(FVector::RightVector.Rotation(), ArenaCenter + FVector(0, -740, 90)));
    Encounter.FirstRoomVolume->SetWorldLocation(Start.GetActorLocation() + FVector(-405, 0, 100));
    PlaceExitVolume(*Encounter.ExitVolume, Final, FVector(920, 680, 100));
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::PlaceReconnaissancePayloads(AGirlSaviorCombatEncounter& Encounter,
    AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatRoom& Start, const AGirlSaviorCombatRoom& Early,
    const AGirlSaviorCombatRoom& First, const AGirlSaviorCombatRoom& Second,
    const AGirlSaviorCombatRoom& Final, FText& OutError)
{
    UWorld& World = *Encounter.GetWorld();
    const ULevel& Level = *Encounter.GetLevel();
    auto& Binding = Route.FixedReconnaissanceRoute;
    if (!IsValid(Encounter.SafeArea) || !IsValid(Route.EarlyExtraction)
        || !IsValid(Route.FinalExtraction) || !IsValid(Binding.FirstLandmark) || !IsValid(Binding.SecondLandmark)
        || Binding.FirstLandmark == Binding.SecondLandmark
        || Binding.FirstLandmark->SourceId != TEXT("Reconnaissance.Borderland.Marker.First")
        || Binding.SecondLandmark->SourceId != TEXT("Reconnaissance.Borderland.Marker.Second"))
    {
        return Fail(OutError, TEXT("Generated Reconnaissance requires the saved ward, exits and both uniquely identified landmarks."));
    }
    const auto PlaceTaggedGroup = [&](AActor& Anchor, FName Tag, int32 Count, const FVector& Position,
        const AGirlSaviorCombatRoom* ReturnRoom = nullptr)
    {
        if (Anchor.GetLevel() != &Level) { return false; }
        TArray<AActor*> Companions;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (*It != &Anchor && It->GetLevel() == &Level && It->ActorHasTag(Tag))
            {
                Companions.Add(*It);
            }
        }
        return Companions.Num() == Count && (ReturnRoom
            ? MoveRoomPayload(Anchor, Companions, *ReturnRoom, Position, FVector(220, 220, 90))
            : MoveGroup(Anchor, Companions, Position));
    };
    if (!PlaceStartWard(Encounter, Start, OutError)
        || !PlaceTaggedGroup(*Route.EarlyExtraction, TEXT("GeneratedReconnaissance.EarlyCompanion"), 4,
            FVector(270, 320, 90), &Early)
        || !PlaceTaggedGroup(*Route.FinalExtraction, TEXT("GeneratedReconnaissance.FinalCompanion"), 2,
            FVector(270, 320, 90), &Final)
        || !PlaceTaggedGroup(*Binding.FirstLandmark, TEXT("GeneratedReconnaissance.FirstCompanion"), 4,
            First.GetActorLocation() + FVector(-180, 90, 90))
        || !PlaceTaggedGroup(*Binding.SecondLandmark, TEXT("GeneratedReconnaissance.SecondCompanion"), 4,
            Second.GetActorLocation() + FVector(-180, 90, 90)))
    {
        return Fail(OutError, TEXT("Unable to place a complete tagged Reconnaissance payload group."));
    }
    if (PassageSocket)
    {
        auto* Class = LoadClass<AGirlSaviorLootCache>(nullptr,
            TEXT("/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache.BP_ExpeditionLootCache_C"));
        auto* Loot = LoadObject<UGirlSaviorLootCacheDefinition>(nullptr,
            TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_Final.DA_LootCache_Final"));
        auto* Cache = Class && Loot ? SpawnOwned<AGirlSaviorLootCache>(World, *Route.GetLevel(), SpawnedActors,
            FTransform(Final.GetActorLocation() + FVector(-240,-240,0)), Class) : nullptr;
        if (!Cache) return Fail(OutError, TEXT("Missing survey reward cache."));
        Cache->CacheId = Cache->SourceId = TEXT("Reconnaissance.Borderland.FinalCache");
        Cache->RequiredRoomId = Final.RoomId;
        Cache->bRequiresObjective = true;
        Cache->CacheDefinition = Loot;
        Route.LootCaches.Add(Cache);
    }
    Route.CheckpointLandmarks.Add(Binding.FirstLandmark->SourceId,
        FTransform(FRotator::ZeroRotator, First.GetActorLocation() + FVector(-400, 90, 90)));
    Route.CheckpointLandmarks.Add(Binding.SecondLandmark->SourceId,
        FTransform(FRotator::ZeroRotator, Second.GetActorLocation() + FVector(-400, 90, 90)));
    Encounter.FirstRoomVolume->SetWorldLocation(Start.GetActorLocation() + FVector(-405, 0, 100));
    PlaceExitVolume(*Encounter.ExitVolume, Final, FVector(920, 680, 100));
    return true;
}

bool FGirlSaviorExpeditionLayoutMaterializer::MovePlayerStartToEntry()
{
    if (PassageSocket)
    {
        return false;
    }
    auto* Start = HoldingPlayerStart.Get();
    if (!Start)
    {
        return false;
    }
    FTransform Target = Start->GetActorTransform();
    MovedActors.Add({Start, Target});
    Target.SetLocation(EntryTransform.GetLocation());
    Target.SetRotation(EntryTransform.GetRotation());
    return MoveWorldTransform(*Start, Target);
}

EGirlSaviorExpeditionLayoutReadiness FGirlSaviorExpeditionLayoutMaterializer::PollPassageBuild(
    const AGirlSaviorCharacter& Pawn, FText& OutError)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(GS61_RegisterRooms);
    auto& Pending = *PendingPassageBuild;
    auto* Encounter = BoundEncounter.Get();
    auto* Route = BoundRoute.Get();
    auto* Manifest = Pending.Manifest.Get();
    if (!Encounter || !Route || !Manifest || Encounter->GetWorld() != Pawn.GetWorld()
        || !IsValid(Pending.Catalog.Get()) || !IsValid(Pending.Cube.Get())
        || SpawnedActors.ContainsByPredicate([](const auto& Actor) { return !Actor.IsValid(); }))
    {
        Fail(OutError, TEXT("The staged route no longer owns its registration inputs."));
        Reset();
        return EReadiness::Failed;
    }

    if (Pending.LastRegistrationFrame == GFrameCounter)
    {
        return EReadiness::Pending;
    }
    Pending.LastRegistrationFrame = GFrameCounter;
    const int32 RoomCount = Pending.Record.Layout.Rooms.Num();
    if (Pending.NextRoomIndex < RoomCount)
    {
        // Four rooms took up to 31 ms in the same-world walk. Do not start a second
        // variable-cost procedural room on a frame already used for registration.
        constexpr int32 RoomsPerFrame = 1;
        const int32 EndRoomIndex = FMath::Min(Pending.NextRoomIndex + RoomsPerFrame, RoomCount);
        if (!SpawnLayoutRooms(Pending.Record, *Pending.Catalog.Get(), *Encounter, *Route, *Manifest, *Pending.Cube.Get(),
                Pending.SpawnCenterHeightCm, Pending.WidestWaveRadiusCm, Pending.NextRoomIndex, EndRoomIndex,
                Pending.LiveRooms, OutError))
        {
            Reset();
            return EReadiness::Failed;
        }
        Pending.NextRoomIndex = EndRoomIndex;
        return EReadiness::Pending;
    }

    if (!FinishBuild(Pending.Record, *Pending.Catalog.Get(), *Encounter, *Route, Manifest, Pending.Cube.Get(),
            Pending.LiveRooms, OutError))
    {
        Reset();
        return EReadiness::Failed;
    }

    PendingPassageBuild.Reset();
    // Give collision and navigation another frame before checking readiness.
    return EReadiness::Pending;
}

EGirlSaviorExpeditionLayoutReadiness FGirlSaviorExpeditionLayoutMaterializer::Poll(
    const AGirlSaviorCharacter& Pawn, FText& OutError)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(GS61_Navigation);
    OutError = FText::GetEmpty();
    if (PendingPassageBuild)
    {
        return PollPassageBuild(Pawn, OutError);
    }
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
    const bool bGathering = Route && Route->FixedResourceGatheringRoute.Layout;
    UWorld* World = Pawn.GetWorld();
    const UCapsuleComponent* Capsule = Pawn.GetCapsuleComponent();
    if (!World || !Encounter || !Route || Encounter->GetWorld() != World || !Capsule
        || !IsValid(Route->GeneratedObjectiveGate) || Route->GeneratedObjectiveGate->IsOpen()
        || !IsValid(Route->GeneratedRoomLayout) || !IsValid(Encounter->SafeArea)
        || Encounter->Rooms.IsEmpty() || !IsValid(Encounter->Rooms[0])
        || !IsValid(Route->EarlyExtraction) || !IsValid(Route->FinalExtraction)
        || (bWeaponSearch && !IsValid(Route->WeaponPickup))
        || (bHunt && !IsValid(Route->MarkedHuntTarget))
        || (!bWeaponSearch && !bGathering && !bHunt && !bReconnaissance && !IsValid(Route->RescuePortal))
        || SpawnedActors.ContainsByPredicate([](const auto& Actor) { return !Actor.IsValid(); }))
    {
        return Failed(TEXT("The pending layout, pawn or closed gate is no longer available."));
    }

    // Combat adjusts individual responses. The resulting Custom profile is not a named query preset.
    const ECollisionChannel PawnChannel = Capsule->GetCollisionObjectType();
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const double Radius = Capsule->GetScaledCapsuleRadius();
    const FVector CapsuleBaseOffset(0, 0, HalfHeight + 2.5);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    FCollisionQueryParams CollisionParams(SCENE_QUERY_STAT(ExpeditionLayoutAdmission), false, &Pawn);
    const auto FloorSupported = [&](const FVector& Floor, const AActor* Occupant = nullptr)
    {
        FHitResult Hit;
        FCollisionQueryParams FloorParams = CollisionParams;
        if (Occupant)
        {
            FloorParams.AddIgnoredActor(Occupant);
        }
        FloorParams.AddIgnoredActor(Route->GeneratedObjectiveGate.Get());
        if (Route->GeneratedPuzzleGate)
        {
            FloorParams.AddIgnoredActor(Route->GeneratedPuzzleGate.Get());
        }
        return World->LineTraceSingleByChannel(Hit, Floor + FVector(0, 0, 20), Floor - FVector(0, 0, 20), PawnChannel, FloorParams, Responses)
            && Hit.ImpactNormal.Z > 0.95 && FMath::Abs(Hit.ImpactPoint.Z - Floor.Z) <= 2.0;
    };
    const auto Sweep = [&](const FVector& FirstCenter, const FVector& SecondCenter, FHitResult& Hit)
    {
        return World->SweepSingleByChannel(Hit, FirstCenter, SecondCenter, FQuat::Identity, PawnChannel, Shape, CollisionParams, Responses);
    };
    const auto CapsuleClear = [&](const FVector& Center)
    {
        return !World->OverlapBlockingTestByChannel(Center, FQuat::Identity, PawnChannel, Shape, CollisionParams, Responses);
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

    if (PassageSocket)
    {
        const FVector Inward = PassageSocket->GetRotation().GetForwardVector();
        // The resident gate is still closed. Start beyond its 20 cm half-depth and 32 cm panel pocket.
        const FVector Landing = PassageSocket->GetLocation() + Inward * (Radius + 35.0);
        FHitResult PassageSweep;
        if (!FloorSupported(Landing) || !CapsuleClear(Landing + CapsuleBaseOffset)
            || Sweep(Landing + CapsuleBaseOffset, EntryFloor + CapsuleBaseOffset, PassageSweep))
        {
            return Failed(TEXT("The interior arrival lane from the passage socket to the ward is obstructed."));
        }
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
            if (const auto* Blocking = Forward.GetActor())
                UE_LOG(LogTemp, Warning, TEXT("GS60 Blocking %s tags=%s box=%s"), *Blocking->GetPathName(),
                    *FString::JoinBy(Blocking->Tags, TEXT(","), [](FName Tag){return Tag.ToString();}),
                    *Blocking->GetComponentsBoundingBox().ToString());
            return Failed(FString::Printf(TEXT("Physical admission failed at seam %s at %s floor=%d gated=%d sealed=%d forward=%s/%s back=%s/%s."),
                *Seam.Id.ToString(), *Seam.Threshold.ToString(), bFloorSupported, Seam.bGated, Seam.bSealed,
                *GetNameSafe(Forward.GetActor()), *GetNameSafe(Forward.GetComponent()),
                *GetNameSafe(Back.GetActor()), *GetNameSafe(Back.GetComponent())));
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
    if (PassageSocket && Navigation)
    {
        bool bRegistered = false;
        for (const FNavigationBounds& Bounds : Navigation->GetNavigationBounds())
        {
            if (Bounds.Level.Get() == World->PersistentLevel && Bounds.AreaBox.IsInsideOrOn(PassageNavigationBounds))
            {
                bRegistered = true;
                break;
            }
        }
        if (!bRegistered) return Pending(LOCTEXT("PassageNavigationBounds", "Обновляем границы маршрута."));
    }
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
            return NavFailure(FString::Printf(TEXT("projection %s %s -> %s"), *Seam.Id.ToString(),
                *Seam.FirstFloor.ToString(), *Seam.SecondFloor.ToString()));
        }
        const double MaxLength = Seam.bGated ? TNumericLimits<double>::Max()
            : FVector::Dist(First.Location, Second.Location) + 120.0;
        if (HasPath(First, Second, MaxLength) == Seam.bGated || HasPath(Second, First, MaxLength) == Seam.bGated)
        {
            return NavFailure(FString::Printf(TEXT("path %s %s -> %s"), *Seam.Id.ToString(),
                *Seam.FirstFloor.ToString(), *Seam.SecondFloor.ToString()));
        }
    }

    const double FloorHeightCm = RouteToWorld.GetLocation().Z;
    const auto PayloadFloor = [FloorHeightCm](const AActor& Actor)
    {
        const FVector Position = Actor.GetActorLocation();
        return FVector(Position.X, Position.Y, FloorHeightCm);
    };
    const FVector EarlyFloor = PayloadFloor(*Route->EarlyExtraction);
    const FVector FinalFloor = PayloadFloor(*Route->FinalExtraction);
    if (bHasSmallReturnRooms && (!FloorSupported(EarlyFloor) || !FloorSupported(FinalFloor)
        || !CapsuleClear(EarlyFloor + CapsuleBaseOffset) || !CapsuleClear(FinalFloor + CapsuleBaseOffset)))
    {
        return Failed(TEXT("A return point lacks physical clearance in the small-room layout."));
    }
    if (SmallExitHearthRoom.IsValid() && (!IsValid(Route->Campfire)
        || !PathBothWays(EarlyFloor, PayloadFloor(*Route->Campfire))))
    {
        return NavFailure(TEXT("Hearth adjacent to the early return room"));
    }
    FNavLocation FinalNav;
    if (!PathBothWays(EntryLandingFloor, EarlyFloor) || !Project(FinalFloor, FinalNav)
        || HasPath(EntryEgress, FinalNav) || HasPath(FinalNav, EntryEgress))
    {
        return NavFailure(TEXT("Extraction"));
    }
    // With both gates shut the middle segment has its own connected navigation island.
    const auto* PuzzleSeam = Route->GeneratedPuzzleGate ? Seams.FindByPredicate([Route](const FSeam& Row)
        { return Row.Gate.Get() == Route->GeneratedPuzzleGate.Get(); }) : nullptr;
    if (Route->GeneratedPuzzleGate && !PuzzleSeam) { return Failed(TEXT("Missing puzzle gate seam.")); }
    const FVector ObjectiveApproach = PuzzleSeam ? PuzzleSeam->SecondFloor : EarlyFloor;
    if (bWeaponSearch)
    {
        const FVector PickupFloor = PayloadFloor(*Route->WeaponPickup);
        const auto* Seam = Seams.FindByPredicate([Route](const FSeam& Row) { return Row.Gate.Get() == Route->GeneratedObjectiveGate; });
        if (!Seam || !FloorSupported(PickupFloor) || !CapsuleClear(PickupFloor + CapsuleBaseOffset))
        {
            return Failed(TEXT("The generated weapon pickup or combat gate lacks physical clearance."));
        }
        const bool bFirstBeforeGate = PathBothWays(ObjectiveApproach, Seam->FirstFloor);
        const FVector NearGate = bFirstBeforeGate ? Seam->FirstFloor : Seam->SecondFloor;
        const FVector BeyondGate = bFirstBeforeGate ? Seam->SecondFloor : Seam->FirstFloor;
        if (!PathBothWays(ObjectiveApproach, NearGate) || !PathBothWays(BeyondGate, PickupFloor)
            || !PathBothWays(PickupFloor, FinalFloor) || PathBothWays(EarlyFloor, PickupFloor))
        {
            return NavFailure(TEXT("Weapon search pickup, gate and retreat"));
        }
        for (const auto& Cache : Route->LootCaches)
        {
            if (!IsValid(Cache) || !IsValid(Cache->InteractionVolume))
            {
                return Failed(TEXT("A generated weapon search cache lost its interaction volume."));
            }
            const FVector CacheLocation = Cache->InteractionVolume->GetComponentLocation();
            const FVector CacheFloor(CacheLocation.X, CacheLocation.Y, FloorHeightCm);
            if (!FloorSupported(CacheFloor) || !CapsuleClear(CacheFloor + CapsuleBaseOffset))
            {
                return Failed(TEXT("A generated weapon search cache lacks physical clearance."));
            }
            if (!PathBothWays(Cache->bRequiresObjective ? PickupFloor : EarlyFloor, CacheFloor))
            {
                return NavFailure(Cache->CacheId.ToString());
            }
        }
    }
    else if (bHunt)
    {
        const auto* Seam = Seams.FindByPredicate([Route](const FSeam& Row) { return Row.Gate.Get() == Route->GeneratedObjectiveGate; });
        const auto* Landmark = Route->CheckpointLandmarks.Find(TEXT("ObjectiveComplete"));
        if (!Seam || !Landmark)
        {
            return Failed(TEXT("The generated Hunt is missing its arena landmark or gate."));
        }
        const FVector ArenaFloor(Landmark->GetLocation().X, Landmark->GetLocation().Y, 0.0);
        if (!FloorSupported(ArenaFloor) || !CapsuleClear(Landmark->GetLocation()))
        {
            return Failed(TEXT("The generated Hunt arena checkpoint lacks support or clearance."));
        }
        const bool bFirstBeforeGate = PathBothWays(ArenaFloor, Seam->FirstFloor);
        const FVector NearGate = bFirstBeforeGate ? Seam->FirstFloor : Seam->SecondFloor;
        const FVector BeyondGate = bFirstBeforeGate ? Seam->SecondFloor : Seam->FirstFloor;
        if ((!Route->GeneratedPuzzleGate && !PathBothWays(EarlyFloor, ArenaFloor)) || !PathBothWays(ArenaFloor, NearGate)
            || !PathBothWays(BeyondGate, FinalFloor))
        {
            return NavFailure(TEXT("Hunt arena, retreat and finish"));
        }
        for (const auto& Cache : Route->LootCaches)
        {
            if (!IsValid(Cache) || !IsValid(Cache->InteractionVolume))
            {
                return Failed(TEXT("A generated Hunt cache lost its interaction volume."));
            }
            const FVector CacheLocation = Cache->InteractionVolume->GetComponentLocation();
            const FVector CacheFloor(CacheLocation.X, CacheLocation.Y, FloorHeightCm);
            if (!FloorSupported(CacheFloor) || !CapsuleClear(CacheFloor + CapsuleBaseOffset))
            {
                return Failed(TEXT("A generated Hunt cache lacks physical clearance."));
            }
            if (!PathBothWays(Cache->CacheId == HuntFinalCacheId ? FinalFloor : EarlyFloor, CacheFloor))
            {
                return NavFailure(Cache->CacheId.ToString());
            }
        }
    }
    if (bReconnaissance)
    {
        const auto& Binding = Route->FixedReconnaissanceRoute;
        const auto* Seam = Seams.FindByPredicate([&Binding](const FSeam& Row) { return Row.Id == Binding.FinalGateConnectionId; });
        const auto* SecondModule = Route->GeneratedRoomLayout->Rooms.FindByPredicate([&Binding](const auto& Module)
        {
            return Module->RoomInstanceId == Binding.SecondLandmarkRoomId;
        });
        if (!Seam || !SecondModule || !IsValid((*SecondModule)->CombatRoom)
            || !IsValid(Binding.FirstLandmark) || !IsValid(Binding.SecondLandmark))
        {
            return Failed(TEXT("Generated Reconnaissance lost a survey actor, room or final gate."));
        }
        const FVector NearGate = (*SecondModule)->CombatRoom->ContainsPoint(Seam->FirstFloor)
            ? Seam->FirstFloor : Seam->SecondFloor;
        const FVector BeyondGate = NearGate.Equals(Seam->FirstFloor) ? Seam->SecondFloor : Seam->FirstFloor;
        for (const auto* Landmark : {Binding.FirstLandmark.Get(), Binding.SecondLandmark.Get()})
        {
            const FVector SurveyFloor = PayloadFloor(*Landmark);
            const auto* Resume = Route->CheckpointLandmarks.Find(Landmark->SourceId);
            const FVector ResumeFloor = Resume ? FVector(Resume->GetLocation().X, Resume->GetLocation().Y, 0) : FVector::ZeroVector;
            if (!Resume || !FloorSupported(SurveyFloor) || !CapsuleClear(SurveyFloor + CapsuleBaseOffset)
                || !FloorSupported(ResumeFloor) || !CapsuleClear(Resume->GetLocation()))
            {
                return Failed(TEXT("Generated Reconnaissance survey approach or resume capsule is obstructed."));
            }
            const bool bSecond = Landmark == Binding.SecondLandmark.Get();
            const FVector Approach = bSecond ? ObjectiveApproach : EarlyFloor;
            if (!PathBothWays(Approach, SurveyFloor) || !PathBothWays(Approach, ResumeFloor)
                || !PathBothWays(ResumeFloor, SurveyFloor) || (bSecond && !PathBothWays(SurveyFloor, NearGate)))
            {
                return NavFailure(TEXT("Reconnaissance survey and retreat"));
            }
        }
        if (!PathBothWays(BeyondGate, FinalFloor))
        {
            return NavFailure(TEXT("Reconnaissance final exit"));
        }
    }
    FVector PlacedEnemyApproachFloor = EarlyFloor;
    if (Route->GeneratedPuzzleGate)
    {
        const auto* Puzzle = Route->FixedPuzzle.Get();
        const auto* Seam = Seams.FindByPredicate([Route](const FSeam& Row) { return Row.Gate.Get() == Route->GeneratedPuzzleGate.Get(); });
        if (!Puzzle || !Seam || !IsValid(Puzzle->RequestPoint) || !IsValid(Puzzle->GetSecondaryPoint()) || !IsValid(Puzzle->RewardCache))
        {
            return Failed(TEXT("The blocking puzzle's live gate and interaction points are unavailable."));
        }
        const FVector RequestFloor = PayloadFloor(*Puzzle->RequestPoint);
        FVector ActionFloor = PayloadFloor(*Puzzle->GetSecondaryPoint());
        if (Puzzle->IsStatueRequest())
        {
            using namespace GirlSavior::CapriciousDoor;
            const FVector Centre = ActionFloor;
            ActionFloor = Centre + RouteToWorld.TransformVectorNoScale(PrintOffset(0));
            for (int32 Index = 0; Index < PrintCount; ++Index)
            {
                const FVector Floor = Centre + RouteToWorld.TransformVectorNoScale(PrintOffset(Index));
                const FVector Next = Centre + RouteToWorld.TransformVectorNoScale(PrintOffset((Index + 1) % PrintCount));
                if (!FloorSupported(Floor) || !CapsuleClear(Floor + CapsuleBaseOffset)
                    || !CapsuleClear((Floor + Next) * .5 + CapsuleBaseOffset) || !PathBothWays(Floor, Next))
                {
                    return NavFailure(TEXT("Capricious Door footprint ring"));
                }
            }
        }
        if (Puzzle->IsRunawayKey())
        {
            using namespace GirlSavior::RunawayKey;
            for (const FVector& Local : {FirstExit, SecondCorner, FVector(500, 220, 0), Path[1], Path[2]})
            {
                const FVector Floor = Puzzle->GetActorTransform().TransformPosition(Local);
                if (!FloorSupported(Floor) || !CapsuleClear(Floor + CapsuleBaseOffset) || !PathBothWays(RequestFloor, Floor))
                {
                    return NavFailure(TEXT("Runaway Key shortcuts"));
                }
            }
        }
        const bool bFirstIsApproach = PathBothWays(RequestFloor, Seam->FirstFloor);
        const FVector ApproachFloor = bFirstIsApproach ? Seam->FirstFloor : Seam->SecondFloor;
        const FVector BeyondGateFloor = bFirstIsApproach ? Seam->SecondFloor : Seam->FirstFloor;
        const FVector ObjectiveFloor = bHunt ? PayloadFloor(*Route->MarkedHuntTarget)
            : bWeaponSearch || bGathering || bReconnaissance ? ObjectiveApproach : PayloadFloor(*Route->RescuePortal);
        if (!PathBothWays(EntryLandingFloor, RequestFloor) || !PathBothWays(EarlyFloor, RequestFloor)
            || !PathBothWays(RequestFloor, ApproachFloor) || !PathBothWays(RequestFloor, ActionFloor)
            || !PathBothWays(RequestFloor, PayloadFloor(*Puzzle->RewardCache))
            || !PathBothWays(BeyondGateFloor, ObjectiveFloor) || PathBothWays(EntryLandingFloor, ObjectiveFloor))
        {
            return NavFailure(TEXT("Puzzle gate, approach or retreat"));
        }
        PlacedEnemyApproachFloor = BeyondGateFloor;
    }
    if (bWeaponSearch || bHunt || bReconnaissance)
    {
        for (const auto& Binding : PlacedEnemyBindings)
        {
            const auto* Enemy = Binding.Enemy.Get();
            const auto* EnemyCapsule = Enemy ? Enemy->GetCapsuleComponent() : nullptr;
            if (!EnemyCapsule || !Enemy->Definition)
            {
                return Failed(TEXT("A placed enemy on the generated route is missing."));
            }
            auto EnemyCollisionParams = CollisionParams;
            EnemyCollisionParams.AddIgnoredActor(Enemy);
            const double EnemyCapsuleScale = EnemyCapsule->GetShapeScale();
            const double EnemyCapsuleHalfHeight = Enemy->Definition->CapsuleHalfHeight * EnemyCapsuleScale;
            const FVector SpawnCenter = Binding.SpawnFloor + FVector(0, 0, EnemyCapsuleHalfHeight + WaveSpawnFloorGapCm);
            const bool bFloorSupported = FloorSupported(Binding.SpawnFloor, Enemy);
            const bool bBlocked = World->OverlapBlockingTestByChannel(SpawnCenter, FQuat::Identity,
                EnemyCapsule->GetCollisionObjectType(),
                FCollisionShape::MakeCapsule(Enemy->Definition->CapsuleRadius * EnemyCapsuleScale, EnemyCapsuleHalfHeight),
                EnemyCollisionParams,
                FCollisionResponseParams(EnemyCapsule->GetCollisionResponseToChannels()));
            if (!bFloorSupported || bBlocked)
            {
                return Failed(FString::Printf(TEXT("Generated route enemy %s at %s failed readiness: floor=%d blocked=%d."),
                    *Enemy->GetName(), *Binding.SpawnFloor.ToCompactString(), bFloorSupported, bBlocked));
            }
            if (!PathBothWays(PlacedEnemyApproachFloor, Binding.SpawnFloor)
                && !(PuzzleSeam && PathBothWays(EarlyFloor, Binding.SpawnFloor)))
            {
                return NavFailure(Enemy->GetName());
            }
        }
    }
    else if (bGathering)
    {
        const auto& Binding = Route->FixedResourceGatheringRoute;
        const auto* FinalSeam = Seams.FindByPredicate([&Binding](const FSeam& Seam) { return Seam.Id == Binding.FinalGateConnectionId; });
        const auto* FinalRoom = Route->GeneratedRoomLayout->Rooms.FindByPredicate([&Binding](const auto& Module)
        {
            return Module->RoomInstanceId == Binding.FinalRoomId;
        });
        if (!FinalSeam || !FinalRoom || !(*FinalRoom)->CombatRoom)
        {
            return Failed(TEXT("The generated Gathering final gate or room is unavailable."));
        }
        const FVector FinalLanding = (*FinalRoom)->CombatRoom->ContainsPoint(FinalSeam->FirstFloor)
            ? FinalSeam->FirstFloor : FinalSeam->SecondFloor;
        if (!PathBothWays(FinalLanding, FinalFloor))
        {
            return NavFailure(TEXT("Gathering final exit"));
        }
        for (const auto& Cache : Route->LootCaches)
        {
            if (!IsValid(Cache) || !IsValid(Cache->InteractionVolume))
            {
                return Failed(TEXT("A generated Gathering cache lost its interaction volume."));
            }
            const FVector CacheLocation = Cache->InteractionVolume->GetComponentLocation();
            const FVector CacheFloor(CacheLocation.X, CacheLocation.Y, FloorHeightCm);
            if (!FloorSupported(CacheFloor) || !CapsuleClear(CacheFloor + CapsuleBaseOffset))
            {
                return Failed(TEXT("A generated Gathering cache is missing floor support or interaction clearance."));
            }
            const FVector Approach = Cache->RequiredRoomId == Binding.FinalRoomId ? FinalLanding
                : Cache->RequiredRoomId == Binding.SharedCacheRoomId ? ObjectiveApproach : EarlyFloor;
            if (!PathBothWays(Approach, CacheFloor))
            {
                return NavFailure(Cache->CacheId.ToString());
            }
        }
    }
    else if (!Route->GeneratedPuzzleGate && (!PathBothWays(EntryLandingFloor, PayloadFloor(*Route->RescuePortal))
        || !PathBothWays(PayloadFloor(*Route->RescuePortal), EarlyFloor)))
    {
        return NavFailure(TEXT("Rescue.Liora"));
    }
    if (const auto* Puzzle = Route->FixedSidePuzzle.Get())
    {
        const FVector Bypass = Puzzle->GetActorLocation();
        if (!IsValid(Puzzle->ShowPoint) || !IsValid(Puzzle->HintPoint) || !IsValid(Puzzle->RewardCache)
            || !PathBothWays(EntryLandingFloor, Bypass) || !PathBothWays(Bypass, PayloadFloor(*Puzzle->ShowPoint))
            || !PathBothWays(Bypass, PayloadFloor(*Puzzle->HintPoint)) || !PathBothWays(Bypass, PayloadFloor(*Puzzle->RewardCache))
            || !Algo::AllOf(Puzzle->Plates, [&](const auto& Plate)
                { return IsValid(Plate) && PathBothWays(Bypass, PayloadFloor(*Plate)); }))
        {
            return NavFailure(TEXT("Musical Plates pocket"));
        }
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
        const bool bFinite = !Combat.FiniteEncounterRoles.IsEmpty();
        const int32 RequiredSlots = bFinite ? 1 : FMath::Max(1, Combat.GeneratedMaximumGroupSize);
        const TConstArrayView<EGirlSaviorEnemyRole> ClearanceRoles = bFinite
            ? TConstArrayView<EGirlSaviorEnemyRole>(Combat.FiniteEncounterRoles) : MakeArrayView(WaveRoles);
        const TConstArrayView<FVector> ApproachLandings = bFinite && !Room.OpenLandingFloors.IsEmpty()
            ? TConstArrayView<FVector>(Room.OpenLandingFloors) : MakeArrayView(&Destination, 1);
        TArray<int32, TInlineAllocator<4>> UsableBanksPerLanding;
        UsableBanksPerLanding.Init(0, ApproachLandings.Num());
        for (const FGirlSaviorWaveEntrance& Bank : Combat.Entrances)
        {
            int32 ClearSlots = 0;
            TArray<int32, TInlineAllocator<4>> UsableSlotsPerLanding;
            UsableSlotsPerLanding.Init(0, ApproachLandings.Num());
            for (const FTransform& Slot : Bank.Slots)
            {
                const FTransform SpawnTransform = Slot * Combat.GetActorTransform();
                const FVector Center = SpawnTransform.GetLocation();
                const FVector Floor(Center.X, Center.Y, Combat.GetActorLocation().Z);
                const bool bWaveCapsulesClear = Algo::AllOf(ClearanceRoles, [&](const EGirlSaviorEnemyRole Role)
                {
                    const auto* Defaults = Encounter->GetEnemyDefaults(Role);
                    return Defaults && GirlSaviorWaveSpatial::IsSlotClear(*Encounter, *Defaults, SpawnTransform);
                });
                if (!bWaveCapsulesClear)
                {
                    continue;
                }
                ++ClearSlots;
                for (int32 Index = 0; Index < ApproachLandings.Num(); ++Index)
                {
                    const FVector& Landing = ApproachLandings[Index];
                    if ((!bFinite || FVector::Dist2D(Floor, Landing) >= Encounter->WaveSettings->MinimumApproachDistance)
                        && PathBothWays(Floor, Landing))
                    {
                        ++UsableSlotsPerLanding[Index];
                    }
                }
            }
            ClearBanks += ClearSlots >= RequiredSlots ? 1 : 0;
            for (int32 Index = 0; Index < ApproachLandings.Num(); ++Index)
            {
                UsableBanksPerLanding[Index] += UsableSlotsPerLanding[Index] >= RequiredSlots ? 1 : 0;
            }
        }
        const int32 RequiredBanks = bWeaponSearch && !bFinite ? 0
            : FMath::Max(Room.RequiredClosedGateApproaches, Combat.bAllowsReinforcements ? 1 : 0);
        if (ClearBanks < RequiredBanks)
        {
            return Failed(FString::Printf(TEXT("Enemy capsules lack spawn clearance or floor support in %s."), *Combat.RoomId.ToString()));
        }
        if (UsableBanksPerLanding.ContainsByPredicate([RequiredBanks](int32 Count) { return Count < RequiredBanks; }))
        {
            return NavFailure(Combat.RoomId.ToString());
        }
    }
    return EReadiness::Ready;
}

void FGirlSaviorExpeditionLayoutMaterializer::Reset()
{
    PendingPassageBuild.Reset();
    if (auto* Encounter = BoundEncounter.Get())
    {
        Encounter->PlacedEnemies.RemoveAll([&](const auto& Enemy) { return SpawnedActors.Contains(Enemy.Get()); });
        Encounter->Rooms.Reset();
        Encounter->bWavesEnabled = false;
        if (IsValid(Encounter->FirstRoomVolume))
        {
            Encounter->FirstRoomVolume->SetRelativeTransform(OriginalFirstRoomVolumeTransform);
        }
        if (IsValid(Encounter->ExitVolume))
        {
            Encounter->ExitVolume->SetRelativeTransform(OriginalExitVolumeTransform);
            Encounter->ExitVolume->SetBoxExtent(OriginalExitVolumeExtent);
        }
    }
    if (auto* Route = BoundRoute.Get())
    {
        if (SpawnedActors.Contains(Route->FixedResourceGatheringRoute.Layout.Get()))
        {
            Route->ClearGeneratedGatheringBinding();
        }
        if (bReconnaissance)
        {
            auto& Binding = Route->FixedReconnaissanceRoute;
            Binding.Layout = OriginalReconnaissanceLayout.Get();
            Binding.EarlyHubRoomId = OriginalReconnaissanceEarlyRoomId;
            Binding.FirstLandmarkRoomId = OriginalReconnaissanceFirstRoomId;
            Binding.SecondLandmarkRoomId = OriginalReconnaissanceSecondRoomId;
            Binding.FinalGateConnectionId = OriginalReconnaissanceGateId;
            Route->CheckpointLandmarks = OriginalReconnaissanceCheckpointLandmarks;
        }
        Route->GeneratedRoomLayout = nullptr;
        Route->GeneratedNavigationFork = {};
        Route->GeneratedNavigationMerge = {};
        Route->GeneratedObjectiveGate = nullptr;
        Route->LootCaches.RemoveAll([&](const auto& Cache) { return SpawnedActors.Contains(Cache.Get()); });
        if (Route->FixedPuzzle || Route->FixedSidePuzzle)
        {
            Route->FixedPuzzle = nullptr;
            Route->FixedSidePuzzle = nullptr;
            Route->SidePuzzleEntrancePreview = nullptr;
        }
        Route->PendingSideCheckpointRoom = NAME_None;
        Route->FloorTrialReward.Reset();
        Route->RuntimeFloor.Reset();
        Route->RuntimeSlime.Reset();
        Route->RuntimeSlipperyFloor.Reset();
        Route->RuntimeDuckCurse.Reset();
        Route->RuntimeRollingBoulder.Reset();
        Route->SideChallenges.Reset();
        Route->ClearRuntimeCampfireBindings();
        Route->GeneratedPuzzleGate = nullptr;
        Route->ActiveRescueWaveProfile = OriginalActiveRescueProfile.Get();
        if (bHunt)
        {
            Route->CheckpointLandmarks.Remove(TEXT("ObjectiveComplete"));
        }
    }
    for (const auto& [WeakCache, RoomId] : OriginalCacheRoomIds)
    {
        if (auto* Cache = WeakCache.Get())
        {
            Cache->RequiredRoomId = RoomId;
        }
    }
    for (const auto& Binding : PlacedEnemyBindings)
    {
        if (auto* Enemy = Binding.Enemy.Get())
        {
            Enemy->FixtureRoomBounds = Binding.OriginalFixtureRoomBounds.Get();
            Enemy->Tags = Binding.OriginalTags;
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
    if (auto* Route = BoundRoute.Get())
    {
        Route->PassageRoot = FTransform::Identity;
    }
    BoundEncounter.Reset();
    BoundRoute.Reset();
    SmallExitHearthRoom.Reset();
    bHasSmallReturnRooms = false;
    OriginalActiveRescueProfile.Reset();
    HoldingPlayerStart.Reset();
    PassageSocket.Reset();
    RouteToWorld = FTransform::Identity;
    SpawnedActors.Reset();
    MovedActors.Reset();
    PlacedEnemyBindings.Reset();
    OriginalCacheRoomIds.Reset();
    Seams.Reset();
    Rooms.Reset();
    EntryTransform = FTransform::Identity;
    EntryLandingFloor = FVector::ZeroVector;
    OriginalReconnaissanceLayout.Reset();
    OriginalReconnaissanceCheckpointLandmarks.Reset();
    bReconnaissance = false;
    bWeaponSearch = false;
    bHunt = false;
}

#undef LOCTEXT_NAMESPACE
