#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Puzzles/GirlSaviorExpeditionPuzzle.h"
#include "Expeditions/Puzzles/GirlSaviorThreeChestsPresentation.h"
#include "Expeditions/Puzzles/GirlSaviorShootingGallery.h"
#include "Expeditions/Puzzles/GirlSaviorMirrorBoard.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleRewards.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Expeditions/Traps/GirlSaviorDuckCurse.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/Puzzles/GirlSaviorPuzzleInteractionPoint.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlates.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDefinition.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDisplay.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/TriggerBox.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeCatalog.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorFixedRescueRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorFixedResourceGatheringRouteValidation.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.h"
#include "Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Progression/GirlSaviorExpeditionSettlementTypes.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

#define LOCTEXT_NAMESPACE "GirlSaviorExpeditionRoute"

namespace
{
FBox GetWorldBox(const UBoxComponent& Box)
{
    return Box.CalcBounds(Box.GetComponentTransform()).GetBox();
}

bool IsAuthoredPoint(const AGirlSaviorExpeditionInteractionPoint* Point, const UWorld* World,
    EGirlSaviorExpeditionInteractionKind Kind)
{
    return IsValid(Point) && Point->GetWorld() == World && Point->InteractionKind == Kind
        && IsValid(Point->InteractionVolume) && Point->InteractionVolume->GetWorld() == World
        && Point->InteractionVolume->IsQueryCollisionEnabled()
        && Point->InteractionVolume->GetScaledBoxExtent().GetMin() > 0.0;
}

bool ContainsZone(const AGirlSaviorCombatRoom& Room, const UBoxComponent& Zone)
{
    const FVector Extent = Zone.GetUnscaledBoxExtent();
    const FTransform& Transform = Zone.GetComponentTransform();
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const FVector LocalCorner((Corner & 1) ? Extent.X : -Extent.X,
            (Corner & 2) ? Extent.Y : -Extent.Y, (Corner & 4) ? Extent.Z : -Extent.Z);
        if (!Room.ContainsPoint(Transform.TransformPosition(LocalCorner)))
        {
            return false;
        }
    }
    return true;
}

bool ResolveReconnaissanceGate(const AGirlSaviorExpeditionRoute& Route,
    const TArray<AGirlSaviorCombatRoom*>& RoomsInSpecOrder, const TArray<AGirlSaviorCombatRoom*>& SideRooms,
    FName PuzzleGateId, AGirlSaviorCombatDoor*& OutGate, FText& OutError)
{
    const auto& Fixed = Route.FixedReconnaissanceRoute;
    const auto* Layout = Fixed.Layout.Get();
    TArray<FString> Errors;
    if (!IsValid(Layout) || Layout->GetLevel() != Route.GetLevel()
        || !ValidateRoomConnectionLayout(*Layout, Errors)
        || Layout->Rooms.Num() != RoomsInSpecOrder.Num() + SideRooms.Num() || Layout->Connections.Num() != Layout->Rooms.Num() - 1
        || RoomsInSpecOrder.Num() < 5
        || RoomsInSpecOrder[RoomsInSpecOrder.Num() - 2]->RoomId != Fixed.SecondLandmarkRoomId)
    {
        OutError = LOCTEXT("ReconnaissanceLayout", "Проверьте последовательность комнат и схему маршрута разведки.");
        return false;
    }
    TMap<FName, const AGirlSaviorExpeditionRoomModule*> ModulesById;
    for (const AGirlSaviorExpeditionRoomModule* Module : Layout->Rooms)
    {
        if (!RoomsInSpecOrder.Contains(Module->CombatRoom.Get()) && !SideRooms.Contains(Module->CombatRoom.Get()))
        {
            OutError = LOCTEXT("ReconnaissanceLayoutRoom", "Комнаты разведки не совпадают со схемой маршрута.");
            return false;
        }
        ModulesById.Add(Module->RoomInstanceId, Module);
    }
    return GirlSavior::RoomConnection::TryResolveClosedRoomConnectionGate(*Layout, ModulesById,
        Fixed.FinalGateConnectionId, Fixed.SecondLandmarkRoomId, RoomsInSpecOrder.Last()->RoomId, PuzzleGateId, OutGate, OutError);
}

bool MatchesHuntArenaBounds(const AGirlSaviorEnemyCharacter& Target, const AGirlSaviorCombatRoom& Arena)
{
    const auto* Bounds = Target.GetStonebreakerArenaAtAuthoredHome();
    if (!IsValid(Bounds) || !IsValid(Arena.Volume))
    {
        return false;
    }
    constexpr double BoundsToleranceCm = 1.0;
    return Bounds->GetComponentLocation().Equals(Arena.Volume->GetComponentLocation(), BoundsToleranceCm)
        && Bounds->GetComponentQuat().Equals(Arena.Volume->GetComponentQuat())
        && Bounds->GetScaledBoxExtent().Equals(Arena.Volume->GetScaledBoxExtent(), BoundsToleranceCm);
}

// An inter-room connector lies beyond one side face of each room, inside both faces' width and height.
FVector GetFacingRoomNormal(const UBoxComponent& Room, const FVector& Point)
{
    const FTransform& Transform = Room.GetComponentTransform();
    const FVector Local = Transform.InverseTransformPositionNoScale(Point);
    const FVector Extent = Room.GetScaledBoxExtent();
    const bool bOutsideX = FMath::Abs(Local.X) > Extent.X;
    const bool bOutsideY = FMath::Abs(Local.Y) > Extent.Y;
    if (bOutsideX == bOutsideY || FMath::Abs(Local.Z) > Extent.Z)
    {
        return FVector::ZeroVector;
    }
    return Transform.TransformVectorNoScale(bOutsideX ? FVector(FMath::Sign(Local.X), 0, 0)
        : FVector(0, FMath::Sign(Local.Y), 0));
}
}

bool GirlSavior::ExpeditionValidation::IsWeaponExitOnOpenApproach(TConstArrayView<AGirlSaviorCombatRoom*> Rooms, int32 FirstClosedLink,
    const AGirlSaviorCombatDoor& Gate, const FVector& Point)
{
    if (FirstClosedLink < 0 || FirstClosedLink + 1 >= Rooms.Num() || !IsValid(Gate.Bounds))
    {
        return false;
    }
    for (int32 Index = FirstClosedLink + 1; Index < Rooms.Num(); ++Index)
    {
        if (Rooms[Index]->ContainsPoint(Point))
        {
            return false;
        }
    }
    for (int32 Index = 0; Index <= FirstClosedLink; ++Index)
    {
        if (Rooms[Index]->ContainsPoint(Point))
        {
            return Index < FirstClosedLink || !Gate.Crosses(Rooms[Index]->Volume->GetComponentLocation(), Point);
        }
        const FVector Forward = GetFacingRoomNormal(*Rooms[Index]->Volume, Point);
        const FVector Backward = GetFacingRoomNormal(*Rooms[Index + 1]->Volume, Point);
        if (FVector::DotProduct(Forward, Backward) < -1.0 + UE_KINDA_SMALL_NUMBER)
        {
            if (Index < FirstClosedLink)
            {
                return true;
            }
            const FTransform& GateTransform = Gate.Bounds->GetComponentTransform();
            const FVector LocalForward = GateTransform.InverseTransformVectorNoScale(Forward);
            const double GateHalfDepth = FVector::BoxPushOut(LocalForward, Gate.Bounds->GetScaledBoxExtent());
            return FVector::DotProduct(Point - GateTransform.GetLocation(), Forward) < -GateHalfDepth;
        }
    }
    return false;
}

AGirlSaviorExpeditionRoute::AGirlSaviorExpeditionRoute()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RouteRoot")));
}

bool AGirlSaviorExpeditionRoute::SupportsGeneratedCatalog(const UGirlSaviorExpeditionAssemblyCatalog* Catalog) const
{
    return IsValid(Catalog) && GeneratedMission && GeneratedMission->LaunchPolicy.Generation == Catalog;
}

