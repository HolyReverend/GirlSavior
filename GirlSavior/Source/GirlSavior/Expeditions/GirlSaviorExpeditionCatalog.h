#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GirlSaviorExpeditionCatalog.generated.h"

class UGirlSaviorExpeditionDefinition;

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorExpeditionCatalog : public UDataAsset
{
    GENERATED_BODY()

public:
    // Вылазки, доступные для показа у Стола. Порядок списка задаёт порядок карточек.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expeditions")
    TArray<TObjectPtr<UGirlSaviorExpeditionDefinition>> Expeditions;

    void InspectMissionIds(TArray<FName>& OutListedMissionIds, TArray<FText>& OutErrors) const;
    const UGirlSaviorExpeditionDefinition* FindUniqueExpedition(FName MissionId, FText& OutError) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
