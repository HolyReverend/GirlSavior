#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/BoxComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Support/GirlSaviorHeroineDefinition.h"
#include "Support/GirlSaviorSupportAbilityDefinition.h"
#include "Support/GirlSaviorSupportRun.h"
#include "Support/GirlSaviorSupportTypes.h"
#include "Weapons/GirlSaviorFirearm.h"

struct FGirlSaviorCuePIEProbe
{
    static AGirlSaviorEnemyCharacter* SpawnEnemy(AGirlSaviorCombatEncounter& Encounter, FName Tag,
        const FVector& Position, float MaxHealth, UGirlSaviorEnemyDefinition* AuthoredDefinition = nullptr)
    {
        auto* Room = Encounter.FindRoomAt(Position);
        if (!Room || Room != Encounter.GetPhysicalHeroRoom() || Encounter.IsPointInSafeArea(Position))
        {
            return nullptr;
        }
        const FTransform Transform(Position);
        auto* Enemy = Encounter.GetWorld()->SpawnActorDeferred<AGirlSaviorEnemyCharacter>(
            AGirlSaviorEnemyCharacter::StaticClass(), Transform, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Enemy)
        {
            return nullptr;
        }
        Enemy->AutoPossessAI = EAutoPossessAI::Disabled;
        Enemy->Definition = AuthoredDefinition ? AuthoredDefinition : NewObject<UGirlSaviorEnemyDefinition>(Enemy);
        if (!AuthoredDefinition)
        {
            Enemy->Definition->Vitals.MaxHealth = MaxHealth;
        }
        Enemy->Tags.Add(Tag);
        Enemy->FinishSpawning(Transform);
        if (!Encounter.RegisterEnemy(*Enemy, Room, Room->RoomId, false, 0))
        {
            Enemy->Destroy();
            return nullptr;
        }
        Encounter.ActivateRegisteredEnemy(*Enemy);
        if (!AuthoredDefinition)
        {
            Enemy->GetAttackComponent()->SetComponentTickEnabled(false);
            Enemy->GetCharacterMovement()->DisableMovement();
        }
        return Enemy;
    }

    static AGirlSaviorEnemyCharacter* FindTaggedEnemy(AGirlSaviorCombatEncounter& Encounter, FName Tag)
    {
        for (auto* Enemy : Encounter.GetLivingEnemies())
        {
            if (Enemy->ActorHasTag(Tag))
            {
                return Enemy;
            }
        }
        return nullptr;
    }

