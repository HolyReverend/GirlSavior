#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "AIController.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camera/GirlSaviorCameraSettings.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Containers/Ticker.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionFixtureGate.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/EngineVersion.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "SceneView.h"
#include "Slate/SceneViewport.h"
#include "UObject/Package.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorRoomConnectionProbe, Log, All);

namespace
{
constexpr TCHAR FixtureMap[] = TEXT("/Game/Maps/TestMaps/ExpeditionRoomConnections");
constexpr TCHAR FixtureStandard[] = TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionRoomConnectionStandard.DA_ExpeditionRoomConnectionStandard");
const FVector ArchThreshold(800, 0, 0);
const FVector GateThreshold(1400, 400, 0);
const FVector GateApproach(1400, 130, 0);
const FVector TurnedApproach(1400, 800, 0);
constexpr double FixtureOpeningHalfWidthCm = 170.0;

enum class ERoomProbeStep : uint8
{
    Startup, ClosedNav, NormalWalk, BlockedWalk, CaptureClosed, OpenKey, OpenNav, CaptureOpen, CrossSeams,
    PrepareClose, CloseKey, ReclosedNav, HoldClosed, ReopenKey, ReopenNav, ResumePursuit,
    PrepareWarning, WaitForWarning, SidestepWarning, Reload, ReloadNav
};

struct FRoomCrossing
{
    const TCHAR* Label;
    FVector Threshold;
    FVector Direction;
    FVector Start;
    FVector Finish;
    FVector PursuerStart;
};

const FRoomCrossing OpenCrossings[] = {
    {TEXT("ArchEastCenter"), ArchThreshold, {1, 0, 0}, {560, 0, 0}, {1110, 0, 0}, {350, 0, 0}},
    {TEXT("ArchWestDiagonal"), ArchThreshold, {-1, 0, 0}, {1050, 88, 0}, {490, -88, 0}, {1310, 105, 0}},
    {TEXT("ArchEastJamb"), ArchThreshold, {1, 0, 0}, {540, 110, 0}, {1140, 110, 0}, {340, 110, 0}},
    {TEXT("GateNorthCenter"), GateThreshold, {0, 1, 0}, {1400, 160, 0}, {1400, 800, 0}, {1400, -145, 0}},
    {TEXT("GateSouthDiagonal"), GateThreshold, {0, -1, 0}, {1488, 690, 0}, {1312, 130, 0}, {1488, 1020, 0}},
    {TEXT("GateNorthJamb"), GateThreshold, {0, 1, 0}, {1510, 125, 0}, {1510, 810, 0}, {1510, -125, 0}},
};

struct FBlockedWalk
{
    const TCHAR* Label;
    FVector Start;
    FVector End;
    double WallOrGateDepthCm;
};

const FBlockedWalk BlockedWalks[] = {
    {TEXT("ClosedGateFromB1Center"), {1400, 150, 0}, {1400, 650, 0}, 20},
    {TEXT("ClosedGateFromA2Center"), {1400, 650, 0}, {1400, 150, 0}, 20},
    {TEXT("ClosedGateFromB1Jamb"), {1510, 150, 0}, {1510, 650, 0}, 20},
    {TEXT("ClosedGateFromA2Jamb"), {1290, 650, 0}, {1290, 150, 0}, 20},
    {TEXT("CapA1WestWalk"), {-550, 0, 0}, {-1050, 0, 0}, 40},
    {TEXT("CapA2WestWalk"), {1400, 1750, 0}, {1400, 2250, 0}, 40},
};

bool FinishRoomProbe(bool bPassed, const FString& Detail)
{
    UE_LOG(LogGirlSaviorRoomConnectionProbe, Display, TEXT("12D ROOMS RESULT %s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Detail);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("RoomConnectionPackageProbe"));
    return false;
}

void RoomCasePassed(const TCHAR* Case, const FString& Detail)
{
    UE_LOG(LogGirlSaviorRoomConnectionProbe, Display, TEXT("12D ROOMS CASE %s PASS %s"), Case, *Detail);
}

template <typename ActorType>
ActorType* FindOnlyRoomProbeActor(UWorld& World)
{
    TActorIterator<ActorType> Actors(&World);
    ActorType* Found = Actors ? *Actors : nullptr;
    if (Found)
    {
        ++Actors;
    }
    return Actors ? nullptr : Found;
}

bool HasSingleLink(const AGirlSaviorCombatRoom& From, const AGirlSaviorCombatRoom& To,
    const AGirlSaviorCombatDoor* Door)
{
    int32 MatchingNeighbors = 0;
    for (const FGirlSaviorRoomLink& Link : From.Neighbors)
    {
        if (Link.Room.Get() == &To)
        {
            if (Link.Door.Get() != Door)
            {
                return false;
            }
            ++MatchingNeighbors;
        }
    }
    return MatchingNeighbors == 1;
}

double SignedSeamDistance(const FVector& Position, const FVector& Threshold, const FVector& Direction)
{
    return FVector::DotProduct(Position - Threshold, Direction);
}

bool StageCharacter(ACharacter& Character, FVector Position)
{
    if (auto* AI = Cast<AAIController>(Character.GetController()))
    {
        AI->StopMovement();
    }
    Position.Z = Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0;
    Character.GetCharacterMovement()->StopMovementImmediately();
    return Character.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics)
        || Character.GetActorLocation().Equals(Position, 0.1);
}

bool SendGameKey(AGirlSaviorPlayerController& Controller, const FKey& Key, EInputEvent Event)
{
    const auto* Player = Controller.GetLocalPlayer();
    auto* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
    if (!Viewport)
    {
        return false;
    }
    Controller.InputKey(FInputKeyEventArgs(Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
    return true;
}

bool WalkTo(AGirlSaviorPlayerController& Controller, const FVector& Destination)
{
    const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller.PlayerCameraManager);
    auto* Input = Cast<UEnhancedPlayerInput>(Controller.PlayerInput);
    const auto* MoveAction = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
    if (!Camera || !Input || !MoveAction || !Controller.CanUseGameplayInput())
    {
        return false;
    }
    const FVector Offset = Destination - Controller.GetPawn()->GetActorLocation();
    const FVector Direction = Offset.GetSafeNormal2D();
    const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
        FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
    Input->InjectInputForAction(MoveAction, FInputActionValue(Intent));
    return true;
}

bool CrossesOpening(const FVector& Start, const FVector& End, const FVector& Threshold, const FVector& Direction,
    double CapsuleRadiusCm)
{
    const double StartDistance = SignedSeamDistance(Start, Threshold, Direction);
    const double EndDistance = SignedSeamDistance(End, Threshold, Direction);
    if (StartDistance >= 0.0 || EndDistance < 0.0)
    {
        return false;
    }
    const FVector Crossing = FMath::Lerp(Start, End, -StartDistance / (EndDistance - StartDistance));
    const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Direction);
    const double LateralDistanceCm = FMath::Abs(FVector::DotProduct(Crossing - Threshold, Tangent));
    return LateralDistanceCm + CapsuleRadiusCm <= FixtureOpeningHalfWidthCm + 0.5;
}

bool ReadLivePath(const AGirlSaviorEnemyCharacter& Enemy, const FVector& Threshold, const FVector& Direction,
    FString& Detail)
{
    const auto* AI = Cast<AAIController>(Enemy.GetController());
    const auto* Following = AI ? AI->GetPathFollowingComponent() : nullptr;
    const FNavPathSharedPtr Path = Following ? Following->GetPath() : nullptr;
    if (!Path || Following->GetStatus() != EPathFollowingStatus::Moving || !Path->IsValid() || Path->IsPartial())
    {
        return false;
    }
    const auto& Points = Path->GetPathPoints();
    const float Radius = Enemy.GetCapsuleComponent()->GetScaledCapsuleRadius();
    for (int32 Index = 1; Index < Points.Num(); ++Index)
    {
        if (CrossesOpening(Points[Index - 1].Location, Points[Index].Location, Threshold, Direction, Radius))
        {
            Detail = FString::Printf(TEXT("live_complete_path_points=%d from=%s to=%s crosses_opening=1"), Points.Num(),
                *Points[0].Location.ToCompactString(), *Points.Last().Location.ToCompactString());
            return true;
        }
    }
    return false;
}

TOptional<bool> HasCompleteRoomPath(UWorld& World, AGirlSaviorEnemyCharacter& Enemy, const FVector& Start, const FVector& End)
{
    auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
    FNavLocation ProjectedStart;
    FNavLocation ProjectedEnd;
    const FVector Extent(45, 45, 125);
    if (!Nav || !Nav->ProjectPointToNavigation(Start, ProjectedStart, Extent)
        || !Nav->ProjectPointToNavigation(End, ProjectedEnd, Extent))
    {
        return {};
    }
    const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(
        &World, ProjectedStart.Location, ProjectedEnd.Location, &Enemy);
    return Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= 2;
}

FCollisionQueryParams MakeRoomCollisionQuery(const ACharacter& Hero, const ACharacter& Enemy)
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RoomConnectionPackageProbe), false, &Hero);
    Query.AddIgnoredActor(&Enemy);
    return Query;
}

