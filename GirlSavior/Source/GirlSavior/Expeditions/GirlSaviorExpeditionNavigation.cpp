#include "Expeditions/GirlSaviorExpeditionNavigation.h"

#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionNavigationCue.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"

namespace GirlSavior::ExpeditionNavigation
{
TSet<FGirlSaviorRoomOpeningRef> ResolveDirections(TConstArrayView<FPassage> OpenPassages,
    FName DestinationRoomId, FName ChoiceRoomId, const TSet<FName>& PreferredChoiceNeighbors)
{
    TSet<FGirlSaviorRoomOpeningRef> Directions;
    if (DestinationRoomId.IsNone())
    {
        return Directions;
    }
    if (ChoiceRoomId == DestinationRoomId)
    {
        ChoiceRoomId = NAME_None;
    }

    TMultiMap<FName, FName> IncomingRooms;
    for (const FPassage& Passage : OpenPassages)
    {
        IncomingRooms.Add(Passage.ToRoomId, Passage.From.RoomInstanceId);
    }
    const auto FindDistances = [&IncomingRooms](FName Goal, FName ExcludedRoom)
    {
        TMap<FName, int32> Distances;
        TArray<FName> Rooms{Goal};
        Distances.Add(Goal, 0);
        for (int32 Index = 0; Index < Rooms.Num(); ++Index)
        {
            const FName Room = Rooms[Index];
            const int32 NextDistance = Distances.FindChecked(Room) + 1;
            for (auto Incoming = IncomingRooms.CreateConstKeyIterator(Room); Incoming; ++Incoming)
            {
                const FName Previous = Incoming.Value();
                if (Previous != ExcludedRoom && !Distances.Contains(Previous))
                {
                    Distances.Add(Previous, NextDistance);
                    Rooms.Add(Previous);
                }
            }
        }
        return Distances;
    };

    // Both branches can leave the junction. Beyond it, signs follow a strictly decreasing distance
    // to the destination with the junction removed, so no return sign can direct back into the choice.
    const TMap<FName, int32> DirectDistances = FindDistances(DestinationRoomId, ChoiceRoomId);
    const bool bChoiceHasExit = !ChoiceRoomId.IsNone() && OpenPassages.ContainsByPredicate([&](const FPassage& Passage)
    {
        return Passage.From.RoomInstanceId == ChoiceRoomId && DirectDistances.Contains(Passage.ToRoomId);
    });
    const bool bHasPreferredExit = bChoiceHasExit && OpenPassages.ContainsByPredicate([&](const FPassage& Passage)
    {
        return Passage.From.RoomInstanceId == ChoiceRoomId && DirectDistances.Contains(Passage.ToRoomId)
            && PreferredChoiceNeighbors.Contains(Passage.ToRoomId);
    });
    const TMap<FName, int32> ChoiceDistances = bChoiceHasExit ? FindDistances(ChoiceRoomId, NAME_None) : TMap<FName, int32>{};
    for (const FPassage& Passage : OpenPassages)
    {
        const FName FromRoomId = Passage.From.RoomInstanceId;
        if (bChoiceHasExit && FromRoomId == ChoiceRoomId)
        {
            if (DirectDistances.Contains(Passage.ToRoomId) && (!bHasPreferredExit || PreferredChoiceNeighbors.Contains(Passage.ToRoomId)))
            {
                Directions.Add(Passage.From);
            }
            continue;
        }
        // Rooms on the other side of the junction use it as an intermediate destination.
        const auto& Distances = DirectDistances.Contains(FromRoomId) ? DirectDistances : ChoiceDistances;
        const int32* FromDistance = Distances.Find(FromRoomId);
        const int32* ToDistance = Distances.Find(Passage.ToRoomId);
        if (FromDistance && ToDistance && *ToDistance < *FromDistance)
        {
            Directions.Add(Passage.From);
        }
    }
    return Directions;
}

FTransform MakeCueTransform(const AGirlSaviorExpeditionRoomModule& Module, const FGirlSaviorRoomOpening& Opening,
    double GridStepCm, bool bAtJunction)
{
    const FVector Normals[] = {FVector::ForwardVector, FVector::RightVector,
        -FVector::ForwardVector, -FVector::RightVector};
    const FVector LocalOutward = Normals[static_cast<uint8>(Opening.Side)];
    const int32 RoomDepthSteps = LocalOutward.X != 0.0 ? Module.FootprintInGridSteps.X : Module.FootprintInGridSteps.Y;
    constexpr double InsetFromOpeningCm = 190.0;
    constexpr double MaxJunctionOffsetCm = 550.0;
    const double ApproachOffsetCm = RoomDepthSteps * GridStepCm * 0.5 - InsetFromOpeningCm;
    const FVector LocalFloor = LocalOutward * (bAtJunction ? FMath::Min(ApproachOffsetCm, MaxJunctionOffsetCm) : ApproachOffsetCm);
    const FTransform& ModuleTransform = Module.GetActorTransform();
    return FTransform(ModuleTransform.TransformVectorNoScale(LocalOutward).Rotation(), ModuleTransform.TransformPosition(LocalFloor));
}
}

