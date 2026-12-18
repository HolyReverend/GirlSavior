#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionFit.h"

#include "Math/RandomStream.h"

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
using EInsert = EGirlSaviorRoomInsert;
using EFailure = EGirlSaviorRuntimeExpeditionFailure;

struct FRoomEdge
{
    int32 ConnectionIndex;
    int32 NeighborIndex;
    int32 NeighborEdgeIndex;
    bool bFirstEndpoint;
};

struct FFitOpening
{
    const FGirlSaviorRoomOpening* Opening;
    FGirlSaviorRoomOpeningGeometry LocalGeometry;
};

struct FFitOption
{
    const FGirlSaviorRuntimeExpeditionModule* Module;
    int32 YawQuarterTurns;
    FIntPoint WorldFootprint;
    TArray<FFitOpening, TInlineAllocator<4>> OpeningsByEdge;
};

struct FPlacementFit
{
    FIntPoint Center = FIntPoint::ZeroValue;
    bool bResolvesCenter;
    bool bFootprintAvailable;
};

struct FFitRoom
{
    TArray<FRoomEdge, TInlineAllocator<4>> Edges;
    TArray<FFitOption> Options;
    TArray<int32, TInlineAllocator<4>> EdgesToPlacedNeighbors;
    TArray<FPlacementFit> TableOptionFits;
    TArray<int32> OrderedTableOptions;
    const FFitOption* Placement = nullptr;
    FIntPoint GridCenter = FIntPoint::ZeroValue;
    int64 MaxThresholdSeparation = 0;
};

struct FPendingLoop
{
    int32 FirstRoom;
    int32 FirstEdge;
    int32 SecondRoom;
    int32 SecondEdge;
    int64 MaxThresholdDistance;
};

class FRuntimeExpeditionFitter
{
public:
    FRuntimeExpeditionFitter(const FGirlSaviorRuntimeExpeditionRequest& InRequest,
        const FGirlSaviorRuntimeExpeditionContent& InContent, FGirlSaviorRuntimeExpeditionPlan& InPlan,
        FGirlSaviorRuntimeExpeditionDiagnostics& InDiagnostics)
        : Content(InContent), Plan(InPlan), Diagnostics(InDiagnostics), Random(InRequest.Assembly.Seed),
          PlacementLimit(FMath::Clamp(InRequest.MaximumPlacementsPerAttempt, 1, 256))
    {
    }

    bool TryFit();

private:
    bool Fail(EFailure Failure, FName SubjectId, const TCHAR* Reason);
    bool PrepareRooms();
    void BuildRoomOptions(int32 RoomIndex, const TArray<const FGirlSaviorRuntimeExpeditionModule*>& SortedModules);
    void AddOpeningAssignments(FFitRoom& Room, FFitOption& Option,
        TConstArrayView<FFitOpening> Openings, uint32 AssignedOpeningMask);
    void PreparePendingLoopChecks();
    FPlacementFit EvaluateFit(const FFitRoom& Room, const FFitOption& Option, int32 Depth) const;
    void PrepareTableCandidateOrder(FFitRoom& Room, int32 Depth);
    bool TryPlaceNextRoom(int32 Depth);
    bool TryResolveCenter(const FFitRoom& Room, const FFitOption& Option, FIntPoint& OutCenter) const;
    bool IsFootprintAvailable(FIntPoint Center, FIntPoint WorldFootprint, int32 Depth) const;
    bool CanClosePendingLoops(int32 Depth) const;
    void PublishPlacements();

    const FGirlSaviorRuntimeExpeditionContent& Content;
    FGirlSaviorRuntimeExpeditionPlan& Plan;
    FGirlSaviorRuntimeExpeditionDiagnostics& Diagnostics;
    FRandomStream Random;
    const int32 PlacementLimit;
    TArray<FFitRoom> Rooms;
    TArray<int32> PlacementOrder;
    TArray<TArray<FPendingLoop>> PendingLoopsByDepth;
    int32 DeepestExaminedDepth = INDEX_NONE;
    int32 ExaminedPlacements = 0;
};

bool FRuntimeExpeditionFitter::Fail(EFailure Failure, FName SubjectId, const TCHAR* Reason)
{
    Diagnostics.Failure = Failure;
    Diagnostics.SubjectId = SubjectId;
    Diagnostics.Reason = Reason;
    return false;
}

