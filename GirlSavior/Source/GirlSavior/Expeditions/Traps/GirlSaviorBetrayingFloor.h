#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Expeditions/Traps/GirlSaviorFloorGeometry.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "GirlSaviorBetrayingFloor.generated.h"

class AGirlSaviorCharacter;
class UBoxComponent;
class UGirlSaviorFloorVisuals;
class USoundBase;
class USoundAttenuation;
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
    bool TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, FVector2D FloorSizeCm,
        int32 Seed = 0, FVector2D RoomCenterLocalCm = FVector2D::ZeroVector,
        const FGirlSaviorFloorGeometry& InGeometry = FGirlSaviorFloorGeometry());
    FTransform GetRewardChestTransform() const { return Geometry.ChestToFloor() * GetActorTransform(); }
    bool IsTrialComplete() const;
    int32 GetTrialTier() const;
    bool TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    FGirlSaviorRuntimeCheckpointSideContent Capture() const { return State; }

    bool IsPursuitTargetOnUnstableFloor(const FVector& WorldCenter) const;
    void BindRoomFloor(const UStaticMeshComponent& Source);
    bool IsTrialRewardAvailable() const;
    // The cache owner commits the candidate with the bag and cache, then applies the verified record.
    bool TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const;
    virtual void Tick(float DeltaSeconds) override;

private:
    FGirlSaviorFloorGeometry Geometry;
    void ApplyState();
    void PlayStoneSound(USoundBase* Sound, float Gain, float Pitch, FVector LocalPoint);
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
    TObjectPtr<UGirlSaviorFloorVisuals> Visuals;
    UPROPERTY()
    TObjectPtr<USoundBase> Stone;
    UPROPERTY()
    TObjectPtr<USoundBase> Fracture;
    UPROPERTY()
    TObjectPtr<USoundAttenuation> Attenuation;

    float ImpactDelay = 0;
    int32 ScrapeStep = 0;
    TWeakObjectPtr<AGirlSaviorCharacter> FallingHero;
    uint64 WarningStartFrame = 0;
};
