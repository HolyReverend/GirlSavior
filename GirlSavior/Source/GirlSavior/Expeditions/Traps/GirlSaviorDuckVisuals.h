#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GirlSaviorDuckVisuals.generated.h"

class ACharacter;
class UMeshComponent;
class UProceduralMeshComponent;

UCLASS()
class UGirlSaviorDuckVisuals : public USceneComponent
{
    GENERATED_BODY()
public:
    bool Build(int32 Seed, bool bTrial);
    void Update(ACharacter* Hero, float RemainingSeconds, bool bReady, int32 Stage, float DeltaSeconds, bool bSilent);
    void Denied() { DenialTime = .25f; }
    void Recovered() { RecoveryTime = .48f; }
    bool IsPoofActive() const { return PoofTime>0 || RecoveryTime>0; }
    void TrialError() { RetryTime = .65f; }
    void ResetHero();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FDuckVisualTest;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
    TWeakObjectPtr<ACharacter> Transformed;
    TWeakObjectPtr<UMeshComponent> HiddenBody;
    TArray<FVector> TimerVertices;
    float DenialTime = 0;
    float RecoveryTime = 0;
    float RetryTime = 0;
    float PoofTime = 0;
    float ReadyBlend = 1;
    float ColumnCut = 0;
    double DuckYaw = 0;
    float Stride = 0;
    float BobTime = 0;
    int32 LastStage = 0;
    float MarkTime = 0;
};
