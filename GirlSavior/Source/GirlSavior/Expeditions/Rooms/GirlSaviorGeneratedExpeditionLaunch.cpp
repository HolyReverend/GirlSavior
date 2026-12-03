#include "Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h"

#include "Components/SceneComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionSelection.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionValidation.h"
#include "Misc/FileHelper.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "GirlSaviorGeneratedExpedition"
DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorGeneratedExpedition, Log, All);

namespace GirlSavior::ExpeditionAssembly
{
namespace
{
constexpr TCHAR ShellMap[] = TEXT("/Game/Maps/TestMaps/RescueLioraGenerated");
constexpr TCHAR CatalogPath[] =
    TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLiora.DA_ExpeditionAssembly_RescueLiora");

FGirlSaviorResolvedWaveSettings DescribeAuthoredWave(const UGirlSaviorWaveProfile* Profile, const UGirlSaviorWaveSettings* Settings)
{
    return Profile && Settings
        ? FGirlSaviorResolvedWaveSettings{ Profile->TargetCount, Profile->RefillThreshold, Profile->Interval, Settings->MaxGroupSize }
        : FGirlSaviorResolvedWaveSettings{};
}

bool ReadEntry(const FGirlSaviorResolvedExpeditionLayout& Layout, FGirlSaviorExpeditionLayoutRecord& Record)
{
    const auto* Start = Layout.Rooms.FindByPredicate([](const auto& Room) { return Room.RoleId == TEXT("Start"); });
    if (!Start)
    {
        return false;
    }
    Record.EntryRoomId = Start->SlotId;
    Record.EntryMarkerId = TEXT("Start.SafePocket");
    const auto* EntryLink = Layout.Connections.FindByPredicate([Start](const auto& Link)
    {
        return Link.First.RoomInstanceId == Start->SlotId || Link.Second.RoomInstanceId == Start->SlotId;
    });
    if (!EntryLink)
    {
        return false;
    }
    Record.EntryConnectionId = EntryLink->ConnectionId;
    Record.EntryOpening = EntryLink->First.RoomInstanceId == Start->SlotId ? EntryLink->First : EntryLink->Second;
    return true;
}

bool MatchesCanonicalEntry(const FGirlSaviorExpeditionLayoutRecord& Record)
{
    FGirlSaviorExpeditionLayoutRecord Actual;
    return ReadEntry(Record.Layout, Actual) && Record.EntryRoomId == Actual.EntryRoomId && Record.EntryMarkerId == Actual.EntryMarkerId
        && Record.EntryConnectionId == Actual.EntryConnectionId && Record.EntryOpening == Actual.EntryOpening;
}

bool ReadVerifiedAuthoredFallback(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorExpeditionSpec& Selected,
    const FGirlSaviorExpeditionAssemblyRequest& Request, FGirlSaviorExpeditionLayoutRecord& Record, FString& OutReason)
{
    const auto* Definition = Catalog.FallbackDefinition.LoadSynchronous();
    if (!Definition || Definition->MissionId != Selected.MissionId || Definition->Mode != Selected.Mode
        || Definition->RescuedHeroineId != Selected.RescuedHeroineId || Definition->DestinationMap != Selected.DestinationMap
        || Definition->RouteTopology != EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue
        || Definition->RescueChargeDurationSeconds != Selected.RescueChargeDurationSeconds
        || Definition->CombatLootProfile != Selected.CombatLootProfile || Definition->RescueObjectiveAwards != Selected.RescueObjectiveAwards)
    {
        OutReason = TEXT("The authored fallback does not match the selected rescue and rewards.");
        return false;
    }
    const auto* FallbackWorld = Definition->DestinationMap.LoadSynchronous();
    const AGirlSaviorExpeditionRoute* Route = nullptr;
    if (FallbackWorld && FallbackWorld->PersistentLevel)
    {
        for (const AActor* Actor : FallbackWorld->PersistentLevel->Actors)
        {
            if (const auto* Candidate = Cast<AGirlSaviorExpeditionRoute>(Actor); Candidate && Candidate->MissionId == Selected.MissionId)
            {
                if (Route)
                {
                    OutReason = TEXT("The fallback contains multiple mission routes.");
                    return false;
                }
                Route = Candidate;
            }
        }
    }
    if (!Route || !Route->RescuePortal || !Route->EarlyExtraction || !Route->FinalExtraction || !Route->FixedRescueRoute.Layout)
    {
        OutReason = TEXT("Fallback room manifest or rescue interaction is missing.");
        return false;
    }

    const auto& Binding = Route->FixedRescueRoute;
    const auto& Manifest = *Binding.Layout;
    // LoadSynchronous reads a saved world without registering its components. Resolve the saved transforms
    // before comparing geometry or source rooms. A live or Editor-loaded map already has those transforms.
    const auto UpdateColdTransform = [](const AActor* Actor)
    {
        if (auto* Root = Actor ? Actor->GetRootComponent() : nullptr; Root && !Root->IsRegistered())
        {
            Root->UpdateComponentToWorld();
        }
    };
    UpdateColdTransform(&Manifest);
    for (const auto& Module : Manifest.Rooms)
    {
        UpdateColdTransform(Module.Get());
        UpdateColdTransform(Module ? Module->CombatRoom.Get() : nullptr);
    }
    UpdateColdTransform(Route->RescuePortal.Get());
    UpdateColdTransform(Route->EarlyExtraction.Get());
    UpdateColdTransform(Route->FinalExtraction.Get());
    UpdateColdTransform(Route->Campfire.Get());
    for (const auto& Cache : Route->LootCaches)
    {
        UpdateColdTransform(Cache.Get());
    }

    TArray<FString> Errors;
    if (!ValidateRoomConnectionLayout(Manifest, Errors))
    {
        OutReason = TEXT("Fallback room manifest is incompatible. ") + FString::Join(Errors, TEXT(" "));
        return false;
    }

    const AGirlSaviorCombatEncounter* Encounter = nullptr;
    for (const AActor* Actor : FallbackWorld->PersistentLevel->Actors)
    {
        if (const auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor); Candidate && Candidate->ExpeditionRoute == Route)
        {
            if (Encounter)
            {
                OutReason = TEXT("The fallback contains multiple encounters for the same route.");
                return false;
            }
            Encounter = Candidate;
        }
    }
    if (!Encounter || (Encounter->bWavesEnabled && (!Encounter->WaveSettings || !Encounter->WaveSettings->IsConfigurationValid())))
    {
        OutReason = TEXT("The fallback encounter or its saved wave settings are unavailable.");
        return false;
    }

