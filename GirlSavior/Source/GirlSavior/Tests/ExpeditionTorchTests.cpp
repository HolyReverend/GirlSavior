#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Characters/GirlSaviorTorchSettings.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

namespace
{
constexpr TCHAR TorchFixtureHeroClass[] = TEXT("/Game/Blueprints/Combat/BP_CombatCharacter.BP_CombatCharacter_C");
constexpr TCHAR TorchFixtureControllerClass[] = TEXT("/Game/Blueprints/Core/BP_PlayerController.BP_PlayerController_C");

struct FTorchCombatFixture
{
    FTorchCombatFixture()
        : World(UWorld::CreateWorld(EWorldType::Game, false)), LocalPlayer(NewObject<ULocalPlayer>(GEngine))
    {
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        LocalPlayer->PlayerAdded(nullptr, 0);
        World->InitializeActorsForPlay(FURL());
        World->GetWorldSettings()->NotifyBeginPlay();
    }

    ~FTorchCombatFixture()
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        LocalPlayer->PlayerRemoved();
        GEngine->DestroyWorldContext(World);
    }

    bool SpawnAndPossessCombatHero()
    {
        UClass* ControllerClass = LoadClass<AGirlSaviorPlayerController>(nullptr, TorchFixtureControllerClass);
        if (!ControllerClass)
        {
            return false;
        }
        Controller = World->SpawnActor<AGirlSaviorPlayerController>(ControllerClass);
        Hero = SpawnHero(FVector(300, 0, 100));
        if (!Controller || !Hero)
        {
            return false;
        }
        Controller->SetPlayer(LocalPlayer);
        Controller->Possess(Hero);
        return Controller->GetPawn() == Hero;
    }

    AGirlSaviorCharacter* SpawnHero(const FVector& Location) const
    {
        UClass* HeroClass = LoadClass<AGirlSaviorCharacter>(nullptr, TorchFixtureHeroClass);
        return HeroClass ? World->SpawnActor<AGirlSaviorCharacter>(HeroClass, Location, FRotator::ZeroRotator) : nullptr;
    }

    AGirlSaviorCombatEncounter* SpawnEncounter() const
    {
        auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
        Encounter->FirstRoomVolume->SetBoxExtent(FVector(1000));
        Encounter->ExitVolume->SetRelativeLocation(FVector(3000, 0, 0));
        Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-800, 0, 100), FRotator::ZeroRotator);
        Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(100));
        Hero->UpdateOverlaps();
        return Encounter;
    }

    UWorld* const World;
    ULocalPlayer* const LocalPlayer;
    AGirlSaviorPlayerController* Controller = nullptr;
    AGirlSaviorCharacter* Hero = nullptr;
};

