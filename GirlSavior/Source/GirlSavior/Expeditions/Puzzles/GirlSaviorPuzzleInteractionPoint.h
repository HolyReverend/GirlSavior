#pragma once

#include "Expeditions/GirlSaviorExpeditionInteractionPoint.h"
#include "GirlSaviorPuzzleInteractionPoint.generated.h"

class USceneComponent;

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorPuzzleInteractionPoint : public AGirlSaviorExpeditionInteractionPoint
{
    GENERATED_BODY()

public:
    AGirlSaviorPuzzleInteractionPoint();
    virtual void OnConstruction(const FTransform& Transform) override;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle")
    bool bMarkedVase = false;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle", meta = (Units = "cm"))
    float FloorOffsetFromPointCm = -90.f;

    FVector GetFloorCueLocation() const;
    void ApplyPuzzleVisual(bool bPuzzleSolved);

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> RequestSign;

    UPROPERTY()
    TObjectPtr<USceneComponent> IntactVase;

    UPROPERTY()
    TObjectPtr<USceneComponent> BrokenVase;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> ClayPieces;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> CrackPieces;
};
