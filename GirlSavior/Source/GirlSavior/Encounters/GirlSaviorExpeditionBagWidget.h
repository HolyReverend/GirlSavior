#pragma once

#include "Blueprint/UserWidget.h"
#include "Expeditions/Loot/GirlSaviorExpeditionBagProjection.h"
#include "GirlSaviorExpeditionBagWidget.generated.h"

class UBorder;
class UDataTable;
class UHorizontalBox;
class UImage;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
struct FGirlSaviorRunBagState;

USTRUCT()
struct FGirlSaviorExpeditionBagCounterWidgets
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    TObjectPtr<UHorizontalBox> Cell;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Icon;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Glyph;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> Quantity;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorExpeditionBagWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    static FGirlSaviorExpeditionBagView BuildView(const FGirlSaviorRunBagState& Bag, const UDataTable& MaterialTable,
        const UDataTable* WeaponTable, FName OrdinaryMaterialId);

    void SetBagView(const FGirlSaviorExpeditionBagView& InView);
    void SetBagKeyText(const FText& InBagKeyText);
    void SetBagHeld(bool bHeld);
    void SetCompactLayout(bool bCompact);
    const FText& GetBagKeyText() const { return BagKeyText; }
    const FGirlSaviorExpeditionBagView& GetDisplayedBagView() const { return DisplayedBagView; }

    UFUNCTION(BlueprintPure, Category = "Expedition|Loot")
    bool IsBagPanelVisible() const;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    void BuildCounterStrip(UVerticalBox& Column);
    void RefreshRows();
    void RefreshCounters();

    UPROPERTY(Transient)
    FGirlSaviorExpeditionBagView DisplayedBagView;

    UPROPERTY(Transient)
    TObjectPtr<UBorder> BagPanel;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> RowColumn;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> KeyLabel;

    UPROPERTY(Transient)
    TArray<FGirlSaviorExpeditionBagCounterWidgets> CounterWidgets;

    FText BagKeyText;
    bool bBagHeld = false;
    bool bCompactLayout = false;
};
