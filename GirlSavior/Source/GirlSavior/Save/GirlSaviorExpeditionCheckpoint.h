#pragma once

#include "CoreMinimal.h"
#include "Combat/GirlSaviorDamageTypes.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootTypes.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionTypeProfile.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSpur.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Progression/GirlSaviorExpeditionSettlementTypes.h"
#include "GirlSaviorExpeditionCheckpoint.generated.h"

struct FGirlSaviorRescueObjectiveReceipt;
struct FGirlSaviorWeaponRow;

UENUM()
enum class EGirlSaviorExpeditionCheckpointTrigger : uint8
{
    InitialLaunch,
    FirstRoomEntry,
    BeforeRescueActivation,
    ObjectiveCompleted,
    ReconnaissanceLandmarkActivated,
    PersonalRequestItemCollected,
    SideChallengeUpdated
};

// Charging and awaiting commit occur between durable capture boundaries.
UENUM()
enum class EGirlSaviorExpeditionCheckpointRescuePhase : uint8
{
    Inactive,
    Evacuated
};

// A connection and its receiving opening identify a directional first-entry marker.
USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointMarker
{
    GENERATED_BODY()

    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    FName MarkerId;
    UPROPERTY()
    FName DisplayLabelKey;
    UPROPERTY()
    FName ConnectionId;
    UPROPERTY()
    FName OpeningId;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointWaveSettings
{
    GENERATED_BODY()

    UPROPERTY()
    int32 TargetCount = 0;
    UPROPERTY()
    int32 RefillThreshold = 0;
    UPROPERTY()
    double IntervalSeconds = 0.0;
    UPROPERTY()
    int32 MaximumGroupSize = 0;
    UPROPERTY()
    int32 ContentTier = 1;
    UPROPERTY()
    double EnemyHealthScale = 1.0;
    UPROPERTY()
    double EnemyDamageScale = 1.0;
    UPROPERTY()
    int32 ClosedGateApproaches = 0;
};

// Room order is part of the resolved route. Visit flags project the navigation and capture latch.
USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointRoom
{
    GENERATED_BODY()

    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    bool bVisited = false;
    UPROPERTY()
    bool bEntryCheckpointHandled = false;
    UPROPERTY()
    bool bEntryCheckpointSuppressed = false;
    UPROPERTY()
    FName TemplateId;
    UPROPERTY()
    FName VariantId;
    UPROPERTY()
    FName RoleId;
    UPROPERTY()
    FName ObjectiveId;
    UPROPERTY()
    FIntPoint GridCenter = FIntPoint::ZeroValue;
    UPROPERTY()
    int32 YawQuarterTurns = 0;
    UPROPERTY()
    bool bRiskBranch = false;
    UPROPERTY()
    FSoftObjectPath WaveProfile;
    UPROPERTY()
    FSoftObjectPath ActiveRescueWaveProfile;
    UPROPERTY()
    TArray<FName> ActiveOpeningIds;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointWaveSettings WaveSettings;
    UPROPERTY()
    TArray<EGirlSaviorEnemyRole> FiniteEncounterRoles;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointConnection
{
    GENERATED_BODY()

    UPROPERTY()
    FName ConnectionId;
    UPROPERTY()
    FGirlSaviorRoomOpeningRef First;
    UPROPERTY()
    FGirlSaviorRoomOpeningRef Second;
    UPROPERTY()
    EGirlSaviorRoomInsert InsertKind = EGirlSaviorRoomInsert::Arch;
    UPROPERTY()
    EGirlSaviorExpeditionGatePurpose GatePurpose = EGirlSaviorExpeditionGatePurpose::None;
    UPROPERTY()
    bool bGateOpen = false;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointRoomSource
{
    GENERATED_BODY()

    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    FName Kind;
    UPROPERTY()
    FName SourceId;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointPuzzle
{
    GENERATED_BODY()

    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    FName PuzzleId;
    UPROPERTY()
    FName FamilyId;
    UPROPERTY()
    FName VariantId;
    UPROPERTY()
    FName GateConnectionId;
    UPROPERTY()
    FName CacheId;
    UPROPERTY()
    EGirlSaviorExpeditionPuzzleRole Role = EGirlSaviorExpeditionPuzzleRole::None;
    UPROPERTY()
    int32 Tier = 0;
    UPROPERTY()
    FSoftObjectPath Definition;
    UPROPERTY()
    TArray<FName> InputOrder;
    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> Awards;
    UPROPERTY()
    int32 ErrorCount = 0;
    UPROPERTY()
    bool bHintUnlocked = false;
    UPROPERTY()
    bool bHintRevealed = false;
    UPROPERTY()
    uint8 SwitchMask = 0;
    UPROPERTY()
    bool bRequestRead = false;
    UPROPERTY()
    bool bSolved = false;
};

// Generated launch inputs and shape. A null catalog denotes an authored launch.
USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointAssembly
{
    GENERATED_BODY()

    UPROPERTY()
    FSoftObjectPath Catalog;
    UPROPERTY()
    int32 CatalogRevision = 0;
    UPROPERTY()
    int32 AlgorithmRevision = 0;
    UPROPERTY()
    bool bAuthoredFallback = false;
    UPROPERTY()
    FString FallbackReason;
    UPROPERTY()
    int32 Seed = 0;
    UPROPERTY()
    FName ShapeId;
    UPROPERTY()
    double GridStepCm = 0.0;
    UPROPERTY()
    int32 RequestedPathLength = 0;
    UPROPERTY()
    int32 PathLength = 0;
    UPROPERTY()
    int32 SecondBranchRoomCount = 0;
    UPROPERTY()
    bool bPocketRequested = false;
    UPROPERTY()
    bool bHasPocket = false;
    UPROPERTY()
    FName EntryMarkerId;
    UPROPERTY()
    FName EntryConnectionId;
    UPROPERTY()
    FGirlSaviorRoomOpeningRef EntryOpening;
    UPROPERTY()
    TArray<FGirlSaviorRoomOpeningRef> WallCaps;
    UPROPERTY()
    EGirlSaviorExpeditionSelectionProfile Profile = EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    UPROPERTY()
    int32 HeroLevel = 1;
    UPROPERTY()
    int32 UnlockedWeaponCount = 1;
    UPROPERTY()
    int32 RescuedHeroineCount = 0;
    UPROPERTY()
    int32 WeaponRankSum = 0;
    UPROPERTY()
    int32 SupportRankSum = 0;
    UPROPERTY()
    int32 PassiveRankSum = 0;
    UPROPERTY()
    double MissionMultiplier = 1.0;
    UPROPERTY()
    double ProgressFraction = 0.0;
    UPROPERTY()
    double DifficultyBudget = 1.0;
    UPROPERTY()
    double NormalizedDifficulty = 0.0;
    UPROPERTY()
    int32 BasePathLength = 9;
    UPROPERTY()
    TSet<FName> UnlockIds;
    UPROPERTY()
    TSet<FName> KnownThreatIds;
};

UENUM()
enum class EGirlSaviorExpeditionCheckpointRouteFormat : uint8
{
    Legacy,
    RuntimeGenerated
};

USTRUCT()
struct FGirlSaviorRuntimeCheckpointRoomBinding
{
    GENERATED_BODY()

    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    FName SourceId;
    UPROPERTY()
    FSoftObjectPath ModuleClass;
    UPROPERTY()
    uint64 ModuleGeometrySignature = 0;
};

UENUM()
enum class EGirlSaviorRuntimeCheckpointSideContentKind : uint8
{
    Trap,
    Elite,
    MiniBoss
};

UENUM()
enum class EGirlSaviorRuntimeCheckpointSideContentPhase : uint8
{
    Ready,
    Active,
    Resolved
};

USTRUCT()
struct FGirlSaviorRuntimeCheckpointSideContent
{
    GENERATED_BODY()

    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    FName SourceId;
    UPROPERTY()
    FName FamilyId;
    UPROPERTY()
    FName VariantId;
    UPROPERTY()
    FSoftObjectPath Definition;
    UPROPERTY()
    FName RewardCacheId;
    UPROPERTY()
    EGirlSaviorRuntimeCheckpointSideContentKind Kind = EGirlSaviorRuntimeCheckpointSideContentKind::Trap;
    UPROPERTY()
    EGirlSaviorRuntimeCheckpointSideContentPhase Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Ready;
    UPROPERTY()
    bool bRewardClaimed = false;
    UPROPERTY()
    FName MechanismStateId;
    UPROPERTY()
    TArray<FName> BoulderContacts;
    UPROPERTY()
    double PhaseRemainingSeconds = 0.0;
};

USTRUCT()
struct FGirlSaviorRuntimeCheckpointRoute
{
    GENERATED_BODY()

    static constexpr int32 MaxSpurs = 4;
    static constexpr int32 MaxDeclaredOpeningsPerRoom = 4;
    static constexpr int32 MaxWallCaps = 102;
    static constexpr int32 MaxPuzzles = MaxSpurs + 3;
    static constexpr int32 MaxSideContent = 12;
    static constexpr int32 MaxSourcesPerRoom = 10;

    UPROPERTY()
    FName ProfileId;
    UPROPERTY()
    int32 ProfileRevision = 0;
    UPROPERTY()
    FName RegionId;
    UPROPERTY()
    EGirlSaviorExpeditionMode Mode = EGirlSaviorExpeditionMode::LegacyCombat;
    UPROPERTY()
    FSoftObjectPath ArchClass;
    UPROPERTY()
    FSoftObjectPath GateClass;
    UPROPERTY()
    FSoftObjectPath WallCapClass;
    UPROPERTY()
    TArray<FName> PrimaryPath;
    UPROPERTY()
    TArray<FName> AlternatePath;
    UPROPERTY()
    TArray<FGirlSaviorRuntimeExpeditionSpur> Spurs;
    UPROPERTY()
    TArray<FName> OrderedMilestoneSourceIds;
    UPROPERTY()
    FName StartSourceId;
    UPROPERTY()
    FName EarlyExitSourceId;
    UPROPERTY()
    FName ObjectiveSourceId;
    UPROPERTY()
    FName FinalExitSourceId;
    UPROPERTY()
    FName FinalGateId;
    UPROPERTY()
    TArray<FGirlSaviorRuntimeCheckpointRoomBinding> RoomBindings;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointPuzzle> Puzzles;
    UPROPERTY()
    TArray<FGirlSaviorRuntimeCheckpointSideContent> SideContent;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointRoute
{
    GENERATED_BODY()

    static constexpr int32 MaxRoomCount = 32;

    UPROPERTY()
    int32 Revision = 1;
    UPROPERTY()
    uint64 BindingSignature = 0;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointRoom> Rooms;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointConnection> Connections;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointRoomSource> Sources;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointRoomSource> ConsumedSources;
    UPROPERTY()
    EGirlSaviorExpeditionCheckpointRescuePhase RescuePhase = EGirlSaviorExpeditionCheckpointRescuePhase::Inactive;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointAssembly Assembly;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointPuzzle Puzzle;
    UPROPERTY()
    EGirlSaviorExpeditionCheckpointRouteFormat Format = EGirlSaviorExpeditionCheckpointRouteFormat::Legacy;
    UPROPERTY()
    FGirlSaviorRuntimeCheckpointRoute Runtime;

    bool IsRuntimeGenerated() const { return Format == EGirlSaviorExpeditionCheckpointRouteFormat::RuntimeGenerated; }
    bool MatchesFrozenRuntimeRoute(const FGirlSaviorExpeditionCheckpointRoute& Other) const;
    bool PreservesRuntimeRouteProgressFrom(const FGirlSaviorExpeditionCheckpointRoute& Previous) const;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointWeapon
{
    GENERATED_BODY()

    void ApplySavedTuningTo(FGirlSaviorWeaponRow& Row) const;

    UPROPERTY()
    FName WeaponId;
    UPROPERTY()
    double DamagePerProjectile = 0.0;
    UPROPERTY()
    double ShotsPerSecond = 0.0;
    UPROPERTY()
    double ProjectileRadiusCm = 0.0;
    UPROPERTY()
    double ProjectileSpeedCmPerSecond = 0.0;
    UPROPERTY()
    double FullDamageDistanceCm = 0.0;
    UPROPERTY()
    double MaxDistanceCm = 0.0;
    UPROPERTY()
    int32 ProjectileCount = 0;
    UPROPERTY()
    double PelletStepDegrees = 0.0;
    UPROPERTY()
    int32 TightShotCount = 0;
    UPROPERTY()
    double TightSpreadDegrees = 0.0;
    UPROPERTY()
    double SustainedSpreadDegrees = 0.0;
    UPROPERTY()
    double SpreadResetSeconds = 0.0;
    UPROPERTY()
    double FireCooldownSeconds = 0.0;
    UPROPERTY()
    int32 ShotsInBurst = 0;
    UPROPERTY()
    double SpreadResetRemainingSeconds = 0.0;
    UPROPERTY()
    int32 RandomSeed = 0;
    UPROPERTY()
    FSoftObjectPath FirearmClass;
    UPROPERTY()
    FSoftObjectPath ProjectileClass;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointLaunch
{
    GENERATED_BODY()

    UPROPERTY()
    FSoftObjectPath MissionDefinition;
    UPROPERTY()
    FSoftObjectPath WeaponTable;
    UPROPERTY()
    double MaximumHealthMultiplier = 1.0;
    UPROPERTY()
    FName RewardWeaponId;

    UPROPERTY()
    FName PersonalRequestId;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointHero
{
    GENERATED_BODY()

    UPROPERTY()
    double Health = 1.0;
    UPROPERTY()
    double MaximumHealth = 1.0;
    UPROPERTY()
    double BaseBarrier = 0.0;
    UPROPERTY()
    double MaximumBaseBarrier = 0.0;
    UPROPERTY()
    double DashCooldownSeconds = 0.0;
    UPROPERTY()
    double DashProtectionSeconds = 0.0;
    UPROPERTY()
    double DashRemainingSeconds = 0.0;
    UPROPERTY()
    FVector DashDirection = FVector::ZeroVector;
    UPROPERTY()
    double DashSpeedCmPerSecond = 0.0;
    UPROPERTY()
    bool bDashSliding = false;
    UPROPERTY()
    int32 ActiveWeaponSlot = INDEX_NONE;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointWeapon> WeaponSlots;

    bool TryKeepCheckpointWeapons(TFunctionRef<bool(int32, FName)> CanKeepWeapon);
};

// Phase time is relative to the captured game clock, including actions due immediately.
USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointAttack
{
    GENERATED_BODY()

    UPROPERTY()
    int64 AttackId = 0;
    UPROPERTY()
    EGirlSaviorEnemyAttackPhase Phase = EGirlSaviorEnemyAttackPhase::Approach;
    UPROPERTY()
    EGirlSaviorEliteAttackKind EliteAttack = EGirlSaviorEliteAttackKind::None;
    UPROPERTY()
    double PhaseRemainingSeconds = 0.0;
    UPROPERTY()
    FVector Origin = FVector::ZeroVector;
    UPROPERTY()
    FVector Direction = FVector::ForwardVector;
    UPROPERTY()
    FVector FloorStart = FVector::ZeroVector;
    UPROPERTY()
    FVector FloorEnd = FVector::ZeroVector;
    UPROPERTY()
    double ChargeDistanceCm = 0.0;
    UPROPERTY()
    double CrestDistanceCm = 0.0;
    UPROPERTY()
    TArray<FVector> FloorPolygon;
    UPROPERTY()
    TArray<FVector> EliteWarningLines;
    UPROPERTY()
    bool bLocked = false;
    UPROPERTY()
    bool bContactApplied = false;
    UPROPERTY()
    bool bHoldsDangerousAttackSlot = false;
    UPROPERTY()
    double PhaseAgeSeconds = 0.0;
    UPROPERTY()
    double LockRemainingSeconds = 0.0;
    UPROPERTY()
    double NextHeavyAdmissionSeconds = 0.0;
    UPROPERTY()
    double NextStoneWaveSeconds = 0.0;
    UPROPERTY()
    double NextShapeRefreshSeconds = 0.0;
    UPROPERTY()
    double StraightRangeCm = 0.0;
    UPROPERTY()
    double LockedStraightRangeCm = 0.0;
    UPROPERTY()
    TArray<float> CurrentRangesCm;
    UPROPERTY()
    TArray<float> LockedRangesCm;
    UPROPERTY()
    TArray<float> LockedStonebreakerReachCm;
    UPROPERTY()
    TArray<float> CurrentStonebreakerReachCm;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointEnemy
{
    GENERATED_BODY()

    UPROPERTY()
    FName EnemyId;
    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    FName AuthoredSourceId;
    UPROPERTY()
    FName OccupiedRoomId;
    UPROPERTY()
    int64 WaveGroupId = 0;
    UPROPERTY()
    int32 WaveMemberIndex = INDEX_NONE;
    UPROPERTY()
    int64 RegistrationOrder = 0;
    UPROPERTY()
    EGirlSaviorEnemyRole Role = EGirlSaviorEnemyRole::Pursuer;
    UPROPERTY()
    FSoftObjectPath Definition;
    UPROPERTY()
    FVector Location = FVector::ZeroVector;
    UPROPERTY()
    FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY()
    double Health = 1.0;
    UPROPERTY()
    double MaximumHealth = 1.0;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointAttack Attack;
    // The Step can overlap an active seam. Attack holds only the floor threat.
    UPROPERTY()
    double SeamCooldown = 0;
    UPROPERTY()
    double StepCooldown = 0;
    UPROPERTY()
    double RiftRecovery = 0;
    UPROPERTY()
    double StepWindup = 0;
    UPROPERTY()
    FVector RiftExit = FVector::ZeroVector;
    UPROPERTY()
    double Barrier = 0.0;
    UPROPERTY()
    bool bUsesGeneratedTuning = false;
    UPROPERTY()
    int32 ConsecutivePathFailures = 0;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointWaveMember
{
    GENERATED_BODY()

    UPROPERTY()
    EGirlSaviorEnemyRole Role = EGirlSaviorEnemyRole::Pursuer;
    UPROPERTY()
    FName PlacementId;
    UPROPERTY()
    int32 EntranceSlotIndex = INDEX_NONE;
    UPROPERTY()
    FVector Location = FVector::ZeroVector;
    UPROPERTY()
    FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY()
    int32 FiniteRecipeMemberIndex = INDEX_NONE;
};

// The pending group ID distinguishes no reservation from a reservation due immediately.
USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointWave
{
    GENERATED_BODY()

    UPROPERTY()
    FName PressureRoomId;
    UPROPERTY()
    FName LastApproachId;
    UPROPERTY()
    FVector LastApproachLocation = FVector::ZeroVector;
    UPROPERTY()
    bool bHasLastApproachLocation = false;
    UPROPERTY()
    bool bHasLastCommit = false;
    UPROPERTY()
    bool bPendingIntroduction = false;
    UPROPERTY()
    int64 NextGroupId = 1;
    UPROPERTY()
    int32 RandomSeed = 0;
    UPROPERTY()
    int32 GroupsCommitted = 0;
    UPROPERTY()
    int32 GroupsRetired = 0;
    UPROPERTY()
    double LastCommitAgeSeconds = 0.0;
    UPROPERTY()
    double NextQueryDelaySeconds = 0.0;
    UPROPERTY()
    TSet<FName> ServedIntroductionRoomIds;
    UPROPERTY()
    int64 PendingGroupId = 0;
    UPROPERTY()
    FName PendingRoomId;
    UPROPERTY()
    FName PendingEntranceId;
    UPROPERTY()
    FSoftObjectPath PendingProfile;
    UPROPERTY()
    double PendingDelaySeconds = 0.0;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointWaveMember> PendingMembers;
    UPROPERTY()
    TMap<FName, int64> CommittedFiniteWaveGroups; // Record version 9.
    UPROPERTY()
    TMap<FName, uint8> FiniteEncounterSpawnedMembers;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointProjectile
{
    GENERATED_BODY()

    UPROPERTY()
    int64 ProjectileId = 0;
    UPROPERTY()
    int64 AttackId = 0;
    UPROPERTY()
    int64 ShotGroupId = 0;
    UPROPERTY()
    FName SourceId;
    UPROPERTY()
    FName WeaponId;
    UPROPERTY()
    FName OwnerEnemyId;
    UPROPERTY()
    FSoftObjectPath ProjectileClass;
    UPROPERTY()
    EGirlSaviorFaction Faction = EGirlSaviorFaction::Hero;
    UPROPERTY()
    EGirlSaviorDamageDelivery Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
    UPROPERTY()
    FVector Location = FVector::ZeroVector;
    UPROPERTY()
    FVector Direction = FVector::ForwardVector;
    UPROPERTY()
    double PhysicalDamage = 0.0;
    UPROPERTY()
    double MagicalDamage = 0.0;
    UPROPERTY()
    double RadiusCm = 0.0;
    UPROPERTY()
    double SpeedCmPerSecond = 0.0;
    UPROPERTY()
    double DistanceTraveledCm = 0.0;
    UPROPERTY()
    double FullDamageDistanceCm = 0.0;
    UPROPERTY()
    double MaxDistanceCm = 0.0;
    UPROPERTY()
    double RemainingLifetimeSeconds = 0.0;
    UPROPERTY()
    bool bApplyDamageFalloff = false;
    UPROPERTY()
    bool bResolveClippedEndContact = false;
    UPROPERTY()
    bool bHoldsDangerousAttackSlot = false;
    UPROPERTY()
    FVector Origin = FVector::ZeroVector;
    UPROPERTY()
    FString Cause;
    UPROPERTY()
    bool bHasTrail = false;
    UPROPERTY()
    float TrailLengthCm = 0.0f;
    UPROPERTY()
    float TrailWidth = 0.0f;
    UPROPERTY()
    float TrailFadeSeconds = 0.0f;
    UPROPERTY()
    FLinearColor TrailColor = FLinearColor::Transparent;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointCombat
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointEnemy> Enemies;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointRoomSource> DefeatedAuthoredSources;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointProjectile> Projectiles;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointWave Wave;
    UPROPERTY()
    int64 LastAttackId = 0;
    UPROPERTY()
    int64 NextEnemyRegistrationOrder = 0;
    UPROPERTY()
    bool bHasRuntimeState = false;
    UPROPERTY()
    bool bCombatActive = false;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointSupportSlow
{
    GENERATED_BODY()

    UPROPERTY()
    FName EnemyId;
    UPROPERTY()
    double RemainingSeconds = 0.0;
    UPROPERTY()
    double SpeedMultiplier = 1.0;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointSupportTurret
{
    GENERATED_BODY()

    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    FVector FloorLocation = FVector::ZeroVector;
    UPROPERTY()
    int32 NextShotIndex = 0;
    UPROPERTY()
    double NextShotDelaySeconds = 0.0;
};

// An empty heroine ID preserves an empty position in the ordered support slots.
USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointSupportSlot
{
    GENERATED_BODY()

    UPROPERTY()
    FName HeroineId;
    UPROPERTY()
    FName ActiveAbilityId;
    UPROPERTY()
    FName PassiveAbilityId;
    UPROPERTY()
    int32 ActiveRank = 0;
    UPROPERTY()
    int32 PassiveRank = 0;
    UPROPERTY()
    int32 Charges = 0;
    UPROPERTY()
    int32 Stacks = 0;
    UPROPERTY()
    double CooldownSeconds = 0.0;
    UPROPERTY()
    double SealReduction = 0.0;
    UPROPERTY()
    double SealRemainingSeconds = 0.0;
    UPROPERTY()
    double BarrierCapacity = 0.0;
    UPROPERTY()
    double BarrierAmount = 0.0;
    UPROPERTY()
    double BarrierRechargeRemainingSeconds = 0.0;
    UPROPERTY()
    bool bBarrierRechargePending = false;
    UPROPERTY()
    bool bSealActive = false;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointSupportSlow> Slows;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointSupportTurret Turret;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointCampfire
{
    GENERATED_BODY()

    UPROPERTY()
    FName SourceId;
    UPROPERTY()
    FName RoomId;
    UPROPERTY()
    EGirlSaviorCampfirePhase Phase = EGirlSaviorCampfirePhase::Unlit;
    UPROPERTY()
    double BurnRemainingSeconds = 0.0;
    UPROPERTY()
    double FadeRemainingSeconds = 0.0;
    UPROPERTY()
    bool bFadeWarningPending = false;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpointUpgrades
{
    GENERATED_BODY()

    UPROPERTY()
    FSoftObjectPath Catalog;
    UPROPERTY()
    int32 CatalogRevision = 0;
    UPROPERTY()
    TArray<FName> AcquiredCardIds;
    UPROPERTY()
    TSet<FName> CheckedSourceIds;
    UPROPERTY()
    TArray<FName> QueuedSourceIds;
    UPROPERTY()
    FName PendingSourceId;
    UPROPERTY()
    TArray<FName> PendingCardIds;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionCheckpoint
{
    GENERATED_BODY()

    static constexpr int32 ResourceGatheringRecordVersion = 5;
    static constexpr int32 ReconnaissanceRecordVersion = 6;
    static constexpr int32 PersonalRequestRecordVersion = 7;
    static constexpr int32 TypeSnapshotRecordVersion = 8;
    static constexpr int32 FiniteEncounterRecordVersion = 9;
    static constexpr int32 FiniteEncounterBatchRecordVersion = 10;
    static constexpr int32 RuntimeRouteRecordVersion = 11;
    static constexpr int32 CurrentRecordVersion = FiniteEncounterBatchRecordVersion;
    static constexpr int32 VisitRecordVersion = 12;
    static constexpr int32 LatestSupportedRecordVersion = VisitRecordVersion;
    UPROPERTY()
    int32 RecordVersion = CurrentRecordVersion;
    UPROPERTY()
    FGuid RunId;
    UPROPERTY()
    FGuid OperationId;
    UPROPERTY()
    FName MissionId;
    UPROPERTY()
    FSoftObjectPath DestinationMap;
    UPROPERTY()
    EGirlSaviorExpeditionResultRunType RunType = EGirlSaviorExpeditionResultRunType::Weapon;
    UPROPERTY()
    EGirlSaviorExpeditionCheckpointTrigger Trigger = EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointMarker Marker;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointRoute Route;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointLaunch Launch;
    UPROPERTY()
    FGirlSaviorExpeditionObjectiveSnapshot Objective;
    UPROPERTY()
    FGirlSaviorExpeditionExperienceReceipt Experience;
    UPROPERTY()
    FGirlSaviorRunLootSnapshot Loot;

    UPROPERTY()
    TMap<FName, int32> DepositedMaterials;
    UPROPERTY()
    double FrozenRescueChargeSeconds = 0.;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointWeapon> InactiveWeapons;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointSupportSlot> InactiveSupport;

    FGirlSaviorRunLootSnapshot MakeLiveLootSnapshot() const;

    UPROPERTY()
    FGirlSaviorExpeditionCheckpointHero Hero;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointCombat Combat;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointSupportSlot> SupportSlots;
    UPROPERTY()
    TArray<FGirlSaviorExpeditionCheckpointCampfire> Campfires;
    UPROPERTY()
    FGirlSaviorExpeditionCheckpointUpgrades Upgrades;
    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> RescueObjectiveAwards;
    UPROPERTY()
    FName ResourceGatheringEarlyTargetCacheId;
    UPROPERTY()
    FName ResourceGatheringSharedTargetCacheId;
    UPROPERTY()
    FName ResourceGatheringFinalCacheId;
    UPROPERTY()
    FName ResourceGatheringFinalGateId;
    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> ResourceGatheringObjectiveAwards;
    UPROPERTY()
    FGirlSaviorReconnaissanceSpec Reconnaissance;
    UPROPERTY()
    FName ReconnaissanceFinalGateId;
    UPROPERTY()
    FGirlSaviorExpeditionTypeSnapshot TypeSnapshot;

    bool IsStructurallyValid() const;
    bool HasValidFiniteEncounterState() const;
    bool MatchesRescueReceipt(const FGirlSaviorRescueObjectiveReceipt& Receipt) const;
    bool MatchesIntent(const FGirlSaviorExpeditionCheckpoint& Other) const;
    bool Serialize(FArchive& Ar);
};

template<>
struct TStructOpsTypeTraits<FGirlSaviorExpeditionCheckpoint>
    : TStructOpsTypeTraitsBase2<FGirlSaviorExpeditionCheckpoint>
{
    enum { WithSerializer = true };
};