    static bool SetUp(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero, const FString& HeroineName)
    {
        if (Encounter.GetSupportRun() || (HeroineName != TEXT("Ida") && HeroineName != TEXT("Liora")))
        {
            return false;
        }
        const auto* Heroine = LoadObject<UGirlSaviorHeroineDefinition>(nullptr,
            *FString::Printf(TEXT("/Game/Data/DataAssets/Camp/DA_Heroine_%s.DA_Heroine_%s"), *HeroineName, *HeroineName));
        if (!Heroine)
        {
            return false;
        }
        Encounter.CancelReservation(TEXT("support-cue-probe"));
        Encounter.bWavesEnabled = false;
        for (auto* Enemy : Encounter.GetLivingEnemies())
        {
            Enemy->Destroy();
        }
        if (HeroineName == TEXT("Liora"))
        {
            const FVector Origin = Hero.GetActorLocation();
            if (!SpawnEnemy(Encounter, TEXT("CueA"), Origin + FVector(220, 0, 0), 200.f)
                || !SpawnEnemy(Encounter, TEXT("CueB"), Origin + FVector(280, 60, 0), 200.f))
            {
                return false;
            }
        }
        FGirlSaviorResolvedSupportSlot Slot;
        Slot.SlotIndex = 0;
        Slot.Heroine = Heroine;
        Slot.ActiveAbility = Heroine->ActiveAbility.Get();
        Slot.PassiveAbility = Heroine->PassiveAbility.Get();
        const TArray<FGirlSaviorResolvedSupportSlot> Slots{Slot};
        auto* Run = NewObject<UGirlSaviorSupportRun>(&Encounter);
        FText Error;
        if (!Run->ConfigureSlots(Slots, Error) || !Run->Attach(Hero, Error))
        {
            UE_LOG(LogTemp, Error, TEXT("9C support attach failed: %s"), *Error.ToString());
            return false;
        }
        if (HeroineName == TEXT("Liora"))
        {
            Run->GetMutableAbility(0).CooldownEndsAt = Encounter.GetWorld()->GetTimeSeconds() + 3600.;
        }
        Encounter.SupportRun = Run;
        Run->OnChanged.AddWeakLambda(&Encounter, [&Encounter] { Encounter.OnSupportChanged.Broadcast(); });
        Run->OnCue.AddWeakLambda(&Encounter, [&Encounter](const FGirlSaviorSupportCue& Cue)
        {
            FString Target = TEXT("-");
            if (const auto* Victim = Cue.Target.Get(); Victim && !Victim->Tags.IsEmpty())
            {
                Target = Victim->Tags.Last().ToString();
            }
            UE_LOG(LogTemp, Display, TEXT("9C cue t=%.6f kind=%d index=%d target=%s origin=%s contact=%s"),
                Encounter.GetWorld()->GetTimeSeconds(), int32(Cue.Kind), Cue.SegmentIndex, *Target,
                *Cue.Origin.ToCompactString(), *Cue.Contact.ToCompactString());
            Encounter.OnSupportCue.Broadcast(Cue);
        });
        Hero.GetFireComponent()->OnWeaponShot.AddWeakLambda(&Hero, [&Hero](const FGirlSaviorWeaponShotCue& Cue)
        {
            UE_LOG(LogTemp, Display, TEXT("9C shot t=%.6f weapon=%s group=%lld"),
                Hero.GetWorld()->GetTimeSeconds(), *Cue.WeaponId.ToString(), Cue.ShotGroupId);
        });
        Encounter.OnSupportChanged.Broadcast();
        UE_LOG(LogTemp, Display, TEXT("9C setup %s origin=%s"), *HeroineName, *Hero.GetActorLocation().ToCompactString());
        return true;
    }

    static bool SpawnThreat(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
        const TArray<FString>& Args)
    {
        const FString& Role = Args[1];
        if (Role != TEXT("Shooter") && Role != TEXT("Charger"))
        {
            return false;
        }
        auto* Definition = LoadObject<UGirlSaviorEnemyDefinition>(nullptr,
            *FString::Printf(TEXT("/Game/Data/DataAssets/Combat/DA_Enemy%s.DA_Enemy%s"), *Role, *Role));
        if (!Definition)
        {
            return false;
        }
        const FVector Origin = Hero.GetActorLocation();
        const double DistanceCm = Role == TEXT("Charger")
            ? (Definition->Charger.MinRange + Definition->Charger.MaxRange) * 0.5
            : FMath::Min(400., static_cast<double>(Definition->Shooter.Range) * 0.75);
        const FVector Directions[] = {{0, 1, 0}, {-1, 0, 0}, {1, 0, 0}, {0, -1, 0},
            {-1, 1, 0}, {1, 1, 0}, {-1, -1, 0}, {1, -1, 0}};
        for (int32 Index = 0; Index < (Args.Num() == 4 ? 1 : UE_ARRAY_COUNT(Directions)); ++Index)
        {
            const FVector Offset = Args.Num() == 4 ? FVector(FCString::Atod(*Args[2]), FCString::Atod(*Args[3]), 0.)
                : Directions[Index].GetSafeNormal() * DistanceCm;
            auto* Enemy = SpawnEnemy(Encounter, FName(*Role), Origin + Offset, 0.f, Definition);
            if (!Enemy)
            {
                continue;
            }
            auto* Attack = Enemy->GetAttackComponent();
            if (Attack->CanThreatenFrom(Enemy->GetActorLocation(), Hero))
            {
                Enemy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                UE_LOG(LogTemp, Display, TEXT("9C threat role=%s offset=%s"), *Role, *Offset.ToCompactString());
                return true;
            }
            Enemy->Destroy();
        }
        return false;
    }

