#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "Expeditions/GirlSaviorExpeditionLaunch.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Expeditions/Passages/GirlSaviorPassageSession.h"
#include "GirlSaviorExpeditionSessionSubsystem.generated.h"

namespace GirlSavior::ExpeditionAssembly { struct FTablePlanningPoll; }
class UGirlSaviorHeroineDefinition;
class UGirlSaviorCampDefinition;
class UDataTable;
class UGirlSaviorWeaponProfileSubsystem;
class UGirlSaviorCampaignSaveSubsystem;
class AGirlSaviorExpeditionRoute;
enum class EGirlSaviorCampaignCommitResult : uint8;
struct FGirlSaviorExpeditionSettlementRequest;
struct FGirlSaviorExpeditionReceipt;
struct FGirlSaviorRescueObjectiveReceipt;
struct FGirlSaviorVisitLoadout;

DECLARE_MULTICAST_DELEGATE_TwoParams(FGirlSaviorTravelRequestFailed, UWorld&, const FText&);

enum class EGirlSaviorExpeditionClaim : uint8
{
    Standalone,
    Claimed,
    Rejected,
    Duplicate
};

enum class EGirlSaviorGeneratedLaunchFault : uint8
{
    None,
    FailReadiness,
    TimeoutReadiness,
    ImpossibleGeometry,
    MissingGateRegistration
};

struct FGirlSaviorExpeditionSelection
{
    FGirlSaviorExpeditionSpec Mission;
    const UGirlSaviorProgressionRules* ProgressionRules = nullptr;
    const UGirlSaviorHeroineDefinition* SupportHeroines[2] = {};
    FSoftObjectPath MissionDefinition;
    FName PersonalRequestId;
};

