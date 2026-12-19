#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GirlSaviorSummonerVisualComponent.generated.h"

class UMaterialInterface;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

UCLASS()
class GIRLSAVIOR_API UGirlSaviorSummonerVisualComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UGirlSaviorSummonerVisualComponent();
    void InitializeVisual();

private:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;
    void ShowSegments(int32 Count);
    void PoseDisk(float Lift);

    UPROPERTY()
    TObjectPtr<USceneComponent> Disk;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Core;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Segments;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> Amber;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> DimAmber;

    UPROPERTY()
    TObjectPtr<USoundBase> Stone;

    int32 LitSegments = 0;
    float SuccessSecondsRemaining = 0.f;
    bool bWasSummoning = false;
};
