// The player mask leaves assembly, collision and navigation untouched.
void UGirlSaviorExpeditionTransitionSubsystem::SilenceHiddenSources(AActor& Actor)
{
    TInlineComponentArray<UAudioComponent*> Sources(&Actor);
    for (auto* Source : Sources)
    {
        if (Source && Source->IsPlaying() && !Source->bIsPaused)
        {
            Source->SetPaused(true);
            PausedSources.AddUnique(Source);
        }
    }
}

void UGirlSaviorExpeditionTransitionSubsystem::RestoreVisibleSources()
{
    PausedSources.RemoveAll([this](const TWeakObjectPtr<UAudioComponent>& Source)
    {
        if (!Source.IsValid()) return true;
        const auto* Owner = Source->GetOwner();
        if (Owner && (Owner->IsHidden() || ConcealedActors.Contains(Source->GetOwner()))) return false;
        if (Source->bIsPaused) Source->SetPaused(false);
        return true;
    });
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
        && !bContinueActive && !bColdRead && !IsGateOpen(2) && !IsGateMoving(2)
        && (!bLiveReady || TravelTrace.Station < 3800.) ? Destination->GetLoadedLevel() : nullptr;
    ULevel* HideCamp = Camp.IsValid() && !IsGateOpen(0) && !IsGateMoving(0)
        && (!bCampReady || TravelTrace.Station > 2500.) ? Camp->GetLoadedLevel() : nullptr;
    if (MaskOwner.IsValid() && (ConcealedCamp.Get() != HideCamp || ConcealedDestination.Get() != HideDestination
        || &Controller != MaskOwner.Get() || (!HideCamp && !HideDestination)))
        ClearPassageVisibility();
    if (HideCamp || HideDestination)
    {
        MaskOwner = &Controller;
        ConcealedCamp = HideCamp;
        ConcealedDestination = HideDestination;
        for (auto* Level : {HideCamp, HideDestination})
        {
            if (!Level) continue;
            for (AActor* Actor : Level->Actors)
            {
                if (!IsValid(Actor) || Actor == Controller.GetPawn()) continue;
                if (!ConcealedActors.Contains(Actor) && !Controller.HiddenActors.Contains(Actor))
                {
                    ConcealedActors.Add(Actor);
                    Controller.HiddenActors.Add(Actor);
                }
                SilenceHiddenSources(*Actor);
            }
        }
    }
    for (const auto& Hidden : HiddenRoute)
        if (Hidden.Actor.IsValid()) SilenceHiddenSources(*Hidden.Actor);
    RestoreVisibleSources();
}
