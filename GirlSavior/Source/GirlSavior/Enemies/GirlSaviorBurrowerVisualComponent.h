#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorBurrowerVisualComponent.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;

// A warning only. The encounter owns cancellation, release and the fixed floor origin.
UCLASS()
class GIRLSAVIOR_API AGirlSaviorBurrowerMark : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorBurrowerMark();

private:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Crack;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Chips;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BrightEdge;

    int32 Filled = 0;
    double StartTime = 0.;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorBurrowerVisualComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UGirlSaviorBurrowerVisualComponent();
    void InitializeVisual();

private:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;
    void PoseRise(double Progress);

    UPROPERTY()
    TObjectPtr<USceneComponent> Rig;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> SwipePaw;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Rubble;

    double StartTime = 0.;
    double Lift = 0.;
    bool bRising = true;
};
