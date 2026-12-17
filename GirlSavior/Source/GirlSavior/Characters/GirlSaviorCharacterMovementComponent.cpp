#include "Characters/GirlSaviorCharacterMovementComponent.h"
#include "Expeditions/Traps/GirlSaviorSlipDimensions.h"

#include "Characters/GirlSaviorCharacter.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"

DEFINE_LOG_CATEGORY_STATIC(LogGirlSaviorMovement, Log, All);

UGirlSaviorCharacterMovementComponent::UGirlSaviorCharacterMovementComponent()
{
    MaxWalkSpeed = 500.0f;
}

float UGirlSaviorCharacterMovementComponent::GetMaxSpeed() const
{
    if (MovementMode != MOVE_Walking || IsCrouching())
    {
        return Super::GetMaxSpeed();
    }
    const auto* Hero = Cast<AGirlSaviorCharacter>(CharacterOwner);
    const float DuckWalkMultiplier = Hero && Hero->IsDuckCurseActive() ? 1.25f : 1.f;
    return GetExpeditionWalkSpeed() * DuckWalkMultiplier * UGirlSaviorSlimeSurfaces::WalkingFactor(CharacterOwner);
}

void UGirlSaviorCharacterMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
    // Keep unsupported paths and engine early-out guards in the stock implementation.
    if (!HasValidData() || !FMath::IsFinite(DeltaTime) || DeltaTime < MIN_TICK_TIME
        || HasAnimRootMotion() || CurrentRootMotion.HasOverrideVelocity()
        || (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy && !bWasSimulatingRootMotion)
        || !CharacterOwner->IsLocallyControlled() || !CharacterOwner->IsPlayerControlled()
        || MovementMode != MOVE_Walking || CharacterMovementCVars::AsyncCharacterMovement != 0)
    {
        Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
        return;
    }

    const float WalkSpeed = GetMaxSpeed();
    if (WalkSpeed < GetExpeditionWalkSpeed() && WalkSpeed > 0)
    {
        Velocity = Velocity.GetClampedToMaxSize2D(WalkSpeed);
    }
    const float AccelerationScale = GetMaxAcceleration();
    if (!FMath::IsFinite(WalkSpeed) || WalkSpeed <= 0.0f
        || !FMath::IsFinite(AccelerationScale) || AccelerationScale <= 0.0f
        || !FMath::IsFinite(MoveResponseTime) || MoveResponseTime <= 0.0f
        || !FMath::IsFinite(StopResponseTime) || StopResponseTime <= 0.0f
        || Acceleration.ContainsNaN() || Velocity.ContainsNaN())
    {
        if (!bWarnedInvalidResponse)
        {
            UE_LOG(LogGirlSaviorMovement, Warning,
                TEXT("%s: invalid walking speed, acceleration, response time or velocity; using stock movement."),
                *GetNameSafe(CharacterOwner));
            bWarnedInvalidResponse = true;
        }
        SlideDrift.Reset();
        PreviousWalkTarget = FVector::ZeroVector;
        WalkMoveRate = 0.0;
        Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
        return;
    }
    bWarnedInvalidResponse = false;

    const FVector PlanarAcceleration(Acceleration.X, Acceleration.Y, 0.0);
    const FVector Target = (PlanarAcceleration / AccelerationScale).GetClampedToMaxSize(1.0) * WalkSpeed;
    // Stock walking may replace Velocity after a sweep; start every substep from that result.
    const FVector Current(Velocity.X, Velocity.Y, 0.0);
    const FVector Difference = Target - Current;
    const bool bHasTarget = !Target.IsNearlyZero();
    const auto* Surface = UGirlSaviorSlipperySurfaces::FindSurface(CharacterOwner);
    const bool bSlippery = Surface != nullptr;
    if (bHasTarget && (bSlippery != bWasOnSlipperyFloor || !Target.Equals(PreviousWalkTarget, 0.01) || WalkMoveRate <= 0.0))
    {
        WalkMoveRate = bSlippery ? GirlSavior::Slip::ResponseRate(Current, Target, WalkSpeed, MoveResponseTime)
            : FMath::Max(static_cast<double>(WalkSpeed), Difference.Size()) / MoveResponseTime;
    }

    bWasOnSlipperyFloor = bSlippery;
    const double StopSeconds = bSlippery ? GirlSavior::Slip::ResponseSeconds : StopResponseTime;
    const double Rate = bHasTarget ? WalkMoveRate : static_cast<double>(WalkSpeed) / StopSeconds;
    const double Step = Rate * DeltaTime;
    if (!Surface) { SlideDrift.Reset(); }
    const FVector SteeringTarget = Surface
        ? SlideDrift.Steer(Target, Current, WalkSpeed, DeltaTime, Surface->GetSurfaceSeed()) : Target;
    const FVector SteeringDelta = SteeringTarget - Current;
    Velocity = SteeringDelta.SizeSquared() <= FMath::Square(Step)
        ? SteeringTarget : Current + SteeringDelta.GetClampedToMaxSize(Step);
    Velocity.Z = 0.0;
    PreviousWalkTarget = Target;
}

void UGirlSaviorCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
    // A mode forced by another system ends protection without discarding its new velocity.
    if (PreviousMovementMode == MOVE_Custom && PreviousCustomMode == DashMode && !IsDashing()
        && DashTimeRemaining > 0.0)
    {
        if (Velocity.Equals(DashVelocity))
        {
            Velocity = FVector::ZeroVector;
        }
        ClearDashState(TEXT("movement mode changed"));
    }
    if (PreviousMovementMode != MovementMode
        && (PreviousMovementMode == MOVE_Walking || MovementMode == MOVE_Walking))
    {
        SlideDrift.Reset();
        PreviousWalkTarget = FVector::ZeroVector;
        WalkMoveRate = 0.0;
    }
    Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
}