bool AGirlSaviorExpeditionRoute::BindRoute(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorExpeditionSpec& Spec,
    const FGirlSaviorWeaponRow* RewardRow, bool bInResourceReplay, FText& OutError,
    const FGirlSaviorExpeditionLayoutRecord* GeneratedRecord, const UGirlSaviorExpeditionAssemblyCatalog* AdmittedCatalog)
{
    const auto* GeneratedLayout = GeneratedRecord ? &GeneratedRecord->Layout : nullptr;
    const auto* Itinerary = GeneratedRecord ? GeneratedRecord->RuntimePlan.Get() : nullptr;
    using EPuzzleRole = EGirlSaviorExpeditionPuzzleRole;
    const auto* Blocking = GeneratedLayout ? GeneratedLayout->Puzzles.FindByPredicate(
        [](const auto& Row) { return Row.Role == EPuzzleRole::Blocking; }) : nullptr;
    const auto* Plates = GeneratedLayout ? GeneratedLayout->Puzzles.FindByPredicate(
        [](const auto& Row) { return Row.Role == EPuzzleRole::Side; }) : nullptr;
    const UWorld* World = GetWorld();
    const bool bInRescue = Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue;
    const bool bInFixedRescue = Spec.RouteTopology == EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue;
    const bool bInResourceGathering = Spec.Mode == EGirlSaviorExpeditionMode::ResourceGathering;
    const bool bGeneratedGathering = bInResourceGathering && GeneratedLayout;
    const bool bInReconnaissance = Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance;
    const bool bGeneratedReconnaissance = bInReconnaissance && GeneratedLayout;
    const bool bInCombatClear = Spec.Mode == EGirlSaviorExpeditionMode::CombatClear;
    const bool bInWeaponSearch = Spec.Mode == EGirlSaviorExpeditionMode::WeaponSearch;
    const bool bGeneratedWeaponSearch = bInWeaponSearch && GeneratedLayout;
    const bool bFiniteWeaponSearch = bGeneratedWeaponSearch && GeneratedRecord->RuntimePlan.IsValid()
        && SupportsGeneratedCatalog(AdmittedCatalog) && AdmittedCatalog->bUseFiniteEncounters;
    const bool bInHunt = Spec.Mode == EGirlSaviorExpeditionMode::Hunt;
    const bool bGeneratedHunt = bInHunt && GeneratedLayout;
    if (Encounter.IsValid() || InEncounter.GetWorld() != World
        || (!RuntimeCampfiresBySource.IsEmpty() && (!GeneratedRecord || !GeneratedRecord->RuntimePlan.IsValid()))
        || (InEncounter.bWavesEnabled && !bInRescue && !bInReconnaissance && !bGeneratedGathering && !bGeneratedHunt
            && !bFiniteWeaponSearch)
        || (!bInCombatClear && !bInWeaponSearch && !bInRescue && !bInHunt && !bInResourceGathering && !bInReconnaissance)
        || MissionId.IsNone() || Spec.MissionId != MissionId
        || (bInWeaponSearch && (Spec.RewardWeaponId.IsNone() || !RewardRow || RewardRow->DisplayName.IsEmptyOrWhitespace()))
        || (!bInWeaponSearch && (!Spec.RewardWeaponId.IsNone() || WeaponPickup || bInResourceReplay))
        || (bInHunt && (!IsValid(MarkedHuntTarget) || MarkedHuntTarget->GetWorld() != World
            || RescuePortal || ActiveRescueWaveProfile || Campfire || !IsValid(UpgradeCatalog)))
        || (!bInHunt && MarkedHuntTarget)
        || ((bInResourceGathering || bInReconnaissance)
            && (RescuePortal || ActiveRescueWaveProfile || Campfire
                || (GeneratedMission
                    && !bGeneratedGathering && !bGeneratedReconnaissance)))
        || (GeneratedLayout && (bool(Blocking) != IsValid(GeneratedPuzzleGate)
            || (Blocking && GeneratedPuzzleGate == GeneratedObjectiveGate)))
        || (!bInReconnaissance && (FixedReconnaissanceRoute.Layout || FixedReconnaissanceRoute.FirstLandmark
            || FixedReconnaissanceRoute.SecondLandmark))
        || (GeneratedLayout && !bGeneratedGathering && !bGeneratedWeaponSearch && !bGeneratedHunt && !bGeneratedReconnaissance
            && (!bInFixedRescue || !bInRescue))
        || (bGeneratedReconnaissance && (!GeneratedRoomLayout || !GeneratedObjectiveGate
            || FixedReconnaissanceRoute.Layout != GeneratedRoomLayout || !InEncounter.bWavesEnabled
            || GeneratedLayout->Request.Budget.Profile != EGirlSaviorExpeditionSelectionProfile::Reconnaissance
            || GeneratedLayout->Request.ObjectiveId != Spec.Reconnaissance.ObjectiveId))
        || (bGeneratedHunt && (!GeneratedRoomLayout || !GeneratedObjectiveGate
            || !InEncounter.bWavesEnabled || GeneratedLayout->Request.Budget.Profile != EGirlSaviorExpeditionSelectionProfile::Hunt
            || GeneratedLayout->Request.ObjectiveId != Spec.Hunt.TargetInstanceId))
        || (bGeneratedWeaponSearch && (!GeneratedRoomLayout || !GeneratedObjectiveGate
            || GeneratedLayout->Request.ObjectiveId != Spec.RewardWeaponId))
        || (bGeneratedGathering && (!GeneratedRoomLayout || !GeneratedObjectiveGate
            || FixedResourceGatheringRoute.Layout != GeneratedRoomLayout))
        || (bInRescue && (Spec.RescuedHeroineId.IsNone() || !FMath::IsFinite(Spec.RescueChargeDurationSeconds)
            || Spec.RescueChargeDurationSeconds <= 0.f
            || !IsAuthoredPoint(RescuePortal, World, EGirlSaviorExpeditionInteractionKind::RescuePortal)
            || RescuePortal->SourceId.IsNone())))
    {
        OutError = LOCTEXT("RouteIdentity", "Маршрут не соответствует выбранной вылазке.");
        return false;
    }
    if ((!bInFixedRescue || GeneratedLayout)
            && !GirlSavior::ExpeditionValidation::ValidateRoomRules(Spec.Mode, Spec.RouteTopology, Spec.Rooms, OutError))
    {
        return false;
    }
    if (!Spec.ValidateHunt(OutError) || !Spec.ValidateReconnaissance(OutError))
    {
        return false;
    }

    TMap<FName, AGirlSaviorCombatRoom*> AuthoredRoomsById;
    for (AGirlSaviorCombatRoom* Room : InEncounter.Rooms)
    {
        if (!IsValid(Room) || Room->GetWorld() != World || !IsValid(Room->Volume)
            || Room->RoomId.IsNone() || AuthoredRoomsById.Contains(Room->RoomId))
        {
            OutError = LOCTEXT("RoomIdentity", "Комнаты маршрута должны иметь уникальные идентификаторы.");
            return false;
        }
        AuthoredRoomsById.Add(Room->RoomId, Room);
    }
    const bool bLinearItinerary = Itinerary && !bInFixedRescue && !bInResourceGathering;
    if (AuthoredRoomsById.Num() != (bLinearItinerary ? Itinerary->Layout.Rooms.Num() : Spec.Rooms.Num()))
    {
        OutError = LOCTEXT("RoomCount", "Набор комнат маршрута не соответствует заказу вылазки.");
        return false;
    }

    TArray<AGirlSaviorCombatRoom*> RoomsInSpecOrder;
    RoomsInSpecOrder.Reserve(Spec.Rooms.Num());
    for (const FGirlSaviorExpeditionRoomStep& Step : Spec.Rooms)
    {
        AGirlSaviorCombatRoom* Room = nullptr;
        if (!AuthoredRoomsById.RemoveAndCopyValue(Step.RoomId, Room))
        {
            OutError = FText::Format(LOCTEXT("MissingRoom", "В маршруте отсутствует комната «{0}»."),
                FText::FromName(Step.RoomId));
            return false;
        }
        RoomsInSpecOrder.Add(Room);
    }

    TArray<AGirlSaviorCombatRoom*> SideRooms;
    if (bLinearItinerary)
    {
        for (const auto& Spur : Itinerary->Spurs)
        {
            for (FName Id : Spur.RoomIds)
            {
                AGirlSaviorCombatRoom* SideRoom = nullptr;
                if (!AuthoredRoomsById.RemoveAndCopyValue(Id, SideRoom))
                {
                    OutError = LOCTEXT("MissingSpurRoom", "Не найдена комната бокового пути.");
                    return false;
                }
                SideRooms.Add(SideRoom);
            }
        }
        if (!AuthoredRoomsById.IsEmpty())
        {
            OutError = LOCTEXT("UnboundSpurRoom", "В маршруте остались непривязанные комнаты.");
            return false;
        }
    }
    FGirlSaviorResolvedFixedRescueRoute FixedRoute;
    if (GeneratedLayout && bInFixedRescue)
    {
        const auto FindRoleRoom = [GeneratedLayout, &RoomsInSpecOrder](FName RoleId) -> AGirlSaviorCombatRoom*
        {
            const auto* Row = GeneratedLayout->Rooms.FindByPredicate([RoleId](const auto& Entry) { return Entry.RoleId == RoleId; });
            auto* const* Match = Row ? RoomsInSpecOrder.FindByPredicate([Row](const auto* Room) { return Room->RoomId == Row->SlotId; }) : nullptr;
            return Match ? *Match : nullptr;
        };
        FixedRoute.EntryRoom = FindRoleRoom(TEXT("Start"));
        FixedRoute.EarlyExitRoom = FindRoleRoom(TEXT("EarlyExit"));
        FixedRoute.RescueRoom = FindRoleRoom(TEXT("RescueArena"));
        FixedRoute.FinalRoom = FindRoleRoom(TEXT("FinalExit"));
        FixedRoute.FinalGate = GeneratedObjectiveGate.Get();
        TArray<FString> Errors;
        if (!GeneratedRoomLayout || !ValidateRoomConnectionLayout(*GeneratedRoomLayout, Errors)
            || !FixedRoute.EntryRoom || !FixedRoute.EarlyExitRoom || !FixedRoute.RescueRoom || !FixedRoute.FinalRoom
            || !FixedRoute.FinalGate || FixedRoute.FinalGate->IsOpen() || !ActiveRescueWaveProfile
            || !FixedRoute.RescueRoom->Neighbors.ContainsByPredicate([&FixedRoute](const auto& Link)
                { return Link.Room == FixedRoute.FinalRoom && Link.Door == FixedRoute.FinalGate; }))
        {
            OutError = LOCTEXT("InvalidGeneratedRescue", "Не удалось связать комнаты собранного маршрута.");
            return false;
        }
    }
    else if (bInFixedRescue && !TryResolveFixedRescueRoute(Spec, FixedRescueRoute, InEncounter, FixedRoute, OutError))
    {
        return false;
    }

    TArray<FProgressionGate> BoundGates;
    TMap<AGirlSaviorCombatRoom*, int32> GateIndexByRoom;
    TSet<AGirlSaviorCombatDoor*> LinkedDoors;
    FGirlSaviorResolvedFixedResourceGatheringRoute GatheringRoute;
    if (bInResourceGathering && !TryResolveFixedResourceGatheringRoute(Spec, *this, InEncounter, GatheringRoute, OutError, Itinerary))
    {
        return false;
    }

    int32 RescueRoomIndex = INDEX_NONE;
    int32 HuntRoomIndex = INDEX_NONE;
    int32 FirstClearanceRoomIndex = INDEX_NONE;
    AGirlSaviorCombatDoor* BoundRescueDoor = FixedRoute.FinalGate;
    AGirlSaviorCombatDoor* BoundHuntDoor = nullptr;
    AGirlSaviorCombatDoor* BoundReconnaissanceDoor = nullptr;
    if (bInReconnaissance && !ResolveReconnaissanceGate(*this, RoomsInSpecOrder, SideRooms,
        Blocking ? Blocking->GateConnectionId : NAME_None, BoundReconnaissanceDoor, OutError))
    {
        return false;
    }
    if (bGeneratedReconnaissance)
    {
        const auto* RuntimePlan = GeneratedRecord->RuntimePlan.Get();
        const auto* PrimaryPath = RuntimePlan ? &RuntimePlan->PrimaryPath : nullptr;
        const auto MatchesLandmark = [GeneratedLayout](FName RoomId, FName ObjectiveId)
        {
            const auto* Row = GeneratedLayout->Rooms.FindByPredicate([RoomId](const auto& Placement)
            {
                return Placement.SlotId == RoomId;
            });
            return Row && Row->RoleId == TEXT("ReconLandmark") && Row->ObjectiveId == ObjectiveId;
        };
        bool bMatchesPath = SupportsGeneratedCatalog(AdmittedCatalog) && PrimaryPath && RuntimePlan->AlternatePath.IsEmpty()
            && PrimaryPath->Num() == RoomsInSpecOrder.Num();
        for (int32 Index = 0; bMatchesPath && Index < RoomsInSpecOrder.Num(); ++Index)
        {
            bMatchesPath = RoomsInSpecOrder[Index]->RoomId == (*PrimaryPath)[Index];
        }
        if (!bMatchesPath || BoundReconnaissanceDoor != GeneratedObjectiveGate
            || (RuntimePlan && (RuntimePlan->Mode != Spec.Mode
                || RuntimePlan->Milestones.FinalGateId != FixedReconnaissanceRoute.FinalGateConnectionId))
            || !MatchesLandmark(FixedReconnaissanceRoute.FirstLandmarkRoomId, Spec.Reconnaissance.FirstLandmarkId)
            || !MatchesLandmark(FixedReconnaissanceRoute.SecondLandmarkRoomId, Spec.Reconnaissance.SecondLandmarkId))
        {
            OutError = LOCTEXT("GeneratedReconnaissanceBinding", "Ориентиры и ворота разведки должны совпадать с собранным маршрутом.");
            return false;
        }
    }
    const int32 LinearRoomCount = bInFixedRescue || bInResourceGathering ? 0 : RoomsInSpecOrder.Num();
    for (int32 RoomIndex = 0; RoomIndex < LinearRoomCount; ++RoomIndex)
    {
        AGirlSaviorCombatRoom* Room = RoomsInSpecOrder[RoomIndex];
        const bool bHasNextRoom = RoomsInSpecOrder.IsValidIndex(RoomIndex + 1);
        const EGirlSaviorExpeditionRoomRule Rule = Spec.Rooms[RoomIndex].Rule;
        const bool bSpurHost = Itinerary && Itinerary->Spurs.ContainsByPredicate([Room](const auto& Spur)
            { return Spur.HostRoomId == Room->RoomId; });
        const int32 ExpectedLinks = int32(RoomIndex > 0) + int32(bHasNextRoom) + int32(bSpurHost);
        if (Room->Neighbors.Num() != ExpectedLinks)
        {
            OutError = FText::Format(LOCTEXT("UnexpectedRoomLinks", "Проверьте соседей и правило комнаты «{0}»."),
                FText::FromName(Room->RoomId));
            return false;
        }
        if (!bHasNextRoom)
        {
            continue;
        }

        AGirlSaviorCombatRoom* NextRoom = RoomsInSpecOrder[RoomIndex + 1];
        const FGirlSaviorRoomLink* Forward = Room->Neighbors.FindByPredicate(
            [NextRoom](const FGirlSaviorRoomLink& Link) { return Link.Room == NextRoom; });
        const FGirlSaviorRoomLink* Backward = NextRoom->Neighbors.FindByPredicate(
            [Room](const FGirlSaviorRoomLink& Link) { return Link.Room == Room; });
        AGirlSaviorCombatDoor* Door = Forward ? Forward->Door.Get() : nullptr;
        if (!Forward || !Backward || Backward->Door.Get() != Door
            || (Door && (!IsValid(Door) || Door->GetWorld() != World || LinkedDoors.Contains(Door))))
        {
            OutError = FText::Format(LOCTEXT("InvalidRoomLink", "Проверьте двусторонний проход из комнаты «{0}»."),
                FText::FromName(Room->RoomId));
            return false;
        }
        if (Door)
        {
            LinkedDoors.Add(Door);
        }

        const bool bRequiresClearance = Rule == EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies;
        const bool bRescueGate = Rule == EGirlSaviorExpeditionRoomRule::EvacuateHeroine;
        const bool bHuntGate = Rule == EGirlSaviorExpeditionRoomRule::DefeatMarkedElite;
        const bool bReconnaissanceGate = bInReconnaissance && RoomIndex == LinearRoomCount - 2;
        const bool bPuzzleGate = Blocking && Room->RoomId == Blocking->RoomId;
        if (bPuzzleGate && Door != GeneratedPuzzleGate)
        {
            OutError = LOCTEXT("GeneratedPuzzleGateLink", "Ворота загадки не совпадают с подготовленным проходом.");
            return false;
        }
        const bool bRequiresClosedDoor = bPuzzleGate || bRequiresClearance || bRescueGate || bHuntGate || bReconnaissanceGate;
        if (bInReconnaissance)
        {
            const auto& Connections = FixedReconnaissanceRoute.Layout->Connections;
            const auto* Seam = Connections.FindByPredicate([Room, NextRoom](const auto& Connection)
            {
                return (Connection.First.RoomInstanceId == Room->RoomId && Connection.Second.RoomInstanceId == NextRoom->RoomId)
                    || (Connection.Second.RoomInstanceId == Room->RoomId && Connection.First.RoomInstanceId == NextRoom->RoomId);
            });
            if (!Seam || Door != (bReconnaissanceGate ? BoundReconnaissanceDoor : bPuzzleGate ? GeneratedPuzzleGate.Get() : nullptr))
            {
                OutError = LOCTEXT("ReconnaissanceRoomLink", "Схема разведки должна вести к выходу через одни финальные ворота.");
                return false;
            }
        }
        if (bRequiresClosedDoor ? (!Door || Door->bStartsOpen || Door->IsOpen())
            : (Door && (!Door->bStartsOpen || !Door->IsOpen())))
        {
            OutError = FText::Format(LOCTEXT("InvalidGate", "Проверьте исходное состояние двери комнаты «{0}»."),
                FText::FromName(Room->RoomId));
            return false;
        }
        if (bRequiresClearance)
        {
            if (FirstClearanceRoomIndex == INDEX_NONE)
            {
                FirstClearanceRoomIndex = RoomIndex;
            }
            GateIndexByRoom.Add(Room, BoundGates.Add({Room, Door, 0}));
        }
        if (bRescueGate)
        {
            RescueRoomIndex = RoomIndex;
            BoundRescueDoor = Door;
        }
        if (bHuntGate)
        {
            if (!IsValid(Door->Bounds) || Door->Bounds->GetScaledBoxExtent().GetMin() <= 0.0
                || !Door->Bounds->IsQueryCollisionEnabled()
                || Door->Bounds->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block
                || !Door->Crosses(Room->Volume->GetComponentLocation(), NextRoom->Volume->GetComponentLocation()))
            {
                OutError = LOCTEXT("HuntGateOffRoute", "Ворота охоты должны перекрывать проход из арены к финальному выходу.");
                return false;
            }
            HuntRoomIndex = RoomIndex;
            BoundHuntDoor = Door;
        }
    }

    AGirlSaviorCombatRoom* BoundRescueRoom = bInFixedRescue ? FixedRoute.RescueRoom
        : (bInRescue ? RoomsInSpecOrder[RescueRoomIndex] : nullptr);
    const AGirlSaviorCombatRoom* RewardRoom = bInResourceGathering ? GatheringRoute.FinalRoom
        : (bInFixedRescue ? FixedRoute.FinalRoom : RoomsInSpecOrder.Last());
    FName WeaponEarlyRoomId;
    const AGirlSaviorCombatRoom* WeaponPickupRoom = RewardRoom;
    if (bGeneratedWeaponSearch)
    {
        const auto ResolveGeneratedRoleRoom = [GeneratedLayout, &RoomsInSpecOrder](FName RoleId) -> const AGirlSaviorCombatRoom*
        {
            const auto* Placement = GeneratedLayout->Rooms.FindByPredicate([RoleId](const auto& Row) { return Row.RoleId == RoleId; });
            auto* const* Room = Placement ? RoomsInSpecOrder.FindByPredicate([Placement](const auto* Candidate)
                { return Candidate->RoomId == Placement->SlotId; }) : nullptr;
            return Room ? *Room : nullptr;
        };
        WeaponPickupRoom = ResolveGeneratedRoleRoom(TEXT("WeaponFind"));
        const auto* EarlyRoom = ResolveGeneratedRoleRoom(TEXT("EarlyExit"));
        WeaponEarlyRoomId = EarlyRoom ? EarlyRoom->RoomId : NAME_None;
        const auto* RequiredRoom = ResolveGeneratedRoleRoom(TEXT("RequiredEncounter"));
        if (!WeaponPickupRoom || WeaponPickupRoom == RewardRoom || !EarlyRoom
            || !IsAuthoredPoint(EarlyExtraction, World, EGirlSaviorExpeditionInteractionKind::EarlyExtraction)
            || !ContainsZone(*EarlyRoom, *EarlyExtraction->InteractionVolume)
            || BoundGates.Num() != 1 || BoundGates[0].Door.Get() != GeneratedObjectiveGate
            || BoundGates[0].CombatRoom.Get() != RequiredRoom)
        {
            OutError = LOCTEXT("InvalidGeneratedWeaponRoute", "Проверьте зал боя, оружейную комнату, ворота и досрочный выход.");
            return false;
        }
    }
    if (!IsValid(InEncounter.SafeArea) || !IsValid(InEncounter.SafeArea->SafeVolume)
        || InEncounter.SafeArea->GetWorld() != World
        || (bInWeaponSearch && (!IsAuthoredPoint(WeaponPickup, World, EGirlSaviorExpeditionInteractionKind::WeaponPickup)
            || !WeaponPickupRoom->ContainsPoint(WeaponPickup->GetActorLocation())
            || (bGeneratedWeaponSearch && !ContainsZone(*WeaponPickupRoom, *WeaponPickup->InteractionVolume))))
        || !IsAuthoredPoint(EarlyExtraction, World, EGirlSaviorExpeditionInteractionKind::EarlyExtraction)
        || !IsAuthoredPoint(FinalExtraction, World, EGirlSaviorExpeditionInteractionKind::FinalExtraction)
        || !RewardRoom->ContainsPoint(FinalExtraction->GetActorLocation())
        || ((bInFixedRescue || bInResourceGathering || bInReconnaissance || bGeneratedWeaponSearch)
            && !ContainsZone(*RewardRoom, *FinalExtraction->InteractionVolume))
        || (bInResourceGathering && (!GatheringRoute.EarlyHub->ContainsPoint(EarlyExtraction->GetActorLocation())
            || !ContainsZone(*GatheringRoute.EarlyHub, *EarlyExtraction->InteractionVolume)))
        || RewardRoom->ContainsPoint(EarlyExtraction->GetActorLocation()))
    {
        OutError = LOCTEXT("InvalidInteractionPoints", "Проверьте боевые ворота, безопасную зону и точки подбора и выхода.");
        return false;
    }

    const FBox EarlyBox = GetWorldBox(*EarlyExtraction->InteractionVolume);
    const FBox FinalBox = GetWorldBox(*FinalExtraction->InteractionVolume);
    const FBox SafeBox = GetWorldBox(*InEncounter.SafeArea->SafeVolume);
    TArray<FBox> InteractionBoxes{EarlyBox, FinalBox};
    if (bInReconnaissance)
    {
        const auto& Fixed = FixedReconnaissanceRoute;
        const auto FindIndex = [&RoomsInSpecOrder](FName RoomId)
        {
            return RoomsInSpecOrder.IndexOfByPredicate([RoomId](const auto* Room) { return Room->RoomId == RoomId; });
        };
        const int32 EarlyHubIndex = FindIndex(Fixed.EarlyHubRoomId);
        const int32 FirstLandmarkIndex = FindIndex(Fixed.FirstLandmarkRoomId);
        const int32 SecondLandmarkIndex = FindIndex(Fixed.SecondLandmarkRoomId);
        if (EarlyHubIndex < 1 || EarlyHubIndex >= FirstLandmarkIndex || FirstLandmarkIndex >= SecondLandmarkIndex
            || !ContainsZone(*RoomsInSpecOrder[EarlyHubIndex], *EarlyExtraction->InteractionVolume))
        {
            OutError = LOCTEXT("ReconnaissanceEarlyHub", "Разместите досрочный выход перед обоими ориентирами.");
            return false;
        }
        const auto ValidateLandmark = [&](const AGirlSaviorExpeditionInteractionPoint* Point, const AGirlSaviorCombatRoom& Room, FName Id)
        {
            const FTransform* Resume = CheckpointLandmarks.Find(Id);
            if (!IsAuthoredPoint(Point, World, EGirlSaviorExpeditionInteractionKind::ReconnaissanceLandmark)
                || Point->GetLevel() != GetLevel() || Point->SourceId != Id
                || !Room.ContainsPoint(Point->GetActorLocation()) || !ContainsZone(Room, *Point->InteractionVolume)
                || !Resume || Resume->ContainsNaN() || !Room.ContainsPoint(Resume->GetLocation()))
            {
                return false;
            }
            const FBox Box = GetWorldBox(*Point->InteractionVolume);
            if (SafeBox.Intersect(Box) || InteractionBoxes.ContainsByPredicate([&Box](const FBox& Other) { return Box.Intersect(Other); }))
            {
                return false;
            }
            InteractionBoxes.Add(Box);
            return true;
        };
        if (!ValidateLandmark(Fixed.FirstLandmark, *RoomsInSpecOrder[FirstLandmarkIndex], Spec.Reconnaissance.FirstLandmarkId)
            || !ValidateLandmark(Fixed.SecondLandmark, *RoomsInSpecOrder[SecondLandmarkIndex], Spec.Reconnaissance.SecondLandmarkId))
        {
            OutError = LOCTEXT("ReconnaissanceLandmarkBinding", "Проверьте расположение, идентификаторы и точки возврата обоих ориентиров.");
            return false;
        }
        for (TActorIterator<AGirlSaviorExpeditionInteractionPoint> Point(GetWorld()); Point; ++Point)
        {
            if (Point->GetLevel() == GetLevel() && *Point != Fixed.FirstLandmark.Get() && *Point != Fixed.SecondLandmark.Get()
                && (Point->InteractionKind == EGirlSaviorExpeditionInteractionKind::ReconnaissanceLandmark
                    || Point->SourceId == Spec.Reconnaissance.FirstLandmarkId || Point->SourceId == Spec.Reconnaissance.SecondLandmarkId))
            {
                OutError = LOCTEXT("ReconnaissanceDuplicateLandmark", "Ориентиры разведки должны быть уникальными.");
                return false;
            }
        }
    }
    if (bInWeaponSearch)
    {
        if (!GirlSavior::ExpeditionValidation::IsWeaponExitOnOpenApproach(
            RoomsInSpecOrder, FirstClearanceRoomIndex, *BoundGates[0].Door,
            EarlyExtraction->InteractionVolume->GetComponentLocation()))
        {
            OutError = LOCTEXT("UnreachableWeaponExit", "Разместите досрочный выход на доступном участке маршрута до закрытых ворот.");
            return false;
        }
        const FBox PickupBox = GetWorldBox(*WeaponPickup->InteractionVolume);
        if (PickupBox.Intersect(FinalBox) || PickupBox.Intersect(EarlyBox))
        {
            OutError = LOCTEXT("PickupVolumeOverlap", "Разведите точки подбора и выхода.");
            return false;
        }
        InteractionBoxes.Add(PickupBox);
    }
    if (EarlyBox.Intersect(FinalBox)
        || SafeBox.Intersect(EarlyBox) || SafeBox.Intersect(FinalBox))
    {
        OutError = LOCTEXT("InteractionVolumeOverlap", "Разведите точки подбора и выхода и уберите выходы из безопасной зоны.");
        return false;
    }
    if (bInRescue)
    {
        const AGirlSaviorCombatRoom& PortalRoom = *BoundRescueRoom;
        const FVector EarlyExitLocation = EarlyExtraction->GetActorLocation();
        bool bEarlyExitOnApproach;
        if (bInFixedRescue)
        {
            bEarlyExitOnApproach = FixedRoute.EarlyExitRoom->ContainsPoint(EarlyExitLocation)
                && ContainsZone(*FixedRoute.EarlyExitRoom, *EarlyExtraction->InteractionVolume);
        }
        else
        {
            bEarlyExitOnApproach = MakeArrayView(RoomsInSpecOrder).Left(RescueRoomIndex)
                .ContainsByPredicate([EarlyExitLocation](const AGirlSaviorCombatRoom* Room)
                {
                    return Room->ContainsPoint(EarlyExitLocation);
                });
        }
        if (!bEarlyExitOnApproach || !PortalRoom.ContainsPoint(RescuePortal->GetActorLocation())
            || !ContainsZone(PortalRoom, *RescuePortal->InteractionVolume))
        {
            OutError = LOCTEXT("RescueRoomPoints", "Проверьте границы зоны портала и разместите досрочный выход на подходе к ней.");
            return false;
        }
        const FBox PortalBox = GetWorldBox(*RescuePortal->InteractionVolume);
        if (SafeBox.Intersect(PortalBox) || EarlyBox.Intersect(PortalBox) || FinalBox.Intersect(PortalBox))
        {
            OutError = LOCTEXT("RescueOverlap", "Разведите портал спасения, выходы и безопасную зону.");
            return false;
        }
        InteractionBoxes.Add(PortalBox);
    }
    if (bInHunt)
    {
        bool bEarlyExitBeforeArena = false;
        bool bGateBlocksRetreat = GetWorldBox(*BoundHuntDoor->Bounds).Intersect(EarlyBox);
        for (int32 Index = 0; Index < HuntRoomIndex; ++Index)
        {
            bEarlyExitBeforeArena |= ContainsZone(*RoomsInSpecOrder[Index], *EarlyExtraction->InteractionVolume);
            bGateBlocksRetreat |= BoundHuntDoor->Crosses(RoomsInSpecOrder[Index]->Volume->GetComponentLocation(),
                RoomsInSpecOrder[Index + 1]->Volume->GetComponentLocation());
        }
        if (bGeneratedHunt && BoundHuntDoor != GeneratedObjectiveGate)
        {
            OutError = LOCTEXT("GeneratedHuntGateMismatch", "Ворота собранного маршрута должны открываться за победу над целью охоты.");
            return false;
        }
        if (bGateBlocksRetreat || !bEarlyExitBeforeArena || !ContainsZone(*RewardRoom, *FinalExtraction->InteractionVolume))
        {
            OutError = LOCTEXT("HuntExitPlacement", "Разместите досрочный выход до арены, а финальный — за воротами.");
            return false;
        }
        for (const AGirlSaviorLootCache* Cache : LootCaches)
        {
            if (IsValid(Cache) && Cache->bRequiresObjective != (Cache->RequiredRoomId == RewardRoom->RoomId))
            {
                OutError = LOCTEXT("HuntCachePlacement", "Сундук в последней комнате должен открываться после завершения охоты.");
                return false;
            }
        }
    }
    if (bInHunt && (!IsValid(UpgradeCatalog) || Campfire))
    {
        OutError = LOCTEXT("InvalidHuntUpgradeSource", "Для охоты назначьте каталог усилений и оставьте только элитную цель источником выбора.");
        return false;
    }
    // Mission validators above follow the objective itinerary. Physical checks and saves also need the detours.
    RoomsInSpecOrder.Append(SideRooms);
    const auto FindPuzzleRoom = [&RoomsInSpecOrder](const auto* Puzzle) -> AGirlSaviorCombatRoom*
    {
        if (!Puzzle) { return nullptr; }
        auto* const* Match = RoomsInSpecOrder.FindByPredicate([Puzzle](const auto* Room) { return Room->RoomId == Puzzle->RoomId; });
        return Match ? *Match : nullptr;
    };
    if (GeneratedLayout)
    {
        FixedRoute.PuzzleGate = GeneratedPuzzleGate.Get();
        FixedRoute.PuzzleRoom = FindPuzzleRoom(Blocking);
        FixedRoute.SidePuzzleRoom = FindPuzzleRoom(Plates);
    }
    const auto Campfires = GetCampfires();
    if (!bInHunt && UpgradeCatalog && Campfires.IsEmpty())
    {
        OutError = LOCTEXT("MissingUpgradeCampfire", "Для каталога усилений нужен костёр на маршруте.");
        return false;
    }
    if (bInResourceGathering ? !ValidateGatheringPayload(Spec, InEncounter, GatheringRoute, OutError)
        : (!ValidateCampfirePlacement(InEncounter, RoomsInSpecOrder, SafeBox, InteractionBoxes, OutError)
            || !ValidateLootPoints(Spec, RoomsInSpecOrder, SafeBox, MoveTemp(InteractionBoxes), OutError)))
    {
        return false;
    }

    TMap<TWeakObjectPtr<const AGirlSaviorEnemyCharacter>, int32> BoundRequiredEnemies;
    TSet<AGirlSaviorEnemyCharacter*> AuthoredEnemies;
    TSet<EGirlSaviorEnemyRole> AuthoredEnemyRoles;
    FGirlSaviorWavePopulation PlacedPopulation;
    if (InEncounter.bWavesEnabled && bInRescue
        && !TryGetAuthoredRescueWaveRoles(InEncounter, *BoundRescueRoom, AuthoredEnemyRoles))
    {
        OutError = LOCTEXT("InvalidRescueWaves", "Проверьте входы подкреплений, профили волн и лимиты ролей.");
        return false;
    }
    if (InEncounter.bWavesEnabled && (bInReconnaissance || bGeneratedGathering || bGeneratedHunt || bFiniteWeaponSearch))
    {
        const auto* ExpectedEntry = bGeneratedGathering ? GatheringRoute.EntryRoom : RoomsInSpecOrder[0];
        if (!InEncounter.ValidateWaveRoute() || InEncounter.Rooms[0].Get() != ExpectedEntry
            || RewardRoom->bAllowsReinforcements)
        {
            OutError = LOCTEXT("InvalidNonRescueWaves", "Проверьте профили волн и тихую комнату финального выхода.");
            return false;
        }
        for (const AGirlSaviorCombatRoom* Room : RoomsInSpecOrder)
        {
            if (!Room->FiniteEncounterRoles.IsEmpty())
            {
                for (const auto EnemyRole : Room->FiniteEncounterRoles)
                {
                    AuthoredEnemyRoles.Add(EnemyRole);
                }
                continue;
            }
            if (const auto* Profile = Room->Profile.Get())
            {
                if (Profile->bHasIntroduction) { AuthoredEnemyRoles.Add(Profile->IntroductionRole); }
                for (const FGirlSaviorWaveRecipe& Recipe : Profile->Recipes)
                {
                    for (const EGirlSaviorEnemyRole EnemyRole : Recipe.Roles)
                    {
                        if (InEncounter.WaveSettings->GetRoleCap(EnemyRole) == 0)
                        {
                            OutError = LOCTEXT("NonRescueWaveRoleCap", "Роли волн этой вылазки должны быть разрешены в настройках.");
                            return false;
                        }
                        AuthoredEnemyRoles.Add(EnemyRole);
                    }
                }
            }
        }
    }
    for (AGirlSaviorEnemyCharacter* Enemy : InEncounter.PlacedEnemies)
    {
        if (!IsValid(Enemy) || Enemy->GetWorld() != World || AuthoredEnemies.Contains(Enemy)
            || !IsValid(Enemy->Definition) || !IsValid(Enemy->FixtureRoomBounds)
            || Enemy->FixtureRoomBounds->GetWorld() != World
            || !Enemy->IsInFixtureRoom(Enemy->GetActorLocation()))
        {
            OutError = LOCTEXT("InvalidPlacedEnemy", "Проверьте размещённых врагов и границы их боевых зон.");
            return false;
        }
        const FVector EnemyPosition = Enemy->GetActorLocation();
        AGirlSaviorCombatRoom* EnemyRoom = nullptr;
        for (AGirlSaviorCombatRoom* Room : RoomsInSpecOrder)
        {
            if (Room->ContainsPoint(EnemyPosition))
            {
                if (EnemyRoom)
                {
                    OutError = LOCTEXT("AmbiguousEnemyRoom", "Враг размещён сразу в нескольких комнатах.");
                    return false;
                }
                EnemyRoom = Room;
            }
        }
        if (!EnemyRoom || EnemyRoom == RewardRoom)
        {
            OutError = LOCTEXT("InvalidEnemyRoom", "Размещайте врагов внутри комнат до комнаты с находкой.");
            return false;
        }
        const auto EnemyRole = Enemy->Definition->Role;
        const auto* Optional = SideChallenges.FindByPredicate([Enemy](const auto& Entry) { return Entry.Guardian.Get() == Enemy; });
        if (Optional)
        {
            if (EnemyRole != EGirlSaviorEnemyRole::Stonebreaker || Optional->RoomId != EnemyRoom->RoomId
                || !MatchesHuntArenaBounds(*Enemy, *EnemyRoom) || Enemy == MarkedHuntTarget || GateIndexByRoom.Contains(EnemyRoom))
            {
                return false;
            }
            AuthoredEnemies.Add(Enemy);
            continue;
        }
        if (bInHunt)
        {
            const bool bAssignedTarget = Enemy == MarkedHuntTarget;
            if ((bAssignedTarget != Enemy->ActorHasTag(Spec.Hunt.TargetInstanceId))
                || (bAssignedTarget && (EnemyRole != Spec.Hunt.TargetRole
                    || EnemyRoom != RoomsInSpecOrder[HuntRoomIndex] || !Enemy->Definition->IsValidForSpawn()
                    || !MatchesHuntArenaBounds(*Enemy, *EnemyRoom)))
                || (!bAssignedTarget && EnemyRole == EGirlSaviorEnemyRole::Stonebreaker))
            {
                OutError = LOCTEXT("HuntTargetMismatch", "Отмеченная цель охоты и границы арены должны совпадать с заказом.");
                return false;
            }
        }
        if (InEncounter.bWavesEnabled)
        {
            const auto& Settings = *InEncounter.WaveSettings;
            if (PlacedPopulation.Total >= Settings.GlobalCap
                || PlacedPopulation.Get(EnemyRole) >= Settings.GetRoleCap(EnemyRole))
            {
                OutError = LOCTEXT("PlacedWavePopulationCap", "Расставленные враги превышают общий лимит или лимит роли.");
                return false;
            }
            PlacedPopulation.Add(EnemyRole);
        }
        AuthoredEnemies.Add(Enemy);
        AuthoredEnemyRoles.Add(EnemyRole);
        if (const int32* GateIndex = GateIndexByRoom.Find(EnemyRoom))
        {
            BoundRequiredEnemies.Add(Enemy, *GateIndex);
            ++BoundGates[*GateIndex].RemainingEnemies;
        }
    }
    const bool bEmptyCombatRoom = BoundGates.ContainsByPredicate(
        [](const FProgressionGate& Gate) { return Gate.RemainingEnemies == 0; });
    bool bEnemyRolesMatch = AuthoredEnemyRoles.Num() == Spec.EnemyRoles.Num();
    for (const EGirlSaviorEnemyRole AuthoredRole : AuthoredEnemyRoles)
    {
        bEnemyRolesMatch &= Spec.EnemyRoles.Contains(AuthoredRole);
    }
    if (bInHunt && !AuthoredEnemies.Contains(MarkedHuntTarget.Get()))
    {
        OutError = LOCTEXT("MissingPlacedHuntTarget", "Добавьте отмеченную цель в список противников маршрута.");
        return false;
    }
    if (bEmptyCombatRoom || !bEnemyRolesMatch)
    {
        OutError = LOCTEXT("EnemyRosterMismatch", "Проверьте врагов в обязательных боях и список противников вылазки.");
        return false;
    }

    const bool bRequiresPuzzle = !Spec.FixedPuzzleId.IsNone();
    const bool bRequiresSide = GeneratedLayout ? Plates != nullptr : IsValid(Spec.FixedPlatesDefinition);
    const bool bRequiresGate = GeneratedLayout ? Blocking != nullptr : bRequiresPuzzle && !bRequiresSide;
    const FName ExpectedPuzzleGateId = Blocking ? Blocking->GateConnectionId : FixedRescueRoute.PuzzleGateConnectionId;
    const FName ExpectedPocketHostId = GeneratedLayout && FixedRoute.SidePuzzleRoom
        && FixedRoute.SidePuzzleRoom->Neighbors.Num() == 1 && FixedRoute.SidePuzzleRoom->Neighbors[0].Room
        ? FixedRoute.SidePuzzleRoom->Neighbors[0].Room->RoomId : FixedRescueRoute.QuietBranchRoomId;
    if (bRequiresGate != IsValid(FixedPuzzle) || bRequiresSide != IsValid(FixedSidePuzzle)
        || bRequiresSide != IsValid(Spec.FixedPlatesDefinition)
        || bRequiresSide != IsValid(SidePuzzleEntrancePreview) || bRequiresPuzzle != !Spec.FixedPuzzleAwards.IsEmpty()
        || (bRequiresGate && (!FixedRoute.PuzzleGate || !FixedRoute.PuzzleRoom || FixedPuzzle->PuzzleId != (Blocking ? Blocking->PuzzleId : Spec.FixedPuzzleId)
            || FixedPuzzle->GateConnectionId != ExpectedPuzzleGateId
            || !LootCaches.Contains(FixedPuzzle->RewardCache)))
        || (bRequiresSide && (!bRequiresPuzzle || !FixedRoute.SidePuzzleRoom || FixedSidePuzzle->PuzzleId != (Plates ? Plates->PuzzleId : Spec.FixedPuzzleId)
            || !LootCaches.Contains(FixedSidePuzzle->RewardCache) || SidePuzzleEntrancePreview->GetWorld() != World
            || !RoomsInSpecOrder.ContainsByPredicate([this, ExpectedPocketHostId](const AGirlSaviorCombatRoom* Room)
                { return Room->RoomId == ExpectedPocketHostId && Room->ContainsPoint(SidePuzzleEntrancePreview->GetActorLocation()); }))))
    {
        OutError = LOCTEXT("PuzzleBindingMismatch", "Загадка, её проход и сундук не совпадают с подготовленным маршрутом.");
        return false;
    }
    if ((bRequiresGate && !FixedPuzzle->BindPuzzle(InEncounter, *FixedRoute.PuzzleRoom, *FixedRoute.PuzzleGate, OutError))
        || (bRequiresSide && !FixedSidePuzzle->BindPuzzle(InEncounter, *FixedRoute.SidePuzzleRoom, *Spec.FixedPlatesDefinition, OutError)))
    {
        return false;
    }
    bUsesRuntimePuzzleLoot = Itinerary && Itinerary->ProfileRevision >= 5;
    RuntimeSidePuzzleAwards = Plates ? Plates->Awards : TArray<FGirlSaviorMaterialAward>{};
    FixedPuzzleAwards = Spec.FixedPuzzleAwards.IsEmpty() ? Spec.TableSideRewardBasis : Spec.FixedPuzzleAwards;
    SidePuzzleTier = bRequiresSide ? Spec.FixedPlatesDefinition->Tier : 0;
    RefreshSidePuzzlePreview();
    Encounter = &InEncounter;
    CheckpointRoomsInSpecOrder.Reset(RoomsInSpecOrder.Num());
    for (AGirlSaviorCombatRoom* Room : RoomsInSpecOrder)
    {
        CheckpointRoomsInSpecOrder.Add(Room);
    }
    EntryRoom = bInResourceGathering ? GatheringRoute.EntryRoom : (bInFixedRescue ? FixedRoute.EntryRoom : RoomsInSpecOrder[0]);
    ProgressionGates = MoveTemp(BoundGates);
    RequiredEnemyCount = BoundRequiredEnemies.Num();
    GateIndexByRequiredEnemy = MoveTemp(BoundRequiredEnemies);
    RewardWeaponId = Spec.RewardWeaponId;
    WeaponPickupSourceId = bInWeaponSearch ? WeaponPickup->SourceId : NAME_None;
    if (bInWeaponSearch && WeaponPickupSourceId.IsNone())
    {
        WeaponPickupSourceId = TEXT("WeaponPickup");
    }
    RewardWeaponName = bInWeaponSearch ? RewardRow->DisplayName : FText::GetEmpty();
    bResourceReplay = bInResourceReplay;
    bCombatClear = bInCombatClear;
    if (bGeneratedWeaponSearch)
    {
        NavigationEarlyRoomId = WeaponEarlyRoomId;
        NavigationWeaponRoomId = WeaponPickupRoom->RoomId;
        NavigationFinalRoomId = RewardRoom->RoomId;
    }
    if (bInReconnaissance)
    {
        Reconnaissance = Spec.Reconnaissance;
        ReconnaissanceFinalGate = BoundReconnaissanceDoor;
        NavigationEarlyRoomId = FixedReconnaissanceRoute.EarlyHubRoomId;
        NavigationFinalRoomId = RewardRoom->RoomId;
    }
    if (bInResourceGathering)
    {
        ResourceGathering = Spec.ResourceGathering;
        ResourceGatheringEarlyCache = GatheringRoute.EarlyCache;
        ResourceGatheringSharedCache = GatheringRoute.SharedCache;
        ResourceGatheringFinalCache = GatheringRoute.FinalCache;
        ResourceGatheringFinalGate = GatheringRoute.FinalGate;
        NavigationEarlyRoomId = GatheringRoute.EarlyHub->RoomId;
        NavigationFinalRoomId = GatheringRoute.FinalRoom->RoomId;
    }
    if (bInHunt)
    {
        BoundHuntTarget = MarkedHuntTarget.Get();
        HuntArena = RoomsInSpecOrder[HuntRoomIndex];
        HuntGate = BoundHuntDoor;
        HuntTargetInstanceId = Spec.Hunt.TargetInstanceId;
        HuntTargetDisplayName = Spec.Hunt.TargetDisplayName;
    }
    RescueHeroineId = bInRescue ? Spec.RescuedHeroineId : NAME_None;
    if (bInRescue)
    {
        RescueRoom = BoundRescueRoom;
        RescueDoor = BoundRescueDoor;
        RescueTargetSeconds = Spec.RescueChargeDurationSeconds;
        RescueCompletionText = Spec.RescueHeroineDisplayName.IsEmptyOrWhitespace()
            ? LOCTEXT("RescueHeroineSaved", "Героиня спасена")
            : FText::Format(LOCTEXT("NamedRescueHeroineSaved", "{0} спасена"), Spec.RescueHeroineDisplayName);
        RescuePhase = EGirlSaviorRescuePhase::AwaitingActivation;
        RescuePortal->SetRescueVisualState(RescuePhase, false);
        if (bInFixedRescue)
        {
            NavigationEarlyRoomId = FixedRoute.EarlyExitRoom->RoomId;
            NavigationFinalRoomId = FixedRoute.FinalRoom->RoomId;
        }
    }
    if (bResourceReplay)
    {
        WeaponPickup->SetPickupCollected(true);
    }
    else if (bInWeaponSearch)
    {
        WeaponPickup->SetPickupMesh(RewardRow->Presentation.HeldMesh.Get());
    }
    for (auto* Hearth : Campfires)
    {
        Hearth->BindToEncounter(InEncounter);
    }
    OutError = FText::GetEmpty();
    return true;
}

