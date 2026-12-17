#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "GirlSaviorDuckCurse.generated.h"

class AGirlSaviorCharacter;
class AGirlSaviorLootCache;
class AGirlSaviorExpeditionRoute;

UCLASS(NotBlueprintable)
class GIRLSAVIOR_API AGirlSaviorDuckCurse : public AActor
{
    GENERATED_BODY()
public:
    AGirlSaviorDuckCurse();
    static bool IsValidRecordedState(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    bool TryInitialize(const FGirlSaviorRuntimeCheckpointSideContent& Side, int32 Seed);
    bool TryRestore(const FGirlSaviorRuntimeCheckpointSideContent& Side);
    FGirlSaviorRuntimeCheckpointSideContent Capture() const { return State; }
    FName GetRoomId() const { return State.RoomId; }
    void RefreshRestoredForm(AGirlSaviorCharacter& Hero);
    void LeaveRoom();
    int32 GetTrialStage() const { return Stage; }
    int32 GetTrialTier() const { return 1; }
    bool IsTrialComplete() const { return Stage == 3; }
    bool IsTrialRewardAvailable() const { return IsTrialComplete() && !State.bRewardClaimed && RevealDelay <= 0; }
    bool TryStageRewardClaim(FGirlSaviorRuntimeCheckpointSideContent& Out) const;
    void BindReward(AGirlSaviorLootCache& Cache, AGirlSaviorExpeditionRoute& Route);
    FTransform GetRewardChestTransform() const;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FDuckContactTest;
    void Advance(AGirlSaviorCharacter& Hero, FVector LocalFeet, bool bGround, float Seconds);
    void AttachEffect(AGirlSaviorCharacter& Hero);
    void RemoveEffect(bool bRecovered);
    void FireDenied();
    void RefreshReward();
    enum class ECue : uint8 { Hum, Quack, Step, Block, Recover, Error, Start, Finish };
    void PlayCue(FVector LocalPoint, ECue Cue);
    UPROPERTY()
    TObjectPtr<class UGirlSaviorDuckVisuals> Visuals;
    UPROPERTY()
    FGirlSaviorRuntimeCheckpointSideContent State;
    TWeakObjectPtr<AGirlSaviorLootCache> Reward;
    TWeakObjectPtr<AGirlSaviorExpeditionRoute> RewardRoute;
    TWeakObjectPtr<AGirlSaviorCharacter> Affected;
    TWeakObjectPtr<USceneComponent> TrackedRoot;
    TArray<TWeakObjectPtr<UAudioComponent>> Cues;
    TOptional<FVector2D> PreviousGround;
    FDelegateHandle TransformHandle;
    bool bTeleported = false;
    bool bInside = false;
    bool bPlayedQuack = false;
    bool bRestorePending = false;
    int32 Stage = 0;
    float RevealDelay = 0;
    double NextHum = 0;
    double NextError = 0;
};