// Owns the local session handoff and remembers only the most recently committed pair.
UCLASS()
class GIRLSAVIOR_API UGirlSaviorExpeditionSessionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    GirlSavior::Passage::FSession& PassageSession() { return Passage; }
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    bool RequestLaunch(UWorld& World, const UGirlSaviorCampDefinition& Camp,
        TFunctionRef<bool(FGirlSaviorExpeditionSelection&, FText&)> ResolveSelection, FText& OutError,
        TOptional<FGuid> ExpectedCampaignId = {});
    bool PreparePassageLaunch(UWorld& World, const UGirlSaviorCampDefinition& Camp,
        const GirlSavior::Passage::FTicket& Ticket, FText& OutError);
    const FGirlSaviorExpeditionLaunch* GetPassageLaunch(const UWorld& World) const;
    void CancelPassageLaunch(UWorld& World);
    EGirlSaviorCampaignCommitResult TryDepositPassage(UWorld& World,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, FText& OutError);
    void FinishDepositedPassage(UWorld& World);
    EGirlSaviorCampaignCommitResult TryCommitPassageResume(UWorld& World, FText& OutError);
    bool IsPassagePlanning() const { return PassagePlanning.IsValid(); }
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    bool PreparePassageColdRead(UWorld& World, const UGirlSaviorCampDefinition& Camp, FText& OutError);
#endif
    bool RequestResume(UWorld& World, const UGirlSaviorCampDefinition& Camp, FGuid CampaignId, FGuid RunId,
        int64 Generation, FText& OutError);
    bool TrackMainMenuTravel(UWorld& Origin, FSimpleDelegate OnFailure);
    void RecordResumeFailure(const FText& Reason) { ResumeFailure = Reason; }
    FText TakeResumeFailure() { FText Reason = ResumeFailure; ResumeFailure = FText::GetEmpty(); return Reason; }
    EGirlSaviorExpeditionClaim ClaimLaunch(UWorld& World, const FString& Options,
        FGirlSaviorExpeditionLaunch& OutLaunch, FText& OutError);
    bool CommitLaunch(UWorld& World, FGuid RunId, FText& OutError);
    bool IsGeneratedLayoutPending(const UWorld& World, FGuid RunId) const;
    bool AcknowledgeGeneratedLayout(const UWorld& World, FGuid RunId, const AGirlSaviorExpeditionRoute* Route = nullptr,
        FText* OutError = nullptr);
    const FGirlSaviorExpeditionLaunch* GetAdmittedLaunch(const UWorld& World, FGuid RunId) const;
    bool ShouldHoldGeneratedInput(const UWorld& World) const;
    bool ShouldHoldExpeditionInput(const UWorld& World) const;
    bool IsExpeditionActive(const UWorld& World, FGuid RunId) const;
    bool EnterRecovery(UWorld& World, FGuid RunId, const FText& Error);
    EGirlSaviorCampaignCommitResult TryCommitCheckpoint(UWorld& World,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, FText& OutError);
    const FGirlSaviorExpeditionCheckpoint* GetVerifiedCheckpoint(const UWorld& World) const;
    const FGirlSaviorRescueObjectiveReceipt* GetVerifiedRescueReceipt(const UWorld& World, FGuid RunId) const;
    EGirlSaviorCampaignCommitResult TryCommitHeroineRescue(UWorld& World, FGuid RunId, FName HeroineId,
        FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCommitHeroineRescue(UWorld& World, FGuid RunId, FName HeroineId,
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError);
    EGirlSaviorCampaignCommitResult TryResolveRescueForSettlement(UWorld& World, FGuid RunId,
        FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCommitExpeditionResult(UWorld& World,
        const FGirlSaviorExpeditionSettlementRequest& Request, FText& OutError,
        const FGirlSaviorVisitTerminalSnapshot* Live = nullptr);
    void FinishTerminalPassage(UWorld& World);
    bool IsContinuingVisit() const { return bContinuingVisit; }
    bool ClaimContinuingVisit(UWorld& World, FText& Error);
    const FGirlSaviorExpeditionReceipt* GetVerifiedExpeditionReceipt(const UWorld& World, FGuid RunId) const;
    bool CanReturn(const UWorld& World) const;
    bool RequestReturn(UWorld& World, FText& OutError);
    bool RequestLeaveToCamp(UWorld& World, FText& OutError);
    bool VerifyCheckpointBeforeLeaving(const UWorld& World, FText& OutError);
    void NotifyCampReady(UWorld& World);
    UGirlSaviorCampaignSaveSubsystem* GetFixedTestResultCampaign(const UWorld& World) const;
    void ReleaseAcknowledgedFixedTestResult(const UWorld& World);

    TConstArrayView<FName> GetLastConfirmedAbilityIds() const { return LastConfirmedAbilityIds; }
    TConstArrayView<FName> GetLastConfirmedAbilityIds(FGuid CampaignId) const
    {
        return CampaignId == LastSupportCampaignId ? TConstArrayView<FName>(LastConfirmedAbilityIds) : TConstArrayView<FName>();
    }
    FGuid GetActiveRunId(const UWorld& World) const;
    bool IsLaunchPendingFrom(const UWorld& World) const;
    bool IsReturnPendingFrom(const UWorld& World) const;

    FGirlSaviorTravelRequestFailed OnTravelRequestFailed;

#if WITH_EDITOR
    // Replace only the next dispatch in this instance to exercise failures without editing map packages.
    using FDispatchForTest = TFunction<bool(UWorld&, const TSoftObjectPtr<UWorld>&, const FString&)>;
    void SetNextDispatchForTest(FDispatchForTest Dispatch) { NextDispatchForTest = MoveTemp(Dispatch); }
    void SetWeaponProfileForTest(UGirlSaviorWeaponProfileSubsystem* Profile);
    void InjectSurvivingOriginTravelFailureForTest(UWorld& World);
#endif
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    void SetNextHuntRunIdForTest(FGuid RunId) { NextHuntRunIdForTest = RunId; }
#endif

private:
    GirlSavior::Passage::FSession Passage;
    TSharedPtr<GirlSavior::ExpeditionAssembly::FTablePlanningPoll> PassagePlanning;
    int32 PassageSeed = 0;
    TWeakObjectPtr<UWorld> MenuTravelOrigin;
    FSimpleDelegate MenuTravelFailed;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    friend class FGirlSaviorExpeditionSessionTest;
    friend class FGirlSaviorWeaponSearchSessionTest;
#endif
    enum class EPhase : uint8
    {
        Idle,
        LaunchPending,
        InExpedition,
        Recovery,
        ReturnPending
    };

    bool PrepareLaunchFromCamp(UWorld& World, const UGirlSaviorCampDefinition& Camp,
        TFunctionRef<bool(FGirlSaviorExpeditionSelection&, FText&)> ResolveSelection, FText& OutError,
        TOptional<FGuid> ExpectedCampaignId, const GirlSavior::Passage::FTicket* Ticket);
    bool PrepareCheckpointLaunch(UWorld& World, const UGirlSaviorCampDefinition& Camp,
        FGuid CampaignId, FGuid RunId, int64 Generation, FText& OutError, bool bPassageColdRead, const GirlSavior::Passage::FTicket* ResumeTicket = nullptr);
    bool HasVerifiedPassageAdmission() const;
    EGirlSaviorCampaignCommitResult TryCommitPassageCheckpoint(
        const FGirlSaviorExpeditionCheckpoint& Checkpoint, bool bCompletesTeaching, FText& OutError);

    UPROPERTY(Transient)
    TObjectPtr<const UGirlSaviorCampDefinition> PassageCamp;
    TOptional<GirlSavior::Passage::FTicket> PassageTicket;
    FString PassageInitialDigest;
    TSharedPtr<FGirlSaviorVisitLoadout> PassageResumeLoadout;
    FGuid PassageDepositOperationId;
    FString PassageDepositDigest;
    bool bPassageColdWitness = false;
    FText ResumeFailure;
    bool bContinuingVisit = false;
    FGuid TerminalOperation;

    bool OwnsWorld(const UWorld& World) const;
    bool ValidateLaunchCampaignAccess(FText& OutError, int64* OutVerifiedGeneration = nullptr) const;
    bool ValidateCheckpointForLaunch(const UWorld& World, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
        FText& OutError) const;
    bool TryDescribeActiveRescue(const UWorld& World, FGuid RunId, FGirlSaviorRescueObjectiveReceipt& OutExpected) const;
    UGirlSaviorWeaponProfileSubsystem* GetWeaponProfile() const;
    UGirlSaviorCampaignSaveSubsystem* GetRunCampaignSave() const;
    bool Dispatch(UWorld& World, const TSoftObjectPtr<UWorld>& Map, const FString& Options);
    bool DispatchLaunch(UWorld& World, FText& OutError);
    bool DispatchReturn(UWorld& World, FText& OutError);
    void ClearRun();
    void RestorePhaseAfterFailedReturn();
    void HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error);
    void ResolveTravelFailure(TWeakObjectPtr<UWorld> FailedOriginWorld, FGuid FailedRunId, EPhase FailedPhase);
    void HandlePostLoadMap(UWorld* World);
    void AwaitLoadedWorldAcknowledgement(UWorld& World);
    void CancelLoadedWorldAcknowledgement();
    void ExpireLoadedWorldAcknowledgement(TWeakObjectPtr<UWorld> ExpectedWorld, FGuid ExpectedRunId, EPhase ExpectedPhase);

    UPROPERTY(Transient)
    FGirlSaviorExpeditionLaunch Launch;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCampaignSaveSubsystem> FixedTestCampaign;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCampaignSaveSubsystem> FixedTestResultCampaign;

    TWeakObjectPtr<UWorld> FixedTestResultWorld;

    TSharedPtr<const FGirlSaviorExpeditionCheckpoint> ResumeSourceCheckpoint;
    FGuid LaunchCampaignId;
    int64 ExpeditionGeneration = 0;

    UPROPERTY(Transient)
    TArray<FName> LastConfirmedAbilityIds;
    FGuid LastSupportCampaignId;

    EPhase Phase = EPhase::Idle;
    EPhase PhaseBeforeReturn = EPhase::Idle;
    TWeakObjectPtr<UWorld> OriginWorld;
    TWeakObjectPtr<UWorld> ExpeditionWorld;
    FTSTicker::FDelegateHandle TravelFailureTicker;
    FTSTicker::FDelegateHandle AcknowledgementTicker;
    TWeakObjectPtr<UWorld> AwaitingAcknowledgementWorld;
    double AcknowledgementDeadlineSeconds = 0.0;
    bool bReturningFromMissingReceiver = false;
    bool bTravelFailed = false;
    bool bTerminalWriteBlocksReturn = false;
    bool bGeneratedLayoutReady = false;

#if WITH_EDITOR
    FDispatchForTest NextDispatchForTest;
    TWeakObjectPtr<UGirlSaviorWeaponProfileSubsystem> WeaponProfileForTest;
#endif
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    FGuid NextHuntRunIdForTest;
#endif
};
