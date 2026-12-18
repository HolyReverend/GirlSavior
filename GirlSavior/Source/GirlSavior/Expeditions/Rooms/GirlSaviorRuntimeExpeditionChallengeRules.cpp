#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionChallengeRules.h"

#include "Algo/Unique.h"
#include "Math/RandomStream.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using FEndpoint = FGirlSaviorRuntimeExpeditionSideEndpoint;
using FAssignment = FGirlSaviorRuntimeExpeditionSideAssignment;
using ESideRole = EGirlSaviorRuntimeExpeditionSideRole;
using EChallengeKind = EGirlSaviorRuntimeExpeditionChallengeKind;

constexpr int32 MaximumEndpointCount = 4;

struct FSidePattern
{
    TArray<TArray<FAssignment>> WitnessesByMiniBossMask;
};

struct FSideOptions
{
    TArray<FSidePattern> PatternsByBattleMask;
    TArray<TArray<FGirlSaviorRuntimeExpeditionSidePatternPair>> PairsByGuaranteedEndpoint;
};

bool TryResolvePuzzleFamilies(TConstArrayView<FEndpoint> Endpoints, int32 EndpointIndex,
    FRuntimeExpeditionSideEligibility IsAllocationEligible, TArray<FAssignment>& Assignments,
    TSet<FName>& UsedPuzzleFamilies)
{
    if (EndpointIndex == Endpoints.Num())
    {
        return IsAllocationEligible(Assignments);
    }

    FAssignment& Assignment = Assignments[EndpointIndex];
    if (Assignment.Role != ESideRole::Puzzle)
    {
        return TryResolvePuzzleFamilies(Endpoints, EndpointIndex + 1, IsAllocationEligible,
            Assignments, UsedPuzzleFamilies);
    }

    for (const FName FamilyId : Endpoints[EndpointIndex].PuzzleFamilyIds)
    {
        if (UsedPuzzleFamilies.Contains(FamilyId))
        {
            continue;
        }
        Assignment.PuzzleFamilyId = FamilyId;
        UsedPuzzleFamilies.Add(FamilyId);
        if (TryResolvePuzzleFamilies(Endpoints, EndpointIndex + 1, IsAllocationEligible,
            Assignments, UsedPuzzleFamilies))
        {
            return true;
        }
        UsedPuzzleFamilies.Remove(FamilyId);
    }
    return false;
}

FSidePattern ResolveSidePattern(TConstArrayView<FEndpoint> Endpoints, int32 BattleMask,
    FRuntimeExpeditionSideEligibility IsAllocationEligible)
{
    for (int32 Index = 0; Index < Endpoints.Num(); ++Index)
    {
        const FEndpoint& Endpoint = Endpoints[Index];
        if ((BattleMask & (1 << Index)) && !(Endpoint.bEliteEligible && Endpoint.bMiniBossEligible))
        {
            return {};
        }
    }

    FSidePattern Pattern;
    Pattern.WitnessesByMiniBossMask.SetNum(BattleMask + 1);
    // Enumerate all subtype outcomes before any draw, including all-elite and all-mini-boss.
    for (int32 MiniBossMask = BattleMask;; MiniBossMask = (MiniBossMask - 1) & BattleMask)
    {
        TArray<FAssignment>& Assignments = Pattern.WitnessesByMiniBossMask[MiniBossMask];
        for (int32 Index = 0; Index < Endpoints.Num(); ++Index)
        {
            const int32 EndpointBit = 1 << Index;
            ESideRole Role = ESideRole::Puzzle;
            if (BattleMask & EndpointBit)
            {
                Role = (MiniBossMask & EndpointBit) ? ESideRole::MiniBoss : ESideRole::Elite;
            }
            Assignments.Add({Endpoints[Index].RoomId, Role});
        }
        TSet<FName> UsedPuzzleFamilies;
        if (!TryResolvePuzzleFamilies(Endpoints, 0, IsAllocationEligible, Assignments, UsedPuzzleFamilies))
        {
            return {};
        }
        if (MiniBossMask == 0)
        {
            break;
        }
    }
    return Pattern;
}

