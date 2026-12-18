#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"

#include "Algo/Accumulate.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionCheckpointArrival.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchAssembly.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hash/Blake3.h"
#include "Progression/GirlSaviorRescueObjectiveReceipt.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"
#include "Serialization/MemoryWriter.h"

#define LOCTEXT_NAMESPACE "GirlSaviorRouteCheckpoint"

namespace GirlSavior::ExpeditionCheckpoint
{
bool CrossesEntryThreshold(const FVector& Previous, const FVector& Current,
    const FVector& Threshold, const FVector& Inward, double HalfWidthCm)
{
    const double Before = FVector::DotProduct(Previous - Threshold, Inward);
    const double After = FVector::DotProduct(Current - Threshold, Inward);
    if (Before > 0.0 || After <= 0.0)
    {
        return false;
    }
    const FVector Crossing = FMath::Lerp(Previous, Current, -Before / (After - Before));
    const FVector Across = FVector::CrossProduct(FVector::UpVector, Inward);
    return FMath::Abs(FVector::DotProduct(Crossing - Threshold, Across)) <= HalfWidthCm;
}
}

namespace
{
using ETrigger = EGirlSaviorExpeditionCheckpointTrigger;
using EStoredRescuePhase = EGirlSaviorExpeditionCheckpointRescuePhase;

const FName StartKey(TEXT("Start"));
const FName PortalKey(TEXT("BeforeRescue"));
const FName ObjectiveKey(TEXT("ObjectiveComplete"));
const FName RequiredEnemyKind(TEXT("RequiredEnemy"));

FName LandmarkKey(ETrigger Trigger)
{
    switch (Trigger)
    {
    case ETrigger::InitialLaunch: return StartKey;
    case ETrigger::BeforeRescueActivation: return PortalKey;
    case ETrigger::ObjectiveCompleted: return ObjectiveKey;
    case ETrigger::PersonalRequestItemCollected: return GirlSavior::ExpeditionRequests::LioraCopperRingSourceId;
    default: return NAME_None;
    }
}

struct FEntryMarkerBinding
{
    FGirlSaviorExpeditionCheckpointMarker Identity;
    FTransform Transform;
    FVector Inward = FVector::ZeroVector;
    FVector Threshold = FVector::ZeroVector;
    double HalfWidthCm = 0.0;
};

struct FLinkedCheckpointSeam
{
    FEntryMarkerBinding Entries[2];
    TWeakObjectPtr<AGirlSaviorCombatDoor> Door;

    const FEntryMarkerBinding* GetDestination(FName FromRoom) const
    {
        if (Entries[0].Identity.RoomId == FromRoom) { return &Entries[1]; }
        if (Entries[1].Identity.RoomId == FromRoom) { return &Entries[0]; }
        return nullptr;
    }
};

struct FRequiredEnemyBinding
{
    TWeakObjectPtr<const AGirlSaviorEnemyCharacter> Enemy;
    FGirlSaviorExpeditionCheckpointRoomSource Identity;
    int32 GateIndex = INDEX_NONE;
};

bool SameSource(const FGirlSaviorExpeditionCheckpointRoomSource& A, const FGirlSaviorExpeditionCheckpointRoomSource& B)
{
    return A.RoomId == B.RoomId && A.Kind == B.Kind && A.SourceId == B.SourceId;
}

bool SameMarker(const FGirlSaviorExpeditionCheckpointMarker& A, const FGirlSaviorExpeditionCheckpointMarker& B)
{
    return A.RoomId == B.RoomId && A.MarkerId == B.MarkerId && A.OpeningId == B.OpeningId
        && A.ConnectionId == B.ConnectionId && A.DisplayLabelKey == B.DisplayLabelKey;
}

FName MakeEntryId(FName RoomId, FName OpeningId)
{
    return FName(*FString::Printf(TEXT("%s.Entry.%s"), *RoomId.ToString(), *OpeningId.ToString()));
}

FEntryMarkerBinding MakeEntry(const FGirlSaviorRoomOpeningRef& Endpoint, FName ConnectionId, const FTransform& Transform,
    const FVector& Threshold, const FVector& Inward, double HalfWidthCm)
{
    FEntryMarkerBinding Result;
    Result.Identity.RoomId = Endpoint.RoomInstanceId;
    Result.Identity.OpeningId = Endpoint.OpeningId;
    Result.Identity.ConnectionId = ConnectionId;
    Result.Identity.MarkerId = MakeEntryId(Endpoint.RoomInstanceId, Endpoint.OpeningId);
    Result.Identity.DisplayLabelKey = Result.Identity.MarkerId;
    Result.Transform = Transform;
    Result.Threshold = Threshold;
    Result.Inward = Inward;
    Result.HalfWidthCm = HalfWidthCm;
    return Result;
}

bool MarkerHasLocalRetreat(const UWorld& World, const AGirlSaviorCharacter& Pawn, const AGirlSaviorCombatRoom& Room,
    const FTransform& Transform)
{
    const auto& Capsule = *Pawn.GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(ExpeditionCheckpointMarker), false, &Pawn);
    const FCollisionResponseParams Responses(Capsule.GetCollisionResponseToChannels());
    const ECollisionChannel Channel = Capsule.GetCollisionObjectType();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight());
    const FVector Location = Transform.GetLocation();
    const FVector Lift(0, 0, 2.0);
    const auto HasWalkableFloor = [&](const FVector& Center)
    {
        FHitResult Hit;
        const FVector CapsuleBase = Center - FVector(0, 0, Capsule.GetScaledCapsuleHalfHeight());
        return World.LineTraceSingleByChannel(Hit, CapsuleBase + FVector(0, 0, 10.0),
            CapsuleBase - FVector(0, 0, 40.0), Channel, Query, Responses)
            && Pawn.GetCharacterMovement()->IsWalkable(Hit);
    };
    if (!HasWalkableFloor(Location) || World.OverlapBlockingTestByChannel(Location + Lift,
        Transform.GetRotation(), Channel, Shape, Query, Responses)) { return false; }

    constexpr double RetreatDistanceCm = 150.0;
    const FVector Forward = Transform.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Forward);
    for (const FVector& Direction : {Forward, Side, -Side, -Forward})
    {
        const FVector Nearby = Location + Direction * RetreatDistanceCm;
        FHitResult Hit;
        if (Room.ContainsPoint(Nearby) && HasWalkableFloor(Nearby)
            && !World.SweepSingleByChannel(Hit, Location + Lift, Nearby + Lift,
                Transform.GetRotation(), Channel, Shape, Query, Responses))
        {
            return true;
        }
    }
    return false;
}
}

struct FGirlSaviorRouteCheckpointBindings
{
    FGuid RunId;
    FSoftObjectPath DestinationMap;
    FGirlSaviorExpeditionCheckpointRoute Route;
    TArray<FLinkedCheckpointSeam> Seams;
    TArray<FRequiredEnemyBinding> RequiredEnemies;
    TMap<FName, FEntryMarkerBinding> Landmarks;
    FName PuzzleFamily;
    FName PuzzleVariant;
    FName LastRoom;
    TOptional<FVector> Previous;
    TOptional<FGirlSaviorExpeditionCheckpointMarker> CrossedOpening;
    TOptional<FGirlSaviorExpeditionCheckpointMarker> PendingArrival;
    TSet<FName> RoomsWithoutEntryCheckpoint;

    const FEntryMarkerBinding* FindMarker(const FGirlSaviorExpeditionCheckpointMarker& Identity) const
    {
        if (Identity.ConnectionId.IsNone())
        {
            for (const auto& Entry : Landmarks)
            {
                if (SameMarker(Entry.Value.Identity, Identity)) { return &Entry.Value; }
            }
        }
        else
        {
            for (const auto& Seam : Seams)
            {
                for (const auto& Entry : Seam.Entries)
                {
                    if (SameMarker(Entry.Identity, Identity)) { return &Entry; }
                }
            }
        }
        return nullptr;
    }
};

