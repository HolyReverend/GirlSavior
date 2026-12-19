#include "Enemies/GirlSaviorEnemyCharacter.h"

#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Encounters/GirlSaviorCombatEncounter.h"
#include "Enemies/GirlSaviorEnemyAIController.h"
#include "Enemies/GirlSaviorEnemyMovementComponent.h"
#include "Enemies/GirlSaviorEnemyAttackComponent.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Enemies/GirlSaviorShieldbearerVisualComponent.h"
#include "Enemies/GirlSaviorSummonerVisualComponent.h"
#include "Enemies/GirlSaviorBurrowerVisualComponent.h"
#include "Combat/GirlSaviorTestProjectile.h"
#include "Engine/StaticMesh.h"
#include "Engine/TriggerBox.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorEnemy, Log, All);

namespace
{
bool DoesArenaFitUprightCapsule(const FTransform& ArenaTransform, const FVector& ArenaExtent,
    const FVector& Center, double Radius, double HalfHeight)
{
    const FVector LocalCenter = ArenaTransform.InverseTransformPositionNoScale(Center);
    const FVector LocalVertical = ArenaTransform.InverseTransformVectorNoScale(FVector::UpVector).GetAbs();
    const FVector CapsuleExtent = FVector(Radius) + LocalVertical * (HalfHeight - Radius);
    const FVector RequiredExtent = LocalCenter.GetAbs() + CapsuleExtent;
    return RequiredExtent.X <= ArenaExtent.X && RequiredExtent.Y <= ArenaExtent.Y
        && RequiredExtent.Z <= ArenaExtent.Z;
}
}

AGirlSaviorEnemyCharacter::AGirlSaviorEnemyCharacter(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<UGirlSaviorEnemyMovementComponent>(ACharacter::CharacterMovementComponentName))
{
    AIControllerClass = AGirlSaviorEnemyAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;

    UCapsuleComponent* Capsule = GetCapsuleComponent();
    Capsule->InitCapsuleSize(34.f, 88.f);
    Capsule->SetCollisionObjectType(ECC_Pawn);
    Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Capsule->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
    Capsule->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Ignore);
    Capsule->SetCanEverAffectNavigation(false);
    Capsule->CanCharacterStepUpOn = ECB_No;
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetCanEverAffectNavigation(false);
    Tags.AddUnique(TEXT("DashHardBlocker"));

    DamageReceiver = CreateDefaultSubobject<UGirlSaviorDamageReceiverComponent>(TEXT("DamageReceiver"));
    Attack = CreateDefaultSubobject<UGirlSaviorEnemyAttackComponent>(TEXT("Attack"));
    BodyVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyVisual"));
    BodyVisual->SetupAttachment(Capsule);
    BodyVisual->SetRelativeLocation(FVector(0, 0, -8));
    BodyVisual->SetRelativeScale3D(FVector(0.64, 0.64, 1.5));
    BodyVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BodyVisual->SetGenerateOverlapEvents(false);
    BodyVisual->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Placeholder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (Placeholder.Succeeded())
    {
        BodyVisual->SetStaticMesh(Placeholder.Object);
    }

    AttackVisual = CreateDefaultSubobject<ULineBatchComponent>(TEXT("AttackVisual"));
    AttackVisual->SetupAttachment(Capsule);
    AttackVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    AttackVisual->SetCanEverAffectNavigation(false);
    AttackVisual->PrimaryComponentTick.bStartWithTickEnabled = false;
}

