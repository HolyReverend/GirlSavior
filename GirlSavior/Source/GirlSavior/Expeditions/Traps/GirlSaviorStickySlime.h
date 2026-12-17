#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Expeditions/Traps/GirlSaviorSlimeGeometry.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "GirlSaviorStickySlime.generated.h"

class ACharacter;
class AGirlSaviorLootCache;
class UAudioComponent;
class UBoxComponent;
class UGirlSaviorSlimeVisuals;

UCLASS()
class UGirlSaviorSlimeSurfaces : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    static float WalkingFactor(const ACharacter* Pawn);
private:
    friend class AGirlSaviorStickySlime;
    TArray<TWeakObjectPtr<class AGirlSaviorStickySlime>> Patches;
};

UCLASS(NotBlueprintable)
class GIRLSAVIOR_API AGirlSaviorStickySlime : public AActor
{
    GENERATED_BODY()
public:
    AGirlSaviorStickySlime();
    bool TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, int32 Seed);
    static bool IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    bool TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    FGirlSaviorRuntimeCheckpointSideContent Capture() const { return State; }
    bool IsTrialComplete() const { return Trial.Stage == 3; }
    bool IsTrialRewardAvailable() const { return IsTrialComplete() && !State.bRewardClaimed && RevealDelay <= 0; }
    int32 GetTrialTier() const { return Geometry.Tier; }
    int32 GetTrialStage() const { return Trial.Stage; }
    bool TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const;
    void BindReward(AGirlSaviorLootCache& Cache, class AGirlSaviorExpeditionRoute& Route);
    FTransform GetRewardChestTransform() const;
    bool IsStickyAt(const ACharacter& Pawn) const;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FSlimeContactTest;
    void RefreshReward();
    void CheckTrial(const ACharacter* Hero, float DeltaSeconds);
    void UpdateContacts(ACharacter& Hero);
    void HandleBubbleBurst(FVector LocalPoint);
    void PlayCue(FVector LocalPoint, float Frequency, float Gain, bool bPeel = false);
    UPROPERTY()
    TObjectPtr<UGirlSaviorSlimeVisuals> Visuals;
    UPROPERTY()
    TObjectPtr<UBoxComponent> Column;
    UPROPERTY()
    TObjectPtr<UBoxComponent> Vicinity;
    UPROPERTY()
    FGirlSaviorRuntimeCheckpointSideContent State;

    FGirlSaviorSlimeGeometry Geometry;
    FGirlSaviorSurfaceTrial Trial;
    TWeakObjectPtr<AGirlSaviorLootCache> Reward;
    TWeakObjectPtr<class AGirlSaviorExpeditionRoute> RewardRoute;
    TOptional<FVector2D> PreviousHero;
    TWeakObjectPtr<USceneComponent> TrackedRoot;
    FDelegateHandle TransformHandle;
    float RevealDelay = 0;
    bool bTeleported = false;
    struct FContact
    {
        FVector Foot = FVector::ZeroVector;
        double Distance = 0;
        bool bWet = false;
        bool bReleased = false;
    };
    TMap<TWeakObjectPtr<ACharacter>, FContact> Contacts;
    TArray<TWeakObjectPtr<UAudioComponent>> Cues;
    double NextBubbleTime = 0;
    double NextStepTime = 0;
    bool bHasWetContacts = false;
    double NextCorrectionTime = 0;
};
