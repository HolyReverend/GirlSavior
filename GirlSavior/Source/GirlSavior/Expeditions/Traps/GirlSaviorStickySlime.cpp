#include "Expeditions/Traps/GirlSaviorStickySlime.h"

#include "Characters/GirlSaviorCharacter.h"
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
#include "Expeditions/Traps/GirlSaviorSlimeVisuals.h"
#include "Kismet/GameplayStatics.h"
#include "NavAreas/NavArea_Null.h"

namespace GirlSavior::Slime
{
using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
using FSide = FGirlSaviorRuntimeCheckpointSideContent;

int32 TierFor(FName Variant)
{
    if (Variant == TEXT("Runtime.StickySlime.I") || Variant == TEXT("Runtime.StickySlime.I.Trial")) { return 1; }
    if (Variant == TEXT("Runtime.StickySlime.II") || Variant == TEXT("Runtime.StickySlime.II.Trial")) { return 2; }
    return Variant == TEXT("Runtime.StickySlime.III") ? 3 : 0;
}

FVector FeetOf(const ACharacter& Pawn)
{
    return Pawn.GetActorLocation() - FVector(0,0,Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}
}

float UGirlSaviorSlimeSurfaces::WalkingFactor(const ACharacter* Pawn)
{
    if (!Pawn || !Pawn->GetWorld()) { return 1.f; }
    const auto* Registry = Pawn->GetWorld()->GetSubsystem<UGirlSaviorSlimeSurfaces>();
    if (Registry)
    {
        for (const auto& Entry : Registry->Patches)
        {
            if (const auto* Patch = Entry.Get(); Patch && Patch->IsStickyAt(*Pawn)) { return .65f; }
        }
    }
    return 1.f;
}

AGirlSaviorStickySlime::AGirlSaviorStickySlime()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("PatchOrigin")));
    Visuals = CreateDefaultSubobject<UGirlSaviorSlimeVisuals>(TEXT("Spill"));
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

bool AGirlSaviorStickySlime::IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    using namespace GirlSavior::Slime;
    const bool bTrial = Side.VariantId.ToString().EndsWith(TEXT(".Trial"));
    if (Side.RoomId.IsNone() || Side.FamilyId != TEXT("StickySlime") || !TierFor(Side.VariantId)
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

bool AGirlSaviorStickySlime::TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, int32 Seed)
{
    auto* Registry = GetWorld()->GetSubsystem<UGirlSaviorSlimeSurfaces>();
    if (!Registry || !State.RoomId.IsNone() || !IsValidRecordedState(Side)) { return false; }
    Geometry = FGirlSaviorSlimeGeometry::Make(GirlSavior::Slime::TierFor(Side.VariantId));
    if (!Visuals->Build(Geometry, Seed, !Side.RewardCacheId.IsNone())) { return false; }
    Vicinity->SetRelativeLocation(FVector(Geometry.Bounds.GetCenter(), 0));
    Vicinity->SetBoxExtent(FVector(Geometry.Bounds.GetExtent() + FVector2D(50,50), 180));
    Visuals->OnBubbleBurst.AddUObject(this, &AGirlSaviorStickySlime::HandleBubbleBurst);
    if (Geometry.ColumnHalfWidth > 0)
    {
        Column->SetRelativeLocation(FVector(Geometry.ColumnCenter,155));
        Column->SetBoxExtent({Geometry.ColumnHalfWidth,Geometry.ColumnHalfWidth,155});
        Column->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Column->SetCanEverAffectNavigation(true);
    }
    State = Side;
    if (!TryRestore(Side)) { return false; }
    Registry->Patches.AddUnique(this);
    NextBubbleTime = GetWorld()->GetTimeSeconds() + .5;
    SetActorTickEnabled(true);
    return true;
}

bool AGirlSaviorStickySlime::TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    if (!IsValidRecordedState(Side) || Side.RoomId != State.RoomId || Side.VariantId != State.VariantId) { return false; }
    State = Side;
    Trial.Stage = Side.Phase == GirlSavior::Slime::EPhase::Resolved ? 3 : 0;
    RevealDelay = 0;
    PreviousHero.Reset();
    RefreshReward();
    Visuals->SetTrialStage(Side.bRewardClaimed ? 4 : Trial.Stage, true);
    return true;
}

bool AGirlSaviorStickySlime::TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const
{
    if (!IsTrialRewardAvailable()) { return false; }
    Out = State;
    Out.bRewardClaimed = true;
    return true;
}

FTransform AGirlSaviorStickySlime::GetRewardChestTransform() const
{
    return FTransform(FRotator(0,135,0), FVector(Geometry.Chest,0)) * GetActorTransform();
}

void AGirlSaviorStickySlime::BindReward(AGirlSaviorLootCache& Cache, AGirlSaviorExpeditionRoute& Route)
{
    RewardRoute = &Route;
    Reward = &Cache;
    RefreshReward();
}

void AGirlSaviorStickySlime::RefreshReward()
{
    if (auto* Cache = Reward.Get())
    {
        // Route admission requires the query-only anchor even while the unopened reward is concealed.
        // IsTrapTrialRewardAvailable gates selection and verified claims.
        Cache->SetActorHiddenInGame(!IsTrialComplete());
    }
}

