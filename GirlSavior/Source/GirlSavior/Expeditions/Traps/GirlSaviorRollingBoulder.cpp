#include "Expeditions/Traps/GirlSaviorRollingBoulder.h"
#include "Expeditions/Traps/GirlSaviorBoulderDimensions.h"
#include "Camera/GirlSaviorPlayerCameraManager.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Kismet/GameplayStatics.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/Traps/GirlSaviorBoulderVisuals.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavAreas/NavArea_Null.h"

namespace GirlSavior::Boulder
{
using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
const FVector Plate(0,PlateY,5);
}

AGirlSaviorRollingBoulder::AGirlSaviorRollingBoulder()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Channel")));
    Visuals = CreateDefaultSubobject<UGirlSaviorBoulderVisuals>(TEXT("BoulderVisuals"));
    for (int32 Sign : {-1,1})
    {
        auto* End = CreateDefaultSubobject<UBoxComponent>(Sign < 0 ? TEXT("Grate") : TEXT("Receiver"));
        End->SetupAttachment(GetRootComponent());
        End->SetRelativeLocation({Sign < 0 ? -1025. : 990.,0,155});
        End->InitBoxExtent({Sign < 0 ? 175. : 170.,205,155});
        End->SetCollisionProfileName(TEXT("BlockAll"));
        End->CanCharacterStepUpOn = ECB_No;
        End->bDynamicObstacle = true;
        End->SetAreaClassOverride(UNavArea_Null::StaticClass());
    }
}

bool AGirlSaviorRollingBoulder::HasEarnedMovingReward(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    return Side.Kind == EGirlSaviorRuntimeCheckpointSideContentKind::Trap
        && Side.FamilyId == TEXT("RollingBoulder") && Side.VariantId == TEXT("Runtime.RollingBoulder.I.Trial")
        && Side.Phase == GirlSavior::Boulder::EPhase::Active
        && Side.PhaseRemainingSeconds > 0 && Side.PhaseRemainingSeconds < GirlSavior::Boulder::Travel
        && Side.MechanismStateId == TEXT("Rolling.TrialComplete");
}

bool AGirlSaviorRollingBoulder::IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    using namespace GirlSavior::Boulder;
    const bool bTrial = Side.VariantId == TEXT("Runtime.RollingBoulder.I.Trial");
    const double Remaining = Side.PhaseRemainingSeconds;
    if (Side.RoomId.IsNone() || Side.FamilyId != TEXT("RollingBoulder")
        || (!bTrial && Side.VariantId != TEXT("Runtime.RollingBoulder.I")
            && Side.VariantId != TEXT("Runtime.RollingBoulder.II") && Side.VariantId != TEXT("Runtime.RollingBoulder.III"))
        || Side.SourceId != FGirlSaviorSideChallenge::Source(Side.RoomId)
        || Side.Definition != FGirlSaviorSideChallenge::Definition(Side.FamilyId)
        || Side.RewardCacheId != (bTrial ? FGirlSaviorSideChallenge::Cache(Side.RoomId) : NAME_None)
        || Side.Kind != EGirlSaviorRuntimeCheckpointSideContentKind::Trap
        || Side.BoulderContacts.Num() > 128 || Side.BoulderContacts.Contains(NAME_None)
        || TSet<FName>(Side.BoulderContacts).Num() != Side.BoulderContacts.Num()) { return false; }
    if (Side.Phase == EPhase::Resolved)
    {
        return Remaining == 0 && ((Side.MechanismStateId == TEXT("Stopped") && !Side.bRewardClaimed)
            || (bTrial && Side.MechanismStateId == TEXT("Stopped.TrialComplete")));
    }
    const bool bCrossed = HasEarnedMovingReward(Side);
    const bool bLatched = Side.Phase == EPhase::Ready && (Side.MechanismStateId == TEXT("PlateHeld.Hero")
        || Side.MechanismStateId == TEXT("PlateHeld.Enemy"));
    if ((Side.bRewardClaimed && !bCrossed) || (!bLatched && !bCrossed && !Side.MechanismStateId.IsNone())) { return false; }
    const bool bValidDelay = bLatched ? FMath::Abs(Remaining-Total) <= DoorHalfWidth/Speed + UE_SMALL_NUMBER : Remaining == 0;
    return (Side.Phase == EPhase::Ready && bValidDelay && Side.BoulderContacts.IsEmpty())
        || (Side.Phase == EPhase::Active && Remaining > 0 && Remaining <= Total + DoorHalfWidth / Speed
            && (Remaining < Travel || Side.BoulderContacts.IsEmpty()));
}