FSideOptions ResolveSideOptions(TConstArrayView<FEndpoint> Endpoints,
    FRuntimeExpeditionSideEligibility IsAllocationEligible, FRandomStream* FamilyRandom = nullptr)
{
    if (Endpoints.IsEmpty() || Endpoints.Num() > MaximumEndpointCount)
    {
        return {};
    }

    TArray<FEndpoint> SortedEndpoints(Endpoints);
    SortedEndpoints.Sort([](const FEndpoint& First, const FEndpoint& Second)
    {
        return First.RoomId.LexicalLess(Second.RoomId);
    });
    for (int32 Index = 0; Index < SortedEndpoints.Num(); ++Index)
    {
        FEndpoint& Endpoint = SortedEndpoints[Index];
        if (Endpoint.RoomId.IsNone() || (Index > 0 && Endpoint.RoomId == SortedEndpoints[Index - 1].RoomId))
        {
            return {};
        }
        Endpoint.PuzzleFamilyIds.Remove(NAME_None);
        Endpoint.PuzzleFamilyIds.Sort(FNameLexicalLess());
        Endpoint.PuzzleFamilyIds.SetNum(Algo::Unique(Endpoint.PuzzleFamilyIds));
        // Shuffle after canonicalization so Data Asset ordering cannot bias the first valid match.
        if (FamilyRandom)
        {
            for (int32 Last = Endpoint.PuzzleFamilyIds.Num() - 1; Last > 0; --Last)
            {
                Endpoint.PuzzleFamilyIds.Swap(Last, FamilyRandom->RandHelper(Last + 1));
            }
        }
    }

    const int32 PatternCount = 1 << SortedEndpoints.Num();
    FSideOptions Options;
    Options.PatternsByBattleMask.SetNum(PatternCount);
    // All non-guaranteed patterns can be shared across choices of the guaranteed endpoint.
    for (int32 BattleMask = 0; BattleMask < PatternCount - 1; ++BattleMask)
    {
        Options.PatternsByBattleMask[BattleMask] = ResolveSidePattern(SortedEndpoints, BattleMask, IsAllocationEligible);
    }

    for (int32 GuaranteedIndex = 0; GuaranteedIndex < SortedEndpoints.Num(); ++GuaranteedIndex)
    {
        const int32 GuaranteedBit = 1 << GuaranteedIndex;
        const int32 FreeEndpointMask = (PatternCount - 1) ^ GuaranteedBit;
        TArray<FGirlSaviorRuntimeExpeditionSidePatternPair> Pairs;
        for (int32 BattleMask = 0; BattleMask < PatternCount; ++BattleMask)
        {
            if (BattleMask & GuaranteedBit)
            {
                continue;
            }
            const int32 ComplementMask = BattleMask ^ FreeEndpointMask;
            if (BattleMask <= ComplementMask
                && !Options.PatternsByBattleMask[BattleMask].WitnessesByMiniBossMask.IsEmpty()
                && !Options.PatternsByBattleMask[ComplementMask].WitnessesByMiniBossMask.IsEmpty())
            {
                Pairs.Add({SortedEndpoints[GuaranteedIndex].RoomId,
                    static_cast<uint8>(BattleMask), static_cast<uint8>(ComplementMask)});
            }
        }
        if (!Pairs.IsEmpty())
        {
            Options.PairsByGuaranteedEndpoint.Add(MoveTemp(Pairs));
        }
    }
    return Options;
}

bool RejectPacing(FString& OutReason, const TCHAR* Reason)
{
    OutReason = Reason;
    return false;
}

bool HasOrdinaryCombatRatio(int32 OrdinaryCombatCount, int32 ChallengeCount)
{
    return OrdinaryCombatCount >= 2 * ChallengeCount;
}

bool IsCompletePathPaced(TConstArrayView<FName> Path, const TMap<FName, TSet<FName>>& NeighborsByRoom,
    const TSet<FName>& ChallengeRoomIds, const TSet<FName>& OrdinaryCombatRoomIds)
{
    TSet<FName> Visited;
    int32 ChallengeCount = 0;
    int32 OrdinaryCombatCount = 0;
    for (int32 Index = 0; Index < Path.Num(); ++Index)
    {
        const FName RoomId = Path[Index];
        const TSet<FName>* Neighbors = NeighborsByRoom.Find(RoomId);
        if (!Neighbors || Visited.Contains(RoomId) || (Index > 0 && !Neighbors->Contains(Path[Index - 1])))
        {
            return false;
        }
        Visited.Add(RoomId);
        ChallengeCount += ChallengeRoomIds.Contains(RoomId) ? 1 : 0;
        OrdinaryCombatCount += OrdinaryCombatRoomIds.Contains(RoomId) ? 1 : 0;
    }
    return HasOrdinaryCombatRatio(OrdinaryCombatCount, ChallengeCount);
}
}

