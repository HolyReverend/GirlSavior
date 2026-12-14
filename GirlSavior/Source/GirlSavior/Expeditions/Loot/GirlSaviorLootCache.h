#pragma once

#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "Expeditions/Loot/GirlSaviorChestStyle.h"
#include "GirlSaviorLootCache.generated.h"

class UGirlSaviorLootCacheDefinition;
class UMaterialInterface;
class UProceduralMeshComponent;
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
    bool TryInstallChestVisual(FGuid RunId, EGirlSaviorChestStyle Style);
    bool TryInstallPuzzleChoiceVisual(FName ActionId, int32 ChoiceIndex, FGuid RunId);
    void PosePuzzleChoice(float LidDegrees, float LiftCm = 0.f, float PawExtension = 0.f, float SealPress = 0.f);

    UPROPERTY(EditDefaultsOnly, Category = "Loot Cache")
    TObjectPtr<UMaterialInterface> ChestMaterial;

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
    bool TryInstallChestGeometry(uint32 Seed, EGirlSaviorChestStyle Style);
    void RestoreBoxVisuals();
    void LogChestWitness() const;

    UPROPERTY(Transient, DuplicateTransient)
    TObjectPtr<UProceduralMeshComponent> ChestBody;

    UPROPERTY(Transient, DuplicateTransient)
    TObjectPtr<UProceduralMeshComponent> ChestLid;

    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> PuzzleChoiceClue;

    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> DiscoveredMimic;

    uint32 InstalledSeed = 0;
    EGirlSaviorChestStyle InstalledStyle = EGirlSaviorChestStyle::Supply;

    void ApplyVisualMaterials();
    void SetLidProgress(float Progress);

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> WoodVisuals;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> MetalVisuals;

    float OpeningSeconds = 0.0f;
    float OpeningAngleDegrees = 105.f;
    bool bOpeningRequested = false;
};
