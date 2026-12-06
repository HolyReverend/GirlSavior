#if WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorFireSchedule.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "Support/GirlSaviorSupportTypes.h"
#include "Weapons/GirlSaviorAssaultRifle.h"
#include "Weapons/GirlSaviorShotgun.h"

// Use the production hooks so a failed preparation can be retried without spawning actors.
class FGirlSaviorWeaponCombatTestAccess
{
public:
    static FGirlSaviorPreparedDischarge Prepare(const UGirlSaviorFirearm& Firearm, double Now, FVector AimDirection)
    {
        FGirlSaviorWeaponFireContext Context;
        Context.AimDirection = AimDirection;
        Context.Now = Now;
        FGirlSaviorPreparedDischarge Discharge;
        Firearm.BuildShotDirections(Context, Discharge);
        return Discharge;
    }

    static void Commit(UGirlSaviorFirearm& Firearm, const FGirlSaviorPreparedDischarge& Discharge, double Now)
    {
        Firearm.OnShotCommitted(Discharge, Now);
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorShotgunFanTest, "GirlSavior.Weapons.Combat.ShotgunFan",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorShotgunFanTest::RunTest(const FString& Parameters)
{
    auto* Shotgun = NewObject<UGirlSaviorShotgun>();
    FGirlSaviorWeaponRow Row;
    Row.ProjectileCount = 5;
    Row.PelletStepDegrees = 6.f;
    FText Error;
    TestTrue(TEXT("Shotgun accepts five evenly spaced pellets"), Shotgun->ValidateBehavior(Row, Error));
    Shotgun->Initialize(TEXT("Shotgun"), Row);

    const FVector Aim = FVector::RightVector;
    const auto Discharge = FGirlSaviorWeaponCombatTestAccess::Prepare(*Shotgun, 0.0, Aim);
    const double ExpectedOffsets[] = {-12.0, -6.0, 0.0, 6.0, 12.0};
    if (!TestEqual(TEXT("Five pellets share one centered fan"), Discharge.Directions.Num(), 5))
    {
        return false;
    }
    for (int32 Index = 0; Index < 5; ++Index)
    {
        const FVector Expected = Aim.RotateAngleAxis(ExpectedOffsets[Index], FVector::UpVector);
        TestTrue(FString::Printf(TEXT("Pellet %d has the correct unit direction"), Index),
            Discharge.Directions[Index].Equals(Expected, 1.e-6));
    }
    Row.ProjectileCount = 4;
    TestFalse(TEXT("An even pellet count cannot have a center pellet"), Shotgun->ValidateBehavior(Row, Error));
    Row.ProjectileCount = 5;
    Row.PelletStepDegrees = 0.f;
    TestFalse(TEXT("A fan needs a positive step"), Shotgun->ValidateBehavior(Row, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRifleSpreadTest, "GirlSavior.Weapons.Combat.RifleSpread",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRifleSpreadTest::RunTest(const FString& Parameters)
{
    auto* Rifle = NewObject<UGirlSaviorAssaultRifle>();
    FGirlSaviorWeaponRow Row;
    Row.TightShotCount = 3;
    Row.TightSpreadDegrees = 1.f;
    Row.SustainedSpreadDegrees = 4.f;
    Row.SpreadResetSeconds = 0.30f;
    FText Error;
    TestTrue(TEXT("Rifle accepts the authored spread series"), Rifle->ValidateBehavior(Row, Error));

    constexpr int32 Seed = 912;
    const float ExpectedSpreads[] = {1.f, 1.f, 1.f, 4.f, 1.f};
    for (const double Interval : {0.125, 0.125 / 1.06})
    {
        Rifle->Initialize(TEXT("AssaultRifle"), Row, Seed);
        FRandomStream ExpectedStream(Seed);
        const double ShotTimes[] = {0.0, Interval, 2.0 * Interval, 3.0 * Interval,
            3.0 * Interval + double(Row.SpreadResetSeconds)};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(ShotTimes); ++Index)
        {
            const double Now = ShotTimes[Index];
            const auto Rejected = FGirlSaviorWeaponCombatTestAccess::Prepare(*Rifle, Now, FVector::ForwardVector);
            const auto Accepted = FGirlSaviorWeaponCombatTestAccess::Prepare(*Rifle, Now, FVector::ForwardVector);
            if (!TestEqual(TEXT("Rifle prepares one projectile"), Accepted.Directions.Num(), 1)
                || !TestEqual(TEXT("The rejected attempt also prepared one projectile"), Rejected.Directions.Num(), 1))
            {
                return false;
            }

            TestTrue(TEXT("An uncommitted attempt leaves the random sample and burst state available"),
                Accepted.Directions[0].Equals(Rejected.Directions[0], 1.e-6));
            const float Spread = ExpectedSpreads[Index];
            const FVector Expected = FVector::ForwardVector.RotateAngleAxis(
                ExpectedStream.FRandRange(-Spread, Spread), FVector::UpVector);
            TestTrue(FString::Printf(TEXT("Shot %d at interval %.6f uses the expected spread and stream position"),
                Index + 1, Interval), Accepted.Directions[0].Equals(Expected, 1.e-6));
            FGirlSaviorWeaponCombatTestAccess::Commit(*Rifle, Accepted, Now);
        }
    }

    Row.SustainedSpreadDegrees = 0.5f;
    TestFalse(TEXT("Sustained spread cannot be narrower than tight spread"), Rifle->ValidateBehavior(Row, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponSwitchScheduleTest, "GirlSavior.Weapons.Combat.SwitchSchedule",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponSwitchScheduleTest::RunTest(const FString& Parameters)
{
    FGirlSaviorFireSchedule Schedule;
    Schedule.Press(0.0);
    TestTrue(TEXT("First shot can launch"), Schedule.ConsumeDue(0.0));
    Schedule.Launched(0.0, 4.0);

    Schedule.Cancel();
    Schedule.Press(0.125);
    TestFalse(TEXT("Repressing after a switch cannot bypass the committed deadline"), Schedule.ConsumeDue(0.125));
    TestTrue(TEXT("Fresh held press can fire at the original deadline"), Schedule.ConsumeDue(0.25));

    Schedule.Launched(0.25, 8.0);
    Schedule.Release();
    Schedule.Press(0.375);
    Schedule.Release();
    Schedule.Cancel();
    TestFalse(TEXT("Switch cancels a ready tap before the same-frame tick"), Schedule.ConsumeDue(0.375));

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Weapon schedule fixture world"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>();
    const auto* WeaponTable = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    FGirlSaviorResolvedSupportSlot Ida;
    Ida.SlotIndex = 0;
    Ida.PassiveAbility = LoadObject<UGirlSaviorSupportAbilityDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_Support_MechanismOverdrive.DA_Support_MechanismOverdrive"));
    Ida.ActiveAbility = LoadObject<UGirlSaviorSupportAbilityDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_Support_RuneTurret.DA_Support_RuneTurret"));
    if (!TestNotNull(TEXT("Weapon schedule fixture hero"), Hero)
        || !TestNotNull(TEXT("Saved weapon table"), WeaponTable)
        || !TestNotNull(TEXT("Saved Mechanism Overdrive"), Ida.PassiveAbility.Get())
        || !TestNotNull(TEXT("Saved Rune Turret"), Ida.ActiveAbility.Get()))
    {
        return false;
    }

    auto* Fire = Hero->GetFireComponent();
    auto* IdaRun = NewObject<UGirlSaviorSupportRun>(Hero);
    ON_SCOPE_EXIT
    {
        if (IdaRun->IsDispatchOpen())
        {
            IdaRun->Detach();
        }
    };
    FText Error;
    FGirlSaviorWeaponLoadout Loadout;
    Loadout.Slot2 = TEXT("Shotgun");
    Loadout.Slot3 = TEXT("AssaultRifle");
    TArray<FGirlSaviorResolvedWeaponSlot> Slots;
    if (!ResolveWeaponLoadout(*WeaponTable, Loadout, Slots, Error)
        || !Fire->ConfigureExpeditionWeapons(Slots, 0, Error)
        || !IdaRun->ConfigureSlots(MakeArrayView(&Ida, 1), Error)
        || !IdaRun->Attach(*Hero, Error))
    {
        AddError(Error.ToString());
        return false;
    }

    double IdaRates[FGirlSaviorWeaponLoadout::SlotCount]{};
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        if (!Fire->ConfigureExpeditionWeapons(Slots, SlotIndex, Error, true))
        {
            AddError(Error.ToString());
            return false;
        }
        IdaRates[SlotIndex] = Fire->GetEffectiveShotsPerSecond();
    }
    IdaRun->Detach();
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        if (!Fire->ConfigureExpeditionWeapons(Slots, SlotIndex, Error, true))
        {
            AddError(Error.ToString());
            return false;
        }
        const FName WeaponId = Slots[SlotIndex].WeaponId;
        const double ControlRate = Fire->GetEffectiveShotsPerSecond();
        const double ExpectedControlInterval = 1.0 / Slots[SlotIndex].Row.ShotsPerSecond;
        FGirlSaviorFireSchedule Control;
        FGirlSaviorFireSchedule Boosted;
        Control.Launched(0.0, ControlRate);
        Boosted.Launched(0.0, IdaRates[SlotIndex]);
        TestTrue(FString::Printf(TEXT("%s uses the saved interval without Ida"), *WeaponId.ToString()),
            FMath::IsNearlyEqual(Control.GetNextShotGameTime(), ExpectedControlInterval, 1.e-6));
        TestTrue(FString::Printf(TEXT("%s interval is divided by 1.06 with Ida"), *WeaponId.ToString()),
            FMath::IsNearlyEqual(Boosted.GetNextShotGameTime(), ExpectedControlInterval / 1.06, 1.e-6));
        AddInfo(FString::Printf(TEXT("%s intervals without/with Ida: %.6f / %.6f s"), *WeaponId.ToString(),
            Control.GetNextShotGameTime(), Boosted.GetNextShotGameTime()));
    }

    FGirlSaviorFireSchedule IdaSchedule;
    IdaSchedule.Press(0.0);
    TestTrue(TEXT("Ida shotgun can start a fresh series"), IdaSchedule.ConsumeDue(0.0));
    IdaSchedule.Launched(0.0, IdaRates[1]);
    const double ShotgunDeadline = IdaSchedule.GetNextShotGameTime();
    TestTrue(TEXT("The 0.70-second shotgun interval commits at approximately 0.660377 seconds with Ida"),
        FMath::IsNearlyEqual(ShotgunDeadline, 0.70 / 1.06, 1.e-6));

    // The slot change and pause both cancel input without changing the already-paid game-time deadline.
    IdaSchedule.Cancel();
    TestFalse(TEXT("The old held shotgun press is cleared at the pistol's first eligible tick"),
        IdaSchedule.ConsumeDue(ShotgunDeadline));

    FGirlSaviorFireSchedule Released = IdaSchedule;
    Released.Press(0.20);
    Released.Release();
    TestFalse(TEXT("A fresh pistol tap released before readiness does not fire"), Released.ConsumeDue(ShotgunDeadline));

    FGirlSaviorFireSchedule Held = IdaSchedule;
    Held.Press(0.20);
    TestFalse(TEXT("A held pistol press still respects the shotgun deadline"), Held.ConsumeDue(ShotgunDeadline - 0.001));
    TestTrue(TEXT("The fresh held pistol press fires exactly at the shotgun deadline"), Held.ConsumeDue(ShotgunDeadline));

    IdaSchedule.Press(0.20);
    IdaSchedule.Cancel();
    TestEqual(TEXT("Pause input cancellation preserves the shotgun deadline"),
        IdaSchedule.GetNextShotGameTime(), ShotgunDeadline);
    TestFalse(TEXT("The frozen game time remains too early for a shot"), IdaSchedule.ConsumeDue(0.20));
    IdaSchedule.Press(0.30);
    constexpr double DelayedPistolTime = 0.78;
    TestTrue(TEXT("A fresh held press fires on the first delayed update"), IdaSchedule.ConsumeDue(DelayedPistolTime));
    IdaSchedule.Launched(DelayedPistolTime, IdaRates[0]);
    TestFalse(TEXT("A repeated delayed update does not produce a second shot"), IdaSchedule.ConsumeDue(DelayedPistolTime));
    TestTrue(TEXT("The next deadline uses the pistol interval from actual discharge"),
        FMath::IsNearlyEqual(IdaSchedule.GetNextShotGameTime(), DelayedPistolTime + 0.25 / 1.06, 1.e-6));
    AddInfo(FString::Printf(TEXT("Switch schedule shotgun deadline %.6f s, pistol sample %.6f s, next deadline %.6f s"),
        ShotgunDeadline, DelayedPistolTime, IdaSchedule.GetNextShotGameTime()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponCheckpointRestoreTest, "GirlSavior.Weapons.Combat.CheckpointRestore",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponCheckpointRestoreTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Weapon checkpoint fixture world"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>();
    const auto* WeaponTable = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    if (!TestNotNull(TEXT("Weapon checkpoint fixture hero"), Hero)
        || !TestNotNull(TEXT("Saved weapon table"), WeaponTable))
    {
        return false;
    }

    auto* Fire = Hero->GetFireComponent();
    FGirlSaviorWeaponLoadout Loadout;
    Loadout.Slot2 = TEXT("AssaultRifle");
    FText Error;
    TArray<FGirlSaviorResolvedWeaponSlot> RestoredSlots;
    FGirlSaviorExpeditionCheckpointHero Saved;
    constexpr double Now = 10.0;
    if (!TestTrue(TEXT("Equip the saved pistol and rifle"), ResolveWeaponLoadout(*WeaponTable, Loadout, RestoredSlots, Error)
        && Fire->ConfigureExpeditionWeapons(RestoredSlots, 0, Error))
        || !TestTrue(TEXT("Capture the equipped checkpoint"), Fire->CaptureCheckpointWeapons(Saved, Now)))
    {
        return false;
    }
    Saved.WeaponSlots[0].FireCooldownSeconds = 0.25;
    if (!TestTrue(TEXT("Restore the original pistol with a paid cooldown"),
        Fire->TryRestoreCheckpointWeapons(Saved, Now, RestoredSlots, Error)))
    {
        return false;
    }

    int32 Notifications = 0;
    int32 NotifiedSlot = INDEX_NONE;
    double NotifiedDeadline = 0.0;
    float NotifiedRifleDamage = 0.f;
    constexpr int32 RifleSlotIndex = 1;
    const FDelegateHandle Subscription = Fire->OnWeaponChanged.AddLambda([&](int32 SlotIndex)
    {
        ++Notifications;
        NotifiedSlot = SlotIndex;
        NotifiedDeadline = Fire->GetNextShotGameTime();
        NotifiedRifleDamage = RestoredSlots[RifleSlotIndex].Row.DamagePerProjectile;
    });
    ON_SCOPE_EXIT { Fire->OnWeaponChanged.Remove(Subscription); };

    const float PreviousRifleDamage = RestoredSlots[RifleSlotIndex].Row.DamagePerProjectile;
    Saved.ActiveWeaponSlot = RifleSlotIndex;
    auto& SavedRifle = Saved.WeaponSlots[RifleSlotIndex];
    SavedRifle.DamagePerProjectile = PreviousRifleDamage + 1.f;
    SavedRifle.FireCooldownSeconds = 0.5;
    SavedRifle.ShotsInBurst = SavedRifle.TightShotCount + 1;
    TestFalse(TEXT("Reject a rifle burst exceeding its checkpoint limit"),
        Fire->TryRestoreCheckpointWeapons(Saved, Now, RestoredSlots, Error));
    TestEqual(TEXT("A rejected restore keeps the pistol active"), Fire->GetActiveWeaponSlot(), 0);
    TestEqual(TEXT("A rejected restore preserves the paid deadline"), Fire->GetNextShotGameTime(), Now + 0.25);
    TestEqual(TEXT("A rejected restore publishes no weapon change"), Notifications, 0);
    TestEqual(TEXT("A rejected restore keeps the output slots"),
        RestoredSlots[RifleSlotIndex].Row.DamagePerProjectile, PreviousRifleDamage);
    FGirlSaviorExpeditionCheckpointHero LiveAfterRejection;
    if (TestTrue(TEXT("Capture the live weapons after rejection"), Fire->CaptureCheckpointWeapons(LiveAfterRejection, Now)))
    {
        TestEqual(TEXT("A rejected restore keeps live rifle tuning"),
            LiveAfterRejection.WeaponSlots[RifleSlotIndex].DamagePerProjectile, static_cast<double>(PreviousRifleDamage));
    }

    Notifications = 0;
    SavedRifle.ShotsInBurst = 1;
    SavedRifle.SpreadResetRemainingSeconds = SavedRifle.SpreadResetSeconds;
    if (!TestTrue(TEXT("Restore the same checkpoint with a valid burst"),
        Fire->TryRestoreCheckpointWeapons(Saved, Now, RestoredSlots, Error)))
    {
        return false;
    }
    TestEqual(TEXT("A successful restore publishes one weapon change"), Notifications, 1);
    TestEqual(TEXT("The notification identifies the restored rifle slot"), NotifiedSlot, RifleSlotIndex);
    TestEqual(TEXT("The notification sees the restored cooldown"), NotifiedDeadline, Now + 0.5);
    TestEqual(TEXT("The notification sees the restored output tuning"), NotifiedRifleDamage,
        static_cast<float>(SavedRifle.DamagePerProjectile));
    TestEqual(TEXT("The restored rifle is active"), Fire->GetActiveWeaponSlot(), RifleSlotIndex);
    TestEqual(TEXT("A successful restore returns the saved rifle tuning"),
        RestoredSlots[RifleSlotIndex].Row.DamagePerProjectile, static_cast<float>(SavedRifle.DamagePerProjectile));
    FGirlSaviorExpeditionCheckpointHero LiveAfterSuccess;
    if (TestTrue(TEXT("Capture the live weapons after successful restore"), Fire->CaptureCheckpointWeapons(LiveAfterSuccess, Now)))
    {
        TestEqual(TEXT("The live rifle retains the saved burst"), LiveAfterSuccess.WeaponSlots[RifleSlotIndex].ShotsInBurst, 1);
        TestEqual(TEXT("The live rifle retains the saved random state"),
            LiveAfterSuccess.WeaponSlots[RifleSlotIndex].RandomSeed, SavedRifle.RandomSeed);
    }
    return true;
}

#endif
