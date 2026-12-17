#pragma once

#include "CoreMinimal.h"
#include "Core/GirlSaviorGameMode.h"
#include "Subsystems/WorldSubsystem.h"
#include "Expeditions/Passages/GirlSaviorPassageSession.h"
#include "Expeditions/Passages/GirlSaviorPassagePath.h"
#include "Expeditions/Rooms/GirlSaviorPassageCrossing.h"
#include "Expeditions/Passages/GirlSaviorPassageTrace.h"
#include "Expeditions/Passages/GirlSaviorPassageMetrics.h"
#include "Expeditions/Passages/GirlSaviorPassageAudio.h"
#include "GirlSaviorExpeditionTransitionSubsystem.generated.h"

class UInputMappingContext;
class ULevelStreamingDynamic;
class AGirlSaviorCampPlayerController;
class AGirlSaviorCombatDoor;
class AGirlSaviorPassageArt;
class UGirlSaviorCampDefinition;
class UPointLightComponent;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorSeamlessGameMode : public AGirlSaviorGameMode
{
    GENERATED_BODY()

public:
    AGirlSaviorSeamlessGameMode();
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* Player) override;

    UPROPERTY(EditDefaultsOnly, Category="Passage")
    TObjectPtr<UInputMappingContext> PassageContext;

    UPROPERTY(EditDefaultsOnly, Category="Passage")
    TSoftObjectPtr<UWorld> CampLevel;
    UPROPERTY(EditDefaultsOnly, Category="Passage")
    TObjectPtr<class UGirlSaviorTorchSettings> BaseTorch;
    UPROPERTY()
    TSubclassOf<class AGirlSaviorPlayerController> ActionDefaults;
    UPROPERTY()
    TSubclassOf<class AGirlSaviorCharacter> CombatDefaults;
};

UCLASS()
class GIRLSAVIOR_API AGirlSaviorExpeditionEntrance : public AActor
{
    GENERATED_BODY()

public:
    AGirlSaviorExpeditionEntrance();

