#include "Save/GirlSaviorCampaignVisits.h"

#include "Camp/GirlSaviorCampDefinition.h"
#include "Expeditions/GirlSaviorExpeditionCatalog.h"
#include "Misc/SecureHash.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorRuntimeExpeditionCheckpoint.h"
#include "Save/GirlSaviorVisitRoute.h"
#include "Serialization/MemoryWriter.h"
#include "Story/GirlSaviorRelationshipProgression.h"

namespace GirlSavior::Visits
{
using EEvent = EGirlSaviorVisitEvent;
using ERun = EGirlSaviorExpeditionResultRunType;
using EMode = EGirlSaviorExpeditionMode;

bool ResolveDoor(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampaignState& State, FName MissionId,
    FGirlSaviorVisitDoor& OutDoor, FText& Error)
{
    OutDoor = {};
    FGirlSaviorExpeditionSpec Spec;
    if (!Camp.ExpeditionCatalog || !Camp.ResolveExpedition(MissionId, Spec, Error)) { return false; }
    const auto* Definition = Camp.ExpeditionCatalog->FindUniqueExpedition(MissionId, Error);
    if (!Definition) { return false; }
    ERun Mode;
    switch (Spec.Mode)
    {
    case EMode::WeaponSearch:
        Mode = State.UnlockedWeaponIds.Contains(Spec.RewardWeaponId) ? ERun::ResourceReplay : ERun::Weapon;
        if (Mode == ERun::ResourceReplay && !Spec.CanReplayForResources()) { return false; }
        break;
    case EMode::HeroineRescue: Mode = ERun::HeroineRescue; break;
    case EMode::ResourceGathering: Mode = ERun::ResourceGathering; break;
    case EMode::Hunt: Mode = ERun::Hunt; break;
    case EMode::Reconnaissance: Mode = ERun::Reconnaissance; break;
    default: return false;
    }
    // A replay uses the same physical entrance even after the reward changes its effective mode.
    OutDoor = {MissionId, MissionId, Spec.RegionId, Definition->GetFName(), Mode};
    return !Spec.RegionId.IsNone();
}

bool RestoreAgainstContent(const FGirlSaviorExpeditionCheckpoint& Point,
    const FGirlSaviorRuntimeExpeditionContent& Content, FText& Error)
{
    FGirlSaviorRuntimeExpeditionPlan Plan;
    FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
    if (!ExpeditionAssembly::TryRestoreRuntimeExpeditionRoute(Point, Point.DestinationMap, Content, Plan, Diagnostics))
    {
        Error = FText::FromString(Diagnostics.Reason);
        return false;
    }
    return true;
}

FString CheckpointDigest(const FGirlSaviorExpeditionCheckpoint& Point)
{
    auto Copy = Point;
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    if (!Copy.Serialize(Writer) || Writer.IsError()) { return {}; }
    return FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString();
}

static bool Count(FArchive& Ar, int32& Size, int32 Limit)
{
    if (Ar.IsError()) { return false; }
    Ar << Size;
    if (Size < 0 || Size > Limit || Ar.IsError()) { Ar.SetError(); return false; }
    return true;
}

static void Text(FArchive& Ar, FString& Value, int32 Limit = 4096)
{
    int32 Size = 0;
    if (Ar.IsSaving())
    {
        FTCHARToUTF8 Utf8(*Value);
        Size = Utf8.Length();
        if (Count(Ar, Size, Limit) && Size) { Ar.Serialize(const_cast<ANSICHAR*>(Utf8.Get()), Size); }
    }
    else if (Count(Ar, Size, Limit))
    {
        TArray<ANSICHAR, TInlineAllocator<128>> Bytes;
        Bytes.SetNumUninitialized(Size + 1);
        if (Size) { Ar.Serialize(Bytes.GetData(), Size); }
        if (Ar.IsError()) { return; }
        Bytes[Size] = 0;
        Value = UTF8_TO_TCHAR(Bytes.GetData());
        FTCHARToUTF8 Check(*Value);
        if (Check.Length() != Size || FMemory::Memcmp(Check.Get(), Bytes.GetData(), Size)) { Ar.SetError(); }
    }
}

static void Name(FArchive& Ar, FName& Value)
{
    FString Spelling = Ar.IsSaving() ? Value.ToString() : FString();
    Text(Ar, Spelling);
    if (Ar.IsLoading() && !Ar.IsError())
    {
        if (Spelling.Len() >= NAME_SIZE) { Ar.SetError(); return; }
        Value = FName(*Spelling);
    }
}

static void Key(FArchive& Ar, FGirlSaviorVisitKey& Visit)
{
    Name(Ar, Visit.Door.DoorId);
    Name(Ar, Visit.Door.MissionId);
    Name(Ar, Visit.Door.RegionId);
    Name(Ar, Visit.Door.LocationId);
    Ar << Visit.Door.Mode << Visit.RunId << Visit.Number;
}

void SerializeReceipt(FArchive& Ar, FGirlSaviorVisitReceipt& Row)
{
    Key(Ar, Row.Visit);
    Ar << Row.OperationId << Row.Event << Row.Generation << Row.EnemyExperience << Row.bAcknowledged;
    Text(Ar, Row.Digest, 40);
    Text(Ar, Row.RouteDigest, 40);
    Text(Ar, Row.MissionLabel);
    Name(Ar, Row.DeliveredRequest);
    int32 MaterialCount = Row.Materials.Num();
    if (!Count(Ar, MaterialCount, 128)) { return; }
    TArray<FName> Sorted;
    if (Ar.IsSaving()) { Row.Materials.GetKeys(Sorted); Sorted.Sort(FNameLexicalLess()); }
    else { Row.Materials.Reset(); }
    for (int32 Index = 0; Index < MaterialCount && !Ar.IsError(); ++Index)
    {
        FName Id = Ar.IsSaving() ? Sorted[Index] : NAME_None;
        Name(Ar, Id);
        int32 Amount = Ar.IsSaving() ? Row.Materials.FindChecked(Id) : 0;
        Ar << Amount;
        if (Ar.IsLoading())
        {
            if (Id.IsNone() || Amount <= 0 || Row.Materials.Contains(Id)) { Ar.SetError(); return; }
            Row.Materials.Add(Id, Amount);
        }
    }
    int32 CacheCount = Row.PaidCaches.Num();
    if (!Count(Ar, CacheCount, 512)) { return; }
    if (Ar.IsLoading()) { Row.PaidCaches.SetNum(CacheCount); }
    for (auto& Cache : Row.PaidCaches) { Name(Ar, Cache); }
    int32 CreditCount = Row.Credits.Num();
    if (!Count(Ar, CreditCount, 512 * 64 + 512)) { return; }
    if (Ar.IsLoading()) { Row.Credits.Reset(); }
    for (int32 Index = 0; Index < CreditCount && !Ar.IsError(); ++Index)
    {
        auto& Credit = Ar.IsLoading() ? Row.Credits.AddDefaulted_GetRef() : Row.Credits[Index];
        Name(Ar, Credit.SourceId);
        Name(Ar, Credit.MaterialId);
        Ar << Credit.Units << Credit.Experience;
    }
}
}

