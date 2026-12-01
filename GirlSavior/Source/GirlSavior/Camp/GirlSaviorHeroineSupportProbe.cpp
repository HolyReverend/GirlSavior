#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Blueprint/WidgetBlueprintLibrary.h"

#include "Camp/GirlSaviorCampPlayerController.h"
#include "Camp/GirlSaviorCampWidgets.h"
#include "Camp/GirlSaviorExpeditionTable.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/BoxComponent.h"
#include "Components/Button.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatHUD.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Encounters/GirlSaviorCombatWidgets.h"
#include "Encounters/GirlSaviorLootFeedWidget.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Feedback/GirlSaviorCombatFeedbackPresenter.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/UObjectIterator.h"
#include "Support/GirlSaviorSupportRun.h"
#include "UnrealClient.h"
#include "Weapons/GirlSaviorFirearm.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace GirlSavior::FiniteSupportPlaythrough
{
void Start(const TArray<FString>& Args, UWorld* World, bool bIsolatedProfile);
}
#endif

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogHeroineSupportPlaythrough, Log, All);

class FHeroineSupportPlaythrough
{
public:
    FHeroineSupportPlaythrough(UWorld& World, int32 Count)
        : GameInstance(World.GetGameInstance()), ExpectedCount(Count), Deadline(FPlatformTime::Seconds() + 45.)
        , bStressVisuals(FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorSupportStress")))
    {
        TickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FHeroineSupportPlaythrough::Tick);
    }

