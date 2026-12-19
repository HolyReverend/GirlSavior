#include "Encounters/GirlSaviorCombatEncounter.h"

#include "Algo/Count.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorSafeArea.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorWaveSpatial.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorBurrowerVisualComponent.h"
#include "Enemies/GirlSaviorEnemyAIController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"
#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#if !UE_BUILD_SHIPPING
#include "Engine/GameInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#endif
#include "NavigationData.h"
#include "Navigation/PathFollowingComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorWaves, Log, All);

#if !UE_BUILD_SHIPPING
AGirlSaviorEnemyCharacter* AGirlSaviorCombatEncounter::SpawnPuzzlePressurePursuerForTest(const FVector& FloorLocation)
{
    const TCHAR* CommandLine = FCommandLine::Get();
    const auto* Campaign = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>() : nullptr;
    const auto* Route = GetBoundExpeditionRoute();
    auto* Room = GetPhysicalHeroRoom();
    const auto EnemyRole = EGirlSaviorEnemyRole::Pursuer;
    const auto Class = EnemyClasses.FindRef(EnemyRole);
    const auto* Defaults = GetEnemyDefaults(EnemyRole);
    const bool bRescueTest = Route && Route->MissionId == TEXT("Rescue.Liora")
        && FParse::Param(CommandLine, TEXT("GirlSaviorRescueLivePuzzlePressure"))
        && FParse::Param(CommandLine, TEXT("GirlSaviorRescueLiveAttacks"));
    if (!Campaign || !Campaign->UsesIsolatedCampaignStorage() || !bCampOrigin || !bRescueTest
        || RunState != EGirlSaviorRunState::Active || !Hero.IsValid() || IsHeroProtected()
        || !Route || (!Route->FixedPuzzle && !Route->FixedSidePuzzle)
        || !Room || Room->bAllowsReinforcements || !Class || !Defaults || !Defaults->Definition)
    {
        return nullptr;
    }

    constexpr double CapsuleFloorGapCm = 2.0;
    const FVector Center = FloorLocation + FVector(0.0, 0.0, Defaults->Definition->CapsuleHalfHeight + CapsuleFloorGapCm);
    const FTransform Placement((Hero->GetActorLocation() - Center).GetSafeNormal2D().Rotation(), Center);
    if (FindRoomAt(Center) != Room || !GirlSaviorWaveSpatial::IsSlotClear(*this, *Defaults, Placement))
    {
        return nullptr;
    }
    auto* Enemy = GetWorld()->SpawnActorDeferred<AGirlSaviorEnemyCharacter>(
        Class, Placement, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
    if (!Enemy)
    {
        return nullptr;
    }
    Enemy->Encounter = this;
    Enemy->FinishSpawning(Placement);
    if (!IsValid(Enemy) || RunState != EGirlSaviorRunState::Active || !RegisterEnemy(*Enemy, Room, Room->RoomId, false, 0))
    {
        if (IsValid(Enemy))
        {
            Enemy->Destroy();
        }
        return nullptr;
    }
    ActivateRegisteredEnemy(*Enemy);
    return Enemy;
}
#endif

namespace
{
constexpr double QueryInterval = 0.25;
constexpr float PathSampleSpacing = 100.f;
constexpr int32 PathFailuresBeforeRetirement = 2;
using ERole = EGirlSaviorEnemyRole;
using EWaveVisibility = GirlSaviorWaveSpatial::EVisibility;

// Short, staggered stone steps at the actual entrants, independent of the caster after release.
void PlayEntranceSteps(AGirlSaviorEnemyCharacter& Enemy, int32 Order)
{
    for (int32 Step = 0; Step < 3; ++Step)
    {
        FTimerHandle Handle;
        Enemy.GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(&Enemy, [&Enemy, Step]()
        {
            if (!Enemy.GetDamageReceiver()->IsAlive() || Enemy.GetVelocity().Size2D() < 30.)
            {
                return;
            }
            auto* Stone = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SW_ImpactStone.SW_ImpactStone"));
            auto* Spatial = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Audio/Combat/ATT_CombatCue.ATT_CombatCue"));
            if (Stone && Spatial)
            {
                UGameplayStatics::PlaySoundAtLocation(&Enemy, Stone, Enemy.GetActorLocation(), .44f,
                    Step == 1 ? .86f : .76f, 0.f, Spatial);
            }
        }), .16f + .12f * Order + .32f * Step, false);
    }
}

bool ContainsOrderedRoles(TConstArrayView<ERole> Recipe, TConstArrayView<ERole> Roles)
{
    if (Roles.IsEmpty())
    {
        return false;
    }
    int32 Index = 0;
    for (ERole Role : Recipe)
    {
        if (Role == Roles[Index] && ++Index == Roles.Num())
        {
            return true;
        }
    }
    return false;
}

// Prefer the path the enemy is already following over a fresh shortest-path estimate.
bool GetRemainingApproach(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorEnemyCharacter& Enemy,
    TArray<FVector>& OutPath)
{
    const auto* Controller = Enemy.GetController();
    const auto* Following = Controller ? Controller->FindComponentByClass<UPathFollowingComponent>() : nullptr;
    if (!Following || Following->GetStatus() != EPathFollowingStatus::Moving)
    {
        return false;
    }
    const auto Path = Following->GetPath();
    if (!Path.IsValid() || !Path->IsValid() || Path->IsPartial())
    {
        return false;
    }
    const auto& Points = Path->GetPathPoints();
    const int32 StartIndex = static_cast<int32>(Following->GetNextPathIndex());
    if (!Points.IsValidIndex(StartIndex))
    {
        return false;
    }
    const auto* Capsule = Enemy.GetCapsuleComponent();
    const FVector Offset(0, 0, Capsule->GetScaledCapsuleHalfHeight());
    OutPath.Reset();
    OutPath.Add(Enemy.GetActorLocation());
    for (int32 Index = StartIndex; Index < Points.Num(); ++Index)
    {
        const FVector Next = Points[Index].Location + Offset;
        if (!Encounter.CanTraverseCombatSegment(OutPath.Last(), Next, Capsule->GetScaledCapsuleRadius()))
        {
            OutPath.Reset();
            return false;
        }
        OutPath.Add(Next);
    }
    return true;
}
}

const AGirlSaviorEnemyCharacter* AGirlSaviorCombatEncounter::GetEnemyDefaults(ERole EnemyRole) const
{
    const auto* Class = EnemyClasses.Find(EnemyRole);
    return Class && *Class && !(*Class)->HasAnyClassFlags(CLASS_Abstract) ? Class->GetDefaultObject() : nullptr;
}

bool AGirlSaviorCombatEncounter::ApplyLaunchWavePolicy(const FGirlSaviorExpeditionLaunch& Launch)
{
    const bool bUseFiniteWeaponPolicy = Launch.IsGeneratedLayout() && IsValid(Launch.AssemblyCatalog)
        && Launch.AssemblyCatalog->bUseFiniteEncounters;
    if (!Launch.TypeSnapshot.IsSet()
        || (Launch.MissionSpec.Mode == EGirlSaviorExpeditionMode::WeaponSearch && !bUseFiniteWeaponPolicy)
        || (!bWavesEnabled && !Launch.IsGeneratedLayout()))
    {
        return true;
    }

    const auto& Tuning = Launch.TypeSnapshot.Tuning;
    if (!IsValid(WaveSettings) || !WaveSettings->IsConfigurationValid()
        || Tuning.MinimumGroupSize > WaveSettings->MaxGroupSize)
    {
        UE_LOG(LogGirlSaviorWaves, Error, TEXT("Expedition %s cannot apply its type wave policy to the map settings."),
            *Launch.MissionId.ToString());
        return false;
    }
    if (WaveSettings->MinimumGroupGap != static_cast<float>(Tuning.MinimumGroupGapSeconds))
    {
        auto* EffectiveSettings = DuplicateObject<UGirlSaviorWaveSettings>(WaveSettings.Get(), this);
        EffectiveSettings->MinimumGroupGap = static_cast<float>(Tuning.MinimumGroupGapSeconds);
        if (!EffectiveSettings->IsConfigurationValid())
        {
            return false;
        }
        WaveSettings = EffectiveSettings;
    }
    RunWaveTuning = Tuning;
    return true;
}

bool AGirlSaviorCombatEncounter::AllowsWaveRecipe(TConstArrayView<EGirlSaviorEnemyRole> Roles) const
{
    return !RunWaveTuning.IsSet() || RunWaveTuning->AllowsWaveRecipe(Roles);
}

bool AGirlSaviorCombatEncounter::IsWaveProfileCompatible(const UGirlSaviorWaveProfile& Profile,
    const AGirlSaviorCombatRoom* Room) const
{
    if (Room && Room->Profile == &Profile && !Room->FiniteEncounterRoles.IsEmpty())
    {
        return Profile.Recipes.ContainsByPredicate([Room](const auto& Recipe)
            { return Recipe.Roles == Room->FiniteEncounterRoles; })
            && AllowsWaveRecipe(Room->FiniteEncounterRoles)
            && GirlSaviorWavePolicy::IsFiniteRecipeSupported(*WaveSettings, Room->FiniteEncounterRoles,
                Room->bAllowsFinitePursuerPair);
    }
    if (!RunWaveTuning.IsSet())
    {
        return true;
    }

    const int32 EmptyRoomBudget = Room ? GetWaveGroupBudget(*Room, Profile, 0)
        : FMath::Min(GirlSaviorWavePolicy::GetBudget(*WaveSettings, Profile, 0), RunWaveTuning->MaximumGroupSize);
    return (!Profile.bHasIntroduction || AllowsWaveRecipe(MakeArrayView(&Profile.IntroductionRole, 1)))
        && Profile.Recipes.ContainsByPredicate([this, EmptyRoomBudget](const FGirlSaviorWaveRecipe& Recipe)
        {
            return AllowsWaveRecipe(Recipe.Roles)
                && MeetsWaveGroupMinimum(GirlSaviorWavePolicy::SelectRepeatRoles(*WaveSettings, Recipe.Roles, EmptyRoomBudget, {}).Num(),
                    EmptyRoomBudget, RunWaveTuning->MinimumGroupSize, false);
        });
}