    const auto* ArenaStep = Selected.Rooms.FindByPredicate([](const auto& Step) { return Step.Rule == EGirlSaviorExpeditionRoomRule::EvacuateHeroine; });
    const auto* FinalStep = Selected.Rooms.FindByPredicate([](const auto& Step) { return Step.Rule == EGirlSaviorExpeditionRoomRule::RewardRoom; });
    if (!ArenaStep || !FinalStep || Manifest.Rooms.Num() != Selected.Rooms.Num())
    {
        OutReason = TEXT("Fallback room identities no longer match the approved mission.");
        return false;
    }

    Record.Layout = {};
    auto& Layout = Record.Layout;
    Layout.Request = Request;
    Layout.CatalogRevision = Catalog.Revision;
    Layout.ShapeId = TEXT("Rescue.Liora.Authored");
    Layout.GridStepCm = Manifest.Standard->GridStepCm;
    for (const auto& Connection : Manifest.Connections)
    {
        Layout.Connections.Add({ Connection.ConnectionId, Connection.First, Connection.Second, Connection.InsertKind });
    }
    const auto* Gate = Layout.Connections.FindByPredicate([&Binding](const auto& Link) { return Link.ConnectionId == Binding.FinalGateConnectionId; });
    const auto* AuthoredGate = Gate ? Manifest.Connections.FindByPredicate([Gate](const auto& Link)
        { return Link.ConnectionId == Gate->ConnectionId; }) : nullptr;
    const auto* GateActor = AuthoredGate ? Cast<AGirlSaviorCombatDoor>(AuthoredGate->InsertActor) : nullptr;
    if (!Gate || Gate->InsertKind != EGirlSaviorRoomInsert::Gate || !GateActor || GateActor->bStartsOpen
        || Layout.Connections.FilterByPredicate([](const auto& Link) { return Link.InsertKind == EGirlSaviorRoomInsert::Gate; }).Num() != 1
        || !((Gate->First.RoomInstanceId == ArenaStep->RoomId && Gate->Second.RoomInstanceId == FinalStep->RoomId)
            || (Gate->Second.RoomInstanceId == ArenaStep->RoomId && Gate->First.RoomInstanceId == FinalStep->RoomId)))
    {
        OutReason = TEXT("Fallback objective gate no longer connects the arena and final exit.");
        return false;
    }
    for (const auto& Cap : Manifest.WallCaps)
    {
        Layout.WallCaps.Add(Cap.Opening);
    }
    for (const auto& Module : Manifest.Rooms)
    {
        if (!Module->CombatRoom || !Selected.Rooms.ContainsByPredicate([&Module](const auto& Step) { return Step.RoomId == Module->RoomInstanceId; }))
        {
            OutReason = TEXT("Fallback contains an unrecognized combat room.");
            return false;
        }
        auto& Room = Layout.Rooms.AddDefaulted_GetRef();
        Room.SlotId = Module->RoomInstanceId;
        Room.TemplateId = Module->TemplateId;
        Room.VariantId = Module->RoomInstanceId;
        Room.RoleId = TEXT("Authored");
        if (Room.SlotId == Binding.EntryRoomId) { Room.RoleId = TEXT("Start"); }
        if (Room.SlotId == Binding.EarlyExitRoomId) { Room.RoleId = TEXT("EarlyExit"); }
        if (Room.SlotId == FinalStep->RoomId) { Room.RoleId = TEXT("FinalExit"); }
        if (Room.SlotId == ArenaStep->RoomId)
        {
            Room.RoleId = TEXT("RescueArena");
            Room.ObjectiveId = Selected.RescuedHeroineId;
            Room.ActiveRescueWaveProfile = FSoftObjectPath(Route->ActiveRescueWaveProfile);
        }
        Room.bRiskBranch = Room.SlotId == Binding.RiskBranchRoomId;
        const FVector Position = Module->GetActorLocation();
        Room.GridCenter = FIntPoint(FMath::RoundToInt(Position.X / Layout.GridStepCm), FMath::RoundToInt(Position.Y / Layout.GridStepCm));
        Room.YawQuarterTurns = (FMath::RoundToInt(Module->GetActorRotation().Yaw / 90.0) + 4) % 4;
        Room.WaveProfile = FSoftObjectPath(Module->CombatRoom->Profile);
        Room.WaveSettings = DescribeAuthoredWave(Module->CombatRoom->Profile,
            Encounter->bWavesEnabled && Module->CombatRoom->bAllowsReinforcements ? Encounter->WaveSettings.Get() : nullptr);
        for (const auto& Link : Layout.Connections)
        {
            if (Link.First.RoomInstanceId == Room.SlotId) { Room.ActiveOpeningIds.Add(Link.First.OpeningId); }
            if (Link.Second.RoomInstanceId == Room.SlotId) { Room.ActiveOpeningIds.Add(Link.Second.OpeningId); }
        }
    }