bool FRuntimeExpeditionFitter::PrepareRooms()
{
    Rooms.SetNum(Plan.Layout.Rooms.Num());
    if (Rooms.IsEmpty() || Rooms.Num() != Plan.RoomBindings.Num() || Plan.PrimaryPath.IsEmpty())
    {
        return Fail(EFailure::Graph, NAME_None, TEXT("Fitting requires room bindings and a primary route."));
    }

    TMap<FName, int32> IndexByRoomId;
    for (int32 Index = 0; Index < Rooms.Num(); ++Index)
    {
        IndexByRoomId.Add(Plan.RoomBindings[Index].RoomId, Index);
    }
    const int32* EntryIndex = IndexByRoomId.Find(Plan.PrimaryPath[0]);
    if (!EntryIndex || IndexByRoomId.Num() != Rooms.Num())
    {
        return Fail(EFailure::Graph, Plan.PrimaryPath[0], TEXT("Fitting requires unique room IDs and a bound entry."));
    }

    for (int32 Index = 0; Index < Plan.Layout.Connections.Num(); ++Index)
    {
        const auto& Connection = Plan.Layout.Connections[Index];
        const int32* FirstIndex = IndexByRoomId.Find(Connection.First.RoomInstanceId);
        const int32* SecondIndex = IndexByRoomId.Find(Connection.Second.RoomInstanceId);
        if (!FirstIndex || !SecondIndex || *FirstIndex == *SecondIndex)
        {
            return Fail(EFailure::Graph, Connection.ConnectionId, TEXT("Fitting requires two distinct bound endpoints."));
        }
        auto& FirstEdges = Rooms[*FirstIndex].Edges;
        auto& SecondEdges = Rooms[*SecondIndex].Edges;
        const int32 FirstEdgeIndex = FirstEdges.Num();
        const int32 SecondEdgeIndex = SecondEdges.Num();
        FirstEdges.Add({Index, *SecondIndex, SecondEdgeIndex, true});
        SecondEdges.Add({Index, *FirstIndex, FirstEdgeIndex, false});
    }

    TArray<bool> bQueued;
    bQueued.Init(false, Rooms.Num());
    PlacementOrder.Add(*EntryIndex);
    bQueued[*EntryIndex] = true;
    // Visit both legs before extending the full suffix so failure to close a loop backtracks locally.
    for (int32 Depth = 0; Depth < PlacementOrder.Num(); ++Depth)
    {
        for (const FRoomEdge& Edge : Rooms[PlacementOrder[Depth]].Edges)
        {
            if (!bQueued[Edge.NeighborIndex])
            {
                bQueued[Edge.NeighborIndex] = true;
                PlacementOrder.Add(Edge.NeighborIndex);
            }
        }
    }
    if (PlacementOrder.Num() != Rooms.Num())
    {
        return Fail(EFailure::Graph, NAME_None, TEXT("Fitting requires every room to connect to the entry."));
    }

    TArray<const FGirlSaviorRuntimeExpeditionModule*> SortedModules;
    for (const auto& Module : Content.Modules)
    {
        SortedModules.Add(&Module);
    }
    SortedModules.Sort([](const auto& First, const auto& Second)
    {
        if (First.SourceId != Second.SourceId)
        {
            return First.SourceId.LexicalLess(Second.SourceId);
        }
        if (First.Payload.TemplateId != Second.Payload.TemplateId)
        {
            return First.Payload.TemplateId.LexicalLess(Second.Payload.TemplateId);
        }
        if (First.Payload.VariantId != Second.Payload.VariantId)
        {
            return First.Payload.VariantId.LexicalLess(Second.Payload.VariantId);
        }
        return First.ModuleClass.ToString() < Second.ModuleClass.ToString();
    });

    bQueued.Init(false, Rooms.Num());
    for (const int32 RoomIndex : PlacementOrder)
    {
        BuildRoomOptions(RoomIndex, SortedModules);
        auto& Room = Rooms[RoomIndex];
        if (Room.Options.IsEmpty())
        {
            return Fail(EFailure::Placement, Plan.RoomBindings[RoomIndex].RoomId,
                TEXT("No eligible module can bind all requested inserts and cap its unused openings."));
        }
        for (int32 EdgeIndex = 0; EdgeIndex < Room.Edges.Num(); ++EdgeIndex)
        {
            if (bQueued[Room.Edges[EdgeIndex].NeighborIndex])
            {
                Room.EdgesToPlacedNeighbors.Add(EdgeIndex);
            }
        }
        bQueued[RoomIndex] = true;
    }
    PreparePendingLoopChecks();
    return true;
}