    static void Snapshot(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCombatFeedbackPresenter* Presenter,
        const FString& Label)
    {
        auto* Hero = Encounter.GetHero();
        const auto* Fire = Hero ? Hero->GetFireComponent() : nullptr;
        const auto* Support = Encounter.GetSupportRun();
        const auto Abilities = Support ? Support->GetAbilities() : TConstArrayView<FGirlSaviorSupportAbilityState>();
        const double Now = Encounter.GetWorld()->GetTimeSeconds();
        if (!Presenter)
        {
            UE_LOG(LogTemp, Error, TEXT("9C snapshot %s has no presenter"), *Label);
            return;
        }
        using EVisual = EGirlSaviorSupportVisual;
        int32 Fading = 0;
        bool bCollisionFree = true;
        const auto CheckNoCollision = [&bCollisionFree](const UStaticMeshComponent* Prop)
        {
            if (IsValid(Prop))
            {
                bCollisionFree &= Prop->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Prop->GetGenerateOverlapEvents();
            }
        };
        for (const auto* Prop : {Presenter->IdaAcceleratorBody.Get(), Presenter->IdaAcceleratorPiston.Get(),
            Presenter->RuneTurretBase.Get(), Presenter->RuneTurretHead.Get(), Presenter->RuneTurretBarrel.Get()})
        {
            CheckNoCollision(Prop);
        }
        for (const auto& Entry : Presenter->SlowedSupportTargets)
        {
            const auto* Enemy = Entry.Key.Get();
            const bool bFading = Entry.Value.FadeEndsAt > Now;
            Fading += bFading;
            UE_LOG(LogTemp, Display, TEXT("9C mark %s t=%.6f target=%s visible=%d fading=%d ends=%.6f"), *Label,
                Now, *GetNameSafe(Enemy), Entry.Value.Component.IsValid(), bFading, Entry.Value.FadeEndsAt);
        }
        for (const auto& Round : Presenter->TurretRounds)
        {
            CheckNoCollision(Round.Mesh.Get());
            UE_LOG(LogTemp, Display, TEXT("9C round %s t=%.6f visible=%d launched=%.6f arrives=%.6f muzzle=%s contact=%s"),
                *Label, Now, Round.Mesh.IsValid(), Round.LaunchedAt, Round.ArrivesAt,
                *Round.Muzzle.ToCompactString(), *Round.Contact.ToCompactString());
        }
        const auto Visible = [](const UStaticMeshComponent* Prop) { return IsValid(Prop) && Prop->IsVisible(); };
        UE_LOG(LogTemp, Display, TEXT("9C sample %s t=%.6f weapon=%s weaponVisible=%d accelerator=%d piston=%d")
            TEXT(" pistonAt=%.6f shotGroup=%lld steamAt=%.6f turret=%d turretHead=%d roundCount=%d shotAt=%.6f")
            TEXT(" marks=%d fading=%d slowSpawns=%d lightningSpawns=%d turretSpawns=%d roundSpawns=%d sound=%d")
            TEXT(" warning=%d ring=%d seal=%d collisionFree=%d lines=%d readyAt=%.6f activeUntil=%.6f hero=%s"),
            *Label, Now, Fire ? *Fire->GetWeaponSlotId(Fire->GetActiveWeaponSlot()).ToString() : TEXT("-"),
            Visible(Presenter->Weapon), Visible(Presenter->IdaAcceleratorBody), Visible(Presenter->IdaAcceleratorPiston),
            Presenter->LastOverdrivePistonAt, Presenter->LastOverdriveShotGroup, Presenter->LastOverdriveCue,
            Visible(Presenter->RuneTurretBase), Visible(Presenter->RuneTurretHead), Presenter->TurretRounds.Num(),
            Presenter->LastTurretPropShotAt, Presenter->SlowedSupportTargets.Num(), Fading,
            Presenter->GetSupportVisualCount(EVisual::StaticTrace), Presenter->GetSupportVisualCount(EVisual::ChainLightning),
            Presenter->GetSupportVisualCount(EVisual::RuneTurret), Presenter->GetSupportVisualCount(EVisual::RuneTurretShot),
            Presenter->GetCueCount(EGirlSaviorFeedbackCue::TurretShot), Presenter->GetActiveWarningCount(),
            Presenter->BarrierVisual.IsValid(), Presenter->SealVisual.IsValid(), bCollisionFree,
            Presenter->Lines ? Presenter->Lines->BatchedLines.Num() : 0,
            !Abilities.IsEmpty() ? Abilities[0].CooldownEndsAt : 0.,
            !Abilities.IsEmpty() ? Abilities[0].ActiveEndsAt : 0.,
            Hero ? *Hero->GetActorLocation().ToCompactString() : TEXT("-"));
        if (IsValid(Presenter->RuneTurretHead))
        {
            UE_LOG(LogTemp, Display, TEXT("9C head %s t=%.6f position=%s facing=%s"), *Label, Now,
                *Presenter->RuneTurretHead->GetComponentLocation().ToCompactString(),
                *Presenter->RuneTurretHead->GetForwardVector().ToCompactString());
        }
        if (IsValid(Presenter->IdaAcceleratorPiston))
        {
            UE_LOG(LogTemp, Display, TEXT("9C piston %s t=%.6f relative=%s world=%s attachedToWeapon=%d"), *Label, Now,
                *Presenter->IdaAcceleratorPiston->GetRelativeLocation().ToCompactString(),
                *Presenter->IdaAcceleratorPiston->GetComponentLocation().ToCompactString(),
                Presenter->IdaAcceleratorPiston->GetAttachParent() == Presenter->Weapon.Get());
        }
    }