bool TryAssignRuntimeExpeditionSideContent(TConstArrayView<FEndpoint> Endpoints, int32 Seed,
    FRuntimeExpeditionSideEligibility IsAllocationEligible, TArray<FAssignment>& OutAssignments, int32 MiniBossPercent)
{
    OutAssignments.Reset();
    FRandomStream FamilyRandom(Seed ^ 0x151DAC37);
    const FSideOptions Options = ResolveSideOptions(Endpoints, IsAllocationEligible, &FamilyRandom);
    if (Options.PairsByGuaranteedEndpoint.IsEmpty())
    {
        return false;
    }

    FRandomStream PatternRandom(Seed);
    const TArray<FGirlSaviorRuntimeExpeditionSidePatternPair>& Pairs =
        Options.PairsByGuaranteedEndpoint[PatternRandom.RandHelper(Options.PairsByGuaranteedEndpoint.Num())];
    const FGirlSaviorRuntimeExpeditionSidePatternPair& Pair =
        Pairs[PatternRandom.RandHelper(Pairs.Num())];
    const int32 BattleMask = PatternRandom.RandHelper(2) == 0 ? Pair.FirstBattleMask : Pair.SecondBattleMask;
    FRandomStream SubtypeRandom(Seed ^ 0x4C8A12D3);
    int32 MiniBossMask = 0;
    for (int32 Index = 0; Index < Endpoints.Num(); ++Index)
    {
        const int32 EndpointBit = 1 << Index;
        if ((BattleMask & EndpointBit) && SubtypeRandom.GetFraction() < MiniBossPercent / 100.0)
        {
            MiniBossMask |= EndpointBit;
        }
    }
    OutAssignments = Options.PatternsByBattleMask[BattleMask].WitnessesByMiniBossMask[MiniBossMask];
    return true;
}

TArray<FGirlSaviorRuntimeExpeditionSidePatternPair> EnumerateRuntimeExpeditionSidePatternPairs(
    TConstArrayView<FEndpoint> Endpoints, FRuntimeExpeditionSideEligibility IsAllocationEligible)
{
    TArray<FGirlSaviorRuntimeExpeditionSidePatternPair> Pairs;
    const FSideOptions Options = ResolveSideOptions(Endpoints, IsAllocationEligible);
    for (const TArray<FGirlSaviorRuntimeExpeditionSidePatternPair>& EndpointPairs : Options.PairsByGuaranteedEndpoint)
    {
        Pairs.Append(EndpointPairs);
    }
    return Pairs;
}

int32 GetRequiredRuntimeExpeditionGateCount(int32 PhysicalRoomCount)
{
    return PhysicalRoomCount >= 30 ? 1 : 0;
}

FGirlSaviorRuntimeExpeditionChallengeQuotas GetRuntimeExpeditionChallengeQuotas(
    int32 PhysicalRoomCount, int32 MandatoryOrTerminalPuzzleCount)
{
    const int32 BoundedRoomCount = FMath::Clamp(PhysicalRoomCount, 0, 50);
    return {
        FMath::Max(FMath::Clamp(BoundedRoomCount / 15, 1, 3), MandatoryOrTerminalPuzzleCount),
        FMath::Clamp((BoundedRoomCount + 7) / 15, 1, 3),
    };
}