bool AGirlSaviorExpeditionRoute::InitializeCheckpointBindings(const FGirlSaviorExpeditionLaunch& Launch,
    const FTransform& Spawn, FText& OutError)
{
    const bool bGathering = !ResourceGathering.ObjectiveId.IsNone();
    const bool bReconnaissance = !Reconnaissance.ObjectiveId.IsNone();
    OutError = LOCTEXT("CheckpointBindings", "Не удалось связать контрольные точки маршрута.");
    if (!Encounter.IsValid() || !EntryRoom.IsValid() || Launch.MissionId != MissionId || CheckpointBindings)
    {
        return false;
    }
    auto Binding = MakeShared<FGirlSaviorRouteCheckpointBindings>();
    Binding->RunId = Launch.RunId;
    Binding->DestinationMap = Launch.ExpeditionMap.ToSoftObjectPath();
    auto& Route = Binding->Route;
    TMap<FName, const AGirlSaviorCombatRoom*> Rooms;
    for (const auto& Room : CheckpointRoomsInSpecOrder)
    {
        if (!Room.IsValid()) { return false; }
        Route.Rooms.AddDefaulted_GetRef().RoomId = Room->RoomId;
        Rooms.Add(Room->RoomId, Room.Get());
    }

    const auto FindRoom = [&Rooms](const FVector& Location) -> const AGirlSaviorCombatRoom*
    {
        const AGirlSaviorCombatRoom* Result = nullptr;
        for (const auto& Entry : Rooms)
        {
            if (Entry.Value->ContainsPoint(Location))
            {
                if (Result) { return nullptr; }
                Result = Entry.Value;
            }
        }
        return Result;
    };
    TSet<FName> BoundConnections;
    const auto AddSeam = [&](FLinkedCheckpointSeam Seam, EGirlSaviorRoomInsert InsertKind)
    {
        const FName ConnectionId = Seam.Entries[0].Identity.ConnectionId;
        if (ConnectionId.IsNone() || BoundConnections.Contains(ConnectionId)) { return false; }
        FGirlSaviorExpeditionCheckpointConnection Connection;
        Connection.ConnectionId = ConnectionId;
        Connection.InsertKind = InsertKind;
        Connection.First = {Seam.Entries[0].Identity.RoomId, Seam.Entries[0].Identity.OpeningId};
        Connection.Second = {Seam.Entries[1].Identity.RoomId, Seam.Entries[1].Identity.OpeningId};
        for (const auto& Entry : Seam.Entries)
        {
            auto* Room = Route.Rooms.FindByPredicate([&](const auto& Row) { return Row.RoomId == Entry.Identity.RoomId; });
            if (!Room || Entry.Identity.OpeningId.IsNone() || Entry.Transform.ContainsNaN()
                || !Rooms.FindChecked(Room->RoomId)->ContainsPoint(Entry.Transform.GetLocation())
                || Room->ActiveOpeningIds.Contains(Entry.Identity.OpeningId)) { return false; }
            Room->ActiveOpeningIds.Add(Entry.Identity.OpeningId);
        }
        const auto* Door = Seam.Door.Get();
        if (Door && (Door == GeneratedPuzzleGate.Get() || ConnectionId == FixedRescueRoute.PuzzleGateConnectionId))
        {
            Connection.GatePurpose = EGirlSaviorExpeditionGatePurpose::Puzzle;
        }
        else if (Door && (Door == RescueDoor.Get() || Door == HuntGate.Get() || Door == ResourceGatheringFinalGate.Get()
            || Door == ReconnaissanceFinalGate.Get()
            || ProgressionGates.ContainsByPredicate([Door](const auto& Gate) { return Gate.Door.Get() == Door; })))
        {
            Connection.GatePurpose = EGirlSaviorExpeditionGatePurpose::Objective;
        }
        BoundConnections.Add(ConnectionId);
        Route.Connections.Add(Connection);
        Binding->Seams.Add(MoveTemp(Seam));
        return true;
    };

    const auto* Manifest = bReconnaissance ? FixedReconnaissanceRoute.Layout.Get()
        : bGathering ? FixedResourceGatheringRoute.Layout.Get()
        : (GeneratedRoomLayout ? GeneratedRoomLayout.Get() : FixedRescueRoute.Layout.Get());
    if (Manifest)
    {
        if (!Manifest->Standard) { return false; }
        const double Step = Manifest->Standard->GridStepCm;
        for (auto& Row : Route.Rooms)
        {
            const auto* Module = Manifest->Rooms.FindByPredicate([&Row](const auto& Actor)
                { return Actor && Actor->RoomInstanceId == Row.RoomId; });
            if (!Module) { return false; }
            Row.TemplateId = (*Module)->TemplateId;
            const auto Local = (*Module)->GetActorTransform().GetRelativeTransform(PassageRoot);
            Row.GridCenter = FIntPoint(FMath::RoundToInt(Local.GetLocation().X / Step),
                FMath::RoundToInt(Local.GetLocation().Y / Step));
            Row.YawQuarterTurns = (FMath::RoundToInt(Local.Rotator().Yaw / 90.0) + 4) % 4;
        }
        for (const auto& Connection : Manifest->Connections)
        {
            FLinkedCheckpointSeam Seam;
            Seam.Door = Cast<AGirlSaviorCombatDoor>(Connection.InsertActor.Get());
            const FGirlSaviorRoomOpeningRef Endpoints[] = {Connection.First, Connection.Second};
            for (int32 Index = 0; Index < 2; ++Index)
            {
                const auto& Endpoint = Endpoints[Index];
                const auto* ModulePtr = Manifest->Rooms.FindByPredicate([&](const auto& Module)
                    { return Module && Module->RoomInstanceId == Endpoint.RoomInstanceId; });
                if (!ModulePtr) { return false; }
                const auto& Module = **ModulePtr;
                const auto* Opening = Module.Openings.FindByPredicate([&](const auto& Candidate)
                    { return Candidate.OpeningId == Endpoint.OpeningId; });
                const auto* Row = Route.Rooms.FindByPredicate([&](const auto& Room) { return Room.RoomId == Endpoint.RoomInstanceId; });
                FGirlSaviorRoomOpeningGeometry Geometry;
                if (!Opening || !Opening->bAllowsEntry || !Row
                    || !GirlSavior::RoomConnection::TryResolveOpeningGeometry(Module.FootprintInGridSteps,
                        Row->GridCenter, Row->YawQuarterTurns, *Opening, *Manifest->Standard, Geometry)) { return false; }
                const FVector Threshold = PassageRoot.TransformPosition(FVector(Geometry.Threshold.X * Step,
                    Geometry.Threshold.Y * Step, Module.GetActorLocation().Z - PassageRoot.GetLocation().Z));
                Seam.Entries[Index] = MakeEntry(Endpoint, Connection.ConnectionId,
                    Opening->EntryTransformLocal * Module.GetActorTransform(), Threshold,
                    PassageRoot.TransformVectorNoScale(FVector(-Geometry.Normal.X, -Geometry.Normal.Y, 0)),
                    Manifest->Standard->ClearWidthCm * 0.5);
            }
            if (!AddSeam(MoveTemp(Seam), Connection.InsertKind)) { return false; }
        }
    }
    else
    {
        for (int32 Index = 1; Index < CheckpointRoomsInSpecOrder.Num(); ++Index)
        {
            const auto& First = *CheckpointRoomsInSpecOrder[Index - 1].Get();
            const auto& Second = *CheckpointRoomsInSpecOrder[Index].Get();
            const auto* A = First.Neighbors.FindByPredicate([&](const auto& Link) { return Link.Room == &Second; });
            const auto* B = Second.Neighbors.FindByPredicate([&](const auto& Link) { return Link.Room == &First; });
            if (!A || !B || A->CheckpointConnectionId.IsNone() || A->CheckpointConnectionId != B->CheckpointConnectionId)
            {
                return false;
            }
            const FVector Normal = (Second.Volume->GetComponentLocation() - First.Volume->GetComponentLocation()).GetSafeNormal2D();
            const FVector Threshold = A->Door ? A->Door->GetActorLocation()
                : (A->CheckpointEntryMarker.GetLocation() + B->CheckpointEntryMarker.GetLocation()) * 0.5;
            FLinkedCheckpointSeam Seam;
            Seam.Door = A->Door.Get();
            Seam.Entries[0] = MakeEntry({First.RoomId, A->CheckpointOpeningId}, A->CheckpointConnectionId,
                A->CheckpointEntryMarker, Threshold, -Normal, 170.0);
            Seam.Entries[1] = MakeEntry({Second.RoomId, B->CheckpointOpeningId}, B->CheckpointConnectionId,
                B->CheckpointEntryMarker, Threshold, Normal, 170.0);
            if (Normal.IsNearlyZero() || !AddSeam(MoveTemp(Seam), A->Door ? EGirlSaviorRoomInsert::Gate : EGirlSaviorRoomInsert::Arch))
            {
                return false;
            }
        }
    }

    const auto AddLandmark = [&](FName Key, FName RoomId, const FTransform& Fallback)
    {
        if (Binding->Landmarks.Contains(Key)) { return false; }
        auto& Entry = Binding->Landmarks.Add(Key);
        Entry.Identity.RoomId = RoomId;
        Entry.Identity.MarkerId = Key;
        Entry.Identity.DisplayLabelKey = Key;
        Entry.Transform = CheckpointLandmarks.Contains(Key) ? CheckpointLandmarks.FindChecked(Key) : Fallback;
        return !Entry.Transform.ContainsNaN() && Rooms.FindChecked(RoomId)->ContainsPoint(Entry.Transform.GetLocation());
    };
    const auto* GoalPoint = RescuePortal ? RescuePortal.Get() : (WeaponPickup ? WeaponPickup.Get() : FinalExtraction.Get());
    if (!IsValid(GoalPoint)) { return false; }
    const FTransform* AuthoredGoal = CheckpointLandmarks.Find(ObjectiveKey);
    FTransform GoalTransform = AuthoredGoal ? *AuthoredGoal : GoalPoint->GetActorTransform();
    TOptional<FTransform> LegacyGatheringGoal;
    if (bGathering)
    {
        const auto* FinalSeam = Binding->Seams.FindByPredicate([this](const auto& Seam)
        {
            return Seam.Entries[0].Identity.ConnectionId == FixedResourceGatheringRoute.FinalGateConnectionId
                && Seam.Door.Get() == ResourceGatheringFinalGate.Get();
        });
        const auto* SharedSide = FinalSeam ? FinalSeam->GetDestination(FixedResourceGatheringRoute.FinalRoomId) : nullptr;
        if (!SharedSide || SharedSide->Identity.RoomId != FixedResourceGatheringRoute.SharedCacheRoomId)
        {
            return false;
        }
        GoalTransform = SharedSide->Transform;
        if (Launch.AssemblyRecord && Launch.AssemblyRecord->RuntimePlan)
        {
            // Resume on the approach side of the cache room, away from the newly opened exit.
            for (const auto& Seam : Binding->Seams)
            {
                if (&Seam == FinalSeam) { continue; }
                const auto* Approach = Seam.GetDestination(SharedSide->Identity.RoomId);
                if (!Approach) { continue; }
                LegacyGatheringGoal = GoalTransform;
                GoalTransform = Seam.GetDestination(Approach->Identity.RoomId)->Transform;
                break;
            }
        }
    }
    const FVector GoalLocation = GoalTransform.GetLocation();
    const auto* GoalRoom = FindRoom(GoalLocation);
    if (!AddLandmark(StartKey, EntryRoom->RoomId, Spawn)
        || (!bReconnaissance && (!GoalRoom || !AddLandmark(ObjectiveKey, GoalRoom->RoomId, GoalTransform)))
        || (RescuePortal && (!RescueRoom.IsValid() || !AddLandmark(PortalKey, RescueRoom->RoomId, RescuePortal->GetActorTransform()))))
    {
        return false;
    }
    if (Launch.AssemblyRecord && Launch.AssemblyRecord->RuntimePlan)
    {
        Binding->Landmarks.FindChecked(StartKey).Identity.MarkerId = Launch.AssemblyRecord->EntryMarkerId;
    }
    if (bReconnaissance)
    {
        const auto* Pawn = Encounter->GetHero();
        if (!Pawn && Encounter->IsPassageEncounter()) Pawn = Cast<AGirlSaviorCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
        const auto AddSurveyMarker = [&](FName PointId, FName RoomId)
        {
            const auto* Authored = CheckpointLandmarks.Find(PointId);
            const auto* Room = Rooms.FindRef(RoomId);
            return Pawn && Authored && Room && FindRoom(Authored->GetLocation()) == Room
                && MarkerHasLocalRetreat(*GetWorld(), *Pawn, *Room, *Authored)
                && AddLandmark(PointId, RoomId, *Authored);
        };
        if (Launch.MissionSpec.Reconnaissance != Reconnaissance
            || !AddSurveyMarker(Reconnaissance.FirstLandmarkId, FixedReconnaissanceRoute.FirstLandmarkRoomId)
            || !AddSurveyMarker(Reconnaissance.SecondLandmarkId, FixedReconnaissanceRoute.SecondLandmarkRoomId))
        {
            OutError = LOCTEXT("ReconnaissanceRetreat", "Для каждого ориентира разведки нужна безопасная точка возврата.");
            return false;
        }
    }

    if (!Launch.PersonalRequestId.IsNone())
    {
        const FName MergeRoomId = bGathering ? FixedResourceGatheringRoute.MergeRoomId
            : (GeneratedNavigationMerge.RoomId.IsNone() ? NavigationWeaponRoomId : GeneratedNavigationMerge.RoomId);
        const auto* MergeRoom = Rooms.FindRef(MergeRoomId);
        const auto* Pawn = Encounter->GetHero();
        if (!Pawn && Encounter->IsPassageEncounter()) Pawn = Cast<AGirlSaviorCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
        if (!Pawn || !MergeRoom)
        {
            return false;
        }
        const FEntryMarkerBinding* Retreat = nullptr;
        for (const auto& Seam : Binding->Seams)
        {
            for (const auto& Entry : Seam.Entries)
            {
                if (Entry.Identity.RoomId == MergeRoomId
                    && (!Retreat || Entry.Identity.MarkerId.LexicalLess(Retreat->Identity.MarkerId))
                    && MarkerHasLocalRetreat(*GetWorld(), *Pawn, *MergeRoom, Entry.Transform))
                {
                    Retreat = &Entry;
                }
            }
        }
        const FName Key = GirlSavior::ExpeditionRequests::LioraCopperRingSourceId;
        if (!Retreat || !AddLandmark(Key, MergeRoomId, Retreat->Transform)
            || !MarkerHasLocalRetreat(*GetWorld(), *Pawn, *MergeRoom, Binding->Landmarks.FindChecked(Key).Transform))
        {
            OutError = LOCTEXT("RequestPickupRetreat", "Для медного кольца нужна безопасная точка возврата.");
            return false;
        }
    }

    if (Launch.AssemblyRecord)
    {
        if (Launch.AssemblyRecord->RuntimePlan)
        {
            for (const auto& RoomBinding : Launch.AssemblyRecord->RuntimePlan->RoomBindings)
            {
                if (RoomBinding.SourceId.ToString().EndsWith(TEXT(".SkipEntryCheckpoint")) && Rooms.Contains(RoomBinding.RoomId))
                {
                    Binding->RoomsWithoutEntryCheckpoint.Add(RoomBinding.RoomId);
                }
            }
        }
        else if (Launch.IsGeneratedLayout())
        {
            return false;
        }
        FGirlSaviorExpeditionCheckpoint GeneratedCheckpoint;
        GeneratedCheckpoint.RunId = Launch.RunId;
        GeneratedCheckpoint.MissionId = MissionId;
        GeneratedCheckpoint.DestinationMap = Launch.ExpeditionMap.ToSoftObjectPath();
        GeneratedCheckpoint.Objective = DescribeObjective();
        GeneratedCheckpoint.Route = Route;
        GeneratedCheckpoint.Reconnaissance = Reconnaissance;
        GeneratedCheckpoint.ReconnaissanceFinalGateId = FixedReconnaissanceRoute.FinalGateConnectionId;
        FString Reason;
        if (!GirlSavior::ExpeditionAssembly::TryCaptureGeneratedCheckpointLayout(Launch, GeneratedCheckpoint, Reason))
        {
            OutError = FText::FromString(Reason);
            return false;
        }
        Route = MoveTemp(GeneratedCheckpoint.Route);
        Binding->PuzzleFamily = Route.Puzzle.FamilyId;
        Binding->PuzzleVariant = Route.Puzzle.VariantId;
    }
    else if (FixedPuzzle || FixedSidePuzzle)
    {
        Binding->PuzzleFamily = FixedPuzzle ? FName(TEXT("CapriciousDoor")) : FName(TEXT("MusicalPlates"));
        Binding->PuzzleVariant = FixedPuzzle ? FixedPuzzle->PuzzleId : FixedSidePuzzle->PuzzleId;
    }

    if (!Launch.AssemblyRecord)
    {
        const auto AddPointSource = [&](const AGirlSaviorExpeditionInteractionPoint* Point, FName Kind)
        {
            if (!Point) { return true; }
            const auto* Room = FindRoom(Point->GetActorLocation());
            if (!Room) { return false; }
            Route.Sources.Add({Room->RoomId, Kind, Point->SourceId.IsNone() ? Room->RoomId : Point->SourceId});
            return true;
        };
        if (!AddPointSource(EarlyExtraction, TEXT("EarlyExit")) || !AddPointSource(FinalExtraction, TEXT("FinalExit"))
            || !AddPointSource(RescuePortal, TEXT("RescuePortal")) || !AddPointSource(WeaponPickup, TEXT("WeaponPickup"))
            || !AddPointSource(FixedReconnaissanceRoute.FirstLandmark, TEXT("ReconnaissanceLandmark"))
            || !AddPointSource(FixedReconnaissanceRoute.SecondLandmark, TEXT("ReconnaissanceLandmark")))
        {
            return false;
        }
        for (const auto* Hearth : GetCampfires())
        {
            if (!AddPointSource(Hearth, TEXT("Campfire"))) { return false; }
        }
        for (const auto& Cache : LootCaches)
        {
            if (!IsValid(Cache) || !Rooms.Contains(Cache->RequiredRoomId)) { return false; }
            Route.Sources.Add({Cache->RequiredRoomId, TEXT("Cache"), Cache->CacheId});
        }
        for (const auto& Room : CheckpointRoomsInSpecOrder)
        {
            for (const auto& Entrance : Room->Entrances)
            {
                if (Entrance.EntranceId.IsNone()) { return false; }
                Route.Sources.Add({Room->RoomId, TEXT("WaveEntrance"), Entrance.EntranceId});
            }
        }
    }

    TSet<FName> BoundEnemyIds;
    for (const auto& Placed : Encounter->PlacedEnemies)
    {
        const auto* Enemy = Placed.Get();
        const int32* GateIndex = GateIndexByRequiredEnemy.Find(Enemy);
        if (GateIndex)
        {
            const FName RoomId = ProgressionGates[*GateIndex].CombatRoom->RoomId;
            const FName* SourceId = Enemy->Tags.FindByPredicate([](FName Tag)
                { return Tag.ToString().StartsWith(TEXT("CheckpointEnemy.")); });
            const FString Prefix = FString(TEXT("CheckpointEnemy.")) + RoomId.ToString() + TEXT(".");
            if (!SourceId || !SourceId->ToString().StartsWith(Prefix) || BoundEnemyIds.Contains(*SourceId)
                || Enemy->Tags.ContainsByPredicate([SourceId](const FName& Tag)
                    { return &Tag != SourceId && Tag.ToString().StartsWith(TEXT("CheckpointEnemy.")); }))
            {
                return false;
            }
            BoundEnemyIds.Add(*SourceId);
            Binding->RequiredEnemies.Add({Enemy, {RoomId, RequiredEnemyKind, *SourceId}, *GateIndex});
            Route.Sources.Add(Binding->RequiredEnemies.Last().Identity);
        }
    }

    TArray<uint8> SignatureBytes;
    FMemoryWriter Writer(SignatureBytes, true);
    const auto WriteId = [&Writer](FName Name) { FString Text = Name.ToString(); Writer << Text; };
    WriteId(MissionId);
    TMap<int64, FTransform> LocalTransforms;
    auto WriteTransform = [this, &Writer, &LocalTransforms](FTransform Transform)
    {
        if (!PassageRoot.Equals(FTransform::Identity))
        {
            Transform = Transform.GetRelativeTransform(PassageRoot);
            LocalTransforms.Add(Writer.Tell(), Transform);
        }
        Writer << Transform;
    };
    for (const auto& Room : Route.Rooms)
    {
        WriteId(Room.RoomId);
        WriteId(Room.TemplateId);
        WriteId(Room.VariantId);
        const auto& Box = *Rooms.FindChecked(Room.RoomId)->Volume;
        WriteTransform(Box.GetComponentTransform());
        FVector Extent = Box.GetScaledBoxExtent();
        Writer << Extent;
    }
    if (!Binding->RoomsWithoutEntryCheckpoint.IsEmpty())
    {
        // Keep the original signature for routes that use the legacy entry policy.
        WriteId(TEXT("RoomsWithoutEntryCheckpoint"));
        int32 RoomCount = Binding->RoomsWithoutEntryCheckpoint.Num();
        Writer << RoomCount;
        for (const auto& Room : Route.Rooms)
        {
            if (Binding->RoomsWithoutEntryCheckpoint.Contains(Room.RoomId))
            {
                WriteId(Room.RoomId);
            }
        }
    }
    for (const auto& Seam : Binding->Seams)
    {
        WriteId(Seam.Entries[0].Identity.ConnectionId);
        for (const auto& Entry : Seam.Entries)
        {
            WriteId(Entry.Identity.MarkerId);
            WriteTransform(Entry.Transform);
        }
        if (const auto* Door = Seam.Door.Get())
        {
            WriteTransform(Door->Bounds->GetComponentTransform());
            FVector Extent = Door->Bounds->GetScaledBoxExtent();
            Writer << Extent;
        }
    }
    for (const auto& Source : Route.Sources)
    {
        WriteId(Source.RoomId);
        WriteId(Source.Kind);
        WriteId(Source.SourceId);
    }
    int64 ObjectiveTransformOffset = INDEX_NONE;
    for (const auto& Landmark : {StartKey, PortalKey, ObjectiveKey})
    {
        if (const auto* Entry = Binding->Landmarks.Find(Landmark))
        {
            WriteId(Entry->Identity.RoomId);
            if (Landmark == ObjectiveKey) { ObjectiveTransformOffset = Writer.Tell(); }
            WriteTransform(Entry->Transform);
        }
    }
    if (!Launch.PersonalRequestId.IsNone())
    {
        const FName Key = GirlSavior::ExpeditionRequests::LioraCopperRingSourceId;
        const auto& Entry = Binding->Landmarks.FindChecked(Key);
        WriteId(Key);
        WriteId(Entry.Identity.RoomId);
        WriteTransform(Entry.Transform);
    }
    if (bReconnaissance)
    {
        for (const FName Landmark : {Reconnaissance.FirstLandmarkId, Reconnaissance.SecondLandmarkId})
        {
            const auto& Entry = Binding->Landmarks.FindChecked(Landmark);
            WriteId(Landmark);
            WriteId(Entry.Identity.RoomId);
            WriteTransform(Entry.Transform);
        }
    }
    const auto HashBindings = [&SignatureBytes]()
    {
        const auto Signature = FBlake3::HashBuffer(SignatureBytes.GetData(), SignatureBytes.Num());
        uint64 Hash;
        FMemory::Memcpy(&Hash, Signature.GetBytes(), sizeof(Hash));
        return Hash;
    };
    Route.BindingSignature = HashBindings();
    if (!LocalTransforms.IsEmpty()
        && (!Launch.ResumeCheckpoint || Launch.ResumeCheckpoint->Route.BindingSignature != Route.BindingSignature))
    {
        // Reconnecting another door translates the whole layout. Quantize sub-micron
        // subtraction noise only after checking the original E1 signature.
        const int64 End = Writer.Tell();
        for (auto& Pair : LocalTransforms)
        {
            auto& Transform = Pair.Value;
            FVector P = Transform.GetLocation();
            for (int32 Axis = 0; Axis < 3; ++Axis)
                P[Axis] = FMath::RoundToInt64(P[Axis] * 10000.) / 10000.;
            Transform.SetLocation(P);
            Writer.Seek(Pair.Key);
            Writer << Transform;
        }
        Writer.Seek(End);
        Route.BindingSignature = HashBindings();
    }
    if (LegacyGatheringGoal && Launch.ResumeCheckpoint.IsValid() && ObjectiveTransformOffset != INDEX_NONE
        && Launch.ResumeCheckpoint->Route.BindingSignature != Route.BindingSignature)
    {
        Writer.Seek(ObjectiveTransformOffset);
        WriteTransform(*LegacyGatheringGoal);
        const uint64 PreviousSignature = HashBindings();
        if (PreviousSignature == Launch.ResumeCheckpoint->Route.BindingSignature)
        {
            Route.BindingSignature = PreviousSignature;
        }
    }
    if (!PassageRoot.Equals(FTransform::Identity) && Launch.ResumeCheckpoint.IsValid())
    {
        const auto& Saved = *Launch.ResumeCheckpoint;
        const auto* Marker = Binding->FindMarker(Saved.Marker);
        if (!Marker || !SameMarker(Marker->Identity, Saved.Marker) || Saved.Route.BindingSignature != Route.BindingSignature
            || Saved.Route.Rooms.Num() != Route.Rooms.Num() || Saved.Route.Connections.Num() != Route.Connections.Num())
        {
            UE_LOG(LogTemp, Warning, TEXT("GS57 cold binding drift marker=%d saved=%llu bound=%llu"),
                Marker != nullptr, Saved.Route.BindingSignature, Route.BindingSignature);
            return false;
        }
    }
    auto* StartRoom = Route.Rooms.FindByPredicate([this](const auto& Room) { return Room.RoomId == EntryRoom->RoomId; });
    StartRoom->bVisited = StartRoom->bEntryCheckpointHandled = true;
    const auto* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
    const auto* Campaign = Save ? Save->GetCommittedCampaignState() : nullptr;
    if (!Launch.PersonalRequestId.IsNone() && (!Campaign || !Campaign->Visits.HasDeliveredRequest(Launch.RunId)))
    {
        const FName SourceId = GirlSavior::ExpeditionRequests::LioraCopperRingSourceId;
        const auto& PickupMarker = Binding->Landmarks.FindChecked(SourceId);
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        PersonalRequestPickup = GetWorld()->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(
            AGirlSaviorExpeditionInteractionPoint::StaticClass(), PickupMarker.Transform, Params);
        if (!IsValid(PersonalRequestPickup))
        {
            return false;
        }
        PersonalRequestPickup->InteractionKind = EGirlSaviorExpeditionInteractionKind::PersonalRequestPickup;
        PersonalRequestPickup->SourceId = SourceId;
        if (!PersonalRequestPickup->ConfigureCopperRingPickup())
        {
            PersonalRequestPickup->Destroy();
            PersonalRequestPickup = nullptr;
            return false;
        }
    }
    CheckpointBindings = MoveTemp(Binding);
    ResetCheckpointArrival(Spawn.GetLocation());
    OutError = FText::GetEmpty();
    return true;
}

