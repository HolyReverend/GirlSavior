    // Isolated passage fixture. Stage once at the room, then use the real movement action.
    int32 FloorStep = 0;
    double FloorDeadline = 0;
    int32 RimSamples = 0;
    bool CheckFloor(UWorld& World, AGirlSaviorCampPlayerController& Controller,
        AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route)
    {
        auto* Floor = Route.RuntimeFloor.Get();
        if (!Floor) { return Finish(false, TEXT("seed has no floor")); }
        const auto State = Floor->Capture();
        const auto Frame = Floor->GetActorTransform();
        const double Height = Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector Feet = Frame.InverseTransformPosition(Pawn.GetActorLocation()) - FVector(0, 0, Height);
        const bool bTrial = !State.RewardCacheId.IsNone();
        const bool bMixed = State.VariantId == TEXT("Runtime.BetrayingFloor.III.Trial");
        const auto* Encounter = Route.GetBoundEncounter();
        if (FloorStep && World.GetTimeSeconds() > FloorDeadline)
        {
            UE_LOG(LogPassage60, Error, TEXT("Floor64 stalled stage=%d feet=%s"), FloorStep, *Feet.ToString());
            return Finish(false, TEXT("floor movement timeout"));
        }
        const auto Next = [&]()
        {
            FloorDeadline = World.GetTimeSeconds() + 10;
            UE_LOG(LogPassage60, Display, TEXT("Floor64 stage=%d feet=%s remaining=%.3f"), FloorStep, *Feet.ToString(), State.PhaseRemainingSeconds);
            ++FloorStep;
            return true;
        };
        const auto WalkTo = [&](FVector Target)
        {
            if (FVector::Dist2D(Target, Feet) < 20) { return Next(); }
            return MoveAlong(Controller, Pawn.GetActorLocation(), Frame.TransformPosition(Target))
                || Finish(false, TEXT("floor movement input unavailable"));
        };
        auto* Reward = Route.FloorTrialReward.Get();
        if (bTrial && (!Reward || Reward->IsHidden()
            || !Reward->GetActorTransform().Equals(Floor->GetRewardChestTransform(), .1)))
            return Finish(false, TEXT("pit chest missing or displaced"));
        if (State.Phase != EGirlSaviorRuntimeCheckpointSideContentPhase::Resolved && Floor->IsTrialRewardAvailable())
            return Finish(false, TEXT("premature chest access"));
        FText Error;
        switch (FloorStep)
        {
        case 0:
            UE_LOG(LogPassage60, Display, TEXT("Floor64 room=%s variant=%s yaw=%.0f"), *State.RoomId.ToString(),
                *State.VariantId.ToString(), Frame.Rotator().Yaw);
            Pawn.GetCharacterMovement()->StopMovementImmediately();
            if (!Pawn.SetActorLocation(Frame.TransformPosition({-330,0,Height+2}), false, nullptr, ETeleportType::TeleportPhysics))
                return Finish(false, TEXT("floor staging"));
            Route.ResetCheckpointArrival(Pawn.GetActorLocation());
            return Next();
        case 1:
            if (!Observe(World, TEXT("64Intact"))) return true;
            return Next();
        case 2: return WalkTo({-75,0,0});
        case 3:
            if (!Observe(World, TEXT("64Warning"))) return true;
            if (State.Phase != EGirlSaviorRuntimeCheckpointSideContentPhase::Active)
                return Finish(false, TEXT("missed warning"));
            if (bMixed && Encounter->GetLiveEnemyCount() < 3)
                return Finish(false, TEXT("lost pursuing group during warning"));
            return Next();
        case 4:
            if (Feet.Z > -80 || !Pawn.GetCharacterMovement()->IsMovingOnGround()) return true;
            if (!Observe(World,TEXT("64Pit"))) return true;
            return Next();
        case 5:
            if (!bTrial) { FloorStep = 8; return true; }
            if (!Floor->IsTrialRewardAvailable()) return Finish(false, TEXT("pit chest locked after impact"));
            if (!Reward->IsPawnInReach(Pawn)) return MoveAlong(Controller,Pawn.GetActorLocation(),
                Reward->InteractionVolume->GetComponentLocation());
            if (!Route.TryInteract(Pawn,Error))
            {
                UE_LOG(LogPassage60,Error,TEXT("Floor64 claim %s"),*Error.ToString());
                return Finish(false,TEXT("pit claim failed"));
            }
            return Next();
        case 6:
            if (!Observe(World,TEXT("64Claim"))) return true;
            if (!State.bRewardClaimed || Floor->IsTrialRewardAvailable() || Feet.Z > -80)
                return Finish(false,TEXT("expected one verified claim inside pit"));
            return Next();
        case 7: return WalkTo({0,150,0});
        case 8:
            if (World.WorldType != EWorldType::PIE && RimSamples < 5 && Feet.Y > 190 + 50*RimSamples
                && RequestCapture(FString::Printf(TEXT("64Rim%d"), RimSamples))) { ++RimSamples; }
            return WalkTo({0,515,0});
        case 9:
            if (!Observe(World,TEXT("64Ascent"))) return true;
            if (bMixed)
            {
                UE_LOG(LogPassage60, Display, TEXT("Floor64 ramp pursuers=%d"), Encounter->GetLiveEnemyCount());
                if (Encounter->GetLiveEnemyCount() < 3) return Finish(false, TEXT("lost pursuit on ramp"));
                return Finish(true, TEXT("mixed floor with live pursuit"));
            }
            return Next();
        case 10: return WalkTo({320,515,0});
        case 11:
            if (!Observe(World,TEXT("64Terrace"))) return true;
            if (!bTrial) return Finish(true,TEXT("unmarked floor and ramp"));
            return Next();
        default:
            return Finish(State.bRewardClaimed && !Floor->IsTrialRewardAvailable(),TEXT("floor trial claim"));
        }
    }
