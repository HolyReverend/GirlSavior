#if UE_BUILD_DEVELOPMENT && !WITH_EDITOR

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionResultsWidget.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/Button.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRoomModule.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "UObject/Package.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

DEFINE_LOG_CATEGORY_STATIC(LogGatheringPackageProbe, Log, All);

namespace
{
namespace ResourceGatheringPackageVerification
{
const FName StartingMission(TEXT("ResourceGathering.Weapon"));
const FName BorderlandMission(TEXT("ResourceGathering.Borderland"));
const FName BorderlandRegion(TEXT("Abyss.Borderland"));
const FName BorderlandSurvey(TEXT("Reconnaissance.Borderland"));
// The regional catalog retains the same cache IDs and rewards in a separate mission and map.
const FName Objective(TEXT("ResourceGathering.OpenMarkedCaches"));
const FName EarlyCache(TEXT("ResourceGathering.Cache.Early"));
const FName SharedCache(TEXT("ResourceGathering.Cache.Shared"));
const FName FinalCache(TEXT("ResourceGathering.Cache.Final"));
const FName Shard(TEXT("TwilightAlloyShard"));
const FName Building(TEXT("BuildingMaterials"));
const FName Core(TEXT("HardenedCore"));
const FName MountingAssembly(TEXT("MountingAssembly"));
const FName SupportThread(TEXT("EchoThread"));
const FName SupportPrism(TEXT("ResonancePrism"));
const TCHAR* CampMap = TEXT("/Game/Maps/TestMaps/CampPrototype");
const TCHAR* GatheringMap = TEXT("/Game/Maps/TestMaps/ResourceGathering");
const TCHAR* GeneratedGatheringMap = TEXT("/Game/Maps/TestMaps/ResourceGatheringGenerated");
const TCHAR* GeneratedBorderlandMap = TEXT("/Game/Maps/TestMaps/ResourceGatheringBorderlandGenerated");

using FMaterials = TMap<FName, int32>;

FMaterials EarlyMaterials()
{
    return {{Shard, 2}, {Building, 4}};
}

FMaterials CompleteMaterials()
{
    return {{Shard, 6}, {Building, 10}, {Core, 2}, {MountingAssembly, 1}};
}

FMaterials FullMaterials(FName Unique)
{
    FMaterials Materials = CompleteMaterials();
    Materials[Shard] += 4;
    ++Materials[Core];
    Materials.Add(SupportThread, 4);
    Materials.Add(SupportPrism, 1);
    Materials.Add(Unique, 1);
    return Materials;
}

FMaterials CreditWarehouse(FMaterials Warehouse, const FMaterials& Credits)
{
    for (const auto& Entry : Credits)
    {
        Warehouse.FindOrAdd(Entry.Key) += Entry.Value;
    }
    return Warehouse;
}

FName SavedDraw(const FGirlSaviorExpeditionCheckpoint& Checkpoint)
{
    const auto* Cache = Checkpoint.Loot.Caches.Find(FinalCache);
    if (!Cache || Cache->bOpened || Cache->ResolvedAwards.Num() != 5)
    {
        return NAME_None;
    }
    const auto* Unique = Cache->ResolvedAwards.FindByPredicate([](const auto& Award)
        { return Award.MaterialId != Shard && Award.MaterialId != Core
            && Award.MaterialId != SupportThread && Award.MaterialId != SupportPrism && Award.Count == 1; });
    return Unique ? Unique->MaterialId : NAME_None;
}

bool Result(const FString& Phase, bool bPassed, const FString& Detail)
{
    UE_LOG(LogGatheringPackageProbe, Display, TEXT("18D GATHERING RESULT %s phase=%s %s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"), *Phase, *Detail);
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("ResourceGatheringPackageProbe"));
    return false;
}

bool StagePawn(AGirlSaviorCharacter& Hero, FVector Position)
{
    Position.Z = Hero.GetActorLocation().Z;
    Hero.GetCharacterMovement()->StopMovementImmediately();
    return Hero.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
}

bool StageInteraction(AGirlSaviorCharacter& Hero, const AGirlSaviorExpeditionInteractionPoint& Point)
{
    return Point.InteractionVolume && StagePawn(Hero, Point.InteractionVolume->GetComponentLocation())
        && Point.IsPawnInReach(Hero);
}

bool SendEnter()
{
    if (!FSlateApplication::IsInitialized())
    {
        return false;
    }
    const FKeyEvent Event(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
    FSlateApplication::Get().ProcessKeyDownEvent(Event);
    FSlateApplication::Get().ProcessKeyUpEvent(Event);
    return true;
}

bool LeaveEntryShelter(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
    const AGirlSaviorCombatRoom& Entry)
{
    const FVector Origin = Hero.GetActorLocation();
    const auto* Capsule = Hero.GetCapsuleComponent();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GatheringLeaveShelter), false, &Hero);
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    const auto Channel = Capsule->GetCollisionObjectType();
    for (int32 Distance = 150; Distance <= 1800; Distance += 150)
    {
        for (int32 Angle = 0; Angle < 360; Angle += 45)
        {
            const FVector Destination = Origin + FVector::ForwardVector.RotateAngleAxis(Angle, FVector::UpVector) * Distance;
            if (Entry.ContainsPoint(Destination)
                && !Encounter.CrossesSafeAreaWithCapsule(Destination, Destination, Radius, HalfHeight)
                && !Hero.GetWorld()->OverlapBlockingTestByChannel(Destination, FQuat::Identity, Channel,
                    FCollisionShape::MakeCapsule(Radius, HalfHeight), Query, Responses))
            {
                return StagePawn(Hero, Destination);
            }
        }
    }
    return false;
}

const FGirlSaviorRoomConnection* FindConnection(const AGirlSaviorRoomConnectionLayout& Layout, FName From, FName To)
{
    return Layout.Connections.FindByPredicate([From, To](const auto& Connection)
    {
        return (Connection.First.RoomInstanceId == From && Connection.Second.RoomInstanceId == To)
            || (Connection.First.RoomInstanceId == To && Connection.Second.RoomInstanceId == From);
    });
}

bool GetSeamLocations(const AGirlSaviorRoomConnectionLayout& Layout, const FGirlSaviorRoomConnection& Seam,
    FName From, FVector (&Locations)[2])
{
    if (Seam.First.RoomInstanceId != From && Seam.Second.RoomInstanceId != From)
    {
        return false;
    }
    const bool bFirstIsSource = Seam.First.RoomInstanceId == From;
    const FGirlSaviorRoomOpeningRef Endpoints[] = {bFirstIsSource ? Seam.First : Seam.Second,
        bFirstIsSource ? Seam.Second : Seam.First};
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto& Endpoint = Endpoints[Index];
        const auto* Module = Layout.Rooms.FindByPredicate([&Endpoint](const auto& Room)
            { return Room && Room->RoomInstanceId == Endpoint.RoomInstanceId; });
        if (!Module)
        {
            return false;
        }
        const auto* Opening = (*Module)->Openings.FindByPredicate([&Endpoint](const auto& Item)
            { return Item.OpeningId == Endpoint.OpeningId; });
        if (!Opening)
        {
            return false;
        }
        Locations[Index] = (*Module)->GetActorTransform().TransformPosition(Opening->EntryTransformLocal.GetLocation());
    }
    return true;
}