void AGirlSaviorExpeditionRoute::ResetCheckpointArrival(const FVector& Location)
{
    if (!CheckpointBindings) { return; }
    auto& Binding = *CheckpointBindings;
    Binding.Previous = Location;
    Binding.LastRoom = NAME_None;
    Binding.CrossedOpening.Reset();
    Binding.PendingArrival.Reset();
    for (const auto& Room : CheckpointRoomsInSpecOrder)
    {
        if (Room.IsValid() && Room->ContainsPoint(Location))
        {
            Binding.LastRoom = Room->RoomId;
            break;
        }
    }
}

void AGirlSaviorExpeditionRoute::TrackCheckpointArrival(const FVector& Location)
{
    if (!CheckpointBindings || Location.ContainsNaN()) { return; }
    auto& Binding = *CheckpointBindings;
    if (!Binding.Previous)
    {
        ResetCheckpointArrival(Location);
        return;
    }
    const FVector Previous = Binding.Previous.GetValue();
    Binding.Previous = Location;
    for (const auto& Seam : Binding.Seams)
    {
        const auto* Entry = Seam.GetDestination(Binding.LastRoom);
        if (Entry && (Seam.Door.IsExplicitlyNull() || (Seam.Door.IsValid() && Seam.Door->IsOpen()))
            && GirlSavior::ExpeditionCheckpoint::CrossesEntryThreshold(Previous, Location,
                Entry->Threshold, Entry->Inward, Entry->HalfWidthCm))
        {
            Binding.CrossedOpening = Entry->Identity;
            break;
        }
    }
    for (const auto& Room : CheckpointRoomsInSpecOrder)
    {
        if (!Room.IsValid() || !Room->ContainsPoint(Location)) { continue; }
        const FName RoomId = Room->RoomId;
        if (RuntimeDuckCurse.IsValid() && RoomId != RuntimeDuckCurse->GetRoomId())
        {
            RuntimeDuckCurse->LeaveRoom();
        }
        if (RoomId != Binding.LastRoom && Binding.CrossedOpening && Binding.CrossedOpening->RoomId == RoomId)
        {
            auto* State = Binding.Route.Rooms.FindByPredicate([RoomId](const auto& Entry) { return Entry.RoomId == RoomId; });
            const bool bFirstVisit = !State->bVisited;
            State->bVisited = true;
            const bool bRescueActive = RescuePhase == EGirlSaviorRescuePhase::Charging || RescuePhase == EGirlSaviorRescuePhase::AwaitingCommit;
            if (bFirstVisit && bRescueActive) { State->bEntryCheckpointSuppressed = true; }
            if (!bRescueActive && !State->bEntryCheckpointHandled && !State->bEntryCheckpointSuppressed
                && !Binding.RoomsWithoutEntryCheckpoint.Contains(RoomId))
            {
                Binding.PendingArrival = Binding.CrossedOpening;
            }
            RefreshNavigationCues();
        }
        if (Binding.LastRoom != RoomId)
        {
            Binding.LastRoom = RoomId;
            Binding.CrossedOpening.Reset();
        }
        return;
    }
}

