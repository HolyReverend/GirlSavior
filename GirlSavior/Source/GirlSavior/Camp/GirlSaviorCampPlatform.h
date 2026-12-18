#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorCampPlatform.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;

// Origin is the centre of the Camp deck at walking height. The level owns solid collision and interaction anchors.
UCLASS()
class GIRLSAVIOR_API AGirlSaviorCampPlatform : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorCampPlatform();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostInitializeComponents() override;

    void SetResourceGatheringMarker(bool bGathering);
    void SetSelectedThreshold(const FVector& WorldLocation);
    void SetViewerLocation(const FVector& WorldLocation);

private:
    friend class FGirlSaviorCampPlatformTest;
    void UpdateCutaway(const FVector& WorldLocation, float FadeStep);
    float CrownFade[6] = {};

    UPROPERTY()
    TObjectPtr<UMaterialInterface> CrownMaterial;

    bool bResourceGathering = false;
    void RebuildCrown(int32 Index);

    UPROPERTY(VisibleAnywhere, Category="Camp")
    TObjectPtr<UProceduralMeshComponent> Deck;

    UPROPERTY(VisibleAnywhere, Category="Camp")
    TObjectPtr<UProceduralMeshComponent> Ruins;

    UPROPERTY(VisibleAnywhere, Category="Camp")
    TObjectPtr<UProceduralMeshComponent> Halls;

    UPROPERTY(EditAnywhere, Category="Camp")
    TObjectPtr<UMaterialInterface> PavingMaterial;

    UPROPERTY(EditAnywhere, Category="Camp")
    TObjectPtr<UMaterialInterface> MasonryMaterial;

    UPROPERTY(EditAnywhere, Category="Camp")
    int32 WeatheringSeed = 7001;

    void RebuildPlatform();
    void ApplySurfaceParameters();
};