// This registration path also works for a deferred spawn after its definition and encounter are assigned.
bool AGirlSaviorEnemyCharacter::InitializeForEncounter(AGirlSaviorCombatEncounter& InEncounter)
{
    if (bRetired || (Encounter && Encounter != &InEncounter))
    {
        return false;
    }
    if (bEncounterInitialized)
    {
        return DamageReceiver->IsAlive();
    }
    if (!Definition || !Definition->IsValidForSpawn() || !AttackVisual->IsRegistered())
    {
        UE_LOG(LogGirlSaviorEnemy, Warning, TEXT("%s cannot activate without valid enemy tuning and a warning visual."), *GetName());
        return false;
    }
    if (IsArenaElite(Definition->Role) && !TryCaptureStonebreakerArena())
    {
        UE_LOG(LogGirlSaviorEnemy, Warning, TEXT("%s requires fixture room bounds containing its authored home capsule."),
            *GetName());
        return false;
    }
    if (!GetController())
    {
        SpawnDefaultController();
    }
    AGirlSaviorEnemyAIController* AI = Cast<AGirlSaviorEnemyAIController>(GetController());
    if (!AI || !DamageReceiver->InitializeVitals(Definition->Vitals, EGirlSaviorFaction::Enemy))
    {
        UE_LOG(LogGirlSaviorEnemy, Warning, TEXT("%s cannot activate without AI possession and valid vitals."), *GetName());
        return false;
    }

    Encounter = &InEncounter;
    // Only the first admission needs a capture before combat starts. Restore
    // binds the attack from its saved state and requires an unbound component.
    if (InEncounter.NeedsInitialPassageSnapshot())
    {
        Attack->PrepareHeldEncounter(InEncounter, *Definition, *AttackVisual);
    }
    GetCapsuleComponent()->SetCapsuleSize(Definition->CapsuleRadius, Definition->CapsuleHalfHeight);
    ClearSupportWalkSpeedMultiplier();
    DamageReceiver->OnDied.AddUObject(this, &AGirlSaviorEnemyCharacter::HandleDeath);
    bEncounterInitialized = true;
    if (IsRiftWeaver()) { RefreshRiftWeaverVisuals(); }
    if (Definition->Role == EGirlSaviorEnemyRole::Burrower)
    {
        auto* BurrowerVisual = NewObject<UGirlSaviorBurrowerVisualComponent>(this);
        BurrowerVisual->RegisterComponent();
        BurrowerVisual->InitializeVisual();
    }
    if (IsSummoner())
    {
        SummonerVisual = NewObject<UGirlSaviorSummonerVisualComponent>(this);
        SummonerVisual->RegisterComponent();
        SummonerVisual->InitializeVisual();
    }
    if (Definition->Role == EGirlSaviorEnemyRole::Shieldbearer)
    {
        ShieldVisual = NewObject<UGirlSaviorShieldbearerVisualComponent>(this);
        ShieldVisual->RegisterComponent();
        ShieldVisual->InitializeVisual();
    }
    return true;
}

bool AGirlSaviorEnemyCharacter::IsSummoner() const
{
    return Definition && Definition->Role == EGirlSaviorEnemyRole::Summoner;
}

float AGirlSaviorEnemyCharacter::GetSummonProgress() const
{
    return IsSummoning() ? FMath::Clamp((GetWorld()->GetTimeSeconds() - *SummonStartedAt) / RitualSeconds, 0., 1.) : 0.;
}

bool AGirlSaviorEnemyCharacter::IsSummonRecovering() const
{
    return RecoverUntil > 0 && GetWorld()->GetTimeSeconds() < RecoverUntil;
}

void AGirlSaviorEnemyCharacter::BeginSummon(double Now)
{
    SummonStartedAt = Now;
    SetActorRotation((Encounter->GetHero()->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
    if (auto* AI = Cast<AGirlSaviorEnemyAIController>(GetController()))
    {
        AI->PauseApproach();
    }
    GetCharacterMovement()->StopMovementImmediately();
}

void AGirlSaviorEnemyCharacter::FinishSummon(bool bArrived)
{
    SummonStartedAt.Reset();
    const double Now = GetWorld()->GetTimeSeconds();
    NextSummonAt = Now + 8.0;
    RecoverUntil = bArrived ? Now + 0.7 : 0.;
}

bool AGirlSaviorEnemyCharacter::IsShieldRaised() const
{
    return !bRetired && Definition && Definition->Role == EGirlSaviorEnemyRole::Shieldbearer
        && Attack->GetAttackPhase() == EGirlSaviorEnemyAttackPhase::Approach;
}

bool AGirlSaviorEnemyCharacter::TryBlockDirectPhysicalShot(const FVector& DirectionTowardSource,
    const AGirlSaviorTestProjectile* Projectile)
{
    if (!IsShieldRaised() || DirectionTowardSource.ContainsNaN()) { return false; }
    const FVector Incoming = DirectionTowardSource.GetSafeNormal2D();
    const double Edge = FMath::Cos(FMath::DegreesToRadians(double(Definition->GuardHalfAngleDegrees)));
    if (Incoming.IsZero() || FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), Incoming) + UE_DOUBLE_SMALL_NUMBER < Edge)
    {
        return false;
    }

    // Merge pellet feedback on this body only. Each contact still tests the current bearing.
    if (Projectile && Projectile->GetShotGroupId() > 0)
    {
        const double Now = GetWorld()->GetTimeSeconds();
        for (auto It = BlockCueExpiryByShotGroup.CreateIterator(); It; ++It)
        {
            if (It.Value() <= Now) { It.RemoveCurrent(); }
        }
        if (BlockCueExpiryByShotGroup.Contains(Projectile->GetShotGroupId())) { return true; }
        BlockCueExpiryByShotGroup.Add(Projectile->GetShotGroupId(), Now + Projectile->GetCombatLifetimeSeconds());
    }
    if (ShieldVisual)
    {
        ShieldVisual->ShowBlock();
    }
    return true;
}

