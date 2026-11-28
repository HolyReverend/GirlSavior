#include "Expeditions/GirlSaviorExpeditionRoute.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/TriggerBox.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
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
        && IsValid(Point->InteractionVolume)
        && Point->InteractionVolume->GetScaledBoxExtent().GetMin() > 0.0;
}
}

AGirlSaviorExpeditionRoute::AGirlSaviorExpeditionRoute()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RouteRoot")));
}

bool AGirlSaviorExpeditionRoute::BindRoute(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorExpeditionSpec& Spec,
    const FGirlSaviorWeaponRow& RewardRow, FText& OutError)
{
    const UWorld* World = GetWorld();
    if (Encounter.IsValid() || InEncounter.GetWorld() != World || InEncounter.bWavesEnabled
        || Spec.Mode != EGirlSaviorExpeditionMode::WeaponSearch || MissionId.IsNone() || Spec.MissionId != MissionId
        || Spec.RewardWeaponId.IsNone() || RewardRow.DisplayName.IsEmptyOrWhitespace())
    {
        OutError = LOCTEXT("RouteIdentity", "Маршрут не соответствует выбранной оружейной вылазке.");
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
    if (Spec.Rooms.Num() < 2 || AuthoredRoomsById.Num() != Spec.Rooms.Num()
        || Spec.Rooms.Last().Rule != EGirlSaviorExpeditionRoomRule::RewardRoom)
    {
        OutError = LOCTEXT("RoomCount", "Набор комнат маршрута не соответствует заказу вылазки.");
        return false;
    }

    TArray<AGirlSaviorCombatRoom*> OrderedRooms;
    OrderedRooms.Reserve(Spec.Rooms.Num());
    for (const FGirlSaviorExpeditionRoomStep& Step : Spec.Rooms)
    {
        AGirlSaviorCombatRoom* Room = nullptr;
        if (!AuthoredRoomsById.RemoveAndCopyValue(Step.RoomId, Room))
        {
            OutError = FText::Format(LOCTEXT("MissingRoom", "В маршруте отсутствует комната «{0}»."),
                FText::FromName(Step.RoomId));
            return false;
        }
        OrderedRooms.Add(Room);
    }

    TArray<FProgressionGate> BoundGates;
    TMap<AGirlSaviorCombatRoom*, int32> GateIndexByRoom;
    TSet<AGirlSaviorCombatDoor*> LinkedDoors;
    for (int32 RoomIndex = 0; RoomIndex < OrderedRooms.Num(); ++RoomIndex)
    {
        AGirlSaviorCombatRoom* Room = OrderedRooms[RoomIndex];
        const bool bHasNextRoom = OrderedRooms.IsValidIndex(RoomIndex + 1);
        const EGirlSaviorExpeditionRoomRule Rule = Spec.Rooms[RoomIndex].Rule;
        const int32 ExpectedLinks = static_cast<int32>(RoomIndex > 0) + static_cast<int32>(bHasNextRoom);
        if (Room->Neighbors.Num() != ExpectedLinks || Rule > EGirlSaviorExpeditionRoomRule::RewardRoom
            || (bHasNextRoom && Rule == EGirlSaviorExpeditionRoomRule::RewardRoom))
        {
            OutError = FText::Format(LOCTEXT("UnexpectedRoomLinks", "Проверьте соседей и правило комнаты «{0}»."),
                FText::FromName(Room->RoomId));
            return false;
        }
        if (!bHasNextRoom)
        {
            continue;
        }

        AGirlSaviorCombatRoom* NextRoom = OrderedRooms[RoomIndex + 1];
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
        if ((bRequiresClearance && (!Door || Door->bStartsOpen || Door->IsOpen()))
            || (!bRequiresClearance && Door && (!Door->bStartsOpen || !Door->IsOpen())))
        {
            OutError = FText::Format(LOCTEXT("InvalidGate", "Проверьте исходное состояние двери комнаты «{0}»."),
                FText::FromName(Room->RoomId));
            return false;
        }
        if (bRequiresClearance)
        {
            GateIndexByRoom.Add(Room, BoundGates.Add({Room, Door, 0}));
        }
    }

    const AGirlSaviorCombatRoom* RewardRoom = OrderedRooms.Last();
    if (BoundGates.IsEmpty() || !IsValid(InEncounter.SafeArea) || !IsValid(InEncounter.SafeArea->SafeVolume)
        || InEncounter.SafeArea->GetWorld() != World
        || !IsAuthoredPoint(WeaponPickup, World, EGirlSaviorExpeditionInteractionKind::WeaponPickup)
        || !IsAuthoredPoint(EarlyExtraction, World, EGirlSaviorExpeditionInteractionKind::EarlyExtraction)
        || !IsAuthoredPoint(FinalExtraction, World, EGirlSaviorExpeditionInteractionKind::FinalExtraction)
        || !RewardRoom->ContainsPoint(WeaponPickup->GetActorLocation())
        || !RewardRoom->ContainsPoint(FinalExtraction->GetActorLocation())
        || RewardRoom->ContainsPoint(EarlyExtraction->GetActorLocation()))
    {
        OutError = LOCTEXT("InvalidInteractionPoints", "Проверьте боевые ворота, безопасную зону и точки подбора и выхода.");
        return false;
    }

    const FBox PickupBox = GetWorldBox(*WeaponPickup->InteractionVolume);
    const FBox EarlyBox = GetWorldBox(*EarlyExtraction->InteractionVolume);
    const FBox FinalBox = GetWorldBox(*FinalExtraction->InteractionVolume);
    const FBox SafeBox = GetWorldBox(*InEncounter.SafeArea->SafeVolume);
    if (PickupBox.Intersect(FinalBox) || PickupBox.Intersect(EarlyBox) || EarlyBox.Intersect(FinalBox)
        || SafeBox.Intersect(EarlyBox) || SafeBox.Intersect(FinalBox))
    {
        OutError = LOCTEXT("InteractionVolumeOverlap", "Разведите точки подбора и выхода и уберите выходы из безопасной зоны.");
        return false;
    }

    TMap<TWeakObjectPtr<const AGirlSaviorEnemyCharacter>, int32> BoundRequiredEnemies;
    TSet<AGirlSaviorEnemyCharacter*> AuthoredEnemies;
    TSet<EGirlSaviorEnemyRole> AuthoredEnemyRoles;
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
        for (AGirlSaviorCombatRoom* Room : OrderedRooms)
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
        AuthoredEnemies.Add(Enemy);
        AuthoredEnemyRoles.Add(Enemy->Definition->Role);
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
    if (bEmptyCombatRoom || !bEnemyRolesMatch)
    {
        OutError = LOCTEXT("EnemyRosterMismatch", "Проверьте врагов в обязательных боях и список противников вылазки.");
        return false;
    }

    Encounter = &InEncounter;
    EntryRoom = OrderedRooms[0];
    ProgressionGates = MoveTemp(BoundGates);
    GateIndexByRequiredEnemy = MoveTemp(BoundRequiredEnemies);
    RewardWeaponId = Spec.RewardWeaponId;
    RewardWeaponName = RewardRow.DisplayName;
    WeaponPickup->SetPickupMesh(RewardRow.Presentation.HeldMesh.Get());
    OutError = FText::GetEmpty();
    return true;
}

bool AGirlSaviorExpeditionRoute::IsRequiredEnemy(const AGirlSaviorEnemyCharacter& Enemy) const
{
    return GateIndexByRequiredEnemy.Contains(&Enemy);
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
    }
}