void FRuntimeExpeditionFitter::BuildRoomOptions(int32 RoomIndex,
    const TArray<const FGirlSaviorRuntimeExpeditionModule*>& SortedModules)
{
    auto& Room = Rooms[RoomIndex];
    const auto& RoomRow = Plan.Layout.Rooms[RoomIndex];
    const auto& Binding = Plan.RoomBindings[RoomIndex];
    for (const auto* Module : SortedModules)
    {
        if (Module->SourceId != Binding.SourceId || Module->Payload.RoleId != RoomRow.RoleId
            || Module->Payload.ObjectiveId != RoomRow.ObjectiveId || Module->Openings.Num() > 4
            || Module->Openings.Num() < Room.Edges.Num())
        {
            continue;
        }

        TArray<const FGirlSaviorRoomOpening*, TInlineAllocator<4>> SortedOpenings;
        for (const auto& Opening : Module->Openings)
        {
            SortedOpenings.Add(&Opening);
        }
        SortedOpenings.Sort([](const auto& First, const auto& Second) { return First.OpeningId.LexicalLess(Second.OpeningId); });
        for (int32 Yaw = 0; Yaw < 4; ++Yaw)
        {
            if (!Module->AllowedYawQuarterTurns.Contains(Yaw)
                || (!Module->EligibleYawQuarterTurns.IsEmpty() && !Module->EligibleYawQuarterTurns.Contains(Yaw)))
            {
                continue;
            }

            TArray<FFitOpening, TInlineAllocator<4>> Openings;
            for (const auto* Opening : SortedOpenings)
            {
                FGirlSaviorRoomOpeningGeometry Geometry;
                if (RoomConnection::TryResolveOpeningGeometry(Module->FootprintInGridSteps, FIntPoint::ZeroValue,
                    Yaw, *Opening, Content.ConnectionRules, Geometry))
                {
                    Openings.Add({Opening, Geometry});
                }
            }
            if (Openings.Num() == SortedOpenings.Num())
            {
                FFitOption Option{Module, Yaw, RoomConnection::RotateFootprint(Module->FootprintInGridSteps, Yaw), {}};
                AddOpeningAssignments(Room, Option, Openings, 0);
            }
        }
    }

    for (int32 Index = Room.Options.Num() - 1; Index > 0; --Index)
    {
        Room.Options.Swap(Index, Random.RandRange(0, Index));
    }

    // Equivalent rotations of one module have the same fit constraints. Retain the
    // first seeded choice so those rotations cannot consume multiple placements.
    TMap<const FGirlSaviorRuntimeExpeditionModule*, TSet<uint32>> SeenGeometryByModule;
    int32 UniqueCount = 0;
    for (int32 Index = 0; Index < Room.Options.Num(); ++Index)
    {
        FFitOption& Option = Room.Options[Index];
        const FIntPoint Footprint = Option.Module->FootprintInGridSteps;
        uint32 GeometryKey = Footprint.X == Footprint.Y ? 0u : static_cast<uint32>(Option.YawQuarterTurns % 2);
        for (const FFitOpening& Opening : Option.OpeningsByEdge)
        {
            const FIntPoint Normal = Opening.LocalGeometry.Normal;
            GeometryKey = (GeometryKey << 2) | static_cast<uint32>(Normal.X == 0 ? 2 + (Normal.Y > 0) : (Normal.X > 0));
        }
        bool bAlreadySeen = false;
        SeenGeometryByModule.FindOrAdd(Option.Module).Add(GeometryKey, &bAlreadySeen);
        if (!bAlreadySeen)
        {
            if (UniqueCount != Index)
            {
                Room.Options[UniqueCount] = MoveTemp(Option);
            }
            ++UniqueCount;
        }
    }
    Room.Options.SetNum(UniqueCount, EAllowShrinking::No);
}

