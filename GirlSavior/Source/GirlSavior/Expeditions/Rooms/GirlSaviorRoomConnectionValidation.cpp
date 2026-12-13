#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"

#include "Algo/Count.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Level.h"

namespace
{
using ESide = EGirlSaviorRoomSide;
using EInsert = EGirlSaviorRoomInsert;

constexpr double PlacementToleranceCm = 0.1;
constexpr double YawToleranceDegrees = 0.01;
constexpr double ScaleTolerance = 0.0001;
constexpr int32 MaxGridMagnitude = MAX_int32 / 4;

FIntPoint Rotate(FIntPoint Point, int32 QuarterTurns)
{
    switch (QuarterTurns)
    {
        case 1: return FIntPoint(-Point.Y, Point.X);
        case 2: return Point * -1;
        case 3: return FIntPoint(Point.Y, -Point.X);
        default: return Point;
    }
}

FVector2D ToVector(FIntPoint Point)
{
    return FVector2D(Point.X, Point.Y);
}

const FIntPoint* FindSideNormal(ESide Side)
{
    static const FIntPoint Normals[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    const uint8 Index = static_cast<uint8>(Side);
    return Index < UE_ARRAY_COUNT(Normals) ? &Normals[Index] : nullptr;
}

FIntPoint GetLocalThreshold(FIntPoint Footprint, FIntPoint SideNormal)
{
    return FIntPoint(SideNormal.X * (Footprint.X / 2), SideNormal.Y * (Footprint.Y / 2));
}

bool HasValidFootprint(FIntPoint Footprint)
{
    return Footprint.X > 0 && Footprint.Y > 0 && Footprint.X <= MaxGridMagnitude
        && Footprint.Y <= MaxGridMagnitude && Footprint.X % 2 == 0 && Footprint.Y % 2 == 0;
}

bool ReadQuarterTurns(const FTransform& Transform, int32& OutTurns)
{
    if (Transform.ContainsNaN() || !Transform.GetRotation().IsNormalized()
        || !Transform.GetScale3D().Equals(FVector::OneVector, ScaleTolerance))
    {
        return false;
    }
    const FRotator Rotation = Transform.Rotator();
    const int32 NearestTurns = FMath::RoundToInt(Rotation.Yaw / 90.0);
    OutTurns = (NearestTurns + 4) % 4;
    return FMath::Abs(Rotation.Pitch) <= YawToleranceDegrees && FMath::Abs(Rotation.Roll) <= YawToleranceDegrees
        && FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Yaw, 90.0 * NearestTurns)) <= YawToleranceDegrees;
}

bool ReadGridCoordinate(double ValueCm, double GridStepCm, int32& OutCoordinate)
{
    const double InGridSteps = ValueCm / GridStepCm;
    if (!FMath::IsFinite(InGridSteps) || FMath::Abs(InGridSteps) > MaxGridMagnitude)
    {
        return false;
    }
    OutCoordinate = FMath::RoundToInt(InGridSteps);
    return FMath::Abs(ValueCm - OutCoordinate * GridStepCm) <= PlacementToleranceCm;
}

const FGirlSaviorRoomOpening* FindOpening(const AGirlSaviorExpeditionRoomModule& Room, FName OpeningId)
{
    return Room.Openings.FindByPredicate([OpeningId](const FGirlSaviorRoomOpening& Opening)
    {
        return Opening.OpeningId == OpeningId;
    });
}

struct FPlacedRoom
{
    const AGirlSaviorExpeditionRoomModule* Module = nullptr;
    FIntPoint Center = FIntPoint::ZeroValue;
    int32 Yaw = 0;

    FIntPoint WorldFootprint() const
    {
        return GirlSavior::RoomConnection::RotateFootprint(Module->FootprintInGridSteps, Yaw);
    }
};

struct FPlacedOpening
{
    const FGirlSaviorRoomOpening* Opening = nullptr;
    FIntPoint Threshold = FIntPoint::ZeroValue;
    FIntPoint Normal = FIntPoint::ZeroValue;
};

bool SharesLevel(const AActor& Owner, const AActor* Actor)
{
    return IsValid(Actor) && Actor->GetLevel() == Owner.GetLevel() && Actor->GetWorld() == Owner.GetWorld();
}

bool HasRoomForOpening(FIntPoint Footprint, FIntPoint Normal, const FGirlSaviorRoomConnectionRules& Standard)
{
    const bool bNormalAlongX = Normal.X != 0;
    const double SideSpanCm = (bNormalAlongX ? Footprint.Y : Footprint.X) * Standard.GridStepCm;
    const double RoomDepthCm = (bNormalAlongX ? Footprint.X : Footprint.Y) * Standard.GridStepCm;
    return FMath::IsFinite(SideSpanCm) && FMath::IsFinite(RoomDepthCm)
        && SideSpanCm >= Standard.ClearWidthCm + 2.0 * Standard.InsertJambReserveCm
        && RoomDepthCm >= Standard.LandingDepthCm;
}

