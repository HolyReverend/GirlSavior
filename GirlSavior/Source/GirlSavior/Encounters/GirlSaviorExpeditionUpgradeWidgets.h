#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Expeditions/Upgrades/GirlSaviorExpeditionUpgradeRun.h"
#include "InputCoreTypes.h"
#include "GirlSaviorExpeditionUpgradeWidgets.generated.h"

class AGirlSaviorCombatEncounter;
class UBorder;
class UGridPanel;
class UGridSlot;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWidgetTree;

namespace GirlSavior::ExpeditionUpgrades
{
    UWidget* MakeUpgradeIcon(UWidgetTree& Tree, const FGirlSaviorExpeditionUpgradeCardDefinition& Card, float Size);
    UWidget* MakeUpgradeStripIcon(UWidgetTree& Tree, const FGirlSaviorExpeditionUpgradeCardDefinition& Card);
}

UCLASS(NotBlueprintable)
class UGirlSaviorExpeditionUpgradeEntryButton : public UButton
{
    GENERATED_BODY()

public:
    DECLARE_DELEGATE_OneParam(FOnEntryActivated, int32);
    void SetEntry(int32 InIndex, FOnEntryActivated InOnActivated);

private:
    UFUNCTION()
    void HandleClicked();

    int32 EntryIndex = INDEX_NONE;
    FOnEntryActivated OnActivated;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorExpeditionUpgradeChoiceWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    bool SetOffer(AGirlSaviorCombatEncounter& InEncounter, const FGirlSaviorUpgradeOffer& InOffer);
    UWidget* GetModalFocusTarget() const;

    UFUNCTION(BlueprintPure, Category = "Expedition Upgrades")
    FName GetSelectedCardId() const;

    UFUNCTION(BlueprintPure, Category = "Expedition Upgrades")
    FName GetOfferCardId(int32 Index) const;

    UFUNCTION(BlueprintPure, Category = "Expedition Upgrades")
    UButton* GetOfferCardButton(int32 Index) const;

    UFUNCTION(BlueprintPure, Category = "Expedition Upgrades")
    UButton* GetApplyButton() const { return ApplyButton; }

    UFUNCTION(BlueprintPure, Category = "Expedition Upgrades")
    int32 GetSelectedBuildTab() const { return SelectedBuildTab; }

    const TOptional<FGirlSaviorUpgradePreview>& GetDisplayedPreview() const { return Preview; }

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

private:
    void BuildChoiceLayout();
    void RefreshOfferCards();
    void RefreshBuildDetails();
    void RefreshSelection();
    void RefreshCardFocus();
    void SetNarrowLayout(bool bNarrow);
    void SelectCard(int32 Index);
    void SelectBuildTab(int32 Index);
    void FocusControl(UWidget& Control);

    UFUNCTION()
    void HandleApply();

    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    FGirlSaviorUpgradeOffer Offer;
    FGirlSaviorUpgradeBuildSnapshot Build;
    TOptional<FGirlSaviorUpgradePreview> Preview;
    int32 SelectedCardIndex = INDEX_NONE;
    int32 SelectedBuildTab = 0;
    int32 FocusedCardIndex = INDEX_NONE;
    bool bNarrowLayout = false;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UGirlSaviorExpeditionUpgradeEntryButton>> CardButtons;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UBorder>> CardFocusFrames;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UBorder>> CardSelectionFrames;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> CardSelectionLabels;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UGirlSaviorExpeditionUpgradeEntryButton>> TabButtons;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> TabLabels;

    UPROPERTY(Transient)
    TObjectPtr<UButton> ApplyButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> SourceHeading;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> SelectionLabel;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ErrorLabel;

    UPROPERTY(Transient)
    TObjectPtr<UScrollBox> BodyScroll;

    UPROPERTY(Transient)
    TObjectPtr<UGridPanel> BodyGrid;

    UPROPERTY(Transient)
    TObjectPtr<UGridSlot> BuildPanelSlot;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> BuildDetails;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorExpeditionActiveUpgradesWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetBuild(AGirlSaviorCombatEncounter& InEncounter, const FKey& InCloseKey);
    UWidget* GetModalFocusTarget() const;

    UFUNCTION(BlueprintPure, Category = "Expedition Upgrades")
    int32 GetDisplayedCardCount() const { return AcquiredCardIds.Num(); }

    UFUNCTION(BlueprintPure, Category = "Expedition Upgrades")
    FName GetSelectedCardId() const;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;

private:
    void BuildInspectorLayout();
    void RefreshAcquiredCards();
    void SelectCard(int32 Index);

    UFUNCTION()
    void HandleClose();

    TWeakObjectPtr<AGirlSaviorCombatEncounter> Encounter;
    FGirlSaviorUpgradeBuildSnapshot Build;
    FKey CloseKey;
    TArray<FName> AcquiredCardIds;
    int32 SelectedCardIndex = INDEX_NONE;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UGirlSaviorExpeditionUpgradeEntryButton>> EntryButtons;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> EntrySelectionLabels;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> AcquiredCards;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> CardDetails;

    UPROPERTY(Transient)
    TObjectPtr<UButton> CloseButton;
};
