#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorExpeditionSelectionTypes.generated.h"

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionSelectionProfile : uint8
{
    ResourceGathering,
    Reconnaissance,
    Hunt,
    WeaponSearch,
    Rescue,
};

struct FGirlSaviorExpeditionProgressInputs
{
    int32 HeroLevel = 1;
    int32 UnlockedWeaponCount = 1;
    int32 RescuedHeroineCount = 0;
    int32 WeaponRankSum = 0;
    int32 SupportRankSum = 0;
    int32 PassiveRankSum = 0;
};

struct FGirlSaviorExpeditionLaunchBudget
{
    EGirlSaviorExpeditionSelectionProfile Profile = EGirlSaviorExpeditionSelectionProfile::ResourceGathering;
    FGirlSaviorExpeditionProgressInputs Progress;
    double MissionMultiplier = 1.0;
    double ProgressFraction = 0.0;
    double DifficultyBudget = 1.0;
    double NormalizedDifficulty = 0.0;
    int32 BasePathLength = 9;
};

enum class EGirlSaviorExpeditionRandomPurpose : uint32
{
    Length = 1,
    Pocket = 2,
    Layout = 3,
};

struct FGirlSaviorExpeditionRouteLength
{
    int32 PathLength = 0;
    int32 SecondBranchRoomCount = 0;
    bool bHasPocket = false;

    int32 GetTotalRoomCount() const { return PathLength + SecondBranchRoomCount + int32(bHasPocket); }
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionRoomContentType : uint8
{
    Quiet,
    Ordinary,
    Elite,
    Puzzle,
    Trap,
    Mixed,
    ResourceEvent,
};

struct FGirlSaviorExpeditionRoomTypeWeight
{
    EGirlSaviorExpeditionRoomContentType Type;
    double Probability;
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionPuzzleRole : uint8
{
    None,
    Blocking,
    Side,
};

struct FGirlSaviorExpeditionContentCounts
{
    int32 ExtraElites = 0;
    int32 Puzzles = 0;
    int32 Traps = 0;
    int32 Mixed = 0;
};

struct FGirlSaviorExpeditionEligibilityFacts
{
    TSet<FName> UnlockIds;
    TSet<FName> KnownThreatIds;
};

// The planner projects the legal physical options into one row per template/variant pair for this slot.
struct FGirlSaviorExpeditionRoomVariant
{
    FName TemplateId;
    FName VariantId;
    FName FamilyId;
    EGirlSaviorExpeditionRoomContentType Type = EGirlSaviorExpeditionRoomContentType::Quiet;
    int32 Tier = 1;
    TSet<FName> AllowedSlotRoles;
    TSet<FName> RequiredUnlockIds;
    TSet<FName> RequiredKnownThreatIds;
    TOptional<TSet<FName>> AllowedPursuitThreatIds;
    int32 UsableApproachCount = 0;
    int32 MinimumUsableApproaches = 0;
    bool bHeavy = false;
    bool bMissionTarget = false;
    bool bBoss = false;
    bool bContainsExtraElite = false;
    EGirlSaviorExpeditionPuzzleRole PuzzleRole = EGirlSaviorExpeditionPuzzleRole::None;
    bool bContainsTrap = false;
    bool bHasSafeTrapBypass = false;
    int32 ActiveTrapAreaCount = 1;
};

struct FGirlSaviorExpeditionRoomSlot
{
    FName RoleId;
    FName RequiredVariantId;
    FGirlSaviorExpeditionEligibilityFacts Eligibility;
    TSet<FName> IncomingPursuitThreatIds;
    int32 MaximumTier = 1;
    bool bAllowsHeavyContent = true;
    bool bAllowsBlockingPuzzle = false;
    bool bAllowsSidePuzzle = false;
    FGirlSaviorExpeditionContentCounts UsedContent;
    FGirlSaviorExpeditionContentCounts ContentCaps{ 1, 1, 1, 1 };
    TMap<FName, double> TemplateBaseWeights;
};

struct FGirlSaviorExpeditionRoomChoice
{
    EGirlSaviorExpeditionRoomContentType Type;
    FName TemplateId;
    FName VariantId;

    bool operator==(const FGirlSaviorExpeditionRoomChoice&) const = default;
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionWaveMode : uint8
{
    Ordinary,
    Quiet,
    Authored,
};

struct FGirlSaviorExpeditionWaveLimits
{
    EGirlSaviorExpeditionWaveMode Mode = EGirlSaviorExpeditionWaveMode::Ordinary;
    int32 BaseTargetCount = 5;
    double BaseIntervalSeconds = 6.0;
    int32 BaseRefillThreshold = 1;
    int32 BaseMaximumGroupSize = 4;
    int32 RoomCapacity = 8;
    int32 ApproachCapacity = 4;
};

struct FGirlSaviorResolvedWaveSettings
{
    int32 TargetCount = 0;
    int32 RefillThreshold = 0;
    double IntervalSeconds = 0.0;
    int32 MaximumGroupSize = 0;
    int32 ContentTier = 1;
    double EnemyHealthScale = 1.0;
    double EnemyDamageScale = 1.0;

    bool operator==(const FGirlSaviorResolvedWaveSettings&) const = default;
};
