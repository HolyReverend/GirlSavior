constexpr TCHAR MusicalPlatesWitnessFlag[] = TEXT("GirlSaviorWitnessMusicalPlates52=");

struct FMusicalPlates52Witness
{
    using EPhase = EGirlSaviorMusicalPlatesPhase;
    using ESymbol = EGirlSaviorMusicalPlateSymbol;
    enum class EStep : uint8
    {
        LeaveShelter, Approach, CentreFrame, MoveToOrgan, OrganFrame, MoveToLeftPipes, LeftPipesFrame,
        Show, ShowFrame, Playback, Bypass, Enter, ReadEntry, HoldPrefix, RecoveryActions, RecoveryEnter, RecoveryHold, RecoveryDim, RecoveryReady, RecoveryExpired, Replay,
        HintReady, Hint, HintFrame, MoveToRightPipes, RightPipesFrame, ProgressFrame, Slide, Closed, Claim, Claimed, Save
    };

    EStep Step = EStep::LeaveShelter;
    FThreeChests51Witness CaptureWriter;
    FString Mode;
    FName RoomId;
    TArray<ESymbol> Sequence;
    FGirlSaviorRunBagState InitialBag;
    TArray<FGirlSaviorMaterialAward> Awards;
    FVector SeamDestination;
    FVector RoomCentre;
    FVector PlateCentre;
    FName SeamRoom;
    int64 InitialGeneration = 0;
    int32 CompletedErrors = 0;
    int32 InputIndex = 0;
    int32 Tier = 0;
    int32 Seed = 0;
    double Yaw = 0;
    double NextSeconds = 0.0;
    double RecoveryObservedSeconds = 0.0;
    double RecoveryDeadline = 0.0;
    double SolvedSeconds = 0.0;
    bool bReplaying = false;
    bool bClaimed = false;

    bool Verdict(bool bPassed, const FString& Details) const
    {
        return Finish(bPassed, FString::Printf(
            TEXT("scenario=MusicalPlates52 mode=%s stage=%u tier=%d seed=%d yaw=%.0f errors=%d entered=%d %s"),
            *Mode, uint32(Step), Tier, Seed, Yaw, CompletedErrors, InputIndex, *Details));
    }

    static TArray<ESymbol> ExpectedSequence(int32 SelectedTier)
    {
        switch (SelectedTier)
        {
        case 1: return {ESymbol::Circle, ESymbol::Star};
        case 2: return {ESymbol::Triangle, ESymbol::Square, ESymbol::Circle};
        case 3: return {ESymbol::Square, ESymbol::Star, ESymbol::Triangle, ESymbol::Square, ESymbol::Star, ESymbol::Circle};
        default: return {};
        }
    }

    static bool Move(AGirlSaviorCharacter& Hero, const FVector& Position)
    {
        Hero.GetCharacterMovement()->StopMovementImmediately();
        return FThreeChests51Witness::MoveHero(Hero, Position);
    }

    bool Capture(const UWorld& World, const TCHAR* Filename, EStep Next)
    {
        Step = Next;
        return CaptureWriter.Capture(World, Filename, FThreeChests51Witness::EStep::Approach, World.GetTimeSeconds(), TEXT("MusicalPlates52"));
    }

