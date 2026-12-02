#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorAimComponent.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorLootFeedWidget.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Rooms/GirlSaviorRoomConnectionLayout.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportTypes.h"
#include "Weapons/GirlSaviorFirearm.h"
#include "Weapons/GirlSaviorWeaponLoadout.h"

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogMixedSupportRescue, Log, All);

constexpr double ChargeTargetSeconds = 30.0;
constexpr double SampleWindowSeconds = 20.0;
constexpr double TrialTimeLimitSeconds = 62.0;
constexpr double ApproachTimeLimitSeconds = 24.0;
constexpr int32 ComparisonSeed = 91409;

FString Quote(const FString& Value)
{
    return FString::Printf(TEXT("\"%s\""), *Value.ReplaceCharWithEscapedChar());
}

FString VectorJson(const FVector& Point)
{
    return FString::Printf(TEXT("[%.2f,%.2f,%.2f]"), Point.X, Point.Y, Point.Z);
}

const TCHAR* JsonBool(bool bValue)
{
    return bValue ? TEXT("true") : TEXT("false");
}

bool SendKey(AGirlSaviorPlayerController& Controller, const FKey& Key, EInputEvent Event)
{
    const auto* Player = Controller.GetLocalPlayer();
    auto* Client = Player ? Player->ViewportClient.Get() : nullptr;
    const FInputDeviceId Keyboard = FInputDeviceId::CreateFromInternalId(0);
    if (!Client || !Client->Viewport || !GEngine || GEngine->GetLocalPlayerFromInputDevice(Client, Keyboard) != Player)
    {
        return false;
    }
    Client->InputKey(FInputKeyEventArgs(Client->Viewport, Keyboard, Key, Event, FPlatformTime::Cycles64()));
    return true;
}

TOptional<FVector> ResolveArenaLanding(const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatRoom& Arena)
{
    const auto* Layout = Route.FixedRescueRoute.Layout.Get();
    if (!Layout)
    {
        return {};
    }
    const FName ApproachId = Route.FixedRescueRoute.ApproachRoomId;
    const auto* Join = Layout->Connections.FindByPredicate([ApproachId, &Arena](const auto& Connection)
    {
        return Connection.InsertKind == EGirlSaviorRoomInsert::Arch
            && ((Connection.First.RoomInstanceId == ApproachId && Connection.Second.RoomInstanceId == Arena.RoomId)
                || (Connection.Second.RoomInstanceId == ApproachId && Connection.First.RoomInstanceId == Arena.RoomId));
    });
    const auto* ArenaModule = Layout->Rooms.FindByPredicate([&Arena](const auto& Module)
    {
        return IsValid(Module) && Module->CombatRoom == &Arena;
    });
    if (!Join || !ArenaModule)
    {
        return {};
    }
    const FName OpeningId = Join->First.RoomInstanceId == Arena.RoomId ? Join->First.OpeningId : Join->Second.OpeningId;
    const auto* Opening = (*ArenaModule)->Openings.FindByPredicate([OpeningId](const auto& Candidate)
    {
        return Candidate.OpeningId == OpeningId && Candidate.bAllowsEntry;
    });
    return Opening ? TOptional<FVector>((*ArenaModule)->GetActorTransform().TransformPosition(
        Opening->EntryTransformLocal.GetLocation())) : TOptional<FVector>();
}
}

struct FGirlSaviorMixedSupportRescuePIEProbe
{
    FGirlSaviorMixedSupportRescuePIEProbe(UWorld& InWorld, FName InWeapon, TArray<FName> InHeroines)
        : World(&InWorld), Weapon(InWeapon), Heroines(MoveTemp(InHeroines)), RunId(FGuid::NewGuid())
    {
    }

    ~FGirlSaviorMixedSupportRescuePIEProbe()
    {
        Stop();
    }

    bool Start(UWorld& InWorld)
    {
        TActorIterator<AGirlSaviorCombatEncounter> Encounters(&InWorld);
        auto* Combat = Encounters ? *Encounters : nullptr;
        auto* Player = Cast<AGirlSaviorPlayerController>(InWorld.GetFirstPlayerController());
        auto* Pawn = Player ? Cast<AGirlSaviorCharacter>(Player->GetPawn()) : nullptr;
        auto* Rescue = Combat ? Combat->ExpeditionRoute.Get() : nullptr;
        const auto* Definition = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr, TEXT(
            "/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora.DA_Expedition_RescueLiora"));
        const auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
        if (!Pawn || !Combat || !Combat->bInitializationAttempted || Combat->bInitialized || Combat->bCampOrigin
            || Combat->RunState != EGirlSaviorRunState::Recovery || !Combat->bWavesEnabled || !Rescue || !Definition
            || !Table || !Combat->SafeArea || !Combat->SafeArea->SafeVolume)
        {
            return Error(TEXT("expected the fresh directly loaded saved rescue route, local pawn and authored input"));
        }