bool AGirlSaviorExpeditionRoute::GetPendingCheckpointEntry(FGirlSaviorExpeditionCheckpointMarker& OutMarker) const
{
    if (!CheckpointBindings || !CheckpointBindings->PendingArrival) { return false; }
    OutMarker = CheckpointBindings->PendingArrival.GetValue();
    return true;
}

bool AGirlSaviorExpeditionRoute::StageEarlyGatewayMarker(FGirlSaviorExpeditionCheckpoint& Candidate, FText& Error) const
{
    if (!CheckpointBindings || Candidate.RunId != CheckpointBindings->RunId || Candidate.Objective.bCompleted) return false;
    const auto& Primary = Candidate.Route.Runtime.PrimaryPath;
    const FName Hub = GetGatewayRoomId(false);
    const int32 Index = Primary.IndexOfByKey(Hub);
    if (Index <= 0) return false;
    for (const auto& Seam : CheckpointBindings->Seams)
    {
        const auto* Entry = Seam.GetDestination(Primary[Index - 1]);
        if (!Entry || Entry->Identity.RoomId != Hub) continue;
        auto* Saved = Candidate.Route.Rooms.FindByPredicate([Hub](const auto& Room) { return Room.RoomId == Hub; });
        if (!Saved) return false;
        Saved->bEntryCheckpointHandled = Saved->bVisited = true;
        Candidate.Trigger = ETrigger::FirstRoomEntry;
        Candidate.Marker = Entry->Identity;
        Error = FText::GetEmpty();
        return true;
    }
    Error = LOCTEXT("MissingGateway", "Не найден обратный проход. Отойдите от выхода.");
    return false;
}

