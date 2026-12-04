#if WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "CoreGlobals.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportActiveEffects.h"
#include "Support/GirlSaviorSupportTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorSupportCheckpointTest, "GirlSavior.Checkpoint.SupportBarrierAndSeal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorSupportCheckpointTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Fixture world"), World))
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
    Vitals.InitialBarrier = 0.0;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* SourceHero = World->SpawnActor<AGirlSaviorCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* RestoredHero = World->SpawnActor<AGirlSaviorCharacter>(FVector(400, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    if (!SourceHero || !RestoredHero || !Encounter
        || !SourceHero->GetDamageReceiver()->InitializeVitals(Vitals, EGirlSaviorFaction::Hero)
        || !RestoredHero->GetDamageReceiver()->InitializeVitals(Vitals, EGirlSaviorFaction::Hero))
    {
        AddError(TEXT("Could not initialize checkpoint fixture actors."));
        return false;
    }

    auto* Source = NewObject<UGirlSaviorSupportRun>();
    auto* Restored = NewObject<UGirlSaviorSupportRun>();
    ON_SCOPE_EXIT
    {
        Restored->Detach();
        Source->Detach();
    };
    auto* Seal = NewObject<UGirlSaviorSupportAbilityDefinition>(Source);
    Seal->AbilityId = TEXT("GuardianSeal");
    Seal->Effects.Add(NewObject<UGirlSaviorGuardianSealEffectDefinition>(Seal));
    auto* Barrier = NewObject<UGirlSaviorSupportAbilityDefinition>(Source);
    Barrier->AbilityId = TEXT("TravelersBarrier");
    auto* BarrierEffect = NewObject<UGirlSaviorRechargeBarrierEffectDefinition>(Barrier);
    BarrierEffect->HealthFraction = 0.125f;
    BarrierEffect->RechargeDelaySeconds = 6.f;
    Barrier->Effects.Add(BarrierEffect);
    FGirlSaviorResolvedSupportSlot Slot;
    Slot.SlotIndex = 1;
    Slot.HeroineId = TEXT("Saira");
    Slot.ActiveAbilityId = Seal->AbilityId;
    Slot.PassiveAbilityId = Barrier->AbilityId;
    Slot.ActiveRank = Slot.PassiveRank = 1;
    Slot.ActiveAbility = Seal;
    Slot.PassiveAbility = Barrier;
    const TArray<FGirlSaviorResolvedSupportSlot> Slots{Slot};
    FText Error;
    if (!TestTrue(TEXT("Configure both runs and attach source"),
        Source->ConfigureSlots(Slots, Error) && Restored->ConfigureSlots(Slots, Error) && Source->Attach(*SourceHero, Error)))
    {
        AddError(Error.ToString());
        return false;
    }

    FGirlSaviorDamageSpec Hit;
    Hit.SourceFaction = EGirlSaviorFaction::Enemy;
    Hit.Physical = 52.5f;
    TestEqual(TEXT("Source hit depletes barrier and triggers Seal"), SourceHero->GetDamageReceiver()->ResolveDamage(Hit).HealthAfter, 60.0);
    TArray<FGirlSaviorExpeditionCheckpointSupportSlot> Checkpoint;
    const auto FindEnemyId = [](const AGirlSaviorEnemyCharacter&) -> FName { return NAME_None; };
    const auto FindEnemy = [](FName) -> AGirlSaviorEnemyCharacter* { return nullptr; };
    const auto FindRoom = [](FName) -> AGirlSaviorCombatRoom* { return nullptr; };
    const double Now = World->GetTimeSeconds();
    if (!TestTrue(TEXT("Capture ordered support slots"), Source->CaptureCheckpoint(Checkpoint, Now, FindEnemyId))
        || !TestEqual(TEXT("Exactly two slot positions"), Checkpoint.Num(), 2))
    {
        return false;
    }
    TestTrue(TEXT("First position remains empty"), Checkpoint[0].HeroineId.IsNone());
    TestEqual(TEXT("Second position holds Saira"), Checkpoint[1].HeroineId, FName(TEXT("Saira")));
    TestEqual(TEXT("Captured active rank"), Checkpoint[1].ActiveRank, 1);
    TestEqual(TEXT("Captured Seal cooldown"), Checkpoint[1].CooldownSeconds, 14.0);
    TestTrue(TEXT("Seal active presence"), Checkpoint[1].bSealActive);
    TestTrue(TEXT("Depleted reserve has pending recharge"), Checkpoint[1].bBarrierRechargePending);
    auto* RestoredReceiver = RestoredHero->GetDamageReceiver();
    Swap(Checkpoint[0], Checkpoint[1]);
    TestFalse(TEXT("Reject a moved heroine before applying effects"),
        Restored->ApplyCheckpoint(*RestoredHero, Checkpoint, Now, FindEnemy, FindRoom, Error));
    TestEqual(TEXT("Rejected state leaves barrier uninstalled"), RestoredReceiver->GetSupportBarrierCapacity(), 0.0);
    Swap(Checkpoint[0], Checkpoint[1]);
    int32 RestoredCueCount = 0;
    const FDelegateHandle CueHandle = Restored->OnCue.AddLambda(
        [&RestoredCueCount](const FGirlSaviorSupportCue&) { ++RestoredCueCount; });
    ON_SCOPE_EXIT { Restored->OnCue.Remove(CueHandle); };
    if (!TestTrue(TEXT("Apply checkpoint while support dispatch is closed"),
        Restored->ApplyCheckpoint(*RestoredHero, Checkpoint, Now, FindEnemy, FindRoom, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestFalse(TEXT("Apply keeps dispatch suspended"), Restored->IsDispatchOpen());
    TestEqual(TEXT("Apply does not replay a support cue"), RestoredCueCount, 0);
    TestEqual(TEXT("Apply installs exact depleted reserve"), RestoredReceiver->GetSupportBarrier(), 0.0);
    TestEqual(TEXT("Apply installs original capacity"), RestoredReceiver->GetSupportBarrierCapacity(), 12.5);
    TestTrue(TEXT("Original recharge deadline is projected"),
        FMath::IsNearlyEqual(Restored->GetBarrierRechargeEndsAt().Get(0.0), Now + 6.0));

    Restored->SetSuspended(false);
    Hit.Physical = 20.f;
    TestEqual(TEXT("First live hit uses the restored Seal"), RestoredReceiver->ResolveDamage(Hit).HealthLost, 15.0);
    TGuardValue<uint64> FixtureFrame(GFrameCounter, GFrameCounter + 1);
    for (int32 Frame = 0; Frame < 112; ++Frame)
    {
        ++GFrameCounter;
        World->Tick(LEVELTICK_All, 0.0625f);
        Restored->Advance(*Encounter, World->GetTimeSeconds());
    }
    TestEqual(TEXT("Original recharge mechanism fills the restored reserve"), RestoredReceiver->GetSupportBarrier(), 12.5);
    TestEqual(TEXT("Seal is gone after its remaining duration"), Restored->GetAbilities()[0].ActiveEndsAt, 0.0);
    return true;
}

#endif
