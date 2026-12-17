#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GirlSaviorSlipVisuals.generated.h"

class ACharacter;
class UProceduralMeshComponent;

UCLASS()
class GIRLSAVIOR_API UGirlSaviorSlipVisuals : public UActorComponent
{
    GENERATED_BODY()

public:
    UGirlSaviorSlipVisuals();
    bool Build(int32 Tier, int32 Seed, bool bTrial);
    void SetTrialStage(int32 Stage, bool bSilent);
    void CueDashDenied(FVector LocalFoot);
    void CueCorrection(FVector LocalPoint);
    void SetFootContact(ACharacter* Pawn, FVector LocalFoot, FVector LocalVelocity, bool bBraking, bool bOnSurface);
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FGirlSaviorSlipVisualTest;
    struct FContact
    {
        TWeakObjectPtr<ACharacter> Character;
        float RemainingSeconds = 0;
        float KickSeconds = 0;
        int32 KickCount = 0;
        bool bBracing = false;
        double LengthScale = 1;
        double WidthScale = 1;
    };

    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
    TArray<FContact> Contacts;
    FVector Marks[3]{};
    int32 TrialStage = INDEX_NONE;
    float CorrectionSeconds = 0;
    float DeniedSeconds = 0;
    float FillSeconds = 0;
    float ColumnRetraction = 0;
    void UpdateColumnView(FVector CameraLocal, FVector HeroLocal, float DeltaTime);
};
