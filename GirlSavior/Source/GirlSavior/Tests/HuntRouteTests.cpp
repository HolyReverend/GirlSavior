#if WITH_DEV_AUTOMATION_TESTS

#include "Camp/GirlSaviorCampDefinition.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorExpeditionUpgradeWidgets.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Level.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Loot/GirlSaviorLootDefinitions.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorAuthoredHuntRouteTest,
    "GirlSavior.EliteHunt.Route.Authored", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorAuthoredHuntRouteTest::RunTest(const FString& Parameters)
{
    const auto* Hunt = LoadObject<UGirlSaviorExpeditionDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Expeditions/DA_Expedition_HuntStonebreaker.DA_Expedition_HuntStonebreaker"));
    if (!TestNotNull(TEXT("The saved Hunt definition exists"), Hunt))
    {
        return false;
    }
    FText Error;
    if (!Hunt->ValidateDefinition(Error))
    {
        AddError(Error.ToString());
        return false;
    }
    TestEqual(TEXT("Hunt stable mission ID"), Hunt->MissionId, FName(TEXT("Hunt.Stonebreaker")));
    TestEqual(TEXT("Hunt destination package"), Hunt->DestinationMap.ToSoftObjectPath().GetLongPackageFName(),
        FName(TEXT("/Game/Maps/TestMaps/HuntStonebreaker")));
    auto* World = Hunt->DestinationMap.LoadSynchronous();
    if (!TestNotNull(TEXT("The saved Hunt map loads"), World) || !World->PersistentLevel)
    {
        return false;
    }
    AGirlSaviorCombatEncounter* Encounter = nullptr;
    const AGirlSaviorCombatFeedbackPresenter* Presenter = nullptr;
    for (AActor* Actor : World->PersistentLevel->Actors)
    {
        if (auto* Candidate = Cast<AGirlSaviorCombatEncounter>(Actor))
        {
            TestNull(TEXT("The map has a single encounter"), Encounter);
            Encounter = Candidate;
        }
        if (auto* Candidate = Cast<AGirlSaviorCombatFeedbackPresenter>(Actor))
        {
            TestNull(TEXT("The map has a single presenter"), Presenter);
            Presenter = Candidate;
        }
    }
    auto* SavedRoute = Encounter ? Encounter->ExpeditionRoute.Get() : nullptr;
    if (!TestNotNull(TEXT("The authored encounter has the Hunt route"), SavedRoute)
        || !TestNotNull(TEXT("The map has an authored presenter"), Presenter)
        || !TestNotNull(TEXT("The route has a marked target"), SavedRoute->MarkedHuntTarget.Get())
        || !TestEqual(TEXT("The route has five ordered rooms"), Encounter->Rooms.Num(), 5))
    {
        return false;
    }
    TestEqual(TEXT("The encounter starts with two Pursuers and the marked target"), Encounter->PlacedEnemies.Num(), 3);
    TestEqual(TEXT("The Hunt has both authored caches"), SavedRoute->LootCaches.Num(), 2);
    const auto* FinalCache = SavedRoute->LootCaches.FindByPredicate([](const AGirlSaviorLootCache* Cache)
    {
        return Cache && Cache->CacheId == FName(TEXT("Hunt.Stonebreaker.FinalCache"));
    });
    const auto* SupplyCache = SavedRoute->LootCaches.FindByPredicate([](const AGirlSaviorLootCache* Cache)
    {
        return Cache && Cache->CacheId == FName(TEXT("Hunt.Stonebreaker.SupplyCache"));
    });
    if (!TestTrue(TEXT("The final cache is gated and supplies the pistol part"), FinalCache && (*FinalCache)->CacheDefinition
        && (*FinalCache)->bRequiresObjective && (*FinalCache)->CacheDefinition->FixedAwards
            == TArray<FGirlSaviorMaterialAward>{{TEXT("WatchmanFiringPin"), 1}})
        || !TestTrue(TEXT("The independent supply cache contains two shards"), SupplyCache && (*SupplyCache)->CacheDefinition
            && !(*SupplyCache)->bRequiresObjective && (*SupplyCache)->CacheDefinition->FixedAwards
                == TArray<FGirlSaviorMaterialAward>{{TEXT("TwilightAlloyShard"), 2}}))
    {
        return false;
    }
    TestEqual(TEXT("Saved choice widget"), GetPathNameSafe(Presenter->ExpeditionUpgradeChoiceWidgetClass.Get()),
        FString(TEXT("/Game/Blueprints/Combat/UI/WBP_ExpeditionUpgradeChoice.WBP_ExpeditionUpgradeChoice_C")));
    TestEqual(TEXT("Saved active upgrades widget"), GetPathNameSafe(Presenter->ExpeditionActiveUpgradesWidgetClass.Get()),
        FString(TEXT("/Game/Blueprints/Combat/UI/WBP_ExpeditionActiveUpgrades.WBP_ExpeditionActiveUpgrades_C")));

    const auto* Camp = LoadObject<UGirlSaviorCampDefinition>(nullptr,
        TEXT("/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype"));
    TestTrue(TEXT("The live Table lists the Hunt once"),
        Camp && Camp->GetListedMissionIds().FilterByPredicate([Hunt](FName Id) { return Id == Hunt->MissionId; }).Num() == 1);

    auto* Arena = Encounter->Rooms[3].Get();
    const auto* FinalLink = Arena ? Arena->Neighbors.FindByPredicate([Encounter](const FGirlSaviorRoomLink& Link)
    {
        return Link.Room == Encounter->Rooms.Last();
    }) : nullptr;
    auto* Gate = FinalLink ? FinalLink->Door.Get() : nullptr;
    if (!TestNotNull(TEXT("The Hunt uses a shared forward gate"), Gate))
    {
        return false;
    }
    TestFalse(TEXT("The gate is authored closed"), Gate->bStartsOpen);
    const bool bOriginallyOpen = Gate->IsOpen();
    Gate->SetOpen(false);
    ON_SCOPE_EXIT { Gate->SetOpen(bOriginallyOpen); };

    auto* Route = DuplicateObject(SavedRoute, SavedRoute->GetOuter());
    auto* Target = SavedRoute->MarkedHuntTarget.Get();
    const auto Spec = Hunt->MakeSpec();
    Route->MarkedHuntTarget = nullptr;
    TestFalse(TEXT("A route without its marked actor fails before binding"), Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
    Route->MarkedHuntTarget = Target;
    {
        TGuardValue SavedTags(Target->Tags, TArray<FName>{});
        TestFalse(TEXT("A marked actor with the wrong identity fails before binding"), Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
    }
    const auto* Ordinary = Encounter->PlacedEnemies.FindByPredicate([Target](const AGirlSaviorEnemyCharacter* Enemy)
        { return Enemy && Enemy != Target && IsValid(Enemy->Definition) && Enemy->Definition->Role == EGirlSaviorEnemyRole::Pursuer; });
    if (!TestNotNull(TEXT("The saved route provides an ordinary Pursuer definition for the negative binding case"), Ordinary))
    {
        return false;
    }
    {
        TGuardValue SavedDefinition(Target->Definition, (*Ordinary)->Definition);
        TestFalse(TEXT("The marked tag does not admit an ordinary enemy role"),
            Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
    }
    {
        auto DuplicateEnemies = Encounter->PlacedEnemies;
        DuplicateEnemies.Add(Target);
        TGuardValue SavedEnemies(Encounter->PlacedEnemies, MoveTemp(DuplicateEnemies));
        TestFalse(TEXT("Duplicating the marked actor in the roster fails before binding"),
            Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
    }
    {
        const auto PawnResponse = Gate->Bounds->GetCollisionResponseToChannel(ECC_Pawn);
        Gate->Bounds->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
        TestFalse(TEXT("An overlap-only gate cannot protect the forward exit"),
            Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
        Gate->Bounds->SetCollisionResponseToChannel(ECC_Pawn, PawnResponse);
    }
    {
        const FVector GateExtent = Gate->Bounds->GetUnscaledBoxExtent();
        Gate->Bounds->SetBoxExtent(FVector(GateExtent.X, 3000.0, GateExtent.Z));
        TestFalse(TEXT("A forward gate cannot extend into the retreat path"),
            Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
        Gate->Bounds->SetBoxExtent(GateExtent);
    }
    {
        auto* Cache = FinalCache->Get();
        TGuardValue RequiresObjective(Cache->bRequiresObjective, false);
        TestFalse(TEXT("The final cache rejects an authored bypass of the Hunt objective"),
            Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
    }
    {
        const FVector OriginalLocation = Target->GetActorLocation();
        const FVector OtherRoom = Encounter->Rooms[1]->Volume->GetComponentLocation();
        Target->SetActorLocation(FVector(OtherRoom.X, OtherRoom.Y, OriginalLocation.Z), false, nullptr, ETeleportType::TeleportPhysics);
        TestFalse(TEXT("A marked actor in the approach room fails before binding"),
            Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
        Target->SetActorLocation(OriginalLocation, false, nullptr, ETeleportType::TeleportPhysics);
        const FVector InsideEdge = Arena->Volume->GetComponentLocation()
            + FVector(Arena->Volume->GetScaledBoxExtent().X - 10.0, 0.0, OriginalLocation.Z - Arena->Volume->GetComponentLocation().Z);
        Target->SetActorLocation(InsideEdge, false, nullptr, ETeleportType::TeleportPhysics);
        TestTrue(TEXT("The displaced target center still lies inside the arena"), Arena->ContainsPoint(Target->GetActorLocation()));
        TestFalse(TEXT("The whole target capsule must fit inside the arena before binding"),
            Route->BindRoute(*Encounter, Spec, nullptr, false, Error));
        Target->SetActorLocation(OriginalLocation, false, nullptr, ETeleportType::TeleportPhysics);
    }
    if (!Route->BindRoute(*Encounter, Spec, nullptr, false, Error))
    {
        AddError(Error.ToString());
        return false;
    }
    TestTrue(TEXT("Only the tagged Stonebreaker is required"), Route->IsRequiredEnemy(*Target));
    const auto* Decoy = DuplicateObject(Target, Target->GetOuter());
    TestTrue(TEXT("The decoy has the same elite role and tag"),
        Decoy->Definition->Role == Target->Definition->Role && Decoy->ActorHasTag(Spec.Hunt.TargetInstanceId));
    TestTrue(TEXT("The route recognizes the bound target actor"), Route->IsMarkedHuntTarget(*Target));
    TestFalse(TEXT("Even a same-role, same-tag elite does not count as the bound target"), Route->IsMarkedHuntTarget(*Decoy));
    TestFalse(TEXT("A separate elite cannot satisfy marked kill credit"), Route->CanCompleteHuntTargetKill(*Decoy));
    TestFalse(TEXT("The Hunt starts with an incomplete objective"), Route->IsObjectiveComplete());
    return true;
}

#endif