int32 AGirlSaviorCombatEncounter::GetWaveGroupBudget(const AGirlSaviorCombatRoom& Room,
    const UGirlSaviorWaveProfile& Profile, int32 Occupied) const
{
    int32 Budget = GirlSaviorWavePolicy::GetBudget(*WaveSettings, Profile, Occupied);
    if (RunWaveTuning.IsSet())
    {
        Budget = FMath::Min(Budget, RunWaveTuning->MaximumGroupSize);
    }
    if (&Profile == Room.Profile && Room.GeneratedMaximumGroupSize > 0)
    {
        Budget = FMath::Min(Budget, Room.GeneratedMaximumGroupSize);
    }
    return Budget;
}

bool AGirlSaviorCombatEncounter::MeetsWaveGroupMinimum(int32 GroupSize, int32 AvailablePlaces,
    int32 MinimumGroupSize, bool bIntroduction)
{
    return GroupSize > 0 && (bIntroduction || GroupSize >= FMath::Min(MinimumGroupSize, AvailablePlaces));
}

double AGirlSaviorCombatEncounter::GetWavePollIntervalSeconds() const
{
    return RunWaveTuning.IsSet() ? RunWaveTuning->WavePollIntervalSeconds : QueryInterval;
}

// The ordered room list also supplies a deterministic tie break for exact boundary contacts.
bool AGirlSaviorCombatEncounter::ValidateWaveRoute() const
{
    if (!IsValid(WaveSettings) || !WaveSettings->IsConfigurationValid() || Rooms.IsEmpty())
    {
        UE_LOG(LogGirlSaviorWaves, Error, TEXT("Wave route requires valid shared settings and an ordered room list."));
        return false;
    }
    if (RunWaveTuning.IsSet() && IsValid(ExpeditionRoute) && IsValid(ExpeditionRoute->ActiveRescueWaveProfile)
        && !IsWaveProfileCompatible(*ExpeditionRoute->ActiveRescueWaveProfile))
    {
        UE_LOG(LogGirlSaviorWaves, Error, TEXT("The active rescue wave does not satisfy the expedition type policy."));
        return false;
    }
    for (const auto EnemyRole : {ERole::Pursuer, ERole::Shooter, ERole::Charger, ERole::Shieldbearer, ERole::Burrower})
    {
        if (EnemyRole == ERole::Shieldbearer || EnemyRole == ERole::Burrower)
        {
            const auto UsesRole = [EnemyRole](const UGirlSaviorWaveProfile* Profile)
            {
                return IsValid(Profile) && ((Profile->bHasIntroduction && Profile->IntroductionRole == EnemyRole)
                    || Profile->Recipes.ContainsByPredicate([EnemyRole](const auto& Recipe)
                        { return Recipe.Roles.Contains(EnemyRole); }));
            };
            if (!(IsValid(ExpeditionRoute) && UsesRole(ExpeditionRoute->ActiveRescueWaveProfile))
                && !Rooms.ContainsByPredicate([&](const AGirlSaviorCombatRoom* Room)
                    { return IsValid(Room) && UsesRole(Room->Profile); }))
            {
                continue;
            }
        }
        const auto* Defaults = GetEnemyDefaults(EnemyRole);
        if (!Defaults || !Defaults->Definition || Defaults->Definition->Role != EnemyRole || !Defaults->Definition->IsValidForSpawn())
        {
            UE_LOG(LogGirlSaviorWaves, Error, TEXT("Missing or invalid wave class for role %d."), int32(EnemyRole));
            return false;
        }
    }
    TSet<FName> RoomIds;
    for (const AGirlSaviorCombatRoom* Room : Rooms)
    {
        if (!IsValid(Room) || Room->GetWorld() != GetWorld() || Room->RoomId.IsNone() || RoomIds.Contains(Room->RoomId)
            || !Room->Volume || Room->Volume->GetScaledBoxExtent().GetMin() <= 0.0)
        {
            UE_LOG(LogGirlSaviorWaves, Error, TEXT("Invalid/duplicate wave room %s."), *GetNameSafe(Room));
            return false;
        }
        const bool bFinite = !Room->FiniteEncounterRoles.IsEmpty();
        if (Room->bAllowsReinforcements
            && (!IsValid(Room->Profile) || !Room->Profile->IsConfigurationValid(bFinite ? nullptr : WaveSettings.Get())
                || !IsWaveProfileCompatible(*Room->Profile, Room) || Room->Entrances.IsEmpty()))
        {
            UE_LOG(LogGirlSaviorWaves, Error, TEXT("Invalid/duplicate wave room %s."), *GetNameSafe(Room));
            return false;
        }
        if (!Room->bAllowsReinforcements && (Room->Profile || !Room->Entrances.IsEmpty() || !Room->FiniteEncounterRoles.IsEmpty()))
        {
            UE_LOG(LogGirlSaviorWaves, Error,
                TEXT("Room with reinforcements disabled must omit its profile and entrances: %s."), *Room->RoomId.ToString());
            return false;
        }
        RoomIds.Add(Room->RoomId);
        TSet<FName> EntranceIds;
        for (const auto& Entrance : Room->Entrances)
        {
            if (Entrance.EntranceId.IsNone() || EntranceIds.Contains(Entrance.EntranceId)
                || Entrance.ApproachDirection.ContainsNaN() || Entrance.ApproachDirection.IsNearlyZero()
                || Entrance.Slots.Num() < (bFinite ? 1 : WaveSettings->MaxGroupSize))
            {
                UE_LOG(LogGirlSaviorWaves, Error, TEXT("Invalid entrance %s in %s."),
                    *Entrance.EntranceId.ToString(), *Room->RoomId.ToString());
                return false;
            }
            EntranceIds.Add(Entrance.EntranceId);
            for (const FTransform& Slot : Entrance.Slots)
            {
                const FTransform WorldSlot = Slot * Room->GetActorTransform();
                if (WorldSlot.ContainsNaN() || !WorldSlot.GetScale3D().Equals(FVector::OneVector)
                    || IsPointInSafeArea(WorldSlot.GetLocation()))
                {
                    UE_LOG(LogGirlSaviorWaves, Error, TEXT("Invalid slot in %s/%s."),
                        *Room->RoomId.ToString(), *Entrance.EntranceId.ToString());
                    return false;
                }
            }
        }
        TSet<AGirlSaviorCombatRoom*> LinkedRooms;
        for (const auto& Link : Room->Neighbors)
        {
            if (!IsValid(Link.Room) || Link.Room == Room || !Rooms.Contains(Link.Room.Get()) || LinkedRooms.Contains(Link.Room.Get())
                || (Link.Door && (!IsValid(Link.Door) || Link.Door->GetWorld() != GetWorld())))
            {
                UE_LOG(LogGirlSaviorWaves, Error, TEXT("Invalid topology link in %s."), *Room->RoomId.ToString());
                return false;
            }
            LinkedRooms.Add(Link.Room.Get());
        }
    }
    return true;
}

bool AGirlSaviorCombatEncounter::RegisterEnemy(AGirlSaviorEnemyCharacter& Enemy, AGirlSaviorCombatRoom* Room,
    FName LootRoomId, bool bFixture, int64 GroupId, int32 GroupMemberIndex, bool bStageFiniteWave)
{
    if (LiveEnemies.Contains(&Enemy) || !IsValid(Enemy.Definition)
        || (!bFixture && IsArenaElite(Enemy.Definition->Role))
        || (!bCheckpointCombatHeld && (bFixture ? RunState != EGirlSaviorRunState::Waiting : RunState != EGirlSaviorRunState::Active)))
    {
        return false;
    }
    if (ExpeditionLoot->HasActiveRun() && !ExpeditionLoot->HasRoom(LootRoomId)
        && (!bFixture || Room || bSettlementRouteBound || !LootRoomId.IsNone()))
    {
        UE_LOG(LogGirlSaviorWaves, Error, TEXT("Cannot register %s with unknown loot room %s."),
            *Enemy.GetName(), *LootRoomId.ToString());
        return false;
    }
    const auto EnemyRole = Enemy.Definition->Role;
    if (bWavesEnabled && !bCheckpointCombatHeld && !(bFixture && Enemy.ActorHasTag(TEXT("Runtime.SideGuardian"))))
    {
        const auto Live = GetLivePopulation();
        if (Live.Total >= WaveSettings->GlobalCap || Live.Get(EnemyRole) >= WaveSettings->GetRoleCap(EnemyRole))
        {
            return false;
        }
    }
    if (bCheckpointCombatHeld)
    {
        Enemy.SetActorEnableCollision(false);
    }
    if (!Enemy.InitializeForEncounter(*this) || !IsValid(&Enemy) || !Enemy.GetDamageReceiver()->IsAlive()
        || (!bFixture && !bCheckpointCombatHeld && RunState != EGirlSaviorRunState::Active))
    {
        return false;
    }
    if (!bStageFiniteWave)
    {
        BindAdmission(*Enemy.GetDamageReceiver());
    }
    FEnemyRecord& Record = LiveEnemies.Add(&Enemy);
    Record.RegistrationOrder = NextEnemyRegistrationOrder++;
    Record.Role = EnemyRole;
    Record.Room = Room;
    Record.LootRoomId = LootRoomId;
    Record.bFixture = bFixture;
    const auto* Route = GetBoundExpeditionRoute();
    Record.bRetain = bFixture && (IsArenaElite(EnemyRole)
        || Enemy.ActorHasTag(TEXT("CombatRetainFixture")) || (Route && Route->IsRequiredEnemy(Enemy)));
    Record.GroupId = GroupId;
    Record.GroupMemberIndex = GroupMemberIndex;
    if (bFixture && !LootRoomId.IsNone())
    {
        const FName* Tag = Enemy.Tags.FindByPredicate([](FName Id)
            { return Id.ToString().StartsWith(TEXT("CheckpointEnemy.")); });
        Record.AuthoredSourceId = Tag ? *Tag
            : FName(*FString::Printf(TEXT("CheckpointEnemy.%s.%s"), *LootRoomId.ToString(), *Enemy.GetName()));
    }
    return true;
}

