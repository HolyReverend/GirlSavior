#pragma once

#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "GirlSaviorLootCache.generated.h"

class UGirlSaviorLootCacheDefinition;
class UMaterialInterface;
class USceneComponent;

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorLootCache : public AGirlSaviorExpeditionInteractionPoint
{
    GENERATED_BODY()

public:
    AGirlSaviorLootCache();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Loot Cache")
    FName CacheId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Loot Cache")
    FName RequiredRoomId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Loot Cache")
    bool bRequiresObjective = true;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Loot Cache")
    TObjectPtr<UGirlSaviorLootCacheDefinition> CacheDefinition;

    void ApplyOpenedVisual(bool bOpened, bool bAnimate);

protected:
    virtual void BeginPlay() override;
    virtual FVector GetInteractionTraceAnchor() const override;

    UFUNCTION(BlueprintImplementableEvent, Category = "Loot Cache")
    void OnOpenedVisualChanged(bool bOpened, bool bAnimate);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot Cache")
    TObjectPtr<USceneComponent> LidHinge;

    UPROPERTY(EditAnywhere, Category = "Loot Cache")
    TObjectPtr<UMaterialInterface> WoodMaterial;

    UPROPERTY(EditAnywhere, Category = "Loot Cache")
    TObjectPtr<UMaterialInterface> MetalMaterial;

private:
    void ApplyVisualMaterials();
    void SetLidProgress(float Progress);

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> WoodVisuals;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> MetalVisuals;

    float OpeningSeconds = 0.0f;
    bool bOpeningRequested = false;
};
