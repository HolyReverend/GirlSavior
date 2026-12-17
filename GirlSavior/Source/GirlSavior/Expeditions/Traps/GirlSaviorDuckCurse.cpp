#include "Expeditions/Traps/GirlSaviorDuckCurse.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Characters/GirlSaviorDashSettings.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/Traps/GirlSaviorDuckVisuals.h"
#include "Kismet/GameplayStatics.h"
#include "NavAreas/NavArea_Null.h"

namespace GirlSavior::DuckSeal
{
using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
constexpr double Duration = 2.5;
const FVector2D Center(-220,0);
constexpr double Radius = 155;
}

AGirlSaviorDuckCurse::AGirlSaviorDuckCurse()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SealOrigin")));
    Visuals = CreateDefaultSubobject<UGirlSaviorDuckVisuals>(TEXT("DuckSeal"));
    Visuals->SetupAttachment(GetRootComponent());
    auto* Pillar = CreateDefaultSubobject<UBoxComponent>(TEXT("Cover"));
    Pillar->SetupAttachment(GetRootComponent());
    Pillar->SetRelativeLocation({375,155,125});
    Pillar->InitBoxExtent({95,95,125});
    Pillar->SetCollisionProfileName(TEXT("BlockAll"));
    Pillar->CanCharacterStepUpOn = ECB_No;
    Pillar->bDynamicObstacle = true;
    Pillar->SetAreaClassOverride(UNavArea_Null::StaticClass());
}

bool AGirlSaviorDuckCurse::IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    using namespace GirlSavior::DuckSeal;
    const bool bTrial = Side.VariantId == TEXT("Runtime.DuckCurse.I.Trial");
    // Trial progress is permanent. The repeatable curse clock is independent of it.
    return !Side.RoomId.IsNone() && Side.FamilyId == TEXT("DuckCurse")
        && (bTrial || Side.VariantId == TEXT("Runtime.DuckCurse.I"))
        && Side.SourceId == FGirlSaviorSideChallenge::Source(Side.RoomId)
        && Side.Definition == FGirlSaviorSideChallenge::Definition(Side.FamilyId)
        && Side.RewardCacheId == (bTrial ? FGirlSaviorSideChallenge::Cache(Side.RoomId) : NAME_None)
        && Side.Kind == EGirlSaviorRuntimeCheckpointSideContentKind::Trap
        && Side.PhaseRemainingSeconds >= 0 && Side.PhaseRemainingSeconds <= Duration
        && ((Side.Phase == EPhase::Ready && Side.MechanismStateId.IsNone() && !Side.bRewardClaimed)
            || (bTrial && Side.Phase == EPhase::Resolved && Side.MechanismStateId == TEXT("TrialComplete")));
}

bool AGirlSaviorDuckCurse::TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, int32 Seed)
{
    if (!State.RoomId.IsNone() || !IsValidRecordedState(Side)) { return false; }
    if (!Visuals->Build(Seed, !Side.RewardCacheId.IsNone())) { return false; }
    State = Side;
    SetActorTickEnabled(true);
    return TryRestore(Side);
}

bool AGirlSaviorDuckCurse::TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    if (!IsValidRecordedState(Side) || Side.RoomId != State.RoomId || Side.VariantId != State.VariantId) { return false; }
    State = Side;
    Stage = Side.Phase == GirlSavior::DuckSeal::EPhase::Resolved ? 3 : 0;
    RevealDelay = 0;
    RefreshReward();
    PreviousGround.Reset();
    bRestorePending = Side.PhaseRemainingSeconds > 0;
    if (!bRestorePending) { RemoveEffect(false); }
    auto* Hero = Cast<AGirlSaviorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (bRestorePending && Hero) { RefreshRestoredForm(*Hero); return true; }
    Visuals->Update(Affected.Get(), State.PhaseRemainingSeconds, !bInside && !bRestorePending,
        State.bRewardClaimed ? 4 : Stage, 0, true);
    return true;
}

bool AGirlSaviorDuckCurse::TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const
{
    if (!IsTrialRewardAvailable()) { return false; }
    Out = State;
    Out.bRewardClaimed = true;
    return true;
}

FTransform AGirlSaviorDuckCurse::GetRewardChestTransform() const
{
    return FTransform(FRotator(0,135,0), FVector(510,-175,0)) * GetActorTransform();
}

void AGirlSaviorDuckCurse::BindReward(AGirlSaviorLootCache& Cache, AGirlSaviorExpeditionRoute& Route)
{
    RewardRoute = &Route;
    Reward = &Cache;
    RefreshReward();
}