        const auto Spec = Definition->MakeSpec();
        FText Reason;
        if (Spec.MissionId != FName(TEXT("Rescue.Liora"))
            || Spec.RouteTopology != EGirlSaviorExpeditionRouteTopology::FixedTwoBranchRescue
            || !FMath::IsNearlyEqual(Spec.RescueChargeDurationSeconds, 30.f)
            || !Rescue->BindRoute(*Combat, Spec, nullptr, false, Reason))
        {
            return Error(FString::Printf(TEXT("saved rescue route contract failed: %s"), *Reason.ToString()));
        }
        const auto* Arena = Rescue->GetRescueRoom();
        if (!Rescue->GetEntryRoom() || !Arena || !Arena->Profile || !Rescue->RescuePortal
            || !Spec.CombatLootProfile || !Rescue->HasValidRescueActors()
            || Arena->Profile == Rescue->ActiveRescueWaveProfile || Rescue->GetActiveRescueWaveProfile(*Arena))
        {
            return Error(TEXT("saved room, idle arena profile, portal or ordinary loot binding is invalid"));
        }
        const auto Landing = ResolveArenaLanding(*Rescue, *Arena);
        if (!Landing.IsSet() || !Arena->ContainsPoint(Landing.GetValue()))
        {
            return Error(TEXT("the authored landing from the quiet approach is unavailable"));
        }
        ArenaLanding = Landing.GetValue();
        const auto* SafeVolume = Combat->SafeArea->SafeVolume.Get();
        const FVector SafeCenter = SafeVolume->GetComponentLocation();
        const FVector OutOfSafeArea = (Rescue->GetEntryRoom()->GetActorLocation() - SafeCenter).GetSafeNormal2D();
        const double SafeEdgeDistance = FVector::DotProduct(OutOfSafeArea.GetAbs(), SafeVolume->Bounds.BoxExtent);
        SafeExit = SafeCenter + OutOfSafeArea * (SafeEdgeDistance + 130.0);
        SafeExit.Z = Pawn->GetActorLocation().Z;
        if (OutOfSafeArea.IsNearlyZero() || !Rescue->GetEntryRoom()->ContainsPoint(SafeExit))
        {
            return Error(TEXT("saved safe-pocket exit is unavailable"));
        }

        FGirlSaviorWeaponLoadout WeaponLoadout;
        WeaponLoadout.Slot1 = Weapon;
        if (!ResolveWeaponLoadout(*Table, WeaponLoadout, Combat->RunWeaponSlots, Reason))
        {
            return Error(Reason.ToString());
        }
        FGirlSaviorRunLootInit LootInit;
        LootInit.RunId = RunId;
        LootInit.MissionId = Spec.MissionId;
        LootInit.CombatLootProfile = Spec.CombatLootProfile.Get();
        LootInit.RescueObjectiveId = Spec.RescuedHeroineId;
        LootInit.RescueObjectiveAwards = Spec.RescueObjectiveAwards;
        for (const AGirlSaviorCombatRoom* Room : Combat->Rooms)
        {
            LootInit.RoomIds.Add(Room->RoomId);
        }
        Rescue->PopulateLootSources(LootInit);
        FRandomStream LootRandom(ComparisonSeed);
        if (!Combat->ExpeditionLoot->TryInitializeRun(LootInit, Reason, &LootRandom))
        {
            return Error(Reason.ToString());
        }
        Rescue->BindLoot(*Combat->ExpeditionLoot);
        Encounter = Combat;
        Hero = Pawn;
        Route = Rescue;
        Controller = Player;
        Combat->CampRunId = RunId;
        Combat->bSettlementRouteBound = true;
        Combat->RunState = EGirlSaviorRunState::Waiting;
        Combat->RecoveryMessage = FText::GetEmpty();
        Combat->MissionName = Spec.DisplayName;
        Combat->ExpeditionLootWeaponTable = Table;
        Combat->ResultRunType = EGirlSaviorExpeditionResultRunType::HeroineRescue;
        FMath::RandInit(ComparisonSeed);
        Player->SetAllowBackgroundViewportInputForTest(true);
        Player->SetGameplayInputAvailable(true);
        Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        if (!Combat->InitializeCombat(*Pawn) || !Combat->ExpeditionTorch
            || !FMath::IsNearlyEqual(Combat->ExpeditionTorch->AttenuationRadius, 950.f) || !Combat->HasFeedbackPresenter()
            || Pawn->GetFireComponent()->GetWeaponSlotId(Pawn->GetFireComponent()->GetActiveWeaponSlot()) != Weapon)
        {
            return Error(TEXT("camera presenter, base Torch, combat binding or selected weapon unavailable"));
        }
        Combat->bInitialized = true;
        Combat->OnRunStateChanged.Broadcast(Combat->RunState);
        Player->RestoreGameplayInputMode();
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        const auto* LocalPlayer = Player->GetLocalPlayer();
        if (FSlateApplication::IsInitialized() && LocalPlayer && LocalPlayer->ViewportClient)
        {
            if (const auto Widget = LocalPlayer->ViewportClient->GetGameViewportWidget())
            {
                FSlateApplication::Get().SetAllUserFocus(Widget, EFocusCause::SetDirectly);
            }
        }
        Receiver = Pawn->GetDamageReceiver();
        Fire = Pawn->GetFireComponent();
        Fire->SeedEquippedTestWeapon(ComparisonSeed);
        const TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenters(&InWorld);
        Presenter = Presenters ? *Presenters : nullptr;
        Receiver->OnTestDamageResolved.AddRaw(this, &FGirlSaviorMixedSupportRescuePIEProbe::ObserveDamage);
        Combat->OnSupportCue.AddRaw(this, &FGirlSaviorMixedSupportRescuePIEProbe::ObserveCue);
        Fire->OnWeaponShot.AddRaw(this, &FGirlSaviorMixedSupportRescuePIEProbe::ObserveShot);
        StartedAt = InWorld.GetTimeSeconds();
        SpawnPosition = Pawn->GetActorLocation();
        StartingHealth = Receiver->GetHealth();
        BaseBarrier = Receiver->GetInitialBarrier();
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FGirlSaviorMixedSupportRescuePIEProbe::Tick);
        UE_LOG(LogMixedSupportRescue, Display, TEXT("9D RESCUE START run=%s weapon=%s slot0=%s slot1=%s"),
            *RunId.ToString(), *Weapon.ToString(), *Heroines[0].ToString(), *Heroines[1].ToString());
        return true;
    }