void AGirlSaviorExpeditionRoute::ActivateNavigationCues()
{
    if (NavigationEarlyRoomId.IsNone() || !NavigationOpenings.IsEmpty())
    {
        return;
    }
    if (const auto& Gathering = FixedResourceGatheringRoute; IsValid(Gathering.Layout) && ResourceGatheringSharedCache.IsValid())
    {
        InitializeNavigationCues(*Gathering.Layout, NavigationEarlyRoomId, NavigationFinalRoomId,
            GeneratedRoomLayout ? GeneratedNavigationFork
                : FGirlSaviorNavigationJunction{Gathering.ForkRoomId, Gathering.QuietBranchRoomId, Gathering.RiskBranchRoomId},
            GeneratedRoomLayout ? GeneratedNavigationMerge
                : FGirlSaviorNavigationJunction{Gathering.MergeRoomId, Gathering.QuietBranchRoomId, Gathering.RiskBranchRoomId});
        return;
    }
    if (IsValid(FixedReconnaissanceRoute.Layout) && ReconnaissanceFinalGate.IsValid())
    {
        InitializeNavigationCues(*FixedReconnaissanceRoute.Layout, NavigationEarlyRoomId, NavigationFinalRoomId, {}, {});
        return;
    }
    const FGirlSaviorNavigationJunction AuthoredFork{FixedRescueRoute.ForkRoomId,
        FixedRescueRoute.QuietBranchRoomId, FixedRescueRoute.RiskBranchRoomId};
    const FGirlSaviorNavigationJunction AuthoredMerge{FixedRescueRoute.ApproachRoomId,
        FixedRescueRoute.QuietBranchRoomId, FixedRescueRoute.RiskBranchRoomId};
    InitializeNavigationCues(GeneratedRoomLayout ? *GeneratedRoomLayout : *FixedRescueRoute.Layout,
        NavigationEarlyRoomId, NavigationFinalRoomId,
        GeneratedRoomLayout ? GeneratedNavigationFork : AuthoredFork,
        GeneratedRoomLayout ? GeneratedNavigationMerge : AuthoredMerge);
}

