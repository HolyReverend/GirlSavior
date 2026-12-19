#if !UE_BUILD_SHIPPING

#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/BoxComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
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
#include "Weapons/GirlSaviorFirearm.h"

// These isolated opt-in runs drive the cooked fixtures through the real wave and weapon runtime.
struct FSummonerProbe
{
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<AGirlSaviorEnemyCharacter> Summoner;
    TWeakObjectPtr<UGirlSaviorFirearm> Pistol;
    TWeakObjectPtr<UInputAction> MoveAction;
    TWeakObjectPtr<AGirlSaviorCombatRoom> RitualRoom;
    TWeakObjectPtr<AActor> SlotBlocker;
    FString Scenario;
    FName EntranceId;
    FVector RitualAnchor = FVector::ZeroVector;
    int64 RitualGroupId = 0;
    double ActiveAt = -1.;
    double StartedAt = -1.;
    double BeforeArrivalAt = -1.;
    double ArrivalAt = -1.;
    double NextShot = 0.;
    double NextLog = 0.;
    double FinishAt = -1.;
    int32 Shots = 0;
    bool bSawNonlethalDuringRitual = false;
    bool bCapturedMiddle = false;
    bool bCapturedLate = false;
    bool bSawBothPursuersEnter = false;
    bool bMutated = false;
    bool bClosedDistance = false;

