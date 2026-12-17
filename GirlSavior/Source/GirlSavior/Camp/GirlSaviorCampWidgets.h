#pragma once

#include "CoreMinimal.h"
#include "Camp/GirlSaviorCampConstruction.h"
#include "Blueprint/UserWidget.h"
#include "GirlSaviorCampWidgets.generated.h"

struct FGirlSaviorExpeditionCheckpoint;
class UButton;
class UBorder;
class UGirlSaviorCampDefinition;
class UGirlSaviorHeroineDefinition;
class UGirlSaviorSupportAbilityDefinition;
class UImage;
class UHorizontalBox;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UTexture2D;
class UUniformGridPanel;
class UWidgetSwitcher;
class UVerticalBox;

namespace GirlSavior::CampUI
{
// Native table pages share the same palette and layout helpers.
FText GetCheckpointLabel(const FGirlSaviorExpeditionCheckpoint& Checkpoint);
extern const FLinearColor Field;
extern const FLinearColor Ink;
extern const FLinearColor Accent;
extern const FLinearColor Selected;
UTextBlock* Text(UWidgetTree& Tree, const FText& Value, int32 Size, const FLinearColor& Color = Ink,
    bool bBold = false, float WrapWidth = 0.f, FName Name = NAME_None);
UBorder* Border(UWidgetTree& Tree, const FMargin& Padding, const FLinearColor& Color);
void MountModal(UWidgetTree& Tree, UWidget* Content);
UBorder* MakePage(UWidgetTree& Tree, float Width, UVerticalBox*& Column);
void StyleButton(UButton& Button, const FLinearColor& Color);
UButton* ActionButton(UWidgetTree& Tree, FName Name, const FText& Label, bool bPrimary = false,
    TObjectPtr<UTextBlock>* OutLabel = nullptr);
UImage* AddImage(UWidgetTree& Tree, UHorizontalBox& Row, float Size);
void AddActions(UWidgetTree& Tree, UVerticalBox& Column, UButton* Back, UButton* Forward);
}

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorCampPromptWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // Empty text hides the prompt while leaving gameplay hit testing alone.
    void SetPrompt(const FText& Prompt);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

    UFUNCTION(BlueprintImplementableEvent, Category="Camp")
    void OnPromptChanged(const FText& Prompt);

private:
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> PromptText;

    FText CurrentPrompt;
};

UCLASS(Abstract, Blueprintable)
class GIRLSAVIOR_API UGirlSaviorCampModalWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;

    UFUNCTION(BlueprintCallable, Category="Camp")
    void RequestBack();
};

USTRUCT()
struct FGirlSaviorCampCardWidgets
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    TObjectPtr<UButton> Button;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Icon;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Heroine;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Title;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> PassiveTitle;

    UPROPERTY(Transient)
    TObjectPtr<UImage> ActiveIcon;

    UPROPERTY(Transient)
    TObjectPtr<UImage> PassiveIcon;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Details;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Description;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Action;

    FName AbilityId;
};

USTRUCT(BlueprintType)
struct FGirlSaviorCampCardView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    FName AbilityId;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    FText HeroineName;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    FText Title;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    FText Details;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    FText Description;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    TObjectPtr<UTexture2D> Icon;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    bool bSelected = false;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    FText ActiveTitle;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    FText PassiveTitle;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    TObjectPtr<UTexture2D> ActiveIcon;

    UPROPERTY(BlueprintReadOnly, Category="Camp")
    TObjectPtr<UTexture2D> PassiveIcon;
};

UENUM(BlueprintType)
enum class EGirlSaviorExpeditionCardStatus : uint8
{
    Available,
    Completed,
    Unavailable
};

USTRUCT(BlueprintType)
struct FGirlSaviorRescueCardView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    FText HeroineName;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    TObjectPtr<UTexture2D> HeroinePortrait;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    TArray<FText> UpgradeAwards;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    TArray<FText> ConstructionAwards;
};