bool AGirlSaviorExpeditionRoute::CanHeroInteract(const AGirlSaviorCharacter& Hero) const
{
    return Encounter.IsValid() && Encounter->GetRunState() == EGirlSaviorRunState::Active
        && Encounter->GetCampRunId().IsValid() && !bOutcomeFinalized && Encounter->GetHero() == &Hero
        && Hero.IsLocallyControlled() && Hero.GetDamageReceiver()->IsAlive();
}

bool AGirlSaviorExpeditionRoute::AreProgressionGatesOpen() const
{
    return !ProgressionGates.ContainsByPredicate([](const FProgressionGate& Gate)
    {
        return Gate.RemainingEnemies > 0 || !Gate.Door.IsValid() || !Gate.Door->IsOpen();
    });
}

bool AGirlSaviorExpeditionRoute::IsPointAvailable(const AGirlSaviorExpeditionInteractionPoint& Point) const
{
    if (&Point == EarlyExtraction)
    {
        return true;
    }
    if (&Point == WeaponPickup)
    {
        return PendingWeaponId.IsNone() && AreProgressionGatesOpen();
    }
    return &Point == FinalExtraction && !PendingWeaponId.IsNone();
}

const AGirlSaviorExpeditionInteractionPoint* AGirlSaviorExpeditionRoute::FindNearestAvailablePoint(
    const AGirlSaviorCharacter& Hero) const
{
    const AGirlSaviorExpeditionInteractionPoint* Nearest = nullptr;
    double BestDistanceSquaredCm = TNumericLimits<double>::Max();
    // The first candidate wins ties at identical distance.
    for (const AGirlSaviorExpeditionInteractionPoint* Point : {WeaponPickup.Get(), FinalExtraction.Get(), EarlyExtraction.Get()})
    {
        if (IsValid(Point) && IsPointAvailable(*Point) && Point->IsPawnInReach(Hero))
        {
            const double DistanceSquaredCm = FVector::DistSquared(Hero.GetActorLocation(), Point->GetActorLocation());
            if (DistanceSquaredCm < BestDistanceSquaredCm)
            {
                BestDistanceSquaredCm = DistanceSquaredCm;
                Nearest = Point;
            }
        }
    }
    return Nearest;
}

