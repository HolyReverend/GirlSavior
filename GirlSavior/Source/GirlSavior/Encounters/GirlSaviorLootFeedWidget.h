#pragma once

#include "Blueprint/UserWidget.h"
#include "GirlSaviorLootFeedWidget.generated.h"

class UDataTable;
class UTexture2D;
class UVerticalBox;
struct FGirlSaviorLootCommit;

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorLootFeedEntry
{
    GENERATED_BODY()

    UPROPERTY()
    FText DisplayName;

    UPROPERTY()
    TObjectPtr<UTexture2D> Icon;

    UPROPERTY()
    int32 Quantity = 0;

    UPROPERTY()
    double ExpiresAtGameSeconds = 0.0;

    UPROPERTY()
    bool bObjective = false;
};

UCLASS()
class GIRLSAVIOR_API UGirlSaviorLootFeedWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void AddCommit(const FGirlSaviorLootCommit& Commit, const UDataTable& MaterialTable, const UDataTable* WeaponTable);
    void RemoveExpired(double NowGameSeconds);
    void ResetFeed();
    const TArray<FGirlSaviorLootFeedEntry>& GetEntries() const { return Entries; }

    static FText FormatQuantity(int32 Quantity);
    static FText GetObjectiveLabel();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    void RefreshRows();

    UPROPERTY(Transient)
    TArray<FGirlSaviorLootFeedEntry> Entries;

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> RowColumn;
};
