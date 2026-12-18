#include "Expeditions/Rooms/GirlSaviorSlimeLayout.h"

#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace SlimeFit
{
bool HasQuietRoster(const FGirlSaviorResolvedExpeditionRoom& Room)
{
    return Room.FiniteEncounterRoles.IsEmpty() && Room.WaveProfile.IsNull()
        && Room.ActiveRescueWaveProfile.IsNull();
}

bool HasCompatibleApproachRoster(const FGirlSaviorResolvedExpeditionRoom& Room)
{
    return Room.ActiveRescueWaveProfile.IsNull()
        && (Room.WaveProfile.IsNull() || !Room.FiniteEncounterRoles.IsEmpty() || Room.RoleId == TEXT("TeachPursuer"))
        && !Room.FiniteEncounterRoles.ContainsByPredicate([](EGirlSaviorEnemyRole Role)
            { return Role != EGirlSaviorEnemyRole::Pursuer; });
}

bool HasQualifiedPursuerRoster(const FGirlSaviorResolvedExpeditionRoom& Room)
{
    return Room.ActiveRescueWaveProfile.IsNull()
        && Room.FiniteEncounterRoles.Num() >= 3 && Room.FiniteEncounterRoles.Num() <= 4
        && !Room.FiniteEncounterRoles.ContainsByPredicate([](EGirlSaviorEnemyRole Role)
            { return Role != EGirlSaviorEnemyRole::Pursuer; });
}

FVector FacingFromGridDelta(FIntPoint Delta)
{
    if ((Delta.X == 0) == (Delta.Y == 0))
    {
        return FVector::ZeroVector;
    }
    return FVector(FMath::Sign(Delta.X), FMath::Sign(Delta.Y), 0.0);
}
}

static bool TryResolveDirectedFloorLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm, int32 Tier,
    FGirlSaviorSlimeLayout& OutLayout, bool bRollingBoulder = false)
{
    if (Tier == 0 || Room.SlotId.IsNone() || !FMath::IsNearlyEqual(RoomWidthCm, 2400.0))
    {
        return false;
    }

    FGirlSaviorSlimeLayout Result;
    Result.Tier = Tier;

    const FGirlSaviorResolvedExpeditionConnection* Incoming = nullptr;
    const FGirlSaviorResolvedExpeditionConnection* Outgoing = nullptr;
    for (const FGirlSaviorResolvedExpeditionConnection& Connection : Layout.Connections)
    {
        const bool bEntersRoom = Connection.Second.RoomInstanceId == Room.SlotId;
        const bool bLeavesRoom = Connection.First.RoomInstanceId == Room.SlotId;
        if (!bEntersRoom && !bLeavesRoom)
        {
            continue;
        }
        if ((bEntersRoom && (Incoming || bLeavesRoom)) || (bLeavesRoom && Outgoing))
        {
            return false;
        }
        if (bEntersRoom) { Incoming = &Connection; }
        else { Outgoing = &Connection; }
    }

    // Fitted directed links identify the two centered thresholds. Relative grid centers
    // give their cardinal normals without depending on template yaw or opening ID spelling.
    if (!Incoming || !Outgoing || Incoming->Second.OpeningId == Outgoing->First.OpeningId
        || Room.ActiveOpeningIds.Num() != 2 || !Room.ActiveOpeningIds.Contains(Incoming->Second.OpeningId)
        || !Room.ActiveOpeningIds.Contains(Outgoing->First.OpeningId))
    {
        return false;
    }
    const auto FindRoom = [&Layout](FName RoomId)
    {
        return Layout.Rooms.FindByPredicate([RoomId](const FGirlSaviorResolvedExpeditionRoom& Candidate)
            { return Candidate.SlotId == RoomId; });
    };
    const auto* PreviousRoom = FindRoom(Incoming->First.RoomInstanceId);
    const auto* NextRoom = FindRoom(Outgoing->Second.RoomInstanceId);
    if (!PreviousRoom || !NextRoom || PreviousRoom == NextRoom || !SlimeFit::HasCompatibleApproachRoster(*PreviousRoom)
        || !SlimeFit::HasCompatibleApproachRoster(*NextRoom))
    {
        return false;
    }
    const FVector Forward = SlimeFit::FacingFromGridDelta(Room.GridCenter - PreviousRoom->GridCenter);
    const FVector Onward = SlimeFit::FacingFromGridDelta(NextRoom->GridCenter - Room.GridCenter);
    if (Forward.IsZero() || Onward.IsZero() || (Forward + Onward).IsZero())
    {
        return false;
    }

    const bool bTurns = Forward != Onward;
    if (bRollingBoulder)
    {
        if (bTurns || (Tier == 1 && !SlimeFit::HasQuietRoster(Room))
            || (Tier > 1 && (Room.FiniteEncounterRoles.Num() != 2 || Room.WaveProfile.IsNull()
                || !Room.ActiveRescueWaveProfile.IsNull()
                || Room.FiniteEncounterRoles.ContainsByPredicate([](EGirlSaviorEnemyRole Role)
                    { return Role != EGirlSaviorEnemyRole::Pursuer; }))))
        {
            return false;
        }
    }
    else if ((Result.Tier == 1 && bTurns)
        || (Result.Tier == 2 && !bTurns)
        || (Result.Tier == 3 && (bTurns || !SlimeFit::HasQualifiedPursuerRoster(Room)))
        || (Result.Tier < 3 && !SlimeFit::HasQuietRoster(Room)))
    {
        return false;
    }

    // The full-size spill and the outer walking lane need more space than the corner chord allows.
    // Preserve the entry-to-exit heading while moving equally far from both walls.
    constexpr double TurnOffsetPerAxisCm = 280.;
    const FVector SpillCenterCm = (Onward - Forward) * TurnOffsetPerAxisCm;
    const FVector LocalForward = bRollingBoulder ? FVector(Forward.Y, -Forward.X, 0) : Forward + Onward;
    Result.SlimeToRoom = FTransform(LocalForward.Rotation(), SpillCenterCm);
    Result.IncomingOpeningId = Incoming->Second.OpeningId;
    Result.OutgoingOpeningId = Outgoing->First.OpeningId;
    OutLayout = Result;
    return true;
}

