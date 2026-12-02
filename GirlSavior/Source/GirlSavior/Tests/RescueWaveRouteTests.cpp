#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Combat/GirlSaviorVitalsSettings.h"
#include "Components/BoxComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWavePolicy.h"
#include "Encounters/GirlSaviorWaveSettings.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "Expeditions/GirlSaviorExpeditionDefinition.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGirlSaviorRescueWaveRouteTest, "GirlSavior.Expeditions.Rescue.WaveRoute",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGirlSaviorRescueWaveRouteTest::RunTest(const FString& Parameters)
{
    const auto ExerciseRoute = [&](bool bLethalAtThreshold)
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        ON_SCOPE_EXIT
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        };
        auto* Encounter = World->SpawnActor<AGirlSaviorCombatEncounter>();
        auto* Route = World->SpawnActor<AGirlSaviorExpeditionRoute>();
        Encounter->bWavesEnabled = true;
        Encounter->WaveSettings = NewObject<UGirlSaviorWaveSettings>(Encounter);
        Encounter->SafeArea = World->SpawnActor<AGirlSaviorSafeArea>(FVector(-175, 0, 0), FRotator::ZeroRotator);
        Encounter->SafeArea->SafeVolume->SetBoxExtent(FVector(50));

        const auto SpawnRoom = [&](FName RoomId, double CenterXCm)
        {
            auto* Room = World->SpawnActor<AGirlSaviorCombatRoom>(FVector(CenterXCm, 0, 0), FRotator::ZeroRotator);
            Room->RoomId = RoomId;
            Room->Volume->SetBoxExtent(FVector(290, 250, 150));
            Room->Profile = NewObject<UGirlSaviorWaveProfile>(Room);
            Room->Profile->Recipes.AddDefaulted_GetRef().Roles = {EGirlSaviorEnemyRole::Pursuer};
            auto& Entrance = Room->Entrances.AddDefaulted_GetRef();
            Entrance.EntranceId = TEXT("Fixture.Entrance");
            for (int32 SlotIndex = 0; SlotIndex < Encounter->WaveSettings->MaxGroupSize; ++SlotIndex)
            {
                Entrance.Slots.Emplace(FVector(150, -180 + SlotIndex * 100, 0));
            }
            return Room;
        };
        auto* Approach = SpawnRoom(TEXT("Approach"), 0);
        auto* Arena = SpawnRoom(TEXT("Arena"), 600);
        auto* FinalRoom = SpawnRoom(TEXT("Final"), 1200);
        auto* Gate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(900, 0, 0), FRotator::ZeroRotator);
        Gate->bStartsOpen = false;
        Gate->SetOpen(false);
        Approach->Neighbors = {{Arena, nullptr}};
        Arena->Neighbors = {{Approach, nullptr}, {FinalRoom, Gate}};
        FinalRoom->Neighbors = {{Arena, Gate}};
        Encounter->Rooms = {Approach, Arena, FinalRoom};

        const auto SpawnPoint = [&](EGirlSaviorExpeditionInteractionKind Kind, FName SourceId, double CenterXCm)
        {
            auto* Point = World->SpawnActor<AGirlSaviorExpeditionInteractionPoint>(
                FVector(CenterXCm, 0, 0), FRotator::ZeroRotator);
            Point->InteractionKind = Kind;
            Point->SourceId = SourceId;
            Point->InteractionVolume->SetBoxExtent(FVector(45, 45, 95));
            return Point;
        };
        Route->MissionId = TEXT("Rescue.WaveFixture");
        Route->RescuePortal = SpawnPoint(EGirlSaviorExpeditionInteractionKind::RescuePortal, TEXT("Fixture.Portal"), 600);
        Route->EarlyExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::EarlyExtraction, TEXT("Fixture.Early"), 175);
        Route->FinalExtraction = SpawnPoint(EGirlSaviorExpeditionInteractionKind::FinalExtraction, TEXT("Fixture.Final"), 1350);

        auto* Definition = NewObject<UGirlSaviorExpeditionDefinition>(World);
        Definition->Mode = EGirlSaviorExpeditionMode::HeroineRescue;
        Definition->MissionId = Route->MissionId;
        Definition->RescuedHeroineId = TEXT("Liora");
        Definition->RescueChargeDurationSeconds = 2.f;
        Definition->Rooms = {{Approach->RoomId, EGirlSaviorExpeditionRoomRule::PassThrough},
            {Arena->RoomId, EGirlSaviorExpeditionRoomRule::EvacuateHeroine},
            {FinalRoom->RoomId, EGirlSaviorExpeditionRoomRule::PassThrough}};

        FText Error;
        using ERole = EGirlSaviorEnemyRole;
        const auto AddEnemyClass = [&](ERole Role, const TCHAR* ClassPath)
        {
            UClass* EnemyClass = LoadClass<AGirlSaviorEnemyCharacter>(nullptr, ClassPath);
            TestNotNull(TEXT("The existing wave class resolves"), EnemyClass);
            Encounter->EnemyClasses.Add(Role, EnemyClass);
        };
        AddEnemyClass(ERole::Pursuer, TEXT("/Game/Blueprints/Combat/BP_EnemyPursuer.BP_EnemyPursuer_C"));
        AddEnemyClass(ERole::Shooter, TEXT("/Game/Blueprints/Combat/BP_EnemyShooter.BP_EnemyShooter_C"));
        AddEnemyClass(ERole::Charger, TEXT("/Game/Blueprints/Combat/BP_EnemyCharger.BP_EnemyCharger_C"));
        TestTrue(TEXT("Rooms without an authored override allow reinforcements"), Approach->bAllowsReinforcements);
        if (!TestTrue(TEXT("The fixture satisfies the shared wave route validator"), Encounter->ValidateWaveRoute()))
        {
            return false;
        }

        auto* ActiveProfile = NewObject<UGirlSaviorWaveProfile>(Route);
        ActiveProfile->TargetCount = 6;
        ActiveProfile->RefillThreshold = 4;
        ActiveProfile->bHasIntroduction = true;
        ActiveProfile->IntroductionRole = ERole::Shooter;
        ActiveProfile->Recipes.AddDefaulted_GetRef().Roles = {ERole::Pursuer, ERole::Pursuer};
        Definition->EnemyRoles = {ERole::Pursuer, ERole::Shooter};
        const auto Spec = Definition->MakeSpec();

        const auto BindRescue = [&](const FGirlSaviorExpeditionSpec& RescueSpec)
        {
            return Route->BindRoute(*Encounter, RescueSpec, nullptr, false, Error);
        };
        if (!bLethalAtThreshold)
        {
            TestFalse(TEXT("Missing active profile rejects a wave-enabled rescue"), BindRescue(Spec));
            Route->ActiveRescueWaveProfile = Arena->Profile;
            TestFalse(TEXT("Reusing the arena default as its override rejects the binding"), BindRescue(Spec));
            Route->ActiveRescueWaveProfile = ActiveProfile;

            TSet<ERole> WaveRoles;
            if (!TestTrue(TEXT("The read-only route validator accepts the fixture profiles"),
                Route->TryGetAuthoredRescueWaveRoles(*Encounter, *Arena, WaveRoles)))
            {
                return false;
            }
            TestTrue(TEXT("The roster includes repeat and introduction roles, but excludes an unused class slot"),
                WaveRoles.Num() == 2 && WaveRoles.Contains(ERole::Pursuer) && WaveRoles.Contains(ERole::Shooter));

            {
                TGuardValue<bool> DisableStart(Approach->bAllowsReinforcements, false);
                AddExpectedError(TEXT("Room with reinforcements disabled must omit its profile and entrances"),
                    EAutomationExpectedErrorFlags::Contains, 2);
                {
                    TGuardValue<TArray<FGirlSaviorWaveEntrance>> RemoveEntrances(Approach->Entrances, {});
                    TestFalse(TEXT("A disabled room rejects a wave profile"), Encounter->ValidateWaveRoute());
                }
                {
                    TGuardValue<TObjectPtr<UGirlSaviorWaveProfile>> RemoveProfile(Approach->Profile, nullptr);
                    TestFalse(TEXT("A disabled room rejects wave entrances"), Encounter->ValidateWaveRoute());
                    TGuardValue<TArray<FGirlSaviorWaveEntrance>> RemoveEntrances(Approach->Entrances, {});
                    TestTrue(TEXT("A disabled start with no wave bindings contributes no roles"),
                        Route->TryGetAuthoredRescueWaveRoles(*Encounter, *Arena, WaveRoles)
                        && WaveRoles.Num() == 2 && WaveRoles.Contains(ERole::Pursuer) && WaveRoles.Contains(ERole::Shooter));
                    AddExpectedError(TEXT("Invalid topology link"), EAutomationExpectedErrorFlags::Contains, 1);
                    Approach->Neighbors.Add({Approach, nullptr});
                    TestFalse(TEXT("Topology links are still checked in a disabled room"), Encounter->ValidateWaveRoute());
                    Approach->Neighbors.Pop();
                }
            }
            {
                TGuardValue<bool> DisableArena(Arena->bAllowsReinforcements, false);
                TGuardValue<TObjectPtr<UGirlSaviorWaveProfile>> RemoveProfile(Arena->Profile, nullptr);
                TGuardValue<TArray<FGirlSaviorWaveEntrance>> RemoveEntrances(Arena->Entrances, {});
                TestFalse(TEXT("The rescue arena must allow its active reinforcements"),
                    Route->TryGetAuthoredRescueWaveRoles(*Encounter, *Arena, WaveRoles));
            }

            {
                TGuardValue<int32> InvalidThreshold(ActiveProfile->RefillThreshold, 7);
                TestFalse(TEXT("An invalid active profile rejects the binding"), BindRescue(Spec));
            }
            {
                TGuardValue<int32> InvalidTarget(Approach->Profile->TargetCount, 9);
                AddExpectedError(TEXT("Invalid/duplicate wave room"), EAutomationExpectedErrorFlags::Contains, 1);
                TestFalse(TEXT("A default outside shared settings rejects the route"),
                    Route->TryGetAuthoredRescueWaveRoles(*Encounter, *Arena, WaveRoles));
            }
            {
                TGuardValue<bool> ArenaIntroduction(Arena->Profile->bHasIntroduction, true);
                TestFalse(TEXT("The arena default cannot consume the active profile's introduction"), BindRescue(Spec));
            }
            {
                TGuardValue<int32> DisabledShooter(Encounter->WaveSettings->ShooterCap, 0);
                ActiveProfile->bHasIntroduction = false;
                ActiveProfile->Recipes[0].Roles.Add(ERole::Shooter);
                TestFalse(TEXT("A recipe cannot advertise a role disabled by the shared cap"), BindRescue(Spec));
                ActiveProfile->Recipes[0].Roles.Pop();
                ActiveProfile->bHasIntroduction = true;
            }

            auto IncorrectSpec = Spec;
            IncorrectSpec.EnemyRoles = {ERole::Pursuer, ERole::Charger};
            TestFalse(TEXT("A different catalog roster with the same size rejects the binding"), BindRescue(IncorrectSpec));
            auto MissingIntroductionSpec = Spec;
            MissingIntroductionSpec.EnemyRoles = {ERole::Pursuer};
            TestFalse(TEXT("The roster must advertise an enabled introduction"), BindRescue(MissingIntroductionSpec));

            auto* ApproachGate = World->SpawnActor<AGirlSaviorCombatDoor>(FVector(300, 0, 0), FRotator::ZeroRotator);
            ApproachGate->bStartsOpen = false;
            ApproachGate->SetOpen(false);
            Approach->Neighbors[0].Door = ApproachGate;
            Arena->Neighbors[0].Door = ApproachGate;
            auto PlacedClearSpec = Spec;
            PlacedClearSpec.Rooms[0].Rule = EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies;
            TestFalse(TEXT("Waves cannot stand in for the roster of a separate placed-clear gate"), BindRescue(PlacedClearSpec));

            auto* ApproachBounds = World->SpawnActor<ATriggerBox>(Approach->GetActorLocation(), FRotator::ZeroRotator);
            CastChecked<UBoxComponent>(ApproachBounds->GetCollisionComponent())->SetBoxExtent(FVector(140));
            const auto SpawnPlacedCharger = [&](double OffsetYCm)
            {
                auto* Charger = World->SpawnActor<AGirlSaviorEnemyCharacter>(
                    Approach->GetActorLocation() + FVector(0, OffsetYCm, 0), FRotator::ZeroRotator);
                Charger->Definition = Encounter->GetEnemyDefaults(ERole::Charger)->Definition;
                Charger->FixtureRoomBounds = ApproachBounds;
                return Charger;
            };
            const auto BindChargeClearRoute = [&](const TCHAR* Description, bool bExpected)
            {
                auto* PlacedClearRoute = World->SpawnActor<AGirlSaviorExpeditionRoute>();
                PlacedClearRoute->MissionId = Route->MissionId;
                PlacedClearRoute->ActiveRescueWaveProfile = ActiveProfile;
                PlacedClearRoute->RescuePortal = Route->RescuePortal;
                PlacedClearRoute->EarlyExtraction = Route->EarlyExtraction;
                PlacedClearRoute->FinalExtraction = Route->FinalExtraction;
                const bool bBound = PlacedClearRoute->BindRoute(*Encounter, PlacedClearSpec, nullptr, false, Error);
                TestEqual(Description, bBound, bExpected);
                PlacedClearRoute->Destroy();
            };
            auto* FirstCharger = SpawnPlacedCharger(-100);
            auto* SecondCharger = SpawnPlacedCharger(100);
            PlacedClearSpec.EnemyRoles.Add(ERole::Charger);
            Encounter->PlacedEnemies = {FirstCharger};
            {
                TGuardValue<int32> DisabledCharger(Encounter->WaveSettings->ChargerCap, 0);
                BindChargeClearRoute(TEXT("A placed Charger cannot bind when the shared Charger cap is zero"), false);
            }
            BindChargeClearRoute(TEXT("One placed Charger binds with a matching roster and cap of one"), true);
            Encounter->PlacedEnemies.Add(SecondCharger);
            BindChargeClearRoute(TEXT("Two placed Chargers cannot bind when the shared Charger cap is one"), false);
            Encounter->PlacedEnemies.Reset();
            FirstCharger->Destroy();
            SecondCharger->Destroy();
            ApproachBounds->Destroy();
            Approach->Neighbors[0].Door = nullptr;
            Arena->Neighbors[0].Door = nullptr;
            ApproachGate->Destroy();

            const auto CheckNonRescueWaves = [&](EGirlSaviorExpeditionMode Mode, const TCHAR* Rejection)
            {
                auto* OtherRoute = World->SpawnActor<AGirlSaviorExpeditionRoute>();
                OtherRoute->MissionId = Route->MissionId;
                OtherRoute->EarlyExtraction = Route->EarlyExtraction;
                OtherRoute->FinalExtraction = Route->FinalExtraction;
                auto OtherSpec = Spec;
                OtherSpec.Mode = Mode;
                OtherSpec.RescuedHeroineId = NAME_None;
                OtherSpec.Rooms[1].Rule = EGirlSaviorExpeditionRoomRule::DefeatPlacedEnemies;
                OtherSpec.EnemyRoles = {ERole::Pursuer};
                const bool bWeaponSearch = Mode == EGirlSaviorExpeditionMode::WeaponSearch;
                FGirlSaviorWeaponRow RewardRow;
                if (bWeaponSearch)
                {
                    OtherSpec.Rooms[2].Rule = EGirlSaviorExpeditionRoomRule::RewardRoom;
                    OtherSpec.RewardWeaponId = TEXT("Fixture.Weapon");
                    RewardRow.DisplayName = FText::FromString(TEXT("Fixture weapon"));
                    OtherRoute->WeaponPickup = SpawnPoint(EGirlSaviorExpeditionInteractionKind::WeaponPickup, TEXT("Fixture.Weapon"), 1100);
                }
                auto* Bounds = World->SpawnActor<ATriggerBox>(Arena->GetActorLocation(), FRotator::ZeroRotator);
                CastChecked<UBoxComponent>(Bounds->GetCollisionComponent())->SetBoxExtent(FVector(240));
                auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(FVector(600, -100, 0), FRotator::ZeroRotator);
                Enemy->FixtureRoomBounds = Bounds;
                Enemy->Definition = NewObject<UGirlSaviorEnemyDefinition>(World);
                Encounter->PlacedEnemies = {Enemy};

                const FGirlSaviorWeaponRow* Weapon = bWeaponSearch ? &RewardRow : nullptr;
                TestFalse(Rejection, OtherRoute->BindRoute(*Encounter, OtherSpec, Weapon, false, Error));
                Encounter->bWavesEnabled = false;
                if (!TestTrue(TEXT("The same non-rescue fixture binds with waves disabled"),
                    OtherRoute->BindRoute(*Encounter, OtherSpec, Weapon, false, Error)))
                {
                    AddError(Error.ToString());
                }
                Encounter->bWavesEnabled = true;
                Encounter->PlacedEnemies.Reset();
                Enemy->Destroy();
                Bounds->Destroy();
                if (bWeaponSearch)
                {
                    OtherRoute->WeaponPickup->Destroy();
                }
                OtherRoute->Destroy();
            };
            CheckNonRescueWaves(EGirlSaviorExpeditionMode::CombatClear, TEXT("Combat Clear rejects wave-enabled binding"));
            CheckNonRescueWaves(EGirlSaviorExpeditionMode::WeaponSearch, TEXT("Weapon Search rejects wave-enabled binding"));
        }

        Route->ActiveRescueWaveProfile = ActiveProfile;
        if (!TestTrue(TEXT("A wave-enabled rescue binds an evacuation gate with no placed enemies"), BindRescue(Spec)))
        {
            AddError(Error.ToString());
            return false;
        }

        if (!bLethalAtThreshold)
        {
            Encounter->SafeArea->ConfigureForCombat();
            // Exercise the guard without navigation. The Development launch checks normal gate registration.
            Encounter->RouteDoors.Add(TWeakObjectPtr<const AGirlSaviorCombatDoor>(Arena->Neighbors.Last().Door.Get()));
            const FVector ArenaSide(780, 0, 0);
            const FVector FinalSide(1020, 0, 0);
            constexpr float CapsuleRadiusCm = 34.0f;
            TestFalse(TEXT("The test segment is clear of protection"), Encounter->CrossesSafeArea(ArenaSide, FinalSide, CapsuleRadiusCm));
            TestFalse(TEXT("The bound closed rescue gate immediately rejects a crossing segment"),
                Encounter->CanTraverseCombatSegment(ArenaSide, FinalSide, CapsuleRadiusCm));
            Gate->SetOpen(true);
            TestTrue(TEXT("The same segment immediately passes once the bound rescue gate opens"),
                Encounter->CanTraverseCombatSegment(ArenaSide, FinalSide, CapsuleRadiusCm));
            Gate->SetOpen(false);
        }

        auto* Hero = World->SpawnActor<AGirlSaviorCharacter>(Arena->GetActorLocation(), FRotator::ZeroRotator);
        auto* Controller = World->SpawnActor<APlayerController>();
        Controller->SetAsLocalPlayerController();
        Controller->Possess(Hero);
        World->AddController(Controller);
        Hero->DispatchBeginPlay();
        Route->RescuePortal->DispatchBeginPlay();
        Route->EarlyExtraction->DispatchBeginPlay();
        Route->FinalExtraction->DispatchBeginPlay();
        auto* Receiver = Hero->GetDamageReceiver();
        FGirlSaviorVitals Vitals;
        Vitals.MaxHealth = 50.f;
        Receiver->InitializeVitals(Vitals, EGirlSaviorFaction::Hero);
        Receiver->OnDied.AddUObject(Encounter, &AGirlSaviorCombatEncounter::OnHeroDied);
        Encounter->Hero = Hero;
        Encounter->CampRunId = FGuid::NewGuid();
        Encounter->ExpeditionRoute = Route;
        Encounter->bSettlementRouteBound = true;
        Encounter->bInitializationAttempted = true;
        Encounter->bInitialized = true;
        Encounter->RunState = EGirlSaviorRunState::Active;
        Encounter->RefreshHeroRoom();
        if (!TestTrue(TEXT("The encounter resolves the fixture's possessed hero"), UGameplayStatics::GetPlayerPawn(Encounter, 0) == Hero))
        {
            return false;
        }

        const auto Resolve = [&](const AGirlSaviorCombatRoom& Room)
        {
            return Encounter->ResolveWaveProfileForRoom(Room);
        };
        const auto MoveHero = [&](const FVector& Location)
        {
            Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
            Hero->GetRootComponent()->UpdateOverlaps();
            Encounter->RefreshHeroRoom();
        };
        const double Now = World->GetTimeSeconds();
        const double LastCommitTime = Now - 20.0;
        Encounter->LastCommittedGroupTime = LastCommitTime;
        const auto StageReservation = [&](AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile)
        {
            auto& Group = Encounter->Reservation.Emplace();
            Group.Id = ++Encounter->LastGroupId;
            Group.Room = &Room;
            Group.Profile = &Profile;
            Group.EntranceId = Room.Entrances[0].EntranceId;
            Group.CreatedAt = Now;
            Group.DueAt = Now + 1.0;
            Group.Members = {{ERole::Pursuer, 0, FTransform::Identity}, {ERole::Pursuer, 1, FTransform::Identity}};
        };

        if (!bLethalAtThreshold)
        {
            TGuardValue<bool> DisableStart(Approach->bAllowsReinforcements, false);
            TGuardValue<TObjectPtr<UGirlSaviorWaveProfile>> RemoveProfile(Approach->Profile, nullptr);
            TGuardValue<TArray<FGirlSaviorWaveEntrance>> RemoveEntrances(Approach->Entrances, {});
            TestTrue(TEXT("The disabled room still has reciprocal pursuit links"),
                Encounter->IsRoomReachable(Arena, Approach) && Encounter->IsRoomReachable(Approach, Arena));

            FGirlSaviorWaveEntrance NeighborEntrance = Arena->Entrances[0];
            NeighborEntrance.Slots[0] = FTransform(Approach->GetActorLocation() - Arena->GetActorLocation());
            const auto WorldSlot = NeighborEntrance.Slots[0] * Arena->GetActorTransform();
            const AGirlSaviorCombatEncounter::FWaveMember NeighborMember{ERole::Pursuer, 0, WorldSlot};
            const TCHAR* Failure = TEXT("");
            double PathLength = 0.0;
            TestFalse(TEXT("A neighbor's entrance cannot place a spawn inside the disabled room"),
                Encounter->CheckSpawnSlot(*Arena, NeighborEntrance, NeighborMember, PathLength, &Failure));
            TestEqual(TEXT("The slot is rejected for its physical room"), FString(Failure), FString(TEXT("slot-room-disabled")));

            StageReservation(*Arena, *Arena->Profile);
            MoveHero(Approach->GetActorLocation());
            TestFalse(TEXT("The disabled room test is outside the actual ward"), Encounter->IsHeroProtected());
            TestEqual(TEXT("The disabled room remains tracked for passage"), Encounter->GetCurrentRoom(), Approach);
            TestNull(TEXT("The disabled room resolves no reinforcement profile"), Resolve(*Approach));
            Encounter->UpdateWaves(Now);
            TestEqual(TEXT("Entering the disabled room releases the group before its deadline"), Encounter->GetReservedEnemyCount(), 0);
            Encounter->UpdateWaves(Now + 1.0);
            TestEqual(TEXT("The canceled group never spawns in the disabled room"), Encounter->GetLivePopulation().Total, 0);
            TestEqual(TEXT("The disabled room leaves the last commit time intact"), Encounter->GetLastCommittedGroupTime(), LastCommitTime);

            TGuardValue<bool> EnableIntroduction(Arena->Profile->bHasIntroduction, true);
            MoveHero(Arena->GetActorLocation());
            const auto* NextRoomProfile = Resolve(*Arena);
            TestTrue(TEXT("Leaving the disabled room restores the next room's unserved Pursuer introduction"),
                NextRoomProfile && NextRoomProfile->bHasIntroduction && NextRoomProfile->IntroductionRole == ERole::Pursuer
                && !Encounter->ServedIntroductions.Contains(Arena->RoomId) && Encounter->WaveTimingAllows(*NextRoomProfile, Now));
            Encounter->NextWaveQuery = Now;
        }

        TestTrue(TEXT("Before activation the arena resolves its default"), Resolve(*Arena) == Arena->Profile.Get());
        StageReservation(*Arena, *Arena->Profile);
        if (!TestTrue(TEXT("Using the portal starts charging"), Route->TryInteract(*Hero, Error)))
        {
            AddError(Error.ToString());
            return false;
        }
        TestTrue(TEXT("Charging selects the arena override"), Resolve(*Arena) == ActiveProfile);
        TestTrue(TEXT("Charging leaves the approach on its default"), Resolve(*Approach) == Approach->Profile.Get());
        Encounter->UpdateWaves(Now);
        TestEqual(TEXT("A profile switch cancels before DueAt without leaving the room"), Encounter->GetReservedEnemyCount(), 0);
        TestEqual(TEXT("A canceled reservation does not reset the last commit time"), Encounter->GetLastCommittedGroupTime(), LastCommitTime);
        TestEqual(TEXT("A profile switch keeps the scheduler retry delay"), Encounter->NextWaveQuery, Now + 0.25);

        Route->AdvanceRescue(*Hero, 0.5f);
        if (!bLethalAtThreshold)
        {
            const auto* PursuerDefaults = Encounter->GetEnemyDefaults(ERole::Pursuer);
            for (const FVector Location : {FVector(100, 175, 0), FVector(250, -175, 0),
                FVector(450, 175, 0), FVector(750, -175, 0)})
            {
                auto* Enemy = World->SpawnActor<AGirlSaviorEnemyCharacter>(Location, FRotator::ZeroRotator);
                Enemy->Definition = PursuerDefaults->Definition;
                auto* NavigationRoom = Encounter->FindRoomAt(Location);
                TestTrue(TEXT("A live enemy registers in its physical room"),
                    Encounter->RegisterEnemy(*Enemy, NavigationRoom, NavigationRoom->RoomId, false, 1));
            }
            const auto Live = Encounter->GetLivePopulation();
            TestEqual(TEXT("The arena profile counts four live enemies across both rooms"), Live.Total, 4);
            TestEqual(TEXT("Target six can reserve two when four are alive"),
                GirlSaviorWavePolicy::GetBudget(*Encounter->WaveSettings, *ActiveProfile, Live.Total), 2);
            TestTrue(TEXT("A pending group checks the threshold against live places only"),
                GirlSaviorWavePolicy::CanAddGroup(*Encounter->WaveSettings, *ActiveProfile, Live, {ERole::Pursuer, ERole::Pursuer}));
        }
        StageReservation(*Arena, *ActiveProfile);
        TestEqual(TEXT("Occupied places include each reservation once"), Encounter->GetOccupiedRoleCount(ERole::Pursuer),
            bLethalAtThreshold ? 2 : 6);
        MoveHero(FVector(300, 0, 0));
        TestNull(TEXT("The threshold gap has no physical room"), Encounter->GetPhysicalHeroRoom());
        TestEqual(TEXT("The scheduler keeps the arena while crossing its threshold gap"), Encounter->GetCurrentRoom(), Arena);
        Encounter->UpdateWaves(Now);
        TestEqual(TEXT("A threshold gap does not cancel its tracked room's reservation"), Encounter->GetReservedEnemyCount(), 2);
        TestTrue(TEXT("The threshold still updates the last outside approach"),
            Encounter->LastOutsideApproach.IsSet() && Encounter->LastOutsideApproach.GetValue() == Hero->GetActorLocation());

        auto* Pauser = World->SpawnActor<APlayerState>();
        World->GetWorldSettings()->SetPauserPlayerState(Pauser);
        Encounter->UpdateWaves(Now + 2.0);
        TestEqual(TEXT("A paused world leaves a pending group untouched"), Encounter->GetReservedEnemyCount(), 2);
        World->GetWorldSettings()->SetPauserPlayerState(nullptr);

        MoveHero(Route->EarlyExtraction->GetActorLocation());
        Encounter->UpdateWaves(Now);
        TestEqual(TEXT("Entering the approach releases the arena reservation before DueAt"), Encounter->GetReservedEnemyCount(), 0);
        TestEqual(TEXT("A room switch keeps the registered survivors"), Encounter->GetLivePopulation().Total,
            bLethalAtThreshold ? 0 : 4);
        TestEqual(TEXT("A room switch preserves the last commit time"), Encounter->GetLastCommittedGroupTime(), LastCommitTime);
        Route->AdvanceRescue(*Hero, 1.f);
        TestEqual(TEXT("Retreat suspends charge accumulation"), Route->GetRescueChargeFraction(), 0.25f);
        TestTrue(TEXT("Retreat keeps the active arena override ready for return"), Resolve(*Arena) == ActiveProfile);

        StageReservation(*Approach, *Approach->Profile);
        MoveHero(Encounter->SafeArea->GetActorLocation());
        Encounter->UpdateWaves(Now);
        TestEqual(TEXT("The protected pocket releases a pending group"), Encounter->GetReservedEnemyCount(), 0);

        MoveHero(Arena->GetActorLocation());
        TestTrue(TEXT("Returning to the arena still selects its override"), Resolve(*Arena) == ActiveProfile);
        Route->AdvanceRescue(*Hero, 1.5f);
        TestTrue(TEXT("Full charge is awaiting verification"), Route->GetRescuePhase() == EGirlSaviorRescuePhase::AwaitingCommit);
        TestTrue(TEXT("Full charge retains the override until verified"), Resolve(*Arena) == ActiveProfile);
        TestFalse(TEXT("Full charge on its own leaves the gate closed"), Gate->IsOpen());
        TestFalse(TEXT("The threshold frame cannot write the evacuation"), Route->IsRescueCommitReady(*Hero));

        StageReservation(*Arena, *ActiveProfile);
        if (bLethalAtThreshold)
        {
            FGirlSaviorDamageSpec Hit;
            Hit.Physical = 100.f;
            Hit.SourceFaction = EGirlSaviorFaction::Enemy;
            Hit.SourceId = TEXT("Fixture.Enemy");
            Hit.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
            TestTrue(TEXT("Lethal damage lands on the threshold frame"), Receiver->ResolveDamage(Hit).bKilled);
            TestTrue(TEXT("The lethal threshold frame ends the run"), Encounter->GetRunState() == EGirlSaviorRunState::Defeated);
            TestFalse(TEXT("Lethal damage leaves the evacuation gate closed"), Gate->IsOpen());
            TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
            TestFalse(TEXT("The dead hero cannot reach the receipt write"), Route->IsRescueCommitReady(*Hero));
            TestEqual(TEXT("Defeat releases the pending group"), Encounter->GetReservedEnemyCount(), 0);
            Encounter->UpdateWaves(Now + 2.0);
            TestEqual(TEXT("No canceled group spawns after defeat"), Encounter->GetLivePopulation().Total, 0);
            return true;
        }
        {
            // Apply the verified result at the same route boundary used by the save subsystem.
            TGuardValue<uint64> NextFrame(GFrameCounter, GFrameCounter + 1);
            TestTrue(TEXT("A later frame can verify the rescue"), Route->IsRescueCommitReady(*Hero));
            Route->CompleteRescue();
        }
        TestTrue(TEXT("Verified completion opens the gate"), Gate->IsOpen());
        TestTrue(TEXT("Verified completion restores the arena default"), Resolve(*Arena) == Arena->Profile.Get());
        Encounter->UpdateWaves(Now);
        TestEqual(TEXT("Completion also releases the active profile's reservation before DueAt"), Encounter->GetReservedEnemyCount(), 0);

        StageReservation(*Arena, *Arena->Profile);
        TestFalse(TEXT("The transient fixture has no session to settle the exit"),
            Encounter->TryFinishExpedition(EGirlSaviorExpeditionEnding::EarlyExit, Error));
        TestTrue(TEXT("An unresolved settlement suspends combat"), Encounter->GetRunState() == EGirlSaviorRunState::ExtractionSavePending);
        TestEqual(TEXT("Pending extraction releases the reservation"), Encounter->GetReservedEnemyCount(), 0);
        Encounter->UpdateWaves(Now + 2.0);
        TestEqual(TEXT("No canceled group spawns when its deadline passes"), Encounter->GetLivePopulation().Total, 4);
        TestEqual(TEXT("Cancellation never changes the last actual group time"), Encounter->GetLastCommittedGroupTime(), LastCommitTime);
        return true;
    };
    ExerciseRoute(false);
    ExerciseRoute(true);
    return true;
}

#endif
