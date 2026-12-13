#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionTypeProfile.h"
#include "Expeditions/Rooms/GirlSaviorExpeditionRouteSize.h"
#include "GirlSaviorExpeditionCatalog.generated.h"

class UGirlSaviorExpeditionDefinition;
enum class EGirlSaviorExpeditionMode : uint8;

USTRUCT(BlueprintType)
struct GIRLSAVIOR_API FGirlSaviorExpeditionRegionDefinition
{
    GENERATED_BODY()

    // Постоянный ключ региона для карточек миссий и сохранения открытых маршрутов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expeditions")
    FName RegionId;

    // Название района на Столе экспедиций и в итогах выноса карты.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expeditions")
    FText DisplayName;

    // Соседние регионы, к границам которых из этого района могут вести разведывательные маршруты.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expeditions")
    TArray<FName> NeighborRegionIds;
};

UCLASS(BlueprintType)
class GIRLSAVIOR_API UGirlSaviorExpeditionCatalog : public UDataAsset
{
    GENERATED_BODY()

public:
    // Общая шкала размера для новых маршрутов всех карточек и повторов.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Table generation")
    FGirlSaviorExpeditionSizeSettings RouteSize;

    // Вылазки, доступные для показа у Стола. Порядок списка задаёт порядок карточек.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expeditions")
    TArray<TObjectPtr<UGirlSaviorExpeditionDefinition>> Expeditions;

    // Общие настройки пяти типов карточек. Карточки одного типа используют одну редакцию.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expeditions")
    TArray<TObjectPtr<UGirlSaviorExpeditionTypeProfile>> TypeProfiles;

    // Районы и их соседство для показа карточек и проверки маршрутов Разведки.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expeditions", meta=(TitleProperty="RegionId"))
    TArray<FGirlSaviorExpeditionRegionDefinition> Regions;

    static FName GetStartingRegionId();
    static TOptional<EGirlSaviorExpeditionSelectionProfile> GetExpeditionType(EGirlSaviorExpeditionMode Mode);
    bool TryResolveDepartureType(EGirlSaviorExpeditionMode Mode, FGirlSaviorExpeditionTypeSnapshot& OutSnapshot, FText& OutError) const;
    bool ValidateMissionRegions(const UGirlSaviorExpeditionDefinition& Mission, FText& OutError) const;
    void InspectMissionIds(TArray<FName>& OutListedMissionIds, TArray<FText>& OutErrors) const;
    const UGirlSaviorExpeditionDefinition* FindUniqueExpedition(FName MissionId, FText& OutError) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    bool ValidateRegions(FText& OutError) const;
    bool ValidateTypeProfiles(FText& OutError) const;
};
