    int32 SlipStep = 0;
    int32 WaterFrame = 0;
    double WaterStart = 0.;
    bool bCapturedDeniedDash = false;
    double SlipDeadline = 0.0;
    double SlipLastShot = 0.0;
    double SlipWetPeak = 0.0;
    double SlipReleaseX = 0.0;
    int32 SlipWetShots = 0;
    int32 DashShots = 0;
    double DashStartedAt = 0.;
    bool bCheckedLanding = false;
    bool bSlipPursuer = false;

    bool CheckSlip(UWorld& World, AGirlSaviorCampPlayerController& Controller,
        AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route, const FGirlSaviorExpeditionCheckpoint* Restored)
    {
        auto* Trap = Route.RuntimeSlipperyFloor.Get();
        auto* Encounter = Route.GetBoundEncounter();
        if (!Trap || !Encounter) { return Finish(false, TEXT("seed has no slippery floor")); }

        auto* Move = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn.GetCharacterMovement());
        auto* Fire = Pawn.GetFireComponent();
        const auto State = Trap->Capture();
        const auto Frame = Trap->GetActorTransform();
        const double Height = Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector Feet = Frame.InverseTransformPosition(Pawn.GetActorLocation()) - FVector(0, 0, Height);
        const int32 Tier = Trap->GetTrialTier();
        const double EdgeX = GirlSavior::Slip::HalfSize(Tier).X;
        const double BypassY = -GirlSavior::Slip::HalfSize(Tier).Y - 103.;
        const double Approach = EdgeX + 190.;
        const bool bTrial = !State.RewardCacheId.IsNone();
        auto* Reward = bTrial ? Route.FloorTrialReward.Get() : nullptr;
        const bool bWet = Trap->IsSlipperyAt(Pawn);
        const double Speed = Pawn.GetVelocity().Size2D();
        const float WalkSpeed = Move->GetExpeditionWalkSpeed();
        const double Now = World.GetTimeSeconds();
        FString Goal;
        FParse::Value(FCommandLine::Get(), TEXT("Slip66State="), Goal);
        const auto Fail = [&](const TCHAR* Reason)
        {
            Fire->SetFireButtonDown(false);
            UE_LOG(LogPassage60, Error, TEXT("Slip66 step=%d tier=%d trial=%d feet=%s speed=%.1f wet=%d"),
                SlipStep, Tier, Trap->GetTrialStage(), *Feet.ToString(), Speed, bWet);
            return Finish(false, Reason);
        };
        if (SlipStep && Now > SlipDeadline) { return Fail(TEXT("slippery floor movement timeout")); }
        if (bTrial && (!Reward || (!Trap->IsTrialComplete() && (!Reward->IsHidden() || Trap->IsTrialRewardAvailable()))))
            return Fail(TEXT("premature slippery floor reward"));
        const auto JumpTo = [&](int32 Step)
        {
            SlipStep = Step;
            SlipDeadline = Now + 14.0;
            return true;
        };
        const auto Next = [&]() { return JumpTo(SlipStep + 1); };
        const auto Place = [&](double X, double Y, int32 Step)
        {
            Move->StopMovementImmediately();
            if (!Pawn.SetActorLocation(Frame.TransformPosition({X, Y, Height + 2}), false, nullptr, ETeleportType::TeleportPhysics))
                return Fail(TEXT("slippery floor staging"));
            Route.ResetCheckpointArrival(Pawn.GetActorLocation());
            return JumpTo(Step);
        };
        const auto Walk = [&](double X, double Y)
        {
            if (FVector::Dist2D(Feet, {X, Y, 0}) < 20.0) { return Next(); }
            return MoveAlong(Controller, Pawn.GetActorLocation(), Frame.TransformPosition({X, Y, 0}))
                || Fail(TEXT("slippery floor movement input"));
        };
        const auto CaptureMotion = [&](const FString& Name)
        {
            if (Captured.Contains(Name)) return;
            if (World.WorldType == EWorldType::PIE) { Observe(World, Name, true); }
            else { RequestCapture(Name); }
        };