    ~FHeroineSupportPlaythrough() { Stop(); }

private:
    void Stop()
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        if (Encounter.IsValid())
        {
            Encounter->OnSupportCue.RemoveAll(this);
        }
    }

    void Finish(bool bPassed, const TCHAR* Reason)
    {
        Stop();
        UE_LOG(LogHeroineSupportPlaythrough, Display, TEXT("HEROINE SUPPORT RESULT %s count=%d %s"),
            bPassed ? TEXT("PASS") : TEXT("FAIL"), ExpectedCount, Reason);
        if (FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorSupportAutoExit")))
        {
            FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
        }
    }

    void Capture(const TCHAR* Stage) const
    {
        if (const UWorld* World = Encounter.IsValid() ? Encounter->GetWorld() : GameInstance->GetWorld())
        {
            if (World->GetGameViewport())
            {
                FString Directory;
                if (FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorSupportCaptureDir="), Directory))
                {
                    FScreenshotRequest::RequestScreenshot(Directory / FString::Printf(TEXT("%d-%s.png"), ExpectedCount, Stage),
                        true, false);
                }
            }
        }
    }

    void OnCue(const FGirlSaviorSupportCue& Cue)
    {
        ObservedCues.Add(Cue.Kind);
        UE_LOG(LogHeroineSupportPlaythrough, Display, TEXT("Support cue count=%d kind=%d"), ExpectedCount, int32(Cue.Kind));
    }

    void SeedWarningAndLootFixture(UWorld& World, AGirlSaviorCharacter& Hero)
    {
        auto& Loot = Encounter->GetExpeditionLoot();
        const FName Materials[] = {TEXT("PracticeStone"), TEXT("EmberCrystal"), TEXT("HardenedCore"),
            TEXT("EchoThread"), TEXT("ResonancePrism")};
        for (const FName Material : Materials)
        {
            Loot.TryGrantFeedFixtureMaterials({{Material, 1}});
        }
        const auto Enemies = Encounter->GetLivingEnemies();
        const FVector Floor = Hero.GetActorLocation() - FVector(0, 0, Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 3);
        for (int32 Index = 0; Index < FMath::Min(2, Enemies.Num()); ++Index)
        {
            auto* Enemy = Enemies[Index];
            if (!IsValid(Enemy))
            {
                continue;
            }
            FGirlSaviorAttackCue Cue;
            Cue.AttackId = Encounter->AllocateAttackId();
            Cue.Role = Index == 0 ? EGirlSaviorEnemyRole::Charger : EGirlSaviorEnemyRole::Shooter;
            Cue.Phase = EGirlSaviorEnemyAttackPhase::Preparation;
            Cue.PhaseStart = World.GetTimeSeconds();
            Cue.PhaseEnd = Cue.PhaseStart + 2.3;
            Cue.bLocked = true;
            Cue.Origin = Enemy->GetActorLocation();
            Cue.FloorStart = Floor + FVector(-190, Index == 0 ? 36 : -108, 0);
            Cue.FloorEnd = Floor + FVector(190, Index == 0 ? 36 : -108, 0);
            Cue.Direction = FVector::ForwardVector;
            Cue.HalfWidth = 45.f;
            Enemy->GetAttackComponent()->OnNativeAttackCue.Broadcast(*Enemy, Cue);
        }
    }

    void EmitWeaponDischargeFixture(AGirlSaviorCharacter& Hero)
    {
        FGirlSaviorWeaponShotCue Cue;
        Cue.WeaponId = TEXT("Pistol");
        Cue.ShotGroupId = Encounter->AllocateAttackId();
        Cue.Origin = Hero.GetActorLocation();
        Cue.AimDirection = Hero.GetActorForwardVector();
        Hero.GetFireComponent()->OnWeaponShot.Broadcast(Cue);
    }

    void RepeatVisibleBurstForCapture(AGirlSaviorCharacter& Hero)
    {
        auto* World = Hero.GetWorld();
        UGameplayStatics::SetGlobalTimeDilation(World, 0.20f);
        CaptureReadyAt = FPlatformTime::Seconds() + 0.12;
        const FVector Start = Hero.GetActorLocation() + FVector(35, 15, 28);
        const FVector End = Start + FVector(175, -65, -10);
        if (ExpectedCount == 1)
        {
            for (auto* Enemy : Encounter->GetLivingEnemies())
            {
                if (IsValid(Enemy) && Enemy->GetDamageReceiver()->IsAlive()
                    && Encounter->GetCurrentRoom() && Encounter->GetCurrentRoom()->ContainsPoint(End))
                {
                    Enemy->SetActorLocation(End, false, nullptr, ETeleportType::TeleportPhysics);
                    Encounter->OnSupportCue.Broadcast({EGirlSaviorSupportCue::SlowStarted,
                        FVector::ZeroVector, FVector::ZeroVector, Enemy});
                    break;
                }
            }
            Encounter->OnSupportCue.Broadcast({EGirlSaviorSupportCue::LightningSegment, Start, End});
        }
        else
        {
            Encounter->OnSupportCue.Broadcast({EGirlSaviorSupportCue::TurretShot, Start, End});
            EmitWeaponDischargeFixture(Hero);
        }
    }

    bool CheckStressVisuals(UWorld& World, const AGirlSaviorCharacter& Hero)
    {
        const auto* Player = Cast<APlayerController>(Hero.GetController());
        const auto* CombatHUD = Player ? Cast<AGirlSaviorCombatHUD>(Player->GetHUD()) : nullptr;
        const auto* Vitals = CombatHUD ? CombatHUD->GetVitalsWidget() : nullptr;
        const auto* Feed = Vitals ? Vitals->GetLootFeedWidget() : nullptr;
        const TActorIterator<AGirlSaviorCombatFeedbackPresenter> Presenters(&World);
        const auto* Presenter = Presenters ? *Presenters : nullptr;
        if (!Feed || !Presenter || Feed->GetEntries().Num() != 5 || Presenter->GetActiveWarningCount() < 2)
        {
            return false;
        }
        using E = EGirlSaviorSupportVisual;
        const auto Spawned = [Presenter](E Visual) { return Presenter->GetSupportVisualCount(Visual) > 0; };
        const bool bNiagaraRendered = ExpectedCount == 1
            ? Spawned(E::StaticTrace) && Spawned(E::ChainLightning)
            : Spawned(E::MechanismOverdrive) && Spawned(E::RuneTurret) && Spawned(E::RuneTurretShot)
                && Spawned(E::TravelersBarrier) && Spawned(E::TravelersBarrierDepleted) && Spawned(E::GuardianSeal)
                && Presenter->RuneTurretShotSound && Presenter->GetCueCount(EGirlSaviorFeedbackCue::TurretShot) > 0;
        if (bNiagaraRendered && CaptureReadyAt > 0. && FPlatformTime::Seconds() >= CaptureReadyAt)
        {
            UE_LOG(LogHeroineSupportPlaythrough, Display, TEXT("Support stress overlap count=%d feed=%d warnings=%d"),
                ExpectedCount, Feed->GetEntries().Num(), Presenter->GetActiveWarningCount());
            for (TObjectIterator<UNiagaraComponent> It; It; ++It)
            {
                const auto* Asset = It->GetAsset();
                if (It->GetWorld() == &World && IsValid(Asset) && Asset->GetName().StartsWith(TEXT("NS_Support")))
                {
                    int32 ActiveEmitters = 0, Emitters = 0, Particles = 0;
                    It->GatherDebugHudStats(ActiveEmitters, Emitters, Particles);
                    UE_LOG(LogHeroineSupportPlaythrough, Display,
                        TEXT("Visible cue audit: %s activeEmitters=%d total=%d particles=%d recent=%d pos=%s"),
                        *Asset->GetName(), ActiveEmitters, Emitters, Particles, It->WasRecentlyRendered(),
                        *It->GetComponentLocation().ToCompactString());
                }
            }
        }
        return bNiagaraRendered;
    }

    void Tick(UWorld* World, ELevelTick, float)
    {
        if (!World || World->GetGameInstance() != GameInstance.Get())
        {
            return;
        }
        if (FPlatformTime::Seconds() > Deadline)
        {
            Finish(false, TEXT("timed out before completing the scenario"));
            return;
        }
        if (auto* Controller = Cast<AGirlSaviorCampPlayerController>(World->GetFirstPlayerController()))
        {
            if (!Controller->GetPawn() || bLaunched)
            {
                return;
            }
            if (!bPrepared)
            {
                const TActorIterator<AGirlSaviorExpeditionTable> Table(World);
                if (!Table || !Table->GetCatalog())
                {
                    return;
                }
                Controller->SetAllowBackgroundViewportInputForTest(true);
                UWidgetBlueprintLibrary::SetFocusToGameViewport();
                Table->Interact(*Controller);
                if (Controller->GetCurrentPage() != EGirlSaviorCampPage::Missions)
                {
                    return;
                }
                Controller->OpenPreparationPage();
                if (ExpectedCount == 1)
                {
                    Controller->AssignSupportSlot(1, TEXT("StaticTrace"));
                }
                if (ExpectedCount == 2)
                {
                    TArray<UUserWidget*> Panels;
                    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, UGirlSaviorCampPreparationWidget::StaticClass());
                    UUserWidget** CurrentPanel = Panels.FindByPredicate([Controller](const UUserWidget* Widget)
                    {
                        return Widget == Controller->GetModalWidget();
                    });
                    UUserWidget* Panel = CurrentPanel ? *CurrentPanel : nullptr;
                    UFunction* Toggle = Panel ? Panel->FindFunction(TEXT("RequestAbility")) : nullptr;
                    if (!Toggle || !Toggle->HasAnyFunctionFlags(FUNC_BlueprintCallable) || Toggle->ParmsSize != sizeof(FName))
                    {
                        Finish(false, TEXT("Camp preparation does not expose its Blueprint ability toggle"));
                        return;
                    }
                    FName First(TEXT("MechanismOverdrive"));
                    const FName Second(TEXT("TravelersBarrier"));
                    const auto HasSlots = [&](FName SlotOne, FName SlotTwo)
                    {
                        const auto Slots = Controller->GetDraft().GetAbilityIds();
                        return Slots.Num() == 2 && Slots[0] == SlotOne && Slots[1] == SlotTwo;
                    };
                    Controller->AssignSupportSlot(1, Second);
                    Panel->ProcessEvent(Toggle, &First);
                    if (!HasSlots(First, Second))
                    {
                        Finish(false, TEXT("Blueprint toggle did not fill the empty first slot"));
                        return;
                    }
                    Panel->ProcessEvent(Toggle, &First);
                    if (!HasSlots(NAME_None, Second))
                    {
                        Finish(false, TEXT("Blueprint removal changed the second slot"));
                        return;
                    }
                    Panel->ProcessEvent(Toggle, &First);
                }
                bPrepared = true;
                Capture(TEXT("Camp"));
                return;
            }
            const auto* Panel = Cast<UGirlSaviorCampPreparationWidget>(Controller->GetModalWidget());
            auto* Button = Panel ? Panel->GetLaunchButton() : nullptr;
            if (!Button || !Button->GetIsEnabled())
            {
                Finish(false, TEXT("Table launch is unavailable"));
                return;
            }
            bLaunched = true;
            Button->OnClicked.Broadcast();
            return;
        }

        const TActorIterator<AGirlSaviorCombatEncounter> Search(World);
        auto* CurrentEncounter = Search ? *Search : nullptr;
        auto* Hero = CurrentEncounter ? CurrentEncounter->GetHero() : nullptr;
        if (!Hero || !CurrentEncounter->IsCampOrigin())
        {
            return;
        }
        if (World->GetTimeSeconds() < 1.25)
        {
            return;
        }
        if (!Encounter.IsValid())
        {
            Encounter = CurrentEncounter;
            Encounter->OnSupportCue.AddRaw(this, &FHeroineSupportPlaythrough::OnCue);
            const auto* Support = Encounter->GetSupportRun();
            if ((Support ? Support->GetAbilities().Num() : 0) != ExpectedCount)
            {
                Finish(false, TEXT("destination received a mismatched support selection"));
                return;
            }
            if (ExpectedCount == 1 && Support->GetAbilities()[0].SlotIndex != 1)
            {
                Finish(false, TEXT("an empty first slot was compacted"));
                return;
            }
            const auto* Route = Encounter->GetBoundExpeditionRoute();
            const auto* Entry = Route ? Route->GetEntryRoom() : nullptr;
            if (!Entry || !Entry->Volume)
            {
                Finish(false, TEXT("representative route has no entry room"));
                return;
            }
            FVector Location = Entry->Volume->GetComponentLocation();
            Location.Z = Hero->GetActorLocation().Z;
            if (bStressVisuals && ExpectedCount == 1)
            {
                const FVector VisibleTarget = Location + FVector(150, 55, 0);
                for (auto* Enemy : Encounter->GetLivingEnemies())
                {
                    if (IsValid(Enemy) && Entry->ContainsPoint(Enemy->GetActorLocation())
                        && Entry->ContainsPoint(VisibleTarget) && !Encounter->IsPointInSafeArea(VisibleTarget))
                    {
                        Enemy->SetActorLocation(VisibleTarget, false, nullptr, ETeleportType::TeleportPhysics);
                        break;
                    }
                }
            }
            Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
            return;
        }
        if (Encounter->GetRunState() != EGirlSaviorRunState::Active)
        {
            return;
        }
        if (!bStimulated && (ExpectedCount == 0 || !Encounter->GetLivingEnemies().IsEmpty()))
        {
            bStimulated = true;
            if (bStressVisuals && ExpectedCount > 0)
            {
                if (ExpectedCount == 2)
                {
                    const auto* Room = Encounter->GetCurrentRoom();
                    const FVector AwayFromTurret = Hero->GetActorLocation() + FVector(0, -115, 0);
                    if (Room && Room->ContainsPoint(AwayFromTurret) && !Encounter->IsPointInSafeArea(AwayFromTurret))
                    {
                        Hero->SetActorLocation(AwayFromTurret, false, nullptr, ETeleportType::TeleportPhysics);
                    }
                }
                SeedWarningAndLootFixture(*World, *Hero);
            }
            if (ExpectedCount == 1)
            {
                for (auto* Enemy : Encounter->GetLivingEnemies())
                {
                    if (!Enemy || !Enemy->GetDamageReceiver()->IsAlive())
                    {
                        continue;
                    }
                    FGirlSaviorDamageSpec Spec;
                    Spec.Physical = 1.f;
                    Spec.SourceFaction = EGirlSaviorFaction::Hero;
                    Spec.SourceId = TEXT("Hero.Pistol");
                    Spec.WeaponId = TEXT("Pistol");
                    Spec.ShotGroupId = 1;
                    Spec.Instigator = Hero;
                    Spec.Origin = Hero->GetActorLocation();
                    Encounter->NotifyHeroWeaponDamage(Enemy, Enemy->GetDamageReceiver()->ResolveDamage(Spec));
                    if (ObservedCues.Contains(EGirlSaviorSupportCue::SlowStarted))
                    {
                        break;
                    }
                }
            }
            if (ExpectedCount == 2)
            {
                auto* Receiver = Hero->GetDamageReceiver();
                bPassiveCadenceAndBarrier = FMath::IsNearlyEqual(Hero->GetFireComponent()->GetEffectiveShotsPerSecond(), 4.24, 0.01)
                    && Receiver->GetSupportBarrierCapacity() > 0.;
                FGirlSaviorDamageSpec Spec;
                Spec.Magical = Receiver->GetMaxHealth() * 0.50 + Receiver->GetBarrier();
                Spec.Delivery = EGirlSaviorDamageDelivery::Area;
                Spec.Origin = Hero->GetActorLocation();
                Receiver->ResolveDamage(Spec);
            }
        }
        const bool bReady = bStimulated && (ExpectedCount == 0
            || (ExpectedCount == 1 && ObservedCues.Contains(EGirlSaviorSupportCue::SlowStarted)
                && ObservedCues.Contains(EGirlSaviorSupportCue::LightningSegment))
            || (ExpectedCount == 2 && bPassiveCadenceAndBarrier && ObservedCues.Contains(EGirlSaviorSupportCue::TurretShot)
                && ObservedCues.Contains(EGirlSaviorSupportCue::SealStarted)));
        if (bReady && bStressVisuals && ExpectedCount == 2 && !bWeaponCueEmitted)
        {
            EmitWeaponDischargeFixture(*Hero);
            bWeaponCueEmitted = true;
            return;
        }
        if (bReady && !bCaptured && (!bStressVisuals || CheckStressVisuals(*World, *Hero)))
        {
            if (bStressVisuals && CaptureReadyAt == 0.)
            {
                RepeatVisibleBurstForCapture(*Hero);
                return;
            }
            if (FPlatformTime::Seconds() < CaptureReadyAt)
            {
                return;
            }
            Capture(TEXT("Combat"));
            bCaptured = true;
        }
        else if (bCaptured)
        {
            if (bStressVisuals)
            {
                UGameplayStatics::SetGlobalTimeDilation(World, 1.f);
            }
            Finish(true, TEXT("matched Camp slots and the expected live combat state"));
        }
    }

    TWeakObjectPtr<UGameInstance> GameInstance;
    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    TSet<EGirlSaviorSupportCue> ObservedCues;
    FDelegateHandle TickHandle;
    int32 ExpectedCount;
    double Deadline;
    bool bPrepared = false;
    bool bLaunched = false;
    bool bStimulated = false;
    bool bCaptured = false;
    bool bPassiveCadenceAndBarrier = false;
    bool bStressVisuals = false;
    bool bWeaponCueEmitted = false;
    double CaptureReadyAt = 0.;
};