struct FRoomProbeActors
{
    UWorld& World;
    AGirlSaviorPlayerController& Controller;
    AGirlSaviorCharacter& Hero;
    AGirlSaviorCombatEncounter& Encounter;
    AGirlSaviorEnemyCharacter& Enemy;
    AGirlSaviorRoomConnectionFixtureGate& Gate;
    AGirlSaviorRoomConnectionLayout& Layout;
};

bool CheckCollisionLane(const FRoomProbeActors& Actors, const FVector& Start, const FVector& End,
    const AActor* ExpectedBlocker, bool bSweepPawn, FString& Detail)
{
    const auto Query = MakeRoomCollisionQuery(Actors.Hero, Actors.Enemy);
    const auto& Capsule = *Actors.Hero.GetCapsuleComponent();
    FCollisionResponseParams ProjectileResponses;
    ProjectileResponses.CollisionResponse.SetAllChannels(ECR_Ignore);
    ProjectileResponses.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
    ProjectileResponses.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Block);
    const FVector ProjectileHeight(0, 0, 150);
    for (const ECollisionChannel Channel : {ECC_Pawn, GirlSaviorCombatChannels::HeroProjectile,
        GirlSaviorCombatChannels::EnemyProjectile, GirlSaviorCombatChannels::Occluder})
    {
        FHitResult Hit;
        bool bBlocked = false;
        if (Channel == ECC_Pawn && bSweepPawn)
        {
            const FVector CapsuleHeight(0, 0, Capsule.GetScaledCapsuleHalfHeight() + 2.0);
            bBlocked = Actors.World.SweepSingleByChannel(Hit, Start + CapsuleHeight, End + CapsuleHeight,
                Capsule.GetComponentQuat(), Capsule.GetCollisionObjectType(), Capsule.GetCollisionShape(), Query,
                FCollisionResponseParams(Capsule.GetCollisionResponseToChannels()));
        }
        else if (Channel == GirlSaviorCombatChannels::HeroProjectile || Channel == GirlSaviorCombatChannels::EnemyProjectile)
        {
            bBlocked = Actors.World.SweepSingleByChannel(Hit, Start + ProjectileHeight, End + ProjectileHeight,
                FQuat::Identity, Channel, FCollisionShape::MakeSphere(6.0f), Query, ProjectileResponses);
        }
        else
        {
            bBlocked = Actors.World.LineTraceSingleByChannel(Hit, Start + ProjectileHeight, End + ProjectileHeight, Channel, Query);
        }
        if (bBlocked != (ExpectedBlocker != nullptr)
            || (bBlocked && (Hit.bStartPenetrating || Hit.GetActor() != ExpectedBlocker)))
        {
            Detail = FString::Printf(TEXT("channel=%d start=%s end=%s hit=%s component=%s expected=%s"),
                static_cast<int32>(Channel), *Start.ToCompactString(), *End.ToCompactString(),
                *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()), *GetNameSafe(ExpectedBlocker));
            return false;
        }
    }
    return true;
}

bool CheckGateCollision(const FRoomProbeActors& Actors, bool bOpen, FString& Detail)
{
    for (const double Side : {-1.0, 1.0})
    {
        const FVector Approach = FVector::RightVector * (Side * 100.0);
        for (const double LateralCm : {-160.0, 0.0, 160.0})
        {
            const FVector Lane = GateThreshold + FVector(LateralCm, 0, 0);
            if (!CheckCollisionLane(Actors, Lane + Approach, Lane - Approach, bOpen ? nullptr : &Actors.Gate,
                LateralCm == 0.0, Detail))
            {
                return false;
            }
        }
    }
    return true;
}

bool RunControlledShot(const FRoomProbeActors& Actors, const FVector& Start, const FVector& End,
    EGirlSaviorFaction Faction, bool bExpectedImpact, FString& Detail)
{
    FGirlSaviorProjectileLaunch Launch;
    Launch.Radius = 6.0f;
    Launch.Speed = 1400.0f;
    Launch.MaxDistance = FVector::Dist(Start, End);
    Launch.Damage.SourceFaction = Faction;
    Launch.Damage.Origin = Start + FVector(0, 0, 150);
    Launch.Damage.Physical = 1.0f;
    Launch.Damage.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
    Launch.Damage.AttackId = Actors.Encounter.AllocateAttackId();
    AActor& Owner = Faction == EGirlSaviorFaction::Hero ? static_cast<AActor&>(Actors.Hero) : Actors.Enemy;
    Launch.Damage.Instigator = &Owner;
    if (Faction == EGirlSaviorFaction::Enemy
        && !Actors.Encounter.TryAcquireDangerousAttack(Launch.Damage.AttackId, Owner))
    {
        Detail = TEXT("controlled shot could not reserve the enemy attack slot");
        return false;
    }

    const auto Completion = MakeShared<TOptional<EGirlSaviorProjectileCompletion>>();
    auto* Projectile = AGirlSaviorTestProjectile::SpawnCombatProjectile(Actors.World,
        AGirlSaviorTestProjectile::StaticClass(), &Owner, (End - Start).GetSafeNormal(), Launch, Actors.Encounter, &Owner,
        FGirlSaviorProjectileCompleted::FDelegate::CreateLambda([Completion](AGirlSaviorTestProjectile*,
            EGirlSaviorProjectileCompletion Reason) { *Completion = Reason; }));
    if (IsValid(Projectile) && !Completion->IsSet())
    {
        // Run the production sweep deterministically while both participants are out of the lane.
        Projectile->Tick(Launch.MaxDistance / Launch.Speed + 0.05f);
    }
    const auto Expected = bExpectedImpact ? EGirlSaviorProjectileCompletion::Impact : EGirlSaviorProjectileCompletion::RangeExpired;
    const bool bPassed = Completion->IsSet() && Completion->GetValue() == Expected;
    if (IsValid(Projectile))
    {
        Projectile->Destroy();
    }
    if (Faction == EGirlSaviorFaction::Enemy)
    {
        Actors.Encounter.ReleaseDangerousAttack(Launch.Damage.AttackId, Owner);
    }
    if (!bPassed)
    {
        Detail = FString::Printf(TEXT("shot faction=%d start=%s end=%s completion=%d expected=%d"),
            static_cast<int32>(Faction), *Start.ToCompactString(), *End.ToCompactString(),
            Completion->IsSet() ? static_cast<int32>(Completion->GetValue()) : -1, static_cast<int32>(Expected));
    }
    return bPassed;
}

