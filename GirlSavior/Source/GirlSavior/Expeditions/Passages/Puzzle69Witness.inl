    FName Puzzle69Destination;
    double Puzzle69StageTime = 0.;
    bool bPairStarted = false;
    bool bPairStaged = false;
    int32 PairInputIndex = 0;
    bool bPairOnBypass = false;

    // Stage at the approach, then cross the actual seam. A marker copied from the launch
    // checkpoint would resume a waiting encounter in a room that cannot start it.
    bool EnterPuzzle69(UWorld& World, AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route,
        const FGirlSaviorExpeditionCheckpoint& Point)
    {
        if (Point.Marker.RoomId == Puzzle69Destination && Point.Trigger == EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry)
        {
            UE_LOG(LogPassage60, Display, TEXT("PASSAGE62 spur=%s result=0 detail=live"), *Point.Marker.MarkerId.ToString());
            return Finish(Point.IsStructurallyValid(), TEXT("Puzzle69 seeded room checkpoint"));
        }
        const auto* Layout = Route.GeneratedRoomLayout.Get();
        if (!Layout) return Finish(false, TEXT("Puzzle69 missing layout"));
        const auto* Link = Layout->Connections.FindByPredicate([&](const auto& Row)
        {
            return Row.Second.RoomInstanceId == Puzzle69Destination
                && (!Cast<AGirlSaviorCombatDoor>(Row.InsertActor.Get()) || CastChecked<AGirlSaviorCombatDoor>(Row.InsertActor.Get())->IsOpen());
        });
        if (!Link) return Finish(false, TEXT("Puzzle69 missing approach"));
        const auto& Endpoint = Puzzle69StageTime == 0. ? Link->First : Link->Second;
        const auto* Module = Layout->Rooms.FindByPredicate([&](const auto& Room) { return Room && Room->RoomInstanceId == Endpoint.RoomInstanceId; });
        if (!Module) return Finish(false, TEXT("Puzzle69 missing room"));
        const auto* Opening = (*Module)->Openings.FindByPredicate([&](const auto& Row) { return Row.OpeningId == Endpoint.OpeningId; });
        if (!Opening) return Finish(false, TEXT("Puzzle69 missing opening"));
        FVector Position = (Opening->EntryTransformLocal * (*Module)->GetActorTransform()).GetLocation();
        Position.Z = (*Module)->GetActorLocation().Z + Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
        Pawn.GetCharacterMovement()->StopMovementImmediately();
        if (Puzzle69StageTime == 0.)
        {
            if (!Pawn.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics)) return Finish(false, TEXT("Approach"));
            Route.ResetCheckpointArrival(Position);
            Puzzle69StageTime = World.GetTimeSeconds();
        }
        else if (World.GetTimeSeconds() > Puzzle69StageTime + 10.) { return Finish(false, TEXT("Puzzle69 checkpoint timeout")); }
        else if (World.GetTimeSeconds() > Puzzle69StageTime + .2 && !Route.WasCheckpointRoomVisited(Puzzle69Destination))
        {
            Pawn.SetActorLocation(Position, true);
        }
        return true;
    }

    bool CheckPuzzle69Pair(UWorld& World, AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route,
        const FGirlSaviorExpeditionCheckpoint& Point)
    {
        auto* Gate = Route.FixedPuzzle.Get();
        auto* Plates = Route.FixedSidePuzzle.Get();
        if (!Gate || !Gate->VasePoint || !Plates || !Route.GeneratedPuzzleGate || !Route.GeneratedObjectiveGate)
            return Finish(false, TEXT("Pair needs the vase and Plates"));
        auto& Loot = Route.GetBoundEncounter()->GetExpeditionLoot();
        const auto* Music = Point.Route.Runtime.Puzzles.FindByPredicate([&](const auto& Row) { return Row.PuzzleId == Plates->PuzzleId; });
        if (!Music || Route.GeneratedObjectiveGate->IsOpen() || Gate->IsSolved() != Route.GeneratedPuzzleGate->IsOpen()
            || Gate->IsSolved() != Loot.IsPuzzleCacheUnlocked(Gate->RewardCache->CacheId)
            || Plates->IsSolved() != Loot.IsPuzzleCacheUnlocked(Plates->RewardCache->CacheId))
            return Finish(false, TEXT("Puzzle69 gate or ledger mismatch"));
        if (!bPairStarted)
        {
            if (!CheckVisitTopology(Point)) return Finish(false, TEXT("Initial pair topology"));
            bPairStarted = true;
            Puzzle69StageTime = World.GetTimeSeconds();
        }
        if (Puzzle69Destination.IsNone() && World.GetTimeSeconds() - Puzzle69StageTime > 30.) return Finish(false, TEXT("Puzzle69 solve timeout"));
        const auto Use = [&](AGirlSaviorExpeditionInteractionPoint& Action)
        {
            if (!bPairStaged)
            {
                bPairStaged = true;
                return StageAt(Pawn, Route, *Action.InteractionVolume) || Finish(false, TEXT("Puzzle69 interaction approach"));
            }
            if (!Pawn.GetCharacterMovement()->IsMovingOnGround()) return true;
            FText Error;
            if (!Route.TryInteract(Pawn, Error)) return Finish(false, *Error.ToString());
            bPairStaged = false;
            UE_LOG(LogPassage60, Display, TEXT("Puzzle69 used %s"), *Action.SourceId.ToString());
            return true;
        };
        if (!Gate->IsSolved() && (Plates->IsSolved() || !FParse::Param(FCommandLine::Get(), TEXT("PlatesFirst"))))
            return Use(*Gate->VasePoint);
        if (!Plates->IsSolved())
        {
            if (Plates->GetPhase() == EGirlSaviorMusicalPlatesPhase::AwaitShow) return Use(*Plates->ShowPoint);
            if (Plates->GetPhase() != EGirlSaviorMusicalPlatesPhase::AcceptingInput || Plates->GetEnteredCount() != PairInputIndex) return true;
            if (!Music->InputOrder.IsValidIndex(PairInputIndex)) return Finish(false, TEXT("Invalid melody"));
            // A valid note begins with a grounded step off the preceding pad.
            FVector Centre = FVector::ZeroVector;
            for (const auto& Plate : Plates->Plates) { Centre += Plate->GetActorLocation(); }
            Centre /= Plates->Plates.Num();
            if (!bPairOnBypass)
            {
                Centre.Z = Plates->GetActorLocation().Z + Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
                Pawn.GetCharacterMovement()->StopMovementImmediately();
                Pawn.SetActorLocation(Centre, false, nullptr, ETeleportType::TeleportPhysics);
                Route.ResetCheckpointArrival(Centre);
                bPairOnBypass = true;
                return true;
            }
            if (!Pawn.GetCharacterMovement()->IsMovingOnGround()) return true;
            for (const auto& Plate : Plates->Plates)
            {
                if (FName(*StaticEnum<EGirlSaviorMusicalPlateSymbol>()->GetNameStringByValue(int64(Plate->Symbol))) != Music->InputOrder[PairInputIndex]) continue;
                FVector Position = Plate->GetActorLocation() + (Centre - Plate->GetActorLocation()).GetSafeNormal2D() * 65.;
                Position.Z = Plates->GetActorLocation().Z + Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.;
                Pawn.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
                Route.ResetCheckpointArrival(Position);
                bPairOnBypass = false;
                ++PairInputIndex;
                return true;
            }
            return Finish(false, TEXT("Missing plate"));
        }
        if (!Loot.IsCacheOpened(Plates->RewardCache->CacheId) && !Plates->IsRewardReady()) return true;
        if (FParse::Param(FCommandLine::Get(), TEXT("Puzzle69Claim")))
        {
            for (auto* Cache : {Gate->RewardCache.Get(), Plates->RewardCache.Get()})
            {
                if (!Loot.IsCacheOpened(Cache->CacheId)) return Use(*Cache);
                FText Error;
                if (Loot.TryOpenCache(Cache->CacheId, Error)) return Finish(false, TEXT("Duplicate award"));
            }
        }
        if (!Observe(World, TEXT("69Solved"))) return true;
        const auto* Next = Point.Route.Connections.FindByPredicate([&](const auto& Link) { return Link.ConnectionId == Gate->GateConnectionId; });
        if (!Next) return Finish(false, TEXT("Gate link missing"));
        if (Puzzle69Destination.IsNone())
        {
            Puzzle69Destination = Next->Second.RoomInstanceId;
            Puzzle69StageTime = 0.;
        }
        if (Point.Marker.RoomId == Puzzle69Destination)
        {
            for (const auto& Row : Point.Route.Runtime.Puzzles)
            {
                if ((Row.PuzzleId == Gate->PuzzleId || Row.PuzzleId == Plates->PuzzleId)
                    && (!Row.bSolved || Point.Loot.Caches.FindChecked(Row.CacheId).bOpened != FParse::Param(FCommandLine::Get(), TEXT("Puzzle69Claim"))))
                    return Finish(false, TEXT("Puzzle69 progress lost"));
            }
        }
        return EnterPuzzle69(World, Pawn, Route, Point);
    }
