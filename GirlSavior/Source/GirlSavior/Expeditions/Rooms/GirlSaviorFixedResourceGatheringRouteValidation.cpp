#include "Expeditions/Rooms/GirlSaviorFixedResourceGatheringRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"

#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"

#define LOCTEXT_NAMESPACE "GirlSaviorFixedResourceGatheringRoute"

namespace
{
using FRoomGraph = TMap<FName, TArray<FName>>;

bool FollowCorridor(const FRoomGraph& Graph, FName Previous, FName Current, FName Destination, TSet<FName>& Visited)
{
    while (Current != Destination)
    {
        const auto* Neighbors = Graph.Find(Current);
        if (!Neighbors || Visited.Contains(Current))
        {
            return false;
        }
        Visited.Add(Current);
        const FName* Next = Neighbors->FindByPredicate([Previous](FName Neighbor) { return Neighbor != Previous; });
        if (!Next)
        {
            return false;
        }
        Previous = Current;
        Current = *Next;
    }
    return true;
}

bool ValidateGraph(const FRoomGraph& Graph, const FGirlSaviorFixedResourceGatheringRouteBindings& Bindings)
{
    for (const auto& [RoomId, Neighbors] : Graph)
    {
        const bool bJunction = RoomId == Bindings.ForkRoomId || RoomId == Bindings.MergeRoomId;
        const bool bEndpoint = RoomId == Bindings.EntryRoomId || RoomId == Bindings.FinalRoomId;
        if (Neighbors.Num() != (bJunction ? 3 : (bEndpoint ? 1 : 2)))
        {
            return false;
        }
    }
    const auto& EntryNeighbors = Graph.FindChecked(Bindings.EntryRoomId);
    TSet<FName> Visited{Bindings.EntryRoomId};
    if (!FollowCorridor(Graph, Bindings.EntryRoomId, EntryNeighbors[0], Bindings.ForkRoomId, Visited)
        || !Visited.Contains(Bindings.EarlyHubRoomId))
    {
        return false;
    }
    Visited.Add(Bindings.ForkRoomId);
    bool bSawQuietBranch = false;
    bool bSawRiskBranch = false;
    for (FName ForkNeighbor : Graph.FindChecked(Bindings.ForkRoomId))
    {
        if (Visited.Contains(ForkNeighbor))
        {
            continue;
        }
        TSet<FName> Branch{Bindings.ForkRoomId};
        if (!FollowCorridor(Graph, Bindings.ForkRoomId, ForkNeighbor, Bindings.MergeRoomId, Branch))
        {
            return false;
        }
        Branch.Remove(Bindings.ForkRoomId);
        const bool bQuiet = Branch.Contains(Bindings.QuietBranchRoomId);
        const bool bRisk = Branch.Contains(Bindings.RiskBranchRoomId);
        if (bQuiet == bRisk || Branch.Contains(Bindings.SharedCacheRoomId) || !Visited.Intersect(Branch).IsEmpty())
        {
            return false;
        }
        bSawQuietBranch |= bQuiet;
        bSawRiskBranch |= bRisk;
        Visited.Append(Branch);
    }
    const FName* AfterMerge = Graph.FindChecked(Bindings.MergeRoomId).FindByPredicate(
        [&Visited](FName RoomId) { return !Visited.Contains(RoomId); });
    Visited.Add(Bindings.MergeRoomId);
    return bSawQuietBranch && bSawRiskBranch && AfterMerge
        && FollowCorridor(Graph, Bindings.MergeRoomId, *AfterMerge, Bindings.FinalRoomId, Visited)
        && Visited.Contains(Bindings.SharedCacheRoomId) && Visited.Num() + 1 == Graph.Num();
}
}

