#if !UE_BUILD_SHIPPING
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Core/UI/GirlSaviorSessionMenuWidget.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Encounters/GirlSaviorCombatRoom.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedPlayerInput.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/GirlSaviorExpeditionSessionSubsystem.h"
#include "Expeditions/Loot/GirlSaviorExpeditionLootComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "InputAction.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/GirlSaviorCampaignSaveGame.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogRiftWeaver78, Log, All);

namespace
{
bool SetDashOnCooldown(AGirlSaviorCharacter& Hero, double Now)
{
    FGirlSaviorExpeditionCheckpointHero State;
    State.DashCooldownSeconds = 6.;
    auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement());
    return Movement && Movement->TryRestoreCheckpointDash(State, Now);
}

bool StageHero(AGirlSaviorCharacter& Hero, const FVector& Position, bool bSnapCamera = true)
{
    Hero.GetCharacterMovement()->StopMovementImmediately();
    if (!Hero.TeleportTo(Position, Hero.GetActorRotation())
        || FVector::Dist2D(Hero.GetActorLocation(), Position) > 15.)
    {
        return false;
    }
    const auto* Player = Cast<APlayerController>(Hero.GetController());
    if (auto* Camera = bSnapCamera && Player ? Cast<AGirlSaviorPlayerCameraManager>(Player->PlayerCameraManager) : nullptr)
    {
        Camera->RequestFollowSnap();
    }
    return true;
}

bool StageOpenEntry(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero, const AGirlSaviorCombatRoom& Entry)
{
    const auto* Capsule = Hero.GetCapsuleComponent();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const float Height = Capsule->GetScaledCapsuleHalfHeight();
    FVector Center = Entry.GetActorLocation();
    Center.Z = Hero.GetActorLocation().Z;
    for (int32 Distance = 150; Distance <= 900; Distance += 150)
    {
        for (int32 Angle = 0; Angle < 360; Angle += 45)
        {
            const FVector Candidate = Center + FVector::ForwardVector.RotateAngleAxis(Angle, FVector::UpVector) * Distance;
            if (Entry.ContainsPoint(Candidate) && !Encounter.CrossesSafeAreaWithCapsule(Candidate, Candidate, Radius, Height)
                && StageHero(Hero, Candidate) && Encounter.GetPhysicalHeroRoom() == &Entry)
            {
                return true;
            }
        }
    }
    return false;
}

FGirlSaviorDamageResult ApplyProbeHit(AGirlSaviorCharacter& Hero, AGirlSaviorEnemyCharacter& Enemy, float Magical)
{
    FGirlSaviorDamageSpec Spec;
    Spec.Magical = Magical;
    Spec.SourceFaction = EGirlSaviorFaction::Hero;
    Spec.Delivery = EGirlSaviorDamageDelivery::DirectProjectile;
    Spec.SourceId = TEXT("RiftWeaver78Probe");
    Spec.Instigator = &Hero;
    Spec.Causer = &Hero;
    Spec.Origin = Hero.GetActorLocation();
    return Enemy.GetDamageReceiver()->ResolveDamage(Spec);
}

bool IsTestWorld(const UWorld* World)
{
    return World && World->IsGameWorld()
        && FParse::Param(FCommandLine::Get(), TEXT("GirlSaviorWeaponCombatTest"))
        && (World->GetMapName().Contains(TEXT("RiftWeaver")) || FParse::Param(FCommandLine::Get(), TEXT("RiftWeaver78")));
}

AGirlSaviorEnemyCharacter* FindWeaver(const AGirlSaviorCombatEncounter& Encounter)
{
    for (auto* Enemy : Encounter.GetLivingEnemies())
    {
        if (Enemy->Definition && Enemy->Definition->Role == EGirlSaviorEnemyRole::RiftWeaver) { return Enemy; }
    }
    return nullptr;
}

double HeroVitals(AGirlSaviorCharacter& Hero)
{
    return Hero.GetDamageReceiver()->GetHealth() + Hero.GetDamageReceiver()->GetBarrier();
}

void Capture(const TCHAR* Name)
{
    if (!FScreenshotRequest::IsScreenshotRequested())
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()
            / TEXT("RiftWeaver78") / (FString(Name) + TEXT(".png"))), true, false);
    }
}
}

class FRiftWeaver78Probe
{
public:
    FRiftWeaver78Probe(UWorld& World, FString InScenario)
        : Instance(World.GetGameInstance()), Scenario(MoveTemp(InScenario)) {}