bool FGirlSaviorCampaignVisits::Serialize(FArchive& Ar)
{
    using namespace GirlSavior::Visits;
    if (!Ar.IsPersistent() || (!Ar.IsSaving() && !Ar.IsLoading())) { return false; }
    uint8 Version = 1;
    Ar << Version;
    if (Version != 1) { Ar.SetError(); return true; }
    Key(Ar, Active);
    Name(Ar, CampApproach);
    Ar << CurrentHealth;
    int32 Doors = Suspended.Num();
    if (!Count(Ar, Doors, MaxDoors)) { return true; }
    if (Ar.IsLoading()) { Suspended.SetNum(Doors); }
    for (auto& Row : Suspended)
    {
        Key(Ar, Row.Visit);
        Text(Ar, Row.PayloadHash, 64);
        Ar << Row.PayloadSize;
        if (Ar.IsError() || Row.PayloadSize < 0 || Row.PayloadSize > 16 * 1024 * 1024
            || (Row.PayloadSize == 0 ? !Row.PayloadHash.IsEmpty() : Row.PayloadHash.Len() != 64))
        {
            Ar.SetError();
            return true;
        }
        if (!Row.PayloadSize && (!Row.Checkpoint.Serialize(Ar) || Ar.IsError())) { Ar.SetError(); return true; }
    }
    int32 Pages = ReceiptPageHashes.Num();
    if (!Count(Ar, Pages, MaxReceipts / 64)) { return true; }
    if (Ar.IsLoading()) { ReceiptPageHashes.SetNum(Pages); }
    for (auto& Hash : ReceiptPageHashes) { Text(Ar, Hash, 64); }
    int32 Events = Receipts.Num();
    if (!Count(Ar, Events, Ar.IsLoading() ? 127 : MaxReceipts)) { return true; }
    if (Ar.IsLoading()) { Receipts.Reset(); }
    for (int32 Index = 0; Index < Events && !Ar.IsError(); ++Index)
    {
        if (Ar.IsLoading()) { Receipts.AddDefaulted(); }
        SerializeReceipt(Ar, Receipts[Index]);
    }
    return true;
}

