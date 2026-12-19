#if !UE_BUILD_SHIPPING

#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Enemies/GirlSaviorBurrowerVisualComponent.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "InputAction.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace GirlSavior::BurrowerTest
{
bool SetDashOnCooldown(UGirlSaviorCharacterMovementComponent& Movement, double Now)
{
    FGirlSaviorExpeditionCheckpointHero DashState;
    DashState.DashCooldownSeconds = 6.;
    return Movement.TryRestoreCheckpointDash(DashState, Now);
}

struct FWalkProbe
{
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<AGirlSaviorCombatRoom> StartingRoom;
    TWeakObjectPtr<UInputAction> MoveAction;
    TWeakObjectPtr<AGirlSaviorEnemyCharacter> Burrower;
    TWeakObjectPtr<AActor> FloorBlocker;
    FString Scenario;
    FVector FloorPoint = FVector::ZeroVector;
    FVector HeroAtMark = FVector::ZeroVector;
    FVector WalkTarget = FVector::ZeroVector;
    FVector EnemyAtArrival = FVector::ZeroVector;
    double MarkAt = -1.;
    double PreviousCommit = -1.;
    double ArrivedAt = -1.;
    double FinishAt = -1.;
    double HeroHealth = -1.;
    double HeroBarrier = -1.;
    double NextStatusLogAt = 0.;
    int32 InitialAlive = 0;
    bool bCheckedStartup = false;
    bool bCaptureLateMark = false;
    bool bCaptureRise = false;
    bool bCaptureSwipe = false;
    bool bMutated = false;
    bool bSightedPursuer = false;
    bool bSawCadenceCancellation = false;

    bool Finish(bool bPassed, const TCHAR* Reason) const
    {
        UE_LOG(LogTemp, Display, TEXT("Burrower77 RESULT %s scenario=%s reason=%s"),
            bPassed ? TEXT("PASS") : TEXT("FAIL"), *Scenario, Reason);
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("Burrower77"));
        return false;
    }

    void Capture(const TCHAR* FrameName) const
    {
        if (!FScreenshotRequest::IsScreenshotRequested())
        {
            const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Burrower77")
                / (FString(FrameName) + TEXT(".png")));
            FScreenshotRequest::RequestScreenshot(Path, true, false);
        }
    }

    bool Walk(AGirlSaviorCharacter& Hero, const FVector& Direction)
    {
        const auto* Player = Cast<APlayerController>(Hero.GetController());
        const auto* Camera = Player ? Cast<AGirlSaviorPlayerCameraManager>(Player->PlayerCameraManager) : nullptr;
        auto* Input = Player ? Cast<UEnhancedPlayerInput>(Player->PlayerInput) : nullptr;
        if (!MoveAction.IsValid())
        {
            MoveAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        }
        if (!Camera || !Input || !MoveAction.IsValid())
        {
            return false;
        }
        const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
            FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
        Input->InjectInputForAction(MoveAction.Get(), FInputActionValue(Intent));
        return true;
    }

    int32 CountMarks() const
    {
        int32 Count = 0;
        for (TActorIterator<AGirlSaviorBurrowerMark> It(World.Get()); It; ++It)
        {
            Count += IsValid(*It);
        }
        return Count;
    }

    bool MoveHeroToRoom(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero) const
    {
        const FVector From = Hero.GetActorLocation();
        for (const auto& Entry : Encounter.Rooms)
        {
            auto* Room = Entry.Get();
            if (!IsValid(Room) || Room == StartingRoom.Get())
            {
                continue;
            }
            const FVector Center(Room->GetActorLocation().X, Room->GetActorLocation().Y, From.Z);
            if (Hero.TeleportTo(Center, Hero.GetActorRotation()) && Encounter.GetPhysicalHeroRoom() == Room)
            {
                UE_LOG(LogTemp, Display, TEXT("Burrower77 room-change from=%s to=%s"),
                    *StartingRoom->RoomId.ToString(), *Room->RoomId.ToString());
                return true;
            }
            Hero.SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics);
        }
        return false;
    }

    bool BlockFloor(const FVector& Point)
    {
        auto* Blocker = World->SpawnActor<AActor>();
        if (!Blocker)
        {
            return false;
        }
        auto* Box = NewObject<UBoxComponent>(Blocker);
        Blocker->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(45., 45., 60.));
        Box->SetCollisionObjectType(ECC_WorldDynamic);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Box->SetCollisionResponseToAllChannels(ECR_Block);
        Box->SetCanEverAffectNavigation(false);
        Box->RegisterComponent();
        Blocker->SetActorLocation(Point + FVector(0., 0., 60.));
        FloorBlocker = Blocker;
        return true;
    }

    bool CheckStartup(UWorld& Scene, const AGirlSaviorCombatEncounter& Encounter)
    {
        const auto* Fps = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
        const TCHAR* CommandLine = FCommandLine::Get();
        FString UserDir;
        FString Profile;
        FGuid ProfileId;
        const bool bIsolated = FParse::Value(CommandLine, TEXT("UserDir="), UserDir)
            && FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), UserDir)
            && FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), Profile)
            && FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) && ProfileId.IsValid();
        StartingRoom = Encounter.GetPhysicalHeroRoom();
        if (!Fps || !FMath::IsNearlyEqual(Fps->GetFloat(), 120.f) || !bIsolated || !StartingRoom.IsValid())
        {
            return Finish(false, TEXT("expected an active room, isolated storage and 120 FPS cap"));
        }
        UE_LOG(LogTemp, Display, TEXT("Burrower77 active scenario=%s map=%s fps=%.1f isolated=1 room=%s"),
            *Scenario, *Scene.GetMapName(), Fps->GetFloat(), *StartingRoom->RoomId.ToString());
        bCheckedStartup = true;
        return true;
    }

    bool BeginMark(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
        UGirlSaviorCharacterMovementComponent& Movement, double Now)
    {
        MarkAt = Now;
        FloorPoint = Encounter.GetBurrowFloorPoint();
        HeroAtMark = Hero.GetActorLocation();
        PreviousCommit = Encounter.GetLastCommittedGroupTime();
        InitialAlive = Encounter.GetLiveEnemyCount();
        const double Distance = FVector::Dist2D(HeroAtMark, FloorPoint);
        const bool bMixed = Scenario == TEXT("Mixed");
        if (InitialAlive != int32(bMixed) || Encounter.GetReservedEnemyCount() != 1
            || Encounter.GetOccupiedRoleCount(EGirlSaviorEnemyRole::Burrower) != 1
            || CountMarks() != 1 || !FMath::IsWithinInclusive(Distance, 197., 403.))
        {
            UE_LOG(LogTemp, Display, TEXT("Burrower77 invalid-start live=%d reserved=%d marks=%d d=%.1f"),
                InitialAlive, Encounter.GetReservedEnemyCount(), CountMarks(), Distance);
            return Finish(false, TEXT("mark placement, initial roster or reservation"));
        }
        for (const auto* Enemy : Encounter.GetLivingEnemies())
        {
            bSightedPursuer |= Enemy->Definition && Enemy->Definition->Role == EGirlSaviorEnemyRole::Pursuer;
        }
        if (bSightedPursuer != bMixed)
        {
            return Finish(false, TEXT("unexpected initial Pursuer roster"));
        }
        if (Scenario == TEXT("Solo"))
        {
            // Put dash on cooldown without moving the pawn and then drive the regular walk action.
            if (!SetDashOnCooldown(Movement, Now))
            {
                return Finish(false, TEXT("could not initialize dash cooldown"));
            }
            const FVector Radial = (HeroAtMark - FloorPoint).GetSafeNormal2D();
            WalkTarget = HeroAtMark - Radial * 70. + FVector::CrossProduct(FVector::UpVector, Radial) * 125.;
        }
        HeroHealth = Hero.GetDamageReceiver()->GetHealth();
        HeroBarrier = Hero.GetDamageReceiver()->GetBarrier();
        Capture(TEXT("01_Mark"));
        UE_LOG(LogTemp, Display, TEXT("Burrower77 mark t=%.3f point=%s distance=%.1f prior=%.3f live=%d dash=%.2f"),
            MarkAt, *FloorPoint.ToString(), Distance, PreviousCommit, InitialAlive, Movement.GetDashCooldownRemaining());
        return true;
    }

    bool DuringMark(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero, double Now)
    {
        if (!Encounter.GetBurrowFloorPoint().Equals(FloorPoint, .05) || CountMarks() != 1
            || Encounter.GetLiveEnemyCount() != InitialAlive || Encounter.GetReservedEnemyCount() != 1
            || Encounter.GetLastCommittedGroupTime() != PreviousCommit)
        {
            return Finish(false, TEXT("mark moved or changed live count, reserve or wave clock"));
        }
        if (!bCaptureLateMark && Now >= MarkAt + .73)
        {
            bCaptureLateMark = true;
            Capture(TEXT("02_MarkLate"));
        }
        if (Scenario == TEXT("Solo") && FVector::Dist2D(Hero.GetActorLocation(), WalkTarget) > 24.
            && !Walk(Hero, (WalkTarget - Hero.GetActorLocation()).GetSafeNormal2D()))
        {
            return Finish(false, TEXT("could not drive walk input"));
        }
        if (!bMutated && Now >= MarkAt + .48)
        {
            if (Scenario == TEXT("Occupy"))
            {
                const FVector Center = FloorPoint + FVector(0., 0., Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
                bMutated = Hero.TeleportTo(Center, Hero.GetActorRotation())
                    && FVector::Dist2D(Hero.GetActorLocation(), FloorPoint) < 15.;
                if (!bMutated)
                {
                    return Finish(false, TEXT("could not place hero on the marked point"));
                }
            }
            if (Scenario == TEXT("Room") && !(bMutated = MoveHeroToRoom(Encounter, Hero)))
            {
                return Finish(false, TEXT("could not enter a distinct combat room"));
            }
            if (Scenario == TEXT("Blocked") && !(bMutated = BlockFloor(FloorPoint)))
            {
                return Finish(false, TEXT("could not block the marked point"));
            }
        }
        return Now < MarkAt + 1.3 || Finish(false, TEXT("mark remained active past release time"));
    }

    bool CheckCancellation(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCharacter& Hero, double Now)
    {
        if (!bMutated || CountMarks() != 0 || Encounter.GetLiveEnemyCount() != InitialAlive
            || Encounter.GetReservedEnemyCount() != 0 || Encounter.GetLastCommittedGroupTime() != PreviousCommit
            || Hero.GetDamageReceiver()->GetHealth() != HeroHealth
            || Hero.GetDamageReceiver()->GetBarrier() != HeroBarrier)
        {
            return Finish(false, TEXT("cancellation retained the mark or reserve, or changed arrivals, clock or vitals"));
        }
        if (FinishAt < 0.)
        {
            Capture(TEXT("03_Cancel"));
            FinishAt = Now + .12;
            UE_LOG(LogTemp, Display, TEXT("Burrower77 cancelled t=%.3f elapsed=%.3f last=%.3f hero-distance=%.1f"),
                Now, Now - MarkAt, PreviousCommit, FVector::Dist2D(Hero.GetActorLocation(), FloorPoint));
        }
        return Now < FinishAt || Finish(true, TEXT("released one reservation and removed the mark without advancing the clock"));
    }

    bool CheckArrival(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
        const UGirlSaviorCharacterMovementComponent& Movement, double Now)
    {
        ArrivedAt = Encounter.GetLastCommittedGroupTime();
        int32 Burrowers = 0;
        for (auto* Enemy : Encounter.GetLivingEnemies())
        {
            if (Enemy->Definition && Enemy->Definition->Role == EGirlSaviorEnemyRole::Burrower)
            {
                ++Burrowers;
                Burrower = Enemy;
            }
        }
        if (Burrowers != 1 || CountMarks() != 0 || Encounter.GetReservedEnemyCount() != 0
            || Encounter.GetLiveEnemyCount() != InitialAlive + 1 || ArrivedAt <= PreviousCommit
            || !FMath::IsWithinInclusive(ArrivedAt - MarkAt, .97, 1.10)
            || FVector::Dist2D(Burrower->GetActorLocation(), FloorPoint) > 10.
            || !FMath::IsNearlyEqual(Burrower->GetDamageReceiver()->GetHealth(), 30.)
            || Burrower->GetAttackComponent()->GetAttackPhase() != EGirlSaviorEnemyAttackPhase::Approach)
        {
            return Finish(false, TEXT("arrival timing, location, health, attack phase or accounting"));
        }
        if (Scenario == TEXT("Solo") && (Hero.GetDamageReceiver()->GetHealth() != HeroHealth
            || Hero.GetDamageReceiver()->GetBarrier() != HeroBarrier || Movement.IsDashing()
            || Movement.GetDashCooldownRemaining() <= 0. || Movement.IsFalling()
            || Hero.GetVelocity().Size2D() > Movement.GetMaxSpeed() + 10.
            || FVector::Dist2D(Hero.GetActorLocation(), HeroAtMark) < 75.))
        {
            return Finish(false, TEXT("emergence altered solo vitals or movement, or the hero did not walk with dash on cooldown"));
        }
        EnemyAtArrival = Burrower->GetActorLocation();
        UE_LOG(LogTemp, Display, TEXT("Burrower77 arrival t=%.3f elapsed=%.3f live=%d reserved=%d hp=%.1f walked=%.1f dash=%.2f"),
            ArrivedAt, ArrivedAt - MarkAt, Encounter.GetLiveEnemyCount(), Encounter.GetReservedEnemyCount(),
            Hero.GetDamageReceiver()->GetHealth(), FVector::Dist2D(Hero.GetActorLocation(), HeroAtMark),
            Movement.GetDashCooldownRemaining());
        return true;
    }

    bool AfterArrival(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
        const UGirlSaviorCharacterMovementComponent& Movement, double Now)
    {
        const double Elapsed = Now - ArrivedAt;
        if (Scenario == TEXT("Cadence"))
        {
            if (!bMutated && Elapsed >= .12 && Burrower.IsValid())
            {
                FGirlSaviorDamageSpec Hit;
                Hit.Physical = 100.f;
                Hit.SourceFaction = EGirlSaviorFaction::Hero;
                Hit.SourceId = TEXT("Burrower77.Cadence");
                Hit.Instigator = &Hero;
                Hit.Causer = &Hero;
                auto* Receiver = Burrower->GetDamageReceiver();
                Receiver->ResolveDamage(Hit);
                bMutated = !Receiver->IsAlive();
                if (!bMutated)
                {
                    return Finish(false, TEXT("rising Burrower did not accept lethal damage"));
                }
                UE_LOG(LogTemp, Display, TEXT("Burrower77 killed rising target t=%.3f elapsed=%.3f"), Now, Elapsed);
            }
            const auto* Profile = StartingRoom.IsValid() ? StartingRoom->Profile.Get() : nullptr;
            if (!Profile || !Encounter.WaveSettings)
            {
                return Finish(false, TEXT("missing timed wave policy"));
            }
            const double Gap = FMath::Max(Profile->Interval, Encounter.WaveSettings->MinimumGroupGap);
            if (Encounter.IsBurrowPending() && Elapsed + .015 < Gap)
            {
                return Finish(false, TEXT("next mark was announced before the shared cadence allowed it"));
            }
            if (!bSawCadenceCancellation && Encounter.IsBurrowPending() && !FloorBlocker.IsValid())
            {
                if (!BlockFloor(Encounter.GetBurrowFloorPoint()))
                {
                    return Finish(false, TEXT("could not obstruct the next mark"));
                }
                UE_LOG(LogTemp, Display, TEXT("Burrower77 next mark-gap=%.3f minimum=%.3f"), Elapsed, Gap);
            }
            if (!bSawCadenceCancellation && !Encounter.IsBurrowPending() && FloorBlocker.IsValid())
            {
                if (Encounter.GetLastCommittedGroupTime() != ArrivedAt || Encounter.GetReservedEnemyCount() != 0
                    || Encounter.GetLiveEnemyCount() != 0 || CountMarks() != 0)
                {
                    return Finish(false, TEXT("failed retry changed the clock or retained an actor or reservation"));
                }
                FloorBlocker->Destroy();
                FloorBlocker.Reset();
                bSawCadenceCancellation = true;
                UE_LOG(LogTemp, Display, TEXT("Burrower77 cancelled follow-up t=%.3f last=%.3f"), Now, ArrivedAt);
            }
            if (Encounter.GetLastCommittedGroupTime() > ArrivedAt)
            {
                UE_LOG(LogTemp, Display, TEXT("Burrower77 next commit-gap=%.3f minimum=%.3f"), Elapsed, Gap);
                return Finish(bMutated && bSawCadenceCancellation && Elapsed + .001 >= Gap,
                    TEXT("next arrival used the actual prior emergence timestamp despite a cancelled retry"));
            }
            return Elapsed < Gap + 6. || Finish(false, TEXT("next group did not arrive"));
        }
        if (!Burrower.IsValid())
        {
            return Finish(false, TEXT("lost the emerged Burrower"));
        }
        const auto Cue = Burrower->GetAttackComponent()->GetAttackCue();
        if (Elapsed < .29 && (Cue.Phase != EGirlSaviorEnemyAttackPhase::Approach
            || FVector::Dist2D(EnemyAtArrival, Burrower->GetActorLocation()) > 6.))
        {
            return Finish(false, TEXT("Burrower moved or attacked while rising"));
        }
        if (!bCaptureRise && Elapsed >= .16)
        {
            bCaptureRise = true;
            Capture(TEXT("03_Rise"));
        }
        if (Scenario == TEXT("Mixed"))
        {
            return Elapsed < .42 || Finish(true, TEXT("one reservation became one Burrower beside the existing Pursuer"));
        }
        if (Cue.Phase == EGirlSaviorEnemyAttackPhase::Preparation && !bCaptureSwipe)
        {
            if (Cue.PhaseStart < ArrivedAt + .29 || Cue.FloorPolygon.Num() < 3
                || Cue.PhaseEnd - Cue.PhaseStart < Burrower->Definition->Pursuer.Preparation - .02)
            {
                return Finish(false, TEXT("first swipe skipped rise or the normal warning"));
            }
            if (Now >= Cue.PhaseStart + .19)
            {
                bCaptureSwipe = true;
                Capture(TEXT("04_Swipe"));
                UE_LOG(LogTemp, Display, TEXT("Burrower77 swipe-start=%.3f delay=%.3f warning=%.3f vertices=%d"),
                    Cue.PhaseStart, Cue.PhaseStart - ArrivedAt, Cue.PhaseEnd - Cue.PhaseStart, Cue.FloorPolygon.Num());
            }
        }
        if (Cue.Phase == EGirlSaviorEnemyAttackPhase::Preparation && bCaptureSwipe)
        {
            const FVector Away = (Hero.GetActorLocation() - Burrower->GetActorLocation()).GetSafeNormal2D();
            if (!Walk(Hero, Away))
            {
                return Finish(false, TEXT("could not walk out of the swipe"));
            }
        }
        if (bCaptureSwipe && Cue.Phase == EGirlSaviorEnemyAttackPhase::Recovery)
        {
            return Finish(Hero.GetDamageReceiver()->GetHealth() == HeroHealth
                && Hero.GetDamageReceiver()->GetBarrier() == HeroBarrier && !Movement.IsDashing(),
                TEXT("walked around the warning and evaded the separate swipe"));
        }
        return Elapsed < 6. || Finish(false, TEXT("no completed first melee sequence"));
    }

    bool Tick(float)
    {
        auto* Scene = World.Get();
        if (!Scene || Scene->GetTimeSeconds() > 25.)
        {
            return Finish(false, TEXT("world-time deadline"));
        }
        const double Now = Scene->GetTimeSeconds();
        AGirlSaviorCombatEncounter* Encounter = nullptr;
        for (TActorIterator<AGirlSaviorCombatEncounter> It(Scene); It; ++It)
        {
            Encounter = *It;
            break;
        }
        auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
        auto* Movement = Hero ? Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement()) : nullptr;
        if (!Movement || (MarkAt < 0. && Encounter->GetRunState() == EGirlSaviorRunState::Waiting))
        {
            return true;
        }
        if (!bCheckedStartup && !CheckStartup(*Scene, *Encounter))
        {
            return false;
        }
        if (Now >= NextStatusLogAt)
        {
            UE_LOG(LogTemp, Display, TEXT("Burrower77 t=%.3f pending=%d live=%d reserved=%d last=%.3f room=%s"),
                Now, Encounter->IsBurrowPending(), Encounter->GetLiveEnemyCount(), Encounter->GetReservedEnemyCount(),
                Encounter->GetLastCommittedGroupTime(), *GetNameSafe(Encounter->GetPhysicalHeroRoom()));
            NextStatusLogAt = Now + .15;
        }
        if (ArrivedAt >= 0.)
        {
            return AfterArrival(*Encounter, *Hero, *Movement, Now);
        }
        if (Encounter->IsBurrowPending())
        {
            if (MarkAt < 0. && !BeginMark(*Encounter, *Hero, *Movement, Now))
            {
                return false;
            }
            return DuringMark(*Encounter, *Hero, Now);
        }
        if (MarkAt < 0.)
        {
            return true;
        }
        if (Scenario == TEXT("Occupy") || Scenario == TEXT("Room") || Scenario == TEXT("Blocked"))
        {
            return CheckCancellation(*Encounter, *Hero, Now);
        }
        return CheckArrival(*Encounter, *Hero, *Movement, Now);
    }
};

