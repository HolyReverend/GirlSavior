#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"
#include "Expeditions/Traps/GirlSaviorSlipDimensions.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorDashSettings.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Expeditions/Loot/GirlSaviorLootCache.h"
#include "Expeditions/GirlSaviorExpeditionRoute.h"
#include "Expeditions/Rooms/GirlSaviorSideChallenge.h"
#include "Expeditions/Traps/GirlSaviorSlipVisuals.h"
#include "Kismet/GameplayStatics.h"
#include "NavAreas/NavArea_Null.h"

namespace GirlSavior::Slip
{
using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
using FSide = FGirlSaviorRuntimeCheckpointSideContent;

int32 TierFor(FName Variant)
{
    if (Variant == TEXT("Runtime.SlipperyFloor.I") || Variant == TEXT("Runtime.SlipperyFloor.I.Trial")) { return 1; }
    if (Variant == TEXT("Runtime.SlipperyFloor.II") || Variant == TEXT("Runtime.SlipperyFloor.II.Trial")) { return 2; }
    return Variant == TEXT("Runtime.SlipperyFloor.III") ? 3 : 0;
}

FVector FeetOf(const ACharacter& Pawn)
{
    return Pawn.GetActorLocation() - FVector(0,0,Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}
}

AGirlSaviorSlipperyFloor* UGirlSaviorSlipperySurfaces::FindSurface(const ACharacter* Pawn)
{
    if (!Pawn || !Pawn->GetWorld()) { return nullptr; }
    const auto* Registry = Pawn->GetWorld()->GetSubsystem<UGirlSaviorSlipperySurfaces>();
    if (Registry)
    {
        for (const auto& Entry : Registry->Patches)
        {
            if (auto* Patch = Entry.Get(); Patch && Patch->IsSlipperyAt(*Pawn)) { return Patch; }
        }
    }
    return nullptr;
}

FVector UGirlSaviorSlipperySurfaces::WalkingIntent(const ACharacter& Pawn)
{
    const auto* Movement = Pawn.GetCharacterMovement();
    const FVector Input = Movement->GetCurrentAcceleration();
    // Direct path following can steer without populating Acceleration.
    return Input.IsNearlyZero() ? Movement->GetLastUpdateRequestedVelocity() : Input;
}

bool UGirlSaviorSlipperySurfaces::RejectDashOnWetFloor(const ACharacter* Pawn)
{
    auto* Floor = FindSurface(Pawn);
    if (!Floor) { return false; }
    const double Now = Floor->GetWorld()->GetTimeSeconds();
    if (Now >= Floor->NextDeniedTime)
    {
        const FVector Foot = Floor->GetActorTransform().InverseTransformPosition(GirlSavior::Slip::FeetOf(*Pawn));
        Floor->Visuals->CueDashDenied(Foot);
        Floor->PlayCue(Foot, 195, .18f, true);
        Floor->NextDeniedTime = Now + .33;
    }
    return true;
}

AGirlSaviorSlipperyFloor::AGirlSaviorSlipperyFloor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("PatchOrigin")));
    Visuals = CreateDefaultSubobject<UGirlSaviorSlipVisuals>(TEXT("PolishedStone"));
    Column = CreateDefaultSubobject<UBoxComponent>(TEXT("Pillar"));
    Column->SetupAttachment(GetRootComponent());
    Column->SetCollisionProfileName(TEXT("BlockAll"));
    Column->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Column->CanCharacterStepUpOn = ECB_No;
    Column->bDynamicObstacle = true;
    Column->SetAreaClassOverride(UNavArea_Null::StaticClass());
    Column->SetCanEverAffectNavigation(false);
    Vicinity = CreateDefaultSubobject<UBoxComponent>(TEXT("NearbyFeet"));
    Vicinity->SetupAttachment(GetRootComponent());
    Vicinity->SetCanEverAffectNavigation(false);
    Vicinity->InitBoxExtent({1,1,1});
    Vicinity->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Vicinity->SetCollisionResponseToAllChannels(ECR_Ignore);
    Vicinity->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Vicinity->SetGenerateOverlapEvents(true);
}