bool IsEntryMarkerValid(const FGirlSaviorRoomOpening& Opening, FIntPoint Footprint, FIntPoint Normal,
                        const FGirlSaviorRoomConnectionRules& Standard)
{
    const FTransform& Transform = Opening.EntryTransformLocal;
    int32 MarkerTurns = 0;
    if (!ReadQuarterTurns(Transform, MarkerTurns) || Rotate(FIntPoint(1, 0), MarkerTurns) != Normal * -1)
    {
        return false;
    }
    const FVector Position = Transform.GetLocation();
    const FVector2D Offset = FVector2D(Position.X, Position.Y)
        - ToVector(GetLocalThreshold(Footprint, Normal)) * Standard.GridStepCm;
    const double InwardDepthCm = -FVector2D::DotProduct(Offset, ToVector(Normal));
    const double LateralDistanceCm = FMath::Abs(FVector2D::DotProduct(Offset, ToVector(Rotate(Normal, 1))));
    return InwardDepthCm > Standard.InsertDepthPerSideCm && InwardDepthCm <= Standard.LandingDepthCm
        && LateralDistanceCm < Standard.ClearWidthCm * 0.5 && Position.Z > 0.0 && Position.Z < Standard.ClearHeightCm;
}

FString OpeningLabel(const FGirlSaviorRoomOpeningRef& Ref)
{
    return FString::Printf(TEXT("%s/%s"), *Ref.RoomInstanceId.ToString(), *Ref.OpeningId.ToString());
}

class FLayoutValidator
{
public:
    FLayoutValidator(const AGirlSaviorRoomConnectionLayout& InLayout, TArray<FString>& InErrors)
        : Layout(InLayout), Standard(*InLayout.Standard), Errors(InErrors) {}

    void Validate();

private:
    void AddRoom(const AGirlSaviorExpeditionRoomModule* Module);
    void AddConnection(const FGirlSaviorRoomConnection& Connection);
    void AddCap(const FGirlSaviorRoomWallCap& Cap);
    void ValidateResolvedRoom(const FPlacedRoom& Room);
    const FPlacedOpening* BindOpening(const FGirlSaviorRoomOpeningRef& Ref);
    bool BindInsert(const AActor* Actor, EInsert Kind, const FString& Label);

    const AGirlSaviorRoomConnectionLayout& Layout;
    const UGirlSaviorRoomConnectionStandard& Standard;
    TArray<FString>& Errors;
    TArray<FPlacedRoom> PlacedRooms;
    TMap<FName, const UClass*> Templates;
    TSet<FName> RoomIds;
    TSet<const AActor*> RoomActors;
    TSet<FName> ConnectionIds;
    TSet<const AActor*> UsedInsertActors;
    TMap<FGirlSaviorRoomOpeningRef, FPlacedOpening> Openings;
    TSet<FGirlSaviorRoomOpeningRef> UsedOpenings;
    TMap<FName, TArray<FName>> ActiveOpenings;
    TMap<const AGirlSaviorCombatRoom*, TArray<FGirlSaviorRoomLink>> ExpectedNeighbors;
};