void FRuntimeExpeditionFitter::AddOpeningAssignments(FFitRoom& Room, FFitOption& Option,
    TConstArrayView<FFitOpening> Openings, uint32 AssignedOpeningMask)
{
    const int32 EdgeIndex = Option.OpeningsByEdge.Num();
    if (EdgeIndex < Room.Edges.Num())
    {
        const auto& Link = Plan.Layout.Connections[Room.Edges[EdgeIndex].ConnectionIndex];
        const bool bEntryRoom = &Room == &Rooms[PlacementOrder[0]];
        const auto* ReservedNeighbors = Content.ReservedPassageDirections.Find(Link.First.RoomInstanceId);
        const auto* ReservedDirection = ReservedNeighbors ? ReservedNeighbors->Find(Link.Second.RoomInstanceId) : nullptr;
        const bool bFirstEndpoint = Room.Edges[EdgeIndex].bFirstEndpoint;
        for (int32 OpeningIndex = 0; OpeningIndex < Openings.Num(); ++OpeningIndex)
        {
            const uint32 Bit = 1u << OpeningIndex;
            const auto& Opening = Openings[OpeningIndex];
            if (!(AssignedOpeningMask & Bit)
                && RoomConnection::AllowsTwoWayPassage(*Opening.Opening, Link.InsertKind)
                && (!Content.bRequireEastEntryPassage || !bEntryRoom || Opening.LocalGeometry.Normal == FIntPoint(1, 0))
                && (!ReservedDirection || Opening.LocalGeometry.Normal == *ReservedDirection * (bFirstEndpoint ? 1 : -1))
                && (Link.GatePurpose != EGirlSaviorExpeditionGatePurpose::Puzzle
                    || Option.Module->RequiredPuzzleGateOpeningId.IsNone()
                    || Option.Module->RequiredPuzzleGateOpeningId == Opening.Opening->OpeningId))
            {
                Option.OpeningsByEdge.Add(Openings[OpeningIndex]);
                AddOpeningAssignments(Room, Option, Openings, AssignedOpeningMask | Bit);
                Option.OpeningsByEdge.Pop(EAllowShrinking::No);
            }
        }
        return;
    }

    for (int32 OpeningIndex = 0; OpeningIndex < Openings.Num(); ++OpeningIndex)
    {
        if (!(AssignedOpeningMask & (1u << OpeningIndex)) && !Openings[OpeningIndex].Opening->AllowedInserts.Contains(EInsert::Wall))
        {
            return;
        }
    }
    const auto MatchesOpeningSet = [&Option](const auto& Set)
    {
        return Set.OpeningIds.Num() == Option.OpeningsByEdge.Num()
            && !Option.OpeningsByEdge.ContainsByPredicate([&Set](const FFitOpening& Opening)
            {
                return !Set.OpeningIds.Contains(Opening.Opening->OpeningId);
            });
    };
    if (Option.Module->AllowedActiveOpeningSets.ContainsByPredicate(MatchesOpeningSet)
        && (Option.Module->EligibleActiveOpeningSets.IsEmpty()
            || Option.Module->EligibleActiveOpeningSets.ContainsByPredicate(MatchesOpeningSet)))
    {
        for (const FFitOpening& First : Option.OpeningsByEdge)
        {
            for (const FFitOpening& Second : Option.OpeningsByEdge)
            {
                const FIntPoint Offset = First.LocalGeometry.Threshold - Second.LocalGeometry.Threshold;
                Room.MaxThresholdSeparation = FMath::Max(Room.MaxThresholdSeparation,
                    static_cast<int64>(FMath::Abs(Offset.X)) + FMath::Abs(Offset.Y));
            }
        }
        Room.Options.Add(Option);
    }
}

