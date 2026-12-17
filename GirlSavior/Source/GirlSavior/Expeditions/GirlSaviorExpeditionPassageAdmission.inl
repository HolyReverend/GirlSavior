bool UGirlSaviorExpeditionSessionSubsystem::PreparePassageLaunch(UWorld& World, const UGirlSaviorCampDefinition& Camp,
    const GirlSavior::Passage::FTicket& Ticket, FText& OutError)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(GS61_Selection);
    const auto Reject = [&OutError]
    {
        OutError = LOCTEXT("PassageLaunchChanged", "Вход в эту вылазку недоступен или изменился.");
        return false;
    };
    if (PassagePlanning)
    {
        const auto* Campaign = GetRunCampaignSave();
        const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
        if (!State || Phase != EPhase::LaunchPending || !PassageTicket || Ticket != *PassageTicket
            || PassageCamp != &Camp || !Passage.Accepts(Ticket, World, Campaign->GetCampaignId(), Campaign->GetGeneration()))
        {
            ClearRun();
            return Reject();
        }
        const bool bFit = GirlSavior::ExpeditionAssembly::TryPrepareRuntimeTableDeparture(
            Camp.ExpeditionCatalog, *State, PassageSeed, Launch, OutError
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
            , Campaign->UsesIsolatedCampaignStorage() && FParse::Param(FCommandLine::Get(), TEXT("Passage60Walk"))
                && FParse::Param(FCommandLine::Get(), TEXT("Passage61Reject"))
                ? EGirlSaviorGeneratedLaunchFault::ImpossibleGeometry : EGirlSaviorGeneratedLaunchFault::None
#endif
            , PassagePlanning.Get());
        if (PassagePlanning->bPending) return true;
        PassagePlanning.Reset();
        if (!bFit || !Launch.IsGeneratedLayout() || !Launch.AssemblyRecord->RuntimePlan
            || !Launch.AssemblyRecord->RuntimeContent || !Launch.ValidateMission(OutError))
        {
            ClearRun();
            return false;
        }
        return true;
    }
    if (Phase != EPhase::Idle || !OwnsWorld(World) || World.bIsTearingDown
        || Ticket.World.Get() != &World || !Ticket.TransitionId.IsValid() || !Ticket.CampaignId.IsValid()
        || !Ticket.Visit.RunId.IsValid() || Ticket.Visit.Number <= 0 || !IsValid(Camp.WeaponTable))
    {
        return Reject();
    }

    auto* Profile = GetWeaponProfile();
    if (!Profile || !Profile->EnsureLoaded(*Camp.WeaponTable, OutError))
    {
        return false;
    }
    const auto* Campaign = Profile->GetCampaignSave();
    const auto* State = Campaign ? Campaign->GetCommittedCampaignState() : nullptr;
    if (!State)
    {
        return Reject();
    }
    const auto Door = Campaign->ProjectVisitDoor(Camp, Ticket.Visit.Door.MissionId);
    const bool bResume = Ticket.Visit.Number > 1;
    if (Door.Availability != (bResume ? EGirlSaviorVisitAvailability::Suspended : EGirlSaviorVisitAvailability::Available)
        || (bResume && (Door.RunId != Ticket.Visit.RunId || int64(Door.VisitNumber) + 1 != Ticket.Visit.Number
            || Door.bPendingTransfer)) || Door.Door != Ticket.Visit.Door
        || !Passage.Accepts(Ticket, World, Door.CampaignId, Door.Generation))
    {
        return Reject();
    }
    const bool bGathering = Door.Door.Mode == EGirlSaviorExpeditionResultRunType::ResourceGathering;
    if (!GirlSavior::Passage::IsPlayableDoor(Door.Door)) return Reject();
    if (!bResume && Door.Door.Mode == EGirlSaviorExpeditionResultRunType::Hunt
        && !State->UnlockedWeaponIds.Contains(State->HuntTargetId)) return Reject();
    if (bResume)
    {
        if (!PrepareCheckpointLaunch(World, Camp, Ticket.CampaignId, Ticket.Visit.RunId, Ticket.Generation,
                OutError, true, &Ticket) || !Launch.IsGeneratedLayout())
        {
            ClearRun();
            return false;
        }
        PassageCamp = &Camp;
        PassageTicket = Ticket;
        ExpeditionWorld = &World;
        Phase = EPhase::LaunchPending;
        return true;
    }
    const TArray<FName> ConfirmedSupportIds = State->ConfirmedSupportIds;
    const bool bSearchForRing = bGathering && State->bSearchForLioraRing
        && GirlSavior::Story::CanSearchForLioraCopperRing(*State)
        && !State->Visits.FindRequestReservation(GirlSavior::ExpeditionRequests::LioraCopperRingId,
            State->GetActiveExpeditionCheckpoint()).IsValid();
    const auto ResolveSelection = [&](FGirlSaviorExpeditionSelection& Selection, FText& Error)
    {
        if (!Camp.ValidateLaunchSettings(Error) || !Camp.ResolveExpedition(Door.Door.MissionId, Selection.Mission, Error))
        {
            return false;
        }
        Selection.ProgressionRules = Camp.ProgressionRules;
        Selection.PersonalRequestId = bSearchForRing ? GirlSavior::ExpeditionRequests::LioraCopperRingId : NAME_None;
        if (ConfirmedSupportIds.Num() > UE_ARRAY_COUNT(Selection.SupportHeroines))
        {
            return Reject();
        }
        for (int32 Index = 0; Index < ConfirmedSupportIds.Num(); ++Index)
        {
            if (!ConfirmedSupportIds[Index].IsNone())
            {
                Selection.SupportHeroines[Index] = Camp.FindOffer(ConfirmedSupportIds[Index]).Heroine;
                if (!Selection.SupportHeroines[Index])
                {
                    return Reject();
                }
            }
        }
        return true;
    };
    if (!PrepareLaunchFromCamp(World, Camp, ResolveSelection, OutError, Ticket.CampaignId, &Ticket))
    {
        ClearRun();
        return false;
    }
    if (!PassagePlanning.IsValid() || ExpeditionGeneration != Ticket.Generation)
    {
        ClearRun();
        return Reject();
    }
    PassageCamp = &Camp;
    PassageTicket = Ticket;
    ExpeditionWorld = &World;
    Phase = EPhase::LaunchPending;
    return true;
}

