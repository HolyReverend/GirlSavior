#if WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "CoreGlobals.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Math/ScaleMatrix.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportActiveEffects.h"
#include "Support/GirlSaviorSupportTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSupportSealTest, "GirlSavior.Support.GuardianSeal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSupportSealTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Support fixture world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>();
    if (!TestNotNull(TEXT("Support fixture hero"), Hero))
    {
        return false;
    }
    auto* Receiver = Hero->GetDamageReceiver();
    FGirlSaviorVitals Vitals;
    Vitals.MaxHealth = 100.0;
    Vitals.InitialBarrier = 0.0;
    if (!TestTrue(TEXT("Initialize hero vitals"), Receiver->InitializeVitals(Vitals, EGirlSaviorFaction::Hero)))
    {
        return false;
    }

    auto* Run = NewObject<UGirlSaviorSupportRun>();
    auto* Seal = NewObject<UGirlSaviorSupportAbilityDefinition>(Run);
    Seal->AbilityId = TEXT("GuardianSeal");
    Seal->Effects.Add(NewObject<UGirlSaviorGuardianSealEffectDefinition>(Seal));
    auto* Barrier = NewObject<UGirlSaviorSupportAbilityDefinition>(Run);
    Barrier->AbilityId = TEXT("TravelersBarrier");
    auto* BarrierEffect = NewObject<UGirlSaviorRechargeBarrierEffectDefinition>(Barrier);
    BarrierEffect->HealthFraction = 0.08f;
    BarrierEffect->RechargeDelaySeconds = 6.f;
    Barrier->Effects.Add(BarrierEffect);
    FGirlSaviorResolvedSupportSlot Slot;
    Slot.SlotIndex = 1;
    Slot.ActiveAbility = Seal;
    Slot.PassiveAbility = Barrier;
    FText Error;
    const TArray<FGirlSaviorResolvedSupportSlot> Slots{Slot};
    if (!TestTrue(TEXT("Configure and attach one resolved heroine in the second slot"),
        Run->ConfigureSlots(Slots, Error) && Run->Attach(*Hero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    ON_SCOPE_EXIT { Run->Detach(); };
    FGirlSaviorDamageSpec Hit;
    Hit.SourceFaction = EGirlSaviorFaction::Enemy;
    Hit.Physical = 8.f;
    TestTrue(TEXT("The first hit only spends the support barrier"),
        FMath::IsNearlyZero(Receiver->ResolveDamage(Hit).HealthLost, 1.e-5));
    TestEqual(TEXT("Barrier-only hit does not activate seal"), Run->GetAbilities()[0].ActivationSequence, 0u);
    Hit.Physical = 40.f;
    TestTrue(TEXT("Triggering hit spends the full 40 health"),
        FMath::IsNearlyEqual(Receiver->ResolveDamage(Hit).HealthLost, 40.0, 1.e-5));
    TestEqual(TEXT("Threshold hit activates once"), Run->GetAbilities()[0].ActivationSequence, 1u);
    Hit.Physical = 20.f;
    TestEqual(TEXT("A subsequent hit in the same frame loses 15 health"), Receiver->ResolveDamage(Hit).HealthLost, 15.0);
    Run->Detach();
    TestEqual(TEXT("Detach removes the mitigation grant"), Receiver->ResolveDamage(Hit).HealthLost, 20.0);

    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    TGuardValue<uint64> FixtureFrame(GFrameCounter, GFrameCounter + 1);
    const auto AdvanceTo = [&](UGirlSaviorSupportRun& Sample, double TargetTime)
    {
        for (int32 Frame = 0; Frame < 224 && World->GetTimeSeconds() < TargetTime; ++Frame)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, 0.0625f);
            Sample.Advance(*Encounter, World->GetTimeSeconds());
        }
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* TimedHero = World->SpawnActor<AGirlSaviorCharacter>(FVector(400, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* TimedRun = NewObject<UGirlSaviorSupportRun>();
    ON_SCOPE_EXIT { TimedRun->Detach(); };
    if (!TestTrue(TEXT("Attach a fresh timed seal and barrier"),
        TimedHero && TimedHero->GetDamageReceiver()->InitializeVitals(Vitals, EGirlSaviorFaction::Hero)
        && TimedRun->ConfigureSlots(Slots, Error) && TimedRun->Attach(*TimedHero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    auto& TimedReceiver = *TimedHero->GetDamageReceiver();
    Hit.Physical = 48.f;
    const double TriggerTime = World->GetTimeSeconds();
    const auto OpeningHit = TimedReceiver.ResolveDamage(Hit);
    TestEqual(TEXT("One threshold hit consumes Saira's reserve"), OpeningHit.BarrierLost, 8.0, 1.e-5);
    TestEqual(TEXT("That same hit leaves exactly sixty health"), OpeningHit.HealthAfter, 60.0, 1.e-5);
    TestEqual(TEXT("That same hit activates the seal"), TimedRun->GetAbilities()[0].ActivationSequence, 1u);
    TestEqual(TEXT("The seal ends two game seconds after the activating hit"),
        TimedRun->GetAbilities()[0].ActiveEndsAt, TriggerTime + 2.0);
    TestEqual(TEXT("The seal is ready fourteen game seconds after the activating hit"),
        TimedRun->GetAbilities()[0].CooldownEndsAt, TriggerTime + 14.0);
    Hit.Physical = 20.f;
    TestEqual(TEXT("The second hit in the same frame uses the newly applied seal"), TimedReceiver.ResolveDamage(Hit).HealthLost, 15.0);
    AdvanceTo(*TimedRun, TriggerTime + 2.0);
    TestEqual(TEXT("Fixture reaches the exact seal expiry"), World->GetTimeSeconds(), TriggerTime + 2.0);
    TestEqual(TEXT("The exact expiry removes the multiplier"), TimedReceiver.ResolveDamage(Hit).HealthLost, 20.0);
    TestEqual(TEXT("The expired seal clears its active state"), TimedRun->GetAbilities()[0].ActiveEndsAt, 0.0);
    AdvanceTo(*TimedRun, TriggerTime + 14.0);
    TestEqual(TEXT("Fixture reaches the exact seal readiness"), World->GetTimeSeconds(), TriggerTime + 14.0);
    TestEqual(TEXT("Readiness at low HP is idle"), TimedRun->GetAbilities()[0].ActivationSequence, 1u);
    TestEqual(TEXT("The actual support timer has refilled by seal readiness"), TimedReceiver.GetSupportBarrier(), 8.0, 1.e-5);
    Hit.Physical = 9.f;
    TestTrue(TEXT("A new injury while already below the threshold reactivates the seal"),
        TimedReceiver.ResolveDamage(Hit).HealthLost > 0.0 && TimedRun->GetAbilities()[0].ActivationSequence == 2u);

    const auto CheckOpeningHit = [&](const TCHAR* Label, const FGirlSaviorVitals& StartingVitals,
        float Physical, float Magical, bool bKilled, uint32 ExpectedActivation, double ExpectedHealth)
    {
        auto* SampleHero = World->SpawnActor<AGirlSaviorCharacter>(FVector(800, 0, 100), FRotator::ZeroRotator, Spawn);
        auto* SampleRun = NewObject<UGirlSaviorSupportRun>();
        ON_SCOPE_EXIT { SampleRun->Detach(); };
        if (!TestTrue(Label, SampleHero
            && SampleHero->GetDamageReceiver()->InitializeVitals(StartingVitals, EGirlSaviorFaction::Hero)
            && SampleRun->ConfigureSlots(Slots, Error) && SampleRun->Attach(*SampleHero, Error)))
        {
            AddError(Error.ToString());
            return;
        }
        auto& SampleReceiver = *SampleHero->GetDamageReceiver();
        Hit.Physical = Physical;
        Hit.Magical = Magical;
        const auto Result = SampleReceiver.ResolveDamage(Hit);
        TestEqual(Label, Result.HealthAfter, ExpectedHealth, 1.e-5);
        TestEqual(Label, Result.bKilled, bKilled);
        TestEqual(Label, SampleRun->GetAbilities()[0].ActivationSequence, ExpectedActivation);
        if (StartingVitals.PhysicalResistance > 0.0)
        {
            TestEqual(TEXT("Mixed damage first consumes the full combined barrier"), Result.BarrierLost, 13.0, 1.e-5);
            Hit.Physical = 20.f;
            Hit.Magical = 40.f;
            TestEqual(TEXT("Mixed resisted damage loses fifteen HP with the seal"),
                SampleReceiver.ResolveDamage(Hit).HealthLost, 15.0, 1.e-5);
        }
    };
    CheckOpeningHit(TEXT("An injury leaving 61 HP keeps seal ready"), Vitals, 47.f, 0.f, false, 0u, 61.0);
    CheckOpeningHit(TEXT("An injury leaving 59 HP activates seal"), Vitals, 49.f, 0.f, false, 1u, 59.0);
    CheckOpeningHit(TEXT("A lethal hit cannot activate seal"), Vitals, 108.f, 0.f, true, 0u, 0.0);
    CheckOpeningHit(TEXT("Mixed resisted threshold hit activating seal"), {100.f, 5.f, 0.5f, 0.75f},
        66.f, 80.f, false, 1u, 60.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSupportBarrierUpgradeTest, "GirlSavior.Support.BarrierAfterFortress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSupportBarrierUpgradeTest::RunTest(const FString& Parameters)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Barrier fixture world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    FGirlSaviorVitals Vitals;
    Vitals.MaxHealth = 100.0;
    Vitals.InitialBarrier = 5.0;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const auto SpawnHero = [&](double X)
    {
        auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(X, 0, 100), FRotator::ZeroRotator, Spawn);
        return Hero && Hero->GetDamageReceiver()->InitializeVitals(Vitals, EGirlSaviorFaction::Hero) ? Hero : nullptr;
    };
    auto* OldHero = SpawnHero(0.0);
    auto* NewHero = SpawnHero(400.0);
    if (!TestNotNull(TEXT("Starting pawn"), OldHero) || !TestNotNull(TEXT("Replacement pawn"), NewHero))
    {
        return false;
    }
    auto& OldReceiver = *OldHero->GetDamageReceiver();
    auto& NewReceiver = *NewHero->GetDamageReceiver();
    auto* Run = NewObject<UGirlSaviorSupportRun>();
    ON_SCOPE_EXIT { Run->Detach(); };
    auto* Seal = NewObject<UGirlSaviorSupportAbilityDefinition>(Run);
    Seal->AbilityId = TEXT("GuardianSeal");
    Seal->Effects.Add(NewObject<UGirlSaviorGuardianSealEffectDefinition>(Seal));
    auto* Barrier = NewObject<UGirlSaviorSupportAbilityDefinition>(Run);
    Barrier->AbilityId = TEXT("TravelersBarrier");
    auto* BarrierEffect = NewObject<UGirlSaviorRechargeBarrierEffectDefinition>(Barrier);
    BarrierEffect->HealthFraction = 0.08f;
    BarrierEffect->RechargeDelaySeconds = 6.f;
    Barrier->Effects.Add(BarrierEffect);
    FGirlSaviorResolvedSupportSlot Slot;
    Slot.SlotIndex = 0;
    Slot.HeroineId = TEXT("Saira");
    Slot.ActiveAbility = Seal;
    Slot.PassiveAbility = Barrier;
    const TArray<FGirlSaviorResolvedSupportSlot> Slots{Slot};
    FText Error;
    if (!TestTrue(TEXT("Attach Saira at 100 maximum health"),
        Run->ConfigureSlots(Slots, Error) && Run->Attach(*OldHero, Error))
        || !TestTrue(TEXT("Apply Fortress to the current pawn"), OldReceiver.TrySetExpeditionVitalsBonuses(3.0, 0.0, true))
        || !TestTrue(TEXT("Bind Fortress to the replacement pawn"), NewReceiver.TrySetExpeditionVitalsBonuses(3.0, 0.0, false)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Fortress leaves the full installed capacity alone"), OldReceiver.GetSupportBarrierCapacity(), 8.0, 1.e-5);
    TestEqual(TEXT("Fortress leaves the installed reserve alone"), OldReceiver.GetSupportBarrier(), 8.0, 1.e-5);
    TestFalse(TEXT("Fortress leaves a full reserve without a countdown"), Run->GetBarrierRechargeEndsAt().IsSet());
    Run->Detach();
    if (!TestTrue(TEXT("Rebind a full reserve after Fortress"), Run->Attach(*OldHero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Full reserve rebind retains capacity"), OldReceiver.GetSupportBarrierCapacity(), 8.0, 1.e-5);
    TestEqual(TEXT("Full reserve rebind stays full"), OldReceiver.GetSupportBarrier(), 8.0, 1.e-5);
    TestFalse(TEXT("Full reserve rebind leaves no phantom countdown"), Run->GetBarrierRechargeEndsAt().IsSet());

    FGirlSaviorDamageSpec Hit;
    Hit.SourceFaction = EGirlSaviorFaction::Enemy;
    Hit.Physical = 3.f;
    TestEqual(TEXT("The opening hit spends only support reserve"), OldReceiver.ResolveDamage(Hit).SupportBarrierLost, 3.0, 1.e-5);
    const double Deadline = World->GetTimeSeconds() + BarrierEffect->RechargeDelaySeconds;
    TestEqual(TEXT("The hit schedules the original six-second countdown"), Run->GetBarrierRechargeEndsAt().Get(0.0), Deadline);
    Run->Detach();
    TestEqual(TEXT("The replaced pawn retains only its ordinary barrier"), OldReceiver.GetBarrier(), 5.0);
    if (!TestTrue(TEXT("Transfer a partially spent reserve before recharge"), Run->Attach(*NewHero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Replacement preserves the old capacity"), NewReceiver.GetSupportBarrierCapacity(), 8.0, 1.e-5);
    TestEqual(TEXT("Replacement preserves the spent reserve"), NewReceiver.GetSupportBarrier(), 5.0, 1.e-5);
    TestEqual(TEXT("Replacement preserves the original deadline"), Run->GetBarrierRechargeEndsAt().Get(0.0), Deadline);

    int32 BarrierChanges = 0;
    const FDelegateHandle BarrierChanged = NewReceiver.OnBarrierChanged.AddLambda([&BarrierChanges] { ++BarrierChanges; });
    ON_SCOPE_EXIT { NewReceiver.OnBarrierChanged.Remove(BarrierChanged); };
    TGuardValue<uint64> FixtureFrame(GFrameCounter, GFrameCounter + 1);
    const auto AdvancePast = [&](double Time)
    {
        for (int32 Frame = 0; Frame < 128 && World->GetTimeSeconds() <= Time; ++Frame)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, 0.0625f);
        }
    };
    AdvancePast(Deadline + 0.0625);
    TestEqual(TEXT("The elapsed timer recalculates capacity from 103 maximum health"),
        NewReceiver.GetSupportBarrierCapacity(), 8.24, 1.e-5);
    TestEqual(TEXT("The elapsed timer fills to the recalculated capacity"), NewReceiver.GetSupportBarrier(), 8.24, 1.e-5);
    TestEqual(TEXT("Capacity and refill publish one barrier change"), BarrierChanges, 1);
    TestEqual(TEXT("Refill preserves the ordinary barrier"), NewReceiver.GetBarrier() - NewReceiver.GetSupportBarrier(), 5.0, 1.e-5);
    TestFalse(TEXT("Recharge clears the countdown"), Run->GetBarrierRechargeEndsAt().IsSet());

    NewReceiver.ResolveDamage(Hit);
    const double DetachedDeadline = World->GetTimeSeconds() + BarrierEffect->RechargeDelaySeconds;
    Run->Detach();
    AdvancePast(DetachedDeadline);
    if (!TestTrue(TEXT("Rebind after the deadline elapsed while detached"), Run->Attach(*OldHero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Due rebind fills the current capacity"), OldReceiver.GetSupportBarrier(), 8.24, 1.e-5);
    TestFalse(TEXT("Due rebind clears the old countdown"), Run->GetBarrierRechargeEndsAt().IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorOffensiveSupportTest, "GirlSavior.Support.OffensiveActives",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorOffensiveSupportTest::RunTest(const FString& Parameters)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Combat fixture world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(0, 0, 90), FRotator::ZeroRotator);
    Hero->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals{}, EGirlSaviorFaction::Hero);
    Encounter->Hero = Hero;
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-3000, 0, 0), FRotator::ZeroRotator);
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    Room->RoomId = TEXT("SupportRoom");
    Room->Volume->SetBoxExtent(FVector(1000, 1000, 200));
    Encounter->Rooms = {Room};
    auto* AdjacentRoom = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(1200, 0, 0), FRotator::ZeroRotator);
    AdjacentRoom->RoomId = TEXT("AdjacentSupportRoom");
    AdjacentRoom->Volume->SetBoxExtent(FVector(190, 1000, 200));
    Encounter->Rooms.Add(AdjacentRoom);
    const auto SpawnEnemy = [World, Encounter, Room](FVector Position, float Health = 100.f,
        float MagicalResistance = 0.f, float Barrier = 0.f, EGirlSaviorEnemyRole Role = EGirlSaviorEnemyRole::Pursuer)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(Position, FRotator::ZeroRotator, Params);
        Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(Enemy);
        Enemy->Definition->Role = Role;
        Enemy->Definition->Vitals.MaxHealth = Health;
        Enemy->Definition->Vitals.MagicalResistance = MagicalResistance;
        const bool bPlacedFixture = Encounter->GetRunState() == EGirlSaviorRunState::Waiting;
        if (!Encounter->RegisterEnemy(*Enemy, Room, Room->RoomId, bPlacedFixture, 0)
            || (Barrier > 0.f && !Enemy->GetDamageReceiver()->InstallSupportBarrier(Barrier)))
        {
            return static_cast<AGirlSaviorEnemyCharacter*>(nullptr);
        }
        Encounter->ActivateRegisteredEnemy(*Enemy);
        return Enemy;
    };
    auto* FloorActor = World->SpawnActor<AActor>();
    auto* Floor = NewObject<UBoxComponent>(FloorActor);
    FloorActor->SetRootComponent(Floor);
    Floor->InitBoxExtent(FVector(900, 900, 10));
    Floor->SetCollisionObjectType(ECC_WorldStatic);
    Floor->SetCollisionResponseToAllChannels(ECR_Ignore);
    Floor->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Floor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Floor->RegisterComponent();
    Floor->SetWorldLocation(FVector(0, 0, -10));

    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->View.SetViewRectangle(FIntRect(0, 0, 1280, 720));
    Encounter->View.ViewOrigin = FVector::ZeroVector;
    Encounter->View.ViewRotationMatrix = FMatrix::Identity;
    Encounter->View.ProjectionMatrix = FScaleMatrix(FVector(0.001, 0.001, 0.001));
    Encounter->ViewOrigin = FVector(0, 0, 400);

    const auto LoadAbility = [](const TCHAR* Name)
    {
        return LoadObject<UGirlSaviorSupportAbilityDefinition>(nullptr,
            *FString::Printf(TEXT("/Game/Data/DataAssets/Camp/DA_Support_%s.DA_Support_%s"), Name, Name));
    };
    FGirlSaviorResolvedSupportSlot Lightning;
    Lightning.SlotIndex = 0;
    Lightning.HeroineId = TEXT("Liora");
    Lightning.ActiveAbility = LoadAbility(TEXT("ChainLightning"));
    Lightning.PassiveAbility = LoadAbility(TEXT("StaticTrace"));
    FGirlSaviorResolvedSupportSlot Turret;
    Turret.SlotIndex = 1;
    Turret.HeroineId = TEXT("Ida");
    Turret.ActiveAbility = LoadAbility(TEXT("RuneTurret"));
    Turret.PassiveAbility = LoadAbility(TEXT("MechanismOverdrive"));
    FText Error;
    const auto* Weapons = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    if (!TestTrue(TEXT("Configure authored pistol"), Weapons && Hero->GetFireComponent()->ConfigurePistol(*Weapons, Error)))
    {
        return false;
    }
    TArray<FGirlSaviorSupportCue> Cues;
    ON_SCOPE_EXIT
    {
        if (Encounter->SupportRun)
        {
            Encounter->SupportRun->OnCue.Clear();
            Encounter->SupportRun->Detach();
        }
    };
    const auto BeginSupport = [&](const FGirlSaviorResolvedSupportSlot& Slot)
    {
        if (Encounter->SupportRun)
        {
            Encounter->SupportRun->OnCue.Clear();
            Encounter->SupportRun->Detach();
        }
        Cues.Reset();
        auto* Run = NewObject<UGirlSaviorSupportRun>(Encounter);
        Encounter->SupportRun = Run;
        const TArray<FGirlSaviorResolvedSupportSlot> Slots{Slot};
        if (!TestTrue(TEXT("Attach an authored support loadout"), Run->ConfigureSlots(Slots, Error) && Run->Attach(*Hero, Error)))
        {
            AddError(Error.ToString());
            return static_cast<UGirlSaviorSupportRun*>(nullptr);
        }
        Run->OnCue.AddLambda([&Cues](const FGirlSaviorSupportCue& Cue) { Cues.Add(Cue); });
        return Run;
    };
    const auto Move = [](AActor& Actor, FVector Location)
    {
        Actor.SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
    };
    const auto Health = [](const AGirlSaviorEnemyCharacter& Enemy) { return Enemy.GetDamageReceiver()->GetHealth(); };
    const auto CueIndices = [&Cues](EGirlSaviorSupportCue Kind)
    {
        TArray<int32> Indices;
        for (const auto& Cue : Cues)
        {
            if (Cue.Kind == Kind)
            {
                Indices.Add(Cue.SegmentIndex);
            }
        }
        return Indices;
    };
    const auto SetViewScale = [Encounter](double XScale)
    {
        Encounter->View.ProjectionMatrix = FScaleMatrix(FVector(XScale, 0.001, 0.001));
    };
    auto* Run = BeginSupport(Lightning);
    auto* First = SpawnEnemy(FVector(800, 0, 90));
    auto* Second = SpawnEnemy(FVector(1500, 0, 90));
    auto* Third = SpawnEnemy(FVector(1500, 100, 90));
    auto* Immune = SpawnEnemy(FVector(90, 0, 90), 100.f, 1.f);
    if (!Run || !First || !Second || !Third || !Immune)
    {
        AddError(TEXT("Could not initialize lightning targets."));
        return false;
    }
    const auto Ready = [&Run] { return Run->GetAbilities()[0].ActivationSequence == 0
        && Run->GetAbilities()[0].CooldownEndsAt == 0.; };
    Run->Advance(*Encounter, 0.0);
    TestTrue(TEXT("Absent camera preserves lightning readiness"), Ready());
    TestEqual(TEXT("An otherwise eligible opening takes no damage without a view"), Health(*First), 100.0);
    Move(*First, FVector(801, 0, 90));
    Encounter->bViewValid = true;
    Run->Advance(*Encounter, 0.0);
    TestTrue(TEXT("801 cm and immunity leave no eligible opening and keep lightning ready"), Ready());
    Move(*First, FVector(800, 0, 90));
    SetViewScale(0.002);
    Run->Advance(*Encounter, 0.0);
    TestTrue(TEXT("A target outside the constrained view does not spend the cooldown"), Ready());
    SetViewScale(0.001);
    auto* BlockerActor = World->SpawnActor<AActor>();
    auto* Blocker = NewObject<UBoxComponent>(BlockerActor);
    BlockerActor->SetRootComponent(Blocker);
    Blocker->InitBoxExtent(FVector(10, 70, 150));
    Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
    Blocker->SetCollisionResponseToChannel(GirlSaviorCombatChannels::Occluder, ECR_Block);
    Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Blocker->RegisterComponent();
    Move(*BlockerActor, FVector(400, 0, 90));
    Run->Advance(*Encounter, 0.0);
    TestTrue(TEXT("A blocked opening preserves readiness"), Ready());
    Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Move(*Hero, FVector(400, 0, 90));
    Move(*First, FVector(1050, 0, 90));
    SetViewScale(0.0007);
    Run->Advance(*Encounter, 0.0);
    TestTrue(TEXT("A visible in-range target in the next physical room preserves readiness"), Ready());
    Move(*Hero, FVector(0, 0, 90));
    Move(*First, FVector(800, 0, 90));
    Move(*Second, FVector(800, 301, 90));
    Run->Advance(*Encounter, 0.0);
    TestEqual(TEXT("Opening at exactly 800 cm applies 12 magic damage"), Health(*First), 88.0);
    TestEqual(TEXT("Jump at 301 cm does not strike"), Health(*Second), 100.0);
    TestEqual(TEXT("Immune enemy remains untouched"), Health(*Immune), 100.0);
    TestEqual(TEXT("First confirmed strike sets eight game seconds of cooldown"), Run->GetAbilities()[0].CooldownEndsAt, 8.0);
    TestTrue(TEXT("Only the confirmed opening emitted a segment"), CueIndices(EGirlSaviorSupportCue::LightningSegment) == TArray<int32>{0});
    Move(*Hero, FVector(1030, 0, 90));
    Move(*Second, FVector(1180, 0, 90));
    Run->Advance(*Encounter, 7.999);
    TestEqual(TEXT("Changing rooms preserves the original lightning cooldown"), Health(*Second), 100.0);
    Run->Advance(*Encounter, 8.0);
    TestEqual(TEXT("Lightning is ready in the new room at the deadline"), Health(*Second), 88.0);
    Move(*Hero, FVector(0, 0, 90));

    Run = BeginSupport(Lightning);
    auto* LethalOpening = SpawnEnemy(FVector(300, 0, 90), 10.f);
    auto* EqualDistance = SpawnEnemy(FVector(-300, 0, 90));
    if (!Run || !LethalOpening || !EqualDistance)
    {
        return false;
    }
    Move(*First, FVector(600, 0, 90));
    Move(*Second, FVector(600, 300, 90));
    Move(*Third, FVector(1500, 0, 90));
    int32 KillCredits = 0;
    const auto KillHandle = Encounter->OnEnemyKillCredited.AddLambda(
        [&KillCredits](FName, EGirlSaviorEnemyRole, const FGirlSaviorDamageResult&) { ++KillCredits; });
    ON_SCOPE_EXIT { Encounter->OnEnemyKillCredited.Remove(KillHandle); };
    Run->Advance(*Encounter, 0.0);
    TestEqual(TEXT("Earlier registration wins equal distance and receives lethal opening"), Health(*LethalOpening), 0.0);
    TestEqual(TEXT("Equal-distance rival outside jump range stays untouched"), Health(*EqualDistance), 100.0);
    TestEqual(TEXT("Lethal opening chains exactly 300 cm for six damage"), Health(*First), 82.0);
    TestEqual(TEXT("Second confirmed contact chains another 300 cm for six damage"), Health(*Second), 82.0);
    TestEqual(TEXT("One lethal strand yields exactly one hero kill credit"), KillCredits, 1);
    TestTrue(TEXT("Confirmed strikes emit three distinct segment indices"),
        CueIndices(EGirlSaviorSupportCue::LightningSegment) == TArray<int32>({0, 1, 2}));
    TestTrue(TEXT("Support lightning never emits the weapon-hit passive"), CueIndices(EGirlSaviorSupportCue::SlowStarted).IsEmpty());

    Run = BeginSupport(Lightning);
    auto* BarrierOpening = SpawnEnemy(FVector(400, 0, 90), 100.f, 0.f, 12.f);
    if (!Run || !BarrierOpening)
    {
        return false;
    }
    Move(*EqualDistance, FVector(1500, 200, 90));
    Move(*First, FVector(500, 0, 90));
    Move(*Second, FVector(400, 300, 90));
    Run->Advance(*Encounter, 0.0);
    TestEqual(TEXT("Opening commits only 12 barrier damage"), BarrierOpening->GetDamageReceiver()->GetBarrier(), 0.0);
    TestEqual(TEXT("Barrier-only opening leaves health intact"), Health(*BarrierOpening), 100.0);
    TestEqual(TEXT("Barrier-only opening still allows a six-damage jump"), Health(*First), 76.0);
    TestEqual(TEXT("Third target near the opening but over 300 cm from the latest contact stays untouched"), Health(*Second), 82.0);
    TestTrue(TEXT("Barrier-only opening still commits the cooldown and its segment"),
        Run->GetAbilities()[0].CooldownEndsAt == 8.0
        && CueIndices(EGirlSaviorSupportCue::LightningSegment) == TArray<int32>({0, 1}));

    for (auto* Other : {First, Second, Immune, BarrierOpening})
    {
        Encounter->UnregisterEnemy(Other);
    }

    auto* UpgradeCatalog = NewObject<UGirlSaviorExpeditionUpgradeCatalog>(Encounter);
    auto* UpgradeIcon = NewObject<UTexture2D>(UpgradeCatalog);
    const auto AddUpgradeCard = [&](FName CardId, EGirlSaviorUpgradeEffect Effect, double Magnitude)
    {
        auto& Card = UpgradeCatalog->Cards.AddDefaulted_GetRef();
        Card.CardId = CardId;
        Card.Effect = Effect;
        Card.Magnitude = Magnitude;
        Card.Title = FText::FromName(CardId);
        Card.Condition = FText::FromString(TEXT("Fixture condition"));
        Card.Icon = UpgradeIcon;
    };
    AddUpgradeCard(TEXT("LightStep"), EGirlSaviorUpgradeEffect::WalkSpeedBonus, 0.03);
    AddUpgradeCard(TEXT("Fortress"), EGirlSaviorUpgradeEffect::MaxHealthBonus, 0.03);
    AddUpgradeCard(TEXT("ClearLight"), EGirlSaviorUpgradeEffect::TorchRadiusMultiplier, 1.08);
    const FName StrongDischargeId(TEXT("StrongDischarge"));
    AddUpgradeCard(StrongDischargeId, EGirlSaviorUpgradeEffect::ChainLightningDamageMultiplier, 1.20);
    auto& StrongDischarge = UpgradeCatalog->Cards.Last();
    StrongDischarge.Rarity = EGirlSaviorUpgradeRarity::Silver;
    StrongDischarge.RequiredHeroineId = TEXT("Liora");
    StrongDischarge.RequiredAbilityEffectKey = TEXT("ChainLightning");
    Encounter->UpgradeRun = NewObject<UGirlSaviorExpeditionUpgradeRun>(Encounter);
    const FGuid UpgradeRunId(10, 2, 0, 1);
    const FGirlSaviorUpgradeSourceKey UpgradeSource{EGirlSaviorUpgradeSourceKind::Campfire, TEXT("SupportFixture")};
    FGirlSaviorUpgradeBuildSnapshot UpgradeBuild;
    UpgradeBuild.BaseWalkSpeedCmPerSecond = UpgradeBuild.ResolvedWalkSpeedCmPerSecond = 500.0;
    UpgradeBuild.BaseMaxHealth = UpgradeBuild.ResolvedMaxHealth = 100.0;
    // The test leaves the Torch absent so the three eligible cards include Strong Discharge.
    UpgradeBuild.ConfirmedSupportSlots[0] = {TEXT("Liora"), TEXT("ChainLightning"), 12.0};
    if (!TestTrue(TEXT("Acquire Strong Discharge for this encounter"),
        Encounter->UpgradeRun->TryInitialize(UpgradeRunId, *UpgradeCatalog, Error)
        && Encounter->UpgradeRun->TryQueueReward(UpgradeRunId, UpgradeSource)
        && Encounter->UpgradeRun->TryResolveNextOffer(UpgradeBuild, Error)
        && Encounter->UpgradeRun->TryConfirmUpgrade(UpgradeRunId, UpgradeSource, StrongDischargeId,
            [](const FGirlSaviorExpeditionUpgradeCardDefinition&, FText&) { return true; }, Error)))
    {
        AddError(Error.ToString());
        return false;
    }

    struct FDischargeCase
    {
        const TCHAR* Label;
        FName HeroineId;
        bool bRanked;
        float OpeningHealth;
        double ExpectedOpeningDamage;
        double ExpectedJumpDamage;
    };
    const FDischargeCase DischargeCases[] = {
        {TEXT("Rank 0 Liora"), TEXT("Liora"), false, 100.f, 14.4, 7.2},
        {TEXT("Rank 0 Liora with lethal opening"), TEXT("Liora"), false, 13.f, 13.0, 7.2},
        {TEXT("Rank 1 Liora"), TEXT("Liora"), true, 100.f, 15.84, 7.92},
        {TEXT("Another heroine using the same effect"), TEXT("Ida"), false, 100.f, 12.0, 6.0},
        {TEXT("Legacy slot without heroine identity"), NAME_None, false, 100.f, 12.0, 6.0},
    };
    for (const FDischargeCase& Case : DischargeCases)
    {
        FGirlSaviorResolvedSupportSlot Slot = Lightning;
        Slot.HeroineId = Case.HeroineId;
        Slot.ActiveRank = Case.bRanked ? 1 : 0;
        Slot.PassiveRank = Case.bRanked ? 1 : 0;
        Run = BeginSupport(Slot);
        auto* Opening = SpawnEnemy(FVector(200, 0, 90), Case.OpeningHealth);
        const float FirstJumpResistance = Case.bRanked ? 0.25f : 0.f;
        const float SecondJumpResistance = Case.bRanked ? 0.50f : 0.f;
        const float SecondJumpBarrier = Case.bRanked ? 2.f : 0.f;
        auto* FirstJump = SpawnEnemy(FVector(425, 0, 90), 100.f, FirstJumpResistance);
        auto* SecondJump = SpawnEnemy(FVector(650, 0, 90), 100.f, SecondJumpResistance, SecondJumpBarrier);
        if (!Run || !Opening || !FirstJump || !SecondJump)
        {
            AddError(FString::Printf(TEXT("Could not set up Strong Discharge case %s"), Case.Label));
            return false;
        }
        const float OpeningWalkSpeed = Opening->GetCharacterMovement()->MaxWalkSpeed;
        const float JumpWalkSpeed = FirstJump->GetCharacterMovement()->MaxWalkSpeed;
        Run->Advance(*Encounter, 0.0);
        const FString Label(Case.Label);
        TestEqual(Label + TEXT(" applies the opening damage"), Health(*Opening), Case.OpeningHealth - Case.ExpectedOpeningDamage, 1.e-5);
        TestEqual(Label + TEXT(" applies half damage with first jump resistance"), Health(*FirstJump),
            100.0 - Case.ExpectedJumpDamage * (1.0 - FirstJumpResistance), 1.e-5);
        TestEqual(Label + TEXT(" applies half damage with second jump resistance and barrier"), Health(*SecondJump),
            100.0 - (Case.ExpectedJumpDamage * (1.0 - SecondJumpResistance) - SecondJumpBarrier), 1.e-5);
        TestEqual(Label + TEXT(" preserves barrier absorption order"), SecondJump->GetDamageReceiver()->GetBarrier(), 0.0);
        TestEqual(Label + TEXT(" preserves the original cooldown"), Run->GetAbilities()[0].CooldownEndsAt, 8.0);
        TestTrue(Label + TEXT(" emits all three segments"),
            CueIndices(EGirlSaviorSupportCue::LightningSegment) == TArray<int32>({0, 1, 2}));
        TestEqual(Label + TEXT(" Lightning alone leaves jump target speed unchanged"),
            FirstJump->GetCharacterMovement()->MaxWalkSpeed, JumpWalkSpeed);
        if (Case.bRanked)
        {
            TestEqual(TEXT("Lightning alone leaves its opening target at full speed"),
                Opening->GetCharacterMovement()->MaxWalkSpeed, OpeningWalkSpeed);
            FGirlSaviorDamageResult DirectHit;
            DirectHit.Spec.SourceFaction = EGirlSaviorFaction::Hero;
            DirectHit.Spec.WeaponId = TEXT("Pistol");
            DirectHit.Spec.ShotGroupId = 1;
            DirectHit.Spec.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
            DirectHit.Outcome = EGirlSaviorDamageOutcome::Applied;
            DirectHit.HealthLost = 1.0;
            Encounter->NotifyHeroWeaponDamage(Opening, DirectHit);
            TestEqual(TEXT("A surviving direct weapon hit applies rank I Static Trace"),
                Opening->GetCharacterMovement()->MaxWalkSpeed, OpeningWalkSpeed * 0.87f, 1.e-4f);
            TestEqual(TEXT("The other Lightning target remains at full speed"),
                FirstJump->GetCharacterMovement()->MaxWalkSpeed, JumpWalkSpeed);
            TestTrue(TEXT("Rank I keeps the 1.5-second slow duration"), Cues.ContainsByPredicate([Opening](const auto& Cue)
            {
                return Cue.Kind == EGirlSaviorSupportCue::SlowStarted && Cue.Target.Get() == Opening && Cue.Value == 1.5f;
            }));
        }
        for (auto* Target : {Opening, FirstJump, SecondJump})
        {
            Encounter->UnregisterEnemy(Target);
            // The fixture world owns destruction. Retired targets must leave the next case's collision queries.
            Target->SetActorEnableCollision(false);
        }
    }
    TestEqual(TEXT("Enhanced lethal opening awards one additional kill credit"), KillCredits, 2);

    Move(*Third, FVector(800, 0, 90));
    Run = BeginSupport(Turret);
    if (!Run)
    {
        return false;
    }
    Move(*Third, FVector(801, 0, 90));
    Run->Advance(*Encounter, 0.0);
    TestTrue(TEXT("A trigger at 801 cm cannot deploy turret"), Ready());
    Move(*Third, FVector(800, 0, 90));
    Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Run->Advance(*Encounter, 0.0);
    TestTrue(TEXT("Turret waits for valid floor without spending cooldown"), Ready());
    Floor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Run->Advance(*Encounter, 0.0);
    TestEqual(TEXT("A visible trigger at exactly 800 cm deploys on valid floor"), Run->GetAbilities()[0].ActivationSequence, 1u);
    Move(*Hero, FVector(-700, 0, 90));
    Move(*Third, FVector(800, 0, 45));
    Run->Advance(*Encounter, 1.0);
    TestEqual(TEXT("Turret acquires at 800 cm from its origin independently of hero range"), Health(*Third), 94.0);
    Move(*Third, FVector(801, 0, 45));
    Run->Advance(*Encounter, 2.0);
    TestEqual(TEXT("Acquisition at 801 cm consumes a miss"), Health(*Third), 94.0);
    Move(*Third, FVector(800, 0, 45));
    auto* Closer = SpawnEnemy(FVector(600, 0, 45));
    if (!Closer)
    {
        return false;
    }
    const auto OriginalFloor = Run->GetAbilities()[0].TurretOrigin;
    TArray<FGirlSaviorExpeditionCheckpointSupportSlot> CheckpointSlots;
    if (!TestTrue(TEXT("Capture the running turret after its missed second shot"), Run->CaptureCheckpoint(
            CheckpointSlots, 2.25, [](const AGirlSaviorEnemyCharacter&) -> FName { return NAME_None; }))
        || !TestEqual(TEXT("Checkpoint keeps both support positions"), CheckpointSlots.Num(), 2))
    {
        return false;
    }
    const auto& Deployment = CheckpointSlots[1].Turret;
    TestEqual(TEXT("The missed shot remains spent in the checkpoint"), Deployment.NextShotIndex, 3);
    TestEqual(TEXT("The third check is three quarters of a second away"), Deployment.NextShotDelaySeconds, 0.75);
    TestEqual(TEXT("The deployment belongs to the original physical room"), Deployment.RoomId, Room->RoomId);
    TestTrue(TEXT("The checkpoint keeps the traced floor location"),
        OriginalFloor.IsSet() && Deployment.FloorLocation == OriginalFloor.GetValue());

    Run->OnCue.Clear();
    Run->Detach();
    Run = NewObject<UGirlSaviorSupportRun>(Encounter);
    Encounter->SupportRun = Run;
    Run->OnCue.AddLambda([&Cues](const FGirlSaviorSupportCue& Cue) { Cues.Add(Cue); });
    const TArray<FGirlSaviorResolvedSupportSlot> TurretLoadout{Turret};
    constexpr double RestoreTime = 20.0;
    if (!TestTrue(TEXT("Restore an unfinished turret against a different game clock"),
        Run->ConfigureSlots(TurretLoadout, Error) && Run->ApplyCheckpoint(*Hero, CheckpointSlots, RestoreTime,
            [](FName) -> AGirlSaviorEnemyCharacter* { return nullptr; },
            [Room](FName RoomId) -> AGirlSaviorCombatRoom* { return RoomId == Room->RoomId ? Room : nullptr; }, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Restore projects the existing turret without deploying another"),
        Run->GetAbilities()[0].TurretOrigin == OriginalFloor
        && CueIndices(EGirlSaviorSupportCue::TurretStarted).Num() == 1);
    TestFalse(TEXT("The deployment is held until support dispatch opens"), Run->IsDispatchOpen());
    Run->SetSuspended(false);
    Run->Advance(*Encounter, RestoreTime + 0.5);
    TestEqual(TEXT("The restored turret does not fire early"), Health(*Closer), 100.0);
    Run->Advance(*Encounter, RestoreTime + 0.75);
    TestEqual(TEXT("Check three independently selects the closer target"), Health(*Closer), 94.0);
    Move(*Closer, FVector(1100, 0, 45));
    Run->Advance(*Encounter, RestoreTime + 1.75);
    TestEqual(TEXT("Check four independently reacquires the remaining target"), Health(*Third), 88.0);
    TestTrue(TEXT("Missing check two is never made up"), CueIndices(EGirlSaviorSupportCue::TurretShot) == TArray<int32>({1, 3, 4}));
    TestTrue(TEXT("Fourth opportunity ends the deployment and clears its presentation origin"),
        !Run->GetAbilities()[0].TurretOrigin && Run->GetAbilities()[0].ActiveEndsAt == 0.);
    Move(*Hero, FVector(0, 0, 90));

    auto* Ward = World->SpawnActor<AGirlSaviorSafeArea>(FVector(400, 0, 0), FRotator::ZeroRotator);
    Ward->SafeVolume->SetBoxExtent(FVector(75, 75, 120));
    Ward->SetProtectionActive(false);
    Run = BeginSupport(Turret);
    if (!Run)
    {
        return false;
    }
    Move(*Third, FVector(200, 0, 90));
    Run->Advance(*Encounter, 0.0);
    Encounter->ActiveCampfireBoundary = Ward;
    Ward->SetProtectionActive(true);
    Move(*Third, FVector(400, 0, 90));
    Run->Advance(*Encounter, 1.0);
    Move(*Third, FVector(600, 0, 90));
    Run->Advance(*Encounter, 2.0);
    TestTrue(TEXT("Protected target and outside-to-outside segment across the hearth both miss"),
        CueIndices(EGirlSaviorSupportCue::TurretShot).IsEmpty());
    Move(*Hero, FVector(400, 0, 90));
    Run->Advance(*Encounter, 2.1);
    TestFalse(TEXT("Entering the active pocket cancels the deployment"), Run->GetAbilities()[0].TurretOrigin.IsSet());
    Ward->SetProtectionActive(false);
    Move(*Hero, FVector(0, 0, 90));
    Run->Advance(*Encounter, 11.999);
    TestEqual(TEXT("Re-entry and hearth expiry cannot revive deployment"), Run->GetAbilities()[0].ActivationSequence, 1u);
    Run->Advance(*Encounter, 12.0);
    TestEqual(TEXT("Fresh placement is ready 12 seconds after the original placement"), Run->GetAbilities()[0].ActivationSequence, 2u);
    Move(*Hero, FVector(1030, 0, 90));
    Run->Advance(*Encounter, 13.0);
    TestFalse(TEXT("Changing physical rooms cancels the fresh deployment"), Run->GetAbilities()[0].TurretOrigin.IsSet());
    Move(*Hero, FVector(0, 0, 90));
    Run->Advance(*Encounter, 24.0);
    Encounter->UnbindHero();
    TestFalse(TEXT("The actual pawn unbind clears the deployment"), Run->GetAbilities()[0].TurretOrigin.IsSet());
    TestEqual(TEXT("Pawn unbind preserves the committed deadline"), Run->GetAbilities()[0].CooldownEndsAt, 36.);
    Encounter->Hero = Hero;
    if (!TestTrue(TEXT("Reconfigure the fixture weapon after pawn unbind"),
        Hero->GetFireComponent()->ConfigurePistol(*Weapons, Error)))
    {
        return false;
    }

    struct FHitchCase
    {
        double FirstUpdate;
        TArray<int32> CatchUpHits;
        TArray<int32> LatestOnlyHits;
    };
    const FHitchCase HitchCases[] = {{2.2, {1, 2}, {2}}, {4.8, {1, 2, 3, 4}, {4}}, {5.0, {1, 2, 3, 4}, {}}};
    Move(*Third, FVector(1500, 0, 90));
    Move(*Hero, FVector(0, 0, 90));
    auto* Shieldbearer = SpawnEnemy(FVector(200, 0, 90), 40.f, 0.f, 12.f, EGirlSaviorEnemyRole::Shieldbearer);
    Run = BeginSupport(Turret);
    if (!TestNotNull(TEXT("Shieldbearer for turret angle checks"), Shieldbearer) || !Run)
    {
        return false;
    }
    Shieldbearer->SetActorRotation(FRotator(0, 180, 0));
    Run->Advance(*Encounter, 0.0);
    Run->Advance(*Encounter, 1.0);
    TestTrue(TEXT("A blocked turret round keeps its visible shot cue"),
        CueIndices(EGirlSaviorSupportCue::TurretShot) == TArray<int32>({1}));
    TestEqual(TEXT("Front turret round leaves shieldbearer barrier intact"), Shieldbearer->GetDamageReceiver()->GetBarrier(), 12.);
    TestEqual(TEXT("Front turret round leaves shieldbearer health intact"), Health(*Shieldbearer), 40.);
    Shieldbearer->SetActorRotation(FRotator(0, 90, 0));
    Run->Advance(*Encounter, 2.0);
    TestTrue(TEXT("The next turret round fires from the same origin"),
        CueIndices(EGirlSaviorSupportCue::TurretShot) == TArray<int32>({1, 2}));
    TestEqual(TEXT("Side turret round takes six from the barrier"), Shieldbearer->GetDamageReceiver()->GetBarrier(), 6.);
    Encounter->UnregisterEnemy(Shieldbearer);
    Shieldbearer->Destroy();

    for (const auto& Case : HitchCases)
    {
        for (bool bLatestOnly : {false, true})
        {
            Run = BeginSupport(Turret);
            auto* HitchTarget = SpawnEnemy(FVector(200, 0, 90));
            if (!Run || !HitchTarget)
            {
                return false;
            }
            auto* Runtime = CastChecked<UGirlSaviorActiveSupportRuntime>(Run->Effects.Last());
            Runtime->bTestLatestTurretCheckOnly = bLatestOnly;
            Run->Advance(*Encounter, 0.0);
            const double StartingHealth = Health(*HitchTarget);
            TestEqual(TEXT("Hitch uses a fresh 100-HP target"), StartingHealth, 100.);
            Run->Advance(*Encounter, Case.FirstUpdate);
            const auto& State = Run->GetAbilities()[0];
            const auto& Expected = bLatestOnly ? Case.LatestOnlyHits : Case.CatchUpHits;
            const bool bActive = Case.FirstUpdate < 4.;
            const FString Policy = bLatestOnly ? TEXT("latest-only candidate") : TEXT("catch-up default");
            const auto Hits = CueIndices(EGirlSaviorSupportCue::TurretShot);
            const FString Trace = FString::JoinBy(Hits, TEXT(","), [](int32 Index) { return FString::FromInt(Index); });
            AddInfo(FString::Printf(TEXT("%s +%.1fs hits=[%s] HP=%.0f nextCheck=%d prop=%d activeUntil=%.1f readyAt=%.1f"),
                *Policy, Case.FirstUpdate, *Trace, Health(*HitchTarget), Runtime->NextShot,
                State.TurretOrigin.IsSet(), State.ActiveEndsAt, State.CooldownEndsAt));
            TestTrue(Policy + TEXT(" emits exactly the expected strike indices"), Hits == Expected);
            TestEqual(Policy + TEXT(" commits six physical damage per hit"), Health(*HitchTarget), StartingHealth - 6. * Expected.Num());
            TestEqual(Policy + TEXT(" advances the check cursor or clears it when ended"), Runtime->NextShot, bActive ? 3 : 0);
            TestEqual(Policy + TEXT(" retains origin only while deployed"), State.TurretOrigin.IsSet(), bActive);
            TestEqual(Policy + TEXT(" active state for HUD"), State.ActiveEndsAt, bActive ? 4. : 0.);
            TestEqual(Policy + TEXT(" keeps the original ready time"), State.CooldownEndsAt, 12.);
            Run->Advance(*Encounter, Case.FirstUpdate);
            TestTrue(Policy + TEXT(" repeated timestamp cannot hit again"), CueIndices(EGirlSaviorSupportCue::TurretShot) == Hits);
            Encounter->UnregisterEnemy(HitchTarget);
        }
    }
    Run = BeginSupport(Turret);
    if (!Run)
    {
        return false;
    }
    auto* Candidate = CastChecked<UGirlSaviorActiveSupportRuntime>(Run->Effects.Last());
    Candidate->bTestLatestTurretCheckOnly = true;
    Move(*Third, FVector(200, 0, 90));
    Run->Advance(*Encounter, 0.0);
    Run->Advance(*Encounter, 1.0);
    Move(*Third, FVector(1100, 0, 90));
    Run->Advance(*Encounter, 2.0);
    Move(*Third, FVector(200, 0, 90));
    Run->Advance(*Encounter, 3.0);
    Run->Advance(*Encounter, 4.0);
    TestTrue(TEXT("Candidate agrees at normal cadence and consumes the missed check"),
        CueIndices(EGirlSaviorSupportCue::TurretShot) == TArray<int32>({1, 3, 4}));

    Run = BeginSupport(Turret);
    auto* ClosingTarget = SpawnEnemy(FVector(150, 0, 90), 1.f);
    if (!Run || !ClosingTarget)
    {
        return false;
    }
    Candidate = CastChecked<UGirlSaviorActiveSupportRuntime>(Run->Effects.Last());
    Candidate->bTestLatestTurretCheckOnly = true;
    const auto CloseHandle = Encounter->OnEnemyKillCredited.AddLambda(
        [Run](FName, EGirlSaviorEnemyRole, const FGirlSaviorDamageResult&) { Run->Detach(); });
    ON_SCOPE_EXIT { Encounter->OnEnemyKillCredited.Remove(CloseHandle); };
    const double FallbackHealth = Health(*Third);
    Run->Advance(*Encounter, 0.0);
    Run->Advance(*Encounter, 2.2);
    TestEqual(TEXT("The scheduled check commits damage before its lethal callback"), Health(*ClosingTarget), 0.);
    TestTrue(TEXT("Detach during damage dispatch clears deployment and closes dispatch"),
        !Run->IsDispatchOpen() && !Run->GetAbilities()[0].TurretOrigin && Candidate->NextShot == 0);
    Run->Advance(*Encounter, 3.0);
    TestEqual(TEXT("A closed dispatch cannot damage the next candidate"), Health(*Third), FallbackHealth);
    return true;
}

#endif
