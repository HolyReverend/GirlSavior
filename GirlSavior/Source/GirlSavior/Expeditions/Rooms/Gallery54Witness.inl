const TCHAR* GalleryWitnessFlag = TEXT("GirlSaviorWitnessGallery54=");

struct FGallery54Witness
{
    enum class EStep : uint8 { LeaveShelter, Approach, Start, Play, Closed, Claim, Claimed, Done };

    EStep Step = EStep::LeaveShelter;
    FThreeChests51Witness CaptureWriter;
    FString Mode;
    FName RoomId;
    int32 Tier = 0;
    int32 WeaponSlot = 1;
    double StageStartedSeconds = 0.;
    double ShotDeadline = 0.;
    double NextAimTime = 0.;
    bool bFireHeld = false;
    bool bRetried = false;
    bool bCapturedDraw = false;
    bool bCapturedSignal = false;
    bool bCapturedChange = false;
    bool bCapturedNewPair = false;
    bool bCapturedBurst = false;
    bool bCapturedWarning = false;
    bool bCapturedPeek = false;
    bool bCapturedOpen = false;
    bool bLeftOnce = false;
    bool bClosedContact = false;
    bool bSolved = false;
    bool bClaimed = false;
    int64 GenerationBeforeInteraction = 0;
    FGirlSaviorRunBagState InitialBag;
    TArray<FGirlSaviorMaterialAward> FrozenAwards;
    TWeakObjectPtr<UGirlSaviorFireComponent> Fire;

    bool Verdict(bool bPassed, const FString& Details) const
    {
        if (auto* Component = Fire.Get()) { Component->SetFireButtonDown(false); }
        return Finish(bPassed, FString::Printf(TEXT("scenario=Gallery54 mode=%s stage=%u tier=%d slot=%d %s"),
            *Mode, uint32(Step), Tier, WeaponSlot, *Details));
    }

    bool Capture(const UWorld& World, const TCHAR* Name, EStep Next, double Elapsed)
    {
        Step = Next;
        return CaptureWriter.Capture(World, Name, FThreeChests51Witness::EStep::Approach, Elapsed, TEXT("Gallery54"));
    }

    bool MatchesBag(const FGirlSaviorRunBagState& Bag) const
    {
        auto Materials = InitialBag.MaterialCounts;
        if (bClaimed)
        {
            for (const auto& Award : FrozenAwards) { Materials.FindOrAdd(Award.MaterialId) += Award.Count; }
        }
        return Materials.OrderIndependentCompareEqual(Bag.MaterialCounts) && InitialBag.IndividualFinds == Bag.IndividualFinds;
    }

    bool MatchesCheckpoint(const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation) const
    {
        if (Generation <= GenerationBeforeInteraction || Checkpoint.Marker.RoomId != RoomId
            || Checkpoint.Trigger != EGirlSaviorExpeditionCheckpointTrigger::SideChallengeUpdated) { return false; }
        const auto* Puzzle = Checkpoint.Route.Runtime.Puzzles.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
        const auto* Cache = Checkpoint.Loot.Caches.Find(FGirlSaviorSideChallenge::Cache(RoomId));
        return Puzzle && Puzzle->Tier == Tier && Puzzle->SwitchMask == 0 && Puzzle->bSolved == bSolved
            && Puzzle->Awards == FrozenAwards && Cache && Cache->ResolvedAwards == FrozenAwards && Cache->bOpened == bClaimed
            && MatchesBag(Checkpoint.MakeLiveLootSnapshot().Bag) && Checkpoint.IsStructurallyValid();
    }

    bool MatchesLive(const FGirlSaviorSideChallenge& Row, const UGirlSaviorExpeditionLootComponent& Loot) const
    {
        return Row.bSolved == bSolved && Loot.IsPuzzleCacheUnlocked(Row.Reward->CacheId) == bSolved
            && Loot.IsCacheOpened(Row.Reward->CacheId) == bClaimed && MatchesBag(Loot.GetBagState());
    }

