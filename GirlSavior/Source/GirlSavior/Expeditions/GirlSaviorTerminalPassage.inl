void UGirlSaviorExpeditionTransitionSubsystem::TickContinue(AGirlSaviorCampPlayerController& Controller,
    AGirlSaviorCharacter& Hero)
{
    UpdateLiveDestination(true);
    if (!bStreamingFailed && !bLiveReady) return;
    if (!bStreamingFailed && StagedEncounter.IsValid())
    {
        Controller.EnterLiveExpedition();
        Hero.GetDamageReceiver()->DamageAdmission.Unbind();
        if (WardExit.IsValid()) WardExit->DestroyComponent();
        WardExit.Reset();
        FText Error;
        const auto Result = StagedEncounter->TryActivatePassage(Hero, Error);
        if (Result == EGirlSaviorCampaignCommitResult::AlreadyApplied)
        {
            bContinueActive = false;
            bLiveActive = true;
            if (Torch.IsValid()) Torch->SetVisibility(false);
            UpdateLighting(6000.);
            ReleaseCamp(Controller);
            UE_LOG(LogSeamless, Display, TEXT("GS59 continued run=%s visit=%d generation=%lld marker=%s paused=%d"),
                *Pending.Visit.RunId.ToString(), Pending.Visit.Number, Pending.Generation,
                *Hero.GetActorLocation().ToCompactString(), GetWorld()->IsPaused());
            return;
        }
        FailPassage(TEXT("restore"), Error);
    }
    Controller.SetGameplayInputAvailable(false);
    bContinueActive = false;
    bLiveActive = true;
    Controller.RecoverPassageToMenu();
}

void UGirlSaviorExpeditionTransitionSubsystem::BeginDefeatReturn()
{
    RespawnAt = GetWorld()->GetTimeSeconds() + 1.25;
}

void UGirlSaviorExpeditionTransitionSubsystem::TickDefeatReturn(AGirlSaviorCampPlayerController& Controller)
{
    auto* World = GetWorld();
    if (World->GetTimeSeconds() < RespawnAt) return;
    auto* Mode = World->GetAuthGameMode<AGirlSaviorSeamlessGameMode>();
    if (!Mode) return;
    if (!Camp.IsValid())
    {
        if (auto* HUD = Cast<AGirlSaviorCombatHUD>(Controller.GetHUD())) HUD->ReleasePresentation();
        bLiveActive = false;
        World->GetGameInstance()->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()->PassageSession().Invalidate(*World);
        ReleaseDestination();
        if (StartSeal.IsValid()) StartSeal->DestroyComponent();
        SetCorridorEnabled(true);
        for (auto& Gate : Gates)
        {
            Gate.OpenAt = -1.;
            Gate.Door->SetOpen(false);
            Gate.Art->SetGateOpen(false);
        }
        bool bStarted = false;
        CampRequestedAt = World->GetTimeSeconds();
        Camp = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(World, CampSource,
            CampOrigin, FRotator::ZeroRotator, bStarted);
        if (!bStarted) Camp.Reset();
        return;
    }
    if (!Camp->IsLevelVisible())
    {
        if (World->GetTimeSeconds() - CampRequestedAt > 8.) ReleaseCamp(Controller);
        return;
    }
    if (APawn* Old = Controller.GetPawn())
    {
        Controller.UnPossess();
        Old->Destroy();
    }
    const FTransform Spawn(CampOrigin + FVector(0.,0.,100.));
    Mode->RestartPlayerAtTransform(&Controller, Spawn);
    if (!Controller.GetPawn()) return;
    Controller.LeaveLiveExpedition(false);
    if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Controller.PlayerCameraManager)) Camera->RequestFollowSnap();
    bBound = false;
    bReturning = false;
    Previous.Reset();
    RespawnAt = -1.;
    bTerminalReturn = true;
    if (Daylight.IsValid()) Daylight->SetIntensity(CampLux);
    UE_LOG(LogSeamless, Display, TEXT("GS59 defeated hero respawned at Camp"));
}