// Registration owns the population place before any path request or attack can be made.
void AGirlSaviorEnemyCharacter::ActivateForEncounter()
{
    auto* AI = Cast<AGirlSaviorEnemyAIController>(GetController());
    if (bEncounterInitialized && !bRetired && !bExpeditionCheckpointHeld && AI && IsValid(Encounter))
    {
        Attack->ActivateForEncounter(*Encounter, *Definition, *AttackVisual);
        AI->ActivateForEncounter(*Encounter);
    }
}

bool AGirlSaviorEnemyCharacter::TryCaptureExpeditionCheckpointState(FGirlSaviorExpeditionCheckpointEnemy& Out,
    bool bHoldsDangerousAttackSlot) const
{
    if (!bEncounterInitialized || bRetired || !IsValid(Definition) || !DamageReceiver->IsAlive()
        || !Attack->TryCaptureExpeditionCheckpoint(Out.Attack, bHoldsDangerousAttackSlot))
    {
        return false;
    }
    if (IsRiftWeaver())
    {
        const double Now = GetWorld()->GetTimeSeconds();
        Out.StepCooldown = FMath::Max(0., NextRiftStepAt - Now);
        Out.SeamCooldown = FMath::Max(0., NextSeamAt - Now);
        Out.RiftRecovery = FMath::Max(0., RiftRecoveryEnd - Now);
        Out.StepWindup = bRiftStepping ? FMath::Max(0., RiftPhaseEnd - Now) : 0.;
        Out.RiftExit = RiftExit;
        if (SeamAttackId)
        {
            auto& Saved = Out.Attack;
            Saved.AttackId = SeamAttackId;
            Saved.bHoldsDangerousAttackSlot = bHoldsDangerousAttackSlot;
            Saved.Phase = bSeamWarning ? EGirlSaviorEnemyAttackPhase::Preparation : EGirlSaviorEnemyAttackPhase::Active;
            Saved.PhaseRemainingSeconds = FMath::Max(0., (bSeamWarning ? RiftPhaseEnd : SeamEnd) - Now);
            Saved.Direction = SeamAxis;
            Saved.Origin = SeamOrigin;
            Saved.FloorStart = SeamCenter - SeamAxis * SeamHalfLength;
            Saved.FloorEnd = SeamCenter + SeamAxis * SeamHalfLength;
        }
    }
    Out.Role = Definition->Role;
    Out.Definition = GetExpeditionCheckpointDefinitionPath();
    Out.Location = GetActorLocation();
    Out.Rotation = GetActorRotation();
    Out.Health = DamageReceiver->GetHealth();
    Out.MaximumHealth = DamageReceiver->GetMaxHealth();
    Out.Barrier = DamageReceiver->GetBarrier();
    return !Out.Definition.IsNull();
}

FSoftObjectPath AGirlSaviorEnemyCharacter::GetExpeditionCheckpointDefinitionPath() const
{
    const UGirlSaviorEnemyDefinition* SourceDefinition = Definition.Get();
    if (SourceDefinition && SourceDefinition->GetOuter() == this)
    {
        SourceDefinition = GetClass()->GetDefaultObject<AGirlSaviorEnemyCharacter>()->Definition.Get();
    }
    return FSoftObjectPath(SourceDefinition);
}

