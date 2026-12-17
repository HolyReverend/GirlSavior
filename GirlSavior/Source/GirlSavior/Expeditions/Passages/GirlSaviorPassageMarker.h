#pragma once

#include "CoreMinimal.h"
#include "Engine/TargetPoint.h"
#include "GirlSaviorPassageMarker.generated.h"

// A shell carries authored local arrival data, never a competing spawn location.
UCLASS()
class GIRLSAVIOR_API AGirlSaviorPassageMarker : public ATargetPoint
{
    GENERATED_BODY()

public:
    UPROPERTY(EditInstanceOnly, Category="Arrival")
    TObjectPtr<AActor> Ward;
    UPROPERTY(EditInstanceOnly, Category="Arrival")
    TObjectPtr<AActor> NavExclusion;
    UPROPERTY(EditInstanceOnly, Category="Arrival")
    TObjectPtr<AActor> ProjectilePanel;
    UPROPERTY(EditInstanceOnly, Category="Arrival")
    FTransform WardRelativeEntry;
};