void FLayoutValidator::AddRoom(const AGirlSaviorExpeditionRoomModule* Module)
{
    if (!SharesLevel(Layout, Module))
    {
        Errors.Add(TEXT("RoomIdentity: missing room module or room outside the layout level"));
        return;
    }
    const FName Id = Module->RoomInstanceId;
    bool bDuplicateId = false;
    RoomIds.Add(Id, &bDuplicateId);
    if (Id.IsNone() || bDuplicateId || Module->TemplateId.IsNone())
    {
        Errors.Add(FString::Printf(TEXT("RoomIdentity: %s has a missing or duplicate room ID or missing template ID"), *Id.ToString()));
        return;
    }
    const UClass*& TemplateClass = Templates.FindOrAdd(Module->TemplateId, Module->GetClass());
    if (TemplateClass != Module->GetClass())
    {
        Errors.Add(FString::Printf(TEXT("RoomIdentity: %s reuses template ID %s from another room class"),
            *Id.ToString(), *Module->TemplateId.ToString()));
    }
    RoomActors.Add(Module);
    const AGirlSaviorCombatRoom* Combat = Module->CombatRoom;
    if (!SharesLevel(Layout, Combat) || Combat->RoomId != Id || RoomActors.Contains(Combat))
    {
        Errors.Add(FString::Printf(TEXT("RoomIdentity: %s needs a distinct combat room with the same ID in this level"), *Id.ToString()));
    }
    else
    {
        RoomActors.Add(Combat);
    }

    FPlacedRoom Placed{Module};
    const FVector Offset = Module->GetActorLocation() - Layout.GetActorLocation();
    const bool bTurnsValid = !Module->AllowedYawQuarterTurns.IsEmpty()
        && !Module->AllowedYawQuarterTurns.ContainsByPredicate([](int32 Turn) { return Turn < 0 || Turn > 3; });
    if (!HasValidFootprint(Module->FootprintInGridSteps) || !bTurnsValid
        || !ReadQuarterTurns(Module->GetActorTransform(), Placed.Yaw) || !Module->AllowedYawQuarterTurns.Contains(Placed.Yaw)
        || !ReadGridCoordinate(Offset.X, Standard.GridStepCm, Placed.Center.X)
        || !ReadGridCoordinate(Offset.Y, Standard.GridStepCm, Placed.Center.Y) || FMath::Abs(Offset.Z) > PlacementToleranceCm)
    {
        Errors.Add(FString::Printf(TEXT("RoomPlacement: %s needs an even footprint, an allowed quarter turn and a unit-scale pivot on the layout grid and floor"), *Id.ToString()));
        return;
    }
    for (const FPlacedRoom& Other : PlacedRooms)
    {
        if (GirlSavior::RoomConnection::FootprintsOverlap(Placed.Center, Placed.WorldFootprint(), Other.Center, Other.WorldFootprint()))
        {
            Errors.Add(FString::Printf(TEXT("RoomOverlap: %s intersects %s"), *Id.ToString(), *Other.Module->RoomInstanceId.ToString()));
        }
    }
    PlacedRooms.Add(Placed);

    TSet<ESide> UsedSides;
    for (const FGirlSaviorRoomOpening& Opening : Module->Openings)
    {
        const FGirlSaviorRoomOpeningRef Ref{Id, Opening.OpeningId};
        FGirlSaviorRoomOpeningGeometry Geometry;
        if (Opening.OpeningId.IsNone() || Openings.Contains(Ref) || UsedSides.Contains(Opening.Side)
            || Opening.AllowedInserts.IsEmpty()
            || Opening.AllowedInserts.ContainsByPredicate([](EInsert Kind) { return !GirlSavior::RoomConnection::IsSupportedInsert(Kind); })
            || !GirlSavior::RoomConnection::TryResolveOpeningGeometry(Module->FootprintInGridSteps, Placed.Center,
                Placed.Yaw, Opening, Standard, Geometry))
        {
            Errors.Add(FString::Printf(TEXT("OpeningMetadata: %s needs a unique ID and side, a compatible format, valid inserts and room for the landing"), *OpeningLabel(Ref)));
            continue;
        }
        UsedSides.Add(Opening.Side);
        Openings.Add(Ref, {&Opening, Geometry.Threshold, Geometry.Normal});
        if (Opening.bAllowsEntry && !GirlSavior::RoomConnection::IsEntryMarkerValid(Opening, Module->FootprintInGridSteps, Standard))
        {
            Errors.Add(FString::Printf(TEXT("EntryMarker: %s must face inward on its landing outside the insert reserve"), *OpeningLabel(Ref)));
        }
    }
}

const FPlacedOpening* FLayoutValidator::BindOpening(const FGirlSaviorRoomOpeningRef& Ref)
{
    bool bAlreadyBound = false;
    UsedOpenings.Add(Ref, &bAlreadyBound);
    const FPlacedOpening* Opening = Openings.Find(Ref);
    if (!Opening || bAlreadyBound)
    {
        Errors.Add(FString::Printf(TEXT("OpeningBinding: %s is missing or bound more than once"), *OpeningLabel(Ref)));
        return nullptr;
    }
    return Opening;
}

bool FLayoutValidator::BindInsert(const AActor* Actor, EInsert Kind, const FString& Label)
{
    const bool bRequiresGate = Kind == EInsert::Gate;
    if (!SharesLevel(Layout, Actor) || Actor == &Layout || RoomActors.Contains(Actor) || UsedInsertActors.Contains(Actor)
        || Actor->IsA<AGirlSaviorCombatDoor>() != bRequiresGate)
    {
        Errors.Add(FString::Printf(TEXT("InsertBinding: %s needs its own placed %s in this level"),
            *Label, bRequiresGate ? TEXT("combat gate") : TEXT("arch or wall actor")));
        return false;
    }
    UsedInsertActors.Add(Actor);
    return true;
}

