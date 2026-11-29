#if WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Math/ScaleMatrix.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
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
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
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
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(0, 0, 90), FRotator::ZeroRotator);
    Hero->GetDamageReceiver()->InitializeVitals(FGirlSaviorVitals{}, EGirlSaviorFaction::Hero);
    Encounter->Hero = Hero;
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-3000, 0, 0), FRotator::ZeroRotator);
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    Room->RoomId = TEXT("SupportRoom");
    Room->Volume->SetBoxExtent(FVector(1000, 1000, 200));
    Encounter->Rooms = {Room};
    const auto SpawnEnemy = [World, Encounter, Room](double X, float Health, float MagicalResistance)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(X, 0, 90), FRotator::ZeroRotator, Params);
        Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(Enemy);
        Enemy->Definition->Vitals.MaxHealth = Health;
        Enemy->Definition->Vitals.MagicalResistance = MagicalResistance;
        if (!Encounter->RegisterEnemy(*Enemy, Room, Room->RoomId, true, 0))
        {
            return static_cast<AGirlSaviorEnemyCharacter*>(nullptr);
        }
        Encounter->ActivateRegisteredEnemy(*Enemy);
        return Enemy;
    };
    auto* Immune = SpawnEnemy(90, 100.f, 1.f);
    auto* First = SpawnEnemy(180, 10.f, 0.f);
    auto* Second = SpawnEnemy(400, 100.f, 0.f);
    auto* Third = SpawnEnemy(610, 100.f, 0.f);
    if (!TestNotNull(TEXT("Immune target"), Immune) || !TestNotNull(TEXT("First target"), First)
        || !TestNotNull(TEXT("Second target"), Second) || !TestNotNull(TEXT("Third target"), Third))
    {
        return false;
    }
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

    auto* Run = NewObject<UGirlSaviorSupportRun>(Encounter);
    const auto AddAbility = [Run](FName Id, UClass* EffectClass)
    {
        auto* Ability = NewObject<UGirlSaviorSupportAbilityDefinition>(Run);
        Ability->AbilityId = Id;
        Ability->Effects.Add(NewObject<UGirlSaviorSupportEffectDefinition>(Ability, EffectClass));
        return Ability;
    };
    auto* Slow = AddAbility(TEXT("StaticTrace"), UGirlSaviorWeaponHitSlowEffectDefinition::StaticClass());
    auto* SlowEffect = CastChecked<UGirlSaviorWeaponHitSlowEffectDefinition>(Slow->Effects[0].Get());
    SlowEffect->SlowFraction = 0.1f;
    SlowEffect->DurationSeconds = 1.5f;
    auto* Rate = AddAbility(TEXT("MechanismOverdrive"), UGirlSaviorWeaponRateEffectDefinition::StaticClass());
    CastChecked<UGirlSaviorWeaponRateEffectDefinition>(Rate->Effects[0].Get())->RateMultiplier = 1.06f;
    FGirlSaviorResolvedSupportSlot Lightning;
    Lightning.SlotIndex = 0;
    Lightning.ActiveAbility = AddAbility(TEXT("ChainLightning"), UGirlSaviorChainLightningEffectDefinition::StaticClass());
    Lightning.PassiveAbility = Slow;
    FGirlSaviorResolvedSupportSlot Turret;
    Turret.SlotIndex = 1;
    Turret.ActiveAbility = AddAbility(TEXT("RuneTurret"), UGirlSaviorRuneTurretEffectDefinition::StaticClass());
    Turret.PassiveAbility = Rate;
    FText Error;
    const auto* Weapons = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    if (!TestTrue(TEXT("Configure authored pistol"), Weapons && Hero->GetFireComponent()->ConfigurePistol(*Weapons, Error)))
    {
        return false;
    }
    const TArray<FGirlSaviorResolvedSupportSlot> Slots{Lightning, Turret};
    if (!TestTrue(TEXT("Configure and attach both offensive heroines"),
        Run->ConfigureSlots(Slots, Error) && Run->Attach(*Hero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    ON_SCOPE_EXIT { Run->Detach(); };
    Run->Advance(*Encounter, 0.0);
    TestEqual(TEXT("Absent camera prevents activation"), Run->GetAbilities()[0].ActivationSequence, 0u);
    Encounter->bViewValid = true;
    Run->Advance(*Encounter, 0.0);
    TestEqual(TEXT("Lightning skips the immune candidate"), Immune->GetDamageReceiver()->GetHealth(), 100.0);
    TestEqual(TEXT("Lightning kills the first eligible target"), First->GetDamageReceiver()->GetHealth(), 0.0);
    TestEqual(TEXT("Lightning jumps after a lethal result"), Second->GetDamageReceiver()->GetHealth(), 94.0);
    TestEqual(TEXT("Lightning reaches a third target"), Third->GetDamageReceiver()->GetHealth(), 94.0);
    TestEqual(TEXT("Turret deploys on a floor with a visible target"), Run->GetAbilities()[1].ActivationSequence, 1u);
    Run->Advance(*Encounter, 2.2);
    TestEqual(TEXT("Two elapsed turret deadlines each strike once"), Immune->GetDamageReceiver()->GetHealth(), 88.0);
    Hero->SetActorLocation(FVector(1050, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
    Run->Advance(*Encounter, 3.0);
    TestEqual(TEXT("Leaving the room cancels the turret"), Run->GetAbilities()[1].ActiveEndsAt, 0.0);
    TestEqual(TEXT("Cancellation keeps the original cooldown"), Run->GetAbilities()[1].CooldownEndsAt, 12.0);
    TestEqual(TEXT("Canceled third shot does not deal damage"), Immune->GetDamageReceiver()->GetHealth(), 88.0);
    return true;
}

#endif