void FRuntimeExpeditionFitter::PreparePendingLoopChecks()
{
    PendingLoopsByDepth.SetNum(Rooms.Num());
    TArray<bool> bPlaced;
    bPlaced.Init(false, Rooms.Num());
    TArray<int32> Frontier;
    TArray<int64> SpanByRoom;
    TArray<int32> Queue;
    Frontier.Reserve(Rooms.Num());
    SpanByRoom.Reserve(Rooms.Num());
    Queue.Reserve(Rooms.Num());
    for (int32 Depth = 0; Depth < Rooms.Num(); ++Depth)
    {
        bPlaced[PlacementOrder[Depth]] = true;
        Frontier.Reset();
        for (int32 Index = 0; Index <= Depth; ++Index)
        {
            const int32 PlacedIndex = PlacementOrder[Index];
            if (Rooms[PlacedIndex].Edges.ContainsByPredicate([&bPlaced](const FRoomEdge& Edge) { return !bPlaced[Edge.NeighborIndex]; }))
            {
                Frontier.Add(PlacedIndex);
            }
        }

        for (int32 FirstIndex = 0; FirstIndex < Frontier.Num(); ++FirstIndex)
        {
            const int32 FirstRoom = Frontier[FirstIndex];
            for (int32 FirstEdge = 0; FirstEdge < Rooms[FirstRoom].Edges.Num(); ++FirstEdge)
            {
                const int32 FirstPendingRoom = Rooms[FirstRoom].Edges[FirstEdge].NeighborIndex;
                if (bPlaced[FirstPendingRoom])
                {
                    continue;
                }

                // An unfinished path between two fixed thresholds can only cover as much
                // distance as the sum of the largest threshold spans of its pending rooms.
                SpanByRoom.Reset();
                SpanByRoom.Init(-1, Rooms.Num());
                SpanByRoom[FirstPendingRoom] = Rooms[FirstPendingRoom].MaxThresholdSeparation;
                Queue.Reset();
                Queue.Add(FirstPendingRoom);
                for (int32 Index = 0; Index < Queue.Num(); ++Index)
                {
                    const int32 PendingRoom = Queue[Index];
                    for (const FRoomEdge& Edge : Rooms[PendingRoom].Edges)
                    {
                        if (!bPlaced[Edge.NeighborIndex] && SpanByRoom[Edge.NeighborIndex] < 0)
                        {
                            SpanByRoom[Edge.NeighborIndex] = SpanByRoom[PendingRoom] + Rooms[Edge.NeighborIndex].MaxThresholdSeparation;
                            Queue.Add(Edge.NeighborIndex);
                        }
                    }
                }
                for (int32 SecondIndex = FirstIndex; SecondIndex < Frontier.Num(); ++SecondIndex)
                {
                    const int32 SecondRoom = Frontier[SecondIndex];
                    const int32 StartingEdge = FirstRoom == SecondRoom ? FirstEdge + 1 : 0;
                    for (int32 SecondEdge = StartingEdge; SecondEdge < Rooms[SecondRoom].Edges.Num(); ++SecondEdge)
                    {
                        const int64 MaxDistance = SpanByRoom[Rooms[SecondRoom].Edges[SecondEdge].NeighborIndex];
                        if (MaxDistance >= 0)
                        {
                            PendingLoopsByDepth[Depth].Add({FirstRoom, FirstEdge, SecondRoom, SecondEdge, MaxDistance});
                        }
                    }
                }
            }
        }
    }
}

bool FRuntimeExpeditionFitter::TryResolveCenter(const FFitRoom& Room, const FFitOption& Option, FIntPoint& OutCenter) const
{
    OutCenter = Content.EntryCenterInGridSteps;
    bool bHasCenter = false;
    for (const int32 EdgeIndex : Room.EdgesToPlacedNeighbors)
    {
        const FRoomEdge& Edge = Room.Edges[EdgeIndex];
        const FFitRoom& Neighbor = Rooms[Edge.NeighborIndex];
        const auto& FixedOpening = Neighbor.Placement->OpeningsByEdge[Edge.NeighborEdgeIndex].LocalGeometry;
        const auto& CandidateOpening = Option.OpeningsByEdge[EdgeIndex].LocalGeometry;
        if (FixedOpening.Normal != CandidateOpening.Normal * -1)
        {
            return false;
        }
        const FIntPoint Center = Neighbor.GridCenter + FixedOpening.Threshold - CandidateOpening.Threshold;
        if (bHasCenter && Center != OutCenter)
        {
            return false;
        }
        OutCenter = Center;
        bHasCenter = true;
    }
    return true;
}

