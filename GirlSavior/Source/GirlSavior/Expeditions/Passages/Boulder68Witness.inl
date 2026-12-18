    int32 BoulderStep = 0;
    double BoulderDeadline = 0.;
    double BoulderHealth = 0.;
    double BoulderPressAt = 0.;
    bool bSawRestoredSlot = false;
    bool bBoulderDashed = false;
    bool bDashActivatedPlate = false;
    bool bBoulderWarningCaptured = false;
    bool bBoulderRollCaptured = false;
    TOptional<FVector> BoulderImpactPosition;
    double BoulderImpactAt = 0.;
    FDelegateHandle BoulderImpactHandle;

    bool CheckBoulder(UWorld& World, AGirlSaviorCampPlayerController& Controller,
        AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route, const FGirlSaviorExpeditionCheckpoint* Restored)
    {
        using namespace GirlSavior::Boulder;
        using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
        auto* Trap = Route.RuntimeRollingBoulder.Get();
        auto* Encounter = Route.GetBoundEncounter();
        auto* Move = Cast<UGirlSaviorCharacterMovementComponent>(Pawn.GetCharacterMovement());
        if (!Trap || !Encounter || !Move) return Finish(false, TEXT("Missing rolling boulder fixture"));
        auto* Vitals = Pawn.GetDamageReceiver();
        const auto State = Trap->Capture();
        const auto Frame = Trap->GetActorTransform();
        const double Height = Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector Feet = Frame.InverseTransformPosition(Pawn.GetActorLocation()) - FVector(0.,0.,Height);
        const double Now = World.GetTimeSeconds();
        FString Goal;
        FParse::Value(FCommandLine::Get(), TEXT("BoulderState="), Goal);
        const auto Fail = [&](const TCHAR* Reason)
        {
            Vitals->OnDamagePresentation.Remove(BoulderImpactHandle);
            UE_LOG(LogPassage60, Error, TEXT("Boulder68 step=%d trial=%d feet=%s remaining=%.3f trigger=%s dashed=%d"),
                BoulderStep, Trap->GetTrialStage(), *Feet.ToString(), State.PhaseRemainingSeconds,
                *Trap->GetTriggerId().ToString(), bBoulderDashed);
            return Finish(false, Reason);
        };
        const auto Next = [&]()
        {
            ++BoulderStep;
            BoulderDeadline = Now + 18.;
            return true;
        };
        const auto WalkTo = [&](double LocalX, double LocalY)
        {
            return MoveAlong(Controller,Pawn.GetActorLocation(),Frame.TransformPosition({LocalX,LocalY,0.}))
                || Fail(TEXT("Boulder walk input failed"));
        };
        const auto Walk = [&](double LocalX, double LocalY)
        {
            if (FVector::Dist2D(Feet, {LocalX,LocalY,0.}) < 18.)
            {
                Move->StopMovementImmediately();
                return Next();
            }
            return WalkTo(LocalX, LocalY);
        };
        const auto Place = [&](double LocalX, double LocalY)
        {
            Move->StopMovementImmediately();
            if (!Pawn.SetActorLocation(Frame.TransformPosition({LocalX,LocalY,Height+2.}), false, nullptr, ETeleportType::TeleportPhysics))
                return false;
            Route.ResetCheckpointArrival(Pawn.GetActorLocation());
            return true;
        };
        const auto GetLiveCheckpoint = [&]() -> const FGirlSaviorExpeditionCheckpoint*
        {
            const auto* Game = World.GetGameInstance();
            const auto* Save = Game ? Game->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
            const auto* Campaign = Save ? Save->GetCommittedCampaignState() : nullptr;
            return Campaign ? Campaign->GetActiveExpeditionCheckpoint() : nullptr;
        };
        const auto HasActiveReward = [&](const FGirlSaviorExpeditionCheckpoint* Point, bool bClaimed)
        {
            return Point && Point->Route.Runtime.SideContent.ContainsByPredicate([&State, bClaimed](const auto& Row)
            {
                return Row.RoomId == State.RoomId && Row.FamilyId == State.FamilyId && Row.Phase == EPhase::Active
                    && Row.PhaseRemainingSeconds > 0. && Row.PhaseRemainingSeconds < Travel
                    && Row.MechanismStateId == TEXT("Rolling.TrialComplete") && Row.bRewardClaimed == bClaimed;
            });
        };
#if WITH_EDITOR
        if (BoulderStep <= 1 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
#endif
        if (Goal == TEXT("Kill")) return CheckBoulderKill(World,Controller,Pawn,Route);
        const bool bPreview = Goal == TEXT("Preview");
        const bool bTrial = !State.RewardCacheId.IsNone();
        const bool bReverseDash = Goal == TEXT("ReverseDash");
        const bool bApproachDash = Goal == TEXT("ApproachDash");
        const bool bPlateDashTrial = Goal == TEXT("PlateDashTrial");
        const bool bRewardCheckpoint = Goal == TEXT("Opened") || Goal == TEXT("Closed");
        const bool bEarlyChest = bRewardCheckpoint || bApproachDash || bPlateDashTrial;
        const double CrossingDirection = bReverseDash ? -1. : 1.;
        const bool bDashTrial = bReverseDash || Goal == TEXT("Dash") || bEarlyChest;
        const bool bHit = Goal == TEXT("Hit") || Goal == TEXT("Active");
        const bool bRolling = State.Phase == EPhase::Active && State.PhaseRemainingSeconds < Travel;
        auto* Cache = bTrial ? Route.FloorTrialReward.Get() : nullptr;

        if (!BoulderStep)
        {
            if ((!Restored || bPreview) && !Place(0., -1110.)) return Fail(TEXT("Could not place hero before plate"));
            BoulderHealth = Vitals->GetHealth();
            UE_LOG(LogPassage60, Display, TEXT("Boulder68 room=%s variant=%s yaw=%.1f goal=%s capFPS=%.0f"),
                *State.RoomId.ToString(), *State.VariantId.ToString(), Frame.Rotator().Yaw, *Goal,
                IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->GetFloat());
            if (!Restored && bHit)
                BoulderImpactHandle = Vitals->OnDamagePresentation.AddLambda([this, Trap](AActor& Hero, const FGirlSaviorDamageResult& Impact)
                {
                    if (Impact.Spec.Causer.Get() != Trap) return;
                    BoulderImpactPosition = Hero.GetActorLocation();
                    BoulderImpactAt = Hero.GetWorld()->GetTimeSeconds();
                });
            return Next();
        }
        if (Now > BoulderDeadline) return Fail(TEXT("Boulder timeout"));
        if (bTrial && (!Cache || (!Trap->IsTrialComplete() && !Cache->IsHidden()))) return Fail(TEXT("Chest visibility"));
        if (Restored && Goal == TEXT("Active"))
        {
            if (Trap->IsAttackInProgress())
            {
                bSawRestoredSlot |= Encounter->HasDangerousAttack();
                Observe(World,TEXT("68ResumedRoll"),true);
                return true;
            }
            return Finish(bSawRestoredSlot && !Encounter->HasDangerousAttack()
                && State.BoulderContacts.Contains(TEXT("Hero")) && State.Phase == EPhase::Resolved,
                TEXT("Boulder restored mid-roll and released in empty room"));
        }
        if (Restored && !bPreview)
        {
            if (!bRewardCheckpoint || !Cache) return Fail(TEXT("Expected a saved trial reward"));
            const bool bClaimed = Goal == TEXT("Opened");
            if (!HasActiveReward(Restored,bClaimed)) return Fail(TEXT("Reward source checkpoint was not saved while rolling"));
            if (Trap->IsAttackInProgress())
            {
                if (!Encounter->HasDangerousAttack()) return Fail(TEXT("Restored rolling reward lacks dangerous interval"));
                bSawRestoredSlot = true;
            }
            if (!Trap->IsTrialComplete() || Cache->IsHidden() || State.bRewardClaimed != bClaimed
                || Encounter->GetExpeditionLoot().IsCacheOpened(Cache->CacheId) != bClaimed
                || Trap->IsTrialRewardAvailable() == bClaimed)
                return Fail(TEXT("Restored chest visibility or claim state mismatch"));
            FGirlSaviorRuntimeCheckpointSideContent StagedReward;
            if (Trap->TryStageRewardClaim(StagedReward) == bClaimed)
                return Fail(TEXT("Restored chest eligibility does not match the saved claim"));
            const auto Saved = Restored->MakeLiveLootSnapshot();
            const auto Live = Encounter->GetExpeditionLoot().CaptureRunLoot();
            if (!FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Saved,&Live,0))
                return Fail(TEXT("Restored chest changed the saved bag"));
            if (Trap->IsAttackInProgress())
            {
                Observe(World,TEXT("68RestoredRollingReward"),true);
                return true;
            }
            if (!bSawRestoredSlot || Encounter->HasDangerousAttack())
                return Fail(TEXT("Did not observe restored slot acquisition and release"));
            if (!Observe(World,TEXT("68Restored"))) return true;
            return Finish(true,TEXT("Active reward restored with exact bag and single claim"));
        }
        if (State.Phase == EPhase::Active && !bRolling && !bBoulderWarningCaptured)
            bBoulderWarningCaptured = Observe(World,TEXT("68Warning"),true);
        if (bRolling && !bBoulderRollCaptured && State.PhaseRemainingSeconds < Travel*.68)
            bBoulderRollCaptured = Observe(World,TEXT("68Roll"),true);

        FText Error;
        switch (BoulderStep)
        {
        case 1:
            if (!Move->IsMovingOnGround() || !Controller.CanUseGameplayInput()) return true;
            if (State.Phase != EPhase::Ready) return Fail(TEXT("Trap fired while hero was staged before plate"));
            if (Restored && FParse::Param(FCommandLine::Get(),TEXT("Boulder68Manual")))
            {
                UE_LOG(LogPassage60,Display,TEXT("Boulder68 manual control"));
                return false;
            }
            if (!Observe(World,TEXT("68Ready"))) return true;
            if (Goal == TEXT("Ready") || bPreview) return Finish(true,TEXT("Pressure plate ready from the approach"));
            if (Goal == TEXT("Bypass") || Goal == TEXT("SideDash"))
            {
                if (Goal == TEXT("SideDash") && !Move->TryStartDash(-Frame.GetUnitAxis(EAxis::X)))
                    return Fail(TEXT("Side dash not started"));
                BoulderStep = 10;
                return true;
            }
            if (Goal == TEXT("Enemy")) { BoulderStep = 20; return true; }
            if (Goal == TEXT("EarlyDash") && !Move->TryStartDash(Frame.GetUnitAxis(EAxis::Y)))
                return Fail(TEXT("Dash over pressure plate was refused"));
            BoulderStep = 2;
            return true;
        case 2:
            if (State.Phase == EPhase::Ready)
            {
                if (Goal == TEXT("EarlyDash"))
                    return Move->IsDashing() || Fail(TEXT("Dash over plate did not activate boulder"));
                if (bPlateDashTrial)
                {
                    if (bBoulderDashed) return Move->IsDashing() || Fail(TEXT("Approach dash did not press the plate"));
                    if (Feet.Y < PlateY - PlateHalfDepth - 45.) return WalkTo(0.,PlateY+245.);
                    if (!Move->TryStartDash(Frame.GetUnitAxis(EAxis::Y))) return Fail(TEXT("Pressure tile trial dash was refused"));
                    bBoulderDashed = true;
                    return true;
                }
                return WalkTo(0., PlateY + 245.);
            }
            if (Trap->GetTriggerId() != TEXT("Hero") || !Encounter->HasDangerousAttack())
                return Fail(TEXT("Hero pressure plate activation was not recorded"));
            BoulderPressAt = Now;
            bDashActivatedPlate = (Goal == TEXT("EarlyDash") || bPlateDashTrial) && Move->IsDashing();
            if ((Goal == TEXT("EarlyDash") || bPlateDashTrial) && !bDashActivatedPlate)
                return Fail(TEXT("Plate did not fire during dash"));
            if (bPlateDashTrial)
                UE_LOG(LogPassage60,Display,TEXT("Boulder68 pressure tile activated during approach dash at feetY=%.1f"), Feet.Y);
            // Put this isolated witness on the far side after activating the real plate.
            if (bReverseDash && !Place(0.,Edge+75.)) return Fail(TEXT("Reverse dash far side staging failed"));
            return Next();
        case 3:
            if (Goal == TEXT("EarlyDash")) return Move->IsDashing() ? true : Next();
            if (bHit)
            {
                if (!BoulderImpactPosition && State.Phase != EPhase::Resolved) return WalkTo(0., 410.);
                if (!BoulderImpactPosition) return Fail(TEXT("Straight walking escaped boulder without taking damage"));
                Move->StopMovementImmediately();
                if (Goal == TEXT("Active"))
                {
                    Pawn.SetActorLocation(Frame.TransformPosition({0,1670,Height+2}),false,nullptr,ETeleportType::TeleportPhysics);
                    BoulderStep = 14;
                    return true;
                }
                return Next();
            }
            if (bDashTrial)
            {
                if (!bTrial || State.Phase == EPhase::Resolved) return Fail(TEXT("No active trial crossing"));
                if (bPlateDashTrial) return Next();
                if (bApproachDash)
                {
                    const double Delay = Now-BoulderPressAt;
                    if (Delay < .33) return WalkTo(0.,410.);
                    if (Delay > .42 || Feet.Y >= -Edge || !Move->TryStartDash(Frame.GetUnitAxis(EAxis::Y)))
                        return Fail(TEXT("Timed approach dash was not started before the channel"));
                    bBoulderDashed = true;
                    UE_LOG(LogPassage60,Display,TEXT("Boulder68 approach dash delay=%.3f feetY=%.1f"), Delay,Feet.Y);
                    Observe(World,TEXT("68ApproachDash"),true);
                    return Next();
                }
                if (bReverseDash && (!bRolling || !Move->IsMovingOnGround())) return true;
                if (CrossingDirection * Feet.Y < -160.) return WalkTo(0., CrossingDirection * 410.);
                if (!bRolling) return Fail(TEXT("Reached dash point before rolling started"));
                if (!Move->TryStartDash(CrossingDirection * Frame.GetUnitAxis(EAxis::Y)))
                    return Fail(TEXT("Channel dash was refused"));
                bBoulderDashed = true;
                Observe(World,TEXT("68Dash"),true);
                return Next();
            }
            return Walk(0., -260.);
        case 4:
            if (bDashTrial)
            {
                if (Move->IsDashing()) return true;
                if (bEarlyChest && Trap->IsTrialComplete() && bBoulderDashed && !State.BoulderContacts.Contains(TEXT("Hero")))
                {
                    Move->StopMovementImmediately();
                    BoulderStep = 7;
                    return true;
                }
                if (CrossingDirection * Feet.Y < Edge + 55. && State.Phase != EPhase::Resolved)
                    return WalkTo(0., CrossingDirection * (Edge + 85.));
                Move->StopMovementImmediately();
                if (!bBoulderDashed || !Trap->IsTrialComplete() || State.BoulderContacts.Contains(TEXT("Hero")))
                    return Fail(TEXT("Live dash crossing did not earn reward"));
                if (bEarlyChest)
                {
                    BoulderStep = 7;
                    return true;
                }
            }
            if (Goal == TEXT("Miss"))
            {
                if (!bRolling && State.Phase == EPhase::Resolved)
                    return Fail(TEXT("Late dash did not cross while boulder was still rolling"));
                if (!bRolling || X(State.PhaseRemainingSeconds) < Radius + 80.) return true;
                if (!bBoulderDashed)
                {
                    if (Feet.Y < -160.) return WalkTo(0., 410.);
                    if (!Move->TryStartDash(Frame.GetUnitAxis(EAxis::Y))) return Fail(TEXT("Late channel dash was refused"));
                    bBoulderDashed = true;
                    Observe(World,TEXT("68LateDash"),true);
                }
                if (Move->IsDashing()) return true;
                if (Feet.Y < Edge + 45.) return WalkTo(0., Edge + 75.);
                Move->StopMovementImmediately();
            }
            return Next();
        case 5:
        {
            if (Trap->IsAttackInProgress() || !Observe(World,TEXT("68Stop"))) return true;
            const double Push = BoulderImpactPosition ? FVector::Dist2D(*BoulderImpactPosition, Pawn.GetActorLocation()) : 0.;
            const double Health = Vitals->GetHealth();
            UE_LOG(LogPassage60, Display, TEXT("Boulder68 contacts=%d hero=%d hp=%.1f->%.1f push=%.1f pushSampleDelay=%.2f trigger=%s"),
                State.BoulderContacts.Num(),State.BoulderContacts.Contains(TEXT("Hero")),BoulderHealth,Health,Push,
                BoulderImpactPosition ? Now - BoulderImpactAt : 0., *Trap->GetTriggerId().ToString());
            if (Encounter->HasDangerousAttack() || State.BoulderContacts.Contains(TEXT("Hero")) != (Goal == TEXT("Hit")))
                return Fail(TEXT("Boulder contact or dangerous interval mismatch"));
            if (Goal == TEXT("Hit") && (State.BoulderContacts.Num() != 1 || !FMath::IsNearlyEqual(BoulderHealth - Health,50.,.05)
                || !BoulderImpactPosition || !FMath::IsNearlyEqual(Push,300.,10.) || Now - BoulderImpactAt > 5.))
                return Fail(TEXT("Straight crossing did not apply one 50 HP impact with three metre knockback"));
            Vitals->OnDamagePresentation.Remove(BoulderImpactHandle);
            if (Goal == TEXT("Miss"))
                return Finish(bTrial && bBoulderDashed && !Trap->IsTrialComplete() && Cache->IsHidden() && !Trap->IsTrialRewardAvailable(),
                    TEXT("Dashing behind a moving boulder earns nothing"));
            if (Goal == TEXT("Detail")) { BoulderStep = 30; return true; }
            if (Goal == TEXT("Dash") || bReverseDash)
                return Finish(Trap->IsTrialComplete() && Trap->IsTrialRewardAvailable() && FMath::IsNearlyEqual(Health,BoulderHealth),
                    TEXT("Dash crossing before boulder earned the intact chest"));
            return Finish(Goal != TEXT("EarlyDash") || bDashActivatedPlate,TEXT("Boulder stopped and released"));
        }
        case 7:
            if (!bRolling || !Encounter->HasDangerousAttack() || !Cache || Cache->IsHidden()
                || !Trap->IsTrialRewardAvailable() || Encounter->GetExpeditionLoot().IsCacheOpened(Cache->CacheId))
                return Fail(TEXT("Chest was not visible and available while boulder was rolling"));
            if (!Observe(World,TEXT("68ClosedEarly"),true)) return true;
            UE_LOG(LogPassage60,Display,TEXT("Boulder68 rolling closed reward remaining=%.3f"),State.PhaseRemainingSeconds);
            if (!bRewardCheckpoint)
                return Finish(FMath::IsNearlyEqual(Vitals->GetHealth(),BoulderHealth),TEXT("Approach dash earned closed chest during roll"));
            if (Goal == TEXT("Closed"))
                return HasActiveReward(GetLiveCheckpoint(),false)
                    ? Finish(true,TEXT("Closed reward available and checkpoint verified while rolling")) : true;
            return Next();
        case 8:
            if (!bRolling || !Cache || Cache->IsHidden() || !Trap->IsTrialRewardAvailable())
                return Fail(TEXT("Boulder stopped or chest became unavailable before claim"));
            if (!Cache->IsPawnInReach(Pawn))
                return MoveAlong(Controller,Pawn.GetActorLocation(),Cache->InteractionVolume->GetComponentLocation())
                    || Fail(TEXT("Could not walk directly to early reward"));
            Move->StopMovementImmediately();
            if (!Route.TryInteract(Pawn,Error)) return Fail(TEXT("Boulder claim failed"));
            return Next();
        case 9:
        {
            if (!bRolling || !Encounter->HasDangerousAttack() || !State.bRewardClaimed
                || !Encounter->GetExpeditionLoot().IsCacheOpened(State.RewardCacheId) || Trap->IsTrialRewardAvailable()
                || !HasActiveReward(GetLiveCheckpoint(),true))
                return Fail(TEXT("Open reward did not commit exactly once during the rolling interval"));
            FGirlSaviorRunLootSnapshot Duplicate;
            if (Route.TryStageFloorTrialReward(Pawn,*Cache,Duplicate,Error)) return Fail(TEXT("Rolling chest permits a duplicate claim"));
            if (!Observe(World,TEXT("68ClaimEarly"),true)) return true;
            UE_LOG(LogPassage60,Display,TEXT("Boulder68 rolling claimed reward remaining=%.3f"),State.PhaseRemainingSeconds);
            return Finish(true,TEXT("Reward claimed once and checkpoint verified while rolling"));
        }
        case 10:
        {
            const bool bDashingSide = Goal == TEXT("SideDash");
            const double Side = bDashingSide ? -1. : 1.;
            if (Feet.Y >= ArmEndY || Feet.Y < ArmStartY) return Fail(TEXT("Runner left the side arm test line"));
            if (State.Phase == EPhase::Ready && Feet.X*Side > PlateHalfWidth)
                return Fail(TEXT("Silent bypass across side plates"));
            if (Feet.X*Side < PlateHalfWidth+12.)
            {
                if (bDashingSide) return Move->IsDashing() || Fail(TEXT("Side dash hit a blocker"));
                return WalkTo(PlateHalfWidth+150.,-1110.);
            }
            UE_LOG(LogPassage60,Display,TEXT("Boulder68 arm X=%.1f Y=%.1f trigger=%s"),Feet.X,Feet.Y,*Trap->GetTriggerId().ToString());
            return Finish(Trap->GetTriggerId() == TEXT("Hero") && Trap->IsAttackInProgress(),
                TEXT("Side plates trigger without blocking movement"));
        }
        case 14:
        {
            if (!Observe(World,TEXT("68Active"),true)) return true;
            const auto* Checkpoint = GetLiveCheckpoint();
            if (Checkpoint && Checkpoint->Route.Runtime.SideContent.ContainsByPredicate([&State](const auto& Row)
                { return Row.RoomId == State.RoomId && Row.Phase == EPhase::Active && Row.BoulderContacts.Contains(TEXT("Hero")); }))
            {
                Vitals->OnDamagePresentation.Remove(BoulderImpactHandle);
                return Finish(true,TEXT("First entry saved moving boulder with hero contact"));
            }
            if (!Trap->IsAttackInProgress()) return Fail(TEXT("Next room entry did not publish active boulder checkpoint"));
            return WalkTo(0., 1870.);
        }
        case 20:
            if (State.Phase != EPhase::Ready) return Fail(TEXT("Plate fired before enemy-only staging"));
            for (TActorIterator<AGirlSaviorEnemyCharacter> It(&World); It; ++It)
            {
                if (It->Encounter != Encounter || !It->Definition || It->Definition->Role != EGirlSaviorEnemyRole::Pursuer
                    || !It->GetDamageReceiver()->IsAlive() || !It->GetActorEnableCollision() || Route.IsRequiredEnemy(**It)
                    || FVector::Dist2D(It->GetActorLocation(),Frame.GetLocation()) >= 1180.) continue;
                It->GetCharacterMovement()->StopMovementImmediately();
                const double EnemyHeight = It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
                if (!It->SetActorLocation(Frame.TransformPosition({0.,PlateY+205.,EnemyHeight+2.}),
                    false,nullptr,ETeleportType::TeleportPhysics)) return Fail(TEXT("Could not stage Pursuer off switch"));
                return Next();
            }
            return true;
        case 21:
            if (State.Phase == EPhase::Ready) return true;
            if (Trap->GetTriggerId().IsNone() || Trap->GetTriggerId() == TEXT("Hero")
                || FVector::Dist2D(Feet,{0.,-1110.,0.}) > 70.)
                return Fail(TEXT("Enemy-only plate activation did not preserve trigger identity"));
            if (Trap->IsAttackInProgress() || !Observe(World,TEXT("68EnemyPlate"))) return true;
            UE_LOG(LogPassage60, Display, TEXT("Boulder68 enemy trigger=%s"),*Trap->GetTriggerId().ToString());
            return Finish(!Encounter->HasDangerousAttack(),TEXT("Pursuer crossed plate while hero remained outside"));
        case 30: return Walk(StartX+225., -325.);
        case 31:
            if (!Observe(World,TEXT("68DetailGrate"))) return true;
            return Next();
        case 32: return Walk(EndX-200., -325.);
        case 33:
            if (!Observe(World,TEXT("68DetailReceiver"))) return true;
            return Finish(true,TEXT("Boulder grate and receiver detail after stop"));
        default: return Fail(TEXT("Invalid boulder witness step"));
        }
    }