bool AGirlSaviorSlipperyFloor::IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    using namespace GirlSavior::Slip;
    const bool bTrial = Side.VariantId.ToString().EndsWith(TEXT(".Trial"));
    if (Side.RoomId.IsNone() || Side.FamilyId != TEXT("SlipperyFloor") || !TierFor(Side.VariantId)
        || Side.SourceId != FGirlSaviorSideChallenge::Source(Side.RoomId)
        || Side.Definition != FGirlSaviorSideChallenge::Definition(Side.FamilyId)
        || Side.RewardCacheId != (bTrial ? FGirlSaviorSideChallenge::Cache(Side.RoomId) : NAME_None)
        || Side.Kind != EGirlSaviorRuntimeCheckpointSideContentKind::Trap || Side.PhaseRemainingSeconds != 0.)
    {
        return false;
    }
    return (Side.Phase == EPhase::Ready && Side.MechanismStateId.IsNone() && !Side.bRewardClaimed)
        || (bTrial && Side.Phase == EPhase::Resolved && Side.MechanismStateId == TEXT("TrialComplete"));
}

bool AGirlSaviorSlipperyFloor::TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, int32 Seed)
{
    auto* Registry = GetWorld()->GetSubsystem<UGirlSaviorSlipperySurfaces>();
    if (!Registry || !State.RoomId.IsNone() || !IsValidRecordedState(Side)) { return false; }
    Geometry.Tier = GirlSavior::Slip::TierFor(Side.VariantId);
    Geometry.HalfSize = GirlSavior::Slip::HalfSize(Geometry.Tier);
    SurfaceSeed = Seed;
    Geometry.Start.X = -GirlSavior::Slip::TrialX(Geometry.Tier);
    Geometry.Finish.X = -Geometry.Start.X;
    Geometry.Chest = Geometry.Tier == 2 ? FVector2D(650,-355) : FVector2D(735,-180);
    if (!Visuals->Build(Geometry.Tier, Seed, !Side.RewardCacheId.IsNone())) { return false; }
    Vicinity->SetBoxExtent(FVector(Geometry.HalfSize + FVector2D(50,50), 180));
    if (Geometry.Tier == 2)
    {
        Column->SetRelativeLocation(FVector(GirlSavior::Slip::ColumnCenter(),155));
        Column->SetBoxExtent({85,85,155});
        Column->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Column->SetCanEverAffectNavigation(true);
    }
    State = Side;
    if (!TryRestore(Side)) { return false; }
    Registry->Patches.AddUnique(this);
    NextDropTime = GetWorld()->GetTimeSeconds() + .5;
    SetActorTickEnabled(true);
    return true;
}

bool AGirlSaviorSlipperyFloor::TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    if (!IsValidRecordedState(Side) || Side.RoomId != State.RoomId || Side.VariantId != State.VariantId) { return false; }
    State = Side;
    Trial.Stage = Side.Phase == GirlSavior::Slip::EPhase::Resolved ? 3 : 0;
    RevealDelay = 0;
    PreviousHero.Reset();
    RefreshReward();
    Visuals->SetTrialStage(Side.bRewardClaimed ? 4 : Trial.Stage, true);
    return true;
}

bool AGirlSaviorSlipperyFloor::TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const
{
    if (!IsTrialRewardAvailable()) { return false; }
    Out = State;
    Out.bRewardClaimed = true;
    return true;
}

FTransform AGirlSaviorSlipperyFloor::GetRewardChestTransform() const
{
    return FTransform(FRotator(0,135,0), FVector(Geometry.Chest,0)) * GetActorTransform();
}

void AGirlSaviorSlipperyFloor::BindReward(AGirlSaviorLootCache& Cache, AGirlSaviorExpeditionRoute& Route)
{
    RewardRoute = &Route;
    Reward = &Cache;
    RefreshReward();
}

void AGirlSaviorSlipperyFloor::RefreshReward()
{
    if (auto* Cache = Reward.Get())
    {
        // Route admission requires the query-only anchor even while the unopened reward is concealed.
        // IsTrapTrialRewardAvailable gates selection and verified claims.
        Cache->SetActorHiddenInGame(!IsTrialComplete());
    }
}