bool FRuntimeExpeditionFitter::IsFootprintAvailable(FIntPoint Center, FIntPoint WorldFootprint, int32 Depth) const
{
    // Match the supported center range of the shared opening geometry helper.
    if (!RoomConnection::IsGridCenterSupported(Center))
    {
        return false;
    }
    const FIntPoint HalfFootprint(WorldFootprint.X / 2, WorldFootprint.Y / 2);
    const FIntPoint Lower = Center - HalfFootprint;
    const FIntPoint Upper = Center + HalfFootprint;
    if (Lower.X < Content.MinimumGridCorner.X || Lower.Y < Content.MinimumGridCorner.Y
        || Upper.X > Content.MaximumGridCorner.X || Upper.Y > Content.MaximumGridCorner.Y)
    {
        return false;
    }

    // A branch must not turn back through the occupied corridor or any Camp approach.
    if (Depth > 0 && Content.bRequireEastEntryPassage)
    {
        const auto& Start = Rooms[PlacementOrder[0]];
        const double Step = Content.ConnectionRules.GridStepCm;
        const int32 Plane = Start.GridCenter.X - Start.Placement->WorldFootprint.X / 2;
        const double West = (Lower.X - Plane) * Step;
        const double East = (Upper.X - Plane) * Step;
        const double South = (Lower.Y - Start.GridCenter.Y) * Step;
        const double North = (Upper.Y - Start.GridCenter.Y) * Step;
        const FBox2D Candidate(FVector2D(West,South), FVector2D(East,North));
        for (const FBox2D& Reserved : Content.CampReservationsCm)
            if (Candidate.Intersect(Reserved)) return false;
        if ((West < 0 && East > -6000 && South < 600 && North > -1045)
            || (West < -6000 && East > -10000 && South < 7200 && North > -7200)) return false;
    }

    for (int32 Index = 0; Index < Depth; ++Index)
    {
        const FFitRoom& Placed = Rooms[PlacementOrder[Index]];
        if (RoomConnection::FootprintsOverlap(Center, WorldFootprint, Placed.GridCenter, Placed.Placement->WorldFootprint))
        {
            return false;
        }
    }
    return true;
}

bool FRuntimeExpeditionFitter::CanClosePendingLoops(int32 Depth) const
{
    for (const auto& Loop : PendingLoopsByDepth[Depth])
    {
        const FFitRoom& First = Rooms[Loop.FirstRoom];
        const FFitRoom& Second = Rooms[Loop.SecondRoom];
        const FIntPoint FirstThreshold = First.GridCenter + First.Placement->OpeningsByEdge[Loop.FirstEdge].LocalGeometry.Threshold;
        const FIntPoint SecondThreshold = Second.GridCenter + Second.Placement->OpeningsByEdge[Loop.SecondEdge].LocalGeometry.Threshold;
        const int64 Distance = FMath::Abs(static_cast<int64>(FirstThreshold.X) - SecondThreshold.X)
            + FMath::Abs(static_cast<int64>(FirstThreshold.Y) - SecondThreshold.Y);
        if (Distance > Loop.MaxThresholdDistance)
        {
            return false;
        }
    }
    return true;
}

FPlacementFit FRuntimeExpeditionFitter::EvaluateFit(const FFitRoom& Room, const FFitOption& Option, int32 Depth) const
{
    FPlacementFit Fit;
    Fit.bResolvesCenter = TryResolveCenter(Room, Option, Fit.Center);
    Fit.bFootprintAvailable = Fit.bResolvesCenter && IsFootprintAvailable(Fit.Center, Option.WorldFootprint, Depth);
    return Fit;
}

