#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorExpeditionPuzzle.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorCombatDoor;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
class AGirlSaviorExpeditionInteractionPoint;
class AGirlSaviorLootCache;
class AGirlSaviorPuzzleInteractionPoint;
class UGirlSaviorExpeditionLootComponent;
class UGirlSaviorExpeditionPuzzleDefinition;
class UInstancedStaticMeshComponent;
struct FGirlSaviorExpeditionCheckpointPuzzle;
struct FGirlSaviorMaterialAward;
struct FGirlSaviorRunLootSnapshot;

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorExpeditionPuzzle : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorExpeditionPuzzle();
    virtual void OnConstruction(const FTransform& Transform) override;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle")
    FName PuzzleId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle")
    FName RoomId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle")
    FName GateConnectionId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle")
    TObjectPtr<AGirlSaviorPuzzleInteractionPoint> RequestPoint;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle")
    TObjectPtr<AGirlSaviorPuzzleInteractionPoint> VasePoint;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle")
    TObjectPtr<AGirlSaviorLootCache> RewardCache;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Puzzle")
    TObjectPtr<UGirlSaviorExpeditionPuzzleDefinition> Definition;

    bool BindPuzzle(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCombatRoom& Room, AGirlSaviorCombatDoor& Gate, FText& OutError);
    bool OwnsPoint(const AGirlSaviorExpeditionInteractionPoint& Point) const;
    FText GetActionPrompt(const AGirlSaviorExpeditionInteractionPoint& Point) const;
    FText GetActionStatus(const AGirlSaviorExpeditionInteractionPoint& Point, const AGirlSaviorCharacter& Hero) const;
    bool TryUsePuzzleAction(FName SourceId, AGirlSaviorCharacter& Hero, UGirlSaviorExpeditionLootComponent& Loot, FText& OutStatus);
    void ApplySolvedState(bool bNewSolved);
    bool TryCaptureCheckpoint(const FGirlSaviorRunLootSnapshot& Loot, FName FamilyId, FName VariantId,
        TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, FGirlSaviorExpeditionCheckpointPuzzle& OutPuzzle) const;
    bool CanRestoreCheckpoint(const FGirlSaviorExpeditionCheckpointPuzzle& SavedPuzzle, const FGirlSaviorRunLootSnapshot& SavedLoot,
        FName FamilyId, FName VariantId, TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, bool bSavedGateOpen) const;
    // Apply after validation and the route's loot projection on this bound puzzle.
    void ApplyCheckpoint(const FGirlSaviorExpeditionCheckpointPuzzle& SavedPuzzle);
    static bool HasThreatAtPuzzle(const AGirlSaviorCombatEncounter& Encounter, const AGirlSaviorCharacter& Hero);

    UFUNCTION(BlueprintPure, Category = "Puzzle")
    bool IsSolved() const { return bSolved; }

protected:
    UFUNCTION(BlueprintImplementableEvent, Category = "Puzzle")
    void OnPuzzleSolved();

private:
    bool TryBuildCheckpointAssignment(FName FamilyId, FName VariantId, TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards,
        FGirlSaviorExpeditionCheckpointPuzzle& OutPuzzle) const;
    void ProjectSolvedPresentation();
    bool CanUsePuzzle(const AGirlSaviorCharacter& Hero) const;
    FText GetRequestAndHint() const;
    void RefreshFloorGuide();
    void AddFloorGuide(const FVector& Start, const FVector& End);

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FloorGuide;

    TWeakObjectPtr<AGirlSaviorCombatEncounter> BoundEncounter;
    TWeakObjectPtr<AGirlSaviorCombatRoom> BoundRoom;
    TWeakObjectPtr<AGirlSaviorCombatDoor> BoundGate;
    mutable double NextThreatPreviewSeconds = 0.0;
    mutable bool bThreatPreview = false;
    bool bSolved = false;
    bool bReadRequest = false;
};