void AGirlSaviorDuckCurse::RefreshReward()
{
    if (auto* Cache = Reward.Get()) { Cache->SetActorHiddenInGame(!IsTrialComplete() || RevealDelay > 0); }
}

void AGirlSaviorDuckCurse::AttachEffect(AGirlSaviorCharacter& Hero)
{
    if (Affected.Get() == &Hero) { return; }
    Affected = &Hero;
    Hero.SetDuckCurseActive(true);
    Hero.OnDuckFireDenied.AddUObject(this, &ThisClass::FireDenied);
}

void AGirlSaviorDuckCurse::FireDenied()
{
    Visuals->Denied();
    if (auto* Hero = Affected.Get())
    {
        PlayCue(GetActorTransform().InverseTransformPosition(Hero->GetActorLocation()), ECue::Block);
    }
}

void AGirlSaviorDuckCurse::RemoveEffect(bool bRecovered)
{
    State.PhaseRemainingSeconds = 0;
    bRestorePending = false;
    if (auto* Hero = Affected.Get())
    {
        Hero->OnDuckFireDenied.RemoveAll(this);
        Hero->SetDuckCurseActive(false);
        if (bRecovered)
        {
            PlayCue(GetActorTransform().InverseTransformPosition(Hero->GetActorLocation()), ECue::Recover);
            if (Hero->GetFireComponent()->GetNextShotGameTime() <= GetWorld()->GetTimeSeconds()) { Visuals->Recovered(); }
        }
    }
    if (!bRecovered) { Visuals->ResetHero(); }
    Affected.Reset();
}

void AGirlSaviorDuckCurse::RefreshRestoredForm(AGirlSaviorCharacter& Hero)
{
    if (!bRestorePending) { return; }
    AttachEffect(Hero);
    Visuals->Update(&Hero, State.PhaseRemainingSeconds, false, State.bRewardClaimed ? 4 : Stage, 0, true);
}

void AGirlSaviorDuckCurse::LeaveRoom()
{
    if (!PreviousGround && !Affected.IsValid() && !bInside && !bRestorePending && (Stage == 0 || Stage == 3)) { return; }
    auto* Hero = Affected.Get();
    const bool bReturn = Hero && Hero->GetDamageReceiver()->IsAlive() && !bRestorePending && !bTeleported;
    RemoveEffect(bReturn);
    PreviousGround.Reset();
    bInside = false;
    if (!IsTrialComplete()) { Stage = 0; }
    Visuals->Update(bReturn ? Hero : nullptr, 0, true, State.bRewardClaimed ? 4 : Stage, 0, !bReturn);
}

void AGirlSaviorDuckCurse::Advance(AGirlSaviorCharacter& Hero, FVector LocalFeet, bool bGround, float Seconds)
{
    using namespace GirlSavior::DuckSeal;
    const FVector2D To(LocalFeet);
    const FVector2D From = PreviousGround.Get(To);
    const bool bContinuous = PreviousGround.IsSet() && !bTeleported && bGround;
    const bool bInSeal = bGround && FVector2D::DistSquared(To, Center) <= Radius * Radius;
    const FVector2D Travel = To - From;
    const double Closest = Travel.IsNearlyZero() ? 0. :
        FMath::Clamp(FVector2D::DotProduct(Center - From, Travel) / Travel.SizeSquared(), 0., 1.);
    const bool bSwept = bContinuous && FVector2D::DistSquared(From + Travel * Closest, Center) <= Radius * Radius;
    const bool bActivate = !bInside && !bTeleported && (bInSeal || bSwept) && State.PhaseRemainingSeconds <= 0;
    bInside = bInSeal;
    bTeleported = false;
    PreviousGround.Reset();
    if (bGround) { PreviousGround = To; }

    if (bActivate)
    {
        State.PhaseRemainingSeconds = Duration;
        AttachEffect(Hero);
        PlayCue(LocalFeet, bPlayedQuack ? ECue::Step : ECue::Quack);
        bPlayedQuack = true;
    }
    else if (State.PhaseRemainingSeconds > 0)
    {
        State.PhaseRemainingSeconds -= Seconds;
        if (State.PhaseRemainingSeconds <= 0) { RemoveEffect(true); }
    }

    if (State.RewardCacheId.IsNone() || IsTrialComplete()) { return; }
    const auto Crosses = [&](double X)
    {
        return bContinuous && From.X < X && To.X >= X
            && FMath::Abs(FMath::Lerp(From.Y, To.Y, (X - From.X) / Travel.X)) <= 65;
    };
    const auto Error = [&]()
    {
        if (GetWorld()->GetTimeSeconds() >= NextError)
        {
            NextError = GetWorld()->GetTimeSeconds() + .42;
            Visuals->TrialError();
            PlayCue(LocalFeet, ECue::Error);
        }
    };
    if (!Stage && bContinuous && From.X >= 375 && To.X < 375
        && FMath::Abs(FMath::Lerp(From.Y, To.Y, (375 - From.X) / Travel.X)) <= 65) { Error(); }
    if (Crosses(-555)) { Stage = 1; PlayCue(LocalFeet, ECue::Start); }
    if (Stage == 1 && bActivate) { Stage = 2; }
    if (Crosses(375))
    {
        if (Stage != 2) { Stage = 0; Error(); return; }
        Stage = 3;
        State.Phase = EPhase::Resolved;
        State.MechanismStateId = TEXT("TrialComplete");
        RevealDelay = .28f;
        PlayCue(LocalFeet, ECue::Finish);
        if (auto* Route = RewardRoute.Get(); Route && Route->PendingSideCheckpointRoom.IsNone())
        {
            Route->PendingSideCheckpointRoom = State.RoomId;
        }
    }
    else if (Stage && (!bContinuous || FMath::Abs(To.Y) > 98 || To.X < (Stage == 2 ? -375 : -555) || To.X > 421))
    {
        Stage = 0;
        Error();
    }
}