void FRuntimeExpeditionFitter::PrepareTableCandidateOrder(FFitRoom& Room, int32 Depth)
{
    // Draw without replacement. A blocked first choice must not turn retries into
    // a uniform draw over rotations or give extra tickets to templates with more variants.
    struct FModuleDraw
    {
        FName TemplateId;
        double Priority;
        TArray<FName, TInlineAllocator<4>> Variants;
    };
    TArray<FModuleDraw, TInlineAllocator<8>> Draws;
    auto& Ordered = Room.OrderedTableOptions;
    const double Repeat = Plan.Layout.Request.Budget.GetTypeTuning().RepeatTemplateWeight;
    // The placed prefix is fixed for this call. Recompute the fits on reentry
    // after backtracking and retain the array capacity for the next visit.
    Room.TableOptionFits.SetNum(Room.Options.Num());
    Ordered.Reset(Room.Options.Num());
    for (int32 OptionIndex = 0; OptionIndex < Room.Options.Num(); ++OptionIndex)
    {
        const auto& Option = Room.Options[OptionIndex];
        auto& Fit = Room.TableOptionFits[OptionIndex];
        Fit = EvaluateFit(Room, Option, Depth);
        if (!Fit.bFootprintAvailable)
        {
            continue;
        }
        const auto& Payload = Option.Module->Payload;
        const FName TemplateId = Payload.TemplateId;
        auto* Draw = Draws.FindByPredicate([TemplateId](const auto& Entry) { return Entry.TemplateId == TemplateId; });
        if (!Draw)
        {
            bool bTemplatePlaced = false;
            for (int32 PlacedDepth = 0; PlacedDepth < Depth; ++PlacedDepth)
            {
                if (Rooms[PlacementOrder[PlacedDepth]].Placement->Module->Payload.TemplateId == TemplateId)
                {
                    bTemplatePlaced = true;
                    break;
                }
            }
            Draw = &Draws.AddDefaulted_GetRef();
            Draw->TemplateId = TemplateId;
            // Exponential races sample proportional to weight, including all later retries.
            Draw->Priority = -FMath::Loge(1.0 - Random.GetFraction()) / (bTemplatePlaced ? Repeat : 1.0);
        }
        Draw->Variants.AddUnique(Payload.VariantId);
    }
    Draws.StableSort([](const auto& A, const auto& B) { return A.Priority < B.Priority; });
    for (auto& Draw : Draws)
    {
        for (int32 Index = Draw.Variants.Num() - 1; Index > 0; --Index)
        {
            Draw.Variants.Swap(Index, Random.RandRange(0, Index));
        }
        for (FName Variant : Draw.Variants)
        {
            for (int32 OptionIndex = 0; OptionIndex < Room.Options.Num(); ++OptionIndex)
            {
                const auto& Payload = Room.Options[OptionIndex].Module->Payload;
                if (Payload.TemplateId == Draw.TemplateId && Payload.VariantId == Variant)
                {
                    // Keep blocked rotations in the order. The search budget counts
                    // them when their center resolves, even if the footprint is blocked.
                    Ordered.Add(OptionIndex);
                }
            }
        }
    }

    // When the approach already spans three links, try bends before extending it.
    // Keep straight modules available for fixed passages and loop closure.
    if (Room.Edges.Num() == 2 && Room.EdgesToPlacedNeighbors.Num() == 1 && Ordered.Num() > 1)
    {
        const int32 Entry = Room.EdgesToPlacedNeighbors[0];
        const auto Axis = Room.Options[Ordered[0]].OpeningsByEdge[Entry].LocalGeometry.Normal;
        const FFitRoom* Previous = &Rooms[Room.Edges[Entry].NeighborIndex];
        if (Previous->EdgesToPlacedNeighbors.Num() == 1)
        {
            const auto& Before = Rooms[Previous->Edges[Previous->EdgesToPlacedNeighbors[0]].NeighborIndex];
            const FName LastTemplate = Previous->Placement->Module->Payload.TemplateId;
            if (Before.Placement->Module->Payload.TemplateId == LastTemplate)
            {
                Ordered.StableSort([&Room, LastTemplate](int32 A, int32 B)
                {
                    return Room.Options[A].Module->Payload.TemplateId != LastTemplate
                        && Room.Options[B].Module->Payload.TemplateId == LastTemplate;
                });
            }
        }
        int32 Straight = 1;
        while (Straight < 3 && Previous->EdgesToPlacedNeighbors.Num() == 1)
        {
            const int32 Back = Previous->EdgesToPlacedNeighbors[0];
            if (Previous->Placement->OpeningsByEdge[Back].LocalGeometry.Normal != Axis)
            {
                break;
            }
            Previous = &Rooms[Previous->Edges[Back].NeighborIndex];
            ++Straight;
        }
        if (Straight == 3)
        {
            const FIntPoint StraightExitNormal = Axis * -1;
            Ordered.StableSort([&Room, Entry, StraightExitNormal](int32 A, int32 B)
            {
                return Room.Options[A].OpeningsByEdge[1 - Entry].LocalGeometry.Normal != StraightExitNormal
                    && Room.Options[B].OpeningsByEdge[1 - Entry].LocalGeometry.Normal == StraightExitNormal;
            });
        }
    }
}

bool FRuntimeExpeditionFitter::TryPlaceNextRoom(int32 Depth)
{
    if (Depth == PlacementOrder.Num())
    {
        return true;
    }

    auto& Room = Rooms[PlacementOrder[Depth]];
    const bool bTable = Plan.ProfileRevision >= 4;
    if (bTable)
    {
        PrepareTableCandidateOrder(Room, Depth);
    }

    const auto& Ordered = Room.OrderedTableOptions;
    const int32 CandidateCount = bTable ? Ordered.Num() : Room.Options.Num();
    for (int32 CandidateIndex = 0; CandidateIndex < CandidateCount; ++CandidateIndex)
    {
        if (ExaminedPlacements == PlacementLimit)
        {
            return false;
        }
        const int32 OptionIndex = bTable ? Ordered[CandidateIndex] : CandidateIndex;
        const auto& Option = Room.Options[OptionIndex];
        const auto Fit = bTable ? Room.TableOptionFits[OptionIndex] : EvaluateFit(Room, Option, Depth);
        if (!Fit.bResolvesCenter) { continue; }

        ++ExaminedPlacements;
        DeepestExaminedDepth = FMath::Max(DeepestExaminedDepth, Depth);
        if (!Fit.bFootprintAvailable) { continue; }

        Room.Placement = &Option;
        Room.GridCenter = Fit.Center;
        if (CanClosePendingLoops(Depth) && TryPlaceNextRoom(Depth + 1))
        {
            return true;
        }
        Room.Placement = nullptr;
    }
    return false;
}