    const auto FindDistances = [&Layout, &Binding](bool bAllowGate)
    {
        TMap<FName, int32> Distance;
        TArray<FName> Visited{ Binding.EntryRoomId };
        Distance.Add(Binding.EntryRoomId, 1);
        for (int32 Index = 0; Index < Visited.Num(); ++Index)
        {
            const FName Id = Visited[Index];
            const int32 NextDistance = Distance.FindChecked(Id) + 1;
            for (const auto& Link : Layout.Connections)
            {
                if (!bAllowGate && Link.InsertKind == EGirlSaviorRoomInsert::Gate) { continue; }
                const FName Other = Link.First.RoomInstanceId == Id ? Link.Second.RoomInstanceId
                    : (Link.Second.RoomInstanceId == Id ? Link.First.RoomInstanceId : NAME_None);
                if (!Other.IsNone() && !Distance.Contains(Other))
                {
                    Distance.Add(Other, NextDistance);
                    Visited.Add(Other);
                }
            }
        }
        return Distance;
    };
    const auto Distance = FindDistances(true);
    const auto ClosedGateDistance = FindDistances(false);
    Layout.PathLength = Distance.FindRef(FinalStep->RoomId);
    Layout.SecondBranchRoomCount = Layout.Rooms.Num() - Layout.PathLength;
    if (Layout.PathLength == 0 || Distance.Num() != Layout.Rooms.Num() || ClosedGateDistance.Num() != Layout.Rooms.Num() - 1
        || ClosedGateDistance.Contains(FinalStep->RoomId) || !ClosedGateDistance.Contains(Binding.EarlyExitRoomId)
        || !ClosedGateDistance.Contains(ArenaStep->RoomId) || !ReadEntry(Layout, Record))
    {
        OutReason = TEXT("Fallback has no complete recorded route from entry to final extraction.");
        return false;
    }
    Record.Destination = Definition->DestinationMap.ToSoftObjectPath();
    Record.bAuthoredFallback = true;
    return TryCaptureGeneratedLayoutSources(*Route, Manifest, Record, OutReason);
}

bool PrepareGeneratedSpec(const UGirlSaviorExpeditionAssemblyCatalog& Catalog, const FGirlSaviorResolvedExpeditionLayout& Layout,
    FGirlSaviorExpeditionLaunch& Launch)
{
    for (const auto& Row : Layout.Rooms)
    {
        const auto* Template = Catalog.Templates.FindByPredicate([&Row](const auto& Entry) { return Entry.TemplateId == Row.TemplateId; });
        UClass* ModuleClass = Template ? Template->ModuleClass.LoadSynchronous() : nullptr;
        if (!ModuleClass)
        {
            return false;
        }
        Launch.AssemblyDependencies.AddUnique(ModuleClass);
        for (const auto* Path : { &Row.WaveProfile, &Row.ActiveRescueWaveProfile })
        {
            if (!Path->IsNull())
            {
                auto* Profile = Cast<UGirlSaviorWaveProfile>(Path->TryLoad());
                if (!Profile || !Profile->IsConfigurationValid())
                {
                    return false;
                }
                Launch.AssemblyDependencies.AddUnique(Profile);
            }
        }
    }
    Launch.MissionSpec.Rooms.Reset();
    for (const auto& Room : Layout.Rooms)
    {
        auto Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
        if (Room.RoleId == TEXT("RescueArena")) { Rule = EGirlSaviorExpeditionRoomRule::EvacuateHeroine; }
        if (Room.RoleId == TEXT("FinalExit")) { Rule = EGirlSaviorExpeditionRoomRule::RewardRoom; }
        Launch.MissionSpec.Rooms.Add({ Room.SlotId, Rule });
    }
    Launch.MissionSpec.DestinationMap = Catalog.DestinationMap;
    Launch.ExpeditionMap = Catalog.DestinationMap;
    return true;
}
}

