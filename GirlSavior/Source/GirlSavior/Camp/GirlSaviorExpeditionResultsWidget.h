#pragma once

#include "Blueprint/UserWidget.h"
#include "GirlSaviorExpeditionResultsWidget.generated.h"

class UButton;
class UHorizontalBox;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class UGirlSaviorCampDefinition;
struct FGirlSaviorExpeditionReceipt;

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionResultLootView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Results")
    FText Name;

    UPROPERTY(BlueprintReadOnly, Category="Results")
    TObjectPtr<UTexture2D> Icon;

    UPROPERTY(BlueprintReadOnly, Category="Results")
    int32 OriginalCount = 0;

    UPROPERTY(BlueprintReadOnly, Category="Results")
    int32 AwardedCount = 0;

    UPROPERTY(BlueprintReadOnly, Category="Results")
    int32 LostCount = 0;

    UPROPERTY(BlueprintReadOnly, Category="Results")
    FText Disposition;

    UPROPERTY(BlueprintReadOnly, Category="Results")
    bool bLostFind = false;
};

struct FGirlSaviorExpeditionResultExperienceView
{
    FText Heading;
    int64 Total = 0;
    int64 Enemies = 0;
    int64 Objective = 0;
    FText LevelStatus;
    TOptional<float> Progress;
    FText ProgressStatus;
    FText RankHint;
};

USTRUCT()
struct FGirlSaviorExpeditionResultView
{
    GENERATED_BODY()

    FText OutcomeTitle;
    FText DeathCause;
    FText MissionName;
    FText MissionType;
    bool bObjectiveComplete = false;
    FText ObjectiveDescription;
    FText RescuedHeroineName;

    UPROPERTY()
    TObjectPtr<UTexture2D> RescuedHeroinePortrait;
    TArray<FGirlSaviorExpeditionResultLootView> PriorDeposits;
    TArray<FGirlSaviorExpeditionResultLootView> Resources;
    TArray<FGirlSaviorExpeditionResultLootView> Finds;
    FText WarehouseStatus;
    TOptional<FGirlSaviorExpeditionResultExperienceView> Experience;
    FText AdditionalObjectiveResult;
    FText PersonalRequestResult;
    TArray<FGirlSaviorExpeditionResultLootView> Unlocks;
};

FGirlSaviorExpeditionResultView MakeExpeditionResultView(const FGirlSaviorExpeditionReceipt& Receipt,
    const UGirlSaviorCampDefinition& Camp);

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorExpeditionResultLootRowWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetRow(const FGirlSaviorExpeditionResultLootView& InRow, bool bIsHeader = false);
    void SetCompact(bool bInCompact);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

    UFUNCTION(BlueprintImplementableEvent, Category="Results")
    void OnRowChanged(const FGirlSaviorExpeditionResultLootView& DisplayRow, bool bIsHeader, bool bIsCompact);

private:
    void RenderRow();

    UPROPERTY(Transient)
    FGirlSaviorExpeditionResultLootView Row;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> RowBody;

    bool bHeader = false;
    bool bCompact = false;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorExpeditionResultsWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // Supply the committed view before the widget is presented.
    void SetResultView(FGirlSaviorExpeditionResultView InView);
    void SetAcknowledgementState(const FText& Status, bool bAllowAction, bool bRetry = false);
    void FocusPrimaryAction();
    void RememberFocusForPause();
    void RestoreFocusAfterPause();
    bool HasRequiredControls() const;

    FSimpleDelegate OnAcknowledge;
    FSimpleDelegate OnBack;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

    UPROPERTY(EditDefaultsOnly, Category="Results")
    TSubclassOf<UGirlSaviorExpeditionResultLootRowWidget> LootRowWidgetClass;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> OutcomeTitle;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> DeathCause;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> MissionName;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> MissionType;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UVerticalBox> ObjectivePanel;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UVerticalBox> ExperiencePanel;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UVerticalBox> UnlocksPanel;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UScrollBox> ResultsScroll;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UVerticalBox> ResourceRows;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UVerticalBox> FindRows;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> EmptyBagText;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> FooterStatus;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UButton> ReturnToCampButton;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> ReturnToCampLabel;

private:
    UFUNCTION()
    void RequestAcknowledgement();
    void RenderResultView();
    void UpdateResultsLayout(const FVector2D& Size);
    void ArrangeBody(bool bStacked);
    void AddLootRow(UVerticalBox& Container, const FGirlSaviorExpeditionResultLootView& Row, bool bHeader = false);

    UPROPERTY(Transient)
    FGirlSaviorExpeditionResultView View;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UGirlSaviorExpeditionResultLootRowWidget>> LootWidgets;

    UPROPERTY(Transient)
    TObjectPtr<USizeBox> PanelSize;

    UPROPERTY(Transient)
    TObjectPtr<class UGridPanel> Body;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> LootPanel;

    FVector2D LastLayoutSize = FVector2D::ZeroVector;
    bool bUsesStackedLayout = false;
    bool bUsesCompactRows = false;
    bool bScrollHadFocusBeforePause = false;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorCampPauseMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void UnbindActions();
    void FocusPrimaryAction();
    void SetActions(const FText& Title, const FText& Status, const FText& PrimaryLabel);
    void SetSecondaryActionLabel(const FText& Label);
    void ShowSessionActions(bool bExpedition, bool bVisible = true);
    void FocusExitAction(bool bQuit, bool bCamp = false);
    void SetConfirmationLayout(bool bConfirmation, bool bAllowCampExit);
    FSimpleDelegate OnMainMenu;
    FSimpleDelegate OnQuitExpedition;
    bool HasRequiredControls() const;

    FSimpleDelegate OnPrimary;
    FSimpleDelegate OnQuit;
    FSimpleDelegate OnBack;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> MenuTitle;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> MenuStatus;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> PrimaryLabel;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UButton> PrimaryButton;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UButton> QuitButton;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> SecondaryLabel;

private:
    UFUNCTION()
    void RequestPrimary();

    UFUNCTION()
    void RequestQuit();
    UFUNCTION()
    void OpenSettings();
    UFUNCTION()
    void RequestMainMenu();
    UFUNCTION()
    void RequestQuitExpedition();
    void CloseSettings();
    UPROPERTY(Transient)
    TObjectPtr<class UGirlSaviorUserSettingsWidget> SettingsPanel;
    UPROPERTY(Transient)
    TObjectPtr<UButton> SettingsButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> MainMenuButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> QuitExpeditionButton;
};