bool ValidateRuntimeExpeditionChallengePacing(TConstArrayView<FName> RoomIds,
    TConstArrayView<FGirlSaviorRuntimeExpeditionContentLink> Links, TConstArrayView<FName> PrimaryPath,
    TConstArrayView<FName> AlternatePath, TConstArrayView<FGirlSaviorRuntimeExpeditionChallenge> Challenges,
    const TSet<FName>& OrdinaryCombatRoomIds, FString& OutReason)
{
    OutReason.Reset();
    if (RoomIds.IsEmpty() || RoomIds.Num() > 50 || PrimaryPath.IsEmpty()
        || (!AlternatePath.IsEmpty() && (AlternatePath[0] != PrimaryPath[0]
            || AlternatePath.Last() != PrimaryPath.Last())))
    {
        return RejectPacing(OutReason, TEXT("Challenge pacing requires complete paths on a physical route of up to 50 rooms."));
    }

    TMap<FName, TSet<FName>> NeighborsByRoom;
    for (const FName RoomId : RoomIds)
    {
        if (RoomId.IsNone() || NeighborsByRoom.Contains(RoomId))
        {
            return RejectPacing(OutReason, TEXT("Physical room IDs must be present and unique."));
        }
        NeighborsByRoom.Add(RoomId);
    }
    for (const FGirlSaviorRuntimeExpeditionContentLink& Link : Links)
    {
        TSet<FName>* FirstNeighbors = NeighborsByRoom.Find(Link.FirstRoomId);
        TSet<FName>* SecondNeighbors = NeighborsByRoom.Find(Link.SecondRoomId);
        if (!FirstNeighbors || !SecondNeighbors || FirstNeighbors == SecondNeighbors)
        {
            return RejectPacing(OutReason, TEXT("Challenge pacing link must connect two different physical rooms."));
        }
        FirstNeighbors->Add(Link.SecondRoomId);
        SecondNeighbors->Add(Link.FirstRoomId);
    }

    TSet<FName> ReachableRooms;
    TArray<FName> PendingRooms;
    if (NeighborsByRoom.Contains(PrimaryPath[0]))
    {
        ReachableRooms.Add(PrimaryPath[0]);
        PendingRooms.Add(PrimaryPath[0]);
    }
    for (int32 Index = 0; Index < PendingRooms.Num(); ++Index)
    {
        for (const FName NeighborId : NeighborsByRoom.FindChecked(PendingRooms[Index]))
        {
            bool bAlreadyReachable;
            ReachableRooms.Add(NeighborId, &bAlreadyReachable);
            if (!bAlreadyReachable)
            {
                PendingRooms.Add(NeighborId);
            }
        }
    }
    if (ReachableRooms.Num() != RoomIds.Num())
    {
        return RejectPacing(OutReason, TEXT("Every physical room must be reachable over the declared links."));
    }

    TSet<FName> ChallengeRoomIds;
    TSet<FName> PuzzleFamilies;
    TSet<FName> TrapFamilies;
    int32 MandatoryOrTerminalPuzzleCount = 0;
    for (const FGirlSaviorRuntimeExpeditionChallenge& Challenge : Challenges)
    {
        if (!NeighborsByRoom.Contains(Challenge.RoomId) || Challenge.FamilyId.IsNone()
            || ChallengeRoomIds.Contains(Challenge.RoomId))
        {
            return RejectPacing(OutReason, TEXT("Each challenge requires a real room and named family, with one challenge per room."));
        }
        ChallengeRoomIds.Add(Challenge.RoomId);
        TSet<FName>* Families = nullptr;
        switch (Challenge.Kind)
        {
        case EChallengeKind::Puzzle:
            Families = &PuzzleFamilies;
            MandatoryOrTerminalPuzzleCount += Challenge.bMandatoryOrTerminalPuzzle ? 1 : 0;
            break;
        case EChallengeKind::Trap:
            if (Challenge.bMandatoryOrTerminalPuzzle)
            {
                return RejectPacing(OutReason, TEXT("Only mandatory or terminal puzzles can raise the puzzle quota."));
            }
            Families = &TrapFamilies;
            break;
        default:
            return RejectPacing(OutReason, TEXT("Unknown challenge kind."));
        }
        if (Families->Contains(Challenge.FamilyId))
        {
            return RejectPacing(OutReason, TEXT("Challenge family repeats within the same kind."));
        }
        Families->Add(Challenge.FamilyId);
    }
    const FGirlSaviorRuntimeExpeditionChallengeQuotas Quotas =
        GetRuntimeExpeditionChallengeQuotas(RoomIds.Num(), MandatoryOrTerminalPuzzleCount);
    if (PuzzleFamilies.Num() > Quotas.Puzzles || TrapFamilies.Num() > Quotas.Traps)
    {
        return RejectPacing(OutReason, TEXT("Challenge allocation exceeds the puzzle or trap quota."));
    }
    for (const FName CombatRoomId : OrdinaryCombatRoomIds)
    {
        if (!NeighborsByRoom.Contains(CombatRoomId) || ChallengeRoomIds.Contains(CombatRoomId))
        {
            return RejectPacing(OutReason, TEXT("Ordinary combat must use a real room without a puzzle or trap."));
        }
    }

    for (const FName ChallengeRoomId : ChallengeRoomIds)
    {
        for (const FName NeighborId : NeighborsByRoom.FindChecked(ChallengeRoomId))
        {
            if (ChallengeRoomIds.Contains(NeighborId))
            {
                return RejectPacing(OutReason, TEXT("Challenges must be at least three physical links apart."));
            }
            for (const FName NextRoomId : NeighborsByRoom.FindChecked(NeighborId))
            {
                if (NextRoomId != ChallengeRoomId && ChallengeRoomIds.Contains(NextRoomId))
                {
                    return RejectPacing(OutReason, TEXT("Challenges must be at least three physical links apart."));
                }
            }
        }
    }
    if (!HasOrdinaryCombatRatio(OrdinaryCombatRoomIds.Num(), Challenges.Num())
        || !IsCompletePathPaced(PrimaryPath, NeighborsByRoom, ChallengeRoomIds, OrdinaryCombatRoomIds)
        || !IsCompletePathPaced(AlternatePath, NeighborsByRoom, ChallengeRoomIds, OrdinaryCombatRoomIds))
    {
        return RejectPacing(OutReason, TEXT("Complete paths over real links and two ordinary combat rooms per challenge are required."));
    }
    return true;
}
}
