#pragma once

#include "CoreMinimal.h"

enum class EGirlSaviorRuntimeExpeditionSideRole : uint8
{
    Puzzle,
    Elite,
    MiniBoss,
};

struct FGirlSaviorRuntimeExpeditionSideEndpoint
{
    FName RoomId;
    TArray<FName> PuzzleFamilyIds;
    bool bEliteEligible = false;
    bool bMiniBossEligible = false;
};

struct FGirlSaviorRuntimeExpeditionSideAssignment
{
    FName RoomId;
    EGirlSaviorRuntimeExpeditionSideRole Role = EGirlSaviorRuntimeExpeditionSideRole::Puzzle;
    FName PuzzleFamilyId;
    bool operator==(const FGirlSaviorRuntimeExpeditionSideAssignment&) const = default;
};

struct FGirlSaviorRuntimeExpeditionSidePatternPair
{
    FName GuaranteedPuzzleRoomId;
    // Bits refer to endpoints ordered by lexical room ID.
    uint8 FirstBattleMask = 0;
    uint8 SecondBattleMask = 0;
};

enum class EGirlSaviorRuntimeExpeditionChallengeKind : uint8
{
    Puzzle,
    Trap,
};

struct FGirlSaviorRuntimeExpeditionChallenge
{
    FName RoomId;
    FName FamilyId;
    EGirlSaviorRuntimeExpeditionChallengeKind Kind = EGirlSaviorRuntimeExpeditionChallengeKind::Puzzle;
    bool bMandatoryOrTerminalPuzzle = false;
};

struct FGirlSaviorRuntimeExpeditionContentLink
{
    FName FirstRoomId;
    FName SecondRoomId;
};

struct FGirlSaviorRuntimeExpeditionChallengeQuotas
{
    int32 Puzzles = 0;
    int32 Traps = 0;
};

namespace GirlSavior::ExpeditionAssembly
{
// The predicate checks shared route constraints using complete concrete puzzle and battle assignments.
using FRuntimeExpeditionSideEligibility =
    TFunctionRef<bool(TConstArrayView<FGirlSaviorRuntimeExpeditionSideAssignment>)>;

GIRLSAVIOR_API bool TryAssignRuntimeExpeditionSideContent(
    TConstArrayView<FGirlSaviorRuntimeExpeditionSideEndpoint> Endpoints, int32 Seed,
    FRuntimeExpeditionSideEligibility IsAllocationEligible,
    TArray<FGirlSaviorRuntimeExpeditionSideAssignment>& OutAssignments, int32 MiniBossPercent = 25);

GIRLSAVIOR_API TArray<FGirlSaviorRuntimeExpeditionSidePatternPair> EnumerateRuntimeExpeditionSidePatternPairs(
    TConstArrayView<FGirlSaviorRuntimeExpeditionSideEndpoint> Endpoints,
    FRuntimeExpeditionSideEligibility IsAllocationEligible);

GIRLSAVIOR_API int32 GetRequiredRuntimeExpeditionGateCount(int32 PhysicalRoomCount);

GIRLSAVIOR_API FGirlSaviorRuntimeExpeditionChallengeQuotas GetRuntimeExpeditionChallengeQuotas(
    int32 PhysicalRoomCount, int32 MandatoryOrTerminalPuzzleCount);

// Use physical connections, including spur links and both fork legs, and complete projected routes.
GIRLSAVIOR_API bool ValidateRuntimeExpeditionChallengePacing(
    TConstArrayView<FName> RoomIds, TConstArrayView<FGirlSaviorRuntimeExpeditionContentLink> Links,
    TConstArrayView<FName> PrimaryPath, TConstArrayView<FName> AlternatePath,
    TConstArrayView<FGirlSaviorRuntimeExpeditionChallenge> Challenges,
    const TSet<FName>& OrdinaryCombatRoomIds, FString& OutReason);
}
