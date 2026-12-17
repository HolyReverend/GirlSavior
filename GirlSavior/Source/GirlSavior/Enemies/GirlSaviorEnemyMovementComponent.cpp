#include "Enemies/GirlSaviorEnemyMovementComponent.h"
#include "Expeditions/Traps/GirlSaviorSlipDimensions.h"

#include "GameFramework/Character.h"
#include "Expeditions/Traps/GirlSaviorStickySlime.h"
#include "Expeditions/Traps/GirlSaviorSlipperyFloor.h"

float UGirlSaviorEnemyMovementComponent::GetMaxSpeed() const
{
    return Super::GetMaxSpeed() * UGirlSaviorSlimeSurfaces::WalkingFactor(CharacterOwner);
}

void UGirlSaviorEnemyMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
    const FVector Before = Velocity;
    Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
    if (const auto* Surface = UGirlSaviorSlipperySurfaces::FindSurface(CharacterOwner); Surface && DeltaTime > 0)
    {
        const double Limit = GetMaxSpeed();
        // Engine path steering already bends the previous velocity. Offsetting that result
        // again each frame accumulates yaw. Anchor drift to the actual requested heading.
        const FVector Intent = bHasRequestedVelocity ? RequestedVelocity : Acceleration;
        const bool bSteering = !Intent.IsNearlyZero();
        const double RequestedSpeed = bHasRequestedVelocity && !bRequestedMoveWithMaxSpeed
            ? FMath::Min(Limit, RequestedVelocity.Size2D()) : Limit;
        const FVector Course = Intent.GetSafeNormal2D() * RequestedSpeed;
        if (!Course.Equals(PreviousSlideTarget, .01) || SlideRate <= 0.)
        {
            SlideRate = GirlSavior::Slip::ResponseRate(Before, Course, Limit, DeltaTime);
            PreviousSlideTarget = Course;
        }
        if (!bSteering) { SlideDrift.Reset(); }
        const FVector Target = bSteering ? SlideDrift.Steer(Course, Before, Limit, DeltaTime,
            HashCombineFast(Surface->GetSurfaceSeed(), CharacterOwner->GetUniqueID())) : FVector::ZeroVector;
        // Preserve the ordinary acceleration budget when setting off or speeding up.
        const double SpeedCap = FMath::Min(Limit, FMath::Max(Before.Size2D(), Velocity.Size2D()));
        Velocity = (Before + (Target - Before).GetClampedToMaxSize2D(SlideRate * DeltaTime)).GetClampedToMaxSize2D(SpeedCap);
        return;
    }
    SlideDrift.Reset();
    SlideRate = 0.;
    if (UGirlSaviorSlimeSurfaces::WalkingFactor(CharacterOwner) < 1.f)
    {
        Velocity = Velocity.GetClampedToMaxSize2D(GetMaxSpeed());
    }
}