bool AGirlSaviorExpeditionRoute::TryGetAuthoredRescueWaveRoles(const AGirlSaviorCombatEncounter& InEncounter,
    const AGirlSaviorCombatRoom& Arena, TSet<EGirlSaviorEnemyRole>& OutWaveRoles) const
{
    const UGirlSaviorWaveSettings* Settings = InEncounter.WaveSettings.Get();
    if (!InEncounter.bWavesEnabled || !Arena.bAllowsReinforcements || !IsValid(ActiveRescueWaveProfile) || !IsValid(Arena.Profile)
        || ActiveRescueWaveProfile == Arena.Profile || Arena.Profile->bHasIntroduction
        || !InEncounter.Rooms.Contains(&Arena) || !InEncounter.ValidateWaveRoute()
        || !ActiveRescueWaveProfile->IsConfigurationValid(Settings))
    {
        return false;
    }

    TSet<EGirlSaviorEnemyRole> WaveRoles;
    const auto AddProfileRoles = [Settings, &WaveRoles](const UGirlSaviorWaveProfile& Profile)
    {
        if (Profile.bHasIntroduction)
        {
            WaveRoles.Add(Profile.IntroductionRole);
        }
        for (const FGirlSaviorWaveRecipe& Recipe : Profile.Recipes)
        {
            for (const EGirlSaviorEnemyRole Role : Recipe.Roles)
            {
                if (Settings->GetRoleCap(Role) == 0)
                {
                    return false;
                }
                WaveRoles.Add(Role);
            }
        }
        return true;
    };
    if (!AddProfileRoles(*ActiveRescueWaveProfile))
    {
        return false;
    }
    for (const AGirlSaviorCombatRoom* Room : InEncounter.Rooms)
    {
        if (Room->bAllowsReinforcements && !AddProfileRoles(*Room->Profile))
        {
            return false;
        }
    }
    OutWaveRoles = MoveTemp(WaveRoles);
    return true;
}