FName AGirlSaviorExpeditionRoute::GetGatewayRoomId(bool bFinal) const
{
    if (!CheckpointBindings) return NAME_None;
    const auto& Runtime = CheckpointBindings->Route.Runtime;
    const FName Source = bFinal ? Runtime.FinalExitSourceId : Runtime.EarlyExitSourceId;
    const auto* Match = Runtime.RoomBindings.FindByPredicate([Source](const auto& Row) { return Row.SourceId == Source; });
    return Match ? Match->RoomId : NAME_None;
}

bool AGirlSaviorExpeditionRoute::GetReturnGatewaySockets(bool bFinal, FTransform& Rear, TArray<FTransform>& Other) const
{
    if (!CheckpointBindings) return false;
    const auto& Primary = CheckpointBindings->Route.Runtime.PrimaryPath;
    const FName Hub = GetGatewayRoomId(bFinal);
    const int32 Index = Primary.IndexOfByKey(Hub);
    if (Index <= 0) return false;
    Other.Reset();
    bool bRear = false;
    for (const auto& Seam : CheckpointBindings->Seams)
    {
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const auto& Entry = Seam.Entries[Side];
            if (Entry.Identity.RoomId != Hub) continue;
            const FTransform Socket(Entry.Inward.Rotation(), Entry.Threshold);
            if (Seam.Entries[1-Side].Identity.RoomId == Primary[Index - 1])
            {
                if (bRear) return false;
                bRear = true;
                Rear = Socket;
            }
            else Other.Add(Socket);
        }
    }
    return bRear && (bFinal || !Other.IsEmpty());
}

void AGirlSaviorExpeditionRoute::MarkRouteCheckpointCommitted(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    if (!CheckpointBindings || Checkpoint.RunId != CheckpointBindings->RunId) { return; }
    // A landmark or side victory can commit before the arrival observer sees
    // the crossing. Keep that verified visit in the next route capture.
    if (auto* Room = CheckpointBindings->Route.Rooms.FindByPredicate([&](const auto& Row)
        { return Row.RoomId == Checkpoint.Marker.RoomId; }))
    {
        Room->bVisited = true;
    }
    if (!CheckpointBindings->PendingArrival) { return; }
    const FName RoomId = CheckpointBindings->PendingArrival->RoomId;
    if (Checkpoint.Route.Rooms.ContainsByPredicate([RoomId](const auto& Room)
        { return Room.RoomId == RoomId && Room.bEntryCheckpointHandled; }))
    {
        auto* State = CheckpointBindings->Route.Rooms.FindByPredicate([RoomId](const auto& Room) { return Room.RoomId == RoomId; });
        State->bEntryCheckpointHandled = true;
        CheckpointBindings->PendingArrival.Reset();
    }
}

bool AGirlSaviorExpeditionRoute::WasCheckpointRoomVisited(FName RoomId) const
{
    return CheckpointBindings && CheckpointBindings->Route.Rooms.ContainsByPredicate([RoomId](const auto& Room)
        { return Room.RoomId == RoomId && Room.bVisited; });
}

FGirlSaviorExpeditionObjectiveSnapshot AGirlSaviorExpeditionRoute::DescribeObjective() const
{
    using EKind = EGirlSaviorExpeditionObjectiveKind;
    FGirlSaviorExpeditionObjectiveSnapshot Result;
    Result.bCompleted = IsObjectiveComplete();
    if (!Reconnaissance.ObjectiveId.IsNone())
    {
        Result.ObjectiveId = Reconnaissance.ObjectiveId;
        Result.Kind = EKind::SurveyLandmarks;
        Result.CurrentCount = SurveyedLandmarkCount;
        Result.TargetCount = 2;
    }
    else if (!ResourceGathering.ObjectiveId.IsNone())
    {
        Result.ObjectiveId = ResourceGathering.ObjectiveId;
        Result.Kind = EKind::OpenMarkedCaches;
        Result.CurrentCount = GetResourceGatheringTargetCount();
        Result.TargetCount = 2;
    }
    else if (!HuntTargetInstanceId.IsNone())
    {
        Result.ObjectiveId = HuntTargetInstanceId;
        Result.Kind = EKind::MarkedEliteDefeat;
        Result.CurrentCount = Result.bCompleted ? 1 : 0;
        Result.TargetCount = 1;
    }
    else if (!RescueHeroineId.IsNone())
    {
        Result.ObjectiveId = RescueHeroineId;
        Result.Kind = EKind::HeroineRescue;
    }
    else if (bResourceReplay || bCombatClear)
    {
        Result.ObjectiveId = TEXT("ClearRequiredEnemies");
        Result.Kind = EKind::CombatClear;
        Result.CurrentCount = GetDefeatedRequiredEnemyCount();
        Result.TargetCount = GetRequiredEnemyCount();
    }
    else
    {
        Result.ObjectiveId = TEXT("FindWeapon");
        Result.Kind = EKind::WeaponPickup;
    }
    return Result;
}

