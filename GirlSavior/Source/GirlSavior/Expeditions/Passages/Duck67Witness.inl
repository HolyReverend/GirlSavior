    int32 DuckStep = 0;
    double DuckDeadline = 0.;
    double DuckShotDeadline = 0.;
    double DuckActivatedAt = 0.;
    double DuckRecoveredAt = 0.;
    double DuckDryTime = 0.;

    bool CheckDuck(UWorld& World, AGirlSaviorCampPlayerController& Controller,
        AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route, const FGirlSaviorExpeditionCheckpoint* Restored)
    {
        auto* Trap = Route.RuntimeDuckCurse.Get();
        auto* Encounter = Route.GetBoundEncounter();
        if (!Trap || !Encounter) return Finish(false, TEXT("seed has no Duck Curse"));
        auto* Move = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn.GetCharacterMovement());
        auto* Fire = Pawn.GetFireComponent();
        const auto State = Trap->Capture();
        const auto Frame = Trap->GetActorTransform();
        const double Height = Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector Feet = Frame.InverseTransformPosition(Pawn.GetActorLocation()) - FVector(0., 0., Height);
        const double Now = World.GetTimeSeconds();
        const bool bCursed = Pawn.IsDuckCurseActive();
        const bool bTrial = !State.RewardCacheId.IsNone();
        auto* Reward = bTrial ? Route.FloorTrialReward.Get() : nullptr;
        FString Goal;
        FParse::Value(FCommandLine::Get(), TEXT("DuckState="), Goal);
        const auto Fail = [&](const TCHAR* Reason)
        {
            Fire->SetFireButtonDown(false);
            UE_LOG(LogPassage60, Error, TEXT("Duck67 step=%d trial=%d feet=%s remaining=%.3f"),
                DuckStep, Trap->GetTrialStage(), *Feet.ToString(), State.PhaseRemainingSeconds);
            return Finish(false, Reason);
        };
        const auto Next = [&]()
        {
            ++DuckStep;
            DuckDeadline = Now + 14.;
            return true;
        };
        const auto Walk = [&](double X, double Y)
        {
            if (FVector::Dist2D(Feet, {X, Y, 0.}) < 16.) return Next();
            return MoveAlong(Controller, Pawn.GetActorLocation(), Frame.TransformPosition({X, Y, 0.}))
                || Fail(TEXT("Duck Curse walk input failed"));
        };
        const auto MotionCapture = [&](const FString& Name)
        {
            if (World.WorldType == EWorldType::PIE) { Observe(World, Name, true); }
            else { RequestCapture(Name); }
        };
