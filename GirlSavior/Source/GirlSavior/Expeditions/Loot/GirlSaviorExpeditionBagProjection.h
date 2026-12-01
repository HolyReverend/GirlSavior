#pragma once

#include "CoreMinimal.h"
#include "GirlSaviorExpeditionBagProjection.generated.h"

class UDataTable;
class UTexture2D;
struct FGirlSaviorRunBagState;
struct FGirlSaviorExpeditionSettlementBagRow;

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

    UPROPERTY()
    FGuid FindInstanceId;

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

namespace GirlSavior::ExpeditionBag
{
TArray<FGirlSaviorExpeditionSettlementBagRow> CaptureSettlementRows(const FGirlSaviorRunBagState& Bag,
    const UDataTable* MaterialTable, const UDataTable* WeaponTable, FName OrdinaryMaterialId);
FGirlSaviorExpeditionBagView BuildView(const FGirlSaviorRunBagState& Bag, const UDataTable& MaterialTable,
    const UDataTable* WeaponTable, FName OrdinaryMaterialId);
}
