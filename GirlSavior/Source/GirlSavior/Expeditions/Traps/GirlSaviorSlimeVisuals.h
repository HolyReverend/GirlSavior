#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Expeditions/Traps/SlimeVisualSurface.h"
#include "GirlSaviorSlimeVisuals.generated.h"

class ACharacter;
class UProceduralMeshComponent;
struct FGirlSaviorSlimeGeometry;

UCLASS()
class GIRLSAVIOR_API UGirlSaviorSlimeVisuals : public UActorComponent
{
    GENERATED_BODY()

public:
    DECLARE_MULTICAST_DELEGATE_OneParam(FSlimeBubbleBurst, FVector);
    FSlimeBubbleBurst OnBubbleBurst;

    UGirlSaviorSlimeVisuals();
    bool Build(const FGirlSaviorSlimeGeometry& Geometry, int32 Seed, bool bTrial);
    void SetTrialStage(int32 Stage, bool bSilent);
    void CueCorrection(FVector LocalPoint);
    bool HasSurfacePressure(const ACharacter* Pawn) const;
    void SetFootContact(ACharacter* Pawn, FVector LocalFoot, bool bWet, bool bFirstRelease);
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FGirlSaviorSlimeVisualTest;
    void UpdateColumnView(FVector CameraLocal, FVector HeroLocal, float DeltaTime);
    GirlSavior::SlimeArt::FLiquidSurface Liquid;
    FBox UpperBounds{ForceInit};
    float ColumnRetraction = 0.f;

    struct FContact
    {
        TWeakObjectPtr<ACharacter> Character;
        FVector Foot = FVector::ZeroVector;
        float PeelSeconds = 0;
        float Stride = 0;
    };
    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
    TArray<FContact> Contacts;
    FVector Marks[3]{};
    int32 TrialStage = INDEX_NONE;
    float CorrectionSeconds = 0;
    float FillSeconds = 0;
};
