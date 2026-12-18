#include "Expeditions/Traps/GirlSaviorBetrayingFloor.h"

#include "Camera/GirlSaviorCameraChannels.h"
#include "Characters/GirlSaviorCharacter.h"
#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Combat/GirlSaviorDamageReceiverComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemies/GirlSaviorEnemyCharacter.h"
#include "Enemies/GirlSaviorEnemyDefinition.h"
#include "Engine/StaticMesh.h"
#include "Expeditions/Traps/GirlSaviorFloorVisuals.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "NavAreas/NavArea_Null.h"
#include "UObject/ConstructorHelpers.h"

namespace GirlSavior::BetrayingFloor
{
using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
using FSide = FGirlSaviorRuntimeCheckpointSideContent;
constexpr double WarningSeconds = 1.0;
const FName Warning(TEXT("Warning"));
const FName Collapsed(TEXT("Collapsed"));
const FName WarningComplete(TEXT("Warning.TrialComplete"));
const FName CollapsedComplete(TEXT("Collapsed.TrialComplete"));

bool IsComplete(const FSide& Side)
{
    return Side.MechanismStateId == WarningComplete || Side.MechanismStateId == CollapsedComplete;
}

bool IsValidSide(const FSide& Side)
{
    if (Side.RoomId.IsNone() || Side.SourceId.IsNone() || Side.FamilyId != TEXT("BetrayingFloor")
        || Side.VariantId.IsNone() || !Side.Definition.IsAsset()
        || Side.Kind != EGirlSaviorRuntimeCheckpointSideContentKind::Trap
        || (IsComplete(Side) && Side.RewardCacheId.IsNone())
        || (Side.bRewardClaimed && Side.MechanismStateId != CollapsedComplete))
    {
        return false;
    }
    switch (Side.Phase)
    {
    case EPhase::Ready:
        return Side.MechanismStateId.IsNone() && Side.PhaseRemainingSeconds == 0;
    case EPhase::Active:
        return (Side.MechanismStateId == Warning || Side.MechanismStateId == WarningComplete)
            && Side.PhaseRemainingSeconds > 0 && Side.PhaseRemainingSeconds <= WarningSeconds;
    case EPhase::Resolved:
        return (Side.MechanismStateId == Collapsed || Side.MechanismStateId == CollapsedComplete)
            && Side.PhaseRemainingSeconds == 0;
    default:
        return false;
    }
}

FVector LocalFeet(const AActor& Floor, const ACharacter& Character)
{
    return Floor.GetActorTransform().InverseTransformPosition(Character.GetActorLocation())
        - FVector(0, 0, Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

bool CanTrigger(const ACharacter& Character)
{
    if (const auto* Hero = Cast<AGirlSaviorCharacter>(&Character))
    {
        return Hero->GetDamageReceiver()->IsAlive();
    }
    const auto* Enemy = Cast<AGirlSaviorEnemyCharacter>(&Character);
    return Enemy && Enemy->GetDamageReceiver()->IsAlive() && IsValid(Enemy->Definition)
        && (Enemy->Definition->Role == EGirlSaviorEnemyRole::Pursuer
            || Enemy->Definition->Role == EGirlSaviorEnemyRole::Shooter);
}
}

AGirlSaviorBetrayingFloor::AGirlSaviorBetrayingFloor()
{
    using namespace GirlSavior::BetrayingFloor;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FloorCenter")));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    UnitCube = Cube.Object;
    Visuals = CreateDefaultSubobject<UGirlSaviorFloorVisuals>(TEXT("Masonry"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Hit(TEXT("/Game/Audio/Combat/SW_ImpactStone.SW_ImpactStone"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Split(TEXT("/Game/Audio/Combat/SW_GeometryImpact.SW_GeometryImpact"));
    static ConstructorHelpers::FObjectFinder<USoundAttenuation> LocalSound(TEXT("/Game/Audio/Expeditions/Puzzles/ATT_MusicalPlates.ATT_MusicalPlates"));
    Stone = Hit.Object;
    Fracture = Split.Object;
    Attenuation = LocalSound.Object;

    WarningExclusion = CreateDefaultSubobject<UBoxComponent>(TEXT("NoNewPursuit"));
    WarningExclusion->SetupAttachment(GetRootComponent());
    WarningExclusion->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WarningExclusion->SetCanEverAffectNavigation(false);
    WarningExclusion->bDynamicObstacle = true;
    WarningExclusion->SetAreaClassOverride(UNavArea_Null::StaticClass());

    ContactVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("FootContact"));
    ContactVolume->SetupAttachment(GetRootComponent());
    ContactVolume->SetCanEverAffectNavigation(false);
    ContactVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ContactVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
    ContactVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    ContactVolume->SetGenerateOverlapEvents(true);
}

bool AGirlSaviorBetrayingFloor::IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    return GirlSavior::BetrayingFloor::IsValidSide(Side);
}

bool AGirlSaviorBetrayingFloor::TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, FVector2D FloorSizeCm,
    int32 Seed, FVector2D RoomCenterLocalCm, const FGirlSaviorFloorGeometry& InGeometry)
{
    using namespace GirlSavior::BetrayingFloor;
    if (Plate || !UnitCube || !UnitCube->GetBodySetup() || !UnitCube->GetMaterial(0)
        || !IsValidSide(Side) || !InGeometry.FitsRoom(FloorSizeCm, RoomCenterLocalCm)
        || !GetActorScale3D().Equals(FVector::OneVector) || !GetActorUpVector().Equals(FVector::UpVector))
    {
        return false;
    }

    const auto AddBox = [this](const FVector& CenterCm, const FVector& SizeCm, FRotator Rotation = FRotator::ZeroRotator)
    {
        auto* Box = NewObject<UStaticMeshComponent>(this);
        Box->SetupAttachment(GetRootComponent());
        Box->SetStaticMesh(UnitCube);
        Box->SetRelativeTransform(FTransform(Rotation, CenterCm, SizeCm / 100));
        Box->SetCanEverAffectNavigation(true);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel, ECR_Ignore);
        Box->SetGenerateOverlapEvents(false);
        Box->SetVisibility(false);
        Box->SetCastShadow(false);
        Box->RegisterComponent();
        return Box;
    };

    Geometry = InGeometry;
    const auto Opening = Geometry.OpeningBounds();
    const auto HalfExtent = Opening.GetExtent();
    WarningExclusion->SetRelativeLocation(FVector(Opening.GetCenter(), 0));
    WarningExclusion->SetBoxExtent(FVector(HalfExtent, 12));
    ContactVolume->SetRelativeLocation(FVector(Opening.GetCenter(), 4));
    ContactVolume->SetBoxExtent(FVector(HalfExtent, 4));

    const FVector2D Low = RoomCenterLocalCm - FloorSizeCm * 0.5;
    const FVector2D High = RoomCenterLocalCm + FloorSizeCm * 0.5;
    const double Span = Opening.GetSize().X;
    const auto SolidStrip = [&](FVector2D Min, FVector2D Max)
    {
        AddBox(FVector((Min + Max) / 2, -40), FVector(Max - Min, 80));
    };
    SolidStrip(Low, {Opening.Min.X, High.Y});
    SolidStrip({Opening.Max.X, Low.Y}, High);
    SolidStrip({Opening.Min.X, Low.Y}, {Opening.Max.X, Opening.Min.Y});
    SolidStrip({Opening.Min.X, Opening.Max.Y}, {Opening.Max.X, High.Y});
    Pit = AddBox(FVector(0, (Geometry.RampFootY + Opening.Min.Y) / 2, -Geometry.Depth - 10),
        FVector(Span, Geometry.RampFootY - Opening.Min.Y, 20));

    // Offset along the surface normal so both ends meet their landings exactly.
    const double Run = Opening.Max.Y - Geometry.RampFootY;
    const FRotator Slope(FMath::RadiansToDegrees(FMath::Atan2(Geometry.Depth, Run)), 90, 0);
    const FVector RampMidpoint(0, (Geometry.RampFootY + Opening.Max.Y) / 2, -Geometry.Depth / 2);
    Ramp = AddBox(RampMidpoint - Slope.RotateVector(FVector(0, 0, 10)),
        FVector(FMath::Sqrt(Run * Run + Geometry.Depth * Geometry.Depth), Span, 20), Slope);
    Plate = AddBox(FVector(Opening.GetCenter(), -4), FVector(Opening.GetSize(), 8));

    Visuals->Build(FloorSizeCm, Seed, !Side.RewardCacheId.IsNone(), RoomCenterLocalCm, Geometry);
    State = Side;
    ContactVolume->OnComponentBeginOverlap.AddDynamic(this, &AGirlSaviorBetrayingFloor::HandlePlateEntry);
    ApplyState();
    return true;
}

bool AGirlSaviorBetrayingFloor::TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side)
{
    using namespace GirlSavior::BetrayingFloor;
    if (!Plate || !IsValidSide(Side) || Side.RoomId != State.RoomId || Side.SourceId != State.SourceId
        || Side.VariantId != State.VariantId || Side.Definition != State.Definition
        || Side.RewardCacheId != State.RewardCacheId)
    {
        return false;
    }
    State = Side;
    WarningStartFrame = 0;
    ImpactDelay = 0;
    FallingHero.Reset();
    ScrapeStep = FMath::FloorToInt((1.0 - Side.PhaseRemainingSeconds) * 4);
    ApplyState();
    return true;
}

void AGirlSaviorBetrayingFloor::ApplyState()
{
    using namespace GirlSavior::BetrayingFloor;
    const bool bSupported = State.Phase != EPhase::Resolved;

    Plate->SetCollisionEnabled(bSupported ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    WarningExclusion->SetCanEverAffectNavigation(State.Phase == EPhase::Active);
    ContactVolume->SetCollisionEnabled(State.Phase == EPhase::Ready ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    Visuals->Restore(State.Phase == EPhase::Active ? FMath::Max(UE_SMALL_NUMBER, float(1 - State.PhaseRemainingSeconds)) : 0.f,
        !bSupported, IsComplete(State));
    SetActorTickEnabled(bSupported);
}

void AGirlSaviorBetrayingFloor::PlayStoneSound(USoundBase* Sound, float Gain, float Pitch, FVector LocalPoint)
{
    if (Sound && Attenuation && GetWorld()->AllowAudioPlayback())
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorTransform().TransformPosition(LocalPoint),
            Gain, Pitch, 0.f, Attenuation);
    }
}

void AGirlSaviorBetrayingFloor::HandlePlateEntry(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*,
    int32, bool, const FHitResult&)
{
    // Dash publishes individual movement legs but clears the walking base. A single frame can cross the plate.
    if (const auto* Hero = Cast<AGirlSaviorCharacter>(Other))
    {
        const auto* Movement = Cast<UGirlSaviorCharacterMovementComponent>(Hero->GetCharacterMovement());
        if (Movement && Movement->IsDashing())
        {
            CheckForGroundedActivator();
        }
    }
}

void AGirlSaviorBetrayingFloor::CheckForGroundedActivator()
{
    using namespace GirlSavior::BetrayingFloor;
    TArray<AActor*> Candidates;
    ContactVolume->GetOverlappingActors(Candidates, ACharacter::StaticClass());
    for (AActor* Candidate : Candidates)
    {
        const ACharacter& Character = *CastChecked<ACharacter>(Candidate);
        if (!CanTrigger(Character))
        {
            continue;
        }
        const auto* Movement = Character.GetCharacterMovement();
        const auto* Dash = Cast<UGirlSaviorCharacterMovementComponent>(Movement);
        const FVector Feet = LocalFeet(*this, Character);
        const bool bSupportedDash = Dash && Dash->IsDashing() && FMath::Abs(Feet.Z) < 5
            && Geometry.OpeningBounds().IsInsideOrOn(FVector2D(Feet));
        if ((Movement->IsMovingOnGround() && Character.GetMovementBaseObject() == Plate.Get()) || bSupportedDash)
        {
            State.Phase = EPhase::Active;
            State.MechanismStateId = Warning;
            State.PhaseRemainingSeconds = WarningSeconds;
            WarningStartFrame = GFrameCounter;
            WarningExclusion->SetCanEverAffectNavigation(true);
            ContactVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            ScrapeStep = 0;
            Visuals->BeginWarning(Feet);
            PlayStoneSound(Fracture, 0.7f, 1.15f, Feet);
            return;
        }
    }
}

void AGirlSaviorBetrayingFloor::Tick(float DeltaSeconds)
{
    using namespace GirlSavior::BetrayingFloor;
    Super::Tick(DeltaSeconds);
    if (!Plate)
    {
        return;
    }
    if (ImpactDelay > 0 && (ImpactDelay -= DeltaSeconds) <= 0)
    {
        PlayStoneSound(Stone, 1.f, 0.57f, FVector(0, 0, -Geometry.Depth));
    }
    if (auto* Hero = FallingHero.Get())
    {
        if (Hero->GetMovementBaseObject() == Pit.Get())
        {
            Visuals->BounceBoot();
            FallingHero.Reset();
        }
        else if (!Geometry.OpeningBounds().ExpandBy(100).IsInsideOrOn(FVector2D(LocalFeet(*this, *Hero))) || !CanTrigger(*Hero))
        {
            FallingHero.Reset();
        }
    }
    if (State.Phase == EPhase::Ready)
    {
        CheckForGroundedActivator();
    }
    else if (State.Phase == EPhase::Active && WarningStartFrame != GFrameCounter)
    {
        State.PhaseRemainingSeconds = FMath::Max(0.0, State.PhaseRemainingSeconds - DeltaSeconds);
        if (State.PhaseRemainingSeconds == 0)
        {
            State.Phase = EPhase::Resolved;
            State.MechanismStateId = State.RewardCacheId.IsNone() ? Collapsed : CollapsedComplete;
            auto* Hero = Cast<AGirlSaviorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
            if (Hero && Hero->GetMovementBaseObject() == Plate.Get()) { FallingHero = Hero; }
            Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WarningExclusion->SetCanEverAffectNavigation(false);
            Visuals->Collapse();
            ImpactDelay = UGirlSaviorFloorVisuals::ImpactSeconds;
        }
        else
        {
            const float Progress = float(1 - State.PhaseRemainingSeconds / WarningSeconds);
            Visuals->SetWarningProgress(Progress);
            const int32 Step = FMath::FloorToInt(Progress * 4);
            if (Step > ScrapeStep)
            {
                ScrapeStep = Step;
                PlayStoneSound(Stone, 0.13f + Progress * 0.3f, 0.95f - Progress * 0.22f, FVector::ZeroVector);
            }
        }
    }
    SetActorTickEnabled(State.Phase != EPhase::Resolved || ImpactDelay > 0 || FallingHero.IsValid());
}

bool AGirlSaviorBetrayingFloor::IsPursuitTargetOnUnstableFloor(const FVector& WorldCenter) const
{
    using namespace GirlSavior::BetrayingFloor;
    if (State.Phase == EPhase::Ready) { return false; }
    const FVector Local = GetActorTransform().InverseTransformPosition(WorldCenter);
    return Geometry.OpeningBounds().IsInsideOrOn(FVector2D(Local)) && FMath::Abs(Local.Z) < Geometry.Depth + 110;
}

void AGirlSaviorBetrayingFloor::BindRoomFloor(const UStaticMeshComponent& Source)
{
    Visuals->BindRoomFloor(Source);
}

bool AGirlSaviorBetrayingFloor::IsTrialRewardAvailable() const
{
    return IsTrialComplete() && !State.bRewardClaimed;
}

bool AGirlSaviorBetrayingFloor::TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const
{
    if (!IsTrialRewardAvailable())
    {
        return false;
    }
    Out = State;
    // A pre-revision checkpoint can have an open pit without the old traversal marker.
    Out.MechanismStateId = GirlSavior::BetrayingFloor::CollapsedComplete;
    Out.bRewardClaimed = true;
    return true;
}


bool AGirlSaviorBetrayingFloor::IsTrialComplete() const
{
    return !State.RewardCacheId.IsNone() && State.Phase == GirlSavior::BetrayingFloor::EPhase::Resolved
        && ImpactDelay <= 0;
}

int32 AGirlSaviorBetrayingFloor::GetTrialTier() const
{
    if (State.VariantId == TEXT("Runtime.BetrayingFloor.III.Trial")) { return 3; }
    return State.VariantId == TEXT("Runtime.BetrayingFloor.II.Trial") ? 2 : 1;
}