bool FGirlSaviorCampaignVisits::Identical(const FGirlSaviorCampaignVisits* Other, uint32 PortFlags) const
{
    if (this == Other) { return true; }
    if (!Other) { return Receipts.IsEmpty() && Suspended.IsEmpty() && Active == FGirlSaviorVisitKey{}
        && CampApproach.IsNone() && CurrentHealth == 0.; }
    if (Active != Other->Active || CampApproach != Other->CampApproach || CurrentHealth != Other->CurrentHealth
        || Receipts.Num() != Other->Receipts.Num() || Suspended.Num() != Other->Suspended.Num()) { return false; }
    auto A = *this;
    auto B = *Other;
    TArray<uint8> Left, Right;
    FMemoryWriter First(Left, true), Second(Right, true);
    return A.Serialize(First) && B.Serialize(Second) && !First.IsError() && !Second.IsError() && Left == Right;
}

bool FGirlSaviorVisitDoor::Matches(const FGirlSaviorExpeditionCheckpoint& Point) const
{
    // The original Liora kit predates the Camp region split and keeps its serialized assembly region.
    const bool bOriginalLioraKit = MissionId == TEXT("Rescue.Liora") && Mode == EGirlSaviorExpeditionResultRunType::HeroineRescue
        && RegionId == TEXT("Abyss.Start") && Point.Route.Runtime.RegionId == TEXT("Abyss")
        && Point.Route.Assembly.Catalog == FSoftObjectPath(TEXT("/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing.DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing"));
    return !DoorId.IsNone() && DoorId == MissionId && MissionId == Point.MissionId && Mode == Point.RunType
        && !LocationId.IsNone() && (RegionId == Point.Route.Runtime.RegionId || bOriginalLioraKit) && Point.Route.IsRuntimeGenerated()
        && (Point.Launch.MissionDefinition.IsNull() || Point.Launch.MissionDefinition.GetAssetFName() == LocationId);
}

const FGirlSaviorSuspendedVisit* FGirlSaviorCampaignVisits::FindDoor(FName DoorId) const
{
    return Suspended.FindByPredicate([DoorId](const auto& Row) { return Row.Visit.Door.DoorId == DoorId; });
}

const FGirlSaviorVisitReceipt* FGirlSaviorCampaignVisits::FindReceipt(FGuid RunId, int32 Number, EGirlSaviorVisitEvent Event) const
{
    return Receipts.FindByPredicate([=](const auto& Row)
        { return Row.Visit.RunId == RunId && Row.Visit.Number == Number && Row.Event == Event; });
}

const FGirlSaviorVisitReceipt* FGirlSaviorCampaignVisits::PendingTransfer() const
{
    return Receipts.FindByPredicate([](const auto& Row)
        { return Row.Event == EGirlSaviorVisitEvent::Suspend && !Row.bAcknowledged; });
}