    UPROPERTY(EditAnywhere, Category="Entrance")
    FName DoorId = TEXT("ResourceGathering.Weapon");
    UPROPERTY(EditAnywhere, Category="Entrance")
    FName MissionId = TEXT("ResourceGathering.Weapon");
    UPROPERTY(EditAnywhere, Category="Entrance")
    FName RegionId = TEXT("Abyss.Start");
    UPROPERTY(EditAnywhere, Category="Entrance")
    EGirlSaviorExpeditionResultRunType Mode = EGirlSaviorExpeditionResultRunType::ResourceGathering;
    UPROPERTY(VisibleAnywhere, Category="Entrance")
    TObjectPtr<class UBoxComponent> Approach;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorExpeditionTransitionSubsystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual TStatId GetStatId() const override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void Deinitialize() override;
    bool Bootstrap(const TSoftObjectPtr<UWorld>& CampLevel);
    bool IsCampReady() const { return bCampReady; }
    bool IsMockReady() const { return bMockReady; }
    bool IsLiveReady() const { return bLiveReady; }
    bool IsLiveActive() const { return bLiveActive; }
    bool IsExchangingGateway() const { return bExchanging; }
    const GirlSavior::Passage::FPath& GetPassagePath() const { return PassagePath; }
    bool CanIsolateEarlyGateway(class AGirlSaviorCombatEncounter& Encounter, FText& Error) const;
    void BeginDepositedReturn(class AGirlSaviorCombatEncounter& Encounter, bool bTerminal = false, bool bFinal = false);
    bool CanReturnThroughGateway(class AGirlSaviorCombatEncounter& Encounter, bool bFinal, FText& Error) const;
    void BeginDefeatReturn();
    FName GetAbandonableDoorId() const;
    FName GetPreparationMissionId() const;
    FVector GetCampOrigin() const { return CampOrigin; }
    void ShowCampReturnFeedback(const FText& Message);
    bool FlushPassageMetrics() { return Metrics.Flush(); }
    void BeginNavigationWindowUpdate(class ARecastNavMesh& Mesh);
    bool IsGateOpen(int32 Index) const;
    bool IsGateMoving(int32 Index) const;

private:
    TWeakObjectPtr<class ARecastNavMesh> WindowMesh;
    int32 WindowJobLimit = 0;
    int32 NormalJobLimit = 0;
    uint64 WindowChangeFrame = 0;
    double WindowChangeSeconds = 0.;
    double NextNavigationSample = 0.;
    void PollNavigationWindowUpdate();
    FGirlSaviorPassageTrace TravelTrace;
    FGirlSaviorPassageMetrics Metrics;
    FGirlSaviorPassageAudio PassageAudio;
    TWeakObjectPtr<ULevelStreamingDynamic> RetiringLevel;
    double DelayedReadyAt = 0.;
    int32 CampRetries = 0;
    double NextMountAt = 0.;
    FText PassageFailure;
    void UpdatePassageVisibility(APlayerController& Controller);
    void ClearPassageVisibility();
    TWeakObjectPtr<ULevel> ConcealedCamp;
    TWeakObjectPtr<ULevel> ConcealedDestination;
    void SilenceHiddenSources(AActor& Actor);
    void RestoreVisibleSources();
    bool bMountRequiresRetreat = false;
    TSet<TWeakObjectPtr<AActor>> ConcealedActors;
    TArray<TWeakObjectPtr<class UAudioComponent>> PausedSources;
    TWeakObjectPtr<APlayerController> MaskOwner;
    bool bControlLane = false;
    bool bLateNavigation = false;

public:
    bool HasLiveFailure() const { return bStreamingFailed; }
    int32 GetRequestCount() const { return Requests; }
    int32 GetReturnCount() const { return Returns; }

private:
    struct FGate
    {
        TWeakObjectPtr<AGirlSaviorCombatDoor> Door;
        TWeakObjectPtr<AGirlSaviorPassageArt> Art;
        double OpenAt = -1.;
        void Set(bool bOpen, double Now, double Distance, double Radius);
    };
    bool BindRoute(AGirlSaviorCampPlayerController& Controller);
    void ApplyEntranceState(FName Door, class AGirlSaviorHallArt& Art);
    bool BindCamp(AGirlSaviorCampPlayerController& Controller);
    bool CanDepart(FGirlSaviorDoorProjection& Door) const;
    void RefreshEntrance(const FVector& HeroPosition);
    void SelectPassage(FName MissionId);
    FTransform FitSuspendedGallery(FName MissionId, FVector& OutStartingSocket) const;
    FVector CampOrigin = FVector::ZeroVector;
    FName SelectedDoor = TEXT("ResourceGathering.Weapon");
    TMap<FName, TWeakObjectPtr<AGirlSaviorExpeditionEntrance>> Anchors;
    TMap<FName, TWeakObjectPtr<UBoxComponent>> ClosedPanels;
    TMap<FName, TWeakObjectPtr<class AGirlSaviorHallArt>> Fronts;
    int64 ProjectedGeneration = INDEX_NONE;
    bool bProjectedUncertain = false;
    FGuid ProjectedCampaign;
    void UpdateDestination(GirlSavior::Passage::FSession& Session);
    void ReleaseDestination();
    void UpdateLiveDestination(bool bCold);
    void ActivateArrival(AGirlSaviorCampPlayerController& Controller, AGirlSaviorCharacter& Hero);
    void FailPassage(const TCHAR* Stage, const FText& Reason);
    bool bLiveReady = false;
    bool bLiveActive = false;
    bool bCommitHeld = false;
    bool bUseMock = false;
    bool bRescue = false;
    bool bColdRead = false;
    bool bFixtureReady = false;
    bool bActivationAttempted = false;
    bool bPreparedLaunch = false;
    FString InjectedFault;
    double AssemblyTime = 0.;
    double GateWaitStart = 0.;
    TWeakObjectPtr<class AGirlSaviorCombatEncounter> StagedEncounter;
    TWeakObjectPtr<UBoxComponent> WardExit;
    TSharedPtr<struct FStreamableHandle> Preload;
    void ReleaseCamp(AGirlSaviorCampPlayerController& Controller);
    void PlacePassage(const FTransform& Frame, bool bBoot);
    void RestoreCampFrame();
    void SetCorridorEnabled(bool bEnabled);
    void HideOutsideGateway();
    bool RestoreOutsideGateway(double BudgetSeconds);
    void ClearGatewaySeals();
    bool SealOtherOpenings();
    void AcknowledgeArrival();
    void RollbackExchange();
    void TickExchange(AGirlSaviorCampPlayerController& Controller, AGirlSaviorCharacter& Hero);
    void SetPassageProtection(AGirlSaviorCharacter& Hero);
    bool bExchanging = false;
    bool bGatewayOnly = false;
    bool bDeposited = false;
    bool bTerminalReturn = false;
    bool bFinalGateway = false;
    bool bContinueActive = false;
    double RespawnAt = -1.;
    FVector StartingSocket = FVector(7100.,245.,0.);
    void TickDefeatReturn(AGirlSaviorCampPlayerController& Controller);
    void TickContinue(AGirlSaviorCampPlayerController& Controller, AGirlSaviorCharacter& Hero);
    bool bCorridorDetached = false;
    bool bWaitingForRear = false;
    double ExchangeStarted = 0.;
    double TransferUntil = 0.;
    double NextTransferAttempt = 0.;
    TWeakObjectPtr<AGirlSaviorCombatDoor> RearSeal;
    FText TransferPrompt;
    GirlSavior::Passage::FPath PassagePath;
    TMap<TWeakObjectPtr<AActor>, FTransform> AuthoredTransforms;
    TArray<TWeakObjectPtr<UBoxComponent>> BendCollision;
    TArray<TWeakObjectPtr<AActor>> TunnelActors;
    TArray<TWeakObjectPtr<AGirlSaviorCombatDoor>> Seals;
    struct FHiddenActor
    {
        TWeakObjectPtr<AActor> Actor;
        bool bHidden;
        bool bCollision;
        bool bTick;
    };
    TArray<FHiddenActor> HiddenRoute;
    TArray<TWeakObjectPtr<class UCharacterMovementComponent>> HeldMovements;
    TWeakObjectPtr<UBoxComponent> StartSeal;
    void UpdateLighting(double Distance);