const UGirlSaviorWaveProfile* AGirlSaviorExpeditionRoute::GetActiveRescueWaveProfile(const AGirlSaviorCombatRoom& Room) const
{
    return RescueRoom.Get() == &Room && IsValid(ActiveRescueWaveProfile)
        && (RescuePhase == EGirlSaviorRescuePhase::Charging || RescuePhase == EGirlSaviorRescuePhase::AwaitingCommit)
        ? ActiveRescueWaveProfile.Get() : nullptr;
}

TArray<AGirlSaviorExpeditionInteractionPoint*, TInlineAllocator<4>> AGirlSaviorExpeditionRoute::GetFixedPuzzleActionPoints() const
{
    TArray<AGirlSaviorExpeditionInteractionPoint*, TInlineAllocator<4>> Points;
    if (IsValid(FixedPuzzle))
    {
        Points.Add(FixedPuzzle->RequestPoint.Get());
        Points.Add(FixedPuzzle->GetSecondaryPoint());
    }
    if (IsValid(FixedSidePuzzle))
    {
        Points.Add(FixedSidePuzzle->ShowPoint.Get());
        Points.Add(FixedSidePuzzle->HintPoint.Get());
    }
    return Points;
}

bool AGirlSaviorExpeditionRoute::IsFixedPuzzleRewardCache(const AGirlSaviorLootCache* Cache) const
{
    return Cache && ((IsValid(FixedPuzzle) && Cache == FixedPuzzle->RewardCache)
        || (IsValid(FixedSidePuzzle) && Cache == FixedSidePuzzle->RewardCache));
}

void AGirlSaviorExpeditionRoute::RefreshSidePuzzlePreview()
{
    for (const auto& Challenge : SideChallenges)
    {
        if (Challenge.TieredRewardLevel() && Challenge.Reward.IsValid())
        {
            Challenge.UpdateTieredReward(Loot.IsValid() && Loot->IsCacheOpened(Challenge.Reward->CacheId));
        }
        if (Challenge.EntranceSign.IsValid() && Challenge.Reward.IsValid())
        {
            const bool bClaimed = Loot.IsValid() && Loot->IsCacheOpened(Challenge.Reward->CacheId);
            Challenge.EntranceSign->ShowEntrancePreview(1, bClaimed);
            if (bClaimed && Challenge.ChestPresentation.IsValid()) { Challenge.ChestPresentation->FinishRewardSlide(); }
        }
    }
    if (IsValid(SidePuzzleEntrancePreview) && IsValid(FixedSidePuzzle) && IsValid(FixedSidePuzzle->RewardCache))
    {
        const bool bClaimed = Loot.IsValid() && Loot->IsCacheOpened(FixedSidePuzzle->RewardCache->CacheId);
        SidePuzzleEntrancePreview->ShowEntrancePreview(SidePuzzleTier, bClaimed);
    }
}

bool AGirlSaviorExpeditionRoute::ValidateGatheringPayload(const FGirlSaviorExpeditionSpec& Spec,
    const AGirlSaviorCombatEncounter& SourceEncounter, const FGirlSaviorResolvedFixedResourceGatheringRoute& Gathering,
    FText& OutError) const
{
    using EKind = EGirlSaviorExpeditionInteractionKind;
    const UWorld* World = GetWorld();
    if (!IsValid(SourceEncounter.SafeArea) || !IsValid(SourceEncounter.SafeArea->SafeVolume)
        || !IsAuthoredPoint(EarlyExtraction, World, EKind::EarlyExtraction)
        || !IsAuthoredPoint(FinalExtraction, World, EKind::FinalExtraction)
        || !ContainsZone(*Gathering.EarlyHub, *EarlyExtraction->InteractionVolume)
        || !ContainsZone(*Gathering.FinalRoom, *FinalExtraction->InteractionVolume))
    {
        OutError = LOCTEXT("GatheringExitZones", "Проверьте безопасную зону и точки выхода в комнатах сбора ресурсов.");
        return false;
    }

    const FBox SafeBox = GetWorldBox(*SourceEncounter.SafeArea->SafeVolume);
    const FBox EarlyBox = GetWorldBox(*EarlyExtraction->InteractionVolume);
    const FBox FinalBox = GetWorldBox(*FinalExtraction->InteractionVolume);
    if (EarlyBox.Intersect(FinalBox) || SafeBox.Intersect(EarlyBox) || SafeBox.Intersect(FinalBox))
    {
        OutError = LOCTEXT("GatheringExitOverlap", "Разведите области выхода и безопасную зону сбора ресурсов.");
        return false;
    }

    TArray<AGirlSaviorCombatRoom*> Rooms;
    Rooms.Reserve(SourceEncounter.Rooms.Num());
    for (AGirlSaviorCombatRoom* Room : SourceEncounter.Rooms)
    {
        Rooms.Add(Room);
    }
    TArray<FBox> InteractionBoxes{EarlyBox, FinalBox};
    if (!ValidateCampfirePlacement(SourceEncounter, Rooms, SafeBox, InteractionBoxes, OutError)
        || !ValidateLootPoints(Spec, Rooms, SafeBox, MoveTemp(InteractionBoxes), OutError))
    {
        return false;
    }
    if (!ContainsZone(*Gathering.EarlyHub, *Gathering.EarlyCache->InteractionVolume)
        || !ContainsZone(*Gathering.SharedCacheRoom, *Gathering.SharedCache->InteractionVolume)
        || !ContainsZone(*Gathering.FinalRoom, *Gathering.FinalCache->InteractionVolume))
    {
        OutError = LOCTEXT("GatheringCacheZones", "Области взаимодействия с сундуками должны целиком лежать в назначенных комнатах.");
        return false;
    }
    return true;
}

bool AGirlSaviorExpeditionRoute::ValidateCampfirePlacement(const AGirlSaviorCombatEncounter& SourceEncounter,
    TConstArrayView<AGirlSaviorCombatRoom*> Rooms, const FBox& SafeBox, TArray<FBox>& InteractionBoxes,
    FText& OutError) const
{
    for (const auto* Hearth : GetCampfires())
    {
        if (!IsAuthoredPoint(Hearth, GetWorld(), EGirlSaviorExpeditionInteractionKind::Campfire)
            || !Hearth->HasValidAuthoredSetup(SourceEncounter))
        {
            OutError = LOCTEXT("InvalidCampfire", "Проверьте границы, точки отхода и время горения костра.");
            return false;
        }
        const FName ExpectedRoomId = FindRuntimeCampfireRoomId(Hearth->SourceId);
        const UBoxComponent& Ward = *Hearth->Boundary->SafeVolume;
        const FBox WardBox = GetWorldBox(Ward);
        if (!Rooms.ContainsByPredicate([&Ward, ExpectedRoomId](const AGirlSaviorCombatRoom* Room)
            {
                return IsValid(Room) && (ExpectedRoomId.IsNone() || Room->RoomId == ExpectedRoomId) && ContainsZone(*Room, Ward);
            })
            || WardBox.Intersect(SafeBox)
            || InteractionBoxes.ContainsByPredicate([&WardBox](const FBox& Other) { return WardBox.Intersect(Other); }))
        {
            OutError = LOCTEXT("CampfireVolumeOverlap", "Разместите зону костра внутри комнаты и отдельно от других точек.");
            return false;
        }
        InteractionBoxes.Add(WardBox);
    }
    return true;
}

bool AGirlSaviorExpeditionRoute::ValidateLootPoints(const FGirlSaviorExpeditionSpec& Spec,
    TConstArrayView<AGirlSaviorCombatRoom*> Rooms, const FBox& SafeBox, TArray<FBox> InteractionBoxes,
    FText& OutError) const
{
    TSet<FName> SourceIds;
    const AGirlSaviorExpeditionInteractionPoint* const RoutePoints[] = {
        WeaponPickup.Get(), RescuePortal.Get(), EarlyExtraction.Get(), FinalExtraction.Get(),
        FixedReconnaissanceRoute.FirstLandmark.Get(), FixedReconnaissanceRoute.SecondLandmark.Get()};
    for (const AGirlSaviorExpeditionInteractionPoint* Point : RoutePoints)
    {
        if (IsValid(Point) && !Point->SourceId.IsNone())
        {
            if (SourceIds.Contains(Point->SourceId))
            {
                OutError = LOCTEXT("DuplicatePointId", "Задайте разные идентификаторы точек взаимодействия.");
                return false;
            }
            SourceIds.Add(Point->SourceId);
        }
    }
    for (const auto* Hearth : GetCampfires())
    {
        if (!IsValid(Hearth) || Hearth->SourceId.IsNone() || SourceIds.Contains(Hearth->SourceId))
        {
            OutError = LOCTEXT("DuplicatePointId", "Задайте разные идентификаторы точек взаимодействия.");
            return false;
        }
        SourceIds.Add(Hearth->SourceId);
    }
    if (IsValid(FixedPuzzle) || IsValid(FixedSidePuzzle))
    {
        for (const AGirlSaviorExpeditionInteractionPoint* Point : GetFixedPuzzleActionPoints())
        {
            const FName PuzzleRoomId = Point && IsValid(FixedPuzzle) && FixedPuzzle->OwnsPoint(*Point)
                ? FixedPuzzle->RoomId : IsValid(FixedSidePuzzle) ? FixedSidePuzzle->RoomId : NAME_None;
            if (!IsAuthoredPoint(Point, GetWorld(), EGirlSaviorExpeditionInteractionKind::PuzzleAction)
                || Point->SourceId.IsNone() || SourceIds.Contains(Point->SourceId)
                || !Rooms.ContainsByPredicate([PuzzleRoomId, Point](const AGirlSaviorCombatRoom* Room)
                    { return Room->RoomId == PuzzleRoomId && ContainsZone(*Room, *Point->InteractionVolume); }))
            {
                OutError = LOCTEXT("InvalidPuzzleInteraction", "Проверьте точку взаимодействия и её область в комнате загадки.");
                return false;
            }
            const FBox Bounds = GetWorldBox(*Point->InteractionVolume);
            if (Bounds.Intersect(SafeBox) || InteractionBoxes.ContainsByPredicate([&Bounds](const FBox& Other)
                { return Bounds.Intersect(Other); }))
            {
                OutError = LOCTEXT("PuzzleInteractionOverlap", "Разведите зоны просьбы, вазы и других действий.");
                return false;
            }
            SourceIds.Add(Point->SourceId);
            InteractionBoxes.Add(Bounds);
        }
    }
    if (!Spec.CombatLootProfile)
    {
        if (LootCaches.IsEmpty())
        {
            return true;
        }
        OutError = LOCTEXT("MissingLootProfile", "Для сундуков нужен профиль добычи вылазки.");
        return false;
    }
    if (WeaponPickup && WeaponPickup->SourceId.IsNone())
    {
        OutError = LOCTEXT("PickupSourceIdMissing", "Задайте постоянный идентификатор точки подбора оружия.");
        return false;
    }
    for (const AGirlSaviorLootCache* Cache : LootCaches)
    {
        if (!IsAuthoredPoint(Cache, GetWorld(), EGirlSaviorExpeditionInteractionKind::LootCache)
            || Cache->CacheId.IsNone() || SourceIds.Contains(Cache->CacheId) || !IsValid(Cache->CacheDefinition))
        {
            OutError = LOCTEXT("InvalidCache", "Проверьте определение и уникальный идентификатор каждого сундука.");
            return false;
        }
        if (!Rooms.ContainsByPredicate([Cache](const AGirlSaviorCombatRoom* Room)
        {
            return Room->RoomId == Cache->RequiredRoomId
                && Room->ContainsPoint(Cache->InteractionVolume->GetComponentLocation());
        }))
        {
            OutError = LOCTEXT("InvalidCacheRoom", "Разместите область взаимодействия с сундуком в указанной комнате.");
            return false;
        }
        const FBox CacheBox = GetWorldBox(*Cache->InteractionVolume);
        if (CacheBox.Intersect(SafeBox) || InteractionBoxes.ContainsByPredicate([&CacheBox](const FBox& Other)
        {
            return CacheBox.Intersect(Other);
        }))
        {
            OutError = LOCTEXT("CacheVolumeOverlap", "Разведите сундук, другие точки взаимодействия и безопасную зону.");
            return false;
        }
        SourceIds.Add(Cache->CacheId);
        InteractionBoxes.Add(CacheBox);
    }
    return true;
}