    static bool VerifyMusicalSlots(const AGirlSaviorMusicalPlates& Puzzle, const AGirlSaviorExpeditionRoute& Route,
        const TCHAR* PhaseName)
    {
        using namespace GirlSavior::PuzzleArt;
        const auto* Cue = Cast<UMaterialInstanceConstant>(MusicalCueMaterial());
        const auto* Surface = Cast<UMaterialInstanceConstant>(MusicalSurfaceMaterial());
        if (!Cue || !Surface) { return false; }
        int32 Slots = 0, Sections = 0, Triangles = 0, Components = 0, Failures = 0;
        const auto Check = [&](const AActor* Owner)
        {
            if (!IsValid(Owner)) { ++Failures; return; }
            TInlineComponentArray<UMeshComponent*> Parts(Owner);
            for (auto* Part : Parts)
            {
                auto* Mesh = Cast<UProceduralMeshComponent>(Part);
                if (Mesh && Mesh->GetNumSections() == 0) { continue; }
                ++Components;
                if (Mesh)
                {
                    Sections += Mesh->GetNumSections();
                    for (int32 Index = 0; Index < Mesh->GetNumSections(); ++Index)
                    {
                        const auto* Section = Mesh->GetProcMeshSection(Index);
                        if (!Section || Section->bEnableCollision) { ++Failures; }
                        else { Triangles += Section->ProcIndexBuffer.Num() / 3; }
                    }
                }
                for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
                {
                    ++Slots;
                    const auto* Bound = Part->GetMaterial(Slot);
                    const auto* Dynamic = Cast<UMaterialInstanceDynamic>(Bound);
                    const auto* Expected = Mesh ? Surface : Cue;
                    if ((Bound != Expected && (!Dynamic || Dynamic->Parent != Expected))
                        || Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Part->CanEverAffectNavigation())
                    {
                        ++Failures;
                        UE_LOG(LogGeneratedExpeditionProbe, Error, TEXT("MusicalPlates52 owner=%s part=%s slot=%d material=%s"),
                            *Owner->GetName(), *Part->GetName(), Slot, *GetNameSafe(Bound));
                    }
                }
            }
        };
        const auto RequirePart = [&](const AActor* Owner, FName Name)
        {
            if (!Owner) { ++Failures; return; }
            TInlineComponentArray<UProceduralMeshComponent*> Pieces(Owner);
            auto* Found = Pieces.FindByPredicate([Name](const auto* Piece) { return Piece->GetFName() == Name; });
            auto* Mesh = Found ? *Found : nullptr;
            const auto* Section = Mesh ? Mesh->GetProcMeshSection(0) : nullptr;
            if (!Section || Section->ProcIndexBuffer.IsEmpty() || !Mesh->IsRegistered() || !Mesh->IsVisible())
            {
                ++Failures;
                UE_LOG(LogGeneratedExpeditionProbe, Error, TEXT("MusicalPlates52 missing required part %s"), *Name.ToString());
            }
        };
        Check(&Puzzle);
        RequirePart(&Puzzle, TEXT("RewardNiche"));
        Check(Puzzle.Display.Get());
        RequirePart(Puzzle.Display.Get(), TEXT("PipeOrgan"));
        if (Puzzle.GetSequenceLength() == 6) { RequirePart(Puzzle.Display.Get(), TEXT("SecondOrganBank")); }
        Check(Route.SidePuzzleEntrancePreview.Get());
        for (const auto& Plate : Puzzle.Plates)
        {
            Check(Plate.Get());
            RequirePart(Plate.Get(), TEXT("PlateBed"));
            RequirePart(Plate.Get(), TEXT("MovingSlab"));
        }
        for (const auto* Point : {Puzzle.ShowPoint.Get(), Puzzle.HintPoint.Get()})
        {
            if (!Point || !Point->InteractionVolume || !Point->InteractionVolume->IsQueryCollisionEnabled()) { ++Failures; }
            if (!Point) { continue; }
            TInlineComponentArray<UStaticMeshComponent*> Proxies(Point);
            for (const auto* Proxy : Proxies)
            {
                if (Proxy->GetStaticMesh() && Proxy->IsVisible()) { ++Failures; }
            }
        }
        int32 ChestTriangles = 0;
        for (const FName Tag : {FName(TEXT("AbyssChestBody")), FName(TEXT("AbyssChestLid"))})
        {
            const auto Parts = Puzzle.RewardCache->GetComponentsByTag(UProceduralMeshComponent::StaticClass(), Tag);
            auto* Part = Parts.Num() == 1 ? Cast<UProceduralMeshComponent>(Parts[0]) : nullptr;
            const auto* Section = Part ? Part->GetProcMeshSection(0) : nullptr;
            if (!Section || Section->ProcIndexBuffer.IsEmpty() || Section->bEnableCollision
                || !Part->IsRegistered() || !Part->GetVisibleFlag() || Part->CanEverAffectNavigation()
                || Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Part->GetNumMaterials() != 1
                || !Cast<UMaterialInstanceConstant>(Part->GetMaterial(0))
                || Part->GetMaterial(0) != Puzzle.RewardCache->ChestMaterial
                || Part->GetMaterial(0)->GetFName() != TEXT("MI_AbyssChest"))
            {
                ++Failures;
                UE_LOG(LogGeneratedExpeditionProbe, Error, TEXT("MusicalPlates52 invalid chest part %s"), *Tag.ToString());
            }
            else { ChestTriangles += Section->ProcIndexBuffer.Num() / 3; }
        }
        UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MusicalPlates52 chestTriangles=%d"), ChestTriangles);
        UE_LOG(LogGeneratedExpeditionProbe, Display,
            TEXT("MusicalPlates52 audit=%s slots=%d sections=%d proceduralTriangles=%d meshes=%d failures=%d cue=%s finish=%s"),
            PhaseName, Slots, Sections, Triangles, Components, Failures, *Cue->GetName(), *Surface->GetName());
        return Failures == 0 && Sections == (Puzzle.GetSequenceLength() == 6 ? 11 : 10);
    }