bool AGirlSaviorRollingBoulder::TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, int32 Seed)
{
    if (!State.RoomId.IsNone() || !IsValidRecordedState(Side) || !Visuals->Build(Seed,!Side.RewardCacheId.IsNone())) return false;
    State = Side;
    SetActorTickEnabled(true);
    return TryRestore(Side);
}

void AGirlSaviorRollingBoulder::BindEncounter(AGirlSaviorExpeditionRoute& Route)
{
    BoundRoute = &Route;
    CombatEncounter = Route.GetBoundEncounter();
}

bool AGirlSaviorRollingBoulder::TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    if (!IsValidRecordedState(Side) || Side.RoomId != State.RoomId || Side.VariantId != State.VariantId) return false;
    // The verified live claim changes only the chest. Keep the roll, audio and impulses running.
    if (Side.bRewardClaimed && IsTrialRewardAvailable())
    {
        auto Expected = State;
        Expected.bRewardClaimed = true;
        if (FGirlSaviorRuntimeCheckpointSideContent::StaticStruct()->CompareScriptStruct(&Expected,&Side,0))
        {
            State.bRewardClaimed = true;
            return true;
        }
    }
    StopAudio();
    if (!IsAttackInProgress() || Side.Phase != GirlSavior::Boulder::EPhase::Active) ReleaseAttack();
    State = Side;
    SetActorTickEnabled(true);
    Knockbacks.Reset();
    TriggerId = Side.MechanismStateId == TEXT("PlateHeld.Hero") ? FName(TEXT("Hero")) :
        Side.MechanismStateId == TEXT("PlateHeld.Enemy") ? FName(TEXT("Enemy")) : NAME_None;
    PreviousPositions.Reset();
    bUsedDash = false;
    Stage = Side.MechanismStateId.ToString().EndsWith(TEXT(".TrialComplete")) ? 3 :
        IsAttackInProgress() && !Side.RewardCacheId.IsNone() ? 1 : 0;
    CrossingSide = 0;
    PreviousFeet.Reset();
    RefreshReward();
    Present();
    return true;
}

void AGirlSaviorRollingBoulder::Present()
{
    using namespace GirlSavior::Boulder;
    const bool bReady = State.Phase == EPhase::Ready;
    const bool bLatched = bReady && !State.MechanismStateId.IsNone();
    Visuals->Present(bReady ? -1.f : FMath::Max(.01f,float(Total-State.PhaseRemainingSeconds)),
        bLatched, Stage >= 1, Stage >= 2, Stage == 3);
}

double AGirlSaviorRollingBoulder::ClockRate() const
{
    const auto* Hero = CombatEncounter.IsValid() ? CombatEncounter->GetHero() : nullptr;
    const auto* Movement = Hero ? Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement()) : nullptr;
    // Ignore instantaneous dash velocity. Ordinary progression must not buy a free crossing.
    return Movement ? FMath::Clamp(double(Movement->GetExpeditionWalkSpeed()) / 500., 1., 2.) : 1.;
}