bool AGirlSaviorSlipperyFloor::IsSlipperyAt(const ACharacter& Pawn) const
{
    const auto* Movement = Pawn.GetCharacterMovement();
    if (!Movement || Movement->MovementMode != MOVE_Walking || Movement->HasAnimRootMotion()
        || Movement->CurrentRootMotion.HasOverrideVelocity()) { return false; }
    const FVector Local = GetActorTransform().InverseTransformPosition(GirlSavior::Slip::FeetOf(Pawn));
    if (FMath::Abs(Local.Z) > 8 || FMath::Abs(Local.X) > Geometry.HalfSize.X || FMath::Abs(Local.Y) > Geometry.HalfSize.Y) { return false; }
    if (const auto* Hero = Cast<AGirlSaviorCharacter>(&Pawn))
    {
        return Hero->GetDamageReceiver()->IsAlive();
    }
    const auto* Enemy = Cast<AGirlSaviorEnemyCharacter>(&Pawn);
    return Enemy && Enemy->GetDamageReceiver()->IsAlive() && IsValid(Enemy->Definition)
        && Enemy->Definition->Role == EGirlSaviorEnemyRole::Pursuer
        && Enemy->GetAttackComponent()->GetAttackPhase() == EGirlSaviorEnemyAttackPhase::Approach;
}

void AGirlSaviorSlipperyFloor::CheckTrial(const ACharacter* Hero, float DeltaSeconds)
{
    if (State.RewardCacheId.IsNone() || IsTrialComplete()) { return; }
    auto* Root = Hero ? Hero->GetRootComponent() : nullptr;
    if (TrackedRoot.Get() != Root)
    {
        if (TrackedRoot.IsValid()) { TrackedRoot->TransformUpdated.Remove(TransformHandle); }
        TrackedRoot = Root;
        bTeleported = true;
        if (Root)
        {
            TransformHandle = Root->TransformUpdated.AddWeakLambda(this,
                [this](USceneComponent*, EUpdateTransformFlags, ETeleportType Mode)
                {
                    if (Mode != ETeleportType::None) { bTeleported = true; }
                });
        }
    }
    const auto* Move = Hero ? Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement()) : nullptr;
    const FVector Local = Hero ? GetActorTransform().InverseTransformPosition(GirlSavior::Slip::FeetOf(*Hero)) : FVector::ZeroVector;
    const FVector2D To(Local);
    const bool bOnPath = Move && (Move->IsMovingOnGround() || Move->IsDashing()) && FMath::Abs(Local.Z) < 12;
    // A long frame can contain a whole dash and a short walking remainder.
    const auto* Dash = Move ? Move->DashSettings.Get() : nullptr;
    const double WalkSpeed = Move ? Move->GetExpeditionWalkSpeed() : 0.;
    const double DashSeconds = Dash && Dash->IsValidForDash() ? FMath::Min(DeltaSeconds, Dash->Duration) : 0.;
    const double DashTravel = DashSeconds > 0 ? DashSeconds * Dash->Distance / Dash->Duration : 0.;
    const double MaxStep = 15. + FMath::Max(3000. * FMath::Min(double(DeltaSeconds), .08),
        DashTravel + WalkSpeed * (DeltaSeconds - DashSeconds));
    ESurfaceCrossing Event = ESurfaceCrossing::None;
    if (bTeleported || !bOnPath || (PreviousHero && FVector2D::Distance(*PreviousHero, To) > MaxStep))
    {
        if (Trial.Stage) { Event = ESurfaceCrossing::Retry; }
        Trial.Stage = 0;
        PreviousHero.Reset();
    }
    else if (PreviousHero) { Event = Trial.Advance(Geometry, *PreviousHero, To); }
    bTeleported = false;
    if (bOnPath) { PreviousHero = To; }
    if (Event == ESurfaceCrossing::None) { return; }
    if (Event == ESurfaceCrossing::Finish)
    {
        State.Phase = GirlSavior::Slip::EPhase::Resolved;
        State.MechanismStateId = TEXT("TrialComplete");
        RevealDelay = .28f;
        if (auto* Route = RewardRoute.Get(); Route && Route->PendingSideCheckpointRoom.IsNone())
        {
            Route->PendingSideCheckpointRoom = State.RoomId;
        }
    }
    Visuals->SetTrialStage(Trial.Stage, false);
    const double Now = GetWorld()->GetTimeSeconds();
    if (Event == ESurfaceCrossing::Retry || Event == ESurfaceCrossing::WrongWay)
    {
        if (Now >= NextCorrectionTime)
        {
            Visuals->CueCorrection(Local);
            PlayCue(Local, 205, .14f, true);
            NextCorrectionTime = Now + .45;
        }
    }
    else { PlayCue(Local, 340 + Trial.Stage * 110, .2f); }
}