void FLayoutValidator::AddConnection(const FGirlSaviorRoomConnection& Connection)
{
    const FString Id = Connection.ConnectionId.ToString();
    bool bDuplicateId = false;
    ConnectionIds.Add(Connection.ConnectionId, &bDuplicateId);
    if (Connection.ConnectionId.IsNone() || bDuplicateId || Connection.First.RoomInstanceId == Connection.Second.RoomInstanceId)
    {
        Errors.Add(FString::Printf(TEXT("OpeningBinding: %s needs a unique connection ID and distinct rooms"), *Id));
        return;
    }
    const FPlacedOpening* First = BindOpening(Connection.First);
    const FPlacedOpening* Second = BindOpening(Connection.Second);
    if (!First || !Second)
    {
        return;
    }
    const EInsert Kind = Connection.InsertKind;
    const auto IsCompatible = [Kind](const FPlacedOpening& End)
    {
        return GirlSavior::RoomConnection::AllowsTwoWayPassage(*End.Opening, Kind);
    };
    if ((Kind != EInsert::Arch && Kind != EInsert::Gate) || !IsCompatible(*First) || !IsCompatible(*Second)
        || First->Normal != Second->Normal * -1)
    {
        Errors.Add(FString::Printf(TEXT("JoinCompatibility: %s between %s and %s requires opposite, bidirectional openings that allow the insert"),
            *Id, *OpeningLabel(Connection.First), *OpeningLabel(Connection.Second)));
    }
    if (First->Threshold != Second->Threshold)
    {
        const FVector2D DifferenceCm = ToVector(Second->Threshold - First->Threshold) * Standard.GridStepCm;
        Errors.Add(FString::Printf(TEXT("JoinThreshold: %s between %s and %s differs by (%.2f, %.2f) cm on the layout grid"),
            *Id, *OpeningLabel(Connection.First), *OpeningLabel(Connection.Second), DifferenceCm.X, DifferenceCm.Y));
    }
    const bool bInsertValid = BindInsert(Connection.InsertActor, Kind, Id);
    ActiveOpenings.FindOrAdd(Connection.First.RoomInstanceId).Add(Connection.First.OpeningId);
    ActiveOpenings.FindOrAdd(Connection.Second.RoomInstanceId).Add(Connection.Second.OpeningId);

    const auto FindCombatRoom = [this](FName RoomId) -> AGirlSaviorCombatRoom*
    {
        const FPlacedRoom* Room = PlacedRooms.FindByPredicate([RoomId](const FPlacedRoom& Candidate)
        {
            return Candidate.Module->RoomInstanceId == RoomId;
        });
        return Room ? Room->Module->CombatRoom.Get() : nullptr;
    };
    auto* FirstCombat = FindCombatRoom(Connection.First.RoomInstanceId);
    auto* SecondCombat = FindCombatRoom(Connection.Second.RoomInstanceId);
    if (bInsertValid && IsValid(FirstCombat) && IsValid(SecondCombat))
    {
        auto* Door = Cast<AGirlSaviorCombatDoor>(Connection.InsertActor.Get());
        ExpectedNeighbors.FindOrAdd(FirstCombat).Add({SecondCombat, Door});
        ExpectedNeighbors.FindOrAdd(SecondCombat).Add({FirstCombat, Door});
    }
}

void FLayoutValidator::AddCap(const FGirlSaviorRoomWallCap& Cap)
{
    if (const FPlacedOpening* Opening = BindOpening(Cap.Opening))
    {
        const FString Id = OpeningLabel(Cap.Opening);
        if (!Opening->Opening->AllowedInserts.Contains(EInsert::Wall))
        {
            Errors.Add(FString::Printf(TEXT("InsertBinding: %s does not allow a wall cap"), *Id));
        }
        BindInsert(Cap.WallActor, EInsert::Wall, Id);
    }
}

