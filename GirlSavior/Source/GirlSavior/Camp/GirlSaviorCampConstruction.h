#pragma once

#include "CoreMinimal.h"
#include "Progression/GirlSaviorProgressionItems.h"
#include "GirlSaviorCampConstruction.generated.h"

class UGirlSaviorCampDefinition;
class UTexture2D;
struct FGirlSaviorCampaignState;

UENUM()
enum class EGirlSaviorCampBuilding : uint8
{
    ExpeditionTable,
    LivingShelter
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorCampBuildingLevels
{
    GENERATED_BODY()

    UPROPERTY()
    uint8 ExpeditionTableLevel = 1;

    UPROPERTY()
    uint8 LivingShelterLevel = 0;

    uint8 GetLevel(EGirlSaviorCampBuilding Building) const;
};

USTRUCT()
struct GIRLSAVIOR_API FGirlSaviorCampConstructionPurchaseRequest
{
    GENERATED_BODY()

    UPROPERTY()
    FGuid CampaignId;

    UPROPERTY()
    FGuid OperationId;

    UPROPERTY()
    EGirlSaviorCampBuilding Building = EGirlSaviorCampBuilding::ExpeditionTable;

    UPROPERTY()
    uint8 ExpectedCurrentLevel = 0;

    UPROPERTY()
    uint8 TargetLevel = 0;

    UPROPERTY()
    TArray<FGirlSaviorMaterialAward> ShownCost;

    bool IsValid() const;
    bool HasSameIntent(const FGirlSaviorCampConstructionPurchaseRequest& Other) const;
};

enum class EGirlSaviorCampConstructionOfferState : uint8
{
    Unavailable,
    RescueRequired,
    Unaffordable,
    Available,
    Built
};

enum class EGirlSaviorCampConstructionNextAction : uint8
{
    None,
    Rescue,
    ResourceGathering,
    Expeditions,
    VisitLivingShelter
};

struct FGirlSaviorCampConstructionOffer
{
    EGirlSaviorCampBuilding Building;
    uint8 RequiredCurrentLevel;
    uint8 TargetLevel;
    TArray<FGirlSaviorMaterialAward> Cost;
    EGirlSaviorCampConstructionNextAction BuiltNextAction;
};

struct FGirlSaviorCampConstructionMaterialView
{
    FGirlSaviorMaterialAward Cost;
    int32 Stock = 0;
    int32 Missing = 0;
    TOptional<int32> RemainingAfterPurchase;
    FText DisplayName;
    TWeakObjectPtr<UTexture2D> Icon;
};

struct FGirlSaviorCampConstructionOfferView
{
    int32 CurrentLevel = 0;
    int32 TargetLevel = 0;
    EGirlSaviorCampConstructionOfferState State = EGirlSaviorCampConstructionOfferState::Unavailable;
    EGirlSaviorCampConstructionNextAction NextAction = EGirlSaviorCampConstructionNextAction::None;
    TArray<FGirlSaviorCampConstructionMaterialView> Materials;
    FText UnavailableReason;
};

namespace GirlSavior::CampConstruction
{
GIRLSAVIOR_API TConstArrayView<FGirlSaviorCampConstructionOffer> GetCampConstructionOffers();
GIRLSAVIOR_API const FGirlSaviorCampConstructionOffer* FindCampConstructionOffer(EGirlSaviorCampBuilding Building);
GIRLSAVIOR_API FGirlSaviorCampConstructionOfferView EvaluateCampConstructionOffer(
    const FGirlSaviorCampaignState& State, const UGirlSaviorCampDefinition& Camp, EGirlSaviorCampBuilding Building);
}
