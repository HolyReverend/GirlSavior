#include "Expeditions/Rooms/GirlSaviorFixedRescueRouteValidation.h"

#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"

namespace
{
using ERoomRule = EGirlSaviorExpeditionRoomRule;
using FRoomModulesById = TMap<FName, const AGirlSaviorExpeditionRoomModule*>;

bool FailFixedRoute(FText& OutError, FString Error)
{
    OutError = FText::FromString(MoveTemp(Error));
    return false;
}

bool TryMatchFixedRooms(const FGirlSaviorExpeditionSpec& Spec, const AGirlSaviorRoomConnectionLayout& Layout,
    const AGirlSaviorCombatEncounter& Encounter, FRoomModulesById& OutModulesById, FText& OutError)
{
    for (const AGirlSaviorExpeditionRoomModule* Module : Layout.Rooms)
    {
        OutModulesById.Add(Module->RoomInstanceId, Module);
    }

    TSet<FName> EncounterRoomIds;
    for (const AGirlSaviorCombatRoom* Room : Encounter.Rooms)
    {
        const FName RoomId = IsValid(Room) ? Room->RoomId : NAME_None;
        const AGirlSaviorExpeditionRoomModule* Module = OutModulesById.FindRef(RoomId);
        if (!IsValid(Room) || !Module || Module->CombatRoom != Room || !IsValid(Room->Volume)
            || EncounterRoomIds.Contains(RoomId))
        {
            return FailFixedRoute(OutError, FString::Printf(
                TEXT("FixedRouteRoom: encounter room %s needs one exact manifest actor with a valid room volume"),
                *RoomId.ToString()));
        }
        EncounterRoomIds.Add(RoomId);
    }
    TSet<FName> TrustedRoomIds;
    for (const FGirlSaviorExpeditionRoomStep& Step : Spec.Rooms)
    {
        if (!EncounterRoomIds.Contains(Step.RoomId) || TrustedRoomIds.Contains(Step.RoomId))
        {
            return FailFixedRoute(OutError, FString::Printf(
                TEXT("FixedRouteRoom: trusted room %s must appear once in the encounter and manifest"), *Step.RoomId.ToString()));
        }
        TrustedRoomIds.Add(Step.RoomId);
    }
    for (const AGirlSaviorExpeditionRoomModule* Module : Layout.Rooms)
    {
        if (!EncounterRoomIds.Contains(Module->RoomInstanceId))
        {
            return FailFixedRoute(OutError, FString::Printf(
                TEXT("FixedRouteRoom: manifest room %s is absent from the encounter"), *Module->RoomInstanceId.ToString()));
        }
        if (!TrustedRoomIds.Contains(Module->RoomInstanceId))
        {
            return FailFixedRoute(OutError, FString::Printf(
                TEXT("FixedRouteRoom: manifest room %s is absent from the trusted room rules"), *Module->RoomInstanceId.ToString()));
        }
    }
    return true;
}

bool ValidateFixedGraph(const AGirlSaviorRoomConnectionLayout& Layout, const AGirlSaviorCombatRoom& Entry,
    const AGirlSaviorCombatRoom& EarlyExit, const AGirlSaviorCombatRoom& Fork, const AGirlSaviorCombatRoom& QuietBranch,
    const AGirlSaviorCombatRoom& RiskBranch, const AGirlSaviorCombatRoom& Approach, const AGirlSaviorCombatRoom* PostPuzzleApproach,
    const AGirlSaviorCombatRoom* PuzzlePocket,
    const AGirlSaviorCombatRoom& Rescue, const AGirlSaviorCombatRoom& Final, FText& OutError)
{
    TSet<const AGirlSaviorCombatRoom*> UnvisitedPrefixRooms;
    for (const AGirlSaviorExpeditionRoomModule* Module : Layout.Rooms)
    {
        const AGirlSaviorCombatRoom* Room = Module->CombatRoom.Get();
        const bool bJunction = Room == &Fork || Room == &Approach || (PuzzlePocket && Room == &QuietBranch);
        const bool bEndpoint = Room == &Entry || Room == &Final || Room == PuzzlePocket;
        const int32 ExpectedDegree = bJunction ? 3 : (bEndpoint ? 1 : 2);
        TSet<const AGirlSaviorCombatRoom*> Neighbors;
        for (const FGirlSaviorRoomLink& Link : Room->Neighbors)
        {
            Neighbors.Add(Link.Room.Get());
        }
        if (Neighbors.Num() != ExpectedDegree || Neighbors.Num() != Room->Neighbors.Num())
        {
            return FailFixedRoute(OutError, FString::Printf(
                TEXT("FixedRouteGraph: room %s needs exactly %d distinct neighbors"), *Room->RoomId.ToString(), ExpectedDegree));
        }
        UnvisitedPrefixRooms.Add(Room);
    }

    TArray<TPair<const AGirlSaviorCombatRoom*, const AGirlSaviorCombatRoom*>> RequiredEdges = {
        {&Fork, &QuietBranch}, {&Fork, &RiskBranch}, {&QuietBranch, &Approach}, {&RiskBranch, &Approach},
        {&Approach, PostPuzzleApproach ? PostPuzzleApproach : &Rescue}, {&Rescue, &Final}
    };
    if (PostPuzzleApproach)
    {
        RequiredEdges.Emplace(PostPuzzleApproach, &Rescue);
        UnvisitedPrefixRooms.Remove(PostPuzzleApproach);
    }
    if (PuzzlePocket)
    {
        RequiredEdges.Emplace(&QuietBranch, PuzzlePocket);
        UnvisitedPrefixRooms.Remove(PuzzlePocket);
    }
    for (const auto& Edge : RequiredEdges)
    {
        if (!Edge.Key->IsAdjacentTo(*Edge.Value))
        {
            return FailFixedRoute(OutError, FString::Printf(TEXT("FixedRouteGraph: missing link %s to %s"),
                *Edge.Key->RoomId.ToString(), *Edge.Value->RoomId.ToString()));
        }
    }
    for (const AGirlSaviorCombatRoom* AfterFork : {&QuietBranch, &RiskBranch, &Approach, &Rescue, &Final})
    {
        UnvisitedPrefixRooms.Remove(AfterFork);
    }

    // The reciprocal links and fixed degrees leave one prefix into the fork, two separate ways
    // back from the arena, and only the arena link into the final room.
    const AGirlSaviorCombatRoom* Previous = nullptr;
    const AGirlSaviorCombatRoom* Current = &Entry;
    while (UnvisitedPrefixRooms.Remove(Current))
    {
        if (Current == &Fork)
        {
            if (UnvisitedPrefixRooms.Contains(&EarlyExit))
            {
                return FailFixedRoute(OutError, FString::Printf(
                    TEXT("FixedRouteGraph: the entry-to-fork path bypasses early exit %s"), *EarlyExit.RoomId.ToString()));
            }
            if (!UnvisitedPrefixRooms.IsEmpty())
            {
                return FailFixedRoute(OutError, FString::Printf(
                    TEXT("FixedRouteGraph: room %s is disconnected from the entry-to-fork path"),
                    *(*UnvisitedPrefixRooms.CreateConstIterator())->RoomId.ToString()));
            }
            return true;
        }
        const FGirlSaviorRoomLink* NextLink = Current->Neighbors.FindByPredicate([Previous](const FGirlSaviorRoomLink& Link)
        {
            return Link.Room != Previous;
        });
        if (!NextLink)
        {
            break;
        }
        Previous = Current;
        Current = NextLink->Room.Get();
    }
    return FailFixedRoute(OutError, FString::Printf(TEXT("FixedRouteGraph: path from %s to %s breaks at %s"),
        *Entry.RoomId.ToString(), *Fork.RoomId.ToString(), *Current->RoomId.ToString()));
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

bool TryResolveClosedGate(const AGirlSaviorRoomConnectionLayout& Layout, const FRoomModulesById& ModulesById,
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
            return FailFixedRoute(OutError, FString::Printf(TEXT("FixedRouteGate: retreat connection %s must be an open arch"),
                *Connection.ConnectionId.ToString()));
        }
    }
    if (!FinalConnection || FinalConnection->InsertKind != EGirlSaviorRoomInsert::Gate
        || !((FinalConnection->First.RoomInstanceId == FromId && FinalConnection->Second.RoomInstanceId == ToId)
            || (FinalConnection->First.RoomInstanceId == ToId && FinalConnection->Second.RoomInstanceId == FromId)))
    {
        return FailFixedRoute(OutError, FString::Printf(TEXT("FixedRouteGate: connection %s needs to be the gate between %s and %s"),
            *GateId.ToString(), *FromId.ToString(), *ToId.ToString()));
    }

