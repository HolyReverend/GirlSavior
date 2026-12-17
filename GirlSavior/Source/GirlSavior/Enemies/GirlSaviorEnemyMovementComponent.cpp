#include "Enemies/GirlSaviorEnemyMovementComponent.h"

#include "Expeditions/Traps/GirlSaviorStickySlime.h"

float UGirlSaviorEnemyMovementComponent::GetMaxSpeed() const
{
    return Super::GetMaxSpeed() * UGirlSaviorSlimeSurfaces::WalkingFactor(CharacterOwner);
}

void UGirlSaviorEnemyMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
    Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
    if (UGirlSaviorSlimeSurfaces::WalkingFactor(CharacterOwner) < 1.f)
    {
        Velocity = Velocity.GetClampedToMaxSize2D(GetMaxSpeed());
    }
}
