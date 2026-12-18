#include "Expeditions/Rooms/GirlSaviorFloorLayout.h"

#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionSlotPayload.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
bool HasQuietRoster(const FGirlSaviorResolvedExpeditionRoom& Room)
{
    return Room.FiniteEncounterRoles.IsEmpty() && Room.WaveProfile.IsNull()
        && Room.ActiveRescueWaveProfile.IsNull();
}

bool HasCompatibleApproachRoster(const FGirlSaviorResolvedExpeditionRoom& Room)
{
    return Room.ActiveRescueWaveProfile.IsNull()
        && !Room.FiniteEncounterRoles.ContainsByPredicate([](EGirlSaviorEnemyRole Role)
            { return Role != EGirlSaviorEnemyRole::Pursuer && Role != EGirlSaviorEnemyRole::Shooter; });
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

bool TryResolveFloorLayout(const FGirlSaviorResolvedExpeditionLayout& Layout,
    const FGirlSaviorResolvedExpeditionRoom& Room, double RoomWidthCm, bool bQualifiedPursuerRamp,
    FGirlSaviorFloorLayout& OutLayout)
{
    FGirlSaviorFloorLayout Result;
    if (Room.RoleId != TEXT("BetrayingFloor") || Room.SlotId.IsNone())
    {
        return false;
    }
    if (Room.VariantId == TEXT("Runtime.BetrayingFloor"))
    {
        if (!FMath::IsNearlyEqual(RoomWidthCm, 1800.0))
        {
            return false;
        }
        Result.FloorToRoom = FTransform(FRotator(0.0, Room.YawQuarterTurns * 90.0, 0.0));
        OutLayout = Result;
        return true;
    }
    if (!FMath::IsNearlyEqual(RoomWidthCm, 2400.0))
    {
        return false;
    }

    if (Room.VariantId == TEXT("Runtime.BetrayingFloor.I") || Room.VariantId == TEXT("Runtime.BetrayingFloor.I.Trial"))
    {
        Result.Tier = 1;
    }
    else if (Room.VariantId == TEXT("Runtime.BetrayingFloor.II") || Room.VariantId == TEXT("Runtime.BetrayingFloor.II.Trial"))
    {
        Result.Tier = 2;
    }
    else if (Room.VariantId == TEXT("Runtime.BetrayingFloor.III") || Room.VariantId == TEXT("Runtime.BetrayingFloor.III.Trial"))
    {
        Result.Tier = 3;
    }
    else
    {
        return false;
    }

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
    if (!PreviousRoom || !NextRoom || PreviousRoom == NextRoom || !HasCompatibleApproachRoster(*PreviousRoom)
        || !HasCompatibleApproachRoster(*NextRoom))
    {
        return false;
    }
    const FVector Forward = FacingFromGridDelta(Room.GridCenter - PreviousRoom->GridCenter);
    const FVector Onward = FacingFromGridDelta(NextRoom->GridCenter - Room.GridCenter);
    if (Forward.IsZero() || Onward.IsZero() || (Forward + Onward).IsZero())
    {
        return false;
    }

    const bool bTurns = Forward != Onward;
    if ((Result.Tier == 1 && bTurns)
        || (Result.Tier == 2 && !bTurns)
        || (Result.Tier == 3 && (bTurns || !bQualifiedPursuerRamp || !HasQualifiedPursuerRoster(Room)))
        || (Result.Tier < 3 && !HasQuietRoster(Room)))
    {
        return false;
    }

    const FVector PlateCenterCm = (Onward - Forward) * (RoomWidthCm / 4.0);
    // Use whichever leg puts the chord through the plate with a unit-scale quarter turn.
    const FVector PlateForward = FVector::CrossProduct(Forward, Onward).Z < 0.0 ? Onward : Forward;
    Result.FloorToRoom = FTransform(PlateForward.Rotation(), PlateCenterCm);
    Result.IncomingOpeningId = Incoming->Second.OpeningId;
    Result.OutgoingOpeningId = Outgoing->First.OpeningId;
    OutLayout = Result;
    return true;
}
}