void AGirlSaviorExpeditionRoute::PopulateLootSources(FGirlSaviorRunLootInit& Init) const
{
    Init.Reconnaissance = Reconnaissance;
    if (const auto* Cache = FloorTrialReward.Get())
    {
        const auto* Floor = RuntimeFloor.Get();
        const auto* Slime = RuntimeSlime.Get();
        const auto* SlipperyFloor = RuntimeSlipperyFloor.Get();
        const int32 TrialTier = RuntimeRollingBoulder.IsValid() && RuntimeRollingBoulder->Capture().RewardCacheId == Cache->CacheId ? 1
            : RuntimeDuckCurse.IsValid() && RuntimeDuckCurse->Capture().RewardCacheId == Cache->CacheId ? 1
            : SlipperyFloor && SlipperyFloor->Capture().RewardCacheId == Cache->CacheId
            ? SlipperyFloor->GetTrialTier()
            : Slime && Slime->Capture().RewardCacheId == Cache->CacheId ? Slime->GetTrialTier()
            : Floor && Floor->Capture().RewardCacheId == Cache->CacheId ? Floor->GetTrialTier() : 0;
        if (TrialTier > 0)
        {
            Init.FloorTrialCacheId = Cache->CacheId;
            Init.RuntimePuzzleCacheAwards.Add(Init.FloorTrialCacheId,
                GirlSavior::Puzzles::TieredSideAwards(FixedPuzzleAwards, IsValid(FixedPuzzle), TrialTier));
        }
    }
    const bool bHasWeaponFind = !WeaponPickupSourceId.IsNone() && !bResourceReplay;
    Init.WeaponPickupSourceId = bHasWeaponFind ? WeaponPickupSourceId : NAME_None;
    Init.RewardWeaponId = bResourceReplay ? NAME_None : RewardWeaponId;
    Init.ResourceGathering = ResourceGathering;
    Init.ResourceGatheringFinalCacheId = ResourceGatheringFinalCache.IsValid() ? ResourceGatheringFinalCache->CacheId : NAME_None;
    for (const AGirlSaviorLootCache* Cache : LootCaches)
    {
        Init.CacheDefinitions.Add(Cache->CacheId, Cache->CacheDefinition.Get());
        if (const auto* Challenge = SideChallenges.FindByPredicate([Cache](const auto& Row) { return Row.Reward.Get() == Cache; }))
        {
            auto& Awards = Init.RuntimePuzzleCacheAwards.Add(Cache->CacheId);
            if (Challenge->IsBattle())
            {
                const bool bSupport = FixedPuzzleAwards.ContainsByPredicate([](const auto& Row)
                    { return Row.MaterialId == TEXT("EchoThread") || Row.MaterialId == TEXT("ResonancePrism"); });
                Awards.Add({bSupport ? FName(TEXT("ResonancePrism")) : FName(TEXT("HardenedCore")), 2});
                if (Challenge->Role == TEXT("SpurMiniBoss"))
                {
                    Awards.Add({bSupport ? FName(TEXT("EchoThread")) : FName(TEXT("TwilightAlloyShard")), 4});
                    Awards.Sort([](const auto& A, const auto& B) { return A.MaterialId.LexicalLess(B.MaterialId); });
                }
            }
            else if (Challenge->TieredRewardLevel())
            {
                Awards = GirlSavior::Puzzles::TieredSideAwards(FixedPuzzleAwards, IsValid(FixedPuzzle), Challenge->TieredRewardLevel());
            }
            else { Awards = GirlSavior::Puzzles::GetTableSideAwards(FixedPuzzleAwards, IsValid(FixedPuzzle)); }
        }
        if (IsFixedPuzzleRewardCache(Cache))
        {
            if (bUsesRuntimePuzzleLoot)
            {
                const bool bPlates = IsValid(FixedSidePuzzle) && Cache == FixedSidePuzzle->RewardCache;
                Init.RuntimePuzzleCacheAwards.Add(Cache->CacheId, bPlates ? RuntimeSidePuzzleAwards : FixedPuzzleAwards);
            }
            else
            {
                Init.PuzzleCacheId = Cache->CacheId;
                Init.PuzzleCacheAwards = FixedPuzzleAwards;
            }
        }
        if (Cache->bRequiresObjective && bHasWeaponFind)
        {
            Init.WeaponGatedCacheIds.Add(Cache->CacheId);
        }
        else if (Cache->bRequiresObjective && !RescueHeroineId.IsNone())
        {
            Init.RescueGatedCacheIds.Add(Cache->CacheId);
        }
        else if (Cache->bRequiresObjective && !HuntTargetInstanceId.IsNone())
        {
            Init.HuntGatedCacheIds.Add(Cache->CacheId);
        }
    }
}

void AGirlSaviorExpeditionRoute::BindLoot(UGirlSaviorExpeditionLootComponent& InLoot)
{
    check(InLoot.HasActiveRun());
    if (Loot.IsValid())
    {
        Loot->OnRunLootStateReplaced.RemoveAll(this);
    }
    Loot = &InLoot;
    if (IsValid(FixedPuzzle) || IsValid(FixedSidePuzzle) || !ResourceGathering.ObjectiveId.IsNone())
    {
        InLoot.OnRunLootStateReplaced.AddUObject(this, &AGirlSaviorExpeditionRoute::RefreshLootPresentation);
    }
    RefreshLootPresentation();
}

void AGirlSaviorExpeditionRoute::RefreshLootPresentation()
{
    if (const auto* BoundLoot = Loot.Get(); BoundLoot && BoundLoot->HasActiveRun())
    {
        if (IsValid(FixedPuzzle) && IsValid(FixedPuzzle->RewardCache))
        {
            FixedPuzzle->ApplySolvedState(BoundLoot->IsPuzzleCacheUnlocked(FixedPuzzle->RewardCache->CacheId));
            FixedPuzzle->SetRewardClaimed(BoundLoot->IsCacheOpened(FixedPuzzle->RewardCache->CacheId));
        }
        if (IsValid(FixedSidePuzzle) && IsValid(FixedSidePuzzle->RewardCache))
        {
            FixedSidePuzzle->ApplySolvedState(BoundLoot->IsPuzzleCacheUnlocked(FixedSidePuzzle->RewardCache->CacheId));
        }
        RefreshSidePuzzlePreview();
        if (IsValid(PersonalRequestPickup))
        {
            PersonalRequestPickup->SetPickupCollected(BoundLoot->HasPersonalRequestItem());
        }
        if (IsValid(WeaponPickup))
        {
            WeaponPickup->SetPickupCollected(bResourceReplay || !GetPendingWeaponId().IsNone());
        }
        for (AGirlSaviorLootCache* Cache : LootCaches)
        {
            if (IsValid(Cache))
            {
                if (IsValid(Cache->CacheDefinition))
                {
                    // A side battle shares a reward definition with puzzles, but has its own seal.
                    const bool bGuarded = SideChallenges.ContainsByPredicate([Cache](const auto& Row)
                        { return Row.Reward.Get() == Cache && Row.IsBattle(); });
                    const bool bSupplies = SideChallenges.ContainsByPredicate([Cache](const auto& Row)
                        { return Row.Reward.Get() == Cache && Row.Role == TEXT("ThreeChests"); });
                    Cache->TryInstallChestVisual(BoundLoot->GetRunId(), bSupplies ? EGirlSaviorChestStyle::Supply
                        : bGuarded ? EGirlSaviorChestStyle::Sealed : Cache->CacheDefinition->ChestStyle);
                }
                Cache->ApplyOpenedVisual(BoundLoot->IsCacheOpened(Cache->CacheId), false);
            }
        }
        if (auto* Gate = ResourceGatheringFinalGate.Get())
        {
            const bool bOpen = IsObjectiveComplete();
            if (Gate->IsOpen() != bOpen)
            {
                Gate->SetOpen(bOpen);
            }
            RefreshNavigationCues();
        }
    }
}

FName AGirlSaviorExpeditionRoute::GetPendingWeaponId() const
{
    if (bOutcomeFinalized || bResourceReplay)
    {
        return NAME_None;
    }
    if (const auto* BoundLoot = Loot.Get())
    {
        return BoundLoot->GetCollectedWeaponId(WeaponPickupSourceId);
    }
    return LegacyPendingWeaponFind ? LegacyPendingWeaponFind->DefinitionId : NAME_None;
}

bool AGirlSaviorExpeditionRoute::IsRequiredEnemy(const AGirlSaviorEnemyCharacter& Enemy) const
{
    return GateIndexByRequiredEnemy.Contains(&Enemy) || (!bHuntObjectiveComplete && IsMarkedHuntTarget(Enemy));
}

bool AGirlSaviorExpeditionRoute::IsMarkedHuntTarget(const AGirlSaviorEnemyCharacter& Enemy) const
{
    return BoundHuntTarget.HasSameIndexAndSerialNumber(TWeakObjectPtr<const AGirlSaviorEnemyCharacter>(&Enemy));
}

bool AGirlSaviorExpeditionRoute::CanCompleteHuntTargetKill(const AGirlSaviorEnemyCharacter& Enemy) const
{
    return !bHuntObjectiveComplete && IsMarkedHuntTarget(Enemy) && HasValidHuntActors() && !HuntGate->IsOpen()
        && Encounter.IsValid() && Encounter->GetRunState() == EGirlSaviorRunState::Active;
}

void AGirlSaviorExpeditionRoute::ApplyCommittedHuntTargetKill()
{
    check(HuntGate.IsValid() && !bHuntObjectiveComplete);
    bHuntObjectiveComplete = true;
    HuntGate->SetOpen(true);
}

bool AGirlSaviorExpeditionRoute::HasValidHuntActors() const
{
    return HuntTargetInstanceId.IsNone() || (HuntArena.IsValid() && HuntGate.IsValid()
        && (bHuntObjectiveComplete || BoundHuntTarget.IsValid()) && IsValid(EarlyExtraction) && IsValid(FinalExtraction));
}

void AGirlSaviorExpeditionRoute::NotifyRequiredEnemyKilled(const AGirlSaviorEnemyCharacter& Enemy)
{
    int32 GateIndex = INDEX_NONE;
    if (!Encounter.IsValid() || Encounter->GetRunState() != EGirlSaviorRunState::Active
        || !GateIndexByRequiredEnemy.RemoveAndCopyValue(&Enemy, GateIndex))
    {
        return;
    }
    FProgressionGate& Gate = ProgressionGates[GateIndex];
    if (--Gate.RemainingEnemies == 0)
    {
        if (AGirlSaviorCombatDoor* Door = Gate.Door.Get())
        {
            Door->SetOpen(true);
        }
        Encounter->TryAwardCompletedObjectiveExperience();
    }
}

AGirlSaviorCombatEncounter* AGirlSaviorExpeditionRoute::GetBoundEncounter() const
{
    return Encounter.Get();
}

bool AGirlSaviorExpeditionRoute::CanHeroInteract(const AGirlSaviorCharacter& Hero) const
{
    if (Encounter.IsValid() && Encounter->IsPassageEncounter() && !Encounter->IsPassageGameplayReleased()) return false;
    return Encounter.IsValid() && Encounter->GetRunState() == EGirlSaviorRunState::Active
        && Encounter->GetCampRunId().IsValid() && !bOutcomeFinalized && Encounter->GetHero() == &Hero
        && Hero.IsLocallyControlled() && Hero.GetDamageReceiver()->IsAlive() && !GetWorld()->IsPaused();
}

bool AGirlSaviorExpeditionRoute::CanOpenLootBag(const AGirlSaviorCharacter& Hero) const
{
    const auto* BoundLoot = Loot.Get();
    return BoundLoot && BoundLoot->HasActiveRun() && CanHeroInteract(Hero);
}

bool AGirlSaviorExpeditionRoute::AreProgressionGatesOpen() const
{
    return !ProgressionGates.ContainsByPredicate([](const FProgressionGate& Gate)
    {
        return Gate.RemainingEnemies > 0 || !Gate.Door.IsValid() || !Gate.Door->IsOpen();
    });
}

bool AGirlSaviorExpeditionRoute::IsObjectiveComplete() const
{
    if (!Reconnaissance.ObjectiveId.IsNone())
    {
        return SurveyedLandmarkCount == 2;
    }
    if (!ResourceGathering.ObjectiveId.IsNone())
    {
        return GetResourceGatheringTargetCount() == 2;
    }
    if (!HuntTargetInstanceId.IsNone())
    {
        return bHuntObjectiveComplete;
    }
    if (!RescueHeroineId.IsNone())
    {
        return RescuePhase == EGirlSaviorRescuePhase::Evacuated;
    }
    return (bResourceReplay || bCombatClear) ? AreProgressionGatesOpen() : !GetPendingWeaponId().IsNone();
}

int32 AGirlSaviorExpeditionRoute::GetResourceGatheringTargetCount() const
{
    const auto* BoundLoot = Loot.Get();
    return BoundLoot ? BoundLoot->GetResourceGatheringTargetCount() : 0;
}

int32 AGirlSaviorExpeditionRoute::GetDefeatedRequiredEnemyCount() const
{
    int32 Remaining = 0;
    for (const auto& Gate : ProgressionGates)
    {
        Remaining += Gate.RemainingEnemies;
    }
    return GetRequiredEnemyCount() - Remaining;
}

bool AGirlSaviorExpeditionRoute::IsPointAvailable(const AGirlSaviorExpeditionInteractionPoint& Point) const
{
    if (&Point == EarlyExtraction)
    {
        return true;
    }
    if (&Point == PersonalRequestPickup)
    {
        const auto* BoundLoot = Loot.Get();
        return BoundLoot && BoundLoot->HasActiveRun() && !BoundLoot->HasPersonalRequestItem();
    }
    if (&Point == WeaponPickup)
    {
        return !bResourceReplay && GetPendingWeaponId().IsNone() && AreProgressionGatesOpen();
    }
    if (&Point == RescuePortal)
    {
        return RescuePhase == EGirlSaviorRescuePhase::AwaitingActivation;
    }
    if (&Point == FinalExtraction)
    {
        return IsObjectiveComplete() && (ResourceGathering.ObjectiveId.IsNone()
            || (ResourceGatheringFinalGate.IsValid() && ResourceGatheringFinalGate->IsOpen()))
            && (Reconnaissance.ObjectiveId.IsNone() || (ReconnaissanceFinalGate.IsValid() && ReconnaissanceFinalGate->IsOpen()));
    }
    if (&Point == FixedReconnaissanceRoute.FirstLandmark || &Point == FixedReconnaissanceRoute.SecondLandmark)
    {
        return &Point == GetNextReconnaissanceLandmark();
    }
    if (const auto* Hearth = Cast<AGirlSaviorExpeditionCampfire>(&Point))
    {
        return FindCampfireBySource(Point.SourceId) == Hearth && Encounter.IsValid() && Hearth->CanIgnite(*Encounter.Get());
    }
    if (const auto* Cache = Cast<AGirlSaviorLootCache>(&Point))
    {
        const auto* BoundLoot = Loot.Get();
        const auto* Challenge = SideChallenges.FindByPredicate([Cache](const auto& Entry) { return Entry.Reward.Get() == Cache; });
        return BoundLoot && BoundLoot->HasActiveRun() && !BoundLoot->IsCacheOpened(Cache->CacheId)
            && (Cache != FloorTrialReward.Get() || IsTrapTrialRewardAvailable())
            && (Cache != ResourceGatheringSharedCache.Get() || GetResourceGatheringTargetCount() == 1)
            && (!Challenge || !Challenge->TieredRewardLevel() || (Challenge->IsRewardReady() && !Cache->IsHidden()))
            && (!Challenge || Challenge->Role != TEXT("ThreeChests") || !Cache->IsHidden())
            && (!FixedSidePuzzle || Cache != FixedSidePuzzle->RewardCache || (FixedSidePuzzle->IsRewardReady() && !Cache->IsHidden()))
            && ((!IsFixedPuzzleRewardCache(Cache) && !Challenge) || BoundLoot->IsPuzzleCacheUnlocked(Cache->CacheId))
            && (!Cache->bRequiresObjective || IsObjectiveComplete());
    }
    if (SideChallenges.ContainsByPredicate([&Point](const auto& Row) { return Row.ActionIndex(&Point) != INDEX_NONE; }))
    {
        return true;
    }
    if (IsValid(FixedPuzzle) && FixedPuzzle->OwnsPoint(Point))
    {
        return !FixedPuzzle->GetActionPrompt(Point).IsEmpty();
    }
    if (IsValid(FixedSidePuzzle) && FixedSidePuzzle->OwnsPoint(Point))
    {
        return !FixedSidePuzzle->GetActionPrompt(Point).IsEmpty();
    }
    return false;
}