    static bool HasSolvedPlates(const AGirlSaviorMusicalPlates& Puzzle)
    {
        if (Puzzle.Plates.Num() != 4) { return false; }
        for (const auto& Plate : Puzzle.Plates)
        {
            if (!IsValid(Plate) || !FMath::IsNearlyEqual(Plate->GetSolvedStrength(), 1.f, .01f)
                || !FMath::IsNearlyEqual(Plate->GetPlateLiftCm(), 6., .1))
            {
                return false;
            }
        }
        return true;
    }

    bool HasHeldPrefix(const AGirlSaviorMusicalPlates& Puzzle) const
    {
        for (const auto& Plate : Puzzle.Plates)
        {
            const bool bAccepted = TArrayView<const ESymbol>(Sequence.GetData(), InputIndex).Contains(Plate->Symbol);
            if (!FMath::IsNearlyEqual(Plate->GetGoldStrength(), bAccepted ? 1.f : 0.f, .01f)
                || !FMath::IsNearlyEqual(Plate->GetPlateLiftCm(), bAccepted ? 6. : 0., .1))
            {
                return false;
            }
        }
        return true;
    }

    static FVector GetPipeView(const AGirlSaviorMusicalPlates& Puzzle, double SideCm)
    {
        const auto& Organ = *Puzzle.Display;
        const FVector Front = (Puzzle.ShowPoint->GetActorLocation() - Organ.GetActorLocation()).GetSafeNormal2D();
        return Organ.GetActorLocation() + Front * 95. + Organ.GetActorForwardVector() * SideCm;
    }

    bool BagMatches(const FGirlSaviorRunBagState& Bag) const
    {
        auto Materials = InitialBag.MaterialCounts;
        if (bClaimed)
        {
            for (const auto& Award : Awards) { Materials.FindOrAdd(Award.MaterialId) += Award.Count; }
        }
        return Materials.OrderIndependentCompareEqual(Bag.MaterialCounts) && InitialBag.IndividualFinds == Bag.IndividualFinds;
    }

    bool UsePoint(AGirlSaviorExpeditionRoute& Route, AGirlSaviorCharacter& Hero,
        const AGirlSaviorExpeditionInteractionPoint& Point, EStep Next)
    {
        FText Error;
        if (!Move(Hero, Point.GetActorLocation()) || !Route.TryInteract(Hero, Error))
        {
            return Verdict(false, FString::Printf(TEXT("action=%s rejected: %s"), *Point.SourceId.ToString(), *Error.ToString()));
        }
        Step = Next;
        return true;
    }

