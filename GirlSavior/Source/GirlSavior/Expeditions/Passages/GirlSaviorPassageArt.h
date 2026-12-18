#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorPassageArt.generated.h"

namespace GirlSavior::PuzzleArt { struct FMesh; }
namespace GirlSavior::PassageArt
{
    /** Common closed leaf for the moving entrance and the three inactive thresholds. */
    void BuildCampLeaf(PuzzleArt::FMesh& Leaf, double Side);
}

class UMaterialInstance;
class UProceduralMeshComponent;

/** Cosmetic shell only. The transition subsystem owns the supporting floor and gate interlock. */
UCLASS()
class GIRLSAVIOR_API AGirlSaviorPassageArt : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorPassageArt();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

    /** 0 Gathering, 1 Camp gallery, 2 Abyss gallery, 3 gateway, 4 mock interior, 5 resident mock gate. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Passage", meta=(ClampMin="0", ClampMax="5"))
    int32 SectionIndex = 0;

    UPROPERTY(EditDefaultsOnly, Category="Passage")
    TObjectPtr<UMaterialInstance> Surface;

    UPROPERTY(EditAnywhere, Category="Passage")
    int32 MasonrySeed = 56;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Passage", meta=(ClampMin="0.01", ClampMax="0.32"))
    float SlideSeconds = .28f;

    UFUNCTION(BlueprintCallable, Category="Passage")
    void SetGateOpen(bool bOpen);
    void ResetForThresholdChange();
    void SetCampGalleryVisible(bool bFloorVisible, bool bWallsVisible);
    void SetWaiting(bool bWaiting);
    bool IsPhysicallyClear() const;
    bool IsMoving() const;

    /** Bend gallery B at its fixed entrance and orient the gateway cutaway for the exit yaw. */
    void SetGalleryTurn(int32 QuarterTurns);

private:
    void BuildArt();
    void ApplyLeafTravel();
    void RefreshCutaway();
    void RefreshEffects(float DeltaSeconds);
    FTimerHandle CutawayTimer;

    UPROPERTY(Transient, DuplicateTransient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Parts;

    bool bTargetOpen = false;
    bool bWaitingForPath = false;
    float PulseSeconds = 0.f;
    float DustSeconds = 0.f;
    int32 GalleryTurn = 0;
    bool bCutAway = false;
    float OpenFraction = 0.f;
};