const FGirlSaviorExpeditionLaunch* UGirlSaviorExpeditionSessionSubsystem::GetPassageLaunch(const UWorld& World) const
{
    return PassageTicket.IsSet() && PassageTicket->World.Get() == &World && ExpeditionWorld.Get() == &World
        && OwnsWorld(World) ? &Launch : nullptr;
}

void UGirlSaviorExpeditionSessionSubsystem::CancelPassageLaunch(UWorld& World)
{
    if (!GetPassageLaunch(World) || Phase != EPhase::LaunchPending)
    {
        return;
    }
    const auto* Campaign = GetRunCampaignSave();
    if (bPassageColdWitness || (!PassageResumeLoadout && PassageInitialDigest.IsEmpty())
        || (Campaign && !Campaign->HasUncertainWrite() && !HasVerifiedPassageAdmission()
            && (Campaign->GetGeneration() == PassageTicket->Generation
                || (PassageResumeLoadout && Campaign->GetCommittedCampaignState()
                    && Campaign->GetCommittedCampaignState()->Visits.FindDoor(PassageTicket->Visit.Door.DoorId)))))
    {
        ClearRun();
    }
}

void UGirlSaviorExpeditionSessionSubsystem::FinishTerminalPassage(UWorld& World)
{
    if (GetPassageLaunch(World) && TerminalOperation.IsValid() && GetVerifiedExpeditionReceipt(World, Launch.RunId))
        ClearRun();
}

bool UGirlSaviorExpeditionSessionSubsystem::ClaimContinuingVisit(UWorld& World, FText& Error)
{
    const auto* Save = GetRunCampaignSave();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    if (!bContinuingVisit || Phase != EPhase::LaunchPending || bTravelFailed || !PassageCamp
        || !OwnsWorld(World) || OriginWorld.Get() == &World || World.bIsTearingDown || ExpeditionWorld.IsValid()
        || GirlSavior::ExpeditionTravel::MapPackage(World) != TEXT("/Game/Maps/SeamlessWorld")
        || !Point || !Launch.ResumeCheckpoint || Save->HasUncertainWrite() || Save->GetCampaignId() != LaunchCampaignId
        || Save->GetGeneration() != ExpeditionGeneration || State->Visits.Active.RunId != Launch.RunId
        || !Point->MatchesIntent(ResumeSourceCheckpoint ? *ResumeSourceCheckpoint : *Launch.ResumeCheckpoint))
    {
        Error = LOCTEXT("StalePassageContinue", "Сохранённая вылазка изменилась. Выберите «Продолжить» заново.");
        return false;
    }
    GirlSavior::Passage::FTicket Ticket{&World, FGuid::NewGuid(), LaunchCampaignId, ExpeditionGeneration, State->Visits.Active};
    if (!Passage.RestoreActive(Ticket)) return false;
    PassageTicket = Ticket;
    ExpeditionWorld = &World;
    return true;
}

