#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/HUD.h"
#include "TimerManager.h"
#include "GirlSaviorCombatHUD.generated.h"

class AGirlSaviorCombatEncounter;
class AGirlSaviorCharacter;
class AGirlSaviorPlayerController;
class UGirlSaviorCombatOutcomeWidget;
class UGirlSaviorCampPauseMenuWidget;
class UGirlSaviorCombatVitalsWidget;
class UGirlSaviorDamageReceiverComponent;
class UGirlSaviorExpeditionActiveUpgradesWidget;
class UGirlSaviorExpeditionBagWidget;
class UGirlSaviorExpeditionLootComponent;
class UGirlSaviorExpeditionUpgradeChoiceWidget;
class UGirlSaviorFireComponent;
class UGirlSaviorLootFeedWidget;
enum class EGirlSaviorRunState : uint8;
struct FGirlSaviorDamageResult;
struct FGirlSaviorLootCommit;
struct FGirlSaviorExperienceAward;

UCLASS()
class GIRLSAVIOR_API AGirlSaviorCombatHUD : public AHUD
{
    GENERATED_BODY()

public:
    AGirlSaviorCombatHUD();
    void ConfigurePresentation(AGirlSaviorCombatEncounter& InEncounter,
        TSubclassOf<UGirlSaviorCombatVitalsWidget> InVitalsClass,
        TSubclassOf<UGirlSaviorCombatOutcomeWidget> InOutcomeClass,
        TSubclassOf<UGirlSaviorExpeditionUpgradeChoiceWidget> InUpgradeChoiceClass = nullptr,
        TSubclassOf<UGirlSaviorExpeditionActiveUpgradesWidget> InActiveUpgradesClass = nullptr);
    void ReleasePresentation();
    bool ShowCheckpointPause(const FText& CommittedMarker, const FText& Error = FText::GetEmpty(), bool bCanRetry = false);
    void HideCheckpointPause();
    bool ShowExpeditionUpgradeChoice(AGirlSaviorCombatEncounter& InEncounter);
    bool ShowExpeditionActiveUpgrades(AGirlSaviorCombatEncounter& InEncounter);
    void HideExpeditionUpgradeModal();
    void FocusExpeditionUpgradeModal();
    void RefreshExpeditionUpgradeStrip();

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    UGirlSaviorExpeditionUpgradeChoiceWidget* GetExpeditionUpgradeChoiceWidget() const { return UpgradeChoiceWidget; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    UGirlSaviorExpeditionActiveUpgradesWidget* GetExpeditionActiveUpgradesWidget() const { return ActiveUpgradesWidget; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    UGirlSaviorExpeditionBagWidget* GetExpeditionBagWidget() const;

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    UGirlSaviorCombatVitalsWidget* GetVitalsWidget() const { return VitalsWidget; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    UGirlSaviorCombatOutcomeWidget* GetOutcomeWidget() const { return OutcomeWidget; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

private:
    enum class EDashReadout : uint8 { Unset, Unavailable, SlipperyFloor, Ready, Protected, Dashing, Cooldown };

    void RefreshCheckpointPause();
    void HandleCheckpointPrimary();
    void HandleCheckpointExit();
    void HandleCheckpointBack();
    enum class ECheckpointExit { Camp, MainMenu, QuitGame };
    void ConfirmCheckpointExit(ECheckpointExit Destination);

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCampPauseMenuWidget> CheckpointPauseWidget;

    UPROPERTY()
    TSubclassOf<UGirlSaviorCampPauseMenuWidget> CheckpointPauseClass;

    FText CheckpointMarkerText;
    FText CheckpointError;
    bool bCheckpointRetry = false;
    TOptional<ECheckpointExit> PendingCheckpointExit;

    void RebuildPresentation();
    bool IsPresentationAttached() const;
    void ReleaseOutcomeFocus();
    void RemovePresentation();
    void UnbindEncounter();
    void FocusGameplayViewport();
    void BindHero(AGirlSaviorCharacter* Hero);
    void CacheDashDeadline();
    void RefreshDash();
    void RefreshWeaponView();
    void RefreshExpeditionLootBinding();
    void UnbindExpeditionLoot();
    void HandleRunLootStateReplaced();
    void RefreshExpeditionBagView();
    void RefreshExpeditionBagInput();
    void RefreshExpeditionBagLayout();
    void HandleLootCommitted(const FGirlSaviorLootCommit& Commit);
    UGirlSaviorLootFeedWidget* GetLootFeedWidget() const;
    void ResetExperienceProjection();
    void HandleExperienceAwarded(const FGirlSaviorExperienceAward& Award);
    void ResetLootFeed();
    void ScheduleLootFeedExpiry();
    void ExpireLootFeedRows();
    void HandleWeaponChanged(int32 ActiveIndex);
    void RefreshOutcome();
    void RefreshExpeditionReadout();
    void RefreshSupportReadouts();
    void HandleTravelRequestFailed(UWorld& OriginWorld, const FText& Error);
    void FocusOutcome();
    void RefreshVitalsFromReceiver();
    void HandleRunStateChanged(EGirlSaviorRunState State);
    void HandleRetry();

    UFUNCTION()
    void HandleMovementModeChanged(ACharacter* Character, EMovementMode PreviousMode, uint8 PreviousCustomMode);

    UFUNCTION()
    void HandleDamageResolved(const FGirlSaviorDamageResult& Result);

    UPROPERTY(Transient)
    TSubclassOf<UGirlSaviorCombatVitalsWidget> VitalsClass;

    UPROPERTY(Transient)
    TSubclassOf<UGirlSaviorCombatOutcomeWidget> OutcomeClass;

    UPROPERTY(Transient)
    TSubclassOf<UGirlSaviorExpeditionUpgradeChoiceWidget> UpgradeChoiceClass;

    UPROPERTY(Transient)
    TSubclassOf<UGirlSaviorExpeditionActiveUpgradesWidget> ActiveUpgradesClass;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCombatVitalsWidget> VitalsWidget;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorCombatOutcomeWidget> OutcomeWidget;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorExpeditionUpgradeChoiceWidget> UpgradeChoiceWidget;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorExpeditionActiveUpgradesWidget> ActiveUpgradesWidget;

    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    TWeakObjectPtr<AGirlSaviorCharacter> BoundHero;
    TWeakObjectPtr<UGirlSaviorDamageReceiverComponent> Receiver;
    TWeakObjectPtr<UGirlSaviorFireComponent> FireComponent;
    TWeakObjectPtr<UGirlSaviorExpeditionLootComponent> BoundLoot;
    TWeakObjectPtr<AGirlSaviorPlayerController> BagController;
    FTimerHandle LootFeedExpiry;
    double NextPresentationRetrySeconds = 0.0;
    bool bOwnsOutcomeFocus = false;
    double DashReadyTime = 0.0;
    double NextSupportRefreshAt = 0.0;
    EDashReadout DashReadout = EDashReadout::Unset;
    int32 DashCooldownTenths = 0;
};
