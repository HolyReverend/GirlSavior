#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSpatial.h"
#include "Enemies/GirlSaviorEnemyAIController.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TargetPoint.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionCampfire.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Navigation/PathFollowingComponent.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"

namespace
{
struct FCampfireLifecycleFixture
{
    explicit FCampfireLifecycleFixture(bool bUseGameplayController = false, bool bDeferBeginPlay = false)
        : World(UWorld::CreateWorld(EWorldType::Game, false))
    {
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
        Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
        Campfire = World->SpawnActor<AGirlSaviorExpeditionCampfire>(CampfireLocation, FRotator::ZeroRotator);
        Campfire->SourceId = TEXT("Campfire.Fixture.Hearth");
        Campfire->BurnDurationSeconds = 1.f;
        Campfire->FadeWarningSeconds = 0.25f;
        Campfire->Boundary = World->SpawnActor<AGirlSaviorSafeArea>(CampfireLocation, FRotator(0, 15, 0));
        Campfire->Boundary->bStartsActive = false;
        Campfire->Boundary->SafeVolume->SetBoxExtent(FVector(130, 130, 115));
        auto* Anchor = World->SpawnActor<AActor>();
        auto* AnchorRoot = NewObject<USceneComponent>(Anchor);
        Anchor->SetRootComponent(AnchorRoot);
        AnchorRoot->RegisterComponent();
        Anchor->SetActorLocation(FVector(100, 40, 90));
        Campfire->EgressAnchors = {Anchor};
        Route->Campfire = Campfire;

        Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-320, 0, 90), FRotator::ZeroRotator);
        Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(60, 60, 110));
        auto* Arena = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(0, 0, 90), FRotator::ZeroRotator);
        auto* Final = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(1000, 0, 90), FRotator::ZeroRotator);
        Arena->RoomId = TEXT("Campfire.Fixture.Arena");
        Final->RoomId = TEXT("Campfire.Fixture.Final");
        Arena->Volume->SetBoxExtent(FVector(490, 440, 150));
        Final->Volume->SetBoxExtent(FVector(490, 440, 150));
        auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(500, 0, 90), FRotator::ZeroRotator);
        Gate->bStartsOpen = false;
        Gate->SetOpen(false);
        Arena->Neighbors = {{Final, Gate}};
        Final->Neighbors = {{Arena, Gate}};
        Encounter->Rooms = {Arena, Final};

        auto* Bounds = World->SpawnActor<ATriggerBox>(Arena->GetActorLocation(), FRotator::ZeroRotator);
        CastChecked<UBoxComponent>(Bounds->GetCollisionComponent())->SetBoxExtent(FVector(400));
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(140, 180, 90), FRotator::ZeroRotator);
        Enemy->FixtureRoomBounds = Bounds;
        Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(World);
        Enemy->Definition->Role = EGirlSaviorEnemyRole::Pursuer;
        Encounter->PlacedEnemies = {Enemy};

        Route->MissionId = TEXT("Campfire.Fixture");
        Route->EarlyExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::EarlyExtraction,
            TEXT("Campfire.Fixture.Early"), FVector(330, 0, 90));
        Route->FinalExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::FinalExtraction,
            TEXT("Campfire.Fixture.Exit"), FVector(1200, 0, 90));
        Spec.MissionId = Route->MissionId;
        Spec.Mode = EGirlSaviorExpeditionMode::CombatClear;
        Spec.EnemyRoles = {EGirlSaviorEnemyRole::Pursuer};
        Spec.Rooms = {{Arena->RoomId, EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies},
            {Final->RoomId, EGirlSaviorExpeditionRoomRule::PassThrough}};

        Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(-100, 300, 90), FRotator::ZeroRotator);
        Hero->GetCharacterMovement()->DisableMovement();
        FGirlSaviorVitals Vitals;
        Vitals.MaxHealth = 50.f;
        Hero->GetDamageReceiver()->InitializeVitals(Vitals, EGirlSaviorFaction::Hero);
        APlayerController* FixtureController = nullptr;
        if (bUseGameplayController)
        {
            UClass* ControllerClass = LoadClass<AGirlSaviorPlayerController>(nullptr,
                TEXT("/Game/Blueprints/Core/BP_PlayerController.BP_PlayerController_C"));
            Controller = World->SpawnActor<AGirlSaviorPlayerController>(ControllerClass);
            LocalPlayer = NewObject<ULocalPlayer>(GEngine);
            LocalPlayer->PlayerAdded(nullptr, 0);
            Controller->SetPlayer(LocalPlayer);
            FixtureController = Controller;
        }
        else
        {
            FixtureController = World->SpawnActor<APlayerController>();
        }
        FixtureController->SetAsLocalPlayerController();
        FixtureController->Possess(Hero);
        World->AddController(FixtureController);

        Pauser = World->SpawnActor<APlayerState>();
        World->InitializeActorsForPlay(FURL());
        if (!bDeferBeginPlay) { World->GetWorldSettings()->NotifyBeginPlay(); }
        Encounter->SetActorTickEnabled(false);
    }

    ~FCampfireLifecycleFixture()
    {
        World->GetWorldSettings()->SetPauserPlayerState(nullptr);
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        if (LocalPlayer)
        {
            LocalPlayer->PlayerRemoved();
        }
        GEngine->DestroyWorldContext(World);
    }

    AGirlSaviorExpeditionInteractionPoint* SpawnPoint(EGirlSaviorExpeditionInteractionKind Kind, FName Id,
        const FVector& Location) const
    {
        auto* Point = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(Location, FRotator::ZeroRotator);
        Point->InteractionKind = Kind;
        Point->SourceId = Id;
        Point->InteractionVolume->SetBoxExtent(FVector(45, 45, 95));
        return Point;
    }

    void MoveHero(const FVector& Location) const
    {
        Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
        Hero->GetRootComponent()->UpdateOverlaps();
    }

    static inline const FVector CampfireLocation{100, -190, 90};
    UWorld* const World;
    AGirlSaviorCombatEncounter* Encounter = nullptr;
    AGirlSaviorExpeditionRoute* Route = nullptr;
    AGirlSaviorExpeditionCampfire* Campfire = nullptr;
    AGirlSaviorCharacter* Hero = nullptr;
    AGirlSaviorPlayerController* Controller = nullptr;
    ULocalPlayer* LocalPlayer = nullptr;
    APlayerState* Pauser = nullptr;
    FGirlSaviorExpeditionSpec Spec;
    FGuid LastIgnitedRunId;
    FName LastIgnitedId;
    int32 Ignitions = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRuntimeCampfireBindingTest, "GirlSavior.Expeditions.Campfire.RuntimeBindings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRuntimeCampfireBindingTest::RunTest(const FString& Parameters)
{
    FCampfireLifecycleFixture Fixture;
    auto& Route = *Fixture.Route;
    auto& EarlyHearth = *Fixture.Campfire;
    const FName EarlyRoomId = Fixture.Encounter->Rooms[0]->RoomId;
    const FName LateRoomId = Fixture.Encounter->Rooms[1]->RoomId;
    TestTrue(TEXT("The authored alias resolves by source"), Route.FindCampfireBySource(EarlyHearth.SourceId) == &EarlyHearth);
    TestFalse(TEXT("Indexed bindings cannot mix with the authored alias"),
        Route.TryBindRuntimeCampfire(EarlyHearth, EarlyHearth.SourceId, EarlyRoomId));
    Route.Campfire = nullptr;

    auto* LateHearth = Fixture.World->SpawnActor<AGirlSaviorExpeditionCampfire>();
    LateHearth->SourceId = TEXT("Campfire.Fixture.Late");
    LateHearth->Boundary = EarlyHearth.Boundary;
    TestFalse(TEXT("Registration rejects a source different from the actor's source"),
        Route.TryBindRuntimeCampfire(*LateHearth, EarlyHearth.SourceId, LateRoomId));
    TestTrue(TEXT("The first hearth registers"), Route.TryBindRuntimeCampfire(EarlyHearth, EarlyHearth.SourceId, EarlyRoomId));
    TestFalse(TEXT("No two hearths share a ward"), Route.TryBindRuntimeCampfire(*LateHearth, LateHearth->SourceId, LateRoomId));
    LateHearth->Boundary = Fixture.World->SpawnActor<AGirlSaviorSafeArea>();
    TestFalse(TEXT("No two hearths occupy one campfire room"),
        Route.TryBindRuntimeCampfire(*LateHearth, LateHearth->SourceId, EarlyRoomId));
    TestTrue(TEXT("The second hearth registers"), Route.TryBindRuntimeCampfire(*LateHearth, LateHearth->SourceId, LateRoomId));
    TestEqual(TEXT("Both hearths are visible to capture"), Route.GetCampfires().Num(), 2);
    TestEqual(TEXT("The source identifies the registered room"), Route.FindRuntimeCampfireRoomId(LateHearth->SourceId), LateRoomId);
    TestTrue(TEXT("The ward identifies the second hearth"), Route.FindCampfireByBoundary(*LateHearth->Boundary) == LateHearth);
    const FName DestroyedSource = LateHearth->SourceId;
    LateHearth->Destroy();
    TestNull(TEXT("A destroyed hearth cannot supply an upgrade or restored state"), Route.FindCampfireBySource(DestroyedSource));
    TestEqual(TEXT("Capture still sees the missing binding"), Route.GetCampfires().Num(), 2);
    Route.ClearRuntimeCampfireBindings();
    TestTrue(TEXT("Rollback removes the indexed bindings"), Route.GetCampfires().IsEmpty());
    return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCampfireLifecycleAdvance, TFunction<bool()>, Advance);