AGirlSaviorExpeditionInteractionPoint* AGirlSaviorExpeditionRoute::FindNearestAvailablePoint(
    const AGirlSaviorCharacter& Hero) const
{
    AGirlSaviorExpeditionInteractionPoint* Nearest = nullptr;
    double BestDistanceSquaredCm = TNumericLimits<double>::Max();
    // The first candidate wins ties at identical distance.
    const auto Consider = [&](AGirlSaviorExpeditionInteractionPoint* Point)
    {
        const auto* Hearth = Cast<AGirlSaviorExpeditionCampfire>(Point);
        if (IsValid(Point) && IsPointAvailable(*Point) && Point->IsPawnInReach(Hero)
            && (Point != RescuePortal || (IsHeroInRescueZone(Hero) && !Encounter->IsHeroProtected()))
            && (!Hearth || Hearth->IsHeroInsideBoundary(Hero)))
        {
            const double DistanceSquaredCm = FVector::DistSquared(Hero.GetActorLocation(), Point->GetActorLocation());
            if (DistanceSquaredCm < BestDistanceSquaredCm)
            {
                BestDistanceSquaredCm = DistanceSquaredCm;
                Nearest = Point;
            }
        }
    };
    for (AGirlSaviorExpeditionInteractionPoint* Point : {WeaponPickup.Get(), FinalExtraction.Get(), EarlyExtraction.Get(), RescuePortal.Get()})
    {
        Consider(Point);
    }
    for (auto* Hearth : GetCampfires())
    {
        Consider(Hearth);
    }
    for (const auto& Row : SideChallenges)
    {
        for (const auto& Action : Row.Actions) { Consider(Action.Get()); }
    }
    Consider(GetNextReconnaissanceLandmark());
    Consider(PersonalRequestPickup);
    for (AGirlSaviorExpeditionInteractionPoint* Point : GetFixedPuzzleActionPoints())
    {
        Consider(Point);
    }
    // The authored side room has overlapping Show and Hint approaches at the organ.
    if (IsValid(FixedSidePuzzle) && Nearest == FixedSidePuzzle->ShowPoint && IsValid(FixedSidePuzzle->HintPoint)
        && IsPointAvailable(*FixedSidePuzzle->HintPoint) && FixedSidePuzzle->HintPoint->IsPawnInReach(Hero))
    {
        return FixedSidePuzzle->HintPoint;
    }
    for (AGirlSaviorLootCache* Cache : LootCaches)
    {
        Consider(Cache);
    }
    return Nearest;
}

FGirlSaviorExpeditionInteractionView AGirlSaviorExpeditionRoute::GetInteractionView(const AGirlSaviorCharacter& Hero) const
{
    FGirlSaviorExpeditionInteractionView View;
    const auto* BoundEncounter = Encounter.Get();
    if (!BoundEncounter || BoundEncounter->GetHero() != &Hero || bOutcomeFinalized)
    {
        return View;
    }

    if (IsValid(PersonalRequestPickup) && Loot.IsValid())
    {
        View.PersonalRequestStatus = Loot->HasPersonalRequestItem()
            ? LOCTEXT("GatheringRingInBag", "Кольцо Лиоры в сумке. Вынесите его через любой выход.")
            : LOCTEXT("GatheringFindRing", "Просьба Лиоры · найдите медное кольцо на основном пути.");
    }
    const bool bObjectiveComplete = IsObjectiveComplete();
    const bool bGathering = !ResourceGathering.ObjectiveId.IsNone();
    const int32 GatheringTargetCount = bGathering ? GetResourceGatheringTargetCount() : 0;
    const bool bReconnaissance = !Reconnaissance.ObjectiveId.IsNone();
    if (bReconnaissance)
    {
        View.Objective = FText::Format(LOCTEXT("ReconnaissanceObjective", "Активируйте ориентиры · {0}/2"),
            FText::AsNumber(SurveyedLandmarkCount));
        if (bObjectiveComplete)
        {
            View.Objective = LOCTEXT("ReconnaissanceComplete", "Ориентиры активированы · 2/2");
            View.NextStep = Reconnaissance.TargetRegionId.IsNone()
                ? LOCTEXT("SurveyReturn", "Финальный выход открыт. Вернитесь в Лагерь.")
                : LOCTEXT("ExtractRegionMap", "Вынесите карту через любой выход.");
        }
    }
    else if (bGathering)
    {
        View.Objective = FText::Format(LOCTEXT("GatheringObjective", "Открыто отмеченных сундуков: {0}/2"),
            FText::AsNumber(GatheringTargetCount));
        View.NextStep = bObjectiveComplete
            ? LOCTEXT("GatheringComplete", "Финальный выход открыт. Можно вернуться через любой выход.")
            : GatheringTargetCount == 0 ? LOCTEXT("GatheringEarlyTarget", "Откройте отмеченный сундук у досрочного выхода.")
            : LOCTEXT("GatheringSharedTarget", "Найдите второй отмеченный сундук за развилкой.");
        if (bObjectiveComplete && Encounter.IsValid() && Encounter->IsPassageEncounter())
            View.NextStep = LOCTEXT("PassageComplete", "Оба сундука открыты. Вернитесь через любой выход.");
    }
    else if (!HuntTargetInstanceId.IsNone())
    {
        View.Objective = FText::Format(LOCTEXT("MarkedHuntObjective", "Цель охоты — {0}"), HuntTargetDisplayName);
        if (bObjectiveComplete)
        {
            View.NextStep = LOCTEXT("HuntReturnAfterKill", "Цель повержена. Финальный выход открыт.");
        }
        else
        {
            View.NextStep = HuntArena.IsValid() && HuntArena->ContainsPoint(Hero.GetActorLocation())
                ? LOCTEXT("DefeatHuntTarget", "Победите отмеченного врага.")
                : LOCTEXT("FindHuntArena", "Найдите арену охоты.");
        }
    }
    else if (!RescueHeroineId.IsNone())
    {
        if (bObjectiveComplete)
        {
            View.Objective = RescueCompletionText;
            View.NextStep = LOCTEXT("RescueNextStep", "Цель выполнена. Идите к финальному выходу.");
        }
        else if (RescuePhase == EGirlSaviorRescuePhase::AwaitingCommit)
        {
            View.Objective = LOCTEXT("RescueVerifying", "Подтверждаем эвакуацию");
            View.RescueCharge = FGirlSaviorRescueChargeView{GetRescueChargeFraction(), RescueChargeSeconds,
                RescueTargetSeconds, EGirlSaviorRescueChargeDisplayState::Verifying};
        }
        else if (RescuePhase == EGirlSaviorRescuePhase::Charging)
        {
            const bool bInZone = IsHeroInRescueZone(Hero);
            View.Objective = bInZone
                ? LOCTEXT("RescueCharging", "Оставайтесь в зоне до открытия портала")
                : LOCTEXT("RescuePaused", "Вернитесь в зону");
            View.RescueCharge = FGirlSaviorRescueChargeView{GetRescueChargeFraction(), RescueChargeSeconds,
                RescueTargetSeconds, bInZone ? EGirlSaviorRescueChargeDisplayState::ChargingInZone
                                             : EGirlSaviorRescueChargeDisplayState::ChargingOutsideZone};
        }
        else
        {
            View.Objective = RescueRoom.IsValid() && RescueRoom->ContainsPoint(Hero.GetActorLocation())
                ? LOCTEXT("RescueApproachPortal", "Активируйте портал")
                : LOCTEXT("RescueFindHeroine", "Найдите героиню");
        }
    }
    else if (bObjectiveComplete)
    {
        View.Objective = (bResourceReplay || bCombatClear)
            ? LOCTEXT("ResourceReplayObjective", "Соберите ресурсы и возвращайтесь")
            : LOCTEXT("ExtractObjective", "Вернитесь с оружием");
    }
    else if (AreProgressionGatesOpen())
    {
        View.Objective = LOCTEXT("FindObjective", "Найдите оружие");
    }
    else if (ProgressionGates.ContainsByPredicate([&Hero](const FProgressionGate& Gate)
    {
        return Gate.RemainingEnemies > 0 && Gate.CombatRoom.IsValid()
            && Gate.CombatRoom->ContainsPoint(Hero.GetActorLocation());
    }))
    {
        View.Objective = LOCTEXT("ClearObjective", "Зачистите зал");
    }
    else
    {
        View.Objective = LOCTEXT("ReachObjective", "Пройдите к боевому залу");
    }
    View.Status = InteractionStatus;
    if (!CanHeroInteract(Hero) || ExtractionRequest.IsSet())
    {
        return View;
    }

    const AGirlSaviorExpeditionInteractionPoint* Point = FindNearestAvailablePoint(Hero);
    if (Point)
    {
        if (Point == FloorTrialReward.Get())
        {
            // The chest pose carries this interaction in the room.
            View.Prompt = FText::GetEmpty();
        }
        else if (Point == GetNextReconnaissanceLandmark())
        {
            View.Prompt = LOCTEXT("ActivateLandmark", "Активировать ориентир");
        }
        else if (Point == PersonalRequestPickup)
        {
            View.Prompt = LOCTEXT("PickupCopperRing", "Подобрать медное кольцо Лиоры");
        }
        else if (Point == RescuePortal)
        {
            View.Prompt = LOCTEXT("ActivateRescuePortal", "Активировать портал эвакуации");
        }
        else if (Point->IsA<AGirlSaviorExpeditionCampfire>())
        {
            View.Prompt = LOCTEXT("IgniteCampfire", "Зажечь костёр");
        }
        else if (Point == WeaponPickup)
        {
            View.Prompt = FText::Format(LOCTEXT("PickupPrompt", "Подобрать {0}"), RewardWeaponName);
        }
        else if (const auto* Row = SideChallenges.FindByPredicate([Point](const auto& Entry)
            { return Entry.ActionIndex(Point) != INDEX_NONE; }))
        {
            if (!Row->IsBattle() && Row->IsThreatPreviewActive(*BoundEncounter,Hero))
            {
                View.Status = LOCTEXT("ChestThreat", "× Сначала разберитесь с врагами");
            }
            else
            {
                View.Prompt = Row->Prompt(Row->ActionIndex(Point));
                View.Status = Row->Status();
            }
        }
        else if (IsValid(FixedPuzzle) && FixedPuzzle->OwnsPoint(*Point))
        {
            View.Prompt = FixedPuzzle->GetActionPrompt(*Point);
            View.Status = FixedPuzzle->GetActionStatus(*Point, Hero);
        }
        else if (IsValid(FixedSidePuzzle) && FixedSidePuzzle->OwnsPoint(*Point))
        {
            View.Prompt = FixedSidePuzzle->GetActionPrompt(*Point);
            View.Status = FixedSidePuzzle->GetActionStatus(*Point, Hero);
        }
        else if (const auto* Cache = Cast<AGirlSaviorLootCache>(Point))
        {
            View.Prompt = Cache == ResourceGatheringEarlyCache.Get() || Cache == ResourceGatheringSharedCache.Get()
                ? LOCTEXT("OpenGatheringTarget", "Открыть отмеченный сундук")
                : Cache == ResourceGatheringFinalCache.Get() ? LOCTEXT("OpenGatheringFinal", "Открыть финальный сундук")
                : LOCTEXT("OpenCache", "Открыть сундук");
            const auto* Challenge = SideChallenges.FindByPredicate([Cache](const auto& Row) { return Row.Reward.Get() == Cache; });
            if (!Challenge || !Challenge->TieredRewardLevel())
            {
                View.Status = Challenge && Challenge->Role == TEXT("ThreeChests")
                    ? LOCTEXT("NicheSupplies", "Припасы из тайника") : Cache->CacheDefinition->DisplayName;
            }
        }
        else
        {
            View.Prompt = LOCTEXT("ExtractPrompt", "Вернуться с добычей");
            const bool bInterim = Point == EarlyExtraction && !bObjectiveComplete;
            if (bInterim) View.Status = LOCTEXT("UnfinishedObjective", "Цель не выполнена");
            if (Encounter->IsPassageEncounter() && Loot.IsValid() && (Point == EarlyExtraction || Point == FinalExtraction))
            {
                View.bTerminalPassage = !bInterim;
                const auto& Bag = Loot->GetBagState();
                int64 Units = 0;
                TArray<FText> Items;
                TArray<FName> MaterialIds;
                Bag.MaterialCounts.GetKeys(MaterialIds);
                MaterialIds.Sort(FNameLexicalLess());
                for (const auto Id : MaterialIds)
                {
                    const auto* Table = Loot->GetMaterialTable();
                    const auto* Material = Table ? Table->FindRow<FGirlSaviorMaterialRow>(Id, TEXT("Transfer"), false) : nullptr;
                    const int32 Count = Bag.MaterialCounts.FindChecked(Id);
                    Units += Count;
                    Items.Add(FText::Format(LOCTEXT("TransferCount", "{0} × {1}"),
                        Material ? Material->DisplayName : FText::FromName(Id), FText::AsNumber(Count)));
                }
                for (const auto& Find : Bag.IndividualFinds)
                {
                    if (bInterim && Find.FindKind != EGirlSaviorRunFindKind::RequestItem) continue;
                    ++Units;
                    Items.Add(Find.FindKind == EGirlSaviorRunFindKind::RequestItem ? LOCTEXT("RingCargo", "Медное кольцо")
                        : Find.FindKind == EGirlSaviorRunFindKind::RegionMap ? LOCTEXT("MapCargo", "Карта Пограничья")
                        : Find.DefinitionId == TEXT("Shotgun") ? LOCTEXT("ShotgunCargo", "Дробовик")
                        : LOCTEXT("RifleCargo", "Штурмовая винтовка"));
                }
                if (bInterim) View.EarlyDepositUnits = int32(FMath::Min<int64>(Units, MAX_int32));
                View.PassageTransferSummary = Items.IsEmpty() ? LOCTEXT("EmptyTransfer", "Нечего сдавать")
                    : FText::Join(LOCTEXT("TransferSeparator", " · "), Items);
            }
        }
    }
    else if (bReconnaissance && SurveyedLandmarkCount == 0 && IsValid(FixedReconnaissanceRoute.SecondLandmark)
        && FixedReconnaissanceRoute.SecondLandmark->IsPawnInReach(Hero))
    {
        View.Status = LOCTEXT("SurveyFirstLandmark", "Сначала активируйте первый ориентир.");
    }
    else if (bReconnaissance && SurveyedLandmarkCount > 0
        && ((IsValid(FixedReconnaissanceRoute.FirstLandmark) && FixedReconnaissanceRoute.FirstLandmark->IsPawnInReach(Hero))
            || (bObjectiveComplete && IsValid(FixedReconnaissanceRoute.SecondLandmark)
                && FixedReconnaissanceRoute.SecondLandmark->IsPawnInReach(Hero))))
    {
        View.Status = LOCTEXT("LandmarkSurveyed", "Ориентир активирован");
    }
    else if (!bObjectiveComplete)
    {
        if (bGathering && GatheringTargetCount == 0 && ResourceGatheringSharedCache.IsValid()
            && ResourceGatheringSharedCache->IsPawnInReach(Hero))
        {
            View.Status = LOCTEXT("GatheringReturnToEarlyCache", "Сначала откройте отмеченный сундук у досрочного выхода.");
        }
        else if (const auto* BoundLoot = Loot.Get(); BoundLoot && BoundLoot->HasActiveRun()
            && LootCaches.ContainsByPredicate([&](const AGirlSaviorLootCache* Cache)
            {
                return IsValid(Cache) && Cache->bRequiresObjective && !BoundLoot->IsCacheOpened(Cache->CacheId)
                    && Cache->IsPawnInReach(Hero);
            }))
        {
            View.Status = bGathering ? LOCTEXT("GatheringCacheLocked", "Финальный сундук откроется после двух отмеченных.")
                : !HuntTargetInstanceId.IsNone()
                ? LOCTEXT("HuntCacheLocked", "Сундук откроется после завершения охоты.")
                : !RescueHeroineId.IsNone()
                ? LOCTEXT("RescueCacheLocked", "Сундук закрыт. Сначала эвакуируйте героиню.")
                : (bResourceReplay || bCombatClear)
                ? LOCTEXT("ResourceCacheLocked", "Сундук закрыт. Сначала зачистите обязательные залы.")
                : LOCTEXT("CacheObjectivePending", "Сундук закрыт. Сначала подберите оружие.");
        }
        else if (IsValid(FinalExtraction) && FinalExtraction->IsPawnInReach(Hero))
        {
            View.Status = bReconnaissance ? LOCTEXT("ReconnaissanceExitLocked", "Финальный выход откроется после активации обоих ориентиров.")
                : bGathering ? LOCTEXT("GatheringExitLocked", "Финальный выход откроется после двух отмеченных сундуков.")
                : !HuntTargetInstanceId.IsNone()
                ? LOCTEXT("HuntExitLocked", "Финальный выход откроется после завершения охоты.")
                : (bResourceReplay || bCombatClear)
                ? LOCTEXT("ResourceExitLocked", "Сначала зачистите обязательные залы")
                : !RescueHeroineId.IsNone() ? LOCTEXT("RescueFirst", "Сначала эвакуируйте героиню")
                : LOCTEXT("PickupFirst", "Сначала подберите оружие");
        }
    }
    for (const auto* Hearth : GetCampfires())
    {
        if (!IsValid(Hearth) || !Hearth->IsBoundToCurrentRun(*BoundEncounter)
            || (!Hearth->IsHeroInsideBoundary(Hero) && !Hearth->IsPawnInReach(Hero)))
        {
            continue;
        }
        const auto Phase = Hearth->GetCampfirePhase();
        const double RemainingSeconds = Hearth->GetRemainingBurnSeconds();
        if (Phase == EGirlSaviorCampfirePhase::Burning && RemainingSeconds > 0.0
            && RemainingSeconds <= Hearth->FadeWarningSeconds)
        {
            View.CampfireFadeSeconds = FMath::CeilToInt64(RemainingSeconds);
        }
        View.bCampfireSpentNearby |= Phase == EGirlSaviorCampfirePhase::Spent;
    }
    if (!View.Prompt.IsEmpty())
    {
        const auto* Controller = Cast<AGirlSaviorPlayerController>(Hero.GetController());
        if (Controller && !Controller->GetExpeditionInteractionKeyText().IsEmpty())
        {
            View.Prompt = FText::Format(LOCTEXT("MappedInteractionPrompt", "{0} · {1}"),
                Controller->GetExpeditionInteractionKeyText(), View.Prompt);
        }
    }
    if (!Point)
    {
        for (const auto& Row : SideChallenges)
        {
            if (Row.Role == TEXT("ThreeChests") && Row.Reward.IsValid()
                && (!Row.bSolved || (Loot.IsValid() && !Loot->IsCacheOpened(Row.Reward->CacheId))))
            {
                const auto* Room = BoundEncounter->GetPhysicalHeroRoom();
                if (Room && Room->RoomId == Row.RoomId) { View.Status = Row.Status(); }
            }
        }
    }
    if (View.Status.IsEmpty() && IsValid(FixedPuzzle))
    {
        View.Status = FixedPuzzle->GetDoorRoomStatus(Hero);
    }
    if (View.Status.IsEmpty() && IsValid(FixedPuzzle) && GetWorld()->GetTimeSeconds() < PuzzleSolveStatusUntilSeconds)
    {
        if (const auto* Room = BoundEncounter->GetPhysicalHeroRoom(); Room && Room->RoomId == FixedPuzzle->RoomId)
        {
            View.Status = PuzzleSolveStatus;
        }
    }
    if (View.Status.IsEmpty() && IsValid(FixedSidePuzzle))
    {
        View.Status = FixedSidePuzzle->GetRoomStatus(Hero);
    }
    if (RescuePhase == EGirlSaviorRescuePhase::AwaitingCommit && !InteractionStatus.IsEmpty())
    {
        View.Status = InteractionStatus;
    }
    return View;
}