void FLayoutValidator::ValidateResolvedRoom(const FPlacedRoom& Room)
{
    const AGirlSaviorExpeditionRoomModule& Module = *Room.Module;
    const FName Id = Module.RoomInstanceId;
    for (const FGirlSaviorRoomOpening& Opening : Module.Openings)
    {
        const FGirlSaviorRoomOpeningRef Ref{Id, Opening.OpeningId};
        if (!UsedOpenings.Contains(Ref))
        {
            Errors.Add(FString::Printf(TEXT("OpeningBinding: %s needs a connection or a wall cap"), *OpeningLabel(Ref)));
        }
    }

    const TArray<FName> Active = ActiveOpenings.FindRef(Id);
    bool bMatchesApprovedSet = false;
    for (const FGirlSaviorRoomOpeningSet& Set : Module.AllowedActiveOpeningSets)
    {
        const TSet<FName> Declared(Set.OpeningIds);
        if (Declared.Num() != Set.OpeningIds.Num() || Set.OpeningIds.ContainsByPredicate([this, Id](FName OpeningId)
            { return !Openings.Contains({Id, OpeningId}); }))
        {
            Errors.Add(FString::Printf(TEXT("OpeningSet: %s declares unknown or duplicate opening IDs"), *Id.ToString()));
            continue;
        }
        bMatchesApprovedSet |= Declared.Num() == Active.Num()
            && !Active.ContainsByPredicate([&Declared](FName OpeningId) { return !Declared.Contains(OpeningId); });
    }
    if (!bMatchesApprovedSet)
    {
        Errors.Add(FString::Printf(TEXT("OpeningSet: %s has no approved set matching its active openings"), *Id.ToString()));
    }

    if (const AGirlSaviorCombatRoom* Combat = Module.CombatRoom; SharesLevel(Layout, Combat))
    {
        const TArray<FGirlSaviorRoomLink> Expected = ExpectedNeighbors.FindRef(Combat);
        const bool bMatches = Expected.Num() == Combat->Neighbors.Num()
            && !Expected.ContainsByPredicate([Combat](const FGirlSaviorRoomLink& Link)
            {
                return Algo::CountIf(Combat->Neighbors, [&Link](const FGirlSaviorRoomLink& Neighbor)
                {
                    return Neighbor.Room == Link.Room && Neighbor.Door == Link.Door;
                }) != 1;
            });
        if (!bMatches)
        {
            Errors.Add(FString::Printf(TEXT("CombatNeighbors: %s must have exactly the declared reciprocal room and shared door references"), *Id.ToString()));
        }
    }
}

void FLayoutValidator::Validate()
{
    for (const auto& Room : Layout.Rooms)
    {
        AddRoom(Room);
    }
    for (const AActor* Actor : Layout.GetLevel()->Actors)
    {
        if (const auto* Module = Cast<AGirlSaviorExpeditionRoomModule>(Actor); IsValid(Module) && !RoomActors.Contains(Module))
        {
            Errors.Add(FString::Printf(TEXT("RoomIdentity: %s (%s) is placed in this level but missing from the layout"),
                *Module->RoomInstanceId.ToString(), *Module->GetName()));
        }
    }
    for (const FGirlSaviorRoomConnection& Connection : Layout.Connections)
    {
        AddConnection(Connection);
    }
    for (const FGirlSaviorRoomWallCap& Cap : Layout.WallCaps)
    {
        AddCap(Cap);
    }
    for (const FPlacedRoom& Room : PlacedRooms)
    {
        ValidateResolvedRoom(Room);
    }
}
}

namespace GirlSavior::RoomConnection
{
bool IsSupportedInsert(EInsert Kind)
{
    return Kind == EInsert::Arch || Kind == EInsert::Gate || Kind == EInsert::Wall;
}

bool AllowsTwoWayPassage(const FGirlSaviorRoomOpening& Opening, EInsert Kind)
{
    return Opening.bAllowsEntry && Opening.bAllowsExit && Opening.AllowedInserts.Contains(Kind);
}

bool TryResolveOpeningGeometry(FIntPoint Footprint, FIntPoint GridCenter, int32 YawQuarterTurns,
    const FGirlSaviorRoomOpening& Opening, const FGirlSaviorRoomConnectionRules& Standard,
    FGirlSaviorRoomOpeningGeometry& OutGeometry)
{
    const FIntPoint* Normal = FindSideNormal(Opening.Side);
    if (!Normal || !HasValidFootprint(Footprint) || YawQuarterTurns < 0 || YawQuarterTurns > 3
        || !IsGridCenterSupported(GridCenter)
        || Opening.FormatId != Standard.FormatId || !HasRoomForOpening(Footprint, *Normal, Standard))
    {
        return false;
    }
    OutGeometry = { GridCenter + Rotate(GetLocalThreshold(Footprint, *Normal), YawQuarterTurns), Rotate(*Normal, YawQuarterTurns) };
    return true;
}

bool IsEntryMarkerValid(const FGirlSaviorRoomOpening& Opening, FIntPoint Footprint, const FGirlSaviorRoomConnectionRules& Standard)
{
    const FIntPoint* Normal = FindSideNormal(Opening.Side);
    return Normal && ::IsEntryMarkerValid(Opening, Footprint, *Normal, Standard);
}

bool TryResolveOpeningGeometry(FIntPoint Footprint, FIntPoint GridCenter, int32 YawQuarterTurns,
    const FGirlSaviorRoomOpening& Opening, const UGirlSaviorRoomConnectionStandard& Standard,
    FGirlSaviorRoomOpeningGeometry& OutGeometry)
{
    return TryResolveOpeningGeometry(Footprint, GridCenter, YawQuarterTurns, Opening,
        FGirlSaviorRoomConnectionRules::FromStandard(Standard), OutGeometry);
}

bool IsEntryMarkerValid(const FGirlSaviorRoomOpening& Opening, FIntPoint Footprint,
    const UGirlSaviorRoomConnectionStandard& Standard)
{
    return IsEntryMarkerValid(Opening, Footprint, FGirlSaviorRoomConnectionRules::FromStandard(Standard));
}

bool IsGridCenterSupported(FIntPoint GridCenter)
{
    return GridCenter.X >= -MaxGridMagnitude && GridCenter.X <= MaxGridMagnitude
        && GridCenter.Y >= -MaxGridMagnitude && GridCenter.Y <= MaxGridMagnitude;
}

FIntPoint RotateFootprint(FIntPoint Footprint, int32 YawQuarterTurns)
{
    return YawQuarterTurns % 2 == 0 ? Footprint : FIntPoint(Footprint.Y, Footprint.X);
}

bool FootprintsOverlap(FIntPoint FirstCenter, FIntPoint FirstWorldFootprint, FIntPoint SecondCenter, FIntPoint SecondWorldFootprint)
{
    const int64 DistanceX = FMath::Abs(static_cast<int64>(FirstCenter.X) - SecondCenter.X);
    const int64 DistanceY = FMath::Abs(static_cast<int64>(FirstCenter.Y) - SecondCenter.Y);
    return DistanceX < FirstWorldFootprint.X / 2 + SecondWorldFootprint.X / 2
        && DistanceY < FirstWorldFootprint.Y / 2 + SecondWorldFootprint.Y / 2;
}
}

