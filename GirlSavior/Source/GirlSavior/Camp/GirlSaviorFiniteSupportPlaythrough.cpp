#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Camp/GirlSaviorCampDefinition.h"
#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorTorchSettings.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/BoxComponent.h"
#include "Components/Button.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorLootFeedWidget.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Save/GirlSaviorWeaponProfileSubsystem.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "UnrealClient.h"
#include "Weapons/GirlSaviorFirearm.h"

namespace GirlSavior::FiniteSupportPlaythrough
{
namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogFiniteSupportPlaythrough, Log, All);

const FName SupplyMission(TEXT("WeaponSearch.Shotgun"));
const FName RifleMission(TEXT("WeaponSearch.AssaultRifle"));
const FName StorageRoomId(TEXT("Supply.Storage"));
const FName Pistol(TEXT("Pistol"));
const FName Shotgun(TEXT("Shotgun"));
const FName Rifle(TEXT("AssaultRifle"));
constexpr double FightLimitSeconds = 35.;
constexpr int32 WeaponSeed = 91409;
constexpr double ApproachLimitSeconds = 12.;
constexpr double ApproachInsetCm = 150.;
constexpr double ApproachBackoffCm = 70.;
constexpr double FireRangeCm = 450.;
constexpr double RetreatRangeCm = 235.;

FString JsonString(const FString& Value)
{
    return FString::Printf(TEXT("\"%s\""), *Value.ReplaceCharWithEscapedChar());
}

FString JsonVector(const FVector& Value)
{
    return FString::Printf(TEXT("[%.3f,%.3f,%.3f]"), Value.X, Value.Y, Value.Z);
}

FString JsonArray(const TArray<FString>& Items)
{
    return FString::Printf(TEXT("[%s]"), *FString::Join(Items, TEXT(",")));
}

FString CueName(EGirlSaviorSupportCue Kind)
{
    switch (Kind)
    {
    case EGirlSaviorSupportCue::SlowStarted: return TEXT("SlowStarted");
    case EGirlSaviorSupportCue::SlowEnded: return TEXT("SlowEnded");
    case EGirlSaviorSupportCue::LightningSegment: return TEXT("LightningSegment");
    case EGirlSaviorSupportCue::TurretStarted: return TEXT("TurretStarted");
    case EGirlSaviorSupportCue::TurretShot: return TEXT("TurretShot");
    case EGirlSaviorSupportCue::TurretEnded: return TEXT("TurretEnded");
    case EGirlSaviorSupportCue::BarrierChanged: return TEXT("BarrierChanged");
    case EGirlSaviorSupportCue::BarrierRefilled: return TEXT("BarrierRefilled");
    case EGirlSaviorSupportCue::SealStarted: return TEXT("SealStarted");
    case EGirlSaviorSupportCue::SealEnded: return TEXT("SealEnded");
    }
    return TEXT("Unknown");
}

bool SendKey(APlayerController& Player, const FKey& Key, EInputEvent Event)
{
    const auto* LocalPlayer = Player.GetLocalPlayer();
    auto* Client = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
    const FInputDeviceId Keyboard = FInputDeviceId::CreateFromInternalId(0);
    if (!Client || !Client->Viewport || !GEngine || GEngine->GetLocalPlayerFromInputDevice(Client, Keyboard) != LocalPlayer)
    {
        return false;
    }
    Client->InputKey(FInputKeyEventArgs(Client->Viewport, Keyboard, Key, Event, FPlatformTime::Cycles64()));
    return true;
}

struct FSelection
{
    FName Weapon;
    FName Heroines[2];

    FString JsonFields() const
    {
        return FString::Printf(TEXT("\"weapon\":%s,\"slot1\":%s,\"slot2\":%s"),
            *JsonString(Weapon.ToString()), *JsonString(Heroines[0].ToString()), *JsonString(Heroines[1].ToString()));
    }
};

struct FRosterMember
{
    TWeakObjectPtr<AGirlSaviorEnemyCharacter> Enemy;
    FString Name;
    EGirlSaviorEnemyRole Role = EGirlSaviorEnemyRole::Pursuer;
    FTransform AuthoredTransform;
    double AuthoredHP = 0.;
    bool bKilled = false;

    FString Json(const FVector& Start) const
    {
        const auto* Actor = Enemy.Get();
        const auto* Receiver = Actor ? Actor->GetDamageReceiver() : nullptr;
        const FVector Position = Actor ? Actor->GetActorLocation() : AuthoredTransform.GetLocation();
        const FRotator Rotation = AuthoredTransform.Rotator();
        return FString::Printf(TEXT("{\"name\":%s,\"role\":%s,\"authoredPosition\":%s,\"authoredRotation\":%s,")
            TEXT("\"authoredScale\":%s,\"authoredHP\":%.3f,\"startPosition\":%s,\"startHP\":%.3f,")
            TEXT("\"startDistanceCm\":%.3f,\"attackTickEnabled\":%s}"),
            *JsonString(Name), *JsonString(StaticEnum<EGirlSaviorEnemyRole>()->GetNameStringByValue(static_cast<int64>(Role))),
            *JsonVector(AuthoredTransform.GetLocation()), *JsonVector(FVector(Rotation.Pitch, Rotation.Yaw, Rotation.Roll)),
            *JsonVector(AuthoredTransform.GetScale3D()), AuthoredHP, *JsonVector(Position), Receiver ? Receiver->GetHealth() : 0.,
            FVector::Dist2D(Start, Position), Actor && Actor->GetAttackComponent()->IsComponentTickEnabled() ? TEXT("true") : TEXT("false"));
    }
};