bool UGirlSaviorExpeditionSessionSubsystem::HasVerifiedPassageAdmission() const
{
    if (bContinuingVisit && PassageTicket && Launch.ResumeCheckpoint)
    {
        const auto* Save = GetRunCampaignSave();
        const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
        const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
        return Point && Passage.Ticket() == *PassageTicket && State->Visits.Active == PassageTicket->Visit
            && !Save->HasUncertainWrite() && Save->GetCampaignId() == LaunchCampaignId
            && Save->GetGeneration() == ExpeditionGeneration
            && Point->MatchesIntent(ResumeSourceCheckpoint ? *ResumeSourceCheckpoint : *Launch.ResumeCheckpoint);
    }
    if (!PassageTicket.IsSet() || (!PassageResumeLoadout && PassageInitialDigest.IsEmpty()))
    {
        return false;
    }
    const auto* Campaign = GetRunCampaignSave();
    const auto& Ticket = *PassageTicket;
    const auto* State = Campaign && !Campaign->HasUncertainWrite() && Campaign->GetCampaignId() == Ticket.CampaignId
        ? Campaign->GetCommittedCampaignState() : nullptr;
    const auto Event = PassageResumeLoadout ? EGirlSaviorVisitEvent::Resume : EGirlSaviorVisitEvent::Begin;
    const auto* Receipt = State ? State->Visits.FindReceipt(Ticket.Visit.RunId, Ticket.Visit.Number, Event) : nullptr;
    const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    return Receipt && Receipt->Visit == Ticket.Visit && State->Visits.Active == Ticket.Visit
        && Point
        && Receipt->OperationId == Point->OperationId
        && Receipt->Generation == Campaign->GetGeneration()
        && Ticket.Generation == Receipt->Generation - 1
        && (PassageResumeLoadout
            ? Receipt->OperationId == Ticket.TransitionId && Launch.ResumeCheckpoint
                && Point->MatchesIntent(*Launch.ResumeCheckpoint)
            : Receipt->Digest == PassageInitialDigest && PassageInitialDigest == GirlSavior::Visits::CheckpointDigest(*Point));
}

EGirlSaviorCampaignCommitResult UGirlSaviorExpeditionSessionSubsystem::TryCommitPassageCheckpoint(
    const FGirlSaviorExpeditionCheckpoint& Checkpoint, bool bCompletesTeaching, FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    auto* Campaign = GetRunCampaignSave();
    if (!PassageCamp || !PassageTicket.IsSet() || !Campaign || bPassageColdWitness)
    {
        OutError = LOCTEXT("PassageCheckpointUnavailable", "Сохранение похода недоступно.");
        return FResult::Rejected;
    }
    const auto& Ticket = *PassageTicket;
    FGirlSaviorVisitIntent Intent{Ticket.CampaignId, ExpeditionGeneration, Ticket.Visit, Checkpoint.OperationId};
    FResult Result;
    if (Checkpoint.Trigger == EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch)
    {
        const auto* Content = Launch.AssemblyRecord ? Launch.AssemblyRecord->RuntimeContent.Get() : nullptr;
        const FString Digest = GirlSavior::Visits::CheckpointDigest(Checkpoint);
        if (Phase != EPhase::LaunchPending || !Content || !Intent.OperationId.IsValid() || Digest.IsEmpty()
            || !Ticket.World.IsValid() || !Passage.Accepts(Ticket, *Ticket.World.Get(), Ticket.CampaignId, Ticket.Generation)
            || (!PassageInitialDigest.IsEmpty() && PassageInitialDigest != Digest))
        {
            OutError = LOCTEXT("PassageInitialCheckpointChanged", "Первая контрольная точка похода изменилась.");
            return FResult::Rejected;
        }
        PassageInitialDigest = Digest;
        Intent.ExpectedGeneration = Ticket.Generation;
        Result = Campaign->TryBeginVisit(*PassageCamp, Intent, Checkpoint, *Content, OutError);
        if (Result == FResult::Uncertain && Campaign->VerifyPendingWrite(OutError))
        {
            if (HasVerifiedPassageAdmission())
            {
                Result = FResult::AlreadyApplied;
            }
            else if (Campaign->GetCampaignId() == Ticket.CampaignId && Campaign->GetGeneration() == Ticket.Generation)
            {
                OutError = LOCTEXT("PassageInitialUnchanged", "Первая контрольная точка не записана. Попробуйте ещё раз.");
                Result = FResult::FailedUnchanged;
            }
        }
        if ((Result == FResult::Applied || Result == FResult::AlreadyApplied) && !HasVerifiedPassageAdmission())
        {
            OutError = LOCTEXT("PassageInitialReadbackFailed", "Не удалось подтвердить запись первого визита.");
            return FResult::Uncertain;
        }
        if (Result != FResult::Applied && Result != FResult::AlreadyApplied && Result != FResult::Uncertain)
        {
            PassageInitialDigest.Reset();
        }
    }
    else
    {
        Result = Campaign->TrySaveVisitCheckpoint(*PassageCamp, Intent, Checkpoint, OutError, nullptr, bCompletesTeaching);
    }
    if (Result == FResult::Applied || Result == FResult::AlreadyApplied)
    {
        ExpeditionGeneration = Campaign->GetGeneration();
    }
    return Result;
}