    bool Finish(bool bPassed, const TCHAR* Reason) const
    {
        UE_LOG(LogTemp, Display, TEXT("Summoner76 RESULT %s scenario=%s reason=%s"),
            bPassed ? TEXT("PASS") : TEXT("FAIL"), *Scenario, Reason);
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1, TEXT("Summoner76"));
        return false;
    }

    void Capture(const TCHAR* FrameName) const
    {
        if (!FScreenshotRequest::IsScreenshotRequested())
        {
            const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Summoner76")
                / (FString(FrameName) + TEXT(".png")));
            FScreenshotRequest::RequestScreenshot(Path, true, false);
        }
    }

    void Walk(AGirlSaviorCharacter& Hero, const FVector& Direction)
    {
        const auto* Player = Cast<APlayerController>(Hero.GetController());
        const auto* Camera = Player ? Cast<AGirlSaviorPlayerCameraManager>(Player->PlayerCameraManager) : nullptr;
        auto* Input = Player ? Cast<UEnhancedPlayerInput>(Player->PlayerInput) : nullptr;
        if (!MoveAction.IsValid())
        {
            MoveAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
        }
        if (Camera && Input && MoveAction.IsValid())
        {
            const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
                FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
            Input->InjectInputForAction(MoveAction.Get(), FInputActionValue(Intent));
        }
    }

    bool FirePistol(AGirlSaviorCharacter& Hero, AGirlSaviorCombatEncounter& Encounter, double Now)
    {
        auto* Fire = Hero.GetFireComponent();
        if (!Pistol.IsValid())
        {
            const auto* Row = Fire->GetConfiguredWeaponDefinition();
            if (!Row || Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot()) != TEXT("Pistol"))
            {
                return false;
            }
            Pistol = NewObject<UGirlSaviorFirearm>(&Hero, Row->FirearmClass);
            Pistol->Initialize(TEXT("Pistol"), *Row, 75);
        }
        const FVector Origin = Hero.GetActorLocation();
        const FVector Direction = (Summoner->GetActorLocation() - Origin).GetSafeNormal2D();
        FGirlSaviorWeaponShotCue Cue;
        if (!Pistol->TryFire({&Hero, &Encounter, Origin, Direction, Now}, Cue))
        {
            return false;
        }
        Fire->OnWeaponShot.Broadcast(Cue);
        ++Shots;
        NextShot = Now + 1. / Fire->GetEffectiveShotsPerSecond();
        UE_LOG(LogTemp, Display, TEXT("Summoner76 shot=%d t=%.3f"), Shots, Now);
        return true;
    }

    bool BlockReservedSlot(AGirlSaviorCombatEncounter& Encounter)
    {
        if (!Encounter.Reservation.IsSet() || Encounter.Reservation->Members.Num() != 2)
        {
            return false;
        }
        const FVector Center = Encounter.Reservation->Members.Last().Transform.GetLocation();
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
        Blocker->SetActorLocation(Center);
        SlotBlocker = Blocker;
        UE_LOG(LogTemp, Display, TEXT("Summoner76 blocked entrance=%s center=%s"), *EntranceId.ToString(), *Center.ToString());
        return true;
    }

    bool ChangeRoom(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero) const
    {
        const FVector From = Hero.GetActorLocation();
        for (const auto& Entry : Encounter.Rooms)
        {
            auto* Room = Entry.Get();
            if (!IsValid(Room) || Room == RitualRoom.Get())
            {
                continue;
            }
            const FVector Center(Room->GetActorLocation().X, Room->GetActorLocation().Y, From.Z);
            if (Encounter.FindRoomAt(Center) == Room && Hero.TeleportTo(Center, Hero.GetActorRotation())
                && Encounter.GetPhysicalHeroRoom() == Room && !Encounter.IsHeroProtected())
            {
                UE_LOG(LogTemp, Display, TEXT("Summoner76 room-change from=%s to=%s"),
                    *RitualRoom->RoomId.ToString(), *Room->RoomId.ToString());
                return true;
            }
            Hero.SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics);
        }
        return false;
    }

    bool CheckArrival(AGirlSaviorCombatEncounter& Encounter, double Now)
    {
        const int32 Expected = Scenario == TEXT("Partial") ? 1 : 2;
        int32 Actual = 0;
        int32 Visible = 0;
        for (const auto& Entry : Encounter.LiveEnemies)
        {
            if (Entry.Value.GroupId == RitualGroupId && Entry.Value.Role == EGirlSaviorEnemyRole::Pursuer
                && Entry.Key.IsValid())
            {
                ++Actual;
                Visible += Entry.Value.bReportedVisible;
            }
        }
        if (ArrivalAt < 0.)
        {
            ArrivalAt = Encounter.GetLastCommittedGroupTime();
            if (Actual != Expected || Encounter.GetReservedEnemyCount() != 0 || ArrivalAt < StartedAt + 1.19
                || !Summoner->IsSummonRecovering() || (Scenario == TEXT("Hit") && !bSawNonlethalDuringRitual))
            {
                return Finish(false, TEXT("arrival count, timing, recovery or hit contract"));
            }
            Capture(TEXT("03_Release"));
            UE_LOG(LogTemp, Display, TEXT("Summoner76 arrival t=%.3f group=%lld entrance=%s actual=%d"),
                ArrivalAt, RitualGroupId, *EntranceId.ToString(), Actual);
        }
        if (Scenario == TEXT("Retreat"))
        {
            if (!bClosedDistance || (Now < ArrivalAt + .69
                && !Summoner->GetActorLocation().Equals(RitualAnchor, 5.)))
            {
                return Finish(false, TEXT("caster moved during recovery or hero failed to close distance"));
            }
            const double Distance = FVector::Dist2D(Summoner->GetActorLocation(), Encounter.GetHero()->GetActorLocation());
            if (Now >= ArrivalAt + .69 && FMath::IsWithinInclusive(Distance, 500., 800.))
            {
                if (FinishAt < 0.)
                {
                    FinishAt = Now + .2;
                    Capture(TEXT("04_Retreated"));
                    UE_LOG(LogTemp, Display, TEXT("Summoner76 retreat t=%.3f distance=%.1f recovery=%.3f"),
                        Now, Distance, Now - ArrivalAt);
                }
                return Now < FinishAt || Finish(true, TEXT("kept position through ritual and recovery, then backed away"));
            }
            return Now < ArrivalAt + 5. || Finish(false, TEXT("did not return to ritual distance after recovery"));
        }
        if (!bSawBothPursuersEnter && Visible == Expected)
        {
            bSawBothPursuersEnter = true;
            Capture(TEXT("04_Approach"));
        }
        const auto* Profile = RitualRoom.IsValid() ? RitualRoom->Profile.Get() : nullptr;
        if (!Profile || !Encounter.WaveSettings)
        {
            return Finish(false, TEXT("missing timed wave policy"));
        }
        if (Encounter.GetLastCommittedGroupTime() > ArrivalAt)
        {
            const double Gap = Encounter.GetLastCommittedGroupTime() - ArrivalAt;
            const double Minimum = Profile->bAccelerateEmptyFrame ? Encounter.WaveSettings->MinimumGroupGap
                : FMath::Max(Profile->Interval, Encounter.WaveSettings->MinimumGroupGap);
            UE_LOG(LogTemp, Display, TEXT("Summoner76 next-gap=%.3f required=%.3f visible=%d"), Gap, Minimum, Visible);
            return Finish(Gap + 0.001 >= Minimum && bSawBothPursuersEnter, TEXT("actual arrival and next group"));
        }
        return Now < ArrivalAt + FMath::Max(12., double(Profile->Interval) + 6.)
            || Finish(false, TEXT("next group did not arrive"));
    }

    bool Tick(float)
    {
        auto* Scene = World.Get();
        if (!Scene)
        {
            return Finish(false, TEXT("lost world"));
        }
        const double Now = Scene->GetTimeSeconds();
        if (Now > 28.)
        {
            return Finish(false, TEXT("world-time deadline"));
        }
        if (!Summoner.IsValid() && StartedAt < 0.)
        {
            for (TActorIterator<AGirlSaviorEnemyCharacter> It(Scene); It; ++It)
            {
                if (It->IsSummoner())
                {
                    Summoner = *It;
                    break;
                }
            }
        }
        auto* Encounter = Summoner.IsValid() ? Summoner->Encounter.Get() : nullptr;
        if (!Encounter)
        {
            for (TActorIterator<AGirlSaviorCombatEncounter> It(Scene); It; ++It)
            {
                Encounter = *It;
                break;
            }
        }
        auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
        if (!Hero || (StartedAt < 0. && !Summoner.IsValid()))
        {
            return true;
        }
        const FVector Delta = Summoner.IsValid() ? Summoner->GetActorLocation() - Hero->GetActorLocation() : FVector::ZeroVector;
        if (Encounter->GetRunState() == EGirlSaviorRunState::Waiting || Encounter->IsHeroProtected())
        {
            if (bMutated) { return Finish(false, TEXT("mutation unexpectedly protected the hero")); }
            Walk(*Hero, Delta.GetSafeNormal2D());
            return true;
        }
        if (Encounter->GetRunState() != EGirlSaviorRunState::Active)
        {
            return Finish(false, TEXT("encounter stopped"));
        }
        if (ActiveAt < 0.)
        {
            const auto* Fps = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
            const TCHAR* CommandLine = FCommandLine::Get();
            FString UserDir;
            FString Namespace;
            FGuid ProfileId;
            const bool bIsolated = FParse::Value(CommandLine, TEXT("UserDir="), UserDir)
                && FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), UserDir)
                && FParse::Value(CommandLine, TEXT("GirlSaviorWeaponTestProfile="), Namespace)
                && FGuid::ParseExact(Namespace, EGuidFormats::Digits, ProfileId) && ProfileId.IsValid();
            if (!Fps || !FMath::IsNearlyEqual(Fps->GetFloat(), 120.f) || !bIsolated)
            {
                return Finish(false, TEXT("expected isolated storage and 120 FPS cap"));
            }
            ActiveAt = Now;
            Capture(TEXT("00_Active"));
            UE_LOG(LogTemp, Display, TEXT("Summoner76 active scenario=%s map=%s fps=%.1f isolated=1"),
                *Scenario, *Scene->GetMapName(), Fps->GetFloat());
        }
        const bool bChanneling = Summoner.IsValid() && Summoner->IsSummoning();
        const float Progress = Summoner.IsValid() ? Summoner->GetSummonProgress() : 0.f;
        const double Health = Summoner.IsValid() ? Summoner->GetDamageReceiver()->GetHealth() : 0.;
        if (Now >= NextLog)
        {
            UE_LOG(LogTemp, Display, TEXT("Summoner76 t=%.3f d=%.1f hp=%.1f hero=%.1f channel=%d progress=%.3f recovery=%d live=%d reserved=%d last=%.3f room=%s"),
                Now, Delta.Size2D(), Health, Hero->GetDamageReceiver()->GetHealth(), bChanneling, Progress,
                Summoner.IsValid() && Summoner->IsSummonRecovering(), Encounter->GetLiveEnemyCount(),
                Encounter->GetReservedEnemyCount(), Encounter->GetLastCommittedGroupTime(), *GetNameSafe(Encounter->GetPhysicalHeroRoom()));
            NextLog = Now + .125;
        }
        if (Scenario == TEXT("Limited"))
        {
            auto* Room = Encounter->GetPhysicalHeroRoom();
            if (bChanneling || (Room && Room->Profile && Room->Profile->TargetCount != 3))
            {
                return Finish(false, TEXT("one-place fixture allowed ritual or has wrong target"));
            }
            return Now < ActiveAt + 7. || Finish(Encounter->GetLiveEnemyCount() <= 3,
                TEXT("one-place fixture stayed within capacity"));
        }
        if (StartedAt < 0.)
        {
            if (!bChanneling)
            {
                return Now < ActiveAt + 7. || Finish(false, TEXT("never started ritual"));
            }
            if (Encounter->GetReservedEnemyCount() != 2)
            {
                return Finish(false, TEXT("ritual requires exactly two reservations"));
            }
            const auto& Group = Encounter->Reservation.GetValue();
            RitualGroupId = Group.Id;
            EntranceId = Group.EntranceId;
            RitualRoom = Group.Room;
            RitualAnchor = Summoner->GetActorLocation();
            StartedAt = Group.CreatedAt;
            BeforeArrivalAt = Encounter->GetLastCommittedGroupTime();
            UE_LOG(LogTemp, Display, TEXT("Summoner76 ritual t=%.3f group=%lld entrance=%s prior=%.3f"),
                StartedAt, RitualGroupId, *EntranceId.ToString(), BeforeArrivalAt);
        }
        if (bChanneling)
        {
            if (Encounter->GetReservedEnemyCount() != 2)
            {
                return Finish(false, TEXT("reservation changed while preparing"));
            }
            if (!bCapturedMiddle && Progress >= .33f)
            {
                bCapturedMiddle = true;
                Capture(TEXT("01_Channel"));
            }
            if (!bCapturedLate && Progress >= .76f)
            {
                bCapturedLate = true;
                Capture(TEXT("02_ChannelLate"));
            }
            bSawNonlethalDuringRitual |= Health > 0. && Health < 35. && Shots > 0;
            if (Scenario == TEXT("Retreat"))
            {
                if (!Summoner->GetActorLocation().Equals(RitualAnchor, 5.))
                {
                    return Finish(false, TEXT("caster moved during preparation"));
                }
                if (Delta.Size2D() <= 455.)
                {
                    bClosedDistance = true;
                }
                else if (!bClosedDistance)
                {
                    Walk(*Hero, Delta.GetSafeNormal2D());
                }
            }
            const bool bShoot = (Scenario == TEXT("Hit") && Shots < 1) || (Scenario == TEXT("Kill") && Shots < 4);
            if (bShoot && Now >= NextShot && !FirePistol(*Hero, *Encounter, Now))
            {
                return Finish(false, TEXT("starter pistol could not release shot"));
            }
            if (!bMutated && Progress >= .45f && (Scenario == TEXT("Blocked") || Scenario == TEXT("Room")))
            {
                bMutated = true;
                if (!(Scenario == TEXT("Blocked") ? BlockReservedSlot(*Encounter) : ChangeRoom(*Encounter, *Hero)))
                {
                    return Finish(false, TEXT("could not mutate reserved entrance or room"));
                }
            }
            return true;
        }
        const auto ScenarioCanceled = Scenario == TEXT("Kill") || Scenario == TEXT("Blocked") || Scenario == TEXT("Room");
        if (!ScenarioCanceled)
        {
            if (Encounter->GetLastCommittedGroupTime() <= BeforeArrivalAt)
            {
                return Finish(false, TEXT("ritual ended without arrival"));
            }
            return CheckArrival(*Encounter, Now);
        }
        if (FinishAt < 0.)
        {
            if (Encounter->GetReservedEnemyCount() != 0 || Encounter->GetLastCommittedGroupTime() != BeforeArrivalAt
                || (Scenario == TEXT("Kill") && (Health > 0. || Shots != 4))
                || (Scenario != TEXT("Kill") && (!bMutated || Health <= 0.))
                || (Scenario == TEXT("Room") && Encounter->GetPhysicalHeroRoom() == RitualRoom.Get()))
            {
                return Finish(false, TEXT("cancellation did not free both places or advanced wave time"));
            }
            Capture(TEXT("03_Cancel"));
            FinishAt = Now + .2;
        }
        return Now < FinishAt || Finish(true, TEXT("cancelled and released reservation"));
    }
};

namespace
{
FAutoConsoleCommandWithWorldAndArgs SummonerWalkCommand(TEXT("GirlSavior.TestSummoner"),
    TEXT("Verify the isolated Summoner fixture in a Development game."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        if (World && World->IsGameWorld() && World->GetMapName().Contains(TEXT("Summoner"))
            && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponCombatTest")) && Args.Num() == 1)
        {
            auto Probe = MakeShared<FSummonerProbe>();
            Probe->World = World;
            Probe->Scenario = Args[0];
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
                [Probe](float Delta) { return Probe->Tick(Delta); }));
        }
    }));
}
#endif
