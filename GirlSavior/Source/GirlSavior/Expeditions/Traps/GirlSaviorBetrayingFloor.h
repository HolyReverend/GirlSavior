#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "GirlSaviorBetrayingFloor.generated.h"

class AGirlSaviorCharacter;
class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;

// Replaces a rectangular floor. The origin is its walkable center, +X crosses the plate,
// -Y is the bypass and +Y is the ascent. A second slab would seal the pit.
UCLASS(NotBlueprintable)
class GIRLSAVIOR_API AGirlSaviorBetrayingFloor : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorBetrayingFloor();
    static bool IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    bool TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, FVector2D FloorSizeCm);
    bool TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    FGirlSaviorRuntimeCheckpointSideContent Capture() const { return State; }

    FVector GetTrialStartLocation() const;
    bool TryStartTrial(AGirlSaviorCharacter& Hero);
    bool IsTrialRewardAvailable() const;
    // The cache owner commits the candidate with the bag and cache, then applies the verified record.
    bool TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const;
    virtual void Tick(float DeltaSeconds) override;

private:
    enum class ETrialStep : uint8 { Idle, Approach, Crossing, Pit, Ramp, Terrace, Finish };
    void ApplyState();
    void UpdateCracks();
    void UpdateTrial();
    void SetTrialStep(ETrialStep Step);
    void CheckForGroundedActivator();
    UFUNCTION()
    void HandlePlateEntry(UPrimitiveComponent* Volume, AActor* Other, UPrimitiveComponent* Body,
        int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

    UPROPERTY()
    FGirlSaviorRuntimeCheckpointSideContent State;
    UPROPERTY()
    TObjectPtr<UStaticMesh> UnitCube;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Plate;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Pit;
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Ramp;
    UPROPERTY()
    TObjectPtr<UBoxComponent> WarningExclusion;
    UPROPERTY()
    TObjectPtr<UBoxComponent> ContactVolume;
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Cracks;
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Markers;

    TWeakObjectPtr<AGirlSaviorCharacter> TrialHero;
    uint64 WarningStartFrame = 0;
    ETrialStep TrialStep = ETrialStep::Idle;
};
