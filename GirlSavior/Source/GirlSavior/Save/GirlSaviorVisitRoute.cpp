#include "Save/GirlSaviorVisitRoute.h"

#include "Misc/SecureHash.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "UObject/UnrealType.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace GirlSavior::Visits
{
namespace
{
bool OpeningLess(const FGirlSaviorRoomOpeningRef& Left, const FGirlSaviorRoomOpeningRef& Right)
{
    return Left.RoomInstanceId == Right.RoomInstanceId ? Left.OpeningId.LexicalLess(Right.OpeningId)
        : Left.RoomInstanceId.LexicalLess(Right.RoomInstanceId);
}

TArray<FName> SortedNames(const TSet<FName>& Names)
{
    TArray<FName> Sorted = Names.Array();
    Sorted.Sort(FNameLexicalLess());
    return Sorted;
}

void ClearPuzzleProgress(FGirlSaviorExpeditionCheckpointPuzzle& Puzzle)
{
    Puzzle.ErrorCount = 0;
    Puzzle.SwitchMask = 0;
    Puzzle.bHintUnlocked = Puzzle.bHintRevealed = Puzzle.bRequestRead = Puzzle.bSolved = false;
    Puzzle.Awards.Sort([](const auto& A, const auto& B) { return A.MaterialId.LexicalLess(B.MaterialId); });
}

void WriteAwards(FArchive& Archive, const TArray<FGirlSaviorMaterialAward>& Awards)
{
    int32 Count = Awards.Num();
    Archive << Count;
    for (const auto& Award : Awards)
    {
        FName MaterialId = Award.MaterialId;
        int32 Amount = Award.Count;
        Archive << MaterialId << Amount;
    }
}
}

// SerializeBin includes reflected fields even if the bounded checkpoint writer omits them.
// A pre-Boulder signature contains no array length for contacts, even on an unrelated side encounter.
class FVisitRouteArchive final : public FObjectAndNameAsStringProxyArchive
{
public:
    FVisitRouteArchive(FArchive& Writer, bool bInBeforeBoulder)
        : FObjectAndNameAsStringProxyArchive(Writer, false), bBeforeBoulder(bInBeforeBoulder) {}

    virtual bool ShouldSkipProperty(const FProperty* Property) const override
    {
        return (bBeforeBoulder && Property && Property->GetOwnerStruct() == FGirlSaviorRuntimeCheckpointSideContent::StaticStruct()
            && Property->GetFName() == GET_MEMBER_NAME_CHECKED(FGirlSaviorRuntimeCheckpointSideContent, BoulderContacts))
            || FObjectAndNameAsStringProxyArchive::ShouldSkipProperty(Property);
    }
private:
    bool bBeforeBoulder;
};

static FString ComputeRouteDigest(const FGirlSaviorExpeditionCheckpoint& Point, bool bBeforeBoulder)
{
    if (!Point.Route.IsRuntimeGenerated())
    {
        return {};
    }

    auto Frozen = Point.Route;
    Frozen.RescuePhase = EGirlSaviorExpeditionCheckpointRescuePhase::Inactive;
    Frozen.ConsumedSources.Reset();
    Frozen.Assembly.FallbackReason.Reset();
    auto UnlockIds = SortedNames(Frozen.Assembly.UnlockIds);
    auto ThreatIds = SortedNames(Frozen.Assembly.KnownThreatIds);
    Frozen.Assembly.UnlockIds.Reset();
    Frozen.Assembly.KnownThreatIds.Reset();
    Frozen.Assembly.WallCaps.Sort(OpeningLess);

    const auto ByRoomId = [](const auto& Left, const auto& Right) { return Left.RoomId.LexicalLess(Right.RoomId); };
    Frozen.Rooms.Sort(ByRoomId);
    Frozen.Runtime.RoomBindings.Sort(ByRoomId);
    for (auto& Room : Frozen.Rooms)
    {
        Room.bVisited = Room.bEntryCheckpointHandled = Room.bEntryCheckpointSuppressed = false;
        Room.ActiveOpeningIds.Sort(FNameLexicalLess());
    }

    Frozen.Connections.Sort([](const auto& A, const auto& B) { return A.ConnectionId.LexicalLess(B.ConnectionId); });
    for (auto& Connection : Frozen.Connections)
    {
        Connection.bGateOpen = false;
        if (OpeningLess(Connection.Second, Connection.First))
        {
            Swap(Connection.First, Connection.Second);
        }
    }

    Frozen.Sources.Sort([](const auto& A, const auto& B)
    {
        if (A.RoomId != B.RoomId) { return A.RoomId.LexicalLess(B.RoomId); }
        return A.Kind == B.Kind ? A.SourceId.LexicalLess(B.SourceId) : A.Kind.LexicalLess(B.Kind);
    });
    Frozen.Runtime.Spurs.Sort([](const auto& A, const auto& B) { return A.HostRoomId.LexicalLess(B.HostRoomId); });
    ClearPuzzleProgress(Frozen.Puzzle);
    Frozen.Runtime.Puzzles.Sort([](const auto& A, const auto& B) { return A.PuzzleId.LexicalLess(B.PuzzleId); });
    for (auto& Puzzle : Frozen.Runtime.Puzzles)
    {
        ClearPuzzleProgress(Puzzle);
    }
    Frozen.Runtime.SideContent.Sort([](const auto& A, const auto& B) { return A.SourceId.LexicalLess(B.SourceId); });
    for (auto& Side : Frozen.Runtime.SideContent)
    {
        Side.Phase = EGirlSaviorRuntimeCheckpointSideContentPhase::Ready;
        Side.bRewardClaimed = false;
        Side.MechanismStateId = NAME_None;
        Side.PhaseRemainingSeconds = 0.0;
        Side.BoulderContacts.Reset();
    }

    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    FVisitRouteArchive Proxy(Writer, bBeforeBoulder);
    FArchive& Archive = Proxy;
    FString Domain(TEXT("GirlSavior.VisitRoute.1"));
    FName MissionId = Point.MissionId;
    FString Destination = Point.DestinationMap.ToString();
    FName ObjectiveId = Point.Objective.ObjectiveId;
    FName RewardWeaponId = Point.Launch.RewardWeaponId;
    FName EarlyCacheId = Point.ResourceGatheringEarlyTargetCacheId;
    FName SharedCacheId = Point.ResourceGatheringSharedTargetCacheId;
    FName FinalCacheId = Point.ResourceGatheringFinalCacheId;
    Archive << Domain << MissionId << Destination << ObjectiveId << RewardWeaponId;
    Archive << EarlyCacheId << SharedCacheId << FinalCacheId << UnlockIds << ThreatIds;
    FGirlSaviorExpeditionCheckpointRoute::StaticStruct()->SerializeBin(Archive, &Frozen);

    // Keep each cache's authored award sequence, including Gathering's appended random draw.
    TArray<FName> CacheIds;
    Point.Loot.Caches.GetKeys(CacheIds);
    CacheIds.Sort(FNameLexicalLess());
    Archive << CacheIds;
    for (FName CacheId : CacheIds)
    {
        WriteAwards(Archive, Point.Loot.Caches.FindChecked(CacheId).ResolvedAwards);
    }
    // Completion awards appear only when the objective commits. Cache draws are fixed at admission.
    return Archive.IsError() ? FString{} : FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString();
}

FString RouteDigest(const FGirlSaviorExpeditionCheckpoint& Point)
{
    return ComputeRouteDigest(Point, false);
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
FString PreBoulderRouteDigestForTest(const FGirlSaviorExpeditionCheckpoint& Point)
{
    return ComputeRouteDigest(Point, true);
}
#endif

bool MatchesRouteDigest(const FGirlSaviorExpeditionCheckpoint& Point, const FString& Expected)
{
    if (Expected.Len() != 40) { return false; }
    if (RouteDigest(Point) == Expected) { return true; }
    const auto& Runtime = Point.Route.Runtime;
    return Runtime.ProfileRevision == 4 && !Runtime.SideContent.IsEmpty()
        && !Runtime.SideContent.ContainsByPredicate([](const auto& Row) { return Row.FamilyId == TEXT("RollingBoulder"); })
        && ComputeRouteDigest(Point, true) == Expected;
}

FString VisitRouteDigest(const FGirlSaviorExpeditionCheckpoint& Point, const FGirlSaviorCampaignVisits& Book)
{
    if (Point.Route.Runtime.ProfileRevision == 4)
    {
        const auto* Begin = Book.FindReceipt(Point.RunId, 1, EGirlSaviorVisitEvent::Begin);
        if (Begin && MatchesRouteDigest(Point, Begin->RouteDigest)) { return Begin->RouteDigest; }
    }
    return RouteDigest(Point);
}

bool IsEarlyGateway(const FGirlSaviorExpeditionCheckpoint& Point)
{
    if (!Point.IsStructurallyValid() || !Point.Route.IsRuntimeGenerated())
    {
        return false;
    }

    const auto& Route = Point.Route;
    const auto& Marker = Point.Marker;
    const auto* Gateway = Route.Runtime.RoomBindings.FindByPredicate([&Route](const auto& Binding)
    {
        return Binding.SourceId == Route.Runtime.EarlyExitSourceId;
    });
    if (!Gateway || Gateway->RoomId != Marker.RoomId)
    {
        return false;
    }

    const int32 PathIndex = Route.Runtime.PrimaryPath.IndexOfByKey(Gateway->RoomId);
    if (PathIndex <= 0 || Marker.OpeningId.IsNone())
    {
        return false;
    }

    const FName ExpectedMarker(*FString::Printf(TEXT("%s.Entry.%s"), *Marker.RoomId.ToString(), *Marker.OpeningId.ToString()));
    return Marker.MarkerId == ExpectedMarker && Marker.DisplayLabelKey == ExpectedMarker
        && Route.Connections.ContainsByPredicate([&](const auto& Connection)
        {
            const auto MatchesIncomingEdge = [&](const auto& Destination, const auto& Origin)
            {
                return Destination.RoomInstanceId == Marker.RoomId && Destination.OpeningId == Marker.OpeningId
                    && Origin.RoomInstanceId == Route.Runtime.PrimaryPath[PathIndex - 1];
            };
            return Connection.ConnectionId == Marker.ConnectionId
                && (MatchesIncomingEdge(Connection.First, Connection.Second)
                    || MatchesIncomingEdge(Connection.Second, Connection.First));
        });
}

bool TransformCheckpointFrame(FGirlSaviorExpeditionCheckpoint& InOut, const FTransform& Frame, bool bToLocal)
{
    if (!Frame.IsValid() || !Frame.GetScale3D().Equals(FVector::OneVector, UE_DOUBLE_SMALL_NUMBER))
    {
        return false;
    }
    const FRotator Rotation = Frame.Rotator();
    const double QuarterTurns = Rotation.Yaw / 90.0;
    if (!FMath::IsNearlyZero(Rotation.Pitch) || !FMath::IsNearlyZero(Rotation.Roll)
        || !FMath::IsNearlyEqual(QuarterTurns, FMath::RoundToDouble(QuarterTurns)))
    {
        return false;
    }

    const auto Move = [&](FVector& Position)
    {
        Position = bToLocal ? Frame.InverseTransformPositionNoScale(Position) : Frame.TransformPositionNoScale(Position);
    };
    const auto Rotate = [&](FVector& Direction)
    {
        Direction = bToLocal ? Frame.InverseTransformVectorNoScale(Direction) : Frame.TransformVectorNoScale(Direction);
    };
    const FQuat RotationDelta = bToLocal ? Frame.GetRotation().Inverse() : Frame.GetRotation();
    const auto RotatePose = [&](FRotator& Orientation)
    {
        Orientation = (RotationDelta * Orientation.Quaternion()).Rotator();
    };

    Rotate(InOut.Hero.DashDirection);
    for (auto& Enemy : InOut.Combat.Enemies)
    {
        Move(Enemy.Location);
        RotatePose(Enemy.Rotation);
        auto& Attack = Enemy.Attack;
        if (Attack.Phase == EGirlSaviorEnemyAttackPhase::Preparation || Attack.Phase == EGirlSaviorEnemyAttackPhase::Active)
        {
            Move(Attack.Origin);
            Rotate(Attack.Direction);
            Move(Attack.FloorStart);
            Move(Attack.FloorEnd);
            for (auto& Vertex : Attack.FloorPolygon) { Move(Vertex); }
            for (auto& Vertex : Attack.EliteWarningLines) { Move(Vertex); }
        }
    }
    auto& Wave = InOut.Combat.Wave;
    if (Wave.bHasLastApproachLocation)
    {
        Move(Wave.LastApproachLocation);
    }
    for (auto& Member : Wave.PendingMembers)
    {
        Move(Member.Location);
        RotatePose(Member.Rotation);
    }
    for (auto& Projectile : InOut.Combat.Projectiles)
    {
        Move(Projectile.Location);
        Move(Projectile.Origin);
        Rotate(Projectile.Direction);
    }
    for (auto& Slot : InOut.SupportSlots)
    {
        if (!Slot.Turret.RoomId.IsNone())
        {
            Move(Slot.Turret.FloorLocation);
        }
    }
    for (auto& Slot : InOut.InactiveSupport)
    {
        if (!Slot.Turret.RoomId.IsNone()) { Move(Slot.Turret.FloorLocation); }
    }
    return true;
}
}