bool CheckControlledShots(const FRoomProbeActors& Actors, const FVector& Threshold, const FVector& Normal,
    bool bExpectedImpact, FString& Detail)
{
    const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Normal);
    for (const double Side : {-1.0, 1.0})
    {
        for (const double LateralCm : {-160.0, 0.0, 160.0})
        {
            const FVector Lane = Threshold + Tangent * LateralCm;
            for (const auto Faction : {EGirlSaviorFaction::Hero, EGirlSaviorFaction::Enemy})
            {
                if (!RunControlledShot(Actors, Lane + Normal * (Side * 100.0),
                    Lane - Normal * (Side * 100.0), Faction, bExpectedImpact, Detail))
                {
                    return false;
                }
            }
        }
    }
    return true;
}

bool CheckCookedMarkers(const FRoomProbeActors& Actors, FString& Detail)
{
    const auto Query = MakeRoomCollisionQuery(Actors.Hero, Actors.Enemy);
    const auto& Capsule = *Actors.Hero.GetCapsuleComponent();
    const FCollisionResponseParams Responses(Capsule.GetCollisionResponseToChannels());
    int32 MarkerCount = 0;
    for (const auto& Room : Actors.Layout.Rooms)
    {
        for (const auto& Opening : Room->Openings)
        {
            if (!Opening.bAllowsEntry)
            {
                continue;
            }
            const FVector Entry = (Opening.EntryTransformLocal * Room->GetActorTransform()).GetLocation();
            const FVector Start = Entry + FVector(0, 0, 4);
            FHitResult Floor;
            if (!Room->CombatRoom->ContainsPoint(Entry)
                || !Actors.World.SweepSingleByChannel(Floor, Start, Entry - FVector(0, 0, 5),
                    Capsule.GetComponentQuat(), Capsule.GetCollisionObjectType(), Capsule.GetCollisionShape(), Query, Responses)
                || Floor.bStartPenetrating || !Actors.Hero.GetCharacterMovement()->IsWalkable(Floor)
                || FMath::Abs(Floor.Location.Z - Entry.Z) > 0.1)
            {
                Detail = FString::Printf(TEXT("invalid entry=%s.%s pos=%s hit=%s"),
                    *Room->RoomInstanceId.ToString(), *Opening.OpeningId.ToString(),
                    *Entry.ToCompactString(), *GetNameSafe(Floor.GetActor()));
                return false;
            }
            ++MarkerCount;
        }
    }
    Detail = FString::Printf(TEXT("entry_markers=%d hero_radius_cm=%.1f hero_half_height_cm=%.1f"),
        MarkerCount, Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight());
    return MarkerCount == 6;
}

bool CheckCaps(const FRoomProbeActors& Actors, FString& Detail)
{
    for (const auto& Cap : Actors.Layout.WallCaps)
    {
        const bool bStraight = Cap.Opening.RoomInstanceId == TEXT("Connections.A1");
        const FVector Threshold = bStraight ? FVector(-800, 0, 0) : FVector(1400, 2000, 0);
        const FVector Normal = bStraight ? -FVector::ForwardVector : FVector::RightVector;
        const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Normal);
        for (const double Side : {-1.0, 1.0})
        {
            const FVector Approach = Normal * (Side * 100.0);
            for (const double LateralCm : {-160.0, 0.0, 160.0})
            {
                const FVector Lane = Threshold + Tangent * LateralCm;
                if (!CheckCollisionLane(Actors, Lane + Approach, Lane - Approach, Cap.WallActor.Get(),
                    LateralCm == 0.0, Detail))
                {
                    return false;
                }
            }
        }
        if (!CheckControlledShots(Actors, Threshold, Normal, true, Detail))
        {
            return false;
        }
        auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&Actors.World);
        FNavLocation Inside, Outside;
        if (!Nav || !Nav->ProjectPointToNavigation(Threshold - Normal * 130.0, Inside, FVector(45, 45, 125))
            || Nav->ProjectPointToNavigation(Threshold + Normal * 100.0, Outside, FVector(45, 45, 125)))
        {
            Detail = TEXT("cap must have walkable navigation inside and no projected landing outside");
            return false;
        }
        RoomCasePassed(bStraight ? TEXT("CapA1WestChannels") : TEXT("CapA2WestChannels"),
            TEXT("opposite_faces=2 lanes=3 pawn_sight_and_both_projectiles=blocked inside_nav=projected outside_nav=absent"));
    }

    // A1 and A2 touch along A2's west edge without a paired opening.
    const FVector UnlinkedInsideA1(700, 500, 0);
    const FVector UnlinkedInsideA2(900, 500, 0);
    const auto Query = MakeRoomCollisionQuery(Actors.Hero, Actors.Enemy);
    FHitResult Hit;
    const FVector Chest(0, 0, 150);
    if (!Actors.World.LineTraceSingleByChannel(Hit, UnlinkedInsideA1 + Chest, UnlinkedInsideA2 + Chest,
        GirlSaviorCombatChannels::Occluder, Query))
    {
        Detail = TEXT("sight escaped across the touching unlinked boundary");
        return false;
    }
    const auto& Capsule = *Actors.Hero.GetCapsuleComponent();
    const FVector CapsuleHeight(0, 0, Capsule.GetScaledCapsuleHalfHeight() + 2.0);
    if (!Actors.World.SweepSingleByChannel(Hit, UnlinkedInsideA1 + CapsuleHeight, UnlinkedInsideA2 + CapsuleHeight,
        Capsule.GetComponentQuat(), Capsule.GetCollisionObjectType(), Capsule.GetCollisionShape(), Query,
        FCollisionResponseParams(Capsule.GetCollisionResponseToChannels())))
    {
        Detail = TEXT("hero capsule escaped across the touching unlinked boundary");
        return false;
    }
    RoomCasePassed(TEXT("UnlinkedA1A2Boundary"), TEXT("direct_capsule_and_sight=blocked"));
    return true;
}

class FRoomConnectionPackageProbe
{
public:
    FRoomConnectionPackageProbe(FIntPoint InResolution, FString InCaptureDir)
        : ExpectedResolution(InResolution), CaptureDir(MoveTemp(InCaptureDir))
    {
    }

    bool Tick(float)
    {
        if (FPlatformTime::Seconds() > Deadline || FPlatformTime::Seconds() - StepStarted > StepTimeout)
        {
            return Fail(TEXT("TIMEOUT ") + LastObservation);
        }
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            UWorld* World = Context.World();
            if (!World || World->WorldType != EWorldType::Game || !World->HasBegunPlay() || World->bIsTearingDown)
            {
                continue;
            }
            if (World->GetPackage()->GetName() != FixtureMap)
            {
                return Fail(FString::Printf(TEXT("unexpected_map=%s expected=%s"), *World->GetPackage()->GetName(), FixtureMap));
            }
            if (Step == ERoomProbeStep::Reload && PreviousWorld.Get() == World)
            {
                continue;
            }
            auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
            auto* Hero = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
            auto* Encounter = FindOnlyRoomProbeActor<AGirlSaviorCombatEncounter>(*World);
            auto* Gate = FindOnlyRoomProbeActor<AGirlSaviorRoomConnectionFixtureGate>(*World);
            auto* Layout = FindOnlyRoomProbeActor<AGirlSaviorRoomConnectionLayout>(*World);
            auto* Enemy = FindOnlyRoomProbeActor<AGirlSaviorEnemyCharacter>(*World);
            if (!Hero || !Encounter || Encounter->GetHero() != Hero || !Layout || !Gate || !Enemy)
            {
                LastObservation = FString::Printf(TEXT("map=%s hero=%s encounter=%s layout=%s gate=%s enemy=%s"),
                    FixtureMap, *GetNameSafe(Hero), *GetNameSafe(Encounter), *GetNameSafe(Layout), *GetNameSafe(Gate), *GetNameSafe(Enemy));
                continue;
            }
            const FRoomProbeActors Actors{ *World, *Controller, *Hero, *Encounter, *Enemy, *Gate, *Layout };
            LastHero = Hero->GetActorLocation();
            LastEnemy = Enemy->GetActorLocation();
            if (!Hero->GetDamageReceiver()->IsAlive() || !Enemy->GetDamageReceiver()->IsAlive())
            {
                return Fail(TEXT("hero or authored Pursuer died during the probe"));
            }
            return TickFixture(Actors);
        }
        return true;
    }

