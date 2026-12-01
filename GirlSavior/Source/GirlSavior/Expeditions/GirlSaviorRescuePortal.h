#pragma once

#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "GirlSaviorRescuePortal.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorRescuePortal : public AGirlSaviorExpeditionInteractionPoint
{
    GENERATED_BODY()

public:
    AGirlSaviorRescuePortal();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void SetRescueVisualState(EGirlSaviorRescuePhase Phase, bool bHeroInChargeZone) override;
    virtual void PlayVerifiedRescueVisual() override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditAnywhere, Category = "Rescue|Presentation")
    TObjectPtr<UMaterialInterface> FrameMaterial;

    UPROPERTY(EditAnywhere, Category = "Rescue|Presentation")
    TObjectPtr<UMaterialInterface> PortalGlowMaterial;

    UPROPERTY(EditInstanceOnly, Category = "Rescue|Presentation", meta = (Units = "cm"))
    float FloorOffsetFromZoneCenterCm = -93.f;

private:
    void RefreshOutlineGeometry();
    void RefreshVisualState();

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> BoundaryEdges;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> FramePieces;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> PortalAperture;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> BoundaryGlow;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ApertureGlow;

    EGirlSaviorRescuePhase VisualPhase{};
    bool bHeroInside = false;
    bool bDeparturePresented = false;
    float DepartureElapsedSeconds = 0.f;
};