#if WITH_EDITOR
        if (!SlipStep && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
#endif
        if (!SlipStep)
        {
            UE_LOG(LogPassage60, Display, TEXT("Slip66 room=%s variant=%s yaw=%.1f goal=%s capFPS=%.0f"),
                *State.RoomId.ToString(), *State.VariantId.ToString(), Frame.Rotator().Yaw, *Goal,
                IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->GetFloat());
            if (Goal == TEXT("Detail"))
            {
                auto* Camera = CastChecked<AGirlSaviorPlayerCameraManager>(Controller.PlayerCameraManager);
                Camera->BeginPuzzleDemonstration(*Trap,Pawn,Frame.TransformPosition({EdgeX-100,-100,0}));
                Camera->SetFOV(Camera->GetFOVAngle()*.48f);
                return Place(EdgeX-220,-75,1);
            }
            if (Goal == TEXT("Motion"))
            {
                FApp::SetFixedDeltaTime(1./30.);
                FApp::SetUseFixedTimeStep(true);
                return Place(-Approach,0,1);
            }
            if (Goal == TEXT("Dash")) { return Place(-EdgeX-140, 0, 40); }
            return Place(Restored && Goal != TEXT("Ready") && Goal != TEXT("Preview") ? 615 : -Approach, 0, 1);
        }
        if (Goal == TEXT("Motion"))
        {
            if (SlipStep == 1)
            {
                if (!Observe(World,TEXT("66Approach"))) return true;
                WaterStart = Now;
                return Next();
            }
            if (WaterFrame < 225 && RequestCapture(FString::Printf(TEXT("Water%04d"),WaterFrame))) ++WaterFrame;
            const double Elapsed = Now-WaterStart;
            if (Elapsed >= 2.95 && !bCapturedDeniedDash)
            {
                if (!bWet || Move->TryStartDash(Frame.GetUnitAxis(EAxis::X)) || Move->GetDashCooldownRemaining()>0)
                    return Fail(TEXT("water clip did not reach wet refusal"));
                bCapturedDeniedDash = true;
            }
            const double Along = Elapsed < .35 ? 0. : Elapsed < 1.93 ? 1. : Elapsed < 3.6 ? 0. :
                Elapsed < 4.55 ? -1. : Feet.X < Approach ? 1. : 0.;
            if (Along != 0. && !MoveAlong(Controller,Pawn.GetActorLocation(),
                Pawn.GetActorLocation()+Frame.GetUnitAxis(EAxis::X)*Along*150.))
                return Fail(TEXT("water clip movement unavailable"));
            if (WaterFrame < 225 || FScreenshotRequest::IsScreenshotRequested()) return true;
            UE_LOG(LogPassage60,Display,TEXT("Slip66 motion frames=%d seconds=%.3f x=%.1f"),WaterFrame,Elapsed,Feet.X);
            return Finish(bCapturedDeniedDash && !bWet && Feet.X >= EdgeX,TEXT("water motion and recovery"));
        }
        if (Goal == TEXT("Detail"))
        {
            if (SlipStep == 1)
            {
                if (!Observe(World,TEXT("66DetailA"))) return true;
                return Place(EdgeX+45,-100,2);
            }
            if (!Observe(World,TEXT("66DetailB"))) return true;
            return Finish(true,TEXT("two torch detail views"));
        }
        if (Goal == TEXT("Preview"))
        {
            if (!Move->IsMovingOnGround() || !Controller.CanUseGameplayInput()) return true;
            if (FParse::Param(FCommandLine::Get(),TEXT("Slip66Manual")))
            {
                UE_LOG(LogPassage60,Display,TEXT("Slip66 manual control tier=%d"),Tier);
                return false;
            }
            if (!Observe(World, TEXT("66Preview"))) return true;
            return Finish(Trap->GetTrialStage() == 0 && !bWet && (!Reward || Reward->IsHidden())
                && FVector::Dist2D(Feet,{-Approach,0,0}) < 20, TEXT("slippery floor preview"));
        }
        if (Restored)
        {
            if (!Observe(World, TEXT("66Restored"))) return true;
            const auto Saved = Restored->MakeLiveLootSnapshot();
            const auto Live = Encounter->GetExpeditionLoot().CaptureRunLoot();
            const bool bOpened = Goal == TEXT("Opened");
            const bool bCompleted = Goal != TEXT("Ready");
            FGirlSaviorRuntimeCheckpointSideContent Claim;
            return Finish(Reward && Trap->GetTrialStage() == (bCompleted ? 3 : 0)
                && Reward->IsHidden() != bCompleted && Trap->TryStageRewardClaim(Claim) == (bCompleted && !bOpened)
                && State.bRewardClaimed == bOpened && Encounter->GetExpeditionLoot().IsCacheOpened(State.RewardCacheId) == bOpened
                && FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Saved, &Live, 0),
                TEXT("slippery floor Continue state and exact bag"));
        }
        if (SlipStep >= 40)
        {
            if (Fire->GetNextShotGameTime() > SlipLastShot)
            {
                ++DashShots;
                SlipLastShot = Fire->GetNextShotGameTime();
            }
            switch (SlipStep)
            {
            case 40: case 43: case 46: case 49: case 52:
                if (!Move->IsMovingOnGround() || Move->GetDashCooldownRemaining() > 0) return true;
                if (SlipStep == 40)
                {
                    FVector2D Aim;
                    if (!Controller.ProjectWorldLocationToScreen(Pawn.GetActorLocation()+Frame.GetUnitAxis(EAxis::X)*230,Aim))
                        return Fail(TEXT("dash aim projection"));
                    Controller.SetMouseLocation(FMath::RoundToInt(Aim.X),FMath::RoundToInt(Aim.Y));
                    SlipLastShot = Fire->GetNextShotGameTime();
                    Fire->SetFireButtonDown(true);
                }
                bCheckedLanding = false;
                DashStartedAt = Now;
                return Move->TryStartDash(Frame.GetUnitAxis(EAxis::X)) ? Next() : Fail(TEXT("slippery floor dash rejected"));
            case 41: case 44: case 47: case 50: case 53:
                if (Move->IsDashing())
                {
                    if ((SlipStep == 44 || SlipStep == 50) && !MoveAlong(Controller,Pawn.GetActorLocation(),
                        Pawn.GetActorLocation()+Frame.GetUnitAxis(EAxis::X)*150.))
                        return Fail(TEXT("held dash input unavailable"));
                    if (SlipStep >= 50 && Now - DashStartedAt >= .08)
                    {
                        Move->CancelDash();
                        if (Move->IsDashProtected() || !Move->Velocity.IsNearlyZero())
                            return Fail(TEXT("cancel left dash momentum or protection"));
                    }
                    return true;
                }
                if (!Move->IsMovingOnGround()) return true;
                if (bWet != (SlipStep == 41 || SlipStep == 50) || Speed > WalkSpeed + 1.0
                    || (SlipStep == 41 && !FMath::IsNearlyEqual(Feet.X, 160.-EdgeX, 25.0))
                    || (SlipStep == 47 && (Feet.X < 80 || Feet.X >= 245)))
                    return Fail(TEXT("unexpected dash landing, travel or residual speed"));
                if (!bCheckedLanding)
                {
                    if ((SlipStep == 44 || SlipStep == 50) && Speed < .01 && Now - DashStartedAt < .32)
                    {
                        return MoveAlong(Controller,Pawn.GetActorLocation(),Pawn.GetActorLocation()+Frame.GetUnitAxis(EAxis::X)*150.);
                    }
                    if ((SlipStep == 44 || SlipStep == 50) && Speed < .01) return Fail(TEXT("no resumed walking input"));
                    UE_LOG(LogPassage60,Display,TEXT("Slip66 landing=%d x=%.1f speed=%.1f wet=%d shots=%d"),
                        SlipStep,Feet.X,Speed,bWet,DashShots);
                    bCheckedLanding = true;
                }
                if (!Observe(World, FString::Printf(TEXT("66Dash%d"), SlipStep))) return true;
                return Next();
            case 42:
                if (Move->GetDashCooldownRemaining() > 0) return true;
                if (!bWet || Move->TryStartDash(Frame.GetUnitAxis(EAxis::X)) || Move->IsDashProtected()
                    || Move->IsDashing() || Move->GetDashCooldownRemaining()>0)
                    return Fail(TEXT("wet dash admission or cooldown"));
                UE_LOG(LogPassage60,Display,TEXT("Slip66 wet dash denied without cooldown"));
                DashStartedAt = Now;
                return JumpTo(55);
            case 55:
                if (Now - DashStartedAt >= .12) CaptureMotion(TEXT("66Denied"));
                if (Now - DashStartedAt < .55 || FScreenshotRequest::IsScreenshotRequested()) return true;
                return Place(EdgeX+60,0,43);
            case 45: return Tier == 2 ? Place(0, GirlSavior::Slip::ColumnCenter().Y, 46) : Place(-EdgeX-55,0,49);
            case 48: return Place(-EdgeX-55,0,49);
            case 51: return Place(EdgeX+30,0,52);
            default:
                Fire->SetFireButtonDown(false);
                return Finish(World.WorldType == EWorldType::PIE || DashShots >= 5,
                    TEXT("dry dash starts, wet refusal, interrupted landings and held fire"));
            }
        }
        if (bWet)
        {
            SlipWetPeak = FMath::Max(SlipWetPeak, Speed);
            if (!FMath::IsNearlyEqual(Move->GetMaxSpeed(), WalkSpeed, .1f))
                return Fail(TEXT("slippery floor changed walk speed cap"));
            if (SlipStep >= 5 && SlipStep <= 12) return Fail(TEXT("dry bypass touched slippery floor"));
        }
        if (Tier == 3)
        {
            for (auto* Enemy : Encounter->GetLivingEnemies())
            {
                if (!Enemy || !Trap->IsSlipperyAt(*Enemy)) continue;
                const auto* EnemyMove = Enemy->GetCharacterMovement();
                if (!FMath::IsNearlyEqual(EnemyMove->GetMaxSpeed(), EnemyMove->MaxWalkSpeed, .2f))
                    return Fail(TEXT("slippery floor changed pursuer speed cap"));
                bSlipPursuer = true;
                CaptureMotion(TEXT("66Pursuit"));
            }
        }
        if (SlipStep >= 14 && SlipStep <= 17)
        {
            const double Deadline = Fire->GetNextShotGameTime();
            if (bWet && Deadline > SlipLastShot) { ++SlipWetShots; }
            SlipLastShot = Deadline;
        }
        FText Error;
        switch (SlipStep)
        {
        case 1:
            if (!Observe(World, TEXT("66Entry"))) return true;
            return JumpTo(Tier == 3 ? 30 : 2);
        case 2:
            if (Feet.X >= -330.) return Next();
            return MoveAlong(Controller,Pawn.GetActorLocation(),Frame.TransformPosition({0,0,0}));

        case 3:
            if (Speed > 2.) return true;
            if (!Observe(World, TEXT("66Contact"))) return true;
            if (!bWet || (bTrial && Trap->GetTrialStage() != 1)) return Fail(TEXT("slippery floor entry missed"));
            if (Goal == TEXT("Ready")) return Finish(bTrial, TEXT("incomplete trial"));
            return Next();
        case 4: return Walk(-Approach, 0);
        case 5:
            if (Trap->GetTrialStage()) return Fail(TEXT("retreat did not reset trial"));
            return Walk(-Approach, BypassY);
        case 6: return Walk(Approach, BypassY);
        case 7: return Walk(Approach, 0);
        case 8:
            if (Trap->GetTrialStage()) return Fail(TEXT("dry bypass counted"));
            if (!Observe(World, TEXT("66DryExit"))) return true;
            return Next();
        case 9: return Walk(Approach, BypassY);
        case 10: return Walk(-Approach, BypassY);
        case 11: return Walk(-Approach, 0);
        case 12:
        {
            if (Speed > 2.0) return true;
            FVector2D Aim;
            if (!Controller.ProjectWorldLocationToScreen(Pawn.GetActorLocation() + Frame.GetUnitAxis(EAxis::X) * 230, Aim))
                return Fail(TEXT("slippery floor aim projection"));
            Controller.SetMouseLocation(FMath::RoundToInt(Aim.X), FMath::RoundToInt(Aim.Y));
            SlipLastShot = Fire->GetNextShotGameTime();
            Fire->SetFireButtonDown(true);
            return JumpTo(14);
        }
        case 14:
            if (bWet && Feet.X >= -210.) CaptureMotion(TEXT("66Motion"));
            if (Feet.X >= EdgeX - GirlSavior::Slip::MarkInsetCm)
            {
                if (!bWet || Speed < WalkSpeed * .85 || (bTrial && Trap->GetTrialStage() != 2))
                    return Fail(TEXT("did not reach braking mark at speed"));
                SlipReleaseX = Feet.X;
                CaptureMotion(TEXT("66Mark"));
                return Next();
            }
            return MoveAlong(Controller, Pawn.GetActorLocation(), Frame.TransformPosition({Approach, 0, 0}))
                || Fail(TEXT("slippery floor crossing input"));
        case 15:
            if (Speed > 2.0)
            {
                if (Speed < WalkSpeed*.75) CaptureMotion(TEXT("66Brake"));
                return true;
            }
            if (!Captured.Contains(TEXT("66Stopped")) && LastView != TEXT("66Stopped"))
                UE_LOG(LogPassage60,Display,TEXT("Slip66 release=%.1f stop=%.1f clearance=%.1f"),
                SlipReleaseX,Feet.X,EdgeX-Feet.X-Pawn.GetCapsuleComponent()->GetScaledCapsuleRadius());
            if (!bWet || Feet.X <= SlipReleaseX + 20.0 || Feet.X + Pawn.GetCapsuleComponent()->GetScaledCapsuleRadius() >= EdgeX)
                return Fail(TEXT("braking mark did not leave clearance"));
            if (!Observe(World, TEXT("66Stopped"))) return true;
            return Next();
        case 16: return Walk(Approach, 0);
        case 17:
            Fire->SetFireButtonDown(false);
            UE_LOG(LogPassage60, Display, TEXT("Slip66 peak=%.1f cap=%.1f wetShots=%d"), SlipWetPeak, WalkSpeed, SlipWetShots);
            if (bWet || SlipWetPeak < WalkSpeed * .85 || (bTrial && !Trap->IsTrialComplete()))
                return Fail(TEXT("slippery floor crossing did not finish"));
            if (World.WorldType != EWorldType::PIE && SlipWetShots < 2)
                return Fail(TEXT("held fire while crossing"));
            return Next();
        case 18:
            if (!Observe(World, TEXT("66Exit"))) return true;
            if (!bTrial) return Finish(true, TEXT("slippery floor crossing and dry bypass"));
            if (!Trap->IsTrialRewardAvailable() || Reward->IsHidden()) return true;
            if (Goal == TEXT("Closed")) return Finish(true, TEXT("slippery floor closed reward"));
            return Next();
        case 19:
            if (!Reward->IsPawnInReach(Pawn))
                return MoveAlong(Controller, Pawn.GetActorLocation(), Reward->InteractionVolume->GetComponentLocation())
                    || Fail(TEXT("slippery floor reward approach"));
            if (!Route.TryInteract(Pawn, Error)) return Fail(TEXT("slippery floor reward interaction"));
            return Next();
        case 20:
        {
            if (!Observe(World, TEXT("66Claim"))) return true;
            FGirlSaviorRunLootSnapshot Claim;
            return Finish(State.bRewardClaimed && Encounter->GetExpeditionLoot().IsCacheOpened(State.RewardCacheId)
                && !Route.TryStageFloorTrialReward(Pawn, *Reward, Claim, Error), TEXT("slippery floor single verified claim"));
        }
        case 30:
            if (Feet.X >= -65.) return Next();
            return MoveAlong(Controller,Pawn.GetActorLocation(),Frame.TransformPosition({Approach,0,0}));
        case 31:
            if (!bSlipPursuer) return true;
            if (Speed > 120.) CaptureMotion(TEXT("66Wake"));
            if (!Observe(World, TEXT("66Motion"))) return true;
            return Next();
        case 32: return Walk(Approach, 0);
        case 33:
            if (!Observe(World, TEXT("66Exit"))) return true;
            return Finish(bSlipPursuer && !bWet && SlipWetPeak >= WalkSpeed * .85, TEXT("live pursuer and dry exit"));
        default: return Fail(TEXT("invalid slippery floor witness step"));
        }
    }
