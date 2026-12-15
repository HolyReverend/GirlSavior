#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"
#include "Expeditions/Puzzles/GirlSaviorMusicalPlate.h"
#include "GirlSaviorMusicalPlatesDisplay.generated.h"

class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorMusicalPlatesDisplay : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorMusicalPlatesDisplay();

    // Sets the idle row shown before the puzzle supplies its admitted sequence.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Musical Plates", meta=(ClampMin="1", ClampMax="3"))
    int32 DisplayTier = 1;

    // Zero places a resonator. A positive tier places a floor sign for that tier.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Musical Plates", meta=(ClampMin="0", ClampMax="3"))
    int32 EntrancePreviewTier = 0;

    void ShowSequence(TConstArrayView<EGirlSaviorMusicalPlateSymbol> Sequence, int32 ActiveShowIndex,
        int32 EnteredCount, int32 ErrorStep, bool bRevealAll, bool bSolved, int32 FirstPhraseLength,
        bool bInstant = false, bool bRecovering = false);
    void ShowEntrancePreview(int32 Tier, bool bRewardClaimed);
    void PlayFirstErrorReaction();
    void ResetErrorReaction();
    void SetCosmeticRunId(FGuid RunId) { CosmeticRunId = RunId; }
    static FVector HintOrnamentLocalCm(int32 SlotCount);
    void SetHintOrnamentVisible(bool bVisible, bool bInstant);

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    static constexpr int32 MaxSequenceSlots = 6;
    FGuid CosmeticRunId;

    void ReconcileCueMaterials();
    void DrawEditorDefaults();
    void ClearDisplay();
    void DrawSequence(TConstArrayView<EGirlSaviorMusicalPlateSymbol> Sequence, int32 ActiveShowIndex,
        int32 EnteredCount, int32 ErrorStep, bool bRevealAll, bool bSolved, int32 FirstPhraseLength,
        bool bInstant = false, bool bRecovering = false);
    void DrawEntrancePreview(int32 Tier, bool bRewardClaimed);
    void UpdateFirstErrorReaction();
    void DrawResonatorFace();
    bool TryShowPipeOrgan(int32 SlotCount, int32 FirstPhraseLength);

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> PipeOrgan;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> SecondOrganBank;

    TOptional<uint32> InstalledOrganSeed;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> StoneBacking;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> TileRecesses;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> LightStrokes;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> EmptyDots;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FilledDots;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> ErrorStrokes;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FaceDetails;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FaceCheeks;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> HintPlaqueBacking;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> HintPlaqueStrokes;

    FTimerHandle FirstErrorReactionTimer;
    double SighStartSeconds = 0.;
    double CheekInflation = 0.;
    struct FKeyPose
    {
        double Singing = 0.;
        double Raised = 0.;
        double Progress = 0.;
        double Reveal = 0.;
        double Error = 0.;
        bool operator==(const FKeyPose&) const = default;
    };
    void UpdateKeys();
    void DrawKeys();
    void UpdateHintOrnament();
    void DrawHintOrnament();
    FTimerHandle HintTimer;
    double HintStartSeconds = 0.;
    double InitialHintAmount = 0.;
    double HintAmount = 0.;
    bool bHintVisible = false;
    FTimerHandle KeyTimer;
    double TransitionStart = 0.;
    TArray<EGirlSaviorMusicalPlateSymbol> Notes;
    TArray<FKeyPose> InitialKeys;
    TArray<FKeyPose> Keys;
    TArray<FKeyPose> TargetKeys;
    bool bShowingRow = false;
    bool bHasRuntimePresentation = false;
};