FGirlSaviorRoomConnectionRules FGirlSaviorRoomConnectionRules::FromStandard(const UGirlSaviorRoomConnectionStandard& Standard)
{
    return {Standard.FormatId, Standard.GridStepCm, Standard.ClearWidthCm, Standard.ClearHeightCm, Standard.LandingDepthCm,
        Standard.InsertDepthPerSideCm, Standard.InsertJambReserveCm, Standard.InsertLintelReserveCm};
}

bool UGirlSaviorRoomConnectionStandard::IsConfigurationValid() const
{
    return FGirlSaviorRoomConnectionRules::FromStandard(*this).IsConfigurationValid();
}

bool FGirlSaviorRoomConnectionRules::IsConfigurationValid() const
{
    return !FormatId.IsNone() && FMath::IsFinite(GridStepCm) && GridStepCm >= 1.0
        && FMath::IsFinite(ClearWidthCm) && ClearWidthCm > 0.0 && FMath::IsFinite(ClearHeightCm) && ClearHeightCm > 0.0
        && FMath::IsFinite(LandingDepthCm) && LandingDepthCm > 0.0
        && FMath::IsFinite(InsertDepthPerSideCm) && InsertDepthPerSideCm >= 0.0 && InsertDepthPerSideCm < LandingDepthCm
        && FMath::IsFinite(InsertJambReserveCm) && InsertJambReserveCm >= 0.0 && FMath::IsFinite(InsertLintelReserveCm)
        && InsertLintelReserveCm >= 0.0 && FMath::IsFinite(ClearHeightCm + InsertLintelReserveCm);
}

bool TryCalculateJoinedRoomTransform(const AGirlSaviorExpeditionRoomModule& FixedRoom, FName FixedOpeningId,
    const AGirlSaviorExpeditionRoomModule& CandidateRoom, FName CandidateOpeningId, int32 CandidateYawQuarterTurns,
    const UGirlSaviorRoomConnectionStandard& Standard, FTransform& OutCandidateTransform)
{
    int32 FixedYawQuarterTurns = 0;
    if (&FixedRoom == &CandidateRoom || !Standard.IsConfigurationValid() || FixedOpeningId.IsNone() || CandidateOpeningId.IsNone()
        || !ReadQuarterTurns(FixedRoom.GetActorTransform(), FixedYawQuarterTurns)
        || !FixedRoom.AllowedYawQuarterTurns.Contains(FixedYawQuarterTurns)
        || CandidateYawQuarterTurns < 0 || CandidateYawQuarterTurns > 3
        || !CandidateRoom.AllowedYawQuarterTurns.Contains(CandidateYawQuarterTurns)
        || !HasValidFootprint(FixedRoom.FootprintInGridSteps) || !HasValidFootprint(CandidateRoom.FootprintInGridSteps))
    {
        return false;
    }
    const auto* FixedOpening = FindOpening(FixedRoom, FixedOpeningId);
    const auto* CandidateOpening = FindOpening(CandidateRoom, CandidateOpeningId);
    using namespace GirlSavior::RoomConnection;
    FGirlSaviorRoomOpeningGeometry FixedGeometry;
    FGirlSaviorRoomOpeningGeometry CandidateGeometry;
    if (!FixedOpening || !CandidateOpening
        || !TryResolveOpeningGeometry(FixedRoom.FootprintInGridSteps, FIntPoint::ZeroValue, FixedYawQuarterTurns,
            *FixedOpening, Standard, FixedGeometry)
        || !TryResolveOpeningGeometry(CandidateRoom.FootprintInGridSteps, FIntPoint::ZeroValue, CandidateYawQuarterTurns,
            *CandidateOpening, Standard, CandidateGeometry)
        || FixedGeometry.Normal != CandidateGeometry.Normal * -1)
    {
        return false;
    }
    const FIntPoint Offset = FixedGeometry.Threshold - CandidateGeometry.Threshold;
    const FVector Position = FixedRoom.GetActorLocation() + FVector(Offset.X * Standard.GridStepCm, Offset.Y * Standard.GridStepCm, 0.0);
    if (Position.ContainsNaN())
    {
        return false;
    }
    OutCandidateTransform = FTransform(FRotator(0.0, CandidateYawQuarterTurns * 90.0, 0.0), Position);
    return true;
}