// Presenters only get a removal for a registration they were given.
void AGirlSaviorCombatEncounter::ActivateRegisteredEnemy(AGirlSaviorEnemyCharacter& Enemy)
{
    FEnemyRecord* Record = LiveEnemies.Find(&Enemy);
    if (Record && !Record->bPublished)
    {
        Enemy.ActivateForEncounter();
        Record->bPublished = true;
        OnEnemyRegistered.Broadcast(&Enemy);
    }
}

FGirlSaviorWavePopulation AGirlSaviorCombatEncounter::GetLivePopulation() const
{
    FGirlSaviorWavePopulation Population;
    for (const auto& Entry : LiveEnemies)
    {
        if (Entry.Key.IsValid() && Entry.Key->GetDamageReceiver()->IsAlive())
        {
            if (!Entry.Key->ActorHasTag(TEXT("Runtime.SideGuardian"))
                || (Entry.Key->IsRiftWeaver() && Hero.IsValid() && Entry.Key->IsInFixtureRoom(Hero->GetActorLocation())))
            {
                Population.Add(Entry.Value.Role);
            }
        }
    }
    return Population;
}

int32 AGirlSaviorCombatEncounter::GetOccupiedRoleCount(ERole EnemyRole) const
{
    int32 Count = GetLivePopulation().Get(EnemyRole);
    if (Reservation.IsSet())
    {
        for (const auto& Member : Reservation->Members)
        {
            Count += Member.Role == EnemyRole;
        }
    }
    return Count;
}

AGirlSaviorCombatRoom* AGirlSaviorCombatEncounter::FindRoomAt(const FVector& Location) const
{
    for (AGirlSaviorCombatRoom* Room : Rooms)
    {
        if (IsValid(Room) && Room->ContainsPoint(Location))
        {
            return Room;
        }
    }
    return nullptr;
}

bool AGirlSaviorCombatEncounter::IsRoomReachable(const AGirlSaviorCombatRoom* From, const AGirlSaviorCombatRoom* To) const
{
    return IsValid(From) && IsValid(To) && (From == To || From->HasOpenLinkTo(*To));
}

bool AGirlSaviorCombatEncounter::CanTraverseCombatSegment(const FVector& Start, const FVector& End, float Radius) const
{
    return GirlSaviorWaveSpatial::IsSegmentOpen(*this, RouteDoors, Start, End, Radius);
}

bool AGirlSaviorCombatEncounter::CanTraverseCampfireEgressSegment(const FVector& Start, const FVector& End, float Radius,
    float HalfHeight, const AGirlSaviorSafeArea& ExitBoundary) const
{
    return GetActiveCampfireBoundary() == &ExitBoundary
        && ExitBoundary.IntersectsCapsuleAt(Start, Radius, HalfHeight)
        && GirlSaviorWaveSpatial::IsSegmentOpen(*this, RouteDoors, Start, End, Radius, HalfHeight, &ExitBoundary);
}

void AGirlSaviorCombatEncounter::RefreshHeroRoom()
{
    if (bSettlementRouteBound && !bWavesEnabled)
    {
        CurrentRoom = IsHeroProtected() ? nullptr : FindRoomAt(Hero->GetActorLocation());
        return;
    }
    if (!bWavesEnabled || IsHeroProtected())
    {
        return;
    }
    const FVector Location = Hero->GetActorLocation();
    if (auto* Room = FindRoomAt(Location); Room && Room != CurrentRoom.Get())
    {
        CurrentRoom = Room;
        UE_LOG(LogGirlSaviorWaves, Display, TEXT("t=%.3f entered room=%s profile=%s."),
            GetWorld()->GetTimeSeconds(), *Room->RoomId.ToString(), *GetNameSafe(ResolveWaveProfileForRoom(*Room)));
    }
    LastOutsideApproach = Location;
}

const UGirlSaviorWaveProfile* AGirlSaviorCombatEncounter::ResolveWaveProfileForRoom(const AGirlSaviorCombatRoom& Room) const
{
    if (!Room.bAllowsReinforcements)
    {
        return nullptr;
    }
    if (const auto* Route = GetBoundExpeditionRoute())
    {
        if (const auto* ActiveProfile = Route->GetActiveRescueWaveProfile(Room))
        {
            return ActiveProfile;
        }
    }
    return IsValid(Room.Profile) ? Room.Profile.Get() : nullptr;
}

bool AGirlSaviorCombatEncounter::IsRitualVisible(const FVector& Center, float HalfHeight) const
{
    FVector2D Pixel;
    if (!ProjectIntoView(Center, Pixel, true))
    {
        return false;
    }
    const FVector Floor = Center - FVector(0, 0, HalfHeight - 4);
    for (int32 Index = 0; Index < 8; ++Index)
    {
        if (!ProjectIntoView(Floor + FVector(105, 0, 0).RotateAngleAxis(45. * Index, FVector::UpVector), Pixel, true))
        {
            return false;
        }
    }
    return true;
}

bool AGirlSaviorCombatEncounter::IsBurrowSiteClear(const AGirlSaviorCombatRoom& Room,
    const FTransform& Placement, bool bCheckPath) const
{
    const auto* Defaults = GetEnemyDefaults(ERole::Burrower);
    const FVector Center = Placement.GetLocation();
    if (!Defaults || !Defaults->Definition || !Hero.IsValid() || GetPhysicalHeroRoom() != &Room
        || FindRoomAt(Center) != &Room || !GirlSaviorWaveSpatial::IsSlotClear(*this, *Defaults, Placement))
    {
        return false;
    }
    // Check the actual crack at floor level, independent of the larger Summoner disk.
    const FVector Floor = Center - FVector(0, 0, Defaults->Definition->CapsuleHalfHeight - 2.);
    FVector2D Pixel = FVector2D::ZeroVector;
    for (int32 Index = 0; Index <= 8; ++Index)
    {
        const FVector Sample = Index == 8 ? Floor : Floor + FVector(80, 0, 0).RotateAngleAxis(45. * Index, FVector::UpVector);
        if (!ProjectIntoView(Sample, Pixel, true))
        {
            if (IsBurrowPending())
            {
                UE_LOG(LogGirlSaviorWaves, Display, TEXT("Burrow floor out of view at %s pixel %s"),
                    *Sample.ToString(), *Pixel.ToString());
            }
            return false;
        }
    }
    const double Clearance = Defaults->Definition->CapsuleRadius + Hero->GetCapsuleComponent()->GetScaledCapsuleRadius();
    if (FVector::DistSquared2D(Center, Hero->GetActorLocation()) <= FMath::Square(Clearance))
    {
        return false;
    }
    if (!bCheckPath)
    {
        return true;
    }
    TArray<FVector> Path;
    double Length = 0;
    return GirlSaviorWaveSpatial::FindApproachPath(*this, RouteDoors, *Defaults, Center,
        Hero->GetActorLocation(), WaveSettings->NavProjectionTolerance, Path, Length);
}

