enum class EGalleryDoorAcceptanceResult : uint8 { Pending, Verified, Failed };

class FGalleryDoorAcceptance
{
    using EResult = EGalleryDoorAcceptanceResult;
    enum class EStep : uint8 { Locate, Start, Play, Leave, Return, Reward, Claim, Saved, Done };

    EStep Step = EStep::Locate;
    FName RoomId;
    FGuid RunId;
    FVector MarkPosition;
    int64 GenerationBeforeClaim = 0;
    bool bInterrupted = false;
    bool bDrawing = false;
    bool bSignal = false;
    bool bHeld = false;
    double ShotDeadline = 0.;
    double NextAimTime = 0.;
    TArray<FGirlSaviorMaterialAward> Awards;
    FGirlSaviorRunBagState ExpectedBag;

    EResult Fail(UGirlSaviorFireComponent& Fire, const TCHAR* Reason) const
    {
        if (bHeld) Fire.SetFireButtonDown(false);
        UE_LOG(LogPassage60, Error, TEXT("PASSAGE62 gallery failure step=%d room=%s reason=%s"),
            int32(Step), *RoomId.ToString(), Reason);
        return EResult::Failed;
    }

    static bool Stage(AGirlSaviorCharacter& Pawn, const FVector& Position)
    {
        Pawn.GetCharacterMovement()->StopMovementImmediately();
        return Pawn.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
    }

    bool MatchesBag(const FGirlSaviorRunBagState& Bag) const
    {
        return ExpectedBag.MaterialCounts.OrderIndependentCompareEqual(Bag.MaterialCounts)
            && ExpectedBag.IndividualFinds == Bag.IndividualFinds;
    }

public:
    EResult Tick(AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route,
        AGirlSaviorCombatEncounter& Encounter, const FGirlSaviorExpeditionCheckpoint& Point,
        int64 Generation, int32 VisitNumber)
    {
        using GirlSavior::Gallery::EPhase;
        if (Step == EStep::Done) return EResult::Verified;
        auto* Fire = Pawn.GetFireComponent();
        auto* Player = Cast<AGirlSaviorPlayerController>(Pawn.GetController());
        if (!Fire || !Player) return EResult::Failed;
        const auto* Row = Route.SideChallenges.FindByPredicate([this](const auto& Entry)
        {
            return Entry.GalleryTier == 1 && (RoomId.IsNone() || Entry.RoomId == RoomId);
        });
        auto* Board = Row ? Row->GalleryBoard.Get() : nullptr;
        auto* Reward = Row ? Row->Reward.Get() : nullptr;
        auto* Mark = Row && Row->Actions.Num() == 1 ? Row->Actions[0].Get() : nullptr;
        if (!Board || !Reward || !Reward->InteractionVolume || !Mark || !Mark->InteractionVolume)
            return Fail(*Fire, TEXT("eligible tier I gallery absent from physically admitted route"));
        const auto* Puzzle = Point.Route.Runtime.Puzzles.FindByPredicate([Row](const auto& Entry)
        {
            return Entry.RoomId == Row->RoomId;
        });
        const auto* Cache = Point.Loot.Caches.Find(Reward->CacheId);
        const auto& Loot = Encounter.GetExpeditionLoot();
        const auto View = Board->GetView();
        const double Now = Pawn.GetWorld()->GetTimeSeconds();
        FText Error;
        if (Step == EStep::Locate)
        {
            RoomId = Row->RoomId;
            RunId = Point.RunId;
            if (!Puzzle || Puzzle->Tier != 1 || Puzzle->SwitchMask != 0
                || Puzzle->FamilyId != Row->Role || Puzzle->VariantId != Row->VariantId
                || !Cache || Cache->ResolvedAwards.IsEmpty() || Puzzle->Awards != Cache->ResolvedAwards)
                return Fail(*Fire, TEXT("admitted gallery and frozen awards disagree with checkpoint"));
            Awards = Cache->ResolvedAwards;
            ExpectedBag = Loot.GetBagState();
            UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 gallery admitted run=%s room=%s variant=%s seed=%d visit=%d"),
                *RunId.ToString(), *RoomId.ToString(), *Row->VariantId.ToString(), Point.Route.Assembly.Seed, VisitNumber);
            if (VisitNumber > 1)
            {
                if (!Puzzle->bSolved || !Cache->bOpened || !Row->bSolved || !View.bClaimed
                    || !Loot.IsCacheOpened(Reward->CacheId)
                    || !StageAt(Pawn, Route, *Reward->InteractionVolume))
                    return Fail(*Fire, TEXT("re-entered gallery lost claimed reward"));
                Step = EStep::Saved;
                return EResult::Pending;
            }
            if (Puzzle->bSolved || Cache->bOpened || Row->bSolved || View.Phase != EPhase::Ready || !Reward->IsHidden()
                || !StageAt(Pawn, Route, *Mark->InteractionVolume))
                return Fail(*Fire, TEXT("fresh gallery was solved, exposed or could not stage its mark"));
            MarkPosition = Pawn.GetActorLocation();
            Step = EStep::Start;
            return EResult::Pending;
        }
        if (Point.RunId != RunId) return Fail(*Fire, TEXT("run changed inside gallery"));
        const auto* Current = Encounter.GetCurrentRoom();
        if (!Current || Current->RoomId != RoomId) return EResult::Pending;

