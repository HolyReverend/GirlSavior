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
#include "Materials/MaterialInstanceDynamic.h"
#include "NavAreas/NavArea_Null.h"
#include "UObject/ConstructorHelpers.h"

namespace GirlSavior::BetrayingFloor
{
using EPhase = EGirlSaviorRuntimeCheckpointSideContentPhase;
using FSide = FGirlSaviorRuntimeCheckpointSideContent;
constexpr double WarningSeconds = 1.0;
constexpr double PlateHalfLength = 100.0;
constexpr double PlateHalfWidth = 80.0;
constexpr double Depth = 60.0;
constexpr double RampFootY = 210.0;
constexpr double RampTopY = 360.0;
const FVector Start(-200, 0, 0);
const FVector Terrace(190, 0, 0);
const FVector Finish(340, 210, 0);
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

bool IsAtMarker(const FVector& Feet, const FVector& Marker)
{
    return FMath::Abs(Feet.Z) < 5 && FVector::Dist2D(Feet, Marker) <= 55;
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

    WarningExclusion = CreateDefaultSubobject<UBoxComponent>(TEXT("NoNewPursuit"));
    WarningExclusion->SetupAttachment(GetRootComponent());
    WarningExclusion->InitBoxExtent(FVector(PlateHalfLength, PlateHalfWidth, 12));
    WarningExclusion->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WarningExclusion->SetCanEverAffectNavigation(false);
    WarningExclusion->bDynamicObstacle = true;
    WarningExclusion->SetAreaClassOverride(UNavArea_Null::StaticClass());

    ContactVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("FootContact"));
    ContactVolume->SetupAttachment(GetRootComponent());
    ContactVolume->SetRelativeLocation(FVector(0, 0, 4));
    ContactVolume->InitBoxExtent(FVector(PlateHalfLength, PlateHalfWidth, 4));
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

bool AGirlSaviorBetrayingFloor::TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, FVector2D FloorSizeCm)
{
    using namespace GirlSavior::BetrayingFloor;
    if (Plate || !UnitCube || !UnitCube->GetBodySetup() || !UnitCube->GetMaterial(0)
        || !IsValidSide(Side) || FloorSizeCm.ContainsNaN()
        || FloorSizeCm.GetMin() < 1000 || FloorSizeCm.GetMax() > 10000
        || !GetActorScale3D().Equals(FVector::OneVector) || !GetActorUpVector().Equals(FVector::UpVector))
    {
        return false;
    }

    const auto AddBox = [this](const FVector& CenterCm, const FVector& SizeCm, const FLinearColor& Tint,
        bool bSupport, FRotator Rotation = FRotator::ZeroRotator)
    {
        auto* Box = NewObject<UStaticMeshComponent>(this);
        Box->SetupAttachment(GetRootComponent());
        Box->SetStaticMesh(UnitCube);
        Box->SetRelativeTransform(FTransform(Rotation, CenterCm, SizeCm / 100));
        Box->SetCanEverAffectNavigation(bSupport);
        Box->SetCollisionProfileName(bSupport ? TEXT("BlockAll") : TEXT("NoCollision"));
        Box->SetCollisionResponseToChannel(GirlSaviorCamera::OcclusionChannel, ECR_Ignore);
        Box->SetGenerateOverlapEvents(false);
        if (auto* Material = Box->CreateDynamicMaterialInstance(0))
        {
            Material->SetVectorParameterValue(TEXT("Color"), Tint);
        }
        Box->RegisterComponent();
        return Box;
    };

    const FVector2D Half = FloorSizeCm * 0.5;
    const FLinearColor Stone(0.31f, 0.34f, 0.38f);
    const FLinearColor Pale(0.76f, 0.69f, 0.51f);
    const FLinearColor Ink(0.017f, 0.012f, 0.009f);
    const double Span = PlateHalfLength * 2;
    for (double Sign : {-1.0, 1.0})
    {
        AddBox(FVector(Sign * (Half.X + PlateHalfLength) / 2, 0, -40),
            FVector(Half.X - PlateHalfLength, FloorSizeCm.Y, 80), Stone, true);
    }
    AddBox(FVector(0, -(Half.Y + PlateHalfWidth) / 2, -40),
        FVector(Span, Half.Y - PlateHalfWidth, 80), Stone, true);
    AddBox(FVector(0, (Half.Y + RampTopY) / 2, -40), FVector(Span, Half.Y - RampTopY, 80), Stone, true);
    Pit = AddBox(FVector(0, (RampFootY - PlateHalfWidth) / 2, -Depth - 10),
        FVector(Span, RampFootY + PlateHalfWidth, 20), FLinearColor(0.16f, 0.17f, 0.2f), true);

    // Offset along the surface normal so both ends of the top face meet their landings exactly.
    const double Run = RampTopY - RampFootY;
    const FRotator Slope(FMath::RadiansToDegrees(FMath::Atan2(Depth, Run)), 90, 0);
    const FVector RampMidpoint(0, (RampFootY + RampTopY) / 2, -Depth / 2);
    Ramp = AddBox(RampMidpoint - Slope.RotateVector(FVector(0, 0, 10)),
        FVector(FMath::Sqrt(Run * Run + Depth * Depth), Span, 20), Pale, true, Slope);
    Plate = AddBox(FVector(0, 0, -8), FVector(Span, PlateHalfWidth * 2, 16), Pale, true);

    for (double Sign : {-1.0, 1.0})
    {
        AddBox(FVector(Sign * (PlateHalfLength + 3), 0, 0.3), FVector(6, 160, 0.5), Ink, false);
        AddBox(FVector(0, Sign * (PlateHalfWidth - 3), 0.3), FVector(200, 6, 0.5), Ink, false)
            ->AttachToComponent(Plate, FAttachmentTransformRules::KeepWorldTransform);
        for (int32 Segment = 0; Segment < 4; ++Segment)
        {
            const double Zig = Segment % 2 ? -1.0 : 1.0;
            Cracks.Add(AddBox(FVector(Sign * (12.5 + Segment * 25), Sign * (8 + 16 * Segment), 1),
                FVector(38, 9, 1), Ink, false, FRotator(0, Zig * 28 + 26, 0)));
        }
        AddBox(FVector(Sign * 22, 151, -Depth + 1), FVector(60, 10, 1), Pale, false,
            FRotator(0, -Sign * 38, 0));
    }
    if (!Side.RewardCacheId.IsNone())
    {
        for (const FVector& Marker : {Start, Terrace, Finish})
        {
            Markers.Add(AddBox(Marker + FVector(0, 0, 1), FVector(64, 64, 1), Pale, false, FRotator(0, 45, 0)));
        }
    }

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
    TrialHero.Reset();
    TrialStep = ETrialStep::Idle;
    WarningStartFrame = 0;
    ApplyState();
    return true;
}