bool AGirlSaviorCombatEncounter::TryReserveBurrow(double Now, AGirlSaviorCombatRoom& Room,
    const UGirlSaviorWaveProfile& Profile)
{
    const auto* Defaults = GetEnemyDefaults(ERole::Burrower);
    if (!Defaults || !Defaults->Definition || !Hero.IsValid())
    {
        return false;
    }
    const FVector Feet = Hero->GetActorLocation() - FVector(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    for (double Distance : {300., 225., 375.})
    {
        for (int32 Index = 0; Index < 8; ++Index)
        {
            // Start across the view, away from foreground occluders and the lower screen edge.
            const FVector AcrossView = FVector::CrossProduct((Feet - ViewOrigin).GetSafeNormal2D(), FVector::UpVector);
            const FVector Offset = AcrossView.RotateAngleAxis(45. * Index, FVector::UpVector) * Distance;
            const FVector Point = Feet + Offset;
            FHitResult Hit;
            if (!GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 25), Point - FVector(0, 0, 25), ECC_Pawn)
                || Hit.ImpactNormal.Z < .98)
            {
                continue;
            }
            const FVector Center = Hit.ImpactPoint + FVector(0, 0, Defaults->Definition->CapsuleHalfHeight + 2.);
            const FTransform Placement((-Offset).Rotation(), Center);
            if (!IsBurrowSiteClear(Room, Placement, true))
            {
                continue;
            }
            // Keep a visible walkable shoulder beside the crack. Walking there must not cancel the cue.
            const FVector Side = Placement.GetUnitAxis(EAxis::Y) * 145.;
            const auto CanPass = [&](const FVector& End)
            {
                FVector2D Pixel;
                return FindRoomAt(End) == &Room && ProjectIntoView(End - Center + Hit.ImpactPoint + FVector(0, 0, 5), Pixel, true)
                    && GirlSaviorWaveSpatial::IsSlotClear(*this, *Defaults, FTransform(End))
                    && CanTraverseCombatSegment(Center, End, Defaults->Definition->CapsuleRadius)
                    && !GetWorld()->SweepTestByChannel(Center, End, FQuat::Identity, ECC_Pawn,
                        FCollisionShape::MakeCapsule(Defaults->Definition->CapsuleRadius, Defaults->Definition->CapsuleHalfHeight));
            };
            if (!CanPass(Center + Side) && !CanPass(Center - Side))
            {
                continue;
            }
            auto* Mark = GetWorld()->SpawnActor<AGirlSaviorBurrowerMark>(Hit.ImpactPoint, FRotator::ZeroRotator);
            if (!IsValid(Mark)) { return false; }
            auto& Group = Reservation.Emplace();
            Group.Id = ++LastGroupId;
            Group.Room = &Room;
            Group.Profile = &Profile;
            Group.BurrowFloor = Hit.ImpactPoint;
            Group.BurrowMark = Mark;
            Group.Members.Add(FWaveMember{ERole::Burrower, INDEX_NONE, Placement});
            Group.CreatedAt = Now;
            Group.DueAt = Now + 1.;
            LogGroup(Group, TEXT("reserve"), TEXT("burrow"));
            return true;
        }
    }
    return false;
}

void AGirlSaviorCombatEncounter::UpdateWaves(double Now)
{
    if (RunState != EGirlSaviorRunState::Active || GetWorld()->IsPaused() || bCommittingFiniteWave)
    {
        return;
    }
    if (IsHeroProtected())
    {
        CancelReservation(TEXT("protected-hero"));
    }
    RecordVisibleArrivals(Now);
    const bool bQueryDue = Now >= NextWaveQuery;
    if (bQueryDue)
    {
        NextWaveQuery = Now + GetWavePollIntervalSeconds();
        UpdateEnemyRoomsAndRetire();
    }
    if (RunState != EGirlSaviorRunState::Active || IsHeroProtected())
    {
        return;
    }
    if (const auto* Route = GetBoundExpeditionRoute())
    {
        if (Route->RuntimeRollingBoulder.IsValid() && DangerousAttackHolder.Get() == Route->RuntimeRollingBoulder.Get())
        {
            return;
        }
    }
    auto* Room = CurrentRoom.Get();
    const auto* Profile = Room ? ResolveWaveProfileForRoom(*Room) : nullptr;
    if (Reservation.IsSet())
    {
        if (!Profile || Room != Reservation->Room.Get() || Profile != Reservation->Profile.Get())
        {
            CancelReservation(TEXT("room-or-profile-changed"));
        }
        else if (IsBurrowPending() && (!Reservation->BurrowMark.IsValid() || !Profile->AllowsBurrow()
            || !IsBurrowSiteClear(*Room, Reservation->Members[0].Transform, false)))
        {
            CancelReservation(TEXT("burrow-site-lost"));
        }
        else if (Reservation->RitualCenter && (!Profile->bAllowSummonRitual || !Reservation->Summoner.IsValid()
            || !CanEnemyEngage(*Reservation->Summoner) || GetPhysicalHeroRoom() != Room
            || !Reservation->Summoner->GetActorLocation().Equals(*Reservation->RitualCenter, 5.)
            || !IsRitualVisible(*Reservation->RitualCenter, Reservation->Summoner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())))
        {
            CancelReservation(TEXT("ritual-interrupted"));
        }
        else if (Now >= Reservation->DueAt)
        {
            RevalidateAndCommit(Now);
        }
        return;
    }
    if (bQueryDue && bViewValid && Profile)
    {
        TryReserveGroup(Now, *Room, *Profile);
    }
}

// A visible body always stays live. A nearby offscreen body gets another path check before retirement.
void AGirlSaviorCombatEncounter::UpdateEnemyRoomsAndRetire()
{
    const auto* Ward = GetActiveCampfireBoundary();
    const bool bHeroUsingCampfire = Ward && Hero.IsValid() && Ward->IntersectsCapsule(*Hero.Get());
    const auto* Route = GetBoundExpeditionRoute();
    const auto* Floor = Route ? Route->RuntimeFloor.Get() : nullptr;
    const bool bChangingSupport = Floor && LastOutsideApproach.IsSet()
        && Floor->IsPursuitTargetOnUnstableFloor(*LastOutsideApproach);
    TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> Retirements;
    for (auto It = LiveEnemies.CreateIterator(); It; ++It)
    {
        AGirlSaviorEnemyCharacter* Enemy = It.Key().Get();
        if (!Enemy)
        {
            It.RemoveCurrent();
            continue;
        }
        FEnemyRecord& Record = It.Value();
        const FVector Center = Enemy->GetActorLocation();
        if (auto* Room = FindRoomAt(Center))
        {
            Record.Room = Room;
        }
        const auto* AI = Cast<AGirlSaviorEnemyAIController>(Enemy->GetController());
        if (!bViewValid || Record.bRetain || !LastOutsideApproach.IsSet()
            || (Ward && (bHeroUsingCampfire || Ward->IntersectsCapsule(*Enemy) || (AI && AI->IsFollowingCampfireEgress())))
            || GirlSaviorWaveSpatial::EnemyVisibility(View, *Enemy) != EWaveVisibility::Outside)
        {
            Record.ConsecutivePathFailures = 0;
            continue;
        }
        const auto* Room = Record.Room.Get();
        const auto* HeroRoom = CurrentRoom.Get();
        const bool bNearby = Room && HeroRoom && (Room == HeroRoom || Room->IsAdjacentTo(*HeroRoom));
        if (!bNearby)
        {
            Retirements.Add(Enemy);
            continue;
        }
        // A warning deliberately excludes the target polygon. A failed projection here
        // says nothing about whether this nearby enemy can pursue after the hero exits.
        if (bChangingSupport && IsRoomReachable(Room, HeroRoom))
        {
            Record.ConsecutivePathFailures = 0;
            continue;
        }
        TArray<FVector> Path;
        double Length = 0.0;
        const bool bReachable = IsRoomReachable(Room, HeroRoom)
            && (GirlSaviorWaveSpatial::FindApproachPath(*this, RouteDoors, *Enemy, Center, *LastOutsideApproach,
                    WaveSettings->NavProjectionTolerance, Path, Length)
                || (Ward && GirlSaviorWaveSpatial::FindApproachPath(*this, RouteDoors, *Enemy, Center, *LastOutsideApproach,
                    WaveSettings->NavProjectionTolerance, Path, Length, Ward)));
        Record.ConsecutivePathFailures = bReachable ? 0 : Record.ConsecutivePathFailures + 1;
        if (Record.ConsecutivePathFailures >= PathFailuresBeforeRetirement)
        {
            Retirements.Add(Enemy);
        }
    }
    // Stopping an attack publishes a cue end, so do it with no registry iterators outstanding.
    for (const auto& Entry : Retirements)
    {
        if (AGirlSaviorEnemyCharacter* Enemy = Entry.Get())
        {
            UE_LOG(LogGirlSaviorWaves, Display, TEXT("t=%.3f retired %s without a kill."),
                GetWorld()->GetTimeSeconds(), *Enemy->GetName());
            Enemy->StopForEncounter();
            Enemy->SetActorEnableCollision(false);
            if (const auto* Record = LiveEnemies.Find(Enemy); Record && !Record->AuthoredSourceId.IsNone())
            {
                DefeatedCheckpointSources.Add(Record->AuthoredSourceId, Record->LootRoomId);
            }
            ++RetiredWaveMembers;
            UnregisterEnemy(Enemy);
            Enemy->Destroy();
        }
    }
}

void AGirlSaviorCombatEncounter::RecordVisibleArrivals(double Now)
{
    if (!bViewValid)
    {
        return;
    }
    for (auto& Entry : LiveEnemies)
    {
        if (Entry.Key.IsValid() && Entry.Value.GroupId != 0 && !Entry.Value.bReportedVisible
            && GirlSaviorWaveSpatial::EnemyVisibility(View, *Entry.Key.Get()) == EWaveVisibility::Visible)
        {
            Entry.Value.bReportedVisible = true;
            UE_LOG(LogGirlSaviorWaves, Display, TEXT("t=%.3f first-visible group=%lld enemy=%s room=%s."),
                Now, Entry.Value.GroupId, *Entry.Key->GetName(), *GetNameSafe(CurrentRoom.Get()));
        }
    }
}