bool AGirlSaviorExpeditionRoute::CaptureRouteCheckpoint(ETrigger Trigger,
    const FGirlSaviorRescueObjectiveReceipt* RescueReceipt, FGirlSaviorExpeditionCheckpoint& OutCheckpoint,
    FText& OutError, const FGirlSaviorRunLootSnapshot* StagedObjectiveLoot) const
{
    const auto* BoundLoot = Loot.Get();
    const bool bGathering = !ResourceGathering.ObjectiveId.IsNone();
    const bool bReconnaissance = !Reconnaissance.ObjectiveId.IsNone();
    const bool bStageFirstLandmark = bReconnaissance && Trigger == ETrigger::ReconnaissanceLandmarkActivated;
    const bool bStageSecondLandmark = bReconnaissance && Trigger == ETrigger::ObjectiveCompleted;
    const bool bStageRequest = !OutCheckpoint.Launch.PersonalRequestId.IsNone() && Trigger == ETrigger::PersonalRequestItemCollected;
    FGirlSaviorRunLootSnapshot ExpectedTrialLoot;
    const auto* TrialCache = FloorTrialReward.Get();
    const bool bStageTrapClaim = Trigger == ETrigger::SideChallengeUpdated && StagedObjectiveLoot && BoundLoot
        && TrialCache && PendingSideCheckpointRoom == TrialCache->RequiredRoomId && IsTrapTrialRewardAvailable()
        && BoundLoot->TryStageFloorTrialCacheClaim(TrialCache->CacheId, ExpectedTrialLoot)
        && FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&ExpectedTrialLoot, StagedObjectiveLoot, 0);
    const bool bStageGathering = bGathering && StagedObjectiveLoot && Trigger == ETrigger::ObjectiveCompleted;
    const bool bFreezingCharge = Trigger == ETrigger::InitialLaunch && RescuePhase == EGirlSaviorRescuePhase::Charging
        && Encounter.IsValid() && Encounter->IsPassageEncounter();
    const bool bStageEvacuation = RescueReceipt && RescuePhase == EGirlSaviorRescuePhase::AwaitingCommit
        && Trigger == ETrigger::ObjectiveCompleted;
    if (!CheckpointBindings || !BoundLoot || !BoundLoot->HasActiveRun() || bOutcomeFinalized
        || (Trigger == ETrigger::PersonalRequestItemCollected && (!bStageRequest || !StagedObjectiveLoot))
        || (StagedObjectiveLoot && ((!bStageGathering && !bStageSecondLandmark && !bStageRequest && !bStageTrapClaim)
            || StagedObjectiveLoot->RunId != CheckpointBindings->RunId || StagedObjectiveLoot->MissionId != MissionId
            || (bStageGathering && StagedObjectiveLoot->AppliedResourceGatheringObjectiveId != ResourceGathering.ObjectiveId)))
        || (Trigger == ETrigger::ReconnaissanceLandmarkActivated && (!bStageFirstLandmark || SurveyedLandmarkCount != 0))
        || (bStageSecondLandmark && (SurveyedLandmarkCount != 1 || !StagedObjectiveLoot))
        || (Trigger == ETrigger::BeforeRescueActivation && RescuePhase != EGirlSaviorRescuePhase::AwaitingActivation)
        || (!bStageEvacuation && !bFreezingCharge && (RescuePhase == EGirlSaviorRescuePhase::Charging || RescuePhase == EGirlSaviorRescuePhase::AwaitingCommit
            || (RescueReceipt != nullptr) != (RescuePhase == EGirlSaviorRescuePhase::Evacuated))))
    {
        OutError = LOCTEXT("CheckpointStateUnavailable", "Состояние маршрута ещё не готово к записи.");
        return false;
    }

    auto Candidate = OutCheckpoint;
    Candidate.Trigger = Trigger;
    Candidate.Objective = DescribeObjective();
    const auto& Binding = *CheckpointBindings;
    if (Trigger == ETrigger::SideChallengeUpdated)
    {
        const auto* Seam = Binding.Seams.FindByPredicate([this](const auto& Link)
            {
                if (FixedPuzzle && PendingSideCheckpointRoom == FixedPuzzle->RoomId
                    && Link.Entries[0].Identity.ConnectionId == FixedPuzzle->GateConnectionId) { return false; }
                return Link.Entries[0].Identity.RoomId == PendingSideCheckpointRoom
                    || Link.Entries[1].Identity.RoomId == PendingSideCheckpointRoom;
            });
        if (!Seam) { return false; }
        Candidate.Marker = Seam->Entries[Seam->Entries[0].Identity.RoomId == PendingSideCheckpointRoom ? 0 : 1].Identity;
    }
    else if (Trigger == ETrigger::FirstRoomEntry)
    {
        if (!GetPendingCheckpointEntry(Candidate.Marker))
        {
            OutError = LOCTEXT("CheckpointNoArrival", "Не найден вход в комнату для контрольной точки.");
            return false;
        }
    }
    else
    {
        const FName Key = bStageFirstLandmark ? Reconnaissance.FirstLandmarkId
            : bStageSecondLandmark ? Reconnaissance.SecondLandmarkId : LandmarkKey(Trigger);
        const auto* Landmark = Binding.Landmarks.Find(Key);
        if (!Landmark)
        {
            OutError = LOCTEXT("CheckpointNoLandmark", "Не найден маркер для контрольной точки.");
            return false;
        }
        if (bStageFirstLandmark || bStageSecondLandmark)
        {
            const auto* Pawn = Encounter.IsValid() ? Encounter->GetHero() : nullptr;
            const auto* Room = CheckpointRoomsInSpecOrder.FindByPredicate([Landmark](const auto& CandidateRoom)
                { return CandidateRoom.IsValid() && CandidateRoom->RoomId == Landmark->Identity.RoomId; });
            if (!Pawn || !Room || !MarkerHasLocalRetreat(*GetWorld(), *Pawn, *Room->Get(), Landmark->Transform))
            {
                OutError = LOCTEXT("ReconnaissanceRetreat", "Для каждого ориентира разведки нужна безопасная точка возврата.");
                return false;
            }
        }
        Candidate.Marker = Landmark->Identity;
    }

    Candidate.Route = Binding.Route;
    auto& Route = Candidate.Route;
    auto* SavedRoom = Route.Rooms.FindByPredicate([&](const auto& Room) { return Room.RoomId == Candidate.Marker.RoomId; });
    SavedRoom->bVisited = true;
    if (Trigger == ETrigger::InitialLaunch || Trigger == ETrigger::FirstRoomEntry || bStageRequest)
    {
        SavedRoom->bEntryCheckpointHandled = true;
    }
    if ((Trigger == ETrigger::ObjectiveCompleted || Trigger == ETrigger::BeforeRescueActivation || bStageFirstLandmark || bStageRequest)
        && Binding.PendingArrival)
    {
        const FName ArrivalRoom = Binding.PendingArrival->RoomId;
        auto* Arrival = Route.Rooms.FindByPredicate([ArrivalRoom](const auto& Room) { return Room.RoomId == ArrivalRoom; });
        Arrival->bEntryCheckpointHandled = true;
    }

    if (!RescueHeroineId.IsNone() && !bStageEvacuation && !IsObjectiveComplete())
    {
        Candidate.FrozenRescueChargeSeconds = RescueChargeSeconds;
        if (RescueChargeSeconds > 0.) Candidate.RecordVersion = FGirlSaviorExpeditionCheckpoint::VisitRecordVersion;
    }
    Candidate.Loot = StagedObjectiveLoot ? *StagedObjectiveLoot : BoundLoot->CaptureRunLoot();
    if (bReconnaissance)
    {
        Candidate.Reconnaissance = Reconnaissance;
        Candidate.ReconnaissanceFinalGateId = FixedReconnaissanceRoute.FinalGateConnectionId;
        if (bStageFirstLandmark || bStageSecondLandmark)
        {
            Candidate.Objective.CurrentCount = SurveyedLandmarkCount + 1;
            Candidate.Objective.bCompleted = bStageSecondLandmark;
        }
    }
    if (bGathering)
    {
        if (!ResourceGatheringFinalCache.IsValid()) { return false; }
        Candidate.ResourceGatheringEarlyTargetCacheId = ResourceGathering.EarlyTargetCacheId;
        Candidate.ResourceGatheringSharedTargetCacheId = ResourceGathering.SharedTargetCacheId;
        Candidate.ResourceGatheringFinalCacheId = ResourceGatheringFinalCache->CacheId;
        Candidate.ResourceGatheringFinalGateId = FixedResourceGatheringRoute.FinalGateConnectionId;
        if (bStageGathering)
        {
            Candidate.Objective.CurrentCount = Candidate.Objective.TargetCount;
            Candidate.Objective.bCompleted = true;
            if (const auto* Pawn = Encounter->GetHero())
            {
                const auto* Room = CheckpointRoomsInSpecOrder.FindByPredicate([&Candidate](const auto& Item)
                    { return Item.IsValid() && Item->RoomId == Candidate.Marker.RoomId; });
                if (!Room || !MarkerHasLocalRetreat(*GetWorld(), *Pawn, *Room->Get(),
                    Binding.Landmarks.FindChecked(ObjectiveKey).Transform))
                {
                    OutError = LOCTEXT("GatheringCheckpointRetreat", "Не найдено безопасное место для продолжения вылазки.");
                    return false;
                }
            }
        }
        if (Candidate.Objective.bCompleted)
        {
            Candidate.ResourceGatheringObjectiveAwards = ResourceGathering.ObjectiveAwards;
        }
    }
    if (bStageEvacuation)
    {
        if (BoundLoot->TryProjectRescueAwards(*RescueReceipt, Candidate.Loot) != EGirlSaviorRescueAwardResult::Applied)
        {
            OutError = LOCTEXT("CheckpointRescueAward", "Не удалось подготовить награду за эвакуацию.");
            return false;
        }
        Candidate.Objective.bCompleted = true;
    }
    if (RescueReceipt)
    {
        Candidate.RescueObjectiveAwards = RescueReceipt->Awards;
        if (!Candidate.MatchesRescueReceipt(*RescueReceipt))
        {
            OutError = LOCTEXT("CheckpointRescueReceipt", "Квитанция спасения не совпадает с текущей вылазкой.");
            return false;
        }
    }
    if (Trigger == ETrigger::ObjectiveCompleted && !Candidate.Objective.bCompleted)
    {
        OutError = LOCTEXT("CheckpointObjectiveIncomplete", "Основная цель вылазки ещё не выполнена.");
        return false;
    }
    Route.RescuePhase = (bStageEvacuation || RescuePhase == EGirlSaviorRescuePhase::Evacuated)
        ? EStoredRescuePhase::Evacuated : EStoredRescuePhase::Inactive;

    for (auto& Connection : Route.Connections)
    {
        const auto* Seam = Binding.Seams.FindByPredicate([&](const auto& Item)
            { return Item.Entries[0].Identity.ConnectionId == Connection.ConnectionId; });
        if (!Seam || (Connection.InsertKind == EGirlSaviorRoomInsert::Gate && !Seam->Door.IsValid()))
        {
            OutError = LOCTEXT("CheckpointDoorMissing", "Состояние прохода недоступно.");
            return false;
        }
        const auto* Door = Seam->Door.Get();
        Connection.bGateOpen = Door && (Door->IsOpen() || (bStageEvacuation && Door == RescueDoor.Get())
            || (bStageGathering && Door == ResourceGatheringFinalGate.Get())
            || (bStageSecondLandmark && Door == ReconnaissanceFinalGate.Get()));
    }
    for (const auto& Enemy : Binding.RequiredEnemies)
    {
        if (!GateIndexByRequiredEnemy.Contains(Enemy.Enemy))
        {
            Route.ConsumedSources.Add(Enemy.Identity);
        }
    }
    const auto CaptureTrap = [&](const auto* Trap)
    {
        if (!Trap) { return true; }
        const auto State = Trap->Capture();
        auto* Saved = Route.Runtime.SideContent.FindByPredicate([&State](const auto& Row)
            { return Row.RoomId == State.RoomId && Row.FamilyId == State.FamilyId; });
        if (!Saved) { return false; }
        *Saved = State;
        if (State.RewardCacheId.IsNone()) { return true; }
        const auto* Cache = Candidate.Loot.Caches.Find(State.RewardCacheId);
        return Cache && (Cache->bOpened == State.bRewardClaimed
            || (Cache->bOpened && bStageTrapClaim && Trap->TryStageRewardClaim(*Saved)));
    };
    if (!CaptureTrap(RuntimeFloor.Get()) || !CaptureTrap(RuntimeSlime.Get()) || !CaptureTrap(RuntimeSlipperyFloor.Get()) || !CaptureTrap(RuntimeDuckCurse.Get())
        || !CaptureTrap(RuntimeRollingBoulder.Get()))
    {
        return false;
    }
    if (Route.IsRuntimeGenerated() && (Route.Runtime.Puzzles.Num() + Route.Runtime.SideContent.Num()
        != int32(IsValid(FixedPuzzle)) + int32(IsValid(FixedSidePuzzle)) + SideChallenges.Num() + int32(RuntimeFloor.IsValid()) + int32(RuntimeSlime.IsValid())
            + int32(RuntimeSlipperyFloor.IsValid()) + int32(RuntimeDuckCurse.IsValid()) + int32(RuntimeRollingBoulder.IsValid())
        || SideChallenges.ContainsByPredicate([&](const auto& Row) { return !Row.Capture(Route, Candidate.Loot); })))
    {
        OutError = LOCTEXT("CheckpointPuzzleBindingChanged", "Сохранённая загадка не совпадает с маршрутом.");
        return false;
    }
    const auto CapturePuzzle = [&](const auto* Actor, const auto& Awards)
    {
        if (!Actor) { return true; }
        auto* Puzzle = Route.IsRuntimeGenerated() ? Route.Runtime.Puzzles.FindByPredicate(
            [Actor](const auto& Row) { return Row.PuzzleId == Actor->PuzzleId && Row.RoomId == Actor->RoomId; }) : &Route.Puzzle;
        if (!Puzzle) { return false; }
        const FName Family = Route.IsRuntimeGenerated() ? Puzzle->FamilyId : Binding.PuzzleFamily;
        const FName Variant = Route.IsRuntimeGenerated() ? Puzzle->VariantId : Binding.PuzzleVariant;
        auto PuzzleLoot = Candidate.Loot;
        if (bUsesRuntimePuzzleLoot)
        {
            PuzzleLoot.UnlockedPuzzleCacheId = Loot.IsValid() && Loot->IsPuzzleCacheUnlocked(Puzzle->CacheId)
                ? Puzzle->CacheId : NAME_None;
        }
        return Actor->TryCaptureCheckpoint(PuzzleLoot, Family, Variant, Awards, *Puzzle);
    };
    if (!CapturePuzzle(FixedPuzzle.Get(), FixedPuzzleAwards)
        || !CapturePuzzle(FixedSidePuzzle.Get(), bUsesRuntimePuzzleLoot ? RuntimeSidePuzzleAwards : FixedPuzzleAwards))
    {
        OutError = LOCTEXT("CheckpointPuzzleMissing", "Не удалось записать состояние загадки.");
        return false;
    }
    if (Route.IsRuntimeGenerated())
    {
        // Visit records also carry the already deposited stacks and temporarily unequipped effects.
        Candidate.RecordVersion = FMath::Max(Candidate.RecordVersion, FGirlSaviorExpeditionCheckpoint::RuntimeRouteRecordVersion);
        // Runtime puzzle records carry unlocks by cache identity.
        Candidate.Loot.UnlockedPuzzleCacheId = NAME_None;
        if (!GirlSavior::ExpeditionAssembly::HasValidRuntimeExpeditionCheckpointRoute(Candidate))
        {
            OutError = LOCTEXT("CheckpointRuntimeRouteChanged", "Не удалось записать состояние собранного маршрута.");
            return false;
        }
    }
    OutCheckpoint = MoveTemp(Candidate);
    OutError = FText::GetEmpty();
    return true;
}