private:
    bool Fail(const FString& Detail) const
    {
        return FinishRoomProbe(false, FString::Printf(TEXT("step=%d case_index=%d hero=%s enemy=%s %s"),
            static_cast<int32>(Step), CaseIndex, *LastHero.ToCompactString(), *LastEnemy.ToCompactString(), *Detail));
    }

    void Advance(ERoomProbeStep Next, double Timeout = 10.0)
    {
        Step = Next;
        StepStarted = FPlatformTime::Seconds();
        StepTimeout = Timeout;
        LastObservation.Reset();
    }

    double Elapsed() const { return FPlatformTime::Seconds() - StepStarted; }

    static FSceneViewport* GetSceneViewport(const AGirlSaviorPlayerController& Controller)
    {
        const auto* Player = Controller.GetLocalPlayer();
        return Player && Player->ViewportClient ? Player->ViewportClient->GetGameViewport() : nullptr;
    }

    bool ReadHeroProjection(const FRoomProbeActors& Actors, FVector2D& OutNormalizedCenter, FString& Detail) const
    {
        const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Actors.Controller.PlayerCameraManager);
        const auto* Player = Actors.Controller.GetLocalPlayer();
        auto* Viewport = GetSceneViewport(Actors.Controller);
        FSceneViewProjectionData Data;
        if (!Camera || !Player || !Viewport || !Player->GetProjectionData(Viewport, Data))
        {
            Detail = TEXT("gameplay camera projection unavailable");
            return false;
        }
        const FIntRect& Rect = Data.GetConstrainedViewRect();
        const FVector4 Clip = Data.ComputeViewProjectionMatrix().TransformFVector4(FVector4(LastHero, 1));
        if (Clip.W <= 0 || !FMath::IsFinite(Clip.W))
        {
            Detail = TEXT("hero center is behind the gameplay camera");
            return false;
        }
        OutNormalizedCenter = FVector2D(0.5 + 0.5 * Clip.X / Clip.W, 0.5 - 0.5 * Clip.Y / Clip.W);
        const FVector2D Margin = Camera->GetCameraSettings().HeroScreenMargin;
        Detail = FString::Printf(TEXT("viewport=%dx%d constrained=%dx%d screen_center=%s authored_margin=%s"),
            Viewport->GetSizeXY().X, Viewport->GetSizeXY().Y, Rect.Width(), Rect.Height(),
            *OutNormalizedCenter.ToString(), *Margin.ToString());
        constexpr double Tolerance = 0.001;
        return (ExpectedResolution == FIntPoint::ZeroValue || ExpectedResolution == Rect.Size())
            && OutNormalizedCenter.X >= Margin.X - Tolerance && OutNormalizedCenter.X <= 1.0 - Margin.X + Tolerance
            && OutNormalizedCenter.Y >= Margin.Y - Tolerance && OutNormalizedCenter.Y <= 1.0 - Margin.Y + Tolerance;
    }

    bool RequestCapture(const TCHAR* Filename, FString& Detail) const
    {
        if (CaptureDir.IsEmpty())
        {
            return true;
        }
        const FString Path = CaptureDir / Filename;
        if (IFileManager::Get().FileExists(*Path) || FScreenshotRequest::IsScreenshotRequested())
        {
            Detail = FString::Printf(TEXT("capture already exists or screenshot request is pending path=%s"), *Path);
            return false;
        }
        FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
        return true;
    }

    bool CaptureGate(const FRoomProbeActors& Actors, bool bOpen, ERoomProbeStep Next)
    {
        if (Elapsed() < 0.4)
        {
            return true;
        }
        const TCHAR* Filename = bOpen ? TEXT("OpenGateA2.png") : TEXT("ClosedGateA2.png");
        const FString Path = CaptureDir / Filename;
        FString Detail;
        if (!bCaseStarted && !CaptureDir.IsEmpty())
        {
            if (!RequestCapture(Filename, Detail))
            {
                return Fail(Detail);
            }
            bCaseStarted = true;
            return true;
        }
        if (bCaseStarted && IFileManager::Get().FileSize(*Path) <= 0)
        {
            LastObservation = TEXT("waiting for rendered screenshot ") + Path;
            return true;
        }
        FVector2D Center;
        if (Actors.Gate.IsOpen() != bOpen || !ReadHeroProjection(Actors, Center, Detail))
        {
            return Fail(TEXT("gate capture state or hero projection failed ") + Detail);
        }
        RoomCasePassed(bOpen ? TEXT("OpenGateView") : TEXT("ClosedGateView"),
            Detail + (CaptureDir.IsEmpty() ? TEXT("") : FString::Printf(TEXT(" screenshot=%s"), *Path)));
        bCaseStarted = false;
        if (!bOpen)
        {
            return PressGate(Actors, Next);
        }
        if (!StageCharacter(Actors.Hero, TurnedApproach))
        {
            return Fail(TEXT("could not move the hero clear of the controlled shot lane"));
        }
        Advance(Next);
        return true;
    }

    static bool CheckSharedGateLinks(const FRoomProbeActors& Actors, bool bOpen)
    {
        const AGirlSaviorCombatRoom* B1 = nullptr;
        const AGirlSaviorCombatRoom* A2 = nullptr;
        for (const auto& Room : Actors.Layout.Rooms)
        {
            if (Room->RoomInstanceId == TEXT("Connections.B1"))
            {
                B1 = Room->CombatRoom;
            }
            else if (Room->RoomInstanceId == TEXT("Connections.A2"))
            {
                A2 = Room->CombatRoom;
            }
        }
        return B1 && A2 && B1->HasOpenLinkTo(*A2) == bOpen && A2->HasOpenLinkTo(*B1) == bOpen;
    }

    bool CheckStartup(const FRoomProbeActors& Actors, bool bReload)
    {
        Actors.Controller.SetAllowBackgroundViewportInputForTest(true);
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        if (!Actors.Controller.CanUseGameplayInput())
        {
            LastObservation = TEXT("gameplay viewport input unavailable");
            return true;
        }
        auto* Viewport = GetSceneViewport(Actors.Controller);
        if (!Viewport)
        {
            return Fail(TEXT("fixture has no gameplay viewport"));
        }
        if (ExpectedResolution != FIntPoint::ZeroValue && Viewport->GetSizeXY() != ExpectedResolution)
        {
            Viewport->SetFixedViewportSize(ExpectedResolution.X, ExpectedResolution.Y);
        }

        const auto Errors = Actors.Layout.GetLayoutValidationErrors();
        if (!Errors.IsEmpty())
        {
            return Fail(FString::Join(Errors, TEXT(" | ")));
        }
        const auto* Standard = Actors.Layout.Standard.Get();
        const auto* Nav = FindOnlyRoomProbeActor<ARecastNavMesh>(Actors.World);
        const FVector ExpectedSpawn(-330, -310, Actors.Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        const auto* Definition = Actors.Enemy.Definition.Get();
        if (!Standard || Standard->GetPathName() != FixtureStandard || Standard->ClearWidthCm != 340.0
            || Standard->ClearHeightCm != 300.0 || Standard->LandingDepthCm != 400.0 || !Nav
            || Nav->GetRuntimeGenerationMode() != ERuntimeGenerationType::DynamicModifiersOnly
            || !Definition || Definition->Role != EGirlSaviorEnemyRole::Pursuer
            || Definition->GetFName() != TEXT("DA_EnemyPursuer") || !Cast<AAIController>(Actors.Enemy.GetController())
            || FVector::Dist(ExpectedSpawn, Actors.Hero.GetActorLocation()) > 4.0
            || Actors.Encounter.GetRunState() != EGirlSaviorRunState::Waiting || Actors.Gate.bStartsOpen || Actors.Gate.IsOpen())
        {
            return Fail(TEXT("cooked standard, saved spawn, default gate, Pursuer, encounter or Recast differs from fixture"));
        }

        const AGirlSaviorExpeditionRoomModule* A1 = nullptr;
        const AGirlSaviorExpeditionRoomModule* B1 = nullptr;
        const AGirlSaviorExpeditionRoomModule* A2 = nullptr;
        for (const auto& Room : Actors.Layout.Rooms)
        {
            if (Room->RoomInstanceId == TEXT("Connections.A1")) { A1 = Room.Get(); }
            if (Room->RoomInstanceId == TEXT("Connections.B1")) { B1 = Room.Get(); }
            if (Room->RoomInstanceId == TEXT("Connections.A2")) { A2 = Room.Get(); }
        }
        const auto* Arch = Actors.Layout.Connections.FindByPredicate([](const FGirlSaviorRoomConnection& Connection)
        {
            return Connection.ConnectionId == TEXT("Connections.Arch");
        });
        const auto* Gate = Actors.Layout.Connections.FindByPredicate([](const FGirlSaviorRoomConnection& Connection)
        {
            return Connection.ConnectionId == TEXT("Connections.Gate");
        });
        const auto HasPair = [](const FGirlSaviorRoomConnection& Connection, const FGirlSaviorRoomOpeningRef& First,
            const FGirlSaviorRoomOpeningRef& Second)
        {
            return (Connection.First == First && Connection.Second == Second)
                || (Connection.First == Second && Connection.Second == First);
        };
        if (!A1 || !B1 || !A2 || !A1->CombatRoom || !B1->CombatRoom || !A2->CombatRoom
            || A1->GetClass()->HasAnyClassFlags(CLASS_Native) || B1->GetClass()->HasAnyClassFlags(CLASS_Native)
            || A1->GetClass() != A2->GetClass() || B1->GetClass() == A1->GetClass()
            || !A2->GetActorRotation().Equals(FRotator(0, 270, 0), 0.01)
            || Actors.Layout.Rooms.Num() != 3 || Actors.Layout.Connections.Num() != 2 || Actors.Layout.WallCaps.Num() != 2
            || !Arch || Arch->InsertKind != EGirlSaviorRoomInsert::Arch
            || !HasPair(*Arch, {TEXT("Connections.A1"), TEXT("East")}, {TEXT("Connections.B1"), TEXT("West")})
            || !Gate || Gate->InsertActor.Get() != &Actors.Gate || Gate->InsertKind != EGirlSaviorRoomInsert::Gate
            || !HasPair(*Gate, {TEXT("Connections.B1"), TEXT("North")}, {TEXT("Connections.A2"), TEXT("East")})
            || !HasSingleLink(*A1->CombatRoom, *B1->CombatRoom, nullptr) || !HasSingleLink(*B1->CombatRoom, *A1->CombatRoom, nullptr)
            || !HasSingleLink(*B1->CombatRoom, *A2->CombatRoom, &Actors.Gate)
            || !HasSingleLink(*A2->CombatRoom, *B1->CombatRoom, &Actors.Gate)
            || A1->CombatRoom->IsAdjacentTo(*A2->CombatRoom) || A2->CombatRoom->IsAdjacentTo(*A1->CombatRoom))
        {
            return Fail(TEXT("cooked layout room placements, openings or shared gate binding mismatch"));
        }

        TInlineComponentArray<UPointLightComponent*> Lights(&Actors.Hero);
        if (!Lights.ContainsByPredicate([](const UPointLightComponent* Light) { return Light->AttenuationRadius == 950.0f; }))
        {
            return Fail(TEXT("normal hero did not have the 950 cm Torch"));
        }
        FString Detail;
        if (!CheckCookedMarkers(Actors, Detail))
        {
            return Fail(Detail);
        }
        RoomCasePassed(bReload ? TEXT("FreshOpenLevelSpawn") : TEXT("CookedManifest"),
            FString::Printf(TEXT("map=%s standard=%s rooms=A1,B1,A2 yaw_A2=270 arch=A1.East/B1.West gate=B1.North/A2.East gate_actor=%s width=340 height=300 landing=400 torch=950 spawn=%s %s"),
                FixtureMap, FixtureStandard, *Actors.Gate.GetName(), *LastHero.ToCompactString(), *Detail));
        if (!CheckGateCollision(Actors, false, Detail))
        {
            return Fail(Detail);
        }
        Advance(bReload ? ERoomProbeStep::ReloadNav : ERoomProbeStep::ClosedNav);
        return true;
    }

    bool CheckNavigation(const FRoomProbeActors& Actors, bool bExpectedOpen, const TCHAR* Case, ERoomProbeStep Next)
    {
        const auto Forward = HasCompleteRoomPath(Actors.World, Actors.Enemy, GateApproach, TurnedApproach);
        const auto Reverse = HasCompleteRoomPath(Actors.World, Actors.Enemy, TurnedApproach, GateApproach);
        const auto Arch = HasCompleteRoomPath(Actors.World, Actors.Enemy, FVector(460, 0, 0), FVector(1160, 0, 0));
        const bool bBuilding = UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(&Actors.World);
        const auto PathStatus = [](const TOptional<bool>& Complete)
        {
            return Complete.IsSet() ? static_cast<int32>(Complete.GetValue()) : -1;
        };
        LastObservation = FString::Printf(TEXT("gate=%d projected_and_complete_forward=%d reverse=%d arch=%d recast_busy=%d"),
            Actors.Gate.IsOpen(), PathStatus(Forward), PathStatus(Reverse), PathStatus(Arch), bBuilding);
        if (!Forward.IsSet() || !Reverse.IsSet() || Forward.GetValue() != bExpectedOpen || Reverse.GetValue() != bExpectedOpen
            || !Arch.Get(false) || bBuilding)
        {
            return true;
        }
        if (Actors.Gate.IsOpen() != bExpectedOpen || !CheckSharedGateLinks(Actors, bExpectedOpen))
        {
            return Fail(TEXT("Recast converged but the shared gate links disagree"));
        }
        RoomCasePassed(Case, FString::Printf(TEXT("convergence_observed_s=%.3f %s"), Elapsed(), *LastObservation));
        if (Step == ERoomProbeStep::ReloadNav)
        {
            return FinishRoomProbe(true, TEXT("map=/Game/Maps/TestMaps/ExpeditionRoomConnections completed_all_cases=1"));
        }
        Advance(Next);
        return true;
    }

    bool PressGate(const FRoomProbeActors& Actors, ERoomProbeStep Next)
    {
        if (!SendGameKey(Actors.Controller, EKeys::G, IE_Pressed))
        {
            return Fail(TEXT("G key has no gameplay viewport"));
        }
        Advance(Next, 2.0);
        return true;
    }

    bool CheckGateKey(const FRoomProbeActors& Actors, bool bOpen, const TCHAR* Case, ERoomProbeStep Next)
    {
        if (!SendGameKey(Actors.Controller, EKeys::G, IE_Released))
        {
            return Fail(TEXT("G release has no gameplay viewport"));
        }
        if (Actors.Gate.IsOpen() != bOpen
            || Actors.Gate.Bounds->GetCollisionEnabled() != (bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly)
            || !CheckSharedGateLinks(Actors, bOpen))
        {
            return Fail(FString::Printf(TEXT("G state or immediate shared collision mismatch expected_open=%d actual_open=%d"),
                bOpen, Actors.Gate.IsOpen()));
        }
        FString Detail;
        if (!CheckGateCollision(Actors, bOpen, Detail))
        {
            return Fail(Detail);
        }
        RoomCasePassed(Case, FString::Printf(TEXT("G open=%d key_to_collision_s=%.3f gate=%s both_sides=1 channels=4 lanes=3"),
            bOpen, Elapsed(), *Actors.Gate.GetName()));
        Advance(Next);
        return true;
    }

    bool WalkNormalEntry(const FRoomProbeActors& Actors)
    {
        const FVector Points[] = { {-330, 0, 0}, {500, 0, 0}, {1150, 0, 0}, {1400, 140, 0} };
        if (CaseIndex == 0 && !bCaseStarted)
        {
            bCaseStarted = true;
            if (!StageCharacter(Actors.Enemy, FVector(-450, 350, 0)))
            {
                return Fail(TEXT("failed to set the Pursuer's initial test position"));
            }
        }
        if (FVector::Dist2D(LastHero, Points[CaseIndex]) >= 18.0)
        {
            return WalkTo(Actors.Controller, Points[CaseIndex]) || Fail(TEXT("normal approach movement input rejected"));
        }
        if (++CaseIndex < UE_ARRAY_COUNT(Points))
        {
            Advance(ERoomProbeStep::NormalWalk);
            return true;
        }
        if (Actors.Encounter.GetRunState() != EGirlSaviorRunState::Active
            || !StageCharacter(Actors.Enemy, FVector(-500, 250, 0)))
        {
            return Fail(TEXT("normal route did not activate encounter or could not stage the Pursuer for collision checks"));
        }
        FString Detail;
        if (!CheckControlledShots(Actors, GateThreshold, FVector::RightVector, true, Detail)
            || !CheckCaps(Actors, Detail))
        {
            return Fail(Detail);
        }
        RoomCasePassed(TEXT("NormalSpawnToTurn"), FString::Printf(TEXT("protected pocket exited and arch crossed with IA_Move hero=%s"),
            *LastHero.ToCompactString()));
        RoomCasePassed(TEXT("ClosedGateControlledShots"), TEXT("both_factions=Impact opposite_faces=2 lanes=3"));
        CaseIndex = 0;
        bCaseStarted = false;
        Advance(ERoomProbeStep::BlockedWalk);
        return true;
    }

    bool WalkIntoBlocker(const FRoomProbeActors& Actors)
    {
        const auto& Case = BlockedWalks[CaseIndex];
        const FVector Direction = (Case.End - Case.Start).GetSafeNormal2D();
        const FVector Threshold = (Case.End + Case.Start) * 0.5;
        if (!bCaseStarted)
        {
            bCaseStarted = true;
            const FVector EnemyStart = Case.Start.Y > GateThreshold.Y ? FVector(-500, 0, 0) : FVector(1400, 1250, 0);
            if (!StageCharacter(Actors.Hero, Case.Start) || !StageCharacter(Actors.Enemy, EnemyStart))
            {
                return Fail(FString::Printf(TEXT("could not stage blocked walk %s"), Case.Label));
            }
            return true;
        }
        const double DistanceBeforeThreshold = -SignedSeamDistance(LastHero, Threshold, Direction);
        const double ExpectedStop = Case.WallOrGateDepthCm + Actors.Hero.GetCapsuleComponent()->GetScaledCapsuleRadius();
        if (DistanceBeforeThreshold < ExpectedStop - 6.0)
        {
            return Fail(FString::Printf(TEXT("%s penetrated wall or gate: distance_before_threshold=%.2f"), Case.Label, DistanceBeforeThreshold));
        }
        if (Elapsed() < 1.3)
        {
            return WalkTo(Actors.Controller, Case.End) || Fail(FString::Printf(TEXT("%s movement input rejected"), Case.Label));
        }
        if (DistanceBeforeThreshold > ExpectedStop + 9.0 || !Actors.Hero.GetCharacterMovement()->IsMovingOnGround())
        {
            return Fail(FString::Printf(TEXT("%s did not reach expected blocker face: actual=%.2f expected=%.2f"),
                Case.Label, DistanceBeforeThreshold, ExpectedStop));
        }
        RoomCasePassed(Case.Label, FString::Printf(TEXT("grounded IA_Move stop_distance_from_threshold_cm=%.2f expected=%.2f hero=%s"),
            DistanceBeforeThreshold, ExpectedStop, *LastHero.ToCompactString()));
        bCaseStarted = false;
        if (++CaseIndex < UE_ARRAY_COUNT(BlockedWalks))
        {
            Advance(ERoomProbeStep::BlockedWalk);
            return true;
        }
        CaseIndex = 0;
        if (!StageCharacter(Actors.Hero, FVector(1400, 495, 0)) || !StageCharacter(Actors.Enemy, FVector(-500, 250, 0)))
        {
            return Fail(TEXT("could not clear the gate for G"));
        }
        if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Actors.Controller.PlayerCameraManager))
        {
            Camera->RequestFollowSnap();
        }
        Advance(ERoomProbeStep::CaptureClosed);
        return true;
    }

    bool WalkOpenSeam(const FRoomProbeActors& Actors)
    {
        const auto& Case = OpenCrossings[CaseIndex];
        if (!bCaseStarted)
        {
            if (CaseIndex == 0)
            {
                FString Detail;
                if (!CheckControlledShots(Actors, GateThreshold, FVector::RightVector, false, Detail))
                {
                    return Fail(Detail);
                }
                RoomCasePassed(TEXT("OpenGateControlledShots"), TEXT("both_factions=RangeExpired opposite_faces=2 lanes=3"));
            }
            if (!StageCharacter(Actors.Hero, Case.Start) || !StageCharacter(Actors.Enemy, Case.PursuerStart))
            {
                return Fail(FString::Printf(TEXT("could not stage seam case %s"), Case.Label));
            }
            bCaseStarted = true;
            bHeroReached = false;
            bHeroUsedOpening = false;
            bPursuerUsedOpening = false;
            PreviousCrossingHero = Actors.Hero.GetActorLocation();
            PreviousCrossingPursuer = Actors.Enemy.GetActorLocation();
            GroundedSeamSamples = 0;
            SeamProjection.Reset();
            LivePath.Reset();
            StagedCenterHeight = Actors.Hero.GetActorLocation().Z;
            return true;
        }
        bHeroUsedOpening |= CrossesOpening(PreviousCrossingHero, LastHero, Case.Threshold, Case.Direction,
            Actors.Hero.GetCapsuleComponent()->GetScaledCapsuleRadius());
        bPursuerUsedOpening |= CrossesOpening(PreviousCrossingPursuer, LastEnemy, Case.Threshold, Case.Direction,
            Actors.Enemy.GetCapsuleComponent()->GetScaledCapsuleRadius());
        PreviousCrossingHero = LastHero;
        PreviousCrossingPursuer = LastEnemy;
        ReadLivePath(Actors.Enemy, Case.Threshold, Case.Direction, LivePath);
        const double HeroDistance = SignedSeamDistance(LastHero, Case.Threshold, Case.Direction);
        const double PursuerDistance = SignedSeamDistance(LastEnemy, Case.Threshold, Case.Direction);
        LastObservation = FString::Printf(TEXT("case=%s signed_hero_cm=%.1f signed_pursuer_cm=%.1f grounded_samples=%d %s"),
            Case.Label, HeroDistance, PursuerDistance, GroundedSeamSamples, *LivePath);
        if (!bHeroReached)
        {
            if (FMath::Abs(HeroDistance) < 70.0)
            {
                if (!Actors.Hero.GetCharacterMovement()->IsMovingOnGround() || FMath::Abs(LastHero.Z - StagedCenterHeight) > 2.0)
                {
                    return Fail(TEXT("lost expected grounded capsule height at seam ") + LastObservation);
                }
                FVector2D Center;
                if (!ReadHeroProjection(Actors, Center, SeamProjection))
                {
                    return Fail(TEXT("hero left authored camera margin at seam ") + SeamProjection);
                }
                ++GroundedSeamSamples;
            }
            bHeroReached = FVector::Dist2D(LastHero, Case.Finish) < 18.0;
            if (!bHeroReached)
            {
                return WalkTo(Actors.Controller, Case.Finish) || Fail(TEXT("seam movement input rejected ") + LastObservation);
            }
        }
        if (PursuerDistance <= 40.0)
        {
            return true;
        }
        if (GroundedSeamSamples == 0 || LivePath.IsEmpty() || HeroDistance <= 40.0 || !bHeroUsedOpening || !bPursuerUsedOpening)
        {
            return Fail(TEXT("incomplete movement or live path evidence ") + LastObservation);
        }
        RoomCasePassed(Case.Label, LastObservation + FString::Printf(TEXT(" physical_opening_crossings=2 hero=%s enemy=%s %s"),
            *LastHero.ToCompactString(), *LastEnemy.ToCompactString(), *SeamProjection));
        bCaseStarted = false;
        if (++CaseIndex < UE_ARRAY_COUNT(OpenCrossings))
        {
            Advance(ERoomProbeStep::CrossSeams);
            return true;
        }
        CaseIndex = 0;
        if (!StageCharacter(Actors.Hero, TurnedApproach) || !StageCharacter(Actors.Enemy, GateApproach))
        {
            return Fail(TEXT("could not stage active pursuit for the reclose"));
        }
        LivePath.Reset();
        Advance(ERoomProbeStep::PrepareClose);
        return true;
    }

    bool StartWarningCase(const FRoomProbeActors& Actors)
    {
        if (!StageCharacter(Actors.Hero, FVector(1100, 580, 0)) || !StageCharacter(Actors.Enemy, FVector(1400, 772, 0)))
        {
            return Fail(TEXT("could not stage the tested A2 warning approach"));
        }
        bCaseStarted = false;
        bSawDash = false;
        bClearedWarning = false;
        Advance(ERoomProbeStep::PrepareWarning, 5.0);
        return true;
    }

    bool TickWarningCase(const FRoomProbeActors& Actors)
    {
        auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Actors.Hero.GetCharacterMovement());
        const auto* Attack = Actors.Enemy.GetAttackComponent();
        const auto* Presenter = FindOnlyRoomProbeActor<AGirlSaviorCombatFeedbackPresenter>(Actors.World);
        const auto* Vitals = Actors.Hero.GetDamageReceiver();
        if (!Movement || !Attack || !Presenter)
        {
            return Fail(TEXT("warning case is missing its movement, live attack or feedback presenter"));
        }
        const auto Cue = Attack->GetAttackCue();
        const double Cooldown = Movement->GetDashCooldownRemaining();
        const float CapsuleRadius = Actors.Hero.GetCapsuleComponent()->GetScaledCapsuleRadius();
        LastObservation = FString::Printf(TEXT("warning attack=%lld phase=%d locked=%d dash_cooldown=%.3f dashing=%d warning_count=%d"),
            Cue.AttackId, static_cast<int32>(Cue.Phase), Cue.bLocked, Cooldown, Movement->IsDashing(),
            Presenter->GetActiveWarningCount());

        if (Step == ERoomProbeStep::PrepareWarning)
        {
            if (Cue.Phase != EGirlSaviorEnemyAttackPhase::Approach || Cooldown > 0.0)
            {
                return true;
            }
            if (!WalkTo(Actors.Controller, LastHero + FVector(100, 0, 0))
                || !SendGameKey(Actors.Controller, EKeys::LeftShift, IE_Pressed))
            {
                return Fail(TEXT("A2 dash input rejected"));
            }
            Advance(ERoomProbeStep::WaitForWarning, 2.5);
            return true;
        }
        if (Step == ERoomProbeStep::WaitForWarning)
        {
            if (!bCaseStarted)
            {
                if (!SendGameKey(Actors.Controller, EKeys::LeftShift, IE_Released))
                {
                    return Fail(TEXT("A2 dash key release rejected"));
                }
                bCaseStarted = true;
            }
            bSawDash |= Movement->IsDashing();
            if (!bSawDash || Movement->IsDashing() || Cue.Phase != EGirlSaviorEnemyAttackPhase::Preparation
                || !Cue.bLocked || Presenter->GetActiveWarningCount() <= 0)
            {
                return true;
            }
            if (Cue.AttackId <= 0 || Cue.FloorPolygon.Num() < 3 || Cooldown <= 0.0
                || !Cue.DoesFloorPolygonOverlapDisc(LastHero, CapsuleRadius))
            {
                return Fail(TEXT("the authored A2 stimulus did not leave the capsule inside a live warning on cooldown"));
            }
            FString Detail;
            if (!RequestCapture(TEXT("A2LockedPursuerWarning.png"), Detail))
            {
                return Fail(Detail);
            }
            WarningCue = Cue;
            WarningHealth = Vitals->GetHealth();
            WarningBarrier = Vitals->GetBarrier();
            WarningCooldownAtLock = Cooldown;
            Advance(ERoomProbeStep::SidestepWarning, 2.5);
            // Start the step on the frame where the locked cue is first observed.
        }
        if (Cooldown <= 0.0 || Movement->IsDashing() || Movement->IsDashProtected() || !Movement->IsMovingOnGround())
        {
            return Fail(TEXT("warning dodge used unavailable protection or left walkable support ") + LastObservation);
        }
        if (Cue.Phase == EGirlSaviorEnemyAttackPhase::Preparation && Cue.AttackId == WarningCue.AttackId)
        {
            if (!WarningCue.DoesFloorPolygonOverlapDisc(LastHero, CapsuleRadius))
            {
                bClearedWarning = true;
            }
            const FVector Side = FVector(-WarningCue.Direction.Y, WarningCue.Direction.X, 0) + 0.8 * WarningCue.Direction;
            return WalkTo(Actors.Controller, LastHero + 100.0 * Side) || Fail(TEXT("warning sidestep movement input rejected"));
        }
        if (Cue.Phase != EGirlSaviorEnemyAttackPhase::Recovery || Cue.AttackId != 0
            || !bClearedWarning || WarningCue.DoesFloorPolygonOverlapDisc(LastHero, CapsuleRadius)
            || Vitals->GetHealth() != WarningHealth || Vitals->GetBarrier() != WarningBarrier)
        {
            return Fail(TEXT("A2 warning sidestep did not clear the preparation in time without damage ") + LastObservation);
        }
        const FString CapturePath = CaptureDir / TEXT("A2LockedPursuerWarning.png");
        if (!CaptureDir.IsEmpty() && IFileManager::Get().FileSize(*CapturePath) <= 0)
        {
            return Fail(TEXT("A2 locked warning screenshot was not written"));
        }
        RoomCasePassed(TEXT("A2LockedPursuerWarningWalk"),
            FString::Printf(TEXT("attack=%lld dash_cooldown_at_lock_s=%.3f dash_cooldown_at_recovery_s=%.3f health_and_barrier_unchanged=1 %s"),
                WarningCue.AttackId, WarningCooldownAtLock, Cooldown, CaptureDir.IsEmpty() ? TEXT("") : *CapturePath));
        PreviousWorld = &Actors.World;
        UGameplayStatics::OpenLevel(&Actors.World, FName(FixtureMap));
        Advance(ERoomProbeStep::Reload, 25.0);
        return true;
    }

    bool TickFixture(const FRoomProbeActors& Actors)
    {
        switch (Step)
        {
        case ERoomProbeStep::Startup:
            return CheckStartup(Actors, false);
        case ERoomProbeStep::ClosedNav:
            return CheckNavigation(Actors, false, TEXT("DefaultClosedRecast"), ERoomProbeStep::NormalWalk);
        case ERoomProbeStep::NormalWalk:
            return WalkNormalEntry(Actors);
        case ERoomProbeStep::BlockedWalk:
            return WalkIntoBlocker(Actors);
        case ERoomProbeStep::CaptureClosed:
            return CaptureGate(Actors, false, ERoomProbeStep::OpenKey);
        case ERoomProbeStep::OpenKey:
            return CheckGateKey(Actors, true, TEXT("OpenWithG"), ERoomProbeStep::OpenNav);
        case ERoomProbeStep::OpenNav:
            return CheckNavigation(Actors, true, TEXT("OpenRecast"), ERoomProbeStep::CaptureOpen);
        case ERoomProbeStep::CaptureOpen:
            return CaptureGate(Actors, true, ERoomProbeStep::CrossSeams);
        case ERoomProbeStep::CrossSeams:
            return WalkOpenSeam(Actors);
        case ERoomProbeStep::PrepareClose:
            if (LastEnemy.Y > GateThreshold.Y - 85.0)
            {
                return Fail(TEXT("Pursuer reached the threshold before G could safely close the gate"));
            }
            if (ReadLivePath(Actors.Enemy, GateThreshold, FVector::RightVector, LivePath))
            {
                RoomCasePassed(TEXT("ActivePursuitBeforeClose"), LivePath);
                return PressGate(Actors, ERoomProbeStep::CloseKey);
            }
            return true;
        case ERoomProbeStep::CloseKey:
            return CheckGateKey(Actors, false, TEXT("RecloseWithG"), ERoomProbeStep::ReclosedNav);
        case ERoomProbeStep::ReclosedNav:
        case ERoomProbeStep::HoldClosed:
            if (LastEnemy.Y >= GateThreshold.Y)
            {
                return Fail(TEXT("live Pursuer crossed while the gate was closed"));
            }
            if (Step == ERoomProbeStep::ReclosedNav)
            {
                return CheckNavigation(Actors, false, TEXT("ReclosedRecast"), ERoomProbeStep::HoldClosed);
            }
            if (Elapsed() >= 1.8)
            {
                RoomCasePassed(TEXT("PursuerHeldClosed"),
                    FString::Printf(TEXT("observation_s=%.2f enemy=%s"), Elapsed(), *LastEnemy.ToCompactString()));
                LivePath.Reset();
                return PressGate(Actors, ERoomProbeStep::ReopenKey);
            }
            return true;
        case ERoomProbeStep::ReopenKey:
            return CheckGateKey(Actors, true, TEXT("ReopenWithG"), ERoomProbeStep::ReopenNav);
        case ERoomProbeStep::ReopenNav:
        case ERoomProbeStep::ResumePursuit:
            ReadLivePath(Actors.Enemy, GateThreshold, FVector::RightVector, LivePath);
            if (Step == ERoomProbeStep::ReopenNav)
            {
                return CheckNavigation(Actors, true, TEXT("ReopenedRecast"), ERoomProbeStep::ResumePursuit);
            }
            if (LastEnemy.Y <= GateThreshold.Y + 40.0 || LivePath.IsEmpty())
            {
                LastObservation = LivePath;
                return true;
            }
            RoomCasePassed(TEXT("PursuerResumed"), LivePath + FString::Printf(TEXT(" enemy=%s"), *LastEnemy.ToCompactString()));
            return StartWarningCase(Actors);
        case ERoomProbeStep::PrepareWarning:
        case ERoomProbeStep::WaitForWarning:
        case ERoomProbeStep::SidestepWarning:
            return TickWarningCase(Actors);
        case ERoomProbeStep::Reload:
            return CheckStartup(Actors, true);
        case ERoomProbeStep::ReloadNav:
            return CheckNavigation(Actors, false, TEXT("FreshOpenLevelClosedRecast"), ERoomProbeStep::ReloadNav);
        }
        return Fail(TEXT("invalid probe step"));
    }

    const FIntPoint ExpectedResolution;
    const FString CaptureDir;
    const double Deadline = FPlatformTime::Seconds() + 110.0;
    ERoomProbeStep Step = ERoomProbeStep::Startup;
    double StepStarted = FPlatformTime::Seconds();
    double StepTimeout = 25.0;
    int32 CaseIndex = 0;
    bool bCaseStarted = false;
    bool bHeroReached = false;
    bool bHeroUsedOpening = false;
    bool bPursuerUsedOpening = false;
    FVector PreviousCrossingHero = FVector::ZeroVector;
    FVector PreviousCrossingPursuer = FVector::ZeroVector;
    int32 GroundedSeamSamples = 0;
    double StagedCenterHeight = 0;
    FVector LastHero = FVector::ZeroVector;
    FVector LastEnemy = FVector::ZeroVector;
    FString LastObservation;
    FString LivePath;
    FString SeamProjection;
    FGirlSaviorAttackCue WarningCue;
    float WarningHealth = 0;
    float WarningBarrier = 0;
    double WarningCooldownAtLock = 0;
    bool bSawDash = false;
    bool bClearedWarning = false;
    TWeakObjectPtr<UWorld> PreviousWorld;
};

