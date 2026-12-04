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
    TArray<FGirlSaviorUpgradeMaterialView> Materials;
    bool bCanPurchase = false;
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

private:
    UFUNCTION()
    void RequestPurchase();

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
};