bool IsGeneratedExpeditionShell(const UWorld& World)
{
    return UWorld::RemovePIEPrefix(World.GetPackage()->GetName()) == ShellMap;
}

bool TryCaptureGeneratedLayoutSources(const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorRoomConnectionLayout& Manifest,
    FGirlSaviorExpeditionLayoutRecord& Record, FString& OutReason)
{
    using EKind = EGirlSaviorExpeditionInteractionKind;
    TArray<FGirlSaviorExpeditionLayoutSource> Sources;
    const auto FindRoom = [&Manifest](const AActor& Actor) -> const AGirlSaviorCombatRoom*
    {
        const auto* Module = Manifest.Rooms.FindByPredicate([&Actor](const auto& Candidate)
        {
            return Candidate && Candidate->CombatRoom && Candidate->CombatRoom->ContainsPoint(Actor.GetActorLocation());
        });
        return Module ? (*Module)->CombatRoom.Get() : nullptr;
    };
    const auto AddPoint = [&FindRoom, &Sources, &Record](const AGirlSaviorExpeditionInteractionPoint* Point,
        EKind ExpectedKind, FName Kind, FName ExpectedRole)
    {
        if (!Point || !Point->InteractionVolume || Point->InteractionKind != ExpectedKind
            || (Point->SourceId.IsNone() && ExpectedKind != EKind::EarlyExtraction && ExpectedKind != EKind::FinalExtraction))
        {
            return false;
        }
        const auto* Room = FindRoom(*Point);
        const auto* Row = Room ? Record.Layout.Rooms.FindByPredicate([Room](const auto& Entry) { return Entry.SlotId == Room->RoomId; }) : nullptr;
        if (!Row || Row->RoleId != ExpectedRole)
        {
            return false;
        }
        Sources.Add({ Row->SlotId, Kind, Point->SourceId.IsNone() ? Row->SlotId : Point->SourceId });
        return true;
    };
    if (!AddPoint(Route.EarlyExtraction, EKind::EarlyExtraction, TEXT("EarlyExit"), TEXT("EarlyExit"))
        || !AddPoint(Route.FinalExtraction, EKind::FinalExtraction, TEXT("FinalExit"), TEXT("FinalExit"))
        || !AddPoint(Route.RescuePortal, EKind::RescuePortal, TEXT("RescuePortal"), TEXT("RescueArena"))
        || !AddPoint(Route.Campfire, EKind::Campfire, TEXT("Campfire"), TEXT("EarlyExit")))
    {
        OutReason = TEXT("The rescue portal, exits or campfire no longer match their recorded room roles.");
        return false;
    }
    for (const auto& Cache : Route.LootCaches)
    {
        const auto* Room = Cache ? FindRoom(*Cache) : nullptr;
        if (!Room || Room->RoomId != Cache->RequiredRoomId || Cache->CacheId.IsNone() || Cache->SourceId.IsNone()
            || Cache->InteractionKind != EKind::LootCache || !Cache->CacheDefinition)
        {
            OutReason = TEXT("The loot cache is missing its stable identity, definition or admitted room.");
            return false;
        }
        Sources.Add({ Room->RoomId, TEXT("Cache"), Cache->CacheId });
        Sources.Add({ Room->RoomId, TEXT("CacheInteraction"), Cache->SourceId });
    }
    for (const auto& Module : Manifest.Rooms)
    {
        if (!Module || !Module->CombatRoom)
        {
            OutReason = TEXT("The room supplying the reinforcement entrance IDs is missing.");
            return false;
        }
        for (const auto& Entrance : Module->CombatRoom->Entrances)
        {
            if (Entrance.EntranceId.IsNone())
            {
                OutReason = TEXT("A reinforcement entrance has no stable ID.");
                return false;
            }
            Sources.Add({ Module->RoomInstanceId, TEXT("WaveEntrance"), Entrance.EntranceId });
        }
    }
    if (!Record.Sources.IsEmpty() && (Record.Sources.Num() != Sources.Num()
        || Sources.ContainsByPredicate([&](const auto& Source) { return !Record.Sources.Contains(Source); })))
    {
        OutReason = TEXT("The replayed source identities no longer match the assembled route.");
        return false;
    }
    Record.Sources = MoveTemp(Sources);
    return true;
}