    FGate Gates[4];
    TWeakObjectPtr<AGirlSaviorExpeditionEntrance> Entrance;
    TWeakObjectPtr<const UGirlSaviorCampDefinition> Catalog;
    TWeakObjectPtr<UPointLightComponent> Torch;
    TWeakObjectPtr<class UDirectionalLightComponent> Daylight;
    float CampLux = 0.f;
    float TorchLumens = 0.f;
    FText DoorSummary;
    int64 SummaryGeneration = INDEX_NONE;
    FGuid SummaryCampaign;
    TWeakObjectPtr<ULevelStreamingDynamic> Camp;
    TWeakObjectPtr<ULevelStreamingDynamic> Destination;
    TSoftObjectPtr<UWorld> CampSource;
    GirlSavior::Passage::FTicket Pending;
    GirlSavior::Passage::FCrossing Outward;
    GirlSavior::Passage::FCrossing Inward;
    TOptional<FVector2D> Previous;
    double CampRequestedAt = 0.;
    double DirectionPivotCm = 0.;
    bool bRetryingCamp = false;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    bool bInjectFaults = false;
    bool bRemountFaultUsed = false;
    GirlSavior::Passage::FTicket StaleResponse;
#endif
    bool bCampReady = false;
    bool bMockReady = false;
    bool bStreamingFailed = false;
    bool bReturning = false;
    bool bBound = false;
    double RequestedAt = 0.;
    int32 Requests = 0;
    int32 Returns = 0;
};
