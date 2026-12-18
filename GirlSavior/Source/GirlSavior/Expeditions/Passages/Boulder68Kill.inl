    int32 BoulderKillStep = 0;
    double BoulderKillDeadline = 0.;
    TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> BoulderKillTargets;
    FGirlSaviorRunLootSnapshot BoulderKillExpectedLoot;
    int64 BoulderKillExpectedXp = 0;
    int64 BoulderKillXp = 0;
    int32 BoulderKillXpEvents = 0;
    int32 BoulderKillCredits = 0;
    int32 BoulderKillLootEvents = 0;
    bool bBoulderKillReceiptsValid = true;
    FDelegateHandle BoulderKillXpHandle;
    FDelegateHandle BoulderKillCreditHandle;
    FDelegateHandle BoulderKillLootHandle;

    bool CheckBoulderKill(UWorld& World, AGirlSaviorCampPlayerController& Controller,
        AGirlSaviorCharacter& Pawn, AGirlSaviorExpeditionRoute& Route)
    {
        using namespace GirlSavior::Boulder;
        using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
        auto* Trap = Route.RuntimeRollingBoulder.Get();
        auto* Encounter = Route.GetBoundEncounter();
        if (!Trap || !Encounter) return Finish(false, TEXT("Missing boulder kill fixture"));
        auto& Loot = Encounter->GetExpeditionLoot();
        const auto State = Trap->Capture();
        const auto Frame = Trap->GetActorTransform();
        const double Now = World.GetTimeSeconds();
        const auto FinishKill = [&](bool bPass, const TCHAR* Reason)
        {
            Encounter->OnExperienceAwarded.Remove(BoulderKillXpHandle);
            Encounter->OnEnemyKillCredited.Remove(BoulderKillCreditHandle);
            Loot.OnLootCommitted.Remove(BoulderKillLootHandle);
            UE_LOG(LogPassage60, Display, TEXT("Boulder68 kill step=%d contacts=%d credits=%d XP=%lld xpEvents=%d lootEvents=%d"),
                BoulderKillStep, State.BoulderContacts.Num(), BoulderKillCredits, BoulderKillXp, BoulderKillXpEvents,
                BoulderKillLootEvents);
            return Finish(bPass, Reason);
        };
        if (BoulderKillStep == 0)
        {
            if (State.VariantId != TEXT("Runtime.RollingBoulder.II"))
                return FinishKill(false, TEXT("Kill witness requires tier II"));
            const double Height = Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            Pawn.GetCharacterMovement()->StopMovementImmediately();
            if (!Pawn.SetActorLocation(Frame.TransformPosition({0,-1110,Height+2}), false, nullptr, ETeleportType::TeleportPhysics))
                return FinishKill(false, TEXT("Kill witness could not stage outside pressure plate"));
            Route.ResetCheckpointArrival(Pawn.GetActorLocation());
            BoulderKillDeadline = Now + 18.;
            BoulderKillStep = 1;
            UE_LOG(LogPassage60, Display, TEXT("Boulder68 room=%s variant=%s yaw=%.1f goal=Kill capFPS=%.0f"),
                *State.RoomId.ToString(), *State.VariantId.ToString(), Frame.Rotator().Yaw,
                IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->GetFloat());
            return true;
        }
        if (Now > BoulderKillDeadline) return FinishKill(false, TEXT("Kill witness timed out"));
        if (BoulderKillStep == 1)
        {
            if (State.Phase != EPhase::Ready) return FinishKill(false,TEXT("Plate activated before staging wounded targets"));
            if (!Pawn.GetCharacterMovement()->IsMovingOnGround() || !Controller.CanUseGameplayInput()) return true;
            BoulderKillTargets.Reset();
            for (TActorIterator<AGirlSaviorEnemyCharacter> It(&World); It; ++It)
            {
                if (It->Encounter == Encounter && It->Definition && It->Definition->Role == EGirlSaviorEnemyRole::Pursuer
                    && It->GetDamageReceiver()->IsAlive() && It->GetActorEnableCollision() && !Route.IsRequiredEnemy(**It)
                    && FVector::Dist2D(It->GetActorLocation(), Frame.GetLocation()) < 1120.)
                    BoulderKillTargets.Add(*It);
            }
            if (BoulderKillTargets.Num() != 2) return true;

            const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
                TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
            auto Before = Loot.CaptureRunLoot();
            FGirlSaviorExpeditionSpec Spec;
            FText Error;
            if (!Camp || !Camp->ProgressionRules || !Camp->ResolveExpedition(Before.MissionId, Spec, Error)
                || !Spec.CombatLootProfile)
                return FinishKill(false, TEXT("Missing authored kill reward rules"));
            const auto& Profile = *Spec.CombatLootProfile;
            const auto Role = EGirlSaviorEnemyRole::Pursuer;
            const int32 Cadence = Profile.CountingMode == EGirlSaviorCombatLootCountingMode::PerRole
                ? Profile.KillsPerAwardByRole.FindRef(Role) : Profile.TotalKillsPerAward;
            auto& ExpectedRoom = Before.CombatByRoom.FindOrAdd(State.RoomId);
            if (Cadence != 2 || Profile.OrdinaryUnitsPerRoom < 1 || ExpectedRoom.CreditedOrdinaryKills != 0
                || ExpectedRoom.OrdinaryUnitsAwarded != 0 || !ExpectedRoom.KillsByRole.IsEmpty()
                || Profile.OrdinaryMaterialId.IsNone())
                return FinishKill(false, TEXT("Fixture requires a fresh room with one award per two Pursuers"));
            ExpectedRoom.CreditedOrdinaryKills = 2;
            ExpectedRoom.KillsByRole.Add(Role, 2);
            ExpectedRoom.OrdinaryUnitsAwarded = 1;
            ++Before.Bag.MaterialCounts.FindOrAdd(Profile.OrdinaryMaterialId);
            BoulderKillExpectedLoot = MoveTemp(Before);
            const FName RewardId = Profile.OrdinaryMaterialId;
            const int64 XpPerEnemy = Camp->ProgressionRules->ExperienceRules.ExperiencePerEnemy;
            BoulderKillExpectedXp = 2 * XpPerEnemy;

            // Hold the real finite-wave members at separate points on the sweep for a repeatable credit check.
            for (int32 Index = 0; Index < BoulderKillTargets.Num(); ++Index)
            {
                auto* Target = BoulderKillTargets[Index].Get();
                Target->StopForEncounter();
                const double Height = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
                if (!Target->SetActorLocation(Frame.TransformPosition({Index ? 230. : -230.,0,Height+2}),
                    false, nullptr, ETeleportType::TeleportPhysics))
                    return FinishKill(false, TEXT("Could not stage registered Pursuer"));
                auto* Receiver = Target->GetDamageReceiver();
                const double UnresistedPortion = 1. - Receiver->GetPhysicalResistance();
                if (UnresistedPortion <= 0. || Receiver->GetHealth() <= 12.)
                    return FinishKill(false, TEXT("Pursuer cannot be wounded by the fixture"));
                FGirlSaviorDamageSpec Wound;
                Wound.SourceFaction = EGirlSaviorFaction::Neutral;
                Wound.SourceId = TEXT("QA.Boulder68.Wound");
                Wound.Physical = float((Receiver->GetHealth() - 12. + Receiver->GetBarrier()) / UnresistedPortion);
                const auto WoundResult = Receiver->ResolveDamage(Wound);
                if (WoundResult.Outcome != EGirlSaviorDamageOutcome::Applied
                    || !Receiver->IsAlive() || Receiver->GetHealth() > 13. || Receiver->GetBarrier() > UE_SMALL_NUMBER)
                    return FinishKill(false, TEXT("Normal damage did not prepare a wounded Pursuer"));
            }
            BoulderKillXpHandle = Encounter->OnExperienceAwarded.AddLambda([this, XpPerEnemy](const FGirlSaviorExperienceAward& Award)
            {
                ++BoulderKillXpEvents;
                BoulderKillXp += Award.AwardedExperience;
                bBoulderKillReceiptsValid &= Award.Source == EGirlSaviorExperienceSource::Enemy
                    && Award.AwardedExperience == XpPerEnemy;
            });
            BoulderKillCreditHandle = Encounter->OnEnemyKillCredited.AddLambda([this, Trap, Room = State.RoomId](
                FName RoomId, EGirlSaviorEnemyRole EnemyRole, const FGirlSaviorDamageResult& Result)
            {
                ++BoulderKillCredits;
                bBoulderKillReceiptsValid &= RoomId == Room && EnemyRole == EGirlSaviorEnemyRole::Pursuer
                    && Result.bKilled && Result.Spec.Causer.Get() == Trap
                    && Result.Spec.Delivery == EGirlSaviorDamageDelivery::DirectBoulder
                    && Result.Spec.SourceFaction == EGirlSaviorFaction::Hero;
            });
            BoulderKillLootHandle = Loot.OnLootCommitted.AddLambda([this, RewardId](const FGirlSaviorLootCommit& Commit)
            {
                ++BoulderKillLootEvents;
                bBoulderKillReceiptsValid &= Commit.SourceKind == EGirlSaviorLootSourceKind::Combat
                    && Commit.MaterialAwards.Num() == 1 && Commit.MaterialAwards[0].MaterialId == RewardId
                    && Commit.MaterialAwards[0].Count == 1 && Commit.IndividualFinds.IsEmpty();
            });
            BoulderKillStep = 2;
            return true;
        }
        if (BoulderKillStep == 2)
        {
            if (!Observe(World, TEXT("68KillReady"))) return true;
            if (State.Phase == EPhase::Ready)
            {
                if (!MoveAlong(Controller,Pawn.GetActorLocation(),Frame.TransformPosition({0,PlateY+240,0})))
                    return FinishKill(false,TEXT("Kill witness could not walk onto plate"));
                return true;
            }
            if (!Trap->IsAttackInProgress() || !Encounter->HasDangerousAttack() || Trap->GetTriggerId() != TEXT("Hero"))
                return FinishKill(false,TEXT("Kill witness failed pressure plate activation"));
            Pawn.GetCharacterMovement()->StopMovementImmediately();
            BoulderKillStep = 3;
            return true;
        }
        if (BoulderKillStep == 3)
        {
            if (State.BoulderContacts.Num() < 1) return true;
            if (!Observe(World, TEXT("68KillContact"), true)) return true;
            BoulderKillStep = 4;
            return true;
        }
        if (Trap->IsAttackInProgress() || !Observe(World, TEXT("68KillResult"))) return true;
        const auto After = Loot.CaptureRunLoot();
        const bool bTargetsKilled = !BoulderKillTargets.ContainsByPredicate([Trap](const auto& Entry)
        {
            const auto* Target = Entry.Get();
            return !Target || Target->GetDamageReceiver()->IsAlive()
                || Target->GetDamageReceiver()->GetLastLethalResult().Spec.Causer.Get() != Trap;
        });
        return FinishKill(bTargetsKilled && !Encounter->HasDangerousAttack()
            && State.BoulderContacts.Num() == 2 && !State.BoulderContacts.Contains(TEXT("Hero"))
            && BoulderKillCredits == 2 && BoulderKillXpEvents == 2 && BoulderKillXp == BoulderKillExpectedXp
            && BoulderKillLootEvents == 1 && bBoulderKillReceiptsValid
            && FGirlSaviorRunLootSnapshot::StaticStruct()->CompareScriptStruct(&BoulderKillExpectedLoot, &After, 0),
            TEXT("Two boulder kills credited exact XP and one material"));
    }
