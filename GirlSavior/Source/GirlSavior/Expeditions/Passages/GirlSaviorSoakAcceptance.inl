// One process and one pawn. The first two visits establish dormant runs in both weapon halls.
struct FPassageSoak
{
    int32 Groups = 0;
    int32 Leg = -2;
    FGuid Campaign;
    TWeakObjectPtr<UWorld> BoundWorld;
    TWeakObjectPtr<APawn> BoundPawn;

    int32 ScenarioIndex() const
    {
        if (Leg < 0) return 7 + Leg + 2;
        return Leg % 5 == 4 ? 7 + ((Leg / 5) % 2) : 0;
    }

    bool IsAuditPoint() const
    {
        return Leg == -1 || Leg % 25 == 12 || Leg % 25 == 24;
    }

    void Audit(UWorld& World, const TCHAR* Phase) const
    {
        const auto Memory = FPlatformMemory::GetStats();
        int64 VideoBytes = -1;
        if (GDynamicRHI)
        {
            FRHIMemoryStats Video;
            RHIGetMemoryStats(Video);
            if (Video.BudgetLocal > 0) VideoBytes = int64(Video.UsedLocal);
        }
        const int32 Completed = Leg < 0 ? 0 : (Leg / 5) * 4 + Leg % 5;
        int32 Tiles = 0;
        for (TActorIterator<ARecastNavMesh> It(&World); It; ++It) Tiles += It->GetNumActiveTiles();
        UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 inventory completed=%d gc=%s objects=%d tiles=%d private=%llu physical=%llu video=%lld"),
            Completed, Phase, GUObjectArray.GetObjectArrayNumMinusAvailable(), Tiles,
            uint64(Memory.UsedVirtual), uint64(Memory.UsedPhysical), VideoBytes);
    }

    bool Sample(UWorld& World, AGirlSaviorCampPlayerController& Controller,
        UGirlSaviorExpeditionTransitionSubsystem& Transition, const FGirlSaviorCampaignState& State,
        const FVector& Position) const
    {
        const auto* PlayerInput = Cast<UEnhancedPlayerInput>(Controller.PlayerInput);
        const auto* Nav = UNavigationSystemV1::GetCurrent(&World);
        int32 Actors = 0, Persistent = 0, Actions = 0, Sources = 0, Entrances = 0, Playing = 0;
        TSet<FName> Interactions;
        double MaxDrift = 0.;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            ++Actors;
            Persistent += It->GetLevel() == World.PersistentLevel;
            Actions += World.GetLatentActionManager().GetNumActionsForObject(*It);
            if (const auto* Target = Cast<AGirlSaviorCampInteractable>(*It))
            {
                if (Interactions.Contains(Target->GetInteractionId())) return false;
                Interactions.Add(Target->GetInteractionId());
            }
            if (const auto* Anchor = Cast<AGirlSaviorExpeditionEntrance>(*It))
            {
                const auto* Row = GirlSavior::Passage::FindEntrance(Anchor->MissionId);
                if (!Row) return false;
                ++Entrances;
                MaxDrift = FMath::Max(MaxDrift, FVector::Dist(Anchor->GetActorLocation(),
                    Transition.GetCampOrigin() + Row->Threshold()));
            }
            TInlineComponentArray<UAudioComponent*> Audio(*It);
            Sources += Audio.Num();
            for (const auto* Source : Audio) Playing += Source->IsPlaying();
        }
        const int32 Mappings = PlayerInput ? PlayerInput->GetEnhancedActionMappingsView().Num() : 0;
        const int32 Handles = World.GetStreamingLevels().Num();
        const auto Memory = FPlatformMemory::GetStats();
        const int32 Completed = Leg < 0 ? 0 : (Leg / 5) * 4 + (Leg % 5) + (Leg % 5 == 0 ? 1 : 0);
        UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 settled leg=%d completed=%d actors=%d persistent=%d handles=%d levels=%d entrances=%d interactions=%d callbacks=%d mappings=%d audio=%d playing=%d navDirty=%d private=%llu drift=%.3f suspended=%d position=%s"),
            Leg, Completed, Actors, Persistent, Handles, World.GetLevels().Num(), Entrances, Interactions.Num(),
            Actions, Mappings, Sources, Playing, Nav ? Nav->GetNumDirtyAreas() : -1,
            uint64(Memory.UsedVirtual), MaxDrift, State.Visits.Suspended.Num(), *Position.ToCompactString());
        return Entrances == 7 && MaxDrift < .1 && PlayerInput && Mappings > 0 && Nav && Handles == 1
            && World.GetLevels().Num() == 2 && !State.Visits.PendingTransfer() && !State.Visits.Active.RunId.IsValid()
            && !State.GetActiveExpeditionCheckpoint() && !State.PendingExpeditionResultRunId.IsValid();
    }
};
