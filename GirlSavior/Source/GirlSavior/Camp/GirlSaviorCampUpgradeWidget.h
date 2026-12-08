#pragma once

#include "Camp/GirlSaviorCampWidgets.h"
#include "GirlSaviorCampUpgradeWidget.generated.h"

struct FGirlSaviorUpgradeMaterialView
{
    FText Name;
    UTexture2D* Icon = nullptr;
    int32 Required = 0;
    int32 Stock = 0;
};

struct FGirlSaviorCampUpgradeView
{
    FText Station;
    FText Attribute;
    FText Experience;
    FText Effect;
    FText Requirement;
    FText Status;
    FText Action;
    FText StoryAction;
    FText StoryRestartAction;
    FText StoryDiscardAction;
    FText StoryStatus;
    bool bShowSupportTracks = false;
    bool bCanSwitchTrack = true;
    bool bLightningSelected = false;
    bool bTraceSelected = false;
    bool bShowJournal = false;
    FText JournalStage;
    FText JournalLatest;
    FText JournalNext;
    FText JournalHistory;
    UTexture2D* JournalPortrait = nullptr;
    TArray<FGirlSaviorUpgradeMaterialView> Materials;
    bool bCanPurchase = false;
    bool bCanBack = true;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorCampUpgradeWidget : public UGirlSaviorCampModalWidget
{
    GENERATED_BODY()

public:
    void Refresh(const FGirlSaviorCampUpgradeView& View);
    void FocusAvailableAction();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;

private:
    UFUNCTION()
    void RequestPurchase();
    UFUNCTION() void SelectHealth();
    UFUNCTION() void SelectLightning();
    UFUNCTION() void SelectTrace();
    UPROPERTY(Transient)
    TObjectPtr<UHorizontalBox> TrackButtons;
    UPROPERTY(Transient)
    TObjectPtr<UButton> HealthButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> LightningButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> TraceButton;
    UFUNCTION()
    void OpenJournal();
    UFUNCTION()
    void OpenUpgrades();
    UFUNCTION()
    void ToggleHistory();
    void RefreshJournalTab();
    bool bJournalOpen = false;
    bool bHistoryOpen = false;
    UPROPERTY(Transient)
    TObjectPtr<UButton> JournalTab;
    UPROPERTY(Transient)
    TObjectPtr<UButton> UpgradesTab;
    UPROPERTY(Transient)
    TObjectPtr<UHorizontalBox> Tabs;
    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> UpgradePage;
    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> JournalPage;
    UPROPERTY(Transient)
    TObjectPtr<UImage> JournalPortrait;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> JournalStage;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> JournalLatest;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> JournalNext;
    UPROPERTY(Transient)
    TObjectPtr<UButton> HistoryButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HistoryButtonLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> JournalHistory;
    UFUNCTION()
    void RequestStory();
    UFUNCTION()
    void RequestStoryRestart();
    UFUNCTION()
    void RequestStoryDiscard();

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StationLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> AttributeLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ExperienceLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> EffectLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RequirementLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StatusLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ActionLabel;
    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> MaterialList;
    UPROPERTY(Transient)
    TObjectPtr<UButton> PurchaseButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> BackButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StoryStatusLabel;
    UPROPERTY(Transient)
    TObjectPtr<UButton> StoryButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StoryLabel;
    UPROPERTY(Transient)
    TObjectPtr<UButton> StoryRestartButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StoryRestartLabel;
    UPROPERTY(Transient)
    TObjectPtr<UButton> StoryDiscardButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StoryDiscardLabel;
};