// A generated approach can contain several rooms and a dead-end branch before the fork.
// Follow the admitted arches so the first post-claim checkpoint is the one the player crosses.
TArray<FName> RoomsAfterEarlyHubThroughFork(const AGirlSaviorRoomConnectionLayout& Layout,
    const FGirlSaviorFixedResourceGatheringRouteBindings& Bindings)
{
    TArray<FName> Queue{Bindings.ForkRoomId};
    TMap<FName, FName> TowardFork;
    TowardFork.Add(Bindings.ForkRoomId, NAME_None);
    for (int32 Index = 0; Index < Queue.Num(); ++Index)
    {
        const FName Current = Queue[Index];
        if (Current == Bindings.EarlyHubRoomId)
        {
            TArray<FName> Path;
            for (FName Next = TowardFork.FindChecked(Current); !Next.IsNone(); Next = TowardFork.FindChecked(Next))
            {
                Path.Add(Next);
            }
            return Path;
        }
        for (const auto& Seam : Layout.Connections)
        {
            if (Seam.InsertKind != EGirlSaviorRoomInsert::Arch) { continue; }
            const FName Neighbor = Seam.First.RoomInstanceId == Current ? Seam.Second.RoomInstanceId
                : Seam.Second.RoomInstanceId == Current ? Seam.First.RoomInstanceId : NAME_None;
            if (!Neighbor.IsNone() && !TowardFork.Contains(Neighbor))
            {
                TowardFork.Add(Neighbor, Current);
                Queue.Add(Neighbor);
            }
        }
    }
    return {};
}

bool AppendUniqueArchPath(const AGirlSaviorRoomConnectionLayout& Layout, FName DestinationRoomId, TArray<FName>& Rooms)
{
    while (Rooms.Last() != DestinationRoomId && Rooms.Num() < Layout.Rooms.Num())
    {
        const FName Current = Rooms.Last();
        const FName Previous = Rooms[Rooms.Num() - 2];
        FName Next;
        for (const auto& Seam : Layout.Connections)
        {
            const FName Candidate = Seam.First.RoomInstanceId == Current ? Seam.Second.RoomInstanceId
                : Seam.Second.RoomInstanceId == Current ? Seam.First.RoomInstanceId : NAME_None;
            if (!Candidate.IsNone() && Candidate != Previous)
            {
                if (!Next.IsNone() || Rooms.Contains(Candidate) || Seam.InsertKind != EGirlSaviorRoomInsert::Arch)
                {
                    return false;
                }
                Next = Candidate;
            }
        }
        if (Next.IsNone())
        {
            return false;
        }
        Rooms.Add(Next);
    }
    return Rooms.Last() == DestinationRoomId;
}

bool BuildBranchPath(const AGirlSaviorRoomConnectionLayout& Layout,
    const FGirlSaviorFixedResourceGatheringRouteBindings& Bindings, bool bRiskBranch, TArray<FName>& OutRooms)
{
    OutRooms = RoomsAfterEarlyHubThroughFork(Layout, Bindings);
    if (OutRooms.IsEmpty()) { return false; }
    OutRooms.Add(bRiskBranch ? Bindings.RiskBranchRoomId : Bindings.QuietBranchRoomId);
    if (!AppendUniqueArchPath(Layout, Bindings.MergeRoomId, OutRooms) || OutRooms.Contains(Bindings.SharedCacheRoomId))
    {
        return false;
    }
    // At the merge, the other branch is a valid exit. Follow the admitted shared continuation past that junction.
    TArray<FName> SharedRooms{Bindings.MergeRoomId};
    if (FindConnection(Layout, Bindings.MergeRoomId, Bindings.SharedCacheRoomId))
    {
        OutRooms.Add(Bindings.SharedCacheRoomId);
        return true;
    }
    for (const auto& Seam : Layout.Connections)
    {
        const FName Neighbor = Seam.First.RoomInstanceId == Bindings.MergeRoomId ? Seam.Second.RoomInstanceId
            : Seam.Second.RoomInstanceId == Bindings.MergeRoomId ? Seam.First.RoomInstanceId : NAME_None;
        if (Neighbor.IsNone() || OutRooms.Contains(Neighbor) || Seam.InsertKind != EGirlSaviorRoomInsert::Arch)
        {
            continue;
        }
        TArray<FName> Candidate{Bindings.MergeRoomId, Neighbor};
        if (AppendUniqueArchPath(Layout, Bindings.SharedCacheRoomId, Candidate))
        {
            if (SharedRooms.Num() > 1)
            {
                return false;
            }
            SharedRooms = MoveTemp(Candidate);
        }
    }
    OutRooms.Append(SharedRooms.GetData() + 1, SharedRooms.Num() - 1);
    return OutRooms.Last() == Bindings.SharedCacheRoomId;
}

bool CheckSeamSweeps(const AGirlSaviorCharacter& Hero, const FVector (&Sides)[2], const AActor* ExpectedBlocker)
{
    const auto* Capsule = Hero.GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GatheringSeam), false, &Hero);
    auto GeometryResponses = Capsule->GetCollisionResponseToChannels();
    GeometryResponses.SetResponse(ECC_Pawn, ECR_Ignore);
    const FCollisionResponseParams Responses(GeometryResponses);
    const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    // The marker is at the actor's rest height. Lift the query capsule off the floor before testing horizontal clearance.
    const FVector FloorClearance(0, 0, 2.5);
    for (int32 Index = 0; Index < 2; ++Index)
    {
        FHitResult Hit;
        const bool bBlocked = Hero.GetWorld()->SweepSingleByChannel(Hit, Sides[Index] + FloorClearance, Sides[1 - Index] + FloorClearance,
            FQuat::Identity, Capsule->GetCollisionObjectType(), Shape, Query, Responses);
        if (ExpectedBlocker ? (!bBlocked || Hit.GetActor() != ExpectedBlocker) : bBlocked)
        {
            UE_LOG(LogGatheringPackageProbe, Warning, TEXT("Seam collision side=%d start=%s end=%s hit=%s component=%s overlap=%d expected=%s"),
                Index, *Sides[Index].ToString(), *Sides[1 - Index].ToString(), *GetNameSafe(Hit.GetActor()),
                *GetNameSafe(Hit.GetComponent()), Hit.bStartPenetrating, *GetNameSafe(ExpectedBlocker));
            return false;
        }
    }
    return true;
}

bool CheckGate(const AGirlSaviorRoomConnectionLayout& Layout, const FGirlSaviorRoomConnection& Seam,
    const AGirlSaviorCombatDoor& Gate, const AGirlSaviorCharacter& Hero, bool bExpectedOpen)
{
    FVector Sides[2];
    return Gate.IsOpen() == bExpectedOpen && GetSeamLocations(Layout, Seam, Seam.First.RoomInstanceId, Sides)
        && CheckSeamSweeps(Hero, Sides, bExpectedOpen ? nullptr : &Gate);
}

enum class EGatheringStep
{
    Camp, Arrival, Early, EarlyExit, EarlyReport, EarlyAcknowledged, BeforeFork, SavedFirst,
    Branch, Shared, SavedFull, FinalCache, FinalExit, FinalReport, ReportAcknowledged
};

class FResourceGatheringPackageProbe
{
public:
    FResourceGatheringPackageProbe(FString InPhase, FString InPath, bool bInRiskBranch, bool bInGenerated, bool bInBorderland)
        : Phase(MoveTemp(InPhase)), WitnessPath(MoveTemp(InPath)), bRiskBranch(bInRiskBranch),
          bGenerated(bInGenerated), bBorderland(bInBorderland), Mission(bBorderland ? BorderlandMission : StartingMission),
          bCampRun(Phase == TEXT("CampEarly") || Phase == TEXT("CampFull"))
    {
    }

