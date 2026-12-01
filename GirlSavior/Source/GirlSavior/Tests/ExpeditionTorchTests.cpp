#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorTorchSettings.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/LocalPlayer.h"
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