    AGirlSaviorCombatDoor* Gate = Cast<AGirlSaviorCombatDoor>(FinalConnection->InsertActor.Get());
    if (!IsValid(Gate) || Gate->bStartsOpen || Gate->IsOpen())
    {
        return FailFixedRoute(OutError, FString::Printf(TEXT("FixedRouteGate: %s needs a door saved closed and currently closed"),
            *GateId.ToString()));
    }
    const UBoxComponent* Bounds = Gate->Bounds.Get();
    if (!IsValid(Bounds) || Bounds->GetOwner() != Gate || !Bounds->IsRegistered()
        || !Gate->GetActorEnableCollision() || !Bounds->IsQueryCollisionEnabled()
        || Bounds->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || Bounds->GetComponentTransform().ContainsNaN())
    {
        return FailFixedRoute(OutError, FString::Printf(TEXT("FixedRouteGate: %s needs an active blocker for pawns"), *GateId.ToString()));
    }

    const FVector ExtentCm = Bounds->GetScaledBoxExtent().GetAbs();
    if (ExtentCm.ContainsNaN() || ExtentCm.GetMin() <= 0.0
        || !GateBlockerFitsOpening(*Bounds, ExtentCm, *Layout.Standard, *ModulesById.FindChecked(FinalConnection->First.RoomInstanceId),
            FinalConnection->First.OpeningId)
        || !GateBlockerFitsOpening(*Bounds, ExtentCm, *Layout.Standard, *ModulesById.FindChecked(FinalConnection->Second.RoomInstanceId),
            FinalConnection->Second.OpeningId))
    {
        return FailFixedRoute(OutError, FString::Printf(
            TEXT("FixedRouteGate: %s blocker must cover the full authored aperture within the insert reserves"),
            *GateId.ToString()));
    }
    OutGate = Gate;
    return true;
}
}