bool AGirlSaviorEnemyCharacter::TryApplyExpeditionCheckpointStateHeld(const FGirlSaviorExpeditionCheckpointEnemy& Saved)
{
    if (!bEncounterInitialized || bRetired || bExpeditionCheckpointHeld || !IsValid(Encounter) || !IsValid(Definition)
        || Saved.Role != Definition->Role || Saved.Definition != GetExpeditionCheckpointDefinitionPath()
        || Saved.MaximumHealth != DamageReceiver->GetMaxHealth() || Saved.Location.ContainsNaN()
        || Saved.Rotation.ContainsNaN() || !DamageReceiver->TryRestoreEnemyExpeditionVitals(Saved.Health, Saved.Barrier)
        || !Attack->TryApplyExpeditionCheckpointHeld(*Encounter, *Definition, *AttackVisual,
            IsRiftWeaver() ? FGirlSaviorExpeditionCheckpointAttack{} : Saved.Attack))
    {
        return false;
    }
    if (IsRiftWeaver())
    {
        NextRiftStepAt = Saved.StepCooldown;
        NextSeamAt = Saved.SeamCooldown;
        RiftRecoveryEnd = Saved.RiftRecovery;
        bRiftStepping = Saved.StepWindup > 0;
        RiftExit = Saved.RiftExit;
        SeamAttackId = Saved.Attack.AttackId;
        bSeamWarning = Saved.Attack.Phase == EGirlSaviorEnemyAttackPhase::Preparation;
        bSeamActive = Saved.Attack.Phase == EGirlSaviorEnemyAttackPhase::Active;
        SeamOrigin = Saved.Attack.Origin;
        SeamAxis = Saved.Attack.Direction;
        SeamCenter = (Saved.Attack.FloorEnd + Saved.Attack.FloorStart) * .5;
        SeamHalfLength = FVector::Distance(Saved.Attack.FloorStart, Saved.Attack.FloorEnd) * .5;
        RiftPhaseEnd = bSeamWarning ? Saved.Attack.PhaseRemainingSeconds : Saved.StepWindup;
        SeamEnd = Saved.Attack.PhaseRemainingSeconds;
    }
    // Preserve the authored arena home when applying a saved combat pose.
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetComponentTickEnabled(false);
    SetActorLocationAndRotation(Saved.Location, Saved.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
    bExpeditionCheckpointHeld = true;
    return GetActorLocation().Equals(Saved.Location) && GetActorRotation().Equals(Saved.Rotation);
}

void AGirlSaviorEnemyCharacter::ReleaseExpeditionCheckpointState()
{
    if (!bExpeditionCheckpointHeld || bRetired || !IsValid(Encounter))
    {
        return;
    }
    bExpeditionCheckpointHeld = false;
    GetCharacterMovement()->SetComponentTickEnabled(true);
    if (IsRiftWeaver())
    {
        const double Now = GetWorld()->GetTimeSeconds();
        NextRiftStepAt += Now;
        NextSeamAt += Now;
        RiftRecoveryEnd += Now;
        RiftPhaseEnd += Now;
        SeamEnd += Now;
        if (const auto* Hero = Encounter->GetHero())
        {
            LastSeamFeet = Hero->GetActorLocation() - FVector(0,0,Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        }
    }
    Attack->ReleaseExpeditionCheckpointAttack();
    if (auto* AI = Cast<AGirlSaviorEnemyAIController>(GetController()))
    {
        AI->ActivateForEncounter(*Encounter);
    }
}

bool AGirlSaviorEnemyCharacter::IsInFixtureRoom(const FVector& Location) const
{
    if (Definition && IsArenaElite(Definition->Role) && bEncounterInitialized)
    {
        const FVector Local = StonebreakerArenaTransform.InverseTransformPositionNoScale(Location);
        return FBox(-StonebreakerArenaExtent, StonebreakerArenaExtent).IsInsideOrOn(Local);
    }
    if (!FixtureRoomBounds)
    {
        return true;
    }
    const auto* Box = CastChecked<UBoxComponent>(FixtureRoomBounds->GetCollisionComponent());
    const FVector Extent = Box->GetScaledBoxExtent();
    const FVector Local = Box->GetComponentTransform().InverseTransformPositionNoScale(Location);
    return FBox(-Extent, Extent).IsInsideOrOn(Local);
}

const UBoxComponent* AGirlSaviorEnemyCharacter::GetStonebreakerArenaAtAuthoredHome() const
{
    if (!IsValid(Definition) || !IsArenaElite(Definition->Role)
        || !IsValid(FixtureRoomBounds) || FixtureRoomBounds->GetWorld() != GetWorld())
    {
        return nullptr;
    }
    const auto* Box = Cast<UBoxComponent>(FixtureRoomBounds->GetCollisionComponent());
    if (!IsValid(Box))
    {
        return nullptr;
    }
    const FTransform& ArenaTransform = Box->GetComponentTransform();
    const FVector ArenaExtent = Box->GetScaledBoxExtent();
    const double CapsuleScale = GetCapsuleComponent()->GetShapeScale();
    return CapsuleScale > 0.0 && DoesArenaFitUprightCapsule(ArenaTransform, ArenaExtent, GetActorLocation(),
        Definition->CapsuleRadius * CapsuleScale, Definition->CapsuleHalfHeight * CapsuleScale) ? Box : nullptr;
}

bool AGirlSaviorEnemyCharacter::TryCaptureStonebreakerArena()
{
    const UBoxComponent* Box = GetStonebreakerArenaAtAuthoredHome();
    if (!Box)
    {
        return false;
    }
    StonebreakerArenaTransform = Box->GetComponentTransform();
    StonebreakerArenaExtent = Box->GetScaledBoxExtent();
    StonebreakerHomeTransform = GetActorTransform();
    return true;
}

bool AGirlSaviorEnemyCharacter::IsStonebreakerCapsuleInArena(const FVector& CapsuleCenter) const
{
    const UCapsuleComponent& Capsule = *GetCapsuleComponent();
    return bEncounterInitialized && DoesArenaFitUprightCapsule(StonebreakerArenaTransform, StonebreakerArenaExtent,
        CapsuleCenter, Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight());
}

// Reapply the named support modifier from base speed. The charge path uses its own speed.
void AGirlSaviorEnemyCharacter::SetSupportWalkSpeedMultiplier(float Multiplier)
{
    if (Definition && FMath::IsFinite(Multiplier) && Multiplier > 0.f && Multiplier <= 1.f)
    {
        GetCharacterMovement()->MaxWalkSpeed = Definition->WalkSpeed * Multiplier;
    }
}

// Expiry and retirement restore the exact authored walking speed.
void AGirlSaviorEnemyCharacter::ClearSupportWalkSpeedMultiplier()
{
    SetSupportWalkSpeedMultiplier(1.f);
}

// Stop live behavior for death and terminal cleanup while the actor can still present cues.
void AGirlSaviorEnemyCharacter::StopForEncounter()
{
    bRetired = true;
    if (AGirlSaviorEnemyAIController* AI = Cast<AGirlSaviorEnemyAIController>(GetController()))
    {
        AI->StopForEncounter();
    }
    if (IsRiftWeaver()) { CancelRiftActions(); }
    Attack->StopForEncounter();
    GetCharacterMovement()->DisableMovement();
}

void AGirlSaviorEnemyCharacter::HandleDeath(const FGirlSaviorDamageResult& Result)
{
    StopForEncounter();
    SetActorEnableCollision(false);
    Tags.Remove(TEXT("DashHardBlocker"));
    if (IsValid(Encounter))
    {
        Encounter->NotifyEnemyKilled(*this, Result);
        Encounter->UnregisterEnemy(this);
    }

    // The presenter receives the lethal snapshot next and owns the animated pose.
    if (!IsValid(Encounter) || !Encounter->HasFeedbackPresenter())
    {
        BodyVisual->SetRelativeRotation(FRotator(85, 0, 0));
        BodyVisual->SetRelativeLocation(FVector(0, 0, -52));
        SetLifeSpan(6.f);
    }
    else
    {
        SetLifeSpan(10.25f); // Reclaim the corpse even if the presenter is torn down early.
    }
    UE_LOG(LogGirlSaviorEnemy, Log, TEXT("%s died from %s."), *GetName(), *Result.Spec.SourceId.ToString());
}

void AGirlSaviorEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    DamageReceiver->OnDied.RemoveAll(this);
    if (bEncounterInitialized && !bRetired && Definition && IsArenaElite(Definition->Role))
    {
        StopForEncounter();
    }
    if (bEncounterInitialized && IsValid(Encounter))
    {
        Encounter->UnregisterEnemy(this);
    }
    Super::EndPlay(EndPlayReason);
}
