// The campaign writer owns publication, readback and history. These operations only stage complete snapshots.
namespace GirlSavior::Visits
{
static FString LoadoutDigest(FGirlSaviorVisitLoadout Loadout)
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    FObjectAndNameAsStringProxyArchive Proxy(Writer, false);
    FArchive& Ar = Proxy;
    Ar << Loadout.MaximumHealth << Loadout.MaximumHealthMultiplier << Loadout.ActiveWeaponSlot;
    int32 Weapons = Loadout.WeaponSlots.Num(), Supports = Loadout.SupportSlots.Num();
    if (Weapons > 3 || Supports > 2) { return {}; }
    Ar << Weapons << Supports;
    for (auto& Row : Loadout.WeaponSlots) { FGirlSaviorExpeditionCheckpointWeapon::StaticStruct()->SerializeBin(Ar, &Row); }
    for (auto& Row : Loadout.SupportSlots) { FGirlSaviorExpeditionCheckpointSupportSlot::StaticStruct()->SerializeBin(Ar, &Row); }
    return Ar.IsError() ? FString{} : FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString();
}

static bool ValidEquipment(const FGirlSaviorCampaignState& State, const FGirlSaviorExpeditionCheckpoint& Point)
{
    const FName Slots[] = {State.ConfirmedLoadout.Slot1, State.ConfirmedLoadout.Slot2, State.ConfirmedLoadout.Slot3};
    if (!Point.Hero.WeaponSlots.IsEmpty())
    {
        if (Point.Hero.WeaponSlots.Num() != 3) { return false; }
        for (int32 Index = 0; Index < 3; ++Index)
        {
            if (Point.Hero.WeaponSlots[Index].WeaponId != Slots[Index]) { return false; }
        }
    }
    TSet<FName> Selected;
    for (const auto& Support : Point.SupportSlots)
    {
        if (Support.HeroineId.IsNone()) { continue; }
        if (!State.RescuedHeroineIds.Contains(Support.HeroineId) || Selected.Contains(Support.HeroineId)) { return false; }
        Selected.Add(Support.HeroineId);
    }
    return true;
}

