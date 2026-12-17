#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Expeditions/Traps/GirlSaviorSurfaceTrial.h"
#include "Save/GirlSaviorExpeditionCheckpoint.h"
#include "GirlSaviorSlipperyFloor.generated.h"

class ACharacter;
class AGirlSaviorSlipperyFloor;
class AGirlSaviorLootCache;
class UAudioComponent;
class UBoxComponent;
class UGirlSaviorSlipVisuals;

UCLASS()
class UGirlSaviorSlipperySurfaces : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    static AGirlSaviorSlipperyFloor* FindSurface(const ACharacter* Pawn);
    static bool IsSlidingSurface(const ACharacter* Pawn) { return FindSurface(Pawn) != nullptr; }
    static FVector WalkingIntent(const ACharacter& Pawn);
    static bool RejectDashOnWetFloor(const ACharacter* Pawn);
private:
    friend class AGirlSaviorSlipperyFloor;
    TArray<TWeakObjectPtr<class AGirlSaviorSlipperyFloor>> Patches;
};

UCLASS(NotBlueprintable)
class GIRLSAVIOR_API AGirlSaviorSlipperyFloor : public AActor
{
    GENERATED_BODY()
public:
    AGirlSaviorSlipperyFloor();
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
    int32 GetSurfaceSeed() const { return SurfaceSeed; }
    bool IsSlipperyAt(const ACharacter& Pawn) const;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    friend class FSlipContactTest;
    friend class UGirlSaviorSlipperySurfaces;
    int32 SurfaceSeed = 0;
    double NextDeniedTime = 0.;
    void RefreshReward();
    void CheckTrial(const ACharacter* Hero, float DeltaSeconds);
    void UpdateContacts(ACharacter& Hero);
    void PlayCue(FVector LocalPoint, float Frequency, float Gain, bool bFriction = false);
    UPROPERTY()
    TObjectPtr<UGirlSaviorSlipVisuals> Visuals;
    UPROPERTY()
    TObjectPtr<UBoxComponent> Column;
    UPROPERTY()
    TObjectPtr<UBoxComponent> Vicinity;
    UPROPERTY()
    FGirlSaviorRuntimeCheckpointSideContent State;

    struct FSurface : FGirlSaviorSurfaceMarkers
    {
        int32 Tier = 0;
        FVector2D HalfSize = FVector2D::ZeroVector;
        FVector2D Chest = FVector2D::ZeroVector;
    } Geometry;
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
        bool bMoving = false;
    };
    TMap<TWeakObjectPtr<ACharacter>, FContact> Contacts;
    TArray<TWeakObjectPtr<UAudioComponent>> Cues;
    double NextDropTime = 0;
    double NextGlideTime = 0;
    double NextRustleTime = 0;
    double NextCorrectionTime = 0;
};
