#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Weapons/GirlSaviorFirearm.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorPermanentCombatBuildTest,
    "GirlSavior.Progression.Combat.PermanentBuildAndPawnHandoff",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGirlSaviorPermanentCombatBuildTest::RunTest(const FString& Parameters)
{
    UClass* HeroClass = LoadClass<AGirlSaviorCharacter>(nullptr,
        TEXT("/Game/Blueprints/Combat/BP_CombatCharacter.BP_CombatCharacter_C"));
    UClass* ControllerClass = LoadClass<AGirlSaviorPlayerController>(nullptr,
        TEXT("/Game/Blueprints/Core/BP_PlayerController.BP_PlayerController_C"));
    const auto* WeaponTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
    const auto* Pistol = WeaponTable ? WeaponTable->FindRow<FGirlSaviorWeaponRow>(TEXT("Pistol"), TEXT("PermanentCombat")) : nullptr;
    if (!TestNotNull(TEXT("Saved combat hero"), HeroClass) || !TestNotNull(TEXT("Saved controller"), ControllerClass)
        || !TestNotNull(TEXT("Authored Pistol row"), Pistol))
    {
        return false;
    }
    const float AuthoredPistolDamage = Pistol->DamagePerProjectile;
    FGirlSaviorWeaponRow ControlPistol = *Pistol;
    ControlPistol.DamagePerProjectile = 20.f;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    auto* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    LocalPlayer->PlayerAdded(nullptr, 0);
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        LocalPlayer->PlayerRemoved();
        GEngine->DestroyWorldContext(World);
    };

    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Controller = World->SpawnActor<AGirlSaviorPlayerController>(ControllerClass);
    // This world has no GameMode to create the PlayerState that keeps the controller alive after pawn destruction.
    FActorSpawnParameters PlayerStateSpawnParameters;
    PlayerStateSpawnParameters.Owner = Controller;
    auto* PlayerState = World->SpawnActor<APlayerState>(PlayerStateSpawnParameters);
    if (!TestNotNull(TEXT("The local controller has a PlayerState for pawn destruction"), PlayerState))
    {
        return false;
    }
    Controller->SetPlayerState(PlayerState);
    Controller->SetPlayer(LocalPlayer);
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-800, 0, 100), FRotator::ZeroRotator);
    Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(100));
    Encounter->bCampOrigin = true;
    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->RunPermanentMaxHealthMultiplier = 1.05;
    Encounter->RunWeaponSlots.SetNum(3);
    Encounter->RunWeaponSlots[2].WeaponId = TEXT("Pistol");
    Encounter->RunWeaponSlots[2].Row = ControlPistol;
    Encounter->RunWeaponSlots[2].Row.DamagePerProjectile *= 1.05f;
    Encounter->RunShotDeadline = 0.125;

    const auto SpawnHero = [&](double PositionXCm, float BaseMaxHealth = 100.f)
    {
        auto* Pawn = World->SpawnActor<AGirlSaviorCharacter>(HeroClass, FVector(PositionXCm, 0, 100), FRotator::ZeroRotator);
        auto* Vitals = NewObject<UGirlSaviorVitalsSettings>(Pawn);
        Vitals->MaxHealth = BaseMaxHealth;
        Vitals->InitialBarrier = 8.f;
        Pawn->CombatVitals = Vitals;
        Pawn->TorchSettings = nullptr;
        Controller->Possess(Pawn);
        return Pawn;
    };

    auto* Hero = SpawnHero(0);
    if (!TestTrue(TEXT("Bind the first Camp pawn"), Encounter->BindHero(*Hero)))
    {
        return false;
    }
    auto* Receiver = Hero->GetDamageReceiver();
    TestEqual(TEXT("Health I keeps the authored baseline"), Receiver->GetBaseMaxHealth(), 100.0);
    TestEqual(TEXT("Health I resolves to 105 maximum health"), Receiver->GetMaxHealth(), 105.0);
    TestEqual(TEXT("A fresh purchased pawn starts at 105 health"), Receiver->GetHealth(), 105.0);

    const auto ShootAtContactDistance = [&](AGirlSaviorCombatEncounter& ActiveEncounter, AGirlSaviorCharacter& Shooter,
        double ContactDistanceCm, double ExpectedDamage)
    {
        const auto* Fire = Shooter.GetFireComponent();
        const auto* Row = Fire->GetConfiguredWeaponDefinition();
        if (!TestNotNull(TEXT("The bound slot supplies a validated Pistol row"), Row))
        {
            return;
        }
        TestEqual(TEXT("Permanent damage preserves authored fire rate"), Fire->GetEffectiveShotsPerSecond(), Pistol->ShotsPerSecond);
        TestEqual(TEXT("Permanent damage preserves authored full-damage range"), Row->FullDamageDistance, Pistol->FullDamageDistance);
        TestEqual(TEXT("Permanent damage preserves authored endpoint"), Row->MaxDistance, Pistol->MaxDistance);

        auto* Target = World->SpawnActor<AActor>();
        ON_SCOPE_EXIT { Target->Destroy(); };
        auto* Box = NewObject<UBoxComponent>(Target);
        constexpr double TargetHalfDepthCm = 4.0;
        Box->InitBoxExtent(FVector(TargetHalfDepthCm, 30, 30));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(GirlSaviorCombatChannels::HeroProjectile, ECR_Block);
        Target->SetRootComponent(Box);
        Box->RegisterComponent();
        const FVector Origin = Shooter.GetActorLocation();
        Target->SetActorLocation(Origin + FVector::ForwardVector * (ContactDistanceCm + TargetHalfDepthCm + Row->ProjectileRadius));
        auto* TargetVitals = NewObject<UGirlSaviorDamageReceiverComponent>(Target);
        Target->AddInstanceComponent(TargetVitals);
        TargetVitals->RegisterComponent();
        TestTrue(TEXT("Projectile target has undefended baseline health"), TargetVitals->InitializeVitals(
            FGirlSaviorVitals{}, EGirlSaviorFaction::Enemy));
        ActiveEncounter.BindAdmission(*TargetVitals);

        auto* Firearm = NewObject<UGirlSaviorFirearm>(Fire->GetOwner(), Row->FirearmClass);
        Firearm->Initialize(Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot()), *Row);
        FGirlSaviorWeaponShotCue Cue;
        if (!TestTrue(TEXT("Discharge the Pistol from the bound row"),
            Firearm->TryFire({&Shooter, &ActiveEncounter, Origin, FVector::ForwardVector, World->GetTimeSeconds()}, Cue))
            || !TestEqual(TEXT("One live projectile"), ActiveEncounter.LiveProjectiles.Num(), 1))
        {
            return;
        }
        const TWeakObjectPtr<AGirlSaviorTestProjectile> Projectile = *ActiveEncounter.LiveProjectiles.CreateConstIterator();
        const float FrameSeconds = 1.f / 120.f;
        const int32 FrameLimit = FMath::CeilToInt(Row->MaxDistance / (Row->ProjectileSpeed * FrameSeconds)) + 2;
        for (int32 Frame = 0; Frame < FrameLimit && Projectile.IsValid(); ++Frame)
        {
            Projectile->Tick(FrameSeconds);
        }
        TestFalse(TEXT("The projectile completes by impact or range"), Projectile.IsValid());
        TestEqual(TEXT("The target loses the expected actual projectile damage"), 100.0 - TargetVitals->GetHealth(), ExpectedDamage);
    };
    ShootAtContactDistance(*Encounter, *Hero, 100.0, 21.0);
    ShootAtContactDistance(*Encounter, *Hero, Pistol->MaxDistance - 20.0, 21.0);
    ShootAtContactDistance(*Encounter, *Hero, Pistol->MaxDistance + 20.0, 0.0);
    TestEqual(TEXT("The shared row still has authored damage"), Pistol->DamagePerProjectile, AuthoredPistolDamage);

    FText Error;
    auto* Catalog = NewObject<UGirlSaviorExpeditionUpgradeCatalog>(Encounter);
    const auto AddCard = [Catalog](const TCHAR* Id, EGirlSaviorUpgradeEffect Effect, double Magnitude)
    {
        auto& Card = Catalog->Cards.AddDefaulted_GetRef();
        Card.CardId = Id;
        Card.Effect = Effect;
        Card.Magnitude = Magnitude;
        Card.Title = FText::FromString(Id);
        Card.Condition = FText::FromString(Id);
        Card.Icon = NewObject<UTexture2D>(Catalog);
    };
    AddCard(TEXT("Fortress"), EGirlSaviorUpgradeEffect::MaxHealthBonus, 0.03);
    AddCard(TEXT("LightStep"), EGirlSaviorUpgradeEffect::WalkSpeedBonus, 0.03);
    AddCard(TEXT("HardSkin"), EGirlSaviorUpgradeEffect::PhysicalResistanceBonus, 0.03);
    Encounter->CampRunId = FGuid(16, 4, 1, 1);
    Encounter->UpgradeRun = NewObject<UGirlSaviorExpeditionUpgradeRun>(Encounter);
    auto& UpgradeRun = *Encounter->UpgradeRun;
    const FGirlSaviorUpgradeSourceKey Source{EGirlSaviorUpgradeSourceKind::Campfire, TEXT("PermanentCombat.Hearth")};
    const auto BeforeFortress = Encounter->CaptureExpeditionUpgradeBuild();
    const auto Preview = GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(BeforeFortress, Catalog->Cards[0]);
    TestTrue(TEXT("Fortress previews 108 HP using three percent of authored health"),
        Preview.IsSet() && FMath::IsNearlyEqual(Preview->ProjectedValue, 108.0));
    if (!TestTrue(TEXT("Confirm Fortress from a real expedition upgrade offer"),
        UpgradeRun.TryInitialize(Encounter->CampRunId, *Catalog, Error)
        && UpgradeRun.TryQueueReward(Encounter->CampRunId, Source)
        && UpgradeRun.TryResolveNextOffer(BeforeFortress, Error)
        && Encounter->TryConfirmExpeditionUpgrade(*Controller, Encounter->CampRunId, Source, TEXT("Fortress"), Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Fortress grants three health on top of Health I"), Receiver->GetHealth(), 108.0);
    TestEqual(TEXT("Fortress raises the maximum to 108"), Receiver->GetMaxHealth(), 108.0);
    TestEqual(TEXT("Fortress leaves the authored barrier alone"), Receiver->GetBarrier(), 8.0);

    FGirlSaviorDamageSpec Hit;
    Hit.Magical = 35.0f;
    Hit.Delivery = EGirlSaviorDamageDelivery::Area;
    Hit.SourceFaction = EGirlSaviorFaction::Enemy;
    TestEqual(TEXT("The hit wounds the authoritative pawn"), Receiver->ResolveDamage(Hit).HealthLost, 27.0);
    const double WoundedHealth = Receiver->GetHealth();
    Controller->UnPossess();
    Encounter->TryRebindHero(nullptr);
    Controller->Possess(Hero);
    TestTrue(TEXT("Rebind the same Camp pawn"), Encounter->TryRebindHero(Hero));
    TestEqual(TEXT("Rebinding a pawn preserves its wounded HP"), Receiver->GetHealth(), WoundedHealth);
    TestEqual(TEXT("Rebinding a pawn preserves its spent barrier"), Receiver->GetBarrier(), 0.0);
    TestTrue(TEXT("Install a temporary fire-rate modifier"), Hero->GetFireComponent()->SetSupportRateMultiplier(1.25f));
    TestEqual(TEXT("The modifier leaves the already committed deadline intact"),
        Hero->GetFireComponent()->GetNextShotGameTime(), 0.125);

    auto* Replacement = SpawnHero(300);
    if (!TestTrue(TEXT("Bind a replacement Camp pawn"), Encounter->TryRebindHero(Replacement)))
    {
        return false;
    }
    auto* ReplacementVitals = Replacement->GetDamageReceiver();
    TestEqual(TEXT("Replacing the pawn preserves the run's HP"), ReplacementVitals->GetHealth(), WoundedHealth);
    TestEqual(TEXT("Replacing the pawn restores Fortress over Health I"), ReplacementVitals->GetMaxHealth(), 108.0);
    TestEqual(TEXT("The replacement initializes its own authored barrier"), ReplacementVitals->GetBarrier(), 8.0);
    TestEqual(TEXT("The earlier pawn clears Fortress back to its permanent health cap"), Receiver->GetMaxHealth(), 105.0);
    TestEqual(TEXT("Keep the equipped Pistol in slot three"), Replacement->GetFireComponent()->GetActiveWeaponSlot(), 2);
    TestEqual(TEXT("Keep the first slot empty"), Replacement->GetFireComponent()->GetWeaponSlotId(0), NAME_None);
    TestEqual(TEXT("Keep the second slot empty"), Replacement->GetFireComponent()->GetWeaponSlotId(1), NAME_None);
    TestEqual(TEXT("Keep the outstanding fire deadline"), Replacement->GetFireComponent()->GetNextShotGameTime(), 0.125);

    if (!TestTrue(TEXT("Destroy the possessed pawn while keeping its controller"), Replacement->Destroy()
        && IsValid(Controller) && Controller->GetPawn() == nullptr))
    {
        return false;
    }
    TestTrue(TEXT("Pawn EndPlay captures health before the encounter observes the possession loss"),
        Encounter->SuspendedHeroHealth.IsSet() && Encounter->SuspendedHeroHealth.GetValue() == WoundedHealth);
    auto* AfterDestroyedPawn = SpawnHero(600);
    if (!TestTrue(TEXT("Bind after the old pawn has been destroyed"), Encounter->TryRebindHero(AfterDestroyedPawn)))
    {
        return false;
    }
    TestEqual(TEXT("A destroyed pawn's last authoritative HP survives handoff"),
        AfterDestroyedPawn->GetDamageReceiver()->GetHealth(), WoundedHealth);

    auto* LowerCapReplacement = SpawnHero(900, 50.f);
    if (!TestTrue(TEXT("Bind a Camp pawn with a smaller health cap"), Encounter->TryRebindHero(LowerCapReplacement)))
    {
        return false;
    }
    const auto* LowerCapVitals = LowerCapReplacement->GetDamageReceiver();
    TestEqual(TEXT("Clamp carried HP to the replacement's lower resolved cap"), LowerCapVitals->GetHealth(), 54.0);
    Encounter->CloseExpeditionUpgrades();
    TestEqual(TEXT("Clearing Fortress restores the permanent cap"), LowerCapVitals->GetMaxHealth(), 52.5);
    TestEqual(TEXT("Clearing Fortress clamps health above the permanent cap"), LowerCapVitals->GetHealth(), 52.5);
    Encounter->UnbindHero();

    auto* RankZeroEncounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    RankZeroEncounter->SafeArea = Encounter->SafeArea;
    RankZeroEncounter->bCampOrigin = true;
    RankZeroEncounter->RunState = EGirlSaviorRunState::Active;
    RankZeroEncounter->RunWeaponSlots = Encounter->RunWeaponSlots;
    RankZeroEncounter->RunWeaponSlots[2].Row = ControlPistol;
    auto* RankZeroHero = SpawnHero(3000);
    if (!TestTrue(TEXT("Bind a fresh rank-zero run"), RankZeroEncounter->BindHero(*RankZeroHero)))
    {
        return false;
    }
    TestEqual(TEXT("A fresh rank-zero run starts at 100 health"), RankZeroHero->GetDamageReceiver()->GetHealth(), 100.0);
    TestEqual(TEXT("A fresh rank-zero run has a 100-health cap"), RankZeroHero->GetDamageReceiver()->GetMaxHealth(), 100.0);
    ShootAtContactDistance(*RankZeroEncounter, *RankZeroHero, 100.0, 20.0);
    ShootAtContactDistance(*RankZeroEncounter, *RankZeroHero, Pistol->MaxDistance - 20.0, 20.0);
    ShootAtContactDistance(*RankZeroEncounter, *RankZeroHero, Pistol->MaxDistance + 20.0, 0.0);
    return true;
}

#endif