const FDelegateHandle StartRoomConnectionProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (GIsEditor || IsRunningCommandlet() || !FParse::Param(CommandLine, TEXT("GirlSaviorRoomConnectionProbe")))
    {
        return;
    }
    FString UserDir;
    FString ProfileText;
    FString CaptureDir;
    FIntPoint ExpectedResolution = FIntPoint::ZeroValue;
    FGuid Profile;
    if (FParse::Param(CommandLine, TEXT("GirlSaviorWeaponPlaytest"))
        || !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || UserDir.IsEmpty() || FPaths::IsRelative(UserDir)
        || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid())
    {
        FinishRoomProbe(false, TEXT("expected an absolute isolated UserDir and a nonzero GirlSaviorWeaponTestProfile GUID"));
        return;
    }
    const bool bHasWidth = FParse::Value(CommandLine, TEXT("ResX="), ExpectedResolution.X);
    const bool bHasHeight = FParse::Value(CommandLine, TEXT("ResY="), ExpectedResolution.Y);
    if (bHasWidth != bHasHeight || (bHasWidth && (ExpectedResolution.X < 320 || ExpectedResolution.Y < 240)))
    {
        FinishRoomProbe(false, TEXT("ResX and ResY must specify a usable gameplay resolution together"));
        return;
    }
    if (FParse::Value(CommandLine, TEXT("GirlSaviorRoomConnectionCaptureDir="), CaptureDir)
        && (CaptureDir.IsEmpty() || FPaths::IsRelative(CaptureDir) || !IFileManager::Get().MakeDirectory(*CaptureDir, true)))
    {
        FinishRoomProbe(false, TEXT("capture directory requires an absolute writable path"));
        return;
    }
    FString RequestedUserDir = FPaths::ConvertRelativePathToFull(UserDir);
    FString ResolvedUserDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir());
    FString ProjectDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
    FPaths::NormalizeDirectoryName(RequestedUserDir);
    FPaths::NormalizeDirectoryName(ResolvedUserDir);
    FPaths::NormalizeDirectoryName(ProjectDir);
    if (!FPaths::IsSamePath(RequestedUserDir, ResolvedUserDir)
        || FPaths::IsSamePath(ResolvedUserDir, ProjectDir))
    {
        FinishRoomProbe(false, FString::Printf(TEXT("UserDir mismatch requested=%s resolved=%s"), *RequestedUserDir, *ResolvedUserDir));
        return;
    }
    UE_LOG(LogGirlSaviorRoomConnectionProbe, Display, TEXT("12D ROOMS START engine=%s expected_map=%s profile=%s saved=%s"),
        *FEngineVersion::Current().ToString(), FixtureMap, *Profile.ToString(EGuidFormats::Digits), *FPaths::ProjectSavedDir());
    const auto Probe = MakeShared<FRoomConnectionPackageProbe>(ExpectedResolution, MoveTemp(CaptureDir));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float DeltaSeconds)
    {
        return Probe->Tick(DeltaSeconds);
    }));
});
}

#endif