    bool ReadHandoff()
    {
        FString Line;
        TArray<FString> Fields;
        if (!FFileHelper::LoadFileToString(Line, *WitnessPath))
        {
            return false;
        }
        Line.TrimStartAndEndInline();
        Line.ParseIntoArray(Fields, TEXT("|"), false);
        if (Fields.Num() != (bBorderland ? 8 : 7) || Fields[0] != (Phase == TEXT("Complete") ? TEXT("Seed")
            : Phase == TEXT("Extract") ? TEXT("Complete") : TEXT("Extract"))
            || !FGuid::Parse(Fields[1], CampaignId) || !FGuid::Parse(Fields[2], RunId)
            || !FGuid::Parse(Fields[3], OperationId) || !LexTryParseString(Generation, *Fields[4])
            || !LexTryParseString(ReportCount, *Fields[6]))
        {
            return false;
        }
        Draw = FName(*Fields[5]);
        if (bBorderland)
        {
            TArray<FString> Entries;
            Fields[7].ParseIntoArray(Entries, TEXT(","), true);
            for (const FString& Entry : Entries)
            {
                FString Material;
                FString Quantity;
                int32 Count = 0;
                if (!Entry.Split(TEXT("="), &Material, &Quantity) || Material.IsEmpty()
                    || !LexTryParseString(Count, *Quantity) || Count <= 0 || WarehouseBefore.Contains(FName(*Material)))
                {
                    return false;
                }
                WarehouseBefore.Add(FName(*Material), Count);
            }
        }
        else
        {
            WarehouseBefore = EarlyMaterials();
        }
        return CampaignId.IsValid() && RunId.IsValid() && OperationId.IsValid() && Generation > 0 && !Draw.IsNone();
    }

    bool Tick(float)
    {
        if (FPlatformTime::Seconds() > Deadline)
        {
            return Fail(TEXT("TIMEOUT"));
        }
        for (const auto& Context : GEngine->GetWorldContexts())
        {
            auto* World = Context.World();
            if (!World || World->WorldType != EWorldType::Game || !World->HasBegunPlay() || World->bIsTearingDown)
            {
                continue;
            }

            auto* Controller = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
            auto* Hero = Controller ? Cast<AGirlSaviorCharacter>(Controller->GetPawn()) : nullptr;
            auto* Instance = World->GetGameInstance();
            auto* Campaign = Instance ? Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            auto* Session = Instance ? Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>() : nullptr;
            if (!Hero || !Campaign || !Session || !Campaign->GetCommittedCampaignState())
            {
                continue;
            }
            if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(Controller))
            {
                return World->GetPackage()->GetName() == CampMap
                    ? TickCamp(*World, *Camp, *Campaign, *Session) : Fail(TEXT("UNEXPECTED_CAMP_MAP"));
            }
            const TCHAR* ExpectedMap = bBorderland ? GeneratedBorderlandMap : (bGenerated ? GeneratedGatheringMap : GatheringMap);
            if (World->GetPackage()->GetName() != ExpectedMap)
            {
                return Fail(FString::Printf(TEXT("UNEXPECTED_MAP %s"), *World->GetPackage()->GetName()));
            }
            TActorIterator<AGirlSaviorCombatEncounter> Encounter(World);
            auto* Route = Encounter ? Encounter->GetBoundExpeditionRoute() : nullptr;
            if (Route && Encounter->GetHero() == Hero)
            {
                return TickGathering(*World, *Hero, **Encounter, *Route, *Campaign, *Session);
            }
        }
        return true;
    }