bool ValidateRoomConnectionLayout(const AGirlSaviorRoomConnectionLayout& Layout, TArray<FString>& OutErrors)
{
    OutErrors.Reset();
    if (!IsValid(Layout.Standard) || !Layout.Standard->IsConfigurationValid())
    {
        OutErrors.Add(TEXT("ConnectionStandard: a valid opening format and dimensions are required"));
    }
    else if (!IsValid(Layout.GetLevel()) || Layout.Rooms.IsEmpty() || Layout.GetActorLocation().ContainsNaN())
    {
        OutErrors.Add(TEXT("RoomPlacement: the layout needs at least one room and a finite floor origin"));
    }
    else
    {
        FLayoutValidator(Layout, OutErrors).Validate();
    }
    return OutErrors.IsEmpty();
}

namespace
{
bool FailClosedGate(FText& OutError, FString Error)
{
    OutError = FText::FromString(MoveTemp(Error));
    return false;
}

bool GateBlockerFitsOpening(const UBoxComponent& Bounds, const FVector& ExtentCm, const UGirlSaviorRoomConnectionStandard& Standard,
    const AGirlSaviorExpeditionRoomModule& Module, FName OpeningId)
{
    const FGirlSaviorRoomOpening* Opening = Module.Openings.FindByPredicate([OpeningId](const FGirlSaviorRoomOpening& Candidate)
    {
        return Candidate.OpeningId == OpeningId;
    });
    const FVector LocalSideNormals[] = {FVector::ForwardVector, FVector::RightVector, -FVector::ForwardVector, -FVector::RightVector};
    if (!Opening || static_cast<uint8>(Opening->Side) >= UE_ARRAY_COUNT(LocalSideNormals))
    {
        return false;
    }
    const FVector LocalNormal = LocalSideNormals[static_cast<uint8>(Opening->Side)];
    const double HalfRoomDepthCm = 0.5 * Standard.GridStepCm
        * (LocalNormal.X != 0.0 ? Module.FootprintInGridSteps.X : Module.FootprintInGridSteps.Y);
    const FVector LocalThreshold = LocalNormal * HalfRoomDepthCm;
    const FTransform& ModuleTransform = Module.GetActorTransform();
    const FTransform& BlockerTransform = Bounds.GetComponentTransform();
    const FVector WorldNormal = ModuleTransform.TransformVectorNoScale(LocalNormal);
    const FVector LocalLateral = FVector::CrossProduct(FVector::UpVector, LocalNormal);
    const FVector WorldLateral = ModuleTransform.TransformVectorNoScale(LocalLateral);
    const FVector WorldUp = ModuleTransform.TransformVectorNoScale(FVector::UpVector);
    const FVector CenterFromThresholdCm = BlockerTransform.GetLocation() - ModuleTransform.TransformPosition(LocalThreshold);
    const auto ProjectHalfExtentCm = [&BlockerTransform, &ExtentCm](const FVector& WorldDirection)
    {
        return FVector::DotProduct(BlockerTransform.InverseTransformVectorNoScale(WorldDirection).GetAbs(), ExtentCm);
    };
    constexpr double GeometryToleranceCm = UE_KINDA_SMALL_NUMBER;
    const double MaxDepthCm = FMath::Abs(FVector::DotProduct(CenterFromThresholdCm, WorldNormal)) + ProjectHalfExtentCm(WorldNormal);
    const double MaxLateralCm = FMath::Abs(FVector::DotProduct(CenterFromThresholdCm, WorldLateral)) + ProjectHalfExtentCm(WorldLateral);
    const double TopCm = FVector::DotProduct(CenterFromThresholdCm, WorldUp) + ProjectHalfExtentCm(WorldUp);
    if (MaxDepthCm > Standard.InsertDepthPerSideCm + GeometryToleranceCm
        || MaxLateralCm > Standard.ClearWidthCm * 0.5 + Standard.InsertJambReserveCm + GeometryToleranceCm
        || TopCm > Standard.ClearHeightCm + Standard.InsertLintelReserveCm + GeometryToleranceCm)
    {
        return false;
    }

    const FVector ExtentWithToleranceCm = ExtentCm + FVector(GeometryToleranceCm);
    const FBox BlockerBox(-ExtentWithToleranceCm, ExtentWithToleranceCm);
    const FVector LocalHalfWidth = LocalLateral * (Standard.ClearWidthCm * 0.5);
    for (const double SideSign : {-1.0, 1.0})
    {
        for (const double HeightCm : {0.0, Standard.ClearHeightCm})
        {
            const FVector LocalCorner = LocalThreshold + SideSign * LocalHalfWidth + FVector::UpVector * HeightCm;
            const FVector WorldCorner = ModuleTransform.TransformPosition(LocalCorner);
            if (!BlockerBox.IsInsideOrOn(BlockerTransform.InverseTransformPositionNoScale(WorldCorner)))
            {
                return false;
            }
        }
    }
    return true;
}
}