    bool CheckSave(AGirlSaviorExpeditionRoute& Route, AGirlSaviorCharacter& Hero,
        const AGirlSaviorMusicalPlates& Puzzle, const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation)
    {
        const auto* Saved = Checkpoint.Route.Runtime.Puzzles.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
        const auto* Cache = Checkpoint.Loot.Caches.Find(Puzzle.RewardCache->CacheId);
        if (Generation > InitialGeneration && Saved && Cache && Saved->ErrorCount == 2 && Saved->bHintUnlocked
            && Saved->bHintRevealed && Saved->bSolved == (Mode != TEXT("SaveHinted"))
            && Cache->bOpened == bClaimed && Saved->Awards == Awards && Cache->ResolvedAwards == Awards
            && BagMatches(Checkpoint.MakeLiveLootSnapshot().Bag))
        {
            return Verdict(Checkpoint.IsStructurallyValid(), FString::Printf(TEXT("room=%s marker=%s generation=%lld trigger=%d solved=%d claimed=%d"),
                *RoomId.ToString(), *Checkpoint.Marker.RoomId.ToString(), Generation, int32(Checkpoint.Trigger), Saved->bSolved, bClaimed));
        }
        if (!SeamRoom.IsNone())
        {
            if (SeamDestination.IsZero()) { return true; }
            const FVector Destination = SeamDestination;
            SeamDestination = FVector::ZeroVector;
            return FSmallCampfireWitness::MoveHero(Hero, Destination, true)
                || Verdict(false, TEXT("checkpoint seam blocked"));
        }
        const auto* Layout = Route.GeneratedRoomLayout.Get();
        if (!Layout) { return Verdict(false, TEXT("missing generated layout")); }
        const auto Resolve = [Layout, &Hero](const FGirlSaviorRoomOpeningRef& Endpoint, FVector& Location)
        {
            const auto* Module = Layout->Rooms.FindByPredicate([&](const auto& Row) { return Row && Row->RoomInstanceId == Endpoint.RoomInstanceId; });
            if (!Module) { return false; }
            const auto* Opening = (*Module)->Openings.FindByPredicate([&](const auto& Row) { return Row.OpeningId == Endpoint.OpeningId; });
            if (!Opening) { return false; }
            Location = (Opening->EntryTransformLocal * (*Module)->GetActorTransform()).GetLocation();
            Location.Z = (*Module)->GetActorLocation().Z + Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0;
            return true;
        };
        for (const auto& Link : Layout->Connections)
        {
            const bool bFirst = Link.First.RoomInstanceId == RoomId;
            if (!bFirst && Link.Second.RoomInstanceId != RoomId) { continue; }
            const auto& Neighbor = bFirst ? Link.Second : Link.First;
            const auto& Here = bFirst ? Link.First : Link.Second;
            const auto* Door = Cast<AGirlSaviorCombatDoor>(Link.InsertActor.Get());
            if (Door && !Door->IsOpen()) { continue; }
            const bool bEnterPuzzle = !Route.WasCheckpointRoomVisited(RoomId);
            const auto& From = bEnterPuzzle ? Neighbor : Here;
            const auto& To = bEnterPuzzle ? Here : Neighbor;
            FVector Start;
            if (Route.WasCheckpointRoomVisited(To.RoomInstanceId) || !Resolve(From, Start) || !Resolve(To, SeamDestination)) { continue; }
            SeamRoom = To.RoomInstanceId;
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MusicalPlates52 staged seam from=%s to=%s"),
                *From.RoomInstanceId.ToString(), *SeamRoom.ToString());
            NextSeconds = Hero.GetWorld()->GetTimeSeconds() + .2;
            return FSmallCampfireWitness::MoveHero(Hero, Start) || Verdict(false, TEXT("cannot stage incoming seam"));
        }
        return Verdict(false, TEXT("no open boundary into an unvisited room"));
    }

    bool Tick(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorExpeditionRoute& Route,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, int64 Generation)
    {
        auto* Hero = Encounter.GetHero();
        if (!Hero) { return Verdict(false, TEXT("missing hero")); }
        auto& World = *Encounter.GetWorld();
        const double Now = World.GetTimeSeconds();
        if (Step == EStep::LeaveShelter)
        {
            Step = EStep::Approach;
            return MoveWitnessOutOfShelter(World, Encounter, *Hero, Hero->GetActorLocation())
                || Verdict(false, TEXT("cannot leave entry shelter"));
        }
        if (Encounter.GetRunState() != EGirlSaviorRunState::Active || Now < NextSeconds) { return true; }
        auto* Puzzle = Route.FixedSidePuzzle.Get();
        if (!IsValid(Puzzle) || !IsValid(Puzzle->ShowPoint) || !IsValid(Puzzle->HintPoint)
            || !IsValid(Puzzle->Display) || !IsValid(Puzzle->RewardCache) || Puzzle->Plates.Num() != 4
            || Puzzle->Plates.ContainsByPredicate([](const auto& Plate) { return !IsValid(Plate); }))
        {
            return Verdict(false, TEXT("missing generated Musical Plates binding"));
        }
        const auto& Loot = Encounter.GetExpeditionLoot();
        if (RoomId.IsNone())
        {
            RoomId = Puzzle->RoomId;
            const auto* Saved = Checkpoint.Route.Runtime.Puzzles.FindByPredicate([this](const auto& Row) { return Row.RoomId == RoomId; });
            const auto* Cache = Checkpoint.Loot.Caches.Find(Puzzle->RewardCache->CacheId);
            if (!Saved || !Cache || Saved->Awards.IsEmpty() || Saved->Awards != Cache->ResolvedAwards
                || Puzzle->GetPhase() != EPhase::AwaitShow || !Puzzle->RewardCache->IsHidden())
            {
                return Verdict(false, TEXT("invalid initial puzzle or frozen loot"));
            }
            Tier = Saved->Tier;
            Seed = Checkpoint.Route.Assembly.Seed;
            Yaw = Puzzle->GetActorRotation().Yaw;
            Sequence = ExpectedSequence(Tier);
            TArray<FName> ExpectedNames;
            for (const auto Symbol : Sequence)
            {
                ExpectedNames.Add(FName(*StaticEnum<ESymbol>()->GetNameStringByValue(int64(Symbol))));
            }
            if (Sequence.IsEmpty() || Saved->InputOrder != ExpectedNames)
            {
                return Verdict(false, TEXT("admitted sequence differs from the authored tier"));
            }
            Awards = Saved->Awards;
            InitialBag = Loot.GetBagState();
            InitialGeneration = Generation;
            const auto* Layout = Route.GeneratedRoomLayout.Get();
            const auto* Room = Layout ? Layout->Rooms.FindByPredicate([this](const auto& Row)
                { return Row && Row->RoomInstanceId == RoomId; }) : nullptr;
            if (!Room) { return Verdict(false, TEXT("cannot locate the puzzle room centre")); }
            RoomCentre = (*Room)->GetActorLocation();
            PlateCentre = FVector::ZeroVector;
            for (const auto& Plate : Puzzle->Plates) { PlateCentre += Plate->GetActorLocation(); }
            PlateCentre /= Puzzle->Plates.Num();
            NextSeconds = Now + .75;
            Step = EStep::CentreFrame;
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MusicalPlates52 setup staged=1 room=%s variant=%s tier=%d seed=%d yaw=%.0f"),
                *RoomId.ToString(), *Saved->VariantId.ToString(), Tier, Seed, Yaw);
            return Move(*Hero, RoomCentre) || Verdict(false, TEXT("cannot stage room centre"));
        }
        if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
        if (!CaptureWriter.PendingCapture.IsEmpty())
        {
            if (IFileManager::Get().FileSize(*CaptureWriter.PendingCapture) <= 0) { return Verdict(false, TEXT("missing capture file")); }
            CaptureWriter.PendingCapture.Reset();
        }
