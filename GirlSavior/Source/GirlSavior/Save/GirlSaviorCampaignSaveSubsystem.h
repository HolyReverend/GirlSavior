#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GirlSaviorCampaignSaveSubsystem.generated.h"

class IGirlSaviorCampaignSlotStorage;
class UDataTable;
class UGirlSaviorCampDefinition;
class UGirlSaviorProgressionRules;
class UGirlSaviorVisualNovelCatalog;
enum class EGirlSaviorProgressionUpgrade : uint8;
struct FGirlSaviorCampConstructionPurchaseRequest;
struct FGirlSaviorCampaignProgression;
struct FGirlSaviorProgressionPurchaseRequest;
struct FGirlSaviorCampaignState;
struct FGirlSaviorCampaignStorageState;
struct FGirlSaviorExpeditionCheckpoint;
struct FGirlSaviorExpeditionReceipt;
struct FGirlSaviorExpeditionSettlementRequest;
struct FGirlSaviorGeneratedDepartureGeometry;
struct FGirlSaviorRescueObjectiveReceipt;
struct FGirlSaviorStoryCheckpoint;
struct FGirlSaviorStoryWriteIntent;
struct FGirlSaviorWeaponLoadout;
struct FGirlSaviorVisitIntent;
struct FGirlSaviorVisitTerminalSnapshot;
struct FGirlSaviorDoorProjection;
struct FGirlSaviorVisitReceipt;
struct FGirlSaviorVisitLoadout;
struct FGirlSaviorRuntimeExpeditionContent;
enum class EGirlSaviorVisitEvent : uint8;

struct FGirlSaviorCampaignStorageStateDeleter
{
    void operator()(FGirlSaviorCampaignStorageState* State) const;
};

enum class EGirlSaviorCampaignLoadStatus : uint8
{
    Ready,
    RecoveryRequired,
    Damaged,
    Conflict,
    FutureSchema,
    Unavailable,
    ContentError
};

enum class EGirlSaviorCampaignCommitResult : uint8
{
    Applied,
    AlreadyApplied,
    NoChange,
    Rejected,
    FailedUnchanged,
    Uncertain
};

enum class EGirlSaviorRecoverySource : uint8
{
    Campaign,
    LegacyWeaponProfile
};

struct FGirlSaviorCampaignRecoveryOffer
{
    FGuid OfferId;
    EGirlSaviorRecoverySource Source = EGirlSaviorRecoverySource::Campaign;
    FGuid CampaignId;
    int32 SlotIndex = INDEX_NONE;
    int64 Generation = 0;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorCampaignSaveSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UGirlSaviorCampaignSaveSubsystem();
    virtual ~UGirlSaviorCampaignSaveSubsystem() override;
    virtual void Deinitialize() override;

    EGirlSaviorCampaignLoadStatus EnsureCampaignLoaded(const UDataTable* WeaponTable, FText& OutError);
    EGirlSaviorCampaignLoadStatus EnsureCampaignLoaded(const UDataTable& WeaponTable, FText& OutError);
    // The offer is rechecked against storage before it can be applied.
    bool ConfirmCampaignRecovery(const UDataTable& WeaponTable, const FGirlSaviorCampaignRecoveryOffer& Offer,
        FText& OutError);
    const FGirlSaviorCampaignRecoveryOffer* GetRecoveryOffer() const;
    EGirlSaviorCampaignCommitResult TryStartNewCampaign(const UDataTable& WeaponTable,
        FGuid ExpectedCampaignId, int64 ExpectedGeneration, FText& OutError);

