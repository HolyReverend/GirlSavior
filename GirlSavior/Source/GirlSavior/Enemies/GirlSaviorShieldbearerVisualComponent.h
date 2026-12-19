#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GirlSaviorShieldbearerVisualComponent.generated.h"

class USoundBase;
class USceneComponent;

// Disposable pose rig. The combat presenter still owns the torso and death transform.
UCLASS()
class GIRLSAVIOR_API UGirlSaviorShieldbearerVisualComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UGirlSaviorShieldbearerVisualComponent();
    void InitializeVisual();
    void ShowBlock();

private:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;
    void UpdatePose();

    UPROPERTY()
    TObjectPtr<USceneComponent> Shield;

    UPROPERTY()
    TObjectPtr<USceneComponent> Claw;

    UPROPERTY()
    TObjectPtr<USceneComponent> Spark;

    UPROPERTY()
    TObjectPtr<USoundBase> BlockSound;

    double BlockStartSeconds = -1.;
};