static bool ApplyLoadout(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampaignState& State, const FGirlSaviorVisitLoadout& Loadout,
    FGirlSaviorExpeditionCheckpoint& Point)
{
    if (!FMath::IsFinite(Loadout.MaximumHealth) || Loadout.MaximumHealth <= 0.
        || !FMath::IsFinite(Loadout.MaximumHealthMultiplier) || Loadout.MaximumHealthMultiplier <= 0.
        || Loadout.WeaponSlots.Num() != Point.Hero.WeaponSlots.Num() || Loadout.SupportSlots.Num() != Point.SupportSlots.Num())
    {
        return false;
    }
    double Multiplier = 1.;
    if (State.Progression.GetUpgradeRank(EGirlSaviorProgressionUpgrade::MaximumHealth, NAME_None) > 0)
    {
        const auto* Offer = Camp.ProgressionRules
            ? Camp.ProgressionRules->FindPurchaseOffer(EGirlSaviorProgressionUpgrade::MaximumHealth, NAME_None) : nullptr;
        if (!Offer) { return false; }
        Multiplier = Offer->EffectMultiplier;
    }
    const double MaxHealth = Point.Hero.MaximumHealth / Point.Launch.MaximumHealthMultiplier * Multiplier;
    if (!FMath::IsNearlyEqual(Loadout.MaximumHealthMultiplier, Multiplier)
        || !FMath::IsNearlyEqual(Loadout.MaximumHealth, MaxHealth, .001)) { return false; }
    Point.Hero.Health = State.Visits.CurrentHealth > 0. ? FMath::Min(State.Visits.CurrentHealth, MaxHealth) : MaxHealth;
    Point.Hero.MaximumHealth = Loadout.MaximumHealth;
    Point.Launch.MaximumHealthMultiplier = Loadout.MaximumHealthMultiplier;
    Point.Hero.ActiveWeaponSlot = Loadout.ActiveWeaponSlot;
    for (const auto& Slot : Point.Hero.WeaponSlots)
    {
        if (!Slot.WeaponId.IsNone()) { Point.InactiveWeapons.Add(Slot); }
    }
    auto Weapons = Loadout.WeaponSlots;
    for (auto& Slot : Weapons)
    {
        const auto* Saved = Point.InactiveWeapons.FindByPredicate([&](const auto& Row) { return Row.WeaponId == Slot.WeaponId; });
        if (Saved && !Slot.WeaponId.IsNone())
        {
            Slot.FireCooldownSeconds = Saved->FireCooldownSeconds;
            Slot.ShotsInBurst = Saved->ShotsInBurst;
            Slot.SpreadResetRemainingSeconds = Saved->SpreadResetRemainingSeconds;
            Slot.RandomSeed = Saved->RandomSeed;
            Point.InactiveWeapons.RemoveAll([&](const auto& Row) { return Row.WeaponId == Slot.WeaponId; });
        }
    }
    Point.Hero.WeaponSlots = MoveTemp(Weapons);
    for (const auto& Slot : Point.SupportSlots)
    {
        if (!Slot.HeroineId.IsNone()) { Point.InactiveSupport.Add(Slot); }
    }
    auto Support = Loadout.SupportSlots;
    for (auto& Slot : Support)
    {
        if (Slot.HeroineId == GirlSavior::Story::LioraHeroineId)
        {
            Slot.ActiveRank = State.Progression.LioraChainLightningRank;
            Slot.PassiveRank = State.Progression.LioraStaticTraceRank;
        }
        const auto* Saved = Point.InactiveSupport.FindByPredicate([&](const auto& Row)
            { return Row.HeroineId == Slot.HeroineId && Row.ActiveAbilityId == Slot.ActiveAbilityId; });
        if (Saved && !Slot.HeroineId.IsNone())
        {
            const int32 ActiveRank = Slot.ActiveRank, PassiveRank = Slot.PassiveRank;
            Slot = *Saved;
            Slot.ActiveRank = ActiveRank;
            Slot.PassiveRank = PassiveRank;
            Point.InactiveSupport.RemoveAll([&](const auto& Row) { return Row.HeroineId == Slot.HeroineId; });
        }
    }
    Point.SupportSlots = MoveTemp(Support);
    Point.Experience.StartingExperience = State.Progression.BankedExperience;
    return ValidEquipment(State, Point) && Point.IsStructurallyValid();
}