        switch (Step)
        {
        case EStep::Start:
            if (!Route.TryInteract(Pawn, Error)) return Fail(*Fire, TEXT("start or retry rejected"));
            Step = EStep::Play;
            break;
        case EStep::Play:
        {
            if (bHeld && (Fire->GetNextShotGameTime() > ShotDeadline || View.Phase != EPhase::Live))
            {
                Fire->SetFireButtonDown(false);
                bHeld = false;
                NextAimTime = Now + .22;
            }
            if (View.Phase == EPhase::Countdown)
            {
                bDrawing |= View.CurtainOpen > .05 && View.CurtainOpen < .95;
                bSignal |= View.SignalAge >= 0.;
            }
            if (View.Phase == EPhase::Solved)
            {
                if (!bInterrupted || !bDrawing || !bSignal || View.Score != GirlSavior::Gallery::Total(1)
                    || !Row->bSolved || Row->IsRewardReady() || !MatchesBag(Loot.GetBagState())
                    || !StageAt(Pawn, Route, *Reward->InteractionVolume)
                    || !Reward->IsPawnInReach(Pawn) || Route.TryInteract(Pawn, Error))
                    return Fail(*Fire, TEXT("victory state, curtain sequence or early claim guard failed"));
                Step = EStep::Reward;
                break;
            }
            if (View.Phase == EPhase::Timeout || View.Phase == EPhase::Left || View.Phase == EPhase::Threat
                || !MatchesBag(Loot.GetBagState()))
                return Fail(*Fire, TEXT("unexpected interruption or loot change"));
            if (View.Phase != EPhase::Live || bHeld || Now < NextAimTime || Now < Fire->GetNextShotGameTime()) break;
            if (!bInterrupted && View.Score > 0)
            {
                if (!Stage(Pawn, MarkPosition - Board->GetActorForwardVector() * 200.))
                    return Fail(*Fire, TEXT("could not leave gallery circle"));
                Step = EStep::Leave;
                break;
            }
            int32 Target = 0;
            while (Target < GirlSavior::Gallery::TargetCount(1) && View.Hit[Target]) ++Target;
            if (Target == GirlSavior::Gallery::TargetCount(1)) break;
            FVector AimPosition = Board->WorldCenter(Target);
            AimPosition.Z = Pawn.GetCapsuleComponent()->GetComponentLocation().Z;
            FVector2D Screen;
            if (!Player->ProjectWorldLocationToScreen(AimPosition, Screen))
                return Fail(*Fire, TEXT("target aim is outside projection"));
            Player->SetMouseLocation(FMath::RoundToInt(Screen.X), FMath::RoundToInt(Screen.Y));
            ShotDeadline = Fire->GetNextShotGameTime();
            Fire->SetFireButtonDown(true);
            bHeld = true;
            break;
        }
        case EStep::Leave:
            if (View.Phase == EPhase::Left)
            {
                if (View.Score != 0 || !MatchesBag(Loot.GetBagState()) || !Stage(Pawn, MarkPosition))
                    return Fail(*Fire, TEXT("leaving did not clear the partial score"));
                bInterrupted = true;
                Step = EStep::Return;
            }
            break;
        case EStep::Return:
            if (View.CurtainOpen <= .03) Step = EStep::Start;
            break;
        case EStep::Reward:
            if (View.CurtainOpen > .03 || View.FinaleAge < 2. || !Row->IsRewardReady()) break;
            if (!Puzzle || !Puzzle->bSolved || !Cache || Cache->bOpened) break;
            // Victory slides the interaction volume away from the earlier refusal position.
            if (Reward->IsHidden() || !Loot.IsPuzzleCacheUnlocked(Reward->CacheId)
                || !StageAt(Pawn, Route, *Reward->InteractionVolume))
                return Fail(*Fire, TEXT("settled reward hidden, locked or could not stage its final volume"));
            Step = EStep::Claim;
            break;
        case EStep::Claim:
            if (!Reward->IsPawnInReach(Pawn)) return Fail(*Fire, TEXT("settled reward out of reach"));
            if (!Route.TryInteract(Pawn, Error))
            {
                UE_LOG(LogPassage60, Error, TEXT("PASSAGE62 gallery claim interaction error=%s"), *Error.ToString());
                return Fail(*Fire, TEXT("settled reward interaction refused"));
            }
            for (const auto& Award : Awards) ExpectedBag.MaterialCounts.FindOrAdd(Award.MaterialId) += Award.Count;
            GenerationBeforeClaim = Generation;
            Step = EStep::Saved;
            break;
        case EStep::Saved:
            if (!Puzzle || !Puzzle->bSolved || Puzzle->Awards != Awards || !Cache
                || Cache->ResolvedAwards != Awards || !Cache->bOpened || Generation <= GenerationBeforeClaim)
                break;
            if (!Loot.IsCacheOpened(Reward->CacheId) || !Reward->IsPawnInReach(Pawn)
                || Route.TryInteract(Pawn, Error) || !MatchesBag(Loot.GetBagState())
                || !MatchesBag(Point.MakeLiveLootSnapshot().Bag))
                return Fail(*Fire, TEXT("expected one durable claim and repeat refusal"));
            UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 gallery verified run=%s room=%s visit=%d generation=%lld interrupt=%d"),
                *RunId.ToString(), *RoomId.ToString(), VisitNumber, Generation, bInterrupted);
            Step = EStep::Done;
            return EResult::Verified;
        default:
            break;
        }
        return EResult::Pending;
    }
};