void AGirlSaviorRollingBoulder::UpdatePressurePlate()
{
    using namespace GirlSavior::Boulder;
    const FTransform Frame = GetActorTransform();
    FVector Contact = Plate;
    const auto StepsOnPlate = [&](ACharacter* Body, bool bHero)
    {
        if (!Body || !Body->GetActorEnableCollision()) return false;
        const auto* Health = Body->FindComponentByClass<UGirlSaviorDamageReceiverComponent>();
        if (!Health || !Health->IsAlive()) return false;
        FVector Feet = Frame.InverseTransformPosition(Body->GetActorLocation());
        Feet.Z -= Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const auto* Previous = PreviousPositions.Find(Body);
        const FVector From = Previous ? *Previous : Feet;
        PreviousPositions.Add(Body, Feet);
        if (!CrossesPressureTiles(From,Feet)) return false;
        Contact = Feet;
        // A straight run from either jamb should meet the rock at the same point in the crossing.
        // Freeze at footfall, since the hero may move while a competing attack owns the slot.
        const double Lateral = bHero ? FMath::Clamp(Feet.X,-DoorHalfWidth,DoorHalfWidth) : 0.;
        State.PhaseRemainingSeconds = Total - Lateral / Speed;
        return true;
    };
    if (State.MechanismStateId.IsNone())
    {
        for (auto It = PreviousPositions.CreateIterator(); It; ++It)
            if (!It.Key().IsValid()) It.RemoveCurrent();
        bool bPressed = StepsOnPlate(CombatEncounter->GetHero(),true);
        if (bPressed)
        {
            TriggerId = TEXT("Hero");
            const auto* Move = Cast<UGirlSaviorCharacterMovementComponent>(CombatEncounter->GetHero()->GetCharacterMovement());
            bUsedDash = Move && Move->IsDashing();
        }
        if (!bPressed)
        {
            for (const auto& [Key, Record] : CombatEncounter->LiveEnemies)
            {
                if (Record.bPublished && !Record.bDeathProcessed && StepsOnPlate(Key.Get(), false))
                {
                    TriggerId = CombatEncounter->GetCheckpointEnemyId(Record);
                    bPressed = true;
                    break;
                }
            }
        }
        if (!bPressed) return;
        PreviousPositions.Reset();
        State.MechanismStateId = TriggerId == TEXT("Hero") ? TEXT("PlateHeld.Hero") : TEXT("PlateHeld.Enemy");
        PlayCue(Contact,ECue::Click);
        Present();
    }
    // A passing foot latches the plate, including during another attack.
    if (IsAttackBlocked() || !TryReserveAttack()) return;
    State.Phase = EPhase::Active;
    State.MechanismStateId = NAME_None;
    if (!State.RewardCacheId.IsNone()) Stage = 1;
    Present();
}

void AGirlSaviorRollingBoulder::AdvanceTrial(FVector Feet, double Before, double After, bool bDashing)
{
    using namespace GirlSavior::Boulder;
    if (State.RewardCacheId.IsNone() || IsTrialComplete()) return;
    const FVector From = PreviousFeet.Get(Feet);
    PreviousFeet = Feet;
    constexpr double Limit = 820.;
    if (State.BoulderContacts.Contains(TEXT("Hero"))
        || FMath::Abs(Feet.Z) > 65 || FMath::Abs(From.Z) > 65
        || FMath::Max(FMath::Abs(From.X), FMath::Abs(Feet.X)) > Limit
        || FVector::Dist2D(From,Feet) > 220)
    {
        CrossingSide = 0;
        bUsedDash = false;
        Stage = 1;
        return;
    }
    // A dash on the approach can finish before the first foot crosses the near rim.
    bUsedDash |= bDashing;
    if (After >= Travel) return;
    // Clip the first sample to actual motion. Starting inside the lane during the warning is too early.
    const double Span = Before - After;
    const FVector Start = Before > Travel && Span > 0 ? FMath::Lerp(From,Feet,(Before-Travel)/Span) : From;
    if (FMath::Abs(Start.Y) >= Edge)
    {
        CrossingSide = Start.Y < 0 ? -1 : 1;
    }
    if (!CrossingSide) return;
    if (Feet.Y * CrossingSide >= Edge) { Stage = 1; return; }
    const bool bExited = Feet.Y * CrossingSide <= -Edge;
    const double Fraction = bExited ? (-Edge * CrossingSide - Start.Y) / (Feet.Y - Start.Y) : 1.;
    const double Remaining = FMath::Lerp(FMath::Min(Before,Travel),After,Fraction);
    const double HeroX = FMath::Lerp(Start.X,Feet.X,Fraction);
    // The sphere sweep owns contact. Extending its foremost point across the
    // entire lane would reject safe crossings beside the curved shoulder.
    if ((bExited && !bUsedDash) || Start.X <= X(Before) || HeroX <= X(Remaining) || Remaining <= 0)
    {
        if (Stage == 2) { Visuals->Reject(); PlayCue(Feet,ECue::Locked); }
        CrossingSide = 0;
        bUsedDash = false;
        Stage = 1;
        return;
    }
    if (!bExited)
    {
        if (Stage != 2) PlayCue(Feet,ECue::Cross);
        Stage = 2;
        return;
    }
    Stage = 3;
    State.MechanismStateId = TEXT("Rolling.TrialComplete");
    RefreshReward();
    if (auto* Route = BoundRoute.Get(); Route && Route->PendingSideCheckpointRoom.IsNone())
        Route->PendingSideCheckpointRoom = State.RoomId;
    PlayCue(Feet,ECue::Finish);
}

