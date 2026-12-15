const TCHAR* MirrorsWitnessFlag = TEXT("GirlSaviorWitnessMagicMirrors53=");

struct FMagicMirrors53Witness
{
    enum class EStep : uint8 { LeaveShelter, Approach, InitialDetail, Turn, Observe, Slide, Closed, SolvedOverview, SolvedDetail, Claim, Claimed, Done };

    struct FTurn
    {
        int32 ActionIndex;
        uint8 Mask;
        const TCHAR* CaptureName;
    };

    static TArray<FTurn> GetTurns(int32 Tier)
    {
        if (Tier == 1) { return {{0, 1, TEXT("02-Vase.png")}, {1, 3, nullptr}}; }
        if (Tier == 2)
        {
            return {{0, 1, TEXT("02-Absorber.png")}, {0, 4, TEXT("03-Linked.png")},
                {0, 0, TEXT("04-Dummy.png")}, {0, 1, nullptr}, {0, 4, nullptr}, {1, 6, nullptr}};
        }
        return {{2, 4, TEXT("02-WrongPair.png")}, {3, 0, TEXT("03-Reset.png")},
            {0, 1, TEXT("04-Partial.png")}, {2, 5, nullptr}};
    }

    EStep Step = EStep::LeaveShelter;
    FThreeChests51Witness CaptureWriter;
    FString Mode;
    FName RoomId;
    FVector OverviewPosition;
    int32 DetailAngle = 0;
    int32 Tier = 0;
    int32 TurnIndex = 0;
    TArray<FTurn> Turns;
    uint8 ExpectedMask = 0;
    bool bSolved = false;
    bool bClaimed = false;
    double StageStartedSeconds = 0;
    int64 GenerationBeforeInteraction = 0;
    FGirlSaviorRunBagState InitialBag;
    TArray<FGirlSaviorMaterialAward> FrozenAwards;

    bool Verdict(bool bPassed, const FString& Details) const
    {
        return Finish(bPassed, FString::Printf(TEXT("scenario=MagicMirrors53 mode=%s stage=%u tier=%d turn=%d %s"),
            *Mode, uint32(Step), Tier, TurnIndex, *Details));
    }

    bool Capture(const UWorld& World, const TCHAR* Name, EStep Next, double Elapsed)
    {
        Step = Next;
        return CaptureWriter.Capture(World, Name, FThreeChests51Witness::EStep::Approach, Elapsed, TEXT("MagicMirrors53"));
    }