bool GirlSavior::RoomConnection::TryResolveClosedRoomConnectionGate(const AGirlSaviorRoomConnectionLayout& Layout,
    const TMap<FName, const AGirlSaviorExpeditionRoomModule*>& ModulesById,
    FName GateId, FName FromId, FName ToId, FName OtherAllowedGateId, AGirlSaviorCombatDoor*& OutGate, FText& OutError)
{
    const FGirlSaviorRoomConnection* FinalConnection = nullptr;
    for (const FGirlSaviorRoomConnection& Connection : Layout.Connections)
    {
        if (Connection.ConnectionId == GateId)
        {
            FinalConnection = &Connection;
        }
        else if (Connection.ConnectionId != OtherAllowedGateId && Connection.InsertKind != EGirlSaviorRoomInsert::Arch)
        {
            return FailClosedGate(OutError, FString::Printf(TEXT("FixedRouteGate: retreat connection %s must be an open arch"),
                *Connection.ConnectionId.ToString()));
        }
    }
    if (!FinalConnection || FinalConnection->InsertKind != EGirlSaviorRoomInsert::Gate
        || !((FinalConnection->First.RoomInstanceId == FromId && FinalConnection->Second.RoomInstanceId == ToId)
            || (FinalConnection->First.RoomInstanceId == ToId && FinalConnection->Second.RoomInstanceId == FromId)))
    {
        return FailClosedGate(OutError, FString::Printf(TEXT("FixedRouteGate: connection %s needs to be the gate between %s and %s"),
            *GateId.ToString(), *FromId.ToString(), *ToId.ToString()));
    }

    AGirlSaviorCombatDoor* Gate = Cast<AGirlSaviorCombatDoor>(FinalConnection->InsertActor.Get());
    if (!IsValid(Gate) || Gate->bStartsOpen || Gate->IsOpen())
    {
        return FailClosedGate(OutError, FString::Printf(TEXT("FixedRouteGate: %s needs a door saved closed and currently closed"),
            *GateId.ToString()));
    }
    const UBoxComponent* Bounds = Gate->Bounds.Get();
    if (!IsValid(Bounds) || Bounds->GetOwner() != Gate || !Bounds->IsRegistered()
        || !Gate->GetActorEnableCollision() || !Bounds->IsQueryCollisionEnabled()
        || Bounds->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || Bounds->GetComponentTransform().ContainsNaN())
    {
        return FailClosedGate(OutError, FString::Printf(TEXT("FixedRouteGate: %s needs an active blocker for pawns"), *GateId.ToString()));
    }

    const FVector ExtentCm = Bounds->GetScaledBoxExtent().GetAbs();
    if (ExtentCm.ContainsNaN() || ExtentCm.GetMin() <= 0.0
        || !GateBlockerFitsOpening(*Bounds, ExtentCm, *Layout.Standard, *ModulesById.FindChecked(FinalConnection->First.RoomInstanceId),
            FinalConnection->First.OpeningId)
        || !GateBlockerFitsOpening(*Bounds, ExtentCm, *Layout.Standard, *ModulesById.FindChecked(FinalConnection->Second.RoomInstanceId),
            FinalConnection->Second.OpeningId))
    {
        return FailClosedGate(OutError, FString::Printf(
            TEXT("FixedRouteGate: %s blocker must cover the full authored aperture within the insert reserves"),
            *GateId.ToString()));
    }
    OutGate = Gate;
    return true;
}
