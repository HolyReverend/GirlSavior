#pragma once

#include "Camp/GirlSaviorCampConstruction.h"
#include "Camp/GirlSaviorCampPreparation.h"
#include "Camp/GirlSaviorCampUpgradeStation.h"
#include "Progression/GirlSaviorProgressionRules.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Save/GirlSaviorCampaignVisits.h"
#include "Story/GirlSaviorStorySave.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "GirlSaviorCampPlayerController.generated.h"

class AGirlSaviorCampInteractable;
class AGirlSaviorExpeditionTable;
class UGirlSaviorCampHeroineInfoWidget;
class UGirlSaviorCampPauseMenuWidget;
class UGirlSaviorUserSettingsWidget;
class UGirlSaviorExpeditionResultsWidget;
class UGirlSaviorCampPreparationWidget;
class UGirlSaviorCampPromptWidget;
class UGirlSaviorCampDefinition;
class UGirlSaviorHeroineDefinition;
class UGirlSaviorExpeditionSessionSubsystem;
class UUserWidget;
class UGirlSaviorWeaponLoadoutWidget;
class UGirlSaviorWeaponProfileSubsystem;
class UGirlSaviorVisualNovelSession;
enum class EGirlSaviorVisualNovelAction : uint8;
struct FGirlSaviorExpeditionSpec;
struct FGirlSaviorCampUpgradeView;

enum class EGirlSaviorCampPage : uint8
{
    Walking,
    Missions,
    Buildings,
    ContinueExpedition,
    Preparation,
    Heroine,
    Weapons,
    CampaignRecovery,
    CampEntryRecovery,
    CampEntryStatus,
    Results,
    ResultsPause,
    AbandonConfirmation,
    Progression,
    VisualNovel
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorCampPlayerController : public AGirlSaviorPlayerController
{
    GENERATED_BODY()

public:
    bool IsSeamlessWorld() const;
    void EnterLiveExpedition();
    void LeaveLiveExpedition(bool bReturnThroughPassage = true);
    void ShowPendingCampReceipt();
    void RecoverPassageToMenu();
    bool bLiveExpedition = false;
    bool RegisterMountedCamp(ULevel& Level);
    void UnregisterMountedCamp();
    void SetPassageWalking(bool bOutsideCamp, bool bAllowDash);
    void ShowPassagePrompt(const FText& Message);
    FText GetCampPreparationKeyText() const;
    FText GetCampAbandonKeyText() const;
    void OpenExpeditionTable(const UGirlSaviorCampDefinition& Catalog);
    bool TrySelectExpeditionRegion(FName RegionId);
    FName GetSelectedExpeditionRegionId() const { return SelectedRegionId; }
    bool TrySelectExpeditionMission(FName MissionId, FText& OutError);
    void OpenHeroineInfo(const UGirlSaviorHeroineDefinition& Heroine);
    void OpenPreparationPage();
    void OpenBuildingsPage();
    void OpenMissionsPage();
    void SelectCampBuilding(EGirlSaviorCampBuilding Building);
    void ConfirmCampConstructionPurchase();
    void FollowConstructionNextAction();
    void ToggleAbility(FName AbilityId);
    void AssignSupportSlot(int32 SlotIndex, FName AbilityId);
    void RefreshSupportPresentation() { RefreshPreparation(); }
    void RefreshRescuedHeroineProgress();
    TSet<FName> GetRescuedHeroineIds() const;
    void RequestBack();
    void RequestLaunch();
    void ToggleRingSearch();
    void CycleHuntTarget();
    void RequestResume();
    void OpenWeaponLoadout();
    void SelectWeaponCard(FName WeaponId);
    void PlaceSelectedWeapon(int32 SlotIndex);
    void RemoveWeapon(int32 SlotIndex);
    void ConfirmWeapons();
    void OpenProgressionStation(EGirlSaviorCampProgressionStation Station);
    void ConfirmProgressionPurchase();
    void SelectCampfireUpgrade(EGirlSaviorProgressionUpgrade Upgrade);
    void RequestCampfireStory();
    void RequestLioraAdditionalTopic();
    void RequestLioraTopic(bool bOrdinary);
    void RequestStoryRecovery(bool bRestart);
    void ConfirmCampaignRecovery();

    EGirlSaviorCampPage GetCurrentPage() const { return Page; }
    const FGirlSaviorCampPreparation& GetDraft() const { return Draft; }
    const AGirlSaviorCampInteractable* GetDisplayedTarget() const { return DisplayedTarget.Get(); }
    const UUserWidget* GetModalWidget() const { return ModalWidget; }
    const FGirlSaviorWeaponLoadout& GetWeaponDraft() const { return WeaponDraft; }
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;

protected:
    virtual void SetupInputComponent() override;
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual bool IsDashAllowed() const override { return bPassageDash && Page == EGirlSaviorCampPage::Walking; }

    bool bPassageDash = false;
    bool bInPassage = false;
    FText PassagePrompt;
    TWeakObjectPtr<ULevel> MountedCamp;
    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> CampContext;

    UPROPERTY(EditDefaultsOnly, Category="Camp|Input")
    TObjectPtr<UInputAction> InteractAction;

    UPROPERTY(EditDefaultsOnly, Category="Camp|UI")
    TSubclassOf<UGirlSaviorCampPromptWidget> PromptWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category="Camp|UI")
    TSubclassOf<UGirlSaviorCampPreparationWidget> PreparationWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category="Camp|UI")
    TSubclassOf<UGirlSaviorWeaponLoadoutWidget> WeaponLoadoutWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category="Camp|UI")
    TSubclassOf<UGirlSaviorCampHeroineInfoWidget> HeroineInfoWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category="Camp|UI")
    TSubclassOf<UGirlSaviorExpeditionResultsWidget> ExpeditionResultsWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category="Camp|UI")
    TSubclassOf<UGirlSaviorCampPauseMenuWidget> CampPauseMenuWidgetClass;