bool AGirlSaviorExpeditionRoute::CanCollectPersonalRequestItem(const AGirlSaviorCharacter& Hero) const
{
    return IsValid(PersonalRequestPickup) && CanHeroInteract(Hero) && !ExtractionRequest.IsSet()
        && IsPointAvailable(*PersonalRequestPickup) && PersonalRequestPickup->IsPawnInReach(Hero);
}

bool AGirlSaviorExpeditionRoute::TryInteract(AGirlSaviorCharacter& Hero, FText& OutError)
{
    OutError = FText::GetEmpty();
    if (!CanHeroInteract(Hero) || ExtractionRequest.IsSet() || Encounter->HasMandatoryExpeditionUpgradeChoice())
    {
        return false;
    }
    AGirlSaviorExpeditionInteractionPoint* Point = FindNearestAvailablePoint(Hero);
    if (!Point)
    {
        if (!Reconnaissance.ObjectiveId.IsNone() && SurveyedLandmarkCount == 0 && IsValid(FixedReconnaissanceRoute.SecondLandmark)
            && FixedReconnaissanceRoute.SecondLandmark->IsPawnInReach(Hero))
        {
            OutError = LOCTEXT("SurveyFirstLandmark", "Сначала активируйте первый ориентир.");
        }
        else if (ResourceGatheringSharedCache.IsValid() && ResourceGatheringSharedCache->IsPawnInReach(Hero)
            && GetResourceGatheringTargetCount() == 0)
        {
            OutError = LOCTEXT("GatheringReturnToEarlyCache", "Сначала откройте отмеченный сундук у досрочного выхода.");
        }
        return false;
    }

    if (Point == PersonalRequestPickup)
    {
        return Encounter->QueueCheckpointPersonalRequestItem(Hero);
    }
    if (Point == GetNextReconnaissanceLandmark())
    {
        return Encounter->QueueCheckpointReconnaissanceLandmark(Hero, *Point);
    }
    if (auto* Hearth = Cast<AGirlSaviorExpeditionCampfire>(Point))
    {
        const FGuid RunId = Encounter->GetCampRunId();
        const FName CampfireId = Hearth->SourceId;
        if (!Hearth->TryIgnite(*Encounter.Get()))
        {
            return false;
        }
        OnCampfireIgnited.Broadcast(RunId, CampfireId);
    }
    else if (Point == RescuePortal)
    {
        return Encounter->UsesLiveExpeditionCheckpoints()
            ? Encounter->QueueCheckpointRescueActivation(Hero) : BeginVerifiedRescueActivation(Hero);
    }
    else if (Point == WeaponPickup)
    {
        if (auto* BoundLoot = Loot.Get())
        {
            if (!BoundLoot->TryCollectWeapon(WeaponPickupSourceId, RewardWeaponId, OutError))
            {
                return false;
            }
        }
        else
        {
            LegacyPendingWeaponFind = FGirlSaviorRunFind{
                FGuid::NewGuid(), EGirlSaviorRunFindKind::Weapon, RewardWeaponId, WeaponPickupSourceId};
        }
        WeaponPickup->HideCollectedPickup();
        RefreshNavigationCues();
        InteractionStatus = LOCTEXT("WeaponInBag", "Оружие в сумке. Вернитесь в лагерь, чтобы открыть его.");
        Encounter->TryAwardCompletedObjectiveExperience();
    }
    else if (auto* Row = SideChallenges.FindByPredicate([Point](const auto& Entry) { return Entry.ActionIndex(Point) != INDEX_NONE; }))
    {
        if (!Row->IsBattle() && AGirlSaviorExpeditionPuzzle::HasThreatAtPuzzle(*Encounter.Get(),Hero))
        {
            if (auto* Gallery = Row->GalleryBoard.Get()) { Gallery->BlockForThreat(); }
            if (auto* Board = Row->MirrorBoard.Get()) { Board->ShowBlockedAction(Row->ActionIndex(Point)); }
            OutError = LOCTEXT("ChestThreat", "× Сначала разберитесь с врагами");
            return false;
        }
        if (!Loot.IsValid() || !Row->TryUse(Row->ActionIndex(Point), *Loot.Get())) { return false; }
        PendingSideCheckpointRoom = Row->RoomId;
        InteractionStatus = FText::GetEmpty();
    }
    else if (IsValid(FixedPuzzle) && FixedPuzzle->OwnsPoint(*Point))
    {
        auto* BoundLoot = Loot.Get();
        if (!BoundLoot || !FixedPuzzle->TryUsePuzzleAction(Point->SourceId, Hero, *BoundLoot, OutError))
        {
            return false;
        }
        if (FixedPuzzle->IsRunawayKey() && FixedPuzzle->HasCapturedKey())
        {
            PendingSideCheckpointRoom = FixedPuzzle->RoomId;
        }
        if (FixedPuzzle->IsSolved() || FixedPuzzle->HasCapturedKey())
        {
            PuzzleSolveStatus = OutError;
            PuzzleSolveStatusUntilSeconds = GetWorld()->GetTimeSeconds() + 3.0;
        }
        OutError = FText::GetEmpty();
    }
    else if (IsValid(FixedSidePuzzle) && FixedSidePuzzle->OwnsPoint(*Point))
    {
        auto* BoundLoot = Loot.Get();
        if (!BoundLoot || !FixedSidePuzzle->TryUsePuzzleAction(Point->SourceId, Hero, *BoundLoot, OutError))
        {
            return false;
        }
        OutError = FText::GetEmpty();
    }
    else if (auto* Cache = Cast<AGirlSaviorLootCache>(Point))
    {
        if (Cache == FloorTrialReward.Get())
        {
            return Encounter->TryCommitFloorTrialReward(Hero, *Cache, OutError);
        }
        if (Cache == ResourceGatheringSharedCache.Get())
        {
            if (!Encounter->QueueCheckpointResourceGatheringClaim(Hero, *Cache))
            {
                OutError = LOCTEXT("GatheringCommitUnavailable", "Подтверждение награды за сбор ресурсов недоступно.");
                return false;
            }
            OutError = FText::GetEmpty();
            return true;
        }
        auto* BoundLoot = Loot.Get();
        if (!BoundLoot || !BoundLoot->TryOpenCache(Cache->CacheId, OutError))
        {
            return false;
        }
        if ((IsValid(FixedPuzzle) && FixedPuzzle->IsRunawayKey() && Cache == FixedPuzzle->RewardCache)
            || SideChallenges.ContainsByPredicate([Cache](const auto& Entry) { return Entry.Reward.Get() == Cache; }))
        {
            PendingSideCheckpointRoom = Cache->RequiredRoomId;
        }
        if (FixedPuzzle && Cache == FixedPuzzle->RewardCache) { FixedPuzzle->SetRewardClaimed(true); }
        if (FixedSidePuzzle && Cache == FixedSidePuzzle->RewardCache) { FixedSidePuzzle->SetRewardClaimed(true); }
        Cache->ApplyOpenedVisual(true, true);
        RefreshSidePuzzlePreview();
        RefreshNavigationCues();
    }
    else
    {
        if (Encounter->IsPassageEncounter() && Point != EarlyExtraction && Point != FinalExtraction) return false;
        ExtractionRequest = FExtractionRequest{&Hero, Point, Encounter->GetCampRunId(), GFrameCounter};
    }
    return true;
}

bool AGirlSaviorExpeditionRoute::IsTrapTrialRewardAvailable() const
{
    const auto* Cache = FloorTrialReward.Get();
    const auto* Slime = RuntimeSlime.Get();
    const auto* Floor = RuntimeFloor.Get();
    const auto* SlipperyFloor = RuntimeSlipperyFloor.Get();
    return Cache && ((RuntimeRollingBoulder.IsValid() && !Cache->IsHidden() && RuntimeRollingBoulder->IsTrialRewardAvailable()
            && RuntimeRollingBoulder->Capture().RewardCacheId == Cache->CacheId)
        || (RuntimeDuckCurse.IsValid() && !Cache->IsHidden() && RuntimeDuckCurse->IsTrialRewardAvailable()
            && RuntimeDuckCurse->Capture().RewardCacheId == Cache->CacheId)
        || (SlipperyFloor && !Cache->IsHidden() && SlipperyFloor->IsTrialRewardAvailable()
            && SlipperyFloor->Capture().RewardCacheId == Cache->CacheId)
        || (Slime && !Cache->IsHidden() && Slime->IsTrialRewardAvailable()
            && Slime->Capture().RewardCacheId == Cache->CacheId)
        || (Floor && Floor->IsTrialRewardAvailable() && Floor->Capture().RewardCacheId == Cache->CacheId));
}

