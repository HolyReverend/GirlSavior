#if WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Characters/GirlSaviorDashSettings.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "CoreGlobals.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "Support/GirlSaviorSupportTypes.h"
#include "Weapons/GirlSaviorFirearm.h"

#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorCampSupportMechanicsTest, "GirlSavior.Camp.CombatMechanics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// Verify each authored pair through the runtime factory and the real component seams.
bool FGirlSaviorCampSupportMechanicsTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Support test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    const auto LoadAbility = [](const TCHAR* Name)
    {
        return LoadObject<UGirlSaviorSupportAbilityDefinition>(nullptr,
            *FString::Printf(TEXT("/Game/Data/DataAssets/Camp/%s.%s"), Name, Name));
    };
    const auto* Liora = LoadAbility(TEXT("DA_Support_StaticTrace"));
    const auto* Ida = LoadAbility(TEXT("DA_Support_MechanismOverdrive"));
    const auto* Saira = LoadAbility(TEXT("DA_Support_TravelersBarrier"));
    const auto* WeaponTable = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    if (!TestNotNull(TEXT("Liora definition"), Liora) || !TestNotNull(TEXT("Ida definition"), Ida)
        || !TestNotNull(TEXT("Saira definition"), Saira) || !TestNotNull(TEXT("Saved weapon table"), WeaponTable))
    {
        return false;
    }

    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(200, 0, 100), FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("Support target"), Enemy))
    {
        return false;
    }
    Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(Enemy);
    Enemy->ClearSupportWalkSpeedMultiplier();
    Enemy->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals{}, EGirlSaviorFaction::Enemy);
    const float BaseWalk = Enemy->Definition->WalkSpeed;

    const UGirlSaviorSupportAbilityDefinition* Pairs[][2] = {{Liora, Ida}, {Liora, Saira}, {Ida, Saira}};
    for (const auto& Pair : Pairs)
    {
        auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
        if (!TestNotNull(TEXT("Fresh support hero"), Hero))
        {
            return false;
        }
        auto* Fire = Hero->GetFireComponent();
        FText Error;
        if (!TestTrue(TEXT("Configure the saved pistol row"), Fire->ConfigurePistol(*WeaponTable, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        auto* Receiver = Hero->GetDamageReceiver();
        FGirlSaviorVitals Vitals;
        Vitals.InitialBarrier = Pair[0] == Liora ? 0.f : 4.f;
        TestTrue(TEXT("Initialize fresh hero with prototype vitals"), Receiver->InitializeVitals(Vitals, EGirlSaviorFaction::Hero));
        auto* Run = NewObject<UGirlSaviorSupportRun>();
        if (!TestTrue(TEXT("Configure and attach the authored pair"), Run->Configure(Pair, Error) && Run->Attach(*Hero, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        ON_SCOPE_EXIT { Run->Detach(); };

        const bool bLiora = Pair[0] == Liora;
        const bool bIda = Pair[0] == Ida || Pair[1] == Ida;
        const bool bSaira = Pair[1] == Saira;
        const double InitialTotal = Vitals.InitialBarrier + (bSaira ? 8.0 : 0.0);
        TestEqual(TEXT("Ida modifies only the selected pair's cadence"), Fire->GetEffectiveShotsPerSecond(),
            bIda ? 4.24f : 4.f);
        TestTrue(TEXT("Saira adds only the selected pair's barrier capacity"),
            FMath::IsNearlyEqual(Receiver->GetBarrier(), InitialTotal, 1.e-5)
            && FMath::IsNearlyEqual(Receiver->GetMaxBarrier(), InitialTotal, 1.e-5));
        TestFalse(TEXT("A nonfinite effective firing rate is rejected"),
            Fire->SetSupportRateMultiplier(std::numeric_limits<float>::max()));

        FGirlSaviorDamageResult WeaponHit;
        WeaponHit.Spec.SourceFaction = EGirlSaviorFaction::Hero;
        WeaponHit.Spec.SourceId = TEXT("Hero.Pistol");
        WeaponHit.Outcome = EGirlSaviorDamageOutcome::Applied;
        WeaponHit.HealthLost = 1.0;
        Run->NotifyHeroWeaponDamage(*Enemy, WeaponHit);
        TestEqual(TEXT("A legacy pistol source string alone does not trigger support"),
            Enemy->GetCharacterMovement()->MaxWalkSpeed, BaseWalk);
        WeaponHit.Spec.SourceId = TEXT("Test.HeroWeapon");
        WeaponHit.Spec.WeaponId = TEXT("AssaultRifle");
        WeaponHit.Spec.ShotGroupId = 1;
        WeaponHit.Spec.Delivery = EGirlSaviorDamageDelivery::Area;
        Run->NotifyHeroWeaponDamage(*Enemy, WeaponHit);
        TestEqual(TEXT("A tagged area effect does not trigger weapon support"),
            Enemy->GetCharacterMovement()->MaxWalkSpeed, BaseWalk);
        WeaponHit.Spec.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
        WeaponHit.Spec.SourceFaction = EGirlSaviorFaction::Enemy;
        Run->NotifyHeroWeaponDamage(*Enemy, WeaponHit);
        TestEqual(TEXT("A tagged enemy projectile does not trigger hero weapon support"),
            Enemy->GetCharacterMovement()->MaxWalkSpeed, BaseWalk);
        WeaponHit.Spec.SourceFaction = EGirlSaviorFaction::Hero;
        WeaponHit.HealthLost = 0.0;
        Run->NotifyHeroWeaponDamage(*Enemy, WeaponHit);
        TestEqual(TEXT("A tagged zero-loss result leaves the enemy speed alone"),
            Enemy->GetCharacterMovement()->MaxWalkSpeed, BaseWalk);
        WeaponHit.HealthLost = 1.0;
        WeaponHit.bKilled = true;
        Run->NotifyHeroWeaponDamage(*Enemy, WeaponHit);
        TestEqual(TEXT("A lethal result leaves the enemy speed alone"), Enemy->GetCharacterMovement()->MaxWalkSpeed, BaseWalk);
        WeaponHit.bKilled = false;
        Run->NotifyHeroWeaponDamage(*Enemy, WeaponHit);
        Run->NotifyHeroWeaponDamage(*Enemy, WeaponHit);
        TestEqual(TEXT("Liora applies the selected pair's slow from base on repeated hits"),
            Enemy->GetCharacterMovement()->MaxWalkSpeed, bLiora ? BaseWalk * 0.9f : BaseWalk);
        Run->ForgetEnemy(*Enemy);
        TestEqual(TEXT("Retirement clears the named movement modifier"), Enemy->GetCharacterMovement()->MaxWalkSpeed, BaseWalk);

        FGirlSaviorDamageSpec Attack;
        Attack.SourceFaction = EGirlSaviorFaction::Enemy;
        Attack.Physical = 3.f;
        const auto Hit = Receiver->ResolveDamage(Attack);
        if (bSaira)
        {
            TestTrue(TEXT("The initial hit is absorbed without spending health"),
                Hit.HealthLost == 0.0 && FMath::IsNearlyEqual(Hit.BarrierLost, 3.0, 1.e-5));
            Receiver->RefillSupportBarrier();
            TestTrue(TEXT("A refill restores the support charge"), FMath::IsNearlyEqual(Receiver->GetBarrier(), InitialTotal, 1.e-5));
            Run->CloseDispatch();
            Run->NotifyHeroWeaponDamage(*Enemy, WeaponHit);
            TestEqual(TEXT("A terminal run cannot slow a new victim"), Enemy->GetCharacterMovement()->MaxWalkSpeed, BaseWalk);
        }
        Run->Detach();
        TestEqual(TEXT("Detach restores the baseline rate"), Fire->GetEffectiveShotsPerSecond(), 4.f);
        TestEqual(TEXT("Support absorbs before the baseline barrier"), Receiver->GetBarrier(), double(Vitals.InitialBarrier));

        if (bSaira)
        {
            if (!TestTrue(TEXT("Rebind the same pair before the lethal barrier fixture"), Run->Attach(*Hero, Error)))
            {
                return false;
            }
            bool bSawCommittedPresentation = false;
            Receiver->OnDied.AddLambda([Run](const FGirlSaviorDamageResult&)
            {
                Run->CloseDispatch();
            });
            Receiver->OnDamagePresentation.AddLambda([&](AActor&, const FGirlSaviorDamageResult& Result)
            {
                Run->Detach();
                bSawCommittedPresentation = !Run->IsDispatchOpen() && Result.bKilled
                    && FMath::IsNearlyEqual(Result.BarrierBefore, InitialTotal, 1.e-5)
                    && Result.BarrierAfter == 0.0 && Result.HealthAfter == 0.0
                    && FMath::IsNearlyEqual(Receiver->GetMaxBarrier(), InitialTotal, 1.e-5);
            });
            Attack.Physical = 1000.f;
            Receiver->ResolveDamage(Attack);
            Receiver->OnDamagePresentation.Clear();
            TestTrue(TEXT("Lethal presentation sees the combined pool before deferred detach"), bSawCommittedPresentation);
            TestTrue(TEXT("Detach requested inside lethal publication clears the support pool after it publishes"),
                FMath::IsNearlyEqual(Receiver->GetMaxBarrier(), double(Vitals.InitialBarrier)) && Receiver->GetBarrier() == 0.0);
        }
    }

    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* Pauser = World->SpawnActor<APlayerState>();
    if (!TestNotNull(TEXT("Static Trace encounter"), Encounter)
        || !TestNotNull(TEXT("Static Trace hero"), Hero) || !TestNotNull(TEXT("Fixture pauser"), Pauser))
    {
        return false;
    }
    Encounter->SetActorTickEnabled(false);
    Encounter->Hero = Hero;
    Encounter->SupportRun = NewObject<UGirlSaviorSupportRun>(Encounter);
    auto* Run = Encounter->SupportRun.Get();
    const UGirlSaviorSupportAbilityDefinition* Pair[] = {Liora, Saira};
    FText Error;
    if (!TestTrue(TEXT("Attach the saved Static Trace with a fresh hero"),
        Hero->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals{}, EGirlSaviorFaction::Hero)
        && Run->Configure(Pair, Error) && Run->Attach(*Hero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    ON_SCOPE_EXIT { Run->Detach(); };

    const auto RegisterTarget = [&](const FVector& Position, float Health, float Barrier, float Resistance = 0.f)
    {
        auto* Target = World->SpawnActor<AGirlSaviorEnemyCharacter>(Position, FRotator::ZeroRotator, Spawn);
        if (!Target)
        {
            return Target;
        }
        Target->Definition = NewObject<UGirlSaviorEnemyDefinition>(Target);
        Target->Definition->Vitals = {Health, 0.f, Resistance, 0.f};
        if (!Encounter->RegisterEnemy(*Target, nullptr, NAME_None, true, 0))
        {
            return static_cast<AGirlSaviorEnemyCharacter*>(nullptr);
        }
        // Enemy definitions require zero initial barrier. Grant the fixture barrier after registration.
        return Barrier == 0.f || Target->GetDamageReceiver()->InstallSupportBarrier(Barrier) ? Target : nullptr;
    };
    // At 220 cm the center three rays of the 6-degree fan reach A. Only the +12-degree ray reaches B.
    auto* First = RegisterTarget(FVector(220, 0, 100), 200.f, 0.f);
    auto* Second = RegisterTarget(FVector(280, 60, 100), 200.f, 40.f);
    auto* Immune = RegisterTarget(FVector(900, 200, 100), 100.f, 0.f, 1.f);
    auto* Lethal = RegisterTarget(FVector(900, 400, 100), 1.f, 0.f);
    if (!TestNotNull(TEXT("First shotgun target"), First) || !TestNotNull(TEXT("Second shotgun target"), Second)
        || !TestNotNull(TEXT("Immune direct contact target"), Immune) || !TestNotNull(TEXT("Lethal contact target"), Lethal))
    {
        return false;
    }
    // Remove the authored-pair fixture actors from the new firing lane.
    for (TActorIterator<AGirlSaviorCharacter> It(World); It; ++It)
    {
        if (*It != Hero)
        {
            It->SetActorEnableCollision(false);
        }
    }
    Enemy->SetActorEnableCollision(false);
    Encounter->RunState = EGirlSaviorRunState::Active;

    TArray<const AActor*> SlowStarts;
    TArray<const AActor*> SlowEnds;
    TArray<EGirlSaviorSlowEndReason> SlowEndReasons;
    const FDelegateHandle CueHandle = Run->OnCue.AddLambda([&](const FGirlSaviorSupportCue& Cue)
    {
        if (Cue.Kind == EGirlSaviorSupportCue::SlowStarted)
        {
            SlowStarts.Add(Cue.Target.Get());
        }
        else if (Cue.Kind == EGirlSaviorSupportCue::SlowEnded)
        {
            SlowEnds.Add(Cue.Target.Get());
            SlowEndReasons.Add(Cue.SlowEndReason);
        }
    });
    ON_SCOPE_EXIT { Run->OnCue.Remove(CueHandle); };

    FGirlSaviorWeaponLoadout Loadout;
    Loadout.Slot2 = TEXT("Shotgun");
    Loadout.Slot3 = TEXT("AssaultRifle");
    TArray<FGirlSaviorResolvedWeaponSlot> Slots;
    if (!TestTrue(TEXT("Resolve the saved shotgun and rifle"), ResolveWeaponLoadout(*WeaponTable, Loadout, Slots, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    const auto FireAndResolve = [&](const FGirlSaviorResolvedWeaponSlot& Slot)
    {
        auto* Firearm = NewObject<UGirlSaviorFirearm>(Hero, Slot.Row.FirearmClass);
        Firearm->Initialize(Slot.WeaponId, Slot.Row, 41);
        FGirlSaviorWeaponShotCue Shot;
        if (!TestTrue(TEXT("Discharge the authored firearm"), Firearm->TryFire(
            {Hero, Encounter, Hero->GetActorLocation(), FVector::ForwardVector, World->GetTimeSeconds()}, Shot)))
        {
            return false;
        }
        TArray<AGirlSaviorTestProjectile*> Projectiles;
        for (TActorIterator<AGirlSaviorTestProjectile> It(World); It; ++It)
        {
            if (It->GetShotGroupId() == Shot.ShotGroupId)
            {
                Projectiles.Add(*It);
            }
        }
        TestEqual(TEXT("The discharge launches the saved number of projectiles"), Projectiles.Num(), Slot.Row.ProjectileCount);
        for (auto* Projectile : Projectiles)
        {
            // Initialize the projectile without starting encounter or enemy AI in this isolated world.
            Projectile->DispatchBeginPlay();
            Projectile->Tick(Slot.Row.MaxDistance / Slot.Row.ProjectileSpeed + 0.01f);
        }
        return true;
    };

    // TimerManager admits one tick per engine frame. Restore the editor frame counter after stepping this world.
    TGuardValue<uint64> FixtureFrame(GFrameCounter, GFrameCounter + 1);
    const auto AdvanceFrames = [&](int32 FrameCount)
    {
        for (int32 Frame = 0; Frame < FrameCount; ++Frame)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, 0.0625f);
        }
    };
    AdvanceFrames(1);
    if (!FireAndResolve(Slots[1]))
    {
        return false;
    }
    const double VolleyAt = World->GetTimeSeconds();
    TestEqual(TEXT("Three pellets remove 60 health from A"), First->GetDamageReceiver()->GetHealth(), 140.0);
    TestEqual(TEXT("The pellet on B is absorbed by its barrier"), Second->GetDamageReceiver()->GetHealth(), 200.0);
    TestEqual(TEXT("One pellet removes 20 barrier from B"), Second->GetDamageReceiver()->GetBarrier(), 20.0);
    const float SlowedWalk = BaseWalk * 0.9f;
    TestEqual(TEXT("Multiple pellets give A a single nonstacking 0.90 speed modifier"),
        First->GetCharacterMovement()->MaxWalkSpeed, SlowedWalk);
    TestEqual(TEXT("Barrier-only loss gives B the same 0.90 modifier"),
        Second->GetCharacterMovement()->MaxWalkSpeed, SlowedWalk);
    TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> SlowedEnemies;
    Run->GetSlowedEnemies(SlowedEnemies);
    TestTrue(TEXT("A late observer sees one active slow for each target, including the barrier hit"),
        SlowedEnemies.Num() == 2 && SlowedEnemies.Contains(First) && SlowedEnemies.Contains(Second));

    AdvanceFrames(16);
    TestEqual(TEXT("The rifle discharges one game second after the volley"), World->GetTimeSeconds() - VolleyAt, 1.0);
    if (!FireAndResolve(Slots[2]))
    {
        return false;
    }
    TestTrue(TEXT("The rifle hits only A and refreshes only A"), SlowStarts.Num() == 5 && SlowStarts.Last() == First
        && Second->GetDamageReceiver()->GetBarrier() == 20.0);

    const double PauseAt = World->GetTimeSeconds();
    World->GetWorldSettings()->SetPauserPlayerState(Pauser);
    ON_SCOPE_EXIT { World->GetWorldSettings()->SetPauserPlayerState(nullptr); };
    TestTrue(TEXT("The isolated world is paused"), World->IsPaused());
    AdvanceFrames(32);
    TestEqual(TEXT("Two stepped seconds of pause do not advance game time"), World->GetTimeSeconds(), PauseAt);
    TestTrue(TEXT("Pause preserves both slow timers"), SlowEnds.IsEmpty()
        && First->GetCharacterMovement()->MaxWalkSpeed == SlowedWalk
        && Second->GetCharacterMovement()->MaxWalkSpeed == SlowedWalk);
    World->GetWorldSettings()->SetPauserPlayerState(nullptr);

    AdvanceFrames(7);
    TestTrue(TEXT("Both slows are active just before the original expiry"), SlowEnds.IsEmpty());
    AdvanceFrames(2);
    TestTrue(TEXT("Only B recovers after 1.5 game seconds from the volley"), SlowEnds.Num() == 1 && SlowEnds[0] == Second
        && First->GetCharacterMovement()->MaxWalkSpeed == SlowedWalk
        && Second->GetCharacterMovement()->MaxWalkSpeed == BaseWalk);
    Run->GetSlowedEnemies(SlowedEnemies);
    TestTrue(TEXT("A late observer sees only the refreshed target after the other timer expires"),
        SlowedEnemies.Num() == 1 && SlowedEnemies.Contains(First));
    AdvanceFrames(14);
    TestEqual(TEXT("A stays slowed just before its own expiry"), First->GetCharacterMovement()->MaxWalkSpeed, SlowedWalk);
    AdvanceFrames(2);
    TestTrue(TEXT("A recovers after 2.5 game seconds from the volley with one end per enemy"),
        SlowEnds.Num() == 2 && SlowEnds[1] == First && First->GetCharacterMovement()->MaxWalkSpeed == BaseWalk);
    TestTrue(TEXT("Only natural timer expiry uses the fade reason"), SlowEndReasons.Num() == 2
        && SlowEndReasons[0] == EGirlSaviorSlowEndReason::Expired && SlowEndReasons[1] == EGirlSaviorSlowEndReason::Expired);

    FGirlSaviorDamageSpec Hit;
    Hit.SourceFaction = EGirlSaviorFaction::Hero;
    Hit.WeaponId = TEXT("AssaultRifle");
    Hit.ShotGroupId = Encounter->AllocateAttackId();
    Hit.Physical = 1.f;
    const auto CommitDamage = [&](AGirlSaviorEnemyCharacter& Target)
    {
        const auto Result = Target.GetDamageReceiver()->ResolveDamage(Hit);
        Encounter->NotifyHeroWeaponDamage(&Target, Result);
        return Result;
    };
    const auto ZeroLoss = CommitDamage(*Immune);
    TestTrue(TEXT("A fully resisted direct hit loses neither health nor barrier"),
        ZeroLoss.HealthLost == 0.0 && ZeroLoss.BarrierLost == 0.0);
    TestTrue(TEXT("The killing contact is committed"), CommitDamage(*Lethal).bKilled);
    Hit.Delivery = EGirlSaviorDamageDelivery::Area;
    TestEqual(TEXT("The area fixture commits damage"), CommitDamage(*First).HealthLost, 1.0);
    Hit.Delivery = EGirlSaviorDamageDelivery::SupportStrike;
    TestEqual(TEXT("The support strike fixture commits damage"), CommitDamage(*First).HealthLost, 1.0);
    TestEqual(TEXT("Zero loss, lethal, area, and support contacts emit no new slow"), SlowStarts.Num(), 5);

    Hit.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
    const FDelegateHandle RetireOnSlow = Run->OnCue.AddLambda([&](const FGirlSaviorSupportCue& Cue)
    {
        if (Cue.Kind == EGirlSaviorSupportCue::SlowStarted && Cue.Target.Get() == First)
        {
            Encounter->UnregisterEnemy(First);
        }
    });
    CommitDamage(*First);
    Run->OnCue.Remove(RetireOnSlow);
    CommitDamage(*Second);
    TestTrue(TEXT("Retirement during the start cue immediately clears the target"),
        SlowEnds.Num() == 3 && SlowEnds.Last() == First && SlowEndReasons.Last() == EGirlSaviorSlowEndReason::Removed
        && First->GetCharacterMovement()->MaxWalkSpeed == BaseWalk);
    Run->GetSlowedEnemies(SlowedEnemies);
    TestTrue(TEXT("Reentrant retirement cannot leave a registered slow"),
        SlowedEnemies.Num() == 1 && SlowedEnemies.Contains(Second));
    Run->Detach();
    TestTrue(TEXT("Run teardown immediately clears the remaining active target and cue"), SlowEnds.Num() == 4
        && SlowEnds.Last() == Second && SlowEndReasons.Last() == EGirlSaviorSlowEndReason::Removed
        && Second->GetCharacterMovement()->MaxWalkSpeed == BaseWalk);
    Run->GetSlowedEnemies(SlowedEnemies);
    TestTrue(TEXT("Detached runs expose no slow targets"), SlowedEnemies.IsEmpty());
    AdvanceFrames(32);
    TestEqual(TEXT("Canceled timers cannot emit another end cue"), SlowEnds.Num(), 4);

    const auto* Seal = LoadAbility(TEXT("DA_Support_GuardianSeal"));
    if (!TestNotNull(TEXT("Saved Saira seal definition"), Seal))
    {
        return false;
    }
    FGirlSaviorResolvedSupportSlot SairaSlot;
    SairaSlot.SlotIndex = 0;
    SairaSlot.ActiveAbility = Seal;
    SairaSlot.PassiveAbility = Saira;
    const TArray<FGirlSaviorResolvedSupportSlot> SairaSlots{SairaSlot};
    const FVector DamageLane(4000, 0, 100);
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(DamageLane + FVector(1000, 0, 0), FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("Saira safe pocket fixture"), Encounter->SafeArea.Get()))
    {
        return false;
    }
    const auto SpawnSairaPawn = [&](float BaseBarrier)
    {
        auto* Pawn = World->SpawnActor<AGirlSaviorCharacter>(DamageLane, FRotator::ZeroRotator, Spawn);
        FGirlSaviorVitals StartingVitals{100.f, BaseBarrier, 0.f, 1.f};
        return Pawn && Pawn->GetDamageReceiver()->InitializeVitals(StartingVitals, EGirlSaviorFaction::Hero) ? Pawn : nullptr;
    };
    const auto ExpectDeadline = [this](const TCHAR* Label, const UGirlSaviorSupportRun& Sample, double Expected)
    {
        const auto Deadline = Sample.GetBarrierRechargeEndsAt();
        TestTrue(Label, Deadline.IsSet() && FMath::IsNearlyEqual(Deadline.GetValue(), Expected, 1.e-5));
    };
    FGirlSaviorDamageSpec Injury;
    Injury.SourceFaction = EGirlSaviorFaction::Enemy;
    {
        auto* Pawn = SpawnSairaPawn(5.f);
        auto* Sample = NewObject<UGirlSaviorSupportRun>();
        ON_SCOPE_EXIT { Sample->Detach(); };
        if (!TestTrue(TEXT("Attach an uninterrupted Saira reserve fixture"), Pawn && Sample->ConfigureSlots(SairaSlots, Error)
            && Sample->Attach(*Pawn, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        auto& Vitals = *Pawn->GetDamageReceiver();
        Injury.Physical = 10.f;
        const double HitAt = World->GetTimeSeconds();
        const auto Damage = Vitals.ResolveDamage(Injury);
        TestEqual(TEXT("Uninterrupted wait starts with three out of thirteen barrier"), Damage.BarrierAfter, 3., 1.e-5);
        AdvanceFrames(95);
        ExpectDeadline(TEXT("Uninterrupted wait lasts six game seconds"), *Sample, HitAt + 6.);
        TestEqual(TEXT("The support pool stays empty for the full wait"), Vitals.GetSupportBarrier(), 0., 1.e-5);
        AdvanceFrames(3);
        TestTrue(TEXT("The timer grants eight support and leaves three base barrier"),
            FMath::IsNearlyEqual(Vitals.GetSupportBarrier(), 8., 1.e-5) && FMath::IsNearlyEqual(Vitals.GetBarrier(), 11., 1.e-5)
            && FMath::IsNearlyEqual(Vitals.GetMaxBarrier(), 13., 1.e-5) && Vitals.GetHealth() == 100.);
    }
    const auto CheckRestart = [&](float BaseBarrier, bool bRestartInDash)
    {
        auto* Pawn = SpawnSairaPawn(BaseBarrier);
        auto* Sample = NewObject<UGirlSaviorSupportRun>();
        ON_SCOPE_EXIT { Sample->Detach(); };
        if (!TestTrue(TEXT("Attach fresh Saira reserve fixture"), Pawn && Sample->ConfigureSlots(SairaSlots, Error)
            && Sample->Attach(*Pawn, Error)))
        {
            AddError(Error.ToString());
            return;
        }
        auto& Vitals = *Pawn->GetDamageReceiver();
        Encounter->BindAdmission(Vitals);
        int32 AbsorptionCues = 0;
        int32 RefillCues = 0;
        int32 Snapshots = 0;
        const auto CueHandle = Sample->OnCue.AddLambda([&](const FGirlSaviorSupportCue& Cue)
        {
            AbsorptionCues += Cue.Kind == EGirlSaviorSupportCue::BarrierChanged;
            RefillCues += Cue.Kind == EGirlSaviorSupportCue::BarrierRefilled;
        });
        const auto ChangeHandle = Sample->OnChanged.AddLambda([&] { ++Snapshots; });
        ON_SCOPE_EXIT
        {
            Sample->OnCue.Remove(CueHandle);
            Sample->OnChanged.Remove(ChangeHandle);
        };
        TestFalse(TEXT("New full reserve has no recharge deadline"), Sample->GetBarrierRechargeEndsAt().IsSet());
        const double FirstHitAt = World->GetTimeSeconds();
        Injury.Physical = BaseBarrier > 0.f ? 10.f : 8.f;
        Injury.Magical = 0.f;
        Injury.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
        TestEqual(TEXT("Opening hit spends the reserve before health"), Vitals.ResolveDamage(Injury).HealthLost, 0., 1.e-5);
        TestEqual(TEXT("Opening hit empties the reserve"), Vitals.GetSupportBarrier(), 0., 1.e-5);
        TestEqual(TEXT("Combined meter shows the remaining base only"), Vitals.GetBarrier(), BaseBarrier > 0.f ? 3. : 0., 1.e-5);
        TestEqual(TEXT("Combined meter retains the original capacity"), Vitals.GetMaxBarrier(), BaseBarrier + 8., 1.e-5);
        ExpectDeadline(TEXT("First spent reserve publishes six game seconds"), *Sample, FirstHitAt + 6.);
        TestEqual(TEXT("Spent reserve emits exactly one absorption cue"), AbsorptionCues, 1);
        TestEqual(TEXT("Barrier-only loss does not trigger Guardian Seal"), Sample->GetAbilities()[0].ActivationSequence, 0u);
        AdvanceFrames(64);

        Injury.Physical = 1.f;
        Pawn->SetActorLocation(Encounter->SafeArea->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
        TestEqual(TEXT("A real safe pocket rejects the hit"), Vitals.ResolveDamage(Injury).Outcome,
            EGirlSaviorDamageOutcome::BlockedBySafeArea);
        Pawn->SetActorLocation(DamageLane, false, nullptr, ETeleportType::TeleportPhysics);
        Injury.Physical = 0.f;
        Injury.Magical = 10.f;
        const auto Resisted = Vitals.ResolveDamage(Injury);
        TestTrue(TEXT("Fully resisted damage is admitted but loses no vitals"), Resisted.Outcome == EGirlSaviorDamageOutcome::Applied
            && Resisted.HealthLost == 0. && Resisted.BarrierLost == 0.);
        ExpectDeadline(TEXT("Ward and resisted hits leave the old deadline"), *Sample, FirstHitAt + 6.);

        Injury.Physical = 1.f;
        Injury.Magical = 0.f;
        auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Pawn->GetCharacterMovement());
        if (bRestartInDash)
        {
            Movement->DashSettings = NewObject<UGirlSaviorDashSettings>(Movement);
            Movement->BeginDash(FVector::ForwardVector * 1000.);
            TestTrue(TEXT("Dash fixture owns a live protection window"), Movement->IsDashProtected());
            TestEqual(TEXT("A direct hit during dash protection is blocked"), Vitals.ResolveDamage(Injury).Outcome,
                EGirlSaviorDamageOutcome::BlockedByDash);
            ExpectDeadline(TEXT("Dash block leaves the old deadline"), *Sample, FirstHitAt + 6.);
            Injury.Delivery = EGirlSaviorDamageDelivery::Area;
        }
        const auto Restart = Vitals.ResolveDamage(Injury);
        TestEqual(TEXT("Base-only injury spends exactly one barrier"), Restart.BarrierLost, BaseBarrier > 0.f ? 1. : 0., 1.e-5);
        TestEqual(TEXT("An allowed area hit during dash spends HP"), Restart.HealthLost, BaseBarrier > 0.f ? 0. : 1., 1.e-5);
        if (bRestartInDash)
        {
            Movement->CancelDash();
        }
        ExpectDeadline(TEXT("Any positive loss moves the deadline from +6 to +10"), *Sample, FirstHitAt + 10.);
        TestEqual(TEXT("Base-only or HP-only restart does not pulse the support ring"), AbsorptionCues, 1);
        TestEqual(TEXT("The HUD is notified of both deadline changes"), Snapshots, 2);
        AdvanceFrames(95);
        ExpectDeadline(TEXT("The replacement wait survives the old deadline"), *Sample, FirstHitAt + 10.);
        TestEqual(TEXT("Reserve remains empty one game tick before the new deadline"), Vitals.GetSupportBarrier(), 0., 1.e-5);
        AdvanceFrames(3);
        TestEqual(TEXT("The world timer restores the support reserve"), Vitals.GetSupportBarrier(), 8., 1.e-5);
        TestEqual(TEXT("World timer leaves the base pool spent"), Vitals.GetBarrier(), BaseBarrier > 0.f ? 10. : 8., 1.e-5);
        TestFalse(TEXT("A completed refill clears the published wait"), Sample->GetBarrierRechargeEndsAt().IsSet());
        TestEqual(TEXT("Exactly one refill cue is emitted"), RefillCues, 1);
    };
    CheckRestart(5.f, false);
    CheckRestart(0.f, true);

    for (const bool bOverdue : {false, true})
    {
        auto* OldPawn = SpawnSairaPawn(5.f);
        auto* NewPawn = SpawnSairaPawn(5.f);
        auto* Sample = NewObject<UGirlSaviorSupportRun>();
        ON_SCOPE_EXIT { Sample->Detach(); };
        if (!TestTrue(TEXT("Attach the rebind fixture to its first pawn"), OldPawn && NewPawn
            && Sample->ConfigureSlots(SairaSlots, Error) && Sample->Attach(*OldPawn, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        Injury.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
        Injury.Physical = 3.f;
        const double Deadline = World->GetTimeSeconds() + 6.;
        OldPawn->GetDamageReceiver()->ResolveDamage(Injury);
        TestEqual(TEXT("Small hit leaves five reserve"), OldPawn->GetDamageReceiver()->GetSupportBarrier(), 5., 1.e-5);
        TestEqual(TEXT("Small hit leaves ten combined"), OldPawn->GetDamageReceiver()->GetBarrier(), 10., 1.e-5);
        ExpectDeadline(TEXT("Small hit publishes the same six-second wait"), *Sample, Deadline);
        AdvanceFrames(16);
        Sample->Detach();
        TestFalse(TEXT("Detached run hides the deadline"), Sample->GetBarrierRechargeEndsAt().IsSet());
        TestEqual(TEXT("The formerly bound pawn has only the base pool"),
            OldPawn->GetDamageReceiver()->GetBarrier(), 5., 1.e-5);
        AdvanceFrames(bOverdue ? 82 : 48);
        if (!TestTrue(TEXT("Install the same run on the replacement pawn"), Sample->Attach(*NewPawn, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        auto& NewReceiver = *NewPawn->GetDamageReceiver();
        TestEqual(TEXT("The first rebound value is correct before any timer tick"), NewReceiver.GetSupportBarrier(),
            bOverdue ? 8. : 5., 1.e-5);
        if (bOverdue)
        {
            TestFalse(TEXT("Overdue rebind publishes no wait"), Sample->GetBarrierRechargeEndsAt().IsSet());
        }
        else
        {
            ExpectDeadline(TEXT("Early rebind preserves the deadline"), *Sample, Deadline);
            Sample->SetSuspended(true);
            World->GetWorldSettings()->SetPauserPlayerState(Pauser);
            const double PausedAt = World->GetTimeSeconds();
            AdvanceFrames(112);
            TestEqual(TEXT("Paused world fails to advance the game clock"), World->GetTimeSeconds(), PausedAt);
            ExpectDeadline(TEXT("Recoverable extraction pause preserves the wait"), *Sample, Deadline);
            TestEqual(TEXT("Recoverable extraction pause preserves the reserve"), NewReceiver.GetSupportBarrier(), 5., 1.e-5);
            World->GetWorldSettings()->SetPauserPlayerState(nullptr);
            AdvanceFrames(34);
            Sample->SetSuspended(false);
            TestEqual(TEXT("An elapsed game-time deadline cannot be lost while dispatch is suspended"),
                NewReceiver.GetSupportBarrier(), 8., 1.e-5);
            TestFalse(TEXT("Resume sees the completed refill immediately"), Sample->GetBarrierRechargeEndsAt().IsSet());
        }
    }
    return true;
}

#endif