void AGirlSaviorExpeditionRoute::InitializeNavigationCues(const AGirlSaviorRoomConnectionLayout& Layout, FName EarlyRoomId,
    FName FinalRoomId, const FGirlSaviorNavigationJunction& Fork, const FGirlSaviorNavigationJunction& Merge)
{
    NavigationEarlyRoomId = EarlyRoomId;
    NavigationFinalRoomId = FinalRoomId;
    NavigationForkRoomId = Fork.RoomId;
    NavigationMergeRoomId = Merge.RoomId;

    TMap<FName, const AGirlSaviorExpeditionRoomModule*> Modules;
    for (const AGirlSaviorExpeditionRoomModule* Module : Layout.Rooms)
    {
        Modules.Add(Module->RoomInstanceId, Module);
    }
    const auto AddOpening = [&](const FGirlSaviorRoomOpeningRef& From, const FGirlSaviorRoomOpeningRef& To)
    {
        const auto& FromModule = *Modules.FindChecked(From.RoomInstanceId);
        const auto& ToModule = *Modules.FindChecked(To.RoomInstanceId);
        const auto* FromOpening = FromModule.Openings.FindByPredicate([&From](const FGirlSaviorRoomOpening& Opening)
        {
            return Opening.OpeningId == From.OpeningId;
        });
        const auto* ToOpening = ToModule.Openings.FindByPredicate([&To](const FGirlSaviorRoomOpening& Opening)
        {
            return Opening.OpeningId == To.OpeningId;
        });
        if (!FromOpening || !ToOpening || !FromOpening->bAllowsExit || !ToOpening->bAllowsEntry)
        {
            return;
        }

        auto& Cue = NavigationOpenings.AddDefaulted_GetRef();
        Cue.Opening = From;
        Cue.FromRoom = FromModule.CombatRoom.Get();
        Cue.ToRoom = ToModule.CombatRoom.Get();
        const bool bAtJunction = From.RoomInstanceId == Fork.RoomId || From.RoomInstanceId == Merge.RoomId;
        Cue.Transform = GirlSavior::ExpeditionNavigation::MakeCueTransform(
            FromModule, *FromOpening, Layout.Standard->GridStepCm, bAtJunction);
        const FName ObjectiveRoomId = !NavigationWeaponRoomId.IsNone() ? NavigationWeaponRoomId
            : ReconnaissanceFinalGate.IsValid() ? FixedReconnaissanceRoute.SecondLandmarkRoomId
            : ResourceGatheringSharedCache.IsValid() ? FixedResourceGatheringRoute.SharedCacheRoomId
            : (RescueRoom.IsValid() ? RescueRoom->RoomId : NAME_None);
        Cue.bFromObjectiveToFinal = From.RoomInstanceId == ObjectiveRoomId && To.RoomInstanceId == NavigationFinalRoomId;
        const auto LinksJunction = [&](const FGirlSaviorNavigationJunction& Junction, FName BranchRoom)
        {
            return (From.RoomInstanceId == Junction.RoomId && To.RoomInstanceId == BranchRoom)
                || (To.RoomInstanceId == Junction.RoomId && From.RoomInstanceId == BranchRoom);
        };
        if (LinksJunction(Fork, Fork.RiskNeighborId) || LinksJunction(Merge, Merge.RiskNeighborId))
        {
            Cue.RiskBranch = true;
        }
        else if (LinksJunction(Fork, Fork.QuietNeighborId) || LinksJunction(Merge, Merge.QuietNeighborId))
        {
            Cue.RiskBranch = false;
        }
    };

    for (const FGirlSaviorRoomConnection& Connection : Layout.Connections)
    {
        AddOpening(Connection.First, Connection.Second);
        AddOpening(Connection.Second, Connection.First);
        if (auto* Door = Cast<AGirlSaviorCombatDoor>(Connection.InsertActor.Get()); Door && !NavigationDoors.Contains(Door))
        {
            NavigationDoors.Add(Door);
            Door->OnOpenChanged.AddUObject(this, &AGirlSaviorExpeditionRoute::RefreshNavigationCues);
        }
    }
    for (TActorIterator<AActor> Actor(GetWorld()); Actor; ++Actor)
    {
        if (Actor->GetLevel() == GetLevel() && Actor->ActorHasTag(TEXT("RescueNavigation.RiskCachePreview")))
        {
            NavigationRiskCachePreviews.Add(*Actor);
        }
    }

    const auto MakeDestinationCue = [&](const AGirlSaviorExpeditionInteractionPoint& Point, FName RoomId)
    {
        FVector Floor = Point.GetActorLocation() + Point.GetActorRightVector() * 140.0;
        Floor.Z = Modules.FindChecked(RoomId)->GetActorLocation().Z;
        FActorSpawnParameters Spawn;
        Spawn.Owner = this;
        UClass* CueClass = NavigationCueClass ? NavigationCueClass.Get() : AGirlSaviorExpeditionNavigationCue::StaticClass();
        return GetWorld()->SpawnActor<AGirlSaviorExpeditionNavigationCue>(CueClass, Floor, Point.GetActorRotation(), Spawn);
    };
    EarlyDestinationCue = MakeDestinationCue(*EarlyExtraction, EarlyRoomId);
    const FName RequestRoom = ResourceGathering.ObjectiveId.IsNone()
        ? (Merge.RoomId.IsNone() ? NavigationWeaponRoomId : Merge.RoomId) : FixedResourceGatheringRoute.MergeRoomId;
    if (IsValid(PersonalRequestPickup) && Modules.Contains(RequestRoom))
        PersonalRequestDestinationCue = MakeDestinationCue(*PersonalRequestPickup, RequestRoom);
    if (ResourceGatheringEarlyCache.IsValid() && ResourceGatheringSharedCache.IsValid())
    {
        EarlyCacheDestinationCue = MakeDestinationCue(*ResourceGatheringEarlyCache, EarlyRoomId);
        ObjectiveDestinationCue = MakeDestinationCue(*ResourceGatheringSharedCache, FixedResourceGatheringRoute.SharedCacheRoomId);
    }
    else if (!NavigationWeaponRoomId.IsNone() && !bResourceReplay && WeaponPickup)
    {
        ObjectiveDestinationCue = MakeDestinationCue(*WeaponPickup, NavigationWeaponRoomId);
    }
    else if (RescuePortal && RescueRoom.IsValid())
    {
        ObjectiveDestinationCue = MakeDestinationCue(*RescuePortal, RescueRoom->RoomId);
    }
    FinalDestinationCue = MakeDestinationCue(*FinalExtraction, FinalRoomId);
    if (const auto* MergeRoom = Modules.FindRef(Merge.RoomId))
    {
        FActorSpawnParameters Spawn;
        Spawn.Owner = this;
        UClass* CueClass = NavigationCueClass ? NavigationCueClass.Get() : AGirlSaviorExpeditionNavigationCue::StaticClass();
        MergeLandmarkCue = GetWorld()->SpawnActor<AGirlSaviorExpeditionNavigationCue>(CueClass,
            MergeRoom->GetActorLocation(), MergeRoom->GetActorRotation(), Spawn);
        if (MergeLandmarkCue.IsValid())
        {
            MergeLandmarkCue->SetCue(EGirlSaviorNavigationCueKind::MergeLandmark, true, true);
        }
    }
    RefreshNavigationCues();
}