void AGirlSaviorRollingBoulder::Tick(float Seconds)
{
    using namespace GirlSavior::Boulder;
    Super::Tick(Seconds);
    if (!CombatEncounter.IsValid() && BoundRoute.IsValid()) CombatEncounter = BoundRoute->GetBoundEncounter();
    if (!CombatEncounter.IsValid() || !CombatEncounter->CanAdvanceRollingBoulder()) return;
    AdvanceKnockbacks(Seconds);
    const bool bWasStopped = State.Phase == EPhase::Resolved;
    if (bWasStopped)
    {
        if (Knockbacks.IsEmpty()) SetActorTickEnabled(false);
        return;
    }
    if (State.Phase == EPhase::Ready)
    {
        UpdatePressurePlate();
        return;
    }
    if (IsAttackInProgress())
    {
        const double Before = State.PhaseRemainingSeconds;
        const double After = FMath::Max(0.,Before-Seconds*ClockRate());
        State.PhaseRemainingSeconds = After;
        if (After < Travel) SweepContacts(X(Before),X(After));
        if (!IsValid(this)) return;
        if (auto* Hero = CombatEncounter->GetHero())
        {
            FVector Feet = GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
            Feet.Z -= Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            const auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
            AdvanceTrial(Feet,Before,After,Movement && Movement->IsDashing());
        }
        if (After == 0)
        {
            State.Phase = EPhase::Resolved;
            if (IsTrialComplete())
            {
                State.MechanismStateId = TEXT("Stopped.TrialComplete");
            }
            else
            {
                Stage = 0;
                State.MechanismStateId = TEXT("Stopped");
                if (!State.RewardCacheId.IsNone()) { Visuals->Reject(); PlayCue(Plate,ECue::Locked); }
            }
            ReleaseAttack();
            if (MovementAudio.IsValid()) MovementAudio->Stop();
            const FVector Impact(1160,0,Radius);
            PlayCue(Impact,ECue::Stop);
            if (auto* Camera = Cast<AGirlSaviorPlayerCameraManager>(UGameplayStatics::GetPlayerCameraManager(this,0)))
                Camera->PlayBoulderImpact(GetActorTransform().TransformPosition(Impact));
        }
        else
        {
            const bool bRolling = After <= Travel;
            const FVector Point(bRolling ? X(After) : StartX+Radius,0,60);
            if (Before > Travel && bRolling && MovementAudio.IsValid()) MovementAudio->Stop();
            if (!MovementAudio.IsValid() || !MovementAudio->IsPlaying())
                PlayCue(Point,bRolling ? ECue::Roll : ECue::Lift,float((bRolling ? After : After-Travel)/ClockRate()));
            if (MovementAudio.IsValid()) MovementAudio->SetWorldLocation(GetActorTransform().TransformPosition(Point));
        }
    }
    Present();
}

void AGirlSaviorRollingBoulder::EndPlay(const EEndPlayReason::Type Reason)
{
    StopAudio();
    ReleaseAttack();
    Super::EndPlay(Reason);
}

bool AGirlSaviorRollingBoulder::TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const
{
    if (!IsTrialRewardAvailable()) { return false; }
    Out = State;
    Out.bRewardClaimed = true;
    return true;
}

FTransform AGirlSaviorRollingBoulder::GetRewardChestTransform() const
{
    return FTransform(FRotator(0,-45,0), FVector(GirlSavior::Boulder::ChestX,GirlSavior::Boulder::ChestY,0)) * GetActorTransform();
}

void AGirlSaviorRollingBoulder::BindReward(AGirlSaviorLootCache& Cache, AGirlSaviorExpeditionRoute& Route)
{
    BindEncounter(Route);
    Reward = &Cache;
    RefreshReward();
}

void AGirlSaviorRollingBoulder::RefreshReward()
{
    if (auto* Cache = Reward.Get()) { Cache->SetActorHiddenInGame(!IsTrialComplete()); }
}