float SelectExpectedTorchRadius(float BaseRadiusCm, float ExtendedRadiusCm)
{
#if UE_BUILD_DEVELOPMENT
    if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorExtendedTorch")))
    {
        return ExtendedRadiusCm;
    }
#endif
    return BaseRadiusCm;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorUpgradeStatsAndRebindTest,
    "GirlSavior.Expeditions.Upgrades.StatsAndRebind",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGirlSaviorUpgradeStatsAndRebindTest::RunTest(const FString& Parameters)
{
    FTorchCombatFixture Fixture;
    if (!TestTrue(TEXT("The fixture binds a local combat hero"), Fixture.SpawnAndPossessCombatHero()))
    {
        return false;
    }
    auto* Hero = Fixture.Hero;
    Hero->TorchSettings = nullptr;
    auto* Receiver = Hero->GetDamageReceiver();
    if (!TestTrue(TEXT("Fixture vitals"), Receiver->InitializeVitals(
        FGirlSaviorVitals{100.f, 0.f, 0.1f, 0.f}, EGirlSaviorFaction::Hero)))
    {
        return false;
    }
    auto* Encounter = Fixture.SpawnEncounter();
    auto* Enemy = Fixture.World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(800, 0, 100), FRotator::ZeroRotator);
    Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(Enemy);
    Encounter->PlacedEnemies = {Enemy};
    Encounter->Tick(0.0f);
    if (!TestEqual(TEXT("The encounter publishes the hero"), Encounter->GetHero(), Hero))
    {
        return false;
    }

    auto* Catalog = NewObject<UGirlSaviorExpeditionUpgradeCatalog>();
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
    AddCard(TEXT("ClearLight"), EGirlSaviorUpgradeEffect::TorchRadiusMultiplier, 1.08);
    Encounter->CampRunId = FGuid(10, 2, 1, 1);
    Encounter->UpgradeRun = NewObject<UGirlSaviorExpeditionUpgradeRun>(Encounter);
    auto& Run = *Encounter->UpgradeRun;
    FText Error;
    const FGirlSaviorUpgradeSourceKey Source{EGirlSaviorUpgradeSourceKind::Campfire, TEXT("Fixture.Hearth")};
    if (!TestTrue(TEXT("The starter fixture initializes and queues"), Run.TryInitialize(Encounter->CampRunId, *Catalog, Error)
        && Run.TryQueueReward(Encounter->CampRunId, Source)))
    {
        return false;
    }

    FGirlSaviorDamageSpec Hit;
    Hit.SourceFaction = EGirlSaviorFaction::Enemy;
    Hit.Delivery = EGirlSaviorDamageDelivery::Area;
    Hit.Magical = 28.f;
    Receiver->ResolveDamage(Hit);
    TestEqual(TEXT("The hero is wounded before Fortress"), Receiver->GetHealth(), 72.0);
    const auto Before = Encounter->CaptureExpeditionUpgradeBuild();
    const auto Preview = GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(Before, Catalog->Cards[0]);
    TestTrue(TEXT("Fortress can be previewed"), Preview.IsSet());
    if (Preview.IsSet())
    {
        TestEqual(TEXT("Fortress previews 75/103"), Preview->ProjectedHealth, 75.0);
        TestEqual(TEXT("Fortress previews the cap"), Preview->ProjectedValue, 103.0);
    }
    TestEqual(TEXT("Preview leaves live HP untouched"), Receiver->GetHealth(), 72.0);
    if (!TestTrue(TEXT("The fixture resolves a real offer"), Run.TryResolveNextOffer(Before, Error)))
    {
        return false;
    }
    int32 VitalsEvents = 0;
    const auto VitalsHandle = Receiver->OnVitalsChanged.AddLambda([&] { ++VitalsEvents; });
    TestTrue(TEXT("Confirm Fortress through the encounter"), Encounter->TryConfirmExpeditionUpgrade(
        *Fixture.Controller, Encounter->CampRunId, Source, TEXT("Fortress"), Error));
    Receiver->OnVitalsChanged.Remove(VitalsHandle);
    TestEqual(TEXT("Fortress publishes one non-damage vitals update"), VitalsEvents, 1);
    TestEqual(TEXT("Fortress grants exactly the capacity increase"), Receiver->GetHealth(), 75.0);
    TestEqual(TEXT("Fortress sets the live cap"), Receiver->GetMaxHealth(), 103.0);
    TestFalse(TEXT("A stale confirmation cannot grant health again"), Encounter->TryConfirmExpeditionUpgrade(
        *Fixture.Controller, Encounter->CampRunId, Source, TEXT("Fortress"), Error));
    Fixture.Controller->UnPossess();
    Encounter->Tick(0.0f);
    Fixture.Controller->Possess(Hero);
    Encounter->Tick(0.0f);
    TestEqual(TEXT("A wounded same-pawn rebind keeps exactly 75 health"), Receiver->GetHealth(), 75.0);

    auto* Movement = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
    Movement->SetMovementMode(MOVE_Walking);
    const auto DashCooldown = Movement->GetDashCooldownRemaining();
    auto PermanentWalkBonusBuild = Before;
    PermanentWalkBonusBuild.ResolvedWalkSpeedCmPerSecond = 550.0;
    const auto WalkPreview = GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(PermanentWalkBonusBuild,
        Catalog->Cards[1]);
    TestTrue(TEXT("Light Step adds three percent of base on top of a permanent bonus"),
        WalkPreview.IsSet() && WalkPreview->ProjectedValue == 565.0);
    TestTrue(TEXT("Apply Light Step to its movement owner"), Encounter->TryApplyExpeditionUpgrade(Catalog->Cards[1], Error));
    TestEqual(TEXT("Normal walk speed gains 15 cm/s"), Movement->GetMaxSpeed(), 515.f);
    TestEqual(TEXT("Light Step leaves dash cooldown unchanged"), Movement->GetDashCooldownRemaining(), DashCooldown);
    auto* Torch = Encounter->ExpeditionTorch.Get();
    if (!TestNotNull(TEXT("The bound hero retains a registered Torch"), Torch))
    {
        return false;
    }
    const float BaseTorchRadius = SelectExpectedTorchRadius(950.f, 1250.f);
    TestTrue(TEXT("Apply Clear Light to the bound Torch"), Encounter->TryApplyExpeditionUpgrade(Catalog->Cards[2], Error));
    TestEqual(TEXT("The active light is the same component"), Encounter->ExpeditionTorch.Get(), Torch);
    TestTrue(TEXT("Clear Light applies eight percent to the selected preset"),
        FMath::IsNearlyEqual(Torch->AttenuationRadius, BaseTorchRadius * 1.08f, 0.01f));
    FGirlSaviorExpeditionUpgradeCardDefinition HardSkin;
    HardSkin.Effect = EGirlSaviorUpgradeEffect::PhysicalResistanceBonus;
    HardSkin.Magnitude = 0.03;
    auto NearResistanceLimit = Before;
    NearResistanceLimit.ResolvedPhysicalResistance = 0.99;
    const auto ResistancePreview = GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(NearResistanceLimit, HardSkin);
    TestTrue(TEXT("Hard Skin clips to 100 percent physical resistance"),
        ResistancePreview.IsSet() && ResistancePreview->ProjectedValue == 1.0);
    TestTrue(TEXT("Apply Hard Skin to the receiver"), Encounter->TryApplyExpeditionUpgrade(HardSkin, Error));
    TestTrue(TEXT("Mixed damage uses the new physical resistance only"),
        FMath::IsNearlyEqual(Receiver->ComputeResistedDamage(10.f, 10.f), 18.7, 0.00001));

    FGirlSaviorExpeditionUpgradeCardDefinition Lightning;
    Lightning.Effect = EGirlSaviorUpgradeEffect::ChainLightningDamageMultiplier;
    Lightning.Magnitude = 1.20;
    Lightning.RequiredHeroineId = TEXT("Liora");
    Lightning.RequiredAbilityEffectKey = TEXT("ChainLightning");
    auto LioraInSecondSlot = Before;
    LioraInSecondSlot.ConfirmedSupportSlots[1] = {TEXT("Liora"), TEXT("ChainLightning"), 13.2};
    const auto LightningPreview = GirlSavior::ExpeditionUpgrades::BuildExpeditionUpgradePreview(LioraInSecondSlot, Lightning);
    TestTrue(TEXT("Lightning preview identifies its affected stat and selected support slot"),
        LightningPreview.IsSet() && LightningPreview->AffectedEffect == Lightning.Effect
        && LightningPreview->AffectedSupportSlotIndex == 1
        && FMath::IsNearlyEqual(LightningPreview->ProjectedValue, 15.84, 0.00001));

    Hit.Magical = 74.f;
    Receiver->ResolveDamage(Hit);
    TestEqual(TEXT("The hero is at one HP"), Receiver->GetHealth(), 1.0);
    Fixture.Controller->UnPossess();
    Encounter->Tick(0.0f);
    Fixture.Controller->Possess(Hero);
    Encounter->Tick(0.0f);
    TestEqual(TEXT("Same-pawn handoff retains the exact wounded health"), Receiver->GetHealth(), 1.0);
    TestEqual(TEXT("Same-pawn handoff retains the installed cap"), Receiver->GetMaxHealth(), 103.0);
    auto* Replacement = Fixture.SpawnHero(FVector(400, 0, 100));
    if (!TestNotNull(TEXT("A fresh replacement is available"), Replacement))
    {
        return false;
    }
    Fixture.Controller->Possess(Replacement);
    Encounter->Tick(0.0f);
    TestEqual(TEXT("The earlier receiver retains its one HP"), Receiver->GetHealth(), 1.0);
    TestEqual(TEXT("The earlier receiver returns to baseline cap"), Receiver->GetMaxHealth(), 100.0);
    auto* ReplacementReceiver = Replacement->GetDamageReceiver();
    TestEqual(TEXT("A fresh replacement spawns at the upgraded cap"),
        ReplacementReceiver->GetHealth(), ReplacementReceiver->GetMaxHealth());
    TestTrue(TEXT("A fresh replacement receives the acquired effect"),
        ReplacementReceiver->GetMaxHealth() > ReplacementReceiver->GetBaseMaxHealth());
    const double UpgradedCap = ReplacementReceiver->GetMaxHealth();
    TestTrue(TEXT("Install support reserve to absorb the next hit"), ReplacementReceiver->InstallSupportBarrier(4.0));
    Hit.Magical = 1.f;
    const auto AbsorbedHit = ReplacementReceiver->ResolveDamage(Hit);
    TestEqual(TEXT("A fully absorbed hit costs zero health at the upgraded cap"), AbsorbedHit.HealthLost, 0.0);
    TestEqual(TEXT("The upgraded health survives a fully absorbed hit"), ReplacementReceiver->GetHealth(), UpgradedCap);
    Fixture.Controller->UnPossess();
    Encounter->Tick(0.0f);
    Fixture.Controller->Possess(Replacement);
    Encounter->Tick(0.0f);
    TestEqual(TEXT("A full same-pawn rebind keeps upgraded health"), ReplacementReceiver->GetHealth(), UpgradedCap);

    auto* RejectedPawn = Fixture.SpawnHero(FVector(600, 0, 100));
    if (!TestNotNull(TEXT("A replacement for rollback is available"), RejectedPawn))
    {
        return false;
    }
    Encounter->SupportRun = NewObject<UGirlSaviorSupportRun>(Encounter);
    AddExpectedMessage(TEXT("Camp support attach failed:"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);
    Fixture.Controller->Possess(RejectedPawn);
    Encounter->Tick(0.0f);
    TestNull(TEXT("The failed bind never publishes its pawn"), Encounter->GetHero());
    const auto* RejectedReceiver = RejectedPawn->GetDamageReceiver();
    TestEqual(TEXT("The failed bind rolls back the cap"), RejectedReceiver->GetMaxHealth(), RejectedReceiver->GetBaseMaxHealth());
    TestEqual(TEXT("The failed bind rolls health back to the baseline cap"),
        RejectedReceiver->GetHealth(), RejectedReceiver->GetBaseMaxHealth());
    Encounter->SupportRun = nullptr;

    auto* WoundedReplacement = Fixture.SpawnHero(FVector(500, 0, 100));
    if (!TestNotNull(TEXT("A previously initialized replacement is available"), WoundedReplacement))
    {
        return false;
    }
    auto* WoundedReceiver = WoundedReplacement->GetDamageReceiver();
    TestTrue(TEXT("Initialize replacement vitals"), WoundedReceiver->InitializeVitals(
        FGirlSaviorVitals{100.f, 0.f, 0.f, 0.f}, EGirlSaviorFaction::Hero));
    Hit.Magical = 44.f;
    WoundedReceiver->ResolveDamage(Hit);
    Fixture.Controller->Possess(WoundedReplacement);
    Encounter->Tick(0.0f);
    TestEqual(TEXT("A preinitialized replacement keeps its health"), WoundedReceiver->GetHealth(), 56.0);
    TestEqual(TEXT("A preinitialized replacement inherits the upgraded cap"), WoundedReceiver->GetMaxHealth(), 103.0);
    Hit.Magical = 100.f;
    const auto Defeat = WoundedReceiver->ResolveDamage(Hit);
    TestTrue(TEXT("The lethal hit resolves before deferred vitals cleanup"), Defeat.bKilled);
    TestEqual(TEXT("Defeat leaves health at zero"), WoundedReceiver->GetHealth(), 0.0);
    TestEqual(TEXT("Defeat removes the upgraded cap"), WoundedReceiver->GetMaxHealth(), 100.0);
    TestNull(TEXT("Run closure drops acquired upgrade state"), Encounter->GetExpeditionUpgradeRun());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionTorchLifecycleTest, "GirlSavior.Expeditions.Torch.Lifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionTorchLifecycleTest::RunTest(const FString& Parameters)
{
    FTorchCombatFixture Fixture;
    if (!TestTrue(TEXT("Possess a standalone combat hero through the authored local input controller"),
        Fixture.SpawnAndPossessCombatHero()))
    {
        return false;
    }

    auto* Hero = Fixture.Hero;
    auto* Body = Hero->FindBodyMesh();
    if (!TestNotNull(TEXT("The saved combat pawn has a body mesh"), Body))
    {
        return false;
    }
    Body->SetCastShadow(true);
    Hero->TorchSettings = nullptr;
    auto* Encounter = Fixture.SpawnEncounter();
    auto* Enemy = Fixture.World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(800, 0, 100), FRotator::ZeroRotator);
    Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(Enemy);
    Encounter->PlacedEnemies = {Enemy};

    TestFalse(TEXT("The fixture has no combat feedback presenter"), Encounter->HasFeedbackPresenter());
    TestEqual(TEXT("The unbound hero has no point light"), TInlineComponentArray<UPointLightComponent*>(Hero).Num(), 0);
    Encounter->Tick(0.0f);
    TestEqual(TEXT("The normal encounter tick binds the possessed hero"), Encounter->GetHero(), Hero);
    TInlineComponentArray<UPointLightComponent*> Lights(Hero);
    if (!TestEqual(TEXT("The combat hero has exactly one Torch"), Lights.Num(), 1))
    {
        return false;
    }
    UPointLightComponent* Torch = Lights[0];
    TestEqual(TEXT("The hero owns the Torch"), Torch->GetOwner(), static_cast<AActor*>(Hero));
    TestEqual(TEXT("The Torch is attached to the hero root"), Torch->GetAttachParent(), Hero->GetRootComponent());
    TestTrue(TEXT("The Torch is registered"), Torch->IsRegistered());
    TestEqual(TEXT("The Torch is movable"), Torch->Mobility.GetValue(), EComponentMobility::Movable);
    TestEqual(TEXT("The Torch uses lumens"), Torch->GetLightUnits(), ELightUnits::Lumens);
    TestEqual(TEXT("The CP4 fallback uses 3600 lumens"), Torch->Intensity, 3600.f);
    TestTrue(TEXT("The Torch casts world shadows"), Torch->CastShadows);
    TestFalse(TEXT("The holder's body shadow is suppressed while bound"), Body->CastShadow);
    const float FallbackRadiusCm = SelectExpectedTorchRadius(950.f, 1250.f);
    TestEqual(TEXT("Missing settings use the CP4 fallback radius for the active preset"),
        Torch->AttenuationRadius, FallbackRadiusCm);
    TestEqual(TEXT("Torch local offset"), Torch->GetRelativeLocation(), FVector(0, 0, 110));
    TestEqual(TEXT("Torch source radius"), Torch->SourceRadius, 22.f);
    TestTrue(TEXT("The CP4 fallback retains the saved tint"), Torch->GetLightColor().Equals(
        FLinearColor(FLinearColor(1.f, 0.78f, 0.50f).ToFColor(true))));

    Encounter->Tick(0.0f);
    Lights = TInlineComponentArray<UPointLightComponent*>(Hero);
    TestTrue(TEXT("Another tick keeps the same single light"), Lights.Num() == 1 && Lights[0] == Torch);

    Fixture.Controller->UnPossess();
    Encounter->Tick(0.0f);
    TestEqual(TEXT("Unpossession removes the old light"), TInlineComponentArray<UPointLightComponent*>(Hero).Num(), 0);
    TestFalse(TEXT("The released light is unregistered"), Torch->IsRegistered());
    TestTrue(TEXT("Unpossession restores the original body shadow"), Body->CastShadow);

    Hero->TorchSettings = NewObject<UGirlSaviorTorchSettings>(Hero);
    Hero->TorchSettings->BaseRadiusCm = 2000.f;
    Hero->TorchSettings->ExtendedRadiusCm = 1900.f;
    Hero->TorchSettings->LocalOffsetCm = FVector(10, 20, 200);
    AddExpectedMessage(TEXT("Invalid expedition Torch settings"), ELogVerbosity::Warning,
        EAutomationExpectedMessageFlags::Contains, 1);
    Fixture.Controller->Possess(Hero);
    Encounter->Tick(0.0f);
    Lights = TInlineComponentArray<UPointLightComponent*>(Hero);
    if (!TestEqual(TEXT("Rebinding the same pawn installs one fresh light"), Lights.Num(), 1))
    {
        return false;
    }
    TestTrue(TEXT("Rebinding never reuses a destroyed component"), Lights[0] != Torch);
    TestEqual(TEXT("An inverted radius pair falls back"), Lights[0]->AttenuationRadius, FallbackRadiusCm);
    TestEqual(TEXT("Invalid tuning falls back as a whole"), Lights[0]->GetRelativeLocation(), FVector(0, 0, 110));

    auto* Replacement = Fixture.SpawnHero(FVector(500, 0, 100));
    if (!TestNotNull(TEXT("Spawn a replacement combat pawn"), Replacement))
    {
        return false;
    }
    Replacement->TorchSettings = NewObject<UGirlSaviorTorchSettings>(Replacement);
    Replacement->TorchSettings->BaseRadiusCm = 1010.f;
    Replacement->TorchSettings->ExtendedRadiusCm = 1330.f;
    Fixture.Controller->Possess(Replacement);
    Encounter->Tick(0.0f);
    TestEqual(TEXT("Replacing the hero cleans up the old pawn"), TInlineComponentArray<UPointLightComponent*>(Hero).Num(), 0);
    TestEqual(TEXT("The encounter binds the replacement pawn"), Encounter->GetHero(), Replacement);
    Lights = TInlineComponentArray<UPointLightComponent*>(Replacement);
    if (!TestEqual(TEXT("The replacement has precisely one Torch"), Lights.Num(), 1))
    {
        return false;
    }
    Torch = Lights[0];
    TestEqual(TEXT("The replacement Torch reads the selected radius from valid tuning"),
        Torch->AttenuationRadius, SelectExpectedTorchRadius(1010.f, 1330.f));

    FGirlSaviorDamageSpec LethalHit;
    LethalHit.Delivery = EGirlSaviorDamageDelivery::Area;
    LethalHit.SourceFaction = EGirlSaviorFaction::Enemy;
    LethalHit.Physical = 10000.f;
    TestTrue(TEXT("The replacement hero receives a lethal hit"), Replacement->GetDamageReceiver()->ResolveDamage(LethalHit).bKilled);
    TestEqual(TEXT("The encounter enters defeat"), Encounter->GetRunState(), EGirlSaviorRunState::Defeated);
    Encounter->Tick(0.0f);
    Lights = TInlineComponentArray<UPointLightComponent*>(Replacement);
    TestTrue(TEXT("Defeat presentation retains the same light"), Lights.Num() == 1 && Lights[0] == Torch && Torch->IsRegistered());
    TestTrue(TEXT("Destroy the bound encounter"), Encounter->Destroy());
    TestEqual(TEXT("Encounter teardown removes the current light"), TInlineComponentArray<UPointLightComponent*>(Replacement).Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionTorchFailedBindTest, "GirlSavior.Expeditions.Torch.FailedInitialization",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionTorchFailedBindTest::RunTest(const FString& Parameters)
{
    FTorchCombatFixture Fixture;
    if (!TestTrue(TEXT("Possess the standalone combat pawn"), Fixture.SpawnAndPossessCombatHero()))
    {
        return false;
    }
    auto* Encounter = Fixture.SpawnEncounter();
    // A nonempty array reaches the per-enemy check after successful pawn setup.
    Encounter->PlacedEnemies = {nullptr};
    bool bRegisteredTorchAtPublication = false;
    const FDelegateHandle Publication = Encounter->OnHeroChanged.AddLambda([&](AGirlSaviorCharacter* Pawn)
    {
        if (Pawn)
        {
            const TInlineComponentArray<UPointLightComponent*> PawnLights(Pawn);
            bRegisteredTorchAtPublication = PawnLights.Num() == 1
                && PawnLights[0]->GetOwner() == Pawn && PawnLights[0]->IsRegistered();
        }
    });
    AddExpectedError(TEXT("Invalid combat enemy"), EAutomationExpectedErrorFlags::Contains, 1);
    Encounter->Tick(0.0f);
    Encounter->OnHeroChanged.Remove(Publication);
    TestTrue(TEXT("The Torch was registered and owned before the bound pawn was published"), bRegisteredTorchAtPublication);
    TestNull(TEXT("Failed placed-enemy validation releases the partially bound hero"), Encounter->GetHero());
    TestEqual(TEXT("Failed initialization leaves zero point lights on the pawn"),
        TInlineComponentArray<UPointLightComponent*>(Fixture.Hero).Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorNonExpeditionTorchTest, "GirlSavior.Expeditions.Torch.CampAndDemo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorNonExpeditionTorchTest::RunTest(const FString& Parameters)
{
    UWorld* FixtureWorld = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(FixtureWorld);
    ON_SCOPE_EXIT
    {
        FixtureWorld->DestroyWorld(false);
        GEngine->DestroyWorldContext(FixtureWorld);
    };
    const TCHAR* SavedEntryPoints[] = {TEXT("/Game/Maps/TestMaps/CampPrototype.CampPrototype"), TEXT("/Game/Maps/Demo.Demo")};
    for (const TCHAR* SavedEntryPoint : SavedEntryPoints)
    {
        const auto* SavedWorld = LoadObject<UWorld>(nullptr, SavedEntryPoint);
        if (!TestNotNull(SavedEntryPoint, SavedWorld) || !TestNotNull(TEXT("The map has a saved level"), SavedWorld->PersistentLevel.Get()))
        {
            continue;
        }
        const auto* WorldSettings = SavedWorld->PersistentLevel->GetWorldSettings();
        const auto* GameMode = WorldSettings && WorldSettings->DefaultGameMode
            ? WorldSettings->DefaultGameMode->GetDefaultObject<AGameModeBase>() : nullptr;
        if (!TestNotNull(TEXT("The entry point has an authored GameMode"), GameMode))
        {
            continue;
        }
        const bool bHasEncounter = SavedWorld->PersistentLevel->Actors.ContainsByPredicate([](const AActor* Actor)
        {
            return IsValid(Actor) && Actor->IsA<AGirlSaviorCombatEncounter>();
        });
        TestFalse(TEXT("The entry point has no combat encounter to bind its pawn"), bHasEncounter);
        UClass* PawnClass = GameMode->DefaultPawnClass.Get();
        if (!TestTrue(TEXT("The saved GameMode selects a GirlSavior pawn"), PawnClass && PawnClass->IsChildOf<AGirlSaviorCharacter>()))
        {
            continue;
        }
        auto* Pawn = FixtureWorld->SpawnActor<AGirlSaviorCharacter>(PawnClass, FVector(0, 0, 100), FRotator::ZeroRotator);
        if (TestNotNull(TEXT("Spawn the entry point's real pawn class"), Pawn))
        {
            TestEqual(TEXT("An ordinary Camp or Demo pawn starts with no Torch"),
                TInlineComponentArray<UPointLightComponent*>(Pawn).Num(), 0);
            Pawn->Destroy();
        }
    }
    return true;
}

#endif
