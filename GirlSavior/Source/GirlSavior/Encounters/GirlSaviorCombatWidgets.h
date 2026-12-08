#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/GirlSaviorFireComponent.h"
#include "GirlSaviorCombatWidgets.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UGirlSaviorExpeditionExperienceWidget;
class UGirlSaviorExpeditionBagWidget;
class UGirlSaviorExpeditionUpgradeRun;
class UGirlSaviorLootFeedWidget;
class UHorizontalBox;
class UImage;
class UProgressBar;
class USizeBox;
struct FGirlSaviorExpeditionInteractionView;
class UTextBlock;
class UVerticalBox;
struct FGirlSaviorSupportAbilityState;

UCLASS()
class UGirlSaviorSupportCooldownRing : public UWidget
{
    GENERATED_BODY()

public:
    void SetRemainingFraction(float InFraction);
    float GetRemainingFraction() const { return RemainingFraction; }

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    float RemainingFraction = 0.f;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorCombatVitalsWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    UGirlSaviorExpeditionExperienceWidget* GetExperienceWidget() const { return ExperienceWidget; }

    void SetVitals(double Health, double HealthLimit, double Barrier, double InitialBarrier);
    void SetBarrierRechargeSeconds(TOptional<int64> InSeconds);
    void SetDash(const FText& Status, const FLinearColor& Color);
    void SetWeaponView(const FGirlSaviorWeaponView& InView);
    void SetExpeditionReadout(const FGirlSaviorExpeditionInteractionView& View);
    void SetExpeditionUpgradeStrip(const UGirlSaviorExpeditionUpgradeRun* Run, const FKey& InspectorKey);

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    int32 GetDisplayedUpgradeIconCount() const { return DisplayedUpgradeIconCount; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    int32 GetDisplayedUpgradeOverflowCount() const { return DisplayedUpgradeOverflowCount; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    FText GetDisplayedCampfireReadout() const;

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    FText GetDisplayedExpeditionPrompt() const;
    void SetSupportAbilityViews(TConstArrayView<FGirlSaviorSupportAbilityState> Slots, double Now, bool bCombatActive);
    const FGirlSaviorWeaponView& GetDisplayedWeaponView() const { return DisplayedWeaponView; }
    UGirlSaviorExpeditionBagWidget* GetExpeditionBagWidget() const { return ExpeditionBagWidget; }
    UGirlSaviorLootFeedWidget* GetLootFeedWidget() const { return LootFeedWidget; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    double GetDisplayedHealth() const { return DisplayedHealth; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    double GetDisplayedMaxHealth() const { return DisplayedMaxHealth; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    double GetDisplayedBarrier() const { return DisplayedBarrier; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    bool IsBarrierVisible() const { return DisplayedMaxBarrier > 0.0; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    bool IsBarrierRechargeVisible() const;

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    FText GetDisplayedBarrierRechargeText() const;

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    FText GetDisplayedSupportReadiness(int32 SlotIndex) const;

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    FText GetDisplayedDashText() const;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

    UPROPERTY(EditDefaultsOnly, Category = "Style")
    FLinearColor HealthColor = FLinearColor(0.80f, 0.24f, 0.24f);

    UPROPERTY(EditDefaultsOnly, Category = "Style")
    FLinearColor BarrierColor = FLinearColor(0.23f, 0.73f, 0.81f);

    UPROPERTY(EditDefaultsOnly, Category = "Expedition HUD")
    TSubclassOf<UGirlSaviorExpeditionBagWidget> ExpeditionBagWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category = "Expedition HUD")
    TSubclassOf<UGirlSaviorLootFeedWidget> LootFeedWidgetClass;

private:
    void RefreshVitals();
    void RefreshBarrierRecharge();
    void BuildWeaponStrip(UCanvasPanel& Root);
    void BuildExpeditionReadout(UCanvasPanel& Root);
    void BuildSupportCards(UCanvasPanel& Root);
    void RefreshWeaponStrip();

    UPROPERTY(Transient)
    FGirlSaviorWeaponView DisplayedWeaponView;

    UPROPERTY(Transient)
    TObjectPtr<UHorizontalBox> WeaponStrip;

    UPROPERTY(Transient)
    TObjectPtr<UHorizontalBox> ExpeditionUpgradeStrip;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorExpeditionExperienceWidget> ExperienceWidget;

    int32 DisplayedUpgradeIconCount = 0;
    int32 DisplayedUpgradeOverflowCount = 0;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorExpeditionBagWidget> ExpeditionBagWidget;

    UPROPERTY(Transient)
    TObjectPtr<UGirlSaviorLootFeedWidget> LootFeedWidget;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UBorder>> SupportCards;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UImage>> SupportPortraits;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> SupportNames;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> SupportReadiness;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> SupportAbilityNames;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UImage>> SupportAbilityIcons;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UGirlSaviorSupportCooldownRing>> SupportCooldowns;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UBorder>> WeaponSlotFrames;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> WeaponActiveMarkers;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> WeaponSlotNames;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UImage>> WeaponSlotIcons;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HealthText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> BarrierText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> BarrierRechargeText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> DashText;

    UPROPERTY(Transient)
    TObjectPtr<UBorder> ExpeditionPanel;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ExpeditionObjective;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ExpeditionPrompt;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ExpeditionStatus;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CampfireReadout;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ExpeditionNextStep;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ExpeditionPersonalRequestStatus;

    UPROPERTY(Transient)
    TObjectPtr<USizeBox> RescueChargeTrack;

    UPROPERTY(Transient)
    TObjectPtr<UProgressBar> RescueChargeBar;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RescueChargeTime;

    double DisplayedRescueElapsedSeconds = -1.0;
    float DisplayedRescueTargetSeconds = 0.f;
    TOptional<int64> DisplayedCampfireFadeSeconds;
    bool bDisplayedCampfireSpent = false;

    UPROPERTY(Transient)
    TObjectPtr<UProgressBar> HealthBar;

    UPROPERTY(Transient)
    TObjectPtr<UProgressBar> BarrierBar;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> BarrierGroup;

    double DisplayedHealth = 0.0;
    double DisplayedMaxHealth = 0.0;
    double DisplayedBarrier = 0.0;
    double DisplayedMaxBarrier = 0.0;
    TOptional<int64> DisplayedBarrierRechargeSeconds;
    FText DashStatus;
    FLinearColor DashColor = FLinearColor::White;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorCombatOutcomeWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void ShowDeathNotice(const FText& Cause);
    void ShowResult(bool bDefeated, const FText& Cause, const FText& Action, const FText& ExpeditionResult = FText());
    void ShowRecovery(const FText& Message, const FText& Action);
    void ShowExtractionSavePending(const FText& Message);
    void SetActionFailure(const FText& Message);
    void ClearResult();
    UButton* GetRetryButton() const { return RetryButton; }

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    bool IsDeathNoticeVisible() const;

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    bool IsOutcomePanelVisible() const;

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    FText GetDisplayedTitle() const;

    UFUNCTION(BlueprintPure, Category = "Combat HUD")
    FText GetDisplayedCause() const;
    FText GetDisplayedActionLabel() const;
    FText GetActionStatus() const;

    FSimpleMulticastDelegate OnRetryRequested;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UFUNCTION()
    void HandleRetryClicked();
    void PresentResult(const FText& Title, const FText& Detail, const FText& Action);

    UPROPERTY(Transient)
    TObjectPtr<UBorder> DeathNotice;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> NoticeCause;

    UPROPERTY(Transient)
    TObjectPtr<UBorder> ResultBackdrop;

    UPROPERTY(Transient)
    TObjectPtr<UBorder> ResultPanel;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ResultTitle;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ResultCause;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ResultExpeditionDetail;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ResultActionStatus;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ResultActionLabel;

    UPROPERTY(Transient)
    TObjectPtr<UButton> RetryButton;
};