bool AGirlSaviorCombatEncounter::CanAccelerateWave() const
{
    if (!bViewValid || !LastOutsideApproach.IsSet())
    {
        return false;
    }
    for (const auto& Entry : LiveEnemies)
    {
        const auto* Enemy = Entry.Key.Get();
        if (!Enemy || !Enemy->GetDamageReceiver()->IsAlive())
        {
            continue;
        }
        if (GirlSaviorWaveSpatial::EnemyVisibility(View, *Enemy) != EWaveVisibility::Outside)
        {
            return false;
        }
        const auto* Room = FindRoomAt(Enemy->GetActorLocation());
        if (!IsRoomReachable(Room ? Room : Entry.Value.Room.Get(), CurrentRoom.Get()))
        {
            // A closed edge or a distant room cannot contribute an imminent approach.
            continue;
        }
        TArray<FVector> Path;
        double Length = 0.0;
        if (!GetRemainingApproach(*this, *Enemy, Path) && !GirlSaviorWaveSpatial::FindApproachPath(
            *this, RouteDoors, *Enemy, Enemy->GetActorLocation(), *LastOutsideApproach,
            WaveSettings->NavProjectionTolerance, Path, Length))
        {
            return false;
        }
        const FBox Bounds = GirlSaviorWaveSpatial::EnemyBounds(*Enemy);
        const auto ETA = GirlSaviorWaveSpatial::FirstVisibleETA(View, Bounds, Path, Enemy->Definition->WalkSpeed, PathSampleSpacing);
        if (!ETA.IsSet() || ETA.GetValue() <= WaveSettings->ImminentApproachTime)
        {
            return false;
        }
    }
    return true;
}

bool AGirlSaviorCombatEncounter::WaveTimingAllows(const UGirlSaviorWaveProfile& Profile, double Now) const
{
    return GirlSaviorWavePolicy::TimingAllows(*WaveSettings, Profile, LastCommittedGroupTime, Now, false)
        || (Profile.bAccelerateEmptyFrame && LastCommittedGroupTime.IsSet()
            && Now - LastCommittedGroupTime.GetValue() >= WaveSettings->MinimumGroupGap && CanAccelerateWave());
}

bool AGirlSaviorCombatEncounter::FiniteBatchTimingAllows(const AGirlSaviorCombatRoom& Room,
    const UGirlSaviorWaveProfile& Profile, double Now) const
{
    if (!FiniteEncounterSpawnedMembers.Contains(Room.RoomId) || !LastCommittedGroupTime.IsSet())
    {
        return WaveTimingAllows(Profile, Now);
    }
    return Now - *LastCommittedGroupTime >= WaveSettings->MinimumGroupGap;
}

int32 AGirlSaviorCombatEncounter::GetLiveEnemyCountInRoom(const AGirlSaviorCombatRoom& Room) const
{
    int32 Count = 0;
    for (const auto& Entry : LiveEnemies)
    {
        const auto* Enemy = Entry.Key.Get();
        Count += Enemy && Enemy->GetDamageReceiver()->IsAlive() && Room.ContainsPoint(Enemy->GetActorLocation());
    }
    return Count;
}

int32 AGirlSaviorCombatEncounter::GetFiniteBatchLimit(const AGirlSaviorCombatRoom& Room) const
{
    const int32 ApproachLimit = Room.GeneratedMaximumGroupSize > 0 ? Room.GeneratedMaximumGroupSize : Room.FiniteEncounterRoles.Num();
    return Room.GeneratedFiniteRoomCapacity > 0
        ? FMath::Min(ApproachLimit, Room.GeneratedFiniteRoomCapacity - GetLiveEnemyCountInRoom(Room)) : ApproachLimit;
}

bool AGirlSaviorCombatEncounter::CheckSpawnSlot(const AGirlSaviorCombatRoom& Room, const FGirlSaviorWaveEntrance& Entrance,
    const FWaveMember& Member, double& OutPathLength, const TCHAR** OutFailure) const
{
    const auto Reject = [OutFailure](const TCHAR* Reason)
    {
        if (OutFailure)
        {
            *OutFailure = Reason;
        }
        return false;
    };
    const auto* Defaults = GetEnemyDefaults(Member.Role);
    if (!Defaults || !Entrance.Slots.IsValidIndex(Member.SlotIndex)
        || !Member.Transform.Equals(Entrance.Slots[Member.SlotIndex] * Room.GetActorTransform()))
    {
        return Reject(TEXT("slot-changed"));
    }
    const FVector SlotLocation = Member.Transform.GetLocation();
    if (Rooms.ContainsByPredicate([&SlotLocation](const auto& Candidate)
        {
            return IsValid(Candidate) && !Candidate->bAllowsReinforcements && Candidate->ContainsPoint(SlotLocation);
        }))
    {
        return Reject(TEXT("slot-room-disabled"));
    }
    const auto Visibility = GirlSaviorWaveSpatial::ProjectBounds(View,
        GirlSaviorWaveSpatial::SpawnBounds(*Defaults, Member.Transform), WaveSettings->ScreenMargin);
    if (Visibility != EWaveVisibility::Outside)
    {
        return Reject(Visibility == EWaveVisibility::Visible ? TEXT("slot-in-frame") : TEXT("invalid-projection"));
    }
    if (!GirlSaviorWaveSpatial::IsSlotClear(*this, *Defaults, Member.Transform))
    {
        return Reject(TEXT("slot-collision-or-floor"));
    }
    const auto* SlotRoom = FindRoomAt(SlotLocation);
    if (SlotRoom && !IsRoomReachable(SlotRoom, &Room))
    {
        return Reject(TEXT("closed-or-unlinked-room"));
    }
    TArray<FVector> Path;
    if (!GirlSaviorWaveSpatial::FindApproachPath(*this, RouteDoors, *Defaults, SlotLocation,
        *LastOutsideApproach, WaveSettings->NavProjectionTolerance, Path, OutPathLength))
    {
        return Reject(TEXT("approach-unreachable"));
    }
    return OutPathLength >= WaveSettings->MinimumApproachDistance || Reject(TEXT("approach-too-short"));
}

bool AGirlSaviorCombatEncounter::AreWaveSlotsSeparated(const FWaveMember& First, const FWaveMember& Second) const
{
    const auto* FirstDefaults = GetEnemyDefaults(First.Role);
    const auto* SecondDefaults = GetEnemyDefaults(Second.Role);
    if (First.SlotIndex == Second.SlotIndex || !FirstDefaults || !SecondDefaults
        || !FirstDefaults->Definition || !SecondDefaults->Definition)
    {
        return false;
    }
    const double CombinedRadius = FirstDefaults->Definition->CapsuleRadius + SecondDefaults->Definition->CapsuleRadius;
    return FVector::DistSquared2D(First.Transform.GetLocation(), Second.Transform.GetLocation())
        >= FMath::Square(CombinedRadius);
}

void AGirlSaviorCombatEncounter::TryReserveFiniteGroup(double Now, AGirlSaviorCombatRoom& Room,
    const UGirlSaviorWaveProfile& Profile)
{
    const auto& Roles = Room.FiniteEncounterRoles;
    const uint8 SpawnedMembers = FiniteEncounterSpawnedMembers.FindRef(Room.RoomId);
    if (SpawnedMembers == (1u << Roles.Num()) - 1u || !Hero.IsValid() || GetPhysicalHeroRoom() != &Room
        || !LastOutsideApproach.IsSet() || !AllowsWaveRecipe(Roles) || !FiniteBatchTimingAllows(Room, Profile, Now))
    {
        return;
    }
    const auto Live = GetLivePopulation();
    const int32 BatchLimit = GetFiniteBatchLimit(Room);
    if (Live.Total >= WaveSettings->GlobalCap || BatchLimit <= 0) { return; }

    TArray<FWaveMember> BestMembers;
    FName BestEntranceId;
    double BestApproach = TNumericLimits<double>::Max();
    for (const auto& Entrance : Room.Entrances)
    {
        TArray<FTransform> SlotTransforms;
        for (const FTransform& Slot : Entrance.Slots)
        {
            SlotTransforms.Add(Slot * Room.GetActorTransform());
        }
        TArray<TArray<int32>> EligibleSlots;
        EligibleSlots.SetNum(Roles.Num());
        TArray<TArray<double>> ApproachLengths;
        ApproachLengths.SetNum(Roles.Num());
        for (int32 Member = 0; Member < Roles.Num(); ++Member)
        {
            if ((SpawnedMembers & (1u << Member)) != 0
                || !GirlSaviorWavePolicy::CanAddFiniteMember(*WaveSettings, Live, Roles[Member]))
            {
                continue;
            }
            const int32 EarlierMember = Roles.Find(Roles[Member]);
            if (EarlierMember < Member && !ApproachLengths[EarlierMember].IsEmpty())
            {
                EligibleSlots[Member] = EligibleSlots[EarlierMember];
                ApproachLengths[Member] = ApproachLengths[EarlierMember];
                continue;
            }
            ApproachLengths[Member].SetNumUninitialized(SlotTransforms.Num());
            for (int32 Slot = 0; Slot < SlotTransforms.Num(); ++Slot)
            {
                if (CheckSpawnSlot(Room, Entrance, {Roles[Member], Slot, SlotTransforms[Slot]}, ApproachLengths[Member][Slot]))
                {
                    EligibleSlots[Member].Add(Slot);
                }
            }
        }
        TArray<int32> AssignedSlots;
        const int32 BatchSize = GirlSaviorWavePolicy::AssignLargestFiniteBatch(*WaveSettings, Live, Roles, EligibleSlots, BatchLimit,
            [&](int32 Member, int32 Slot, int32 OtherMember, int32 OtherSlot)
            {
                return AreWaveSlotsSeparated({Roles[Member], Slot, SlotTransforms[Slot]},
                    {Roles[OtherMember], OtherSlot, SlotTransforms[OtherSlot]});
            }, AssignedSlots);
        if (BatchSize == 0 || BatchSize < BestMembers.Num())
        {
            continue;
        }
        double Nearest = TNumericLimits<double>::Max();
        for (int32 Member = 0; Member < AssignedSlots.Num(); ++Member)
        {
            if (AssignedSlots[Member] != INDEX_NONE)
            {
                Nearest = FMath::Min(Nearest, ApproachLengths[Member][AssignedSlots[Member]]);
            }
        }
        if (BatchSize > BestMembers.Num() || Nearest < BestApproach - 0.1
            || (FMath::IsNearlyEqual(Nearest, BestApproach, 0.1) && Entrance.EntranceId.LexicalLess(BestEntranceId)))
        {
            BestApproach = Nearest;
            BestEntranceId = Entrance.EntranceId;
            BestMembers.Reset();
            for (int32 Member = 0; Member < AssignedSlots.Num(); ++Member)
            {
                const int32 Slot = AssignedSlots[Member];
                if (Slot != INDEX_NONE)
                {
                    BestMembers.Add({Roles[Member], Slot, SlotTransforms[Slot], Member});
                }
            }
        }
    }
    if (!BestEntranceId.IsNone())
    {
        Reservation = FWaveReservation{++LastGroupId, &Room, &Profile, BestEntranceId,
            MoveTemp(BestMembers), Now, Now + WaveSettings->ReservationDelay, false};
        LogGroup(Reservation.GetValue(), TEXT("reserve"), TEXT("eligible"));
    }
}