    static void WatchManual(UWorld& World);
    bool Tick(float);

private:
    bool Finish(bool bPass, const TCHAR* Reason) const;
    bool CheckStartup(UWorld& World) const;
    bool Walk(AGirlSaviorCharacter& Hero, const FVector& Destination);
    bool BeginWarning(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
        AGirlSaviorEnemyCharacter& Weaver, double Now);
    bool TickArena(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
        AGirlSaviorEnemyCharacter& Weaver, double Now);
    bool TickStep(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
        AGirlSaviorEnemyCharacter& Weaver, double Now);
    bool TickBranch(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero, double Now);

    TWeakObjectPtr<UGameInstance> Instance;
    TWeakObjectPtr<UInputAction> MoveAction;
    FString Scenario;
    const double Deadline = FPlatformTime::Seconds() + 42.;
    double WarningAt = -1.;
    double ReleasedAt = -1.;
    double StepAt = -1.;
    double StepResolvedAt = -1.;
    double InitialVitals = 0.;
    double VitalsAtStep = 0.;
    int64 SeamId = 0;
    FVector SeamCenter = FVector::ZeroVector;
    FVector SeamAxis = FVector::ZeroVector;
    FVector WarningHero = FVector::ZeroVector;
    FVector WalkTarget = FVector::ZeroVector;
    FVector ExitCenter = FVector::ZeroVector;
    FVector EnemyAtStep = FVector::ZeroVector;
    bool bStartupChecked = false;
    bool bContinued = false;
    bool bWarningFrame = false;
    bool bStepStaged = false;
    bool bOccupied = false;
    bool bCheckedCompetingSlot = false;
    bool bReenteredAfterDefeat = false;
    enum class EBranchPhase { Enter, Warning, Retreat, Reenter, Defeat, Verify };
    EBranchPhase BranchPhase = EBranchPhase::Enter;
    FVector RetreatPoint = FVector::ZeroVector;
    FVector BranchApproach = FVector::ZeroVector;
    FName BranchRoomId;
    double RetreatAt = -1.;
    double DefeatAt = -1.;
    double WoundedHealth = -1.;
    TMap<FName, int32> BagBefore;
    TMap<FName, int32> BagAfter;
    FGuid ContinuedRun;
    int32 KillCount = 0;
};

void FRiftWeaver78Probe::WatchManual(UWorld& World)
{
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
        [Instance = TWeakObjectPtr<UGameInstance>(World.GetGameInstance()), Deadline = FPlatformTime::Seconds() + 240.](float)
    {
        UWorld* Scene = Instance.IsValid() ? Instance->GetWorld() : nullptr;
        if (!Scene || FPlatformTime::Seconds() > Deadline) { return false; }
        for (TActorIterator<AGirlSaviorCombatEncounter> It(Scene); It; ++It)
        {
            const auto* Weaver = FindWeaver(**It);
            auto* Hero = It->GetHero();
            if (Hero && Weaver && Weaver->bSeamWarning)
            {
                UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 manual dash cooldown set=%d"),
                    SetDashOnCooldown(*Hero, Scene->GetTimeSeconds()));
                return false;
            }
        }
        return true;
    }));
}

bool FRiftWeaver78Probe::Finish(bool bPass, const TCHAR* Reason) const
{
    UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 RESULT %s scenario=%s reason=%s warning=%.3f release=%.3f step=%.3f branchPhase=%d"),
        bPass ? TEXT("PASS") : TEXT("FAIL"), *Scenario, Reason, WarningAt, ReleasedAt, StepAt, int32(BranchPhase));
    FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1, TEXT("RiftWeaver78"));
    return false;
}

bool FRiftWeaver78Probe::CheckStartup(UWorld& World) const
{
    const auto* Fps = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
    FString Profile;
    FString UserDir;
    FGuid ProfileId;
    const auto* Command = FCommandLine::Get();
    const bool bValid = Fps && FMath::IsNearlyEqual(Fps->GetFloat(), 120.f)
        && FParse::Value(Command, TEXT("GirlSaviorWeaponTestProfile="), Profile)
        && FGuid::ParseExact(Profile, EGuidFormats::Digits, ProfileId) && ProfileId.IsValid()
        && FParse::Value(Command, TEXT("UserDir="), UserDir)
        && FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), UserDir);
    if (!bValid) { return Finish(false, TEXT("requires isolated save profile and 120 FPS cap")); }
    UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 startup scenario=%s map=%s cap=%.1f isolated=1"),
        *Scenario, *World.GetMapName(), Fps->GetFloat());
    return true;
}