class FFiniteFight
{
public:
    FFiniteFight(UWorld& World, FSelection InSelection)
        : GameInstance(World.GetGameInstance()), Selection(InSelection), WallDeadline(FPlatformTime::Seconds() + 80.)
    {
        FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorFiniteCaptureDir="), CaptureDirectory);
        if (!CaptureDirectory.IsEmpty())
        {
            IFileManager::Get().MakeDirectory(*CaptureDirectory, true);
        }
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FFiniteFight::Tick);
    }

    ~FFiniteFight() { Stop(); }
    bool IsRunning() const { return TickHandle.IsValid() && GameInstance.IsValid(); }

private:
    void Stop()
    {
        if (TickHandle.IsValid())
        {
            FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
            TickHandle.Reset();
        }
        if (auto* Player = RoutePlayer.Get())
        {
            for (const FKey& Key : HeldKeys)
            {
                SendKey(*Player, Key, IE_Released);
            }
        }
        HeldKeys.Reset();
        if (auto* CurrentEncounter = Encounter.Get())
        {
            CurrentEncounter->OnSupportCue.RemoveAll(this);
        }
        if (auto* Pawn = Hero.Get())
        {
            Pawn->GetDamageReceiver()->OnTestDamageResolved.RemoveAll(this);
            Pawn->GetFireComponent()->OnWeaponShot.RemoveAll(this);
        }
        for (const FRosterMember& Member : Roster)
        {
            if (const auto* Enemy = Member.Enemy.Get())
            {
                Enemy->GetAttackComponent()->OnNativeAttackCue.RemoveAll(this);
                Enemy->GetDamageReceiver()->OnDied.RemoveAll(this);
            }
        }
    }

    void Finish(bool bValid, const TCHAR* Outcome, const FString& Reason = FString())
    {
        const auto* World = FightWorld.Get();
        const double Elapsed = World && StartedAt >= 0. ? World->GetTimeSeconds() - StartedAt : 0.;
        TArray<FString> Survivors;
        for (const FRosterMember& Member : Roster)
        {
            if (!Member.bKilled)
            {
                Survivors.Add(JsonString(Member.Name));
            }
        }
        Capture(TEXT("End"));
        Stop();
        const FString Summary = FString::Printf(TEXT("{%s,\"valid\":%s,\"outcome\":%s,\"reason\":%s,\"runId\":%s,")
            TEXT("\"gameSeconds\":%.6f,\"healthLost\":%.3f,\"barrierLost\":%.3f,\"supportBarrierLost\":%.3f,")
            TEXT("\"hits\":%d,\"shotGroups\":%d,\"warningCount\":%d,\"leftStorage\":%d,\"survivors\":%s,\"roster\":%s,")
            TEXT("\"cues\":%s,\"overlap\":%s,\"startHealth\":%.3f,\"startBaseBarrier\":%.3f,\"torchRadius\":%.3f,\"weaponSeed\":%d}"),
            *Selection.JsonFields(), bValid ? TEXT("true") : TEXT("false"), *JsonString(Outcome), *JsonString(Reason),
            *JsonString(RunId.IsValid() ? RunId.ToString(EGuidFormats::Digits) : FString()), Elapsed,
            HealthLost, BarrierLost, SupportBarrierLost, Hits, ShotGroups, Warnings.Num(), LeftStorage,
            *JsonArray(Survivors), *JsonArray(RosterAtStart), *JsonArray(Cues), bCapturedOverlap ? TEXT("true") : TEXT("false"),
            StartHealth, StartBaseBarrier, TorchRadius, WeaponSeed);
        UE_LOG(LogFiniteSupportPlaythrough, Display, TEXT("9D FINITE RESULT %s"), *Summary);
    }

    bool PrepareCamp(AGirlSaviorCampPlayerController& Camp, const AGirlSaviorExpeditionTable& Table)
    {
        const auto* Catalog = Table.GetCatalog();
        auto* Profile = Camp.GetGameInstance()->GetSubsystem<UGirlSaviorWeaponProfileSubsystem>();
        if (!Catalog || !Catalog->WeaponTable || !Profile)
        {
            return false;
        }
        Profile->SetTestStorage(FGuid::NewGuid(), false, true);
        const UDataTable& WeaponTable = *Catalog->WeaponTable;
        FText Error;
        if (!Profile->EnsureLoaded(WeaponTable, Error))
        {
            Finish(false, TEXT("setup_error"), Error.ToString());
            return true;
        }
        if (Selection.Weapon != Pistol)
        {
            const FName WeaponMission = Selection.Weapon == Shotgun ? SupplyMission : RifleMission;
            if (Profile->TryCommitExtractedWeapon(WeaponTable, Profile->GetCampaignId(), FGuid::NewGuid(),
                    WeaponMission, Selection.Weapon, Error) != EGirlSaviorCampaignCommitResult::Applied)
            {
                Finish(false, TEXT("setup_error"), Error.ToString());
                return true;
            }
        }
        FName AbilityIds[2];
        TArray<FName, TInlineAllocator<2>> RequiredHeroines;
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Selection.Heroines); ++Index)
        {
            const FName HeroineId = Selection.Heroines[Index];
            if (HeroineId.IsNone())
            {
                continue;
            }
            const auto* Definition = Catalog->FindUniqueRosterHeroine(HeroineId);
            if (!Definition || !Definition->PassiveAbility || !Definition->ActiveAbility)
            {
                Finish(false, TEXT("setup_error"), TEXT("Missing saved heroine or ability pair"));
                return true;
            }
            RequiredHeroines.Add(HeroineId);
            AbilityIds[Index] = Definition->PassiveAbility->AbilityId;
        }
        if (!RequiredHeroines.IsEmpty() && Profile->GetCampaignSave()->TryCommitHeroineRescues(WeaponTable,
                Profile->GetCampaignId(), RequiredHeroines, Error) != EGirlSaviorCampaignCommitResult::Applied)
        {
            Finish(false, TEXT("setup_error"), Error.ToString());
            return true;
        }

        Camp.RefreshRescuedHeroineProgress();
        Table.Interact(Camp);
        if (Camp.GetCurrentPage() != EGirlSaviorCampPage::Missions || !Camp.TrySelectExpeditionMission(SupplyMission, Error))
        {
            Finish(false, TEXT("setup_error"), FString::Printf(TEXT("Supply Vault Table selection failed. %s"), *Error.ToString()));
            return true;
        }
        Camp.OpenPreparationPage();
        if (Selection.Weapon != Pistol)
        {
            Camp.OpenWeaponLoadout();
            Camp.SelectWeaponCard(Selection.Weapon);
            Camp.PlaceSelectedWeapon(0);
            Camp.ConfirmWeapons();
        }
        Camp.AssignSupportSlot(0, AbilityIds[0]);
        Camp.AssignSupportSlot(1, AbilityIds[1]);
        const auto ActualSlots = Camp.GetDraft().GetAbilityIds();
        const auto* Panel = Cast<UGirlSaviorCampPreparationWidget>(Camp.GetModalWidget());
        auto* Launch = Panel ? Panel->GetLaunchButton() : nullptr;
        const FName First = ActualSlots.IsValidIndex(0) ? ActualSlots[0] : NAME_None;
        const FName Second = ActualSlots.IsValidIndex(1) ? ActualSlots[1] : NAME_None;
        if (Profile->GetConfirmedLoadout().Slot1 != Selection.Weapon || First != AbilityIds[0] || Second != AbilityIds[1]
            || !Launch || !Launch->GetIsEnabled())
        {
            Finish(false, TEXT("setup_error"), TEXT("Table rejected the requested loadout or launch"));
            return true;
        }
        bLaunched = true;
        Launch->OnClicked.Broadcast();
        return true;
    }

    bool CheckResolvedLoadout(const AGirlSaviorCombatEncounter& CurrentEncounter, const AGirlSaviorCharacter& Pawn) const
    {
        const auto* Fire = Pawn.GetFireComponent();
        const auto* Support = CurrentEncounter.GetSupportRun();
        if (!Fire || Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot()) != Selection.Weapon)
        {
            return false;
        }
        FName Resolved[2];
        if (Support)
        {
            for (const FGirlSaviorSupportAbilityState& Ability : Support->GetAbilities())
            {
                if (!Ability.Heroine || !Ability.Active || !Ability.Passive || Ability.SlotIndex < 0 || Ability.SlotIndex >= 2)
                {
                    return false;
                }
                Resolved[Ability.SlotIndex] = Ability.Heroine->HeroineId;
            }
        }
        return Resolved[0] == Selection.Heroines[0] && Resolved[1] == Selection.Heroines[1];
    }

    bool CalculateApproach(const AGirlSaviorExpeditionRoute& Route, const AGirlSaviorCombatRoom& Room,
        double PawnZ, FVector& OutStage, FVector& OutDestination) const
    {
        const auto* Entry = Route.GetEntryRoom();
        if (!Entry || !Route.EarlyExtraction || !Room.Volume)
        {
            return false;
        }
        const FVector Direction = (Room.GetActorLocation() - Entry->GetActorLocation()).GetSafeNormal2D();
        const FVector Passage(Route.EarlyExtraction->GetActorLocation().X, Route.EarlyExtraction->GetActorLocation().Y, PawnZ);
        const FTransform RoomTransform = Room.Volume->GetComponentTransform();
        const FVector LocalPassage = RoomTransform.InverseTransformPosition(Passage);
        const FVector LocalDirection = RoomTransform.InverseTransformVector(Direction);
        const FVector Extent = Room.Volume->GetUnscaledBoxExtent();
        double Near = -10000.;
        double Far = 10000.;
        for (int32 Axis = 0; Axis < 2; ++Axis)
        {
            if (FMath::IsNearlyZero(LocalDirection[Axis]))
            {
                if (FMath::Abs(LocalPassage[Axis]) >= Extent[Axis])
                {
                    return false;
                }
                continue;
            }
            const double A = (-Extent[Axis] - LocalPassage[Axis]) / LocalDirection[Axis];
            const double B = (Extent[Axis] - LocalPassage[Axis]) / LocalDirection[Axis];
            Near = FMath::Max(Near, FMath::Min(A, B));
            Far = FMath::Min(Far, FMath::Max(A, B));
        }
        OutStage = Passage + Direction * (Near - ApproachBackoffCm);
        OutDestination = Passage + Direction * (Near + ApproachInsetCm);
        return Far - Near > ApproachInsetCm && !Room.ContainsPoint(OutStage) && Room.ContainsPoint(OutDestination);
    }

    bool BindFight(UWorld& World, AGirlSaviorPlayerController& Player, AGirlSaviorCombatEncounter& CurrentEncounter,
        AGirlSaviorCharacter& Pawn, const AGirlSaviorExpeditionRoute& Route)
    {
        FightWorld = &World;
        Encounter = &CurrentEncounter;
        RoutePlayer = &Player;
        Hero = &Pawn;
        RunId = CurrentEncounter.GetCampRunId();
        if (!RunId.IsValid() || !CurrentEncounter.IsCampOrigin() || Route.MissionId != SupplyMission
            || !World.GetMapName().EndsWith(TEXT("SupplyVault")) || !CheckResolvedLoadout(CurrentEncounter, Pawn))
        {
            return false;
        }
        for (const auto& Room : CurrentEncounter.Rooms)
        {
            if (IsValid(Room.Get()) && Room->RoomId == StorageRoomId)
            {
                Storage = Room.Get();
                break;
            }
        }
        if (!Storage.IsValid() || !CalculateApproach(Route, *Storage.Get(), Pawn.GetActorLocation().Z, ApproachStart, ApproachDestination))
        {
            return false;
        }
        int32 Pursuers = 0;
        int32 Shooters = 0;
        for (TActorIterator<AGirlSaviorEnemyCharacter> It(&World); It; ++It)
        {
            auto* Enemy = *It;
            if (Route.IsRequiredEnemy(*Enemy) && Enemy->Definition && Storage->ContainsPoint(Enemy->GetActorLocation()))
            {
                const EGirlSaviorEnemyRole Role = Enemy->Definition->Role;
                Pursuers += Role == EGirlSaviorEnemyRole::Pursuer ? 1 : 0;
                Shooters += Role == EGirlSaviorEnemyRole::Shooter ? 1 : 0;
                Roster.Add({Enemy, Enemy->GetName(), Role, Enemy->GetActorTransform(),
                    Enemy->GetDamageReceiver()->GetHealth()});
            }
        }
        if (Roster.Num() != 3 || Pursuers != 2 || Shooters != 1)
        {
            return false;
        }
        Roster.Sort([](const FRosterMember& A, const FRosterMember& B) { return A.Name < B.Name; });
        Player.SetAllowBackgroundViewportInputForTest(true);
        UWidgetBlueprintLibrary::SetFocusToGameViewport();
        if (!Pawn.SetActorLocation(ApproachStart, false, nullptr, ETeleportType::TeleportPhysics))
        {
            return false;
        }
        ApproachEndsAt = World.GetTimeSeconds() + ApproachLimitSeconds;
        CurrentEncounter.OnSupportCue.AddRaw(this, &FFiniteFight::RecordSupportCue);
        Pawn.GetFireComponent()->SeedEquippedTestWeapon(WeaponSeed);
        Pawn.GetDamageReceiver()->OnTestDamageResolved.AddRaw(this, &FFiniteFight::RecordDamage);
        Pawn.GetFireComponent()->OnWeaponShot.AddRaw(this, &FFiniteFight::RecordShot);
        for (const FRosterMember& Member : Roster)
        {
            auto* Enemy = Member.Enemy.Get();
            Enemy->GetAttackComponent()->OnNativeAttackCue.AddRaw(this, &FFiniteFight::RecordWarning);
            Enemy->GetDamageReceiver()->OnDied.AddRaw(this, &FFiniteFight::RecordDeath, Member.Enemy);
        }
        return true;
    }

    bool StartAtThreshold(UWorld& World, AGirlSaviorCharacter& Pawn)
    {
        const auto* Receiver = Pawn.GetDamageReceiver();
        StartHealth = Receiver->GetHealth() + HealthLost;
        StartBaseBarrier = Receiver->GetBarrier() - Receiver->GetSupportBarrier() + BarrierLost - SupportBarrierLost;
        TorchRadius = Pawn.TorchSettings ? Pawn.TorchSettings->BaseRadiusCm : 0.;
        const FVector Location = Pawn.GetActorLocation();
        for (const FRosterMember& Member : Roster)
        {
            RosterAtStart.Add(Member.Json(Location));
        }
        if (bDamagedDuringApproach || !FMath::IsNearlyEqual(StartHealth, Receiver->GetMaxHealth())
            || !FMath::IsNearlyEqual(StartBaseBarrier, Receiver->GetInitialBarrier()) || !FMath::IsNearlyEqual(TorchRadius, 950.)
            || Roster.ContainsByPredicate([](const FRosterMember& Member)
            {
                const auto* Enemy = Member.Enemy.Get();
                return !Enemy || Member.bKilled || !Enemy->GetAttackComponent()->IsComponentTickEnabled();
            }))
        {
            return false;
        }
        StartedAt = World.GetTimeSeconds();
        const FString StartData = FString::Printf(TEXT("{%s,\"runId\":%s,\"map\":\"SupplyVault\",\"room\":\"Supply.Storage\",")
            TEXT("\"time\":%.6f,\"startPosition\":%s,\"stagedAt\":%s,\"health\":%.3f,\"baseBarrier\":%.3f,")
            TEXT("\"supportBarrier\":%.3f,\"torchRadius\":%.3f,\"limitSeconds\":%.1f,\"roster\":%s}"),
            *Selection.JsonFields(), *JsonString(RunId.ToString(EGuidFormats::Digits)), StartedAt, *JsonVector(Location),
            *JsonVector(ApproachStart), StartHealth, StartBaseBarrier, Receiver->GetSupportBarrier(), TorchRadius,
            FightLimitSeconds, *JsonArray(RosterAtStart));
        UE_LOG(LogFiniteSupportPlaythrough, Display, TEXT("9D FINITE START %s"), *StartData);
        Capture(TEXT("Start"));
        return true;
    }

    void SetHeld(APlayerController& Player, const FKey& Key, bool bHeld)
    {
        const bool bWasHeld = HeldKeys.Contains(Key);
        if (bHeld == bWasHeld && (!bHeld || Player.IsInputKeyDown(Key)))
        {
            return;
        }
        if (SendKey(Player, Key, bHeld ? IE_Pressed : IE_Released))
        {
            if (bHeld)
            {
                HeldKeys.Add(Key);
            }
            else
            {
                HeldKeys.Remove(Key);
            }
        }
    }

    void ApplyMovement(APlayerController& Player, const FVector& Direction)
    {
        const auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(Player.PlayerCameraManager);
        if (!Camera)
        {
            return;
        }
        const double Right = FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1., 0.)));
        const double Forward = FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0., 1.)));
        SetHeld(Player, EKeys::A, Right < -0.4);
        SetHeld(Player, EKeys::D, Right > 0.4);
        SetHeld(Player, EKeys::S, Forward < -0.4);
        SetHeld(Player, EKeys::W, Forward > 0.4);
    }

    void MoveToward(UWorld& World, APlayerController& Player, AGirlSaviorCharacter& Pawn, const FVector& Destination)
    {
        const FVector Position = Pawn.GetActorLocation();
        if (World.GetTimeSeconds() >= NextPathAt || !Destination.Equals(LastPathDestination, 95.))
        {
            LastPathDestination = Destination;
            NextPathAt = World.GetTimeSeconds() + 0.65;
            PathPoints.Reset();
            if (const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&World, Position, Destination, &Pawn);
                Path && Path->IsValid() && !Path->IsPartial())
            {
                PathPoints = Path->PathPoints;
            }
        }
        while (!PathPoints.IsEmpty() && FVector::DistSquared2D(Position, PathPoints[0]) < FMath::Square(90.))
        {
            PathPoints.RemoveAt(0);
        }
        ApplyMovement(Player, ((PathPoints.IsEmpty() ? Destination : PathPoints[0]) - Position).GetSafeNormal2D());
    }

    void Fight(UWorld& World, APlayerController& Player, AGirlSaviorCharacter& Pawn)
    {
        const FVector Origin = Pawn.GetActorLocation();
        const AGirlSaviorEnemyCharacter* Target = nullptr;
        double DistanceSquared = TNumericLimits<double>::Max();
        for (const FRosterMember& Member : Roster)
        {
            const auto* Enemy = Member.Enemy.Get();
            if (!Member.bKilled && Enemy && Enemy->GetDamageReceiver()->IsAlive())
            {
                const double Distance = FVector::DistSquared2D(Origin, Enemy->GetActorLocation());
                if (Distance < DistanceSquared)
                {
                    Target = Enemy;
                    DistanceSquared = Distance;
                }
            }
        }
        if (!Target)
        {
            Finish(false, TEXT("setup_error"), TEXT("Surviving registered enemy disappeared"));
            return;
        }
        const FVector Contact = Target->GetActorLocation();
        FCollisionQueryParams Sight(SCENE_QUERY_STAT(FiniteSupportSight), false, &Pawn);
        Sight.AddIgnoredActor(Target);
        const bool bHasSight = !World.LineTraceTestByChannel(Origin, Contact, ECC_Visibility, Sight);
        if (!bHasSight || DistanceSquared > FMath::Square(FireRangeCm))
        {
            MoveToward(World, Player, Pawn, Contact);
        }
        else if (DistanceSquared < FMath::Square(RetreatRangeCm))
        {
            const FVector Away = (Origin - Contact).GetSafeNormal2D();
            const FVector Side = FVector::CrossProduct(Away, FVector::UpVector);
            const auto* Room = Storage.Get();
            const FVector Direction = Room->ContainsPoint(Origin + Away * 160.) ? Away
                : (Room->ContainsPoint(Origin + Side * 160.) ? Side : -Side);
            ApplyMovement(Player, Direction);
        }
        else
        {
            ApplyMovement(Player, FVector::ZeroVector);
        }
        FVector2D Aim = FVector2D::ZeroVector;
        int32 Width = 0;
        int32 Height = 0;
        Player.GetViewportSize(Width, Height);
        const bool bAimsAtTarget = bHasSight && Player.ProjectWorldLocationToScreen(Contact, Aim)
            && Aim.X >= 0. && Aim.X < Width && Aim.Y >= 0. && Aim.Y < Height;
        if (bAimsAtTarget)
        {
            Player.SetMouseLocation(FMath::RoundToInt(Aim.X), FMath::RoundToInt(Aim.Y));
        }
        const double Now = World.GetTimeSeconds();
        if (HeldKeys.Contains(EKeys::LeftMouseButton))
        {
            if (!bAimsAtTarget || Now >= ReleaseFireAt)
            {
                SetHeld(Player, EKeys::LeftMouseButton, false);
            }
        }
        else if (bAimsAtTarget && Now >= Pawn.GetFireComponent()->GetNextShotGameTime())
        {
            SetHeld(Player, EKeys::LeftMouseButton, true);
            ReleaseFireAt = Now + 0.30;
        }
    }

    bool IsMeasuring() const
    {
        const auto* CurrentEncounter = Encounter.Get();
        return StartedAt >= 0. || (CurrentEncounter && Storage.IsValid()
            && CurrentEncounter->GetPhysicalHeroRoom() == Storage.Get());
    }

    double Now() const { return FightWorld.IsValid() ? FightWorld->GetTimeSeconds() : 0.; }

    void RecordDamage(const FGirlSaviorDamageResult& Result)
    {
        if (Result.Outcome != EGirlSaviorDamageOutcome::Applied)
        {
            UE_LOG(LogFiniteSupportPlaythrough, Display,
                TEXT("9D FINITE BLOCK runId=%s time=%.6f outcome=%d delivery=%d attack=%lld"),
                *RunId.ToString(EGuidFormats::Digits), Now(), static_cast<int32>(Result.Outcome),
                static_cast<int32>(Result.Spec.Delivery), Result.Spec.AttackId);
            return;
        }
        if (!IsMeasuring())
        {
            bDamagedDuringApproach |= Result.HealthLost > 0. || Result.BarrierLost > 0.;
            return;
        }
        const double Lost = Result.HealthLost + Result.BarrierLost;
        if (Lost > 0.)
        {
            ++Hits;
            HealthLost += Result.HealthLost;
            BarrierLost += Result.BarrierLost;
            SupportBarrierLost += Result.SupportBarrierLost;
            UE_LOG(LogFiniteSupportPlaythrough, Display,
                TEXT("9D FINITE DAMAGE runId=%s time=%.6f source=%s delivery=%d attack=%lld healthLost=%.3f barrierLost=%.3f"),
                *RunId.ToString(EGuidFormats::Digits), Now(), *Result.Spec.SourceId.ToString(), static_cast<int32>(Result.Spec.Delivery),
                Result.Spec.AttackId, Result.HealthLost, Result.BarrierLost);
        }
    }

    void RecordShot(const FGirlSaviorWeaponShotCue& Cue)
    {
        if (StartedAt >= 0. && Cue.WeaponId == Selection.Weapon)
        {
            ++ShotGroups;
        }
    }

    void RecordDeath(const FGirlSaviorDamageResult&, TWeakObjectPtr<AGirlSaviorEnemyCharacter> Enemy)
    {
        if (auto* Member = Roster.FindByPredicate([Enemy](const FRosterMember& Candidate) { return Candidate.Enemy == Enemy; }))
        {
            Member->bKilled = true;
        }
    }

    void RecordWarning(AGirlSaviorEnemyCharacter& Enemy, const FGirlSaviorAttackCue& Cue)
    {
        if (Cue.Phase == EGirlSaviorEnemyAttackPhase::Preparation && IsMeasuring() && !Warnings.Contains(Cue.AttackId))
        {
            Warnings.Add(Cue.AttackId);
            UE_LOG(LogFiniteSupportPlaythrough, Display, TEXT("9D FINITE WARNING runId=%s time=%.6f attack=%lld enemy=%s role=%d"),
                *RunId.ToString(EGuidFormats::Digits), Now(), Cue.AttackId, *Enemy.GetName(), static_cast<int32>(Cue.Role));
        }
    }

    void RecordSupportCue(const FGirlSaviorSupportCue& Cue)
    {
        if (!IsMeasuring())
        {
            return;
        }
        const auto* Target = Cue.Target.Get();
        const FString Name = CueName(Cue.Kind);
        Cues.Add(FString::Printf(TEXT("{\"time\":%.6f,\"cue\":%s,\"target\":%s,\"index\":%d,\"contact\":%s}"),
            Now(), *JsonString(Name), *JsonString(Target ? Target->GetName() : FString()), Cue.SegmentIndex, *JsonVector(Cue.Contact)));
        if (Cue.Kind == EGirlSaviorSupportCue::LightningSegment || Cue.Kind == EGirlSaviorSupportCue::TurretShot
            || Cue.Kind == EGirlSaviorSupportCue::SealStarted || Cue.Kind == EGirlSaviorSupportCue::BarrierRefilled)
        {
            LastDistinctCueAt = Now();
        }
    }

    void Capture(const TCHAR* Stage) const
    {
        if (!CaptureDirectory.IsEmpty() && FightWorld.IsValid() && FightWorld->GetGameViewport())
        {
            const FString FileName = FString::Printf(TEXT("%s-%s-%s-%s-%s.png"), *Selection.Weapon.ToString(),
                *Selection.Heroines[0].ToString(), *Selection.Heroines[1].ToString(), *RunId.ToString(EGuidFormats::Digits), Stage);
            FScreenshotRequest::RequestScreenshot(CaptureDirectory / FileName, true, false);
        }
    }

    void InspectOverlap(UWorld& World, const AGirlSaviorPlayerController& Player, const AGirlSaviorCharacter& Pawn)
    {
        if (bCapturedOverlap || CaptureDirectory.IsEmpty())
        {
            return;
        }
        TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenters(&World);
        const auto* Presenter = Presenters ? *Presenters : nullptr;
        if (!Presenter || Presenter->GetActiveWarningCount() == 0)
        {
            return;
        }
        if (!bCapturedBusy)
        {
            bCapturedBusy = true;
            Capture(TEXT("Busy"));
            return;
        }
        const auto* HUD = Cast<AGirlSaviorCombatHUD>(Player.GetHUD());
        const auto* Vitals = HUD ? HUD->GetVitalsWidget() : nullptr;
        const auto* Feed = Vitals ? Vitals->GetLootFeedWidget() : nullptr;
        const double CueAge = World.GetTimeSeconds() - LastDistinctCueAt;
        if (Feed && Feed->IsVisible() && !Feed->GetEntries().IsEmpty() && CueAge <= 0.16)
        {
            bCapturedOverlap = true;
            UE_LOG(LogFiniteSupportPlaythrough, Display,
                TEXT("9D FINITE OVERLAP runId=%s time=%.6f warnings=%d feed=%d cueAge=%.6f supportBarrier=%.3f"),
                *RunId.ToString(EGuidFormats::Digits), World.GetTimeSeconds(), Presenter->GetActiveWarningCount(),
                Feed->GetEntries().Num(), CueAge, Pawn.GetDamageReceiver()->GetSupportBarrier());
            Capture(TEXT("Overlap"));
        }
    }

    void Tick(UWorld* World, ELevelTick, float)
    {
        if (!World || !GameInstance.IsValid() || World->GetGameInstance() != GameInstance.Get())
        {
            return;
        }
        if (FPlatformTime::Seconds() >= WallDeadline)
        {
            Finish(false, TEXT("setup_error"), TEXT("Finite fight exceeded wall deadline"));
            return;
        }
        if (auto* Camp = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()))
        {
            if (!bLaunched && Camp->GetPawn() && Camp->GetCurrentPage() == EGirlSaviorCampPage::Walking)
            {
                const TActorIterator<AGirlSaviorExpeditionTable> Table(World);
                if (Table && Table->GetCatalog())
                {
                    PrepareCamp(*Camp, **Table);
                }
            }
            return;
        }
        auto* Player = Cast<AGirlSaviorPlayerController>(World->GetFirstPlayerController());
        const TActorIterator<AGirlSaviorCombatEncounter> Encounters(World);
        auto* CurrentEncounter = Encounters ? *Encounters : nullptr;
        if (!bLaunched || !Player || !CurrentEncounter)
        {
            return;
        }
        if (CurrentEncounter->GetRunState() == EGirlSaviorRunState::Defeated)
        {
            Finish(StartedAt >= 0., TEXT("defeated"));
            return;
        }
        if (CurrentEncounter->GetRunState() == EGirlSaviorRunState::Recovery)
        {
            Finish(false, TEXT("setup_error"), CurrentEncounter->GetRecoveryMessage().ToString());
            return;
        }
        auto* Pawn = CurrentEncounter->GetHero();
        const auto* Route = CurrentEncounter->GetBoundExpeditionRoute();
        if (!Pawn || !Route)
        {
            return;
        }
        if (!FightWorld.IsValid())
        {
            if (!BindFight(*World, *Player, *CurrentEncounter, *Pawn, *Route))
            {
                Finish(false, TEXT("setup_error"), TEXT("Saved scene, expected roster, threshold or equipment failed validation"));
            }
            return;
        }
        if (StartedAt < 0.)
        {
            if (CurrentEncounter->GetPhysicalHeroRoom() != Storage.Get())
            {
                if (World->GetTimeSeconds() >= ApproachEndsAt)
                {
                    Finish(false, TEXT("setup_error"), TEXT("The player did not walk across the storage threshold"));
                }
                else if (Player->CanUseGameplayInput())
                {
                    MoveToward(*World, *Player, *Pawn, ApproachDestination);
                }
                return;
            }
            if (!StartAtThreshold(*World, *Pawn))
            {
                Finish(false, TEXT("setup_error"), TEXT("The threshold start requires full base vitals, 950 cm Torch and attack-enabled roster"));
                return;
            }
        }
        if (!Roster.ContainsByPredicate([](const FRosterMember& Member) { return !Member.bKilled; }))
        {
            Finish(ShotGroups > 0, TEXT("cleared"), ShotGroups > 0 ? FString() : TEXT("No player weapon shot was confirmed"));
            return;
        }
        if (World->GetTimeSeconds() - StartedAt >= FightLimitSeconds)
        {
            Finish(true, TEXT("timeout"));
            return;
        }
        const bool bOutsideRoom = CurrentEncounter->GetPhysicalHeroRoom() != Storage.Get();
        LeftStorage += bOutsideRoom && !bWasOutsideStorage ? 1 : 0;
        bWasOutsideStorage = bOutsideRoom;
        if (!Player->CanUseGameplayInput())
        {
            UWidgetBlueprintLibrary::SetFocusToGameViewport();
            return;
        }
        Fight(*World, *Player, *Pawn);
        if (IsRunning())
        {
            InspectOverlap(*World, *Player, *Pawn);
        }
    }

    TWeakObjectPtr<UGameInstance> GameInstance;
    const FSelection Selection;
    const double WallDeadline;
    TWeakObjectPtr<UWorld> FightWorld;
    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    TWeakObjectPtr<AGirlSaviorPlayerController> RoutePlayer;
    TWeakObjectPtr<AGirlSaviorCharacter> Hero;
    TWeakObjectPtr<AGirlSaviorCombatRoom> Storage;
    FDelegateHandle TickHandle;
    FGuid RunId;
    FString CaptureDirectory;
    TArray<FRosterMember> Roster;
    TArray<FString> RosterAtStart;
    TArray<FString> Cues;
    TSet<FKey> HeldKeys;
    TSet<int64> Warnings;
    TArray<FVector> PathPoints;
    FVector LastPathDestination = FVector::ZeroVector;
    FVector ApproachStart = FVector::ZeroVector;
    FVector ApproachDestination = FVector::ZeroVector;
    double NextPathAt = 0.;
    double ApproachEndsAt = 0.;
    double StartedAt = -1.;
    double ReleaseFireAt = 0.;
    double StartHealth = 0.;
    double StartBaseBarrier = 0.;
    double TorchRadius = 0.;
    double HealthLost = 0.;
    double BarrierLost = 0.;
    double SupportBarrierLost = 0.;
    double LastDistinctCueAt = -100.;
    int32 Hits = 0;
    int32 ShotGroups = 0;
    int32 LeftStorage = 0;
    bool bWasOutsideStorage = false;
    bool bLaunched = false;
    bool bCapturedBusy = false;
    bool bCapturedOverlap = false;
    bool bDamagedDuringApproach = false;
};