private:
    bool Error(const FString& Reason)
    {
        UE_LOG(LogMixedSupportRescue, Error, TEXT("9D RESCUE ERROR run=%s %s"), *RunId.ToString(), *Reason);
        Stop();
        return false;
    }

    void Stop()
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        TickHandle.Reset();
        if (auto* Combat = Encounter.Get())
        {
            Combat->OnSupportCue.RemoveAll(this);
            Combat->SetActorTickEnabled(false);
        }
        if (auto* DamageReceiver = Receiver.Get())
        {
            DamageReceiver->OnTestDamageResolved.RemoveAll(this);
        }
        if (auto* FireComponent = Fire.Get())
        {
            FireComponent->OnWeaponShot.RemoveAll(this);
        }
        if (auto* Player = Controller.Get(); Player && !Player->GetWorld()->bIsTearingDown)
        {
            for (const FKey& Key : HeldMovementKeys)
            {
                SendKey(*Player, Key, IE_Released);
            }
            HeldMovementKeys.Reset();
            SendKey(*Player, EKeys::LeftMouseButton, IE_Released);
            SendKey(*Player, EKeys::E, IE_Released);
        }
    }

    bool AttachSupport(AGirlSaviorCombatEncounter& Combat, AGirlSaviorCharacter& Pawn)
    {
        TArray<FGirlSaviorResolvedSupportSlot> Slots;
        for (int32 Index = 0; Index < Heroines.Num(); ++Index)
        {
            if (Heroines[Index].IsNone())
            {
                continue;
            }
            const FString Name = Heroines[Index].ToString();
            const auto* Definition = LoadObject<UGirlSaviorHeroineDefinition>(nullptr, *FString::Printf(
                TEXT("/Game/Data/DataAssets/Camp/DA_Heroine_%s.DA_Heroine_%s"), *Name, *Name));
            if (!Definition)
            {
                return Error(FString::Printf(TEXT("heroine definition %s unavailable"), *Name));
            }
            auto& Slot = Slots.AddDefaulted_GetRef();
            Slot.Heroine = Definition;
            Slot.SlotIndex = Index;
            Slot.ActiveAbility = Definition->ActiveAbility.Get();
            Slot.PassiveAbility = Definition->PassiveAbility.Get();
        }
        if (!Slots.IsEmpty())
        {
            auto* Run = NewObject<UGirlSaviorSupportRun>(&Combat);
            FText Reason;
            if (!Run->ConfigureSlots(Slots, Reason) || !Run->Attach(Pawn, Reason))
            {
                return Error(Reason.ToString());
            }
            Combat.SupportRun = Run;
            Run->OnChanged.AddWeakLambda(&Combat, [&Combat] { Combat.OnSupportChanged.Broadcast(); });
            Run->OnCue.AddWeakLambda(&Combat, [&Combat](const FGirlSaviorSupportCue& Cue) { Combat.OnSupportCue.Broadcast(Cue); });
            Combat.OnSupportChanged.Broadcast();
        }
        return true;
    }

    void ObserveDamage(const FGirlSaviorDamageResult& Result)
    {
        if (Result.Outcome == EGirlSaviorDamageOutcome::Applied)
        {
            HealthLost += Result.HealthLost;
            BarrierLost += Result.BarrierLost;
            SupportBarrierLost += Result.SupportBarrierLost;
            Hits += Result.HealthLost + Result.BarrierLost > 0. ? 1 : 0;
        }
        DamageEvents.Add(FString::Printf(TEXT("{\"t\":%.5f,\"source\":%s,\"delivery\":%d,\"outcome\":%d,\"health\":%.4f,\"barrier\":%.4f,\"lethal\":%s}"),
            RelativeTime(), *Quote(Result.Spec.SourceId.ToString()), int32(Result.Spec.Delivery), int32(Result.Outcome), Result.HealthLost,
            Result.BarrierLost, JsonBool(Result.bKilled)));
    }

    void ObserveCue(const FGirlSaviorSupportCue& Cue)
    {
        CueEvents.Add(FString::Printf(TEXT("{\"t\":%.5f,\"kind\":%d,\"segment\":%d,\"target\":%s,\"contact\":%s}"),
            RelativeTime(), int32(Cue.Kind), Cue.SegmentIndex, *Quote(GetNameSafe(Cue.Target.Get())), *VectorJson(Cue.Contact)));
        switch (Cue.Kind)
        {
        case EGirlSaviorSupportCue::LightningSegment:
        case EGirlSaviorSupportCue::TurretShot:
        case EGirlSaviorSupportCue::SealStarted:
        case EGirlSaviorSupportCue::BarrierRefilled:
            LastSupportAccentAt = RelativeTime();
            break;
        default:
            break;
        }
    }

    void ObserveShot(const FGirlSaviorWeaponShotCue& Cue)
    {
        Shots.Add(FString::Printf(TEXT("{\"t\":%.5f,\"group\":%lld}"), RelativeTime(), Cue.ShotGroupId));
    }

    double RelativeTime() const
    {
        return World.IsValid() ? World->GetTimeSeconds() - StartedAt : 0.0;
    }

    void CollectWaves(AGirlSaviorCombatEncounter& Combat, const AGirlSaviorCharacter& Pawn)
    {
        TArray<TPair<AGirlSaviorEnemyCharacter*, AGirlSaviorCombatEncounter::FEnemyRecord>> NewEnemies;
        for (const auto& Entry : Combat.LiveEnemies)
        {
            if (auto* Enemy = Entry.Key.Get(); Enemy && Entry.Value.bPublished
                && !ObservedActors.Contains(Entry.Value.RegistrationOrder))
            {
                NewEnemies.Emplace(Enemy, Entry.Value);
            }
        }
        NewEnemies.Sort([](const auto& A, const auto& B) { return A.Value.RegistrationOrder < B.Value.RegistrationOrder; });
        for (const auto& Entry : NewEnemies)
        {
            auto* Enemy = Entry.Key;
            ObservedActors.Add(Entry.Value.RegistrationOrder);
            WaveEvents.Add(EnemyJson(*Enemy, Entry.Value, Pawn));
            const auto* Rescue = Route.Get();
            const auto* Arena = Rescue ? Rescue->GetRescueRoom() : nullptr;
            if (bStagedAtPortalApproach && !ArenaQuietGroupId.IsSet() && Arena && Entry.Value.GroupId > 0
                && !Entry.Value.bFixture && Entry.Value.LootRoomId == Arena->RoomId
                && Combat.GetCurrentRoom() == Arena && Combat.ResolveWaveProfileForRoom(*Arena) == Arena->Profile.Get())
            {
                ArenaQuietGroupId = Entry.Value.GroupId;
                UE_LOG(LogMixedSupportRescue, Display, TEXT("9D RESCUE QUIET_GROUP run=%s room=%s group=%lld profile=%s"),
                    *RunId.ToString(), *Arena->RoomId.ToString(), Entry.Value.GroupId, *GetNameSafe(Arena->Profile.Get()));
            }
        }
    }

    FString EnemyJson(const AGirlSaviorEnemyCharacter& Enemy, const AGirlSaviorCombatEncounter::FEnemyRecord& Record,
        const AGirlSaviorCharacter& Pawn) const
    {
        const auto* Room = Record.Room.Get();
        const auto* Profile = Room && Encounter.IsValid() ? Encounter->ResolveWaveProfileForRoom(*Room) : nullptr;
        return FString::Printf(TEXT("{\"t\":%.5f,\"group\":%lld,\"name\":%s,\"role\":%s,\"room\":%s,\"profile\":%s,\"position\":%s,\"yaw\":%.2f,\"hp\":%.3f,\"distance\":%.1f,\"attacks\":%s}"),
            RelativeTime(), Record.GroupId, *Quote(Enemy.GetName()), *Quote(UEnum::GetValueAsString(Record.Role)),
            *Quote(Room ? Room->RoomId.ToString() : TEXT("None")), *Quote(GetNameSafe(Profile)), *VectorJson(Enemy.GetActorLocation()),
            Enemy.GetActorRotation().Yaw, Enemy.GetDamageReceiver()->GetHealth(),
            FVector::Dist2D(Enemy.GetActorLocation(), Pawn.GetActorLocation()), JsonBool(Enemy.GetAttackComponent()->IsComponentTickEnabled()));
    }

    void SetHeldMovementKey(AGirlSaviorPlayerController& Player, const FKey& Key, bool bHeld)
    {
        const bool bWasHeld = HeldMovementKeys.Contains(Key);
        if (bHeld == bWasHeld && (!bHeld || Player.IsInputKeyDown(Key)))
        {
            return;
        }
        if (SendKey(Player, Key, bHeld ? IE_Pressed : IE_Released))
        {
            if (bHeld)
            {
                HeldMovementKeys.Add(Key);
            }
            else
            {
                HeldMovementKeys.Remove(Key);
            }
        }
    }

    void Steer(AGirlSaviorPlayerController& Player, const FVector& Direction)
    {
        const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Player.PlayerCameraManager);
        if (Camera)
        {
            const double Right = FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0)));
            const double Ahead = FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1)));
            SetHeldMovementKey(Player, EKeys::A, Right < -0.4);
            SetHeldMovementKey(Player, EKeys::D, Right > 0.4);
            SetHeldMovementKey(Player, EKeys::S, Ahead < -0.4);
            SetHeldMovementKey(Player, EKeys::W, Ahead > 0.4);
        }
    }

    void WalkToPortal(UWorld& InWorld, AGirlSaviorPlayerController& Player, AGirlSaviorCharacter& Pawn, const FVector& Destination)
    {
        const FVector Position = Pawn.GetActorLocation();
        if (RelativeTime() >= NextPathQueryAt)
        {
            NextPathQueryAt = RelativeTime() + 0.45;
            PathPoints.Reset();
            if (const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&InWorld, Position, Destination, &Pawn);
                Path && Path->IsValid() && !Path->IsPartial())
            {
                PathPoints = Path->PathPoints;
            }
        }
        while (!PathPoints.IsEmpty() && FVector::DistSquared2D(Position, PathPoints[0]) < FMath::Square(72.0))
        {
            PathPoints.RemoveAt(0);
        }
        Steer(Player, ((PathPoints.IsEmpty() ? Destination : PathPoints[0]) - Position).GetSafeNormal2D());
    }

    void CombatInput(AGirlSaviorCombatEncounter& Combat, AGirlSaviorPlayerController& Player, AGirlSaviorCharacter& Pawn,
        const FVector& Portal)
    {
        const FVector Position = Pawn.GetActorLocation();
        AGirlSaviorEnemyCharacter* Target = nullptr;
        AGirlSaviorEnemyCharacter* Threat = nullptr;
        double TargetDistance = TNumericLimits<double>::Max();
        double ThreatDistance = TNumericLimits<double>::Max();
        FVector2D Pixel = FVector2D::ZeroVector;
        int32 Width = 0;
        int32 Height = 0;
        Player.GetViewportSize(Width, Height);
        for (auto* Enemy : Combat.GetLivingEnemies())
        {
            const FVector EnemyPosition = Enemy->GetActorLocation();
            const double Distance = FVector::DistSquared2D(Position, EnemyPosition);
            const auto* Capsule = Enemy->GetCapsuleComponent();
            if (!Combat.IsBodyInView(EnemyPosition, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()))
            {
                continue;
            }
            const auto Warning = Enemy->GetAttackComponent()->GetAttackCue();
            if (Warning.Phase == EGirlSaviorEnemyAttackPhase::Preparation && Warning.AttackId > 0
                && Warning.AttackId != RetreatedAttack && Distance < ThreatDistance
                && (Warning.Role == EGirlSaviorEnemyRole::Shooter || Distance < FMath::Square(220.0)))
            {
                Threat = Enemy;
                ThreatDistance = Distance;
            }
            FVector2D CandidatePixel = FVector2D::ZeroVector;
            FCollisionQueryParams Sight(SCENE_QUERY_STAT(MixedSupportRescueSight), false, &Pawn);
            Sight.AddIgnoredActor(Enemy);
            if (Distance < TargetDistance && Player.ProjectWorldLocationToScreen(EnemyPosition, CandidatePixel)
                && CandidatePixel.X >= 0. && CandidatePixel.X < Width && CandidatePixel.Y >= 0. && CandidatePixel.Y < Height
                && !Pawn.GetWorld()->LineTraceTestByChannel(Position, EnemyPosition, ECC_Visibility, Sight))
            {
                Target = Enemy;
                TargetDistance = Distance;
                Pixel = CandidatePixel;
            }
        }
        if (Target)
        {
            Player.SetMouseLocation(FMath::RoundToInt(Pixel.X), FMath::RoundToInt(Pixel.Y));
        }
        const double WorldTime = Pawn.GetWorld()->GetTimeSeconds();
        if (bFiring && (!Target || WorldTime >= ReleaseFireAt))
        {
            SendKey(Player, EKeys::LeftMouseButton, IE_Released);
            bFiring = false;
        }
        else if (!bFiring && Target && WorldTime >= Pawn.GetFireComponent()->GetNextShotGameTime())
        {
            bFiring = SendKey(Player, EKeys::LeftMouseButton, IE_Pressed);
            ReleaseFireAt = WorldTime + 0.30;
        }

        const double Now = RelativeTime();
        if (Now >= NextCombatReportAt)
        {
            NextCombatReportAt = Now + 4.;
            UE_LOG(LogMixedSupportRescue, Display,
                TEXT("9D RESCUE INPUT run=%s t=%.3f target=%s velocity=%s cursor=%d input=%d fire=%d bound=%d shots=%d"),
                *RunId.ToString(), Now, *GetNameSafe(Target), *Pawn.GetVelocity().ToCompactString(),
                Pawn.GetAimComponent()->IsCursorInsideGameView(), Player.CanUseGameplayInput(), Player.IsFireAllowed(),
                Pawn.GetFireComponent()->HasBoundWeaponInput(), Shots.Num());
        }
        if (Threat && Now >= RetreatUntil)
        {
            RetreatedAttack = Threat->GetAttackComponent()->GetAttackCue().AttackId;
            const FVector Away = (Position - Threat->GetActorLocation()).GetSafeNormal2D();
            const auto* Capsule = Pawn.GetCapsuleComponent();
            FCollisionQueryParams Query(SCENE_QUERY_STAT(MixedSupportRescueRetreat), false, &Pawn);
            for (const double Angle : {0.0, 60.0, -60.0, 120.0, -120.0})
            {
                const FVector Direction = Away.RotateAngleAxis(Angle, FVector::UpVector);
                const FVector End = Position + Direction * 180.0;
                FHitResult Hit;
                if (!Pawn.GetWorld()->SweepSingleByChannel(Hit, Position, End, Capsule->GetComponentQuat(),
                    Capsule->GetCollisionObjectType(), Capsule->GetCollisionShape(), Query,
                    FCollisionResponseParams(Capsule->GetCollisionResponseToChannels())))
                {
                    RetreatDirection = Direction;
                    RetreatUntil = Now + 0.62;
                    ++RetreatRequests;
                    break;
                }
            }
        }
        const FVector BackToPortal = Portal - Position;
        Steer(Player, Now < RetreatUntil ? RetreatDirection :
            (BackToPortal.SizeSquared2D() > FMath::Square(32.0) ? BackToPortal.GetSafeNormal2D() : FVector::ZeroVector));
    }

    void ReportOverlap(const AGirlSaviorPlayerController& Player, double Elapsed)
    {
        const auto* Feedback = Presenter.Get();
        const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
        const auto* Vitals = HUD ? HUD->GetVitalsWidget() : nullptr;
        const auto* Feed = Vitals ? Vitals->GetLootFeedWidget() : nullptr;
        if (Feedback && Feed && Feed->IsVisible() && !Feed->GetEntries().IsEmpty() && Feedback->GetActiveWarningCount() > 0
            && RelativeTime() - LastSupportAccentAt < 0.19 && Elapsed >= NextOverlapReportAt)
        {
            NextOverlapReportAt = Elapsed + 0.85;
            ++OverlapSamples;
            UE_LOG(LogMixedSupportRescue, Display, TEXT("9D RESCUE OVERLAP run=%s t=%.5f warnings=%d feed=%d"),
                *RunId.ToString(), Elapsed, Feedback->GetActiveWarningCount(), Feed->GetEntries().Num());
        }
    }

    void Tick(UWorld* InWorld, ELevelTick, float DeltaSeconds)
    {
        if (InWorld != World.Get() || !InWorld || InWorld->IsPaused() || InWorld->bIsTearingDown)
        {
            return;
        }
        auto* Combat = Encounter.Get();
        auto* Pawn = Hero.Get();
        auto* Rescue = Route.Get();
        auto* Player = Controller.Get();
        if (!Combat || !Pawn || !Rescue || !Player)
        {
            Error(TEXT("bound trial actors disappeared"));
            return;
        }
        CollectWaves(*Combat, *Pawn);
        const double Now = RelativeTime();
        if (ActivatedAt < 0.0)
        {
            if (Now >= NextApproachTraceAt)
            {
                NextApproachTraceAt = Now + 2.5;
                const auto* Movement = Pawn->GetCharacterMovement();
                const auto* LocalPlayer = Player->GetLocalPlayer();
                const auto* Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->Viewport : nullptr;
                UE_LOG(LogMixedSupportRescue, Display, TEXT(
                    "9D RESCUE ACCESS run=%s t=%.3f phase=%d position=%s velocity=%s intent=%s safe=%d gap=%d input=%d focus=%d ignored=%d mode=%s paths=%d"),
                    *RunId.ToString(), Now, int32(Combat->GetRunState()), *Pawn->GetActorLocation().ToCompactString(),
                    *Movement->Velocity.ToCompactString(), *Player->GetScreenMoveIntent().ToString(), Combat->IsHeroProtected(),
                    bWalkedThroughSafeExit, Player->CanUseGameplayInput(), Viewport && Viewport->HasFocus(), Player->IsMoveInputIgnored(),
                    *Movement->GetMovementName(), PathPoints.Num());
            }
            const auto Phase = Rescue->GetRescuePhase();
            if (Phase == EGirlSaviorRescuePhase::Charging)
            {
                const auto* Arena = Rescue->GetRescueRoom();
                if (!ArenaQuietGroupId.IsSet() || !Arena || Combat->GetPhysicalHeroRoom() != Arena
                    || Combat->ResolveWaveProfileForRoom(*Arena) != Rescue->ActiveRescueWaveProfile.Get())
                {
                    Error(TEXT("portal did not switch the observed quiet arena to its saved active profile"));
                    return;
                }
                ActivatedAt = FMath::Max(InteractionPressedAt, Now - DeltaSeconds);
                ActivationPosition = Pawn->GetActorLocation();
                HealthAtActivation = Pawn->GetDamageReceiver()->GetHealth();
                BarrierAtActivation = Pawn->GetDamageReceiver()->GetBarrier() - Pawn->GetDamageReceiver()->GetSupportBarrier();
                for (auto* Enemy : Combat->GetLivingEnemies())
                {
                    if (const auto* Record = Combat->LiveEnemies.Find(Enemy))
                    {
                        InitialRoster.Add(EnemyJson(*Enemy, *Record, *Pawn));
                    }
                }
                bWasInZone = Rescue->IsHeroInRescueZone(*Pawn);
                SendKey(*Player, EKeys::E, IE_Released);
                if (!AttachSupport(*Combat, *Pawn))
                {
                    return;
                }
            }
            else if (Combat->GetRunState() == EGirlSaviorRunState::Defeated || Now >= ApproachTimeLimitSeconds)
            {
                Finish(Combat->GetRunState() == EGirlSaviorRunState::Defeated ? TEXT("approachDefeat") : TEXT("approachTimeout"));
                return;
            }
            else if (Combat->GetRunState() == EGirlSaviorRunState::Active && Rescue->RescuePortal->IsPawnInReach(*Pawn)
                && Rescue->IsHeroInRescueZone(*Pawn) && ArenaQuietGroupId.IsSet())
            {
                Steer(*Player, FVector::ZeroVector);
                if (InteractionPressedAt < 0.0)
                {
                    if (SendKey(*Player, EKeys::E, IE_Pressed))
                    {
                        InteractionPressedAt = Now;
                    }
                }
                else if (Now - InteractionPressedAt > 0.35)
                {
                    Error(TEXT("ordinary portal input did not begin charge"));
                }
                return;
            }
            else
            {
                // NavMesh excludes the protected pocket. Walk through its authored gap before querying a path.
                bWalkedThroughSafeExit |= !Combat->IsHeroProtected()
                    && FVector::DistSquared2D(Pawn->GetActorLocation(), SafeExit) < FMath::Square(85.0);
                if (!bWalkedThroughSafeExit)
                {
                    Steer(*Player, (SafeExit - Pawn->GetActorLocation()).GetSafeNormal2D());
                }
                else if (!bStagedAtPortalApproach && Combat->GetRunState() == EGirlSaviorRunState::Active)
                {
                    // This fixture compares the arena hold. The ordinary route walk is a separate probe.
                    Steer(*Player, FVector::ZeroVector);
                    if (!Pawn->SetActorLocation(ArenaLanding, false, nullptr, ETeleportType::TeleportPhysics))
                    {
                        Error(TEXT("could not stage the arena hold at the authored landing"));
                        return;
                    }
                    Pawn->GetCharacterMovement()->StopMovementImmediately();
                    if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Player->PlayerCameraManager))
                    {
                        Camera->RequestFollowSnap();
                    }
                    bStagedAtPortalApproach = true;
                    UE_LOG(LogMixedSupportRescue, Display, TEXT("9D RESCUE APPROACH run=%s fixtureStage=1 position=%s"),
                        *RunId.ToString(), *ArenaLanding.ToCompactString());
                }
                else if (ArenaQuietGroupId.IsSet())
                {
                    WalkToPortal(*InWorld, *Player, *Pawn, Rescue->RescuePortal->GetActorLocation());
                }
                return;
            }
        }
        const double Elapsed = FMath::Max(0.0, Now - ActivatedAt);
        const double Charge = Rescue->GetRescueChargeFraction() * ChargeTargetSeconds;
        const double Interval = FMath::Max(0.0, Elapsed - PreviousElapsed);
        const double InFirstWindow = FMath::Clamp(SampleWindowSeconds - PreviousElapsed, 0.0, Interval);
        if (Interval > 0.0)
        {
            FirstWindowCharge += (Charge - PreviousCharge) * InFirstWindow / Interval;
        }
        const bool bInZone = Rescue->IsHeroInRescueZone(*Pawn);
        if (!bInZone)
        {
            OutsideSeconds += Interval;
            FirstWindowOutside += InFirstWindow;
            if (bWasInZone)
            {
                ++ZoneExits;
                ForcedExits += Now <= RetreatUntil ? 1 : 0;
            }
        }
        bWasInZone = bInZone;
        PreviousCharge = Charge;
        PreviousElapsed = Elapsed;
        if (Combat->GetRunState() == EGirlSaviorRunState::Defeated)
        {
            Finish(TEXT("defeated"));
        }
        else if (Rescue->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingCommit)
        {
            // The route commits no earlier than the frame after full charge. Stop here before campaign verification.
            Finish(TEXT("charged"));
        }
        else if (Elapsed >= TrialTimeLimitSeconds)
        {
            Finish(TEXT("timeout"));
        }
        else
        {
            ReportOverlap(*Player, Elapsed);
            CombatInput(*Combat, *Player, *Pawn, Rescue->RescuePortal->GetActorLocation());
        }
    }

    void Finish(const TCHAR* Outcome)
    {
        const auto* Rescue = Route.Get();
        const FString Row = FString::Printf(TEXT("{\"fixture\":\"rescue\",\"map\":\"RescueLiora\",\"runId\":%s,\"weapon\":%s,\"slots\":[%s,%s],")
            TEXT("\"outcome\":%s,\"turretPolicy\":\"current\",\"seed\":%d,\"inputPolicy\":\"nearest visible target, hold fire, walk away from preparation then return\",")
            TEXT("\"spawn\":%s,\"activationPosition\":%s,\"startedHealth\":%.4f,\"baseBarrier\":%.4f,\"activationHealth\":%.4f,\"activationBaseBarrier\":%.4f,")
            TEXT("\"activationAt\":%.5f,\"elapsed\":%.5f,\"charge\":%.5f,\"first20Charge\":%.5f,\"outside\":%.5f,\"first20Outside\":%.5f,")
            TEXT("\"exits\":%d,\"forcedExits\":%d,\"retreatRequests\":%d,\"healthLost\":%.4f,\"barrierLost\":%.4f,\"supportBarrierLost\":%.4f,\"totalLost\":%.4f,\"hits\":%d,")
            TEXT("\"chargedProfile\":%s,\"overlapSamples\":%d,\"roster\":[%s],\"waves\":[%s],\"damage\":[%s],\"cues\":[%s],\"shots\":[%s]}"),
            *Quote(RunId.ToString()), *Quote(Weapon.ToString()), *Quote(Heroines[0].ToString()), *Quote(Heroines[1].ToString()),
            *Quote(Outcome), ComparisonSeed, *VectorJson(SpawnPosition), *VectorJson(ActivationPosition), StartingHealth,
            BaseBarrier, HealthAtActivation, BarrierAtActivation, ActivatedAt, PreviousElapsed, PreviousCharge, FirstWindowCharge,
            OutsideSeconds, FirstWindowOutside, ZoneExits, ForcedExits, RetreatRequests, HealthLost, BarrierLost, SupportBarrierLost,
            HealthLost + BarrierLost, Hits, *Quote(GetNameSafe(Rescue ? Rescue->ActiveRescueWaveProfile.Get() : nullptr)), OverlapSamples,
            *FString::Join(InitialRoster, TEXT(",")), *FString::Join(WaveEvents, TEXT(",")), *FString::Join(DamageEvents, TEXT(",")),
            *FString::Join(CueEvents, TEXT(",")), *FString::Join(Shots, TEXT(",")));
        UE_LOG(LogMixedSupportRescue, Display, TEXT("9D RESCUE ROW %s"), *Row);
        Stop();
    }

    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<AGirlSaviorExpeditionRoute> Route;
    TWeakObjectPtr<AGirlSaviorPlayerController> Controller;
    TWeakObjectPtr<UGirlSaviorDamageReceiverComponent> Receiver;
    TWeakObjectPtr<UGirlSaviorFireComponent> Fire;
    TWeakObjectPtr<AGirlSaviorCombatFeedbackPresenter> Presenter;
    FDelegateHandle TickHandle;
    FName Weapon;
    TArray<FName> Heroines;
    FGuid RunId;
    TArray<FVector> PathPoints;
    TSet<FKey> HeldMovementKeys;
    FVector SafeExit = FVector::ZeroVector;
    FVector ArenaLanding = FVector::ZeroVector;
    TOptional<int64> ArenaQuietGroupId;
    FVector SpawnPosition = FVector::ZeroVector;
    FVector ActivationPosition = FVector::ZeroVector;
    FVector RetreatDirection = FVector::ZeroVector;
    TSet<uint64> ObservedActors;
    TArray<FString> InitialRoster;
    TArray<FString> WaveEvents;
    TArray<FString> DamageEvents;
    TArray<FString> CueEvents;
    TArray<FString> Shots;
    double StartedAt = 0.0;
    double ActivatedAt = -1.0;
    double InteractionPressedAt = -1.0;
    double StartingHealth = 0.0;
    double BaseBarrier = 0.0;
    double HealthAtActivation = 0.0;
    double BarrierAtActivation = 0.0;
    double HealthLost = 0.0;
    double BarrierLost = 0.0;
    double SupportBarrierLost = 0.0;
    double NextPathQueryAt = 0.0;
    double NextApproachTraceAt = 0.0;
    double PreviousElapsed = 0.0;
    double PreviousCharge = 0.0;
    double FirstWindowCharge = 0.0;
    double OutsideSeconds = 0.0;
    double FirstWindowOutside = 0.0;
    double RetreatUntil = 0.0;
    double LastSupportAccentAt = -100.0;
    double NextOverlapReportAt = 0.0;
    int64 RetreatedAttack = 0;
    int32 Hits = 0;
    int32 ZoneExits = 0;
    int32 ForcedExits = 0;
    int32 RetreatRequests = 0;
    int32 OverlapSamples = 0;
    bool bFiring = false;
    double ReleaseFireAt = 0.;
    double NextCombatReportAt = 0.;
    bool bWasInZone = false;
    bool bWalkedThroughSafeExit = false;
    bool bStagedAtPortalApproach = false;
};