bool FRiftWeaver78Probe::Tick(float)
{
    UWorld* World = Instance.IsValid() ? Instance->GetWorld() : nullptr;
    if (!World || FPlatformTime::Seconds() > Deadline) { return Finish(false, TEXT("deadline")); }
    if (!bStartupChecked)
    {
        if (!CheckStartup(*World)) { return false; }
        bStartupChecked = true;
    }
    if (Scenario.StartsWith(TEXT("Branch")) && !bContinued)
    {
        for (TObjectIterator<UGirlSaviorSessionMenuWidget> It; It; ++It)
        {
            if (It->GetWorld() != World || !It->IsInViewport()) { continue; }
            const auto* Save = Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
            const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
            const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
            if (!Point || !Save->UsesIsolatedCampaignStorage())
            {
                return Finish(false, TEXT("Continue requires an admitted isolated expedition"));
            }
            ContinuedRun = Point->RunId;
            BagBefore = Point->Loot.Bag.MaterialCounts;
            bContinued = true;
            It->OnContinue.ExecuteIfBound();
            return true;
        }
    }
    for (TActorIterator<AGirlSaviorCombatEncounter> It(World); It; ++It)
    {
        auto* Hero = It->GetHero();
        if (!Hero) { continue; }
        if (Scenario.StartsWith(TEXT("Branch"))) { return TickBranch(**It, *Hero, World->GetTimeSeconds()); }
        auto* Weaver = FindWeaver(**It);
        if (Weaver && It->GetRunState() == EGirlSaviorRunState::Active)
        {
            return TickArena(**It, *Hero, *Weaver, World->GetTimeSeconds());
        }
    }
    return true;
}

bool FRiftWeaver78Probe::Walk(AGirlSaviorCharacter& Hero, const FVector& Destination)
{
    auto* Player = Cast<AGirlSaviorPlayerController>(Hero.GetController());
    const auto* Camera = Player ? Cast<AGirlSaviorPlayerCameraManager>(Player->PlayerCameraManager) : nullptr;
    auto* Input = Player ? Cast<UEnhancedPlayerInput>(Player->PlayerInput) : nullptr;
    if (!MoveAction.IsValid())
    {
        MoveAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
    }
    if (!Camera || !Input || !MoveAction.IsValid()) { return false; }
    Player->SetAllowBackgroundViewportInputForTest(true);
    const FVector Delta = Destination - Hero.GetActorLocation();
    const FVector Direction = Delta.SizeSquared2D() > FMath::Square(18.) ? Delta.GetSafeNormal2D() : FVector::ZeroVector;
    const FVector2D Intent(FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(1, 0))),
        FVector::DotProduct(Direction, Camera->ToWorldMoveIntent(FVector2D(0, 1))));
    Input->InjectInputForAction(MoveAction.Get(), FInputActionValue(Intent));
    return true;
}
bool FRiftWeaver78Probe::BeginWarning(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
    AGirlSaviorEnemyCharacter& Weaver, double Now)
{
    WarningAt = Now;
    SeamId = Weaver.SeamAttackId;
    SeamCenter = Weaver.SeamCenter;
    SeamAxis = Weaver.SeamAxis;
    WarningHero = Hero.GetActorLocation();
    InitialVitals = HeroVitals(Hero);
    const FVector EnemyToHero = (WarningHero - Weaver.GetActorLocation()).GetSafeNormal2D();
    WalkTarget = WarningHero - EnemyToHero * 145.;
    const double Distance = FVector::Dist2D(WarningHero, Weaver.GetActorLocation());
    const int32 Count = Encounter.GetLiveEnemyCount();
    UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 warning id=%lld point=%s axis=%s half=%.1f range=%.1f live=%d hp=%.1f"),
        SeamId, *SeamCenter.ToCompactString(), *SeamAxis.ToCompactString(), Weaver.SeamHalfLength,
        Distance, Count, Weaver.GetDamageReceiver()->GetHealth());
    if (!Encounter.HasDangerousAttack() || SeamId == 0 || !FMath::IsWithinInclusive(Distance, 297., 804.)
        || Weaver.SeamHalfLength <= 0. || Weaver.SeamHalfLength > 225.5
        || FMath::Abs(FVector::DotProduct(SeamAxis, EnemyToHero)) > .04
        || !FMath::IsNearlyEqual(Weaver.GetDamageReceiver()->GetMaxHealth(), 160., .01)
        || (Scenario == TEXT("Mixed") ? Count < 2 : Count != 1))
    {
        return Finish(false, TEXT("warning geometry, attack slot, elite vitals or roster"));
    }
    return Scenario == TEXT("Contact") || SetDashOnCooldown(Hero, Now)
        || Finish(false, TEXT("could not initialize dash cooldown"));
}