#if WITH_EDITOR
        if (DuckStep <= 1 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
#endif
        if (!DuckStep)
        {
            constexpr double X = -640.;
            Move->StopMovementImmediately();
            if ((!Restored || Goal == TEXT("Preview")) && !Pawn.SetActorLocation(Frame.TransformPosition({X, 0., Height + 2.}), false, nullptr, ETeleportType::TeleportPhysics))
                return Fail(TEXT("Duck Curse staging failed"));
            Route.ResetCheckpointArrival(Pawn.GetActorLocation());
            UE_LOG(LogPassage60, Display, TEXT("Duck67 room=%s variant=%s yaw=%.1f goal=%s capFPS=%.0f"),
                *State.RoomId.ToString(), *State.VariantId.ToString(), Frame.Rotator().Yaw, *Goal,
                IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->GetFloat());
            return Next();
        }
        if (DuckStep == 12 || DuckStep == 14 || (Restored && DuckStep == 1))
        {
            const auto* Definition = Fire->GetConfiguredWeaponDefinition();
            bool bFoundWeapon = false;
            for (const USceneComponent* Child : Pawn.GetRootComponent()->GetAttachChildren())
            {
                const auto* Mesh = Cast<UStaticMeshComponent>(Child);
                if (!Mesh || !Definition || Mesh->GetStaticMesh() != Definition->Presentation.HeldMesh.Get()
                    || !Mesh->GetOwner()->IsA<AGirlSaviorCombatFeedbackPresenter>()) continue;
                if (Mesh->IsVisible() == bCursed) return Fail(TEXT("Held weapon visibility disagrees with form"));
                bFoundWeapon = true;
            }
            if (!bFoundWeapon) return Fail(TEXT("Missing mounted weapon"));
        }
        if (Now > DuckDeadline) return Fail(TEXT("Duck Curse step timed out"));
        if (bTrial && (!Reward || (!Trap->IsTrialComplete() && (!Reward->IsHidden() || Trap->IsTrialRewardAvailable()))))
            return Fail(TEXT("Duck Curse chest became available before completion"));

        if (Goal == TEXT("Timing"))
        {
            const auto Place = [&](double X, double Z)
            {
                Move->StopMovementImmediately();
                Pawn.SetActorLocation(Frame.TransformPosition({X,0.,Height+Z}), false, nullptr, ETeleportType::TeleportPhysics);
                Route.ResetCheckpointArrival(Pawn.GetActorLocation());
                return Next();
            };
            if (DuckStep >= 3 && DuckStep <= 7 && bCursed) return Fail(TEXT("Dry path touched seal"));
            switch (DuckStep)
            {
            case 1: return Place(-380,2);
            case 2:
                if (!Move->IsMovingOnGround()) return true;
                DuckActivatedAt = Now;
                return Next();
            case 3: return Walk(-395,-150);
            case 4: return Walk(-220,-235);
            case 5: return Walk(115,-220);
            case 6: return Walk(375,0);
            case 7:
                DuckDryTime = Now-DuckActivatedAt;
                return Place(-380,2);
            case 8:
                if (!Move->IsMovingOnGround()) return true;
                DuckActivatedAt = Now;
                return Next();
            case 9: return Walk(375,0);
            case 10:
                UE_LOG(LogPassage60, Display, TEXT("Duck67 timing dry=%.3f short=%.3f remaining=%.3f"),
                    DuckDryTime, Now-DuckActivatedAt, State.PhaseRemainingSeconds);
                if (!bCursed || Now-DuckActivatedAt >= DuckDryTime) return Fail(TEXT("Shortcut failed"));
                return Next();
            case 11:
                if (bCursed) return true;
                Move->SetMovementMode(MOVE_Falling);
                return Place(-220,180);
            case 12:
                if (!Move->IsMovingOnGround()) return !bCursed || Fail(TEXT("Activated in flight"));
                if (!bCursed) return true;
                if (!Observe(World,TEXT("67Landing"))) return true;
                return Next();
            case 13:
                if (bCursed) return true;
                return Place(-450,2);
            case 14:
                if (!Move->IsMovingOnGround()) return true;
                return Move->TryStartDash(Frame.GetUnitAxis(EAxis::X)) ? Next() : Fail(TEXT("No dash"));
            case 15:
                if (!bCursed) return true;
                if (!Move->IsDashing() || Move->GetDashCooldownRemaining() <= 0.) return Fail(TEXT("Dash interrupted"));
                MotionCapture(TEXT("67Dash"));
                return Next();
            case 16:
                if (Move->IsDashing()) return true;
                if (!bCursed || Move->GetDashCooldownRemaining() <= 0.) return Fail(TEXT("Dash cooldown lost"));
                return Next();
            case 17:
                if (Feet.X > -1180. && !bCursed) return Fail(TEXT("Curse ended before reaching the doorway"));
                return Walk(-1260,0);
            case 18:
                return Finish(!bCursed && State.PhaseRemainingSeconds == 0.,
                    TEXT("Timed paths, landing, ground dash and room exit"));
            }
        }
        if (Goal == TEXT("Preview"))
        {
            if (!Move->IsMovingOnGround() || !Controller.CanUseGameplayInput()) return true;
            if (Restored && FParse::Param(FCommandLine::Get(), TEXT("Duck67Manual")))
            {
                UE_LOG(LogPassage60, Display, TEXT("Duck67 manual control"));
                return false;
            }
            if (!Observe(World, TEXT("67Approach"))) return true;
            return Finish(!bCursed && Trap->GetTrialStage() == 0, TEXT("Duck Curse preview"));
        }
        if (Restored)
        {
            if (!Observe(World, TEXT("67Restored"), Goal == TEXT("Active"))) return true;
            const auto Saved = Restored->MakeLiveLootSnapshot();
            const auto Live = Encounter->GetExpeditionLoot().CaptureRunLoot();
            const bool bOpened = Goal == TEXT("Opened");
            const bool bCompleted = Goal != TEXT("Ready");
            FGirlSaviorRuntimeCheckpointSideContent Claim;
            return Finish(Reward && (bCursed == (Goal == TEXT("Active"))) && Trap->IsTrialComplete() == bCompleted
                && Reward->IsHidden() != bCompleted && Trap->TryStageRewardClaim(Claim) == (bCompleted && !bOpened)
                && State.bRewardClaimed == bOpened && Encounter->GetExpeditionLoot().IsCacheOpened(State.RewardCacheId) == bOpened
                && FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&Saved, &Live, 0),
                TEXT("Duck Curse Continue state and exact bag"));
        }

        if (DuckStep >= 2 && DuckStep <= 8 && (bCursed || Trap->GetTrialStage() != 0))
            return Fail(TEXT("Dry route triggered the seal or counted for the trial"));
        FText Error;
        switch (DuckStep)
        {
        case 1:
            if (!Move->IsMovingOnGround() || !Observe(World, TEXT("67Approach"))) return true;
            return Next();
        case 2: return Walk(-500., -315.);
        case 3: return Walk(435., -315.);
        case 4: return Walk(435., 0.);
        case 5:
            if (!Observe(World, TEXT("67DryExit"))) return true;
            return Next();
        case 6: return Walk(435., -315.);
        case 7: return Walk(-640., -315.);
        case 8: return Walk(-640., 0.);
        case 9:
        {
            if (Goal == TEXT("Ready")) return Finish(bTrial, TEXT("Two-way bypass leaves the trial ready"));
            FVector2D Aim;
            if (!Controller.ProjectWorldLocationToScreen(Pawn.GetActorLocation() + Frame.GetUnitAxis(EAxis::X) * 230., Aim))
                return Fail(TEXT("Duck Curse aim projection"));
            Controller.SetMouseLocation(FMath::RoundToInt(Aim.X), FMath::RoundToInt(Aim.Y));
            DuckShotDeadline = Fire->GetNextShotGameTime();
            Fire->SetFireButtonDown(true);
            return Next();
        }
        case 10:
            if (World.WorldType != EWorldType::PIE && Fire->GetNextShotGameTime() <= DuckShotDeadline) return true;
            return Next();
        case 11:
            if (!bCursed)
                return MoveAlong(Controller, Pawn.GetActorLocation(), Frame.TransformPosition({-220., 0., 0.}))
                    || Fail(TEXT("Seal crossing input failed"));
            if (!FMath::IsNearlyEqual(Move->GetMaxSpeed(), 1.25f * Move->GetExpeditionWalkSpeed(), .1f))
                return Fail(TEXT("Duck Curse walking cap"));
            DuckActivatedAt = Now;
            DuckShotDeadline = Fire->GetNextShotGameTime();
            return Next();
        case 12:
            if (!bCursed || Fire->GetNextShotGameTime() != DuckShotDeadline)
                return Fail(TEXT("Duck Curse did not suppress held fire"));
            if (Now - DuckActivatedAt >= .075) MotionCapture(TEXT("67DuckPoof"));
            if (Now - DuckActivatedAt >= .23) MotionCapture(TEXT("67DuckDrift"));
            if (Now - DuckActivatedAt < .48 || !Observe(World, TEXT("67Transformed"), true)) return true;
            return Next();
        case 13:
            if (bCursed)
            {
                if (Fire->GetNextShotGameTime() != DuckShotDeadline) return Fail(TEXT("Shot during Duck Curse"));
                return true;
            }
            DuckRecoveredAt = Now;
            if (!FMath::IsNearlyEqual(DuckRecoveredAt - DuckActivatedAt, 2.5, .15))
                return Fail(TEXT("Duck Curse duration"));
            return Next();
        case 14:
            if (bCursed || Fire->GetNextShotGameTime() != DuckShotDeadline)
                return Fail(TEXT("Held shooting resumed or seal reset beneath hero"));
            if (Now - DuckRecoveredAt >= .075) MotionCapture(TEXT("67HeroPoof"));
            if (Now - DuckRecoveredAt >= .23) MotionCapture(TEXT("67HeroDrift"));
            if (Now - DuckRecoveredAt < .46 || !Observe(World, TEXT("67Recovery"), true)) return true;
            Fire->SetFireButtonDown(false);
            Fire->SetFireButtonDown(true);
            return Next();
        case 15:
            if (World.WorldType != EWorldType::PIE && Fire->GetNextShotGameTime() <= DuckShotDeadline) return true;
            Fire->SetFireButtonDown(false);
            return Next();
        case 16:
            // Retry from outside so the denied attempt can be captured without disturbing the held-fire proof.
            return Walk(-640., 0.);
        case 17:
            if (!bCursed)
                return MoveAlong(Controller, Pawn.GetActorLocation(), Frame.TransformPosition({-220., 0., 0.}))
                    || Fail(TEXT("Seal retry input failed"));
            Fire->SetFireButtonDown(true);
            Fire->SetFireButtonDown(false);
            DuckActivatedAt = Now;
            return Next();
        case 18:
            if (Now - DuckActivatedAt < .15) return true;
            MotionCapture(TEXT("67Blocked"));
            return Next();
        case 19:
            if (bCursed && Goal != TEXT("Active")) return true;
            return Walk(435., 0.);
        case 20:
            if (!bTrial) return Finish(true, TEXT("Duck Curse and dry bypass"));
            if (!Trap->IsTrialComplete()) return Fail(TEXT("Seal crossing did not complete trial"));
            if (!Trap->IsTrialRewardAvailable() || Reward->IsHidden()) return true;
            if (!Observe(World, TEXT("67Closed"))) return true;
            if (Goal == TEXT("Active")) return Finish(bCursed, TEXT("Active checkpoint"));
            if (Goal == TEXT("Closed")) return Finish(true, TEXT("Duck Curse closed reward"));
            return Next();
        case 21:
            if (!Reward->IsPawnInReach(Pawn))
                return MoveAlong(Controller, Pawn.GetActorLocation(), Reward->InteractionVolume->GetComponentLocation())
                    || Fail(TEXT("Duck Curse chest approach"));
            if (!Route.TryInteract(Pawn, Error)) return Fail(TEXT("Duck Curse chest interaction"));
            return Next();
        case 22:
        {
            if (!Observe(World, TEXT("67Claim"))) return true;
            FGirlSaviorRunLootSnapshot Claim;
            return Finish(State.bRewardClaimed && Encounter->GetExpeditionLoot().IsCacheOpened(State.RewardCacheId)
                && !Route.TryStageFloorTrialReward(Pawn, *Reward, Claim, Error), TEXT("Duck Curse reward delivered once"));
        }
        default: return Fail(TEXT("Invalid Duck Curse witness step"));
        }
    }