bool AGirlSaviorExpeditionRoute::RestoreRouteCheckpoint(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
    const FGirlSaviorRunLootInit& LootInit, UGirlSaviorExpeditionLootComponent& InLoot,
    const FGirlSaviorRescueObjectiveReceipt* VerifiedRescue, const AGirlSaviorCharacter& Pawn, FTransform& OutSpawn, FText& OutError)
{
    OutError = LOCTEXT("CheckpointRouteChanged", "Сохранённые комнаты, цель или проходы не совпадают с маршрутом.");
    if (!CheckpointBindings || !Checkpoint.IsStructurallyValid() || Checkpoint.MissionId != MissionId
        || Checkpoint.RunId != LootInit.RunId || LootInit.MissionId != MissionId || Pawn.GetWorld() != GetWorld()
        || (VerifiedRescue && !Checkpoint.MatchesRescueReceipt(*VerifiedRescue)))
    {
        return false;
    }
    auto& Binding = *CheckpointBindings;
    const auto& SavedRoute = Checkpoint.Route;
    const auto& BoundRoute = Binding.Route;
    const bool bEvacuated = SavedRoute.RescuePhase == EStoredRescuePhase::Evacuated;
    const auto Objective = DescribeObjective();
    const bool bReconnaissance = Objective.Kind == EGirlSaviorExpeditionObjectiveKind::SurveyLandmarks;
    const FName LandmarkId = bReconnaissance && Checkpoint.Trigger == ETrigger::ReconnaissanceLandmarkActivated
        ? Reconnaissance.FirstLandmarkId : bReconnaissance && Checkpoint.Trigger == ETrigger::ObjectiveCompleted
        ? Reconnaissance.SecondLandmarkId : LandmarkKey(Checkpoint.Trigger);
    const auto* Marker = Checkpoint.Trigger == ETrigger::FirstRoomEntry || Checkpoint.Trigger == ETrigger::SideChallengeUpdated
        ? Binding.FindMarker(Checkpoint.Marker) : Binding.Landmarks.Find(LandmarkId);
    if (Checkpoint.Trigger == ETrigger::FirstRoomEntry && Binding.RoomsWithoutEntryCheckpoint.Contains(Checkpoint.Marker.RoomId))
    {
        return false;
    }
    if (bReconnaissance && (Checkpoint.Reconnaissance != Reconnaissance
        || Checkpoint.ReconnaissanceFinalGateId != FixedReconnaissanceRoute.FinalGateConnectionId))
    {
        return false;
    }
    if (Objective.Kind == EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches
        && (Checkpoint.ResourceGatheringEarlyTargetCacheId != ResourceGathering.EarlyTargetCacheId
            || Checkpoint.ResourceGatheringSharedTargetCacheId != ResourceGathering.SharedTargetCacheId
            || !ResourceGatheringFinalCache.IsValid() || Checkpoint.ResourceGatheringFinalCacheId != ResourceGatheringFinalCache->CacheId
            || Checkpoint.ResourceGatheringFinalGateId != FixedResourceGatheringRoute.FinalGateConnectionId
            || (Checkpoint.Objective.bCompleted && Checkpoint.ResourceGatheringObjectiveAwards != ResourceGathering.ObjectiveAwards)))
    {
        return false;
    }
    const auto* MarkerRoom = CheckpointRoomsInSpecOrder.FindByPredicate([&Checkpoint](const auto& Room)
        { return Room.IsValid() && Room->RoomId == Checkpoint.Marker.RoomId; });
    if (!Marker || !MarkerRoom || !SameMarker(Marker->Identity, Checkpoint.Marker) || Checkpoint.RunId != Binding.RunId
        || Checkpoint.DestinationMap != Binding.DestinationMap
        || Checkpoint.Objective.Kind != Objective.Kind || Checkpoint.Objective.ObjectiveId != Objective.ObjectiveId
        || Checkpoint.Objective.TargetCount != Objective.TargetCount || (bEvacuated != (VerifiedRescue != nullptr))
        || SavedRoute.BindingSignature != BoundRoute.BindingSignature || SavedRoute.Revision != BoundRoute.Revision
        || SavedRoute.Rooms.Num() != BoundRoute.Rooms.Num() || SavedRoute.Connections.Num() != BoundRoute.Connections.Num()
        || SavedRoute.Sources.Num() != BoundRoute.Sources.Num()
        || !SavedRoute.MatchesFrozenRuntimeRoute(BoundRoute)
        || !FGirlSaviorExpeditionCheckpointAssembly::StaticStruct()->CompareScriptStruct(&SavedRoute.Assembly, &BoundRoute.Assembly, 0)
        || !MarkerHasLocalRetreat(*GetWorld(), Pawn, *MarkerRoom->Get(), Marker->Transform))
    {
        return false;
    }

    for (int32 Index = 0; Index < SavedRoute.Rooms.Num(); ++Index)
    {
        auto Room = SavedRoute.Rooms[Index];
        const auto& Bound = BoundRoute.Rooms[Index];
        Room.bVisited = Bound.bVisited;
        Room.bEntryCheckpointHandled = Bound.bEntryCheckpointHandled;
        Room.bEntryCheckpointSuppressed = Bound.bEntryCheckpointSuppressed;
        if (!FGirlSaviorExpeditionCheckpointRoom::StaticStruct()->CompareScriptStruct(&Room, &Bound, 0)) { return false; }
    }
    for (int32 Index = 0; Index < SavedRoute.Sources.Num(); ++Index)
    {
        if (!SameSource(SavedRoute.Sources[Index], BoundRoute.Sources[Index])) { return false; }
    }

    TArray<int32> RemainingEnemies;
    RemainingEnemies.Init(0, ProgressionGates.Num());
    TMap<TWeakObjectPtr<const AGirlSaviorEnemyCharacter>, int32> RequiredEnemiesToDefeat;
    int32 DefeatedEnemyCount = 0;
    for (const auto& Enemy : Binding.RequiredEnemies)
    {
        if (SavedRoute.ConsumedSources.ContainsByPredicate([&](const auto& Source) { return SameSource(Enemy.Identity, Source); }))
        {
            ++DefeatedEnemyCount;
        }
        else
        {
            if (!Enemy.Enemy.IsValid()) { return false; }
            ++RemainingEnemies[Enemy.GateIndex];
            RequiredEnemiesToDefeat.Add(Enemy.Enemy, Enemy.GateIndex);
        }
    }
    if (DefeatedEnemyCount != SavedRoute.ConsumedSources.Num()) { return false; }
    if (Objective.Kind == EGirlSaviorExpeditionObjectiveKind::CombatClear
        && (Checkpoint.Objective.CurrentCount != RequiredEnemyCount - Algo::Accumulate(RemainingEnemies, 0)
            || Checkpoint.Objective.bCompleted != (Checkpoint.Objective.CurrentCount == RequiredEnemyCount)))
    {
        return false;
    }
    if (Objective.Kind == EGirlSaviorExpeditionObjectiveKind::WeaponPickup
        && Checkpoint.Objective.bCompleted != Checkpoint.Loot.Bag.IndividualFinds.ContainsByPredicate([this](const auto& Find)
            { return Find.FindKind == EGirlSaviorRunFindKind::Weapon && Find.SourceId == WeaponPickupSourceId; }))
    {
        return false;
    }

    bool bPuzzleGateOpen = false;
    TArray<TPair<TWeakObjectPtr<AGirlSaviorCombatDoor>, bool>> GateChanges;
    for (int32 Index = 0; Index < SavedRoute.Connections.Num(); ++Index)
    {
        auto Connection = SavedRoute.Connections[Index];
        const bool bOpen = Connection.bGateOpen;
        const auto& Bound = BoundRoute.Connections[Index];
        Connection.bGateOpen = Bound.bGateOpen;
        const auto* Seam = Binding.Seams.FindByPredicate([&](const auto& Item)
            { return Item.Entries[0].Identity.ConnectionId == Connection.ConnectionId; });
        if (!Seam || !FGirlSaviorExpeditionCheckpointConnection::StaticStruct()->CompareScriptStruct(&Connection, &Bound, 0))
        {
            return false;
        }
        if (Connection.InsertKind != EGirlSaviorRoomInsert::Gate) { continue; }
        auto* Door = Seam->Door.Get();
        if (!IsValid(Door) || (Door == RescueDoor.Get() && bOpen != bEvacuated)
            || ((Door == HuntGate.Get() || Door == ResourceGatheringFinalGate.Get() || Door == ReconnaissanceFinalGate.Get())
                && bOpen != Checkpoint.Objective.bCompleted)) { return false; }
        if (!bOpen)
        {
            const auto* Capsule = Pawn.GetCapsuleComponent();
            const FVector LocalPosition = Door->Bounds->GetComponentTransform().InverseTransformPositionNoScale(
                Marker->Transform.GetLocation());
            const double Radius = Capsule->GetScaledCapsuleRadius();
            const FVector Extent = Door->Bounds->GetScaledBoxExtent()
                + FVector(Radius, Radius, Capsule->GetScaledCapsuleHalfHeight());
            if (FBox(-Extent, Extent).IsInsideOrOn(LocalPosition)) { return false; }
        }
        const int32 GateIndex = ProgressionGates.IndexOfByPredicate([Door](const auto& Gate) { return Gate.Door.Get() == Door; });
        if (GateIndex != INDEX_NONE && bOpen != (RemainingEnemies[GateIndex] == 0)) { return false; }
        if (Connection.GatePurpose == EGirlSaviorExpeditionGatePurpose::Puzzle) { bPuzzleGateOpen = bOpen; }
        GateChanges.Emplace(Door, bOpen);
    }

    const auto FindSavedPuzzle = [&](const auto* Actor) -> const FGirlSaviorExpeditionCheckpointPuzzle*
    {
        if (!Actor) { return nullptr; }
        return SavedRoute.IsRuntimeGenerated() ? SavedRoute.Runtime.Puzzles.FindByPredicate(
            [Actor](const auto& Row) { return Row.PuzzleId == Actor->PuzzleId && Row.RoomId == Actor->RoomId; }) : &SavedRoute.Puzzle;
    };
    const auto* SavedBlocking = FindSavedPuzzle(FixedPuzzle.Get());
    const auto* SavedPlates = FindSavedPuzzle(FixedSidePuzzle.Get());
    const auto LiveLoot = Checkpoint.MakeLiveLootSnapshot();
    const auto CanRestorePuzzle = [&](const auto* Actor, const auto* Puzzle, const auto& Awards, bool bGateOpen)
    {
        if (!Actor) { return true; }
        if (!Puzzle) { return false; }
        const FName Family = SavedRoute.IsRuntimeGenerated() ? Puzzle->FamilyId : Binding.PuzzleFamily;
        const FName Variant = SavedRoute.IsRuntimeGenerated() ? Puzzle->VariantId : Binding.PuzzleVariant;
        auto PuzzleLoot = LiveLoot;
        if (bUsesRuntimePuzzleLoot) { PuzzleLoot.UnlockedPuzzleCacheId = Puzzle->bSolved ? Puzzle->CacheId : NAME_None; }
        return Actor->CanRestoreCheckpoint(*Puzzle, PuzzleLoot, Family, Variant, Awards, bGateOpen);
    };
    if (!CanRestorePuzzle(FixedPuzzle.Get(), SavedBlocking, FixedPuzzleAwards, bPuzzleGateOpen)
        || !CanRestorePuzzle(FixedSidePuzzle.Get(), SavedPlates, bUsesRuntimePuzzleLoot ? RuntimeSidePuzzleAwards : FixedPuzzleAwards, false)
        || (!FixedPuzzle && !FixedSidePuzzle && !SavedRoute.Puzzle.PuzzleId.IsNone()))
    {
        return false;
    }

    {
        TGuardValue<bool> ApplyGuard(bApplyingRouteCheckpoint, true);
        const auto RestoreTrap = [&](auto* Trap)
        {
            if (!Trap) { return true; }
            const auto State = Trap->Capture();
            const auto* Saved = SavedRoute.Runtime.SideContent.FindByPredicate([&State](const auto& Row)
                { return Row.RoomId == State.RoomId && Row.FamilyId == State.FamilyId; });
            return Saved && Trap->TryRestore(*Saved);
        };
        if (!RestoreTrap(RuntimeFloor.Get()) || !RestoreTrap(RuntimeSlime.Get()) || !RestoreTrap(RuntimeSlipperyFloor.Get()) || !RestoreTrap(RuntimeDuckCurse.Get())
        || !RestoreTrap(RuntimeRollingBoulder.Get()))
        {
            return false;
        }
        auto RestoredInit = LootInit;
        if (bUsesRuntimePuzzleLoot)
        {
            for (const auto* Puzzle : {SavedBlocking, SavedPlates})
            {
                if (Puzzle && Puzzle->bSolved) { RestoredInit.RestoredUnlockedPuzzleCacheIds.Add(Puzzle->CacheId); }
            }
        }
        RestoredInit.PreviouslyDepositedMaterials = Checkpoint.DepositedMaterials;
        auto RestoredChallenges = SideChallenges;
        for (auto& Row : RestoredChallenges)
        {
            if (!Row.Read(SavedRoute, RestoredInit)) { return false; }
        }
        if (!InLoot.TryRestoreRunLoot(RestoredInit, LiveLoot, OutError, VerifiedRescue)) { return false; }
        SideChallenges = MoveTemp(RestoredChallenges);
        for (auto& Row : SideChallenges) { Row.Refresh(); }
        GateIndexByRequiredEnemy = MoveTemp(RequiredEnemiesToDefeat);
        for (int32 Index = 0; Index < RemainingEnemies.Num(); ++Index) { ProgressionGates[Index].RemainingEnemies = RemainingEnemies[Index]; }
        if (HuntGate.IsValid()) { bHuntObjectiveComplete = Checkpoint.Objective.bCompleted; }
        if (bReconnaissance) { SurveyedLandmarkCount = Checkpoint.Objective.CurrentCount; }
        if (RescuePortal)
        {
            RescuePhase = bEvacuated ? EGirlSaviorRescuePhase::Evacuated
                : Checkpoint.FrozenRescueChargeSeconds > 0. ? EGirlSaviorRescuePhase::Charging
                : EGirlSaviorRescuePhase::AwaitingActivation;
            RescueChargeSeconds = bEvacuated ? RescueTargetSeconds : static_cast<float>(Checkpoint.FrozenRescueChargeSeconds);
            NextRescueSaveAttemptAt = 0.0;
            RescueFullFrame = 0;
            bRescueVisualHeroInChargeZone = false;
            bPresentedVerifiedRescue = bEvacuated;
            RescuePortal->SetRescueVisualState(RescuePhase, false);
        }
        Binding.Route.Rooms = SavedRoute.Rooms;
        for (const auto& Gate : GateChanges) { Gate.Key->RestoreOpenState(Gate.Value); }
        BindLoot(InLoot);
        if (FixedPuzzle) { FixedPuzzle->ApplyCheckpoint(*SavedBlocking); }
        if (FixedSidePuzzle) { FixedSidePuzzle->ApplyCheckpoint(*SavedPlates); }
        CancelExtractionRequest();
        InteractionStatus = FText::GetEmpty();
        PuzzleSolveStatus = FText::GetEmpty();
        PuzzleSolveStatusUntilSeconds = 0.0;
    }
    OutSpawn = Marker->Transform;
    ResetCheckpointArrival(OutSpawn.GetLocation());
    if (bReconnaissance) { ApplyReconnaissancePresentation(false); }
    else { RefreshNavigationCues(); }
    OutError = FText::GetEmpty();
    return true;
}

#undef LOCTEXT_NAMESPACE