void AGirlSaviorDuckCurse::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (RevealDelay > 0 && (RevealDelay -= DeltaSeconds) <= 0) { RefreshReward(); }
    auto* Hero = Cast<AGirlSaviorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (!Hero || !Hero->GetDamageReceiver()->IsAlive())
    {
        LeaveRoom();
        if (Visuals->IsPoofActive()) { Visuals->ResetHero(); }
        return;
    }
    FVector Feet = GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
    Feet.Z -= Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if (FMath::Max(FMath::Abs(Feet.X), FMath::Abs(Feet.Y)) > 1200)
    {
        LeaveRoom();
        // The curse ends at the doorway. Only its short visual tail follows the hero.
        if (Visuals->IsPoofActive())
        {
            Visuals->Update(Hero, 0, true, State.bRewardClaimed ? 4 : Stage, DeltaSeconds, false);
        }
        return;
    }
    if (TrackedRoot.Get() != Hero->GetRootComponent())
    {
        if (Affected.IsValid() && Affected.Get() != Hero) { LeaveRoom(); }
        PreviousGround.Reset();
        if (TrackedRoot.IsValid()) { TrackedRoot->TransformUpdated.Remove(TransformHandle); }
        TrackedRoot = Hero->GetRootComponent();
        TransformHandle = TrackedRoot->TransformUpdated.AddWeakLambda(this,
            [this](USceneComponent*, EUpdateTransformFlags, ETeleportType Mode)
            {
                if (Mode != ETeleportType::None) { bTeleported = true; }
            });
    }
    const auto* Move = CastChecked<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
    const bool bGround = (Move->IsMovingOnGround() || Move->IsDashing()) && FMath::Abs(Feet.Z) < 12;
    // A transform correction without a teleport flag must not sweep across all three markers.
    if (PreviousGround && !bTeleported)
    {
        const auto* Dash = Move->DashSettings.Get();
        const double DashSpeed = Dash && Dash->IsValidForDash() ? Dash->Distance / Dash->Duration : 0.;
        const double SpeedLimit = FMath::Max3(3000., DashSpeed, double(Move->GetExpeditionWalkSpeed()) * 1.25);
        bTeleported = FVector2D::Distance(FVector2D(Feet), *PreviousGround) > 15. + SpeedLimit * DeltaSeconds;
    }
    const bool bSilent = bRestorePending;
    if (bRestorePending)
    {
        AttachEffect(*Hero);
        bRestorePending = false;
        bPlayedQuack = true;
    }
    Advance(*Hero, Feet, bGround, DeltaSeconds);
    const bool bReady = !bInside && State.PhaseRemainingSeconds <= 0;
    Visuals->Update(Hero, State.PhaseRemainingSeconds, bReady, State.bRewardClaimed ? 4 : Stage, DeltaSeconds, bSilent);
    if (bReady && GetWorld()->GetTimeSeconds() >= NextHum)
    {
        PlayCue(FVector(GirlSavior::DuckSeal::Center,0), ECue::Hum);
        NextHum = GetWorld()->GetTimeSeconds() + 4.8;
    }
}

void AGirlSaviorDuckCurse::EndPlay(const EEndPlayReason::Type Reason)
{
    if (TrackedRoot.IsValid()) { TrackedRoot->TransformUpdated.Remove(TransformHandle); }
    RemoveEffect(false);
    for (const auto& Cue : Cues) { if (Cue.IsValid()) { Cue->Stop(); } }
    Super::EndPlay(Reason);
}