TUniquePtr<FHeroineSupportPlaythrough> Playthrough;
FTSTicker::FDelegateHandle PendingSupportProbe;

bool HasIsolatedSupportProfile()
{
    FGuid Campaign;
    FString Namespace;
    return FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorWeaponTestProfile="), Namespace)
        && FGuid::ParseExact(Namespace, EGuidFormats::Digits, Campaign) && Campaign.IsValid();
}

void StartSupportProbe(UWorld* World, int32 Count)
{
    const auto IsCamp = [](const UWorld* Candidate)
    {
        return Candidate && Candidate->IsGameWorld() && Candidate->GetGameInstance()
            && Candidate->GetMapName().EndsWith(TEXT("CampPrototype"));
    };
    if (IsCamp(World))
    {
        Playthrough = MakeUnique<FHeroineSupportPlaythrough>(*World, Count);
        return;
    }

    FTSTicker::GetCoreTicker().RemoveTicker(PendingSupportProbe);
    const double Deadline = FPlatformTime::Seconds() + 30.;
    PendingSupportProbe = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([IsCamp, Count, Deadline](float)
    {
        if (GEngine)
        {
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                if (UWorld* Candidate = Context.World(); IsCamp(Candidate))
                {
                    Playthrough = MakeUnique<FHeroineSupportPlaythrough>(*Candidate, Count);
                    return false;
                }
            }
        }
        if (FPlatformTime::Seconds() >= Deadline)
        {
            UE_LOG(LogHeroineSupportPlaythrough, Error, TEXT("HEROINE SUPPORT RESULT FAIL no Camp world"));
            return false;
        }
        return true;
    }));
}

FAutoConsoleCommandWithWorldAndArgs HeroineSupportProbe(TEXT("GirlSavior.TestHeroineSupport"),
    TEXT("Run an isolated, rendered heroine-support scenario. Pass the desired occupied-slot count."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
#if WITH_DEV_AUTOMATION_TESTS
        if (!Args.IsEmpty() && Args[0].Equals(TEXT("Finite"), ESearchCase::IgnoreCase))
        {
            GirlSavior::FiniteSupportPlaythrough::Start(Args, World, HasIsolatedSupportProfile());
            return;
        }
#endif
        if (Args.Num() != 1 || !HasIsolatedSupportProfile())
        {
            return;
        }
        StartSupportProbe(World, FMath::Clamp(FCString::Atoi(*Args[0]), 0, 2));
    }));

const FDelegateHandle PackagedSupportProbeStart = FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([]
{
    int32 Count = INDEX_NONE;
    if (HasIsolatedSupportProfile()
        && FParse::Value(FCommandLine::Get(), TEXT("GirlSaviorSupportProbeCount="), Count)
        && Count >= 0 && Count <= 2)
    {
        StartSupportProbe(nullptr, Count);
    }
});
}

#endif