bool FGirlSaviorCampaignVisits::HasRun(FGuid RunId) const
{
    return Receipts.ContainsByPredicate([RunId](const auto& Row) { return Row.Visit.RunId == RunId; });
}

bool FGirlSaviorCampaignVisits::DescribeDeposit(const FGirlSaviorExpeditionCheckpoint& Point, FName OrdinaryMaterial,
    FGirlSaviorVisitReceipt& Out) const
{
    TMap<FName, int64> PriorUnits;
    TMap<FName, int64> PriorExperience;
    TSet<FName> Paid;
    for (const auto& Row : Receipts)
    {
        if (Row.Visit.RunId != Point.RunId || Row.Event != EGirlSaviorVisitEvent::Suspend) { continue; }
        Paid.Append(Row.PaidCaches);
        for (const auto& Credit : Row.Credits)
        {
            if (!Row.PaidCaches.Contains(Credit.SourceId))
            {
                PriorUnits.FindOrAdd(Credit.SourceId) += Credit.Units;
                int64& Total = PriorExperience.FindOrAdd(Credit.SourceId);
                if (Credit.Experience > MAX_int64 - Total) { return false; }
                Total += Credit.Experience;
            }
        }
    }
    for (const auto& Cache : Point.Loot.Caches)
    {
        if (!Cache.Value.bOpened || Paid.Contains(Cache.Key)) { continue; }
        Out.PaidCaches.Add(Cache.Key);
        for (const auto& Award : Cache.Value.ResolvedAwards)
        {
            Out.Credits.Add({Cache.Key, Award.MaterialId, Award.Count, 0});
        }
    }
    int64 Remaining = Point.Experience.EarnedExperience.EnemyExperience;
    const int64 Rate = Point.Experience.Rules.ExperiencePerEnemy;
    for (const auto& Room : Point.Loot.CombatByRoom)
    {
        const int64 Units = Room.Value.OrdinaryUnitsAwarded - PriorUnits.FindRef(Room.Key);
        const int64 Experience = int64(Room.Value.CreditedOrdinaryKills) * Rate - PriorExperience.FindRef(Room.Key);
        if (Units < 0 || (Units && OrdinaryMaterial.IsNone()) || Experience < 0 || Experience > Remaining) { return false; }
        if (Units || Experience) { Out.Credits.Add({Room.Key, Units ? OrdinaryMaterial : NAME_None, int32(Units), Experience}); }
        Remaining -= Experience;
    }
    for (const auto& Defeat : Point.Combat.DefeatedAuthoredSources)
    {
        if (!Remaining || PriorExperience.Contains(Defeat.SourceId)) { continue; }
        if (Remaining < Rate) { return false; }
        Out.Credits.Add({Defeat.SourceId, NAME_None, 0, Rate});
        Remaining -= Rate;
    }
    if (Remaining != 0) { return false; }
    Out.PaidCaches.Sort(FNameLexicalLess());
    Out.Credits.Sort([](const auto& Left, const auto& Right)
    {
        return Left.SourceId == Right.SourceId ? Left.MaterialId.LexicalLess(Right.MaterialId)
            : Left.SourceId.LexicalLess(Right.SourceId);
    });
    TMap<FName, int32> Expected;
    for (const auto& Credit : Out.Credits)
    {
        if (!Credit.Units) { continue; }
        int32& Count = Expected.FindOrAdd(Credit.MaterialId);
        if (Credit.Units < 0 || Credit.Units > MAX_int32 - Count) { return false; }
        Count += Credit.Units;
    }
    return Expected.OrderIndependentCompareEqual(Point.Loot.Bag.MaterialCounts);
}

bool FGirlSaviorCampaignVisits::HasDeliveredRequest(FGuid RunId) const
{
    return Receipts.ContainsByPredicate([RunId](const auto& Row)
    {
        return Row.Visit.RunId == RunId && Row.Event == EGirlSaviorVisitEvent::Suspend && !Row.DeliveredRequest.IsNone();
    });
}