TUniquePtr<FFiniteFight> ActiveFight;
TWeakObjectPtr<UGameInstance> LastUsedGameInstance;
}

void Start(const TArray<FString>& Args, UWorld* World, bool bIsolatedProfile)
{
    if (Args.Num() != 4 || !bIsolatedProfile || !World || !World->GetGameInstance() || World->GetNetMode() != NM_Standalone
        || !World->GetMapName().EndsWith(TEXT("CampPrototype")))
    {
        UE_LOG(LogFiniteSupportPlaythrough, Display, TEXT("9D FINITE RESULT {\"valid\":false,\"outcome\":\"invalid_arguments\"}"));
        return;
    }
    const FSelection Selection{FName(*Args[1]), {FName(*Args[2]), FName(*Args[3])}};
    const auto IsValidHeroine = [](FName Id)
    {
        return Id.IsNone() || Id == TEXT("Liora") || Id == TEXT("Ida") || Id == TEXT("Saira");
    };
    if ((Selection.Weapon != Pistol && Selection.Weapon != Shotgun && Selection.Weapon != Rifle)
        || !IsValidHeroine(Selection.Heroines[0]) || !IsValidHeroine(Selection.Heroines[1])
        || (!Selection.Heroines[0].IsNone() && Selection.Heroines[0] == Selection.Heroines[1])
        || LastUsedGameInstance.Get() == World->GetGameInstance())
    {
        UE_LOG(LogFiniteSupportPlaythrough, Display, TEXT("9D FINITE RESULT {%s,\"valid\":false,\"outcome\":\"invalid_loadout_or_busy\"}"),
            *Selection.JsonFields());
        return;
    }
    LastUsedGameInstance = World->GetGameInstance();
    ActiveFight = MakeUnique<FFiniteFight>(*World, Selection);
}
}

#endif
