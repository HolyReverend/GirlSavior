#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GirlSaviorFloorVisuals.generated.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceConstant;
struct FGirlSaviorFloorGeometry;

UCLASS()
class GIRLSAVIOR_API UGirlSaviorFloorVisuals : public UActorComponent
{
    GENERATED_BODY()

public:
    static constexpr float ImpactSeconds = 0.30f;
    UGirlSaviorFloorVisuals();
    void Build(FVector2D FloorSizeCm, int32 Seed, bool bTrial, FVector2D RoomCenterLocalCm,
        const FGirlSaviorFloorGeometry& Geometry);
    void BindRoomFloor(const UStaticMeshComponent& Source);
    void Restore(float WarningProgress, bool bCollapsed, bool bComplete);
    void BeginWarning(FVector LocalFeet);
    void SetWarningProgress(float Progress);
    void Collapse();
    void BounceBoot();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    friend class FGirlSaviorFloorVisualTest;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
    float DropAge = -1;
    float BootAge = -1;
    FVector LowerBoot = FVector::ZeroVector;
    FBox2D ContactBounds{ForceInit};
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceConstant> RoomFinish;
};
