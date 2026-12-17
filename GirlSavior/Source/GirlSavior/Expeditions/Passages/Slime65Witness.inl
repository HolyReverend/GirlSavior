    int32 SlimeStep = 0;
    int32 LiquidFrame = 0;
    double SlimeDeadline = 0;
    double SlimeStart = 0;
    double DrySeconds = 0;
    double WetPeak = 0;
    double DryPeak = 0;
    double LastShotDeadline = 0;
    int32 WetShots = 0;
    bool bSawWetPursuer = false;
    bool bSawHeroPressure = false;

    bool CheckSlime(UWorld& World, AGirlSaviorCampPlayerController& Controller,
        AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route, const FGirlSaviorExpeditionCheckpoint* Restored)
    {
        auto* Slime = Route.RuntimeSlime.Get();
        if (!Slime) { return Finish(false, TEXT("seed has no slime")); }
        auto* Move = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn.GetCharacterMovement());
        const auto State = Slime->Capture();
        const auto Frame = Slime->GetActorTransform();
        const double Height = Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector Feet = Frame.InverseTransformPosition(Pawn.GetActorLocation()) - FVector(0,0,Height);
        const bool bTrial = !State.RewardCacheId.IsNone();
        const int32 Tier = Slime->GetTrialTier();
        const auto* Liquid = Slime->FindComponentByClass<UGirlSaviorSlimeVisuals>();
        if (!Liquid) return Finish(false, TEXT("missing slime liquid component"));
        bSawHeroPressure |= Liquid->HasSurfacePressure(&Pawn);
        auto* Reward = bTrial ? Route.FloorTrialReward.Get() : nullptr;
        auto* Encounter = Route.GetBoundEncounter();
        FString Goal;
        FParse::Value(FCommandLine::Get(), TEXT("Slime65State="), Goal);
        const double Now = World.GetTimeSeconds();
        if (SlimeStep && Now > SlimeDeadline)
        {
            UE_LOG(LogPassage60, Error, TEXT("Slime65 stalled stage=%d trial=%d feet=%s"), SlimeStep, Slime->GetTrialStage(), *Feet.ToString());
            return Finish(false, TEXT("slime movement timeout"));
        }
        const auto Next = [&]()
        {
            SlimeDeadline = Now + 12;
            UE_LOG(LogPassage60, Display, TEXT("Slime65 stage=%d trial=%d feet=%s speed=%.1f cap=%.1f"),
                SlimeStep, Slime->GetTrialStage(), *Feet.ToString(), Pawn.GetVelocity().Size2D(), Move->GetMaxSpeed());
            ++SlimeStep;
            return true;
        };
        const auto Place = [&](double X, double Y)
        {
            Move->StopMovementImmediately();
            if (!Pawn.SetActorLocation(Frame.TransformPosition({X,Y,Height+2}), false, nullptr, ETeleportType::TeleportPhysics))
                return Finish(false, TEXT("slime staging"));
            Route.ResetCheckpointArrival(Pawn.GetActorLocation());
            return Next();
        };
        const auto Walk = [&](double X, double Y)
        {
            if (FVector::Dist2D({X,Y,0}, Feet) < 17) { return Next(); }
            return MoveAlong(Controller,Pawn.GetActorLocation(),Frame.TransformPosition({X,Y,0}))
                || Finish(false, TEXT("slime movement input unavailable"));
        };
        if (bTrial && (!Reward || (!Slime->IsTrialComplete() && (!Reward->IsHidden() || Slime->IsTrialRewardAvailable()))))
            return Finish(false, TEXT("premature slime cache"));
        if (!SlimeStep)
        {
            UE_LOG(LogPassage60,Display,TEXT("Slime65 room=%s variant=%s yaw=%.1f goal=%s capFPS=%.0f"),
                *State.RoomId.ToString(),*State.VariantId.ToString(),Frame.Rotator().Yaw,*Goal,
                IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->GetFloat());
            if (Goal == TEXT("Dash")) { SlimeStep = 40; return Place(-535,0); }
            if (Goal == TEXT("Motion"))
            {
                FApp::SetFixedDeltaTime(1./30.);
                FApp::SetUseFixedTimeStep(true);
                return Place(-620,0);
            }
            if (Restored && Goal != TEXT("Preview"))
            {
                return Place(470,Tier==2 ? -240 : -65);
            }
            return Place(-620,0);
        }
        if (Goal == TEXT("Motion"))
        {
            if (SlimeStep == 1)
            {
                if (!Observe(World,TEXT("65Approach"))) return true;
                SlimeStart = Now;
                return Next();
            }
            if (LiquidFrame < 180 && RequestCapture(FString::Printf(TEXT("Fluid%04d"),LiquidFrame))) { ++LiquidFrame; }
            if (SlimeStep == 2) return Walk(-105,0);
            if (SlimeStep == 3)
            {
                if (Now - SlimeStart < 3.) return true;
                return Next();
            }
            if (SlimeStep == 4) return Walk(445,0);
            if (LiquidFrame < 180 || FScreenshotRequest::IsScreenshotRequested()) return true;
            UE_LOG(LogPassage60,Display,TEXT("Slime65 motion frames=%d seconds=%.3f"), LiquidFrame, Now-SlimeStart);
            return Finish(bSawHeroPressure && Feet.X>375 && !Slime->IsStickyAt(Pawn)
                && !Liquid->HasSurfacePressure(&Pawn), TEXT("liquid contact sequence"));
        }
        if (Goal == TEXT("Preview"))
        {
            if (!Move->IsMovingOnGround() || !Controller.CanUseGameplayInput()) return true;
            if (!FParse::Param(FCommandLine::Get(),TEXT("Slime65Manual")))
            {
                if (!Observe(World,TEXT("65Preview"))) return true;
                return Finish(Slime->GetTrialStage()==0 && !Slime->IsStickyAt(Pawn)
                    && FVector::Dist2D(Feet,{-620,0,0}) < 20 && (!Reward || Reward->IsHidden()),
                    TEXT("slime preview grounded input ready"));
            }
            UE_LOG(LogPassage60,Display,TEXT("Slime65 manual control tier=%d"),Tier);
            return false;
        }
        if (Restored)
        {
            if (!Observe(World,TEXT("65Restored"))) return true;
            const auto Saved = Restored->MakeLiveLootSnapshot();
            const auto Live = Encounter->GetExpeditionLoot().CaptureRunLoot();
            const bool bOpen = Goal == TEXT("Opened");
            const bool bFinished = Goal != TEXT("Ready");
            FGirlSaviorRuntimeCheckpointSideContent Candidate;
            return Finish(Reward && Slime->IsTrialComplete() == bFinished && Reward->IsHidden() != bFinished
                && Slime->TryStageRewardClaim(Candidate) == (bFinished && !bOpen)
                && State.bRewardClaimed == bOpen && Encounter->GetExpeditionLoot().IsCacheOpened(State.RewardCacheId) == bOpen
                && FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Saved,&Live,0),
                TEXT("slime Continue pose availability and exact bag"));
        }
        if (SlimeStep >= 41)
        {
            const FVector Along = Frame.GetUnitAxis(EAxis::X);
            switch (SlimeStep)
            {
            case 41: case 44: case 47:
                if (!Move->IsMovingOnGround() || Move->GetDashCooldownRemaining() > 0) return true;
                if (!Move->TryStartDash(Along)) return Finish(false,TEXT("slime dash rejected"));
                return Next();
            case 42: case 45: case 48:
                if (Move->IsDashing()) return true;
                if (!Move->IsMovingOnGround() || Slime->IsStickyAt(Pawn) != (SlimeStep != 45)
                    || (SlimeStep == 48 && !FMath::IsNearlyEqual(Feet.X,220.,2.)))
                    return Finish(false,TEXT("unexpected slime dash landing"));
                if (!Observe(World,FString::Printf(TEXT("65Dash%d"),SlimeStep))) return true;
                return Next();
            case 43: return Place(Tier == 2 ? 40 : -150,Tier == 2 ? -600 : -560);
            case 46:
                if (Tier != 2) return Finish(true,TEXT("dash inside and beyond"));
                return Place(0,365);
            default: return Finish(true,TEXT("dash inside beyond and pillar stop"));
            }
        }
        const bool bWet = Slime->IsStickyAt(Pawn);
        if (bWet)
        {
            WetPeak = FMath::Max(WetPeak, Pawn.GetVelocity().Size2D());
            if (!FMath::IsNearlyEqual(Move->GetMaxSpeed(),Move->GetExpeditionWalkSpeed()*.65f,.1f))
                return Finish(false,TEXT("wrong slime cap"));
            if (SlimeStep >= 6 && SlimeStep <= 15) return Finish(false,TEXT("wet bypass"));
        }
        else { DryPeak = FMath::Max(DryPeak,Pawn.GetVelocity().Size2D()); }
        if (SlimeStep == 17)
        {
            const double Deadline = Pawn.GetFireComponent()->GetNextShotGameTime();
            if (bWet && Deadline > LastShotDeadline) { ++WetShots; }
            LastShotDeadline = Deadline;
        }
        if (Tier == 3)
        {
            for (auto* Enemy : Encounter->GetLivingEnemies())
            {
                if (!Enemy || !Slime->IsStickyAt(*Enemy)) continue;
                auto* EnemyMove = Enemy->GetCharacterMovement();
                if (!FMath::IsNearlyEqual(EnemyMove->GetMaxSpeed(),EnemyMove->MaxWalkSpeed*.65f,.2f))
                    return Finish(false,TEXT("pursuer cap mismatch"));
                if (!bSawWetPursuer && Liquid->HasSurfacePressure(Enemy))
                {
                    UE_LOG(LogPassage60,Display,TEXT("Slime65 pursuing cap=%.2f dry=%.2f pressure=1"),EnemyMove->GetMaxSpeed(),EnemyMove->MaxWalkSpeed);
                    bSawWetPursuer = true;
                    RequestCapture(TEXT("65Pursuit"));
                }
            }
        }
        FText Error;
        switch (SlimeStep)
        {
        case 1:
            if (!Observe(World,TEXT("65Approach"))) return true;
            if (Tier == 3) { SlimeStep = 30; return true; }
            return Next();
        case 2: return Walk(-170,0);
        case 3:
            if (!Observe(World,TEXT("65Contact"))) return true;
            if (!bWet || !bSawHeroPressure || (bTrial && Slime->GetTrialStage()!=1)) return Finish(false,TEXT("missed entry"));
            if (Goal == TEXT("Ready")) return Finish(bTrial,TEXT("unfinished crossing"));
            return Next();
        case 4: return Walk(-620,0);
        case 5:
            if (!Observe(World,TEXT("65Retreat"))) return true;
            if (Slime->GetTrialStage() || bWet) return Finish(false,TEXT("retreat did not reset"));
            SlimeStart = Now;
            return Next();
        case 6: return Walk(-460,-515);
        case 7: return Walk(130,-790);
        case 8: return Walk(510,-595);
        case 9: return Walk(620,0);
        case 10:
            DrySeconds = Now - SlimeStart;
            if (Slime->GetTrialStage()) return Finish(false,TEXT("bypass counted"));
            return Next();
        case 11:
            if (!Observe(World,TEXT("65DryExit"))) return true;
            return Next();
        case 12: return Walk(510,-595);
        case 13: return Walk(130,-790);
        case 14: return Walk(-460,-515);
        case 15: return Walk(-620,0);
        case 16:
        {
            if (Pawn.GetVelocity().Size2D() > 2) return true;
            SlimeStart = Now;
            FVector2D Aim;
            if (!Controller.ProjectWorldLocationToScreen(Pawn.GetActorLocation()+Frame.GetUnitAxis(EAxis::X)*230.,Aim))
                return Finish(false,TEXT("slime aim projection"));
            Controller.SetMouseLocation(FMath::RoundToInt(Aim.X), FMath::RoundToInt(Aim.Y));
            LastShotDeadline = Pawn.GetFireComponent()->GetNextShotGameTime();
            Pawn.GetFireComponent()->SetFireButtonDown(true);
            return Next();
        }
        case 17:
            if (Feet.X > 35 && Feet.X < 140 && World.WorldType != EWorldType::PIE) RequestCapture(TEXT("65Middle"));
            return Walk(620,0);
        case 18:
            Pawn.GetFireComponent()->SetFireButtonDown(false);
            UE_LOG(LogPassage60,Display,TEXT("Slime65 travel wet=%.3f dry=%.3f peakWet=%.2f peakDry=%.2f shotDeadlines=%d"),
                Now-SlimeStart,DrySeconds,WetPeak,DryPeak,WetShots);
            if (Now-SlimeStart >= DrySeconds || bWet || WetPeak < 310 || WetPeak > 326 || DryPeak < 480 || (bTrial && !Slime->IsTrialComplete()))
                return Finish(false,TEXT("crossing timing or finish"));
            if (World.WorldType != EWorldType::PIE && WetShots < 2) return Finish(false,TEXT("held fire while crossing"));
            return Next();
        case 19:
            if (!Observe(World,TEXT("65Finish"))) return true;
            if (!bTrial) return Finish(true,TEXT("slime shortcut and bypass"));
            if (!Slime->IsTrialRewardAvailable() || Reward->IsHidden()) return Finish(false,TEXT("missing chest"));
            if (Goal == TEXT("Closed")) return Finish(true,TEXT("slime closed chest"));
            return Next();
        case 20:
            if (!Reward->IsPawnInReach(Pawn)) return MoveAlong(Controller,Pawn.GetActorLocation(),Reward->InteractionVolume->GetComponentLocation());
            if (!Route.TryInteract(Pawn,Error))
            {
                UE_LOG(LogPassage60,Error,TEXT("Slime65 interaction %s"),*Error.ToString());
                return Finish(false,TEXT("claim failed"));
            }
            return Next();
        case 21:
            if (!Observe(World,TEXT("65Claim"))) return true;
            return Finish(State.bRewardClaimed && !Slime->IsTrialRewardAvailable(),TEXT("slime verified claim"));
        case 30: return Walk(205,0);
        case 31:
            if (!bSawWetPursuer) return true;
            if (!Observe(World,TEXT("65MixedExit"))) return true;
            return Next();
        case 32: return Walk(410,0);
        case 33:
            if (!bSawWetPursuer) return true;
            if (!Observe(World,TEXT("65MixedPursuit"))) return true;
            return Finish(bSawHeroPressure && !bWet && WetPeak>305,TEXT("pursuer contact and dry escape"));
        default: return Finish(false,TEXT("invalid slime check"));
        }
    }