bool TryResolveSlimeLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm,
    FGirlSaviorSlimeLayout& OutLayout)
{
    if (Room.RoleId != TEXT("StickySlime")) { return false; }
    int32 Tier = 0;
    if (Room.VariantId == TEXT("Runtime.StickySlime.I") || Room.VariantId == TEXT("Runtime.StickySlime.I.Trial")) { Tier = 1; }
    else if (Room.VariantId == TEXT("Runtime.StickySlime.II") || Room.VariantId == TEXT("Runtime.StickySlime.II.Trial")) { Tier = 2; }
    else if (Room.VariantId == TEXT("Runtime.StickySlime.III")) { Tier = 3; }
    return TryResolveDirectedFloorLayout(Layout, Room, RoomWidthCm, Tier, OutLayout);
}

bool TryResolveSlipperyFloorLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm,
    FGirlSaviorSlimeLayout& OutLayout)
{
    if (Room.RoleId != TEXT("SlipperyFloor")) { return false; }
    int32 Tier = 0;
    if (Room.VariantId == TEXT("Runtime.SlipperyFloor.I") || Room.VariantId == TEXT("Runtime.SlipperyFloor.I.Trial")) { Tier = 1; }
    else if (Room.VariantId == TEXT("Runtime.SlipperyFloor.II") || Room.VariantId == TEXT("Runtime.SlipperyFloor.II.Trial")) { Tier = 2; }
    else if (Room.VariantId == TEXT("Runtime.SlipperyFloor.III")) { Tier = 3; }
    return TryResolveDirectedFloorLayout(Layout, Room, RoomWidthCm, Tier, OutLayout);
}
bool TryResolveRollingBoulderLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm,
    FGirlSaviorSlimeLayout& OutLayout)
{
    if (Room.RoleId != TEXT("RollingBoulder")) { return false; }
    int32 Tier = 0;
    if (Room.VariantId == TEXT("Runtime.RollingBoulder.I")
        || Room.VariantId == TEXT("Runtime.RollingBoulder.I.Trial")) { Tier = 1; }
    else if (Room.VariantId == TEXT("Runtime.RollingBoulder.II")) { Tier = 2; }
    else if (Room.VariantId == TEXT("Runtime.RollingBoulder.III")) { Tier = 3; }
    return TryResolveDirectedFloorLayout(Layout, Room, RoomWidthCm, Tier, OutLayout, true);
}

bool TryResolveDuckCurseLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm,
    FGirlSaviorSlimeLayout& OutLayout)
{
    if (Room.RoleId != TEXT("DuckCurse") || (Room.VariantId != TEXT("Runtime.DuckCurse.I")
        && Room.VariantId != TEXT("Runtime.DuckCurse.I.Trial")))
    {
        return false;
    }
    return TryResolveDirectedFloorLayout(Layout, Room, RoomWidthCm, 1, OutLayout);
}
}