void AGirlSaviorExpeditionRoute::RefreshNavigationCues()
{
    if (bApplyingRouteCheckpoint || NavigationOpenings.IsEmpty())
    {
        return;
    }
    using namespace GirlSavior::ExpeditionNavigation;
    TArray<FPassage> OpenPassages;
    for (const FNavigationOpeningCue& Opening : NavigationOpenings)
    {
        if (Opening.FromRoom.IsValid() && Opening.ToRoom.IsValid() && Opening.FromRoom->HasOpenLinkTo(*Opening.ToRoom))
        {
            OpenPassages.Add({Opening.Opening, Opening.ToRoom->RoomId});
        }
    }

    const bool bGathering = ResourceGatheringSharedCache.IsValid();
    const int32 GatheringTargetCount = bGathering ? GetResourceGatheringTargetCount() : 0;
    const bool bReconnaissance = ReconnaissanceFinalGate.IsValid();
    const bool bWeapon = !NavigationWeaponRoomId.IsNone();
    const bool bObjectiveComplete = IsObjectiveComplete();
    const auto* FinalDoor = bWeapon ? GeneratedObjectiveGate.Get() : bReconnaissance ? ReconnaissanceFinalGate.Get()
        : bGathering ? ResourceGatheringFinalGate.Get() : RescueDoor.Get();
    const bool bFinalGateOpen = IsValid(FinalDoor) && FinalDoor->IsOpen();
    FName ForwardRoomId;
    if (bObjectiveComplete && bFinalGateOpen)
    {
        ForwardRoomId = NavigationFinalRoomId;
    }
    else if (IsValid(FixedPuzzle) && !FixedPuzzle->IsSolved() && (bWeapon || (bGathering && GatheringTargetCount == 1)))
    {
        ForwardRoomId = FixedPuzzle->RoomId;
    }
    else if (bWeapon)
    {
        // Route only through open links. Until the encounter gate opens, point to its arena.
        if (bFinalGateOpen) { ForwardRoomId = NavigationWeaponRoomId; }
        else if (!ProgressionGates.IsEmpty() && ProgressionGates[0].CombatRoom.IsValid())
        {
            ForwardRoomId = ProgressionGates[0].CombatRoom->RoomId;
        }
    }
    else if (bGathering && GatheringTargetCount == 1)
    {
        ForwardRoomId = FixedResourceGatheringRoute.SharedCacheRoomId;
    }
    else if (!bObjectiveComplete && RescueRoom.IsValid())
    {
        ForwardRoomId = IsValid(FixedPuzzle) && !FixedPuzzle->IsSolved() ? FixedPuzzle->RoomId : RescueRoom->RoomId;
    }
    TSet<FName> VisitedReturnNeighbors;
    for (const auto& Passage : OpenPassages)
    {
        if (Passage.From.RoomInstanceId == NavigationMergeRoomId && WasCheckpointRoomVisited(Passage.ToRoomId))
        {
            VisitedReturnNeighbors.Add(Passage.ToRoomId);
        }
    }
    const auto EarlyDirections = ResolveDirections(OpenPassages, NavigationEarlyRoomId, NavigationMergeRoomId, VisitedReturnNeighbors);
    const auto ForwardDirections = ResolveDirections(OpenPassages, ForwardRoomId, NavigationForkRoomId);

    const auto ShowCue = [this](TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue>& Slot, const FTransform& Transform,
                             EGirlSaviorNavigationCueKind Kind, TOptional<bool> RiskBranch, bool bShowDestination, bool bAvailable)
    {
        if (!bShowDestination && !RiskBranch.IsSet())
        {
            if (auto* Actor = Slot.Get()) { Actor->SetActorHiddenInGame(true); }
            return;
        }
        if (!Slot.IsValid())
        {
            FActorSpawnParameters Spawn;
            Spawn.Owner = this;
            UClass* CueClass = NavigationCueClass ? NavigationCueClass.Get() : AGirlSaviorExpeditionNavigationCue::StaticClass();
            Slot = GetWorld()->SpawnActor<AGirlSaviorExpeditionNavigationCue>(CueClass, Transform, Spawn);
            if (!Slot.IsValid()) { return; }
            if (RiskBranch.IsSet()) { Slot->SetBranchMotif(RiskBranch.GetValue()); }
        }
        Slot->SetActorTransform(Transform);
        if (bShowDestination) { Slot->SetCue(Kind, bAvailable); }
        else { Slot->ShowBranchOnly(); }
    };
    const bool bMarkRing = IsValid(PersonalRequestPickup) && Loot.IsValid() && !Loot->HasPersonalRequestItem();
    const auto RingDirections = ResolveDirections(OpenPassages,
        bMarkRing ? FixedResourceGatheringRoute.MergeRoomId : NAME_None, NavigationForkRoomId);
    for (FNavigationOpeningCue& Opening : NavigationOpenings)
    {
        const bool bEarly = EarlyDirections.Contains(Opening.Opening);
        const bool bForward = ForwardDirections.Contains(Opening.Opening);
        const bool bLockedFinal = Opening.bFromObjectiveToFinal && (!bObjectiveComplete || !bFinalGateOpen);
        const bool bLockedPuzzle = IsValid(FixedPuzzle) && !FixedPuzzle->IsSolved() && Opening.ToRoom.IsValid()
            && Opening.Opening.RoomInstanceId == FixedPuzzle->RoomId
            && (GeneratedPuzzleGate ? Opening.FromRoom.IsValid() && !Opening.FromRoom->HasOpenLinkTo(*Opening.ToRoom)
                : Opening.ToRoom->RoomId == FixedRescueRoute.PostPuzzleApproachRoomId);
        const auto ForwardKind = bObjectiveComplete || bLockedFinal ? EGirlSaviorNavigationCueKind::FinalExit
            : bWeapon ? EGirlSaviorNavigationCueKind::WeaponFind
            : bGathering ? EGirlSaviorNavigationCueKind::MarkedCache : EGirlSaviorNavigationCueKind::Rescue;
        FTransform FirstTransform = Opening.Transform;
        FTransform SecondTransform = Opening.Transform;
        if (bEarly && bForward)
        {
            const FVector Sideways = Opening.Transform.GetUnitAxis(EAxis::Y) * 114.0;
            FirstTransform.AddToTranslation(Sideways);
            SecondTransform.AddToTranslation(-Sideways);
        }
        ShowCue(Opening.Cue, FirstTransform, bEarly ? EGirlSaviorNavigationCueKind::EarlyExit : ForwardKind,
            Opening.RiskBranch, bEarly || bForward || bLockedFinal || bLockedPuzzle, !bLockedFinal && !bLockedPuzzle);
        ShowCue(Opening.AdditionalCue, SecondTransform, ForwardKind, {}, bEarly && bForward, true);

        const bool bLeadsToRing = RingDirections.Contains(Opening.Opening);
        if (bLeadsToRing || Opening.PersonalRequestCue.IsValid())
        {
            constexpr double RingCueSideOffsetCm = 258.0;
            FTransform RingCueTransform = Opening.Transform;
            RingCueTransform.AddToTranslation(Opening.Transform.GetUnitAxis(EAxis::Y) * RingCueSideOffsetCm);
            ShowCue(Opening.PersonalRequestCue, RingCueTransform, EGirlSaviorNavigationCueKind::PersonalRequest,
                {}, bLeadsToRing, true);
        }
    }
    if (auto* Cue = PersonalRequestDestinationCue.Get())
    {
        if (bMarkRing) { Cue->SetCue(EGirlSaviorNavigationCueKind::PersonalRequest, true, true); }
        else { Cue->SetActorHiddenInGame(true); }
    }
    if (EarlyDestinationCue.IsValid()) { EarlyDestinationCue->SetCue(EGirlSaviorNavigationCueKind::EarlyExit, true, true); }
    if (EarlyCacheDestinationCue.IsValid())
    {
        if (GatheringTargetCount == 0) { EarlyCacheDestinationCue->SetCue(EGirlSaviorNavigationCueKind::MarkedCache, true, true); }
        else { EarlyCacheDestinationCue->SetActorHiddenInGame(true); }
    }
    if (ObjectiveDestinationCue.IsValid())
    {
        if (bObjectiveComplete) { ObjectiveDestinationCue->SetActorHiddenInGame(true); }
        else if (bWeapon) { ObjectiveDestinationCue->SetCue(EGirlSaviorNavigationCueKind::WeaponFind, bFinalGateOpen, true); }
        else if (bGathering) { ObjectiveDestinationCue->SetCue(EGirlSaviorNavigationCueKind::MarkedCache, GatheringTargetCount == 1, true); }
        else { ObjectiveDestinationCue->SetCue(EGirlSaviorNavigationCueKind::Rescue, true, true); }
    }
    if (FinalDestinationCue.IsValid())
    {
        FinalDestinationCue->SetCue(EGirlSaviorNavigationCueKind::FinalExit, bObjectiveComplete && bFinalGateOpen, true);
    }
    const bool bRiskCacheClaimed = Loot.IsValid() && Loot->IsCacheOpened(TEXT("Rescue.Liora.RiskCache"));
    for (const auto& Preview : NavigationRiskCachePreviews)
    {
        if (Preview.IsValid()) { Preview->SetActorHiddenInGame(bRiskCacheClaimed); }
    }
}

void AGirlSaviorExpeditionRoute::ClearNavigationCues()
{
    for (const auto& Door : NavigationDoors)
    {
        if (Door.IsValid()) { Door->OnOpenChanged.RemoveAll(this); }
    }
    NavigationDoors.Reset();
    NavigationRiskCachePreviews.Reset();
    const auto DestroyCue = [](TWeakObjectPtr<AGirlSaviorExpeditionNavigationCue>& Cue)
    {
        if (Cue.IsValid()) { Cue->Destroy(); }
        Cue.Reset();
    };
    for (auto& Opening : NavigationOpenings)
    {
        DestroyCue(Opening.Cue);
        DestroyCue(Opening.AdditionalCue);
        DestroyCue(Opening.PersonalRequestCue);
    }
    NavigationOpenings.Reset();
    DestroyCue(PersonalRequestDestinationCue);
    DestroyCue(EarlyDestinationCue);
    DestroyCue(EarlyCacheDestinationCue);
    DestroyCue(ObjectiveDestinationCue);
    DestroyCue(FinalDestinationCue);
    DestroyCue(MergeLandmarkCue);
}