FGirlSaviorExpeditionInteractionView AGirlSaviorExpeditionRoute::GetInteractionView(const AGirlSaviorCharacter& Hero) const
{
    FGirlSaviorExpeditionInteractionView View;
    if (!Encounter.IsValid() || Encounter->GetHero() != &Hero || bOutcomeFinalized)
    {
        return View;
    }

    if (!PendingWeaponId.IsNone())
    {
        View.Objective = LOCTEXT("ExtractObjective", "Вернитесь с оружием");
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
        if (Point == WeaponPickup)
        {
            View.Prompt = FText::Format(LOCTEXT("PickupPrompt", "E · Подобрать {0}"), RewardWeaponName);
        }
        else
        {
            View.Prompt = LOCTEXT("ExtractPrompt", "E · Вернуться с добычей");
            if (Point == EarlyExtraction && PendingWeaponId.IsNone())
            {
                View.Status = LOCTEXT("UnfinishedObjective", "Цель не выполнена");
            }
        }
    }
    else if (IsValid(FinalExtraction) && FinalExtraction->IsPawnInReach(Hero) && PendingWeaponId.IsNone())
    {
        View.Status = LOCTEXT("PickupFirst", "Сначала подберите оружие");
    }
    return View;
}

bool AGirlSaviorExpeditionRoute::TryInteract(AGirlSaviorCharacter& Hero, FText& OutError)
{
    OutError = FText::GetEmpty();
    if (!CanHeroInteract(Hero) || ExtractionRequest.IsSet())
    {
        return false;
    }
    const AGirlSaviorExpeditionInteractionPoint* Point = FindNearestAvailablePoint(Hero);
    if (!Point)
    {
        return false;
    }

    if (Point == WeaponPickup)
    {
        PendingWeaponId = RewardWeaponId;
        WeaponPickup->HideCollectedPickup();
        InteractionStatus = LOCTEXT("WeaponInBag", "Оружие в сумке. Вернитесь в лагерь, чтобы открыть его.");
    }
    else
    {
        ExtractionRequest = FExtractionRequest{&Hero, Point, Encounter->GetCampRunId(), GFrameCounter};
    }
    return true;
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

void AGirlSaviorExpeditionRoute::CompleteExtraction(EGirlSaviorExpeditionInteractionKind Kind)
{
    if (bOutcomeFinalized)
    {
        return;
    }
    const bool bExtractedWeapon = !PendingWeaponId.IsNone();
    Outcome = {Kind, bExtractedWeapon,
        bExtractedWeapon ? EGirlSaviorExpeditionWeaponOutcome::Extracted : EGirlSaviorExpeditionWeaponOutcome::None,
        bExtractedWeapon ? RewardWeaponName : FText::GetEmpty()};
    PendingWeaponId = NAME_None;
    ExtractionRequest.Reset();
    bOutcomeFinalized = true;
}

void AGirlSaviorExpeditionRoute::RecordExtractionFailure()
{
    InteractionStatus = LOCTEXT("SaveFailed", "Не удалось сохранить находку. Попробуйте вернуться ещё раз.");
}

void AGirlSaviorExpeditionRoute::RecordDefeat()
{
    if (bOutcomeFinalized)
    {
        return;
    }
    const bool bLostWeapon = !PendingWeaponId.IsNone();
    Outcome = {{}, bLostWeapon,
        bLostWeapon ? EGirlSaviorExpeditionWeaponOutcome::Lost : EGirlSaviorExpeditionWeaponOutcome::None,
        bLostWeapon ? RewardWeaponName : FText::GetEmpty()};
    PendingWeaponId = NAME_None;
    ExtractionRequest.Reset();
    bOutcomeFinalized = true;
}

#undef LOCTEXT_NAMESPACE