EGirlSaviorCampaignCommitResult UGirlSaviorExpeditionSessionSubsystem::TryCommitPassageResume(UWorld& World, FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    auto* Campaign = GetRunCampaignSave();
    const auto* Content = Launch.AssemblyRecord ? Launch.AssemblyRecord->RuntimeContent.Get() : nullptr;
    if (!Campaign || !PassageCamp || !PassageResumeLoadout || !GetPassageLaunch(World) || !Content
        || !bGeneratedLayoutReady || !IsGeneratedLayoutPending(World, Launch.RunId)
        || !Passage.Accepts(*PassageTicket, World, PassageTicket->CampaignId, PassageTicket->Generation)
        || !Launch.ValidateMission(OutError) || !Launch.ValidateAbilities(OutError) || !Launch.ValidateWeapons(OutError))
    {
        if (OutError.IsEmpty())
        {
            OutError = LOCTEXT("PassageResumeUnavailable", "Подготовленный возврат в поход недоступен.");
        }
        return FResult::Rejected;
    }
    const auto& Ticket = *PassageTicket;
    const FGirlSaviorVisitIntent Intent{Ticket.CampaignId, Ticket.Generation, Ticket.Visit, Ticket.TransitionId};
    FResult Result = Campaign->TryResumeVisit(*PassageCamp, Intent, *Content, *PassageResumeLoadout, OutError);
    if (Result == FResult::Uncertain && Campaign->VerifyPendingWrite(OutError))
    {
        Result = HasVerifiedPassageAdmission() ? FResult::AlreadyApplied
            : Campaign->GetGeneration() == Ticket.Generation && Campaign->GetCampaignId() == Ticket.CampaignId
                ? FResult::FailedUnchanged : FResult::Uncertain;
    }
    if (Result == FResult::Applied || Result == FResult::AlreadyApplied)
    {
        if (!HasVerifiedPassageAdmission())
        {
            OutError = LOCTEXT("PassageResumeReadback", "Не удалось подтвердить восстановленный визит.");
            return FResult::Uncertain;
        }
        ExpeditionGeneration = Campaign->GetGeneration();
    }
    return Result;
}