static bool TransferCargo(FGirlSaviorCampaignState& State, FGirlSaviorExpeditionCheckpoint& Point,
    const TSet<FName>& KnownMaterials, FGirlSaviorVisitReceipt& Receipt)
{
    int64 Earned = 0;
    if (Point.Objective.bCompleted || !Point.Experience.TryGetFinalExperience(false, Earned)
        || Point.Experience.StartingExperience != State.Progression.BankedExperience) { return false; }
    Receipt.EnemyExperience = Point.Experience.EarnedExperience.EnemyExperience;
    State.Progression.BankedExperience = Earned;
    Point.Experience.StartingExperience = Earned;
    Point.Experience.EarnedExperience = {};
    auto& Bag = Point.Loot.Bag;
    for (const auto& Item : Bag.MaterialCounts)
    {
        int32& Stock = State.Warehouse.FindOrAdd(Item.Key);
        int32& Total = Point.DepositedMaterials.FindOrAdd(Item.Key);
        if (!KnownMaterials.Contains(Item.Key) || Item.Key == GirlSavior::Story::LioraCopperRingId
            || Item.Value <= 0 || Stock > MAX_int32 - Item.Value || Total > MAX_int32 - Item.Value) { return false; }
        Stock += Item.Value;
        Total += Item.Value;
        Receipt.Materials.Add(Item.Key, Item.Value);
    }
    for (const auto& Item : Bag.IndividualFinds)
    {
        if (Point.Launch.PersonalRequestId != GirlSavior::Story::LioraCopperRingId
            || Item != GirlSavior::ExpeditionRequests::MakeLioraCopperRingFind(Point.RunId)
            || State.Visits.HasDeliveredRequest(Point.RunId)
            || !GirlSavior::Story::CanSearchForLioraCopperRing(State)) { return false; }
        State.Warehouse.Add(Item.DefinitionId, 1);
        Receipt.DeliveredRequest = Item.DefinitionId;
        // The launch bindings still use this landmark when rebuilding the frozen route.
    }
    Bag = {};
    Point.RecordVersion = FGirlSaviorExpeditionCheckpoint::VisitRecordVersion;
    return Point.IsStructurallyValid();
}
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryBeginVisit(const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorVisitIntent& Intent, const FGirlSaviorExpeditionCheckpoint& Initial,
    const FGirlSaviorRuntimeExpeditionContent& Content, FText& Error)
{
    return CommitVisitTransition(Camp, Intent, EGirlSaviorVisitEvent::Begin, Error, &Initial, &Content);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TrySaveVisitCheckpoint(const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorVisitIntent& Intent, const FGirlSaviorExpeditionCheckpoint& Point, FText& Error,
    const FGirlSaviorRescueObjectiveReceipt* Rescue, bool bCompletesTeaching)
{
    if (!Camp.WeaponTable) { return FCommitResult::Rejected; }
    const auto* State = GetCommittedCampaignState();
    FGirlSaviorExpeditionSpec Spec;
    FGirlSaviorVisitReceipt Provenance;
    if (!State || !Camp.ResolveExpedition(Point.MissionId, Spec, Error)
        || !Point.IsStructurallyValid()
        || (Point.FrozenRescueChargeSeconds > 0.
            && Point.FrozenRescueChargeSeconds >= Spec.RescueChargeDurationSeconds)
        || (State->GetActiveExpeditionCheckpoint()
            && Point.FrozenRescueChargeSeconds > State->GetActiveExpeditionCheckpoint()->FrozenRescueChargeSeconds
            && Point.Trigger != EGirlSaviorExpeditionCheckpointTrigger::BeforeRescueActivation)
        || (!Point.Objective.bCompleted && !State->Visits.DescribeDeposit(Point,
            Spec.CombatLootProfile ? Spec.CombatLootProfile->OrdinaryMaterialId : NAME_None, Provenance)))
    {
        Error = LOCTEXT("MissingVisitReward", "Не удалось подтвердить источники добычи и опыта.");
        return FCommitResult::Rejected;
    }
    return CommitExpeditionCheckpoint(*Camp.WeaponTable, Intent.CampaignId, Intent.ExpectedGeneration,
        Point, Rescue, Error, bCompletesTeaching, nullptr, &Intent);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TrySuspendVisit(const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorVisitIntent& Intent, const FGirlSaviorExpeditionCheckpoint& Gateway,
    const TSet<FName>& KnownMaterials, FText& Error)
{
    return CommitVisitTransition(Camp, Intent, EGirlSaviorVisitEvent::Suspend, Error, &Gateway, nullptr, nullptr, &KnownMaterials);
}

bool UGirlSaviorCampaignSaveSubsystem::PreviewVisitResume(const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorVisitIntent& Intent, const FGirlSaviorVisitLoadout& Loadout,
    FGirlSaviorExpeditionCheckpoint& OutPoint, FText& Error) const
{
    const auto* State = GetCommittedCampaignState();
    const auto* Saved = State ? State->Visits.FindDoor(Intent.Visit.Door.DoorId) : nullptr;
    if (!Saved || !Intent.OperationId.IsValid() || Intent.CampaignId != GetCampaignId()
        || Intent.ExpectedGeneration != GetGeneration() || HasUncertainWrite() || State->Visits.PendingTransfer()
        || State->PendingExpeditionResultRunId.IsValid() || State->ResumeDestination != EGirlSaviorResumeDestination::Camp
        || Saved->Visit.Door != Intent.Visit.Door || Saved->Visit.RunId != Intent.Visit.RunId
        || int64(Saved->Visit.Number) + 1 != Intent.Visit.Number)
    {
        Error = LOCTEXT("ResumeVisitChanged", "Состояние приостановленного похода изменилось.");
        return false;
    }
    auto Candidate = Saved->Checkpoint;
    Candidate.OperationId = Intent.OperationId;
    FGirlSaviorExpeditionSpec Spec;
    if (!Camp.ResolveExpedition(Candidate.MissionId, Spec, Error)
        || (Candidate.FrozenRescueChargeSeconds > 0.
            && Candidate.FrozenRescueChargeSeconds >= Spec.RescueChargeDurationSeconds)
        || !GirlSavior::Visits::ApplyLoadout(Camp, *State, Loadout, Candidate)
        || !GirlSavior::Visits::ValidateVisitAdmission(Camp, *State, Candidate, Error))
    {
        return false;
    }
    OutPoint = MoveTemp(Candidate);
    return true;
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryResumeVisit(const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorVisitIntent& Intent, const FGirlSaviorRuntimeExpeditionContent& Content,
    const FGirlSaviorVisitLoadout& Loadout, FText& Error)
{
    return CommitVisitTransition(Camp, Intent, EGirlSaviorVisitEvent::Resume, Error, nullptr, &Content, &Loadout);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryAbandonVisit(const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorVisitIntent& Intent, FText& Error)
{
    return CommitVisitTransition(Camp, Intent, EGirlSaviorVisitEvent::Abandon, Error);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::CommitVisitTransition(const UGirlSaviorCampDefinition& Camp,
    const FGirlSaviorVisitIntent& Intent, EGirlSaviorVisitEvent Event, FText& Error,
    const FGirlSaviorExpeditionCheckpoint* Point, const FGirlSaviorRuntimeExpeditionContent* Content,
    const FGirlSaviorVisitLoadout* Loadout, const TSet<FName>* Materials)
{
    using namespace GirlSavior::Visits;
    using EEvent = EGirlSaviorVisitEvent;
    using EMode = EGirlSaviorExpeditionMode;
    check(IsInGameThread());
    const auto& Visit = Intent.Visit;
    const auto* State = GetCommittedCampaignState();
    Error = LOCTEXT("InvalidVisit", "Состояние похода изменилось. Проверьте сохранение.");
    if (!State || !Camp.WeaponTable || Intent.CampaignId != GetCampaignId() || !Visit.RunId.IsValid()
        || !Intent.OperationId.IsValid() || Visit.Number <= 0 || StorageState->bFixedTestExpedition) { return FCommitResult::Rejected; }
    const FString Digest = Point ? CheckpointDigest(*Point) : Loadout ? LoadoutDigest(*Loadout)
        : FSHA1::HashBuffer(&Intent.OperationId, sizeof(FGuid)).ToString();
    if (Digest.IsEmpty()) { return FCommitResult::Rejected; }
    const auto IsSame = [&](const FGirlSaviorVisitReceipt* Prior)
    {
        return Prior && Prior->Visit == Visit && Prior->OperationId == Intent.OperationId && Prior->Digest == Digest;
    };
    if (const auto* Prior = State->Visits.FindReceipt(Visit.RunId, Visit.Number, Event))
    {
        if (!IsSame(Prior)) { return FCommitResult::Rejected; }
        Error = FText::GetEmpty();
        return FCommitResult::AlreadyApplied;
    }
    if (StorageState->Pending)
    {
        const auto& Pending = *StorageState->Pending;
        const auto* Row = Pending.Candidate.State.Visits.FindReceipt(Visit.RunId, Visit.Number, Event);
        if (Pending.Kind != ECampaignWriteKind::Visit || !IsSame(Row) || Intent.ExpectedGeneration != GetGeneration())
        {
            // A definitively failed visit intent must not monopolize later visit requests.
            // Reconcile under the same lease before replacing its uncommitted candidate.
            if (Pending.Kind != ECampaignWriteKind::Visit
                || Intent.ExpectedGeneration != GetGeneration() || HasUncertainWrite())
            {
                return HasUncertainWrite() ? FCommitResult::Uncertain : FCommitResult::Rejected;
            }
            if (const auto Prior = StorageState->ResolvePendingForCommand(*Camp.WeaponTable, false, Error); Prior.IsSet())
                return *Prior;
        }
        else return StorageState->WritePendingCandidate(Camp.WeaponTable, Error);
    }
    if (Intent.ExpectedGeneration != GetGeneration() || GetGeneration() == MAX_int64 || State->Visits.PendingTransfer()
        || State->PendingExpeditionResultRunId.IsValid()
        || State->Visits.Receipts.Num() + State->Visits.Suspended.Num() + (Event == EEvent::Begin ? 3 : Event == EEvent::Abandon ? 0 : 2)
            > FGirlSaviorCampaignVisits::MaxReceipts
        || State->Visits.Receipts.ContainsByPredicate([&](const auto& Item) { return Item.OperationId == Intent.OperationId; }))
    {
        return FCommitResult::Rejected;
    }
    FGirlSaviorVisitDoor Expected;
    FGirlSaviorExpeditionSpec Spec;
    if (!ResolveDoor(Camp, *State, Visit.Door.MissionId, Expected, Error)
        || Visit.Door != Expected || !Camp.ResolveExpedition(Expected.MissionId, Spec, Error)) { return FCommitResult::Rejected; }
    FBank Candidate;
    Candidate.CampaignId = Intent.CampaignId;
    Candidate.State = StorageState->GetCommitBase();
    auto& Next = Candidate.State;
    auto& Book = Next.Visits;
    FGirlSaviorVisitReceipt Row;
    Row.Visit = Visit;
    Row.Event = Event;
    Row.Generation = GetGeneration() + 1;
    Row.OperationId = Intent.OperationId;
    Row.Digest = Digest;
    Row.MissionLabel = Spec.DisplayName.ToString();
    const auto* Active = State->GetActiveExpeditionCheckpoint();
    const auto* Saved = State->Visits.FindDoor(Expected.DoorId);
    if (Event == EEvent::Suspend)
    {
        if (!Active || Book.Active != Visit || !Point || !Materials
            || Point->Hero.Health <= 0. || !Expected.Matches(*Point) || Point->RunId != Visit.RunId
            || !Point->DepositedMaterials.OrderIndependentCompareEqual(Active->DepositedMaterials)
            || RouteDigest(*Active) != RouteDigest(*Point)
            || !Point->Route.MatchesFrozenRuntimeRoute(Active->Route)
            || !Point->Route.PreservesRuntimeRouteProgressFrom(Active->Route)
            || Point->Combat.Wave.NextGroupId < Active->Combat.Wave.NextGroupId
            || Point->Combat.Wave.GroupsCommitted < Active->Combat.Wave.GroupsCommitted
            || Point->Combat.Wave.GroupsRetired < Active->Combat.Wave.GroupsRetired
            || !Active->Combat.Wave.ServedIntroductionRoomIds.Difference(Point->Combat.Wave.ServedIntroductionRoomIds).IsEmpty()
            || !Active->Upgrades.CheckedSourceIds.Difference(Point->Upgrades.CheckedSourceIds).IsEmpty()
            || Active->Upgrades.AcquiredCardIds.ContainsByPredicate([&](FName Id)
                { return !Point->Upgrades.AcquiredCardIds.Contains(Id); })
            || Active->Combat.DefeatedAuthoredSources.ContainsByPredicate([&](const auto& Old)
                { return !Point->Combat.DefeatedAuthoredSources.ContainsByPredicate([&](const auto& Row)
                    { return Row.RoomId == Old.RoomId && Row.SourceId == Old.SourceId && Row.Kind == Old.Kind; }); })
            || !Algo::AllOf(Active->Loot.CombatByRoom, [&](const auto& Pair)
                { const auto* New = Point->Loot.CombatByRoom.Find(Pair.Key);
                  return New && New->CreditedOrdinaryKills >= Pair.Value.CreditedOrdinaryKills
                    && New->OrdinaryUnitsAwarded >= Pair.Value.OrdinaryUnitsAwarded; })
            || !PreservesRuntimeCampfireProgress(*Active, *Point)
            || !FGirlSaviorExpeditionCheckpointLaunch::StaticStruct()->CompareScriptStruct(&Active->Launch, &Point->Launch, 0)
            || !MatchesActiveExpedition(*Active, Point->RunId, Point->MissionId, Point->RunType, Point->Objective, Point->Experience)
            || (Spec.Mode == EMode::ResourceGathering && !PreservesResourceGatheringProgress(*Active, *Point))
            || (Spec.Mode == EMode::Reconnaissance && !PreservesReconnaissanceProgress(*Active, *Point))
            || !PreservesCheckpointLoot(Active->Loot, Point->Loot, nullptr, {})
            || !ValidateVisitAdmission(Camp, *State, *Point, Error)
            || Point->FrozenRescueChargeSeconds < Active->FrozenRescueChargeSeconds
            || (Point->FrozenRescueChargeSeconds > 0. && Point->FrozenRescueChargeSeconds >= Spec.RescueChargeDurationSeconds)
            || Point->Loot.Bag.IndividualFinds != Active->Loot.Bag.IndividualFinds
            || !IsEarlyGateway(*Point) || Saved || Book.Suspended.Num() >= FGirlSaviorCampaignVisits::MaxDoors)
        {
            return FCommitResult::Rejected;
        }
        Row.RouteDigest = RouteDigest(*Point);
        auto& Entry = Book.Suspended.AddDefaulted_GetRef();
        Entry.Visit = Visit;
        Entry.Checkpoint = *Point;
        if (!Book.DescribeDeposit(*Point, Spec.CombatLootProfile ? Spec.CombatLootProfile->OrdinaryMaterialId : NAME_None, Row)
            || !TransferCargo(Next, Entry.Checkpoint, *Materials, Row)) { return FCommitResult::Rejected; }
        Book.CurrentHealth = Point->Hero.Health;
        Next.HeroHealthFraction = float(Point->Hero.Health / Point->Hero.MaximumHealth);
        Book.CampApproach = Expected.DoorId;
        Book.Active = {};
        Next.ActiveExpeditionCheckpoint = {};
        Next.bHasActiveExpeditionCheckpoint = false;
        Next.ResumeDestination = EGirlSaviorResumeDestination::Camp;
    }
    else
    {
        if (Active || State->ResumeDestination != EGirlSaviorResumeDestination::Camp) { return FCommitResult::Rejected; }
        if (Event == EEvent::Begin)
        {
            if (Saved || !Point || !Content || Visit.Number != 1 || Book.HasRun(Visit.RunId)
                || Book.Suspended.Num() >= FGirlSaviorCampaignVisits::MaxDoors
                || Content->Catalog != Spec.LaunchPolicy.AssemblyCatalog.ToSoftObjectPath()
                || Point->Route.Assembly.Catalog != Content->Catalog
                || (Spec.Mode == EMode::WeaponSearch && Point->Launch.RewardWeaponId != Spec.RewardWeaponId)
                || (Spec.Mode == EMode::ResourceGathering && Point->Objective.ObjectiveId != Spec.ResourceGathering.ObjectiveId)
                || (Spec.Mode == EMode::Hunt && Point->Objective.ObjectiveId != Spec.Hunt.TargetInstanceId)
                || (Spec.Mode == EMode::Reconnaissance && Point->Reconnaissance != Spec.Reconnaissance)
                || FindExpeditionReceipt(*State, Visit.RunId) || StorageState->FindArchivedIntent(Visit.RunId)
                || FindRescueObjective(*State, Visit.RunId) || !Expected.Matches(*Point) || Visit.RunId != Point->RunId
                || Intent.OperationId != Point->OperationId || Point->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
                || !Point->DepositedMaterials.IsEmpty() || !Point->Loot.Bag.MaterialCounts.IsEmpty()
                || !Point->Loot.Bag.IndividualFinds.IsEmpty() || Point->FrozenRescueChargeSeconds != 0.
                || (!Point->Launch.PersonalRequestId.IsNone()
                    && (!GirlSavior::Story::CanSearchForLioraCopperRing(*State)
                        || Book.FindRequestReservation(Point->Launch.PersonalRequestId, Active).IsValid()))
                || Point->Experience.StartingExperience != State->Progression.BankedExperience
                || Point->Experience.EarnedExperience.EnemyExperience != 0
                || !ValidEquipment(*State, *Point) || !GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(Spec, *State, Error)
                || (Spec.Mode == EMode::HeroineRescue && (State->RescuedHeroineIds.Contains(Spec.RescuedHeroineId)
                    || Point->Objective.ObjectiveId != Spec.RescuedHeroineId))
                || (Spec.Mode == EMode::Hunt && !State->RescuedHeroineIds.Contains(Spec.Hunt.RequiredRescuedHeroineId))
                || (Book.CurrentHealth > 0. && Point->Hero.Health != FMath::Min(Book.CurrentHealth, Point->Hero.MaximumHealth)))
            {
                if (Point && Content)
                {
                    UE_LOG(LogTemp, Warning, TEXT("Visit rejected mission=%s expected=%s match=%d objective=%s rescue=%s catalog=%s spec=%s saved=%s xp=%lld/%lld loadout=%d"),
                        *Point->MissionId.ToString(), *Expected.MissionId.ToString(), Expected.Matches(*Point),
                        *Point->Objective.ObjectiveId.ToString(), *Spec.RescuedHeroineId.ToString(), *Content->Catalog.ToString(),
                        *Spec.LaunchPolicy.AssemblyCatalog.ToString(), *Point->Route.Assembly.Catalog.ToString(),
                        Point->Experience.StartingExperience, State->Progression.BankedExperience, ValidEquipment(*State, *Point));
                }
                return FCommitResult::Rejected;
            }
            FGirlSaviorRuntimeExpeditionDiagnostics Diagnostics;
            FGirlSaviorRuntimeExpeditionPlan Plan;
            if (!GirlSavior::ExpeditionAssembly::TryRestoreRuntimeExpeditionRoute(*Point, Point->DestinationMap, *Content, Plan, Diagnostics))
            {
                UE_LOG(LogTemp, Warning, TEXT("Visit restore failed mission=%s reason=%s subject=%s"),
                    *Point->MissionId.ToString(), *Diagnostics.Reason, *Diagnostics.SubjectId.ToString());
                Error = FText::FromString(Diagnostics.Reason);
                return FCommitResult::Rejected;
            }
            Next.LatestGeneratedDepartures.RemoveAll([&](const auto& Previous)
                { return Previous.MissionId == Expected.MissionId && Previous.RegionId == Point->Route.Runtime.RegionId; });
            Next.LatestGeneratedDepartures.Add({Expected.MissionId, Point->Route.Runtime.RegionId, Visit.RunId, Diagnostics.Geometry});
            Next.ActiveExpeditionCheckpoint = *Point;
            Next.OpenRunStartingExperience.Add(Visit.RunId, Point->Experience.StartingExperience);
            Row.RouteDigest = RouteDigest(*Point);
        }
        else
        {
            const bool bResume = Event == EEvent::Resume;
            if (!Saved || Saved->Visit.RunId != Visit.RunId || Saved->Visit.Door != Expected
                || Visit.Number != int64(Saved->Visit.Number) + int32(bResume)) { return FCommitResult::Rejected; }
            Row.RouteDigest = RouteDigest(Saved->Checkpoint);
            if (bResume)
            {
                if (!Loadout || !Content || Content->Catalog != Spec.LaunchPolicy.AssemblyCatalog.ToSoftObjectPath()
                    || !RestoreAgainstContent(Saved->Checkpoint, *Content, Error)) { return FCommitResult::Rejected; }
                if (!PreviewVisitResume(Camp, Intent, *Loadout, Next.ActiveExpeditionCheckpoint, Error))
                {
                    return FCommitResult::Rejected;
                }
            }
            else
            {
                Next.OpenRunStartingExperience.Remove(Visit.RunId);
            }
            Book.Suspended.RemoveAll([&](const auto& Entry) { return Entry.Visit.RunId == Visit.RunId; });
        }
        if (Event != EEvent::Abandon)
        {
            if (!ValidateVisitAdmission(Camp, *State, Next.ActiveExpeditionCheckpoint, Error))
            {
                UE_LOG(LogTemp, Warning, TEXT("Visit admission mismatch mission=%s"), *Expected.MissionId.ToString());
                return FCommitResult::Rejected;
            }
            Next.bHasActiveExpeditionCheckpoint = true;
            Next.ResumeDestination = EGirlSaviorResumeDestination::Expedition;
            Book.Active = Visit;
            const auto& Hero = Next.ActiveExpeditionCheckpoint.Hero;
            Book.CurrentHealth = Hero.Health;
            Next.HeroHealthFraction = float(Hero.Health / Hero.MaximumHealth);
        }
    }
    Book.Receipts.Add(MoveTemp(Row));
    const bool bValidBook = Book.IsValid(Next);
    if (!bValidBook || !ValidateCampaignContent(*Camp.WeaponTable, Next, Error))
    {
        UE_LOG(LogTemp, Warning, TEXT("Visit candidate rejected mission=%s book=%d reason=%s"),
            *Expected.MissionId.ToString(), bValidBook, *Error.ToString());
        return FCommitResult::Rejected;
    }
    return StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::Visit, Error);
}

FCommitResult UGirlSaviorCampaignSaveSubsystem::TryAcknowledgeTransfer(const UDataTable& Table,
    const FGirlSaviorVisitIntent& Intent, FText& Error)
{
    check(IsInGameThread());
    const auto* State = GetCommittedCampaignState();
    if (!State || Intent.CampaignId != GetCampaignId()) { return FCommitResult::Rejected; }
    const auto* Row = State->Visits.FindReceipt(Intent.Visit.RunId, Intent.Visit.Number, EGirlSaviorVisitEvent::Suspend);
    if (!Row || Row->Visit != Intent.Visit || Row->OperationId != Intent.OperationId) { return FCommitResult::Rejected; }
    if (Row->bAcknowledged) { Error = FText::GetEmpty(); return FCommitResult::AlreadyApplied; }
    if (Intent.ExpectedGeneration != GetGeneration() || State->Visits.PendingTransfer() != Row) { return FCommitResult::Rejected; }
    if (StorageState->Pending)
    {
        if (StorageState->Pending->Kind != ECampaignWriteKind::TransferAcknowledgement) { return FCommitResult::Uncertain; }
        return StorageState->WritePendingCandidate(&Table, Error);
    }
    FBank Candidate;
    Candidate.CampaignId = Intent.CampaignId;
    Candidate.State = StorageState->GetCommitBase();
    Candidate.State.Visits.Receipts.Last().bAcknowledged = true;
    return StorageState->BeginCommit(MoveTemp(Candidate), ECampaignWriteKind::TransferAcknowledgement, Error);
}

FGirlSaviorDoorProjection UGirlSaviorCampaignSaveSubsystem::ProjectVisitDoor(const UGirlSaviorCampDefinition& Camp,
    FName MissionId, const FGirlSaviorRuntimeExpeditionContent* SelectedContent) const
{
    using EState = EGirlSaviorVisitAvailability;
    FGirlSaviorDoorProjection View;
    const auto* State = GetCommittedCampaignState();
    if (!State) { return View; }
    View.CampaignId = GetCampaignId();
    View.Generation = GetGeneration();
    const auto& Book = State->Visits;
    const auto* Saved = Book.FindDoor(MissionId);
    const bool bActive = Book.Active.RunId.IsValid() && Book.Active.Door.DoorId == MissionId;
    const auto* Point = Saved ? &Saved->Checkpoint : bActive ? State->GetActiveExpeditionCheckpoint() : nullptr;
    if (Point)
    {
        View.RunId = Point->RunId;
        View.VisitNumber = Saved ? Saved->Visit.Number : Book.Active.Number;
        View.Marker = Point->Marker;
        View.Objective = Point->Objective;
        const auto* Pending = Book.PendingTransfer();
        View.bPendingTransfer = Pending && Pending->Visit.RunId == View.RunId;
    }
    FGirlSaviorExpeditionSpec Spec;
    FText Error;
    if (HasUncertainWrite() || !GirlSavior::Visits::ResolveDoor(Camp, *State, MissionId, View.Door, Error)
        || !Camp.ResolveExpedition(MissionId, Spec, Error)) { return View; }
    if (Point)
    {
        if (View.Door != (Saved ? Saved->Visit.Door : Book.Active.Door)
            || (SelectedContent && !GirlSavior::Visits::RestoreAgainstContent(*Point, *SelectedContent, Error))) { return View; }
        View.Availability = Saved ? EState::Suspended : EState::Active;
    }
    else if ((Spec.Mode == EGirlSaviorExpeditionMode::HeroineRescue && State->RescuedHeroineIds.Contains(Spec.RescuedHeroineId))
        || (Spec.Mode == EGirlSaviorExpeditionMode::Reconnaissance && State->UnlockedRegionIds.Contains(Spec.Reconnaissance.TargetRegionId)))
    {
        View.Availability = EState::Completed;
    }
    else if (!GirlSavior::ExpeditionAccess::ValidateExpeditionCampaignAccess(Spec, *State, Error)
        || (Spec.Mode == EGirlSaviorExpeditionMode::Hunt && !State->RescuedHeroineIds.Contains(Spec.Hunt.RequiredRescuedHeroineId)))
    {
        View.Availability = EState::Locked;
    }
    else { View.Availability = EState::Available; }
    return View;
}