    static void Run(const TArray<FString>& Args, UWorld* World)
    {
        if (!World || World->WorldType != EWorldType::PIE || Args.IsEmpty()
            || !World->GetPackage()->GetName().EndsWith(TEXT("CombatPrototypeRoute")))
        {
            return;
        }
        TActorIterator<AGirlSaviorCombatEncounter> Encounters(World);
        if (!Encounters)
        {
            return;
        }
        auto& Encounter = **Encounters;
        auto* Hero = Encounter.GetHero();
        TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenters(World);
        auto* Presenter = Presenters ? *Presenters : nullptr;
        const FString& Action = Args[0];
        if (Action == TEXT("Snapshot") && Args.Num() == 2)
        {
            Snapshot(Encounter, Presenter, Args[1]);
            return;
        }
        if (!Hero || Encounter.GetRunState() != EGirlSaviorRunState::Active)
        {
            return;
        }
        bool bSucceeded = true;
        if (Action == TEXT("Setup") && Args.Num() == 2)
        {
            bSucceeded = SetUp(Encounter, *Hero, Args[1]);
        }
        else if (Action == TEXT("MissingMeshes"))
        {
            bSucceeded = IsValid(Presenter);
            if (bSucceeded)
            {
                Presenter->IdaPropBoxMesh = nullptr;
                Presenter->IdaPropCylinderMesh = nullptr;
                Presenter->IdaTurretRoundMesh = nullptr;
            }
        }
        else if (Action == TEXT("Target"))
        {
            bSucceeded = !FindTaggedEnemy(Encounter, TEXT("CueTurret"))
                && SpawnEnemy(Encounter, TEXT("CueTurret"), Hero->GetActorLocation() + FVector(200, 0, 0), 200.f);
        }
        else if (Action == TEXT("TargetAway") || Action == TEXT("TargetBack"))
        {
            auto* Target = FindTaggedEnemy(Encounter, TEXT("CueTurret"));
            const double DeltaY = Action == TEXT("TargetAway") ? 1400. : -1400.;
            bSucceeded = Target && Target->SetActorLocation(Target->GetActorLocation() + FVector(0, DeltaY, 0),
                false, nullptr, ETeleportType::TeleportPhysics);
        }
        else if (Action == TEXT("ArmLightning"))
        {
            auto* Support = Encounter.SupportRun.Get();
            bSucceeded = Support && !Support->GetAbilities().IsEmpty() && Support->GetAbilities()[0].Active
                && Support->GetAbilities()[0].Active->AbilityId == FName(TEXT("ChainLightning"))
                && SpawnEnemy(Encounter, TEXT("CueLethal"), Hero->GetActorLocation() + FVector(95, -60, 0), 6.f);
            if (bSucceeded)
            {
                Support->GetMutableAbility(0).CooldownEndsAt = World->GetTimeSeconds();
            }
        }
        else if (Action == TEXT("Threat") && (Args.Num() == 2 || Args.Num() == 4))
        {
            bSucceeded = SpawnThreat(Encounter, *Hero, Args);
        }
        else if (Action == TEXT("NextRoom"))
        {
            auto* Current = Encounter.GetPhysicalHeroRoom();
            const int32 CurrentIndex = Encounter.Rooms.IndexOfByKey(Current);
            const int32 NextIndex = CurrentIndex + 1;
            bSucceeded = CurrentIndex != INDEX_NONE && Encounter.Rooms.IsValidIndex(NextIndex)
                && IsValid(Encounter.Rooms[NextIndex]) && IsValid(Encounter.Rooms[NextIndex]->Volume);
            if (bSucceeded)
            {
                FVector Destination = Encounter.Rooms[NextIndex]->Volume->GetComponentLocation();
                Destination.Z = Hero->GetActorLocation().Z;
                bSucceeded = Hero->SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
            }
        }
        else if (Action == TEXT("HideWeapon") || Action == TEXT("ShowWeapon"))
        {
            bSucceeded = Presenter && IsValid(Presenter->Weapon);
            if (bSucceeded)
            {
                Presenter->Weapon->SetVisibility(Action == TEXT("ShowWeapon"));
            }
        }
        else if (Action == TEXT("LatePresenter"))
        {
            bSucceeded = false;
            if (Presenter)
            {
                const FTransform Transform = Presenter->GetActorTransform();
                auto* Replacement = World->SpawnActorDeferred<AGirlSaviorCombatFeedbackPresenter>(
                    Presenter->GetClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                if (Replacement && Presenter->Destroy())
                {
                    Replacement->Encounter = &Encounter;
                    Replacement->FinishSpawning(Transform);
                    bSucceeded = Replacement->bAttached;
                }
                else if (Replacement)
                {
                    Replacement->Destroy();
                }
            }
        }
        else if (Action == TEXT("RetireA") || Action == TEXT("RetireThreat"))
        {
            auto* Enemy = FindTaggedEnemy(Encounter, Action == TEXT("RetireA") ? TEXT("CueA") : TEXT("Charger"));
            bSucceeded = Enemy && Enemy->Destroy();
        }
        else if (Action == TEXT("Saturation"))
        {
            auto* Volume = World->SpawnActor<APostProcessVolume>();
            bSucceeded = IsValid(Volume);
            if (Volume)
            {
                Volume->bUnbound = true;
                Volume->Priority = 10000.f;
                Volume->BlendWeight = 1.f;
                Volume->Settings.bOverride_ColorSaturation = true;
                Volume->Settings.ColorSaturation = FVector4(0.1, 0.1, 0.1, 1.);
            }
        }
        else
        {
            bSucceeded = false;
        }
        UE_LOG(LogTemp, Display, TEXT("9C action %s success=%d t=%.6f"), *Action, bSucceeded, World->GetTimeSeconds());
    }
};

static FAutoConsoleCommandWithWorldAndArgs SupportCueProbe(TEXT("GirlSavior.TestSupportCues"),
    TEXT("Observe real support events and props in a disposable CombatPrototypeRoute PIE session."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FGirlSaviorCuePIEProbe::Run));

#endif
