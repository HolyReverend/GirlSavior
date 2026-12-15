#pragma once

#include "CoreMinimal.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlatesDefinition.h"
#include "GameFramework/Actor.h"
#include "GirlSaviorMusicalPlates.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorPlayerCameraManager;
class AGirlSaviorCombatEncounter;
class AGirlSaviorCombatRoom;
class AGirlSaviorExpeditionInteractionPoint;
class AGirlSaviorLootCache;
class AGirlSaviorMusicalPlatesDisplay;
class UAudioComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
class UGirlSaviorExpeditionLootComponent;
class UInstancedStaticMeshComponent;
struct FGirlSaviorExpeditionCheckpointPuzzle;
struct FGirlSaviorMaterialAward;
struct FGirlSaviorRunLootSnapshot;

enum class EGirlSaviorMusicalPlatesPhase : uint8
{
    AwaitShow,
    Showing,
    AcceptingInput,
    Recovering,
    Solved
};

enum class EGirlSaviorMusicalPlatesStep : uint8
{
    Ignored,
    Correct,
    Wrong,
    Complete
};

class FGirlSaviorMusicalPlatesAttempt
{
public:
    static constexpr int32 HintUnlockErrorCount = 2;

    void StartShow(const UGirlSaviorMusicalPlatesDefinition& Definition, double GameSeconds);
    bool AdvanceShow(const UGirlSaviorMusicalPlatesDefinition& Definition, double GameSeconds);
    bool SampleGroundedEntry(TOptional<EGirlSaviorMusicalPlateSymbol> OccupiedPlate, bool bGrounded);
    EGirlSaviorMusicalPlatesStep EnterPlate(const UGirlSaviorMusicalPlatesDefinition& Definition,
        EGirlSaviorMusicalPlateSymbol Symbol, double GameSeconds);
    bool FinishRecoveryIfDue(double GameSeconds);
    bool TryRevealHint();
    void ResetAttempt();
    void ApplySolvedState(bool bSolved);

    void RestoreCheckpointProgress(int32 SavedErrorCount, bool bSavedHintRevealed, bool bSolved);

    EGirlSaviorMusicalPlatesPhase GetPhase() const { return Phase; }
    int32 GetActiveShowIndex() const { return bShowingSignal ? ShowIndex : INDEX_NONE; }
    int32 GetEnteredCount() const { return EnteredCount; }
    int32 GetErrorStep() const { return ErrorStep; }
    int32 GetErrorCount() const { return ErrorCount; }
    bool IsHintAvailable() const { return ErrorCount >= HintUnlockErrorCount; }
    bool IsHintRevealed() const { return bHintRevealed; }


private:
    EGirlSaviorMusicalPlatesPhase Phase = EGirlSaviorMusicalPlatesPhase::AwaitShow;
    double RecoveryEndSeconds = 0.0;
    double ShowSegmentEndSeconds = 0.0;
    int32 ShowIndex = INDEX_NONE;
    int32 EnteredCount = 0;
    int32 ErrorStep = INDEX_NONE;
    int32 ErrorCount = 0;
    bool bShowingSignal = false;
    bool bWasOnGroundedBypass = false;
    bool bHintRevealed = false;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorMusicalPlates : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorMusicalPlates();
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Musical Plates")
    FName PuzzleId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Musical Plates")
    FName RoomId;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Musical Plates")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> ShowPoint;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Musical Plates")
    TObjectPtr<AGirlSaviorExpeditionInteractionPoint> HintPoint;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Musical Plates")
    TObjectPtr<AGirlSaviorLootCache> RewardCache;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Musical Plates")
    TArray<TObjectPtr<AGirlSaviorMusicalPlate>> Plates;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Musical Plates")
    TObjectPtr<AGirlSaviorMusicalPlatesDisplay> Display;

    bool BindPuzzle(AGirlSaviorCombatEncounter& Encounter, AGirlSaviorCombatRoom& Room,
        const UGirlSaviorMusicalPlatesDefinition& Definition, FText& OutError);
    bool OwnsPoint(const AGirlSaviorExpeditionInteractionPoint& Point) const;
    FText GetActionPrompt(const AGirlSaviorExpeditionInteractionPoint& Point) const;
    FText GetActionStatus(const AGirlSaviorExpeditionInteractionPoint& Point, const AGirlSaviorCharacter& Hero) const;
    FText GetRoomStatus(const AGirlSaviorCharacter& Hero) const;
    bool TryUsePuzzleAction(FName SourceId, AGirlSaviorCharacter& Hero, UGirlSaviorExpeditionLootComponent& Loot, FText& OutStatus);
    void ApplySolvedState(bool bSolved);
    void SetRewardClaimed(bool bClaimed);
    bool IsRewardReady() const { return IsSolved() && !bRewardClaimed && !bSlidingReward; }
    bool TryCaptureCheckpoint(const FGirlSaviorRunLootSnapshot& Loot, FName FamilyId, FName VariantId,
        TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, FGirlSaviorExpeditionCheckpointPuzzle& OutPuzzle) const;
    bool CanRestoreCheckpoint(const FGirlSaviorExpeditionCheckpointPuzzle& SavedPuzzle, const FGirlSaviorRunLootSnapshot& SavedLoot,
        FName FamilyId, FName VariantId, TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards, bool bSavedGateOpen) const;
    // Apply after validation and the route's loot projection on this bound puzzle.
    void ApplyCheckpoint(const FGirlSaviorExpeditionCheckpointPuzzle& SavedPuzzle);

    UFUNCTION(BlueprintPure, Category = "Musical Plates")
    bool IsSolved() const { return Attempt.GetPhase() == EGirlSaviorMusicalPlatesPhase::Solved; }

    int32 GetErrorCount() const { return Attempt.GetErrorCount(); }
    EGirlSaviorMusicalPlatesPhase GetPhase() const { return Attempt.GetPhase(); }
    int32 GetEnteredCount() const { return Attempt.GetEnteredCount(); }
    int32 GetSequenceLength() const { return IsValid(BoundDefinition) ? BoundDefinition->Sequence.Num() : 0; }
    bool IsHintAvailable() const { return Attempt.IsHintAvailable(); }
    bool IsHintRevealed() const { return Attempt.IsHintRevealed(); }

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UFUNCTION(BlueprintImplementableEvent, Category = "Musical Plates")
    void OnFirstWrongPlate();

    UFUNCTION(BlueprintImplementableEvent, Category = "Musical Plates")
    void OnPuzzleSolved();