FGuid FGirlSaviorCampaignVisits::FindRequestReservation(FName RequestId,
    const FGirlSaviorExpeditionCheckpoint* ActiveCheckpoint) const
{
    if (RequestId.IsNone()) { return {}; }
    if (ActiveCheckpoint && ActiveCheckpoint->Launch.PersonalRequestId == RequestId
        && !HasDeliveredRequest(ActiveCheckpoint->RunId))
    {
        return ActiveCheckpoint->RunId;
    }
    for (const auto& Entry : Suspended)
    {
        if (Entry.Checkpoint.Launch.PersonalRequestId == RequestId && !HasDeliveredRequest(Entry.Visit.RunId))
        {
            return Entry.Visit.RunId;
        }
    }
    return {};
}

bool FGirlSaviorCampaignVisits::IsValid(const FGirlSaviorCampaignState& State) const
{
    if (State.OpenRunStartingExperience.Num() > Suspended.Num() + int32(Active.RunId.IsValid()))
    {
        return false;
    }
    for (const auto& Entry : State.OpenRunStartingExperience)
    {
        if (!Entry.Key.IsValid() || Entry.Value < 0 || Entry.Value > State.Progression.BankedExperience
            || (Entry.Key != Active.RunId && !Suspended.ContainsByPredicate([&Entry](const auto& Row)
                { return Row.Visit.RunId == Entry.Key; })))
        {
            return false;
        }
    }
    using namespace GirlSavior::Visits;
    if (!FMath::IsFinite(CurrentHealth) || CurrentHealth < 0. || Suspended.Num() + int32(Active.RunId.IsValid()) > MaxDoors
        || Receipts.Num() > MaxReceipts || (Receipts.IsEmpty() && (CurrentHealth != 0. || !CampApproach.IsNone()))) { return false; }
    TMap<FGuid, const FGirlSaviorVisitReceipt*> Last;
    TMap<FGuid, TMap<FName, int32>> Delivered;
    TMap<FGuid, TSet<FName>> Caches;
    TSet<FGuid> Operations;
    TSet<FGuid> DeliveredRequests;
    FName LastApproach;
    int64 LastGeneration = 0;
    for (const auto& Row : Receipts)
    {
        const auto& Visit = Row.Visit;
        if (!Visit.RunId.IsValid() || Visit.Number <= 0 || !Row.OperationId.IsValid() || Operations.Contains(Row.OperationId)
            || Row.Generation <= LastGeneration || Row.Digest.Len() != 40 || Row.RouteDigest.Len() != 40
            || Row.MissionLabel.IsEmpty() || Row.EnemyExperience < 0 || Row.Event > EEvent::Settle
            || Visit.Door.DoorId.IsNone() || Visit.Door.DoorId != Visit.Door.MissionId
            || Visit.Door.LocationId.IsNone() || Visit.Door.RegionId.IsNone()
            || Visit.Door.Mode > EGirlSaviorExpeditionResultRunType::Reconnaissance) { return false; }
        Operations.Add(Row.OperationId);
        LastGeneration = Row.Generation;
        const auto* Prior = Last.FindRef(Visit.RunId);
        if (!Prior)
        {
            if (Row.Event != EEvent::Begin || Visit.Number != 1) { return false; }
        }
        else
        {
            if (Prior->Visit.Door != Visit.Door || Prior->RouteDigest != Row.RouteDigest
                || Visit.Number != int64(Prior->Visit.Number) + (Row.Event == EEvent::Resume)
                || (Prior->Event == EEvent::Suspend
                    ? (!Prior->bAcknowledged || (Row.Event != EEvent::Resume && Row.Event != EEvent::Abandon))
                    : ((Prior->Event != EEvent::Begin && Prior->Event != EEvent::Resume)
                        || (Row.Event != EEvent::Suspend && Row.Event != EEvent::Settle)))) { return false; }
        }
        if (Row.Event == EEvent::Suspend)
        {
            if (!Row.DeliveredRequest.IsNone())
            {
                if (DeliveredRequests.Contains(Visit.RunId) || Row.DeliveredRequest != GirlSavior::ExpeditionRequests::LioraCopperRingId
                    || Visit.Door.Mode != ERun::ResourceGathering
                    || (State.Warehouse.FindRef(Row.DeliveredRequest) != 1
                        && !State.Story.HasCompletedScene(GirlSavior::Story::LioraHandoverSceneId))) { return false; }
                DeliveredRequests.Add(Visit.RunId);
            }
            if (!Row.bAcknowledged && (&Row != &Receipts.Last() || State.PendingExpeditionResultRunId.IsValid()
                || State.ResumeDestination != EGirlSaviorResumeDestination::Camp)) { return false; }
            auto& Totals = Delivered.FindOrAdd(Visit.RunId);
            TMap<FName, int32> FromSources;
            int64 Experience = 0;
            for (const auto& Credit : Row.Credits)
            {
                if (Credit.SourceId.IsNone() || Credit.Experience < 0 || Credit.Experience > MAX_int64 - Experience
                    || Credit.Units < 0 || Credit.MaterialId.IsNone() != (Credit.Units == 0)) { return false; }
                Experience += Credit.Experience;
                if (Credit.Units)
                {
                    int32& Amount = FromSources.FindOrAdd(Credit.MaterialId);
                    if (Credit.Units > MAX_int32 - Amount) { return false; }
                    Amount += Credit.Units;
                }
            }
            if (Experience != Row.EnemyExperience || !FromSources.OrderIndependentCompareEqual(Row.Materials)) { return false; }
            for (const auto& Item : Row.Materials)
            {
                int32& Amount = Totals.FindOrAdd(Item.Key);
                if (Item.Key.IsNone() || Item.Value <= 0 || Amount > MAX_int32 - Item.Value) { return false; }
                Amount += Item.Value;
            }
            auto& Paid = Caches.FindOrAdd(Visit.RunId);
            for (FName Id : Row.PaidCaches)
            {
                if (Id.IsNone() || Paid.Contains(Id)) { return false; }
                Paid.Add(Id);
            }
        }
        else if (!Row.Materials.IsEmpty() || !Row.Credits.IsEmpty() || !Row.PaidCaches.IsEmpty() || Row.EnemyExperience || Row.bAcknowledged
            || !Row.DeliveredRequest.IsNone()) { return false; }
        if (Row.Event == EEvent::Suspend || Row.Event == EEvent::Settle) { LastApproach = Visit.Door.DoorId; }
        Last.Add(Visit.RunId, &Row);
    }
    if (LastApproach != CampApproach) { return false; }
    TSet<FName> Doors;
    TSet<FGuid> Runs;
    TSet<FName> Reservations;
    const auto Check = [&](const FGirlSaviorVisitKey& Visit, const FGirlSaviorExpeditionCheckpoint& Point, bool bSuspended)
    {
        const auto* Row = Last.FindRef(Visit.RunId);
        if (!Row || Row->Visit != Visit || Visit.RunId != Point.RunId || !Visit.Door.Matches(Point)
            || !Point.IsStructurallyValid() || !MatchesRouteDigest(Point, Row->RouteDigest)
            || Doors.Contains(Visit.Door.DoorId) || Runs.Contains(Visit.RunId)
            || !Point.DepositedMaterials.OrderIndependentCompareEqual(Delivered.FindRef(Visit.RunId))
            || (bSuspended ? (Row->Event != EEvent::Suspend || !IsEarlyGateway(Point) || Point.Objective.bCompleted
                    || !Point.Loot.Bag.MaterialCounts.IsEmpty() || !Point.Loot.Bag.IndividualFinds.IsEmpty())
                : (Row->Event != EEvent::Begin && Row->Event != EEvent::Resume))) { return false; }
        const auto* History = State.FindLatestGeneratedDeparture(Point.MissionId, Point.Route.Runtime.RegionId);
        if (!History || History->RunId != Point.RunId) { return false; }
        if (!Point.Launch.PersonalRequestId.IsNone())
        {
            if (DeliveredRequests.Contains(Visit.RunId))
            {
                if (Point.Loot.Bag.IndividualFinds.ContainsByPredicate([](const auto& Find)
                    { return Find.FindKind == EGirlSaviorRunFindKind::RequestItem; })) { return false; }
            }
            else
            {
                if (Reservations.Contains(Point.Launch.PersonalRequestId)
                    || !GirlSavior::Story::CanSearchForLioraCopperRing(State)) { return false; }
                Reservations.Add(Point.Launch.PersonalRequestId);
            }
        }
        if (const auto* Paid = Caches.Find(Visit.RunId))
        {
            for (const auto& Id : *Paid)
            {
                const auto* Cache = Point.Loot.Caches.Find(Id);
                if (!Cache || !Cache->bOpened) { return false; }
            }
        }
        Runs.Add(Visit.RunId);
        Doors.Add(Visit.Door.DoorId);
        return true;
    };
    if (Active.RunId.IsValid())
    {
        if (!State.bHasActiveExpeditionCheckpoint || !Check(Active, State.ActiveExpeditionCheckpoint, false)
            || CurrentHealth != State.ActiveExpeditionCheckpoint.Hero.Health) { return false; }
    }
    else if (Active != FGirlSaviorVisitKey{} || (State.bHasActiveExpeditionCheckpoint && !Receipts.IsEmpty())) { return false; }
    for (const auto& Entry : Suspended)
    {
        if (!Check(Entry.Visit, Entry.Checkpoint, true)) { return false; }
    }
    for (const auto& Pair : Last)
    {
        const bool bClosed = Pair.Value->Event == EEvent::Settle || Pair.Value->Event == EEvent::Abandon;
        if (Runs.Contains(Pair.Key) == bClosed) { return false; }
    }
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS || (UE_BUILD_DEVELOPMENT && !WITH_EDITOR)
bool GirlSavior::Visits::AppendCapacityRecord(FGirlSaviorCampaignState& State, FGuid CampaignId,
    const FGirlSaviorVisitDoor& Door, const FGirlSaviorExpeditionCheckpoint& Early,
    const FGirlSaviorExpeditionRouteGeometry& Geometry, const FString& Label)
{
    if (!CampaignId.IsValid() || !Door.Matches(Early) || !IsEarlyGateway(Early) || !Geometry.IsValid()) { return false; }
    auto& Book = State.Visits;
    if (Book.FindDoor(Door.DoorId)) { return false; }
    if (!Book.Receipts.IsEmpty()) { Book.Receipts.Last().bAcknowledged = true; }
    auto& Record = Book.Suspended.AddDefaulted_GetRef();
    Record.Visit = {Door, Early.RunId, 1};
    Record.Checkpoint = Early;
    Record.Checkpoint.RecordVersion = FGirlSaviorExpeditionCheckpoint::VisitRecordVersion;
    Record.Checkpoint.DepositedMaterials = Early.Loot.Bag.MaterialCounts;
    Record.Checkpoint.Loot.Bag.MaterialCounts.Reset();
    State.LatestGeneratedDepartures.Add({Door.MissionId, Door.RegionId, Early.RunId, Geometry});
    Book.CurrentHealth = Early.Hero.Health;
    Book.CampApproach = Door.DoorId;
    for (const auto Type : {EEvent::Begin, EEvent::Suspend})
    {
        auto& ReceiptRow = Book.Receipts.AddDefaulted_GetRef();
        ReceiptRow.Visit = Record.Visit;
        ReceiptRow.Event = Type;
        ReceiptRow.OperationId = Type == EEvent::Begin ? Early.RunId : Early.OperationId;
        ReceiptRow.Generation = Book.Receipts.Num();
        ReceiptRow.RouteDigest = RouteDigest(Early);
        ReceiptRow.Digest = CheckpointDigest(Early);
        ReceiptRow.MissionLabel = Label;
        if (Type == EEvent::Suspend)
        {
            ReceiptRow.Materials = Early.Loot.Bag.MaterialCounts;
            for (const auto& Item : ReceiptRow.Materials) { State.Warehouse.FindOrAdd(Item.Key) += Item.Value; }
            if (!Book.DescribeDeposit(Early, NAME_None, ReceiptRow)) { return false; }
        }
    }
    return true;
}
#endif