bool FCampfireLifecycleAdvance::Update()
{
    return Advance();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionCampfireLifecycleTest, "GirlSavior.Expeditions.Campfire.Lifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionCampfireLifecycleTest::RunTest(const FString& Parameters)
{
    const auto Fixture = MakeShared<FCampfireLifecycleFixture>();
    auto& Encounter = *Fixture->Encounter;
    auto& Route = *Fixture->Route;
    auto& Campfire = *Fixture->Campfire;
    auto& Hero = *Fixture->Hero;
    Encounter.CampRunId = FGuid::NewGuid();
    Encounter.RunState = EGirlSaviorRunState::Active;
    Encounter.Hero = &Hero;
    Encounter.ExpeditionRoute = &Route;
    Encounter.bSettlementRouteBound = true;

    FText Error;
    Campfire.SourceId = Route.EarlyExtraction->SourceId;
    TestFalse(TEXT("Duplicate interaction identity cannot bind"), Route.BindRoute(Encounter, Fixture->Spec, nullptr, false, Error));
    Campfire.SourceId = TEXT("Campfire.Fixture.Hearth");
    Campfire.FadeWarningSeconds = Campfire.BurnDurationSeconds;
    TestFalse(TEXT("A warning must occur strictly inside the burn"), Route.BindRoute(Encounter, Fixture->Spec, nullptr, false, Error));
    Campfire.FadeWarningSeconds = 0.25f;
    if (!TestTrue(TEXT("The valid optional campfire binds through the ordinary route"), Route.BindRoute(Encounter, Fixture->Spec, nullptr, false, Error)))
    {
        AddError(Error.ToString());
        return false;
    }

    Route.OnCampfireIgnited.AddLambda([this, FixturePtr = &Fixture.Get()](FGuid RunId, FName CampfireId)
    {
        ++FixturePtr->Ignitions;
        FixturePtr->LastIgnitedRunId = RunId;
        FixturePtr->LastIgnitedId = CampfireId;
        TestTrue(TEXT("The ignition signal sees the committed ward and timer"),
            FixturePtr->Campfire->Boundary->IsProtectionActive() && FixturePtr->Campfire->GetRemainingBurnSeconds() > 0.0);
    });

    TestEqual(TEXT("The hearth starts unlit"), Campfire.GetCampfirePhase(), EGirlSaviorCampfirePhase::Unlit);
    auto* Surface = Campfire.FindComponentByClass<UProceduralMeshComponent>();
    if (!TestTrue(TEXT("Generated body replaces only the old bowl"), Surface && Surface->GetNumSections() == 1
        && Surface->IsVisible() && !Campfire.VisualMesh->IsVisible() && Surface->GetMaterial(0)
        && Surface->GetMaterial(0)->GetFName() == TEXT("M_AbyssHearth")
        && Surface->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Surface->CanEverAffectNavigation()
        && !Surface->IsComponentTickEnabled() && FMath::IsNearlyZero(Surface->GetComponentLocation().Z)
        && !Campfire.FlameVisual->IsVisible() && !Campfire.HearthLight->IsVisible())) { return false; }
    const auto* OriginalSection = Surface->GetProcMeshSection(0);
    Campfire.BindToEncounter(Encounter);
    TestTrue(TEXT("Binding twice retains the same single section"), Surface->GetNumSections() == 1
        && OriginalSection == Surface->GetProcMeshSection(0));
    Campfire.Boundary->SafeVolume->SetBoxExtent(FVector(130, 130, 150));
    TestFalse(TEXT("The ward starts inactive"), Campfire.Boundary->IsProtectionActive());
    TestFalse(TEXT("An out-of-reach hero cannot ignite"), Route.TryInteract(Hero, Error));
    Fixture->MoveHero(FCampfireLifecycleFixture::CampfireLocation + FVector(-50, 0, 0));
    auto* Blocker = Fixture->World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Blocker);
    Blocker->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(5, 30, 40));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Box->RegisterComponent();
    Blocker->SetActorLocation(FCampfireLifecycleFixture::CampfireLocation + FVector(-26, 0, 0));
    TestFalse(TEXT("Cover blocks ignition even inside the interaction box"), Route.TryInteract(Hero, Error));
    Blocker->Destroy();

    Encounter.RunState = EGirlSaviorRunState::Defeated;
    TestFalse(TEXT("A defeated run cannot ignite"), Route.TryInteract(Hero, Error));
    Encounter.RunState = EGirlSaviorRunState::Active;
    TestFalse(TEXT("The visible unlit hearth supplies the mapped route prompt"), Route.GetInteractionView(Hero).Prompt.IsEmpty());
    const double HealthBefore = Hero.GetDamageReceiver()->GetHealth();
    const auto BagBefore = Encounter.GetExpeditionLoot().GetBagState();
    if (!TestTrue(TEXT("The reachable hearth ignites through the route"), Route.TryInteract(Hero, Error)))
    {
        return false;
    }
    TestEqual(TEXT("The hearth entered Burning"), Campfire.GetCampfirePhase(), EGirlSaviorCampfirePhase::Burning);
    TestTrue(TEXT("Ignition enables the animated card, coals and light together"), Campfire.FlameVisual->IsVisible()
        && Campfire.FlameVisual->GetMaterial(0) && Campfire.FlameVisual->GetMaterial(0)->GetFName() == TEXT("M_AbyssFlame")
        && Campfire.HearthLight->IsVisible() && Surface->GetCustomPrimitiveData().Data.Num() >= 2
        && Surface->GetCustomPrimitiveData().Data[1] == 1.f);
    TInlineComponentArray<UStaticMeshComponent*> Visuals(&Campfire);
    int32 Sides = 0;
    for (const auto* Strip : Visuals)
    {
        if (!Strip->GetName().StartsWith(TEXT("Ward"))) { continue; }
        ++Sides;
        const FVector Local = Campfire.Boundary->SafeVolume->GetComponentTransform().InverseTransformPosition(Strip->GetComponentLocation());
        TestTrue(TEXT("Rotated deep ward is marked on the floor, aligned with the actual side"),
            Strip->IsVisible() && Strip->GetMaterial(0) && Strip->GetMaterial(0)->GetFName() == TEXT("M_AbyssWard")
            && FMath::IsNearlyEqual(Strip->GetComponentLocation().Z, 2., .001)
            && FMath::IsNearlyEqual(Local.Size2D(), 130., .001)
            && FMath::Abs(Strip->GetForwardVector() | (Strip->GetComponentLocation()-Campfire.GetActorLocation())) < .001);
    }
    TestEqual(TEXT("Four visible ward sides"), Sides, 4);
    TestEqual(TEXT("The full burn time starts on ignition"), Campfire.GetRemainingBurnSeconds(), 1.0, 0.001);
    TestEqual(TEXT("Exactly one successful ignition was published"), Fixture->Ignitions, 1);
    TestEqual(TEXT("The signal carries the bound run"), Fixture->LastIgnitedRunId, Encounter.GetCampRunId());
    TestEqual(TEXT("The signal carries the authored hearth identity"), Fixture->LastIgnitedId, Campfire.SourceId);
    TestEqual(TEXT("Ignition leaves health unchanged"), Hero.GetDamageReceiver()->GetHealth(), HealthBefore);
    const auto& BagAfter = Encounter.GetExpeditionLoot().GetBagState();
    TestTrue(TEXT("Ignition leaves the bag unchanged"),
        BagBefore.MaterialCounts.OrderIndependentCompareEqual(BagAfter.MaterialCounts)
        && BagBefore.IndividualFinds.Num() == BagAfter.IndividualFinds.Num());
    TestFalse(TEXT("Repeated input cannot reignite a burning hearth"), Route.TryInteract(Hero, Error));
    AddExpectedMessage(TEXT("Campfire fade warning:"), ELogVerbosity::Display,
        EAutomationExpectedMessageFlags::Contains, 1);

    ADD_LATENT_AUTOMATION_COMMAND(FCampfireLifecycleAdvance([this, Fixture, Step = 0]() mutable
    {
        auto& World = *Fixture->World;
        auto& Hearth = *Fixture->Campfire;
        if (Step == 0)
        {
            World.Tick(LEVELTICK_All, 0.1f);
        }
        else if (Step == 1)
        {
            const double BeforePause = Hearth.GetRemainingBurnSeconds();
            World.GetWorldSettings()->SetPauserPlayerState(Fixture->Pauser);
            TestTrue(TEXT("The fixture world is paused"), World.IsPaused());
            World.Tick(LEVELTICK_All, 0.5f);
            TestEqual(TEXT("World pause freezes the burn timer"), Hearth.GetRemainingBurnSeconds(), BeforePause, 0.001);
            World.GetWorldSettings()->SetPauserPlayerState(nullptr);
        }
        else if (Step == 2)
        {
            Fixture->MoveHero(FVector(-100, 300, 90));
            const double BeforeLeaving = Hearth.GetRemainingBurnSeconds();
            World.Tick(LEVELTICK_All, 0.15f);
            TestTrue(TEXT("The timer advances while the hero is outside"),
                Hearth.GetRemainingBurnSeconds() < BeforeLeaving && Hearth.GetRemainingBurnSeconds() > 0.0);
            TestTrue(TEXT("The ward stays on while the hero is outside"), Hearth.Boundary->IsProtectionActive());
            Fixture->MoveHero(FCampfireLifecycleFixture::CampfireLocation);
        }
        else if (Step <= 12)
        {
            World.Tick(LEVELTICK_All, 0.15f);
            if (Hearth.GetRemainingBurnSeconds() > 0.0 && Hearth.GetRemainingBurnSeconds() <= Hearth.FadeWarningSeconds)
            {
                TestTrue(TEXT("Protection remains active through the warning window"), Hearth.Boundary->IsProtectionActive());
            }
        }
        else
        {
            TestEqual(TEXT("Expiry commits Spent"), Hearth.GetCampfirePhase(), EGirlSaviorCampfirePhase::Spent);
            TestEqual(TEXT("Spent has no remaining burn time"), Hearth.GetRemainingBurnSeconds(), 0.0);
            TestFalse(TEXT("Expiry releases the boundary"), Hearth.Boundary->IsProtectionActive());
            auto* Ash = Hearth.FindComponentByClass<UProceduralMeshComponent>();
            TestTrue(TEXT("Cold ash replaces tall wood and all energy is off"), Ash && Ash->GetNumSections() == 1
                && Ash->GetProcMeshSection(0)->SectionLocalBox.Max.Z < 85.
                && Ash->GetCustomPrimitiveData().Data.Num() >= 2 && Ash->GetCustomPrimitiveData().Data[1] == 0.f
                && !Hearth.HearthLight->IsVisible() && !Hearth.FlameVisual->IsVisible());
            for (const bool bSpent : {false,true})
            {
                FCampfireLifecycleFixture Reload(false, true);
                auto& Restored = *Reload.Campfire;
                Reload.Encounter->CampRunId = Fixture->Encounter->GetCampRunId();
                Reload.Encounter->bCheckpointCombatHeld = true;
                Restored.BindToEncounter(*Reload.Encounter);
                FGirlSaviorExpeditionCheckpointCampfire State;
                State.SourceId = Restored.SourceId;
                State.RoomId = TEXT("Campfire.Fixture.Arena");
                State.Phase = bSpent ? EGirlSaviorCampfirePhase::Spent : EGirlSaviorCampfirePhase::Burning;
                State.BurnRemainingSeconds = bSpent ? 0. : .125;
                TestTrue(TEXT("Silent checkpoint projection"), Restored.ApplyCheckpoint(State, State.RoomId));
                Reload.World->GetWorldSettings()->NotifyBeginPlay();
                auto* Body = Restored.FindComponentByClass<UProceduralMeshComponent>();
                TestTrue(TEXT("Same run restores seed, fuel, heat, light and ward from the saved phase"),
                    Body && Body->GetNumSections() == 1 && Body->GetCustomPrimitiveData().Data.Num() >= 2
                    && Ash && Ash->GetCustomPrimitiveData().Data.Num() >= 2
                    && Body->GetCustomPrimitiveData().Data[0] == Ash->GetCustomPrimitiveData().Data[0]
                    && Body->GetCustomPrimitiveData().Data[1] == (bSpent ? 0.f : .5f)
                    && (Body->GetProcMeshSection(0)->SectionLocalBox.Max.Z < 85.) == bSpent
                    && Restored.FlameVisual->IsVisible() == !bSpent && Restored.HearthLight->IsVisible() == !bSpent
                    && (bSpent || FMath::IsNearlyEqual(Restored.HearthLight->Intensity, 600.f))
                    && Restored.Boundary->IsProtectionActive() == !bSpent);
            }
            FText ExpiryError;
            TestFalse(TEXT("A spent hearth cannot reignite"), Fixture->Route->TryInteract(*Fixture->Hero, ExpiryError));
            TestTrue(TEXT("A nearby spent hearth shows a non-actionable readout"),
                Fixture->Route->GetInteractionView(*Fixture->Hero).bCampfireSpentNearby);
            Fixture->MoveHero(FCampfireLifecycleFixture::CampfireLocation + FVector(-125, 0, 0));
            TestTrue(TEXT("The former ward footprint shows the spent readout beyond ignition reach"),
                Hearth.IsHeroInsideBoundary(*Fixture->Hero) && !Hearth.IsPawnInReach(*Fixture->Hero)
                && Fixture->Route->GetInteractionView(*Fixture->Hero).bCampfireSpentNearby);
            Fixture->MoveHero(FVector(-100, 300, 90));
            TestFalse(TEXT("The spent readout clears outside the refuge"),
                Fixture->Route->GetInteractionView(*Fixture->Hero).bCampfireSpentNearby);
            TestEqual(TEXT("The run has only one ignition"), Fixture->Ignitions, 1);
            Fixture->Route->StopCampfire();
            Fixture->Route->StopCampfire();

            enum class EFixtureCheck : uint8 { RemoveBoundary, RemoveRoute, DefeatPending, ExitPending, RebindHero };
            for (const EFixtureCheck Check : {EFixtureCheck::RemoveBoundary, EFixtureCheck::RemoveRoute,
                EFixtureCheck::DefeatPending, EFixtureCheck::ExitPending, EFixtureCheck::RebindHero})
            {
                const auto Fresh = MakeShared<FCampfireLifecycleFixture>(Check == EFixtureCheck::RebindHero);
                auto& FreshEncounter = *Fresh->Encounter;
                FreshEncounter.CampRunId = FGuid::NewGuid();
                FreshEncounter.RunState = EGirlSaviorRunState::Active;
                FreshEncounter.Hero = Fresh->Hero;
                FreshEncounter.ExpeditionRoute = Fresh->Route;
                FreshEncounter.bSettlementRouteBound = true;
                if (!TestTrue(TEXT("A fresh route binds under its own run ID"),
                    Fresh->Route->BindRoute(FreshEncounter, Fresh->Spec, nullptr, false, ExpiryError)))
                {
                    AddError(ExpiryError.ToString());
                    continue;
                }
                TestEqual(TEXT("A fresh run has a new unlit hearth"), Fresh->Campfire->GetCampfirePhase(), EGirlSaviorCampfirePhase::Unlit);
                Fresh->MoveHero(FCampfireLifecycleFixture::CampfireLocation);
                if (!TestTrue(TEXT("A fresh run can ignite again"), Fresh->Route->TryInteract(*Fresh->Hero, ExpiryError)))
                {
                    continue;
                }
                if (Check == EFixtureCheck::RemoveBoundary)
                {
                    Fresh->Campfire->Boundary->Destroy();
                    TestTrue(TEXT("Destroyed ward clears the hearth prompt and status"),
                        Fresh->Route->GetInteractionView(*Fresh->Hero).Prompt.IsEmpty()
                        && !Fresh->Route->GetInteractionView(*Fresh->Hero).bCampfireSpentNearby);
                }
                else if (Check == EFixtureCheck::RemoveRoute)
                {
                    Fresh->Route->Destroy();
                    TestFalse(TEXT("Route EndPlay releases its still-present ward"), Fresh->Campfire->Boundary->IsProtectionActive());
                }
                else if (Check == EFixtureCheck::DefeatPending)
                {
                    TestFalse(TEXT("Without a session the defeat write remains pending"),
                        FreshEncounter.TryFinishExpedition(EGirlSaviorExpeditionEnding::Defeated, ExpiryError));
                    TestEqual(TEXT("Pending defeat clears the hearth before the pose ends"),
                        FreshEncounter.GetRunState(), EGirlSaviorRunState::ExtractionSavePending);
                    TestFalse(TEXT("Defeat write pending releases the ward immediately"), Fresh->Campfire->Boundary->IsProtectionActive());
                }
                else if (Check == EFixtureCheck::ExitPending)
                {
                    TestFalse(TEXT("Without a session the nonlethal exit write remains pending"),
                        FreshEncounter.TryFinishExpedition(EGirlSaviorExpeditionEnding::EarlyExit, ExpiryError));
                    TestTrue(TEXT("A pending nonlethal write preserves this burning hearth"),
                        Fresh->Campfire->Boundary->IsProtectionActive() && Fresh->Campfire->GetRemainingBurnSeconds() > 0.0);
                    Fresh->Route->StopCampfire();
                }
                else
                {
                    const double BeforeRebind = Fresh->Campfire->GetRemainingBurnSeconds();
                    Fresh->MoveHero(FVector(-100, 300, 90));
                    UClass* PawnClass = LoadClass<AGirlSaviorCharacter>(nullptr,
                        TEXT("/Game/Blueprints/Combat/BP_CombatCharacter.BP_CombatCharacter_C"));
                    auto* Replacement = Fresh->World->SpawnActor<AGirlSaviorCharacter>(
                        PawnClass, FCampfireLifecycleFixture::CampfireLocation, FRotator::ZeroRotator);
                    if (TestNotNull(TEXT("Spawn a replacement combat pawn"), Replacement))
                    {
                        Fresh->Controller->Possess(Replacement);
                        FreshEncounter.UnbindHero(true);
                        TestTrue(TEXT("The active encounter can bind the replacement"),
                            FreshEncounter.BindHero(*Replacement));
                        TestTrue(TEXT("The replacement immediately inherits the ward token"),
                            FreshEncounter.IsHeroProtected() && Fresh->Controller->IsInSafeArea());
                        TestEqual(TEXT("Rebind keeps the same burn clock"),
                            Fresh->Campfire->GetRemainingBurnSeconds(), BeforeRebind, 0.001);
                    }
                    Fresh->Route->StopCampfire();
                }
                TestEqual(TEXT("Optional actor removal stops the timer"), Fresh->Campfire->GetRemainingBurnSeconds(), 0.0);
                TestFalse(TEXT("Optional actor removal removes the refuge from combat"), FreshEncounter.IsHeroProtected());
            }
            return true;
        }
        ++Step;
        return false;
    }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionCampfireProtectionTest, "GirlSavior.Expeditions.Campfire.Protection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionCampfireProtectionTest::RunTest(const FString& Parameters)
{
    int32 Removals = 0;
    int32 BoundaryHits = 0;
    FCampfireLifecycleFixture Fixture(true);
    auto& Encounter = *Fixture.Encounter;
    auto& Ward = *Fixture.Campfire->Boundary;
    auto& Hero = *Fixture.Hero;
    auto& Pursuer = *Encounter.PlacedEnemies[0];
    auto& Room = *Encounter.Rooms[0];
    const FVector Center = Ward.GetActorLocation();
    const FVector Outside = Center - FVector(400, 0, 0);
    const FVector Across = Center + FVector(400, 0, 0);
    Encounter.Hero = &Hero;
    Encounter.RunState = EGirlSaviorRunState::Active;
    Encounter.SafeArea->ConfigureForCombat();
    Encounter.BindAdmission(*Hero.GetDamageReceiver());
    Fixture.Controller->SetFireAllowed(true);
    Fixture.MoveHero(Center);

    Pursuer.SetActorLocation(Center + FVector(0, 55, 0));
    auto* Charger = Fixture.World->SpawnActor<AGirlSaviorEnemyCharacter>(Center + FVector(0, -55, 0), FRotator::ZeroRotator);
    Charger->Definition = NewObject<UGirlSaviorEnemyDefinition>(Charger);
    Charger->Definition->Role = EGirlSaviorEnemyRole::Charger;
    if (!TestTrue(TEXT("Stage two live enemies in the ward before ignition"),
        Encounter.RegisterEnemy(Pursuer, &Room, Room.RoomId, false, 1)
        && Encounter.RegisterEnemy(*Charger, &Room, Room.RoomId, false, 1)))
    {
        return false;
    }
    Encounter.ActivateRegisteredEnemy(Pursuer);
    Encounter.ActivateRegisteredEnemy(*Charger);
    auto& Preparation = *Pursuer.GetAttackComponent();
    Preparation.Cue.AttackId = Encounter.AllocateAttackId();
    Preparation.Cue.Phase = EGirlSaviorEnemyAttackPhase::Preparation;
    auto& Charge = *Charger->GetAttackComponent();
    Charge.Cue.AttackId = Encounter.AllocateAttackId();
    Charge.Cue.Role = EGirlSaviorEnemyRole::Charger;
    Charge.Cue.Phase = EGirlSaviorEnemyAttackPhase::Active;
    Charge.bSuspendedWalking = true;
    Charger->GetCharacterMovement()->DisableMovement();

    FGirlSaviorProjectileLaunch Launch;
    Launch.Radius = 8.f;
    Launch.Speed = 5000.f;
    Launch.MaxDistance = 1500.f;
    Launch.Damage.Physical = 12.f;
    Launch.Damage.SourceFaction = EGirlSaviorFaction::Enemy;
    Launch.Damage.Instigator = &Pursuer;
    Launch.Damage.Origin = Center + FVector(65, 65, 40);
    Launch.Damage.AttackId = Encounter.AllocateAttackId();
    TestTrue(TEXT("The enemy obtains the dangerous slot"), Encounter.TryAcquireDangerousAttack(Launch.Damage.AttackId, Preparation));
    auto* InsideShot = AGirlSaviorTestProjectile::SpawnCombatProjectile(*Fixture.World,
        AGirlSaviorTestProjectile::StaticClass(), &Pursuer, FVector::ForwardVector, Launch, Encounter, &Preparation,
        FGirlSaviorProjectileCompleted::FDelegate::CreateLambda([&](AGirlSaviorTestProjectile*, EGirlSaviorProjectileCompletion Reason)
        {
            Removals += Reason == EGirlSaviorProjectileCompletion::Removed;
        }));
    Launch.Damage.SourceFaction = EGirlSaviorFaction::Hero;
    Launch.Damage.Instigator = &Hero;
    Launch.Damage.Origin = Outside;
    Launch.Damage.AttackId = Encounter.AllocateAttackId();
    auto* OutsideShot = AGirlSaviorTestProjectile::SpawnCombatProjectile(*Fixture.World,
        AGirlSaviorTestProjectile::StaticClass(), &Hero, FVector::ForwardVector, Launch, Encounter, nullptr,
        FGirlSaviorProjectileCompleted::FDelegate::CreateLambda([&](AGirlSaviorTestProjectile*, EGirlSaviorProjectileCompletion Reason)
        {
            BoundaryHits += Reason == EGirlSaviorProjectileCompletion::Impact;
        }));
    if (!TestTrue(TEXT("Both projectiles are live before ignition"),
        IsValid(InsideShot) && IsValid(OutsideShot) && Encounter.GetLiveProjectileCount() == 2))
    {
        return false;
    }
    TestTrue(TEXT("The initial projectile holds the dangerous slot"), Encounter.HasDangerousAttack());
    TestTrue(TEXT("Unlit means the hero can fire"), Fixture.Controller->IsFireAllowed());
    const double InitialHealth = Hero.GetDamageReceiver()->GetHealth();
    Encounter.HandleCampfireProtectionChanged(Ward, true);
    TestTrue(TEXT("Activation protects the already-overlapping hero"), Encounter.IsHeroProtected());
    TestFalse(TEXT("The ward token makes the controller refuse fresh fire"), Fixture.Controller->IsFireAllowed());
    TestFalse(TEXT("The ward volume does not block walking"), Ward.SafeVolume->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
    TestEqual(TEXT("Preparation stops synchronously"), Preparation.GetAttackPhase(), EGirlSaviorEnemyAttackPhase::Approach);
    TestEqual(TEXT("The active charge stops synchronously"), Charge.GetAttackPhase(), EGirlSaviorEnemyAttackPhase::Approach);
    TestFalse(TEXT("The canceled charge restores walking"), Charger->GetCharacterMovement()->MovementMode == MOVE_None);
    TestEqual(TEXT("The inside shot completes as Removed exactly once"), Removals, 1);
    TestFalse(TEXT("Removed shot released the dangerous slot"), Encounter.HasDangerousAttack());
    TestEqual(TEXT("The outside shot remains live"), Encounter.GetLiveProjectileCount(), 1);
    TestEqual(TEXT("Projectile cleanup did not damage the hero"), Hero.GetDamageReceiver()->GetHealth(), InitialHealth);
    TestEqual(TEXT("Both retreating enemies remain counted"), Encounter.GetLivingEnemies().Num(), 2);

    const auto CheckDamage = [&](AActor& Target, EGirlSaviorDamageDelivery Delivery, const FVector& Origin, const FVector& Contact)
    {
        FGirlSaviorDamageSpec Spec;
        Spec.Delivery = Delivery;
        Spec.Origin = Origin;
        Spec.Contact = Contact;
        Spec.bHasContact = true;
        return Encounter.CheckDamageBoundary(Target, Spec);
    };
    TestEqual(TEXT("Melee from outside is blocked"), CheckDamage(Hero, EGirlSaviorDamageDelivery::DirectMelee, Outside, Center),
        EGirlSaviorDamageOutcome::BlockedBySafeArea);
    Charger->SetActorLocation(Across);
    TestEqual(TEXT("A charge from inside cannot hit outside"), CheckDamage(*Charger, EGirlSaviorDamageDelivery::DirectCharge, Center, Across),
        EGirlSaviorDamageOutcome::BlockedBySafeArea);
    TestEqual(TEXT("Support cannot strike across the ward"), CheckDamage(*Charger, EGirlSaviorDamageDelivery::SupportStrike, Outside, Across),
        EGirlSaviorDamageOutcome::BlockedBySafeArea);
    TestTrue(TEXT("Both sweep directions see a rotated outside-to-outside crossing"),
        Encounter.CrossesSafeArea(Outside, Across) && Encounter.CrossesSafeArea(Across, Outside));
    TestTrue(TEXT("Only egress permits the initial segment out of the ward"),
        !Encounter.CanTraverseCombatSegment(Center, Across, 30.f)
        && Encounter.CanTraverseCampfireEgressSegment(Center, Across, 30.f, 85.f, Ward));
    TestFalse(TEXT("Egress still respects the permanent pocket"),
        Encounter.CanTraverseCampfireEgressSegment(Center, Encounter.SafeArea->GetActorLocation(), 30.f, 85.f, Ward));

    for (int32 Step = 0; Step < 10 && IsValid(OutsideShot); ++Step)
    {
        OutsideShot->Tick(1.f / 30.f);
    }
    TestEqual(TEXT("An outside projectile stops when it reaches the ward"), BoundaryHits, 1);
    Launch.Damage.SourceFaction = EGirlSaviorFaction::Enemy;
    Launch.Damage.Instigator = Charger;
    Launch.Damage.Origin = Across;
    Launch.Damage.AttackId = Encounter.AllocateAttackId();
    TestTrue(TEXT("The enemy can use the released slot for an outside shot"),
        Encounter.TryAcquireDangerousAttack(Launch.Damage.AttackId, Charge));
    auto* ReverseShot = AGirlSaviorTestProjectile::SpawnCombatProjectile(*Fixture.World,
        AGirlSaviorTestProjectile::StaticClass(), Charger, -FVector::ForwardVector, Launch, Encounter, &Charge,
        FGirlSaviorProjectileCompleted::FDelegate::CreateLambda([&](AGirlSaviorTestProjectile*, EGirlSaviorProjectileCompletion Reason)
        {
            BoundaryHits += Reason == EGirlSaviorProjectileCompletion::Impact;
        }));
    TestTrue(TEXT("The reverse enemy projectile is live outside"), IsValid(ReverseShot) && Encounter.HasDangerousAttack());
    for (int32 Step = 0; Step < 10 && IsValid(ReverseShot); ++Step)
    {
        ReverseShot->Tick(1.f / 30.f);
    }
    TestEqual(TEXT("The enemy projectile also stops at the ward"), BoundaryHits, 2);
    TestFalse(TEXT("The boundary hit frees the dangerous slot again"), Encounter.HasDangerousAttack());
    TestEqual(TEXT("The outside enemy projectile did not damage the hero"), Hero.GetDamageReceiver()->GetHealth(), InitialHealth);
    TestEqual(TEXT("All three shots complete through the ordinary projectile lifecycle"), Encounter.GetLiveProjectileCount(), 0);

    const FVector Edge = Ward.SafeVolume->GetComponentTransform().TransformPositionNoScale(
        FVector(130.0 + Hero.GetCapsuleComponent()->GetScaledCapsuleRadius(), 0, 0));
    Fixture.MoveHero(Edge);
    TestFalse(TEXT("The hero center is outside the ward at the capsule edge"), Encounter.IsPointInSafeArea(Edge));
    TestTrue(TEXT("The capsule edge still protects the hero"), Encounter.IsHeroProtected());
    TestEqual(TEXT("Edge contact blocks damage before overlap callbacks"),
        CheckDamage(Hero, EGirlSaviorDamageDelivery::DirectProjectile, Edge + FVector(0, 400, 0), Edge),
        EGirlSaviorDamageOutcome::BlockedBySafeArea);
    Fixture.MoveHero(Across);
    Ward.RegisterPawn(&Hero);
    TestTrue(TEXT("Walking out permits the next fire press"), Fixture.Controller->IsFireAllowed());
    TestFalse(TEXT("An enemy still touching the ward remains harmless"), Encounter.CanEnemyEngage(Pursuer));
    Fixture.MoveHero(Encounter.SafeArea->GetActorLocation());
    Encounter.SafeArea->RegisterPawn(&Hero);
    Encounter.HandleCampfireProtectionChanged(Ward, false);
    TestTrue(TEXT("Expiring the ward preserves the original start protection"), Encounter.IsHeroProtected());
    TestFalse(TEXT("The start pocket still blocks fire"), Fixture.Controller->IsFireAllowed());
    TestEqual(TEXT("The expired ward clears the projectile channel"), Ward.SafeVolume->GetCollisionResponseToChannel(
        GirlSaviorCombatChannels::EnemyProjectile), ECR_Ignore);
    Fixture.MoveHero(Center);
    Encounter.SafeArea->RegisterPawn(&Hero);
    TestTrue(TEXT("The old hearth position permits firing after expiry"), Fixture.Controller->IsFireAllowed());
    TestEqual(TEXT("The old ward no longer blocks damage"), CheckDamage(Hero, EGirlSaviorDamageDelivery::DirectMelee, Outside, Center),
        EGirlSaviorDamageOutcome::Applied);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionCampfireWavesTest, "GirlSavior.Expeditions.Campfire.Waves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionCampfireWavesTest::RunTest(const FString& Parameters)
{
    FCampfireLifecycleFixture Fixture;
    auto& Encounter = *Fixture.Encounter;
    auto& Ward = *Fixture.Campfire->Boundary;
    auto& Room = *Encounter.Rooms[0];
    using ERole = EGirlSaviorEnemyRole;
    auto* Profile = NewObject<UGirlSaviorWaveProfile>(Fixture.World);
    Profile->Recipes = {{{ERole::Pursuer}}};
    Profile->bAccelerateEmptyFrame = false;
    Room.Profile = Profile;
    Encounter.Hero = Fixture.Hero;
    Encounter.WaveSettings = NewObject<UGirlSaviorWaveSettings>(Fixture.World);
    Encounter.bWavesEnabled = true;
    Encounter.RunState = EGirlSaviorRunState::Active;
    Encounter.CurrentRoom = &Room;
    auto& Enemy = *Encounter.PlacedEnemies[0];
    if (!TestTrue(TEXT("One living survivor occupies a place before the refuge opens"),
        Encounter.RegisterEnemy(Enemy, &Room, Room.RoomId, false, 1)))
    {
        return false;
    }
    const double Now = Fixture.World->GetTimeSeconds();
    Encounter.LastCommittedGroupTime = Now;
    Encounter.LastOutsideApproach = Fixture.Hero->GetActorLocation();
    auto& Reservation = Encounter.Reservation.Emplace();
    Reservation.Id = ++Encounter.LastGroupId;
    Reservation.Room = &Room;
    Reservation.Profile = Profile;
    Reservation.DueAt = Now;
    Reservation.Members = {{ERole::Pursuer, 0, FTransform::Identity}};
    TestEqual(TEXT("One living plus one reserved place before ignition"), Encounter.GetOccupiedRoleCount(ERole::Pursuer), 2);
    Fixture.MoveHero(Ward.GetActorLocation());
    Encounter.HandleCampfireProtectionChanged(Ward, true);
    TestEqual(TEXT("Ignition releases a reservation due on this update"), Encounter.GetReservedEnemyCount(), 0);
    TestEqual(TEXT("Ignition does not remove live population"), Encounter.GetOccupiedRoleCount(ERole::Pursuer), 1);
    TestEqual(TEXT("Ignition preserves the last group clock"), Encounter.GetLastCommittedGroupTime(), Now);

    const FVector Center = Ward.GetActorLocation();
    const FVector Outside = Center + FVector(400, 0, 0);
    TestTrue(TEXT("Capsule clearance rejects an entrance touching the ward's edge"),
        Encounter.CrossesSafeAreaWithCapsule(Center + FVector(150, 0, 0), Center + FVector(150, 0, 0), 34.f, 88.f));
    TestFalse(TEXT("An outside entrance is clear"),
        Encounter.CrossesSafeAreaWithCapsule(Outside, Outside, 34.f, 88.f));
    TestFalse(TEXT("An outside-to-outside approach through the burning room is rejected"),
        GirlSaviorWaveSpatial::IsSegmentOpen(Encounter, {}, Outside, Center - FVector(400, 0, 0), 34.f, 88.f));
    TestTrue(TEXT("An approach staying outside is admitted"),
        GirlSaviorWaveSpatial::IsSegmentOpen(Encounter, {}, Outside, Outside + FVector(0, 150, 0), 34.f, 88.f));

    Encounter.UpdateWaves(Now + 30.0);
    TestEqual(TEXT("Missed opportunities create no reservations while protected"), Encounter.GetReservedEnemyCount(), 0);
    TestEqual(TEXT("Burning preserves live occupancy"), Encounter.GetOccupiedRoleCount(ERole::Pursuer), 1);
    Encounter.HandleCampfireProtectionChanged(Ward, false);
    TestEqual(TEXT("Expiry itself does not spawn or reserve a group"), Encounter.GetReservedEnemyCount(), 0);
    TestEqual(TEXT("Expiry does not alter the last committed time"), Encounter.GetLastCommittedGroupTime(), Now);
    TestTrue(TEXT("Expiry with the hero inside refreshes the outside approach"),
        Encounter.LastOutsideApproach.IsSet() && Encounter.LastOutsideApproach.GetValue() == Center);
    TestFalse(TEXT("The normal interval still prevents an early new reservation"),
        Encounter.WaveTimingAllows(*Profile, Now + 1.0));
    TestTrue(TEXT("The ordinary scheduler is eligible after its interval"),
        Encounter.WaveTimingAllows(*Profile, Now + Profile->Interval));
    TestTrue(TEXT("The previously blocked approach is legal after expiry"),
        GirlSaviorWaveSpatial::IsSegmentOpen(Encounter, {}, Outside, Center - FVector(400, 0, 0), 34.f, 88.f));
    return true;
}

namespace
{
const FName EgressFixtureTag(TEXT("CampfireEgressFixture"));

template <typename ActorType>
ActorType* FindEgressFixtureActor(UWorld& World)
{
    for (TActorIterator<ActorType> It(&World); It; ++It)
    {
        if (It->ActorHasTag(EgressFixtureTag))
        {
            return *It;
        }
    }
    return nullptr;
}

void RunCampfireEgressFixture(const TArray<FString>& Arguments, UWorld* World)
{
    if (!World || World->WorldType != EWorldType::PIE || Arguments.Num() != 1
        || !World->GetPackage()->GetName().EndsWith(TEXT("_CombatPrototypeRoute")))
    {
        return;
    }
    TActorIterator<AGirlSaviorCombatEncounter> EncounterIt(World);
    auto* Encounter = EncounterIt ? *EncounterIt : nullptr;
    auto* Hero = Encounter ? Encounter->GetHero() : nullptr;
    TActorIterator<AGirlSaviorCombatDoor> DoorIt(World);
    auto* Door = DoorIt ? *DoorIt : nullptr;
    if (!Hero || !Door || Encounter->GetRunState() != EGirlSaviorRunState::Active)
    {
        return;
    }
    const FString& Action = Arguments[0];
    if (Action == TEXT("Stage") && !Encounter->ExpeditionRoute)
    {
        const auto LiveEnemies = Encounter->GetLivingEnemies();
        auto* const* Candidate = LiveEnemies.FindByPredicate([](const AGirlSaviorEnemyCharacter* Enemy)
        {
            return IsValid(Enemy) && !Enemy->FixtureRoomBounds && Enemy->Definition->Role == EGirlSaviorEnemyRole::Pursuer
                && IsValid(Cast<AGirlSaviorEnemyAIController>(Enemy->GetController()));
        });
        if (!Candidate)
        {
            return;
        }
        auto* Enemy = *Candidate;
        const FVector WardCenter(0, 7150, 95);
        const FTransform WardTransform(WardCenter);
        auto* Ward = World->SpawnActorDeferred<AGirlSaviorSafeArea>(AGirlSaviorSafeArea::StaticClass(), WardTransform);
        Ward->bStartsActive = false;
        Ward->SafeVolume->SetBoxExtent(FVector(200, 220, 130));
        Ward->FinishSpawning(WardTransform);
        auto* Campfire = World->SpawnActor<AGirlSaviorExpeditionCampfire>(WardCenter, FRotator::ZeroRotator);
        auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
        auto* Anchor = World->SpawnActor<ATargetPoint>(FVector(0, 7940, 0), FRotator::ZeroRotator);
        Route->Campfire = Campfire;
        Campfire->Boundary = Ward;
        Campfire->EgressAnchors = {Anchor};
        Encounter->ExpeditionRoute = Route;
        Ward->Tags.Add(EgressFixtureTag);
        Enemy->Tags.Add(EgressFixtureTag);
        Door->SetOpen(false);
        Hero->SetActorLocation(FVector(120, 7000, 90), false, nullptr, ETeleportType::TeleportPhysics);
        Enemy->SetActorLocation(FVector(0, 7180, 90), false, nullptr, ETeleportType::TeleportPhysics);
        Encounter->HandleCampfireProtectionChanged(*Ward, true);
        UE_LOG(LogTemp, Display, TEXT("8B Campfire egress staged active=%d protected=%d live=%d lastCommit=%.3f"),
            Ward->IsProtectionActive(), Encounter->IsHeroProtected(), Encounter->GetLiveEnemyCount(),
            Encounter->GetLastCommittedGroupTime());
        return;
    }

    auto* Ward = FindEgressFixtureActor<AGirlSaviorSafeArea>(*World);
    auto* Enemy = FindEgressFixtureActor<AGirlSaviorEnemyCharacter>(*World);
    auto* AI = Enemy ? Cast<AGirlSaviorEnemyAIController>(Enemy->GetController()) : nullptr;
    if (!Ward || !Enemy || !AI)
    {
        return;
    }
    if (Action == TEXT("Open"))
    {
        Door->SetOpen(true);
    }
    else if (Action == TEXT("Release"))
    {
        Encounter->HandleCampfireProtectionChanged(*Ward, false);
        UE_LOG(LogTemp, Display, TEXT("8B Campfire released active=%d protected=%d live=%d reserved=%d lastCommit=%.3f"),
            Ward->IsProtectionActive(), Encounter->IsHeroProtected(), Encounter->GetLiveEnemyCount(),
            Encounter->GetReservedEnemyCount(), Encounter->GetLastCommittedGroupTime());
    }
    else if (Action == TEXT("Observe"))
    {
        UE_LOG(LogTemp, Display, TEXT("8B Campfire egress observation open=%d inside=%d moving=%d following=%d alive=%d registered=%d y=%.1f"),
            Door->IsOpen(), Ward->IntersectsCapsule(*Enemy), AI->GetMoveStatus() == EPathFollowingStatus::Moving,
            AI->IsFollowingCampfireEgress(), Enemy->GetDamageReceiver()->IsAlive(),
            Encounter->GetLivingEnemies().Contains(Enemy), Enemy->GetActorLocation().Y);
    }
}

FAutoConsoleCommandWithWorldAndArgs CampfireEgressFixtureCommand(TEXT("GirlSavior.TestCampfireEgress"),
    TEXT("Disposable CombatPrototypeRoute PIE fixture: Stage, Open, Observe, Release."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunCampfireEgressFixture));
}

#endif