bool TryPrepareGeneratedExpeditionLaunch(const UGirlSaviorWeaponProfileSubsystem& Profile, FGuid CampaignId,
    int32 Seed, FGuid ReplayRunId, EGirlSaviorGeneratedLaunchFault Fault, FGirlSaviorExpeditionLaunch& Launch, FText& OutError)
{
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    UGirlSaviorExpeditionAssemblyCatalog* Catalog = LoadObject<UGirlSaviorExpeditionAssemblyCatalog>(nullptr, CatalogPath);
    FGirlSaviorExpeditionProgressInputs Progress;
    if (!Catalog || Catalog->MissionId != Launch.MissionId || Catalog->ObjectiveId != Launch.MissionSpec.RescuedHeroineId
        || Catalog->DestinationMap.ToSoftObjectPath().GetLongPackageName() != ShellMap
        || !GirlSavior::ExpeditionSelection::TryCaptureExpeditionProgress(Profile, CampaignId, Progress))
    {
        OutError = LOCTEXT("CatalogUnavailable", "Подбор комнат этой вылазки недоступен.");
        return false;
    }
    FGirlSaviorExpeditionAssemblyRequest Request;
    Request.MissionId = Launch.MissionId;
    Request.ObjectiveId = Catalog->ObjectiveId;
    Request.Seed = Seed;
    Request.Budget = GirlSavior::ExpeditionSelection::ResolveExpeditionLaunchBudget(Catalog->Profile, Progress);
    for (FName Id : Profile.GetUnlockedWeaponIds()) { Request.Eligibility.UnlockIds.Add(Id); }

    auto Record = MakeShared<FGirlSaviorExpeditionLayoutRecord>();
    Record->RunId = Launch.RunId;
    Record->Catalog = FSoftObjectPath(Catalog);
    Record->Destination = Catalog->DestinationMap.ToSoftObjectPath();
    int32 MinimumPathLength = 12;
    for (const auto& Shape : Catalog->Shapes)
    {
        MinimumPathLength = FMath::Min(MinimumPathLength, Shape.PathLength);
    }
    const auto LengthRandom = GirlSavior::ExpeditionSelection::MakeExpeditionSelectionStream(Seed,
        EGirlSaviorExpeditionRandomPurpose::Length);
    Record->RequestedPathLength = GirlSavior::ExpeditionSelection::ResolveExpeditionPathLength(Request.Budget, MinimumPathLength,
        GirlSavior::ExpeditionSelection::ResolveExpeditionLengthDelta(LengthRandom.GetFraction()));
    const bool bImpossibleFixture = Fault == EGirlSaviorGeneratedLaunchFault::ImpossibleGeometry
        || Fault == EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback;
    auto* PlanningCatalog = Catalog;
    if (bImpossibleFixture || Fault == EGirlSaviorGeneratedLaunchFault::MissingShellPackage)
    {
        // Change only a transient candidate. The fallback and its saved world retain their original identities.
        PlanningCatalog = DuplicateObject(Catalog, GetTransientPackage(),
            MakeUniqueObjectName(GetTransientPackage(), Catalog->GetClass(), TEXT("GeneratedExpeditionFaultCatalog")));
        if (bImpossibleFixture)
        {
            for (auto& Shape : PlanningCatalog->Shapes)
            {
                const FName Start = Shape.PrimaryPath.IsEmpty() ? NAME_None : Shape.PrimaryPath[0];
                for (auto& Slot : Shape.Slots)
                {
                    if (Slot.SlotId == Start)
                    {
                        Slot.GridCenter.X -= 2;
                    }
                }
            }
        }
        else
        {
            PlanningCatalog->DestinationMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(
                TEXT("/Game/Maps/TestMaps/GirlSavior14DMissingPackage.GirlSavior14DMissingPackage")));
        }
    }
    FGirlSaviorExpeditionAssemblyDiagnostics Diagnostics;
    const auto CatalogErrors = ReplayRunId.IsValid() ? TArray<FString>{} : PlanningCatalog->GetAssemblyValidationErrors();
    if (ReplayRunId.IsValid())
    {
        FString Json;
        FString Reason;
        FGirlSaviorExpeditionLayoutRecord Replay;
        bool bCanReplay = FFileHelper::LoadFileToString(Json, *GetDevelopmentLayoutRecordPath(ReplayRunId))
            && TryDeserializeLayoutRecord(Json, Replay, Reason) && Replay.RunId == ReplayRunId && Replay.Catalog == Record->Catalog;
        if (bCanReplay && Replay.bAuthoredFallback)
        {
            auto Actual = Replay;
            FString ExpectedJson;
            FString ActualJson;
            bCanReplay = ReadVerifiedAuthoredFallback(*Catalog, Launch.MissionSpec, Replay.Layout.Request, Actual, Reason)
                && TrySerializeLayoutRecord(Actual, ActualJson, Reason) && TrySerializeLayoutRecord(Replay, ExpectedJson, Reason)
                && ActualJson == ExpectedJson;
        }
        else if (bCanReplay)
        {
            bCanReplay = Replay.Destination == Record->Destination && MatchesCanonicalEntry(Replay)
                && ValidateResolvedExpeditionLayout(Replay.Layout, *Catalog, Diagnostics)
                && PrepareGeneratedSpec(*Catalog, Replay.Layout, Launch);
        }
        if (!bCanReplay)
        {
            UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Generated replay rejected %s: %s %s"),
                *ReplayRunId.ToString(), *Reason, *Diagnostics.Reason);
            OutError = LOCTEXT("ReplayUnavailable", "Записанный маршрут вылазки недоступен или несовместим.");
            return false;
        }
        Replay.RunId = Launch.RunId;
        *Record = MoveTemp(Replay);
    }
    else if (Fault != EGirlSaviorGeneratedLaunchFault::RejectPreflight
        && CatalogErrors.IsEmpty()
        && TryBuildExpeditionLayout(Request, *PlanningCatalog, Record->Layout, Diagnostics)
        && Fault != EGirlSaviorGeneratedLaunchFault::UseFallback
        && ReadEntry(Record->Layout, *Record) && PrepareGeneratedSpec(*Catalog, Record->Layout, Launch))
    {
        Record->RequestedPathLength = Diagnostics.RequestedPathLength;
    }
    else
    {
        Launch.AssemblyDependencies.Reset();
        Record->FallbackReason = Fault == EGirlSaviorGeneratedLaunchFault::UseFallback ? TEXT("Development fixture requested authored fallback.")
            : Diagnostics.Reason;
        if (Record->FallbackReason.IsEmpty())
        {
            Record->FallbackReason = CatalogErrors.IsEmpty() ? TEXT("Generated placement or required assets unavailable.")
                : FString::Join(CatalogErrors, TEXT(" "));
        }
        const auto* FallbackCatalog = Catalog;
        if (Fault == EGirlSaviorGeneratedLaunchFault::ImpossibleGeometryWithoutFallback)
        {
            PlanningCatalog->FallbackDefinition.Reset();
            FallbackCatalog = PlanningCatalog;
        }
        FString Reason;
        if (Fault == EGirlSaviorGeneratedLaunchFault::RejectPreflight
            || !ReadVerifiedAuthoredFallback(*FallbackCatalog, Launch.MissionSpec, Request, *Record, Reason))
        {
            UE_LOG(LogGirlSaviorGeneratedExpedition, Warning, TEXT("Preflight rejected mission=%s seed=%d shape=%s slot=%s attempts=%d reason=%s fallback=%s"),
                *Launch.MissionId.ToString(), Seed, *Diagnostics.ShapeId.ToString(), *Diagnostics.SlotId.ToString(), Diagnostics.Attempts,
                *Record->FallbackReason, *Reason);
            OutError = LOCTEXT("AssemblyUnavailable", "Не удалось собрать маршрут вылазки. Попробуйте ещё раз со Стола.");
            return false;
        }
    }
    Launch.AssemblyCatalog = Catalog;
    if (Fault == EGirlSaviorGeneratedLaunchFault::FailReadiness)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::Fail;
    }
    else if (Fault == EGirlSaviorGeneratedLaunchFault::TimeoutReadiness)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::RemainPending;
    }
    else if (Fault == EGirlSaviorGeneratedLaunchFault::MissingGateRegistration)
    {
        Launch.AssemblyReadinessTest = EGirlSaviorAssemblyReadinessTest::RemoveGeneratedGate;
    }
    Launch.AssemblyRecord = MoveTemp(Record);
    UE_LOG(LogGirlSaviorGeneratedExpedition, Display, TEXT("Assembly prepared run=%s seed=%d length=%d rooms=%d fallback=%d"),
        *Launch.RunId.ToString(), Launch.AssemblyRecord->Layout.Request.Seed, Launch.AssemblyRecord->Layout.PathLength,
        Launch.AssemblyRecord->Layout.Rooms.Num(), Launch.AssemblyRecord->bAuthoredFallback);
    return true;
#else
    return false;
#endif
}
}

#undef LOCTEXT_NAMESPACE