    bool Tick(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation)
    {
        using GirlSavior::Gallery::EPhase;
        auto* Hero = Encounter.GetHero();
        if (!Hero) { return Verdict(false, TEXT("missing expedition hero")); }
        auto& World = *Encounter.GetWorld();
        const double Now = World.GetTimeSeconds();
        if (Step == EStep::LeaveShelter)
        {
            if (!MoveWitnessOutOfShelter(World, Encounter, *Hero, Hero->GetActorLocation()))
            {
                return Verdict(false, TEXT("could not leave the starting shelter"));
            }
            Step = EStep::Approach;
            return true;
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active) { return true; }
        const auto* Row = Route.SideChallenges.FindByPredicate([this](const auto& Entry)
        {
            return Entry.GalleryTier == Tier && (RoomId.IsNone() || Entry.RoomId == RoomId);
        });
        auto* Board = Row ? Row->GalleryBoard.Get() : nullptr;
        auto* Reward = Row ? Row->Reward.Get() : nullptr;
        auto* Mark = Row && Row->Actions.Num() == 1 ? Row->Actions[0].Get() : nullptr;
        auto* Player = Cast<AGirlSaviorPlayerController>(Hero->GetController());
        auto* Component = Hero->GetFireComponent();
        if (!Board || !Reward || !Mark || !Player || !Component)
        {
            return Verdict(false, TEXT("missing requested generated gallery, action, reward or hero input"));
        }
        const auto& Loot = Encounter.GetExpeditionLoot();
        if (RoomId.IsNone())
        {
            RoomId = Row->RoomId;
            const auto* Cache = Checkpoint.Loot.Caches.Find(Reward->CacheId);
            if (!Cache || Cache->ResolvedAwards.IsEmpty()
                || !FThreeChests51Witness::MoveHero(*Hero, Mark->GetActorLocation())
                || (Component->GetActiveWeaponSlot() != WeaponSlot - 1 && !Component->TrySelectWeaponSlot(WeaponSlot - 1)))
            {
                return Verdict(false, TEXT("missing frozen award, mark placement or requested starter slot"));
            }
            for (int32 Slot = 0; Slot < FGirlSaviorWeaponLoadout::SlotCount; ++Slot)
            {
                if (Component->GetWeaponSlotId(Slot).IsNone() == (Slot == WeaponSlot - 1))
                {
                    return Verdict(false, TEXT("fixture must carry exactly one starter in the requested slot"));
                }
            }
            Fire = Component;
            InitialBag = Loot.GetBagState();
            FrozenAwards = Cache->ResolvedAwards;
            StageStartedSeconds = Now;
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Gallery54 placement=teleport run=%s room=%s variant=%s tier=%d seed=%d weapon=%s"),
                *Checkpoint.RunId.ToString(EGuidFormats::Digits), *RoomId.ToString(), *Row->VariantId.ToString(), Tier,
                Checkpoint.Route.Assembly.Seed, *Component->GetWeaponSlotId(WeaponSlot - 1).ToString());
            return true;
        }
        const auto* Current = Encounter.GetCurrentRoom();
        if (!Current || Current->RoomId != RoomId || FScreenshotRequest::IsScreenshotRequested()) { return true; }
        if (!CaptureWriter.PendingCapture.IsEmpty())
        {
            if (IFileManager::Get().FileSize(*CaptureWriter.PendingCapture) <= 0)
            {
                return Verdict(false, FString::Printf(TEXT("missing capture: %s"), *CaptureWriter.PendingCapture));
            }
            CaptureWriter.PendingCapture.Reset();
        }
#if WITH_EDITOR
        if (Step == EStep::Approach && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
        {
            StageStartedSeconds = Now;
            return true;
        }
#endif
        const auto View = Board->GetView();
        const double Elapsed = Now - StageStartedSeconds;
        FText Error;
        switch (Step)
        {
        case EStep::Approach:
            if (View.Phase != EPhase::Ready || !Reward->IsHidden() || !MatchesLive(*Row, Loot))
            {
                return Verdict(false, TEXT("incorrect starting state"));
            }
            if (Elapsed >= .75) { return Capture(World, TEXT("01-Approach.png"), EStep::Start, Elapsed); }
            break;
        case EStep::Start:
            bRetried |= View.Phase == EPhase::Timeout;
            if (!Route.TryInteract(*Hero, Error))
            {
                return Verdict(false, FString::Printf(TEXT("start rejected reason=%s"), *Error.ToString()));
            }
            GenerationBeforeInteraction = Generation;
            Step = EStep::Play;
            break;
        case EStep::Play:
        {
            if (bFireHeld && (Component->GetNextShotGameTime() > ShotDeadline || View.Phase != EPhase::Live))
            {
                Component->SetFireButtonDown(false);
                bFireHeld = false;
                NextAimTime = Now + .22;
            }
            if (Mode == TEXT("Full") && View.Phase == EPhase::Countdown)
            {
                if (!bCapturedDraw && View.Pair == 0 && View.CurtainOpen >= .46)
                {
                    bCapturedDraw = true;
                    return Capture(World, TEXT("01a-Draw.png"), Step, View.PhaseSeconds);
                }
                if (!bCapturedSignal && View.SignalAge >= .04)
                {
                    bCapturedSignal = true;
                    return Capture(World, TEXT("01b-Signal.png"), Step, View.PhaseSeconds);
                }
                if (bLeftOnce && View.Pair == 1 && !bCapturedChange && View.CurtainOpen <= .03)
                {
                    bCapturedChange = true;
                    return Capture(World, TEXT("03a-Change.png"), Step, View.PhaseSeconds);
                }
            }
            if (Mode == TEXT("Full") && View.Pair == 1 && View.Phase == EPhase::Live && !bCapturedNewPair)
            {
                bCapturedNewPair = true;
                return Capture(World, TEXT("03b-NewPair.png"), Step, View.Elapsed);
            }
            if (View.Phase == EPhase::Solved)
            {
                bSolved = true;
                StageStartedSeconds = Now;
                if (!MatchesLive(*Row, Loot) || Row->IsRewardReady()
                    || !FThreeChests51Witness::MoveHero(*Hero, Reward->GetActorLocation() - Board->GetActorRightVector() * 64.
                        - Board->GetActorForwardVector() * 55.)
                    || !Reward->IsPawnInReach(*Hero) || Route.TryInteract(*Hero, Error)
                    || !FThreeChests51Witness::MoveHero(*Hero, Mark->GetActorLocation()))
                {
                    return Verdict(false, TEXT("incorrect solved state or early claim was not blocked"));
                }
                UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Gallery54 claimBlockedImmediately=1 score=%d"), View.Score);
                return Capture(World, TEXT("05-RewardTravel.png"), EStep::Closed, 0.);
            }
            if (!MatchesLive(*Row, Loot)) { return Verdict(false, TEXT("gallery changed loot before solve")); }
            if (Mode == TEXT("SavePartial") && View.Score > 0)
            {
                if (!bFireHeld && MatchesCheckpoint(Checkpoint, Generation))
                {
                    return Capture(World, TEXT("02-Partial.png"), EStep::Done, View.Elapsed);
                }
                break;
            }
            if (View.Phase == EPhase::Timeout)
            {
                if (View.FinaleAge < .82) { break; }
                if (Tier != 3 || View.Pair != 2 || View.Score != 5 || bRetried || !bClosedContact)
                {
                    return Verdict(false, TEXT("unexpected timeout or missing third pair evidence"));
                }
                UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Gallery54 timeout pair=%d score=%d closedContact=1"), View.Pair, View.Score);
                return Capture(World, TEXT("04-Timeout.png"), EStep::Start, View.FinaleAge);
            }
            if (Mode == TEXT("Full") && Tier == 3 && !bLeftOnce && View.Pair == 1 && View.Phase == EPhase::Countdown)
            {
                if (!FThreeChests51Witness::MoveHero(*Hero, Mark->GetActorLocation() - Board->GetActorForwardVector() * 200.))
                {
                    return Verdict(false, TEXT("cannot leave play area"));
                }
                bLeftOnce = true;
                return true;
            }
            if (View.Phase == EPhase::Left && bLeftOnce && View.Score == 0 && View.Pair == 0)
            {
                UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Gallery54 left=1 reset=1"));
                if (!FThreeChests51Witness::MoveHero(*Hero, Mark->GetActorLocation())) { return Verdict(false, TEXT("cannot return to mark")); }
                Step = EStep::Start;
                return true;
            }
            if (View.Phase == EPhase::Left || View.Phase == EPhase::Threat)
            {
                return Verdict(false, TEXT("gallery interrupted during firing"));
            }
            if (Tier == 3 && Mode == TEXT("Full"))
            {
                if (!bCapturedWarning && View.bWarning && View.Elapsed >= 1.73)
                {
                    bCapturedWarning = true;
                    return Capture(World, TEXT("02-Warning.png"), Step, View.Elapsed);
                }
                if (!bCapturedOpen && View.bOpen && View.Elapsed >= 2.35)
                {
                    bCapturedOpen = true;
                    return Capture(World, TEXT("02b-Open.png"), Step, View.Elapsed);
                }
                if (!bCapturedPeek && View.bPeek && View.Elapsed >= 4.32)
                {
                    bCapturedPeek = true;
                    return Capture(World, TEXT("03-Peek.png"), Step, View.Elapsed);
                }
            }
            if (View.Phase != EPhase::Live || bFireHeld || Now < NextAimTime || Now < Component->GetNextShotGameTime())
            {
                break;
            }
            int32 Target = 0;
            while (Target < GirlSavior::Gallery::TargetCount(Tier) && View.Hit[Target]) { ++Target; }
            if (Tier == 3 && View.Pair == 1 && !View.Hit[1]) { Target = 1; }
            if (Tier == 3 && Target == 1)
            {
                if (View.Pair == 0)
                {
                    if (!bClosedContact && View.KnockAge < 10.)
                    {
                        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("Gallery54 closedContact=1 phaseSeconds=%.3f score=%d"),
                            View.Elapsed, View.Score);
                    }
                    bClosedContact |= View.KnockAge < 10.;
                    if (!bClosedContact && (View.Elapsed < 3.92 || View.Elapsed > 4.55)) { break; }
                    if (bClosedContact && (View.Elapsed < 5.12 || View.Elapsed > 6.55)) { break; }
                }
                else if ((View.Pair == 2 && !bRetried) || View.Elapsed < 2.12 || View.Elapsed > 3.55)
                {
                    break;
                }
            }
            if (Target >= GirlSavior::Gallery::TargetCount(Tier)) { break; }
            FVector AimPosition = Board->WorldCenter(Target);
            AimPosition.Z = Hero->GetCapsuleComponent()->GetComponentLocation().Z;
            FVector2D Screen;
            if (!Player->ProjectWorldLocationToScreen(AimPosition, Screen))
            {
                return Verdict(false, TEXT("target aim is outside projection"));
            }
            Player->SetMouseLocation(FMath::RoundToInt(Screen.X), FMath::RoundToInt(Screen.Y));
            ShotDeadline = Component->GetNextShotGameTime();
            Component->SetFireButtonDown(true);
            bFireHeld = true;
            break;
        }
        case EStep::Closed:
            if (!bCapturedBurst && View.FinaleAge >= .83)
            {
                bCapturedBurst = true;
                return Capture(World, TEXT("05a-Fireworks.png"), Step, View.FinaleAge);
            }
            if (Elapsed >= 2.73 && MatchesCheckpoint(Checkpoint, Generation))
            {
                if (!Row->IsRewardReady() || Reward->IsHidden() || !MatchesLive(*Row, Loot))
                {
                    return Verdict(false, TEXT("closed reward unavailable"));
                }
                return Capture(World, TEXT("06-RewardClosed.png"), Mode == TEXT("SaveClosed") ? EStep::Done : EStep::Claim, Elapsed);
            }
            break;
        case EStep::Claim:
            if (!FThreeChests51Witness::MoveHero(*Hero, Reward->GetActorLocation() + FVector(-5,-76,0)) || !Route.TryInteract(*Hero, Error))
            {
                return Verdict(false, FString::Printf(TEXT("reward opening rejected reason=%s"), *Error.ToString()));
            }
            bClaimed = true;
            if (!MatchesLive(*Row, Loot) || Route.TryInteract(*Hero, Error) || !MatchesLive(*Row, Loot))
            {
                return Verdict(false, TEXT("incorrect material delta or repeat payment"));
            }
            GenerationBeforeInteraction = Generation;
            StageStartedSeconds = Now;
            Step = EStep::Claimed;
            break;
        case EStep::Claimed:
            if (Elapsed >= .75 && MatchesCheckpoint(Checkpoint, Generation))
            {
                return Capture(World, TEXT("07-RewardClaimed.png"), EStep::Done, Elapsed);
            }
            break;
        case EStep::Done:
            if (Mode == TEXT("Full") && (!bCapturedDraw || !bCapturedSignal || !bCapturedBurst
                || (Tier == 3 && (!bCapturedWarning || !bCapturedPeek || !bCapturedOpen || !bCapturedChange
                    || !bCapturedNewPair || !bLeftOnce || !bRetried))))
            {
                return Verdict(false, TEXT("incomplete curtain sequence"));
            }
            return Verdict(true, FString::Printf(TEXT("run=%s room=%s marker=%s generation=%lld mask=0 solved=%d claimed=%d"),
                *Checkpoint.RunId.ToString(EGuidFormats::Digits), *RoomId.ToString(), *Checkpoint.Marker.MarkerId.ToString(),
                Generation, bSolved, bClaimed));
        default:
            break;
        }
        return true;
    }
};