// Select a single entrance. Prefer the first eligible recipe and shortest approach, preserving stable ID ties.
void AGirlSaviorCombatEncounter::TryReserveGroup(double Now, AGirlSaviorCombatRoom& Room, const UGirlSaviorWaveProfile& Profile)
{
    if (Room.Profile == &Profile && !Room.FiniteEncounterRoles.IsEmpty())
    {
        TryReserveFiniteGroup(Now, Room, Profile);
        return;
    }
    const auto Live = GetLivePopulation();
    const int32 Budget = GetWaveGroupBudget(Room, Profile, Live.Total);
    if (Budget <= 0 || !WaveTimingAllows(Profile, Now))
    {
        return;
    }
    const bool bIntro = Profile.bHasIntroduction && !ServedIntroductions.Contains(Room.RoomId);
    const int32 MinimumGroupSize = RunWaveTuning.IsSet() ? RunWaveTuning->MinimumGroupSize : 1;
    const TArray<ERole> IntroRoles = {Profile.IntroductionRole};
    if (bIntro && (!AllowsWaveRecipe(IntroRoles) || !GirlSaviorWavePolicy::CanAddGroup(*WaveSettings, Profile, Live, IntroRoles)))
    {
        return;
    }
    // A ready caster gets first choice of this refill. A single slot is never a ritual.
    AGirlSaviorEnemyCharacter* Caster = nullptr;
    const TArray<ERole> Pair = {ERole::Pursuer, ERole::Pursuer};
    if (!bIntro && Profile.bAllowSummonRitual && Budget >= 2 && MinimumGroupSize <= 2
        && GetPhysicalHeroRoom() == &Room && AllowsWaveRecipe(Pair)
        && GirlSaviorWavePolicy::CanAddGroup(*WaveSettings, Profile, Live, Pair))
    {
        for (auto* Enemy : GetLivingEnemies())
        {
            const FVector Center = Enemy->GetActorLocation();
            if (!Enemy->IsSummoner() || Now < Enemy->NextSummonAt || !CanEnemyEngage(*Enemy)
                || FindRoomAt(Center) != &Room || !FMath::IsWithinInclusive(FVector::Dist2D(Center, Hero->GetActorLocation()), 500., 800.)
                || !IsRitualVisible(Center, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()))
            {
                continue;
            }
            TArray<FVector> Path;
            double Length = 0;
            if (GirlSaviorWaveSpatial::FindApproachPath(*this, RouteDoors, *Enemy, Center,
                Hero->GetActorLocation(), WaveSettings->NavProjectionTolerance, Path, Length))
            {
                Caster = Enemy;
                break;
            }
        }
    }
    for (int32 RecipeIndex = Caster ? -1 : 0; RecipeIndex < (bIntro ? 1 : Profile.Recipes.Num()); ++RecipeIndex)
    {
        const bool bRitual = RecipeIndex < 0;
        if (!bRitual && !bIntro && !AllowsWaveRecipe(Profile.Recipes[RecipeIndex].Roles))
        {
            continue;
        }
        const auto Roles = bRitual ? Pair : bIntro ? IntroRoles : GirlSaviorWavePolicy::SelectRepeatRoles(
            *WaveSettings, Profile.Recipes[RecipeIndex].Roles, Budget, Live);
        if (!MeetsWaveGroupMinimum(Roles.Num(), Budget, MinimumGroupSize, bIntro))
        {
            continue;
        }
        if (Roles.Num() == 1 && Roles[0] == ERole::Burrower)
        {
            if (TryReserveBurrow(Now, Room, Profile)) { return; }
            continue;
        }
        // Assign the required role first if the entrance has fewer valid slots than the recipe.
        const int32 RequiredIndex = bIntro ? 0 : Roles.Find(ERole::Pursuer);
        TArray<int32> AssignmentOrder = {RequiredIndex};
        for (int32 Index = 0; Index < Roles.Num(); ++Index)
        {
            if (Index != RequiredIndex)
            {
                AssignmentOrder.Add(Index);
            }
        }
        const FGirlSaviorWaveEntrance* BestEntrance = nullptr;
        TArray<FWaveMember> BestMembers;
        double BestApproach = TNumericLimits<double>::Max();
        for (const auto& Entrance : Room.Entrances)
        {
            TArray<TOptional<FWaveMember>> ByRecipeOrder;
            ByRecipeOrder.SetNum(Roles.Num());
            double Nearest = TNumericLimits<double>::Max();
            for (int32 RecipePosition : AssignmentOrder)
            {
                const auto EnemyRole = Roles[RecipePosition];
                const auto* Defaults = GetEnemyDefaults(EnemyRole);
                if (!Defaults)
                {
                    continue;
                }
                for (int32 Index = 0; Index < Entrance.Slots.Num(); ++Index)
                {
                    const FTransform Transform = Entrance.Slots[Index] * Room.GetActorTransform();
                    if (ByRecipeOrder.ContainsByPredicate([&](const TOptional<FWaveMember>& Used)
                        {
                            if (!Used.IsSet())
                            {
                                return false;
                            }
                            const auto* Other = GetEnemyDefaults(Used->Role);
                            const double CombinedRadius = Defaults->Definition->CapsuleRadius + Other->Definition->CapsuleRadius;
                            return FVector::DistSquared2D(Used->Transform.GetLocation(), Transform.GetLocation())
                                < FMath::Square(CombinedRadius);
                        }))
                    {
                        continue;
                    }
                    const FWaveMember Member{EnemyRole, Index, Transform};
                    double Length = 0.0;
                    if (CheckSpawnSlot(Room, Entrance, Member, Length))
                    {
                        ByRecipeOrder[RecipePosition] = Member;
                        Nearest = FMath::Min(Nearest, Length);
                        break;
                    }
                }
                if (!ByRecipeOrder[RequiredIndex].IsSet())
                {
                    break;
                }
            }
            const int32 AssignedCount = Algo::CountIf(ByRecipeOrder, [](const auto& Member) { return Member.IsSet(); });
            if ((!bRitual || AssignedCount == 2) && ByRecipeOrder[RequiredIndex].IsSet() && MeetsWaveGroupMinimum(AssignedCount, Budget, MinimumGroupSize, bIntro)
                && (!BestEntrance || Nearest < BestApproach - 0.1 || (FMath::IsNearlyEqual(Nearest, BestApproach, 0.1)
                    && Entrance.EntranceId.LexicalLess(BestEntrance->EntranceId))))
            {
                BestEntrance = &Entrance;
                BestApproach = Nearest;
                BestMembers.Reset();
                for (const auto& Member : ByRecipeOrder)
                {
                    if (Member.IsSet())
                    {
                        BestMembers.Add(Member.GetValue());
                    }
                }
            }
        }
        if (BestEntrance)
        {
            FWaveReservation& Group = Reservation.Emplace();
            Group.Id = ++LastGroupId;
            Group.Room = &Room;
            Group.Profile = &Profile;
            Group.EntranceId = BestEntrance->EntranceId;
            Group.Members = MoveTemp(BestMembers);
            Group.CreatedAt = Now;
            Group.DueAt = Now + WaveSettings->ReservationDelay;
            Group.bIntroduction = bIntro;
            if (bRitual)
            {
                Group.Summoner = Caster;
                Group.RitualCenter = Caster->GetActorLocation();
                Group.DueAt = Now + Caster->RitualSeconds;
                Caster->BeginSummon(Now);
            }
            LogGroup(Group, TEXT("reserve"), bRitual ? TEXT("ritual") : TEXT("eligible"));
            return;
        }
    }
}

