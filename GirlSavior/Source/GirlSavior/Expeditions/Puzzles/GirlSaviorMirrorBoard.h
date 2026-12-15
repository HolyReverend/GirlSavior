#pragma once

#include "GameFramework/Actor.h"
#include "Expeditions/Puzzles/MagicMirrors.h"
#include "GirlSaviorMirrorBoard.generated.h"

class AGirlSaviorLootCache;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USoundBase;
class UAudioComponent;

UCLASS()
class AGirlSaviorMirrorBoard final : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorMirrorBoard();
    bool Install(int32 InTier, int32 LayoutSeed, FName Room, AGirlSaviorLootCache& Cache);
    void Project(uint8 Pose, bool bLive, int32 Action = INDEX_NONE);
    void SetClaimed(bool bClaimed);
    void ShowBlockedAction(int32 Action);
    bool IsRewardReady() const { return bSolved && Reveal >= 1.f; }
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    struct FFrame
    {
        TWeakObjectPtr<USceneComponent> Pivot, Latch;
        TWeakObjectPtr<UMaterialInstanceDynamic> Rim;
        float StartYaw = 0, TargetYaw = 0, Travel = 1;
    };
    struct FPath
    {
        GirlSavior::Mirrors::FRay Ray;
        TWeakObjectPtr<USceneComponent> Shaft;
        TWeakObjectPtr<USceneComponent> Bead;
        TWeakObjectPtr<UMaterialInstanceDynamic> Light;
        float Brightness = 0;
        bool bActive = false;
    };
    struct FSocket
    {
        TWeakObjectPtr<USceneComponent> Circle, Triangle, Cross, Fill, Guide;
    };

    void ApplyMotion(float Seconds);
    void StopSounds();
    TWeakObjectPtr<UAudioComponent> ClickVoice, ChimeVoice;
    FFrame Frames[3];
    FSocket Sockets[2];
    TArray<FPath> Paths;
    TWeakObjectPtr<USceneComponent> Straw, Dust, ResetMark, BlockMark;
    TWeakObjectPtr<UPointLightComponent> NicheLight, DecoyLights[3];
    float Contact[3] = {};
    bool bContact[3] = {};
    TWeakObjectPtr<AGirlSaviorLootCache> Reward;
    UPROPERTY(Transient)
    TObjectPtr<USoundBase> Click;
    UPROPERTY(Transient)
    TObjectPtr<USoundBase> Chime;
    FVector RewardHome = FVector::ZeroVector;
    int32 Tier = 0;
    uint8 CurrentPose = 0;
    bool bSolved = false, bClaimedAlready = false, bDummyLit = false;
    float Reveal = 1, Duck = 1, Puff = 1, ResetPulse = 1, BlockPulse = 1;
    double NextPuffSeconds = 0;
};