EGirlSaviorCampaignCommitResult UGirlSaviorExpeditionSessionSubsystem::TryDepositPassage(UWorld& World,
    const FGirlSaviorExpeditionCheckpoint& Checkpoint, FText& OutError)
{
    using FResult = EGirlSaviorCampaignCommitResult;
    auto* Campaign = GetRunCampaignSave();
    const FString Digest = GirlSavior::Visits::CheckpointDigest(Checkpoint);
    if (!Campaign || !PassageCamp || !GetPassageLaunch(World) || Phase != EPhase::InExpedition
        || Passage.Ticket() != *PassageTicket || Checkpoint.RunId != Launch.RunId || !Checkpoint.OperationId.IsValid()
        || Checkpoint.Objective.bCompleted || Digest.IsEmpty()
        || (PassageDepositOperationId.IsValid()
            && (PassageDepositOperationId != Checkpoint.OperationId || PassageDepositDigest != Digest)))
    {
        OutError = LOCTEXT("PassageDepositChanged", "Состояние похода изменилось. Передача добычи недоступна.");
        return FResult::Rejected;
    }
    PassageDepositOperationId = Checkpoint.OperationId;
    PassageDepositDigest = Digest;
    const auto& Ticket = *PassageTicket;
    const FGirlSaviorVisitIntent Intent{Ticket.CampaignId, ExpeditionGeneration, Ticket.Visit, Checkpoint.OperationId};
    const auto* Loot = Launch.MissionSpec.CombatLootProfile.Get();
    TSet<FName> Materials;
    if (Loot && Loot->MaterialTable)
    {
        Materials.Append(Loot->MaterialTable->GetRowNames());
    }
    const auto Verified = [&]
    {
        const auto* State = Campaign->GetCommittedCampaignState();
        const auto* Receipt = State ? State->Visits.FindReceipt(Ticket.Visit.RunId, Ticket.Visit.Number, EGirlSaviorVisitEvent::Suspend) : nullptr;
        return !Campaign->HasUncertainWrite() && Campaign->GetCampaignId() == Ticket.CampaignId
            && Receipt && Receipt->Visit == Ticket.Visit && Receipt->OperationId == Checkpoint.OperationId
            && Receipt->Digest == Digest && Receipt->Generation == Intent.ExpectedGeneration + 1
            && Campaign->GetGeneration() == Receipt->Generation && State->Visits.PendingTransfer() == Receipt;
    };
    FResult Result = Campaign->TrySuspendVisit(*PassageCamp, Intent, Checkpoint, Materials, OutError);
    if (Result == FResult::Uncertain && Campaign->VerifyPendingWrite(OutError))
    {
        Result = Verified() ? FResult::AlreadyApplied
            : Campaign->GetGeneration() == Intent.ExpectedGeneration && Campaign->GetCampaignId() == Ticket.CampaignId
                ? FResult::FailedUnchanged : FResult::Uncertain;
    }
    if (Result == FResult::Applied || Result == FResult::AlreadyApplied)
    {
        if (!Verified())
        {
            OutError = LOCTEXT("PassageDepositReadback", "Не удалось подтвердить передачу добычи.");
            return FResult::Uncertain;
        }
    }
    else if (Result != FResult::Uncertain)
    {
        PassageDepositOperationId.Invalidate();
        PassageDepositDigest.Reset();
    }
    return Result;
}

void UGirlSaviorExpeditionSessionSubsystem::FinishDepositedPassage(UWorld& World)
{
    if (!GetPassageLaunch(World) || !PassageDepositOperationId.IsValid()) { return; }
    const auto* Campaign = GetRunCampaignSave();
    const auto* State = Campaign && !Campaign->HasUncertainWrite() && Campaign->GetCampaignId() == PassageTicket->CampaignId
        ? Campaign->GetCommittedCampaignState() : nullptr;
    const auto* Receipt = State ? State->Visits.PendingTransfer() : nullptr;
    if (Receipt && Receipt->Visit == PassageTicket->Visit && Receipt->OperationId == PassageDepositOperationId
        && Receipt->Digest == PassageDepositDigest && Receipt->Generation == Campaign->GetGeneration())
    {
        ClearRun();
    }
}

#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
bool UGirlSaviorExpeditionSessionSubsystem::PreparePassageColdRead(UWorld& World, const UGirlSaviorCampDefinition& Camp,
    FText& OutError)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("Passage57Cold")) || !IsValid(Camp.WeaponTable))
    {
        return false;
    }
    auto* Profile = GetWeaponProfile();
    if (!Profile || !Profile->EnsureLoaded(*Camp.WeaponTable, OutError))
    {
        return false;
    }
    const auto* Campaign = Profile->GetCampaignSave();
    const auto* State = Campaign && Campaign->UsesIsolatedCampaignStorage() ? Campaign->GetCommittedCampaignState() : nullptr;
    const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    const auto* Receipt = Point ? State->Visits.FindReceipt(Point->RunId, 1, EGirlSaviorVisitEvent::Begin) : nullptr;
    if (!Receipt || State->Visits.Active != Receipt->Visit || Receipt->OperationId != Point->OperationId
        || Receipt->Generation != Campaign->GetGeneration() || Point->Trigger != EGirlSaviorExpeditionCheckpointTrigger::InitialLaunch
        || Receipt->Digest != GirlSavior::Visits::CheckpointDigest(*Point) || !Point->Route.IsRuntimeGenerated()
        || !PrepareCheckpointLaunch(World, Camp, Campaign->GetCampaignId(), Point->RunId, Campaign->GetGeneration(), OutError, true))
    {
        if (OutError.IsEmpty())
        {
            OutError = LOCTEXT("PassageColdInvalid", "Подтверждённая точка входа для проверки недоступна.");
        }
        return false;
    }
    PassageCamp = &Camp;
    PassageTicket = GirlSavior::Passage::FTicket{&World, FGuid::NewGuid(), Campaign->GetCampaignId(),
        Campaign->GetGeneration(), Receipt->Visit};
    bPassageColdWitness = true;
    ExpeditionWorld = &World;
    Phase = EPhase::LaunchPending;
    return true;
}
#endif