void AGirlSaviorSlipperyFloor::UpdateContacts(ACharacter& Hero)
{
    TArray<AActor*> Nearby;
    Vicinity->GetOverlappingActors(Nearby, ACharacter::StaticClass());
    Nearby.AddUnique(&Hero);
    const double Now = GetWorld()->GetTimeSeconds();
    for (AActor* Actor : Nearby)
    {
        auto* Pawn = CastChecked<ACharacter>(Actor);
        if (!IsSlipperyAt(*Pawn)) { continue; }
        const FVector Foot = GetActorTransform().InverseTransformPosition(GirlSavior::Slip::FeetOf(*Pawn));
        const FVector Velocity = Pawn->GetVelocity();
        const FVector Intent = UGirlSaviorSlipperySurfaces::WalkingIntent(*Pawn);
        const bool bMoving = Velocity.SizeSquared2D() > 25.;
        const bool bBraking = bMoving && (Intent.IsNearlyZero()
            || FVector::DotProduct(Intent.GetSafeNormal2D(),Velocity.GetSafeNormal2D()) < .93);
        auto& Contact = Contacts.FindOrAdd(Pawn);
        if (bMoving && !Contact.bMoving && Now >= NextRustleTime)
        {
            PlayCue(Foot, 240, .13f, true);
            NextRustleTime = Now + 1.1;
        }
        if (bMoving && Now >= NextGlideTime)
        {
            PlayCue(Foot, bBraking ? 158 : 125, .075f, true);
            NextGlideTime = Now + .14;
        }
        if (!bMoving && Contact.bMoving) { PlayCue(Foot, 310, .11f, true); }
        Contact.Foot = Foot;
        Contact.bMoving = bMoving;
        Visuals->SetFootContact(Pawn, Foot, GetActorTransform().InverseTransformVectorNoScale(Velocity), bBraking, true);
    }
    for (auto It = Contacts.CreateIterator(); It; ++It)
    {
        ACharacter* Pawn = It.Key().Get();
        if (Pawn && Nearby.Contains(Pawn) && IsSlipperyAt(*Pawn)) { continue; }
        if (Pawn)
        {
            Visuals->SetFootContact(Pawn, It.Value().Foot, FVector::ZeroVector, false, false);
            if (It.Value().bMoving && Pawn->GetCharacterMovement()->IsMovingOnGround())
            {
                PlayCue(It.Value().Foot, 85, .17f, true);
            }
        }
        It.RemoveCurrent();
    }
    if (Now >= NextDropTime && Contacts.IsEmpty())
    {
        const double Drift = FMath::Sin(Now * 1.37);
        PlayCue({Drift * 180., FMath::Cos(Now) * 145., 0}, 840 + Drift * 90, .052f);
        NextDropTime = Now + 4.7 + Drift;
    }
}

void AGirlSaviorSlipperyFloor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (RevealDelay > 0 && (RevealDelay -= DeltaSeconds) <= 0) { RefreshReward(); }
    auto* Hero = Cast<AGirlSaviorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    CheckTrial(Hero && Hero->GetDamageReceiver()->IsAlive() ? Hero : nullptr, DeltaSeconds);
    if (!Hero || (FVector::DistSquared2D(Hero->GetActorLocation(), GetActorLocation()) > FMath::Square(2400.)
        && Contacts.IsEmpty())) { return; }
    UpdateContacts(*Hero);
}

void AGirlSaviorSlipperyFloor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (TrackedRoot.IsValid()) { TrackedRoot->TransformUpdated.Remove(TransformHandle); }
    if (auto* Registry = GetWorld()->GetSubsystem<UGirlSaviorSlipperySurfaces>()) { Registry->Patches.Remove(this); }
    for (const auto& Cue : Cues) { if (Cue.IsValid()) { Cue->Stop(); } }
    Contacts.Reset();
    Super::EndPlay(Reason);
}