bool AGirlSaviorStickySlime::IsStickyAt(const ACharacter& Pawn) const
{
    const auto* Movement = Pawn.GetCharacterMovement();
    if (!Movement || Movement->MovementMode != MOVE_Walking || Movement->HasAnimRootMotion()
        || Movement->CurrentRootMotion.HasOverrideVelocity()) { return false; }
    const FVector Local = GetActorTransform().InverseTransformPosition(GirlSavior::Slime::FeetOf(Pawn));
    if (FMath::Abs(Local.Z) > 8 || !Geometry.Contains(FVector2D(Local))) { return false; }
    if (const auto* Hero = Cast<AGirlSaviorCharacter>(&Pawn))
    {
        return Hero->GetDamageReceiver()->IsAlive();
    }
    const auto* Enemy = Cast<AGirlSaviorEnemyCharacter>(&Pawn);
    return Enemy && Enemy->GetDamageReceiver()->IsAlive() && IsValid(Enemy->Definition)
        && Enemy->Definition->Role == EGirlSaviorEnemyRole::Pursuer
        && Enemy->GetAttackComponent()->GetAttackPhase() == EGirlSaviorEnemyAttackPhase::Approach;
}

void AGirlSaviorStickySlime::CheckTrial(const ACharacter* Hero, float DeltaSeconds)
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
    const FVector Local = Hero ? GetActorTransform().InverseTransformPosition(GirlSavior::Slime::FeetOf(*Hero)) : FVector::ZeroVector;
    const FVector2D To(Local);
    const bool bOnPath = Move && (Move->IsMovingOnGround() || Move->IsDashing()) && FMath::Abs(Local.Z) < 12;
    const double MaxStep = FMath::Min(250., 15. + 3000. * DeltaSeconds);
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
        State.Phase = GirlSavior::Slime::EPhase::Resolved;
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

void AGirlSaviorStickySlime::UpdateContacts(ACharacter& Hero)
{
    TArray<AActor*> Nearby;
    Vicinity->GetOverlappingActors(Nearby, ACharacter::StaticClass());
    Nearby.AddUnique(&Hero);
    bHasWetContacts = false;
    const double Now = GetWorld()->GetTimeSeconds();
    for (AActor* Actor : Nearby)
    {
        auto* Pawn = CastChecked<ACharacter>(Actor);
        if (!IsStickyAt(*Pawn)) { continue; }
        // The movement substep can start dry and end wet. Publish the new cap before the next frame.
        auto* Movement = Pawn->GetCharacterMovement();
        Movement->Velocity = Movement->Velocity.GetClampedToMaxSize2D(Movement->GetMaxSpeed());
        Movement->UpdateComponentVelocity();
        const FVector Foot = GetActorTransform().InverseTransformPosition(GirlSavior::Slime::FeetOf(*Pawn));
        auto& Contact = Contacts.FindOrAdd(Pawn);
        if (Contact.bWet) { Contact.Distance += FVector::Dist2D(Foot, Contact.Foot); }
        if ((!Contact.bWet || Contact.Distance > 95) && Now >= NextStepTime)
        {
            PlayCue(Foot, Contact.bWet ? 116 : 154, Contact.bWet ? .09f : .19f);
            Contact.Distance = 0;
            NextStepTime = Now + .17;
        }
        Contact.Foot = Foot;
        Contact.bWet = true;
        bHasWetContacts = true;
        Visuals->SetFootContact(Pawn, Foot, true, false);
    }
    for (auto It = Contacts.CreateIterator(); It; ++It)
    {
        ACharacter* Pawn = It.Key().Get();
        if (!Pawn) { It.RemoveCurrent(); continue; }
        auto& Contact = It.Value();
        if (!Contact.bWet || (Nearby.Contains(Pawn) && IsStickyAt(*Pawn))) { continue; }
        const bool bPeel = !Contact.bReleased && Pawn->GetCharacterMovement()->IsMovingOnGround();
        Visuals->SetFootContact(Pawn, Contact.Foot, false, bPeel);
        if (bPeel) { PlayCue(Contact.Foot, 265, .18f, true); }
        Contact.bReleased |= bPeel;
        Contact.Distance = 0;
        Contact.bWet = false;
    }
}

void AGirlSaviorStickySlime::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (RevealDelay > 0 && (RevealDelay -= DeltaSeconds) <= 0) { RefreshReward(); }
    auto* Hero = Cast<AGirlSaviorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    CheckTrial(Hero && Hero->GetDamageReceiver()->IsAlive() ? Hero : nullptr, DeltaSeconds);
    if (!Hero || (FVector::DistSquared2D(Hero->GetActorLocation(), GetActorLocation()) > FMath::Square(2400.)
        && !bHasWetContacts)) { return; }
    UpdateContacts(*Hero);
}

void AGirlSaviorStickySlime::HandleBubbleBurst(FVector LocalPoint)
{
    const double Now = GetWorld()->GetTimeSeconds();
    const auto* Hero = UGameplayStatics::GetPlayerCharacter(this, 0);
    if (!Hero || Now < NextBubbleTime || Now < NextStepTime
        || FVector::DistSquared2D(Hero->GetActorLocation(),GetActorTransform().TransformPosition(LocalPoint)) > FMath::Square(830.))
    {
        return;
    }
    const float Variation = float(FMath::Sin(LocalPoint.X * .037 + LocalPoint.Y * .019));
    PlayCue(LocalPoint, 175.f + 36.f * Variation, .08f, true);
    NextBubbleTime = Now + 1.15 + .35 * Variation;
}

void AGirlSaviorStickySlime::EndPlay(const EEndPlayReason::Type Reason)
{
    Visuals->OnBubbleBurst.RemoveAll(this);
    if (TrackedRoot.IsValid()) { TrackedRoot->TransformUpdated.Remove(TransformHandle); }
    if (auto* Registry = GetWorld()->GetSubsystem<UGirlSaviorSlimeSurfaces>()) { Registry->Patches.Remove(this); }
    for (const auto& Cue : Cues) { if (Cue.IsValid()) { Cue->Stop(); } }
    Contacts.Reset();
    Super::EndPlay(Reason);
}