bool FRiftWeaver78Probe::TickArena(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
    AGirlSaviorEnemyCharacter& Weaver, double Now)
{
    if (WarningAt < 0.)
    {
        return !Weaver.bSeamWarning || BeginWarning(Encounter, Hero, Weaver, Now);
    }
    if (Weaver.bSeamWarning)
    {
        if (!Encounter.HasDangerousAttack() || Weaver.SeamAttackId != SeamId
            || !Weaver.SeamCenter.Equals(SeamCenter, 1.) || !Weaver.SeamAxis.Equals(SeamAxis, .01))
        {
            return Finish(false, TEXT("fixed warning moved or lost its slot"));
        }
        if (!bWarningFrame && Now >= WarningAt + .25)
        {
            Capture(TEXT("01_SeamWarning"));
            bWarningFrame = true;
        }
        return Scenario == TEXT("Contact") || Now < WarningAt + .20 || Walk(Hero, WalkTarget)
            || Finish(false, TEXT("walk action unavailable"));
    }
    if (ReleasedAt < 0.)
    {
        ReleasedAt = Now;
        const auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero.GetCharacterMovement());
        UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 release warning=%.3f active=%d vitals=%.1f walked=%.1f dash=%.2f"),
            Now - WarningAt, Weaver.bSeamActive, HeroVitals(Hero), FVector::Dist2D(WarningHero, Hero.GetActorLocation()),
            Movement ? Movement->GetDashCooldownRemaining() : -1.);
        if (!FMath::IsWithinInclusive(Now - WarningAt, .85, .99))
        {
            return Finish(false, TEXT("Seam preparation duration"));
        }
        if (Scenario != TEXT("Contact"))
        {
            if (!Weaver.bSeamActive || !Encounter.HasDangerousAttack() || Weaver.SeamAttackId != SeamId
                || !FMath::IsNearlyEqual(HeroVitals(Hero), InitialVitals, .01)
                || !Movement || Movement->GetDashCooldownRemaining() <= 0. || Movement->IsDashing()
                || FVector::Dist2D(WarningHero, Hero.GetActorLocation()) < 95.)
            {
                return Finish(false, TEXT("Seam failed to release or hero did not walk clear on cooldown"));
            }
            Capture(TEXT("02_SeamActive"));
        }
    }
    if (Scenario == TEXT("Contact"))
    {
        const double Expected = InitialVitals - Hero.GetDamageReceiver()->ComputeResistedDamage(0.f, 16.f);
        if (Now >= ReleasedAt + .18 && (Weaver.bSeamActive || Encounter.HasDangerousAttack()
            || !FMath::IsNearlyEqual(HeroVitals(Hero), Expected, .05)))
        {
            return Finish(false, TEXT("first contact must consume the Seam and apply 16 magical damage before resistance"));
        }
        return Now < ReleasedAt + .45 || Finish(true, TEXT("one contact and immediate cleanup"));
    }
    if (Scenario == TEXT("FreeStep") || Scenario == TEXT("OccupyStep"))
    {
        return TickStep(Encounter, Hero, Weaver, Now);
    }
    if (Weaver.bSeamActive)
    {
        if (Weaver.SeamAttackId != SeamId || !Encounter.HasDangerousAttack())
        {
            return Finish(false, TEXT("active Seam lost its shared slot"));
        }
        if (Scenario == TEXT("Mixed") && !bCheckedCompetingSlot)
        {
            bCheckedCompetingSlot = true;
            for (const auto* Other : Encounter.GetLivingEnemies())
            {
                if (Other == &Weaver) { continue; }
                // Pursuer swipes can begin while the shared dangerous slot is held.
                // A fresh dangerous attack request still has to fail.
                auto* Attack = Other->GetAttackComponent();
                const int64 CompetitorId = Encounter.AllocateAttackId();
                if (Encounter.TryAcquireDangerousAttack(CompetitorId, *Attack))
                {
                    Encounter.ReleaseDangerousAttack(CompetitorId, *Attack);
                    return Finish(false, TEXT("competing dangerous attack acquired the held slot"));
                }
            }
            UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 competing dangerous attacks rejected during Seam id=%lld"), SeamId);
        }
        return true;
    }
    UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 expiry elapsed=%.3f vitals=%.1f shared=%d"),
        Now - ReleasedAt, HeroVitals(Hero), Encounter.HasDangerousAttack());
    return Finish(FMath::IsWithinInclusive(Now - ReleasedAt, 1.94, 2.08)
        && (Scenario == TEXT("Mixed") || (!Encounter.HasDangerousAttack()
            && FMath::IsNearlyEqual(HeroVitals(Hero), InitialVitals, .01))),
        TEXT("walk escaped fixed Seam and threat expired after two seconds"));
}
bool FRiftWeaver78Probe::TickStep(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero,
    AGirlSaviorEnemyCharacter& Weaver, double Now)
{
    if (!bStepStaged && Now >= ReleasedAt + .78)
    {
        const FVector EnemyToHero = (WarningHero - Weaver.GetActorLocation()).GetSafeNormal2D();
        FVector Approach = Weaver.GetActorLocation() + EnemyToHero * 225.;
        Approach.Z = Hero.GetActorLocation().Z;
        if (!StageHero(Hero, Approach))
        {
            return Finish(false, TEXT("could not stage the hero inside the three-meter threshold"));
        }
        bStepStaged = true;
    }
    if (Weaver.bRiftStepping)
    {
        if (StepAt < 0.)
        {
            StepAt = Now;
            ExitCenter = Weaver.RiftExit;
            EnemyAtStep = Weaver.GetActorLocation();
            VitalsAtStep = HeroVitals(Hero);
            const double ExitRange = FVector::Dist2D(ExitCenter, EnemyAtStep);
            UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 step origin=%s exit=%s range=%.1f seam=%d slot=%lld"),
                *EnemyAtStep.ToCompactString(), *ExitCenter.ToCompactString(), ExitRange, Weaver.bSeamActive, Weaver.SeamAttackId);
            if (!Weaver.bSeamActive || Weaver.SeamAttackId != SeamId || !Encounter.HasDangerousAttack()
                || !FMath::IsWithinInclusive(ExitRange, 197., 403.))
            {
                return Finish(false, TEXT("Step started outside valid exit range or lost the Seam slot"));
            }
            Capture(TEXT("03_ConcurrentStep"));
        }
        if (!ExitCenter.Equals(Weaver.RiftExit, .1) || !EnemyAtStep.Equals(Weaver.GetActorLocation(), 5.)
            || (Weaver.bSeamActive && (!Encounter.HasDangerousAttack() || Weaver.SeamAttackId != SeamId)))
        {
            return Finish(false, TEXT("exit or origin moved during the Step warning, or slot changed"));
        }
        if (Scenario == TEXT("OccupyStep") && !bOccupied && Now >= StepAt + .28)
        {
            const FVector FootAdjust(0., 0., Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
                - Weaver.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
            bOccupied = StageHero(Hero, ExitCenter + FootAdjust, false);
            if (!bOccupied) { return Finish(false, TEXT("fixture failed to occupy the chosen exit")); }
        }
        return true;
    }
    if (StepAt < 0.)
    {
        return Now < ReleasedAt + 1.4 || Finish(false, TEXT("no valid authored Step exit while Seam was still active"));
    }
    if (StepResolvedAt < 0.)
    {
        StepResolvedAt = Now;
        const bool bMustCancel = Scenario == TEXT("OccupyStep");
        const FVector Expected = bMustCancel ? EnemyAtStep : ExitCenter;
        const double PositionError = FVector::Dist2D(Weaver.GetActorLocation(), Expected);
        const double Cooldown = Weaver.NextRiftStepAt - Now;
        UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 step-resolution occupied=%d delay=%.3f error=%.1f recovery=%.3f cd=%.3f active=%d"),
            bOccupied, Now - StepAt, PositionError, Weaver.RiftRecoveryRemaining, Cooldown, Weaver.bSeamActive);
        if (bMustCancel != bOccupied || PositionError > 12. || !FMath::IsWithinInclusive(Now - StepAt, .55, .68)
            || !FMath::IsWithinInclusive(Cooldown, 6.90, 7.07)
            || !FMath::IsWithinInclusive(Weaver.RiftRecoveryRemaining, .63f, .74f)
            || !FMath::IsNearlyEqual(HeroVitals(Hero), VitalsAtStep, .05)
            || !Weaver.bSeamActive || !Encounter.HasDangerousAttack() || Weaver.SeamAttackId != SeamId)
        {
            return Finish(false, TEXT("Step destination, recovery, cooldown, safety or shared Seam ownership"));
        }
        Capture(bMustCancel ? TEXT("04_StepCancelled") : TEXT("04_StepRecovery"));
        if (ApplyProbeHit(Hero, Weaver, 5.f).HealthLost <= 0.)
        {
            return Finish(false, TEXT("Weaver rejected a direct-hit damage spec in recovery"));
        }
    }
    return Now < StepResolvedAt + .14 || Finish(true, TEXT("Step resolved while Seam retained the shared slot and Weaver remained vulnerable"));
}