bool TryResolveFixedResourceGatheringRoute(const FGirlSaviorExpeditionSpec& Spec,
    const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatEncounter& Encounter,
    FGirlSaviorResolvedFixedResourceGatheringRoute& OutRoute, FText& OutError,
    const FGirlSaviorRuntimeExpeditionPlan* Itinerary)
{
    OutRoute = {};
    if (Spec.Mode != EGirlSaviorExpeditionMode::ResourceGathering
        || Spec.RouteTopology != EGirlSaviorExpeditionRouteTopology::FixedTwoBranchResourceGathering)
    {
        OutError = LOCTEXT("WrongMissionMode", "Для маршрута сбора ресурсов нужна вылазка с двумя ветками.");
        return false;
    }
    if (!Spec.ValidateResourceGathering(OutError)
        || !GirlSavior::ExpeditionValidation::ValidateRoomRules(Spec.Mode, Spec.RouteTopology, Spec.Rooms, OutError))
    {
        return false;
    }
    const auto& Bindings = Route.FixedResourceGatheringRoute;
    const auto* Layout = Bindings.Layout.Get();
    TArray<FString> LayoutErrors;
    if (!IsValid(Layout) || Layout->GetLevel() != Route.GetLevel() || Route.GetLevel() != Encounter.GetLevel()
        || !ValidateRoomConnectionLayout(*Layout, LayoutErrors))
    {
        OutError = LayoutErrors.IsEmpty() ? LOCTEXT("MissingLayout", "Проверьте схему комнат для сбора ресурсов.")
            : FText::FromString(LayoutErrors[0]);
        return false;
    }
    TMap<FName, AGirlSaviorCombatRoom*> Rooms;
    TMap<FName, const AGirlSaviorExpeditionRoomModule*> ModulesById;
    for (const AGirlSaviorExpeditionRoomModule* Module : Layout->Rooms)
    {
        ModulesById.Add(Module->RoomInstanceId, Module);
        Rooms.Add(Module->RoomInstanceId, Module->CombatRoom.Get());
    }
    TSet<FName> TrustedRoomIds;
    for (const auto& Step : Spec.Rooms)
    {
        if ((Step.Rule == EGirlSaviorExpeditionRoomRule::RewardRoom) != (Step.RoomId == Bindings.FinalRoomId))
        {
            OutError = LOCTEXT("WrongRewardRoom", "Назначьте финальную комнату комнатой награды в заказе вылазки.");
            return false;
        }
        TrustedRoomIds.Add(Step.RoomId);
    }
    TSet<FName> EncounterRoomIds;
    for (const AGirlSaviorCombatRoom* Room : Encounter.Rooms)
    {
        if (!IsValid(Room) || !IsValid(Room->Volume) || Rooms.FindRef(Room->RoomId) != Room
            || !TrustedRoomIds.Contains(Room->RoomId) || EncounterRoomIds.Contains(Room->RoomId))
        {
            OutError = LOCTEXT("RoomMismatch", "Комнаты вылазки не совпадают со схемой маршрута.");
            return false;
        }
        EncounterRoomIds.Add(Room->RoomId);
    }
    const TSet<FName> LandmarkIds{Bindings.EntryRoomId, Bindings.EarlyHubRoomId, Bindings.ForkRoomId,
        Bindings.QuietBranchRoomId, Bindings.RiskBranchRoomId, Bindings.MergeRoomId, Bindings.SharedCacheRoomId,
        Bindings.FinalRoomId};
    if (LandmarkIds.Num() != 8 || EncounterRoomIds.Num() != Rooms.Num() || Rooms.Num() != Spec.Rooms.Num()
        || !LandmarkIds.Difference(EncounterRoomIds).IsEmpty())
    {
        OutError = LOCTEXT("LandmarkMismatch", "Назначьте отдельные комнаты всем ключевым точкам маршрута.");
        return false;
    }
    FRoomGraph Graph;
    for (FName RoomId : EncounterRoomIds)
    {
        Graph.Add(RoomId);
    }
    for (const auto& Connection : Layout->Connections)
    {
        const FName First = Connection.First.RoomInstanceId;
        const FName Second = Connection.Second.RoomInstanceId;
        Graph.FindChecked(First).Add(Second);
        Graph.FindChecked(Second).Add(First);
    }
    if (Itinerary)
    {
        for (const auto& Spur : Itinerary->Spurs)
        {
            if (Spur.RoomIds.IsEmpty() || !Graph.Contains(Spur.HostRoomId)) { return false; }
            FName Previous = Spur.HostRoomId;
            for (FName RoomId : Spur.RoomIds)
            {
                auto* Neighbors = Graph.Find(RoomId);
                if (!Neighbors || !Neighbors->Contains(Previous) || Neighbors->Num() != (RoomId == Spur.RoomIds.Last() ? 1 : 2))
                {
                    OutError = LOCTEXT("InvalidGatheringSpur", "Нарушена связь комнат бокового пути.");
                    return false;
                }
                Previous = RoomId;
            }
            Graph.FindChecked(Spur.HostRoomId).Remove(Spur.RoomIds[0]);
            for (FName RoomId : Spur.RoomIds)
            {
                Graph.Remove(RoomId);
            }
        }
    }
    const auto* RewardRoom = Spec.Rooms.FindByPredicate([](const auto& Step)
    {
        return Step.Rule == EGirlSaviorExpeditionRoomRule::RewardRoom;
    });
    if (!RewardRoom || RewardRoom->RoomId != Bindings.FinalRoomId || !ValidateGraph(Graph, Bindings))
    {
        OutError = LOCTEXT("InvalidBranches", "Обе ветки должны вести ко второму сундуку и обратно к досрочному выходу.");
        return false;
    }
    AGirlSaviorCombatDoor* FinalGate = nullptr;
    if (!GirlSavior::RoomConnection::TryResolveClosedRoomConnectionGate(*Layout, ModulesById, Bindings.FinalGateConnectionId,
        Bindings.SharedCacheRoomId, Bindings.FinalRoomId,
        Itinerary && Itinerary->PuzzleGateIds.Num() == 1 ? *Itinerary->PuzzleGateIds.CreateConstIterator() : NAME_None, FinalGate, OutError))
    {
        return false;
    }

    AGirlSaviorLootCache* EarlyCache = nullptr;
    AGirlSaviorLootCache* SharedCache = nullptr;
    AGirlSaviorLootCache* FinalCache = nullptr;
    TSet<FName> CacheIds;
    for (AGirlSaviorLootCache* Cache : Route.LootCaches)
    {
        if (!IsValid(Cache) || Cache->GetLevel() != Layout->GetLevel() || Cache->CacheId.IsNone()
            || CacheIds.Contains(Cache->CacheId))
        {
            OutError = LOCTEXT("InvalidCache", "Каждому сундуку нужен уникальный идентификатор.");
            return false;
        }
        CacheIds.Add(Cache->CacheId);
        if (Cache->CacheId == Spec.ResourceGathering.EarlyTargetCacheId)
        {
            EarlyCache = Cache;
        }
        else if (Cache->CacheId == Spec.ResourceGathering.SharedTargetCacheId)
        {
            SharedCache = Cache;
        }
        else if (Cache->bRequiresObjective && !FinalCache)
        {
            FinalCache = Cache;
        }
        else if (Cache->bRequiresObjective)
        {
            OutError = LOCTEXT("MultipleFinalCaches", "Только финальный сундук должен зависеть от завершения цели.");
            return false;
        }
    }
    if (!EarlyCache || !SharedCache || !FinalCache || EarlyCache->bRequiresObjective || SharedCache->bRequiresObjective
        || EarlyCache->RequiredRoomId != Bindings.EarlyHubRoomId || SharedCache->RequiredRoomId != Bindings.SharedCacheRoomId
        || FinalCache->RequiredRoomId != Bindings.FinalRoomId)
    {
        OutError = LOCTEXT("CacheRoles", "Проверьте комнаты и условия открытия двух отмеченных и финального сундуков.");
        return false;
    }
    OutRoute = {Rooms.FindChecked(Bindings.EntryRoomId), Rooms.FindChecked(Bindings.EarlyHubRoomId),
        Rooms.FindChecked(Bindings.SharedCacheRoomId), Rooms.FindChecked(Bindings.FinalRoomId),
        EarlyCache, SharedCache, FinalCache, FinalGate};
    OutError = FText::GetEmpty();
    return true;
}

#undef LOCTEXT_NAMESPACE
