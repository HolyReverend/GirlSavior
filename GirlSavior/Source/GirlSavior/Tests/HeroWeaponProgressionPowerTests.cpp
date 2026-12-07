#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireSchedule.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonSerializer.h"
#include "Weapons/GirlSaviorFirearm.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorPowerWitness, Log, All);

namespace
{
    constexpr int32 RifleSeed = 912;
    constexpr int32 DpsCycles = 10;
    constexpr int32 ClearShotLimit = 100;
    constexpr double PowerProbeTargetDistanceCm = 240.0;
    constexpr double GroupPitchCm = 25.25;
    constexpr float ClearTargetHealth = 30.f;
    constexpr float DpsTargetHealth = 10000.f;
    constexpr float IncomingHitDamage = 20.f;
    constexpr double FlightStepSeconds = 1.0 / 240.0;
    constexpr double ProposedShotgunIntervalSeconds = 2.26;
    constexpr double HealthIRankMultiplier = 1.05;
    constexpr double ModelDamageMultiplier = 1.15;
    constexpr double ModelRateMultiplier = 1.10;
    constexpr double ModelHealthMultiplier = 1.15;
    constexpr double ModelResistancePoints = 0.10;
    constexpr double ModelWalkMultiplier = 1.10;
    constexpr double DamageCeiling = 1.40;
    constexpr double EffectiveHealthCeiling = 1.29;
    constexpr double WalkCeiling = 1.10;
    constexpr double IndexCeiling = 2.0;
    constexpr double CeilingTolerance = 1.e-6;
    const FVector PowerProbeShooterOrigin(0, 0, 100);
    const FName WeaponIds[] = {TEXT("Pistol"), TEXT("Shotgun"), TEXT("AssaultRifle")};

    struct FPowerTarget
    {
        AActor* Actor = nullptr;
        UBoxComponent* Collision = nullptr;
        UGirlSaviorDamageReceiverComponent* Vitals = nullptr;
    };

    struct FPowerShot
    {
        double TimeSeconds = 0.0;
        double DeadlineSeconds = 0.0;
        double ProjectileSpeedCmPerSecond = 0.0;
        FName WeaponId;
        int32 ProjectileCount = 0;
        double HealthLost = 0.0;
        TSet<int32> TargetsHit;
        TArray<TSharedPtr<FJsonValue>> Hits;
    };

    struct FPowerRun
    {
        TArray<FPowerShot> Shots;
        TOptional<double> FirstKillSeconds;
        TOptional<double> ClearSeconds;
        double PeakContactDamage = 0.0;
        int32 FirstKillShot = INDEX_NONE;
        bool bPistolBlockedBeforeShotgunDeadline = false;
        int32 TargetsKilled = 0;
    };

    void TickPowerProjectiles(TArray<TWeakObjectPtr<AGirlSaviorTestProjectile>>& Projectiles, double DurationSeconds)
    {
        for (double ElapsedSeconds = 0.0; ElapsedSeconds < DurationSeconds && !Projectiles.IsEmpty();)
        {
            const double StepSeconds = FMath::Min(FlightStepSeconds, DurationSeconds - ElapsedSeconds);
            for (const auto& Projectile : Projectiles)
            {
                if (Projectile.IsValid())
                {
                    Projectile->Tick(static_cast<float>(StepSeconds));
                }
            }
            Projectiles.RemoveAll([](const auto& Projectile) { return !Projectile.IsValid(); });
            ElapsedSeconds += StepSeconds;
        }
    }

    void SetOptionalNumber(FJsonObject& Json, const FString& Field, const TOptional<double>& Value)
    {
        if (Value.IsSet())
        {
            Json.SetNumberField(Field, Value.GetValue());
        }
        else
        {
            Json.SetField(Field, MakeShared<FJsonValueNull>());
        }
    }

    TArray<TSharedPtr<FJsonValue>> MakeShotRecords(const FPowerRun& Run)
    {
        TArray<TSharedPtr<FJsonValue>> Records;
        for (const FPowerShot& Shot : Run.Shots)
        {
            const auto Json = MakeShared<FJsonObject>();
            Json->SetStringField(TEXT("weapon"), Shot.WeaponId.ToString());
            Json->SetNumberField(TEXT("shot_seconds"), Shot.TimeSeconds);
            Json->SetNumberField(TEXT("committed_deadline_seconds"), Shot.DeadlineSeconds);
            Json->SetNumberField(TEXT("projectiles_launched"), Shot.ProjectileCount);
            Json->SetNumberField(TEXT("distinct_targets_hit"), Shot.TargetsHit.Num());
            Json->SetNumberField(TEXT("health_lost"), Shot.HealthLost);
            Json->SetArrayField(TEXT("hits"), Shot.Hits);
            Records.Add(MakeShared<FJsonValueObject>(Json));
        }
        return Records;
    }

