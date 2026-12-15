#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorCombatChannels.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/Engine.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Puzzles/GirlSaviorShootingGallery.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGalleryInterruptionTest, "GirlSavior.Expeditions.MagicShootingGallery.Interruption",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGalleryInterruptionTest::RunTest(const FString&)
{
    using namespace GirlSavior::Gallery;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>();
    Room->RoomId = TEXT("Gallery.Test");
    Room->Volume->SetBoxExtent(FVector(900,900,250));
    Encounter->Rooms = {Room};
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-750,0,90), FRotator::ZeroRotator);
    Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(50,50,100));
    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(GirlSavior::Gallery::Mark + FVector(0,0,90), FRotator::ZeroRotator);
    Hero->GetCharacterMovement()->DisableMovement();
    FGirlSaviorVitals Vitals;
    Vitals.MaxHealth = 100;
    Hero->GetDamageReceiver()->InitializeVitals(Vitals, EGirlSaviorFaction::Hero);
    auto* Controller = World->SpawnActor<APlayerController>();
    Controller->SetAsLocalPlayerController();
    Controller->Possess(Hero);
    World->AddController(Controller);
    auto* Cache = World->SpawnActor<AGirlSaviorLootCache>();
    auto* Board = World->SpawnActor<AGirlSaviorShootingGallery>();
    auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(Hero->GetActorLocation()+FVector(100,0,0), FRotator::ZeroRotator);
    Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(World);
    Enemy->Definition->Role = EGirlSaviorEnemyRole::Pursuer;
    auto* Bounds = World->SpawnActor<ATriggerBox>();
    CastChecked<UBoxComponent>(Bounds->GetCollisionComponent())->SetBoxExtent(FVector(900));
    Enemy->FixtureRoomBounds = Bounds;
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    Encounter->SetActorTickEnabled(false);
    Encounter->Hero = Hero;
    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->SafeArea->ConfigureForCombat();
    Encounter->BindAdmission(*Hero->GetDamageReceiver());
    if (!TestTrue(TEXT("Mount a live stage"), Board->Install(3, 92, *Route, *Encounter, *Cache))) { return false; }
    Board->Project(false, false);
    TestTrue(TEXT("Explicit start"), Board->TryStart());
    World->Tick(LEVELTICK_All, .24f);
    const double PartlyOpen = Board->GetView().CurtainOpen;
    TestTrue(TEXT("Draw is under way before pursuit"), PartlyOpen > 0. && PartlyOpen < 1.);
    if (!TestTrue(TEXT("Register pursuer in reach"), Encounter->RegisterEnemy(*Enemy, Room, Room->RoomId, false, 1))) { return false; }
    Encounter->ActivateRegisteredEnemy(*Enemy);
    Board->Tick(.01f);
    TestTrue(TEXT("A real pursuer cancels and prevents restart"), Board->GetView().Phase == EPhase::Threat
        && !Board->TryStart() && Board->GetView().Score == 0 && Board->IsActorTickEnabled());
    TestEqual(TEXT("Threat closes from current travel"), Board->GetView().CurtainOpen, PartlyOpen);
    World->Tick(LEVELTICK_All, .25f);
    const auto Settled = Board->GetView();
    AddInfo(FString::Printf(TEXT("After advancing fixture clock: age=%.3f travel=%.3f finale=%.3f tickEnabled=%d"),
        Settled.PhaseSeconds, Settled.CurtainOpen, Settled.FinaleAge, Board->IsActorTickEnabled()));
    TestTrue(TEXT("Interruption advanced beyond closing time"), Settled.PhaseSeconds > PartlyOpen * CloseSeconds);
    TestEqual(TEXT("Interrupted curtain closes"), Settled.CurtainOpen, 0.);
    TestTrue(TEXT("No failure or success effects on cancellation"), Settled.FinaleAge < 0.);
    // The test advances this world twice inside one engine frame. Sample the actor explicitly as above.
    Board->Tick(.01f);
    TestFalse(TEXT("Interrupted stage stops ticking after projection"), Board->IsActorTickEnabled());
    Enemy->SetActorLocation(FVector(1300,0,90));
    TestTrue(TEXT("Only a new interaction restarts after danger"), Board->GetView().Phase == EPhase::Threat && Board->TryStart());
    Hero->SetActorLocation(GirlSavior::Gallery::Mark + FVector(0,151,90));
    Board->Tick(.01f);
    TestTrue(TEXT("Outside the rim cancels"), Board->GetView().Phase == EPhase::Left && !Board->IsActorTickEnabled());
    Board->Project(true, false);
    TestTrue(TEXT("Silent locked final state"), Board->GetView().Score == 6 && Board->IsRewardReady()
        && !Board->TryStart() && !Board->IsActorTickEnabled());
    TInlineComponentArray<UPrimitiveComponent*> Parts(Board);
    for (const auto* Part : Parts)
    {
        TestTrue(TEXT("No part obstructs a pawn or projectile after the round"),
            !Part->IsQueryCollisionEnabled() || (Part->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block
            && Part->GetCollisionResponseToChannel(GirlSaviorCombatChannels::HeroProjectile) != ECR_Block));
    }
    return true;
}
#endif