private:
    TArray<FKey> GetCampPreparationKeys() const;
    static FKey GetCampAbandonKey(const TArray<FKey>& PreparationKeys);
    bool ValidateInteractionIds();
    AGirlSaviorCampInteractable* PickInteractionTarget() const;
    void PollInteraction();
    void SetDisplayedTarget(AGirlSaviorCampInteractable* Target);
    void OnInteractPressed();
    bool PresentModal(UUserWidget* Widget, EGirlSaviorCampPage NewPage, int32 ZOrder = 10);
    void RefreshPreparation(const FText& Status = FText::GetEmpty());
    bool TryLoadWeaponProfile();
    void RefreshCampHeroines();
    void RestoreSupportDraft(const UGirlSaviorCampDefinition& Catalog);
    void SelectInitialExpedition(const UGirlSaviorCampDefinition& Catalog, const UGirlSaviorWeaponProfileSubsystem& Profile,
        bool bPreferUnfinishedMission = true);
    bool ResolvePreparableExpedition(FGirlSaviorExpeditionSpec& OutSpec, FText& OutError) const;
    void HandleLaunchFailure(UWorld& OriginWorld, const FText& Error);
    void RefreshWeaponLoadout(const FText& Status = FText::GetEmpty());
    void CloseWeaponLoadout();
    bool PresentCampaignRecovery(const UGirlSaviorCampDefinition& Catalog, EGirlSaviorCampPage RecoveryPage, const FText& Status);
    void CloseCampaignRecovery(const FText& Status = FText::GetEmpty());
    void ReturnToTable(const FText& Status);
    UGirlSaviorWeaponProfileSubsystem* GetWeaponProfile() const;
    void CloseModal();
    void ResumeCampWalking();
    void ResolveCampArrival();
    bool TryResumeStoryOnCampArrival();
    bool PresentSharedStorySettings();
    void CloseSharedStorySettings();
    void LeavePausedCamp(bool bQuitGame);
    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorUserSettingsWidget> StorySettingsWidget;
    void PresentCampEntryStatus(const FText& Status);
    bool PresentExpeditionResult(const FGirlSaviorExpeditionReceipt& Receipt, const UGirlSaviorCampDefinition& Catalog,
        FGuid CampaignId);
    void AcknowledgeExpeditionResult();
    static FText DescribeSuspendedObjective(const FGirlSaviorExpeditionCheckpoint& Checkpoint);
    bool OpenAbandonConfirmation();
    void ConfirmAbandon();
    void CancelAbandon();
    TOptional<FGirlSaviorVisitIntent> AbandonIntent;
    void OpenResultsPause();
    void CloseResultsPause();
    void QuitFromCampModal();
    void DeferModalFocus();
    void FocusCurrentCampModal();
    void ReleaseResultsPause();
    void ResetResultModals();
    const UGirlSaviorCampDefinition* ResolveAuthoredCampCatalog() const;
    UGirlSaviorCampaignSaveSubsystem* GetCampaignSave() const;
    void RefreshProgressionStation(const FText& Status = FText::GetEmpty());
    void RefreshCampfireStoryOffer(FGirlSaviorCampUpgradeView& View) const;
    void RefreshMeetingStoryOffer(FGirlSaviorCampUpgradeView& View, FName Meeting) const;
    void OpenCampStory(FName SceneId, bool bResume, bool bRestartFromRecovery = false);
    FName CurrentStoryMeeting() const;
    void RefreshStorySource();
    void RefreshLioraTopics();
    FText GetMeetingPrompt(FName Meeting, const FText& DefaultPrompt) const;
    FName ProfileHeroineId;
    FGuid PromptCampaignId;
    int64 PromptCampaignGeneration = INDEX_NONE;
    bool TryClearStoryRecoveryPoint();
    void HandleStoryAction(EGirlSaviorVisualNovelAction Action, FName Argument);
    void CommitStoryAction(EGirlSaviorVisualNovelAction Action);
    void TickStoryReader();
    void RefreshStoryReader();
    void ResetStoryVisit();
    EGirlSaviorCampProgressionStation CurrentStation = EGirlSaviorCampProgressionStation::Campfire;
    EGirlSaviorProgressionUpgrade CampfireUpgrade = EGirlSaviorProgressionUpgrade::MaximumHealth;
    TOptional<FGirlSaviorProgressionPurchaseRequest> PresentedPurchase;
    TOptional<FGirlSaviorProgressionPurchaseRequest> PendingPurchase;
    bool bPurchasing = false;
    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorVisualNovelSession> StoryVisit;
    FGirlSaviorStoryCheckpoint StoryExpectedCheckpoint;
    FGuid StoryCampaignId;
    FTimerHandle StoryReaderTimer;
    double LastStoryReaderTickSeconds = 0.0;
    bool bStoryExitQueued = false;
    bool bStoryWriteInProgress = false;
    TOptional<EGirlSaviorVisualNovelAction> PendingStoryAction;
    TOptional<FGirlSaviorStoryCheckpoint> StoryRecoveryPoint;
    TOptional<bool> StoryRecoveryRestart;
    FText StoryOfferStatus;
    void RefreshCampConstructionPresentation();
    void RefreshBuildings(const FText& Status = FText::GetEmpty());
    EGirlSaviorCampBuilding SelectedBuilding = EGirlSaviorCampBuilding::ExpeditionTable;
    EGirlSaviorCampConstructionNextAction ConstructionNextAction = EGirlSaviorCampConstructionNextAction::None;
    FGuid TableVisitCampaignId;
    TOptional<FGirlSaviorCampConstructionPurchaseRequest> PresentedConstruction;
    TOptional<FGirlSaviorCampConstructionPurchaseRequest> PendingConstruction;
    bool bConfirmingConstruction = false;
    void ResetPanel();
    void ResetCamp();
    UGirlSaviorExpeditionSessionSubsystem* GetExpeditionSession() const;
    bool IsLaunchInProgress() const;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCampPromptWidget> PromptWidget;

    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> ModalWidget;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCampPreparationWidget> TableWidget;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCampDefinition> LegacyProbeCatalog;

    TWeakObjectPtr<AGirlSaviorCampInteractable> DisplayedTarget;
    TWeakObjectPtr<AGirlSaviorExpeditionTable> ExpeditionTable;
    TWeakObjectPtr<const UGirlSaviorCampDefinition> ActiveCatalog;
    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorExpeditionResultsWidget> ResultsWidget;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCampPauseMenuWidget> SecondaryModal;

    FGuid PresentedCheckpointCampaignId;
    FGuid PresentedCheckpointRunId;
    int64 PresentedCheckpointGeneration = 0;
    FText PresentedCheckpointLabel;
    FGuid ResultCampaignId;
    FGuid ResultRunId;
    bool bAcknowledgementInProgress = false;
    bool bOwnsResultsPause = false;
    FTimerHandle CampArrivalTimer;
    FTimerHandle ModalFocusTimer;
    FTimerHandle InteractionPoll;
    EGirlSaviorCampPage Page = EGirlSaviorCampPage::Walking;
    FGirlSaviorCampPreparation Draft;
    FName SelectedRegionId;
    FName InspectedMissionId;
    EGirlSaviorCampPage TableReturnPage = EGirlSaviorCampPage::Missions;
    TOptional<FGirlSaviorCampaignRecoveryOffer> PresentedRecoveryOffer;
    // An uncertain write must be retried with the same slots, even after leaving the table.
    TOptional<FGirlSaviorWeaponLoadout> PendingWeaponLoadout;
    FText PendingWeaponWriteStatus;
    FText WeaponProfileLoadStatus;
    bool bWeaponProfileLoaded = false;
    FGirlSaviorWeaponLoadout WeaponDraft;
    FName SelectedWeapon;
};