    double EffectiveHealth(double MaxHealth, double Resistance)
    {
        return MaxHealth / (1.0 - Resistance);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPermanentPowerTest,
    "GirlSavior.Progression.Combat.PermanentPower",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGirlSaviorPermanentPowerTest::RunTest(const FString& Parameters)
{
    const auto* WeaponTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    const auto* HeroClass = LoadClass<AGirlSaviorCharacter>(nullptr,
        TEXT("/Game/Blueprints/Combat/BP_CombatCharacter.BP_CombatCharacter_C"));
    const auto* HeroDefaults = HeroClass ? HeroClass->GetDefaultObject<AGirlSaviorCharacter>() : nullptr;
    if (!TestNotNull(TEXT("Saved DT_Weapons"), WeaponTable)
        || !TestNotNull(TEXT("Saved combat hero defaults"), HeroDefaults)
        || !TestNotNull(TEXT("Saved combat hero vitals"), HeroDefaults->CombatVitals.Get()))
    {
        return false;
    }
    const auto* Walk = CastChecked<UGirlSaviorCharacterMovementComponent>(HeroDefaults->GetCharacterMovement());
    const double AuthoredWalkSpeedCmPerSecond = Walk->GetExpeditionWalkSpeed();
    const FGirlSaviorVitals AuthoredVitals = HeroDefaults->CombatVitals->GetVitals();
    FGirlSaviorWeaponLoadout Loadout;
    Loadout.Slot2 = WeaponIds[1];
    Loadout.Slot3 = WeaponIds[2];
    TArray<FGirlSaviorResolvedWeaponSlot> Slots;
    FText Error;
    if (!ResolveWeaponLoadout(*WeaponTable, Loadout, Slots, Error))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Witness records the shipping Shotgun interval"), 1.0 / Slots[1].Row.ShotsPerSecond, 0.70, 1.e-6);
    const auto& Pistol = Slots[0].Row;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Power witness world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Shooter = World->SpawnActor<AGirlSaviorCharacter>(PowerProbeShooterOrigin, FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Power witness encounter"), Encounter) || !TestNotNull(TEXT("Power witness shooter"), Shooter))
    {
        return false;
    }
    Encounter->RunState = EGirlSaviorRunState::Active;
    const auto Evidence = MakeShared<FJsonObject>();
    Evidence->SetStringField(TEXT("test"), TEXT("GirlSavior.Progression.Combat.PermanentPower"));
    Evidence->SetStringField(TEXT("scope"), TEXT("Native headless control: static undefended targets, no movement, support, expedition cards, enemy AI or viewport input."));
    Evidence->SetStringField(TEXT("clock"), TEXT("Production shared schedule at exact deadlines; native projectile sweep substeps; impacts timed from swept distance/speed."));
    Evidence->SetStringField(TEXT("aim"), TEXT("Aim at living target nearest center, stable left-to-right tie break; one broad target for single-target all-hit control."));
    Evidence->SetNumberField(TEXT("rifle_seed"), RifleSeed);
    Evidence->SetNumberField(TEXT("target_center_x_cm"), PowerProbeTargetDistanceCm);
    Evidence->SetNumberField(TEXT("group_pitch_cm"), GroupPitchCm);
    Evidence->SetNumberField(TEXT("clear_target_hp"), ClearTargetHealth);
    Evidence->SetNumberField(TEXT("dps_target_hp"), DpsTargetHealth);
    Evidence->SetNumberField(TEXT("cycle_count"), DpsCycles);
    Evidence->SetNumberField(TEXT("projectile_max_substep_seconds"), FlightStepSeconds);
    Evidence->SetNumberField(TEXT("incoming_raw_hit_damage"), IncomingHitDamage);
    Evidence->SetBoolField(TEXT("support_enabled"), false);
    Evidence->SetBoolField(TEXT("expedition_cards_enabled"), false);

    const auto Measure = [&](const FGirlSaviorWeaponRow& OpeningRow, FName OpeningWeapon, int32 TargetCount,
        bool bSwitchAfterFirst, bool bClearTargets, FPowerRun& Out)
    {
        TArray<FPowerTarget> Targets;
        TArray<TWeakObjectPtr<AGirlSaviorTestProjectile>> Projectiles;
        TMap<int64, int32> ShotIndices;
        const auto ProjectileRegistration = Encounter->OnProjectileRegistered.AddLambda(
            [&](AGirlSaviorTestProjectile& Projectile) { Projectiles.Add(&Projectile); });
        ON_SCOPE_EXIT
        {
            Encounter->OnProjectileRegistered.Remove(ProjectileRegistration);
            for (const auto& Projectile : Projectiles)
            {
                if (Projectile.IsValid())
                {
                    Projectile->Destroy();
                }
            }
            for (const FPowerTarget& Target : Targets)
            {
                Target.Actor->Destroy();
            }
        };
        for (int32 Index = 0; Index < TargetCount; ++Index)
        {
            auto* Actor = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Actor);
            Box->InitBoxExtent(FVector(4.0, TargetCount == 1 ? 60.0 : 10.0, 35.0));
            Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Box->SetCollisionResponseToAllChannels(ECR_Ignore);
            Box->SetCollisionResponseToChannel(GirlSaviorCombatChannels::HeroProjectile, ECR_Block);
            Actor->SetRootComponent(Box);
            Box->RegisterComponent();
            Actor->SetActorLocation(PowerProbeShooterOrigin
                + FVector(PowerProbeTargetDistanceCm, (Index - (TargetCount - 1) / 2) * GroupPitchCm, 0));
            auto* Vitals = NewObject<UGirlSaviorDamageReceiverComponent>(Actor);
            Actor->AddInstanceComponent(Vitals);
            Vitals->RegisterComponent();
            Targets.Add({Actor, Box, Vitals});
            FGirlSaviorVitals Settings;
            Settings.MaxHealth = bClearTargets ? ClearTargetHealth : DpsTargetHealth;
            if (!TestTrue(TEXT("Initialize a static undefended damage target"), Vitals->InitializeVitals(Settings, EGirlSaviorFaction::Enemy)))
            {
                return false;
            }
            Encounter->BindAdmission(*Vitals);
            Vitals->OnTestDamageResolved.AddLambda([&, Index, Box](const FGirlSaviorDamageResult& Result)
            {
                const int32* ShotIndex = ShotIndices.Find(Result.Spec.ShotGroupId);
                const auto* Projectile = Cast<AGirlSaviorTestProjectile>(Result.Spec.Causer.Get());
                if (!TestTrue(TEXT("Damage is admitted from a registered live shot and real swept contact"),
                    ShotIndex && Projectile && Result.Spec.bHasContact && Result.Outcome == EGirlSaviorDamageOutcome::Applied))
                {
                    return;
                }
                FPowerShot& Shot = Out.Shots[*ShotIndex];
                const double ContactDistanceCm = Projectile->GetDistanceTraveled();
                const double ImpactSeconds = Shot.TimeSeconds + ContactDistanceCm / Shot.ProjectileSpeedCmPerSecond;
                const double ExpectedFullDamage = Shot.WeaponId == OpeningWeapon
                    ? OpeningRow.DamagePerProjectile : Pistol.DamagePerProjectile;
                TestEqual(TEXT("Each admitted impact is within full-damage range"), double(Result.Spec.Physical), ExpectedFullDamage, 1.e-5);
                Shot.HealthLost += Result.HealthLost;
                Shot.TargetsHit.Add(Index);
                Out.PeakContactDamage = FMath::Max(Out.PeakContactDamage, double(Result.Spec.Physical));
                const auto Hit = MakeShared<FJsonObject>();
                Hit->SetNumberField(TEXT("target"), Index + 1);
                Hit->SetNumberField(TEXT("impact_seconds"), ImpactSeconds);
                Hit->SetNumberField(TEXT("travel_cm"), ContactDistanceCm);
                Hit->SetNumberField(TEXT("raw_damage"), Result.Spec.Physical);
                Hit->SetNumberField(TEXT("health_lost"), Result.HealthLost);
                Hit->SetBoolField(TEXT("killed"), Result.bKilled);
                Shot.Hits.Add(MakeShared<FJsonValueObject>(Hit));
                if (Result.bKilled)
                {
                    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    if (!Out.FirstKillSeconds.IsSet() || ImpactSeconds < Out.FirstKillSeconds.GetValue())
                    {
                        Out.FirstKillSeconds = ImpactSeconds;
                        Out.FirstKillShot = *ShotIndex + 1;
                    }
                    Out.ClearSeconds = FMath::Max(Out.ClearSeconds.Get(0.0), ImpactSeconds);
                    ++Out.TargetsKilled;
                }
            });
        }

        auto* Weapon = NewObject<UGirlSaviorFirearm>(Shooter, OpeningRow.FirearmClass);
        Weapon->Initialize(OpeningWeapon, OpeningRow, RifleSeed);
        // Use the same input-edge/deadline schedule as the fire component, at exact game-clock times.
        FGirlSaviorFireSchedule Schedule;
        Schedule.Press(0.0);
        double NowSeconds = 0.0;
        for (int32 Cycle = 0; Cycle < (bClearTargets ? ClearShotLimit : DpsCycles); ++Cycle)
        {
            const double ShotTimeSeconds = Schedule.GetNextShotGameTime();
            TickPowerProjectiles(Projectiles, ShotTimeSeconds - NowSeconds);
            NowSeconds = ShotTimeSeconds;
            const FPowerTarget* AimTarget = nullptr;
            for (const FPowerTarget& Target : Targets)
            {
                if (Target.Vitals->IsAlive() && (!AimTarget
                    || FMath::Abs(Target.Actor->GetActorLocation().Y) < FMath::Abs(AimTarget->Actor->GetActorLocation().Y)))
                {
                    AimTarget = &Target;
                }
            }
            if (!AimTarget)
            {
                break;
            }

            const auto& Row = Weapon->GetDefinition();
            const FVector Aim = AimTarget->Actor->GetActorLocation() - PowerProbeShooterOrigin;
            FGirlSaviorWeaponShotCue Cue;
            const int32 PreviousProjectileCount = Projectiles.Num();
            if (!TestTrue(TEXT("Every scheduled discharge creates its native projectiles"),
                Schedule.ConsumeDue(ShotTimeSeconds)
                    && Weapon->TryFire({Shooter, Encounter, PowerProbeShooterOrigin, Aim, ShotTimeSeconds}, Cue)))
            {
                return false;
            }
            Schedule.Launched(ShotTimeSeconds, Row.ShotsPerSecond);
            const int32 LaunchedCount = Projectiles.Num() - PreviousProjectileCount;
            TestEqual(TEXT("All configured projectiles were registered"), LaunchedCount, Row.ProjectileCount);
            ShotIndices.Add(Cue.ShotGroupId, Out.Shots.Num());
            FPowerShot& Shot = Out.Shots.AddDefaulted_GetRef();
            Shot.TimeSeconds = ShotTimeSeconds;
            Shot.DeadlineSeconds = Schedule.GetNextShotGameTime();
            Shot.ProjectileSpeedCmPerSecond = Row.ProjectileSpeed;
            Shot.WeaponId = Cue.WeaponId;
            Shot.ProjectileCount = LaunchedCount;
            if (bSwitchAfterFirst && Cycle == 0)
            {
                Schedule.Cancel();
                Weapon = NewObject<UGirlSaviorFirearm>(Shooter, Pistol.FirearmClass);
                Weapon->Initialize(WeaponIds[0], Pistol, RifleSeed);
                Schedule.Press(ShotTimeSeconds);
                Out.bPistolBlockedBeforeShotgunDeadline = !Schedule.ConsumeDue(Shot.DeadlineSeconds - 1.e-6);
                TestTrue(TEXT("An immediate Pistol switch still pays the whole Shotgun cycle"),
                    Out.bPistolBlockedBeforeShotgunDeadline && Schedule.GetNextShotGameTime() == Shot.DeadlineSeconds);
            }
        }

        if (bClearTargets)
        {
            return TestEqual(TEXT("The finite-health targets are all cleared within the shot limit"), Out.TargetsKilled, TargetCount);
        }
        const double WindowSeconds = Schedule.GetNextShotGameTime();
        TickPowerProjectiles(Projectiles, WindowSeconds - NowSeconds);
        return TestTrue(TEXT("Every fixed-window discharge completed inside the paid cycles, with healthy targets remaining"),
            Projectiles.IsEmpty() && Out.Shots.Num() == DpsCycles && Out.TargetsKilled == 0);
    };

    TArray<TSharedPtr<FJsonValue>> WeaponRecords;
    const auto RecordWeapon = [&](const TCHAR* Label, const FGirlSaviorWeaponRow& Row, FName WeaponId, int32 TargetCount,
        bool bSwitchAfterFirst, double& OutDamagePerSecond)
    {
        FPowerRun Cycles;
        FPowerRun Clear;
        if (!Measure(Row, WeaponId, TargetCount, bSwitchAfterFirst, false, Cycles)
            || !Measure(Row, WeaponId, TargetCount, bSwitchAfterFirst, true, Clear))
        {
            return false;
        }
        const double ElapsedSeconds = Cycles.Shots.Last().DeadlineSeconds;
        double Damage = 0.0;
        for (const FPowerShot& Shot : Cycles.Shots)
        {
            Damage += Shot.HealthLost;
        }
        OutDamagePerSecond = Damage / ElapsedSeconds;
        TestTrue(TEXT("The fixture registers damage and observes a complete clear"), Damage > 0.0
            && Clear.FirstKillSeconds.IsSet() && Clear.ClearSeconds.IsSet());
        if (WeaponId == WeaponIds[1])
        {
            TestTrue(TEXT("The opening Shotgun volley contacts all pellets in the configured standard geometry"),
                Cycles.Shots[0].Hits.Num() == Row.ProjectileCount);
            TestEqual(TEXT("Shotgun pellets reach distinct group targets"),
                Cycles.Shots[0].TargetsHit.Num(), FMath::Min(TargetCount, Row.ProjectileCount));
        }
        const auto Json = MakeShared<FJsonObject>();
        Json->SetStringField(TEXT("case"), Label);
        Json->SetStringField(TEXT("weapon"), WeaponId.ToString());
        Json->SetNumberField(TEXT("targets"), TargetCount);
        Json->SetNumberField(TEXT("full_damage_range_cm"), Row.FullDamageDistance);
        Json->SetNumberField(TEXT("raw_damage_per_projectile"), Row.DamagePerProjectile);
        Json->SetNumberField(TEXT("configured_shots_per_second"), Row.ShotsPerSecond);
        Json->SetNumberField(TEXT("opening_measured_interval_seconds"), Cycles.Shots[1].TimeSeconds - Cycles.Shots[0].TimeSeconds);
        Json->SetNumberField(TEXT("elapsed_paid_cycle_seconds"), ElapsedSeconds);
        Json->SetNumberField(TEXT("actual_health_lost"), Damage);
        Json->SetNumberField(TEXT("actual_damage_per_second"), OutDamagePerSecond);
        Json->SetNumberField(TEXT("one_projectile_kill_max_undefended_hp"), Cycles.PeakContactDamage);
        Json->SetNumberField(TEXT("opening_discharge_peak_damage_to_one_target"), [&]()
        {
            TMap<int32, double> DamageByTarget;
            double PeakDamage = 0.0;
            for (const auto& HitValue : Cycles.Shots[0].Hits)
            {
                const auto& Hit = HitValue->AsObject();
                double& TargetDamage = DamageByTarget.FindOrAdd(static_cast<int32>(Hit->GetNumberField(TEXT("target"))));
                TargetDamage += Hit->GetNumberField(TEXT("health_lost"));
                PeakDamage = FMath::Max(PeakDamage, TargetDamage);
            }
            return PeakDamage;
        }());
        Json->SetNumberField(TEXT("shot_to_first_kill"), Clear.FirstKillShot);
        Json->SetNumberField(TEXT("discharges_before_clear_observed"), Clear.Shots.Num());
        SetOptionalNumber(*Json, TEXT("time_to_first_kill_seconds"), Clear.FirstKillSeconds);
        SetOptionalNumber(*Json, TEXT("time_to_clear_seconds"), Clear.ClearSeconds);
        Json->SetBoolField(TEXT("switch_after_first"), bSwitchAfterFirst);
        if (bSwitchAfterFirst)
        {
            Json->SetNumberField(TEXT("first_pistol_shot_seconds"), Cycles.Shots[1].TimeSeconds);
            Json->SetBoolField(TEXT("pistol_blocked_before_shotgun_deadline"), Cycles.bPistolBlockedBeforeShotgunDeadline);
            TestEqual(TEXT("The next actual discharge after a switch is Pistol"), Cycles.Shots[1].WeaponId, WeaponIds[0]);
        }
        Json->SetArrayField(TEXT("cycle_shots"), MakeShotRecords(Cycles));
        Json->SetArrayField(TEXT("clear_shots"), MakeShotRecords(Clear));
        WeaponRecords.Add(MakeShared<FJsonValueObject>(Json));
        UE_LOG(LogGirlSaviorPowerWitness, Display,
            TEXT("[16E Power] case=%s weapon=%s targets=%d damage=%.6f cycle_seconds=%.9f dps=%.6f opening_interval=%.9f first_kill=%.6f clear=%.6f"),
            Label, *WeaponId.ToString(), TargetCount, Damage, ElapsedSeconds, OutDamagePerSecond,
            Cycles.Shots[1].TimeSeconds, Clear.FirstKillSeconds.Get(-1.0), Clear.ClearSeconds.Get(-1.0));
        return true;
    };

    FGirlSaviorWeaponRow ProposedShotgun = Slots[1].Row;
    ProposedShotgun.ShotsPerSecond = static_cast<float>(1.0 / ProposedShotgunIntervalSeconds);
    FGirlSaviorWeaponRow PurchasedPistol = Pistol;
    PurchasedPistol.DamagePerProjectile *= 1.05f;
    double BaselineDps[2][3]{};
    double ProposedShotgunDps[2]{};
    double PurchasedPistolDps[2]{};
    double AuthoredSwitchDps[2]{};
    double ProposedSwitchDps[2]{};
    for (int32 Fixture = 0; Fixture < 2; ++Fixture)
    {
        const int32 TargetCount = Fixture == 0 ? 1 : 5;
        for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
        {
            if (!RecordWeapon(TEXT("AuthoredRankZero"), Slots[SlotIndex].Row, Slots[SlotIndex].WeaponId,
                TargetCount, false, BaselineDps[Fixture][SlotIndex]))
            {
                return false;
            }
        }
        if (!RecordWeapon(TEXT("IsolatedShotgun226"), ProposedShotgun, WeaponIds[1], TargetCount, false, ProposedShotgunDps[Fixture])
            || !RecordWeapon(TEXT("AuthoredShotgun070Switch"), Slots[1].Row, WeaponIds[1], TargetCount, true, AuthoredSwitchDps[Fixture])
            || !RecordWeapon(TEXT("IsolatedShotgun226Switch"), ProposedShotgun, WeaponIds[1], TargetCount, true, ProposedSwitchDps[Fixture])
            || !RecordWeapon(TEXT("IsolatedDamageI"), PurchasedPistol, WeaponIds[0], TargetCount, false, PurchasedPistolDps[Fixture]))
        {
            return false;
        }
        TestEqual(TEXT("The Pistol reference hits once per paid cycle"),
            BaselineDps[Fixture][0], double(Pistol.DamagePerProjectile) * Pistol.ShotsPerSecond, 1.e-6);
        TestEqual(TEXT("Damage I raises actual Pistol damage without changing its cadence"),
            PurchasedPistolDps[Fixture] / BaselineDps[Fixture][0], 1.05, 1.e-6);
    }
    FGirlSaviorWeaponRow ControlPistol = Pistol;
    ControlPistol.DamagePerProjectile = 20.f;
    FGirlSaviorWeaponRow PurchasedControlPistol = ControlPistol;
    PurchasedControlPistol.DamagePerProjectile = 21.f;
    double ControlDps = 0.0;
    double PurchasedControlDps = 0.0;
    if (!RecordWeapon(TEXT("Controlled20Damage"), ControlPistol, WeaponIds[0], 1, false, ControlDps)
        || !RecordWeapon(TEXT("Controlled21Damage"), PurchasedControlPistol, WeaponIds[0], 1, false, PurchasedControlDps))
    {
        return false;
    }
    TestEqual(TEXT("16D power control repeats the 20 to 21 actual contact change"), PurchasedControlDps / ControlDps, 1.05, 1.e-6);
    Evidence->SetArrayField(TEXT("weapon_runs"), WeaponRecords);

    TArray<TSharedPtr<FJsonValue>> IncomingRecords;
    const auto MeasureIncoming = [&](const TCHAR* Label, const FGirlSaviorVitals& Settings, double HealthMultiplier, bool bMagical)
    {
        const FVector HeroLocation(0, 500, 100);
        FActorSpawnParameters SpawnParameters;
        SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(HeroLocation, FRotator::ZeroRotator, SpawnParameters);
        auto* EnemySource = World->SpawnActor<AActor>();
        auto* Receiver = Hero->GetDamageReceiver();
        Hero->GetCapsuleComponent()->SetCollisionResponseToChannel(GirlSaviorCombatChannels::EnemyProjectile, ECR_Block);
        ON_SCOPE_EXIT
        {
            Hero->Destroy();
            EnemySource->Destroy();
        };
        if (!TestTrue(TEXT("Initialize the hero damage threshold fixture"), Receiver->InitializeVitals(Settings,
            EGirlSaviorFaction::Hero, HealthMultiplier)))
        {
            return 0;
        }
        Encounter->BindAdmission(*Receiver);
        FGirlSaviorProjectileLaunch Launch;
        Launch.Radius = 6.f;
        Launch.Speed = 2000.f;
        Launch.MaxDistance = 400.f;
        Launch.Damage.Origin = HeroLocation + FVector(240, 0, 0);
        Launch.Damage.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
        Launch.Damage.SourceFaction = EGirlSaviorFaction::Enemy;
        Launch.Damage.Instigator = EnemySource;
        Launch.Damage.Physical = bMagical ? 0.f : IncomingHitDamage;
        Launch.Damage.Magical = bMagical ? IncomingHitDamage : 0.f;
        int32 Hits = 0;
        double FirstHealthLost = 0.0;
        while (Receiver->IsAlive() && Hits < 100)
        {
            Launch.Damage.AttackId = Encounter->AllocateAttackId();
            if (!TestTrue(TEXT("Incoming projectile acquires the encounter attack slot"),
                Encounter->TryAcquireDangerousAttack(Launch.Damage.AttackId, *EnemySource)))
            {
                return 0;
            }
            const double Before = Receiver->GetHealth() + Receiver->GetBarrier();
            auto* Projectile = AGirlSaviorTestProjectile::SpawnCombatProjectile(*World, AGirlSaviorTestProjectile::StaticClass(),
                EnemySource, -FVector::ForwardVector, Launch, *Encounter, EnemySource);
            if (!TestNotNull(TEXT("Incoming hero-threshold projectile"), Projectile))
            {
                Encounter->ReleaseDangerousAttack(Launch.Damage.AttackId, *EnemySource);
                return 0;
            }
            TArray<TWeakObjectPtr<AGirlSaviorTestProjectile>> Projectiles{Projectile};
            TickPowerProjectiles(Projectiles, 0.25);
            if (!TestTrue(TEXT("The incoming contact damages the hero and releases the attack slot"),
                Projectiles.IsEmpty() && Receiver->GetHealth() + Receiver->GetBarrier() < Before && !Encounter->HasDangerousAttack()))
            {
                if (IsValid(Projectile))
                {
                    Projectile->Destroy();
                }
                return 0;
            }
            if (Hits == 0)
            {
                FirstHealthLost = Receiver->GetMaxHealth() - Receiver->GetHealth();
            }
            ++Hits;
        }
        TestFalse(TEXT("The hero defeat threshold is witnessed by lethal damage"), Receiver->IsAlive());
        const auto Json = MakeShared<FJsonObject>();
        Json->SetStringField(TEXT("case"), Label);
        Json->SetStringField(TEXT("type"), bMagical ? TEXT("magical") : TEXT("physical"));
        Json->SetNumberField(TEXT("base_max_hp"), Receiver->GetBaseMaxHealth());
        Json->SetNumberField(TEXT("max_hp"), Receiver->GetMaxHealth());
        Json->SetNumberField(TEXT("initial_barrier"), Receiver->GetInitialBarrier());
        Json->SetNumberField(TEXT("first_hit_health_lost"), FirstHealthLost);
        Json->SetNumberField(TEXT("hits_to_defeat"), Hits);
        IncomingRecords.Add(MakeShared<FJsonValueObject>(Json));
        UE_LOG(LogGirlSaviorPowerWitness, Display, TEXT("[16E Power] incoming=%s type=%s max_hp=%.6f hits_to_defeat=%d"),
            Label, bMagical ? TEXT("magical") : TEXT("physical"), Receiver->GetMaxHealth(), Hits);
        return Hits;
    };

    const FGirlSaviorVitals ControlVitals;
    TestEqual(TEXT("Five 20-damage contacts defeat the controlled 100 HP hero"),
        MeasureIncoming(TEXT("Controlled100Health"), ControlVitals, 1.0, false), 5);
    TestEqual(TEXT("Six 20-damage contacts defeat the controlled 105 HP hero"),
        MeasureIncoming(TEXT("Controlled105Health"), ControlVitals, HealthIRankMultiplier, false), 6);
    for (bool bMagical : {false, true})
    {
        MeasureIncoming(TEXT("AuthoredRankZero"), AuthoredVitals, 1.0, bMagical);
        MeasureIncoming(TEXT("IsolatedHealthI"), AuthoredVitals, HealthIRankMultiplier, bMagical);
    }
    Evidence->SetArrayField(TEXT("incoming_runs"), IncomingRecords);

    if (!TestTrue(TEXT("Authored vitals and walk speed support finite effective-health ratios"),
        AuthoredVitals.PhysicalResistance + ModelResistancePoints < 1.0
        && AuthoredVitals.MagicalResistance + ModelResistancePoints < 1.0 && AuthoredWalkSpeedCmPerSecond > 0.0))
    {
        return false;
    }
    Evidence->SetNumberField(TEXT("authored_max_hp"), AuthoredVitals.MaxHealth);
    Evidence->SetNumberField(TEXT("authored_physical_resistance"), AuthoredVitals.PhysicalResistance);
    Evidence->SetNumberField(TEXT("authored_magical_resistance"), AuthoredVitals.MagicalResistance);
    Evidence->SetNumberField(TEXT("authored_walk_cm_per_second"), AuthoredWalkSpeedCmPerSecond);
    const double ModelHealth = AuthoredVitals.MaxHealth * ModelHealthMultiplier;
    const double ModelWalkCmPerSecond = AuthoredWalkSpeedCmPerSecond * ModelWalkMultiplier;
    const double ModelPhysicalRatio = EffectiveHealth(ModelHealth, AuthoredVitals.PhysicalResistance + ModelResistancePoints)
        / EffectiveHealth(AuthoredVitals.MaxHealth, AuthoredVitals.PhysicalResistance);
    const double ModelMagicalRatio = EffectiveHealth(ModelHealth, AuthoredVitals.MagicalResistance + ModelResistancePoints)
        / EffectiveHealth(AuthoredVitals.MaxHealth, AuthoredVitals.MagicalResistance);
    const double WalkRatio = ModelWalkCmPerSecond / AuthoredWalkSpeedCmPerSecond;
    TArray<TSharedPtr<FJsonValue>> ModelRecords;
    const auto RecordComparison = [&](const TCHAR* Label, FName WeaponId, double SingleDps, double GroupDps,
        double DamageScale, double RateScale, double PhysicalRatio, double MagicalRatio, double MovementRatio)
    {
        const double SingleRatio = SingleDps * DamageScale * RateScale / BaselineDps[0][0];
        const double GroupRatio = GroupDps * DamageScale * RateScale / BaselineDps[1][0];
        const double DamageRatio = FMath::Max(SingleRatio, GroupRatio);
        const double HealthRatio = FMath::Max(PhysicalRatio, MagicalRatio);
        const double Index = DamageRatio * HealthRatio * MovementRatio;
        const auto Json = MakeShared<FJsonObject>();
        Json->SetStringField(TEXT("case"), Label);
        Json->SetStringField(TEXT("weapon"), WeaponId.ToString());
        Json->SetNumberField(TEXT("single_measured_base_dps"), SingleDps);
        Json->SetNumberField(TEXT("group_measured_base_dps"), GroupDps);
        Json->SetNumberField(TEXT("single_pistol_reference_dps"), BaselineDps[0][0]);
        Json->SetNumberField(TEXT("group_pistol_reference_dps"), BaselineDps[1][0]);
        Json->SetNumberField(TEXT("additional_damage_scale"), DamageScale);
        Json->SetNumberField(TEXT("additional_fire_rate_scale"), RateScale);
        Json->SetNumberField(TEXT("single_damage_ratio"), SingleRatio);
        Json->SetNumberField(TEXT("group_damage_ratio"), GroupRatio);
        Json->SetNumberField(TEXT("larger_damage_ratio"), DamageRatio);
        Json->SetNumberField(TEXT("physical_effective_health_ratio"), PhysicalRatio);
        Json->SetNumberField(TEXT("magical_effective_health_ratio"), MagicalRatio);
        Json->SetNumberField(TEXT("larger_effective_health_ratio"), HealthRatio);
        Json->SetNumberField(TEXT("ordinary_movement_ratio"), MovementRatio);
        Json->SetNumberField(TEXT("power_index"), Index);
        Json->SetBoolField(TEXT("damage_within_1_40"), DamageRatio <= DamageCeiling + CeilingTolerance);
        Json->SetBoolField(TEXT("effective_health_within_1_29"), HealthRatio <= EffectiveHealthCeiling + CeilingTolerance);
        Json->SetBoolField(TEXT("movement_within_1_10"), MovementRatio <= WalkCeiling + CeilingTolerance);
        Json->SetBoolField(TEXT("power_index_within_2"), Index <= IndexCeiling + CeilingTolerance);
        ModelRecords.Add(MakeShared<FJsonValueObject>(Json));
        UE_LOG(LogGirlSaviorPowerWitness, Display,
            TEXT("[16E Power] comparison=%s weapon=%s damage=%.6f effective_health=%.6f ordinary_movement=%.6f index=%.6f x2=%s"),
            Label, *WeaponId.ToString(), DamageRatio, HealthRatio, MovementRatio, Index, Index <= IndexCeiling + CeilingTolerance ? TEXT("within") : TEXT("exceeds"));
    };
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        RecordComparison(TEXT("MeasuredRankZero"), Slots[SlotIndex].WeaponId,
            BaselineDps[0][SlotIndex], BaselineDps[1][SlotIndex], 1.0, 1.0, 1.0, 1.0, 1.0);
        RecordComparison(TEXT("ModeledMaxRanksWithAuthoredWeapon"), Slots[SlotIndex].WeaponId,
            BaselineDps[0][SlotIndex], BaselineDps[1][SlotIndex], ModelDamageMultiplier, ModelRateMultiplier,
            ModelPhysicalRatio, ModelMagicalRatio, WalkRatio);
    }
    RecordComparison(TEXT("MeasuredDamageIHealthI"), WeaponIds[0], PurchasedPistolDps[0], PurchasedPistolDps[1],
        1.0, 1.0, HealthIRankMultiplier, HealthIRankMultiplier, 1.0);
    RecordComparison(TEXT("MeasuredIsolatedShotgun226"), WeaponIds[1], ProposedShotgunDps[0], ProposedShotgunDps[1],
        1.0, 1.0, 1.0, 1.0, 1.0);
    RecordComparison(TEXT("MeasuredAuthoredShotgun070Switch"), WeaponIds[1], AuthoredSwitchDps[0], AuthoredSwitchDps[1],
        1.0, 1.0, 1.0, 1.0, 1.0);
    RecordComparison(TEXT("MeasuredIsolatedShotgun226Switch"), WeaponIds[1], ProposedSwitchDps[0], ProposedSwitchDps[1],
        1.0, 1.0, 1.0, 1.0, 1.0);
    RecordComparison(TEXT("ModeledMaxRanksWithIsolatedShotgun226"), WeaponIds[1], ProposedShotgunDps[0], ProposedShotgunDps[1],
        ModelDamageMultiplier, ModelRateMultiplier, ModelPhysicalRatio, ModelMagicalRatio, WalkRatio);
    Evidence->SetStringField(TEXT("max_rank_model_scope"), TEXT("Scale actual measured baseline DPS by documented damage and cadence ranks at unchanged contact rates. Effective HP excludes barrier and uses documented resistance points. Ordinary walk speed scales the authored baseline; no movement or max-rank gameplay was executed."));
    Evidence->SetNumberField(TEXT("model_resistance_points_per_type"), ModelResistancePoints);
    Evidence->SetNumberField(TEXT("model_max_hp"), ModelHealth);
    Evidence->SetNumberField(TEXT("model_walk_cm_per_second"), ModelWalkCmPerSecond);
    Evidence->SetArrayField(TEXT("power_comparisons"), ModelRecords);

    TestEqual(TEXT("The saved Shotgun row remains unchanged"),
        WeaponTable->FindRow<FGirlSaviorWeaponRow>(WeaponIds[1], TEXT("PowerWitness"))->ShotsPerSecond, Slots[1].Row.ShotsPerSecond);
    Evidence->SetBoolField(TEXT("witness_assertions_passed"), !HasAnyErrors());
    const FString MetricsPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),
        TEXT("HeroWeaponProgression/16E/Evidence/PowerModel/Metrics.json")));
    FString JsonText;
    const auto Writer = TJsonWriterFactory<>::Create(&JsonText);
    if (!TestTrue(TEXT("Write the complete portable permanent-power evidence"),
        FJsonSerializer::Serialize(Evidence, Writer)
        && IFileManager::Get().MakeDirectory(*FPaths::GetPath(MetricsPath), true)
        && FFileHelper::SaveStringToFile(JsonText, *MetricsPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)))
    {
        return false;
    }
    if (HasAnyErrors())
    {
        UE_LOG(LogGirlSaviorPowerWitness, Display, TEXT("[16E Power] FAILED Metrics=%s"), *MetricsPath);
        return false;
    }
    UE_LOG(LogGirlSaviorPowerWitness, Display, TEXT("[16E Power] COMPLETE Metrics=%s"), *MetricsPath);
    return true;
}

#endif