void FRuntimeExpeditionFitter::PublishPlacements()
{
    Plan.Layout.WallCaps.Reset();
    for (int32 RoomIndex = 0; RoomIndex < Rooms.Num(); ++RoomIndex)
    {
        const auto& Room = Rooms[RoomIndex];
        const auto& Option = *Room.Placement;
        auto& RoomRow = Plan.Layout.Rooms[RoomIndex];
        auto& Binding = Plan.RoomBindings[RoomIndex];
        FGirlSaviorResolvedExpeditionRoom Resolved = Option.Module->Payload;
        Resolved.SlotId = RoomRow.SlotId;
        Resolved.bRiskBranch = RoomRow.bRiskBranch;
        Resolved.GridCenter = Room.GridCenter;
        Resolved.YawQuarterTurns = Option.YawQuarterTurns;
        Resolved.ActiveOpeningIds.Reset();
        for (int32 EdgeIndex = 0; EdgeIndex < Room.Edges.Num(); ++EdgeIndex)
        {
            const FName OpeningId = Option.OpeningsByEdge[EdgeIndex].Opening->OpeningId;
            auto& Connection = Plan.Layout.Connections[Room.Edges[EdgeIndex].ConnectionIndex];
            auto& Endpoint = Connection.First.RoomInstanceId == Binding.RoomId ? Connection.First : Connection.Second;
            Endpoint.OpeningId = OpeningId;
            Resolved.ActiveOpeningIds.Add(OpeningId);
        }
        Resolved.ActiveOpeningIds.Sort(FNameLexicalLess());
        for (const auto& Opening : Option.Module->Openings)
        {
            if (!Resolved.ActiveOpeningIds.Contains(Opening.OpeningId))
            {
                Plan.Layout.WallCaps.Add({Binding.RoomId, Opening.OpeningId});
            }
        }
        RoomRow = MoveTemp(Resolved);
        Binding.ModuleClass = Option.Module->ModuleClass;
    }
    Plan.Layout.WallCaps.Sort([](const auto& First, const auto& Second)
    {
        return First.RoomInstanceId == Second.RoomInstanceId
            ? First.OpeningId.LexicalLess(Second.OpeningId) : First.RoomInstanceId.LexicalLess(Second.RoomInstanceId);
    });
}

bool FRuntimeExpeditionFitter::TryFit()
{
    if (!PrepareRooms())
    {
        return false;
    }
    const bool bFitted = TryPlaceNextRoom(0);
    Diagnostics.ExaminedPlacements = ExaminedPlacements;
    if (bFitted)
    {
        PublishPlacements();
        return true;
    }
    const FName DeepestRoomId = DeepestExaminedDepth != INDEX_NONE
        ? Plan.RoomBindings[PlacementOrder[DeepestExaminedDepth]].RoomId : NAME_None;
    if (ExaminedPlacements == PlacementLimit)
    {
        return Fail(EFailure::PlacementLimit, DeepestRoomId, TEXT("The attempt reached its limit on examined placements."));
    }
    return Fail(EFailure::Placement, DeepestRoomId, TEXT("No placement joins the fixed thresholds inside the shell without overlap."));
}
}

bool TryFitRuntimeExpeditionPlan(const FGirlSaviorRuntimeExpeditionRequest& Request,
    const FGirlSaviorRuntimeExpeditionContent& Content, FGirlSaviorRuntimeExpeditionPlan& InOutPlan,
    FGirlSaviorRuntimeExpeditionDiagnostics& OutDiagnostics)
{
    return FRuntimeExpeditionFitter(Request, Content, InOutPlan, OutDiagnostics).TryFit();
}
}
