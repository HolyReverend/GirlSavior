// The player mask leaves assembly, collision and navigation untouched.
void UGirlSaviorExpeditionTransitionSubsystem::SilenceHiddenSources(AActor& Actor)
{
    TInlineComponentArray<UAudioComponent*> Sources(&Actor);
    for (auto* Source : Sources)
    {
        if (Source && Source->IsPlaying() && !Source->bIsPaused)
        {
            Source->SetPaused(true);
            PausedSources.Add(Source);
        }
    }
}

void UGirlSaviorExpeditionTransitionSubsystem::RestoreVisibleSources()
{
    const auto* Controller = MaskOwner.Get();
    const auto* Pawn = Controller ? Controller->GetPawn().Get() : nullptr;
    const auto* CampLevel = ConcealedCamp.Get();
    const auto* DestinationLevel = ConcealedDestination.Get();
    for (auto It = PausedSources.CreateIterator(); It; ++It)
    {
        if (auto* Source = It->Get())
        {
            const auto* Owner = Source->GetOwner();
            const auto* Level = Owner ? Owner->GetLevel() : nullptr;
            const bool bMasked = Level && Owner != Pawn && (Level == CampLevel || Level == DestinationLevel);
            if (Owner && (Owner->IsHidden() || bMasked)) continue;
            if (Source->bIsPaused) Source->SetPaused(false);
        }
        It.RemoveCurrent();
    }
}

void UGirlSaviorExpeditionTransitionSubsystem::ClearPassageVisibility()
{
    if (MaskOwner.IsValid())
        MaskOwner->HiddenActors.RemoveAll([this](const TObjectPtr<AActor>& Actor)
        {
            return ConcealedActors.Contains(Actor.Get());
        });
    MaskOwner.Reset();
    ConcealedCamp.Reset();
    ConcealedDestination.Reset();
    ConcealedActors.Reset();
}

void UGirlSaviorExpeditionTransitionSubsystem::UpdatePassageVisibility(APlayerController& Controller)
{
    // Do not conceal a floor through a closing door. A reversal can mount BOTH sides at once.
    ULevel* HideDestination = !bLiveActive && !bDeposited && !bExchanging && Destination.IsValid()
        && !bContinueActive && !IsGateOpen(2) && !IsGateMoving(2)
        && (!bLiveReady || TravelTrace.Station < 3800.) ? Destination->GetLoadedLevel() : nullptr;
    ULevel* HideCamp = Camp.IsValid() && !IsGateOpen(0) && !IsGateMoving(0)
        && (!bCampReady || TravelTrace.Station > 2500.) ? Camp->GetLoadedLevel() : nullptr;
    if (MaskOwner.Get() != &Controller || (!HideCamp && !HideDestination))
    {
        ClearPassageVisibility();
    }
    if (HideCamp || HideDestination)
    {
        const auto* Pawn = Controller.GetPawn().Get();
        const auto HasLeftMask = [HideCamp, HideDestination, Pawn](const AActor* Actor)
        {
            if (!IsValid(Actor) || Actor == Pawn) return true;
            const auto* Level = Actor->GetLevel();
            return Level != HideCamp && Level != HideDestination;
        };
        // A held door can stay closed for many frames. Drop obsolete entries on
        // a side change, without rebuilding the controller list on a steady frame.
        if (HideCamp != ConcealedCamp.Get() || HideDestination != ConcealedDestination.Get()
            || ConcealedCamp.IsStale() || ConcealedDestination.IsStale() || (Pawn && ConcealedActors.Contains(Controller.GetPawn().Get())))
        {
            Controller.HiddenActors.RemoveAll([this, &HasLeftMask](const TObjectPtr<AActor>& Entry)
            {
                return ConcealedActors.Contains(Entry.Get()) && HasLeftMask(Entry.Get());
            });
            for (auto It = ConcealedActors.CreateIterator(); It; ++It)
                if (HasLeftMask(It->Get())) It.RemoveCurrent();
        }
        TOptional<TSet<AActor*>> ExistingMask;
        MaskOwner = &Controller;
        ConcealedCamp = HideCamp;
        ConcealedDestination = HideDestination;
        for (auto* Level : {HideCamp, HideDestination})
        {
            if (!Level) continue;
            for (AActor* Actor : Level->Actors)
            {
                if (!IsValid(Actor) || Actor == Pawn) continue;
                if (!ConcealedActors.Contains(Actor))
                {
                    if (!ExistingMask)
                    {
                        ExistingMask.Emplace();
                        for (AActor* Entry : Controller.HiddenActors) ExistingMask->Add(Entry);
                    }
                    if (!ExistingMask->Contains(Actor))
                    {
                        ConcealedActors.Add(Actor);
                        Controller.HiddenActors.Add(Actor);
                    }
                }
                SilenceHiddenSources(*Actor);
            }
        }
    }
    for (const auto& Hidden : HiddenRoute)
        if (Hidden.Actor.IsValid()) SilenceHiddenSources(*Hidden.Actor);
    RestoreVisibleSources();
}