bool AGirlSaviorExpeditionRoute::TryStageFloorTrialReward(const AGirlSaviorCharacter& Hero,
    const AGirlSaviorLootCache& Cache, FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const
{
    const auto* BoundLoot = Loot.Get();
    if (!CanHeroInteract(Hero) || ExtractionRequest.IsSet() || &Cache != FloorTrialReward.Get()
        || !Cache.IsPawnInReach(Hero) || !IsTrapTrialRewardAvailable()
        || !BoundLoot || !BoundLoot->TryStageFloorTrialCacheClaim(Cache.CacheId, OutSnapshot))
    {
        OutError = LOCTEXT("FloorTrialRewardUnavailable", "Не удалось забрать содержимое сундука.");
        return false;
    }
    OutError = FText::GetEmpty();
    return true;
}

bool AGirlSaviorExpeditionRoute::TryApplyVerifiedFloorTrialReward(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    auto* Cache = FloorTrialReward.Get();
    auto* BoundLoot = Loot.Get();
    if (!Cache || !BoundLoot || BoundLoot->IsCacheOpened(Cache->CacheId))
    {
        return true;
    }

    const auto* PublishedCache = Checkpoint.Loot.Caches.Find(Cache->CacheId);
    if (!PublishedCache || !PublishedCache->bOpened)
    {
        return true;
    }
    const auto ApplyVerifiedClaim = [&](auto* Trap)
    {
        FGirlSaviorRuntimeCheckpointSideContent Expected;
        if (!Trap || !Trap->TryStageRewardClaim(Expected) || Expected.RewardCacheId != Cache->CacheId)
        {
            return false;
        }
        const auto* PublishedTrap = Checkpoint.Route.Runtime.SideContent.FindByPredicate([&Expected](const auto& Row)
            { return Row.RoomId == Expected.RoomId && Row.FamilyId == Expected.FamilyId; });
        return PublishedTrap
            && FGirlSaviorRuntimeCheckpointSideContent::StaticStruct()->CompareScriptStruct(&Expected, PublishedTrap, 0)
            && BoundLoot->TryApplyVerifiedFloorTrialCacheClaim(Checkpoint.MakeLiveLootSnapshot())
            && Trap->TryRestore(*PublishedTrap);
    };
    auto* Slime = RuntimeSlime.Get();
    const bool bSlimeClaim = Slime && Slime->Capture().RewardCacheId == Cache->CacheId;
    auto* SlipperyFloor = RuntimeSlipperyFloor.Get();
    const bool bSlipperyFloorClaim = SlipperyFloor && SlipperyFloor->Capture().RewardCacheId == Cache->CacheId;
    const bool bDuckClaim = RuntimeDuckCurse.IsValid() && RuntimeDuckCurse->Capture().RewardCacheId == Cache->CacheId;
    const bool bBoulderClaim = RuntimeRollingBoulder.IsValid() && RuntimeRollingBoulder->Capture().RewardCacheId == Cache->CacheId;
    const bool bApplied = bBoulderClaim ? ApplyVerifiedClaim(RuntimeRollingBoulder.Get())
        : bDuckClaim ? ApplyVerifiedClaim(RuntimeDuckCurse.Get())
        : bSlipperyFloorClaim ? ApplyVerifiedClaim(SlipperyFloor)
        : bSlimeClaim ? ApplyVerifiedClaim(Slime) : ApplyVerifiedClaim(RuntimeFloor.Get());
    if (!bApplied)
    {
        return false;
    }
    Cache->ApplyOpenedVisual(true, true);
    BoundLoot->PublishVerifiedFloorTrialCacheAward();
    return true;
}

AGirlSaviorExpeditionInteractionPoint* AGirlSaviorExpeditionRoute::GetNextReconnaissanceLandmark() const
{
    if (Reconnaissance.ObjectiveId.IsNone() || SurveyedLandmarkCount >= 2)
    {
        return nullptr;
    }
    return SurveyedLandmarkCount == 0 ? FixedReconnaissanceRoute.FirstLandmark.Get()
        : FixedReconnaissanceRoute.SecondLandmark.Get();
}

bool AGirlSaviorExpeditionRoute::CanStageReconnaissanceLandmark(const AGirlSaviorCharacter& Hero,
    const AGirlSaviorExpeditionInteractionPoint& Point, FGuid RunId) const
{
    return CanHeroInteract(Hero) && RunId == Encounter->GetCampRunId() && !ExtractionRequest.IsSet()
        && !Encounter->HasMandatoryExpeditionUpgradeChoice() && ReconnaissanceFinalGate.IsValid()
        && !ReconnaissanceFinalGate->IsOpen() && &Point == GetNextReconnaissanceLandmark()
        && Point.SourceId == (SurveyedLandmarkCount == 0 ? Reconnaissance.FirstLandmarkId : Reconnaissance.SecondLandmarkId)
        && FindNearestAvailablePoint(Hero) == &Point;
}

bool AGirlSaviorExpeditionRoute::TryApplyVerifiedReconnaissanceLandmark(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const int32 Count = Checkpoint.Objective.CurrentCount;
    auto* BoundLoot = Loot.Get();
    if (!Encounter.IsValid() || Checkpoint.RunId != Encounter->GetCampRunId() || Checkpoint.MissionId != MissionId
        || Checkpoint.Reconnaissance != Reconnaissance || Count < 1 || Count > 2 || Count != SurveyedLandmarkCount + 1
        || !IsValid(FixedReconnaissanceRoute.FirstLandmark) || !IsValid(FixedReconnaissanceRoute.SecondLandmark)
        || !ReconnaissanceFinalGate.IsValid() || !BoundLoot
        || (Count == 2 && !BoundLoot->TryApplyVerifiedReconnaissanceMap(Checkpoint.MakeLiveLootSnapshot())))
    {
        return false;
    }
    SurveyedLandmarkCount = Count;
    ApplyReconnaissancePresentation(true);
    return true;
}

void AGirlSaviorExpeditionRoute::ApplyReconnaissancePresentation(bool bPlayActivationCue)
{
    if (auto* Gate = ReconnaissanceFinalGate.Get())
    {
        Gate->SetOpen(SurveyedLandmarkCount == 2);
    }
    if (IsValid(FixedReconnaissanceRoute.FirstLandmark))
    {
        FixedReconnaissanceRoute.FirstLandmark->SetReconnaissanceSurveyed(SurveyedLandmarkCount >= 1,
            bPlayActivationCue && SurveyedLandmarkCount == 1);
    }
    if (IsValid(FixedReconnaissanceRoute.SecondLandmark))
    {
        FixedReconnaissanceRoute.SecondLandmark->SetReconnaissanceSurveyed(SurveyedLandmarkCount == 2,
            bPlayActivationCue && SurveyedLandmarkCount == 2);
    }
    RefreshNavigationCues();
}

bool AGirlSaviorExpeditionRoute::TryStageResourceGatheringCompletion(const AGirlSaviorCharacter& Hero,
    const AGirlSaviorLootCache& Cache, FGuid RunId, FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const
{
    const auto* BoundLoot = Loot.Get();
    if (!CanHeroInteract(Hero) || RunId != Encounter->GetCampRunId() || ExtractionRequest.IsSet()
        || Encounter->HasMandatoryExpeditionUpgradeChoice() || ResourceGatheringSharedCache.Get() != &Cache
        || Cache.CacheId != ResourceGathering.SharedTargetCacheId || !ResourceGatheringFinalGate.IsValid()
        || ResourceGatheringFinalGate->IsOpen() || !BoundLoot || FindNearestAvailablePoint(Hero) != &Cache)
    {
        OutError = LOCTEXT("InvalidGatheringClaim", "Отмеченный сундук недоступен для текущей вылазки.");
        return false;
    }
    FGirlSaviorRunLootSnapshot Candidate;
    if (!BoundLoot->TryStageResourceGatheringCompletion(Cache.CacheId, Candidate, OutError))
    {
        return false;
    }
    if (Candidate.RunId != RunId || Candidate.MissionId != MissionId)
    {
        OutError = LOCTEXT("GatheringClaimRunMismatch", "Награда за сбор ресурсов не совпадает с текущей вылазкой.");
        return false;
    }
    OutSnapshot = MoveTemp(Candidate);
    return true;
}

bool AGirlSaviorExpeditionRoute::TryApplyVerifiedResourceGatheringCompletion(const FGirlSaviorRunLootSnapshot& Snapshot)
{
    auto* BoundLoot = Loot.Get();
    auto* SharedCache = ResourceGatheringSharedCache.Get();
    auto* FinalGate = ResourceGatheringFinalGate.Get();
    if (!BoundLoot || !SharedCache || !FinalGate || FinalGate->IsOpen()
        || !BoundLoot->TryApplyVerifiedResourceGatheringCompletion(Snapshot))
    {
        return false;
    }

    FinalGate->SetOpen(true);
    SharedCache->ApplyOpenedVisual(true, true);
    RefreshNavigationCues();
    return true;
}

bool AGirlSaviorExpeditionRoute::CanStageCheckpointRescueActivation(const AGirlSaviorCharacter& Hero) const
{
    return CanHeroInteract(Hero) && !ExtractionRequest.IsSet() && IsValid(RescuePortal)
        && FindNearestAvailablePoint(Hero) == RescuePortal;
}

bool AGirlSaviorExpeditionRoute::BeginVerifiedRescueActivation(const AGirlSaviorCharacter& Hero)
{
    if (RescuePhase != EGirlSaviorRescuePhase::AwaitingActivation || !Encounter.IsValid()
        || Encounter->GetHero() != &Hero || !Hero.GetDamageReceiver()->IsAlive() || !HasValidRescueActors())
    {
        return false;
    }
    RescuePhase = EGirlSaviorRescuePhase::Charging;
    bRescueVisualHeroInChargeZone = IsHeroInRescueZone(Hero);
    RescuePortal->SetRescueVisualState(RescuePhase, bRescueVisualHeroInChargeZone);
    return true;
}

bool AGirlSaviorExpeditionRoute::TryBindRuntimeCampfire(AGirlSaviorExpeditionCampfire& Hearth, FName SourceId, FName RoomId)
{
    constexpr int32 MaxRuntimeCampfires = 2;
    if (Encounter.IsValid() || RuntimeCampfiresBySource.Num() + int32(Campfire != nullptr) >= MaxRuntimeCampfires
        || (Campfire && (Campfire == &Hearth || Campfire->SourceId == SourceId || Campfire->Boundary == Hearth.Boundary))
        || SourceId.IsNone() || RoomId.IsNone() || RuntimeCampfiresBySource.Contains(SourceId)
        || !IsValid(&Hearth) || Hearth.GetWorld() != GetWorld() || Hearth.SourceId != SourceId || !IsValid(Hearth.Boundary))
    {
        return false;
    }
    for (const auto& Entry : RuntimeCampfiresBySource)
    {
        const auto* ExistingHearth = Entry.Value.Hearth.Get();
        if (!ExistingHearth || Entry.Value.RoomId == RoomId || ExistingHearth == &Hearth
            || ExistingHearth->Boundary == Hearth.Boundary)
        {
            return false;
        }
    }
    RuntimeCampfiresBySource.Add(SourceId, FRuntimeCampfireBinding{RoomId, &Hearth});
    return true;
}

void AGirlSaviorExpeditionRoute::ClearRuntimeCampfireBindings()
{
    for (const auto& Entry : RuntimeCampfiresBySource)
    {
        if (auto* Hearth = Entry.Value.Hearth.Get())
        {
            Hearth->StopCampfire();
        }
    }
    RuntimeCampfiresBySource.Reset();
}

TArray<AGirlSaviorExpeditionCampfire*, TInlineAllocator<2>> AGirlSaviorExpeditionRoute::GetCampfires() const
{
    TArray<AGirlSaviorExpeditionCampfire*, TInlineAllocator<2>> Campfires;
    if (Campfire)
    {
        Campfires.Add(Campfire.Get());
    }
    TArray<FName, TInlineAllocator<2>> SourceIds;
    for (const auto& Entry : RuntimeCampfiresBySource)
    {
        SourceIds.Add(Entry.Key);
    }
    SourceIds.Sort(FNameLexicalLess());
    for (const FName SourceId : SourceIds)
    {
        // Keep missing rows so capture and restore fail closed after a bound actor disappears.
        Campfires.Add(FindCampfireBySource(SourceId));
    }
    return Campfires;
}

AGirlSaviorExpeditionCampfire* AGirlSaviorExpeditionRoute::FindCampfireBySource(FName SourceId) const
{
    if (IsValid(Campfire) && Campfire->SourceId == SourceId)
    {
        return Campfire.Get();
    }
    const auto* Binding = RuntimeCampfiresBySource.Find(SourceId);
    auto* Hearth = Binding ? Binding->Hearth.Get() : nullptr;
    return Hearth && Hearth->SourceId == SourceId ? Hearth : nullptr;
}

AGirlSaviorExpeditionCampfire* AGirlSaviorExpeditionRoute::FindCampfireByBoundary(const AGirlSaviorSafeArea& Boundary) const
{
    for (auto* Hearth : GetCampfires())
    {
        if (IsValid(Hearth) && Hearth->Boundary == &Boundary)
        {
            return Hearth;
        }
    }
    return nullptr;
}

FName AGirlSaviorExpeditionRoute::FindRuntimeCampfireRoomId(FName SourceId) const
{
    const auto* Binding = RuntimeCampfiresBySource.Find(SourceId);
    return Binding ? Binding->RoomId : NAME_None;
}

void AGirlSaviorExpeditionRoute::StopCampfire()
{
    if (IsValid(Campfire))
    {
        Campfire->StopCampfire();
    }
    for (const auto& Entry : RuntimeCampfiresBySource)
    {
        if (auto* Hearth = Entry.Value.Hearth.Get())
        {
            Hearth->StopCampfire();
        }
    }
    OnCampfireIgnited.Clear();
}

void AGirlSaviorExpeditionRoute::ClearGeneratedGatheringBinding()
{
    ClearRuntimeCampfireBindings();
    if (Loot.IsValid())
    {
        Loot->OnRunLootStateReplaced.RemoveAll(this);
    }
    if (const UWorld* World = GetWorld(); IsValid(PersonalRequestPickup) && World && !World->bIsTearingDown)
    {
        PersonalRequestPickup->Destroy();
    }
    PersonalRequestPickup = nullptr;
    ClearNavigationCues();
    NavigationWeaponRoomId = NavigationEarlyRoomId = NavigationFinalRoomId = NavigationForkRoomId = NavigationMergeRoomId = NAME_None;
    CheckpointBindings.Reset();
    CheckpointRoomsInSpecOrder.Reset();
    ExtractionRequest.Reset();
    Encounter.Reset();
    Loot.Reset();
    EntryRoom.Reset();
    ResourceGathering = {};
    ResourceGatheringEarlyCache.Reset();
    ResourceGatheringSharedCache.Reset();
    ResourceGatheringFinalCache.Reset();
    ResourceGatheringFinalGate.Reset();
    FixedResourceGatheringRoute = {};
}

void AGirlSaviorExpeditionRoute::EndPlay(EEndPlayReason::Type EndPlayReason)
{
    if (Loot.IsValid())
    {
        Loot->OnRunLootStateReplaced.RemoveAll(this);
    }
    CheckpointBindings.Reset();
    CheckpointRoomsInSpecOrder.Reset();
    ClearNavigationCues();
    StopCampfire();
    RuntimeCampfiresBySource.Reset();
    if (IsValid(PersonalRequestPickup) && EndPlayReason != EEndPlayReason::LevelTransition
        && EndPlayReason != EEndPlayReason::Quit)
    {
        PersonalRequestPickup->Destroy();
    }
    Super::EndPlay(EndPlayReason);
}

bool AGirlSaviorExpeditionRoute::IsHeroInRescueZone(const AGirlSaviorCharacter& Hero) const
{
    if (!IsValid(RescuePortal) || !IsValid(RescuePortal->InteractionVolume))
    {
        return false;
    }
    const auto& Volume = *RescuePortal->InteractionVolume;
    const FVector LocalCenter = Volume.GetComponentTransform().InverseTransformPosition(Hero.GetActorLocation());
    const FVector Extent = Volume.GetUnscaledBoxExtent();
    return FBox(-Extent, Extent).IsInsideOrOn(LocalCenter);
}

void AGirlSaviorExpeditionRoute::AdvanceRescue(const AGirlSaviorCharacter& Hero, float DeltaSeconds)
{
    if (RescuePhase != EGirlSaviorRescuePhase::Charging || !IsValid(RescuePortal))
    {
        return;
    }
    const bool bHeroInChargeZone = IsHeroInRescueZone(Hero);
    if (bHeroInChargeZone != bRescueVisualHeroInChargeZone)
    {
        bRescueVisualHeroInChargeZone = bHeroInChargeZone;
        RescuePortal->SetRescueVisualState(RescuePhase, bHeroInChargeZone);
    }
    if (!CanHeroInteract(Hero) || !bHeroInChargeZone || !FMath::IsFinite(DeltaSeconds) || DeltaSeconds <= 0.f)
    {
        return;
    }
    RescueChargeSeconds = FMath::Min(RescueTargetSeconds, RescueChargeSeconds + DeltaSeconds);
    if (RescueChargeSeconds >= RescueTargetSeconds)
    {
        RescuePhase = EGirlSaviorRescuePhase::AwaitingCommit;
        RescueFullFrame = GFrameCounter;
        RescuePortal->SetRescueVisualState(RescuePhase, false);
    }
}

bool AGirlSaviorExpeditionRoute::IsRescueCommitReady(const AGirlSaviorCharacter& Hero) const
{
    // Damage can still be dispatched after this tick in the frame that filled the portal.
    return RescuePhase == EGirlSaviorRescuePhase::AwaitingCommit && CanHeroInteract(Hero)
        && HasValidRescueActors() && GFrameCounter > RescueFullFrame
        && GetWorld()->GetTimeSeconds() >= NextRescueSaveAttemptAt;
}

void AGirlSaviorExpeditionRoute::ReportRescueSaveFailure(const FText& Error)
{
    InteractionStatus = Error.IsEmpty()
        ? LOCTEXT("RescueSaveUnavailable", "Не удалось подтвердить эвакуацию. Повторяем попытку.") : Error;
    NextRescueSaveAttemptAt = GetWorld()->GetTimeSeconds() + 0.5;
}

bool AGirlSaviorExpeditionRoute::HasValidRescueActors() const
{
    return RescuePhase == EGirlSaviorRescuePhase::None
        || (RescueRoom.IsValid() && IsValid(RescueRoom->Volume) && RescueDoor.IsValid() && IsValid(RescueDoor->Bounds)
            && IsAuthoredPoint(RescuePortal, GetWorld(), EGirlSaviorExpeditionInteractionKind::RescuePortal)
            && IsAuthoredPoint(EarlyExtraction, GetWorld(), EGirlSaviorExpeditionInteractionKind::EarlyExtraction)
            && IsAuthoredPoint(FinalExtraction, GetWorld(), EGirlSaviorExpeditionInteractionKind::FinalExtraction));
}

void AGirlSaviorExpeditionRoute::CompleteRescue()
{
    if (RescuePhase != EGirlSaviorRescuePhase::AwaitingCommit || !HasValidRescueActors())
    {
        return;
    }
    RescuePhase = EGirlSaviorRescuePhase::Evacuated;
    InteractionStatus = FText::GetEmpty();
    if (RescueDoor->IsOpen())
    {
        RefreshNavigationCues();
    }
    else
    {
        RescueDoor->SetOpen(true);
    }
    RescuePortal->SetRescueVisualState(RescuePhase, false);
}

void AGirlSaviorExpeditionRoute::PresentVerifiedEvacuation()
{
    if (RescuePhase == EGirlSaviorRescuePhase::Evacuated && !bPresentedVerifiedRescue && IsValid(RescuePortal))
    {
        bPresentedVerifiedRescue = true;
        RescuePortal->PlayVerifiedRescueVisual();
    }
}

bool AGirlSaviorExpeditionRoute::TakeReadyExtractionRequest(const AGirlSaviorCharacter& Hero,
    EGirlSaviorExpeditionInteractionKind& OutKind)
{
    if (!ExtractionRequest.IsSet() || GFrameCounter <= ExtractionRequest->InputFrame)
    {
        return false;
    }
    const FExtractionRequest Request = ExtractionRequest.GetValue();
    ExtractionRequest.Reset();
    const AGirlSaviorExpeditionInteractionPoint* Point = Request.Point.Get();
    if (!CanHeroInteract(Hero) || Request.Hero.Get() != &Hero || Request.RunId != Encounter->GetCampRunId()
        || !IsValid(Point) || !IsPointAvailable(*Point) || !Point->IsPawnInReach(Hero))
    {
        return false;
    }
    OutKind = Point->InteractionKind;
    return true;
}

void AGirlSaviorExpeditionRoute::FinalizeOutcome(EGirlSaviorExpeditionEnding Ending, int64 CreditedResourceUnits)
{
    if (bOutcomeFinalized)
    {
        return;
    }
    Outcome.bObjectiveCompleted = IsObjectiveComplete();
    Outcome.CreditedResourceUnits = CreditedResourceUnits;
    if (!GetPendingWeaponId().IsNone())
    {
        Outcome.WeaponStatus = Ending == EGirlSaviorExpeditionEnding::Defeated
            ? EGirlSaviorExpeditionWeaponOutcome::Lost : EGirlSaviorExpeditionWeaponOutcome::Extracted;
        Outcome.WeaponName = RewardWeaponName;
    }
    LegacyPendingWeaponFind.Reset();
    ExtractionRequest.Reset();
    bOutcomeFinalized = true;
}

void AGirlSaviorExpeditionRoute::RecordExtractionFailure()
{
    InteractionStatus = LOCTEXT("SaveFailed", "Не удалось сохранить добычу. Попробуйте вернуться ещё раз.");
}

#undef LOCTEXT_NAMESPACE