USTRUCT(BlueprintType)
struct FGirlSaviorExpeditionCardView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    FName MissionId;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    bool bReconnaissance = false;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    FText DisplayName;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    FText Description;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    TObjectPtr<UTexture2D> LocationIcon;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    TArray<FText> EnemyLabels;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    FText RewardName;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    TObjectPtr<UTexture2D> RewardIcon;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    FGirlSaviorRescueCardView Rescue;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    FText StatusText;

    UPROPERTY(BlueprintReadOnly, Category="Expedition")
    EGirlSaviorExpeditionCardStatus Status = EGirlSaviorExpeditionCardStatus::Unavailable;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FGirlSaviorExpeditionCardActivated, FName);

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorExpeditionCardWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetCardView(const FGirlSaviorExpeditionCardView& View, bool bSelected);
    void SetCardLayoutWidth(float Width);
    const FGirlSaviorExpeditionCardView& GetCardView() const { return CardView; }
    UButton* GetActivationButton() const { return ActivationButton; }
    FGirlSaviorExpeditionCardActivated OnActivated;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeOnAddedToFocusPath(const FFocusEvent& FocusEvent) override;
    virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& FocusEvent) override;

private:
    UFUNCTION()
    void ActivateCard();

    void RefreshCardContent();
    void RefreshCardWrapping();
    void RefreshOutline();

    UPROPERTY(Transient)
    FGirlSaviorExpeditionCardView CardView;
    float CardLayoutWidth = 430.f;

    UPROPERTY(Transient)
    TObjectPtr<UButton> ActivationButton;

    UPROPERTY(Transient)
    TObjectPtr<UBorder> FocusOutline;

    UPROPERTY(Transient)
    TObjectPtr<UBorder> SelectionOutline;

    UPROPERTY(Transient)
    TObjectPtr<UImage> LocationImage;

    UPROPERTY(Transient)
    TObjectPtr<UImage> RewardImage;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CardTitle;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CardDescription;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CardEnemies;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CardReward;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> RescueSummary;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CardStatus;

    bool bIsSelected = false;
    bool bHasKeyboardFocus = false;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorCampPreparationWidget : public UGirlSaviorCampModalWidget
{
    GENERATED_BODY()

public:
    // Render the controller's current page and draft from the read-only catalog.
    void Refresh(const UGirlSaviorCampDefinition& Catalog, const FText& SelectedMissionName,
        const FText& SelectedMissionDescription, const FGirlSaviorRescueCardView& Rescue, TConstArrayView<FName> SelectedIds,
        bool bShowPreparation, bool bValidSelection, const FText& Status,
        TConstArrayView<FText> WeaponSlotLabels, const FText& WeaponActionLabel, bool bEnableWeaponAction, bool bCanPrepare,
        bool bCanSearch = false, bool bSearchSelected = false, int32 LioraActiveRank = 0, int32 LioraPassiveRank = 0,
        bool bAllowSupportSelection = true);
    void RefreshRegionSelector(const FText& RegionName, FName NextOpenRegionId);
    void RefreshExpeditionCards(TConstArrayView<FGirlSaviorExpeditionCardView> Views, FName SelectedMissionId);
    void ShowCheckpoint(const FText& Marker, const FText& Status, bool bCanResume);
    void ShowBuildings(EGirlSaviorCampBuilding SelectedBuilding, const FGirlSaviorCampConstructionOfferView& Table,
        const FGirlSaviorCampConstructionOfferView& Shelter, const FText& Status, bool bCanConfirm, bool bRetry);
    void FocusBuilding(EGirlSaviorCampBuilding Building);
    void FocusMissionSelection();
    void FocusPreparationAction();
    void ShowFinalReward(const FText& Label, bool bCanChange);
    void FocusAfterLaunchFailure();
    void FocusWeaponEntry(bool bShowPreparation);
    UButton* GetWeaponEntryButton(bool bShowPreparation) const;
    UButton* GetLaunchButton() const { return LaunchButton; }
    UButton* GetConfigureButton() const { return ConfigureButton; }
    UGirlSaviorExpeditionCardWidget* GetExpeditionCard(FName MissionId) const;
    const TArray<FGirlSaviorExpeditionCardView>& GetExpeditionCardViews() const { return ExpeditionCardViews; }
    FName GetSelectedExpeditionMissionId() const { return SelectedExpeditionMissionId; }

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

    UPROPERTY(EditDefaultsOnly, Category="Camp")
    TSubclassOf<UGirlSaviorExpeditionCardWidget> ExpeditionCardClass;

    UFUNCTION(BlueprintImplementableEvent, Category="Camp")
    void OnPreparationRefreshed(bool bShowPreparation, bool bValidSelection, const FText& Status);

    UFUNCTION(BlueprintCallable, Category="Camp")
    void RequestPreparationPage();

    UFUNCTION(BlueprintCallable, Category="Camp")
    void RequestAbility(FName AbilityId);

    UFUNCTION(BlueprintCallable, Category="Camp")
    void RequestLaunch();

    UFUNCTION(BlueprintCallable, Category="Camp")
    void RequestWeaponLoadout();

    UPROPERTY(BlueprintReadOnly, Transient, Category="Camp")
    FText CurrentMissionName;

    UPROPERTY(BlueprintReadOnly, Transient, Category="Camp")
    FText CurrentMissionDescription;

    UPROPERTY(BlueprintReadOnly, Transient, Category="Camp")
    TArray<FGirlSaviorCampCardView> CurrentOffers;

    UPROPERTY(BlueprintReadOnly, Transient, Category="Camp")
    TArray<FName> CurrentSelection;

    UPROPERTY(BlueprintReadOnly, Transient, Category="Camp")
    TArray<FText> CurrentWeaponSlots;

private:
    UFUNCTION()
    void RequestResume();

    UPROPERTY(Transient)
    TObjectPtr<UButton> ResumeButton;

    void BuildConstructionPage(UWidgetTree& Tree);
    UFUNCTION() void SelectNextRegion();
    UPROPERTY(Transient) TObjectPtr<UButton> RegionButton;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> RegionButtonLabel;
    FName NextRegionId;
    void AddTableTabs(UWidgetTree& Tree, UVerticalBox& Column, bool bBuildings);
    UFUNCTION() void RequestBuildings();
    UFUNCTION() void ToggleRingSearch();
    UFUNCTION() void CycleHuntTarget();
    UPROPERTY(Transient) TObjectPtr<UButton> FinalRewardButton;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> FinalRewardLabel;
    UPROPERTY(Transient)
    TObjectPtr<UButton> RingSearchButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RingSearchLabel;
    UFUNCTION() void RequestMissions();
    UFUNCTION() void SelectTableOffer();
    UFUNCTION() void SelectShelterOffer();
    UFUNCTION() void ConfirmConstruction();
    UFUNCTION() void FollowConstructionAction();
    UPROPERTY(Transient) TObjectPtr<UButton> ExpeditionTableOfferButton;
    UPROPERTY(Transient) TObjectPtr<UButton> LivingShelterOfferButton;
    UPROPERTY(Transient) TObjectPtr<UButton> ConfirmConstructionButton;
    UPROPERTY(Transient) TObjectPtr<UButton> ConstructionNextActionButton;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ExpeditionTableOfferLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> LivingShelterOfferLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ConstructionDetails;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ConstructionStatus;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ConstructionMaterialLabels;
    UPROPERTY(Transient) TArray<TObjectPtr<UImage>> ConstructionMaterialIcons;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ConfirmConstructionLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ConstructionActionLabel;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CheckpointLabel;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ResumeStatus;

    void RequestCard(int32 Index);
    void HandleSupportSlot(int32 Index);

    UFUNCTION()
    void HandleFirstSupportSlot();

    UFUNCTION()
    void HandleSecondSupportSlot();

    FName InspectedSupportAbilityId;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UButton>> SupportSlotButtons;

    void ReconcileExpeditionCards();
    void UpdateExpeditionCardColumns();
    void HandleExpeditionCardActivated(FName MissionId);

    UFUNCTION()
    void HandleFirstCard();

    UFUNCTION()
    void HandleSecondCard();

    UFUNCTION()
    void HandleThirdCard();

    UPROPERTY(Transient)
    TObjectPtr<UWidgetSwitcher> PageSwitcher;

    UPROPERTY(Transient)
    TObjectPtr<USizeBox> MissionPageWidth;

    UPROPERTY(Transient)
    TObjectPtr<UBorder> LegacyMissionPlate;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> MissionName;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> MissionDescription;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> PreparationMissionName;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> PreparationRescueSummary;

    UPROPERTY(Transient)
    TObjectPtr<UScrollBox> MissionScroll;

    UPROPERTY(Transient)
    TObjectPtr<UUniformGridPanel> MissionGrid;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UGirlSaviorExpeditionCardWidget>> ExpeditionCards;

    UPROPERTY(Transient)
    TArray<FGirlSaviorExpeditionCardView> ExpeditionCardViews;

    UPROPERTY(Transient)
    TObjectPtr<UButton> MissionBackButton;

    FName SelectedExpeditionMissionId;
    int32 MissionColumns = 2;
    float MissionCardAreaWidth = 860.f;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> MissionStatus;

    UPROPERTY(Transient)
    TObjectPtr<UButton> ConfigureButton;

    UPROPERTY(Transient)
    TObjectPtr<UButton> MissionWeaponsButton;

    UPROPERTY(Transient)
    TObjectPtr<UButton> PreparationWeaponsButton;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> WeaponSlotPreviews;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> MissionWeaponActionLabel;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> PreparationWeaponActionLabel;

    UPROPERTY(Transient)
    TArray<FGirlSaviorCampCardWidgets> CardWidgets;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> SelectionSlots;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> SelectionCount;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> SelectionStatus;

    UPROPERTY(Transient)
    TObjectPtr<UButton> LaunchButton;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorCampRecoveryWidget : public UGirlSaviorCampModalWidget
{
    GENERATED_BODY()

public:
    void ShowOffer(const FText& Status);
    void FocusCancelAction();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UFUNCTION()
    void RequestRecovery();

    UPROPERTY(Transient)
    TObjectPtr<UButton> CancelButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> OfferStatus;
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API UGirlSaviorCampHeroineInfoWidget : public UGirlSaviorCampModalWidget
{
    GENERATED_BODY()

public:
    void SetStoryTopics(const FText& Personal, const FText& Ordinary, const FText& Restart, const FText& Discard,
        const FText& Status, bool bCanBack, const FText& Additional = FText::GetEmpty());
    void SetHeroine(const UGirlSaviorHeroineDefinition& Heroine, const UGirlSaviorSupportAbilityDefinition* Ability,
        int32 ActiveRank = 0, int32 PassiveRank = 0);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

    UFUNCTION(BlueprintImplementableEvent, Category="Camp")
    void OnHeroineShown(const UGirlSaviorHeroineDefinition* Heroine, const UGirlSaviorSupportAbilityDefinition* Ability);

private:
    UFUNCTION()
    void SelectPersonal();
    TWeakObjectPtr<UButton> LastTopicButton;
    UFUNCTION()
    void SelectOrdinary();
    UFUNCTION()
    void SelectAdditional();
    UPROPERTY(Transient)
    TObjectPtr<UButton> AdditionalButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> AdditionalLabel;
    UFUNCTION()
    void RestartPoint();
    UFUNCTION()
    void DiscardPoint();
    UPROPERTY(Transient)
    TObjectPtr<UButton> PersonalButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> OrdinaryButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> RestartButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> DiscardButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> BackButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> PersonalLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> OrdinaryLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RestartLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> DiscardLabel;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StoryStatus;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Name;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Role;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Description;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Portrait;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Skill;
};