bool TryResolveFixedRescueRoute(const FGirlSaviorExpeditionSpec& Spec, const FGirlSaviorFixedRescueRouteBindings& Bindings,
    const AGirlSaviorCombatEncounter& Encounter, FGirlSaviorResolvedFixedRescueRoute& OutRoute, FText& OutError)
{
    OutRoute = {};
    OutError = FText::GetEmpty();
    if (Spec.Mode != EGirlSaviorExpeditionMode::HeroineRescue
        || Spec.RouteTopology != EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue)
    {
        return FailFixedRoute(OutError, FString::Printf(
            TEXT("FixedRouteBinding: mission %s needs the fixed heroine rescue topology"), *Spec.MissionId.ToString()));
    }
    if (!GirlSavior::ExpeditionValidation::ValidateRoomRules(Spec.Mode, Spec.RouteTopology, Spec.Rooms, OutError))
    {
        return false;
    }
    const AGirlSaviorRoomConnectionLayout* Layout = Bindings.Layout.Get();
    if (!IsValid(Layout) || !Encounter.GetWorld() || Layout->GetWorld() != Encounter.GetWorld()
        || Layout->GetLevel() != Encounter.GetLevel())
    {
        return FailFixedRoute(OutError, FString::Printf(
            TEXT("FixedRouteBinding: layout %s must be in the encounter's world and level"), *GetNameSafe(Layout)));
    }
    TArray<FString> LayoutErrors;
    if (!ValidateRoomConnectionLayout(*Layout, LayoutErrors))
    {
        return FailFixedRoute(OutError, FString::Join(LayoutErrors, TEXT(" | ")));
    }
    FRoomModulesById ModulesById;
    if (!TryMatchFixedRooms(Spec, *Layout, Encounter, ModulesById, OutError))
    {
        return false;
    }

    const FGirlSaviorExpeditionRoomStep* Rescue = Spec.Rooms.FindByPredicate([](const FGirlSaviorExpeditionRoomStep& Step)
    {
        return Step.Rule == ERoomRule::EvacuateHeroine;
    });
    const FGirlSaviorExpeditionRoomStep* Final = Spec.Rooms.FindByPredicate([](const FGirlSaviorExpeditionRoomStep& Step)
    {
        return Step.Rule == ERoomRule::RewardRoom;
    });
    if (!Rescue || !Final)
    {
        return FailFixedRoute(OutError, FString::Printf(TEXT("FixedRouteBinding: mission %s needs an evacuation and a reward room"),
            *Spec.MissionId.ToString()));
    }

    const TPair<const TCHAR*, FName> PassThroughBindings[] = {
        {TEXT("EntryRoomId"), Bindings.EntryRoomId}, {TEXT("EarlyExitRoomId"), Bindings.EarlyExitRoomId},
        {TEXT("ForkRoomId"), Bindings.ForkRoomId}, {TEXT("QuietBranchRoomId"), Bindings.QuietBranchRoomId},
        {TEXT("RiskBranchRoomId"), Bindings.RiskBranchRoomId}, {TEXT("ApproachRoomId"), Bindings.ApproachRoomId}
    };
    TSet<FName> BoundRoomIds;
    for (const auto& Binding : PassThroughBindings)
    {
        const FGirlSaviorExpeditionRoomStep* Step = Spec.Rooms.FindByPredicate([&Binding](const FGirlSaviorExpeditionRoomStep& Candidate)
        {
            return Candidate.RoomId == Binding.Value;
        });
        if (!Step || Step->Rule != ERoomRule::PassThrough || BoundRoomIds.Contains(Binding.Value))
        {
            return FailFixedRoute(OutError, FString::Printf(TEXT("FixedRouteBinding: %s (%s) needs a distinct PassThrough room"),
                Binding.Key, *Binding.Value.ToString()));
        }
        BoundRoomIds.Add(Binding.Value);
    }

    const bool bHasSidePuzzle = Spec.FixedPlatesDefinition != nullptr;
    const bool bHasPuzzle = !Spec.FixedPuzzleId.IsNone() && !bHasSidePuzzle;
    const auto* PostPuzzleStep = Spec.Rooms.FindByPredicate([&Bindings](const FGirlSaviorExpeditionRoomStep& Step)
    {
        return Step.RoomId == Bindings.PostPuzzleApproachRoomId;
    });
    if (bHasPuzzle != !Bindings.PuzzleGateConnectionId.IsNone() || bHasPuzzle != !Bindings.PostPuzzleApproachRoomId.IsNone()
        || (bHasPuzzle && (Bindings.PuzzleGateConnectionId == Bindings.FinalGateConnectionId || !PostPuzzleStep
            || PostPuzzleStep->Rule != ERoomRule::PassThrough || BoundRoomIds.Contains(PostPuzzleStep->RoomId))))
    {
        return FailFixedRoute(OutError, TEXT("FixedRoutePuzzle: trusted puzzle requires its own gate and quiet approach"));
    }
    const auto* PocketStep = Spec.Rooms.FindByPredicate([&Bindings](const FGirlSaviorExpeditionRoomStep& Step)
    {
        return Step.RoomId == Bindings.PuzzlePocketRoomId;
    });
    if (bHasSidePuzzle != !Bindings.PuzzlePocketRoomId.IsNone() || (bHasSidePuzzle && (Spec.FixedPuzzleId.IsNone()
        || !PocketStep || PocketStep->Rule != ERoomRule::PassThrough || BoundRoomIds.Contains(PocketStep->RoomId))))
    {
        return FailFixedRoute(OutError, TEXT("FixedRoutePuzzle: side puzzle requires its own pocket on the quiet branch"));
    }

    const auto FindCombatRoom = [&ModulesById](FName RoomId) { return ModulesById.FindChecked(RoomId)->CombatRoom.Get(); };
    AGirlSaviorCombatRoom* EntryRoom = FindCombatRoom(Bindings.EntryRoomId);
    AGirlSaviorCombatRoom* EarlyRoom = FindCombatRoom(Bindings.EarlyExitRoomId);
    AGirlSaviorCombatRoom* RescueRoom = FindCombatRoom(Rescue->RoomId);
    AGirlSaviorCombatRoom* FinalRoom = FindCombatRoom(Final->RoomId);
    AGirlSaviorCombatRoom* Merge = FindCombatRoom(Bindings.ApproachRoomId);
    AGirlSaviorCombatRoom* PostPuzzleApproach = bHasPuzzle ? FindCombatRoom(Bindings.PostPuzzleApproachRoomId) : nullptr;
    AGirlSaviorCombatRoom* PuzzlePocket = bHasSidePuzzle ? FindCombatRoom(Bindings.PuzzlePocketRoomId) : nullptr;
    AGirlSaviorCombatDoor* FinalGate = nullptr;
    AGirlSaviorCombatDoor* PuzzleGate = nullptr;
    if (!ValidateFixedGraph(*Layout, *EntryRoom, *EarlyRoom, *FindCombatRoom(Bindings.ForkRoomId),
            *FindCombatRoom(Bindings.QuietBranchRoomId), *FindCombatRoom(Bindings.RiskBranchRoomId),
            *Merge, PostPuzzleApproach, PuzzlePocket, *RescueRoom, *FinalRoom, OutError)
        || !TryResolveClosedGate(*Layout, ModulesById, Bindings.FinalGateConnectionId, Rescue->RoomId, Final->RoomId,
            Bindings.PuzzleGateConnectionId, FinalGate, OutError)
        || (bHasPuzzle && !TryResolveClosedGate(*Layout, ModulesById, Bindings.PuzzleGateConnectionId, Merge->RoomId,
            PostPuzzleApproach->RoomId, Bindings.FinalGateConnectionId, PuzzleGate, OutError)))
    {
        return false;
    }

    OutRoute = {EntryRoom, EarlyRoom, RescueRoom, FinalRoom, FinalGate, PuzzleGate, bHasPuzzle ? Merge : nullptr, PuzzlePocket};
    return true;
}
