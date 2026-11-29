#pragma once

#include "Blueprint/UserWidget.h"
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
struct GIRLSAVIOR_API FGirlSaviorExpeditionBagRow
{
    GENERATED_BODY()

    UPROPERTY()
    FName DefinitionId;

    UPROPERTY()
    FText DisplayName;

    UPROPERTY()
    FText Description;

    UPROPERTY()
    TObjectPtr<UTexture2D> Icon;

    UPROPERTY()
    int32 Count = 0;

    UPROPERTY()
    bool bIndividualFind = false;

    bool operator==(const FGirlSaviorExpeditionBagRow& Other) const;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionBagCounter
{
    GENERATED_BODY()

    UPROPERTY()
    FText Label;

    UPROPERTY()
    TObjectPtr<UTexture2D> Icon;

    UPROPERTY()
    int32 Count = 0;

    bool operator==(const FGirlSaviorExpeditionBagCounter& Other) const;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorExpeditionBagView
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FGirlSaviorExpeditionBagRow> Rows;

    UPROPERTY()
    FGirlSaviorExpeditionBagCounter OrdinaryMaterial;

    UPROPERTY()
    FGirlSaviorExpeditionBagCounter SpecialMaterial;

    UPROPERTY()
    FGirlSaviorExpeditionBagCounter ConstructionResources;

    UPROPERTY()
    FGirlSaviorExpeditionBagCounter MountingAssemblies;

    UPROPERTY()
    int32 IndividualFindCount = 0;
};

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
