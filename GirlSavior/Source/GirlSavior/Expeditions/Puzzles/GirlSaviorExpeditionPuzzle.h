#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Expeditions/Puzzles/RunawayKeyLayout.h"
#include "Expeditions/Puzzles/CapriciousDoorLap.h"
#include "Expeditions/Puzzles/Presentation/CapriciousDoorArt.h"
#include "Expeditions/Puzzles/Presentation/RunawayKeyArt.h"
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

    UPROPERTY(Transient)
    TObjectPtr<AGirlSaviorPuzzleInteractionPoint> CatchPoint;

    UPROPERTY(Transient)
    TObjectPtr<AGirlSaviorPuzzleInteractionPoint> StatuePoint;

    AGirlSaviorPuzzleInteractionPoint* GetSecondaryPoint() const;
    bool IsStatueRequest() const { return StatuePoint != nullptr; }
    int32 GetLapProgress() const { return Lap.Count; }
    int32 GetLapDirection() const { return Lap.Direction; }
    bool CanStartLap() const;
    void ConfigureStatueRequest(AGirlSaviorPuzzleInteractionPoint& Anchor, int32 RouteSeed);
    FText GetDoorRoomStatus(const AGirlSaviorCharacter& Hero) const;
    bool IsRunawayKey() const;
    bool HasCapturedKey() const { return Chase.HasKey(); }
    bool CanCatchKey() const { return Chase.Phase == GirlSavior::RunawayKey::EPhase::Waiting; }
    void SetRewardClaimed(bool bClaimed);
    void SetGateHiddenByCamera(bool bObstructed) { KeyArt.SetGateHiddenByCamera(bObstructed); }
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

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
    bool TryUnlockPassage(UGirlSaviorExpeditionLootComponent& Loot, FText& OutStatus);
    void TickDoorRequest();
    void ProjectRing();
    void ResetDoorAttempt();
    void SetReadingBrow(bool bRaise);
    UPROPERTY(Transient)
    TObjectPtr<class UBoxComponent> StatueBlocker;

    UPROPERTY(Transient)
    TObjectPtr<class UPointLightComponent> PortraitLight;

    GirlSavior::CapriciousDoor::FLap Lap;
    GirlSavior::CapriciousDoor::FArt StatueArt;
    bool bAnimatingFootprints = false;
    int32 SuccessFirstPrint = INDEX_NONE;
    double SuccessStartedSeconds = 0.;
    double DoorMessageUntilSeconds = 0.;
    FText DoorMessage;
    bool bBrowRaised = false;
    bool bRewardClaimed = false;

    bool InstallRunawayKey(FGuid RunId);
    void ProjectKeyState();
    FText GetKeyHint() const;
    bool TryUseKeyAction(bool bAtLock, FText& OutStatus);
    UPROPERTY(Transient)
    TObjectPtr<class UBoxComponent> PierBlocker;

    GirlSavior::RunawayKey::FChase Chase;
    GirlSavior::RunawayKey::FArt KeyArt;
    float GateLift = 0.f;
    void ProjectSolvedPresentation();
    bool CanUsePuzzle(const AGirlSaviorCharacter& Hero) const;
    FText GetRequestAndHint() const;
    void RefreshFloorGuide();
    void AddFloorGuide(const FVector& Start, const FVector& End);

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FloorGuide;

    UPROPERTY(Transient)
    TObjectPtr<class UProceduralMeshComponent> DoorInlay;

    TWeakObjectPtr<AGirlSaviorCombatEncounter> BoundEncounter;
    TWeakObjectPtr<AGirlSaviorCombatRoom> BoundRoom;
    TWeakObjectPtr<AGirlSaviorCombatDoor> BoundGate;
    mutable double NextThreatPreviewSeconds = 0.0;
    mutable bool bThreatPreview = false;
    bool bSolved = false;
    bool bReadRequest = false;
};