private:
    bool Fail(const FString& Detail) const
    {
        return Result(Phase, false, FString::Printf(TEXT("step=%d %s"), static_cast<int32>(Step), *Detail));
    }

    void Log(const FString& Detail) const
    {
        UE_LOG(LogGatheringPackageProbe, Display, TEXT("18D GATHERING STEP phase=%s %s"), *Phase, *Detail);
    }

    bool MatchesExpectedRoute(const FGirlSaviorExpeditionCheckpoint& Checkpoint,
        const AGirlSaviorRoomConnectionLayout& Layout, const FGirlSaviorExpeditionLaunch* Admitted) const
    {
        const auto& Route = Checkpoint.Route;
        if (!bGenerated)
        {
            return Route.Assembly.Catalog.IsNull();
        }
        const auto& Assembly = Route.Assembly;
        if (!Admitted || !IsValid(Admitted->AssemblyCatalog)
            || Assembly.Catalog != GirlSavior::ExpeditionAssembly::GetCatalogSaveKey(Admitted->AssemblyCatalog)
            || Assembly.Profile != EGirlSaviorExpeditionSelectionProfile::ResourceGathering || Assembly.bAuthoredFallback
            || !Route.IsRuntimeGenerated() || !Assembly.ShapeId.IsNone() || Assembly.GridStepCm <= 0.0 || Route.Rooms.Num() != Layout.Rooms.Num()
            || Route.Connections.Num() != Layout.Connections.Num())
        {
            return false;
        }
        for (const auto& Room : Route.Rooms)
        {
            const auto* Module = Layout.Rooms.FindByPredicate([&Room](const auto& Entry)
                { return Entry && Entry->RoomInstanceId == Room.RoomId; });
            const FVector ExpectedCenter(Room.GridCenter.X * Assembly.GridStepCm, Room.GridCenter.Y * Assembly.GridStepCm, 0.0);
            if (!Module || (*Module)->TemplateId != Room.TemplateId || !(*Module)->GetActorLocation().Equals(ExpectedCenter, 0.1)
                || !FMath::IsNearlyZero(FMath::FindDeltaAngleDegrees((*Module)->GetActorRotation().Yaw,
                    Room.YawQuarterTurns * 90.0), 0.1))
            {
                return false;
            }
        }
        return !Route.Connections.ContainsByPredicate([&Layout](const auto& Connection)
        {
            const auto* Live = FindConnection(Layout, Connection.First.RoomInstanceId, Connection.Second.RoomInstanceId);
            return !Live || Live->ConnectionId != Connection.ConnectionId || Live->InsertKind != Connection.InsertKind
                || Live->First != Connection.First || Live->Second != Connection.Second;
        });
    }

    void LogLayout(const FGirlSaviorExpeditionCheckpoint& Checkpoint, const AGirlSaviorRoomConnectionLayout& Layout) const
    {
        const auto& Assembly = Checkpoint.Route.Assembly;
        Log(FString::Printf(TEXT("ADMITTED_LAYOUT kind=%s run=%s seed=%d profile=%s requested=%d actual=%d rooms=%d marker=%s room=%s connection=%s catalog=%s catalogRevision=%d"),
            bGenerated ? TEXT("generated") : TEXT("authored"), *Checkpoint.RunId.ToString(), Assembly.Seed,
            *Checkpoint.Route.Runtime.ProfileId.ToString(), Assembly.RequestedPathLength, Assembly.PathLength, Layout.Rooms.Num(),
            *Checkpoint.Marker.MarkerId.ToString(), *Checkpoint.Marker.RoomId.ToString(), *Checkpoint.Marker.ConnectionId.ToString(),
            *Assembly.Catalog.ToString(), Assembly.CatalogRevision));
        for (const AGirlSaviorExpeditionRoomModule* Module : Layout.Rooms)
        {
            const auto* Record = Checkpoint.Route.Rooms.FindByPredicate([Module](const auto& Room)
                { return Module->RoomInstanceId == Room.RoomId; });
            Log(FString::Printf(TEXT("LAYOUT_ROOM room=%s center=%s yaw=%.0f wave=%s"), *Module->RoomInstanceId.ToString(),
                *Module->GetActorLocation().ToString(), Module->GetActorRotation().Yaw,
                Record ? *Record->WaveProfile.ToString() : TEXT("None")));
        }
        for (const auto& Seam : Layout.Connections)
        {
            Log(FString::Printf(TEXT("LAYOUT_SEAM seam=%s from=%s/%s to=%s/%s"),
                *Seam.ConnectionId.ToString(), *Seam.First.RoomInstanceId.ToString(), *Seam.First.OpeningId.ToString(),
                *Seam.Second.RoomInstanceId.ToString(), *Seam.Second.OpeningId.ToString()));
        }
    }

    bool SaveHandoff(UGirlSaviorCampaignSaveSubsystem& Campaign, FGuid Operation, int32 Receipts)
    {
        FString Line = FString::Printf(TEXT("%s|%s|%s|%s|%lld|%s|%d"),
            *Phase, *Campaign.GetCampaignId().ToString(), *RunId.ToString(), *Operation.ToString(),
            Campaign.GetGeneration(), *Draw.ToString(), Receipts);
        if (bBorderland)
        {
            TArray<FString> Entries;
            for (const auto& Entry : WarehouseBefore)
            {
                Entries.Add(FString::Printf(TEXT("%s=%d"), *Entry.Key.ToString(), Entry.Value));
            }
            Entries.Sort();
            Line += TEXT("|");
            Line += FString::Join(Entries, TEXT(","));
        }
        if (!FFileHelper::SaveStringToFile(Line, *WitnessPath))
        {
            return Fail(TEXT("HANDOFF_WRITE_FAILED"));
        }
        return Result(Phase, true, Line);
    }

    bool VerifyReceipt(const FGirlSaviorExpeditionReceipt& Receipt, bool bFull) const
    {
        const auto& Request = Receipt.Report.Request;
        const auto& Goal = Request.Objective;
        const auto& Experience = Request.Experience.EarnedExperience;
        return Receipt.bHasFullReport && Receipt.RunId == RunId && Request.RunId == RunId
            && Receipt.MissionId == Mission && Request.MissionId == Mission
            && Request.RunType == EGirlSaviorExpeditionResultRunType::ResourceGathering
            && Request.Ending == (bFull ? EGirlSaviorExpeditionEnding::FinalExit : EGirlSaviorExpeditionEnding::EarlyExit)
            && Goal.ObjectiveId == Objective && Goal.Kind == EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches
            && Goal.CurrentCount == (bFull ? 2 : 1) && Goal.TargetCount == 2 && Goal.bCompleted == bFull
            && Experience.ObjectiveExperience == (bFull ? 30 : 0)
            && Receipt.ResourceCredits.OrderIndependentCompareEqual(
                bFull ? (bCampRun ? CompleteMaterials() : FullMaterials(Draw)) : EarlyMaterials());
    }

    bool TickCamp(UWorld& World, AGirlSaviorCampPlayerController& Camp, UGirlSaviorCampaignSaveSubsystem& Campaign,
        UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        const auto Page = Camp.GetCurrentPage();
        const auto& State = *Campaign.GetCommittedCampaignState();
        const auto* Pending = Campaign.GetPendingExpeditionResult();
        if (bBorderland && (!Campaign.UsesIsolatedCampaignStorage() || !State.UnlockedRegionIds.Contains(BorderlandRegion)
            || !State.ExpeditionReceipts.ContainsByPredicate([](const auto& Receipt)
                { return Receipt.MissionId == BorderlandSurvey && Receipt.bHasFullReport
                    && Receipt.Report.Request.RunType == EGirlSaviorExpeditionResultRunType::Reconnaissance
                    && Receipt.Report.NewlyUnlockedRegionId == BorderlandRegion; })))
        {
            return Fail(TEXT("BORDERLAND_REQUIRES_VERIFIED_SURVEY_DELIVERY"));
        }
        if (Page == EGirlSaviorCampPage::CampEntryStatus)
        {
            return SendEnter() || Fail(TEXT("CAMP_ENTRY_STATUS_KEY_FAILED"));
        }
        const bool bReadingColdReport = Phase == TEXT("Report") && Step == EGatheringStep::Camp;
        if (Step == EGatheringStep::EarlyReport || Step == EGatheringStep::FinalReport || bReadingColdReport)
        {
            if (Page != EGirlSaviorCampPage::Results)
            {
                return true;
            }
            const auto* Widget = Cast<UGirlSaviorExpeditionResultsWidget>(Camp.GetModalWidget());
            const bool bFull = Step != EGatheringStep::EarlyReport;
            const int32 ExpectedReceipts = bReadingColdReport ? ReportCount : ReportCount + 1;
            if (!Pending || !Widget || !Widget->IsInViewport() || !Widget->HasRequiredControls()
                || !VerifyReceipt(*Pending, bFull) || State.GetActiveExpeditionCheckpoint()
                || State.ExpeditionReceipts.Num() != ExpectedReceipts)
            {
                return Fail(TEXT("PENDING_REPORT_MISMATCH"));
            }
            if (bCampRun || bReadingColdReport)
            {
                const auto& Rows = Pending->Report.Request.BagRows;
                if (Rows.IsEmpty() || Rows.ContainsByPredicate([](const auto& Row) { return Row.DisplayName.IsEmptyOrWhitespace(); }))
                {
                    return Fail(TEXT("MISSING_SAVED_REWARD_LABEL"));
                }
                for (const auto& Row : Rows)
                {
                    Log(FString::Printf(TEXT("REWARD_LABEL name=%s original=%d credited=%d"), *Row.DisplayName.ToString(),
                        Row.OriginalCount, Pending->ResourceCredits.FindRef(Row.MaterialId)));
                }
            }
            if (bCampRun)
            {
                ReturnedAt = FPlatformTime::Seconds();
            }
            if (bReadingColdReport)
            {
                if (Campaign.GetCampaignId() != CampaignId || Campaign.GetGeneration() != Generation
                    || ReportCount != State.ExpeditionReceipts.Num()
                    || !State.Warehouse.OrderIndependentCompareEqual(CreditWarehouse(WarehouseBefore, FullMaterials(Draw))))
                {
                    return Fail(TEXT("COLD_REPORT_IDENTITY_OR_WAREHOUSE_MISMATCH"));
                }
            }
            else if (!State.Warehouse.OrderIndependentCompareEqual(CreditWarehouse(WarehouseBefore, Pending->ResourceCredits)))
            {
                return Fail(TEXT("WAREHOUSE_CREDIT_MISMATCH"));
            }
            Log(FString::Printf(TEXT("REPORT run=%s generation=%lld complete=%d objective_xp=%d draws=%s"),
                *RunId.ToString(), Campaign.GetGeneration(), bFull, bFull ? 30 : 0, *Draw.ToString()));
            if (Step == EGatheringStep::FinalReport && !bCampRun)
            {
                return SaveHandoff(Campaign, OperationId, State.ExpeditionReceipts.Num());
            }
            Step = bFull ? EGatheringStep::ReportAcknowledged : EGatheringStep::EarlyAcknowledged;
            return true;
        }
        if (Step == EGatheringStep::EarlyAcknowledged || Step == EGatheringStep::ReportAcknowledged)
        {
            if (Page == EGirlSaviorCampPage::Results)
            {
                if (FPlatformTime::Seconds() < NextEnter)
                {
                    return true;
                }
                NextEnter = FPlatformTime::Seconds() + 0.3;
                return SendEnter() || Fail(TEXT("REPORT_ACKNOWLEDGE_KEY_FAILED"));
            }
            if (Page != EGirlSaviorCampPage::Walking || Pending)
            {
                return true;
            }
            if (bCampRun)
            {
                const bool bFull = Phase == TEXT("CampFull");
                const auto* Receipt = State.ExpeditionReceipts.FindByPredicate([this](const auto& Entry)
                    { return Entry.RunId == RunId; });
                if (!Receipt || !VerifyReceipt(*Receipt, bFull) || Campaign.GetCampaignId() != CampaignId
                    || State.ExpeditionReceipts.Num() != ReportCount + 1 || State.GetActiveExpeditionCheckpoint()
                    || State.CampBuildings.ExpeditionTableLevel != CampLevelsBefore.ExpeditionTableLevel
                    || State.CampBuildings.LivingShelterLevel != CampLevelsBefore.LivingShelterLevel
                    || State.CampConstructionPurchaseReceipts.Num() != ConstructionReceiptsBefore
                    || !State.Warehouse.OrderIndependentCompareEqual(CreditWarehouse(WarehouseBefore, Receipt->ResourceCredits)))
                {
                    return Fail(TEXT("CAMP_ACKNOWLEDGED_LEDGER_MISMATCH"));
                }
                const FString Summary = FString::Printf(
                    TEXT("campaign=%s run=%s generation=%lld materials_before=%d assembly_before=%d materials_after=%d assembly_after=%d objective=%d/2 ending=%s first_cache_s=%.3f return_s=%.3f hp_lost=%.2f"),
                    *CampaignId.ToString(), *RunId.ToString(), Campaign.GetGeneration(),
                    WarehouseBefore.FindRef(Building), WarehouseBefore.FindRef(MountingAssembly),
                    State.Warehouse.FindRef(Building), State.Warehouse.FindRef(MountingAssembly), bFull ? 2 : 1,
                    bFull ? TEXT("FinalExit") : TEXT("EarlyExit"), FirstCacheAt - DispatchedAt, ReturnedAt - DispatchedAt,
                    FMath::Max(0.0, StartingHealth - ExtractedHealth));
                if (!FFileHelper::SaveStringToFile(Summary, *WitnessPath, FFileHelper::EEncodingOptions::AutoDetect,
                    &IFileManager::Get(), FILEWRITE_NoReplaceExisting))
                {
                    return Fail(TEXT("CAMP_WITNESS_WRITE_FAILED"));
                }
                return Result(Phase, true, Summary);
            }
            if (Step == EGatheringStep::EarlyAcknowledged)
            {
                EarlyRunId = RunId;
                bRepeat = true;
                Step = EGatheringStep::Camp;
            }
        }
        const bool bReopenAfterFinal = Step == EGatheringStep::ReportAcknowledged;
        if ((!bReopenAfterFinal && Step != EGatheringStep::Camp) || Page != EGirlSaviorCampPage::Walking)
        {
            return true;
        }
        TActorIterator<AGirlSaviorExpeditionTable> Table(&World);
        if (!Table || !Table->GetCatalog())
        {
            return Fail(TEXT("SAVED_TABLE_MISSING"));
        }
        Camp.SetAllowBackgroundViewportInputForTest(true);
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        if (!Camp.CanUseGameplayInput())
        {
            return true;
        }
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        Table->Interact(Camp);
        if (Phase == TEXT("Complete") || Phase == TEXT("Extract"))
        {
            if (!Checkpoint || !Checkpoint->IsStructurallyValid() || Checkpoint->MissionId != Mission
                || Checkpoint->RunId != RunId || Checkpoint->OperationId != OperationId || SavedDraw(*Checkpoint) != Draw
                || Campaign.GetGeneration() != Generation || Campaign.GetCampaignId() != CampaignId
                || ReportCount != State.ExpeditionReceipts.Num()
                || !State.Warehouse.OrderIndependentCompareEqual(WarehouseBefore)
                || Camp.GetCurrentPage() != EGirlSaviorCampPage::ContinueExpedition || !Camp.GetModalWidget())
            {
                return Fail(TEXT("COLD_CHECKPOINT_OR_TABLE_CONTINUE_MISMATCH"));
            }
            SavedCheckpoint = *Checkpoint;
            Camp.RequestResume();
        }
        else
        {
            FText Error;
            if (Checkpoint || Pending || (!bBorderland && !bCampRun && !bRepeat && !bReopenAfterFinal &&
                (!State.ExpeditionReceipts.IsEmpty() || !State.Warehouse.IsEmpty() || !Camp.GetRescuedHeroineIds().IsEmpty()))
                || (bCampRun && (!Campaign.UsesIsolatedCampaignStorage()
                    || !Campaign.HasCommittedHeroineRescue(Campaign.GetCampaignId(), TEXT("Liora"))))
                || Camp.GetCurrentPage() != EGirlSaviorCampPage::Missions
                || (bBorderland && !Camp.TrySelectExpeditionRegion(BorderlandRegion))
                || !Camp.TrySelectExpeditionMission(Mission, Error))
            {
                return Fail(FString::Printf(TEXT("FRESH_OR_REPEAT_TABLE_CONTRACT %s"), *Error.ToString()));
            }
            const auto* Widget = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
            const auto* Card = Widget ? Widget->GetExpeditionCard(Mission) : nullptr;
            if (!Card || Card->GetCardView().DisplayName.IsEmpty()
                || !Widget->GetConfigureButton() || !Widget->GetConfigureButton()->GetIsEnabled())
            {
                return Fail(TEXT("GATHERING_CARD_UNAVAILABLE"));
            }
            if (bReopenAfterFinal)
            {
                const auto* Receipt = State.ExpeditionReceipts.FindByPredicate([this](const auto& Entry)
                    { return Entry.RunId == RunId; });
                return Result(Phase, Receipt && VerifyReceipt(*Receipt, true) && State.ExpeditionReceipts.Num() == ReportCount
                    && State.Warehouse.OrderIndependentCompareEqual(CreditWarehouse(WarehouseBefore, FullMaterials(Draw))),
                    TEXT("REPORT_ACKNOWLEDGED_AND_CARD_AVAILABLE"));
            }
            Camp.OpenPreparationPage();
            Widget = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
            if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Preparation || !Camp.GetDraft().GetAbilityIds().IsEmpty()
                || !Widget || !Widget->GetLaunchButton() || !Widget->GetLaunchButton()->GetIsEnabled())
            {
                return Fail(TEXT("GATHERING_PREPARATION_MISMATCH"));
            }
            CampaignId = Campaign.GetCampaignId();
            ReportCount = State.ExpeditionReceipts.Num();
            WarehouseBefore = State.Warehouse;
            if (bCampRun)
            {
                CampLevelsBefore = State.CampBuildings;
                ConstructionReceiptsBefore = State.CampConstructionPurchaseReceipts.Num();
                DispatchedAt = FPlatformTime::Seconds();
            }
            Camp.RequestLaunch();
        }
        if (!Session.IsLaunchPendingFrom(World))
        {
            return Fail(TEXT("TABLE_TRAVEL_DID_NOT_START"));
        }
        Step = EGatheringStep::Arrival;
        Log(FString::Printf(TEXT("SAVED_TABLE_DISPATCH campaign=%s repeat=%d mission=%s"),
            *CampaignId.ToString(), bRepeat, *Mission.ToString()));
        return true;
    }
    bool Interact(AGirlSaviorCharacter& Hero, AGirlSaviorExpeditionRoute& Route,
        const AGirlSaviorExpeditionInteractionPoint& Point, EGatheringStep Next)
    {
        FText Error;
        if (!StageInteraction(Hero, Point) || !Route.TryInteract(Hero, Error))
        {
            return Fail(FString::Printf(TEXT("INTERACTION_FAILED %s %s"), *Point.GetName(), *Error.ToString()));
        }
        Step = Next;
        return true;
    }

    bool TickGathering(UWorld& World, AGirlSaviorCharacter& Hero, AGirlSaviorCombatEncounter& Encounter,
        AGirlSaviorExpeditionRoute& Route, UGirlSaviorCampaignSaveSubsystem& Campaign,
        UGirlSaviorExpeditionSessionSubsystem& Session)
    {
        const auto& State = *Campaign.GetCommittedCampaignState();
        const auto* Checkpoint = State.GetActiveExpeditionCheckpoint();
        const FGuid ActiveRun = Encounter.GetCampRunId();
        if (!Session.IsExpeditionActive(World, ActiveRun) || Step == EGatheringStep::EarlyReport
            || Step == EGatheringStep::FinalReport)
        {
            return true;
        }
        const auto& Bindings = Route.FixedResourceGatheringRoute;
        const auto* Layout = Bindings.Layout.Get();
        const auto* GateSeam = Layout ? FindConnection(*Layout, Bindings.SharedCacheRoomId, Bindings.FinalRoomId) : nullptr;
        const auto* Gate = GateSeam ? Cast<AGirlSaviorCombatDoor>(GateSeam->InsertActor.Get()) : nullptr;
        const auto FindCache = [&Route](FName Id) -> AGirlSaviorLootCache*
        {
            const auto* Cache = Route.LootCaches.FindByPredicate([Id](const auto& Entry)
                { return IsValid(Entry) && Entry->CacheId == Id; });
            return Cache ? Cache->Get() : nullptr;
        };
        auto* Early = FindCache(EarlyCache);
        auto* Shared = FindCache(SharedCache);
        auto* Final = FindCache(FinalCache);
        if (!Gate || GateSeam->ConnectionId != Bindings.FinalGateConnectionId
            || !Early || !Shared || !Final || !Route.EarlyExtraction || !Route.FinalExtraction)
        {
            return Fail(TEXT("GATHERING_INTERACTION_OR_GATE_MISSING"));
        }
        const auto Goal = Route.DescribeObjective();
        const auto& Loot = Encounter.GetExpeditionLoot();
        const auto& Bag = Loot.GetBagState().MaterialCounts;
        if (Step == EGatheringStep::Arrival)
        {
            const int32 Count = Phase == TEXT("Seed") || bCampRun ? 0 : (Phase == TEXT("Complete") ? 1 : 2);
            if (!Checkpoint || Session.GetVerifiedCheckpoint(World) != Checkpoint || Campaign.GetCampaignId() != CampaignId
                || Checkpoint->RunId != ActiveRun || Checkpoint->MissionId != Mission || !Checkpoint->IsStructurallyValid()
                || !MatchesExpectedRoute(*Checkpoint, *Layout, Session.GetAdmittedLaunch(World, ActiveRun))
                || Goal.Kind != EGirlSaviorExpeditionObjectiveKind::OpenMarkedCaches || Goal.CurrentCount != Count
                || Goal.TargetCount != 2 || Goal.bCompleted != (Count == 2) || Gate->IsOpen() != (Count == 2))
            {
                return Fail(TEXT("ARRIVAL_CHECKPOINT_OR_LIVE_ROUTE_MISMATCH"));
            }
            const auto SaveLoot = Loot.CaptureRunLoot();
            const auto* EarlyState = SaveLoot.Caches.Find(EarlyCache);
            const auto* SharedState = SaveLoot.Caches.Find(SharedCache);
            if (!EarlyState || !SharedState || EarlyState->bOpened != (Count > 0) || SharedState->bOpened != (Count == 2))
            {
                return Fail(TEXT("ARRIVAL_CACHE_FLAGS_MISMATCH"));
            }
            if (Count > 0)
            {
                if (ActiveRun != RunId || Campaign.GetGeneration() != Generation || !Checkpoint->MatchesIntent(SavedCheckpoint)
                    || !World.IsPaused() || SavedDraw(*Checkpoint) != Draw
                    || !Bag.OrderIndependentCompareEqual(Count == 2 ? CompleteMaterials() : EarlyMaterials())
                    || Checkpoint->Experience.EarnedExperience.ObjectiveExperience != (Count == 2 ? 30 : 0))
                {
                    return Fail(TEXT("COLD_RESTORE_STATE_MISMATCH"));
                }
                if (!RestoreHoldStarted.IsSet())
                {
                    FVector Sides[2];
                    const FName MarkerRoom = Checkpoint->Marker.RoomId;
                    // Runtime Gathering restores on the approach side of the shared room.
                    // The authored map retains the gate-side objective landmark.
                    const auto* Seam = Count == 2 ? GateSeam : Layout->Connections.FindByPredicate([Checkpoint](const auto& Entry)
                        { return Entry.ConnectionId == Checkpoint->Marker.ConnectionId; });
                    if (Count == 2 && Checkpoint->Route.IsRuntimeGenerated())
                    {
                        Seam = Layout->Connections.FindByPredicate([GateSeam, MarkerRoom](const auto& Entry)
                        {
                            return &Entry != GateSeam && (Entry.First.RoomInstanceId == MarkerRoom
                                || Entry.Second.RoomInstanceId == MarkerRoom);
                        });
                    }
                    const bool bSharedGoalMarker = Count == 2 && MarkerRoom == Bindings.SharedCacheRoomId
                        && Checkpoint->Marker.MarkerId == TEXT("ObjectiveComplete")
                        && Checkpoint->Marker.ConnectionId.IsNone() && Checkpoint->Marker.OpeningId.IsNone();
                    const bool bReceivingOpening = Seam && ((Seam->First.RoomInstanceId == MarkerRoom
                        && Seam->First.OpeningId == Checkpoint->Marker.OpeningId) || (Seam->Second.RoomInstanceId == MarkerRoom
                        && Seam->Second.OpeningId == Checkpoint->Marker.OpeningId));
                    if (!Seam || !(Count == 2 ? bSharedGoalMarker : bReceivingOpening)
                        || !GetSeamLocations(*Layout, *Seam, MarkerRoom, Sides)
                        || !Hero.GetActorLocation().Equals(Sides[0], 3.0))
                    {
                        return Fail(FString::Printf(TEXT("RESTORE_MARKER_LOCATION_MISMATCH actual=%s seam=%s"),
                            *Hero.GetActorLocation().ToString(), Seam ? *Seam->ConnectionId.ToString() : TEXT("missing")));
                    }
                    RestoreHoldStarted = FPlatformTime::Seconds();
                    RestoreWorldSeconds = World.GetTimeSeconds();
                    RestoreSpawn = Hero.GetActorLocation();
                }
                if (World.GetTimeSeconds() != RestoreWorldSeconds || !Hero.GetActorLocation().Equals(RestoreSpawn))
                {
                    return Fail(TEXT("HELD_RESTORE_ADVANCED"));
                }
                if (FPlatformTime::Seconds() - RestoreHoldStarted.GetValue() < 1.0)
                {
                    return true;
                }
                Encounter.ContinueCheckpointPause();
                if (World.IsPaused())
                {
                    return true;
                }
                Log(FString::Printf(TEXT("COLD_CONTINUE run=%s generation=%lld marker=%s spawn=%s progress=%d/2 draw=%s"),
                    *RunId.ToString(), Generation, *Checkpoint->Marker.MarkerId.ToString(), *RestoreSpawn.ToString(), Count, *Draw.ToString()));
            }
            else
            {
                const bool bEquippedSupport = Checkpoint->SupportSlots.ContainsByPredicate([](const auto& Slot)
                    { return !Slot.HeroineId.IsNone(); });
                const auto& Weapons = Checkpoint->Hero.WeaponSlots;
                const int32 ActiveSlot = Checkpoint->Hero.ActiveWeaponSlot;
                if (ActiveRun == EarlyRunId || !Bag.IsEmpty() || bEquippedSupport || !Weapons.IsValidIndex(ActiveSlot)
                    || Weapons[ActiveSlot].WeaponId != GirlSavior::Weapons::GetStarterWeaponId()
                    || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch)
                {
                    return Fail(TEXT("FRESH_ROUTE_DID_NOT_RESET"));
                }
                RunId = ActiveRun;
                Draw = SavedDraw(*Checkpoint);
                StartingHealth = Hero.GetDamageReceiver()->GetHealth();
                Log(FString::Printf(TEXT("FRESH_RUN run=%s generation=%lld progress=0/2 repeat=%d"),
                    *RunId.ToString(), Campaign.GetGeneration(), bRepeat));
            }
            LogLayout(*Checkpoint, *Layout);
            BranchIndex = 0;
            Step = Count == 0 ? EGatheringStep::Early : (Count == 1 ? EGatheringStep::Branch : EGatheringStep::FinalCache);
            return true;
        }
        if (Encounter.GetRunState() == EGirlSaviorRunState::Waiting)
        {
            if (!bLeftShelter)
            {
                const auto* Entry = Route.GetEntryRoom();
                if (!Entry || !LeaveEntryShelter(Encounter, Hero, *Entry))
                {
                    return Fail(TEXT("CANNOT_STAGE_OUT_OF_ENTRY_SHELTER"));
                }
                bLeftShelter = true;
                Log(TEXT("FIXTURE staged pawn outside entry shelter; no attacks credited"));
            }
            return true;
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active)
        {
            return Fail(TEXT("RUN_NOT_ACTIVE"));
        }

        switch (Step)
        {
        case EGatheringStep::Early:
            return Interact(Hero, Route, *Early, EGatheringStep::EarlyExit);
        case EGatheringStep::EarlyExit:
            if (Early->IsActorTickEnabled()) { return true; }
            if (Goal.CurrentCount != 1 || !Bag.OrderIndependentCompareEqual(EarlyMaterials()) || Gate->IsOpen())
            {
                return Fail(TEXT("FIRST_CACHE_MISMATCH"));
            }
            if (bCampRun)
            {
                FirstCacheAt = FPlatformTime::Seconds();
            }
            if (!bRepeat && Phase != TEXT("CampFull"))
            {
                bLeftShelter = false;
                if (bCampRun)
                {
                    ExtractedHealth = Hero.GetDamageReceiver()->GetHealth();
                }
                return Interact(Hero, Route, *Route.EarlyExtraction, EGatheringStep::EarlyReport);
            }
            Step = EGatheringStep::BeforeFork;
            return true;
        case EGatheringStep::BeforeFork:
        {
            FText Error;
            if (!StageInteraction(Hero, *Early) || Route.TryInteract(Hero, Error)
                || !Bag.OrderIndependentCompareEqual(EarlyMaterials()))
            {
                return Fail(TEXT("FIRST_CACHE_REPEAT_MISMATCH"));
            }
            const TArray<FName> Approach = RoomsAfterEarlyHubThroughFork(*Layout, Bindings);
            if (Approach.IsEmpty()) { return Fail(TEXT("MISSING_APPROACH_TO_FORK")); }
            ApproachCheckpointRoomId = Approach[0];
            FVector Sides[2];
            const auto* Seam = FindConnection(*Layout, Bindings.EarlyHubRoomId, ApproachCheckpointRoomId);
            if (!Seam || !GetSeamLocations(*Layout, *Seam, Bindings.EarlyHubRoomId, Sides)
                || !CheckSeamSweeps(Hero, Sides, nullptr)
                || !StagePawn(Hero, Sides[0]))
            {
                return Fail(TEXT("EARLY_HUB_SEAM_MISSING"));
            }
            ApproachCheckpointConnectionId = Seam->ConnectionId;
            Route.ResetCheckpointArrival(Hero.GetActorLocation());
            if (!StagePawn(Hero, Sides[1]))
            {
                return Fail(TEXT("FORK_APPROACH_STAGING_FAILED"));
            }
            Step = EGatheringStep::SavedFirst;
            return true;
        }
        case EGatheringStep::SavedFirst:
            if (Checkpoint && Checkpoint->Objective.CurrentCount == 1)
            {
                if (Checkpoint->Marker.ConnectionId != ApproachCheckpointConnectionId
                    || Checkpoint->Marker.RoomId != ApproachCheckpointRoomId
                    || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry
                    || Checkpoint->Experience.EarnedExperience.ObjectiveExperience != 0
                    || !Checkpoint->Loot.Bag.MaterialCounts.OrderIndependentCompareEqual(EarlyMaterials())
                    || SavedDraw(*Checkpoint) != Draw || Draw.IsNone()
                    || !State.Warehouse.OrderIndependentCompareEqual(WarehouseBefore))
                {
                    return Fail(TEXT("FIRST_CHECKPOINT_PAYLOAD_MISMATCH"));
                }
                Log(FString::Printf(TEXT("FIXTURE crossed approach seam=%s into room=%s; room checkpoint accepted at 1/2"),
                    *ApproachCheckpointConnectionId.ToString(), *ApproachCheckpointRoomId.ToString()));
                if (bCampRun)
                {
                    Step = EGatheringStep::Branch;
                    return true;
                }
                return SaveHandoff(Campaign, Checkpoint->OperationId, State.ExpeditionReceipts.Num());
            }
            return true;
        case EGatheringStep::Branch:
        {
            TArray<FName> Rooms;
            if (!BuildBranchPath(*Layout, Bindings, bRiskBranch, Rooms) || !Rooms.IsValidIndex(BranchIndex + 1))
            {
                return Fail(TEXT("LIVE_BRANCH_PATH_MISSING"));
            }
            const FName From = Rooms[BranchIndex];
            const auto* Seam = FindConnection(*Layout, From, Rooms[BranchIndex + 1]);
            FVector Sides[2];
            if (!Seam || !GetSeamLocations(*Layout, *Seam, From, Sides)
                || !CheckSeamSweeps(Hero, Sides, nullptr) || !StagePawn(Hero, Sides[0]))
            {
                return Fail(TEXT("BRANCH_SEAM_MISSING"));
            }
            Route.ResetCheckpointArrival(Hero.GetActorLocation());
            if (!StagePawn(Hero, Sides[1]))
            {
                return Fail(TEXT("BRANCH_STAGING_FAILED"));
            }
            Log(FString::Printf(TEXT("Capsule sweep clear both ways; fixture crossed seam=%s"), *Seam->ConnectionId.ToString()));
            if (++BranchIndex == Rooms.Num() - 1)
            {
                Step = EGatheringStep::Shared;
            }
            return true;
        }
        case EGatheringStep::Shared:
            if (!CheckGate(*Layout, *GateSeam, *Gate, Hero, false))
            {
                return Fail(TEXT("FINAL_GATE_CLOSED_SWEEPS_MISMATCH"));
            }
            BeforeClaimGeneration = Campaign.GetGeneration();
            return Interact(Hero, Route, *Shared, EGatheringStep::SavedFull);
        case EGatheringStep::SavedFull:
            if (Goal.CurrentCount == 2)
            {
                if (Shared->IsActorTickEnabled()) { return true; }
                if (!Checkpoint || Checkpoint->Objective.CurrentCount != 2 || !Goal.bCompleted
                    || Checkpoint->Trigger != EGirlSaviorExpeditionCheckpointTrigger::ObjectiveCompleted
                    || Campaign.GetGeneration() != BeforeClaimGeneration + 1
                    || Checkpoint->Experience.EarnedExperience.ObjectiveExperience != 30
                    || !Bag.OrderIndependentCompareEqual(CompleteMaterials()) || !CheckGate(*Layout, *GateSeam, *Gate, Hero, true)
                    || SavedDraw(*Checkpoint) != Draw || !State.Warehouse.OrderIndependentCompareEqual(WarehouseBefore))
                {
                    return Fail(TEXT("COMPLETED_CHECKPOINT_MISMATCH"));
                }
                Log(TEXT("1/2 -> 2/2 generation advanced once; objective xp=30; gate sweep clear both ways"));
                if (bCampRun)
                {
                    ExtractedHealth = Hero.GetDamageReceiver()->GetHealth();
                    return Interact(Hero, Route, *Route.FinalExtraction, EGatheringStep::FinalReport);
                }
                return SaveHandoff(Campaign, Checkpoint->OperationId, State.ExpeditionReceipts.Num());
            }
            return true;
        case EGatheringStep::FinalCache:
        {
            FText Error;
            if (!CheckGate(*Layout, *GateSeam, *Gate, Hero, true) || !StageInteraction(Hero, *Shared)
                || Route.TryInteract(Hero, Error) || Campaign.GetGeneration() != Generation
                || !Bag.OrderIndependentCompareEqual(CompleteMaterials()))
            {
                return Fail(TEXT("COLD_COMPLETED_GATE_OR_REPEAT_CLAIM_MISMATCH"));
            }
            return Interact(Hero, Route, *Final, EGatheringStep::FinalExit);
        }
        case EGatheringStep::FinalExit:
            if (Final->IsActorTickEnabled()) { return true; }
            if (!Bag.OrderIndependentCompareEqual(FullMaterials(Draw)))
            {
                return Fail(TEXT("FINAL_CACHE_DRAW_OR_EXACT_TOTAL_MISMATCH"));
            }
            return Interact(Hero, Route, *Route.FinalExtraction, EGatheringStep::FinalReport);
        default:
            return Fail(TEXT("INVALID_GATHERING_STEP"));
        }
    }

    const FString Phase;
    const FString WitnessPath;
    const bool bRiskBranch;
    const bool bGenerated;
    const bool bBorderland;
    const FName Mission;
    const bool bCampRun;
    const double Deadline = FPlatformTime::Seconds() + 85.0;
    EGatheringStep Step = EGatheringStep::Camp;
    FGuid CampaignId;
    FGuid RunId;
    FGuid EarlyRunId;
    FGuid OperationId;
    int64 Generation = 0;
    int64 BeforeClaimGeneration = 0;
    int32 ReportCount = 0;
    int32 BranchIndex = 0;
    FName ApproachCheckpointConnectionId;
    FName ApproachCheckpointRoomId;
    FName Draw;
    FMaterials WarehouseBefore;
    FGirlSaviorCampBuildingLevels CampLevelsBefore;
    int32 ConstructionReceiptsBefore = 0;
    double DispatchedAt = 0.0;
    double FirstCacheAt = 0.0;
    double ReturnedAt = 0.0;
    double StartingHealth = 0.0;
    double ExtractedHealth = 0.0;
    FGirlSaviorExpeditionCheckpoint SavedCheckpoint;
    TOptional<double> RestoreHoldStarted;
    double RestoreWorldSeconds = 0.0;
    FVector RestoreSpawn = FVector::ZeroVector;
    double NextEnter = 0.0;
    bool bRepeat = false;
    bool bLeftShelter = false;
};

