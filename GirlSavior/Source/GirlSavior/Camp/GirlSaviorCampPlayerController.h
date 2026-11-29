#pragma once

#include "Camp/GirlSaviorCampPreparation.h"
#include "Core/GirlSaviorPlayerController.h"
#include "Save/GirlSaviorCampaignSaveSubsystem.h"
#include "Weapons/GirlSaviorWeaponDefinition.h"
#include "GirlSaviorCampPlayerController.generated.h"

class AGirlSaviorCampInteractable;
class AGirlSaviorExpeditionTable;
class UGirlSaviorCampHeroineInfoWidget;
class UGirlSaviorCampPreparationWidget;
class UGirlSaviorCampPromptWidget;
class UGirlSaviorCampDefinition;
class UGirlSaviorHeroineDefinition;
class UGirlSaviorExpeditionSessionSubsystem;
class UUserWidget;
class UGirlSaviorWeaponLoadoutWidget;
class UGirlSaviorWeaponProfileSubsystem;
struct FGirlSaviorExpeditionSpec;

enum class EGirlSaviorCampPage : uint8
{
    Walking,
    Missions,
    Preparation,
    Heroine,
    Weapons,
    CampaignRecovery
};

UCLASS(Blueprintable)
class GIRLSAVIOR_API AGirlSaviorCampPlayerController : public AGirlSaviorPlayerController
{
    GENERATED_BODY()

public:
    void OpenExpeditionTable(const UGirlSaviorCampDefinition& Catalog);
    bool TrySelectExpeditionMission(FName MissionId, FText& OutError);
    void OpenHeroineInfo(const UGirlSaviorHeroineDefinition& Heroine);
    void OpenPreparationPage();
    void ToggleAbility(FName AbilityId);
    void RequestBack();
    void RequestLaunch();
    void OpenWeaponLoadout();
    void SelectWeaponCard(FName WeaponId);
    void PlaceSelectedWeapon(int32 SlotIndex);
    void RemoveWeapon(int32 SlotIndex);
    void ConfirmWeapons();
    void ConfirmCampaignRecovery();

    EGirlSaviorCampPage GetCurrentPage() const { return Page; }
    const FGirlSaviorCampPreparation& GetDraft() const { return Draft; }
    const AGirlSaviorCampInteractable* GetDisplayedTarget() const { return DisplayedTarget.Get(); }
    const UUserWidget* GetModalWidget() const { return ModalWidget; }
    const FGirlSaviorWeaponLoadout& GetWeaponDraft() const { return WeaponDraft; }

protected:
    virtual void SetupInputComponent() override;
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual bool IsDashAllowed() const override { return false; }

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

private:
    bool ValidateInteractionIds();
    AGirlSaviorCampInteractable* PickInteractionTarget() const;
    void PollInteraction();
    void SetDisplayedTarget(AGirlSaviorCampInteractable* Target);
    void OnInteractPressed();
    bool PresentModal(UUserWidget* Widget, EGirlSaviorCampPage NewPage);
    void RefreshPreparation(const FText& Status = FText::GetEmpty());
    bool TryLoadWeaponProfile();
    void SelectInitialExpedition(const UGirlSaviorCampDefinition& Catalog, const UGirlSaviorWeaponProfileSubsystem& Profile);
    bool ResolvePreparableExpedition(FGirlSaviorExpeditionSpec& OutSpec, FText& OutError) const;
    void HandleLaunchFailure(UWorld& OriginWorld, const FText& Error);
    void RefreshWeaponLoadout(const FText& Status = FText::GetEmpty());
    void CloseWeaponLoadout();
    bool PresentCampaignRecovery(const UGirlSaviorWeaponProfileSubsystem& Profile, const FText& Status);
    void CloseCampaignRecovery(const FText& Status = FText::GetEmpty());
    void ReturnToTable(const FText& Status);
    UGirlSaviorWeaponProfileSubsystem* GetWeaponProfile() const;
    void CloseModal();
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
    FTimerHandle InteractionPoll;
    EGirlSaviorCampPage Page = EGirlSaviorCampPage::Walking;
    FGirlSaviorCampPreparation Draft;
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