void AGirlSaviorBetrayingFloor::ApplyState()
{
    using namespace GirlSavior::BetrayingFloor;
    const bool bSupported = State.Phase != EPhase::Resolved;
    Plate->SetVisibility(bSupported, true);
    Plate->SetCollisionEnabled(bSupported ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    WarningExclusion->SetCanEverAffectNavigation(State.Phase == EPhase::Active);
    ContactVolume->SetCollisionEnabled(State.Phase == EPhase::Ready ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    UpdateCracks();
    SetTrialStep(TrialStep);
}

void AGirlSaviorBetrayingFloor::UpdateCracks()
{
    using namespace GirlSavior::BetrayingFloor;
    const int32 VisiblePerSide = State.Phase == EPhase::Active
        ? 1 + FMath::FloorToInt((1 - State.PhaseRemainingSeconds / WarningSeconds) * 4) : 0;
    for (int32 Index = 0; Index < Cracks.Num(); ++Index)
    {
        Cracks[Index]->SetVisibility(Index % 4 < VisiblePerSide);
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
            && FMath::Abs(Feet.X) <= PlateHalfLength && FMath::Abs(Feet.Y) <= PlateHalfWidth;
        if ((Movement->IsMovingOnGround() && Character.GetMovementBaseObject() == Plate.Get()) || bSupportedDash)
        {
            State.Phase = EPhase::Active;
            State.MechanismStateId = Warning;
            State.PhaseRemainingSeconds = WarningSeconds;
            WarningStartFrame = GFrameCounter;
            ApplyState();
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
            State.MechanismStateId = IsComplete(State) ? CollapsedComplete : Collapsed;
            ApplyState();
        }
        else
        {
            UpdateCracks();
        }
    }
    if (TrialStep != ETrialStep::Idle)
    {
        UpdateTrial();
    }
}

FVector AGirlSaviorBetrayingFloor::GetTrialStartLocation() const
{
    return GetActorTransform().TransformPosition(GirlSavior::BetrayingFloor::Start);
}

bool AGirlSaviorBetrayingFloor::TryStartTrial(AGirlSaviorCharacter& Hero)
{
    using namespace GirlSavior::BetrayingFloor;
    if (!Plate || State.RewardCacheId.IsNone() || IsComplete(State) || TrialStep != ETrialStep::Idle
        || !CanTrigger(Hero) || !Hero.GetCharacterMovement()->IsMovingOnGround()
        || !IsAtMarker(LocalFeet(*this, Hero), Start))
    {
        return false;
    }
    TrialHero = &Hero;
    SetTrialStep(ETrialStep::Approach);
    return true;
}

void AGirlSaviorBetrayingFloor::SetTrialStep(ETrialStep Step)
{
    using namespace GirlSavior::BetrayingFloor;
    TrialStep = Step;
    if (Step == ETrialStep::Idle)
    {
        TrialHero.Reset();
    }
    if (!Markers.IsEmpty())
    {
        Markers[0]->SetVisibility(!IsComplete(State) && Step == ETrialStep::Idle);
        Markers[1]->SetVisibility(Step != ETrialStep::Idle && Step != ETrialStep::Finish);
        Markers[2]->SetVisibility(Step == ETrialStep::Finish);
    }
    SetActorTickEnabled(State.Phase != EPhase::Resolved || Step != ETrialStep::Idle);
}

void AGirlSaviorBetrayingFloor::UpdateTrial()
{
    using namespace GirlSavior::BetrayingFloor;
    const AGirlSaviorCharacter* Hero = TrialHero.Get();
    if (!Hero || !CanTrigger(*Hero))
    {
        SetTrialStep(ETrialStep::Idle);
        return;
    }
    const FVector Feet = LocalFeet(*this, *Hero);
    const bool bGrounded = Hero->GetCharacterMovement()->IsMovingOnGround();
    const UObject* Base = Hero->GetMovementBaseObject();
    const bool bInLane = FMath::Abs(Feet.Y) <= PlateHalfWidth;
    const bool bOverPit = FMath::Abs(Feet.X) <= PlateHalfLength && Feet.Y >= -PlateHalfWidth;
    switch (TrialStep)
    {
    case ETrialStep::Approach:
    case ETrialStep::Crossing:
        if (bOverPit && bGrounded && Base == Pit.Get())
        {
            SetTrialStep(ETrialStep::Pit);
        }
        else if (TrialStep == ETrialStep::Crossing && bGrounded && IsAtMarker(Feet, Terrace))
        {
            SetTrialStep(ETrialStep::Finish);
        }
        else if (!bInLane || Feet.X < -270 || Feet.X > 250)
        {
            SetTrialStep(ETrialStep::Idle);
        }
        else if (bOverPit && State.Phase == EPhase::Active && FMath::Abs(Feet.Z) < 5)
        {
            SetTrialStep(ETrialStep::Crossing);
        }
        break;
    case ETrialStep::Pit:
        if (bGrounded && Base == Ramp.Get())
        {
            SetTrialStep(ETrialStep::Ramp);
        }
        else if (!bOverPit || Feet.Y > RampTopY)
        {
            SetTrialStep(ETrialStep::Idle);
        }
        break;
    case ETrialStep::Ramp:
        if (bGrounded && Feet.Y >= RampTopY && FMath::Abs(Feet.Z) < 5)
        {
            SetTrialStep(ETrialStep::Terrace);
        }
        else if (!bOverPit || Feet.Y < RampFootY - 40 || Feet.Y > RampTopY + 100)
        {
            SetTrialStep(ETrialStep::Idle);
        }
        break;
    case ETrialStep::Terrace:
        if (bGrounded && IsAtMarker(Feet, Terrace))
        {
            SetTrialStep(ETrialStep::Finish);
        }
        else if (Feet.X < -100 || Feet.X > 280 || Feet.Y < -60 || Feet.Y > 475
            || (Feet.Y < RampTopY && Feet.X < PlateHalfLength))
        {
            SetTrialStep(ETrialStep::Idle);
        }
        break;
    case ETrialStep::Finish:
        if (bGrounded && IsAtMarker(Feet, Finish))
        {
            State.MechanismStateId = State.Phase == EPhase::Active ? WarningComplete : CollapsedComplete;
            SetTrialStep(ETrialStep::Idle);
        }
        else if (Feet.X < PlateHalfLength || Feet.X > 425 || Feet.Y < -75 || Feet.Y > 300)
        {
            SetTrialStep(ETrialStep::Idle);
        }
        break;
    case ETrialStep::Idle:
        break;
    }
}

bool AGirlSaviorBetrayingFloor::IsTrialRewardAvailable() const
{
    using namespace GirlSavior::BetrayingFloor;
    return State.MechanismStateId == CollapsedComplete && !State.bRewardClaimed;
}

bool AGirlSaviorBetrayingFloor::TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const
{
    if (!IsTrialRewardAvailable())
    {
        return false;
    }
    Out = State;
    Out.bRewardClaimed = true;
    return true;
}