const FDelegateHandle StartGatheringPackageProbe = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    const TCHAR* CommandLine = FCommandLine::Get();
    FString Phase;
    if (GIsEditor || IsRunningCommandlet() || !FParse::Value(CommandLine, TEXT("GirlSaviorResourceGatheringPackageProbe="), Phase))
    {
        return;
    }
    const TSet<FString> Phases = {TEXT("Seed"), TEXT("Complete"), TEXT("Extract"), TEXT("Report"),
        TEXT("CampEarly"), TEXT("CampFull")};
    const bool bBorderland = FParse::Param(CommandLine, TEXT("GirlSaviorGatheringBorderland"));
    const bool bGenerated = bBorderland || FParse::Param(CommandLine, TEXT("GirlSaviorGatheringGenerated"));
    FString GenerationOverride;
    if (bGenerated && (FParse::Value(CommandLine, TEXT("GirlSaviorExpeditionSeed="), GenerationOverride)
        || FParse::Value(CommandLine, TEXT("GirlSaviorExpeditionReplay="), GenerationOverride)
        || FParse::Value(CommandLine, TEXT("GirlSaviorExpeditionFault="), GenerationOverride)))
    {
        Result(Phase, false, TEXT("GENERATED_PROBE_REQUIRES_ORDINARY_TABLE_POLICY"));
        return;
    }
    FString ProfileText;
    FGuid Profile;
    FString UserDir;
    FString WitnessPath;
    if (!Phases.Contains(Phase) || (bBorderland && (Phase == TEXT("CampEarly") || Phase == TEXT("CampFull")))
        || FParse::Param(CommandLine, TEXT("GirlSaviorWeaponPlaytest"))
        || !FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), ProfileText)
        || !FGuid::ParseExact(ProfileText, EGuidFormats::Digits, Profile) || !Profile.IsValid()
        || !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || UserDir.IsEmpty() || FPaths::IsRelative(UserDir)
        || !FParse::Value(CommandLine, TEXT("GirlSaviorGatheringWitness="), WitnessPath)
        || WitnessPath.IsEmpty() || FPaths::IsRelative(WitnessPath))
    {
        Result(Phase, false, TEXT("EXPECTED_PHASE_ISOLATED_GUID_ABSOLUTE_USERDIR_AND_HANDOFF_FILE"));
        return;
    }
    FString ResolvedUserDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir());
    FString RequestedUserDir = FPaths::ConvertRelativePathToFull(UserDir);
    FPaths::NormalizeDirectoryName(ResolvedUserDir);
    FPaths::NormalizeDirectoryName(RequestedUserDir);
    if (!FPaths::IsSamePath(ResolvedUserDir, RequestedUserDir)
        || FPaths::IsSamePath(ResolvedUserDir, FPaths::ConvertRelativePathToFull(FPaths::ProjectDir())))
    {
        Result(Phase, false, TEXT("USERDIR_NOT_ISOLATED"));
        return;
    }
    if (Phase == TEXT("CampEarly") || Phase == TEXT("CampFull"))
    {
        WitnessPath = FPaths::ConvertRelativePathToFull(WitnessPath);
        FPaths::NormalizeFilename(WitnessPath);
        if (!FPaths::CollapseRelativeDirectories(WitnessPath) || !FPaths::IsUnderDirectory(WitnessPath, ResolvedUserDir)
            || IFileManager::Get().FileExists(*WitnessPath))
        {
            Result(Phase, false, TEXT("EXPECTED_NEW_WITNESS_PATH_UNDER_ISOLATED_USERDIR"));
            return;
        }
    }
    UE_LOG(LogGatheringPackageProbe, Display, TEXT("18D GATHERING START phase=%s profile=%s saved=%s"),
        *Phase, *Profile.ToString(EGuidFormats::Digits), *FPaths::ProjectSavedDir());
    const auto Probe = MakeShared<FResourceGatheringPackageProbe>(Phase, WitnessPath,
        FParse::Param(CommandLine, TEXT("GirlSaviorGatheringRiskBranch")), bGenerated, bBorderland);
    if (Phase != TEXT("Seed") && Phase != TEXT("CampEarly") && Phase != TEXT("CampFull") && !Probe->ReadHandoff())
    {
        Result(Phase, false, TEXT("HANDOFF_READ_FAILED"));
        return;
    }
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float)
        { return Probe->Tick(0.0f); }));
});
}
}

#endif