void AGirlSaviorCombatEncounter::RevalidateAndCommit(double Now)
{
    if (IsHeroProtected())
    {
        CancelReservation(TEXT("protected-hero"));
        return;
    }
    const FWaveReservation& Pending = Reservation.GetValue();
    auto* Room = CurrentRoom.Get();
    const auto* Profile = Room ? ResolveWaveProfileForRoom(*Room) : nullptr;
    if (!Room || !Profile || Room != Pending.Room.Get() || Profile != Pending.Profile.Get())
    {
        CancelReservation(TEXT("room-or-profile-changed"));
        return;
    }
    const bool bFinite = Room->Profile == Profile && !Room->FiniteEncounterRoles.IsEmpty();
    if (!bViewValid || !LastOutsideApproach.IsSet() || !Profile->IsConfigurationValid(bFinite ? nullptr : WaveSettings.Get())
        || !(bFinite ? FiniteBatchTimingAllows(*Room, *Profile, Now) : WaveTimingAllows(*Profile, Now)))
    {
        CancelReservation(TEXT("view-or-timing"));
        return;
    }
    if (bFinite)
    {
        RevalidateAndCommitFiniteGroup(Now, *Room, *Profile);
        return;
    }

    TArray<ERole> Roles;
    for (const auto& Member : Pending.Members)
    {
        Roles.Add(Member.Role);
    }
    const bool bIntro = Profile->bHasIntroduction && !ServedIntroductions.Contains(Room->RoomId);
    const bool bRecipeAllowed = Pending.RitualCenter
        ? Profile->bAllowSummonRitual && Roles.Num() == 2 && Roles[0] == ERole::Pursuer
            && Roles[1] == ERole::Pursuer && AllowsWaveRecipe(Roles)
        : bIntro
        ? Roles.Num() == 1 && Roles[0] == Profile->IntroductionRole && AllowsWaveRecipe(Roles)
        : Pending.BurrowFloor ? Profile->AllowsBurrow() && AllowsWaveRecipe(Roles)
        : Roles.Contains(ERole::Pursuer) && Profile->Recipes.ContainsByPredicate(
            [&](const auto& Recipe) { return AllowsWaveRecipe(Recipe.Roles) && ContainsOrderedRoles(Recipe.Roles, Roles); });
    const bool bUseGeneratedRoomSettings = Profile == Room->Profile && Room->GeneratedMaximumGroupSize > 0;
    const auto Live = GetLivePopulation();
    const int32 Budget = GetWaveGroupBudget(*Room, *Profile, Live.Total);
    const int32 MinimumGroupSize = RunWaveTuning.IsSet() ? RunWaveTuning->MinimumGroupSize : 1;
    if (bIntro != Pending.bIntroduction || !bRecipeAllowed
        || Roles.Num() > Budget || !MeetsWaveGroupMinimum(Roles.Num(), Budget, MinimumGroupSize, bIntro)
        || !GirlSaviorWavePolicy::CanAddGroup(*WaveSettings, *Profile, Live, Roles))
    {
        CancelReservation(TEXT("occupancy-or-recipe"));
        return;
    }
    const auto* Entrance = Room->Entrances.FindByPredicate(
        [&](const auto& Candidate) { return Candidate.EntranceId == Pending.EntranceId; });
    for (const auto& Member : Pending.Members)
    {
        double Approach = 0.0;
        const TCHAR* Failure = TEXT("entrance-removed");
        if (Pending.BurrowFloor)
        {
            if (!IsBurrowSiteClear(*Room, Member.Transform, true))
            {
                CancelReservation(TEXT("burrow-path-lost"));
                return;
            }
            continue;
        }
        if (!Entrance || !CheckSpawnSlot(*Room, *Entrance, Member, Approach, &Failure))
        {
            CancelReservation(Failure);
            return;
        }
    }

    // Keep each place reserved through BeginPlay until it is exchanged or reclaimed.
    const FWaveReservation Group = Pending;
    if (auto* Mark = Group.BurrowMark.Get()) { Mark->Destroy(); }
    NextWaveQuery = Now + GetWavePollIntervalSeconds();
    TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> Spawned;
    for (int32 MemberIndex = 0; MemberIndex < Group.Members.Num(); ++MemberIndex)
    {
        const auto& Member = Group.Members[MemberIndex];
        if (RunState != EGirlSaviorRunState::Active || !Reservation.IsSet())
        {
            break;
        }
#if !UE_BUILD_SHIPPING
        if (Group.RitualCenter && MemberIndex == 1 && GetWorld()->GetMapName().Contains(TEXT("SummonerBranch"))
            && FParse::Param(FCommandLine::Get(), TEXT("SummonerFailSecondSpawn")))
        {
            break;
        }
#endif
        auto* Enemy = SpawnWaveMember(Member, *Room, bUseGeneratedRoomSettings, ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
        bool bRegistered = false;
        if (IsValid(Enemy) && RunState == EGirlSaviorRunState::Active && Reservation.IsSet() && !IsHeroProtected()
            && Enemy->GetActorLocation().Equals(Member.Transform.GetLocation(), 1.0))
        {
            auto* SpawnRoom = FindRoomAt(Enemy->GetActorLocation());
            bRegistered = RegisterEnemy(*Enemy, SpawnRoom ? SpawnRoom : Room, Room->RoomId, false, Group.Id, MemberIndex);
        }
        if (Reservation.IsSet())
        {
            Reservation->Members.RemoveAt(0);
        }
        if (bRegistered)
        {
            Spawned.Add(Enemy);
        }
        else if (IsValid(Enemy))
        {
            Enemy->Destroy();
        }
    }
    const bool bRunInvalidated = RunState != EGirlSaviorRunState::Active || !Reservation.IsSet();
    const bool bEnoughArrived = Group.RitualCenter ? !Spawned.IsEmpty()
        : MeetsWaveGroupMinimum(Spawned.Num(), Budget, MinimumGroupSize, bIntro);
    if (!bRunInvalidated && Group.Summoner.IsValid())
    {
        Group.Summoner->FinishSummon(bEnoughArrived);
    }
    if (bRunInvalidated || !bEnoughArrived)
    {
        // Spawn callbacks can invalidate admission after some members have already registered.
        for (const auto& Entry : Spawned)
        {
            if (auto* Enemy = Entry.Get(); Enemy && LiveEnemies.Contains(Enemy))
            {
                UnregisterEnemy(Enemy);
                Enemy->Destroy();
            }
        }
        if (!bRunInvalidated)
        {
            Reservation.Reset();
            LogGroup(Group, TEXT("cancel"), TEXT("spawn-failed"));
        }
        return;
    }
    Reservation.Reset();
    LastCommittedGroupTime = Now;
    ++CommittedWaveGroups;
    if (Group.bIntroduction)
    {
        ServedIntroductions.Add(Room->RoomId);
    }
    LogGroup(Group, TEXT("commit"), TEXT("revalidated"), Spawned.Num());
    for (const auto& Entry : Spawned)
    {
        if (Entry.IsValid())
        {
            ActivateRegisteredEnemy(*Entry.Get());
            if (Group.RitualCenter)
            {
                PlayEntranceSteps(*Entry.Get(), Entry == Spawned[0] ? 0 : 1);
            }
        }
    }
}

void AGirlSaviorCombatEncounter::RevalidateAndCommitFiniteGroup(double Now, AGirlSaviorCombatRoom& Room,
    const UGirlSaviorWaveProfile& Profile)
{
    FWaveReservation Group = Reservation.GetValue();
    const auto& Roles = Room.FiniteEncounterRoles;
    if (Group.bIntroduction || !Hero.IsValid() || GetPhysicalHeroRoom() != &Room || !AllowsWaveRecipe(Roles))
    {
        CancelReservation(TEXT("occupancy-or-recipe"));
        return;
    }
    const auto* Entrance = Room.Entrances.FindByPredicate(
        [&](const auto& Candidate) { return Candidate.EntranceId == Group.EntranceId; });
    uint8 OccupiedRecipeMembers = FiniteEncounterSpawnedMembers.FindRef(Room.RoomId);
    auto Population = GetLivePopulation();
    const int32 BatchLimit = GetFiniteBatchLimit(Room);
    const TCHAR* Failure = TEXT("entrance-removed");
    Group.Members.Reset();
    for (const auto& Member : Reservation->Members)
    {
        const int32 RecipeIndex = Member.FiniteRecipeMemberIndex;
        if (!Roles.IsValidIndex(RecipeIndex) || Member.Role != Roles[RecipeIndex]
            || (OccupiedRecipeMembers & (1u << RecipeIndex)) != 0)
        {
            CancelReservation(TEXT("recipe-changed"));
            return;
        }
        if (Group.Members.Num() >= BatchLimit || !GirlSaviorWavePolicy::CanAddFiniteMember(*WaveSettings, Population, Member.Role))
        {
            Failure = TEXT("occupancy-or-recipe");
            continue;
        }
        double Approach = 0.0;
        if (!Entrance || !CheckSpawnSlot(Room, *Entrance, Member, Approach, &Failure))
        {
            continue;
        }
        if (Group.Members.ContainsByPredicate([&](const auto& Earlier) { return !AreWaveSlotsSeparated(Member, Earlier); }))
        {
            Failure = TEXT("slots-overlap");
            continue;
        }
        Group.Members.Add(Member);
        Population.Add(Member.Role);
        OccupiedRecipeMembers |= static_cast<uint8>(1u << RecipeIndex);
    }
    if (Group.Members.IsEmpty())
    {
        CancelReservation(Failure);
        return;
    }
    Reservation->Members = Group.Members;
    CommitFiniteGroup(Now, Room, Profile, Group);
}

void AGirlSaviorCombatEncounter::CommitFiniteGroup(double Now, AGirlSaviorCombatRoom& Room,
    const UGirlSaviorWaveProfile& Profile, const FWaveReservation& Group)
{
    const auto IsSameReservation = [&]()
    {
        return Reservation.IsSet() && Reservation->Id == Group.Id;
    };
    const auto CanFinishStaging = [&]()
    {
        return IsSameReservation() && Group.Room.IsValid() && Group.Profile.IsValid()
            && RunState == EGirlSaviorRunState::Active && !GetWorld()->IsPaused() && !GetWorld()->bIsTearingDown
            && Hero.IsValid() && GetPhysicalHeroRoom() == &Room && CurrentRoom.Get() == &Room && !IsHeroProtected()
            && ResolveWaveProfileForRoom(Room) == &Profile;
    };
    TGuardValue<bool> CommitGuard(bCommittingFiniteWave, true);
    NextWaveQuery = Now + GetWavePollIntervalSeconds();
    TArray<TWeakObjectPtr<AGirlSaviorEnemyCharacter>> Spawned;
    int32 RegisteredCount = 0;
    for (int32 MemberIndex = 0; MemberIndex < Group.Members.Num() && CanFinishStaging(); ++MemberIndex)
    {
        const auto& Member = Group.Members[MemberIndex];
        auto* Enemy = SpawnWaveMember(Member, Room, Room.GeneratedMaximumGroupSize > 0,
            ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding, true);
        if (!IsValid(Enemy))
        {
            break;
        }
        Spawned.Add(Enemy);
        if (!CanFinishStaging() || !Enemy->GetActorLocation().Equals(Member.Transform.GetLocation(), 1.0))
        {
            break;
        }
        auto* SpawnRoom = FindRoomAt(Enemy->GetActorLocation());
        if (!RegisterEnemy(*Enemy, SpawnRoom ? SpawnRoom : &Room, Room.RoomId, false, Group.Id, Member.FiniteRecipeMemberIndex, true)
            || !CanFinishStaging())
        {
            break;
        }
        ++RegisteredCount;
        // Exchange the held place for the inactive live registration.
        Reservation->Members.RemoveAt(0);
    }
    const auto Live = GetLivePopulation();
    if (RegisteredCount != Group.Members.Num() || !CanFinishStaging()
        || Live.Total > WaveSettings->GlobalCap || Live.Shooters > WaveSettings->ShooterCap
        || Live.Chargers > WaveSettings->ChargerCap
        || (Room.GeneratedFiniteRoomCapacity > 0 && GetLiveEnemyCountInRoom(Room) > Room.GeneratedFiniteRoomCapacity)
        || Spawned.ContainsByPredicate([this](const auto& Entry)
        {
            return !Entry.IsValid() || !LiveEnemies.Contains(Entry.Get()) || !Entry->GetDamageReceiver()->IsAlive();
        }))
    {
        for (const auto& Entry : Spawned)
        {
            if (auto* Enemy = Entry.Get())
            {
                UnregisterEnemy(Enemy);
                if (Entry.IsValid())
                {
                    Enemy->Destroy();
                }
            }
        }
        if (IsSameReservation())
        {
            Reservation.Reset();
            LogGroup(Group, TEXT("cancel"), TEXT("finite-spawn-failed"));
        }
        return;
    }

    Reservation.Reset();
    uint8& SpawnedMembers = FiniteEncounterSpawnedMembers.FindOrAdd(Room.RoomId);
    for (const auto& Member : Group.Members)
    {
        SpawnedMembers |= static_cast<uint8>(1u << Member.FiniteRecipeMemberIndex);
    }
    LastCommittedGroupTime = Now;
    ++CommittedWaveGroups;
    LogGroup(Group, TEXT("commit"), TEXT("revalidated"), Spawned.Num());
    for (const auto& Entry : Spawned)
    {
        if (auto* Enemy = Entry.Get())
        {
            BindAdmission(*Enemy->GetDamageReceiver());
            Enemy->SetActorEnableCollision(true);
        }
    }
    for (const auto& Entry : Spawned)
    {
        if (auto* Enemy = Entry.Get(); Enemy && RunState == EGirlSaviorRunState::Active)
        {
            ActivateRegisteredEnemy(*Enemy);
        }
    }
}

AGirlSaviorEnemyCharacter* AGirlSaviorCombatEncounter::SpawnWaveMember(const FWaveMember& Member,
    const AGirlSaviorCombatRoom& SourceRoom, bool bUseGeneratedRoomSettings, ESpawnActorCollisionHandlingMethod CollisionHandling,
    bool bStageFiniteWave)
{
    const auto Class = EnemyClasses.FindRef(Member.Role);
    auto* Enemy = Class ? GetWorld()->SpawnActorDeferred<AGirlSaviorEnemyCharacter>(
        Class, Member.Transform, nullptr, nullptr, CollisionHandling) : nullptr;
    if (!Enemy) { return nullptr; }
    Enemy->Encounter = this;
    if (bCheckpointCombatHeld || bStageFiniteWave) { Enemy->SetActorEnableCollision(false); }
    if (bStageFiniteWave)
    {
        Enemy->GetDamageReceiver()->DamageAdmission.BindLambda([](const FGirlSaviorDamageSpec&)
        {
            return EGirlSaviorDamageOutcome::Rejected;
        });
    }
    if (bUseGeneratedRoomSettings && Enemy->Definition
        && (SourceRoom.GeneratedEnemyHealthScale != 1.0 || SourceRoom.GeneratedEnemyDamageScale != 1.0))
    {
        auto* Definition = DuplicateObject<UGirlSaviorEnemyDefinition>(Enemy->Definition, Enemy);
        Definition->Vitals.MaxHealth *= static_cast<float>(SourceRoom.GeneratedEnemyHealthScale);
        const float DamageScale = static_cast<float>(SourceRoom.GeneratedEnemyDamageScale);
        Definition->Pursuer.PhysicalDamage *= DamageScale;
        Definition->Shooter.PhysicalDamage *= DamageScale;
        Definition->Charger.PhysicalDamage *= DamageScale;
        Enemy->Definition = Definition;
    }
    Enemy->FinishSpawning(Member.Transform);
    return Enemy;
}

void AGirlSaviorCombatEncounter::RevalidateReservationForCampfire()
{
    if (!Reservation)
    {
        return;
    }
    if (IsHeroProtected())
    {
        CancelReservation(TEXT("campfire-protected-hero"));
        return;
    }
    RefreshHeroRoom();
    if (IsBurrowPending())
    {
        const auto* ActiveRoom = CurrentRoom.Get();
        if (!ActiveRoom || ActiveRoom != Reservation->Room.Get()
            || !IsBurrowSiteClear(*ActiveRoom, Reservation->Members[0].Transform, true))
        {
            CancelReservation(TEXT("campfire-burrow-blocked"));
        }
        return;
    }
    const auto* Room = Reservation->Room.Get();
    const auto* Entrance = Room ? Room->Entrances.FindByPredicate(
        [&](const auto& Candidate) { return Candidate.EntranceId == Reservation->EntranceId; }) : nullptr;
    if (!Entrance || Room != CurrentRoom.Get() || !LastOutsideApproach)
    {
        CancelReservation(TEXT("campfire-approach-changed"));
        return;
    }
    for (const auto& Member : Reservation->Members)
    {
        double ApproachLength = 0.0;
        const TCHAR* Failure = TEXT("campfire-approach-blocked");
        if (!CheckSpawnSlot(*Room, *Entrance, Member, ApproachLength, &Failure))
        {
            CancelReservation(Failure);
            return;
        }
    }
}

void AGirlSaviorCombatEncounter::CancelReservation(const TCHAR* Reason)
{
    if (Reservation.IsSet())
    {
        if (auto* Mark = Reservation->BurrowMark.Get()) { Mark->Destroy(); }
        if (auto* Caster = Reservation->Summoner.Get())
        {
            Caster->FinishSummon(false);
        }
        LogGroup(Reservation.GetValue(), TEXT("cancel"), Reason);
        Reservation.Reset();
        NextWaveQuery = GetWorld()->GetTimeSeconds() + GetWavePollIntervalSeconds();
    }
}

void AGirlSaviorCombatEncounter::LogGroup(const FWaveReservation& Group, const TCHAR* Action, const TCHAR* Reason, int32 Actual) const
{
    const auto Live = GetLivePopulation();
    FGirlSaviorWavePopulation Planned;
    for (const auto& Member : Group.Members)
    {
        Planned.Add(Member.Role);
    }
    const auto* Room = Group.Room.Get();
    UE_LOG(LogGirlSaviorWaves, Display,
        TEXT("t=%.3f %s group=%lld room=%s profile=%s entrance=%s intro=%d live=%d reserved=%d actual=%d liveS=%d liveC=%d plannedS=%d plannedC=%d reason=%s."),
        GetWorld()->GetTimeSeconds(), Action, Group.Id, Room ? *Room->RoomId.ToString() : TEXT("none"),
        *GetNameSafe(Group.Profile.Get()), *Group.EntranceId.ToString(), Group.bIntroduction,
        Live.Total, GetReservedEnemyCount(), Actual, Live.Shooters, Live.Chargers, Planned.Shooters, Planned.Chargers, Reason);
}