FAutoConsoleCommandWithWorldAndArgs WalkCommand(TEXT("GirlSavior.TestBurrower"),
    TEXT("Verify the isolated Burrower test maps in a Development game."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        if (World && World->IsGameWorld() && World->GetMapName().Contains(TEXT("Burrower"))
            && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponCombatTest")) && Args.Num() == 1)
        {
            auto Probe = MakeShared<FWalkProbe>();
            Probe->World = World;
            Probe->Scenario = Args[0];
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
                [Probe](float Delta) { return Probe->Tick(Delta); }));
        }
    }));

FAutoConsoleCommandWithWorldAndArgs ManualWalkStart(TEXT("GirlSavior.BurrowerWalkStart"),
    TEXT("Put dash on cooldown when the first mark appears in an opted-in Burrower test map."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
    {
        if (!World || !World->IsGameWorld() || !World->GetMapName().Contains(TEXT("Burrower"))
            || !FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponCombatTest")))
        {
            return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Scene = TWeakObjectPtr<UWorld>(World)](float)
        {
            if (!Scene.IsValid() || Scene->GetTimeSeconds() > 25.)
            {
                return false;
            }
            for (TActorIterator<AGirlSaviorCombatEncounter> It(Scene.Get()); It; ++It)
            {
                if (auto* Hero = It->IsBurrowPending() ? It->GetHero() : nullptr)
                {
                    if (auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement()))
                    {
                        const bool bApplied = SetDashOnCooldown(*Movement, Scene->GetTimeSeconds());
                        UE_LOG(LogTemp, Display, TEXT("Burrower77 manual dash cooldown applied=%d remaining=%.2f"),
                            bApplied, Movement->GetDashCooldownRemaining());
                        return false;
                    }
                }
            }
            return true;
        }));
    }));
}
#endif
