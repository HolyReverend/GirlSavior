#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorWeaponExpeditionRouteTest, "GirlSavior.Expeditions.WeaponSearch.Route",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorWeaponExpeditionRouteTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
    auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-500, 0, 0), FRotator::ZeroRotator);
    Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(100));

    auto SpawnRoom = [&](FName RoomId, double PositionXCm)
    {
        auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(PositionXCm, 0, 0), FRotator::ZeroRotator);
        Room->RoomId = RoomId;
        Room->Volume->SetBoxExtent(FVector(200));
        return Room;
    };
    auto* Entry = SpawnRoom(TEXT("Entry"), 0);
    auto* Fight = SpawnRoom(TEXT("Fight"), 600);
    auto* Reward = SpawnRoom(TEXT("Reward"), 1200);
    auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(900, 0, 0), FRotator::ZeroRotator);
    Gate->bStartsOpen = false;
    Gate->SetOpen(false);
    Entry->Neighbors = {{Fight, nullptr}};
    Fight->Neighbors = {{Entry, nullptr}, {Reward, Gate}};
    Reward->Neighbors = {{Fight, Gate}};
    Encounter->Rooms = {Reward, Entry, Fight};

    auto* Bounds = World->SpawnActor<ATriggerBox>(Fight->GetActorLocation(), FRotator::ZeroRotator);
    CastChecked<UBoxComponent>(Bounds->GetCollisionComponent())->SetBoxExtent(FVector(200));
    auto* EnemyDefinition = NewObject<UGirlSaviorEnemyDefinition>(World);
    EnemyDefinition->Role = EGirlSaviorEnemyRole::Pursuer;
    auto SpawnEnemy = [&](double PositionXCm)
    {
        auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(PositionXCm, 0, 0), FRotator::ZeroRotator);
        Enemy->FixtureRoomBounds = Bounds;
        Enemy->Definition = EnemyDefinition;
        return Enemy;
    };
    auto* FirstEnemy = SpawnEnemy(550);
    auto* SecondEnemy = SpawnEnemy(650);
    Encounter->PlacedEnemies = {FirstEnemy, SecondEnemy};

    auto SpawnPoint = [&](EGirlSaviorExpeditionInteractionKind Kind, double PositionXCm)
    {
        auto* Point = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(
            FVector(PositionXCm, 0, 0), FRotator::ZeroRotator);
        Point->InteractionKind = Kind;
        return Point;
    };
    Route->MissionId = TEXT("WeaponSearch.Fixture");
    Route->WeaponPickup = SpawnPoint(EGirlSaviorExpeditionInteractionKind::WeaponPickup, 1100);
    const FName PickupSourceId(TEXT("Fixture.WeaponCrate"));
    Route->WeaponPickup->SourceId = PickupSourceId;
    Route->FinalExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::FinalExtraction, 1300);
    Route->EarlyExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::EarlyExtraction, 300);
    FGirlSaviorExpeditionSpec Spec;
    Spec.Mode = EGirlSaviorExpeditionMode::WeaponSearch;
    Spec.MissionId = Route->MissionId;
    Spec.RewardWeaponId = TEXT("Shotgun");
    Spec.EnemyRoles = {EGirlSaviorEnemyRole::Pursuer};
    Spec.Rooms = {{Entry->RoomId, EGirlSaviorExpeditionRoomRule::PassThrough},
        {Fight->RoomId, EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies},
        {Reward->RoomId, EGirlSaviorExpeditionRoomRule::RewardRoom}};
    FGirlSaviorWeaponRow RewardRow;
    RewardRow.DisplayName = FText::FromString(TEXT("Shotgun"));
    FText Error;
    Reward->Neighbors.Reset();
    TestFalse(TEXT("A missing reciprocal link refuses binding"), Route->BindRoute(*Encounter, Spec, RewardRow, false, Error));
    TestTrue(TEXT("The missing link diagnostic identifies the room to repair"), Error.ToString().Contains(Fight->RoomId.ToString()));
    Reward->Neighbors = {{Fight, Gate}};
    const FVector EarlyLocation = Route->EarlyExtraction->GetActorLocation();
    for (const FVector Unreachable : {FVector(300, 2400, 0), FVector(960, 0, 0), FVector(300, 0, 500)})
    {
        Route->EarlyExtraction->SetActorLocation(Unreachable);
        const bool bAdmitted = Route->BindRoute(*Encounter, Spec, RewardRow, false, Error);
        TestFalse(TEXT("Reject an off-route exit or an exit beyond the first closed gate"), bAdmitted);
        if (bAdmitted)
        {
            return false;
        }
    }
    Route->EarlyExtraction->SetActorLocation(EarlyLocation);
    if (!TestTrue(TEXT("Reordered authored rooms bind through stable IDs"), Route->BindRoute(*Encounter, Spec, RewardRow, false, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("The ordered spec supplies the entry room"), Route->GetEntryRoom(), Entry);
    TestTrue(TEXT("Both placed combatants are required"), Route->IsRequiredEnemy(*FirstEnemy) && Route->IsRequiredEnemy(*SecondEnemy));

    auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(FVector(300, 0, 0), FRotator::ZeroRotator);
    auto* Controller = World->SpawnActor<APlayerController>();
    Controller->SetAsLocalPlayerController();
    Controller->Possess(Hero);
    // Primitive components suppress overlap updates until their owning actor begins play.
    Hero->DispatchBeginPlay();
    Route->EarlyExtraction->DispatchBeginPlay();
    Route->WeaponPickup->DispatchBeginPlay();
    Route->FinalExtraction->DispatchBeginPlay();
    FGirlSaviorVitals Vitals;
    Vitals.MaxHealth = 50.f;
    Hero->GetDamageReceiver()->InitializeVitals(Vitals, EGirlSaviorFaction::Hero);
    Encounter->Hero = Hero;
    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->CampRunId = FGuid::NewGuid();
    Encounter->ExpeditionRoute = Route;
    Encounter->bSettlementRouteBound = true;
    TestTrue(TEXT("Initialize experience for the weapon route"), Encounter->RunExperience.Initialize(Encounter->CampRunId, 0, {}));

    const auto MoveTo = [&](const AGirlSaviorExpeditionInteractionPoint& Point)
    {
        Hero->SetActorLocation(Point.GetActorLocation() + FVector(25, 0, 0));
        Hero->GetRootComponent()->UpdateOverlaps();
    };
    EGirlSaviorExpeditionInteractionKind ExitKind;
    MoveTo(*Route->EarlyExtraction);
    TestTrue(TEXT("Fixture hero is locally controlled"), Hero->IsLocallyControlled());
    TestTrue(TEXT("Fixture hero's collision shape reaches the early point"),
        Route->EarlyExtraction->IsPawnInReach(*Hero));
    auto* Wall = World->SpawnActor<AActor>();
    auto* WallCollision = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(WallCollision);
    WallCollision->InitBoxExtent(FVector(2, 40, 100));
    WallCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    WallCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    WallCollision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    WallCollision->RegisterComponent();
    WallCollision->SetWorldLocation(Route->EarlyExtraction->GetActorLocation() + FVector(12, 0, 0));
    TestFalse(TEXT("A visibility-blocking wall prevents the early-exit action"), Route->TryInteract(*Hero, Error));
    WallCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestTrue(TEXT("The empty early exit can stage a request"), Route->TryInteract(*Hero, Error));
    TestFalse(TEXT("A request cannot resolve on the input frame"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
    {
        TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
        TestTrue(TEXT("The following frame can resolve the early request"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
        TestTrue(TEXT("The consumed request identifies the early exit"), ExitKind == EGirlSaviorExpeditionInteractionKind::EarlyExtraction);
        TestFalse(TEXT("A request can only be consumed once"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
    }

    MoveTo(*Route->WeaponPickup);
    TestFalse(TEXT("The pickup is blocked while its progression gate is closed"), Route->TryInteract(*Hero, Error));
    Route->NotifyRequiredEnemyKilled(*FirstEnemy);
    Route->NotifyRequiredEnemyKilled(*FirstEnemy);
    TestFalse(TEXT("A repeated kill cannot open the gate"), Gate->IsOpen());
    Route->NotifyRequiredEnemyKilled(*SecondEnemy);
    TestTrue(TEXT("The final distinct kill opens the gate"), Gate->IsOpen());
    TestEqual(TEXT("An open weapon gate does not grant objective XP"), Encounter->RunExperience.GetEarnedExperience().ObjectiveExperience, int64(0));

    MoveTo(*Route->FinalExtraction);
    TestFalse(TEXT("The final exit is blocked until the weapon is picked up"), Route->TryInteract(*Hero, Error));
    MoveTo(*Route->WeaponPickup);
    TestTrue(TEXT("The pickup stages the selected reward"), Route->TryInteract(*Hero, Error));
    TestEqual(TEXT("The pending weapon is the selected reward"), Route->GetPendingWeaponId(), Spec.RewardWeaponId);
    TestFalse(TEXT("A collected pickup cannot be used again"), Route->TryInteract(*Hero, Error));
    TestEqual(TEXT("Picking up the weapon awards the objective once"), Encounter->RunExperience.GetEarnedExperience().ObjectiveExperience, int64(30));
    MoveTo(*Route->FinalExtraction);
    TestTrue(TEXT("The final exit can now stage a request"), Route->TryInteract(*Hero, Error));
    {
        TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
        TestTrue(TEXT("The staged final exit is ready on the next frame"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
        Route->RecordExtractionFailure();
        TestEqual(TEXT("Saving failure retains the weapon for retry"), Route->GetPendingWeaponId(), Spec.RewardWeaponId);
        TestFalse(TEXT("Saving failure reports status"), Route->GetInteractionView(*Hero).Status.IsEmpty());
        TestTrue(TEXT("Saving failure permits a fresh exit request"), Route->TryInteract(*Hero, Error));
        Encounter->MissionName = FText::FromName(Spec.MissionId);
        auto* PickupActor = Route->WeaponPickup.Get();
        Route->WeaponPickup = nullptr;
        const auto LegacyRequest = Encounter->CaptureSettlement(EGirlSaviorExpeditionEnding::EarlyExit);
        TestTrue(TEXT("A no-loot pickup retains its admitted source through settlement"),
            LegacyRequest.BagRows.Num() == 1 && LegacyRequest.BagRows[0].Find.SourceId == PickupSourceId);
        Route->WeaponPickup = PickupActor;

        const auto* SavedLoot = LoadObject<UGirlSaviorCombatLootProfile>(nullptr,
            TEXT("/Game/Data/DataAssets/Expeditions/Loot/DA_CombatLoot_Weapon.DA_CombatLoot_Weapon"));
        const auto* WeaponTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DataTables/Weapons/DT_Weapons.DT_Weapons"));
        if (!TestNotNull(TEXT("Saved loot profile"), SavedLoot) || !TestNotNull(TEXT("Weapon catalog"), WeaponTable))
        {
            return false;
        }
        auto* LootProfile = DuplicateObject(SavedLoot, World);
        auto* MaterialTable = DuplicateObject(LootProfile->MaterialTable.Get(), World);
        LootProfile->MaterialTable = MaterialTable;
        FGirlSaviorRunLootInit LootInit;
        LootInit.RunId = Encounter->CampRunId;
        LootInit.MissionId = Spec.MissionId;
        LootInit.RoomIds = {Entry->RoomId, Fight->RoomId, Reward->RoomId};
        LootInit.CombatLootProfile = LootProfile;
        Route->PopulateLootSources(LootInit);
        if (!TestTrue(TEXT("Admit an isolated material catalog"), Encounter->ExpeditionLoot->TryInitializeRun(LootInit, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        Route->BindLoot(*Encounter->ExpeditionLoot);
        Encounter->ExpeditionLootWeaponTable = WeaponTable;
        Route->CancelExtractionRequest();
        MoveTo(*Route->WeaponPickup);
        if (!TestTrue(TEXT("Collect weapon into the authoritative bag"), Route->TryInteract(*Hero, Error)))
        {
            return false;
        }
        const FName OrdinaryMaterialId = LootProfile->OrdinaryMaterialId;
        TestTrue(TEXT("Award three material units"), Encounter->ExpeditionLoot->TryGrantFeedFixtureMaterials({{OrdinaryMaterialId, 3}}));
        MaterialTable->RemoveRow(OrdinaryMaterialId);
        const auto MissingMaterial = Encounter->CaptureSettlement(EGirlSaviorExpeditionEnding::EarlyExit);
        TestTrue(TEXT("A removed catalog row remains in the frozen settlement at its earned quantity"),
            MissingMaterial.BagRows.ContainsByPredicate([OrdinaryMaterialId](const auto& Row)
            {
                return Row.MaterialId == OrdinaryMaterialId && Row.OriginalCount == 3 && Row.DisplayName.ToString() == OrdinaryMaterialId.ToString();
            }));
        auto* RejectedProfile = NewObject<UGirlSaviorWeaponProfileSubsystem>(NewObject<UGameInstance>());
        RejectedProfile->SetTestStorage(FGuid::NewGuid(), false, true);
        if (!TestTrue(TEXT("Open campaign for unknown-material attempt"), RejectedProfile->EnsureLoaded(*WeaponTable, Error)))
        {
            return false;
        }
        auto* RejectedCampaign = RejectedProfile->GetCampaignSave();
        TestEqual(TEXT("An unknown material explicitly rejects the entire result"), RejectedCampaign->TryCommitExpeditionResult(
            *WeaponTable, RejectedProfile->GetCampaignId(), MissingMaterial, {}, Error), EGirlSaviorCampaignCommitResult::Rejected);
        TestTrue(TEXT("Rejected catalog mutation writes no receipt or credit"),
            !RejectedCampaign->GetPendingExpeditionResult() && RejectedCampaign->GetCommittedCampaignState()->Warehouse.IsEmpty()
            && !RejectedProfile->GetUnlockedWeaponIds().Contains(Spec.RewardWeaponId));
        const auto* SavedMaterial = SavedLoot->MaterialTable->FindRow<FGirlSaviorMaterialRow>(OrdinaryMaterialId, TEXT("RestoreCatalogFixture"));
        if (!TestNotNull(TEXT("Restore the isolated catalog before testing actor removal"), SavedMaterial))
        {
            return false;
        }
        MaterialTable->AddRow(OrdinaryMaterialId, *SavedMaterial);
        Route->WeaponPickup->Destroy();
        TestTrue(TEXT("The objective stays complete when the collected actor is removed"), Route->IsObjectiveComplete());
        for (const auto Ending : {EGirlSaviorExpeditionEnding::EarlyExit, EGirlSaviorExpeditionEnding::Defeated})
        {
            auto* Profile = NewObject<UGirlSaviorWeaponProfileSubsystem>(NewObject<UGameInstance>());
            Profile->SetTestStorage(FGuid::NewGuid(), false, true);
            if (!TestTrue(TEXT("Open isolated campaign"), Profile->EnsureLoaded(*WeaponTable, Error)))
            {
                return false;
            }
            auto* Campaign = Profile->GetCampaignSave();
            const auto Request = Encounter->CaptureSettlement(Ending);
            const auto Result = Campaign->TryCommitExpeditionResult(*WeaponTable, Profile->GetCampaignId(),
                Request, {OrdinaryMaterialId}, Error);
            TestEqual(TEXT("Collected weapon survives actor removal in verified result"), Result, EGirlSaviorCampaignCommitResult::Applied);
            if (const auto* Receipt = Campaign->GetPendingExpeditionResult())
            {
                const bool bDelivered = Ending == EGirlSaviorExpeditionEnding::EarlyExit;
                TestTrue(TEXT("The full report keeps the find's original identity and outcome"),
                    Receipt->bHasFullReport && Receipt->Report.Request.Objective.bCompleted
                    && Receipt->Report.Request.BagRows.Num() == 2 && Receipt->Report.RowResults.Num() == 2
                    && Receipt->Report.Request.BagRows.Last().Find.SourceId == PickupSourceId
                    && Receipt->Report.RowResults.Last().bFindDelivered == bDelivered
                    && Receipt->Report.RowResults.Last().bFindLost == !bDelivered
                    && Receipt->ResourceCredits.FindRef(OrdinaryMaterialId) == (bDelivered ? 3 : 1)
                    && Profile->GetUnlockedWeaponIds().Contains(Spec.RewardWeaponId) == bDelivered);
            }
        }
        MoveTo(*Route->FinalExtraction);
        Route->CancelExtractionRequest();
        TestTrue(TEXT("The final gate remains usable after removing the collected pickup"), Route->TryInteract(*Hero, Error));
        Encounter->OnHeroDied({});
    }
    {
        TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
        TestFalse(TEXT("Defeat cancels a staged request before the next frame"), Route->TakeReadyExtractionRequest(*Hero, ExitKind));
    }
    TestTrue(TEXT("Defeat reports the weapon lost"), Route->GetOutcome().WeaponStatus == EGirlSaviorExpeditionWeaponOutcome::Lost);
    TestTrue(TEXT("Defeat clears the pending reward"), Route->GetPendingWeaponId().IsNone());
    TestTrue(TEXT("Death with a staged request closes the encounter as defeated"),
        Encounter->GetRunState() == EGirlSaviorRunState::Defeated);

    Gate->SetOpen(false);
    auto* CombatClearRoute = World->SpawnActor<AGirlSaviorExpeditionRoute>();
    CombatClearRoute->MissionId = TEXT("CombatClear.Fixture");
    CombatClearRoute->EarlyExtraction = Route->EarlyExtraction;
    CombatClearRoute->FinalExtraction = Route->FinalExtraction;
    Spec.MissionId = CombatClearRoute->MissionId;
    Spec.Mode = EGirlSaviorExpeditionMode::CombatClear;
    Spec.RewardWeaponId = NAME_None;
    Spec.Rooms.Last().Rule = EGirlSaviorExpeditionRoomRule::PassThrough;
    if (!TestTrue(TEXT("Combat Clear binds without a pickup or weapon row"),
        CombatClearRoute->BindRoute(*Encounter, Spec, nullptr, false, Error)))
    {
        AddError(Error.ToString());
        return false;
    }
    Encounter->RunState = EGirlSaviorRunState::Active;
    Encounter->ExpeditionRoute = CombatClearRoute;
    Encounter->RunExperience = {};
    Encounter->CampRunId = FGuid::NewGuid();
    TestTrue(TEXT("Initialize experience for Combat Clear"), Encounter->RunExperience.Initialize(Encounter->CampRunId, 0, {}));
    MoveTo(*CombatClearRoute->FinalExtraction);
    TestFalse(TEXT("Combat Clear final exit stays closed with an outstanding fight"),
        CombatClearRoute->TryInteract(*Hero, Error));
    MoveTo(*CombatClearRoute->EarlyExtraction);
    TestTrue(TEXT("Combat Clear permits an early exit before the fight"), CombatClearRoute->TryInteract(*Hero, Error));
    CombatClearRoute->CancelExtractionRequest();
    CombatClearRoute->NotifyRequiredEnemyKilled(*FirstEnemy);
    TestEqual(TEXT("Combat Clear captures the number of distinct credited objective enemies"),
        CombatClearRoute->GetDefeatedRequiredEnemyCount(), 1);
    CombatClearRoute->NotifyRequiredEnemyKilled(*SecondEnemy);
    TestTrue(TEXT("Combat Clear completes when its required fight is cleared"), CombatClearRoute->IsObjectiveComplete());
    TestEqual(TEXT("Clearing the required fight awards objective XP"), Encounter->RunExperience.GetEarnedExperience().ObjectiveExperience, int64(30));
    TestTrue(TEXT("Early exit is still available after the objective"), CombatClearRoute->TryInteract(*Hero, Error));
    CombatClearRoute->CancelExtractionRequest();
    MoveTo(*CombatClearRoute->FinalExtraction);
    TestTrue(TEXT("Combat Clear reaches its final point without a weapon"), CombatClearRoute->TryInteract(*Hero, Error));
    return true;
}

#endif
