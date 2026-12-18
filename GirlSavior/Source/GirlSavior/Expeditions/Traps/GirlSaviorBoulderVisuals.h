#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GirlSaviorBoulderVisuals.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class UGirlSaviorBoulderVisuals : public UActorComponent
{
    GENERATED_BODY()
public:
    UGirlSaviorBoulderVisuals();
    bool Build(int32 Seed, bool bTrial);
    void Present(float Elapsed, bool bBlocked, bool bStarted, bool bCrossed, bool bComplete);
    void Contact(FVector WorldPoint, bool bProtected);
    void Reject();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DustMaterial;
    float SettleTime = 0;
    float PlateTravel = 0;
    bool bWasRolling = false;
    bool bMissed = false;
    float Rejection = 0;
    float ImpactTime[3] = {};
    int32 NextImpact = 0;
};