    bool CaptureDetails(const UWorld& World, AGirlSaviorCharacter& Hero, const FGirlSaviorSideChallenge& Row,
        const TCHAR* FirstName, const TCHAR* SecondName, EStep Next, double Now)
    {
        const auto* Frame = Row.Actions[0].Get();
        if (!Frame) { return Verdict(false, TEXT("missing mirror A for detail capture")); }
        const FVector Offsets[] = {FVector(-205, 5, 0), FVector(5, -205, 0)};
        if (DetailAngle % 2 == 1)
        {
            if (Now - StageStartedSeconds < .65) { return true; }
            if (DetailAngle == 3)
            {
                DetailAngle = 0;
                return Capture(World, SecondName, Next, Now - StageStartedSeconds);
            }
            ++DetailAngle;
            return Capture(World, FirstName, Step, Now - StageStartedSeconds);
        }
        if (!FThreeChests51Witness::MoveHero(Hero, Frame->GetActorLocation() + Offsets[DetailAngle / 2]))
        {
            return Verdict(false, TEXT("mirror detail placement failed"));
        }
        ++DetailAngle;
        StageStartedSeconds = Now;
        return true;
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

    bool MatchesLive(const FGirlSaviorSideChallenge& Row, const UGirlSaviorExpeditionLootComponent& Loot) const
    {
        return Row.SwitchMask == ExpectedMask && Row.bSolved == bSolved
            && Loot.IsPuzzleCacheUnlocked(Row.Reward->CacheId) == bSolved
            && Loot.IsCacheOpened(Row.Reward->CacheId) == bClaimed && MatchesBag(Loot.GetBagState());
    }

    bool MatchesCheckpoint(const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation) const
    {
        if (Generation <= GenerationBeforeInteraction || Checkpoint.Marker.RoomId != RoomId
            || Checkpoint.Trigger != EGirlSaviorExpeditionCheckpointTrigger::SideChallengeUpdated) { return false; }
        const auto* Puzzle = Checkpoint.Route.Runtime.Puzzles.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
        const auto* Cache = Checkpoint.Loot.Caches.Find(FGirlSaviorSideChallenge::Cache(RoomId));
        return Puzzle && Puzzle->Tier == Tier && Puzzle->SwitchMask == ExpectedMask && Puzzle->bSolved == bSolved
            && Puzzle->Awards == FrozenAwards && Cache && Cache->ResolvedAwards == FrozenAwards && Cache->bOpened == bClaimed
            && MatchesBag(Checkpoint.MakeLiveLootSnapshot().Bag) && Checkpoint.IsStructurallyValid();
    }

    bool Tick(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation)
    {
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
            return Entry.Role == TEXT("MagicMirrors") && Entry.MirrorTier == Tier && (RoomId.IsNone() || Entry.RoomId == RoomId);
        });
        if (!Row || Row->Actions.Num() != (Tier == 3 ? 4 : 3) || !Row->Reward.IsValid())
        {
            return Verdict(false, TEXT("missing requested generated mirror tier or binding"));
        }
        const auto& Loot = Encounter.GetExpeditionLoot();
        if (RoomId.IsNone())
        {
            RoomId = Row->RoomId;
            const auto* Room = Encounter.Rooms.FindByPredicate([this](const auto& Entry)
                { return IsValid(Entry.Get()) && Entry->RoomId == RoomId; });
            const auto* Cache = Checkpoint.Loot.Caches.Find(Row->Reward->CacheId);
            if (!Room || !Cache || Cache->ResolvedAwards.IsEmpty())
            {
                return Verdict(false, TEXT("missing fresh room or frozen award"));
            }
            OverviewPosition = (*Room)->GetActorLocation() + FRotator(0,45,0).RotateVector(Tier == 3 ? FVector(-120,65,0) : FVector(-222,-58,0));
            if (!FThreeChests51Witness::MoveHero(*Hero, OverviewPosition)) { return Verdict(false, TEXT("overview placement failed")); }
            InitialBag = Loot.GetBagState();
            FrozenAwards = Cache->ResolvedAwards;
            Turns = GetTurns(Tier);
            StageStartedSeconds = Now;
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MagicMirrors53 placement=teleport run=%s room=%s variant=%s tier=%d seed=%d"),
                *Checkpoint.RunId.ToString(EGuidFormats::Digits), *RoomId.ToString(), *Row->VariantId.ToString(), Tier,
                Checkpoint.Route.Assembly.Seed);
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
        const double Elapsed = Now - StageStartedSeconds;
        FText Error;
        switch (Step)
        {
        case EStep::Approach:
            if (!MatchesLive(*Row, Loot) || !Row->Reward->IsHidden()) { return Verdict(false, TEXT("incorrect starting state")); }
            if (Elapsed >= .75) { return Capture(World, TEXT("01-Approach.png"), EStep::InitialDetail, Elapsed); }
            break;
        case EStep::InitialDetail:
            return CaptureDetails(World, *Hero, *Row, TEXT("01a-InitialSilver.png"), TEXT("01b-InitialSilver.png"), EStep::Turn, Now);
        case EStep::Turn:
        {
            const auto& Turn = Turns[TurnIndex];
            const auto* Action = Row->Actions[Turn.ActionIndex].Get();
            const FVector BesideFrame = FRotator(0,45,0).RotateVector(FVector(Turn.ActionIndex == 2 ? 70 : -55, 102, 0));
            if (!Action || !FThreeChests51Witness::MoveHero(*Hero, Action->GetActorLocation() + BesideFrame)
                || !Route.TryInteract(*Hero, Error))
            {
                return Verdict(false, FString::Printf(TEXT("turn rejected action=%d reason=%s"), Turn.ActionIndex, *Error.ToString()));
            }
            ExpectedMask = Turn.Mask;
            bSolved = TurnIndex == Turns.Num() - 1;
            GenerationBeforeInteraction = Generation;
            StageStartedSeconds = Now;
            if (!MatchesLive(*Row, Loot)) { return Verdict(false, TEXT("unexpected pose, unlock or bag after turn")); }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MagicMirrors53 action=%d mask=%u solved=%d"), Turn.ActionIndex,
                uint32(ExpectedMask), bSolved);
            if (bSolved)
            {
                if (Row->IsRewardReady() || !FThreeChests51Witness::MoveHero(*Hero, Row->Reward->GetActorLocation() + FVector(-5,-76,0))
                    || !Row->Reward->IsPawnInReach(*Hero)
                    || Route.TryInteract(*Hero, Error) || !MatchesLive(*Row, Loot))
                {
                    return Verdict(false, TEXT("travel did not block the early claim"));
                }
                Step = EStep::Slide;
            }
            else { Step = EStep::Observe; }
            break;
        }
        case EStep::Observe:
            if (Elapsed >= .38 && MatchesCheckpoint(Checkpoint, Generation))
            {
                const auto& Turn = Turns[TurnIndex++];
                const EStep Next = Mode == TEXT("SavePartial") && TurnIndex == Turns.Num() - 1 ? EStep::Done : EStep::Turn;
                if (Turn.CaptureName) { return Capture(World, Turn.CaptureName, Next, Elapsed); }
                Step = Next;
            }
            break;
        case EStep::Slide:
            if (Elapsed >= .35)
            {
                if ((Elapsed < .85 && (Row->IsRewardReady() || !Row->Reward->IsPawnInReach(*Hero) || Route.TryInteract(*Hero, Error))) || !MatchesLive(*Row, Loot))
                {
                    return Verdict(false, TEXT("cache opened or changed the bag during travel"));
                }
                UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MagicMirrors53 claimBlockedImmediately=1 midSlideChecked=%d elapsedSeconds=%.3f"),
                    Elapsed < .85, Elapsed);
                return Capture(World, TEXT("05-RewardTravel.png"), EStep::Closed, Elapsed);
            }
            break;
        case EStep::Closed:
            if (Elapsed >= 1.05 && !Row->IsRewardReady()) { return Verdict(false, TEXT("reward travel has not completed")); }
            if (Elapsed >= 1.2 && MatchesCheckpoint(Checkpoint, Generation))
            {
                if (Row->Reward->IsHidden() || !MatchesLive(*Row, Loot)) { return Verdict(false, TEXT("closed reward unavailable")); }
                if (!FThreeChests51Witness::MoveHero(*Hero, OverviewPosition)) { return Verdict(false, TEXT("solved overview placement failed")); }
                StageStartedSeconds = Now;
                Step = EStep::SolvedOverview;
            }
            break;
        case EStep::SolvedOverview:
            if (Elapsed >= .65) { return Capture(World, TEXT("06-RewardClosed.png"), EStep::SolvedDetail, Elapsed); }
            break;
        case EStep::SolvedDetail:
            return CaptureDetails(World, *Hero, *Row, TEXT("06a-SolvedSilver.png"), TEXT("06b-SolvedSilver.png"),
                Mode == TEXT("SaveClosed") ? EStep::Done : EStep::Claim, Now);
        case EStep::Claim:
            if (!FThreeChests51Witness::MoveHero(*Hero, Row->Reward->GetActorLocation() + FVector(-5,-76,0)) || !Route.TryInteract(*Hero, Error))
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
            return Verdict(true, FString::Printf(TEXT("run=%s room=%s marker=%s generation=%lld mask=%u solved=%d claimed=%d"),
                *Checkpoint.RunId.ToString(EGuidFormats::Digits), *RoomId.ToString(), *Checkpoint.Marker.MarkerId.ToString(),
                Generation, uint32(ExpectedMask), bSolved, bClaimed));
        default:
            break;
        }
        return true;
    }
};
