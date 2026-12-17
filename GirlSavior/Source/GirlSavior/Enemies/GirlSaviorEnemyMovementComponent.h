#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Expeditions/Traps/GirlSaviorSlipDimensions.h"
#include "GirlSaviorEnemyMovementComponent.generated.h"

UCLASS()
class UGirlSaviorEnemyMovementComponent : public UCharacterMovementComponent
{
    GENERATED_BODY()
    GirlSavior::Slip::FDrift SlideDrift;
    FVector PreviousSlideTarget = FVector::ZeroVector;
    double SlideRate = 0.;
public:
    virtual float GetMaxSpeed() const override;
    virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
};