private:
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    friend class FGirlSaviorMusicalPlatesBindingTest;
#endif

    bool TryBuildCheckpointAssignment(FName FamilyId, FName VariantId, TConstArrayView<FGirlSaviorMaterialAward> AdmittedAwards,
        FGirlSaviorExpeditionCheckpointPuzzle& OutPuzzle) const;
    void ProjectSolvedPresentation(bool bLiveSolve = false);
    bool IsActiveHeroInRoom(const AGirlSaviorCharacter& Hero) const;
    bool HasBoundPresentation() const;
    bool CheckThreat(const AGirlSaviorCharacter& Hero, bool bForceRefresh) const;
    AGirlSaviorMusicalPlate* FindOccupiedPlate(const AGirlSaviorCharacter& Hero) const;
    AGirlSaviorMusicalPlate* FindPlate(EGirlSaviorMusicalPlateSymbol Symbol) const;
    void ProcessPlateEntry(AGirlSaviorMusicalPlate& Plate, UGirlSaviorExpeditionLootComponent& Loot);
    void CancelAttempt();
    void UpdateShowSound();
    void StopShowSound();
    void ReleaseDemonstrationCamera();
    void RefreshPresentation(bool bInstant = false);
    void UpdateAcceptedNote(double GameSeconds);
    void RefreshRewardGuide();
    void InstallRewardNiche();
    void SetRewardSlideProgress(float Progress);
    void StartRewardSlide();

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> RewardNiche;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> RewardLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> ChoirLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> SecondChoirLight;

    FVector RewardHome = FVector::ZeroVector;
    double AcceptedNoteEndSeconds = 0.;
    float RewardSlideSeconds = 0.f;
    bool bSlidingReward = false;
    bool bRewardClaimed = false;

    UPROPERTY()
    TObjectPtr<const UGirlSaviorMusicalPlatesDefinition> BoundDefinition;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> RewardGuide;

    TWeakObjectPtr<AGirlSaviorCombatEncounter> BoundEncounter;
    TWeakObjectPtr<AGirlSaviorCombatRoom> BoundRoom;
    TWeakObjectPtr<AGirlSaviorCharacter> AttemptHero;
    TWeakObjectPtr<UAudioComponent> ActiveShowSound;
    TWeakObjectPtr<AGirlSaviorPlayerCameraManager> DemonstrationCamera;
    FGirlSaviorMusicalPlatesAttempt Attempt;
    mutable double NextThreatCheckSeconds = 0.0;
    mutable bool bThreatAtPuzzle = false;
    bool bCacheUnavailable = false;
};