namespace
{
FAutoConsoleCommandWithWorldAndArgs TestRiftWeaver(
    TEXT("GirlSavior.TestRiftWeaver78"), TEXT("Run a Rift Weaver gameplay probe with isolated storage."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        if (!IsTestWorld(World) || Args.Num() != 1) { return; }
        const auto Probe = MakeShared<FRiftWeaver78Probe>(*World, Args[0]);
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float Delta) { return Probe->Tick(Delta); }));
    }));

FAutoConsoleCommandWithWorldAndArgs ManualRiftWeaver(
    TEXT("GirlSavior.RiftWeaverWalkStart"), TEXT("Put dash on cooldown at the first Weaver Seam warning."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
    {
        if (IsTestWorld(World)) { FRiftWeaver78Probe::WatchManual(*World); }
    }));
}
bool FRiftWeaver78Probe::TickBranch(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCharacter& Hero, double Now)
{
    auto* Route = Encounter.GetBoundExpeditionRoute();
    const auto* Save = Instance->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>();
    const auto* State = Save ? Save->GetCommittedCampaignState() : nullptr;
    const auto* Point = State ? State->GetActiveExpeditionCheckpoint() : nullptr;
    if (!Route || !Point) { return true; }
    if (!bContinued || Point->RunId != ContinuedRun) { return Finish(false, TEXT("branch changed expedition identity")); }
    const auto* Row = Route->SideChallenges.FindByPredicate([](const auto& Entry)
        { return Entry.Role == TEXT("SpurElite"); });
    if (!Row || !Row->Reward.IsValid()) { return Finish(false, TEXT("marked SpurElite side encounter absent")); }
    BranchRoomId = Row->RoomId;
    auto* Weaver = Row->Guardian.Get();
    const FName CacheId = FGirlSaviorSideChallenge::Cache(BranchRoomId);
    const auto* SavedReward = Point->Loot.Caches.Find(CacheId);
    const auto& Materials = Encounter.GetExpeditionLoot().GetBagState().MaterialCounts;
    if (Scenario == TEXT("BranchContinue"))
    {
        const bool bRewardRetained = SavedReward && SavedReward->bOpened && Row->bSolved && !IsValid(Weaver)
            && Materials.OrderIndependentCompareEqual(BagBefore) && !Row->Reward->GetActorEnableCollision();
        UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 cold Continue run=%s room=%s entries=%d solved=%d claimed=%d"),
            *Point->RunId.ToString(), *BranchRoomId.ToString(), Materials.Num(), Row->bSolved, SavedReward && SavedReward->bOpened);
        return Finish(bRewardRetained, TEXT("resolved branch and single payment survived cold Continue"));
    }
    if (Encounter.GetWorld()->IsPaused())
    {
        if (Encounter.HasMandatoryExpeditionUpgradeChoice())
        {
            const auto* Run = Encounter.GetExpeditionUpgradeRun();
            const auto* Offer = Run ? Run->GetPendingOffer() : nullptr;
            auto* Controller = Cast<AGirlSaviorPlayerController>(Hero.GetController());
            if (Offer && Controller && !Offer->CardIds.IsEmpty())
            {
                FText Error;
                if (!Encounter.TryConfirmExpeditionUpgrade(*Controller, Offer->RunId, Offer->Source, Offer->CardIds[0], Error))
                {
                    UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 upgrade error=%s"), *Error.ToString());
                    return Finish(false, TEXT("could not select the offered upgrade"));
                }
                return true;
            }
        }
        Encounter.ContinueCheckpointPause();
        return true;
    }
    if (!Encounter.IsPassageGameplayReleased()) { return true; }
    if (Encounter.GetRunState() == EGirlSaviorRunState::Waiting && Scenario != TEXT("BranchPrepare"))
    {
        const auto* Entry = Route->GetEntryRoom();
        return (Entry && StageOpenEntry(Encounter, Hero, *Entry))
            || Finish(false, TEXT("could not stage an open spot in the starting room"));
    }
    if (Encounter.GetRunState() != EGirlSaviorRunState::Active && Scenario != TEXT("BranchPrepare"))
    {
        return Finish(false, TEXT("branch encounter stopped before verification"));
    }
    if (Scenario == TEXT("BranchPrepare"))
    {
        if (!Weaver || Weaver->Definition->Role != EGirlSaviorEnemyRole::RiftWeaver)
        {
            return Finish(false, TEXT("new branch guardian definition"));
        }
        // The fixture skips walking out of the original shelter, where the normal
        // flow marks combat active. Preserve the unwounded guardian and fresh rewards.
        FGirlSaviorExpeditionCheckpoint Prepared = *Point;
        Prepared.Combat.bCombatActive = true;
        auto* Room = Prepared.Route.Rooms.FindByPredicate([this](const auto& Item) { return Item.RoomId == BranchRoomId; });
        const auto* Link = Prepared.Route.Connections.FindByPredicate([this](const auto& Edge)
        {
            return Edge.InsertKind == EGirlSaviorRoomInsert::Arch
                && (Edge.First.RoomInstanceId == BranchRoomId || Edge.Second.RoomInstanceId == BranchRoomId);
        });
        if (!Room || !Link) { return Finish(false, TEXT("marked branch must have a restorable entrance")); }
        Room->bVisited = Room->bEntryCheckpointHandled = true;
        const auto& Receiver = Link->First.RoomInstanceId == BranchRoomId ? Link->First : Link->Second;
        const FName Marker(*FString::Printf(TEXT("%s.Entry.%s"), *BranchRoomId.ToString(), *Receiver.OpeningId.ToString()));
        Prepared.Marker = {BranchRoomId, Marker, Marker, Link->ConnectionId, Receiver.OpeningId};
        Prepared.Trigger = EGirlSaviorExpeditionCheckpointTrigger::FirstRoomEntry;
        Prepared.OperationId = FGuid::NewGuid();
        FText Error;
        const auto Result = Instance->GetSubsystem<UGirlSaviorExpeditionSessionSubsystem>()
            ->TryCommitCheckpoint(*Encounter.GetWorld(), Prepared, Error);
        UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 prepare marker=%s commit=%d detail=%s"),
            *Marker.ToString(), int32(Result), *Error.ToString());
        return Finish(Result == EGirlSaviorCampaignCommitResult::Applied, TEXT("manual profile starts at the marked branch entrance"));
    }
    if (BranchPhase != EBranchPhase::Verify && (!IsValid(Weaver) || !Weaver->Definition
        || Weaver->Definition->Role != EGirlSaviorEnemyRole::RiftWeaver))
    {
        return Finish(false, TEXT("new branch guardian absent"));
    }
    switch (BranchPhase)
    {
    case EBranchPhase::Enter:
    {
        const auto* Found = Encounter.Rooms.FindByPredicate([this](const auto& Item)
            { return IsValid(Item.Get()) && Item->RoomId == BranchRoomId; });
        const auto* Room = Found ? Found->Get() : nullptr;
        if (!Room || Room->Neighbors.IsEmpty() || !Room->Neighbors[0].Room)
        {
            return Finish(false, TEXT("marked branch must have a neighboring retreat room"));
        }
        const FVector Center = Weaver->GetActorLocation();
        const FVector TowardRetreat = (Room->Neighbors[0].Room->GetActorLocation() - Center).GetSafeNormal2D();
        const double HeroZ = Hero.GetActorLocation().Z;
        RetreatPoint = Room->Neighbors[0].Room->GetActorLocation();
        RetreatPoint.Z = HeroZ;
        BranchApproach = Center + TowardRetreat * 430.;
        BranchApproach.Z = HeroZ;
        if (!Room->ContainsPoint(BranchApproach) || !StageHero(Hero, BranchApproach))
        {
            return Finish(false, TEXT("could not stage the hero on the marked branch approach"));
        }
        BranchPhase = EBranchPhase::Warning;
        return true;
    }
    case EBranchPhase::Warning:
        if (!Weaver->bSeamWarning) { return true; }
        WarningAt = Now;
        Capture(TEXT("01_BranchWarning"));
        if (ApplyProbeHit(Hero, *Weaver, 32.f).HealthLost <= 0.) { return Finish(false, TEXT("could not wound the guardian")); }
        WoundedHealth = Weaver->GetDamageReceiver()->GetHealth();
        if (!StageHero(Hero, RetreatPoint)) { return Finish(false, TEXT("could not retreat into neighboring room")); }
        RetreatAt = Now;
        BranchPhase = EBranchPhase::Retreat;
        return true;
    case EBranchPhase::Retreat:
        if (Now < RetreatAt + .15) { return true; }
        if (Weaver->bSeamWarning || Weaver->bSeamActive || Weaver->bRiftStepping || Weaver->SeamAttackId != 0
            || !FMath::IsNearlyEqual(Weaver->GetDamageReceiver()->GetHealth(), WoundedHealth, .01))
        {
            return Finish(false, TEXT("retreat retained a threat or reset guardian health"));
        }
        if (FVector::Dist2D(Weaver->GetActorLocation(), Weaver->GetStonebreakerHomeTransform().GetLocation()) > 30.)
        {
            return Now < RetreatAt + 5. || Finish(false, TEXT("guardian did not return to home"));
        }
        UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 retreat elapsed=%.3f hp=%.1f home=1"), Now - RetreatAt, WoundedHealth);
        if (!StageHero(Hero, BranchApproach)) { return Finish(false, TEXT("could not reenter marked branch")); }
        BranchPhase = EBranchPhase::Reenter;
        return true;
    case EBranchPhase::Reenter:
        if (!Weaver->bSeamWarning) { return true; }
        if (!FMath::IsNearlyEqual(Weaver->GetDamageReceiver()->GetHealth(), WoundedHealth, .01))
        {
            return Finish(false, TEXT("reentry changed remaining health"));
        }
        BagBefore = Materials;
        BranchPhase = EBranchPhase::Defeat;
        return true;
    case EBranchPhase::Defeat:
    {
        const auto KillHandle = Encounter.OnEnemyKillCredited.AddLambda(
            [this](FName, EGirlSaviorEnemyRole Role, const FGirlSaviorDamageResult&)
            { KillCount += int32(Role == EGirlSaviorEnemyRole::RiftWeaver); });
        const bool bKilled = ApplyProbeHit(Hero, *Weaver, 1000.f).bKilled;
        Encounter.OnEnemyKillCredited.Remove(KillHandle);
        UE_LOG(LogRiftWeaver78, Display, TEXT("RiftWeaver78 branch defeat killed=%d credits=%d"), bKilled, KillCount);
        if (!bKilled || KillCount != 1) { return Finish(false, TEXT("guardian defeat was not credited once")); }
        DefeatAt = Now;
        BranchPhase = EBranchPhase::Verify;
        return true;
    }
    case EBranchPhase::Verify:
    {
        if (!SavedReward || !SavedReward->bOpened || !Row->bSolved)
        {
            return Now < DefeatAt + 4. || Finish(false, TEXT("elite reward did not publish to the visit"));
        }
        if (BagAfter.IsEmpty())
        {
            BagAfter = BagBefore;
            for (const auto& Award : SavedReward->ResolvedAwards) { BagAfter.FindOrAdd(Award.MaterialId) += Award.Count; }
            if (SavedReward->ResolvedAwards.IsEmpty() || !StageHero(Hero, RetreatPoint))
            {
                return Finish(false, TEXT("missing resolved reward or could not leave resolved room"));
            }
            DefeatAt = Now;
            return true;
        }
        if (!bReenteredAfterDefeat && Now >= DefeatAt + .15)
        {
            bReenteredAfterDefeat = StageHero(Hero, BranchApproach);
            if (!bReenteredAfterDefeat) { return Finish(false, TEXT("could not reenter resolved room")); }
        }
        return Now < DefeatAt + .45 || Finish(!FindWeaver(Encounter) && !Row->Reward->GetActorEnableCollision()
            && Materials.OrderIndependentCompareEqual(BagAfter) && Point->Loot.Bag.MaterialCounts.OrderIndependentCompareEqual(BagAfter),
            TEXT("defeat was retained and reward credited once after reentry"));
    }
    }
    return Finish(false, TEXT("invalid branch phase"));
}

#endif
