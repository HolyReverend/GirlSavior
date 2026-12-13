#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionTypeProfile.h"
#include "GirlSaviorExpeditionSelectionTypes.generated.h"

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
    FGirlSaviorExpeditionTypeSnapshot TypeSnapshot;

    const FGirlSaviorExpeditionTypeTuning& GetTypeTuning() const;
};

enum class EGirlSaviorExpeditionRandomPurpose : uint32
{
    // Keep the original value so existing seeds produce the same finite encounters.
    EncounterRecipe = 5,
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