#if WITH_EDITOR
        if (Step == EStep::CentreFrame && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
        {
            NextSeconds = Now + .35;
            return true;
        }
#endif
        if (Step == EStep::Save)
        {
            return CheckSave(Route, *Hero, *Puzzle, Checkpoint, Generation);
        }
        const auto* Current = Encounter.GetCurrentRoom();
        if (!Current || Current->RoomId != RoomId) { return true; }
        if (!BagMatches(Loot.GetBagState())) { return Verdict(false, TEXT("unexpected bag delta")); }

        switch (Step)
        {
        case EStep::CentreFrame:
        {
            FText Error;
            if (!VerifyMusicalSlots(*Puzzle, Route, TEXT("Start"))
                || !Route.GetInteractionView(*Hero).Prompt.IsEmpty() || Puzzle->ShowPoint->IsPawnInReach(*Hero)
                || Puzzle->TryUsePuzzleAction(Puzzle->ShowPoint->SourceId, *Hero, Encounter.GetExpeditionLoot(), Error)
                || Puzzle->GetPhase() != EPhase::AwaitShow
                || Puzzle->Plates.ContainsByPredicate([Hero](const auto& Plate) { return Plate->ContainsHeroAtFloor(*Hero); }))
            {
                return Verdict(false, TEXT("room centre exposed an interaction or triggered a plate"));
            }
            return Capture(World, TEXT("00-Centre.png"), EStep::MoveToOrgan);
        }
        case EStep::MoveToOrgan:
            Step = EStep::OrganFrame;
            NextSeconds = Now + .35;
            return Move(*Hero, Puzzle->ShowPoint->GetActorLocation()) || Verdict(false, TEXT("cannot stage at organ"));
        case EStep::OrganFrame:
        {
            const FText ShowPrompt = Puzzle->GetActionPrompt(*Puzzle->ShowPoint);
            if (!Puzzle->ShowPoint->IsPawnInReach(*Hero) || ShowPrompt.IsEmpty()
                || !Route.GetInteractionView(*Hero).Prompt.ToString().EndsWith(ShowPrompt.ToString(), ESearchCase::CaseSensitive))
            {
                return Verdict(false, TEXT("organ front did not offer the Show HUD prompt"));
            }
            return Capture(World, TEXT("00b-Organ.png"), EStep::MoveToLeftPipes);
        }
        case EStep::MoveToLeftPipes:
            Step = EStep::LeftPipesFrame;
            NextSeconds = Now + .35;
            return Move(*Hero, GetPipeView(*Puzzle, -90.)) || Verdict(false, TEXT("cannot frame the left pipes"));
        case EStep::LeftPipesFrame:
            return Capture(World, TEXT("00c-PipesLeft.png"), EStep::Show);
        case EStep::Show:
            NextSeconds = Now + .29;
            return UsePoint(Route, *Hero, *Puzzle->ShowPoint, EStep::ShowFrame);
        case EStep::ShowFrame:
            return Puzzle->GetPhase() == EPhase::Showing
                ? Capture(World, TEXT("01-Show.png"), EStep::Playback)
                : Verdict(false, TEXT("show did not start"));
        case EStep::Playback:
            if (Puzzle->GetPhase() == EPhase::Showing) { return true; }
            if (Puzzle->GetPhase() != EPhase::AcceptingInput || Puzzle->GetEnteredCount() != 0
                || Puzzle->GetErrorCount() != CompletedErrors)
            {
                return Verdict(false, TEXT("playback did not finish with a clean input row"));
            }
            Step = bReplaying ? EStep::HintReady : EStep::Bypass;
            if (bReplaying) { NextSeconds = Now + .33; }
            return true;
        case EStep::Bypass:
            Step = EStep::Enter;
            NextSeconds = Now + .12;
            return Move(*Hero, PlateCentre) || Verdict(false, TEXT("cannot reach bypass"));
        case EStep::Enter:
        {
            if (!Hero->GetCharacterMovement()->IsMovingOnGround()) { return true; }
            const bool bWrong = !bReplaying && InputIndex == 1;
            const auto WrongSymbol = Sequence[1] == ESymbol::Star ? ESymbol::Triangle : ESymbol::Star;
            const auto Symbol = bWrong ? WrongSymbol : Sequence[InputIndex];
            const auto* Plate = Puzzle->Plates.FindByPredicate([Symbol](const auto& Row) { return Row && Row->Symbol == Symbol; });
            Step = EStep::ReadEntry;
            NextSeconds = Now + .30;
            if (!Plate) { return Verdict(false, TEXT("missing plate")); }
            const FVector Offset = PlateCentre - (*Plate)->GetActorLocation();
            return Move(*Hero, (*Plate)->GetActorLocation() + Offset.GetSafeNormal2D() * 65.)
                || Verdict(false, TEXT("cannot stage entry on plate"));
        }
        case EStep::ReadEntry:
        {
            const bool bWrong = !bReplaying && InputIndex == 1;
            if (bWrong)
            {
                ++CompletedErrors;
                InputIndex = 0;
                if (Puzzle->GetErrorCount() != CompletedErrors || Puzzle->GetEnteredCount() != 0
                    || Puzzle->GetPhase() != EPhase::Recovering || Puzzle->IsHintRevealed())
                {
                    return Verdict(false, TEXT("a wrong second entry did not immediately reset the row and start recovery"));
                }
                if (!HasHeldPrefix(*Puzzle) || Puzzle->Plates.ContainsByPredicate([](const auto& Plate)
                    { return Plate->GetErrorStrength() <= 0.f; }))
                {
                    return Verdict(false, TEXT("wrong entry did not clear held plates and light red"));
                }
                RecoveryObservedSeconds = Now;
                RecoveryDeadline = Now + 3.0;
                return Capture(World, CompletedErrors == 1 ? TEXT("02-FirstMiss.png") : TEXT("03-SecondMiss.png"),
                    EStep::RecoveryActions);
            }
            ++InputIndex;
            if (Puzzle->GetErrorCount() != CompletedErrors || Puzzle->GetEnteredCount() != (Puzzle->IsSolved() ? 0 : InputIndex)
                || Puzzle->IsSolved() != (InputIndex == Sequence.Num()))
            {
                return Verdict(false, TEXT("grounded entry did not advance exactly one step"));
            }
            if (Puzzle->IsSolved())
            {
                SolvedSeconds = Now;
                FText Error;
                const FVector LastStep = Hero->GetActorLocation();
                auto& Chest = *Puzzle->RewardCache;
                if (Chest.IsHidden() || !Loot.IsPuzzleCacheUnlocked(Chest.CacheId) || Puzzle->IsRewardReady()
                    || !Move(*Hero, Chest.GetActorLocation() + Chest.GetActorForwardVector() * 45.)
                    || !Chest.IsPawnInReach(*Hero) || Route.TryInteract(*Hero, Error)
                    || Loot.IsCacheOpened(Chest.CacheId) || !BagMatches(Loot.GetBagState()) || !Move(*Hero, LastStep))
                {
                    return Verdict(false, TEXT("failed in-reach denial during the chest slide"));
                }
                UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MusicalPlates52 in-reach early claim denied, bag unchanged"));
                return Capture(World, TEXT("06-Solution.png"), EStep::Slide);
            }
            Step = EStep::HoldPrefix;
            // Each authored tier has a 0.65 s signal. The read already trails entry by about 0.30 s.
            NextSeconds = Now + .70;
            if (CompletedErrors == 0 && InputIndex == 1)
            {
                return Capture(World, TEXT("01b-Correct.png"), EStep::HoldPrefix);
            }
            return true;
        }
        case EStep::HoldPrefix:
            if (Puzzle->GetPhase() != EPhase::AcceptingInput || Puzzle->GetEnteredCount() != InputIndex
                || !HasHeldPrefix(*Puzzle))
            {
                return Verdict(false, TEXT("the accepted prefix did not remain raised and gold after its note"));
            }
            if (CompletedErrors == 0 && InputIndex == 1)
            {
                return Capture(World, TEXT("01c-Held.png"), EStep::Bypass);
            }
            Step = bReplaying && InputIndex == FMath::Min(2, Sequence.Num() - 1) ? EStep::ProgressFrame : EStep::Bypass;
            return true;
        case EStep::RecoveryActions:
        {
            FText Error;
            if (Puzzle->GetPhase() != EPhase::Recovering
                || !Puzzle->GetActionPrompt(*Puzzle->ShowPoint).IsEmpty()
                || !Puzzle->GetActionPrompt(*Puzzle->HintPoint).IsEmpty()
                || !Move(*Hero, Puzzle->ShowPoint->GetActorLocation()) || !Puzzle->ShowPoint->IsPawnInReach(*Hero)
                || Puzzle->TryUsePuzzleAction(Puzzle->ShowPoint->SourceId, *Hero, Encounter.GetExpeditionLoot(), Error)
                || !Move(*Hero, Puzzle->HintPoint->GetActorLocation()) || !Puzzle->HintPoint->IsPawnInReach(*Hero)
                || Puzzle->TryUsePuzzleAction(Puzzle->HintPoint->SourceId, *Hero, Encounter.GetExpeditionLoot(), Error)
                || !Move(*Hero, PlateCentre))
            {
                return Verdict(false, TEXT("Show or Hint was exposed during recovery, or cannot stage in-reach denial"));
            }
            Step = EStep::RecoveryEnter;
            NextSeconds = Now + .12;
            return true;
        }
        case EStep::RecoveryEnter:
        {
            if (Now >= RecoveryDeadline || Puzzle->GetPhase() != EPhase::Recovering)
            {
                return Verdict(false, TEXT("recovery ended before staging a grounded entry from bypass"));
            }
            if (!Hero->GetCharacterMovement()->IsMovingOnGround()) { return true; }
            const auto* Plate = Puzzle->Plates.FindByPredicate([this](const auto& Row) { return Row && Row->Symbol == Sequence[0]; });
            if (!Plate) { return Verdict(false, TEXT("missing first plate for recovery entry")); }
            const FVector Offset = PlateCentre - (*Plate)->GetActorLocation();
            Step = EStep::RecoveryHold;
            return Move(*Hero, (*Plate)->GetActorLocation() + Offset.GetSafeNormal2D() * 65.)
                || Verdict(false, TEXT("cannot stage recovery entry onto first correct plate"));
        }
        case EStep::RecoveryHold:
        case EStep::RecoveryDim:
        case EStep::RecoveryReady:
        case EStep::RecoveryExpired:
        {
            if (Now >= RecoveryDeadline || Puzzle->GetEnteredCount() != 0 || Puzzle->GetErrorCount() != CompletedErrors)
            {
                return Verdict(false, TEXT("recovery timed out or the held plate changed input or errors"));
            }
            const bool bOnFirstPlate = Hero->GetCharacterMovement()->IsMovingOnGround()
                && Puzzle->Plates.ContainsByPredicate([this, Hero](const auto& Plate)
                    { return Plate && Plate->Symbol == Sequence[0] && Plate->ContainsHeroAtFloor(*Hero); });
            if (Step == EStep::RecoveryHold)
            {
                if (Puzzle->GetPhase() != EPhase::Recovering)
                {
                    return Verdict(false, TEXT("never observed a grounded entry during recovery"));
                }
                if (bOnFirstPlate) { Step = EStep::RecoveryDim; }
                return true;
            }
            if (!bOnFirstPlate) { return Verdict(false, TEXT("hero left the held plate before retry readiness")); }
            if (Step == EStep::RecoveryDim && CompletedErrors == 1 && Now >= RecoveryObservedSeconds + .85)
            {
                if (Puzzle->GetPhase() != EPhase::Recovering)
                {
                    return Verdict(false, TEXT("recovery ended before its dim interval was observed"));
                }
                return Capture(World, TEXT("02b-Wait.png"), EStep::RecoveryReady);
            }
            if (Puzzle->GetPhase() == EPhase::Recovering) { return true; }
            if (Puzzle->GetPhase() != EPhase::AcceptingInput || Puzzle->IsHintAvailable() != (CompletedErrors == 2))
            {
                return Verdict(false, TEXT("recovery did not resume the same attempt and retain the expected hint unlock"));
            }
            if (Step != EStep::RecoveryExpired)
            {
                Step = EStep::RecoveryExpired;
                NextSeconds = Now + .12;
                return true;
            }
            UE_LOG(LogGeneratedExpeditionProbe, Display, TEXT("MusicalPlates52 cooldown entry and hold ignored errors=%d"), CompletedErrors);
            Step = CompletedErrors == 1 ? EStep::Bypass : EStep::Replay;
            return true;
        }
        case EStep::Replay:
            bReplaying = true;
            return UsePoint(Route, *Hero, *Puzzle->ShowPoint, EStep::Playback);
        case EStep::HintReady:
            if (Puzzle->GetActionPrompt(*Puzzle->HintPoint).IsEmpty() || Puzzle->IsHintRevealed()
                || Puzzle->HintPoint->IsPawnInReach(*Hero))
            {
                return Verdict(false, TEXT("hint must unlock on the instrument, separate from the listening point"));
            }
            return Capture(World, TEXT("03b-HintReady.png"), EStep::Hint);
        case EStep::Hint:
            NextSeconds = Now + .38;
            return UsePoint(Route, *Hero, *Puzzle->HintPoint, EStep::HintFrame);
        case EStep::HintFrame:
            return Puzzle->IsHintRevealed() && Puzzle->GetEnteredCount() == 0
                ? Capture(World, TEXT("04-Hint.png"), EStep::MoveToRightPipes)
                : Verdict(false, TEXT("hint was not pinned on the restarted input row"));
        case EStep::MoveToRightPipes:
            Step = EStep::RightPipesFrame;
            NextSeconds = Now + .35;
            return Move(*Hero, GetPipeView(*Puzzle, 90.)) || Verdict(false, TEXT("cannot frame the right pipes"));
        case EStep::RightPipesFrame:
            return Capture(World, TEXT("04b-PipesRight.png"), EStep::Bypass);
        case EStep::ProgressFrame:
            return Capture(World, TEXT("05-Progress.png"), Mode == TEXT("SaveHinted") ? EStep::Save : EStep::Bypass);
        case EStep::Slide:
            return Now - SolvedSeconds < .16 || Capture(World, TEXT("07-Slide.png"), EStep::Closed);
        case EStep::Closed:
            if (Now - SolvedSeconds < 1.4) { return true; }
            if (!HasSolvedPlates(*Puzzle) || !Puzzle->IsSolved() || Puzzle->IsActorTickEnabled() || Puzzle->GetEnteredCount() != 0
                || Puzzle->RewardCache->IsHidden() || !Puzzle->IsRewardReady() || !Loot.IsPuzzleCacheUnlocked(Puzzle->RewardCache->CacheId)
                || Loot.IsCacheOpened(Puzzle->RewardCache->CacheId))
            {
                return Verdict(false, TEXT("solved closed cache missing"));
            }
            return Capture(World, TEXT("08-Closed.png"), Mode == TEXT("SaveClosed") ? EStep::Save : EStep::Claim);
        case EStep::Claim:
        {
            FText Error;
            if (!Move(*Hero, Puzzle->RewardCache->GetActorLocation() + Puzzle->RewardCache->GetActorForwardVector() * 87.)
                || !Route.TryInteract(*Hero, Error))
            {
                return Verdict(false, FString::Printf(TEXT("cannot claim cache: %s"), *Error.ToString()));
            }
            bClaimed = true;
            if (!Loot.IsCacheOpened(Puzzle->RewardCache->CacheId) || !BagMatches(Loot.GetBagState()) || Route.TryInteract(*Hero, Error))
            {
                return Verdict(false, TEXT("claim delta or duplicate rejection failed"));
            }
            if (!Move(*Hero, PlateCentre))
            {
                return Verdict(false, TEXT("cannot inspect the spent reward from between the plates"));
            }
            NextSeconds = Now + .65;
            Step = EStep::Claimed;
            return true;
        }
        case EStep::Claimed:
            return VerifyMusicalSlots(*Puzzle, Route, TEXT("Claimed")) && HasSolvedPlates(*Puzzle)
                && Puzzle->IsSolved() && !Puzzle->IsActorTickEnabled() && Puzzle->GetEnteredCount() == 0
                ? Capture(World, TEXT("09-Claimed.png"), EStep::Save)
                : Verdict(false, TEXT("claiming altered the solved plates or resumed input"));
        default:
            return Verdict(false, TEXT("unexpected witness stage"));
        }
    }
};