    // The view remains valid until the next successful commit or deinitialization.
    const FGirlSaviorCampaignState* GetCommittedCampaignState() const;
    FGuid GetCampaignId() const;
    bool HasExpeditionTableLevelTwo(FGuid ExpectedCampaignId) const;
    EGirlSaviorCampaignCommitResult TryCommitCampConstructionPurchase(const UGirlSaviorCampDefinition& Camp,
        const FGirlSaviorCampConstructionPurchaseRequest& Request, FText& OutError);
    EGirlSaviorCampaignCommitResult TrySaveStoryCheckpoint(const UGirlSaviorCampDefinition& Camp,
        FGuid CampaignId, const FGirlSaviorStoryCheckpoint& Checkpoint,
        const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, TConstArrayView<FName> ReadLineIds, FText& OutError);
    EGirlSaviorCampaignCommitResult TrySaveStoryCheckpointForDirectResume(const UGirlSaviorCampDefinition& Camp,
        FGuid CampaignId, const FGirlSaviorStoryCheckpoint& Checkpoint,
        const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, TConstArrayView<FName> ReadLineIds, FText& OutError);
    EGirlSaviorCampaignCommitResult TryDiscardStoryCheckpoint(const UDataTable& WeaponTable,
        FGuid CampaignId, const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCompleteStoryScene(const UGirlSaviorCampDefinition& Camp,
        FGuid CampaignId, const FGirlSaviorStoryCheckpoint& TerminalPosition,
        TConstArrayView<FName> ReadLineIds, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCompleteStoryScene(const UGirlSaviorCampDefinition& Camp,
        FGuid CampaignId, const FGirlSaviorStoryCheckpoint& TerminalPosition,
        const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, TConstArrayView<FName> ReadLineIds, FText& OutError);
    EGirlSaviorCampaignCommitResult TryDeferStoryScene(const UGirlSaviorCampDefinition& Camp,
        FGuid CampaignId, const FGirlSaviorStoryCheckpoint& TerminalPosition,
        const FGirlSaviorStoryCheckpoint& ExpectedCheckpoint, FText& OutError);
    bool TryGetBankedExperience(FGuid ExpectedCampaignId, int64& OutExperience) const;
    bool GetCommittedProgression(FGuid ExpectedCampaignId, FGirlSaviorCampaignProgression& OutProgression) const;
    FText GetProgressionPurchaseBlockReason(const UGirlSaviorProgressionRules& Rules,
        EGirlSaviorProgressionUpgrade Upgrade, FName WeaponId) const;
    EGirlSaviorCampaignCommitResult TryCommitProgressionPurchase(const UDataTable& WeaponTable,
        const UGirlSaviorProgressionRules& Rules, const FGirlSaviorProgressionPurchaseRequest& Request, FText& OutError);
    bool UsesIsolatedCampaignStorage() const;
#if WITH_EDITOR || UE_BUILD_DEVELOPMENT
    bool PrepareMaximumLevelFixture(const UGirlSaviorCampDefinition& Camp, bool bRescue, FText& Error);
    bool PrepareRosterFixture(const UGirlSaviorCampDefinition& Camp, FName MissionId, bool bReplay, FText& Error);
#endif
    FGirlSaviorDoorProjection ProjectVisitDoor(const UGirlSaviorCampDefinition& Camp, FName MissionId,
        const FGirlSaviorRuntimeExpeditionContent* SelectedContent = nullptr) const;
    EGirlSaviorCampaignCommitResult TryBeginVisit(const UGirlSaviorCampDefinition& Camp,
        const FGirlSaviorVisitIntent& Intent, const FGirlSaviorExpeditionCheckpoint& Initial,
        const FGirlSaviorRuntimeExpeditionContent& Content, FText& Error);
    EGirlSaviorCampaignCommitResult TrySaveVisitCheckpoint(const UGirlSaviorCampDefinition& Camp,
        const FGirlSaviorVisitIntent& Intent, const FGirlSaviorExpeditionCheckpoint& Point, FText& Error,
        const FGirlSaviorRescueObjectiveReceipt* Rescue = nullptr, bool bCompletesTeaching = false);
    EGirlSaviorCampaignCommitResult TrySuspendVisit(const UGirlSaviorCampDefinition& Camp,
        const FGirlSaviorVisitIntent& Intent, const FGirlSaviorExpeditionCheckpoint& Gateway,
        const TSet<FName>& KnownMaterials, FText& Error);
    bool PreviewVisitResume(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorVisitIntent& Intent,
        const FGirlSaviorVisitLoadout& Loadout, FGirlSaviorExpeditionCheckpoint& OutPoint, FText& Error) const;
    EGirlSaviorCampaignCommitResult TryResumeVisit(const UGirlSaviorCampDefinition& Camp,
        const FGirlSaviorVisitIntent& Intent, const FGirlSaviorRuntimeExpeditionContent& Content,
        const FGirlSaviorVisitLoadout& Loadout, FText& Error);
    EGirlSaviorCampaignCommitResult TryAbandonVisit(const UGirlSaviorCampDefinition& Camp,
        const FGirlSaviorVisitIntent& Intent, FText& Error);
    EGirlSaviorCampaignCommitResult TryAcknowledgeTransfer(const UDataTable& Table,
        const FGirlSaviorVisitIntent& Intent, FText& Error);
    EGirlSaviorCampaignCommitResult TrySettleVisit(const UDataTable& Table, const FGirlSaviorVisitIntent& Intent,
        const FGirlSaviorExpeditionSettlementRequest& Request, const TSet<FName>& KnownMaterials, FText& Error,
        const FGirlSaviorVisitTerminalSnapshot* Live = nullptr);
#if !UE_BUILD_SHIPPING
    bool InitializeFixedTestCampaign(const UDataTable& WeaponTable, FText& OutError);
#endif
    EGirlSaviorCampaignCommitResult TryCommitExpeditionCheckpoint(const UDataTable& WeaponTable,
        FGuid ExpectedCampaignId, int64 ExpectedGeneration, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
        FText& OutError, bool bCompletesExpeditionTeaching = false,
        const FGirlSaviorGeneratedDepartureGeometry* GeneratedDeparture = nullptr);
    EGirlSaviorCampaignCommitResult TryCommitRescueObjective(const UDataTable& WeaponTable, FGuid CampaignId,
        const FGirlSaviorRescueObjectiveReceipt& Expected, FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCommitRescueObjective(const UDataTable& WeaponTable, FGuid ExpectedCampaignId,
        int64 ExpectedGeneration, const FGirlSaviorRescueObjectiveReceipt& Expected,
        const FGirlSaviorExpeditionCheckpoint& CompletedCheckpoint, FGirlSaviorRescueObjectiveReceipt& OutReceipt,
        FText& OutError);
    EGirlSaviorCampaignCommitResult TryResolveRescueObjective(FGuid CampaignId,
        const FGirlSaviorRescueObjectiveReceipt& Expected, FGirlSaviorRescueObjectiveReceipt& OutReceipt, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCommitHeroineRescues(const UDataTable& WeaponTable, FGuid CampaignId,
        TConstArrayView<FName> HeroineIds, FText& OutError);
    bool GetRescuedHeroineIds(FGuid ExpectedCampaignId, TSet<FName>& OutHeroineIds) const;
    bool HasCommittedHeroineRescue(FGuid ExpectedCampaignId, FName HeroineId) const;
    int64 GetGeneration() const;
    bool HasUncertainWrite() const;
    // Recheck disk after losing the local caller. This operation never dispatches a new write.
    bool VerifyPendingWrite(FText& OutError);

    EGirlSaviorCampaignCommitResult TryCommitWeaponLoadout(const UDataTable& WeaponTable, FGuid ExpectedCampaignId,
        const FGirlSaviorWeaponLoadout& Draft, FText& OutError);
    EGirlSaviorCampaignCommitResult TryConfirmPreparation(const UGirlSaviorCampDefinition& Catalog,
        FGuid ExpectedCampaignId, int64 ExpectedGeneration, TConstArrayView<FName> SupportIds,
        FName MissionId, bool bSearchForLioraRing, FText& OutError, FName HuntTargetId = NAME_None);
    EGirlSaviorCampaignCommitResult TryCommitLegacyExtractedWeapon(const UDataTable& WeaponTable, FGuid ExpectedCampaignId,
        FGuid RunId, FName MissionId, FName WeaponId, FText& OutError);
    // Settlement contains the final credits after the expedition has applied its reward and loss rules.
    EGirlSaviorCampaignCommitResult TryCommitLegacyExpeditionCredits(const UDataTable& WeaponTable, FGuid ExpectedCampaignId,
        const FGirlSaviorExpeditionReceipt& Settlement, const TSet<FName>& KnownResourceIds, FText& OutError);
    EGirlSaviorCampaignCommitResult TryCommitExpeditionResult(const UDataTable& WeaponTable, FGuid ExpectedCampaignId,
        const FGirlSaviorExpeditionSettlementRequest& Request, const TSet<FName>& KnownResourceIds, FText& OutError);
    const FGirlSaviorExpeditionReceipt* GetPendingExpeditionResult() const;
    EGirlSaviorCampaignCommitResult TryAcknowledgeExpeditionResult(const UDataTable& WeaponTable,
        FGuid ExpectedCampaignId, FGuid ExpectedRunId, FText& OutError);

#if !UE_BUILD_SHIPPING
    bool RequestResetOnSessionEnd(FText& OutError);
#endif

#if WITH_DEV_AUTOMATION_TESTS
    bool SetRescuedHeroineIdsForTests(FGuid ExpectedCampaignId, TSet<FName> HeroineIds);
    void SetStorageForTests(TUniquePtr<IGirlSaviorCampaignSlotStorage> InStorage, const FGuid& Namespace,
        bool bPlaytest = false);
#endif
#if WITH_DEV_AUTOMATION_TESTS || UE_BUILD_DEVELOPMENT
    bool SetBankWriteFailureForTests(FGuid ExpectedCampaignId, bool bFail);
    void LoseNextVisitReadbackForTest();
#endif

private:
    EGirlSaviorCampaignCommitResult CommitVisitTransition(const UGirlSaviorCampDefinition& Camp,
        const FGirlSaviorVisitIntent& Intent, EGirlSaviorVisitEvent Event, FText& Error,
        const FGirlSaviorExpeditionCheckpoint* Point = nullptr, const FGirlSaviorRuntimeExpeditionContent* Content = nullptr,
        const FGirlSaviorVisitLoadout* Loadout = nullptr, const TSet<FName>* Materials = nullptr);
    EGirlSaviorCampaignCommitResult CommitTerminalResult(const UDataTable& Table, FGuid ExpectedCampaignId,
        const FGirlSaviorExpeditionSettlementRequest& Request, const TSet<FName>& KnownMaterials, FText& Error,
        const FGirlSaviorVisitIntent* Visit, const FGirlSaviorVisitTerminalSnapshot* Live = nullptr);
    EGirlSaviorCampaignCommitResult CommitStoryWrite(const UDataTable* WeaponTable,
        const UGirlSaviorVisualNovelCatalog* Catalog, FGuid CampaignId, FGirlSaviorStoryWriteIntent Intent, FText& OutError);
    EGirlSaviorCampaignCommitResult CommitExpeditionCheckpoint(const UDataTable& WeaponTable,
        FGuid ExpectedCampaignId, int64 ExpectedGeneration, const FGirlSaviorExpeditionCheckpoint& Checkpoint,
        const FGirlSaviorRescueObjectiveReceipt* RescueReceipt, FText& OutError, bool bCompletesExpeditionTeaching = false,
        const FGirlSaviorGeneratedDepartureGeometry* GeneratedDeparture = nullptr, const FGirlSaviorVisitIntent* Visit = nullptr);

#if WITH_DEV_AUTOMATION_TESTS
    FGuid SupportFixtureCampaignId;
    TSet<FName> SupportFixtureHeroineIds;
#endif
    TUniquePtr<FGirlSaviorCampaignStorageState, FGirlSaviorCampaignStorageStateDeleter> StorageState;
};