namespace
{
TUniquePtr<FGirlSaviorMixedSupportRescuePIEProbe> RescueProbe;

FAutoConsoleCommandWithWorldAndArgs StartRescueProbe(TEXT("GirlSavior.TestMixedSupportRescue"),
    TEXT("Editor-only rescue hold. Supply a weapon ID and the two heroine slot IDs, using None for empty slots."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        FString Profile;
        FGuid ProfileId;
        if (!World || World->WorldType != EWorldType::PIE || !World->GetPackage()->GetName().EndsWith(TEXT("RescueLiora"))
            || Args.Num() != 3 || !FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Profile)
            || !FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) || !ProfileId.IsValid())
        {
            UE_LOG(LogMixedSupportRescue, Error, TEXT("9D RESCUE ERROR use RescueLiora PIE and an isolated profile GUID"));
            return;
        }
        const FName Weapon(*Args[0]);
        TArray<FName> Heroines{FName(*Args[1]), FName(*Args[2])};
        const auto IsHeroine = [](FName Id) { return Id.IsNone() || Id == TEXT("Liora") || Id == TEXT("Ida") || Id == TEXT("Saira"); };
        if ((Weapon != TEXT("Pistol") && Weapon != TEXT("Shotgun") && Weapon != TEXT("AssaultRifle"))
            || !IsHeroine(Heroines[0]) || !IsHeroine(Heroines[1]) || (!Heroines[0].IsNone() && Heroines[0] == Heroines[1]))
        {
            UE_LOG(LogMixedSupportRescue, Error, TEXT("9D RESCUE ERROR invalid weapon or heroine slot IDs"));
            return;
        }
        RescueProbe = MakeUnique<FGirlSaviorMixedSupportRescuePIEProbe>(*World, Weapon, MoveTemp(Heroines));
        RescueProbe->Start(*World);
    }));
}

#endif
