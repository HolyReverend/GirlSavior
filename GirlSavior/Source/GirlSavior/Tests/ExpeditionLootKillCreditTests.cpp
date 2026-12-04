#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorExpeditionLootKillCreditTest, "GirlSavior.Expedition.Loot.KillCredit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorExpeditionLootKillCreditTest::RunTest(const FString& Parameters)
{
    using ERole = EGirlSaviorEnemyRole;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    Encounter->bWavesEnabled = true;
    Encounter->WaveSettings = NewObject<UGirlSaviorWaveSettings>(Encounter);
    Encounter->WaveSettings->ShooterCap = 4;
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-800, 0, 0), FRotator::ZeroRotator);
    Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(100));
    Encounter->Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(50, 125, 0), FRotator::ZeroRotator);

    const auto SpawnRoom = [World](FName RoomId, double CenterXCm)
    {
        auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(CenterXCm, 0, 0), FRotator::ZeroRotator);
        Room->RoomId = RoomId;
        Room->Volume->SetBoxExtent(FVector(300));
        return Room;
    };
    auto* AwardRoom = SpawnRoom(TEXT("Test.Award"), 0);
    auto* AdjacentRoom = SpawnRoom(TEXT("Test.Adjacent"), 600);
    AwardRoom->Neighbors = {{AdjacentRoom, nullptr}};
    AdjacentRoom->Neighbors = {{AwardRoom, nullptr}};
    Encounter->Rooms = {AwardRoom, AdjacentRoom};

    auto* Profile = NewObject<UGirlSaviorCombatLootProfile>(Encounter);
    Profile->MaterialTable = NewObject<UDataTable>(Profile);
    Profile->MaterialTable->RowStruct = FGirlSaviorMaterialRow::StaticStruct();
    const FName MaterialId(TEXT("TestShard"));
    FGirlSaviorMaterialRow Row;
    Row.DisplayName = Row.ShortName = Row.Description = FText::FromString(TEXT("Test shard"));
    Row.Icon = NewObject<UTexture2D>(Profile->MaterialTable.Get());
    Row.Group = EGirlSaviorMaterialGroup::Weapon;
    Row.Tier = EGirlSaviorMaterialTier::Ordinary;
    Row.DisplayOrder = 10;
    Profile->MaterialTable->AddRow(MaterialId, Row);
    Profile->OrdinaryMaterialId = MaterialId;
    Profile->OrdinaryUnitsPerRoom = 3;
    Profile->CountingMode = EGirlSaviorCombatLootCountingMode::PerRole;
    Profile->KillsPerAwardByRole = {{ERole::Pursuer, 2}, {ERole::Shooter, 1}, {ERole::Charger, 2}};
    FGirlSaviorRunLootInit Init;
    Init.RunId = FGuid::NewGuid();
    Init.MissionId = TEXT("Test.KillCredit");
    Init.RoomIds = {AwardRoom->RoomId, AdjacentRoom->RoomId};
    Init.CombatLootProfile = Profile;
    FText Error;
    if (!TestTrue(TEXT("Initialize the encounter loot run"), Encounter->ExpeditionLoot->TryInitializeRun(Init, Error)))
    {
        AddError(Error.ToString());
        return false;
    }

    auto* ShooterDefinition = NewObject<UGirlSaviorEnemyDefinition>(Encounter);
    ShooterDefinition->Role = ERole::Shooter;
    ShooterDefinition->Shooter.ProjectileClass = AGirlSaviorTestProjectile::StaticClass();
    const auto SpawnShooter = [World, Encounter, ShooterDefinition, AwardRoom, this](
        FVector Location, AGirlSaviorCombatRoom& NavigationRoom, bool bPlaced, int64 GroupId)
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(Location, FRotator::ZeroRotator, Spawn);
        Enemy->Definition = ShooterDefinition;
        return TestTrue(TEXT("Register a live shooter through the encounter"),
            Encounter->RegisterEnemy(*Enemy, &NavigationRoom, AwardRoom->RoomId, bPlaced, GroupId)) ? Enemy : nullptr;
    };
    auto* First = SpawnShooter(FVector(-120, 0, 0), *AwardRoom, true, 0);
    auto* Second = SpawnShooter(FVector(0, 0, 0), *AwardRoom, true, 0);
    auto* Third = SpawnShooter(FVector(120, 0, 0), *AwardRoom, true, 0);
    if (!First || !Second || !Third)
    {
        return false;
    }
    Encounter->RunState = EGirlSaviorRunState::Active;
    TestFalse(TEXT("Direct encounter has no experience view"), Encounter->GetExperienceView().IsSet());
    TestTrue(TEXT("Initialize the managed experience ledger"), Encounter->RunExperience.Initialize(Init.RunId, 58, {}));
    Encounter->RefreshHeroRoom();
    TestEqual(TEXT("Hero starts in the award room"), Encounter->GetCurrentRoom(), AwardRoom);

    int32 AwardEvents = 0;
    const FDelegateHandle AwardHandle = Encounter->ExpeditionLoot->OnLootCommitted.AddLambda(
        [&AwardEvents](const FGirlSaviorLootCommit&) { ++AwardEvents; });
    const FName SupportSource(TEXT("Liora.TestSupport"));
    TArray<FName> CreditedSources;
    bool bReplayFirstCallback = true;
    const FDelegateHandle CreditHandle = Encounter->OnEnemyKillCredited.AddLambda(
        [this, Encounter, AwardRoom, First, &CreditedSources, &bReplayFirstCallback](
            FName RoomId, ERole Role, const FGirlSaviorDamageResult& Result)
        {
            TestEqual(TEXT("Credit uses the immutable room"), RoomId, AwardRoom->RoomId);
            TestEqual(TEXT("Credit retains the registered enemy role"), Role, ERole::Shooter);
            CreditedSources.Add(Result.Spec.SourceId);
            if (bReplayFirstCallback)
            {
                bReplayFirstCallback = false;
                Encounter->NotifyEnemyKilled(*First, Result);
            }
        });
    ON_SCOPE_EXIT
    {
        Encounter->OnEnemyKillCredited.Remove(CreditHandle);
        Encounter->ExpeditionLoot->OnLootCommitted.Remove(AwardHandle);
    };

    FGirlSaviorDamageSpec HeroHit;
    HeroHit.Physical = 1000.f;
    HeroHit.SourceFaction = EGirlSaviorFaction::Hero;
    HeroHit.SourceId = TEXT("Test.Pistol");
    HeroHit.Instigator = Encounter->Hero.Get();
    First->SetActorLocation(Encounter->SafeArea->GetActorLocation());
    TestEqual(TEXT("Real damage admission blocks a lethal shot inside the safe area"),
        First->GetDamageReceiver()->ResolveDamage(HeroHit).Outcome, EGirlSaviorDamageOutcome::BlockedBySafeArea);
    TestTrue(TEXT("A rejected hit leaves the enemy alive"), First->GetDamageReceiver()->IsAlive());
    First->SetActorLocation(FVector(560, 0, 0));
    Encounter->UpdateEnemyRoomsAndRetire();
    TestEqual(TEXT("Movement updates the navigation room before the kill"),
        Encounter->LiveEnemies.FindChecked(First).Room.Get(), AdjacentRoom);
    TestTrue(TEXT("Real hero shot kills the registered shooter"), First->GetDamageReceiver()->ResolveDamage(HeroHit).bKilled);
    TestEqual(TEXT("Reentrant death callback produces one kill credit"), CreditedSources.Num(), 1);
    TestEqual(TEXT("Reentrant death callback produces one loot award"), AwardEvents, 1);

    FGirlSaviorDamageSpec SupportHit;
    SupportHit.Magical = 1000.f;
    SupportHit.SourceFaction = EGirlSaviorFaction::Hero;
    SupportHit.SourceId = SupportSource;
    SupportHit.Delivery = EGirlSaviorDamageDelivery::Area;
    TestTrue(TEXT("Hero-owned support kills through the same resolver"),
        Second->GetDamageReceiver()->ResolveDamage(SupportHit).bKilled);
    TestTrue(TEXT("Support credit preserves a stable source ID without an actor"), CreditedSources.Contains(SupportSource));
    TestTrue(TEXT("Third credited shooter fills the room cap"), Third->GetDamageReceiver()->ResolveDamage(HeroHit).bKilled);
    TestEqual(TEXT("Three successful kills fill the cap"), AwardEvents, 3);

    Encounter->Hero->SetActorLocation(FVector(650, 125, 0));
    Encounter->RefreshHeroRoom();
    TestEqual(TEXT("Hero leaves through the adjacent room"), Encounter->GetCurrentRoom(), AdjacentRoom);
    Encounter->Hero->SetActorLocation(FVector(50, 125, 0));
    Encounter->RefreshHeroRoom();
    TestEqual(TEXT("Hero reenters the capped room"), Encounter->GetCurrentRoom(), AwardRoom);
    auto* Reinforcement = SpawnShooter(FVector(680, 0, 0), *AdjacentRoom, false, 51);
    auto* NeutralVictim = SpawnShooter(FVector(120, 0, 0), *AwardRoom, false, 52);
    auto* Despawned = SpawnShooter(FVector(-120, 0, 0), *AwardRoom, false, 53);
    if (!Reinforcement || !NeutralVictim || !Despawned)
    {
        return false;
    }
    TestTrue(TEXT("A reinforcement entering from the adjacent room still dies normally"),
        Reinforcement->GetDamageReceiver()->ResolveDamage(HeroHit).bKilled);
    FGirlSaviorDamageSpec NeutralHit = HeroHit;
    NeutralHit.SourceFaction = EGirlSaviorFaction::Neutral;
    NeutralHit.SourceId = TEXT("Test.Hazard");
    NeutralHit.Instigator.Reset();
    NeutralHit.Delivery = EGirlSaviorDamageDelivery::FloorHazard;
    TestTrue(TEXT("A neutral hazard can kill without credit"), NeutralVictim->GetDamageReceiver()->ResolveDamage(NeutralHit).bKilled);
    Encounter->UnregisterEnemy(Despawned);
    TestTrue(TEXT("Retiring an enemy does not require a death"), Despawned->GetDamageReceiver()->IsAlive());
    Despawned->Destroy();

    const FGirlSaviorRunLootSnapshot Snapshot = Encounter->ExpeditionLoot->CaptureRunLoot();
    const FGirlSaviorRoomLootState Room = Snapshot.CombatByRoom.FindRef(AwardRoom->RoomId);
    TestEqual(TEXT("Four eligible kills retain credit despite cap, neutral death and retirement"), CreditedSources.Num(), 4);
    TestEqual(TEXT("Four eligible kills were recorded in the original room"), Room.CreditedOrdinaryKills, 4);
    TestEqual(TEXT("Only three events were awarded"), AwardEvents, 3);
    TestEqual(TEXT("Only three units were awarded by the room"), Room.OrdinaryUnitsAwarded, 3);
    TestEqual(TEXT("Only three material units reached the bag"), Snapshot.Bag.MaterialCounts.FindRef(MaterialId), 3);
    TestEqual(TEXT("All four credited lethal hits grant experience"), Encounter->RunExperience.GetEarnedExperience().EnemyExperience, int64(4));
    TestEqual(TEXT("First two kills level up in the live encounter"), Encounter->GetExperienceView()->Level, 2);
    TestFalse(TEXT("Movement and adjacent reinforcements never credit the navigation room"),
        Snapshot.CombatByRoom.Contains(AdjacentRoom->RoomId));
    return true;
}

#endif
